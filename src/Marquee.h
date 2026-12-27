#ifndef MARQUEE_H
#define MARQUEE_H

#include <cstdint>

// Where text is on the screen while it moves to the left. Pure numbers, so it is tested without one.
namespace Marquee {

constexpr int SCREEN_WIDTH = 128, SCREEN_HEIGHT = 64;
constexpr int GAP = SCREEN_WIDTH / 2;  // The next copy follows this far behind, so the line is never empty
constexpr uint32_t WAIT_MS = 1200;     // Time to read the beginning
constexpr uint32_t PIXELS_PER_SECOND = 45;
constexpr uint32_t EASE_MS = 900;      // To full speed, and from it to a stop

inline int movedBy(uint32_t ms) { return (int)((uint64_t)ms * PIXELS_PER_SECOND / 1000); }

// The same from a standstill
inline uint64_t movedFromRest(uint32_t ms) {
  if (ms < EASE_MS) return (uint64_t)ms * ms * PIXELS_PER_SECOND / (2 * EASE_MS) / 1000;
  return (uint64_t)(ms - EASE_MS / 2) * PIXELS_PER_SECOND / 1000;
}

// From a standstill to a standstill. The distance must be at least 41 pixels, less never gets to full speed
inline int movedFromRestToRest(int distance, uint32_t ms) {
  uint32_t takesMs = distance * 1000 / PIXELS_PER_SECOND + EASE_MS;
  if (ms >= takesMs) return distance;
  return ms < takesMs / 2 ? (int)movedFromRest(ms) : distance - (int)movedFromRest(takesMs - ms);
}

// A line that fits stays still. A longer one goes round without end: draw it at loopX() and again
// at loopX() + textWidth + GAP.
inline bool scrolls(int textWidth) { return textWidth > SCREEN_WIDTH; }
inline int loopX(int textWidth, uint32_t shownMs) {
  if (!scrolls(textWidth) || shownMs < WAIT_MS) return 0;
  return -(int)(movedFromRest(shownMs - WAIT_MS) % (textWidth + GAP));
}

// Something that comes in from the right and passes once
inline int passX(uint32_t passingMs) { return SCREEN_WIDTH - movedBy(passingMs); }
inline bool hasPassed(int width, uint32_t passingMs) { return passX(passingMs) <= -width; }

}  // namespace Marquee

#endif  // MARQUEE_H
