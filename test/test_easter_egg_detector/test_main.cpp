#include <unity.h>
#include <vector>
#include "TestSupport.h"
#include "EasterEggDetectorImpl.h"

typedef EasterEggPattern Egg;

// Drives the detector the way the coordinator does: edges as they happen, and
// poll() every 10 ms. Default RuntimeTuning values (include/Config.h).
struct EggHarness {
  EasterEggDetectorImpl detector;
  std::vector<Egg> fired;

  explicit EggHarness(uint8_t buttonCount = 3) {
    resetTestGlobals();
    detector.initialize(buttonCount);
  }

  void take(Egg egg) {
    if (egg != Egg::NONE) fired.push_back(egg);
  }
  void press(uint8_t button) { take(detector.recordPress(button, millis())); }
  void release(uint8_t button) { take(detector.recordRelease(button, millis())); }
  void wait(uint32_t ms) {
    for (uint32_t elapsed = 0; elapsed < ms; elapsed += 10) {
      FakeClock::advance(10);
      take(detector.poll(millis()));
    }
  }
  void tap(uint8_t button, uint32_t holdMs = 80, uint32_t gapMs = 120) {
    press(button);
    wait(holdMs);
    release(button);
    wait(gapMs);
  }
  void settle() { wait(1000); }
  // Several buttons pressed spreadMs apart, held, then released together
  void chord(const std::vector<uint8_t>& buttons, uint32_t spreadMs, uint32_t holdMs) {
    for (size_t i = 0; i < buttons.size(); i++) {
      press(buttons[i]);
      if (i + 1 < buttons.size()) wait(spreadMs);
    }
    wait(holdMs);
    for (uint8_t button : buttons) release(button);
  }
  void sos(uint32_t dashMs = 600) {
    for (int i = 0; i < 9; i++) tap(0, (i >= 3 && i < 6) ? dashMs : 80);
  }
};

static const char* name(Egg egg) { return getEasterEggPatternName(egg); }

static void expectOnly(const EggHarness& h, Egg expected) {
  char message[160];
  snprintf(message, sizeof(message), "expected only %s, fired %u, first: %s", name(expected),
           (unsigned)h.fired.size(), h.fired.empty() ? "none" : name(h.fired[0]));
  TEST_ASSERT_TRUE_MESSAGE(h.fired.size() == 1 && h.fired[0] == expected, message);
}

static void expectNone(const EggHarness& h) {
  char message[120];
  snprintf(message, sizeof(message), "expected nothing, fired %s", h.fired.empty() ? "none" : name(h.fired[0]));
  TEST_ASSERT_TRUE_MESSAGE(h.fired.empty(), message);
}

void setUp() {}
void tearDown() {}

// ---------------------------------------------------------------------------
// Each pattern fires from its standard gesture
// ---------------------------------------------------------------------------

void test_secret_button_fires_on_press() {
  EggHarness h;
  h.press(PIN_EASTER_EGG);
  expectOnly(h, Egg::SECRET_BUTTON);
}

void test_ascending_sweep_fires_on_last_release() {
  EggHarness h;
  h.tap(0);
  h.tap(1);
  h.press(2);
  h.wait(80);
  TEST_ASSERT_TRUE(h.fired.empty());
  h.release(2);
  expectOnly(h, Egg::ASCENDING_SWEEP);
}

void test_descending_sweep_fires() {
  EggHarness h;
  h.tap(2);
  h.tap(1);
  h.tap(0);
  h.settle();
  expectOnly(h, Egg::DESCENDING_SWEEP);
}

void test_team_effort_fires() {
  EggHarness h;
  h.chord({0, 1, 2}, 20, 80);
  expectOnly(h, Egg::TEAM_EFFORT);
}

void test_fast_click_pair_fires_on_settle() {
  EggHarness h;
  h.chord({0, 1}, 30, 80);
  TEST_ASSERT_TRUE(h.fired.empty());
  h.settle();
  expectOnly(h, Egg::FAST_CLICK_PAIR);
}

void test_shrug_fires_on_last_release_in_both_orders() {
  for (uint8_t buttonCount : {3, 10}) {
    uint8_t last = buttonCount - 1;
    for (const std::vector<uint8_t>& pair : {std::vector<uint8_t>{0, last}, std::vector<uint8_t>{last, 0}}) {
      EggHarness h(buttonCount);
      h.chord(pair, 30, 80);
      expectOnly(h, Egg::SHRUG);
      h.settle();
      expectOnly(h, Egg::SHRUG);
    }
  }
}

void test_outer_buttons_apart_or_with_a_third_are_no_shrug() {
  EggHarness slow;
  slow.chord({0, 2}, 200, 80);
  slow.settle();
  expectNone(slow);

  EggHarness third(10);
  third.chord({0, 9, 4}, 20, 80);
  third.settle();
  expectNone(third);

  EggHarness held;
  held.chord({0, 2}, 30, 3100);
  expectOnly(held, Egg::MULTI_HOLD);

  EggHarness two(2);
  two.chord({0, 1}, 30, 80);
  expectOnly(two, Egg::TEAM_EFFORT);
}

void test_multi_click_fires_on_settle() {
  EggHarness h;
  for (int i = 0; i < 4; i++) h.tap(i % 2);
  TEST_ASSERT_TRUE(h.fired.empty());
  h.settle();
  expectOnly(h, Egg::MULTI_CLICK);
}

void test_hammer_fires_on_the_tenth_release() {
  EggHarness h;
  for (int i = 0; i < 9; i++) h.tap(0);
  TEST_ASSERT_TRUE(h.fired.empty());
  h.tap(0);
  expectOnly(h, Egg::HAMMER_SINGLE);
}

void test_sos_fires_on_the_ninth_release() {
  EggHarness h;
  h.sos();
  expectOnly(h, Egg::SOS_MORSE);
}

void test_long_hold_fires_once() {
  EggHarness h;
  h.press(0);
  h.wait(g_tuning.longHoldMs + 8000);
  h.release(0);
  h.settle();
  expectOnly(h, Egg::LONG_HOLD_SUSTAINED);
}

void test_multi_hold_fires_once() {
  EggHarness h;
  h.chord({0, 1}, 100, g_tuning.multiHoldMs + 4000);
  h.settle();
  expectOnly(h, Egg::MULTI_HOLD);
}

void test_chaos_fires_on_the_twelfth_press() {
  EggHarness h;
  const uint8_t order[] = {0, 2, 1, 1, 0, 2, 2, 0, 1, 2, 0};
  for (uint8_t button : order) h.tap(button);
  TEST_ASSERT_TRUE(h.fired.empty());
  h.tap(1);
  expectOnly(h, Egg::CHAOS_BURST);
}

// ---------------------------------------------------------------------------
// The four old conflicts
// ---------------------------------------------------------------------------

void test_grabbing_all_buttons_and_holding_is_all_held_not_a_sweep() {
  EggHarness h;
  h.chord({0, 1, 2}, 100, g_tuning.allButtonsHeldMs + 500);
  h.settle();
  expectOnly(h, Egg::ALL_BUTTONS_HELD);
}

void test_sos_with_a_short_dash_is_neither_sos_nor_hammer() {
  EggHarness h;
  h.sos(300);  // Longer than a dot, shorter than a dash
  h.settle();
  expectNone(h);
}

void test_nine_taps_and_a_dash_is_not_hammer() {
  EggHarness h;
  for (int i = 0; i < 9; i++) h.tap(0);
  h.tap(0, 600);
  h.settle();
  expectNone(h);
}

void test_eleven_presses_are_multi_click() {
  EggHarness h;
  for (int i = 0; i < 11; i++) h.tap((i / 2) % 2);
  h.settle();
  expectOnly(h, Egg::MULTI_CLICK);
}

void test_pause_before_a_sweep_makes_it_its_own_gesture() {
  EggHarness h;
  for (int i = 0; i < 3; i++) h.tap(0);
  h.wait(300);
  h.tap(0);
  h.tap(1);
  h.tap(2);
  expectOnly(h, Egg::ASCENDING_SWEEP);
}

void test_half_gesture_without_a_pause_is_drift() {
  EggHarness h;
  for (int i = 0; i < 3; i++) h.tap(0);
  h.tap(0);
  h.tap(1);
  h.tap(2);
  h.settle();
  expectOnly(h, Egg::MULTI_CLICK);
}

// ---------------------------------------------------------------------------
// Near misses
// ---------------------------------------------------------------------------

void test_hammer_one_tap_short() {
  EggHarness h;
  for (int i = 0; i < 9; i++) h.tap(0);
  h.settle();
  expectNone(h);
}

void test_sweep_out_of_order() {
  EggHarness h;
  h.tap(0);
  h.tap(2);
  h.tap(1);
  h.settle();
  expectNone(h);
}

void test_sweep_with_long_holds() {
  EggHarness h;
  for (uint8_t b = 0; b < 3; b++) h.tap(b, g_tuning.buttonClickMaxHoldMs + 100);
  h.settle();
  expectNone(h);
}

void test_sweep_pressed_as_a_chord_is_not_a_sweep() {
  EggHarness h(4);
  h.press(0);
  h.press(1);  // Same instant
  h.wait(80);
  h.release(0);
  h.release(1);
  h.wait(100);
  h.tap(2);
  h.tap(3);
  h.settle();
  for (Egg egg : h.fired) TEST_ASSERT_TRUE(egg != Egg::ASCENDING_SWEEP);
}

void test_long_hold_released_early() {
  EggHarness h;
  h.press(0);
  h.wait(g_tuning.longHoldMs - 300);
  h.release(0);
  h.settle();
  expectNone(h);
}

void test_slow_pair() {
  EggHarness h;
  h.chord({0, 1}, g_tuning.fastClickPairWindowMs + 100, 80);
  h.settle();
  expectNone(h);
}

void test_fast_pair_followed_by_more_presses() {
  EggHarness h;
  h.chord({0, 1}, 30, 80);
  h.wait(100);
  h.tap(0);  // Not 2: pair order 0,1 plus 2 is a sweep
  h.settle();
  expectNone(h);
}

void test_mash_with_one_long_click() {
  EggHarness h;
  for (int i = 0; i < 6; i++) h.tap(i % 2, i == 2 ? 500 : 80);
  h.settle();
  expectNone(h);
}

void test_single_click() {
  EggHarness h;
  h.tap(1);
  h.settle();
  expectNone(h);
}

void test_stray_press_drops_long_hold() {
  EggHarness h;
  h.press(0);
  h.wait(1000);
  h.tap(1);
  h.wait(g_tuning.longHoldMs + 1000);
  expectNone(h);
}

void test_stray_press_drops_multi_hold() {
  EggHarness h;
  h.press(0);
  h.wait(50);
  h.press(1);
  h.wait(1000);
  h.tap(2);
  h.wait(g_tuning.multiHoldMs);
  expectNone(h);
}

// ---------------------------------------------------------------------------
// Gesture boundaries
// ---------------------------------------------------------------------------

// Three taps, then a fourth after exactly `gap` ms: MULTI_CLICK only if joined
static size_t eggsAfterGap(uint32_t gap) {
  EggHarness h;
  for (int i = 0; i < 3; i++) h.tap(i % 2, 80, i < 2 ? 120 : 0);
  FakeClock::advance(gap);
  h.press(1);  // No poll in between: the press itself must split
  h.wait(80);
  h.release(1);
  h.settle();
  return h.fired.size();
}

void test_gap_boundary() {
  TEST_ASSERT_EQUAL(1, eggsAfterGap(299));
  TEST_ASSERT_EQUAL(0, eggsAfterGap(300));
}

void test_abandoned_gesture_does_not_fire_later() {
  EggHarness h;
  for (int i = 0; i < 4; i++) h.tap(0);
  h.wait(10000);
  h.tap(2);
  h.wait(5000);
  expectNone(h);
}

void test_releases_after_an_egg_start_nothing() {
  EggHarness h;
  h.press(0);
  h.wait(50);
  h.press(1);
  h.wait(g_tuning.multiHoldMs + 100);
  h.release(0);
  h.release(1);
  h.settle();
  expectOnly(h, Egg::MULTI_HOLD);
}

// ---------------------------------------------------------------------------
// A big box: sweeps longer than the chaos threshold
// ---------------------------------------------------------------------------

void test_14_button_ascending_sweep_is_not_chaos() {
  EggHarness h(14);
  for (uint8_t b = 0; b < 14; b++) h.tap(b);
  h.settle();
  expectOnly(h, Egg::ASCENDING_SWEEP);
}

void test_14_button_descending_sweep_is_not_chaos() {
  EggHarness h(14);
  for (int b = 13; b >= 0; b--) h.tap(b);
  h.settle();
  expectOnly(h, Egg::DESCENDING_SWEEP);
}

void test_stopped_sweep_prefix_settles_as_chaos() {
  EggHarness h(14);
  for (uint8_t b = 0; b < 12; b++) h.tap(b);
  TEST_ASSERT_TRUE(h.fired.empty());
  h.settle();
  expectOnly(h, Egg::CHAOS_BURST);
}

void test_14_button_drifted_sweep_is_chaos_on_that_press() {
  EggHarness h(14);
  for (uint8_t b = 0; b < 13; b++) h.tap(b);
  TEST_ASSERT_TRUE(h.fired.empty());
  h.tap(5);
  expectOnly(h, Egg::CHAOS_BURST);
}

void test_14_button_team_effort_is_not_chaos() {
  EggHarness h(14);
  std::vector<uint8_t> all;
  for (uint8_t b = 0; b < 14; b++) all.push_back(b);
  h.chord(all, 10, 80);
  h.settle();
  expectOnly(h, Egg::TEAM_EFFORT);
}

void test_invalid_button_is_ignored() {
  EggHarness h;
  h.tap(50);
  h.settle();
  expectNone(h);
}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_secret_button_fires_on_press);
  RUN_TEST(test_ascending_sweep_fires_on_last_release);
  RUN_TEST(test_descending_sweep_fires);
  RUN_TEST(test_team_effort_fires);
  RUN_TEST(test_fast_click_pair_fires_on_settle);
  RUN_TEST(test_shrug_fires_on_last_release_in_both_orders);
  RUN_TEST(test_outer_buttons_apart_or_with_a_third_are_no_shrug);
  RUN_TEST(test_multi_click_fires_on_settle);
  RUN_TEST(test_hammer_fires_on_the_tenth_release);
  RUN_TEST(test_sos_fires_on_the_ninth_release);
  RUN_TEST(test_long_hold_fires_once);
  RUN_TEST(test_multi_hold_fires_once);
  RUN_TEST(test_chaos_fires_on_the_twelfth_press);
  RUN_TEST(test_grabbing_all_buttons_and_holding_is_all_held_not_a_sweep);
  RUN_TEST(test_sos_with_a_short_dash_is_neither_sos_nor_hammer);
  RUN_TEST(test_nine_taps_and_a_dash_is_not_hammer);
  RUN_TEST(test_eleven_presses_are_multi_click);
  RUN_TEST(test_pause_before_a_sweep_makes_it_its_own_gesture);
  RUN_TEST(test_half_gesture_without_a_pause_is_drift);
  RUN_TEST(test_hammer_one_tap_short);
  RUN_TEST(test_sweep_out_of_order);
  RUN_TEST(test_sweep_with_long_holds);
  RUN_TEST(test_sweep_pressed_as_a_chord_is_not_a_sweep);
  RUN_TEST(test_long_hold_released_early);
  RUN_TEST(test_slow_pair);
  RUN_TEST(test_fast_pair_followed_by_more_presses);
  RUN_TEST(test_mash_with_one_long_click);
  RUN_TEST(test_single_click);
  RUN_TEST(test_stray_press_drops_long_hold);
  RUN_TEST(test_stray_press_drops_multi_hold);
  RUN_TEST(test_gap_boundary);
  RUN_TEST(test_abandoned_gesture_does_not_fire_later);
  RUN_TEST(test_releases_after_an_egg_start_nothing);
  RUN_TEST(test_14_button_ascending_sweep_is_not_chaos);
  RUN_TEST(test_14_button_descending_sweep_is_not_chaos);
  RUN_TEST(test_stopped_sweep_prefix_settles_as_chaos);
  RUN_TEST(test_14_button_drifted_sweep_is_chaos_on_that_press);
  RUN_TEST(test_14_button_team_effort_is_not_chaos);
  RUN_TEST(test_invalid_button_is_ignored);
  return UNITY_END();
}
