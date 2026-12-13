// **The radio that only listens, told to the kernel** (0.192.49). The driver is the HAL's and the chip knows nothing about Lua; here is
// what an app can ask for, the counters of what it costs and the door that stops an app that has crashed from leaving the chip
// listening for ever (docs/30, docs/50).
#include "kernel/lora.h"

#include "kernel/meter.h"
#include "hal/log.h"
#include "pal/pal.h"

#include "luabind/luabind.h"

namespace kernel {
namespace lora {
namespace {

hal::ILora* g_lora = nullptr;
// **Whether the radio is listening and for whom** (0.192.49): `true` means the chip is receiving and there has to be an
// interpreter that cares. When there is none, the turn puts it to rest and says it once: a radio lit by an app that
// no longer exists is power that someone pays for and nobody asked for (docs/30, docs/50).
bool g_listening = false;
bool g_said_the_orphan = false;

}  // namespace

// **The doors, with the kernel's counter**: a LoRa measurement costs a chip mode change and what has to tell the price
// is the same meter that times the screen and the card (docs/30, docs/95).
bool begin() {
  if (g_lora == nullptr) return false;
  return g_lora->begin();
}

bool set_frequency(uint32_t hz) {
  if (g_lora == nullptr) return false;
  return g_lora->set_frequency(hz);
}

uint32_t frequency() { return (g_lora != nullptr) ? g_lora->frequency() : 0; }

bool set_reception(const hal::LoraConfig& config) {
  if (g_lora == nullptr) return false;
  return g_lora->set_reception(config);
}

bool listen(uint32_t timeout_ms) {
  if (g_lora == nullptr) return false;
  meter::Scope scope(meter::kLoraListen);
  if (!g_lora->listen(timeout_ms)) return false;
  g_listening = true;
  g_said_the_orphan = false;
  return true;
}

bool sniff() {
  if (g_lora == nullptr) return false;
  meter::Scope scope(meter::kLoraSniff);
  if (!g_lora->sniff()) return false;
  g_listening = true;
  g_said_the_orphan = false;
  return true;
}

int32_t rssi_dbm10() { return (g_lora != nullptr) ? g_lora->rssi_dbm10() : 0; }

bool poll_packet(hal::LoraPacket& packet) {
  if (g_lora == nullptr) return false;
  meter::Scope scope(meter::kLoraPoll);
  return g_lora->poll(packet);
}

bool idle() {
  if (g_lora == nullptr) return false;
  g_listening = false;
  return g_lora->idle();
}

bool sleep() {
  if (g_lora == nullptr) return false;
  g_listening = false;
  return g_lora->sleep();
}

bool caps(hal::LoraCaps& out) {
  if (g_lora == nullptr) return false;
  out = g_lora->caps();
  return true;
}

const char* last_error() { return (g_lora != nullptr) ? g_lora->last_error() : "this board has no radio"; }

bool boot(hal::IPlatform& platform) {
  g_lora = platform.lora();
  // **What Lua can see**: one pointer per door and nothing more, and the whole table absent when there is no radio —a call that is
  // not there is not a call that lies (docs/30).
  luabind::LoraOps ops = {};
  if (g_lora != nullptr) {
    ops.caps = &caps;
    ops.begin = &begin;
    ops.frequency_set = &set_frequency;
    ops.frequency_get = &frequency;
    ops.reception_set = &set_reception;
    ops.listen = &listen;
    ops.sniff = &sniff;
    ops.rssi = &rssi_dbm10;
    ops.poll = &poll_packet;
    ops.idle = &idle;
    ops.sleep = &sleep;
    ops.last_error = &last_error;
  }
  luabind::set_lora_ops(ops);
  return g_lora != nullptr;
}

bool available() { return g_lora != nullptr; }

// **A radio lit with no owner** (0.192.49): the interpreter is the only thing that can ask for a packet, which means that if
// there is none and the chip is receiving, someone died without closing it. It is put to rest and said once —a log that
// fills up every turn would be worse than silence (docs/30, docs/50).
void poll() {
  if (g_lora == nullptr || !g_listening) return;
  if (luabind::running()) return;
  (void)g_lora->idle();
  g_listening = false;
  if (!g_said_the_orphan) {
    g_said_the_orphan = true;
    // The line says what happened and not who did it, because the app that did it is gone (docs/30).
    hal::logf(pal::kLogInfo, "LORA", "the radio was left listening by an app that is gone: it goes to rest");
  }
}

}  // namespace lora
}  // namespace kernel
