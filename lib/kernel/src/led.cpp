// The light of the board: the policy of what it says, and nothing of how it is
// painted (docs/30, docs/50).
#include "kernel/meter.h"
#include "kernel/led.h"

#include <stddef.h>
#include <string.h>

#include "kernel/bluetooth.h"
#include "kernel/cfg.h"
#include "kernel/log.h"
#include "kernel/power.h"
#include "luabind/luabind.h"

namespace kernel {
namespace led {
namespace {

hal::IPlatform* g_platform = nullptr;
hal::ILed* g_led = nullptr;

// **The glass that has switched itself off** (0.190.118): true means that the black there is on the glass is this module's and nobody else's, so the
// first finger only has to turn it on and must not click (docs/30, docs/50).
bool g_dimmed = false;
// **A light that waits for a page** (0.190.161): the boot says it —a return for an alarm has nobody in front— and it goes down the
// moment the board has something to show or a finger arrives (docs/30, docs/60).
bool g_glass_waits = false;
// **The glass that breathes with the cable plugged in** (0.190.162): the switch of the Battery tab, the charge the gauge reports and the two moments
// that decide it —when it was last asked and when the breath began—. The breath is the house's own (`EffectKind::kBreath`), so the
// gesture is the same as the boot's and the radio's in a status light (docs/30, docs/50).
bool g_breathe_on_a_cable = false;
int64_t g_breathe_start = 0;
int64_t g_cable_asked_ms = -1;
const int64_t kCableEveryMs = 20000;   // how often the charger is asked, because a register per turn is a bus nobody else can use
// **And how often while the glass breathes** (0.190.163, the owner: *«The breathe has to stop as soon as the board loses the cable»): a breath that goes
// on for twenty seconds after the cable is out is the board telling a lie, so while the breath lasts the charger is asked every
// second and what it costs is one register read and nothing more (docs/30, docs/50).
const int64_t kCableWhileBreathingMs = 1000;
// **And the glass is not touched** (0.190.234): this breath is the **backlight**'s and not an LED's, and its rhythm is the one it was —
// four seconds, which since 0.190.234 is **no longer** the boot's, which does fifteen—. The gesture is the same drawing and the size of the lock
// is not: what the owner has asked for is the LEDs' (docs/30, docs/50).
const uint32_t kBreathePeriodMs = 4000;

// ---- the app layer -------------------------------------------------------
// The colour an app asked for. It wins over the system while the app is in front.
bool g_has_colour = false;
uint8_t g_red = 0;
uint8_t g_green = 0;
uint8_t g_blue = 0;

// An app that painted the panel light by light owns a **frame** and not a colour.
// The frame itself lives in the board, where the strip is: a copy here would be
// another buffer to keep in step with the one that goes on the wire (docs/50,
// docs/75). The kernel only has to know whose it is and whether it is painted yet.
bool g_painted = false;

// The effect an app is playing, and when it started. An effect is a function of the
// time since it started and nothing else, so there is no queue to fall behind and no
// frame to owe anybody (docs/30).
Effect g_effect;
int64_t g_effect_start = 0;

// A fade to black on the way out. It is the only thing here that is not a function of
// time since start: it starts from the colour the light happened to show (docs/30).
bool g_fading = false;
int64_t g_fade_start = 0;
uint32_t g_fade_ms = 0;
uint8_t g_fade_red = 0;
uint8_t g_fade_green = 0;
uint8_t g_fade_blue = 0;

// ---- the system layer ----------------------------------------------------
// The four effects the board has of its own, the radio's state, the boot's idle breath and the
// moment that is happening.
Effect g_system[kTriggerCount];

// **The two faces of Bluetooth** (1.0.2): the still blue of a linked device and the blue blink while data passes. They are done once
// at boot and not at every frame, like the four moments (docs/30).
Effect g_linked;
Effect g_traffic_light;
bool g_radio = false;
int64_t g_radio_start = 0;

// **Bluetooth, which is not the radio of `net`** (1.0.2, the owner: *«While bluetooth works on the atom I want the blue led, if it has no
// associated device I want the led to do the fade effect. If there is a device I want fixed blue. And if data is sent I would like it
// to blink»*): `g_radio` is the Wi-Fi and the keyboard working; this is Bluetooth, which has **three** states and not one. What the light
// remembers from one turn to the next is **the last data number seen** and how long the blink must last: the counter is kept by whoever fills
// the sound buffer, and the light only looks at whether it moves (docs/30, docs/50).
bool g_traffic = false;
int64_t g_traffic_start = 0;
int64_t g_traffic_until = 0;
uint32_t g_traffic_calls = 0;
// **The light of rest** (0.190.106, the owner: *«The leds can be declared as "backlight", so the system can identify which led to use it to
// light the screen»*): what the board leaves when it has nothing to say. It is black on every board —a light that says nothing is a
// light off— and on a board with a backlight it is the level a person has chosen on the settings page. The effects and the app
// keep winning over it while they last, and when they end the light comes back here and not to black (docs/30, docs/50).
uint8_t g_rest_red = 0;
uint8_t g_rest_green = 0;
uint8_t g_rest_blue = 0;

// The boot's breath is an **idle** effect and not a moment: an app that starts while it is still
// going takes the light without waiting to be allowed and without being told, because it was never
// the app's (docs/30).
bool g_idle = false;
int64_t g_idle_start = 0;
int64_t g_idle_end = 0;
// A moment that is happening: an alarm or an error. It **interrupts** the app (docs/30).
bool g_has_note = false;
Trigger g_note = Trigger::kAlarm;
int64_t g_note_start = 0;
int64_t g_note_end = 0;
// What the app had when the light was taken from it, so it can be given back exactly as it was:
// the colour, whether it was a frame of the app's own, and the effect with the moment it started
// (docs/30).
struct SavedLight {
  bool valid;
  bool has_colour;
  bool painted;
  uint8_t red;
  uint8_t green;
  uint8_t blue;
  Effect effect;
  // Where the app's effect was when the light was taken, so it comes back where it was and not at
  // the end of the interruption: a moment of the system does not move an app's clock (docs/30).
  uint32_t effect_elapsed;
};
SavedLight g_saved;
// Set when a moment ends and the app's light is back. The kernel turns it into `on_light()` on the
// turn after it, which is why it is one flag and not a queue: the app redraws once (docs/30).
bool g_released = false;

// ---- what the light is showing -------------------------------------------
uint8_t g_shown_red = 0;
uint8_t g_shown_green = 0;
uint8_t g_shown_blue = 0;
bool g_dirty = false;

// A frame a third of a hundred times a second: faster than a person reads a light and
// slow enough that the strip's own write (30 us on one chip, 750 us on the panel) is not
// what the board spends its time on (docs/75).
const uint32_t kFrameMs = 33;

// **Bluetooth is not painted thirty times a second** (1.0.2): the breath is nine thousand six hundred milliseconds and the blink four hundred,
// so a frame every hundred paints it just as well, and what is needed when the light is still is **to see whether the data moves** and not
// to light anything. A hundred is fine enough for data that arrives to be seen at once and big enough for the LED to cost nothing (docs/30, docs/75).
const uint32_t kBluetoothFrameMs = 100;

// **How long the blink lasts after the last data** (1.0.2): the sound fills a buffer every twenty or forty milliseconds while it plays, and
// four hundred is much more than that —so the blink does not go out in the middle of a song— and little so that, when the sound stops, the light
// torni al blau fix i no es quedi ballant (docs/30, docs/50).
const uint32_t kTrafficHoldMs = 400;
const uint32_t kTrafficPeriodMs = 400;

// Below this a period is a blur and not a message. It is a floor and not a preference:
// an app that asks for one millisecond gets the shortest light a person can see, and
// saying so is better than a seizure (docs/30).
const uint32_t kMinPeriodMs = 120;

// Five anas and four dits and the gaps between them: 34 dots, which is one round of
// SOS. Alternating on and off, starting on (docs/30).
const uint8_t kSos[] = {1, 1, 1, 1, 1, 3, 3, 1, 3, 1, 3, 3, 1, 1, 1, 1, 1, 7};
const uint32_t kSosUnits = 34;

// How many bounces the ball takes before it is quick enough to start over: twelve is
// more than a person can count and it bounds the loop (docs/30).
const uint32_t kBounceLimit = 12;

int64_t now_ms() {
  if (g_platform == nullptr) return 0;
  hal::IClock* clock = g_platform->clock();
  meter::Scope scope(meter::kClockMono);
  return (clock != nullptr) ? clock->monotonic_ms() : 0;
}

// A period below the floor is a blur and above the ceiling is a wait nobody watches; both
// ends are clamped so a number an app invents cannot overflow the arithmetic of the levels
// (docs/30).
const uint32_t kMaxPeriodMs = 600000;

uint32_t period_of(const Effect& effect) {
  if (effect.period_ms < kMinPeriodMs) return kMinPeriodMs;
  if (effect.period_ms > kMaxPeriodMs) return kMaxPeriodMs;
  return effect.period_ms;
}

// An ease in and out over 0..255, in integers: a breath with corners is a triangle and
// a triangle is not a breath (docs/30). Smoothstep, and it is exact at the ends.
uint32_t ease(uint32_t u) {
  if (u > 255) u = 255;
  return (u * u * (765 - (2 * u))) / (255u * 255u);
}

// One stretch of the sos, in dots.
bool sos_on(uint32_t unit) {
  uint32_t at = 0;
  for (uint32_t i = 0; i < sizeof(kSos); ++i) {
    at += kSos[i];
    if (unit < at) return (i % 2) == 0;
  }
  return false;
}

// How long one round of bounces lasts: each one is three quarters of the one before,
// and the floor stops it (docs/30).
uint32_t bounce_round(uint32_t period) {
  uint32_t p = period;
  uint32_t total = 0;
  for (uint32_t i = 0; i < kBounceLimit && p >= kMinPeriodMs; ++i) {
    total += p;
    p = (p * 3) / 4;
  }
  return (total == 0) ? kMinPeriodMs : total;
}

// One cycle of an effect: a breath, an on and an off, a dot, a whole ball.
uint32_t cycle_length(const Effect& effect) {
  const uint32_t p = period_of(effect);
  switch (effect.kind) {
    case EffectKind::kSos:
      return p * kSosUnits;
    case EffectKind::kBounce:
      return bounce_round(p);
    case EffectKind::kNone:
    case EffectKind::kBreathe:
    case EffectKind::kBlink:
    default:
      return p;
  }
}

uint8_t scale(uint8_t value, uint32_t level) {
  return static_cast<uint8_t>((static_cast<uint32_t>(value) * level) / 255);
}

// One channel of a ramp: from `from` to `to` as `t` goes from 0 to 255. Every effect carries two
// colours and this is what makes them a **ramp** and not two settings: a breath drifts, a bounce
// changes tone as it gets quicker, the sos goes from red to orange along the message (docs/30).
uint8_t blend(uint8_t from, uint8_t to, uint32_t t) {
  if (to >= from) return static_cast<uint8_t>(from + (((to - from) * t) / 255));
  return static_cast<uint8_t>(from - (((from - to) * t) / 255));
}

// Where in its cycle an effect is, from 0 to 255. It is the phase of the ramp (docs/30).
uint32_t cycle_phase(const Effect& effect, uint32_t elapsed) {
  const uint32_t cycle = cycle_length(effect);
  if (cycle == 0) return 0;
  return (elapsed % cycle) * 255 / cycle;
}

// A channel of this board's light. The ceiling is a hardware limit and the policy is what
// enforces it: an app that asks for 255 on the panel of the Matrix gets the maker's number
// and not an LED hot enough to damage the case (docs/30, docs/50).
uint8_t channel(uint8_t value) {
  const uint32_t ceiling = max_value();
  return (value > ceiling) ? static_cast<uint8_t>(ceiling) : value;
}

// What the effect is saying at `elapsed`, from 0 to its own ceiling (docs/30).
uint8_t level_at(const Effect& effect, uint32_t elapsed) {
  const uint32_t p = period_of(effect);
  const uint32_t ceiling = effect.level;
  const uint32_t half = (p / 2 == 0) ? 1 : p / 2;
  switch (effect.kind) {
    case EffectKind::kBreathe: {
      const uint32_t phase = elapsed % p;
      const uint32_t u = (phase < half) ? (phase * 255 / half) : ((p - phase) * 255 / half);
      return scale(static_cast<uint8_t>(ease(u)), ceiling);
    }
    case EffectKind::kBlink:
      return ((elapsed % p) < half) ? static_cast<uint8_t>(ceiling) : 0;
    case EffectKind::kSos: {
      const uint32_t unit = (elapsed % (p * kSosUnits)) / p;
      return sos_on(unit) ? static_cast<uint8_t>(ceiling) : 0;
    }
    case EffectKind::kBounce: {
      uint32_t bounce = p;
      uint32_t left = elapsed % bounce_round(p);
      for (uint32_t i = 0; i < kBounceLimit && bounce >= kMinPeriodMs; ++i) {
        if (left < bounce) {
          // Up and back down inside one bounce, and the next one is shorter: the light is a
          // ball that hits the floor faster and faster, and when it cannot be quicker the
          // round starts over (docs/30).
          const uint32_t half = (bounce / 2 == 0) ? 1 : bounce / 2;
          const uint32_t u = (left < half) ? (left * 255 / half) : ((bounce - left) * 255 / half);
          return scale(static_cast<uint8_t>(ease(u)), ceiling);
        }
        left -= bounce;
        bounce = (bounce * 3) / 4;
      }
      return 0;
    }
    case EffectKind::kSteady:
      // **Quiet vol dir quiet** (1.0.2): the level all the time, and `period_ms` is not even looked at — a light that is there does not
      // have a speed (docs/30, docs/50).
      return static_cast<uint8_t>(ceiling);
    case EffectKind::kNone:
    default:
      return 0;
  }
}

// The two ends of the ramp, blended by where the cycle is: what the effect is **saying** at this
// millisecond, before the level is applied (docs/30).
void shade_at(const Effect& effect, uint32_t elapsed, uint8_t& r, uint8_t& g, uint8_t& b) {
  const uint32_t t = cycle_phase(effect, elapsed);
  r = blend(effect.red, effect.red2, t);
  g = blend(effect.green, effect.green2, t);
  b = blend(effect.blue, effect.blue2, t);
}

// One frame, and only when it says something new: a frame is a write on the wire and
// the light is also a cost (docs/75).
void paint(uint8_t r, uint8_t g, uint8_t b, int32_t pixel) {
  if (g_led == nullptr) return;
  const uint8_t cr = channel(r);
  const uint8_t cg = channel(g);
  const uint8_t cb = channel(b);
  const bool same = cr == g_shown_red && cg == g_shown_green && cb == g_shown_blue;
  if (same && !g_dirty) return;
  // The frame on the wire, which is the only part of the light that costs a device call (docs/75).
  meter::Scope scope(meter::kLedShow);
  if (pixel >= 0) {
    // A strip shows one light and the rest is dark: the frame is the whole strip, so the
    // rest of it has to be cleared or the light of last frame stays on (docs/30).
    g_led->fill(0, 0, 0);
    g_led->pixel(static_cast<uint32_t>(pixel), cr, cg, cb);
  } else {
    g_led->fill(cr, cg, cb);
  }
  g_led->show();
  g_shown_red = cr;
  g_shown_green = cg;
  g_shown_blue = cb;
  g_dirty = false;
}

// The maker's four effects. Dim on purpose —**twenty out of 255**— because a light that says
// something does not have to be the brightest thing on the desk, and every milliamp counts on a
// board that wants to sleep; an app that wants more asks for it, and the board's own ceiling is
// still what stops an LED from cooking (docs/30, docs/50, docs/75). Each one **ramps** to a second
// colour across its cycle, which is what makes a colour say something and not just be a colour.
// The boot is a white breath of four and it **ends**: a light left breathing on a desk all day is
// power spent by nobody (docs/30).
Effect default_effect(Trigger trigger) {
  Effect e;
  e.level = 20;
  switch (trigger) {
    case Trigger::kBoot:
      e.kind = EffectKind::kBreathe;
      e.red = 255;
      e.green = 255;
      e.blue = 255;
      e.red2 = 120;
      e.green2 = 180;
      e.blue2 = 255;
      // **A breath three times longer** (0.190.234, the owner: *«make the breath leds animation three times longer»): five
      // seconds was the rhythm of a person sitting and now it is fifteen, so a cycle of fifteen seconds per turn and four turns —a minute
      // of boot—, and the gesture is the same: what changes is the time it takes to happen (docs/30, docs/50).
      e.period_ms = 15000;
      e.cycles = 4;
      break;
    case Trigger::kRadio:
      // **A blue breath and not a blink** (0.190.182, the owner: *«while bluetooth is active on the M5Atom, I want the led to be blue and with
      // the "breathe" sequence, if the bluetooth stops, the led goes off»*): the radio working is a **state** and not an event —it lasts as long
      // as the keyboard does— and a state that lasts is said with a breath; the blink is for something that has to be noticed, and a light
      // that blinks for hours is a light nobody looks at any more. **And it is the moment of the two radios**: the Wi-Fi and the keyboard say the same
      // with the same drawing, because what a person reads is «the radio works» and not which of the two (docs/30, docs/50).
      e.kind = EffectKind::kBreathe;
      e.red = 0;
      e.green = 0;
      e.blue = 255;
      e.red2 = 0;
      e.green2 = 55;
      e.blue2 = 170;
      // **And the radio's, too** (0.190.234): three thousand two hundred were eight seconds of cycle with the deceleration curve of the breath, and
      // now they are nine thousand six hundred —three times— because the gesture of the house is one and not two (docs/30, docs/50).
      e.period_ms = 9600;
      e.cycles = 0;  // as long as the radio is up
      // **A little more than the others and still dim**: this light is the only thing that says the keyboard is on —there is no page or
      // console that says it— and twenty out of two hundred and fifty-five cannot be seen on a real LED. Forty-eight is a fifth of the
      // brightness and it is still a signal light and not a lamp (docs/30, docs/75).
      e.level = 48;
      break;
    case Trigger::kAlarm:
      e.kind = EffectKind::kBounce;
      e.red = 0;
      e.green = 200;
      e.blue = 170;
      e.red2 = 0;
      e.green2 = 255;
      e.blue2 = 60;
      e.period_ms = 700;
      e.cycles = 3;
      break;
    case Trigger::kError:
    default:
      e.kind = EffectKind::kSos;
      e.red = 255;
      e.green = 0;
      e.blue = 0;
      e.red2 = 255;
      e.green2 = 120;
      e.blue2 = 0;
      e.period_ms = 200;
      e.cycles = 2;
      break;
  }
  return e;
}

// **The blue of the house, twice** (1.0.2): the same blue as the radio's breath and the same level, because a linked device and a
// radio that works have to be the same light and not two blues a person has to compare. `red2/green2/blue2` are the colour and not a second
// colour: the quiet must not crawl anywhere (docs/30).
Effect bluetooth_effect(bool traffic) {
  Effect e;
  e.kind = traffic ? EffectKind::kBlink : EffectKind::kSteady;
  e.red = 0;
  e.green = 0;
  e.blue = 255;
  e.red2 = 0;
  e.green2 = 0;
  e.blue2 = 255;
  e.period_ms = traffic ? kTrafficPeriodMs : 9600;
  e.cycles = 0;  // as long as the device is there, and as long as the data is going
  e.level = 48;
  return e;
}

void defaults() {
  for (uint32_t i = 0; i < kTriggerCount; ++i) {
    g_system[i] = default_effect(static_cast<Trigger>(i));
  }
  g_linked = bluetooth_effect(false);
  g_traffic_light = bluetooth_effect(true);
}

// The layer the light is showing, if any: a moment wins over the radio, the radio wins over the
// boot's idle breath, and the idle breath wins over nothing at all. `elapsed` comes out as the time
// since that layer began, so the effect is painted where it is and not where it would have been
// (docs/30).
//
// Giving the app its light back is **not** done here: `poll` does it before it paints anything, so
// the frame of that turn is the app's and not black (docs/30).
const Effect* system_now(int64_t now, uint32_t& elapsed) {
  // **On a backlight the system says nothing** (0.190.112): it is one line in the one place that decides whether the board is saying
  // something, so no path —the moment, Bluetooth, the radio, the breath— can skip it (docs/30, docs/50).
  if (g_led != nullptr && g_led->role() == hal::LedRole::kBacklight) return nullptr;
  if (g_has_note) {
    if (now < g_note_end) {
      const Effect& e = g_system[static_cast<uint32_t>(g_note)];
      if (e.kind != EffectKind::kNone) {
        elapsed = static_cast<uint32_t>(now - g_note_start);
        return &e;
      }
    }
  }
  // **Bluetooth has three ways of saying itself** (1.0.2, the owner: *«While bluetooth works on the atom I want the blue led, if it has no device
  // associated I want the led to do the fade effect. If there is a device I want fixed blue. And if data is sent I would like it to blink»*): without
  // anyone on the other side, the usual breath; with a device, still; with data passing, a blink while it passes and **then alone** to still,
  // which is what makes the blink go still on its own when the sound stops, and not that it stays there (docs/30, docs/50).
  //
  // It goes **before** `g_radio` because the two are the radio: if the Wi-Fi also works and there is a speaker linked, what a person looks at is
  // the device they have there, not the network they got (docs/30).
  {
    const uint32_t calls = bt::data_calls();
    if (bt::radio_is_working()) {
      if (calls > g_traffic_calls) {
        if (!g_traffic) {
          g_traffic = true;
          g_traffic_start = now;
        }
        g_traffic_until = now + static_cast<int64_t>(kTrafficHoldMs);
      }
      g_traffic_calls = calls;
      if (g_traffic && now >= g_traffic_until) g_traffic = false;
      if (g_traffic) {
        elapsed = static_cast<uint32_t>(now - g_traffic_start);
        return &g_traffic_light;
      }
      if (bt::a_peer_is_there()) {
        elapsed = 0;  // a light that is there has no time, and the quiet does not look at the clock
        return &g_linked;
      }
    } else {
      // **What happened before this connection does not count**: the sound source counter goes back to zero when the stream closes, and a light that
      // remembers a number from a dead connection would blink once on the first song of the next one (docs/30).
      g_traffic = false;
      g_traffic_calls = calls;
    }
  }
  if (g_radio) {
    const Effect& e = g_system[static_cast<uint32_t>(Trigger::kRadio)];
    if (e.kind != EffectKind::kNone) {
      elapsed = static_cast<uint32_t>(now - g_radio_start);
      return &e;
    }
  }
  // **And the Bluetooth is the same radio working** (0.190.182): the kernel asks the radio itself instead of the board telling it,
  // so the `net` does not have to know that the keyboard exists nor are there two counters that can fall out of step. **When the Bluetooth stops
  // this layer disappears and the light goes out on its own**, which is exactly what the owner has asked for: no call for a shutdown, no colour left (docs/30,
  // docs/50).
  //
  // **And the two sides count** (0.190.195, the owner: *«because the led of kRadio only jumps if it is dev on… kRadio has to jump with bt on/off and
  // that is it»*): being a keyboard for somebody and listening to somebody are both the radio working, and the light must not tell which of the two
  // asked for it (docs/30).
  if (bt::radio_is_working()) {
    const Effect& e = g_system[static_cast<uint32_t>(Trigger::kRadio)];
    if (e.kind != EffectKind::kNone) {
      elapsed = static_cast<uint32_t>(now - bt::on_since_ms());
      return &e;
    }
  }
  if (g_idle) {
    if (now < g_idle_end) {
      const Effect& e = g_system[static_cast<uint32_t>(Trigger::kBoot)];
      if (e.kind != EffectKind::kNone) {
        elapsed = static_cast<uint32_t>(now - g_idle_start);
        return &e;
      }
    } else {
      g_idle = false;
    }
  }
  return nullptr;
}

// ---- the interpreter's side of the light ---------------------------------
// The interpreter speaks plain numbers (`luabind::LedEffectSpec`) so nobody has to share
// a header for one message, and these are the two translations, in one place (docs/30).

luabind::LedEffectSpec to_spec(const Effect& effect) {
  luabind::LedEffectSpec spec = {};
  spec.kind = static_cast<uint8_t>(effect.kind);
  spec.red = effect.red;
  spec.green = effect.green;
  spec.blue = effect.blue;
  spec.red2 = effect.red2;
  spec.green2 = effect.green2;
  spec.blue2 = effect.blue2;
  spec.period_ms = effect.period_ms;
  spec.cycles = effect.cycles;
  spec.pixel = effect.pixel;
  spec.level = effect.level;
  return spec;
}

Effect to_effect(const luabind::LedEffectSpec& spec) {
  Effect effect;
  effect.kind = static_cast<EffectKind>(spec.kind);
  effect.red = spec.red;
  effect.green = spec.green;
  effect.blue = spec.blue;
  effect.red2 = spec.red2;
  effect.green2 = spec.green2;
  effect.blue2 = spec.blue2;
  effect.period_ms = spec.period_ms;
  effect.cycles = spec.cycles;
  effect.pixel = spec.pixel;
  effect.level = spec.level;
  return effect;
}

bool op_play(const luabind::LedEffectSpec& spec) { return play(to_effect(spec)); }

void op_stop(uint32_t fade_ms) { stop(fade_ms); }

bool op_effect(luabind::LedEffectSpec& out, uint32_t& elapsed_ms) {
  Effect effect;
  if (!current_effect(effect, elapsed_ms)) return false;
  out = to_spec(effect);
  return true;
}

bool op_system_effect(uint8_t trigger, luabind::LedEffectSpec& out) {
  Effect effect;
  if (!system_effect(static_cast<Trigger>(trigger), effect)) return false;
  out = to_spec(effect);
  return true;
}

bool op_set_system_effect(uint8_t trigger, const luabind::LedEffectSpec& spec) {
  return set_system_effect(static_cast<Trigger>(trigger), to_effect(spec));
}

void op_restore_system_effect(uint8_t trigger) {
  restore_system_effect(static_cast<Trigger>(trigger));
}

const char* op_effect_name(uint8_t kind) { return effect_name(static_cast<EffectKind>(kind)); }

bool op_effect_from_name(const char* name, uint8_t& kind) {
  EffectKind found;
  if (!effect_from_name(name, found)) return false;
  kind = static_cast<uint8_t>(found);
  return true;
}

const char* op_trigger_name(uint8_t trigger) { return trigger_name(static_cast<Trigger>(trigger)); }

bool op_trigger_from_name(const char* name, uint8_t& trigger) {
  Trigger found;
  if (!trigger_from_name(name, found)) return false;
  trigger = static_cast<uint8_t>(found);
  return true;
}

}  // namespace

const char* effect_name(EffectKind kind) {
  switch (kind) {
    case EffectKind::kNone:
      return "none";
    case EffectKind::kBreathe:
      return "breathe";
    case EffectKind::kBlink:
      return "blink";
    case EffectKind::kSos:
      return "sos";
    case EffectKind::kBounce:
      return "bounce";
    case EffectKind::kSteady:
      return "steady";
  }
  return nullptr;
}

bool effect_from_name(const char* name, EffectKind& out) {
  if (name == nullptr) return false;
  if (strcmp(name, "none") == 0 || strcmp(name, "off") == 0) {
    out = EffectKind::kNone;
    return true;
  }
  for (uint32_t i = 0; i <= static_cast<uint32_t>(EffectKind::kSteady); ++i) {
    const EffectKind kind = static_cast<EffectKind>(i);
    const char* candidate = effect_name(kind);
    if (candidate != nullptr && strcmp(name, candidate) == 0) {
      out = kind;
      return true;
    }
  }
  return false;
}

const char* trigger_name(Trigger trigger) {
  switch (trigger) {
    case Trigger::kError:
      return "error";
    case Trigger::kAlarm:
      return "alarm";
    case Trigger::kRadio:
      return "radio";
    case Trigger::kBoot:
      return "boot";
  }
  return nullptr;
}

bool trigger_from_name(const char* name, Trigger& out) {
  if (name == nullptr) return false;
  for (uint32_t i = 0; i < kTriggerCount; ++i) {
    const Trigger trigger = static_cast<Trigger>(i);
    if (strcmp(name, trigger_name(trigger)) == 0) {
      out = trigger;
      return true;
    }
  }
  return false;
}

// **The name of the light's role, which the board's chip says** (0.190.106): a board without a light answers `light` and not nothing, because
// a page that asks does it with an answer and not with a null (docs/30).
const char* role_name() { return (g_led != nullptr) ? hal::led_role_name(g_led->role()) : "light"; }

bool boot(hal::IPlatform& platform, bool the_glass_waits) {
  g_platform = &platform;
  g_led = platform.led();
  g_glass_waits = the_glass_waits;
  g_breathe_on_a_cable = false;
  g_breathe_start = 0;
  g_cable_asked_ms = -1;
  if (the_glass_waits) {
    // **Said, because a dark glass that is not explained is a broken glass** (0.190.161, the owner: *«does the shutdown and the switch-on of the
    // backlight come out in the log?»*): a wake for an alarm has nobody in front, so the light waits for a page and the line says so (docs/30, docs/50).
    log_markf("LED", "the glass's light waits: this boot came back for an alarm and has nothing to show yet");
  }
  g_has_colour = false;
  g_painted = false;
  g_effect = Effect();
  g_effect_start = 0;
  g_fading = false;
  g_fade_ms = 0;
  g_radio = false;
  g_radio_start = 0;
  g_traffic = false;
  g_traffic_start = 0;
  g_traffic_until = 0;
  g_traffic_calls = 0;
  g_idle = false;
  g_idle_start = 0;
  g_idle_end = 0;
  g_has_note = false;
  g_saved = SavedLight();
  g_released = false;
  g_dirty = true;
  g_shown_red = 0;
  g_shown_green = 0;
  g_shown_blue = 0;
  defaults();

  // What an app may ask for. Without a light the operations stay absent and led.*
  // answers E_UNSUPPORTED instead of pretending (docs/30).
  luabind::LedOps ops = {};
  if (g_led != nullptr) {
    ops.count = &count;
    ops.max_value = &max_value;
    ops.set_colour = &set_colour;
    ops.set_pixel = &set_pixel;
    ops.clear_colour = &clear_colour;
    ops.has_colour = &has_colour;
    ops.play = &op_play;
    ops.stop = &op_stop;
    ops.effect = &op_effect;
    ops.system_effect = &op_system_effect;
    ops.set_system_effect = &op_set_system_effect;
    ops.restore_system_effect = &op_restore_system_effect;
    ops.effect_name = &op_effect_name;
    ops.effect_from_name = &op_effect_from_name;
    ops.trigger_name = &op_trigger_name;
    ops.trigger_from_name = &op_trigger_from_name;
    // **And what this light is, said by the board** (0.190.106): `led.caps().role` and `.backlight` come out of here (docs/30, docs/50).
    ops.role = &role_name;
  }
  luabind::set_led_ops(ops);

  if (g_led == nullptr) return false;
  // The light starts off: a chip that restarted with a lit light would be saying
  // something the new boot has not decided (docs/50). The white breath of the boot says
  // it on the turn after this one (docs/30).
  // **And on a backlight this pass is not needed** (0.190.112): the driver of the glass's light is born at zero duty, so the black
  // is already there and what the first frame has to say is the chosen level and not two things (docs/50, docs/75).
  if (!is_a_backlight()) {
    // One frame of the wire, the same cost as any other (docs/75).
    meter::Scope scope(meter::kLedShow);
    g_led->fill(0, 0, 0);
    g_led->show();
  }
  // **And on a backlight the breath of the boot is not said** (0.190.112): the light of the glass does not talk, so what there
  // is when it comes on is the level a person has chosen and nothing more (docs/30, docs/50).
  if (!is_a_backlight()) note(Trigger::kBoot);
  // **And the light of the glass, if the board has one** (0.190.106): the rest is the level a person chose, so the panel comes up lit when the
  // switch says so (docs/30, docs/50). **And it does not come on if this boot is an alarm** (0.190.161, the owner: *«When it wakes from a
  // deepsleep for an alarm the backlight must not come on and go back to sleep»*): the board came back to take a sample and goes down
  // again, so a light that comes on and goes out in two seconds is exactly the blink that an alarm must not make.
  apply_the_backlight();
  return true;
}

bool available() { return g_led != nullptr; }

uint32_t count() { return (g_led != nullptr) ? g_led->count() : 0; }

uint32_t max_value() { return (g_led != nullptr) ? g_led->max_value() : 0; }

bool playing() { return g_effect.kind != EffectKind::kNone; }

bool has_colour() { return g_has_colour || playing(); }

// A moment is being said right now. It is what "the light is busy" means, and it is asked of the
// clock and not of the flag, because a flag that says yes and a clock that says it is over are the
// same thing one turn apart (docs/30).
bool busy() { return g_led != nullptr && g_has_note && now_ms() < g_note_end; }

bool released() {
  const bool was = g_released;
  g_released = false;
  return was;
}

void set_state(State state) {
  // **And the radio does not blink on a backlight either** (0.190.112): the blink of the radio is the board saying something, and the
  // light of the glass says nothing —what it does is light up what is painted there— (docs/30, docs/50).
  const bool radio = (state == State::kRadio) && g_led != nullptr && g_led->role() != hal::LedRole::kBacklight;
  if (radio && !g_radio) g_radio_start = now_ms();
  g_radio = radio;
  g_dirty = true;
}

bool set_colour(uint8_t r, uint8_t g, uint8_t b) {
  if (g_led == nullptr) return false;
  // To touch the light by hand nothing has to be animating it: while the system is saying an alarm
  // or a failure the app waits for its `on_light()` and asks again, and while its own effect plays
  // it stops that first (docs/30).
  if (busy() || playing()) return false;
  // The background —the radio's blink, the boot's breath— is not an animation to wait for: an app
  // that asks for a colour simply says something else, and the boot's breath is a message that has
  // been said and does not come back (docs/30).
  g_idle = false;
  g_has_colour = true;
  // One colour is the whole light again, even if the app had painted a frame
  // before: the last thing it asked for is what it gets (docs/30).
  g_painted = false;
  g_dirty = true;
  g_red = channel(r);
  g_green = channel(g);
  g_blue = channel(b);
  return true;
}

bool set_pixel(uint32_t index, uint8_t r, uint8_t g, uint8_t b) {
  if (g_led == nullptr) return false;
  if (busy() || playing()) return false;
  if (!g_led->pixel(index, channel(r), channel(g), channel(b))) return false;
  g_idle = false;
  g_has_colour = true;
  g_painted = true;
  g_dirty = true;
  return true;
}

void clear_colour() {
  // A board with no light has nothing to give back, and this is the step that has to
  // cost nothing there (docs/30).
  if (g_led == nullptr) return;
  g_has_colour = false;
  g_painted = false;
  g_effect = Effect();
  g_effect_start = 0;
  g_fading = false;
  // The app is gone: there is nothing of it to give back when a moment ends, and nothing to tell
  // (docs/30).
  g_saved = SavedLight();
  g_released = false;
  // Also a painted frame has to be given back: leaving the app's lights on would be
  // a light that outlives its app (docs/75).
  g_dirty = true;
}

bool play(const Effect& effect) {
  if (g_led == nullptr) return false;
  if (effect.kind == EffectKind::kNone) {
    stop(0);
    return true;
  }
  // The light is busy with a moment: an app that wants it back waits for `on_light()` (docs/30).
  if (busy()) return false;
  if (effect.pixel >= 0 && static_cast<uint32_t>(effect.pixel) >= g_led->count()) {
    return false;
  }
  g_effect = effect;
  // An effect whose second colour was not set is a light of one colour and not a ramp to black:
  // the ramp is between two ends and the plain case is both ends equal (docs/30).
  if (effect.red2 == 0 && effect.green2 == 0 && effect.blue2 == 0) {
    g_effect.red2 = effect.red;
    g_effect.green2 = effect.green;
    g_effect.blue2 = effect.blue;
  }
  g_effect.period_ms = period_of(effect);
  g_effect_start = now_ms();
  g_idle = false;
  g_has_colour = false;
  g_painted = false;
  g_fading = false;
  g_dirty = true;
  return true;
}

bool take(uint8_t r, uint8_t g, uint8_t b) {
  if (g_led == nullptr) return false;
  // A person outranks a machine: whatever was being said stops, nothing is put back and nothing is
  // announced, because the person is looking at the light (docs/30).
  g_has_note = false;
  g_idle = false;
  g_saved = SavedLight();
  g_released = false;
  g_effect = Effect();
  g_effect_start = 0;
  g_fading = false;
  g_has_colour = true;
  g_painted = false;
  g_red = channel(r);
  g_green = channel(g);
  g_blue = channel(b);
  g_dirty = true;
  return true;
}

void stop(uint32_t fade_ms) {
  if (g_led == nullptr) return;
  g_effect = Effect();
  g_effect_start = 0;
  if (fade_ms > 0) {
    g_fading = true;
    g_fade_start = now_ms();
    g_fade_ms = fade_ms;
    g_fade_red = g_shown_red;
    g_fade_green = g_shown_green;
    g_fade_blue = g_shown_blue;
    g_dirty = true;
    return;
  }
  g_fading = false;
  g_fade_ms = 0;
  // Giving it back is giving it back: the app's colour goes too, and whatever the system
  // is saying shows again (docs/30).
  g_has_colour = false;
  g_painted = false;
  g_dirty = true;
}

bool current_effect(Effect& out, uint32_t& elapsed_ms) {
  if (g_effect.kind == EffectKind::kNone) return false;
  out = g_effect;
  elapsed_ms = static_cast<uint32_t>(now_ms() - g_effect_start);
  return true;
}

bool system_effect(Trigger trigger, Effect& out) {
  if (static_cast<uint32_t>(trigger) >= kTriggerCount) return false;
  out = g_system[static_cast<uint32_t>(trigger)];
  return true;
}

bool set_system_effect(Trigger trigger, const Effect& effect) {
  if (static_cast<uint32_t>(trigger) >= kTriggerCount) return false;
  Effect copy = effect;
  copy.period_ms = period_of(effect);
  // Same rule as `play`: one colour unless a second one is given (docs/30).
  if (copy.red2 == 0 && copy.green2 == 0 && copy.blue2 == 0) {
    copy.red2 = copy.red;
    copy.green2 = copy.green;
    copy.blue2 = copy.blue;
  }
  // A light of the strip that is not there is not a light: the whole light instead of a
  // frame that paints nothing (docs/30).
  if (copy.pixel >= 0 && (g_led == nullptr || static_cast<uint32_t>(copy.pixel) >= g_led->count())) {
    copy.pixel = -1;
  }
  g_system[static_cast<uint32_t>(trigger)] = copy;
  return true;
}

void restore_system_effect(Trigger trigger) {
  if (static_cast<uint32_t>(trigger) >= kTriggerCount) return;
  g_system[static_cast<uint32_t>(trigger)] = default_effect(trigger);
}

void note(Trigger trigger) {
  if (g_led == nullptr) return;
  // **A backlight does not say things** (0.190.112, the owner: *«When starting a board with led the SOS for errors and the breathing are done... Do not
  // do it on this board, when it declares itself backlight it is not touched at first»*). A light the board declares as a **backlight** is the glass's
  // illumination: the breath of the boot and the SOS of a failure are a **language** and this one has no language to speak with —it would
  // light the whole screen to say something nobody asked to read—. So no moment of the system touches it: neither the breath, nor the SOS, nor the
  // radio, nor the alarm. What does govern it is the level a person chooses (*Use backlight*) and, if an app asks it for a colour, the colour
  // (docs/30, docs/50).
  if (g_led->role() == hal::LedRole::kBacklight) return;
  if (static_cast<uint32_t>(trigger) >= kTriggerCount) return;
  const Effect& e = g_system[static_cast<uint32_t>(trigger)];
  if (e.kind == EffectKind::kNone) return;
  const int64_t now = now_ms();
  // A moment always ends, so a system effect with no count says its piece once: a light that stays
  // on for ever is a light nobody asked for (docs/30, docs/75).
  const uint32_t rounds = (e.cycles == 0) ? 1 : e.cycles;
  const int64_t span = static_cast<int64_t>(cycle_length(e)) * rounds;

  // The boot is an **idle** effect and not a moment: it takes the light from nobody and an app that
  // comes along replaces it without waiting or being told (docs/30).
  if (trigger == Trigger::kBoot) {
    g_idle = true;
    g_idle_start = now;
    g_idle_end = now + span;
    g_dirty = true;
    return;
  }

  // A moment that is running is only interrupted by one that says more: an alarm does not talk
  // over a failure, and the light that is already busy does not save itself twice (docs/30).
  if (g_has_note && now < g_note_end &&
      static_cast<uint32_t>(trigger) > static_cast<uint32_t>(g_note)) {
    return;
  }

  // The interruption: what the app had is written down and cleared, so the moment is seen alone and
  // can be given back exactly as it was (docs/30).
  if (!g_saved.valid && (g_has_colour || g_effect.kind != EffectKind::kNone)) {
    g_saved.valid = true;
    g_saved.has_colour = g_has_colour;
    g_saved.painted = g_painted;
    g_saved.red = g_red;
    g_saved.green = g_green;
    g_saved.blue = g_blue;
    g_saved.effect = g_effect;
    g_saved.effect_elapsed =
        (g_effect.kind != EffectKind::kNone) ? static_cast<uint32_t>(now - g_effect_start) : 0;
  }
  g_has_colour = false;
  g_painted = false;
  g_effect = Effect();
  g_effect_start = 0;
  g_fading = false;
  g_has_note = true;
  g_note = trigger;
  g_note_start = now;
  g_note_end = now + span;
  g_dirty = true;
}

int32_t next_frame_ms() {
  if (g_led == nullptr) return -1;
  if (g_effect.kind != EffectKind::kNone || g_fading) return static_cast<int32_t>(kFrameMs);
  if (g_has_colour) return g_dirty ? 0 : -1;
  if (g_has_note || g_radio || g_idle || g_breathe_on_a_cable) return static_cast<int32_t>(kFrameMs);
  // **The Bluetooth is looked at, and that is why it asks for a turn** (1.0.2): without this the breath would only advance when something else woke the board,
  // so the fade would not be seen and the data would not be seen going by. A hundred milliseconds and not thirty-three: what is needed here is to look at the
  // counter, not to paint (docs/30, docs/75).
  if (bt::radio_is_working()) return static_cast<int32_t>(kBluetoothFrameMs);
  return -1;
}

bool animating() {
  if (g_led == nullptr) return false;
  if (g_effect.kind != EffectKind::kNone) return true;
  if (g_fading) return true;
  if (g_painted) return false;  // the app's own frame is still, and it is the app's
  if (g_has_colour) return false;
  if (bt::radio_is_working()) return true;
  return g_has_note || g_radio || g_idle || g_breathe_on_a_cable;
}

// A moment that ended hands the app its light back, exactly as it was and with its effect where it
// had got to: the interruption is the system's business and it does not move the app's clock
// (docs/30). The flag is the cue for `on_light()`.
void restore_saved(int64_t now) {
  if (!g_saved.valid) return;
  g_has_colour = g_saved.has_colour;
  g_painted = g_saved.painted;
  g_red = g_saved.red;
  g_green = g_saved.green;
  g_blue = g_saved.blue;
  g_effect = g_saved.effect;
  g_effect_start = now - static_cast<int64_t>(g_saved.effect_elapsed);
  g_saved = SavedLight();
  g_released = true;
  g_dirty = true;
}

// **And the glass goes back where it was when the breath ends** (0.190.164, the owner: *«When the breathe ends, if the user has backlight, go to their chosen
// light level. If not, turn it off and that is it»*): the level a person chose or black, so the rest is worked out again and painted right here
// —the last frame of the breath is just any light and not what the board says when it says nothing— (docs/30, docs/50).
bool no_one_is_talking();  // the app's colour, an effect, a fade, a note, the radio or a moment keep the light

void back_to_the_rest() {
  apply_the_backlight();
  // **And if the app has the light, it is not taken from it**: the breath was the system talking and it has stopped, so what governs is what there was
  // before the cable and the rest only comes in when there is nobody else (docs/30).
  if (!no_one_is_talking()) return;
  paint(g_rest_red, g_rest_green, g_rest_blue, -1);
}

// **The cable, asked on its own account** (0.190.162): only on a board whose light is the glass's, with the switch on **and with the glass lit**,
// so a board with no backlight does not touch the bus for nothing, a switch that is off neither and a glass a person has left at zero even
// less: a breath that lights what she has turned off is the system doing the opposite of what it has been told (docs/30, docs/50).
void ask_the_cable(int64_t now) {
  if (!is_a_backlight() || !cfg::breathe_while_charging() || !cfg::backlight()) {
    if (g_breathe_on_a_cable) {
      g_breathe_on_a_cable = false;
      g_dirty = true;
      back_to_the_rest();
      log_markf("LED", "the glass stops breathing: the light of the glass is off");
    }
    return;
  }
  // **A glass that waits for a page does not breathe**: the alarm woke the board and there is nothing to show, so the cable waits for the
  // glass to be the person's (docs/30, docs/60).
  if (g_glass_waits || g_dimmed) return;
  const int64_t every = g_breathe_on_a_cable ? kCableWhileBreathingMs : kCableEveryMs;
  if (g_cable_asked_ms >= 0 && (now - g_cable_asked_ms) < every) return;
  g_cable_asked_ms = now;
  int mv = 0;
  int pct = 0;
  bool charging = false;
  const bool known = power::battery(mv, pct, charging);
  const bool on_a_cable = known && charging;
  if (on_a_cable == g_breathe_on_a_cable) return;
  g_breathe_on_a_cable = on_a_cable;
  g_breathe_start = now;
  g_dirty = true;
  log_markf("LED", on_a_cable ? "the glass breathes: the cell is on a cable" : "the glass stops breathing: no current into the cell");
  // **And the level comes back at once**: otherwise the glass would stay at the middle of the breath, which is neither the level nor the black (docs/30).
  if (!on_a_cable) back_to_the_rest();
}

void poll() {
  if (g_led == nullptr) return;
  // **And the light of the glass, which goes out on its own** (0.190.118): the check is a comparison and it only paints on the turn it changes, so
  // the price of having it on is a subtraction per turn and two frames per minute (docs/30, docs/50).
  // **Who asks about the cable, and how often** (0.190.162): a register of the charger is a call on the bus the touch panel and the clock also
  // use, so it is asked every twenty seconds and not on every turn; the answer only paints the turn that changes (docs/30, docs/50).
  ask_the_cable(now_ms());
  dim_when_idle();
  // **While the black is mine, nothing else paints** (0.190.118): the turn leaves without touching the glass, and the turn on which there is a
  // page that animates, an effect or a note, `dim_when_idle` undoes it before getting here (docs/30, docs/50).
  if (g_dimmed) return;
  const int64_t now = now_ms();

  // A moment that is over gives the light back **before** anything is painted, so the frame of this
  // turn is the app's and not black (docs/30).
  if (g_has_note && now >= g_note_end) {
    g_has_note = false;
    restore_saved(now);
  }

  // The app's effect first: it is the app's while it lasts (docs/30).
  if (g_effect.kind != EffectKind::kNone) {
    const uint32_t elapsed = static_cast<uint32_t>(now - g_effect_start);
    const uint32_t cycle = cycle_length(g_effect);
    const bool done =
        (g_effect.cycles > 0) &&
        (static_cast<uint64_t>(elapsed) >= (static_cast<uint64_t>(cycle) * g_effect.cycles));
    if (!done) {
      const uint8_t level = level_at(g_effect, elapsed);
      uint8_t r = 0;
      uint8_t g = 0;
      uint8_t b = 0;
      shade_at(g_effect, elapsed, r, g, b);
      paint(scale(r, level), scale(g, level), scale(b, level), g_effect.pixel);
      return;
    }
    g_effect = Effect();
    g_effect_start = 0;
    g_dirty = true;
  }

  // A fade is the app's last word, and it ends in black and then hands the light back
  // (docs/30).
  if (g_fading) {
    const uint32_t elapsed = static_cast<uint32_t>(now - g_fade_start);
    if (g_fade_ms > 0 && elapsed < g_fade_ms) {
      const uint32_t level = 255 - (elapsed * 255 / g_fade_ms);
      paint(scale(g_fade_red, level), scale(g_fade_green, level), scale(g_fade_blue, level), -1);
      return;
    }
    g_fading = false;
    g_fade_ms = 0;
    g_dirty = true;
  }

  // A frame the app painted light by light goes out when it changed, and the system's
  // colours do not overwrite it while the app is in front (docs/30).
  if (g_has_colour && g_painted) {
    if (!g_dirty) return;
    g_led->show();
    g_dirty = false;
    return;
  }

  // The app's colour, if it asked for one (docs/30).
  if (g_has_colour) {
    paint(g_red, g_green, g_blue, -1);
    return;
  }

  // **And the cable, which makes it breathe** (0.190.162, the owner: *«I want the "breathe" effect on the backlight until it stops charging»*): the light of the
  // glass goes up and down while the charger says there is current into the cell, with the level the person chose, and it stops when the
  // cable goes away or the cell says it is full already —the charger puts its state at `done` and the breath ends anyway— (docs/30, docs/50).
  if (g_breathe_on_a_cable) {
    Effect breath;
    breath.kind = EffectKind::kBreathe;
    breath.red = 255;
    breath.green = 255;
    breath.blue = 255;
    breath.level = cfg::backlight_level();
    breath.pixel = -1;
    breath.period_ms = kBreathePeriodMs;
    breath.cycles = 0;  // no end: the cable is what ends it
    const uint8_t level = level_at(breath, static_cast<uint32_t>(now - g_breathe_start));
    paint(level, level, level, -1);
    return;
  }

  // What the board is doing says the rest (docs/30).
  uint32_t elapsed = 0;
  const Effect* e = system_now(now, elapsed);
  if (e == nullptr) {
    paint(g_rest_red, g_rest_green, g_rest_blue, -1);
    return;
  }
  const uint8_t level = level_at(*e, elapsed);
  uint8_t r = 0;
  uint8_t g = 0;
  uint8_t b = 0;
  shade_at(*e, elapsed, r, g, b);
  paint(scale(r, level), scale(g, level), scale(b, level), e->pixel);
}

// **What this board's light is, and what the rest has to do** (0.190.106): the board answers the role and the setting answers the level; a
// board whose light is a light of the board never comes through here and keeps its black (docs/30, docs/50).
bool is_a_backlight() { return g_led != nullptr && g_led->role() == hal::LedRole::kBacklight; }

// **A minute of quiet, and the light goes down** (0.190.118): the second is the system's and the switch is the person's. The quietness is
// `power::quiet_ms()` —the single counter of this house, the same one that makes the lock and the sleep jump—, so **anything** that
// counts as a person (a finger, a key, a byte of the console) lights the glass again without having to say anything else (docs/30, docs/60).
const int64_t kDimAfterMs = 60000;

bool is_dimmed() { return g_dimmed; }

// **A glass that waits is not a glass that is lit**: the panel is dark because this boot has nothing to show yet and not because the
// quiet took the light, and the touch of the panel must not run over a glass that lights nothing (docs/30, docs/50).
bool glass_is_lit() {
  return is_a_backlight() && cfg::backlight() && cfg::backlight_level() > 0 && !g_dimmed && !g_glass_waits;
}

bool the_glass_waits() { return g_glass_waits; }

void the_glass_is_wanted() {
  if (!g_glass_waits) return;
  g_glass_waits = false;
  // **And the quiet has nothing to say here**: the light was waiting and not dimmed, so the black of the counter is not there either
  // (a counter that was there would mean the board has been a minute with a page and nobody, and then it is the one that governs).
  g_dimmed = false;
  apply_the_backlight();
  log_markf("LED", "the glass's light is back at %u: the board has a page to show",
            static_cast<unsigned>(g_rest_red));
}

// **The black goes through the bookkeeper of what has been painted** (0.190.122, the owner: *«I do not see the backlight come back when I touch the screen again»*).
// This painted the black behind its back —`fill` and `show` bare— and left `g_shown` saying the level of before: on coming back, `paint` saw the same colour it
// thought was there, saw nothing to do and **lit nothing**, until something else of the system put the dirty flag —and that is what took so long—.
// The chosen level is still not touched: what is painted is a zero that the bookkeeper notes down (docs/30, docs/75).
void paint_the_dark() { paint(0, 0, 0, -1); }

// **The light is mine only when nobody wants it** (0.190.106): an app's colour, an effect, a fade, a note, the radio or a moment of the system
// keep the light, and what this does is step aside —and leave it as it was— until they govern again (docs/30).
bool no_one_is_talking() {
  return !g_has_colour && g_effect.kind == EffectKind::kNone && !g_fading && !g_has_note && !g_radio && !g_idle;
}

void dim_when_idle() {
  if (g_led == nullptr) return;
  const bool it_is_mine = is_a_backlight() && cfg::backlight();
  const int64_t quiet = power::quiet_ms();
  // **And the cable does not govern the counter** (0.190.272, the owner: *«It does not look like the backlight switch-off timers either …
  // when there is inactivity»*): the breath was a second condition the counter could never win, and on a board that knows how to
  // say it is charging —this one, with the BQ25896— it meant that **the glass never went out** while the cable was in. On the M5Paper
  // it was not seen because its `battery()` cannot say whether it is charging and always answers that it is not. The breath is something the board says
  // while somebody is near and the black is the answer to an hour with nobody: **the quiet wins**, and the breath stops when the
  // black comes and comes back when the glass is lit (docs/30, docs/50).
  const bool dark = it_is_mine && cfg::dim_when_idle() && no_one_is_talking() && quiet >= kDimAfterMs;
  if (dark == g_dimmed) return;
  g_dimmed = dark;
  if (g_dimmed) {
    paint_the_dark();
    // **And the breath stops with the black**: if it stayed on, the next frame would light the glass again and, on top of that, the kernel
    // would see a light that animates and would not let the board go to sleep through inactivity (`led::animating`). It is asked again when the
    // light comes back, because `ask_the_cable` looks at nothing while the glass is dark (docs/30, docs/50).
    if (g_breathe_on_a_cable) {
      g_breathe_on_a_cable = false;
      g_cable_asked_ms = -1;
      log_markf("LED", "the glass stops breathing: the quiet took the light");
    }
    // **The shutdown, said** (0.190.122): it is the answer to «does the shutdown and the switch-on of the backlight come out in the log?» —it did not— and the number needed to
    // know whether the minute is what a person believes. Like the lines of the settings, it is a mark and not a trace: the level does not filter it (docs/30, docs/75).
    log_markf("LED", "the glass's light is out: %lld s with nobody on the board", static_cast<long long>(quiet / 1000));
    return;
  }
  // **Lighting it again is going back to the level the person chose**, which the black had not touched (docs/30).
  apply_the_backlight();
  log_markf("LED", "the glass's light is back at %u: the board is in use again", static_cast<unsigned>(g_rest_red));
}

bool wake_the_light() {
  // **A glass that waits comes on with the first finger and the finger presses nothing** (0.190.161): the same rule as the glass the quiet took,
  // because the person who arrives at a board that has woken for an alarm finds the same dark glass (docs/30, docs/50).
  if (g_glass_waits) {
    the_glass_is_wanted();
    return true;
  }
  if (!g_dimmed) return false;
  g_dimmed = false;
  apply_the_backlight();
  // **And the finger that has lit it, said**: the line before says the time of the shutdown and this one what has undone it, which is the pair that is looked for when
  // a person says the light does not come back (docs/30, docs/50).
  log_markf("LED", "the glass's light is back at %u: a finger on the glass", static_cast<unsigned>(g_rest_red));
  return true;
}

void apply_the_backlight() {
  if (g_led == nullptr) return;
  // **And a status light does not come on for a setting that is not its own**: a board that has a light and no backlight keeps the black of always, and the
  // switch of the page does nothing to it (0.190.17, docs/30).
  const uint8_t level =
      (is_a_backlight() && cfg::backlight() && !g_glass_waits) ? cfg::backlight_level() : 0;
  g_rest_red = level;
  g_rest_green = level;
  g_rest_blue = level;
  // **If the light already says something else, it is not taken from it** (0.190.106): an effect that is playing, a moment of the system, a fade or a colour an
  // app has taken keep the light; the new rest is what it goes back to, and the next `poll` puts it there (docs/30).
  const bool silent = !g_has_colour && g_effect.kind == EffectKind::kNone && !g_fading && !g_has_note && !g_radio && !g_idle;
  if (!silent) {
    g_dirty = true;
    return;
  }
  {
    meter::Scope scope(meter::kLedShow);
    paint(g_rest_red, g_rest_green, g_rest_blue, -1);
  }
}

void current(uint8_t& r, uint8_t& g, uint8_t& b) {
  r = g_shown_red;
  g = g_shown_green;
  b = g_shown_blue;
}

}  // namespace led
}  // namespace kernel
