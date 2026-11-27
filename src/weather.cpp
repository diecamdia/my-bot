#include "weather.h"

#include <ArduinoJson.h>
#include <ESP8266HTTPClient.h>
#include <WiFiClient.h>

#if __has_include("local_config.h")
#include "local_config.h"
#endif

// Fallback location (Madrid) when there is no local_config.h.
#ifndef WEATHER_LATITUDE
#define WEATHER_LATITUDE 40.4168
#define WEATHER_LONGITUDE -3.7038
#endif

namespace weather {

namespace {

const uint32_t REFRESH_EVERY_MS = 15UL * 60 * 1000;
const uint32_t RETRY_AFTER_MS = 60UL * 1000;
const uint16_t HTTP_TIMEOUT_MS = 3000;

Report report{false, 0, 0};
uint32_t fetchedAt = 0;
uint32_t lastAttemptAt = 0;
bool attempted = false;

String requestUrl() {
  String url = F("http://api.open-meteo.com/v1/forecast?latitude=");
  url += String(WEATHER_LATITUDE, 4);
  url += F("&longitude=");
  url += String(WEATHER_LONGITUDE, 4);
  url += F("&current=temperature_2m,weather_code");
  return url;
}

} // namespace

bool needsRefresh(uint32_t now) {
  if (attempted && now - lastAttemptAt < RETRY_AFTER_MS) return false;
  return !report.valid || now - fetchedAt >= REFRESH_EVERY_MS;
}

bool refresh(uint32_t now) {
  attempted = true;
  lastAttemptAt = now;

  WiFiClient client;
  HTTPClient http;
  http.setTimeout(HTTP_TIMEOUT_MS);
  if (!http.begin(client, requestUrl())) return false;

  const int status = http.GET();
  const String body = (status == HTTP_CODE_OK) ? http.getString() : String();
  http.end();
  if (status != HTTP_CODE_OK) return false;

  JsonDocument doc;
  if (deserializeJson(doc, body)) return false;
  JsonVariant current = doc["current"];
  if (!current["temperature_2m"].is<float>() || !current["weather_code"].is<int>()) {
    return false;
  }

  report.valid = true;
  report.temperatureC = current["temperature_2m"].as<float>();
  report.code = current["weather_code"].as<int>();
  fetchedAt = now;
  return true;
}

const Report& latest() { return report; }

// WMO weather interpretation codes, as documented by Open-Meteo.
const char* description(int code) {
  if (code == 0) return "Clear";
  if (code == 1) return "Mostly clear";
  if (code == 2) return "Partly cloudy";
  if (code == 3) return "Overcast";
  if (code == 45 || code == 48) return "Fog";
  if (code >= 51 && code <= 57) return "Drizzle";
  if (code >= 61 && code <= 67) return "Rain";
  if (code >= 71 && code <= 77) return "Snow";
  if (code >= 80 && code <= 82) return "Showers";
  if (code == 85 || code == 86) return "Snow showers";
  if (code >= 95 && code <= 99) return "Thunderstorm";
  return "Unknown";
}

} // namespace weather
