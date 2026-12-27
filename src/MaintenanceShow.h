#ifndef MAINTENANCE_SHOW_H
#define MAINTENANCE_SHOW_H

#include <string>
#include <clib/u8g2.h>
#include "Maintenance.h"
#include "SplashList.h"
#include "StandbyShow.h"

// The screen while somebody works on the box: one slogan after the other, below it what goes on and
// for how long. Draws into the picture only and knows no hardware.
class MaintenanceShow {
public:
  explicit MaintenanceShow(uint32_t (*random)()) : random(random), splashes("", SplashList::Part::MAINTENANCE) {}

  void setSplashes(SplashList&& list) { splashes = std::move(list); }
  void start(uint32_t nowMs);
  StandbyShow::Frame draw(u8g2_t* screen, const Maintenance& maintenance, uint32_t nowMs);
  static void drawSmall(u8g2_t* screen, const char* text);  // Centered at the bottom

private:
  uint32_t (*random)();
  SplashList splashes;
  std::string slogan;
  uint32_t sloganStartMs = 0;
  char shownLine[20] = "";
};

#endif  // MAINTENANCE_SHOW_H
