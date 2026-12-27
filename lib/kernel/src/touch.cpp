// The glass: the frame of the last turn and the gestures made out of it (docs/30, docs/50).
#include "kernel/touch.h"

#include "kernel/bar.h"
#include "kernel/led.h"
#include "kernel/lock.h"
#include "kernel/power.h"

#include <string.h>

#include "kernel/display.h"
#include "kernel/log.h"
#include "kernel/meter.h"
#include "kernel/button.h"
#include "kernel/cfg.h"
#include "kernel/orientation.h"
#include "kernel/splash.h"
#include "kernel/ui.h"
#include "luabind/luabind.h"

// **Nothing of this file exists on a board without a glass** (0.179.9): this is the finger —a panel turned into
// taps, long presses and drags in the turns of the loop— and a board with no screen can never run a line of it.
// The question is asked of the board and not of a name in this file: `LUNOK_GLASS` is one line of its
// `board/identity.h`, and it is what decides which translation units exist at all. The five boards of the project
// without a panel —the two ATOMs, the bare ESP32, the T-Koala and the TimerCamera— carry neither this code nor the
// libraries it pulls (docs/50, docs/75).
#include "board/identity.h"

#if LUNOK_GLASS

namespace kernel {
namespace touch {
namespace {

hal::ITouch* g_glass = nullptr;
hal::IClock* g_clock = nullptr;

// The frame of the last turn. It is kept because the chip gives a frame **once**: it hands it over
// and forgets it, so the kernel takes it in the turn and both the gestures and the app read this
// copy (docs/50).
hal::TouchPoint g_frame[kMaxPoints];
uint8_t g_count = 0;

// A finger that lands and leaves without moving is a `tap`, and **the four hundred milliseconds that used to be its
// ceiling are gone** (0.179.29): a press held for six hundred and lifted was neither a tap nor a `long`, so the app heard
// nothing at all while the control under it clicked. `held_ms` says how long it was, which is the number an app needs.
const int32_t kLongMs = 1000;
// How far a finger may move and still be the same press, in the chip's own units, which are pixels
// of the panel (docs/50).
const int32_t kSlopPx = 20;

bool g_down = false;
// **THE CONTACT'S OWNER** (0.179.34): who the finger that is on the glass belongs to, decided on the frame it landed and
// not asked again. The three that exist are the page (its controls), the band of the keyboard, and the system —the strip of
// the bar and a card over the page, which deliver to nobody here because the panel and the bar read the queue—. It is what
// makes a swipe that ends on a button nobody's: the owner was decided where the finger began (docs/30, docs/90).
// **And a quarter that is nobody** (0.189.100): the contact that was on the glass when the page went away. What it would have
// said —a press and a release at the point it landed, or a gesture— belongs to a page that is not here any more, and the
// page that is here now has not seen a finger at all (docs/30, docs/50).
// **And a quarter that is a picture's** (26/12/2026): the splash that is on the glass while the app starts, or the moment of a
// charge painted over a page that is running. It hears every frame of the contact and says nothing to anybody; what it says is
// that the contact ended, which is the finger that sends the picture away (docs/30, docs/50).
enum : uint8_t { kNoContact = 0, kThePage = 1, kTheKeyboard = 2, kTheSystem = 3, kNobodys = 4, kTheButton = 5, kTheSplash = 6 };
uint8_t g_contact = kNoContact;
// **And the new page has not seen the empty glass yet** (0.189.100): the chip scans by itself and **keeps the frame of the last
// scan that found somebody until a read takes it**, and the kernel is not turning while an app is read and compiled. A tap a
// person made over an empty glass —impatience, or the hand that was already there— is therefore handed over **after** the new
// page is on it, and the whole press and release of it is a click on the cell of the launcher that happens to be under the
// finger: an app that opens by itself. Until the glass has been seen with nobody on it, no contact read is this page's
// (docs/30, docs/50).
bool g_page_wants_an_empty_glass = false;
int32_t g_down_ms = 0;
uint16_t g_start_x = 0;
uint16_t g_start_y = 0;
// **The bar is not in the frame of an app** (0.179.22): a finger that lands on the strip of the system keeps its own y —the
// view's frame only subtracts the bar from the fingers that are below it—, so "above the view" is the one thing the turned
// frame cannot say and this flag is what the drag of the shade reads (docs/30).
bool g_on_the_bar = false;
bool g_start_on_the_bar = false;
// **And the bottom strip** (0.190.287): the rows under the view are the system's the same way the bar is, and the finger that lands there is not
// any app's. It is what makes the fake button under the glass not act there and what the second sliding panel will be able to read without the
// gesture reaching the page (docs/30, docs/50).
bool g_on_the_strip = false;
bool g_start_on_the_strip = false;
// **The row where the finger has landed, in the page's numbers** (0.190.288): the frames the kernel keeps are the view's —the strips' rows are
// taken off them— and the button under the glass lives in the bottom strip, so the question of the button needs the real number.
uint16_t g_landing_page_y = 0;
// **And the row of the GLASS where it has landed, which is another thing** (0.192.33): the page point has the bar's rows taken out of it, so a
// finger of the bar and a finger of the first rows of the page arrive here as the same number and only `g_start_on_the_bar` told
// them apart —a flag that depends on the offset of the view—. This one is the row of the glass **before** any offset, kept for the
// contact that is alive, and it is what the two cards of the system read: the first `bar::height()` rows and the last
// `bar::strip_rows()` rows are the system's whatever the view says it has (the owner: *«WHY NOT THE FUCKING SYSTEM BARS?»*,
// docs/30, docs/50).
uint16_t g_landing_glass_x = 0;
uint16_t g_landing_glass_y = 0;
uint16_t g_start_glass_x = 0;
uint16_t g_start_glass_y = 0;
uint16_t g_last_x = 0;
uint16_t g_last_y = 0;
bool g_moved = false;
bool g_long_said = false;
// **The contact a card has kept** (0.192.24): set by `forget_gestures` while a finger is still on the glass, and cleared when
// the next one lands. A slow drag is a `long` and a `drag` of the same contact, and the second must not do what the first has undone
// (docs/30).
bool g_contact_spent = false;

// Two fingers are a gesture of their own and they are tracked as a **pair**: the middle of the two
// and how far apart they are. A pinch is the change of that distance, and it is nothing the chip
// tells us —Goodix's own gestures are not read on this board— so it is arithmetic over two points
// (docs/30, docs/50).
bool g_pair = false;
int32_t g_pair_ms = 0;
int32_t g_pair_start_mid_x = 0;
int32_t g_pair_start_mid_y = 0;
int32_t g_pair_last_mid_x = 0;
int32_t g_pair_last_mid_y = 0;
int32_t g_pair_start_gap = 0;
int32_t g_pair_last_gap = 0;
// A pair can do two things, and both are said in pixels: it can move **together** (a drag of two
// fingers, a pan) or it can come **closer or further apart** (a pinch). Under this the pair did
// neither, and it was a two-finger tap, which `two` already said (docs/30).
const int32_t kPairPx = 15;

// Gestures wait their turn in a small queue and not in one slot: a tap is **held back** for the length
// of a double-tap window —it is not known to be a single tap until that window closes— and something
// else may happen while it waits (docs/30).
const uint8_t kQueueLength = 4;
Gesture g_queue[kQueueLength];
uint8_t g_queue_count = 0;

// A tap is counted and not said: two taps are a `double`, three are a `triple`, and until the window
// closes a tap is not known to be alone. **The cost is said here**: a `tap` arrives **350 ms after**
// the finger leaves. The other way —saying it at once and amending it later— would make every app undo
// what it already did with the first tap, and that is worse than a third of a second (docs/30).
const int32_t kMultiTapMs = 350;
uint8_t g_taps = 0;
int32_t g_last_tap_ms = 0;
uint16_t g_tap_x = 0;
uint16_t g_tap_y = 0;
int32_t g_tap_held_ms = 0;

int32_t now_ms() {
  return (g_clock != nullptr) ? static_cast<int32_t>(g_clock->monotonic_ms()) : 0;
}

// **The taps that wait for the window, said all at once** (0.179.29): it is the same sentence `settle_taps` says when the
// window closes, and `emit` asks for it as well when **another gesture** arrives, because a drag between two taps is not a
// double.
void say_the_taps();

void emit(const char* kind, uint16_t x, uint16_t y, int16_t dx, int16_t dy, int16_t spread,
          int32_t held_ms, uint8_t fingers) {
  // **The path builds up and is not queued** (1.1.30): a finger that moves seventy times a second fills the four slots of this queue in
  // sixty milliseconds, and a page that reads it once a turn would get four frames of travel and lose the rest —a map that lags
  // behind the finger and never catches it—. A `move` that is still waiting takes the step into it, so the page reads
  // always the whole path it has not seen yet (docs/30, docs/50).
  const bool is_a_move = (kind != nullptr) && strcmp(kind, "move") == 0;
  if (is_a_move && g_queue_count > 0) {
    Gesture& waiting = g_queue[g_queue_count - 1];
    if (waiting.kind != nullptr && strcmp(waiting.kind, "move") == 0) {
      waiting.x = x;
      waiting.y = y;
      waiting.dx = static_cast<int16_t>(waiting.dx + dx);
      waiting.dy = static_cast<int16_t>(waiting.dy + dy);
      waiting.held_ms = held_ms;
      return;
    }
  }
  // **Another gesture closes the window of the taps** (0.179.29): a tap waits three hundred and fifty milliseconds to know
  // whether it is alone, and a person who does something else in that time has answered for it —a tap, a short drag and
  // another tap were said as a `drag` and a `double`, and the page heard two taps where there were two taps but also a
  // drag between them—. What was waiting goes in the queue **before** the gesture that closed the window, which is the
  // order it happened in (docs/30, docs/90).
  if (kind != nullptr && !is_a_move && strcmp(kind, "tap") != 0 && strcmp(kind, "double") != 0 &&
      strcmp(kind, "triple") != 0) {
    say_the_taps();
  }
  // **What is left of a worn contact reaches nobody** (0.192.24): the card that took the `long` has already said what that contact
  // meant, and a `drag` that comes after cannot open the other card (docs/30).
  if (g_contact_spent) return;
  if (g_queue_count == kQueueLength) {
    // Full: the oldest goes. Losing a gesture is bad; losing the **newest** is worse, because the last
    // thing a person did is the one they are waiting for (docs/30).
    for (uint8_t i = 1; i < kQueueLength; ++i) g_queue[i - 1] = g_queue[i];
    --g_queue_count;
  }
  Gesture& slot = g_queue[g_queue_count++];
  slot.kind = kind;
  slot.x = x;
  slot.y = y;
  slot.dx = dx;
  slot.dy = dy;
  slot.spread = spread;
  slot.held_ms = held_ms;
  slot.fingers = fingers;
  // **A gesture made by one finger also says where it landed** (0.179.22): a pair's middle is not on the bar, and the
  // gestures of one finger are the ones the shade is made of (docs/30).
  slot.on_the_bar = (fingers < 2) && g_start_on_the_bar;
  // And the bottom strip, which is the same question at the other corner: the finger that landed there is the system's for the whole gesture.
  slot.on_the_strip = (fingers < 2) && g_start_on_the_strip;
  // **And the row of the glass where it landed, which depends on nothing the view has said** (0.192.33): the two cards of the system read
  // this number instead of a flag that a broken offset can leave at zero, which is what left them dead after a sleep.
  slot.glass_x = (fingers < 2) ? g_start_glass_x : 0;
  slot.glass_y = (fingers < 2) ? g_start_glass_y : 0;
  // **Every gesture says what it is, where and with how many fingers** (0.179.28): every gesture of this system is made here and nowhere
  // else, so this one line is the whole of what a person with the board in their hand cannot see —the chip gives points
  // and the names are the kernel's—. It is `kLogInfo` and not a debug line because a gesture is **one event and not a
  // frame**: a drag is said once, on the lift, and so is a tap when the window of the multi-tap closes, so a panel moved
  // all over costs a handful of lines and not one a turn (docs/30, docs/85). **A `move` is the frame path and not a
  // gesture**: it is not written, or a finger walking across the glass would fill the register (docs/30).
  if (!is_a_move) {
    log_printf(pal::kLogInfo, "TOUCH", "%s %u,%u dx %d dy %d spread %d, %u finger(s), %d ms%s%s", kind,
               static_cast<unsigned>(x), static_cast<unsigned>(y), static_cast<int>(dx),
               static_cast<int>(dy), static_cast<int>(spread), static_cast<unsigned>(fingers),
               static_cast<int>(held_ms), slot.on_the_bar ? " on the bar" : "",
               slot.on_the_strip ? " on the strip" : "");
  }
}

// A tap that is alone becomes a `tap`; two in a row inside the window are a `double` and three are a
// `triple`, which is said at the third one and does not wait for a fourth (docs/30).
void say_the_taps() {
  if (g_taps == 0) return;
  const char* kind = (g_taps >= 3) ? "triple" : ((g_taps == 2) ? "double" : "tap");
  g_taps = 0;
  emit(kind, g_tap_x, g_tap_y, 0, 0, 0, g_tap_held_ms, 1);
}

void settle_taps(int32_t now) {
  if (g_taps == 0) return;
  if ((now - g_last_tap_ms) <= kMultiTapMs) return;
  say_the_taps();
}

// The distance between two points, without floating point: the kernel has no maths library and this
// is the one root it needs. It is a Newton step from the bit length downward, which is exact for the
// numbers a glass of this size gives (docs/50).
uint32_t isqrt(uint32_t value) {
  if (value == 0) return 0;
  uint32_t x = value;
  uint32_t y = (x + 1) / 2;
  while (y < x) {
    x = y;
    y = (x + value / x) / 2;
  }
  return x;
}

// **The one place where the fingers are turned into the app's frame** (docs/90): the chip counts in one
// frame, an app draws in a view that starts under the bar of the system, and after this the frame the
// kernel keeps is in the view's coordinates.
//
// **The chip speaks in the page's own frame, and it is the same way round**: there is no quarter turn
// between the fingers and the glass and no mirror either. Measured on the board (1/11, docs/95 E-6) by
// touching the four corners of the portrait page —the top left is the clock— and reading what the
// chip said: 46,28 · 515,49 · 31,926 · 500,920. `x` grows to the right and `y` downwards, exactly
// as the page is drawn, so the only turn left is the one between the page the chip was measured in and
// the page the app asks for.
const uint16_t kChipPage = 270;

// **The area of the button under the glass** (0.190.110, the owner: *«under the panel there is a circle that looks like a touch button, and it is fake... it is on
// the front, just under the eink screen, centred horizontally, like an iphone button»*). The circle is under the visible glass, so the finger
// that presses it lands on the last rows of the panel, and what is measured on the board says so —a tap at `270,905` of a view of 540×912—
// (docs/30, docs/50).
//
// **And since 0.190.288 it has the height of the bottom strip, and only the centre** (the owner: *«now make the software button have the height
// of that bar, but only the centre»*): the strip of the system is nineteen rows of nothing and two of line, and the button is the band
// those rows are —a finger on the strip that is not in the middle is the strip's and nothing more—. When the page has the whole glass there is no strip and the
// band is the last rows of it, which is the same corner of the glass; the height is the strip's and not eighty rows, so the button does not
// eat any control of the page.
//
// **It stretches and does not aim**: the circle is small and a thumb is not, so the band is a hundred and twenty pixels wide, which is the smallest
// zone that a person can hit without looking; a zone of the size of the circle would be a button that works sometimes (docs/30).
const uint16_t kButtonHalfWidth = 60;
// The height of the strip at the bottom of the glass (`bar::kBottomHeight`), which is the band of the false circle.
const uint16_t kButtonRows = 20;

// **It is asked with the real row of the finger** (0.190.288): a finger in the strip arrives at the view clamped to its last row, and that
// row is the one of the last control of the page, so the button and a control of the page could not be told apart. The number that counts
// is the page's.
bool a_finger_on_the_button(uint16_t x, uint16_t page_y) {
  if (button::software_button_key() < 0) return false;
  const ui::Canvas& view = ui::canvas();
  const uint16_t glass = display::height();
  if (view.width == 0 || glass <= kButtonRows) return false;
  const uint16_t middle = static_cast<uint16_t>(view.width / 2);
  const uint16_t left = (middle > kButtonHalfWidth) ? static_cast<uint16_t>(middle - kButtonHalfWidth) : 0;
  const uint16_t right = static_cast<uint16_t>(middle + kButtonHalfWidth);
  return x >= left && x <= right && page_y >= static_cast<uint16_t>(glass - kButtonRows);
}

void turn_frame() {
  if (g_count == 0) return;
  orientation::Frame chip = {g_glass->width(), g_glass->height()};
  // **The frame the finger is clamped into is the canvas and not the page left over the keyboard** (0.84.0): `ui.height()`
  // is what an app draws in, and the band of the keyboard is still part of the glass —a finger that lands on it has to
  // arrive at the keyboard with its own y and not squeezed into the last row of the page— (docs/50, docs/90).
  const orientation::Frame view = {ui::canvas().width, ui::canvas().height};
  const uint16_t off_x = ui::canvas().x;
  const uint16_t off_y = ui::canvas().y;
  // Turning the page by 180 degrees turns the finger by 180 degrees too; at `kChipPage` the page and the
  // chip are the same frame and the turn is nothing.
  const uint16_t page_turn =
      static_cast<uint16_t>((kChipPage + 360 - (display::rotation() % 360)) % 360);
  // **A chip that says it does zero by zero does not leave the glass without fingers** (0.192.33, the owner: *«the log is different from the one before sleeping»*).
  // This is the bug behind a whole night of dead panels: the registry of the board after a deep sleep said
  // `the frame at 258,6 is outside the glass of 0x0`, so the driver had not been able to read its configuration on
  // coming back and the size it gave was zero —the boot line of the touch is different from the one before sleeping, which is exactly
  // what the owner said—. `orientation::turn` refuses any point of a zero frame, and then **no finger was the bar's**:
  // the two cards dead and the pages working, which is what could be seen. The frame of the points is the chip's, and the page's
  // frame is the same one turned by `page_turn`; a chip that says nothing is therefore **the page turned back**, which is a number
  // this system has without asking anybody (docs/30, docs/50).
  if (chip.width == 0 || chip.height == 0) {
    chip.width = display::width();
    chip.height = display::height();
    if (page_turn == 90 || page_turn == 270) {
      const uint16_t swap = chip.width;
      chip.width = chip.height;
      chip.height = swap;
    }
  }
  for (uint8_t i = 0; i < g_count; ++i) {
    orientation::Frame turned;
    orientation::Point page = {g_frame[i].x, g_frame[i].y};
    const orientation::Point raw = page;
    const bool placed = orientation::turn(raw, chip, page_turn, turned, page);
    // **A frame that cannot be turned is said** (0.192.32): a point outside the glass's own frame is a frame the turn refuses, and the
    // flags of the bar and of the strip keep the value of the turn before —which is how a whole board's worth of contacts could be
    // read as the page's with nothing in the log to say why (the owner: *«IT IS THE CODE THAT DOES NOT REACT»*, docs/30, docs/50).
    if (!placed && i == 0) {
      log_printf(pal::kLogWarn, "TOUCH", "the frame at %u,%u is outside the glass of %ux%u: the bar and the strip are not asked",
                 static_cast<unsigned>(raw.x), static_cast<unsigned>(raw.y), static_cast<unsigned>(chip.width),
                 static_cast<unsigned>(chip.height));
    }
    if (placed) {
      // **The rows of the bar are the GLASS's and not the view's** (0.192.32, the owner: *«IT IS THE CODE THAT DOES NOT REACT… check
      // how they are after coming back from sleep»*): the first rows of the glass are the bar's while the bar is on the glass, and an
      // app's view starts below them *because* the bar is there —`ui::canvas().y` was the same number said the other way round—.
      // With a view that said it started at row zero, every finger of the bar was the page's and the two cards of the system
      // hung from a bar nobody could touch: the log said so (`the contact at 286,6 is the page's`) and the gesture that
      // arrived did not carry `on the bar`. The number that decides is the bar's and not the view's (docs/30, docs/50).
      const uint16_t bar_rows = bar::visible() ? bar::height() : 0;
      const bool landed = (i == 0) && (page.y < bar_rows);
      if (i == 0) g_on_the_bar = landed;
      // **The strip at the bottom is the same question at the other edge** (0.190.287): the page row where the view ends is the
      // first one of the system's, and the finger that lands there stays with the strip for the whole gesture like the one above (docs/30). **And it is also a
      // row of the glass**: the strip is the last rows of the glass while it is the system's, and not the end of a view that maybe
      // is taller than it should be (0.192.32).
      const uint16_t strip_top = bar::visible() ? static_cast<uint16_t>(display::height() - bar::strip_rows()) : display::height();
      const bool below = (i == 0) && (page.y >= strip_top);
      if (i == 0) g_on_the_strip = below;
      if (i == 0) g_landing_page_y = page.y;
      // **And the row of the glass, taken before any offset touches it** (0.192.33): this is the number the two cards of the system
      // ask for. `page.y` here is the glass's own row —the turn has placed it and the view has not taken anything out yet—, i
      // is the same number the bar looks at when it paints the clock (docs/30, docs/50).
      if (i == 0) {
        g_landing_glass_x = page.x;
        g_landing_glass_y = page.y;
      }
      // **And the finger that landed there keeps the bar's rows for the whole gesture**: subtracting the offset from the
      // frames that follow but not from the one it landed on would make a pull of a hundred pixels a pull of fifty-two on a
      // bar of forty-eight, and a finger that never left the strip would be a finger that went up (docs/30).
      const bool on_the_strip = (i == 0) && (g_down ? (g_start_on_the_bar || g_start_on_the_strip) : (landed || below));
      if (page.x >= off_x) page.x = static_cast<uint16_t>(page.x - off_x);
      if (page.y >= off_y && !on_the_strip) page.y = static_cast<uint16_t>(page.y - off_y);
      // A finger that lands on the bar belongs to the system, but it is still a finger: it is clamped to
      // the edge of the view instead of vanishing. **A point is never dropped for not fitting what this
      // code expects** — dropping the ones that fell outside was a touch that answered nothing at all
      // (measured on the board, 1/11).
      if (view.width > 0 && page.x >= view.width) page.x = static_cast<uint16_t>(view.width - 1);
      if (view.height > 0 && page.y >= view.height) page.y = static_cast<uint16_t>(view.height - 1);
    }
    g_frame[i].x = page.x;
    g_frame[i].y = page.y;
  }
}

// **LA CAPTURA** (0.192.88): the box that somebody asked for, the ring of points of its lines, and the line that is open.
// The ring is small on purpose —a line of a letter is a hundred points and a page drains it in every turn—, and a ring that
// overflows says so instead of losing the line without a word (docs/30, docs/50).
const uint16_t kCapturePoints = 320;
CaptureOwner g_capture_owner = CaptureOwner::kNone;
uint16_t g_capture_x = 0;
uint16_t g_capture_y = 0;
uint16_t g_capture_w = 0;
uint16_t g_capture_h = 0;
CapturedPoint g_capture_ring[kCapturePoints];
uint16_t g_capture_first = 0;  // the oldest point in the ring
uint16_t g_capture_used = 0;
uint16_t g_capture_line = 0;     // the line that is open (0 before the first contact)
uint16_t g_capture_ended = 0;    // how many lines are over
bool g_capture_following = false;  // a contact of the box is on the glass right now
uint32_t g_capture_lost = 0;

bool inside_the_capture(uint16_t x, uint16_t y) {
  return x >= g_capture_x && x < static_cast<uint16_t>(g_capture_x + g_capture_w) && y >= g_capture_y &&
         y < static_cast<uint16_t>(g_capture_y + g_capture_h);
}

void the_capture_follows_the_frame() {
  if (g_capture_owner == CaptureOwner::kNone) return;
  const uint16_t x = (g_count > 0) ? g_frame[0].x : 0;
  const uint16_t y = (g_count > 0) ? g_frame[0].y : 0;
  if (g_count > 0 && inside_the_capture(x, y)) {
    if (!g_capture_following) {
      g_capture_following = true;
      ++g_capture_line;
    }
    // **A still finger does not fill the buffer** (0.192.88): a finger that rests on the glass reports the same point once per scan, and
    // a hundred of them are a hundred points of nothing. The clock of the pause is carried by whoever draws, who already has his own and does not have
    // to read a sixteen-bit clock (docs/30, docs/50).
    if (g_capture_used > 0) {
      const uint16_t at = static_cast<uint16_t>((g_capture_first + g_capture_used - 1) % kCapturePoints);
      const CapturedPoint& last = g_capture_ring[at];
      if (last.line == g_capture_line && last.x == x && last.y == y) return;
    }
    const uint16_t at = static_cast<uint16_t>((g_capture_first + g_capture_used) % kCapturePoints);
    if (g_capture_used >= kCapturePoints) {
      ++g_capture_lost;
      g_capture_first = static_cast<uint16_t>((g_capture_first + 1) % kCapturePoints);
      --g_capture_used;
    }
    g_capture_ring[at].x = x;
    g_capture_ring[at].y = y;
    g_capture_ring[at].line = g_capture_line;
    ++g_capture_used;
    return;
  }
  // **The finger has left the box or has been lifted, and the line has ended here**: it is the kernel that says it and not the page,
  // because the frame a page reads is always the last one and a finger that lifts between two turns is not seen there (docs/30, docs/50).
  if (g_capture_following) {
    g_capture_following = false;
    ++g_capture_ended;
  }
}

// **The capture, as a page asks for it** (0.192.88): the box is in the view's frame —the one every finger an app reads is
// given in— and a box that does not touch the glass is refused instead of arming a capture that cannot give any point (docs/30,
// docs/50).
bool capture_for_lua(uint16_t x, uint16_t y, uint16_t w, uint16_t h) {
  if (g_glass == nullptr) return false;
  if (w == 0 || h == 0) return false;
  if (x >= ui::width() || y >= ui::height()) return false;
  capture(CaptureOwner::kThePage, x, y, w, h);
  return true;
}

void uncapture_for_lua() { uncapture(CaptureOwner::kThePage); }

bool capturing_for_lua() { return capturing(CaptureOwner::kThePage); }

uint16_t take_captured_for_lua(luabind::CapturedPointInfo* out, uint16_t capacity, uint16_t& lines_ended, bool& finger,
                               uint32_t& lost) {
  // **Little by little, because the stack of this loop is small** (0.192.88): the ring is drained in chunks of a few points and copied
  // into the interpreter's own struct, instead of copying three hundred points to the stack to copy them again (docs/30).
  const uint16_t kChunk = 24;
  CapturedPoint chunk[kChunk];
  if (out == nullptr) return 0;
  uint16_t wrote = 0;
  while (wrote < capacity) {
    const uint16_t want = (capacity - wrote < kChunk) ? static_cast<uint16_t>(capacity - wrote) : kChunk;
    const uint16_t got = take_captured(chunk, want, lines_ended, finger, lost);
    if (got == 0) break;
    for (uint16_t i = 0; i < got; ++i) {
      out[wrote + i].x = chunk[i].x;
      out[wrote + i].y = chunk[i].y;
      out[wrote + i].line = chunk[i].line;
    }
    wrote = static_cast<uint16_t>(wrote + got);
    if (got < want) break;
  }
  return wrote;
}

// What the interpreter asked for: **the frame of the view of the app**, which is the frame the fingers
// are given in. The chip counts in its own frame and that one is not an app's business (docs/30, docs/90).
bool caps_for_lua(luabind::TouchInfo& out) {
  if (g_glass == nullptr) return false;
  out.max_points = g_glass->max_points();
  out.width = ui::width();
  out.height = ui::height();
  return true;
}

uint8_t points_for_lua(luabind::TouchPointInfo* out, uint8_t capacity) {
  if (out == nullptr) return 0;
  const uint8_t count = (g_count < capacity) ? g_count : capacity;
  for (uint8_t i = 0; i < count; ++i) {
    out[i].id = g_frame[i].id;
    out[i].x = g_frame[i].x;
    out[i].y = g_frame[i].y;
    out[i].size = g_frame[i].size;
  }
  return count;
}

bool gesture_for_lua(const char** kind, uint16_t& x, uint16_t& y, int16_t& dx, int16_t& dy,
                     int16_t& spread, int32_t& held_ms, uint8_t& fingers) {
  Gesture mine;
  if (!take_gesture(mine)) return false;
  *kind = mine.kind;
  x = mine.x;
  y = mine.y;
  dx = mine.dx;
  dy = mine.dy;
  spread = mine.spread;
  held_ms = mine.held_ms;
  fingers = mine.fingers;
  return true;
}

}  // namespace

// **A frame that is not there yet is not a finger that left.** The chip hands the frame of a scan over once and the
// driver takes it away, so a caller that asks faster than the glass reads "nobody" between two frames of the same
// finger. Reading those gaps as a lift turned one finger held down into a run of presses, releases and taps —a tap on
// a menu picked two options, and a held button let go of itself— (found on the emulator, 3/11). Only a glass that has said
// nothing for a whole scan is a finger that went away; a scan of this panel is ten milliseconds and the window is
// three of them.
const int32_t kQuietMs = 30;
// When a frame was last handed over. `-1` is a glass that has said nothing since the app started or since the last
// finger left.
int32_t g_seen_ms = -1;
// **And how many naps the board had taken when the glass was looked at for the last time** (0.192.31): a counter that only goes up is
// the one thing that says «the board has slept since that turn», which is when the contact that was alive ended without
// nobody seeing it (docs/50, docs/95).
uint32_t g_naps_seen = 0;
// **How many frames the glass has delivered since the finger landed, and when it landed** (0.188.8): the two numbers that tell a swipe
// the driver measured nothing from a glass that said nothing —and the owner asked the question in those words:
// *«are we sure we are not losing touch events?»*— (docs/50, docs/95).
uint16_t g_contact_frames = 0;
int32_t g_contact_ms = 0;
// **What the page has heard of the last contact** (0.189.0): filled once, when the finger leaves, and left as it is while no
// finger is down —so a page that asks reads the decision of the contact that just ended— (docs/30, docs/50).
LastContact g_last_contact;
// When the chip was last asked. `-1` is a glass nobody has asked yet, and the gate below is what keeps a turn of a
// millisecond from asking a chip that scans every ten (0.174.4, docs/50, docs/95).
int32_t g_asked_ms = -1;
// **The regime of the sweeps that have been set** (0.190.107): the glass answers it, and this copy is what answers when the glass is not there.
bool g_adaptive_scan = true;

// **The chip is asked once per scan and not once per turn** (0.174.4): the glass scans the panel by itself and keeps
// the frame of its last scan until a read takes it, so a turn that asks again inside the same scan can only be told
// what the last read already said. The emulator counts those reads as `missed` —and a model whose caller asks ten
// times a turn would make the cost of asking disappear, which is the opposite of what it is for— and on the board
// each one is the status of the chip on a hundred-kilohertz bus it shares with the clock, the FRAM and the sensor:
// 400 microseconds of a turn that can be one millisecond (docs/50, docs/95). A glass that does not say how often it
// scans (`scan_ms() == 0`) is asked on every turn, which is what every caller did before.
bool ask_the_chip(int32_t now) {
  const uint32_t scan = g_glass->scan_ms();
  if (scan == 0) return true;
  if (g_asked_ms >= 0 && static_cast<uint32_t>(now - g_asked_ms) < scan) return false;
  g_asked_ms = now;
  return true;
}

// **When a contact ends: when the glass says there is no finger, or when it has been silent for three of its scans** (0.183.2). The
// window was thirty milliseconds flat, which was three scans of a chip that reports every ten —the number this build
// assumes for the GT911— and it is a window **of the glass that is there**: a panel that reports every twenty or thirty,
// with the same thirty assumed, splits one finger into a run of contacts, and a contact that ends under a finger is a
// **lift**: the row under it is clicked and the gesture that was a page never happens. `kQuietMs` stays as the floor for a
// glass that does not say how often it scans, and **the lift of the panel is not a timeout any more**: `finger_still_down`
// is the chip's own word about the frame it just handed over, so a frame with no points ends the contact in that turn
// (docs/30, docs/50, docs/90).
int32_t quiet_window_ms() {
  const uint32_t scan = (g_glass != nullptr) ? g_glass->scan_ms() : 0;
  if (scan == 0) return kQuietMs;
  const int32_t three_scans = static_cast<int32_t>(scan) * 3;
  return (three_scans > kQuietMs) ? three_scans : kQuietMs;
}

bool boot(hal::IPlatform& platform) {
  g_glass = platform.touch();
  g_clock = platform.clock();
  g_count = 0;
  g_down = false;
  g_contact = kNoContact;
  g_queue_count = 0;
  g_taps = 0;
  g_seen_ms = -1;
  g_asked_ms = -1;
  if (g_glass == nullptr) return false;
  // **And the regime the person has chosen** (0.190.107): the switch of the Input tab decides whether the glass drops its scans when nobody is
  // on it; the glass applies it now, and the sleep will set it per mode (docs/30, docs/50, docs/60).
  g_adaptive_scan = cfg::touch_adaptive();
  g_glass->set_adaptive_scan(g_adaptive_scan);
  luabind::set_touch_ops(luabind::TouchOps{caps_for_lua, points_for_lua, gesture_for_lua, capture_for_lua,
                                           uncapture_for_lua, capturing_for_lua, take_captured_for_lua,
                                           inject});
  return true;
}

bool available() { return g_glass != nullptr; }

// **The regime of the glass, said and applied** (0.190.107): `cfg` saves it and this door puts it on the driver, which is the only one that knows how to change it
// (docs/30, docs/50).
void set_adaptive_scan(bool on) {
  g_adaptive_scan = on;
  if (g_glass != nullptr) g_glass->set_adaptive_scan(on);
}

bool adaptive_scan() { return g_adaptive_scan; }

namespace {
uint32_t g_asks = 0;
uint32_t g_frames = 0;
}  // namespace

void counters(uint32_t& asks, uint32_t& frames, uint32_t& false_warnings) {
  asks = g_asks;
  frames = g_frames;
  false_warnings = (g_glass != nullptr) ? g_glass->false_warnings() : 0;
}

// **And after a nap, the line of the panel is set again** (0.190.74): the chip arms that pin as a level wake and leaves it that way;
// the glass is asked to put its own falling edge back, which is what keeps a touch alive across a light sleep (docs/50, docs/95).
void rearm() {
  if (g_glass != nullptr) g_glass->rearm();
}

void poll() {
  if (g_glass == nullptr) return;
  const int32_t now = now_ms();
  // **A contact that comes from before a sleep is not of this world** (0.192.31): a light sleep stops the chip, the line and the scan, and
  // a finger that was on the glass when it stopped leaves a live contact behind with **the position it landed on** and the mark of «already
  // answered» (`g_contact_spent`). The first gesture after the wake inherited that beginning —so a drag of the bar was not `on the bar`, and
  // a spent contact dropped every gesture there was— and the board looked like a touch panel that had stopped answering while its keys still
  // worked. **The signal is the nap and not the clock**: a paint that holds the turns leaves a gap just as big, and a gap is not a sleep
  // (found by the suite: a still press of six hundred milliseconds said nothing). `power::naps_seen` only goes up, so one comparison says
  // whether the board has slept since the last turn (docs/30, docs/50, docs/95).
  const uint32_t naps = power::naps_seen();
  if (naps != g_naps_seen) {
    g_naps_seen = naps;
    if (g_down || g_count > 0 || g_contact != kNoContact) {
      log_printf(pal::kLogDebug, "TOUCH", "the contact of before the sleep is over: the board has slept since the last turn");
    }
    g_down = false;
    g_moved = false;
    g_long_said = false;
    g_count = 0;
    g_seen_ms = -1;
    g_contact = kNoContact;
    g_contact_spent = false;
    g_start_on_the_bar = false;
    g_start_on_the_strip = false;
  }
  // **A frame that did not come keeps the one that did**: the finger is still there until the glass has been quiet for
  // a whole scan (docs/30, docs/50). And the chip is asked at the rate it can have news and not at the rate the kernel
  // turns (0.174.4): what is measured as `touch.read` is the reads of the chip and not the turns that had nothing to
  // ask it (docs/30, docs/95).
  // **And the panel goes at the pace of the light** (0.190.119, the owner: *«does it take so long to answer? it looks like polling»*): with the backlight on somebody is
  // looking at the glass, so the chip scans at its top speed and a tap pays half a scan instead of a whole one; when the dim puts the light
  // out —or the board has no light at all— the floor of the panel is enough. The driver only writes to the chip when the regime changes (docs/30, docs/50).
  g_glass->set_brisk(led::glass_is_lit());
  uint8_t taken = 0;
  // **A glass that gives notice is asked on every turn** (0.188.0): a glass with its interrupt line wired answers a turn that has
  // nothing to hand over without touching the bus, so asking it is free and the frame is taken on the turn the line says it
  // is there —instead of up to a scan later, which is what the gate of 0.174.4 costs—. A glass that has to be asked pays the
  // status of the chip on every read, and that one is asked at the rate it can have news (docs/50, docs/95).
  if (g_glass->warns() || ask_the_chip(now)) {
    meter::Scope scope(meter::kTouchRead);
    ++g_asks;
    taken = g_glass->read(g_frame, kMaxPoints);
    if (taken > 0) ++g_frames;
  }
  if (taken > 0) {
    // **A finger on the glass is a hand on the board** (0.189.150): every frame with a contact on it starts the counter of the lock
    // again, because what the person does with the finger is what the lock page has to wait for, and a finger that stays
    // still there is also a finger (docs/30, docs/60).
    //
    // **And it is the board in use, which is another thing** (0.190.5, the owner: *«it seems to fall asleep on its own almost immediately... why?»*):
    // the idle policy measured "nobody is using it" by the console only, so a person who spent the policy's time touching the
    // glass —the panel of the system, a page of the launcher, the band of the keyboard— was a person the board could not see,
    // and the board powered off under the finger. **The counter is one and `power` has it** (0.190.9): `lock::note_activity` already
    // moves it, so here it must not be said twice (docs/30, docs/60).
    lock::note_activity(power::Hand::kGlass);
    // **A finger on the glass commands everything** (0.190.87, the owner: *«If the finger is touching the screen and there is cpu scaling => 240mhz. In
    // any case: while the finger touches the screen you must also temporarily disable LightSleep to avoid having problems with
    // the readings until the finger is lifted»*). A single fact and two answers: **the top speed** —a finger on the glass is the one
    // moment this board has work that a person is waiting for: the frame has to reach a control, the control has to answer and the
    // page has to be painted, and at eighty megahertz that wait is the one a hand can feel— i **cap becaina** —a light sleep stops the
    // chip, the line of the panel and the scan with it, so a lost reading with a finger on it is a tap that does not arrive or
    // that arrives twice—. It goes through `power`, which is the one that has the two decisions, and **it is not a window of the clock**: what removes it
    // is the finger when it lifts, and with the scaling off it does not touch the speed (docs/30, docs/50, docs/60).
    power::note_a_finger(true);
    // **A frame of a finger that is already gone is a tap that is over**, and it carries its own release: the chip
    // hands over the frame of its last scan and a finger that came and went between two reads is not on the glass any
    // more. The keyboard hears that release before the press, or the tap after one whose release was missed —while a
    // paint held the turns— lands on a finger that is still held and nobody types it (found on the emulator, 4/11,
    // docs/50, docs/90).
    if (!g_glass->finger_still_down()) ui::keyboard_touch(0, 0, false);
    g_count = taken;
    ++g_contact_frames;
    g_seen_ms = now;
    // **The turn is for the frame that just came and for nothing else**: `turn_frame` writes the view's coordinates over
    // the chip's in the same buffer, so turning a frame that is being kept turned it again on every poll and the finger
    // walked away on its own (found on the emulator, 3/11).
    turn_frame();
  } else if (g_seen_ms < 0 || !g_glass->finger_still_down() || (now - g_seen_ms) >= quiet_window_ms()) {
    g_count = 0;
    g_seen_ms = -1;
    // **And the finger has lifted** (0.190.87): the glass has been quiet for a whole scan, which is what "no finger" means here; the
    // frame of the release has already been handed over, so the nap and the rest step are possible again
    // (docs/30, docs/50).
    power::note_a_finger(false);
  }
  // **WHO GETS THE EVENT IS DECIDED AT THE START AND IS NOT LOOKED AT AGAIN** (0.179.34): a contact has **one owner** from its
  // first frame —the strip of the system, the band of the keyboard, or the page— and every frame that comes after goes to
  // that one. It is the rule the owner wrote down: *«the event, both gesture and tap(s), must be received by the UI object that is
  // under it when the action begins»*, and both of its halves are needed: a swipe that begins on the bar is the bar's, **and a
  // swipe that ENDS on a button is nobody's**, because the finger began somewhere else and a button that answers the end
  // of a gesture is a button acting on something it never heard (docs/30, docs/90).
  //
  // **The keyboard is why the owner is remembered and not asked again in every frame**: `keyboard_touch` is given the
  // point of the finger, so a drag that began on the page and crossed the band used to type the key it happened to pass
  // over —the band taking a contact that was never its own—. With one owner the band is asked **once**, with the point
  // the finger landed on (docs/90).
  // **And if this contact comes from a page that is no longer there, it is nobody's** (0.189.100): the finger that was on the glass
  // when the app changed is remembered as nobody's (`forget_the_page_before`) and it says nothing at all until the glass
  // says it is gone: no tap, no drag, no pair, and nothing in the queue of the app that came in its place.
  // **And the first thing read from the glass after changing the page is not this one's** (0.189.100): an empty frame is
  // what says that the contact that comes after it began under this page; anything already on the glass —or already gone from
  // it— is what the page before left behind.
  // **And the capture, here**: every frame the kernel has in its hand becomes a point of a line, whoever the owner of the
  // contact is (the band and the page draw letters and both want the whole path), and before anything can stop it
  // (docs/30, docs/50, docs/90).
  the_capture_follows_the_frame();
  if (g_page_wants_an_empty_glass) {
    if (g_count > 0) g_contact = kNobodys;
    g_page_wants_an_empty_glass = false;
  }
  const bool nobody_s_contact = (g_contact == kNobodys);
  if (g_count == 0) {
    // **The contact is over**: the owner hears the lift, and the next contact decides its own.
    if (g_contact != kNoContact) {
      // **How many frames this contact has seen** (0.188.8): the question *«are we sure we are not losing touch events?»*
      // cannot be answered from a log that says the travel was zero: a contact of twelve hundred milliseconds over a glass
      // of twenty hertz is **twenty-four frames** and a contact of one is a lost line. The count is said here, with the time
      // it lasted, so a swipe that measured nothing says whether the glass was silent or the driver was (docs/50, docs/95).
      log_printf(pal::kLogDebug, "TOUCH", "the contact is over (%d was the owner), %u frames in %d ms",
                 static_cast<int>(g_contact), static_cast<unsigned>(g_contact_frames),
                 static_cast<int>(now_ms() - g_contact_ms));
    }
    if (g_contact == kTheKeyboard) ui::keyboard_touch(0, 0, false);
    // **The finger that lifts on a picture sends it away** (26/12/2026): the touch ended on the splash, so the picture goes and
    // the page it was covering comes back whole (docs/30, docs/50).
    if (g_contact == kTheSplash) splash::the_fingers_let_go();
    // **The contact of a page that is no longer there is said and is delivered to nobody** (0.189.100): the numbers are the contact's,
    // so the log and the tests can see it, and `told` stays `kNothing` because the page that is here now has not heard a
    // finger of its own (docs/30, docs/50).
    if (nobody_s_contact) {
      g_last_contact = LastContact();
      g_last_contact.x = g_start_x;
      g_last_contact.y = g_start_y;
      g_last_contact.frames = static_cast<uint8_t>((g_contact_frames > 255) ? 255 : g_contact_frames);
      g_last_contact.ms = static_cast<uint16_t>((now_ms() - g_contact_ms > 65535) ? 65535 : (now_ms() - g_contact_ms));
    }
    // **And the page that is there now does not receive the contact of one that is no longer there** (0.189.100): the press of this point is the
    // click on the control of the page before, and delivered here it clicked the control of the new page that happened to
    // be under the same pixel —the launcher opening an app nobody asked for— (docs/30, docs/50).
    if (g_contact == kTheButton) {
      // **What this contact has been** (0.190.110): the walk and the time decide between a press —the system's back—, a `long` —the key saying
      // something to the app— and a swipe that happened to start there, which is nothing (docs/30, docs/90).
      const int32_t walked_x = static_cast<int32_t>(g_last_x) - static_cast<int32_t>(g_start_x);
      const int32_t walked_y = static_cast<int32_t>(g_last_y) - static_cast<int32_t>(g_start_y);
      const bool walked = (walked_x * walked_x + walked_y * walked_y) > (16 * 16);
      const uint32_t held = static_cast<uint32_t>(now_ms() - g_contact_ms);
      button::software_button_went(held, walked);
      log_printf(pal::kLogDebug, "TOUCH", "the button under the glass: %u ms, walked %d,%d", static_cast<unsigned>(held),
                 static_cast<int>(walked_x), static_cast<int>(walked_y));
      g_last_contact = LastContact();
      g_last_contact.x = g_start_x;
      g_last_contact.y = g_start_y;
      g_last_contact.frames = static_cast<uint8_t>((g_contact_frames > 255) ? 255 : g_contact_frames);
      g_last_contact.ms = static_cast<uint16_t>((held > 65535) ? 65535 : held);
    }
    if (g_contact == kThePage && !nobody_s_contact) {
      // **And the contact is decided here and only here** (0.189.0, the owner: *«make a method to delay the events that are sent
      // to the UIControls. If it is decided that it is a gesture the events are never sent and the gesture is sent»*). The page has heard
      // **nothing** of this contact —no frame went to it— and it hears one thing now:
      //
      //  - **a tap**: the press and the release of the point the finger landed on, in the same turn, which is what a still
      //    finger of any length did before this version;
      //  - **a gesture**: `ui_gesture` with the landing point and the travel of the whole contact, and **no press at all** —so a
      //    swipe paints nothing, focuses nothing and clicks nothing, which is what the row of a list was doing wrong—.
      //
      // A long press is a gesture here and not a tap: an app hears it at `touch.gesture()` as it always did, and **the control that
      // wants it sets it on `on_long`** (0.189.161) —the long finger on a cell of the launcher is what opens the card of that
      // app—, and a control that does not carry it does nothing with it (docs/30, docs/50, docs/90).
      const int16_t walked_x = static_cast<int16_t>(static_cast<int32_t>(g_last_x) - static_cast<int32_t>(g_start_x));
      const int16_t walked_y = static_cast<int16_t>(static_cast<int32_t>(g_last_y) - static_cast<int32_t>(g_start_y));
      g_last_contact = LastContact();
      g_last_contact.x = g_start_x;
      g_last_contact.y = g_start_y;
      g_last_contact.frames = static_cast<uint8_t>((g_contact_frames > 255) ? 255 : g_contact_frames);
      g_last_contact.ms = static_cast<uint16_t>((now_ms() - g_contact_ms > 65535) ? 65535 : (now_ms() - g_contact_ms));
      // **A swipe down that ends over the band is the band's** (27/12/2026, the owner: *«Swipe avall que acaba sobre el
      // teclat => encongir teclat»*): the page hears neither the drag nor a tap, and the keyboard takes one step less of
      // the glass (docs/30, docs/90).
      if (ui::keyboard_took_the_swipe(g_last_y, walked_x, walked_y)) {
        g_last_contact.told = Told::kAGesture;
        g_last_contact.dx = walked_x;
        g_last_contact.dy = walked_y;
      } else if (!g_moved && !g_long_said) {
        g_last_contact.told = Told::kAPress;
        luabind::ui_touch_progress(g_start_x, g_start_y, true);
        luabind::ui_touch_progress(0, 0, false);
      } else {
        g_last_contact.told = Told::kAGesture;
        g_last_contact.dx = walked_x;
        g_last_contact.dy = walked_y;
        luabind::ui_gesture(g_start_x, g_start_y, walked_x, walked_y, g_long_said);
      }
    }
    // **The count is emptied when the contact has ended and not before** (0.189.43): clearing it before the line above copied
    // it into `last_contact` made every contact say `frames 0` —the number the owner asked for to tell a lost line from a
    // still finger— (docs/50, docs/95).
    g_contact_frames = 0;
    g_contact = kNoContact;
  } else if (g_contact == kNoContact) {
    // **The contact begins here, and its count starts from zero** (0.188.8): the same two numbers, so the line at the end
    // says how many frames this contact was and how long it took. **The count is cleared when the last one ended and not
    // here**, because the first frame of a contact is counted before this branch is reached and clearing it now would take
    // that frame away from the account (docs/50, docs/95).
    g_contact_ms = now_ms();
    // **A new contact means the band's finger from before is no longer there** (0.179.45): the band keeps `held_` between
    // frames so a finger that stays on a key types once, and a lift that the glass never reported —a frame lost while a
    // paint held the turns, which this panel does by the hundred— left it set for ever; from that moment the band answered
    // `true` to every finger and typed **none** of them, and the dial was refused with the same word (`held_`). A contact
    // that begins is a contact that is not the one before, so the band is told its finger is over before it is asked whose
    // this one is. **And it is told to forget and not that the finger lifts** (27/12/2026): a key of the band is pressed
    // when the finger goes up, and a contact that begins is no lift of the one before (docs/30, docs/90).
    ui::keyboard_forget();
    // **The first finger on a dark glass only turns it on** (0.190.118, the owner: *«the backlight goes off and comes back on when they touch the panel»*).
    // The contact is nobody's: neither the bar, nor the page, nor the button under the glass hear it, because what is under a dark glass has not been seen and
    // pressing blind is not pressing (docs/30, docs/50). **Without `dimidle` this never happens**: the light was not off and `wake_the_light` says no.
    if (led::wake_the_light()) {
      g_contact = kNobodys;
      log_printf(pal::kLogDebug, "TOUCH", "the contact at %u,%u lit the glass and clicks nothing",
                 static_cast<unsigned>(g_frame[0].x), static_cast<unsigned>(g_frame[0].y));
      return;
    }
    // **The first pass of the contact, and the owner is decided here**: `on_the_bar` is the strip of the system,
    // which is not part of any view —the first rows of the bar and the first rows of the page are the same numbers—; **the
    // the bottom strip is the same thing at the other corner** (0.190.287), and it goes before everything because the finger that lands there must not
    // write any letter or press the fake button; then the band of the keyboard, asked with the row the finger landed on, so a
    // page under it cannot be pressed through it; and everything else is the page. **A card of the system over the page** (0.179.22) is the system's too: a button
    // under a card that acts is a button acting on a page nobody is looking at (docs/30, docs/50).
    if (splash::holding()) {
      // **A picture on the glass eats the finger** (26/12/2026, the owner: *«the splash screens have to eat the touch events while
      // they are visible: the charging one sends the taps to the app and things get touched without meaning to»*): the contact is
      // the picture's from its first frame, no tap and no gesture is queued for the page under it, and the end of the contact is
      // what sends the picture away (docs/30, docs/50).
      g_contact = kTheSplash;
      log_printf(pal::kLogDebug, "TOUCH", "the contact at %u,%u is the picture's: a splash is on the glass",
                 static_cast<unsigned>(g_frame[0].x), static_cast<unsigned>(g_frame[0].y));
    } else if (g_on_the_bar || ui::page_held()) {
      g_contact = kTheSystem;
      log_printf(pal::kLogDebug, "TOUCH", "the contact at %u,%u is the system's: bar %d, page held %d",
                 static_cast<unsigned>(g_frame[0].x), static_cast<unsigned>(g_frame[0].y), g_on_the_bar ? 1 : 0,
                 ui::page_held() ? 1 : 0);
    } else if (a_finger_on_the_button(g_frame[0].x, g_landing_page_y)) {
      // **The button of the false circle goes before the strip** (0.190.288): it lives in the middle of the strip, which means that the middle of
      // the strip is the key and the rest of the strip is the strip's. A finger on the strip that is not in the middle reaches nowhere.
      g_contact = kTheButton;
      // **The numbers of the contact, taken here because the path of the gesture will not take them** (0.190.110): the button's contact leaves `poll` before
      // the machine that records where a finger landed, so the first and the last position are saved with the owner (docs/30).
      g_start_x = g_frame[0].x;
      g_start_y = g_frame[0].y;
      g_last_x = g_start_x;
      g_last_y = g_start_y;
      button::software_button_held(true);
      log_printf(pal::kLogDebug, "TOUCH", "the contact at %u,%u is the button under the glass (%u of the glass)",
                 static_cast<unsigned>(g_frame[0].x), static_cast<unsigned>(g_frame[0].y),
                 static_cast<unsigned>(g_landing_page_y));
    } else if (g_on_the_strip) {
      // **And the bottom strip is the system's before anybody's** (0.190.287): the flag is read from the row the finger landed on
      // and not from the one an app is given —that one is clamped into the view, and the row where the clamp lands is the one under the
      // keyboard—, so a finger on the strip writes no letter, does not press the fake button under the glass and closes nothing
      // (docs/30, docs/50).
      g_contact = kTheSystem;
      log_printf(pal::kLogDebug, "TOUCH", "the contact at %u,%u is the system's: the strip at the bottom",
                 static_cast<unsigned>(g_frame[0].x), static_cast<unsigned>(g_frame[0].y));
    } else if (ui::keyboard_touch(g_frame[0].x, g_frame[0].y, true)) {
      g_contact = kTheKeyboard;
    } else {
      g_contact = kThePage;
      // **And the turn with which it has been read, on the same line** (0.188.5): the page turn between the chip's frame and the page's
      // is the number that says whether a hand that goes sideways will be read as sideways, and the owner asked for the
      // sides only — *«remember that the screen is turned»* —, so the number that decides it is said with the first contact
      // of a run instead of being guessed (docs/50, docs/95).
      // **And which rows the system counted with** (0.192.32): a contact that lands on the page says the rows of the bar it was
      // measured against, whether the bar is on the glass at all, and where the view says it starts —the three numbers that
      // say why a finger of the first rows was the page's, and so that the owner could read it without guessing (docs/30, docs/50).
      log_printf(pal::kLogDebug, "TOUCH",
                 "the contact at %u,%u is the page's (page turn %u, bar %d of %u rows, view at %u)",
                 static_cast<unsigned>(g_frame[0].x), static_cast<unsigned>(g_frame[0].y),
                 static_cast<unsigned>((kChipPage + 360 - (display::rotation() % 360)) % 360), bar::visible() ? 1 : 0,
                 static_cast<unsigned>(bar::visible() ? bar::height() : 0), static_cast<unsigned>(ui::canvas().y));
    }
  } else if (g_contact == kThePage) {
    // **The page receives nothing while the contact is alive** (0.189.0): the decision is taken when the finger leaves (see above),
    // so a frame that arrives here is kept by the gesture machine and told to nobody. This is what makes a swipe cost no ink
    // and a tap cost one press and one release (docs/30, docs/50).
  } else if (g_contact == kTheKeyboard) {
    ui::keyboard_touch(g_frame[0].x, g_frame[0].y, true);
  } else if (g_contact == kTheButton) {
    // **And where the finger is now, which is what decides whether it has walked** (0.190.110): a finger that slides away from the circle is not a press.
    g_last_x = g_frame[0].x;
    g_last_y = g_frame[0].y;
  }
  // **The button under the glass is not a gesture either** (0.190.110): while the contact is its, the machine of taps and pairs does not run —a
  // finger that stays still over the circle must not count taps for the page, which does not even see it— (docs/30).
  if (g_contact == kTheButton) {
    // And if the key stops existing in the middle of a contact (the switch goes off), the finger is let go and the contact ends in this turn.
    if (button::software_button_key() < 0) {
      button::software_button_held(false);
      g_contact = kNoContact;
    }
    return;
  }
  // `kTheSystem` goes to nobody here: the panel and the bar read the gestures of the queue and the page hears neither the
  // press nor the click (docs/30, docs/50).
  // **And neither is the contact of a page that is no longer there** (0.189.100): the finger is not a tap, not a drag and not a pair
  // for the page that is here now, and the taps it was counting are not the beginning of a double of this one (docs/30).
  if (nobody_s_contact || g_contact == kTheSplash) return;

  // A tap waiting for its window: when the window closes it is a tap, and if another one arrived inside
  // it, it is a double (docs/30).
  settle_taps(now);

  // Two fingers are a gesture of their own, and while there are two of them the one-finger state
  // machine is **off**: a pinch is not a drag of the finger that happens to be listed first, and a
  // long press of a pair is not a long press (measured on the Paper, 1/11: a two-finger gesture came
  // out as a drag of the first finger, docs/50).
  if (g_count >= 2) {
    const int32_t mid_x = (static_cast<int32_t>(g_frame[0].x) + g_frame[1].x) / 2;
    const int32_t mid_y = (static_cast<int32_t>(g_frame[0].y) + g_frame[1].y) / 2;
    const int32_t gap_x = static_cast<int32_t>(g_frame[0].x) - static_cast<int32_t>(g_frame[1].x);
    const int32_t gap_y = static_cast<int32_t>(g_frame[0].y) - static_cast<int32_t>(g_frame[1].y);
    if (!g_pair) {
      g_pair = true;
      g_pair_ms = now;
      g_pair_start_mid_x = mid_x;
      g_pair_start_mid_y = mid_y;
      g_pair_start_gap = gap_x * gap_x + gap_y * gap_y;
      emit("two", static_cast<uint16_t>(mid_x), static_cast<uint16_t>(mid_y), 0, 0, 0, 0, g_count);
    }
    g_pair_last_mid_x = mid_x;
    g_pair_last_mid_y = mid_y;
    g_pair_last_gap = gap_x * gap_x + gap_y * gap_y;
    g_down = false;
    g_moved = false;
    return;
  }

  if (g_pair) {
    // The pair came apart, or went down to one finger. A pair has **two** things it can do and it is
    // named after the bigger one: move together is a `drag` of two fingers —a pan—, and come closer
    // or further apart is a `pinch`. **Both numbers go in the payload anyway**, so an app that wants
    // the whole story reads `dx`/`dy` and `spread` and not only the name. A pair that did neither
    // was a two-finger tap, which `two` already said (docs/30).
    g_pair = false;
    const int32_t spread = isqrt(g_pair_last_gap) - isqrt(g_pair_start_gap);
    const int32_t moved_x = g_pair_last_mid_x - g_pair_start_mid_x;
    const int32_t moved_y = g_pair_last_mid_y - g_pair_start_mid_y;
    const int32_t abs_spread = (spread < 0) ? -spread : spread;
    const int32_t abs_x = (moved_x < 0) ? -moved_x : moved_x;
    const int32_t abs_y = (moved_y < 0) ? -moved_y : moved_y;
    const int32_t moved = (abs_x > abs_y) ? abs_x : abs_y;
    const char* kind = nullptr;
    if (abs_spread >= kPairPx && abs_spread >= moved) {
      kind = "pinch";
    } else if (moved >= kPairPx) {
      kind = "drag";
    }
    if (kind != nullptr) {
      emit(kind, static_cast<uint16_t>(g_pair_start_mid_x),
           static_cast<uint16_t>(g_pair_start_mid_y), static_cast<int16_t>(moved_x),
           static_cast<int16_t>(moved_y), static_cast<int16_t>(spread), now - g_pair_ms, 2);
    }
  }

  if (g_count == 0) {
    if (!g_down) return;
    // The finger left: still is a tap, moved is a drag with the way it went (docs/30).
    const int32_t held = now - g_down_ms;
    if (g_moved) {
      emit("drag", g_start_x, g_start_y, static_cast<int16_t>(static_cast<int32_t>(g_last_x) -
                                                             static_cast<int32_t>(g_start_x)),
           static_cast<int16_t>(static_cast<int32_t>(g_last_y) -
                                static_cast<int32_t>(g_start_y)),
           0, held, 1);
    } else if (!g_long_said) {
      // **A still finger that lifts is a tap, even if it has been taken calmly** (0.179.29): the ceiling of four hundred
      // milliseconds this file had (`kTapMs`, now gone) was the definition of a tap, and a finger pressed for six hundred
      // and lifted without moving was **neither a tap nor a long**: the control under it clicked —because the controls work
      // on the frame and not on the name— and the app heard nothing at all, so a page of Lua that reads `touch.gesture()`
      // lost the press a person had made on purpose. `held_ms` already says how long it was, which is the number the app
      // needed. **A `long` is said while the finger is still there** and it is not a tap as well (docs/30, docs/90).
      // Counted and not said yet: see `settle_taps`. A third one is a `triple` at once, because
      // nothing longer than three exists and waiting would only add delay (docs/30).
      g_taps = (g_taps > 0 && (now - g_last_tap_ms) <= kMultiTapMs)
                   ? static_cast<uint8_t>(g_taps + 1)
                   : 1;
      g_last_tap_ms = now;
      g_tap_x = g_start_x;
      g_tap_y = g_start_y;
      g_tap_held_ms = held;
      if (g_taps >= 3) {
        emit("triple", g_tap_x, g_tap_y, 0, 0, 0, g_tap_held_ms, 1);
        g_taps = 0;
      }
    }
    g_down = false;
    g_moved = false;
    return;
  }

  if (!g_down) {
    g_down = true;
    g_down_ms = now;
    g_start_x = g_frame[0].x;
    g_start_y = g_frame[0].y;
    g_start_on_the_bar = g_on_the_bar;
    g_start_on_the_strip = g_on_the_strip;
    g_start_glass_x = g_landing_glass_x;
    g_start_glass_y = g_landing_glass_y;
    g_last_x = g_start_x;
    g_last_y = g_start_y;
    g_moved = false;
    g_long_said = false;
    // **A new finger is a new contact** (0.192.24): what a card had kept was the previous one.
    g_contact_spent = false;
    return;
  }
  // **The path of a finger, frame by frame** (1.1.30, the owner: *«the user gets no feedback until he takes the finger off and everything is redrawn»*): the
  // machine said a `drag` only when the finger left, with the whole travel in it, so a page that moves what is under the
  // finger received nothing until the finger went away. **`move` is the path and `drag` is the end**, with the total travel of the contact in it,
  // which is the same event a page that only wants the swipe already had (docs/30, docs/50).
  {
    const int32_t step_x = static_cast<int32_t>(g_frame[0].x) - static_cast<int32_t>(g_last_x);
    const int32_t step_y = static_cast<int32_t>(g_frame[0].y) - static_cast<int32_t>(g_last_y);
    if (step_x != 0 || step_y != 0) {
      emit("move", g_frame[0].x, g_frame[0].y, static_cast<int16_t>(step_x), static_cast<int16_t>(step_y), 0, 0, 1);
    }
  }
  g_last_x = g_frame[0].x;
  g_last_y = g_frame[0].y;
  const int32_t dx = static_cast<int32_t>(g_last_x) - static_cast<int32_t>(g_start_x);
  const int32_t dy = static_cast<int32_t>(g_last_y) - static_cast<int32_t>(g_start_y);
  if (dx > kSlopPx || dx < -kSlopPx || dy > kSlopPx || dy < -kSlopPx) g_moved = true;
  if (!g_long_said && (now - g_down_ms) >= kLongMs) {
    g_long_said = true;
    emit("long", g_start_x, g_start_y, 0, 0, 0, now - g_down_ms, 1);
  }
}

// **The way back of `turn_frame`** (0.190.4): the offsets it takes out of the chip's frame are the view's and they go back on
// the point of a caller that draws on the glass. The bar is the one place where the subtraction had a branch and a finger that
// lands on it keeps its y, so the point of a finger on the bar comes back low by the bar's height —and the bar is not a control of
// any page, so no button can be pressed 48 pixels lower than what is seen— (docs/30, docs/50).
void on_the_glass(uint16_t& x, uint16_t& y) {
  const uint16_t off_x = ui::canvas().x;
  const uint16_t off_y = ui::canvas().y;
  if (off_x > 0) x = static_cast<uint16_t>(x + off_x);
  if (off_y > 0) y = static_cast<uint16_t>(y + off_y);
}

// **The capture of a piece of the glass** (0.192.88): what a page or the band asks for when it draws with the finger. The box is in
// the frame of the view, the ring starts empty, and the lines are counted from one (docs/30, docs/50, docs/90).
void capture(CaptureOwner owner, uint16_t x, uint16_t y, uint16_t w, uint16_t h) {
  if (owner == CaptureOwner::kNone || w == 0 || h == 0) {
    uncapture(owner);
    return;
  }
  g_capture_owner = owner;
  g_capture_x = x;
  g_capture_y = y;
  g_capture_w = w;
  g_capture_h = h;
  g_capture_first = 0;
  g_capture_used = 0;
  g_capture_line = 0;
  g_capture_ended = 0;
  g_capture_following = false;
  g_capture_lost = 0;
  // **A finger that is already there when the capture is armed is the beginning of a line** (0.192.88): the band arms its capture when it
  // comes up, which is a turn after the finger that opened it, so looking at the frame of right now at the same instant gives it
  // the first point instead of waiting for the next one (docs/30, docs/50).
  the_capture_follows_the_frame();
}

void uncapture(CaptureOwner owner) {
  if (owner == CaptureOwner::kNone || g_capture_owner != owner) return;
  g_capture_owner = CaptureOwner::kNone;
  g_capture_w = 0;
  g_capture_h = 0;
  g_capture_used = 0;
  g_capture_line = 0;
  g_capture_ended = 0;
  g_capture_following = false;
  g_capture_lost = 0;
}

bool capturing(CaptureOwner owner) { return owner != CaptureOwner::kNone && g_capture_owner == owner; }

uint16_t take_captured(CapturedPoint* out, uint16_t capacity, uint16_t& lines_ended, bool& finger, uint32_t& lost) {
  lines_ended = g_capture_ended;
  finger = g_capture_following;
  lost = g_capture_lost;
  if (out == nullptr || capacity == 0) return 0;
  const uint16_t count = (g_capture_used < capacity) ? g_capture_used : capacity;
  for (uint16_t i = 0; i < count; ++i) {
    out[i] = g_capture_ring[static_cast<uint16_t>((g_capture_first + i) % kCapturePoints)];
  }
  g_capture_first = static_cast<uint16_t>((g_capture_first + count) % kCapturePoints);
  g_capture_used = static_cast<uint16_t>(g_capture_used - count);
  return count;
}

uint8_t points(hal::TouchPoint* out, uint8_t capacity) {
  if (out == nullptr) return 0;
  const uint8_t count = (g_count < capacity) ? g_count : capacity;
  for (uint8_t i = 0; i < count; ++i) out[i] = g_frame[i];
  return count;
}

const LastContact& last_contact() { return g_last_contact; }

void inject(const char* kind, uint16_t x, uint16_t y, int16_t dx, int16_t dy, int32_t held_ms) {
  if (kind == nullptr || kind[0] == '\0') return;
  // The name must stay: the queue keeps pointers and a text of a stack that is no longer there would be a read of dead memory.
  static const char* const kNames[] = {"tap", "double", "triple", "long", "drag", "two", "pinch", "move"};
  const char* kept = nullptr;
  for (const char* one : kNames) {
    if (strcmp(one, kind) == 0) {
      kept = one;
      break;
    }
  }
  if (kept == nullptr) return;
  if (g_queue_count == kQueueLength) {
    for (uint8_t i = 1; i < kQueueLength; ++i) g_queue[i - 1] = g_queue[i];
    --g_queue_count;
  }
  Gesture& slot = g_queue[g_queue_count++];
  slot.kind = kept;
  slot.x = x;
  slot.y = y;
  slot.dx = dx;
  slot.dy = dy;
  slot.spread = 0;
  slot.held_ms = held_ms;
  slot.fingers = 1;
  slot.on_the_bar = false;
  slot.on_the_strip = false;
  slot.glass_x = x;
  slot.glass_y = y;
}

bool take_gesture(Gesture& out) {
  if (g_queue_count == 0) return false;
  out = g_queue[0];
  for (uint8_t i = 1; i < g_queue_count; ++i) g_queue[i - 1] = g_queue[i];
  --g_queue_count;
  return true;
}

bool take_gesture_of(const char* kind, Gesture& out) {
  if (kind == nullptr) return false;
  for (uint8_t i = 0; i < g_queue_count; ++i) {
    if (g_queue[i].kind == nullptr || strcmp(g_queue[i].kind, kind) != 0) continue;
    out = g_queue[i];
    // **The ones before it keep the order they had** (0.136.0): a gesture that a person made before the three taps is
    // still theirs, and taking the whole queue would throw away what the app has not read yet (docs/30).
    for (uint8_t j = static_cast<uint8_t>(i + 1); j < g_queue_count; ++j) g_queue[j - 1] = g_queue[j];
    --g_queue_count;
    return true;
  }
  return false;
}

void forget_gestures() {
  g_queue_count = 0;
  // **And the contact there is right now is spent**: a finger that is still on the glass will lift, and what it says at the lift
  // belongs to the thing that has already answered it (0.192.24, docs/30).
  g_contact_spent = g_down || g_count > 0;
}

// **The two corners of the glass are the system's, and they are asked by the number of the glass** (0.192.33, the owner: *«WHY THE FUCKING BARS
// SYSTEM BARS? … WHAT DO YOU DO DIFFERENT AT BOOT, DAMN IT?»*). The flags `on_the_bar`/`on_the_strip` are a **conclusion** of `turn_frame`,
// and a conclusion that depends on the view's offset and on the turn of the frame: a board that comes back from a sleep with
// anything of that off says «the page's» for every finger of the first rows and both cards of the system are dead while the
// pages still work —exactly what the owner saw. **These two read the row of the glass where the finger landed** (`glass_y`, kept
// before any offset), which is the same number the bar paints its clock with and cannot disagree with what a person sees: the
// first `bar::height()` rows are the bar's and the last `bar::strip_rows()` are the strip's, whatever any view says (docs/30,
// docs/50).
bool take_a_drag_down_from_the_system_rows(int16_t min_px, Gesture& out) {
  if (min_px <= 0) return false;
  for (uint8_t i = 0; i < g_queue_count; ++i) {
    const Gesture& mine = g_queue[i];
    if (mine.kind == nullptr || strcmp(mine.kind, "drag") != 0) continue;
    if (mine.glass_y >= bar::height()) continue;
    const int32_t down = mine.dy;
    const int32_t sideways = (mine.dx < 0) ? -static_cast<int32_t>(mine.dx) : mine.dx;
    if (down < min_px || down < sideways) continue;
    out = mine;
    for (uint8_t j = static_cast<uint8_t>(i + 1); j < g_queue_count; ++j) g_queue[j - 1] = g_queue[j];
    --g_queue_count;
    return true;
  }
  return false;
}

// **And the bottom twin** (0.192.33): the same rows at the other edge, going up, for the card that hangs from the strip.
bool take_a_drag_up_from_the_system_rows(int16_t min_px, Gesture& out) {
  if (min_px <= 0) return false;
  const uint16_t first_row = static_cast<uint16_t>(display::height() - bar::strip_rows());
  for (uint8_t i = 0; i < g_queue_count; ++i) {
    const Gesture& mine = g_queue[i];
    if (mine.kind == nullptr || strcmp(mine.kind, "drag") != 0) continue;
    if (mine.glass_y < first_row) continue;
    const int32_t up = -static_cast<int32_t>(mine.dy);
    const int32_t sideways = (mine.dx < 0) ? -static_cast<int32_t>(mine.dx) : mine.dx;
    if (up < min_px || up < sideways) continue;
    out = mine;
    for (uint8_t j = static_cast<uint8_t>(i + 1); j < g_queue_count; ++j) g_queue[j - 1] = g_queue[j];
    --g_queue_count;
    return true;
  }
  return false;
}

// **And all that the page before had not finished saying, when a new one arrives** (0.189.100, the owner: *«on coming back to the Home
// apps have opened by themselves … is it simply that an event of the previous view arrives at the new view?»* — and it is, by
// three paths, and this closes all three):
//
//  - **the finger that is on the glass**: the owner of a contact is decided on the frame it lands and the click of a control is
//    delivered when the finger leaves, **at the point it landed**. A finger that was on the glass when the app changed
//    clicked whatever control of the new page was under that pixel, which in a launcher is a cell and a cell starts an app;
//  - **what the queue had not said yet**: a tap is said three hundred and fifty milliseconds after the finger leaves, so
//    the tap of the page before arrived to an app that did not exist when it happened —and the second tap of a double that
//    the page before was counting was not the first of a double of this one— (docs/30, docs/50);
//  - **what the chip still has inside**: it scans by itself and keeps the frame of the last scan that found somebody until a
//    read takes it, and nothing is read while an app is loaded and compiled, so a tap over an empty glass is handed over
//    after the new page is on it —and it clicked the cell of the launcher under the finger—.
void forget_the_page_before() {
  // **And the capture of the paper goes away with the page** (0.192.88): a box the page before asked for is not the box of the page that
  // arrives —a finger of the new one would be drawn into a ring nobody reads, and the page that does draw would find the ring
  // full of somebody else's points— (docs/30, docs/50).
  uncapture(CaptureOwner::kThePage);
  g_queue_count = 0;
  g_taps = 0;
  g_tap_x = 0;
  g_tap_y = 0;
  g_tap_held_ms = 0;
  g_last_tap_ms = 0;
  // A pair of fingers that was pinching the page before has nothing to say to this one either.
  g_pair = false;
  // **And the finger that is there belongs to nobody until it lifts**: it is not a press of the new page and it is not a tap —no tap, no
  // drag and nothing in the queue— the moment it lifts (`poll` reads `kNobodys` and returns before all of it).
  if (g_contact != kNoContact) g_contact = kNobodys;
  g_down = false;
  g_moved = false;
  g_long_said = true;
  // **And the new page has to see an empty glass before anything is its own** (0.189.100): everything the chip still has from
  // before the change —a tap that came and went over an empty glass, a finger that was already resting on it— is read after
  // the page is here, and none of it is this page's (docs/30, docs/50).
  g_page_wants_an_empty_glass = true;
}

bool take_pinch_in(int16_t min_px, Gesture& out) {
  if (min_px <= 0) return false;
  for (uint8_t i = 0; i < g_queue_count; ++i) {
    if (g_queue[i].kind == nullptr || strcmp(g_queue[i].kind, "pinch") != 0) continue;
    // **Big to small is the one that closes**: positive is apart —it is how every map and every photo app reads
    // it—, so the gesture that comes back is the one whose `spread` is under zero by `min_px` pixels. A pinch that
    // does not come back that far, or that opens, is left in the queue for the app (docs/30).
    if (g_queue[i].spread > static_cast<int16_t>(-min_px)) continue;
    out = g_queue[i];
    for (uint8_t j = static_cast<uint8_t>(i + 1); j < g_queue_count; ++j) g_queue[j - 1] = g_queue[j];
    --g_queue_count;
    return true;
  }
  return false;
}

}  // namespace touch
}  // namespace kernel

#endif  // LUNOK_GLASS
