#include "EyesInTheDark.h"

#include <cmath>
#include <cstdlib>
#include <initializer_list>

namespace EyesInTheDark {

constexpr int LEFT_X = 32, RIGHT_X = 95, MIDDLE_X = 64;
constexpr uint32_t OPENING_MS = 160;
constexpr uint32_t BLINKS_MS[] = {1700, 2150, 5000};
constexpr uint32_t BLINK_MS = 300;

struct Eye {
  int x, y;
  int width;         // Half of it
  int above, below;  // How far the lids go from y
  int tilt;          // The right end is this much lower than the middle
  float open;        // 0 closed, 1 open
  // Where across the lids are furthest from y, and how full they are. 2 is a plain bow
  float abovePeak, belowPeak, fullness;
};

struct Iris {
  int x, y, radius;
  int pupilWidth, pupilHeight;  // Half of it
  int fibres;
};

static int rounded(float value) { return (int)lroundf(value); }

static float eased(float share) { return share <= 0 ? 0 : share >= 1 ? 1 : share * share * (3 - 2 * share); }

// 1 but for a dip to 0 around the middle of these moments
static float blinking(uint32_t ms) {
  if (ms < OPENING_MS) return ms / (float)OPENING_MS;
  for (uint32_t blink : BLINKS_MS) {
    if (ms >= blink && ms < blink + BLINK_MS) return fabsf((ms - blink) * 2.0f / BLINK_MS - 1);
  }
  return 1;
}

// Left, right, and back to you
static float glance(uint32_t ms) {
  float second = ms / 1000.0f;
  return -eased((second - 2.8f) * 5) + 2 * eased((second - 3.5f) * 4) - eased((second - 4.4f) * 5);
}

static float bow(float across, float peak, float fullness) {
  float side = across < peak ? (across - peak) / (1 + peak) : (across - peak) / (1 - peak);
  return 1 - powf(fabsf(side), fullness);
}
static float lowerLid(const Eye& eye, float across) {
  return eye.y + eye.tilt * across + eye.below * bow(across, eye.belowPeak, 2);
}
static float upperLid(const Eye& eye, float across) {
  float open = eye.y + eye.tilt * across - eye.above * bow(across, eye.abovePeak, eye.fullness);
  return lowerLid(eye, across) + eye.open * (open - lowerLid(eye, across));
}

// Both lids, and between them the ring, fibres and pupil of the iris
static void drawEye(u8g2_t* screen, const Eye& eye, const Iris& iris) {
  int lastUpper = 0, lastLower = 0;
  for (int dx = -eye.width; dx <= eye.width; dx++) {
    float across = dx / (float)eye.width;
    int x = eye.x + dx, upper = rounded(upperLid(eye, across)), lower = rounded(lowerLid(eye, across));
    if (dx == -eye.width) lastUpper = upper, lastLower = lower;
    u8g2_DrawLine(screen, x, lastUpper, x, upper);
    u8g2_DrawLine(screen, x, lastUpper - 1, x, upper - 1);  // The upper lid is heavier
    u8g2_DrawLine(screen, x, lastLower, x, lower);
    lastUpper = upper;
    lastLower = lower;

    int fromX = x - iris.x;
    if (fromX < -iris.radius || fromX > iris.radius) continue;
    for (int y = upper + 2; y < lower - 1; y++) {
      int fromY = y - iris.y;
      float distance = sqrtf(fromX * fromX + fromY * fromY);
      if (distance > iris.radius + 0.5f) continue;
      float height = fromY / (float)iris.pupilHeight, width = fromX / (float)iris.pupilWidth;
      float pupil = iris.pupilWidth < iris.pupilHeight ? fabsf(width) + height * height : width * width + height * height;
      bool on = distance > iris.radius - 1;
      if (!on && pupil > 1.25f) {
        float turn = atan2f(fromY, fromX) * iris.fibres / 6.2832f + iris.fibres;
        int fibre = (int)turn;
        // Every other fibre is shorter
        on = turn - fibre < 0.42f && distance < iris.radius - (fibre % 2 ? 2 : 5);
      }
      if (on) u8g2_DrawPixel(screen, x, y);
    }
  }
}

static void drawGlint(u8g2_t* screen, const Eye& eye, const Iris& iris) {
  if (eye.open > 0.7f) u8g2_DrawBox(screen, iris.x + 1, iris.y - 4, 3, 3);
}

static void drawHumans(u8g2_t* screen, bool winks, uint32_t ms) {
  float look = winks ? 0 : glance(ms);
  // One long wink, and a second short one
  float second = ms / 1000.0f;
  float wink = 1 - eased((second - 2) * 6) + eased((second - 3) * 6) - eased((second - 4.4f) * 8) + eased((second - 4.8f) * 8);
  for (int x : {LEFT_X, RIGHT_X}) {
    bool right = x == RIGHT_X;
    int side = right ? 1 : -1;  // To the outer corner
    float open = !winks || ms < OPENING_MS ? blinking(ms) : right ? wink : 1;
    // Full above and flat below. The lid is highest near the nose, and the outer corner sits higher
    Eye eye{x, 36, 24, 13, 9, -side * 2, open, -side * 0.15f, side * 0.2f, 2.5f};
    Iris iris{x + rounded(look * 8), 35, 10, 4, 4, 20};  // The lid covers its top
    drawEye(screen, eye, iris);
    drawGlint(screen, eye, iris);
    int inner = x - side * eye.width;
    u8g2_DrawLine(screen, inner, eye.y + 2, inner - side * 3, eye.y + 4);  // Where tears come from
    u8g2_DrawLine(screen, inner - side * 3, eye.y + 4, inner + side * 3, eye.y + 4);
    // The fold above the lid. It goes when the eye closes
    int lastX = 0, lastY = 0;
    for (int i = -8; i <= 9; i++) {
      float across = i * 0.1f * side;
      int foldX = x + rounded(across * eye.width), foldY = rounded(eye.y + eye.tilt * across - (eye.above + 1) * bow(across, eye.abovePeak, 2.5f) - 4);
      if (i > -8 && open > 0.5f) u8g2_DrawLine(screen, lastX, lastY, foldX, foldY);
      lastX = foldX;
      lastY = foldY;
    }
    // Lashes on the outer half only, longer to the corner. Closed ones hang down
    for (int i = 0; i < 5; i++) {
      float across = side * (0.35f + i * 0.15f);
      int rootX = x + rounded(across * eye.width), rootY = rounded(upperLid(eye, across));
      u8g2_DrawLine(screen, rootX, rootY, rootX + side * (2 + i / 2), rootY + rounded((1 - 2 * open) * 3));
    }
    // The other brow goes up with a wink. Thick near the nose, highest further out
    int raised = !winks ? 0 : right ? -rounded(3 * (1 - wink)) : rounded(3 * (1 - wink));
    for (int i = -23; i <= 26; i++) {
      float along = (i + 23) / 49.0f;
      int y = 13 - raised - rounded(8 * bow(2 * along - 1, 0.25f, 2));
      u8g2_DrawVLine(screen, x + side * i, y, along < 0.6f ? 4 : along < 0.85f ? 3 : 2);
    }
  }
}

static void drawCat(u8g2_t* screen, uint32_t ms) {
  float look = glance(ms), open = blinking(ms);
  int slit = 2 + rounded(5 * eased((ms / 1000.0f - 2.3f) * 2) - 4 * eased((ms / 1000.0f - 5.4f) * 3));  // It found something
  for (int side : {-1, 1}) {
    int x = MIDDLE_X + side * 29;
    Eye eye{x, 27, 21, 14, 11, -side * 5, open, 0, 0, 2};
    Iris iris{x + rounded(look * 3), 26, 14, slit, 13, 26};
    drawEye(screen, eye, iris);
    // An ear, and one that twitches
    int tip = side == 1 && ms % 2600 < 160 ? 3 : 0;
    u8g2_DrawLine(screen, x + side * 26, 20, x + side * (24 + tip), tip);
    u8g2_DrawLine(screen, x + side * (24 + tip), tip, x + side * 3, 8);
    u8g2_DrawLine(screen, x + side * 23, 14, x + side * (22 + tip), 5 + tip);
    u8g2_DrawLine(screen, x + side * (22 + tip), 5 + tip, x + side * 13, 8);
    // Mouth and whiskers
    u8g2_DrawLine(screen, MIDDLE_X, 51, MIDDLE_X, 55);
    u8g2_DrawLine(screen, MIDDLE_X, 55, MIDDLE_X + side * 4, 59);
    u8g2_DrawLine(screen, MIDDLE_X + side * 4, 59, MIDDLE_X + side * 10, 57);
    int sway = rounded(1.5f * sinf(ms * 0.004f));
    for (int i = 0; i < 3; i++) u8g2_DrawLine(screen, MIDDLE_X + side * 16, 50 + i * 4, MIDDLE_X + side * 56, 45 + i * 8 + sway);
  }
  u8g2_DrawTriangle(screen, MIDDLE_X - 5, 46, MIDDLE_X + 5, 46, MIDDLE_X, 52);
}

// Two cones that turn on their own, each ring a bit further to where it looks
static void drawChameleon(u8g2_t* screen, uint32_t ms) {
  constexpr int RINGS = 5;
  for (int x : {LEFT_X, RIGHT_X}) {
    bool right = x == RIGHT_X;
    // It turns in jerks
    float turn = ms * (right ? -0.0021f : 0.0016f) + 0.5f * sinf(ms * (right ? 0.006f : 0.0045f)) + (right ? 2.5f : 0);
    float reach = 13 * eased(ms / 700.0f), toX = reach * cosf(turn), toY = reach * 0.8f * sinf(turn);
    for (int ring = 0; ring < RINGS; ring++) {
      float share = ring / (float)(RINGS - 1);
      int radius = 30 - 5 * ring, dots = 40 - 6 * ring;
      float ringX = x + toX * share, ringY = 32 + toY * share;
      if (ring == 0 || ring == RINGS - 1) {
        u8g2_DrawCircle(screen, rounded(ringX), rounded(ringY), radius, U8G2_DRAW_ALL);
        continue;
      }
      // Scales
      for (int dot = 0; dot < dots; dot++) {
        float angle = 6.2832f * (dot + ring * 0.5f) / dots;
        int dotX = rounded(ringX + radius * cosf(angle)), dotY = rounded(ringY + radius * sinf(angle));
        if (dotY < 0 || dotY > 62) continue;
        u8g2_DrawPixel(screen, dotX, dotY);
        u8g2_DrawPixel(screen, dotX + 1, dotY);
        if (ring == 1) u8g2_DrawPixel(screen, dotX, dotY + 1);
      }
    }
    int pupilX = rounded(x + toX * 1.15f), pupilY = rounded(32 + toY * 1.15f);
    u8g2_DrawDisc(screen, pupilX, pupilY, 5, U8G2_DRAW_ALL);
    u8g2_SetDrawColor(screen, 0);
    u8g2_DrawBox(screen, pupilX + 1, pupilY - 3, 2, 2);
    u8g2_SetDrawColor(screen, 1);
  }
}

static void drawPredator(u8g2_t* screen, uint32_t ms) {
  float look = glance(ms);
  float narrow = 1 - 0.35f * eased((ms / 1000.0f - 5.2f) * 2);
  int growl = ms > 5400 ? (int)(ms / 60 % 2) : 0;
  for (int side : {-1, 1}) {
    int x = MIDDLE_X + side * 33;
    Eye eye{x, 25, 25, 8, 13, -side * 9, blinking(ms) * narrow, 0, 0, 2};
    Iris iris{x + rounded(look * 8), 26, 11, 2, 10, 18};
    drawEye(screen, eye, iris);
    // A heavy brow, with wrinkles down to the nose
    for (int i = 0; i < 4; i++) u8g2_DrawLine(screen, x + side * 29, i, x - side * 24, 19 + i + growl);
    for (int i = 0; i < 3; i++) u8g2_DrawLine(screen, MIDDLE_X + side * (3 + i * 3), 12 - i * 3, MIDDLE_X + side * (2 + i), 24 - i * 2 + growl);
    u8g2_DrawLine(screen, MIDDLE_X + side * 3, 40, MIDDLE_X + side * 6, 37 + growl);
  }
  // The teeth show from the middle outwards
  int shown = rounded(9 * eased((ms / 1000.0f - 4.6f) * 1.6f));
  for (int side : {-1, 1}) {
    for (int tooth = 0; tooth < shown; tooth++) {
      int left = MIDDLE_X + side * tooth * 6, gum = 46 - tooth * tooth / 12 + growl, length = tooth == 2 ? 15 : 9 - tooth / 2;
      u8g2_DrawLine(screen, left, gum, left + side * 3, gum + length);
      u8g2_DrawLine(screen, left + side * 3, gum + length, left + side * 6, gum);
      u8g2_DrawLine(screen, left, gum - 2, left + side * 6, gum - 2);
    }
  }
}

static void drawArc(u8g2_t* screen, float radius, float middle, float half) {
  for (float angle = middle - half; angle <= middle + half; angle += 0.7f / radius) {
    u8g2_DrawPixel(screen, MIDDLE_X + rounded(radius * cosf(angle)), 32 + rounded(radius * sinf(angle)));
  }
}

// One lens that never blinks. It glows slowly, and reflections wander over the glass.
static void drawHal(u8g2_t* screen, uint32_t ms) {
  float opened = eased(ms / 900.0f);
  for (int radius : {31, 30, 27}) drawArc(screen, radius, -1.571f, 3.1416f * opened);
  if (opened < 1) return;
  float breath = 0.5f + 0.5f * sinf((ms - 900) * 0.0022f - 1.57f);
  int glow = 4 + rounded(2 * breath);
  float halo = 9 + 9 * breath;
  for (int y = -20; y <= 20; y++) {
    for (int x = -20; x <= 20; x++) {
      float distance = sqrtf(x * x + y * y);
      // The glow gets thinner outwards
      if (distance > halo || (x * 5 + y * 3 + 200) % 7 / 7.0f > 1 - (distance - glow) / (halo - glow)) continue;
      u8g2_DrawPixel(screen, MIDDLE_X + x, 32 + y);
    }
  }
  u8g2_DrawDisc(screen, MIDDLE_X, 32, glow, U8G2_DRAW_ALL);
  float wander = -2.1f + 0.7f * sinf(ms * 0.0011f);
  for (float radius : {23.0f, 24.0f, 25.0f}) drawArc(screen, radius, wander, 0.42f - (radius - 23) * 0.08f);
  drawArc(screen, 20, wander + 0.1f, 0.22f);
  drawArc(screen, 24, wander + 3.3f, 0.2f);
}

void draw(u8g2_t* screen, Kind kind, uint32_t ms) {
  switch (kind) {
    case Kind::HUMAN: return drawHumans(screen, false, ms);
    case Kind::WINK: return drawHumans(screen, true, ms);
    case Kind::CAT: return drawCat(screen, ms);
    case Kind::CHAMELEON: return drawChameleon(screen, ms);
    case Kind::PREDATOR: return drawPredator(screen, ms);
    case Kind::HAL: return drawHal(screen, ms);
  }
}

}  // namespace EyesInTheDark
