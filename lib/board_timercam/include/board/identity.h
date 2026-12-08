// Who this firmware is for: **the M5Stack TimerCamera-F** (SKU U082-F).
//
// Every board carries a header with exactly this name, with the same names inside and its own content, and
// platformio.ini puts the right one on the include path (-Ilib/board_timercam/include). Nothing in the project
// writes #ifdef for a board: whoever needs to know asks the HAL, and the HAL answers from here (docs/50).
//
// What the maker's sheet says (docs.m5stack.com/en/unit/TimerCamera-F, and the schematics of M5, `Sch_M5TimerCAM`):
// an ESP32-D0WDQ6-V3 with **4 MB of flash and 8 MB of PSRAM of which the chip maps four**, a fisheye **OV3660** on the
// camera bus, a **BM8563** with a coin cell behind it, a **270 mAh** cell behind a divider on GPIO38 and a **latch on
// GPIO33** that this firmware has to hold up or the board turns itself off, one status LED on GPIO2, a PWR key that
// is the supply and an RST key that resets the chip. **It has no screen, no touch panel, no key the firmware can
// read and no card slot**: its way in and out is the console over the FTDI bridge and the light.
//
// **The camera is not driven by this system**: there is no `camera` table, no `ICamera` in `hal/hal.h` and no app
// that takes a picture —the pins of the sensor are written down in `lib/hal_timercam/src/hal_timercam.cpp` so the
// day that door exists it does not start from a guess— (docs/50).
#ifndef BOARD_IDENTITY_H
#define BOARD_IDENTITY_H

#include <stdint.h>

// **Whether this build carries a glass**: **no**. The page, the faces of the text, the reader of a book, the
// picture of the boot and the bar are code this board can never run, and they are flash this board does not have:
// the slot of a 4 MB table is the one the ATOM and the T-Koala share (docs/50, docs/75).
#define LUNOK_GLASS 0

namespace board {

// The name this board has in platformio.ini, letter for letter (`board = ...`).
// A Lua app reads it as sys.board and picks its hardware path with it (docs/30).
inline const char* id() { return "m5-timer-camera-f"; }

// The chip family, which is what an app means when its manifest says it runs on
// "esp32": every board of the family accepts that app (docs/40).
inline const char* family() { return "esp32"; }

// False: there is real hardware under this build.
inline bool emulator() { return false; }

// **Whether this board scales its own clock**: yes. The two ATOMs are the ones that stay at 240 MHz, and this is not
// one of them (docs/50, docs/60).
inline constexpr bool scales_the_clock() { return true; }

// **One status LED on GPIO2**, a plain LED and not an addressable chip: the board HAL drives the pin and there is
// no colour. It is the same light the maker's own library calls `POWER_LED_PIN` (docs/50).
inline constexpr uint32_t led_count() { return 1; }

// A plain LED has no per-channel ceiling of its own; 255 is the range the system paints in.
inline constexpr uint32_t led_max() { return 255; }

// False: the sensor of this board is a camera and there is no inertial sensor on it (docs/50).
inline constexpr bool has_imu() { return false; }

// **Si aquesta placa dorm**: sí. Deep sleep is not a sleep on this board but the supply going away —the latch of
// GPIO33 is let go and the BM8563's interrupt is what turns it back on—, which is what the maker's own
// `Power_Class::timerSleep` does and what `hal_timercam` implements (docs/50, docs/60).
inline constexpr bool sleeps() { return true; }

}  // namespace board

#endif  // BOARD_IDENTITY_H
