#ifndef LOG_FLUSH_POLICY_H
#define LOG_FLUSH_POLICY_H

#include <stdint.h>
#include <stddef.h>

// Decides when the RAM log queue (PlaybackLoggerImpl::eventQueue) is written
// to SD. Pure logic, no Arduino or SD calls, so it runs in the native tests
// (test/test_log_flush_policy). Time is passed in, never read.
//
// SD writes block, so flushes wait for a quiet window (audio stopped and no
// button interaction for QUIET_WINDOW_MS). A busy event may never get one, so
// two safety nets also apply: a periodic flush whenever audio is not playing,
// and an emergency flush near the queue limit, even mid-playback (one stutter
// is better than dropped log entries).
class LogFlushPolicy {
public:
  static constexpr uint32_t QUIET_WINDOW_MS = 5000;
  static constexpr uint32_t PERIODIC_FLUSH_INTERVAL_MS = 20000;
  static constexpr size_t EMERGENCY_QUEUE_SIZE = 80;  // of MAX_LOG_QUEUE_SIZE (100)
  // After a failed flush, wait before retrying. Without this a bad card is
  // retried every loop tick and the logger's failure limit trips at once.
  static constexpr uint32_t FAILURE_RETRY_MS = 5000;

  void onInteraction(uint32_t nowMs) {
    lastInteractionMs = nowMs;
    hasInteraction = true;
  }

  void onPlaybackStarted(uint32_t nowMs) {
    wasPlaying = true;
    onInteraction(nowMs);
  }

  // Call once per loop tick with the playing state after audio processing.
  // Compares against the previous tick, not an earlier read in the same tick:
  // two reads in one tick never differ, which kept the stop time at 0 and
  // disabled the quiet-window flush for a whole event.
  void onTick(bool isPlayingNow, uint32_t nowMs) {
    if (wasPlaying && !isPlayingNow) {
      audioStoppedMs = nowMs;
      hasStopped = true;
    }
    wasPlaying = isPlayingNow;
  }

  bool wasPlayingLastTick() const { return wasPlaying; }

  bool shouldFlush(uint32_t nowMs, bool isPlayingNow, bool queueNeedsFlushing, size_t queueSize) const {
    if (lastFlushFailed && (nowMs - lastFlushFailureMs) < FAILURE_RETRY_MS) {
      return false;
    }

    if (queueSize >= EMERGENCY_QUEUE_SIZE) {
      return true;
    }
    if (isPlayingNow || !queueNeedsFlushing) {
      return false;
    }

    bool quietAfterAudio = !hasStopped || (nowMs - audioStoppedMs) >= QUIET_WINDOW_MS;
    bool quietAfterInput = !hasInteraction || (nowMs - lastInteractionMs) >= QUIET_WINDOW_MS;
    if (quietAfterAudio && quietAfterInput) {
      return true;
    }

    return (nowMs - lastFlushMs) >= PERIODIC_FLUSH_INTERVAL_MS;
  }

  void onFlushResult(bool succeeded, uint32_t nowMs) {
    if (succeeded) {
      lastFlushMs = nowMs;
      lastFlushFailed = false;
    } else {
      lastFlushFailed = true;
      lastFlushFailureMs = nowMs;
    }
  }

private:
  bool wasPlaying = false;
  bool hasStopped = false;
  bool hasInteraction = false;
  bool lastFlushFailed = false;
  uint32_t audioStoppedMs = 0;
  uint32_t lastInteractionMs = 0;
  uint32_t lastFlushMs = 0;
  uint32_t lastFlushFailureMs = 0;
};

#endif
