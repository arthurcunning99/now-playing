#include "canvas.h"
#include <string.h>
#include <stdio.h>
#include <stdlib.h>
#ifdef ARDUINO
#include <Arduino.h>
#include <esp_heap_caps.h>
#define NP_ALLOC(n) heap_caps_malloc((n), MALLOC_CAP_SPIRAM)
#else
#define NP_ALLOC(n) malloc(n)
#endif

const uint16_t kInkRGB565[INK_COUNT] = {0x0000, 0xFFFF, 0xFFE0, 0xF800, 0x001F, 0x07E0};
// Approximate printed colours of Spectra 6 inks under kitchen light. The panel
// "white" is a light grey. Tune these if dithered covers look off on your panel.
const RGB kInkLooks[INK_COUNT] = {
    {30, 30, 34},     // black
    {205, 205, 198},  // white (light grey paper)
    {222, 200, 40},   // yellow
    {168, 42, 38},    // red
    {42, 72, 150},    // blue
    {54, 102, 72},    // green
};

bool Canvas::begin() {
  if (!px_) px_ = (uint8_t*)NP_ALLOC((size_t)W * H);
  return px_ != nullptr;
}
void Canvas::end() { free(px_); px_ = nullptr; }
void Canvas::fill(uint8_t ink) { memset(px_, ink, (size_t)W * H); }

void Canvas::fillRect(int x, int y, int w, int h, uint8_t ink) {
  if (x < 0) { w += x; x = 0; }
  if (y < 0) { h += y; y = 0; }
  if (x + w > W) w = W - x;
  if (y + h > H) h = H - y;
  if (w <= 0 || h <= 0) return;
  for (int yy = y; yy < y + h; yy++) memset(px_ + yy * W + x, ink, w);
}

static inline const NPGlyph* glyphFor(const NPFont& f, uint8_t c) {
  if (c < f.first || c > f.last) c = '?';
  return &f.glyphs[c - f.first];
}

int Canvas::drawGlyph(const NPFont& f, uint8_t c, int x, int baseline, uint8_t ink) {
  const NPGlyph* g = glyphFor(f, c);
  const uint8_t* bm = f.bitmap + g->bitmapOffset;
  int bit = 0;
  uint8_t bits = 0;
  for (int yy = 0; yy < g->height; yy++) {
    for (int xx = 0; xx < g->width; xx++) {
      if ((bit & 7) == 0) bits = bm[bit >> 3];
      if (bits & 0x80) set(x + g->xOffset + xx, baseline + g->yOffset + yy, ink);
      bits <<= 1;
      bit++;
    }
  }
  return g->xAdvance;
}

int Canvas::textWidth(const NPFont& f, const char* s, int tracking) const {
  int w = 0, n = 0;
  for (const uint8_t* p = (const uint8_t*)s; *p; p++, n++) w += glyphFor(f, *p)->xAdvance;
  return n ? w + tracking * (n - 1) : 0;
}

int Canvas::drawText(const NPFont& f, const char* s, int x, int baseline, uint8_t ink, int tracking) {
  int x0 = x;
  for (const uint8_t* p = (const uint8_t*)s; *p; p++) {
    x += drawGlyph(f, *p, x, baseline, ink);
    if (p[1]) x += tracking;
  }
  return x - x0;
}

int Canvas::drawFitted(const NPFont& f, const char* s, int x, int baseline, uint8_t ink,
                       int maxWidth, Align align, int tracking) {
  char buf[200];
  strncpy(buf, s, sizeof(buf) - 1);
  buf[sizeof(buf) - 1] = 0;
  int t = tracking;
  while (t > 0 && textWidth(f, buf, t) > maxWidth) t--;
  if (textWidth(f, buf, t) > maxWidth) {
    size_t n = strlen(buf);
    while (n > 1) {
      n--;
      while (n > 0 && buf[n - 1] == ' ') n--;  // no space before the dots
      buf[n] = 0;
      char tmp[204];
      snprintf(tmp, sizeof(tmp), "%s...", buf);
      if (textWidth(f, tmp, t) <= maxWidth) { strcpy(buf, tmp); break; }
    }
  }
  int w = textWidth(f, buf, t);
  int left = align == LEFT ? x : align == CENTER ? x - w / 2 : x - w;
  return drawText(f, buf, left, baseline, ink, t);
}

// ---- UTF-8 handling ----
struct Fold { uint16_t cp; const char* to; };
static const Fold kFolds[] = {
    {0x2018, "'"}, {0x2019, "'"}, {0x201A, ","}, {0x201C, "\""}, {0x201D, "\""}, {0x201E, "\""},
    {0x2013, "-"}, {0x2014, "-"}, {0x2010, "-"}, {0x2026, "..."}, {0x2022, "\xB7"}, {0x00A0, " "},
    {0x0141, "L"}, {0x0142, "l"}, {0x0150, "\xD6"}, {0x0151, "\xF6"}, {0x0170, "\xDC"}, {0x0171, "\xFC"},
    {0x010C, "C"}, {0x010D, "c"}, {0x0106, "C"}, {0x0107, "c"}, {0x0160, "S"}, {0x0161, "s"},
    {0x015A, "S"}, {0x015B, "s"}, {0x015E, "S"}, {0x015F, "s"}, {0x017D, "Z"}, {0x017E, "z"},
    {0x0179, "Z"}, {0x017A, "z"}, {0x017B, "Z"}, {0x017C, "z"}, {0x0158, "R"}, {0x0159, "r"},
    {0x0118, "E"}, {0x0119, "e"}, {0x011A, "E"}, {0x011B, "e"}, {0x0104, "A"}, {0x0105, "a"},
    {0x0143, "N"}, {0x0144, "n"}, {0x0147, "N"}, {0x0148, "n"}, {0x011E, "G"}, {0x011F, "g"},
    {0x0130, "I"}, {0x0131, "i"}, {0x010E, "D"}, {0x010F, "d"}, {0x0164, "T"}, {0x0165, "t"},
    {0x016E, "U"}, {0x016F, "u"}, {0x0100, "A"}, {0x0101, "a"}, {0x0112, "E"}, {0x0113, "e"},
    {0x012A, "I"}, {0x012B, "i"}, {0x014C, "O"}, {0x014D, "o"}, {0x016A, "U"}, {0x016B, "u"},
    {0x0152, "OE"}, {0x0153, "oe"}, {0x2122, ""}, {0x2605, "*"}, {0x2606, "*"},
};

size_t toLatin1(const char* in, char* out, size_t outSize) {
  size_t o = 0;
  const uint8_t* p = (const uint8_t*)in;
  while (*p && o + 1 < outSize) {
    uint32_t cp;
    int extra;
    if (*p < 0x80) { cp = *p; extra = 0; }
    else if ((*p & 0xE0) == 0xC0) { cp = *p & 0x1F; extra = 1; }
    else if ((*p & 0xF0) == 0xE0) { cp = *p & 0x0F; extra = 2; }
    else if ((*p & 0xF8) == 0xF0) { cp = *p & 0x07; extra = 3; }
    else { p++; continue; }
    p++;
    bool bad = false;
    for (int i = 0; i < extra; i++) {
      if ((*p & 0xC0) != 0x80) { bad = true; break; }
      cp = (cp << 6) | (*p++ & 0x3F);
    }
    if (bad) continue;
    if (cp < 0x20) continue;
    const char* rep = nullptr;
    for (const Fold& f : kFolds) if (f.cp == cp) { rep = f.to; break; }
    if (rep) {
      for (; *rep && o + 1 < outSize; rep++) out[o++] = *rep;
    } else if (cp <= 0xFF && !(cp >= 0x7F && cp < 0xA0)) {
      out[o++] = (char)cp;
    }  // else: not representable, dropped
  }
  out[o] = 0;
  // collapse double spaces left by dropped characters, trim ends
  size_t w = 0;
  for (size_t r = 0; r < o; r++) {
    if (out[r] == ' ' && (w == 0 || out[w - 1] == ' ')) continue;
    out[w++] = out[r];
  }
  while (w && out[w - 1] == ' ') w--;
  out[w] = 0;
  return w;
}

void upperLatin1(char* s) {
  for (uint8_t* p = (uint8_t*)s; *p; p++) {
    if (*p >= 'a' && *p <= 'z') *p -= 32;
    else if (*p >= 0xE0 && *p <= 0xFE && *p != 0xF7) *p -= 32;  // a-grave..thorn
  }
}
