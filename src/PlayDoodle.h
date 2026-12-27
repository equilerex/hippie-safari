#ifndef PLAY_DOODLE_H
#define PLAY_DOODLE_H

#include <cstdint>
#include <clib/u8g2.h>

// The top line while a clip plays: a play button that jumps in, rolls over now and then, and bars
// that dance beside it. The bars do not follow the sound. Draws into the picture only.
namespace PlayDoodle {

void draw(u8g2_t* screen, uint32_t ms);  // ms since the clip began

}  // namespace PlayDoodle

#endif  // PLAY_DOODLE_H
