#include <unity.h>
#include "TestSupport.h"
#include "ButtonEdgeProcessor.h"

struct Harness {
  ButtonEdgeProcessor processor;
  uint8_t ports[NUM_PCF8574_CHIPS] = {0xFF, 0xFF, 0xFF};
  ButtonEdge edges[ButtonEdgeProcessor::MAX_EDGES];
  size_t count = 0;

  explicit Harness(uint8_t buttons = 10) {
    resetTestGlobals();
    processor.begin(buttons, ports, millis());
  }
  size_t set(uint8_t chip, uint8_t port, bool down, uint32_t afterMs = 100) {
    FakeClock::advance(afterMs);
    if (down) ports[chip] &= ~(1 << port);
    else ports[chip] |= (1 << port);
    return read();
  }
  size_t read() {
    count = processor.update(ports, millis(), edges);
    return count;
  }
};

void setUp() {}
void tearDown() {}

void test_press_then_release_with_hold_time() {
  Harness h;
  TEST_ASSERT_EQUAL(1, h.set(0, 2, true));
  TEST_ASSERT_TRUE(h.edges[0].pressed);
  TEST_ASSERT_EQUAL(2, h.edges[0].button);
  TEST_ASSERT_EQUAL(1, h.set(0, 2, false, 640));
  TEST_ASSERT_FALSE(h.edges[0].pressed);
  TEST_ASSERT_EQUAL(640, h.edges[0].holdMs);
  TEST_ASSERT_FALSE(h.edges[0].locked);
}

void test_second_chip_and_secret_button_map_to_their_ids() {
  Harness h;
  h.set(1, 0, true);  // Chip 0 has 7 buttons (P7 is secret)
  TEST_ASSERT_EQUAL(7, h.edges[0].button);
  h.set(EASTER_EGG_CHIP, EASTER_EGG_PORT, true);
  TEST_ASSERT_EQUAL(PIN_EASTER_EGG, h.edges[0].button);
}

void test_ports_beyond_the_button_count_are_ignored() {
  Harness h(3);
  TEST_ASSERT_EQUAL(0, h.set(0, 4, true));
}

void test_bounce_is_held_back_and_picked_up_on_the_next_read() {
  Harness h;
  h.set(0, 0, true);
  TEST_ASSERT_EQUAL(0, h.set(0, 0, false, 20));
  TEST_ASSERT_TRUE(h.processor.hasPendingChange());
  FakeClock::advance(40);
  TEST_ASSERT_EQUAL(1, h.read());
  TEST_ASSERT_FALSE(h.processor.hasPendingChange());
}

void test_already_pressed_at_boot_makes_no_edge() {
  resetTestGlobals();
  Harness h;
  h.ports[0] = 0xFE;
  h.processor.begin(3, h.ports, millis());
  TEST_ASSERT_EQUAL(0, h.read());
}

void test_lockout_marks_presses_inside_it_and_ends_on_time() {
  Harness h;
  h.set(0, 0, true);
  h.processor.lockout(millis());
  h.set(0, 0, false, 100);
  TEST_ASSERT_TRUE(h.edges[0].locked);  // Released inside
  h.set(0, 1, true, 100);
  h.set(0, 1, false, g_tuning.eggLockoutMs);
  TEST_ASSERT_TRUE(h.edges[0].locked);  // Pressed inside, released after
  h.set(0, 1, true, 100);
  TEST_ASSERT_FALSE(h.edges[0].locked);
}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_press_then_release_with_hold_time);
  RUN_TEST(test_second_chip_and_secret_button_map_to_their_ids);
  RUN_TEST(test_ports_beyond_the_button_count_are_ignored);
  RUN_TEST(test_bounce_is_held_back_and_picked_up_on_the_next_read);
  RUN_TEST(test_already_pressed_at_boot_makes_no_edge);
  RUN_TEST(test_lockout_marks_presses_inside_it_and_ends_on_time);
  return UNITY_END();
}
