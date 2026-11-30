// Animated eyes for a 128x64 SSD1306 or SSD1315 display.
//
// They are drawn below the top 16 rows, which are a different colour on
// the yellow and blue panels. Something else can draw in those rows: see
// setHeader().
//
// The eyes run on their own (blinking, glancing around, changing mood).
// Anything else in the firmware - a web page today, a touch sensor
// tomorrow - asks for a mood through showMood().

#pragma once

#include <Arduino.h>
#include <Adafruit_SSD1306.h>

namespace eyes {

enum class Mood { Neutral, Happy, Angry, Sleepy, Surprised, Love };
const int MOOD_COUNT = 6;

void begin(Adafruit_SSD1306& display);

// Advances the animation and draws one frame. Call once per frame.
void update(uint32_t now);

// Switches to `mood` and holds it for `holdMs` before the eyes go back to
// choosing moods on their own.
void showMood(Mood mood, uint32_t now, uint32_t holdMs);

// Sets the mood the eyes rest in between short visits to the others
// (Neutral by default). Takes effect at the next mood change.
void setRestingMood(Mood mood);

// Keeps both eyes closed while `shut` is true, e.g. before handing the
// screen to something else. Releasing it makes the eyes open again.
void setShut(bool shut);

// Draws what goes above the eyes, e.g. the time. It is called on every
// frame before the eyes are drawn and must stay within the top 16 rows.
// nullptr (the default) leaves those rows dark.
using HeaderPainter = void (*)(Adafruit_SSD1306& display);
void setHeader(HeaderPainter painter);

Mood currentMood();

// Lowercase names ("happy", "angry"...) used by the web API.
const char* moodName(Mood mood);
bool moodFromName(const String& name, Mood& mood);

} // namespace eyes
