<div align="center">

<img src="docs/banner.svg" alt="Hippy Safari: press a button, hear the documentary" width="100%">

**An unattended festival installation that narrates the crowd like a nature documentary.**<br>
Visitors sit in the observation post, press a button and learn about the species walking past.

[![Tests](https://github.com/equilerex/hippie-safari/actions/workflows/native-tests.yml/badge.svg)](https://github.com/equilerex/hippie-safari/actions/workflows/native-tests.yml)
[![Board: ESP32-A1S Audio Kit](https://img.shields.io/badge/board-ESP32--A1S%20Audio%20Kit-54263a)](docs/hardware.md)
[![Build: PlatformIO](https://img.shields.io/badge/build-PlatformIO-b8473f)](#build-it)
[![Content: SD card, no rebuild](https://img.shields.io/badge/content-SD%20card%2C%20no%20rebuild-c77a1e)](sd-card-sample/README.md)

[What it does](#what-it-does) · [Add content](#add-content) · [Build it](#build-it) · [Dashboard](#dashboard) · [How it works](#how-it-works) · [Docs](#docs)

</div>

> *But who watches the watchers?*

## What it does

- 🔘 **One button, one species.** Each press plays the next clip and cuts off the last one.
- 📁 **The SD card is the whole show.** Add a folder, get a button. Up to 23, no rebuild.
- 🕒 **Clips by time.** Swap in other recordings on Fridays or at night, or put New Year clips in front of the normal ones.
- 🥚 **Thirteen hidden easter eggs.** Hold, sweep, hammer or mash the buttons. One of them wants SOS in Morse code.
- 🎛️ **Volume and speed at the box.** Hold the hidden button for 3 seconds and the first four buttons change them.
- 📊 **Knows what people liked.** Every press is logged and shown on a dashboard the box serves over its own Wi-Fi.
- 🔌 **Built to be left alone.** Retries a lost SD card, and keeps playing when the clock, screen or log fails.

## Add content

Clips are 16-bit mono WAV at 22050 Hz. Folders do the rest:

```text
audio/
├── types/
│   ├── 01_intro/default/*.wav           button 1
│   └── 02_plain-clothes/
│       ├── default/*.wav                button 2
│       └── friday/                      button 2, on Fridays
│           ├── config.json
│           └── *.wav
└── easter-egg/
    └── HAMMER_SINGLE/*.wav              10 quick taps on one button
```

The **[SD card guide](sd-card-sample/README.md)** has the export settings, schedule examples and timing options. Narration is not included in this repo.

## Build it

### Parts

| Part | Role |
|---|---|
| ESP32-A1S Audio Kit V2.2 (ES8388) | Controller, audio codec, SD slot |
| 1 to 3 PCF8574 expanders | Buttons: 7 on the first, 8 on each other |
| Buttons | One per species, plus a hidden one |
| DS3231 RTC | Time for schedules and logs |
| 128x64 OLED (SH1106) | Shows what is playing |
| Speaker, or a Bluetooth transmitter on the 3.5 mm output | Sound |

Wiring and the full pin map: [docs/hardware.md](docs/hardware.md).

### Flash

1. Install [PlatformIO](https://platformio.org/install).
2. Copy the contents of [`sd-card-sample/`](sd-card-sample/) to a FAT32 card and add your clips.
3. Connect the board over USB and run:

   ```powershell
   pio run -e esp32-a1s-audiokit -t upload -t monitor
   ```

4. The serial log lists every button folder it found, then prints `Ready for button input`.

### Test without a board

```powershell
npm test             # button, gesture, playback and logging logic
npm run test:watch   # rerun on every change
```

Tests run on your computer and need `gcc` on the PATH.

## Web version

The same firmware code runs in a browser, behind a photo of the box: <https://safari.jookoi.com>.

**`npm run safari`** walks you through updating, publishing, adding an event and checking it. It explains each step. The same help to read: [docs/web-guide.md](docs/web-guide.md).

The single commands behind it, for scripts. Needs Node 22 or newer, `ffmpeg` on the PATH and `pio pkg install -e native` once.

```powershell
npm run setup:wasm              # once: Emscripten
npm run wasm                    # compile the firmware
npm run web:sync                # every event in web/events.json to small MP3s
npm run web:sync -- "E:\" --event melting-point-2026   # one event, straight from its SD card
npm run web                     # local server, also reachable from a phone on the same network
npm run test:web                # tests against the built wasm
npm run web:notes               # notes written on the Tracks page
npm run web:votes               # likes and dislikes saved by the local server. Those of the site are on its Tracks page
npm run web:publish -- --dry-run  # check the GitHub Pages bundle
npm run web:publish             # push it to the gh-pages branch
```

Keys `1` to `0` are the buttons from left to right, `E` is the secret one and `S` stops the clip or plays it again. Link to an event with `?event=borderland-2026`. Special events, above the little screen, changes the box's time. The time on it is highlighted when that is not the real time. <https://safari.jookoi.com/tracks/> lists every clip with its text and votes. The page is published at `safari.jookoi.com` (GitHub Pages). Code pushed to `main` is published by GitHub itself with the clips already online. New clips need `web:sync` and `web:publish` from the computer that has them. Publishing makes every clip publicly downloadable. Votes and telemetry are saved by a separate server, the repo `jookoi-pages-data`. After a change to [what they send each other](docs/web-api.md), deploy that server and publish the page together. Details: [web/CONTEXT.md](web/CONTEXT.md).

## Dashboard

Join the box's `hippySafari` Wi-Fi network. A welcome page opens with a button to the dashboard. If it does not, open `http://192.168.4.1`. The network has no password, so visitors can open it too. Changing [the files on the card](docs/box-files-api.md) at `/files` needs one: copy `local.ini.example` to `local.ini` and set it before you build. **Settings**, at the bottom, has the volume (15 to 100 %) and the clock of the box. Visitors can change those as well.

<div align="center">
<img src="docs/dashboard.webp" alt="Telemetry dashboard with visits, listening time and easter eggs found" width="80%"><br>
<sub>Generated sample data. No personal data is recorded, only button events.</sub>
</div>

It shows which clips people finish, which they skip and when, what they press next, which eggs were found over time, and when the box was down. Log files from the card can also be opened in it on a computer. The web version has the same dashboard under **Telemetry**.

## How it works

```mermaid
flowchart LR
    buttons["Buttons"] --> edges["Presses and releases"]
    edges --> egg{"Easter egg?"}
    egg -- yes --> secret["Hidden clip"]
    egg -- no --> clip["Next clip for this<br>button and time"]
    secret --> audio["Speaker"]
    clip --> audio
    edges --> log["Log on SD"]
    audio --> log
    log --> dash["Dashboard over Wi-Fi"]
```

The interaction logic never touches hardware directly, so whole visits can be simulated in tests: port bits in, played clips and log lines out. More in [ARCHITECTURE.md](_architecture/ARCHITECTURE.md).

## Docs

| File | Covers |
|---|---|
| [sd-card-sample/README.md](sd-card-sample/README.md) | Preparing audio, schedules, tuning, the folders and hours of the current card |
| [Easter egg guide](sd-card-sample/audio/easter-egg/README.md) | How to trigger each egg. Spoilers |
| [docs/behavior.md](docs/behavior.md) | Exact rules for clicks, clip order, modes and failures |
| [docs/easter-eggs.md](docs/easter-eggs.md) | How gestures are matched |
| [docs/telemetry.md](docs/telemetry.md) | Log format and what the dashboard derives |
| [docs/web-guide.md](docs/web-guide.md) | Updating and publishing the web version |
| [docs/web-api.md](docs/web-api.md) | What the web version needs from its server |
| [docs/box-files-api.md](docs/box-files-api.md) | The files page of the box, flashing and checking it |
| [docs/hardware.md](docs/hardware.md) | Pins, buses, button wiring |
| [docs/installation-notes.md](docs/installation-notes.md) | Physical build and event checklist |
| [_architecture/ARCHITECTURE.md](_architecture/ARCHITECTURE.md) | Modules, data flow, constraints |
| [CHANGELOG.md](CHANGELOG.md) | What changed, by day |
| [AGENTS.md](AGENTS.md) | Rules for coding agents |
