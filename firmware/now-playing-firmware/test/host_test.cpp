// Desktop test: checks the pure logic and renders preview frames from covers.
// Build: g++ -O2 -std=c++17 -I../NowPlaying host_test.cpp ../NowPlaying/{canvas,render,schedule,pkce}.cpp
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include "canvas.h"
#include "render.h"
#include "schedule.h"
#include "pkce.h"

static int fails = 0;
#define CHECK(c) do { if (!(c)) { printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); fails++; } } while (0)

static void testCrypto() {
  uint8_t h[32]; char hex[65];
  np_sha256((const uint8_t*)"abc", 3, h);
  for (int i = 0; i < 32; i++) sprintf(hex + 2 * i, "%02x", h[i]);
  CHECK(!strcmp(hex, "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad"));
  // 2-block padding case (56 bytes)
  const char* m = "abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq";
  np_sha256((const uint8_t*)m, strlen(m), h);
  for (int i = 0; i < 32; i++) sprintf(hex + 2 * i, "%02x", h[i]);
  CHECK(!strcmp(hex, "248d6a61d20638b8e5c026930c3e6039a33ce45964ff2167f6ecedd419db06c1"));
  char ch[44];
  makeChallenge("dBjftJeZ4CVP-mB92K27uhbUJU1p1r_wW1gFWFOEjXk", ch);  // RFC 7636 appendix B
  CHECK(!strcmp(ch, "E9Melhoa2OwvFrEMTJguCHaoeK1t8URWbuGJSstw-cM"));
  char enc[64]; urlEncode("http://127.0.0.1:8888/callback", enc, sizeof(enc));
  CHECK(!strcmp(enc, "http%3A%2F%2F127.0.0.1%3A8888%2Fcallback"));
}

static void testText() {
  char b[100];
  toLatin1("Beyonc\xC3\xA9", b, sizeof(b)); CHECK(!strcmp(b, "Beyonc\xE9"));
  toLatin1("Sigur R\xC3\xB3s", b, sizeof(b)); CHECK(!strcmp(b, "Sigur R\xF3s"));
  toLatin1("Don\xE2\x80\x99t Stop \xE2\x80\x94 Live", b, sizeof(b)); CHECK(!strcmp(b, "Don't Stop - Live"));
  toLatin1("\xE5\xAE\x87\xE5\xA4\x9A\xE7\x94\xB0 Hikaru", b, sizeof(b)); CHECK(!strcmp(b, "Hikaru"));
  toLatin1("Mot\xC3\xB6rhead", b, sizeof(b)); upperLatin1(b); CHECK(!strcmp(b, "MOT\xD6RHEAD"));
  CHECK(themeForYear(1959) == THEME_5060); CHECK(themeForYear(1973) == THEME_7080);
  CHECK(themeForYear(1991) == THEME_9000); CHECK(themeForYear(2015) == THEME_1020);
  CHECK(themeForYear(0) == THEME_STANDARD);
}

static void testSchedule() {
  ScheduleSettings s; CheckResult r;
  r.ok = true; r.playing = true; r.remainingMs = 200000;  CHECK(sleepSeconds(s, r) == 15);
  r.remainingMs = 5000;  CHECK(sleepSeconds(s, r) == 7);
  r.remainingMs = -500;  CHECK(sleepSeconds(s, r) == 3);
  r.playing = false; r.timeValid = true; r.minuteOfDay = 14 * 60; CHECK(sleepSeconds(s, r) == 120);
  r.minuteOfDay = 2 * 60; CHECK(sleepSeconds(s, r) == 900);
  r.minuteOfDay = 6 * 60 + 55; CHECK(sleepSeconds(s, r) == 300);   // 5 min to 07:00
  r.minuteOfDay = 6 * 60 + 59; CHECK(sleepSeconds(s, r) == 120);   // never below paused interval
  r.timeValid = false; r.minuteOfDay = 2 * 60; CHECK(sleepSeconds(s, r) == 120);
  r.playing = true; r.timeValid = true; r.remainingMs = 100000; CHECK(sleepSeconds(s, r) == 15);  // music at night
  r.retryAfterS = 30; CHECK(sleepSeconds(s, r) == 31);
  CheckResult e; e.ok = false; e.errorStreak = 1; CHECK(sleepSeconds(s, e) == 30);
  e.errorStreak = 9; CHECK(sleepSeconds(s, e) == 900);
  ScheduleSettings w; w.quietStartMin = 23 * 60; w.quietEndMin = 6 * 60;
  CHECK(inQuietHours(w, 23 * 60 + 30)); CHECK(inQuietHours(w, 60)); CHECK(!inQuietHours(w, 12 * 60));
}

static void writePPM(Canvas& c, const char* path) {
  FILE* f = fopen(path, "wb");
  fprintf(f, "P6 %d %d 255\n", Canvas::W, Canvas::H);
  for (int i = 0; i < Canvas::W * Canvas::H; i++) {
    const RGB& L = kInkLooks[c.data()[i]];
    fputc(L.r, f); fputc(L.g, f); fputc(L.b, f);
  }
  fclose(f);
}

// args: raw565 w h out.ppm albumKey year "artist" "album" [theme]
int main(int argc, char** argv) {
  testCrypto(); testText(); testSchedule();
  printf("%s (%d failures)\n", fails ? "LOGIC TESTS FAILED" : "logic tests passed", fails);
  Canvas c; c.begin();
  for (int a = 1; a + 7 < argc; a += 8) {
    FILE* f = fopen(argv[a], "rb");
    int w = atoi(argv[a + 1]), h = atoi(argv[a + 2]);
    uint16_t* src = (uint16_t*)malloc(w * h * 2);
    fread(src, 2, w * h, f); fclose(f);
    TrackInfo t = {};
    strcpy(t.albumKey, argv[a + 4]);
    t.year = atoi(argv[a + 5]);
    strcpy(t.artist, argv[a + 6]); strcpy(t.album, argv[a + 7]);
    RenderOptions o;
    renderNowPlaying(c, src, w, h, t, o);
    writePPM(c, argv[a + 3]);
    free(src);
  }
  const char* lines[] = {"On your phone, join the Wi-Fi network", ">NowPlaying-Setup",
                         "A setup page opens. If it doesn't, visit", ">http://192.168.4.1"};
  renderMessage(c, "Let's get connected", lines, 4);
  writePPM(c, "message.ppm");
  return fails ? 1 : 0;
}
