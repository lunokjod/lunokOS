// **The bottom card** (0.192.23): the mirror of the card of the bar. It hangs from the strip of the bottom, it comes out with a drag
// up and it goes away with a drag down that begins outside it or with a tap outside it —the two gestures of the card of the top, at the
// other edge—. **Since 0.192.24 it has the four keys that navigate** (the owner: *«All the row buttons of Settings have to go down:
// Settings, Home, Close and Back in the bottom system panel»*), with the paper, the line and the handle as always.
#include "kernel/panel_low.h"

#include <string.h>

#include "hal/hal.h"
#include "kernel/bar.h"
#include "kernel/display.h"
#include "kernel/log.h"
#include "kernel/panel.h"
#include "kernel/touch.h"
#include "kernel/ui.h"

#if LUNOK_GLASS

namespace kernel {
namespace panel_low {
namespace {

// The same two numbers of the card of the top: a pull nobody makes by accident and a shorter push away.
const int16_t kPullPx = 60;
const int16_t kPushPx = 40;
// The line that closes the card and the handle, the same shape as the one above —and the handle at the very top, because the card rises and the
// one of the card above is at its bottom edge: this one is the mirror (docs/30).
const uint16_t kHandleW = 96;
const uint16_t kHandleH = 6;
const uint16_t kHandleGap = 14;
const uint16_t kLineH = 2;

// **The four keys that navigate** (0.192.24): the size the four of the bottom row of the card of the top had —96 × 104, the mark
// above and the word below at two steps of the face of the system—, and **right against the bottom strip**, which is where the finger is (docs/30).
const uint16_t kKeyW = 96;
const uint16_t kKeyH = 104;
const uint16_t kKeyGap = 8;
const uint16_t kKeyTop = 20;
const uint16_t kKeyAir = 10;
const uint8_t kWordScale = 2;

// **The order is the one of the row that was on the other card** (0.189.158, the owner: *«let us put it like this: Settings, Home, Close, Back»*): the
// two that go somewhere on the left —the gear and the house— and the two that end the page on the right, with the exit **before** the
// way back, because the cross closes what the arrow has left behind (docs/30, docs/45).
enum class Key : uint8_t { kSettings = 0, kHome = 1, kClose = 2, kBack = 3 };
const uint8_t kKeyCount = 4;

bool g_open = false;

// **Which key has the finger on it**: the card is painted on the glass and not by a page of controls, so the press is a paint of that key
// turned over and a lift that runs its action —a person has to see the key go down (docs/30, docs/50).
int16_t g_sunk = -1;

// **The rows that the card needs, and no more** (0.192.25, the owner: *«Now the panels are very big for the content they have, no?»*): the handle
// with its line, the air and the row of keys, and nothing else; the third of the glass that was the shape of before left half a card of empty paper. **In
// rows of the view**: that is the frame the fingers arrive in (`touch` takes the rows of the bar off), and the painting adds the rows of the
// bar to it because the glass counts from the very top (docs/30, docs/50).
uint16_t card_height() {
  const uint16_t view = static_cast<uint16_t>(display::height() - bar::height());
  const uint16_t strip = bar::bottom_height();
  if (view <= strip) return 0;
  const uint16_t rows = static_cast<uint16_t>(kLineH + kHandleGap + kHandleH + kKeyTop + kKeyH + kKeyAir);
  const uint16_t room = static_cast<uint16_t>(view - strip);
  return (rows < room) ? rows : room;
}

uint16_t the_top() {
  const uint16_t view = static_cast<uint16_t>(display::height() - bar::height());
  const uint16_t rows = card_height();
  const uint16_t strip = bar::bottom_height();
  return (view > strip + rows) ? static_cast<uint16_t>(view - strip - rows) : 0;
}

// **Where the button is, in the frame of the view** (0.179.23): the ink and the hit test are the same rectangle, so what a person sees is what a
// person presses —and the row is at the bottom of the card, ten rows from the strip (docs/30, docs/92).
struct KeyBox {
  int16_t x = 0;
  int16_t y = 0;
  uint16_t w = 0;
  uint16_t h = 0;
  const char* word = nullptr;
};

KeyBox key_box(Key which) {
  const int16_t width = static_cast<int16_t>(ui::width());
  const int16_t total = static_cast<int16_t>(4 * kKeyW + 3 * kKeyGap);
  const int16_t left = static_cast<int16_t>((width - total) / 2);
  uint8_t place = 0;
  if (which == Key::kHome) place = 1;
  if (which == Key::kClose) place = 2;
  if (which == Key::kBack) place = 3;
  KeyBox box;
  box.x = static_cast<int16_t>(left + place * (kKeyW + kKeyGap));
  box.y = static_cast<int16_t>(the_top() + kLineH + kHandleGap + kHandleH + kKeyTop);
  box.w = kKeyW;
  box.h = kKeyH;
  box.word = (which == Key::kSettings) ? "Settings"
             : (which == Key::kHome) ? "Home"
             : (which == Key::kBack) ? "Back"
                                     : "Close";
  return box;
}

const char* key_icon(Key which) {
  switch (which) {
    case Key::kSettings:
      return "settings";
    case Key::kHome:
      // **The house** (0.189.139): `U+F015` of the clipart, the mark of `data/res/icons/home.png` (docs/45, docs/50).
      return "home";
    case Key::kClose:
      return "close";
    default:
      return "back";
  }
}

// **The key is there if it would do something**: the question is `panel`'s —the portal knows which apps are on the disk and the shell knows which
// page can be left—, that is, the two cards do not have two ideas of the same four keys (docs/30, docs/45).
bool key_is_there(Key which) { return panel::a_page_key_is_there(static_cast<panel::PageKey>(which)); }

bool in_a_button(const KeyBox& box, uint16_t x, uint16_t y) {
  const int32_t px = static_cast<int32_t>(x);
  const int32_t py = static_cast<int32_t>(y);
  return px >= box.x && px < static_cast<int32_t>(box.x) + static_cast<int32_t>(box.w) && py >= box.y &&
         py < static_cast<int32_t>(box.y) + static_cast<int32_t>(box.h);
}

bool the_key_under(uint16_t x, uint16_t y, Key& which) {
  for (uint8_t i = 0; i < kKeyCount; ++i) {
    const Key key = static_cast<Key>(i);
    if (!key_is_there(key)) continue;
    if (!in_a_button(key_box(key), x, y)) continue;
    which = key;
    return true;
  }
  return false;
}

// **Whether the finger fell on the card**: the rows between its first one and the strip, and the bottom strip is its handle and not the
// card —the finger that falls on it closes it, which is the same the bar of the top does (docs/30).
bool on_the_card(const touch::Gesture& gesture) {
  if (gesture.on_the_strip) return false;
  return gesture.y >= the_top();
}

// **The button, painted by the system** (0.185.0): `ui::paint_a_button` is the drawing of every button of this tree and this card only says
// where it is, which mark it carries, which word says what it does and whether the finger is on it. **Without edges and without shadow**
// (`framed` false): the paper of the card is the paper of the key, and the press turns it over (docs/30, docs/92).
void paint_the_key(hal::ISurface& surface, Key which, bool pressed) {
  const KeyBox box = key_box(which);
  ui::paint_a_button(surface, static_cast<uint16_t>(box.x), static_cast<uint16_t>(bar::height() + box.y), box.w,
                     box.h, /*background=*/15, /*border=*/0, pressed, /*focused=*/false, /*primary=*/false,
                     box.word, /*color=*/0, kWordScale, /*framed=*/false, key_icon(which), ui::kMarkAbove);
}

void paint() {
  hal::ISurface* surface = display::surface();
  const uint16_t rows = card_height();
  if (surface == nullptr || rows == 0) return;
  const uint16_t width = surface->width();
  const uint16_t top = static_cast<uint16_t>(bar::height() + the_top());
  surface->fill_rect(0, top, width, rows, 15);
  surface->fill_rect(0, top, width, kLineH, 0);
  surface->fill_rect(static_cast<uint16_t>((width - kHandleW) / 2), static_cast<uint16_t>(top + kLineH + kHandleGap),
                     kHandleW, kHandleH, 0);
  for (uint8_t i = 0; i < kKeyCount; ++i) {
    const Key key = static_cast<Key>(i);
    if (!key_is_there(key)) continue;
    paint_the_key(*surface, key, /*pressed=*/false);
  }
  display::present(hal::UpdateMode::kGc16);
}

// **The button sinks while the finger is on it** (0.185.0, the owner: *«like any button it sinks when pressed»*): one box of the card and not the
// card, and after that what the key says (docs/30, docs/50).
void press_the_key(Key which) {
  hal::ISurface* surface = display::surface();
  if (surface == nullptr) return;
  paint_the_key(*surface, which, /*pressed=*/true);
  display::present(hal::UpdateMode::kDu);
  g_sunk = static_cast<int16_t>(which);
}

// **A button is its action**: the four of this card, one switch, and the actions are `panel`'s, which is the one that knows what going
// back is, what closing is and which app is the house one (docs/30, docs/45).
void run_the_key(Key which) { panel::press_a_page_key(static_cast<panel::PageKey>(which)); }

void pull_it_out() {
  if (g_open) return;
  g_open = true;
  // **What is there is asked again** (0.190.81): an app may have been installed or deleted since the last time the card
  // came out, and what is painted is what is there now and not what was there (docs/30, docs/40).
  panel::look_at_what_is_there();
  ui::hold_the_page(true);
  paint();
  log_printf(pal::kLogInfo, "PANEL", "pulled up: the card of the bottom is %u rows", static_cast<unsigned>(card_height()));
}

void put_it_away() {
  if (!g_open) return;
  g_open = false;
  g_sunk = -1;
  ui::hold_the_page(false);
  log_printf(pal::kLogInfo, "PANEL", "put away: the card of the bottom is gone and the page is back");
}

}  // namespace

bool key_box_of(uint8_t which, int16_t& x, int16_t& y, uint16_t& w, uint16_t& h) {
  if (which >= kKeyCount) return false;
  const KeyBox box = key_box(static_cast<Key>(which));
  x = box.x;
  y = box.y;
  w = box.w;
  h = box.h;
  return true;
}

void boot() { g_open = false; }

bool open() { return g_open; }

uint16_t height() { return card_height(); }

uint16_t top_row() { return the_top(); }

void close_the_card() {
  if (!g_open) return;
  g_open = false;
  g_sunk = -1;
  log_printf(pal::kLogInfo, "PANEL", "the card of the bottom goes with the key that was pressed");
}

void poll() {
  if (!display::available()) return;
  // **On the phone the bottom card does not exist and the drag is not its** (26/12/2026, the owner: *«deshabilita també el
  // desplegable inferior, el gest i la barra inferior no visible»*): the strip that hung it from the glass is not painted
  // there (`bar::strip_rows` answers zero) and the two keys that are left of it —settings and home— are pages of Android's
  // own screen, so neither the card nor the rise that pulls it out is answered here. **The gesture stays in the queue and
  // is the page's** (docs/30, docs/50, docs/85).
  if (hal::platform().caps().has(hal::kCapLauncher)) return;
  if (g_open && !ui::page_held()) {
    g_open = false;
    log_printf(pal::kLogWarn, "PANEL", "the card of the bottom went with the page it was over");
    return;
  }
  if (!g_open) {
    // **Opening it only when there is no other card**: with the top one over it, the drag that goes up is the gesture that closes it and not the one that
    // opens this one, and this one cannot take it (0.192.23).
    if (panel::open()) return;
    // **And the rise, measured on the last row of the GLASS** (0.192.33): the mirror of the pull of the top card, and for the same
    // reason —the flag was a conclusion of the frame and the number cannot lie—. With the whole glass, the same rise brings the
    // bar back and the card hangs from it (docs/30, docs/46 D1).
    touch::Gesture gesture;
    if (!touch::take_a_drag_up_from_the_system_rows(kPullPx, gesture)) return;
    if (!bar::visible() && !ui::full_screen(false)) {
      log_printf(pal::kLogWarn, "PANEL", "a push from the whole glass did not give the bar back");
      return;
    }
    pull_it_out();
    touch::forget_gestures();
    return;
  }
  // **The finger that is on it right now**: the contact of the last turn is what sinks a key, because a tap is only a gesture when it ends and a
  // button that sinks on the way up is a button nobody sees move (docs/30, docs/50).
  {
    hal::TouchPoint live[touch::kMaxPoints];
    const uint8_t down = touch::points(live, touch::kMaxPoints);
    int16_t under = -1;
    if (down > 0) {
      Key held = Key::kSettings;
      if (the_key_under(live[0].x, live[0].y, held)) under = static_cast<int16_t>(held);
    }
    if (under != g_sunk) {
      hal::ISurface* surface = display::surface();
      if (surface != nullptr) {
        // **A key that is no longer there is not repainted** (0.189.117): `g_sunk` may outlive the card that had it, and the key of a
        // page that has gone back is not the one of the card of the page below (docs/30, docs/45).
        if (g_sunk >= 0 && key_is_there(static_cast<Key>(g_sunk))) {
          paint_the_key(*surface, static_cast<Key>(g_sunk), /*pressed=*/false);
        }
        if (under >= 0) paint_the_key(*surface, static_cast<Key>(under), /*pressed=*/true);
        display::present(hal::UpdateMode::kDu);
      }
      g_sunk = under;
    }
  }
  touch::Gesture gesture;
  while (touch::take_gesture(gesture)) {
    if (gesture.kind == nullptr) continue;
    // **A tap on a key does what the key says; outside the card it closes it** (0.179.42, the owner: *«Nobody must be able to close the panel
    // except the user, tapping outside the drop-down zone»*) (docs/30).
    if (strcmp(gesture.kind, "tap") == 0 || strcmp(gesture.kind, "long") == 0) {
      Key which = Key::kSettings;
      if (the_key_under(gesture.x, gesture.y, which)) {
        touch::forget_gestures();
        press_the_key(which);
        run_the_key(which);
        return;
      }
      if (on_the_card(gesture)) continue;
      touch::forget_gestures();
      put_it_away();
      return;
    }
    if (strcmp(gesture.kind, "drag") != 0 || on_the_card(gesture)) continue;
    const int32_t down = gesture.dy;
    const int32_t sideways = (gesture.dx < 0) ? -static_cast<int32_t>(gesture.dx) : gesture.dx;
    if (down < kPushPx || down < sideways) continue;
    touch::forget_gestures();
    put_it_away();
    return;
  }
}

}  // namespace panel_low
}  // namespace kernel

#endif  // LUNOK_GLASS
