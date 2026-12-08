// cover.h - JPEG cover art to an RGB565 image in PSRAM.
#pragma once
#include <stdint.h>
#include <stddef.h>
// Returns a heap_caps buffer (caller frees) of w*h RGB565 pixels, or nullptr.
uint16_t* decodeCover(const uint8_t* jpg, size_t len, int* w, int* h);
