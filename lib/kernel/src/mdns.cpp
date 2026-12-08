// **L'anunci de la placa** (1.1.0): la porta de Lua i el nom de debò. El protocol és del HAL (`IMdns`, que és el component
// d'Espressif a la placa i un registre fals a l'emulador); el que hi ha aquí és **quin nom** es diu i que no s'anunciï mai la
// clau d'una càmera (docs/30, docs/47).
#include "kernel/mdns.h"

#include <string.h>

#include "hal/hal.h"
#include "kernel/log.h"
#include "pal/pal.h"

namespace kernel::mdns {
namespace {

hal::IMdns* the_mdns() {
  static hal::IMdns* checked = nullptr;
  static bool asked = false;
  if (!asked) {
    asked = true;
    checked = hal::platform().mdns();
  }
  return checked;
}

bool op_available() { return available(); }

// **El nom no s'inventa**: si l'app no en dona cap, és el d'aquesta placa (`sys.name()`, el del teclat de Bluetooth) i prou
// (docs/47).
bool op_start(const char* host) {
  hal::IMdns* service = the_mdns();
  if (service == nullptr) return false;
  char name[32] = {0};
  if (host != nullptr && host[0] != '\0') {
    snprintf(name, sizeof name, "%s", host);
  } else {
    hal::board_name(name, sizeof name);
  }
  return service->mdns_start(name);
}

bool op_stop() {
  hal::IMdns* service = the_mdns();
  return (service != nullptr) && service->mdns_stop();
}

bool op_is_on() {
  hal::IMdns* service = the_mdns();
  return service != nullptr && service->mdns_is_on();
}

const char* op_host() {
  hal::IMdns* service = the_mdns();
  return (service != nullptr) ? service->mdns_host() : "";
}

bool op_service(const char* type, const char* proto, uint16_t port, const char* const* keys,
                const char* const* values, uint32_t count) {
  hal::IMdns* service = the_mdns();
  if (service == nullptr) return false;
  if (count > hal::kMdnsTxtMax) count = hal::kMdnsTxtMax;
  // **La clau no s'anuncia mai** (docs/47): el que viatja en un TXT el llegeix qualsevol que estigui a la mateixa xarxa, i una
  // clau anunciada és una clau que ja no protegeix res.
  for (uint32_t i = 0; i < count; ++i) {
    if (keys[i] == nullptr) continue;
    if (strcmp(keys[i], "key") == 0) return false;
  }
  return service->mdns_add(type, proto, port, keys, values, count);
}

bool op_find(const char* type, const char* proto, uint32_t timeout_ms, int32_t& count) {
  hal::IMdns* service = the_mdns();
  if (service == nullptr) return false;
  return service->mdns_find(type, proto, timeout_ms, count);
}

bool op_found(uint32_t index, luabind::MdnsFound& out) {
  hal::IMdns* service = the_mdns();
  if (service == nullptr) return false;
  hal::MdnsFound found;
  if (!service->mdns_found(index, found)) return false;
  snprintf(out.name, sizeof out.name, "%s", found.name);
  snprintf(out.host, sizeof out.host, "%s", found.host);
  snprintf(out.address, sizeof out.address, "%s", found.address);
  out.port = found.port;
  snprintf(out.txt, sizeof out.txt, "%s", found.txt);
  return true;
}

}  // namespace

void boot() {
  luabind::MdnsOps ops = {};
  ops.available = &op_available;
  ops.start = &op_start;
  ops.stop = &op_stop;
  ops.is_on = &op_is_on;
  ops.host = &op_host;
  ops.service = &op_service;
  ops.find = &op_find;
  ops.found = &op_found;
  luabind::set_mdns_ops(ops);
}

bool available() { return the_mdns() != nullptr && the_mdns()->mdns_present(); }
bool start(const char* host) { return op_start(host); }
bool stop() { return op_stop(); }
bool is_on() { return op_is_on(); }

}  // namespace kernel::mdns
