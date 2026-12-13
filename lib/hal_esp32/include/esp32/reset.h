// **Why the chip has restarted** (0.190.68), which only it knows and which no board can guess
// with a saved mark.
//
// An ESP32 boots in very different ways and not all of them mean the same thing: the current that
// arrives for the first time, the wake from a deep sleep, a restart asked for by the system, a
// panic, a voltage drop. `esp_reset_reason()` answers it and the firmware should not have
// to guess it: what comes out of it is what makes a boot nameable (docs/50,
// docs/60, docs/85).
#ifndef LUNOK_ESP32_RESET_H
#define LUNOK_ESP32_RESET_H

#include "hal/hal.h"

namespace hal {

// The chip's own answer, said in the words of the HAL. It is safe to ask at any point of the
// boot: the reason is read from a register the boot does not touch.
ResetCause esp32_reset_cause();

}  // namespace hal

#endif  // LUNOK_ESP32_RESET_H
