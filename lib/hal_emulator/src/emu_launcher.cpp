// The launcher of the phone (26/12/2026): the list of its apps, the door to start one and the home screen, answered by
// the bridge of `emu/hostlauncher.h` when the run is a phone and by the list of a test when it is not (docs/50, docs/85).
#include "emu/hostlauncher.h"

#include <string.h>

#include "emu/model.h"

namespace emu {
namespace {

// **Two hundred and fifty-six**: a phone has two hundred launcher entries and a list of sixty-four was a list with a
// hundred and thirty-five apps missing and nothing that said so (26/12/2026, the owner: *«perquè no surten totes les
// apps?»*) (docs/85).
const int kMostApps = 256;
// **The picture of the phone of a test**: one at a time, because it is what a case gives and asks for, and the bytes it
// holds are the ones Android writes (docs/85).
const int kIconBytes = 32768;

LauncherBridge g_bridge = {};
char g_ids[kMostApps][64];
char g_labels[kMostApps][64];
int g_count = 0;
char g_icon_id[64] = {0};
uint8_t g_icon[kIconBytes];
int g_icon_len = 0;
bool g_is_home = false;
bool g_asked_home = false;
bool g_went_home = false;
char g_last_launched[64] = {0};

void copy_into(char* out, size_t cap, const char* text) {
  if (out == nullptr || cap == 0) return;
  if (text == nullptr) {
    out[0] = '\0';
    return;
  }
  size_t i = 0;
  for (; text[i] != '\0' && i + 1 < cap; ++i) out[i] = text[i];
  out[i] = '\0';
}

class TheLauncher : public hal::ILauncher {
 public:
  hal::LauncherCaps caps() const override {
    hal::LauncherCaps out;
    out.present = true;
    out.is_home = (g_bridge.is_home != nullptr) ? g_bridge.is_home() : g_is_home;
    if (g_bridge.list != nullptr) {
      // **The phone counts its apps** and this does not keep a copy of a list that changes under it: one call with no
      // room is the count (docs/85).
      const int n = g_bridge.list(nullptr, 0);
      out.count = (n > 0) ? static_cast<uint32_t>(n) : 0;
    } else {
      out.count = static_cast<uint32_t>(g_count);
    }
    return out;
  }

  int list(hal::LauncherApp* out, int cap) override {
    if (out == nullptr || cap <= 0) return 0;
    if (g_bridge.list != nullptr) return g_bridge.list(out, cap);
    int made = 0;
    for (int i = 0; i < g_count && made < cap; ++i) {
      copy_into(out[made].id, sizeof(out[made].id), g_ids[i]);
      copy_into(out[made].label, sizeof(out[made].label), g_labels[i]);
      ++made;
    }
    return made;
  }

  int icon(const char* id, uint8_t* out, int cap) override {
    if (id == nullptr || id[0] == '\0') return 0;
    if (g_bridge.icon != nullptr) return g_bridge.icon(id, out, cap);
    // **The phone of a test has the picture it was given**: an app without one is a cell with its first letter, which is
    // what a grid draws before the picture arrives (docs/85).
    if (strcmp(g_icon_id, id) != 0 || g_icon_len <= 0) return 0;
    if (out != nullptr && cap > 0) {
      const int keep = (g_icon_len < cap) ? g_icon_len : cap;
      memcpy(out, g_icon, static_cast<size_t>(keep));
    }
    return g_icon_len;
  }

  bool launch(const char* id) override {
    if (id == nullptr || id[0] == '\0') return false;
    copy_into(g_last_launched, sizeof(g_last_launched), id);
    if (g_bridge.launch != nullptr) return g_bridge.launch(id);
    // **The phone of a test has the apps it says**: running one that is not there is the same «no» a phone gives and
    // it is what the page has to say (docs/85).
    for (int i = 0; i < g_count; ++i) {
      if (strcmp(g_ids[i], id) == 0) return true;
    }
    return false;
  }

  bool home() override {
    g_went_home = true;
    return (g_bridge.home != nullptr) ? g_bridge.home() : true;
  }

  bool ask_home() override {
    g_asked_home = true;
    return (g_bridge.ask_home != nullptr) ? g_bridge.ask_home() : true;
  }

  const char* last_error() const override { return ""; }
};

}  // namespace

void set_launcher_bridge(const LauncherBridge& bridge) { g_bridge = bridge; }

void set_launcher_apps(const char* const* ids, const char* const* labels, int count) {
  g_count = 0;
  if (ids == nullptr || labels == nullptr || count <= 0) return;
  for (int i = 0; i < count && g_count < kMostApps; ++i) {
    copy_into(g_ids[g_count], sizeof(g_ids[g_count]), ids[i]);
    copy_into(g_labels[g_count], sizeof(g_labels[g_count]), labels[i]);
    ++g_count;
  }
}

void set_launcher_is_home(bool on) { g_is_home = on; }

void set_launcher_icon(const char* id, const uint8_t* png, int len) {
  g_icon_len = 0;
  g_icon_id[0] = '\0';
  if (id == nullptr || id[0] == '\0' || png == nullptr || len <= 0) return;
  copy_into(g_icon_id, sizeof(g_icon_id), id);
  g_icon_len = (len < kIconBytes) ? len : kIconBytes;
  memcpy(g_icon, png, static_cast<size_t>(g_icon_len));
}

const char* last_launched_app() { return g_last_launched; }

void forget_launcher() {
  g_count = 0;
  g_is_home = false;
  g_asked_home = false;
  g_went_home = false;
  g_last_launched[0] = '\0';
  g_icon_len = 0;
  g_icon_id[0] = '\0';
}

hal::ILauncher* emu_launcher() {
  if (!model_is("android-device")) return nullptr;
  static TheLauncher the_one;
  return &the_one;
}

}  // namespace emu
