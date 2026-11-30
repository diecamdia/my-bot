// A Christmas tree with twinkling baubles, a star on top and falling snow,
// shown now and then around Christmas.

#pragma once

#include <Arduino.h>
#include <Adafruit_SSD1306.h>

namespace christmas {

// The scene shows on its own between these two dates, both included.
const int SEASON_FIRST_MONTH = 12;
const int SEASON_FIRST_DAY = 8;
const int SEASON_LAST_MONTH = 1;
const int SEASON_LAST_DAY = 6;

// True from the first to the last day of the season. Always false while
// the date is unknown, so an offline bot never shows the tree on its own.
bool inSeason();

// Scatters the snow over the screen. Call when the scene begins.
void start();

// Advances the animation and draws one frame. Call once per frame while
// the scene is on.
void update(Adafruit_SSD1306& display, uint32_t now);

} // namespace christmas
