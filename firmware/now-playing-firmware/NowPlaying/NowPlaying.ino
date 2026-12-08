// Now Playing - a kitchen e-ink frame that shows the album you're playing on Spotify.
//
// Hardware: Seeed XIAO ePaper DIY Kit EE02 (XIAO ESP32-S3 Plus + 13.3" E Ink
// Spectra 6, 1200 x 1600 portrait), a power-cutting toggle, CHECK NOW and
// WI-FI SETUP buttons wired across the board's KEY1 and KEY2.
//
// How it runs: the board wakes, asks Spotify what's playing, redraws only if
// the album changed, then deep-sleeps until about when the track should end
// (at most 15 s while music plays, 2 min when paused, 15 min overnight).
// E-ink holds the picture with no power, so the toggle can cut power any time
// except during a redraw.
//
// Buttons
//   CHECK NOW      press: check straight away.  hold 5 s: maintenance mode
//                  (settings, Spotify login and firmware updates at http://nowplaying.local)
//   WI-FI SETUP    hold 3 s (at power-on or any time): setup hotspot "NowPlaying-Setup"
//   KEY3 (board)   press: redraw the current cover
//
// Arduino IDE: board "XIAO_ESP32S3_PLUS", PSRAM "OPI PSRAM",
// Partition scheme "16M Flash (3MB APP/9.9MB FATFS)" (has room for OTA updates).
// Libraries: Seeed_GFX2, ArduinoJson (7.x), JPEGDEC. See FLASHING-GUIDE.

#include "config.h"
#include "settings.h"
#include "canvas.h"
#include "render.h"
#include "schedule.h"
#include "display.h"
#include "net.h"
#include "spotify.h"
#include "cover.h"
#include "portal.h"
#include <WiFi.h>
#include <esp_sleep.h>
#include <driver/rtc_io.h>

RTC_DATA_ATTR static uint8_t rtcErrorStreak = 0;

static Settings S;
static Canvas canvas;

// ---------------------------------------------------------------- screen helpers
static bool showMessage(const char* title, const char* const* lines, int n) {
  // the cover is about to be replaced: forget it, so the next check puts one back
  S.lastAlbum = "";
  settingsSaveLastAlbum("");
  if (!canvas.begin()) return false;
  renderMessage(canvas, title, lines, n);
  return displayShow(canvas);
}

static void showSetupScreen() {
  const char* l[] = {"On your phone, join the Wi-Fi network", ">" SETUP_AP_NAME,
                     "A setup page opens. If it doesn't, go to", ">http://192.168.4.1"};
  showMessage("Let's get connected", l, 4);
}

static void showLoginScreen() {
  String ip = "http://" + WiFi.localIP().toString();
  String ipLine = ">" + ip;
  const char* l[] = {"On a phone or laptop on the same Wi-Fi, open", ">http://" MDNS_HOSTNAME ".local",
                     "or, if that doesn't load,", ipLine.c_str(), "and follow the two steps."};
  showMessage("Log in to Spotify", l, 5);
}

static void showMaintenanceScreen() {
  String ipLine = ">http://" + WiFi.localIP().toString();
  const char* l[] = {"Settings, Spotify login and firmware updates:", ">http://" MDNS_HOSTNAME ".local", "or",
                     ipLine.c_str(), "Press CHECK NOW to leave. Ends by itself after 10 min."};
  showMessage("Maintenance mode", l, 5);
}

static void showWifiFailScreen() {
  String l1 = "Couldn't join \"" + S.ssid + "\".";
  const char* l[] = {l1.c_str(), "Check the router is on, or hold WI-FI SETUP", "for 3 seconds to choose a network again."};
  showMessage("No Wi-Fi", l, 3);
}

// ---------------------------------------------------------------- buttons
static bool isDown(int pin) { return digitalRead(pin) == LOW; }

// true if the pin is held low for ms (measured from now)
static bool heldFor(int pin, uint32_t ms) {
  uint32_t t0 = millis();
  while (isDown(pin)) {
    if (millis() - t0 >= ms) return true;
    delay(10);
  }
  return false;
}

// ---------------------------------------------------------------- sleep
static void sleepNow(uint32_t seconds, bool timer = true) {
  wifiOff();
  // don't fall asleep with a button held, or it would wake straight away
  uint32_t t0 = millis();
  while ((isDown(PIN_CHECK_NOW) || isDown(PIN_WIFI_SETUP) || isDown(PIN_REDRAW)) && millis() - t0 < 10000) delay(20);
  const int pins[] = {PIN_CHECK_NOW, PIN_WIFI_SETUP, PIN_REDRAW};
  uint64_t mask = 0;
  for (int p : pins) {
    rtc_gpio_pullup_en((gpio_num_t)p);
    rtc_gpio_pulldown_dis((gpio_num_t)p);
    mask |= 1ULL << p;
  }
  esp_sleep_pd_config(ESP_PD_DOMAIN_RTC_PERIPH, ESP_PD_OPTION_ON);  // keep pull-ups alive
  esp_sleep_enable_ext1_wakeup_io(mask, ESP_EXT1_WAKEUP_ANY_LOW);
  if (timer) esp_sleep_enable_timer_wakeup((uint64_t)seconds * 1000000ULL);
  Serial.printf("[sleep] %s\n", timer ? (String(seconds) + " s").c_str() : "until a button is pressed");
  Serial.flush();
  esp_deep_sleep_start();
}

// ---------------------------------------------------------------- the main job
static bool drawAlbum(const PlayerState& ps) {
  uint8_t* jpg = nullptr;
  uint16_t* rgb = nullptr;
  int w = 0, h = 0;
  if (ps.info.imageUrl[0]) {
    size_t len = httpDownload(ps.info.imageUrl, &jpg, 2 * 1024 * 1024);
    if (len) rgb = decodeCover(jpg, len, &w, &h);
    free(jpg);
  }
  wifiOff();  // the radio isn't needed for the ~20 s refresh: save power
  if (!canvas.begin()) { free(rgb); return false; }
  RenderOptions opt;
  opt.showText = S.showText;
  opt.themeOverride = S.themeOverride;
  uint32_t t0 = millis();
  renderNowPlaying(canvas, rgb, w, h, ps.info, opt);
  free(rgb);
  Serial.printf("[render] %s - %s (%d) in %lu ms\n", ps.info.artist, ps.info.album, ps.info.year,
                (unsigned long)(millis() - t0));
  return displayShow(canvas);
}

void setup() {
  Serial.begin(115200);
  pinMode(PIN_CHECK_NOW, INPUT_PULLUP);
  pinMode(PIN_WIFI_SETUP, INPUT_PULLUP);
  pinMode(PIN_REDRAW, INPUT_PULLUP);
  for (int p : {PIN_CHECK_NOW, PIN_WIFI_SETUP, PIN_REDRAW}) rtc_gpio_deinit((gpio_num_t)p);  // back to normal GPIO after sleep

  esp_sleep_wakeup_cause_t cause = esp_sleep_get_wakeup_cause();
  esp_reset_reason_t reset = esp_reset_reason();
  // "interactive" = just switched on or restarted after setup: OK to show help screens
  bool interactive = cause == ESP_SLEEP_WAKEUP_UNDEFINED && (reset == ESP_RST_POWERON || reset == ESP_RST_SW);
  if (interactive) delay(400);  // let the USB serial monitor attach
  Serial.printf("\n[boot] Now Playing " NP_VERSION ", wake cause %d, reset %d\n", (int)cause, (int)reset);

  Serial.printf("[boot] buttons: CHECK NOW(GPIO%d)=%s  WI-FI SETUP(GPIO%d)=%s  KEY3(GPIO%d)=%s\n",
                PIN_CHECK_NOW, isDown(PIN_CHECK_NOW) ? "pressed" : "up", PIN_WIFI_SETUP,
                isDown(PIN_WIFI_SETUP) ? "pressed" : "up", PIN_REDRAW, isDown(PIN_REDRAW) ? "pressed" : "up");
  settingsLoad(S);

  // ---- buttons
  if (isDown(PIN_WIFI_SETUP) && heldFor(PIN_WIFI_SETUP, WIFI_HOLD_MS)) {
    Serial.println("[boot] Wi-Fi setup requested");
    showSetupScreen();
    PortalOutcome o = runPortal(PORTAL_SETUP_AP, S);
    if (o == PORTAL_RESTART) ESP.restart();
  }
  bool force = false, maintenance = false;
  if (isDown(PIN_CHECK_NOW)) maintenance = heldFor(PIN_CHECK_NOW, MAINTENANCE_HOLD_MS);
  if (isDown(PIN_REDRAW)) force = true;

  if (S.ssid.isEmpty()) {  // brand new: straight into setup
    showSetupScreen();
    if (runPortal(PORTAL_SETUP_AP, S) == PORTAL_RESTART) ESP.restart();
    sleepNow(0, false);  // nobody came: wait for a button
  }

  // ---- network
  if (!wifiConnect(S.ssid, S.pass, 15000)) {
    rtcErrorStreak++;
    if (interactive) showWifiFailScreen();
    CheckResult r;
    r.errorStreak = rtcErrorStreak;
    sleepNow(sleepSeconds(S.sched, r));
  }
  bool timeValid = clockSync(S.tz);

  if (maintenance) {
    showMaintenanceScreen();
    PortalOutcome o = runPortal(PORTAL_MAINTENANCE, S);
    if (o == PORTAL_RESTART) ESP.restart();
    force = true;  // put the cover back
  }

  // ---- Spotify login
  TokenResult tr = spotifyEnsureToken(S);
  if (tr == TOKEN_LOGIN_NEEDED) {
    Serial.println("[spotify] login needed");
    S.refreshToken = "";
    settingsSaveRefreshToken("");
    showLoginScreen();
    PortalOutcome o = runPortal(PORTAL_SPOTIFY_LOGIN, S);
    if (o == PORTAL_RESTART) ESP.restart();
    tr = spotifyEnsureToken(S);
    if (tr == TOKEN_LOGIN_NEEDED) sleepNow(0, false);  // wait for CHECK NOW
    force = true;
  }

  // ---- what's playing?
  CheckResult r;
  r.timeValid = timeValid && localMinuteOfDay(r.minuteOfDay);
  PlayerState ps;
  if (tr == TOKEN_OK) {
    int code = spotifyCurrentlyPlaying(ps);
    if (code == 401) {  // token went stale early
      spotifyForgetAccessToken();
      if (spotifyEnsureToken(S) == TOKEN_OK) code = spotifyCurrentlyPlaying(ps);
    }
    r.ok = code == 200 || code == 204;
    r.retryAfterS = ps.retryAfterS;
  }
  if (r.ok) {
    rtcErrorStreak = 0;
    r.playing = ps.playing;
    if (ps.hasItem) {
      String key = ps.info.albumKey;
      Serial.printf("[spotify] %s: %s - %s\n", ps.playing ? "playing" : "paused", ps.info.artist, ps.info.album);
      if (force || key != S.lastAlbum) {
        if (drawAlbum(ps)) {
          S.lastAlbum = key;
          settingsSaveLastAlbum(key);
          settingsSaveLastTrack(ps.info);
        }
      }
    } else {
      Serial.printf("[spotify] nothing playing (HTTP %d)\n", ps.httpStatus);
      // a help screen is showing but nothing plays: put the last cover back
      PlayerState last;
      if (force || S.lastAlbum.isEmpty()) {
        if (settingsLoadLastTrack(last.info)) {
          if (drawAlbum(last)) {
            S.lastAlbum = last.info.albumKey;
            settingsSaveLastAlbum(S.lastAlbum);
          }
        } else if (force) {  // brand new: nothing to put back yet
          const char* l[] = {"Play something on Spotify and the cover", "appears here within a few seconds."};
          showMessage("All set", l, 2);
        }
      }
    }
    // time left in the track, allowing for the time we've spent since asking
    // (adverts come with no track length: just use the normal cap)
    r.remainingMs = ps.durationMs > 0 ? ps.durationMs - ps.progressMs - (int32_t)(millis() - ps.fetchedAtMs) : 60000;
  } else {
    rtcErrorStreak++;
    r.errorStreak = rtcErrorStreak;
  }
  sleepNow(sleepSeconds(S.sched, r));
}

void loop() {}  // never reached: every path ends in deep sleep or a restart
