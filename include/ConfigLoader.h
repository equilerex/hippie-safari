#ifndef CONFIGLOADER_H
#define CONFIGLOADER_H


#include <ctime>
#include "Config.h"
#include "ContentTypes.h"

class ConfigLoader {
public:
  virtual ~ConfigLoader() = default;

  // Determine active mode for current time
  // Returns result with modeIndex and reason
  virtual ModeSelectionResult selectModeForTime(uint8_t typeIndex, time_t currentTime) = 0;

  // The same choice for any folder with modes, such as an easter egg
  virtual ModeSelectionResult selectMode(const TypeContent& content, time_t currentTime) = 0;

  // One bit per open mode of the type that adds clips (prepend or append), 0 if
  // none or if an open replacing mode shuts them out
  virtual uint32_t openAddModes(uint8_t typeIndex, time_t currentTime) = 0;

  // Check if a time window is active at a given time
  virtual bool isTimeWindowActive(const TimeWindow& window, time_t currentTime) = 0;

  // Get last config parse error
  virtual const char* getLastError() const = 0;
};


#endif // CONFIGLOADER_H
