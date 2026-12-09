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
// **La franja de baix** (0.190.287): vint files, que és prou perquè un dit la trobi i prou poc perquè la pàgina no se'n ressenti (la
// vista d'un Paper apaïsat passa de 492 a 472 files). És del sistema i no d'una app (docs/30, docs/50).
const uint16_t kBottomHeight = 20;

// **`scale` 3 of the face of the system is a line of 33 px**, which is the line the paper project's bar has: `kOutlineLine`
// is eleven pixels and a title bar is not the place for the text of a page (docs/92).
const uint8_t kScale = 3;
// Where the text starts, above and to the left, leaving air at the edges.
const uint16_t kPaddingX = 12;
// The air between the hour, the title and the charge: two things that touch are two things nobody can
// tell apart (docs/30).
const uint16_t kTitleGap = 8;
// **L'aire entre les icones i la xifra** (0.189.56): the four icons and the battery figure come from the paper project at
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
// El cable no és el càrrec: és un registre del carregador i es pregunta mig segon, que és el que triga una persona a veure que
// l'endolla. Mig minut per a una icona d'un cable és una icona que no hi és quan toca.
const int64_t kCableEveryMs = 500;
// **La finestra del reintent del càrrec** (0.189.112): the strip takes its first paint at the boot of the bar, and the bar boots
// before the kernel does —before the power of the board, which is after the shell—, so the gauge may still be coming up and the
// box of the charge comes out saying `--` with no figure under it. A bar that has **never** known the charge therefore asks
// again during its first ten seconds, which is the boot of the board, and not for ever: after that a gauge that has not
// answered is a gauge that is not there, and the strip goes back to the half minute of `kBatteryEveryMs` like a bar that knows
// its cell (docs/50, docs/85).
const int64_t kChargeTryForMs = 10000;
// **I el reintent té un terra** (0.189.142): the window above is ten seconds, and a turn of the loop is not a millisecond —an app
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
  // **I si la placa s'està alimentant** (0.189.56): the bolt of the battery figure is drawn from this and the four bars are
  // not, which is the paper project's rule (docs/50).
  bool charging = false;
  // **I si hi ha un cable a dins, que no és el mateix** (0.192.12, l'amo: *«I perqué no es veu l'icona del usb quan està endollat?»*): una
  // cel·la plena en un cable contesta `done` i no carrega, i la marca del port s'apagava amb el cable posat. El signe és «hi ha un cable»,
  // i el bolt de la figura continua sent «s'està omplint» (docs/30, docs/50).
  bool cable = false;
};

// **Els estats de les icones** (0.189.56): the radio is on (the fan), a provisioning is running over Bluetooth (the rune),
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
  // **I el receptor del cel** (1.0.12): el mòdul és encès i el sistema el llegeix, encara que no hi hagi cap app oberta —una placa
  // que apunta el camí a la targeta ha de dir que ho està fent— (docs/30, docs/50).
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
// **Les icones que hi ha al vidre** (0.189.56): the four signs of the last paint, which is what the turn compares with the
// four of now to know whether an icon has to go up or down (docs/50).
Signs g_shown_signs;
int64_t g_clock_read_ms = 0;
int64_t g_battery_read_ms = 0;
// L'última vegada que s'ha preguntat pel cable i què va contestar, perquè la icona del port no esperi el mig minut del càrrec.
int64_t g_cable_read_ms = 0;
// **La franja d'una demostració** (0.189.57): `--signs` de l'emulador posa aquesta bandera i les cinc icones s'encenen, que és
// l'única manera de mirar-se la barra sencera d'un cop. A la placa no hi ha res que la posi a cert.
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
    // **L'hora de la franja és la de la persona** (0.189.130): the epoch is UTC and the hour a person reads is the epoch plus the
    // offset of the board —`cfg::offset_minutes()`, the map's hour and the hour of summer—, which is the same number
    // `time.date()` gives an app. The strip was showing UTC while every page showed the local hour, o sigui dues hores al mateix
    // vidre amb una zona que no fos zero (l'amo: *«tot accés a l'hora ha de ser igual a tot arreu»*) (docs/30, docs/60).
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
    // perquè una transacció de bus per torn per una icona seria el torn sencer pagat per una marca (docs/30, docs/50).
    status.cable = (gauge != nullptr) && gauge->on_a_cable();
  }
  return status;
}

// **Els estats, llegits del nucli** (0.189.56): the fan says the radio is on —whatever it is doing—, the rune says a
// provisioning is running over Bluetooth, the mark of the port says there is a cable (the board is being fed or an app has
// the wire), the hourglass says something is counting down and the alarm clock that an alarm is set (0.189.57). They are
// words of the kernel's own memory and not a device, so asking them every turn costs nothing (docs/30, docs/50, docs/60).
Signs read_signs(const Status& status) {
  Signs signs;
  // **El ventall diu que la ràdio és encesa, sigui què estigui fent** (the paper project's rule): a scan, an association and
  // a page being downloaded are all the radio on, and the state of the station alone would leave the fan dark during a scan
  // (docs/30, docs/50).
  signs.wifi = net::available() && (net::state() != 0 || net::busy());
  // **La runa és la ràdio encesa i no només un provisionament** (1.0.12): `net::over_bluetooth()` era la fase de provisió per BLE, o
  // sigui que un teclat engegat, un ratolí o el beacon deixaven la barra sense la marca tot i tenir la ràdio treballant. El que diu la
  // runa és el que diu el ventall del wifi: la ràdio pot treballar (docs/30, docs/50).
  signs.bluetooth = bt::available() && bt::is_on();
  // **I la mira del cel, només quan algú se'l mira** (1.0.12, i el 1.0.15 l'amo: *«l'icona de GPS a la barra només quan el GPS està en
  // us»*): no n'hi ha prou que el mòdul tingui corrent —el rellotge del cel el deixa encès i un `gps on` a mà també—, o sigui que la
  // marca diu que el receptor treballa per a algú: el commutador del segon pla o una pàgina que acaba de demanar la posició (docs/30, docs/50).
  signs.gps = gps::in_use();
  // **I la marca del port és un cable, no una càrrega** (0.192.12): `serial::claimed()` is an app that has the wire, `status.cable` is a
  // charger that sees a supply, i `status.charging` es queda a la barreja per a una placa que només sap dir que s'està omplint (docs/30).
  signs.serial = serial::claimed() || status.cable || status.charging;
  // **El rellotge de sorra és una cosa que compta enrere** (0.189.57, l'amo: *«el rellotge de sorra per el temportizador»*):
  // the clock being set from the network and a timer somebody left are the same thing to a person looking at the bar, and
  // the drawing of the paper project says exactly that.
  signs.hourglass = net::syncing_clock() || alarms::has_once();
  // **I el despertador, una alarma posada**: a repeating alarm is the one a person set for a time of day, and it is the
  // alarm clock of the bar (docs/60).
  signs.alarm = alarms::has_repeating();
  // **La demo**: `--signs` de l'emulador encén les cinc, que és l'única manera de mirar-se la franja sencera d'un cop.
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

// **El nivell de la figura, de zero a quatre barres**, arrodonit al quart més proper: the paper project's `batteryLevelOf`,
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
// **I el dibuix és de dos nivells** (0.179.40): the paper of the strip, the line under it and every run of a letter are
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
  // **Les caixes de les icones, indexades pel dibuix i de l'amplada de la seva tinta** (0.189.57): a box of 40 for a drawing
  // of 18 is 22 pixels of air that the title cannot use, and with five icons on the strip that air is the title. **Una icona
  // apagada no té caixa**: the box is born and dies with the sign, and the title takes the room back. The price is that the
  // title moves when an icon comes or goes —a whole strip repaint, which is what `poll()` does when the signs change—, and
  // the alternative was a title of 20 pixels with five boxes standing empty (docs/50).
  Box icons[6];
};

// **Una icona a la dreta del que ja hi ha**: the box is as wide as the ink of the drawing and one line tall, and it is where the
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

Layout layout_of(uint16_t panel_w, const Signs& signs) {
  // **The height of a line is the height of the face** (0.96.0): a face of outlines says eight pixels of body for every
  // step of `scale` and the table of the flash says seven, so a bar that counted seven would draw its text four pixels
  // past the box it just cleaned (docs/30, docs/50).
  const uint16_t glyph_h = static_cast<uint16_t>(font::system_face().height * kScale);
  const uint16_t time_w = font::width("00:00", kScale);
  const uint16_t charge_w = font::width("100%", kScale);
  Layout out = {};
  out.panel_w = panel_w;
  out.time = Box{kPaddingX, kTextTop, time_w, glyph_h};
  // **La dreta del full, de marge cap endins** (0.189.56): the figure of the battery against the margin —it is a readout with
  // a number beside it— and then the number, the fan, the port, the rune and the hourglass. **A box that does not fit a
  // narrow glass is left out from the left**: the hourglass is the first to go, and the figure and the number, which are
  // what a person looks at, are the last.
  int32_t right = static_cast<int32_t>(panel_w) - kPaddingX;
  const int32_t figure_x = right - static_cast<int32_t>(bar_icons::kBatteryW);
  out.figure = Box{static_cast<uint16_t>((figure_x > 0) ? figure_x : 0), kFigureTop, bar_icons::kBatteryW,
                   bar_icons::kBatteryH};
  if (figure_x > 0) right = figure_x;
  const int32_t charge_x = right - kIconGap - charge_w;
  out.charge = Box{static_cast<uint16_t>((charge_x > 0) ? charge_x : 0), kTextTop, charge_w, glyph_h};
  if (charge_x > 0) right = charge_x;
  // **Les de la dreta, del marge cap endins** (0.189.56): the fan, the port and the rune, in the paper project's order, and
  // each one only while it has something to say.
  static const bar_icons::Kind kRight[4] = {bar_icons::kWifi, bar_icons::kSerial, bar_icons::kBluetooth,
                                            bar_icons::kGps};
  const int32_t floor_x = static_cast<int32_t>(kPaddingX + time_w);
  for (uint8_t i = 0; i < 4; ++i) {
    right = place_icon(signs, kRight[i], right, floor_x, &out.icons[kRight[i]]);
  }
  // **I les de l'esquerra, al costat del rellotge** (0.189.57, l'amo: *«Afegeix també al costat del rellotge l'alarma en plan
  // despertador alarma i el rellotge de sorra per el temportizador»*): the alarm clock first and the hourglass after it, so
  // the strip reads from the hour outwards. **Si no hi caben es queden fora de la franja abans que el títol**: a box that
  // would leave the title with nothing is not drawn, and a person who wants to see one takes something else off the glass.
  const int32_t title_room = static_cast<int32_t>(font::width("MMMM", kScale));
  int32_t left = static_cast<int32_t>(kPaddingX + time_w);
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
  const int32_t title_left_now = left + kTitleGap;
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
  // **El títol es centra a la SEVA caixa i no al vidre** (0.189.56): with the four icons of the paper project on the right the
  // box between the hour and them is not the middle of the glass, and a title centred on the glass landed under the fan and
  // was cut whole —an empty middle is what the first dump of the port showed—. The box is the room the title has, so it is
  // the box the title is centred in.
  const int32_t centred = static_cast<int32_t>(at.title.x) +
                          (static_cast<int32_t>(at.title.w) - static_cast<int32_t>(title_w)) / 2;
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
  // **I la xifra s'arrepenja al final de la seva caixa**, que des de la 0.189.56 és on comença la figura de la bateria i no el
  // marge del vidre: a number against the margin would be painted over the figure (the first dump of the port cut the `98%`
  // down to an `8`).
  const int32_t x = static_cast<int32_t>(at.charge.x + at.charge.w) - static_cast<int32_t>(text_w);
  if (x >= static_cast<int32_t>(at.charge.x)) {
    font::draw(surface, static_cast<uint16_t>(x), at.charge.y, text, kScale, 0);
  }
}

// **Les icones, cada una a la seva caixa i només si diu alguna cosa** (0.189.56): una icona que no s'encén no té caixa i no es
// neteja res, perquè el paper d'aquell tros és el que el títol aprofita (0.189.57). **I el dibuix no s'escala**: the glyph is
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

// **La figura de la bateria**, que és una lectura i no un estat: it is drawn whenever the board has a gauge, with its four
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
// page of the app; it is painted in the same whole pass, o sigui que no costa ni una pintada més. Va amb la barra: una app que ha
// demanat el vidre sencer no té cap de les dues (docs/30, docs/50).
void paint_ground(hal::ISurface& surface) {
  const uint16_t panel_w = surface.width();
  surface.fill_rect(0, 0, panel_w, kBarHeight, 15);
  surface.fill_rect(0, static_cast<uint16_t>(kBarHeight - kLineHeight), panel_w, kLineHeight, 0);
  if (!g_visible || surface.height() <= kBottomHeight) return;
  const uint16_t top = static_cast<uint16_t>(surface.height() - kBottomHeight);
  surface.fill_rect(0, top, panel_w, kBottomHeight, 15);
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

// **El rellotge de la franja va amb la tinta barata, i la que neteja hi torna cada deu minuts** (0.190.94, l'amo: *«vull que les
// pintades a pantalla siguin les mínimes necessàries i a la qualitat adequada per cada zona… aprofitant tot el potencial del
// hardware»*). Mesurat al vidre: una passada costa els **fotogrames de la tinta i no la superfície** —`gld16` són quaranta-sis
// passades de 7 ms (427 ms) i `a2` en són dues (117 ms), tant si el rectangle és de 33×273 com si és el vidre sencer—. Un dígit no
// val quaranta-sis fotogrames, i el preu del barat és el fantasma del dígit vell: **cada deu tics el rellotge es neteja** amb la tinta
// que sí que neteja, o sigui que el fantasma no passa mai de nou dígits i el tic mitjà baixa de 427 a uns 160 ms (docs/50, docs/95).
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

uint16_t bottom_height() { return g_visible ? kBottomHeight : 0; }

uint16_t strip_rows() { return kBottomHeight; }

void demo(bool on) { g_demo_signs = on; }

bool boot(hal::IPlatform& platform) {
  if (!display::available()) return false;
  g_platform = &platform;
  g_title[0] = '\0';
  // **A boot is a bar and no app**: the strip is on the glass again whatever the app of before asked for (0.136.0).
  g_visible = true;
  // The first paint of the bar is **not `init`**: `init` is the two-second beginning of the glass, and while it runs the
  // controller holds its busy line low for two whole seconds — which is the ceiling of the driver, so an app that paints
  // right after the boot found the panel refusing (measured on the board, 1/11). **I no és `gc16`** (0.179.40): two blinks
  // of the whole strip to erase what the picture of the boot left under it is a flash a person sees every time the board
  // comes up; the first paint is the whole strip's mode, `gl16`, which lands on the level with one blink (docs/50, docs/92).
  g_read = read_status(true, true);
  // La franja **no es pinta aquí**: la lletra del disc encara no hi és i aquest primer traç sortia amb la taula de la flash, i als pocs
  // mil·lisegons se'n pintava un altre amb la font del sistema — dos dibuixos diferents de la mateixa barra (0.192.23). Es deixa deguda
  // i el primer torn la pinta sencera amb la font bona.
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
  // **La finestra del reintent del càrrec s'obre a cada arrencada** (0.189.112): it is of the run and not of the object, like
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

// **El mode d'una franja sencera** (0.200.42): una franja que es pinta tota ho fa perquè a sota seu hi ha la pàgina d'una altra
// cosa —una app que arrenca, una pàgina que torna del vidre sencer, una mida nova—, o sigui que el que hi ha al vidre no és seu i
// s'ha de netejar. `gl16` neteja els setze nivells amb **un sol parpelleig** i `gld16` no en fa cap però en deixa un terç del que hi
// havia; el que es compra amb el parpelleig és que la barra no porti mai la lletra de la pàgina que hi havia a sota (docs/50, docs/85).
const hal::UpdateMode kWholeStripMode = hal::UpdateMode::kGl16;

// **Lo que la barra deu, pintat aquí i no al final del torn** (0.179.27): the same two decisions `poll()` makes, taken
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
  // **Una barra que no sabia el càrrec el torna a preguntar** (0.189.112): the gauge of a board that has just come up may
  // still answer nothing, and what a person read then was `--` and no figure **for the whole half minute of
  // `kBatteryEveryMs`** (found by the owner, 15/11). The retry lasts the boot of the board and not the life of the bar:
  // `kChargeTryForMs` is the window, and a gauge that has not answered by then is a gauge that is not there (docs/50, docs/85).
  hal::IPower* gauge = g_platform->power();
  // **El cable, mig segon i no mig minut** (0.192.22): un registre del carregador, i la marca del port ha de seguir la ma que endolla.
  if (gauge != nullptr && (mono - g_cable_read_ms) >= kCableEveryMs) {
    g_cable_read_ms = mono;
    g_read.cable = gauge->on_a_cable();
  }
  const bool charge_missing = (gauge != nullptr) && !g_shown.has_battery && (mono - g_boot_ms) < kChargeTryForMs &&
                              (mono - g_battery_read_ms) >= kChargeTryEveryMs;
  const bool battery_due = ((mono - g_battery_read_ms) >= kBatteryEveryMs) || charge_missing;
  // **I les quatre icones es demanen a cada torn** (0.189.56): the fan goes up when the radio comes on, the rune while a
  // provisioning runs, the mark of the port when the cable is in, the hourglass while the clock is being set and the alarm
  // clock when a repeating alarm is armed. **Són paraules de la memòria del nucli** —`net::`, `serial::`, `alarms::`— i no
  // una lectura del maquinari, o sigui que es poden comparar cada torn i no només quan toca llegir l'hora o el gauge, que és
  // el que feia que una campana posada trigués fins a mig minut a sortir (el comentari d'aquestes línies ho deia i el codi
  // no ho feia: es demanaven després del retorn de dalt, 0.189.112). What is not compared is an icon that stays on the glass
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
  // **I el llamp és un canvi de la figura** (0.192.12): una cel·la que s'omple i arriba a plena passa de `fast` a `done` amb el mateix
  // percentatge —perquè el percentatge el compta l'altre xip i es mou a salts de dos, `kChargeDeadBand`—, o sigui que el llamp es quedava
  // pintat sobre una cel·la que ja no carregava fins que el número es movia. El que diu la figura entra a la comparació (docs/30, docs/50).
  const bool charge_changed =
      (g_read.has_battery != g_shown.has_battery) || (g_read.cable != g_shown.cable) ||
      (g_read.charging != g_shown.charging) ||
      (g_read.has_battery && (g_read.percent - g_shown.percent >= kChargeDeadBand)) ||
      (g_read.has_battery && (g_shown.percent - g_read.percent >= kChargeDeadBand));
  // **A bar with nothing new paints nothing.** Not on a turn, not every five seconds, not at all.
  if (!g_whole_changed && !g_title_changed && !minute_changed && !charge_changed && !signs_changed) return;

  // **Una icona que apareix o s'apaga mou el títol, i per això la franja es pinta sencera** (0.189.57): the boxes of the icons
  // are as wide as their ink and they are born and die with the sign, so the title has more room or less at that very turn
  // and its old box has to be cleaned too. It happens when the radio comes on, when the cable goes in or when an alarm is
  // set —a handful of times an hour— (docs/50, docs/92).
  //
  // **I amb la tinta que neteja** (1.0.16, l'amo: *«Al desactivar el bluetooth desde el panell desplegable l'icona no marxa»*): the
  // pass was a `gld16`, which lands close to the level and not on it, o sigui que la icona que s'apagava hi quedava com un fantasma
  // gris —i el títol, que s'havia mogut, deixava mitja lletra al seu lloc vell—. Una icona que marxa ha de marxar: la franja sencera
  // es renta amb `gl16`, que és un parpelleig i queda neta, i no amb el règim barat que va bé per a un dígit que canvia (docs/50, docs/92).
  if (signs_changed) {
    paint(kWholeStripMode, g_read);
    return;
  }

  // **The strip is whole when the glass under it moved**, and only then: a page that turned took the bar with it and
  // there is no box to clean, there is a strip to draw. **I el mode és el que neteja** (0.200.42, l'amo: *«neteja amb la
  // qualitat que toqui»*): under the bar is somebody else's ink —the page of the app before, the title of the page that had
  // the whole glass— and `gld16` leaves a third of it as a level of grey, which is the ghost of a letter that stayed on the
  // strip every time an app changed. `gl16` is the one that lands on the level, with a single blink of the strip, and it is
  // what the file already says of the glass that a page of text is washed with (docs/50, docs/85).
  if (g_whole_changed) {
    paint(kWholeStripMode, g_read);
    return;
  }
  // **And otherwise the boxes that changed, at the wash of two levels** (0.85.2): the hour is a digit and the title is
  // a word, and neither of them is worth two blinks of the whole strip (docs/50, docs/85).
  // **I les caixes van amb `a2`, amb una passada que neteja cada deu** (0.190.94): un dígit o una paraula no paguen quaranta-sis
  // fotogrames quan en costen dos; el que es paga és el fantasma del que hi havia, i per això la tinta que neteja hi torna cada
  // `kQuickTicksBeforeAClean` canvis. Quan el que canvia és una icona, el títol té més o menys lloc i la franja es pinta sencera:
  // això ja ha sortit abans per la porta de `signs_changed` (docs/50, docs/85).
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
