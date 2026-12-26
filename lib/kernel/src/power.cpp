// The energy policy: the board can stop its clocks, and this is the one place that
// says when, what is said to the app first and what is read afterwards (docs/90).
#include "board/identity.h"
#include "kernel/meter.h"
#include "kernel/panel.h"
#include "kernel/power.h"

#include "kernel/cfg.h"
#include "kernel/led.h"
#include "kernel/touch.h"
#include "kernel/lock.h"
#include "kernel/splash.h"
#include "kernel/ui.h"
#include "kernel/vfs.h"

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "kernel/shell.h"
#include "kernel/led.h"
#include "kernel/log.h"
#include "kernel/session.h"
#include "kernel/serial.h"
#include "alarms/alarms.h"
#include "hal/alarm.h"
#include "luabind/luabind.h"
#include "pal/pal.h"

namespace kernel {
namespace power {
namespace {

hal::IPower* g_power = nullptr;
hal::IClock* g_clock = nullptr;
hal::IKeyValue* g_nvs = nullptr;
uint32_t g_caps = 0;
bool g_keep_awake = false;

// A sleep that an app asked for, waiting for the next turn: what is running cannot
// be closed from inside its own call (docs/30).
bool g_pending = false;
bool g_pending_from_app = false;
hal::SleepMode g_pending_mode = hal::SleepMode::kLight;
int64_t g_pending_at = 0;

// Where a sleep leaves its note. One namespace and three short keys: the app in
// front, the file it was opened with, and the hour it was told to come back.
const char kNs[] = "session";
const char kAppKey[] = "app";
const char kPathKey[] = "path";
// **And who held the cable** (0.190.278): an app that went to sleep in the background has to come back in the background, or a board that
// wakes with the launcher on the glass leaves the prompt mute —the app in front owns the console and the person is not typing at it—.
// The console travels with the chain, and a deep sleep is the only thing that breaks the chain (docs/30, docs/60, docs/90).
const char kDetachedKey[] = "detached";
const char kWakeKey[] = "wake_at";
const size_t kIdCap = 32;
const size_t kPathCap = 128;

// Where the last wake leaves its number: how far it was from the hour it was given, and
// what brought it back. The console line is one boot earlier and gone, so the number that
// decides whether the wake has to move to the clock chip has to be readable afterwards
// (docs/50, docs/60, docs/90).
const char kPowerNs[] = "power";
const char kDriftKey[] = "drift";
const char kCauseKey[] = "cause";
// **The mark of a deep sleep that this boot has not consumed yet** (0.189.176): the `state` of the pages has to survive
// the boot that comes back from a sleep and not the next one, and this is what tells the two apart. It is written on the way
// down and read —and erased— by `coming_back_from_a_sleep` (docs/60, docs/75).
const char kSleptKey[] = "slept";
// **A boot in silence** (0.200.70): the same kind of mark the sleep leaves, written by a system that is going to restart because a
// radio did not fit in the memory and read once by the boot that follows —which then keeps the pages and their states like a wake
// does— (docs/30, docs/50, docs/75).
const char kSilentKey[] = "silent";
// **Which radio has to be tried again** (0.200.70): two words, `bt` or `wifi`, written before the restart and read —and forgotten— by
// the boot that retries it (docs/50, docs/60).
const char kRadioKey[] = "radio";
// **What the way down leaves said for the boot that comes** (0.192.0): kind, the hour, the mV, the points, the mAh and the mA of the moment
// of leaving, in a row of text and not in a structure —a row that can be read with `sscanf` and that survives a version change
// because what is not there stays at -1 (docs/50, docs/70).
const char kBeforeKey[] = "before";
// **A person's two decisions about speed, stored** (0.190.85, the owner: *«I turned the CPU scaling off, why
// does this message come out? ... Everything has to go through the scaling, if not, the cpu goes at the maximum by default, or the speed set at
// Settings -> CPU -> Speed»*). Until today the switch and the chosen step lived **only in the RAM**: on the first restart the system
// went back to the automatic scale and to 240, that is, the person turned the scale off and the board turned it back on by itself (docs/50,
// docs/60, docs/95).
const char kCpuAutoKey[] = "cpuauto";
const char kCpuSpeedKey[] = "cpuspeed";

// The idle policy. Two numbers, and both are a decision rather than a measurement:
//
//   - the console has to be **quiet** before the board puts itself down, or a person would
//     be typing at a board that keeps powering off between two commands;
//   - a wait shorter than **twenty seconds** is not worth a power cycle. It was ten when a boot was the
//     only cost, and the way down is not: it writes the session, waits the two seconds of the card and
//     paints the picture of the sleep —the board's own log measured 2.0 s and 3.6 s on the 19/11— and a
//     wake from a power off is a boot. Ten was a sleep the board spent going down and coming back.
const int64_t kMinIdleSleepMs = 20000;
// **And the number of the quietness is a constant on the board and a variable in the suite** (0.189.182): the DRAM of a Paper is full to
// sixteen bytes and a case that had to wait the ten seconds would be a suite ten seconds slower, so what can move
// only exists where there is someone to move it (docs/60, docs/80).
//
// **The number and the variable live on the same side of the thread** (1.1.25, and it was a compiler warning): on the board `idle_quiet_ms()`
// returns the one of `/cfg` and there is nothing that moves, so the `constexpr` that was outside the suite —and the variable that came
// out of it— was read by nobody (docs/60, docs/80).
#if defined(UNIT_TEST) || defined(PIO_UNIT_TESTING)
const int64_t kIdleQuietMs = 10000;
int64_t g_idle_quiet_ms = kIdleQuietMs;
#endif

bool g_idle_allowed = true;
// **The fact that the policy cannot change, said once** (0.190.88): it lives up here because `boot()` and the switch erase it, and
// what it says is that this board will not go down by itself in this run (docs/60).
const char* g_idle_fact_said = nullptr;
// **Who has touched the board since this boot, and whether the glass has a page that is not the one of the sleep** (0.190.18). The first is what makes a
// wake for an alarm or a stage of a long wait go straight back down **and** what keeps it from going down under a finger; the second is
// the window that painted over the picture (docs/30, docs/60).
bool g_touched_since_boot = false;
bool g_a_page_on_the_glass = false;
int64_t g_last_activity_ms = 0;
// **The quietness counter has two clocks and one witness** (0.190.77, the owner of 20/11: *«When does the DeepSleep come? … the LightSleep makes
// the loop much slower and does not count the turns or you have counted the 5 minutes wrong or you erase the idle counter of the user
// when you enter light Sleep»*). The countdown before a deep sleep is one number and it was kept with the SoC's monotonic alone, so
// **whatever eats it —a nap that does not count it, a clock that goes back— leaves the board awake for ever and without
// saying anything**. Now **both** marks are stored (the monotonic and the hour) and the quietness is **the longest of the two**, and every movement carries
// its name: who moved it and when. A counter that resets itself and does not say so is the one that cannot be debugged (docs/30, docs/60, docs/95).
int64_t g_last_activity_epoch_ms = 0;
power::Hand g_last_hand = power::Hand::kBoot;
int64_t g_last_hand_ms = 0;
// **What the hour said the last time it was looked at, and what the monotonic said** (0.190.79): two marks to know whether what has moved
// between two looks is the time or the clock. An hour put by hand, a network sync or the change of hour **jump** forward or
// back, and a jump is not quietness: read as quietness, a clock put forward sleeps the board under the hand that has just put it. The
// threshold is five seconds because a nap moves the hour a second at most and the monotonic does not count it (docs/60, docs/95).
int64_t g_seen_epoch_ms = 0;
int64_t g_seen_mono_ms = 0;
const int64_t kClockStepMs = 5000;

// **The resting speed** (0.179.38): the step a person chose, which is what the board runs at when the automatic scaling is
// off and what the range is made of when it is on. The window that used to be here —`g_cpu_busy_until_ms`, the clock of a
// burst— **goes with 0.190.175**: the chip's top-step lock counts its own takes, so the window is a counter of the
// chip and not a clock of the kernel (docs/50, docs/60).
uint32_t g_cpu_rest_mhz = kRestingMhz;
// **The range the chip has now**, said once: `esp_pm_configure` is not a call to make on every turn, and a range that has
// not moved is not configured again (docs/50).
// **Whether this board scales the clock** (0.190.227, the owner: *«Turn off the Dynamic Frequency Scaling for the M5 Atom Lite and the M5 Atom Matrix.
// Only for these two models. Let them always go at 240Mhz»*): the board says it at boot and it never changes again in a run. With this false, the
// range is a single value —the top— and the switch of the page and `power auto` say it and do nothing (docs/50, docs/60).
bool g_fixed_clock = false;
uint32_t g_range_low = 0;
uint32_t g_range_high = 0;
// **The policy and the floor and the ceiling, in a single byte** (0.189.94, 0.189.107): the automatic policy is the fourth bit and the
// steps the person allows are the low three. **Since 0.190.175 the middle one is not used** (the owner: *«the middle toggle, out»*):
// with the chip's DFS what there is is a floor and a ceiling, and a frequency between the two is chosen by the chip and not by our mask.
// **The two used to be a bool and a byte**, which is eight bytes of `.bss` with their padding in a build whose `dram0.bss`
// overflowed by eight the day the second one arrived (docs/75).
const uint8_t kAllowedMask = 0x05;  // 80 and 240: the floor and the ceiling the chip is allowed to move between
const uint8_t kAutoBit = 0x08;
uint8_t g_cpu_policy = static_cast<uint8_t>(kAllowedMask | kAutoBit);

bool policy_is_auto() { return (g_cpu_policy & kAutoBit) != 0; }

void set_policy(bool on) {
  g_cpu_policy = on ? static_cast<uint8_t>(g_cpu_policy | kAutoBit)
                    : static_cast<uint8_t>(g_cpu_policy & ~kAutoBit);
}

// **The steps the policy may use**, and a byte with none of them is read as the three: a governor with no step is not a
// government (docs/50).
uint8_t allowed_bits() {
  const uint8_t mask = static_cast<uint8_t>(g_cpu_policy & kAllowedMask);
  return (mask != 0) ? mask : kAllowedMask;
}

// **The floor and the ceiling of the mask** (0.190.175): the two steps that are still a setting, and the middle one that the chip decides.
uint32_t allowed_low() {
  const uint8_t mask = allowed_bits();
  if ((mask & 0x01) != 0) return kIdleMhz;
  if ((mask & 0x04) != 0) return kBusyMhz;
  return kRestingMhz;
}

uint32_t allowed_high() {
  const uint8_t mask = allowed_bits();
  if ((mask & 0x04) != 0) return kBusyMhz;
  if ((mask & 0x01) != 0) return kIdleMhz;
  return kRestingMhz;
}
// **The trend and the load governor go** (0.190.175): thirty samples of two seconds, the mean of one half against
// the other and the two levels were this system guessing what the chip now knows —`esp_pm` looks whether there are tasks ready at every
// tick change and lowers or raises the clock itself—. What the DFS cannot know is **the intention**: that a wait of the
// card is not work and that an image is, and that is still said by `work_cpu`/`wait_cpu` with the ceiling lock (docs/50, docs/60).
// The hour the board was woken early for. The clock reaches a day at most, so a longer wait is
// armed in stages, and a stage is **not** the wake: the app must not come back until its hour
// (docs/60).
int64_t g_coming_back_at = 0;

// **The return that was for an alarm** (0.189.182): set by the boot and read by the two places that would otherwise paint the
// glass or keep the board awake, and by `sleep` when it goes down again (docs/60).
bool g_for_an_alarm = false;

// **What has woken the board, read once** (0.189.182): the chip's answer belongs to the boot that reads it —and it is read
// in `note_the_boot`, which is the first thing a boot does and the only one that has the platform before anything paints—,
// because `power::boot` arrives later and the question is of the boot and not of the door (docs/50, docs/60).
bool g_woke_by_an_alarm = false;

// **Whether the last sleep has been a restart of the chip** (0.190.68): `sleep` sets it when the board says that the call above has not come back
// —the model of the emulator knows it and a real board never gets here— and `kernel::boot` clears it, which is where the new run begins.
// It is next to the other things of this file that are of a boot and not of a turn.
bool g_the_chip_restarted = false;

int64_t mono_now() {
  // The RTC chip, read once a turn (docs/30, docs/50).
  meter::Scope scope(meter::kClockMono);
  return (g_clock != nullptr) ? g_clock->monotonic_ms() : 0;
}

// **The hour of the board, which is the other clock of the quietness** (0.190.77): the hour of the RTC —the chip of the Paper, the `gettimeofday`
// of the core— keeps counting while the chip naps and while it is off, and zero is a board that has never been told the hour (docs/60).
int64_t epoch_now() {
  meter::Scope scope(meter::kClockNow);
  return (g_clock != nullptr) ? g_clock->epoch_ms() : 0;
}

// **Every line this file says to a person goes through the log** (0.179.55): the serial port is a copy of the ring, so a
// line written straight to the port is a line the `log` command never shows —and these are the lines a person wants
// afterwards, the wake the clock made and the sleep that was cut short—. `printf` is still not used, because it is
// buffered and its lines come out in another order than the shell's (measured on the PC, 31/10, docs/30, docs/50).
//
// **And with the shape of all the rest of the log** (0.190.289, the owner: *«There are also some messages in the log that are not in the format of the
// system»*): these lines went through `log_say`, which keeps the words and leaves them without the `[I][TAG]` prefix, and a log line that is
// not shaped like the others cannot be grepped with them. The words are the same and the prefix is `[I][POWER]`, so the `power: `
// of the beginning is no longer needed —the tag says it— (docs/30, docs/50).
void sayf(const char* format, ...) {
  char line[128];
  va_list args;
  va_start(args, format);
  const int written = vsnprintf(line, sizeof(line), format, args);
  va_end(args);
  if (written <= 0) return;
  size_t len = strlen(line);
  while (len > 0 && (line[len - 1] == '\r' || line[len - 1] == '\n')) line[--len] = '\0';
  log_printf(pal::kLogInfo, "POWER", "%s", line);
}

void write_in(const char* ns, const char* key, const char* text) {
  if (g_nvs == nullptr) return;
  // **One row for every write to the store**, erasing included: an erase is a write to the flash like
  // any other and it is the one that wears it (docs/70, docs/75).
  meter::Scope scope(meter::kKvSet);
  if (text == nullptr || text[0] == '\0') {
    g_nvs->erase(ns, key);
    return;
  }
  if (!g_nvs->set(ns, key, text, strlen(text) + 1)) {
    log_printf(pal::kLogWarn, "POWER", "the nvs did not take '%s'", key);
  }
}

bool read_in(const char* ns, const char* key, char* out, size_t cap) {
  if (g_nvs == nullptr || out == nullptr || cap == 0) return false;
  size_t len = 0;
  if (!g_nvs->get(ns, key, out, cap - 1, len) || len == 0) return false;
  out[(len < cap) ? len : cap - 1] = '\0';
  return out[0] != '\0';
}

// The number of the last sleep, kept where a person can ask for it later. It is written
// every time it is measured, so what `power last` shows is the last one and not the best
// one (docs/60).
void keep_measurement(int64_t drift_ms, const char* cause) {
  char number[24];
  snprintf(number, sizeof(number), "%+lld", static_cast<long long>(drift_ms));
  write_in(kPowerNs, kDriftKey, number);
  write_in(kPowerNs, kCauseKey, cause);
}

void write_text(const char* key, const char* text) { write_in(kNs, key, text); }

bool read_text(const char* key, char* out, size_t cap) { return read_in(kNs, key, out, cap); }

// What a deep sleep has to write down, because the RAM does not survive it: the
// app in front and the file it was opened with (docs/90).
void save_session() {
  const char* id = shell::app_id();
  if (id == nullptr || id[0] == '\0') {
    write_text(kAppKey, nullptr);
    write_text(kPathKey, nullptr);
    write_text(kDetachedKey, nullptr);
    return;
  }
  write_text(kAppKey, id);
  write_text(kPathKey, luabind::app_path());
  // **The console travels with the session** (0.190.278): two letters and not a flag, because what a board that restarts reads is text.
  write_text(kDetachedKey, shell::app_detached() ? "on" : "off");
}

// The hour this sleep was told to come back at, written where a board that
// restarted can still read it.
void save_deadline(int64_t at_epoch_ms) {
  char text[24];
  if (at_epoch_ms <= 0) {
    write_text(kWakeKey, nullptr);
    return;
  }
  snprintf(text, sizeof(text), "%lld", static_cast<long long>(at_epoch_ms));
  write_text(kWakeKey, text);
}

// The number M6 asks for: whether the board came back when it said it would. It is
// printed because it is measured and not estimated (docs/90). The note of the hour
// is the only thing that can say it, because a light sleep does not restart the
// clock and the wake cause of the chip is only read after a real sleep.
//
// `restarted` says the board came back from a boot and not from a light sleep, and it is what makes
// the number about the sleep and not about the firmware: after a restart the clock is read once the
// bootloader, the banner, the flash, the card and the settings have had their second, and counting
// that second as the clock's error is measuring the wrong thing (measured on the Paper, 31/10: a
// 20 s sleep came out 6 % off until the boot was taken out; docs/60).
void report_wake(bool restarted) {
  char text[24];
  const bool armed = read_text(kWakeKey, text, sizeof(text));
  const int64_t at = armed ? strtoll(text, nullptr, 10) : 0;
  write_text(kWakeKey, nullptr);
  if (g_clock == nullptr) return;

  // What brought the board back. Which of the two clocks armed the wake decides the name: the
  // chip's own timer on a board that kept the power on, or the clock chip's quartz on a board that
  // was off (docs/50, docs/60).
  const hal::WakeCause woke = g_clock->last_wake();
  const bool by_clock = (woke == hal::WakeCause::kClock);
  const char* how = "the power coming back";
  const char* cause = "power";
  switch (woke) {
    case hal::WakeCause::kTimer:
      how = "the timer";
      cause = "timer";
      break;
    case hal::WakeCause::kConsole:
      how = "the console";
      cause = "console";
      break;
    case hal::WakeCause::kOther:
      how = "a button";
      cause = "button";
      break;
    case hal::WakeCause::kTouch:
      how = "the glass";
      cause = "touch";
      break;
    case hal::WakeCause::kClock:
      how = "the clock";
      cause = "clock";
      break;
    default:
      break;
  }

  const int64_t epoch = g_clock->epoch_ms();
  // The boot is only taken out of a wake that a sleep caused: a plain boot has no hour to compare
  // and the numbers there are the "cut short" ones, which say how early and not how precise.
  const bool slept = restarted && (woke != hal::WakeCause::kPowerOn);
  const int64_t uptime = slept ? g_clock->monotonic_ms() : 0;
  const int64_t error = hal::wake_error_ms(epoch, uptime, at, slept);
  if (at > 0 && epoch >= at) {
    keep_measurement(error, cause);
    sayf("woke on the %s, %+lld ms from the hour it was given", cause,
         static_cast<long long>(error));
    // Picked up by the log ring as well, so `log` shows it after the console has
    // scrolled.
    log_printf(pal::kLogInfo, "POWER", "woke %+lld ms from the hour it was given",
               static_cast<long long>(error));
    return;
  }

  // No note and nothing to check: a plain boot says nothing, because the banner
  // already said the board is up.
  if (at <= 0) return;
  // A deadline further away than the clock can express is armed in stages: the chip fires on
  // the first match of its hour and minute, the board finds nothing due, and it arms the rest.
  // That is the clock doing its job and it is not a drift, so it is not measured —but the hour
  // has to be put back where the next stage will look for it, and the app must stay closed, or
  // it would come back a day early and never know (docs/60).
  if (by_clock) {
    save_deadline(at);
    g_coming_back_at = at;
    sayf("the clock woke the board early to arm again, %+lld ms to go",
         static_cast<long long>(epoch - at));
    return;
  }
  // **A person coming back is not a sleep cut short** (0.190.67, the emulator's log of 20/11: *«power: the sleep was cut short by
  // the glass, 69347 ms before the hour it was given»*). A key or a finger on the glass is the board doing exactly what it was told
  // to do —the door a person has—, and calling that a sleep that was cut short is a sentence about a fault for the one case that is
  // not one. **Nothing is measured**: the clock had nothing to prove, because the board was not waiting for its hour.
  if (woke == hal::WakeCause::kOther || woke == hal::WakeCause::kTouch) {
    log_printf(pal::kLogInfo, "POWER", "%s woke the board %lld ms before its hour, and nothing is measured",
               how, static_cast<long long>(at - epoch));
    sayf("%s woke the board, %lld ms before the hour it was given", how,
         static_cast<long long>(at - epoch));
    return;
  }
  // Everything else that comes back before its hour **did not run its sleep to the end**: a cable
  // plugged in, a supply that blinked. The number is how early it was cut short, and calling it a
  // drift was a lie about the clock —the board never got to prove anything— so it is said as what it
  // is and the last measurement keeps the word `short` (docs/60).
  const int64_t early = at - epoch;
  char marked[24];
  snprintf(marked, sizeof(marked), "%s, cut short", cause);
  keep_measurement(-early, marked);
  sayf("the sleep was cut short by %s, %lld ms before the hour it was given", how,
       static_cast<long long>(early));
  log_printf(pal::kLogInfo, "POWER", "sleep cut short by %s, %lld ms before its hour", cause,
             static_cast<long long>(early));
}

// The interpreter keeps knowing nothing about the HAL, so the mode travels as a
// number and is turned back into the board's word here (docs/30).
hal::SleepMode mode_of(uint8_t mode) {
  return (mode == 1) ? hal::SleepMode::kDeep : hal::SleepMode::kLight;
}

// **The line of the port is emptied before moving the processor** (0.179.43): the serial rate is derived from the clock of the
// bus, and the chip re-derives it when the frequency changes. The bytes that are already in the FIFO and in the shift
// register of the UART go out at the rate of before, and the port shows them as garbage — the owner read it in a log of
// the board: `[D][PANEL] paint 60,356 72x76 … (page 108lx␘␂����2, 76 rows of 36 B)`, with `[I][POWER] cpu 160 MHz from
// 240` on the very next line. It is the same reason the sleep of this file empties the line before the clocks stop, said
// for a step instead of a stop (docs/50, docs/60, docs/92).
void empty_the_line() {
  pal::IConsole* console = pal::system().console();
  if (console != nullptr) console->flush();
}

// **The speed range, said to the chip** (0.190.175, the owner: *«the cpu can scale itself in esp_idf... turn the option on and adapt
// what we have done by hand with the scaling»*): with the automatic scaling on, the floor and the ceiling are the lowest and the highest
// step the person allowed and the chip moves between them by its own load; with it off, the two are the speed the person chose.
// **The chip keeps the tick and the PLLs in step when it moves**, and the drivers of the glass (SPI), of the touch (I2C), of the panel of the
// T5S3 (I2S) and of the card (SDMMC) take their APB lock during the transaction, so what used to break by the change of
// baud and by the tick no longer breaks (docs/50, docs/60).
//
// **And the line of the port is emptied before, still**, because the bytes that are already in the FIFO go out at the rate of before: the reason of 0.179.43 has
// not gone away, it has only stopped being ours (docs/92).
void apply_the_range(const char* why) {
  if (g_power == nullptr) return;
  uint32_t low = g_cpu_rest_mhz;
  uint32_t high = g_cpu_rest_mhz;
  if (policy_is_auto()) {
    low = allowed_low();
    high = allowed_high();
  }
  if (low == g_range_low && high == g_range_high) return;
  empty_the_line();
  const uint32_t before = g_power->cpu_mhz();
  if (!g_power->set_cpu_range(low, high)) {
    log_printf(pal::kLogWarn, "POWER", "the board did not take %u to %u MHz (%s), it runs at %u", static_cast<unsigned>(low),
               static_cast<unsigned>(high), (why != nullptr) ? why : "?", static_cast<unsigned>(before));
    return;
  }
  g_range_low = low;
  g_range_high = high;
  log_printf(pal::kLogInfo, "POWER", "cpu %u to %u MHz, at %u now (%s)", static_cast<unsigned>(low), static_cast<unsigned>(high),
             static_cast<unsigned>(g_power->cpu_mhz()), (why != nullptr) ? why : "?");
}

// **The three speeds that the policy can use** (0.189.107): the mask is the person's ceiling and `allowed_step` is
// the one arithmetic that decides which step a request lands on. It is here, just before `move_to`, because that is the
// function that calls it for every move of this module (docs/50, docs/60).
bool can_sleep_op(uint8_t mode) { return can_sleep(mode_of(mode)); }

bool sleep_op(uint8_t mode, int64_t at_epoch_ms) { return request_sleep(mode_of(mode), at_epoch_ms); }

// **The last sleep, said once and by a single path** (0.190.152): the board is the one that knows which doors were armed
// and which one was already open when the chip went down, and the shop is the only memory that survives the power button. `keep_it`
// is true at the boot —the text is fresh and has to be stored before anything else resets the diagnosis— and false for `power last`,
// which must not write the shop for a question (docs/50, docs/60, docs/70).
bool say_the_last_sleep_of_the_board(bool keep_it) {
  if (g_power != nullptr) {
    char note[192] = {0};
    if (g_power->describe_the_last_sleep(note, sizeof(note)) > 0 && note[0] != '\0') {
      log_printf(pal::kLogInfo, "POWER", "%s", note);
      if (keep_it) cfg::keep_the_last_sleep(note);
      return true;
    }
  }
  const char* stored = cfg::the_last_sleep();
  if (stored != nullptr && stored[0] != '\0') {
    log_printf(pal::kLogInfo, "POWER", "%s", stored);
    return true;
  }
  return false;
}

}  // namespace

// **The three speeds and the step a request lands on** (0.189.107): the mask is the person's ceiling and `allowed_step` is the
// one arithmetic that decides which step a request lands on —the smallest allowed step that is not under what was asked,
// or the biggest allowed one when nothing is above it— (docs/50, docs/60).
void set_allowed_steps(uint8_t mask) {
  // **The floor and the ceiling someone chooses on a board that does not scale do not exist** (0.190.227): the range is a single value and changing
  // its mask would only serve for the page to show a thing the chip does not do (docs/50, docs/60).
  if (g_fixed_clock) return;
  g_cpu_policy = static_cast<uint8_t>((g_cpu_policy & ~kAllowedMask) | ((mask == 0) ? kAllowedMask : (mask & kAllowedMask)));
  // **And the new range is said to the chip right now**: a ceiling that only applies to the next move would leave the board at a step the
  // person has just forbidden, which is the one thing this setting is for (docs/50, docs/60).
  apply_the_range("the steps the person allows");
}

uint8_t allowed_steps() { return allowed_bits(); }

uint32_t allowed_step(uint32_t want) {
  const uint8_t mask = allowed_bits();
  uint32_t above = 0;
  uint32_t biggest = 0;
  for (uint8_t bit = 0x01; bit <= 0x04; bit = static_cast<uint8_t>(bit << 1)) {
    if ((mask & bit) == 0) continue;
    const uint32_t step = (bit == 0x01) ? kIdleMhz : ((bit == 0x02) ? kRestingMhz : kBusyMhz);
    if (step > biggest) biggest = step;
    if (step >= want && above == 0) above = step;
  }
  if (above != 0) return above;
  return (biggest != 0) ? biggest : want;
}

namespace {

// **The window moves when an app asks for it** (0.192.48): `load()` is what advances the window —two readings of the meters a
// quarter of a second apart—, and `load_percent10()` alone would give a graph the number of the last time the policy
// asked, that is a straight line that is the load of nothing. The number and the word come out of **the same** reading, because
// two calls could fall on either side of a window and say two things (docs/30, docs/60).
uint32_t load_for_an_app(const char** word) {
  const Load now = load();
  if (word != nullptr) *word = load_name(now);
  return load_percent10();
}

}  // namespace

void boot(hal::IPlatform& platform, bool for_an_alarm) {
  g_power = platform.power();
  g_clock = platform.clock();
  g_nvs = platform.nvs();
  g_caps = platform.caps().bits;
  g_keep_awake = false;
  // **The policy is a setting and not a law** (0.190.5): a person who turned the sleep off in the System tab gets a board that stays awake,
  // and the answer is read here so that a boot does not undo it (docs/30, docs/60).
  g_idle_allowed = cfg::sleep_on();
  g_idle_fact_said = nullptr;
  // **A boot goes back to its policy** (0.179.38): the resting step is the system's again and no window of the boot
  // before is owed, or a board that reboots would carry the two hundred and forty of the last app it ran.
  //
  // **And what a person chose is put back** (0.190.85): `Speed:` and the switch of the automatic scale live in the
  // store from today, and a boot has to respect them; if they are not there, what there was rules (scale on, resting step). What
  // cannot happen is what happened: turning the scale off, restarting, and finding the board at 240 for a page of text (docs/50).
  g_cpu_rest_mhz = kRestingMhz;
  g_range_low = 0;
  g_range_high = 0;
  // **A board without DFS reads neither the speed nor the policy** (0.190.227): what is stored is what the person chose on a
  // board that does scale, and here there is nothing to choose —the clock goes to the top and stays there—. What is not done is erasing what is stored,
  // in case the same NVS card ends up on a board that does scale (docs/50, docs/60).
  g_fixed_clock = (g_power != nullptr) && !g_power->scales_the_clock();
  if (g_fixed_clock) {
    g_cpu_rest_mhz = kBusyMhz;
    set_policy(false);
    log_printf(pal::kLogInfo, "POWER",
               "this board does not scale its clock: the cpu is always at %u MHz, and the light sleep is untouched",
               static_cast<unsigned>(kBusyMhz));
  } else {
    char kept[8] = {0};
    if (read_in(kNs, kCpuSpeedKey, kept, sizeof(kept))) {
      const unsigned speed = static_cast<unsigned>(atoi(kept));
      if (speed == kIdleMhz || speed == kRestingMhz || speed == kBusyMhz) g_cpu_rest_mhz = speed;
    }
    char scaling[8] = {0};
    const bool it_was_said = read_in(kNs, kCpuAutoKey, scaling, sizeof(scaling));
    const bool scaling_on = !it_was_said || strcmp(scaling, "off") != 0;
    set_policy(scaling_on);
  }
  // **And the range is said to the chip at the boot** (0.190.175): with the scaling on it is the floor and the ceiling the person allows
  // and the chip starts moving; with it off it is one step, because a clock of an ESP32-S3 boots at 240 and it is not enough to
  // stop raising it: it has to be lowered (docs/50, docs/60).
  g_range_low = 0;
  g_range_high = 0;
  apply_the_range(g_fixed_clock ? "this board does not scale its clock"
                               : (policy_is_auto() ? "the boot, the steps a person allows" : "the speed a person chose"));
  // **The quietness counter starts with this boot** (0.190.9): nothing has been typed at it yet, and the person
  // who chose five minutes gets five minutes from the boot and not from the first turn that happened to look. **And a boot is not
  // a hand** (0.190.18): the flag is what tells «nobody has touched it since it came back» —the wake for an alarm and the stage of a long
  // wait go straight down because of it— from «somebody is using it», which is the counter (docs/60).
  g_last_activity_ms = mono_now();
  g_last_activity_epoch_ms = epoch_now();
  g_last_hand = Hand::kBoot;
  g_last_hand_ms = g_last_activity_ms;
  // A stage of a longer wait belongs to one boot: `report_wake()` is what sets it again
  // (docs/60).
  g_coming_back_at = 0;
  g_for_an_alarm = for_an_alarm;
  // **And the door of the finger, which is a setting and not a policy** (0.190.16): the setting of the Battery tab is pushed into the board at every
  // boot, because the board is built before the settings are read (docs/30, docs/50).
  if (g_power != nullptr) g_power->set_wake_on_touch(cfg::wake_on_touch());
  // **And the console, which is the same path** (0.190.147): the switch of the Battery tab is read here and goes down to the board before
  // the first turn, like the one of the glass (docs/30, docs/50).
  if (g_power != nullptr) g_power->set_wake_from_uart(cfg::uart_wake());
  // **And if the board does not have the console by port, the switch has nothing to do there** (0.190.152): a switch that promises something the wiring
  // cannot do is worse than no switch, because the person moves it and nothing happens (docs/30, docs/50).
  if (g_power != nullptr && cfg::uart_wake() && !g_power->the_console_can_wake()) {
    log_printf(pal::kLogInfo, "POWER",
               "the console of this board is not a door of a nap: the switch has nothing to arm here");
  }
  // **And why the chip has restarted, which nobody was asking** (0.190.150): `IPower::reset_cause()` arrived in 0.190.68 so that
  // a board tells a panic from a voltage drop and from a real wake —`esp_reset_reason()` is a register and not an opinion—
  // and there was not a single call: a board that restarted by itself said «the current is back» and the investigation ended. This line is
  // the one that says whether the problem is the code or the supply (the owner, with a sleep cut 325 s before the hour: *«No ho trolunok>»*).
  log_printf(pal::kLogInfo, "POWER", "this boot is %s", hal::reset_cause_word(hal::platform().reset_cause()));
  // **And what the board has to say of a sleep that ate the log** (0.190.149, the owner: *«when it goes into sleep I lose the serial
  // ... I will never be able to see the log»*): a deep sleep is a reset, so the line that says which door was already open dies with the boot that
  // armed it. It is said here, before anything else can write over it, and it is **handed to the shop** (0.190.152) because the power
  // button of this board takes the supply away and the RTC RAM goes with it (the owner: *«the power button does a reset and everything goes to
  // hell»*): `power last` has to answer after that, and only a stored line can (docs/50, docs/60).
  say_the_last_sleep_of_the_board(true);
  // **And what the way down has cost** (0.192.0): the row of the way down —the cell and the hour it left with— is read, compared with the
  // cell of now and spent, so this line says how long the sleep lasted and what it took away with it. It is the measure that tells a
  // board that has really slept from one that has come back at once (docs/50, docs/60, docs/95).
  say_what_the_way_down_spent();
  // **And the nap, which belongs to the policy and not to the hardware** (0.190.63): the switch is read here so that the board's answer
  // (`can_nap`) and the person's wish are both in force from the first turn (docs/30, docs/60).
  // **And it is said in the log, which is the only one that can say it** (0.190.64, the owner: *«is it seen in the log when there is light sleep?»*): a board
  // that sleeps in pieces does not show it anywhere else, and the switch on in a board that does not do it is exactly what a person
  // has to be able to see from one line (docs/60, docs/95).
  set_nap_on(cfg::nap_on());
  if (!nap_on()) {
    log_printf(pal::kLogInfo, "POWER", "light sleep instead of wait is off: every wait of the board is spent awake");
  } else if (can_nap()) {
    log_printf(pal::kLogInfo, "POWER",
               "light sleep instead of wait: the waits are spent asleep, and a key, the glass or the console wakes the chip");
  } else {
    log_printf(pal::kLogInfo, "POWER",
               "light sleep instead of wait is on, and this board does not take one: the waits are spent awake");
  }

  // What an app may ask for. Without a power interface the operations stay
  // absent, and power.* answers E_UNSUPPORTED instead of pretending (docs/30).
  luabind::PowerOps ops = {};
  if (g_power != nullptr) {
    ops.can_sleep = &can_sleep_op;
    ops.sleep = &sleep_op;
    ops.battery = &battery;
    ops.battery_detail = &battery_detail;
    ops.charger_detail = &charger_detail;
    ops.cpu_mhz = &cpu_mhz;
    ops.set_cpu_mhz = &set_cpu_mhz;
    ops.cpu_auto = &cpu_auto;
    ops.set_cpu_auto = &set_cpu_auto;
    ops.keep_awake = &keep_awake;
    ops.keeping_awake = &keeping_awake;
    ops.wakes = &wakes;
    // **The sleep of the moon, for an app** (0.189.25): `sys.deepsleep()` is the same sequence the prompt's `deepsleep` and the
    // key of the card run —the app says goodbye, the sessions are written and the picture of the sleep goes on the glass— so
    // the three ways down of this system are one and not three (docs/30, docs/50).
    ops.sleep_with_the_keys = &shell::deep_sleep;
  }
  // **And the quietness counter, which belongs to this house and not to every page** (0.190.9).
  ops.idle_ms = &quiet_ms;
  // **And the load, which is not of the board but of the counters of the kernel** (0.192.48): it always comes out, even if there is no
  // energy interface, because the measure is of the system and not of the hardware (docs/30, docs/60).
  ops.load = &load_for_an_app;
  luabind::set_power_ops(ops);

  if (g_power == nullptr) return;
  report_wake(true);  // this is a boot: the board came back from a restart or from nothing at all
  // A stage of a longer wait is not the wake: the app stays closed until its hour. If the wait
  // left is down to a few seconds, that is close enough to be the wake and the app comes back
  // (docs/60).
  if (g_coming_back_at > 0 && g_clock != nullptr &&
      g_coming_back_at - g_clock->epoch_ms() < kMinIdleSleepMs) {
    g_coming_back_at = 0;
  }
  // **And the page of the person waits** (0.189.182): a board that came back for an alarm has nobody in front of it, so the
  // session record is not consumed and the app that was there comes back when there is somebody —the wake of a key, the next switch-on—
  // (docs/60, docs/90).
  if (g_coming_back_at <= 0 && !g_for_an_alarm) restore_session();
}

bool available() { return g_power != nullptr; }

bool can_sleep(hal::SleepMode mode) {
  if (g_power == nullptr) return false;
  const uint32_t bit = (mode == hal::SleepMode::kDeep) ? hal::kCapSleepDeep : hal::kCapSleepLight;
  return (g_caps & static_cast<uint32_t>(bit)) != 0;
}

const char* wakes() { return (g_power != nullptr) ? g_power->wakes() : "none"; }

bool last_wake_report(char* out, size_t cap) {
  if (out == nullptr || cap == 0) return false;
  char drift[24] = {0};
  // The cause is a word and, since a sleep can be cut short, a marker after it (`timer, cut short`):
  // sixteen bytes was enough for the word alone and cut the marker in half (docs/60).
  char cause[24] = {0};
  if (!read_in(kPowerNs, kDriftKey, drift, sizeof(drift))) return false;
  if (!read_in(kPowerNs, kCauseKey, cause, sizeof(cause))) cause[0] = '\0';
  const int written = snprintf(out, cap, "%s ms (%s)", drift, (cause[0] != '\0') ? cause : "?");
  return written > 0 && static_cast<size_t>(written) < cap;
}

// **At what hour the board comes back, and it is a single question for all the sleeps** (0.190.15, the owner: *«in all the cases where you do deepsleep it has
// to be the same call at both points and to use a common code for the preparation»*). The hour a sleep is told is **the earlier of the one
// that was asked for and the nearest alarm** —an alarm belongs to the system and must not be made to wait for a page that is asleep, and
// a person who asks the board to sleep with an alarm armed wants to be woken by that alarm—, and with **nothing asked** —zero, which is
// what the card of the system, the `deepsleep` of the prompt and the idle policy with an empty queue ask for— the nearest alarm **is**
// the hour. Zero is not an hour: it is the key (docs/50, docs/60).
//
// The hour that is written down is the one the board was really told, or `power last` would measure a difference nobody asked for.
int64_t the_hour_of_a_sleep(int64_t at_epoch_ms) {
  int64_t alarm_epoch = 0;
  if (g_clock != nullptr) {
    // **A tick is not an hour to wake up at** (0.192.60): `next_wake_mono_ms` skips the ones that only want a pass
    // while the board is awake, so an app that asks for a call every minute does not make the way down wake the board
    // after a minute for nothing (docs/30, docs/60).
    const int64_t next = alarms::next_wake_mono_ms();
    // **An alarm that already rings is not an hour** (0.190.77): an alarm whose time has come is delivered in this same turn —`deliver_alarms`
    // runs before the policy— so the one that is still in the queue with the hour past is a promise with no owner, and taking it for the hour
    // of the way down left the policy looking at an instant that will not come: `hour - now <= 0`, which means «the alarm is about to ring», and the
    // board never goes to sleep. It is the same trap as the one of 0.190.14 and it is closed the same way: only what is in the future counts (docs/60).
    if (next > g_clock->monotonic_ms()) {
      const int64_t epoch = g_clock->epoch_ms();
      if (epoch > 0) alarm_epoch = epoch + (next - g_clock->monotonic_ms());
    }
  }
  if (at_epoch_ms <= 0) return (alarm_epoch > 0) ? alarm_epoch : 0;
  if (alarm_epoch > 0 && alarm_epoch < at_epoch_ms) return alarm_epoch;
  return at_epoch_ms;
}

namespace {

// **And the glass that comes out of a sleep recovers its edge** (0.200.55, the owner: *«the touch panel does not answer after a sleep some
// times»*): a light sleep —the nap of the wait and the one an app asks for— arms the line of the panel as a **level** wake
// (`gpio_wakeup_enable` writes the pin's `int_type`, and no disarming puts the falling edge back). The board puts the register it
// saved (`Esp32Power::rest_the_lines`), and that is not the whole restore: the driver's `gpio_config` plus the enable of the
// interrupt is, and the two are not the same call. **Before this there were three exits from a light sleep and only one of them
// asked the glass** (the nap of the loop, and only with «Wake on touch» on), so the panel could come back with a level interrupt on
// a line the chip holds low under a finger —a storm, and a glass that answers nothing until the next boot— or with the rate the
// sleep left on it. Every way out of a light sleep passes here now, and the one call is this (docs/50, docs/95).
void the_glass_has_woken_up() {
  touch::rearm();
  // **And it is said once per run** (0.200.55): a nap happens many times a second, and a line per sleep is a log that nobody
  // can read; what a person wants to know is **whether** this board does it again, and once is enough.
  static bool said = false;
  if (!said) {
    said = true;
    log_printf(pal::kLogDebug, "POWER", "the glass's line is a falling edge again after the light sleep");
  }
}

}  // namespace
bool sleep(hal::SleepMode mode, int64_t at_epoch_ms) {
  // **A sleep is a call that does not come back until the board wakes**, so it is measured whole
  // (docs/30, docs/50).
  meter::Scope scope(meter::kSleep);
  if (g_power == nullptr) return false;
  // **And a run that has already restarted the chip does not go down again** (0.190.68): the flag means that this run is over and that what comes
  // next is a `kernel::boot`; a second call —the idle policy looking at the turn from inside, the lock asking for its hour— must not
  // sleep a board that is no longer there, because what it would do is chain sleeps before the kernel boots again (docs/60, docs/85).
  if (g_the_chip_restarted) return false;
  if (!can_sleep(mode)) return false;
  // **The hour of the way down is the one the board has to know**, and it is decided here and nowhere else: the nearest between the one asked for and the
  // next alarm (0.190.15, see `the_hour_of_a_sleep`).
  const int64_t until = the_hour_of_a_sleep(at_epoch_ms);
  // **An hour that has already passed is not slept** (19/11): the margin, the picture and the glass's line are spent between the
  // policy's look and this line, and an hour that was in the future can be past when the chip takes it. A sleep to a gone hour is a
  // timer of one millisecond with the cable in —a boot for nothing— and a board with no door but the key on the battery; the
  // alarm is delivered awake on the next turn instead. The close ones are the policy's to refuse (`idle_sleep`); an app that
  // asks for a short sleep is answered here and not argued with (docs/50, docs/60).
  if (mode == hal::SleepMode::kDeep && until > 0 && g_clock != nullptr) {
    const int64_t now = g_clock->epoch_ms();
    if (now > 0 && until <= now) {
      log_printf(pal::kLogInfo, "POWER", "the hour is already past: the board stays awake");
      return false;
    }
  }
  // **And a deep sleep with no door is refused**: with no hour and no key that wakes this board, what goes down does not come back.
  // It is a decision and not an accident, and it is said here so that whoever asks for it can say which one was wanted (docs/50, docs/90).
  if (mode == hal::SleepMode::kDeep && until <= 0 && !g_power->can_sleep_with_the_keys()) return false;

  if (mode == hal::SleepMode::kDeep) {
    // What was in front is written down **before** it is closed: closing stops the
    // interpreter and forgets which app it was (docs/90).
    // **And a board that goes back to sleep because it came for an alarm has nothing to write**: there is no app in front and the
    // record that is there is the one of the person who waits, so it stays (0.189.182, docs/60).
    const bool keep_the_record = g_for_an_alarm && !shell::app_running();
    if (!keep_the_record) save_session();
    if (shell::app_running()) shell::close_app();
    // **And the mark of the sleep** (0.189.176): the hour is written after this one and it is not there at all when the board comes
    // back on a key, so what says that this boot is a return is the mark and not the hour (docs/60, docs/75).
    write_in(kPowerNs, kSleptKey, "1");
  }
  save_deadline(until);

  // **And the disk, with what can be flushed and the rest of the card** (0.189.18, and only once for all the ways down since
  // 0.190.15): a chip stopping is not the supply going, but an SPI that stops in the middle of a sector is a card that has to be told so
  // —the same step for the way off, for the card of the system and for the policy— (docs/70, docs/75).
  if (mode == hal::SleepMode::kDeep) {
    const char* why = (until > 0) ? "the board sleeps until its hour" : "the board sleeps with its keys awake";
    // **And the way down is a wait**: the sessions go to the card and the card takes its two seconds, and the processor has nothing
    // to do there (0.190.26, docs/50, docs/60, docs/70).
    wait_cpu("the card of the way down");
    session::park_all(why);
    const session::Checked parked = session::check_parked();
    log_printf(parked.ok == parked.files ? pal::kLogInfo : pal::kLogWarn, "MEMORY",
               "%u of %u session file(s) are on the disk", static_cast<unsigned>(parked.ok),
               static_cast<unsigned>(parked.files));
    // **And what the cell carries and what hour it is, before the rest** (0.192.0, the owner: *«so if you wake up very quickly we will be able
    // to know it»*): goes before `settle_before_leaving` because that is the call that writes the store —a row left after it dies in the RAM
    // with the chip— and it is the other half of the line the wake reads (docs/50, docs/70).
    note_the_load_before_the_way_down(WayDown::kDeepSleep);
    settle_before_leaving(why);
  }

  // The line is emptied before the board stops: the UART keeps bytes in flight after a
  // write returns, and both sleeps stop its clock, so the last thing a person reads would
  // be a word cut in half. It is done here and not in each board's sleep because the
  // console belongs to the system and not to the chip (docs/50, docs/60).
  //
  // **And it is said before, because this is the line where the board got stuck on 20/11** (0.190.69): a board that hangs on its way down
  // leaves a log that ends in the middle, and that night the last line was the margin —so the stop was in the console, in the picture
  // or in the chip, and nobody could tell which—. Two debug lines are what turns «it has hung» into «it has hung here»
  // (docs/50, docs/60).
  if (mode == hal::SleepMode::kDeep) log_printf(pal::kLogDebug, "POWER", "the way down: the console first");
  pal::IConsole* console = pal::system().console();
  if (console != nullptr) console->flush();

  // **The picture of the way down** (0.111.0): a board that is going to stop its clocks says so on the glass
  // first —after the app is closed and before the chip stops— so a person finds the reason it went dark instead of
  // the last page of an app that is no longer there. A light sleep is a nap and paints nothing: the board keeps what
  // it has and is back in a moment (docs/30, docs/50, docs/92).
  // **And the reason is what the picture says** (0.183.0): a deep sleep is `sleep`, and a board whose battery is under the mark
  // says `lowbatt` —the reason it is going down is the one a person has to know—, which is one function and not a branch
  // here (docs/50).
  // **And the picture of the sleep is already there**: a board that comes back for an alarm and goes down again does not paint it twice (0.189.182).
  // **And the glass has to say the sleep, not what someone has painted there** (0.190.18): a wake for an alarm keeps the picture it found, but a
  // window that has run has left the page of the app there —and the app is no longer there when the board goes down—, so the picture is painted
  // again when the glass is not the one the sleep had left (docs/30, docs/60).
  // **And an app that comes up does not reach here** (0.190.23, reviewed): `for_an_alarm` demands `!shell::app_running()` at the boot, so
  // a wake that raises an app —the `raise` of the Clock— **is not a wake for an alarm** for this policy: it goes down the usual
  // way, with the picture painted and the rail cut. It is what the `raise` case looks at, and that is why a second door is not needed here (docs/60).
  if (mode == hal::SleepMode::kDeep && (!g_for_an_alarm || g_a_page_on_the_glass)) {
    splash::show(going_down_picture(/*deep=*/true));
    g_a_page_on_the_glass = false;
  }
  // **And the ink of the picture is over before the chip stops** (0.165.1): the deep sleep cuts the clocks where the call
  // found them, so a picture asked for and not waited on is a picture that nobody sees (docs/50).
  if (mode == hal::SleepMode::kDeep) splash::wait();
  if (mode == hal::SleepMode::kDeep) log_printf(pal::kLogDebug, "POWER", "the way down: the picture is on the glass, and now the chip");
  // **A way down that has not touched the glass does not lower the rails of the panel** (0.190.19): a wake for an alarm runs with nobody in front and
  // the glass keeps the picture it had, so the controller has to keep its state and the image it shows (docs/50).
  const bool back = g_power->sleep(mode, until, g_for_an_alarm);
  if (!back) {
    // **A way down that the board refuses has left nothing done** (0.190.23): the only door that can say no once everything is prepared is
    // the hour —it went past while the session was being written and the picture painted—, and then this run **has not gone to sleep**. The
    // mark of the sleep and the stored hour are two things the next boot would read as a return that has not existed, so
    // they are erased here and what is left is the truth (docs/60, docs/75).
    if (mode == hal::SleepMode::kDeep) {
      write_in(kPowerNs, kSleptKey, nullptr);
      save_deadline(0);
      // **And the glass does not keep the picture of the sleep** (0.191.11, the owner: *«when you press the Sleep button it does not switch off»*): the picture of the way
      // down is painted a few lines above, and a board that refuses to go down afterwards —a stale hour, a door that could not be armed— was
      // left showing «sleeping» with its page gone and no way back to it: the app had been closed, the sessions written and the rails down.
      // What is done is the same as when the switch-off does not happen: the picture comes off and the home page comes back, and the reason stays in the log
      // (docs/30, docs/50, docs/60).
      log_printf(pal::kLogWarn, "POWER", "the board did not go down: the picture of the sleep comes off and its page comes back");
      splash::hide();
      (void)shell::ask_for_the_home_app();
    }
    return false;
  }
  // **And a sleep that has been a boot has no way back** (0.190.68): on the board what comes next is a `kernel::boot` and not
  // this line, so here nothing is measured, no wake is said and the lock is not touched —the run that was has ended and the
  // one that replaces it is a new one, with its own `power::boot` (docs/60, docs/85). **And the `RESET` of a board that only naps
  // is also a restart** (0.192.7): on the board the `EN` pin does not look at what depth the chip was sleeping, and the answer of the board has to
  // be worth the same —a nap that comes back with the chip restarted is a boot and not a wake— (docs/50).
  if (g_power->take_the_restart()) {
    g_the_chip_restarted = true;
    return true;
  }
  // **With no hour there is nothing to measure** (0.190.15): a board that came back on a key was not early and not late, and a drift written
  // for it would be a number `power last` shows and nobody asked for (docs/60).
  if (mode == hal::SleepMode::kDeep && until <= 0) return true;
  // A board that answers slept lightly (or is the emulator): what it was told is
  // checked against what happened, and the note is not kept for a restart that is
  // not coming.
  //
  // The hour is taken back from wherever the board keeps it properly **before** it is
  // measured: a sleep is exactly when the chip's own counter drifts, and a board with a clock
  // chip has a better hour than its counter does (docs/60).
  if (g_clock != nullptr) g_clock->resync();
  // **And the third exit of a light sleep: the one an app asks for** (0.200.55): `power.sleep({mode='light'})` arms the same doors
  // as the nap —it is the same `open_the_nap_doors`— and until now it was the only one that asked nothing of the glass on coming back, so the
  // panel could keep a level interrupt or the rate of the sleep. The deep sleep is not there: it is a restart and `kernel::boot`
  // opens the touch again whole (docs/50, docs/60, docs/95).
  if (mode == hal::SleepMode::kLight) the_glass_has_woken_up();
  report_wake(false);
  // **And the wake covers the screen if the person has asked for it** (0.189.150): a flag and not a call, because we are inside
  // a turn and opening an app closes the one there is, which is a thing the kernel does between turns and not from inside the call
  // of somebody (docs/30, docs/60).
  lock::note_a_wake();
  return true;
}

// **The sleep that leaves the board on and a key to come back** (0.189.25): it is a deep sleep in everything the system has to
// do —the app says goodbye, is written down and comes back at the next boot, because a deep sleep is a reset and not a
// resume— and the one thing that changes is the board: it keeps its supply instead of cutting it, so a key can wake it. The
// hour is none, and that is why it is not `sleep(kDeep, 0)`, which the system refuses on purpose (docs/50, docs/90).
// **The board, asked whether it can cut its supply** (0.191.9): one line, and the answer is the board's (`IPower::can_power_off`), because
// a board that is plugged in cannot and another with no lock neither, and the system does not have to guess it (docs/50, docs/60).
bool can_power_off() { return g_power != nullptr && g_power->can_power_off(); }

bool can_deep_sleep_with_the_keys() {
  return g_power != nullptr && g_power->can_sleep_with_the_keys();
}

// **A person's way down is exactly the policy's** (0.190.15, the owner: *«the switch-off code for deepsleep has to be the same
// everywhere… In all the cases where you do deepsleep it has to be the same call at both points and to use a common code for the preparation»*). Before
// this there were **two** ways down: this one, with its own preparation (the session, the picture, the disk and the rest of the card) and a
// call to the chip that **disarmed the clock** —so a sleep asked for by a person took the alarms with it—, and the one of `sleep(kDeep,
// at)`, which did not paint the picture or rest the disk. Now there is one: `sleep(kDeep, 0)`, with the same preparation and the same
// call, and `the_hour_of_a_sleep` puts **the next alarm** in it when there is one. A person who asks the board to sleep with an
// alarm armed has the two doors: the hour and the key (docs/50, docs/60).
bool deep_sleep_with_the_keys() {
  if (g_power == nullptr) return false;
  return sleep(hal::SleepMode::kDeep, 0);
}

// **Whether this board can go down completely** (0.190.15): a deep sleep is possible when the board can keep a clock (or has a battery-backed
// chip) **and** it has a door back —the hour of an alarm or a key that wakes the chip—. A board with neither is a board that goes dark
// for ever, and the card of the system and the prompt ask this before spending the picture of the way down (docs/50, docs/60).
// **The finger** (0.190.16): the board is the one that knows whether it can hear a finger while its chip sleeps, so the answer is
// its own and the system only asks it (docs/50). **And every board keeps the switch** (0.190.17): one that does not hear it accepts it and
// does nothing with it, which is what a person asks for when they touch it on a board that does not have the hardware (docs/30).
bool wake_on_touch() { return (g_power != nullptr) ? g_power->wake_on_touch() : false; }

bool set_wake_on_touch(bool on) { return (g_power != nullptr) ? g_power->set_wake_on_touch(on) : false; }

// **And a person's question, which writes nothing** (0.190.152): `power last` has to answer after the power button has emptied the
// RTC RAM, so the stored line is the answer and the board's own is only the fresher one (docs/50, docs/60).
void say_the_last_sleep() {
  // **And a question is always answered** (0.190.152): a board that has never been to a deep sleep has nothing to say, but a prompt that
  // answers with silence is indistinguishable from a command that does not exist.
  if (!say_the_last_sleep_of_the_board(false)) {
    log_printf(pal::kLogInfo, "POWER", "no sleep has been recorded on this board yet");
  }
}

bool wake_from_uart() { return (g_power != nullptr) ? g_power->wake_from_uart() : false; }
bool set_wake_from_uart(bool on) { return (g_power != nullptr) ? g_power->set_wake_from_uart(on) : false; }

bool can_wake_on_touch() { return (g_power != nullptr) && g_power->can_wake_on_touch(); }

// ---------------------------------------------------------------- what the way down leaves said (0.192.0)

// **The cell, read once and with the two usual questions**: `battery` says the mV and the points and it is there on every band; the
// coulomb counter of the T5S3 (`battery_detail`) adds what is left and the current that goes through it, and a board without it leaves that at -1
// instead of inventing a number (0.190.155, docs/50, docs/95).
struct CellLoad {
  bool known = false;
  int mv = 0;
  int pct = 0;
  int left_mah = -1;
  int now_ma = -1;
};

CellLoad read_the_cell() {
  CellLoad load;
  if (g_power == nullptr) return load;
  bool charging = false;
  load.known = g_power->battery(load.mv, load.pct, charging);
  hal::IPower::BatteryDetail detail;
  if (g_power->battery_detail(detail)) {
    load.left_mah = detail.left_mah;
    load.now_ma = detail.current_ma;
  }
  return load;
}

// **An hour of this world, and the same shape as the line of the board's way down** (0.190.269): UTC and said, because the offset
// of the person is known by the kernel and an invented local hour would be worse than a certain one with its name next to it (docs/50, docs/60).
void say_a_moment(char* out, size_t cap, int64_t epoch_ms) {
  if (out == nullptr || cap == 0) return;
  int y = 0, mo = 0, d = 0, h = 0, mi = 0, s = 0;
  hal::epoch_ms_to_civil(epoch_ms, y, mo, d, h, mi, s);
  snprintf(out, cap, "%02d:%02d UTC", h, mi);
}

// **A while that has already gone**: `human_wait` says «in 9 min 44 s» because what looks forward is a wait, and here the way down has
// already eaten the while, so the same way of saying it stays without the «in» (docs/50, docs/95).
void how_long_it_was(char* out, size_t cap, int64_t ms) {
  if (out == nullptr || cap == 0) return;
  char word[40] = {0};
  hal::human_wait(word, sizeof(word), ms);
  const char* body = (strncmp(word, "in ", 3) == 0) ? word + 3 : word;
  snprintf(out, cap, "%s", body);
}

// **What the way down leaves said, and the number that makes a sleeping board and an awake one not look alike** (0.192.0, the owner:
// *«so if you wake up very quickly we will be able to know it»*). It goes before `settle_before_leaving`, which is the one that writes the shop: a row stored
// after that point stays in the RAM and the chip takes it away (docs/50, docs/70).
void note_the_load_before_the_way_down(WayDown what) {
  const bool off = (what == WayDown::kPowerOff);
  const char* word = off ? "the power off" : "the deep sleep";
  const char kind = off ? 'o' : 'd';
  const int64_t when = epoch_now();
  const CellLoad load = read_the_cell();
  char moment[24] = {0};
  if (when > 0) say_a_moment(moment, sizeof(moment), when);
  if (!load.known) {
    log_printf(pal::kLogWarn, "POWER", "%s, and this board cannot read its cell: there is nothing to leave for the wake",
               word);
    return;
  }
  // **The row that the next boot reads**: `-1` means «this board does not know it» and not a zero that would be a measure (docs/70).
  char row[96];
  snprintf(row, sizeof(row), "%c %lld %d %d %d %d", kind, static_cast<long long>(when / 1000), load.mv, load.pct,
           load.left_mah, load.now_ma);
  write_in(kPowerNs, kBeforeKey, row);
  const int ma = (load.now_ma < 0) ? -load.now_ma : load.now_ma;
  // **And the sense of the current only when there is one** (0.192.0): zero is a cell at rest and not a direction, and a line that said
  // «0 mA going in» would make one think of a cable that is not there (docs/50, docs/95).
  const char* way = (load.now_ma < 0) ? "going out" : ((load.now_ma > 0) ? "going in" : "at rest");
  if (load.left_mah >= 0) {
    log_printf(pal::kLogInfo, "POWER", "%s at %s: %d mV, %d %% of the cell, %d mAh left, %d mA %s", word,
               (when > 0) ? moment : "an hour nobody set", load.mv, load.pct, load.left_mah, ma, way);
  } else {
    log_printf(pal::kLogInfo, "POWER", "%s at %s: %d mV, %d %% of the cell (this board cannot count the charge)",
               word, (when > 0) ? moment : "an hour nobody set", load.mv, load.pct);
  }
}

// **And the return, which is the one that measures the consumption** (0.192.0): the row of the way down is read once, compared with the cell of now and
// erased —a wake that found the row of another run would spend it twice— and what comes out is the only thing that says whether the board has been
// really asleep or has woken at once (docs/50, docs/60).
void say_what_the_way_down_spent() {
  char row[96] = {0};
  if (!read_in(kPowerNs, kBeforeKey, row, sizeof(row))) return;
  write_in(kPowerNs, kBeforeKey, nullptr);
  char kind = 'd';
  long long seconds = 0;
  int was_mv = -1, was_pct = -1, was_left = -1, was_ma = -1;
  if (sscanf(row, "%c %lld %d %d %d %d", &kind, &seconds, &was_mv, &was_pct, &was_left, &was_ma) < 3) return;
  const bool off = (kind == 'o');
  const char* word = off ? "off" : "asleep";
  const int64_t before = static_cast<int64_t>(seconds) * 1000;
  const int64_t after = epoch_now();
  const CellLoad now = read_the_cell();
  if (!now.known) {
    log_printf(pal::kLogWarn, "POWER", "the board was %s, and its cell cannot be read now: the count is lost", word);
    return;
  }
  // **How long it lasted, when both ends have an hour** (0.190.77): a board that was never told the hour says so and the numbers are
  // still worth reading (docs/60).
  char lasted[96] = "and the hour of either end is unknown";
  if (before > 0 && after > before) {
    char spent[32] = {0};
    char from[24] = {0};
    char to[24] = {0};
    how_long_it_was(spent, sizeof(spent), after - before);
    say_a_moment(from, sizeof(from), before);
    say_a_moment(to, sizeof(to), after);
    snprintf(lasted, sizeof(lasted), "%s (%s → %s)", spent, from, to);
  }
  // **And what it has cost**: the mV and the points are there on every band; the mAh and the mean of mA only on the one that counts the current
  // (docs/50, docs/95).
  if (was_left >= 0 && now.left_mah >= 0) {
    const int gone = was_left - now.left_mah;
    // **And the mean only when both hours are there** (0.192.0): a mean current with no while is a division that has not been done, and a
    // board without an hour has to say it instead of showing an invented number (docs/60, docs/95).
    if (after > before) {
      const int ma = static_cast<int>((static_cast<int64_t>(gone) * 3600) / ((after - before) / 1000));
      log_printf(gone >= 0 ? pal::kLogInfo : pal::kLogWarn, "POWER",
                 "the board was %s %s: the cell %d → %d mV and %d → %d %%, and %d mAh gone = %d mA on average", word,
                 lasted, was_mv, now.mv, was_pct, now.pct, gone, ma);
    } else {
      log_printf(gone >= 0 ? pal::kLogInfo : pal::kLogWarn, "POWER",
                 "the board was %s %s: the cell %d → %d mV, %d → %d %% and %d mAh gone (no hour to average it)", word,
                 lasted, was_mv, now.mv, was_pct, now.pct, gone);
    }
    return;
  }
  log_printf(pal::kLogInfo, "POWER",
             "the board was %s %s: the cell %d → %d mV and %d → %d %% (this board cannot count the charge it spent)", word,
             lasted, was_mv, now.mv, was_pct, now.pct);
}

// ---------------------------------------------------------------- the nap

// **The ladder of the nap is no longer there** (0.190.181, the owner seeing the log of the ATOM: *«Had we not settled that this was a thing of the
// past? […] That now esp_idf managed the lightSleep?»* — and he was right). 0.190.63 was born with a ladder —forty milliseconds and
// doubling up to a second— because then it was the kernel that asked for the sleep and had to choose its duration. Since 0.190.178 the
// sleep is done by the chip's power management inside the `pop`, and the duration is given by two things that are not this ladder: **the `wait`
// of the turn** and the next timer the IDF looks at. So the ladder decided nothing and it kept going up, and its line of the
// ceiling said «a thousand milliseconds per turn» on a board that turns in forty: **a lie that the owner's log showed
// in two lines running** (163 naps, 5026 ms, and the ceiling saying a thousand) (docs/60, docs/95).
// **What a finger can wait** (0.190.74): forty milliseconds is what is not noticed, both if the glass wakes the chip and if the touch
// is read on the next turn. The turn of the kernel does not wait more than that while the board sleeps between turns (docs/50, docs/95).
const int32_t kNapSliceMs = 40;
// **And with a person at the console it does not sleep** (0.190.75, the owner: *«The serial port is unusable if it does LightSleeps… If the serial port is
// in use do not use lightSleep»*). A light sleep stops the UART and the first byte wakes it: the ones that arrive while the chip gets up are lost,
// and a line written by hand arrives cut. Ten seconds of silence on the line mean that there is nobody writing; under that what
// rules is the port (docs/50, docs/95).
const int64_t kConsoleInUseMs = 10000;
#if defined(UNIT_TEST) || defined(PIO_UNIT_TESTING)
// **The ten seconds, moved by a test** (0.190.77): a case that had to wait them would be a suite ten seconds slower for a nap that
// the case is not about, and what is looked at here is the quietness counter with real naps (docs/60, docs/80).
int64_t g_console_in_use_ms = kConsoleInUseMs;
#endif

// **What the board has to have of quietness to do anything** (0.190.75, 0.190.77): ten seconds with nobody at the console is what says that the
// port is not being used, and it is also the quietness that is already worth saying when a hand breaks it.
int64_t console_gate_ms() {
#if defined(UNIT_TEST) || defined(PIO_UNIT_TESTING)
  return g_console_in_use_ms;
#else
  return kConsoleInUseMs;
#endif
}

// What has to be slept for it to be worth going in: below that, the way out costs more than the wait.
const int32_t kNapLeastMs = 20;

bool g_nap_on = true;     // on by default, which is what the switch asks for

// **How many naps in a row and how many milliseconds have been spent there** (0.190.64, the owner: *«is it seen in the log when there is light sleep?»*):
// the log is the only instrument there is to know whether the board really sleeps, and a line per nap would fill the log
// of the system at a rate of one per second. What is counted is the run, and it is written **when it ends** —when a hand, a key or the
// console bring the chip back— and when the ladder reaches the ceiling (docs/60, docs/75, docs/95).
uint32_t g_nap_run = 0;
int64_t g_nap_run_ms = 0;
// **And every nap counted once and without going back to zero** (0.192.31): the two numbers above are a run of naps that a line of the
// log resets, and what a hand needs to know is not «how many in a row» but «has the board slept since I looked?». A counter that only
// goes up answers that with one comparison (docs/50, docs/95).
uint32_t g_nap_seen = 0;
// **And every ten seconds of sleep it says so by itself** (0.190.71): the line of the run only came out when a hand closed it, so a board
// that is quiet —the one that really sleeps— never said any. What is compared is the counter with the last one said, for the line
// to come out every ten seconds and not on every nap (docs/60, docs/95).
int64_t g_nap_said_ms = 0;
const int64_t kNapSayEveryMs = 5000;
// **Whether the last `nap` has been a real sleep** (0.190.70): the ladder of the nap only has to grow when the chip has slept, and what
// made it grow was the turn and not the sleep —the line of the ceiling said «a thousand milliseconds per turn» on a board that had never
// slept— (docs/95).
bool g_napped = false;
// **And whether the lock of the turn is open** (0.190.178): what separates «this turn the chip has been let sleep» from «this turn it has
// waited awake», which is the difference between counting a nap and counting a wait (docs/50, docs/95).
bool g_sleep_is_open = false;
// What had been asked for, to know whether the nap has ended early and who has cut it (0.190.178) (docs/95).
int64_t g_sleep_asked_ms = 0;
// **And a finger on the glass, which rules over the nap and over the governor** (0.190.87): while it is true it does not sleep and the speed does not
// go down; the finger takes it away when it gets up (docs/30, docs/50).
bool g_a_finger_down = false;
const int32_t kNapRunSayMs = 1000;  // a run of a second already says something; below that, it is not worth a line

bool nap_on() { return g_nap_on; }

bool set_nap_on(bool on) {
  g_nap_on = on;
  return true;
}

bool can_nap() { return (g_power != nullptr) && g_power->can_nap(); }

int32_t nap_slice_ms() { return kNapSliceMs; }

#if defined(UNIT_TEST) || defined(PIO_UNIT_TESTING)
void set_console_in_use_ms(int64_t ms) { g_console_in_use_ms = (ms < 0) ? 0 : ms; }
#endif
int64_t console_in_use_ms() { return console_gate_ms(); }


// **A nap asked for from the prompt** (0.190.71): the ladder and the switch are for the turn, and what a person wants to see is one
// sleep with a number —how long it lasted and what brought the chip back—. It is the instrument that says whether the key or the glass wake a
// light sleep on this board, which is what decides whether the turn can wait for it (docs/50, docs/95).
bool nap_now(int32_t ms) {
  if (g_power == nullptr) return false;
  g_napped = g_power->nap(ms);
  if (g_napped) {
    ++g_nap_run;
    ++g_nap_seen;
    g_nap_run_ms += ms;
  }
  return g_napped;
}

// **How long the wait of a turn can last**, which is what this function answered when the kernel chose the duration: now it is the half that
// a finger does not notice (`nap_slice_ms`) and what the board asks of `open_the_sleep`, so the answer is this one and not a ladder
// (docs/60).
int32_t nap_ms() { return kNapSliceMs; }

bool nap(int32_t wait_ms) {
  g_napped = false;
  if (!g_nap_on || g_power == nullptr || wait_ms < kNapLeastMs) return false;
  // **Nothing sleeps with a finger on it** (0.190.87): the chip stops, the line of the glass and the scan stop with it, and a frame
  // read that is lost under a finger is a tap that never arrives —or two that do— (docs/30, docs/50).
  if (g_a_finger_down) return false;
  // **And if the serial port is being used, it does not sleep** (0.190.75): a nap stops the UART and the first byte wakes it, but the ones that
  // arrive while the chip gets up are lost — a line written by hand comes out cut and the port is unusable. Ten seconds of silence mean
  // that there is nobody; and a port given to an app never sleeps (docs/30, docs/50, docs/95).
  if (serial::claimed()) return false;
  if (quiet_ms() < console_gate_ms()) return false;
  // **The nap lasts what whoever waits has asked for**, no more and no less: the timer of the chip is what has to bring the board back, and a
  // short wait must not turn into a long one (docs/50, docs/60).
  if (!g_power->nap(wait_ms)) return false;
  g_napped = true;
  ++g_nap_run;
  ++g_nap_seen;
  g_nap_run_ms += wait_ms;
  return true;
}

// **The lock of the turn, and the chip that sleeps on its own** (0.190.178, the owner: *«let us turn on the automatic lightsleep of the idf»*): the questions are the usual
// ones —the switch, the finger, the claimed port, the ten seconds of console silence and a board that knows how—, but what is done
// with the answer is not sleeping: it is **opening the board's doors and going to the queue**. The power management of the chip looks at the lock before
// every sleep and, if it is open, stops the clocks until the next wake, compensating the tick the sleep has eaten (docs/50, docs/60).
//
// **And that protects what used to have to be protected by hand**: the ink of a paint, a port that has not been quiet enough and an app with the port
// claimed sleep outside the turn, when the lock is closed, so there is no place in the system that has to know that the sleep exists
// (docs/50, docs/95).
int32_t open_the_sleep(int32_t wait_ms) {
  g_napped = false;
  g_sleep_is_open = false;
  g_sleep_asked_ms = 0;
  if (!g_nap_on || g_power == nullptr || wait_ms < kNapLeastMs) return 0;
  // **And the radio rules over the nap** (0.190.179): a light sleep stops the clocks that the link of the Bluetooth keyboard lives on, so
  // while it is on the board waits awake and the radio says so, not a list of conditions from here (docs/50, docs/60).
  {
    hal::IBluetooth* radio = hal::platform().bluetooth();
    if (radio != nullptr && radio->wants_the_chip_awake()) return 0;
  }
  if (g_a_finger_down) return 0;
  if (serial::claimed()) return 0;
  if (quiet_ms() < console_gate_ms()) return 0;
  if (!can_nap()) return 0;
  // **The time is given by whoever waits** (0.190.181): the `pop` of the turn already comes trimmed by what a finger does not notice and by what is left to the next
  // alarm, and the power management trims it again against its timer. A short wait must not turn into a long
  // one and a long one must not turn into a short one (docs/50, docs/60).
  const int32_t asked = wait_ms;
  if (!g_power->open_the_nap_doors()) {
    // **A board that does not put the chip to sleep by itself can still ask for the nap** (0.190.178): the lock is the door of the automatic sleep, and a
    // board that does not have one —the emulator, a band without the tickless, a chip that has said no— does the nap as it has always done it, asked for and
    // waited for right here. What comes back is zero because the time has already been spent, and what whoever waits reads in the queue is what has happened
    // while it slept (docs/50, docs/85).
    if (!g_power->nap(asked)) return 0;
    the_glass_has_woken_up();
    g_napped = true;
    ++g_nap_run;
    ++g_nap_seen;
    g_nap_run_ms += asked;
    return 0;
  }
  g_sleep_is_open = true;
  g_sleep_asked_ms = asked;
  return asked;
}

void close_the_sleep(int64_t waited_ms) {
  if (!g_sleep_is_open) return;
  g_sleep_is_open = false;
  g_power->close_the_nap_doors();
  // **And the line of the glass, which is the other half of the disarm** (0.200.55): `close_the_nap_doors` gives back the register the board had
  // saved; what leaves it as a real falling edge is the controller, and that is what goes through here at every exit of a
  // sleep that somebody has slept (docs/50, docs/95).
  if (waited_ms >= kNapLeastMs) the_glass_has_woken_up();
  // A wait that does not reach the minimum has not slept anybody, and counting it would be growing the scale of a board that has never slept
  // (0.190.70) (docs/95).
  if (waited_ms < kNapLeastMs) return;
  // **And a nap that has not finished its time is said too** (0.190.64, 0.190.178): the one the timer has let go is the normal
  // case and does not fill the log, but the one cut by a key, the finger or the console is the line that explains why the board is
  // awake too early —and the tap that looks slow—. The reason is answered by the board, which is who has lived it (docs/50, docs/95).
  if (waited_ms + 5 < g_sleep_asked_ms) {
    const char* why = g_power->the_word_of_the_last_nap();
    if (why != nullptr) {
      log_printf(pal::kLogDebug, "POWER", "a nap of %lld ms ended by %s", static_cast<long long>(waited_ms), why);
    }
  }
  g_napped = true;
  ++g_nap_run;
  ++g_nap_seen;
  g_nap_run_ms += waited_ms;
}

// **The run that ends is said** (0.190.64): when a hand, a key or the console bring the chip back, the log writes how many
// naps in a row there have been and how many milliseconds the board has been asleep. It is the number a person looks at on the board
// to know whether the switch does anything, and under a second it is not worth a line (docs/60, docs/95).
// **And the counter that only goes up** (0.192.31): what a hand needs is not «how many in a row» —a line of the log resets that— but «has
// the board slept since I looked» (docs/50, docs/95).
uint32_t naps_seen() { return g_nap_seen; }

void note_the_nap_end(bool something_happened) {
  if (something_happened) {
    if (g_nap_run_ms >= kNapRunSayMs) {
      log_printf(pal::kLogDebug, "POWER", "%u light sleep(s) in a row, %lld ms in all, and now something has happened",
                 static_cast<unsigned>(g_nap_run), static_cast<long long>(g_nap_run_ms));
    }
    g_nap_run = 0;
    g_nap_run_ms = 0;
    g_nap_said_ms = 0;
    return;
  }
  if (!g_napped) return;
  // **And a long run of sleeps is said by itself** (0.190.71, the owner: *«I STILL DO NOT SEE ANY LIGHTSLEEP WARNINGS»*): until now the only
  // line of a run came out when something happened, and a quiet board —which is the one that sleeps— never did it. Every five seconds of sleep it
  // says how many there have been and in how many sleeps, which is what turns «I do not see any» into a number (docs/95).
  //
  // **And the line says what has happened and not a scale** (0.190.181): the chip has stopped `g_nap_run` times and the turn has been waiting
  // `g_nap_run_ms` milliseconds with the lock open. The number is of the turn and not of the chip's clock —what counts is the time the
  // kernel has spent in the queue—, so «in all» and not «asleep» (docs/60, docs/95).
  if (g_nap_run_ms - g_nap_said_ms >= kNapSayEveryMs) {
    g_nap_said_ms = g_nap_run_ms;
    /*
    log_printf(pal::kLogDebug, "POWER", "%u light sleep(s), %lld ms in all, and nothing has happened",
               static_cast<unsigned>(g_nap_run), static_cast<long long>(g_nap_run_ms));
    */
  }
}

bool can_deep_sleep() {
  if (g_power == nullptr || !can_sleep(hal::SleepMode::kDeep)) return false;
  if (g_power->can_sleep_with_the_keys()) return true;
  // **And the finger, if it is a door and a person has asked for it** (0.190.105): a board that keeps its touch controller powered while the
  // chip sleeps comes back with a finger on the glass, and that is a third way back —the one the T5 E-Paper S3 Pro has, because its
  // only button cannot be a door of a deep sleep— (docs/50, docs/60).
  if (g_power->can_wake_on_touch() && g_power->wake_on_touch()) return true;
  return the_hour_of_a_sleep(0) > 0;
}

const char* hand_name(Hand hand) {
  switch (hand) {
    case Hand::kBoot:
      return "the boot";
    case Hand::kConsole:
      return "a byte at the console";
    case Hand::kKey:
      return "a key of the dial";
    case Hand::kGlass:
      return "a finger on the glass";
    case Hand::kPolicy:
      return "the policy itself";
  }
  return "something";
}

// **Every hand that moves the counter leaves its name and how many seconds there were** (0.190.77): a countdown that starts again is the one thing
// that can keep a board awake for ever, so **it is said**. It is said when the quiet that is lost was already long (ten seconds, which is what
// the board must have to sleep a nap) and at most once per hand and minute, because a line at every tap is read by nobody
// (docs/60, docs/95).
void note_activity_with(Hand hand) {
  const int64_t was = quiet_ms();
  const int64_t now = mono_now();
  // Once per hand and minute: the line is only useful if it can be read, and a quiet board can receive a hand every ten milliseconds. The
  // «already said» is a flag and not a zero, because a board that has just booted has the clock at zero and the first hand must come out
  // all the same (docs/60, docs/80).
  static bool g_said[5] = {false, false, false, false, false};
  static int64_t g_said_ms[5] = {0, 0, 0, 0, 0};
  const size_t at = static_cast<size_t>(hand);
  if (was >= console_gate_ms() && at < 5 && (!g_said[at] || (now - g_said_ms[at]) >= 60000)) {
    g_said[at] = true;
    g_said_ms[at] = now;
    log_printf(pal::kLogInfo, "POWER", "idle: the quiet starts again: %s (it had %lld s of the %lld the policy asks)",
               hand_name(hand), static_cast<long long>(was / 1000),
               static_cast<long long>(idle_quiet_ms() / 1000));
  }
  g_last_activity_ms = now;
  g_last_activity_epoch_ms = epoch_now();
  g_last_hand = hand;
  g_last_hand_ms = now;
  g_touched_since_boot = true;
}

void note_activity() { note_activity_with(Hand::kPolicy); }
void note_activity(Hand hand) { note_activity_with(hand); }

Hand last_hand() { return g_last_hand; }
int64_t last_hand_ms() { return g_last_hand_ms; }

// **The line of the quiet** (0.190.77): the number that decides the deep sleep, the one the person chose, and the name of the last hand
// with how long ago it was. It is what `power` writes and what a test looks at, because «it does not fall asleep» has to be able to be a phrase with a subject
// (docs/30, docs/60).
bool idle_report(char* out, size_t cap) {
  if (out == nullptr || cap == 0) return false;
  const int64_t quiet = quiet_ms();
  const int64_t now = mono_now();
  const int64_t hand_age = (g_last_hand_ms > 0) ? (now - g_last_hand_ms) : -1;
  // **And the next alarm, which is the other half of the answer** (0.190.77): a policy that says no says it because of the hour it
  // would be woken at, so a line that only said the quiet would leave half of the case untold (docs/60).
  char alarm[64] = {0};
  const int64_t next = alarms::next_wake_mono_ms();  // a tick is not an alarm anybody is waiting for (0.192.60)
  if (next >= 0) {
    const int64_t left = next - now;
    snprintf(alarm, sizeof(alarm), ", and the next alarm is %lld s away", static_cast<long long>((left > 0) ? left / 1000 : 0));
  } else {
    snprintf(alarm, sizeof(alarm), ", and no alarm is waiting");
  }
  const int written = snprintf(out, cap, "idle: %lld s of the %lld the policy asks, the last hand was %s %lld s ago%s",
                               static_cast<long long>(quiet / 1000),
                               static_cast<long long>(idle_quiet_ms() / 1000), hand_name(g_last_hand),
                               static_cast<long long>(hand_age / 1000), alarm);
  return written > 0 && static_cast<size_t>(written) < cap;
}

void note_a_page_on_the_glass() {
  g_a_page_on_the_glass = true;
  // **And the page lights the light** (0.190.161): a wake for an alarm leaves the glass dark until there is something to show, and the
  // moment there is one is this —what has been painted is a page somebody asked for, a `raise` or a window that has drawn—,
  // so the light has to follow it (docs/30, docs/50).
  led::the_glass_is_wanted();
}

// **How much quiet rules** (0.190.9): the setting a person chose in Settings -> Battery —five, ten or fifteen minutes—, and a
// suite that had to wait for them would be a suite minutes slower, so where there is somebody to move the number of the test
// the one of the test rules (docs/60, docs/80).
// **The only question of the quiet, and with two clocks** (0.190.9, 0.190.77): seconds-ish since a person last did anything, and zero
// for the first turn of a boot that has not stamped itself (which is a board that has just come up and not a board that has been quiet
// for ever).
//
// **The count of the deep sleep was the only one left with a single clock**, and the light sleep left it in doubt: the board
// of 20/11 did 2 600 naps and the `Sleep when idle` of five minutes never arrived (the owner). The monotonic of this chip **does**
// advance during a nap (`esp_light_sleep_start` calls `esp_timer_private_advance`), but that is a property of the IDF and not
// of this system, and a board must not stay awake because a call underneath has changed its mind. The hour —the BM8563 of the
// Paper, the `gettimeofday` of the kernel— **counts across everything**, and when the board has one it is the one used. The quiet is **the longest
// of the two**, which is the honest decision: a board must only stay awake if both clocks say there has been
// a hand, and one that stops (or that is corrected backwards) never lengthens the vigil (docs/60, docs/95).
int64_t quiet_ms() {
  const int64_t now = mono_now();
  const int64_t epoch = epoch_now();
  if (g_last_activity_ms <= 0) {
    g_last_activity_ms = now;
    g_last_activity_epoch_ms = epoch;
    g_seen_epoch_ms = epoch;
    g_seen_mono_ms = now;
    return 0;
  }
  const int64_t mono_quiet = now - g_last_activity_ms;
  int64_t quiet = (mono_quiet > 0) ? mono_quiet : 0;
  if (epoch <= 0) return quiet;
  // **An hour that has just arrived cannot be read as a quiet of decades** (0.190.79, and it is the case of the owner's board): a board that
  // boots without an hour —a flat cell, no network— has the stamp of the hour at zero, and without this half of the hour of the counter stayed
  // dead for ever and what survived a nap was only the monotonic, which on this chip does not count it. The stamp is put **continuing
  // the quiet that was already there**, which is what has really happened (docs/60, docs/95).
  if (g_last_activity_epoch_ms <= 0) {
    g_last_activity_epoch_ms = epoch - quiet;
  } else if (g_seen_epoch_ms > 0) {
    // **And if what has moved is the clock, the counter is based on it again without losing what it had** (0.190.79).
    const int64_t stepped = (epoch - g_seen_epoch_ms) - (now - g_seen_mono_ms);
    if (stepped > kClockStepMs || stepped < -kClockStepMs) {
      g_last_activity_epoch_ms = epoch - quiet;
    }
  }
  g_seen_epoch_ms = epoch;
  g_seen_mono_ms = now;
  const int64_t epoch_quiet = epoch - g_last_activity_epoch_ms;
  if (epoch_quiet > quiet) quiet = epoch_quiet;
  return quiet;
}

int64_t idle_quiet_ms() {
#if defined(UNIT_TEST) || defined(PIO_UNIT_TESTING)
  return g_idle_quiet_ms;
#else
  return cfg::idle_quiet_ms();
#endif
}

void set_idle_quiet_ms(int64_t ms) {
#if defined(UNIT_TEST) || defined(PIO_UNIT_TESTING)
  g_idle_quiet_ms = (ms < 0) ? 0 : ms;
#else
  (void)ms;  // a board does not move the number of its own policy: it is the one a person chose in Settings -> Battery (docs/60).
#endif
}

bool idle_sleep_allowed() { return g_idle_allowed; }

void set_idle_sleep_allowed(bool on) {
  g_idle_allowed = on;
  // **And a switch that changes says its own thing again** (0.190.88): what has been said once is what is valid for that state.
  g_idle_fact_said = nullptr;
  // Turning the policy back on does not put the board down in the same millisecond: the
  // quiet count starts again here.
  note_activity();
}

// The idle policy: **a board that keeps the hour in a chip can stop being powered and let
// the quartz count**, which is the whole reason the rule exists (README, law 9). It happens
// only when every one of these holds, and each one is a board that would sleep through
// something:
//
//   - this board's deep sleep is a real power off, which is how the system knows there is a
//     chip behind the hour. On a board whose deep sleep keeps the chip on, the software
//     queue is already free and a restart would be a cost for nothing (that is the ATOM);
//   - an alarm is pending: without a deadline there is nothing to come back to, and a board
//     that sleeps with no hour waits for a finger on the button;
//   - nobody is using it: the console has been quiet, no app is running, no app has said
//     `keep_awake`, and the light is not saying anything —it is an effect that has to be
//     painted every turn, and a board that powers off in the middle of a breath is a light
//     that lies (docs/30);
//   - the wait is long enough that a boot is cheaper than staying awake.
// **The line that says why not** (0.190.12, the owner: *«I cannot get them to fire. Review the code that does the activation and how time is added
// to user_idle»*). A policy that keeps quiet when the time has already passed is a policy that cannot be debugged: the counter may
// be growing and the failing thing may be another condition, and without the line the two things look the same. It is said **once per
// reason** and it is said again at the minute, because a log that repeats itself every turn is read by nobody (docs/30, docs/60).
const char* g_idle_said = nullptr;
int64_t g_idle_said_ms = 0;
// **And the ones that cannot change in this run are said once and with no countdown** (0.190.88, the owner: *«if the option is not
// enabled, why do you bother me with irrelevant messages?»*). A switch turned off or a glass that is not a falling edge are not conditions
// that can be met later: counting the hundred and fifty seconds of three hundred on them is a number that leads nowhere, and repeating it
// every minute fills the log with something the board has already said (docs/30, docs/60).
void say_the_verdict(int64_t quiet, const char* why) {
  const int64_t now = mono_now();
  if (why == g_idle_said && (now - g_idle_said_ms) < 60000) return;
  g_idle_said = why;
  g_idle_said_ms = now;
  log_printf(pal::kLogInfo, "POWER", "idle: %lld s of quiet (the policy asks %lld) and the board stays awake: %s",
             static_cast<long long>(quiet / 1000), static_cast<long long>(idle_quiet_ms() / 1000), why);
}

// **The fact, once, and not in everybody's sight** (0.190.88, the owner: *«if the option is not enabled, why do you bother me with irrelevant
// messages?»*). The policy is not going to put this board down in this run and that does not depend on how long it has been quiet,
// so **it is not news**: it is the answer to a question somebody asks once. It goes to `debug` and it is said when the
// answer changes; the normal log never sees it again (docs/30, docs/60).
void say_the_fact(const char* why) {
  if (why == g_idle_fact_said) return;
  g_idle_fact_said = why;
  log_printf(pal::kLogDebug, "POWER", "idle: this board is not put down by the policy: %s", why);
}

void idle_sleep(int64_t next_alarm_epoch_ms) {
  if (g_power == nullptr || g_clock == nullptr) return;
  // **The two doors that kept quiet** (0.190.77): the switch of the policy and a board whose deep sleep is not a power off were two
  // `return`s with no line, so a board with the switch off —or with a deep sleep that is not a way down— looked
  // exactly the same as a board that had to fall asleep and did not. Now they say their name like the others (docs/30, docs/60).
  if (!g_idle_allowed) {
    say_the_fact("the switch of the idle sleep is off (Settings, Sleep when idle)");
    return;
  }
  // **And the question is whether this board can sleep, not how it goes down** (0.190.272, the owner: *«the M5Paper works great and it shuts down/deepsleep,
  // this version does not seem to do it well. Neither does the shutting the backlight off and going into deepSleep when there is
  // no activity»*). Here there was `deep_powers_off()`, which said that the way down is a real power off —the Paper, with the clock of the clock chip
  // starting it—, and the T5 E-Paper S3 Pro answered no to it because its deep sleep is an ESP32 sleep and not a
  // power off: so **its idle policy came back here every turn and never slept**. What rules is whether going down saves the board
  // and whether there is a door to come back, and both things are asked further down (docs/50, docs/60).
  if (!g_power->can_sleep_on_idle()) {
    say_the_fact("this board's deep sleep is not a way to put it down");
    return;
  }
  // A stage of a longer wait has its hour already written down, and it is not in the queue, so
  // it is the one that counts (docs/60).
  const bool staging = g_coming_back_at > 0;
  const int64_t deadline = staging ? g_coming_back_at : next_alarm_epoch_ms;
  // **A return for an alarm does not wait for the counter** (0.189.182): the hook has already run in the window and there is nobody
  // in front of the glass, so every awake second is a second of the wait thrown away. **For everything else the counter rules**,
  // which is the only thing there is (0.190.9), and the board only goes down when the quiet **reaches** the time the person chose: with five
  // minutes in the drop-down, five minutes and not ten seconds (docs/30, docs/60).
  // **A return for an alarm and a run of a long wait do not wait for the counter** (0.190.18): the board came back on its own and
  // there is nobody in front of the glass, so every awake second is a second of the wait thrown away. **And only while nobody has
  // touched it**: the counter rules over whoever is on top of it, and a hand in the first turn must not see the board go down underneath (docs/60).
  // **And the rule of 0.190.12 —«a wake for an alarm does not go down again with nothing in the queue»— is no longer there, and it must not be**
  // (0.190.19): when the glass said the sleep, a wake for an alarm **has painted nothing**, so staying awake showed
  // no page —what could be seen was the image of the sleep and the board spending current—. What does remain of that rule is the **first
  // turn**: `straight_back_down` is only true if nobody has touched the board. **And an alarm that has to be seen is not a case of this
  // policy**: if it asks for the front page (`raise`), `for_an_alarm` of the boot is already false because there is an app in front, and while there
  // is one the policy does not sleep (`an app is in front`, below) (docs/30, docs/60).
  const bool straight_back_down = (staging || g_for_an_alarm) && !g_touched_since_boot;
  const int64_t quiet = quiet_ms();
  if (!straight_back_down && quiet < idle_quiet_ms()) return;

  // **And now, can it go?** Each of these is a board that would sleep through something, and each one says its name.
  const int64_t now_epoch = g_clock->epoch_ms();
  // **The hour that will be armed is the one that counts** (19/11): `sleep()` takes the earlier of the deadline and the nearest alarm in
  // the queue, so the guard has to look at the same hour; otherwise an alarm two seconds away passes a guard that only
  // looked at a staging deadline an hour away (docs/60).
  const int64_t hour = the_hour_of_a_sleep(deadline);
  // **A page that is the home one is nobody working** (0.189.182): the idle policy refused to sleep while any app was in
  // front, and the board of this system has the launcher there always —so a board with `cfg home` never slept and
  // its alarm stayed waiting for a sleep that did not come—. The home closes with its goodbyes and its session, like any
  // other page (docs/60, docs/90).
  const bool the_home_page =
      shell::app_running() && cfg::home_app()[0] != '\0' && strcmp(shell::app_id(), cfg::home_app()) == 0;
  // **The card of the system only exists where there is glass** (0.190.13): the whole of `panel.cpp` is `#if LUNOK_GLASS`, so the
  // four boards without a screen —the two ATOMs, the devkit and the T-Koala— do not even have the symbol `panel::open()`, and the call without a
  // guard left those four **without a link** since 0.190.5 (found compiling the six bands of the CI on 18/11). It is the
  // same guard that `kernel.cpp` uses for the card (docs/50, docs/75).
  bool the_card_is_out = false;
#if LUNOK_GLASS
  the_card_is_out = panel::open();
#endif
  const char* why = nullptr;
  if ((shell::app_running() && !the_home_page) || keeping_awake()) {
    why = "an app is in front, or an app asked to stay awake";
  } else if (the_card_is_out) {
    // **And the card of the system, which is the system in use** (0.190.5): while the card of the panel is out the app does not run
    // (`kernel.cpp` skips its turn), so the board is the system's and a person is reading it (docs/30, docs/60, docs/90).
    why = "the card of the system is out";
  } else if (led::animating()) {
    // An effect of the light is the board saying something right now, and it is painted once a turn: powering off would cut it.
    why = "the light has a frame to paint";
  } else if (hour > 0 && now_epoch <= 0) {
    why = "the board has no hour to wake at";
  } else if (hour > 0 && (hour - now_epoch) < kMinIdleSleepMs) {
    why = "the alarm is closer than the way down and a boot are worth";
  } else if (hour <= 0 && !can_deep_sleep_with_the_keys()) {
    why = "there is no alarm, and no key wakes this board";
  }
  if (why != nullptr) {
    say_the_verdict(quiet, why);
    return;
  }

  g_coming_back_at = 0;
  // **With no alarm at all, the door is the key** (0.190.12, the owner: *«the Toggle to enable the DeepSleep and a drop-down selector of the
  // time»*): the policy did nothing at all when the queue was empty —a `return` with no line—, so a board with no alarm
  // never fell asleep and the Battery switch did nothing. Now it goes down **to the key**: the session is saved, the image of the sleep is painted
  // and the board goes back where it was when somebody presses the dial, which is what this switch means (docs/50, docs/60, docs/90).
  // **And the path of the key is the same whether this boot has come for an alarm or not** (0.190.14). **Here there is no
  // hour** —the queue is empty—, and the counter of the quiet has really run out unless a return has got this far, so
  // going down to the key is what the person chose. **Tying it to `g_for_an_alarm` was a door closed from inside**:
  // that flag is true for the whole run of a wake for an alarm, so when the queue emptied the code fell into the path of
  // the alarm with `deadline` zero, said `-1767225 s to the next alarm`, `power::sleep` refused it and the counter started again:
  // a board that had woken for an alarm **never fell asleep again** until it was restarted (found reading the code, 19/11).
  // **And a return that gets here without having slept in the first turn is a hand**: `straight_back_down` only skips the counter
  // if nobody has touched the board, and the line above already says how many seconds of quiet there have been (docs/60).
  if (hour <= 0) {
    sayf("nothing to do for %lld s, sleeping until a key", static_cast<long long>(quiet / 1000));
    log_printf(pal::kLogInfo, "POWER",
               "idle deep sleep: no alarm to come back for, %lld s of quiet (the policy asks %lld), a key wakes the board",
               static_cast<long long>(quiet / 1000), static_cast<long long>(idle_quiet_ms() / 1000));
    note_activity();
    // **And the door is the system's and not the chip's** (0.190.14): `shell::deep_sleep` is the same path as the moon button
    // of the panel and the `deepsleep` of the prompt, and it is the one that **ends the run** when what goes down is an emulator (`kernel::shutdown`). With
    // the call to the chip and nothing else, the emulator stayed with the image of the sleep on the glass, the app closed and the process alive —and the fake
    // power even said «the emulator ends» while it did not end— (docs/50, docs/60, docs/85).
    (void)shell::deep_sleep("the board is idle and there is no alarm");
    return;
  }
  g_idle_said = nullptr;
  // **The line of the why** (0.190.5, the owner: *«put a log when the automatic deepsleep has to fire»*). A sleep that comes from the policy
  // and not from a person is a line a board should be able to explain, so the line says **the three figures of the decision**: how much is
  // left to the next alarm, how long the board has been quiet and how many seconds of quiet the policy asks of it —and if it is a
  // return of an alarm it says so, because that is the only decision that does not wait for the counter— (docs/60, docs/90).
  const int64_t wait = hour - now_epoch;
  sayf("nothing to do for %lld s, sleeping until the next alarm",
       static_cast<long long>(wait / 1000));
  log_printf(pal::kLogInfo, "POWER",
             "idle deep sleep: %lld s to the next alarm, %lld s of quiet (the policy asks %lld), %s",
             static_cast<long long>(wait / 1000), static_cast<long long>(quiet / 1000),
             static_cast<long long>(idle_quiet_ms() / 1000),
             (!staging && g_for_an_alarm) ? "a wake for an alarm goes straight back down" : "nobody has used the board");
  // Does not come back: on this board the power goes and the clock chip brings it back.
  // If it does come back (a cable in the slot), the board is being used again.
  sleep(hal::SleepMode::kDeep, deadline);
  note_activity();
}

bool request_sleep(hal::SleepMode mode, int64_t at_epoch_ms) {
  if (g_power == nullptr || !can_sleep(mode)) return false;
  if (mode == hal::SleepMode::kDeep && at_epoch_ms <= 0) return false;
  // One sleep at a time: two answers would be two promises for one wake.
  if (g_pending) return false;
  g_pending = true;
  g_pending_from_app = true;
  g_pending_mode = mode;
  g_pending_at = at_epoch_ms;
  return true;
}

// **The cable, announced once** (0.190.165, the owner: *«Add a toggle to Settings->System "Announce charge" (true by default) that will show
// the "charging" splash when it detects that the cable goes in. Until it is unplugged the charging splash cannot be shown again»*): the charger
// is asked every two seconds while the switch says so, and what is looked at is **the edge** —the board that had no cable and now has one— and not the state,
// so the image comes out once per cable and not at every turn. The first read of the run only remembers how the board is: a wake-up with
// the cable already in is not a cable that has been plugged (docs/30, docs/50, docs/60).
bool g_cable_known = false;
bool g_cable_has_current = false;
int64_t g_announce_asked_ms = -1;
const int64_t kAnnounceEveryMs = 2000;

void announce_the_cable() {
  if (!cfg::announce_charge()) {
    g_cable_known = false;
    g_announce_asked_ms = -1;
    return;
  }
  const int64_t now = mono_now();
  if (g_cable_known && g_announce_asked_ms >= 0 && (now - g_announce_asked_ms) < kAnnounceEveryMs) return;
  g_announce_asked_ms = now;
  int mv = 0;
  int pct = 0;
  bool charging = false;
  // **A gauge that does not answer is not a cable arriving**: what could not be read does not change what the board believes (docs/50).
  if (!battery(mv, pct, charging)) return;
  const bool first = !g_cable_known;
  const bool was = g_cable_has_current;
  g_cable_known = true;
  g_cable_has_current = charging;
  if (first || !charging || was) return;
  // **And the image, with the person's page behind it**: the splash paints the whole screen, so what was there is owed again
  // whole and the kernel's turn pays for it (`ui::owes_paint` → `ui::idle`), because a quiet app has to do nothing to get back to its page (docs/30).
  // **And the picture owns the glass until a finger or the wait sends it away** (26/12/2026): the page under it is held —an app
  // that presents does not paint over the notice— and the fingers of the glass are the picture's, so a tap that was meant for the
  // splash does not touch the app behind it (docs/30, docs/50).
  if (splash::show_holding(splash::kCharging)) {
    log_printf(pal::kLogInfo, "POWER", "the cable is in: the glass says the charge");
  } else {
    log_printf(pal::kLogDebug, "SPLASH", "no picture of the charge: %s", splash::last_error());
  }
}

void poll(int64_t next_alarm_epoch_ms) {
  // **Here there used to be the window and the governor** (0.179.38, 0.189.95): a heavy piece of work took the top step for a few
  // seconds and the load of a minute decided the next one. Since 0.190.175 the chip counts those that want the ceiling (its
  // lock) and decides the frequency between the floor and the ceiling itself, so this turn has nothing to say about the
  // speed (docs/50, docs/60).
  // **And the cable, which is a photograph and not a light** (0.190.165): two seconds of lag on a cable that a person has just put in, and the price of this
  // line is one reading of the gauge every two seconds and only with the switch on (docs/30, docs/50).
  announce_the_cable();
  if (g_pending) {
    const bool from_app = g_pending_from_app;
    const hal::SleepMode mode = g_pending_mode;
    const int64_t at = g_pending_at;
    g_pending = false;
    g_pending_from_app = false;

    const bool back = sleep(mode, at);
    // The promise of an app is kept when the board is back. A deep sleep closes the
    // app, so there is nobody left to tell (docs/30).
    if (from_app && mode != hal::SleepMode::kDeep) luabind::power_progress(back);
    return;
  }
  idle_sleep(next_alarm_epoch_ms);
}

bool keep_awake(bool on) {
  g_keep_awake = on;
  return g_keep_awake;
}

bool keeping_awake() { return g_keep_awake; }

bool battery(int& mv, int& pct, bool& charging) {
  // The gauge answers over the I2C and the bar asks for it on every turn (docs/50).
  meter::Scope scope(meter::kPowerBattery);
  if (g_power == nullptr) return false;
  return g_power->battery(mv, pct, charging);
}

// **What the coulomb counter knows beyond that** (0.190.155): the current and the capacities, which the page of the battery asks
// for when it draws the volts and the cable. A board without a part that counts answers false and the page says nothing, which is
// what a board that does not know it has to do (docs/30, docs/50).
bool battery_detail(hal::IPower::BatteryDetail& out) {
  meter::Scope scope(meter::kPowerBattery);
  if (g_power == nullptr) return false;
  return g_power->battery_detail(out);
}

// **And the charger, which is the same bus and the same question** (0.190.156): what the cable is and what is going into the cell.
bool charger_detail(hal::IPower::ChargerDetail& out) {
  meter::Scope scope(meter::kPowerBattery);
  if (g_power == nullptr) return false;
  return g_power->charger_detail(out);
}

// **The battery that has run out** (0.183.0): one question with one rule —a gauge that answers, no cable in the slot, and a
// charge at or under the mark— so that the boot, the way down and `power` cannot disagree about a board that is over. A
// board whose gauge says nothing is not a flat board, and the answer says so by being false (docs/50).
bool battery_is_low(int& pct) {
  pct = 0;
  int mv = 0;
  bool charging = false;
  if (!battery(mv, pct, charging)) return false;
  return !charging && pct <= static_cast<int>(kLowBatteryPercent);
}

// **The picture of the boot when the battery is what it is** (0.183.0): the drawing the person chose, unless the cell is
// under the mark, and then `lowbatt` — a board that comes up with nothing left says it once, on the one page nobody has to
// ask for (docs/50).
splash::Kind boot_picture(const char* chosen, bool known, int pct, bool charging) {
  if (known && !charging && pct <= static_cast<int>(kLowBatteryPercent)) return splash::kLowBattery;
  const splash::Kind moment = splash::kind_of(chosen);
  return (moment == splash::kNone) ? splash::kBoot : moment;
}

// **The picture of the way down** (0.183.0): the reason the board stops is what the glass says. A deep sleep is `sleep`
// —the board comes back by itself and the picture is the promise of it—, a board whose battery has gone is `lowbatt`, and
// everything else is the goodbye of `poweroff`. A light sleep is a nap and paints nothing (docs/50).
splash::Kind going_down_picture(bool deep) {
  int pct = 0;
  if (battery_is_low(pct)) return splash::kLowBattery;
  return deep ? splash::kSleep : splash::kPowerOff;
}

// ---- the load of the system (0.189.93, docs/50, docs/60) ----
//
// **Two meter readings and no clock of its own**: the load of a window is the difference of the meters between two
// asks —the turn of the kernel and the wait inside it—, so this costs nothing when nobody asks and it cannot drift from the
// numbers `stats` prints. What is kept is the last sample and when it was taken (docs/30, docs/95).
namespace {

const uint32_t kLoadLowPct10 = 200;    // under twenty per cent the board is reading a page and nothing else
const uint32_t kLoadHighPct10 = 600;   // over sixty it is painting, starting an app or turning a page of a book
const uint32_t kLoadBandPct10 = 50;    // five points of band, or a clock that moves at every turn

uint32_t g_load_at_ms = 0;
uint64_t g_load_loop_us = 0;
uint64_t g_load_wait_us = 0;
uint32_t g_load_pct10 = 0;
Load g_load = Load::kNormal;

}  // namespace

Load load_of(uint32_t percent10, Load current) {
  switch (current) {
    case Load::kLow:
      return (percent10 >= kLoadLowPct10 + kLoadBandPct10) ? Load::kNormal : Load::kLow;
    case Load::kHigh:
      return (percent10 + kLoadBandPct10 <= kLoadHighPct10) ? Load::kNormal : Load::kHigh;
    case Load::kNormal:
    default:
      if (percent10 >= kLoadHighPct10) return Load::kHigh;
      if (percent10 + kLoadBandPct10 < kLoadLowPct10) return Load::kLow;
      return Load::kNormal;
  }
}

const char* load_name(Load load) {
  switch (load) {
    case Load::kLow:
      return "low";
    case Load::kHigh:
      return "high";
    case Load::kNormal:
    default:
      return "normal";
  }
}

Load load() {
  const uint32_t now = pal::system().millis();
  const uint64_t loop_us = meter::us(meter::kLoop);
  const uint64_t wait_us = meter::us(meter::kQueueWait);
  // **The first question answers from the boot and opens the window**: a board that has just booted has no window of
  // its own yet, and a first answer of "normal, zero per cent" is a word that is not the truth —the boot is the heaviest
  // thing this board does—. Division by nothing is what a first draft did, and it said a hundred per cent for ever (vist a
  // the emulator, 15/11).
  if (g_load_at_ms == 0) {
    if (now > 0) {
      const uint64_t busy = (loop_us > wait_us) ? (loop_us - wait_us) : 0;
      g_load_pct10 = static_cast<uint32_t>((busy * 1000ULL) / (static_cast<uint64_t>(now) * 1000ULL));
      g_load = load_of(g_load_pct10, g_load);
    }
    g_load_at_ms = now;
    g_load_loop_us = loop_us;
    g_load_wait_us = wait_us;
    return g_load;
  }
  const uint32_t span = now - g_load_at_ms;
  if (span < kLoadWindowMs) return g_load;
  const uint64_t turned = (loop_us > g_load_loop_us) ? (loop_us - g_load_loop_us) : 0;
  const uint64_t waited = (wait_us > g_load_wait_us) ? (wait_us - g_load_wait_us) : 0;
  const uint64_t busy = (turned > waited) ? (turned - waited) : 0;
  g_load_pct10 = static_cast<uint32_t>((busy * 1000ULL) / (static_cast<uint64_t>(span) * 1000ULL));
  g_load = load_of(g_load_pct10, g_load);
  g_load_at_ms = now;
  g_load_loop_us = loop_us;
  g_load_wait_us = wait_us;
  return g_load;
}

uint32_t load_percent10() { return g_load_pct10; }

bool cpu_auto() { return policy_is_auto(); }

// **What the board answered at boot** (0.190.227): a run does not change chip, so this question is asked once and the
// rest of the system reads it from here (docs/50, docs/60).
bool scales_the_clock() { return !g_fixed_clock; }

// **The finger, said by whoever sees it** (0.190.87): `touch::poll` is the only one that knows whether there is a contact, and this is the place where it is turned
// into the two decisions that depend on it —the nap and the speed— so the kernel does not have to ask for it on every turn (docs/30).
void note_a_finger(bool down) {
  if (down == g_a_finger_down) return;
  g_a_finger_down = down;
  if (down) {
    // A finger is a job a person is waiting for: the top, and with no window, because what takes it away is the finger and not the clock.
    hold_cpu(kBusyMhz, 0, "a finger on the glass");
    return;
  }
  rest_cpu("the finger is up");
}

bool a_finger_is_down() { return g_a_finger_down; }

void set_cpu_auto(bool on) {
  // **And on a board without DFS the switch does nothing, and it says so** (0.190.227): the clock is always at the top there, so turning the
  // automatic scaling on would be a switch that moves and changes nothing (docs/50, docs/60).
  if (g_fixed_clock) {
    log_printf(pal::kLogInfo, "POWER", "this board does not scale its clock: the switch changes nothing (cpu %u MHz)",
               static_cast<unsigned>(kBusyMhz));
    return;
  }
  set_policy(on);
  // **And it is saved** (0.190.85): a decision that does not survive a reboot is not a decision, it is a coincidence of the run.
  write_in(kNs, kCpuAutoKey, on ? "on" : "off");
  // **Turning it back on is a decision taken now and not on the next turn** (0.190.175): the range is said to the chip in the
  // same line that turns the policy on, or a person would see the answer of a policy that has not run (docs/60).
  apply_the_range(on ? "the automatic scaling is on" : "the automatic scaling is off");
}

// ---- the speed, with the chip's PM (0.190.175) ----
//
// *«Do not change the frequency so often... Keep samples, for a minute: if the trend is up, raise the CPU; if it is
// less, you lower it; if it is similar, you stay as you are.»* (the owner, 0.189.95)
//
// **These three functions were deleted here**: `take_a_sample`, `trend_of`, `trend_step` and `govern_cpu` were this system
// guessing the load of a minute with thirty bytes and two means, and what they have left is the part the chip cannot know —the
// intention of whoever is working—, which lives in `hold_cpu`, `work_cpu` and `wait_cpu` with the ceiling lock (docs/50, docs/60).

uint32_t cpu_mhz() { return (g_power != nullptr) ? g_power->cpu_mhz() : 0; }

uint32_t resting_cpu_mhz() { return g_cpu_rest_mhz; }

bool set_cpu_mhz(uint32_t mhz) {
  if (g_power == nullptr) return false;
  // The steps are the board's, and the kernel does not invent them: 80 is the
  // floor because below it the APB goes down with the CPU and the serial port
  // stops making sense, and 240 is the ceiling of this chip (docs/50).
  if (mhz < 80 || mhz > 240) return false;
  // **What is not one of the three steps is refused and not rounded** (0.179.38): a rounded speed is a lie about what it costs,
  // and the prompt says the number back (`power cpu 200` is not 240). The clamp of 0.189.107 answers the other question —a
  // step the person forbade— and it was turning that refusal into a silent round up, which is what 0.189.112 undoes here
  // (docs/50, docs/60).
  if (mhz != kIdleMhz && mhz != kRestingMhz && mhz != kBusyMhz) return false;
  // **And here there are no steps to choose from** (0.190.227): a board that does not scale always goes to the top, and asking it for eighty is not a number it does not
  // do, it is a thing that does not exist on this board (docs/50, docs/60).
  if (g_fixed_clock && mhz != kBusyMhz) return false;
  // **And since 0.190.175 it is not clamped to the mask**: `Speed:` and `power cpu N` are a person's decision about the floor and the
  // ceiling at once (a range of a single value), and the mask only rules when automatic scaling is on —where what there is is a floor and
  // a ceiling and not three steps— (docs/50, docs/60).
  const uint32_t before = g_power->cpu_mhz();
  // The processor changes market: it is a call to the board and not a variable (docs/30). **And the port is emptied
  // before it**, or the line in flight comes out garbled (0.179.43, `empty_the_line`).
  meter::Scope scope(meter::kCpuSet);
  empty_the_line();
  if (!g_power->set_cpu_mhz(mhz)) return false;
  // **The speed someone asks for is the resting one** (0.179.38): a person at the prompt or an app that asked for a step is
  // choosing what the system works at, so the step is not undone by the next start that ends; and a window that was owed
  // is not owed any more, because the next step to take is this one.
  g_cpu_rest_mhz = mhz;
  g_range_low = mhz;
  g_range_high = mhz;
  // **And the chosen step is saved too** (0.190.85): `power cpu 160` or the `Speed:` row of Settings are a person's choice and
  // the board has to line up with it next time (docs/50, docs/60).
  {
    char number[8];
    snprintf(number, sizeof(number), "%u", static_cast<unsigned>(mhz));
    write_in(kNs, kCpuSpeedKey, number);
  }
  // **A step asked for by hand stops the automatic policy** (0.189.94): a person who fixed a step did it to measure something,
  // and a governor that undoes it two hundred and fifty milliseconds later is a governor nobody can measure against.
  set_policy(false);
  log_printf(pal::kLogInfo, "POWER", "cpu %u MHz from %u (asked, the automatic scaling is off)", static_cast<unsigned>(g_power->cpu_mhz()),
             static_cast<unsigned>(before));
  return true;
}

// **Demanar el sostre i deixar-lo anar** (0.190.175): `mhz` is the step the caller has in mind and the chip only has two —the
// floor and the ceiling of the range—, so a request at or above the top takes the lock of `ESP_PM_CPU_FREQ_MAX` and a request at
// or below the bottom gives it back. **`hold_ms` does nothing any more**: the lock counts its takes, and a window that ended in one turn
// of the kernel is what the chip already knows how to do on its own (docs/50, docs/60).
void hold_cpu(uint32_t mhz, int32_t hold_ms, const char* why) {
  (void)hold_ms;
  if (g_power == nullptr || mhz < 80 || mhz > 240) return;
  // **And with scaling off, a push does not move the board** (0.190.85): `hold_cpu` was the only door to the speed that did not
  // ask anything, and the boot (`kernel::boot`) and the start of an app went through it —so with scaling off the
  // CPU went up to 240 all the same and the log message was the answer of a path that had to keep quiet—. What a person commands with
  // `Speed:` is the speed and nothing else; what comes after stays where they put it (docs/50, docs/60).
  if (!policy_is_auto()) return;
  const bool top = (mhz >= kBusyMhz);
  const uint32_t before = g_power->cpu_mhz();
  if (!g_power->hold_cpu_top(top)) return;
  const uint32_t now = g_power->cpu_mhz();
  // **The line is the same as before and only comes out when the number has moved**: a board whose speed changed without a line is a board
  // nobody can measure, and a line that says the same number says nothing (docs/50, docs/60).
  if (now != before) {
    log_printf(pal::kLogInfo, "POWER", "cpu %u MHz from %u (%s)", static_cast<unsigned>(now), static_cast<unsigned>(before),
               (why != nullptr) ? why : "?");
  }
}

void rest_cpu(const char* why) {
  if (g_power == nullptr) return;
  // **I un dit a sobre no baixa la velocitat** (0.190.87): a finger held still on a panel that only reports a change keeps the top
  // without asking for it again, which is the lock's own count and no longer a window that has to be renewed (docs/30, docs/50).
  if (g_a_finger_down) return;
  if (!policy_is_auto()) return;
  const uint32_t before = g_power->cpu_mhz();
  if (!g_power->hold_cpu_top(false)) return;
  const uint32_t now = g_power->cpu_mhz();
  if (now != before) {
    log_printf(pal::kLogInfo, "POWER", "cpu %u MHz from %u (%s)", static_cast<unsigned>(now), static_cast<unsigned>(before),
               (why != nullptr) ? why : "?");
  }
}

// **A job wants the top** (0.190.26): the lock of the top step, taken, and the `wait_cpu` or the `rest_cpu` that comes
// afterwards. **This is what the chip's DFS cannot know**: that a decode which starts slow and ends fast is one piece of work and
// not a load that climbed, and that a wait on the card is not work (docs/50, docs/60).
void work_cpu(const char* why) {
  if (!policy_is_auto()) return;
  hold_cpu(kBusyMhz, 0, why);
}

// **And a wait wants nothing** (0.190.26): the bottom step, and **no window**, because what comes next is not a wait and the
// governor has to be able to raise it again when the sample says so. It is the card, the wire and the ink of the panel: time the
// chip spends with nothing to compute (docs/50, docs/60).
void wait_cpu(const char* why) {
  if (!policy_is_auto()) return;
  // **And a wait with a finger on it does not exist** (0.190.87, found in the whole run): the kernel waits between turns and a wait asks
  // for the bottom step, but while a finger touches the glass the board is working for a person —the frame that has to be read and the
  // page that has to be painted— and lowering its clock on every wait left the top in a single turn (docs/30, docs/50).
  if (g_a_finger_down) return;
  hold_cpu(kIdleMhz, 0, why);
}

// **The page from before, written for the boot that comes** (0.200.70): the name the rest of the system calls, so a restart that is not a
// sleep can write the same record without reaching into a function whose name this file's own power object also wears (docs/30).
void remember_the_page() { save_session(); }

void restore_session() {
  if (g_nvs == nullptr) return;
  char id[kIdCap];
  if (!read_text(kAppKey, id, sizeof(id))) return;
  char path[kPathCap];
  const bool has_path = read_text(kPathKey, path, sizeof(path));
  // **The console it had when it was left in memory** (0.190.278): an app that slept in the background comes back to the background, and one that was on the wire
  // comes back to the wire —because what parked it was sleep and not anybody's decision (docs/30, docs/90).
  char was_detached[8] = {0};
  const bool detached = read_text(kDetachedKey, was_detached, sizeof(was_detached)) && was_detached[0] == 'o' &&
                        was_detached[1] == 'n';
  // Read once: an app that cannot start must not make the board boot into it for
  // ever, and a boot that comes back to the same app is the same as a boot loop
  // nobody asked for (docs/90).
  write_text(kAppKey, nullptr);
  write_text(kPathKey, nullptr);
  write_text(kDetachedKey, nullptr);

  // **The line says what happens and not what was being attempted** (0.190.24): it was printed before the two guards, so a boot that
  // came back for an alarm said `home_eink comes back where it was` and then, in the next line, `home_eink does not come
  // back: clock is in front` —two lines that contradict each other, of an app that did not move—. One line per outcome
  // (docs/60, docs/90).
  //
  // **An app that has come to the front keeps the glass** (0.189.175): a `raise` alarm delivered at boot has already put
  // its app in front, and a second `run_app` on top of it is refused by the interpreter.
  if (shell::app_running()) {
    sayf("%s does not come back: %s is in front", id, shell::app_id());
    return;
  }
  // **A page that comes back from a session** (0.190.251): `come_back` is what makes it read its `state` and not wash the glass (docs/90).
  shell::AStart start;
  start.id = id;
  start.path = has_path ? path : nullptr;
  start.come_back = true;
  // **And the glass is washed before the page comes back** (0.190.294): what is on the glass is the image of the sleep, and the first page of
  // the app paid the debt with its mode and left it underneath (the owner: *«the screen stays dirty with the sleep drawing and it stays when coming back
  // to home»*). The wash is that of the whole view and the system pays it before the app draws (docs/30, docs/50, docs/90).
  start.wash = true;
  start.wire = detached ? shell::Wire::kDetached : shell::Wire::kAttached;
  if (!shell::start_a_page(start)) {
    sayf("%s could not come back (is it still there?)", id);
    return;
  }
  sayf("%s comes back where it was", id);
}

// **The radio that has to be tried again after a silent restart** (0.200.70): written by `reboot_silently` before the board goes
// and read —and forgotten— by the boot that follows, so a radio that does not fit in the memory gets exactly one more chance with the
// heap empty. The two words are the two radios, and anything else is no radio (docs/50, docs/60).
static void save_the_radio_we_want(Radio which) {
  const char* word = (which == Radio::kBluetooth) ? "bt" : ((which == Radio::kWifi) ? "wifi" : "");
  write_text(kRadioKey, (word[0] != '\0') ? word : nullptr);
}

Radio the_radio_we_want() {
  char text[8];
  if (!read_text(kRadioKey, text, sizeof(text))) return Radio::kNone;
  write_text(kRadioKey, nullptr);
  if (strcmp(text, "bt") == 0) return Radio::kBluetooth;
  if (strcmp(text, "wifi") == 0) return Radio::kWifi;
  return Radio::kNone;
}

// **And asking for the silent reboot** (0.200.70): the driver said that the radio did not fit, and the kernel does not restart from
// inside the call —a page has its own call in flight there— but at the next turn, which is what `a_silent_restart_is_due` consumes. The
// two answers are ordered: the Bluetooth wins if both were asked in the same turn, because it is the one that costs the most memory and
// the one a person turned on with a switch (docs/30, docs/50, docs/75).
bool g_silent_bt = false;
bool g_silent_wifi = false;

void ask_for_a_silent_restart(Radio which) {
  // **A silent reboot has a single chance** (0.200.70): the boot that came back to try the radio is the one that must not ask for
  // another restart —a board that never succeeds would restart for ever, and what the owner wants is that it be tried once more and that, if
  // no es pot, es digui— (docs/30, docs/50, docs/75).
  if (boot_kind() == BootKind::kSilent) {
    log_printf(pal::kLogWarn, "POWER",
               "the radio did not fit again and this run came from a silent restart: there is no second one, and the log says so");
    return;
  }
  if (which == Radio::kBluetooth) g_silent_bt = true;
  if (which == Radio::kWifi) g_silent_wifi = true;
}

Radio a_silent_restart_is_due() {
  if (!g_silent_bt && !g_silent_wifi) return Radio::kNone;
  const Radio which = g_silent_bt ? Radio::kBluetooth : Radio::kWifi;
  g_silent_bt = false;
  g_silent_wifi = false;
  return which;
}

// **What writes the mark before restarting** (0.200.70): the session of the page is already written by `save_session`, and this adds the
// two words the next boot reads: that this is a silent restart and which radio it has to try again (docs/30, docs/50).
bool mark_the_silent_restart(Radio which) {
  if (g_nvs == nullptr) return false;
  save_the_radio_we_want(which);
  write_in(kPowerNs, kSilentKey, "on");
  // **What is checked is what the store has and not what was asked of it** (0.190.68): a store that did not take the write is a
  // restart that comes back as a plain one —the pages start from the beginning, which is bad but not a loop— and the caller says it.
  char back[8];
  size_t len = 0;
  return g_nvs->get(kPowerNs, kSilentKey, back, sizeof(back) - 1, len) && len > 0;
}

void forget_session() {
  write_text(kAppKey, nullptr);
  write_text(kPathKey, nullptr);
  write_text(kDetachedKey, nullptr);
  write_text(kWakeKey, nullptr);
}

// **The mark that the RTC RAM keeps** (0.189.180): four bytes at the front of `/rtc`, which is the one memory the power takes
// away and a reset does not. Nothing else in this system writes that file (docs/70).
const uint8_t kBootMagic[4] = {'L', 'U', 'N', 'K'};
BootKind g_boot_kind = BootKind::kNew;

// The note a deep sleep leaves, read and consumed (docs/60).
bool coming_back_from_a_sleep(hal::IKeyValue& nvs) {
  char text[8];
  size_t len = 0;
  const bool slept = nvs.get(kPowerNs, kSleptKey, text, sizeof(text) - 1, len);
  if (slept) nvs.erase(kPowerNs, kSleptKey);
  return slept;
}

// **The mark of a silent reboot, read and consumed** (0.200.70): the same shape as the mark of the sleep, and consumed for the
// same reason —a boot that came back this way must not make the next one come back too (docs/30, docs/50).
bool coming_back_in_silence(hal::IKeyValue& nvs) {
  char text[8];
  size_t len = 0;
  const bool silent = nvs.get(kPowerNs, kSilentKey, text, sizeof(text) - 1, len);
  if (silent) nvs.erase(kPowerNs, kSilentKey);
  return silent;
}

// **What the RTC RAM remembers**: the mark is four bytes and it is not a filesystem, so a file that does not open is a memory
// that is not there and a memory that is not there is the power coming back (docs/70).
bool the_rtc_remembers(hal::IStorage* rtc) {
  if (rtc == nullptr) return false;
  hal::FileSlot slot;
  if (!rtc->open("", hal::OpenMode::kRead, slot)) return false;
  uint8_t head[sizeof(kBootMagic)] = {0, 0, 0, 0};
  const int32_t got = rtc->read(slot, head, sizeof(head));
  rtc->close(slot);
  if (got != static_cast<int32_t>(sizeof(head))) return false;
  return memcmp(head, kBootMagic, sizeof(head)) == 0;
}

void leave_the_mark(hal::IStorage* rtc) {
  if (rtc == nullptr) return;
  hal::FileSlot slot;
  if (!rtc->open("", hal::OpenMode::kReadWrite, slot)) return;
  rtc->write(slot, kBootMagic, sizeof(kBootMagic));
  rtc->close(slot);
}

BootKind boot_kind() { return g_boot_kind; }

bool came_back_for_an_alarm() { return g_for_an_alarm; }

bool woken_by_an_alarm() { return g_woke_by_an_alarm; }

const char* boot_kind_word(BootKind kind) {
  switch (kind) {
    case BootKind::kRestart:
      return "restart";
    case BootKind::kSleep:
      return "sleep";
    case BootKind::kSilent:
      return "silent";
    default:
      return "new";
  }
}

BootKind note_the_boot(hal::IPlatform& platform) {
  hal::IKeyValue* nvs = platform.nvs();
  hal::IStorage* rtc = platform.storage("/rtc");
  // **And what woke it, here and not in `power::boot`** (0.189.182): the clock is a door of the platform and this is the one call
  // of the boot that has it before anything else has been touched; the two answers of a chip that came back are its own timer and
  // the clock chip's quartz, and a button, the console or the power are a person (docs/50, docs/60).
  hal::IClock* clock = platform.clock();
  const hal::WakeCause woke = (clock != nullptr) ? clock->last_wake() : hal::WakeCause::kOther;
  g_woke_by_an_alarm = (woke == hal::WakeCause::kTimer || woke == hal::WakeCause::kClock);
  // **And the board rules over the clock when it knows which line has opened** (0.191.11, the owner: *«when you press the Sleep button it does not turn off, and on
  // coming back it does not clean???»*). This decision is the one that says whether the glass is touched or not: a wake that looked like an alarm leaves the glass asleep
  // and **no paint reaches it** (`display::present` discards them), so the board comes back with the sleep drawing on the glass and the page of
  // the person never appears. And on the T5S3 the chip's clock could not tell it apart: the three doors —the clock, the BOOT and the finger— are the
  // same line of the `ext1`, and `RtcClock::last_wake` answered «the clock» whenever the PCF8563 had the alarm flag set
  // (docs/30, docs/50, docs/60).
  hal::IPower* board_power = platform.power();
  const hal::IPower::Door door = (board_power != nullptr) ? board_power->the_door_that_opened() : hal::IPower::Door::kUnknown;
  switch (door) {
    case hal::IPower::Door::kTimer:
    case hal::IPower::Door::kClock:
      g_woke_by_an_alarm = true;
      break;
    case hal::IPower::Door::kKey:
    case hal::IPower::Door::kGlass:
      // **Somebody is there**: the glass has to wake up and the page has to come back.
      g_woke_by_an_alarm = false;
      break;
    default:
      break;  // a board that cannot say leaves the clock's answer standing
  }
  // **A new boot, and two things that belong to this boot** (0.190.18): nobody has touched the board yet —which is what makes a wake for an
  // alarm and a stage of a long wait go straight down— and the glass still says what the sleep left on it. It is put here and not in
  // `power::boot` because the alarm windows run **before** (`kernel::boot`), and a window that has painted is a glass that no longer
  // says the sleep (docs/30, docs/60).
  g_touched_since_boot = false;
  g_a_page_on_the_glass = false;
  // **And the two clues of what this boot is, crossed** (0.190.68, the owner: *«remember that the esp32 has states at boot, so the
  // firmware will know whether it has woken up normally or from a deep sleep»*): the mark that the system left in the store before going down and the reason
  // that the chip carries in the reset register. **The mark rules when it is there** —the Paper cuts the current to sleep, so its
  // return is a textbook `power on` and the chip cannot tell it from a plugging in—, and **the chip rules when the mark has been lost**: an
  // NVS that did not take the write is not a new boot, because what is on the glass and on the disk is the person's run
  // (docs/50, docs/60, docs/75).
  const hal::ResetCause reset = platform.reset_cause();
  const bool the_mark_says_a_sleep = (nvs != nullptr) && coming_back_from_a_sleep(*nvs);
  const bool the_chip_says_a_sleep = (reset == hal::ResetCause::kDeepSleep);
  // **And the mark of a silent restart, which rules over everything the chip says** (0.200.70): a board that restarted itself because a
  // radio did not fit is a board whose run has to go on —the pages, their states and the app in front—, and the only thing that tells it
  // apart from a restart somebody asked for is this word. It is read before the `/rtc` mark because a silent restart also leaves that
  // one (it is a restart), and it is consumed here so the boot after it is a normal one (docs/30, docs/50).
  const bool the_mark_says_silence = (nvs != nullptr) && coming_back_in_silence(*nvs);
  if (the_mark_says_silence) {
    g_boot_kind = BootKind::kSilent;
  } else if (the_mark_says_a_sleep || the_chip_says_a_sleep) {
    g_boot_kind = BootKind::kSleep;
  } else if (the_rtc_remembers(rtc)) {
    g_boot_kind = BootKind::kRestart;
  } else {
    g_boot_kind = BootKind::kNew;
  }
  // **And when the two clues do not say the same thing, it is said** (0.190.68): a mark without a chip that comes from a sleep is the Paper doing its
  // work and has nothing to explain; a chip that comes from a sleep **without** a mark does, because it means that the write of the going down was not
  // there and that this boot has been saved by the hardware (docs/50, docs/60).
  if (the_chip_says_a_sleep && !the_mark_says_a_sleep) {
    log_printf(pal::kLogWarn, "BOOT",
               "the chip came back from a deep sleep and the mark of the sleep is not in the store: this boot is a return anyway");
  }
  // **And the mark is left for the next boot**, whichever this one is: a RAM that already has it means that the current did not
  // has gone, and an empty one that the stack has disconnected (docs/50, docs/70).
  leave_the_mark(rtc);
  // **The reason for the wake, said plainly and in one line** (0.190.19, the owner: *«Make it very clear at the DeepSleep wake what the reason is
  // wake»*): the board knows which of its doors opened —the clock chip, the chip's timer, the dial's key or the glass— and this is the line
  // that says it, with what it means: an alarm is nobody in front and the glass stays as it was; a person is the page coming back.
  // **And the board's word rules over the chip's** (0.191.5): `esp_sleep_get_wakeup_cause()` only knows how to say that it has been a line, and
  // on a board with three lines armed at once that answer is «a finger on the glass» whether it has been a finger or the BOOT or
  // the clock's alarm. The board does know, and this line is the one a person reads to understand why their
  // board has woken up (docs/50, docs/60).
  const hal::IPower::Door board_door = (g_power != nullptr) ? g_power->the_door_that_opened() : hal::IPower::Door::kUnknown;
  const char* by = "the power coming back";
  switch (board_door) {
    case hal::IPower::Door::kTimer:
      by = "the timer of the chip";
      break;
    case hal::IPower::Door::kClock:
      by = "the clock chip's alarm";
      break;
    case hal::IPower::Door::kKey:
      by = "the key of the board";
      break;
    case hal::IPower::Door::kGlass:
      by = "a finger on the glass";
      break;
    case hal::IPower::Door::kMore:
      by = "more than one line of the board";
      break;
    default:
      break;
  }
  if (board_door == hal::IPower::Door::kUnknown) {
    switch (woke) {
      case hal::WakeCause::kClock:
        by = "the clock chip";
        break;
      case hal::WakeCause::kTimer:
        by = "the timer of the chip";
        break;
      case hal::WakeCause::kTouch:
        by = "a finger on the glass";
        break;
      case hal::WakeCause::kOther:
        by = "the key of the dial";
        break;
      case hal::WakeCause::kConsole:
        by = "the console";
        break;
      default:
        break;
    }
  }
  switch (g_boot_kind) {
    case BootKind::kSleep:
      if (g_woke_by_an_alarm) {
        log_printf(pal::kLogInfo, "BOOT", "back from a deep sleep, woken by %s: an alarm, nobody in front, the glass is not touched",
                   by);
      } else {
        log_printf(pal::kLogInfo, "BOOT", "back from a deep sleep, woken by %s: a person, the page comes back", by);
      }
      break;
    case BootKind::kRestart:
      // **And with the reason the chip has put there, when it has one of its own** (0.190.68): a restart with the power on is a button, a
      // `reboot` or a fault, and the difference between a person and a panic is exactly what a person reading the log wants to know.
      // A chip that says the current has come back or that it comes from a sleep adds nothing —the first is a contradiction with the mark that
      // this same line already explains, and the second would be a return and not a restart—, so the line stays as it was (docs/60).
      if (reset == hal::ResetCause::kPowerOn || reset == hal::ResetCause::kDeepSleep) {
        log_printf(pal::kLogInfo, "BOOT", "the chip restarted and the power never went away");
      } else {
        log_printf(pal::kLogInfo, "BOOT", "the chip restarted and the power never went away: %s",
                   hal::reset_cause_word(reset));
      }
      break;
    default:
      log_printf(pal::kLogInfo, "BOOT", "a new run: the power came back");
      break;
  }
  return g_boot_kind;
}

bool the_chip_restarted() { return g_the_chip_restarted; }

void clear_the_restart() { g_the_chip_restarted = false; }

// **The settle before cutting the current** (0.189.18): the number is one and it starts at the two seconds the owner asked
// for. A test that cuts the supply sets it to zero and a board that one day wants another number changes it here.
uint32_t g_leaving_ms = kLeavingMs;

uint32_t leaving_ms() { return g_leaving_ms; }

void set_leaving_ms(uint32_t ms) { g_leaving_ms = ms; }

// **Everything that can be left half done, finished** (0.189.18): four devices and one rest, in the order that matters. The
// console first, because what a person reads is written line by line and the port has a buffer of its own; the volumes
// after, once each and however many doors of the VFS point at them (`/apps`, `/cfg`, `/fonts`, `/session` and `/nvs` are
// rows over the same two disks); the store of the board last, and then the margin (docs/70, docs/75).
Leaving settle_before_leaving(const char* why) {
  Leaving done;
  const char* reason = (why != nullptr && why[0] != '\0') ? why : "the board is going down";

  if (pal::IConsole* console = pal::system().console()) {
    console->flush();
    done.console = true;
  }

  // **A disk counts once even if five doors point at it**: `/apps`, `/cfg`, `/fonts`, `/session` and `/nvs` are
  // rows of the same table over two disks, and washing the same volume five times would be telling the card five times
  // to write what it has already written. `kVolumes` is what the VFS table can hold.
  const uint8_t kVolumes = 8;
  hal::IStorage* seen[kVolumes];
  for (uint32_t i = 0; i < vfs::mount_count() && done.volumes < kVolumes; ++i) {
    hal::IStorage* storage = nullptr;
    char rel[8];
    if (!vfs::resolve(vfs::mount_path(i), storage, rel, sizeof(rel)) || storage == nullptr) continue;
    bool already = false;
    for (uint8_t j = 0; j < done.volumes; ++j) {
      if (seen[j] == storage) already = true;
    }
    if (already) continue;
    seen[done.volumes] = storage;
    ++done.volumes;
    if (storage->flush()) ++done.volumes_ok;
  }

  if (hal::IKeyValue* store = hal::platform().nvs()) done.store = store->commit();

  // **And if the key store has not taken it, it is said** (0.190.109): the store keeps the settings in the RAM until this moment —that is what
  // saves the flash— and this is the one moment where a page that cannot be written means a setting that is lost. Before, the line said «they are
  // written» whatever happened (docs/70, docs/75). **And it is a mark** (0.190.114): it is the only line that says that the settings have reached the
  // flash, so it must not disappear because of a log level that talks about traces (docs/30, docs/70).
  log_markf("NVS", "the store %s", done.store ? "is written" : "did NOT take everything it had");
  log_printf(done.store ? pal::kLogInfo : pal::kLogWarn, "POWER",
             "%s: the console, %u of %u volume(s) and the store %s", reason,
             static_cast<unsigned>(done.volumes_ok), static_cast<unsigned>(done.volumes),
             done.store ? "are written" : "did NOT take everything it had");

  // **And the settle, which is what no call can do for the card**: the controller of a card writes its own buffer into the
  // flash some milliseconds after the last sector has arrived, and there is no call of the filesystem that waits for it
  // (docs/75).
  done.margin_ms = g_leaving_ms;
  if (done.margin_ms > 0) {
    log_printf(pal::kLogInfo, "POWER", "a margin of %u ms before the current goes (a card finishes writing after the last sector)",
               static_cast<unsigned>(done.margin_ms));
    // **And this while is not slept** (0.190.69): the margin is the last thing before the current goes and it must not depend on a
    // mechanism that is still being proven. On the night of 20/11, on the Paper, the nap that was tried there left the board with no
    // console and never managing to go down; what is gained is two seconds every many hours and what can be lost is the going down
    // sencera (docs/50, docs/75).
    pal::delay_us(static_cast<uint32_t>(done.margin_ms) * 1000U);
  }
  return done;
}

}  // namespace power
}  // namespace kernel
