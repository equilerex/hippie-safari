#include "RtcManagerImpl.h"
#include <Arduino.h>
#include <sys/time.h>

static void setSystemClock(time_t epoch) {
  timeval tv = {epoch, 0};
  settimeofday(&tv, nullptr);
}

bool RtcManagerImpl::initialize(TwoWire* bus) {
  if (!bus) {
    snprintf(lastError, sizeof(lastError), "I2C bus is null");
    return false;
  }

  chipFound = rtc.begin(bus);
  if (!chipFound) {
    snprintf(lastError, sizeof(lastError), "DS3231 RTC not found at 0x68");
    available = false;
    if (logger) {
      logger->logSDError(lastError);
    }
    return false;  // Non-fatal; system continues without RTC
  }

  available = !rtc.lostPower();
  if (available) {
    setSystemClock(rtc.now().unixtime());
  } else {
    snprintf(lastError, sizeof(lastError), "RTC lost power; time not set");
    if (logger) {
      logger->logSDError(lastError);
    }
    // Don't set time here; user must sync RTC via external mechanism
    // Mode selection will fall back to "default" until RTC is synced
  }

  return true;
}

bool RtcManagerImpl::isAvailable() const {
  return available;
}

time_t RtcManagerImpl::now() const {
  // The system clock runs on from the RTC time set at boot. Without an RTC it
  // may hold the build time, which must not open mode windows.
  return available ? time(nullptr) : 0;
}

bool RtcManagerImpl::setTime(time_t epoch) {
  if (!chipFound) return false;
  rtc.adjust(DateTime((uint32_t)epoch));
  setSystemClock(epoch);
  available = true;
  return true;
}

int32_t RtcManagerImpl::resync() {
  if (!available) return 0;
  uint32_t chipTime = rtc.now().unixtime();
  int32_t ahead = (int32_t)(time(nullptr) - chipTime);
  if (chipTime < 1700000000 || abs(ahead) < 2) return chipTime < 1700000000 ? 0 : ahead;  // Failed read, or within its whole seconds
  setSystemClock(chipTime);
  return ahead;
}

const char* RtcManagerImpl::getLastError() const {
  return lastError;
}
