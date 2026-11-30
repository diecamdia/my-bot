// Wall-clock time from the internet (NTP), used to tell day from night.

#pragma once

#include <Arduino.h>

namespace day_clock {

// POSIX timezone rule. This one is mainland Spain (CET/CEST with daylight
// saving); other zones: https://github.com/nayarsystems/posix_tz_db
const char* const TIMEZONE = "CET-1CEST,M3.5.0,M10.5.0/3";

const int NIGHT_STARTS_HOUR = 23;
const int NIGHT_ENDS_HOUR = 7;

// Starts syncing in the background. Call once WiFi is connected.
void begin();

// False until the first sync arrives, which takes a few seconds.
bool isSynced();

// Local time as "HH:MM", or "--:--" before the first sync.
String timeText();

// Today's month (1 to 12) and day of the month. Returns false, leaving
// both untouched, while the time is unknown.
bool today(int& month, int& day);

// True between NIGHT_STARTS_HOUR and NIGHT_ENDS_HOUR. Always false while
// the time is unknown, so an offline bot simply stays awake.
bool isNight();

} // namespace day_clock
