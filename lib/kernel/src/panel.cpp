// The card of the system that hangs from the bar: it opens with a drag down from the titlebar and goes with a drag up
// (docs/30).
#include "kernel/panel.h"
#include "kernel/panel_low.h"

#include <string.h>

#include "hal/hal.h"
#include "kernel/apps.h"
#include "kernel/bar.h"
#include "kernel/bluetooth.h"
#include "kernel/cfg.h"
#include "kernel/display.h"
#include "kernel/log.h"
#include "kernel/gps.h"
#include "kernel/net.h"
#include "kernel/power.h"
#include "kernel/shell.h"
#include "kernel/touch.h"
#include "kernel/ui.h"
#include "pal/pal.h"

// **Nothing of this file exists on a board without a glass** (0.179.9): the panel is rows of a page, and the five
// boards of the project without a panel have no page to put it on. The question is asked of the board and not of a
// name in this file: `LUNOK_GLASS` is one line of its `board/identity.h`, and it is what decides which translation
// units exist at all (docs/50, docs/75).
#include "board/identity.h"

#if LUNOK_GLASS

namespace kernel {
namespace panel {
namespace {

// **How far the finger has to go to be a pull** (0.179.22): sixty pixels down from the bar, which is a fifth of the card
// and a movement nobody makes by accident, and forty up to put it away, which is less because the card is already out and
// the person is telling the system something it is waiting to hear (docs/30).
const int16_t kPullPx = 60;
// **And forty up to put it away, with a condition** (0.179.49): the owner asked for the swipe up *«from outside the
// panel»* and that condition is the whole of it. 0.179.42 took a drag up away because it was the gesture the page under the
// card uses for its own scroll; since then **the page does not run while the card is out** (that same version), so a swipe
// up below the card belongs to nobody and it is the person saying «this again». What still does not close it is a drag that
// begins **on** the card: those rows are the card's (docs/30, docs/50).
const int16_t kPushPx = 40;

// **The handle of the card, at the bottom of it** (0.179.24): a black bar in the same ink as the line that closes the card,
// centred and fourteen rows above it. It is the shape the bar of the system has, and since 0.179.49 it is a lie that can be
// believed again: the swipe up that puts the card away starts outside it —on the page below or on the bar, which are the two
// places the finger that pulls it out comes from— and a drag that begins **on** the rows of the card is the card's and does
// nothing (docs/30, docs/92).
const uint16_t kHandleW = 96;
const uint16_t kHandleH = 6;
const uint16_t kHandleGap = 14;
// The two rows that close the card, which are the same line the bar has under itself.
const uint16_t kLineH = 2;
// **The air between the last row of keys and the handle** (0.190.219): six rows, which is what keeps the handle from touching the box of a
// key —the ink of a key is centred in its box and the box has air of its own, but a handle stuck to the edge of a key reads
// as one more key— (docs/30, docs/92).
const uint16_t kAirUnderTheKeys = 6;

// **The seven keys that are left on the card, in two rows** (0.192.24, the owner: *«All the row buttons of Settings have to go down:
// Settings, Home, Close and Back in the bottom system panel»*): the three that stop the board —the power off, **the deep sleep** and
// the restart— with the padlock, and **the three radios** —the Bluetooth, the network and the sky— below them. The four that
// navigate —the gear, the house, the cross and the arrow— are on the bottom card (`panel_low`), which is where the owner asked for them; what they
// do is known by this module, because the portal and the shell that answer it are here (`a_page_key_is_there`, `press_a_page_key`) (docs/30).
//
// **Every key is a `UIButton` of this system without edges or shadow** (`framed` false) —what is seen is the mark and the word—, and
// it sinks turning over while the finger is on it, which is the press of every button of this glass (the owner: *«I want them to be UIButton, but
// without edges (add the property to the button if it has not got it already) and with an image/icon as content»*) (docs/30, docs/45, docs/92).
// **Every key carries its word** (0.185.3, the owner: *«add text for the buttons; "Back" and "Close" next to the icon … in the
// buttons of Settings, Reboot and Powerdown put text under every icon»*): a key of the system is not a square of an icon but **an
// icon with its name**, and the name is inside the button, that is, pressing the name is pressing the key.
//
//   - **the four at the top are a bit smaller** (0.189.151, the owner: *«At the very top Poweroff, Sleep, Reboot a bit
//     smaller (slightly, not as small as "Home" is now) in the top part of the panel»*): 104 × 88, the mark above and the
//     word below;
//   - **the padlock goes with the ones that stop the board** (0.189.152, the owner: *«Put the lock with the ones of poweroff, sleep and reboot: Power off,
//     Sleep, Reboot, Lock»*): the page of `cfg lock` is one of the ones that stop the board and not one of the ones that navigate it (docs/30, docs/60);
//   - **and the three of the radio in the middle** (0.190.219, the owner: *«Put 3 new icons in the system panel: A bluetooth icon to
//     switch on/off, one of wifi and one of ble-mesh»*, and the third is the GPS since 1.0.13): as wide as the word «Bluetooth» and not a pixel more, because what they say is
//     a word and not a mark (docs/30, docs/92).
const uint16_t kTopRowY = 20;      // the row of the four that stop the board
const uint16_t kTopW = 104;        // a bit wider and lower than the ones below
const uint16_t kTopH = 88;
const uint16_t kTopGap = 16;       // the air between two keys of this row
// **And the middle row, the one of the three radios** (0.190.219, the owner: *«Put 3 new icons in the system panel: A bluetooth icon to
// switch on/off, one of wifi and one of ble-mesh»*, and the third is the GPS since 1.0.13): three keys as wide as the word «Bluetooth» needs and not a pixel more, because what
// they say is a word and not a mark —the mark is above it, as in every key of this card (docs/30, docs/92).
const uint16_t kSwitchW = 156;
// **And a bit taller since 0.192.46**: the circle of the state takes a band of three pixels off the square of the mark and the
// drawing has to keep the size it had —the owner: *«Make the icons a bit bigger»*—, that is, the key grows by what the circle
// takes and a few pixels more: the mark of a key of 100 is a square of 78 and the drawing inside the ring is 68, against the 58 of before
// (docs/30, docs/92).
const uint16_t kSwitchH = 100;
const uint16_t kSwitchGap = 16;
// **The air between the two rows** (0.192.24): the card kept the third of the glass it has always wanted, and with two rows instead of three the
// switches hang from the handle at the bottom instead of leaving a band of paper under them (docs/30, docs/92).
const uint16_t kRowsGap = 24;
// **One single scale for seven words** (0.185.3, 0.189.25 and 0.189.151): at one step it is eleven pixels and it does not read —it was seen on
// the emulator—, and at two the widest word, `Poweroff`, is ninety-one pixels, which is what a key of ninety-six holds.
const uint8_t kWordScale = 2;

// **Which button is which** (0.185.0): the seven of the card, in the order in which the two rows are drawn —the current, **the sound**, the
// restart and the padlock at the top, with the sound between the current and the restart, which is where the owner asked for it: the closer to the shutdown it is
// a way down, the closer to it—, and **the three of the radio** below, which are the three things of this board that switch on and
// off and that until now could only be changed from the prompt or from an app (docs/30, docs/45).
enum class Key : uint8_t {
  kPowerOff = 0,
  kDeepSleep = 1,
  kReboot = 2,
  kLock = 3,
  kBluetooth = 4,
  kWifi = 5,
  // **The receiver of the sky in the place where the mesh was** (1.0.13, the owner: *«Take the "Mesh" functionality out, take the Mesh icon out of the
  // drop-down panel and put the GPS»*): the third switch of the row is the same one the GPS app presses and the one the icon of
  // the bar reads (`cfg::set_gps_on`), so that the card and the page do not switch on two things that look the same (docs/30, docs/50).
  kGps = 6
};
const uint8_t kKeyCount = 7;

bool g_open = false;
// **Which key has the finger on it** (0.185.2): the card is painted on the glass and not by a page of controls, so a press is a
// paint of that key and not a state kept somewhere: the finger arrives, the key is drawn sunken, and the lift runs its action.
// The tap's own press used to be the only paint of it —at the lift, with the action on top of it— and a person never saw a key
// go down (measured on the emulator: the gear was painted turned over and the settings took the glass on the same frame,
// docs/30, docs/50).
int16_t g_sunk = -1;

// **Where the button is, in the frame of the view** (0.179.23): the fingers arrive with the rows of the bar taken off and the card is
// painted with them put back, so a hit test that mixed the two frames would be a button a whole bar away from the thing the person
// aimed at. The rectangle is the ink and the hit test both —**a key with a word in it is the whole word**— and the tall ones are
// taller than wide so the word has rows of its own (docs/30, docs/92).
struct KeyBox {
  int16_t x = 0;
  int16_t y = 0;
  uint16_t w = 0;
  uint16_t h = 0;
  uint8_t mark = ui::kMarkAbove;
  const char* word = nullptr;
  // **The scale of the word is of the key and not of the card** (0.189.25): the corners have room for the system's three steps and
  // the four of the middle do not, so each key carries how big its word is drawn (docs/30, docs/92).
  uint8_t scale = kWordScale;
};

uint16_t card_height();

// **The row of the radios, hanging from the handle** (0.192.24): the card is the third it has always wanted, and with two rows instead of three the
// radios hang from the bottom handle instead of leaving an empty band of paper under them (docs/30, docs/92).
uint16_t switch_row_y() {
  const uint16_t below = static_cast<uint16_t>(kHandleGap + kHandleH + kLineH + kAirUnderTheKeys);
  return static_cast<uint16_t>(card_height() - below - kSwitchH);
}

KeyBox key_box(Key which) {
  const int16_t width = static_cast<int16_t>(ui::width());
  KeyBox box;
  box.mark = ui::kMarkAbove;
  box.scale = kWordScale;
  // **The top row: the four that stop the board** (0.189.151, and the padlock since 0.189.152): the current, the sleep, the
  // restart and **the lock**, in the order asked for —*«Put the lock with the ones of poweroff, sleep and reboot: Power off, Sleep, Reboot,
  // Lock»*—, centred and of the same size among them, which is what makes the row read as a row (docs/30, docs/45).
  if (which == Key::kPowerOff || which == Key::kDeepSleep || which == Key::kReboot || which == Key::kLock) {
    const int16_t total = static_cast<int16_t>(4 * kTopW + 3 * kTopGap);
    const int16_t left = static_cast<int16_t>((width - total) / 2);
    uint8_t place = 0;
    if (which == Key::kDeepSleep) place = 1;
    if (which == Key::kReboot) place = 2;
    if (which == Key::kLock) place = 3;
    box.x = static_cast<int16_t>(left + place * (kTopW + kTopGap));
    box.y = static_cast<int16_t>(kTopRowY);
    box.w = kTopW;
    box.h = kTopH;
    box.word = (which == Key::kPowerOff) ? "Poweroff"
               : (which == Key::kDeepSleep) ? "Sleep"
               : (which == Key::kReboot) ? "Reboot"
                                         : "Lock";
    return box;
  }
  // **And the row below: the three radios** (0.190.219): the Bluetooth, the network and the sky, centred and of the same size, with the
  // word below the mark like the rest of the card. **They are the only ones that say a state** and that is why they are the only ones that can be
  // off: the ink of their mark and of their word is what says whether the thing is on (docs/30, docs/92).
  const int16_t total = static_cast<int16_t>(3 * kSwitchW + 2 * kSwitchGap);
  const int16_t left = static_cast<int16_t>((width - total) / 2);
  uint8_t place = 0;
  if (which == Key::kWifi) place = 1;
  if (which == Key::kGps) place = 2;
  box.x = static_cast<int16_t>(left + place * (kSwitchW + kSwitchGap));
  box.y = static_cast<int16_t>(switch_row_y());
  box.w = kSwitchW;
  box.h = kSwitchH;
  box.word = (which == Key::kBluetooth) ? "Bluetooth" : (which == Key::kWifi) ? "WiFi" : "GPS";
  return box;
}

const char* key_icon(Key which) {
  switch (which) {
    case Key::kLock:
      // **The padlock** (0.189.150): `U+F023` of the clipart, drawn by `tools/iconart.py` into `data/res/icons/lock.png` —and a
      // padlock of lines in `draw_icon` for a board whose disk has no `/res`—, because a key of the system that is not seen is a
      // key that is not there (docs/45, docs/50).
      return "lock";
    case Key::kDeepSleep:
      // **The moon** (0.189.25): the system's marks are glyphs of the clipart it already carries, and the one of a board that
      // sleeps with its keys awake is the moon of `tools/iconart.py` (`data/res/icons/deepsleep.png`) (docs/45, docs/50).
      return "deepsleep";
    case Key::kReboot:
      return "reboot";
    // **The three of the radio** (0.190.219): the rune, the fan and the net, drawn by `ui::draw_icon` with the primitives of this tree
    // because they do not depend on any file on the disk and they are there on any board (docs/30, docs/45).
    case Key::kBluetooth:
      return "bluetooth";
    case Key::kWifi:
      return "wifi";
    case Key::kGps:
      return "gps";
    default:
      return "poweroff";
  }
}

// **The cross is a button only when there is a page that can be left** (0.179.25): over a launcher —the one page that is not
// left— and over no page at all, the corner of the card is paper, and a tap there is a tap on the card. A button that does nothing
// is worse than no button: it says the system can do something it cannot (docs/30, docs/45). **The arrow, when there is a view
// below**: an app with one page has nowhere to go back to, and the same rule applies to it.
//
// **The restart and the power off are always there, and the gear when it has an app** (0.189.150): the restart and the power off do not depend on
// how many pages the app has on top —they are the system's, and the console that a close leaves behind has them too— and the
// gear depends on `cfg settings` naming an app, because a gear that opens nothing is a key that says what it cannot do (docs/30,
// docs/45).
// **A name in `cfg` is not an app** (0.190.81, the owner: *«In the drop-down menu of the system "Lock" comes out when there is no lock app.
// Settings must not appear either if it is not defined and "Home" neither»*). `cfg lock` and `cfg settings` keep **a name**, and the
// stock names are `device_lock` and `settings`: if the app is not on the disk —or it is not of this board—, the card painted a key
// that opens nothing. The honest question is answered by the portal, which is the one that knows what an app of this place is (`apps::read` says false for
// a folder without a manifest, an entry that is not there or a list of boards that does not name this one), and **it is done once every
// time the card opens** so that the painting and the test of the finger do not have to read manifests at every turn (docs/30, docs/40).
struct Present {
  bool home = false;
  bool settings = false;
  bool lock = false;
};
Present g_present;

bool app_is_there(const char* id) {
  if (id == nullptr || id[0] == '\0') return false;
  apps::Entry entry = {};
  return apps::read(id, entry);
}

void read_what_is_present() {
  g_present.home = app_is_there(cfg::home_app());
  g_present.settings = app_is_there(cfg::settings_app());
  g_present.lock = app_is_there(cfg::lock_app());
}

// **The four that navigate are not of this card since 0.192.24**: `panel_low` paints them and these four questions are
// its own —the cross is a button only when there is a page that can be left (0.179.25), the arrow when there is a view below, the house
// when you are not in it and the gear when `cfg settings` names an app that is there (0.189.150, 0.190.81)— (docs/30, docs/45).
bool the_close_key_is_there() { return shell::the_page_in_front_can_be_left(); }

bool the_back_key_is_there() { return apps::views() > 0; }

// **And over the home page the house is not there** (0.189.153, the owner: *«No, the home if we are at home must not come out, just as the
// back does not come out if there is no back or Close either if we are at home»*): the key of the house is a way **of going there**, and whoever is already looking at it
// cannot ask it for anything (docs/30, docs/45).
bool the_home_key_is_there() {
  if (!g_present.home) return false;
  const char* home = cfg::home_app();
  return !(shell::app_running() && strcmp(shell::app_id(), home) == 0);
}

bool the_settings_key_is_there() { return g_present.settings; }

// **And what is always there are the three that stop the board** (0.190.81): `Poweroff` and `Reboot` do not depend on any app, and `Sleep`
// depends on the board knowing how to sleep and nothing more; the padlock depends on `cfg lock` naming an app that is there (docs/30, docs/45).
bool key_is_there(Key which) {
  // **And the padlock, when there is a lock app** (0.189.151): the same rule as the gear —`cfg lock none` is a padlock that
  // covers nothing, and the key is not painted— and the key does not look at the switch: the switch decides the three moments in which the
  // system covers itself, and this key is the person asking for it now (docs/30, docs/45, docs/60).
  if (which == Key::kLock) return g_present.lock;
  // **And the sleep with the keys alive, only if the board has one** (0.189.25): the same rule as the cross —a key that does
  // nothing says the system can do something it cannot— and it is asked of the board and not of the model of the glass
  // (docs/30, docs/45, docs/50).
  if (which == Key::kDeepSleep) return power::can_deep_sleep();
  // **And the power off, only if the board can really be switched off** (0.191.9, the owner: *«the poweroff does not work? it is plugged in and it stays with the button
  // poweroff on»*). It was the only key of the card that was not asked of the board: with the cable in, the T5S3 cannot cut the
  // current —the charger holds it, and it is the manufacturer's rule—, that is, the button was painted, the person pressed it and nothing happened: not
  // an ink nor a word. It is exactly what this house does not do with the cross, the arrow, the gear, the moon nor the three of the radio
  // (docs/30, docs/45, docs/50).
  if (which == Key::kPowerOff) return power::can_power_off();
  // **And the three of the radio, when the board has them** (0.190.219): the same rule as the cross and the moon —a key that says it can turn a
  // radio on, on a board whose build carries no radio, says something untrue—, and it is asked of the build and not of the model of the glass (docs/30,
  // docs/45, docs/50).
  if (which == Key::kBluetooth) return bt::available();
  if (which == Key::kWifi) return net::available();
  if (which == Key::kGps) return gps::available();
  return true;
}

// **The button is the rectangle a finger lands on** (0.179.26): the ink and the hit test are the same rectangle, so what a person
// sees is what a person presses —and a key with a word in it is the word and the mark, not the square the mark sits in— (docs/30).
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

// **The rows that the card needs, and no more** (0.192.25, the owner: *«Now the panels are very big for the content they have, no?»*): the card
// was a third of the glass from the 0.179.22, which was the shape of a panel with three rows of keys; with two, the third was a sheet of paper
// with a band of white under it. What rules is the content —the top row, the air of the middle, the row of the radios and the handle with its
// line—, and the third only comes back if the glass is lower than all that (docs/30, docs/92).
uint16_t card_height() {
  const uint16_t glass = display::height();
  const uint16_t top = bar::height();
  if (glass <= top) return 0;
  const uint16_t rows = static_cast<uint16_t>(kTopRowY + kTopH + kRowsGap + kSwitchH + kHandleGap + kHandleH + kLineH +
                                               kAirUnderTheKeys);
  const uint16_t room = static_cast<uint16_t>(glass - top);
  return (rows < room) ? rows : room;
}

// **Whether the finger landed on the card** (0.179.42): the card hangs from the bar, so its rows are the first
// `card_height()` rows of the view and every row of the page below that is outside it. The bar itself is outside too —it is
// the handle of the card and not the card—, and the flag that says so is the chip's own row kept before the frame was
// turned, because a finger on the bar arrives at the top rows of the view and the numbers cannot tell the two apart
// (docs/30).
bool on_the_card(const touch::Gesture& gesture) {
  if (gesture.on_the_bar) return false;
  return gesture.y < card_height();
}

// **The button, painted by the system** (0.185.0): `ui::paint_a_button` is the drawing of every button of this tree and the panel only
// says where it is, which mark it carries, which word says what it does and whether the finger is on it. **Without edges and without
// shadow** (`framed` false): the card's paper is the key's paper, so the mark and its word are the whole of what a person sees, and
// the press turns the key over —ink face, paper mark and paper word— which is the same press every button of this system has
// (docs/30, docs/92).
// **Whether the thing of this key is on** (0.190.219): the three of the radios are the only keys of the card that have a state, and the
// state is not a second drawing: **the ink of the mark and of the word is the state**, black when the radio is on and grey when it is
// off, which is the same two tones as always and not a new switch (docs/30, docs/92).
bool key_is_lit(Key which) {
  if (which == Key::kBluetooth) return cfg::bt_on();
  // **The wifi is on when the switch is on** (0.190.221, the owner: *«for the moment these buttons are to turn radios off and on»*): it is
  // the `cfg/wifi` that the key turns on and off, and not the state of a connection —this system uses the network and lets it go when the work is done,
  // and a key that went off by itself every time a task ended would be a key that cannot be read— (docs/30, docs/50).
  if (which == Key::kWifi) return cfg::wifi_on();
  // **And the GPS is on when the switch is on** (1.0.13): it is the same `cfg/gps` as the button of the app and the one that makes the
  // system aim the position at the card, and not the state of the module —a receiver that takes time to answer must not make the key blink
  // (docs/30, docs/50).
  if (which == Key::kGps) return cfg::gps_on();
  return true;
}

// **The three radios are always seen, and what says the state is the circle** (0.192.46, the owner: *«The buttons of the top
// drop-down panel of the system: Bluetooth, Wifi and the other have to be always visible, black colour and a black circle around (without
// black fill) and if it is active a white icon with a filled black circle»*). The ink of the mark and of the word used to be
// the state —black on and grey off—, and a grey word on paper read as a key that cannot be pressed, which is the one thing this card
// never draws. Now **the key is black whether the radio is on or off** and the circle says it: an empty circle around the mark is a
// radio that is off, and a filled one with the mark in paper is a radio that is on (docs/30, docs/92).
bool a_radio_key(Key which) {
  return which == Key::kBluetooth || which == Key::kWifi || which == Key::kGps;
}

void paint_the_key(hal::ISurface& surface, Key which, bool pressed) {
  const KeyBox box = key_box(which);
  const uint8_t ring = a_radio_key(which) ? (key_is_lit(which) ? ui::kMarkRingOn : ui::kMarkRingOff) : ui::kMarkPlain;
  ui::paint_a_button(surface, static_cast<uint16_t>(box.x), static_cast<uint16_t>(bar::height() + box.y), box.w,
                     box.h, /*background=*/15, /*border=*/0, pressed, /*focused=*/false, /*primary=*/false,
                     box.word, /*color=*/0, box.scale, /*framed=*/false, key_icon(which), box.mark, ring);
}

void paint() {
  hal::ISurface* surface = display::surface();
  const uint16_t rows = card_height();
  if (surface == nullptr || rows == 0) return;
  const uint16_t width = surface->width();
  const uint16_t top = bar::height();
  surface->fill_rect(0, top, width, rows, 15);
  surface->fill_rect(0, static_cast<uint16_t>(top + rows - kLineH), width, kLineH, 0);
  surface->fill_rect(static_cast<uint16_t>((width - kHandleW) / 2),
                     static_cast<uint16_t>(top + rows - kLineH - kHandleGap - kHandleH), kHandleW, kHandleH, 0);
  // **The five buttons of the card**, on the rows of the card and not of the view: the arrow of the way back in the left corner,
  // the cross of the way out in the right one and the three of the system in the row of the middle, each one drawn with the one
  // function every button of this system is drawn with (0.185.0, docs/30).
  for (uint8_t i = 0; i < kKeyCount; ++i) {
    const Key key = static_cast<Key>(i);
    if (!key_is_there(key)) continue;
    paint_the_key(*surface, key, /*pressed=*/false);
  }
  // **`gc16` and not `gld16`**: the card is the whole box and it has to come out clean the first time, which is what the
  // strip of the bar asks for when it paints itself whole (docs/50, docs/92).
  display::present(hal::UpdateMode::kGc16);
}

void put_it_away();

// **The card that is there goes away** (0.192.24): the four keys that navigate are no longer of this card —they are on the bottom one—, that is,
// whoever presses them has to close the one that is out, whichever it is, and not only the one this file remembers. The hold of the page is let
// go without painting (`paint` false) when what comes behind paints the whole glass, and with the wash of the page when nothing else comes
// (docs/30, docs/50).
void the_card_goes(bool paint) {
  if (panel_low::open()) panel_low::close_the_card();
  g_open = false;
  g_sunk = -1;
  if (paint) {
    ui::hold_the_page(false);
    return;
  }
  ui::forget_the_page_hold();
}

// **The arrow takes the app back to the view below** (0.179.52): `shell::go_back_one_view` is the door the pinch and the three taps
// already use for «one page back» —the app gives the top page back, hears `on_back(depth)` and repaints the one below—, so the
// button is a way of asking for the same thing and not a second behaviour (docs/30, docs/45).
//
// **And the card goes before the app paints**: the hold of the page is dropped **without a paint** and the whole page is owed,
// so the present the app makes inside `on_back` is the page whole and the card goes with it. A paint here and another one there
// would be two passes of this glass for one finger, and the second would be the app's own (docs/50, docs/92).
void go_back_a_view() {
  if (!the_back_key_is_there()) return;
  the_card_goes(/*paint=*/false);
  ui::owe_the_page();
  shell::go_back_one_view();
  log_printf(pal::kLogInfo, "PANEL", "the arrow: the app went to the view below");
}

// **The cross closes the app and not a page** (0.185.0, the owner: *«"Close" has to close the app, not go back, for that there is already
// "Back"»*): the arrow of the left corner is the one page back and the cross is the whole app, pages on top and all, with the
// page that asked for it taking the glass back —`shell::close_the_app` is that road, and it refuses a launcher the way the pinch
// does— (docs/30, docs/45).
void close_the_app() {
  const shell::LeaveOutcome out = shell::close_the_app();
  // **A door that did not open leaves the card where it is**: a launcher is the one page that is not left, and a page that did
  // not go is a page the panel is still over —the refusal is said in the line of the road out and not by closing the card— (docs/30,
  // docs/45).
  if (out == shell::LeaveOutcome::kNothing || out == shell::LeaveOutcome::kLauncher) return;
  // **And the card goes with the page it was over**: when the system already owes a whole page —the page of the app that asked
  // for this one— that paint is the one that erases the card, and a close does not pay for two washes of the glass.
  if (out == shell::LeaveOutcome::kClosedHome) {
    the_card_goes(/*paint=*/false);
    log_printf(pal::kLogInfo, "PANEL", "the cross: the app is closed and its page comes back");
    return;
  }
  log_printf(pal::kLogInfo, "PANEL", "the cross: the app is closed");
  the_card_goes(/*paint=*/true);
}

// **The restart and the shutdown of the board** (0.185.0): the card drops the hold of the page **without painting**, because the picture
// of the moment washes the whole glass in `gc16` —which is the paint the card would have paid—, and asks the shell for the one
// sequence the prompt asks for: two ways down of the same board are two things to keep in step (docs/30, docs/50).
void restart_the_board() {
  g_open = false;
  ui::forget_the_page_hold();
  log_printf(pal::kLogInfo, "PANEL", "the restart key: the board starts again");
  shell::reboot("the card of the bar");
}

void power_the_board_off() {
  g_open = false;
  ui::forget_the_page_hold();
  log_printf(pal::kLogInfo, "PANEL", "the power key: the board goes down");
  shell::power_off("the card of the bar");
}

// **The moon: the board sleeps and comes back with a key** (0.189.25, the owner: *«you add it to the drop-down panel of the system between the
// poweroff button and the reboot one»*): the card drops the hold of the page without painting —`power::deep_sleep_with_the_keys` paints
// the picture of the sleep, which is the paint the card would have paid— and asks the shell for the one sequence the prompt asks
// for with `deepsleep`, so two ways down of the same board are two things kept in step (docs/30, docs/50).
void sleep_with_the_keys() {
  g_open = false;
  ui::forget_the_page_hold();
  log_printf(pal::kLogInfo, "PANEL", "the moon key: the board sleeps with its keys awake");
  // **And if the board does not go down, it is said** (0.191.11): the picture of the sleep has already come off and the page is on its way back
  // (`power::request_sleep`), that is, what was missing was the word that links the two things in the log (docs/30, docs/50).
  if (!shell::deep_sleep("the card of the bar")) {
    log_printf(pal::kLogWarn, "PANEL", "the moon key: the board did not go down");
  }
}

// **The settings are an app, and which one it is `cfg` says** (0.185.0, 0.189.109, the owner: *«Link the Settings button of the drop-down
// panel of the system with the app <id: settings> If the app is not there nothing happens»*). The gear used to open the console —which is the
// app that speaks `cfg`— because there was no page of settings on the disk; now the page is there and the name is a choice of the
// person (`cfg settings <id>`, and `none` for a gear that does nothing), like the app of the start.
//
// **It is looked at before asking for it**: the shell closes the page in front before it starts the one it was asked for, so a name that is
// not on the disk would leave the board at the prompt —the app that asked gone and nothing in its place—. The door of the apps is
// the one that knows whether the name is an app of this board, and a gear that finds nothing does nothing and says it in the log
// (docs/30, docs/40).
// **A key that opens an app a person has chosen** (0.189.109, shared since 0.189.151): the gear of the settings
// and the padlock of the lock take the same road —the name is `cfg`'s, the app is looked up on the disk **before** it is asked
// for, and a board with nothing in front starts it instead of asking a page that is not there— and only the words of the log
// are their own (docs/30, docs/40, docs/90).
void open_a_chosen_app(const char* id, const char* name, const char* command) {
  if (id == nullptr || id[0] == '\0') {
    log_printf(pal::kLogInfo, "PANEL", "the %s key: no app of %s is chosen (`%s`)", name, name, command);
    return;
  }
  apps::Entry entry;
  if (!apps::read(id, entry)) {
    log_printf(pal::kLogWarn, "PANEL", "the %s key: there is no app '%s' on this board", name, id);
    return;
  }
  char why[96] = {0};
  // **With no page below, the clock makes it start and does not ask for it** (0.189.139): `ask_run` is one app asking for another
  // —it writes the name down, the page in front is closed and the new one starts at the next turn—, and a board that came back
  // from a sleep with nothing in front has no page to close: the key answered *«no app is in front to ask for another one»* and
  // a glass with no page kept no way to the settings at all. The system's own key starts the app the way the boot starts the
  // page of the start (docs/30, docs/40, docs/90).
  if (!shell::app_running()) {
    the_card_goes(/*paint=*/false);
    // **The card yes**: the person has to see which page arrives (0.179.33, docs/30, docs/40).
    shell::AStart start;
    start.id = entry.id;
    if (!shell::start_a_page(start)) {
      log_printf(pal::kLogWarn, "PANEL", "the %s key: '%s' did not come up", name, entry.id);
      return;
    }
    log_printf(pal::kLogInfo, "PANEL", "the %s key: %s comes up with no page under it", name, entry.id);
    return;
  }
  // **And the page that asks for it stays behind** (`back`): closing the page of settings comes back to where the person was, which is
  // what a card that opens an app from the bar owes the page under it (docs/30, docs/40).
  if (!shell::ask_run(entry.id, /*back=*/true, nullptr, nullptr, why, sizeof(why))) {
    log_printf(pal::kLogWarn, "PANEL", "the %s app is not there: %s", name, why);
    return;
  }
  the_card_goes(/*paint=*/true);
  log_printf(pal::kLogInfo, "PANEL", "the %s key: %s comes up", name, entry.id);
}

void open_the_settings() { open_a_chosen_app(cfg::settings_app(), "settings", "cfg settings <id>"); }

// **The padlock: the page that covers the glass** (0.189.151, the owner: *«The app "Lock" also has to come out, in the line of icons of Home,
// Settings, Back and Close»*). It is the page `cfg lock` names and not a second idea of what a lock is: the three moments the
// system covers the glass by itself are `kernel::lock`'s, and this key is the person asking for the same page now (docs/30, docs/60).
void open_the_lock() { open_a_chosen_app(cfg::lock_app(), "lock", "cfg lock <id>"); }

// **The house: the page of home, and nothing else** (0.189.139, the owner: *«We will add a new button to the system panel, an icon of a
// house to start HOME APP»*). It is the same door the system takes when the app in front goes and nobody asked for another one
// (`shell::start_the_home_app` asks nothing of the glass and starts the page of the start), so the key and the road out of a page
// cannot disagree about which app is home —it is `cfg::home_app()`, the name a person chose (docs/30, docs/40, docs/90).
//
// **With another page below it is asked for; with none, or over the house page itself, it is started**: the two cases are the two the gear
// has, and the reason is the same —a name written down for the next turn needs a page to close (`shell::ask_run`), and a board with
// nothing in front starts the app now— (docs/30, docs/40). **Over the house page itself the key is not painted since 0.189.153**
// (`key_is_there`), that is, the road of starting it again is only asked for by the race case: the card was painted with another
// app in front and the finger lifts when the home page is already there —and then what the person wants is what has been asked for,
// not a tap that does nothing (docs/30, docs/45).
void open_the_home() {
  const char* home = cfg::home_app();
  if (home == nullptr || home[0] == '\0') {
    log_printf(pal::kLogInfo, "PANEL", "the house key: no app of the start is chosen (`cfg home <id>`)");
    return;
  }
  apps::Entry entry;
  if (!apps::read(home, entry)) {
    log_printf(pal::kLogWarn, "PANEL", "the house key: there is no app '%s' on this board", home);
    return;
  }
  // **Over the page it would open, it starts it again** (0.189.140): the same road as a board with nothing in front —close what
  // there is and start it—, and since 0.189.153 that is only asked for by the race of the card painted before the page changed,
  // because over the home page the key is not there (docs/30, docs/45).
  const bool already = shell::app_running() && strcmp(shell::app_id(), entry.id) == 0;
  if (!shell::app_running() || already) {
    the_card_goes(/*paint=*/false);
    shell::AStart start;
    start.id = entry.id;
    if (!shell::start_a_page(start)) {
      log_printf(pal::kLogWarn, "PANEL", "the house key: '%s' did not come up", entry.id);
      return;
    }
    log_printf(pal::kLogInfo, "PANEL", "the house key: %s %s", entry.id,
               already ? "starts again from its first page" : "comes up with no page under it");
    return;
  }
  char why[96] = {0};
  if (!shell::ask_run(entry.id, /*back=*/true, nullptr, nullptr, why, sizeof(why))) {
    log_printf(pal::kLogWarn, "PANEL", "the house key: %s could not be asked for: %s", entry.id, why);
    return;
  }
  the_card_goes(/*paint=*/true);
  log_printf(pal::kLogInfo, "PANEL", "the house key: %s comes up", entry.id);
}

// **The three keys of the radio, and what they do** (0.190.219): each one is the road the prompt already has, not a second way of doing the same
// thing —`cfg::set_bt_on` is what `cfg bt on` calls, `cfg::set_wifi_on` is what `cfg wifi on` calls, `cfg::set_gps_on` is what
// `cfg gps on` calls— and the key only says it with a finger (docs/30, docs/45).
//
// **And the card stays where it is**: turning a radio on is not a page, that is, the key is painted again with the ink that is its due and the
// card does not move; what has happened is a line of the log and, if it has not happened, too.
void toggle_the_bluetooth() {
  const bool want = !cfg::bt_on();
  (void)cfg::set_bt_on(want);
  // **What rules is what the radio has done and not what it was asked** (0.190.183): `set_bt_on` saves the choice and, if the radio does not come up,
  // it goes back; that is, what is read here is the result and not the wish (docs/30, docs/50).
  if (cfg::bt_on() == want) {
    log_printf(pal::kLogInfo, "PANEL", "the bluetooth key: the radio is %s", want ? "on" : "off");
  } else {
    log_printf(pal::kLogWarn, "PANEL", "the bluetooth key: the radio did not come up (the log above says why)");
  }
}

void toggle_the_network() {
  // **Turning the radio on and off, and nothing more** (0.190.221, the owner: *«for the moment these buttons are to turn radios off and on»*): the first
  // attempt of this key connected to the saved network, and what the owner wanted is the switch —the same as `cfg bt`—. `cfg::set_wifi_on`
  // is the door the prompt uses the same way (`cfg wifi on|off`), that is, the key invents no road: turning it on installs the driver and
  // starts the station, and turning it off stops the driver and lets go of whatever there was (docs/30, docs/45, docs/50).
  const bool want = !cfg::wifi_on();
  (void)cfg::set_wifi_on(want);
  if (cfg::wifi_on() == want) {
    log_printf(pal::kLogInfo, "PANEL", "the wifi key: the radio is %s", want ? "on" : "off");
  } else {
    log_printf(pal::kLogWarn, "PANEL", "the wifi key: the radio did not come up (the log above says why)");
  }
}

void toggle_the_receiver() {
  // **The same switch as the button of the app and as `cfg gps on|off`** (1.0.13): turning it on means the system reads the sky and
  // aims the position at the card while the screen is on another page, and turning it off lets the module go (docs/30, docs/45, docs/50).
  const bool want = !cfg::gps_on();
  (void)cfg::set_gps_on(want);
  if (cfg::gps_on() == want) {
    log_printf(pal::kLogInfo, "PANEL", "the gps key: the receiver is %s%s", want ? "on" : "off",
               (want && !gps::powered()) ? " (it has not answered yet)" : "");
  } else {
    log_printf(pal::kLogWarn, "PANEL", "the gps key: the switch did not stay where it was put");
  }
}

// **Repainting a key that does not close the card**: one box of the card and not the whole card, because what has changed is the ink
// of a key and the glass charges for every pass (docs/30, docs/50).
void paint_the_key_back(Key which) {
  hal::ISurface* surface = display::surface();
  if (surface == nullptr) return;
  if (!key_is_there(which)) return;
  paint_the_key(*surface, which, /*pressed=*/false);
  display::present(hal::UpdateMode::kDu);
}

// **A button is its action**: the seven of the card, one switch, so the paint, the hit test and the press cannot disagree about what
// a key does (docs/30, docs/45). **The four that navigate have their switch in `panel_low`** (0.192.24), and the actions are
// these below, shared (docs/30).
void run_the_key(Key which) {
  switch (which) {
    case Key::kLock:
      open_the_lock();
      return;
    case Key::kReboot:
      restart_the_board();
      return;
    case Key::kDeepSleep:
      sleep_with_the_keys();
      return;
    case Key::kBluetooth:
      toggle_the_bluetooth();
      // **And the key is painted again with the ink that is its due** (0.190.219): the press turned it over and the state it says may have
      // changed, that is, what is on the glass has to be said again or the key would lie until the next touch (docs/30, docs/92).
      paint_the_key_back(which);
      return;
    case Key::kWifi:
      toggle_the_network();
      paint_the_key_back(which);
      return;
    case Key::kGps:
      toggle_the_receiver();
      paint_the_key_back(which);
      return;
    default:
      power_the_board_off();
      return;
  }
}

// **The button sinks while the finger is on it** (0.185.0, the owner: *«like any button it sinks when pressed»*): the card is ink on the
// glass and not a page of controls, so the press is a paint of that key with its face turned over, one box of sixty-four and not the
// card, and only then does its action run (docs/30, docs/50).
void press_the_key(Key which) {
  hal::ISurface* surface = display::surface();
  if (surface == nullptr) return;
  paint_the_key(*surface, which, /*pressed=*/true);
  display::present(hal::UpdateMode::kDu);
  // **The key stays sunk under the action and the state goes with the card**: the tap is the last thing this key does, and a
  // card that is put away leaves nothing to paint back (docs/30).
  g_sunk = static_cast<int16_t>(which);
}

void pull_it_out() {
  if (g_open) return;
  g_open = true;
  // **What is there is asked again** (0.190.81): an app may have been installed or deleted since the last time the card
  // came out, and what is painted is what is there now and not what was there (docs/30, docs/40).
  read_what_is_present();
  // **The page is held before the card is painted** (0.179.22): a frame of the app that arrived between the two would be a
  // frame the card has to erase, and the e-ink would pay it twice (docs/30, docs/50).
  ui::hold_the_page(true);
  paint();
  log_printf(pal::kLogInfo, "PANEL", "pulled down: the card is %u rows under the bar",
             static_cast<unsigned>(card_height()));
}

void put_it_away() {
  if (!g_open) return;
  g_open = false;
  // **A sunk key does not outlive the card**: a key that was painted turned over and whose card goes away would be a
  // repaint of the page under it the next turn (docs/30, docs/50).
  g_sunk = -1;
  // **The page comes back whole** (0.179.22): the card left ink that is not the page's, and the frame the app drew while it
  // was out never reached the glass. One wash of the view is the two of them.
  ui::hold_the_page(false);
  log_printf(pal::kLogInfo, "PANEL", "put away: the page is back");
}

}  // namespace

void boot() {
  // A boot is a glass that nobody has touched: the card of the run before is not on it and the page owes nothing.
  g_open = false;
}

bool open() { return g_open; }

uint16_t height() { return card_height(); }

// **The four keys that navigate** (0.192.24): the bottom card paints them and these two doors are what knows and what they do, with
// the same questions as always —the portal, the shell and the page that is below— and no second idea of what going back or
// closing is (docs/30, docs/45).
bool key_box_of(uint8_t key, int16_t& x, int16_t& y, uint16_t& w, uint16_t& h) {
  if (key >= kKeyCount) return false;
  const Key which = static_cast<Key>(key);
  if (!key_is_there(which)) return false;
  const KeyBox box = key_box(which);
  x = box.x;
  y = box.y;
  w = box.w;
  h = box.h;
  return true;
}

// **And the four below, which `panel_low` knows**: this file has not got their geometry since 0.192.24 —the other card
// paints them— and what it does is ask for it (docs/30).
bool page_key_box(PageKey which, int16_t& x, int16_t& y, uint16_t& w, uint16_t& h) {
  return panel_low::key_box_of(static_cast<uint8_t>(which), x, y, w, h);
}

bool a_page_key_is_there(PageKey which) {
  switch (which) {
    case PageKey::kSettings:
      return the_settings_key_is_there();
    case PageKey::kHome:
      return the_home_key_is_there();
    case PageKey::kClose:
      return the_close_key_is_there();
    default:
      return the_back_key_is_there();
  }
}

void press_a_page_key(PageKey which) {
  switch (which) {
    case PageKey::kSettings:
      open_the_settings();
      return;
    case PageKey::kHome:
      open_the_home();
      return;
    case PageKey::kClose:
      close_the_app();
      return;
    default:
      go_back_a_view();
      return;
  }
}

void look_at_what_is_there() { read_what_is_present(); }

void poll() {
  if (!display::available()) return;
  // **On the phone the card does not exist and the drag is not its** (26/12/2026, the owner: *«En la versió android
  // deshabilita el desplegable superior, habilita tot, Bluetooth, wifi i gps per defecte. Recorda a treure el gest
  // també»*): the phone is a board that drives the screen of another device and the three switches of this card are
  // already on there —the radio is the network of the phone and the receiver is the one it carries—, so what is left
  // of the card is a page of keys with nothing to switch. **The gesture goes with it**: the pull from the top rows is
  // not taken out of the queue here, so it is the page's, which is what a finger that walks the top of an app expects
  // (docs/30, docs/50, docs/85).
  if (hal::platform().caps().has(hal::kCapLauncher)) return;
  // **A page that went away takes the card with it** (0.179.22): another app took the view, or the glass turned, and the
  // hold was dropped by whoever did it. What is on the glass is washed by that change, so the card goes without a paint.
  // **And it says so** (0.179.42): this is the one close that is not the person's —no finger, no cross—, and a card that
  // disappeared with nothing in the log was a card the owner could not account for. It can only come from the system now:
  // while the card is out the app's turn is not run, so the app cannot drop the hold of the page it is behind.
  if (g_open && !ui::page_held()) {
    g_open = false;
    log_printf(pal::kLogWarn, "PANEL", "the card went with the page it was over");
    return;
  }
  if (!g_open) {
    // **And with the bottom card over it, it does not open** (0.192.23): the drag that would pull this one out is the one that puts the
    // other away, and it belongs to the other.
    if (panel_low::open()) return;
    // **The pull that opens the card is measured on the GLASS and not on the view** (0.192.33, the owner: *«BECAUSE THE FUCKING SYSTEM BARS NO?»*).
    // What opens the card is a drag that begins on the first rows of the glass and goes mostly down: `take_a_drag_down_from_the_bar`
    // asked it with `on_the_bar`, a conclusion of the turn of the frame that a view with no offset could leave at zero —and then
    // every finger of the bar was the page's and both cards were dead while the pages still worked—. The row of the glass cannot
    // say that. **And if the bar is not on the glass at all** —an app with the whole glass, docs/46 D1— the same gesture is the
    // person asking for the bar: it comes back and the card hangs from it (the same road that opened 0.192.32, docs/30).
    touch::Gesture gesture;
    if (!touch::take_a_drag_down_from_the_system_rows(kPullPx, gesture)) return;
    if (!bar::visible() && !ui::full_screen(false)) {
      log_printf(pal::kLogWarn, "PANEL", "a pull from the whole glass did not give the bar back");
      return;
    }
    pull_it_out();
    // **And WHAT HAS HAPPENED BEFORE THE CARD CANNOT CLOSE IT** (0.179.44): the gestures of the queue are the ones the
    // page was told about or nobody was, and a tap of a moment ago is a tap that happened **before** there was a card to
    // dismiss. It was the fault that made the card open and close on the same pull: the drag pulled it out, and the tap
    // that was waiting in the queue put it away on the very next turn, with no finger on the card at all —the board's log
    // showed `pulled down` and `put away` with nothing in between— (docs/30, docs/50).
    touch::forget_gestures();
    return;
  }
  // **The ways out are the person's** (0.179.42, 0.179.49). The owner: *«Nobody must be able to close the panel except the user,
  // tapping outside the drop-down zone»*, and then *«add also the swipe up from outside the panel, which makes the closing
  // much more natural»*. So, while the card is out:
  //   - a **tap on one of the five keys** does what that key says —the arrow one page back, the cross the app closed, and the
  //     three of the middle the settings, the restart and the power off—, and they are the only things on the card that answer a
  //     finger (`key_is_there` is false for a key that would do nothing: the cross over a launcher, the arrow on the only page);
  //   - a **tap outside its rows** —the page below it, or the bar it hangs from— puts the card away. A tap **on** the card is
  //     the card's: the switches that come later will take their taps, and the rows are not a thing to dismiss with;
  //   - and a **drag up that begins outside it** puts it away too. That is the gesture the page under the card would use for
  //     its own scroll —which is why 0.179.42 took it away— and the reason it is back is that the same version stopped the
  //     app: while the card is out there is no scroll underneath, so a hand that swipes up there is telling the card to go.
  //     A drag that begins **on** the card is still the card's and does nothing.
  // What is left is nobody's: the app hears none of it, and its turn is not run while the card is out (`kernel.cpp`), so
  // nothing but this function can close the card (docs/30).
  touch::Gesture gesture;
  // **The finger that is on it right now**: the contact of the last turn is what sinks a key, because a tap is only a gesture when it
  // ends and a button that goes down on the way up is a button nobody sees move (docs/30, docs/50).
  {
    hal::TouchPoint live[touch::kMaxPoints];
    const uint8_t down = touch::points(live, touch::kMaxPoints);
    int16_t under = -1;
    if (down > 0) {
      Key held = Key::kPowerOff;
      if (the_key_under(live[0].x, live[0].y, held)) under = static_cast<int16_t>(held);
    }
    if (under != g_sunk) {
      hal::ISurface* surface = display::surface();
      if (surface != nullptr) {
        // **A key that is no longer there is not repainted** (0.189.117): `g_sunk` is the key the finger is on, and it outlives the
        // card that had it —the arrow of a page that went back is not a key of the card of the page below, which has one page
        // and no way back—. Painting it here put the arrow of the page before on the card of the one after, with `views` at
        // zero and the loop of `paint()` skipping it, which is what a case of the panel found on the glass (docs/30, docs/45).
        if (g_sunk >= 0 && key_is_there(static_cast<Key>(g_sunk))) {
          paint_the_key(*surface, static_cast<Key>(g_sunk), /*pressed=*/false);
        }
        if (under >= 0) paint_the_key(*surface, static_cast<Key>(under), /*pressed=*/true);
        display::present(hal::UpdateMode::kDu);
      }
      g_sunk = under;
    }
  }
  while (touch::take_gesture(gesture)) {
    if (gesture.kind == nullptr) continue;
    // **A finger that rests on it is a tap too** (0.185.2): a key of the card is a button of this glass and a person who rests a
    // finger on it for a second has pressed it —the gesture of a contact held that long is `long` and not `tap`, and the card
    // answered nothing at all: the gear stayed turned over and the settings never came (measured on the emulator)— (docs/30).
    if (strcmp(gesture.kind, "tap") == 0 || strcmp(gesture.kind, "long") == 0) {
      Key which = Key::kPowerOff;
      if (the_key_under(gesture.x, gesture.y, which)) {
        touch::forget_gestures();
        // **The button sinks and then does what it says**: the press is the paint of that key turned over, which is what a finger on a
        // key of this system sees, and the action comes after it (docs/30, docs/50).
        press_the_key(which);
        run_the_key(which);
        return;
      }
      if (!on_the_card(gesture)) {
        touch::forget_gestures();
        put_it_away();
        return;
      }
      continue;
    }
    if (strcmp(gesture.kind, "drag") != 0 || on_the_card(gesture)) continue;
    // **Up and more up than sideways**, the same shape the pull has: a finger that walks the page sideways is not
    // asking for the card to go anywhere.
    const int32_t up = -static_cast<int32_t>(gesture.dy);
    const int32_t sideways = (gesture.dx < 0) ? -static_cast<int32_t>(gesture.dx) : gesture.dx;
    if (up < kPushPx || up < sideways) continue;
    touch::forget_gestures();
    put_it_away();
    return;
  }
}

}  // namespace panel
}  // namespace kernel

#endif  // LUNOK_GLASS
