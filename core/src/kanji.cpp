#include "vib/kanji.h"

#include <cstdint>
#include <mutex>
#include <unordered_map>

namespace vib {

// Made by the build from core/data/kanji/kanji_strokes.bin (core/cmake/embed.cmake).
extern const std::uint8_t kKanjiStrokes[];
extern const std::size_t kKanjiStrokes_size;

namespace {

// The file (tools/kanji/bake_kanjivg.py): "VKJ1", u32 count, count x (u16 code point,
// u32 offset), by code point; a glyph: u8 strokes, per stroke u8 points, points x (u8 x, u8 y).
std::uint32_t u32_at(std::size_t at) {
  return std::uint32_t(kKanjiStrokes[at]) | std::uint32_t(kKanjiStrokes[at + 1]) << 8 |
         std::uint32_t(kKanjiStrokes[at + 2]) << 16 | std::uint32_t(kKanjiStrokes[at + 3]) << 24;
}

std::size_t count() {
  static const std::size_t n = [] {
    const std::uint8_t* d = kKanjiStrokes;
    if (kKanjiStrokes_size < 8 || d[0] != 'V' || d[1] != 'K' || d[2] != 'J' || d[3] != '1') return std::size_t(0);
    const std::size_t c = u32_at(4);
    return 8 + 6 * c <= kKanjiStrokes_size ? c : 0;  // (a bad file: no kanji)
  }();
  return n;
}

char32_t code_at(std::size_t i) { return char32_t(kKanjiStrokes[8 + 6 * i]) | char32_t(kKanjiStrokes[9 + 6 * i]) << 8; }

// The glyph's offset, or 0.
std::size_t find(char32_t c) {
  if (c > 0xFFFF) return 0;
  std::size_t lo = 0, hi = count();
  while (lo < hi) {
    const std::size_t mid = (lo + hi) / 2;
    if (code_at(mid) < c) lo = mid + 1;
    else hi = mid;
  }
  if (lo == count() || code_at(lo) != c) return 0;
  return u32_at(10 + 6 * lo);
}

bool build(std::size_t at, TmdObject& out) {
  const std::size_t end = kKanjiStrokes_size;
  if (at >= end) return false;
  const int strokes = kKanjiStrokes[at++];
  const float k = kKanjiBox / 255.0f;
  for (int s = 0; s < strokes; ++s) {
    if (at >= end) return false;
    const int points = kKanjiStrokes[at++];
    if (at + 2 * std::size_t(points) > end) return false;
    for (int p = 0; p < points; ++p, at += 2) {
      Vec3s v;
      v.x = std::int16_t((float(kKanjiStrokes[at]) - 127.5f) * k);
      v.y = std::int16_t((float(kKanjiStrokes[at + 1]) - 127.5f) * k);
      out.vertices.push_back(v);
      if (p > 0) {
        TmdLine l;
        l.a = std::uint16_t(out.vertices.size() - 2), l.b = std::uint16_t(out.vertices.size() - 1);
        l.colour_a = l.colour_b = Rgb{255, 255, 255};
        out.lines.push_back(l);
      }
    }
  }
  return true;
}

}  // namespace

std::size_t kanji_count() { return count(); }

bool has_kanji(char32_t c) { return find(c) != 0; }

const TmdObject* kanji_object(char32_t c) {
  static std::mutex lock;
  static std::unordered_map<char32_t, TmdObject> made;  // (pointers to its elements stay valid)
  const std::lock_guard<std::mutex> hold(lock);
  if (const auto it = made.find(c); it != made.end()) return it->second.lines.empty() ? nullptr : &it->second;
  TmdObject o;
  const std::size_t at = find(c);
  if (at == 0 || !build(at, o)) o = TmdObject{};
  const TmdObject& kept = made.emplace(c, std::move(o)).first->second;
  return kept.lines.empty() ? nullptr : &kept;
}

}  // namespace vib
