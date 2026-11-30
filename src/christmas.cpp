#include "christmas.h"

#include "day_clock.h"

namespace christmas {

namespace {

const int SCREEN_W = 128;
const int TREE_X = SCREEN_W / 2;

// The star sits in the top 16 rows, which are yellow on two-colour panels;
// the tree starts right below them.
const int STAR_Y = 8;
const int STAR_OUTER = 7;
const int STAR_INNER = 3;

// The tree is three triangles, each wider and lower than the one above.
struct Tier {
  int apexY;
  int baseY;
  int halfWidth;
};
const Tier TIERS[] = {{17, 31, 11}, {25, 43, 17}, {36, 56, 23}};

const int TRUNK_W = 7;
const int TRUNK_TOP = 57;
const int GROUND_Y = 62; // snow on the ground fills the rows from here down

// Baubles are dark dots on the tree. Every other one shows at a time, and
// the two groups swap, which reads as lights twinkling.
struct Point {
  int x;
  int y;
};
const Point BAUBLES[] = {{64, 26}, {59, 29}, {69, 30}, {64, 36}, {55, 40}, {73, 40},
                         {62, 46}, {50, 53}, {70, 51}, {78, 53}, {60, 53}};
const uint32_t TWINKLE_MS = 400;

// Positions in pixels, speeds in pixels per frame.
struct Flake {
  float x;
  float y;
  float fall;
  float drift;
};
const int FLAKE_COUNT = 18;
Flake flakes[FLAKE_COUNT];

float randomBetween(float low, float high) {
  return low + (high - low) * random(1000) / 1000.0f;
}

// `anywhere` spreads the flakes over the whole sky; otherwise the flake
// starts again from the top.
void scatter(Flake& flake, bool anywhere) {
  flake.x = random(SCREEN_W);
  flake.y = anywhere ? random(GROUND_Y) : 0;
  flake.fall = randomBetween(0.4f, 1.0f);
  flake.drift = randomBetween(-0.2f, 0.2f);
}

void drawSnow(Adafruit_SSD1306& d) {
  for (Flake& flake : flakes) {
    flake.y += flake.fall;
    flake.x += flake.drift;
    if (flake.y >= GROUND_Y) scatter(flake, false);
    if (flake.x < 0) flake.x += SCREEN_W;
    if (flake.x >= SCREEN_W) flake.x -= SCREEN_W;
    d.drawPixel((int)flake.x, (int)flake.y, SSD1306_WHITE);
  }
  d.fillRect(0, GROUND_Y, SCREEN_W, d.height() - GROUND_Y, SSD1306_WHITE);
}

void drawTree(Adafruit_SSD1306& d, uint32_t now) {
  // A slightly larger black copy first, so each tier stands out from the
  // one above it and no snowflake touches the tree.
  for (const Tier& tier : TIERS) {
    d.fillTriangle(TREE_X, tier.apexY - 1, TREE_X - tier.halfWidth - 2, tier.baseY + 1,
                   TREE_X + tier.halfWidth + 2, tier.baseY + 1, SSD1306_BLACK);
  }
  for (const Tier& tier : TIERS) {
    d.fillTriangle(TREE_X, tier.apexY, TREE_X - tier.halfWidth, tier.baseY,
                   TREE_X + tier.halfWidth, tier.baseY, SSD1306_WHITE);
  }
  d.fillRect(TREE_X - TRUNK_W / 2, TRUNK_TOP, TRUNK_W, GROUND_Y - TRUNK_TOP, SSD1306_WHITE);

  const int group = (now / TWINKLE_MS) % 2;
  int index = 0;
  for (const Point& bauble : BAUBLES) {
    if (index++ % 2 == group) d.fillCircle(bauble.x, bauble.y, 1, SSD1306_BLACK);
  }
}

// Five points: a triangle for each, around a filled middle.
void drawStar(Adafruit_SSD1306& d, int cx, int cy) {
  const float step = 2 * PI / 5;

  d.fillCircle(cx, cy, STAR_INNER - 1, SSD1306_WHITE);
  for (int i = 0; i < 5; i++) {
    const float tip = -PI / 2 + i * step;
    const float left = tip - step / 2;
    const float right = tip + step / 2;
    d.fillTriangle(cx + lround(STAR_OUTER * cosf(tip)), cy + lround(STAR_OUTER * sinf(tip)),
                   cx + lround(STAR_INNER * cosf(left)), cy + lround(STAR_INNER * sinf(left)),
                   cx + lround(STAR_INNER * cosf(right)), cy + lround(STAR_INNER * sinf(right)),
                   SSD1306_WHITE);
  }
}

} // namespace

bool inSeason() {
  int month;
  int day;
  if (!day_clock::today(month, day)) return false;

  // The season runs over the new year, so it is the days from its first
  // one to the end of the year plus those up to its last one.
  const int date = month * 100 + day;
  return date >= SEASON_FIRST_MONTH * 100 + SEASON_FIRST_DAY ||
         date <= SEASON_LAST_MONTH * 100 + SEASON_LAST_DAY;
}

void start() {
  for (Flake& flake : flakes) scatter(flake, true);
}

void update(Adafruit_SSD1306& display, uint32_t now) {
  display.clearDisplay();
  drawSnow(display);
  drawTree(display, now);
  drawStar(display, TREE_X, STAR_Y);
  display.display();
}

} // namespace christmas
