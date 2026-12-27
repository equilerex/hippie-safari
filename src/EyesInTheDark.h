#ifndef EYES_IN_THE_DARK_H
#define EYES_IN_THE_DARK_H

#include <cstdint>
#include <clib/u8g2.h>

// Something looks out of the dark, as line art over the whole screen. Draws into the picture only.
namespace EyesInTheDark {

enum class Kind : uint8_t { HUMAN, WINK, CAT, CHAMELEON, PREDATOR, HAL };
constexpr uint32_t KIND_COUNT = 6;
constexpr uint32_t SHOWN_MS = 7000;  // The caller fades them out at the end

void draw(u8g2_t* screen, Kind kind, uint32_t ms);  // ms since they opened

}  // namespace EyesInTheDark

#endif  // EYES_IN_THE_DARK_H
