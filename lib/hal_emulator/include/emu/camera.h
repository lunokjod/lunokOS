// **The camera of the emulator** (1.1.0): a fake sensor with a real JPEG inside, so that the whole path of the web service is
// pugui provar al PC (docs/47, docs/85).
#ifndef LUNOK_EMU_CAMERA_H
#define LUNOK_EMU_CAMERA_H

#include "hal/hal.h"

namespace emu {

// nullptr when the model does not have one or when `--no-camera` says so, which is what the real board answers.
hal::ICamera* the_camera();

}  // namespace emu

#endif  // LUNOK_EMU_CAMERA_H
