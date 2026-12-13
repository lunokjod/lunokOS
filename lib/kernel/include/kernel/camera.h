// **The system camera** (1.1.0): who has it open, for how long, and when it sleeps. The HAL only knows how to make a frame; the
// one that decides when one is asked for, who can ask for it and how not to drain the cell is from here (docs/30, docs/47, docs/75).
#ifndef LUNOK_KERNEL_CAMERA_H
#define LUNOK_KERNEL_CAMERA_H

#include <stddef.h>
#include <stdint.h>

#include "hal/hal.h"

namespace kernel {
namespace camera {

// Starts the Lua doors and reads the board once. Idempotent.
void boot();

// Whether this board has a camera and the build carries it.
bool available();
const char* sensor();
bool ready();

// **Open it with a size and a quality** and leave it open. It is what the web service does before the first frame and what
// `camera.begin` does from Lua: the sensor takes time and does not open at every photo (docs/47).
bool begin(hal::CameraSize size, uint8_t quality);
// **Why it did not open**, when it did not open: the driver code and who answers on the bus (1.1.5, docs/47). Empty if all is well.
const char* why();
bool is_open();
hal::CameraSize size();
uint8_t quality();

// **A handed-over frame**, for the web service: whoever asks for it has to give it back with `release()` even if the send fails.
bool frame(hal::CameraFrame& out, uint32_t timeout_ms);
void release();

bool set(hal::CameraKnob knob, int32_t value);
bool get(hal::CameraKnob knob, int32_t& value);
bool flash(bool on);
// Put the sensor to sleep now (and not in a minute).
void sleep_now();

// **The sleep clock** (1.1.0): the kernel calls it at every turn with the monotonic millisecond. When nobody has asked
// for anything for `idle_ms`, the sensor turns off and the 270 mAh cell does not drain staring at a wall (docs/47, docs/75).
void tick(int64_t now_ms);
void set_idle_ms(uint32_t ms);
uint32_t idle_ms();
bool asleep();

// How many photos have been taken since boot, which is what `/status/` shows.
uint32_t pictures();

}  // namespace camera
}  // namespace kernel

#endif  // LUNOK_KERNEL_CAMERA_H
