#ifndef EASTER_EGG_DETECTOR_IMPL_H
#define EASTER_EGG_DETECTOR_IMPL_H

#include "../include/EasterEggDetector.h"

class EasterEggDetectorImpl : public EasterEggDetector {
public:
  EasterEggDetectorImpl() = default;
  ~EasterEggDetectorImpl() override = default;

  bool initialize(uint8_t numButtons) override;
  EasterEggPattern recordPress(uint8_t button, uint32_t nowMs) override;
  EasterEggPattern recordRelease(uint8_t button, uint32_t nowMs) override;
  EasterEggPattern poll(uint32_t nowMs) override;
  void clearGesture() override;
  const char* getLastError() const override;

private:
  struct Press {
    uint8_t button;
    bool released;
    uint32_t pressMs;
    uint32_t holdMs;  // Valid once released
  };

  // The current run of presses. The first MAX_PRESSES are kept for the ordered
  // patterns; the counters keep going past that.
  struct Gesture {
    static constexpr uint8_t MAX_PRESSES = 32;
    Press presses[MAX_PRESSES];
    uint16_t count = 0;          // Presses
    uint16_t releasedCount = 0;  // Presses already released
    uint32_t buttonMask = 0;     // Buttons used
    bool hasLongClick = false;   // A release held over multiClickMaxHoldMs
    uint32_t lastReleaseMs = 0;
  };

  Gesture gesture;
  uint8_t numButtons = 0;
  bool held[MAX_BUTTON_TYPES] = {false};
  uint32_t heldSinceMs[MAX_BUTTON_TYPES] = {0};
  int16_t heldPress[MAX_BUTTON_TYPES] = {0};  // Index into presses, -1 if past MAX_PRESSES
  uint8_t heldCount = 0;
  char lastError[64] = {0};

  EasterEggPattern fire(EasterEggPattern pattern);
  uint8_t distinctButtons() const;
  bool isClick(const Press& press) const;
  // All presses so far are buttons 0,1,2.. (or N-1,N-2..), as clicks, spaced out
  bool isSweepPrefix(bool ascending) const;
  bool isSweep(bool ascending) const;
  bool isTeamCandidate() const;
  bool isFastPair() const;
  bool isShrug() const;
  bool isSos() const;
  bool isHammer() const;
  EasterEggPattern matchHold(uint32_t nowMs) const;
  EasterEggPattern matchSettle() const;
};

#endif // EASTER_EGG_DETECTOR_IMPL_H
