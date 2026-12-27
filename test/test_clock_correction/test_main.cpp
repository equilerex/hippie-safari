#include <unity.h>
#include "TestSupport.h"
#include "ClockCorrection.h"

using ClockCorrection::Answer;
using ClockCorrection::judge;

constexpr int64_t NOW = 1798417815;

void setUp() {}
void tearDown() {}

void test_a_phone_corrects_drift_both_ways() {
  for (int off : {2, 5, 60, 600}) {
    TEST_ASSERT_TRUE(judge(NOW + off, NOW, false) == Answer::SET);
    TEST_ASSERT_TRUE(judge(NOW - off, NOW, false) == Answer::SET);
  }
}

void test_an_exact_clock_is_not_written_again() {
  for (int off : {-1, 0, 1}) {
    TEST_ASSERT_TRUE(judge(NOW + off, NOW, false) == Answer::KEEP);
    TEST_ASSERT_TRUE(judge(NOW + off, NOW, true) == Answer::KEEP);
  }
}

void test_a_phone_from_another_time_zone_changes_nothing() {
  for (int off : {601, 1800, 3600, 86400}) {
    TEST_ASSERT_TRUE(judge(NOW + off, NOW, false) == Answer::KEEP);
    TEST_ASSERT_TRUE(judge(NOW - off, NOW, false) == Answer::KEEP);
  }
}

void test_a_box_that_lost_its_time_takes_any() {
  TEST_ASSERT_TRUE(judge(NOW - 30 * 86400, NOW, true) == Answer::SET);
}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_a_phone_corrects_drift_both_ways);
  RUN_TEST(test_an_exact_clock_is_not_written_again);
  RUN_TEST(test_a_phone_from_another_time_zone_changes_nothing);
  RUN_TEST(test_a_box_that_lost_its_time_takes_any);
  return UNITY_END();
}
