// Our settings panel's text: UTF-8 to the line font's codes.
#include <cstdlib>

#include "test.h"
#include "vib/hangul.h"
#include "vib/kanji.h"
#include "vib/settings_panel.h"

using namespace vib;

TEST(settings_words_turn_into_the_fonts_codes) {
  CHECK(to_font_text("Zoom") == "Zoom");
  CHECK(to_font_text("Wackelgröße") == "Wackelgr~c~He");
  CHECK(to_font_text("¿Sí?") == "~nS~T?");
  CHECK(to_font_text("Épaisseur derrière") == "~Lpaisseur derri~Nre");
  CHECK(to_font_text("Ángulo, línea, canción, tamaño") == "~Bngulo, l~Tnea, canci~bn, tama~Vo");
  CHECK(to_font_text("Sì, più") == "S~S, pi~g");
  CHECK(to_font_text("cœur") == "c?ur");  // not in the font
  CHECK(to_font_text("C:\\Music/My_Album [2] +1") == "C:\\Music/My_Album [2] +1");  // drawn by us
  CHECK(to_font_text("a#b~c%") == "a?b?c?");  // neither (and a plain ~ would mean an accent)
}

TEST(kana_turn_into_the_japanese_fonts_codes) {
  // Katakana as the original's half-width codes; voiced sounds as the kana, then the mark.
  CHECK(to_font_text("カタカナ") == "\xB6\xC0\xB6\xC5");
  CHECK(to_font_text("ガパヴ") == "\xB6\xDE\xCA\xDF\xB3\xDE");
  CHECK(to_font_text("ッャュョァ") == "\xAF\xAC\xAD\xAE\xA7");  // small kana
  CHECK(to_font_text("ヲン") == "\xA6\xDD");
  // Hiragana as the matching katakana (the disc's font has no hiragana).
  CHECK(to_font_text("ひらがな") == to_font_text("ヒラガナ"));
  CHECK(to_font_text("ぱ") == "\xCA\xDF");
  // A voiced kana split in two (macOS file names) reads the same as the whole one.
  CHECK(to_font_text("か\u3099") == to_font_text("が"));
  // Half-width katakana pass as they are.
  CHECK(to_font_text("ｳﾒｺｰｽ") == "\xB3\xD2\xBA\xB0\xBD");
  // Japanese signs and full-width letters.
  CHECK(to_font_text("「ヴィブリボン」、ー。・") == "\xA2\xB3\xDE\xA8\xCC\xDE\xD8\xCE\xDE\xDD\xA3\xA4\xB0\xA1\xA5");
  CHECK(to_font_text("ＳＶ　１２.mp3") == "SV 12.mp3");
  // Kanji: our code for each (drawn from the KanjiVG strokes).
  CHECK(to_font_text("花の歌.mp3") == kanji_code(U'花') + "\xC9" + kanji_code(U'歌') + ".mp3");
  CHECK(to_font_text("～") == "-");  // the wave dash (a plain ~ would mean an accent to the font)
  // Dashes, minus signs and curly quotes as the font's own.
  CHECK(to_font_text("a–b—c―d−e〜f") == "a-b-c-d-e-f");
  CHECK(to_font_text("Don’t ‘x’") == "Don't 'x'");
  CHECK(is_kana_code(0xA1) && is_kana_code(0xDF) && !is_kana_code(0xA0) && !is_kana_code('A'));
  CHECK(is_voicing_mark(0xDE) && is_voicing_mark(0xDF) && !is_voicing_mark(0xDD));
}

TEST(kanji_turn_into_our_codes_and_lines) {
  CHECK(kanji_code(U'花') == "\x80\xF8\xF2\xFB\xF1");  // U+82B1, a hex digit a byte
  CHECK(kanji_in(kanji_code(U'鬱'), 0) == U'鬱' && kanji_in("\x80\xF8", 0) == 0);
  CHECK(to_font_text("東京々") == kanji_code(U'東') + kanji_code(U'京') + kanji_code(U'々'));
  CHECK(to_font_text("\xF0\xA0\xAE\x9F") == "?");  // U+20B9F, outside the kanji we have
  CHECK(!has_kanji(U'A') && !has_kanji(U'カ') && has_kanji(U'一'));
  // Every kanji in the file builds, inside its box.
  std::size_t n = 0;
  bool inside = true;
  for (char32_t c = 0x3000; c <= 0xFFFF; ++c) {
    if (!has_kanji(c)) continue;
    const TmdObject* o = kanji_object(c);
    if (!o) continue;
    ++n;
    for (const Vec3s& v : o->vertices) inside = inside && std::abs(v.x) <= 115 && std::abs(v.y) <= 115;  // (kKanjiBox / 2)
  }
  CHECK(kanji_count() == 6702 && n == kanji_count() && inside);
  CHECK(kanji_object(U'一')->lines.size() == 1);  // one stroke, straight
  CHECK(kanji_object(U'A') == nullptr);
}

TEST(hangul_turns_into_our_codes_and_lines) {
  // Korean names (feedback, 1.3.0): each syllable and lone letter as a kanji code.
  CHECK(to_font_text("사랑해.mp3") == kanji_code(U'사') + kanji_code(U'랑') + kanji_code(U'해') + ".mp3");
  CHECK(to_font_text("ㅋㅋ") == kanji_code(U'ㅋ') + kanji_code(U'ㅋ'));
  CHECK(has_hangul(U'가') && has_hangul(U'힣') && has_hangul(U'ㄱ') && has_hangul(U'ㅣ'));
  CHECK(!has_hangul(U'A') && !has_hangul(U'花') && !has_hangul(U'ㆎ') && !has_kanji(U'가'));
  // Decomposed (a Mac's file names): letters put together into the same syllables.
  CHECK(compose_hangul("한국") == "한국");
  CHECK(compose_hangul("사") == "사" && compose_hangul("abc") == "abc");
  CHECK(compose_hangul("각") == "각");  // a syllable, then a final
  CHECK(to_font_text("한") == to_font_text("한"));
  // Every syllable and letter builds, inside the kanji's box, as one or more lines.
  bool all = true;
  for (char32_t c = 0x3131; c <= 0xD7A3; c = c == 0x3163 ? 0xAC00 : c + 1) {
    const TmdObject* o = hangul_object(c);
    all = all && o && !o->lines.empty();
    if (o) for (const Vec3s& v : o->vertices) all = all && std::abs(v.x) <= 115 && std::abs(v.y) <= 115;
  }
  CHECK(all);
  // Parts in their places: ㅇ (a ring) and ㅏ (two lines) make 아; with ㄴ under, 안.
  CHECK(hangul_object(U'ㅣ')->lines.size() == 1);
  CHECK(hangul_object(U'안')->lines.size() == hangul_object(U'아')->lines.size() + 2);
  CHECK(hangul_object(U'A') == nullptr);
}
