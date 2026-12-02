// **On pot viure la pila d'una tasca** (0.200.35): aquesta placa té PSRAM i val la pena treure'n les piles de tasca —no són codi ni res
// que un perifèric llegeixi per DMA—, però **no tots els xips ho permeten**.
//
// El que diu la IDF, al seu propi `Kconfig.spiram`:
//
//   - a l'**ESP32-S3** (i S2) `CONFIG_SPIRAM_ALLOW_STACK_EXTERNAL_MEMORY` val **`y`** de sèrie: la memòria externa es pot donar a
//     `xTaskCreateStatic`;
//   - a l'**ESP32** val **`n`** de sèrie, i el text que ho explica és aquest: *«some bits of the ESP32 code environment cannot be recompiled
//     with the cache workaround, normally tasks cannot be safely run with their stack residing in external memory»*.
//
// I `xTaskCreateStaticPinnedToCore` no ho ignora: comprova la pila amb `xPortcheckValidStackMem` i, si el símbol no hi és, exigeix que
// sigui **interna** (`esp_ptr_internal`) o crida `abort()`. Demanar `MALLOC_CAP_SPIRAM` en una placa on no es pot és, doncs, una placa que
// no arrenca: això és el que es va veure a la Paper —
//
//     assert failed: xTaskCreateStaticPinnedToCore tasks.c:755 (xPortcheckValidStackMem(puxStackBuffer))
//
// amb `pal_tx` a la traça, que és la primera tasca que aquesta casa demana (docs/50, docs/75).
#ifndef LUNOK_ESP32_STACK_H
#define LUNOK_ESP32_STACK_H

#include "sdkconfig.h"

namespace hal {

// True when this build's chip lets a task run from the extra memory. **Es pregunta amb el mateix símbol que mira la IDF** i no amb el nom
// del xip, perquè el que mana és la configuració del build i no la família del processador (docs/45, docs/50).
constexpr bool the_stack_can_be_in_the_extra() {
#if defined(CONFIG_SPIRAM_ALLOW_STACK_EXTERNAL_MEMORY)
  return true;
#else
  return false;
#endif
}

}  // namespace hal

#endif  // LUNOK_ESP32_STACK_H
