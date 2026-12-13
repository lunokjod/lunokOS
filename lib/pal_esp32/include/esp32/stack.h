// **Where a task's stack can live** (0.200.35): this board has PSRAM and it is worth taking the task stacks out of it —they are not code nor anything
// a peripheral reads by DMA—, but **not every chip allows it**.
//
// What the IDF says, in its own `Kconfig.spiram`:
//
//   - on the **ESP32-S3** (and S2) `CONFIG_SPIRAM_ALLOW_STACK_EXTERNAL_MEMORY` is **`y`** by default: the external memory can be given to
//     `xTaskCreateStatic`;
//   - on the **ESP32** it is **`n`** by default, and the text that explains it is this: *«some bits of the ESP32 code environment cannot be recompiled
//     with the cache workaround, normally tasks cannot be safely run with their stack residing in external memory»*.
//
// And `xTaskCreateStaticPinnedToCore` does not ignore it: it checks the stack with `xPortcheckValidStackMem` and, if the symbol is not there, it demands it
// be **internal** (`esp_ptr_internal`) or it calls `abort()`. Asking for `MALLOC_CAP_SPIRAM` on a board where it cannot be is, then, a board that
// does not boot: that is what was seen on the Paper —
//
//     assert failed: xTaskCreateStaticPinnedToCore tasks.c:755 (xPortcheckValidStackMem(puxStackBuffer))
//
// with `pal_tx` in the trace, which is the first task this house asks for (docs/50, docs/75).
#ifndef LUNOK_ESP32_STACK_H
#define LUNOK_ESP32_STACK_H

#include "sdkconfig.h"

namespace hal {

// True when this build's chip lets a task run from the extra memory. **It is asked with the same symbol the IDF looks at** and not with the name
// of the chip, because what rules is the build's configuration and not the processor's family (docs/45, docs/50).
constexpr bool the_stack_can_be_in_the_extra() {
#if defined(CONFIG_SPIRAM_ALLOW_STACK_EXTERNAL_MEMORY)
  return true;
#else
  return false;
#endif
}

}  // namespace hal

#endif  // LUNOK_ESP32_STACK_H
