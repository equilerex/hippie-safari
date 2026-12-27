#ifndef MARQUEE_H
#define MARQUEE_H

#include <cstdint>

// Where a line of text starts on the screen. A line that fits stays still. A longer one waits, then
// runs to the left. When its end has left the screen, it comes in again from the right.
namespace Marquee {

constexpr int SCREEN_WIDTH = 128;
constexpr uint32_t WAIT_MS = 1200;  // Time to read the beginning
constexpr uint32_t PIXELS_PER_SECOND = 45;

inline bool scrolls(int textWidth) { return textWidth > SCREEN_WIDTH; }

inline int startX(int textWidth, uint32_t shownMs) {
  if (!scrolls(textWidth) || shownMs < WAIT_MS) return 0;
  uint32_t moved = (uint64_t)(shownMs - WAIT_MS) * PIXELS_PER_SECOND / 1000 % (textWidth + SCREEN_WIDTH);
  return moved < (uint32_t)textWidth ? -(int)moved : textWidth + SCREEN_WIDTH - (int)moved;
}

// For a line that comes in from the right and passes once, also when it is short
inline int passX(uint32_t passingMs) { return SCREEN_WIDTH - (int)((uint64_t)passingMs * PIXELS_PER_SECOND / 1000); }
inline bool hasPassed(int textWidth, uint32_t passingMs) { return passX(passingMs) <= -textWidth; }

}  // namespace Marquee

#endif  // MARQUEE_H
