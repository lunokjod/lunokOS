// **The notifications of the phone** (26/12/2026, the owner: *«the app has to read every notification; I think it was a
// NotificationListenerService, implement it in the android board»*).
//
// The board that is a phone is the only one of this system with a queue of notifications, and the device is the HAL's:
// here is only what Lua sees of it, which is a table `notif` that does not exist on a board that has none (docs/30,
// docs/50, docs/85).
#ifndef LUNOK_KERNEL_NOTIFICATIONS_H
#define LUNOK_KERNEL_NOTIFICATIONS_H

#include "hal/hal.h"

namespace kernel {
namespace notifications {

// Installs what Lua may ask for and answers whether this board has notifications at all.
bool boot(hal::IPlatform& platform);

bool available();

}  // namespace notifications
}  // namespace kernel

#endif  // LUNOK_KERNEL_NOTIFICATIONS_H
