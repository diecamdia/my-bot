// Desk bot: animated eyes on a 0.96" SSD1306 OLED (128x64, I2C), with a
// web page to control it from a phone.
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
#include "scenes.h"
#include "web_control.h"

namespace {

const uint32_t FRAME_MS = 33; // ~30 fps
const char* const SETUP_AP_NAME = "DeskBot-Setup";
const unsigned long SETUP_TIMEOUT_S = 180;

Adafruit_SSD1306 display(128, 64, &Wire, -1);
bool online = false;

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
  scenes::begin(display, online);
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
  scenes::update(now);
}
