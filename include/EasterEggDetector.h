#ifndef EASTER_EGG_DETECTOR_H
#define EASTER_EGG_DETECTOR_H

#include <cstdint>
#include "Config.h"

// Turns press/release edges into easter eggs. All presses of one run ("gesture")
// are matched as a whole, see docs/2026-07-05-easter-egg-architecture.md.
// Each call returns the egg it completed (NONE otherwise), and a returned egg
// clears the gesture.
class EasterEggDetector {
public:
  virtual ~EasterEggDetector() = default;

  virtual bool initialize(uint8_t numButtons) = 0;

  // SECRET_BUTTON only
  virtual EasterEggPattern recordPress(uint8_t button, uint32_t nowMs) = 0;
  // Eggs completed by a release
  virtual EasterEggPattern recordRelease(uint8_t button, uint32_t nowMs) = 0;
  // Live hold eggs and settle eggs. Call every loop tick.
  virtual EasterEggPattern poll(uint32_t nowMs) = 0;
  // Forget the current run, including held buttons
  virtual void clearGesture() = 0;

  virtual const char* getLastError() const = 0;
};

#endif // EASTER_EGG_DETECTOR_H
