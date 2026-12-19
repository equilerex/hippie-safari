// Shared definitions for native test binaries. Include exactly once per test
// suite (each test_* folder is its own binary), in its test_main.cpp.
#ifndef TEST_SUPPORT_H
#define TEST_SUPPORT_H

#include "Arduino.h"
#include "Config.h"

uint32_t g_fakeMillis = 0;
SilentSerial Serial;

// Globals normally defined in firmware sources that are not built for tests.
RuntimeTuning g_tuning;
uint8_t NUM_BUTTON_TYPES = 0;
uint8_t BUTTON_CHIP_INDEX[MAX_BUTTON_TYPES] = {0};
uint8_t BUTTON_PORT_INDEX[MAX_BUTTON_TYPES] = {0};

// Simulated clock. Starts well past 0, like a board that has been up a while.
struct FakeClock {
  static void set(uint32_t ms) { g_fakeMillis = ms; }
  static void advance(uint32_t ms) { g_fakeMillis += ms; }
  static uint32_t now() { return g_fakeMillis; }
};

inline void resetTestGlobals() {
  g_fakeMillis = 100000;
  g_tuning = RuntimeTuning();
  // Same button to chip/port map as SystemManagerImpl
  uint8_t index = 0;
  for (uint8_t chip = 0; chip < NUM_PCF8574_CHIPS; chip++) {
    for (uint8_t port = 0; port < PCF8574_PORTS && index < MAX_BUTTON_TYPES; port++) {
      if (chip == EASTER_EGG_CHIP && port == EASTER_EGG_PORT) continue;
      BUTTON_CHIP_INDEX[index] = chip;
      BUTTON_PORT_INDEX[index] = port;
      index++;
    }
  }
}

#endif
