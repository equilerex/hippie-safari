#include <unity.h>
#include "TestSupport.h"
#include "LogFlushPolicy.h"

// Simulates SystemManagerImpl::processAudioAndMaintenance() tick by tick.
struct FlushHarness {
  LogFlushPolicy policy;
  uint32_t now = 1000;
  bool playing = false;
  size_t queueSize = 0;
  int flushCount = 0;
  bool sdWorks = true;

  void startPlayback() {
    playing = true;
    policy.onPlaybackStarted(now);
  }
  void press() { policy.onInteraction(now); }
  void stopPlayback() { playing = false; }
  void addLogEvents(size_t count) { queueSize += count; }

  // One loop tick: same call order as the firmware.
  void tick() {
    policy.onTick(playing, now);
    if (policy.shouldFlush(now, playing, queueSize > 0, queueSize)) {
      flushCount++;
      if (sdWorks) queueSize = 0;
      policy.onFlushResult(sdWorks, now);
    }
  }
  // Advance time in 10 ms loop ticks.
  void runFor(uint32_t ms) {
    for (uint32_t elapsed = 0; elapsed < ms; elapsed += 10) {
      now += 10;
      tick();
    }
  }
};

void setUp() {}
void tearDown() {}

// Regression for the bug that lost logs for a whole event: the stop of
// playback was never detected, so the quiet-window flush never ran.
void test_logs_flush_after_playback_stops_and_quiet_window_passes() {
  FlushHarness h;
  h.press();
  h.startPlayback();
  h.addLogEvents(3);
  h.runFor(2000);
  TEST_ASSERT_EQUAL_INT(0, h.flushCount);  // never flush mid-playback

  h.stopPlayback();
  h.runFor(LogFlushPolicy::QUIET_WINDOW_MS + 100);
  TEST_ASSERT_EQUAL_INT(1, h.flushCount);
  TEST_ASSERT_EQUAL_UINT32(0, h.queueSize);
}

void test_does_not_flush_inside_quiet_window() {
  FlushHarness h;
  h.startPlayback();
  h.addLogEvents(1);
  h.runFor(500);
  h.stopPlayback();
  h.runFor(LogFlushPolicy::QUIET_WINDOW_MS - 200);
  TEST_ASSERT_EQUAL_INT(0, h.flushCount);
}

void test_boot_events_flush_without_any_playback() {
  FlushHarness h;
  h.addLogEvents(2);
  h.runFor(100);
  TEST_ASSERT_EQUAL_INT(1, h.flushCount);
}

void test_busy_event_still_flushes_periodically() {
  FlushHarness h;
  // Visitor presses every 2 s and clips are short: never a full quiet window.
  for (int cycle = 0; cycle < 30; cycle++) {
    h.press();
    h.startPlayback();
    h.addLogEvents(2);
    h.runFor(1000);
    h.stopPlayback();
    h.runFor(1000);
  }
  TEST_ASSERT_TRUE(h.flushCount >= 2);
}

void test_emergency_flush_even_while_playing() {
  FlushHarness h;
  h.startPlayback();
  h.addLogEvents(LogFlushPolicy::EMERGENCY_QUEUE_SIZE);
  h.runFor(10);
  TEST_ASSERT_EQUAL_INT(1, h.flushCount);
}

void test_failed_flush_waits_before_retry() {
  FlushHarness h;
  h.sdWorks = false;
  h.addLogEvents(1);
  h.runFor(LogFlushPolicy::FAILURE_RETRY_MS - 100);
  TEST_ASSERT_EQUAL_INT(1, h.flushCount);
  h.runFor(200);
  TEST_ASSERT_EQUAL_INT(2, h.flushCount);
}

void test_logging_keeps_working_for_days() {
  FlushHarness h;
  // Same daily pattern repeated: the failure mode was "works at boot, then never again".
  for (int day = 0; day < 3; day++) {
    int flushesBefore = h.flushCount;
    for (int visit = 0; visit < 50; visit++) {
      h.press();
      h.startPlayback();
      h.addLogEvents(3);
      h.runFor(3000);
      h.stopPlayback();
      h.runFor(60000);
    }
    TEST_ASSERT_TRUE_MESSAGE(h.flushCount > flushesBefore, "no log flush during a whole day");
    TEST_ASSERT_EQUAL_UINT32(0, h.queueSize);
  }
}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_logs_flush_after_playback_stops_and_quiet_window_passes);
  RUN_TEST(test_does_not_flush_inside_quiet_window);
  RUN_TEST(test_boot_events_flush_without_any_playback);
  RUN_TEST(test_busy_event_still_flushes_periodically);
  RUN_TEST(test_emergency_flush_even_while_playing);
  RUN_TEST(test_failed_flush_waits_before_retry);
  RUN_TEST(test_logging_keeps_working_for_days);
  return UNITY_END();
}
