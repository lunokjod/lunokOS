// The energy policy of the system: when the board sleeps, what it writes down
// before it goes, and what comes back when it wakes (docs/90, M6).
//
// The board knows how to stop the clocks (hal::IPower) and the kernel is the one
// that decides when that is allowed, what has to be said to the app first and what
// has to be read afterwards (docs/30).
#ifndef LUNOK_KERNEL_POWER_H
#define LUNOK_KERNEL_POWER_H

#include <stddef.h>
#include <stdint.h>

#include "hal/hal.h"
#include "kernel/splash.h"

namespace kernel {
namespace power {

// Remembers the board's power, reports what the last sleep cost and brings back
// the app that was in front when the board went down. Runs at boot.
//
// **`for_an_alarm` is the return that is for nobody** (0.189.182): the page of the session record **is not started** —the glass
// keeps the picture of the sleep and the record waits for the person— and `idle_sleep` takes the board back down at the first
// turn. What has come to do it is the alarm's hook, which has already run in the window (docs/60, docs/90).
void boot(hal::IPlatform& platform, bool for_an_alarm = false);

// True when this board has a power interface and can sleep at all.
bool available();

// True when the board can do this kind of sleep: a band that only knows a light
// sleep says so, and `power.caps()` repeats it (docs/30).
bool can_sleep(hal::SleepMode mode);

// Where it comes back from, in the board's own words ("timer, button").
const char* wakes();

// How far the last sleep was from the hour it was given, in a line a person can read:
// `+1234 ms (timer)`. False when nothing has been measured yet. It is kept in the
// key-value store because the console line is one boot older and gone by the time
// somebody wonders, and because this number is what decides whether the wake has to move
// to the board's clock chip (docs/50, docs/60, docs/90).
bool last_wake_report(char* out, size_t cap);

// The sleep itself, done now: it is what the shell command uses, when there is no
// app in the way. A **deep** sleep does not come back: the session is written, the
// app in front is closed with its goodbye hooks and the timer is set for
// `at_epoch_ms`; the board restarts and `boot()` brings the app back (docs/30,
// docs/90). A light sleep keeps everything and returns true.
bool sleep(hal::SleepMode mode, int64_t at_epoch_ms);

// The same, asked for while the system is turning (an app, or a window): closing
// the app and stopping the chip happen **between turns**, never inside a Lua call,
// because closing the interpreter from the inside is not a thing (docs/30).
bool request_sleep(hal::SleepMode mode, int64_t at_epoch_ms);

// **A person's way down** (0.189.25, the owner: *«Do the B … you add it to the system's drop-down panel between the button of
// poweroff i el de reboot»*): the same way down the idle policy takes —one preparation, one call to the board— with no hour asked,
// and the nearest alarm filling it in when there is one (0.190.15). The app in front is closed with its goodbye hooks and written
// down, because **a deep sleep is a reset**: `boot()` brings the app back with its page (docs/30, docs/50, docs/90).
// False is a board with nowhere to come back from —no hour and no key the chip can watch while it sleeps—; a board that can does
// not come back from here.
bool deep_sleep_with_the_keys();

// True when this board can do that sleep at all —a key, or an alarm and a clock to wake it—, asked **before** the way down spends
// its picture and its margin.
bool can_deep_sleep();
// **Whether this board can cut its own power** (0.191.9, the owner: *«poweroff doesn't work? it is plugged in and it stays with the poweroff button
// on, but I don't see the poweroff splash»*): the answer is the board's and not the system's —the Paper has a latch on its supply, the T5S3
// cannot cut itself with the cable in because the charger is what feeds it, and the ATOM and the Koala have no latch at all—. The question is asked
// **twice and for two things**: the system's card does not paint a key that can do nothing (the same rule as the moon and the cross),
// and `power_off` asks it **before** closing any app and before the first ink (docs/30, docs/50, docs/60).
bool can_power_off();

// **The back door of a board of keys** (0.189.25): whether a key pressed by a person wakes this chip. It is a capability
// of the board and not a question about the queue, which is why `can_deep_sleep` is the one that decides (docs/50, docs/60).
bool can_deep_sleep_with_the_keys();

// **The finger as the door of a deep sleep** (0.190.16): the switch that turns it on, which **every board keeps** —a board that cannot hear a
// finger accepts it and does nothing with it—, and the question of whether this board can (0.190.17). Off is the default and the cheap way
// down: the panel's rail is cut, and what this turns on is a third door that costs current (docs/50, docs/60).
//
// **The nap** (0.190.63, the owner: *«[X] Light sleep instead of wait. Apply lightSleep wherever you can»*): the system spends half its life
// waiting, and waiting awake is current that need not be spent. With the switch on, every wait long enough puts the chip to sleep with a
// light sleep —the RAM and the interpreter are there on return— which the RTC timer undoes, or a key, the finger or the console before its time.
// `nap(wait_ms)` is what the waiter calls: it always returns, and says whether it slept. **And how long a turn's wait may last is said by
// `nap_slice_ms()`**, forty milliseconds, which is what a finger does not notice: **the scale that grew up to a second is gone** (0.190.181),
// because since 0.190.178 the sleep is done by the chip's power management and what limits it is the turn's `wait` and its next
// temporitzador (docs/50, docs/60, docs/95).
bool nap_on();
bool set_nap_on(bool on);
bool can_nap();
bool nap(int32_t wait_ms);
int32_t nap_ms();
// **The latch, and the chip sleeps by itself** (0.190.178, the owner: *«let's enable idf's automatic lightsleep»*): `open_the_sleep` asks the same
// questions as `nap` —the switch, the finger, the loaned port, the console's silence and the board that does not know how— and, if they all say
// yes, it opens the board's doors and **lets power management put the chip to sleep while the turn waits on the queue**. It returns how many
// milliseconds may be waited (zero means that this time it does not sleep and the turn waits awake as always), and `close_the_sleep`
// closes them and notes in the log how long it lasted. `nap` is for the sleeps that are really asked for (`power nap`) (docs/50, docs/60).
int32_t open_the_sleep(int32_t wait_ms);
void close_the_sleep(int64_t waited_ms);
// **Una becaina demanada, per mirar-la** (0.190.71): one sleep of `ms` with no ladder and no switch, which is what `power nap` runs to
// say how long it lasted and what brought the chip back. That is how one knows whether a key or a finger wakes a light sleep on a board
// (docs/50, docs/95).
bool nap_now(int32_t ms);
// **How many milliseconds a finger may wait** (0.190.74): forty, which is what is not noticed even when the glass cannot give the chip back. It is what
// the kernel's turn waits while the board sleeps between rounds (docs/50, docs/95).
int32_t nap_slice_ms();

// **A finger on the glass** (0.190.87, the owner: *«In any case: while the finger touches the screen you must also disable
// LightSleep temporarily to avoid trouble with the reads until the finger lifts»*). While a person has the finger
// on the glass the board **takes no nap at all**: a light sleep stops the chip, the pulse of the touch line and the reading of the frame, and
// a read that has been lost with a finger on top is a tap that does not arrive or one that arrives twice. **It is an answer of the policy and not
// of the hardware**: it holds with the CPU scale on and off, and the finger takes it away when it lifts (docs/30, docs/50, docs/60).
void note_a_finger(bool down);
bool a_finger_is_down();

// **The ten seconds of silence of the port** (0.190.75): the quiet a board needs before it naps or before a hand that breaks a countdown
// is worth a line (docs/60).
int64_t console_in_use_ms();
#if defined(UNIT_TEST) || defined(PIO_UNIT_TESTING)
// And the same number moved by a test (0.190.77): a case that had to wait ten seconds would be a suite ten seconds slower for a
// nap that the case is not about (docs/60, docs/80).
void set_console_in_use_ms(int64_t ms);
#endif
void note_the_nap_end(bool something_happened);
// **How many naps the board has taken in this run** (0.192.31): the number only goes up, so a hand that keeps the one it saw last knows
// whether the board has slept since —which is the only question `touch` has to answer before it believes the contact it had— (docs/50,
// docs/95).
uint32_t naps_seen();
bool wake_on_touch();
bool set_wake_on_touch(bool on);
// **The console as the door of the nap** (0.190.147): the switch of the Battery tab is a setting of the system, so it goes down to the
// board from here like the glass's (docs/30, docs/50).
// **What the board knows of the last sleep** (0.190.151): printed at the boot and again whenever a person asks, because a deep sleep is a
// reset and the log of the arming goes with it (docs/50, docs/60).
void say_the_last_sleep();
bool wake_from_uart();
bool set_wake_from_uart(bool on);
bool can_wake_on_touch();

// **A frame that is not the picture of the sleep** (0.190.18). A wake for an alarm comes back with the picture of the way down on the glass and
// goes back down without painting it again —the glass already says it—; but an alarm that runs in a **window** paints the app's page, and
// a board that went down there would leave it for the person to find, over a run that is over. This is the word the window says when it
// ends, and `sleep` is what puts the picture back (docs/30, docs/60, docs/85).
void note_a_page_on_the_glass();

// Does the pending request, if there is one, and then applies the **idle policy**: on a
// board whose deep sleep is a real power off (a clock chip keeps the hour while the power
// is gone) and with an alarm pending, the board goes to sleep by itself until that alarm
// instead of staying awake waiting for it (`next_alarm_epoch_ms`, 0 when there is none).
// The kernel calls it in every turn, after the alarms and before the app's turn (docs/60).
void poll(int64_t next_alarm_epoch_ms);

// **Who moved the stillness counter** (0.190.77, the owner on 20/11: *«When does DeepSleep arrive? … you wipe the idle counter of the
// user when you go into light Sleep?»*). A countdown that starts again is the one thing that can keep a board awake for ever, so
// that every hand that moves it leaves its name and the log says it, and `power` can show it on the spot (docs/30, docs/60).
enum class Hand : uint8_t {
  kBoot = 0,    // a boot: the counter starts here
  kConsole = 1, // a byte at the console
  kKey = 2,     // a key of the dial
  kGlass = 3,   // a finger on the glass
  kPolicy = 4,  // the policy itself: after a sleep, or when the switch is turned back on
};

// A person did something (a byte arrived on the console, a key went down, a finger is on the glass): the board is being used
// and does not go to sleep yet. The kernel says it, and so does anything that turns the policy back on (docs/60).
void note_activity();
void note_activity(Hand hand);

// **The name of whoever moved the counter last** (0.190.77): the word of the log and of the `power` command, and the number that
// says how long ago. It is what turns «the board does not fall asleep» into «something moves the counter every half minute» (docs/30, docs/60).
const char* hand_name(Hand hand);
Hand last_hand();
int64_t last_hand_ms();

// **The state of the stillness in one line** (0.190.77): the one `power` writes and the one a test reads. It says how many seconds it has been
// since nobody touched the board, how many the policy wants, and who was the last hand —that is, what is needed to know whether the sleep will come and,
// if it does not, why (docs/30, docs/60).
bool idle_report(char* out, size_t cap);

// The idle policy is a switch a person can turn off while working at the prompt:
// `power idle off` keeps the board on the whole time (docs/30).
bool idle_sleep_allowed();
void set_idle_sleep_allowed(bool on);

// **How much silence the policy wants** (0.189.182): ten seconds without a byte on the console are what tells the board that
// nobody is using it. It is a number a case can move —one that had to wait the ten seconds would be a suite ten seconds slower
// for one line of a log— and it goes back to where it was (docs/60, docs/80).
// **How long since nobody touched the board** (0.190.9, the owner: *«the idle counter is the same one as for the one that triggers the
// device lock… Don't waste time and memory on several counters»*): **one single counter**, this house's, and it is read by the
// two things that wait for a hand: the deep sleep (this file) and the lock page (`lock::poll`, which no longer has one of
// its own). It is moved by the three things that are a person on the board —a console byte, a finger on the glass and a key of the dial— and one
// boot puts it to zero (docs/30, docs/60).
int64_t quiet_ms();

int64_t idle_quiet_ms();
void set_idle_quiet_ms(int64_t ms);

// "Do not sleep on your own while this is set." The idle policy reads it before it puts the
// board down, and an app that is doing something that must not be interrupted says it here
// (docs/30, docs/60).
bool keep_awake(bool on);
bool keeping_awake();

// The battery, when the board has a gauge. False is "this board cannot tell", and
// that is not "empty" (docs/75).
bool battery(int& mv, int& pct, bool& charging);
// **And what a charge indicator knows beyond that** (0.190.155): the current and the capacities, which a board with a divider on an
// ADC cannot say. `hal::IPower::kUnknown` in a field is «this part does not say» and never a zero (docs/30, docs/50).
bool battery_detail(hal::IPower::BatteryDetail& out);
// **I el carregador** (0.190.156): the cable, what kind it is, and what is going into the cell. False on a board whose battery is
// an ADC and nothing else (docs/30, docs/50).
bool charger_detail(hal::IPower::ChargerDetail& out);

// **Under this mark a board says it is over** (0.183.0): one number, in one place, so that the boot, the way down and the
// console cannot disagree about what "low" is. Five percent of a cell of this glass is minutes and not hours (docs/50).
constexpr uint8_t kLowBatteryPercent = 5;

// **The battery a board has left, said as a yes or a no**: true when it can be read, there is no cable in the slot and
// the charge is at or under the mark. The cell is the board's and the number is the gauge's, so both a board without one
// and a gauge that answers nothing say `false` —"nothing to say"— and never "empty" (docs/50).
bool battery_is_low(int& pct);

// **The picture of a moment that the battery decides** (0.183.0). The boot asks this before this module has been booted,
// so the reading comes in as an argument —`known` is whether the gauge answered at all—: a board that comes up with a
// cell under the mark says `lowbatt` instead of its logo, because the picture of the boot is the one moment where the
// person can still be told, and the chosen drawing is what a board with a battery comes up with.
splash::Kind boot_picture(const char* chosen, bool known, int pct, bool charging);

// **The picture of the way down**: `lowbatt` when the battery is what is over, `sleep` for a deep sleep and `poweroff`
// for a board that is being asked to stop. A light sleep paints nothing at all (docs/50).
splash::Kind going_down_picture(bool deep);

// The speed of the processor. It is the same decision as the sleep —energy— and it
// is taken here and not inside an app: the board says which steps it has, and a
// step it does not have is refused instead of rounded (docs/30, docs/50).
uint32_t cpu_mhz();
bool set_cpu_mhz(uint32_t mhz);

// **The resting speed is 160 and the working spells are windows** (0.179.38): the system works at the resting step
// and only a moment whose work is known to be heavy —the boot and the start of an app— asks for the top one, because a
// step that is never given back is a board burning its battery at two hundred and forty for nothing. A window is a
// number of milliseconds and the system is the one that sees it end (`poll`); a step a person asks for with `power cpu`
// is the one the system goes back to. **Every move is a line of the log** (docs/50, docs/60).
const uint32_t kIdleMhz = 80;
const uint32_t kRestingMhz = 160;
const uint32_t kBusyMhz = 240;
// **The seconds of a load** (0.179.38): an app reads its source, builds an interpreter and lays its first page out,
// and three seconds is what it takes on this board with room to spare.
const int32_t kStartBusyMs = 3000;
uint32_t resting_cpu_mhz();
// To a step now, and back to the resting one after `hold_ms` — `0` leaves no window and the caller steps it down.
void hold_cpu(uint32_t mhz, int32_t hold_ms, const char* why);
// The resting step now, and no window is owed any more.
void rest_cpu(const char* why);

// **What the work asks and what the wait asks** (0.190.26, the owner: *«If Automatic scaling is enabled: on loading an
// imatge, puja a 240; al carregar un epub, 240; al carregar una font, 240; al enviar dades al eink usa 80»*). Two doors and not one,
// because the two halves of a turn cost the opposite: `work_cpu` is a decode, a layout, the glyphs of a page —the chip has
// something to compute and the top step is what makes it shorter— and `wait_cpu` is a card, a wire, the ink of the panel —the chip
// has nothing to compute and the bottom step is what makes it cheaper—. **Both only rule with automatic scaling on**: a
// person who fixed a step fixed it on purpose, and a window that undoes it two hundred milliseconds later is the thing `power cpu`
// exists to stop (docs/50, docs/60).
//
// **And the «how much» of the work is no longer a spell** (0.190.175): the ceiling is taken with the chip's lock and left with the
// `wait_cpu` or the `rest_cpu` that comes after, and the chip counts those that hold it. A window was a kernel clock that had to
// expire well: big enough not to drop in the middle of a decode and small enough not to stay up for nothing (docs/50, docs/60).
void work_cpu(const char* why);
void wait_cpu(const char* why);

// ---- the load of the system, in three words (0.189.93, docs/60) ----
//
// **A load is not an instant number**: it is the share of a window of time that the kernel spent *working* and not
// waiting, and it is asked for to decide the speed of the processor —80, 160 or 240 MHz— and not to be printed for its own
// sake. **What counts as work is the turn minus the wait**: a board whose turns are all `queue.wait` is a board that is
// idle with its meter running, and its load is zero however many turns it took (the owner: *«can we know the load of the system
// en un moment concret?»*, docs/95).
//
// The three words are the three steps of that decision. **The boundaries keep a band of hysteresis** —five points— so a
// board that sits on one of them does not move its clock at every turn, which is the same reason a thermostat has one.
enum class Load : uint8_t { kLow = 0, kNormal = 1, kHigh = 2 };

// **The window of the load**, in milliseconds: the smallest span in which a turn of this system is more than noise. It is
// asked for by `load()` and it is not a promise to the caller —a call inside the window answers the last sample— (docs/50).
const uint32_t kLoadWindowMs = 250;

// The word, for a line of the console and for whoever reads it.
const char* load_name(Load load);

// The load of the window that ends now, or the one before it when the window has not run yet: it costs two reads of the
// meters and no clock of its own, so an app, the shell and the governor ask it as often as they like.
Load load();

// The number behind the word, in tenths of a percent: what a person wants to see beside it, and what the next step of the
// policy will be tuned against (docs/95).
uint32_t load_percent10();

// **The thresholds alone and pure**, which is what `load()` decides with, so a suite can hold them without a board: below
// twenty per cent is low, over sixty is high, and five points of band between the two (docs/50).
Load load_of(uint32_t percent10, Load current);

// **`trend_of` and `trend_step` are gone** (0.190.187): the governor stopped guessing the load of a minute from thirty samples
// —the functions were deleted from `power.cpp`— and their declarations stayed here until a suite that still called them made the
// link fail, so the `test_shell` tests had not run since then. What is left is what the chip cannot know and
// what the person says: `hold_cpu`, `work_cpu` and `wait_cpu` (docs/50, docs/60, docs/95).
// **The automatic policy, on by default** (0.189.94): the three words are the three steps —**low is 80, normal is 160
// and high is 240**— and the system moves between them by itself, on every turn, from `load()`. A window that somebody asked
// for (the boot, the start of an app, a paint) wins over it, because those are moments whose work is known in advance and a
// clock that moves in the middle of one is a clock that makes it slower. **`power cpu <mhz>` la para i diu com tornar-la a
// encendre** (`power auto on`): a person who fixed a step did it to measure something, and a policy that undoes it is a
// policy nobody can measure against (docs/50, docs/60).
bool cpu_auto();
void set_cpu_auto(bool on);

// **Whether this board scales the clock on its own** (0.190.227, the owner: *«Disable Dynamic Frequency Scaling for the M5 Atom Lite and the M5 Atom
// Matrix. Only for these two models. Let them always run at 240Mhz»*). The board answers it (`IPower::scales_the_clock`) and it is asked once at
// boot: with this false, the range is **a single value, 240**, the policy stays off for good in this run, and the switch of the
// page and `power auto` say so and do nothing. **The light sleep is not touched**: the chip keeps sleeping between turns (docs/50, docs/60).
bool scales_the_clock();

// **The speeds the policy may use** (0.189.107): a mask of the three steps —bit 0 is 80, bit 1 is 160 and
// bit 2 is 240— and **every step this module takes is clamped to it**, the ones the system asks for with a window and the
// one a person types too: a board whose owner said `cfg freq 240 off` must not go to 240 even for a paint, or the setting
// would be a suggestion (docs/50, docs/60). A mask of zero is read as the three, because a governor with no step is not a
// government; `allowed_step` is the one arithmetic that decides, and it goes to **the smallest allowed step that is not
// under what was asked**, or the biggest allowed one when nothing is above it.
void set_allowed_steps(uint8_t mask);
uint8_t allowed_steps();
uint32_t allowed_step(uint32_t want);

// The app that was in front when the board went to sleep comes back, with
// `app.args.restore` in its args (docs/30). Runs at boot; exposed so a test can do
// a reboot without one.
void restore_session();
// **The page in front, written down for the boot that follows** (0.200.70): what a deep sleep writes before it goes, and what a silent
// restart writes for the same reason —the RAM is about to be lost and the app has to come back with its file and its console—. It is not
// called `save_session` because a board's power object already answers to that name and the two in one call is an ambiguity (docs/30).
void remember_the_page();

// Forgets what a sleep left behind: what a person means by "do not come back
// here".
void forget_session();

// **Where this boot comes from** (0.189.180, the owner: *«Before touching the screen. one must know whether one comes from a deepsleep, a
// new boot or a reset. Depending on where one comes from, the start will be done one way or another»*): three kinds, and each one boots its
// own way. The chip cannot tell a power-on from a reset —both answer `ESP_SLEEP_WAKEUP_UNDEFINED`—, and what tells them apart is
// **the memory that only the current takes away**: the RTC RAM (`/rtc`) survives a reset and dies with the power. The
// deep sleep has its own mark in the store, which is the only one that says the run goes on (docs/50, docs/60, docs/70).
enum class BootKind : uint8_t {
  kNew = 0,  // the power came back: a run that starts
  kRestart,  // the chip restarted with the power on: the button, a panic, a `reboot`
  kSleep,    // it came back from a deep sleep: the run goes on
  // **A restart the system asked for itself** (0.200.70): a radio did not fit in the memory, so the board started again with its heap
  // empty and tries it once more. **The page and its `state` come back as from a sleep** —the run is not over, only the memory is— and the
  // splash is not painted, because what is on the glass is the page of a person with a sign of the system on top of it (docs/30, docs/50).
  kSilent,
};

// **Which of the two radios** (0.200.70): the only two things this system starts that cost tens of kilobytes at once, and the two the
// boot retries after a silent restart (docs/50, docs/75).
enum class Radio : uint8_t { kNone = 0, kBluetooth, kWifi };

// The radio that did not fit asked for the board to start again: said by the driver's own answer and taken by the next turn, because a
// restart is not made from inside the call of a page (docs/30, docs/50).
void ask_for_a_silent_restart(Radio which);
Radio a_silent_restart_is_due();
// The two words the restart leaves for the boot that follows: this was a silent one, and this is the radio it has to try again.
bool mark_the_silent_restart(Radio which);
Radio the_radio_we_want();

// What this boot is; `note_the_boot` decides it and the rest of the boot reads it.
BootKind boot_kind();

// **Whether what woke the board is an alarm and not a person** (0.189.182): the chip says what brought it back, and the two
// answers that are an alarm are its timer and the clock chip's quartz —a button, the console or the power are a person—. What
// answers is what `note_the_boot` read, which is the first thing of a boot that the platform has at hand (docs/50, docs/60).
bool woken_by_an_alarm();

// **The board has come for an alarm and nothing more** (0.189.182, the owner: *«a manager that lets it boot without changing anything on the
// screen, run the app with the alarm's data, wait for it to finish and go back to deepsleep»*): the boot of a return that was
// the chip's timer, with nothing in front after the alarms have been delivered. The glass is not touched —there is no page, no latch, no
// home—, the session record **is not consumed** (the person who comes later must find their page) and the loop goes back to
// dormir al primer torn (docs/60, docs/90).
bool came_back_for_an_alarm();

// The word the log and a person use: `new`, `restart` or `sleep`.
const char* boot_kind_word(BootKind kind);

// **It is decided once, before anything paints** (0.189.180): it reads the note of a deep sleep —and consumes it— and the
// mark of the RTC RAM —and leaves it for the next boot—, so the next boot will know whether the power went away. The
// answer goes to the log with its own word, which is the first thing a person reading a log wants to know
// (docs/50, docs/60, docs/75).
BootKind note_the_boot(hal::IPlatform& platform);

// **A deep sleep that has been a restart of the chip, and that the kernel has to start again** (0.190.68). On the board the call to
// `sleep` does not return: the chip restarts and what comes next is a whole boot —the sleep's mark, the clock and the saved session are
// read and the person's page comes back—. The emulator's model cannot restart the process, so what it does is say so:
// `sleep` sets the flag, the kernel's turn ends right here (nothing more runs in the name of a run that is gone) and **whoever carries
// the executable** —`main_host` in the emulator, the chip on the board— does the `kernel::boot` the chip would do by itself. `the_chip_restarted` does not
// erase anything: the flag is cleared by `kernel::boot`, which is where the new run begins (docs/50, docs/60, docs/85).
bool the_chip_restarted();
void clear_the_restart();

// **Everything that may be left half done, finished, and a rest before the power is cut** (0.189.18, the owner: *«Will it have given
// time to write it all to the SD?? everything shut down very fast. Flush all the devices that can be flushed before starting
// the shutdown process. And flush the sd, the flash, the nvs and the serial. And preferably give a couple of
// seconds of margin before starting the final shutdown or reboot process»*): the console, every volume the VFS has mounted and
// the store of the board are asked to write what they may be holding, and then the board **rests** —the margin is the
// part no call can do for it: the controller of a card copies its own buffer into the flash some milliseconds after the
// last sector arrived, and cutting the supply in the middle of that is how a card loses a folder— (docs/70, docs/75).
struct Leaving {
  bool console = false;    // the serial port drained what it had to send
  uint8_t volumes = 0;     // the volumes it asked, once each however many doors point at them
  uint8_t volumes_ok = 0;  // the ones that answered they are written
  bool store = false;      // the key-value store of the board
  uint32_t margin_ms = 0;  // the rest it gave the medium before allowing the current to go
};
Leaving settle_before_leaving(const char* why);

// **How long the cell has been going and what time it is, said before going down** (0.192.0, the owner: *«I want the system to put the battery charge in the log and
// the time before entering poweroff or DeepSleep, so if you wake up very fast we can know it. Also count the battery consumption while
// asleep/off.»*). Two halves of one same measure: the way down leaves a row in the store with the charge and the time, and **the boot that comes
// after reads it, compares it and says it** —how long the way down lasted and what it cost, in mV, in points and, on the boards that can count
// the current, in mAh and with the average mA—. It is the only way to know whether a board that looks asleep really is, and what the owner wants
// to see when a return is too fast (docs/50, docs/60, docs/95).
//
// **The row is saved with the rest of the settings and `settle_before_leaving` comments it**: a write after that point would stay in the RAM
// and the chip would take it away, so `note_the_load_before_the_way_down` must be called **before** the rest (docs/70).
enum class WayDown : uint8_t { kDeepSleep, kPowerOff };
void note_the_load_before_the_way_down(WayDown what);
void say_what_the_way_down_spent();

// The rest, in milliseconds: **two seconds**, which is the number the owner asked for and longer than any card of this
// board needs to finish writing. It is one settable number because a test that cuts the supply does not have to pay it and
// because a board that one day wants another number should not need to find it in a corner of this file (docs/75).
const uint32_t kLeavingMs = 2000;
uint32_t leaving_ms();
void set_leaving_ms(uint32_t ms);

}  // namespace power
}  // namespace kernel

#endif  // LUNOK_KERNEL_POWER_H
