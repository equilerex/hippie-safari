# Behavior

What the box does when a visitor touches it, and how content on the SD card decides that. For the file format and folder recipes, see the [SD card guide](../sd-card-sample/README.md). For how the code does it, see [ARCHITECTURE.md](../_architecture/ARCHITECTURE.md).

## Buttons

- Every folder in `/audio/types/` is one button. Folders sort alphabetically, so `01_intro` is button 1.
- Up to 23 buttons, plus one hidden secret button. Folders past the 23rd are ignored.
- A click plays that button's next clip at once and cuts off whatever is playing.
- A click fires on release, and only if the button was held for 1 second or less. Longer holds are gestures, not clicks.
- Button LEDs are wired in hardware. The firmware does not control them.

## Clip order

Each button has its own index into its own clip list.

| Event | What happens to the index |
|---|---|
| Click | Plays the clip at the index, then moves to the next. Wraps at the end |
| Other buttons, clip end, easter eggs | Kept |
| One of the button's timed folders opens or closes | The timed clips start from their first. The clips of `default/` go on where they were left |
| Power loss | Goes on where it was. The next clip is saved in the box's own memory at every press, by file name. If that file is gone, the clip at the same place in the list plays, or the first one. If the timed folder closed meanwhile, `default/` goes on where it was |

Example: press A, B, A. The box plays A1, B1, A2.

> [!NOTE]
> Resetting the index on button switch or clip end was tried on site and rejected. To hear clip 3, a visitor had to press three times within one clip, and nobody worked that out.

## Modes

A button folder holds `default/` and any number of mode folders. A mode folder has clips and a `config.json` that says when it is active.

- No active mode: `default/` plays.
- One active mode: its clips **replace** `default/`.
- Several active: the highest `priority` wins.
- A mode with `"prepend": true` or `"append": true` adds clips instead: see below.
- The active mode has no clips: `default/` plays and `FALLBACK_USED` is logged.
- The mode is picked on each click, per button. Nothing changes until someone presses.
- `config.json` missing or broken: that mode never activates.

### Adding modes

For an occasion such as New Year. The clips are **added** to what the button plays: `"prepend": true` puts them in front, `"append": true` at the end.

| Open windows | The button's clip list |
|---|---|
| None | `default/` |
| `friday/` | `friday/` |
| `new-year/` (prepend) | `new-year/`, then `default/` |
| `new-year/` and `evening/` (both prepend) | Both, the higher `priority` first, then `default/` |
| `new-year/` (prepend) and `friday/` | `friday/` only |

- Every open adding mode takes part, so overlapping windows need no combined folder.
- A replacing mode always plays alone. While one is open, adding modes on that button are ignored, whatever their `priority`.
- When an adding window opens, its clips play first. Then `default/` goes on where it was left, so late clips in a long list get their turn too.
- Other buttons do not notice.
- At most 10 timed folders per button or egg. More are ignored.

### Time windows

| Window | Fields | Active |
|---|---|---|
| Fixed dates | `startDateTime`, `endDateTime` | Once, between the two |
| Days of the week | `days`, `startTime`, `endTime` | On those days, in that time range |
| Daily | `startTime`, `endTime` | Every day in that range |

- A range such as `22:00` to `06:00` wraps past midnight.
- With `days`, both halves of a wrapped range belong to the named day. `friday` `22:00` to `06:00` is Friday 00:00 to 06:00 and Friday 22:00 to 24:00, **not** Saturday morning. For a Friday night, use two windows: `friday` `22:00` to `23:59` and `saturday` `00:00` to `06:00`.
- The end minute is included, so `23:59` runs to midnight.

### Clock

- Time comes from the DS3231 RTC, which keeps running without power.
- The box uses local wall-clock time and has no time zone or daylight saving. The `Z` in `startDateTime` is required but means nothing: write local time.
- An RTC that lost power or reads earlier than the firmware's build time is set to that time at boot.
- The welcome page and the dashboard send the time of the phone when they open. The box takes it when it differs by 2 seconds to 10 minutes, or by any amount after an RTC that had no time at this start. A larger difference is a phone with a wrong clock or time zone. The dashboard shows it, and its button sets the clock to any time.

## Easter eggs

Egg folders take timed folders with the same rules. Their normal clips are directly in the egg folder, not in `default/`. When an egg's timed folder opens or closes, only that egg starts over.

Thirteen gestures play hidden clips: holds, sweeps, taps, chords and mashing. An egg cuts off the current clip and all buttons are ignored for 3 seconds, except after the secret button. Rules and timings: [easter-eggs.md](easter-eggs.md).

## Volume and speed at the box

Hold the secret button for 3 seconds. The screen shows volume and speed, and while it stays held the first four buttons change them:

| Button | Does | Step | Range |
|---|---|---|---|
| 1 | Volume down | 5 % | 15 to 100 % |
| 2 | Volume up | 5 % | |
| 3 | Slower | 0.1x | 1x to 2x |
| 4 | Faster | 0.1x | |

- By position, whatever folders the buttons have. Heard at once, saved to the card like a change on the dashboard.
- Presses in there play no clip, start no egg and are not logged as presses. The clip of the secret button plays on.
- It ends when the secret button is let go, or after 30 seconds without a step. Then the button has to be let go first, so a jammed one does not block the others.
- Not in the web version, and not while the card is missing.

## When something breaks

The installation runs unattended, so it keeps playing whatever it can.

| Problem | Result |
|---|---|
| No SD card at boot | Standby. Retries every 5 s and on each click |
| No RTC | `default/` plays, no time windows |
| Clip does not open | Back to the standby screen. The next click plays the next clip |
| Egg folder missing or empty | The gesture does nothing extra |
| Log writes fail | Audio is unaffected. The OLED briefly shows "Telemetry disabled" and `/health` says `degraded` |
| OLED or button expander missing | Boot continues without it |

## Principles

- Content decides, firmware follows. New clips, buttons and modes need no rebuild.
- No special cases per button. `01_intro` is a normal button that sorts first.
- A working box with a feature missing beats a visible failure.
- This is a one-off art installation. Simple beats reusable.
