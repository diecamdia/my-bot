#include "eyes.h"

namespace eyes {

namespace {

const int SCREEN_W = 128;
const int SCREEN_H = 64;

// The panel has two colours: the top rows are yellow and the rest blue,
// with a thin dark line between them. The eyes stay in the blue part so
// they are never split in two colours.
const int EYES_TOP = 16;
const int EYES_CENTRE_Y = (EYES_TOP + SCREEN_H) / 2;

// Eye geometry, in pixels.
const int EYE_W = 32;
const int EYE_H = 36;
const int EYE_GAP = 16;
const int EYE_CORNER = 9;
const int BLINK_H = 3;
const int CLOSED_H = BLINK_H + 4; // at or below this the eye reads as shut
const int HEART_R = 8;
const int MAX_LOOK_X = 14;
const int MAX_LOOK_Y = 6;
const float PARALLAX = 0.12f; // the eye on the side being looked at grows

const uint32_t BLINK_MS = 180;
const uint8_t LEFT_EYE = 1 << 0;
const uint8_t RIGHT_EYE = 1 << 1;
const uint8_t BOTH_EYES = LEFT_EYE | RIGHT_EYE;

const char* const MOOD_NAMES[MOOD_COUNT] = {"neutral", "happy",     "angry",
                                            "sleepy",  "surprised", "love"};

struct MoodStyle {
  int width;
  int height;
  int corner;
};

MoodStyle styleFor(Mood m) {
  switch (m) {
    case Mood::Happy:     return {EYE_W, EYE_H - 6, EYE_CORNER};
    case Mood::Sleepy:    return {EYE_W, EYE_H / 3, EYE_CORNER};
    case Mood::Surprised: return {27, 38, 13};
    default:              return {EYE_W, EYE_H, EYE_CORNER};
  }
}

// A value that glides towards its target a little on every frame.
struct Eased {
  float value;
  float target;
  float speed; // 0..1, fraction of the remaining distance covered per frame

  void step() { value += (target - value) * speed; }
};

Adafruit_SSD1306* display = nullptr;
HeaderPainter headerPainter = nullptr;

Eased lookX{0, 0, 0.25f};
Eased lookY{0, 0, 0.25f};
Eased eyeWidth{EYE_W, EYE_W, 0.3f};
// Index 0 is the left eye, 1 the right one. They start shut so the bot
// "wakes up" on boot.
Eased eyeHeight[2] = {{BLINK_H, EYE_H, 0.5f}, {BLINK_H, EYE_H, 0.5f}};

Mood mood = Mood::Neutral;
Mood pendingMood = Mood::Neutral; // applied while the eyes are shut
Mood restingMood = Mood::Neutral;
bool forcedShut = false;
uint8_t blinkingEyes = 0;
uint32_t blinkEndsAt = 0;
uint32_t nextBlinkAt = 0;
uint32_t nextLookAt = 0;
uint32_t nextMoodAt = 0;

void startBlink(uint32_t now, uint8_t eyes) {
  blinkingEyes = eyes;
  blinkEndsAt = now + BLINK_MS;
}

bool eyesShut() {
  return eyeHeight[0].value <= CLOSED_H && eyeHeight[1].value <= CLOSED_H;
}

void drawHeart(int cx, int cy, int r) {
  display->fillCircle(cx - r, cy - r, r, SSD1306_WHITE);
  display->fillCircle(cx + r, cy - r, r, SSD1306_WHITE);
  const int shoulder = r * 18 / 10;
  display->fillTriangle(cx - shoulder, cy - r * 4 / 10, cx + shoulder, cy - r * 4 / 10,
                        cx, cy + 2 * r, SSD1306_WHITE);
}

int heartRadius(uint32_t now) {
  return HEART_R + lround(1.5f * sinf(now / 150.0f)); // heartbeat
}

// Rows an eye of height `h` covers on screen, centred on its middle row.
int rowsCovered(int h, uint32_t now) {
  const bool heart = mood == Mood::Love && h > CLOSED_H;
  return heart ? 4 * heartRadius(now) + 1 : h;
}

void drawEye(int cx, int cy, int w, int h, bool isLeft, uint32_t now) {
  const bool shut = h <= CLOSED_H;

  if (mood == Mood::Love && !shut) {
    drawHeart(cx, cy, heartRadius(now));
    return;
  }

  const int x = cx - w / 2;
  const int y = cy - h / 2;
  const int corner = min(styleFor(mood).corner, min(w, h) / 2);
  display->fillRoundRect(x, y, w, h, corner, SSD1306_WHITE);

  if (shut) return; // no mood detail to carve on a closed eyelid

  if (mood == Mood::Happy) {
    // Carve the bottom with a circle so the eye becomes an arch.
    display->fillCircle(cx, y + h + w / 4, w * 7 / 10, SSD1306_BLACK);
  } else if (mood == Mood::Angry) {
    // Slanted brow: cut a triangle that is deeper towards the nose.
    const int left = x - 1;
    const int right = x + w + 1;
    const int top = y - 1;
    const int innerX = isLeft ? right : left;
    display->fillTriangle(left, top, right, top, innerX, y + h / 2, SSD1306_BLACK);
  }
}

void render(uint32_t now) {
  const int cx = SCREEN_W / 2 + lround(lookX.value);
  const int w = lround(eyeWidth.value);
  const int offset = (EYE_GAP + EYE_W) / 2;
  const float lean = lookX.value / MAX_LOOK_X * PARALLAX;

  int height[2];
  int tallest = 0;
  for (int i = 0; i < 2; i++) {
    const int side = (i == 0) ? -1 : 1;
    height[i] = max(BLINK_H, (int)lround(eyeHeight[i].value * (1 + side * lean)));
    tallest = max(tallest, rowsCovered(height[i], now));
  }
  // Looking up or down stops where the tallest eye would leave the blue part.
  const int reach = (tallest + 1) / 2;
  const int cy = constrain(EYES_CENTRE_Y + (int)lround(lookY.value),
                           EYES_TOP + reach, SCREEN_H - reach);

  display->clearDisplay();
  if (headerPainter != nullptr) headerPainter(*display);
  for (int i = 0; i < 2; i++) {
    const int side = (i == 0) ? -1 : 1;
    drawEye(cx + side * offset, cy, w, height[i], i == 0, now);
  }
  display->display();
}

Mood randomMoodOtherThan(Mood excluded) {
  Mood candidate;
  do {
    candidate = static_cast<Mood>(random(MOOD_COUNT));
  } while (candidate == excluded);
  return candidate;
}

void updateBehaviour(uint32_t now) {
  if (now >= nextBlinkAt) {
    const bool wink = mood == Mood::Neutral && random(10) == 0;
    startBlink(now, wink ? (random(2) ? LEFT_EYE : RIGHT_EYE) : BOTH_EYES);
    // Now and then blink twice in a row, like people do.
    nextBlinkAt = now + (random(5) == 0 ? 350 : random(2000, 6000));
  }

  if (now >= nextMoodAt) {
    // The eyes stay in the resting mood; the others are short visits. The
    // switch happens behind a blink so the shape never pops on screen.
    const bool wasResting = mood == restingMood;
    pendingMood = wasResting ? randomMoodOtherThan(restingMood) : restingMood;
    startBlink(now, BOTH_EYES);
    nextMoodAt = now + (wasResting ? random(3000, 6000) : random(8000, 15000));
  }
  if (pendingMood != mood && eyesShut()) mood = pendingMood;

  const MoodStyle style = styleFor(mood);
  const bool blinking = now < blinkEndsAt;
  eyeWidth.target = style.width;
  for (int i = 0; i < 2; i++) {
    const bool thisEyeBlinks = forcedShut || (blinking && (blinkingEyes & (1 << i)));
    eyeHeight[i].target = thisEyeBlinks ? BLINK_H : style.height;
  }

  if (now >= nextLookAt) {
    // Half of the time come back to the centre, otherwise glance somewhere.
    const bool centre = random(2) == 0;
    lookX.target = centre ? 0 : random(-MAX_LOOK_X, MAX_LOOK_X + 1);
    lookY.target = centre ? 0 : random(-MAX_LOOK_Y, MAX_LOOK_Y + 1);
    nextLookAt = now + random(800, 3500);
  }
}

} // namespace

void begin(Adafruit_SSD1306& target) {
  display = &target;
  const uint32_t now = millis();
  nextBlinkAt = now + 2500;
  nextLookAt = now + 1500;
  nextMoodAt = now + 6000;
}

void update(uint32_t now) {
  updateBehaviour(now);
  lookX.step();
  lookY.step();
  eyeWidth.step();
  eyeHeight[0].step();
  eyeHeight[1].step();
  render(now);
}

void showMood(Mood requested, uint32_t now, uint32_t holdMs) {
  pendingMood = requested;
  startBlink(now, BOTH_EYES);
  nextMoodAt = now + holdMs;
}

void setRestingMood(Mood m) { restingMood = m; }

void setShut(bool shut) { forcedShut = shut; }

void setHeader(HeaderPainter painter) { headerPainter = painter; }

Mood currentMood() { return pendingMood; }

const char* moodName(Mood m) { return MOOD_NAMES[static_cast<int>(m)]; }

bool moodFromName(const String& name, Mood& result) {
  for (int i = 0; i < MOOD_COUNT; i++) {
    if (name == MOOD_NAMES[i]) {
      result = static_cast<Mood>(i);
      return true;
    }
  }
  return false;
}

} // namespace eyes
