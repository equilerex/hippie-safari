#include <Arduino.h>
#include <esp_task_wdt.h>
#include "SystemManagerImpl.h"

// Unattended: a frozen loop restarts the box. Longer than a slow phone or a card retry can take.
constexpr uint32_t FROZEN_AFTER_S = 60;

// Global system instance
std::unique_ptr<SystemManager> audioSystem;

void setup() {
  Serial.begin(115200);
  Serial.println("=== Hippy Safari Audio Installation ===");
  Serial.print("Build: ");
  Serial.print(__DATE__);
  Serial.print(" ");
  Serial.println(__TIME__);
  Serial.println("Initializing subsystems...");

  // Create and initialize system
  audioSystem.reset(new SystemManagerImpl());
  bool started = audioSystem->initialize();
  esp_task_wdt_init(FROZEN_AFTER_S, true);
  enableLoopWDT();
  if (!started) {
    Serial.print("ERROR: System initialization failed: ");
    Serial.println(audioSystem->getLastError());
    audioSystem->getPlaybackLogger()->logSDError(audioSystem->getLastError());
    return;
  }

  Serial.println("System initialized successfully");
  Serial.print("Types discovered: ");
  Serial.println(audioSystem->getContentManager()->getTypeCount());
  Serial.println("Ready for button input");
}

void loop() {
  // Main system update
  audioSystem->update();

  // Fast clips need nearly all of the time to read the card
  IAudioPlayer* audio = audioSystem->getAudioPlayer();
  delay(audio && audio->isPlayingFast() ? 1 : 10);
}
