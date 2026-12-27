# Volume and speed with the secret button

Session: 27-12-2026 13:38. Status: in progress.

## Context

The owner wants to change volume and talking speed at the box, without a phone. Holding the secret button does nothing today: it plays a hidden clip on press and its hold is ignored.

## Behavior

Hold the secret button for 3 s. The screen changes to the settings, two lines: `Volume 70%` and `Speed 1.2x`. While it stays held:

| Button | Does | Step | Range |
|---|---|---|---|
| 1, Start here | Volume down | 5 % | 15 to 100 % |
| 2, Dressed Down | Volume up | 5 % | |
| 3, Peacocks | Slower | 0.1x | 1x to 2x |
| 4, Groups | Faster | 0.1x | |

- Same ranges and speed step as the sliders of the dashboard. Changes are heard at once, also in a playing clip, and saved to the card the same way.
- One press, one step, on press. Other main buttons do nothing. At a limit the value stays.
- Release the secret button: the screen shows the playing clip again, or standby.
- The first press still plays a hidden clip at once. Waiting to see if it becomes a hold would make the secret button slow for everybody. The clip serves as the sound sample while adjusting.
- 30 s without a step ends the mode, and it needs a release before it starts again. A jammed or taped secret button must not take four buttons out of service.

## Decisions

- **By position, not by folder name.** Buttons 1 to 4 stay the controls when folders change.
- **Entry needs a clean start.** The press that starts the hold must be outside an egg lockout. Main buttons pressed in the first 3 s work as always.
- **Nothing leaks out of the mode.** At entry the gesture is cleared. Presses inside never reach the egg detector or play a clip, and neither does their release when the secret button is let go first. A main button that was down at entry does nothing until it is pressed again.
- **The settings screen stays** when the hidden clip ends or a log notice comes up.
- **The secret button stays a normal press.** Its press and its clip are logged as today, and the clip may play to its end (`end: done`) while the settings show.
- **Presses inside the mode are not presses.** No clip, no egg, no `BUTTON_RELEASED` line, not in the hourly `presses`. They only count as steps in the entry below.
- **Box only.** The coordinator gets the two settings through a function that only `SystemManagerImpl` sets. Without it, as in the web version, the mode does not exist.

## Telemetry

One line per setting and adjustment, not per click. The hold is the debounce: the line is written when the mode ends. Settings that were not touched get no line.

| `evt` | Event | Fields |
|---|---|---|
| 19 | `SPEED_CHANGED` (exists) | `speed`, new: `from`, `steps`, `by` |
| 20 | `VOLUME_CHANGED` (new) | `volume`, `from`, `steps`, `by` |
| 15 | `BOOT` (exists) | new: `volume`, `speed`, the level the box starts with |

- Example: `{"ts":...,"evt":20,"volume":60,"from":75,"steps":3,"by":"button"}`. `ts` is the end of the adjustment.
- `steps` counts presses that changed something. Down and up again gives `from` equal to `volume` and is still written: somebody used it.
- `by`: `button` or `page`. The volume slider of the dashboard is not logged today and gets the same line, one per move as for speed.
- `BOOT` has the levels because a restart in the middle of an adjustment would lose its line, and so that the level is known on days without a change.
- Clip lines take the speed they start with, as today. They do not wait for the line at the end of the hold.

Dashboard, section "How they listen", beside "Talking speed":

- **Volume**, new: a step chart of the level over time with a mark at each change, and a line such as "Changed 6 times, 4 at the box. Left on 60 %. Most of the time: 70 %". "Most of the time" counts only hours the box was on.
- **Changes**, new: a list with time, volume or speed, from, to, steps, and box or page.
- **Talking speed**: counts changes at the box and on the page apart.
- **Longest hold**, new, in "Sessions": the longest time one button was held in each session. Shows the record with its button and time, the typical longest hold of a session, and how many sessions had one of 3 s or more (`longHoldMs`, where the hold eggs start). From `hold` of `BUTTON_RELEASED`, so it works for old logs too. Presses during an egg lockout count, the hand was on the button.
- A hold of the secret button that opened the settings is not a visitor playing: its `BUTTON_RELEASED` line gets `set:true` and is left out of the longest hold.
- Logs without these fields show as before, without empty charts.
- The files page of the box (`box-page/telemetry.js`) names event 20, and a change made at the box belongs to the visit around it.

## Open question

Any visitor who finds the secret button can do this too. Default: allowed, because the range is limited and it can never be muted. Alternative: a key `secretButtonSettings` in `/safari-conf.json` that turns it off for an event, changeable on the files page. Affects deliverable 2 only.

## Deliverables

- [x] 1. `SettingsHold` (pure logic, no hardware): secret press and release, main presses, time. Says when the mode starts and ends and which step was made. Used by `InteractionCoordinator` ahead of the egg detector and the click.
- [x] 2. `InteractionCoordinator::setSettingsAccess()`: change a setting by steps, read both. `SystemManagerImpl` connects it to the same code as `/volume` and `/speed` (limits, apply, save when quiet, log).
- [x] 3. `DisplayManager::showSettings(speed, volume)`. Shares its two lines with `showReady()`, without going to standby by itself. Empty for screens that have none.
- [x] 4. Host tests in `test_interaction`: nothing before 3 s, each button and both limits, no clip or egg from presses inside, release in either order, clip end keeps the screen, timeout with the button still down, lockout, box with fewer than 4 buttons, no mode without access, the existing 12 hour soak with holds added.
- [x] 5. Log: event 20, new fields of 15 and 19, both sources. Tests: one line per hold and setting, up and down again, nothing for an untouched setting, no `BUTTON_RELEASED` or `PLAYBACK_STARTED` from presses inside, the secret clip finishes with `done`, `set:true` only on a hold that opened the settings.
- [x] 6. Dashboard: the volume chart, the list, the counts, the longest hold per session, `scripts/generate-sample-log.js` with such lines, the files page. Tests with old and new logs. Copied to the card over Wi-Fi.
- [ ] 7. One `npm run box:flash`, then by hand: hold, change all four, hear it, restart, values still there, all eggs as before.

## Fold-out

- `docs/behavior.md`: the table above and the timeout.
- `docs/easter-eggs.md`: the secret button row.
- `docs/telemetry.md`: events 15, 19, 20.
- `sd-card-sample/README.md`: how to change volume and speed at the box.
- z762 Volume control with a potentiometer: drop it when this works, unless the owner still wants a knob.

## Implementation deviations

- The mode opens only while the card works (`READY`): the settings are saved on it, and its problem is on the screen.
- A step at a limit is not counted in `steps`.
- Every screen of the coordinator goes through one `show()`, which remembers the last one. That keeps the settings in front and brings the right screen back.
- The list of changes is in the new Volume section and has speed too. Section and list show only the box: visitors of the web version have their own volume.
- Longest hold is empty for the web version: its shortened log has no hold times. Presses there are real holds, so it could be added to `telemetry-pack` and the data service.
- `CHANGELOG.md` started at the owner's request, back to 2026-07-03.
