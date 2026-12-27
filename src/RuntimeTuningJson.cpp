#include <ArduinoJson.h>
#include "../include/Config.h"

bool RuntimeTuning::loadFromJson(const char* json) {
  DynamicJsonDocument doc(4096);
  if (deserializeJson(doc, json)) {
    return false;
  }

  int volume = doc["volumePercent"] | (int)DEFAULT_VOLUME_PERCENT;
  volumePercent = volume >= MIN_VOLUME_PERCENT && volume <= MAX_VOLUME_PERCENT ? volume : DEFAULT_VOLUME_PERCENT;
  int speed = doc["speedPercent"] | (int)DEFAULT_SPEED_PERCENT;
  speedPercent = speed >= DEFAULT_SPEED_PERCENT && speed <= MAX_SPEED_PERCENT ? speed : DEFAULT_SPEED_PERCENT;

  buttonDebounceMs        = doc["buttonDebounceMs"]        | buttonDebounceMs;
  buttonClickMaxHoldMs    = doc["buttonClickMaxHoldMs"]    | buttonClickMaxHoldMs;

  gestureGapMs            = doc["gestureGapMs"]            | gestureGapMs;
  eggLockoutMs            = doc["eggLockoutMs"]            | eggLockoutMs;
  sosDotMaxMs             = doc["sosDotMaxMs"]             | sosDotMaxMs;
  sosDashMinMs            = doc["sosDashMinMs"]            | sosDashMinMs;
  sosDashMaxMs            = doc["sosDashMaxMs"]            | sosDashMaxMs;
  multiClickMaxHoldMs     = doc["multiClickMaxHoldMs"]     | multiClickMaxHoldMs;

  sweepMinStepGapMs       = doc["sweepMinStepGapMs"]       | sweepMinStepGapMs;
  hammerTapThreshold      = doc["hammerTapThreshold"]      | hammerTapThreshold;
  teamEffortWindowMs      = doc["teamEffortWindowMs"]      | teamEffortWindowMs;
  fastClickPairWindowMs   = doc["fastClickPairWindowMs"]   | fastClickPairWindowMs;
  longHoldMs              = doc["longHoldMs"]              | longHoldMs;
  multiHoldMs             = doc["multiHoldMs"]             | multiHoldMs;
  multiHoldJoinWindowMs   = doc["multiHoldJoinWindowMs"]   | multiHoldJoinWindowMs;
  allButtonsHeldMs        = doc["allButtonsHeldMs"]        | allButtonsHeldMs;
  allButtonsJoinWindowMs  = doc["allButtonsJoinWindowMs"]  | allButtonsJoinWindowMs;
  chaosBurstThreshold     = doc["chaosBurstThreshold"]     | chaosBurstThreshold;
  multiClickThreshold     = doc["multiClickThreshold"]     | multiClickThreshold;
  return true;
}

std::string RuntimeTuning::withDashboardSettings(const char* json) const {
  DynamicJsonDocument doc(4096);
  if (deserializeJson(doc, json)) return "";
  doc["volumePercent"] = volumePercent;
  doc["speedPercent"] = speedPercent;
  std::string text;
  if (!doc.overflowed()) serializeJsonPretty(doc, text);
  return text;
}
