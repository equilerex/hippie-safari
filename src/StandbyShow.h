#ifndef STANDBY_SHOW_H
#define STANDBY_SHOW_H

#include <cstdint>
#include <string>
#include <clib/u8g2.h>
#include "SplashList.h"

// The screen while nobody presses: "Hippy Safari", and every few seconds something small happens.
// The two lines go their own way, so both can move at once. Only the eyes take the whole screen.
// Draws into the picture only and knows no hardware.
class StandbyShow {
public:
  struct Frame {
    bool topMoves = false;
    bool bottomMoves = false;
    uint32_t waitMs = 0;  // Nothing changes for this long
  };
  enum class Act : uint8_t { QUIET, SPLASH, PARADE, VISITOR, WAVE, EYES };

  explicit StandbyShow(uint32_t (*random)()) : random(random) {}

  void start(uint32_t nowMs);
  Frame draw(u8g2_t* screen, uint32_t nowMs);
  Act topAct() const { return top.act; }
  Act bottomAct() const { return bottom.act; }
  void setSplashes(SplashList&& list) { splashes = std::move(list); }
  uint32_t splashPosition() const { return splashes.position(); }

private:
  static constexpr uint8_t ACTS = 3;
  // One line of the screen: rests for a random time, then plays one of its acts. All three have
  // their turn, in a random order, before any comes again.
  struct Line {
    Line(Act a, Act b, Act c, uint32_t minRestMs, uint32_t maxRestMs) : acts{a, b, c}, minRestMs(minRestMs), maxRestMs(maxRestMs) {}
    Act acts[ACTS];
    uint32_t minRestMs, maxRestMs;
    uint8_t left = ACTS;  // The first ones of acts. Kept over a clip
    Act act = Act::QUIET;
    uint32_t startMs = 0, restMs = 0;
  };

  uint32_t (*random)();
  Line top{Act::PARADE, Act::PARADE, Act::WAVE, 3000, 10000};
  Line bottom{Act::SPLASH, Act::SPLASH, Act::VISITOR, 2000, 10000};
  SplashList splashes;
  std::string splash;  // A copy: the list can be replaced while it passes
  uint32_t parade = 0;
  uint32_t visitor = 0;
  uint32_t eyes = 0;
  bool winked = false;
  uint32_t eyesSinceMs = 0, eyesRestMs = 0;  // Kept over a clip. Due at once after a start

  bool eyesDue(uint32_t nowMs) const { return nowMs - eyesSinceMs >= eyesRestMs; }
  Act pickAct(Line& line);
  void begin(Line& line, Act act, uint32_t nowMs);
  bool drawLine(u8g2_t* screen, Line& line, uint32_t nowMs, uint32_t& waitMs);  // True when it changed
  bool drawAct(u8g2_t* screen, Act act, uint32_t ms);                           // False when it is over
};

#endif  // STANDBY_SHOW_H
