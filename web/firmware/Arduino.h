// Browser stand-in for <Arduino.h>. Only what the compiled firmware modules use.
#ifndef WEB_ARDUINO_H
#define WEB_ARDUINO_H

#include <stdint.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>
#include <strings.h>
#include <string>

#define HIGH 0x1
#define LOW 0x0

// Set by the page on every call. Clock jumps never touch it.
extern uint32_t g_webMillis;
inline uint32_t millis() { return g_webMillis; }
inline void delay(uint32_t) {}

struct SilentSerial {
  template <typename... Args> void print(Args...) {}
  template <typename... Args> void println(Args...) {}
  template <typename... Args> void printf(Args...) {}
};
extern SilentSerial Serial;

#endif
