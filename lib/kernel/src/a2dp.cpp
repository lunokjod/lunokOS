// **The kernel's A2DP service** (0.200.75): the doors the interpreter calls and the one thing the kernel has to add —turning the
// sound off when the page that made it is gone—.
//
// **Why this is in the kernel and not the app**: the stack sends samples from its task and what makes a tone sound is a state of the
// device; an app that dies without stopping it would leave a hiss in an empty living room until someone unplugged the board. `poll()` looks
// whether there is a page in front and, if there is not, falls silent (docs/30, docs/50, docs/75).
#include "kernel/a2dp.h"

#include "hal/log.h"
#include "kernel/bluetooth.h"
#include "kernel/cfg.h"
#include "kernel/log.h"
#include "kernel/meter.h"
#include "kernel/power.h"
#include "kernel/shell.h"
#include "luabind/luabind.h"
#include "pal/pal.h"

namespace kernel {
namespace a2dp {
namespace {

hal::IA2dp* g_a2dp = nullptr;
// **Only once per silence**: the turn goes by ten times a second and one line per round would be a log that cannot be read
// (docs/30).
bool g_said_the_silence = false;
// **Who asked for the tone** (0.200.75, seen on the board): `bt tone 1000 1000` comes from the **prompt**, where there is no page in front, and
// the policy below silenced it on the first turn —the tone lasted zero—. What the rule means is «a tone must not outlive
// the app that made it sound», that is, what is remembered is who asked for it (docs/30, docs/50).
bool g_asked_by_a_page = false;

// **Who could make it sound and is no longer there**: `shell::app_running()` is the kernel's question, and an app that is there is not touched
// (docs/30, docs/50).
bool the_page_is_gone() { return !shell::app_running(); }

}  // namespace

bool start(const char* name) {
  if (g_a2dp == nullptr) return false;
  // **What it costs to switch it on, measured**: the whole vendor stack with the Classic and the A2DP, which is the figure that decides whether this
  // board can send sound (docs/30, docs/75).
  meter::Scope scope(meter::kRadioUp);
  const bool ok = g_a2dp->start(name);
  // **And if what it lacked was memory, a silent restart is asked for** (0.200.75, the owner: *«If when switching on bluetooth or wifi the
  // system runs out of memory, I want: that the system restarts without touching the screen … that starting the radio is tried again
  // as desired. If it is not possible, report that it cannot be brought up. … it applies to all the boards.»*): this sound source **is** the
  // Bluetooth of this band, so it goes through the same door as the keyboard of the ATOM —the restart is not done inside this call,
  // because there may be an app turn half done, but on the next turn— (docs/30, docs/50, docs/75).
  if (!ok && g_a2dp->last_refusal_was_memory()) {
    power::ask_for_a_silent_restart(power::Radio::kBluetooth);
    log_printf(pal::kLogWarn, "A2DP", "what it was missing is memory: the board is asked to start again and try once more");
  }
  return ok;
}

// **This band does the Bluetooth with the sound source and not with the keyboard** (0.200.75): the same chip is compiled with two radios, and this
// the one question that decides which of the two answers the switch of Settings, the second chance of a silent restart and the `bt` of the
// prompt (docs/30, docs/50).
bool is_the_bluetooth_radio() { return (g_a2dp != nullptr) && !bt::available(); }

void stop() {
  if (g_a2dp != nullptr) g_a2dp->stop();
}

bool is_on() { return (g_a2dp != nullptr) && g_a2dp->is_on(); }

bool discover(uint32_t ms) { return (g_a2dp != nullptr) && g_a2dp->discover(ms); }

uint8_t peer_count() { return (g_a2dp != nullptr) ? g_a2dp->peers(nullptr, 0) : 0; }

bool peer(uint8_t index, hal::A2dpPeer& out) {
  if (g_a2dp == nullptr) return false;
  // **One row and that is it**: the HAL gives the whole list, and asking for all of it for one row would be a copy of eight devices for every
  // line of a page (docs/30).
  hal::A2dpPeer rows[16];
  const uint8_t total = g_a2dp->peers(rows, 16);
  if (index >= total) return false;
  out = rows[index];
  return true;
}

bool connect(uint8_t index) { return (g_a2dp != nullptr) && g_a2dp->connect(index); }

bool connect_to(const char* name_or_address) { return (g_a2dp != nullptr) && g_a2dp->connect_to(name_or_address); }

void disconnect() {
  if (g_a2dp != nullptr) g_a2dp->disconnect();
}

bool connected() { return (g_a2dp != nullptr) && g_a2dp->connected(); }

const char* local_name() { return (g_a2dp != nullptr) ? g_a2dp->local_name() : ""; }

const char* peer_name() { return (g_a2dp != nullptr) ? g_a2dp->peer_name() : ""; }

const char* peer_address() { return (g_a2dp != nullptr) ? g_a2dp->peer_address() : ""; }

const char* state() { return (g_a2dp != nullptr) ? g_a2dp->state_word() : "off"; }

bool tone(uint32_t hz, uint32_t ms) {
  if (g_a2dp == nullptr) return false;
  g_said_the_silence = false;
  // **And it is said who asks for it**: a page (a Lua app) or the prompt, which has none (docs/30, docs/50).
  g_asked_by_a_page = shell::app_running();
  return g_a2dp->tone(hz, ms);
}

void silence() {
  if (g_a2dp != nullptr) g_a2dp->silence();
}

bool tone_playing() { return (g_a2dp != nullptr) && g_a2dp->tone_playing(); }

bool tune(const hal::A2dpStep* steps, uint8_t count) {
  if (g_a2dp == nullptr) return false;
  g_said_the_silence = false;
  g_asked_by_a_page = shell::app_running();
  return g_a2dp->tune(steps, count);
}

bool tune_playing() { return (g_a2dp != nullptr) && g_a2dp->tune_playing(); }

uint8_t volume() { return cfg::bt_volume(); }

// **The volume is saved and applied**: the driver says whether the number is one it can send, and what stays in the store is what it has
// accepted, so what a person chooses here is what will sound on the next boot (docs/30, docs/50, docs/70).
bool set_volume(uint8_t percent) {
  if ((g_a2dp != nullptr) && !g_a2dp->set_volume_percent(percent)) return false;
  return cfg::set_bt_volume(percent);
}

const char* last_error() { return (g_a2dp != nullptr) ? g_a2dp->last_error() : "this board cannot send sound"; }

void poll() {
  if (g_a2dp == nullptr) return;
  // **And the stream of the sound, closed when there is nothing left to say** (0.200.75): the stack's encoder holds the memory of the stream, and a
  // board that has stopped sending must give it back —a link that is up and silent costs the link and nothing else— (docs/50, docs/75).
  g_a2dp->poll_the_stream();
  // **A tone from the prompt has no page and must not silence itself**: it was asked for by a person who has `bt silence` in front of them, and what the
  // rule protects is the tone of an app that is no longer there (docs/30, docs/50).
  if (!g_asked_by_a_page || !the_page_is_gone()) {
    g_said_the_silence = false;
    return;
  }
  if (!g_a2dp->tone_playing()) return;
  g_a2dp->silence();
  if (!g_said_the_silence) {
    g_said_the_silence = true;
    log_printf(pal::kLogInfo, "A2DP", "the page that asked for the tone is gone: the tone is off");
  }
}

bool boot(hal::IPlatform& platform) {
  g_a2dp = platform.a2dp();
  // **What Lua can see**: one pointer per door and nothing more, and the whole table absent when there is no sound source —a call that is not
  // there is not a call that lies (docs/30).
  luabind::A2dpOps ops = {};
  if (g_a2dp != nullptr) {
    ops.available = &available;
    ops.start = &start;
    ops.stop = &stop;
    ops.is_on = &is_on;
    ops.discover = &discover;
    ops.peer_count = &peer_count;
    ops.peer = &peer;
    ops.connect = &connect;
    ops.connect_to = &connect_to;
    ops.disconnect = &disconnect;
    ops.connected = &connected;
    ops.peer_name = &peer_name;
    ops.peer_address = &peer_address;
    ops.state = &state;
    ops.tone = &tone;
    ops.silence = &silence;
    ops.tone_playing = &tone_playing;
    ops.volume = &volume;
    ops.set_volume = &set_volume;
    ops.last_error = &last_error;
  }
  luabind::set_a2dp_ops(ops);
  // **And the volume the person chose**, applied when the source is there: the driver starts at its twenty-five per cent and what rules is
  // el magatzem (docs/30, docs/70).
  if (g_a2dp != nullptr) (void)g_a2dp->set_volume_percent(cfg::bt_volume());
  return g_a2dp != nullptr;
}

bool available() { return g_a2dp != nullptr && g_a2dp->available(); }

bool last_refusal_was_memory() { return (g_a2dp != nullptr) && g_a2dp->last_refusal_was_memory(); }

// **The sound that comes out, counted by the driver** (1.0.2): the data callback of the source counts every buffer it fills, and the light of the board
// asks this number every turn to know whether there is data passing. **It is not a kernel counter**: what counts is whoever fills the
// buffer, which is the only thing that knows whether the sound really goes (docs/30, docs/50).
uint32_t fed_calls() { return (g_a2dp != nullptr) ? g_a2dp->fed_calls() : 0; }

}  // namespace a2dp
}  // namespace kernel
