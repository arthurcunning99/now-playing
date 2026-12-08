// schedule.h - how long to deep-sleep after each check. Pure logic, no hardware.
#pragma once
#include <stdint.h>

struct ScheduleSettings {
  uint16_t playingCapS = 15;     // longest nap while music plays (10-20 s suggested)
  uint16_t pausedS = 120;        // paused or nothing playing
  uint16_t nightS = 900;         // overnight, when nothing is playing
  uint16_t quietStartMin = 0;    // overnight window start, minutes after midnight (00:00)
  uint16_t quietEndMin = 7 * 60; // overnight window end (07:00)
};

struct CheckResult {
  bool ok = false;               // reached Spotify and got an answer
  bool playing = false;
  int32_t remainingMs = 0;       // time left in the current track
  uint32_t retryAfterS = 0;      // from a 429 answer
  uint8_t errorStreak = 0;       // consecutive failed checks, including this one
  bool timeValid = false;        // local time known (NTP)
  uint16_t minuteOfDay = 0;      // local time
};

bool inQuietHours(const ScheduleSettings& s, uint16_t minuteOfDay);
// Seconds to sleep before the next check.
uint32_t sleepSeconds(const ScheduleSettings& s, const CheckResult& r);
