#include <unity.h>
#include "TestSupport.h"
#include "ClipList.h"

void setUp() {}
void tearDown() {}

static const char* LINES[] = {
    "T\t01_intro", "V\tdefault/01.wav", "V\tnew year/02.wav",
    "M\tnew year\t{\"timeWindows\":[{\"startTime\":\"22:00\",\"endTime\":\"06:00\"}]}", "M\tbroken\t{", "T\t02_empty", "T\t03_last", "V\tdefault/x.wav",
    "E\tSOS_MORSE", "V\tsos.wav", "E\tNOT_AN_EGG", "V\tlost.wav", "E\tCHAOS_BURST"};

void test_lines_become_buttons_and_eggs() {
  resetTestGlobals();
  ClipList list;
  for (const char* line : LINES) list.add(line);
  list.finish();

  TEST_ASSERT_EQUAL(2, list.types.size());  // The empty folder is dropped
  TEST_ASSERT_EQUAL_STRING("01_intro", list.types[0].folderName.c_str());
  TEST_ASSERT_EQUAL(2, list.types[0].variants.size());
  TEST_ASSERT_EQUAL_STRING("new year/02.wav", list.types[0].variants[1].c_str());
  TEST_ASSERT_EQUAL(1, list.types[0].modes.size());  // The broken config is left out
  TEST_ASSERT_EQUAL_STRING("new year", list.types[0].modes[0].modeName.c_str());
  TEST_ASSERT_EQUAL_STRING("03_last", list.types[1].folderName.c_str());
  TEST_ASSERT_EQUAL(1, list.types[1].variants.size());
  TEST_ASSERT_EQUAL(1, list.eggs.size());
  TEST_ASSERT_EQUAL_STRING("sos.wav", list.eggs[EasterEggPattern::SOS_MORSE].variants[0].c_str());
}

void test_junk_is_ignored() {
  ClipList list;
  for (const char* line : {"", "V", "V\tbefore/any/folder.wav", "M\tnothing", "hello"}) list.add(line);
  list.finish();
  TEST_ASSERT_TRUE(list.types.empty() && list.eggs.empty());
}

void test_hash_notices_a_changed_moved_or_split_line() {
  auto hashOf = [](std::vector<std::string> lines) {
    LineHash hash;
    for (const std::string& line : lines) hash.add(line);
    return hash.value();
  };
  uint32_t before = hashOf({"T\ta", "V\tb"});
  TEST_ASSERT_TRUE(before == hashOf({"T\ta", "V\tb"}));
  TEST_ASSERT_TRUE(before != hashOf({"T\ta", "V\tc"}));
  TEST_ASSERT_TRUE(before != hashOf({"V\tb", "T\ta"}));
  TEST_ASSERT_TRUE(before != hashOf({"T\ta"}));
}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_lines_become_buttons_and_eggs);
  RUN_TEST(test_junk_is_ignored);
  RUN_TEST(test_hash_notices_a_changed_moved_or_split_line);
  return UNITY_END();
}
