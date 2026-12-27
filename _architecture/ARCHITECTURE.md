# Architecture

ESP32-A1S firmware that turns button presses into WAV playback from an SD card, with hidden gestures, time-based content and raw telemetry.

What the visitor experiences is in [docs/behavior.md](../docs/behavior.md). This file is how the code is arranged and which constraints must hold.

## Flow

```mermaid
flowchart LR
    exp["3x PCF8574<br>shared INT on GPIO19"] -- "ISR sets a flag" --> bm["ButtonManagerImpl<br>I2C port read"]
    bm -- "port bytes" --> ic
    subgraph logic["Host-tested logic"]
        ic["InteractionCoordinator"]
        ic --> ep["ButtonEdgeProcessor<br>debounce, lockout"]
        ic --> egg["EasterEggDetectorImpl<br>gestures"]
        ic --> pc["PlaybackControllerImpl<br>clip choice"]
        pc --> cl["ConfigLoaderImpl<br>active mode"]
        ic --> lg["PlaybackLoggerImpl<br>+ LogFlushPolicy"]
    end
    ic --> ap["AudioPlayerImpl<br>ES8388"]
    ic --> dm["DisplayManagerImpl<br>OLED"]
    pc --> cm["ContentManagerImpl<br>clip list"]
    lg --> sd["SdLogSink<br>/logs"]
    sd --> web["WebServerManagerImpl<br>Wi-Fi AP, dashboard"]
```

1. The PCF8574 interrupt sets a flag. No I2C runs in the ISR.
2. The next `loop()` reads all three chips and passes the port bytes to `InteractionCoordinator::onPorts()`.
3. `ButtonEdgeProcessor` turns them into debounced press and release edges.
4. Each edge goes to the egg detector first. A release that completes no egg and was held 1 s or less is a click.
5. `PlaybackControllerImpl` picks the clip, `AudioPlayerImpl` plays it, and the result is logged.
6. `tick()` runs every loop: feeds audio, settles gestures, retries the SD card, flushes logs.

## Modules

Interfaces are in `include/`, implementations in `src/`.

| Module | Owns |
|---|---|
| `SystemManagerImpl` | Boot order, hardware wiring, the ISR. No interaction logic |
| `InteractionCoordinator` | Everything after boot: edges to clips and eggs, clip end, standby recovery, health |
| `ButtonManagerImpl` | Reading the expander chips |
| `ButtonEdgeProcessor` | Debounce, hold time, egg lockout |
| `EasterEggDetectorImpl` | Matching one gesture to one egg ([details](../docs/easter-eggs.md)) |
| `PlaybackControllerImpl` | Clip index per button and per egg, and why each clip ended |
| `ConfigLoaderImpl` | Which mode is active at a given time |
| `ModeConfigParser` | `config.json` to time windows |
| `ContentManagerImpl` | SD mount, clip list (saved one or a scan), clip paths. `CardScanner` walks the card, `ClipList` turns its lines into buttons and eggs |
| `PlaybackLoggerImpl` | Event queue, JSON lines, daily files, degraded state |
| `SettingsHold` | When holding the secret button opens volume and speed. `InteractionCoordinator` does the steps, through `setSettingsAccess()`, which only the box sets |
| `LogFlushPolicy` | When the queue may be written |
| `SdLogSink` | SD writes for the logger, behind `ILogSink` |
| `RtcManagerImpl` | DS3231 |
| `DisplayManagerImpl` | OLED screens, drawn by a task on core 0 |
| `WebServerManagerImpl` | Wi-Fi access point, welcome page that opens when a phone joins, dashboard files, `/logs/list`, `/clip-list`, `/health`, `/volume`, `/speed`, `/clock` |
| `FileRoutes` | The files page: list, upload, move, trash, restart ([routes](../docs/box-files-api.md)). `CardPath` has the rules for paths |
| `SpeechStretcher` | Faster speech at the same pitch, plain C++ |
| `RuntimeTuning` | Volume, talking speed, gesture and button timings, overridden by `/safari-conf.json`. Volume and speed are written back to it |
| `ButtonPinMap` | Button index to chip and port, shared with the web build |

## Web version

`web/firmware/web_firmware.cpp` compiles the content, config, playback, logger, egg, edge and coordinator modules to WebAssembly and wires them like `SystemManagerImpl` does. It replaces only the hardware: buttons become port bits from the page, the SD card is an in-memory tree from a manifest, and audio, display, clock and log sink have web versions. Details and gotchas: [web/CONTEXT.md](../web/CONTEXT.md).

For firmware changes:

- A new module used after boot must be added to `scripts/web/build-wasm.mjs`, and new SD or Arduino calls to the stand-ins.
- The web build sets `HIPPIE_WEB_BUILD`, whose only effect is that `.mp3` counts as a clip.
- `npm run test:web` and its GitHub Actions job catch a change that breaks the web version.

## Boot order

The order in `SystemManagerImpl::initializeSubsystems()` matters.

1. OLED with a progress bar, so the box does not look dead. Then the external I2C bus.
2. Clip list: `/clip-list.txt` from the card (0.3 s) when its hash fits, else a scan (about 10 s) that writes it. No SD card or no content shows the problem on the OLED and means standby.
3. RTC. A time before the firmware's build time is set to the build time. `RtcManagerImpl` sets the system clock from it, and `now()` reads that running clock. The logger stamps events with `time(nullptr)`, so it must start after this.
4. `safari-conf.json`, then the logger.
5. Audio, OLED pins again, buttons, playback with the positions from flash (`PositionStore`).

> [!WARNING]
> `rtc.begin()` and `audioKit->begin()` reset the external I2C pins. `extI2C.begin(18, 23)` and `delay(50)` must follow both, or the buttons die with error 263. The delay lets the pull-ups raise the lines.

After boot, `checkCardWhenQuiet()` scans the card in small steps while nobody uses the box. When two scans in a row differ from the saved list in the same way, it deletes the list and restarts once. Two, so one bad read never restarts the box.

## Changing the card over Wi-Fi

- Clips and time windows are read at boot only. `FileRoutes` cancels the running card check and deletes `/clip-list.txt` before the first change, so the next start scans the card, also after a power cut. The box restarts when asked, or after 5 minutes without requests and presses.
- While a request has a file open, `InteractionCoordinator::setCardBusy(true)` holds back log writing, the logger's remount and the standby recovery. They would unmount the card under it.
- FatFs has no file locks here. A playing clip is stopped before anything under `/audio` changes.
- FatFs does not notice a folder moved into itself, it would be lost. `CardPath::canMove()` refuses it.
- `WebServer` calls the handler of a raw body before it reads `?arguments`: `server.arg()` is still the previous request then. `/files/piece` uses headers, and checks the login itself.
- Clips may stutter during a transfer, accepted. Files are changed while nobody uses the box.

## Clip choice

On each click `PlaybackControllerImpl` asks `ConfigLoaderImpl` for the button's mode and filters the clip list by mode folder.

- `ModeSelectionResult` holds the list: `before`, then `baseMode`, then `after`.
- `baseMode` is the open replacing mode with the highest priority, else `default`.
- Every open adding mode (`prepend`, `append`) is in `before` or `after`. Both stay empty while a replacing mode is open.
- Easter eggs use the same code: an egg folder is a `TypeContent` whose normal clips have no folder. `openModes` tells when its list changed.
- When `openModes` of a button changes, its index goes to 0 and `defaultStart` takes over `nextDefault`: the `default/` clips are rotated so they go on where they were left. Other buttons are not touched.
- `RtcManager::now()` returns 0 without a working RTC, and no window opens at 0. The system clock may still hold the build time then, so never use it to choose a mode.
- Positions are saved by clip name, not number, so they survive a changed card. The browser build keeps them in localStorage.

## Constraints

- **One thread, and one for the OLED.** Everything else runs in `loop()` on core 1. Core 0 has Wi-Fi and the OLED task. Anything that blocks delays audio. Files are sent 1 KB at a time with `serveVisitors()` in between, also while a slow phone takes nothing (`sendToPhone()`). A loop frozen for 60 s restarts the box (`main.cpp`), the log then says `BOOT` with `wdt`.
- **Talking speed ends at 2x.** The card gives 116 KB/s at 1 MHz. 2x needs 88, 2.5x would need 110. A clip at 1x plays through the library decoder, a faster one through `processFast()`. While a dashboard file loads, a fast clip goes first (`needsTime()`).
- **Only the OLED task draws.** Its bus is bit-banged and blocks a CPU for 17 to 50 ms a frame, so it runs on core 0. The `show` functions of `DisplayManagerImpl` leave a note and return at once. A screen is up to two lines, and a line that is too long scrolls by itself (`Marquee.h`). `StandbyShow` draws the waiting screen (its lines: `SplashList`, read from `/splashes.txt` into memory at start and after a change, only while nothing plays, so the task never touches the card). Its animals come from `Menagerie.h`, which `scripts/draw-menagerie.py` writes, and from a U8g2 font. `ScreenPainter` holds every screen and draws it for the box and the web version. `MaintenanceShow` takes its place while files are copied (`Maintenance`, from the time of the last piece, so nothing has to end it). Both know no hardware, so their pictures can be drawn on a computer with the U8g2 C sources. The audio driver takes the OLED pins when it starts, so `releasePins()` and `restorePins()` go around it.
- **Sound, card and buttons stay on one core.** They share the card, the clip state and the external I2C bus. `audioGapMs` in `/health` is the longest time the last clip was not fed. Move the sound to its own task only when that shows a need.
- **The card scan reads names only.** `openNextFile()` opens each file and took 71 s for 615 clips. Use `getNextFileName()`.
- **SD writes wait for quiet.** `LogFlushPolicy` flushes 5 s after audio and input stop, or every 20 s while silent. At 80 of 100 queued events it writes even during playback.
- **Firmware logs raw facts.** Sessions and every other interpretation belong to the dashboard. Event ids are never renumbered or reused ([event list](../docs/telemetry.md)).
- **Interaction code talks to interfaces only.** That is what lets the host tests run it.
- **Clip indices are `uint8_t`.** Keep one button under 256 clips across all its mode folders.

## Health

The logger is `degraded` after a failed write, a failed boot self-test, or events waiting 10 minutes. After 5 failures it stops writing, keeps the queue and retries every 60 s with an SD remount.

| Where | Signal |
|---|---|
| OLED | "Telemetry disabled" for 4 s after a clip or when the dashboard opens |
| `GET /health` | `logger`, `queue`, `fails`, `lastFlushAgoS`, `uptimeS` |
| Log | Hourly `HEARTBEAT`. A gap means the box or its logging was down |

## Tests

`npm test` runs the logic on the host with a simulated clock ([test/README](../test/README)). Scenarios go from port bits to what plays and what is logged. GPIO, I2C, SD, audio and the OLED are not mocked. They are checked on the board.

GitHub Actions runs the native and the web tests after each push. A push to `main` that passes the web tests also publishes the site.
