#include "TitleMelt.h"

#include <cmath>
#include <cstring>

namespace TitleMelt {

constexpr int WIDTH = 128, HEIGHT = 64, PAGES = HEIGHT / 8;
constexpr int FLOOR = HEIGHT - 1;
constexpr float PUDDLE_WIDTH = 58, PUDDLE_HEIGHT = 7;  // Half the width

// How long the heat has worked. It runs backwards at the end
static float heatedMs(uint32_t ms) {
  if (ms < MELTING_MS) return ms;
  if (ms < MELTING_MS + PUDDLE_MS) return MELTING_MS;
  float share = (ms - MELTING_MS - PUDDLE_MS) / (float)BACK_MS;
  return MELTING_MS * (1 - share * share * (3 - 2 * share));
}

// 0 to 1 and different for every column, but close for neighbours, so drops form
static float softness(int x) { return 0.5f + 0.25f * sinf(x * 0.55f) + 0.25f * sinf(x * 0.23f + 1.7f); }

void melt(u8g2_t* screen, uint32_t ms) {
  uint8_t* buffer = u8g2_GetBufferPtr(screen);
  uint8_t solid[WIDTH * PAGES];
  memcpy(solid, buffer, sizeof(solid));
  memset(buffer, 0, sizeof(solid));
  float heated = heatedMs(ms);
  int pixels = 0, landed = 0;

  for (int x = 0; x < WIDTH; x++) {
    float soft = softness(x);
    int below = -1, belowNow = 0;  // The lit pixel under this one, and where it is by now
    for (int y = FLOOR; y >= 0; y--) {
      if (!(solid[y / 8 * WIDTH + x] >> (y % 8) & 1)) continue;
      pixels++;
      // What hangs lowest runs first
      float fallingMs = heated - 300 - 1300 * (1 - soft) - (36 - y) * 45;
      float seconds = fallingMs > 0 ? fallingMs / 1000 : 0;
      int now = y + (int)lroundf(7 * seconds * seconds);
      if (now >= FLOOR) landed++;
      else {
        // A soft column stretches into a drip, the others tear
        int reach = below == y + 1 ? belowNow : now + 1;
        int longest = soft > 0.6f ? 14 : 3;
        if (reach > FLOOR) reach = FLOOR;
        if (reach - now > longest) reach = now + longest;
        u8g2_DrawVLine(screen, x, now, reach > now ? reach - now : 1);
      }
      below = y;
      belowNow = now;
    }
  }

  if (!landed) return;
  float share = sqrtf(landed / (float)pixels);
  for (int x = 0; x < WIDTH; x++) {
    float fromMiddle = (x - WIDTH / 2) / (PUDDLE_WIDTH * share);
    if (fabsf(fromMiddle) >= 1) continue;
    float ripple = 1.2f * share * sinf(x * 0.35f - ms * 0.009f);
    int height = (int)lroundf(PUDDLE_HEIGHT * share * sqrtf(1 - fromMiddle * fromMiddle) + ripple);
    if (height < 1) height = 1;
    u8g2_DrawVLine(screen, x, HEIGHT - height, height);
    // Light on its surface
    if (height > 5 && (x + (int)(ms / 90)) % 23 < 9) {
      u8g2_SetDrawColor(screen, 0);
      u8g2_DrawPixel(screen, x, HEIGHT - height + 2);
      u8g2_SetDrawColor(screen, 1);
    }
  }
}

}  // namespace TitleMelt
