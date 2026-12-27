# 🌍 Hippy Safari — Easter Eggs

Hidden moments discovered when visitors interact with the installation in unexpected ways.

## How Easter Eggs Work

The system detects specific button patterns and plays secret narrations, sound effects, or commentary. Some are easy to stumble upon. Some require deliberate discovery. Some might only happen once in a thousand visits — and that's the point.

## The patterns

Pause a moment before trying one. After about a third of a second of quiet the box starts counting fresh, and anything extra in the run spoils it.

| Folder | How to do it | Difficulty |
|---|---|---|
| `SECRET_BUTTON/` | Find the hidden button and press it. | Easy |
| `FAST_CLICK_PAIR/` | Click two buttons at the same moment, then stop. | Easy |
| `SHRUG/` | Click the first and the last button at the same moment. Without clips here, `FAST_CLICK_PAIR/` plays. | Easy |
| `MULTI_CLICK/` | Click quickly between two or more buttons, at least 4 clicks, then stop. | Easy |
| `CHAOS_BURST/` | Mash different buttons, 12 presses without stopping. | Easy |
| `HAMMER_SINGLE/` | Tap the same button 10 times, short and quick. | Medium |
| `LONG_HOLD_SUSTAINED/` | Hold one button for 3 seconds. | Medium |
| `MULTI_HOLD/` | Hold two or more buttons (not all) for 3 seconds. | Medium |
| `ASCENDING_SWEEP/` | Click every button once, first to last, without pausing. | Hard |
| `DESCENDING_SWEEP/` | Click every button once, last to first. | Hard |
| `TEAM_EFFORT/` | Click every button at the same moment. | Hard |
| `ALL_BUTTONS_HELD/` | Hold every button for 5 seconds. | Hard |
| `SOS_MORSE/` | One button: three short taps, three half-second holds, three short taps, in one steady rhythm. | Very hard |

When an egg starts, the buttons are ignored for 3 seconds. The secret button is the exception.

## Folder Structure

Each pattern has its own folder named after the pattern:

```
/audio/easter-egg/
  SECRET_BUTTON/
    variant-01.wav
    variant-02.wav
  ASCENDING_SWEEP/
    ascending-notes.wav
  SOS_MORSE/
    sos-response.wav
  HAMMER_SINGLE/
    woodpecker.wav
  TEAM_EFFORT/
    chorus.wav
  LONG_HOLD_SUSTAINED/
    meditation.wav
  MULTI_HOLD/
    duet.wav
  ALL_BUTTONS_HELD/
    crescendo.wav
  CHAOS_BURST/
    stampede.wav
  DESCENDING_SWEEP/
    descending-notes.wav
  FAST_CLICK_PAIR/
    duet.wav
  SHRUG/
    shrug.wav
  MULTI_CLICK/
    conversation.wav
```

## Variant Looping

If an easter egg folder contains multiple `.wav` files:
- First trigger plays `variant-01.wav` (or first file alphabetically)
- Second trigger plays `variant-02.wav` (or next file)
- Loops back to `variant-01.wav` when all are played
- No reset on silence. Power loss starts every pattern at the first file again
- A folder inside a pattern, such as `SECRET_BUTTON/new-year/`, plays only at the hours in its `config.json`. See the [SD card guide](../../README.md#clips-for-certain-times)

## Content Notes

- Any length works. The buttons are ignored for the first 3 seconds only, after that a press ends the clip
- Content should reflect the behavior being observed
- Can be humorous, mysterious, or thematically relevant
- Consider the "nature observation" framing: visitors unknowingly become part of the wildlife being documented

## Example Narrations

**Secret Button:** "Shhh... you found the hidden frequency."

**Ascending Sweep:** "One by one, they make their appearance..."

**SOS Morse:** "The signal has been received."

**Hammer Single:** "Relentless. Determined. Or just impatient?"

**Team Effort:** "And suddenly, everyone arrived at once." *(or if alone)* "...or just one enthusiast, going all-in."

**Long Hold:** "And now, we wait. Patience is a virtue."

**Multi-Hold:** "A moment of synchronization. Rare and beautiful."

**All Buttons Held:** "FULL COMMITMENT."

**Chaos Burst:** "The herd has arrived."

## Technical Notes for Operators

- Easter egg folders are detected at boot if they exist
- Folder names must match the table exactly. A new pattern needs a firmware change
- The system will automatically cycle through variants on repeated triggers
- If a folder is missing, that pattern is silently ignored (no error). `SHRUG/` is the exception, see the table
- Each pattern can have 1-256 variant files

Exact matching rules: [docs/easter-eggs.md](../../../docs/easter-eggs.md).
