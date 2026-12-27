#ifndef INTERACTION_COORDINATOR_H
#define INTERACTION_COORDINATOR_H

#include <cstdint>
#include <cstddef>
#include <functional>
#include "../include/Config.h"
#include "../include/ContentManager.h"
#include "../include/PlaybackController.h"
#include "../include/AudioPlayer.h"
#include "../include/DisplayManager.h"
#include "../include/RtcManager.h"
#include "../include/PlaybackLogger.h"
#include "../include/EasterEggDetector.h"
#include "../include/LogFlushPolicy.h"
#include "ButtonEdgeProcessor.h"

struct CoordinatorModules {
  ContentManager* content;
  PlaybackController* playback;
  IAudioPlayer* audio;
  DisplayManager* display;
  RtcManager* rtc;
  PlaybackLogger* logger;
  EasterEggDetector* eggs;
  EasterEggState* eggState;
};

// Everything that happens after boot: button edges to clips and eggs, clip end,
// SD recovery, log flushing, heartbeat and health. Talks to interfaces only, so
// the native scenarios (test/test_interaction) drive the same code.
class InteractionCoordinator {
public:
  // recover: re-initialise the hardware after the SD card came back
  InteractionCoordinator(const CoordinatorModules& modules, SystemState& systemState,
                         std::function<bool()> recover)
      : modules(modules), systemState(systemState), recover(recover) {}

  // Call once content is known. ports is the current PCF8574 state.
  void begin(uint8_t buttonCount, const uint8_t (&ports)[NUM_PCF8574_CHIPS]);

  void onPorts(const uint8_t (&ports)[NUM_PCF8574_CHIPS]);
  bool hasPendingButtonChange() const { return edges.hasPendingChange(); }

  // Call every loop tick
  void tick();

  // While the files page has a file open: no log writing, no card restart, no recovery. Each of
  // them would close or unmount that file. Clips and buttons go on.
  void setCardBusy(bool busy) { cardBusy = busy; }

  // Asked once an hour, for the log
  void setVitals(std::function<BoxVitals()> read) { readVitals = std::move(read); }

  // Someone opened the web pages
  void onWebAccess();

  // Body of GET /health
  void healthJson(char* out, size_t maxLen) const;

private:
  CoordinatorModules modules;
  SystemState& systemState;
  std::function<bool()> recover;

  ButtonEdgeProcessor edges;
  LogFlushPolicy flushPolicy;
  bool eggsReady = false;
  bool cardBusy = false;
  std::function<BoxVitals()> readVitals;
  uint8_t lastPresses[2] = {0xFF, 0xFF};
  uint32_t lastRetryMs = 0;
  uint32_t lastHeartbeatMs = 0;
  uint32_t pressesSinceHeartbeat = 0;
  bool wasDegraded = false;
  bool noticeShowing = false;
  uint32_t noticeStartMs = 0;

  void handleEdge(const ButtonEdge& edge);
  // False if the egg has no clip or the file does not open. The caller then
  // treats the release as a click. atMs is the timestamp of this port read.
  bool playEgg(EasterEggPattern pattern, EggMoment at, uint32_t atMs);
  void playClick(uint8_t button);
  void onAudioIdle();
  void showHealthNotice();
  void maintainLog(bool isPlaying);
  void recoverFromStandby();
};

#endif // INTERACTION_COORDINATOR_H
