#include <unity.h>
#include <cmath>
#include <cstdlib>
#include "TestSupport.h"
#include "SpeechStretcher.h"

void setUp() {}
void tearDown() {}

static std::vector<int16_t> tone(float hz, size_t count, float amplitude = 20000) {
  std::vector<int16_t> samples(count);
  for (size_t i = 0; i < count; i++) samples[i] = (int16_t)(amplitude * sinf(6.2831853f * hz * i / 22050));
  return samples;
}

static std::vector<int16_t> stretch(const std::vector<int16_t>& in, float speed, size_t piece) {
  SpeechStretcher stretcher;
  stretcher.setSpeed(speed);
  std::vector<int16_t> out;
  for (size_t at = 0; at < in.size(); at += piece) {
    stretcher.write(&in[at], std::min(piece, in.size() - at), out);
  }
  stretcher.finish(out);
  return out;
}

static size_t risingCrossings(const std::vector<int16_t>& samples) {
  size_t count = 0;
  for (size_t i = 1; i < samples.size(); i++) count += samples[i - 1] < 0 && samples[i] >= 0;
  return count;
}

void test_shorter_at_the_same_pitch_without_clicks() {
  for (float hz : {90.0f, 220.0f, 700.0f}) {
    std::vector<int16_t> in = tone(hz, 22050 * 3);
    float steepest = 20000 * 6.2831853f * hz / 22050;
    for (float speed : {1.0f, 1.5f, 2.0f}) {
      std::vector<int16_t> out = stretch(in, speed, 512);
      TEST_ASSERT_INT_WITHIN(1500, (int)(in.size() / speed), (int)out.size());
      float heardHz = risingCrossings(out) * 22050.0f / out.size();
      TEST_ASSERT_FLOAT_WITHIN(hz * 0.02f + 1, hz, heardHz);
      for (size_t i = 1; i < out.size(); i++) {
        TEST_ASSERT_LESS_THAN(steepest * 1.6f + 20, std::abs(out[i] - out[i - 1]));
      }
    }
  }
}

void test_the_size_of_the_pieces_does_not_matter() {
  std::vector<int16_t> in = tone(150, 20000);
  std::vector<int16_t> out = stretch(in, 1.7f, 512);
  TEST_ASSERT_TRUE(out == stretch(in, 1.7f, 20000));
  TEST_ASSERT_TRUE(out == stretch(in, 1.7f, 33));
}

void test_full_loudness_and_silence_and_very_short_clips() {
  std::vector<int16_t> loud(30000);
  for (size_t i = 0; i < loud.size(); i++) loud[i] = i / 60 % 2 ? 32767 : -32768;
  for (int16_t sample : stretch(loud, 2, 512)) TEST_ASSERT_TRUE(sample >= -32768 && sample <= 32767);
  for (int16_t sample : stretch(std::vector<int16_t>(30000, 0), 2, 512)) TEST_ASSERT_EQUAL(0, sample);
  TEST_ASSERT_EQUAL(100, stretch(tone(200, 100), 2, 512).size());
  TEST_ASSERT_TRUE(stretch({}, 2, 512).empty());
}

void test_speed_can_change_in_the_middle() {
  std::vector<int16_t> in = tone(200, 44100), out;
  SpeechStretcher stretcher;
  stretcher.setSpeed(2);
  stretcher.write(in.data(), 22050, out);
  stretcher.setSpeed(1);
  stretcher.write(in.data() + 22050, 22050, out);
  stretcher.finish(out);
  TEST_ASSERT_INT_WITHIN(2000, 22050 * 3 / 2, (int)out.size());
}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_shorter_at_the_same_pitch_without_clicks);
  RUN_TEST(test_the_size_of_the_pieces_does_not_matter);
  RUN_TEST(test_full_loudness_and_silence_and_very_short_clips);
  RUN_TEST(test_speed_can_change_in_the_middle);
  return UNITY_END();
}
