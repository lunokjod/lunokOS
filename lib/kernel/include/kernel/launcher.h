// **The phone as a launcher in the kernel** (26/12/2026, the owner: *«add a HOME intent to the android board. To be able
// to act as a launcher, list apps, run them...»*).
//
// The device is the HAL's (`hal::ILauncher`): the apps of the phone, the door to start one and its home screen. Here is
// only what Lua sees, a table `launcher` that does not exist on a board that is not a phone (docs/30, docs/50, docs/85).
#ifndef LUNOK_KERNEL_LAUNCHER_H
#define LUNOK_KERNEL_LAUNCHER_H

#include "hal/hal.h"

namespace kernel {
namespace launcher {

bool boot(hal::IPlatform& platform);
bool available();

}  // namespace launcher
}  // namespace kernel

#endif  // LUNOK_KERNEL_LAUNCHER_H
