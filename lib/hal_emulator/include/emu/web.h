// **El servei web de l'emulador** (1.1.0): un servidor de debò en un socket del host, sense TLS, perquè un `curl` d'aquest PC
// pugui parlar amb la càmera de debò que és l'app. El que no modela és el xifrat (docs/47, docs/85).
#ifndef LUNOK_EMU_WEB_H
#define LUNOK_EMU_WEB_H

#include "hal/hal.h"

namespace emu {

// nullptr quan el model no escolta enlloc (`--web-port 0`).
hal::IWebServer* the_web_server();

// **El registre fals de l'mDNS** (docs/85): el 5353 del host és de l'avahi i no s'hi toca, o sigui que el model apunta el que
// s'anunciaria i el que es pregunta, sense cap paquet.
hal::IMdns* the_mdns();

}  // namespace emu

#endif  // LUNOK_EMU_WEB_H
