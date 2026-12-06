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
//     PCF8563: és el mateix mapa de registres, i el que el full afegeix és l'any de quatre xifres—, que és register-compatible
//     amb la BM8563 del Paper, o sigui que el driver de `lib/hal_esp32` serveix els tres (docs/50);
//   - a **BQ27220** gauge (0x55) and a **BQ25896** charger (0x6B) instead of a divider on an ADC;
//   - a card slot on an SPI bus of its own, a SX1262 LoRa and a GPS module on UART0's pins,
//     none of which this system has a driver for yet.
#ifndef BOARD_IDENTITY_H
#define BOARD_IDENTITY_H

#include <stdint.h>

// **Whether this build carries a glass** (0.179.9): **yes**. The panel of this board is an ED047TC1 with no controller
// and the driver is `lib/hal_t5s3/src/epd47.cpp` —the parallel bus, the supply of the TPS65185, the frame in the PSRAM
// and the panel's own waveform—, o sigui que la pàgina, els controls, les cares, el lector i la barra hi són. **El que
// costa**: una actualització és la forma d'ona sencera, trenta-vuit passades de tot el vidre, i per això aquesta placa
// no anima res i pinta quan la pàgina ha de quedar quieta (docs/50, docs/95).
#define LUNOK_GLASS 1

namespace board {

// The name this board has in platformio.ini, letter for letter (`board = ...`).
// A Lua app reads it as sys.board and picks its hardware path with it (docs/30).
inline const char* id() { return "lilygo-t5s3-epaper-pro"; }

// The chip family, which is what an app means when its manifest says it runs on
// "esp32": every board of the family accepts that app, and a board that names a chip
// this one does not have is not an app of this board (docs/40). **L'S3 és de la família** i
// no un nom a part: el que un manifest vol dir és «una placa amb aquest sistema i aquest
// maquinari», i una app de llapis i paper no ha de saber quin número porta el xip (docs/40).
inline const char* family() { return "esp32"; }

// This build is for a board and not for the PC emulator.
inline bool emulator() { return false; }

// **Whether this board scales its own clock** (0.190.227): **yes**. Els dos ATOM diuen que no i la resta que sí, o sigui que el DFS del
// xip es queda com estava a tot arreu menys allà on l'amo l'ha tret (docs/50, docs/60).
inline constexpr bool scales_the_clock() { return true; }

// **Una llum, i és la del vidre** (0.190.99): GPIO11 va a l'`EN` de l'elevador PT4103B23F, o sigui que la retroil·luminació del
// panell és el que aquesta placa té com a llum —una de sola, blanca, i sense color que triar-hi més enllà de la intensitat—. El valor
// màxim és el del PWM de la placa, vuit bits, que és el mateix 255 que fa servir tota la casa (docs/30, docs/50).
inline uint32_t led_count() { return 1; }
inline uint32_t led_max() { return 255; }

// No inertial sensor on this board.
inline bool has_imu() { return false; }

// **Si aquesta placa dorm** (0.200.75): **sí** —el son profund del xip amb tres portes de tornada— i el que no fa són becaines, que
// és una altra pregunta i la contesta el seu HAL (docs/30, docs/50, docs/60).
inline constexpr bool sleeps() { return true; }

}  // namespace board

#endif  // BOARD_IDENTITY_H
