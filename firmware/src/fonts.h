#pragma once
#include <stdint.h>

struct Glyph {
    uint16_t code;                  // Unicode
    uint32_t offset;                // in Font::pixels
    uint16_t advance;               // 1/16 px
    int16_t left, top;              // from the pen; top is above the baseline
    uint8_t width, height;
};

struct Font {
    const Glyph *glyphs;            // sorted by code
    int count;
    const uint8_t *pixels;          // 4 bits each, the first in the low half
};

extern const Font medium24, medium26, medium32;
extern const Font bold24, bold26, bold28, bold30, bold32, bold44, bold120;
