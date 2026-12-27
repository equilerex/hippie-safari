# Volume and speed with the secret button

Session: 27-12-2026 13:38. Status: draft.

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
- **Telemetry:** presses inside are logged with `lock:true`, which the dashboard already leaves out of its counts. Speed changes get the existing `SPEED_CHANGED`.
- **Box only.** The coordinator gets the two settings through a function that only `SystemManagerImpl` sets. Without it, as in the web version, the mode does not exist.

## Open question

Any visitor who finds the secret button can do this too. Default: allowed, because the range is limited and it can never be muted. Alternative: a key `secretButtonSettings` in `/safari-conf.json` that turns it off for an event, changeable on the files page. Affects deliverable 2 only.

## Deliverables

- [ ] 1. `SettingsHold` (pure logic, no hardware): secret press and release, main presses, time. Says when the mode starts and ends and which step was made. Used by `InteractionCoordinator` ahead of the egg detector and the click.
- [ ] 2. `InteractionCoordinator::setSettingsAccess()`: change a setting by steps, read both. `SystemManagerImpl` connects it to the same code as `/volume` and `/speed` (limits, apply, save when quiet, log).
- [ ] 3. `DisplayManager::showSettings(speed, volume)`. Shares its two lines with `showReady()`, without going to standby by itself. Empty for screens that have none.
- [ ] 4. Host tests in `test_interaction`: nothing before 3 s, each button and both limits, no clip or egg from presses inside, release in either order, clip end keeps the screen, timeout with the button still down, lockout, box with fewer than 4 buttons, no mode without access, the existing 12 hour soak with holds added.
- [ ] 5. One `npm run box:flash`, then by hand: hold, change all four, hear it, restart, values still there, all eggs as before.

## Fold-out

- `docs/behavior.md`: the table above and the timeout.
- `docs/easter-eggs.md`: the secret button row.
- `sd-card-sample/README.md`: how to change volume and speed at the box.
- z762 Volume control with a potentiometer: drop it when this works, unless the owner still wants a knob.

## Implementation deviations
