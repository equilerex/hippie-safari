# New Year clips that play before the defaults

Session: 23-12-2026 15:13. Status: done.

## Context

A mode folder such as `friday/` replaces a button's clips while its time window is open. New Year needs the opposite: extra clips in front of the normal ones, for a limited time.

Requested behaviour:
- From midnight on New Year's Eve through 2 January, each button plays its New Year clips first, then its default clips.
- When the window opens, every button starts again from its first clip.
- When it closes, every button starts from the first clip again, and the normal rules (default, or a replacing mode such as Friday) take over.

"Midnight on New Year's Eve" is read as the start of 1 January. The dates live in `config.json`, so changing them needs no rebuild.

## Approach

One new key in a mode folder's `config.json`. Everything else reuses the mode system.

```json
{
  "prepend": true,
  "timeWindows": [
    { "startDateTime": "2027-01-01T00:00:00Z", "endDateTime": "2027-01-02T23:59:59Z" }
  ]
}
```

| Situation | Clip list for a button |
|---|---|
| No window open | `default/` |
| `friday/` open | `friday/` |
| `new-year/` open | `new-year/` + `default/` |
| `new-year/` and `friday/` both open | `new-year/` + `default/`. An open prepend mode beats every replacing mode, whatever the priority |
| `new-year/` open but holds no clips | `default/`, logged as `FALLBACK_USED` |

A hard-coded New Year folder was not needed. The generic key costs about the same code and also works for other dates.

### Code

- `ModeConfig::prepend`, read by `parseModeConfigJson()`.
- `ConfigLoader::activePrependMode(type, time)`: the open prepend mode with the highest priority, or 0. `selectModeForTime()` returns it before looking at replacing modes.
- `PlaybackControllerImpl::getActiveVariants()`: appends `default/` clips when the mode prepends.
- `PlaybackControllerImpl`: remembers the open prepend mode of every button. On a click, if any of them changed, all indices go to 0.

## Review

Findings from checking the draft against the code, each folded into the plan.

1. **The clock is frozen at boot.** `RtcManagerImpl::now()` returns the time read during `initialize()`. No window, New Year or Friday, can open or close until a restart. Must be fixed first, or the feature does nothing on a box that is already running (item aer4 Time-window mode never changes while running).
2. **1 January 2027 is a Friday.** An existing `friday/` folder is open at the same moment, so the precedence rule above is needed on day one. Priority numbers alone would make it depend on every `config.json` being right.
3. **The existing reset is per button and only for buttons whose mode changed.** The request is all buttons. A button without a `new-year/` folder would keep its place, so the reset needs the all-button check.
4. **A box without an RTC chip gets a made-up time.** `setTime()` reports success with no chip present, so windows are judged against the build time. With a running clock that could open New Year at a random moment. `setTime()` must return false without a chip, as its interface already says. Windows then stay closed.
5. **`selectModeForTime()` prints a debug line per window.** Calling it for all buttons on each click would block on Serial. The all-button check uses `activePrependMode()`, which prints nothing.
6. **The box clock has no daylight saving.** An RTC set in summer runs an hour ahead in winter, so New Year would start at 23:00. Not fixable in this feature. Added as a check before the event.

Accepted limits:
- The reset happens on the first click after the window opens or closes, like every mode change. If nobody clicks during the whole window, nothing resets.
- A button without a `new-year/` folder keeps its normal rules, including Friday, but starts from its first clip.
- Easter egg clip order is not reset. Eggs are not button channels.

## Deliverables

- [x] `RtcManagerImpl`: running clock, `setTime()` fails without a chip
- [x] `prepend` in config parsing, mode choice, clip list
- [x] All-button index reset when a prepend window opens or closes
- [x] Host tests: parsing, order, wrap, Friday overlap, reset at both ends, button without the folder, empty folder, whole-box scenario over the window
- [x] All host tests pass, firmware compiles
- [x] Docs

## Fold-out

- Rules: `docs/behavior.md` "Modes"
- Recipe with the New Year `config.json`: `sd-card-sample/README.md`
- Clock ownership: `_architecture/ARCHITECTURE.md` "Boot order"
- One-line mention: `README.md`
- Board check: item bqk2 Hardware check: gesture eggs, telemetry, health signals

## Implementation deviations

- `RtcManagerImpl` now sets the system clock itself. The duplicate call in `SystemManagerImpl` for a valid RTC is gone. The one for the build-time fallback stays, because the log needs a rough time without a chip.
- Not run on the board. The steps are in item bqk2 Hardware check: gesture eggs, telemetry, health signals.
