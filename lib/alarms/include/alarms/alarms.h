// The alarm queue: one list, ordered from the nearest deadline to the furthest,
// and only its first element is ever armed on the hardware (docs/60).
//
// It lives outside the interpreter on purpose: an alarm outlives the VM that
// created it, and it has to be possible to fire one for an app that is not
// loaded. Nothing here knows about Lua, the console or the scheduler.
#ifndef LUNOK_ALARMS_ALARMS_H
#define LUNOK_ALARMS_ALARMS_H

#include <stddef.h>
#include <stdint.h>

namespace alarms {

// How many alarms fit at once. docs/60 says the number is `alarm.caps().max`
// until NVS is measured; the payload of each one is what has to fit there.
const uint32_t kMaxAlarms = 8;
const size_t kAppBytes = 32;
const size_t kPayloadBytes = 48;
const int64_t kDailyMs = 24 * 60 * 60 * 1000;
// **Two alarms at once are the same promise if they ask for the same instant to the second** (0.189.172): the tolerance of
// `find_same`, and it is a second because that is the step of a call and the width of what is being compared (docs/60).
const int64_t kSameShotMs = 1000;

// What an alarm carries besides its deadline. A whole JSON value is promised by
// docs/30; until there is an encoder, a string or a number is what fits, and
// anything else is refused where it is asked for.
enum class Payload : uint8_t { kNone = 0, kText = 1, kNumber = 2 };

struct Spec {
  const char* app = nullptr;    // whose alarm it is; copied
  int64_t on_mono_ms = 0;       // when it is due, on the monotonic clock
  int32_t repeat_ms = 0;        // 0 = once, kDailyMs = every day at that time
  bool raise_to_front = false;  // the app goes to the front when it fires
  bool persist = false;         // it has to survive a reboot (M3, NVS)
  // **A `tick` and not an alarm** (0.192.60, the owner: *«I would like the Stats app to get a call every minute, but only if
  // the board is awake. I do not want it to go to the RTC and wake the board. A periodic call, asked for by the app and that the
  // system calls whenever it is awake (leaving it out if it falls asleep, and coming back when it wakes)»*): **it never arms
  // the waking of the board**, so its time is only looked at by the turn of the loop, and if the board is asleep that tick is
  // lost —it does not count as a missed repetition and it is not recovered on waking— (docs/30, docs/60).
  bool awake_only = false;
  Payload payload_kind = Payload::kNone;
  const char* payload = nullptr;
};

struct Entry {
  uint32_t id = 0;
  char app[kAppBytes] = {0};
  int64_t on_mono_ms = 0;  // the occurrence that fires, not the next one
  int32_t repeat_ms = 0;
  bool raise_to_front = false;
  bool persist = false;
  // **A tick is not saved and arms nothing**: it lives as long as the board is on, and the app asks for it again when it opens (docs/60).
  bool awake_only = false;
  Payload payload_kind = Payload::kNone;
  char payload[kPayloadBytes] = {0};
  // Repetitions that were missed while the system was off. The alarm fires
  // once, however many days went by (docs/60).
  uint32_t missed = 0;
};

void reset();

uint32_t max();
uint32_t count();

// **The two questions of the bar** (0.189.57): is there an alarm that repeats —the alarm clock of every day— or one that
// sounds a single time —the timer somebody left? The queue is eight at most and the answer is one boolean, so the
// strip can ask it on every turn without walking the list (docs/50, docs/60).
//
// **And only the ones that sound count** (0.189.154): the queue also carries the background work of an app —`battery` puts there an
// alarm that repeats every ten minutes to take a sample— and a bell that lit up for it said there was an
// alarm set when there was none. Both answer `raise_to_front`: a person's alarm wants the screen, the background one
// no (docs/30, docs/60).
bool has_repeating();
bool has_once();
// The i-th alarm of the ordered list, or nullptr. The pointer is only valid
// until the next call that changes the list.
const Entry* at(uint32_t index);

// Adds an alarm and gives it an id; 0 when there is no room or the spec cannot
// be used (no app, no name, a name that does not fit).
uint32_t add(const Spec& spec);

// **The same promise, if it is already there** (0.189.172, the owner: *«the alarms of the apps multiply, make the system able to
// warn the app that it already has an alarm with this configuration»*): the id of the alarm of this app that is **the same
// configuration** as `spec`, or 0. `add` does not look at it: who asks for an alarm asks here first and the answer is what
// the app hears (docs/30, docs/60).
//
// The configuration is the payload, the period and the two flags. **An alarm that repeats has no time of its own** —it goes back to the
// queue at its next occurrence— and that is why its period and its payload are the whole configuration; a one-shot one
// is its own time, and it is compared **to the second**: two calls that ask for the same instant one second apart are the
// mateixa promesa i no dues.
uint32_t find_same(const Spec& spec);

// Only the owner of an alarm may cancel it: an app cannot reach into another.
bool cancel(const char* app, uint32_t id);

// The deadline of the first alarm, or -1 when the list is empty.
int64_t next_due_mono_ms();

// **The ticks of an app, all of them out** (0.192.63, the owner: *«do the ticks repeat in the queue? Only one tick per app. If an app
// asks for another one, the previous one is erased and the one they have just asked for is done»*): the queue of this system is one per app —a page has one
// clock and not a collection of them— and the door of `tick.every` calls this before it adds the new one, so asking twice for a
// minute and then for ten seconds leaves one tick and not two. Answers how many went, and **does not move the revision**: a tick is
// not written anywhere, so taking it out must not make the NVS write (docs/30, docs/60).
uint32_t remove_awake_only_of(const char* app);

// **The next one that can wake the board** (0.192.60): the deadline of the first alarm that is **not** a `tick`, or -1 when
// there is none. It is what the kernel arms on the hardware —a tick never does, so an app that asks for a call every
// minute does not turn the clock of the chip on even once— and it is the reason why `next_due_mono_ms` is not enough for `arm_nearest_alarm`
// (docs/30, docs/60).
int64_t next_wake_mono_ms();

// Takes the first alarm when its time has come. A repeating one goes back into
// the list at its next occurrence, and the copy in `out` says which occurrence
// fired and how many were missed. False when nothing is due.
bool take_due(int64_t now_mono_ms, Entry& out);

// Removes the alarm with that id, whoever owns it: for the window and for the
// list of missed alarms, which belong to the system.
bool remove_id(uint32_t id);

// **The alarms of an app, all of them** (0.189.157): the door an app's uninstall walks, because an alarm of an app that is gone
// is a board that wakes up for nothing (the queue shoots the nearest one at the clock chip). Returns how many went, so the
// line the log writes says a number instead of "some" (docs/30, docs/40, docs/60).
uint32_t remove_of(const char* app);

// A number that changes every time the list does. The kernel saves the
// persistent alarms when it moves, so nobody has to remember to save.
uint32_t revision();

// **An alarm said in the words of a person** (0.189.149): `#3 clock: in 600 s, at 14:32:10, repeats every 600 s,
// persist, raises the app, payload text 4 B`. It is the line the log writes when the queue changes —the owner: *«I want
// the system to show the list of alarms it has and which one is the nearest when an alarm is added or taken out»*— and it
// lives here and not in a caller because these are this struct's fields: a caller that rebuilt the line from `at()` would
// be a second reader of the same struct, and the day a field arrived the two would disagree (docs/60).
//
// It is **pure** like the rest of the file: the two clocks and the offset come as numbers, exactly as they do in `dump()`.
// `epoch_now_ms <= 0` is a board with no hour, and then the line has no `at`. Returns the characters written, or 0 when
// there is no such alarm or the text does not fit.
size_t describe(uint32_t index, int64_t mono_now_ms, int64_t epoch_now_ms, int32_t offset_minutes, char* buf,
                size_t cap);

// Writes the alarms that have `persist` as text, one per line, with the deadline
// as an epoch like every other time the system shows (docs/60). Returns the bytes
// written, 0 when there is nothing to keep (or when the epoch is not known, which
// is when a wall-clock deadline cannot be written down).
size_t dump(int64_t mono_now_ms, int64_t epoch_now_ms, char* buf, size_t cap);

// Replaces the list with what the text says. The monotonic clock restarts at
// every boot, so the lines carry epochs and they are turned back into deadlines
// here; an alarm that is already late stays late, and the next take_due() fires
// it with its late_ms (docs/60). False when the text cannot be used at all.
bool load(int64_t mono_now_ms, int64_t epoch_now_ms, const char* text);

}  // namespace alarms

#endif  // LUNOK_ALARMS_ALARMS_H
