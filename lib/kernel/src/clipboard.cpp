// **The clipboard of the phone in the kernel** (26/12/2026, the owner: *«La placa android disposa del portapers d'android
// (has d'implementar poder rebre cadenes de text del portapers d'android al buffer que tingui cursor de lunokOS ("pegar"
// de tota la vida) … Una polsació llarga a una caixa de text enganxa el portapers a la posició del cursor. Aixó només ha
// d'estar actiu a la compilació d'android»*).
//
// The device belongs to the HAL and this module is the door the UI is given. On every board that is not a phone there is
// no clipboard, the operations are left null and a long press on a box of text is the gesture it always was
// (docs/30, docs/50, docs/85).
#include "kernel/clipboard.h"

#include "luabind/luabind.h"

namespace kernel {
namespace clipboard {
namespace {

hal::IClipboard* g_clip = nullptr;

uint32_t text(char* out, uint32_t cap) {
  if (g_clip == nullptr || out == nullptr || cap == 0) return 0;
  return g_clip->text(out, cap);
}

}  // namespace

bool boot(hal::IPlatform& platform) {
  g_clip = platform.clipboard();
  luabind::ClipOps ops = {};
  if (g_clip != nullptr) ops.text = &text;
  luabind::set_clip_ops(ops);
  return g_clip != nullptr;
}

bool available() { return g_clip != nullptr; }

}  // namespace clipboard
}  // namespace kernel
