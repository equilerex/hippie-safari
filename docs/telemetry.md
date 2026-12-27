# Telemetry and analytics

## What is built

Firmware logs raw facts only, one JSON object per line in `/logs/YYYY-MM-DD.json`. The dashboard (`sd-card-sample/logs/index.html`) derives everything else.

Every line has `ts` (epoch s), `up` (ms since boot), `evt`. Lines written while the clock is unset go to `/logs/unsynced.json`.

The dashboard counts one period, chosen at the top. The events are in `EVENTS` in the page, newest first. The box opens with the first one. A picked file opens with the event it has lines of, or whole. Web visits open whole, or with the `period`, `from` and `to` in the address. Lines without a clock are in every period, so a failed clock chip does not hide real presses.

| `evt` | Event | Fields |
|---|---|---|
| 2 | `PLAYBACK_STARTED` | `btn`, `type`, `var`, `mode`, `len` (at the speed it started with), `speed` in percent, only when it is not 100 |
| 3 | `PLAYBACK_ENDED` | `played`, `end` (`done`, `click`, `egg`, `error`). Ends the last started clip. Only a clip that could not start has its own `btn` and `var` |
| 4 | `MODE_CHANGED` | `type`, `mode` |
| 5, 6 | `SD_ERROR`, `SD_RECOVERED` | `msg` on the error |
| 7 | `CONFIG_ERROR` | `type`, `msg` |
| 8, 9 | `STANDBY_ENTERED`, `STANDBY_EXITED` | |
| 11 | `EASTER_EGG_TRIGGERED` | `egg`, `var`, `at` (`press`, `release`, `settle`, `hold`), `shrug` when it was the first and the last button together. Egg 13, or egg 6 in older logs and on a card without `SHRUG` clips |
| 12 | `EASTER_EGG_ENDED` | `egg`, `played`, `end` |
| 13 | `BUTTON_RELEASED` | `btn` (255 = secret button), `hold`, `lock` when pressed during an egg lockout, `set` when this hold of the secret button opened volume and speed. Presses made while they are open get no line |
| 14 | `FALLBACK_USED` | `type`, `mode` |
| 15 | `BOOT` | `reason`, `volume` and `speed` it starts with, in percent |
| 16 | `HEARTBEAT` | hourly: `uptime`, `q`, `fails`, `dropped` (queue full), `presses`. From the box also `heap` (free memory), `block` (largest free piece), `gap` (longest ms a clip was not fed in that hour) and `drift` (seconds the running clock was ahead of the clock chip, set right then) |
| 19, 20 | `SPEED_CHANGED`, `VOLUME_CHANGED` | `speed` or `volume` in percent, `from`, `steps` (presses that changed it), `by` (`button`, `page`). Once per move of a slider, or once per hold of the secret button, when it ends. Older logs have only `speed` |

For button clips `var` includes the folder, such as `default/01.wav`, and `mode` is the active mode. With an adding mode the two can differ. For eggs `var` is the file name, with its folder only for a timed clip, such as `new-year/01.wav`. Older logs have no folder in `var`.

To try the dashboard without a box, open `sd-card-sample/logs/index.html` and select [samples/2026-07-05.json](samples/2026-07-05.json). `node scripts/generate-sample-log.js` writes one in the current format. Keep sample logs off the card: the dashboard loads every log it finds there.

Ids 0, 1 and 10 are retired and never reused. 17 and 18 are reserved for a presence sensor.

## Derived definitions

| Term | Meaning |
|---|---|
| press | `BUTTON_RELEASED` without `lock`, secret button excluded |
| completed | `PLAYBACK_ENDED end=done` |
| skip | `end=click` or `end=egg` with `played >= minListenMs` (2000) |
| session | new one after `sessionGapSec` (90) without a press. Cut only in `buildSessions` |

A session is a time window, not a person.

| Egg level | Eggs |
|---|---|
| Easy | `SECRET_BUTTON`, `FAST_CLICK_PAIR`, `SHRUG`, `CHAOS_BURST`, `MULTI_CLICK` |
| Medium | `HAMMER_SINGLE`, `LONG_HOLD_SUSTAINED`, `MULTI_HOLD` |
| Hard | `ASCENDING_SWEEP`, `DESCENDING_SWEEP`, `TEAM_EFFORT`, `ALL_BUTTONS_HELD` |
| Very hard | `SOS_MORSE` |

Levels are judged from the gesture, not measured. They live in `EGG_LEVEL` in the dashboard. "Hard eggs found" counts the last two levels.

## Look at box telemetry elsewhere

**Save telemetry file**, at the bottom of the page on the box, writes every loaded event as one JSON line each, the format of the logs. Open that file at <https://safari.jookoi.com/telemetry/>, or in `logs/index.html` on a computer. It is read in the browser and never uploaded. The sessions CSV is a summary for spreadsheets and cannot be opened again.

<https://safari.jookoi.com/telemetry/> without `?event=` shows the web visits of the last event in `web/events.json`.

## Page weight

The box streams the dashboard from its SD card in small pieces between playing sound and reading buttons, so keep it small: no large images, no extra libraries. Now: `index.html` with its two fonts inside about 120 KB, `camp.webp` 77 KB, Highcharts 300 KB. `camp.webp` is the only photo, section headings show crops of it. A new file also goes in the list in `scripts/web/publish.mjs`.

The box sends `index.html.gz` in place of `index.html` when it is there and was made from a file of that size, the same for `.js`. The files page of the box makes these copies when a file is uploaded to `/logs`. A card without them works, the page only loads slower.

Phones keep files that `index.html` asks for with `?v=`, the first 8 characters of the file's SHA-256. Changed a file: change its `?v=` too, `npm run test:web` checks it. The page and the logs are never kept.

## Session tags

Fun facts, not a classifier. A session can have none or several.

| Tag | Rule |
|---|---|
| Systematic explorer | 6+ distinct clips, sequence score >= 0.7 |
| Shuffle explorer | 6+ distinct clips, lower score |
| Listener | 2+ completed listens, 5 presses or fewer |

Sequence score: share of clip changes that stay on a button, or go to the next button after all its clips were heard.

## Ideas, not built

| Idea | What it would show | Needs |
|---|---|---|
| Settle-in latency | Time to the first long listen in a session | Dashboard only |
| Behaviour by mode | Whether listening changes with night or event clips | Dashboard only |
| Day-over-day curve | Whether interest drops during a week | Dashboard only |
| After an egg | Whether finding one makes people try more gestures | Dashboard only |
| Presence sensor | People who stood there without pressing. Ids 17 and 18 are reserved | Sensor and firmware |
