#include "config.h"
#include "spotify.h"
#include "pkce.h"
#include <NetworkClientSecure.h>
#include <HTTPClient.h>
#include <ArduinoJson.h>
#include <esp_heap_caps.h>
#include <time.h>

// Access token lives in RTC memory: survives deep sleep, so we only refresh it
// about once an hour. Lost on power-off, which just costs one refresh.
RTC_DATA_ATTR static char rtcAccess[512];
RTC_DATA_ATTR static time_t rtcAccessExpiry = 0;

void spotifyForgetAccessToken() {
  rtcAccess[0] = 0;
  rtcAccessExpiry = 0;
}

static void secureClient(NetworkClientSecure& c) {
  c.useBuiltinCACertBundle();  // verify Spotify's certificates against the Mozilla root list
  c.setHandshakeTimeout(15);
}

// POST a form to accounts.spotify.com/api/token. Returns HTTP status (<0 on network error).
static int tokenRequest(const String& body, JsonDocument& doc) {
  NetworkClientSecure client;
  secureClient(client);
  HTTPClient http;
  if (!http.begin(client, "https://accounts.spotify.com/api/token")) return -1;
  http.addHeader("Content-Type", "application/x-www-form-urlencoded");
  http.setTimeout(15000);
  int code = http.POST(body);
  if (code > 0) {
    String resp = http.getString();
    DeserializationError e = deserializeJson(doc, resp);
    if (e) Serial.printf("[spotify] token JSON error %s\n", e.c_str());
  }
  http.end();
  return code;
}

static void storeTokens(Settings& s, JsonDocument& doc) {
  const char* at = doc["access_token"] | "";
  strlcpy(rtcAccess, at, sizeof(rtcAccess));
  int expiresIn = doc["expires_in"] | 3600;
  time_t now = time(nullptr);
  // if the clock isn't set we can't track expiry; force a refresh next time
  rtcAccessExpiry = now > 1700000000 ? now + expiresIn - 120 : 0;
  const char* rt = doc["refresh_token"] | "";
  if (rt[0] && s.refreshToken != rt) {  // PKCE refresh tokens can rotate
    s.refreshToken = rt;
    settingsSaveRefreshToken(s.refreshToken);
  }
}

TokenResult spotifyEnsureToken(Settings& s) {
  if (s.refreshToken.isEmpty() || s.clientId.isEmpty()) return TOKEN_LOGIN_NEEDED;
  time_t now = time(nullptr);
  if (rtcAccess[0] && rtcAccessExpiry && now < rtcAccessExpiry) return TOKEN_OK;
  char rt[400], cid[80];
  urlEncode(s.refreshToken.c_str(), rt, sizeof(rt));
  urlEncode(s.clientId.c_str(), cid, sizeof(cid));
  String body = String("grant_type=refresh_token&refresh_token=") + rt + "&client_id=" + cid;
  JsonDocument doc;
  int code = tokenRequest(body, doc);
  if (code == 200 && doc["access_token"].is<const char*>()) {
    storeTokens(s, doc);
    Serial.println("[spotify] access token refreshed");
    return TOKEN_OK;
  }
  const char* err = doc["error"] | "";
  Serial.printf("[spotify] refresh failed: HTTP %d %s\n", code, err);
  if (code == 400 || code == 401) {
    if (!strcmp(err, "invalid_grant") || !strcmp(err, "invalid_client")) return TOKEN_LOGIN_NEEDED;
  }
  return TOKEN_NET_ERROR;
}

bool spotifyExchangeCode(Settings& s, const String& code, const String& verifier, String& err) {
  char c[600], cid[80], ru[120];
  urlEncode(code.c_str(), c, sizeof(c));
  urlEncode(s.clientId.c_str(), cid, sizeof(cid));
  urlEncode(SPOTIFY_REDIRECT_URI, ru, sizeof(ru));
  String body = String("grant_type=authorization_code&code=") + c + "&redirect_uri=" + ru +
                "&client_id=" + cid + "&code_verifier=" + verifier;
  JsonDocument doc;
  int status = tokenRequest(body, doc);
  if (status == 200 && doc["refresh_token"].is<const char*>()) {
    storeTokens(s, doc);
    settingsSaveRefreshToken(s.refreshToken);
    return true;
  }
  err = String("HTTP ") + status + " " + (const char*)(doc["error"] | "") + " " +
        (const char*)(doc["error_description"] | "");
  return false;
}

int spotifyCurrentlyPlaying(PlayerState& out) {
  out = PlayerState();
  NetworkClientSecure client;
  secureClient(client);
  HTTPClient http;
  if (!http.begin(client, "https://api.spotify.com/v1/me/player/currently-playing?additional_types=episode")) return -1;
  http.addHeader("Authorization", String("Bearer ") + rtcAccess);
  http.setTimeout(15000);
  const char* hdrs[] = {"Retry-After"};
  http.collectHeaders(hdrs, 1);
  int code = http.GET();
  out.httpStatus = code;
  out.fetchedAtMs = millis();
  if (code == 429) {
    out.retryAfterS = http.header("Retry-After").toInt();
    if (out.retryAfterS == 0) out.retryAfterS = 60;
    Serial.printf("[spotify] rate limited, retry after %u s\n", (unsigned)out.retryAfterS);
  }
  if (code != 200) {
    http.end();
    return code;
  }
  String body = http.getString();
  http.end();

  JsonDocument filter;
  filter["is_playing"] = true;
  filter["progress_ms"] = true;
  filter["currently_playing_type"] = true;
  JsonObject fi = filter["item"].to<JsonObject>();
  fi["type"] = true;
  fi["duration_ms"] = true;
  fi["name"] = true;
  fi["album"]["id"] = true;
  fi["album"]["name"] = true;
  fi["album"]["release_date"] = true;
  fi["album"]["artists"][0]["name"] = true;
  fi["album"]["images"][0]["url"] = true;
  fi["album"]["images"][0]["width"] = true;
  fi["images"][0]["url"] = true;  // podcast episode artwork
  fi["images"][0]["width"] = true;
  fi["show"]["id"] = true;
  fi["show"]["name"] = true;

  JsonDocument doc;
  DeserializationError e = deserializeJson(doc, body, DeserializationOption::Filter(filter));
  if (e) {
    Serial.printf("[spotify] JSON error %s\n", e.c_str());
    out.httpStatus = -2;
    return -2;
  }
  out.playing = doc["is_playing"] | false;
  out.progressMs = doc["progress_ms"] | 0;
  JsonObject item = doc["item"];
  if (item.isNull()) return code;  // e.g. an advert: playing, but nothing to show
  out.hasItem = true;
  out.durationMs = item["duration_ms"] | 0;
  TrackInfo& t = out.info;
  JsonArray images;
  const char* type = item["type"] | "track";
  if (!strcmp(type, "episode")) {
    t.isEpisode = true;
    strlcpy(t.albumKey, item["show"]["id"] | "episode", sizeof(t.albumKey));
    strlcpy(t.artist, item["show"]["name"] | "", sizeof(t.artist));
    strlcpy(t.album, item["name"] | "", sizeof(t.album));
    images = item["images"];
  } else {
    JsonObject album = item["album"];
    strlcpy(t.albumKey, album["id"] | "", sizeof(t.albumKey));
    strlcpy(t.album, album["name"] | "", sizeof(t.album));
    String artists;
    for (JsonObject a : album["artists"].as<JsonArray>()) {
      if (artists.length()) artists += ", ";
      artists += (const char*)(a["name"] | "");
    }
    strlcpy(t.artist, artists.c_str(), sizeof(t.artist));
    const char* rd = album["release_date"] | "";
    t.year = strlen(rd) >= 4 ? atoi(String(rd).substring(0, 4).c_str()) : 0;
    images = album["images"];
    if (!t.albumKey[0]) strlcpy(t.albumKey, t.album, sizeof(t.albumKey));  // local files have no id
  }
  int bestW = -1;
  for (JsonObject im : images) {  // pick the largest cover (usually 640 px)
    int w = im["width"] | 0;
    if (w > bestW) { bestW = w; strlcpy(t.imageUrl, im["url"] | "", sizeof(t.imageUrl)); }
  }
  return code;
}

size_t httpDownload(const char* url, uint8_t** out, size_t maxBytes) {
  *out = nullptr;
  NetworkClientSecure client;
  secureClient(client);
  HTTPClient http;
  http.useHTTP10(true);  // plain body with Content-Length, no chunking
  if (!http.begin(client, url)) return 0;
  http.setTimeout(15000);
  int code = http.GET();
  if (code != 200) {
    Serial.printf("[http] download HTTP %d\n", code);
    http.end();
    return 0;
  }
  int len = http.getSize();
  size_t cap = len > 0 ? (size_t)len : maxBytes;
  if (cap > maxBytes) { http.end(); return 0; }
  uint8_t* buf = (uint8_t*)heap_caps_malloc(cap, MALLOC_CAP_SPIRAM);
  if (!buf) { http.end(); return 0; }
  NetworkClient* stream = http.getStreamPtr();
  size_t got = 0;
  uint32_t last = millis();
  while (got < cap && (http.connected() || stream->available()) && millis() - last < 10000) {
    size_t avail = stream->available();
    if (avail) {
      int n = stream->readBytes(buf + got, min(avail, cap - got));
      if (n > 0) { got += n; last = millis(); }
    } else {
      delay(5);
    }
  }
  http.end();
  if (len > 0 && got != (size_t)len) {
    Serial.printf("[http] short download %u of %d\n", (unsigned)got, len);
    free(buf);
    return 0;
  }
  *out = buf;
  return got;
}
