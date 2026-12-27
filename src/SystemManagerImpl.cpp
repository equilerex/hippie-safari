#include <Arduino.h>
#include <ctime>
#include <cstring>
#include <string.h>
#include <string>
#include <sys/time.h>
#include <esp_system.h>
#include <SD.h>
#include "SystemManagerImpl.h"
#include "ButtonManagerImpl.h"
#include "CardPath.h"
#include "../include/Config.h"
#include "../include/ClockCorrection.h"

// The open files page asks for something once a minute
static constexpr uint32_t PAGE_LEFT_MS = 90000;

// Instantiate extern variables from Config.h
uint8_t NUM_BUTTON_TYPES = MAX_BUTTON_TYPES;  // Full range until content discovery narrows it below
// BUTTON_CHIP_INDEX and BUTTON_PORT_INDEX live in ButtonPinMap.cpp, shared with the web build

// I2C Scanner Helper for systematic debugging (and stabilization delay)
static void scanI2CBus(TwoWire& wire, const char* label) {
  Serial.print("[I2C SCAN] ");
  Serial.print(label);
  Serial.println(":");
  int nDevices = 0;
  for (uint8_t address = 1; address < 127; address++) {
    wire.beginTransmission(address);
    byte error = wire.endTransmission();
    if (error == 0) {
      Serial.print("  -> Found device at 0x");
      if (address < 16) Serial.print("0");
      Serial.println(address, HEX);
      nDevices++;
    } else if (error == 4) {
      Serial.print("  -> Unknown error at 0x");
      if (address < 16) Serial.print("0");
      Serial.println(address, HEX);
    }
  }
  if (nDevices == 0) {
    Serial.println("  -> No I2C devices responded");
  }
}

static const char* resetReasonName() {
  switch (esp_reset_reason()) {
    case ESP_RST_POWERON: return "poweron";
    case ESP_RST_BROWNOUT: return "brownout";
    case ESP_RST_PANIC: return "panic";
    case ESP_RST_INT_WDT:
    case ESP_RST_TASK_WDT:
    case ESP_RST_WDT: return "wdt";
    case ESP_RST_SW: return "sw";
    default: return "other";
  }
}

// Global pointer for ISR (only one SystemManager instance)
static SystemManagerImpl* g_systemManager = nullptr;

// ISR for PCF8574 INT pin (GPIO 19) - MUST be fast, no I2C calls
void IRAM_ATTR onPCF8574IntISR() {
  if (g_systemManager) {
    // Just set flag - main loop handles I2C to avoid ISR timeout
    ButtonManagerImpl* btnMgr = static_cast<ButtonManagerImpl*>(g_systemManager->getButtonManager());
    if (btnMgr) {
      btnMgr->interruptPending = true;  // Non-blocking flag
    }
  }
}

bool SystemManagerImpl::initialize() {
  systemState = SystemState::INITIALIZING;

  // Save global pointer for ISR
  g_systemManager = this;

  // Create I2C access mutex (serialize audio codec + external I2C)
  i2cMutex = xSemaphoreCreateMutex();
  if (!i2cMutex) {
    Serial.println("[ERROR] Failed to create I2C mutex");
    return false;
  }

  // First, so people see that the box is starting
  displayMgr.reset(new DisplayManagerImpl());
  displayMgr->initialize(nullptr);

  // WiFi AP and web server do not depend on the card or the sound
  webServerMgr.reset(new WebServerManagerImpl());
  webServerMgr->setHealthProvider([this]() {
    char json[160] = "{}";
    if (coordinator) coordinator->healthJson(json, sizeof(json));
    std::string health = json;
    health.pop_back();
    return health + (health.size() > 1 ? "," : "") + "\"freeHeap\":" + std::to_string(ESP.getFreeHeap()) +
           ",\"idleS\":" + std::to_string((millis() - lastUseMs) / 1000) +
           ",\"filesOpen\":" + (webServerMgr && webServerMgr->files().usedWithin(PAGE_LEFT_MS) ? "true" : "false") +
           ",\"audioGapMs\":" + std::to_string(audioPlayer ? audioPlayer->longestGapMs() : 0) +
           ",\"screenFrameMs\":" + std::to_string(displayMgr->slowestFrameUs() / 1000) +
           ",\"screenMisses\":" + std::to_string(displayMgr->missedAnswerCount()) + "}";
  });
  webServerMgr->setKeepPlaying([this]() {
    feedLoopWDT();
    uint32_t start = millis();
    do serveVisitors();
    while (audioPlayer->needsTime() && millis() - start < 300);  // Sound first, then the next piece of the page
  });
  FileRoutes::Box filesBox;
  filesBox.cardReady = [this]() { return systemState != SystemState::INITIALIZING && contentMgr->getContentState().sdAvailable; };
  filesBox.setCardBusy = [this](bool busy) { coordinator->setCardBusy(busy); };
  filesBox.keepPlaying = [this]() {
    feedLoopWDT();
    serveVisitors();
  };
  filesBox.stopClip = [this]() {
    if (audioPlayer->isPlaying()) audioPlayer->stop();
  };
  filesBox.flushLog = [this]() {
    logger->flushQueue();
    return logger->getQueueSize() == 0;
  };
  filesBox.forgetClipList = [this]() { contentMgr->forgetSavedList(); };
  filesBox.splashesChanged = [this]() { splashesUnread = true; };
  filesBox.readClock = []() { return time(nullptr); };
  webServerMgr->files().setBox(filesBox);
  webServerMgr->setPageListener([this]() {
    if (coordinator) coordinator->onWebAccess();
  });
  webServerMgr->addPercentSetting("/volume", MIN_VOLUME_PERCENT, MAX_VOLUME_PERCENT, g_tuning.volumePercent, [this]() {
    uint8_t before = knownSettings.volumePercent;
    settingsChanged();
    if (logger && before != g_tuning.volumePercent) logger->logVolumeChanged({before, g_tuning.volumePercent, 1, ChangedBy::PAGE});
  });
  webServerMgr->addPercentSetting("/speed", DEFAULT_SPEED_PERCENT, MAX_SPEED_PERCENT, g_tuning.speedPercent, [this]() {
    uint8_t before = knownSettings.speedPercent;
    settingsChanged();
    if (logger && before != g_tuning.speedPercent) logger->logSpeedChanged({before, g_tuning.speedPercent, 1, ChangedBy::PAGE});
  });
  webServerMgr->setClockHandlers([]() { return time(nullptr); }, [this](time_t wallTime) {
    if (wallTime < buildTimestamp || !rtcMgr || !rtcMgr->setTime(wallTime)) return false;
    clockIsGuess = false;
    Serial.print("[CONF] Clock set by a phone: ");
    Serial.println(ctime(&wallTime));
    return true;
  });
  webServerMgr->setPhoneTimeJudge([this](time_t phoneTime) {
    return ClockCorrection::judge(time(nullptr), phoneTime, clockIsGuess) == ClockCorrection::Answer::SET;
  });
  if (!webServerMgr->initialize()) {
    Serial.print("[WARNING] WebServerManager init failed: ");
    Serial.println(webServerMgr->getLastError());
    // Non-fatal; system continues without the log viewer
  }

  // Create all subsystems (except PCF8574 — needs extI2C bus initialized first)
  contentMgr.reset(new ContentManagerImpl());
  configLoader.reset(new ConfigLoaderImpl(contentMgr.get()));
  logger.reset(new PlaybackLoggerImpl(logSink));
  playbackCtrl.reset(new PlaybackControllerImpl(contentMgr.get(), configLoader.get(), logger.get()));
  audioPlayer.reset(new AudioPlayerImpl());
  rtcMgr.reset(new RtcManagerImpl(logger.get()));
  easterEggDetector.reset(new EasterEggDetectorImpl());
  playbackCtrl->setEasterEggState(&easterEggState);
  playbackCtrl->setPositionStore(&positionStore);
  contentMgr->setProgressListener([this](uint8_t percent) {
    if (systemState == SystemState::INITIALIZING) displayMgr->showStarting(20 + percent * 6 / 10);
  });
  coordinator.reset(new InteractionCoordinator(
      {contentMgr.get(), playbackCtrl.get(), audioPlayer.get(), displayMgr.get(), rtcMgr.get(), logger.get(),
       easterEggDetector.get(), &easterEggState},
      systemState, [this]() { return initializeSubsystems(); }));

  coordinator->setSettingsAccess([this]() { return knownSettings; }, [this](const BoxSettings& settings) {
    g_tuning.volumePercent = settings.volumePercent;
    g_tuning.speedPercent = settings.speedPercent;
    settingsChanged();
  });

  coordinator->setVitals([this]() {
    BoxVitals vitals;
    vitals.known = true;
    vitals.freeHeap = ESP.getFreeHeap();
    vitals.largestBlock = ESP.getMaxAllocHeap();
    vitals.audioGapMs = audioPlayer->takeLongestGapMs();
    vitals.clockDriftS = rtcMgr->resync();
    return vitals;
  });

  displayMgr->showStarting(20);
  bool ok = initializeSubsystems();
  if (ok) displayMgr->showReady(g_tuning.speedPercent, g_tuning.volumePercent);
  else displayMgr->showDebug("Problem:", contentMgr->getContentState().contentDiscovered ? "sound" : contentMgr->getContentState().sdAvailable ? "no clips" : "SD card");
  // After the subsystems, so the clock is set when it can be
  logger->logBoot(resetReasonName(), knownSettings);
  systemState = ok ? SystemState::READY : SystemState::STANDBY;
  return ok;
}

bool SystemManagerImpl::initializeSubsystems() {
  // Initialize external I2C bus (shared by RTC, OLED, PCF8574)
  Serial.print("[DEBUG] Initializing external I2C bus: SDA=GPIO");
  Serial.print(PIN_EXT_I2C_SDA);
  Serial.print(", SCL=GPIO");
  Serial.println(PIN_EXT_I2C_SCL);

  int result = extI2C.begin(PIN_EXT_I2C_SDA, PIN_EXT_I2C_SCL);
  delay(50);  // Allow I2C pins to electrically pull high and stabilize
  Serial.print("[DEBUG] extI2C.begin() returned: ");
  Serial.println(result);
  Serial.println("[DEBUG] External I2C bus ready");
  scanI2CBus(extI2C, "At startup");

  // Skip I2C scan - it corrupts PCF8574 state before button manager init
  // TODO: Move scan to after button init if debug output needed

  // Construct all PCF8574 chips after bus is ready, passing extI2C explicitly
  Serial.println("[DEBUG] Constructing PCF8574 chips on extI2C...");
  PCF8574* chipPtrs[NUM_PCF8574_CHIPS];
  for (uint8_t c = 0; c < NUM_PCF8574_CHIPS; c++) {
    pcf8574[c].reset(new PCF8574(PCF8574_ADDRESSES[c], &extI2C));
    chipPtrs[c] = pcf8574[c].get();
  }
  buttonMgr.reset(new ButtonManagerImpl(chipPtrs));

  // Attach interrupt handler to PCF8574 INT pin (GPIO 19)
  Serial.println("[DEBUG] Attaching PCF8574 INT handler to GPIO 19...");
  pinMode(19, INPUT_PULLUP);
  attachInterrupt(digitalPinToInterrupt(19), onPCF8574IntISR, FALLING);

  // Initialize in dependency order
  // Content discovery (normal + easter eggs happen together)
  if (!contentMgr->initialize()) {
    snprintf(lastError, sizeof(lastError), "ContentManager init failed: %s", contentMgr->getLastError());
    systemState = SystemState::STANDBY;
    return false;
  }

  // Initialize RTC and sync the ESP32 system clock BEFORE anything that
  // timestamps files (logger, keymap) runs — logger->initialize() writes
  // /logs/keymap.json immediately, and PlaybackLoggerImpl timestamps every
  // event via time(nullptr). Doing this after logger init meant the system
  // clock was still at its power-on default (epoch 0) for keymap.json and
  // any log entries created before RTC sync — surfaced as FAT-epoch
  // timestamps (e.g. keymap.json dated Dec 31 1979) and /logs/1970-01-01.json.
  Serial.println("[DEBUG] Initializing RTC...");
  if (!rtcMgr->initialize(&extI2C)) {
    Serial.print("[DEBUG] RTC init warning: ");
    Serial.println(rtcMgr->getLastError());
    // Non-fatal; mode selection will fall back to "default" mode
  } else if (!rtcMgr->isAvailable()) {
    // initialize() returns true even when the chip responded but reported
    // lostPower() — that case was previously swallowed here, so the actual
    // warning (rtcMgr->getLastError()) never made it to the console.
    Serial.print("[DEBUG] RTC init warning: ");
    Serial.println(rtcMgr->getLastError());
  } else {
    Serial.println("[DEBUG] RTC initialized successfully");
  }

  scanI2CBus(extI2C, "After RTC init");

  // CRITICAL WARNING: RTClib begin() resets the TwoWire port 1 (extI2C) pins back to defaults.
  // We must re-establish GPIO 18/23 here. DO NOT REMOVE THIS CALL or the delay(50)!
  // The delay is electrically required to let the open-drain SDA/SCL lines pull high and stabilize.
  extI2C.begin(PIN_EXT_I2C_SDA, PIN_EXT_I2C_SCL);
  delay(50);  // Bus stabilization delay
  scanI2CBus(extI2C, "After RTC restore");

  // Sync ESP32 system time from RTC if available, else use compile timestamp
  time_t currentTime = rtcMgr->now();
  Serial.print("[DEBUG] RTC raw now(): ");
  Serial.println((long)currentTime);
  struct tm buildTime = {};
  char* strptimeResult = strptime(__DATE__ " " __TIME__, "%b %d %Y %H:%M:%S", &buildTime);
  Serial.print("[DEBUG] strptime(\"" __DATE__ " " __TIME__ "\") returned: ");
  Serial.println(strptimeResult ? "success" : "FAILED (nullptr)");
  if (strptimeResult != nullptr) {
    time_t compileTime = mktime(&buildTime);
    Serial.print("[DEBUG] Parsed compile time: ");
    Serial.print((long)compileTime);
    Serial.print(" (");
    Serial.print(ctime(&compileTime));
    Serial.println(")");

    // Unset, or running from an older build time after the RTC lost its battery
    buildTimestamp = compileTime;
    if (currentTime < compileTime) {
      clockIsGuess = true;
      currentTime = compileTime;
      timeval tv = {currentTime, 0};
      settimeofday(&tv, nullptr);
      rtcMgr->setTime(currentTime);  // Persist to RTC hardware so it survives power cycles
      Serial.print("[BOOT] Time synced to compile, written to RTC: ");
      Serial.println(ctime(&currentTime));
    } else {
      // RtcManagerImpl already set the system clock from the RTC
      Serial.print("[BOOT] RTC time: ");
      Serial.println(ctime(&currentTime));
    }
  }

  // Optional /safari-conf.json override for button/easter-egg timings (SD already mounted above)
  uint8_t unsavedVolume = g_tuning.volumePercent, unsavedSpeed = g_tuning.speedPercent;
  g_tuning.loadFromSD();
  loadSplashes();
  if (settingsUnsaved) {
    g_tuning.volumePercent = unsavedVolume;
    g_tuning.speedPercent = unsavedSpeed;
  }
  applySettings();
  Serial.print("[BOOT] Volume: ");
  Serial.print(g_tuning.volumePercent);
  Serial.print(", speed: ");
  Serial.println(g_tuning.speedPercent);

  // Logger initializes after the clock is synced so keymap.json and every
  // subsequent log entry get a real timestamp instead of the epoch default.
  if (!logger->initialize()) {
    snprintf(lastError, sizeof(lastError), "PlaybackLogger init failed: %s", logger->getLastError());
    // Logger failure is not fatal
  }

  // Log content discovery results
  uint8_t typeCount = contentMgr->getTypeCount();

  // Narrow button count down to what was actually discovered (discoverContent()
  // itself was capped at MAX_BUTTON_TYPES above, so typeCount is already <= 7).
  // Without this, NUM_BUTTON_TYPES stayed at its stale default forever, so any
  // button beyond that count silently produced no events despite having content.
  NUM_BUTTON_TYPES = typeCount;

  Serial.print("[BOOT] Content scan: ");
  Serial.print(typeCount);
  Serial.println(" types");
  for (uint8_t i = 0; i < typeCount; i++) {
    const TypeContent* type = contentMgr->getType(i);
    if (type) {
      Serial.print("[BOOT]   Type");
      Serial.print(i);
      Serial.print(": ");
      Serial.print(type->folderName.c_str());
      Serial.print(" (");
      Serial.print(contentMgr->getVariantCount(i));
      Serial.println(" variants)");
    }
  }
  Serial.println("[BOOT] Ready");

  if (systemState == SystemState::INITIALIZING) displayMgr->showStarting(80);
  displayMgr->releasePins();
  bool audioReady = audioPlayer->initialize();
  displayMgr->restorePins();
  if (!audioReady) {
    snprintf(lastError, sizeof(lastError), "AudioPlayer init failed: %s", audioPlayer->getLastError());
    return false;
  }

  scanI2CBus(extI2C, "After AudioPlayer init");

  Serial.println("[DEBUG] Initializing ButtonManager...");
  // CRITICAL WARNING: AudioPlayer initialize() (audioKit->begin()) resets I2C registers and pin mappings.
  // We must re-establish GPIO 18/23 here before initializing ButtonManager. 
  // DO NOT REMOVE THIS CALL or the delay(50)! The delay is electrically required to let lines pull high.
  extI2C.begin(PIN_EXT_I2C_SDA, PIN_EXT_I2C_SCL);
  delay(50);  // Bus stabilization delay
  scanI2CBus(extI2C, "Before ButtonManager init");
  if (!buttonMgr->initialize()) {
    Serial.print("[DEBUG] ButtonManager init warning: ");
    Serial.println(buttonMgr->getLastError());
    Serial.println("[WARNING] Buttons disabled — PCF8574 not responding. Check I2C wiring.");
    // Non-fatal; system continues but buttons won't work
  } else {
    Serial.println("[DEBUG] ButtonManager initialized successfully");
  }

  if (!playbackCtrl->initialize()) {
    snprintf(lastError, sizeof(lastError), "PlaybackController init failed: %s", playbackCtrl->getLastError());
    return false;
  }

  uint8_t ports[NUM_PCF8574_CHIPS];
  buttonMgr->readPorts(ports);
  coordinator->begin(typeCount, ports);

  return true;
}

void SystemManagerImpl::update() {
  if (webServerMgr) {
    webServerMgr->update();
  }
  serveVisitors();
  saveSettingsWhenQuiet();
  if (splashesUnread && !audioPlayer->isPlaying()) loadSplashes();
  keepSplashPosition();
  checkCardWhenQuiet();
  restartForChangedFiles();
  if (webServerMgr && webServerMgr->files().pauseRequested()) pauseForFlash();
}

void SystemManagerImpl::showMaintenance() {
  if (!webServerMgr) return;
  FileRoutes& files = webServerMgr->files();
  if (maintenance.update(files.copiedWithin(Maintenance::COPIED_MS), millis())) {
    displayMgr->setMaintenance(maintenance);
  }
}

// Buttons and sound. Also runs while a dashboard file is being sent.
void SystemManagerImpl::serveVisitors() {
  showMaintenance();
  // PCF8574 INT only sets a flag (no I2C in an ISR), the read happens here. A
  // debounced change raises no second interrupt, so it is re-read too.
  if (buttonMgr && coordinator && (buttonMgr->interruptPending || coordinator->hasPendingButtonChange())) {
    buttonMgr->interruptPending = false;
    lastUseMs = millis();
    uint8_t ports[NUM_PCF8574_CHIPS];
    if (buttonMgr->readPorts(ports)) {
      coordinator->onPorts(ports);
    }
  }

  if (coordinator) {
    coordinator->tick();
  }
  if (audioPlayer->isPlaying()) lastUseMs = millis();
  else audioPlayer->process();  // Switches the amplifier off
}

// Read once into memory, while nothing plays: the screen never waits for the card, nor the sound for the screen
void SystemManagerImpl::loadSplashes() {
  splashesUnread = false;
  std::string text;
  File file = SD.open(CardPath::SPLASHES_FILE);
  size_t size = file && !file.isDirectory() ? min(file.size(), SplashList::MAX_FILE_BYTES) : 0;
  if (size && ESP.getMaxAllocHeap() < size * 3) return;  // The list from before stays
  if (size) {
    text.resize(size);
    text.resize(file.read((uint8_t*)&text[0], size));
  }
  SplashList waiting(text), atWork(text, SplashList::Part::MAINTENANCE);
  Serial.printf("[SCREEN] %u texts and %u for maintenance%s\n", (unsigned)waiting.count(), (unsigned)atWork.count(), size ? "" : ", built in");
  // Go on where the box was. A list of another length starts anew
  unsigned seed = 0, count = 0, position = 0;
  int read = sscanf(positionStore.load("splashes").c_str(), "%u %u %u", &seed, &count, &position);
  splashCount = waiting.count();
  bool known = read == 3 && count == splashCount;
  splashSeed = known ? seed : esp_random();
  splashPositionKept = known ? position : 0;
  waiting.resume(splashSeed, splashPositionKept);
  atWork.resume(esp_random(), 0);
  displayMgr->setSplashes(std::move(waiting), std::move(atWork));
}

// Kept a few texts ahead, so the flash is not written for every one: after a restart these are skipped
void SystemManagerImpl::keepSplashPosition() {
  constexpr uint32_t AHEAD = 8;
  uint32_t position = displayMgr->splashPosition();
  if (!splashCount || position < splashPositionKept || audioPlayer->isPlaying()) return;
  splashPositionKept = position + AHEAD;
  char text[40];
  snprintf(text, sizeof(text), "%u %u %u", (unsigned)splashSeed, (unsigned)splashCount, (unsigned)splashPositionKept);
  positionStore.save("splashes", text);
}

void SystemManagerImpl::settingsChanged() {
  applySettings();
  settingsUnsaved = true;
  settingsChangedMs = millis();
}

void SystemManagerImpl::applySettings() {
  knownSettings.volumePercent = g_tuning.volumePercent;
  knownSettings.speedPercent = g_tuning.speedPercent;
  if (logger) logger->setClipSpeed(g_tuning.speedPercent);
  if (!audioPlayer) return;
  audioPlayer->setVolume(g_tuning.volumePercent / 100.0f);
  audioPlayer->setSpeed(g_tuning.speedPercent / 100.0f);
}

// Writing to the card interrupts a playing clip. On a busy box it is written after a minute anyway.
void SystemManagerImpl::saveSettingsWhenQuiet() {
  uint32_t waited = millis() - settingsChangedMs;
  if (!settingsUnsaved || waited < 2000 || (audioPlayer->isPlaying() && waited < 60000)) return;
  settingsUnsaved = false;
  Serial.println(g_tuning.saveDashboardSettings() ? "[CONF] Settings saved" : "[CONF] Settings not saved, they last until the next restart");
}

// The box starts from the clip list it saved last time. This compares it with the card, a little
// per loop and only while nobody uses the box. Other clips on the card: restart once to read them.
void SystemManagerImpl::checkCardWhenQuiet() {
  if (systemState != SystemState::READY || !contentMgr->needsCardCheck() || millis() - lastUseMs < 3000) return;
  if (webServerMgr->files().usedWithin(60000)) return;
  if (!contentMgr->cardChanged()) return;
  Serial.println("[CARD] The clips changed. Restarting to read them");
  restart();
}

// Clips and time windows are read at the start only. Somebody asks for it on the files page, or
// forgot to and nobody used the page or the box for a while.
void SystemManagerImpl::restartForChangedFiles() {
  constexpr uint32_t FORGOTTEN_AFTER_MS = 5 * 60 * 1000;
  FileRoutes& files = webServerMgr->files();
  bool forgotten = files.hasUnusedChanges() && !files.usedWithin(FORGOTTEN_AFTER_MS) && !audioPlayer->isPlaying() &&
                   millis() - lastUseMs > FORGOTTEN_AFTER_MS;
  if (!files.restartRequested() && !forgotten) return;
  Serial.println("[CARD] Files changed on the files page. Restarting to use them");
  audioPlayer->stop();
  if (settingsUnsaved) g_tuning.saveDashboardSettings();
  restart();
}

// Everything is saved and the card is let go, so the flash cannot cut anything off
void SystemManagerImpl::pauseForFlash() {
  constexpr uint32_t GIVE_UP_MS = 5 * 60 * 1000;
  audioPlayer->stop();
  if (settingsUnsaved) g_tuning.saveDashboardSettings();
  logger->flushQueue();
  time_t now = time(nullptr);
  char clock[8];
  strftime(clock, sizeof(clock), "%H:%M", localtime(&now));
  displayMgr->showFlash(clock);
  SD.end();
  Serial.println("[SYSTEM] Paused for a flash");
  for (uint32_t startMs = millis(); millis() - startMs < GIVE_UP_MS;) {
    feedLoopWDT();
    delay(100);
  }
  ESP.restart();
}

void SystemManagerImpl::restart() {
  logger->flushQueue();
  displayMgr->showDebug("New clips", "found");
  delay(1500);
  ESP.restart();
}

bool SystemManagerImpl::isReady() const {
  return systemState == SystemState::READY;
}

SystemState SystemManagerImpl::getSystemState() const {
  return systemState;
}

ContentManager* SystemManagerImpl::getContentManager() {
  return contentMgr.get();
}

ConfigLoader* SystemManagerImpl::getConfigLoader() {
  return configLoader.get();
}

PlaybackController* SystemManagerImpl::getPlaybackController() {
  return playbackCtrl.get();
}

IAudioPlayer* SystemManagerImpl::getAudioPlayer() {
  return audioPlayer.get();
}

ButtonManager* SystemManagerImpl::getButtonManager() {
  return buttonMgr.get();
}

PlaybackLogger* SystemManagerImpl::getPlaybackLogger() {
  return logger.get();
}

const char* SystemManagerImpl::getLastError() const {
  return lastError;
}
