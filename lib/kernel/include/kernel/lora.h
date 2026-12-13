// **The kernel's LoRa service** (0.192.49): what an app can ask of the radio that only listens, and what the
// system gives it. It is thin on purpose —the chip is the HAL's and the policy of what is looked at is the page's— and it has two jobs
// that are not the driver's: **counting what it costs** and **not leaving the radio on when the app that turned it on is no longer there**
// (docs/30, docs/50).
#ifndef LUNOK_KERNEL_LORA_H
#define LUNOK_KERNEL_LORA_H

#include <stdint.h>

#include "hal/hal.h"

namespace kernel {
namespace lora {

// Installs what Lua may ask for. False on a board with no radio, and then every `lora.*` answers `E_UNSUPPORTED` instead
// of pretending (docs/30).
bool boot(hal::IPlatform& platform);

// Wether this board has one at all.
bool available();

// **The rest when the app that started it is no longer there** (0.192.49): the chip in receive draws milliamps, and an app that crashes
// leaves the interpreter with nobody to put it back to sleep. The kernel's turn looks at it and puts it to rest, and says so once
// in the log so that a radio turned on by a dead app is something that can be found (docs/30, docs/50).
void poll();

// The three doors the interpreter uses, with their meter.
bool begin();
bool set_frequency(uint32_t hz);
uint32_t frequency();
bool set_reception(const hal::LoraConfig& config);
bool listen(uint32_t timeout_ms);
bool sniff();
int32_t rssi_dbm10();
bool poll_packet(hal::LoraPacket& packet);
bool idle();
bool sleep();
bool caps(hal::LoraCaps& out);
const char* last_error();

}  // namespace lora
}  // namespace kernel

#endif  // LUNOK_KERNEL_LORA_H
