// **A board without a glass, said once for every call the rest of the system makes** (0.179.9).
//
// The five boards of the project with no panel —the two ATOMs, the bare ESP32, the T-Koala and the TimerCamera— build
// none of the page: `ui.cpp`, `font.cpp`, `book.cpp`, `splash.cpp`, `display.cpp`, `bar.cpp`, `touch.cpp` and
// `orientation.cpp` are all inside `#if LUNOK_GLASS`. What is left is the handful of calls the shell and the kernel
// make **whatever the board is** —a start asks for a view, a close gives it back, a reboot says goodbye on the glass,
// a log line names the moment of the boot— and those have to answer something. This file is that answer, and it is
// the whole of it: the app gets a page that owes nothing, the bar says nothing, the finger is not there and the
// pictures of the moments are not either.
//
// **It is a stub and not a page that pretends.** `ui::attach()` leaves the system in the state a board with a glass leaves
// it —an app in front and nothing owed— so nothing above this file has to ask which board it is; the shell keeps its
// `splash`, `cfg keyboard` and `lua` commands and they answer `no glass`, which is the truth of the build and not a
// command that disappeared from under a person's fingers (docs/30, docs/50, docs/75).
#include "board/identity.h"

#if !LUNOK_GLASS

#include "kernel/app_error.h"
#include "kernel/log.h"
#include "kernel/bar.h"
#include "kernel/splash.h"
#include "kernel/touch.h"
#include "kernel/ui.h"
#include "pal/pal.h"

namespace kernel {

namespace {

// **The one sentence this build has about the page**, answered by every door that would have painted one: a person who
// types `splash` on a board with no screen reads why there is nothing to paint instead of a failure with no reason.
const char kNoGlass[] = "no glass on this board";

}  // namespace

namespace bar {

void demo(bool) {}

void title(const char*) {}

void refresh() {}

bool flush() { return false; }

void poll() {}

}  // namespace bar

namespace splash {

const char* word(Kind) { return kNoGlass; }

Kind kind_of(const char*) { return kNone; }

uint8_t count() { return 0; }

Kind at(uint8_t) { return kNone; }

bool picture_of(Kind, char*, size_t) { return false; }

bool show(Kind) { return false; }

bool show(const char*) { return false; }

bool hide() { return false; }

// **And the wash of the whole glass, which is not here** (0.192.1): the header has the door and the five boards without
// a panel do not call it —`kernel::boot`'s wash lives inside `#if LUNOK_GLASS`—, but a door of the header that does not
// exist on the band is a broken link waiting for the next one that calls it (docs/50, docs/75).
bool wash() { return false; }

// **And the fingers of a picture that is not there**: a board with no glass has no splash and no contact of one, so nothing owns
// the glass and nothing is waiting for a finger (26/12/2026, docs/50).
bool holding() { return false; }

bool show_before_the_app(const char*) { return false; }

bool show_holding(Kind) { return false; }

void set_holding_ms(int64_t) {}

void forget_the_picture() {}

bool the_fingers_let_go() { return false; }

bool poll() { return false; }

const char* last_error() { return kNoGlass; }

bool wait() { return true; }

}  // namespace splash

namespace touch {

// **The regime a person has chosen, kept here for a board that can do nothing with it** (0.190.113).
bool g_adaptive_scan = true;

bool take_gesture_of(const char*, Gesture&) { return false; }

bool take_pinch_in(int16_t, Gesture&) { return false; }

// **No finger, so nothing to count** (0.188.8): `stats` prints the three numbers of the glass on every board, and on one
// with no panel they are three zeros —the same sentence as `no glass`, said as arithmetic because that is what the row is
// (docs/30, docs/50).
void counters(uint32_t& asks, uint32_t& frames, uint32_t& false_warnings) {
  asks = 0;
  frames = 0;
  false_warnings = 0;
}

// **A page cannot begin before a contact of a page that does not exist** (0.189.100): the shell calls this on the way in and
// out of every app, and a board with no touch has no queue to forget (docs/30).
void forget_the_page_before() {}

// **And the regime of the sweeps, which is not there because there is no glass** (0.190.113): the switch of the Input tab and the
// `cfg touchscan` command ask these on **every** board —`touch.cpp` whole lives inside `#if LUNOK_GLASS`— and 0.190.107
// left them without an answer here: the five bands without a glass (the two ATOMs, the ESP32, the T-Koala and the TimerCamera)
// did not link. A board without a panel has nothing to sweep and answers what it has: that there is no glass and that the regime
// stays as the one a person has written in it (docs/30, docs/50, docs/75).
void set_adaptive_scan(bool on) { g_adaptive_scan = on; }

bool adaptive_scan() { return g_adaptive_scan; }

bool available() { return false; }

// **And the line of a glass that is not there** (0.200.55): `power` asks for it at every exit of a light sleep, on **all** the bands —the one of the
// touch panel is one of the ones this file answers—, and a board without a panel has no line to put back: what it does is nothing,
// which is what there is (docs/30, docs/50, docs/75).
void rearm() {}

// **And the zone of the button below the glass, which does not exist here** (0.190.113): `button` makes a key of it when the box says so, and a box without
// any panel cannot have one; this door is the one that says it instead of leaving the question without an answer (docs/30, docs/50).
bool a_finger_on_the_button(uint16_t, uint16_t) { return false; }

// **And the capture of a piece of the glass, which is not here** (0.192.88): the band and the training page ask for the box of the paper
// on every board —`ui.cpp` whole lives inside `#if LUNOK_GLASS`— and a board without a panel has no finger to capture; the answer is
// that nothing is captured and that there is no line, which is exactly what there is (docs/30, docs/50, docs/75).
void capture(CaptureOwner, uint16_t, uint16_t, uint16_t, uint16_t) {}
void uncapture(CaptureOwner) {}
bool capturing(CaptureOwner) { return false; }
uint16_t take_captured(CapturedPoint*, uint16_t, uint16_t& lines_ended, bool& finger, uint32_t& lost) {
  lines_ended = 0;
  finger = false;
  lost = 0;
  return 0;
}

}  // namespace touch

namespace ui {

void attach() {}
void attach_under_a_picture() {}

void give_back_the_glass() {}

// **And the whole glass of an app that is no longer there** (0.192.30): a board with no glass has no bar and no cards, so there is nothing
// to give back and the question answers no (docs/30, docs/50).
bool give_back_a_stray_glass() { return false; }

// **And the paint of the page, which has nowhere to happen here** (0.191.11): `shell::run_app` asks for it so that the first page of an app that
// comes back from a sleep pays the debt of the whole glass before drawing, and a board without a glass has neither a debt nor a page to paint. The
// door existed only on the band of the glass, that is, **these four bands did not link** since 0.190.294: `undefined
// reference to kernel::ui::present()` (docs/50, docs/75).
bool present() { return false; }

void owe_the_page() {}

uint8_t keyboard_count() { return 0; }

const char* keyboard_at(uint8_t) { return kNoGlass; }

// **`none` and not the sentence**: the line `cfg keyboard` prints is `settings: keyboard none`, which is what a board with
// no band of keys has, and a person typing `cfg keyboard qwerty` reads the refusal of the name (docs/30, docs/70).
const char* keyboard_current() { return "none"; }

bool keyboard_select(const char*) { return false; }

// **No band, so it is never up, never comes down and it types nothing** (0.180.0, 0.189.21): the shell asks these on every
// board —the wire keyboard is a keyboard of the page, and a board without one has no box for its bytes to land in— and the
// honest answer to all three is the one this build has (docs/30, docs/50).
bool keyboard_hide() { return false; }

bool keyboard_visible() { return false; }

// **The wire keyboard is the one drawn on a band of the glass** (0.200.7): `shell.cpp` asks this on every board before it hands the
// port over, and there is no such band here, so the answer is no — the serial port keeps its own line editor, which is what this
// board has always done (docs/30, docs/50).
bool keyboard_is_the_wire() { return false; }

bool keyboard_type_the_wire(const char*, size_t) { return false; }

// **The three taps are the page's** (0.189.101): the gesture that closes the app in front belongs to the glass, so a board
// without one has nothing to take away and nothing to refuse; `true` is what `three_taps_close()` answers on a glass, which is
// the state this build is always in (docs/30, docs/90).
bool three_taps_close() { return true; }

bool set_three_taps_close(bool) { return false; }

bool pinch_closes() { return true; }

bool set_pinch_close(bool) { return false; }

}  // namespace ui

// **The rectangle of a paint is a question for a glass that is not here** (0.179.12): `panel` at the prompt asks
// these three and answers `no glass on this board`, the same sentence the five boards without a panel give to
// `splash` (docs/30, docs/50).
namespace display {

bool available() { return false; }

// **No glass, so no surface to hand anybody** (0.189.141): `shell::start_the_home_app` asks for it to know whether a board has a
// page to come back to —a board with no screen keeps its prompt, which is where a person wants to be— and the four boards of
// this build answered with a symbol that did not exist: the 0.189.139 added the question to `shell.cpp` and `display.cpp` is
// all inside `#if LUNOK_GLASS`, that is, the link of the four was left without it and the CI would have refused them
// (docs/50, docs/75).
hal::ISurface* surface() { return nullptr; }

bool partial_from_the_box() { return false; }

bool set_partial_from_the_box(bool) { return false; }

// **The pixels do not come out of any board** (0.189.66): `panel flush` prints the style the glass has and `panel bus` its clock, so
// these answer what a board with no panel can: the way that every controller has, at the clock the desk says the bus has, and
// a change of either refused with the sentence of this build (docs/50).
hal::FlushStyle flush_style() { return hal::FlushStyle::kRows; }

bool set_flush_style(hal::FlushStyle) { return false; }

const char* flush_style_name(hal::FlushStyle) { return kNoGlass; }

bool flush_style_of(const char*, hal::FlushStyle&) { return false; }

uint32_t bus_mhz() { return 0; }

bool set_bus_mhz(uint32_t) { return false; }

// **A board without a glass has nothing to leave asleep** (0.190.19): the switch exists and says nothing, so the kernel and the shell can ask it
// on any board without a `#if` of their own (docs/50, docs/75).
void set_the_glass_asleep(bool) {}

bool the_glass_is_asleep() { return false; }

// **And the same for the door of the row and the VCOM** (0.190.61): the two knobs of the wave (`panel gate` and `panel vcom`) are asked
// by the same command on every board, and a glass with no controller answers zero and refuses the change —which is what this build
// says about a panel it does not have— instead of a link that does not close (docs/50, docs/75).
// What is missing here is what left the five bands without a glass without linking on 19/11: `display.cpp` whole
// lives inside `#if LUNOK_GLASS` and this file is the only answer they have.
uint16_t vcom_mv() { return 0; }

bool set_vcom_mv(uint16_t) { return false; }

uint32_t gate_ns() { return 0; }

bool set_gate_ns(uint32_t) { return false; }

// **And the waveform, which is a question of the glass** (0.190.166): `cfg waveform` and `panel waveform` ask it on every board, and a board
// without a glass answers the same as the other three doors of the panel —nothing and a refusal— instead of leaving the link without the symbols,
// which is what happened when the command arrived (docs/50, docs/75).
const char* waveform() { return kNoGlass; }

bool set_waveform(const char*) { return false; }

const char* waveform_at(uint8_t, uint8_t*, uint8_t*) { return kNoGlass; }

// **And the temperature, which is a question of the same glass** (1.0.12): a board with no glass has no waveform to aim, that is,
// it answers zero degrees and refuses the number they put on it, as it does with the VCOM and the waveform (docs/50, docs/75).
int temperature() { return 0; }

bool temperature_is_measured() { return false; }

bool temperature_is_held() { return false; }

bool set_temperature(int) { return false; }

bool clear_temperature() { return false; }

// **And a paint that goes nowhere says yes** (0.189.162): a board with no glass has nothing to send and nothing to refuse, and the
// callers of `present` are the ones that paint a page —`panel bars`, the card of the system—, which such a board does not have.
bool present(hal::UpdateMode) { return false; }

}  // namespace display

// **The page of an app that has died has nowhere to be painted** (0.189.162): the page of `app_error.cpp` is inside `LUNOK_GLASS` with the
// rest of the page of this system, so a board with no glass answers here —and says where the why is, which is the log and the
// console, because that is the whole of what such a board has— instead of a build that does not link (docs/30, docs/50).
namespace app_error {

void show(const char* id, const char* text) {
  (void)text;
  log_printf(pal::kLogError, "ERROR", "the app %s has stopped; the why is on the console", (id != nullptr) ? id : "(no app)");
}

void set_wait_ms(int64_t) {}

}  // namespace app_error

}  // namespace kernel

#endif  // !LUNOK_GLASS
