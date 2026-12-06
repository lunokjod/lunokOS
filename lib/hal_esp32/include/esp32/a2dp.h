#ifndef LUNOK_HAL_ESP32_A2DP_H
#define LUNOK_HAL_ESP32_A2DP_H

#include "hal/hal.h"

namespace hal {

// **La ràdio que envia so d'aquest xip** (0.200.75): Bluedroid amb Classic i A2DP, o sigui una altra pila que el NimBLE del
// teclat. El que torna és un objecte que diu que no quan aquest build no la porta —i totes les bandes excepte l'ATOM Lite amb
// Bluedroid no la porten—, que és la regla de la casa per a una ràdio opcional (docs/50, docs/80).
IA2dp* esp32_a2dp();

}  // namespace hal

#endif  // LUNOK_HAL_ESP32_A2DP_H
