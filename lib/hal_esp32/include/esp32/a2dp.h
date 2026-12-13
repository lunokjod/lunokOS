#ifndef LUNOK_HAL_ESP32_A2DP_H
#define LUNOK_HAL_ESP32_A2DP_H

#include "hal/hal.h"

namespace hal {

// **The radio that sends sound from this chip** (0.200.75): Bluedroid with Classic and A2DP, that is, another stack than the NimBLE of the
// keyboard. What it returns is an object that says no when this build does not carry it —and every board except the ATOM Lite with
// Bluedroid does not carry it—, which is the house rule for an optional radio (docs/50, docs/80).
IA2dp* esp32_a2dp();

}  // namespace hal

#endif  // LUNOK_HAL_ESP32_A2DP_H
