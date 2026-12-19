#include <unity.h>
#include "TestSupport.h"
#include "Fakes.h"
#include "ConfigLoaderImpl.h"
#include "PlaybackControllerImpl.h"
#include "PlaybackLoggerImpl.h"

struct Harness {
  FakeContentManager content;
  MemoryLogSink sink;
  EasterEggState eggState;
  ConfigLoaderImpl config{&content};
  PlaybackLoggerImpl logger{sink};
  PlaybackControllerImpl playback{&content, &config, &logger};

  Harness() {
    resetTestGlobals();
    content.addTypes(3);
    logger.initialize();
    playback.setEasterEggState(&eggState);
    playback.initialize();
  }

  // Click and start the clip; returns the clip's variant path
  std::string press(uint8_t type, time_t at = 0) {
    PlaybackRequest request = playback.handleButtonEvent(type, at);
    if (request.action != PlaybackAction::START_CLIP) return "";
    playback.notifyClipStarted(2000);
    return content.types[type].variants[request.variantIndex];
  }

  std::string log() {
    logger.flushQueue();
    std::string all;
    for (const std::string& line : sink.lines()) all += line + "\n";
    return all;
  }
  bool logged(const char* fragment) { return log().find(fragment) != std::string::npos; }
};

void setUp() {}
void tearDown() {}

void test_presses_walk_every_clip_and_wrap() {
  Harness h;
  TEST_ASSERT_EQUAL_STRING("default/A1.wav", h.press(0).c_str());
  TEST_ASSERT_EQUAL_STRING("default/A2.wav", h.press(0).c_str());
  TEST_ASSERT_EQUAL_STRING("default/A3.wav", h.press(0).c_str());
  TEST_ASSERT_EQUAL_STRING("default/A1.wav", h.press(0).c_str());
}

void test_index_survives_clip_end_and_other_buttons() {
  Harness h;
  TEST_ASSERT_EQUAL_STRING("default/A1.wav", h.press(0).c_str());
  h.playback.notifyClipFinished();
  TEST_ASSERT_EQUAL_STRING("default/B1.wav", h.press(1).c_str());
  TEST_ASSERT_EQUAL_STRING("default/A2.wav", h.press(0).c_str());
}

void test_interrupt_logs_how_long_the_clip_played() {
  Harness h;
  h.press(0);
  FakeClock::advance(700);
  h.press(1);
  TEST_ASSERT_TRUE(h.logged("\"btn\":0,\"clip\":0,\"var\":\"A1.wav\",\"played\":700,\"len\":2000,\"end\":\"click\""));
}

void test_finished_clip_is_logged_done_and_only_once() {
  Harness h;
  h.press(0);
  FakeClock::advance(2000);
  h.playback.notifyClipFinished();
  h.playback.endCurrent(EndReason::ERROR);
  TEST_ASSERT_TRUE(h.logged("\"played\":2000,\"len\":2000,\"end\":\"done\""));
  TEST_ASSERT_FALSE(h.logged("\"end\":\"error\""));
  TEST_ASSERT_FALSE(h.playback.getCurrentState().isPlaying);
}

void test_type_without_clips_or_out_of_range_plays_nothing() {
  Harness h;
  h.content.types[2].variants.clear();
  TEST_ASSERT_EQUAL_STRING("", h.press(2).c_str());
  TEST_ASSERT_EQUAL_STRING("", h.press(9).c_str());
  TEST_ASSERT_FALSE(h.logged("\"evt\":2"));
}

void test_mode_switch_restarts_that_type_only_and_missing_mode_falls_back() {
  Harness h;
  // Type A has its own night clips, type B only the night window (no clips)
  h.content.types[0].variants.push_back("night/N1.wav");
  h.content.types[0].variants.push_back("night/N2.wav");
  ModeConfig night;
  night.modeName = "night";
  TimeWindow window;
  window.type = TimeWindowType::ABSOLUTE_EVENT;
  window.absoluteStartTime = 5000;
  window.absoluteEndTime = 6000;
  night.timeWindows.push_back(window);
  h.content.types[0].modes.push_back(night);
  h.content.types[1].modes.push_back(night);

  h.press(0, 100);
  h.press(2, 100);
  TEST_ASSERT_EQUAL_STRING("night/N1.wav", h.press(0, 5500).c_str());
  TEST_ASSERT_TRUE(h.logged("\"evt\":4,\"type\":\"A\",\"mode\":\"night\""));
  TEST_ASSERT_EQUAL_STRING("default/B1.wav", h.press(1, 5500).c_str());
  TEST_ASSERT_TRUE(h.logged("\"evt\":14,\"type\":\"B\",\"mode\":\"night\""));
  TEST_ASSERT_EQUAL_STRING("default/C2.wav", h.press(2, 5500).c_str());
  TEST_ASSERT_EQUAL_STRING("default/A1.wav", h.press(0, 7000).c_str());
}

void test_egg_ends_the_clip_and_each_egg_cycles_its_own_clips() {
  Harness h;
  h.content.eggs[EasterEggPattern::HAMMER_SINGLE] = {"h1.wav", "h2.wav"};
  h.content.eggs[EasterEggPattern::TEAM_EFFORT] = {"t1.wav", "t2.wav"};
  h.press(0);
  h.playback.notifyEasterEggStarted(EasterEggPattern::HAMMER_SINGLE, EggMoment::RELEASE);
  TEST_ASSERT_TRUE(h.logged("\"end\":\"egg\""));
  TEST_ASSERT_EQUAL(1, h.eggState.patternLoopIndex[(int)EasterEggPattern::HAMMER_SINGLE]);
  TEST_ASSERT_EQUAL(0, h.eggState.patternLoopIndex[(int)EasterEggPattern::TEAM_EFFORT]);
  h.playback.notifyClipFinished();
  h.playback.notifyEasterEggStarted(EasterEggPattern::HAMMER_SINGLE, EggMoment::RELEASE);
  h.playback.notifyClipFinished();
  h.playback.notifyEasterEggStarted(EasterEggPattern::HAMMER_SINGLE, EggMoment::RELEASE);
  TEST_ASSERT_TRUE(h.logged("\"clip\":1,\"var\":\"h2.wav\""));
  TEST_ASSERT_EQUAL(1, h.eggState.patternLoopIndex[(int)EasterEggPattern::HAMMER_SINGLE]);
}

void test_standby_ends_the_clip_as_error() {
  Harness h;
  h.press(0);
  h.playback.enterStandby();
  TEST_ASSERT_TRUE(h.logged("\"end\":\"error\""));
  TEST_ASSERT_TRUE(h.logged("\"evt\":8"));
}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_presses_walk_every_clip_and_wrap);
  RUN_TEST(test_index_survives_clip_end_and_other_buttons);
  RUN_TEST(test_interrupt_logs_how_long_the_clip_played);
  RUN_TEST(test_finished_clip_is_logged_done_and_only_once);
  RUN_TEST(test_type_without_clips_or_out_of_range_plays_nothing);
  RUN_TEST(test_mode_switch_restarts_that_type_only_and_missing_mode_falls_back);
  RUN_TEST(test_egg_ends_the_clip_and_each_egg_cycles_its_own_clips);
  RUN_TEST(test_standby_ends_the_clip_as_error);
  return UNITY_END();
}
