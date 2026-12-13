// **The card that hangs from the bottom strip** (0.192.23, the owner: *«I want a drop-down panel on the bottom bar that unfolds
// like the top one but the other way round»*): the same card as `panel`, mirrored —it rises from the bottom strip instead of hanging from
// the bar, it is pulled up instead of down, and it goes with a drag down and a tap outside it— and, since 0.192.24, **with the four
// keys that navigate**: Settings, Home, Close and Back, which is where the owner asked for them.
//
// **Only one card can be out**: opening one with the other on top would be two cards and a page that cannot be seen. And the gesture that
// closes a card **is consumed by it**: the same drag cannot close the top one and open the bottom one, because what the person
// is saying when dragging is that the one they are looking at should go away. `kernel::poll` calls this module **before** `panel::poll`, so the
// card that is out has the first word on the gesture that closes it.
#ifndef LUNOK_KERNEL_PANEL_LOW_H
#define LUNOK_KERNEL_PANEL_LOW_H

#include <stdint.h>

namespace kernel {
namespace panel_low {

// A boot is a glass nobody has touched: the card of the run before is not on it.
void boot();

// **Where the navigate key is, in the frame of the view** (0.200.15): the four of this card are painted by it and until now nobody outside
// knew where they were —the cases of the suite wrote the numbers by hand and grew old the day the card moved—, so
// the geometry **is asked**. `which` is the order of `PageKey` (gear, house, cross, arrow) (docs/30, docs/85).
bool key_box_of(uint8_t which, int16_t& x, int16_t& y, uint16_t& w, uint16_t& h);

// Whether the card is out, which is what stops the turn of the app behind it.
bool open();

// The rows it takes from the glass, and where its first row is.
uint16_t height();
uint16_t top_row();

// **The four keys that navigate live here** (0.192.24, the owner: *«All the row buttons of Settings have to go down: Settings, Home,
// Close i Back al panell de sistema inferior»*): the gear, the house, the cross and the arrow, at the bottom edge of the card and just
// over the strip, which is where the finger is. What they do belongs to `panel` (`press_a_page_key`), and from here only the drawing and the touch come out.

// **Closing the card for whoever uses it from outside**: a key that starts an app or closes the page releases the hold of the
// page in `panel` —which is the one that knows whether the wash is paid by what comes behind—, and here all that is left is to stop saying that the card is out.
// It does not paint: what comes next paints the whole glass (docs/30, docs/50).
void close_the_card();

// The gestures of the card: a drag up from the strip pulls it out, a drag down or a tap outside it puts it away.
void poll();

}  // namespace panel_low
}  // namespace kernel

#endif  // LUNOK_KERNEL_PANEL_LOW_H
