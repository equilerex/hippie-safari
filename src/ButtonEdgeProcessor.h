#ifndef BUTTON_EDGE_PROCESSOR_H
#define BUTTON_EDGE_PROCESSOR_H

#include <cstdint>
#include <cstddef>
#include "../include/Config.h"

struct ButtonEdge {
  uint8_t button;  // Type index, or PIN_EASTER_EGG
  bool pressed;
  uint32_t timeMs;
  uint32_t holdMs;  // Release only
  bool locked;         // Press or release fell inside the egg lockout
  bool pressedLocked;  // Release only: the press fell inside it
};

// PCF8574 port bytes (active low) -> debounced press/release edges, with hold
// time and the egg lockout. The I2C read stays in ButtonManagerImpl.
class ButtonEdgeProcessor {
public:
  static constexpr size_t MAX_EDGES = MAX_BUTTON_TYPES + 1;  // +1: secret button

  // Buttons 0..buttonCount-1 are read via BUTTON_CHIP_INDEX/BUTTON_PORT_INDEX.
  // The given state is the baseline and produces no edges.
  void begin(uint8_t buttonCount, const uint8_t (&ports)[NUM_PCF8574_CHIPS], uint32_t nowMs);

  // Returns the number of edges written to out (room for MAX_EDGES)
  size_t update(const uint8_t (&ports)[NUM_PCF8574_CHIPS], uint32_t nowMs, ButtonEdge* out);

  // A change was held back by the debounce: read the ports again soon, the
  // PCF8574 will not raise another interrupt for it.
  bool hasPendingChange() const { return pendingChange; }

  void lockout(uint32_t nowMs);
  // A play that did not start must not keep the lock. Later edges still click.
  void cancelLockout();
  // Call every tick: an old lockout must not come back when millis() wraps
  void expireLockout(uint32_t nowMs);
  bool isLocked(uint32_t nowMs) const;

private:
  struct State {
    bool down = false;
    bool pressedLocked = false;
    uint32_t lastChangeMs = 0;
    uint32_t pressMs = 0;
  };

  State buttons[MAX_BUTTON_TYPES + 1];  // Last slot: secret button
  uint8_t buttonCount = 0;
  bool pendingChange = false;
  bool lockoutActive = false;
  uint32_t lockoutStartMs = 0;

  void updateOne(State& state, uint8_t button, bool down, uint32_t nowMs, ButtonEdge* out, size_t& count);
};

#endif // BUTTON_EDGE_PROCESSOR_H
