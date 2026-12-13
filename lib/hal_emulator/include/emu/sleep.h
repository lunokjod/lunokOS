// **The sleeping chip, which was what was missing to be able to test sleep** (0.190.66, the owner: *«The emulator must be able to simulate LightSleep and
// DeepSleep of the esp32 in order to test the rtc or the gpio of the physical buttons or the touch panel sending interrupts to the SoC
// asleep»*).
//
// Until now a run of this emulator **did not sleep**: `FakePower::sleep` moved the clock up to the requested time and came back
// at once, so the kernel kept doing turns and what was tested was the wake path, not the sleep. With this door, the
// chip **stops for real**: the kernel does no turn, the board's clock keeps counting and what brings it back is an
// **interrupt** —the RTC timer, a key, or the touch panel line—, exactly as in the hardware.
//
// **And it is not a PC wait thread**: what is wanted (`gui_pump`) is what keeps the window alive while the SoC sleeps, and
// that a click on a button of the window is a key pressed **on the sleeping chip**. A run without a window and without time waits
// for nobody: there is no way to press anything, and the answer says so (`kNothing`) instead of hanging the process (docs/50, docs/85).
#ifndef LUNOK_EMU_SLEEP_H
#define LUNOK_EMU_SLEEP_H

#include <stdint.h>

#include "hal/hal.h"

namespace emu {

// **Why the chip has woken up**, which is what `last_wake()` will answer later and what the register will say.
enum class WakeBy : uint8_t {
  kTimer = 0,   // the time it was given: the RTC timer, or the clock chip on a board that has one
  kKey = 1,     // a key of the board
  kGlass = 2,   // the touch panel line, when the finger is a door
  kSupply = 3,  // early and with no door at all: the current coming back (`--wake-early`, a cable that has moved)
  kClosing = 4, // the person has closed the window: the run ends, it is not a wake-up of the chip
  kNothing = 5, // there was nobody who could wake it here (no time, no window): it has not slept
  // **El pin `EN`** (0.192.7): a board the RESET does not wake the chip, it starts it again —the RAM gone, the firmware from the
  // beginning and the reset cause of the pin—, and a chip that was asleep is no different (docs/50, docs/85).
  kReset = 6,
};

// **The SoC sleeps until `at_epoch_ms`** (0 when there is no time: then only the doors bring it back), and the answer is what has
// woken it. `wake_early_ms` is the same number as `--wake-early`: the chip comes back early because the current has returned, which is
// what a board does when its cable is touched (docs/60, docs/85). `the_glass_is_a_door` is the finger's switch: without it the
// touch panel is no door and a finger wakes nothing.
WakeBy wait_while_asleep(int64_t at_epoch_ms, int32_t wake_early_ms, bool the_glass_is_a_door);

// **And the same wait counted by the board's clock and not by a time**: what a nap uses, which does not know which time
// it is (a board without time) and only wants `ms` to pass (docs/50).
WakeBy wait_for_ms(int32_t ms, bool the_glass_is_a_door);

// **How many turns the wait has made**: zero means the chip has not slept (there was no door and no time) and any other number is
// what the sleep has cost in turns of one millisecond. It is the number that says whether this works when there is no window to look at it.
uint32_t sleep_turns();

// **The state in which the chip has started** (0.190.68, the owner: *«remember that the esp32 has states when starting, so the firmware will know if it has
// woken normally or from a deep sleep»*). On the board `esp_reset_reason()` says it; here the model says it: the first start is the
// current arriving, a deep sleep leaves `kDeepSleep` for the next start, and a restart requested by the system leaves `kSoftware`.
// It is what makes the kernel able to tell the truth even if the saved mark has been lost (docs/50, docs/60, docs/85).
// **It can be set again**, and that is what a run that wants a new chip must do: on the board the reason resets itself on every
// start, and here the process stays alive —so a test that has modelled a wake leaves `kPowerOn` for the one that comes
// after, as it leaves the other options (docs/85)—.
void note_the_reset(hal::ResetCause cause);
hal::ResetCause the_reset();

// **And the `EN` pin brings the chip's counter back to zero** (0.192.8): a reset is not a wake-up —`esp_timer` starts again with the firmware—
// and what measures a sleep must not count the time the process has lived before the pin. It is the same path as the deep sleep, with
// the time still where it is (docs/50, docs/60, docs/85).
void the_chip_was_reset();

// **Whether the last sleep has been a restart of the chip** (0.190.68): the model, on returning from a deep sleep with the real times, marks that
// what is due is a start. The kernel asks it once (`IPower::take_the_restart`) and `main_host` does the `kernel::boot` at
// the end of the turn, which is what the chip would do on its own (docs/60, docs/85).
void note_the_restart();
// **And the question that empties it**: true once if the last sleep has been a restart of the chip.
bool take_the_restart();

}  // namespace emu

#endif  // LUNOK_EMU_SLEEP_H
