#include <unity.h>
#include <ctime>
#include "TestSupport.h"
#include "ConfigLoaderImpl.h"
#include "ModeConfigParser.h"
#include "Fakes.h"

void setUp() { resetTestGlobals(); }
void tearDown() {}

// 2026-12-14 is a Monday
static time_t monday(int hour, int minute) {
  struct tm t = {};
  t.tm_year = 126;
  t.tm_mon = 11;
  t.tm_mday = 14;
  t.tm_hour = hour;
  t.tm_min = minute;
  t.tm_isdst = -1;
  return mktime(&t);
}

static bool active(const char* json, time_t at) {
  ModeConfig mode;
  TEST_ASSERT_TRUE(parseModeConfigJson(json, "night", mode));
  ConfigLoaderImpl loader;
  return loader.isTimeWindowActive(mode.timeWindows[0], at);
}

void test_tuning_partial_document_keeps_other_defaults() {
  RuntimeTuning tuning;
  TEST_ASSERT_TRUE(tuning.loadFromJson("{\"gestureGapMs\":250,\"hammerTapThreshold\":8,\"sweepWindowMs\":1}"));
  TEST_ASSERT_EQUAL(250, tuning.gestureGapMs);
  TEST_ASSERT_EQUAL(8, tuning.hammerTapThreshold);
  TEST_ASSERT_EQUAL(3000, tuning.eggLockoutMs);
  TEST_ASSERT_EQUAL(12, tuning.chaosBurstThreshold);
}

void test_tuning_broken_document_changes_nothing() {
  RuntimeTuning tuning;
  TEST_ASSERT_FALSE(tuning.loadFromJson("{\"gestureGapMs\":250,"));
  TEST_ASSERT_EQUAL(300, tuning.gestureGapMs);
}

void test_volume_falls_back_to_80() {
  for (const char* json : {"{}", "{\"volumePercent\":5}", "{\"volumePercent\":101}", "{\"volumePercent\":300}",
                           "{\"volumePercent\":\"loud\"}", "{\"volumePercent\":null}"}) {
    RuntimeTuning tuning;
    tuning.volumePercent = 50;
    TEST_ASSERT_TRUE(tuning.loadFromJson(json));
    TEST_ASSERT_EQUAL_MESSAGE(80, tuning.volumePercent, json);
  }
  RuntimeTuning broken;
  TEST_ASSERT_FALSE(broken.loadFromJson("{\"volumePercent\":50"));
  TEST_ASSERT_EQUAL(80, broken.volumePercent);
}

void test_speed_falls_back_to_normal() {
  for (const char* json : {"{}", "{\"speedPercent\":99}", "{\"speedPercent\":201}", "{\"speedPercent\":\"fast\"}"}) {
    RuntimeTuning tuning;
    tuning.speedPercent = 150;
    TEST_ASSERT_TRUE(tuning.loadFromJson(json));
    TEST_ASSERT_EQUAL_MESSAGE(100, tuning.speedPercent, json);
  }
}

void test_saving_volume_and_speed_keeps_the_other_settings() {
  RuntimeTuning changed;
  changed.volumePercent = 35;
  changed.speedPercent = 180;
  std::string json = changed.withDashboardSettings("{\"gestureGapMs\":250,\"note\":\"mine\",\"volumePercent\":90}");
  RuntimeTuning tuning;
  TEST_ASSERT_TRUE(tuning.loadFromJson(json.c_str()));
  TEST_ASSERT_EQUAL(35, tuning.volumePercent);
  TEST_ASSERT_EQUAL(180, tuning.speedPercent);
  TEST_ASSERT_EQUAL(250, tuning.gestureGapMs);
  TEST_ASSERT_TRUE(json.find("mine") != std::string::npos);
  TEST_ASSERT_TRUE(changed.withDashboardSettings("{\"gestureGapMs\":").empty());
}

void test_daily_window_across_midnight() {
  const char* json = "{\"startTime\":\"22:00\",\"endTime\":\"06:00\"}";
  TEST_ASSERT_TRUE(active(json, monday(23, 30)));
  TEST_ASSERT_TRUE(active(json, monday(5, 59)));
  TEST_ASSERT_FALSE(active(json, monday(12, 0)));
}

void test_day_window_matches_its_day_only() {
  const char* on = "{\"timeWindows\":[{\"days\":[\"Monday\"],\"startTime\":\"00:00\",\"endTime\":\"23:59\"}]}";
  const char* off = "{\"timeWindows\":[{\"days\":[\"tuesday\"],\"startTime\":\"00:00\",\"endTime\":\"23:59\"}]}";
  TEST_ASSERT_TRUE(active(on, monday(12, 0)));
  TEST_ASSERT_FALSE(active(off, monday(12, 0)));
}

void test_absolute_window() {
  const char* json = "{\"timeWindows\":[{\"startDateTime\":\"1970-01-01T01:00:00Z\",\"endDateTime\":\"1970-01-01T02:00:00Z\"}]}";
  TEST_ASSERT_TRUE(active(json, 5000));
  TEST_ASSERT_FALSE(active(json, 8000));
}

void test_no_clock_stays_on_default_mode() {
  FakeContentManager content;
  content.addTypes(1);
  ModeConfig mode;
  TEST_ASSERT_TRUE(parseModeConfigJson("{\"startTime\":\"00:00\",\"endTime\":\"23:59\"}", "night", mode));
  content.types[0].modes.push_back(mode);
  ConfigLoaderImpl loader(&content);
  TEST_ASSERT_TRUE(loader.selectModeForTime(0, monday(12, 0)).modeFound);
  TEST_ASSERT_FALSE(loader.selectModeForTime(0, 0).modeFound);
}

void test_clip_files_are_wav_only() {
  TEST_ASSERT_TRUE(isClipFileName("owl.wav"));
  TEST_ASSERT_TRUE(isClipFileName("OWL.WAV"));
  TEST_ASSERT_FALSE(isClipFileName("config.json"));
  TEST_ASSERT_FALSE(isClipFileName(".wav"));
  TEST_ASSERT_FALSE(isClipFileName(nullptr));
}

void test_broken_or_windowless_config_is_rejected() {
  ModeConfig mode;
  TEST_ASSERT_FALSE(parseModeConfigJson("{\"timeWindows\":[", "night", mode));
  TEST_ASSERT_FALSE(parseModeConfigJson("{\"priority\":3}", "night", mode));
}

void test_prepend_flag_is_read_and_reset() {
  ModeConfig mode;
  TEST_ASSERT_TRUE(parseModeConfigJson("{\"prepend\":true,\"startTime\":\"00:00\",\"endTime\":\"23:59\"}", "new-year", mode));
  TEST_ASSERT_TRUE(mode.prepend);
  TEST_ASSERT_TRUE(parseModeConfigJson("{\"startTime\":\"00:00\",\"endTime\":\"23:59\"}", "friday", mode));
  TEST_ASSERT_FALSE(mode.prepend);
}

void test_new_year_window_covers_exactly_1_and_2_january() {
  const char* json = "{\"prepend\":true,\"timeWindows\":[{\"startDateTime\":\"2027-01-01T00:00:00Z\",\"endDateTime\":\"2027-01-02T23:59:59Z\"}]}";
  TEST_ASSERT_FALSE(active(json, parseIso8601Utc("2026-12-31T23:59:59Z")));
  TEST_ASSERT_TRUE(active(json, parseIso8601Utc("2027-01-01T00:00:00Z")));
  TEST_ASSERT_TRUE(active(json, parseIso8601Utc("2027-01-02T23:59:59Z")));
  TEST_ASSERT_FALSE(active(json, parseIso8601Utc("2027-01-03T00:00:00Z")));
}

void test_every_open_adding_mode_counts_and_no_clock_opens_none() {
  FakeContentManager content;
  content.addTypes(1);
  ModeConfig low, high;
  TEST_ASSERT_TRUE(parseModeConfigJson("{\"prepend\":true,\"priority\":1,\"startTime\":\"00:00\",\"endTime\":\"23:59\"}", "low", low));
  TEST_ASSERT_TRUE(parseModeConfigJson("{\"prepend\":true,\"priority\":2,\"startTime\":\"00:00\",\"endTime\":\"23:59\"}", "high", high));
  content.types[0].modes = {low, high};
  ConfigLoaderImpl loader(&content);
  TEST_ASSERT_EQUAL(0b11, loader.selectModeForTime(0, monday(12, 0)).openModes);
  TEST_ASSERT_EQUAL(0, loader.selectModeForTime(0, 0).openModes);
  TEST_ASSERT_EQUAL(0, loader.selectModeForTime(9, monday(12, 0)).openModes);
}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_tuning_partial_document_keeps_other_defaults);
  RUN_TEST(test_tuning_broken_document_changes_nothing);
  RUN_TEST(test_volume_falls_back_to_80);
  RUN_TEST(test_speed_falls_back_to_normal);
  RUN_TEST(test_saving_volume_and_speed_keeps_the_other_settings);
  RUN_TEST(test_daily_window_across_midnight);
  RUN_TEST(test_day_window_matches_its_day_only);
  RUN_TEST(test_absolute_window);
  RUN_TEST(test_no_clock_stays_on_default_mode);
  RUN_TEST(test_clip_files_are_wav_only);
  RUN_TEST(test_broken_or_windowless_config_is_rejected);
  RUN_TEST(test_prepend_flag_is_read_and_reset);
  RUN_TEST(test_new_year_window_covers_exactly_1_and_2_january);
  RUN_TEST(test_every_open_adding_mode_counts_and_no_clock_opens_none);
  return UNITY_END();
}
