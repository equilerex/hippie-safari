// Host-side stand-in for <Arduino.h>, used only by the native unit tests.
// Provides the few core symbols the logic modules use: a test-controlled
// millis(), a silent Serial, HIGH/LOW. No GPIO, I2C or SD behaviour here:
// hardware is verified on the board (CLAUDE.md, Testing).
#ifndef TEST_SUPPORT_ARDUINO_H
#define TEST_SUPPORT_ARDUINO_H

#include <stdint.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>
#include <string>

#define HIGH 0x1
#define LOW 0x0

// Set by tests through FakeClock (TestSupport.h).
extern uint32_t g_fakeMillis;
inline uint32_t millis() { return g_fakeMillis; }

struct SilentSerial {
  template <typename... Args> void print(Args...) {}
  template <typename... Args> void println(Args...) {}
  template <typename... Args> void printf(Args...) {}
};
extern SilentSerial Serial;

#endif
