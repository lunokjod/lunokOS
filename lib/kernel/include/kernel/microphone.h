// **The microphone of the phone in the kernel** (27/12/2026, the owner: *«Capturar audio amb el botó del micròfon. Un cop
// tinguis l'audio (mono) l'envíes a deepseek»*).
//
// The device belongs to the HAL and this module is the door the interpreter is given: it keeps the sound that was said in
// one block and hands it over as a WAV file —sixteen bits, one channel, the rate the recorder was opened at— (docs/30,
// docs/86).
//
// **The rate is sixteen thousand hertz and the ceiling fifteen seconds** (27/12/2026): the speech service takes 8 000,
// 16 000, 22 050, 24 000, 32 000, 44 100 and 48 000 and detects the language from the audio. **Eight thousand was tried
// first and it heard badly**: it is the telephone band, the consonants live above four thousand hertz and the phone's
// recorder cuts them, so the words come out wrong — sixteen thousand is the wideband of a voice note of WhatsApp or
// Telegram and what a recogniser is tuned for. The ceiling is what the body of a POST of this phone carries: thirty-two
// thousand bytes a second, and the request leaves with the audio inside (docs/30, docs/86).
#ifndef LUNOK_KERNEL_MICROPHONE_H
#define LUNOK_KERNEL_MICROPHONE_H

#include <stdint.h>

#include "hal/hal.h"

namespace kernel {
namespace microphone {

// The rate of a recording, the ceiling of its length, and the bytes of samples that ceiling asks for.
const uint32_t kRateHz = 16000;
const uint32_t kMaxMs = 15000;
const uint32_t kMaxSamples = kRateHz * kMaxMs / 1000;
// **And the room of a recording of Ogg Opus**: fifteen seconds at thirty-two kilobits are sixty kilobytes, so a hundred
// and twenty-eight thousand hold the file with room to spare (docs/50, docs/86).
const uint32_t kMaxOpusBytes = 128000;

// Installs what the interpreter may ask for and answers whether this board has a microphone at all.
bool boot(hal::IPlatform& platform);

bool available();
// Whether the platform lets this app record: on Android it is the permission of the microphone.
bool allowed();
// **Whether a recording of this board is a file of Ogg Opus** (`"ogg"`) or the samples of a WAV (`"wav"`).
const char* format();

// **Open the recorder for at most `max_ms` of sound**: what the board cannot answer comes back as a reason in `why`.
bool start(uint32_t max_ms, const char*& why);
// **What has been said since the last call**: the milliseconds recorded so far; it never waits.
uint32_t pump();
uint32_t stop();

// **The sound as it was recorded**: sixteen bits a sample and one channel on a board that gives samples, or the whole
// Ogg file of the platform on one that writes it, and how many bytes there are.
const void* samples(uint32_t& bytes);

}  // namespace microphone
}  // namespace kernel

#endif  // LUNOK_KERNEL_MICROPHONE_H
