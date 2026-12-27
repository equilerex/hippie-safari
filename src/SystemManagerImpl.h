#ifndef SYSTEMMANAGERIMPL_H
#define SYSTEMMANAGERIMPL_H

#include <memory>
#include <Wire.h>
#include <PCF8574.h>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>
#include "../include/SystemManager.h"
#include "../include/Config.h"
#include "ContentManagerImpl.h"
#include "ConfigLoaderImpl.h"
#include "PlaybackControllerImpl.h"
#include "AudioPlayerImpl.h"
#include "ButtonManagerImpl.h"
#include "PlaybackLoggerImpl.h"
#include "SdLogSink.h"
#include "FlashPositionStore.h"
#include "InteractionCoordinator.h"
#include "RtcManagerImpl.h"
#include "DisplayManagerImpl.h"
#include "EasterEggDetectorImpl.h"
#include "WebServerManagerImpl.h"

class SystemManagerImpl : public SystemManager {
private:
  // External I2C bus (RTC + PCF8574 buttons on GPIO18/23)
  TwoWire extI2C{1};
  // Note: OLED uses SW_I2C (bit-banging) on GPIO5/22, doesn't need TwoWire object
  std::unique_ptr<PCF8574> pcf8574[NUM_PCF8574_CHIPS];

  std::unique_ptr<ContentManagerImpl> contentMgr;
  std::unique_ptr<ConfigLoaderImpl> configLoader;
  SdLogSink logSink;
  std::unique_ptr<PlaybackLoggerImpl> logger;
  std::unique_ptr<RtcManagerImpl> rtcMgr;
  std::unique_ptr<DisplayManagerImpl> displayMgr;
  std::unique_ptr<PlaybackControllerImpl> playbackCtrl;
  std::unique_ptr<AudioPlayerImpl> audioPlayer;
  std::unique_ptr<ButtonManagerImpl> buttonMgr;
  std::unique_ptr<EasterEggDetectorImpl> easterEggDetector;
  std::unique_ptr<WebServerManagerImpl> webServerMgr;
  std::unique_ptr<InteractionCoordinator> coordinator;
  EasterEggState easterEggState = {};
  FlashPositionStore positionStore;

  SystemState systemState = SystemState::INITIALIZING;
  char lastError[256] = {0};
  SemaphoreHandle_t i2cMutex = nullptr;  // Serialize I2C access (extI2C + codec I2C)

public:
  SystemManagerImpl() = default;
  ~SystemManagerImpl() override = default;

  bool initialize() override;
  void update() override;
  bool isReady() const override;
  SystemState getSystemState() const override;
  ContentManager* getContentManager() override;
  ConfigLoader* getConfigLoader() override;
  PlaybackController* getPlaybackController() override;
  IAudioPlayer* getAudioPlayer() override;
  ButtonManager* getButtonManager() override;
  PlaybackLogger* getPlaybackLogger() override;
  const char* getLastError() const override;

private:
  bool settingsUnsaved = false;  // Volume and speed
  BoxSettings knownSettings;     // As last applied, so the log of a change has the value before it
  uint32_t settingsChangedMs = 0;
  Maintenance maintenance;
  uint32_t splashSeed = 0, splashCount = 0, splashPositionKept = 0;
  bool splashesUnread = false;   // /splashes.txt was changed
  uint32_t lastUseMs = 0;     // Last button change or sound
  bool clockIsGuess = false;  // The chip had no time, the box runs on from the build time
  time_t buildTimestamp = 0;  // The clock is never earlier than this

  bool initializeSubsystems();
  void serveVisitors();
  void applySettings();
  void loadSplashes();
  void keepSplashPosition();
  void showMaintenance();
  void settingsChanged();  // Apply now, save when quiet
  void saveSettingsWhenQuiet();
  void checkCardWhenQuiet();
  void restartForChangedFiles();
  void pauseForFlash();
  void restart();
};

#endif // SYSTEMMANAGERIMPL_H
