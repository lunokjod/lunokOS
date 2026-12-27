// The strip of the system at the top of the glass: the hour, the title and the charge (docs/30).
#include "kernel/meter.h"
#include "alarms/alarms.h"
#include "kernel/bar.h"
#include "kernel/cfg.h"

#include <stdio.h>
#include <string.h>

#include "kernel/bar_icons.h"
#include "kernel/bluetooth.h"
#include "kernel/display.h"
#include "kernel/font.h"
#include "kernel/gps.h"
#include "kernel/net.h"
#include "kernel/power.h"
#include "kernel/serial.h"

// **Nothing of this file exists on a board without a glass** (0.179.9): this is the bar of the system —the hour,
// the title of the app in front and the charge, on the top rows— and a board with no screen can never run a line
// of it. The question is asked of the board and not of a name in this file: `LUNOK_GLASS` is one line of its
// `board/identity.h`, and it is what decides which translation units exist at all. The five boards of the project
// without a panel —the two ATOMs, the bare ESP32, the T-Koala and the TimerCamera— carry neither this code nor the
// libraries it pulls (docs/50, docs/75).
#include "board/identity.h"

#if LUNOK_GLASS

namespace kernel {
namespace bar {
namespace {

// **The height of the strip, and the size of its letters.** It was 28 rows —a glyph doubled to fourteen and
// air— and 28 rows with a doubled glyph is a bar that reads only from close up. It is **48 rows** now, and the
// letters are the ones the paper project gives its bar (docs/50, docs/92): **a line of 33 px** —its `fontSmall`—
// with six rows of air above, six below and the black line of two at the bottom, which is 6 + 33 + 7 + 2 = 48.
const uint16_t kBarHeight = 48;
// **The bottom band** (0.190.287): twenty rows, which is enough for a finger to find it and little enough for the page not to suffer (the
// view of a landscape Paper goes from 492 to 472 rows). It is the system's and not an app's (docs/30, docs/50).
const uint16_t kBottomHeight = 20;

// **`scale` 3 of the face of the system is a line of 33 px**, which is the line the paper project's bar has: `kOutlineLine`
// is eleven pixels and a title bar is not the place for the text of a page (docs/92).
const uint8_t kScale = 3;
// Where the text starts, above and to the left, leaving air at the edges.
const uint16_t kPaddingX = 12;
// **And the air of the two ends of a phone** (26/12/2026, the owner: *«Deixa més espai a l'esquerra per l'hora, es una pantalla amb
// vores arrodonides i es talla el primer numero. Desplaça una mica a l' esquerra tota la banda dreta»*): the glass of a phone has
// rounded corners, which is where the hour on the left and the charge on the right sit, so both margins grow —the hour a little
// more than the figure of the battery, which is shorter and does not reach so far up— and the whole band of the right moves to
// the left with it (docs/50, docs/90).
const uint16_t kPhonePaddingX = 28;
// The air between the hour, the title and the charge: two things that touch are two things nobody can
// tell apart (docs/30).
const uint16_t kTitleGap = 8;
// **And on a phone the title is written after the hour and not centred** (27/12/2026, the owner: *«posar el títol de la
// finestra a l'esquerra, rera l'hora amb un espai prudencial»*): the notch of the glass is ignored for now, the strip of
// a phone reads from the hour outwards, and the air between the two is the one of a thing that begins and not the one of
// two neighbours (docs/50, docs/86).
const uint16_t kPhoneTitleGap = 20;
// **The air between the icons and the figure** (0.189.56): the four icons and the battery figure come from the paper project at
// 40 × 28 and 46 × 26 —their own size, not scaled to a bar that is 48 rows— and they are separated by this, which is the
// `gap` the paper project's right column has.
const uint16_t kIconGap = 10;
// Where the icons sit: the middle of the strip above its line, and **the bar does not square them down**: 28 rows in 46
// (48 minus the two of the line) leaves nine of air above and below, which is what makes the drawing sit on the line of
// the text and not on the paper.
const uint16_t kIconTop = (48 - 2 - bar_icons::kIconH) / 2;
const uint16_t kFigureTop = (48 - 2 - bar_icons::kBatteryH) / 2;
const uint16_t kTextTop = 6;
// The black line under the bar.
const uint16_t kLineHeight = 2;

// The charge is read from the board at most this often: it moves in minutes, not in turns, and a
// reading is an ADC conversion (docs/50). Half a minute is soon enough for a number that changes once
// in an hour, and it keeps the reading off the turn a person is typing in.
const int64_t kBatteryEveryMs = 30000;
// The cable is not the charge: it is a register of the charger and it is asked every half second, which is what it takes a person to see that
// they plug it in. Half a minute for a cable icon is an icon that is not there when it should be.
const int64_t kCableEveryMs = 500;
// **The window of the charge retry** (0.189.112): the strip takes its first paint at the boot of the bar, and the bar boots
// before the kernel does —before the power of the board, which is after the shell—, so the gauge may still be coming up and the
// box of the charge comes out saying `--` with no figure under it. A bar that has **never** known the charge therefore asks
// again during its first ten seconds, which is the boot of the board, and not for ever: after that a gauge that has not
// answered is a gauge that is not there, and the strip goes back to the half minute of `kBatteryEveryMs` like a bar that knows
// its cell (docs/50, docs/85).
const int64_t kChargeTryForMs = 10000;
// **And the retry has a floor** (0.189.142): the window above is ten seconds, and a turn of the loop is not a millisecond —an app
// draws a frame per turn and the console echoes a character per turn—, so asking the gauge "on every turn of the window" is
// asking it thousands of times if the board's gauge never answers (an ATOM, or a Paper whose ADC reads nothing). A quarter of a
// second is forty reads in the whole window, which catches a gauge that comes up late and does not turn the boot into a
// conversion per turn (docs/50, docs/85).
const int64_t kChargeTryEveryMs = 250;
int64_t g_boot_ms = 0;
// And the hour, at most this often. **A turn of the loop is not the place to read hardware**: the
// console echoes one character per turn and an app draws one frame per turn, and an I2C read of the
// clock chip on each of them is a keyboard that does not keep up (measured on the board, 1/11).
const int64_t kClockEveryMs = 2000;

// **The charge has to move by this much to be a change.** The gauge is an ADC behind a divider and a
// reading of 83 comes back as 84 on the next one; the bar shows the number but it does not repaint for
// a pixel of electricity, because a repaint is ink and the ink is not free (docs/50).
const int kChargeDeadBand = 2;

// What the bar knows: the minute and the charge. One read makes one of these, and one paint draws one
// of them — **the values are read once and carried**, so what is drawn is exactly what was compared
// (measured on the board, 1/11: reading again inside the paint made the bar repaint itself every half
// minute with nothing changed) (docs/30).
struct Status {
  uint32_t minute = 0;
  bool has_battery = false;
  int percent = 0;
  // **And whether the board is being powered** (0.189.56): the bolt of the battery figure is drawn from this and the four bars are
  // not, which is the paper project's rule (docs/50).
  bool charging = false;
  // **And whether there is a cable in it, which is not the same** (0.192.12, the owner: *«And why is the usb icon not seen when it is plugged in?»*): a
  // full cell on a cable answers `done` and does not charge, and the mark of the port went out with the cable plugged in. The sign is «there is a cable»,
  // and the bolt of the figure is still «it is filling up» (docs/30, docs/50).
  bool cable = false;
};

// **The states of the icons** (0.189.56): the radio is on (the fan), a provisioning is running over Bluetooth (the rune),
// the cable is charging or an app has the port (the USB mark), something is counting down (the hourglass: the clock being
// set from the network, or the timer somebody left) and an alarm is set (the alarm clock, 0.189.57). They are read every
// turn —they are words of the kernel's own memory and not a device— and they are compared, because a bar that paints an
// icon that did not change is spent ink (docs/30, docs/50).
struct Signs {
  bool wifi = false;
  bool bluetooth = false;
  bool serial = false;
  bool hourglass = false;
  bool alarm = false;
  // **And the sky receiver** (1.0.12): the module is on and the system reads it, even if there is no app open —a board
  // that tracks the way to the card has to say that it is doing it— (docs/30, docs/50).
  bool gps = false;

  bool operator==(const Signs& other) const {
    return wifi == other.wifi && bluetooth == other.bluetooth && serial == other.serial &&
           hourglass == other.hourglass && alarm == other.alarm && gps == other.gps;
  }
  bool operator!=(const Signs& other) const { return !(*this == other); }
};

hal::IPlatform* g_platform = nullptr;
char g_title[48] = {0};
bool g_title_changed = true;
// **The glass under the bar changed** —a turn, a new size, the boot— and the whole strip is owed, not one box of it.
bool g_whole_changed = false;
bool g_drawn = false;
// **Whether the strip is on the glass** (0.136.0): false while an app has asked for the whole glass, and then no turn
// of the bar paints anything at all (docs/30, docs/46 D1).
bool g_visible = true;

// What is on the glass, and the last values read, which may be newer than it.
Status g_shown;
Status g_read;
// **The icons that are on the glass** (0.189.56): the four signs of the last paint, which is what the turn compares with the
// four of now to know whether an icon has to go up or down (docs/50).
Signs g_shown_signs;
int64_t g_clock_read_ms = 0;
int64_t g_battery_read_ms = 0;
// The last time the cable was asked about and what it answered, so the port icon does not wait for the half minute of the charge.
int64_t g_cable_read_ms = 0;
// **The band of a demonstration** (0.189.57): the emulator's `--signs` sets this flag and the five icons light up, which is
// the only way to look at the whole bar at once. On the board there is nothing that sets it to true.
bool g_demo_signs = false;

// The only place the bar asks the board anything, and **it asks only what is due**: reading the gauge
// because the clock is due would be an ADC conversion every two seconds for a number that moves twice
// an hour (docs/50).
Status read_status(bool clock_due, bool battery_due) {
  Status status = g_read;
  if (clock_due) {
    hal::IClock* clock = (g_platform != nullptr) ? g_platform->clock() : nullptr;
    int64_t epoch_ms = 0;
    if (clock != nullptr) {
      // The hour, from the chip, on every turn of the bar (docs/30, docs/50).
      meter::Scope scope(meter::kClockNow);
      epoch_ms = clock->epoch_ms();
    }
    // **The hour of the band is the person's** (0.189.130): the epoch is UTC and the hour a person reads is the epoch plus the
    // offset of the board —`cfg::offset_minutes()`, the map's hour and the hour of summer—, which is the same number
    // `time.date()` gives an app. The strip was showing UTC while every page showed the local hour, that is two hours on the same
    // glass with a zone that was not zero (the owner: *«every access to the hour has to be the same everywhere»*) (docs/30, docs/60).
    const int64_t shift_ms = static_cast<int64_t>(cfg::offset_minutes()) * 60000;
    const int64_t local_ms = epoch_ms + shift_ms;
    status.minute = (local_ms < 0) ? 0 : static_cast<uint32_t>(local_ms / 60000);
  }
  if (battery_due) {
    int mv = 0;
    int percent = 0;
    bool charging = false;
    // **El gauge, del platform i no de `power::`** (0.189.57): `bar::boot` runs before `power::boot` —the strip is painted
    // before the power of the board exists, which is after the shell—, and `power::battery` answers nothing until then. The
    // boot asks the gauge the same way for the picture of the hold, and the object is the one `power` is given later
    // (docs/50). Without this the charge box said `--` and no figure was drawn for the whole half minute of
    // `kBatteryEveryMs` (found by the owner, 15/11).
    hal::IPower* gauge = (g_platform != nullptr) ? g_platform->power() : nullptr;
    meter::Scope scope(meter::kPowerBattery);
    const bool known = (gauge != nullptr) && gauge->battery(mv, percent, charging);
    status.has_battery = known;
    if (!known) {
      mv = 0;
      percent = 0;
      charging = false;
    }
    status.percent = percent;
    status.charging = charging;
    // **El cable, preguntat a part** (0.192.12): `on_a_cable()` is the board's own answer —the BQ25896's `VBUS_STAT` on the T5S3, which
    // is the state of the input and not a measurement of it (1.0.3)— and it is asked here, in the same half minute of the battery,
    // because a bus transaction per turn for an icon would be the whole turn paid for a mark (docs/30, docs/50).
    status.cable = (gauge != nullptr) && gauge->on_a_cable();
  }
  return status;
}

// **This board is a phone** (26/12/2026): what the strip of the system has to say on a phone is not what it says on a
// board, and what changes is the air of the ends of the bar, the band of the bottom —which on a phone does not exist at
// all— and the two radio marks, which on a phone say «in use» (docs/50, docs/85).
bool a_phone() { return g_platform != nullptr && g_platform->caps().has(hal::kCapLauncher); }

// **The states, read from the kernel** (0.189.56): the fan says the radio is on —whatever it is doing—, the rune says a
// provisioning is running over Bluetooth, the mark of the port says there is a cable (the board is being fed or an app has
// the wire), the hourglass says something is counting down and the alarm clock that an alarm is set (0.189.57). They are
// words of the kernel's own memory and not a device, so asking them every turn costs nothing (docs/30, docs/50, docs/60).
Signs read_signs(const Status& status) {
  Signs signs;
  // **The fan says the radio is on, whatever it may be doing** (the paper project's rule): a scan, an association and
  // a page being downloaded are all the radio on, and the state of the station alone would leave the fan dark during a scan
  // (docs/30, docs/50).
  signs.wifi = net::available() && (net::state() != 0 || net::busy());
  // **The rune is the radio on and not only a provisioning** (1.0.12): `net::over_bluetooth()` was the BLE provisioning phase, so
  // a keyboard switched on, a mouse or the beacon left the bar without the mark even though the radio was working. What the
  // rune says is what the wifi fan says: the radio can work (docs/30, docs/50).
  signs.bluetooth = bt::available() && bt::is_on();
  // **And on a phone the two marks mean «in use»** (27/12/2026, the owner: *«Ningú està utilitzant bluetooth i veig
  // l'icona a la barra de tasques... si solucionem això, hi haurá lloc per el gps»*): the two radios of a phone are
  // Android's and they are on all the time —they are its own switches—, so a fan and a rune that only said «there is a
  // radio» were two marks that lied and took the room of the sight of the sky, which is the one mark a phone has to
  // give. The fan says the phone has a network —`net::is_up()`, which on the phone is the radio of Android answering
  // that the phone is on one— and the rune somebody at the other end of the radio or a host side that is up.
  // **A request on the wire was the first reading and it left the fan dark** (27/12/2026, the owner: *«revisa perqué no
  // surt l'icona wifi a la barra de sistema amb android i la wifi conectada»*): the mark is «in use» and a network that is
  // up is being used, while a job lasts a moment and the strip is a thing a person reads when nothing is running (docs/50,
  // docs/86).
  if (a_phone()) {
    signs.wifi = net::available() && net::is_up();
    signs.bluetooth = bt::available() && bt::is_on() && (bt::a_peer_is_there() || bt::host_is_up());
  }
  // **And the sight of the sky, only when someone is looking at it** (1.0.12, and 1.0.15 the owner: *«the GPS icon in the bar only when the GPS is in
  // use»*): it is not enough for the module to have power —the sky clock leaves it on and a manual `gps on` too—, so the
  // mark says that the receiver is working for someone: the background switch or a page that has just asked for the position (docs/30, docs/50).
  signs.gps = gps::in_use();
  // **And the mark of the port is a cable, not a charge** (0.192.12): `serial::claimed()` is an app that has the wire, `status.cable` is a
  // charger that sees a supply, and `status.charging` stays in the mix for a board that only knows how to say that it is filling up (docs/30).
  signs.serial = serial::claimed() || status.cable || status.charging;
  // **The hourglass is a thing that counts down** (0.189.57, the owner: *«the hourglass for the timer»*):
  // the clock being set from the network and a timer somebody left are the same thing to a person looking at the bar, and
  // the drawing of the paper project says exactly that.
  signs.hourglass = net::syncing_clock() || alarms::has_once();
  // **I el despertador, una alarma posada**: a repeating alarm is the one a person set for a time of day, and it is the
  // alarm clock of the bar (docs/60).
  signs.alarm = alarms::has_repeating();
  // **The demo**: the emulator's `--signs` lights the five, which is the only way to look at the whole band at once.
  if (g_demo_signs) {
    signs.wifi = true;
    signs.bluetooth = true;
    signs.serial = true;
    signs.hourglass = true;
    signs.alarm = true;
    signs.gps = true;
  }
  return signs;
}

// **The level of the figure, from zero to four bars**, rounded to the nearest quarter: the paper project's `batteryLevelOf`,
// and the number comes from the same reading as the percentage beside it (docs/50).
int battery_level_of(int percent) {
  if (percent < 0) return 0;
  const int level = (percent * 4 + 50) / 100;
  return (level > 4) ? 4 : level;
}

void format_time(uint32_t minute, char* out, size_t cap) {
  // **The hour of the clock, in UTC.** The system has one epoch and no zone: a zone is a setting, and
  // the day there is one it is one line here and not a guess (docs/60).
  snprintf(out, cap, "%02u:%02u", static_cast<unsigned>((minute / 60) % 24),
           static_cast<unsigned>(minute % 60));
}

void format_charge(bool has_battery, int percent, char* out, size_t cap) {
  if (!has_battery || percent < 0) {
    snprintf(out, cap, "--");
    return;
  }
  if (percent > 100) percent = 100;
  snprintf(out, cap, "%d%%", percent);
}

// **The three boxes of the strip** (0.85.2): the hour on the left, the title in the middle and the charge on the right.
// Each one is measured from the widest text it can carry —"00:00" and "100%"— so a box is where it was on every paint
// and one of them can be cleaned and drawn again on its own. The boxes do not touch, so a repaint of one is a repaint of
// one (docs/50, docs/85).
//
// **And the drawing has two levels** (0.179.40): the paper of the strip, the line under it and every run of a letter are
// `fill_rect` of level fifteen or level zero —`font::draw` puts one level down and not four shades—, which is what lets
// the wash that does not blink land **on** the level instead of close to it (docs/50).
struct Box {
  uint16_t x;
  uint16_t y;
  uint16_t w;
  uint16_t h;
};

struct Layout {
  uint16_t panel_w;
  Box time;
  Box title;
  Box charge;
  Box figure;
  // **The boxes of the icons, indexed by the drawing and by the width of its ink** (0.189.57): a box of 40 for a drawing
  // of 18 is 22 pixels of air that the title cannot use, and with five icons on the strip that air is the title. **Una icona
  // switched off has no box**: the box is born and dies with the sign, and the title takes the room back. The price is that the
  // title moves when an icon comes or goes —a whole strip repaint, which is what `poll()` does when the signs change—, and
  // the alternative was a title of 20 pixels with five boxes standing empty (docs/50).
  Box icons[6];
};

// **An icon to the right of what is already there**: the box is as wide as the ink of the drawing and one line tall, and it is where the
// drawing goes —the drawing itself is still measured on the paper project's 40 x 28—. A sign that is not lit gets no box.
int32_t place_icon(const Signs& signs, bar_icons::Kind kind, int32_t edge, int32_t floor_x, Box* out) {
  out->x = 0;
  out->y = 0;
  out->w = 0;
  out->h = 0;
  const bool lit = (kind == bar_icons::kWifi)        ? signs.wifi
                   : (kind == bar_icons::kSerial)    ? signs.serial
                   : (kind == bar_icons::kBluetooth) ? signs.bluetooth
                   : (kind == bar_icons::kHourglass) ? signs.hourglass
                   : (kind == bar_icons::kGps)       ? signs.gps
                                                     : signs.alarm;
  if (!lit) return edge;
  const bar_icons::Ink ink = bar_icons::ink_of(kind);
  const int32_t x = edge - kIconGap - static_cast<int32_t>(ink.w);
  if (x <= floor_x) return edge;
  *out = Box{static_cast<uint16_t>(x), kIconTop, ink.w, bar_icons::kIconH};
  return x;
}

// **The air of the two ends of the strip on this board**: a phone has the corners of the glass rounded and they eat the first
// number of the hour, so the two margins are wider there and the only place that decides it is here (docs/50).
uint16_t padding_x() { return a_phone() ? kPhonePaddingX : kPaddingX; }

Layout layout_of(uint16_t panel_w, const Signs& signs) {
  // **The height of a line is the height of the face** (0.96.0): a face of outlines says eight pixels of body for every
  // step of `scale` and the table of the flash says seven, so a bar that counted seven would draw its text four pixels
  // past the box it just cleaned (docs/30, docs/50).
  const uint16_t glyph_h = static_cast<uint16_t>(font::system_face().height * kScale);
  const uint16_t time_w = font::width("00:00", kScale);
  const uint16_t charge_w = font::width("100%", kScale);
  Layout out = {};
  out.panel_w = panel_w;
  const uint16_t pad = padding_x();
  out.time = Box{pad, kTextTop, time_w, glyph_h};
  // **La dreta del full, de marge cap endins** (0.189.56): the figure of the battery against the margin —it is a readout with
  // a number beside it— and then the number, the fan, the port, the rune and the hourglass. **A box that does not fit a
  // narrow glass is left out from the left**: the hourglass is the first to go, and the figure and the number, which are
  // what a person looks at, are the last.
  int32_t right = static_cast<int32_t>(panel_w) - pad;
  const int32_t figure_x = right - static_cast<int32_t>(bar_icons::kBatteryW);
  out.figure = Box{static_cast<uint16_t>((figure_x > 0) ? figure_x : 0), kFigureTop, bar_icons::kBatteryW,
                   bar_icons::kBatteryH};
  if (figure_x > 0) right = figure_x;
  const int32_t charge_x = right - kIconGap - charge_w;
  out.charge = Box{static_cast<uint16_t>((charge_x > 0) ? charge_x : 0), kTextTop, charge_w, glyph_h};
  if (charge_x > 0) right = charge_x;
  // **The ones on the right, from the margin inwards** (0.189.56): the fan, the port and the rune, in the paper project's order, and
  // each one only while it has something to say.
  static const bar_icons::Kind kRight[4] = {bar_icons::kWifi, bar_icons::kSerial, bar_icons::kBluetooth,
                                            bar_icons::kGps};
  const int32_t floor_x = static_cast<int32_t>(pad + time_w);
  for (uint8_t i = 0; i < 4; ++i) {
    right = place_icon(signs, kRight[i], right, floor_x, &out.icons[kRight[i]]);
  }
  // **And the ones on the left, next to the clock** (0.189.57, the owner: *«Also add the alarm next to the clock, like
  // alarm clock and the hourglass for the timer»*): the alarm clock first and the hourglass after it, so
  // the strip reads from the hour outwards. **If they do not fit they stay out of the strip before the title**: a box that
  // would leave the title with nothing is not drawn, and a person who wants to see one takes something else off the glass.
  const int32_t title_room = static_cast<int32_t>(font::width("MMMM", kScale));
  int32_t left = static_cast<int32_t>(pad + time_w);
  static const bar_icons::Kind kLeft[2] = {bar_icons::kAlarm, bar_icons::kHourglass};
  for (uint8_t i = 0; i < 2; ++i) {
    const bar_icons::Ink ink = bar_icons::ink_of(kLeft[i]);
    const bool lit = (kLeft[i] == bar_icons::kAlarm) ? signs.alarm : signs.hourglass;
    if (!lit) continue;
    const int32_t x = left + kIconGap;
    if (right - kTitleGap - x < title_room) break;
    out.icons[kLeft[i]] = Box{static_cast<uint16_t>(x), kIconTop, ink.w, bar_icons::kIconH};
    left = x + ink.w;
  }
  const int32_t title_gap = a_phone() ? static_cast<int32_t>(kPhoneTitleGap) : static_cast<int32_t>(kTitleGap);
  const int32_t title_left_now = left + title_gap;
  const int32_t title_right = right - kTitleGap;
  out.title = Box{static_cast<uint16_t>(title_left_now), kTextTop,
                  static_cast<uint16_t>((title_right > title_left_now) ? (title_right - title_left_now) : 0), glyph_h};
  return out;
}

// **A box goes back to paper and its text is drawn over it**, cut at the box: what the bar draws is ink of two levels
// and paper, and the whole of what a box does is clean itself (docs/50).
void draw_time(hal::ISurface& surface, const Layout& at, const Status& status) {
  char text[8] = {0};
  format_time(status.minute, text, sizeof(text));
  surface.fill_rect(at.time.x, at.time.y, at.time.w, at.time.h, 15);
  font::draw(surface, at.time.x, at.time.y, text, kScale, 0);
}

void draw_title(hal::ISurface& surface, const Layout& at) {
  if (at.title.w == 0) return;
  surface.fill_rect(at.title.x, at.title.y, at.title.w, at.title.h, 15);
  if (g_title[0] == '\0') return;
  // **The title sits in the box between the hour and the charge, and the box cuts it.** It is centred on the strip and
  // what hangs off that box is not painted, so a long title loses its ends instead of running over the hour or under
  // the charge: the border is what cuts a text, not the caller counting margins (docs/30, docs/90).
  const uint16_t title_w = font::width(g_title, kScale);
  // **The title is centred in ITS box and not on the glass** (0.189.56): with the four icons of the paper project on the right the
  // box between the hour and them is not the middle of the glass, and a title centred on the glass landed under the fan and
  // was cut whole —an empty middle is what the first dump of the port showed—. The box is the room the title has, so it is
  // the box the title is centred in.
  // **On a phone the title begins at the left of its box** and on a board it is centred in it: the strip of the phone
  // reads from the hour outwards (docs/50, docs/86).
  const int32_t centred = static_cast<int32_t>(at.title.x) +
                          (a_phone() ? 0
                                     : (static_cast<int32_t>(at.title.w) - static_cast<int32_t>(title_w)) / 2);
  font::Clip box;
  box.x0 = static_cast<int32_t>(at.title.x);
  box.x1 = static_cast<int32_t>(at.title.x + at.title.w);
  box.y0 = static_cast<int32_t>(at.title.y);
  box.y1 = static_cast<int32_t>(at.title.y + at.title.h);
  font::draw(surface, static_cast<uint16_t>((centred < 0) ? 0 : centred), at.title.y, g_title, kScale, 0, box);
}

void draw_charge(hal::ISurface& surface, const Layout& at, const Status& status) {
  char text[8] = {0};
  format_charge(status.has_battery, status.percent, text, sizeof(text));
  surface.fill_rect(at.charge.x, at.charge.y, at.charge.w, at.charge.h, 15);
  // The number is against the right padding and not against the left of its box: a charge of three digits and one of
  // two are the same number of the same corner (docs/30).
  const uint16_t text_w = font::width(text, kScale);
  // **And the figure leans on the end of its box**, which since 0.189.56 is where the battery figure starts and not the
  // marge del vidre: a number against the margin would be painted over the figure (the first dump of the port cut the `98%`
  // down to an `8`).
  const int32_t x = static_cast<int32_t>(at.charge.x + at.charge.w) - static_cast<int32_t>(text_w);
  if (x >= static_cast<int32_t>(at.charge.x)) {
    font::draw(surface, static_cast<uint16_t>(x), at.charge.y, text, kScale, 0);
  }
}

// **The icons, each one in its box and only if it says something** (0.189.56): an icon that is not on has no box and nothing is
// cleaned, because the paper of that piece is what the title makes use of (0.189.57). **And the drawing is not scaled**: the glyph is
// measured inside the paper project's 40 x 28 box and the bar hands it over moved by the air of its own ink, so the ink of a
// drawing of 18 lands exactly on a box of 18 (docs/50, docs/92).
void draw_icons(hal::ISurface& surface, const Layout& at, const Signs& signs) {
  (void)signs;  // the signs are already in the layout: a box that is here is an icon that is lit
  static const bar_icons::Kind kKinds[6] = {bar_icons::kWifi,    bar_icons::kSerial,    bar_icons::kBluetooth,
                                            bar_icons::kGps,     bar_icons::kHourglass, bar_icons::kAlarm};
  for (uint8_t i = 0; i < 6; ++i) {
    const Box& box = at.icons[kKinds[i]];
    if (box.w == 0) continue;
    surface.fill_rect(box.x, box.y, box.w, box.h, 15);
    const bar_icons::Ink ink = bar_icons::ink_of(kKinds[i]);
    const int32_t draw_x = static_cast<int32_t>(box.x) - (static_cast<int32_t>(bar_icons::kIconW) -
                                                          static_cast<int32_t>(ink.w)) / 2;
    if (draw_x < 0) continue;
    bar_icons::glyph(surface, kKinds[i], static_cast<uint16_t>(draw_x), box.y, 0);
  }
}

// **The battery figure**, which is a reading and not a state: it is drawn whenever the board has a gauge, with its four
// bars or with the bolt of a board that is being fed (0.189.56, docs/50).
void draw_figure(hal::ISurface& surface, const Layout& at, const Status& status) {
  const Box& box = at.figure;
  if (box.w == 0) return;
  surface.fill_rect(box.x, box.y, box.w, box.h, 15);
  if (!status.has_battery) return;
  bar_icons::battery(surface, box.x, box.y, battery_level_of(status.percent), status.charging, 0);
}

// The paper of the strip, and the line under it, which belong to all three boxes and are painted with the strip.
//
// **I la franja de baix** (0.190.287): white like the one above and with its line at the top, which is the edge it shares with the
// page of the app; it is painted in the same whole pass, that is, it does not cost a single extra paint. It goes with the bar: an app that has
// asked for the whole glass has neither of the two (docs/30, docs/50).
void paint_ground(hal::ISurface& surface) {
  const uint16_t panel_w = surface.width();
  surface.fill_rect(0, 0, panel_w, kBarHeight, 15);
  surface.fill_rect(0, static_cast<uint16_t>(kBarHeight - kLineHeight), panel_w, kLineHeight, 0);
  const uint16_t bottom = strip_rows();
  if (!g_visible || bottom == 0 || surface.height() <= bottom) return;
  const uint16_t top = static_cast<uint16_t>(surface.height() - bottom);
  surface.fill_rect(0, top, panel_w, bottom, 15);
  surface.fill_rect(0, top, panel_w, kLineHeight, 0);
}

// One paint of the whole strip, of **the values it was given**: it reads nothing, so what is on the glass is exactly
// what the decision compared (docs/30).
void paint(hal::UpdateMode mode, const Status& status) {
  hal::ISurface* surface = display::surface();
  if (surface == nullptr) return;
  paint_ground(*surface);
  const Signs signs = read_signs(status);
  const Layout at = layout_of(surface->width(), signs);
  draw_time(*surface, at, status);
  draw_title(*surface, at);
  draw_charge(*surface, at, status);
  draw_figure(*surface, at, status);
  draw_icons(*surface, at, signs);
  display::present(mode);
  g_shown = status;
  g_shown_signs = signs;
  g_title_changed = false;
  g_whole_changed = false;
  g_drawn = true;
}

// **The clock of the strip goes with the cheap ink, and the one that cleans comes back every ten minutes** (0.190.94, the owner: *«I want the
// paints on the screen to be the minimum necessary and at the quality suited to each zone… making the most of all the potential of the
// hardware»*). Measured on the glass: a pass costs the **frames of the ink and not the surface** —`gld16` are forty-six
// passes of 7 ms (427 ms) and `a2` are two (117 ms), whether the rectangle is 33×273 or the whole glass—. A digit does not
// cost forty-six frames, and the price of the cheap ink is the ghost of the old digit: **every ten ticks the clock is cleaned** with the ink
// that does clean, so the ghost never lasts more than nine digits and the average tick drops from 427 to about 160 ms (docs/50, docs/95).
const uint8_t kQuickTicksBeforeAClean = 10;
uint8_t g_quick_ticks = 0;

// **A box of the strip and not the strip** (0.85.2): a title that changes is the middle of the bar, and the hour is the
// hour. The quality is **`gld16`, which cleans and does not blink**, and not `gc16`, which is two blinks over the whole
// strip for a word that changed. It is the rule the project already had written down: nothing that flickers reaches the
// glass, and cleaning is `gld16` (docs/50, docs/92, docs/95).
void paint_boxes(hal::UpdateMode mode, const Status& status, bool time, bool title, bool charge, bool signs_dirty) {
  hal::ISurface* surface = display::surface();
  if (surface == nullptr) return;
  const Signs signs = read_signs(status);
  const Layout at = layout_of(surface->width(), signs);
  if (time) draw_time(*surface, at, status);
  if (title) draw_title(*surface, at);
  if (charge) {
    draw_charge(*surface, at, status);
    draw_figure(*surface, at, status);
  }
  if (signs_dirty) draw_icons(*surface, at, signs);
  display::present(mode);
  g_shown = status;
  g_shown_signs = signs;
  g_title_changed = false;
  g_drawn = true;
}

}  // namespace

uint16_t height() { return kBarHeight; }

uint16_t bottom_height() { return g_visible ? strip_rows() : 0; }

// **On the phone the strip of the bottom does not exist** (26/12/2026, the owner: *«deshabilita també el desplegable
// inferior, el gest i la barra inferior no visible»*): the card that hangs from it is gone with its gesture, so the band
// of twenty rows is not painted and those rows are the page's, which is the same answer a board with the whole glass gives
// (docs/30, docs/50, docs/85).
uint16_t strip_rows() { return a_phone() ? 0 : kBottomHeight; }

void demo(bool on) { g_demo_signs = on; }

bool boot(hal::IPlatform& platform) {
  if (!display::available()) return false;
  g_platform = &platform;
  g_title[0] = '\0';
  // **A boot is a bar and no app**: the strip is on the glass again whatever the app of before asked for (0.136.0).
  g_visible = true;
  // The first paint of the bar is **not `init`**: `init` is the two-second beginning of the glass, and while it runs the
  // controller holds its busy line low for two whole seconds — which is the ceiling of the driver, so an app that paints
  // right after the boot found the panel refusing (measured on the board, 1/11). **And it is not `gc16`** (0.179.40): two blinks
  // of the whole strip to erase what the picture of the boot left under it is a flash a person sees every time the board
  // comes up; the first paint is the whole strip's mode, `gl16`, which lands on the level with one blink (docs/50, docs/92).
  g_read = read_status(true, true);
  // The strip **is not painted here**: the typeface of the disk is not there yet and this first stroke came out with the table from the flash, and a few
  // milliseconds later another one was painted with the system font — two different drawings of the same bar (0.192.23). It is left pending
  // and the first turn paints it whole with the right font.
  g_drawn = true;
  g_whole_changed = true;
  hal::IClock* clock = platform.clock();
  int64_t mono = 0;
  if (clock != nullptr) {
    meter::Scope scope(meter::kClockMono);
    mono = clock->monotonic_ms();
  }
  g_clock_read_ms = mono;
  g_battery_read_ms = mono;
  // **The window of the charge retry opens on every boot** (0.189.112): it is of the run and not of the object, like
  // every other number this file starts again at the boot, and the paint of the boot, which is above this line, was made
  // with a gauge that may not have been up yet.
  g_boot_ms = mono;
  return true;
}

void title(const char* text) {
  const char* wanted = (text != nullptr) ? text : "";
  if (strncmp(g_title, wanted, sizeof(g_title)) == 0) return;
  snprintf(g_title, sizeof(g_title), "%s", wanted);
  g_title_changed = true;
}

const char* the_title() { return g_title; }

void refresh() {
  // The glass changed under the bar —a turn, a new size, a picture that washed it— and what it has on it is not the bar
  // any more: it is painted again whole. **Sense parpelleig** (0.179.40): the strip is two tones, so the whole of it goes
  // up at `gld16`, the wash that keeps two sixteenths and does not blink, and what the page under it left is a level
  // thirteen and not a black band (docs/50, docs/92).
  g_whole_changed = true;
}

// **The mode of a whole strip** (0.200.42): a strip that is painted whole does so because under it there is the page of another
// thing —an app that starts, a page coming back from the whole glass, a new size—, so what is on the glass is not its own and
// has to be cleaned. `gl16` cleans the sixteen levels with **a single blink** and `gld16` does none but leaves a third of what was
// there; what the blink buys is that the bar never carries the typeface of the page that was under it (docs/50, docs/85).
const hal::UpdateMode kWholeStripMode = hal::UpdateMode::kGl16;

// **What the bar owes, painted here and not at the end of the turn** (0.179.27): the same two decisions `poll()` makes, taken
// without reading the clock, because a start that is waiting for its title does not want a read of the RTC on top. A
// strip whose glass changed under it is painted whole; a strip that only changed its title is painted in the box of the
// title, at the wash of two levels —the hour and the charge are not touched and the strip does not blink (docs/50).
bool flush() {
  if (!g_drawn || g_platform == nullptr || !g_visible) return false;
  if (!g_title_changed && !g_whole_changed) return false;
  if (g_whole_changed) {
    paint(kWholeStripMode, g_read);
    return true;
  }
  paint_boxes(hal::UpdateMode::kGld16, g_read, false, g_title_changed, false, false);
  return true;
}

void show(bool on) {
  if (g_visible == on) return;
  g_visible = on;
  // **A strip that comes back is a strip owed whole** (0.136.0): while it was away the glass under it was somebody
  // else's page and it has its own ink, so what is on it now is not the bar (docs/50, docs/46 D1).
  if (on) g_whole_changed = true;
}

bool visible() { return g_visible; }

void poll() {
  if (!g_drawn || g_platform == nullptr || !g_visible) return;
  hal::IClock* clock = g_platform->clock();
  int64_t mono = 0;
  if (clock != nullptr) {
    meter::Scope scope(meter::kClockMono);
    mono = clock->monotonic_ms();
  }
  const bool clock_due = (mono - g_clock_read_ms) >= kClockEveryMs;
  // **A bar that did not know the charge asks for it again** (0.189.112): the gauge of a board that has just come up may
  // still answer nothing, and what a person read then was `--` and no figure **for the whole half minute of
  // `kBatteryEveryMs`** (found by the owner, 15/11). The retry lasts the boot of the board and not the life of the bar:
  // `kChargeTryForMs` is the window, and a gauge that has not answered by then is a gauge that is not there (docs/50, docs/85).
  hal::IPower* gauge = g_platform->power();
  // **The cable, half a second and not half a minute** (0.192.22): one register of the charger, and the mark of the port has to follow the hand that plugs it in.
  if (gauge != nullptr && (mono - g_cable_read_ms) >= kCableEveryMs) {
    g_cable_read_ms = mono;
    g_read.cable = gauge->on_a_cable();
  }
  const bool charge_missing = (gauge != nullptr) && !g_shown.has_battery && (mono - g_boot_ms) < kChargeTryForMs &&
                              (mono - g_battery_read_ms) >= kChargeTryEveryMs;
  const bool battery_due = ((mono - g_battery_read_ms) >= kBatteryEveryMs) || charge_missing;
  // **And the four icons are asked for on every turn** (0.189.56): the fan goes up when the radio comes on, the rune while a
  // provisioning runs, the mark of the port when the cable is in, the hourglass while the clock is being set and the alarm
  // clock when a repeating alarm is armed. **They are words from the kernel's memory** —`net::`, `serial::`, `alarms::`— and not
  // a reading of the hardware, so they can be compared on every turn and not only when it is time to read the hour or the gauge, which is
  // what made a bell that had been switched on take up to half a minute to show up (the comment of these lines said so and the code
  // did not: they were asked after the return above, 0.189.112). What is not compared is an icon that stays on the glass
  // after the thing it says is over (docs/30, docs/50).
  const Signs signs = read_signs(g_read);
  const bool signs_changed = (signs != g_shown_signs);
  // **Nothing due and nothing said: no read and no paint.** This is the whole turn of a bar that has not
  // changed, and it is a handful of comparisons (docs/30).
  if (!clock_due && !battery_due && !g_title_changed && !g_whole_changed && !signs_changed) return;

  if (clock_due || battery_due) {
    g_read = read_status(clock_due, battery_due);
    if (clock_due) g_clock_read_ms = mono;
    if (battery_due) g_battery_read_ms = mono;
  }

  const bool minute_changed = (g_read.minute != g_shown.minute);
  // **And the bolt is a change of the figure** (0.192.12): a cell that fills up and reaches full goes from `fast` to `done` with the same
  // percentage —because the percentage is counted by the other chip and moves in steps of two, `kChargeDeadBand`—, so the bolt stayed
  // painted over a cell that was no longer charging until the number moved. What the figure says goes into the comparison (docs/30, docs/50).
  const bool charge_changed =
      (g_read.has_battery != g_shown.has_battery) || (g_read.cable != g_shown.cable) ||
      (g_read.charging != g_shown.charging) ||
      (g_read.has_battery && (g_read.percent - g_shown.percent >= kChargeDeadBand)) ||
      (g_read.has_battery && (g_shown.percent - g_read.percent >= kChargeDeadBand));
  // **A bar with nothing new paints nothing.** Not on a turn, not every five seconds, not at all.
  if (!g_whole_changed && !g_title_changed && !minute_changed && !charge_changed && !signs_changed) return;

  // **An icon that appears or goes out moves the title, and that is why the strip is painted whole** (0.189.57): the boxes of the icons
  // are as wide as their ink and they are born and die with the sign, so the title has more room or less at that very turn
  // and its old box has to be cleaned too. It happens when the radio comes on, when the cable goes in or when an alarm is
  // set —a handful of times an hour— (docs/50, docs/92).
  //
  // **And with the ink that cleans** (1.0.16, the owner: *«When I switch Bluetooth off from the drop-down panel the icon does not go away»*): the
  // pass was a `gld16`, which lands close to the level and not on it, so the icon that was going out stayed there as a ghost
  // in grey —and the title, which had moved, left half a letter in its old place—. An icon that leaves has to leave: the whole strip
  // is washed with `gl16`, which is a blink and leaves it clean, and not with the cheap mode that is fine for a digit that changes (docs/50, docs/92).
  if (signs_changed) {
    paint(kWholeStripMode, g_read);
    return;
  }

  // **The strip is whole when the glass under it moved**, and only then: a page that turned took the bar with it and
  // there is no box to clean, there is a strip to draw. **And the mode is what cleans** (0.200.42, the owner: *«clean with the
  // quality that applies»*): under the bar is somebody else's ink —the page of the app before, the title of the page that had
  // the whole glass— and `gld16` leaves a third of it as a level of grey, which is the ghost of a letter that stayed on the
  // strip every time an app changed. `gl16` is the one that lands on the level, with a single blink of the strip, and it is
  // what the file already says of the glass that a page of text is washed with (docs/50, docs/85).
  if (g_whole_changed) {
    paint(kWholeStripMode, g_read);
    return;
  }
  // **And otherwise the boxes that changed, at the wash of two levels** (0.85.2): the hour is a digit and the title is
  // a word, and neither of them is worth two blinks of the whole strip (docs/50, docs/85).
  // **And the boxes go with `a2`, with one pass that cleans every ten** (0.190.94): a digit or a word does not pay forty-six
  // frames when it costs two; what is paid is the ghost of what was there, and that is why the ink that cleans comes back every
  // `kQuickTicksBeforeAClean` changes. When what changes is an icon, the title has more or less room and the strip is painted whole:
  // this has already come up before through the door of `signs_changed` (docs/50, docs/85).
  hal::UpdateMode ink = hal::UpdateMode::kGld16;
  if (g_quick_ticks + 1 < kQuickTicksBeforeAClean) {
    ink = hal::UpdateMode::kA2;
    ++g_quick_ticks;
  } else {
    g_quick_ticks = 0;
  }
  paint_boxes(ink, g_read, minute_changed, g_title_changed, charge_changed, signs_changed);
}

}  // namespace bar
}  // namespace kernel

#endif  // LUNOK_GLASS
