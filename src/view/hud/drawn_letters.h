// Letters the console's font lacks, drawn for this program in the manner of that font (they come from no disc): the
// Cyrillic ones without a twin among the Latin, the marks over and under letters, and a few signs.
#pragma once

#include "view/hud/letter_shapes.h"

namespace blasto::view {

struct DrawnLetter {
    LetterShape shape;  // 31 units high, as the cells of the large font
    float width = 0.f;  // of its cell
};

inline constexpr char32_t kSmallE = U'\uE045', kSmallComma = U'\uE02C';

// nullptr: there is none. Capitals only.
const DrawnLetter* drawn_letter(char32_t c);

// The Latin letter or digit that has the same shape as `c`: 'A' for the Cyrillic one. `mirrored`: seen in a mirror.
struct Twin {
    char32_t c = 0;
    bool mirrored = false;
};
Twin twin_of(char32_t c);

// A letter with a mark, taken apart: 'E' and U+0301 for É. Capitals only; {} for any other character.
struct Marked {
    char32_t base = 0, mark = 0;
};
Marked marked_letter(char32_t c);

// Capital letters of the Latin and Cyrillic alphabets; other characters come back as they are.
char32_t to_capital(char32_t c);

}  // namespace blasto::view
