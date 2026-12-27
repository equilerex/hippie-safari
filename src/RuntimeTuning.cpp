#include <Arduino.h>
#include <SD.h>
#include "../include/Config.h"

RuntimeTuning g_tuning;

void RuntimeTuning::loadFromSD() {
  File file = SD.open("/safari-conf.json");
  if (!file) file = SD.open("/safari-conf.new");  // Power was cut in saveDashboardSettings()
  if (!file) {
    return;  // No override file — keep compiled-in defaults
  }

  size_t fileSize = file.size();
  if (fileSize == 0 || fileSize > 8192) {
    file.close();
    return;
  }

  char* jsonBuffer = new char[fileSize + 1];
  file.read((uint8_t*)jsonBuffer, fileSize);
  jsonBuffer[fileSize] = '\0';
  file.close();

  bool loaded = loadFromJson(jsonBuffer);
  delete[] jsonBuffer;

  Serial.println(loaded ? "[CONF] Loaded /safari-conf.json overrides"
                        : "[CONF] /safari-conf.json parse error, keeping defaults");
}
