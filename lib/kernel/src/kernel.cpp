#include "kernel/kernel.h"

#include <stdio.h>
#include <string.h>

#include "alarms/alarms.h"
#include "hal/civil.h"
#include "kernel/apps.h"
#include "kernel/bluetooth.h"
#include "kernel/button.h"
#include "kernel/cfg.h"
#include "kernel/crypto.h"
#include "kernel/fs_ops.h"
#include "kernel/a2dp.h"
#include "kernel/env.h"
#include "kernel/gps.h"
#include "kernel/notifications.h"
#include "kernel/launcher.h"
#include "kernel/accessibility.h"
#include "kernel/clipboard.h"
#include "kernel/microphone.h"
#include "kernel/hand.h"
#include "kernel/lora.h"
#include "kernel/imu.h"
#include "kernel/led.h"
#include "kernel/lock.h"
#include "kernel/log.h"
#include "kernel/meter.h"
#include "kernel/camera.h"
#include "kernel/mdns.h"
#include "kernel/net.h"
#include "kernel/web.h"
#include "kernel/orders.h"
#include "kernel/power.h"
#include "kernel/session.h"
#include "kernel/serial.h"
#include "kernel/shell.h"
#include "kernel/version.h"
#include "kernel/vfs.h"
// **The page, its reader and the faces, only where there is a glass to put them on** (0.179.9): these six headers are what
// pulls the whole display stack —and with it `epub`, `ttf` and `img`— into a build, and a board without a screen carries
// none of it (docs/50, docs/75).
#if LUNOK_GLASS
#include "kernel/bar.h"
#include "kernel/book.h"
#include "kernel/panel.h"
#include "kernel/panel_low.h"
#include "kernel/display.h"
#include "kernel/splash.h"
#include "kernel/touch.h"
#include "kernel/ui.h"
#endif
#include "luabind/luabind.h"
#include "pal/pal.h"

namespace kernel {
namespace {

// The three lines that connect the interpreter's meters to this module's table: a call into the system,
// a stretch of the interpreter running, and a block of the extra memory taken or given back.
void app_call_cost(uint32_t us) { meter::add(meter::kLuaCall, us); }
void app_run_cost(uint32_t us) { meter::add(meter::kLuaRun, us); }
void app_own_cost(uint32_t us) { meter::add(meter::kLuaOwn, us); }
uint64_t lua_calls_total() { return meter::us(meter::kLuaCall); }
void app_extra_cost(uint32_t us, bool allocated) {
  meter::add(allocated ? meter::kExtraAlloc : meter::kExtraRelease, us);
}

}  // namespace

namespace {

// How long the queue may block before the loop wakes up and looks around.
const int32_t kIdleTimeoutMs = 1000;

// With an app alive that waits for something without a deadline, the loop wakes
// up this often so the app gets its turn.
const int32_t kAppIdleMs = 20;

// **The cadence of a hand** (0.179.21): the keys and the glass are **polled in the turn** and neither of them pushes an
// event into the queue, so a wait longer than this one is a press that nobody reads until the wait ends. It was a real
// cliff and not a millisecond: the prompt waited a whole second, and an app awaiting a promise waited for **that
// promise's deadline** —`button.wait()` with its default of twenty seconds was a board that did not answer its own
// button for twenty seconds, and a `net.connect` of eight seconds was eight seconds of a page that does not feel the
// finger—. The number is the glass's own: the GT911 of the Paper scans the panel every **ten milliseconds** and keeps
// the frame of that scan until a read takes it, so a faster turn can only be told what the last read already said, and
// a slower one is a finger the board owes (docs/50, docs/95).
const int32_t kInputPeriodMs = 10;

// Longest command line the batch mode accepts.
const size_t kCommandBytes = 128;

// **A character and a half at 115200** (0.190.21): 126 symbols is the longest RX timeout the UART can count
// (~12 ms at 115200), and a line that has been high and still for that long has nothing of this boot
// left in it (docs/50).
const uint32_t kConsoleQuietMs = 12;

// How long the console is allowed to keep throwing bytes away before the system
// says anything. The board starts its UART before us and the first bytes after
// a reset are junk; without this the shell answers bytes nobody typed and prints
// a prompt for each newline it finds in the noise. **It is the ceiling now**
// (0.190.21): a quiet line is done at `kConsoleQuietMs`, and only a line that
// never stops talking spends the quarter of a second (docs/50).
const uint32_t kConsoleSettleMs = 250;

hal::IPlatform* g_platform = nullptr;
bool g_running = false;

// **The lock of the turn** (0.190.244): made by the boot with the queue's, so that a null lock is a system that never asked for one (docs/50).
pal::Lock g_turn_lock = nullptr;




namespace {
// **Whoever has the turn has the blackboard** (0.190.244): the guard is the turn's own promise to itself —it gives the lock back on every way out of
// `poll`, including the ones that end the turn early— and it costs nothing when the lock is null, which is the PC (docs/50, docs/85). It takes
// the lock by hand directly because it lives inside the anonymous one and a function from outside would be ambiguous there (docs/30).
struct TurnGuard {
  TurnGuard() { pal::take_lock(g_turn_lock); }
  ~TurnGuard() { pal::give_lock(g_turn_lock); }
};
}  // namespace

// **The session memory of an app, asked from the interpreter** (0.179.0): the kernel is the one that knows which app is
// running, so the key that arrives from Lua is paired with that id here and nowhere else —`"apps"` is one block for a
// launcher and another for the app after it (docs/30, docs/75).
bool session_acquire(const char* key, size_t bytes, size_t& got) {
  return session::open_session(luabind::app_id(), key, bytes, got);
}

// **The bytes of a block, with the name of the app set here** (0.190.174): the same rule as `acquire` —the key is the app's and
// the kernel is the one that knows which app is running— and the three doors the interpreter writes and reads a cache with,
// which is the only shape a block of the bank can have (docs/30, docs/50, docs/75).
uint32_t session_bytes_read(const char* key, uint32_t offset, char* out, uint32_t cap) {
  return session::read_at(luabind::app_id(), key, offset, out, cap);
}

uint32_t session_bytes_write(const char* key, uint32_t offset, const char* in, uint32_t bytes) {
  return session::write_at(luabind::app_id(), key, offset, in, bytes);
}

const uint8_t* session_direct(const char* key, size_t& size) {
  return session::direct(luabind::app_id(), key, size);
}

bool session_bytes_clear(const char* key) { return session::clear(luabind::app_id(), key); }

bool session_release(const char* key) { return session::release(luabind::app_id(), key); }

// **And a session of its own can really be thrown away** (0.189.16): the key arrives from Lua and the id of the app is the kernel's,
// here and nowhere else, so `sys.session_destroy('apps')` throws away the launcher's own `apps` and never another app's
// (docs/30, docs/75).
bool session_destroy(const char* key, uint32_t& blocks, uint32_t& files, size_t& bytes) {
  const session::Forgotten gone = session::forget(luabind::app_id(), key);
  blocks = gone.blocks;
  files = gone.files;
  bytes = gone.bytes;
  return true;
}

// **The serial port lent from Lua** (0.189.20): the id of the running app is put here —or `"the prompt"` when it is a person
// at the interpreter’s prompt, which is the same door and the same silence— so a wire never belongs to a name nobody can see
// (docs/30, docs/50).
const char* serial_owner() {
  const char* id = luabind::app_id();
  return (id != nullptr && id[0] != '\0') ? id : "the prompt";
}

bool serial_claim(const char* by) {
  (void)by;
  return serial::claim(serial_owner(), "an app asked for it");
}

bool serial_release(const char* by) {
  (void)by;
  return serial::release_owner(serial_owner(), "the app that had it let it go");
}

// **The relief of the allocator, with the app that is in front** (0.189.11): `pal` gives one function pointer and no room
// for a second argument, so the id of the running app is read here —the kernel is the only one that knows it— and the
// session module is told which cache is the one of the page a person is looking at. That is what lets the memory be given
// back in the order a person expects: the caches of the other apps first, and the cache of the app on the glass only when
// that was not enough (docs/30, docs/75).
#if LUNOK_GLASS
// **The bytes free are not the room**: a fragmented extra memory has megabytes free and no piece the size of
// the ask, so the relief that stops here leaves the ask to fail again. This is the path of a failure and not
// the drawing path, so the question is paid here and nowhere else —and it is asked to the allocator, which is
// the only one that can answer it on a board: the walk of the largest piece holds the heap's lock with the
// interrupts masked and the T5S3 Pro's interrupt watchdog does not survive it (docs/75, docs/95).
bool there_is_room_for(size_t asked) {
  const pal::MemoryLeft extra = pal::memory_left(true, false);
  if (extra.counted) return extra.free_bytes >= asked && pal::memory_can_give(true, asked);
  const pal::MemoryLeft home = pal::memory_left(false, false);
  return !home.counted || (home.free_bytes >= asked && pal::memory_can_give(false, asked));
}
#endif

void relieve_memory(void* keep, size_t asked) {
#if LUNOK_GLASS
  // **The kernel's own image and pack caches go before any session memory**: they are read from the disk
  // again and the session of the app in front is what the person is looking at (docs/75).
  ui::release_memory_caches();
  if (there_is_room_for(asked)) return;
#endif
  session::relieve(luabind::app_id(), keep, asked);
}

void settle_console() {
  pal::IConsole* console = pal::system().console();
  if (console == nullptr) return;

  const int64_t started = pal::system().millis();
  // **The line says when it has gone quiet** (0.190.21): the board's UART counts the edges of its RX pin, so the
  // quarter of a second that used to be spent throwing away noise is now the ceiling of a line that never
  // goes quiet; a quiet line is done in about one character time (docs/50, docs/95).
  const bool quiet = console->wait_quiet(kConsoleQuietMs, kConsoleSettleMs);
  // The reader task of the PAL leaves one event per look at the line; they are no-ops and the old wait
  // drained them. Leaving them would fill the queue the alarms use before the first turn runs.
  pal::Event ev;
  while (pal::system().queue()->pop(ev, 0)) {
  }
  log_printf(pal::kLogDebug, "SYS", "console %s after %lld ms", quiet ? "quiet" : "at the ceiling",
             static_cast<long long>(pal::system().millis() - started));
}

void out(const char* text) {
  pal::IConsole* console = pal::system().console();
  if (console != nullptr) console->write(text, strlen(text));
}

void print_banner() {
  out("\r\nlunokOS ");
  out(kVersion);
  out("  ");
  out(g_platform->id());
  // On the PC both are true: the name is the board the emulator was told to be, and the
  // word says the hardware under it is a fake (docs/85).
  if (g_platform->emulator()) out(" (emulator)");
  // **And nothing under it**: the banner says what this is and stops. The old "type 'help' and Enter."
  // is NOT to be put back (the owner, twice: *«IT IS THE SECOND TIME I DELETE THIS LINE»*); the
  // prompt and the session say what to do, and a hint here is one more line in a log that scrolls.
  out("\r\n");
}

void count_caps(uint32_t& present, uint32_t& total) {
  const hal::Caps& caps = g_platform->caps();
  total = hal::cap_count();
  present = 0;
  for (uint32_t i = 0; i < total; ++i) {
    if (caps.has(static_cast<hal::Capability>(hal::cap_bit(i)))) ++present;
  }
}

// The clock the alarms are measured with. The monotonic one never jumps, which
// is what a deadline needs; the wall clock is only for what a person reads.
int64_t clock_mono() {
  hal::IClock* clock = (g_platform != nullptr) ? g_platform->clock() : nullptr;
  // **The monotonic count is also a read of the RTC chip** on this board, and the button, the light and
  // the radio ask for it several times a turn: it is a device call like any other (docs/30, docs/50).
  meter::Scope scope(meter::kClockMono);
  if (clock != nullptr) return clock->monotonic_ms();
  return pal::system().millis();
}

int64_t g_armed_at = -1;  // what the hardware was last asked to wake us at

// The alarms that have `persist` live in the NVS between boots. The queue writes
// itself as text with an epoch per line, because the monotonic clock starts again
// at every boot and means nothing tomorrow (docs/60).
const char kAlarmNs[] = "alarms";
const char kAlarmKey[] = "queue";
const size_t kAlarmBlobBytes = 768;
uint32_t g_saved_revision = 0;
// True when the NVS holds an alarms key. Until something is written there is
// nothing to erase, and erasing a key that does not exist is a write to the flash
// for nothing (docs/70 and docs/75).
bool g_alarms_stored = false;

int64_t clock_epoch() {
  hal::IClock* clock = (g_platform != nullptr) ? g_platform->clock() : nullptr;
  // **The hour is a chip on a bus**, and the bar asks for it on every turn: it is a call and it is
  // counted like any other (docs/30, docs/50).
  meter::Scope scope(meter::kClockNow);
  return (clock != nullptr) ? clock->epoch_ms() : 0;
}

// Written when the queue changed and never otherwise: the revision counter is
// what says it changed, so nobody has to remember to save.
void save_alarms() {
  if (g_platform == nullptr) return;
  hal::IKeyValue* nvs = g_platform->nvs();
  if (nvs == nullptr) return;
  g_saved_revision = alarms::revision();

  char blob[kAlarmBlobBytes];
  const size_t len = alarms::dump(clock_mono(), clock_epoch(), blob, sizeof(blob));
  if (len == 0) {
    // Nothing worth keeping: forget the key, but only if it is there.
    if (g_alarms_stored) {
      nvs->erase(kAlarmNs, kAlarmKey);
      g_alarms_stored = false;
    }
    return;
  }
  if (!nvs->set(kAlarmNs, kAlarmKey, blob, len)) {
    log_printf(pal::kLogWarn, "ALARM", "cannot write the queue to nvs");
    return;
  }
  g_alarms_stored = true;
}

// Only the nearest alarm is ever armed, and only when the nearest one changed:
// that is what makes dozens of alarms cost one wake (docs/60).
// **Where the alarm went, and why** (0.189.149, the owner: *«when an alarm is set I also want to see it and to which
// device it is sent or with which method (whether it is an internal counter or an RTC...)»*). A board keeps one deadline and it keeps it
// in one place: the chip of the clock when there is one behind the power circuit, the SoC's timer when there is not, and
// **the turn of the loop** when the board cannot wake itself at all —which is the answer that was never written down and it
// is the one that matters, because such an alarm only fires while somebody is watching the board— (docs/50, docs/60).
const char* keeper_word(const char* keeper) {
  if (keeper == nullptr) return "nothing";
  if (strcmp(keeper, "chip") == 0) return "the clock chip";
  if (strcmp(keeper, "timer") == 0) return "the RTC timer of the SoC";
  return "nothing";
}

// The wall clock of an epoch, in the hour this system shows everywhere, or an empty text when there is no hour yet.
void hour_text(int64_t epoch_ms, char* out, size_t cap) {
  out[0] = '\0';
  if (epoch_ms <= 0 || cap == 0) return;
  int year = 1970;
  int month = 1;
  int day = 1;
  int hour = 0;
  int minute = 0;
  int second = 0;
  hal::epoch_ms_to_civil(epoch_ms + static_cast<int64_t>(cfg::offset_minutes()) * 60000, year, month, day, hour, minute,
                         second);
  snprintf(out, cap, "%02d:%02d:%02d on %d-%02d-%02d", hour, minute, second, year, month, day);
}

void arm_nearest_alarm() {
  if (g_platform == nullptr) return;
  hal::IClock* clock = g_platform->clock();
  if (clock == nullptr) return;

  // **The one that can wake the board, not the one that is due first** (0.192.60): a `tick` is the app's own clock and it never arms the
  // wake —that is the whole point of it, the owner: *«I do not want it to go to the RTC and wake the board»*—, so the queue can hold
  // a time and have nothing to arm. What the tick does do is shorten the turn of the loop (docs/30, docs/50, docs/60).
  const int64_t next_mono = alarms::next_wake_mono_ms();
  if (next_mono == g_armed_at) return;
  // **Arming a wake is a write to the RTC**, the chip that has to keep counting with the board asleep
  // (docs/30, docs/50).
  meter::Scope scope(meter::kClockWake);
  g_armed_at = next_mono;
  uint32_t id = 0;
  for (uint32_t i = 0; i < alarms::count(); ++i) {
    const alarms::Entry* entry = alarms::at(i);
    if (entry != nullptr && !entry->awake_only) {
      id = entry->id;
      break;
    }
  }
  if (!clock->can_wake()) {
    // No timer and no chip that can bring the board back: the deadline is only seen between turns.
    if (next_mono < 0) return;
    log_printf(pal::kLogWarn, "ALARM",
               "#%u is kept by the turn of the loop: this board cannot wake itself, so it fires only while it is on",
               static_cast<unsigned>(id));
    return;
  }
  if (next_mono < 0) {
    clock->disarm_wake();
    log_printf(pal::kLogInfo, "ALARM", "no alarm is pending: the wake is disarmed");
    return;
  }
  const int64_t left = next_mono - clock->monotonic_ms();
  const int64_t at_epoch = clock->epoch_ms() + left;
  if (!clock->arm_wake(at_epoch)) {
    log_printf(pal::kLogWarn, "CLOCK", "#%u: cannot arm the wake for %lld", static_cast<unsigned>(id),
               static_cast<long long>(at_epoch));
    return;
  }
  // **An hour that is real and not one of 1970** (0.189.149): a board whose epoch nobody has set still counts its own monotonic
  // clock —the alarm is real— but the hour it would print is the first of January of 1970, which is a number a person would
  // read as a date. Without an hour the line says only what is left (docs/30, docs/60).
  char when[64] = {0};
  if (clock->epoch_ms() > 0) {
    char at[48];
    hour_text(at_epoch, at, sizeof(at));
    snprintf(when, sizeof(when), " for %s", at);
  }
  log_printf(pal::kLogInfo, "ALARM", "#%u armed on %s%s (%lld s from now)", static_cast<unsigned>(id),
             keeper_word(clock->wake_keeper()), when, static_cast<long long>((left + 999) / 1000));
}

// An alarm that is due is delivered here, between two turns of the app, so the
// app's coroutine is always suspended when its on_alarm runs.
// **The whole queue, with the nearest one in front** (0.189.149): the same list the door of an app writes when it adds or
// cancels one, so a board that comes back from the nvs says what it came back with —the formatter is the library's and this
// only puts it on the console, which is the one thing the alarm queue does not do for itself (docs/60).
void note_the_queue(const char* why) {
  const uint32_t count = alarms::count();
  if (count == 0) {
    log_printf(pal::kLogInfo, "ALARM", "%s: the queue is empty", why);
    return;
  }
  const int64_t mono_now = clock_mono();
  const int64_t epoch_now = clock_epoch();
  const int32_t offset = cfg::offset_minutes();
  const alarms::Entry* first = alarms::at(0);
  log_printf(pal::kLogInfo, "ALARM", "%s: %u of %u, the nearest is #%u (%s) in %lld s", why,
             static_cast<unsigned>(count), static_cast<unsigned>(alarms::max()),
             static_cast<unsigned>(first->id), first->app,
             static_cast<long long>((first->on_mono_ms - mono_now + 999) / 1000));
  for (uint32_t i = 0; i < count; ++i) {
    char line[160];
    if (alarms::describe(i, mono_now, epoch_now, offset, line, sizeof(line)) == 0) continue;
    log_printf(pal::kLogInfo, "ALARM", "  %s", line);
  }
}

#if LUNOK_GLASS
// **Whether this glass is washed whole at every boot** (0.192.10): the board says it with a capability —its panel keeps the ghost
// of what was there— and the boot reads it once (docs/50). **And they only exist with a glass** (1.0.0): on a board without a panel the
// wash means nothing, and what they did was fill the compiler's log with two "defined and not used" warnings (docs/30, docs/50).
bool the_board_washes_at_boot() {
  return g_platform != nullptr && g_platform->caps().has(hal::kCapWashAtBoot);
}

// **And whether the paper of this boot is already clean** (0.192.10): true when the wash of the board went well, so the page that
// comes —the person's or the one an alarm raises— must not pay for a whole `gc16` again. A wash that failed leaves it false and
// whatever comes pays for it itself (docs/30, docs/50, docs/60).
bool g_the_paper_is_clean = false;
bool the_paper_is_clean() { return g_the_paper_is_clean; }
#endif  // LUNOK_GLASS

void deliver_alarms() {
  if (g_platform == nullptr) return;
  alarms::Entry entry;
  int64_t now = clock_mono();
  // **The page in front is parked for the window and comes back when the windows are done** (0.189.175, the owner: *«the whole point of
  // the alarms is to tell the apps when it is time»*). With a single interpreter, an app that is not in front cannot be woken if there
  // is another one alive, and the board of this system always has a page on the glass (the launcher of `cfg home`): the log of
  // the owner of 18/11 said `no window (app gone or no on_alarm)` every ten minutes, so the `battery` and the `meteo` took no
  // background sample at all. The page is closed the way a `raise` closes it —goodbyes and session to disk— and comes back with `restore`
  // when the last window has closed, so the person finds it as they left it (docs/30, docs/60, docs/75).
  //
  // **One page and not a heap**: it is parked once and the alarms that fall due in the same turn share the park. A `raise`
  // that comes in between keeps the glass and the parked page does not come back, which is what it asked for (docs/60).
  char parked[40];
  parked[0] = '\0';
  // **And the file the page was opened with** (0.200.45, the owner: *«when an app is called by an alarm the epub reader goes back to the
  // shelf»*): a page that was opened with a file —the reader with its book, the editor with its draft— comes back **with the same
  // file**, and what opens it again is this line and not the app: the sleep session already keeps it (`power::save_session`) and this
  // path did not, so the app came back without a path and started from its first page (docs/30, docs/60).
  char parked_path[128];
  parked_path[0] = '\0';
  // **And whether it had the console** (0.200.45): the window that opens is detached —it writes to nobody's prompt—, and if what
  // was inherited was the window's link, the page would go back to the background and the log would say `goes to the background (user choice)`
  // of a choice nobody made. The link travels with the park, like the console of the chain (docs/30, docs/60).
  bool parked_detached = false;
  // **And whether the glass moved while the window was there** (0.200.54): the window of an alarm paints nothing —its view is
  // the one of the page that stepped aside, and its hook only does its work—, so the usual case is a glass that has not moved
  // and a page that can come back **without painting anything** (the owner: *«the epub should not show anything and the user would
  // not notice anything»*). It is read with the count of the passes of the page, which does not count the ones of the bar: the title of
  // the window on the strip is not a reason to paint the page below it again (docs/30, docs/50, docs/60).
  bool painted = false;
  // **Who parked it**: the page comes back the same, but the log line has to say whether a tick or an alarm did it (docs/30).
  const char* parked_tag = "ALARM";
  while (alarms::take_due(now, entry)) {
    // **A tick and an alarm are not the same thing in the log** (0.192.60): the same queue carries both, so the line
    // has to say which of the two came up (docs/30, docs/60).
    const char* tag = entry.awake_only ? "TICK" : "ALARM";
    // A light says an alarm went off even when the app's answer is a line on a console
    // nobody is looking at. It runs for its own cycles and then the light goes back to
    // what it was saying (docs/30). **A tick lights nothing**: it is not a notice for anybody.
    if (!entry.awake_only) led::note(led::Trigger::kAlarm);
    const int64_t late = now - entry.on_mono_ms;
    const bool owner_running =
        luabind::running() && (strcmp(luabind::app_id(), entry.app) == 0);
    // **And that it went off is always said** (0.189.149): a delivered alarm used to leave no line at all when the app was in front
    // and had its hook —the commonest case—, so the log was silent precisely about the case that works and only spoke
    // of the three that fail. The line says whose it is, how late it arrives, whether it repeats and how many turns were missed, and with
    // how much queue the system is left with afterwards (docs/30, docs/60).
    log_printf(pal::kLogInfo, tag, "#%u fired for %s, %lld ms late%s%s, %u left in the queue",
               static_cast<unsigned>(entry.id), entry.app, static_cast<long long>(late),
               (entry.repeat_ms > 0) ? ", repeating" : "", (entry.missed > 0) ? " (missed)" : "",
               static_cast<unsigned>(alarms::count()));
    if (owner_running && !luabind::call_alarm(entry, late)) {
      log_printf(pal::kLogWarn, tag, "%u for %s: the app has no %s",
                 static_cast<unsigned>(entry.id), entry.app, entry.awake_only ? "on_tick" : "on_alarm");
    } else if (!owner_running && entry.raise_to_front) {
      // raise: the app of the alarm takes the foreground, and whatever was in
      // front of it is closed first (docs/60). **And it is told what went off**: the entry goes with the start, so the app's
      // `on_alarm` runs with the payload and the `meta` the window would have given it (0.190.7, docs/30, docs/60).
      log_printf(pal::kLogInfo, "ALARM", "%u raises %s", static_cast<unsigned>(entry.id),
                 entry.app);
      // **And the paper is cleaned whole BEFORE the page starts** (0.192.9, the owner: *«on waking from DeepSleep you have to do a splash hide
      // (that does a full clean of the paper) before going on and starting the app»*): this is the one boot path where a page comes without
      // the glass having been washed by `kernel::boot` —the return was an alarm, and an alarm with nobody in front must not touch a pixel
      // (0.190.19)— and what is on the glass is the drawing of sleep. The wash was inside the startup of the app (`run_app`), so the
      // page started with the sleep image under it and the log did not say who cleaned it; now it goes here, which is the moment before
      // starting it and the first in which it is known that a page is coming (docs/30, docs/50, docs/60).
#if LUNOK_GLASS
      // **And a page that brings its own picture does not pay for two** (0.192.9): the picture of a manifest washes the whole glass itself, a
      // few lines later and inside `run_app`, so doing it here would be a whole `gc16` to cover it again straight away. In this
      // case the glass stays asleep and the picture wakes it, which is the usual path (docs/30, docs/40).
      apps::Entry who;
      const bool brings_a_picture = apps::read(entry.app, who) && who.splash[0] != '\0';
      if (display::the_glass_is_asleep() && !brings_a_picture && the_paper_is_clean()) {
        // **The paper is already clean**: the board washed it at boot and here the glass only has to be woken so the page falls into it
        // (0.192.10). A second `gc16` would be spilled ink (docs/30, docs/50).
        display::set_the_glass_asleep(false);
      } else if (!brings_a_picture && display::the_glass_is_asleep()) {
        display::set_the_glass_asleep(false);
        if (splash::hide()) {
          log_printf(pal::kLogInfo, "UI", "the alarm brings a page: splash hide, the whole paper, before it starts");
        } else {
          log_printf(pal::kLogWarn, "UI", "the alarm brings a page and the splash hide did not take: %s",
                     splash::last_error());
          ui::owe_the_page();
        }
      }
#endif
      shell::AStart raised;
      raised.id = entry.app;
      raised.alarm = &entry;
      raised.late_ms = late;
      shell::start_a_page(raised);
      // **And what had been parked does not come back**: the glass belongs to the app that came up (docs/60).
      parked[0] = '\0';
    } else if (!owner_running && entry.missed > 0) {
      // **A run of missed samples opens no page** (0.190.62, the owner: *«I see that when coming out of sleep by hand the
      // two apps go by as if they had late alarms… DeepSleep is supposed to be watching for rtc interrupts, physical
      // buttons, and optionally touch»*). A repeating alarm that lost **whole** periods is the housekeeping of an app —a
      // sample of the battery, one of the weather— and `take_due` has already put it back at its next occurrence, so what
      // is left is a window: closing the person's page, loading the app, reading the sensor and opening it again, for a
      // sample worth the same in ten minutes. **The board was quiet and what it has to do is catch up
      // in silence**; the app takes the sample anyway the next time it opens (both do it when the page starts), and the
      // log says how many turns were missed. **A person's alarm is not this**: it carries `raise`, and one that was missed
      // is shown even if the board has been stopped for days (docs/30, docs/60).
      log_printf(pal::kLogInfo, "ALARM",
                 "#%u for %s was missed %u time(s) while the board was down: it is re-armed and no page is opened",
                 static_cast<unsigned>(entry.id), entry.app, static_cast<unsigned>(entry.missed));
    } else if (!owner_running) {
      // **Nobody has the app loaded: a window is opened for it, and the page in front steps aside and comes back** (0.192.70, the owner, when the
      // tick was being lost with the page closed: *«an app is called, the way it is done with alarms.»*). It is the same road an
      // alarm without `raise` takes —the page steps aside, the app is loaded, the hook runs and the page comes back as the person
      // left it—, and that is why the tick and the alarm are named with their own tag and not with a single one (docs/30, docs/60).
      if (parked[0] == '\0' && shell::app_running()) {
        snprintf(parked, sizeof(parked), "%s", shell::app_id());
        // **The file is copied now and not later**: `close_app` goes away with the interpreter, and what is left of the page is this
        // word (docs/30, docs/60).
        snprintf(parked_path, sizeof(parked_path), "%s", luabind::app_path());
        parked_detached = shell::app_detached();
        parked_tag = tag;
        // **And the name of the page is not lost by stepping aside** (0.200.71): this is the one door of `close_app` that does not end an app —
        // the page comes back when the window is over, on top of the drawing it left—, so the strip goes on saying whose
        // the glass is while the window lasts (docs/30, docs/60).
        shell::close_app(/*say=*/false, /*the_page_comes_back=*/true);
        log_printf(pal::kLogInfo, tag, "the page of %s steps aside for the window", parked);
      }
      // **And the page, counted as the kernel knows how to count it** (0.200.54): the number of the glass's passes is a door
      // of `ui`, and `ui` is a library that the five boards with no panel do not build at all —so the measurement is
      // the band's and the answer on those is the honest one: a window on a board with no glass paints nothing and
      // the page below it is untouched (docs/30, docs/50).
#if LUNOK_GLASS
      const uint32_t paints_before = ui::page_paints();
#endif
      if (shell::run_window(entry.app, entry, late)) {
        log_printf(pal::kLogInfo, tag, "%u delivered to %s in a window (%lld ms late)",
                   static_cast<unsigned>(entry.id), entry.app,
                   static_cast<long long>(late));
      }
#if LUNOK_GLASS
      if (ui::page_paints() != paints_before) painted = true;
#endif
    }
    now = clock_mono();
  }
  // **And the page comes back as the person left it**: the app is started the way a wake starts it, with `restore`, so it
  // reads the `state` it parked a moment ago and its page is the one that was on the glass (docs/30, docs/60).
  if (parked[0] != '\0' && !shell::app_running()) {
    shell::AStart back;
    back.id = parked;
    // **And the file it had open**, which is what makes a book be the same book again and not the shelf (0.200.45).
    back.path = (parked_path[0] != '\0') ? parked_path : nullptr;
    back.come_back = true;
    // **And the glass is still its own when nobody painted on it** (0.200.54): the page comes back to the drawing it left, and
    // what the app does with that is the app's —the reader presents nothing and the person never sees `Opening book`— (docs/30,
    // docs/60).
    //
    // **And a glass that had gone to sleep has nobody's drawing on it** (0.200.59): a window that a background alarm opens does not touch the
    // glass, so the counter does not move and the page seemed able to come back in silence — but what is on the glass is not the
    // page, it is the last thing painted on it before it went to sleep, and `shell::run_app` will wake it with a `splash::hide()` that
    // **washes the whole panel**. With `quiet` the app composes the page and does not present it, and what was left was a blank glass until
    // the person touched it. What rules is what the glass shows and not the counter: if it has slept, the page has to be painted (docs/30,
    // docs/50, docs/60).
#if LUNOK_GLASS
    const bool the_glass_still_has_it = !painted && !display::the_glass_is_asleep();
#else
    // A board with no panel has no drawing to come back to, and a window on it paints nothing: the honest answer is the same one the
    // count gives (docs/50).
    const bool the_glass_still_has_it = !painted;
#endif
    back.quiet = the_glass_still_has_it;
    back.wire = parked_detached ? shell::Wire::kDetached : shell::Wire::kAttached;
    if (shell::start_a_page(back)) {
      log_printf(pal::kLogInfo, parked_tag, "the page of %s is back%s%s%s", parked,
                 (parked_path[0] != '\0') ? " on " : "", (parked_path[0] != '\0') ? parked_path : "",
                 the_glass_still_has_it ? ", and the glass is still its own" : "");
    } else {
      log_printf(pal::kLogWarn, parked_tag, "the page of %s did not come back", parked);
    }
  }
}

// **And the change of the list of apps, which only the app that `cfg home` names hears** (0.189.23): `repo install` and `apps
// remove` leave the change at the door (`apps::note_a_change`) and it is delivered here, between two turns, like an alarm —the coroutine
// of the app is always suspended when the hook runs—. If the app on the glass is not the registered launcher, the change is
// dropped and nothing is lost: the next start of the page asks the door for the list again and sees it whole
// (docs/30, docs/40).
void deliver_the_apps_change() {
  if (g_platform == nullptr) return;
  uint32_t generation = 0;
  bool installed = true;
  while (apps::take_the_change(generation, installed)) {
    const char* home = cfg::home_app();
    const bool the_launcher = luabind::running() && home != nullptr && home[0] != '\0' &&
                              strcmp(luabind::app_id(), home) == 0;
    if (!the_launcher) continue;
    const char* what = installed ? "install" : "remove";
    if (!luabind::call_apps_event(what, generation)) {
      log_printf(pal::kLogWarn, "APPS", "the list changed (%s) and %s has no on_event", what, luabind::app_id());
    } else {
      log_printf(pal::kLogInfo, "APPS", "%s hears the change (%s), generation %u", luabind::app_id(), what,
                 static_cast<unsigned>(generation));
    }
  }
}

// **Where the time of the interpreter's instructions is spent**: the band's own wait, which on the PC
// is a sleep and on the board is never asked for, because a board's instruction already takes the time
// it takes (docs/85).
void spend_the_cpu(uint32_t us) { pal::delay_us(us); }

// **What one instruction costs on the band being run**: asked once per block of instructions, and zero on
// a board, where the time is the real one (docs/85).
uint32_t instruction_ns() {
  return (g_platform != nullptr) ? g_platform->simulated_instruction_ns() : 0;
}

void dispatch(const pal::Event& ev) {
  switch (ev.type) {
    case pal::kEventSystem:
      if (ev.a == 1) g_running = false;
      break;
    case pal::kEventConsoleRx:
      // Nothing to do here: the console is drained by the caller.
      break;
    case pal::kEventTimer:
      break;
    // **The line of the glass has only woken the turn** (0.190.119): the frame is read by `touch::poll` below, which asks the chip every turn
    // it hears a line; the event carries nothing and has nothing to do (docs/50).
    case pal::kEventTouch:
      break;
    default:
      log_printf(pal::kLogDebug, "SYS", "unhandled event type %u", static_cast<unsigned>(ev.type));
      break;
  }
}

}  // namespace

// **What is left of the stack at each pass of the boot** (0.190.290, the owner: *«put the lines in, they are informative»*). `stack_free` is the
// *high-water mark* of FreeRTOS —the minimum left free in this task since it started—, so a number per pass says
// **which** of the passes digs the kilobytes that a Paper and a T5S3 do not share, and it costs one log line each
// (docs/75). A board without FreeRTOS answers a negative and nothing is written: the number of the PC is the PC's (docs/85).
namespace {

void say_the_stack(const char* when) {
  const int32_t left = pal::system().stack_free();
  if (left <= 0) return;
  // **`log_bootf` and not `log_printf`** (0.190.292): the mirror of the log is closed on a serial wire since 0.190.185, so these
  // four lines did not reach the board that asked for them; they are from a moment that happens once and they stay on the wire (docs/30, docs/75).
  log_bootf(pal::kLogInfo, "STACK", "%s: %d B of the task's stack left", when, static_cast<int>(left));
}

}  // namespace

void boot(hal::IPlatform& platform) {
  // **The power of the board, before anything else** (0.189.24, the owner: *«does poweroff leave the board dumb? I cannot
  // start it without plugging it into a usb?!»*): a board whose supply is held by a pin —the Paper, with the SY7088— gives up
  // about a second after the key, and this boot spends it in the console, the mounts and the splash of the glass. It was
  // asked for inside `caps()`, which comes after the splash, so on the battery the board switched itself off half way
  // through its own boot; the maker's own `M5EPD::begin()` enables the main power as its very first instruction (docs/50).
  // The board already did it in its own entry point, and doing it twice costs a call on a pin that is already high.
  platform.hold_the_power();
  // **The clock of the meters starts with the boot**, so the uptime of `stats` covers the boot too and
  // the doors can never add up to more than the life of the system (docs/30).
  (void)meter::uptime_ms();
  // **How long the system takes to come up**: from here to the prompt, which is the number a person
  // feels every time the board is switched on (docs/30, docs/95).
  meter::Scope boot_time(meter::kBoot);
  g_platform = &platform;
  log_set_platform(&platform);
  g_running = true;
  // **The new run starts clean** (0.190.68): a deep sleep that has been a start of the chip leaves the flag set so that the turn before
  // it stops, and this line is what brings it down again —if not, the next turn would read it and the kernel would start itself again for
  // ever— (docs/60, docs/85).
  power::clear_the_restart();
  // **And the restart request too, when the board can serve it** (0.192.7): on the board `reboot()` never comes back and this is
  // nothing; on a host that keeps the process, the restart is this very `boot` and the flag it asked for goes down here, next to the
  // one of the chip (docs/60, docs/85).
  pal::system().the_restart_is_done();
  log_init();
  // **The first measurement of the stack, here and not in `main_idf`** (0.190.291): the number that was asked for before the kernel —the one of the PAL
  // and of everything the IDF did on the way in— is this one, said by the system's own log. **It cannot go through `ESP_LOGI`**: the Paper keeps
  // the IDF at WARN on purpose (0.190.167, the drivers' `I (39632) gpio: …` would fall in the middle of the log a person reads), so
  // an IDF line never reaches that board and the two sides could not be compared (docs/50, docs/75).
  say_the_stack("the kernel starts");
  // **A call from an app into the system is counted from the first line an app runs**: the interpreter
  // asks for the clock and for a way to add, and knows nothing else about the kernel (docs/30).
  luabind::set_meter_ops(
      luabind::MeterOps{&meter::now_us, &app_call_cost, &app_run_cost, &app_extra_cost,
                        &lua_calls_total, &app_own_cost, &instruction_ns, &spend_the_cpu});
  // The settle is for the board: the UART bridge leaves a run of bytes behind
  // when the port opens. On the PC there is no such noise, and the bytes that do
  // arrive (a pipe, a script, a hand on the keyboard) are for the person.
  if (!platform.emulator()) settle_console();
  print_banner();

  // The filesystem is mandatory: it is where the apps live. If it does not mount,
  // the system still boots, says so in the log, and the prompt is what is left.
  vfs::init(platform);
  // **What the door of the apps presents is the system's to say** (0.88.20): a folder of the flash or of the card that
  // carries no `manifest.json` is not an app, and from here it is not listed, not run and not walked by anyone looking for
  // a handler. The door is the one entry point of the apps —the `run`, the listing and the files of an app all go through
  // it— so a folder the system does not present is a folder nothing reaches (docs/40, docs/70).
  vfs::set_apps_presenter(&apps::is_an_app);
  // **And the faces of the app that runs are in `/fonts`** (0.174.1): the door joins three places and the third is the
  // app's own `apps/<id>/fonts`, which is the one the hook answers (docs/30, docs/70).
  vfs::set_fonts_app(&luabind::app_id);

  // `/cfg` is not a disk but a door, and this says which unit is behind it: the card when
  // there is one, the flash otherwise, or whatever the person asked for (docs/70). It
  // goes right after the mounts because it is one, and before any app can write a setting.
  // The count is said after both, so the log and `mounts` cannot disagree.
  cfg::boot(platform);
  log_printf(pal::kLogInfo, "VFS", "%u mounts", static_cast<unsigned>(vfs::mount_count()));

  // **Where this boot comes from, decided before anything paints** (0.189.180, the owner: *«Before touching the screen. it has to be known
  // whether it comes from a deepsleep, a new boot or a restart. Depending on where it comes from the boot is done one way or another»*): the
  // power, a restart of a chip that never lost it, or a deep sleep that goes on. The answer is said in the log with its own
  // word and the rest of the boot reads it —the `state` of the pages, the card of the start and whatever comes— instead
  // of each one undoing the path on its own (docs/50, docs/60, docs/75).
  const power::BootKind booted = power::note_the_boot(platform);

  // **A wake for an alarm does not touch the glass** (0.190.19, the owner: *«On waking from DeepSleep, if it is an alarm you must not touch the
  // screen at all … the process is done and we go back to deepsleep without disturbing or spending the screen»*): the glass keeps the image the sleep
  // left on it, and this switch is what makes every paint of this run stay in memory instead of going to the panel —the bar of the boot,
  // the page of a window, whatever—. **The app that asks for the glass wakes it** (`shell::run_app`), which is the half the owner wants:
  // an alarm that only works in the background does not change a single pixel of the screen (docs/30, docs/50, docs/60).
  // **And it is switched off explicitly too**, because what decides is this boot and not the one of the test before (docs/80): the switch is the
  // state of a run and a run that is not a wake for an alarm leaves it where a glass is: awake (docs/30, docs/50).
#if LUNOK_GLASS
  // **And a silent restart does not touch the glass either** (0.200.70): the "Please wait" sign of `reboot_silently` is on the paper and the page
  // that comes back is what takes it away —the same pass that `splash::hide` owes it—, so this run paints nothing on the panel until
  // a page asks for it (docs/30, docs/50).
  display::set_the_glass_asleep((booted == power::BootKind::kSleep && power::woken_by_an_alarm()) ||
                                booted == power::BootKind::kSilent);
#endif

  // **The shape of each page starts from zero at every real boot** (0.189.167, the owner: *«the session state of all the
  // apps has to be erased when the system starts»*), **and not when the board comes back from a deep sleep** (0.189.176, the same owner:
  // *«When coming back from a deep sleep you must not erase the session state»*). The `state` block is the shape of the page a person
  // left, and a board that starts starts at the beginning: a tab, a page of a list and a ring of yesterday are a view of a run
  // that is over —and of an app that may not even have that shape any more—. But a deep sleep is **not** the end of a run: the
  // board goes down with the page of a person and comes back to it, so what was on the disk is exactly what
  // `restore_session` has to find (docs/30, docs/45, docs/60, docs/75).
  // **And a silent restart does not erase the shape of the pages either** (0.200.70, the owner: *«Remember that the session of the app must not
  // be erased when restarting in this case»*): the board started again so the radio could have the memory, not so the person lost the page
  // they had, so the three keys of the session and the `state` of each app stay where they were (docs/30, docs/60).
  if (booted == power::BootKind::kSleep || booted == power::BootKind::kSilent) {
    log_printf(pal::kLogInfo, "MEMORY", "the pages come back with the board: the 'state' of the apps stays");
  } else {
    // **And with the words of the boot and not those of the command**: `say` is false because a line of "0 file(s)" at every
    // boot is a log that cannot be read, and it is only said when there was something to forget (docs/30).
    const session::Forgotten old_shapes = session::forget_key("state", /*say=*/false);
    if (old_shapes.files > 0 || old_shapes.blocks > 0) {
      log_printf(pal::kLogInfo, "MEMORY", "the pages start from the beginning: %u file(s) of 'state' forgotten",
                 static_cast<unsigned>(old_shapes.files));
    }
  }

  // **The panel and the logo, as early as this system can put them there** (0.115.0): the filesystem is mounted
  // (the picture is a file) and the settings have been read (the picture is the one the person chose), and
  // everything that comes after this —the alarms that survived the power cut, the radio, the sensors, the bar—
  // runs while the glass is already saying lunokOS. It is the same call the command `splash boot` makes, and a
  // board without a glass answers `no glass` and goes on with the log, which is the only place that sentence can
  // go (docs/30, docs/50).
  // **A board with no glass skips the page whole** (0.179.9): the panel, the picture of the boot and the wash the first
  // page owes are one thing, and a board without a screen has neither the code nor the settings that name a drawing
  // (`LUNOK_GLASS`, docs/50, docs/75). What follows —the alarms, the radio, the sensors— is the same on both.
#if LUNOK_GLASS
  // **What the panel will need, said before asking it for it** (0.191.1): the conversion table of epdiy is **a block of 64 KiB of
  // internal memory** and `heap_caps_malloc` cannot make it if the largest left is smaller —and then epdiy calls `abort()` without
  // saying anything else—. This line is the number that says whether it fits, and it goes through `log_bootf` because it is from a moment that happens once
  // (docs/50, docs/75).
  {
    const pal::HeapInfo memory = pal::system().heap();
    if (memory.valid) {
      log_bootf(pal::kLogInfo, "MEMORY", "before the panel: %u B free of internal memory, the biggest block is %u B",
                static_cast<unsigned>(memory.free_bytes), static_cast<unsigned>(memory.largest_free_bytes));
    }
  }
  display::boot(platform);
  // **The turn the person chose, before the first ink** (0.190.281, the owner: *«Add a command»*): the driver is turned
  // here and not when the page of the day is made, because everything that comes after —the image of the boot, the bar and the first
  // page— is born with the shape the person chose. A glass that wants none says so and stays as it came; and the image
  // of the boot, which is a 540 × 960 plan, is refused with its reason on a landscape page, which is what this house does with
  // a plan of another size (docs/30, docs/50).
  if (display::rotation() != cfg::rotation() && !display::set_rotation(cfg::rotation())) {
    log_printf(pal::kLogWarn, "UI", "this glass cannot be turned to %u degrees: it stays as the panel came",
               static_cast<unsigned>(cfg::rotation()));
  }
  // **And there are glasses that are washed whole at boot** (0.192.10, the owner: *«May this model ALWAYS at boot clean the screen with
  // splash hide (which cleans as much as it can)»*): the board that says `kCapWashAtBoot` keeps a ghost of what it was showing —the ED047TC1 of the
  // T5S3 does— and what is on the glass when a person switches the board on belongs to nobody: neither the drawing of a sleep, nor the page of a run that
  // is over. The wash is **a single pass and it is the first**, before the card of the battery, the one of the boot and any page, and it is
  // a `gc16` of the whole glass (`splash::hide`) — the most this panel knows how to clean (docs/30, docs/50).
  //
  // **And a wake for an alarm is NOT washed** (0.192.37, the owner: *«when it starts from deep sleep for an alarm and goes back to sleep ... the screen
  // stays white because I told you to clean on coming back from deepSleep... Do it only in the case of a wake by the user»*): the
  // wash of the board is a pass of the whole glass and **it erases the image the sleep left on it**, and since an alarm that does not ask for
  // the foreground paints nothing there again, what was left was a **white** panel until somebody switched the board on —which is exactly what
  // the rule of the alarm exists to avoid (0.190.19). So the board washes its paper when **there is somebody** (a key, the
  // button, the touch panel if it is enabled, a restart) and when **a page comes to the front** —the latter is paid by `shell::run_app` with the same
  // `splash::hide`—, and a wake that only works in the background does not touch a single pixel (docs/30, docs/50, docs/60).
  const bool the_board_cleans_the_paper = the_board_washes_at_boot() && !display::the_glass_is_asleep();
  g_the_paper_is_clean = false;
  if (the_board_cleans_the_paper) {
    if (splash::hide()) {
      g_the_paper_is_clean = true;
      log_printf(pal::kLogInfo, "UI", "this board cleans the whole paper and there is somebody in front: splash hide, gc16 of the glass");
    } else {
      log_printf(pal::kLogWarn, "UI",
                 "this board cleans the whole paper at the boot and the splash hide did not take: %s",
                 splash::last_error());
      ui::owe_the_page();
    }
  }
  // **The battery decides the picture of the boot** (0.183.0): the gauge is asked here and not by `power::boot`, which has
  // not run yet —it is after the shell— because this is the one page a person sees before anything else can tell them, and
  // a board with a cell under the mark has to say it before it says its name. `power::boot_picture` is the rule and this is
  // the reading (docs/50).
  int boot_mv = 0;
  int boot_pct = 0;
  bool boot_charging = false;
  hal::IPower* gauge = platform.power();
  const bool battery_known = gauge != nullptr && gauge->battery(boot_mv, boot_pct, boot_charging);
  const splash::Kind boot_moment =
      power::boot_picture(cfg::boot_splash(), battery_known, boot_pct, boot_charging);
  if (boot_moment == splash::kLowBattery) {
    log_printf(pal::kLogWarn, "POWER", "the battery is at %d %% and there is no cable: the picture says so",
               boot_pct);
  }
  // **And the board that comes back from a sleep does not show its card again** (0.189.180): the glass has the image of the sleep and what comes
  // next is the person's page —the way back is known by `restore_session`—; one card too many is two flashes for
  // nothing. The page that arrives does owe the wash, because what is on the glass is another thing. A low battery is
  // the exception: it is something the person has to know and not a courtesy card (docs/30, docs/50, docs/60).
  // **And a glass that must not be touched gets no image** (0.190.19): a wake for an alarm runs with the panel exactly as the sleep left it,
  // so neither the card of the boot nor the one of the low battery is painted there —the low battery is said in the log and the person's page
  // will find it when it is there— (docs/30, docs/50, docs/60).
  const bool show_it =
      ((booted != power::BootKind::kSleep) || (boot_moment == splash::kLowBattery)) && !display::the_glass_is_asleep();
  if (!show_it) {
    // **And the return from a sleep cleans the whole glass, deep down** (0.191.8, the owner: *«on coming back from deepsleep you have to clean the screen deep down»*).
    // The drawing of the sleep has not gone through anybody's page: the page that arrives paints its damage and leaves the old ink in all the
    // holes —and in the two strips of the system, which belong to no app—. What erases it is a `gc16` of the **glass** and not of the view, so
    // it is paid here, before any page draws, and afterwards the page owes nothing (docs/30, docs/50).
    //
    // **And it is not paid when the glass sleeps**: a wake for an alarm does not touch a single pixel on purpose (0.190.19) and what is on the glass is
    // the image the sleep left on it; when the person is there, the page that arrives does clean.
    // **And it is a `splash hide` and it is the first thing the glass does** (0.192.9, the owner: *«on waking from DeepSleep you have to do a splash hide (that
    // does a full clean of the paper) before going on and starting the app»*): the pass happens here —before the alarms, before the shell,
    // before `power::boot` brings the page of the person back— and it is the same door every other clean of this house uses, `gc16` of
    // the whole glass. `splash::wash()` and `splash::hide()` are one function since 0.192.1; the name said here is the one the owner
    // asked for, so a log and a mouth say the same thing (docs/30, docs/50).
    if (the_board_cleans_the_paper) {
      // **It is already clean**: the board did its `gc16` a few lines above, and paying for a second one for the same page would be spilled
      // ink (0.192.10). What is left to do here is to paint nothing else (docs/30, docs/50).
    } else if (booted == power::BootKind::kSleep && !display::the_glass_is_asleep()) {
      if (splash::hide()) {
        log_printf(pal::kLogInfo, "UI", "back from a sleep: splash hide, the whole paper, before the page comes back");
      } else {
        log_printf(pal::kLogWarn, "UI", "back from a sleep and the splash hide did not take: %s",
                   splash::last_error());
        ui::owe_the_page();
      }
    } else {
      // **And it is said why the glass is not touched** (0.192.3): a wake for an alarm paints not a single pixel on purpose, and without this line the
      // log of a return that has not cleaned yet and the one of a return that will never clean are the same text. What cleans is the first page
      // that needs the glass (`shell::run_app` does the `splash hide` before drawing anything on it) (docs/30, docs/60).
      if (booted == power::BootKind::kSilent) {
        // **The sign of the restart is still there** (0.200.70): the `Please wait` that the turn before painted in the middle of the glass stays until
        // the person's page comes back, and it is the page that takes it away with the `gc16` it already owes (`shell::run_app`) (docs/30, docs/50).
        log_printf(pal::kLogInfo, "UI",
                   "this run is the silent restart of a radio that did not fit: the paper keeps its sign until the page comes back");
      } else {
        log_printf(pal::kLogInfo, "UI",
                   "the glass stays asleep: this run came back for an alarm, and the first page that needs it washes it whole");
      }
      ui::owe_the_page();
    }
  } else if (!splash::show(boot_moment)) {
    // **A boot with no picture also cleans the whole glass** (0.191.10, the owner: *«and is the screen cleaned well when the system starts or
    // wakes?»*): the picture is the pass that washes the whole panel —`splash::show` asks for a `gc16` of all of it—, so a
    // board without `/res/splash` (or with the picture of a moment that is not there) only cleaned **the view**, and the two strips of the system
    // —the forty-eight rows of the top and the twenty of the bottom— kept the ink of the previous run, which is what is seen as a
    // shadow on the clock and on the bottom line (docs/30, docs/50).
    log_printf(pal::kLogDebug, "SPLASH", "no boot picture: %s", splash::last_error());
    if (splash::wash()) {
      log_printf(pal::kLogInfo, "UI", "no picture for this boot: the glass is washed whole with gc16");
    } else {
      log_printf(pal::kLogWarn, "UI", "no picture for this boot and the wash did not take: %s", splash::last_error());
      ui::owe_the_page();
    }
  } else {
    // **The first page of the system washes the picture away** (0.179.5): the splash paints the panel whole and none of its
    // ink passed through the page, so the page that covers it is owed whole and clean —which was the `gc16` every launcher
    // asked for at the top of its first page, said once here where the system is the one who knows what is on the glass—
    // (docs/30, docs/50).
    ui::owe_the_page();
  }
#endif  // LUNOK_GLASS

  // **And the radio, with the glass already done** (0.191.1, the owner: *«abort() was called … could not allocate LUT»*): the conversion table of the
  // panel is **a block of 64 KiB of internal memory** and NimBLE leaves thirty in a handful of pieces; with the radio up the largest block
  // left does not reach sixty-four and epdiy calls `abort()` at boot. What switches the radio on is `cfg::start_the_radio`
  // and this is its place: after the panel and after the picture of the start, and before any app can want it (docs/50, docs/75).
  cfg::start_the_radio();

  // The alarms that survived the power cut come back before anything else can
  // look at the queue.
  alarms_restore();

  // From here an app may read files: the interpreter gets the VFS through these
  // four operations and never depends on it (docs/70).
  install_fs_ops();
  // **And the hour of the person beside the disk** (0.125.0): an app that reads a clock reads a date and an hour, and
  // which hour is the person's is a setting of the system (docs/30, docs/60).
  install_time_ops();
  // **And the settings, read by an app** (0.189.13): a page that has to obey a switch —the launcher and `sort apps by
  // usage`— reads what `cfg` prints, and the prompt is the only door that writes one (docs/30, docs/40).
  install_settings_ops();
  // **And the table of counters, for a page** (0.189.108): `sys.stats()` is how the panel of the settings says what a turn
  // of the interpreter costs on this board instead of guessing it, and the numbers are the ones `stats` prints (docs/30, docs/75).
  luabind::set_stats_ops(luabind::StatsOps{&meter::stats_count, &meter::stats_name, &meter::stats_read,
                                          &meter::stats_read_full});
  // **The door of the apps, for a launcher** (0.153.0): `apps.list` and `app.run` are the two calls a launcher is made
  // of, and they are the door's and not a second reader of the manifests (docs/30, docs/40).
  apps::install_apps_ops();
  // **And the shell is a thing an app can ask for** (0.159.0): `sys.shell()` gives it a session of the system's own
  // shell with the three pipes of one, so the prompt is not the only way in and an app can run a command and read
  // what it said. The table is handed over here because `luabind` never includes the kernel (docs/20, docs/30).
  shell::install_shell_ops();
  // **And the memory of a session** (0.179.0): `sys.session(key, bytes)` is a block the kernel keeps for the app that asks
  // —the key is the app's and not the system's— until the board goes off, and **it is the first thing the allocator gives
  // up when a block does not fit**, because it is the only memory of the system that can be made again (docs/30, docs/75).
  // The relief is one function pointer and the block is freed from inside the allocator that refused (docs/75).
  pal::set_memory_relief(&relieve_memory);
  luabind::SessionOps session_ops = {};
  session_ops.acquire = &session_acquire;
  session_ops.release = &session_release;
  session_ops.destroy = &session_destroy;
  session_ops.generation = &session::generation;
  session_ops.read = &session_bytes_read;
  session_ops.write = &session_bytes_write;
  session_ops.clear = &session_bytes_clear;
  session_ops.direct = &session_direct;
  luabind::set_session_ops(session_ops);
  // **And the serial port, which an app can ask for itself** (0.189.20): `serial.claim()`, `serial.release()` and
  // `serial.claimed()` from Lua, with the name of the app set here (docs/30, docs/50).
  luabind::SerialOps serial_ops = {};
  serial_ops.claim = &serial_claim;
  serial_ops.release = &serial_release;
  serial_ops.claimed = &serial::claimed;
  luabind::set_serial_ops(serial_ops);
  // **And the arithmetic of a secret** (0.190.258): `crypto.random`, `crypto.key`, `crypto.seal` and `crypto.open`, which is what the app
  // `password` asks the system for and the only thing it asks for. It is pure software —the entropy is brought by the PAL— so all the
  // boards have it, and that is why it is installed here and not inside an `#if` (docs/30, docs/45).
  crypto::boot();
  net::boot(platform);
  // **The camera, the web service and the advertisement** (1.1.0): three doors that only exist on the board that has them, and that are installed
  // always so an app can ask before mounting anything (docs/30, docs/47).
  camera::boot();
  web::boot();
  mdns::boot();
  // **And the path of the keys of the air** (0.190.188): the radio hands the eight bytes of a HID report to this system, and from here they
  // are the same bytes as the wire's —`shell::feed`—, so the prompt and the apps do not have to know where they come from. It is installed always and not
  // when somebody attaches to it: an installed pointer costs nothing and the path is already there the day the keyboard calls (docs/30, docs/50).
  bt::set_the_host_sink();
  // **And the radio that did not fit, tried again here** (0.200.70, the owner: *«May the wanted radio be tried to start again. If it is not
  // possible report that it cannot be brought up.»*): a board that started again so a radio could have the memory tries the same one now,
  // with the heap of a boot that has not opened any page yet— and it says what happened. **It is said in the log and that is it**
  // (the owner: «nomes_log»): the paper owes the person's page and not a notice, and the log comes out of the port on all the boards, with a glass or
  // without (docs/30, docs/50, docs/75).
  if (booted == power::BootKind::kSilent) {
    const power::Radio wanted = power::the_radio_we_want();
    if (wanted == power::Radio::kNone) {
      log_printf(pal::kLogWarn, "POWER", "the silent restart came back and the radio it wanted is not written down: nothing to try");
    } else {
      const char* which = (wanted == power::Radio::kBluetooth) ? "bluetooth" : "wifi";
      // **And the switch says again what the person asked for**: `set_bt_on`/`set_wifi_on` are the same ones as the card of the settings,
      // so what is restored is not only the radio but also what the page has to show afterwards. Its answer is not looked at:
      // what it says is whether the switch has been left on, and that is exactly what the radio has just answered (docs/30, docs/50).
      if (wanted == power::Radio::kBluetooth) {
        (void)cfg::set_bt_on(true);
      } else {
        (void)cfg::set_wifi_on(true);
      }
      // **And the Bluetooth of this board can be the sound source** (0.200.75): the switch that has just been said again turns on the radio that
      // this build has, so what is looked at is the same question `cfg::set_bt_on` asks and not the keyboard service, which on
      // this board is not there (docs/30, docs/50).
      const bool the_source = a2dp::is_the_bluetooth_radio();
      bool up = (wanted == power::Radio::kBluetooth) ? bt::is_on() : net::radio_is_on();
      if (wanted == power::Radio::kBluetooth && the_source) up = a2dp::is_on();
      if (up) {
        log_printf(pal::kLogInfo, "POWER",
                   "the silent restart paid off: the %s radio is up with the memory of a run that has no page yet", which);
      } else {
        // **And the why, which are two very different things** (0.200.72): a board without room and a radio that does not answer said the
        // same sentence here, and the owner asked to be told which one it was. The driver is the only one that knows, and the kernel asks it
        // after the attempt (docs/50, docs/75).
        bool short_of_memory = (wanted == power::Radio::kBluetooth) ? bt::last_refusal_was_memory()
                                                                    : net::last_refusal_was_memory();
        if (wanted == power::Radio::kBluetooth && the_source) short_of_memory = a2dp::last_refusal_was_memory();
        log_printf(pal::kLogWarn, "POWER",
                   "the %s radio cannot come up on this board even after starting again%s", which,
                   short_of_memory ? ": it does not fit in the memory"
                                   : ", and the memory was not the reason: the radio did not answer");
      }
    }
  }
  // **The apps are not looked at here on purpose**: `/apps` is walked when a command asks for it
  // (`apps`, `ls`, `run`), so the boot does not depend on how many apps the disk carries (docs/10, docs/40).

  uint32_t present = 0;
  uint32_t total = 0;
  count_caps(present, total);
  log_printf(pal::kLogInfo, "BOOT", "board=%s caps=%u/%u", platform.id(),
             static_cast<unsigned>(present), static_cast<unsigned>(total));

  // Where the epoch comes from, said once at boot: a board with no epoch is not
  // broken, it just cannot answer `time.now()` until somebody sets it (docs/60).
  hal::IClock* clock = platform.clock();
  if (clock == nullptr) {
    log_printf(pal::kLogWarn, "CLOCK", "none");
  } else {
    const int64_t boot_epoch = [&]() {
      meter::Scope scope(meter::kClockNow);
      return clock->epoch_ms();
    }();
    log_printf(pal::kLogInfo, "CLOCK", "source %s epoch %lld", clock->source(),
               static_cast<long long>(boot_epoch));
  }

  // The light and the button: what this board does with a person. Both are optional
  // and both say so, so a board without them boots the same (docs/50).
  // **And the light of the glass is not switched on if this boot is an alarm** (0.190.161, the owner: *«When it wakes from a deepsleep for an alarm
  // the backlight must not be switched on and it goes back to sleep ... Unless the app asks for "raise"»*): the page of the sleep stays on the glass and
  // the board goes down again, so the light waits for a page that someone has asked for (docs/30, docs/50, docs/60).
  led::boot(platform, (booted == power::BootKind::kSleep) && power::woken_by_an_alarm());
  button::boot(platform);
  // The sensor of the board, on the band that has one: the Lite says it has none and
  // imu.read() answers that, instead of the API being absent (docs/50).
  imu::boot(platform);
  // The air, the same way: the Paper has an SHT30 and the ATOMs have nothing, and env.read() answers
  // which of the two this is (docs/30, docs/50).
  env::boot(platform);
  // **And the radio that only listens** (0.192.49): the board's SX1262, which an app uses as a monitor. Without the chip there is no
  // `lora` table in Lua, and the service does nothing (docs/30, docs/50).
  lora::boot(platform);
  // **And the receiver of the sky** (0.192.63): the board's GNSS module, which does not have the interrupt line connected —the board pinmap
  // only carries the UART there— so someone has to read it on every round. Without the module there is no `gps` table in Lua and the service does not
  // fa res (docs/30, docs/50).
  gps::boot(platform);
  // **And the notifications of the phone** (26/12/2026): the queue the Android band fills from its
  // `NotificationListenerService`. On every board that is not a phone there is no device, no `notif` table and nothing
  // here costs a byte (docs/30, docs/50, docs/85).
  notifications::boot(platform);
  // **And the phone as a launcher** (26/12/2026): the apps of the phone, the door to start one and its home screen.
  // On every board that is not a phone there is no device and no `launcher` table (docs/30, docs/50, docs/85).
  launcher::boot(platform);
  // **And the accessibility service of the phone** (26/12/2026): the picture of its screen through Android's
  // `takeScreenshot`. On every board that is not a phone there is no device and no `access` table (docs/30, docs/50,
  // docs/85).
  accessibility::boot(platform);
  // **And the clipboard of the phone** (26/12/2026): the words a person copied there, which a long press on a box of text
  // pastes at the caret. On every board that is not a phone there is no clipboard and nothing here costs a byte
  // (docs/30, docs/50, docs/85).
  clipboard::boot(platform);
  // **And the microphone of the phone** (27/12/2026): the sound a person speaks, which the key of the Chat records and
  // posts to the speech service. On every board that is not a phone there is no microphone and no `mic` table
  // (docs/30, docs/50, docs/86).
  microphone::boot(platform);
  // **And the system log, as an app reads it** (26/12/2026): the ring of the kernel behind `log.lines()`, which was a
  // contract of docs/30 and only the `log` of the prompt could read (docs/30).
  log_install_ops();
  // **And the radio that sends sound** (0.200.75): the A2DP source of the one band that carries Bluedroid. On every other band the platform
  // has no such object, no `a2dp` table reaches Lua and nothing here costs a byte (docs/30, docs/50, docs/80).
  a2dp::boot(platform);
  // **And the handwriting** (0.192.71): the two models of the keyboard the owner asks for, which do not depend on any chip of the board
  // —a person trains them with the app and what is there is what has been saved in `/data/handwrite`— so the doors are there
  // always and the `hand` table of Lua too (docs/30, docs/90).
  hand::install();
  // The glass, when the board has one: its frames become taps, long presses and drags in the turns
  // of this loop (docs/50).
  // **And the page, which a board without a glass does not have** (0.179.9): the finger, the bar, the canvas of the
  // app, the reader of a book and the keyboard are one system and the same `LUNOK_GLASS` decides all of them, so the
  // five boards without a panel do not carry a line of any of it (docs/30, docs/50, docs/75).
#if LUNOK_GLASS
  touch::boot(platform);
  // The bar of the system, which owns the top rows of the glass: the hour, the title of the app in front
  // and the charge (docs/30).
  bar::boot(platform);
  // **The card of the system that hangs from the bar** (0.179.22): empty for now, and with nothing to boot but the fact that
  // no boot of before left it out (docs/30).
  panel::boot();
  // **And the card that hangs from the bottom band** (0.192.23): empty for now, and a boot is a glass nobody has touched.
  panel_low::boot();
  // The canvas an app draws on, at the size of the glass **under the bar**, made once and re-made only
  // when the system asks for another size. The board's buffer stays the system's (docs/30).
  ui::boot(platform, bar::height());
  // **The band is repainted when the lettering from disk is already there** (0.189.57): `bar::boot` painted before `ui::boot` read the
  // face of the disk, so the first strip was drawn with the table of the flash and every paint after it with the face of the
  // system —and the hour, which is the one box of the strip that waits for its own minute, stayed five rows above the title
  // beside it (found by the owner on the glass, 15/11). A strip owed whole is a strip painted whole at the first turn.
  bar::refresh();
  say_the_stack("the view is up");
  // **The book of the disk is given to the interpreter** (0.132.0): the door of Lua asks the kernel what a mount, a
  // zip and a page are, and it asks through a table of calls, the same way the canvases are (docs/20, docs/46).
  book::bind();
  // **The keyboard the settings chose** (0.93.0): the UI says which children it carries, and a name that is not one of
  // them falls back to qwerty with a line, the same way a unit that is not there does; the boot does not stop for a
  // setting (docs/30, docs/70).
  if (!ui::keyboard_select(cfg::keyboard())) {
    log_printf(pal::kLogWarn, "CFG", "no keyboard '%s' in this build; qwerty stays", cfg::keyboard());
    ui::keyboard_select("qwerty");
  }
#else
  // **Said once, and in the log**: a board with no page is a board whose apps are words and keys, and a line that says so
  // is the difference between a system that is small on purpose and one that lost its screen (docs/50).
  log_printf(pal::kLogInfo, "UI", "no glass on this board: no page, no reader and no faces");
#endif  // LUNOK_GLASS
  // **The prompt is the last thing the boot writes**, and it is not a detail: the lines of the hardware
  // say what this board is, and one of them after the prompt is a line that looks like an answer to
  // something the person has not typed (measured on the board and on the emulator, 1/11: `ui: view ...`
  // came out after `lunok> `).
  // **And the cable terminal, before the first prompt** (0.190.222, the owner: *«I want a complete migration of the shell to this terminal
  // serial»*): if this console can have one, it is the one that edits the line from now on —cursor, arrows, history and tab— and the table
  // of names is the shell's. A console that cannot have one (the emulator, a board where the driver does not start) answers no and the
  // shell keeps its own editor: **the byte path does not disappear, or a board without a terminal would be left without a prompt** (docs/30,
  // docs/50, docs/85).
  {
    pal::IConsole* the_console = pal::system().console();
    if (the_console != nullptr) {
      uint8_t name_count = 0;
      const char* const* names = shell::command_names(name_count);
      if (the_console->start_the_terminal(names, name_count)) {
        log_printf(pal::kLogInfo, "CONSOLE", "the shell is on the terminal of the console component");
        // **And the history that last time's session left, here** (0.190.236): the terminal is already the one editing the line, and `linenoise`
        // claims the list before any prompt is drawn again (docs/30, docs/50).
        shell::load_the_history();
      }
    }
  }
  // **The queue of orders, before the shell can ask for any** (0.190.244): the shell of the board is a task of its own and what it
  // asks the turn for waits here, mutex-protected because two tasks touch it (docs/50).
  orders::make_the_queue();
  g_turn_lock = pal::make_lock();
  shell::start();
  // **And the shell task BEFORE anything that paints** (0.190.246, the owner: *«The whole point of running it in a separate task was precisely
  // to avoid these blocks. Please launch the Shell first and then the HOME_APP of the #define»*). What he saw on the T5S3: the
  // port answered the `epdiy` registers —`diff: 17ms, draw: 352ms, total: 374ms` per page— and the prompt was nowhere, because the
  // task had not been born yet: 0.190.244 created it **at the end** of the boot, and a boot on this board is seconds of painting.
  // Now it is born right after the shell has its state and before the alarms, the session app and the home page, so
  // that the port is alive while the glass works: the lines that arrive while the boot is still going stay in the queue (`kernel/orders`) and
  // the turn runs them at the first `poll` (docs/30, docs/50). A line that arrives inside a `draw` of four hundred milliseconds must not wait
  // to wait for the glass to be done in order to exist.
  if (shell::start_the_task()) {
    log_printf(pal::kLogInfo, "CONSOLE", "the shell listens in its own task");
  }
  // **And the rest of the boot with the turn's lock in hand** (0.190.246): the shell task is already alive, so its echo can
  // come in —`feed` gives the key to the interpreter and to the box that has the focus— while the boot is still starting apps and painting pages. What
  // touches the glass and the interpreter is done with the same lock the turn uses, and what a person types meanwhile waits in the queue
  // until the first `poll`, which is where the turn runs them (docs/30, docs/50).
  TurnGuard the_boot_has_the_turn;
  // **The alarms that fell due while the board was away are done before any page comes back** (0.189.175): a board that wakes
  // from a deep sleep is a board that boots, and the session app used to come back *before* the queue was looked at, so
  // that the window of the sample was refused and the whole night was lost. With the glass empty the window is the usual one, and
  // the app the person had there comes back afterwards (docs/60, docs/90).
  deliver_alarms();
  // **And a wake-up by an alarm is not a wake-up for a person** (0.189.182, the owner: *«a manager that allows starting without
  // changing anything on the screen, run the app with the alarm's data, wait for it to finish and go back to deepsleep»*): if what
  // has woken the board is the chip's clock —and the alarm has not asked for anyone with `raise`—, what it came to do is already
  // done (the windows above), the glass has the image of sleep and the person's page waits. The lock and the home do not open, and
  // the loop puts it back to sleep at the first turn (docs/60, docs/90).
  const bool for_an_alarm = (power::boot_kind() == power::BootKind::kSleep) && power::woken_by_an_alarm() &&
                            !shell::app_running();
  if (for_an_alarm) {
    log_printf(pal::kLogInfo, "POWER", "nothing to paint: the board came back for an alarm and goes down again");
  } else {
    // **And when there is a page, the light yes** (0.190.161): a `raise` has put an app in front, the session is coming back or a person is
    // here, and the glass lights up with the level the person chose —which 0.190.161 had left at zero because it came from a
    // alarma— (docs/30, docs/60).
    led::the_glass_is_wanted();
  }
  // Last, because it speaks to the console and may bring an app back: a board that wakes from a deep
  // sleep is a board that boots, and the session record is what makes the app come back where it was
  // (docs/90).
  power::boot(platform, for_an_alarm);

  // **And the ceiling of the boot is no longer asked here** (0.192.5): the mount, the panel, the settings, the picture of the boot, the radio
  // and the alarms —the heaviest second of this system— happen **before** `power::boot`, and what is left afterwards is `lock::boot()`, a
  // line in the command queue and nothing more: the home page asks for its own window when it starts (`run_app`, *an app is starting*).
  // So this `hold_cpu` raised the clock, wrote two lines —`cpu 240 MHz from 80 (boot)` and the return— and covered no
  // work (the owner, with the first one in the log: *«what the fuck is this?»*) (docs/50, docs/60).

  // **The app the settings call home** (0.119.0): a board that has one comes up showing that page instead of the
  // prompt —a launcher, a clock, the page a person wants to see—. It goes last and only when nothing came back,
  // because the session record is the more precise answer (a board that went to sleep inside an app returns to that
  // app and not to the launcher) and a home app never starts on top of anything. A name that is not on the disk is a
  // line in the log and the prompt: a boot that insists on an app that is not there is a boot loop nobody asked for
  // (docs/30, docs/40, docs/90).
  // **And the lock page is the first** (0.189.159, the owner: *«Start the lock first and then, if there is a home defined, you start it
  // from device_lock»*): the switch of `cfg.lock_on` and the app that `cfg lock` names decide whether the glass opens covered. If
  // so, **the lock card is the starting one** and the home does not start here —the lock page itself asks for it when
  // it opens (`device_lock` reads `cfg home`)—, because a home that starts behind the curtain is a home that is not there when
  // the curtain goes up (docs/30, docs/40, docs/60).
  const char* lock_page = (for_an_alarm) ? nullptr : lock::boot();

  // **The name that goes into the queue is what the board opens** (1.1.19): `cfg::home_app()` can be a saved name that this board does not have, and
  // the log line said `*about (asked to the queue)` while the page that came up was another one (docs/30, docs/40).
  const char* home = shell::the_home_that_opens();
  bool home_asked = false;
  if (lock_page == nullptr && home != nullptr && home[0] != '\0' && !for_an_alarm && !app_running()) {
    // **And the home page, the shell asks for it** (0.190.247, the owner: *«Look how easy it is, you!, shell does "run home_eink &" right on entry and
    // saints alive!»*): the boot does not start it any more. It writes `run <LUNOK_HOME_APP> &` to the queue of commands and the turn runs
    // it —the same path as a hand-written line—, so the system page arrives **after** the boot, with the cable already
    // alive, and behind the prompt (`&`). What is left behind: **the image of the error** of a board that does not find its app, because the
    // one that says it now is the `run` itself on the cable; the lock page (`device_lock`) asks for it when it opens, as always (docs/30, docs/40).
    // **And what this door answers is the truth of the moment** (0.190.250): `false` means that the page is not there or that the queue did not
    // take it —in front of a boot, the first one—, so the log line is the one it always was (docs/30, docs/40).
    // **The answer is always read** (1.0.0): it was a variable for the middle banner, which only exists with glass, and on a board
    // without a panel it stayed assigned and unread —the compiler warning for something the log does need— (docs/30).
    home_asked = shell::ask_for_the_home_app();
    log_printf(home_asked ? pal::kLogInfo : pal::kLogWarn, "HOME",
               home_asked ? "%s (asked to the queue)" : "no app '%s' on this disk; the prompt is yours", home);
  }

#if LUNOK_GLASS
  // **And the sign in the middle is never left alone** (0.200.70): the sign of a silent restart waits for the page that takes it away —the
  // `gc16` that `shell::run_app` pays when the glass is still asleep—, so a boot that returns no page (neither session, nor
  // home app, nor lock) would leave a person reading `Please wait` forever. Here what there is after the reset is looked at and, if
  // no page comes, the glass wakes up and washes itself whole: the banner goes away with the old ink (docs/30, docs/50).
  const bool a_page_is_coming = app_running() || home_asked || lock_page != nullptr;
  if (booted == power::BootKind::kSilent && !a_page_is_coming && display::the_glass_is_asleep()) {
    display::set_the_glass_asleep(false);
    if (splash::wash()) {
      log_printf(pal::kLogInfo, "UI", "the silent restart brings no page back: the paper is washed whole, and the sign with it");
    } else {
      log_printf(pal::kLogWarn, "UI", "the silent restart brings no page and the wash did not take: %s", splash::last_error());
      ui::owe_the_page();
    }
  }
#endif

  // **And the loaded system works at the rest speed** (0.179.38): the boot is one window and the home app is part
  // of it —its first page is part of what the boot lays down, and a launcher that is arriving is not worth a second burst—,
  // so this is where the board goes back to a hundred and sixty. An app started after the boot —`run`, another app, an
  // alarm— asks for its own window (docs/50, docs/60).
  power::rest_cpu("the system is loaded");
  say_the_stack("the first page is up");
}

void alarms_restore() {
  if (g_platform == nullptr) return;
  hal::IKeyValue* nvs = g_platform->nvs();
  if (nvs == nullptr) return;

  const int64_t epoch = clock_epoch();
  if (epoch <= 0) {
    // Without an epoch the stored lines cannot be placed on the monotonic clock,
    // and firing them at the wrong time is worse than saying nothing (docs/60).
    log_printf(pal::kLogInfo, "ALARM", "no epoch yet, nothing restored");
    return;
  }

  char blob[kAlarmBlobBytes];
  size_t len = 0;
  if (!nvs->get(kAlarmNs, kAlarmKey, blob, sizeof(blob) - 1, len)) return;
  blob[len] = '\0';

  if (alarms::load(clock_mono(), epoch, blob)) {
    log_printf(pal::kLogInfo, "ALARM", "%u restored from nvs",
               static_cast<unsigned>(alarms::count()));
    note_the_queue("the queue of the board");
    g_alarms_stored = true;
  } else {
    log_printf(pal::kLogWarn, "ALARM", "the nvs queue could not be used");
    nvs->erase(kAlarmNs, kAlarmKey);
    g_alarms_stored = false;
  }
  // Loading is not a change to save back; the queue as it is is what the next
  // change will write.
  g_saved_revision = alarms::revision();
}

// **The two counts of the turn** (0.189.85), listed by `stats`: how many turns come from an event and how many from the wait
// that has run out.
uint32_t g_turns_with_event = 0;
uint32_t g_turns_on_timeout = 0;
void turns(uint32_t& with_event, uint32_t& on_timeout) {
  with_event = g_turns_with_event;
  on_timeout = g_turns_on_timeout;
}

void poll() {
  if (!g_running) return;
  // **The first turn, measured a single time**: it is what says how much is left after the app in front has done its first turn (docs/75).
  static bool said_the_first_turn = false;
  if (!said_the_first_turn) {
    said_the_first_turn = true;
    say_the_stack("the first turn");
  }
  // **A whole turn with the lock in hand** (0.190.244): the shell of the board executes its lines in another task, so the turn and the
  // shell take turns and neither of them finds the slate half done (docs/30, docs/50).
  TurnGuard the_turn_is_mine;
  // **And the reset that a radio asked for, taken here** (0.200.70): the driver said the radio did not fit in the memory, and this is the
  // first turn that can act on it —no Lua call is in flight here and the lock is in this hand—. `reboot_silently` paints the sign, writes
  // the page down and never comes back: the boot that follows brings the page and tries the radio again (docs/30, docs/50, docs/75).
  // **And the turn ends here**: on the board the chip is no longer there; in a host that follows the process, what is left of this turn would again
  // paint over the sign in the middle (docs/30, docs/85).
  // **Not an `if` with a declaration**: the emulator's band is built with the language of its own, and `if (x; y)` is not there (docs/85).
  const power::Radio due_radio = power::a_silent_restart_is_due();
  if (due_radio != power::Radio::kNone) {
    if (shell::reboot_silently(due_radio)) return;
  }
  // **The turn of the kernel, counted whole**: what it costs to keep the system going, with the waiting
  // between turns left out because the wait is not the kernel working (docs/30).
  meter::Scope turn(meter::kLoop);

  // An app that waits for a promise must not wait for the next event: the sleep
  // is cut down to its next deadline, or it would never wake up on time.
  int32_t wait = kIdleTimeoutMs;
  // A command that waits for the radio needs the same short turns an app does:
  // its answer is checked in every turn, never waited for (docs/30).
  if (shell::native_running()) wait = kAppIdleMs;
  if (shell::app_running()) {
    const int32_t app_wait = shell::app_wait_ms();
    if (app_wait < 0) {
      wait = kAppIdleMs;
    } else if (app_wait < wait) {
      wait = app_wait;
    }
  }
  // The nearest alarm is the only thing besides the app that can make the loop
  // wake up sooner than its idle timeout (docs/60).
  const int64_t next_alarm = alarms::next_due_mono_ms();
  if (next_alarm >= 0) {
    const int64_t left = next_alarm - clock_mono();
    const int32_t alarm_wait = (left <= 0) ? 0 : static_cast<int32_t>(left);
    if (alarm_wait < wait) wait = alarm_wait;
  }
  // The same alarm as an hour, so the power policy can sleep to it without knowing what an
  // alarm is. Zero when there is none to wait for, or when nobody has set the hour (docs/60).
  int64_t next_alarm_epoch = 0;
  if (next_alarm >= 0 && g_platform != nullptr) {
    hal::IClock* clock = g_platform->clock();
    int64_t epoch = 0;
    if (clock != nullptr) {
      meter::Scope scope(meter::kClockNow);
      epoch = clock->epoch_ms();
    }
    if (epoch > 0) next_alarm_epoch = epoch + (next_alarm - clock_mono());
  }

  // The light is painted at the end of every turn, so a turn that arrives late paints the
  // frame of *that* moment: cutting the wait is all an animation needs. No thread, no queue
  // of frames it owes, and nothing that can fall behind (docs/30).
  const int32_t frame_wait = led::next_frame_ms();
  if (frame_wait >= 0 && frame_wait < wait) wait = frame_wait;

  // **And the hand comes before all of it** (0.179.21): an alarm, an app's deadline or a second of nothing are all worth
  // less than a press that arrives now. A board with no key and no glass —the T-Koala— keeps the long wait, because there
  // is no hand to miss (docs/30, docs/50).
  //
  // **And the hand rules over the nap** (0.190.71): the turn is ten milliseconds when the board has a key or a glass, and what can wait
  // is **what a finger does not notice**: forty milliseconds if the board naps between turns, ten if not. 0.190.70 left the wait at one
  // second and the touch panel died of latency; 0.190.72 left it at forty and it died the same —because what was killing it was not
  // the wait but the panel line that the nap left flipped (0.190.74, `touch::rearm`)— (docs/30, docs/50, docs/95).
  bool hand = button::available();
#if LUNOK_GLASS
  hand = hand || touch::available();
#endif
  if (hand) {
    const int32_t most = (power::nap_on() && power::can_nap()) ? power::nap_slice_ms() : kInputPeriodMs;
    if (wait > most) wait = most;
  }

  // **What woke the turn** (0.189.85): a turn that came back because something happened and a turn that came back
  // because its ten milliseconds were over are two different lives for the board, and the wait is measured apart from the
  // work so that «the loop costs eighteen milliseconds» stops being a number nobody can take apart (docs/95).
  pal::Event ev;
  bool woke = false;
  {
    meter::Scope waiting(meter::kQueueWait);
    // **Wait, or let the chip sleep?** (0.190.63, the owner: *«[X] Light sleep instead of wait. Apply lightSleep wherever you can»;
    // 0.190.178, *«let's enable idf's automatic lightsleep»*). The kernel's turn waits for whatever is in the queue for up to a second when there is no
    // app, and keeping the processor awake to do it is the easiest current to save: `open_the_sleep` opens the doors of
    // the board —a key, the finger and the console— and **lets the power management put the chip to sleep inside the `pop`**, which is the one that knows
    // how much is left for the next timer and the one that compensates the tick when the chip has stopped. It returns zero when this turn must not
    // sleep —the switch off, a finger on it, the port in use or lent, a board that does not know how— and then the wait is exactly the
    // same as before (docs/50, docs/60, docs/95).
    const int32_t napping = power::open_the_sleep(wait);
    const int64_t waited_from_ms = pal::system().millis();
    // **And meanwhile the slate is nobody's** (0.190.244): a wait of a second with the lock in hand would be a key waiting a second,
    // so the turn lets it go for exactly the time it has nothing to do and takes it again when what arrives is its own work (docs/30, docs/50).
    give_the_turn();
    woke = pal::system().queue()->pop(ev, (napping > 0) ? napping : wait);
    take_the_turn();
    power::close_the_sleep(pal::system().millis() - waited_from_ms);
    power::note_the_nap_end(woke);
    // **And the panel line is not asked here** (0.200.55): the nap arms that GPIO as a level wake and the chip leaves it that way,
    // and without the restore the glass answers nothing after the first nap —which is exactly what happened twice on the Paper—
    // (docs/50). It is asked from `power::close_the_sleep` and `power::request_sleep` (`power::the_glass_has_woken_up`), which are the
    // exits of **all three** light sleeps and not just this one; the gate that lived here —only with *Wake on touch* on— is what left
    // the panel with the interrupt of a nap it never undid (the owner: *«the touch panel does not respond after a sleep sometimes»).
  }
  if (woke) {
    ++g_turns_with_event;
    dispatch(ev);
  } else {
    ++g_turns_on_timeout;
  }

  // An alarm that is due is not an event that waits in a queue: it is checked
  // here, between turns, so the wait above had to be cut to its deadline.
  // The network is asked about in every turn, never waited for: an association
  // that is taking its time must not stop the prompt or the alarms (docs/30).
  net::poll();

  deliver_alarms();
  arm_nearest_alarm();

  // The button is asked in every turn, and its press is turned into an event right
  // here: same place as the alarms, same reason (docs/30).
  button::poll();

  // **The camera nobody wants and the bad attempts of a key** (1.1.0, docs/47): the sensor goes to sleep when nobody has
  // asked for it for a while —the cell of the TimerCamera is 270 mAh— and the client that has got it wrong three times can again
  // try when its while has passed. Two clocks and two comparisons per turn.
  {
    const int64_t now = pal::system().millis();
    camera::tick(now);
    web::tick(now);
  }
  // **The battery level, towards whoever listens for it over BLE** (0.196.0): the radio cannot read a gauge —which belongs to the kernel— and the service of
  // the battery wants a number that changes little: it is read every ten seconds and only said when it has changed, so what it costs in a turn
  // is a clock and a comparison (docs/30, docs/50). A reading of a gauge is a conversation with a chip, and that is why it does not go on every
  // turn.
  if (bt::battery_on_now()) {
    static int64_t last_battery_said = 0;
    static int last_battery_level = -1;
    const int64_t now_ms = pal::system().millis();
    if (last_battery_said == 0 || now_ms - last_battery_said >= 10000) {
      last_battery_said = now_ms;
      int mv = 0;
      int pct = -1;
      bool charging = false;
      if (power::battery(mv, pct, charging) && pct >= 0 && pct != last_battery_level) {
        last_battery_level = pct;
        (void)bt::battery_notify(pct);
      }
    }
  }
  // The glass, in the same turn: a frame becomes a tap, a long press, a drag or two fingers here,
  // and not in the app, so every board makes the same gestures out of the same points (docs/50).
#if LUNOK_GLASS
  touch::poll();
  // **And the three taps of an app that asked for the whole glass are the system's** (0.136.0, docs/46 D1): the gesture
  // is taken out of the queue here, before the app's turn below, so the app neither handles it nor hears it and the bar
  // always has a way back (docs/30).
  //
  // **And they are not asked while the card of the system is out** (0.179.42): a triple tap below the card is a tap outside
  // it, and the way out it asks for is not the system's while the card is the page's (docs/30).
  if (!ui::page_held()) ui::poll_full_screen();
  // **And a glass left without payment is paid here** (0.192.30): the whole glass belongs to the app that asked for it
  // and it goes with that app. A page that ended by a road the shell does not see —an error, a page the kernel replaced— left the
  // next one with the whole glass: the bar was old ink and every finger on its rows went to the page, so the two
  // cards of the system were dead and nothing on the glass said so (the owner: *«The system panels do not unfold»*) (docs/30).
  ui::give_back_a_stray_glass();
  // **And the hand of the panel** (0.179.22): a drag down from the bar pulls the card of the system out, and while it is out
  // the gestures the panel did not take are nobody's —the app under it never learns that the panel exists— (docs/30).
  // **And the hand of the bottom card, before the top one's** (0.192.23): the card that is out has the first word on the gesture that closes
  // it, and that is what stops one drag from closing the top card and opening the bottom one at the same time. With nothing out, each one
  // reads its own strip and there is no gesture that opens both.
  panel_low::poll();
  panel::poll();
#endif  // LUNOK_GLASS

  // **And the screen that shuts itself, between turns** (0.189.150): the counter of the idle minutes and the page a sleep owes. It goes
  // here and not inside the sleep or inside a hook because starting an app closes the one in front, and that is a thing the
  // kernel does between turns and never from the middle of somebody's call (docs/30, docs/60).
  lock::poll();

  // **THE APP DOES NOT RUN WHILE THE SYSTEM CARD IS ON TOP** (0.179.42): the card hangs from the bar, the fingers on it
  // are the panel's and the ink of the page under it is held, so the turn of the app is a turn under a page that nobody is
  // looking at —and the one way an app could end the card by itself—. The owner asked for it in one sentence: *«un cop el
  // drop-down is on the screen the app stays paused … It is left as it was and the execution of the lua app is resumed»*. The
  // coroutine of the app is suspended between turns anyway, so what a pause costs is its next turn and nothing else: the
  // alarms, the light, the network and the prompt keep running, and the app goes on from where it was the moment the card
  // goes (docs/30, docs/50).
#if LUNOK_GLASS
  const bool the_card_is_out = panel::open() || panel_low::open();
  // **AND THE KEYBOARD BAND DOES NOT LET THE APP RUN EITHER** (the owner: *«When the keyboard or a drop-down panel of the system
  // are working, the app is PAUSED»*, and the day it was done: *«a hard pause, only the text box updates»).
  // The band is the system's and so is every pixel it puts on the glass, so a turn of the app under the band is a
  // turn that nobody has asked for —and an app that animates would spend its life painting under a person who is typing—.
  // What keeps happening while the band is on top: the keys (which belong to the kernel and write to the box), the block of the
  // cursor that blinks, the box that repaints itself with what is written and `on_resize`, which is a call of the system with
  // the coroutine suspended and not a turn (docs/30, docs/90).
  // **A band that is the paper of a page does not pause it** (1.1.79, the owner: *«the next button does nothing»): the game of the band
  // reads what the band has read and paints its own page between two letters, so a page that has said `kb.keep` has to
  // keep turning with the band on top —what the pause protects is an app animating itself under a keyboard someone is
  // using, and here the keyboard is the game— (docs/30, docs/90).
  const bool the_band_is_up = ui::keyboard_visible() && !ui::keyboard_kept();
#else
  const bool the_card_is_out = false;
  const bool the_band_is_up = false;
#endif  // LUNOK_GLASS

  // A sleep an app asked for happens here, between turns, with the app's coroutine
  // suspended: the interpreter is not closed from inside its own call (docs/30).
  // The queue is written down **before** the board may go: a queue that changes in the same
  // turn the board powers off would be an alarm nobody kept (docs/60).
  if (alarms::revision() != g_saved_revision) save_alarms();
  power::poll(next_alarm_epoch);

  // **And a deep sleep that has been a chip boot ends the turn right here** (0.190.68): on the board the call never comes back, so
  // nothing of what comes after this point would run; in the emulator the process is still alive and what is left of the turn would be work
  // of a run that is no longer there —a painted bar, the cursor of a closed app, a console byte given to an interpreter that has stopped
  // being there—. The `kernel::boot` is done by whoever carries the executable, which is what the chip does on its own (docs/50, docs/60, docs/85).
  if (power::the_chip_restarted()) return;

  // **Who reads the console** (0.190.244): on the board the shell is a task of its own and the line, the bytes and the prompt are hers,
  // so the turn does not look at the port; on the PC there is no task and the turn serves the console as always, with a single path at a time and never both
  // at once, or half the keys would go to one editor and the other half to the other (docs/30, docs/50, docs/85).
  if (!pal::tasks_are_here()) shell::serve_once(0);
  // **And the commands the shell has read are run here** (0.190.245, the owner: *«every execution with "run ...." or "command" has to run in the system
  // thread»*): the shell only reads and echoes, so every finished line waits in the queue and the turn runs it at the beginning of the
  // turn, where the glass and the interpreter live (docs/30, docs/50).
  shell::carry_out_the_orders();
  // **And a `deepsleep` typed at the prompt is the same as the policy going down** (0.190.68): the line has put the chip to sleep, so
  // what is left of the turn —the app, the cursor, the bar— would be work of a run that has already finished and the turn ends here (docs/50, docs/60).
  if (power::the_chip_restarted()) return;

  // The app gets its turn after the events and the console, so a byte that has
  // just arrived is already queued when it wakes up. **And it does not get it while the card of the system is out**
  // (0.179.42, the pause above): the coroutine waits, the hooks wait, and the page under the card is left as it was.
  // **Nor while the keyboard band is on top**: the band is a page of the system as much as the card is, and an app that
  // keeps turning under it is an app spending the board for nobody (the owner: *«the app is PAUSED»*, docs/30, docs/90).
  if (!the_card_is_out && !the_band_is_up) shell::poll_app();
  // **And the cable session, which closes on its own** (0.190.184): five minutes without a byte is a person who is not there, and the session closing
  // is what lets the chip sleep again (docs/30, docs/60).
  shell::poll_idle();

  // **The caret of the keyboard blinks without the app** (0.92.0): the block of the box the keys go to is turned here,
  // between turns, and the box is painted with a `du`; an app that only waits still has a cursor (docs/30, docs/90).
  // **And a card over the page means no caret** (0.179.42): the ink belongs to a page nobody is reading.
  if (!the_card_is_out) luabind::caret_poll();

  // **AND WHAT THE BAND OWES DOES NOT WAIT FOR THE APP EITHER** (0.179.36): `MAY` and `123` change the band and nothing of the page,
  // so an app that only waits never presents them —and since the caret settles after its six blinks there may be no
  // present at all—. The band is a picture of the system and it is painted here, in the turn its key was pressed
  // (docs/30, docs/50). **Under the card it waits too**: the band is the page of the app, and the frame it owes is the
  // frame the card is covering (0.179.42).
#if LUNOK_GLASS
  if (!the_card_is_out && ui::keyboard_owes_paint()) ui::present();
#endif  // LUNOK_GLASS

  // What the light has to say is painted at the end of the turn, once, and only if
  // it changed: a frame is a write on the wire (docs/75).
  led::poll();
  // **And a radio that someone left listening** (0.192.49): the chip in reception spends milliamps and the only thing that can
  // ask for a packet is the interpreter, so if there is none the turn puts it to rest and says so once.
  lora::poll();
  // **And the tone that must not sound in an empty room** (0.200.75): an app that dies without stopping it would leave the speaker whistling until
  // someone unplugged the board (docs/30, docs/50).
  a2dp::poll();
  // **And the sky, on every turn** (0.192.63): reading what the receiver has waits for nobody —what there is in the UART is what is read—,
  // and it is the only way to know that a sentence has arrived on a board where the module does not warn (docs/30, docs/50).
  gps::poll();

  // **And the turn of the glass** (0.190.140): a panel that has to bring its voltages down when nobody is painting on it. It is a line per turn and what it
  // does is look at the clock (docs/50).
#if LUNOK_GLASS
  display::poll();
#endif  // LUNOK_GLASS

  // The bar of the system: if the minute, the title or the charge changed, it paints its own strip and
  // nothing else. It is the only thing of the system that draws on the glass, and only its own rows
  // (docs/30).
#if LUNOK_GLASS
  bar::poll();

  // **A page the panel refused is painted as soon as it can take it** (0.118.2): the glass of the Paper says no to a
  // paint that arrives while another one is moving its ink, and an app that presents once —`run images` does— would
  // otherwise leave the screen of the boot on the glass for ever: it runs and shows nothing. The question is only paid
  // for when something is owed, so a turn that owes nothing costs nothing (docs/50, docs/92 §33).
  if (ui::owes_paint()) ui::idle();

  // **A picture that owns the glass has a wait** (26/12/2026): the moment of a charge is a notice and not a page, so after its
  // five seconds the page it was covering comes back whole — the same pass a finger asks for (docs/30, docs/50).
  splash::poll();
#endif  // LUNOK_GLASS

  // A moment of the system that ended gave the app its light back, and the app may have changed
  // its mind while the light was not its own: `on_light()` is the one turn it gets to redraw
  // (docs/30). It runs between turns, with the app's coroutine suspended, like every hook.
  if (led::released() && luabind::running()) luabind::call_hook("on_light");

  // **And the list of apps that has changed** (0.189.23): the same place as `on_light`, and for the same reason — it is a hook
  // and it runs between turns — but only after the app has had its own turn, so the app never hears a knock from inside one
  // of its calls (docs/30, docs/40).
  deliver_the_apps_change();

  if (pal::system().reboot_requested()) g_running = false;
}

bool running() { return g_running; }

bool the_chip_restarted() { return power::the_chip_restarted(); }

void shutdown() { g_running = false; }

hal::IPlatform& platform() { return *g_platform; }

bool execute(const char* line) {
  char buf[kCommandBytes];
  size_t len = strlen(line);
  if (len >= sizeof(buf)) len = sizeof(buf) - 1;
  memcpy(buf, line, len);
  buf[len] = '\0';
  return shell::execute(buf);
}

bool app_running() { return shell::app_running(); }

// **The lock of the turn, outside the anonymous namespace** (0.190.244): the three doors are declared by `kernel/kernel.h` and called by the shell, which lives in another
// task —a function inside the anonymous namespace has internal linkage and what there would be is an `undefined reference`—, and the lock is made by the boot with the one of
// the queue of orders (docs/30, docs/50).
pal::Lock the_turn() { return g_turn_lock; }
void take_the_turn() { pal::take_lock(g_turn_lock); }
void give_the_turn() { pal::give_lock(g_turn_lock); }

}  // namespace kernel
