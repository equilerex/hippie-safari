#include <Arduino.h>
#include "ButtonManagerImpl.h"
#include "../include/Config.h"

bool ButtonManagerImpl::initialize() {
  // Initialize each PCF8574 chip (begin() performs a connection check and
  // writes 0xFF, configuring pins as inputs)
  anyChipReady = false;
  for (uint8_t c = 0; c < NUM_PCF8574_CHIPS; c++) {
    if (!pcf8574[c]) {
      Serial.printf("[DEBUG] ButtonManager: PCF8574 chip %u not set\n", c);
      chipReady[c] = false;
      continue;
    }
    Serial.printf("[DEBUG] ButtonManager: Initializing PCF8574 chip %u (0x%02X)...\n", c, PCF8574_ADDRESSES[c]);
    chipReady[c] = pcf8574[c]->begin();
    if (!chipReady[c]) {
      Serial.printf("[DEBUG] ButtonManager: PCF8574 chip %u not responding\n", c);
    } else {
      Serial.printf("[DEBUG] ButtonManager: PCF8574 chip %u initialized\n", c);
      anyChipReady = true;
    }
  }

  initialized = true;  // Mark init as complete (PCF8574 present or not)
  if (!anyChipReady) {
    snprintf(lastError, sizeof(lastError), "No PCF8574 chips responding — buttons disabled");
    Serial.print("[DEBUG] ButtonManager: ");
    Serial.println(lastError);
    return false;
  }
  Serial.println("[DEBUG] ButtonManager: Initialization complete");
  return true;
}

bool ButtonManagerImpl::readPorts(uint8_t (&ports)[NUM_PCF8574_CHIPS]) const {
  for (uint8_t c = 0; c < NUM_PCF8574_CHIPS; c++) {
    ports[c] = chipReady[c] ? pcf8574[c]->read8() : 0xFF;  // Default to unpressed (active-low)
  }
  return initialized && anyChipReady;
}

const char* ButtonManagerImpl::getLastError() const {
  return lastError;
}
