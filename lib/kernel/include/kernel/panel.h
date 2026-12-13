// The panel of the system: the card that hangs from the bar (0.179.22, docs/30).
//
// **The bar is the handle.** A finger that lands on the strip of the system and comes down pulls out a card of the
// system's own, and the page under it does not hear the hand: the app never learns that the panel exists, so an app
// written before the panel did keeps working the same —and one that draws `du` over the rows of the bar would paint
// over the card if it heard the finger and repainted— (docs/30, docs/50).
//
// **It is empty on purpose.** What goes in it —the radio, the powers, the settings— comes later, and a panel that
// starts with its contents is a panel whose shape was chosen by the first thing that went in. What it has today is
// paper, the line that closes it and the handle of the top, which is enough to see that it opened.
//
// **The ink is the system's ink**: white paper, two rows of black under the card and the same handle the strip of the
// bar suggests, in `gc16` and only when it opens and closes —a panel is two paints and not an animation, because an
// e-ink glass has no animation to give— (docs/50, docs/92).
#ifndef LUNOK_KERNEL_PANEL_H
#define LUNOK_KERNEL_PANEL_H

#include <stdint.h>

namespace kernel {
namespace panel {

// Forgets everything a boot of before left: the panel is closed, no card is on the glass and the page is nobody's
// hostage (docs/30).
void boot();

// Whether the card is out. An app does not read this; the system does, and the panel that grew contents would say it
// with a call of its own (docs/30).
bool open();

// How many rows the card takes under the bar: **the rows its keys need and no more** (0.192.25, the owner: *«Now the panels are very big for the
// content they have, no?»*). The third of the glass that had been its shape since 0.179.22 was the size of a three-row card; with two, what
// rules is the content, and the third only comes back in a glass lower than the keys (docs/30, docs/92).
uint16_t height();

// **The four keys that navigate are on the bottom card** (0.192.24, the owner: *«All the row buttons of Settings have to go down:
// Settings, Home, Close and Back on the bottom system panel»*): the settings gear, the house, the cross of the exit path and the arrow
// of a page back are painted by `panel_low`, and **what they know and what they do is still from here**, because the questions —which apps there
// are on the disk, which page can be left, how many views the app has— are answered by this module with the portal and the shell, and two cards cannot
// have two ideas of the same key (docs/30, docs/45).
enum class PageKey : uint8_t { kSettings = 0, kHome = 1, kClose = 2, kBack = 3 };

// If the key is there: the cross over a launcher, the arrow in a single view, the house over the home and the gear with no app are not painted.
bool a_page_key_is_there(PageKey which);

// **Where each key is, in the frame of the view** (0.200.15): the card is painted on the glass and not with a page of controls, so a finger
// that wants to press it has to know where it is —and a case of the suite cannot write it by hand, which is how the six that were there grew old—.
// `key_box_of` counts the seven at the top in the order in which they are drawn (`poweroff`, `sleep`, `reboot`, `lock`, `bluetooth`, `wifi`, `gps`) and
// `page_key_box` the four at the bottom, which are those of `PageKey`. The answer is false if the key is not there on this page (docs/30, docs/85).
bool key_box_of(uint8_t key, int16_t& x, int16_t& y, uint16_t& w, uint16_t& h);
bool page_key_box(PageKey which, int16_t& x, int16_t& y, uint16_t& w, uint16_t& h);

// And what it does, with whichever card outside closed and the page returned or asked for.
void press_a_page_key(PageKey which);

// **The disk, asked once for each opening**: the bottom card has to know which `cfg` apps are there before painting the
// gear or the house, and the answer is the same as the one from above (docs/30, docs/40).
void look_at_what_is_there();

// **The hand of the panel**, asked in every turn before the app's: a drag that comes down from the bar opens the card,
// **a tap outside the card** puts it away, and while the card is out the gestures the panel did not take are nobody's
// (docs/30).
//
// **And it is the only way out** (0.179.42): the card used to go with a drag up as well, and with a tap anywhere, and the
// owner took both away —*«Nobody must be able to close the panel except the user, tapping outside the unfolded zone. It is left
// as it was and the execution of the lua app is resumed»*—. A drag up is the scroll of the page under it, and the rows of the
// card are the card's. **The app does not run while the card is out** (`kernel.cpp` skips its turn), which is what makes the
// card unclosable by anything but a person.
void poll();

}  // namespace panel
}  // namespace kernel

#endif  // LUNOK_KERNEL_PANEL_H
