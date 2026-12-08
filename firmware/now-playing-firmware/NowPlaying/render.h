// render.h - turns a cover and its details into a finished frame.
#pragma once
#include "canvas.h"

enum Theme : uint8_t {
  THEME_STANDARD = 0,  // no year known (podcasts, odd releases)
  THEME_5060,          // 1950s-60s: jazz liner notes, heavy black caps, rules
  THEME_7080,          // 1970s-80s: gatefold italic serif, four-ink stripe
  THEME_9000,          // 1990s-2000s: fanzine monospace, reversed year block
  THEME_1020,          // 2010s-20s: quiet tracked capitals, hairline keylines
  THEME_COUNT
};
Theme themeForYear(int year);
const char* themeName(Theme t);

struct TrackInfo {
  char albumKey[64];     // Spotify album id (or show id for podcasts); redraw when it changes
  char artist[160];      // UTF-8, as Spotify sends it
  char album[200];       // UTF-8
  int year;              // 0 if unknown
  bool isEpisode;
  char imageUrl[200];    // largest cover image
};

struct RenderOptions {
  bool showText = true;  // false = colour bars only, no words
  int themeOverride = -1;  // -1 = follow the release year
};

// Layout constants (portrait panel, pixels)
static const int kCoverTop = 200, kCoverSize = 1200, kBarH = 200;

// Floyd-Steinberg dithers an RGB565 image (any size) scaled to size x size at
// (x0, y0). Writes a vote count per ink (posterised cover) into hist if given. Returns the dominant ink.
uint8_t ditherCover(Canvas& c, const uint16_t* src, int sw, int sh, int x0, int y0, int size,
                    uint32_t hist[INK_COUNT]);

// Full frame: cover centred, bars above and below in the cover's main ink,
// artist / album / year in the decade theme. src may be null (no artwork):
// then a typographic placeholder is drawn.
void renderNowPlaying(Canvas& c, const uint16_t* src, int sw, int sh, const TrackInfo& info,
                      const RenderOptions& opt);

// Plain information screen used for setup steps and errors.
void renderMessage(Canvas& c, const char* title, const char* const* lines, int nLines);

// Text ink that reads well on a bar of the given ink.
uint8_t contrastInk(uint8_t bar);
