// **La càmera de l'emulador** (1.1.0): un sensor de mentida amb un JPEG de debò dins, perquè el camí sencer del servei web es
// pugui provar al PC (docs/47, docs/85).
#ifndef LUNOK_EMU_CAMERA_H
#define LUNOK_EMU_CAMERA_H

#include "hal/hal.h"

namespace emu {

// nullptr quan el model no en té o quan `--no-camera` ho diu, que és el que contesta la placa de debò.
hal::ICamera* the_camera();

}  // namespace emu

#endif  // LUNOK_EMU_CAMERA_H
