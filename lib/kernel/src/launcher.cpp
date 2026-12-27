// **The launcher of the phone in the kernel** (26/12/2026): the door Lua is given to the device of the HAL. A board that
// is not a phone has no device, the ops stay empty and `launcher` does not exist in the machine (docs/30, docs/50).
#include "kernel/launcher.h"

#include "kernel/meter.h"
#include "luabind/luabind.h"

namespace kernel {
namespace launcher {
namespace {

hal::ILauncher* g_launcher = nullptr;

bool caps(hal::LauncherCaps& out) {
  if (g_launcher == nullptr) return false;
  out = g_launcher->caps();
  return true;
}

int list(hal::LauncherApp* out, int cap) {
  if (g_launcher == nullptr) return 0;
  // **The apps of the phone are asked to Java** (26/12/2026): the list and the door to start one are the two calls that
  // cost, and they are measured like the two of the sky (docs/30, docs/85).
  meter::Scope scope(meter::kLauncherList);
  return g_launcher->list(out, cap);
}

int icon(const char* id, uint8_t* out, int cap) {
  if (g_launcher == nullptr || id == nullptr || id[0] == '\0') return 0;
  meter::Scope scope(meter::kLauncherIcon);
  return g_launcher->icon(id, out, cap);
}

bool launch(const char* id) {
  if (g_launcher == nullptr) return false;
  meter::Scope scope(meter::kLauncherRun);
  return g_launcher->launch(id);
}

bool home() {
  if (g_launcher == nullptr) return false;
  return g_launcher->home();
}

bool ask_home() {
  if (g_launcher == nullptr) return false;
  return g_launcher->ask_home();
}

const char* last_error() { return (g_launcher != nullptr) ? g_launcher->last_error() : ""; }

}  // namespace

bool boot(hal::IPlatform& platform) {
  g_launcher = platform.launcher();
  luabind::LauncherOps ops = {};
  if (g_launcher != nullptr) {
    ops.available = &available;
    ops.caps = &caps;
    ops.list = &list;
    ops.icon = &icon;
    ops.launch = &launch;
    ops.home = &home;
    ops.ask_home = &ask_home;
    ops.last_error = &last_error;
  }
  luabind::set_launcher_ops(ops);
  return g_launcher != nullptr;
}

bool available() { return g_launcher != nullptr; }

}  // namespace launcher
}  // namespace kernel
