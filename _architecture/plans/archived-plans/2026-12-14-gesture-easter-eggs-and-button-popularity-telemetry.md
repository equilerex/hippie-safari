# Gesture easter eggs and button popularity telemetry

Session: 14-12-2026 19:42. Status: done.

## Handoff (read first)

For a fresh session (Sonnet) implementing this plan. Nothing here is built yet.

1. Load the `jookoi-paper-trail` skill. Run `list`. The item for this plan names this file.
2. Read in order: this plan, then `_architecture/plans/2026-12-12-unit-tests-and-runtime-health-checks.md` (the test plan, "nz63"). This plan builds on its extractions and replaces its "Egg pattern conflicts" section.
3. Read `CLAUDE.md` (repo root). Hard rules:
   - Never `git commit` or `git push`. The user commits.
   - No unit mocks for GPIO/I2C. Fakes only for the project's own interfaces.
   - Docs and comments: terse, no em dashes, no semicolons in prose.
4. Test loop: run `npm run test:watch` in the background while changing logic (`pio test -e native` underneath). After each extraction or firmware change, run `pio run -e esp32-a1s-audiokit` and confirm SUCCESS.
5. Current state of the code (2026-12-14):
   - Every button and every egg plays its stored clip index, then advances it. Nothing resets it except a mode switch (buttons) or power loss. Done, item `wh92`, waiting for a hardware check.
   - `LogFlushPolicy` is extracted and tested. `EasterEggDetectorImpl` has 26 tests in `test/test_easter_egg_detector/`. 4 of them are ignored with `DESIGN CONFLICT`. This plan resolves those.
   - There is **no delay between a click and its clip**. A release goes `ButtonManagerImpl::onPCF8574Interrupt()` -> click queue -> `SystemManagerImpl::update()` -> `playFile()` in the same loop pass. The ~100 ms the user feels is SD open and WAV start. Eggs work today only because the detector scans a 3 s history and cuts in afterwards.
6. Work through the Deliverables in order. Tick them in this file as they land. Unplanned calls go under "Implementation deviations" with a one-line reason.
7. Ask the user only when a rule here contradicts what you see in the code, or before changing a behaviour not described here.

## Context

Two user directions (2026-12-14):

1. **Eggs.** Today each egg has its own time window over a 3 s history. The patterns compete, so 4 eggs can't be reached (nz63 plan, "Egg pattern conflicts"). The user's model: a run of quick presses is one attempt. While the attempt goes on, a pattern that the input breaks drops out. When the attempt is complete, the pattern that still fits wins.
2. **Telemetry.** Visitors never picked a persona. Drop the intent logic (`ENGAGED`/`EXPLORING`/`REJECTED`, `PLAYBACK_SESSION`, session ids in firmware). Firmware logs raw facts only. The dashboard derives everything else. Questions the dashboard must answer: which buttons are popular, which clips get listened to the end, which clips get skipped and after how long, which button people press next, and per session whether someone explored the clips one by one or at random.

## Design: gestures

### Gesture

A gesture is the current run of presses (the "attempt").

- It starts at the first press after quiet.
- It ends ("settles") when no button is held and `gestureGapMs` has passed since the last release. Default 300 ms (user: "two or three hundred milliseconds"), tunable in `safari-conf.json`.
- It is cleared when an egg fires. Presses during the egg lockout never join a gesture.
- Clicks keep playing their clip at once, as today. Every press is still logged. The gesture runs alongside playback and does not delay it.

Each press records: button, press time, release time, hold ms, and whether another button was held at press time (overlap).

Press classes, from hold time:
- **dot**: hold <= `sosDotMaxMs` (250)
- **dash**: `sosDashMinMs` (350) <= hold <= `sosDashMaxMs` (1500)
- **click**: hold <= `buttonClickMaxHoldMs` (1000). Only clicks queue normal playback (unchanged).
- **long click**: hold > `multiClickMaxHoldMs` (400). It breaks `MULTI_CLICK`.

### When each egg fires

Three moments. Each egg uses exactly one.

| Moment | Eggs | Effect on normal playback |
|---|---|---|
| **Live**, while held, at the threshold | `LONG_HOLD_SUSTAINED`, `MULTI_HOLD`, `ALL_BUTTONS_HELD` | holds over 1 s never queue a click, nothing to cancel |
| **On the completing press/release** | `SECRET_BUTTON` (press), `ASCENDING_SWEEP`, `DESCENDING_SWEEP`, `SOS_MORSE`, `TEAM_EFFORT`, `HAMMER_SINGLE` (10th tap), `CHAOS_BURST` (12th press) | the click from that release is dropped, the egg plays instead (nz63 decision 2) |
| **On settle** | `MULTI_CLICK`, `FAST_CLICK_PAIR` | the last click's clip has played for `gestureGapMs`. The egg interrupts it. Logged as `PLAYBACK_ENDED end=egg` |

Settle-time eggs exist because their outcome depends on what comes next. 4 presses could still become 12 (`CHAOS_BURST`), and a fast pair could be the start of a mash. `HAMMER_SINGLE` and `CHAOS_BURST` are end points (nothing outranks them), so they fire the moment the count is reached. Rapid tappers rarely notice the clip start and keep going, which is what the lockout absorbs.

### Egg rules

`N` = number of buttons with content (`contentAvailable`). Matching uses the **whole gesture**: anything extra before or inside it breaks the match (drift).

| Egg | Whole gesture must be |
|---|---|
| `SECRET_BUTTON` | secret button pressed. Fires on press, clears the gesture |
| `ASCENDING_SWEEP` | exactly N clicks on buttons 0,1,..,N-1 in that order. Each press >= `sweepMinStepGapMs` (30) after the previous one, so a chord doesn't count. No total time limit. Gaps are bounded by `gestureGapMs` |
| `DESCENDING_SWEEP` (new) | same, order N-1..0. New enum value 12, `EASTER_EGG_PATTERN_COUNT` 13, folder `audio/easter-egg/DESCENDING_SWEEP/` |
| `SOS_MORSE` | exactly 9 presses on one button: dot dot dot, dash dash dash, dot dot dot. Fires on the 9th release. The first press that doesn't fit the next symbol drops SOS for this gesture. A gesture with any dash can never be `HAMMER_SINGLE` |
| `TEAM_EFFORT` | each of the N buttons pressed once, all presses within `teamEffortWindowMs` (150), all clicks. Fires when the last one is released |
| `HAMMER_SINGLE` | `hammerTapThreshold` (10, was 7) presses on one button, every one a dot (quick tap, hold <= `sosDotMaxMs`). Fires on the 10th release. Any dash or another button drops it |
| `FAST_CLICK_PAIR` | exactly 2 presses on 2 different buttons within `fastClickPairWindowMs` (150) |
| `MULTI_CLICK` | 4 to 11 presses (`multiClickThreshold`..`chaosBurstThreshold`-1), on >= 2 different buttons, no long click, not a sweep/team/pair |
| `CHAOS_BURST` | `chaosBurstThreshold` (12) presses on >= 2 different buttons. Long clicks allowed. Fires on the 12th release. Never fires while the gesture is still a valid sweep in progress (presses so far are exactly 0,1,..,k or N-1,..,N-1-k, as clicks), so a sweep on a box with 12+ buttons is safe. If that sweep then drifts, the count already includes its presses, so chaos fires on the drifting press when the total is >= 12 |
| `LONG_HOLD_SUSTAINED` | one button held alone for >= `longHoldMs` (3000). Any other press drops it |
| `MULTI_HOLD` | 2 to N-1 buttons held together, joined within `multiHoldJoinWindowMs` (1000), for >= `multiHoldMs` (3000), none released. If all N become held it drops and `ALL_BUTTONS_HELD` takes over |
| `ALL_BUTTONS_HELD` | all N held, joined within `allButtonsJoinWindowMs` (1000), for >= `allButtonsHeldMs` (5000) |

No gesture match means no egg. The normal clips just played.

How the 4 old conflicts resolve:
1. Grabbing buttons ~100 ms apart and holding: those are holds, not clicks, so no sweep. `ALL_BUTTONS_HELD` fires at 5 s.
2. SOS: hammer is quick taps only, so an SOS attempt (it has dashes) can never become a hammer. SOS fires on its 9th release.
3. Mashing: pair and multi-click wait for settle. The 12th press fires `CHAOS_BURST` at once.
4. Half-gesture then sweep: with a pause >= `gestureGapMs` in between, the sweep is its own gesture and fires. Without the pause it's drift: no sweep, and the press count decides (`MULTI_CLICK` or `CHAOS_BURST`).

### Lockout

Confirmed by the user 2026-12-14, and it matches the code: every egg starts a 3 s lockout (`ButtonManagerImpl::lockoutButtonsForEasterEgg`, one shared timer, not hammer-only). During it all input is ignored: presses don't join a gesture **and clicks are dropped** (`queueButtonEvent`). After it, a click interrupts the egg. Keep it for every egg, as `eggLockoutMs` (3000) in tuning. It matters most for `HAMMER_SINGLE`, `CHAOS_BURST` and `SOS_MORSE`: people keep tapping, or repeat the SOS, after the egg starts. The nz63 plan text is already corrected.

### Removed tuning

`eventHistoryWindowMs`, `patternCooldownMs`, `maxTapHoldMs`, `sweepWindowMs`, `sosWindowMs`, `sosTapThreshold`, `hammerWindowMs`, `chaosBurstWindowMs`, `multiClickWindowMs`. The gesture model has no windows. Remove them from `Config.h`, `RuntimeTuning.cpp` and `sd-card-sample/safari-conf.json`. Add `gestureGapMs`, `sosDotMaxMs`, `sosDashMinMs`, `sosDashMaxMs`, `multiClickMaxHoldMs`, `eggLockoutMs`.

### Code shape

- `EasterEggDetectorImpl` is rewritten around a `Gesture` struct (fixed array of 32 presses, plus a count that keeps going past 32). The ring buffer and per-pattern window functions go.
- Interface (`include/EasterEggDetector.h`):
  ```cpp
  virtual EasterEggPattern recordPress(uint8_t button, uint32_t nowMs) = 0;   // SECRET_BUTTON only
  virtual EasterEggPattern recordRelease(uint8_t button, uint32_t nowMs) = 0; // completing-release eggs
  virtual EasterEggPattern poll(uint32_t nowMs) = 0;                          // live holds + settle
  virtual void clearGesture() = 0;                                            // called when any egg starts
  ```
- The release ordering lives in the `InteractionCoordinator` (nz63 extraction). For a release edge: call `recordRelease` first. If it returns an egg, play the egg and drop the click. Otherwise queue the click as today. Call `poll(now)` every loop tick.

## Design: telemetry

### Firmware: raw events only

Removed: `PlaybackIntent`, `PlaybackSessionContext`, `startSession`/`endSession`/`updateSessionContext`, the `sessionId` parameters, `PLAYBACK_SESSION` (10), `TYPE_SELECTED` (0), `VARIANT_CHANGED` (1). Their ids are retired, never reused. Remove intent code from `PlaybackLoggerImpl`, `PlaybackLogger.h`, `Config.h` and `PlaybackControllerImpl.cpp`.

Log line fields (JSON lines, one file per day, unchanged path):
- every event: `ts` (epoch s), `up` (millis since boot, for ordering and sub-second gaps), `evt`
- `BUTTON_RELEASED` (13): `btn`, `hold` ms. Every press, including presses that are part of eggs and presses during lockout (add `lock:true` for those).
- `PLAYBACK_STARTED` (2): `btn`, `type` (folder), `clip` (index), `var` (file name), `mode`, `len` (clip ms)
- `PLAYBACK_ENDED` (3): `btn`, `clip`, `var`, `played` ms, `len`, `end` = `done` | `click` | `egg` | `error`
- `EASTER_EGG_TRIGGERED` (11): `egg` (pattern id), `clip`, `var`, `at` = `press` | `release` | `settle` | `hold`
- `EASTER_EGG_ENDED` (12): `egg`, `played`, `end` (same values as above)
- `BOOT` (15, new): `reason` (`esp_reset_reason()` as text: `poweron`, `brownout`, `panic`, `wdt`, `sw`, other)
- `HEARTBEAT` (16, new, hourly): `uptime` s, `q` (queue depth), `fails` (write failures since boot), `presses` since the last heartbeat. Health fields come from the nz63 runtime health deliverable. Build both together.
- Unchanged: `MODE_CHANGED`, `SD_ERROR`, `SD_RECOVERED`, `CONFIG_ERROR`, `STANDBY_*`, `FALLBACK_USED`.
- Reserved, not built: `PRESENCE_STARTED` (17), `PRESENCE_ENDED` (18). See "Sessions".

`keymap.json` is regenerated from these. Bug to fix there: its `easterEggPatterns` map skips `FAST_CLICK_PAIR`, so ids 6 to 10 show the wrong egg names today.

### Sessions (dashboard only)

The firmware has no session concept. The dashboard groups events into sessions in one function, `buildSessions(events, strategy)`:
- **Now: idle gap.** A new session starts after `sessionGapSec` with no press. Default 90 s, editable in the dashboard UI. The old 5 min joins separate visitors at a busy event.
- **Later, maybe: presence sensor.** The user may add a human presence detector. It is not decided and not built now. If it comes, the firmware logs `PRESENCE_STARTED`/`ENDED`, and `buildSessions` uses those when present, falling back to the idle gap otherwise. Nothing else in the dashboard should know how sessions are cut.

### Dashboard (`sd-card-sample/logs/index.html`)

Remove: everything that reads `intent`, `sid`, `ctx` or `PLAYBACK_SESSION`. That includes `computeArchetypeTags`, `groupEventsBySinglePlayJourney`, `startNewJourney`, `determineJourneyIntent`, and the charts built on them (funnel, sankey, journey table) if nothing else uses them. Keep the Highcharts files that remain in use. Delete unused module files from `sd-card-sample/logs/`.

Derived definitions (dashboard settings, with defaults):
- **completed**: `PLAYBACK_ENDED end=done`
- **skip**: `end=click` or `end=egg`, with `played >= minListenMs` (2000). Shorter plays are browsing or egg build-up, not a skip.
- **press**: `BUTTON_RELEASED` without `lock`

Views, top to bottom:
1. **Button popularity.** Column per button (x = type folder). Column height = presses. Stacked segments = completed listens per clip of that button, one segment per clip. The top segment, grey and labelled "not finished", is presses minus completions. Tooltip: clip name, starts, completions, completion %.
2. **Most skipped clips.** Horizontal bars ranked by skip count. Labels: skip rate (skips / starts) and average played time before the skip, in seconds and as % of clip length.
3. **What people press next.** Heatmap, row = button, column = next button within the same session. The diagonal is "next clip of the same button".
4. **Sessions.** Table: start, duration, presses, clips heard to the end, distinct clips started, buttons used, eggs found, tags. Tags are fun facts, not a classifier (from `docs/telemetryAndAnalytics.md`, "tags, not buckets"):
   - **Systematic explorer**: >= 6 distinct clips started, and >= 70% of transitions are "same button next clip" or "next button in order after finishing a button's clips".
   - **Shuffle explorer**: >= 6 distinct clips started, below that sequence score.
   - **Listener**: >= 2 completed listens and <= 5 presses.
   The session row shows the sequence score as a number, so the thresholds can be judged against real data.
5. **Easter eggs.** Bar per egg (all 12): times found, and how often each `at` moment occurred.
6. **Uptime and activity.** Timeline of presses per 15 min. Shaded bands where no `HEARTBEAT` arrived for > 65 min (box off or logging down). Markers for `BOOT` with the reason, so a power loss shows when it went down (last heartbeat) and when it came back (boot).
7. **Health.** `SD_ERROR`/`SD_RECOVERED` intervals, write failures, queue peaks from heartbeats.

Old logs (`sd-card-sample/logs/2026-07-05.json`): no `btn`, `played` or `end` fields. Load them best effort: popularity from `PLAYBACK_STARTED` `type`/`var` and `complete`. Skip stats, next-button and heartbeat views show "needs firmware 2026-12 logs". No migration script.

Drop from `docs/telemetryAndAnalytics.md`: the archetype list (Naturalist, Instrument Player, Guerilla, Sentinel, Codebreaker, Grazer, Loop Rider) and the intent taxonomy section. Replace them with the 3 tags above and the session rule. Keep the integrity and special-modes notes that still apply.

## Deliverables

Order matters. Telemetry first, so the nz63 logger tests are written once, against the new events.

**A. Telemetry event model (firmware)**
- [x] Remove intent, session context, session ids and events 0, 1, 10 from firmware
- [x] New fields and events per "Firmware: raw events only". `PLAYBACK_ENDED.end` set at every stop site (clip end, click, egg, error)
- [x] `BOOT` with reset reason
- [x] `keymap.json` regenerated, egg id bug fixed
- [x] nz63: `ILogSink` + `SdLogSink`, `PlaybackLoggerImpl` tests against the new events (JSON per event, queue overflow, sink failure, daily file rollover, epoch-0)
- [x] Firmware build

**B. nz63 extractions this plan needs**
- [x] Egg folder scan from `PlaybackControllerImpl::handleEasterEggPattern()` into `ContentManager`. `PlaybackControllerImpl` unit tests
- [x] `ButtonEdgeProcessor` extraction + tests
- [x] `InteractionCoordinator` extraction + first feature scenarios (`Scenario.h`, fakes)
- [x] Firmware build after each

**C. Gesture eggs**
- [x] Tuning changes per "Removed tuning". `safari-conf.json` sample and `sd-card-sample/README.md` updated
- [x] `DESCENDING_SWEEP`: enum, name, `ContentManagerImpl` folder map, sample folder with a README
- [x] `EasterEggDetectorImpl` rewritten on `Gesture`, new interface
- [x] Coordinator: release ordering (egg first, drop the click), `poll` every tick, settle egg interrupts and logs `end=egg`, lockout per "Lockout"
- [x] Detector tests rewritten. The 4 ignored tests become real. Required cases: each egg's standard gesture. Each old conflict as described in "How the 4 old conflicts resolve". SOS with one dash too short: no SOS, no hammer. 10 quick taps fire `HAMMER_SINGLE` on the 10th release. 9 quick taps plus 1 dash: no hammer. Taps continuing after a hammer or chaos are ignored for `eggLockoutMs` and start no new gesture. 6-press mash with one long click: no egg. 11 presses give `MULTI_CLICK` on settle, the 12th press fires `CHAOS_BURST` at once. With N = 14 buttons (`NUM_BUTTON_TYPES` is defined in `test/support/TestSupport.h`, so give the detector N at construction, or add a second test binary), a full ascending and a full descending sweep each fire the sweep and never `CHAOS_BURST`. The same box, sweep 0..12 then button 5: `CHAOS_BURST` on that press. Fast pair followed by more presses: no pair. A gap of exactly `gestureGapMs` splits gestures, 1 ms less doesn't
- [x] Coordinator scenarios: completing release plays the egg and not the click. Settle egg interrupts the last clip. Hammer and chaos play on the completing release, with no normal clip. Clicks during lockout are dropped, then a click interrupts the egg. Clip indices still advance per press during a gesture
- [x] Firmware build

**D. nz63 remainder**, as written in that plan: `expectNoLinger()` + 12 h soak (include gestures and settle eggs in the random input), config parsing tests, runtime health (`DEGRADED`, `/health`, brief OLED "Telemetry disabled", heartbeat counters, boot self-test)

**E. Dashboard**
- [x] Remove intent and journey code and unused chart modules
- [x] `buildSessions` with the idle-gap strategy and the `sessionGapSec` control
- [x] Views 1 to 7
- [x] Old-log fallback
- [x] Check: open `index.html` against `sd-card-sample/logs/` plus a generated sample log with the new events. Write the generator as `scripts/generate-sample-log.js`, seeded, covering every event type, one power-loss gap and one SD error

**F. Docs and handover**
- [x] `docs/telemetryAndAnalytics.md` per the end of "Dashboard"
- [x] `docs/2026-07-05-easter-egg-architecture.md`: replace the per-pattern windows with the gesture model and the egg table
- [x] `sd-card-sample/audio/easter-egg/README.md`: how to perform each egg, in plain words
- [x] nz63 plan: "Egg pattern conflicts" marked answered, lockout sentence fixed (done 2026-12-14 while planning)
- [x] Hardware check list for the user: each egg by hand on the board, normal browsing doesn't trigger eggs, the 300 ms gap feels right (tune `gestureGapMs` on the SD card if not)

## Fold-out

- `docs/2026-07-05-easter-egg-architecture.md`: gesture model, egg table, timing moments. Durable home for egg behaviour.
- `docs/telemetryAndAnalytics.md`: event list, derived definitions (completed, skip, press), session strategy, tags.
- `.ai/memory/decisions.md`: firmware logs raw facts only and the dashboard derives. Sessions are cut in the dashboard, a presence sensor may replace the idle gap later. Eggs resolve per gesture with whole-gesture matching.
- `sd-card-sample/README.md`: new tuning keys.

## Implementation deviations

- B and C were built together: the coordinator was written against the new detector interface.
- Bug fix: with a valid RTC time the system clock was never set, so log `ts` counted from boot. Added `settimeofday`. Not verified on the board.
- Events are filed by their own timestamp. Lines written with an unset clock go to `/logs/unsynced.json`.
- A change held back by debounce is re-read on the next tick. Before, a release within 50 ms could leave a button stuck as held.
- An egg without audio plays the normal click and starts no lockout.
- `FAST_CLICK_PAIR` needs both presses to be clicks.
- `CHAOS_BURST` also waits while a team effort is still possible (boxes with 12+ buttons).
- `DEGRADED` clears on the next successful write. After 5 failures the logger suspends, keeps the queue and retries every 60 s with an SD remount.
- The secret button is also gated by the lockout.
- The egg folder scan was removed, not moved: `ContentManagerImpl` already caches it.
- A failed `playFile()` logs `PLAYBACK_ENDED end=error` without a `PLAYBACK_STARTED`.
- Dashboard: clip segments alternate two shades of one colour, the tooltip names the clip (more clips than usable colours).
- Dashboard: the uptime view starts at the first `BOOT` or `HEARTBEAT`, so old logs don't shade months of axis.
- Dashboard: eggs from old logs show as a separate `old log` moment.
