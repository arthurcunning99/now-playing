#include "config.h"
#include "net.h"
#include <WiFi.h>
#include <esp_wifi.h>
#include <time.h>
#include <sys/time.h>

// Kept in RTC memory, which survives deep sleep (not power-off): lets the next
// wake reconnect to the same access point quickly.
RTC_DATA_ATTR static uint8_t rtcBssid[6];
RTC_DATA_ATTR static int32_t rtcChannel = 0;
RTC_DATA_ATTR static time_t rtcLastSync = 0;

bool wifiConnect(const String& ssid, const String& pass, uint32_t timeoutMs) {
  if (ssid.isEmpty()) return false;
  WiFi.persistent(false);
  WiFi.mode(WIFI_STA);
  WiFi.setHostname(MDNS_HOSTNAME);
  uint32_t t0 = millis();
  bool fast = rtcChannel > 0;
  if (fast) WiFi.begin(ssid.c_str(), pass.c_str(), rtcChannel, rtcBssid, true);
  else WiFi.begin(ssid.c_str(), pass.c_str());
  while (WiFi.status() != WL_CONNECTED && millis() - t0 < timeoutMs) {
    delay(50);
    if (fast && millis() - t0 > 4000) {  // remembered access point didn't answer: full scan
      fast = false;
      rtcChannel = 0;
      WiFi.disconnect();
      WiFi.begin(ssid.c_str(), pass.c_str());
    }
  }
  if (WiFi.status() != WL_CONNECTED) {
    Serial.printf("[wifi] could not join \"%s\" (status %d)\n", ssid.c_str(), (int)WiFi.status());
    rtcChannel = 0;
    return false;
  }
  memcpy(rtcBssid, WiFi.BSSID(), 6);
  rtcChannel = WiFi.channel();
  Serial.printf("[wifi] connected in %lu ms, IP %s, RSSI %d\n", (unsigned long)(millis() - t0),
                WiFi.localIP().toString().c_str(), (int)WiFi.RSSI());
  return true;
}

void wifiOff() {
  WiFi.disconnect(true);
  WiFi.mode(WIFI_OFF);
}

bool clockSync(const String& tz) {
  setenv("TZ", tz.c_str(), 1);
  tzset();
  time_t now = time(nullptr);
  bool valid = now > 1700000000;  // after Nov 2023 means the clock was set
  if (valid && rtcLastSync && now - rtcLastSync < 6 * 3600) return true;
  configTzTime(tz.c_str(), NTP_SERVER);
  struct tm tmv;
  if (getLocalTime(&tmv, 5000)) {
    rtcLastSync = time(nullptr);
    return true;
  }
  Serial.println("[clock] NTP sync failed");
  return valid;
}

bool localMinuteOfDay(uint16_t& minute) {
  time_t now = time(nullptr);
  if (now < 1700000000) return false;
  struct tm tmv;
  localtime_r(&now, &tmv);
  minute = tmv.tm_hour * 60 + tmv.tm_min;
  return true;
}
