// **The kernel's A2DP service** (0.200.75): what an app may ask of the radio that sends sound, and what the system gives it.
//
// It is thin on purpose —the chip and the stack are the HAL's and the policy of which tone sounds is the app's— and it has one job the driver does not:
// **not leaving the speaker sounding when the app that made it sound is no longer there**. A radio sending whistles to an empty room is worse
// than a radio that is on, and the kernel's turn stops it (docs/30, docs/50).
#ifndef LUNOK_KERNEL_A2DP_H
#define LUNOK_KERNEL_A2DP_H

#include <stdint.h>

#include "hal/hal.h"

namespace kernel {
namespace a2dp {

// Installs what Lua may ask for. False on a board with no source, and then the `a2dp` table does not exist and an app can
// ask about it without having to apologise (docs/30, docs/50).
bool boot(hal::IPlatform& platform);

// Whether this board carries the sound source.
bool available();

// **Whether this board's radio is this one and not the keyboard** (0.200.75): the same chip is compiled with two radios, and this is the question
// the settings switch asks, the second chance of a silent reboot and the `bt` of the prompt (docs/30, docs/50).
bool is_the_bluetooth_radio();

// **Whether it was memory that refused the last `start`** (0.200.75): what tells apart a board that has to boot again from a radio with
// a fault (docs/50, docs/75).
bool last_refusal_was_memory();
// **How many times the stack has asked for samples** (1.0.2): what the board's light reads to blink while it sounds (docs/30, docs/50).
uint32_t fed_calls();

// **The rest when the app that made it sound is no longer there**: the tone goes off and the link is left as it was —the speaker keeps
// being paired, which is what a person expects— (docs/30, docs/50).
void poll();

// The doors the bridge uses, with their meter when they have one.
bool start(const char* name);
void stop();
bool is_on();
bool discover(uint32_t ms);
uint8_t peer_count();
bool peer(uint8_t index, hal::A2dpPeer& out);
bool connect(uint8_t index);
bool connect_to(const char* name_or_address);
void disconnect();
bool connected();
const char* local_name();
const char* peer_name();
const char* peer_address();
const char* state();
bool tone(uint32_t hz, uint32_t ms);
void silence();
// **A tune, which the sound task walks** (0.200.77): the list is copied by the driver and the call returns at once, so the
// prompt does not wait eight seconds (docs/30, docs/50).
bool tune(const hal::A2dpStep* steps, uint8_t count);
bool tune_playing();
// **The volume, in percent** (0.200.80): kept in the store like the Bluetooth switch, because it is a decision of the person and not
// a number of the driver. What the driver refuses is not saved (docs/30, docs/50).
uint8_t volume();
bool set_volume(uint8_t percent);
bool tone_playing();
const char* last_error();

}  // namespace a2dp
}  // namespace kernel

#endif  // LUNOK_KERNEL_A2DP_H
