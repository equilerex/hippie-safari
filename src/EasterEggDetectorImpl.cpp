#include <cstdio>
#include "EasterEggDetectorImpl.h"

bool EasterEggDetectorImpl::initialize(uint8_t numButtons) {
  if (numButtons == 0 || numButtons > MAX_BUTTON_TYPES) {
    snprintf(lastError, sizeof(lastError), "Invalid button count: %u", numButtons);
    return false;
  }
  this->numButtons = numButtons;
  clearGesture();
  return true;
}

void EasterEggDetectorImpl::clearGesture() {
  gesture.count = 0;
  gesture.releasedCount = 0;
  gesture.buttonMask = 0;
  gesture.hasLongClick = false;
  gesture.lastReleaseMs = 0;
  heldCount = 0;
  for (uint8_t b = 0; b < MAX_BUTTON_TYPES; b++) {
    held[b] = false;
  }
}

EasterEggPattern EasterEggDetectorImpl::fire(EasterEggPattern pattern) {
  if (pattern != EasterEggPattern::NONE) {
    clearGesture();
  }
  return pattern;
}

EasterEggPattern EasterEggDetectorImpl::recordPress(uint8_t button, uint32_t nowMs) {
  if (button == PIN_EASTER_EGG) {
    return fire(EasterEggPattern::SECRET_BUTTON);
  }
  if (button >= numButtons || held[button]) {
    return EasterEggPattern::NONE;
  }

  // poll() normally ends a finished run first. Never extend a stale one.
  if (gesture.count > 0 && heldCount == 0 && nowMs - gesture.lastReleaseMs >= g_tuning.gestureGapMs) {
    clearGesture();
  }

  held[button] = true;
  heldSinceMs[button] = nowMs;
  heldCount++;
  gesture.buttonMask |= (1UL << button);

  if (gesture.count < Gesture::MAX_PRESSES) {
    gesture.presses[gesture.count] = {button, false, nowMs, 0};
    heldPress[button] = gesture.count;
  } else {
    heldPress[button] = -1;
  }
  gesture.count++;
  return EasterEggPattern::NONE;
}

EasterEggPattern EasterEggDetectorImpl::recordRelease(uint8_t button, uint32_t nowMs) {
  if (button >= numButtons || !held[button]) {
    return EasterEggPattern::NONE;  // Also: presses dropped by clearGesture()
  }

  uint32_t holdMs = nowMs - heldSinceMs[button];
  held[button] = false;
  heldCount--;
  gesture.releasedCount++;
  gesture.lastReleaseMs = nowMs;
  if (holdMs > g_tuning.multiClickMaxHoldMs) {
    gesture.hasLongClick = true;
  }
  if (heldPress[button] >= 0) {
    Press& press = gesture.presses[heldPress[button]];
    press.released = true;
    press.holdMs = holdMs;
  }

  // One run can fit two eggs. The more specific one wins.
  // Team beats a fast sweep: presses inside teamEffortWindowMs are a team effort.
  // Team also beats a fast pair, which would otherwise wait for settle.
  if (heldCount == 0) {
    if (isTeamCandidate() && gesture.count == numButtons) return fire(EasterEggPattern::TEAM_EFFORT);
    if (isSweep(true)) return fire(EasterEggPattern::ASCENDING_SWEEP);
    if (isSweep(false)) return fire(EasterEggPattern::DESCENDING_SWEEP);
    if (isSos()) return fire(EasterEggPattern::SOS_MORSE);
    if (isHammer()) return fire(EasterEggPattern::HAMMER_SINGLE);
    // Does not wait for settle, so no clip and no longer gesture gets in between
    if (isShrug()) return fire(EasterEggPattern::SHRUG);
  }

  // Chaos waits while the run can still become a sweep or a team effort, so a
  // box with 12+ buttons can do both. A stop after that wait is chaos in matchSettle.
  if (gesture.releasedCount >= g_tuning.chaosBurstThreshold && distinctButtons() >= 2 &&
      !isSweepPrefix(true) && !isSweepPrefix(false) && !(heldCount > 0 && isTeamCandidate())) {
    return fire(EasterEggPattern::CHAOS_BURST);
  }
  return EasterEggPattern::NONE;
}

EasterEggPattern EasterEggDetectorImpl::poll(uint32_t nowMs) {
  if (heldCount > 0) {
    return fire(matchHold(nowMs));
  }
  if (gesture.count == 0 || nowMs - gesture.lastReleaseMs < g_tuning.gestureGapMs) {
    return EasterEggPattern::NONE;
  }
  EasterEggPattern pattern = matchSettle();
  clearGesture();
  return pattern;
}

EasterEggPattern EasterEggDetectorImpl::matchHold(uint32_t nowMs) const {
  // Whole-gesture rule: nothing but the held buttons may be part of the run
  if (gesture.count != heldCount) {
    return EasterEggPattern::NONE;
  }

  uint32_t longestMs = 0;   // Held time of the first button to join
  uint32_t shortestMs = 0;  // Held time of the last button to join: all are down this long
  bool first = true;
  for (uint8_t b = 0; b < numButtons; b++) {
    if (!held[b]) continue;
    uint32_t heldMs = nowMs - heldSinceMs[b];
    if (first || heldMs > longestMs) longestMs = heldMs;
    if (first || heldMs < shortestMs) shortestMs = heldMs;
    first = false;
  }
  uint32_t joinSpreadMs = longestMs - shortestMs;

  if (numButtons > 1 && heldCount == numButtons) {
    if (joinSpreadMs <= g_tuning.allButtonsJoinWindowMs && shortestMs >= g_tuning.allButtonsHeldMs) {
      return EasterEggPattern::ALL_BUTTONS_HELD;
    }
  } else if (heldCount >= 2) {
    if (joinSpreadMs <= g_tuning.multiHoldJoinWindowMs && shortestMs >= g_tuning.multiHoldMs) {
      return EasterEggPattern::MULTI_HOLD;
    }
  } else if (shortestMs >= g_tuning.longHoldMs) {
    return EasterEggPattern::LONG_HOLD_SUSTAINED;
  }
  return EasterEggPattern::NONE;
}

EasterEggPattern EasterEggDetectorImpl::matchSettle() const {
  if (isFastPair()) return EasterEggPattern::FAST_CLICK_PAIR;

  // Chaos waited while this run could still grow into a sweep. It stopped
  // short, so the sweep lost and chaos takes the run.
  if (gesture.releasedCount >= g_tuning.chaosBurstThreshold && distinctButtons() >= 2) {
    return EasterEggPattern::CHAOS_BURST;
  }

  if (gesture.count >= g_tuning.multiClickThreshold && gesture.count < g_tuning.chaosBurstThreshold &&
      distinctButtons() >= 2 && !gesture.hasLongClick) {
    return EasterEggPattern::MULTI_CLICK;
  }
  return EasterEggPattern::NONE;
}

uint8_t EasterEggDetectorImpl::distinctButtons() const {
  uint8_t count = 0;
  for (uint32_t mask = gesture.buttonMask; mask; mask >>= 1) {
    count += mask & 1;
  }
  return count;
}

bool EasterEggDetectorImpl::isClick(const Press& press) const {
  return press.released && press.holdMs <= g_tuning.buttonClickMaxHoldMs;
}

bool EasterEggDetectorImpl::isSweepPrefix(bool ascending) const {
  if (gesture.count == 0 || gesture.count > numButtons) return false;

  for (uint8_t i = 0; i < gesture.count; i++) {
    const Press& press = gesture.presses[i];
    if (press.button != (ascending ? i : numButtons - 1 - i)) return false;
    if (press.released && !isClick(press)) return false;
    if (i > 0 && press.pressMs - gesture.presses[i - 1].pressMs < g_tuning.sweepMinStepGapMs) return false;
  }
  return true;
}

bool EasterEggDetectorImpl::isSweep(bool ascending) const {
  return numButtons > 1 && gesture.count == numButtons && isSweepPrefix(ascending);
}

// Every press a different button, all within the window, no holds (so far)
bool EasterEggDetectorImpl::isTeamCandidate() const {
  if (numButtons <= 1 || gesture.count > numButtons || distinctButtons() != gesture.count) return false;

  for (uint8_t i = 0; i < gesture.count; i++) {
    const Press& press = gesture.presses[i];
    if (press.pressMs - gesture.presses[0].pressMs > g_tuning.teamEffortWindowMs) return false;
    if (press.released && !isClick(press)) return false;
  }
  return true;
}

bool EasterEggDetectorImpl::isFastPair() const {
  const Press* presses = gesture.presses;
  return gesture.count == 2 && distinctButtons() == 2 && isClick(presses[0]) && isClick(presses[1]) &&
         presses[1].pressMs - presses[0].pressMs <= g_tuning.fastClickPairWindowMs;
}

bool EasterEggDetectorImpl::isShrug() const {
  return isFastPair() && gesture.buttonMask == (1UL | (1UL << (numButtons - 1)));
}

bool EasterEggDetectorImpl::isSos() const {
  if (gesture.count != 9 || distinctButtons() != 1) return false;

  for (uint8_t i = 0; i < 9; i++) {
    uint32_t holdMs = gesture.presses[i].holdMs;
    bool dash = i >= 3 && i < 6;
    if (dash) {
      if (holdMs < g_tuning.sosDashMinMs || holdMs > g_tuning.sosDashMaxMs) return false;
    } else if (holdMs > g_tuning.sosDotMaxMs) {
      return false;
    }
  }
  return true;
}

bool EasterEggDetectorImpl::isHammer() const {
  if (gesture.count != g_tuning.hammerTapThreshold || gesture.count > Gesture::MAX_PRESSES ||
      distinctButtons() != 1) {
    return false;
  }
  for (uint8_t i = 0; i < gesture.count; i++) {
    if (gesture.presses[i].holdMs > g_tuning.sosDotMaxMs) return false;
  }
  return true;
}

const char* EasterEggDetectorImpl::getLastError() const {
  return lastError;
}
