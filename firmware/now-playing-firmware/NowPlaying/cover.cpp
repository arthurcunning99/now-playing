#include "cover.h"
#include <Arduino.h>
#include <JPEGDEC.h>
#include <esp_heap_caps.h>

static JPEGDEC jpeg;
static uint16_t* gOut;
static int gW, gH;

static int onBlock(JPEGDRAW* d) {
  int w = min(d->iWidth, gW - d->x);
  int h = min(d->iHeight, gH - d->y);
  for (int y = 0; y < h; y++)
    memcpy(gOut + (size_t)(d->y + y) * gW + d->x, d->pPixels + (size_t)y * d->iWidth, (size_t)w * 2);
  return 1;
}

uint16_t* decodeCover(const uint8_t* jpg, size_t len, int* w, int* h) {
  if (!jpeg.openRAM((uint8_t*)jpg, (int)len, onBlock)) {
    Serial.printf("[cover] not a JPEG we can read (error %d)\n", jpeg.getLastError());
    return nullptr;
  }
  int scale = 0, div = 1;
  if (jpeg.getWidth() > 1600) { scale = JPEG_SCALE_HALF; div = 2; }  // keep memory sensible
  gW = jpeg.getWidth() / div;
  gH = jpeg.getHeight() / div;
  gOut = (uint16_t*)heap_caps_calloc((size_t)gW * gH, 2, MALLOC_CAP_SPIRAM);
  if (!gOut) { jpeg.close(); return nullptr; }
  jpeg.setPixelType(RGB565_LITTLE_ENDIAN);
  int ok = jpeg.decode(0, 0, scale);
  jpeg.close();
  if (!ok) {
    Serial.printf("[cover] decode failed (error %d)\n", jpeg.getLastError());
    free(gOut);
    return nullptr;
  }
  *w = gW;
  *h = gH;
  return gOut;
}
