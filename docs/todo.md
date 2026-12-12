# Todo / Context Tracking

Context-only tracking list, not a spec or implementation plan. Captured during telemetry/analytics brainstorm session so these don't get lost.

## 1. Easter-egg index reset bug: resolved, follow-up open

Investigation found the originally assumed coupling didn't exist: `checkSessionBoundaries()` (analytics 5-min silence timeout) and the egg loop-index reset (`updateInteractionTime`/`shouldResetLoopIndices`) were both dead code, never called from anywhere, and used separate timeout constants. No shared reset path to break.

The real bug was elsewhere: sessions were never closed when a clip was cut off. Pressing a different button mid-play, or an easter egg interrupting a clip, left the session open in `PlaybackLoggerImpl::activeSessions`. No `PLAYBACK_SESSION` summary was written, and each open session leaked ~400 B of heap for the rest of the run.

Fixed (December 2026, not yet verified on hardware):

- `PlaybackControllerImpl::endInterruptedSession()` closes the session on both paths (type switch and easter egg).
- `PlaybackLoggerImpl::startSession()` closes any session still open, as a backstop for paths with no explicit close (`playFile()` failure, `STOP_CLIP`). Those are written with intent `UNKNOWN` and `"msg":"orphaned"`.
- `checkSessionBoundaries()` and its 5-min timer were removed. It deleted sessions without writing a summary, and `lastEventTime` was never refreshed, so it would have dropped active sessions too.
- Egg loop-index reset (`updateInteractionTime`/`shouldResetLoopIndices`) is wired into `ButtonManagerImpl` and `SystemManagerImpl::checkAndHandleEasterEgg()`. `patternLoopIndex` is now sized `EASTER_EGG_PATTERN_COUNT` (was 10, but patterns go up to 11).

Still open: session context (`presses`, `cycles`, ...) is never filled. `updateSessionContext()` has no callers, so every `PLAYBACK_SESSION` has zeros in `ctx` and the `EXPLORING` intent based on `variantCycleCount` can never fire.

## 2. Hardware expansion

- Wire a second PCF8574 expander (same type) to extend available button pins to 16 total.
- Add ~10 core buttons + 2-3 dedicated single-GPIO easter-egg buttons (directly wired, not pattern-detected).

## 3. Volume control

Add potentiometer-based volume control. Ties to volume-adjustment telemetry already noted in `docs/telemetryAndAnalytics.md`.

## 4. Blocking logic investigation (OLED vs buttons/audio)

Current documented constraint (`.ai/memory/decisions.md`, 2026-07-05): OLED kept static during playback specifically to avoid blocking the audio copy thread, since the OLED runs on bit-banged SW I2C which is CPU-blocking.

User believes there "must be" a way to decouple screen updates from button-listening/audio-playback rather than accepting this as permanent. Worth re-examining:
- Hardware I2C peripheral (vs bit-banged SW I2C) to remove the blocking cost.
- Splitting work across ESP32's second core via FreeRTOS task.
- Lower-frequency async/batched update scheme instead of per-frame blocking writes.

Not yet resolved — open investigation.

## 5. General cleanup pass

Mentioned but not yet scoped. Revisit this conversation for detail when picked up.
