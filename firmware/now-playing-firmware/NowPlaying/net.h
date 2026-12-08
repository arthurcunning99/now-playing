// net.h - Wi-Fi and clock.
#pragma once
#include <Arduino.h>

bool wifiConnect(const String& ssid, const String& pass, uint32_t timeoutMs);
void wifiOff();
// Sets the clock from the internet when needed (first boot, then every 6 h).
// Returns true if local time is known.
bool clockSync(const String& tz);
bool localMinuteOfDay(uint16_t& minute);
