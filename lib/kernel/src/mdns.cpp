// **The announcement of the board** (1.1.0): the Lua door and the real name. The protocol belongs to the HAL (`IMdns`, which is the component
// of Espressif on the board and a fake register on the emulator); what is here is **which name** is said and that it never announces the
// key of a camera (docs/30, docs/47).
#include "kernel/mdns.h"

#include <string.h>

#include "hal/hal.h"
#include "kernel/log.h"
#include "pal/pal.h"

namespace kernel {
namespace mdns {
namespace {

// **The board is asked every time**, like the camera and the server (camera.cpp, web.cpp, docs/47).
hal::IMdns* the_mdns() { return hal::platform().mdns(); }

bool op_available() { return available(); }

// **The name is not invented**: if the app does not give one, it is the one of this board (`sys.name()`, the one of the Bluetooth keyboard) and that is it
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
  // **The key is never announced** (docs/47): what travels in a TXT is read by anyone on the same network, and a
  // key that has been announced is a key that no longer protects anything.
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

}  // namespace mdns
}  // namespace kernel
