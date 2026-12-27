# Hardware

AI-Thinker ESP32-A1S Audio Kit V2.2 (ESP32-WROVER, ES8388 codec) with an RTC, an OLED and three button expanders.

Checked against `include/Config.h`, the managers in `src/` and the audio driver's board profile.

> [!WARNING]
> There are no free GPIOs. New buttons go on a PCF8574, new devices on the external I2C bus.

## Three buses

| Bus | Pins | Used by | Rule |
|---|---|---|---|
| Internal I2C | SDA 33, SCL 32 | ES8388 codec | Owned by the audio library. Attach nothing |
| External I2C (`extI2C`, `Wire1`) | SDA 18, SCL 23 | RTC, button expanders | New devices go here |
| OLED, bit-banged I2C | SDA 5, SCL 22 | OLED only | Blocks a CPU. Only the OLED task on core 0 uses it |

| Address | Device | Bus |
|---|---|---|
| `0x20`, `0x24`, `0x26` | PCF8574 button expanders | External |
| `0x68` | DS3231 RTC | External |
| `0x50` | AT24C32 EEPROM on the RTC module, unused | External |
| `0x3C` (`0x78` on the board) | 128x64 OLED, U8g2 `SH1106` driver | OLED |

## Buttons

All buttons connect a PCF8574 port to GND. Pressed reads low.

| Chip | Ports | Buttons |
|---|---|---|
| 0 (`0x20`) | P0 to P6 | 1 to 7 |
| 0 (`0x20`) | P7 | Hidden secret button |
| 1 (`0x24`) | P0 to P7 | 8 to 15 |
| 2 (`0x26`) | P0 to P7 | 16 to 23 |

- Button 1 is the first folder in `/audio/types/`, alphabetically.
- The three open-drain INT pins are tied together on GPIO19. Any falling edge makes the firmware read all three chips.
- Start each chip with the library's `begin()`. It sets all ports to input. A chip keeps its old port state when only the ESP32 restarts, and a port left low reads as a pressed button.
- To add a chip: set a free address with its A0 to A2 jumpers, then extend `PCF8574_ADDRESSES` and `NUM_PCF8574_CHIPS` in `Config.h`.

## GPIO map

| GPIO | Function | Notes |
|---|---|---|
| 0 | I2S MCLK | Boot strap pin |
| 2 | SD MISO | |
| 5 | OLED SDA | Also onboard key 6 |
| 13 | SD CS | Also onboard key 2 |
| 14 | SD SCK | |
| 15 | SD MOSI | |
| 18 | External I2C SDA | Also onboard key 5 |
| 19 | PCF8574 interrupt | Pull-up, falling edge. Also onboard key 3 |
| 21 | Amplifier enable | **HIGH = on**. Off between clips, so the speaker does not play board noise. Does not switch the 3.5 mm output |
| 22 | OLED SCL | |
| 23 | External I2C SCL | Also onboard key 4 |
| 25 | I2S word select | |
| 26 | I2S data out | ESP32 to codec |
| 27 | I2S bit clock | |
| 32 | Codec I2C SCL | |
| 33 | Codec I2C SDA | |
| 35 | I2S data in | Codec to ESP32 |
| 36 | Onboard key 1 | Unused. Unreliable with Wi-Fi on |
| 39 | Headphone detect | Unused |

The onboard keys share pins with other hardware, so the firmware uses none of them.

## Audio library settings

- Board profile must be `AudioKitEs8388V1`. `V2` puts the codec on pins 18 and 23, which is wrong for this board.
- `cfg.sd_active = false`. The firmware mounts the SD card itself.
- I2S pins come from the board profile, not from `Config.h`.

## Serial

UART0 over USB, 115200 baud.
