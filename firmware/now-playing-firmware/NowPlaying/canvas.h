// canvas.h - a 1200 x 1600 frame in the six Spectra 6 inks, one byte per pixel.
// Everything is drawn here first, then copied to the panel in one go. Plain
// C++, so the same code runs on the board and in the desktop preview tool.
#pragma once
#include <stdint.h>
#include <stddef.h>
#include "npfont.h"

enum Ink : uint8_t { INK_BLACK = 0, INK_WHITE, INK_YELLOW, INK_RED, INK_BLUE, INK_GREEN, INK_COUNT };

// How each ink is commanded on the panel (RGB565 values the library maps exactly).
extern const uint16_t kInkRGB565[INK_COUNT];
// How each ink actually looks on paper (used for dithering and previews).
struct RGB { uint8_t r, g, b; };
extern const RGB kInkLooks[INK_COUNT];

class Canvas {
 public:
  static const int W = 1200, H = 1600;
  bool begin();                      // allocates W*H bytes (PSRAM on the board)
  void end();
  uint8_t* data() { return px_; }
  uint8_t get(int x, int y) const { return px_[y * W + x]; }
  void set(int x, int y, uint8_t ink) {
    if ((unsigned)x < (unsigned)W && (unsigned)y < (unsigned)H) px_[y * W + x] = ink;
  }
  void fill(uint8_t ink);
  void fillRect(int x, int y, int w, int h, uint8_t ink);

  // Text. Strings are Latin-1 (use toLatin1() on UTF-8 from Spotify).
  // tracking = extra pixels between letters. Returns the drawn width.
  int textWidth(const NPFont& f, const char* s, int tracking = 0) const;
  int drawText(const NPFont& f, const char* s, int x, int baseline, uint8_t ink, int tracking = 0);
  enum Align { LEFT, CENTER, RIGHT };
  // Draws text aligned at x, shrinking tracking and then truncating with "..."
  // so it never exceeds maxWidth.
  int drawFitted(const NPFont& f, const char* s, int x, int baseline, uint8_t ink,
                 int maxWidth, Align align, int tracking = 0);

 private:
  uint8_t* px_ = nullptr;
  int drawGlyph(const NPFont& f, uint8_t c, int x, int baseline, uint8_t ink);
};

// UTF-8 -> Latin-1, with common typographic characters and Central European
// letters folded to their nearest Latin-1 form. Characters that cannot be
// shown (for example Japanese or Cyrillic) are dropped. Returns output length.
size_t toLatin1(const char* utf8, char* out, size_t outSize);
// Upper-cases Latin-1 in place (keeps accents: e-acute becomes E-acute).
void upperLatin1(char* s);
