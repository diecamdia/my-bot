// Static screen with the time and the current weather.

#pragma once

#include <Arduino.h>
#include <Adafruit_SSD1306.h>

#include "weather.h"

namespace info_screen {

// Draws the time in large digits and, when `report` is valid, the
// temperature and a short weather description below it.
void draw(Adafruit_SSD1306& display, const String& timeText, const weather::Report& report);

} // namespace info_screen
