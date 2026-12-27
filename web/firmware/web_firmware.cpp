// Browser entry point. The firmware's own modules run here unchanged. This file
// only replaces the hardware: buttons, clock, SD card, speaker and display.
// The picture on the screen is drawn by the box's own ScreenPainter.
#include <emscripten/emscripten.h>
#include <ArduinoJson.h>
#include <ctime>
#include <map>
#include <memory>
#include <string>

#include <Arduino.h>
#include <SD.h>
#include "ConfigLoaderImpl.h"
#include "ContentManagerImpl.h"
#include "EasterEggDetectorImpl.h"
#include "InteractionCoordinator.h"
#include "PlaybackControllerImpl.h"
#include "PlaybackLoggerImpl.h"
#include "ScreenPainter.h"
#include "build/splashes.h"  // SPLASHES_FILE_TEXT, from the sample card. Written by npm run wasm

uint32_t g_webMillis = 0;
SilentSerial Serial;
SPIClass SPI;
SDClass SD;
// The board defines this in SystemManagerImpl.cpp
uint8_t NUM_BUTTON_TYPES = MAX_BUTTON_TYPES;

// Config times end in "Z" but the board treats them as local wall time. The page
// passes wall time as UTC epoch, so the browser's timezone must not apply.
extern "C" struct tm* localtime(const time_t* time) { return gmtime(time); }

EM_JS(double, hookPlayClip, (const char* path, int playId), {
  return Module.hooks.playClip(UTF8ToString(path), playId);
});
EM_JS(void, hookLog, (const char* line), { Module.hooks.log(UTF8ToString(line)); });
EM_JS(void, hookSavePosition, (const char* key, const char* value), {
  Module.hooks.savePosition(UTF8ToString(key), UTF8ToString(value));
});
EM_JS(void, hookStopClip, (), { Module.hooks.stopClip(); });
EM_JS(void, hookDisplay, (const char* line1, const char* line2), {
  Module.hooks.display(UTF8ToString(line1), UTF8ToString(line2));
});

namespace {

time_t g_epoch = 0;
time_t wallClock() { return g_epoch; }

class WebAudioPlayer : public IAudioPlayer {
public:
  bool initialize() override { return true; }
  bool playFile(const char* path) override {
    playing = false;
    ended = false;
    double length = hookPlayClip(path, ++playId);
    if (length < 0) return false;
    durationMs = (uint32_t)length;
    playing = true;
    return true;
  }
  void stop() override {
    playing = false;
    hookStopClip();
  }
  bool isPlaying() const override { return playing; }
  bool process() override {
    if (playing && ended) {
      playing = false;
      return false;
    }
    return true;
  }
  uint32_t getDurationMs() const override { return durationMs; }
  // Events of an older clip carry an older id and are ignored
  void clipEnded(int id) {
    if (id == playId) ended = true;
  }
  // The coordinator sees playback stopped on its own and logs it as an error
  void clipFailed(int id) {
    if (id == playId) playing = false;
  }
  void setVolume(float) override {}
  float getVolume() const override { return 1.0f; }
  const AudioStreamState& getStreamState() const override { return stream; }
  bool isHealthy() const override { return true; }
  const char* getLastError() const override { return ""; }

private:
  int playId = 0;
  bool playing = false;
  bool ended = false;
  uint32_t durationMs = 0;
  AudioStreamState stream;
};

class WebDisplay : public DisplayManager {
public:
  WebDisplay() {
    u8g2_Setup_sh1106_i2c_128x64_noname_f(&picture, U8G2_R0, noHardware, noHardware);
    SplashList waiting(SPLASHES_FILE_TEXT), atWork(SPLASHES_FILE_TEXT, SplashList::Part::MAINTENANCE);
    waiting.resume(webRandom(), 0);
    painter.setSplashes(std::move(waiting), std::move(atWork));
  }
  bool initialize(TwoWire*) override { return true; }
  bool isAvailable() const override { return true; }
  // The hook has the same as text, for screen readers
  void showNowPlaying(const char* filename) override {
    show(Screen::nowPlaying(filename));
    hookDisplay("Playing:", withoutEnding(filename).c_str());
  }
  void showEasterEgg(const char* eggTitle, const char* filename, bool shrug) override {
    show(Screen::easterEgg(eggTitle, filename, shrug));
    hookDisplay((std::string("Naughty <3: Easter egg: ") + eggTitle).c_str(), withoutEnding(filename).c_str());
  }
  void showStandby() override {
    show(Screen::waiting());
    hookDisplay("Hippy Safari", "");
  }
  void showDebug(const char* line1, const char* line2) override {
    show(Screen::message(line1, line2));
    hookDisplay(line1 ? line1 : "", line2 ? line2 : "");
  }
  void clear() override {
    show(Screen());
    hookDisplay("", "");
  }
  const char* getLastError() const override { return ""; }

  // The page plays a clip again by itself: its name shows until the box shows something else, or null
  void showReplay(const char* filename) { show(filename ? Screen::nowPlaying(filename) : boxScreen, false); }

  // 128 x 64 pixels in the bytes of the display, or null when nothing changed
  const uint8_t* draw(uint32_t nowMs) {
    if (!isNew && (!waitMs || nowMs - drawnMs < waitMs)) return nullptr;
    if (isNew) shownSinceMs = nowMs;
    waitMs = painter.draw(&picture, screen, nowMs - shownSinceMs, nowMs, isNew).waitMs;
    drawnMs = nowMs;
    isNew = false;
    return u8g2_GetBufferPtr(&picture);
  }

private:
  u8g2_t picture;
  ScreenPainter painter{webRandom};
  Screen screen, boxScreen;
  bool isNew = false;
  uint32_t shownSinceMs = 0, drawnMs = 0, waitMs = 0;

  void show(const Screen& next, bool fromBox = true) {
    if (fromBox) boxScreen = next;
    screen = next;
    isNew = true;
  }
  static uint8_t noHardware(u8x8_t*, uint8_t, uint8_t, void*) { return 1; }
  static uint32_t webRandom() { return (uint32_t)(emscripten_random() * 4294967040.0); }
  static std::string withoutEnding(const char* filename) {
    std::string name = filename ? filename : "";
    return name.substr(0, name.rfind('.'));
  }
};

class WebRtc : public RtcManager {
public:
  bool initialize(TwoWire*) override { return true; }
  bool isAvailable() const override { return g_epoch != 0; }
  time_t now() const override { return g_epoch; }
  bool setTime(time_t) override { return false; }
  const char* getLastError() const override { return ""; }
};

// Log lines go to the page, which sends them on. It always reports success, or
// the coordinator shows "Telemetry disabled", and keeps no lines, or memory grows.
class PageLogSink : public ILogSink {
public:
  bool exists(const char* path) override { return std::string(path) == PATH_LOGS_ROOT; }
  bool makeDir(const char*) override { return true; }
  bool writeFile(const char*, const char* content) override {
    lastWritten = content;
    return true;
  }
  // The boot self-test reads back what it just wrote
  bool readFile(const char*, char* out, size_t maxLen) override {
    strncpy(out, lastWritten.c_str(), maxLen - 1);
    out[maxLen - 1] = '\0';
    return true;
  }
  bool openAppend(const char*) override { return true; }
  bool append(const char* line) override {
    hookLog(line);
    return true;
  }
  void close() override {}

private:
  std::string lastWritten;
};

// The page keeps them in the browser and hands them in before fw_boot()
class PagePositionStore : public PositionStore {
public:
  std::map<std::string, std::string> values;
  std::string load(const std::string& key) override { return values[key]; }
  void save(const std::string& key, const std::string& value) override {
    values[key] = value;
    hookSavePosition(key.c_str(), value.c_str());
  }
} positions;

struct Box {
  ContentManagerImpl content;
  ConfigLoaderImpl config{&content};
  PageLogSink sink;
  PlaybackLoggerImpl logger{sink, wallClock};
  PlaybackControllerImpl playback{&content, &config, &logger};
  WebAudioPlayer audio;
  WebDisplay display;
  WebRtc rtc;
  EasterEggDetectorImpl eggs;
  EasterEggState eggState = {};
  SystemState state = SystemState::INITIALIZING;
  InteractionCoordinator coordinator{{&content, &playback, &audio, &display, &rtc, &logger, &eggs, &eggState},
                                     state,
                                     []() { return true; }};
  uint8_t ports[NUM_PCF8574_CHIPS];
  bool portsChanged = false;

  Box() {
    for (uint8_t& port : ports) port = 0xFF;  // Active low: nothing pressed
  }
};

std::unique_ptr<Box> box;
std::string result;

const char* toResult(const DynamicJsonDocument& doc) {
  result.clear();
  serializeJson(doc, result);
  return result.c_str();
}

bool hasClips(const TypeContent& type, const std::string& mode) {
  std::string prefix = mode + "/";
  for (const std::string& variant : type.variants) {
    if (variant.rfind(prefix, 0) == 0) return true;
  }
  return false;
}

// First minute after now at which the window goes from closed to open, asked of
// the firmware minute by minute so no window rule is repeated here. 0 if never.
time_t nextOpening(const TimeWindow& window, time_t now) {
  time_t from = now - now % 60;
  bool wasOpen = box->config.isTimeWindowActive(window, from);
  for (time_t at = from + 60; at <= from + 8 * 86400; at += 60) {
    bool open = box->config.isTimeWindowActive(window, at);
    if (open && !wasOpen) return at;
    wasOpen = open;
  }
  return wasOpen ? from : 0;
}

}  // namespace

extern "C" {

EMSCRIPTEN_KEEPALIVE void fw_sd_add(const char* path, const char* text) { SD.addFile(path, text); }

EMSCRIPTEN_KEEPALIVE void fw_position(const char* key, const char* value) { positions.values[key] = value; }

// Same order as SystemManagerImpl::initializeSubsystems(). Returns the number of
// types, 0 if there is no content.
EMSCRIPTEN_KEEPALIVE int fw_boot(uint32_t nowMs, double epoch) {
  g_webMillis = nowMs;
  g_epoch = (time_t)epoch;
  NUM_BUTTON_TYPES = MAX_BUTTON_TYPES;
  box.reset(new Box());
  box->playback.setEasterEggState(&box->eggState);
  box->playback.setPositionStore(&positions);
  if (!box->content.initialize()) return 0;
  g_tuning.loadFromSD();
  box->logger.initialize();
  uint8_t typeCount = box->content.getTypeCount();
  NUM_BUTTON_TYPES = typeCount;
  if (!box->playback.initialize()) return 0;
  box->coordinator.begin(typeCount, box->ports);
  box->state = SystemState::READY;
  box->display.showStandby();
  return typeCount;
}

EMSCRIPTEN_KEEPALIVE const uint8_t* fw_screen(uint32_t nowMs) { return box ? box->display.draw(nowMs) : nullptr; }
// Empty: back to what the box shows
EMSCRIPTEN_KEEPALIVE void fw_replay(const char* filename) {
  if (box) box->display.showReplay(filename[0] ? filename : nullptr);
}

// button: type index, or PIN_EASTER_EGG (255) for the secret button
EMSCRIPTEN_KEEPALIVE void fw_button(int button, int down) {
  if (!box || button < 0) return;
  bool secret = button == PIN_EASTER_EGG;
  if (!secret && button >= MAX_BUTTON_TYPES) return;
  uint8_t chip = secret ? EASTER_EGG_CHIP : BUTTON_CHIP_INDEX[button];
  uint8_t mask = 1 << (secret ? EASTER_EGG_PORT : BUTTON_PORT_INDEX[button]);
  if (down) box->ports[chip] &= ~mask;
  else box->ports[chip] |= mask;
  box->portsChanged = true;
}

// One loop() pass, as SystemManagerImpl::update()
EMSCRIPTEN_KEEPALIVE void fw_update(uint32_t nowMs, double epoch) {
  if (!box) return;
  g_webMillis = nowMs;
  g_epoch = (time_t)epoch;
  if (box->portsChanged || box->coordinator.hasPendingButtonChange()) {
    box->portsChanged = false;
    box->coordinator.onPorts(box->ports);
  }
  box->coordinator.tick();
}

EMSCRIPTEN_KEEPALIVE void fw_clip_ended(int playId) {
  if (box) box->audio.clipEnded(playId);
}
// The page's stop button. The box has none, so it is logged like a clip that was
// cut off by a press, never as heard to the end.
EMSCRIPTEN_KEEPALIVE void fw_stop() {
  if (!box) return;
  box->playback.endCurrent(EndReason::CLICK);
  box->audio.stop();
  box->display.showStandby();
}
// The page changes the speed itself. This is for the log only. changed: somebody moved the slider
EMSCRIPTEN_KEEPALIVE void fw_speed(int percent, int changed) {
  if (!box) return;
  static int before = DEFAULT_SPEED_PERCENT;
  if (changed) box->logger.logSpeedChanged({(uint8_t)before, (uint8_t)percent, 1, ChangedBy::PAGE});
  else box->logger.setClipSpeed(percent);
  before = percent;
}
// The page is closing: hand over what is still queued
EMSCRIPTEN_KEEPALIVE void fw_flush_log() {
  if (box) box->logger.flushQueue();
}
EMSCRIPTEN_KEEPALIVE void fw_clip_failed(int playId) {
  if (box) box->audio.clipFailed(playId);
}

// The mode the firmware selects for every type at a time
EMSCRIPTEN_KEEPALIVE const char* fw_selection_json(double epoch) {
  DynamicJsonDocument doc(32768);
  JsonArray types = doc.to<JsonArray>();
  for (uint8_t i = 0; box && i < box->content.getTypeCount(); i++) {
    const TypeContent* type = box->content.getType(i);
    ModeSelectionResult selection = box->config.selectModeForTime(i, (time_t)epoch);
    JsonObject entry = types.createNestedObject();
    entry["index"] = i;
    entry["folder"] = type->folderName;
    entry["mode"] = selection.modeName;
    entry["prepend"] = selection.prepend;
    entry["base"] = selection.baseMode;
    entry["open"] = selection.openModes;
    entry["hasClips"] = hasClips(*type, selection.modeName);
    entry["baseHasClips"] = hasClips(*type, selection.baseMode);
  }
  return toResult(doc);
}

// Every time window on the card. nextStart is when it next opens.
EMSCRIPTEN_KEEPALIVE const char* fw_windows_json(double now) {
  DynamicJsonDocument doc(262144);
  JsonArray windows = doc.to<JsonArray>();
  for (uint8_t i = 0; box && i < box->content.getTypeCount(); i++) {
    const TypeContent* type = box->content.getType(i);
    for (const ModeConfig& mode : type->modes) {
      for (const TimeWindow& window : mode.timeWindows) {
        bool absolute = window.type == TimeWindowType::ABSOLUTE_EVENT;
        JsonObject entry = windows.createNestedObject();
        entry["index"] = i;
        entry["folder"] = type->folderName;
        entry["mode"] = mode.modeName;
        entry["absolute"] = absolute;
        entry["nextStart"] = (double)(absolute ? window.absoluteStartTime : nextOpening(window, (time_t)now));
        if (absolute) {
          entry["end"] = (double)window.absoluteEndTime;
        } else {
          entry["dayMask"] = window.dayMask;
          entry["startMinute"] = window.startHour * 60 + window.startMin;
          entry["endMinute"] = window.endHour * 60 + window.endMin;
        }
      }
    }
  }
  return toResult(doc);
}

}  // extern "C"
