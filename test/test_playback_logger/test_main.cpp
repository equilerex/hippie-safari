// Stops at the write call (ILogSink): the SD library is not tested.
#include <unity.h>
#include <ArduinoJson.h>
#include <ctime>
#include "TestSupport.h"
#include "Fakes.h"
#include "PlaybackLoggerImpl.h"

static time_t g_now = 0;
static time_t testClock() { return g_now; }

static time_t localTime(int year, int month, int day, int hour, int minute, int second) {
  struct tm t = {};
  t.tm_year = year - 1900;
  t.tm_mon = month - 1;
  t.tm_mday = day;
  t.tm_hour = hour;
  t.tm_min = minute;
  t.tm_sec = second;
  t.tm_isdst = -1;
  return mktime(&t);
}

struct Harness {
  MemoryLogSink sink;
  PlaybackLoggerImpl logger{sink, testClock};
  Harness() {
    resetTestGlobals();
    g_now = localTime(2026, 12, 14, 12, 0, 0);
    logger.initialize();
  }
  std::vector<std::string> lines() {
    logger.flushQueue();
    return sink.lines();
  }
};

void setUp() {}
void tearDown() {}

// The fields after ts and up
static std::string tail(const std::string& line) { return line.substr(line.find("\"evt\"")); }

void test_every_event_is_valid_json_with_its_fields() {
  Harness h;
  h.logger.logButtonReleased(2, 140, false);
  h.logger.logButtonReleased(2, 90, true);
  h.logger.logPlaybackStarted(1, "01_birds", "owl.wav", "night", 3200);
  h.logger.logPlaybackEnded(1500, EndReason::CLICK);
  h.logger.logPlaybackFailed(1, "owl.wav");
  h.logger.logEasterEggTriggered(EasterEggPattern::DESCENDING_SWEEP, "down.wav", EggMoment::RELEASE, false);
  h.logger.logEasterEggEnded(EasterEggPattern::DESCENDING_SWEEP, 800, EndReason::DONE);
  h.logger.logModeChanged("01_birds", "night");
  h.logger.logFallbackUsed("01_birds", "dawn");
  h.logger.logSDError("card gone");
  h.logger.logSDRecovered();
  h.logger.logConfigError("01_birds", "bad config");
  h.logger.logStandbyEntered();
  h.logger.logStandbyExited();
  h.logger.logBoot("brownout", {70, 120});
  h.logger.logHeartbeat(3600, 42);
  BoxVitals vitals;
  vitals.known = true;
  vitals.freeHeap = 109000;
  vitals.largestBlock = 65000;
  vitals.audioGapMs = 14;
  vitals.clockDriftS = -2;
  h.logger.logHeartbeat(7200, 0, vitals);

  const char* expected[] = {
      "\"evt\":13,\"btn\":2,\"hold\":140}",
      "\"evt\":13,\"btn\":2,\"hold\":90,\"lock\":true}",
      "\"evt\":2,\"btn\":1,\"type\":\"01_birds\",\"var\":\"owl.wav\",\"mode\":\"night\",\"len\":3200}",
      "\"evt\":3,\"played\":1500,\"end\":\"click\"}",
      "\"evt\":3,\"btn\":1,\"var\":\"owl.wav\",\"played\":0,\"end\":\"error\"}",
      "\"evt\":11,\"egg\":12,\"var\":\"down.wav\",\"at\":\"release\"}",
      "\"evt\":12,\"egg\":12,\"played\":800,\"end\":\"done\"}",
      "\"evt\":4,\"type\":\"01_birds\",\"mode\":\"night\"}",
      "\"evt\":14,\"type\":\"01_birds\",\"mode\":\"dawn\"}",
      "\"evt\":5,\"msg\":\"card gone\"}",
      "\"evt\":6}",
      "\"evt\":7,\"type\":\"01_birds\",\"msg\":\"bad config\"}",
      "\"evt\":8}",
      "\"evt\":9}",
      "\"evt\":15,\"reason\":\"brownout\",\"volume\":70,\"speed\":120}",
      "\"evt\":16,\"uptime\":3600,\"q\":15,\"fails\":0,\"dropped\":0,\"presses\":42}",
      "\"evt\":16,\"uptime\":7200,\"q\":16,\"fails\":0,\"dropped\":0,\"presses\":0,\"heap\":109000,\"block\":65000,\"gap\":14,\"drift\":-2}",
  };
  std::vector<std::string> lines = h.lines();
  TEST_ASSERT_EQUAL(17, lines.size());
  for (size_t i = 0; i < lines.size(); i++) {
    DynamicJsonDocument doc(1024);
    TEST_ASSERT_FALSE_MESSAGE((bool)deserializeJson(doc, lines[i].c_str()), lines[i].c_str());
    TEST_ASSERT_EQUAL(g_now, doc["ts"].as<long long>());
    TEST_ASSERT_EQUAL(100000, doc["up"].as<long>());
    TEST_ASSERT_EQUAL_STRING(expected[i], tail(lines[i]).c_str());
  }
}

void test_long_and_odd_names_stay_valid_json() {
  Harness h;
  std::string longName(300, 'x');
  h.logger.logPlaybackStarted(0, longName.c_str(), ("a\"b\\" + longName).c_str(), longName.c_str(), 1);
  DynamicJsonDocument doc(1024);
  std::string line = h.lines().at(0);
  TEST_ASSERT_FALSE((bool)deserializeJson(doc, line.c_str()));
  TEST_ASSERT_EQUAL(1, doc["len"].as<int>());
}

void test_speed_is_on_clips_only_when_it_is_not_normal() {
  Harness h;
  h.logger.logPlaybackStarted(1, "02_b", "default/01.wav", "default", 9000);
  h.logger.logSpeedChanged({100, 150, 5, ChangedBy::BUTTON});
  h.logger.logVolumeChanged({70, 60, 1, ChangedBy::PAGE});
  h.logger.logPlaybackStarted(1, "02_b", "default/01.wav", "default", 6000);
  std::vector<std::string> lines = h.lines();
  TEST_ASSERT_TRUE(lines.at(0).find("speed") == std::string::npos);
  TEST_ASSERT_TRUE(lines.at(1).find("\"evt\":19,\"speed\":150,\"from\":100,\"steps\":5,\"by\":\"button\"}") != std::string::npos);
  TEST_ASSERT_TRUE(lines.at(2).find("\"evt\":20,\"volume\":60,\"from\":70,\"steps\":1,\"by\":\"page\"}") != std::string::npos);
  TEST_ASSERT_TRUE(lines.at(3).find("\"len\":6000,\"speed\":150}") != std::string::npos);
}

void test_keymap_lists_every_egg_under_its_id() {
  Harness h;
  DynamicJsonDocument doc(4096);
  TEST_ASSERT_FALSE((bool)deserializeJson(doc, h.sink.files["/logs/keymap.json"].c_str()));
  for (uint8_t id = 1; id < EASTER_EGG_PATTERN_COUNT; id++) {
    TEST_ASSERT_EQUAL_STRING(getEasterEggPatternName((EasterEggPattern)id),
                             doc["easterEggPatterns"][std::to_string(id)] | "");
  }
  TEST_ASSERT_EQUAL_STRING("HEARTBEAT", doc["eventTypes"]["16"] | "");
}

void test_queue_overflow_drops_the_oldest() {
  Harness h;
  for (int i = 0; i < (int)MAX_LOG_QUEUE_SIZE + 5; i++) h.logger.logButtonReleased(0, i, false);
  TEST_ASSERT_EQUAL(MAX_LOG_QUEUE_SIZE, h.logger.getQueueSize());
  TEST_ASSERT_TRUE(h.lines().at(0).find("\"hold\":5}") != std::string::npos);
  TEST_ASSERT_EQUAL(0, h.logger.getQueueSize());
}

void test_failed_write_keeps_events_and_logs_the_outage() {
  Harness h;
  h.sink.failOpen = true;
  h.logger.logStandbyEntered();
  TEST_ASSERT_FALSE(h.logger.flushQueue());
  TEST_ASSERT_EQUAL(2, h.logger.getQueueSize());  // The event and one SD_ERROR
  TEST_ASSERT_FALSE(h.logger.flushQueue());
  TEST_ASSERT_EQUAL(2, h.logger.getQueueSize());  // Not a second SD_ERROR
  TEST_ASSERT_EQUAL(2, h.logger.getFailedWriteCount());
  TEST_ASSERT_TRUE(h.logger.isDegraded(millis()));

  h.sink.failOpen = false;
  TEST_ASSERT_TRUE(h.logger.flushQueue());
  TEST_ASSERT_FALSE(h.logger.isDegraded(millis()));
  std::vector<std::string> lines = h.lines();  // Flushes the SD_RECOVERED too
  TEST_ASSERT_EQUAL(3, lines.size());
  TEST_ASSERT_TRUE(lines[1].find("\"evt\":5,") != std::string::npos);
  TEST_ASSERT_TRUE(lines[2].find("\"evt\":6}") != std::string::npos);
}

void test_repeated_failures_suspend_and_then_retry() {
  Harness h;
  h.sink.failWrite = true;
  h.logger.logStandbyEntered();
  for (int i = 0; i < 5; i++) TEST_ASSERT_FALSE(h.logger.flushQueue());
  TEST_ASSERT_TRUE(h.logger.flushQueue());  // Leaves the card alone
  TEST_ASSERT_EQUAL(2, h.logger.getQueueSize());  // Nothing thrown away
  TEST_ASSERT_TRUE(h.logger.isDegraded(millis()));

  h.logger.retryAfterFailure(millis() + LOG_REENABLE_MS - 1);
  TEST_ASSERT_EQUAL(0, h.sink.remounts);
  FakeClock::advance(LOG_REENABLE_MS);
  h.logger.retryAfterFailure(millis());
  TEST_ASSERT_EQUAL(1, h.sink.remounts);
  TEST_ASSERT_FALSE(h.logger.flushQueue());  // Still broken: one attempt
  TEST_ASSERT_TRUE(h.logger.flushQueue());

  h.sink.failWrite = false;
  FakeClock::advance(LOG_REENABLE_MS);
  h.logger.retryAfterFailure(millis());
  TEST_ASSERT_TRUE(h.logger.flushQueue());
  TEST_ASSERT_FALSE(h.logger.isDegraded(millis()));
  TEST_ASSERT_EQUAL(3, h.lines().size());
}

void test_events_pending_for_ten_minutes_are_degraded() {
  Harness h;
  h.logger.logStandbyEntered();
  TEST_ASSERT_FALSE(h.logger.isDegraded(millis() + LOG_STALE_MS - 1));
  TEST_ASSERT_TRUE(h.logger.isDegraded(millis() + LOG_STALE_MS));
  TEST_ASSERT_FALSE(h.logger.isDegraded(millis() - 5));  // Queued just after nowMs
}

void test_long_idle_is_not_degraded() {
  Harness h;
  h.logger.logStandbyEntered();
  h.logger.flushQueue();
  FakeClock::advance(2 * LOG_STALE_MS);
  h.logger.logStandbyExited();
  TEST_ASSERT_FALSE(h.logger.isDegraded(millis()));
}

void test_self_test_failure_starts_degraded() {
  resetTestGlobals();
  MemoryLogSink sink;
  sink.failWrite = true;
  PlaybackLoggerImpl logger(sink, testClock);
  logger.initialize();
  TEST_ASSERT_TRUE(logger.isDegraded(millis()));
}

void test_disable_marker_switches_logging_off() {
  resetTestGlobals();
  MemoryLogSink sink;
  sink.files["/logs/disable-logs.txt"] = "";
  PlaybackLoggerImpl logger(sink, testClock);
  logger.initialize();
  logger.logSDRecovered();
  TEST_ASSERT_EQUAL(0, logger.getQueueSize());
  TEST_ASSERT_FALSE(logger.isDegraded(millis()));
}

void test_events_go_to_the_day_file_of_their_own_time() {
  Harness h;
  g_now = localTime(2026, 12, 14, 23, 59, 59);
  h.logger.logStandbyEntered();
  g_now = localTime(2026, 12, 15, 0, 0, 1);
  h.logger.logStandbyExited();
  h.logger.flushQueue();
  TEST_ASSERT_TRUE(h.sink.files["/logs/2026-12-14.json"].find("\"evt\":8") != std::string::npos);
  TEST_ASSERT_TRUE(h.sink.files["/logs/2026-12-15.json"].find("\"evt\":9") != std::string::npos);
}

void test_unset_clock_goes_to_unsynced_file() {
  Harness h;
  g_now = 12;
  h.logger.logBoot("poweron", {70, 120});
  h.logger.flushQueue();
  TEST_ASSERT_EQUAL(1, h.sink.files.count("/logs/unsynced.json"));
  TEST_ASSERT_EQUAL(0, h.sink.files.count("/logs/1970-01-01.json"));
}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_every_event_is_valid_json_with_its_fields);
  RUN_TEST(test_long_and_odd_names_stay_valid_json);
  RUN_TEST(test_speed_is_on_clips_only_when_it_is_not_normal);
  RUN_TEST(test_keymap_lists_every_egg_under_its_id);
  RUN_TEST(test_queue_overflow_drops_the_oldest);
  RUN_TEST(test_failed_write_keeps_events_and_logs_the_outage);
  RUN_TEST(test_repeated_failures_suspend_and_then_retry);
  RUN_TEST(test_long_idle_is_not_degraded);
  RUN_TEST(test_events_pending_for_ten_minutes_are_degraded);
  RUN_TEST(test_self_test_failure_starts_degraded);
  RUN_TEST(test_disable_marker_switches_logging_off);
  RUN_TEST(test_events_go_to_the_day_file_of_their_own_time);
  RUN_TEST(test_unset_clock_goes_to_unsynced_file);
  return UNITY_END();
}
