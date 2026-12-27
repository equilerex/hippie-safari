#include "MaintenanceShow.h"

#include <cstring>
#include "Marquee.h"

void MaintenanceShow::start(uint32_t nowMs) {
  slogan = splashes.next(random);
  sloganStartMs = nowMs;
}

void MaintenanceShow::drawSmall(u8g2_t* screen, const char* text) {
  u8g2_SetFont(screen, u8g2_font_7x13_tf);
  u8g2_DrawStr(screen, (Marquee::SCREEN_WIDTH - (int)u8g2_GetStrWidth(screen, text)) / 2, 60, text);
}

StandbyShow::Frame MaintenanceShow::draw(u8g2_t* screen, const Maintenance& maintenance, uint32_t nowMs) {
  u8g2_SetFont(screen, u8g2_font_mystery_quest_24_tf);
  if (Marquee::hasPassed(u8g2_GetStrWidth(screen, slogan.c_str()), nowMs - sloganStartMs)) start(nowMs);
  u8g2_DrawStr(screen, Marquee::passX(nowMs - sloganStartMs), 28, slogan.c_str());

  char line[sizeof(shownLine)];
  maintenance.describe(line, sizeof(line), nowMs);
  drawSmall(screen, line);

  StandbyShow::Frame frame;
  frame.topMoves = true;
  frame.bottomMoves = strcmp(line, shownLine) != 0;  // Once a second
  strcpy(shownLine, line);
  return frame;
}
