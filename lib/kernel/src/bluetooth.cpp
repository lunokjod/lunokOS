// **The Bluetooth keyboard, which is a door and not a network** (0.190.179, the owner: *«add bluetooth to the project, we are going to make a
// experiment»*). The board owns the radio —it knows about NimBLE and about the HID service— and this file is the policy: whether the
// board has one at all, what a person writes turned into HID usage IDs, and the one rule the rest of the system has to know, which is
// that a radio on means a chip that does not nap (docs/30, docs/50, docs/60).
#include "kernel/bluetooth.h"
#include "kernel/a2dp.h"

#include <string.h>

#include "hal/hal.h"
#include "kernel/cfg.h"
#include "kernel/log.h"
#include "kernel/meter.h"
#include "kernel/power.h"
#include "kernel/shell.h"
#include "pal/pal.h"

namespace kernel {
namespace bt {
namespace {

hal::IBluetooth* the_radio() { return hal::platform().bluetooth(); }

// **The firewall** (1.0.16, the owner: *«These buttons are firewalls, if they are not ON, no app can use the services»*): the key
// `Bluetooth` of the panel is not one more switch, it is the door of the radio, and with the door closed **no door below opens anything** —neither the
// keyboard, nor the beacon, nor the battery service, nor the console over BLE, nor the host side—. The system functions that have to
// be able to turn the radio on with the switch off do so with `cfg::set_bt_on`, which opens the door before calling them (docs/30, docs/50).
bool the_breaker_is_on() { return cfg::bt_on(); }

// **And when it is not, it is said to whoever asked**: a door that returns false without a word leaves a page staring at a button that does
// res (docs/30, docs/45).
bool refused_by_the_breaker(const char* what) {
  log_printf(pal::kLogInfo, "BT", "%s: the bluetooth key of the panel is off, and nothing of the radio may work", what);
  return false;
}

// **When it was switched on**, because the radio's light breathes and a breath has a beginning (0.190.182) (docs/30, docs/50).
int64_t g_on_since_ms = 0;

// **The keyboard and the mouse, one by one** (0.200.58, the owner: *«and enable/disable keyboard and mouse in dev mode»*). The report map that
// this board announces carries **both** since 0.191.0 —a device that binds to it reads the whole map and never reads it
// again—, so what these two switches do is **not write through one of them**: what is not sent does not arrive, and the
// report the other side expects does not change. It is the difference between disconnecting the mouse (it cannot be done, the link is one) and stopping
// moure'l (docs/30, docs/50).
bool g_keyboard_on = true;
bool g_mouse_on = true;

// **The beacon's identity, which belongs to the kernel and not to the radio** (0.194.0): the radio copies it when it advertises —it has to, because it
// keeps announcing by itself— but the numbers a person reads at the prompt are these, and what can be changed without restarting anything is
// these (docs/30, docs/50).
struct BeaconProfile {
  uint8_t uuid[16];
  uint16_t major;
  uint16_t minor;
  int8_t power;
};
BeaconProfile g_beacon = {{0x6c, 0x75, 0x6e, 0x6f, 0x6b, 0x4f, 0x53, 0x21, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x01},
                          kBeaconMajor, kBeaconMinor, kBeaconPower};

// **A character of this keyboard, in the code another device understands** (docs/50): the HID usage page for keyboards numbers the keys
// from `0x04` (the `a`) to `0x65`, the digits are `0x1E` to `0x27`, and everything a keyboard types with the other hand needs the
// Shift bit —`0x02` in the first byte of the report—. A character this table does not know sends nothing, which is the honest answer
// for a key that does not exist (docs/30).
struct Key {
  uint8_t mods;
  uint8_t usage;
};

Key key_of(char c) {
  if (c >= 'a' && c <= 'z') return {0x00, static_cast<uint8_t>(0x04 + (c - 'a'))};
  if (c >= 'A' && c <= 'Z') return {0x02, static_cast<uint8_t>(0x04 + (c - 'A'))};
  if (c >= '1' && c <= '9') return {0x00, static_cast<uint8_t>(0x1E + (c - '1'))};
  switch (c) {
    case '0': return {0x00, 0x27};
    case ' ': return {0x00, 0x2C};
    // **The <intro>** (0.190.280, the owner: *«in the btHID Keyboard app… the <intro> is not sent»*): the Enter key of the HID is usage 0x28 and a
    // page that mirrors a box asks for it with the character a line ends in. The band of the system hands the box a **13** (`\r`) and
    // a box of one line turns it into `on_enter` and not into a letter —so the app sends this one itself—, while a box of several
    // lines writes the 10. The two are the same key and the table must not tell them apart (docs/30, docs/50).
    case '\r':
    case '\n': return {0x00, 0x28};
    // **The backspace** (0.190.204, the owner: *«the keyboard thanks to a Textbox»*): a page that mirrors a box into somebody else's cursor needs
    // the key that erases, and `\b` is the character a box erases when it has one. Usage 0x2A is Backspace in the HID (docs/50).
    case '\b': return {0x00, 0x2A};
    case '\t': return {0x00, 0x2B};
    case '-': return {0x00, 0x2D};
    case '_': return {0x02, 0x2D};
    case '=': return {0x00, 0x2E};
    case '+': return {0x02, 0x2E};
    case '[': return {0x00, 0x2F};
    case '{': return {0x02, 0x2F};
    case ']': return {0x00, 0x30};
    case '}': return {0x02, 0x30};
    case '\\': return {0x00, 0x31};
    case '|': return {0x02, 0x31};
    case ';': return {0x00, 0x33};
    case ':': return {0x02, 0x33};
    case '\'': return {0x00, 0x34};
    case '"': return {0x02, 0x34};
    case '`': return {0x00, 0x35};
    case '~': return {0x02, 0x35};
    case ',': return {0x00, 0x36};
    case '<': return {0x02, 0x36};
    case '.': return {0x00, 0x37};
    case '>': return {0x02, 0x37};
    case '/': return {0x00, 0x38};
    case '?': return {0x02, 0x38};
    case '!': return {0x02, 0x1E};
    case '@': return {0x02, 0x1F};
    case '#': return {0x02, 0x20};
    case '$': return {0x02, 0x21};
    case '%': return {0x02, 0x22};
    case '^': return {0x02, 0x23};
    case '&': return {0x02, 0x24};
    case '*': return {0x02, 0x25};
    case '(': return {0x02, 0x26};
    case ')': return {0x02, 0x27};
    default: return {0x00, 0x00};
  }
}

}  // namespace

bool available() {
  hal::IBluetooth* radio = the_radio();
  return radio != nullptr && radio->can_bluetooth();
}

bool start(const char* name) {
  hal::IBluetooth* radio = the_radio();
  if (radio == nullptr || !radio->can_bluetooth()) return false;
  if (!the_breaker_is_on()) return refused_by_the_breaker("the keyboard of Bluetooth");
  const bool was_working = radio_is_working();
  // **What it costs to switch on**: the NimBLE stack and its thirty kilobytes of heap, which is the figure that decides whether the radio
  // can stay on a board without PSRAM (docs/50, docs/75).
  meter::Scope metering(meter::kRadioUp);
  // **And there is no mode to apply again** (0.191.0): the map of this board is always the same, so the only thing that was needed
  // before switching the radio on —that what the stack served was the one from the store and not a default keyboard— no longer exists, and with it goes
  // the pair of dangers that came behind: erasing a live bond or being born with the map of another boot (docs/30, docs/50).
  const bool ok = radio->keyboard_start(name);
  // **When Bluetooth comes on and when it does not** (0.197.7, the owner: *«I want logs when the wifi or the ble are turned on or off»*): the failure
  // used to be a `false` and nothing else, and a board that publishes nothing left no trace of why (docs/30, docs/50).
  if (!ok) {
    log_printf(pal::kLogWarn, "BT", "the device did not start: the stack of this board said no");
    // **And if what it lacked was memory, a silent restart is asked for** (0.200.70, the owner: *«If when switching bluetooth or wifi on the
    // system runs out of memory, I want: The system to restart ... The desired radio to be tried again»*): the
    // driver is the one that can tell a shortage from any other refusal, and this side is the one that can restart the board —but not from
    // inside this call, which a page's own turn may be in the middle of—, so what is done here is to leave it said to the turn
    // (docs/30, docs/50, docs/75).
    if (radio->last_refusal_was_memory()) {
      power::ask_for_a_silent_restart(power::Radio::kBluetooth);
      log_printf(pal::kLogWarn, "BT", "what it was missing is memory: the board is asked to start again and try once more");
    }
  }
  if (ok) {
    // **The beginning is the radio's and not one side's** (0.190.195): the breath of the light starts when the radio starts doing
    // something, so switching the device on when the host was already listening does not restart the drawing (docs/30, docs/50).
    if (!was_working) g_on_since_ms = pal::system().millis();
    // **And the radio rules over sleep** (0.190.179): a light sleep stops the clocks that the live link needs, so the turn receives the
    // answer of `wants_the_chip_awake` and does not open the lock while that is on (docs/50, docs/60).
    // **The log says what the board is and not the name of the door** (0.191.0): the board publishes the keyboard and the mouse, so the line
    // that said «the keyboard is on» left half the truth out (docs/50).
    log_printf(pal::kLogInfo, "BT", "the keyboard and the mouse are on as '%s': the waits of this board are spent awake while it lasts",
               (name != nullptr) ? name : "");
  }
  return ok;
}

// **The three doors that close the services of the device side**, defined further down and called by the firewall (1.0.16).
void console_off();
void battery_off();
void host_off();

void stop() {
  hal::IBluetooth* radio = the_radio();
  if (radio == nullptr) return;
  // **The beacon is the other thing this side can be** (0.194.0): `bt dev off` means that this board says nothing into the air, and a
  // beacon that survives the order is exactly the opposite (docs/30, docs/50).
  radio->beacon_stop();
  radio->keyboard_stop();
  // **And ALL that can be switched on with this radio** (1.0.16): the firewall of the panel means «no service», and until now it closed the
  // keyboard and the beacon and left the battery service, the console over BLE and the host side standing. What was left was the worst of
  // both worlds: the icon of the strip stayed on —because the chip stayed awake for a service nobody had turned off— and the key said
  // that everything was off (the owner: *«When I switch Bluetooth off from the drop-down panel the icon does not go away»*). All three are stopped, and each one
  // says its own line (docs/30, docs/50).
  console_off();
  battery_off();
  host_off();
  log_printf(pal::kLogInfo, "BT", "the device is off: nothing of this board is on the air");
}

bool last_refusal_was_memory() {
  hal::IBluetooth* radio = the_radio();
  return radio != nullptr && radio->last_refusal_was_memory();
}

bool is_on() {
  hal::IBluetooth* radio = the_radio();
  return radio != nullptr && radio->wants_the_chip_awake();
}

// ------------------------------------------------------------------ the iBeacon (0.194.0)

const char kBeaconUuid[] = "6c756e6f-6b4f-5321-0000-000000000001";

namespace {

int hex_of(char c) {
  if (c >= '0' && c <= '9') return c - '0';
  if (c >= 'a' && c <= 'f') return c - 'a' + 10;
  if (c >= 'A' && c <= 'F') return c - 'A' + 10;
  return -1;
}

}  // namespace

// **A text UUID into sixteen bytes**: the hyphens are skipped wherever they are —a UUID is written with four, and what matters are the thirty-two
// digits— and what is not a hexadecimal digit is what makes this say no (docs/30, docs/50).
bool beacon_uuid_from_text(const char* text, uint8_t out[16]) {
  if (text == nullptr || out == nullptr) return false;
  uint8_t made[16] = {};
  size_t at = 0;
  for (const char* p = text; *p != '\0'; ++p) {
    if (*p == '-' || *p == ':' || *p == ' ') continue;
    const int high = hex_of(*p);
    if (high < 0) return false;
    ++p;
    const int low = hex_of(*p);
    if (low < 0) return false;
    if (at >= sizeof made) return false;
    made[at++] = static_cast<uint8_t>((high << 4) | low);
  }
  if (at != sizeof made) return false;
  memcpy(out, made, sizeof made);
  return true;
}

const char* beacon_uuid_text(const uint8_t uuid[16]) {
  static char text[48];
  const uint8_t* u = (uuid != nullptr) ? uuid : g_beacon.uuid;
  snprintf(text, sizeof(text), "%02x%02x%02x%02x-%02x%02x-%02x%02x-%02x%02x-%02x%02x%02x%02x%02x%02x", u[0], u[1], u[2],
           u[3], u[4], u[5], u[6], u[7], u[8], u[9], u[10], u[11], u[12], u[13], u[14], u[15]);
  return text;
}

const uint8_t* beacon_uuid() { return g_beacon.uuid; }

bool beacon_start(const uint8_t uuid[16], uint16_t major, uint16_t minor, int8_t power) {
  hal::IBluetooth* radio = the_radio();
  if (radio == nullptr || !radio->can_bluetooth() || uuid == nullptr) return false;
  if (!the_breaker_is_on()) return refused_by_the_breaker("the beacon");
  hal::IBluetooth::Beacon beacon;
  memcpy(beacon.uuid, uuid, sizeof beacon.uuid);
  beacon.major = major;
  beacon.minor = minor;
  beacon.power = power;
  // **What it costs to switch on**: the NimBLE stack and its thirty kilobytes, the same as the keyboard (docs/50, docs/75).
  meter::Scope metering(meter::kRadioUp);
  const bool was_working = radio_is_working();
  if (!radio->beacon_start(beacon)) {
    // **I el motiu, al registre**: the shell says «the reason is in the log», and a radio that says no without a word is a command that
    // lies about where the answer is (docs/30, docs/50).
    log_printf(pal::kLogWarn, "BT", "this radio did not put the beacon in the air");
    return false;
  }
  memcpy(g_beacon.uuid, uuid, sizeof g_beacon.uuid);
  g_beacon.major = major;
  g_beacon.minor = minor;
  g_beacon.power = power;
  if (!was_working) g_on_since_ms = pal::system().millis();
  return true;
}

void beacon_stop() {
  hal::IBluetooth* radio = the_radio();
  if (radio == nullptr) return;
  radio->beacon_stop();
}

bool beacon_on() {
  hal::IBluetooth* radio = the_radio();
  return radio != nullptr && radio->beacon_on();
}

// **The identity of this beacon, which belongs to this board** (0.200.11, the owner: *«Derived from the board's MAC (unique per board, it is read
// with `bt`)»*): the first ten bytes are the house's —`lunokOS` in ASCII and a byte of version— and the last six are the radio's address,
// so what is read with `bt dev beacon` is the one of this board and two boards of the same house do not announce themselves with the same
// UUID. A board that does not know its address keeps the default profile, which is what this system had (docs/30, docs/50).
void the_beacon_of_this_board(uint8_t uuid[16]) {
  static const uint8_t kHouse[10] = {0x6c, 0x75, 0x6e, 0x6f, 0x6b, 0x4f, 0x53, 0x21, 0x00, 0x01};
  memcpy(uuid, kHouse, sizeof kHouse);
  hal::IBluetooth* radio = the_radio();
  uint8_t addr[6] = {};
  if (radio != nullptr && radio->address(addr)) memcpy(uuid + sizeof kHouse, addr, sizeof addr);
}

bool beacon_from_the_board() {
  uint8_t uuid[16] = {};
  the_beacon_of_this_board(uuid);
  if (!beacon_start(uuid, kBeaconMajor, kBeaconMinor, kBeaconPower)) return false;
  log_printf(pal::kLogInfo, "BT", "the beacon of this board is in the air: %s", beacon_uuid_text(uuid));
  return true;
}

// **The radio's address, written the way everybody writes it** (0.200.14): `AA:BB:CC:DD:EE:FF`, which is what a person recognises in a list of
// Bluetooth and what makes the beacon's UUID readable: its last six bytes are these (docs/30, docs/50).
const char* address_text() {
  static char text[18];
  uint8_t addr[6] = {};
  hal::IBluetooth* radio = the_radio();
  if (radio != nullptr && radio->address(addr)) {
    snprintf(text, sizeof text, "%02X:%02X:%02X:%02X:%02X:%02X", addr[0], addr[1], addr[2], addr[3], addr[4], addr[5]);
  } else {
    snprintf(text, sizeof text, "00:00:00:00:00:00");
  }
  return text;
}

bool beacon_can_live_with_the_keyboard() {
  hal::IBluetooth* radio = the_radio();
  return radio != nullptr && radio->beacon_can_live_with_the_keyboard();
}

uint16_t beacon_major() { return g_beacon.major; }
uint16_t beacon_minor() { return g_beacon.minor; }
int8_t beacon_power() { return g_beacon.power; }

bool connected() {
  hal::IBluetooth* radio = the_radio();
  return radio != nullptr && radio->keyboard_connected();
}

// **The two radios, in one answer** (1.0.2): the board's light wants to know whether Bluetooth has somebody on the other side, and not by which
// path it is there. `a2dp::connected()` is the sink that listens and `connected()`/`host_connected()` are the keyboard that writes or the one we
// escrivim (docs/30, docs/50).
bool a_peer_is_there() {
  if (connected() || host_connected()) return true;
  return a2dp::connected();
}

// **And whether there is data flowing**: the number is the one of the sound source, which is the only thing in this system that sends a stream of data. Zero
// on a side that has no A2DP, which is what it has to be (docs/30, docs/50).
uint32_t data_calls() { return a2dp::fed_calls(); }

bool tap(uint8_t mods, uint8_t usage) {
  hal::IBluetooth* radio = the_radio();
  if (radio == nullptr) return false;
  if (!g_keyboard_on) return false;  // the keyboard is off in this run (docs/30)
  // **One key sent**, with the twelve milliseconds it waits between pressing and releasing: it is what writing outwards costs,
  // and what makes `bt type` of a sentence a measurement and not a guess (docs/50).
  meter::Scope metering(meter::kRadioTap);
  return radio->keyboard_tap(mods, usage);
}

size_t type(const char* text) {
  if (text == nullptr) return 0;
  size_t sent = 0;
  for (const char* p = text; *p != '\0'; ++p) {
    const Key key = key_of(*p);
    if (key.usage == 0) continue;
    if (!tap(key.mods, key.usage)) return sent;
    ++sent;
  }
  return sent;
}

int64_t on_since_ms() { return g_on_since_ms; }

// **What the radio is, with both sides counted** (0.190.194, the owner: *«If both dev and host are set to off, bt has to be off»*):
// `off` means that neither of the two is there, and any one that is there is already an `on`. The device also says whether somebody has connected to it,
// so a board that offers a keyboard and nobody sees it is not the same as one that has somebody typing on it (docs/30, docs/50).
const char* state_word() {
  if (!available()) return "this board has no radio";
  if (beacon_on()) return host_is_up() ? "on, a beacon and a host" : "on, a beacon";
  const bool device = is_on();
  const bool host = host_is_up();
  if (!device && !host) return "off";
  if (device && host) return connected() ? "on, a keyboard with a device on it and a host" : "on, a keyboard and a host";
  if (device) return connected() ? "on, a keyboard with a device on it" : "on, a keyboard, offered and waiting";
  return host_connected() ? "on, a host with a keyboard writing into it" : "on, a host";
}

// ------------------------------------------------------------------ the host (0.190.188)
//
// **The same radio, the other direction** (the owner: *«We already have bluetooth HID device, let's do the Bluetooth HID Host»*). The radio gives eight
// bytes of a HID report and nothing else; what a key means is this file's business, and the way it means it is **the same road the
// wire takes**: `shell::feed`. The prompt, the apps, the line editor, Ctrl+D and Escape do not know —nor should they— whether the key came
// from a wire or from the air (docs/30, docs/50).

namespace {

const uint8_t kShiftMask = 0x22;    // Left and right Shift, the two bits of the first byte
const uint8_t kControlMask = 0x11;  // Left and right Control, the two bits of the first byte

// **The key table, turned around**: `key_of` says which Usage ID a character is; what arrives from a keyboard is the way back. It is not copied
// —the one already there is asked— because two key tables are two tables that end up contradicting each other (docs/50).
char char_of(uint8_t usage, bool shifted) {
  for (char c = ' '; c < 0x7f; ++c) {
    const Key key = key_of(c);
    if (key.usage != usage) continue;
    if (((key.mods & kShiftMask) != 0) == shifted) return c;
  }
  return '\0';
}

// **The keys that are not a character**: the arrows and the delete are escape sequences because that is what the line editor and the
// apps already read from a wire, so the keyboard of the air does not invent a third dialect (docs/30, docs/85).
bool special(uint8_t usage, char* text, size_t& used, size_t cap) {
  const char* sequence = nullptr;
  size_t length = 0;
  switch (usage) {
    case 0x28: sequence = "\r"; length = 1; break;      // Enter
    case 0x29: sequence = "\x1b"; length = 1; break;    // Escape
    case 0x2A: sequence = "\x7f"; length = 1; break;    // Backspace
    case 0x2B: sequence = "\t"; length = 1; break;      // Tab
    case 0x4A: sequence = "\x1b[H"; length = 3; break;  // Home
    case 0x4C: sequence = "\x1b[3~"; length = 4; break; // Delete
    case 0x4D: sequence = "\x1b[F"; length = 3; break;  // End
    case 0x4F: sequence = "\x1b[C"; length = 3; break;  // Right
    case 0x50: sequence = "\x1b[D"; length = 3; break;  // Left
    case 0x51: sequence = "\x1b[B"; length = 3; break;  // Down
    case 0x52: sequence = "\x1b[A"; length = 3; break;  // Up
    default: return false;
  }
  if (used + length > cap) return true;
  memcpy(text + used, sequence, length);
  used += length;
  return true;
}

// **Where the keys of somebody else's keyboard arrive**: eight bytes, the modifiers and up to six keys, and the reports of a key held down
// arrive again and again —the board is told about the key and not about the repeats, so what is equal to the last one is not
// writes again (docs/50).
// **The mouse, which is the same service with another report** (0.190.191): three bytes —the buttons and the movement in x and y— and a
// fourth when it has a wheel. What this system does with it is **count it** and let the prompt and the apps ask: a cursor on
// the page is a job of the UI and not of this file (docs/30, docs/50).
int16_t g_mouse_x = 0;
int16_t g_mouse_y = 0;
uint8_t g_mouse_buttons = 0;
bool g_mouse_seen = false;

void mouse_arrived(const uint8_t* report, uint8_t len) {
  const uint8_t buttons = report[0];
  g_mouse_seen = true;
  g_mouse_x = static_cast<int16_t>(g_mouse_x + static_cast<int8_t>(report[1]));
  g_mouse_y = static_cast<int16_t>(g_mouse_y + static_cast<int8_t>(report[2]));
  // **The buttons are said when they change and the movement is not**: a mouse moves dozens of times a second and a line for each one is a log
  // nobody can read, so what stays in the log is the click (docs/50).
  if (buttons != g_mouse_buttons) {
    g_mouse_buttons = buttons;
    log_printf(pal::kLogInfo, "BT", "the mouse: button(s) %u, at %d, %d", static_cast<unsigned>(buttons), g_mouse_x, g_mouse_y);
  }
  (void)len;
}

void keys_arrived(const uint8_t* report, uint8_t len) {
  if (report == nullptr) return;
  // **A keyboard is eight bytes and a mouse three or four**: the length is the one honest thing the report has for telling them apart
  // without the report map, and what arrives shorter is no keyboard (docs/50).
  if (len >= 3 && len < 8) {
    mouse_arrived(report, len);
    return;
  }
  if (len < 8) return;
  static uint8_t last[8] = {};
  if (memcmp(last, report, sizeof last) == 0) return;
  memcpy(last, report, sizeof last);
  const uint8_t mods = report[0];
  const bool shifted = (mods & kShiftMask) != 0;
  const bool control = (mods & kControlMask) != 0;
  char text[24];
  size_t used = 0;
  for (int i = 2; i < 8; ++i) {
    const uint8_t usage = report[i];
    if (usage == 0) continue;
    if (special(usage, text, used, sizeof text)) continue;
    char c = char_of(usage, shifted);
    if (c == '\0') continue;
    // **And the Control is a keyboard's**: `a` with Control is `0x01`, which is what the prompt already understands as `Ctrl+D` and `Ctrl+C`.
    if (control && c >= 'a' && c <= 'z') c = static_cast<char>(c - 'a' + 1);
    if (used < sizeof text) text[used++] = c;
  }
  if (used > 0) shell::feed(text, used);
}

}  // namespace

// **Whether the radio has anything to go back to, without switching it on to ask** (0.190.203): the answer comes from the HAL.
bool host_remembers() {
  hal::IBluetooth* radio = the_radio();
  return radio != nullptr && radio->host_remembers();
}

// **Connected and listening are two things** (0.190.208): the host writes the CCCD of the report it wants a moment after it connects, and
// a page that only looks at `connected()` may be sending keys to a device that does not receive them yet (docs/30, docs/50).
//
// **And since 0.191.0 one of the two reports can be asked for** (the owner: *«and can't we announce the two devices always?»*): the board
// publishes two and the other end can switch one on and not the other, so a page that moves a pointer wants to know about the mouse. `which` at
// null means «either of the two», which is what a person wants to know at a glance (docs/30, docs/50).
bool reports_enabled(const char* which) {
  hal::IBluetooth* radio = the_radio();
  if (radio == nullptr) return false;
  if (which == nullptr) return radio->reports_enabled();
  if (strcmp(which, "mouse") == 0) return radio->report_enabled(hal::IBluetooth::Report::kMouse);
  if (strcmp(which, "keyboard") == 0) return radio->report_enabled(hal::IBluetooth::Report::kKeyboard);
  return false;
}

bool can_host() {
  hal::IBluetooth* radio = the_radio();
  return radio != nullptr && radio->can_host();
}

uint8_t host_scan(uint32_t ms, Peer* out, uint8_t cap) {
  hal::IBluetooth* radio = the_radio();
  if (radio == nullptr || out == nullptr || cap == 0) return 0;
  if (!the_breaker_is_on()) {
    (void)refused_by_the_breaker("the scan of Bluetooth");
    return 0;
  }
  hal::IBluetooth::Peer found[8] = {};
  // **The scan, which is what a person waits for looking at the prompt**: three seconds by default and what the radio costs on top (docs/50).
  meter::Scope metering(meter::kRadioScan);
  const uint8_t count = radio->host_scan(ms, found, 8);
  const uint8_t room = (count < cap) ? count : cap;
  for (uint8_t i = 0; i < room; ++i) {
    memcpy(out[i].addr, found[i].addr, sizeof out[i].addr);
    out[i].addr_type = found[i].addr_type;
    for (size_t j = 0; j < sizeof out[i].name - 1; ++j) {
      out[i].name[j] = static_cast<char>(found[i].name[j]);
      if (out[i].name[j] == '\0') break;
    }
    out[i].name[sizeof out[i].name - 1] = '\0';
    out[i].hid = found[i].hid;
    out[i].rssi = found[i].rssi;
    out[i].appearance = found[i].appearance;
    out[i].service = found[i].service;
  }
  return room;
}

bool host_pair(uint8_t index) {
  hal::IBluetooth* radio = the_radio();
  if (radio == nullptr) return false;
  if (!the_breaker_is_on()) return refused_by_the_breaker("the pairing of Bluetooth");
  // **Connecting, discovering and subscribing**, which is a single wait from the prompt and four jobs of the radio (docs/50).
  meter::Scope metering(meter::kRadioPair);
  return radio->host_pair(index);
}

bool host_connected() {
  hal::IBluetooth* radio = the_radio();
  return radio != nullptr && radio->host_connected();
}

bool host_reconnect() {
  hal::IBluetooth* radio = the_radio();
  if (radio == nullptr) return false;
  if (!the_breaker_is_on()) return refused_by_the_breaker("the way back to the paired device");
  // **Going back to a device already known costs the same as binding to it**: connecting and subscribing, without discovering (docs/50).
  meter::Scope metering(meter::kRadioPair);
  return radio->host_reconnect();
}

bool host_on() {
  hal::IBluetooth* radio = the_radio();
  if (radio == nullptr) return false;
  if (!the_breaker_is_on()) return refused_by_the_breaker("the host side of Bluetooth");
  const bool was_working = radio_is_working();
  // **The second door of the radio**, at the same price as the first: the stack and the heap (docs/50).
  meter::Scope metering(meter::kRadioUp);
  const bool up = radio->host_on();
  if (up && !was_working) g_on_since_ms = pal::system().millis();
  // **The two sides of the radio are called the same** (0.197.7): switching the host on is switching Bluetooth on, and the log must not
  // make it guess (docs/30, docs/50).
  if (up) {
    log_printf(pal::kLogInfo, "BT", "the host side is on: this board listens to the other end");
  } else {
    log_printf(pal::kLogWarn, "BT", "the host side did not come up: the stack of this board said no");
  }
  return up;
}

const char* name() {
  hal::IBluetooth* radio = the_radio();
  return (radio != nullptr) ? radio->device_name() : "lunokOS";
}

bool radio_is_working() {
  hal::IBluetooth* radio = the_radio();
  if (radio == nullptr) return false;
  return radio->wants_the_chip_awake() || radio->host_is_up();
}

bool host_is_up() {
  hal::IBluetooth* radio = the_radio();
  return radio != nullptr && radio->host_is_up();
}

void host_off() {
  hal::IBluetooth* radio = the_radio();
  if (radio != nullptr) {
    radio->host_off();
    log_printf(pal::kLogInfo, "BT", "the host side is off");
  }
}

// **There is no mode to choose any more** (0.191.0, the owner: *«and can't we announce the two devices always? once there is a keyboard app
// or a mouse app it doesn't matter»*): `device_word`, `has_a_mouse` and `be` lived here because the board was one thing or the other and the map was
// published according to the choice. Now the map is the one of the two reports —the keyboard 1 and the mouse 2— and it is never touched, so there is
// nothing to change and no bond to erase: what an app does with the board is the app's business (docs/30, docs/50).

// **Forgetting the other end** (0.191.2): what is done is to tell the radio, which is the one that holds the bonds; and the log and the prompt's answer
// say what is left to do on the other side, which is to take the device off its list (docs/50).
void forget_the_device() {
  hal::IBluetooth* radio = the_radio();
  if (radio != nullptr) radio->device_forget();
}

bool move(int8_t dx, int8_t dy) {
  hal::IBluetooth* radio = the_radio();
  return radio != nullptr && g_mouse_on && radio->mouse_move(dx, dy);
}

bool press(uint8_t buttons) {
  hal::IBluetooth* radio = the_radio();
  return radio != nullptr && g_mouse_on && radio->mouse_press(buttons);
}

// **The two doors of a page** (0.190.204): the HAL counts in signed bytes and a page counts in whatever a finger did, so
// what arrives beyond one hundred and twenty-seven is cut into pieces and the sign does not overflow; and the button is a word because a page does not
// have to know what bit 0 of a report is (docs/30, docs/50).
bool move_for_a_page(int dx, int dy) {
  int left_x = dx;
  int left_y = dy;
  while (left_x != 0 || left_y != 0) {
    const int step_x = (left_x > 127) ? 127 : ((left_x < -127) ? -127 : left_x);
    const int step_y = (left_y > 127) ? 127 : ((left_y < -127) ? -127 : left_y);
    if (!move(static_cast<int8_t>(step_x), static_cast<int8_t>(step_y))) return false;
    left_x -= step_x;
    left_y -= step_y;
  }
  return true;
}

bool click_for_a_page(const char* button) {
  if (button == nullptr) return false;
  if (strcmp(button, "right") == 0) return click(0x02);
  if (strcmp(button, "middle") == 0) return click(0x04);
  if (strcmp(button, "left") == 0) return click(0x01);
  return false;
}

bool click(uint8_t buttons) {
  hal::IBluetooth* radio = the_radio();
  return radio != nullptr && g_mouse_on && radio->mouse_click(buttons);
}

uint8_t buttons() {
  hal::IBluetooth* radio = the_radio();
  return (radio != nullptr) ? radio->mouse_buttons() : 0;
}

bool keyboard_on() { return g_keyboard_on; }
bool set_keyboard_on(bool on) {
  g_keyboard_on = on;
  log_printf(pal::kLogInfo, "BT", "the keyboard of this board is %s", on ? "on" : "off");
  return g_keyboard_on == on;
}
bool mouse_on() { return g_mouse_on; }
bool set_mouse_on(bool on) {
  g_mouse_on = on;
  if (!on) (void)press(0);  // a button left pressed is a button the other side never lets go of
  log_printf(pal::kLogInfo, "BT", "the mouse of this board is %s", on ? "on" : "off");
  return g_mouse_on == on;
}

uint8_t leds() {
  hal::IBluetooth* radio = the_radio();
  return (radio != nullptr) ? radio->keyboard_leds() : 0;
}

bool mouse_seen() { return g_mouse_seen; }
int16_t mouse_x() { return g_mouse_x; }
int16_t mouse_y() { return g_mouse_y; }
uint8_t mouse_buttons() { return g_mouse_buttons; }

void host_forget() {
  hal::IBluetooth* radio = the_radio();
  if (radio != nullptr) radio->host_forget();
}

void set_the_host_sink() {
  hal::IBluetooth* radio = the_radio();
  if (radio != nullptr) radio->host_sink(&keys_arrived);
}

// ------------------------------------------------------------------ the battery and the console over BLE (0.196.0)

namespace {

// **What arrives over the BLE console is what arrives over the wire**: the bytes are given to `shell::feed`, which is the same door as
// the host keyboard and the wire, so the prompt, the arrows, `Ctrl+D` and the carriage returns behave the same
// (docs/30, docs/50).
void console_arrived(const uint8_t* data, uint16_t len) {
  if (data == nullptr || len == 0) return;
  shell::feed(reinterpret_cast<const char*>(data), len);
}

// **And what the console writes to the other side**: the PAL mirror receives every piece that goes out over the serial —the prompt, the answer of an
// order and the log when `verbose` puts it here—, and what is done is to give it to the radio; if nobody is listening it is lost, which is
// what this path has to do (docs/30, docs/50).
void console_out(const uint8_t* data, size_t len) {
  hal::IBluetooth* radio = the_radio();
  if (radio == nullptr || data == nullptr || len == 0) return;
  size_t done = 0;
  while (done < len) {
    const size_t left = len - done;
    const uint16_t piece = static_cast<uint16_t>((left > 512) ? 512 : left);
    if (!radio->console_send(data + done, piece)) return;
    done += piece;
  }
}

}  // namespace

bool battery_on() {
  hal::IBluetooth* radio = the_radio();
  if (radio == nullptr || !radio->can_bluetooth()) return false;
  if (!the_breaker_is_on()) return refused_by_the_breaker("the battery service");
  return radio->battery_on();
}

// **Why the radio said no** (0.200.63): the page that switches a service on and gets a `false` needs the sentence the
// driver has, and the one that does not have one answers the empty string (docs/30, docs/50).
const char* last_error() {
  hal::IBluetooth* radio = the_radio();
  return (radio != nullptr) ? radio->last_error() : "";
}

void battery_off() {
  hal::IBluetooth* radio = the_radio();
  if (radio != nullptr) radio->battery_off();
}

bool battery_on_now() {
  hal::IBluetooth* radio = the_radio();
  return radio != nullptr && radio->battery_is_on();
}

bool battery_notify(int percent) {
  hal::IBluetooth* radio = the_radio();
  if (radio == nullptr || percent < 0) return false;
  const uint8_t level = static_cast<uint8_t>((percent > 100) ? 100 : percent);
  return radio->battery_level(level);
}

bool console_on() {
  hal::IBluetooth* radio = the_radio();
  if (radio == nullptr || !radio->can_bluetooth()) return false;
  if (!the_breaker_is_on()) return refused_by_the_breaker("the console over Bluetooth");
  if (!radio->console_on()) return false;
  radio->console_sink(&console_arrived);
  // **And the serial mirror, which is what makes it «the same»** (the owner: *«the same as what is seen via serial, but over ble»*): without
  // it the other side would type into a console that never answers (docs/30, docs/50).
  pal::IConsole* console = pal::system().console();
  if (console != nullptr) console->mirror(&console_out);
  return true;
}

void console_off() {
  hal::IBluetooth* radio = the_radio();
  if (radio == nullptr) return;
  pal::IConsole* console = pal::system().console();
  if (console != nullptr) console->mirror(nullptr);
  radio->console_off();
}

bool console_on_now() {
  hal::IBluetooth* radio = the_radio();
  return radio != nullptr && radio->console_is_on();
}

}  // namespace bt
}  // namespace kernel
