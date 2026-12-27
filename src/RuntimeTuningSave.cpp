#include <Arduino.h>
#include <SD.h>
#include "../include/Config.h"

static const char* CONF_PATH = "/safari-conf.json";
static const char* NEW_PATH = "/safari-conf.new";

// A power cut at any point leaves one complete file: the old one, or NEW_PATH, which
// loadFromSD() reads when the other is missing.
bool RuntimeTuning::saveDashboardSettings() const {
  std::string json = "{}";
  const char* source = SD.exists(CONF_PATH) ? CONF_PATH : SD.exists(NEW_PATH) ? NEW_PATH : nullptr;
  if (source) {
    File file = SD.open(source);
    size_t size = file ? file.size() : 0;
    if (size == 0 || size > 8192) return false;
    json.resize(size);
    bool complete = file.read((uint8_t*)&json[0], size) == size;
    file.close();
    if (!complete) return false;
  }

  std::string changed = withDashboardSettings(json.c_str());
  if (changed.empty()) return false;  // Broken by a hand edit: leave it for its author

  // Reading from NEW_PATH means CONF_PATH is gone, so finish that rename before writing again
  if (source == NEW_PATH && !SD.rename(NEW_PATH, CONF_PATH)) return false;

  File out = SD.open(NEW_PATH, FILE_WRITE);
  if (!out) return false;
  size_t written = out.write((const uint8_t*)changed.data(), changed.size());
  out.close();
  File check = SD.open(NEW_PATH);
  bool complete = written == changed.size() && check && check.size() == changed.size();
  check.close();
  if (!complete) {
    SD.remove(NEW_PATH);
    return false;
  }
  if (SD.exists(CONF_PATH) && !SD.remove(CONF_PATH)) return false;
  return SD.rename(NEW_PATH, CONF_PATH);
}
