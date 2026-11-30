// Decides what is on the screen: the eyes most of the time, with the time
// and the sky above them, and the clock and weather screens now and then or
// on request. Around Christmas a tree follows them.
//
// The eyes close before another screen takes over and open again afterwards.

#pragma once

#include <Arduino.h>
#include <Adafruit_SSD1306.h>

#include "info_screen.h"

namespace scenes {

// `online` tells whether WiFi is up; without it the clock and weather are
// never shown on their own.
void begin(Adafruit_SSD1306& display, bool online);

// Advances the current scene and draws it. Call once per frame.
void update(uint32_t now);

// Show one screen right away, e.g. from the web page or a touch sensor.
// The Christmas tree shows on request whatever the date.
void showClock();
void showWeather();
void showChristmas();

// Shows a notice for a few seconds, then the eyes react to it: happy after
// Done, surprised after Attention. Characters the screen cannot draw are
// dropped and long texts are cut.
void showNotice(info_screen::NoticeKind kind, const String& text);

} // namespace scenes
