// **The clipboard of the phone in the kernel** (26/12/2026, the owner: *«La placa android disposa del portapers
// d'android (has d'implementar poder rebre cadenes de text del portapers d'android al buffer que tingui cursor de
// lunokOS ("pegar" de tota la vida) … Una polsació llarga a una caixa de text enganxa el portapers a la posició del
// cursor. Aixó només ha d'estar actiu a la compilació d'android»*).
//
// The device belongs to the HAL and this module is the door the UI is given: the words a person copied in the phone,
// which a long press on a box of text pastes at the caret. **There is no table in Lua for it** —an app does not read the
// clipboard of the phone, the box of text does— so the module only fills the operations of the interpreter
// (docs/30, docs/50, docs/85).
#ifndef LUNOK_KERNEL_CLIPBOARD_H
#define LUNOK_KERNEL_CLIPBOARD_H

#include "hal/hal.h"

namespace kernel {
namespace clipboard {

// Installs what the UI may ask for and answers whether this board has a clipboard at all.
bool boot(hal::IPlatform& platform);

bool available();

}  // namespace clipboard
}  // namespace kernel

#endif  // LUNOK_KERNEL_CLIPBOARD_H
