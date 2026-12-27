# SD card guide

How to prepare the card: audio format, folders, time-based clips and tuning. No programming needed.

## Quick start

1. Format the card as FAT32.
2. Copy `safari-conf.json` and the `logs/` folder from here to the card root.
3. Add your clips in the layout below.
4. Put the card in and power on. Content is read at boot, so restart after every change.

## Audio format

> [!WARNING]
> The box fails, stutters or plays at the wrong speed with any other format.

| Setting | Value |
|---|---|
| Format | WAV, uncompressed PCM |
| Bit depth | 16-bit |
| Sample rate | 22050 Hz |
| Channels | Mono (stereo works, but uses twice the bandwidth) |

```bash
ffmpeg -i input.mp3 -acodec pcm_s16le -ac 1 -ar 22050 output.wav
```

In Audacity: set the project rate to `22050`, then export as WAV with `Signed 16-bit PCM`.

## Layout

```text
/
├── safari-conf.json            timings, optional
├── logs/                       dashboard and log files
└── audio/
    ├── types/
    │   ├── 01_intro/           button 1
    │   │   └── default/
    │   │       ├── 01.wav
    │   │       └── 02.wav
    │   └── 02_plain-clothes/   button 2
    │       ├── default/
    │       │   └── hippie.wav
    │       └── friday/
    │           ├── config.json
    │           └── raver.wav
    └── easter-egg/
        └── SECRET_BUTTON/
            └── found-it.wav
```

- Each folder in `types/` is one button. Buttons follow alphabetical order, so number the folders.
- **Clips go in a mode folder such as `default/`.** Files directly inside `01_intro/` are ignored.
- Clips play in alphabetical order, one per press, then start over.

## Clips for certain times

Add a folder next to `default/` with clips and a `config.json`. While it is active, its clips **replace** `default/` for that button, or are added to it with `"prepend": true` (in front) or `"append": true` (at the end). Any folder name works. Each button that should change needs its own copy.

**Every Friday:**

```json
{
  "priority": 1,
  "timeWindows": [
    { "days": ["friday"], "startTime": "00:00", "endTime": "23:59" }
  ]
}
```

**Every night:**

```json
{ "priority": 2, "startTime": "22:00", "endTime": "06:00" }
```

**One event:**

```json
{
  "priority": 10,
  "timeWindows": [
    { "startDateTime": "2027-07-01T12:00:00Z", "endDateTime": "2027-07-04T18:00:00Z" }
  ]
}
```

**New Year, before the normal clips:**

`"prepend": true` plays the folder's clips first and `default/` after them, instead of replacing `default/`. Save this as `new-year/config.json` in each button folder that has New Year clips:

```json
{
  "prepend": true,
  "timeWindows": [
    { "startDateTime": "2027-01-01T00:00:00Z", "endDateTime": "2027-01-02T23:59:59Z" }
  ]
}
```

- When the window opens, its clips play first. Then the normal clips go on where they were left.
- Several adding folders can be open at once. All of them play, the higher `priority` first.
- An open replacing folder, such as Friday, plays alone. Adding folders of that button are ignored until it closes.
- For the next year, change the dates or add a second window to the list.

**Rules for all of them:**

- If several replacing folders are active, the highest `priority` plays.
- Write local time, also in the dates ending in `Z`.
- Clips change on the next press after the window opens or closes.
- A window with `days` that passes midnight has a catch. See [Time windows](../docs/behavior.md#time-windows).

> [!TIP]
> To hear a folder without waiting for its date, use `"days": ["test"]` with `00:00` to `23:59` and `"priority": 999`. It is active in odd minutes only, so you can compare both states within two minutes.

## Easter eggs

Make a folder in `easter-egg/` with the exact pattern name and put clips in it. The [easter egg guide](audio/easter-egg/README.md) lists all twelve and how to trigger them.

Timed folders work here too: `easter-egg/SECRET_BUTTON/new-year/` with clips and a `config.json`. The normal clips stay directly in `SECRET_BUTTON/`.

## Tuning

`safari-conf.json` sets button and gesture timings. A missing key or file keeps the built-in default.

| Key | Default | Meaning |
|---|---|---|
| `buttonDebounceMs` | 50 | Ignore contact noise shorter than this |
| `buttonClickMaxHoldMs` | 1000 | Longest hold that still plays a clip |
| `gestureGapMs` | 300 | Quiet time that ends a gesture |
| `eggLockoutMs` | 3000 | Buttons ignored after an egg starts |
| `sosDotMaxMs` | 250 | Longest quick tap (SOS and hammer) |
| `sosDashMinMs`, `sosDashMaxMs` | 350, 1500 | Hold range of a long SOS symbol |
| `multiClickMaxHoldMs` | 400 | A longer press breaks `MULTI_CLICK` |
| `sweepMinStepGapMs` | 30 | Shortest gap between sweep presses |
| `teamEffortWindowMs`, `fastClickPairWindowMs` | 150 | How close together "at the same moment" is |
| `longHoldMs`, `multiHoldMs` | 3000 | Hold time for those eggs |
| `allButtonsHeldMs` | 5000 | Hold time for `ALL_BUTTONS_HELD` |
| `multiHoldJoinWindowMs`, `allButtonsJoinWindowMs` | 1000 | How far apart buttons may join a hold |
| `hammerTapThreshold` | 10 | Taps for `HAMMER_SINGLE` |
| `multiClickThreshold` | 4 | Presses for `MULTI_CLICK` |
| `chaosBurstThreshold` | 12 | Presses for `CHAOS_BURST` |

## Logs and dashboard

The box writes `logs/YYYY-MM-DD.json`. Join its Wi-Fi network and open the address it prints at boot, or open `logs/index.html` on a computer and pick the log files.
