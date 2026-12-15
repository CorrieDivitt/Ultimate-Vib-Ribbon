#pragma once
// Ours: Hangul (Korean) for the player's own music file and folder names (1.3.0, from
// feedback). The disc's fonts have none, and no stroke set like KanjiVG's is needed:
// every one of the 11,172 syllables is an initial consonant, a vowel and sometimes a
// final consonant, placed in one of a few standard layouts. So the 51 letters (jamo)
// are drawn here as a few straight lines each, in the line font's style, and each
// syllable is put together from them the first time it is asked for.
#include <cstddef>
#include <string>

#include "vib/tmd.h"

namespace vib {

// Whether `c` is Hangul we can draw: a syllable (U+AC00-U+D7A3) or a letter on its
// own (compatibility jamo U+3131-U+3163).
bool has_hangul(char32_t c);
// Its lines as a font object (centred on the origin, y down, white, about as big as
// a kanji: vib/kanji.h), built the first time it is asked for and kept; nullptr if
// `c` is not Hangul we can draw.
const TmdObject* hangul_object(char32_t c);
// `utf8` with decomposed Hangul (conjoining jamo U+1100-U+11FF, as names written on a
// Mac often hold them) put together into syllables; everything else as it was.
std::string compose_hangul(const std::string& utf8);

}  // namespace vib
