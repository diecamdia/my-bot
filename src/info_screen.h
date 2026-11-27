// Static screens shown between eye animations: the clock and the weather.

#pragma once

#include <Arduino.h>
#include <Adafruit_SSD1306.h>

#include "weather.h"

namespace info_screen {

// The time in large digits.
void drawClock(Adafruit_SSD1306& display, const String& timeText);

// A drawing of the sky, the temperature and a short description.
void drawWeather(Adafruit_SSD1306& display, const weather::Report& report);

// One short line of text in the middle of the screen.
void drawMessage(Adafruit_SSD1306& display, const String& text);

} // namespace info_screen
