// **The clipboard of the phone** (26/12/2026, the owner: *«La placa android disposa del portapers d'android (has
// d'implementar poder rebre cadenes de text del portapers d'android al buffer que tingui cursor de lunokOS ("pegar" de
// tota la vida). Una polsació llarga a una caixa de text enganxa el portapers a la posició del cursor. Aixó només ha
// d'estar actiu a la compilació d'android»*).
//
// The only board of this system with a clipboard is the one that is a phone: Android keeps the text the person copied
// in a `ClipboardManager`, and since Android 10 an app may read it only while it is in front — which is exactly when a
// finger is on its page (docs/50, docs/85).
//
// **The text is handed over as it is, cut at the ceiling of the caller**: a clipboard of a phone holds a whole page, and
// a box of text of this system is not that big. A board that is not a phone answers zero bytes and never has the
// capability `kCapClipboard` (docs/30, docs/50, docs/85).
#ifndef LUNOK_HAL_CLIPBOARD_H
#define LUNOK_HAL_CLIPBOARD_H

#include <stdint.h>

namespace hal {

class IClipboard {
 public:
  virtual ~IClipboard() {}
  // **The words of the clipboard**, written into `out` as a C string —NUL at the end— and cut at `cap - 1` bytes; the
  // answer is how many bytes were written, and zero when there is nothing copied or the phone does not give it
  // (docs/50, docs/85).
  virtual uint32_t text(char* out, uint32_t cap) = 0;
};

}  // namespace hal

#endif  // LUNOK_HAL_CLIPBOARD_H
