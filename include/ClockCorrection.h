#ifndef CLOCK_CORRECTION_H
#define CLOCK_CORRECTION_H

#include <cstdint>

// The clock chip gains a few seconds a day, so every phone that opens a page sends its time.
namespace ClockCorrection {

enum class Answer { KEEP, SET };

constexpr int64_t EXACT_ENOUGH_S = 1;
// More than drift: a phone with a wrong clock or from another time zone. It would move the timed clips
constexpr int64_t MOST_S = 10 * 60;

// boxIsGuess: the chip lost its time and the box runs on from its build time, so any phone knows better
inline Answer judge(int64_t box, int64_t phone, bool boxIsGuess) {
  int64_t off = phone > box ? phone - box : box - phone;
  if (off <= EXACT_ENOUGH_S) return Answer::KEEP;
  return boxIsGuess || off <= MOST_S ? Answer::SET : Answer::KEEP;
}

}  // namespace ClockCorrection

#endif  // CLOCK_CORRECTION_H
