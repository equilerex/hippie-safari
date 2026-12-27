#include <Arduino.h>
#include <algorithm>
#include <ctime>
#include <cstring>
#include "ConfigLoaderImpl.h"
#include "../include/Config.h"

ModeSelectionResult ConfigLoaderImpl::selectModeForTime(uint8_t typeIndex, time_t currentTime) {
  const TypeContent* type = contentMgr ? contentMgr->getType(typeIndex) : nullptr;
  if (type) return selectMode(*type, currentTime);

  ModeSelectionResult result;
  result.modeFound = true;
  result.modeIndex = 0;
  result.modeName = "default";
  result.reason = "default mode (no config)";
  return result;
}

ModeSelectionResult ConfigLoaderImpl::selectMode(const TypeContent& content, time_t currentTime) {
  ModeSelectionResult result;
  result.modeFound = false;
  result.modeIndex = 0xFF;
  result.modeName = "default";
  result.appliedPriority = -1;
  result.reason = "default mode (no config)";

  // No clock (0): no window can be trusted, stay on default
  if (currentTime == 0) return result;

  result.modeFound = true;
  result.modeIndex = 0;
  result.reason = "no custom mode active";

  // One replacing mode wins and plays alone. Without one, every adding mode takes part, the highest priority first.
  std::vector<std::pair<int, size_t>> adding;
  for (size_t i = 0; i < content.modes.size(); i++) {
    const ModeConfig& mode = content.modes[i];
    int priority = openPriority(mode, currentTime);
    if (priority < 0) continue;
    if (mode.prepend) {
      adding.push_back({priority, i});
    } else if (priority > result.appliedPriority) {
      result.appliedPriority = priority;
      result.modeIndex = i + 1;  // index 0 is reserved for default mode
      result.modeName = mode.modeName;
      result.reason = "time window matched";
    }
  }
  result.baseMode = result.modeName;
  if (result.modeIndex > 0) result.openModes |= 1UL << (result.modeIndex - 1);
  if (result.modeIndex > 0 || adding.empty()) return result;

  std::stable_sort(adding.begin(), adding.end(),
    [](const std::pair<int, size_t>& a, const std::pair<int, size_t>& b) { return a.first > b.first; });
  for (const auto& entry : adding) {
    const ModeConfig& mode = content.modes[entry.second];
    (mode.append ? result.after : result.before).push_back(mode.modeName);
    result.openModes |= 1UL << entry.second;
  }
  result.prepend = true;
  result.modeIndex = adding[0].second + 1;
  result.modeName = content.modes[adding[0].second].modeName;
  result.appliedPriority = adding[0].first;
  result.reason = "adding window matched";
  return result;
}

int ConfigLoaderImpl::openPriority(const ModeConfig& mode, time_t currentTime) {
  int highest = -1;
  for (const auto& window : mode.timeWindows) {
    if (window.priority > highest && isTimeWindowActive(window, currentTime)) highest = window.priority;
  }
  return highest;
}

// Runs for every type on each click: no Serial output here
uint32_t ConfigLoaderImpl::openAddModes(uint8_t typeIndex, time_t currentTime) {
  const TypeContent* type = contentMgr ? contentMgr->getType(typeIndex) : nullptr;
  if (!type || currentTime == 0) return 0;

  uint32_t open = 0;
  for (size_t i = 0; i < type->modes.size(); i++) {
    if (openPriority(type->modes[i], currentTime) < 0) continue;
    if (!type->modes[i].prepend) return 0;  // A replacing mode plays alone
    open |= 1UL << i;
  }
  return open;
}

bool ConfigLoaderImpl::isTimeWindowActive(const TimeWindow& window, time_t currentTime) {
  struct tm* timeinfo = localtime(&currentTime);

  switch (window.type) {
    case TimeWindowType::ABSOLUTE_EVENT: {
      // Check if current time is between absolute start and end
      return currentTime >= window.absoluteStartTime && currentTime <= window.absoluteEndTime;
    }
    case TimeWindowType::DAY_SPECIFIC: {
      // Check day of week match
      if (!isDayMatch(window, currentTime)) {
        return false;
      }
      // Check time of day
      return isTimeOfDayInRange(timeinfo->tm_hour, timeinfo->tm_min,
                                window.startHour, window.startMin,
                                window.endHour, window.endMin);
    }
    case TimeWindowType::DAILY_RECURRING: {
      return isTimeOfDayInRange(timeinfo->tm_hour, timeinfo->tm_min,
                                window.startHour, window.startMin,
                                window.endHour, window.endMin);
    }
  }

  return false;
}

bool ConfigLoaderImpl::isDayMatch(const TimeWindow& window, time_t currentTime) {
  // Check for test mode (odd minute) flag on bit 7
  if (window.dayMask & (1 << 7)) {
    struct tm* timeinfo = localtime(&currentTime);
    return (timeinfo->tm_min % 2 != 0);
  }

  struct tm* timeinfo = localtime(&currentTime);
  // tm_wday: 0=Sunday, 1=Monday, ..., 6=Saturday
  // window.dayMask: 0=Monday, 1=Tuesday, ..., 6=Sunday
  int dayOfWeek = timeinfo->tm_wday;
  int maskBit = (dayOfWeek == 0) ? 6 : (dayOfWeek - 1);  // Convert to mask order

  return (window.dayMask & (1 << maskBit)) != 0;
}

bool ConfigLoaderImpl::isTimeOfDayInRange(uint8_t currentHour, uint8_t currentMin,
                                         uint8_t startHour, uint8_t startMin,
                                         uint8_t endHour, uint8_t endMin) {
  uint16_t currentMinutes = currentHour * 60 + currentMin;
  uint16_t startMinutes = startHour * 60 + startMin;
  uint16_t endMinutes = endHour * 60 + endMin;

  if (startMinutes == endMinutes) {
    // Zero-duration window (e.g. unset "00:00"-"00:00") — never active
    return false;
  }

  if (startMinutes < endMinutes) {
    // Normal range (doesn't wrap midnight)
    return currentMinutes >= startMinutes && currentMinutes <= endMinutes;
  } else {
    // Wraps midnight (e.g., 22:00 to 06:00)
    return currentMinutes >= startMinutes || currentMinutes <= endMinutes;
  }
}

const char* ConfigLoaderImpl::getLastError() const {
  return lastError;
}
