#ifndef DISPLAYMANAGERIMPL_H
#define DISPLAYMANAGERIMPL_H

#include <U8g2lib.h>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>
#include <freertos/task.h>
#include "../include/DisplayManager.h"
#include "../include/Config.h"
#include <atomic>
#include "MaintenanceShow.h"
#include "StandbyShow.h"

// OLED: 128x64 SH1106 on two pins of its own, GPIO 5 (SDA) and GPIO 22 (SCL). Both I2C units of
// the chip are taken, so the bits are sent by software. A task on the core that does not play sound
// does that. The show functions only leave a note for it and return at once.
class DisplayManagerImpl : public DisplayManager {
private:
  struct Line {
    char text[100] = {0};  // UTF-8. The longest clip name has 90 bytes
    uint8_t y = 0;         // Of the baseline
    bool centered = false;
  };
  // Every screen is up to two lines. Whatever does not fit scrolls, no screen has code for it.
  struct Screen {
    Line lines[2];
    char smallLine[20] = "";      // At the bottom, stands still
    int8_t startPercent = -1;     // Below the lines a progress bar, 0 to 100
    bool playing = false;         // PlayDoodle instead of the first line
    bool standby = false;         // No lines, StandbyShow draws
    uint32_t doodleMs = 0;        // ShrugDoodle first, then the lines
    uint32_t standbyAfterMs = 0;  // Then the standby screen takes over
  };

  U8G2_SH1106_128X64_NONAME_F_SW_I2C* display = nullptr;
  bool available = false;

  Screen wanted;                                      // Shared with the task, behind noteLock
  struct Splashes {
    SplashList waiting, maintenance;
  };
  Splashes* arrivedSplashes = nullptr;                // The same, until the task takes it
  Maintenance wantedMaintenance;                      // The same
  uint32_t wantedNumber = 0;                          // Counts the notes, so the task sees a new one
  portMUX_TYPE noteLock = portMUX_INITIALIZER_UNLOCKED;
  SemaphoreHandle_t pins = nullptr;                   // Held while something is sent to the display
  TaskHandle_t drawingTask = nullptr;

  void show(const Screen& screen);
  static Screen standbyScreen();
  static Screen settingsScreen(uint8_t speedPercent, uint8_t volumePercent);
  static Screen playingScreen(const char* title, const char* filename);
  static void setLine(Screen& screen, uint8_t index, const char* text, uint8_t y, bool centered);

  // Only the task uses these
  StandbyShow standbyShow{esp_random};
  bool doodleShows = false;
  Maintenance maintenance;
  MaintenanceShow maintenanceShow;
  std::atomic<uint32_t> shownSplashes{0};
  uint32_t frameUs = 0;        // The slowest since the start
  void drawForever();
  // Draws the screen as it is after shownMs. Returns how long it stays like that, 0 for good.
  uint32_t draw(const Screen& screen, uint32_t shownMs, bool isNew, bool sendAll = false);

public:
  DisplayManagerImpl() = default;
  ~DisplayManagerImpl() override = default;  // Lives as long as the box runs

  bool initialize(TwoWire* bus) override;
  bool isAvailable() const override { return available; }
  void showNowPlaying(const char* filename) override;
  void showEasterEgg(const char* eggTitle, const char* filename, bool shrug) override;
  void showStandby() override;
  void showDebug(const char* line1, const char* line2 = nullptr) override;
  void clear() override;

  // The start screen with a progress bar, 0 to 100
  void showStarting(uint8_t percent);
  // Started: the settings for a few seconds, then standby
  void showReady(uint8_t speedPercent, uint8_t volumePercent);
  void showSettings(uint8_t speedPercent, uint8_t volumePercent) override;
  // The lines of the standby screen
  void setSplashes(SplashList&& waiting, SplashList&& maintenance);
  uint32_t splashPosition() const { return shownSplashes; }  // SplashList::position() of the waiting texts
  // In place of the standby screen while it lasts. Everything else is shown as always.
  void setMaintenance(const Maintenance& now);
  // The box is about to be flashed. Nothing on it runs then, so this picture stands still.
  void showFlash(const char* time);
  uint32_t slowestFrameUs() const { return frameUs; }
  uint32_t missedAnswerCount() const;
  // The audio driver takes over the pins of the display while it starts. Call these around it.
  void releasePins();
  void restorePins();
  const char* getLastError() const override { return ""; }
};

#endif // DISPLAYMANAGERIMPL_H
