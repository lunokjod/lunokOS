#ifndef LUNOK_KERNEL_BLUETOOTH_H
#define LUNOK_KERNEL_BLUETOOTH_H

#include <cstddef>
#include <cstdint>

namespace kernel {
namespace bt {

// **The Bluetooth keyboard** (0.190.179, the owner: *«add bluetooth to the project, let's do an experiment»*). The board owns the radio;
// this is the policy: whether the board has one at all, what a person writes being turned into HID usage IDs, and the fact that while it
// is on the chip does not nap. It is not a network and it is not a page: there is nothing to connect to from here, there are characters
// to send (docs/30, docs/50).
bool available();
// **Turn it on with the name the other device will see** and turn it off. Turning it on twice is not an error.
// **An empty name means this board's** (0.190.197, `lunokOS-A1B2` with the last two bytes of the radio's address).
bool start(const char* name);
// The name the radio announces, be it the board's or the one somebody put there.
const char* name();
// **This board's address, with the usual colons** (0.200.14, the owner: *«make the bt command show the beacon's mac»*): the six bytes
// the radio is known by —and the ones the beacon's UUID ends in—, so that a person who looks at a beacon's UUID can see where it comes from
// (docs/30, docs/50). "00:00:00:00:00:00" on a board that cannot say it.
const char* address_text();
void stop();
bool is_on();
// **Whether the radio's last refusal was for lack of memory** (0.200.72): the driver knows it and the kernel cannot guess it, and the
// silent retry of the reboot has to be able to say "it does not fit" or "memory was not the reason" instead of always saying the same (docs/50,
// docs/75).
bool last_refusal_was_memory();
// Whether somebody is connected: a keyboard that does not say it sends characters into the void.
bool connected();

// **Whether somebody is on the other side of either of the two radios** (1.0.2, the owner: *«while bluetooth works on the atom I want the blue led…
// if there is a device I want a steady blue»*): a keyboard connected over BLE or a speaker linked over A2DP. It is the question the light asks
// to stop breathing and stay still, and it does not tell which of the two radios it is because a person looking at the LED wants to know whether that
// has somebody on the other side and not by which way it got there (docs/30, docs/50).
bool a_peer_is_there();

// **Whether data is passing right now** (1.0.2, the owner: *«and if data is sent I would like it to blink»*): the counter of the A2DP source,
// which counts every sound buffer it fills. The light does what it wants with it —a blink while the number moves— and it does not have to know what audio is
// (docs/30, docs/50).
uint32_t data_calls();

// **Since when the keyboard has been on**, in the system milliseconds (0.190.182, the owner: *«while bluetooth is active on the M5Atom, I want
// the led to be blue and with the "breathe" sequence»*). The light's breath needs a beginning, and the radio already has it: that way the light does not have
// to carry a counter of its own nor guess when it changed (docs/30, docs/50).
int64_t on_since_ms();
// **One key**, by its HID Usage ID and with the modifier ones (`0x02` is Shift). `false` means there is nobody on the other end.
bool tap(uint8_t mods, uint8_t usage);
// **A whole text**, character by character. It returns how many of those it received it has sent, which is what an app wants to know.
size_t type(const char* text);
// **What this system knows about the radio, in one sentence** for the prompt and for the log.
const char* state_word();

// ---- the iBeacon (0.194.0) ----
//
// **The same radio, saying a number and not offering a keyboard** (the owner: *«can you integrate this (iBeacon) into ble dev? `ble dev beacon on`»*).
// A beacon does not want a link: what it does is repeat four numbers in the air —a proximity UUID, a `major`, a `minor` and the signal it
// gives at one metre— so that a phone can locate it. **While it lasts, the keyboard and the mouse do not announce themselves** (a legacy advertise is one
// single content) but they do not go off: `beacon_stop()` puts them back (docs/30, docs/50).
//
// **The serial identity belongs to this house and can be changed**: `6c756e6f-6b4f-5321-0000-000000000001`, which is `lunokOS!` in bytes and
// then zeros, with `major` 1, `minor` 1 and `-59 dBm` at one metre. A proximity UUID is not registered anywhere; what it has to do is not
// match the one of something else a person already has (docs/50).
extern const char kBeaconUuid[];
// **The values it is born with**, so that the prompt can say them without guessing them.
const uint16_t kBeaconMajor = 1;
const uint16_t kBeaconMinor = 1;
const int8_t kBeaconPower = -59;
// **A UUID from text into sixteen bytes**, with or without dashes (`6c756e6f-6b4f-5321-…` or the thirty-two digits in a row). False if it is not a UUID.
bool beacon_uuid_from_text(const char* text, uint8_t out[16]);
// **The text UUID of what is being announced** —or of what would be announced—, for the prompt and for the log.
const char* beacon_uuid_text(const uint8_t uuid[16]);
// **The identity there is now, in bytes**: what is needed to change a piece of it (the `major`) and start the beacon again with the rest
// the same (docs/30).
const uint8_t* beacon_uuid();
// **Turn it on**, with the identity that is given, and turn it off. `false` means that this board has no radio or that the stack is not there.
bool beacon_start(const uint8_t uuid[16], uint16_t major, uint16_t minor, int8_t power);
void beacon_stop();
bool beacon_on();
// **This board's beacon, with its own identity** (0.200.11, the owner: *«I want all the bt dev functions to be available
// by default»* and, for the UUID, *«Derived from the board's MAC»*): the profile is the house's ten bytes and the six of the radio's
// address, so that two boards do not announce themselves the same. True when it is in the air.
bool beacon_from_the_board();
// **Whether this radio can carry the beacon and the keyboard at the same time**: a legacy radio cannot (the beacon takes the turn), and the kernel asks it
// before turning it on by default —a board without a keyboard is not what anybody has asked for— (docs/50).
bool beacon_can_live_with_the_keyboard();
// **What the beacon is doing at this moment**, so that `bt status` and `bt dev` can say it: whether it is there, with which numbers.
uint16_t beacon_major();
uint16_t beacon_minor();
int8_t beacon_power();

// ---- the battery and the console, over BLE (0.196.0) ----
//
// **Two services that can be opened and closed** (the owner: *«Add to bt dev battery on/off to notify the battery»* and *«bt dev console
// on/off to expose the system shell (the same as seen over serial, but over ble)»*). The battery one is the Bluetooth **Battery Service**
// (0x180F, level at 0x2A19) and the console one is the **Nordic UART Service**, which is what the terminal apps
// for BLE on a phone speak. **Closed they do not answer**: the service is in the table from the first pairing and the switch is what makes it
// answer —a level that reads as zero and a write that is refused— (docs/30, docs/50).
bool battery_on();
void battery_off();
bool battery_on_now();
// **Why the radio said no** (0.200.63): the driver's own sentence —the stack of NimBLE that did not come up with the
// memory it had, the HID service that was not taken, the controller that is somebody else's—, so that a page that
// turns a service on and gets a `false` can say the reason and not only the name of the symptom (docs/30, docs/50).
const char* last_error();
// **The level, when it changes**: false means there is nobody listening or the service is closed.
bool battery_notify(int percent);
// **The console**: opening it means that what arrives on the port goes into the shell and that what the shell writes comes out of it. The kernel is the one that
// installs the console mirror (the same one the serial sees) and the one that receives the bytes (docs/30, docs/50).
bool console_on();
void console_off();
bool console_on_now();

// ---- the host (0.190.188) ----
//
// **The other direction**: the board is the host and somebody else's keyboard writes into the system. The keys of that keyboard go
// through **the same path as the cable's bytes** (`shell::feed`), so that the prompt, the apps, the arrows, Ctrl+D and Escape are the
// same and there is not a second keyboard to maintain (docs/30, docs/50).
bool can_host();
// One of the devices that answered the scan, as the radio heard it.
struct Peer {
  uint8_t addr[6];
  uint8_t addr_type;
  char name[25];
  bool hid;
  int8_t rssi;
  uint16_t appearance;
  uint16_t service;
};
// **Scan and wait**: fills `out` and returns how many there are. It blocks the caller, so the prompt says so beforehand.
uint8_t host_scan(uint32_t ms, Peer* out, uint8_t cap);
// Bind to one of the devices from the last scan, by index, and wait for the keyboard to accept the subscription.
bool host_pair(uint8_t index);
bool host_connected();
// **Come back with the keyboard that was already there**, without scanning: the bonds live in the radio's store.
bool host_remembers();
// **Whether the other end has enabled the reports**: connected is not listened to, and the CCCD of each input characteristic is what says so.
// **Whether the other end is listening**, and since 0.191.0 you can ask for one of the two reports: `"keyboard"`, `"mouse"`, or `nullptr` for
// a «any of the two» (docs/30, docs/50).
bool reports_enabled(const char* which = nullptr);
bool host_reconnect();
// **Turn the host side on and off**, without offering ourselves as a keyboard.
bool host_on();
void host_off();
// **Whether anyone is listening on this side**: the radio can be started by the device, and that does not mean there is a host.
bool host_is_up();
// **Whether the radio is working for something, whichever side it is** (0.190.195, the owner: *«because the kRadio led only flashes if it is dev
// on… kRadio has to flash with bt on/off and that is it»*): the blue breath says the radio is doing something, and being a host is doing something.
bool radio_is_working();

// ---- what this board is, which is no longer chosen (0.191.0) ----
//
// **A keyboard and a mouse, always and at the same time** (the owner: *«and can't we announce both devices always? afterwards whether there is an app for
// keyboard or mouse is irrelevant»*): the map is the one of both reports with their IDs and it is never touched, so there is no word to
// choose nor face to change. What remains is the pointer (docs/30, docs/50).
// **Forget the other end** (0.191.2): a host keeps the report map it read when it paired and never reads it again, so
// that a map that has changed leaves a bond that parses what arrives with the old map. This erases the bonds of this side and
// closes the link; **removing the device from the other side's list is a job for a person** (docs/50).
void forget_the_device();
// **The keyboard and the mouse, one by one** (0.200.58, the owner: *«and enable/disable keyboard and mouse in dev mode»*): the report map
// carries both and does not change, so the switch says **whether this board writes on that side**. Turning the mouse off leaves
// the buttons go first, because a pressed button is a button the other side never releases (docs/30, docs/50).
bool keyboard_on();
bool set_keyboard_on(bool on);
bool mouse_on();
bool set_mouse_on(bool on);
bool move(int8_t dx, int8_t dy);
bool press(uint8_t buttons);
bool click(uint8_t buttons);
// The two doors a Lua page has to the mouse (0.190.204).
bool move_for_a_page(int dx, int dy);
bool click_for_a_page(const char* button);
uint8_t buttons();
void host_forget();
// **The five lights of the virtual keyboard** (bit 0 num, 1 caps, 2 scroll, 3 compose, 4 kana), as the other device left them.
uint8_t leds();
// **The mouse, if there is one**: where it is and which buttons it has. The cursor on the page is not here.
bool mouse_seen();
int16_t mouse_x();
int16_t mouse_y();
uint8_t mouse_buttons();
// **Install the key path**: the kernel is the one that knows about characters; the radio only gives it the eight bytes of the report.
void set_the_host_sink();

}  // namespace bt
}  // namespace kernel

#endif  // LUNOK_KERNEL_BLUETOOTH_H
