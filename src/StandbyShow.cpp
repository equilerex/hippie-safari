#include "StandbyShow.h"

#include <cmath>
#include <utility>
#include "Marquee.h"

constexpr const char* TITLE = "Hippy Safari";
constexpr int TITLE_Y = 28;
constexpr int BOTTOM_Y = 56;
constexpr uint32_t WAVE_MS = 5000;

// Numbers of u8g2_font_unifont_t_animals. All look to the left, where they go (118 does not). Drawn at double size.
constexpr int ANIMAL_WIDTH = 32;
constexpr int ANIMAL_STEP = 40;
constexpr uint8_t ANIMALS_IN_PARADE = 4;
constexpr uint8_t PARADES[][ANIMALS_IN_PARADE] = {
    {56, 123, 74, 75},     // Elephant, hippo, camels
    {51, 52, 52, 52},      // A rooster and his admirers
    {117, 41, 100, 57},    // Dinosaur, dragon, unicorn, octopus: what people report at sunrise
    {137, 122, 130, 102},  // Flamingo, peacock, swan, duck
    {40, 53, 54, 49},      // Cat, dog, pig, sheep
    {39, 66, 44, 44},      // The rabbit, the turtle and two late snails
};
constexpr uint8_t VISITORS[] = {32, 39, 40, 42, 44, 50, 53, 55, 66, 100, 116, 117, 123, 134, 136, 137};
constexpr uint32_t PARADE_COUNT = sizeof(PARADES) / sizeof(PARADES[0]);
constexpr uint32_t VISITOR_COUNT = sizeof(VISITORS);

static void useTitleFont(u8g2_t* screen) { u8g2_SetFont(screen, u8g2_font_mystery_quest_24_tf); }

static void drawAnimal(u8g2_t* screen, int x, int y, uint8_t animal) {
  if (x <= -ANIMAL_WIDTH || x >= Marquee::SCREEN_WIDTH) return;
  u8g2_SetFont(screen, u8g2_font_unifont_t_animals);
  u8g2_DrawGlyphX2(screen, x, y, animal);
}

static int titleX(u8g2_t* screen) {
  useTitleFont(screen);
  return (Marquee::SCREEN_WIDTH - u8g2_GetStrWidth(screen, TITLE)) / 2;
}

void StandbyShow::start(uint32_t nowMs) {
  begin(top, Act::QUIET, nowMs);
  begin(bottom, Act::QUIET, nowMs);
}

StandbyShow::Act StandbyShow::pickAct(Line& line) {
  if (!line.left) line.left = ACTS;
  uint8_t picked = random() % line.left;
  std::swap(line.acts[picked], line.acts[--line.left]);
  return line.acts[line.left];
}

void StandbyShow::begin(Line& line, Act act, uint32_t nowMs) {
  line.act = act;
  line.startMs = nowMs;
  // Never the same twice in a row
  auto another = [this](uint32_t last, uint32_t count) { return (last + 1 + random() % (count - 1)) % count; };
  if (act == Act::QUIET) line.restMs = line.minRestMs + random() % (line.maxRestMs - line.minRestMs);
  if (act == Act::SPLASH) splash = splashes.next(random);
  if (act == Act::PARADE) parade = another(parade, PARADE_COUNT);
  if (act == Act::VISITOR) visitor = another(visitor, VISITOR_COUNT);
}

StandbyShow::Frame StandbyShow::draw(u8g2_t* screen, uint32_t nowMs) {
  Frame frame;
  uint32_t topWaitMs = 0, bottomWaitMs = 0;
  frame.topMoves = drawLine(screen, top, nowMs, topWaitMs);
  frame.bottomMoves = drawLine(screen, bottom, nowMs, bottomWaitMs);
  if (top.act == Act::QUIET) u8g2_DrawStr(screen, titleX(screen), TITLE_Y, TITLE);
  frame.waitMs = topWaitMs < bottomWaitMs ? topWaitMs : bottomWaitMs;
  return frame;
}

bool StandbyShow::drawLine(u8g2_t* screen, Line& line, uint32_t nowMs, uint32_t& waitMs) {
  if (line.act == Act::QUIET && nowMs - line.startMs >= line.restMs) {
    begin(line, pickAct(line), nowMs);
  }
  // The last picture of an act is the quiet line, and it has to be sent as well
  bool moves = line.act != Act::QUIET;
  if (moves && !drawAct(screen, line.act, nowMs - line.startMs)) begin(line, Act::QUIET, nowMs);
  if (line.act == Act::QUIET) waitMs = line.restMs - (nowMs - line.startMs);
  return moves;
}

bool StandbyShow::drawAct(u8g2_t* screen, Act act, uint32_t ms) {
  switch (act) {
    case Act::SPLASH:
      useTitleFont(screen);
      if (Marquee::hasPassed(u8g2_GetStrWidth(screen, splash.c_str()), ms)) return false;
      u8g2_DrawStr(screen, Marquee::passX(ms), BOTTOM_Y, splash.c_str());
      return true;

    // The title leaves, the animals follow, the title comes back to where it was
    case Act::PARADE: {
      constexpr int LENGTH = Marquee::SCREEN_WIDTH + ANIMALS_IN_PARADE * ANIMAL_STEP;
      int moved = Marquee::movedFromRestToRest(LENGTH, ms);
      if (moved >= LENGTH) return false;
      int x = titleX(screen);
      u8g2_DrawStr(screen, x - moved, TITLE_Y, TITLE);
      if (x + LENGTH - moved < Marquee::SCREEN_WIDTH) u8g2_DrawStr(screen, x + LENGTH - moved, TITLE_Y, TITLE);
      for (int i = 0; i < ANIMALS_IN_PARADE; i++) {
        drawAnimal(screen, Marquee::SCREEN_WIDTH + 4 + i * ANIMAL_STEP - moved, TITLE_Y, PARADES[parade][i]);
      }
      return true;
    }

    case Act::VISITOR: {
      if (Marquee::hasPassed(ANIMAL_WIDTH, ms)) return false;
      int hop = (int)(6 * fabsf(sinf(ms * 0.006f)));
      drawAnimal(screen, Marquee::passX(ms), 60 - hop, VISITORS[visitor]);
      return true;
    }

    case Act::WAVE: {
      if (ms >= WAVE_MS) return false;
      int x = titleX(screen);
      float height = 4 * sinf(ms * 3.14159f / WAVE_MS);  // Grows and calms down again
      for (int i = 0; TITLE[i]; i++) {
        x += u8g2_DrawGlyph(screen, x, TITLE_Y + (int)lroundf(height * sinf(ms * 0.008f - i * 0.7f)), TITLE[i]);
      }
      return true;
    }

    default:
      return false;
  }
}
