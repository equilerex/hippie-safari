// Feature scenarios: the whole interaction path, plus a 12 hour soak.
#include <unity.h>
#include <cstdlib>
#include "Scenario.h"
#include "ModeConfigParser.h"

void setUp() {}
void tearDown() {}

void test_presses_walk_clips_and_survive_other_buttons() {
  Scenario s;
  s.click(0);
  s.expectPlaying("A1");
  s.wait(500);  // Past the gesture gap
  s.click(1);
  s.expectPlaying("B1");
  s.wait(3000);  // Clip ends
  s.expectSilent();
  s.click(0);
  s.expectPlaying("A2");
  s.wait(500);
  s.click(0);
  s.expectPlaying("A3");
  s.wait(500);
  s.click(0);
  s.expectPlaying("A1");
  TEST_ASSERT_EQUAL(1, s.logged({"\"evt\":3", "\"end\":\"done\""}));
  TEST_ASSERT_EQUAL(3, s.logged({"\"evt\":3", "\"end\":\"click\""}));
  TEST_ASSERT_EQUAL(5, s.logged({"\"evt\":13"}));
  s.expectNoLinger();
}

void test_long_press_is_logged_but_plays_nothing() {
  Scenario s;
  s.hold(0, 1500);
  s.wait(500);
  s.expectSilent();
  TEST_ASSERT_EQUAL(1, s.logged({"\"evt\":13", "\"btn\":0", "\"hold\":1500"}));
  s.expectNoLinger();
}

void test_bounce_inside_debounce_is_one_press_and_late_release_is_not_lost() {
  Scenario s;
  s.press(0);
  s.wait(20);
  s.release(0);  // Inside buttonDebounceMs, no further interrupt
  s.wait(100);
  s.expectPlaying("A1");
  TEST_ASSERT_EQUAL(1, s.logged({"\"evt\":13"}));
  s.expectNoLinger();
}

void test_completing_release_plays_the_egg_not_the_clip() {
  Scenario s;
  s.click(0);
  s.click(1);
  s.click(2);
  s.expectEgg(EasterEggPattern::ASCENDING_SWEEP);
  TEST_ASSERT_EQUAL(2, s.logged({"\"evt\":2"}));  // A and B, never C
  TEST_ASSERT_EQUAL(1, s.logged({"\"evt\":11", "\"at\":\"release\""}));
  TEST_ASSERT_EQUAL(1, s.logged({"\"evt\":3", "\"end\":\"egg\""}));
  s.expectNoLinger();
}

void test_egg_without_a_clip_leaves_the_click_alone() {
  Scenario s;
  s.content.eggs.clear();
  s.click(0);
  s.click(1);
  s.click(2);
  s.expectPlaying("C1");
  TEST_ASSERT_EQUAL(0, s.eggsTotal());
  s.click(0);  // No lockout either
  s.expectPlaying("A2");
  s.expectNoLinger();
}

void test_settle_egg_interrupts_the_last_clip() {
  Scenario s;
  s.click(0);
  s.click(1);
  s.click(0);
  s.click(1, 80, 0);
  s.expectPlaying("B2");
  s.wait(g_tuning.gestureGapMs + 50);
  s.expectEgg(EasterEggPattern::MULTI_CLICK);
  TEST_ASSERT_EQUAL(1, s.logged({"\"evt\":11", "\"at\":\"settle\""}));
  TEST_ASSERT_EQUAL(1, s.logged({"\"evt\":3", "\"end\":\"egg\""}));
  s.expectNoLinger();
}

static void pressTogether(Scenario& s, uint8_t first, uint8_t second) {
  s.press(first);
  s.press(second);
  s.wait(80);
  s.release(first);
  s.wait(60);  // The first release starts a clip, the shrug has to stop it
  s.release(second);
  s.wait(10);
}

void test_first_and_last_button_together_shrug() {
  const uint8_t pairs[][2] = {{0, 2}, {2, 0}};
  for (auto& pair : pairs) {
    Scenario s;
    s.audio.clipMs = 5000;  // Outlasts the presses during the lockout
    TEST_ASSERT_EQUAL(3, s.buttons);
    pressTogether(s, pair[0], pair[1]);
    s.expectEgg(EasterEggPattern::SHRUG);
    TEST_ASSERT_EQUAL_MESSAGE(0, s.display.screen.rfind("shrug Shrug: ", 0), s.display.screen.c_str());
    TEST_ASSERT_EQUAL(1, s.logged({"\"evt\":2"}));
    TEST_ASSERT_EQUAL(1, s.logged({"\"evt\":3", "\"end\":\"egg\""}));
    TEST_ASSERT_EQUAL(1, s.logged({"\"evt\":11", "\"egg\":13", "\"at\":\"release\"", "\"shrug\":true"}));
    for (int i = 0; i < 10; i++) s.click(i % 3);  // No other egg or clip gets in
    s.expectPlaying("SHRUG");
    TEST_ASSERT_EQUAL(1, s.eggsTotal());
    s.wait(5000);
    TEST_ASSERT_EQUAL(1, s.eggsTotal());
    s.expectNoLinger();
  }
}

void test_shrug_leaves_the_clips_of_a_fast_pair_alone() {
  Scenario s;
  s.content.eggs[EasterEggPattern::FAST_CLICK_PAIR] = {"P1.wav", "P2.wav"};
  pressTogether(s, 0, 1);
  s.wait(g_tuning.gestureGapMs + 50);
  s.expectPlaying("P1");
  s.wait(8000);
  pressTogether(s, 0, 2);
  s.expectPlaying("SHRUG");
  s.wait(8000);
  pressTogether(s, 0, 1);
  s.wait(g_tuning.gestureGapMs + 50);
  s.expectPlaying("P2");
  TEST_ASSERT_EQUAL(1, s.logged({"\"evt\":11", "\"shrug\":true"}));
}

void test_shrug_without_its_own_clip_plays_one_of_a_fast_pair() {
  Scenario s;
  s.content.eggs.erase(EasterEggPattern::SHRUG);
  pressTogether(s, 0, 2);
  s.expectEgg(EasterEggPattern::FAST_CLICK_PAIR);
  TEST_ASSERT_EQUAL_MESSAGE(0, s.display.screen.rfind("shrug Two at once: ", 0), s.display.screen.c_str());
  TEST_ASSERT_EQUAL(1, s.logged({"\"evt\":11", "\"egg\":6", "\"shrug\":true"}));
}

void test_presses_around_a_shrug_on_ten_buttons() {
  Scenario s(10);
  s.audio.clipMs = 30000;
  pressTogether(s, 0, 9);
  s.expectEgg(EasterEggPattern::SHRUG);
  int clips = s.logged({"\"evt\":2"});

  s.wait(1000);
  pressTogether(s, 9, 0);  // The same again, a normal pair and the secret button: all ignored
  pressTogether(s, 3, 4);
  s.click(PIN_EASTER_EGG);
  s.expectEgg(EasterEggPattern::SHRUG);

  s.press(5);  // Down before the lock ends, up after it
  s.wait(g_tuning.eggLockoutMs);
  s.release(5);
  s.wait(1000);
  s.expectEgg(EasterEggPattern::SHRUG);
  TEST_ASSERT_EQUAL(clips, s.logged({"\"evt\":2"}));

  s.click(4);  // After the lock a click ends it, like any egg
  s.expectPlaying("E1");
  TEST_ASSERT_EQUAL(1, s.logged({"\"evt\":12", "\"egg\":13", "\"end\":\"click\""}));
  s.wait(1000);

  pressTogether(s, 9, 0);  // And it can come again
  s.expectPlaying("SHRUG");
  s.wait(500);
  s.expectNoLinger();
}

void test_a_third_button_makes_it_no_shrug() {
  Scenario s(10);
  s.press(0);
  s.press(9);
  s.wait(80);
  s.release(0);
  s.latch(9, false);
  s.latch(4, true);  // Down in the read that sees the last release
  s.readPorts();
  s.wait(80);
  s.release(4);
  s.wait(1000);
  TEST_ASSERT_EQUAL(0, s.eggsTotal());
  s.expectPlaying("E1");
  s.expectNoLinger();
}

void test_shrug_with_both_releases_in_one_read() {
  Scenario s(10);
  s.latch(0, true);
  s.latch(9, true);
  s.readPorts();
  s.wait(80);
  s.audio.advanceOnPlayMs = 120;  // Opening the file takes time
  s.latch(0, false);
  s.latch(9, false);
  s.readPorts();
  s.wait(1000);
  s.expectEgg(EasterEggPattern::SHRUG);
}

void test_shrug_clip_that_does_not_open_locks_nothing() {
  Scenario s(10);
  s.press(0);
  s.press(9);
  s.wait(80);
  s.release(0);
  s.wait(60);
  s.audio.failPlay = true;
  s.release(9);
  s.audio.failPlay = false;
  s.wait(100);
  TEST_ASSERT_EQUAL(0, s.eggsTotal());
  s.click(4);
  s.expectPlaying("E1");
}

void test_hold_egg_fires_while_held() {
  Scenario s;
  s.press(0);
  s.wait(g_tuning.longHoldMs + 100);
  s.expectEgg(EasterEggPattern::LONG_HOLD_SUSTAINED);
  TEST_ASSERT_EQUAL(1, s.logged({"\"evt\":11", "\"at\":\"hold\""}));
  s.release(0);
  TEST_ASSERT_EQUAL(0, s.logged({"\"evt\":13", "\"lock\":true"}));
  s.wait(8000);
  TEST_ASSERT_EQUAL(1, s.eggsTotal());
  s.expectNoLinger();
}

void test_hammer_plays_on_the_tenth_release_and_later_taps_are_ignored() {
  Scenario s;
  s.audio.clipMs = 5000;  // Outlasts the taps during the lockout
  for (int i = 0; i < 10; i++) s.click(0);
  s.expectEgg(EasterEggPattern::HAMMER_SINGLE);
  TEST_ASSERT_EQUAL(9, s.logged({"\"evt\":2"}));  // No clip on the 10th
  for (int i = 0; i < 12; i++) s.click(i % 2);    // Inside the lockout
  s.expectPlaying("HAMMER_SINGLE");
  TEST_ASSERT_EQUAL(9, s.logged({"\"evt\":2"}));
  TEST_ASSERT_TRUE(s.logged({"\"evt\":13", "\"lock\":true"}) >= 10);
  s.wait(3000);
  TEST_ASSERT_EQUAL(1, s.eggsTotal());
  s.expectNoLinger();
}

void test_chaos_plays_on_the_twelfth_release() {
  Scenario s;
  const uint8_t order[] = {0, 2, 1, 1, 0, 2, 2, 0, 1, 2, 0, 1};
  for (uint8_t button : order) s.click(button);
  s.expectEgg(EasterEggPattern::CHAOS_BURST);
  TEST_ASSERT_EQUAL(11, s.logged({"\"evt\":2"}));
  s.expectNoLinger();
}

void test_secret_button_does_not_lock_out_buttons() {
  Scenario s;
  s.audio.clipMs = 10000;
  s.click(PIN_EASTER_EGG);
  s.expectEgg(EasterEggPattern::SECRET_BUTTON);
  TEST_ASSERT_EQUAL(1, s.logged({"\"evt\":11", "\"at\":\"press\""}));
  s.click(0);
  s.expectPlaying("A1");
  TEST_ASSERT_EQUAL(0, s.logged({"\"evt\":13", "\"btn\":0", "\"lock\":true"}));
  TEST_ASSERT_EQUAL(1, s.logged({"\"evt\":12", "\"end\":\"click\""}));
  s.expectNoLinger();
}

void test_click_after_the_lockout_interrupts_the_egg() {
  Scenario s;
  s.audio.clipMs = 10000;
  s.hold(0, g_tuning.longHoldMs + 100);
  s.expectEgg(EasterEggPattern::LONG_HOLD_SUSTAINED);
  s.click(0);
  s.expectPlaying("LONG_HOLD_SUSTAINED");
  s.wait(g_tuning.eggLockoutMs);
  s.click(0);
  s.expectPlaying("A1");
  TEST_ASSERT_EQUAL(1, s.logged({"\"evt\":12", "\"end\":\"click\""}));
  s.expectNoLinger();
}

void test_egg_that_finishes_on_its_own_is_logged_done() {
  Scenario s;
  s.click(PIN_EASTER_EGG);
  s.wait(3000);
  s.expectSilent();
  TEST_ASSERT_EQUAL(1, s.logged({"\"evt\":12", "\"end\":\"done\""}));
  TEST_ASSERT_EQUAL_STRING("standby", s.display.screen.c_str());
  s.expectNoLinger();
}

void test_clip_index_advances_for_every_press_of_a_gesture() {
  Scenario s;
  s.click(0);
  s.click(1);
  s.click(0);
  s.click(1);  // MULTI_CLICK on settle
  s.wait(5000);
  s.click(0);
  s.expectPlaying("A3");
  s.expectNoLinger();
}

void test_failed_playback_is_logged_as_error() {
  Scenario s;
  s.audio.failPlay = true;
  s.click(0);
  s.wait(500);
  s.expectSilent();
  TEST_ASSERT_EQUAL(0, s.logged({"\"evt\":2"}));
  TEST_ASSERT_EQUAL(1, s.logged({"\"evt\":3", "\"end\":\"error\""}));
  s.audio.failPlay = false;
  s.expectNoLinger();
}

void test_standby_recovers_when_the_card_returns() {
  Scenario s;
  s.content.cardPresent = false;
  s.state = SystemState::STANDBY;
  s.click(0);
  s.expectSilent();
  TEST_ASSERT_EQUAL_STRING("SD Card Error Recovery...", s.display.screen.c_str());
  s.content.cardPresent = true;
  s.wait(SD_RETRY_INTERVAL_MS + 100);
  TEST_ASSERT_EQUAL(1, s.recoveries);
  TEST_ASSERT_TRUE(s.state == SystemState::READY);
  TEST_ASSERT_EQUAL_STRING("standby", s.display.screen.c_str());
  TEST_ASSERT_EQUAL(1, s.logged({"\"evt\":6"}));
  s.click(0);
  s.expectPlaying("A1");
  s.expectNoLinger();
}

void test_degraded_logging_shows_a_brief_notice_only_when_idle() {
  Scenario s;
  s.sink.failOpen = true;
  s.click(0);
  s.wait(1000);
  s.coordinator.onWebAccess();  // Playing: nothing covers the screen
  TEST_ASSERT_EQUAL_STRING("playing A1.wav", s.display.screen.c_str());
  s.wait(30000);
  TEST_ASSERT_TRUE(s.logger.isDegraded(millis()));
  s.click(1);
  s.wait(2100);  // Clip ends
  TEST_ASSERT_EQUAL_STRING("Telemetry disabled", s.display.screen.c_str());
  s.wait(HEALTH_NOTICE_MS);
  TEST_ASSERT_EQUAL_STRING("standby", s.display.screen.c_str());
  s.coordinator.onWebAccess();
  TEST_ASSERT_EQUAL_STRING("Telemetry disabled", s.display.screen.c_str());
  char json[160];
  s.coordinator.healthJson(json, sizeof(json));
  TEST_ASSERT_NOT_NULL(strstr(json, "\"logger\":\"degraded\""));
}

void test_heartbeat_is_hourly_and_counts_presses() {
  Scenario s;
  s.click(0);
  s.click(1);
  s.wait(HEARTBEAT_INTERVAL_MS);
  TEST_ASSERT_EQUAL(1, s.logged({"\"evt\":16", "\"presses\":2", "\"fails\":0"}));
  s.wait(HEARTBEAT_INTERVAL_MS);
  TEST_ASSERT_EQUAL(1, s.logged({"\"evt\":16", "\"presses\":0"}));
  s.expectNoLinger();
}

// ---------------------------------------------------------------------------
// Settings: volume and speed while the secret button is held
// ---------------------------------------------------------------------------

struct SettingsScenario : Scenario {
  explicit SettingsScenario(uint8_t buttonCount = 5) : Scenario(buttonCount) {
    allowSettings();
    audio.clipMs = 20000;
  }
  void open() {
    press(PIN_EASTER_EGG);
    wait(3100);
  }
  void expectScreen(const char* text) { TEST_ASSERT_EQUAL_STRING(text, display.screen.c_str()); }
  // Everything inside the settings leaves no trace of a press or a clip
  void expectNoPresses() {
    TEST_ASSERT_EQUAL(0, logged({"\"evt\":2"}));
    TEST_ASSERT_EQUAL(1, eggsTotal());  // The clip of the secret button
    for (int b = 0; b < buttons; b++) TEST_ASSERT_EQUAL(0, logged({"\"evt\":13", "\"btn\":" + std::to_string(b)}));
  }
};

void test_settings_open_after_three_seconds() {
  SettingsScenario s;
  s.press(PIN_EASTER_EGG);
  s.wait(2900);
  s.expectEgg(EasterEggPattern::SECRET_BUTTON);
  TEST_ASSERT_TRUE(s.display.screen.find("egg ") == 0);
  s.wait(200);
  s.expectScreen("volume 70 speed 120");
  s.release(PIN_EASTER_EGG);
  TEST_ASSERT_TRUE(s.display.screen.find("egg ") == 0);  // The clip still plays
  TEST_ASSERT_EQUAL(1, s.logged({"\"evt\":13", "\"btn\":255", "\"set\":true"}));
  TEST_ASSERT_EQUAL(0, s.logged({"\"evt\":19"}) + s.logged({"\"evt\":20"}));
  s.expectNoLinger();
}

void test_settings_each_button_changes_one_value() {
  SettingsScenario s;
  s.open();
  s.click(0);
  s.expectScreen("volume 65 speed 120");
  s.click(1);
  s.click(1);
  s.expectScreen("volume 75 speed 120");
  s.click(2);
  s.expectScreen("volume 75 speed 110");
  s.click(3);
  s.click(3);
  s.expectScreen("volume 75 speed 130");
  s.click(4);
  s.expectScreen("volume 75 speed 130");
  TEST_ASSERT_EQUAL(0, s.logged({"\"evt\":20"}));  // Written when the button is let go
  s.release(PIN_EASTER_EGG);
  TEST_ASSERT_EQUAL(1, s.logged({"\"evt\":20", "\"volume\":75", "\"from\":70", "\"steps\":3", "\"by\":\"button\""}));
  TEST_ASSERT_EQUAL(1, s.logged({"\"evt\":19", "\"speed\":130", "\"from\":120", "\"steps\":3"}));
  s.expectNoPresses();
  s.expectNoLinger();
}

void test_settings_stop_at_the_limits() {
  SettingsScenario s;
  s.open();
  for (int i = 0; i < 20; i++) s.click(0);
  for (int i = 0; i < 20; i++) s.click(2);
  s.expectScreen("volume 15 speed 100");
  for (int i = 0; i < 20; i++) s.click(1);
  for (int i = 0; i < 20; i++) s.click(3);
  s.expectScreen("volume 100 speed 200");
  s.release(PIN_EASTER_EGG);
  TEST_ASSERT_EQUAL(1, s.logged({"\"evt\":20", "\"steps\":28"}));  // 11 down, 17 up
  TEST_ASSERT_EQUAL(1, s.logged({"\"evt\":19", "\"steps\":12"}));  // 2 down, 10 up
  s.expectNoPresses();
}

void test_settings_down_and_up_again_is_logged() {
  SettingsScenario s;
  s.open();
  s.click(0);
  s.click(1);
  s.release(PIN_EASTER_EGG);
  TEST_ASSERT_EQUAL(1, s.logged({"\"evt\":20", "\"volume\":70", "\"from\":70", "\"steps\":2"}));
}

void test_settings_secret_button_let_go_first() {
  SettingsScenario s;
  s.open();
  s.press(0);
  s.wait(100);
  s.release(PIN_EASTER_EGG);
  s.wait(100);
  s.release(0);
  s.wait(1000);
  s.expectNoPresses();
  s.expectEgg(EasterEggPattern::SECRET_BUTTON);
  s.click(0);
  TEST_ASSERT_EQUAL(1, s.logged({"\"evt\":2", "\"btn\":0"}));
  s.expectNoLinger();
}

void test_settings_secret_clip_plays_to_its_end() {
  SettingsScenario s;
  s.open();
  for (uint32_t waited = 0; waited < s.audio.clipMs; waited += 1000) {
    s.wait(1000);
    s.click(waited % 2000 ? 0 : 1);
  }
  s.expectSilent();
  TEST_ASSERT_EQUAL(1, s.logged({"\"evt\":12", "\"end\":\"done\""}));
  TEST_ASSERT_TRUE(s.display.screen.find("volume ") == 0);
  s.release(PIN_EASTER_EGG);
  s.expectScreen("standby");
  s.expectNoLinger();
}

void test_settings_button_held_from_before_does_nothing() {
  SettingsScenario s;
  s.wait(1000);
  s.press(PIN_EASTER_EGG);
  s.wait(2500);
  s.press(0);
  s.wait(4000);  // Long enough for LONG_HOLD_SUSTAINED
  s.release(0);
  s.wait(500);
  s.expectScreen("volume 70 speed 120");
  s.expectEgg(EasterEggPattern::SECRET_BUTTON);
  TEST_ASSERT_EQUAL(0, s.logged({"\"evt\":2"}));
  s.release(PIN_EASTER_EGG);
  s.expectNoLinger();
}

void test_settings_jammed_secret_button_gives_the_buttons_back() {
  SettingsScenario s;
  s.open();
  s.click(0);
  s.wait(30100);
  s.expectScreen("standby");
  TEST_ASSERT_EQUAL(1, s.logged({"\"evt\":20", "\"volume\":65"}));
  s.click(0);
  TEST_ASSERT_EQUAL(1, s.logged({"\"evt\":2", "\"btn\":0"}));
  s.wait(60000);
  TEST_ASSERT_EQUAL(65, s.settings.volumePercent);
  s.release(PIN_EASTER_EGG);
  TEST_ASSERT_EQUAL(1, s.logged({"\"evt\":13", "\"btn\":255", "\"set\":true"}));
  s.wait(500);
  s.open();
  s.expectScreen("volume 65 speed 120");
  s.release(PIN_EASTER_EGG);
  s.expectNoLinger();
}

void test_settings_need_a_press_outside_a_lockout() {
  SettingsScenario s;
  for (uint8_t b = 0; b < s.buttons; b++) s.click(b);  // ASCENDING_SWEEP
  s.press(PIN_EASTER_EGG);
  s.wait(5000);
  TEST_ASSERT_TRUE(s.display.screen.find("volume") == std::string::npos);
  s.release(PIN_EASTER_EGG);
  s.expectNoLinger();
}

void test_settings_not_there_without_access() {
  Scenario s(5);  // As on the web
  s.press(PIN_EASTER_EGG);
  s.wait(5000);
  TEST_ASSERT_TRUE(s.display.screen.find("volume") == std::string::npos);
  s.click(0);
  TEST_ASSERT_EQUAL(1, s.logged({"\"evt\":2", "\"btn\":0"}));
  s.release(PIN_EASTER_EGG);
  TEST_ASSERT_EQUAL(0, s.logged({"\"evt\":13", "\"set\":true"}));
}

void test_settings_with_fewer_than_four_buttons() {
  SettingsScenario s(2);
  s.open();
  s.click(0);
  s.click(1);
  s.click(1);
  s.expectScreen("volume 75 speed 120");
  s.release(PIN_EASTER_EGG);
  s.expectNoLinger();
}

// ---------------------------------------------------------------------------
// Soak: seeded random input, gestures included, over 12 simulated hours
// ---------------------------------------------------------------------------

static uint32_t randomBelow(uint32_t limit) { return (uint32_t)rand() % limit; }

static void randomInput(Scenario& s) {
  uint8_t button = randomBelow(s.buttons);
  switch (randomBelow(12)) {
    case 0: s.click(button, 60 + randomBelow(400), randomBelow(900)); break;
    case 1: for (int i = 0; i < 10; i++) s.click(button); break;                       // hammer
    case 2: for (uint8_t b = 0; b < s.buttons; b++) s.click(b); break;                 // sweep
    case 3: for (int i = 0; i < 9; i++) s.click(button, i / 3 == 1 ? 600 : 80); break;  // sos
    case 4: for (int i = 0; i < 20; i++) s.click(randomBelow(s.buttons), 40 + randomBelow(300), randomBelow(250)); break;
    case 5: s.hold(button, randomBelow(8000)); break;
    case 6:  // chord, sometimes held long enough for the hold eggs
      for (uint8_t b = 0; b < 2 + randomBelow(s.buttons - 1); b++) { s.press(b); s.wait(randomBelow(80)); }
      s.wait(randomBelow(7000));
      for (uint8_t b = 0; b < s.buttons; b++) { s.release(b); s.wait(randomBelow(60)); }
      break;
    case 7: s.click(PIN_EASTER_EGG); break;
    case 8: s.press(button); s.press(button); s.wait(randomBelow(40)); s.release(button); break;  // bounce
    case 9:  // settings, sometimes let go too early or in the wrong order
      s.press(PIN_EASTER_EGG);
      s.wait(randomBelow(6000));
      for (int i = 0; i < 6; i++) s.click(randomBelow(s.buttons));
      s.press(button);
      s.release(PIN_EASTER_EGG);
      s.wait(randomBelow(400));
      s.release(button);
      break;
    default: s.wait(randomBelow(60000)); break;
  }
  s.wait(randomBelow(2000));
}

void test_soak_12_hours() {
  Scenario s;
  s.allowSettings();
  srand(20261214);
  const uint32_t start = millis();
  uint32_t nextCheck = start + 60000;
  while (millis() - start < 12UL * 3600 * 1000) {
    randomInput(s);
    if (millis() < nextCheck) continue;
    nextCheck = millis() + 60000;
    TEST_ASSERT_TRUE_MESSAGE(s.audio.playingForMs() <= s.audio.clipMs + 100, "playback stuck");
    TEST_ASSERT_TRUE_MESSAGE(s.logger.getQueueSize() < MAX_LOG_QUEUE_SIZE, "queue full");
    TEST_ASSERT_TRUE_MESSAGE(s.logger.getQueueSize() == 0 ||
                             millis() - s.logger.getLastSuccessfulFlushMs() < LOG_STALE_MS, "no flush");
    TEST_ASSERT_TRUE(s.state == SystemState::READY);
  }
  TEST_ASSERT_TRUE_MESSAGE(s.eggsTotal() > 100, "soak should reach the eggs");
  s.expectNoLinger();
}

void test_broken_egg_file_is_not_a_skip() {
  Scenario s;
  s.click(0);
  s.audio.failPlay = true;
  s.press(PIN_EASTER_EGG);
  s.expectSilent();
  TEST_ASSERT_EQUAL(1, s.logged({"\"evt\":3", "\"end\":\"error\""}));
  TEST_ASSERT_EQUAL(0, s.logged({"\"evt\":3", "\"end\":\"egg\""}));
  TEST_ASSERT_EQUAL(0, s.eggsTotal());
  s.audio.failPlay = false;
  s.click(0);  // A failed egg must not leave the lockout up
  s.expectPlaying("A2");
}

void test_secret_press_is_logged() {
  Scenario s;
  s.hold(PIN_EASTER_EGG, 80);
  TEST_ASSERT_EQUAL(1, s.logged({"\"evt\":13", "\"btn\":255"}));
  TEST_ASSERT_EQUAL(0, s.logged({"\"evt\":13", "\"btn\":255", "\"lock\":true"}));
}

void test_press_that_holds_into_an_egg_is_not_flagged_locked() {
  Scenario s;
  s.hold(0, g_tuning.longHoldMs + 100);
  s.expectEgg(EasterEggPattern::LONG_HOLD_SUSTAINED);
  TEST_ASSERT_EQUAL(0, s.logged({"\"evt\":13", "\"lock\":true"}));
  s.click(1);  // Pressed during the lockout
  TEST_ASSERT_EQUAL(1, s.logged({"\"evt\":13", "\"btn\":1", "\"lock\":true"}));
}

void test_same_read_release_after_an_egg_stays_locked() {
  Scenario s;
  s.audio.clipMs = 10000;
  for (int i = 0; i < 11; i++) s.click(i % 2 == 0 ? 0 : 2);
  s.press(0);
  s.press(2);
  s.wait(80);
  s.latch(0, false);
  s.latch(2, false);
  s.audio.advanceOnPlayMs = 5;
  s.readPorts();
  s.expectEgg(EasterEggPattern::CHAOS_BURST);
  TEST_ASSERT_EQUAL(0, s.logged({"\"evt\":12", "\"end\":\"click\""}));
}

void test_lockout_does_not_return_when_the_clock_wraps() {
  Scenario s;
  s.hold(0, g_tuning.longHoldMs + 100);
  s.expectEgg(EasterEggPattern::LONG_HOLD_SUSTAINED);
  s.wait(g_tuning.eggLockoutMs + 100);
  FakeClock::advance(0xFFFFFFFFu - g_tuning.eggLockoutMs);  // Just short of one full wrap
  s.click(1);
  TEST_ASSERT_EQUAL(0, s.logged({"\"evt\":13", "\"btn\":1", "\"lock\":true"}));
}

void test_new_year_opens_and_closes_while_the_box_is_running() {
  Scenario s;
  s.content.types[0].variants.push_back("new-year/N1.wav");
  ModeConfig mode;
  TEST_ASSERT_TRUE(parseModeConfigJson(
      "{\"prepend\":true,\"timeWindows\":[{\"startDateTime\":\"2027-01-01T00:00:00Z\","
      "\"endDateTime\":\"2027-01-02T23:59:59Z\"}]}", "new-year", mode));
  s.content.types[0].modes.push_back(mode);

  s.rtc.time = parseIso8601Utc("2026-12-31T23:59:59Z");
  s.click(0);
  s.expectPlaying("A1");
  s.wait(500);
  s.click(1);
  s.wait(500);
  s.rtc.time += 1;
  s.click(0);
  s.expectPlaying("N1");
  s.wait(500);
  s.click(0);
  s.expectPlaying("A2");
  s.wait(500);
  s.click(1);
  s.expectPlaying("B2");
  s.wait(500);
  s.rtc.time = parseIso8601Utc("2027-01-03T00:00:00Z");
  s.click(0);
  s.expectPlaying("A3");
  s.wait(500);
  s.click(1);
  s.expectPlaying("B3");
  s.expectNoLinger();
}

void test_an_open_file_keeps_the_log_and_the_recovery_away_but_not_the_buttons() {
  Scenario s;
  s.coordinator.setCardBusy(true);
  s.click(0);
  s.expectPlaying("A1");
  s.audio.stop();
  s.wait(40000);
  TEST_ASSERT_TRUE(s.logger.getQueueSize() > 0);
  s.state = SystemState::STANDBY;
  s.wait(20000);
  TEST_ASSERT_EQUAL(0, s.recoveries);

  s.coordinator.setCardBusy(false);
  s.wait(20000);
  TEST_ASSERT_EQUAL(1, s.recoveries);
  TEST_ASSERT_EQUAL(0, s.logger.getQueueSize());
}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_presses_walk_clips_and_survive_other_buttons);
  RUN_TEST(test_long_press_is_logged_but_plays_nothing);
  RUN_TEST(test_bounce_inside_debounce_is_one_press_and_late_release_is_not_lost);
  RUN_TEST(test_completing_release_plays_the_egg_not_the_clip);
  RUN_TEST(test_egg_without_a_clip_leaves_the_click_alone);
  RUN_TEST(test_settle_egg_interrupts_the_last_clip);
  RUN_TEST(test_first_and_last_button_together_shrug);
  RUN_TEST(test_shrug_leaves_the_clips_of_a_fast_pair_alone);
  RUN_TEST(test_shrug_without_its_own_clip_plays_one_of_a_fast_pair);
  RUN_TEST(test_presses_around_a_shrug_on_ten_buttons);
  RUN_TEST(test_a_third_button_makes_it_no_shrug);
  RUN_TEST(test_shrug_with_both_releases_in_one_read);
  RUN_TEST(test_shrug_clip_that_does_not_open_locks_nothing);
  RUN_TEST(test_hold_egg_fires_while_held);
  RUN_TEST(test_hammer_plays_on_the_tenth_release_and_later_taps_are_ignored);
  RUN_TEST(test_chaos_plays_on_the_twelfth_release);
  RUN_TEST(test_secret_button_does_not_lock_out_buttons);
  RUN_TEST(test_click_after_the_lockout_interrupts_the_egg);
  RUN_TEST(test_egg_that_finishes_on_its_own_is_logged_done);
  RUN_TEST(test_clip_index_advances_for_every_press_of_a_gesture);
  RUN_TEST(test_failed_playback_is_logged_as_error);
  RUN_TEST(test_standby_recovers_when_the_card_returns);
  RUN_TEST(test_degraded_logging_shows_a_brief_notice_only_when_idle);
  RUN_TEST(test_heartbeat_is_hourly_and_counts_presses);
  RUN_TEST(test_settings_open_after_three_seconds);
  RUN_TEST(test_settings_each_button_changes_one_value);
  RUN_TEST(test_settings_stop_at_the_limits);
  RUN_TEST(test_settings_down_and_up_again_is_logged);
  RUN_TEST(test_settings_secret_button_let_go_first);
  RUN_TEST(test_settings_secret_clip_plays_to_its_end);
  RUN_TEST(test_settings_button_held_from_before_does_nothing);
  RUN_TEST(test_settings_jammed_secret_button_gives_the_buttons_back);
  RUN_TEST(test_settings_need_a_press_outside_a_lockout);
  RUN_TEST(test_settings_not_there_without_access);
  RUN_TEST(test_settings_with_fewer_than_four_buttons);
  RUN_TEST(test_soak_12_hours);
  RUN_TEST(test_broken_egg_file_is_not_a_skip);
  RUN_TEST(test_secret_press_is_logged);
  RUN_TEST(test_press_that_holds_into_an_egg_is_not_flagged_locked);
  RUN_TEST(test_same_read_release_after_an_egg_stays_locked);
  RUN_TEST(test_lockout_does_not_return_when_the_clock_wraps);
  RUN_TEST(test_an_open_file_keeps_the_log_and_the_recovery_away_but_not_the_buttons);
  RUN_TEST(test_new_year_opens_and_closes_while_the_box_is_running);
  return UNITY_END();
}
