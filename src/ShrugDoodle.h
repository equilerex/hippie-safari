#ifndef SHRUG_DOODLE_H
#define SHRUG_DOODLE_H

#include <cstdint>
#include <clib/u8g2.h>

// Jesus has no idea either. For the first and the last button pressed together.
namespace ShrugDoodle {

constexpr uint32_t ROUND_MS = 2200;
constexpr uint32_t SHOWN_MS = 2 * ROUND_MS;

void draw(u8g2_t* screen, uint32_t ms);

}  // namespace ShrugDoodle

#endif  // SHRUG_DOODLE_H
