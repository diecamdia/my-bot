# Desk bot

A small desk pet for the ESP8266: two animated eyes on an OLED screen that
blink, look around and change mood on their own. You can also pick its mood
from your phone, and at night it gets sleepy.

Inspired by [Nico-DeskBuddy](https://github.com/gokulraj381/Nico-DeskBuddy),
rebuilt for the ESP8266 boards I already had.

## Quick path

1. Wire the screen to the board (4 wires, see [Wiring](#wiring)).
2. Install [PlatformIO Core](https://docs.platformio.org/en/latest/core/installation/index.html)
   and flash:

   ```bash
   pio run -t upload
   ```

3. On your phone, join the WiFi network `DeskBot-Setup` and enter your home
   WiFi details on the page that opens (or go to `192.168.4.1`).
4. The screen shows the bot's address for a few seconds. Open it in a browser
   and tap a mood.

No WiFi? After 3 minutes the bot gives up waiting and runs the eyes offline.

## Hardware

| Part | Notes |
|------|-------|
| ESP8266 board | NodeMCU v2 (ESP-12F) or Wemos D1 mini |
| OLED screen | 0.96" SSD1306 or SSD1315, 128x64, I2C. On the yellow and blue kind the eyes stay in the blue part |
| 4 jumper wires | Female to female |
| Micro-USB cable | Must carry data, not only power |

## Wiring

The pin labels are the same on both boards.

| OLED pin | Board pin | Purpose |
|----------|-----------|---------|
| GND | GND | Ground |
| VCC | 3V3 | Power. Use 3V3, not 5V/VIN |
| SCL | D1 (GPIO5) | I2C clock |
| SDA | D2 (GPIO4) | I2C data |

## What it does

| Behaviour | Detail |
|-----------|--------|
| Moods | Neutral, happy, angry, sleepy, surprised, love |
| Idle life | Blinks, double blinks, winks and glances around at random |
| Phone control | Pick a mood (held for 20 seconds) or show the time, the weather or the Christmas tree right away |
| Day and night | From 23:00 to 07:00 it rests with sleepy eyes |
| Time and weather | The time and a small drawing of the sky sit above the eyes. Every minute or so it closes its eyes and shows the clock, then a drawing of the sky with the temperature |
| Christmas | From 8 December to 6 January a tree with twinkling baubles, a star and falling snow follows the clock and the weather |

The weather drawing follows the sky: sun or moon, clouds, fog, rain, snow or
storm. Its description is in Spanish; the texts are in
[`src/weather.cpp`](src/weather.cpp).

The time comes from the internet (NTP). The timezone and the night hours are
constants in [`src/day_clock.h`](src/day_clock.h); the default is mainland
Spain.

The weather comes from [Open-Meteo](https://open-meteo.com), which needs no
account. To set your location, copy `include/local_config.example.h` to
`include/local_config.h` and edit the coordinates. That file is ignored by
git; without it the bot shows the weather in Madrid.

## Flashing

| Board | Command |
|-------|---------|
| NodeMCU v2 (default) | `pio run -t upload` |
| Wemos D1 mini | `pio run -e d1_mini -t upload` |

Read the serial log with `pio device monitor`. On boot it prints whether the
screen was found, which is the first thing to check if the screen stays black.

<details>
<summary>Flashing from WSL2</summary>

WSL2 does not see USB devices by default. With
[usbipd-win](https://github.com/dorssel/usbipd-win) installed on Windows:

```powershell
usbipd list                    # find the board's BUSID (CP2102 or CH340)
usbipd bind --busid <BUSID>    # once, in an administrator PowerShell
usbipd attach --wsl --busid <BUSID>
```

The board then shows up in WSL as `/dev/ttyUSB0`. Run the `attach` line again
every time you replug it.

</details>

## Web API

The control page uses these endpoints, served on port 80. There is no
authentication: anyone on the same WiFi network can change the mood.

| Request | Result |
|---------|--------|
| `GET /` | Control page |
| `GET /state` | `{"mood":"happy"}` |
| `POST /mood` with form field `name` | Sets the mood; `400` if the name is unknown |
| `POST /show` with form field `name` | Shows `clock`, `weather` or `christmas`; `400` for anything else |
| `POST /notify` with form fields `text` and optional `kind` | Shows a notice for 6 seconds. `kind` is `done` (default, check mark, then happy eyes) or `attention` (exclamation mark, then surprised eyes) |

Notices show up to 42 characters on two lines. The screen font is ASCII
only, so accented letters are dropped.

```bash
curl -X POST -d "name=love" http://deskbot.local/mood
```

## Notifications from your computer

[`scripts/notify-bot.sh`](scripts/notify-bot.sh) sends a notice to the bot:

```bash
scripts/notify-bot.sh done "Build finished"
```

It looks for the bot at `$DESKBOT_HOST`, then at the address in
`~/.config/deskbot/host`, then at `deskbot.local`. It never fails and gives up
after two seconds, so a bot that is switched off does not slow anything down.

### Claude Code

To have the bot tell you when [Claude Code](https://claude.com/claude-code)
finishes a turn or needs you, add these hooks to `~/.claude/settings.json`,
with the path to your copy of the script:

```json
{
  "hooks": {
    "Stop": [
      { "matcher": "", "hooks": [
        { "type": "command", "async": true, "timeout": 5,
          "command": "/path/to/scripts/notify-bot.sh done \"Tarea terminada\"" }
      ] }
    ],
    "Notification": [
      { "matcher": "", "hooks": [
        { "type": "command", "async": true, "timeout": 5,
          "command": "/path/to/scripts/notify-bot.sh attention \"Claude te necesita\"" }
      ] }
    ]
  }
}
```

## Project layout

| File | Role |
|------|------|
| `src/main.cpp` | Screen and WiFi start-up, frame loop |
| `src/scenes.*` | Chooses what is on screen: eyes, clock, weather or the Christmas tree. `scenes::showClock()`, `scenes::showWeather()` and `scenes::showChristmas()` show one on request |
| `src/eyes.*` | Eye animation. `eyes::showMood()` is the entry point for anything that wants to trigger a mood |
| `src/web_control.*` | HTTP server and control page |
| `src/day_clock.*` | Internet time, day or night |
| `src/weather.*` | Current weather download |
| `src/info_screen.*` | Clock and weather screens, weather drawings, the header above the eyes |
| `src/christmas.*` | Christmas tree animation and the dates it shows on |
| `include/local_config.example.h` | Template for your own location |

WiFi credentials are never in the code. They are typed on the setup page and
stored on the chip.

## Printed parts

The body is modelled with [Blender](https://www.blender.org) Python scripts,
so every dimension is a named number at the top of a file.

| Part | Script | Status |
|------|--------|--------|
| Screen carrier | [`enclosure/screen_frame_test.py`](enclosure/screen_frame_test.py) | Printed, the screen fits. Leaves room for the flex cable: squeezing it breaks the screen |

| Head, body and base | [`enclosure/jawa_body.py`](enclosure/jawa_body.py) | Not printed yet. A fit test of the pocket in the head is printed: the carrier presses in |

```bash
blender --background --factory-startup --python enclosure/screen_frame_test.py
blender --background --factory-startup --python enclosure/jawa_body.py
```

Each script writes its STL and `.blend` files into `enclosure/out/`. Print the
carrier with its front face on the bed; it needs no supports.

The body starts from a solid figurine, `enclosure/reference/jawa.stl`, made
with an AI modelling tool. It and the pieces built from it are not in this
repository for now. The script hollows it, opens a window for the screen in the face, splits it
into a head and a body and adds a round base for the battery, the charger and
the switch. The sizes of those three parts are typical values, not measured
yet.

## Roadmap

- [ ] Touch sensor (TTP223) so it reacts to being petted
- [ ] Battery power from an 18650 cell with a charging module
- [ ] 3D printed body
