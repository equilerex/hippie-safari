#ifndef FLASH_POSITION_STORE_H
#define FLASH_POSITION_STORE_H

#include <Preferences.h>
#include "../include/PositionStore.h"

// Internal flash of the ESP32. It spreads writes over the flash by itself: one per press
// lasts for millions of presses. A firmware upload leaves it alone.
class FlashPositionStore : public PositionStore {
public:
  std::string load(const std::string& key) override {
    return open() && flash.isKey(key.c_str()) ? std::string(flash.getString(key.c_str()).c_str()) : std::string();
  }
  void save(const std::string& key, const std::string& value) override {
    if (!open() || flash.putString(key.c_str(), value.c_str()) == 0) Serial.println("[WARNING] Clip position not saved");
  }

private:
  Preferences flash;
  bool opened = false;
  bool open() { return opened || (opened = flash.begin("positions", false)); }
};

#endif  // FLASH_POSITION_STORE_H
