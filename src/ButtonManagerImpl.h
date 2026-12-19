#ifndef BUTTONMANAGERIMPL_H
#define BUTTONMANAGERIMPL_H

#include <cstdint>
#include <Wire.h>
#include <PCF8574.h>
#include "../include/ButtonManager.h"

class ButtonManagerImpl : public ButtonManager {
private:
  PCF8574* pcf8574[NUM_PCF8574_CHIPS] = {nullptr};
  bool chipReady[NUM_PCF8574_CHIPS] = {false};  // Each chip's hardware responded
  bool initialized = false;
  bool anyChipReady = false;
  char lastError[256] = {0};

public:
  volatile bool interruptPending = false;  // Set by ISR on GPIO 19 interrupt

  explicit ButtonManagerImpl(PCF8574* chips[NUM_PCF8574_CHIPS]) {
    for (uint8_t c = 0; c < NUM_PCF8574_CHIPS; c++) {
      this->pcf8574[c] = chips[c];
    }
  }
  ~ButtonManagerImpl() override = default;

  bool initialize() override;
  bool readPorts(uint8_t (&ports)[NUM_PCF8574_CHIPS]) const override;
  const char* getLastError() const override;
};

#endif // BUTTONMANAGERIMPL_H
