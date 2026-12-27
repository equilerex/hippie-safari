# web/

updated: 27-12-2026 16:50

The box in a browser. The firmware's own C++ runs as WebAssembly behind a photo. No button, egg, clip or time rule is written in JavaScript: change the firmware and run `npm run wasm`.

## Parts

| Path | What |
|---|---|
| `firmware/` | Entry point and stand-ins for `Arduino.h`, `Wire.h`, `SPI.h`, `SD.h` |
| `js/` | Page. `app.js` only connects the parts: `board.js` (photo, papers), `controls.js` (fingers, keys), `playback.js` (what sounds, play again), `votes.js`, `time-panel.js`. `firmware.js` is the only bridge to wasm, and the tests use it too. Everything kept in the browser goes through `storage.js`. A new file is published by itself |
| `hotspots.json` | Button positions in percent, left to right = firmware type 0, 1, 2 ... `?edit=1` moves them |
| `events.json` | Events and the SD folder each one mirrors. The last one is the default |
| `tracks/` | Page that lists every clip with its text and votes. **Built** by `npm run listen` in `jookoi-text-to-voice`, change it there. Reads `events.json`, `generated/` and `config.js` of this site |
| `about.html` | Project page and gallery. A new photo also goes in the list in `scripts/web/publish.mjs` |
| `config.js` | Address of the server for votes and telemetry. Empty hides both. The published site uses `config.public.js` |
| `build/`, `generated/` | Compiled wasm, and clips plus one `<event>.json` manifest per event from `web:sync`. Gitignored |

Build, sync, serve, test and publish scripts are in `scripts/web/`.

## Gotchas

- **Screen.** `fw_screen()` hands out the picture that `ScreenPainter` draws on the box too, `js/screen.js` paints it. A new screen or animation needs nothing here, a new source file goes in `build-wasm.mjs`. U8g2 is compiled once into `.tools/`. The waiting texts come from the sample card, at build time.
- **Time.** The board reads config times ending in `Z` as local wall time. The page passes wall time as a UTC epoch, and `web_firmware.cpp` overrides `localtime()` with `gmtime()` so the browser timezone does not shift day windows.
- **Two clocks.** `millis()` comes from `performance.now()` and never jumps. Only the RTC value does.
- **MP3.** `isClipFileName()` accepts it only under `HIPPIE_WEB_BUILD`. The board cannot decode it.
- **Clip paths.** The firmware sees the SD file names (`.wav`). The manifest `url` points at the MP3.
- **Sound.** One audio element, unlocked by the first gesture, because eggs start from a timer. A touch `pointerdown` does not count as a gesture, so an egg from a first ever long hold can be blocked once.
- **Touch.** Some phones stop at 5 touches, so the 10 button eggs need a keyboard or tablet. Footer heights are fixed so the photo never moves under a finger.
- **Pages.** The site lives under `/hippie-safari/` and is case sensitive: keep every URL relative.
- **Firmware telemetry** goes to the page through the web log sink, which always reports success. A failing sink would show "Telemetry disabled".

## Sync

`npm run web:sync` mirrors the folder of every event and only reads it. `-- "E:\" --event <id>` reads one event from a card instead. Mono MP3 at 32 kbps, 22050 Hz, no metadata, no filters or loudness change. The bitrate (16, 24, 32, 48) is remembered in `generated/<event>.json`. It refuses when `audio/types` is missing or more than half of the clips would go (`--force`).

`npm run safari` (`scripts/web/guide.mjs`) wraps all of it with questions and explanations. Its help is `docs/web-guide.md`: a section there is a menu entry.

## Events

- One SD folder per event, exactly what was on its card. A new event is a folder plus a line in `events.json`. No tags to keep in step.
- MP3s are named by a hash of the source and shared, so a clip used at several events is stored and published once.
- `?event=<id>` picks the event, then the last choice (localStorage), then the default. Changing it reloads the page, like swapping the card.
- Where each button is in its clips is kept per event in the browser (`js/positions.js`). The firmware makes the values, the page only stores them.
- Clip names under "Most skipped clips" on the published dashboard open `tracks/?clip=<path>`. The box has no internet, so there they are plain text.
- Talking speed (`js/speed.js`, 1x to 2.5x) is `playbackRate` of the browser. The firmware only logs it. The Tracks page shares the saved value.
- Votes are shared: a clip at the same path has one tally across events.

## Stop, play again, telemetry

- The box has no stop button. `fw_stop()` logs the clip as cut off by a press, not as heard.
- Play again is done by the page alone (`playback.js`). The firmware stays idle, so clip order and telemetry do not change.
- Telemetry is the firmware's own log lines, handed out by the log sink and sent by `telemetry.js`. The dashboard is `sd-card-sample/logs/index.html`, the same page the box serves, opened with `?event=`.
- Page views go to Plausible (`js/analytics.js`), from the published address only. Separate from telemetry.
- Saved locally in `web-votes/`. What a public server must offer: [docs/web-api.md](../docs/web-api.md).

## Special events

One entry per moment the box changes. Windows that start together are one entry, named after the mode most buttons switch to. Later moments that put the whole box in the same state (every Friday) are the same entry and lead to the next one. The panel does not say what changes, on purpose. `buildShortcuts()` in `time-panel.js`.

## Paper titles

When a mode fully replaces a button's clips, a new paper covers its title in the photo. The text is `"title"` from that mode's `config.json`, else the folder name. The firmware ignores `title`. Prepend modes keep the old title. Paper positions are `title` in `hotspots.json`.

## Votes

The published page saves them at `data.jookoi.com` (`config.public.js`), `npm run web` in the files below.

- The page shows each clip's rating as `people · taps`. People: one per browser, its latest choice. Taps: every press, so hammering dislike shows.
- "One browser" is a random id in localStorage. A private window or another device counts as another person.
- Stored in `web-votes/votes.jsonl` in the repo root: gitignored, append only, one line per press. No script rewrites or clears it. Back it up if the votes matter.
- A clip is its SD path without extension. Each line also holds the hash of the source file.
- Healing happens on read (page and `npm run web:votes [-- --csv]`):

| Change on the card | Result |
|---|---|
| New clip | Votable at once |
| Removed | Listed as missing, counts again if it returns |
| Moved or renamed, one clip with the same hash | Votes follow |
| Same, several clips with that hash | Missing, no guess |
| New recording under the same name | Old presses are counted apart as "earlier recording" |
