#include "scenes.h"

#include "christmas.h"
#include "day_clock.h"
#include "eyes.h"
#include "info_screen.h"
#include "weather.h"

namespace scenes {

namespace {

enum class Scene { Eyes, ClosingEyes, Clock, Weather, Notice, Christmas };

// What to show once the eyes have closed. Tour is the one the bot starts on
// its own: clock, weather and, around Christmas, the tree.
enum class Plan { Tour, ClockOnly, WeatherOnly, Notice, ChristmasOnly };

const uint32_t FIRST_TOUR_AFTER_MS = 15000;
const uint32_t EYES_CLOSE_MS = 300;
const uint32_t CLOCK_SHOWN_MS = 3500;
const uint32_t WEATHER_SHOWN_MS = 4500;
const uint32_t MESSAGE_SHOWN_MS = 2000;
const uint32_t NOTICE_SHOWN_MS = 6000;
const uint32_t NOTICE_REACTION_MS = 6000;
const uint32_t CHRISTMAS_SHOWN_MS = 6000;
const uint32_t HEADER_REFRESH_MS = 1000;

Adafruit_SSD1306* display = nullptr;
bool online = false;
Scene scene = Scene::Eyes;
Plan plan = Plan::Tour;
bool planRequested = false; // set by showClock()/showWeather(), handled in update()
uint32_t sceneEndsAt = 0;
uint32_t nextTourAt = 0;
uint32_t nextHeaderAt = 0;
String headerTime; // empty until the clock is set
info_screen::NoticeKind noticeKind = info_screen::NoticeKind::Done;
String noticeText;

// Blocks for up to a few seconds. Only called while the screen is static
// or the eyes are shut, so no animation freezes half way.
void refreshWeatherIfNeeded() {
  if (!online || !weather::needsRefresh(millis())) return;

  if (weather::refresh(millis())) {
    const weather::Report& report = weather::latest();
    Serial.printf("Weather: %.1f C, %s\n", report.temperatureC,
                  weather::description(report.code));
  } else {
    Serial.println(F("Weather download failed."));
  }
}

// The time and the sky sit above the eyes. Nothing is shown until the
// clock is set, so an offline bot keeps those rows dark.
void refreshHeader(uint32_t now) {
  if (now < nextHeaderAt) return;
  nextHeaderAt = now + HEADER_REFRESH_MS;
  headerTime = day_clock::isSynced() ? day_clock::timeText() : String();
}

void paintHeader(Adafruit_SSD1306& target) {
  if (headerTime.length() == 0) return;
  info_screen::drawHeader(target, headerTime, weather::latest());
}

void enterClock() {
  info_screen::drawClock(*display, day_clock::timeText());
  refreshWeatherIfNeeded(); // ready for the weather screen that may follow
  scene = Scene::Clock;
  sceneEndsAt = millis() + CLOCK_SHOWN_MS;
}

void enterWeather() {
  refreshWeatherIfNeeded();
  scene = Scene::Weather;
  if (weather::latest().valid) {
    info_screen::drawWeather(*display, weather::latest());
    sceneEndsAt = millis() + WEATHER_SHOWN_MS;
  } else {
    info_screen::drawMessage(*display, F("Sin datos del clima"));
    sceneEndsAt = millis() + MESSAGE_SHOWN_MS;
  }
}

void enterNotice() {
  info_screen::drawNotice(*display, noticeKind, noticeText);
  scene = Scene::Notice;
  sceneEndsAt = millis() + NOTICE_SHOWN_MS;
}

void enterChristmas() {
  christmas::start();
  scene = Scene::Christmas;
  sceneEndsAt = millis() + CHRISTMAS_SHOWN_MS;
}

void enterFirstScreen() {
  if (plan == Plan::Notice) {
    enterNotice();
  } else if (plan == Plan::ChristmasOnly) {
    enterChristmas();
  } else if (plan == Plan::WeatherOnly) {
    enterWeather();
  } else {
    enterClock();
  }
}

void backToEyes(uint32_t now) {
  eyes::setShut(false);
  scene = Scene::Eyes;
  nextTourAt = now + random(45000, 90000);
}

// Called after the last clock or weather screen of a plan.
void finishInfoScreens(uint32_t now) {
  if (plan == Plan::Tour && christmas::inSeason()) {
    enterChristmas();
  } else {
    backToEyes(now);
  }
}

void startPlan(Plan requested, uint32_t now) {
  plan = requested;
  if (scene == Scene::Eyes) {
    eyes::setShut(true);
    scene = Scene::ClosingEyes;
    sceneEndsAt = now + EYES_CLOSE_MS;
  } else if (scene != Scene::ClosingEyes) {
    enterFirstScreen(); // already on an info screen: switch straight away
  }
}

} // namespace

void begin(Adafruit_SSD1306& target, bool isOnline) {
  display = &target;
  online = isOnline;
  nextTourAt = millis() + FIRST_TOUR_AFTER_MS;
  eyes::setHeader(paintHeader);
}

void update(uint32_t now) {
  if (planRequested) {
    planRequested = false;
    startPlan(plan, now);
  }

  switch (scene) {
    case Scene::Eyes:
      if (online && day_clock::isSynced() && now >= nextTourAt) {
        startPlan(Plan::Tour, now);
      }
      break;

    case Scene::ClosingEyes:
      if (now >= sceneEndsAt) enterFirstScreen();
      break;

    case Scene::Clock:
      if (now >= sceneEndsAt) {
        if (plan == Plan::Tour && weather::latest().valid) {
          enterWeather();
        } else {
          finishInfoScreens(now);
        }
      }
      break;

    case Scene::Weather:
      if (now >= sceneEndsAt) finishInfoScreens(now);
      break;

    case Scene::Christmas:
      if (now >= sceneEndsAt) backToEyes(now);
      break;

    case Scene::Notice:
      if (now >= sceneEndsAt) {
        backToEyes(now);
        const bool done = noticeKind == info_screen::NoticeKind::Done;
        eyes::showMood(done ? eyes::Mood::Happy : eyes::Mood::Surprised, now,
                       NOTICE_REACTION_MS);
      }
      break;
  }

  if (scene == Scene::Eyes || scene == Scene::ClosingEyes) {
    refreshHeader(now);
    eyes::update(now);
  } else if (scene == Scene::Christmas) {
    christmas::update(*display, now);
  }
}

void showClock() {
  plan = Plan::ClockOnly;
  planRequested = true;
}

void showWeather() {
  plan = Plan::WeatherOnly;
  planRequested = true;
}

void showChristmas() {
  plan = Plan::ChristmasOnly;
  planRequested = true;
}

void showNotice(info_screen::NoticeKind kind, const String& text) {
  noticeKind = kind;
  noticeText = "";
  for (size_t i = 0; i < text.length(); i++) {
    if ((int)noticeText.length() >= info_screen::NOTICE_MAX_CHARS) break;
    const char c = text[i];
    if (c >= ' ' && c <= '~') noticeText += c; // the screen font is ASCII only
  }
  plan = Plan::Notice;
  planRequested = true;
}

} // namespace scenes
