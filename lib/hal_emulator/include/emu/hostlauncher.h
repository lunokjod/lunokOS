// **The launcher of the phone this emulator runs on** (26/12/2026, the owner: *«add a HOME intent to the android
// board. To be able to act as a launcher, list apps, run them...»*).
//
// The Android band reads the apps with its `PackageManager` (`HostLauncher.java`) and hands the answers through the
// bridge of this header. What the emulator has when there is no phone —the runs of a desk and the tests— is a list of
// its own that the bridge replaces, so the same code of the kernel is proved without Android (docs/50, docs/85).
#ifndef LUNOK_EMU_HOSTLAUNCHER_H
#define LUNOK_EMU_HOSTLAUNCHER_H

#include <stdint.h>

#include "hal/launcher.h"

namespace emu {

// **What the phone does**: six answers, each one a call into Java. A field that is null answers «this run has no
// phone» and the emulator falls back to the list of a test (docs/85).
struct LauncherBridge {
  int (*list)(hal::LauncherApp* out, int cap);
  int (*icon)(const char* id, uint8_t* out, int cap);
  bool (*launch)(const char* id);
  bool (*is_home)();
  bool (*home)();
  bool (*ask_home)();
};

void set_launcher_bridge(const LauncherBridge& bridge);

// **The phone a test pretends to have**: the apps it would list, whether this app is its home screen, and what was
// launched last —so a case says «the door ran that package» and not only «the door said yes»— (docs/85).
void set_launcher_apps(const char* const* ids, const char* const* labels, int count);
// **And the picture of one of those apps**: the bytes of a PNG, which is what the phone's own band writes (docs/85).
void set_launcher_icon(const char* id, const uint8_t* png, int len);
void set_launcher_is_home(bool on);
const char* last_launched_app();
void forget_launcher();

// The device of this run, or nullptr when the model is not a phone (docs/50).
hal::ILauncher* emu_launcher();

}  // namespace emu

#endif  // LUNOK_EMU_HOSTLAUNCHER_H
