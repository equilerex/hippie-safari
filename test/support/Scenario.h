// Feature test layer: button port bits in, what plays and what is logged out.
// The real coordinator, detector, controller, config loader and logger run on a
// simulated clock; only hardware-facing interfaces are fakes.
#ifndef TEST_SUPPORT_SCENARIO_H
#define TEST_SUPPORT_SCENARIO_H

#include <unity.h>
#include <cctype>
#include <cstdlib>
#include <string>
#include "TestSupport.h"
#include "Fakes.h"
#include "ConfigLoaderImpl.h"
#include "EasterEggDetectorImpl.h"
#include "InteractionCoordinator.h"
#include "PlaybackControllerImpl.h"
#include "PlaybackLoggerImpl.h"

inline time_t scenarioClock() { return 1790000000 + millis() / 1000; }

struct Scenario {
  FakeContentManager content;
  FakeAudioPlayer audio;
  FakeDisplay display;
  FakeRtc rtc;
  MemoryLogSink sink;
  EasterEggState eggState;
  EasterEggDetectorImpl eggs;
  ConfigLoaderImpl config{&content};
  PlaybackLoggerImpl logger{sink, scenarioClock};
  PlaybackControllerImpl playback{&content, &config, &logger};
  SystemState state = SystemState::READY;
  int recoveries = 0;
  InteractionCoordinator coordinator{
      {&content, &playback, &audio, &display, &rtc, &logger, &eggs, &eggState},
      state,
      [this]() { recoveries++; return true; }};
  uint8_t ports[NUM_PCF8574_CHIPS];
  uint8_t buttons;

  explicit Scenario(uint8_t buttonCount = 3) : buttons(buttonCount) {
    resetTestGlobals();
    content.addTypes(buttonCount);
    content.addAllEggs();
    for (uint8_t c = 0; c < NUM_PCF8574_CHIPS; c++) ports[c] = 0xFF;
    logger.initialize();
    playback.setEasterEggState(&eggState);
    playback.initialize();
    coordinator.begin(buttonCount, ports);
  }

  BoxSettings settings{70, 120};
  void allowSettings() {
    coordinator.setSettingsAccess([this]() { return settings; }, [this](const BoxSettings& changed) { settings = changed; });
  }

  void setPort(uint8_t chip, uint8_t port, bool down) {
    if (down) ports[chip] &= ~(1 << port);
    else ports[chip] |= (1 << port);
    coordinator.onPorts(ports);
  }
  void set(uint8_t button, bool down) {
    if (button == PIN_EASTER_EGG) setPort(EASTER_EGG_CHIP, EASTER_EGG_PORT, down);
    else setPort(BUTTON_CHIP_INDEX[button], BUTTON_PORT_INDEX[button], down);
  }
  void press(uint8_t button) { set(button, true); }
  void release(uint8_t button) { set(button, false); }
  // Change the latch without a read, so one onPorts can see several edges.
  void latch(uint8_t button, bool down) {
    uint8_t chip = button == PIN_EASTER_EGG ? EASTER_EGG_CHIP : BUTTON_CHIP_INDEX[button];
    uint8_t port = button == PIN_EASTER_EGG ? EASTER_EGG_PORT : BUTTON_PORT_INDEX[button];
    if (down) ports[chip] &= ~(1 << port);
    else ports[chip] |= (1 << port);
  }
  void readPorts() { coordinator.onPorts(ports); }
  void wait(uint32_t ms) {
    for (uint32_t elapsed = 0; elapsed < ms; elapsed += 10) {
      FakeClock::advance(10);
      if (coordinator.hasPendingButtonChange()) coordinator.onPorts(ports);
      coordinator.tick();
    }
  }
  void hold(uint8_t button, uint32_t ms) {
    press(button);
    wait(ms);
    release(button);
  }
  void click(uint8_t button, uint32_t holdMs = 80, uint32_t gapMs = 120) {
    hold(button, holdMs);
    wait(gapMs);
  }

  // Flush and return all log lines
  std::vector<std::string> log() {
    logger.flushQueue();
    return sink.lines();
  }
  // Lines containing all given fragments, e.g. {"\"evt\":3", "\"end\":\"egg\""}
  int logged(std::initializer_list<std::string> fragments) {
    int count = 0;
    for (const std::string& line : log()) {
      bool all = true;
      for (const std::string& fragment : fragments) {
        // Terminate numbers: "evt":1 must not match "evt":11
        size_t at = line.find(fragment);
        bool found = at != std::string::npos;
        if (found && isdigit(fragment.back())) {
          char next = line[at + fragment.size()];
          found = next == ',' || next == '}';
        }
        all = all && found;
      }
      if (all) count++;
    }
    return count;
  }
  int eggCount(EasterEggPattern pattern) {
    return logged({"\"evt\":11", "\"egg\":" + std::to_string((int)pattern)});
  }
  int eggsTotal() { return logged({"\"evt\":11"}); }

  void expectPlaying(const char* clip) { TEST_ASSERT_EQUAL_STRING(clip, audio.current().c_str()); }
  void expectSilent() { TEST_ASSERT_FALSE_MESSAGE(audio.isPlaying(), "audio still playing"); }
  void expectEgg(EasterEggPattern pattern) {
    expectPlaying(getEasterEggPatternName(pattern));
    TEST_ASSERT_EQUAL_MESSAGE(1, eggCount(pattern), getEasterEggPatternName(pattern));
    TEST_ASSERT_EQUAL_MESSAGE(1, eggsTotal(), "a second egg fired");
  }

  // Nothing left over after a quiet stretch
  void expectNoLinger() {
    for (uint8_t b = 0; b < buttons; b++) release(b);
    release(PIN_EASTER_EGG);
    wait(40000);
    expectSilent();
    TEST_ASSERT_EQUAL_MESSAGE(0, logger.getQueueSize(), "log queue not flushed");
    TEST_ASSERT_TRUE(state == SystemState::READY);
    TEST_ASSERT_EQUAL_STRING("standby", display.screen.c_str());
    TEST_ASSERT_EQUAL_MESSAGE(logged({"\"evt\":2"}), logged({"\"evt\":3"}) - logged({"\"evt\":3", "\"end\":\"error\""}),
                              "a started clip never ended");
    TEST_ASSERT_EQUAL_MESSAGE(logged({"\"evt\":11"}), logged({"\"evt\":12"}), "an egg never ended");
    // No lockout or half gesture left: a click just plays a clip
    int before = eggsTotal();
    click(1);
    wait(1000);
    TEST_ASSERT_EQUAL_MESSAGE(before, eggsTotal(), "leftover gesture fired an egg");
    TEST_ASSERT_EQUAL_STRING_MESSAGE("B", audio.current().substr(0, 1).c_str(), "click did not play");
  }
};

#endif
