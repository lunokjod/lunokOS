// **The name of this board, once for everybody** (0.190.215): the string the Bluetooth keyboard already used, here so that the mDNS
// name and whatever comes next do not invent a second one (docs/50).
#include "esp32/board_name.h"

#include <cstdio>
#include <cstring>

#include "esp_mac.h"

namespace hal {

void the_board_name(char* out, size_t cap) {
  if (out == nullptr || cap == 0) return;
  out[0] = '\0';
  // **The address comes from the eFuse and not from the stack** (0.190.197): `esp_read_mac` can be asked before anything has been synchronised —which is
  // exactly when it is needed, because the name has to be in place before the announcement—, and it is the Bluetooth one because it is the one the name has
  // used since the first day (docs/50).
  uint8_t addr[6] = {};
  if (esp_read_mac(addr, ESP_MAC_BT) != ESP_OK) {
    snprintf(out, cap, "lunokOS");
    return;
  }
  char long_name[32];
  snprintf(long_name, sizeof long_name, "lunokOS-%02X%02X", addr[4], addr[5]);
  // **The scan response of a keyboard is thirty-one bytes and the name goes there with two of header**: so twenty-nine is what
  // really fits, and the short one is what fits when the place is this (docs/50).
  const size_t kMostInAScanResponse = 29;
  if (strlen(long_name) <= kMostInAScanResponse && strlen(long_name) < cap) {
    snprintf(out, cap, "%s", long_name);
    return;
  }
  char short_name[16];
  snprintf(short_name, sizeof short_name, "lunok%02X%02X", addr[4], addr[5]);
  if (strlen(short_name) < cap) {
    snprintf(out, cap, "%s", short_name);
    return;
  }
  out[0] = '\0';
}

}  // namespace hal
