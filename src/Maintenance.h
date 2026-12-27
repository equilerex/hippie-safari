#ifndef MAINTENANCE_H
#define MAINTENANCE_H

#include <cstdint>
#include <cstdio>

// What somebody is doing to the box, so the screen can say that it is meant to be like this.
struct Maintenance {
  enum class Kind : uint8_t { NONE, FILES_OPEN, COPYING };
  static constexpr uint32_t PAGE_LEFT_MS = 90000;  // The open page asks for something once a minute
  static constexpr uint32_t COPIED_MS = 4000;      // Pieces of a file come about once a second

  Kind kind = Kind::NONE;
  uint32_t sinceMs = 0;

  // Call often. True when the screen has to change. Nothing has to be ended by hand: it all runs out.
  bool update(bool pageInUse, bool copying, uint32_t nowMs) {
    Kind next = copying ? Kind::COPYING : pageInUse ? Kind::FILES_OPEN : Kind::NONE;
    if (next == kind) return false;
    if (kind == Kind::NONE) openSinceMs = nowMs;
    kind = next;
    sinceMs = kind == Kind::COPYING ? nowMs : openSinceMs;
    return true;
  }

  // "Copying 0:42", at most 18 letters
  void describe(char* out, size_t size, uint32_t nowMs) const {
    unsigned seconds = (nowMs - sinceMs) / 1000 % 36000, hours = seconds / 3600;
    const char* what = kind == Kind::COPYING ? "Copying" : "Files open";
    if (hours) snprintf(out, size, "%s %u:%02u:%02u", what, hours, seconds / 60 % 60, seconds % 60);
    else snprintf(out, size, "%s %u:%02u", what, seconds / 60, seconds % 60);
  }

private:
  uint32_t openSinceMs = 0;
};

#endif  // MAINTENANCE_H
