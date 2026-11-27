#include "info_screen.h"

namespace info_screen {

namespace {

const int SCREEN_W = 128;
const int CHAR_W = 6; // width of one character of the built-in font at size 1
const char DEGREE_SIGN = '\xF8'; // in the built-in font's CP437 table

void printCentred(Adafruit_SSD1306& display, const String& text, int y, int size) {
  const int width = text.length() * CHAR_W * size;
  display.setTextSize(size);
  display.setCursor(max(0, (SCREEN_W - width) / 2), y);
  display.print(text);
}

} // namespace

void draw(Adafruit_SSD1306& display, const String& timeText, const weather::Report& report) {
  display.clearDisplay();
  display.cp437(true);
  display.setTextColor(SSD1306_WHITE);

  if (!report.valid) {
    printCentred(display, timeText, 20, 3);
    display.display();
    return;
  }

  printCentred(display, timeText, 2, 3);

  String temperature(lround(report.temperatureC));
  temperature += DEGREE_SIGN;
  temperature += 'C';
  printCentred(display, temperature, 32, 2);

  printCentred(display, weather::description(report.code), 54, 1);
  display.display();
}

} // namespace info_screen
