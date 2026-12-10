#!/usr/bin/env python3
"""Bakes KanjiVG's stroke paths into the compact line file the game draws kanji from.

KanjiVG (https://kanjivg.tagaini.net) is (c) Ulrich Apel and released under the
Creative Commons Attribution-Share Alike 3.0 licence; the file this script makes is
an adaptation of it and carries the same licence (see core/data/kanji/README.md).

Each stroke's path (cubic curves in a 109 x 109 box) is flattened into points, then
thinned to the few that keep its shape (Ramer-Douglas-Peucker), so a kanji is drawn
as straight lines like the rest of the game's text.

Usage: bake_kanjivg.py <kanjivg checkout>/kanji <out.bin> [tolerance]

File (little-endian):
  "VKJ1", u32 count
  count x (u16 code point, u32 offset of its glyph from the start of the file), by code point
  glyph: u8 strokes, then per stroke: u8 points, points x (u8 x, u8 y), 0-255 across the box, y down
"""
import math
import os
import re
import struct
import sys
import xml.etree.ElementTree as ET

BOX = 109.0


def wanted(cp):
    # Kanji only (the disc's own font draws kana): the CJK blocks of the Basic
    # Multilingual Plane, and the ideographic iteration mark, closing mark and zero.
    return 0x3005 <= cp <= 0x3007 or 0x3400 <= cp <= 0x4DBF or 0x4E00 <= cp <= 0x9FFF or 0xF900 <= cp <= 0xFAFF


def cubic(p0, p1, p2, p3, out, depth=0):
    # Flatten by subdivision until the control points are within 0.1 of the chord.
    def dist(p, a, b):
        dx, dy = b[0] - a[0], b[1] - a[1]
        l = math.hypot(dx, dy)
        if l == 0:
            return math.hypot(p[0] - a[0], p[1] - a[1])
        return abs(dx * (a[1] - p[1]) - dy * (a[0] - p[0])) / l
    if depth > 12 or max(dist(p1, p0, p3), dist(p2, p0, p3)) < 0.1:
        out.append(p3)
        return
    mid = lambda a, b: ((a[0] + b[0]) / 2, (a[1] + b[1]) / 2)
    a, b, c = mid(p0, p1), mid(p1, p2), mid(p2, p3)
    d, e = mid(a, b), mid(b, c)
    f = mid(d, e)
    cubic(p0, a, d, f, out, depth + 1)
    cubic(f, e, c, p3, out, depth + 1)


def path_points(d):
    tokens = re.findall(r'[MmCcSsLlZz]|-?(?:\d+\.?\d*|\.\d+)(?:[eE][-+]?\d+)?', d)
    pts, pos, start, last_ctrl, cmd, i = [], (0.0, 0.0), (0.0, 0.0), None, None, 0
    def num():
        nonlocal i
        v = float(tokens[i])
        i += 1
        return v
    while i < len(tokens):
        if re.match(r'[A-Za-z]', tokens[i]):
            cmd = tokens[i]
            i += 1
        rel = cmd.islower()
        base = pos if rel else (0.0, 0.0)
        C = cmd.upper()
        if C == 'M':
            pos = (base[0] + num(), base[1] + num())
            start = pos
            pts.append(pos)
            cmd = 'l' if rel else 'L'  # further pairs are line-tos
            last_ctrl = None
        elif C == 'L':
            pos = (base[0] + num(), base[1] + num())
            pts.append(pos)
            last_ctrl = None
        elif C == 'C':
            p1 = (base[0] + num(), base[1] + num())
            p2 = (base[0] + num(), base[1] + num())
            p3 = (base[0] + num(), base[1] + num())
            cubic(pos, p1, p2, p3, pts)
            pos, last_ctrl = p3, p2
        elif C == 'S':
            p1 = (2 * pos[0] - last_ctrl[0], 2 * pos[1] - last_ctrl[1]) if last_ctrl else pos
            p2 = (base[0] + num(), base[1] + num())
            p3 = (base[0] + num(), base[1] + num())
            cubic(pos, p1, p2, p3, pts)
            pos, last_ctrl = p3, p2
        elif C == 'Z':
            pts.append(start)
            pos = start
        else:
            raise ValueError('path command ' + cmd)
    return pts


def thin(pts, tol):
    if len(pts) < 3:
        return pts
    a, b = pts[0], pts[-1]
    dx, dy = b[0] - a[0], b[1] - a[1]
    l = math.hypot(dx, dy)
    best, at = -1.0, 0
    for k in range(1, len(pts) - 1):
        p = pts[k]
        dd = abs(dx * (a[1] - p[1]) - dy * (a[0] - p[0])) / l if l else math.hypot(p[0] - a[0], p[1] - a[1])
        if dd > best:
            best, at = dd, k
    if best <= tol:
        return [a, b]
    return thin(pts[:at + 1], tol)[:-1] + thin(pts[at:], tol)


def q(v):
    return max(0, min(255, round(v * 255.0 / BOX)))


def main():
    src, out = sys.argv[1], sys.argv[2]
    tol = float(sys.argv[3]) if len(sys.argv) > 3 else 1.0
    glyphs = {}
    for name in sorted(os.listdir(src)):
        m = re.fullmatch(r'([0-9a-f]{5})\.svg', name)  # the main form only (no -Kaisho etc.)
        if not m:
            continue
        cp = int(m.group(1), 16)
        if not wanted(cp):
            continue
        root = ET.parse(os.path.join(src, name)).getroot()
        strokes = []
        for el in root.iter():
            if el.tag.endswith('path') and el.get('d'):
                pts = thin(path_points(el.get('d')), tol)
                qp = []
                for p in pts:
                    c = (q(p[0]), q(p[1]))
                    if not qp or qp[-1] != c:
                        qp.append(c)
                if len(qp) == 1:
                    qp.append(qp[0])
                strokes.append(qp[:255])
        if strokes:
            glyphs[cp] = strokes[:255]
    cps = sorted(glyphs)
    head = 8 + 6 * len(cps)
    body = bytearray()
    index = bytearray()
    for cp in cps:
        index += struct.pack('<HI', cp, head + len(body))
        g = glyphs[cp]
        body.append(len(g))
        for s in g:
            body.append(len(s))
            for x, y in s:
                body += bytes((x, y))
    with open(out, 'wb') as f:
        f.write(b'VKJ1' + struct.pack('<I', len(cps)) + index + body)
    print(f'{len(cps)} kanji, {head + len(body)} bytes')


if __name__ == '__main__':
    main()
