// config.h - the few things you might want to change. Everything else
// (Wi-Fi, Spotify, timezone, timings) is set from your phone on the setup page.
#pragma once

#define NP_VERSION "1.0.0"

// ---- Buttons (EE02 on-board keys, active low; your panel buttons are wired across them)
// GPIO numbers come from Seeed's EE02 schematic as published by FrameOS and the
// ESPHome EE02 package: KEY1 = GPIO2, KEY2 = GPIO3, KEY3 = GPIO5.
// Check on the bench: press each on-board key and watch the Serial Monitor.
#define PIN_CHECK_NOW   2   // KEY1: check now (hold 5 s = maintenance mode for updates)
#define PIN_WIFI_SETUP  3   // KEY2: hold 3 s = Wi-Fi setup hotspot
#define PIN_REDRAW      5   // KEY3: redraw the current cover even if unchanged

#define WIFI_HOLD_MS        3000
#define MAINTENANCE_HOLD_MS 5000

// ---- Setup hotspot and local address
#define SETUP_AP_NAME   "NowPlaying-Setup"   // open network, only while you're setting up
#define MDNS_HOSTNAME   "nowplaying"         // http://nowplaying.local
#define PORTAL_TIMEOUT_MS      (15UL * 60 * 1000)  // give up waiting after 15 minutes
#define MAINTENANCE_TIMEOUT_MS (10UL * 60 * 1000)

// ---- Spotify
// Add this exact address under "Redirect URIs" in your Spotify developer app.
#define SPOTIFY_REDIRECT_URI "http://127.0.0.1:8888/callback"
#define SPOTIFY_SCOPES       "user-read-currently-playing"

// ---- Defaults for settings you can change on the setup page
#define DEFAULT_TZ "GMT0BST,M3.5.0/1,M10.5.0"   // UK time with summer time
#define DEFAULT_PLAYING_CAP_S 15
#define DEFAULT_PAUSED_S      120
#define DEFAULT_NIGHT_S       900
#define DEFAULT_QUIET_START   0          // minutes after midnight (00:00)
#define DEFAULT_QUIET_END     (7 * 60)   // 07:00

#define NTP_SERVER "pool.ntp.org"
