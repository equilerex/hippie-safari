#include <unity.h>
#include "TestSupport.h"
#include <cstring>
#include <set>
#include <string>
#include "SplashList.h"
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

static uint32_t fakeRandom() {
  static uint32_t seed = 1;
  return seed = seed * 48271u % 2147483647u;
}

void test_every_splash_comes_once_before_any_comes_again() {
  SplashList list("# Heading\nOne\r\n\n  Two  \n#Another\nThree\nFour");
  TEST_ASSERT_EQUAL(4, list.count());
  std::string last;
  std::set<std::string> firsts;
  for (int round = 0; round < 200; round++) {
    std::set<std::string> seen;
    for (int i = 0; i < 4; i++) {
      std::string text = list.next(fakeRandom);
      TEST_ASSERT_TRUE_MESSAGE(text != last, "twice in a row");
      if (i == 0) firsts.insert(text);
      seen.insert(last = text);
    }
    TEST_ASSERT_EQUAL(4, seen.size());
    TEST_ASSERT_TRUE(seen.count("One") && seen.count("Two") && seen.count("Three") && seen.count("Four"));
  }
  TEST_ASSERT_EQUAL(4, firsts.size());  // Another order each time
}

void test_one_splash_and_none() {
  SplashList one("Only me");
  TEST_ASSERT_EQUAL_STRING("Only me", one.next(fakeRandom));
  TEST_ASSERT_EQUAL_STRING("Only me", one.next(fakeRandom));
  TEST_ASSERT_EQUAL(sizeof(SPLASHES) / sizeof(SPLASHES[0]), SplashList("# Nothing here\n\n").count());
  TEST_ASSERT_EQUAL(sizeof(SPLASHES) / sizeof(SPLASHES[0]), SplashList().count());
}

void test_splash_letters_become_those_of_the_font() {
  auto shown = [](const char* line) { return std::string(SplashList(line).next(fakeRandom)); };
  TEST_ASSERT_EQUAL_STRING("It's \"on\" - now...", shown("\xEF\xBB\xBFIt\xE2\x80\x99s \xE2\x80\x9Con\xE2\x80\x9D \xE2\x80\x93 now\xE2\x80\xA6").c_str());
  TEST_ASSERT_EQUAL_STRING("K\xF8" "benhavn", shown("K\xC3\xB8" "benhavn").c_str());
  TEST_ASSERT_EQUAL_STRING("Love", shown("Love \xF0\x9F\x92\x9C").c_str());  // The font has no emoji
  TEST_ASSERT_EQUAL_STRING("cut", shown("cut\xE2\x80").c_str());
  TEST_ASSERT_EQUAL(99, shown(std::string(150, 'x').c_str()).size());
}

void test_a_huge_file_is_not_all_kept() {
  std::string file;
  while (file.size() < 60000) file += "Some text that is there again and again\n";
  SplashList list(file);
  TEST_ASSERT_TRUE(list.count() > 500 && list.count() * 40 <= SplashList::MAX_FILE_BYTES + 40);
  for (int i = 0; i < 1000; i++) TEST_ASSERT_EQUAL(39, strlen(list.next(fakeRandom)));
}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_text_that_fits_stays);
  RUN_TEST(test_long_text_goes_round_and_is_never_away);
  RUN_TEST(test_a_passing_line_starts_and_ends_outside);
  RUN_TEST(test_splashes_fit_the_buffer_and_the_font);
  RUN_TEST(test_every_splash_comes_once_before_any_comes_again);
  RUN_TEST(test_one_splash_and_none);
  RUN_TEST(test_splash_letters_become_those_of_the_font);
  RUN_TEST(test_a_huge_file_is_not_all_kept);
  return UNITY_END();
}
