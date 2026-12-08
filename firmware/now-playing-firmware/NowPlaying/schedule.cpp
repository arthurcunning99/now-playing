#include "schedule.h"

bool inQuietHours(const ScheduleSettings& s, uint16_t m) {
  if (s.quietStartMin == s.quietEndMin) return false;
  if (s.quietStartMin < s.quietEndMin) return m >= s.quietStartMin && m < s.quietEndMin;
  return m >= s.quietStartMin || m < s.quietEndMin;  // window crosses midnight
}

uint32_t sleepSeconds(const ScheduleSettings& s, const CheckResult& r) {
  if (r.retryAfterS) return r.retryAfterS < 5 ? 5 : r.retryAfterS + 1;  // Spotify asked us to wait
  if (!r.ok) {
    // Wi-Fi or Spotify trouble: back off gently, 30 s up to 15 min
    static const uint16_t backoff[] = {30, 60, 120, 300, 600, 900};
    uint8_t i = r.errorStreak ? r.errorStreak - 1 : 0;
    if (i > 5) i = 5;
    return backoff[i];
  }
  if (r.playing) {
    // wake about 2 s after the track should end, but never nap longer than the cap
    int32_t ms = r.remainingMs + 2000;
    uint32_t sec = ms > 0 ? (uint32_t)((ms + 999) / 1000) : 3;
    if (sec < 3) sec = 3;
    if (sec > s.playingCapS) sec = s.playingCapS;
    return sec;
  }
  if (r.timeValid && inQuietHours(s, r.minuteOfDay)) {
    // don't sleep past the end of the quiet window by more than a check interval
    uint32_t untilEnd = ((s.quietEndMin + 1440 - r.minuteOfDay) % 1440) * 60;
    uint32_t sec = s.nightS;
    if (untilEnd > 0 && untilEnd < sec) sec = untilEnd < s.pausedS ? s.pausedS : untilEnd;
    return sec;
  }
  return s.pausedS;
}
