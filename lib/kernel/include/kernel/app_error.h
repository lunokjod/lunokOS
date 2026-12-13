// **The page of an app that has died** (0.189.162, the owner: *«If an app crashes, at least let me know why, with the screen and
// the fingers. A modal with the error message? I want details of why an app crashes»*).
//
// Until now, an app that broke left its error **in the log and on the console**, and what a person saw on the glass
// was the page underneath, as if nothing had happened: the letters of the why were there, but a cable was needed to read them. This
// file is what puts it on the glass: the whole glass washed, the app's name, the message, the trace of the calls and a line
// that says how to go on. **And it waits for the finger or a key** —or the seconds the page waits on its own— because an error page
// that leaves before anybody reads it is a page that explains nothing (docs/30, docs/50).
#ifndef LUNOK_KERNEL_APP_ERROR_H
#define LUNOK_KERNEL_APP_ERROR_H

#include <stdint.h>

namespace hal {
class ISurface;
}  // namespace hal

namespace kernel {
namespace app_error {

// **What is shown**, with the app that crashed and the text the interpreter has left: the message and the trace, with the line
// breaks it has. It does nothing on a board without a glass. **It does not return until the page's button is pressed** (0.190.1, the owner: *«the
// modal ... has to have a "Dismiss" button and until it is pressed you do not leave the app»*): the finger that made it crash and a tap
// anywhere else on the glass do not count, and a board without a finger leaves with a key, which is the only door it has left (docs/30).
void show(const char* id, const char* text);

// **The page's button**: where it is **on the glass** of this size, and **if a gesture is the answer** —a tap or a long press on
// the button, and nothing else: not a tap on the message, not a drag, not a tap on the bar of the system—. The point it is asked
// about is a point of the **glass**: the fingers of the kernel come in the frame of the view and the page turns them with
// `touch::on_the_glass` before asking (0.190.4, docs/30). They are the two questions the wait asks
// and the two that a case can ask without touching anything (docs/30, docs/80).
struct Button {
  uint16_t x = 0;
  uint16_t y = 0;
  uint16_t w = 0;
  uint16_t h = 0;
};
Button dismiss_button(uint16_t width, uint16_t height);
bool it_is_an_answer(uint16_t width, uint16_t height, const char* kind, int32_t x, int32_t y);

// **The button, painted as the button it is** (0.190.4, the owner: *«The dismiss button is not a button, it is a drawing, WHY?»*). The page paints its
// button with the system's own rule and not with a rectangle: the box is the shadow, the face is lifted off the bottom of it, and a
// finger on the face sinks it and **turns it over** —ink face, paper word—, which is what every key of this panel does (docs/30,
// docs/50, docs/90). **It is not a `ui.button`** because a control of those is an app's: it lives in a slot of the app's canvas, it is
// drawn by its `ui.present` and it answers with its `on_click`, and this page exists precisely because the app is no longer there (docs/30,
// docs/90). What can be asked, and it is what this function does, is that it **looks and behaves** like a system button.
//
// It paints **only inside the button's frame**, so what changes is its box and nothing else: that way a press costs one `flush`
// the size of the key and not a whole page. The suite's case calls it twice —lifted and pressed— and looks at the ink of the
// face, which is what a person sees (docs/80).
void paint_the_button(hal::ISurface& surface, Button button, bool pressed, uint8_t scale);

// **How long the page waits, and zero means for ever** (0.190.1): the page of an error is for the person in front of it and it
// waits as long as it takes to read it —a crash page that closes itself is a page that hides the reason—, so the system's own number
// is **no limit**. A case of the suite that runs a page nobody is going to touch sets a short one and puts it back with zero
// (docs/80, docs/85).
void set_wait_ms(int64_t ms);

}  // namespace app_error
}  // namespace kernel

#endif  // LUNOK_KERNEL_APP_ERROR_H
