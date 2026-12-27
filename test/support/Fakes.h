// Fakes for the project's own interfaces. No hardware behaviour is imitated.
#ifndef TEST_SUPPORT_FAKES_H
#define TEST_SUPPORT_FAKES_H

#include <map>
#include <string>
#include <vector>
#include <cstring>
#include "Arduino.h"
#include "ContentManager.h"
#include "AudioPlayer.h"
#include "DisplayManager.h"
#include "RtcManager.h"
#include "LogSink.h"

// Types "A", "B", ... with clips "default/A1.wav", ... and one clip per egg
class FakeContentManager : public ContentManager {
public:
  std::vector<TypeContent> types;
  std::map<EasterEggPattern, std::vector<std::string>> eggs;
  std::map<EasterEggPattern, std::vector<ModeConfig>> eggModes;
  ContentState state;
  bool cardPresent = true;

  void addTypes(uint8_t count, uint8_t clips = 3) {
    for (uint8_t t = 0; t < count; t++) {
      TypeContent type;
      type.typeIndex = t;
      type.folderName = std::string(1, (char)('A' + t));
      for (uint8_t c = 1; c <= clips; c++) {
        type.variants.push_back("default/" + type.folderName + std::to_string(c) + ".wav");
      }
      types.push_back(type);
    }
    state.sdAvailable = true;
  }
  void addAllEggs() {
    for (uint8_t id = 1; id < EASTER_EGG_PATTERN_COUNT; id++) {
      eggs[(EasterEggPattern)id] = {std::string(getEasterEggPatternName((EasterEggPattern)id)) + ".wav"};
    }
  }

  bool initialize() override { return true; }
  bool discoverContent() override { return true; }
  uint8_t getTypeCount() const override { return types.size(); }
  const TypeContent* getType(uint8_t index) const override {
    return index < types.size() ? &types[index] : nullptr;
  }
  const std::vector<TypeContent>& getAllTypes() const override { return types; }
  const char* getVariantPath(uint8_t type, uint8_t variant) const override {
    if (type >= types.size() || variant >= types[type].variants.size()) return nullptr;
    variantPath = "/audio/types/" + types[type].folderName + "/" + types[type].variants[variant];
    return variantPath.c_str();
  }
  uint8_t getVariantCount(uint8_t type) const override {
    return type < types.size() ? types[type].variants.size() : 0;
  }
  bool typeHasContent(uint8_t type) const override { return getVariantCount(type) > 0; }
  const ContentState& getContentState() const override { return state; }
  bool retrySDMount() override {
    state.sdAvailable = cardPresent;
    return cardPresent;
  }
  const TypeContent* getEasterEgg(EasterEggPattern pattern) const override {
    auto found = eggs.find(pattern);
    if (found == eggs.end() || found->second.empty()) return nullptr;
    eggContent = TypeContent();
    eggContent.folderName = getEasterEggPatternName(pattern);
    eggContent.variants = found->second;
    auto modes = eggModes.find(pattern);
    if (modes != eggModes.end()) eggContent.modes = modes->second;
    return &eggContent;
  }
  const char* getEasterEggVariantPath(EasterEggPattern pattern, uint8_t variant) const override {
    auto found = eggs.find(pattern);
    if (found == eggs.end() || variant >= found->second.size()) return nullptr;
    eggPath = std::string("/audio/easter-egg/") + getEasterEggPatternName(pattern) + "/" + found->second[variant];
    return eggPath.c_str();
  }
  const char* getLastError() const override { return ""; }

private:
  mutable std::string variantPath;
  mutable std::string eggPath;
  mutable TypeContent eggContent;
};

class FakeAudioPlayer : public IAudioPlayer {
public:
  uint32_t clipMs = 2000;
  bool failPlay = false;
  uint32_t advanceOnPlayMs = 0;  // Host stand-in for time spent opening the file
  std::vector<std::string> played;  // Basenames without .wav, in order

  bool initialize() override { return true; }
  bool playFile(const char* path) override {
    playing = false;
    if (advanceOnPlayMs != 0) g_fakeMillis += advanceOnPlayMs;
    if (failPlay) return false;
    const char* slash = strrchr(path, '/');
    std::string name = slash ? slash + 1 : path;
    played.push_back(name.substr(0, name.rfind('.')));
    playing = true;
    startedMs = millis();
    return true;
  }
  void stop() override { playing = false; }
  bool isPlaying() const override { return playing; }
  bool process() override {
    if (playing && millis() - startedMs >= clipMs) {
      playing = false;
      return false;
    }
    return true;
  }
  uint32_t getDurationMs() const override { return clipMs; }
  uint32_t playingForMs() const { return playing ? millis() - startedMs : 0; }
  std::string current() const { return playing ? played.back() : ""; }
  void setVolume(float) override {}
  float getVolume() const override { return 1.0f; }
  const AudioStreamState& getStreamState() const override { return stream; }
  bool isHealthy() const override { return true; }
  const char* getLastError() const override { return ""; }

private:
  bool playing = false;
  uint32_t startedMs = 0;
  AudioStreamState stream;
};

class FakeDisplay : public DisplayManager {
public:
  std::string screen = "standby";

  bool initialize(TwoWire*) override { return true; }
  bool isAvailable() const override { return true; }
  void showNowPlaying(const char* name) override { screen = std::string("playing ") + name; }
  void showEasterEgg(const char* title, const char* name, bool shrug) override {
    screen = std::string(shrug ? "shrug " : "egg ") + title + ": " + name;
  }
  void showSettings(uint8_t speed, uint8_t volume) override {
    screen = "volume " + std::to_string(volume) + " speed " + std::to_string(speed);
  }
  void showStandby() override { screen = "standby"; }
  void showDebug(const char* line1, const char* line2) override {
    screen = std::string(line1) + " " + (line2 ? line2 : "");
  }
  void clear() override { screen = ""; }
  const char* getLastError() const override { return ""; }
};

class FakeRtc : public RtcManager {
public:
  time_t time = 0;
  bool initialize(TwoWire*) override { return true; }
  bool isAvailable() const override { return time != 0; }
  time_t now() const override { return time; }
  bool setTime(time_t epoch) override {
    time = epoch;
    return true;
  }
  const char* getLastError() const override { return ""; }
};

class MemoryLogSink : public ILogSink {
public:
  std::map<std::string, std::string> files;
  bool failOpen = false;
  bool failWrite = false;  // writeFile and append
  int remounts = 0;

  bool remount() override {
    remounts++;
    return true;
  }

  bool exists(const char* path) override { return files.count(path) > 0 || std::string(path) == "/logs"; }
  bool makeDir(const char*) override { return true; }
  bool writeFile(const char* path, const char* content) override {
    if (failWrite) return false;
    files[path] = content;
    return true;
  }
  bool readFile(const char* path, char* out, size_t maxLen) override {
    if (!files.count(path)) return false;
    strncpy(out, files[path].c_str(), maxLen - 1);
    out[maxLen - 1] = '\0';
    return true;
  }
  bool openAppend(const char* path) override {
    if (failOpen) return false;
    openPath = path;
    return true;
  }
  bool append(const char* line) override {
    if (failWrite) return false;
    files[openPath] += line;
    return true;
  }
  void close() override { openPath.clear(); }

  // Every appended line of every day file, in file name order
  std::vector<std::string> lines() const {
    std::vector<std::string> result;
    for (const auto& file : files) {
      if (file.first.find("keymap") != std::string::npos || file.first.find(".selftest") != std::string::npos) continue;
      size_t start = 0, end;
      while ((end = file.second.find('\n', start)) != std::string::npos) {
        result.push_back(file.second.substr(start, end - start));
        start = end + 1;
      }
    }
    return result;
  }

private:
  std::string openPath;
};

#endif
