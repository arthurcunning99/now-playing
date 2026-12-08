#include "render.h"
#include <string.h>
#include <stdio.h>
#include <stdlib.h>

#include "fonts/np_inter_semibold_40.h"
#include "fonts/np_inter_regular_30.h"
#include "fonts/np_inter_bold_34.h"
#include "fonts/np_interdisp_black_72.h"
#include "fonts/np_caladea_italic_40.h"
#include "fonts/np_caladea_bolditalic_68.h"
#include "fonts/np_jbmono_xbold_52.h"
#include "fonts/np_jbmono_regular_32.h"

Theme themeForYear(int year) {
  if (year <= 0) return THEME_STANDARD;
  if (year < 1970) return THEME_5060;
  if (year < 1990) return THEME_7080;
  if (year < 2010) return THEME_9000;
  return THEME_1020;
}

const char* themeName(Theme t) {
  switch (t) {
    case THEME_5060: return "1950s-60s";
    case THEME_7080: return "1970s-80s";
    case THEME_9000: return "1990s-2000s";
    case THEME_1020: return "2010s-20s";
    default: return "standard";
  }
}

uint8_t contrastInk(uint8_t bar) {
  return (bar == INK_WHITE || bar == INK_YELLOW) ? INK_BLACK : INK_WHITE;
}

// ---------------------------------------------------------------- dithering
// Tuning: saturation boost (256 = none) and error damping (16 = full error).
static const int kSaturation = 330;
static const int kErrorKeep = 15;
// Percentage of the cover a coloured ink needs to colour the bars.
static const uint32_t kColourShare = 18;

static inline int clampi(int v, int lo, int hi) { return v < lo ? lo : v > hi ? hi : v; }

static inline uint8_t nearestInk(int r, int g, int b) {
  uint8_t best = 0;
  int bestD = 0x7FFFFFFF;
  for (uint8_t i = 0; i < INK_COUNT; i++) {
    int dr = r - kInkLooks[i].r, dg = g - kInkLooks[i].g, db = b - kInkLooks[i].b;
    int d = 3 * dr * dr + 4 * dg * dg + 2 * db * db;
    if (d < bestD) { bestD = d; best = i; }
  }
  return best;
}

static uint8_t voteInk(int r, int g, int b) {
  int mx = r > g ? (r > b ? r : b) : (g > b ? g : b);
  int mn = r < g ? (r < b ? r : b) : (g < b ? g : b);
  int d = mx - mn;
  // near-neutral (greys, beiges, skin in shadow) counts as black or white
  if (mx < 60 || d < 36 || d * 100 < mx * 28)
    return ((r * 77 + g * 150 + b * 29) >> 8) < 120 ? INK_BLACK : INK_WHITE;
  int hue;  // 0-359
  if (mx == r) hue = (60 * (g - b) / d + 360) % 360;
  else if (mx == g) hue = 60 * (b - r) / d + 120;
  else hue = 60 * (r - g) / d + 240;
  if (hue < 40 || hue >= 300) return INK_RED;   // reds, oranges, magentas
  if (hue < 70) return INK_YELLOW;
  if (hue < 165) return INK_GREEN;
  return INK_BLUE;                              // cyans, blues, purples
}

uint8_t ditherCover(Canvas& c, const uint16_t* src, int sw, int sh, int x0, int y0, int size,
                    uint32_t hist[INK_COUNT]) {
  uint32_t h[INK_COUNT] = {0};
  // error rows: [current/next][x][rgb], with one pixel of padding each side
  int16_t* err = (int16_t*)calloc((size_t)2 * (size + 2) * 3, sizeof(int16_t));
  int* sxIdx = (int*)malloc(sizeof(int) * size);
  uint8_t* sxFrac = (uint8_t*)malloc(size);
  if (!err || !sxIdx || !sxFrac) { free(err); free(sxIdx); free(sxFrac); return INK_WHITE; }
  for (int x = 0; x < size; x++) {
    int fx = ((2 * x + 1) * sw * 128) / size - 128;  // source x * 256, pixel centres
    if (fx < 0) fx = 0;
    sxIdx[x] = fx >> 8;
    sxFrac[x] = fx & 0xFF;
    if (sxIdx[x] >= sw - 1) { sxIdx[x] = sw - 2; sxFrac[x] = 255; }
  }
  const RGB& K = kInkLooks[INK_BLACK];
  const RGB& Wt = kInkLooks[INK_WHITE];

  for (int y = 0; y < size; y++) {
    int16_t* cur = err + ((y & 1) ? (size + 2) * 3 : 0);
    int16_t* nxt = err + ((y & 1) ? 0 : (size + 2) * 3);
    memset(nxt, 0, sizeof(int16_t) * (size + 2) * 3);
    int fy = ((2 * y + 1) * sh * 128) / size - 128;
    if (fy < 0) fy = 0;
    int sy = fy >> 8, wy = fy & 0xFF;
    if (sy >= sh - 1) { sy = sh - 2; wy = 255; }
    const uint16_t* r0 = src + (size_t)sy * sw;
    const uint16_t* r1 = r0 + sw;
    bool ltr = (y & 1) == 0;  // serpentine scan
    for (int i = 0; i < size; i++) {
      int x = ltr ? i : size - 1 - i;
      int sx = sxIdx[x], wx = sxFrac[x];
      int ch[3];
      uint16_t p[4] = {r0[sx], r0[sx + 1], r1[sx], r1[sx + 1]};
      int w[4] = {(256 - wx) * (256 - wy), wx * (256 - wy), (256 - wx) * wy, wx * wy};
      int rr = 0, gg = 0, bb = 0;
      for (int k = 0; k < 4; k++) {
        int pr = (p[k] >> 11) & 31, pg = (p[k] >> 5) & 63, pb = p[k] & 31;
        rr += ((pr << 3) | (pr >> 2)) * w[k];
        gg += ((pg << 2) | (pg >> 4)) * w[k];
        bb += ((pb << 3) | (pb >> 2)) * w[k];
      }
      ch[0] = rr >> 16; ch[1] = gg >> 16; ch[2] = bb >> 16;
      // gentle saturation boost around luminance
      int lum = (ch[0] * 77 + ch[1] * 150 + ch[2] * 29) >> 8;
      for (int k = 0; k < 3; k++) ch[k] = clampi(lum + (((ch[k] - lum) * kSaturation) >> 8), 0, 255);
      // the bar colour votes on a posterised view of the cover: near-neutral
      // pixels count as black or white, the rest as their nearest coloured ink
      if (((x | y) & 3) == 0) h[voteInk(ch[0], ch[1], ch[2])]++;
      // compress into the panel's black..white range
      ch[0] = K.r + ch[0] * (Wt.r - K.r) / 255;
      ch[1] = K.g + ch[1] * (Wt.g - K.g) / 255;
      ch[2] = K.b + ch[2] * (Wt.b - K.b) / 255;
      int16_t* e = cur + (x + 1) * 3;
      int v[3];
      for (int k = 0; k < 3; k++) v[k] = clampi(ch[k] + e[k], -40, 295);
      uint8_t ink = nearestInk(v[0], v[1], v[2]);
      c.set(x0 + x, y0 + y, ink);

      const RGB& L = kInkLooks[ink];
      int q[3] = {(v[0] - L.r) * kErrorKeep / 16, (v[1] - L.g) * kErrorKeep / 16, (v[2] - L.b) * kErrorKeep / 16};
      int dir = ltr ? 1 : -1;
      int16_t* ahead = cur + (x + 1 + dir) * 3;
      int16_t* below = nxt + (x + 1) * 3;
      int16_t* belowAhead = nxt + (x + 1 + dir) * 3;
      int16_t* belowBehind = nxt + (x + 1 - dir) * 3;
      for (int k = 0; k < 3; k++) {
        ahead[k] += q[k] * 7 / 16;
        belowBehind[k] += q[k] * 3 / 16;
        below[k] += q[k] * 5 / 16;
        belowAhead[k] += q[k] * 1 / 16;
      }
    }
  }
  free(err); free(sxIdx); free(sxFrac);
  // a coloured ink wins if it covers a fair share of the cover; otherwise the
  // bars are black or white, whichever dominates
  uint32_t total = 0;
  for (uint8_t i = 0; i < INK_COUNT; i++) total += h[i];
  uint8_t col = INK_YELLOW;
  for (uint8_t i = INK_YELLOW; i < INK_COUNT; i++) if (h[i] > h[col]) col = i;
  uint8_t dom = h[INK_BLACK] > h[INK_WHITE] ? INK_BLACK : INK_WHITE;
  if (total && h[col] * 100 >= total * kColourShare) dom = col;
  if (hist) memcpy(hist, h, sizeof(h));
  return dom;
}

// ---------------------------------------------------------------- layout
static const int M = 64;                 // side margin
static const int TW = Canvas::W - 2 * M;  // text width
static const int BOT = kCoverTop + kCoverSize;  // 1400

static void drawThemedText(Canvas& c, Theme t, uint8_t bar, const char* artistL1, const char* albumL1, int year) {
  uint8_t fg = contrastInk(bar);
  char artistCaps[200], albumCaps[220], yearStr[12] = "", albumYear[240];
  strncpy(artistCaps, artistL1, sizeof(artistCaps) - 1); artistCaps[sizeof(artistCaps) - 1] = 0;
  upperLatin1(artistCaps);
  strncpy(albumCaps, albumL1, sizeof(albumCaps) - 1); albumCaps[sizeof(albumCaps) - 1] = 0;
  upperLatin1(albumCaps);
  if (year > 0) snprintf(yearStr, sizeof(yearStr), "%d", year);
  if (year > 0) snprintf(albumYear, sizeof(albumYear), "%s  \xB7  %d", albumL1, year);
  else snprintf(albumYear, sizeof(albumYear), "%s", albumL1);

  switch (t) {
    case THEME_5060: {  // liner notes: big black caps left, heavy rules
      c.drawFitted(np_interdisp_black_72, artistCaps, M, 132, fg, TW, Canvas::LEFT, 2);
      c.fillRect(M, 166, TW, 8, fg);
      c.fillRect(M, BOT + 34, TW, 4, fg);
      int yw = year > 0 ? c.textWidth(np_inter_bold_34, yearStr, 4) : 0;
      c.drawFitted(np_inter_bold_34, albumCaps, M, BOT + 110, fg, TW - yw - 40, Canvas::LEFT, 4);
      if (year > 0) c.drawText(np_inter_bold_34, yearStr, Canvas::W - M - yw, BOT + 110, fg, 4);
      break;
    }
    case THEME_7080: {  // gatefold: italic serif centred, four-ink stripe
      c.drawFitted(np_caladea_bolditalic_68, artistL1, Canvas::W / 2, 128, fg, TW, Canvas::CENTER);
      const uint8_t stripe[4] = {INK_RED, INK_YELLOW, INK_GREEN, INK_BLUE};
      for (int i = 0; i < 4; i++) {
        uint8_t s = stripe[i] == bar ? fg : stripe[i];
        c.fillRect(0, BOT + 22 + i * 7, Canvas::W, 7, s);
      }
      c.drawFitted(np_caladea_italic_40, albumYear, Canvas::W / 2, BOT + 128, fg, TW, Canvas::CENTER);
      break;
    }
    case THEME_9000: {  // fanzine: mono caps, reversed year block
      c.drawFitted(np_jbmono_xbold_52, artistCaps, M, 124, fg, TW, Canvas::LEFT, 6);
      int blockW = 0;
      if (year > 0) {
        blockW = c.textWidth(np_jbmono_xbold_52, yearStr, 4) + 36;
        c.fillRect(Canvas::W - M - blockW, BOT + 58, blockW, 76, fg);
        c.drawText(np_jbmono_xbold_52, yearStr, Canvas::W - M - blockW + 18, BOT + 116, bar, 4);
      }
      c.drawFitted(np_jbmono_regular_32, albumL1, M, BOT + 110, fg, TW - blockW - 40, Canvas::LEFT, 2);
      break;
    }
    case THEME_1020: {  // quiet: tracked capitals, hairlines
      c.drawFitted(np_inter_semibold_40, artistCaps, Canvas::W / 2, 114, fg, TW, Canvas::CENTER, 14);
      c.fillRect(Canvas::W / 2 - 60, 172, 120, 2, fg);
      c.fillRect(Canvas::W / 2 - 60, BOT + 26, 120, 2, fg);
      c.drawFitted(np_inter_regular_30, albumCaps, Canvas::W / 2, BOT + 96, fg, TW, Canvas::CENTER, 8);
      if (year > 0) c.drawText(np_inter_regular_30, yearStr,
                               Canvas::W / 2 - c.textWidth(np_inter_regular_30, yearStr, 8) / 2, BOT + 150, fg, 8);
      break;
    }
    default: {  // standard: spaced caps artist, italic album, keyline at 185
      c.drawFitted(np_inter_semibold_40, artistCaps, Canvas::W / 2, 118, fg, TW, Canvas::CENTER, 10);
      c.fillRect(M, 185, TW, 2, fg);
      c.drawFitted(np_caladea_italic_40, albumYear, Canvas::W / 2, BOT + 112, fg, TW, Canvas::CENTER);
      break;
    }
  }
}

void renderNowPlaying(Canvas& c, const uint16_t* src, int sw, int sh, const TrackInfo& info,
                      const RenderOptions& opt) {
  char artist[160], album[200];
  toLatin1(info.artist, artist, sizeof(artist));
  toLatin1(info.album, album, sizeof(album));
  uint8_t bar;
  if (src && sw >= 2 && sh >= 2) {
    bar = ditherCover(c, src, sw, sh, 0, kCoverTop, kCoverSize, nullptr);
  } else {
    // no artwork: a typographic sleeve
    bar = INK_BLACK;
    c.fillRect(0, kCoverTop, Canvas::W, kCoverSize, INK_WHITE);
    c.drawFitted(np_caladea_bolditalic_68, album[0] ? album : "Now playing", Canvas::W / 2,
                 kCoverTop + kCoverSize / 2, INK_BLACK, TW, Canvas::CENTER);
  }
  c.fillRect(0, 0, Canvas::W, kBarH, bar);
  c.fillRect(0, BOT, Canvas::W, Canvas::H - BOT, bar);
  if (!opt.showText) return;
  Theme t = opt.themeOverride >= 0 && opt.themeOverride < THEME_COUNT
                ? (Theme)opt.themeOverride
                : (info.isEpisode ? THEME_STANDARD : themeForYear(info.year));
  drawThemedText(c, t, bar, artist, album, info.isEpisode ? 0 : info.year);
}

void renderMessage(Canvas& c, const char* title, const char* const* lines, int nLines) {
  c.fill(INK_WHITE);
  c.fillRect(0, 0, Canvas::W, kBarH, INK_BLACK);
  c.fillRect(0, Canvas::H - kBarH, Canvas::W, kBarH, INK_BLACK);
  c.drawFitted(np_inter_semibold_40, "NOW PLAYING", Canvas::W / 2, 118, INK_WHITE, TW, Canvas::CENTER, 14);
  c.fillRect(M, 360, 120, 10, INK_RED);
  char buf[220];
  toLatin1(title, buf, sizeof(buf));
  c.drawFitted(np_caladea_bolditalic_68, buf, M, 470, INK_BLACK, TW, Canvas::LEFT);
  int y = 580;
  for (int i = 0; i < nLines; i++) {
    toLatin1(lines[i], buf, sizeof(buf));
    if (buf[0] == '>') {  // highlighted line, e.g. a web address
      c.drawFitted(np_jbmono_xbold_52, buf + 1, M, y + 10, INK_BLUE, TW, Canvas::LEFT);
      y += 90;
    } else {
      c.drawFitted(np_inter_semibold_40, buf, M, y, INK_BLACK, TW, Canvas::LEFT);
      y += 64;
    }
  }
}
