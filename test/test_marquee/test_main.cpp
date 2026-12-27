#include <unity.h>
#include "TestSupport.h"
#include <cstring>
#include "Marquee.h"
#include "Splashes.h"

void setUp() {}
void tearDown() {}

void test_text_that_fits_stays() {
  for (uint32_t ms : {0u, 5000u, 4000000000u}) TEST_ASSERT_EQUAL(0, Marquee::loopX(128, ms));
}

void test_long_text_goes_round_and_is_never_away() {
  const int width = 200, round = width + Marquee::GAP;
  TEST_ASSERT_EQUAL(0, Marquee::loopX(width, Marquee::WAIT_MS - 1));
  int before = 0, rounds = 0;
  for (uint32_t ms = Marquee::WAIT_MS; ms < 60000; ms += 20) {
    int x = Marquee::loopX(width, ms);
    TEST_ASSERT_TRUE(x + width > 0 || x + round < Marquee::SCREEN_WIDTH);  // One of the two copies shows
    if (x > before) {
      TEST_ASSERT_TRUE(x + round - before - round >= round - 1);  // The next copy takes over where it was
      rounds++;
    } else {
      TEST_ASSERT_TRUE(before - x <= 1);  // No jumps
    }
    before = x;
  }
  TEST_ASSERT_TRUE(rounds >= 9);
}

void test_a_passing_line_starts_and_ends_outside() {
  TEST_ASSERT_EQUAL(128, Marquee::passX(0));
  TEST_ASSERT_FALSE(Marquee::hasPassed(50, 3900));
  TEST_ASSERT_TRUE(Marquee::hasPassed(50, 4000));  // 178 pixels at 45 a second
}

void test_splashes_fit_the_buffer_and_the_font() {
  for (const char* splash : SPLASHES) {
    TEST_ASSERT_TRUE(strlen(splash) > 0 && strlen(splash) < 100);
    for (const char* letter = splash; *letter; letter++) TEST_ASSERT_TRUE_MESSAGE((unsigned char)*letter >= 32 && (unsigned char)*letter < 127, splash);
  }
}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_text_that_fits_stays);
  RUN_TEST(test_long_text_goes_round_and_is_never_away);
  RUN_TEST(test_a_passing_line_starts_and_ends_outside);
  RUN_TEST(test_splashes_fit_the_buffer_and_the_font);
  return UNITY_END();
}
