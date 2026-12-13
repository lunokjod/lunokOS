// **The sleeping SoC of this emulator** (0.190.66): the chip stops making turns, the clock of the board keeps counting, and the
// only things that end the wait are the ones the hardware has —the RTC timer, a key of the board and the line of the touch panel—
// more the two that are this band's: the person closing the window and a run that has nobody to press anything.
//
// **The kernel does not run while it sleeps**: `FakePower::sleep` does not come back until there is a reason, so the loop of the kernel, the
// alarms and the app are stopped exactly as in a stopped chip. What does continue is what looks at the window (`gui_pump`),
// because a window that does not answer is not a window where a key can be pressed, and the clock of the board, which is what has
// de disparar el temporitzador (docs/50, docs/85).
#include "emu/sleep.h"

#include "emu/gt911.h"
#include "emu/gui.h"
#include "emu/model.h"
#include "emu/options.h"
#include "hal/hal.h"
#include "pal/pal.h"

namespace emu {
namespace {

uint32_t g_sleep_turns = 0;
// **The state of the start** (0.190.68): the first time is the current arriving and, from then on, what whatever has happened leaves written
// —a deep sleep or a restart asked for— is what the kernel will read at the next start.
hal::ResetCause g_reset = hal::ResetCause::kPowerOn;
bool g_a_restart_is_due = false;

// **The clock of the board, which is what rules**: a real hour when there is one (`--now`, a cell, a clock chip) and the
// monotonic counter for the nap, which does not depend on it.
int64_t the_epoch_ms() {
  hal::IClock* clock = hal::platform().clock();
  return (clock != nullptr) ? clock->epoch_ms() : 0;
}

int64_t the_mono_ms() {
  hal::IClock* clock = hal::platform().clock();
  return (clock != nullptr) ? clock->monotonic_ms() : static_cast<int64_t>(pal::system().millis());
}

// **A wait with the doors of the hardware**, which is the heart of the model. `deadline_ms` is in the clock that `by_epoch` says: the wall
// clock for a way down (`at_epoch_ms`) and the monotonic one for a nap, which does not know what time it is.
WakeBy wait_until(int64_t deadline_ms, bool by_epoch, bool the_glass_is_a_door) {
  g_sleep_turns = 0;
  // The marks of what can wake it: a key that was already pressed before falling asleep does not count, and a finger that was there neither.
  const uint32_t keys_before = key_presses();
  // **The panel is only there if this run has one** (0.190.66): `touch_panel()` builds the chip and says its register line, so
  // a board without touch cannot be asked for it to know whether a finger has woken it (docs/50, docs/85).
  Gt911Panel* panel = (model().touch && options().touch) ? touch_panel() : nullptr;
  const uint32_t glass_before = (panel != nullptr) ? panel->contacts() : 0;
  // **With no door and no window nothing can be done**: there is no hour and nobody to press anything, and waiting would hang the
  // run. It is said and whoever asked goes on their way (docs/85).
  if (deadline_ms <= 0 && !gui_showing()) return WakeBy::kNothing;

  for (;;) {
    // The window is looked at first: a click is a pressed key and a closed window is the end of the run.
    gui_pump();
    if (gui_close_requested()) return WakeBy::kClosing;
    // **The RESET is not a door of the sleep, it is the pin that stops the chip** (0.192.7): what comes next is not the waking but a
    // start, and that is why the answer says so before anything about the clock —the hour that was expected no longer plays any part— (docs/50).
    if (take_reset()) return WakeBy::kReset;
    if (key_presses() != keys_before) return WakeBy::kKey;
    if (the_glass_is_a_door && panel != nullptr && panel->contacts() != glass_before) return WakeBy::kGlass;
    if (deadline_ms > 0) {
      const int64_t now = by_epoch ? the_epoch_ms() : the_mono_ms();
      if (now >= deadline_ms) return WakeBy::kTimer;
      // **And an hour that never arrives because the clock does not know it**: a board with no epoch that sleeps until an hour has no
      // timer to bring it back, and what would be left is a hung process. It is treated as what it is, a wait with no door.
      if (by_epoch && now <= 0 && !gui_showing()) return WakeBy::kNothing;
    }
    // A millisecond per turn: fine enough that a click is not noticed, thick enough that the PC does not turn on empty.
    ++g_sleep_turns;
    pal::delay_us(1000);
  }
}

}  // namespace

WakeBy wait_while_asleep(int64_t at_epoch_ms, int32_t wake_early_ms, bool the_glass_is_a_door) {
  int64_t deadline = at_epoch_ms;
  // **The current that comes back early** (`--wake-early`): the board does not reach the hour it was given, and the reason is the cable
  // and not the timer. It is the same option as the skip model, here with the chip really asleep (docs/85).
  if (deadline > 0 && wake_early_ms > 0 && deadline - wake_early_ms > 0) {
    const WakeBy why = wait_until(deadline - wake_early_ms, /*by_epoch=*/true, the_glass_is_a_door);
    return (why == WakeBy::kTimer) ? WakeBy::kSupply : why;
  }
  return wait_until(deadline, /*by_epoch=*/true, the_glass_is_a_door);
}

WakeBy wait_for_ms(int32_t ms, bool the_glass_is_a_door) {
  if (ms <= 0) return WakeBy::kNothing;
  return wait_until(the_mono_ms() + ms, /*by_epoch=*/false, the_glass_is_a_door);
}

uint32_t sleep_turns() { return g_sleep_turns; }

void note_the_reset(hal::ResetCause cause) { g_reset = cause; }

hal::ResetCause the_reset() { return g_reset; }

void note_the_restart() { g_a_restart_is_due = true; }

// **And the question that empties the mark**, which the kernel makes from the path of the way down (`IPower::take_the_restart`).
bool take_the_restart() {
  const bool due = g_a_restart_is_due;
  g_a_restart_is_due = false;
  return due;
}

}  // namespace emu
