#pragma once
#include "ui/screen.h"

// For the picture of the main page in the settings.

// Something to look at in the places of the chosen layout that have nothing to
// show at the moment.
void addSamples(State &s, Minutes now);

// A frame as a BMP file: this header, and then the frame after toBitmap().
constexpr int BITMAP_HEADER = 14 + 40 + 16 * 4;
void bitmapHeader(uint8_t (&out)[BITMAP_HEADER], bool dark);
void toBitmap(uint8_t *frame);
