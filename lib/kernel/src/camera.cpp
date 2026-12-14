// **The system's camera** (1.1.0): a single instance, open when somebody wants it and asleep when not. What is here is the
// policy —who commands, how long it takes to fall asleep, how many times it has been asked for— and the hardware belongs to the HAL (docs/47, docs/50).
#include "kernel/camera.h"

#include "kernel/cfg.h"

#include "kernel/log.h"
#include "luabind/luabind.h"
#include "pal/pal.h"

namespace kernel {
namespace camera {
namespace {

// **The board is asked every time and the answer is not saved** (1.1.23): the HAL already has its driver in a `static`
// —`esp32_camera_with` makes it once— and what this function saved was a second cache that said the same
// for ever. In the emulator the model commands and the suite changes one per case: an answer saved when the board was
// an answer saved on the ATOM left the TimerCamera without a `camera` table (measured, 9/12, and it was the red of three cases of docs/47).
hal::ICamera* the_camera() { return hal::platform().camera(); }

bool g_open = false;
hal::CameraSize g_size = hal::CameraSize::kSVGA;
uint8_t g_quality = 12;
uint32_t g_pictures = 0;
bool g_frame_out = false;
int64_t g_last_use_ms = 0;
uint32_t g_idle_ms = 60 * 1000;
bool g_asleep = false;

// ---- the doors, in the kernel's vocabulary and with no Lua in between (docs/20, docs/30) ----

bool op_available() { return available(); }

const char* op_sensor() { return sensor(); }

bool op_begin(const char* size, int32_t quality) {
  hal::CameraSize wanted = g_size;
  if (size != nullptr) {
    if (!hal::camera_size_from_name(size, wanted)) return false;
  }
  const int32_t asked = (quality >= 0 && quality <= 63) ? quality : static_cast<int32_t>(g_quality);
  return begin(wanted, static_cast<uint8_t>(asked));
}

bool op_ready() { return ready(); }
bool op_is_open() { return is_open(); }

bool op_set(const char* knob, int32_t value) {
  hal::CameraKnob named = hal::CameraKnob::kQuality;
  if (!hal::camera_knob_from_name(knob, named)) return false;
  int32_t low = 0;
  int32_t high = 0;
  hal::camera_knob_range(named, low, high);
  if (value < low || value > high) return false;
  return set(named, value);
}

bool op_get(const char* knob, int32_t& value) {
  hal::CameraKnob named = hal::CameraKnob::kQuality;
  if (!hal::camera_knob_from_name(knob, named)) return false;
  return get(named, value);
}

bool op_flash(bool on) { return flash(on); }
void op_sleep() { sleep_now(); }
uint32_t op_pictures() { return pictures(); }

bool op_status(luabind::CameraOps::Status& out) {
  out.camera = available();
  out.ready = ready();
  out.open = is_open();
  out.asleep = asleep();
  out.size = hal::camera_size_name(g_size);
  out.quality = g_quality;
  out.pictures = g_pictures;
  out.idle_ms = g_idle_ms;
  return out.camera;
}

}  // namespace

void boot() {
  // **What the board remembers** (1.1.1, docs/47): `cfg::boot` has already read the NVS when the kernel gets here (kernel.cpp), so
  // the sensor's sleep is born with the person's value and not with the factory one.
  set_idle_ms(static_cast<uint32_t>(kernel::cfg::camera_idle_seconds()) * 1000);
  luabind::CameraOps ops = {};
  ops.available = &op_available;
  ops.sensor = &op_sensor;
  ops.begin = &op_begin;
  ops.ready = &op_ready;
  ops.is_open = &op_is_open;
  ops.set = &op_set;
  ops.get = &op_get;
  ops.flash = &op_flash;
  ops.sleep = &op_sleep;
  ops.status = &op_status;
  ops.pictures = &op_pictures;
  luabind::set_camera_ops(ops);
}

bool available() {
  hal::ICamera* cam = the_camera();
  return cam != nullptr && cam->camera_present();
}

const char* sensor() {
  hal::ICamera* cam = the_camera();
  return (cam != nullptr && cam->camera_present()) ? cam->camera_sensor() : "";
}

bool ready() {
  hal::ICamera* cam = the_camera();
  return cam != nullptr && cam->camera_ready();
}

bool is_open() { return g_open; }
hal::CameraSize size() { return g_size; }
uint8_t quality() { return g_quality; }

const char* why() {
  hal::ICamera* cam = the_camera();
  return (cam != nullptr) ? cam->camera_why() : "";
}

bool begin(hal::CameraSize size_wanted, uint8_t quality_wanted) {
  hal::ICamera* cam = the_camera();
  if (cam == nullptr || !cam->camera_present()) return false;
  if (g_open) {
    if (g_size == size_wanted && g_quality == quality_wanted) {
      g_last_use_ms = pal::system().millis();
      g_asleep = false;
      return true;
    }
    // **A change of size opens the sensor again**: the driver does not change it by itself without giving the buffers back, and the size is what
    // fa la foto gran o petita (docs/47).
    cam->camera_sleep();
    g_open = false;
  }
  hal::CameraSetup setup;
  setup.size = size_wanted;
  setup.quality = quality_wanted;
  // **Three cushions and not two** (1.1.10): while a photo is being sent over HTTPS the sensor keeps writing, and with two it is enough that
  // the camera task stalls for the event queue to overflow (`cam_hal: EV-EOF-OVF`). A third cushion is one
  // more frame of air and, at 800x600 in JPEG, ninety-six kilobytes of PSRAM (docs/47, docs/75).
  setup.buffers = 3;
  setup.latest = true;
  if (!cam->camera_begin(setup)) return false;
  g_open = true;
  g_size = size_wanted;
  g_quality = quality_wanted;
  g_asleep = false;
  g_last_use_ms = pal::system().millis();
  return true;
}

bool frame(hal::CameraFrame& out, uint32_t timeout_ms) {
  hal::ICamera* cam = the_camera();
  if (cam == nullptr || !cam->camera_present()) return false;
  if (g_frame_out) return false;
  g_last_use_ms = pal::system().millis();
  g_asleep = false;
  if (cam->camera_frame(out, timeout_ms)) {
    g_frame_out = true;
    ++g_pictures;
    return true;
  }
  // **The sensor has jammed and is opened again** (1.1.10, and it comes from the board's `cam_hal: EV-EOF-OVF`): when the
  // driver's event queue overflows, it stops the DMA and leaves its state at `IDLE`; if the cushions stay marked as
  // busy, no more frames arrive and `esp_camera_fb_get` waits four seconds and returns NULL. A frame thrown away is
  // normal; a driver that does not recover by itself, is not, and waiting for it to unjam by itself is a camera that stops taking photos until
  // the next restart. Closing it and opening it again is what the manufacturer does in its own code when the photo does not arrive, and here
  // costs the same as waking it (docs/47).
  log_printf(pal::kLogWarn, "CAM", "no picture came: the sensor is opened again");
  const hal::CameraSize keep_size = g_size;
  const uint8_t keep_quality = g_quality;
  sleep_now();
  if (!begin(keep_size, keep_quality)) {
    log_printf(pal::kLogWarn, "CAM", "the sensor did not come back: %s", why());
    return false;
  }
  if (!cam->camera_frame(out, timeout_ms)) return false;
  g_frame_out = true;
  ++g_pictures;
  return true;
}

void release() {
  hal::ICamera* cam = the_camera();
  g_frame_out = false;
  if (cam != nullptr && cam->camera_present()) cam->camera_release();
}

bool set(hal::CameraKnob knob, int32_t value) {
  hal::ICamera* cam = the_camera();
  if (cam == nullptr || !cam->camera_present()) return false;
  if (!is_open() && !begin(g_size, g_quality)) return false;
  if (knob == hal::CameraKnob::kQuality) g_quality = static_cast<uint8_t>(value);
  return cam->camera_set(knob, value);
}

bool get(hal::CameraKnob knob, int32_t& value) {
  hal::ICamera* cam = the_camera();
  if (cam == nullptr || !cam->camera_present()) return false;
  return cam->camera_get(knob, value);
}

bool flash(bool on) {
  hal::ICamera* cam = the_camera();
  if (cam == nullptr || !cam->camera_present()) return false;
  return cam->camera_flash(on);
}

void sleep_now() {
  hal::ICamera* cam = the_camera();
  if (cam == nullptr || !cam->camera_present()) return;
  if (!g_open) return;
  cam->camera_sleep();
  g_open = false;
  g_asleep = true;
}

void tick(int64_t now_ms) {
  if (!g_open || g_frame_out || g_idle_ms == 0) return;
  if (now_ms - g_last_use_ms < static_cast<int64_t>(g_idle_ms)) return;
  sleep_now();
}

void set_idle_ms(uint32_t ms) { g_idle_ms = ms; }
uint32_t idle_ms() { return g_idle_ms; }
bool asleep() { return g_asleep; }
uint32_t pictures() { return g_pictures; }

}  // namespace camera
}  // namespace kernel
