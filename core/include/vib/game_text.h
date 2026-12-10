#pragma once
// The game's on-screen words and its line font's character table, read from the
// player's own MAIN_G.EXE when the game starts. None of the game's text is kept in
// this project: only where it sits in the PAL program (SCES-02873), and each place
// is checked before it is used.
#include <array>
#include <cstdint>
#include <string>
#include <vector>

#include "vib/bytes.h"

namespace vib {

class GameText {
 public:
  // The original's languages, in its order.
  enum Language { kGerman, kEnglish, kSpanish, kFrench, kItalian, kJapanese, kLanguages };
  // The lists the results screens draw from.
  enum class List {
    CourseNames,   // 5 a language: the three courses, then the two speed courses
    Bonus,         // 3: the bonus coming, the bonus earned, the total (%d)
    Comments,      // 4: Vibri's comment when a cleared course wins no medal
    MedalSteps,    // 10: one per step of the medal sequence (%s the course, %d the score)
    FailComments,  // 5: her reactions to losing (the last follows the third)
    EndWords,      // 2: game over, time up
    SpeedTime,     // 3: a speed course's time (%d seconds), in two parts; Japanese uses all three (others leave the third empty)
  };

  // Throws FormatError if `exe` is not the PAL program this layout belongs to.
  static GameText from_exe(ByteView exe);

  const std::string& get(List list, int index, int language = kEnglish) const;
  // The font object of character `c`; `second` is its second form (after '~').
  int object_for(unsigned char c, bool second) const;
  // The Japanese line font's object (01_FONT.TMD) for byte `c`, a half-width
  // katakana as the original's Japanese text writes it (JIS X 0201, 0xA1 to 0xDF,
  // the voicing marks 0xDE and 0xDF included). -1 for any other byte.
  int kana_object_for(unsigned char c) const;

 private:
  std::array<std::vector<std::string>, 7> lists_;  // [list][language * count + index]
  std::array<std::uint8_t, 148> objects_{};
  std::array<std::uint8_t, 80> kana_objects_{};  // [c - 0x30] for '0'..'?', [c - 0x90] for 0xA0..0xDF
};

// `format` with its first %d replaced by `number` and its first %s by `text`.
// (The words come from a file, so they are never given to printf.)
std::string fill_in(const std::string& format, int number, const std::string& text = {});

}  // namespace vib
