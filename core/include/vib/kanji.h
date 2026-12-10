#pragma once
// Ours: kanji for the player's own music file and folder names. The disc's fonts have
// Latin letters and katakana only, so kanji are drawn from KanjiVG's strokes, thinned
// to a few straight lines each (core/data/kanji; CC BY-SA 3.0, see its README), built
// into the program.
#include <cstddef>

#include "vib/tmd.h"

namespace vib {

// The whole KanjiVG box across, in font units. Its kanji fill about 85% of it, so
// they stand about 195 high, a little over the disc's letters (178): a kanji's
// detail needs the room more than a letter does.
constexpr float kKanjiBox = 230.0f;

// Whether `c` is a kanji we can draw.
bool has_kanji(char32_t c);
// Its lines as a font object (centred on the origin, y down, white), built the first
// time it is asked for and kept; nullptr if `c` is not one we have.
const TmdObject* kanji_object(char32_t c);
// How many kanji there are (6,702 from KanjiVG commit 9b39713).
std::size_t kanji_count();

}  // namespace vib
