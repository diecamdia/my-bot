// Desk bot: animated eyes on a 0.96" SSD1306 OLED (128x64, I2C), with a
// web page to change its mood from a phone.
//
// Wiring (same pin labels on NodeMCU and Wemos D1 mini):
//   OLED GND -> GND
//   OLED VCC -> 3V3
//   OLED SCL -> D1 (GPIO5)
//   OLED SDA -> D2 (GPIO4)

#include <Arduino.h>
#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <ESP8266WiFi.h>
#include <WiFiManager.h>

#include "day_clock.h"
#include "eyes.h"
#include "info_screen.h"
#include "weather.h"
#include "web_control.h"

namespace {

const uint32_t FRAME_MS = 33; // ~30 fps
const char* const SETUP_AP_NAME = "DeskBot-Setup";
const unsigned long SETUP_TIMEOUT_S = 180;

// The eyes own the screen most of the time. Now and then they close and the
// time and weather are shown for a few seconds.
enum class Scene { Eyes, ClosingEyes, Info };
const uint32_t FIRST_INFO_AFTER_MS = 15000;
const uint32_t EYES_CLOSE_MS = 300;
const uint32_t INFO_SHOWN_MS = 5000;

Adafruit_SSD1306 display(128, 64, &Wire, -1);
bool online = false;
Scene scene = Scene::Eyes;
uint32_t sceneEndsAt = 0;
uint32_t nextInfoAt = 0;

// Returns the I2C address of the OLED (0x3C or 0x3D), or 0 if none answers.
uint8_t findDisplay() {
  for (uint8_t address : {0x3C, 0x3D}) {
    Wire.beginTransmission(address);
    if (Wire.endTransmission() == 0) return address;
  }
  return 0;
}

void showMessage(const String& text) {
  display.clearDisplay();
  display.setTextSize(1);
  display.setTextColor(SSD1306_WHITE);
  display.setCursor(0, 0);
  display.print(text);
  display.display();
}

// Joins the saved WiFi network. With none saved (or out of range) the bot
// opens its own network with a setup page, and gives up after a timeout so
// the eyes still work without WiFi.
bool connectWiFi() {
  showMessage(F("Connecting to WiFi..."));

  WiFi.hostname(web_control::HOSTNAME);
  WiFiManager manager;
  manager.setConfigPortalTimeout(SETUP_TIMEOUT_S);
  manager.setAPCallback([](WiFiManager*) {
    showMessage(String(F("WiFi setup\n\n1. Join WiFi network:\n   ")) + SETUP_AP_NAME +
                F("\n\n2. Open in browser:\n   192.168.4.1"));
  });
  return manager.autoConnect(SETUP_AP_NAME);
}

void showInfo() {
  info_screen::draw(display, day_clock::timeText(), weather::latest());

  // The screen is static now, so a slow download cannot freeze an animation.
  if (weather::needsRefresh(millis())) {
    if (weather::refresh(millis())) {
      const weather::Report& report = weather::latest();
      Serial.printf("Weather: %.1f C, %s\n", report.temperatureC,
                    weather::description(report.code));
      info_screen::draw(display, day_clock::timeText(), report);
    } else {
      Serial.println(F("Weather download failed."));
    }
  }
}

void updateScene(uint32_t now) {
  switch (scene) {
    case Scene::Eyes:
      if (online && day_clock::isSynced() && now >= nextInfoAt) {
        eyes::setShut(true);
        scene = Scene::ClosingEyes;
        sceneEndsAt = now + EYES_CLOSE_MS;
      }
      break;

    case Scene::ClosingEyes:
      if (now >= sceneEndsAt) {
        showInfo();
        scene = Scene::Info;
        sceneEndsAt = millis() + INFO_SHOWN_MS; // the download may have taken a while
      }
      break;

    case Scene::Info:
      if (now >= sceneEndsAt) {
        eyes::setShut(false);
        scene = Scene::Eyes;
        nextInfoAt = now + random(45000, 90000);
      }
      break;
  }
}

} // namespace

void setup() {
  Serial.begin(115200);
  Serial.println();
  pinMode(LED_BUILTIN, OUTPUT);

  Wire.begin(D2, D1); // SDA, SCL
  Wire.setClock(400000);

  const uint8_t address = findDisplay();
  if (address == 0 || !display.begin(SSD1306_SWITCHCAPVCC, address)) {
    Serial.println(F("OLED not found: check GND, VCC (3V3), SCL (D1), SDA (D2)."));
    while (true) { // fast blink = display problem
      digitalWrite(LED_BUILTIN, !digitalRead(LED_BUILTIN));
      delay(150);
    }
  }
  Serial.printf("OLED found at 0x%02X\n", address);

  online = connectWiFi();
  if (online) {
    web_control::begin();
    day_clock::begin();
    const String ip = WiFi.localIP().toString();
    Serial.println("Web control at http://" + ip);
    showMessage(String(F("Control me from:\n\nhttp://")) + ip + F("\n\nhttp://") +
                web_control::HOSTNAME + F(".local"));
    delay(6000);
  } else {
    Serial.println(F("No WiFi: running offline."));
  }

  randomSeed(ESP.getChipId() ^ micros());
  eyes::begin(display);
  nextInfoAt = millis() + FIRST_INFO_AFTER_MS;
}

void loop() {
  if (online) web_control::handle();

  static uint32_t lastFrameAt = 0;
  const uint32_t now = millis();
  if (now - lastFrameAt < FRAME_MS) return;
  lastFrameAt = now;

  static bool timeAnnounced = false;
  if (!timeAnnounced && day_clock::isSynced()) {
    timeAnnounced = true;
    Serial.println("Time synced: " + day_clock::timeText() +
                   (day_clock::isNight() ? " (night)" : " (day)"));
  }

  // At night the bot rests with sleepy eyes instead of wide open ones.
  eyes::setRestingMood(day_clock::isNight() ? eyes::Mood::Sleepy : eyes::Mood::Neutral);

  updateScene(now);
  if (scene != Scene::Info) eyes::update(now);
}
