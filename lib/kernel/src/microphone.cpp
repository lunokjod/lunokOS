// **The microphone of the phone in the kernel** (27/12/2026, the owner: *«Capturar audio amb el botó del micròfon. Un cop
// tinguis l'audio (mono) l'envíes a deepseek»*).
//
// The device belongs to the HAL and this module is the block the sound is kept in and the door the interpreter asks. On
// every board that is not a phone there is no microphone, the operations are left null and an app that asks is told so
// (docs/30, docs/50, docs/86).
#include "kernel/microphone.h"

#include <string.h>

#include "pal/pal.h"
#include "luabind/luabind.h"

namespace kernel {
namespace microphone {
namespace {

hal::IMicrophone* g_mic = nullptr;
// **What has been said**, in a block that is asked for when the recorder opens and given back when the board boots again:
// the samples of one recording —sixteen bits a sample, one channel, the rate above— on a board that records them, or the
// whole Ogg Opus file the platform wrote on one that records that (docs/30, docs/75, docs/86).
uint8_t* g_sound = nullptr;
uint32_t g_room = 0;
// **What the block holds**: samples on the board of samples and bytes on the one of Ogg.
uint32_t g_frames = 0;
uint32_t g_most = 0;
// **And the clock of an Ogg recording**: the platform writes the file when the recorder closes, so what a page counts
// while a person speaks is the time it has been open (docs/30, docs/86).
int64_t g_started_ms = 0;
uint32_t g_most_ms = 0;
uint32_t g_elapsed_ms = 0;
bool g_fetched = false;

bool device_present() { return g_mic != nullptr; }

bool device_allowed() { return g_mic != nullptr && g_mic->allowed(); }

bool device_opus() { return g_mic != nullptr && g_mic->opus(); }

bool open_the_recorder(uint32_t max_ms, const char*& why) {
  why = nullptr;
  if (g_mic == nullptr) {
    why = "this board has no microphone";
    return false;
  }
  if (!g_mic->allowed()) {
    why = "the microphone of the phone is not allowed: give it the permission";
    return false;
  }
  if (g_mic->recording()) g_mic->stop();
  const uint32_t room = device_opus() ? kMaxOpusBytes : (kMaxSamples * sizeof(int16_t));
  if (g_sound == nullptr || g_room != room) {
    if (g_sound != nullptr) {
      pal::extra_memory().release(g_sound);
      g_sound = nullptr;
      g_room = 0;
    }
    pal::MemoryTag who_asks(pal::kMemoryBoard, "microphone");
    g_sound = static_cast<uint8_t*>(pal::extra_memory().try_allocate(room, true));
    if (g_sound == nullptr) {
      why = "there is no memory for a recording";
      return false;
    }
    g_room = room;
  }
  if (max_ms == 0 || max_ms > kMaxMs) max_ms = kMaxMs;
  g_frames = 0;
  g_most = kRateHz * max_ms / 1000;
  if (g_most > kMaxSamples) g_most = kMaxSamples;
  g_most_ms = max_ms;
  g_elapsed_ms = 0;
  g_fetched = false;
  g_started_ms = pal::system().millis();
  if (!g_mic->start(kRateHz)) {
    why = "the microphone did not open";
    return false;
  }
  return true;
}

// **The file of a recording of Ogg Opus, once the recorder has closed**: the platform wrote it on the disk of the phone
// and the platform's door copies it into the block of the kernel (docs/50, docs/86).
void fetch_the_file() {
  if (g_fetched || g_sound == nullptr || !device_opus()) return;
  const uint32_t got = g_mic->file(g_sound, g_room);
  g_frames = (got > g_room) ? g_room : got;
  g_fetched = true;
}

// **How long the recorder of an Ogg file has been open**, closed and cut at the ceiling of the recording.
uint32_t the_elapsed_ms() {
  int64_t now = pal::system().millis() - g_started_ms;
  if (now < 0) now = 0;
  uint32_t ms = static_cast<uint32_t>(now);
  if (ms > g_most_ms) ms = g_most_ms;
  g_elapsed_ms = ms;
  return ms;
}

uint32_t read_the_sound() {
  if (g_mic == nullptr || g_sound == nullptr) return 0;
  if (device_opus()) {
    // **On an Ogg board there is nothing to read while the person speaks**: the file is written when the recorder closes,
    // so the page is told how long it has been open and the ceiling closes it here (docs/30, docs/86).
    if (!g_mic->recording()) return g_elapsed_ms;
    const uint32_t ms = the_elapsed_ms();
    if (ms >= g_most_ms) {
      g_mic->stop();
      fetch_the_file();
    }
    return ms;
  }
  if (!g_mic->recording()) return (g_frames * 1000) / kRateHz;
  if (g_frames >= g_most) {
    // **At the ceiling the recorder closes itself**: what is kept is the fifteen seconds that fit the request and the
    // sound after them is not read (docs/30, docs/86).
    g_mic->stop();
    return (g_frames * 1000) / kRateHz;
  }
  const uint32_t asked = g_most - g_frames;
  const uint32_t got = g_mic->read(reinterpret_cast<int16_t*>(g_sound) + g_frames, asked);
  if (got > asked) return (g_frames * 1000) / kRateHz;
  g_frames += got;
  if (g_frames >= g_most) g_mic->stop();
  return (g_frames * 1000) / kRateHz;
}

uint32_t close_the_recorder() {
  if (g_mic == nullptr) return 0;
  if (device_opus()) {
    if (g_mic->recording()) g_mic->stop();
    const uint32_t ms = the_elapsed_ms();
    fetch_the_file();
    return ms;
  }
  if (g_mic->recording()) g_mic->stop();
  return (g_frames * 1000) / kRateHz;
}

const void* the_samples(uint32_t& bytes) {
  if (g_sound == nullptr) {
    bytes = 0;
    return nullptr;
  }
  bytes = device_opus() ? g_frames : (g_frames * static_cast<uint32_t>(sizeof(int16_t)));
  return g_sound;
}

uint32_t the_rate() { return kRateHz; }

}  // namespace

bool boot(hal::IPlatform& platform) {
  // **A board that starts again has no recording in its hand**: the block of the sound is given back and the next
  // recording asks for another one (docs/30, docs/75).
  if (g_sound != nullptr) {
    pal::extra_memory().release(g_sound);
    g_sound = nullptr;
    g_room = 0;
  }
  g_mic = platform.microphone();
  g_frames = 0;
  g_most = 0;
  luabind::MicOps ops = {};
  if (g_mic != nullptr) {
    ops.present = &device_present;
    ops.allowed = &device_allowed;
    ops.start = &open_the_recorder;
    ops.pump = &read_the_sound;
    ops.stop = &close_the_recorder;
    ops.samples = &the_samples;
    ops.hz = &the_rate;
    ops.format = &format;
  }
  luabind::set_mic_ops(ops);
  return g_mic != nullptr;
}

bool available() { return g_mic != nullptr; }

const char* format() { return device_opus() ? "ogg" : "wav"; }

}  // namespace microphone
}  // namespace kernel
