// **The back of the system as the phone asks it** (docs/85).
//
// The gesture of Android is not a key of the board: it means the same as the key under the glass of
// the T5S3 —one page back, and the app away when it is the only page—, which is the system's
// `shell::leave_one_page` and not a key an app hears (docs/30, docs/85). The Java side of the app
// hands it over here and the host acts on it between two turns of the kernel.
#ifndef LUNOK_EMU_HOSTBACK_H
#define LUNOK_EMU_HOSTBACK_H

namespace emu {

// The person swiped back on the phone (the door of `MainActivity.onBackPressed`).
void ask_the_back();

// True once when the back is still owed, and it is consumed with the answer: a gesture is one back.
bool the_back_was_asked();

}  // namespace emu

#endif  // LUNOK_EMU_HOSTBACK_H
