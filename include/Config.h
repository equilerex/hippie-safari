#ifndef CONFIG_H
#define CONFIG_H

#include <Arduino.h>
#include <cstdint>
#include <ctime>
#include <vector>
#include <map>
#include <string>

// ============================================================================
// GPIO PIN MAPPING (ESP32-A1S AudioKit V2.2)
// ============================================================================

// Audio codec (ES8388 / I2S). Reference only: the audio driver sets these from
// its AudioKitEs8388V1 board profile.
constexpr uint8_t PIN_I2S_BCLK = 27;
constexpr uint8_t PIN_I2S_LRCK = 25;
constexpr uint8_t PIN_I2S_DOUT = 26;
constexpr uint8_t PIN_I2S_DIN = 35;
constexpr uint8_t PIN_I2S_MCLK = 0;

// I2C (codec config — internal, managed by audio lib)
constexpr uint8_t PIN_I2C_SDA = 33;
constexpr uint8_t PIN_I2C_SCL = 32;

// External I2C bus (RTC, PCF8574). The OLED has its own bit-banged bus on GPIO5/22.
constexpr uint8_t PIN_EXT_I2C_SDA = 18;
constexpr uint8_t PIN_EXT_I2C_SCL = 23;

// SD card (manual SPI control)
constexpr uint8_t PIN_SD_CS = 13;
constexpr uint8_t PIN_SD_MISO = 2;
constexpr uint8_t PIN_SD_MOSI = 15;
constexpr uint8_t PIN_SD_SCK = 14;
constexpr uint32_t SD_FREQUENCY_HZ = 1000000;  // Faster did not work on this board

// Amplifier enable
constexpr uint8_t PIN_AMP_ENABLE = 21;
constexpr bool AMP_ENABLED_STATE = HIGH;
// Off between clips, or the speaker plays the electrical noise of the board. The wait lets
// the end of a clip play out and keeps the amplifier on while people press quickly.
constexpr uint32_t AMP_OFF_AFTER_MS = 1500;

// User buttons — 3 identical PCF8574 GPIO expanders on the external I2C bus,
// distinguished by A0-A2 address jumpers. Each provides 8 ports (P0-P7),
// active-low (button pulls to GND). All three chips' open-drain INT pins are
// wired together onto the same GPIO19 line (see attachInterrupt in
// SystemManagerImpl.cpp) — any chip's changed input pulls the shared line low.
constexpr uint8_t PCF8574_ADDRESSES[] = {0x20, 0x24, 0x26};
constexpr uint8_t NUM_PCF8574_CHIPS = 3;
constexpr uint8_t PCF8574_PORTS = 8;

// Hidden easter egg button — physically chip 0 (addr 0x20), port P7
constexpr uint8_t EASTER_EGG_CHIP = 0;
constexpr uint8_t EASTER_EGG_PORT = 7;

// Logical button-type capacity: every port across all chips except the one
// physically reserved for the secret button above.
// NUM_BUTTON_TYPES determined at runtime from content discovery
constexpr uint8_t MAX_BUTTON_TYPES = (NUM_PCF8574_CHIPS * PCF8574_PORTS) - 1;  // 23
extern uint8_t NUM_BUTTON_TYPES;                    // Set at runtime after content discovery
extern uint8_t BUTTON_CHIP_INDEX[MAX_BUTTON_TYPES]; // Which PCF8574 chip (0..NUM_PCF8574_CHIPS-1) for type i
extern uint8_t BUTTON_PORT_INDEX[MAX_BUTTON_TYPES]; // Which port (0-7) on that chip for type i

// Logical button index fed to EasterEggDetector for the secret button.
// Deliberately outside the 0..MAX_BUTTON_TYPES-1 range used by real content
// buttons so it can never collide with (or be mistaken for) a real button's
// index — MAX_BUTTON_TYPES now spans multiple chips, so a small sentinel like
// the old value of 7 would otherwise land on a legitimate button.
constexpr uint8_t PIN_EASTER_EGG = 0xFF;

// ============================================================================
// EASTER EGG PATTERNS
// ============================================================================

enum class EasterEggPattern : uint8_t
{
  NONE = 0,
  SECRET_BUTTON = 1,       // Press hidden P7 button
  ASCENDING_SWEEP = 2,     // Press buttons 0→1→2→...→N in order
  SOS_MORSE = 3,           // Morse code: tap-tap-tap, pause, tap-hold-tap-hold-tap-hold, pause, tap-tap-tap
  HAMMER_SINGLE = 4,       // 10 quick taps on one button
  TEAM_EFFORT = 5,         // All N buttons pressed within 150ms
  FAST_CLICK_PAIR = 6,     // 2 buttons pressed within 150ms
  LONG_HOLD_SUSTAINED = 7, // Hold one button 3+ sec
  MULTI_HOLD = 8,          // Hold 2+ buttons simultaneously for 3+ sec
  ALL_BUTTONS_HELD = 9,    // Hold all N buttons for 5+ sec
  CHAOS_BURST = 10,        // 12+ presses on 2+ buttons in one gesture
  MULTI_CLICK = 11,        // 4..11 presses on 2+ buttons in one gesture
  DESCENDING_SWEEP = 12,   // Press buttons N-1..0 in order
  SHRUG = 13               // The first and the last button pressed within 150ms
};

// Size for arrays indexed by (uint8_t)EasterEggPattern, NONE included.
// Must stay last enum value + 1.
constexpr uint8_t EASTER_EGG_PATTERN_COUNT = 14;
static_assert((uint8_t)EasterEggPattern::SHRUG + 1 == EASTER_EGG_PATTERN_COUNT,
              "EASTER_EGG_PATTERN_COUNT out of sync with EasterEggPattern");

// ============================================================================
// RUNTIME TUNING (timings for button + easter egg detection)
// ============================================================================
// All values below have compiled-in defaults, but can be overridden at boot
// by /safari-conf.json on the SD card root (see RuntimeTuning::loadFromSD).
// Lets timing be tuned on-device without a rebuild/reflash.
constexpr uint8_t DEFAULT_VOLUME_PERCENT = 80;
constexpr uint8_t MIN_VOLUME_PERCENT = 15;  // Never mute: the box would look broken
constexpr uint8_t MAX_VOLUME_PERCENT = 100;
constexpr uint8_t DEFAULT_SPEED_PERCENT = 100;
constexpr uint8_t MAX_SPEED_PERCENT = 200;  // The card delivers 116 KB/s. 200 needs 88, 250 would need 110

// One step of a button while the settings are open. Speed as on the slider of the dashboard
constexpr uint8_t VOLUME_STEP_PERCENT = 5;
constexpr uint8_t SPEED_STEP_PERCENT = 10;

struct BoxSettings {
  uint8_t volumePercent = DEFAULT_VOLUME_PERCENT;
  uint8_t speedPercent = DEFAULT_SPEED_PERCENT;
};

struct RuntimeTuning {
  // The dashboard changes these two and saves them to the card
  uint8_t volumePercent = DEFAULT_VOLUME_PERCENT;
  uint8_t speedPercent = DEFAULT_SPEED_PERCENT;

  // --- Button-level timings (ButtonManagerImpl) ---
  uint32_t buttonDebounceMs = 50;         // Min time between raw state changes to count as new
  uint32_t buttonClickMaxHoldMs = 1000;   // Release counts as a "click" only if held <= this

  // --- Easter egg gestures (EasterEggDetectorImpl). A gesture is a run of presses
  // that ends when nothing is held for gestureGapMs. ---
  uint32_t gestureGapMs = 300;            // Quiet time after the last release that ends a gesture
  uint32_t eggLockoutMs = 3000;           // All input ignored after an egg starts
  uint32_t sosDotMaxMs = 250;             // SOS dot / hammer tap: hold <= this
  uint32_t sosDashMinMs = 350;            // SOS dash: hold in [min, max]
  uint32_t sosDashMaxMs = 1500;
  uint32_t multiClickMaxHoldMs = 400;     // A longer press breaks MULTI_CLICK

  // --- Easter egg: per-pattern ---
  uint32_t sweepMinStepGapMs = 30;        // Sweeps: min gap between presses (rules out chords)
  uint8_t  hammerTapThreshold = 10;       // HAMMER_SINGLE: taps required
  uint32_t teamEffortWindowMs = 150;      // TEAM_EFFORT: max spread between all presses
  uint32_t fastClickPairWindowMs = 150;   // FAST_CLICK_PAIR, SHRUG: max spread between the 2 presses
  uint32_t longHoldMs = 3000;             // LONG_HOLD_SUSTAINED: min hold duration
  uint32_t multiHoldMs = 3000;            // MULTI_HOLD: min simultaneous hold duration
  uint32_t multiHoldJoinWindowMs = 1000;  // MULTI_HOLD: max spread between buttons joining the hold
  uint32_t allButtonsHeldMs = 5000;       // ALL_BUTTONS_HELD: min hold duration
  uint32_t allButtonsJoinWindowMs = 1000; // ALL_BUTTONS_HELD: max spread between buttons joining
  uint8_t  chaosBurstThreshold = 12;      // CHAOS_BURST: presses required
  uint8_t  multiClickThreshold = 4;       // MULTI_CLICK: presses required

  // Apply overrides from a safari-conf.json document. Returns false (and
  // changes nothing) if it does not parse. Missing keys keep their values.
  bool loadFromJson(const char *json);

  // Load overrides from /safari-conf.json on the SD root, if present.
  // Missing file or missing keys silently keep the compiled-in defaults.
  void loadFromSD();

  // The document with this volume and speed, everything else kept. Empty if it does not parse.
  std::string withDashboardSettings(const char *json) const;

  // Writes volume and speed to /safari-conf.json. Board only.
  bool saveDashboardSettings() const;
};

// Global tuning instance — populated with defaults at startup, optionally
// overridden by RuntimeTuning::loadFromSD() during system init.
extern RuntimeTuning g_tuning;

// Easter egg pattern name strings
inline const char *getEasterEggPatternName(EasterEggPattern pattern)
{
  switch (pattern)
  {
  case EasterEggPattern::SECRET_BUTTON:
    return "SECRET_BUTTON";
  case EasterEggPattern::ASCENDING_SWEEP:
    return "ASCENDING_SWEEP";
  case EasterEggPattern::SOS_MORSE:
    return "SOS_MORSE";
  case EasterEggPattern::HAMMER_SINGLE:
    return "HAMMER_SINGLE";
  case EasterEggPattern::TEAM_EFFORT:
    return "TEAM_EFFORT";
  case EasterEggPattern::FAST_CLICK_PAIR:
    return "FAST_CLICK_PAIR";
  case EasterEggPattern::LONG_HOLD_SUSTAINED:
    return "LONG_HOLD_SUSTAINED";
  case EasterEggPattern::MULTI_HOLD:
    return "MULTI_HOLD";
  case EasterEggPattern::ALL_BUTTONS_HELD:
    return "ALL_BUTTONS_HELD";
  case EasterEggPattern::CHAOS_BURST:
    return "CHAOS_BURST";
  case EasterEggPattern::MULTI_CLICK:
    return "MULTI_CLICK";
  case EasterEggPattern::DESCENDING_SWEEP:
    return "DESCENDING_SWEEP";
  case EasterEggPattern::SHRUG:
    return "SHRUG";
  default:
    return "UNKNOWN";
  }
}

// For the visitor, on the screen. The names above are for folders and logs.
inline const char *getEasterEggTitle(EasterEggPattern pattern)
{
  switch (pattern)
  {
  case EasterEggPattern::SECRET_BUTTON:
    return "Secret button";
  case EasterEggPattern::ASCENDING_SWEEP:
    return "Sweep up";
  case EasterEggPattern::DESCENDING_SWEEP:
    return "Sweep down";
  case EasterEggPattern::SOS_MORSE:
    return "SOS in Morse";
  case EasterEggPattern::HAMMER_SINGLE:
    return "Hammering";
  case EasterEggPattern::TEAM_EFFORT:
    return "Team effort";
  case EasterEggPattern::FAST_CLICK_PAIR:
    return "Two at once";
  case EasterEggPattern::SHRUG:
    return "Shrug";
  case EasterEggPattern::LONG_HOLD_SUSTAINED:
    return "Long hold";
  case EasterEggPattern::MULTI_HOLD:
    return "Holding hands";
  case EasterEggPattern::ALL_BUTTONS_HELD:
    return "All hands on";
  case EasterEggPattern::CHAOS_BURST:
    return "Chaos";
  case EasterEggPattern::MULTI_CLICK:
    return "Button mashing";
  default:
    return "Mystery";
  }
}

// Parse "YYYY-MM-DDTHH:MM:SSZ" into Unix epoch (UTC). Returns 0 on parse failure.
inline time_t parseIso8601Utc(const char *str)
{
  int y, mo, d, h, mi, sec;
  if (sscanf(str, "%d-%d-%dT%d:%d:%dZ", &y, &mo, &d, &h, &mi, &sec) != 6)
  {
    return 0;
  }
  // Days-since-epoch via civil_from_days (Howard Hinnant algorithm) - avoids
  // timegm()/mktime() dependence on libc TZ handling.
  int a = (14 - mo) / 12;
  int yy = y + 4800 - a;
  int mm = mo + 12 * a - 3;
  long jdn = d + (153 * mm + 2) / 5 + 365L * yy + yy / 4 - yy / 100 + yy / 400 - 32045;
  const long jdnEpoch = 2440588; // Julian day number for 1970-01-01
  long days = jdn - jdnEpoch;
  return (time_t)(days * 86400L + h * 3600 + mi * 60 + sec);
}

// ============================================================================
// FILE PATHS & STORAGE
// ============================================================================

// Root audio path on SD
constexpr const char *PATH_AUDIO_ROOT = "/audio";
constexpr const char *PATH_TYPES_ROOT = "/audio/types";
constexpr const char *PATH_EASTER_EGG = "/audio/easter-egg";
constexpr const char *PATH_LOGS_ROOT = "/logs";
constexpr const char *PATH_CLIP_LIST = "/clip-list.txt";  // Written after a scan of the card, see ClipList.h

// Config file for each type (relative to /audio/types/{type}/)
constexpr const char *CONFIG_FILENAME = "config.json";

// ============================================================================
// TIME WINDOWS & MODE CONFIG
// ============================================================================

enum class TimeWindowType
{
  ABSOLUTE_EVENT, // startDateTime + endDateTime (highest priority)
  DAY_SPECIFIC,   // days[] + startTime + endTime (medium priority)
  DAILY_RECURRING // startTime + endTime (lowest priority)
};

struct TimeWindow
{
  TimeWindowType type;

  // For ABSOLUTE_EVENT
  time_t absoluteStartTime = 0;
  time_t absoluteEndTime = 0;

  // For DAY_SPECIFIC and DAILY_RECURRING
  uint8_t startHour = 0;
  uint8_t startMin = 0;
  uint8_t endHour = 0;
  uint8_t endMin = 0;

  // For DAY_SPECIFIC only (bitmask: bit 0=Monday, ..., bit 6=Sunday)
  uint8_t dayMask = 0;

  int priority = 0; // For tie-breaking when multiple windows match
};

struct ModeConfig
{
  std::string modeName;
  std::vector<TimeWindow> timeWindows; // Multiple windows with priorities
  bool prepend = false;                // Add to the default clips instead of replacing them
  bool append = false;                 // With prepend: play after the default clips, not before
};

// ============================================================================
// CONTENT STRUCTURES
// ============================================================================

struct TypeContent
{
  uint8_t typeIndex;                 // 0..NUM_BUTTON_TYPES-1
  std::string folderName;            // e.g. "type_0_intro"
  std::vector<std::string> variants; // List of .wav files discovered
  ModeConfig defaultMode;            // Always-active mode (no config needed)
  std::vector<ModeConfig> modes;     // Type-specific modes with time windows
};

// ============================================================================
// PLAYBACK STATE
// ============================================================================

struct PlaybackState
{
  uint8_t currentTypeIndex = 0xFF; // Current type (0xFF = none)
  uint8_t currentVariantIndex = 0; // Variant index within type
  bool isPlaying = false;
  uint32_t playStartTimeMs = 0;   // When current clip started
  time_t lastInteractionTime = 0; // Last button press timestamp
  uint8_t currentModeIndex = 0;   // Current active mode
};

// ============================================================================
// EVENT LOGGING
// ============================================================================

// Ids are written to SD logs and read by the dashboard: never renumber or reuse.
// Retired: 0 TYPE_SELECTED, 1 VARIANT_CHANGED, 10 PLAYBACK_SESSION.
// Reserved for a presence sensor, not built: 17 PRESENCE_STARTED, 18 PRESENCE_ENDED.
enum class EventType : uint8_t
{
  PLAYBACK_STARTED = 2,
  PLAYBACK_ENDED = 3,
  MODE_CHANGED = 4,
  SD_ERROR = 5,
  SD_RECOVERED = 6,
  CONFIG_ERROR = 7,
  STANDBY_ENTERED = 8,
  STANDBY_EXITED = 9,
  EASTER_EGG_TRIGGERED = 11,
  EASTER_EGG_ENDED = 12,
  BUTTON_RELEASED = 13, // Every press, including egg and lockout presses
  FALLBACK_USED = 14,   // Mode had no matching variants; fell back to "default/" variants
  BOOT = 15,
  HEARTBEAT = 16,       // Hourly. A gap in heartbeats means logging was down.
  SPEED_CHANGED = 19,   // Somebody moved the talking speed
  VOLUME_CHANGED = 20
};

// How a clip or egg stopped ("end" field)
enum class EndReason : uint8_t
{
  DONE = 0,  // Played to the end
  CLICK = 1, // Cut off by a button click
  EGG = 2,   // Cut off by an easter egg
  ERROR = 3  // Playback failed or the system went to standby
};

inline const char *getEndReasonName(EndReason reason)
{
  switch (reason)
  {
  case EndReason::DONE:
    return "done";
  case EndReason::CLICK:
    return "click";
  case EndReason::EGG:
    return "egg";
  default:
    return "error";
  }
}

// What completed the egg gesture ("at" field)
enum class EggMoment : uint8_t
{
  PRESS = 0,
  RELEASE = 1,
  SETTLE = 2,
  HOLD = 3
};

inline const char *getEggMomentName(EggMoment moment)
{
  switch (moment)
  {
  case EggMoment::PRESS:
    return "press";
  case EggMoment::RELEASE:
    return "release";
  case EggMoment::SETTLE:
    return "settle";
  default:
    return "hold";
  }
}

// ============================================================================
// EASTER EGG STATE
// ============================================================================

struct EasterEggState
{
  uint8_t patternLoopIndex[EASTER_EGG_PATTERN_COUNT] = {0}; // Per-pattern index in the clips that play now, indexed by (uint8_t)EasterEggPattern. Reset when the egg's mode changes.
  uint32_t patternModes[EASTER_EGG_PATTERN_COUNT] = {0};    // ModeSelectionResult::openModes at the last trigger
};

// ============================================================================
// CONSTANTS
// ============================================================================

constexpr uint32_t SD_RETRY_INTERVAL_MS = 5000;        // Retry SD mount every 5s
constexpr uint32_t HEARTBEAT_INTERVAL_MS = 3600000;    // Hourly HEARTBEAT log event
constexpr uint32_t LOG_REENABLE_MS = 60000;              // After repeated write failures, try again this often
constexpr uint32_t LOG_STALE_MS = 600000;              // Events pending this long without a write: DEGRADED
constexpr uint32_t HEALTH_NOTICE_MS = 4000;            // "Telemetry disabled" stays on the OLED this long
constexpr uint32_t CONTENT_DISCOVERY_RETRY_MS = 10000; // Retry content scan every 10s
constexpr uint32_t LED_BLINK_INTERVAL_MS = 500;        // LED blink when SD unavailable
constexpr size_t MAX_LOG_QUEUE_SIZE = 100;             // Max events in RAM before flush
constexpr size_t MAX_VARIANTS_PER_TYPE = 256;
constexpr size_t MAX_MODES_PER_TYPE = 10;

// ============================================================================
// SYSTEM STATE
// ============================================================================

enum class SystemState : uint8_t
{
  INITIALIZING = 0,
  READY = 1,
  STANDBY = 2, // SD unavailable or no content
  PLAYING = 3,
  RECOVERING = 4 // Periodic retry in progress
};

#endif // CONFIG_H
