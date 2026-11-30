// Static screens shown between eye animations: the clock and the weather.
// Also the header drawn above the eyes while they are on screen.

#pragma once

#include <Arduino.h>
#include <Adafruit_SSD1306.h>

#include "weather.h"

namespace info_screen {

// The time in large digits.
void drawClock(Adafruit_SSD1306& display, const String& timeText);

// A drawing of the sky, the temperature and a short description.
void drawWeather(Adafruit_SSD1306& display, const weather::Report& report);

enum class NoticeKind {
  Done,      // something finished: check mark
  Attention, // something needs the user: exclamation mark
};

// How much text a notice can show: two lines of the small font.
const int NOTICE_LINE_CHARS = 21;
const int NOTICE_MAX_CHARS = NOTICE_LINE_CHARS * 2;

// A badge for `kind` with `text` below it, wrapped onto two lines if needed.
// `text` must be plain ASCII.
void drawNotice(Adafruit_SSD1306& display, NoticeKind kind, const String& text);

// One short line of text in the middle of the screen.
void drawMessage(Adafruit_SSD1306& display, const String& text);

// The time and, once there is a weather report, a small drawing of the sky,
// in the top 16 rows. Unlike the screens above it only draws into the frame:
// clearing it and sending it to the display is up to the caller.
void drawHeader(Adafruit_SSD1306& display, const String& timeText,
                const weather::Report& report);

} // namespace info_screen
