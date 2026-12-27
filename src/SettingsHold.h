#ifndef SETTINGS_HOLD_H
#define SETTINGS_HOLD_H

#include <cstdint>

// Holding the secret button opens the settings: volume and speed on the main buttons, see
// docs/behavior.md. Only the timing is here, InteractionCoordinator does the rest.
class SettingsHold {
public:
  static constexpr uint32_t OPEN_AFTER_MS = 3000;
  // A jammed or taped secret button must not take four buttons out of service. After this long
  // without a step it has to be released before the settings open again.
  static constexpr uint32_t UNUSED_LIMIT_MS = 30000;

  enum class Change { NONE, OPENED, CLOSED };

  void pressed(uint32_t nowMs) {
    stage = Stage::WAITING;
    sinceMs = nowMs;
  }

  // True when this hold had opened the settings, also when they closed by themselves since
  bool released() {
    bool wasOpened = stage == Stage::OPEN || stage == Stage::EXPIRED;
    stage = Stage::UP;
    return wasOpened;
  }

  void used(uint32_t nowMs) { sinceMs = nowMs; }

  // Call every loop tick
  Change poll(uint32_t nowMs) {
    if (stage == Stage::WAITING && nowMs - sinceMs >= OPEN_AFTER_MS) {
      stage = Stage::OPEN;
      sinceMs = nowMs;
      return Change::OPENED;
    }
    if (stage == Stage::OPEN && nowMs - sinceMs >= UNUSED_LIMIT_MS) {
      stage = Stage::EXPIRED;
      return Change::CLOSED;
    }
    return Change::NONE;
  }

  bool isOpen() const { return stage == Stage::OPEN; }

private:
  enum class Stage { UP, WAITING, OPEN, EXPIRED };
  Stage stage = Stage::UP;
  uint32_t sinceMs = 0;  // The press, then the opening, then the last step
};

#endif // SETTINGS_HOLD_H
