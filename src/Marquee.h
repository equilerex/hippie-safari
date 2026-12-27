#ifndef MARQUEE_H
#define MARQUEE_H

#include <cstdint>

// Where text is on the screen while it moves to the left. Pure numbers, so it is tested without one.
namespace Marquee {

constexpr int SCREEN_WIDTH = 128;
constexpr int GAP = SCREEN_WIDTH / 2;  // The next copy follows this far behind, so the line is never empty
constexpr uint32_t WAIT_MS = 1200;     // Time to read the beginning
constexpr uint32_t PIXELS_PER_SECOND = 45;

inline int movedBy(uint32_t ms) { return (int)((uint64_t)ms * PIXELS_PER_SECOND / 1000); }

// A line that fits stays still. A longer one goes round without end: draw it at loopX() and again
// at loopX() + textWidth + GAP.
inline bool scrolls(int textWidth) { return textWidth > SCREEN_WIDTH; }
inline int loopX(int textWidth, uint32_t shownMs) {
  if (!scrolls(textWidth) || shownMs < WAIT_MS) return 0;
  return -(int)((uint64_t)(shownMs - WAIT_MS) * PIXELS_PER_SECOND / 1000 % (textWidth + GAP));
}

// Something that comes in from the right and passes once
inline int passX(uint32_t passingMs) { return SCREEN_WIDTH - movedBy(passingMs); }
inline bool hasPassed(int width, uint32_t passingMs) { return passX(passingMs) <= -width; }

}  // namespace Marquee

#endif  // MARQUEE_H
