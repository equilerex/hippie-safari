# 🎵 Hippy Safari — Audio File Preparation Guide

This guide is for the sound designer/editor preparing audio content for the Hippy Safari installation. 

Please follow these specifications exactly. The ESP32 micro-controller has tight memory and CPU constraints and **will crash or fail to play** files that do not match the required format.

---

## 📋 Audio Format Specifications (CRITICAL)

All audio files—both normal tracks and easter eggs—must be exported with the following settings:

| Parameter | Requirement | Notes |
| :--- | :--- | :--- |
| **Format** | **WAV (PCM)** | Must be uncompressed PCM WAV. (Do not use MP3, AAC, or compressed WAV). |
| **Bit Depth** | **16-bit** | Do not use 24-bit or 32-bit (they will fail to play). |
| **Sample Rate** | **22050 Hz** | Must be exactly **22050 Hz**. Lower rates will play too fast; higher rates (like 44100 Hz or 48000 Hz) will stutter or overflow the ESP32's buffer. |
| **Channels** | **Mono** (recommended) or **Stereo** | Mono is highly recommended to save SD card bandwidth and ESP32 RAM. |

---

## 🛠️ How to Export / Convert Files

### Using Audacity (Free)
1. Open your audio file in Audacity.
2. In the bottom-left corner, set the **Project Rate (Hz)** to `22050`.
3. If the file is stereo, you can optionally convert to mono by going to **Tracks > Mix > Mix Stereo Down to Mono** (saves space).
4. Go to **File > Export > Export as WAV**.
5. Set **Encoding** to `Signed 16-bit PCM`.
6. Save the file directly to the correct SD card folder.

### Using FFmpeg (Command Line)
To convert any file to the correct format:
```bash
ffmpeg -i input.mp3 -acodec pcm_s16le -ac 1 -ar 22050 output.wav
```

---

## 📁 SD Card Folder Structure

The SD card must have two main directories under `/audio/`:
1. `/audio/types/` (for normal button playbacks)
2. `/audio/easter-egg/` (for hidden pattern playbacks)

---

## 🟢 1. Normal Content (`/audio/types/`)

Normal playbacks are triggered when visitors press one of the physical installation buttons.

### Directory Mapping
Each button corresponds to a numbered folder under `/audio/types/` (ordered alphabetically by folder name):
* Button 1 maps to the first folder (e.g., `01_intro/`)
* Button 2 maps to the second folder (e.g., `02_plain-clothes/`)
* Button 3 maps to the third folder (e.g., `03_groups/`)

### File Cycling (Variants)
Within each type folder, place one or more `.wav` files (e.g., `track1.wav`, `track2.wav`, `track3.wav`).
* When a visitor presses Button 1, it plays the first file.
* The next press of Button 1 plays the next file alphabetically, even if other buttons were pressed or the clip finished in between.
* Once it reaches the last file, it wraps back to the first. Power loss starts every button at the first file again.

---

## 🟡 2. Easter Eggs (`/audio/easter-egg/`)

Easter eggs are hidden audio clips triggered by specific interaction patterns on the buttons.

### Creating Easter Eggs
To enable an easter egg, create a folder under `/audio/easter-egg/` named exactly after the pattern (see table below), and place your `.wav` files inside it.

A gesture is a run of presses. It ends when nothing is held and 300 ms pass. The whole run must match, so pause before trying one.

| Folder Name | Trigger Pattern | Suggested Content |
| :--- | :--- | :--- |
| **`SECRET_BUTTON`** | Press the hidden button (P7). | "You found the hidden frequency..." |
| **`ASCENDING_SWEEP`** | Click every button once, first to last. | Rising narration or sound effect. |
| **`DESCENDING_SWEEP`** | Click every button once, last to first. | Falling version of the above. |
| **`SOS_MORSE`** | One button: 3 quick, 3 long, 3 quick, without stopping. | Distress signals, radio static, animal alerts. |
| **`HAMMER_SINGLE`** | 10 quick taps on the same button. | Woodpecker sounds, comments about impatience. |
| **`TEAM_EFFORT`** | Click all buttons at the same moment. | Chorus of animal calls. |
| **`FAST_CLICK_PAIR`** | Click 2 buttons at the same moment, then stop. | Short duet. |
| **`MULTI_CLICK`** | 4 to 11 quick clicks on 2 or more buttons, then stop. | Call and response between species. |
| **`CHAOS_BURST`** | 12 or more presses on 2 or more buttons without stopping. | Stampede, chaotic sounds. |
| **`LONG_HOLD_SUSTAINED`** | Hold one button for 3 seconds. | Breathing, drones, comments on patience. |
| **`MULTI_HOLD`** | Hold 2 or more buttons (not all) for 3 seconds. | Duets, overlapping voices. |
| **`ALL_BUTTONS_HELD`** | Hold all buttons for 5 seconds. | Crescendo or climax. |

After an egg starts, all buttons are ignored for 3 seconds.

### Tuning
Timing lives in `safari-conf.json` in the SD card root. A missing key keeps the firmware default.

| Key | Default | Meaning |
| :--- | :--- | :--- |
| `gestureGapMs` | 300 | Quiet time that ends a gesture |
| `eggLockoutMs` | 3000 | Input ignored after an egg starts |
| `sosDotMaxMs` | 250 | Longest quick tap (SOS and hammer) |
| `sosDashMinMs` / `sosDashMaxMs` | 350 / 1500 | Hold range of a long SOS symbol |
| `multiClickMaxHoldMs` | 400 | A longer press breaks `MULTI_CLICK` |
| `hammerTapThreshold` | 10 | Taps for `HAMMER_SINGLE` |
| `chaosBurstThreshold` | 12 | Presses for `CHAOS_BURST` |

### Variant Looping
If an easter egg folder contains multiple files (e.g., `01.wav`, `02.wav`), the system cycles through them on successive triggers. Same as normal buttons: no reset on silence, only power loss starts it at the first file again.

---

## 🔵 3. Testing Playback Modes (Debugging)

To verify content layouts, mode switches, and variant cycles in real-time without waiting for specific hours of the day, you can configure a test window inside your mode's `config.json` file:

```json
{
  "priority": 999,
  "timeWindows": [
    {
      "days": ["test"],
      "startTime": "00:00",
      "endTime": "23:59",
      "priority": 999
    }
  ]
}
```

Setting `"days": ["test"]` (or `"test_odd"`) forces the time window to match **only during odd/uneven minutes** of the RTC clock (e.g., 14:01, 14:03). This automatically switches the system back to `"default"` mode during even minutes (e.g., 14:02, 14:04) and triggers the custom mode during odd minutes, letting you verify folder transitions simply by waiting for the calendar minute to change.
