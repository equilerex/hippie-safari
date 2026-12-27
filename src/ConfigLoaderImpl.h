#ifndef CONFIGLOADERIMPL_H
#define CONFIGLOADERIMPL_H


#include <ctime>
#include "../include/ConfigLoader.h"
#include "../include/ContentManager.h"

class ConfigLoaderImpl : public ConfigLoader {
private:
  ContentManager* contentMgr = nullptr;
  char lastError[256] = {0};

  // Helper: parse time window from JSON object
  bool parseTimeWindow(const char* jsonStr, TimeWindow& outWindow);

  // Helper: check if day matches (for day-specific windows)
  bool isDayMatch(const TimeWindow& window, time_t currentTime);

  // Helper: check if time of day falls in window (handles midnight wrap)
  bool isTimeOfDayInRange(uint8_t currentHour, uint8_t currentMin,
                          uint8_t startHour, uint8_t startMin,
                          uint8_t endHour, uint8_t endMin);

  // Highest priority of the mode's open windows, -1 if none is open
  int openPriority(const ModeConfig& mode, time_t currentTime);

public:
  explicit ConfigLoaderImpl(ContentManager* contentMgr = nullptr) : contentMgr(contentMgr) {}
  ~ConfigLoaderImpl() override = default;

  ModeSelectionResult selectModeForTime(uint8_t typeIndex, time_t currentTime) override;
  ModeSelectionResult selectMode(const TypeContent& content, time_t currentTime) override;
  uint32_t openAddModes(uint8_t typeIndex, time_t currentTime) override;
  bool isTimeWindowActive(const TimeWindow& window, time_t currentTime) override;
  const char* getLastError() const override;
};


#endif // CONFIGLOADERIMPL_H
