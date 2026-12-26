// **A picture on the glass at the moments of the system**: the boot, the way down, the charge.
//
// This is the one thing of the system that paints the panel **outside a page**: it writes on the surface
// of the board (`hal::ISurface`) and not on the canvas an app draws on, because the moments it exists
// for are the ones where no app is in front — a board that is coming up has no shell yet, and one that
// is going down has just closed its app— (docs/30, docs/50).
//
// **Two calls and one rule**: the panel is washed **whole** —one `gc16` of the entire glass, so the
// ghost of what was there is gone and not only the rectangle of the picture— and the image sits **in the
// middle**, at its own size and never scaled: an image bigger than the glass is cut at its borders, and
// one that fits is left whole. A moment whose picture is not on the disk paints nothing and says why,
// because a system that paints a guess over a broken file is a system that hides a broken file
// (docs/30, docs/50, docs/92).
//
// **What a moment looks for**, in this order, with the extensions the decoder reads:
//   `/res/splash/<word>.png` (and `.bmp`, `.jpg`)   the picture of that moment
//   `/res/splash.png` (and `.bmp`, `.jpg`)           the picture of every moment
// An image is passed by path with `show(path)`, which is what an app or a command uses.
#ifndef LUNOK_KERNEL_SPLASH_H
#define LUNOK_KERNEL_SPLASH_H

#include <stddef.h>
#include <stdint.h>

#include "hal/hal.h"

namespace kernel {
namespace splash {

// **The moments this system has a picture for.** The word of each one is what names its file, and the
// list is the one place a moment is added: a picture called `charging.png` is the charging moment of a
// build that knows the word, and a file of a word nobody knows is a file nothing looks for (docs/30).
//
// **The words are the ones a person types** (0.114.0): `boot`, `poweroff`, `reboot`, `charging`, `sleep`, `lowbatt` and
// `oops`, which are the ones of the command and the ones a manifest may name. **`boot-alt` is gone**
// (0.178.5, the owner: *«boot-alt.png and boot.png must not be in the boot list»*): the boot is not
// one drawing but the drawings the disk carries —`boot-2.bmp`, `boot-3.bmp`, `boot-5.bmp`— and one of
// them is drawn at every switch-on (`picture_of`), so a second word for a second logo is a switch of the
// paint that the pictures themselves already make.
enum Kind : uint8_t {
  kNone = 0,
  kBoot,       // coming up, before the first page: one of the boot drawings of the disk
  kPowerOff,   // going down: a deep sleep, the power off, the board that stops
  kReboot,     // the board is being restarted under a person's hand
  kCharging,   // on the cable, waiting
  kSleep,      // a light sleep, where the board keeps what it has
  // **The battery that has run out** (0.183.0): the picture of a board that has almost nothing left —it is the boot's when
  // the cell is under the mark, and the way down's when the battery is the reason— so a person finds `lowbatt` instead of
  // a board that went dark on its own (docs/50).
  kLowBattery,
  // **The system that cannot give any page** (0.183.0): the face of a board whose own home app did not come up. It is the
  // one error this system can show and go on living with —a panic cannot be painted, the chip that panics is not driving
  // the glass— and it is a picture and not a frozen logo (docs/50).
  kOops,
};

// The word of a moment, or "" for one that is not one.
const char* word(Kind kind);
// The moment a word names, or `kNone`.
Kind kind_of(const char* word);
// **Every moment, in the order above**, for a listing or a command that offers them all.
uint8_t count();
Kind at(uint8_t index);

// Where the picture of a moment is, if the disk carries one: the file of the moment first and the one
// of every moment after it. False is "this build has no picture for that", which is not an error.
bool path_of(Kind kind, char* out, size_t cap);
// **Which picture of a moment would be drawn**: a moment may carry several —`boot-2.bmp`, `boot-3.bmp`— and then one
// of them is picked at random, so that the picture of the boot is not the same on every switch-on. `path_of` is the
// plain name and this is the one `show` asks for; with no drawings of its own it answers what `path_of` answers.
bool picture_of(Kind kind, char* out, size_t cap);
// Whether there is a glass to paint on and a picture for that moment.
bool available(Kind kind);

// **The picture of a moment on the glass**, washed whole first. False when there is no glass, no
// picture, or the file cannot be read, and then the glass is left as it was.
bool show(Kind kind);
// The same, for a picture the caller names.
bool show(const char* path);
// **Gives the glass back**: paper, washed whole and **in `gc16`**, and no picture of any moment.
//
// **And `gc16` is not a taste: it is the rule** (0.192.1, the owner: *«every splash must do a full clean of the paper»*). Until today `hide()` did
// a `gld16` —which 0.190.42 chose because what was being erased was a picture and the flicker was not wanted—, and over dark ink a
// `gld16` leaves a ghost: what is seen is the sleep picture or the previous page half erased. A splash that does not leave the paper clean
// is not a splash, so **all the doors of this file ask for sixteen levels of the whole glass** (docs/30, docs/50).
bool hide();
// **The whole glass, to paper, and always with sixteen levels** (0.191.8, the owner: *«on returning from deepsleep it must clean the screen thoroughly»*): the
// same pass as `hide()` —the whole panel, not the view—. It no longer has a mode: the only one that called it with a `gld16` was `hide()`, and the rule of this
// file is a single one, so a door that only knows how to say one thing must not ask it (0.192.1, docs/30, docs/50).
bool wash();
// **Waits until the ink of the last picture is over** (0.165.1): `show` waits for the ink that was moving **before** its
// picture and then asks for a `gc16` of the whole glass, which is half a second of ink — and a caller that cuts the power
// or restarts the board in the middle of it shows the page of before and not the picture. A restart, a power-off and a
// deep sleep ask this **before they go**. True when the glass says the ink is over, false when there is no glass or the
// ceiling of the wait ran out, because a panel that never answers must not keep a board from restarting (docs/50).
bool wait();
// **A picture on the glass is the glass's and not the page's** (26/12/2026, the owner: *«the splash screens have to eat the touch
// events while they are visible: the charging one sends the taps to the app and things get touched without meaning to. Make it
// not pass events until it is closed with a tap or the timeout returns the view to the app»*): while a picture that `show()` put
// on the glass has not been covered by the page, a contact is nobody's — no tap and no gesture reaches the app under it — and the
// finger that lifts is the one that sends the picture away (docs/30, docs/50).
bool holding();
// **The picture of the app that is starting** (26/12/2026): the one of its manifest, which the kernel puts on the glass before
// the app's first line. While it is there the fingers are nobody's — a tap on a splash is not a tap on the page it is hiding —
// until the page of the app goes up whole. **A picture an app paints for itself is not this**: the `splash` app shows a moment and
// waits for the tap that gives the page back (docs/30, docs/50).
bool show_before_the_app(const char* path);
// **And the picture the page does not take away**: the moment of a charge is painted over a page that is running, and it owns the
// glass until a finger sends it away or the wait is over. Then the page comes back whole, which is the debt the picture left.
bool show_holding(Kind kind);
// **How long a picture that owns the glass waits for a finger** (26/12/2026): the moment of a charge is a notice and not a page,
// so the wait is five seconds and the app is back. `set_holding_ms` is for a case of the suite that cannot wait that long (docs/80).
const int64_t kHoldingMs = 5000;
void set_holding_ms(int64_t ms);
// **Something painted the glass whole over the picture** —a page, the page of an error—: the fingers are the page's again.
void forget_the_picture();
// **The finger that closes the picture**: the contact that the picture owned ended, so the picture goes and the page comes back.
// True when there was a picture that owned the glass.
bool the_fingers_let_go();
// **The wait of a picture that owns the glass**: the kernel's turn asks it, and when the time is over the page comes back the same
// way a finger sends it away.
bool poll();
// The moment that is on the glass, or `kNone` when the last thing that happened was `hide` or a failure.
Kind showing();
// Why the last call that answered false did, in words for a log or a line of the console.
const char* last_error();

}  // namespace splash
}  // namespace kernel

#endif  // LUNOK_KERNEL_SPLASH_H
