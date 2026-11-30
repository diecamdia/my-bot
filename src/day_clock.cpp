#include "day_clock.h"

#include <time.h>

namespace day_clock {

namespace {

// Before the first sync the clock counts from 1970; anything past this
// (September 2020) can only be a real, synced time.
const time_t EARLIEST_VALID_TIME = 1600000000;

bool localTime(struct tm& result) {
  const time_t now = time(nullptr);
  if (now < EARLIEST_VALID_TIME) return false;
  localtime_r(&now, &result);
  return true;
}

} // namespace

void begin() { configTime(TIMEZONE, "pool.ntp.org", "time.nist.gov"); }

bool isSynced() {
  struct tm ignored;
  return localTime(ignored);
}

String timeText() {
  struct tm t;
  if (!localTime(t)) return F("--:--");
  char text[6];
  snprintf(text, sizeof(text), "%02d:%02d", t.tm_hour, t.tm_min);
  return text;
}

bool today(int& month, int& day) {
  struct tm t;
  if (!localTime(t)) return false;
  month = t.tm_mon + 1;
  day = t.tm_mday;
  return true;
}

bool isNight() {
  struct tm t;
  if (!localTime(t)) return false;
  return t.tm_hour >= NIGHT_STARTS_HOUR || t.tm_hour < NIGHT_ENDS_HOUR;
}

} // namespace day_clock
