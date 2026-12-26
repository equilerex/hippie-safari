// Browser stand-in for <SPI.h>: the SD card is in memory, there is no bus.
#ifndef WEB_SPI_H
#define WEB_SPI_H

#include <stdint.h>

struct SPIClass {
  void begin(uint8_t, uint8_t, uint8_t, uint8_t) {}
};
extern SPIClass SPI;

#endif
