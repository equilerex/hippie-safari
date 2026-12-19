# Telemetry and analytics

The first three sections describe what is built. The rest are unbuilt ideas.

## What is built

Firmware logs raw facts only, one JSON object per line in `/logs/YYYY-MM-DD.json`. The dashboard (`sd-card-sample/logs/index.html`) derives everything else.

Every line has `ts` (epoch s), `up` (ms since boot), `evt`. Lines written while the clock is unset go to `/logs/unsynced.json`.

| `evt` | Event | Fields |
|---|---|---|
| 2 | `PLAYBACK_STARTED` | `btn`, `type`, `clip`, `var`, `mode`, `len` |
| 3 | `PLAYBACK_ENDED` | `btn`, `clip`, `var`, `played`, `len`, `end` (`done`, `click`, `egg`, `error`) |
| 4 | `MODE_CHANGED` | `type`, `mode` |
| 5, 6 | `SD_ERROR`, `SD_RECOVERED` | `msg` on the error |
| 7 | `CONFIG_ERROR` | `type`, `msg` |
| 8, 9 | `STANDBY_ENTERED`, `STANDBY_EXITED` | |
| 11 | `EASTER_EGG_TRIGGERED` | `egg`, `clip`, `var`, `at` (`press`, `release`, `settle`, `hold`) |
| 12 | `EASTER_EGG_ENDED` | `egg`, `played`, `end` |
| 13 | `BUTTON_RELEASED` | `btn` (255 = secret button), `hold`, `lock` when pressed during an egg lockout |
| 14 | `FALLBACK_USED` | `type`, `mode` |
| 15 | `BOOT` | `reason` |
| 16 | `HEARTBEAT` | hourly: `uptime`, `q`, `fails`, `dropped` (queue full), `presses` |

Ids 0, 1 and 10 are retired and never reused. 17 and 18 are reserved for a presence sensor.

## Derived definitions

| Term | Meaning |
|---|---|
| press | `BUTTON_RELEASED` without `lock`, secret button excluded |
| completed | `PLAYBACK_ENDED end=done` |
| skip | `end=click` or `end=egg` with `played >= minListenMs` (2000) |
| session | new one after `sessionGapSec` (90) without a press. Cut only in `buildSessions` |

A session is a time window, not a person.

## Session tags

Fun facts, not a classifier. A session can have none or several.

| Tag | Rule |
|---|---|
| Systematic explorer | 6+ distinct clips, sequence score >= 0.7 |
| Shuffle explorer | 6+ distinct clips, lower score |
| Listener | 2+ completed listens, 5 presses or fewer |

Sequence score: share of clip changes that stay on a button, or go to the next button after all its clips were heard.

## Novel metric ideas

- **Second chance rate**: revisiting previously sampled content.
- **Settle-in latency**: time to first long uninterrupted listen.
- **Egg-adjacent curiosity spikes**: novel button combos tried after an easter egg fires, regardless of success.
- **Discovery-mechanism split**: dedicated single-GPIO egg buttons (planned) are a direct, unambiguous discovery signal (button pressed = found), separate from pattern-mashing-detected eggs which are inherently probabilistic/fuzzy. Worth tracking discovery funnels separately per mechanism type.
- **Organic user-invented rhythm/pattern detection**: crowd inventing patterns that could seed future easter eggs.
- **Week-long novelty/fatigue curve**: day-1 vs day-3+ behavior comparison.
- **Attention drop-off histogram**: 2-second bucket distribution of interrupt time across `PLAYBACK_ENDED` events — reveals editorial dead zones in scripts.
- **Interaction tempo distribution** (renamed from "frustration index" — high tempo isn't necessarily aggression; kept as a neutral distribution, not a verdict).

## Special-modes context

- **Mode-behavior correlation**: does tempo or listening shift by mode (night vs daytime)? Turns mode-usage % into a behavioral lens instead of trivia.
- **Content-mode fit**: cross-reference content-type completion/settle-rate by active mode, to check whether content written for one mode (e.g. "night") actually resonates in its intended time slot vs elsewhere — signal for rebalancing the schedule.

## System integrity concepts (firmware-gated)

- GPIO stress profiling, reboot/heap telemetry.
- **Fallback cascade audit**: dedicated event distinguishing "used fallback variant" from generic error, plus a content-reliability ratio (fallback occurrences vs perfect hits).
- **SD bus saturation report**: time delta between `SD_ERROR` and `SD_RECOVERED`, correlated against interaction-velocity windows to separate hardware SPI contention from unrelated instability.
- **Volume-adjustment telemetry**: confirmed real future feature (potentiometer). Track adjustment events, correlate against time-of-day/mode (e.g. volume spikes during night/party windows).
- **Button hold/release granularity**: raw per-press hold-duration event. This is the highest-leverage new raw data point — rhythm fingerprinting and GPIO stress depend on it.
