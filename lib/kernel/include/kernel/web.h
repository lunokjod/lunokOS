// **El servei web del sistema** (1.1.0): la clau, els camins de dins i el pompat de les rutes de l'app.
//
// El que no hi ha aquí és el maquinari: el servidor és del HAL (`IWebServer`, que és `esp_https_server` a la placa i un socket
// del host a l'emulador) i la foto és de la càmera (`ICamera`). Aquest fitxer és **la política**: qui pot demanar, què es
// contesta i què passa quan la petició és d'una pàgina de l'app (docs/30, docs/47).
#ifndef LUNOK_KERNEL_WEB_H
#define LUNOK_KERNEL_WEB_H

#include <stddef.h>
#include <stdint.h>

#include "hal/hal.h"
#include "luabind/luabind.h"

namespace kernel {
namespace web {

// Engega les portes de Lua. Idempotent.
void boot();

bool available();
bool secure();

// **Arrencar-ho amb la clau d'una URL**: el que l'app ha decidit, i el nucli no en genera cap de seu. `path` és on es desarà
// la clau el dia que es canviï (`/rotate_key/`), o nullptr si no s'ha de desar enlloc (docs/47).
bool start(uint16_t port, const char* key, const char* path);
bool stop();
bool is_on();
bool status(luabind::WebStatus& out);

// **El rellotge dels intents dolents**: el nucli ho crida a cada torn, i és el que torna a obrir un client que havia encertat
// massa poc (docs/47).
void tick(int64_t now_ms);

}  // namespace web
}  // namespace kernel

#endif  // LUNOK_KERNEL_WEB_H
