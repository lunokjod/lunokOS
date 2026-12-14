// **The web service of the emulator** (1.1.0): a real server on a socket of the host, without TLS, so that a `curl` of this PC
// can talk to the real camera that the app is. What it does not model is the encryption (docs/47, docs/85).
#ifndef LUNOK_EMU_WEB_H
#define LUNOK_EMU_WEB_H

#include "hal/hal.h"

namespace emu {

// nullptr when the model listens nowhere (`--web-port 0`).
hal::IWebServer* the_web_server();

// **The fake registry of the mDNS** (docs/85): port 5353 of the host belongs to avahi and is not touched, so the model records what
// would be announced and what is asked, with no packet at all.
hal::IMdns* the_mdns();

}  // namespace emu

#endif  // LUNOK_EMU_WEB_H
