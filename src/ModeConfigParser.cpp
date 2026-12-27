#include <Arduino.h>
#include <ArduinoJson.h>
#include <string.h>
#include <strings.h>
#include "ModeConfigParser.h"

static void readTimes(JsonVariantConst source, TimeWindow& window) {
  const char* startStr = source["startTime"] | "00:00";
  const char* endStr = source["endTime"] | "00:00";
  unsigned startHour = 0, startMin = 0, endHour = 0, endMin = 0;
  sscanf(startStr, "%u:%u", &startHour, &startMin);
  sscanf(endStr, "%u:%u", &endHour, &endMin);
  window.startHour = startHour;
  window.startMin = startMin;
  window.endHour = endHour;
  window.endMin = endMin;
}

static uint8_t dayBit(const char* day) {
  static const char* const NAMES[] = {"monday", "tuesday", "wednesday", "thursday",
                                      "friday", "saturday", "sunday"};
  for (uint8_t i = 0; i < 7; i++) {
    if (strcasecmp(day, NAMES[i]) == 0) return 1 << i;
  }
  // Test mode: active on odd minutes
  if (strcasecmp(day, "test") == 0 || strcasecmp(day, "test_odd") == 0) return 1 << 7;
  return 0;
}

bool parseModeConfigJson(const char* json, const char* modeName, ModeConfig& outConfig) {
  DynamicJsonDocument doc(4096);
  if (deserializeJson(doc, json)) {
    Serial.print("[WARNING] Failed to parse config.json for mode: ");
    Serial.println(modeName);
    return false;
  }

  outConfig.modeName = modeName;
  outConfig.timeWindows.clear();
  // Both add clips to the normal ones and follow the same rules. Only the order differs.
  outConfig.append = doc["append"] | false;
  outConfig.prepend = outConfig.append || (doc["prepend"] | false);
  int rootPriority = doc["priority"] | 0;

  if (doc.containsKey("timeWindows")) {
    for (JsonObjectConst windowObj : doc["timeWindows"].as<JsonArrayConst>()) {
      TimeWindow window;
      window.priority = windowObj["priority"] | rootPriority;

      if (windowObj.containsKey("startDateTime") && windowObj.containsKey("endDateTime")) {
        window.type = TimeWindowType::ABSOLUTE_EVENT;
        window.absoluteStartTime = parseIso8601Utc(windowObj["startDateTime"] | "");
        window.absoluteEndTime = parseIso8601Utc(windowObj["endDateTime"] | "");
      } else if (windowObj.containsKey("days")) {
        window.type = TimeWindowType::DAY_SPECIFIC;
        for (JsonVariantConst day : windowObj["days"].as<JsonArrayConst>()) {
          window.dayMask |= dayBit(day | "");
        }
        readTimes(windowObj, window);
      } else {
        window.type = TimeWindowType::DAILY_RECURRING;
        readTimes(windowObj, window);
      }
      outConfig.timeWindows.push_back(window);
    }
  } else if (doc.containsKey("startTime") && doc.containsKey("endTime")) {
    TimeWindow window;
    window.priority = rootPriority;
    window.type = TimeWindowType::DAILY_RECURRING;
    readTimes(doc.as<JsonVariantConst>(), window);
    outConfig.timeWindows.push_back(window);
  }

  return !outConfig.timeWindows.empty();
}

bool isClipFileName(const char* fileName) {
  if (!fileName) return false;
  size_t length = strlen(fileName);
  if (length <= 4) return false;
  const char* extension = fileName + length - 4;
#ifdef HIPPIE_WEB_BUILD
  // The browser decodes MP3. The board cannot, so it must keep rejecting it.
  if (strcasecmp(extension, ".mp3") == 0) return true;
#endif
  return strcasecmp(extension, ".wav") == 0;
}
