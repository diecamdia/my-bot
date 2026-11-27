// Current weather from Open-Meteo (https://open-meteo.com), which needs no
// account or API key. The location comes from include/local_config.h.

#pragma once

#include <Arduino.h>

namespace weather {

struct Report {
  bool valid;         // false until the first successful download
  float temperatureC;
  int code;           // WMO weather code
  bool isDay;         // false between sunset and sunrise at the location
};

// The handful of skies the bot can draw. Many WMO codes map to each one.
enum class Sky { Clear, PartlyCloudy, Cloudy, Fog, Rain, Snow, Storm, Unknown };

// True when it is time to download again: no report yet, or the last one is
// old. After a failed download it stays false for a minute, so a network
// problem does not turn into a retry on every call.
bool needsRefresh(uint32_t now);

// Downloads the current weather. Blocks for up to a few seconds, so call it
// while nothing is animating. Returns true on success.
bool refresh(uint32_t now);

const Report& latest();

// Short Spanish text for a WMO weather code, e.g. "Lluvia".
const char* description(int code);

// Which sky to draw for a WMO weather code.
Sky sky(int code);

} // namespace weather
