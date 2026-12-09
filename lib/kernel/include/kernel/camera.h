// **La càmera del sistema** (1.1.0): qui la té oberta, quanta estona, i quan s'adorm. El HAL només sap fer un fotograma; el
// que decideix quan es demana, qui pot demanar-lo i com no buidar la cel·la és d'aquí (docs/30, docs/47, docs/75).
#ifndef LUNOK_KERNEL_CAMERA_H
#define LUNOK_KERNEL_CAMERA_H

#include <stddef.h>
#include <stdint.h>

#include "hal/hal.h"

namespace kernel {
namespace camera {

// Engega les portes de Lua i llegeix la placa una vegada. Idempotent.
void boot();

// Si aquesta placa té càmera i el build la porta.
bool available();
const char* sensor();
bool ready();

// **Obrir-la amb una mida i una qualitat** i deixar-la oberta. És el que fa el servei web abans del primer fotograma i el que
// fa `camera.begin` des de Lua: el sensor triga i no s'obre a cada foto (docs/47).
bool begin(hal::CameraSize size, uint8_t quality);
// **Per què no s'ha obert**, quan no s'ha obert: el codi del driver i qui contesta al bus (1.1.5, docs/47). Buit si tot va bé.
const char* why();
bool is_open();
hal::CameraSize size();
uint8_t quality();

// **Un fotograma cedit**, per al servei web: qui el demana l'ha de tornar amb `release()` encara que l'enviament falli.
bool frame(hal::CameraFrame& out, uint32_t timeout_ms);
void release();

bool set(hal::CameraKnob knob, int32_t value);
bool get(hal::CameraKnob knob, int32_t& value);
bool flash(bool on);
// Adormir el sensor ara (i no pas d'aquí a un minut).
void sleep_now();

// **El rellotge de la son** (1.1.0): el nucli ho crida a cada torn amb el mil·lisegon monotònic. Quan fa `idle_ms` que ningú
// no demana res, el sensor s'apaga i la cel·la de 270 mAh no es buida mirant una paret (docs/47, docs/75).
void tick(int64_t now_ms);
void set_idle_ms(uint32_t ms);
uint32_t idle_ms();
bool asleep();

// Quantes fotos s'han fet des del boot, que és el que `/status/` ensenya.
uint32_t pictures();

}  // namespace camera
}  // namespace kernel

#endif  // LUNOK_KERNEL_CAMERA_H
