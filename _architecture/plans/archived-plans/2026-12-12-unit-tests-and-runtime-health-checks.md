# Unit tests and runtime health checks

Session: 12-12-2026 04:45. Status: done.

## Context

The installation ran a whole event with logging dead after boot, and nobody noticed. Cause (fixed in `98ac8b8`): `SystemManagerImpl::update()` compared two reads of `isPlaying()` from the same tick, so `audioStoppedMs` stayed 0 and the quiet-window flush never ran. Events piled up in the RAM queue and were never written to SD. It was a pure logic bug, so a host test could have caught it.

Two gaps to close:
1. **No tests at all.** `test/` has only the PlatformIO README. Logic bugs reach the board.
2. **No runtime signal.** Even with tests, the SD card can die or fill up on site. The box has to show that logging is broken.

Constraint (CLAUDE.md): no mocks for GPIO/I2C. Host tests cover only logic. Fakes stand in for our own interfaces (`IContentManager`, `IPlaybackLogger`, a new log sink), never for the hardware drivers.

Toolchain is present: `pio` and MinGW `gcc` are on PATH.

## Design

### Goal: cover the whole interaction lifecycle

Expanded 2026-12-12 (user request): cover every feature, not just the logger. Two layers:

- **Unit tests:** one module at a time, with fakes for its neighbours.
- **Feature tests:** scenario scripts that drive the real logic modules together, from button bit changes to what plays and what is logged, on a simulated clock. These catch the "works alone, breaks together" bugs (stale state, open sessions, lockouts that never end).

### Lifecycle under test

```
PCF8574 bits -> ButtonManagerImpl (debounce, click vs hold, egg lockout)
   |-> EasterEggDetectorImpl (press/release history -> pattern)
   |-> button event queue (release, click only)
SystemManagerImpl::update()
   |-> handleButtonEvent -> PlaybackControllerImpl (index, mode, session) -> audio play
   |-> checkAndHandleEasterEgg -> egg variant -> audio play, 3 s lockout
   |-> processAudioAndMaintenance -> clip end, standby, SD recovery, LogFlushPolicy
PlaybackLoggerImpl: event queue, sessions + intent, JSON, daily file
```

### Native test env

- `[env:native]` exists. Add `build_src_filter` for the logic sources once they compile on the host.
- `test/support/`: `Arduino.h` shim (`millis()` from a test clock, `Serial` and `String` as no-ops). Fakes only for our own interfaces: `FakeAudioPlayer` (simulated clip length, records what played), `FakeContentManager` (in-memory types, modes, egg folders, SD up/down), `FakeClock`, `MemoryLogSink`. No GPIO or I2C mocks (CLAUDE.md). Bit states are fed into pure logic instead.
- `test/support/Scenario.h`: a small script layer for feature tests: `press(btn)`, `release(btn)`, `click(btn)`, `hold(btn, ms)`, `wait(ms)`, `expectPlaying("A2")`, `expectSilent()`, `expectLogged(evt)`, `expectNoLinger()`.

### Extractions (no behaviour change, each one recorded under deviations when done)

| Extract | From | Why |
|---|---|---|
| `LogFlushPolicy` | `SystemManagerImpl` | done |
| `ButtonEdgeProcessor`: bits + time -> press/release edges, debounce, click vs hold, lockout gate | `ButtonManagerImpl::onPCF8574Interrupt()` | the I2C read stays in `ButtonManagerImpl`, the logic gets tested |
| `InteractionCoordinator`: `handleButtonEvent`, `checkAndHandleEasterEgg`, clip end, standby/recovery decisions, on interfaces only | `SystemManagerImpl` | `SystemManagerImpl` keeps hardware init and wiring. The coordinator is what feature tests drive |
| `ILogSink` + `SdLogSink` | `PlaybackLoggerImpl` SD calls | logger logic on the host |
| Egg folder scan | `PlaybackControllerImpl::handleEasterEggPattern()` (`SD.h`) | belongs in `ContentManager`, it already has `getEasterEggVariants()` |
| Variant filtering, mode config JSON, tuning JSON from string | `ContentManagerImpl`, `RuntimeTuning` | directory walking stays on SD, parsing gets tested |

### Test inventory

**Clip cycling and buttons** (unit: `PlaybackControllerImpl`, `ButtonEdgeProcessor`; feature: coordinator)
- First press plays clip 1. Repeated presses walk every clip and wrap.
- A, B, A plays A1, B1, A2. The index survives clip end and other buttons.
- Same button mid-play: next clip, same session. Other button mid-play: interrupts, the old session closes as interrupted.
- Clip ends: standby, session closed as completed, display back to standby.
- Type with no clips: nothing plays, nothing hangs. Event for a type index past the type count: ignored.
- Mode switch resets that type only. A mode with no clips falls back to `default/` and logs `FALLBACK_USED`.
- Debounce: bounces inside `buttonDebounceMs` make one press. A hold longer than `buttonClickMaxHoldMs` plays nothing but logs the release as a hold.

**Easter eggs** (unit: `EasterEggDetectorImpl`; feature: coordinator)
- Each of the 11 patterns fires from a standard timeline.
- One near miss per pattern does not fire: one tap short, too slow, a tap held too long, a sweep out of order.
- Start pattern A, abandon it, complete pattern B: only B fires, and A never fires later from leftover history.
- A random press during a hold pattern cancels it (interference rule). A random press during a tap pattern behaves as specified.
- Cooldown: a second egg inside `patternCooldownMs` is ignored.
- 3 s lockout: presses during the egg don't feed the detector, lockout ends on time, and lockout presses never count toward the next pattern.
- Egg interrupts a normal clip: the normal session closes as interrupted. A normal click during an egg: behaves per the open question below, and the egg's end is logged.
- Egg finishes on its own: `EASTER_EGG_ENDED` completed, standby.
- Clip index per pattern is independent across patterns and wraps. A pattern with no folder or no `.wav`: nothing plays and no lockout is set.
- Secret button. Regression for the `hasInterferingEvent` out-of-bounds read (known-failures.md).

**Logging** (unit: `PlaybackLoggerImpl` with `MemoryLogSink`)
- Every event type produces valid JSON with the expected fields. The keymap is written.
- Sessions: start and end on every path, intent detection, orphan backstop, no open sessions left (the earlier 400 B leak).
- Queue: overflow drops the oldest and logs it, a flush empties it, a sink failure is counted and visible.
- Daily file: an event after midnight goes to the next day's file. Epoch-0 time is handled (`1970-01-01.json` bug).

**SD and recovery** (feature, `FakeContentManager` SD up/down)
- SD missing at boot: standby. A button press in standby retries the mount. Recovery logs `SD_RECOVERED` and playback works again.

**Config**
- Time windows: day match, ranges that cross midnight, no RTC (time 0) falls back to `default`.
- Bad or partial `safari-conf.json` / `config.json` keeps the defaults.

**No-linger checks and soak test**
- `expectNoLinger()` runs at the end of every feature scenario after a quiet period: audio stopped, no open sessions, log queue flushed, no active lockout, detector history pruned, state is standby.
- Soak test: seeded random presses, holds and chords over 12 simulated hours. Checked every simulated minute: no stuck playback, queue and sessions bounded, at least one flush per 10 minutes, every started session ended.

### Test boundary at the SD write (user, 2026-12-12)

Unit tests stop at the method that performs the write (`ILogSink::append`, and the same seam for content and config reads). No tests of the SD card or the SD library: they are known to work on the board. Tests check that the right data reaches the write call, and that a failed write is handled.

### Behaviour decisions (user, 2026-12-12; tests pin them)

1. **A normal click during an egg clip interrupts the egg, after the 3 s lockout.** During the lockout all input is ignored, clicks and egg detection alike (user, 2026-12-14). Keeps today's behaviour.
2. **The release that completes an egg pattern does not also play a normal clip.** Today it is queued as a click, so a normal clip starts and the egg replaces it in the same tick, logging a ~0 ms session. To change: run egg detection for the release first, and drop the click if a pattern fires. Behaviour change, done inside the `InteractionCoordinator` step.

### Runtime health (catches what tests can't)

- The logger tracks `lastSuccessfulFlushMs`, `failedWriteCount` and `queueDepth`.
- `SystemManager` health check: events pending and no successful flush in 10 min, or any write failure, puts the logger into the `DEGRADED` state.
- `DEGRADED` is printed to Serial and reported by a new `/health` endpoint on the existing web server.
- OLED (user, 2026-12-12): never a permanent takeover and no persistent marker. A short "Telemetry disabled" message shows only:
  - after a clip finishes, for a few seconds, before the normal standby screen comes back
  - when someone opens the web server pages
  The now-playing screen is never covered. Tested as a display-decision rule (clip end with `DEGRADED` shows the message; playback and the healthy state never do), not on the OLED itself.
- Hourly `HEARTBEAT` log event. A gap in heartbeats on the dashboard (`sd-card-sample/logs/index.html`) means logging was down. The dashboard flags those gaps.
- Boot self-test: write and read back `/logs/.selftest`. On failure the logger starts in `DEGRADED`.

### When the tests run

Decided 2026-12-12: no git hook blocks a commit or push. Pushing matters more than the tests.

- **After push:** a GitHub Action runs `pio test -e native` on every push. A failure shows on the commit and does not block anything.
- **While developing (main use):** `npm run test:watch` watches `src/`, `include/` and `test/` and reruns the native tests on every change. The AI agent building the code runs it in the background and sees failures as they happen.
- **By hand:** `npm test`.

## Deliverables

- [x] `[env:native]` + a first passing test (no shim needed yet, the policy is header-only and Arduino-free)
- [x] `LogFlushPolicy` extraction + 7 tests. `include/LogFlushPolicy.h`, `test/test_log_flush_policy/`. Mutation check: reintroducing the same-tick bug fails a test
- [x] `test/support`: `Arduino.h` shim, `TestSupport.h`, `Fakes.h`, `Scenario.h`
- [x] `EasterEggDetectorImpl` unit tests: 26 tests in `test/test_easter_egg_detector/`. Found and fixed 2 bugs (see deviations). 4 tests ignored pending the pattern-conflict decision below
- [x] `PlaybackControllerImpl` unit tests (egg folder scan removed)
- [x] `ILogSink` + `PlaybackLoggerImpl` unit tests
- [x] `ButtonEdgeProcessor` extraction + tests
- [x] `InteractionCoordinator` extraction + feature scenarios (cycling, button switching, eggs, lockout, SD recovery)
- [x] `expectNoLinger()` on every scenario + 12 h soak test
- [x] Config and tuning parsing tests
- [x] Firmware build after each extraction (`pio run -e esp32-a1s-audiokit`)
- [x] Runtime health: logger counters, `DEGRADED` state, OLED marker, `/health`, hourly heartbeat, boot self-test
- [x] Dashboard flags heartbeat gaps
- [x] `npm test`, `npm run test:watch` (`scripts/test-watch.js`), `.github/workflows/native-tests.yml` (not yet seen running on GitHub)
- [ ] Hardware check on the board. Tracked in item bqk2 Hardware check: gesture eggs, telemetry, health signals

## Fold-out

- `.ai/memory/project-facts.md`: the test command, what the native env covers, the health signals and where they appear.
- `.ai/memory/decisions.md`: host tests for logic only, fakes only for our own interfaces, hardware verified on the board.
- `test/README`: how to add a test and the shim's limits.
- `AGENTS.md` / `agents-source.md`: agents run `npm run test:watch` in the background while changing firmware logic.

## Implementation deviations

- `LogFlushPolicy` treats "audio never played since boot" as quiet. The old code required a recorded stop time, so boot-time events waited for the 20 s periodic flush. Now they flush once input has been quiet for 5 s.
- `LogFlushPolicy` owns the was-playing state. `SystemManagerImpl` reads it through `wasPlayingLastTick()` so the two can't drift apart.
- ESP32 env has `test_ignore = *`, so `pio test` with no `-e` runs only the native tests.
- Bug fix: `FAST_CLICK_PAIR` and `TEAM_EFFORT` fired twice. They didn't filter by `lastPatternTimeMs`, so the same presses fired again when the 1.5 s cooldown ended, while still inside the 3 s history window. Now filtered like the other tap eggs.
- Bug fix: a stray press during a hold cancelled `LONG_HOLD_SUSTAINED` / `MULTI_HOLD` for only 3 s. After that the press was pruned from history and the hold egg fired anyway. `pruneOldEvents()` now keeps events from the oldest current hold onward.

## Egg pattern conflicts

Answered 2026-12-14. The fix is the gesture redesign described in `docs/2026-07-05-easter-egg-architecture.md`.

Found by the detector tests, with default tuning and 3 buttons:
1. Grabbing all buttons about 100 ms apart to hold them fires `ASCENDING_SWEEP` first, so `ALL_BUTTONS_HELD` is effectively unreachable.
2. `SOS_MORSE` cannot fire. 7 short taps on one button reach `HAMMER_SINGLE` first, and on 2+ buttons `MULTI_CLICK` fires at 4. Its 5 s window is also cut to 3 s by history pruning.
3. `CHAOS_BURST` cannot fire from fast mashing. `FAST_CLICK_PAIR` / `MULTI_CLICK` fire long before 10 presses. It only fires when every tap is held over 200 ms.
4. An abandoned half-gesture followed by a sweep fires `MULTI_CLICK`, not the sweep.
