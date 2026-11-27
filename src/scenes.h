// Decides what is on the screen: the eyes most of the time, and the clock
// and weather screens now and then or on request.
//
// The eyes close before another screen takes over and open again afterwards.

#pragma once

#include <Arduino.h>
#include <Adafruit_SSD1306.h>

namespace scenes {

// `online` tells whether WiFi is up; without it the clock and weather are
// never shown on their own.
void begin(Adafruit_SSD1306& display, bool online);

// Advances the current scene and draws it. Call once per frame.
void update(uint32_t now);

// Show one screen right away, e.g. from the web page or a touch sensor.
void showClock();
void showWeather();

} // namespace scenes
