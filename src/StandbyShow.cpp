#include "StandbyShow.h"

#include <cmath>
#include <utility>
#include "EyesInTheDark.h"
#include "Marquee.h"
#include "Menagerie.h"
#include "TitleMelt.h"

constexpr const char* TITLE = "Hippy Safari";
constexpr int TITLE_Y = 28;
constexpr int BOTTOM_Y = 56;
constexpr uint32_t WAVE_MS = 5000;

// They walk past in groups, the first one is in front. A number below 32 is a drawing of Menagerie.h, the others are
// characters of u8g2_font_unifont_t_animals at double size. All look to the left, where they go (118 does not).
using namespace Menagerie;
constexpr uint8_t FIRST_CHARACTER = 32;
static_assert(sizeof(DRAWINGS) / sizeof(DRAWINGS[0]) <= FIRST_CHARACTER, "The numbers would mean two things");
constexpr int CHARACTER_WIDTH = 32, CHARACTER_BELOW_BASELINE = 4;
constexpr uint8_t ANIMALS_IN_PARADE = 4;
constexpr int PARADE_GAP = 8;
constexpr int PARADE_BOTTOM = 36;
constexpr int STEP_PIXELS = 7;
constexpr uint8_t PARADES[][ANIMALS_IN_PARADE] = {
    {EXPLORER, LION, TIGER, CROCODILE},                 // It is not clear who hunts whom
    {ELEPHANT, GIRAFFE, RHINO, PIG},                    // One of them is Danish
    {WOLPERTINGER, MERMAID, CROCOSTRICH, SNAILEPHANT},  // From the taxidermist
    {ROOMBA, CAT, CAT_ON_ROOMBA, COBRA},
    {THE_MAN, TORTOIRAFFE, SNAILEPHANT, EXPLORER},      // The long way to the burn
    {DINOSAUR, DRAGON, UNICORN, OCTOPUS},               // What people report at sunrise
    {STAG_HEAD, WALRUS_HEAD, APE_HEAD, EXPLORER},       // Straight off the wall, and he wants them back
    {PEACOCK, COBRA, PIG, MERMAID},
    {56, 123, 74, 75},                                  // Elephant, hippo, camels
    {51, 52, 52, 52},                                   // A rooster and his admirers
    {117, 41, 100, 57},                                 // Dinosaur, dragon, unicorn, octopus
    {137, 122, 130, 102},                               // Flamingo, peacock, swan, duck
    {53, CAT, 49, 49},                                  // The dog, the cat, two sheep that follow
    {39, 66, 44, 44},                                   // The rabbit, the turtle and two late snails
};
constexpr uint8_t VISITORS[] = {LION, TIGER, CROCODILE, COBRA, PIG, CAT, ROOMBA, CAT_ON_ROOMBA, WOLPERTINGER, MERMAID,
                                CROCOSTRICH, SNAILEPHANT, TORTOIRAFFE, EXPLORER, THE_MAN,
                                OCTOPUS, DRAGON, UNICORN, DINOSAUR, PEACOCK, STAG_HEAD, WALRUS_HEAD, APE_HEAD,
                                32, 39, 42, 44, 50, 53, 55, 66, 100, 116, 117, 123, 134, 136, 137};
constexpr uint32_t PARADE_COUNT = sizeof(PARADES) / sizeof(PARADES[0]);
constexpr uint32_t VISITOR_COUNT = sizeof(VISITORS);

static int widthOf(uint8_t animal) { return animal < FIRST_CHARACTER ? DRAWINGS[animal].width : CHARACTER_WIDTH; }
static bool onWheels(uint8_t animal) { return animal == ROOMBA || animal == CAT_ON_ROOMBA; }

static void useTitleFont(u8g2_t* screen) { u8g2_SetFont(screen, u8g2_font_mystery_quest_24_tf); }

static void drawAnimal(u8g2_t* screen, int x, int bottom, uint8_t animal) {
  if (x <= -widthOf(animal) || x >= Marquee::SCREEN_WIDTH) return;
  if (animal >= FIRST_CHARACTER) {
    u8g2_SetFont(screen, u8g2_font_unifont_t_animals);
    u8g2_DrawGlyphX2(screen, x, bottom - CHARACTER_BELOW_BASELINE, animal);
    return;
  }
  const Drawing& drawing = DRAWINGS[animal];
  u8g2_SetBitmapMode(screen, 1);  // Leaves what is behind it
  u8g2_DrawXBM(screen, x, bottom - HEIGHT, drawing.width, HEIGHT, drawing.bits);
}

// The eyes in the dark, in ms since the title began to fade
constexpr uint32_t FADE_MS = 900;
constexpr uint32_t EYES_OPEN_MS = 1700;
constexpr uint32_t EYES_AFTER_MS = 1500;  // Of rest on both lines
constexpr uint32_t WHOLE_MIN_REST_MS = 45000, WHOLE_MAX_REST_MS = 75000;  // The eyes come every second time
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
  auto another = [this](uint32_t last, uint32_t count) {
    return last == NONE_YET ? random() % count : (last + 1 + random() % (count - 1)) % count;
  };
  if (act == Act::QUIET) line.restMs = line.minRestMs + random() % (line.maxRestMs - line.minRestMs);
  if (act == Act::SPLASH) splash = splashes.next();
  if (act == Act::PARADE) parade = another(parade, PARADE_COUNT);
  if (act == Act::EYES) eyes = another(eyes, EyesInTheDark::KIND_COUNT);
  if (act == Act::VISITOR) visitor = another(visitor, VISITOR_COUNT);
}

StandbyShow::Frame StandbyShow::draw(u8g2_t* screen, uint32_t nowMs) {
  Frame frame;
  uint32_t topWaitMs = 0, bottomWaitMs = 0;
  Act topBefore = top.act;
  // Nothing new begins when one of these is due, and it comes once both lines are at rest
  if (wholeDue(nowMs) && top.act == Act::QUIET && bottom.act == Act::QUIET && nowMs - top.startMs >= EYES_AFTER_MS &&
      nowMs - bottom.startMs >= EYES_AFTER_MS) {
    begin(top, wholeScreen, nowMs);
    wholeScreen = wholeScreen == Act::EYES ? Act::MELT : Act::EYES;
    wholeSinceMs = nowMs;
    wholeRestMs = WHOLE_MIN_REST_MS + random() % (WHOLE_MAX_REST_MS - WHOLE_MIN_REST_MS);
  }
  frame.topMoves = drawLine(screen, top, nowMs, topWaitMs);
  if (takesAll(top.act)) {
    begin(bottom, Act::QUIET, nowMs);
    frame.bottomMoves = true;
  } else {
    frame.bottomMoves = drawLine(screen, bottom, nowMs, bottomWaitMs) || top.act != topBefore;
  }
  if (top.act == Act::QUIET) u8g2_DrawStr(screen, titleX(screen), TITLE_Y, TITLE);
  frame.waitMs = topWaitMs < bottomWaitMs ? topWaitMs : bottomWaitMs;
  return frame;
}

bool StandbyShow::drawLine(u8g2_t* screen, Line& line, uint32_t nowMs, uint32_t& waitMs) {
  if (line.act == Act::QUIET && nowMs - line.startMs >= line.restMs && !wholeDue(nowMs)) {
    begin(line, pickAct(line), nowMs);
  }
  // The last picture of an act is the quiet line, and it has to be sent as well
  bool moves = line.act != Act::QUIET;
  if (moves && !drawAct(screen, line.act, nowMs - line.startMs)) begin(line, Act::QUIET, nowMs);
  uint32_t restedMs = nowMs - line.startMs;
  if (line.act == Act::QUIET) waitMs = restedMs < line.restMs ? line.restMs - restedMs : 100;  // 100: the whole screen is due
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
      int length = Marquee::SCREEN_WIDTH;
      for (uint8_t animal : PARADES[parade]) length += widthOf(animal) + PARADE_GAP;
      int moved = Marquee::movedFromRestToRest(length, ms);
      if (moved >= length) return false;
      int x = titleX(screen);
      u8g2_DrawStr(screen, x - moved, TITLE_Y, TITLE);
      if (x + length - moved < Marquee::SCREEN_WIDTH) u8g2_DrawStr(screen, x + length - moved, TITLE_Y, TITLE);
      int animalX = Marquee::SCREEN_WIDTH + PARADE_GAP / 2 - moved;
      for (int i = 0; i < ANIMALS_IN_PARADE; i++) {
        uint8_t animal = PARADES[parade][i];
        int step = onWheels(animal) ? 0 : (moved / STEP_PIXELS + i) % 2;  // Out of step with the one in front
        drawAnimal(screen, animalX, PARADE_BOTTOM - step, animal);
        animalX += widthOf(animal) + PARADE_GAP;
      }
      return true;
    }

    case Act::VISITOR: {
      uint8_t animal = VISITORS[visitor];
      if (Marquee::hasPassed(widthOf(animal), ms)) return false;
      int hop = onWheels(animal) ? 0 : (int)(3 * fabsf(sinf(ms * 0.006f)));
      drawAnimal(screen, Marquee::passX(ms), Marquee::SCREEN_HEIGHT - hop, animal);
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

    case Act::MELT: {
      if (ms >= TitleMelt::SHOWN_MS) return false;
      int x = titleX(screen);
      u8g2_DrawStr(screen, x, TITLE_Y, TITLE);
      TitleMelt::melt(screen, ms);
      return true;
    }

    default:
      return false;
  }
}
