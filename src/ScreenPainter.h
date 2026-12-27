#ifndef SCREEN_PAINTER_H
#define SCREEN_PAINTER_H

#include <cstdint>
#include <clib/u8g2.h>
#include "Maintenance.h"
#include "MaintenanceShow.h"
#include "SplashList.h"
#include "StandbyShow.h"

// What the screen shows: up to two lines. Whatever does not fit scrolls, no screen has code for it.
struct Screen {
  struct Line {
    char text[100] = {0};  // UTF-8. The longest clip name has 90 bytes
    uint8_t y = 0;         // Of the baseline
    bool centered = false;
  };
  Line lines[2];
  char smallLine[20] = "";      // At the bottom, stands still
  int8_t startPercent = -1;     // Below the lines a progress bar, 0 to 100
  bool playing = false;         // PlayDoodle instead of the first line
  bool standby = false;         // No lines, StandbyShow draws
  uint32_t doodleMs = 0;        // ShrugDoodle first, then the lines
  uint32_t standbyAfterMs = 0;  // Then the standby screen takes over

  static Screen starting(uint8_t percent);
  static Screen settings(uint8_t speedPercent, uint8_t volumePercent);
  static Screen nowPlaying(const char* filename);
  static Screen easterEgg(const char* eggTitle, const char* filename, bool shrug);
  static Screen waiting();
  static Screen message(const char* line1, const char* line2);
  static Screen updating(const char* time);

private:
  void setLine(uint8_t index, const char* text, uint8_t y, bool centeredLine);
  void setClip(const char* filename);
};

// Draws a Screen as it is at a moment. Knows no hardware: the box sends the picture to its display,
// the web version paints it on the page.
class ScreenPainter {
public:
  struct Frame {
    bool all = false;  // Everything changed, otherwise only the lines that move
    bool topMoves = false, bottomMoves = false;
    uint32_t waitMs = 0;  // It stays like that for so long, 0 for good
  };

  explicit ScreenPainter(uint32_t (*random)()) : standbyShow(random) {}

  Frame draw(u8g2_t* picture, const Screen& screen, uint32_t shownMs, uint32_t nowMs, bool isNew);
  void setSplashes(SplashList&& waiting, SplashList&& maintenanceTexts);
  uint32_t splashPosition() const { return standbyShow.splashPosition(); }
  // True when another show has to start on the standby screen
  bool setMaintenance(const Maintenance& now);

private:
  StandbyShow standbyShow;
  MaintenanceShow maintenanceShow;
  Maintenance maintenance;
  bool doodleShows = false;
};

#endif  // SCREEN_PAINTER_H
