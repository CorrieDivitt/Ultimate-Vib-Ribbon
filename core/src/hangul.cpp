#include "vib/hangul.h"

#include <array>
#include <cmath>
#include <cstdint>
#include <mutex>
#include <unordered_map>
#include <vector>

namespace vib {

namespace {

// A letter's lines in its own unit box (x right, y down, 0-1), each a run of points.
struct P {
  float x, y;
};
using Stroke = std::vector<P>;
using Shape = std::vector<Stroke>;

Stroke ring(float cx, float cy, float rx, float ry, int n = 14) {
  Stroke s;
  for (int i = 0; i <= n; ++i) {
    const float a = float(i) * 6.2831853f / float(n) - 1.5707963f;
    s.push_back({cx + rx * std::cos(a), cy + ry * std::sin(a)});
  }
  return s;
}

// The 14 simple consonants, in the order ㄱ ㄴ ㄷ ㄹ ㅁ ㅂ ㅅ ㅇ ㅈ ㅊ ㅋ ㅌ ㅍ ㅎ.
enum C { G, N, D, R, M, B, S, O, J, CH, K, T, PH, H, kNone = -1 };

Shape consonant(int c) {
  switch (c) {
    case G: return {{{0.10f, 0.14f}, {0.88f, 0.14f}, {0.88f, 0.90f}}};
    case N: return {{{0.14f, 0.10f}, {0.14f, 0.86f}, {0.90f, 0.86f}}};
    case D: return {{{0.88f, 0.14f}, {0.14f, 0.14f}, {0.14f, 0.86f}, {0.90f, 0.86f}}};
    case R:
      return {{{0.14f, 0.12f}, {0.86f, 0.12f}, {0.86f, 0.49f}, {0.14f, 0.49f}, {0.14f, 0.87f}, {0.90f, 0.87f}}};
    case M: return {{{0.16f, 0.14f}, {0.84f, 0.14f}, {0.84f, 0.86f}, {0.16f, 0.86f}, {0.16f, 0.14f}}};
    case B: return {{{0.16f, 0.08f}, {0.16f, 0.88f}, {0.84f, 0.88f}, {0.84f, 0.08f}}, {{0.16f, 0.46f}, {0.84f, 0.46f}}};
    case S: return {{{0.10f, 0.90f}, {0.50f, 0.12f}, {0.90f, 0.90f}}};
    case O: return {ring(0.5f, 0.5f, 0.38f, 0.38f)};
    case J: return {{{0.14f, 0.14f}, {0.86f, 0.14f}}, {{0.10f, 0.90f}, {0.50f, 0.14f}, {0.90f, 0.90f}}};
    case CH:
      return {{{0.50f, 0.00f}, {0.50f, 0.16f}}, {{0.14f, 0.26f}, {0.86f, 0.26f}}, {{0.10f, 0.94f}, {0.50f, 0.26f}, {0.90f, 0.94f}}};
    case K: return {{{0.10f, 0.14f}, {0.88f, 0.14f}, {0.88f, 0.90f}}, {{0.10f, 0.50f}, {0.88f, 0.50f}}};
    case T: return {{{0.88f, 0.12f}, {0.14f, 0.12f}, {0.14f, 0.88f}, {0.90f, 0.88f}}, {{0.14f, 0.50f}, {0.84f, 0.50f}}};
    case PH:
      return {{{0.10f, 0.12f}, {0.90f, 0.12f}}, {{0.32f, 0.12f}, {0.32f, 0.88f}},
              {{0.68f, 0.12f}, {0.68f, 0.88f}}, {{0.08f, 0.88f}, {0.92f, 0.88f}}};
    case H: return {{{0.50f, 0.00f}, {0.50f, 0.12f}}, {{0.12f, 0.24f}, {0.88f, 0.24f}}, ring(0.5f, 0.64f, 0.28f, 0.28f)};
    default: return {};
  }
}

// A consonant slot: one simple consonant, or two side by side (ㄲ, ㄳ, ...).
struct Cons {
  int a = kNone, b = kNone;
};
// The 19 initials (ㄱ ㄲ ㄴ ㄷ ㄸ ㄹ ㅁ ㅂ ㅃ ㅅ ㅆ ㅇ ㅈ ㅉ ㅊ ㅋ ㅌ ㅍ ㅎ).
constexpr std::array<Cons, 19> kInitials{{{G}, {G, G}, {N}, {D}, {D, D}, {R}, {M}, {B}, {B, B}, {S},
                                          {S, S}, {O}, {J}, {J, J}, {CH}, {K}, {T}, {PH}, {H}}};
// The 27 finals (index 1-27; 0 is none): ㄱ ㄲ ㄳ ㄴ ㄵ ㄶ ㄷ ㄹ ㄺ ㄻ ㄼ ㄽ ㄾ ㄿ ㅀ ㅁ ㅂ ㅄ ㅅ ㅆ ㅇ ㅈ ㅊ ㅋ ㅌ ㅍ ㅎ.
constexpr std::array<Cons, 28> kFinals{{{}, {G}, {G, G}, {G, S}, {N}, {N, J}, {N, H}, {D}, {R}, {R, G},
                                        {R, M}, {R, B}, {R, S}, {R, T}, {R, PH}, {R, H}, {M}, {B}, {B, S},
                                        {S}, {S, S}, {O}, {J}, {CH}, {K}, {T}, {PH}, {H}}};
// The 30 compatibility consonants U+3131-U+314E, in Unicode's order.
constexpr std::array<Cons, 30> kCompatConsonants{{{G}, {G, G}, {G, S}, {N}, {N, J}, {N, H}, {D}, {D, D}, {R}, {R, G},
                                                  {R, M}, {R, B}, {R, S}, {R, T}, {R, PH}, {R, H}, {M}, {B}, {B, B},
                                                  {B, S}, {S}, {S, S}, {O}, {J}, {J, J}, {CH}, {K}, {T}, {PH}, {H}}};

// The 21 vowels (ㅏ ㅐ ㅑ ㅒ ㅓ ㅔ ㅕ ㅖ ㅗ ㅘ ㅙ ㅚ ㅛ ㅜ ㅝ ㅞ ㅟ ㅠ ㅡ ㅢ ㅣ) as a part lying
// under the initial (ㅗ ㅛ ㅜ ㅠ ㅡ) and a part standing to its right (ㅏ ... ㅣ); a
// compound vowel has both. `wide`: its right part has two upright strokes.
enum Under { kNoUnder = -1, UO, UYO, UU, UYU, UEU };
enum Right { kNoRight = -1, RA, RAE, RYA, RYAE, REO, RE, RYEO, RYE, RI };
struct Vowel {
  int under, right;
};
constexpr std::array<Vowel, 21> kVowels{{{kNoUnder, RA},  {kNoUnder, RAE}, {kNoUnder, RYA}, {kNoUnder, RYAE},
                                         {kNoUnder, REO}, {kNoUnder, RE},  {kNoUnder, RYEO}, {kNoUnder, RYE},
                                         {UO, kNoRight},  {UO, RA},        {UO, RAE},        {UO, RI},
                                         {UYO, kNoRight}, {UU, kNoRight},  {UU, REO},        {UU, RE},
                                         {UU, RI},        {UYU, kNoRight}, {UEU, kNoRight},  {UEU, RI},
                                         {kNoUnder, RI}}};
bool wide(int right) { return right == RAE || right == RYAE || right == RE || right == RYE; }

Shape under_shape(int u) {  // in a wide, low box
  const Stroke bar_low{{0.0f, 0.62f}, {1.0f, 0.62f}}, bar_high{{0.0f, 0.38f}, {1.0f, 0.38f}};
  switch (u) {
    case UO: return {{{0.50f, 0.10f}, {0.50f, 0.62f}}, bar_low};
    case UYO: return {{{0.36f, 0.10f}, {0.36f, 0.62f}}, {{0.64f, 0.10f}, {0.64f, 0.62f}}, bar_low};
    case UU: return {bar_high, {{0.50f, 0.38f}, {0.50f, 0.92f}}};
    case UYU: return {bar_high, {{0.36f, 0.38f}, {0.36f, 0.92f}}, {{0.64f, 0.38f}, {0.64f, 0.92f}}};
    case UEU: return {{{0.0f, 0.5f}, {1.0f, 0.5f}}};
    default: return {};
  }
}

Shape right_shape(int r) {  // in a tall, narrow box
  auto up = [](float x) { return Stroke{{x, 0.0f}, {x, 1.0f}}; };
  auto stub = [](float x0, float x1, float y) { return Stroke{{x0, y}, {x1, y}}; };
  switch (r) {
    case RA: return {up(0.38f), stub(0.38f, 0.90f, 0.48f)};
    case RYA: return {up(0.38f), stub(0.38f, 0.90f, 0.36f), stub(0.38f, 0.90f, 0.60f)};
    case REO: return {stub(0.10f, 0.62f, 0.48f), up(0.62f)};
    case RYEO: return {stub(0.10f, 0.62f, 0.36f), stub(0.10f, 0.62f, 0.60f), up(0.62f)};
    case RAE: return {up(0.30f), stub(0.30f, 0.62f, 0.48f), up(0.82f)};
    case RYAE: return {up(0.30f), stub(0.30f, 0.62f, 0.36f), stub(0.30f, 0.62f, 0.60f), up(0.82f)};
    case RE: return {stub(0.06f, 0.42f, 0.48f), up(0.42f), up(0.84f)};
    case RYE: return {stub(0.06f, 0.42f, 0.36f), stub(0.06f, 0.42f, 0.60f), up(0.42f), up(0.84f)};
    case RI: return {up(0.5f)};
    default: return {};
  }
}

struct Box {
  float x0, y0, x1, y1;
};

// The glyph being built: strokes in the whole syllable's unit box.
struct Glyph {
  std::vector<Stroke> strokes;
  void put(const Shape& shape, const Box& b) {
    for (const Stroke& s : shape) {
      Stroke t;
      for (const P& p : s) t.push_back({b.x0 + p.x * (b.x1 - b.x0), b.y0 + p.y * (b.y1 - b.y0)});
      strokes.push_back(std::move(t));
    }
  }
  // A consonant keeps something of its shape in a narrow or squat slot: ㅇ and ㅎ
  // stay round, the rest are stretched at most half again one way.
  void put_one(int c, const Box& b) {
    const float most = c == O || c == H ? 1.1f : 1.5f;
    const float w = b.x1 - b.x0, h = b.y1 - b.y0;
    Box f = b;
    if (w > h * most) f.x0 += 0.5f * (w - h * most), f.x1 -= 0.5f * (w - h * most);
    if (h > w * most) f.y0 += 0.5f * (h - w * most), f.y1 -= 0.5f * (h - w * most);
    put(consonant(c), f);
  }
  void put(const Cons& c, const Box& b) {
    if (c.b == kNone) return put_one(c.a, b);
    const float mid = 0.5f * (b.x0 + b.x1), gap = 0.04f * (b.x1 - b.x0);
    put_one(c.a, {b.x0, b.y0, mid - gap, b.y1});
    put_one(c.b, {mid + gap, b.y0, b.x1, b.y1});
  }
};

// One syllable from its parts (`final_` 0: none), in the standard layouts.
Glyph syllable(int initial, int vowel, int final_) {
  Glyph g;
  const Cons& l = kInitials[std::size_t(initial)];
  const Vowel& v = kVowels[std::size_t(vowel)];
  const bool has_final = final_ > 0;
  const bool w = wide(v.right);
  // A tall initial needs less room under a two-letter cluster; the bottom row's height.
  const float bottom = has_final ? 0.62f : 1.0f;
  if (v.under == kNoUnder) {  // the vowel to the right: ㅏ ㅓ ㅣ ...
    const float split = w ? 0.46f : 0.56f;
    g.put(l, {0.02f, has_final ? 0.04f : 0.12f, split - 0.02f, has_final ? 0.52f : 0.88f});
    g.put(right_shape(v.right), {split, 0.0f, 0.98f, bottom});
  } else if (v.right == kNoRight) {  // the vowel under: ㅗ ㅜ ㅡ ...
    if (has_final) {
      g.put(l, {0.20f, 0.0f, 0.80f, 0.30f});
      g.put(under_shape(v.under), {0.02f, 0.28f, 0.98f, 0.62f});
    } else {
      g.put(l, {0.16f, 0.02f, 0.84f, 0.50f});
      g.put(under_shape(v.under), {0.0f, 0.46f, 1.0f, 0.98f});
    }
  } else {  // both: ㅘ ㅝ ㅢ ...
    const float split = w ? 0.58f : 0.68f;
    if (has_final) {
      g.put(l, {0.06f, 0.0f, split - 0.08f, 0.30f});
      g.put(under_shape(v.under), {0.0f, 0.28f, split + 0.06f, 0.60f});
    } else {
      g.put(l, {0.06f, 0.02f, split - 0.08f, 0.48f});
      g.put(under_shape(v.under), {0.0f, 0.44f, split + 0.06f, 0.94f});
    }
    g.put(right_shape(v.right), {split, 0.0f, 0.98f, bottom});
  }
  if (has_final) g.put(kFinals[std::size_t(final_)], {0.14f, 0.66f, 0.86f, 0.98f});
  return g;
}

// A letter on its own (compatibility jamo), in the middle of the box.
Glyph letter(char32_t c) {
  Glyph g;
  if (c <= 0x314E) {
    g.put(kCompatConsonants[std::size_t(c - 0x3131)], {0.14f, 0.12f, 0.86f, 0.88f});
    return g;
  }
  const Vowel& v = kVowels[std::size_t(c - 0x314F)];
  if (v.under != kNoUnder && v.right != kNoRight) {
    const float split = wide(v.right) ? 0.52f : 0.62f;
    g.put(under_shape(v.under), {0.02f, 0.22f, split + 0.06f, 0.78f});
    g.put(right_shape(v.right), {split, 0.0f, 0.96f, 1.0f});
  } else if (v.under != kNoUnder) {
    g.put(under_shape(v.under), {0.04f, 0.14f, 0.96f, 0.86f});
  } else {
    g.put(right_shape(v.right), wide(v.right) ? Box{0.18f, 0.0f, 0.82f, 1.0f} : Box{0.28f, 0.0f, 0.72f, 1.0f});
  }
  return g;
}

// A syllable stands about as high as a kanji (vib/kanji.h: about 195 font units).
constexpr float kSize = 196.0f;

TmdObject object_of(const Glyph& g) {
  TmdObject o;
  for (const Stroke& s : g.strokes) {
    for (std::size_t i = 0; i < s.size(); ++i) {
      Vec3s v;
      v.x = std::int16_t(std::lround((s[i].x - 0.5f) * kSize));
      v.y = std::int16_t(std::lround((s[i].y - 0.5f) * kSize));
      o.vertices.push_back(v);
      if (i > 0) {
        TmdLine l;
        l.a = std::uint16_t(o.vertices.size() - 2), l.b = std::uint16_t(o.vertices.size() - 1);
        l.colour_a = l.colour_b = Rgb{255, 255, 255};
        o.lines.push_back(l);
      }
    }
  }
  return o;
}

bool is_syllable(char32_t c) { return c >= 0xAC00 && c <= 0xD7A3; }
bool is_letter(char32_t c) { return c >= 0x3131 && c <= 0x3163; }

}  // namespace

bool has_hangul(char32_t c) { return is_syllable(c) || is_letter(c); }

const TmdObject* hangul_object(char32_t c) {
  if (!has_hangul(c)) return nullptr;
  static std::mutex lock;
  static std::unordered_map<char32_t, TmdObject> made;  // (pointers to its elements stay valid)
  const std::lock_guard<std::mutex> hold(lock);
  if (const auto it = made.find(c); it != made.end()) return &it->second;
  Glyph g;
  if (is_syllable(c)) {
    const int s = int(c - 0xAC00);
    g = syllable(s / 588, s % 588 / 28, s % 28);
  } else {
    g = letter(c);
  }
  return &made.emplace(c, object_of(g)).first->second;
}

std::string compose_hangul(const std::string& utf8) {
  // Decode, put L V (T) runs together, encode again. Bytes that are not good UTF-8
  // pass through untouched when there is nothing to compose.
  std::vector<char32_t> cs;
  bool any = false;
  for (std::size_t i = 0; i < utf8.size();) {
    const auto b = static_cast<unsigned char>(utf8[i]);
    char32_t c = b;
    int extra = 0;
    if (b >= 0xF0) c = b & 0x07, extra = 3;
    else if (b >= 0xE0) c = b & 0x0F, extra = 2;
    else if (b >= 0xC0) c = b & 0x1F, extra = 1;
    ++i;
    for (int k = 0; k < extra && i < utf8.size(); ++k, ++i) c = (c << 6) | (static_cast<unsigned char>(utf8[i]) & 0x3F);
    if (c >= 0x1100 && c <= 0x11FF) any = true;
    cs.push_back(c);
  }
  if (!any) return utf8;
  std::vector<char32_t> out;
  for (std::size_t i = 0; i < cs.size(); ++i) {
    const char32_t c = cs[i];
    if (c >= 0x1100 && c <= 0x1112 && i + 1 < cs.size() && cs[i + 1] >= 0x1161 && cs[i + 1] <= 0x1175) {
      char32_t s = 0xAC00 + (c - 0x1100) * 588 + (cs[i + 1] - 0x1161) * 28;
      i += 1;
      if (i + 1 < cs.size() && cs[i + 1] >= 0x11A8 && cs[i + 1] <= 0x11C2) s += cs[++i] - 0x11A7;
      out.push_back(s);
    } else if (is_syllable(c) && (c - 0xAC00) % 28 == 0 && i + 1 < cs.size() && cs[i + 1] >= 0x11A8 && cs[i + 1] <= 0x11C2) {
      out.push_back(c + (cs[++i] - 0x11A7));  // a syllable with no final, then a final
    } else {
      out.push_back(c);
    }
  }
  std::string s;
  for (const char32_t c : out) {
    if (c < 0x80) s += char(c);
    else if (c < 0x800) s += char(0xC0 | (c >> 6)), s += char(0x80 | (c & 0x3F));
    else if (c < 0x10000) s += char(0xE0 | (c >> 12)), s += char(0x80 | ((c >> 6) & 0x3F)), s += char(0x80 | (c & 0x3F));
    else s += char(0xF0 | (c >> 18)), s += char(0x80 | ((c >> 12) & 0x3F)), s += char(0x80 | ((c >> 6) & 0x3F)), s += char(0x80 | (c & 0x3F));
  }
  return s;
}

}  // namespace vib
