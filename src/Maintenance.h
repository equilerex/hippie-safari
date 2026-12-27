#ifndef MAINTENANCE_H
#define MAINTENANCE_H

#include <cstdint>
#include <cstdio>

// Whether files are being copied to or from the box, so the screen can say that a slow box is meant
// to be slow. An open files page alone does not count.
struct Maintenance {
  static constexpr uint32_t COPIED_MS = 4000;  // Pieces of a file come about once a second

  bool copying = false;
  uint32_t sinceMs = 0;

  // Call often. True when the screen has to change. Nothing has to be ended by hand: it runs out.
  bool update(bool copiesNow, uint32_t nowMs) {
    if (copiesNow == copying) return false;
    copying = copiesNow;
    sinceMs = nowMs;
    return true;
  }

  // "Copying 0:42", at most 18 letters
  void describe(char* out, size_t size, uint32_t nowMs) const {
    unsigned seconds = (nowMs - sinceMs) / 1000 % 36000, hours = seconds / 3600;
    if (hours) snprintf(out, size, "Copying %u:%02u:%02u", hours, seconds / 60 % 60, seconds % 60);
    else snprintf(out, size, "Copying %u:%02u", seconds / 60, seconds % 60);
  }
};

#endif  // MAINTENANCE_H
