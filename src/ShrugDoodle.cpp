#include "ShrugDoodle.h"

#include <cmath>
#include <initializer_list>

namespace {

struct Point {
  float x, y;
};

Point between(Point from, Point to, float part) { return {from.x + (to.x - from.x) * part, from.y + (to.y - from.y) * part}; }

void line(u8g2_t* screen, Point a, Point b) {
  u8g2_DrawLine(screen, lroundf(a.x), lroundf(a.y), lroundf(b.x), lroundf(b.y));
}

// 0 arms down, 1 shrugging
float raisedAt(uint32_t ms) {
  ms %= ShrugDoodle::ROUND_MS;
  float part = ms < 400 ? 0 : ms < 700 ? (ms - 400) / 300.0f : ms < 1600 ? 1 : ms < 1900 ? (1900 - ms) / 300.0f : 0;
  return part * part * (3 - 2 * part);
}

}  // namespace

void ShrugDoodle::draw(u8g2_t* screen, uint32_t ms) {
  constexpr int MIDDLE = 64;
  float raised = raisedAt(ms);
  int tilt = (int)lroundf(3 * raised);  // The head leans to one side
  int headX = MIDDLE + tilt, headY = 20;

  // Halo, floats a little
  int haloY = 4 + (int)lroundf(sinf(ms * 0.005f));
  u8g2_DrawEllipse(screen, headX, haloY, 11, 3, U8G2_DRAW_ALL);

  // Hair down to the shoulders, then the face over it
  u8g2_DrawDisc(screen, headX, headY - 1, 11, U8G2_DRAW_ALL);
  u8g2_DrawBox(screen, headX - 11, headY, 23, 15);
  u8g2_SetDrawColor(screen, 0);
  u8g2_DrawFilledEllipse(screen, headX, headY + 1, 7, 9, U8G2_DRAW_ALL);
  u8g2_DrawBox(screen, headX - 5, headY + 9, 11, 7);
  u8g2_SetDrawColor(screen, 1);
  // Beard with a mouth in it
  u8g2_DrawFilledEllipse(screen, headX, headY + 8, 6, 5, U8G2_DRAW_LOWER_LEFT | U8G2_DRAW_LOWER_RIGHT);
  u8g2_DrawBox(screen, headX - 6, headY + 5, 13, 4);
  u8g2_SetDrawColor(screen, 0);
  if (raised > 0.5f) u8g2_DrawBox(screen, headX - 1, headY + 7, 3, 2);  // "Eh"
  else u8g2_DrawHLine(screen, headX - 2, headY + 7, 5);
  u8g2_SetDrawColor(screen, 1);
  // Eyes, closed for a moment. The brows go up with the shoulders
  bool blink = ms % 1700 < 120;
  int browY = headY - 4 - (int)lroundf(2 * raised);
  for (int side : {-1, 1}) {
    if (blink) u8g2_DrawHLine(screen, headX + side * 3 - 1, headY, 3);
    else u8g2_DrawBox(screen, headX + side * 3 - (side < 0 ? 1 : 0), headY - 1, 2, 2);
    u8g2_DrawHLine(screen, headX + side * 3 - 1, browY, 3);
  }

  // Robe, and on both sides an arm in a wide sleeve with an open hand
  float shoulderY = 38 - 4 * raised;
  for (int side : {-1, 1}) {
    auto at = [side](float x, float y) { return Point{MIDDLE + side * x, y}; };
    Point shoulder = at(14, shoulderY);
    line(screen, at(6, 36), shoulder);
    line(screen, at(11, 48), at(17, 63));

    Point elbow = between(at(20, 52), at(28, 52), raised);
    Point cuffTop = between(at(20, 60), at(36, 38), raised);
    Point cuffBottom = between(at(13, 60), at(39, 47), raised);
    line(screen, shoulder, between(at(21, 50), at(24, 44), raised));
    line(screen, between(at(21, 50), at(24, 44), raised), cuffTop);
    line(screen, at(11, 48), elbow);
    line(screen, elbow, cuffBottom);
    line(screen, cuffTop, cuffBottom);
    // Palm up, fingers and thumb. They hang on the cuff, so they come up with the arm
    auto finger = [&](float x, float y) { return Point{cuffTop.x + side * x * raised, cuffTop.y + y * raised}; };
    if (raised > 0.3f) {
      line(screen, between(cuffTop, cuffBottom, 0.3f), finger(6, 0));
      line(screen, between(cuffTop, cuffBottom, 0.7f), finger(11, 2));
      line(screen, finger(6, 0), finger(14, -2));
      line(screen, finger(11, 2), finger(15, 0));
      line(screen, finger(6, 0), finger(6, -5));
    }
  }
  line(screen, {MIDDLE - 8, 40}, {MIDDLE + 13, 60});  // Sash
  line(screen, {MIDDLE - 5, 38}, {MIDDLE + 15, 57});

  if (raised > 0.9f) {
    u8g2_SetFont(screen, u8g2_font_mystery_quest_24_tf);
    int lift = ms / 150 % 2;
    u8g2_DrawStr(screen, 14, 26 - lift, "?");
    u8g2_DrawStr(screen, 104, 25 + lift, "?");
  }
}
