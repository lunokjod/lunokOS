// **The accessibility service of the phone this emulator runs on** (26/12/2026, the owner: *«pots implementar
// AccessibilityService.takeScreenshot() accesible a Lua ?»*).
//
// The Android band holds an `AccessibilityService` (`HostAccessibility.java`), which is the only door Android opens to
// the screen of the whole device, and hands the picture over here. What the emulator keeps is **a picture of a test** —the
// bytes of a PNG— so the same code of the kernel is proved on a desk without a phone (docs/50, docs/85).
#ifndef LUNOK_EMU_HOSTACCESS_H
#define LUNOK_EMU_HOSTACCESS_H

#include <stdint.h>

#include "hal/accessibility.h"

namespace emu {

// **What the phone does**: three answers, each one a call into Java —whether the person turned the service on, a picture
// of the screen, and the switch of the system where it is turned on—. A field that is null answers «this run has no
// phone» and the emulator falls back to what a test gave it (docs/85).
struct AccessBridge {
  bool (*enabled)();
  // **Whether Android has the service bound** (27/12/2026): a switch that says «on» over a service in the list of
  // crashed ones gives nothing at all (docs/85, docs/86).
  bool (*bound)();
  bool (*can_shot)();
  bool (*screenshot)(hal::IScreenshotSink& sink);
  bool (*ask)();
  // **The tree of the window in front of the phone** (27/12/2026): the text of `hal/accessibility.h` in `out`, and how
  // many bytes, or zero when the phone gave none (docs/85).
  uint32_t (*tree)(char* out, uint32_t cap);
  // **An action on a node of that tree**, and one of the system: true when the phone took it (docs/85).
  bool (*act)(uint32_t id, hal::AccessAction what, const char* text);
  bool (*global)(hal::AccessGlobal what);
};

void set_access_bridge(const AccessBridge& bridge);

// **The phone a test pretends to have**: the service turned on, a picture of its screen and whether the switch of the
// system was opened (docs/85).
void set_accessibility_enabled(bool on);
// **Whether the phone of a test has the service bound**: the switch may be on over a service Android has not bound
// (27/12/2026, docs/85, docs/86).
void set_accessibility_bound(bool on);
void set_screenshot_png(const uint8_t* png, int len);
bool accessibility_asked();
// **And the tree of the windows of the phone of a test**, with the actions it was told to do: `accessibility_tree` is
// what `access.tree()` answered, `set_accessibility_tree` puts another one and `accessibility_action` is the last thing
// the kernel asked for —`"click 3"`, `"set_text 4 hola"`, `"global back"`, `""` when there was none— (docs/85).
void set_accessibility_tree(const char* text);
const char* accessibility_action();
void forget_accessibility();

// The device of this run, or nullptr when the model is not a phone (docs/50).
hal::IAccessibility* emu_accessibility();

}  // namespace emu

#endif  // LUNOK_EMU_HOSTACCESS_H
