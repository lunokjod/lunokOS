// **The accessibility service of the phone** (26/12/2026, the owner: *«pots implementar AccessibilityService.takeScreenshot()
// accesible a Lua ?»*).
//
// The board that is a phone is the only one of this system with an accessibility service, and the device is the HAL's:
// here is only what Lua sees of it —a table `access` that does not exist on a board that has none— and the file the
// picture of the screen is written into, because a screen of a phone is more memory than this board has (docs/30,
// docs/50, docs/75).
#ifndef LUNOK_KERNEL_ACCESSIBILITY_H
#define LUNOK_KERNEL_ACCESSIBILITY_H

#include <stddef.h>
#include <stdint.h>

#include "hal/hal.h"

namespace kernel {
namespace accessibility {

// Installs what Lua may ask for and answers whether this board has the service at all.
bool boot(hal::IPlatform& platform);

bool available();

}  // namespace accessibility
}  // namespace kernel

#endif  // LUNOK_KERNEL_ACCESSIBILITY_H
