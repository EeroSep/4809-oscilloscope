#ifndef CHARACTERS_H
#define CHARACTERS_H

#include <stdint.h>

#define CHAR_WIDTH 5

// Returns the 5 column bytes for c, or a blank glyph if c is not in the font
// (for example space). 'u' is drawn as µ, so "us" shows as µs.
const uint8_t* get_glyph(char c);

#endif
