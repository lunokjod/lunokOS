// **The radio that sends sound: A2DP, and the side that speaks** (0.200.75).
//
// A2DP is not a keyboard and it is not a network: it is a **stream**. The board is the *source* —it makes the sound— and a
// speaker or a pair of headphones is the *sink*, which means what this interface can do is: find them, link to them, and
// fill the PCM buffer the stack asks for when it wants more. **There is no way to receive sound** on this band (that would be the
// sink, and the driver does not carry it) and it is not obvious: this board's `bt` has to say it, because a command that promises a
// thing that is not there is worse than one that stays silent (docs/30, docs/50).
//
// **The chip belongs to the HAL and the policy to the app**: which tone, how many hertz and how many milliseconds is for whoever asks; here there is only
// the waveform generator —because the buffer fill happens inside the stack's task and a call to Lua from there
// would be madness— and four questions about which device is there and how it is (docs/30, docs/50).
//
// **And what this stack costs**: Bluedroid with Classic and A2DP is another thing than the keyboard's NimBLE —more flash and more
// heap—, and that is why this band is an environment of its own and not an option of the usual ATOM (docs/75, docs/80).
#ifndef LUNOK_HAL_A2DP_H
#define LUNOK_HAL_A2DP_H

#include <stdint.h>

namespace hal {

// **Where things stand**, in the words a person reads at the prompt. `kSearching` is the inquiry, `kConnecting`
// is the A2DP link being made, and `kReady` is a link that has not started to send —the sink is there and the stream is
// stopped— (docs/30).
enum class A2dpState : uint8_t { kOff = 0, kIdle, kSearching, kConnecting, kReady, kSending };

// **A device that has answered the inquiry**: the six-byte address, the name it gave (empty if it gave none), and the signal.
// There is no type and no services because Classic does not announce them: what makes a device a speaker is that it answers
// A2DP when asked, and only the connection result knows that (docs/50).
// **A step of a tune** (0.200.77): the frequency and how long the slot lasts, with the sound in the first ninety per cent of it and
// silence in the rest. **The sound task walks it and not the prompt** —a shell that waited eight seconds for a tune would freeze the
// screen and the keyboard—, which means there is no wait here (docs/30, docs/50).
struct A2dpStep {
  uint16_t hz = 0;  // zero is a silence, which is how a rest is written
  uint16_t ms = 0;  // the slot; the note sounds for the ninety per cent of it
};

struct A2dpPeer {
  uint8_t address[6] = {};
  char name[32] = {};
  int8_t rssi = 0;
};

// **The source side of A2DP.** A board that does not carry it returns `nullptr` at `IPlatform::a2dp()` and gets no call, which is the
// same rule as LoRa and GPS (docs/50).
class IA2dp {
 public:
  virtual ~IA2dp() {}

  // Whether this board's build carries the stack. One that says no must get no call.
  virtual bool available() const { return false; }

  // **Turn on the radio and the stack**, with the name this board presents itself to the world with. Turning it on twice is not an error.
  // What it returns is whether the stack came up, and the reason for a no is in `last_error()` (docs/30).
  virtual bool start(const char* name) {
    (void)name;
    return false;
  }
  virtual void stop() {}
  virtual bool is_on() const { return false; }
  // **The name this board goes on air with**, which is what a phone or speaker menu will see and what a person looks for
  // when they cannot find the board. `start` sets it and it is empty when the source is off: a name that outlives the stack is a name that says
  // there is a radio that is not there (docs/30, docs/50).
  virtual const char* local_name() const { return ""; }

  // ---- search and link ----
  //
  // **The Classic inquiry is a question on air that lasts seconds**: `discover` launches it and returns at once, and what has been
  // found is read at `peers()` when the state is no longer `kSearching`. It does not block the turn, which means an app can show what
  // it is finding (docs/30, docs/50).
  virtual bool discover(uint32_t ms) {
    (void)ms;
    return false;
  }
  virtual uint8_t peers(A2dpPeer* out, uint8_t cap) const {
    (void)out;
    (void)cap;
    return 0;
  }
  // **Link to one of the list** by its index, which is what a person has chosen on a page.
  virtual bool connect(uint8_t index) {
    (void)index;
    return false;
  }
  // **And by name or address**, which is what a hand-written script wants to repeat without counting rows.
  virtual bool connect_to(const char* name_or_address) {
    (void)name_or_address;
    return false;
  }
  virtual void disconnect() {}
  virtual bool connected() const { return false; }
  // **How many times the stack has asked for samples** (1.0.2): the data callback of the source counts every buffer it fills, which means this
  // number is **the sound being sent** and not an estimate, and the board's light reads it to know whether data is passing
  // (docs/30, docs/50).
  virtual uint32_t fed_calls() const { return 0; }
  virtual const char* peer_name() const { return ""; }
  virtual const char* peer_address() const { return ""; }
  virtual A2dpState state() const { return A2dpState::kOff; }
  // **The word of the state**, the one that shows in the `bt` of this band: `off`, `idle`, `searching`, `connecting`, `ready` or `sending`.
  virtual const char* state_word() const { return "off"; }

  // ---- the sound ----
  //
  // **A tone, and that is it** (0.200.75): the stack asks for PCM in its task and what it is given is a square wave at the amplitude
  // in turn —a tone is a square wave and not a sine because what is wanted to be heard is the frequency, and a square is composed
  // without tables or floating point—. `tone` starts it and `ms` stops it alone; `silence` stops it now. The buffer is what the stack asks for
  // and the frequency is kept between calls, that is, whoever asks for it does not have to count samples (docs/30, docs/50).
  virtual bool tone(uint32_t freq_hz, uint32_t ms) {
    (void)freq_hz;
    (void)ms;
    return false;
  }
  virtual void silence() {}
  virtual bool tone_playing() const { return false; }
  // **A melody, in one go and without waiting** (0.200.77): the list is copied into the driver and walked by the data callback, so the
  // caller gets its prompt back at once. `count` notes at most; false when there is no link, no source, or the list does not fit
  // (docs/30, docs/50, docs/75).
  virtual bool tune(const A2dpStep* steps, uint8_t count) {
    (void)steps;
    (void)count;
    return false;
  }
  // **And if one is still sounding**, which is what the `bt` of the prompt shows.
  virtual bool tune_playing() const { return false; }

  // **The volume, in percent** (0.200.80): the amplitude of the square wave, from 0 (silent) to 100. **It is not the speaker's
  // volume** —there is no AVRCP here, so this board cannot move the knob on the other side— but the level inside the samples,
  // and 100 % stays a little below the floor because a square tone at full travel clips (docs/50, docs/75).
  virtual bool set_volume_percent(uint8_t percent) {
    (void)percent;
    return false;
  }
  virtual uint8_t volume_percent() const { return 0; }
  // **The current closes itself when there is nothing to say** (0.200.75): opening it costs the stack's encoder and its buffers —on the
  // board, a link without any tone left an app without memory to start—, that is, whoever opens the current is the first `tone` and
  // the one that closes it is this call, which the kernel does on every turn (docs/50, docs/75).
  virtual void poll_the_stream() {}

  // **What went wrong**, in the words of the driver, or the empty string.
  virtual const char* last_error() const { return ""; }

  // **If what refused the source was memory and not the hardware** (0.200.75): the same question the keyboard's radio answers, for
  // the same reason —a board without room for the stack and a board whose stack has a fault say the same sentence from outside, and they
  // want opposite things: the first one is a system that has to start again with its heap empty and try once more, the second one is a
  // board without a radio—. The driver is the only one that knows it, that is, it says it here (docs/50, docs/75).
  virtual bool last_refusal_was_memory() const { return false; }
};

}  // namespace hal

#endif  // LUNOK_HAL_A2DP_H
