#include <unity.h>
#include "TestSupport.h"
#include <cstring>
#include "Marquee.h"
#include "Splashes.h"

void setUp() {}
void tearDown() {}

void test_text_that_fits_stays() {
  for (uint32_t ms : {0u, 5000u, 4000000000u}) TEST_ASSERT_EQUAL(0, Marquee::startX(128, ms));
}

void test_long_text_waits_leaves_to_the_left_and_returns_from_the_right() {
  const int width = 200;
  TEST_ASSERT_EQUAL(0, Marquee::startX(width, Marquee::WAIT_MS - 1));
  int before = 0;
  int returns = 0;
  for (uint32_t ms = Marquee::WAIT_MS; ms < 60000; ms += 20) {
    int x = Marquee::startX(width, ms);
    if (x > before) {
      // Only when nothing of it is left, and just outside the right edge
      TEST_ASSERT_TRUE(before <= -width + 1);
      TEST_ASSERT_TRUE(x >= 127 && x <= 128);
      returns++;
    } else {
      TEST_ASSERT_TRUE(before - x <= 1);  // No jumps
    }
    before = x;
  }
  TEST_ASSERT_TRUE(returns >= 7);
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
  RUN_TEST(test_long_text_waits_leaves_to_the_left_and_returns_from_the_right);
  RUN_TEST(test_a_passing_line_starts_and_ends_outside);
  RUN_TEST(test_splashes_fit_the_buffer_and_the_font);
  return UNITY_END();
}
