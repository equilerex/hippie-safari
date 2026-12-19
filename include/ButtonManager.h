#ifndef BUTTONMANAGER_H
#define BUTTONMANAGER_H


#include <cstdint>
#include "Config.h"

// The PCF8574 hardware. Debounce, click vs hold and the egg lockout are logic,
// in ButtonEdgeProcessor.
class ButtonManager {
public:
  virtual ~ButtonManager() = default;

  virtual bool initialize() = 0;

  // One byte per chip, active low. A chip that is not responding reads 0xFF
  // (nothing pressed). False if no chip is available.
  virtual bool readPorts(uint8_t (&ports)[NUM_PCF8574_CHIPS]) const = 0;

  virtual const char* getLastError() const = 0;
};


#endif // BUTTONMANAGER_H
