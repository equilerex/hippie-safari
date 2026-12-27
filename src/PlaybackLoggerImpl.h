#ifndef PLAYBACKLOGGERIMPL_H
#define PLAYBACKLOGGERIMPL_H


#include <queue>
#include <cstdint>
#include <ctime>
#include "../include/PlaybackLogger.h"
#include "../include/LogSink.h"
#include "../include/Config.h"

// Formats events as JSON lines at enqueue time and writes them to one file per
// day. Flush timing lives in LogFlushPolicy.
class PlaybackLoggerImpl : public PlaybackLogger {
public:
  using ClockFn = time_t (*)();

  explicit PlaybackLoggerImpl(ILogSink& sink, ClockFn clock = nullptr) : sink(sink), clock(clock) {}
  ~PlaybackLoggerImpl() override = default;

  bool initialize() override;

  void logButtonReleased(uint8_t button, uint32_t holdMs, bool duringLockout, bool openedSettings = false) override;
  void logPlaybackStarted(uint8_t button, const char* typeName, const char* variantName,
                          const char* modeName, uint32_t lengthMs) override;
  void logPlaybackEnded(uint32_t playedMs, EndReason end) override;
  void logPlaybackFailed(uint8_t button, const char* variantName) override;
  void logEasterEggTriggered(EasterEggPattern pattern, const char* variantName, EggMoment at, bool shrug) override;
  void logEasterEggEnded(EasterEggPattern pattern, uint32_t playedMs, EndReason end) override;
  void setClipSpeed(uint8_t percent) override { clipSpeed = percent; }
  void logSpeedChanged(const SettingChange& change) override;
  void logVolumeChanged(const SettingChange& change) override;
  void logModeChanged(const char* typeName, const char* modeName) override;
  void logFallbackUsed(const char* typeName, const char* attemptedModeName) override;
  void logSDError(const char* message) override;
  void logSDRecovered() override;
  void logConfigError(const char* typeName, const char* message) override;
  void logStandbyEntered() override;
  void logStandbyExited() override;
  void logBoot(const char* resetReason, const BoxSettings& settings) override;
  void logHeartbeat(uint32_t uptimeS, uint32_t presses, const BoxVitals& vitals = {}) override;

  bool flushQueue() override;
  void retryAfterFailure(uint32_t nowMs) override;
  bool queueNeedsFlushing() const override;
  size_t getQueueSize() const override;
  bool isDegraded(uint32_t nowMs) const override;
  uint32_t getFailedWriteCount() const override;
  uint32_t getLastSuccessfulFlushMs() const override;
  void setDebugLogging(bool enabled) override;
  const char* getLastError() const override;

private:
  static constexpr size_t MAX_LINE = 320;
  static constexpr uint8_t MAX_CONSECUTIVE_FLUSH_FAILURES = 5;

  struct QueuedEvent {
    time_t ts;
    uint32_t queuedMs;
    char json[MAX_LINE];
  };

  // One JSON object built field by field. String values are truncated and
  // escaped so a line is always valid JSON.
  class Line {
  public:
    Line(time_t ts, uint32_t upMs, EventType type);
    void number(const char* key, long long value);
    void text(const char* key, const char* value, size_t maxChars);
    void flag(const char* key);
    const char* finish();
    time_t timestamp() const { return ts; }

  private:
    void raw(const char* piece);
    char buffer[MAX_LINE];
    size_t length = 0;
    time_t ts;
  };

  time_t now() const { return clock ? clock() : time(nullptr); }
  Line startLine(EventType type) const;
  void enqueue(Line& line);
  void logBare(EventType type);
  void logSettingChanged(EventType event, const char* name, const SettingChange& change);
  static void logPathFor(time_t ts, char* outPath, size_t maxLen);
  void writeKeymap();
  bool runSelfTest();
  void recordFlushFailure();
  void recordFlushSuccess();

  ILogSink& sink;
  ClockFn clock;
  std::queue<QueuedEvent> eventQueue;
  bool debugLoggingEnabled = false;
  bool loggingDisabled = false;
  bool suspended = false;  // Writes kept failing: events queue up, the card is left alone
  bool writeErrorLogged = false;  // An SD_ERROR is waiting for its SD_RECOVERED
  uint32_t suspendedSinceMs = 0;
  uint32_t droppedCount = 0;
  bool lastWriteFailed = false;
  uint8_t consecutiveFlushFailures = 0;
  uint32_t failedWriteCount = 0;
  uint8_t clipSpeed = DEFAULT_SPEED_PERCENT;
  uint32_t lastSuccessfulFlushMs = 0;
  char lastError[256] = {0};
};


#endif // PLAYBACKLOGGERIMPL_H
