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

// **La ràdio del wifi, encesa i apagada** (0.190.221, l'amo: *«de moment aquests botons son per apagar i encendre radios»*). El que fa
// aquest sistema amb la xarxa és **usar-la i deixar-la anar** —una tasca, no un estat—, i això continua essent així; el que hi ha aquí és el
// commutador de la persona, que no vol dir «connectat» sinó «la ràdio pot treballar»: encendre-la instal·la el driver si encara no hi era i
// arrenca l'estació, i apagar-la atura el driver i deixa anar el que hi hagués (docs/30, docs/50).
bool radio_on();
bool radio_off();
bool radio_is_on();
// **Si l'última negativa de la ràdio va ser per falta de memòria** (0.200.72): `ESP_ERR_NO_MEM` is exact here, and the retry after a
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
// **Els tres segons de marge, i el que una prova pot escurçar** (0.197.0): the radio is closed three seconds after the last job, i una suite
// que hagués d'esperar-los per veure-ho és una suite que ningú no corre; aquesta porta és la que la fa curta (docs/75, docs/85).
void set_the_quiet_ms(uint32_t ms);
uint32_t the_quiet_ms();

// **Les dues preguntes que la barra del sistema fa** (0.189.56, i són fets i no un resum): whether the clock is being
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
// **La volta començada per una xarxa i no pel punter** (`wifi connect <ssid>`): the name is empty for the pointer (docs/50).
bool connect_named(const char* ssid, uint32_t timeout_ms);

// ---------------------------------------------------------------- the networks the board knows
// **Una llista circular i un punter** (0.200.47, l'amo: *«que connecti a la primera que li funcioni, la llista ha de tenir un
// "punter" que apunti a l'ultima que ha funcionat»*): the board keeps a handful of networks —eight— and the name of the one
// that answered last, o sigui que la connexió es comença per aquella i es recorre la resta un sol cop.
uint8_t network_count();
bool network_at(uint8_t index, char* ssid, size_t cap);
// **El parell sencer d'una de la llista** (0.200.49, l'amo: *«jo la vull amb la resta de les wifis i com unaltre qualsevol. Vull
// també la clau»*): the key is a field of a network like its name, o sigui que el que les ensenya les ha de poder dir totes dues.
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
