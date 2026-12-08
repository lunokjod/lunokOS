// **La càmera de l'emulador** (1.1.0): un sensor OV3660 de mentida que torna **un JPEG de debò** —64 x 48, un degradat que hem
// generat nosaltres amb ImageMagick, 240 bytes— perquè el camí sencer es pugui provar al PC: la clau, la ruta, la capçalera i
// els bytes. **El que no és de debò és el sensor**: ni la PSRAM, ni el DVP, ni el temps que triga una foto (docs/47, docs/85).
//
// El que sí que és de debò és el **comportament**: un sol fotograma cedit alhora, el `sleep` que el deixa sense obrir i una
// placa que diu que no en té (`--no-camera`) i contesta exactament com la de debò (docs/50, docs/85).
#include "emu/camera.h"

#include "emu/model.h"
#include "emu/options.h"

#include <string.h>

namespace emu {
namespace {

// 64 x 48, qualitat 75, un degradat vertical. Generat amb `convert -size 64x48 gradient:'#202020-#e0e0e0' -quality 75`.
const uint8_t kPicture[] = {
    0xFF, 0xD8, 0xFF, 0xE0, 0x00, 0x10, 0x4A, 0x46, 0x49, 0x46, 0x00, 0x01,
    0x01, 0x00, 0x00, 0x01, 0x00, 0x01, 0x00, 0x00, 0xFF, 0xDB, 0x00, 0x43,
    0x00, 0x08, 0x06, 0x06, 0x07, 0x06, 0x05, 0x08, 0x07, 0x07, 0x07, 0x09,
    0x09, 0x08, 0x0A, 0x0C, 0x14, 0x0D, 0x0C, 0x0B, 0x0B, 0x0C, 0x19, 0x12,
    0x13, 0x0F, 0x14, 0x1D, 0x1A, 0x1F, 0x1E, 0x1D, 0x1A, 0x1C, 0x1C, 0x20,
    0x24, 0x2E, 0x27, 0x20, 0x22, 0x2C, 0x23, 0x1C, 0x1C, 0x28, 0x37, 0x29,
    0x2C, 0x30, 0x31, 0x34, 0x34, 0x34, 0x1F, 0x27, 0x39, 0x3D, 0x38, 0x32,
    0x3C, 0x2E, 0x33, 0x34, 0x32, 0xFF, 0xC0, 0x00, 0x0B, 0x08, 0x00, 0x30,
    0x00, 0x40, 0x01, 0x01, 0x11, 0x00, 0xFF, 0xC4, 0x00, 0x16, 0x00, 0x01,
    0x01, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x06, 0x07, 0xFF, 0xC4, 0x00, 0x16, 0x10, 0x00,
    0x03, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x14, 0x61, 0xFF, 0xDA, 0x00, 0x08, 0x01, 0x01,
    0x00, 0x00, 0x3F, 0x00, 0xCB, 0x53, 0x81, 0x38, 0x13, 0x81, 0x38, 0x13,
    0x81, 0x38, 0x13, 0x81, 0x38, 0x50, 0xA7, 0x02, 0x70, 0x27, 0x02, 0x70,
    0x27, 0x02, 0x70, 0x27, 0x02, 0x70, 0xA1, 0x4E, 0x04, 0xE0, 0x4E, 0x04,
    0xE0, 0x4E, 0x04, 0xE0, 0x4E, 0x04, 0xE1, 0x40, 0x9C, 0x09, 0xC0, 0x9C,
    0x09, 0xC0, 0x9C, 0x09, 0xC0, 0x9C, 0x09, 0xC2, 0x85, 0x38, 0x13, 0x81,
    0x38, 0x13, 0x81, 0x38, 0x13, 0x81, 0x38, 0x13, 0x85, 0x0A, 0x70, 0x27,
    0x02, 0x70, 0x27, 0x02, 0x70, 0x27, 0x02, 0x70, 0x27, 0x0F, 0xFF, 0xD9,
};

class FakeCamera : public hal::ICamera {
 public:
  bool camera_present() const override { return true; }
  const char* camera_sensor() override { return "OV3660"; }

  bool camera_begin(const hal::CameraSetup& setup) override {
    // **El model no pot refusar el que la placa accepta** (1.1.10): la càmera de debò en vol tres des de l'1.1.10 i el model en
    // deia «una o dues», o sigui que l'emulador hauria dit que no a una cosa que la placa fa (docs/85).
    if (setup.buffers < 1 || setup.buffers > 4) return false;
    size_ = setup.size;
    quality_ = setup.quality;
    open_ = true;
    return true;
  }

  bool camera_ready() const override { return open_; }

  bool camera_frame(hal::CameraFrame& out, uint32_t timeout_ms) override {
    (void)timeout_ms;
    if (!open_ || held_) return false;
    out.data = kPicture;
    out.len = sizeof kPicture;
    out.width = hal::camera_size_width(size_);
    out.height = hal::camera_size_height(size_);
    held_ = true;
    ++frames_;
    return true;
  }

  void camera_release() override { held_ = false; }

  // **Els comandaments són un número i prou**: el model no té sensor de debò, però el que sí que és cert és que el que no existeix
  // no s'accepta i que el que està fora del rang es refusa, que és el que la pàgina ha de poder veure (docs/47).
  bool camera_set(hal::CameraKnob knob, int32_t value) override {
    int32_t low = 0;
    int32_t high = 0;
    hal::camera_knob_range(knob, low, high);
    if (value < low || value > high) return false;
    knobs_[static_cast<uint32_t>(knob)] = value;
    return true;
  }

  bool camera_get(hal::CameraKnob knob, int32_t& value) override {
    value = knobs_[static_cast<uint32_t>(knob)];
    return true;
  }

  bool camera_reset() override {
    memset(knobs_, 0, sizeof knobs_);
    return true;
  }

  bool camera_flash(bool on) override {
    flash_ = on;
    return true;
  }

  void camera_sleep() override { open_ = false; }

  uint32_t frames() const { return frames_; }

 private:
  bool open_ = false;
  bool held_ = false;
  bool flash_ = false;
  hal::CameraSize size_ = hal::CameraSize::kSVGA;
  uint8_t quality_ = 12;
  uint32_t frames_ = 0;
  int32_t knobs_[32] = {0};
};

}  // namespace

hal::ICamera* the_camera() {
  if (!emu::model().camera || emu::options().camera_absent) return nullptr;
  static FakeCamera instance;
  return &instance;
}

}  // namespace emu
