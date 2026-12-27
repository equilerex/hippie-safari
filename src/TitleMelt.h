#ifndef TITLE_MELT_H
#define TITLE_MELT_H

#include <cstdint>
#include <clib/u8g2.h>

// The title gets too warm, runs down into a puddle, and thinks better of it.
namespace TitleMelt {

constexpr uint32_t MELTING_MS = 5600, PUDDLE_MS = 1300, BACK_MS = 2300;
constexpr uint32_t SHOWN_MS = MELTING_MS + PUDDLE_MS + BACK_MS;

// Moves the pixels that are in the picture already
void melt(u8g2_t* screen, uint32_t ms);

}  // namespace TitleMelt

#endif  // TITLE_MELT_H
