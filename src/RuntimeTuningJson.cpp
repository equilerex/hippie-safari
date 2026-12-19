#include <ArduinoJson.h>
#include "../include/Config.h"

bool RuntimeTuning::loadFromJson(const char* json) {
  DynamicJsonDocument doc(4096);
  if (deserializeJson(doc, json)) {
    return false;
  }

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
