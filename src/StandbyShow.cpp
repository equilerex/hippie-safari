#include "StandbyShow.h"

#include <cmath>
#include "Marquee.h"
#include "Splashes.h"

constexpr const char* TITLE = "Hippy Safari";
constexpr int TITLE_Y = 28;
constexpr int BOTTOM_Y = 56;
constexpr uint32_t QUIET_MS = 9000;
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

void StandbyShow::begin(Act next, uint32_t nowMs) {
  act = next;
  actStartMs = nowMs;
  // Never the same twice in a row
  auto another = [this](uint32_t last, uint32_t count) { return (last + 1 + random() % (count - 1)) % count; };
  if (act == Act::SPLASH) splash = another(splash, SPLASH_COUNT);
  if (act == Act::PARADE) parade = another(parade, PARADE_COUNT);
  if (act == Act::VISITOR) visitor = another(visitor, VISITOR_COUNT);
}

StandbyShow::Act StandbyShow::pickAct() {
  uint32_t dice = random() % 10;
  if (dice < 6) return Act::SPLASH;
  if (dice < 8) return Act::PARADE;
  return dice < 9 ? Act::VISITOR : Act::WAVE;
}

StandbyShow::Frame StandbyShow::draw(u8g2_t* screen, uint32_t nowMs) {
  if (act == Act::QUIET && nowMs - actStartMs >= QUIET_MS) begin(pickAct(), nowMs);
  Act drawn = act;
  if (act != Act::QUIET && !drawAct(screen, nowMs - actStartMs)) begin(Act::QUIET, nowMs);
  if (act != Act::PARADE && act != Act::WAVE) {
    int x = titleX(screen);
    u8g2_DrawStr(screen, x, TITLE_Y, TITLE);
  }
  Frame frame;
  // The last picture of an act is the quiet screen, and it has to be sent as well
  frame.topMoves = drawn == Act::PARADE || drawn == Act::WAVE;
  frame.bottomMoves = drawn == Act::SPLASH || drawn == Act::VISITOR;
  if (act == Act::QUIET) frame.waitMs = QUIET_MS - (nowMs - actStartMs);
  return frame;
}

bool StandbyShow::drawAct(u8g2_t* screen, uint32_t ms) {
  int moved = Marquee::movedBy(ms);
  switch (act) {
    case Act::SPLASH:
      useTitleFont(screen);
      if (Marquee::hasPassed(u8g2_GetStrWidth(screen, SPLASHES[splash]), ms)) return false;
      u8g2_DrawStr(screen, Marquee::passX(ms), BOTTOM_Y, SPLASHES[splash]);
      return true;

    // The title leaves, the animals follow, the title comes back to where it was
    case Act::PARADE: {
      constexpr int LENGTH = Marquee::SCREEN_WIDTH + ANIMALS_IN_PARADE * ANIMAL_STEP;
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
