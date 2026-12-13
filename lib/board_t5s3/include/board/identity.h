// Who this firmware is for.
//
// Every board carries a header with exactly this name, with the same names inside
// and its own content, and platformio.ini puts the right one on the include path
// (-Ilib/board_<id>/include). Nothing in the project writes #ifdef for a board:
// whoever needs to know asks the HAL, and the HAL answers from here (docs/50).
// This header includes nothing else on purpose, so any translation unit of the
// board can use it.
//
// The LilyGO T5 E-Paper S3 Pro (LilyGO board `H752-01`; the repository calls it
// T5S3-4.7-e-paper-PRO) is **not an ESP32**: it is an **ESP32-S3-WROOM-1** with 16 MB of
// flash and 8 MB of OPI PSRAM, and that is the first board of this project whose chip is not
// the D0WDQ6 of the others. The pin map is the one the vendor publishes (`docs/pinmap.md` of
// the board's repository), and what this board has that no other has is:
//
//   - a **4.7 inch ED047TC1 with no controller**: 960 x 540, sixteen levels, and the chip
//     drives the panel itself through an 8-bit parallel bus (D0-D7, CKH, STV, CKV, STH, LE).
//     Its supply comes from a **TPS65185** (I2C 0x68) gated by a **PCA9535** (0x20), which is
//     the other half of what this board's HAL has to do (docs/50, docs/90);
//   - the same **GT911** touch controller as the Paper (0x5D), on other pins;
//   - a **PCF85063** (0x51) with a coin cell —el full del fabricant en diu PCF85063 i el seu exemple, `rtc_pcf8563`, en diu
//     PCF8563: it is the same map of registers, and what the sheet adds is the four-digit year—, which is register-compatible
//     with the BM8563 of the Paper, so the driver of `lib/hal_esp32` serves all three (docs/50);
//   - a **BQ27220** gauge (0x55) and a **BQ25896** charger (0x6B) instead of a divider on an ADC;
//   - a card slot on an SPI bus of its own, a SX1262 LoRa and a GPS module on UART0's pins,
//     none of which this system has a driver for yet.
#ifndef BOARD_IDENTITY_H
#define BOARD_IDENTITY_H

#include <stdint.h>

// **Whether this build carries a glass** (0.179.9): **yes**. The panel of this board is an ED047TC1 with no controller
// and the driver is `lib/hal_t5s3/src/epd47.cpp` —the parallel bus, the supply of the TPS65185, the frame in the PSRAM
// and the panel's own waveform—, so the page, the widgets, the faces, the reader and the bar are there. **What it
// costs**: an update is the whole waveform, thirty-eight passes over the whole screen, and that is why this board
// animates nothing and paints when the page has to stay still (docs/50, docs/95).
#define LUNOK_GLASS 1

namespace board {

// The name this board has in platformio.ini, letter for letter (`board = ...`).
// A Lua app reads it as sys.board and picks its hardware path with it (docs/30).
inline const char* id() { return "lilygo-t5s3-epaper-pro"; }

// The chip family, which is what an app means when its manifest says it runs on
// "esp32": every board of the family accepts that app, and a board that names a chip
// this one does not have is not an app of this board (docs/40). **The S3 is of the family** and
// not a name apart: what a manifest means is «a board with this system and this
// hardware», and an app of pencil and paper must not know which number the chip carries (docs/40).
inline const char* family() { return "esp32"; }

// This build is for a board and not for the PC emulator.
inline bool emulator() { return false; }

// **Whether this board scales its own clock** (0.190.227): **yes**. The two ATOMs say no and the rest say yes, so the DFS of the
// chip stays as it was everywhere except where the owner has taken it out (docs/50, docs/60).
inline constexpr bool scales_the_clock() { return true; }

// **One light, and it is the screen's** (0.190.99): GPIO11 goes to the `EN` of the PT4103B23F booster, so the backlight of the
// panel is what this board has as a light —a single one, white, and with no colour to choose beyond the intensity—. The maximum
// value is the board's PWM, eight bits, which is the same 255 that the whole house uses (docs/30, docs/50).
inline uint32_t led_count() { return 1; }
inline uint32_t led_max() { return 255; }

// No inertial sensor on this board.
inline bool has_imu() { return false; }

// **Whether this board sleeps** (0.200.75): **yes** —the deep sleep of the chip with three doors back— and what it does not do is naps, which
// is another question and its HAL answers it (docs/30, docs/50, docs/60).
inline constexpr bool sleeps() { return true; }

}  // namespace board

#endif  // BOARD_IDENTITY_H
