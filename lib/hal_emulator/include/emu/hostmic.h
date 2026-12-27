// **The microphone of the phone this emulator runs on** (27/12/2026, the owner: *«Capturar audio amb el botó del
// micròfon. Un cop tinguis l'audio (mono) l'envíes a deepseek»*).
//
// The Android band records with an `AudioRecord` (`HostAudio.java`) and hands the samples over through the bridge of
// this header. What the emulator has when there is no phone —the runs of a desk and the tests— is a microphone of its
// own that says a square wave, so the same code of the kernel is proved without a microphone (docs/50, docs/85).
#ifndef LUNOK_EMU_HOSTMIC_H
#define LUNOK_EMU_HOSTMIC_H

#include <stdint.h>

#include "hal/microphone.h"

namespace emu {

// **What the phone does**: four calls into Java. A field that is null answers «this run has no phone» and the emulator
// falls back to the microphone of a test (docs/85).
struct MicBridge {
  bool (*allowed)();
  // **Whether the phone records Ogg Opus and not samples** (27/12/2026): Android 10 and on do (docs/85, docs/86).
  bool (*opus)();
  bool (*start)(int hz);
  // Fills `frames` samples —one channel, sixteen bits— and answers how many it gave; zero when there is nothing new.
  uint32_t (*read)(int16_t* out, uint32_t frames);
  // **The Ogg file of a recording already closed**, copied into `out`, and how many bytes: zero on a phone that records
  // samples (docs/85).
  uint32_t (*file)(void* out, uint32_t room);
  void (*stop)();
};

void set_mic_bridge(const MicBridge& bridge);

// **The microphone of a test**: a square wave of `hz` at `level` (of 32767), or silence when the level is zero. What the
// case reads back is the samples it asked for, so the WAV it builds can be weighed sample by sample (docs/85).
void set_mic_tone(uint32_t hz, uint16_t level);
// **And whether this run is allowed to record**: false is the phone that has not given `RECORD_AUDIO` yet (docs/85).
void set_mic_allowed(bool on);
// **And whether this microphone records Ogg Opus**: on, `file` gives a canned Ogg of sixty-four bytes —the mark of the
// container and the rest a letter— so a case can weigh what travels in the body of the request (docs/85).
void set_mic_opus(bool on);
void forget_microphone();

// The device of this run, or nullptr when the model is not a phone (docs/50).
hal::IMicrophone* emu_microphone();

}  // namespace emu

#endif  // LUNOK_EMU_HOSTMIC_H
