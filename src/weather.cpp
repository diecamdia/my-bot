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

Report report{false, 0, 0, true};
uint32_t fetchedAt = 0;
uint32_t lastAttemptAt = 0;
bool attempted = false;

String requestUrl() {
  String url = F("http://api.open-meteo.com/v1/forecast?latitude=");
  url += String(WEATHER_LATITUDE, 4);
  url += F("&longitude=");
  url += String(WEATHER_LONGITUDE, 4);
  url += F("&current=temperature_2m,weather_code,is_day");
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
  report.isDay = current["is_day"] | 1; // assume day if the field is missing
  fetchedAt = now;
  return true;
}

const Report& latest() { return report; }

// WMO weather interpretation codes, as documented by Open-Meteo. The texts
// are shown on the bot's screen, in Spanish. Keep them to 21 characters (one
// line of the screen) and plain ASCII.
const char* description(int code) {
  if (code == 0) return "Despejado";
  if (code == 1) return "Poco nuboso";
  if (code == 2) return "Parcialmente nublado";
  if (code == 3) return "Nublado";
  if (code == 45 || code == 48) return "Niebla";
  if (code >= 51 && code <= 57) return "Llovizna";
  if (code >= 61 && code <= 67) return "Lluvia";
  if (code >= 71 && code <= 77) return "Nieve";
  if (code >= 80 && code <= 82) return "Chubascos";
  if (code == 85 || code == 86) return "Chubascos de nieve";
  if (code >= 95 && code <= 99) return "Tormenta";
  return "Desconocido";
}

Sky sky(int code) {
  if (code == 0 || code == 1) return Sky::Clear;
  if (code == 2) return Sky::PartlyCloudy;
  if (code == 3) return Sky::Cloudy;
  if (code == 45 || code == 48) return Sky::Fog;
  if ((code >= 51 && code <= 67) || (code >= 80 && code <= 82)) return Sky::Rain;
  if ((code >= 71 && code <= 77) || code == 85 || code == 86) return Sky::Snow;
  if (code >= 95 && code <= 99) return Sky::Storm;
  return Sky::Unknown;
}

} // namespace weather
