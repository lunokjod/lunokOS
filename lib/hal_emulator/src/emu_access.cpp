// The accessibility service of the phone (26/12/2026): the picture of its screen, answered by the bridge of
// `emu/hostaccess.h` when the run is a phone and by the picture of a test when it is not (docs/50, docs/85).
#include "emu/hostaccess.h"

#include <stdio.h>
#include <string.h>

#include "emu/model.h"

namespace emu {
namespace {

// **The picture of the phone of a test**: a few kilobytes, which is what a case needs to see that the bytes arrive whole
// and in pieces; a screen of a real phone is a megabyte and it comes from the bridge (docs/85).
const int kFakeBytes = 65536;

AccessBridge g_bridge = {};
bool g_enabled = false;
// **Whether the service of the phone of a test is bound**: a switch that says «on» over a service that Android has not
// bound is the state a phone was found in (27/12/2026, docs/85, docs/86).
bool g_bound = true;
bool g_asked = false;
uint8_t g_png[kFakeBytes];
int g_png_len = 0;
const char* g_error = "";
// **The tree of a phone of a test** (27/12/2026): the text the service of a phone gives, and the last action the kernel
// asked for, which is what a case looks at to know that the door of the events is the phone's and not the page's.
const int kFakeTree = 4096;
char g_tree[kFakeTree];
const int kActionBytes = 96;
char g_action[kActionBytes] = {0};

class TheAccessibility : public hal::IAccessibility {
 public:
  hal::AccessibilityCaps caps() const override {
    hal::AccessibilityCaps out;
    out.present = true;
    if (g_bridge.enabled != nullptr) {
      out.enabled = g_bridge.enabled();
    } else {
      out.enabled = g_enabled;
    }
    out.bound = out.enabled && ((g_bridge.bound != nullptr) ? g_bridge.bound() : g_bound);
    if (g_bridge.can_shot != nullptr) {
      out.screenshot = g_bridge.can_shot();
    } else {
      out.screenshot = g_png_len > 0;
    }
    // **The tree is there when the service is on and the phone reads the windows**: a picture asks for `canTakeScreenshot`
    // and the tree asks for the content of the windows, which is what the service of this app declares (docs/50, docs/85).
    out.tree = out.enabled && ((g_bridge.tree != nullptr) || g_tree[0] != '\0');
    return out;
  }

  bool tree(char* out, uint32_t cap, uint32_t& wrote) override {
    wrote = 0;
    g_error = "";
    if (out == nullptr || cap == 0) {
      g_error = "there is no room for the tree of the phone";
      return false;
    }
    if (g_bridge.tree != nullptr) {
      wrote = g_bridge.tree(out, cap);
      if (wrote == 0) {
        g_error = "the phone gave no tree of its windows";
        return false;
      }
      return true;
    }
    const uint32_t bytes = static_cast<uint32_t>(strlen(g_tree));
    if (bytes == 0) {
      g_error = "the phone gave no tree of its windows";
      return false;
    }
    if (bytes > cap) {
      g_error = "the tree of the phone does not fit in the room there is";
      return false;
    }
    memcpy(out, g_tree, bytes);
    wrote = bytes;
    return true;
  }

  bool act(uint32_t id, hal::AccessAction what, const char* text) override {
    g_error = "";
    if (g_bridge.act != nullptr) return g_bridge.act(id, what, text);
    // **The action of a phone of a test is remembered and not refused**: what a case weighs is that the door of the
    // events was asked with the node the page named (docs/85).
    const char* name = "none";
    switch (what) {
      case hal::AccessAction::kClick: name = "click"; break;
      case hal::AccessAction::kLongClick: name = "long_click"; break;
      case hal::AccessAction::kSetText: name = "set_text"; break;
      case hal::AccessAction::kScrollForward: name = "scroll_forward"; break;
      case hal::AccessAction::kScrollBackward: name = "scroll_backward"; break;
      case hal::AccessAction::kFocus: name = "focus"; break;
    }
    if (text != nullptr && text[0] != '\0') {
      snprintf(g_action, sizeof(g_action), "%s %u %s", name, static_cast<unsigned>(id), text);
    } else {
      snprintf(g_action, sizeof(g_action), "%s %u", name, static_cast<unsigned>(id));
    }
    return true;
  }

  bool global(hal::AccessGlobal what) override {
    g_error = "";
    if (g_bridge.global != nullptr) return g_bridge.global(what);
    const char* name = "none";
    switch (what) {
      case hal::AccessGlobal::kBack: name = "back"; break;
      case hal::AccessGlobal::kHome: name = "home"; break;
      case hal::AccessGlobal::kRecents: name = "recents"; break;
      case hal::AccessGlobal::kNotifications: name = "notifications"; break;
    }
    snprintf(g_action, sizeof(g_action), "global %s", name);
    return true;
  }

  bool screenshot(hal::IScreenshotSink& sink) override {
    g_error = "";
    if (g_bridge.screenshot != nullptr) return g_bridge.screenshot(sink);
    if (g_png_len <= 0) {
      g_error = "the phone gave no picture of its screen";
      return false;
    }
    // **What the phone of a test has, in pieces of four kilobytes**, which is how a real one arrives (docs/85).
    const uint32_t kPiece = 4096;
    for (int at = 0; at < g_png_len; at += static_cast<int>(kPiece)) {
      const uint32_t keep =
          (static_cast<uint32_t>(g_png_len - at) < kPiece) ? static_cast<uint32_t>(g_png_len - at) : kPiece;
      if (!sink.write(g_png + at, keep)) return false;
    }
    return true;
  }

  bool ask() override {
    g_asked = true;
    return (g_bridge.ask != nullptr) ? g_bridge.ask() : true;
  }

  const char* last_error() const override { return g_error; }
};

}  // namespace

void set_access_bridge(const AccessBridge& bridge) { g_bridge = bridge; }

void set_accessibility_enabled(bool on) { g_enabled = on; }
void set_accessibility_bound(bool on) { g_bound = on; }

void set_screenshot_png(const uint8_t* png, int len) {
  g_png_len = 0;
  if (png == nullptr || len <= 0) return;
  g_png_len = (len < kFakeBytes) ? len : kFakeBytes;
  memcpy(g_png, png, static_cast<size_t>(g_png_len));
}

bool accessibility_asked() { return g_asked; }

void set_accessibility_tree(const char* text) {
  g_tree[0] = '\0';
  if (text == nullptr || text[0] == '\0') return;
  snprintf(g_tree, sizeof(g_tree), "%s", text);
}

const char* accessibility_action() { return g_action; }

void forget_accessibility() {
  g_enabled = false;
  g_bound = true;
  g_asked = false;
  g_png_len = 0;
  g_error = "";
  g_tree[0] = '\0';
  g_action[0] = '\0';
}

hal::IAccessibility* emu_accessibility() {
  // **Only the model that is a phone has this service**: the rest of the boards of this emulator are boards, and a board
  // that has no accessibility service says so with `nullptr` and not with an empty picture (docs/50, docs/85).
  if (!model_is("android-device")) return nullptr;
  static TheAccessibility the_one;
  return &the_one;
}

}  // namespace emu
