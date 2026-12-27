#include "ScreenPainter.h"

#include <cstdio>
#include <cstring>
#include <utility>
#include "Marquee.h"
#include "PlayDoodle.h"
#include "ShrugDoodle.h"

constexpr uint32_t FRAME_MS = 30;  // Rest between two frames
constexpr uint32_t SETTINGS_SHOWN_MS = 4000;

void Screen::setLine(uint8_t index, const char* text, uint8_t y, bool centeredLine) {
  Line& line = lines[index];
  snprintf(line.text, sizeof(line.text), "%s", text ? text : "");
  line.y = y;
  line.centered = centeredLine;
}

// The name without folder and ending
void Screen::setClip(const char* filename) {
  if (!filename) filename = "";
  const char* slash = strrchr(filename, '/');
  setLine(1, slash ? slash + 1 : filename, 52, false);
  if (char* ending = strrchr(lines[1].text, '.')) *ending = '\0';
}

Screen Screen::starting(uint8_t percent) {
  Screen screen;
  screen.setLine(0, "Hippy Safari", 32, true);
  screen.startPercent = percent < 100 ? percent : 100;
  return screen;
}

Screen Screen::settings(uint8_t speedPercent, uint8_t volumePercent) {
  char speed[20], volume[20];
  if (speedPercent % 10) snprintf(speed, sizeof(speed), "Speed %u.%02ux", speedPercent / 100, speedPercent % 100);
  else if (speedPercent % 100) snprintf(speed, sizeof(speed), "Speed %u.%ux", speedPercent / 100, speedPercent % 100 / 10);
  else snprintf(speed, sizeof(speed), "Speed %ux", speedPercent / 100);
  snprintf(volume, sizeof(volume), "Volume %u%%", volumePercent);
  Screen screen;
  screen.setLine(0, speed, 24, true);
  screen.setLine(1, volume, 52, true);
  screen.standbyAfterMs = SETTINGS_SHOWN_MS;
  return screen;
}

Screen Screen::nowPlaying(const char* filename) {
  Screen screen;
  screen.setClip(filename);
  screen.playing = true;
  return screen;
}

Screen Screen::easterEgg(const char* eggTitle, const char* filename, bool shrug) {
  char title[sizeof(Line::text)];
  snprintf(title, sizeof(title), "Naughty <3: Easter egg: %s", eggTitle);
  Screen screen;
  screen.setLine(0, title, 24, false);
  screen.setClip(filename);
  if (shrug) screen.doodleMs = ShrugDoodle::SHOWN_MS;
  return screen;
}

Screen Screen::waiting() {
  Screen screen;
  screen.standby = true;
  return screen;
}

Screen Screen::message(const char* line1, const char* line2) {
  Screen screen;
  screen.setLine(0, line1, 28, true);
  screen.setLine(1, line2, 56, true);
  return screen;
}

Screen Screen::updating(const char* time) {
  Screen screen;
  snprintf(screen.smallLine, sizeof(screen.smallLine), "since %s, 2 min", time);
  screen.setLine(0, "Updating", 32, true);
  return screen;
}

void ScreenPainter::setSplashes(SplashList&& waiting, SplashList&& maintenanceTexts) {
  standbyShow.setSplashes(std::move(waiting));
  maintenanceShow.setSplashes(std::move(maintenanceTexts));
}

bool ScreenPainter::setMaintenance(const Maintenance& now) {
  bool changed = now.copying != maintenance.copying;
  maintenance = now;
  return changed;
}

ScreenPainter::Frame ScreenPainter::draw(u8g2_t* picture, const Screen& screen, uint32_t shownMs, uint32_t nowMs, bool isNew) {
  Frame frame;
  u8g2_ClearBuffer(picture);
  if (shownMs < screen.doodleMs) {
    ShrugDoodle::draw(picture, shownMs);
    doodleShows = true;
    frame.all = true;
    frame.waitMs = FRAME_MS;
    return frame;
  }
  frame.all = isNew || doodleShows;  // All of the doodle has to go
  doodleShows = false;
  shownMs -= screen.doodleMs;

  u8g2_SetFont(picture, u8g2_font_mystery_quest_24_tf);
  bool moves[2] = {screen.playing, false};
  for (uint8_t i = 0; i < 2; i++) {
    const Screen::Line& line = screen.lines[i];
    if (!line.text[0]) continue;
    int width = u8g2_GetUTF8Width(picture, line.text);
    moves[i] = Marquee::scrolls(width);
    int x = line.centered && !moves[i] ? (Marquee::SCREEN_WIDTH - width) / 2 : Marquee::loopX(width, shownMs);
    u8g2_DrawUTF8(picture, x, line.y, line.text);
    int nextX = x + width + Marquee::GAP;
    if (moves[i] && nextX < Marquee::SCREEN_WIDTH) u8g2_DrawUTF8(picture, nextX, line.y, line.text);
  }
  if (screen.playing) PlayDoodle::draw(picture, shownMs);
  if (screen.startPercent >= 0) {
    u8g2_DrawFrame(picture, 14, 50, 100, 10);
    u8g2_DrawBox(picture, 14, 50, screen.startPercent, 10);
  }
  if (screen.smallLine[0]) MaintenanceShow::drawSmall(picture, screen.smallLine);

  if (screen.standby) {
    bool atWork = maintenance.copying;
    if (isNew && atWork) maintenanceShow.start(nowMs);
    if (isNew && !atWork) standbyShow.start(nowMs);
    StandbyShow::Frame show = atWork ? maintenanceShow.draw(picture, maintenance, nowMs) : standbyShow.draw(picture, nowMs);
    moves[0] = show.topMoves;
    moves[1] = show.bottomMoves;
    frame.waitMs = show.waitMs ? show.waitMs : FRAME_MS;
  } else if (moves[0] || moves[1]) {
    frame.waitMs = FRAME_MS;
  } else if (screen.standbyAfterMs) {
    frame.waitMs = screen.standbyAfterMs > shownMs ? screen.standbyAfterMs - shownMs : 1;
  }
  frame.topMoves = moves[0];
  frame.bottomMoves = moves[1];
  return frame;
}
