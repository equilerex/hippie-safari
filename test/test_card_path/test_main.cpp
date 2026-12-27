#include <unity.h>
#include "TestSupport.h"
#include "CardPath.h"

void setUp() {}
void tearDown() {}

void test_only_plain_absolute_paths_are_safe() {
  for (const char* path : {"/", "/audio", "/audio/types/01_intro/default/hippie intro.wav", "/audio/Ööbik õhtul.wav"}) {
    TEST_ASSERT_TRUE_MESSAGE(CardPath::isSafe(path), path);
  }
  for (const char* path : {"", "audio", "/audio/", "//audio", "/audio/../safari-conf.json", "/.", "/a\\b", "/a\nb", "/a:b"}) {
    TEST_ASSERT_FALSE_MESSAGE(CardPath::isSafe(path), path);
  }
}

void test_new_names_must_fit_the_card_and_the_log() {
  TEST_ASSERT_TRUE(CardPath::isGoodNewPath("/audio/._mac.wav"));
  TEST_ASSERT_TRUE(CardPath::isGoodNewPath("/audio/" + std::string(90, 'a')));
  TEST_ASSERT_FALSE(CardPath::isGoodNewPath("/audio/" + std::string(91, 'a')));
  for (const char* path : {"/", "/audio/ends with dot.", "/audio/ends with space ", "/audio/ starts", "/audio /x.wav"}) {
    TEST_ASSERT_FALSE_MESSAGE(CardPath::isGoodNewPath(path), path);
  }
}

void test_a_folder_cannot_move_into_itself() {
  TEST_ASSERT_FALSE(CardPath::canMove("/audio/types/01", "/audio/types/01/inner"));
  TEST_ASSERT_FALSE(CardPath::canMove("/audio/types/Night", "/audio/types/night/inner"));
  TEST_ASSERT_TRUE(CardPath::canMove("/audio/types/01", "/audio/types/01_intro"));
  TEST_ASSERT_TRUE(CardPath::canMove("/audio/types/night", "/audio/types/Night"));
}

void test_what_the_box_needs_stays() {
  for (const char* path : {"/", "/audio", "/Audio/Types", "/logs", "/logs/index.html", "/trash", "/clip-list.txt"}) {
    TEST_ASSERT_TRUE_MESSAGE(CardPath::isProtected(path), path);
    TEST_ASSERT_FALSE_MESSAGE(CardPath::canMove(path, "/somewhere"), path);
  }
  TEST_ASSERT_FALSE(CardPath::isProtected("/logs/2026-12-27.json"));
  TEST_ASSERT_FALSE(CardPath::isProtected("/audio/types/01_intro"));
}

void test_which_changes_need_a_restart() {
  TEST_ASSERT_TRUE(CardPath::needsRestart("/audio/types/01/default/a.wav"));
  TEST_ASSERT_TRUE(CardPath::needsRestart("/safari-conf.json"));
  TEST_ASSERT_FALSE(CardPath::needsRestart("/logs/2026-12-27.json"));
  TEST_ASSERT_FALSE(CardPath::needsRestart("/audiobook/a.wav"));
  TEST_ASSERT_TRUE(CardPath::isTimeConfig("/audio/types/01/evening/config.json"));
  TEST_ASSERT_FALSE(CardPath::isTimeConfig("/logs/config.json"));
}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_only_plain_absolute_paths_are_safe);
  RUN_TEST(test_new_names_must_fit_the_card_and_the_log);
  RUN_TEST(test_a_folder_cannot_move_into_itself);
  RUN_TEST(test_what_the_box_needs_stays);
  RUN_TEST(test_which_changes_need_a_restart);
  return UNITY_END();
}
