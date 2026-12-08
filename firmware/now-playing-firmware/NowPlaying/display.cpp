#include "display.h"
#include <Arduino.h>
#include <Seeed_GFX.h>

// The EE02 + 13.3" Spectra 6 panel, as listed in Seeed_GFX2's product catalog.
static Seeed_GFX epaper(Seeed_Product::Seeed_ePaper_13INCH3_C);
static bool started = false;

bool displayShow(Canvas& c) {
  if (!started) {
    if (!epaper.begin()) {
      Serial.printf("[display] begin failed: %s\n", epaper.lastResult().message);
      return false;
    }
    epaper.setRotation(0);  // native portrait, 1200 x 1600
    started = true;
  }
  if (epaper.width() != Canvas::W || epaper.height() != Canvas::H) {
    Serial.printf("[display] unexpected size %dx%d\n", (int)epaper.width(), (int)epaper.height());
  }
  const uint8_t* px = c.data();
  for (int y = 0; y < Canvas::H; y++) {
    for (int x = 0; x < Canvas::W; x++) epaper.drawPixel(x, y, kInkRGB565[px[y * Canvas::W + x]]);
    if ((y & 63) == 0) yield();
  }
  uint32_t t0 = millis();
  GfxResult r = epaper.refresh();  // full refresh, then the panel goes to sleep
  Serial.printf("[display] refresh %s in %lu ms\n", r.ok() ? "ok" : r.message, (unsigned long)(millis() - t0));
  return r.ok();
}
