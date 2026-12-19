#include "ButtonEdgeProcessor.h"

static bool isDown(const uint8_t (&ports)[NUM_PCF8574_CHIPS], uint8_t chip, uint8_t port) {
  return ((ports[chip] >> port) & 1) == 0;  // Active low
}

void ButtonEdgeProcessor::begin(uint8_t count, const uint8_t (&ports)[NUM_PCF8574_CHIPS], uint32_t nowMs) {
  buttonCount = count > MAX_BUTTON_TYPES ? MAX_BUTTON_TYPES : count;
  pendingChange = false;
  lockoutActive = false;
  for (uint8_t i = 0; i <= MAX_BUTTON_TYPES; i++) {
    buttons[i] = State();
    buttons[i].lastChangeMs = nowMs - g_tuning.buttonDebounceMs;
    buttons[i].pressMs = nowMs;
  }
  for (uint8_t i = 0; i < buttonCount; i++) {
    buttons[i].down = isDown(ports, BUTTON_CHIP_INDEX[i], BUTTON_PORT_INDEX[i]);
  }
  buttons[MAX_BUTTON_TYPES].down = isDown(ports, EASTER_EGG_CHIP, EASTER_EGG_PORT);
}

size_t ButtonEdgeProcessor::update(const uint8_t (&ports)[NUM_PCF8574_CHIPS], uint32_t nowMs, ButtonEdge* out) {
  size_t count = 0;
  pendingChange = false;
  for (uint8_t i = 0; i < buttonCount; i++) {
    updateOne(buttons[i], i, isDown(ports, BUTTON_CHIP_INDEX[i], BUTTON_PORT_INDEX[i]), nowMs, out, count);
  }
  updateOne(buttons[MAX_BUTTON_TYPES], PIN_EASTER_EGG, isDown(ports, EASTER_EGG_CHIP, EASTER_EGG_PORT), nowMs,
            out, count);
  return count;
}

void ButtonEdgeProcessor::updateOne(State& state, uint8_t button, bool down, uint32_t nowMs, ButtonEdge* out,
                                    size_t& count) {
  if (down == state.down) return;
  if (nowMs - state.lastChangeMs < g_tuning.buttonDebounceMs) {
    pendingChange = true;
    return;
  }

  state.down = down;
  state.lastChangeMs = nowMs;

  ButtonEdge edge = {button, down, nowMs, 0, isLocked(nowMs), false};
  if (down) {
    state.pressMs = nowMs;
    state.pressedLocked = edge.locked;
  } else {
    edge.holdMs = nowMs - state.pressMs;
    edge.locked = edge.locked || state.pressedLocked;
    edge.pressedLocked = state.pressedLocked;
    state.pressedLocked = false;
  }
  out[count++] = edge;
}

void ButtonEdgeProcessor::lockout(uint32_t nowMs) {
  lockoutActive = true;
  lockoutStartMs = nowMs;
}

void ButtonEdgeProcessor::cancelLockout() {
  lockoutActive = false;
}

void ButtonEdgeProcessor::expireLockout(uint32_t nowMs) {
  if (lockoutActive && !isLocked(nowMs)) lockoutActive = false;
}

bool ButtonEdgeProcessor::isLocked(uint32_t nowMs) const {
  return lockoutActive && (nowMs - lockoutStartMs) < g_tuning.eggLockoutMs;
}
