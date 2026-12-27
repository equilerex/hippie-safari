#include "StandbyShow.h"

#include <cmath>
#include <utility>
#include "EyesInTheDark.h"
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

// The eyes in the dark, in ms since the title began to fade
constexpr uint32_t FADE_MS = 900;
constexpr uint32_t EYES_OPEN_MS = 1700;
constexpr uint32_t EYES_AFTER_MS = 1500;  // Of rest on both lines
constexpr uint32_t EYES_MIN_REST_MS = 90000, EYES_MAX_REST_MS = 150000;
constexpr uint32_t EYES_GONE_MS = EYES_OPEN_MS + EyesInTheDark::SHOWN_MS;
constexpr uint32_t TITLE_BACK_MS = EYES_GONE_MS + 500;

// Leaves this share of the pixels drawn so far, in an even pattern: the screen has no grey
static void fade(u8g2_t* screen, float share) {
  static constexpr uint8_t ORDER[4][4] = {{0, 8, 2, 10}, {12, 4, 14, 6}, {3, 11, 1, 9}, {15, 7, 13, 5}};
  int kept = (int)lroundf(share * 16);
  uint8_t masks[4] = {};
  for (int x = 0; x < 4; x++) {
    for (int y = 0; y < 8; y++) masks[x] |= (ORDER[y % 4][x] < kept) << y;
  }
  uint8_t* buffer = u8g2_GetBufferPtr(screen);
  int size = 8 * u8g2_GetBufferTileWidth(screen) * u8g2_GetBufferTileHeight(screen);
  for (int i = 0; i < size; i++) buffer[i] &= masks[i % 4];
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
  if (act == Act::SPLASH) splash = splashes.next();
  if (act == Act::PARADE) parade = another(parade, PARADE_COUNT);
  if (act == Act::EYES) {
    // A wink first: whoever switches the box on sees that it is well
    eyes = winked ? another(eyes, EyesInTheDark::KIND_COUNT) : (uint32_t)EyesInTheDark::Kind::WINK;
    winked = true;
  }
  if (act == Act::VISITOR) visitor = another(visitor, VISITOR_COUNT);
}

StandbyShow::Frame StandbyShow::draw(u8g2_t* screen, uint32_t nowMs) {
  Frame frame;
  uint32_t topWaitMs = 0, bottomWaitMs = 0;
  Act topBefore = top.act;
  // Nothing new begins when the eyes are due, and they come once both lines are at rest
  if (eyesDue(nowMs) && top.act == Act::QUIET && bottom.act == Act::QUIET && nowMs - top.startMs >= EYES_AFTER_MS &&
      nowMs - bottom.startMs >= EYES_AFTER_MS) {
    begin(top, Act::EYES, nowMs);
    eyesSinceMs = nowMs;
    eyesRestMs = EYES_MIN_REST_MS + random() % (EYES_MAX_REST_MS - EYES_MIN_REST_MS);
  }
  frame.topMoves = drawLine(screen, top, nowMs, topWaitMs);
  if (top.act == Act::EYES) {
    begin(bottom, Act::QUIET, nowMs);  // They have the screen for themselves
    frame.bottomMoves = true;
  } else {
    frame.bottomMoves = drawLine(screen, bottom, nowMs, bottomWaitMs) || top.act != topBefore;
  }
  if (top.act == Act::QUIET) u8g2_DrawStr(screen, titleX(screen), TITLE_Y, TITLE);
  frame.waitMs = topWaitMs < bottomWaitMs ? topWaitMs : bottomWaitMs;
  return frame;
}

bool StandbyShow::drawLine(u8g2_t* screen, Line& line, uint32_t nowMs, uint32_t& waitMs) {
  if (line.act == Act::QUIET && nowMs - line.startMs >= line.restMs && !eyesDue(nowMs)) {
    begin(line, pickAct(line), nowMs);
  }
  // The last picture of an act is the quiet line, and it has to be sent as well
  bool moves = line.act != Act::QUIET;
  if (moves && !drawAct(screen, line.act, nowMs - line.startMs)) begin(line, Act::QUIET, nowMs);
  uint32_t restedMs = nowMs - line.startMs;
  if (line.act == Act::QUIET) waitMs = restedMs < line.restMs ? line.restMs - restedMs : 100;  // 100: the eyes are due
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

    case Act::EYES: {
      if (ms >= TITLE_BACK_MS + FADE_MS) return false;
      if (ms < FADE_MS || ms >= TITLE_BACK_MS) {
        int x = titleX(screen);
        u8g2_DrawStr(screen, x, TITLE_Y, TITLE);
        fade(screen, ms < FADE_MS ? 1 - ms / (float)FADE_MS : (ms - TITLE_BACK_MS) / (float)FADE_MS);
      } else if (ms >= EYES_OPEN_MS && ms < EYES_GONE_MS) {
        EyesInTheDark::draw(screen, (EyesInTheDark::Kind)eyes, ms - EYES_OPEN_MS);
        if (EYES_GONE_MS - ms < FADE_MS) fade(screen, (EYES_GONE_MS - ms) / (float)FADE_MS);
      }
      return true;
    }

    default:
      return false;
  }
}
