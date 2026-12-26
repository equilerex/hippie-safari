#include "../include/Config.h"

// Button index to chip/port map, shared by the board and the web build.
uint8_t BUTTON_CHIP_INDEX[MAX_BUTTON_TYPES];
uint8_t BUTTON_PORT_INDEX[MAX_BUTTON_TYPES];

// Builds the identity chip/port mapping once at static-init time: every port
// across all 3 PCF8574 chips, in chip-then-port order, skipping the one port
// physically reserved for the secret button (EASTER_EGG_CHIP/EASTER_EGG_PORT).
static bool buildButtonPinMap(uint8_t (&chipOut)[MAX_BUTTON_TYPES], uint8_t (&portOut)[MAX_BUTTON_TYPES]) {
  uint8_t idx = 0;
  for (uint8_t c = 0; c < NUM_PCF8574_CHIPS && idx < MAX_BUTTON_TYPES; c++) {
    for (uint8_t p = 0; p < PCF8574_PORTS && idx < MAX_BUTTON_TYPES; p++) {
      if (c == EASTER_EGG_CHIP && p == EASTER_EGG_PORT) continue;
      chipOut[idx] = c;
      portOut[idx] = p;
      idx++;
    }
  }
  return true;
}
static bool g_buttonPinMapBuilt = buildButtonPinMap(BUTTON_CHIP_INDEX, BUTTON_PORT_INDEX);
