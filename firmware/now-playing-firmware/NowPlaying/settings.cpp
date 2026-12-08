#include "config.h"
#include "settings.h"
#include <Preferences.h>

static const char* NS = "nowplaying";

void settingsLoad(Settings& s) {
  Preferences p;
  p.begin(NS, true);
  s.ssid = p.getString("ssid", "");
  s.pass = p.getString("pass", "");
  s.clientId = p.getString("client", "");
  s.refreshToken = p.getString("refresh", "");
  s.tz = p.getString("tz", DEFAULT_TZ);
  s.adminPass = p.getString("admin", "");
  s.showText = p.getBool("text", true);
  s.themeOverride = p.getChar("theme", -1);
  s.sched.playingCapS = p.getUShort("cap", DEFAULT_PLAYING_CAP_S);
  s.sched.pausedS = p.getUShort("paused", DEFAULT_PAUSED_S);
  s.sched.nightS = p.getUShort("night", DEFAULT_NIGHT_S);
  s.sched.quietStartMin = p.getUShort("qstart", DEFAULT_QUIET_START);
  s.sched.quietEndMin = p.getUShort("qend", DEFAULT_QUIET_END);
  s.lastAlbum = p.getString("album", "");
  p.end();
}

void settingsSave(const Settings& s) {
  Preferences p;
  p.begin(NS, false);
  p.putString("ssid", s.ssid);
  p.putString("pass", s.pass);
  p.putString("client", s.clientId);
  p.putString("tz", s.tz);
  p.putString("admin", s.adminPass);
  p.putBool("text", s.showText);
  p.putChar("theme", s.themeOverride);
  p.putUShort("cap", s.sched.playingCapS);
  p.putUShort("paused", s.sched.pausedS);
  p.putUShort("night", s.sched.nightS);
  p.putUShort("qstart", s.sched.quietStartMin);
  p.putUShort("qend", s.sched.quietEndMin);
  p.end();
}

void settingsSaveRefreshToken(const String& t) {
  Preferences p;
  p.begin(NS, false);
  if (p.getString("refresh", "") != t) p.putString("refresh", t);  // avoid needless flash writes
  p.end();
}

void settingsSaveLastAlbum(const String& k) {
  Preferences p;
  p.begin(NS, false);
  p.putString("album", k);
  p.end();
}

void settingsFactoryReset() {
  Preferences p;
  p.begin(NS, false);
  p.clear();
  p.end();
}

void settingsSaveLastTrack(const TrackInfo& t) {
  Preferences p;
  p.begin(NS, false);
  p.putBytes("track", &t, sizeof(t));
  p.end();
}

bool settingsLoadLastTrack(TrackInfo& t) {
  Preferences p;
  p.begin(NS, true);
  bool ok = p.getBytesLength("track") == sizeof(t) && p.getBytes("track", &t, sizeof(t)) == sizeof(t);
  p.end();
  return ok && t.albumKey[0];
}
