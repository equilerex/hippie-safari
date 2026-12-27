#ifndef PLAYBACKLOGGER_H
#define PLAYBACKLOGGER_H


#include <cstdint>
#include <cstddef>
#include "Config.h"

// Telemetry: raw facts only. Sessions, skips and popularity are derived by the
// dashboard (sd-card-sample/logs/index.html), see docs/telemetry.md.
// What only the box can measure, for the hourly check. The browser build has none.
struct BoxVitals {
  bool known = false;
  uint32_t freeHeap = 0;     // Falls from hour to hour: a memory leak
  uint32_t largestBlock = 0; // Falls while freeHeap does not: memory in small pieces
  uint32_t audioGapMs = 0;   // Longest time a playing clip was not fed since the last check
  int32_t clockDriftS = 0;   // How far the running clock was ahead of the clock chip
};

enum class ChangedBy : uint8_t { BUTTON, PAGE };

// Volume or speed, in percent
struct SettingChange {
  uint8_t from;
  uint8_t to;
  uint32_t steps;  // Presses that changed something, or moves of a slider
  ChangedBy by;
};

class PlaybackLogger {
public:
  virtual ~PlaybackLogger() = default;

  // Ensure /logs exists, write the keymap, run the write self-test
  virtual bool initialize() = 0;

  // openedSettings: the secret button was held to change volume or speed
  virtual void logButtonReleased(uint8_t button, uint32_t holdMs, bool duringLockout, bool openedSettings = false) = 0;
  virtual void logPlaybackStarted(uint8_t button, const char* typeName, const char* variantName,
                                  const char* modeName, uint32_t lengthMs) = 0;
  // Ends the last started clip, so its name is not repeated
  virtual void logPlaybackEnded(uint32_t playedMs, EndReason end) = 0;
  virtual void logPlaybackFailed(uint8_t button, const char* variantName) = 0;
  virtual void logEasterEggTriggered(EasterEggPattern pattern, const char* variantName, EggMoment at, bool shrug) = 0;
  virtual void logEasterEggEnded(EasterEggPattern pattern, uint32_t playedMs, EndReason end) = 0;
  // In percent. Clips that start from now on carry it when it is not 100
  virtual void setClipSpeed(uint8_t percent) = 0;
  virtual void logSpeedChanged(const SettingChange& change) = 0;
  virtual void logVolumeChanged(const SettingChange& change) = 0;
  virtual void logModeChanged(const char* typeName, const char* modeName) = 0;
  // Mode had no matching variants; fell back to "default/" variants
  virtual void logFallbackUsed(const char* typeName, const char* attemptedModeName) = 0;
  virtual void logSDError(const char* message) = 0;
  virtual void logSDRecovered() = 0;
  virtual void logConfigError(const char* typeName, const char* message) = 0;
  virtual void logStandbyEntered() = 0;
  virtual void logStandbyExited() = 0;
  virtual void logBoot(const char* resetReason, const BoxSettings& settings) = 0;
  virtual void logHeartbeat(uint32_t uptimeS, uint32_t presses, const BoxVitals& vitals = {}) = 0;

  // Flush queued events to SD (call when playback inactive)
  virtual bool flushQueue() = 0;
  virtual bool queueNeedsFlushing() const = 0;
  virtual size_t getQueueSize() const = 0;

  // After repeated write failures the logger leaves the card alone. Call while
  // nothing plays: every LOG_REENABLE_MS it restarts the card and tries again.
  virtual void retryAfterFailure(uint32_t nowMs) = 0;

  // Health: true when log writes are failing or have not happened for too long
  virtual bool isDegraded(uint32_t nowMs) const = 0;
  virtual uint32_t getFailedWriteCount() const = 0;
  virtual uint32_t getLastSuccessfulFlushMs() const = 0;

  // Enable/disable serial debug logging (off by default)
  virtual void setDebugLogging(bool enabled) = 0;

  virtual const char* getLastError() const = 0;
};


#endif // PLAYBACKLOGGER_H
