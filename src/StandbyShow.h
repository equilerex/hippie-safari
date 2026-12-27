#ifndef STANDBY_SHOW_H
#define STANDBY_SHOW_H

#include <cstdint>
#include <string>
#include <clib/u8g2.h>
#include "SplashList.h"

// The screen while nobody presses: "Hippy Safari", and every few seconds something small happens.
// Draws into the picture only and knows no hardware.
class StandbyShow {
public:
  struct Frame {
    bool topMoves = false;
    bool bottomMoves = false;
    uint32_t waitMs = 0;  // Nothing changes for this long
  };
  enum class Act : uint8_t { QUIET, SPLASH, PARADE, VISITOR, WAVE };

  explicit StandbyShow(uint32_t (*random)()) : random(random) {}

  void start(uint32_t nowMs) { begin(Act::QUIET, nowMs); }
  void begin(Act next, uint32_t nowMs);
  Frame draw(u8g2_t* screen, uint32_t nowMs);
  Act currentAct() const { return act; }
  void setSplashes(SplashList&& list) { splashes = std::move(list); }

private:
  uint32_t (*random)();
  Act act = Act::QUIET;
  uint32_t actStartMs = 0;
  SplashList splashes;
  std::string splash;  // A copy: the list can be replaced while it passes
  uint32_t parade = 0;
  uint32_t visitor = 0;

  Act pickAct();
  bool drawAct(u8g2_t* screen, uint32_t ms);  // False when it is over
};

#endif  // STANDBY_SHOW_H
