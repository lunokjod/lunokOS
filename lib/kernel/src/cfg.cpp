// Where the settings of an app are kept, and which unit is behind `/cfg`.
#include "kernel/meter.h"
#include "kernel/a2dp.h"
#include "kernel/bluetooth.h"
#include "kernel/camera.h"
#include "kernel/cfg.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "hal/hal.h"
#include "kernel/calendar.h"
#include "kernel/gps.h"
#include "kernel/log.h"
#include "kernel/net.h"
#include "kernel/power.h"
#include "kernel/splash.h"
#include "kernel/vfs.h"
#include "luabind/luabind.h"
#include "pal/pal.h"

namespace kernel {
namespace cfg {
namespace {

const char kNamespace[] = "cfg";
const char kKey[] = "unit";
// **The keyboard is a setting of the system and not of an app** (0.93.0): it is chosen with `cfg keyboard <id>` and it
// survives a reboot like the unit does. The name is the id of one of the children of `ui`, and `cfg` keeps only the
// string: which keyboards exist is the UI's to say (docs/30, docs/70).
const char kKeyboardKey[] = "keyboard";
// **The picture of the start is a word of the splash** (0.115.0): the two drawings of the logo are two moments, and
// this only keeps the name of the one the person chose. A word that is not one of them is refused where it is typed,
// so the boot never paints a guess (docs/30, docs/50).
const char kBootKey[] = "boot";
const size_t kNameCap = 12;

// **The app the board starts when it comes up** (0.119.0): the key of the store, and the name the build carries.
// A board that says nothing gets no home app, which is the prompt. `LUNOK_HOME_APP` is what `platformio.ini` writes
// per board (`-D LUNOK_HOME_APP=\"<id>\"`) and the fallback here is for a build that says nothing at all.
const char kHomeKey[] = "home";
#ifndef LUNOK_HOME_APP
#define LUNOK_HOME_APP ""
#endif
// The longest id the door presents is 39 characters plus the null (see `apps::Entry`), so the setting has room for
// the whole name of either half of the door —`squares` and `squares-SD`— and not one byte more.
const size_t kHomeCap = 40;

// **The hour of the person, which is an offset from the chip's** (0.125.0): the key of the store, and the number the
// whole system asks for. It is kept as the text the command wrote —`+01:00`— because a person who reads the store
// with `nvs` has to be able to read what is there (docs/30, docs/60, docs/70).
const char kTzKey[] = "tz";
const size_t kTzCap = 8;  // "+01:00" and the null
// **Fourteen hours either way**, which is every zone the Earth has and a little more: a clock told to be sixteen hours
// ahead is a typo and not a place.
const int32_t kTzMaxMinutes = 14 * 60;

// **Leap day is no longer a setting** (0.192.57, the owner: *«we know how to calculate whether it is a leap year or not… there is no need for a
// toggle manual»*): a leap year is a fact of the Gregorian calendar, so `cfg/leap` is not read by anything any more and the
// key only exists here **to be erased from a store an older build wrote** (docs/60, docs/70). The first day of the week is
// the setting that is left, kept as the word a person reads with `nvs` —`week monday`/`week sunday`— (docs/60, docs/70).
const char kLeapKey[] = "leap";
// **The hour of summer, as the two words a person reads in the store** (0.182.0, docs/30, docs/70).
const char kDstKey[] = "dst";
const char kWeekKey[] = "week";

// **The slice of a turn of Lua, which is the latency of the system** (0.174.7): how many instructions of an app a turn
// is worth before the kernel takes the turn back for the glass, the keys and the radio. It is kept as the decimal text a
// person reads with `nvs` —`20000`— for the same reason the hour is kept as `+01:00`, and the number itself lives in
// `luabind`, which is the module that counts it: this door keeps the choice and puts it there at boot (docs/20, docs/75).
const char kTurnKey[] = "turn";
const size_t kTurnCap = 8;  // "200000" and the null
// **The interpreter's memory ceiling** (0.192.94): the key of the store and the room the number has, which is kilobytes —`auto` is the
// word of the default value and the number is what one reads with `nvs`— (docs/20, docs/30, docs/70).
const char kMemKey[] = "mem";
const size_t kMemCap = 12;  // "auto" or "65535" and the null, with room for what a snprintf may write
// **El parpalleig del cursor** (0.189.34): the key of the store and the room the number has in it, which is a number of
// milliseconds and nothing else —the option is called `cursor delay` at the prompt, and the store keeps the one word of the
// key, because a key of a key-value store is one word (docs/30, docs/70).
const char kCursorKey[] = "cursor";
const size_t kCursorCap = 8;  // "5000" and the null
// **Whether the launcher sorts the apps by usage** (0.189.13): kept as the words a person reads in the store —`on` and
// `off`— like the calendar and the hour of summer, and off until somebody asks for it (docs/30, docs/40).
const char kSortKey[] = "sort";
// **The settings app** (0.189.109): the name the gear of the panel runs, kept as a name like the app of the start and not as a
// path, for the same reason —a path in the settings is a way to make a board open any file at its first breath— (docs/30, docs/40).
const char kSettingsKey[] = "settings";
// **The allowed speeds** (0.189.107): the three bits of the steps the governor may use, kept as the list a person reads
// —`80,160,240`— and never as a number, for the same reason the hour is `+01:00` (docs/50, docs/70).
const char kFreqKey[] = "freq";
const size_t kFreqCap = 12;  // "80,160,240" and the null
// **The screen lock** (0.189.150): the app that covers the page, whether it is used at boot and on waking, and how many minutes
// without touching anything make it come out. Three keys and all three with the words a person reads in the `nvs` (docs/30, docs/60,
// docs/70).
const char kLockKey[] = "lock";
const char kLockOnKey[] = "lockon";
// **The switch of the Settings→Clock page** (0.192.63, the owner: *«add the option to the Settings->Clock app a ToggleBox "Sync with
// GPS" … If the GPS is on, the clock will be synchronised, both the internal one and the RTC»*): what the board remembers is whether it has to believe
// the sky's time when it has one (docs/30, docs/60).
const char kGpsSyncKey[] = "gpssync";
const char kSleepKey[] = "sleep";
const char kTouchWakeKey[] = "touchwake";
// **La becaina** (0.190.63): the switch of the Battery tab that turns the light sleep of the waits on and off.
const char kNapKey[] = "nap";
// **The Bluetooth keyboard, which is another door and another switch** (0.190.180) (docs/30, docs/50).
const char kBtKey[] = "bt";
// **And the volume of the tones** (0.200.80): a decision of the person and not a number of the driver, so it is saved like the switch of the
// Bluetooth i no es perd a cada reinici (docs/30, docs/70).
const char kBtVolumeKey[] = "vol";
const uint8_t kVolumeDefault = 25;
// **The `btmode` key is no longer read** (0.191.0): there used to be a mode to choose —`keyboard`, `mouse` or `both`— and the board always publishes
// both things, so whatever word is in the store belongs to nobody. It is not erased because there is no need to touch what is already there, and a
// board coming from an earlier version does not have to do anything (docs/30, docs/50).
// **The wifi radio, on or off** (0.190.221, the owner: *«If you turn the wifi on (you move it to "on") it is off at that moment,
// it is initialised»*): the same pair of things as `cfg bt` —a saved word and the real radio—, because the switch of the card of the
// bar must not be one thing and the prompt another (docs/30, docs/50).
const char kWifiKey[] = "wifi";
// **The receiver of the sky, on or off** (1.0.12, the owner: *«Make the GPS keep working in the background (the system receiving
// nemea lines and saving it to the SD the way I told you to do) a button like the one of bluetooth and wifi is the way»*): the same pair of
// things as `cfg wifi` —a word in the store and the module for real—, and it is remembered across a reboot because a receiver that a
// person turned on for a journey has to be on the next morning without anyone asking (docs/30, docs/50).
const char kGpsKey[] = "gps";
// **The colour and the cursor, on or off** (0.190.226, the owner: *«add the ansi on/off command (all outputs have ansi, but with
// this option it is filtered before sending to the line)»*): the code carries the codes always and this word decides whether they go through the filter that
// takes them out. It is born **on** —the font has the codes and whoever does not understand them loses them— and the boot sets it to `off` by itself when the terminal on
// the other end does not answer them (docs/30, docs/50).
const char kAnsiKey[] = "ansi";

// **And the two functions that read it and save it are further down**: the header `kernel/cfg.h` declares them, so the code above
// can call them without a declaration of its own (docs/45).
const char kUartWakeKey[] = "uartwake";
const char kLastSleepKey[] = "lastsleep";
const char kIdleKey[] = "idle";
// **The level of the log** (0.190.89): the word of the row of the System tab, kept like the keyboard's and read by the ring.
const char kLogLevelKey[] = "loglevel";
// **The glass light** (0.190.106, the owner: *«Add to Settings->System a toggle with "Use backlight" and a drop-down selector with all the
// possible values of the backlight»*): two keys and not one, because they are two different decisions —whether the board lights the glass, and with how much
// light— and a person wants to be able to switch it off without losing the level they had chosen (docs/30, docs/50).
// **The touch panel's mode** (0.190.107, the owner: *«add a toggle that says "Adaptative touch scan", this option turns on or off the
// panel's behaviour of lowering the sensitivity and raising it when there is a finger»*): a switch of the Input tab and a key of its own, because what
// it decides is whether the glass sweeps ten times per second when nobody is there or always at maximum (docs/30, docs/50).
const char kTouchScanKey[] = "touchscan";
// **The button under the glass** (0.190.110, the owner: *«Add to Settings->Input a Toggle to enable or disable it "Use software
// button"»*): one switch and that is it, because the button has no level and no size —the place is the board's and the panel works out the zone— (docs/30).
const char kSoftwareButtonKey[] = "swbutton";
// **The light that goes out when nobody is looking** (0.190.118, the owner: *«another Toggle "Dim when idle" like the Sleep when idle or the Lock the
// screen. This one, after 1 minute without touching the screen the backlight goes out and comes back on when the panel is touched»*): one key and that is it,
// because the minute belongs to the system and what a person chooses is whether they want it (docs/30, docs/50).
const char kDimIdleKey[] = "dimidle";
// **The breath while charging** (0.190.162, the owner: *«If the T5S3 is charging the battery I want the "breathe" effect on the backlight until it stops
// charging. Add a Toggle to the Settings->Battery app that says "Breathe while charging"»*): one key and that is it —the gesture is the same as the one
// of the light that goes out when nobody is looking—, and it comes **on**, because a cable that says nothing is what the person was asking to stop having (docs/30, docs/50).
const char kBreatheKey[] = "breathe";
// **The cable notice** (0.190.165, the owner: *«Add a toggle to Settings->System "Announce charge" (true by default) that will show the splash of
// "charging" when it detects that it is plugged in»*): one key and that is it, and it comes **on** because a cable that says nothing is what the person wants to stop
// having; whoever does not want it turns it off on the settings page (docs/30, docs/50).
const char kAnnounceChargeKey[] = "announcecharge";
const char kBacklightKey[] = "backlight";
const char kBacklightLevelKey[] = "backlightlevel";
// **The turn of the glass** (0.190.281, the owner: *«Add command»*): the turn a person chose with `rotate 90`, saved like any other
// taste of the glass. `270` is the usual one —the portrait page over the landscape glass— and what is not one of the four turns is not a turn
// (docs/30, docs/50).
const char kRotateKey[] = "rotate";
const uint16_t kRotationDefault = 270;
const size_t kLogLevelCap = 8;
const char kLockAfterKey[] = "lockafter";
// **When the camera sensor falls asleep** (1.1.1, docs/47): zero is «never» and the rest are seconds of stillness. The list is short on
// purpose —what a person can undo from the console— and the value is born at one minute, which is what the cell of the TimerCamera pays
// without complaining (docs/30, docs/47, docs/75).
const char kCameraIdleKey[] = "cameraidle";
const uint16_t kCameraIdleSeconds[] = {0, 30, 60, 120, 300};
const uint16_t kCameraIdleDefault = 60;
const size_t kLockCap = 40;
const uint8_t kLockAfterDefault = 10;
// **The three stillness times a person can choose** (0.190.13, the owner: *«Fix the DeepSleep times, set 5,10,15
// minutes»*): five minutes, ten and fifteen —the page's list is this one and a number that is not in it would be a setting the
// page does not know how to show or undo—. And they are the same three as the lock's, so a person can choose that the lock arrives
// before the sleep (5 for the lock and 15 for the sleep), which is the order that makes sense (docs/30, docs/60).
const uint16_t kIdleSeconds[] = {300, 600, 900};
const uint16_t kIdleDefault = 300;
const char kOn[] = "on";
const char kOff[] = "off";
const char kMonday[] = "monday";
const char kSunday[] = "sunday";

hal::IStorage* g_card = nullptr;
hal::IStorage* g_flash = nullptr;
hal::IKeyValue* g_nvs = nullptr;
// What the person asked for, and it is what is saved.
char g_preference[kNameCap] = "auto";
// What is really behind `/cfg` after looking at what is mounted.
const char* g_unit = "";
// The keyboard the person chose, the id of one of the children of `ui`.
char g_keyboard[kNameCap] = "qwerty";
// The drawing of the logo shown when the board comes up.
char g_boot[kNameCap] = "boot";
// The app the board starts by itself, empty for none, and it starts as the build's default (0.119.0).
char g_home[kHomeCap] = LUNOK_HOME_APP;
// **The app the settings button opens** (0.189.109): `settings` unless the store says another name, and empty when a person said
// `none` —a gear that does nothing is a choice and the panel says so before it asks for anything— (docs/30, docs/40).
char g_settings[kNameCap] = "settings";
// **The memory ceiling a person has chosen** (0.192.94): zero is `auto`, that is half of what the board gives. It is a number of
// kilobytes and not a pointer: what commands is decided at the boot of each app, with what the board says at that moment (docs/20, docs/75).
uint32_t g_interpreter_mem_kb = 0;
// **The screen lock** (0.189.150): the page, the switch and the minutes. The page starts as `device_lock` —the one
// this system carries for exactly this—, the switch off, and ten minutes, which is the middle of the three a person can pick.
char g_lock[kLockCap] = "device_lock";
bool g_lock_on = false;
// **And the time of the sky, off by default** (0.192.63): believing the GPS means that the board's clock jumps when the sky says so, and that
// is a decision of the person —a board that changes its time on its own when the GPS has a bad day is worse than one that is two seconds
// tard— (docs/30, docs/60).
bool g_gps_sync = false;
// **The board's own sleep** (0.190.5): on by default, which is the rule of law 9; the page of the settings turns it off and this is what
// remembers the answer (docs/60).
bool g_sleep_on = true;
// **The finger, off by default** (0.190.16): the board hears a finger only when a person asks for it (docs/50, docs/60).
bool g_wake_on_touch = false;
// **The nap, on by default** (0.190.63, the owner: *«[X] Light sleep instead of wait»*): waiting awake is current nobody asked for and a
// light sleep keeps everything the system needs; a board that cannot nap ignores it, which is what `power::can_nap` says (docs/50, docs/60).
bool g_nap_on = true;
// **Off by default on the boards with glass** (0.190.180): on, the board is a keyboard and takes no naps; so what is not asked for does not
// es paga (docs/60).
//
// **And on by default on the ones that have none** (0.200.13, the owner: *«then if I flash the firmware by atom, will it be a beacon with
// console and batt by default?»*): a board with no glass has no page, no keyboard of the page and nobody to point at anything, so what
// is left of Bluetooth for it is **what it gives**: the beacon, the console and the battery level. There, not switching it on saves nothing for anybody —
// there is nothing to save— and it leaves the board without its only function until a person finds the command (docs/30, docs/50).
#if LUNOK_GLASS
bool g_bt_on = false;
#else
bool g_bt_on = true;
#endif
// **And the wifi radio** (0.190.221): on means the driver up, which is not the same as being connected —something this
// system uses and lets go when the job is done— (docs/30, docs/50).
bool g_wifi_on = false;
// **And the receiver of the sky** (1.0.12): off by default, because it is a module that sucks from the rail and nobody should pay for it without having
// asked for it; the app's switch and `cfg gps on` turn it on and the word stays (docs/30, docs/50).
bool g_gps_on = false;
// **The output value of `ansi`** (0.190.226): the codes are written in the source and the filter is what removes them; what decides
// **who is on the other end of the wire** is the terminal's probe, and that is why since 0.200.14 the factory value is **off** and it only comes on
// by itself if the terminal has answered that it understands the codes (`ansi_chosen` says whether a person has chosen it, and then it is the one that commands) (docs/30, docs/50).
bool g_ansi = false;
bool g_ansi_chosen = false;
bool g_uart_wake = true;
// **Una frase i prou** (0.190.152): the report of the last deep sleep, as the board wrote it. It is a note for a person and not a setting, o
// so it has no default value and is not validated: what is there is what the board said (docs/50, docs/70).
char g_last_sleep[160] = {0};
// **And the level, which starts at `debug`** (0.190.89): the default is what this system has always written —everything—, and the row changes it.
char g_log_level[kLogLevelCap] = "debug";
// **The glass light, off by default and at the middle** (0.190.106): off because a light nobody asked for is current nobody asked for, and half
// because a level that is picked for the first time should be worth looking at (docs/30, docs/50).
// **Adaptive by default** (0.190.107): the board comes out of the box saving what can be saved —ten scans a second while nobody is on the
// glass— and a person who wants the glass at its top speed turns the switch off (docs/30, docs/50).
bool g_touch_adaptive = true;
// **On by default** (0.190.110): the circle under the glass is there on the board and what is under it is a fake button that only works because the
// finger touches the panel; which means the system uses it unless told otherwise (docs/30, docs/50).
bool g_software_button = true;
// **On by default** (0.190.118): a backlight on on a board nobody is looking at is the current this system saves; if a
// person wants the page lit all the time, they switch it off here (docs/30, docs/50).
bool g_dim_when_idle = true;
// **The breath of the glass with the cable plugged in** (0.190.162): on by default —a cable that can be seen without looking at the bar— and the person can take it off
// if they want a still glass while the board charges (docs/30, docs/50).
bool g_breathe_on = true;
bool g_announce_charge = true;
bool g_backlight = false;
uint8_t g_backlight_level = 128;
// **The turn of the glass, and it is born where the system has always started** (0.190.281): the portrait page of 540 × 960 over the landscape glass.
uint16_t g_rotation = kRotationDefault;
uint8_t g_lock_after = kLockAfterDefault;
// **And the sensor's sleep** (1.1.1): what the board remembers, and the kernel applies it at `camera::boot` (docs/47).
uint16_t g_camera_idle = kCameraIdleDefault;
// **How much stillness before deep sleep** (0.190.9, the owner: *«add a time selector for the idle of settings->battery (to do the
// DeepSleep)»*): seconds, and the policy of `power` reads it from here instead of the constant of ten (docs/30, docs/60).
uint16_t g_idle_seconds = kIdleDefault;
// The minutes the local hour is ahead of UTC, which is zero until somebody says otherwise (0.125.0).
int16_t g_tz_minutes = 0;
// **The hour of summer is off until somebody says otherwise**: a clock that adds an hour on its own is a clock that lies in
// the winter (0.182.0, docs/60).
bool g_dst = false;
uint8_t g_week_start = 1;
// **A launcher shows the door's order until a person asks for another** (0.189.13): the count of uses is the launcher's
// and this is only the switch that says whether it sorts by it (docs/30, docs/40).
bool g_sort_by_usage = false;
// **The three speeds live in `power` and not here** (0.189.107): the mask is the policy's own number —it is the governor that
// has to obey it— and this door reads and writes it there. A byte here and a byte there were eight of `.bss` in a build whose
// `dram0.bss` is exactly full (docs/75).

bool same(const char* a, const char* b) { return a != nullptr && b != nullptr && strcmp(a, b) == 0; }

// **Every setting that is saved, said with its key** (0.190.111, the owner: *«When something is selected in settings or changes value, I want
// to see it in the log, with the nvs key that is meant to be used»*). There is **one** door that writes a setting and it is this one: nobody in this file
// calls the store directly any more, so the log line cannot be forgotten in one setting and remembered in another —which is exactly
// how a key gets lost—. The value is said as it is left saved, and the full name `cfg/<clau>` is what a person searches for with `nvs` or with `mem`
// (docs/30, docs/70).
//
// **And the store answers**: `set` answers yes when it has taken the value —and with deferred writes it means «noted», not «in the flash»—, so
// the line says both things: what has been asked for and what the store has done with it (docs/70, docs/75).
bool keep(const char* key, const char* value) {
  if (g_nvs == nullptr) {
    log_markf("NVS", "%s/%s = %s, and this board has no store to keep it", kNamespace, key, value);
    return false;
  }
  meter::Scope scope(meter::kKvSet);
  const bool taken = g_nvs->set(kNamespace, key, value, strlen(value));
  // **And with the `NVS` tag, which is what a person searches for** (0.190.114): the key of this system is `cfg/<key>` and who has it is the store;
  // the line is said like the thing it is and not like the module that asks for it (docs/30, docs/70).
  log_markf("NVS", "%s/%s = %s%s", kNamespace, key, value, taken ? "" : " (the store refused it)");
  return taken;
}

// **The settings live in the key-value store**, which is a write to the flash and not a variable (docs/70, docs/75).
void remember() { (void)keep(kKey, g_preference); }

bool remember_keyboard() {
  if (g_nvs == nullptr) return false;
  return keep(kKeyboardKey, g_keyboard);
}

bool remember_boot() {
  if (g_nvs == nullptr) return false;
  return keep(kBootKey, g_boot);
}

// **None is a word and not an empty value** (0.119.0): the store keeps a string, and a key that was cleared has to
// read back as "no home app" on the next boot. `none` is therefore the one name an app cannot have as its home id,
// and the command says so where it is typed (docs/30, docs/70).
bool remember_home() {
  if (g_nvs == nullptr) return false;
  const char* value = (g_home[0] != '\0') ? g_home : "none";
  return keep(kHomeKey, value);
}

bool remember_dst() {
  if (g_nvs == nullptr) return false;
  const char* word = g_dst ? kOn : kOff;
  return keep(kDstKey, word);
}

bool remember_week() {
  if (g_nvs == nullptr) return false;
  const char* word = (g_week_start == 7) ? kSunday : kMonday;
  return keep(kWeekKey, word);
}

bool remember_turn() {
  if (g_nvs == nullptr) return false;
  char text[kTurnCap] = {0};
  snprintf(text, sizeof(text), "%u", static_cast<unsigned>(luabind::turn_budget()));
  return keep(kTurnKey, text);
}

bool remember_interpreter_mem() {
  if (g_nvs == nullptr) return false;
  char text[kMemCap] = {0};
  if (g_interpreter_mem_kb == 0) {
    snprintf(text, sizeof(text), "%s", "auto");
  } else {
    snprintf(text, sizeof(text), "%u", static_cast<unsigned>(g_interpreter_mem_kb));
  }
  return keep(kMemKey, text);
}

bool remember_cursor() {
  if (g_nvs == nullptr) return false;
  char text[kCursorCap] = {0};
  snprintf(text, sizeof(text), "%d", static_cast<int>(luabind::caret_blink_ms()));
  return keep(kCursorKey, text);
}

bool remember_sort() {
  if (g_nvs == nullptr) return false;
  const char* word = g_sort_by_usage ? kOn : kOff;
  return keep(kSortKey, word);
}

bool remember_settings() {
  if (g_nvs == nullptr) return false;
  const char* value = (g_settings[0] != '\0') ? g_settings : "none";
  return keep(kSettingsKey, value);
}

bool remember_lock() {
  if (g_nvs == nullptr) return false;
  const char* value = (g_lock[0] != '\0') ? g_lock : "none";
  return keep(kLockKey, value);
}

bool remember_wake_on_touch() {
  if (g_nvs == nullptr) return false;
  const char* word = g_wake_on_touch ? kOn : kOff;
  return keep(kTouchWakeKey, word);
}

bool remember_dim_idle() {
  if (g_nvs == nullptr) return false;
  const char* word = g_dim_when_idle ? kOn : kOff;
  return keep(kDimIdleKey, word);
}

bool remember_software_button() {
  if (g_nvs == nullptr) return false;
  const char* word = g_software_button ? kOn : kOff;
  return keep(kSoftwareButtonKey, word);
}

bool remember_touch_adaptive() {
  if (g_nvs == nullptr) return false;
  const char* word = g_touch_adaptive ? kOn : kOff;
  return keep(kTouchScanKey, word);
}

bool remember_backlight() {
  if (g_nvs == nullptr) return false;
  const char* word = g_backlight ? kOn : kOff;
  // **The light is two keys and both are said** (0.190.106): the switch and the level; a person who changes one has to see both
  // lines, because what is saved is the pair (docs/30, docs/70).
  char level[8] = {0};
  snprintf(level, sizeof(level), "%u", static_cast<unsigned>(g_backlight_level));
  const bool on_kept = keep(kBacklightKey, word);
  const bool level_kept = keep(kBacklightLevelKey, level);
  return on_kept && level_kept;
}

bool remember_rotation() {
  if (g_nvs == nullptr) return false;
  char word[8] = {0};
  snprintf(word, sizeof(word), "%u", static_cast<unsigned>(g_rotation));
  return keep(kRotateKey, word);
}

bool remember_log_level() {
  if (g_nvs == nullptr) return false;
  return keep(kLogLevelKey, g_log_level);
}

bool remember_wifi_on() { return keep(kWifiKey, g_wifi_on ? kOn : kOff); }

bool remember_gps_on() { return keep(kGpsKey, g_gps_on ? kOn : kOff); }

bool remember_ansi() { return keep(kAnsiKey, g_ansi ? kOn : kOff); }

bool remember_announce_charge() {
  if (g_nvs == nullptr) return false;
  const char* word = g_announce_charge ? kOn : kOff;
  return keep(kAnnounceChargeKey, word);
}

bool remember_breathe() {
  if (g_nvs == nullptr) return false;
  const char* word = g_breathe_on ? kOn : kOff;
  return keep(kBreatheKey, word);
}

bool remember_uart_wake() {
  if (g_nvs == nullptr) return false;
  const char* word = g_uart_wake ? kOn : kOff;
  return keep(kUartWakeKey, word);
}

bool remember_nap_on() {
  if (g_nvs == nullptr) return false;
  const char* word = g_nap_on ? kOn : kOff;
  return keep(kNapKey, word);
}

uint8_t g_bt_volume = kVolumeDefault;

bool remember_bt_volume() {
  if (g_nvs == nullptr) return false;
  char text[8];
  snprintf(text, sizeof(text), "%u", static_cast<unsigned>(g_bt_volume));
  return keep(kBtVolumeKey, text);
}

bool remember_bt_on() {
  if (g_nvs == nullptr) return false;
  const char* word = g_bt_on ? kOn : kOff;
  return keep(kBtKey, word);
}

bool remember_sleep_on() {
  if (g_nvs == nullptr) return false;
  const char* word = g_sleep_on ? kOn : kOff;
  return keep(kSleepKey, word);
}

bool remember_idle() {
  if (g_nvs == nullptr) return false;
  char text[8];
  snprintf(text, sizeof(text), "%u", static_cast<unsigned>(g_idle_seconds));
  return keep(kIdleKey, text);
}

bool remember_gps_sync() {
  if (g_nvs == nullptr) return false;
  return keep(kGpsSyncKey, g_gps_sync ? kOn : kOff);
}

bool remember_lock_on() {
  if (g_nvs == nullptr) return false;
  const char* word = g_lock_on ? kOn : kOff;
  return keep(kLockOnKey, word);
}

bool remember_lock_after() {
  if (g_nvs == nullptr) return false;
  char text[8];
  snprintf(text, sizeof(text), "%u", static_cast<unsigned>(g_lock_after));
  return keep(kLockAfterKey, text);
}

bool remember_camera_idle() {
  if (g_nvs == nullptr) return false;
  char text[8];
  snprintf(text, sizeof(text), "%u", static_cast<unsigned>(g_camera_idle));
  return keep(kCameraIdleKey, text);
}

bool remember_freq() {
  if (g_nvs == nullptr) return false;
  char text[kFreqCap] = {0};
  // **And what is saved are the floor and the ceiling** (0.190.175): a mask written by an older build can carry the middle bit, and a rule that
  // reads it back as if it were still a setting is a rule that lies about what the board does (docs/50, docs/60).
  if (!freq_text(text, sizeof(text), static_cast<uint8_t>(freq_mask() & 0x05))) return false;
  return keep(kFreqKey, text);
}

bool remember_tz() {
  if (g_nvs == nullptr) return false;
  char text[kTzCap] = {0};
  tz_text(text, sizeof(text), g_tz_minutes);
  return keep(kTzKey, text);
}

// Picks the unit and tells the VFS where `/cfg` points. The fallback is said out loud:
// asking for the card and getting the flash in silence would be the settings moving
// without anybody deciding it.
void apply() {
  const bool card_first = !same(g_preference, "littlefs");
  if (card_first && g_card != nullptr) {
    g_unit = "sd";
  } else if (g_flash != nullptr) {
    g_unit = "littlefs";
  } else if (g_card != nullptr) {
    g_unit = "sd";
  } else {
    g_unit = "";
  }

  if (same(g_preference, "sd") && g_card == nullptr) {
    log_printf(pal::kLogWarn, "CFG", "no card; the settings go to the flash");
  }
  hal::IStorage* storage = same(g_unit, "sd") ? g_card : g_flash;
  vfs::set_cfg_storage((g_unit[0] != '\0') ? storage : nullptr, g_unit);
  // **And the floor of the apps, which is the same choice** (0.190.8, the owner: *«why are the history data of Battery and
  // TimeClock lost when flashing a new firmware? aren't the data saved to the SD ? … I have lost all today's data»*): `/data/<id>/`
  // was always the flash —`vfs::init` mounted it over littlefs and that was it—, so `pio run -t uploadfs`, which rewrites the
  // whole littlefs partition from `build/disk/<entorn>`, took away with every firmware the battery's log, the marks
  // of the clock, the events of the agenda and the samples of the time. With the card chosen —or with `auto`, which is the card when
  // there is one— `/data` is on the card, and a flash does not touch that (docs/30, docs/70, docs/80).
  //
  // **It is not a new setting**: it is the «preferred disk» that was already there (`cfg auto|sd|littlefs`, the *Preferred disk* row of the
  // Disk tab) and that decided only `/cfg`. A second preference for the same question would be two doors that can
  // say different things and twenty bytes of DRAM that the Paper does not have (measured on 18/11: `dram0_0_seg` overflowed by 24 bytes).
  if (g_unit[0] != '\0' && storage != nullptr) {
    storage->mkdir("data");
    vfs::set_data_storage(storage, g_unit);
    log_printf(pal::kLogInfo, "CFG", "the ground of the apps is the %s (/data is %s/data)",
               same(g_unit, "sd") ? "card" : "flash", same(g_unit, "sd") ? "/sd" : "/littlefs");
  }
}

}  // namespace

// **The last sleep, saved in the store** (0.190.151, the owner: *«the power button does a reset and everything goes to shit»*): the RTC RAM of
// this board goes away with the supply, so the line the board can say at the boot that follows a deep sleep is written here while it
// is fresh, and `power last` answers from here when the power button has emptied everything else (docs/50, docs/70).
// **Outside the anonymous namespace, which is what makes it callable**: a symbol inside it is private to this file and the link would not find
// it, which is exactly what happened when it was first written here (docs/95).
bool keep_the_last_sleep(const char* text) {
  if (text == nullptr || text[0] == '\0') return false;
  snprintf(g_last_sleep, sizeof(g_last_sleep), "%s", text);
  return keep(kLastSleepKey, g_last_sleep);
}

const char* the_last_sleep() { return g_last_sleep; }

void boot(hal::IPlatform& platform) {
  g_nvs = platform.nvs();
  g_card = platform.storage("/sd");
  g_flash = platform.storage("/littlefs");
  // **The home app starts at the name the build carries** (0.119.0) and only the store can move it: a second boot
  // of the same object —the tests boot the kernel again— must not inherit the name of the run before.
  snprintf(g_home, sizeof(g_home), "%s", LUNOK_HOME_APP);
  // The hour starts at UTC for the same reason: an emulator that boots twice must not inherit the offset of the run before.
  g_tz_minutes = 0;
  g_idle_seconds = kIdleDefault;
  // **And the calendar starts as this system was born**: the week from Monday, put in the calendar before the store is
  // read so that a second boot of the same object —the tests— does not inherit the run before (docs/60).
  g_dst = false;
  g_week_start = 1;
  calendar::set_week_start(1);
  snprintf(g_preference, sizeof(g_preference), "%s", "auto");

  char raw[kNameCap] = {0};
  size_t len = 0;
  // **The setting is read from the key-value store**, which is a chip and not a variable, and the
  // meter counts it like any other door (docs/70).
  bool found = false;
  if (g_nvs != nullptr) {
    meter::Scope scope(meter::kKvGet);
    found = g_nvs->get(kNamespace, kKey, raw, sizeof(raw) - 1, len) && len > 0;
  }
  if (found) {
    raw[len] = '\0';
    if (same(raw, "auto") || same(raw, "sd") || same(raw, "littlefs")) {
      snprintf(g_preference, sizeof(g_preference), "%s", raw);
    }
  }
  char raw_keyboard[kNameCap] = {0};
  size_t keyboard_len = 0;
  if (g_nvs != nullptr) {
    meter::Scope scope(meter::kKvGet);
    if (g_nvs->get(kNamespace, kKeyboardKey, raw_keyboard, sizeof(raw_keyboard) - 1, keyboard_len) &&
        keyboard_len > 0 && keyboard_len < sizeof(g_keyboard)) {
      raw_keyboard[keyboard_len] = '\0';
      snprintf(g_keyboard, sizeof(g_keyboard), "%s", raw_keyboard);
    }
  }

  // **The drawing of the logo, if the store says one that this build knows**: a word left by an older build —or by
  // a build with another drawing— falls back to the word `boot` and says so, because a boot that paints nothing out
  // of a setting nobody can read is a boot that hides a broken setting (docs/30, docs/50, docs/70).
  char raw_boot[kNameCap] = {0};
  size_t boot_len = 0;
  if (g_nvs != nullptr) {
    meter::Scope scope(meter::kKvGet);
    if (g_nvs->get(kNamespace, kBootKey, raw_boot, sizeof(raw_boot) - 1, boot_len) && boot_len > 0 &&
        boot_len < sizeof(g_boot)) {
      raw_boot[boot_len] = '\0';
      if (is_a_boot_word(raw_boot)) {
        snprintf(g_boot, sizeof(g_boot), "%s", raw_boot);
      } else {
        log_printf(pal::kLogWarn, "CFG", "no boot picture '%s' in this build; boot stays", raw_boot);
      }
    }
  }
  // **The app the board starts by itself, if the store says one** (0.119.0): the word `none` is a board that comes
  // up at the prompt, which is what a person gets when they clear it. A name that is not on the disk right now is
  // kept and not refused: the card that carries the app may be out of the slot this morning, and a boot that had to
  // argue about it would be a boot that cannot be told anything (docs/30, docs/40, docs/70).
  char raw_home[kHomeCap] = {0};
  size_t home_len = 0;
  // **A board born to do one thing does not ask which one** (1.1.22): `LUNOK_HOME_FIXED` says that the default name of this build commands
  // over the memory, and it is what the TimerCamera-F needs —a camera plugged into a corner has nobody to write `cfg home` for it, and
  // the memory of a board that has lived other lives could make it start at the prompt for ever more—. The key is still saved, but
  // it is not read; and `cfg home` says so where it matters (docs/30, docs/40, docs/47).
  if (g_nvs != nullptr && !home_app_is_the_builds()) {
    meter::Scope scope(meter::kKvGet);
    if (g_nvs->get(kNamespace, kHomeKey, raw_home, sizeof(raw_home) - 1, home_len) && home_len > 0 &&
        home_len < sizeof(g_home)) {
      raw_home[home_len] = '\0';
      if (strcmp(raw_home, "none") == 0) {
        g_home[0] = '\0';
      } else {
        snprintf(g_home, sizeof(g_home), "%s", raw_home);
      }
    }
  }
  // **The hour of the person, if the store says one** (0.125.0): a value that does not parse —a text an older build
  // wrote, a zone this clock cannot have— falls back to UTC and says so, because a clock silently twelve hours off is
  // worse than one that never moved (docs/30, docs/60).
  char raw_tz[kTzCap] = {0};
  size_t tz_len = 0;
  if (g_nvs != nullptr) {
    meter::Scope scope(meter::kKvGet);
    if (g_nvs->get(kNamespace, kTzKey, raw_tz, sizeof(raw_tz) - 1, tz_len) && tz_len > 0 &&
        tz_len < sizeof(raw_tz)) {
      raw_tz[tz_len] = '\0';
      int32_t minutes = 0;
      if (parse_tz(raw_tz, minutes)) {
        g_tz_minutes = static_cast<int16_t>(minutes);
      } else {
        log_printf(pal::kLogWarn, "CFG", "tz '%s' is not an offset; the clock stays on UTC", raw_tz);
      }
    }
  }
  // **The leap-day key of an old board is erased** (0.192.57): a key nobody reads is a key a person sees with
  // `nvs` and cannot explain, and what this build has to leave is a store without the option that no longer exists. Erasing
  // a key that is not there writes nothing, so the price of this is a call per boot —and it is counted as what it is,
  // a write, because an erase wears the flash like any other (docs/60, docs/70, docs/75).
  if (g_nvs != nullptr) {
    meter::Scope scope(meter::kKvSet);
    if (g_nvs->erase(kNamespace, kLeapKey)) {
      log_printf(pal::kLogInfo, "CFG", "cfg/%s is gone: the leap day is counted from the date and not set", kLeapKey);
    }
  }
  char raw_dst[kNameCap] = {0};
  size_t dst_len = 0;
  if (g_nvs != nullptr) {
    meter::Scope scope(meter::kKvGet);
    if (g_nvs->get(kNamespace, kDstKey, raw_dst, sizeof(raw_dst) - 1, dst_len) && dst_len > 0 &&
        dst_len < sizeof(raw_dst)) {
      raw_dst[dst_len] = '\0';
      if (same(raw_dst, kOn) || same(raw_dst, kOff)) {
        g_dst = same(raw_dst, kOn);
      } else {
        log_printf(pal::kLogWarn, "CFG", "dst '%s' is not on or off; the hour of summer stays off", raw_dst);
      }
    }
  }
  char raw_week[kNameCap] = {0};
  size_t week_len = 0;
  if (g_nvs != nullptr) {
    meter::Scope scope(meter::kKvGet);
    if (g_nvs->get(kNamespace, kWeekKey, raw_week, sizeof(raw_week) - 1, week_len) && week_len > 0 &&
        week_len < sizeof(raw_week)) {
      raw_week[week_len] = '\0';
      if (same(raw_week, kMonday) || same(raw_week, kSunday)) {
        g_week_start = same(raw_week, kSunday) ? 7 : 1;
      } else {
        log_printf(pal::kLogWarn, "CFG", "week '%s' is not monday or sunday; the week starts on Monday", raw_week);
      }
    }
  }
  calendar::set_week_start(g_week_start);
  // **The slice of a turn, if the store says one** (0.174.7): a number that a slice cannot be —an older build's, a
  // typo, a zero— falls back to the one this build ships and says so, because an app that is never cut is a board that
  // stops answering the hand and nobody would know why (docs/20, docs/75).
  luabind::set_turn_budget(luabind::turn_budget_default());
  // **And the cursor blink goes back to the build's one before reading the disk** (0.189.34): the same rule the slice and the
  // offset follow —a second boot of the same object does not inherit what the run before wrote— (docs/30, docs/90).
  luabind::set_caret_blink_ms(luabind::caret_blink_default_ms());
  char raw_cursor[kCursorCap] = {0};
  size_t cursor_len = 0;
  if (g_nvs != nullptr) {
    meter::Scope scope(meter::kKvGet);
    if (g_nvs->get(kNamespace, kCursorKey, raw_cursor, sizeof(raw_cursor) - 1, cursor_len) && cursor_len > 0 &&
        cursor_len < sizeof(raw_cursor)) {
      raw_cursor[cursor_len] = '\0';
      int32_t delay = 0;
      if (parse_cursor_delay(raw_cursor, delay)) {
        luabind::set_caret_blink_ms(delay);
      } else {
        log_printf(pal::kLogWarn, "CFG", "cursor delay '%s' is not a blink of %d to %d ms; the cursor blinks at %d",
                   raw_cursor, static_cast<int>(luabind::caret_blink_min_ms()),
                   static_cast<int>(luabind::caret_blink_max_ms()), static_cast<int>(luabind::caret_blink_ms()));
      }
    }
  }
  // **And the interpreter's memory ceiling** (0.192.94): `auto` and a word that is not a number go back to the default value, and the number
  // stays as a number of kilobytes until somebody looks at it again —it is the boot of each app that compares it with what the board gives, and
  // there it stays inside what fits— (docs/20, docs/75).
  {
    char raw_mem[kMemCap] = {0};
    size_t mem_len = 0;
    if (g_nvs != nullptr) {
      meter::Scope scope(meter::kKvGet);
      if (g_nvs->get(kNamespace, kMemKey, raw_mem, sizeof(raw_mem) - 1, mem_len) && mem_len > 0 &&
          mem_len < sizeof(raw_mem)) {
        raw_mem[mem_len] = '\0';
        uint32_t kb = 0;
        if (parse_interpreter_mem(raw_mem, kb, 0)) {
          g_interpreter_mem_kb = kb;
        } else {
          log_printf(pal::kLogWarn, "CFG", "mem '%s' is not a number of kilobytes; the interpreter keeps the half of the board", raw_mem);
        }
      }
    }
  }
  char raw_turn[kTurnCap] = {0};
  size_t turn_len = 0;
  if (g_nvs != nullptr) {
    meter::Scope scope(meter::kKvGet);
    if (g_nvs->get(kNamespace, kTurnKey, raw_turn, sizeof(raw_turn) - 1, turn_len) && turn_len > 0 &&
        turn_len < sizeof(raw_turn)) {
      raw_turn[turn_len] = '\0';
      uint32_t instructions = 0;
      if (parse_turn(raw_turn, instructions)) {
        luabind::set_turn_budget(instructions);
      } else {
        log_printf(pal::kLogWarn, "CFG", "turn '%s' is not a slice of %u to %u instructions; turn stays at %u",
                   raw_turn, static_cast<unsigned>(luabind::turn_budget_min()),
                   static_cast<unsigned>(luabind::turn_budget_max()),
                   static_cast<unsigned>(luabind::turn_budget()));
      }
    }
  }
  // **The settings app, if the store names one** (0.189.109): `none` is the word that puts the gear back to nothing, exactly like
  // the app of the start, and a name longer than an app of this system has is not a name and is said (docs/30, docs/40).
  snprintf(g_settings, sizeof(g_settings), "%s", "settings");
  {
    char raw_settings[kNameCap] = {0};
    size_t settings_len = 0;
    if (g_nvs != nullptr) {
      meter::Scope scope(meter::kKvGet);
      if (g_nvs->get(kNamespace, kSettingsKey, raw_settings, sizeof(raw_settings) - 1, settings_len) && settings_len > 0 &&
          settings_len < sizeof(raw_settings)) {
        raw_settings[settings_len] = '\0';
        if (same(raw_settings, "none")) {
          g_settings[0] = '\0';
        } else {
          snprintf(g_settings, sizeof(g_settings), "%s", raw_settings);
        }
      }
    }
  }
  // **The screen lock, if the store says anything about it** (0.189.150): the page, the switch and the minutes. A `lockon` that
  // is neither `on` nor `off` leaves the switch off and says so —a switch that reads half a word is a board that locks
  // itself or does not for a reason nobody can see— and the minutes only take the three the page offers.
  {
    char raw_lock[kLockCap] = {0};
    size_t lock_len = 0;
    if (g_nvs != nullptr) {
      meter::Scope scope(meter::kKvGet);
      if (g_nvs->get(kNamespace, kLockKey, raw_lock, sizeof(raw_lock) - 1, lock_len) && lock_len > 0 &&
          lock_len < sizeof(raw_lock)) {
        raw_lock[lock_len] = '\0';
        if (same(raw_lock, "none")) {
          g_lock[0] = '\0';
        } else {
          snprintf(g_lock, sizeof(g_lock), "%s", raw_lock);
        }
      }
      char raw_sleep[8] = {0};
      size_t sleep_len = 0;
      if (g_nvs->get(kNamespace, kSleepKey, raw_sleep, sizeof(raw_sleep) - 1, sleep_len) && sleep_len > 0 &&
          sleep_len < sizeof(raw_sleep)) {
        raw_sleep[sleep_len] = '\0';
        if (same(raw_sleep, kOn) || same(raw_sleep, kOff)) {
          g_sleep_on = same(raw_sleep, kOn);
        } else {
          log_printf(pal::kLogWarn, "CFG", "sleep '%s' is not on or off; the board keeps its own policy", raw_sleep);
        }
      }
      // **And the volume**, which is the number next to it (docs/30, docs/70).
      char raw_vol[8] = {0};
      size_t vol_len = 0;
      if (g_nvs->get(kNamespace, kBtVolumeKey, raw_vol, sizeof(raw_vol) - 1, vol_len) && vol_len > 0 &&
          vol_len < sizeof(raw_vol)) {
        raw_vol[vol_len] = '\0';
        const long asked = strtol(raw_vol, nullptr, 10);
        if (asked >= 0 && asked <= 100) g_bt_volume = static_cast<uint8_t>(asked);
      }
      char raw_bt[8] = {0};
      size_t bt_len = 0;
      if (g_nvs->get(kNamespace, kBtKey, raw_bt, sizeof(raw_bt) - 1, bt_len) && bt_len > 0 && bt_len < sizeof(raw_bt)) {
        raw_bt[bt_len] = '\0';
        if (same(raw_bt, kOn) || same(raw_bt, kOff)) {
          g_bt_on = same(raw_bt, kOn);
        } else {
          log_printf(pal::kLogWarn, "CFG", "bt '%s' is not on or off; the keyboard stays off", raw_bt);
        }
      }
      // **And the wifi radio** (0.190.221): it is read here with all the rest and applied further down, because `cfg::boot` runs before
      // `net::boot` and the radio has no door at this moment yet.
      char raw_wifi[8] = {0};
      size_t wifi_len = 0;
      if (g_nvs->get(kNamespace, kWifiKey, raw_wifi, sizeof(raw_wifi) - 1, wifi_len) && wifi_len > 0 &&
          wifi_len < sizeof(raw_wifi)) {
        raw_wifi[wifi_len] = '\0';
        if (same(raw_wifi, kOn) || same(raw_wifi, kOff)) {
          g_wifi_on = same(raw_wifi, kOn);
        } else {
          log_printf(pal::kLogWarn, "CFG", "wifi '%s' is not on or off; the radio stays off", raw_wifi);
        }
      }
      // **And the colour** (0.190.226): the word is read with all the rest, and what is neither `on` nor `off` does not touch it —the factory value is
      // `on` and a broken word must not decide anything (docs/30, docs/50).
      char raw_ansi[8] = {0};
      size_t ansi_len = 0;
      if (g_nvs->get(kNamespace, kAnsiKey, raw_ansi, sizeof(raw_ansi) - 1, ansi_len) && ansi_len > 0 &&
          ansi_len < sizeof(raw_ansi)) {
        raw_ansi[ansi_len] = '\0';
        if (same(raw_ansi, kOn) || same(raw_ansi, kOff)) {
          g_ansi = same(raw_ansi, kOn);
          g_ansi_chosen = true;
        } else {
          log_printf(pal::kLogWarn, "CFG", "ansi '%s' is not on or off; the codes stay on", raw_ansi);
        }
      }
      char raw_note[sizeof(g_last_sleep)] = {0};
      size_t note_len = 0;
      if (g_nvs->get(kNamespace, kLastSleepKey, raw_note, sizeof(raw_note) - 1, note_len) && note_len > 0 &&
          note_len < sizeof(raw_note)) {
        raw_note[note_len] = '\0';
        snprintf(g_last_sleep, sizeof(g_last_sleep), "%s", raw_note);
      }
      char raw_uart[8] = {0};
      size_t uart_len = 0;
      if (g_nvs->get(kNamespace, kUartWakeKey, raw_uart, sizeof(raw_uart) - 1, uart_len) && uart_len > 0 &&
          uart_len < sizeof(raw_uart)) {
        raw_uart[uart_len] = '\0';
        if (same(raw_uart, kOn) || same(raw_uart, kOff)) {
          g_uart_wake = same(raw_uart, kOn);
        } else {
          log_printf(pal::kLogWarn, "CFG", "uartwake '%s' is not on or off; the console stays a door", raw_uart);
        }
      }
      char raw_announce[8] = {0};
      size_t announce_len = 0;
      if (g_nvs->get(kNamespace, kAnnounceChargeKey, raw_announce, sizeof(raw_announce) - 1, announce_len) &&
          announce_len > 0 && announce_len < sizeof(raw_announce)) {
        raw_announce[announce_len] = '\0';
        if (same(raw_announce, kOn) || same(raw_announce, kOff)) {
          g_announce_charge = same(raw_announce, kOn);
        } else {
          log_printf(pal::kLogWarn, "CFG", "announcecharge '%s' is not on or off; the cable says nothing", raw_announce);
        }
      }
      char raw_breathe[8] = {0};
      size_t breathe_len = 0;
      if (g_nvs->get(kNamespace, kBreatheKey, raw_breathe, sizeof(raw_breathe) - 1, breathe_len) && breathe_len > 0 &&
          breathe_len < sizeof(raw_breathe)) {
        raw_breathe[breathe_len] = '\0';
        if (same(raw_breathe, kOn) || same(raw_breathe, kOff)) {
          g_breathe_on = same(raw_breathe, kOn);
        } else {
          log_printf(pal::kLogWarn, "CFG", "breathe '%s' is not on or off; the light stays still on a cable", raw_breathe);
        }
      }
      char raw_nap[8] = {0};
      size_t nap_len = 0;
      if (g_nvs->get(kNamespace, kNapKey, raw_nap, sizeof(raw_nap) - 1, nap_len) && nap_len > 0 &&
          nap_len < sizeof(raw_nap)) {
        raw_nap[nap_len] = '\0';
        if (same(raw_nap, kOn) || same(raw_nap, kOff)) {
          g_nap_on = same(raw_nap, kOn);
        } else {
          log_printf(pal::kLogWarn, "CFG", "nap '%s' is not on or off; the waits stay awake", raw_nap);
        }
      }
      // **And the log threshold** (0.190.89): the word of the row of the System tab; the ring filters nothing while it is not known what
      // the person wants, and what is read here is what counts for this run (docs/30, docs/50).
      char raw_log[kLogLevelCap] = {0};
      size_t log_len = 0;
      if (g_nvs->get(kNamespace, kLogLevelKey, raw_log, sizeof(raw_log) - 1, log_len) && log_len > 0 &&
          log_len < sizeof(raw_log)) {
        raw_log[log_len] = '\0';
        pal::LogLevel at = pal::kLogDebug;
        if (log_level_from_name(raw_log, &at)) {
          snprintf(g_log_level, sizeof(g_log_level), "%s", log_level_name(at));
        } else {
          log_printf(pal::kLogWarn, "CFG", "loglevel '%s' is not debug, info, warn or error; the log keeps everything", raw_log);
        }
      }
      pal::LogLevel restored = pal::kLogDebug;
      if (log_level_from_name(g_log_level, &restored)) log_set_level(restored);
      // **And the three settings of 0.190.106 and 0.190.110, read like all the others** (0.190.111): the light of the glass, its level,
      // the button under the glass and the scan of the panel were read **inside the block of the log level**, so they only came back if the
      // `loglevel` key was in the store —which is the strange case—. With the key absent, a switch that a person had turned on came back off at
      // every boot, and that was what was not right (docs/30, docs/70).
      char raw_dim[8] = {0};
      size_t dim_len = 0;
      if (g_nvs->get(kNamespace, kDimIdleKey, raw_dim, sizeof(raw_dim) - 1, dim_len) && dim_len > 0 &&
          dim_len < sizeof(raw_dim)) {
        raw_dim[dim_len] = '\0';
        if (same(raw_dim, kOn) || same(raw_dim, kOff)) {
          g_dim_when_idle = same(raw_dim, kOn);
        } else {
          log_printf(pal::kLogWarn, "CFG", "dimidle '%s' is not on or off; the glass's light goes down when idle", raw_dim);
        }
      }
      char raw_sw[8] = {0};
      size_t sw_len = 0;
      if (g_nvs->get(kNamespace, kSoftwareButtonKey, raw_sw, sizeof(raw_sw) - 1, sw_len) && sw_len > 0 &&
          sw_len < sizeof(raw_sw)) {
        raw_sw[sw_len] = '\0';
        if (same(raw_sw, kOn) || same(raw_sw, kOff)) {
          g_software_button = same(raw_sw, kOn);
        } else {
          log_printf(pal::kLogWarn, "CFG", "swbutton '%s' is not on or off; the button under the glass stays used", raw_sw);
        }
      }
      char raw_scan[8] = {0};
      size_t scan_len = 0;
      if (g_nvs->get(kNamespace, kTouchScanKey, raw_scan, sizeof(raw_scan) - 1, scan_len) && scan_len > 0 &&
          scan_len < sizeof(raw_scan)) {
        raw_scan[scan_len] = '\0';
        if (same(raw_scan, kOn) || same(raw_scan, kOff)) {
          g_touch_adaptive = same(raw_scan, kOn);
        } else {
          log_printf(pal::kLogWarn, "CFG", "touchscan '%s' is not on or off; the scan stays adaptive", raw_scan);
        }
      }
      char raw_light[8] = {0};
      size_t light_len = 0;
      if (g_nvs->get(kNamespace, kBacklightKey, raw_light, sizeof(raw_light) - 1, light_len) && light_len > 0 &&
          light_len < sizeof(raw_light)) {
        raw_light[light_len] = '\0';
        if (same(raw_light, kOn) || same(raw_light, kOff)) {
          g_backlight = same(raw_light, kOn);
        } else {
          log_printf(pal::kLogWarn, "CFG", "backlight '%s' is not on or off; the glass stays dark", raw_light);
        }
      }
      char raw_level[8] = {0};
      size_t level_len = 0;
      if (g_nvs->get(kNamespace, kBacklightLevelKey, raw_level, sizeof(raw_level) - 1, level_len) && level_len > 0 &&
          level_len < sizeof(raw_level)) {
        raw_level[level_len] = '\0';
        const long asked = strtol(raw_level, nullptr, 10);
        if (asked > 0 && asked <= 255) {
          g_backlight_level = static_cast<uint8_t>(asked);
        } else {
          log_printf(pal::kLogWarn, "CFG", "backlightlevel '%s' is not 1 to 255; the light stays at %u", raw_level,
                     static_cast<unsigned>(g_backlight_level));
        }
      }
      // **I el gir del vidre** (0.190.281): a word that is not one of the four leaves the page where it has always been —270— and
      // ho diu, com fa la resta de gustos del vidre (docs/30, docs/50).
      char raw_rotate[8] = {0};
      size_t rotate_len = 0;
      if (g_nvs->get(kNamespace, kRotateKey, raw_rotate, sizeof(raw_rotate) - 1, rotate_len) && rotate_len > 0 &&
          rotate_len < sizeof(raw_rotate)) {
        raw_rotate[rotate_len] = '\0';
        const long asked = strtol(raw_rotate, nullptr, 10);
        if (asked == 0 || asked == 90 || asked == 180 || asked == 270) {
          g_rotation = static_cast<uint16_t>(asked);
        } else {
          log_printf(pal::kLogWarn, "CFG", "rotate '%s' is not 0, 90, 180 or 270; the page stays at %u", raw_rotate,
                     static_cast<unsigned>(g_rotation));
        }
      }
      char raw_touch[8] = {0};
      size_t touch_len = 0;
      if (g_nvs->get(kNamespace, kTouchWakeKey, raw_touch, sizeof(raw_touch) - 1, touch_len) && touch_len > 0 &&
          touch_len < sizeof(raw_touch)) {
        raw_touch[touch_len] = '\0';
        if (same(raw_touch, kOn) || same(raw_touch, kOff)) {
          g_wake_on_touch = same(raw_touch, kOn);
        } else {
          log_printf(pal::kLogWarn, "CFG", "touchwake '%s' is not on or off; the glass is not a door", raw_touch);
        }
      }
      char raw_gps[8] = {0};
      size_t gps_len = 0;
      if (g_nvs->get(kNamespace, kGpsKey, raw_gps, sizeof(raw_gps) - 1, gps_len) && gps_len > 0 &&
          gps_len < sizeof(raw_gps)) {
        raw_gps[gps_len] = '\0';
        if (same(raw_gps, kOn) || same(raw_gps, kOff)) {
          g_gps_on = same(raw_gps, kOn);
        } else {
          log_printf(pal::kLogWarn, "CFG", "gps '%s' is not on or off; the receiver stays off", raw_gps);
        }
      }
      char raw_gps_sync[8] = {0};
      size_t gps_sync_len = 0;
      if (g_nvs->get(kNamespace, kGpsSyncKey, raw_gps_sync, sizeof(raw_gps_sync) - 1, gps_sync_len) && gps_sync_len > 0 &&
          gps_sync_len < sizeof(raw_gps_sync)) {
        raw_gps_sync[gps_sync_len] = '\0';
        if (same(raw_gps_sync, kOn) || same(raw_gps_sync, kOff)) {
          g_gps_sync = same(raw_gps_sync, kOn);
        } else {
          log_printf(pal::kLogWarn, "CFG", "gpssync '%s' is not on or off; the sky does not set the clock", raw_gps_sync);
        }
      }
      char raw_on[8] = {0};
      size_t on_len = 0;
      if (g_nvs->get(kNamespace, kLockOnKey, raw_on, sizeof(raw_on) - 1, on_len) && on_len > 0 &&
          on_len < sizeof(raw_on)) {
        raw_on[on_len] = '\0';
        if (same(raw_on, kOn) || same(raw_on, kOff)) {
          g_lock_on = same(raw_on, kOn);
        } else {
          log_printf(pal::kLogWarn, "CFG", "lock '%s' is not on or off; the screen is not locked", raw_on);
        }
      }
      char raw_after[8] = {0};
      size_t after_len = 0;
      if (g_nvs->get(kNamespace, kLockAfterKey, raw_after, sizeof(raw_after) - 1, after_len) && after_len > 0 &&
          after_len < sizeof(raw_after)) {
        raw_after[after_len] = '\0';
        const int minutes = atoi(raw_after);
        if (minutes == 5 || minutes == 10 || minutes == 15) {
          g_lock_after = static_cast<uint8_t>(minutes);
        } else {
          log_printf(pal::kLogWarn, "CFG", "lock after '%s' is not 5, 10 or 15 minutes; %u stays", raw_after,
                     static_cast<unsigned>(g_lock_after));
        }
      }
      // **And when the camera sensor falls asleep** (1.1.1, docs/47), in the same shape: a number that is not one of the five
      // queda on era i ho diu.
      char raw_camera[8] = {0};
      size_t camera_len = 0;
      if (g_nvs->get(kNamespace, kCameraIdleKey, raw_camera, sizeof(raw_camera) - 1, camera_len) && camera_len > 0 &&
          camera_len < sizeof(raw_camera)) {
        raw_camera[camera_len] = '\0';
        const int seconds = atoi(raw_camera);
        bool known = false;
        for (uint32_t i = 0; i < sizeof(kCameraIdleSeconds) / sizeof(kCameraIdleSeconds[0]); ++i) {
          if (seconds == kCameraIdleSeconds[i]) known = true;
        }
        if (known) {
          g_camera_idle = static_cast<uint16_t>(seconds);
        } else {
          log_printf(pal::kLogWarn, "CFG", "camera idle '%s' is not 0, 30, 60, 120 or 300 seconds; %u stays", raw_camera,
                     static_cast<unsigned>(g_camera_idle));
        }
      }
    }
  }
  // **And how much stillness the person wants before sleep** (0.190.9), in the same shape as the lock's minutes: a number that is not
  // one of the three stays where it was and says so (docs/30, docs/60).
  {
    char raw_idle[8] = {0};
    size_t idle_len = 0;
    if (g_nvs != nullptr &&
        g_nvs->get(kNamespace, kIdleKey, raw_idle, sizeof(raw_idle) - 1, idle_len) && idle_len > 0 &&
        idle_len < sizeof(raw_idle)) {
      raw_idle[idle_len] = '\0';
      const int seconds = atoi(raw_idle);
      if (seconds == 300 || seconds == 600 || seconds == 900) {
        g_idle_seconds = static_cast<uint16_t>(seconds);
      } else {
        log_printf(pal::kLogWarn, "CFG", "idle '%s' is not 5, 10 or 15 minutes; %u s stays", raw_idle,
                   static_cast<unsigned>(g_idle_seconds));
      }
    }
  }
  // **The permitted speeds, read before applying anything**: the mask is what the governor may use, so it has to be in
  // `power` before the first paint of the boot asks for the top step (0.189.107, docs/50, docs/60).
  power::set_allowed_steps(kFreqAll);
  {
    char raw_freq[kFreqCap] = {0};
    size_t freq_len = 0;
    if (g_nvs != nullptr) {
      meter::Scope scope(meter::kKvGet);
      if (g_nvs->get(kNamespace, kFreqKey, raw_freq, sizeof(raw_freq) - 1, freq_len) && freq_len > 0 &&
          freq_len < sizeof(raw_freq)) {
        raw_freq[freq_len] = '\0';
        uint8_t mask = 0;
        if (parse_freq(raw_freq, mask)) {
          power::set_allowed_steps(mask);
        } else {
          log_printf(pal::kLogWarn, "CFG", "freq '%s' is not a list of 80, 160 and 240; the board may use all three",
                     raw_freq);
        }
      }
    }
  }
  apply();
  // **And whether the launcher sorts the apps by usage** (0.189.13): a word that is neither `on` nor `off` leaves the switch
  // where it was —off— and says so, like the calendar does with a week that is not a week (docs/30, docs/40).
  char raw_sort[kNameCap] = {0};
  size_t sort_len = 0;
  if (g_nvs != nullptr) {
    meter::Scope scope(meter::kKvGet);
    if (g_nvs->get(kNamespace, kSortKey, raw_sort, sizeof(raw_sort) - 1, sort_len) && sort_len > 0 &&
        sort_len < sizeof(raw_sort)) {
      raw_sort[sort_len] = '\0';
      if (same(raw_sort, kOn) || same(raw_sort, kOff)) {
        g_sort_by_usage = same(raw_sort, kOn);
      } else {
        log_printf(pal::kLogWarn, "CFG", "sort '%s' is not on or off; the launcher keeps the door's order", raw_sort);
      }
    }
  }
  char freq_words[kFreqCap] = {0};
  freq_text(freq_words, sizeof(freq_words), freq_mask());
  // **Three lines and not one, and the third time it is split** (0.189.150 and 0.190.32): the summary grew past the hundred
  // and ninety-two bytes of a line of the registry twice, so the tail was written and not seen. The first line is
  // **the disk and the calendar**, the second **the policy of the processor and of the page**, and the third **the apps a
  // person has chosen**, which is the System tab read aloud. **And the reason for the third one**: a store with a long
  // name —`littlefs` instead of `sd`— goes past the hundred and ninety-two bytes again and `cpu allows 80,160,240` came out as
  // `cpu allows 80,16…` al log del 19/11 (docs/30, docs/45).
  // **And the log threshold, which decides how many of these lines are seen** (0.190.89): a line that says the level is written
  // after the filter is already set, or the summary of the boot would be the first thing the filter hides (docs/30, docs/50).
  log_printf(pal::kLogInfo, "CFG", "the camera sleeps after %u s of quiet", static_cast<unsigned>(g_camera_idle));
  log_printf(pal::kLogInfo, "CFG", "/cfg on %s (asked for %s), keyboard %s, log %s, boot %s, tz %+03d:%02d, dst %s, week %s",
             (g_unit[0] != '\0') ? g_unit : "nowhere", g_preference, g_keyboard, g_log_level, g_boot, g_tz_minutes / 60,
             (g_tz_minutes < 0 ? -g_tz_minutes : g_tz_minutes) % 60, g_dst ? kOn : kOff,
             (g_week_start == 7) ? kSunday : kMonday);
  // **And the speed of the CPU, which was said by halves** (0.190.86): the line said which steps are allowed and nothing about
  // the two things that decide what the board actually does —whether the scaling is on, and which step a person chose—, so
  // that a board with the scale off and the CPU going up to 240 was exactly the case that could not be seen from this line (and the
  // `cpu allows` came out without the space, which is the sign that the line was already short) (docs/50, docs/60).
  log_printf(pal::kLogInfo, "CFG",
             "the page: turn %u, sort apps by usage %s, cursor delay %d ms, cpu %s (allows %s, speed %u), nap %s",
             static_cast<unsigned>(luabind::turn_budget()), g_sort_by_usage ? kOn : kOff,
             static_cast<int>(luabind::caret_blink_ms()), power::cpu_auto() ? kOn : kOff, freq_words,
             static_cast<unsigned>(power::resting_cpu_mhz()), g_nap_on ? kOn : kOff);
  // **And the hardware settings, which are also read at boot** (0.190.111): the glass's light, the button under it and the scans of
  // the panel; one line that says what has come back, so that a switch that does not survive a restart is seen in one line and not in three screens
  // (docs/30, docs/70).
  log_printf(pal::kLogInfo, "CFG",
             "the glass: backlight %s at %u, out when idle %s, button under it %s, adaptive scan %s, wake on touch %s, "
             "turned %u",
             g_backlight ? kOn : kOff, static_cast<unsigned>(g_backlight_level), g_dim_when_idle ? kOn : kOff,
             g_software_button ? kOn : kOff, g_touch_adaptive ? kOn : kOff, g_wake_on_touch ? kOn : kOff,
             static_cast<unsigned>(g_rotation));
  log_printf(pal::kLogInfo, "CFG", "and on a cable the glass breathes %s and the picture of the charge is %s",
             g_breathe_on ? kOn : kOff, g_announce_charge ? kOn : kOff);
  // **And the console as a door of the nap, and only of the nap** (0.190.147, 0.190.152, the owner: *«the UART does have to wake the
  // lightSleep, otherwise the shell cannot be used over serial (it eats characters) but not DeepSleep»*): the switch is said with the two
  // halves of its meaning in one line, because a person has to see at a glance that deep sleep does not depend on it at all (docs/30, docs/50).
  log_printf(pal::kLogInfo, "CFG", "the console wakes a nap and never a deep sleep: %s", g_uart_wake ? kOn : kOff);
  // **And whether the time of the sky commands** (0.192.63): one line and that is it, because it is a decision taken once and that afterwards nobody
  // recorda haver pres (docs/30, docs/60).
  log_printf(pal::kLogInfo, "CFG", "the clock is set from the sky: %s", g_gps_sync ? kOn : kOff);
  // **I el receptor** (1.0.12): the switch a person left in the GPS app, which is what makes the sky turn on with the board and not
  // with the page (docs/30, docs/50).
  log_printf(pal::kLogInfo, "CFG", "the gps receiver answers at the start: %s", g_gps_on ? kOn : kOff);
  log_printf(pal::kLogInfo, "CFG", "the apps a person chose: home %s, settings %s, lock %s; the lock is %s and waits %u min",
             (g_home[0] != '\0') ? g_home : "none", (g_settings[0] != '\0') ? g_settings : "none",
             (g_lock[0] != '\0') ? g_lock : "none", g_lock_on ? kOn : kOff, static_cast<unsigned>(g_lock_after));

  // **And that the store has answered, said on the very first line of all** (0.190.115, the owner: *«And where do you say the NVS is read at boot?»*). The
  // twenty-five reads of this `boot` are **silent** —one line per key would be twenty-five lines saying that all is well—, so what
  // was missing was **one** line saying that the store has been read and how much was in it: the number of keys in its space is what a person
  // compares with what they think they saved, and `0` means that the store answers but is empty (a new board) or that it does not answer (docs/30, docs/70).
  //
  // **And it is a mark**: a log level must not be able to hide this one, because it is the answer to «where is the NVS read» (docs/70, docs/75).
  uint32_t kept = 0;
  if (g_nvs != nullptr) {
    const char* key = nullptr;
    bool first = true;
    while (g_nvs->next(kNamespace, key, first)) ++kept;
  }
  log_markf("NVS", "the store was read at the boot: %u setting(s) in '%s', and /cfg is on %s", static_cast<unsigned>(kept),
            kNamespace, (g_unit[0] != '\0') ? g_unit : "nowhere");
}

// **And the keyboard opens when the glass is already there, and not before** (0.191.1, the owner: *«abort() was called at PC 0x420c49d7 … could not allocate LUT»*):
// this was the half of `cfg::boot` that switches the radio on if the person left it on, and its place was **before the first page**
// —an app that writes with it must not ask for it every time— but not before the **panel**: NimBLE keeps almost thirty kilobytes of
// internal memory in a handful of blocks (`the radio is up … 29544 B spent`), and the panel of this board asks for **a single one of 64 KiB**
// for its conversion table (`epd_init(…, EPD_LUT_64K)` → `heap_caps_malloc(64 KiB, MALLOC_CAP_INTERNAL)`). With the radio up
// there are a hundred and forty kilobytes free **in pieces** and the biggest block does not reach sixty-four: the table cannot be made and epdiy
// calls `abort()`. **What is paid with this order is nothing**: the glass does not read the radio for anything and the first thing that wants it is an app,
// which comes much later (docs/50, docs/75).
//
// **And the lesson is for anything big**: what asks for a contiguous block is done before what leaves a heap of small blocks, and what is
// big and contiguous in this house is the panel's table.
void start_the_radio() {
  // **A board without glass does not offer itself as a keyboard or as a mouse** (0.200.12, the owner: *«on the boards without a screen do not emit keyboard or
  // mouse per defecte»*): the keyboard of this system is a band of keys on the glass and the mouse is the finger that drags on it, so
  // a board without a page has nothing to write and nothing to point at and offering itself as a keyboard would be offering something it cannot do. **What
  // is not done is switching it on by itself**: `bt dev on` still switches it on if a person asks for it, and the setting `cfg bt on` still opens the
  // one this board can give —the battery, the console and the beacon— (docs/30, docs/50).
  bool offered = false;
#if LUNOK_GLASS
  if (g_bt_on && !bt::is_on()) {
    offered = bt::start(nullptr);
    if (!offered) g_bt_on = false;
  } else if (g_bt_on) {
    offered = true;
  }
#else
  (void)offered;
#endif
  // **And what this board can offer, open by default** (0.200.10, the owner: *«I want all the bt dev functions to be available
  // per defecte»*): the level of the battery and the console are two services of that same device that until today a person had to open
  // with `bt dev battery on` and `bt dev console on`, and a function that has to be discovered does not exist. They open here, after the glass, and
  // `bt dev ... off` closes them for the rest of the session. **They do not ask for the keyboard**: each one lifts the radio by itself (docs/30, docs/50).
  //
  // **The console is the system's shell and it is not open to anyone passing by**: the characteristic asks for an encrypted link (`WRITE_ENC`), so
  // only a device that has paired with this board gets in; the log says so when it cannot be opened (docs/50).
  if (g_bt_on) {
    if (!bt::battery_on_now() && !bt::battery_on()) {
      log_printf(pal::kLogWarn, "BT", "the battery service did not open at boot");
    }
    if (!bt::console_on_now() && !bt::console_on()) {
      log_printf(pal::kLogWarn, "BT", "the console did not open at boot");
    }
    // **And the beacon, when it must not take the turn from anybody** (0.200.11, 0.200.12): where there is a keyboard the radio has to know how to carry two
    // announcements at once —the BLE 5 sets of the S3—, and where there is no keyboard there is no turn to take, so a board without
    // a page that announces itself as a beacon is exactly what this board can do well. The identity is this board's —half
    // the house and half its address— and `bt dev beacon off` stops it (docs/50).
    if ((bt::beacon_can_live_with_the_keyboard() || !offered) && !bt::beacon_on() && !bt::beacon_from_the_board()) {
      log_printf(pal::kLogWarn, "BT", "the beacon did not open at boot");
    }
  }
  // **And the keyboard this board bound itself to, back again** (0.190.191, the owner: *«Reconnecting seems fine to me»*): the bonds are in
  // the radio's store, so what was needed was to ask it at boot instead of waiting for a person to do it again.
  // It throws the link and does not wait —the boot must not cost half a second of prompt— and if the keyboard is not there, nothing happens: the `bt scan` is there
  // for when another one is wanted (docs/50).
  //
  // **And only if this board has ever paired something** (0.190.203): asking it of the radio's store wants the stack
  // up, and switching it on on a virgin board just to hear that there is nothing is paid with what a radio that is on costs —and, the first
  // time, with a whole calibration of the PHY—. `host_remembers` is one byte in the NVS and does not open the stack; what does is the
  // `bt host reconnect` of the prompt, which goes over this line because there a person has asked for it (docs/50, docs/60).
  // **And with the panel's firewall closed nothing is asked** (1.0.16): a boot with the Bluetooth key off must not make
  // the radio say no; the key commands and what has not been opened is not tried (docs/30, docs/50).
  if (bt_on() && bt::can_host() && bt::host_remembers()) bt::host_reconnect();
}

const char* unit() { return g_unit; }

// **The slice of a turn: read in the module that counts it and written here** (0.174.7). The door answers the number in
// force —the block ceiling of what was asked— and not the one that was typed, so what `cfg turn` prints is what the hook
// compares with (docs/20, docs/75).
uint32_t turn_instructions() { return luabind::turn_budget(); }

// **The interpreter's ceiling, and what commands when nobody has said anything** (0.192.94): the share is the half of what the board answers, and the
// number a person has chosen cannot be more than what the chip has —a ceiling above what there is is not a ceiling, it is a promise—.
// A board that says none (the ATOM, without PSRAM) has no half and what commands is the interpreter's default, which is `shell`'s business.
uint32_t interpreter_mem_kb() { return g_interpreter_mem_kb; }

uint32_t interpreter_mem_default_kb(uint32_t board_kb) { return board_kb / 2; }

// **The launcher's switch** (0.189.13): off until the store says `on`, and it is a word and not a bit for the same reason
// the calendar's is —a person reads the store with `nvs` (docs/30, docs/70).
bool sort_by_usage() { return g_sort_by_usage; }

// **I el son sol** (0.190.5): the value of the page is the policy's (`power`), so writing it here turns the board's rule off in the same
// moment a person moves the switch instead of on the next boot (docs/60).
bool sleep_on() { return g_sleep_on; }

// **And the finger** (0.190.16): the value is the setting the system keeps, and the boot pushes it to the hardware because the board is built before
// the settings are read (docs/30, docs/50). **A board that cannot feel it does not refuse it** (0.190.17, the owner: *«on koala, atom and matri[x]
// the parameter is simply ignored»*): it saves it and does nothing with it, which is what a person asks for when they touch it on a board without a touch panel.
bool wake_on_touch() { return g_wake_on_touch; }

bool set_wake_on_touch(bool on) {
  g_wake_on_touch = on;
  (void)power::set_wake_on_touch(on);
  return remember_wake_on_touch();
}

// **I la becaina** (0.190.63): the value of the page is the policy's (`power`), like the sleep's, so moving the switch changes what the
// board does in the same moment and not on the next boot (docs/30, docs/60).
bool nap_on() { return g_nap_on; }

// **The three radios of the phone are switched by the panel of Android** (27/12/2026, the owner: *«revisa si wifi, bluetooth i
// gps estan permesos al inici de la versió android-device. Han d'estar en "on" (permetre) ja que android disposa del seu
// panell desplegable superior propi amb els seus killswich de les radios i gps. Sería confús usar ambdós alhora»*): the
// phone has a panel of its own with the switches of the three, so on that board the system answers «on» always and the
// word a page saved is not read —two panels over one radio is a person closing it in the one of the phone and finding
// «no app may use the radio» said by a switch of this system they cannot see— (docs/30, docs/50, docs/86).
bool the_radios_are_the_phones() {
  const char* id = hal::platform().id();
  return id != nullptr && strcmp(id, "android-device") == 0;
}

// **And the keyboard, which rules over sleep while it is alive** (0.190.180): the switch does the real thing and not just a word, because the row of
// Settings has to be able to turn the radio on and not wait for the next boot (docs/30, docs/50).
bool bt_on() { return the_radios_are_the_phones() || g_bt_on; }

uint8_t bt_volume() { return g_bt_volume; }

// **What is saved is what the driver has taken**: the percentage is checked by the driver —100 is the most it sends—, so a
// number that is not of this world is not left saved as if it were (docs/30, docs/50).
bool set_bt_volume(uint8_t percent) {
  if (percent > 100) return false;
  g_bt_volume = percent;
  return remember_bt_volume();
}

// **The switch of the wifi radio** (0.190.221): what is saved, and nothing more; the one that switches it on is `set_wifi_on`, which is what the prompt
// and the card call (docs/30, docs/50).
bool wifi_on() { return the_radios_are_the_phones() || g_wifi_on; }

// **The colour switch** (0.190.226): there is no radio to switch on and no device to ask, so what it does is save the word
// and that is it; the one that reads it is the console's filter (docs/30, docs/50).
bool ansi_on() { return g_ansi; }

// **Whether the colour has been chosen by a person or is to be decided by the terminal** (0.200.14): `cfg/ansi` is only there when somebody has written `ansi on` or
// `ansi off`, so what is not there is asked of the probe and is not guessed (docs/30, docs/50).
bool ansi_chosen() { return g_ansi_chosen; }

bool set_ansi(bool on) {
  g_ansi = on;
  (void)remember_ansi();
  return g_ansi == on;
}

bool set_wifi_on(bool on) {
  // **On the phone the switch is Android's** (27/12/2026): the system does not turn a radio off and does not write a word
  // it will not read —the saved setting is ignored, and what is answered is what there is, which is on— (docs/30, docs/86).
  if (the_radios_are_the_phones()) {
    if (!on) log_printf(pal::kLogInfo, "CFG", "the wifi of the phone is switched in the panel of Android, and it stays on");
    return true;
  }
  const bool was = g_wifi_on;
  g_wifi_on = on;
  if (on && !was) {
    // **If the radio does not start, the switch does not stay on**: a saved word that is not true on the board is worse than a
    // switch that goes back and a line in the log (0.190.183, docs/30).
    if (!net::radio_on()) {
      g_wifi_on = false;
      log_printf(pal::kLogWarn, "CFG", "the wifi radio did not come up, and the switch stays off");
    }
  } else if (!on && was) {
    (void)net::radio_off();
  }
  (void)remember_wifi_on();
  return g_wifi_on == on;
}

// **And the console, which is a hardware door like the glass one** (0.190.147): the value of the page is the board's, so moving the switch
// changes what the next nap does and not the next boot (docs/30, docs/60).
bool uart_wake() { return g_uart_wake; }

bool set_uart_wake(bool on) {
  g_uart_wake = on;
  (void)power::set_wake_from_uart(on);
  // **And the price of closing this door, said when it closes** (0.190.152): the console is the only way to talk to a board without
  // a keyboard, and a chip that sleeps in pieces without listening to it eats what a person writes. It is not prevented —whoever has the board on a
  // shelf wants to save the current of a cable that makes noise— but it is not done in silence (docs/30, docs/50).
  if (!on) {
    log_printf(pal::kLogWarn, "CFG",
               "the console will not wake a nap: what is typed while the chip naps can be lost");
  }
  return remember_uart_wake();
}

bool set_nap_on(bool on) {
  g_nap_on = on;
  (void)power::set_nap_on(on);
  return remember_nap_on();
}

// **Bluetooth is switched on and off right here**: `bt::start` opens the radio and says its price in the log, and a board that does not have it only
// saves the switch, which is what keeps the setting from being refused on a board that does not know it (docs/30, docs/50).
//
// **And on this side Bluetooth is the sound source** (0.200.75): the same switch, the same setting and the same silent restart when
// it does not fit, but what comes on is the Bluedroid stack with A2DP and not the NimBLE keyboard —which is not in this build—. Without that, the
// switch of this board's settings would switch nothing on and the restart for lack of memory would have nobody to give the second
// oportunitat (docs/30, docs/50, docs/75).
bool set_bt_on(bool on) {
  if (the_radios_are_the_phones()) {
    if (!on) log_printf(pal::kLogInfo, "CFG", "the bluetooth of the phone is switched in the panel of Android, and it stays on");
    return true;
  }
  const bool was = g_bt_on;
  const bool the_source = a2dp::is_the_bluetooth_radio();
  g_bt_on = on;
  if (on && !was) {
    const bool started = the_source ? a2dp::start(nullptr) : bt::start(nullptr);
    if (!started) g_bt_on = false;
  } else if (!on && was) {
    if (the_source) {
      a2dp::stop();
    } else {
      bt::stop();
    }
  }
  return remember_bt_on();
}

// **El llindar del registre** (0.190.89): the word of the row is the word of the ring, and the ring is told in the same line, or the
// page would show a level the log does not obey until the next boot (docs/30, docs/50).
// **The light that goes out when nobody is looking** (0.190.118): true means that the glass light goes down a minute after the last finger, key or byte
// of console, and that the first touch turns it back on without clicking anything (docs/30, docs/50).
bool dim_when_idle() { return g_dim_when_idle; }

// **A cable that is seen from afar** (0.190.162): the switch of the Battery tab, and what commands the breath of the glass while the charger says that
// there is current to the cell. The value is this run's: moving the switch changes what happens this afternoon and not the next boot (docs/30).
bool breathe_while_charging() { return g_breathe_on; }

bool set_breathe_while_charging(bool on) {
  g_breathe_on = on;
  return remember_breathe();
}

// **And the cable notice, which is a picture and not a light** (0.190.165): true means that the board shows the image of the cable when the charger
// says that the cell has started to take current —once per cable, not on every turn— and the value is this run's (docs/30, docs/50).
bool announce_charge() { return g_announce_charge; }

bool set_announce_charge(bool on) {
  g_announce_charge = on;
  return remember_announce_charge();
}

bool set_dim_when_idle(bool on) {
  g_dim_when_idle = on;
  return remember_dim_idle();
}

// **The button under the glass** (0.190.110): true means that the system uses the panel's zone as one more key, and false that it leaves it
// to the page like any piece of glass (docs/30, docs/50).
bool software_button() { return g_software_button; }

bool set_software_button(bool on) {
  g_software_button = on;
  return remember_software_button();
}

// **The panel's mode** (0.190.107): true means that the glass lowers the sweeps when nobody is there and raises them when there is a finger;
// false means that it stays at maximum while the board is awake (docs/30, docs/50).
bool touch_adaptive() { return g_touch_adaptive; }

bool set_touch_adaptive(bool on) {
  g_touch_adaptive = on;
  return remember_touch_adaptive();
}

// **The light of the screen** (0.190.106): the switch and the level, kept together and answered as what stands (docs/30, docs/50).
bool backlight() { return g_backlight; }

bool set_backlight(bool on) {
  g_backlight = on;
  return remember_backlight();
}

uint8_t backlight_level() { return g_backlight_level; }

bool set_backlight_level(uint8_t level) {
  if (level == 0) level = 1;  // a light switched on at zero is a light that is off, and that is why the switch is there
  g_backlight_level = level;
  return remember_backlight();
}

const char* log_level() { return g_log_level; }

bool set_log_level(const char* word) {
  pal::LogLevel at = pal::kLogDebug;
  if (!log_level_from_name(word, &at)) return false;
  snprintf(g_log_level, sizeof(g_log_level), "%s", log_level_name(at));
  // **The line of the change is always seen** (0.190.111): the level that was just chosen decides what is written from here on, so the line
  // that says the change is written with **the most permissive of the two levels** —the old and the new— and right after the new one is applied. This way `loglevel warn`
  // leaves its own line written and `loglevel debug` does too, which is what a person expects from an order that talks about the log
  // (docs/30, docs/50).
  const pal::LogLevel was = kernel::log_level();
  log_set_level((was < at) ? was : at);
  const bool kept = remember_log_level();
  log_set_level(at);
  return kept;
}

bool set_sleep_on(bool on) {
  g_sleep_on = on;
  power::set_idle_sleep_allowed(on);
  return remember_sleep_on();
}

uint16_t rotation() { return g_rotation; }

bool set_rotation(uint16_t degrees) {
  if (degrees != 0 && degrees != 90 && degrees != 180 && degrees != 270) return false;
  g_rotation = degrees;
  (void)remember_rotation();
  return g_rotation == degrees;
}

bool set_sort_by_usage(bool on) {
  g_sort_by_usage = on;
  return remember_sort();
}

// **The six words a switch takes** (0.189.13): the person writes the one their head reaches for and the store keeps the
// two the prompt prints, so `cfg sort yes` and `cfg sort on` end in the same line of the key-value store (docs/30).
bool parse_switch(const char* text, bool& on) {
  if (text == nullptr) return false;
  if (same(text, "on") || same(text, "true") || same(text, "yes")) {
    on = true;
    return true;
  }
  if (same(text, "off") || same(text, "false") || same(text, "no")) {
    on = false;
    return true;
  }
  return false;
}

uint32_t turn_default() { return luabind::turn_budget_default(); }

bool parse_turn(const char* text, uint32_t& instructions) {
  if (text == nullptr || text[0] == '\0') return false;
  // **Digits and nothing else**: a slice is a count of instructions, so a sign, a space or a unit is not one.
  uint32_t value = 0;
  for (const char* c = text; *c != '\0'; ++c) {
    if (*c < '0' || *c > '9') return false;
    value = value * 10u + static_cast<uint32_t>(*c - '0');
    if (value > luabind::turn_budget_max()) return false;
  }
  if (value < luabind::turn_budget_min() || value > luabind::turn_budget_max()) return false;
  instructions = value;
  return true;
}

bool set_turn_instructions(uint32_t instructions) {
  if (!luabind::set_turn_budget(instructions)) return false;
  return remember_turn();
}

// **`cfg mem [<kb>|auto]`, and the number has to be one that can be kept** (0.192.94): `auto` —or `0`— is half of what the board gives, a number is
// kilobytes and has to fit in what the board has, and below sixty-four kilobytes not even the interpreter with its libraries fits, so
// it is not a ceiling but a way of not being able to start any app (docs/20, docs/75).
const uint32_t kInterpreterMemMinKb = 64;

bool parse_interpreter_mem(const char* text, uint32_t& kb, uint32_t board_kb) {
  kb = 0;
  if (text == nullptr || text[0] == '\0') return false;
  if (same(text, "auto") || same(text, "0")) return true;
  uint32_t value = 0;
  for (const char* c = text; *c != '\0'; ++c) {
    if (*c < '0' || *c > '9') return false;
    value = value * 10u + static_cast<uint32_t>(*c - '0');
    if (value > 65535u) return false;
  }
  if (value < kInterpreterMemMinKb) return false;
  if (board_kb > 0 && value > board_kb) return false;
  kb = value;
  return true;
}

bool set_interpreter_mem(uint32_t kb) {
  g_interpreter_mem_kb = kb;
  return remember_interpreter_mem();
}

const char* settings_app() { return g_settings; }

const char* settings_default() { return "settings"; }

bool set_settings_app(const char* id) {
  if (id == nullptr || id[0] == '\0' || same(id, "none")) {
    g_settings[0] = '\0';
    return remember_settings();
  }
  if (strlen(id) >= sizeof(g_settings)) return false;
  snprintf(g_settings, sizeof(g_settings), "%s", id);
  return remember_settings();
}

const char* lock_app() { return g_lock; }

const char* lock_default() { return "device_lock"; }

bool set_lock_app(const char* id) {
  if (id == nullptr || id[0] == '\0' || same(id, "none")) {
    g_lock[0] = '\0';
    return remember_lock();
  }
  if (strlen(id) >= sizeof(g_lock)) return false;
  snprintf(g_lock, sizeof(g_lock), "%s", id);
  return remember_lock();
}

bool lock_on() { return g_lock_on; }

bool gps_sync() { return g_gps_sync; }

bool set_gps_sync(bool on) {
  g_gps_sync = on;
  return remember_gps_sync();
}

// **El commutador del receptor del cel** (1.0.12): the word and the module, and the word stays even when the module does not answer
// on the spot —the watchdog of `gps` keeps trying with a longer wait each time, so a receiver that takes long to answer must not
// make the person press the button again (docs/30, docs/50).
bool gps_on() { return the_radios_are_the_phones() || g_gps_on; }

bool set_gps_on(bool on) {
  if (the_radios_are_the_phones()) {
    if (!on) log_printf(pal::kLogInfo, "CFG", "the gps of the phone is switched in the panel of Android, and it stays on");
    return true;
  }
  const bool was = g_gps_on;
  g_gps_on = on;
  if (on && !was) {
    if (!gps::available()) {
      log_printf(pal::kLogInfo, "CFG", "this board has no receiver, and the switch is kept all the same");
    } else if (!gps::turn_on()) {
      log_printf(pal::kLogWarn, "CFG", "the gps receiver did not answer, and the system keeps trying");
    }
  } else if (!on && was) {
    (void)gps::turn_off();
  }
  (void)remember_gps_on();
  return g_gps_on == on;
}

bool set_lock_on(bool on) {
  g_lock_on = on;
  return remember_lock_on();
}

uint8_t lock_after_minutes() { return g_lock_after; }

bool set_lock_after_minutes(uint8_t minutes) {
  // **Five, ten or fifteen and nothing else**: the list of the page is these three, and a number that is not one of them would be a
  // setting the page cannot show and a person cannot change back (docs/30, docs/60).
  if (minutes != 5 && minutes != 10 && minutes != 15) return false;
  g_lock_after = minutes;
  return remember_lock_after();
}

// **How much stillness before the deep sleep** (0.190.9): the three times of the page and nothing else, which is the same rule the
// minutes of the lock follow —a setting a page cannot show is a setting a person cannot undo (docs/30, docs/60).
uint16_t idle_seconds() { return g_idle_seconds; }

uint16_t idle_default() { return kIdleDefault; }

int64_t idle_quiet_ms() { return static_cast<int64_t>(g_idle_seconds) * 1000; }

bool set_idle_seconds(uint16_t seconds) {
  if (seconds != kIdleSeconds[0] && seconds != kIdleSeconds[1] && seconds != kIdleSeconds[2]) return false;
  g_idle_seconds = seconds;
  return remember_idle();
}

// **The sleep of the camera sensor** (1.1.1, docs/47): zero means that it does not fall asleep and the rest are seconds. It is a preference of the
// board and not of the app, because the one that pays for it is the cell (docs/75).
uint16_t camera_idle_seconds() { return g_camera_idle; }

bool set_camera_idle_seconds(uint16_t seconds) {
  bool known = false;
  for (uint32_t i = 0; i < sizeof(kCameraIdleSeconds) / sizeof(kCameraIdleSeconds[0]); ++i) {
    if (seconds == kCameraIdleSeconds[i]) known = true;
  }
  if (!known) return false;
  g_camera_idle = seconds;
  const bool kept = remember_camera_idle();
  // **And the kernel learns about it at once**: the job that puts the sensor to sleep reads this number on every turn, so what
  // is not done here is waiting for a restart for it to take effect (docs/47).
  camera::set_idle_ms(static_cast<uint32_t>(g_camera_idle) * 1000);
  return kept;
}

uint32_t freq_step_of(uint8_t bit) {
  switch (bit) {
    case 0x01: return power::kIdleMhz;
    case 0x02: return power::kRestingMhz;
    case 0x04: return power::kBusyMhz;
    default: return 0;
  }
}

uint8_t freq_mask() { return power::allowed_steps(); }

bool freq_allowed(uint32_t mhz) {
  const uint8_t mask = freq_mask();
  for (uint8_t bit = 0x01; bit <= 0x04; bit = static_cast<uint8_t>(bit << 1)) {
    if ((mask & bit) != 0 && freq_step_of(bit) == mhz) return true;
  }
  return false;
}

bool set_freq_allowed(uint32_t mhz, bool on) {
  // **The middle step is no longer a setting** (0.190.175, the owner: *«the middle toggle, out»*): the chip's power management moves the processor
  // between a floor and a ceiling and it decides the frequencies in between, so 160 cannot be forbidden or allowed —a mask with it would
  // be a promise this system cannot keep—. The two that are a setting are 80 and 240, which are the floor and the ceiling (docs/50, docs/60).
  if (mhz == power::kRestingMhz) return false;
  uint8_t bit = 0;
  for (uint8_t candidate = 0x01; candidate <= 0x04; candidate = static_cast<uint8_t>(candidate << 1)) {
    if (freq_step_of(candidate) == mhz) bit = candidate;
  }
  if (bit == 0) return false;
  const uint8_t wanted = on ? static_cast<uint8_t>(freq_mask() | bit) : static_cast<uint8_t>(freq_mask() & ~bit);
  // **L'última no se'n pot anar**: a mask with no bit is a processor with no speed, and a governor that cannot choose is a
  // board that does not come back from the answer (docs/50).
  if (wanted == 0) return false;
  power::set_allowed_steps(wanted);
  return remember_freq();
}

bool freq_text(char* out, size_t cap, uint8_t mask) {
  if (out == nullptr || cap < 4) return false;
  out[0] = '\0';
  size_t used = 0;
  for (uint8_t bit = 0x01; bit <= 0x04; bit = static_cast<uint8_t>(bit << 1)) {
    if ((mask & bit) == 0) continue;
    char one[8] = {0};
    snprintf(one, sizeof(one), "%s%u", (used == 0) ? "" : ",", static_cast<unsigned>(freq_step_of(bit)));
    const size_t more = strlen(one);
    if (used + more + 1 > cap) return false;
    memcpy(out + used, one, more + 1);
    used += more;
  }
  return used > 0;
}

bool parse_freq(const char* text, uint8_t& mask) {
  if (text == nullptr || text[0] == '\0') return false;
  if (same(text, "all") || same(text, "auto")) {
    mask = kFreqAll;
    return true;
  }
  uint8_t found = 0;
  const char* at = text;
  while (*at != '\0') {
    while (*at == ',' || *at == ' ' || *at == ';') ++at;
    if (*at == '\0') break;
    // **A step is 80, 160 or 240 and nothing else**: the three numbers of the chip, so a typo is refused here and not
    // discovered by a governor that has no step to go to (docs/50).
    uint32_t value = 0;
    int digits = 0;
    while (*at >= '0' && *at <= '9') {
      value = value * 10u + static_cast<uint32_t>(*at - '0');
      ++at;
      ++digits;
    }
    if (digits == 0) return false;
    bool known = false;
    for (uint8_t bit = 0x01; bit <= 0x04; bit = static_cast<uint8_t>(bit << 1)) {
      if (freq_step_of(bit) != value) continue;
      found = static_cast<uint8_t>(found | bit);
      known = true;
    }
    if (!known) return false;
  }
  if (found == 0) return false;
  mask = found;
  return true;
}

// **The cursor blink, which is a preference and not a constant** (0.189.34): the number lives in `luabind`, which
// owns the clock of the caret, and this door keeps what the person chose and puts it there at the boot — the same shape the
// slice of a turn has, and for the same reason: an app cannot change the cursor of every other page (docs/30, docs/90).
int32_t cursor_delay() { return static_cast<int32_t>(luabind::caret_blink_ms()); }

int32_t cursor_delay_default() { return static_cast<int32_t>(luabind::caret_blink_default_ms()); }

bool parse_cursor_delay(const char* text, int32_t& delay) {
  if (text == nullptr || text[0] == '\0') return false;
  // **Digits and nothing else**: a blink is a count of milliseconds, so a sign, a space, a unit or a `ms` is not one.
  int32_t value = 0;
  for (const char* c = text; *c != '\0'; ++c) {
    if (*c < '0' || *c > '9') return false;
    value = value * 10 + static_cast<int32_t>(*c - '0');
    if (value > static_cast<int32_t>(luabind::caret_blink_max_ms())) return false;
  }
  if (value < static_cast<int32_t>(luabind::caret_blink_min_ms()) ||
      value > static_cast<int32_t>(luabind::caret_blink_max_ms())) {
    return false;
  }
  delay = value;
  return true;
}

bool set_cursor_delay(int32_t delay) {
  if (!luabind::set_caret_blink_ms(delay)) return false;
  return remember_cursor();
}

const char* preference() { return g_preference; }

const char* keyboard() { return g_keyboard; }

bool set_keyboard(const char* id) {
  if (id == nullptr || id[0] == '\0' || strlen(id) >= sizeof(g_keyboard)) return false;
  snprintf(g_keyboard, sizeof(g_keyboard), "%s", id);
  return remember_keyboard();
}

// **The offset of the hour, and the three calls that read and write it** (0.125.0). The number is kept in the store as
// text, and the boot puts the default of the build in front of the reading so that a second boot of the same object —the
// tests — does not inherit what the run before set.
int16_t tz_minutes() { return g_tz_minutes; }

bool tz_text(char* out, size_t cap, int32_t minutes) {
  if (out == nullptr || cap < kTzCap) return false;
  if (minutes > kTzMaxMinutes || minutes < -kTzMaxMinutes) return false;
  const int32_t magnitude = (minutes < 0) ? -minutes : minutes;
  snprintf(out, cap, "%c%02d:%02d", (minutes < 0) ? '-' : '+', static_cast<int>(magnitude / 60),
           static_cast<int>(magnitude % 60));
  return true;
}

bool parse_tz(const char* text, int32_t& minutes) {
  if (text == nullptr || text[0] == '\0') return false;
  const char* at = text;
  int32_t sign = 1;
  if (*at == '+' || *at == '-') {
    if (*at == '-') sign = -1;
    ++at;
  }
  if (*at == '\0') return false;

  // **A number on its own is a number of minutes, always**: `60` is one hour east, `-90` an hour and a half west and
  // `-0330` is three hundred and thirty minutes west —printed back as `-05:30`, so a person sees what was understood—.
  // The `±HH:MM` form is the one with a colon, and a bare number never means hours, because `0130` could be either
  // and a setting that can be read two ways is a setting that will be.
  bool digits = true;
  if (*at == '\0') return false;
  for (const char* c = at; *c != '\0'; ++c) {
    if (*c < '0' || *c > '9') {
      digits = false;
      break;
    }
  }
  if (digits) {
    if (strlen(at) > 5) return false;
    const int32_t value = static_cast<int32_t>(atoi(at));
    if (value > kTzMaxMinutes) return false;
    minutes = sign * value;
    return true;
  }

  // `H:MM` or `HH:MM`, and the colon is what says the first number is hours.
  int hours = 0;
  int mins = 0;
  if (sscanf(at, "%2d:%2d", &hours, &mins) != 2) return false;
  if (hours < 0 || hours > 14 || mins < 0 || mins > 59) return false;
  const int32_t total = hours * 60 + mins;
  if (total > kTzMaxMinutes) return false;
  minutes = sign * total;
  return true;
}

bool set_tz_minutes(int32_t minutes) {
  if (minutes > kTzMaxMinutes || minutes < -kTzMaxMinutes) return false;
  g_tz_minutes = static_cast<int16_t>(minutes);
  return remember_tz();
}

// **The first day of the week** (0.170.0): the same shape as the offset —the number in this file, the word in the store,
// and the calendar told every time so that the page and the call cannot disagree (docs/60).
bool dst() { return g_dst; }

bool set_dst(bool on) {
  g_dst = on;
  return remember_dst();
}

int16_t offset_minutes() {
  return static_cast<int16_t>(g_tz_minutes + (g_dst ? 60 : 0));
}

uint8_t week_start() { return g_week_start; }

bool set_week_start(uint8_t first) {
  // **The week of this system is Monday's or Sunday's and nothing else is written**: a week that begins on a Wednesday
  // is not a calendar a person asks for, and the store keeps the two words it has to be able to read back (docs/60).
  if (first != 1 && first != 7) return false;
  g_week_start = first;
  calendar::set_week_start(first);
  return remember_week();
}

const char* boot_splash() { return g_boot; }
// **The two words that are drawings of the logo**: the splash is the one that says which moments exist, so the
// question is asked there and not repeated here as a list that could drift (docs/30, docs/50).
bool is_a_boot_word(const char* word) {
  if (word == nullptr) return false;
  const splash::Kind kind = splash::kind_of(word);
  return kind == splash::kBoot;
}

bool set_boot_splash(const char* word) {
  // **A word that is not a drawing of the logo is refused where it is typed**: the boot has no room to ask anything
  // and a setting that lands nowhere would be a boot that lies about what it will paint (docs/30, docs/50).
  if (!is_a_boot_word(word) || strlen(word) >= sizeof(g_boot)) return false;
  snprintf(g_boot, sizeof(g_boot), "%s", word);
  return remember_boot();
}

const char* home_app() { return g_home; }

const char* home_default() { return LUNOK_HOME_APP; }

bool home_app_is_the_builds() {
#if defined(LUNOK_HOME_FIXED) && defined(LUNOK_HOME_APP)
  return LUNOK_HOME_APP[0] != '\0';
#else
  return false;
#endif
}

bool set_home_app(const char* id) {
  // **A band with the name fixed cannot be changed, and it says so** (1.1.22): saving a name that would not be read would be an order that does not do
  // anything, which is worse than one that is refused (docs/30, docs/40).
  if (home_app_is_the_builds()) return false;
  // **No name and the word `none` are the same setting**: a board that comes up at the prompt (docs/30).
  if (id == nullptr || id[0] == '\0' || same(id, "none")) {
    g_home[0] = '\0';
    return remember_home();
  }
  if (strlen(id) >= sizeof(g_home)) return false;
  snprintf(g_home, sizeof(g_home), "%s", id);
  return remember_home();
}

bool set_unit(const char* name) {
  if (name == nullptr) return false;
  if (!same(name, "auto") && !same(name, "sd") && !same(name, "littlefs")) return false;
  // Asking for a unit that is not there is refused instead of accepted and ignored: the
  // person has to know that the card is not mounted before trusting it with settings.
  if (same(name, "sd") && g_card == nullptr) return false;
  if (same(name, "littlefs") && g_flash == nullptr) return false;

  snprintf(g_preference, sizeof(g_preference), "%s", name);
  apply();
  remember();
  return true;
}

bool dir_for_app(char* out, size_t cap, const char* app) {
  if (out == nullptr || cap == 0) return false;
  if (g_unit[0] == '\0') return false;
  const char* prefix = same(g_unit, "sd") ? "/sd" : "/littlefs";
  const int written = (app != nullptr && app[0] != '\0')
                          ? snprintf(out, cap, "%s/cfg/%s", prefix, app)
                          : snprintf(out, cap, "%s/cfg", prefix);
  return written > 0 && static_cast<size_t>(written) < cap;
}

}  // namespace cfg
}  // namespace kernel
