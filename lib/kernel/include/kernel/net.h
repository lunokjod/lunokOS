// The network, as the kernel runs it: one attempt at a time, never a wait.
//
// The radio belongs to the board (hal::INet) and the deadline belongs here: the
// kernel asks how the association is going in every turn and gives the app its
// answer as a promise (docs/30, docs/50).
#ifndef LUNOK_KERNEL_NET_H
#define LUNOK_KERNEL_NET_H

#include <stdint.h>

#include "hal/hal.h"
#include "luabind/luabind.h"

namespace kernel {
namespace net {

// Remembers the board's network (nullptr when it has none) and installs the
// operations the interpreter calls.
void boot(hal::IPlatform& platform);

// True when this board has a radio at all.
bool available();

// Hands the network to the board from outside: the access point goes up and the
// person gives it the name and the password with the Espressif app. When the
// board has them, the association is started with what it stored, so the answer
// means what a person expects: **on the network**. False when nothing started,
// and then nothing will be answered (docs/50).
bool provision(const char* pop, const char* service_name, hal::ProvTransport transport,
                uint32_t timeout_ms);

// True when the board already knows a network.
bool provisioned();

// Forgets the stored network.
bool forget();

// **The wifi radio, on and off** (0.190.221, the owner: *«for now these buttons are to turn radios off and on»*). What
// this system does with the network is **use it and let it go** —a task, not a state—, and that is still the case; what is here is the
// person's switch, which does not mean «connected» but «the radio can work»: turning it on installs the driver if it was not there yet and
// starts the station, and turning it off stops the driver and lets go of whatever there was (docs/30, docs/50).
bool radio_on();
bool radio_off();
bool radio_is_on();
// **Whether the radio's last refusal was for lack of memory** (0.200.72): `ESP_ERR_NO_MEM` is exact here, and the retry after a
// silent restart says which of the two things happened (docs/50, docs/75).
bool last_refusal_was_memory();

// Drops whatever is going on: the app that asked is gone and nobody wants the
// answer any more (docs/30).
void cancel_public();

// Called once per turn by the kernel: watches the state, enforces the deadline
// and hands the answer to whoever asked (docs/30).
void poll();

// A command of the shell is not an app and has no promise: it starts a job and
// hears the answer here, in its own turn. An app and a command never run
// together, so there is one answer and one waiter (docs/30).
typedef void (*Done)(bool ok, const char* code, uint32_t count);
void set_done(Done done);

// True while a job is running, so the shell knows a prompt is not due yet.
bool busy();
// **The three seconds of margin, and what a test can shorten** (0.197.0): the radio is closed three seconds after the last job, and a suite
// that had to wait for them to see it is a suite nobody runs; this door is the one that makes it short (docs/75, docs/85).
void set_the_quiet_ms(uint32_t ms);
uint32_t the_quiet_ms();

// **The two questions the system bar asks** (0.189.56, and they are facts and not a summary): whether the clock is being
// synchronised right now —`net.ntp` in the air, which is the hourglass of the bar— and whether a provisioning is running
// **over the Bluetooth radio** and not over the access point, which is the rune. The rest of the bar's icons read the state
// that is already here: the fan is `state() != 0` (the radio is on, whatever it is doing) and the mark of the port is the
// cable, which is the kernel's `serial` and the charge of the battery (docs/30, docs/50).
bool syncing_clock();
bool over_bluetooth();

// What the radio is doing, in one word ("scanning", "connecting", "provisioning"
// or "idle"): a command that finds it busy can say what it is waiting for instead
// of a "busy" with no subject (docs/30).
const char* busy_with();

// The scan fills a table the shell reads entry by entry: the count answers in
// the callback above and the entries are read afterwards, so nothing is copied
// twice (docs/30, docs/50).
bool scan_start(uint32_t timeout_ms);
bool scan_record(uint32_t index, char* ssid, size_t cap, int32_t& rssi);

// Stores a network and starts the round for it, or connects with the list the
// board keeps. Both answer in the callback above (docs/50).
bool add_network(const char* ssid, const char* pass, uint32_t timeout_ms);
bool connect_stored(uint32_t timeout_ms);
// **The turn begun by a network and not by the pointer** (`wifi connect <ssid>`): the name is empty for the pointer (docs/50).
bool connect_named(const char* ssid, uint32_t timeout_ms);

// ---------------------------------------------------------------- the networks the board knows
// **A circular list and a pointer** (0.200.47, the owner: *«let it connect to the first one that works for it, the list has to have a
// "pointer" that points to the last one that has worked»*): the board keeps a handful of networks —eight— and the name of the one
// that answered last, so the connection starts with that one and the rest are gone through a single time.
uint8_t network_count();
bool network_at(uint8_t index, char* ssid, size_t cap);
// **The whole pair of one of the list** (0.200.49, the owner: *«I want it with the rest of the wifis and like any other one. I want
// the key too»*): the key is a field of a network like its name, so the one that shows them has to be able to say both.
bool network_at(uint8_t index, char* ssid, size_t cap, char* pass, size_t pass_cap);
// The index of the one that worked last, or -1. It is the whole memory of the list (docs/50).
int8_t network_last();
// Adds or updates one and answers where it is, or -1 when the name cannot be kept (docs/50).
int8_t network_add(const char* ssid, const char* pass);
// One network by name, or all of them when the name is empty (docs/30). The second is the command, which answers in the
// callback above like the rest.
bool network_forget(const char* ssid);
bool forget_named(const char* ssid);

// The network the radio has in its own copy, for the shell to show it (docs/50).
bool stored_ssid(char* out, size_t cap);

// Sets the clock from a time server. It goes through the same queue, so it waits
// its turn like everything else, and it does **not** keep the radio on (docs/60).
bool ntp(const char* server, uint32_t timeout_ms);

// Downloads a page through the queue. It brings the network up by itself (with
// what the board has stored), lets go of it when it is done, and the answer is
// the status and the body of the page (docs/30). The refusal says which way it
// did not start, because a busy radio and an address that does not fit are not
// the same mistake.
luabind::NetRefuse http_get(const char* url, uint32_t max_bytes, uint32_t timeout_ms);

// The same page, with **a file for the case in which it does not fit**: the body that grows past
// `max_bytes` goes to `spill_path` from its first byte, and the whole page can be worked with
// afterwards. A page that fits never touches the volume (docs/30).
luabind::NetRefuse http_get_spill(const char* url, uint32_t max_bytes, const char* spill_path,
                                  uint32_t timeout_ms);

// A page that is only wanted on a volume: no bytes are held in memory and the file has the whole page,
// however long it is. It is the prompt's call and a person writes on any drive that is mounted writable;
// an app goes through `http.download`, which is the same page under the write policy of docs/70
// (docs/30, docs/75).
luabind::NetRefuse http_download(const char* url, const char* path, uint32_t timeout_ms);

// **Una ordre i prou** (0.199.3): a POST with no body, which is what a media server's commands are —`PlayPause`, `Seek`,
// `ToggleMute`—. The answer is a status and a few bytes of body, and the rest of the road is the one of a page: the queue,
// the network brought up and let go, and the deadline (docs/30).
luabind::NetRefuse http_post(const char* url, uint32_t timeout_ms, bool person);

// **A POST that carries something** (26/12/2026, the DeepSeek chat): the body —a JSON of a chat— and the headers that an
// API asks for —`Authorization` and `Content-Type`—. `http_post` above is the order of a media server, which carries
// nothing; this one is the door that a language model needs (docs/30, docs/50).
luabind::NetRefuse http_send(const char* url, const char* body, uint32_t body_len, const char* const* header_names,
                             const char* const* header_values, uint8_t header_count, uint32_t max_bytes,
                             uint32_t timeout_ms);

// The answer of the page that has just arrived. Valid while the answer is being
// given and no longer: the shell prints it there, the interpreter copies it into a
// string, and the buffer goes back to the board right after (docs/75).
int http_status();
const char* http_body(uint32_t& len);

// True when the page went to a file instead of the heap, and where it is. Valid while the answer is
// being given, like the body above (docs/30).
bool http_saved();
const char* http_saved_path();

// The longest address the queue can carry, in bytes. A longer one is refused, and
// never cut: half an address is a page nobody asked for (docs/30).
uint32_t http_url_cap();

// True when the station is associated **and** addressed. A time server needs a
// network, and so does a page: asking one without this is asking the radio to
// shout into nothing (docs/60).
bool is_up();

// Drops whatever is running and takes the radio off the network. It is the only
// way back out of a connection that nobody asked to keep (docs/30, docs/75).
void stop();

// Stands for hal::NetState as a number, so the interpreter keeps knowing nothing
// about the HAL.
uint8_t state();

// The same state as a word ("off", "connecting", "up", "failed"), for a person
// reading the console: `state: 2` said nothing (docs/30).
const char* state_name();

}  // namespace net
}  // namespace kernel

#endif  // LUNOK_KERNEL_NET_H
