#include "web_control.h"

#include <Arduino.h>
#include <ESP8266WebServer.h>
#include <ESP8266mDNS.h>

#include "eyes.h"
#include "scenes.h"

namespace web_control {

namespace {

// How long a mood picked on the page stays before the bot acts on its own again.
const uint32_t MOOD_HOLD_MS = 20000;

ESP8266WebServer server(80);

const char PAGE[] PROGMEM = R"HTML(<!doctype html>
<html lang="en">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>Desk bot</title>
<style>
  body { margin: 0; padding: 24px; background: #111; color: #eee;
         font-family: system-ui, sans-serif; text-align: center; }
  h1 { font-size: 20px; font-weight: 500; }
  h2 { font-size: 14px; font-weight: 500; color: #888; margin: 28px 0 0; }
  .moods { display: grid; grid-template-columns: 1fr 1fr; gap: 12px;
           max-width: 360px; margin: 12px auto 24px; }
  button { padding: 22px 8px; font-size: 18px; color: #eee; background: #222;
           border: 1px solid #444; border-radius: 12px; }
  button.active { background: #eee; color: #111; }
  p { color: #888; font-size: 14px; }
</style>
</head>
<body>
<h1>Desk bot</h1>
<h2>Mood</h2>
<div class="moods" id="moods"></div>
<h2>Show on screen</h2>
<div class="moods">
  <button onclick="showScreen('clock')">Time</button>
  <button onclick="showScreen('weather')">Weather</button>
  <button onclick="showScreen('christmas')">Christmas</button>
</div>
<p id="status">Connecting...</p>
<script>
const MOODS = ['neutral', 'happy', 'angry', 'sleepy', 'surprised', 'love'];
const box = document.getElementById('moods');
const status = document.getElementById('status');

function show(mood) {
  for (const b of box.children) b.classList.toggle('active', b.dataset.mood === mood);
  status.textContent = 'Mood: ' + mood;
}

async function showScreen(name) {
  try {
    await fetch('/show', { method: 'POST', body: new URLSearchParams({ name }) });
  } catch (e) {
    status.textContent = 'Bot not reachable';
  }
}

async function refresh() {
  try {
    show((await (await fetch('/state')).json()).mood);
  } catch (e) {
    status.textContent = 'Bot not reachable';
  }
}

for (const mood of MOODS) {
  const b = document.createElement('button');
  b.textContent = mood[0].toUpperCase() + mood.slice(1);
  b.dataset.mood = mood;
  b.onclick = async () => {
    try {
      const r = await fetch('/mood', { method: 'POST', body: new URLSearchParams({ name: mood }) });
      if (r.ok) show(mood);
    } catch (e) {
      status.textContent = 'Bot not reachable';
    }
  };
  box.appendChild(b);
}

refresh();
setInterval(refresh, 2000);
</script>
</body>
</html>
)HTML";

void sendState() {
  String body = F("{\"mood\":\"");
  body += eyes::moodName(eyes::currentMood());
  body += F("\"}");
  server.send(200, F("application/json"), body);
}

void handleSetMood() {
  eyes::Mood mood;
  if (!eyes::moodFromName(server.arg("name"), mood)) {
    server.send(400, F("application/json"), F("{\"error\":\"unknown mood\"}"));
    return;
  }
  eyes::showMood(mood, millis(), MOOD_HOLD_MS);
  sendState();
}

void handleShow() {
  const String name = server.arg("name");
  if (name == "clock") {
    scenes::showClock();
  } else if (name == "weather") {
    scenes::showWeather();
  } else if (name == "christmas") {
    scenes::showChristmas();
  } else {
    server.send(400, F("application/json"), F("{\"error\":\"unknown screen\"}"));
    return;
  }
  server.send(200, F("application/json"), F("{\"ok\":true}"));
}

void handleNotify() {
  const String text = server.arg("text");
  const String kind = server.hasArg("kind") ? server.arg("kind") : String(F("done"));
  if (text.isEmpty() || (kind != "done" && kind != "attention")) {
    server.send(400, F("application/json"),
                F("{\"error\":\"need text, and kind done or attention\"}"));
    return;
  }
  scenes::showNotice(kind == "done" ? info_screen::NoticeKind::Done
                                    : info_screen::NoticeKind::Attention,
                     text);
  server.send(200, F("application/json"), F("{\"ok\":true}"));
}

} // namespace

void begin() {
  server.on("/", HTTP_GET, [] { server.send_P(200, "text/html", PAGE); });
  server.on("/state", HTTP_GET, sendState);
  server.on("/mood", HTTP_POST, handleSetMood);
  server.on("/show", HTTP_POST, handleShow);
  server.on("/notify", HTTP_POST, handleNotify);
  server.onNotFound([] { server.send(404, F("text/plain"), F("Not found")); });
  server.begin();

  if (MDNS.begin(HOSTNAME)) MDNS.addService("http", "tcp", 80);
}

void handle() {
  server.handleClient();
  MDNS.update();
}

} // namespace web_control
