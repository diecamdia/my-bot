#include "info_screen.h"

namespace info_screen {

namespace {

const int SCREEN_W = 128;
const int CHAR_W = 6; // width of one character of the built-in font at size 1
const char DEGREE_SIGN = '\xF8'; // in the built-in font's CP437 table

// Weather screen layout: icon on the left, temperature on the right,
// description along the bottom.
const int ICON_CX = 26;
const int ICON_CY = 24;
const int TEMPERATURE_LEFT = 50; // leaves 78 px: "18°C" at size 3 is 72 px wide

// Header layout: the time with the small icon to its right, centred as one.
// At this text size a character is as tall as the header.
const int HEADER_TEXT_SIZE = 2;
const int HEADER_TEXT_Y = 1;
const int HEADER_GAP = 6;
const int SMALL_ICON_W = 16;
const int SMALL_ICON_CY = 8;

void printCentred(Adafruit_SSD1306& display, const String& text, int left, int right, int y,
                  int size) {
  const int width = text.length() * CHAR_W * size;
  display.setTextSize(size);
  display.setCursor(max(left, left + (right - left - width) / 2), y);
  display.print(text);
}

void drawSun(Adafruit_SSD1306& d, int cx, int cy, int radius) {
  d.fillCircle(cx, cy, radius, SSD1306_WHITE);
  for (int i = 0; i < 8; i++) {
    const float angle = i * PI / 4;
    const float c = cosf(angle);
    const float s = sinf(angle);
    d.drawLine(cx + lround(c * (radius + 3)), cy + lround(s * (radius + 3)),
               cx + lround(c * (radius + 7)), cy + lround(s * (radius + 7)), SSD1306_WHITE);
  }
}

void drawMoon(Adafruit_SSD1306& d, int cx, int cy, int radius) {
  d.fillCircle(cx, cy, radius, SSD1306_WHITE);
  // Bite a circle out of the upper right to leave a crescent.
  d.fillCircle(cx + radius / 2, cy - radius / 3, radius - 1, SSD1306_BLACK);
}

void drawSunOrMoon(Adafruit_SSD1306& d, int cx, int cy, int radius, bool isDay) {
  if (isDay) {
    drawSun(d, cx, cy, radius);
  } else {
    drawMoon(d, cx, cy, radius + 3);
  }
}

// `grow` inflates the shape; drawing it in black first leaves a gap around
// the cloud when it overlaps something else.
void drawCloud(Adafruit_SSD1306& d, int cx, int cy, uint16_t color, int grow = 0) {
  d.fillCircle(cx - 9, cy + 3, 8 + grow, color);
  d.fillCircle(cx + 1, cy - 3, 11 + grow, color);
  d.fillCircle(cx + 11, cy + 4, 7 + grow, color);
  d.fillRoundRect(cx - 17 - grow, cy + 3 - grow, 36 + 2 * grow, 9 + 2 * grow, 4 + grow, color);
}

void drawIcon(Adafruit_SSD1306& d, weather::Sky sky, bool isDay) {
  const int cx = ICON_CX;
  const int cy = ICON_CY;
  const int cloudY = cy - 6; // clouds sit higher when something falls from them

  switch (sky) {
    case weather::Sky::Clear:
      drawSunOrMoon(d, cx, cy, 9, isDay);
      break;

    case weather::Sky::PartlyCloudy:
      drawSunOrMoon(d, cx + 9, cy - 8, 6, isDay);
      drawCloud(d, cx - 3, cy + 6, SSD1306_BLACK, 2);
      drawCloud(d, cx - 3, cy + 6, SSD1306_WHITE);
      break;

    case weather::Sky::Cloudy:
      drawCloud(d, cx, cy, SSD1306_WHITE);
      break;

    case weather::Sky::Fog:
      for (int i = 0; i < 4; i++) {
        const int shift = (i % 2) ? 5 : 0;
        d.fillRoundRect(cx - 18 + shift, cy - 13 + i * 8, 31, 3, 1, SSD1306_WHITE);
      }
      break;

    case weather::Sky::Rain:
      drawCloud(d, cx, cloudY, SSD1306_WHITE);
      for (int i = 0; i < 3; i++) {
        const int x = cx - 9 + i * 10;
        d.drawLine(x, cy + 10, x - 3, cy + 18, SSD1306_WHITE);
        d.drawLine(x + 1, cy + 10, x - 2, cy + 18, SSD1306_WHITE);
      }
      break;

    case weather::Sky::Snow:
      drawCloud(d, cx, cloudY, SSD1306_WHITE);
      for (int i = 0; i < 3; i++) {
        d.fillCircle(cx - 10 + i * 10, cy + ((i % 2) ? 17 : 12), 2, SSD1306_WHITE);
      }
      break;

    case weather::Sky::Storm:
      drawCloud(d, cx, cloudY, SSD1306_WHITE);
      // Lightning bolt: two triangles joined at the kink.
      d.fillTriangle(cx + 3, cy + 8, cx - 5, cy + 15, cx + 1, cy + 15, SSD1306_WHITE);
      d.fillTriangle(cx - 1, cy + 13, cx + 5, cy + 13, cx - 3, cy + 21, SSD1306_WHITE);
      break;

    case weather::Sky::Unknown:
      d.setTextSize(3);
      d.setCursor(cx - 9, cy - 12);
      d.print('?');
      break;
  }
}

// The small icons are the same skies redrawn to fit SMALL_ICON_W x 15
// pixels around (cx, cy); the large shapes do not survive being scaled down.

void drawSmallCloud(Adafruit_SSD1306& d, int cx, int cy, uint16_t color, int grow = 0) {
  d.fillCircle(cx - 3, cy + 1, 3 + grow, color);
  d.fillCircle(cx + 2, cy - 1, 4 + grow, color);
  d.fillRoundRect(cx - 7 - grow, cy + 1 - grow, 15 + 2 * grow, 4 + 2 * grow, 2 + grow, color);
}

void drawSmallSun(Adafruit_SSD1306& d, int cx, int cy) {
  d.fillCircle(cx, cy, 3, SSD1306_WHITE);
  for (int side = -1; side <= 1; side += 2) {
    d.drawFastHLine(side > 0 ? cx + 5 : cx - 6, cy, 2, SSD1306_WHITE);
    d.drawFastVLine(cx, side > 0 ? cy + 5 : cy - 6, 2, SSD1306_WHITE);
    d.drawPixel(cx + side * 4, cy - 4, SSD1306_WHITE);
    d.drawPixel(cx + side * 4, cy + 4, SSD1306_WHITE);
  }
}

void drawSmallIcon(Adafruit_SSD1306& d, weather::Sky sky, bool isDay, int cx, int cy) {
  const int cloudY = cy - 2; // clouds sit higher when something falls from them

  switch (sky) {
    case weather::Sky::Clear:
      if (isDay) {
        drawSmallSun(d, cx, cy);
      } else {
        d.fillCircle(cx, cy, 6, SSD1306_WHITE);
        d.fillCircle(cx + 3, cy - 2, 5, SSD1306_BLACK); // leaves a crescent
      }
      break;

    case weather::Sky::PartlyCloudy:
      if (isDay) {
        d.fillCircle(cx + 4, cy - 5, 3, SSD1306_WHITE);
      } else {
        d.fillCircle(cx + 5, cy - 4, 3, SSD1306_WHITE);
        d.fillCircle(cx + 7, cy - 6, 3, SSD1306_BLACK);
      }
      drawSmallCloud(d, cx - 1, cy + 2, SSD1306_BLACK, 1);
      drawSmallCloud(d, cx - 1, cy + 2, SSD1306_WHITE);
      break;

    case weather::Sky::Cloudy:
      drawSmallCloud(d, cx, cy, SSD1306_WHITE);
      break;

    case weather::Sky::Fog:
      for (int i = 0; i < 3; i++) {
        d.fillRect(cx - 7 + ((i % 2) ? 2 : 0), cy - 5 + i * 4, 13, 2, SSD1306_WHITE);
      }
      break;

    case weather::Sky::Rain:
      drawSmallCloud(d, cx, cloudY, SSD1306_WHITE);
      for (int i = 0; i < 3; i++) {
        const int x = cx - 4 + i * 4;
        d.drawLine(x, cy + 4, x - 1, cy + 6, SSD1306_WHITE);
      }
      break;

    case weather::Sky::Snow:
      drawSmallCloud(d, cx, cloudY, SSD1306_WHITE);
      for (int i = 0; i < 3; i++) {
        d.fillRect(cx - 6 + i * 5, cy + ((i % 2) ? 5 : 4), 2, 2, SSD1306_WHITE);
      }
      break;

    case weather::Sky::Storm:
      drawSmallCloud(d, cx, cloudY, SSD1306_WHITE);
      d.fillTriangle(cx + 2, cy + 2, cx - 2, cy + 4, cx + 1, cy + 4, SSD1306_WHITE);
      d.fillTriangle(cx - 1, cy + 4, cx + 2, cy + 4, cx - 2, cy + 6, SSD1306_WHITE);
      break;

    case weather::Sky::Unknown:
      break; // nothing to draw: the time stands alone
  }
}

} // namespace

void drawClock(Adafruit_SSD1306& display, const String& timeText) {
  display.clearDisplay();
  display.setTextColor(SSD1306_WHITE);
  printCentred(display, timeText, 0, SCREEN_W, 16, 4);
  display.display();
}

void drawNotice(Adafruit_SSD1306& display, NoticeKind kind, const String& text) {
  const int cx = SCREEN_W / 2;
  const int cy = 17;

  display.clearDisplay();
  display.setTextColor(SSD1306_WHITE);
  display.setTextWrap(false);

  // White badge with the symbol carved out in black.
  display.fillCircle(cx, cy, 14, SSD1306_WHITE);
  if (kind == NoticeKind::Done) {
    for (int thickness = 0; thickness < 3; thickness++) {
      display.drawLine(cx - 7, cy + thickness, cx - 2, cy + 5 + thickness, SSD1306_BLACK);
      display.drawLine(cx - 2, cy + 5 + thickness, cx + 7, cy - 5 + thickness, SSD1306_BLACK);
    }
  } else {
    display.fillRoundRect(cx - 2, cy - 9, 4, 12, 1, SSD1306_BLACK);
    display.fillCircle(cx, cy + 8, 2, SSD1306_BLACK);
  }

  if ((int)text.length() <= NOTICE_LINE_CHARS) {
    printCentred(display, text, 0, SCREEN_W, 44, 1);
  } else {
    // Break at the last space that fits; with none, cut the word.
    int split = text.lastIndexOf(' ', NOTICE_LINE_CHARS);
    const bool atSpace = split > 0;
    if (!atSpace) split = NOTICE_LINE_CHARS;
    const String second = text.substring(atSpace ? split + 1 : split);
    printCentred(display, text.substring(0, split), 0, SCREEN_W, 40, 1);
    printCentred(display, second.substring(0, NOTICE_LINE_CHARS), 0, SCREEN_W, 52, 1);
  }
  display.display();
}

void drawMessage(Adafruit_SSD1306& display, const String& text) {
  display.clearDisplay();
  display.setTextColor(SSD1306_WHITE);
  printCentred(display, text, 0, SCREEN_W, 28, 1);
  display.display();
}

void drawWeather(Adafruit_SSD1306& display, const weather::Report& report) {
  display.clearDisplay();
  display.cp437(true);
  display.setTextWrap(false); // never let a long text spill onto the next line
  display.setTextColor(SSD1306_WHITE);

  drawIcon(display, weather::sky(report.code), report.isDay);

  String temperature(lround(report.temperatureC));
  temperature += DEGREE_SIGN;
  temperature += 'C';
  // Use the large size only when the whole text fits beside the icon
  // ("18°C" does, "-10°C" does not).
  const int available = SCREEN_W - TEMPERATURE_LEFT;
  const int size = (int)temperature.length() * CHAR_W * 3 <= available ? 3 : 2;
  printCentred(display, temperature, TEMPERATURE_LEFT, SCREEN_W, size == 3 ? 12 : 16, size);

  printCentred(display, weather::description(report.code), 0, SCREEN_W, 54, 1);
  display.display();
}

void drawHeader(Adafruit_SSD1306& display, const String& timeText,
                const weather::Report& report) {
  const weather::Sky sky = report.valid ? weather::sky(report.code) : weather::Sky::Unknown;
  const bool withIcon = sky != weather::Sky::Unknown;

  // The last character has no gap after it, so it does not count.
  const int textWidth = timeText.length() * CHAR_W * HEADER_TEXT_SIZE - HEADER_TEXT_SIZE;
  const int width = textWidth + (withIcon ? HEADER_GAP + SMALL_ICON_W : 0);
  const int left = (SCREEN_W - width) / 2;

  display.setTextSize(HEADER_TEXT_SIZE);
  display.setTextColor(SSD1306_WHITE);
  display.setTextWrap(false);
  display.setCursor(left, HEADER_TEXT_Y);
  display.print(timeText);

  if (withIcon) {
    drawSmallIcon(display, sky, report.isDay,
                  left + textWidth + HEADER_GAP + SMALL_ICON_W / 2, SMALL_ICON_CY);
  }
}

} // namespace info_screen
