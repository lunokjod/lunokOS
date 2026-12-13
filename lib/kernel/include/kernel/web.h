// **The system's web service** (1.1.0): the key, the paths inside and the pumping of the app's routes.
//
// What is not here is the hardware: the server is the HAL's (`IWebServer`, which is `esp_https_server` on the board and a socket
// on the emulator's host) and the picture is the camera's (`ICamera`). This file is **the policy**: who may ask, what is
// answered and what happens when the request is from one of the app's pages (docs/30, docs/47).
#ifndef LUNOK_KERNEL_WEB_H
#define LUNOK_KERNEL_WEB_H

#include <stddef.h>
#include <stdint.h>

#include "hal/hal.h"
#include "luabind/luabind.h"

namespace kernel {
namespace web {

// Starts the doors of Lua. Idempotent.
void boot();

bool available();
bool secure();

// **Starting it with a key from a URL**: what the app has decided, and the kernel does not generate one of its own. `path` is where it will be saved
// the key the day it is changed (`/rotate_key/`), or nullptr if it must not be saved anywhere (docs/47).
bool start(uint16_t port, const char* key, const char* path);
bool stop();
bool is_on();
bool status(luabind::WebStatus& out);

// **The clock of the bad attempts**: the kernel calls it on every turn, and it is what opens again a client that had got it right
// massa poc (docs/47).
void tick(int64_t now_ms);

}  // namespace web
}  // namespace kernel

#endif  // LUNOK_KERNEL_WEB_H
