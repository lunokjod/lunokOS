// **The camera of the board: a sensor that takes photos and its knobs** (1.1.0).
//
// A DVP sensor is not a sensor of two numbers: it is a device with a **frame queue in PSRAM**, a score of
// knobs (`quality`, `hmirror`, `aec`…) and a single data path that cannot be shared. That is why the interface has three
// things and that is it: **how it opens** (`CameraSetup`), **how a frame is asked for** (`camera_frame` + `camera_release`, with the
// valid buffer in between and without any copy) and **which knobs it has** (`CameraKnob`, a single list used by the
// Lua API and the web service endpoints, that is, no two of them are the same).
//
// **There is nothing of the policy here**: who turns the camera on, when it sleeps so as not to drain the cell and who may ask for a photo
// is of the kernel and of the app (docs/30, docs/47, docs/50).
#ifndef LUNOK_HAL_CAMERA_H
#define LUNOK_HAL_CAMERA_H

#include <stddef.h>
#include <stdint.h>

namespace hal {

// **The size of the photo, by its name**: the same words in the URL path (`?size=vga`) and in `camera.begin`, and in the order
// of the driver so that the number that travels is its own (`FRAMESIZE_*`).
enum class CameraSize : uint8_t { kQQVGA = 0, kQVGA, kVGA, kSVGA, kXGA, kUXGA };

const char* camera_size_name(CameraSize size);
bool camera_size_from_name(const char* name, CameraSize& out);
uint16_t camera_size_width(CameraSize size);
uint16_t camera_size_height(CameraSize size);

// **The knobs of the sensor, with the name they have in the manufacturer's sheet** (OV3660/OV2640: `sensor_t` of the driver). The
// list is the real one and not a selection: what is here is what `/control/` writes and `camera.set` touches (docs/47).
enum class CameraKnob : uint8_t {
  kQuality = 0,  // 0–63, lower is better
  kBrightness,
  kContrast,
  kSaturation,
  kSharpness,
  kDenoise,
  kSpecialEffect,
  kWbMode,
  kAwb,
  kAwbGain,
  kAec,
  kAec2,
  kAeLevel,
  kAecValue,
  kAgc,
  kAgcGain,
  kGainCeiling,
  kBpc,
  kWpc,
  kRawGma,
  kLenc,
  kHmirror,
  kVflip,
  kDcw,
  kColorbar
};

const char* camera_knob_name(CameraKnob knob);
// How many knobs there are, which is what `/control/` walks to return them all (docs/47).
uint32_t camera_knob_count();
bool camera_knob_from_name(const char* name, CameraKnob& out);
// The range the driver accepts, said by the driver and not guessed by whoever asks.
void camera_knob_range(CameraKnob knob, int32_t& low, int32_t& high);

struct CameraSetup {
  CameraSize size = CameraSize::kSVGA;
  uint8_t quality = 12;  // 0–63 of the driver: lower, better and bigger
  uint8_t buffers = 2;   // one or two frames in PSRAM
  bool latest = true;    // take the newest frame and not the first of the queue
};

// **A frame lent and not copied**: `data` is of the driver and is only valid until `camera_release`, that is, whoever sends it
// makes it go out in pieces and gives it back at once (docs/47, docs/75).
struct CameraFrame {
  const uint8_t* data = nullptr;
  uint32_t len = 0;
  uint16_t width = 0;
  uint16_t height = 0;
};

class ICamera {
 public:
  virtual ~ICamera() {}
  // If this board has the sensor and the driver. A board that says no receives no call.
  virtual bool camera_present() const = 0;
  // The model of the sensor in words ("OV3660"), or "" when there is none.
  virtual const char* camera_sensor() = 0;
  // Turn the sensor on with this configuration. It is idempotent: what is already there is not opened again.
  virtual bool camera_begin(const CameraSetup& setup) = 0;
  virtual bool camera_ready() const = 0;
  // **Why it has not opened, in one line and to be read** (1.1.5, docs/47): the code of the driver and, if the bus could be
  // asked, who has answered there. A board that says "it has not opened" and says nothing else forces guessing between the sensor, the
  // cable, the clock and the memory. Empty when there has been no failure.
  virtual const char* camera_why() const { return ""; }
  // A frame in JPEG. False when there is none (the sensor does not answer, or one is lent and not returned).
  virtual bool camera_frame(CameraFrame& out, uint32_t timeout_ms) = 0;
  // Give the frame back to the driver. Whoever asks has to call it **always**, also when the sending has failed.
  virtual void camera_release() = 0;
  virtual bool camera_set(CameraKnob knob, int32_t value) = 0;
  virtual bool camera_get(CameraKnob knob, int32_t& value) = 0;
  // All the knobs at their usual value.
  virtual bool camera_reset() = 0;
  // The light of the board, which in this band is the flash of the camera (docs/50).
  virtual bool camera_flash(bool on) = 0;
  // **Put the sensor to sleep when nobody wants it**: the cell of the TimerCamera is 270 mAh and the camera is the only thing that
  // makes it go down (docs/50, docs/75).
  virtual void camera_sleep() = 0;
};

}  // namespace hal

#endif  // LUNOK_HAL_CAMERA_H
