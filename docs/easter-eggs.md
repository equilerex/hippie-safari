# Easter egg system

Hidden audio triggered by button gestures. Each egg has a folder of `.wav` files under `/audio/easter-egg/`. A subfolder with a `config.json` holds [clips for certain times](behavior.md#modes).

## Gesture model

A gesture is the current run of presses.

- Starts at the first press after quiet.
- Settles when no button is held and `gestureGapMs` (300) has passed since the last release.
- Cleared when an egg fires. Presses during the egg lockout never join one.
- Matching uses the whole gesture. Anything extra before or inside it breaks the match.

Clips still play at once on each click. The gesture runs alongside and delays nothing.

| Press class | Hold time |
|---|---|
| dot | <= `sosDotMaxMs` (250) |
| dash | `sosDashMinMs` (350) to `sosDashMaxMs` (1500) |
| click (queues a clip) | <= `buttonClickMaxHoldMs` (1000) |
| long click (breaks `MULTI_CLICK`) | > `multiClickMaxHoldMs` (400) |

## Eggs

N = number of buttons with content. Ids are the log values.

| Id | Egg | Whole gesture | Fires |
|---|---|---|---|
| 1 | `SECRET_BUTTON` | the hidden button | on press |
| 2 | `ASCENDING_SWEEP` | N clicks, buttons first to last, each >= `sweepMinStepGapMs` (30) after the previous | on last release |
| 12 | `DESCENDING_SWEEP` | same, last to first | on last release |
| 3 | `SOS_MORSE` | one button: dot dot dot, dash dash dash, dot dot dot | on 9th release |
| 4 | `HAMMER_SINGLE` | one button, `hammerTapThreshold` (10) dots | on 10th release |
| 5 | `TEAM_EFFORT` | every button once, all pressed within `teamEffortWindowMs` (150), all clicks | on last release |
| 6 | `FAST_CLICK_PAIR` | 2 clicks on 2 buttons within `fastClickPairWindowMs` (150) | on settle |
| 13 | `SHRUG` | the first and the last button, else as `FAST_CLICK_PAIR` | on last release |
| 11 | `MULTI_CLICK` | 4 to 11 presses, 2+ buttons, no long click | on settle |
| 10 | `CHAOS_BURST` | `chaosBurstThreshold` (12) presses, 2+ buttons. Waits while the run is still a sweep or team effort | on 12th release, or on settle if that wait ends with no sweep |
| 7 | `LONG_HOLD_SUSTAINED` | one button alone, held `longHoldMs` (3000) | while held |
| 8 | `MULTI_HOLD` | 2 to N-1 buttons, joined within `multiHoldJoinWindowMs` (1000), held `multiHoldMs` (3000) | while held |
| 9 | `ALL_BUTTONS_HELD` | all N, joined within `allButtonsJoinWindowMs` (1000), held `allButtonsHeldMs` (5000) | while held |

- A sweep that also fits `teamEffortWindowMs` (150) is `TEAM_EFFORT`. The 30 ms sweep gap is too small to aim for, so that overlap stays team.
- A completing release plays the egg instead of the click.
- A settle egg interrupts the last clip, logged as `end=egg`.
- `SHRUG` also draws a shrugging Jesus on the screen (`ShrugDoodle`), as long as the clip plays. It does not wait for settle, so a longer gesture that starts with this pair becomes a shrug. With 2 buttons in total the pair is `TEAM_EFFORT`.
- A card without `SHRUG` clips plays the next `FAST_CLICK_PAIR` clip with the same drawing, logged as egg 6 with `shrug`.
- The screen names the egg above the clip. The names are in `getEasterEggTitle()`.
- Any other egg folder with no audio does nothing. The click plays and there is no lockout.
- SOS needs a rhythm with no pause of `gestureGapMs` or longer between the groups.

## Lockout

Holding the secret button for 3 seconds opens volume and speed ([behavior.md](behavior.md#volume-and-speed-at-the-box)). That forgets the current gesture, and its presses never reach the detector.

Every egg except `SECRET_BUTTON` locks all input for `eggLockoutMs` (3000). The secret button does not lock, so quick clicks through clips are never blocked by it. The lock uses the timestamp of the read that confirmed the egg, and it is set before the file opens. Later edges in that read are inside it. Locked presses are logged with `lock:true` and ignored. After the lock, a click interrupts the egg. If the file does not open, the lock is dropped.

## Code

| Part | Role |
|---|---|
| `ButtonEdgeProcessor` | port snapshots to debounced press and release edges, owns the lockout |
| `EasterEggDetectorImpl` | `recordPress` / `recordRelease` / `poll` / `clearGesture` on a `Gesture` |
| `InteractionCoordinator` | egg first, click only if no egg. Calls `poll` every tick |
| `ContentManagerImpl` | finds egg folders at boot, hands out variants |
| `PlaybackControllerImpl` | plays the variant, logs triggered and ended |

The next variant of each egg survives power loss, like the buttons. A change of the egg's timed folders resets it.

Tuning keys live in `safari-conf.json` on the SD card (`RuntimeTuning`).
