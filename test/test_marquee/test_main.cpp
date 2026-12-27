#include <unity.h>
#include "TestSupport.h"
#include <cstring>
#include <set>
#include <string>
#include "SplashList.h"
#include "Maintenance.h"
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

void test_a_move_starts_and_stops_softly() {
  const int distance = 288;
  int before = 0, fastest = 0;
  auto stepAt = [&](uint32_t ms) { return Marquee::movedFromRestToRest(distance, ms + 200) - Marquee::movedFromRestToRest(distance, ms); };
  for (uint32_t ms = 0; ms < 8000; ms += 20) {
    int moved = Marquee::movedFromRestToRest(distance, ms);
    TEST_ASSERT_TRUE(moved >= before && moved - before <= 2);  // Never back, no jumps
    if (stepAt(ms) > fastest) fastest = stepAt(ms);
    before = moved;
  }
  TEST_ASSERT_EQUAL(distance, before);
  TEST_ASSERT_TRUE(fastest >= 9);  // 45 pixels a second
  TEST_ASSERT_TRUE(stepAt(0) <= 2 && stepAt(7100) <= 2);
  TEST_ASSERT_TRUE(Marquee::loopX(200, Marquee::WAIT_MS + 200) >= -2);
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

void test_every_splash_comes_once_before_any_comes_again() {
  SplashList list("# Heading\nOne\r\n\n  Two  \n#Another\nThree\nFour");
  TEST_ASSERT_EQUAL(4, list.count());
  std::string last;
  std::set<std::string> firsts;
  for (int round = 0; round < 200; round++) {
    std::set<std::string> seen;
    for (int i = 0; i < 4; i++) {
      std::string text = list.next();
      TEST_ASSERT_TRUE_MESSAGE(text != last, "twice in a row");
      if (i == 0) firsts.insert(text);
      seen.insert(last = text);
    }
    TEST_ASSERT_EQUAL(4, seen.size());
    TEST_ASSERT_TRUE(seen.count("One") && seen.count("Two") && seen.count("Three") && seen.count("Four"));
  }
  TEST_ASSERT_EQUAL(4, firsts.size());  // Another order each time
}

void test_a_restart_goes_on_where_it_was() {
  std::string file;
  for (int i = 0; i < 171; i++) file += "Text " + std::to_string(i) + "\n";
  std::set<std::string> seen;
  uint32_t position = 0;
  for (int restart = 0; restart < 9; restart++) {
    SplashList list(file);
    list.resume(1234567, position);
    for (int i = 0; i < 19; i++) TEST_ASSERT_TRUE_MESSAGE(seen.insert(list.next()).second, "again before all were shown");
    position = list.position();
  }
  TEST_ASSERT_EQUAL(171, seen.size());
  SplashList one(file), other(file);
  one.resume(1, 0);
  other.resume(2, 0);
  int same = 0;
  for (int i = 0; i < 171; i++) same += strcmp(one.next(), other.next()) == 0;
  TEST_ASSERT_TRUE(same < 10);
}

void test_one_splash_and_none() {
  SplashList one("Only me");
  TEST_ASSERT_EQUAL_STRING("Only me", one.next());
  TEST_ASSERT_EQUAL_STRING("Only me", one.next());
  TEST_ASSERT_EQUAL(sizeof(SPLASHES) / sizeof(SPLASHES[0]), SplashList("# Nothing here\n\n").count());
  TEST_ASSERT_EQUAL(sizeof(SPLASHES) / sizeof(SPLASHES[0]), SplashList().count());
}

void test_splash_letters_become_those_of_the_font() {
  auto shown = [](const char* line) { return std::string(SplashList(line).next()); };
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
  for (int i = 0; i < 1000; i++) TEST_ASSERT_EQUAL(39, strlen(list.next()));
}

void test_maintenance_texts_are_a_list_of_their_own() {
  const char* file = "One\n# maintenance\nWork\nMore work\n# Love\nTwo\n";
  TEST_ASSERT_EQUAL(2, SplashList(file).count());
  TEST_ASSERT_EQUAL(2, SplashList(file, SplashList::Part::MAINTENANCE).count());
  std::string text = SplashList("One\n#Maintenance\nWork", SplashList::Part::MAINTENANCE).next();
  TEST_ASSERT_EQUAL_STRING("Work", text.c_str());
  TEST_ASSERT_EQUAL(sizeof(MAINTENANCE_SPLASHES) / sizeof(MAINTENANCE_SPLASHES[0]), SplashList("One", SplashList::Part::MAINTENANCE).count());
}

void test_maintenance_shows_only_while_files_are_copied() {
  Maintenance m;
  char line[20];
  auto says = [&](uint32_t nowMs) { m.describe(line, sizeof(line), nowMs); return line; };
  TEST_ASSERT_FALSE(m.update(false, 1000));
  TEST_ASSERT_TRUE(m.update(true, 5000));
  TEST_ASSERT_FALSE(m.update(true, 6000));
  TEST_ASSERT_TRUE(m.copying);
  TEST_ASSERT_EQUAL_STRING("Copying 1:05", says(70000));
  TEST_ASSERT_EQUAL_STRING("Copying 1:00:00", says(3605000));
  TEST_ASSERT_TRUE(m.update(false, 80000));
  TEST_ASSERT_FALSE(m.copying);
  TEST_ASSERT_TRUE(m.update(true, 4294967000u));  // millis() starts over after 49 days
  TEST_ASSERT_EQUAL_STRING("Copying 0:05", says(5000));
}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_text_that_fits_stays);
  RUN_TEST(test_long_text_goes_round_and_is_never_away);
  RUN_TEST(test_a_move_starts_and_stops_softly);
  RUN_TEST(test_a_passing_line_starts_and_ends_outside);
  RUN_TEST(test_splashes_fit_the_buffer_and_the_font);
  RUN_TEST(test_every_splash_comes_once_before_any_comes_again);
  RUN_TEST(test_a_restart_goes_on_where_it_was);
  RUN_TEST(test_one_splash_and_none);
  RUN_TEST(test_splash_letters_become_those_of_the_font);
  RUN_TEST(test_a_huge_file_is_not_all_kept);
  RUN_TEST(test_maintenance_texts_are_a_list_of_their_own);
  RUN_TEST(test_maintenance_shows_only_while_files_are_copied);
  return UNITY_END();
}
