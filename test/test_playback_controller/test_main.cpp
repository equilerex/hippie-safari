#include <unity.h>
#include "TestSupport.h"
#include "Fakes.h"
#include "ConfigLoaderImpl.h"
#include "ModeConfigParser.h"
#include "PlaybackControllerImpl.h"
#include "PlaybackLoggerImpl.h"

struct Harness {
  FakeContentManager content;
  MemoryLogSink sink;
  EasterEggState eggState;
  ConfigLoaderImpl config{&content};
  PlaybackLoggerImpl logger{sink};
  PlaybackControllerImpl playback{&content, &config, &logger};

  explicit Harness(PositionStore* positions = nullptr, uint8_t clips = 3) {
    resetTestGlobals();
    content.addTypes(3, clips);
    playback.setPositionStore(positions);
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

  // Trigger an egg and start its clip; returns the clip's path
  std::string egg(EasterEggPattern pattern, time_t at = 0) {
    const char* path = playback.pickEasterEgg(pattern, at);
    if (!path) return "";
    std::string picked = path;
    playback.notifyEasterEggStarted(pattern, EggMoment::RELEASE, false);
    return picked;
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
  TEST_ASSERT_TRUE(h.logged("\"played\":700,\"end\":\"click\""));
}

void test_finished_clip_is_logged_done_and_only_once() {
  Harness h;
  h.press(0);
  FakeClock::advance(2000);
  h.playback.notifyClipFinished();
  h.playback.endCurrent(EndReason::ERROR);
  TEST_ASSERT_TRUE(h.logged("\"played\":2000,\"end\":\"done\""));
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
  TEST_ASSERT_EQUAL_STRING("default/A2.wav", h.press(0, 7000).c_str());
}

void test_egg_ends_the_clip_and_each_egg_cycles_its_own_clips() {
  Harness h;
  h.content.eggs[EasterEggPattern::HAMMER_SINGLE] = {"h1.wav", "h2.wav"};
  h.content.eggs[EasterEggPattern::TEAM_EFFORT] = {"t1.wav", "t2.wav"};
  h.press(0);
  h.egg(EasterEggPattern::HAMMER_SINGLE);
  TEST_ASSERT_TRUE(h.logged("\"end\":\"egg\""));
  TEST_ASSERT_EQUAL(1, h.eggState.patternLoopIndex[(int)EasterEggPattern::HAMMER_SINGLE]);
  TEST_ASSERT_EQUAL(0, h.eggState.patternLoopIndex[(int)EasterEggPattern::TEAM_EFFORT]);
  h.playback.notifyClipFinished();
  h.egg(EasterEggPattern::HAMMER_SINGLE);
  h.playback.notifyClipFinished();
  h.egg(EasterEggPattern::HAMMER_SINGLE);
  TEST_ASSERT_TRUE(h.logged("\"var\":\"h2.wav\""));
  TEST_ASSERT_EQUAL(1, h.eggState.patternLoopIndex[(int)EasterEggPattern::HAMMER_SINGLE]);
}

void test_standby_ends_the_clip_as_error() {
  Harness h;
  h.press(0);
  h.playback.enterStandby();
  TEST_ASSERT_TRUE(h.logged("\"end\":\"error\""));
  TEST_ASSERT_TRUE(h.logged("\"evt\":8"));
}

static const time_t BEFORE = parseIso8601Utc("2026-12-30T12:00:00Z");  // Wednesday
static const time_t NEW_YEAR = parseIso8601Utc("2027-01-01T12:00:00Z");  // Friday
static const time_t AFTER = parseIso8601Utc("2027-01-03T12:00:00Z");  // Sunday
static const time_t NEXT_FRIDAY = parseIso8601Utc("2027-01-08T12:00:00Z");

static ModeConfig newYearMode() {
  ModeConfig mode;
  parseModeConfigJson("{\"prepend\":true,\"timeWindows\":[{\"startDateTime\":\"2027-01-01T00:00:00Z\","
                      "\"endDateTime\":\"2027-01-02T23:59:59Z\"}]}", "new-year", mode);
  return mode;
}
static ModeConfig fridayMode() {
  ModeConfig mode;
  parseModeConfigJson("{\"priority\":99,\"timeWindows\":[{\"days\":[\"friday\"],\"startTime\":\"00:00\","
                      "\"endTime\":\"23:59\"}]}", "friday", mode);
  return mode;
}
// Type A has Friday and New Year clips, B only Friday clips, C neither
static void addSpecials(Harness& h) {
  h.content.types[0].variants.insert(h.content.types[0].variants.end(),
                                     {"friday/F1.wav", "new-year/N1.wav", "new-year/N2.wav"});
  h.content.types[0].modes = {fridayMode(), newYearMode()};
  h.content.types[1].variants.push_back("friday/G1.wav");
  h.content.types[1].modes = {fridayMode()};
}

void test_prepend_mode_plays_its_clips_then_the_defaults_and_wraps() {
  Harness h;
  addSpecials(h);
  h.content.types[0].modes = {newYearMode()};
  const char* order[] = {"new-year/N1.wav", "new-year/N2.wav", "default/A1.wav",
                         "default/A2.wav", "default/A3.wav", "new-year/N1.wav"};
  for (const char* clip : order) TEST_ASSERT_EQUAL_STRING(clip, h.press(0, NEW_YEAR).c_str());
  TEST_ASSERT_TRUE(h.logged("\"evt\":4,\"type\":\"A\",\"mode\":\"new-year\""));
  TEST_ASSERT_FALSE(h.logged("\"evt\":14"));
}

void test_log_tells_same_named_clips_apart() {
  Harness h;
  h.content.types[0].variants = {"default/01.wav", "new-year/01.wav"};
  h.content.types[0].modes = {newYearMode()};
  h.press(0, NEW_YEAR);
  h.press(0, NEW_YEAR);
  h.playback.notifyClipFinished();
  std::string log = h.log();
  for (const char* var : {"\"var\":\"new-year/01.wav\"", "\"var\":\"default/01.wav\""}) {
    TEST_ASSERT_TRUE(log.find(var) != std::string::npos);
  }
}

void test_default_clips_go_on_where_they_were_left() {
  Harness h;
  addSpecials(h);
  h.content.types[0].modes = {newYearMode()};
  TEST_ASSERT_EQUAL_STRING("default/A1.wav", h.press(0, BEFORE).c_str());
  h.press(2, BEFORE);
  // The added clips come first, then the defaults from the next one on
  for (const char* clip : {"new-year/N1.wav", "new-year/N2.wav", "default/A2.wav"})
    TEST_ASSERT_EQUAL_STRING(clip, h.press(0, NEW_YEAR).c_str());
  // C has no New Year folder: another button's window changes nothing for it
  TEST_ASSERT_EQUAL_STRING("default/C2.wav", h.press(2, NEW_YEAR).c_str());
  TEST_ASSERT_EQUAL_STRING("default/A3.wav", h.press(0, AFTER).c_str());
}

// Friday replaces the defaults of B. They go on afterwards, and Friday starts over.
void test_defaults_go_on_after_a_replacing_mode() {
  Harness h;
  addSpecials(h);
  TEST_ASSERT_EQUAL_STRING("default/B1.wav", h.press(1, BEFORE).c_str());
  TEST_ASSERT_EQUAL_STRING("friday/G1.wav", h.press(1, NEXT_FRIDAY).c_str());
  TEST_ASSERT_EQUAL_STRING("default/B2.wav", h.press(1, NEXT_FRIDAY + 86400).c_str());
}

void test_prepend_mode_without_clips_plays_the_defaults() {
  Harness h;
  h.content.types[0].modes = {newYearMode()};
  TEST_ASSERT_EQUAL_STRING("default/A1.wav", h.press(0, NEW_YEAR).c_str());
  TEST_ASSERT_EQUAL_STRING("default/A2.wav", h.press(0, NEW_YEAR).c_str());
  TEST_ASSERT_TRUE(h.logged("\"evt\":14,\"type\":\"A\",\"mode\":\"new-year\""));
}

// An egg folder follows the rules of a button folder. Its normal clips are directly in it.
static const char* const SECRET_CLIPS[] = {"S1.wav", "S2.wav"};
static std::string eggPlays(Harness& h, time_t at) {
  return h.egg(EasterEggPattern::SECRET_BUTTON, at).substr(strlen("/audio/easter-egg/SECRET_BUTTON/"));
}
static void addSecret(Harness& h, ModeConfig mode) {
  h.content.eggs[EasterEggPattern::SECRET_BUTTON] = {SECRET_CLIPS[0], SECRET_CLIPS[1], mode.modeName + "/N1.wav"};
  h.content.eggModes[EasterEggPattern::SECRET_BUTTON] = {mode};
}
static void expectEggClips(Harness& h, time_t at, std::initializer_list<const char*> clips) {
  for (const char* clip : clips) TEST_ASSERT_EQUAL_STRING(clip, eggPlays(h, at).c_str());
}

void test_egg_modes_add_before_add_after_and_replace() {
  Harness before, after, replace;
  addSecret(before, newYearMode());
  expectEggClips(before, NEW_YEAR, {"new-year/N1.wav", "S1.wav", "S2.wav", "new-year/N1.wav"});

  ModeConfig append;
  parseModeConfigJson("{\"append\":true,\"timeWindows\":[{\"startDateTime\":\"2027-01-01T00:00:00Z\","
                      "\"endDateTime\":\"2027-01-02T23:59:59Z\"}]}", "new-year", append);
  addSecret(after, append);
  expectEggClips(after, NEW_YEAR, {"S1.wav", "S2.wav", "new-year/N1.wav", "S1.wav"});
  TEST_ASSERT_TRUE(after.logged("\"var\":\"new-year/N1.wav\""));

  addSecret(replace, fridayMode());
  expectEggClips(replace, NEXT_FRIDAY, {"friday/N1.wav", "friday/N1.wav"});
}

void test_egg_mode_clips_stay_silent_outside_their_window() {
  Harness h;
  addSecret(h, newYearMode());
  expectEggClips(h, BEFORE, {"S1.wav", "S2.wav", "S1.wav"});
  expectEggClips(h, NEW_YEAR, {"new-year/N1.wav"});
  expectEggClips(h, AFTER, {"S1.wav", "S2.wav"});
  // No clock: only the normal clips
  expectEggClips(h, 0, {"S1.wav", "S2.wav", "S1.wav"});
}

void test_egg_with_only_a_closed_mode_has_no_clip() {
  Harness h;
  h.content.eggs[EasterEggPattern::SECRET_BUTTON] = {"new-year/N1.wav"};
  h.content.eggModes[EasterEggPattern::SECRET_BUTTON] = {newYearMode()};
  TEST_ASSERT_EQUAL_STRING("", h.egg(EasterEggPattern::SECRET_BUTTON, BEFORE).c_str());
}

void test_append_mode_on_a_button_plays_after_the_defaults() {
  Harness h;
  addSpecials(h);
  h.content.types[0].modes = {newYearMode()};
  h.content.types[0].modes[0].append = true;
  const char* order[] = {"default/A1.wav", "default/A2.wav", "default/A3.wav", "new-year/N1.wav", "new-year/N2.wav"};
  for (const char* clip : order) TEST_ASSERT_EQUAL_STRING(clip, h.press(0, NEW_YEAR).c_str());
}

static ModeConfig nightMode(int priority) {
  ModeConfig mode;
  std::string json = "{\"prepend\":true,\"priority\":" + std::to_string(priority) +
                     ",\"startTime\":\"11:00\",\"endTime\":\"13:00\"}";
  parseModeConfigJson(json.c_str(), "night", mode);
  return mode;
}

void test_adding_modes_stack_by_priority() {
  Harness low, high;
  for (Harness* h : {&low, &high}) {
    h->content.types[0].variants = {"default/A1.wav", "new-year/N1.wav", "night/E1.wav"};
  }
  low.content.types[0].modes = {nightMode(0), newYearMode()};
  low.content.types[0].modes[1].timeWindows[0].priority = 5;
  high.content.types[0].modes = {nightMode(9), newYearMode()};
  for (const char* clip : {"new-year/N1.wav", "night/E1.wav", "default/A1.wav", "new-year/N1.wav"})
    TEST_ASSERT_EQUAL_STRING(clip, low.press(0, NEW_YEAR).c_str());
  for (const char* clip : {"night/E1.wav", "new-year/N1.wav", "default/A1.wav"})
    TEST_ASSERT_EQUAL_STRING(clip, high.press(0, NEW_YEAR).c_str());
  // One closes, the other stays: the list is new and starts over
  TEST_ASSERT_EQUAL_STRING("new-year/N1.wav", low.press(0, NEW_YEAR + 7200).c_str());
  TEST_ASSERT_EQUAL_STRING("default/A1.wav", low.press(0, NEW_YEAR + 7200).c_str());
}

void test_replacing_mode_shuts_out_adding_ones() {
  Harness h;
  addSpecials(h);  // New Year's Day is a Friday
  for (const char* clip : {"friday/F1.wav", "friday/F1.wav"})
    TEST_ASSERT_EQUAL_STRING(clip, h.press(0, NEW_YEAR).c_str());
}

// Outlives a Harness, like the flash outlives a power cut
class MemoryPositionStore : public PositionStore {
public:
  std::map<std::string, std::string> values;
  std::string load(const std::string& key) override { return values[key]; }
  void save(const std::string& key, const std::string& value) override {
    TEST_ASSERT_LESS_OR_EQUAL(15, key.size());
    values[key] = value;
  }
};

void test_positions_survive_a_power_cut() {
  MemoryPositionStore flash;
  {
    Harness h(&flash);
    h.press(0);
    h.press(0);
    h.press(1);
  }
  Harness h(&flash);
  TEST_ASSERT_EQUAL_STRING("default/A3.wav", h.press(0).c_str());
  TEST_ASSERT_EQUAL_STRING("default/B2.wav", h.press(1).c_str());
  TEST_ASSERT_EQUAL_STRING("default/C1.wav", h.press(2).c_str());
  TEST_ASSERT_EQUAL_STRING("default/A1.wav", h.press(0).c_str());
}

void test_positions_follow_the_clip_when_the_card_changed() {
  MemoryPositionStore flash;
  {
    Harness h(&flash);
    h.press(0);  // A2 is next
    h.press(1);
    h.press(1);  // B3 is next
  }
  Harness h(&flash);
  auto& a = h.content.types[0].variants;
  a.insert(a.begin(), "default/A0.wav");
  h.content.types[1].variants = {"default/B1.wav"};  // B3 is gone, and its place too
  TEST_ASSERT_EQUAL_STRING("default/A2.wav", h.press(0).c_str());
  TEST_ASSERT_EQUAL_STRING("default/B1.wav", h.press(1).c_str());
  TEST_ASSERT_EQUAL_STRING("default/B1.wav", h.press(1).c_str());
}

void test_position_in_a_time_window_that_closed_goes_on_in_the_defaults() {
  MemoryPositionStore flash;
  {
    Harness h(&flash);
    addSpecials(h);
    h.press(0, 0);               // A1, outside every window
    h.press(0, NEW_YEAR);        // In the friday folder
  }
  Harness h(&flash);
  addSpecials(h);
  TEST_ASSERT_EQUAL_STRING("default/A2.wav", h.press(0, 0).c_str());
}

void test_broken_saved_positions_start_at_the_first_clip() {
  MemoryPositionStore flash;
  {
    Harness h(&flash);
    h.press(0);
  }
  for (auto& entry : flash.values) entry.second = "9\nx";
  Harness h(&flash);
  TEST_ASSERT_EQUAL_STRING("default/A1.wav", h.press(0).c_str());
}

void test_egg_positions_survive_a_power_cut() {
  MemoryPositionStore flash;
  auto withEgg = [](Harness& h) { h.content.eggs[EasterEggPattern::SOS_MORSE] = {"1.wav", "2.wav", "3.wav"}; };
  {
    Harness h(&flash);
    withEgg(h);
    h.egg(EasterEggPattern::SOS_MORSE);
  }
  Harness h(&flash);
  withEgg(h);
  TEST_ASSERT_TRUE(h.egg(EasterEggPattern::SOS_MORSE).find("2.wav") != std::string::npos);
  TEST_ASSERT_TRUE(h.egg(EasterEggPattern::SOS_MORSE).find("3.wav") != std::string::npos);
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
  RUN_TEST(test_prepend_mode_plays_its_clips_then_the_defaults_and_wraps);
  RUN_TEST(test_log_tells_same_named_clips_apart);
  RUN_TEST(test_default_clips_go_on_where_they_were_left);
  RUN_TEST(test_defaults_go_on_after_a_replacing_mode);
  RUN_TEST(test_prepend_mode_without_clips_plays_the_defaults);
  RUN_TEST(test_egg_modes_add_before_add_after_and_replace);
  RUN_TEST(test_egg_mode_clips_stay_silent_outside_their_window);
  RUN_TEST(test_egg_with_only_a_closed_mode_has_no_clip);
  RUN_TEST(test_append_mode_on_a_button_plays_after_the_defaults);
  RUN_TEST(test_adding_modes_stack_by_priority);
  RUN_TEST(test_replacing_mode_shuts_out_adding_ones);
  RUN_TEST(test_positions_survive_a_power_cut);
  RUN_TEST(test_positions_follow_the_clip_when_the_card_changed);
  RUN_TEST(test_position_in_a_time_window_that_closed_goes_on_in_the_defaults);
  RUN_TEST(test_broken_saved_positions_start_at_the_first_clip);
  RUN_TEST(test_egg_positions_survive_a_power_cut);
  return UNITY_END();
}
