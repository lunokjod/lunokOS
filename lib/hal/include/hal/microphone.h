// **The microphone of the phone** (27/12/2026, the owner: *«Capturar audio amb el botó del micròfon. Un cop tinguis
// l'audio (mono) l'envíes a deepseek»*).
//
// The only board of this system with a microphone is the one that is a phone: Android records through an `AudioRecord`,
// and the permission of the system (`RECORD_AUDIO`) is asked by the app that comes with this emulator. Every other board
// answers `nullptr` from `IPlatform::microphone()` and never has `kCapMicrophone` (docs/30, docs/50, docs/85).
//
// **What it gives is mono, sixteen bits and the rate the caller asked for** —or, on Android 10 and on, **Ogg Opus**: the
// container of a voice note of WhatsApp or Telegram, forty kilobytes for fifteen seconds instead of four hundred and
// eighty— (docs/86).
#ifndef LUNOK_HAL_MICROPHONE_H
#define LUNOK_HAL_MICROPHONE_H

#include <stdint.h>

namespace hal {

class IMicrophone {
 public:
  virtual ~IMicrophone() {}
  // **Whether the platform lets this app record**: on Android `RECORD_AUDIO` is a permission a person grants once and
  // without it the recorder opens nothing (docs/85).
  virtual bool allowed() = 0;
  // **Whether one recording is a file of Ogg Opus and not samples** (27/12/2026): Android 10 and on write the container
  // with `MediaRecorder` —a twentieth of the bytes of PCM and the wideband a recogniser wants— and a phone of before, and
  // the boards of the emulator, give the samples below (docs/50, docs/85, docs/86).
  virtual bool opus() { return false; }
  // **Open the recorder at `hz` hertz, one channel, sixteen bits a sample** —or the Opus file of the platform, which has
  // a rate of its own—: false when the platform refuses it (no permission, the device busy, a rate it does not take).
  virtual bool start(uint32_t hz) = 0;
  // **What has been said since the last call**: `frames` samples —one channel— written into `out`, and how many were
  // actually written. It never waits: a call with nothing new answers zero, which is what lets a page read the
  // microphone in its own turn. **On an Opus board this is not called**: there is nothing until the recorder closes
  // (docs/30, docs/85).
  virtual uint32_t read(int16_t* out, uint32_t frames) = 0;
  // **The file of a recording already closed**: its bytes copied into `out`, and how many. Zero on a board that records
  // samples, which gives them through `read` (docs/85).
  virtual uint32_t file(void* out, uint32_t room) {
    (void)out;
    (void)room;
    return 0;
  }
  virtual void stop() = 0;
  virtual bool recording() = 0;
};

}  // namespace hal

#endif  // LUNOK_HAL_MICROPHONE_H
