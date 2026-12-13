// **The icons of the system bar, brought over from PaperOS with their sizes** (0.189.56, the owner: *«the PaperOS project has
// exquisite icons in its system bar, usb, wifi, bluetooth and the battery icon, I would say also the charging
// one… Let's bring these icons to the lunokOS system bar. The lunokOS system bar is a bit shorter than the one of
// PaperOS, I want to use the same icons, without scaling them for the difference in the height of the bar»*).
//
// **They are not a pixel file: they are drawings made of lines and rectangles** (`PaperOS/src/ui/title_bar.cpp`, the functions
// `drawWifiGlyph`, `drawBluetoothGlyph`, `drawSerialGlyph`, `drawNtpGlyph`, `drawBatteryGlyph` and `fillBolt`), and that is why they
// can be brought over without scaling them: each one measures itself against the box it receives, and what this module does is give them **the
// box of the paper project** —40 × 28 for the four glyphs and 46 × 26 for the battery figure— and that is it. A shorter
// bar does not touch the drawing: what the bar decides is **where** the box goes, not how big it is (docs/50, docs/92).
//
// **The ink the paper project measured on the screen** (18/10, `captures/`): the WiFi fan **31 × 27**, the
// upside-down USB mark **38 × 21**, the Bluetooth rune **18 × 26** and the NTP hourglass **19 × 21**. The box of
// 40 × 28 is the one that holds all four and the one that leaves a row of air, which is what keeps the drawing off the edge
// of what is sent to the panel.
#ifndef LUNOK_KERNEL_BAR_ICONS_H
#define LUNOK_KERNEL_BAR_ICONS_H

#include <stdint.h>

#include "hal/hal.h"

namespace kernel {
namespace bar_icons {

// **The boxes of the paper project, and they are the only sizes of this file**: `IconW`/`IconH` for the four status
// glyphs and the battery one, which is not a status but a reading and that is why it has its own (`BatteryGlyphW/H`, 46 × 26).
const uint16_t kIconW = 40;
const uint16_t kIconH = 28;
const uint16_t kBatteryW = 46;
const uint16_t kBatteryH = 26;

// **The states of the bar**: the network, Bluetooth, the serial port cable, the hourglass —something that counts
// down: the clock that is being set or the timer somebody left running— and the bedside clock of an armed alarm
// (0.189.57, the owner: *«Add also next to the clock the alarm in the alarm-clock style and the hourglass for
// the timer»*).
enum Kind : uint8_t {
  kWifi = 0,
  kBluetooth,
  kSerial,
  kHourglass,
  // **The bedside clock of the alarm** (0.189.58): `U+23F0 ALARM CLOCK` from Noto, because the owner asked for it for real
  // —*«I want a bedside clock»*— and three attempts to draw it with lines at twenty pixels came out a cell, a
  // cell and a smiley (docs/50, docs/92). It is the only icon here that is a bitmap, and `tools/make_bar_icon.py` writes it.
  kAlarm,
  // **The sight of the sky receiver** (1.0.12, the owner: *«The GPS will show an icon in the system bar the way wifi, serial,
  // bluetooth...»*): it lights up while the module is on and the system reads it, whether or not it has a position —a sight with no dot is
  // a receiver that sees nothing, and the drawing cannot say all of it (docs/30, docs/50).
  kGps,
};

// **How much ink each drawing takes inside its box**: the box of the paper project is 40 x 28 and the drawings are
// narrower than that —the fan 31, the mark of the port 38, the rune 18 and the hourglass 19—, so the bar can place two of
// them **by the ink they have** and not by a box with air in it (0.189.57). The drawings do not change size: what changes
// is how much of the strip each one asks for.
struct Ink {
  uint8_t w;
  uint8_t h;
};

Ink ink_of(Kind kind);

// **A glyph, in the box it is given**: `x`/`y` are the corner of the **40 x 28 box of the paper project**, which is
// the one the drawing measures itself against, and the ink falls centred in it —`ink_of` says where—. `ink` is the ink level (0 on a paper bar, because this
// system is two-tone) and the drawing does not leave the box more than the paper project let it —the WiFi
// fan has the radii of a 40 box and grows with the width, which is what keeps it from having to be scaled for the bar.
void glyph(hal::ISurface& surface, Kind kind, uint16_t x, uint16_t y, uint8_t ink = 0);

// **The battery figure**, with its level from zero to four bars and the bolt when the board is being powered: it is the
// same drawing as the one of the paper project, with its four bars, its nub and its six-dot bolt.
void battery(hal::ISurface& surface, uint16_t x, uint16_t y, int level, bool charging, uint8_t ink = 0);

}  // namespace bar_icons
}  // namespace kernel

#endif  // LUNOK_KERNEL_BAR_ICONS_H
