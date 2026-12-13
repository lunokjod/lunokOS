// **The system settings, read by an app** (0.189.13, docs/30, docs/70): `sys.settings()` answers the same values
// `cfg` prints at the prompt, and this file is the one thing that knows how to put the two together.
//
// It is a **read** and it is deliberate that there is no write: a page that changed a setting would change the board for
// every other page, and the settings are the person's —`cfg` is the door that writes them, and an app that needs a switch
// of its own keeps it in its own session (docs/30, docs/75). What the launcher asked for is the first reader: whether it
// sorts the apps by how many times they have been opened (docs/40).
#include "hal/hal.h"

#include "kernel/apps.h"
#include "kernel/bluetooth.h"
#include "kernel/cfg.h"
#include "kernel/kernel.h"
#include "kernel/led.h"
#include "kernel/touch.h"
#include "kernel/ui.h"
#include "luabind/luabind.h"

#include <string.h>

namespace kernel {
namespace {

bool read_settings(luabind::Settings& into) {
  into.unit = cfg::unit();
  into.keyboard = ui::keyboard_current();
  into.boot = cfg::boot_splash();
  into.home = cfg::home_app();
  into.week = (cfg::week_start() == 7) ? "sunday" : "monday";
  // **The hour, written the way the prompt writes it**: `+01:00` and not a number of minutes, because an app shows it to
  // a person and the two doors have to say the same thing about the same clock (docs/30, docs/60).
  static char hour[8] = {0};
  cfg::tz_text(hour, sizeof(hour), cfg::tz_minutes());
  into.tz = hour;
  into.dst = cfg::dst();
  into.sort_by_usage = cfg::sort_by_usage();
  into.turn = cfg::turn_instructions();
  into.cursor_delay = cfg::cursor_delay();
  into.settings_app = cfg::settings_app();
  return true;
}

// ---- the doors that write (0.189.106) ----
//
// **The Settings panel is the person's hand**: the panel that the owner asked for is not an app deciding things behind
// a person's back —it is the person, on a page— and the rules of what a value may be are the command's and not a second copy.
// `cfg` does exactly these two steps per setting (check it with the door that knows, keep it in the store), so this file
// calls the same doors and answers false when either of them says no.

bool write_keyboard(const char* id) {
  if (id == nullptr || !ui::keyboard_select(id)) return false;
  return cfg::set_keyboard(ui::keyboard_current());
}

// **The settings button's app, with the same check as the home one's** (0.189.109): a name that is not an app of this
// board is not a value of this setting —the gear looks it up before it asks for anything and does nothing if it is not there—
// so the door refuses it here and the store keeps only a name that works. `none` is the word that clears it, and so is the
// empty string, which is what the door answers for a gear that does nothing (docs/30, docs/40).
bool write_settings_app(const char* id) {
  if (id == nullptr) return false;
  if (strcmp(id, "none") == 0 || id[0] == '\0') return cfg::set_settings_app(nullptr);
  apps::Entry entry;
  if (!apps::read(id, entry)) return false;
  return cfg::set_settings_app(entry.id);
}

// **The lock page, with the same check** (0.189.150): a name that is not an app of this board is not a value of
// this setting —the lock has to find a page to open when the minutes run out, and a typo would be a screen that never gets
// covered— so the door refuses it here and the store keeps only a name that works. `none` and the empty string are the words
// that leave the screen with no lock (docs/30, docs/40, docs/60).
bool write_lock_app(const char* id) {
  if (id == nullptr) return false;
  if (strcmp(id, "none") == 0 || id[0] == '\0') return cfg::set_lock_app(nullptr);
  apps::Entry entry;
  if (!apps::read(id, entry)) return false;
  return cfg::set_lock_app(entry.id);
}

bool write_boot(const char* word) {
  if (word == nullptr || !cfg::is_a_boot_word(word)) return false;
  return cfg::set_boot_splash(word);
}

bool write_home(const char* id) {
  if (id == nullptr) return false;
  if (strcmp(id, "none") == 0 || id[0] == '\0') return cfg::set_home_app(nullptr);
  // **The name the door returns** (0.119.0): the app's door answers the id with the `-SD` suffix when it is the card's copy,
  // and the boot has to start the one the person chose (docs/40).
  apps::Entry entry;
  if (!apps::read(id, entry)) return false;
  return cfg::set_home_app(entry.id);
}

bool write_sort(bool on) { return cfg::set_sort_by_usage(on); }
bool write_turn(uint32_t instructions) { return cfg::set_turn_instructions(instructions); }
// **`cfg.mem` from Lua goes through the same rules as the prompt** (0.192.94): `auto` is zero and a number has to fit in what the board
// gives, so the check is the kernel's and not a second copy (docs/30, docs/75).
bool write_interpreter_mem(uint32_t kb) {
  if (kb == 0) return cfg::set_interpreter_mem(0);
  uint32_t checked = 0;
  char text[16];
  snprintf(text, sizeof(text), "%u", static_cast<unsigned>(kb));
  if (!cfg::parse_interpreter_mem(text, checked, hal::platform().heap_limit_kb())) return false;
  return cfg::set_interpreter_mem(checked);
}
bool write_cursor(int32_t ms) { return cfg::set_cursor_delay(ms); }

// **The lists of a choice**: the keyboards the UI carries and the boot words the disk has, which is what a page needs to
// offer a choice of. A word with no picture is a boot that paints nothing, so the list is the ones that can be chosen (docs/30).
uint8_t list_keyboards(const char** out, uint8_t capacity) {
  const uint8_t total = ui::keyboard_count();
  if (out == nullptr || capacity == 0) return total;
  uint8_t copied = 0;
  for (uint8_t i = 0; i < total && copied < capacity; ++i) {
    const char* id = ui::keyboard_at(i);
    if (id != nullptr) out[copied++] = id;
  }
  return copied;
}

uint8_t list_boots(const char** out, uint8_t capacity) {
  static const char* const kWords[] = {"boot", "sleep", "poweroff", "lowbatt"};
  if (out == nullptr || capacity == 0) return static_cast<uint8_t>(sizeof(kWords) / sizeof(kWords[0]));
  uint8_t copied = 0;
  for (const char* word : kWords) {
    if (copied < capacity && cfg::is_a_boot_word(word)) out[copied++] = word;
  }
  return copied;
}

// **Writing the touch mode is writing it and applying it** (0.190.107): the switch of the Input tab says how the glass spends its scans,
// and the one who knows how to change it is the glass. With no glass there is nothing to apply and the value stays saved anyway (docs/30, docs/50).
bool write_touch_adaptive(bool on) {
  const bool kept = cfg::set_touch_adaptive(on);
  touch::set_adaptive_scan(on);
  return kept;
}

// **Writing the glass light is writing it and turning it on** (0.190.106): the settings page must know nothing about the hardware, and what
// links the number with the glass is this door: it is saved in `cfg` and applied to `led` instantly (docs/30, docs/50).
bool write_backlight(bool on) {
  const bool kept = cfg::set_backlight(on);
  led::apply_the_backlight();
  return kept;
}

bool write_backlight_level(uint8_t level) {
  const bool kept = cfg::set_backlight_level(level);
  led::apply_the_backlight();
  return kept;
}

// **Turning dim off with the finger on must not leave the glass dark** (0.190.118): if the light was down because nobody was looking and the person has just
// undone the switch, it comes back on in the same turn; turning it on does nothing until the minute passes, which is what the name says (docs/30).
bool write_dim_when_idle(bool on) {
  const bool kept = cfg::set_dim_when_idle(on);
  if (!on) led::wake_the_light();
  return kept;
}

}  // namespace

// **The device-side services, with the device side on if needed** (0.200.57, the same rule as the prompt): a
// service nobody can see because the device is off is a switch that does nothing, so turning it on turns on first
// what makes it visible and says so (docs/30, docs/50).
static bool set_the_battery_service(bool on) {
  if (!bt::available()) return false;
  if (on && !bt::is_on() && !bt::beacon_on()) (void)bt::start(nullptr);
  return on ? bt::battery_on() : (bt::battery_off(), true);
}

static bool set_the_console_service(bool on) {
  if (!bt::available()) return false;
  if (on && !bt::is_on() && !bt::beacon_on()) (void)bt::start(nullptr);
  return on ? bt::console_on() : (bt::console_off(), true);
}

// **The host side, turning it on or off**, and what comes back is what is left (docs/30, docs/50).
static bool set_the_host_side(bool on) {
  if (!bt::can_host()) return false;
  if (on) return bt::host_on();
  bt::host_off();
  return true;
}

// **The scan, with the fields a page needs** (0.200.57): `bt::Peer` does not leave the kernel, and the page only wants to know
// what the device is called, with what signal it arrives and whether it announces HID (docs/20, docs/30).
static uint8_t scan_for_a_host(uint32_t ms, luabind::BtOps::Peer* out, uint8_t cap) {
  if (!bt::can_host() || out == nullptr || cap == 0) return 0;
  bt::Peer peers[8] = {};
  if (cap > 8) cap = 8;
  const uint8_t found = bt::host_scan(ms, peers, cap);
  for (uint8_t i = 0; i < found; ++i) {
    snprintf(out[i].name, sizeof(out[i].name), "%s", peers[i].name);
    out[i].rssi = peers[i].rssi;
    out[i].hid = peers[i].hid;
  }
  return found;
}

void install_settings_ops() {
  luabind::SettingsOps ops;
  ops.read = &read_settings;
  luabind::set_settings_ops(ops);

  luabind::CfgOps doors;
  doors.keyboard = &ui::keyboard_current;
  doors.set_keyboard = &write_keyboard;
  doors.boot = &cfg::boot_splash;
  doors.set_boot = &write_boot;
  doors.home = &cfg::home_app;
  doors.set_home = &write_home;
  doors.sort_by_usage = &cfg::sort_by_usage;
  doors.set_sort_by_usage = &write_sort;
  doors.turn = &cfg::turn_instructions;
  doors.set_turn = &write_turn;
  doors.memory = &cfg::interpreter_mem_kb;
  doors.set_memory = &write_interpreter_mem;
  doors.cursor_delay = &cfg::cursor_delay;
  doors.set_cursor_delay = &write_cursor;
  doors.keyboards = &list_keyboards;
  doors.boots = &list_boots;
  // **The allowed speeds** (0.189.107): the mask is read where it is kept and the write goes through `cfg`, which is
  // what puts it in the governor (docs/50).
  doors.settings_app = &cfg::settings_app;
  doors.set_settings_app = &write_settings_app;
  doors.freq_mask = &cfg::freq_mask;
  doors.set_freq_allowed = &cfg::set_freq_allowed;
  // **The screen lock** (0.189.150): the page through the door of the apps, the switch and the minutes as `cfg`
  // keeps them.
  doors.lock_app = &cfg::lock_app;
  doors.set_lock_app = &write_lock_app;
  doors.gps_sync = &cfg::gps_sync;
  doors.set_gps_sync = &cfg::set_gps_sync;
  doors.lock_on = &cfg::lock_on;
  doors.set_lock_on = &cfg::set_lock_on;
  doors.lock_after_minutes = &cfg::lock_after_minutes;
  doors.set_lock_after_minutes = &cfg::set_lock_after_minutes;
  // **The board's own sleep** (0.190.5): the switch of the System tab, kept where the policy is.
  doors.sleep_on = &cfg::sleep_on;
  doors.set_sleep_on = &cfg::set_sleep_on;
  // **And the nap instead of waiting** (0.190.63): the switch of the Battery tab that spends the waits of the board asleep.
  doors.nap_on = &cfg::nap_on;
  doors.set_nap_on = &cfg::set_nap_on;
  // **And the Bluetooth keyboard** (0.190.180): the page's switch that opens the radio, and that while it is on leaves the board awake
  // (docs/30, docs/50).
  doors.bt_on = &cfg::bt_on;
  doors.set_bt_on = &cfg::set_bt_on;
  // **And the wifi radio's lock** (0.200.56): the same as the key of the bar's drop-down panel (`panel.cpp` calls
  // `cfg::set_wifi_on`), so the wifi app and the bar turn on and off **the same saved switch** and not two things that
  // look alike (docs/30, docs/50).
  doors.wifi_on = &cfg::wifi_on;
  doors.set_wifi_on = &cfg::set_wifi_on;
  // **And the sky's receiver** (1.0.12): the switch of the GPS app, which is what keeps the module reading after the page is closed
  // (docs/30, docs/50).
  doors.gps_on = &cfg::gps_on;
  doors.set_gps_on = &cfg::set_gps_on;
  // **And how many lines a person wants to see** (0.190.89): the level of the log is a setting of the system like the keyboard, so
  // it lives in `cfg` and the ring reads what is there (docs/30, docs/50).
  doors.log_level = &cfg::log_level;
  doors.set_log_level = &cfg::set_log_level;
  // **And the glass light** (0.190.106): the switch and the level of the System tab, kept in `cfg` like the log's word. The row writes and the
  // kernel applies the level to the board's light, which is what makes the switch be seen on the glass and not only on the page (docs/30, docs/50).
  doors.software_button = &cfg::software_button;
  doors.set_software_button = &cfg::set_software_button;
  doors.touch_adaptive = &cfg::touch_adaptive;
  doors.set_touch_adaptive = &write_touch_adaptive;
  doors.backlight = &cfg::backlight;
  doors.set_backlight = &write_backlight;
  doors.backlight_level = &cfg::backlight_level;
  doors.set_backlight_level = &write_backlight_level;
  doors.dim_when_idle = &cfg::dim_when_idle;
  doors.set_dim_when_idle = &write_dim_when_idle;
  // **And the cable, which makes the glass breathe** (0.190.162, the owner: *«Add a Toggle to the Settings->Battery app that says "Breathe while
  // charging"»*): the switch of the Battery tab, which commands the breathing of the backlight while the charger says there is current to the cell.
  doors.breathe_while_charging = &cfg::breathe_while_charging;
  doors.set_breathe_while_charging = &cfg::set_breathe_while_charging;
  // **And the picture of the cable** (0.190.165, the owner: *«a toggle in Settings->System "Announce charge"»*): the image of the charger when it is plugged in.
  doors.announce_charge = &cfg::announce_charge;
  doors.set_announce_charge = &cfg::set_announce_charge;
  // **And the finger as a door** (0.190.16): the third door of the way down, a switch of the Battery tab.
  doors.wake_on_touch = &cfg::wake_on_touch;
  doors.set_wake_on_touch = &cfg::set_wake_on_touch;
  // **And the console, which is the nap's other door** (0.190.147): `Wake from UART` in the Battery tab.
  doors.uart_wake = &cfg::uart_wake;
  doors.set_uart_wake = &cfg::set_uart_wake;
  // **And how much stillness before sleeping** (0.190.9): the three times of the row under the switch, kept where the policy reads them.
  doors.idle_seconds = &cfg::idle_seconds;
  doors.set_idle_seconds = &cfg::set_idle_seconds;
  luabind::set_cfg_ops(doors);

  // **And the keyboard, which is not a setting but a thing a page does** (0.190.180): what an app can ask of the radio —whether it is there,
  // whether somebody listens, and to write into it—. The switch that turns it on is in the table above, which is where the decisions live
  // (docs/30, docs/50).
  luabind::BtOps keys = {};
  keys.available = &bt::available;
  keys.connected = &bt::connected;
  keys.type = &bt::type;
  // **And the mouse's side** (0.190.204, and with no mode since 0.191.0): a page that wants a pointer asks for it here, and what answers
  // is the same `bt` the prompt commands; the board publishes the keyboard and the mouse always, so there is nothing to choose (docs/30, docs/50).
  keys.name = &bt::name;
  keys.move = &bt::move_for_a_page;
  keys.click = &bt::click_for_a_page;
  keys.ready = &bt::reports_enabled;
  // **The two device-side services** (0.200.57): the battery and the console, which are what `bt dev battery|console on|off`
  // does at the prompt. What it returns is what stays, and the kernel is the one that lights the device side if a service asks for it (docs/30, docs/50).
  keys.battery_on = &bt::battery_on_now;
  keys.set_battery_on = &set_the_battery_service;
  keys.console_on = &bt::console_on_now;
  keys.set_console_on = &set_the_console_service;
  keys.last_error = &bt::last_error;
  // **And the host side** (0.200.57, the owner: *«put itself in host mode»*): the same doors as `bt host …`, with the scan
  // passed through a function that tells the page what the radio has heard and not the kernel's struct (docs/20, docs/30).
  keys.keyboard_on = &bt::keyboard_on;
  keys.set_keyboard_on = &bt::set_keyboard_on;
  keys.mouse_on = &bt::mouse_on;
  keys.set_mouse_on = &bt::set_mouse_on;
  keys.can_host = &bt::can_host;
  keys.host_on = &bt::host_on;
  keys.host_is_up = &bt::host_is_up;
  keys.set_host_on = &set_the_host_side;
  keys.host_connected = &bt::host_connected;
  keys.host_remembers = &bt::host_remembers;
  keys.host_reconnect = &bt::host_reconnect;
  keys.host_forget = &bt::host_forget;
  keys.host_scan = &scan_for_a_host;
  keys.host_pair = &bt::host_pair;
  luabind::set_bt_ops(keys);
}

}  // namespace kernel
