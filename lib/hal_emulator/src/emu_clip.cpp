// The clipboard of the phone (26/12/2026): the words answered by the bridge of `emu/hostclip.h` when the run is a phone
// and the words of a test when it is not (docs/50, docs/85).
#include "emu/hostclip.h"

#include <string.h>

#include "emu/model.h"

namespace emu {
namespace {

// **The words of a test**: a paragraph is what a box of this system takes, and the ceiling is what the caller gave.
const uint32_t kFakeCap = 1024;

ClipBridge g_bridge = {};
char g_words[kFakeCap] = {0};

class TheClipboard : public hal::IClipboard {
 public:
  uint32_t text(char* out, uint32_t cap) override {
    if (out == nullptr || cap == 0) return 0;
    out[0] = '\0';
    if (g_bridge.text != nullptr) {
      const uint32_t gave = g_bridge.text(out, cap);
      return (gave < cap) ? gave : (cap - 1);
    }
    const size_t len = strlen(g_words);
    if (len == 0) return 0;
    const uint32_t keep = (len < cap - 1) ? static_cast<uint32_t>(len) : (cap - 1);
    memcpy(out, g_words, keep);
    out[keep] = '\0';
    return keep;
  }
};

}  // namespace

void set_clip_bridge(const ClipBridge& bridge) { g_bridge = bridge; }

void set_clipboard_text(const char* words) {
  g_words[0] = '\0';
  if (words == nullptr) return;
  const size_t len = strlen(words);
  const size_t keep = (len < kFakeCap - 1) ? len : (kFakeCap - 1);
  memcpy(g_words, words, keep);
  g_words[keep] = '\0';
}

void forget_clipboard() {
  g_words[0] = '\0';
  g_bridge = ClipBridge{};
}

hal::IClipboard* emu_clipboard() {
  // **Only the model that is a phone has a clipboard**: the rest of the boards of this emulator have none, and a board
  // with no clipboard says so with `nullptr` and not with an empty one (docs/50, docs/85).
  if (!model_is("android-device")) return nullptr;
  static TheClipboard the_one;
  return &the_one;
}

}  // namespace emu
