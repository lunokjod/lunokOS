// **The reason of the restart, which the chip says and which is translated here** (0.190.68).
//
// `esp_reset_reason()` is a read of a register and not an opinion: it is worth asking it
// every time the firmware wants to say whether a start is the first one or a return, because the
// mark saved in the NVS can be lost —a board that runs out of current just after writing it
// would say it has slept when what has happened is that it has been unplugged— and the chip, on the other hand, does not
// lie about it (docs/50, docs/60).
#include <esp_system.h>

#include "esp32/reset.h"

namespace hal {

ResetCause esp32_reset_cause() {
  switch (esp_reset_reason()) {
    case ESP_RST_DEEPSLEEP:
      return ResetCause::kDeepSleep;
    case ESP_RST_SW:
      return ResetCause::kSoftware;
    case ESP_RST_BROWNOUT:
      return ResetCause::kBrownout;
    case ESP_RST_EXT:
      return ResetCause::kExternal;
    case ESP_RST_PANIC:
    case ESP_RST_INT_WDT:
    case ESP_RST_TASK_WDT:
    case ESP_RST_WDT:
    case ESP_RST_SDIO:
      // The panic, the watchdogs and what the chip has not been able to finish starting: none of these is
      // either a sleep or an arriving current, and all of them mean the same to whoever reads
      // the register —that the previous start could not finish.
      return ResetCause::kPanic;
    case ESP_RST_POWERON:
    case ESP_RST_UNKNOWN:
    default:
      // `ESP_RST_UNKNOWN` is what the chip says when it cannot say it, and what looks most like it
      // is the current arriving: an unknown must not be read as a sleep.
      return ResetCause::kPowerOn;
  }
}

}  // namespace hal
