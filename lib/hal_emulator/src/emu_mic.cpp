// The microphone of the phone (27/12/2026): the samples answered by the bridge of `emu/hostmic.h` when the run is a
// phone and a square wave of a test when it is not (docs/50, docs/85).
#include "emu/hostmic.h"

#include <string.h>

#include "emu/model.h"

namespace emu {
namespace {

MicBridge g_bridge = {};
// **The tone of a test**: the level is written as the peak of the wave and the frequency says how many samples one
// period of it lasts. Zero of level is silence, which is the microphone of a desk (docs/85).
uint32_t g_tone_hz = 440;
uint16_t g_tone_level = 8000;
bool g_allowed = true;
bool g_recording = false;
// **How far the wave has walked**: the microphone of a test is a clock of its own and not the time of the machine, so two
// reads in the same millisecond are two pieces of the same sound and the case can count the frames (docs/85).
uint32_t g_phase = 0;
// **The rate the recorder was opened at**: the period of the tone is the samples one hertz lasts.
uint32_t g_hz = 8000;
// **Whether this microphone records Ogg Opus**: on, what a recording leaves is a whole file and not samples, which is
// what the phone of Android 10 and on does (docs/85, docs/86).
bool g_opus = false;
// **The Ogg of a case**: sixty-four bytes that begin with the mark of the container and no zero in the middle —the body
// of a request is read as a word by the case— and nothing else (docs/85).
uint8_t g_ogg[64];
bool g_have_ogg = false;

class TheMicrophone : public hal::IMicrophone {
 public:
  bool allowed() override {
    if (g_bridge.allowed != nullptr) return g_bridge.allowed();
    return g_allowed;
  }

  bool opus() override {
    if (g_bridge.opus != nullptr) return g_bridge.opus();
    return g_opus;
  }

  bool start(uint32_t hz) override {
    if (hz == 0) return false;
    g_hz = hz;
    g_have_ogg = false;
    if (g_bridge.start != nullptr) {
      if (!g_bridge.start(static_cast<int>(hz))) return false;
      g_recording = true;
      return true;
    }
    memset(g_ogg, 'o', sizeof(g_ogg));
    memcpy(g_ogg, "OggS", 4);
    g_have_ogg = true;
    g_phase = 0;
    g_recording = true;
    return true;
  }

  uint32_t file(void* out, uint32_t room) override {
    if (out == nullptr || room == 0) return 0;
    if (g_bridge.file != nullptr) return g_bridge.file(out, room);
    if (!g_opus || !g_have_ogg) return 0;
    const uint32_t keep = (room < sizeof(g_ogg)) ? room : static_cast<uint32_t>(sizeof(g_ogg));
    memcpy(out, g_ogg, keep);
    return keep;
  }

  uint32_t read(int16_t* out, uint32_t frames) override {
    if (out == nullptr || frames == 0 || !g_recording) return 0;
    if (g_bridge.read != nullptr) return g_bridge.read(out, frames);
    if (g_tone_level == 0 || g_tone_hz == 0) {
      memset(out, 0, static_cast<size_t>(frames) * sizeof(int16_t));
      return frames;
    }
    uint32_t period = g_hz / g_tone_hz;
    if (period < 2) period = 2;
    const uint32_t half = period / 2;
    for (uint32_t i = 0; i < frames; ++i) {
      out[i] = ((g_phase / half) % 2 == 0) ? static_cast<int16_t>(g_tone_level)
                                           : static_cast<int16_t>(-static_cast<int32_t>(g_tone_level));
      ++g_phase;
      if (g_phase >= period) g_phase = 0;
    }
    return frames;
  }

  void stop() override {
    if (g_bridge.stop != nullptr) g_bridge.stop();
    g_recording = false;
  }

  bool recording() override { return g_recording; }
};

}  // namespace

void set_mic_bridge(const MicBridge& bridge) { g_bridge = bridge; }

void set_mic_tone(uint32_t hz, uint16_t level) {
  g_tone_hz = hz;
  g_tone_level = level;
}

void set_mic_allowed(bool on) { g_allowed = on; }

void set_mic_opus(bool on) { g_opus = on; }

void forget_microphone() {
  g_bridge = MicBridge{};
  g_tone_hz = 440;
  g_tone_level = 8000;
  g_allowed = true;
  g_opus = false;
  g_have_ogg = false;
  g_recording = false;
  g_phase = 0;
  g_hz = 8000;
}

hal::IMicrophone* emu_microphone() {
  // **Only the model that is a phone has a microphone**: the rest of the boards of this emulator have none, and a board
  // with no microphone says so with `nullptr` and not with an empty one (docs/50, docs/85).
  if (!model_is("android-device")) return nullptr;
  static TheMicrophone the_one;
  return &the_one;
}

}  // namespace emu
