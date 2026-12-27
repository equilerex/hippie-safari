#ifndef DISPLAYMANAGER_H
#define DISPLAYMANAGER_H

#include <Wire.h>

class DisplayManager {
public:
  virtual ~DisplayManager() = default;

  // Initialize OLED on given I2C bus; non-fatal if OLED absent
  virtual bool initialize(TwoWire* bus) = 0;

  // Check if OLED is available
  virtual bool isAvailable() const = 0;

  // The clip that plays, by its file name
  virtual void showNowPlaying(const char* filename) = 0;

  // The same for an easter egg. shrug: it was the first and the last button, a screen that can
  // draw starts with a doodle.
  virtual void showEasterEgg(const char* eggTitle, const char* filename, bool shrug) = 0;

  // The settings while the secret button is held. Stays until another screen is shown.
  virtual void showSettings(uint8_t speedPercent, uint8_t volumePercent) {}

  // Display standby state
  virtual void showStandby() = 0;

  // Display debug message(s) — up to 2 lines
  virtual void showDebug(const char* line1, const char* line2 = nullptr) = 0;

  // Clear display
  virtual void clear() = 0;

  // Get last error message
  virtual const char* getLastError() const = 0;
};

#endif // DISPLAYMANAGER_H
