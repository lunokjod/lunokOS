// **The clipboard of the phone this emulator runs on** (26/12/2026, the owner: *«La placa android disposa del portapers
// d'android (has d'implementar poder rebre cadenes de text del portapers d'android al buffer que tingui cursor de
// lunokOS ("pegar" de tota la vida) … Aixó només ha d'estar actiu a la compilació d'android»*).
//
// The Android band holds the clipboard of the phone (`HostClipboard.java`, a `ClipboardManager`) and hands the words over
// here. What the emulator keeps is **the words of a test** so that the same code of the kernel and of the UI is proved
// on a desk without a phone, as the picture of the accessibility service is (docs/50, docs/85).
#ifndef LUNOK_EMU_HOSTCLIP_H
#define LUNOK_EMU_HOSTCLIP_H

#include <stdint.h>

#include "hal/clipboard.h"

namespace emu {

// **What the phone does**: one call into Java that answers the words of its clipboard —cut at the ceiling of the
// caller— or zero when there are none. A field that is null answers «this run has no phone» and the emulator falls back
// to what a test gave it (docs/85).
struct ClipBridge {
  uint32_t (*text)(char* out, uint32_t cap);
};

void set_clip_bridge(const ClipBridge& bridge);

// **The clipboard of a test**: the words a long press on a box of text will paste. An empty string leaves the clipboard
// empty, which is what a real run of the PC has (docs/85).
void set_clipboard_text(const char* words);
void forget_clipboard();

// The clipboard of this run, or nullptr when the model is not a phone (docs/50).
hal::IClipboard* emu_clipboard();

}  // namespace emu

#endif  // LUNOK_EMU_HOSTCLIP_H
