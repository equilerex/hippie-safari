# SD card guide

How to prepare the card: audio format, folders, time-based clips and tuning. No programming needed.

## Quick start

1. Format the card as FAT32.
2. Copy `safari-conf.json` and the whole `logs/` folder from here to the card root. The dashboard needs every file in it.
3. Add your clips in the layout below.
4. Put the card in and power on. The first start after a change plays the old list for some seconds, then the box finds the change and restarts once by itself.

The box writes its own `clip-list.txt` to the card root to start faster. Leave it alone. Deleting it is safe, the next start then takes about 15 s.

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
├── splashes.txt                texts on the waiting screen, optional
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

## The Melting Point 2026 card

What the current card plays, with 592 clips. The clips are not in the repository.

| Button | Folder | Also has |
|---|---|---|
| 1 | `01_intro` | `new-year`, `borderland-fridays` |
| 2 | `02_plainClothes` | `evening`, `steve` |
| 3 | `03_peacocks` | `evening`, `god` |
| 4 | `04_groups` | `evening`, `new-years-eve` |
| 5 | `05_naturalists` | `evening`, `new-years-eve`, `new-year` |
| 6 | `06_silly_absurd` | `evening`, `new-year` |
| 7 | `07_animals` | `evening`, `new-years-eve`, `glados` |
| 8 | `08_nocturnal` | `evening`, `new-years-eve`, `new-year` |
| 9 | `09_naughty` | `evening`, `new-years-eve`, `new-year` |
| 10 | `10_costume_party` | `evening`, `new-years-eve`, `new-year` |
| Hidden | `easter-egg/SECRET_BUTTON` | `night`, `new-years-eve`, `new-year-first`, `new-year` |

| Folder | Open | Plays |
|---|---|---|
| `default` | Always | The normal clips |
| `evening` | Every night, 23:00 to 05:59 | Other voices, before the normal clips |
| `SECRET_BUTTON/night` | Every night, 01:00 to 07:00 | After the normal secret clips |
| `new-years-eve` | 31 December, all day | Before the normal clips |
| `new-year` | 1 to 3 January | Before the normal clips. On button 1 instead of them |
| `steve`, `god`, `glados` | 1 to 3 January | That voice alone on its button |
| `SECRET_BUTTON/new-year-first` | 1 to 3 January | Before the normal secret clips |
| `SECRET_BUTTON/new-year` | 1 to 3 January | After the normal secret clips. Holds the normal clips of buttons 2, 3 and 7 while a voice has them |
| `borderland-fridays` | Fridays 07:00 to Saturday 06:00, July and August 2027 | Instead of the normal intros |

All of this follows the clock of the box. The dashboard shows it under **Settings** and sets it from your phone. For another year, change the dates in each `config.json`.

## Easter eggs

Make a folder in `easter-egg/` with the exact pattern name and put clips in it. The [easter egg guide](audio/easter-egg/README.md) lists all thirteen and how to trigger them.

Timed folders work here too: `easter-egg/SECRET_BUTTON/new-year/` with clips and a `config.json`. The normal clips stay directly in `SECRET_BUTTON/`.

## Change the card over Wi-Fi

Join the `hippySafari` Wi-Fi and open `http://192.168.4.1/files` in your normal browser, or tap **Change the files on the card** under Settings on the dashboard. It needs the password that was set when the firmware was built.

- **Files**: play, upload, download, rename, move and delete. MP3, M4A and other sound files are converted before they are sent.
- **Texts**: what passes on the screen while the box waits. Add, change and remove, no restart needed. Those under the heading Maintenance show while files are copied.
- **Schedule**: when timed folders play, with ready-made choices such as every night or New Year.
- **Telemetry**: download, delete, or remove single visits, such as your own tests.

Deleted and replaced files go to the trash. New clips and times play after a restart, the page has a button for it. One clip takes some seconds to send. For a whole card, use a computer.

What you change here is only on the card in the box. `card-changes.txt` on the card lists it.

## Tuning

`safari-conf.json` sets the volume, the talking speed and the button and gesture timings. A missing key or file keeps the built-in default.

The dashboard and the welcome page change volume and speed too and write them here. So does the box itself: hold the secret button for 3 seconds, then button 1 is quieter, 2 louder, 3 slower and 4 faster. If this file has a mistake in it, the box plays at 80 % and leaves the file as it is.

| Key | Default | Meaning |
|---|---|---|
| `volumePercent` | 80 | Volume, 15 to 100. Anything else counts as 80 |
| `speedPercent` | 100 | Talking speed, 100 to 200. Mono clips only. Anything else counts as 100 |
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

The box writes one file per day, `logs/YYYY-MM-DD.json`. Two ways to see them:

- **On the spot:** join the `hippySafari` Wi-Fi, no password. A welcome page with a button to the dashboard opens. If it does not, open `http://192.168.4.1`.
- **On a computer:** open `logs/index.html` from the card and pick the log files.

The dashboard opens with the period of the event, 28 December 2026 12:00 to the end of 3 January 2027, so earlier tests are left out. **Period** at the top shows everything or your own dates. For another event, add a line to `EVENTS` in `logs/index.html`. Lines written without a clock are in every period: delete `unsynced.json` before an event. Keep `index.html`, `highcharts.js`, `heatmap.js`, `camp.webp` and `keymap.json`.
