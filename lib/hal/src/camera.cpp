// **The vocabulary of the camera, once** (1.1.0): the words a URL carries and the words `camera.set` takes are the same
// words, and this is the only place they are written down (docs/30, docs/47).
#include "hal/camera.h"

#include <string.h>

namespace hal {
namespace {

struct SizeEntry {
  CameraSize size;
  const char* name;
  uint16_t width;
  uint16_t height;
};

// The sizes of the driver, in its order (`FRAMESIZE_QQVGA` is 0 and each one doubles the pixels of the one before) and with
// the pixels the sensor really gives (docs/47).
const SizeEntry kSizes[] = {
    {CameraSize::kQQVGA, "qqvga", 160, 120},
    {CameraSize::kQVGA, "qvga", 320, 240},
    {CameraSize::kVGA, "vga", 640, 480},
    {CameraSize::kSVGA, "svga", 800, 600},
    {CameraSize::kXGA, "xga", 1024, 768},
    {CameraSize::kUXGA, "uxga", 1600, 1200},
};

struct KnobEntry {
  CameraKnob knob;
  const char* name;
  int32_t low;
  int32_t high;
};

// **The range of each knob is the one the driver accepts** (the `set_*` of `sensor_t` of the esp32-camera and the tables of the
// sheet of the OV3660): what `low`/`high` says here is what `/control/` lets be written, and **the last word is the sensor's**,
// because `camera_set` answers no if the chip refuses the number (docs/47, docs/50).
const KnobEntry kKnobs[] = {
    {CameraKnob::kQuality, "quality", 0, 63},
    {CameraKnob::kBrightness, "brightness", -2, 2},
    {CameraKnob::kContrast, "contrast", -2, 2},
    {CameraKnob::kSaturation, "saturation", -2, 2},
    {CameraKnob::kSharpness, "sharpness", -2, 2},
    {CameraKnob::kDenoise, "denoise", 0, 4},
    {CameraKnob::kSpecialEffect, "special_effect", 0, 6},
    {CameraKnob::kWbMode, "wb_mode", 0, 4},
    {CameraKnob::kAwb, "awb", 0, 1},
    {CameraKnob::kAwbGain, "awb_gain", 0, 1},
    {CameraKnob::kAec, "aec", 0, 1},
    {CameraKnob::kAec2, "aec2", 0, 1},
    {CameraKnob::kAeLevel, "ae_level", -2, 2},
    {CameraKnob::kAecValue, "aec_value", 0, 1200},
    {CameraKnob::kAgc, "agc", 0, 1},
    {CameraKnob::kAgcGain, "agc_gain", 0, 30},
    {CameraKnob::kGainCeiling, "gainceiling", 0, 6},
    {CameraKnob::kBpc, "bpc", 0, 1},
    {CameraKnob::kWpc, "wpc", 0, 1},
    {CameraKnob::kRawGma, "raw_gma", 0, 1},
    {CameraKnob::kLenc, "lenc", 0, 1},
    {CameraKnob::kHmirror, "hmirror", 0, 1},
    {CameraKnob::kVflip, "vflip", 0, 1},
    {CameraKnob::kDcw, "dcw", 0, 1},
    {CameraKnob::kColorbar, "colorbar", 0, 1},
};

const KnobEntry* find_knob(CameraKnob knob) {
  for (const KnobEntry& entry : kKnobs) {
    if (entry.knob == knob) return &entry;
  }
  return nullptr;
}

}  // namespace

const char* camera_size_name(CameraSize size) {
  for (const SizeEntry& entry : kSizes) {
    if (entry.size == size) return entry.name;
  }
  return "";
}

bool camera_size_from_name(const char* name, CameraSize& out) {
  if (name == nullptr) return false;
  for (const SizeEntry& entry : kSizes) {
    if (strcmp(entry.name, name) == 0) {
      out = entry.size;
      return true;
    }
  }
  return false;
}

uint16_t camera_size_width(CameraSize size) {
  for (const SizeEntry& entry : kSizes) {
    if (entry.size == size) return entry.width;
  }
  return 0;
}

uint16_t camera_size_height(CameraSize size) {
  for (const SizeEntry& entry : kSizes) {
    if (entry.size == size) return entry.height;
  }
  return 0;
}

uint32_t camera_knob_count() { return static_cast<uint32_t>(sizeof(kKnobs) / sizeof(kKnobs[0])); }

const char* camera_knob_name(CameraKnob knob) {
  const KnobEntry* entry = find_knob(knob);
  return (entry != nullptr) ? entry->name : "";
}

bool camera_knob_from_name(const char* name, CameraKnob& out) {
  if (name == nullptr) return false;
  for (const KnobEntry& entry : kKnobs) {
    if (strcmp(entry.name, name) == 0) {
      out = entry.knob;
      return true;
    }
  }
  return false;
}

void camera_knob_range(CameraKnob knob, int32_t& low, int32_t& high) {
  const KnobEntry* entry = find_knob(knob);
  low = (entry != nullptr) ? entry->low : 0;
  high = (entry != nullptr) ? entry->high : 0;
}

}  // namespace hal
