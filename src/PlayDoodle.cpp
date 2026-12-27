#include "PlayDoodle.h"

#include <cmath>

namespace PlayDoodle {

constexpr int X = 64, Y = 15;
constexpr float SIZE = 13;  // From the middle to a corner
constexpr uint32_t JUMP_MS = 450;
constexpr uint32_t ROLL_EVERY_MS = 7000, ROLL_MS = 900;
constexpr int BARS = 6;  // On each side

static float eased(float share) { return share * share * (3 - 2 * share); }

static void drawButton(u8g2_t* screen, uint32_t ms) {
  float size = SIZE + 0.8f * sinf(ms * 0.006f), turn = 0;
  if (ms < JUMP_MS) {
    float share = ms / (float)JUMP_MS;
    size = SIZE * (1 - powf(1 - share, 3) + 0.45f * sinf(share * 3.1416f));  // A bit too big, then back
  }
  uint32_t sinceRoll = ms % ROLL_EVERY_MS;
  if (ms >= ROLL_EVERY_MS && sinceRoll < ROLL_MS) turn = 6.2832f * eased(sinceRoll / (float)ROLL_MS);
  int x[3], y[3];
  for (int corner = 0; corner < 3; corner++) {
    float angle = turn + corner * 2.0944f;
    x[corner] = X + (int)lroundf(size * cosf(angle));
    y[corner] = Y + (int)lroundf(size * sinf(angle));
  }
  u8g2_DrawTriangle(screen, x[0], y[0], x[1], y[1], x[2], y[2]);
}

static void drawBars(u8g2_t* screen, uint32_t ms) {
  if (ms < JUMP_MS / 2) return;
  float grown = ms < 2 * JUMP_MS ? eased((ms - JUMP_MS / 2) / (1.5f * JUMP_MS)) : 1;
  for (int bar = 0; bar < BARS; bar++) {
    // Waves run outwards and get lower
    float wave = 0.5f + 0.3f * sinf(ms * 0.0085f - bar * 0.9f) + 0.2f * sinf(ms * 0.0137f + bar * 2.1f);
    int half = 1 + (int)lroundf(grown * wave * (12 - 1.4f * bar));
    int away = 21 + bar * 7;
    u8g2_DrawBox(screen, X + away, Y - half, 3, 2 * half);
    u8g2_DrawBox(screen, X - away - 2, Y - half, 3, 2 * half);
  }
}

void draw(u8g2_t* screen, uint32_t ms) {
  drawButton(screen, ms);
  drawBars(screen, ms);
}

}  // namespace PlayDoodle
