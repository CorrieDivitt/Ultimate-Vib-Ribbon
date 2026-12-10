# Kanji strokes (KanjiVG)

`kanji_strokes.bin` holds the strokes of 6,702 kanji, drawn as lines when a music
file or folder name has kanji in it (the disc's own fonts have Latin letters and
katakana only). The build compiles it into the program (`core/cmake/embed.cmake`), so
nothing extra ships beside the game.

It is made from **KanjiVG** (https://kanjivg.tagaini.net, github.com/KanjiVG/kanjivg),
copyright © 2009-2026 Ulrich Apel, released under the Creative Commons
Attribution-Share Alike 3.0 licence (https://creativecommons.org/licenses/by-sa/3.0/).

Changes from KanjiVG: only the main form of each kanji in the CJK blocks of the Basic
Multilingual Plane (and 々 〆 〇) is kept; each stroke's curves are flattened and
thinned to a few straight lines (tolerance 1.5 of its 109-unit box) and stored as
points on a 256 by 256 grid. This file, an adaptation of KanjiVG, is likewise
released under CC BY-SA 3.0. The rest of the repository keeps its own MIT licence.

Made from KanjiVG commit 9b39713 (2026-11-28) with:

    git clone --depth 1 https://github.com/KanjiVG/kanjivg
    python3 tools/kanji/bake_kanjivg.py kanjivg/kanji core/data/kanji/kanji_strokes.bin 1.5

Format: see the top of `tools/kanji/bake_kanjivg.py`.
