// settings.h - everything saved in flash (survives power-off).
#pragma once
#include <Arduino.h>
#include "config.h"
#include "schedule.h"
#include "render.h"

struct Settings {
  String ssid, pass;
  String clientId;        // Spotify app client ID (not secret)
  String refreshToken;    // Spotify login; changes over time, kept on the device only
  String tz = DEFAULT_TZ;
  String adminPass;       // optional password for the local web pages and OTA
  bool showText = true;
  int8_t themeOverride = -1;
  ScheduleSettings sched;
  String lastAlbum;       // what's on the screen now
};

void settingsLoad(Settings& s);
void settingsSave(const Settings& s);          // everything except tokens and lastAlbum
void settingsSaveRefreshToken(const String& t);
void settingsSaveLastAlbum(const String& k);
void settingsFactoryReset();
// The last album drawn, so the frame can put it back after a setup or help screen.
void settingsSaveLastTrack(const TrackInfo& t);
bool settingsLoadLastTrack(TrackInfo& t);
