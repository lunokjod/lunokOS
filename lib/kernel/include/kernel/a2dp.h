// **El servei d'A2DP del nucli** (0.200.75): el que una app pot demanar de la ràdio que envia so, i el que el sistema li dona.
//
// És prim a propòsit —el xip i la pila són del HAL i la política de quin to sona és de l'app— i té una feina que no és del driver:
// **no deixar l'altaveu sonant quan l'app que el va fer sonar ja no hi és**. Una ràdio que envia xiu-xius a un saló buit és pitjor
// que una ràdio encesa, i el torn del nucli ho atura (docs/30, docs/50).
#ifndef LUNOK_KERNEL_A2DP_H
#define LUNOK_KERNEL_A2DP_H

#include <stdint.h>

#include "hal/hal.h"

namespace kernel {
namespace a2dp {

// Installs what Lua may ask for. False on a board with no source, i llavors la taula `a2dp` no existeix i una app ho pot
// preguntar sense demanar perdó (docs/30, docs/50).
bool boot(hal::IPlatform& platform);

// Si aquesta placa porta la font de so.
bool available();

// **Si la ràdio d'aquesta banda és aquesta i no el teclat** (0.200.75): the same chip is compiled with two radios, i aquesta és la pregunta
// que fa el commutador dels ajustos, la segona oportunitat d'un reinici en silenci i el `bt` del prompt (docs/30, docs/50).
bool is_the_bluetooth_radio();

// **Si el que va refusar l'últim `start` va ser la memòria** (0.200.75): el que separa una placa que ha d'arrencar de nou d'una ràdio amb
// una averia (docs/50, docs/75).
bool last_refusal_was_memory();
// **Quants cops la pila ha demanat mostres** (1.0.2): el que el llum de la placa llegeix per parpellejar mentre sona (docs/30, docs/50).
uint32_t fed_calls();

// **El repòs quan l'app que el va fer sonar ja no hi és**: the tone goes off and the link is left as it was —the speaker keeps
// being paired, which is what a person expects— (docs/30, docs/50).
void poll();

// Les portes que el pont fa servir, amb el seu mesurador quan en tenen un.
bool start(const char* name);
void stop();
bool is_on();
bool discover(uint32_t ms);
uint8_t peer_count();
bool peer(uint8_t index, hal::A2dpPeer& out);
bool connect(uint8_t index);
bool connect_to(const char* name_or_address);
void disconnect();
bool connected();
const char* local_name();
const char* peer_name();
const char* peer_address();
const char* state();
bool tone(uint32_t hz, uint32_t ms);
void silence();
// **Una melodia, que camina la tasca del so** (0.200.77): the list is copied by the driver and the call returns at once, o sigui que el
// prompt no s'espera vuit segons (docs/30, docs/50).
bool tune(const hal::A2dpStep* steps, uint8_t count);
bool tune_playing();
// **El volum, en tants per cent** (0.200.80): desat al magatzem com el commutador del Bluetooth, perquè és una decisió de la persona i no
// un número del driver. El que el driver refusa no es desa (docs/30, docs/50).
uint8_t volume();
bool set_volume(uint8_t percent);
bool tone_playing();
const char* last_error();

}  // namespace a2dp
}  // namespace kernel

#endif  // LUNOK_KERNEL_A2DP_H
