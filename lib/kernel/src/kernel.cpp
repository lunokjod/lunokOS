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

// **Un caràcter i mig a 115200** (0.190.21): 126 symbols is the longest RX timeout the UART can count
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

// **El pany del torn** (0.190.244): made by the boot with the queue's, so that a null lock is a system that never asked for one (docs/50).
pal::Lock g_turn_lock = nullptr;




namespace {
// **Qui té el torn té la pissarra** (0.190.244): the guard is the turn's own promise to itself —it gives the lock back on every way out of
// `poll`, including the ones that end the turn early— and it costs nothing when the lock is null, which is the PC (docs/50, docs/85). Té el
// pany a la mà directament perquè viu dins de l'anonimat i una funció de fora hi seria ambigua (docs/30).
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

// **Els bytes d'un bloc, amb el nom de l'app posat aquí** (0.190.174): the same rule as `acquire` —the key is the app's and
// the kernel is the one that knows which app is running— and the three doors the interpreter writes and reads a cache with,
// which is the only shape a block of the bank can have (docs/30, docs/50, docs/75).
uint32_t session_bytes_read(const char* key, uint32_t offset, char* out, uint32_t cap) {
  return session::read_at(luabind::app_id(), key, offset, out, cap);
}

uint32_t session_bytes_write(const char* key, uint32_t offset, const char* in, uint32_t bytes) {
  return session::write_at(luabind::app_id(), key, offset, in, bytes);
}

bool session_bytes_clear(const char* key) { return session::clear(luabind::app_id(), key); }

bool session_release(const char* key) { return session::release(luabind::app_id(), key); }

// **I una sessió seva es pot llençar de debò** (0.189.16): the key arrives from Lua and the id of the app is the kernel's,
// here and nowhere else, so `sys.session_destroy('apps')` throws away the launcher's own `apps` and never another app's
// (docs/30, docs/75).
bool session_destroy(const char* key, uint32_t& blocks, uint32_t& files, size_t& bytes) {
  const session::Forgotten gone = session::forget(luabind::app_id(), key);
  blocks = gone.blocks;
  files = gone.files;
  bytes = gone.bytes;
  return true;
}

// **El port sèrie cedit des de Lua** (0.189.20): the id of the running app is put here —or `"the prompt"` when it is a person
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
void relieve_memory(void* keep, size_t asked) { session::relieve(luabind::app_id(), keep, asked); }

void settle_console() {
  pal::IConsole* console = pal::system().console();
  if (console == nullptr) return;

  const int64_t started = pal::system().millis();
  // **La línia diu quan ha callat** (0.190.21): the board's UART counts the edges of its RX pin, so the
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
  // is NOT to be put back (the owner, twice: *«ES LA SEGONA VEGADA QUE ESBORRO AQUESTA LINIA»*); the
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
// **On ha anat l'alarma, i per què** (0.189.149, l'amo: *«quan es programa una alarma també ho vull veure i a quin
// dispositiu s'envia o quin métode (si es un comptador intern o un RTC...)»*). A board keeps one deadline and it keeps it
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

  // **La que pot despertar la placa i no la que toca abans** (0.192.60): a `tick` is the app's own clock and it never arms the
  // wake —that is the whole point of it, l'amo: *«No vull que vaigi a l'RTC i desperti la placa»*—, o sigui que la cua pot tenir
  // hora i no haver-hi res a armar. El que sí que fa el tick és escurçar la volta del bucle (docs/30, docs/50, docs/60).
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
  // **Una hora de debò i no una de 1970** (0.189.149): a board whose epoch nobody has set still counts its own monotonic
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
// **La cua sencera, amb la més propera al davant** (0.189.149): the same list the door of an app writes when it adds or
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
// **Si aquest vidre es renta sencer a cada arrencada** (0.192.10): ho diu la placa amb una capacitat —el seu panell guarda el fantasma
// del que hi havia— i el boot la llegeix una vegada (docs/50). **I només existeixen amb vidre** (1.0.0): a una banda sense panell el
// rentat no vol dir res, i el que feien era omplir el registre del compilador amb dos avisos de «definida i no usada» (docs/30, docs/50).
bool the_board_washes_at_boot() {
  return g_platform != nullptr && g_platform->caps().has(hal::kCapWashAtBoot);
}

// **I si el paper d'aquesta arrencada ja és net** (0.192.10): cert quan el rentat de la placa ha anat bé, o sigui que la pàgina que
// vingui —la de la persona o la que aixeca una alarma— no ha de tornar a pagar un `gc16` sencer. Un rentat que ha fallat el deixa fals i
// el que arribi el paga ell (docs/30, docs/50, docs/60).
bool g_the_paper_is_clean = false;
bool the_paper_is_clean() { return g_the_paper_is_clean; }
#endif  // LUNOK_GLASS

void deliver_alarms() {
  if (g_platform == nullptr) return;
  alarms::Entry entry;
  int64_t now = clock_mono();
  // **La pàgina del davant s'aparta per la finestra i torna quan les finestres han acabat** (0.189.175, l'amo: *«la gràcia de
  // les alarmes és avisar a les apps quan toca»*). Amb un sol intèrpret, una app que no és al davant no es pot despertar si n'hi
  // ha una altra de viva, i la placa d'aquest sistema té una pàgina al vidre sempre (el llançador de `cfg home`): el registre de
  // l'amo del 18/11 deia `no window (app gone or no on_alarm)` a cada deu minuts, o sigui que la `battery` i el `meteo` no
  // prenien cap mostra de fons. La pàgina es tanca com la tanca un `raise` —comiats i sessió al disc— i torna amb `restore`
  // quan l'última finestra s'ha tancat, o sigui que la persona la troba com la va deixar (docs/30, docs/60, docs/75).
  //
  // **Una pàgina i no un munt**: s'aparta una vegada i les alarmes que vencen al mateix torn comparteixen l'apartada. Un `raise`
  // que caigui entremig es queda amb el vidre i la pàgina apartada no torna, que és el que ha demanat (docs/60).
  char parked[40];
  parked[0] = '\0';
  // **I el fitxer amb què la pàgina es va obrir** (0.200.45, l'amo: *«quan una app es cridada per una alarma l'epub reader torna al
  // shelf»*): a page that was opened with a file —the reader with its book, the editor with its draft— comes back **with the same
  // file**, i el que la torna a obrir és aquesta línia i no l'app: la sessió del son ja el guarda (`power::save_session`) i aquest
  // camí no ho feia, o sigui que l'app tornava sense camí i començava per la seva primera pàgina (docs/30, docs/60).
  char parked_path[128];
  parked_path[0] = '\0';
  // **I si tenia la consola** (0.200.45): la finestra que s'obre és desenganxada —no escriu al prompt de ningú—, i si el que
  // s'heretés fos el cable de la finestra, la pàgina tornaria al fons i el registre diria `goes to the background (user choice)`
  // d'una elecció que no ha fet ningú. El cable viatja amb l'apartada, com la consola de la cadena (docs/30, docs/60).
  bool parked_detached = false;
  // **And whether the glass moved while the window was there** (0.200.54): the window of an alarm paints nothing —its view is
  // the one of the page that stepped aside, and its hook only does its work—, so the usual case is a glass that has not moved
  // and a page that can come back **without painting anything** (the owner: *«l'epub no hauria de mostrar res i l'usuari no
  // notaria res»*). It is read with the count of the passes of the page, which does not count the ones of the bar: the title of
  // the window on the strip is not a reason to paint the page below it again (docs/30, docs/50, docs/60).
  bool painted = false;
  // **Qui la va apartar**: la pàgina torna igual, però la línia del registre ha de dir si ho va fer un tick o una alarma (docs/30).
  const char* parked_tag = "ALARM";
  while (alarms::take_due(now, entry)) {
    // **Un tick i una alarma no són la mateixa cosa al registre** (0.192.60): the same queue carries both, o sigui que la línia
    // ha de dir quina de les dues ha tocat (docs/30, docs/60).
    const char* tag = entry.awake_only ? "TICK" : "ALARM";
    // A light says an alarm went off even when the app's answer is a line on a console
    // nobody is looking at. It runs for its own cycles and then the light goes back to
    // what it was saying (docs/30). **Un tick no encén res**: no és un avís per a ningú.
    if (!entry.awake_only) led::note(led::Trigger::kAlarm);
    const int64_t late = now - entry.on_mono_ms;
    const bool owner_running =
        luabind::running() && (strcmp(luabind::app_id(), entry.app) == 0);
    // **I que ha sonat es diu sempre** (0.189.149): a delivered alarm used to leave no line at all when the app was in front
    // and had its hook —the commonest case—, o sigui que el registre callava justament el cas que funciona i només parlava
    // dels tres que fallen. La línia diu de qui és, quant tard arriba, si es repeteix i quantes voltes s'ha perdut, i amb
    // quanta cua es queda el sistema després (docs/30, docs/60).
    log_printf(pal::kLogInfo, tag, "#%u fired for %s, %lld ms late%s%s, %u left in the queue",
               static_cast<unsigned>(entry.id), entry.app, static_cast<long long>(late),
               (entry.repeat_ms > 0) ? ", repeating" : "", (entry.missed > 0) ? " (missed)" : "",
               static_cast<unsigned>(alarms::count()));
    if (owner_running && !luabind::call_alarm(entry, late)) {
      log_printf(pal::kLogWarn, tag, "%u for %s: the app has no %s",
                 static_cast<unsigned>(entry.id), entry.app, entry.awake_only ? "on_tick" : "on_alarm");
    } else if (!owner_running && entry.raise_to_front) {
      // raise: the app of the alarm takes the foreground, and whatever was in
      // front of it is closed first (docs/60). **I se li diu què ha sonat**: the entry goes with the start, so the app's
      // `on_alarm` runs with the payload and the `meta` the window would have given it (0.190.7, docs/30, docs/60).
      log_printf(pal::kLogInfo, "ALARM", "%u raises %s", static_cast<unsigned>(entry.id),
                 entry.app);
      // **I el paper es neteja sencer ABANS que la pàgina arrenqui** (0.192.9, l'amo: *«al arrencar de DeepSleep has de fer un splash hide
      // (que faci neteja completa del paper) abans de continuar i arrencar l'app»*): this is the one boot path where a page comes without
      // the glass having been washed by `kernel::boot` —the return was an alarm, and an alarm with nobody in front must not touch a pixel
      // (0.190.19)— i el que hi ha al vidre és el dibuix del son. El rentat era dins de l'arrencada de l'app (`run_app`), o sigui que la
      // pàgina començava amb la imatge del son sota seu i el registre no deia qui la netejava; ara va aquí, que és el moment abans de
      // començar-la i el primer en què se sap que hi ha una pàgina a venir (docs/30, docs/50, docs/60).
#if LUNOK_GLASS
      // **I una pàgina que porta imatge pròpia no en paga dues** (0.192.9): the picture of a manifest washes the whole glass itself, a
      // few lines later and inside `run_app`, o sigui que fer-ho aquí seria un `gc16` sencer per tornar-lo a tapar de seguida. En aquest
      // cas el vidre es queda adormit i el desperta la imatge, que és el camí de sempre (docs/30, docs/40).
      apps::Entry who;
      const bool brings_a_picture = apps::read(entry.app, who) && who.splash[0] != '\0';
      if (display::the_glass_is_asleep() && !brings_a_picture && the_paper_is_clean()) {
        // **El paper ja és net**: la placa l'ha rentat a l'arrencada i aquí només s'ha de despertar el vidre perquè la pàgina hi caigui
        // (0.192.10). Un segon `gc16` seria tinta tirada (docs/30, docs/50).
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
      // **I el que s'havia apartat no torna**: el vidre és de l'app que ha pujat (docs/60).
      parked[0] = '\0';
    } else if (!owner_running && entry.missed > 0) {
      // **Una tanda de mostres perduda no obre cap pàgina** (0.190.62, l'amo: *«veig que al sortir de sleep manualment passen les
      // dues apps com si tinguessin alarmes atrassades… Se suposa que el DeepSleep està atent a interrupcions d'rtc, de botons
      // físics, i opcionalment de tàctil»*). A repeating alarm that lost **whole** periods is the housekeeping of an app —a
      // sample of the battery, one of the weather— and `take_due` has already put it back at its next occurrence, o sigui que el
      // que queda és una finestra: tancar la pàgina de la persona, carregar l'app, llegir el sensor i tornar-la a obrir, per una
      // mostra que val el mateix d'aquí a deu minuts. **La placa va estar callada i el que ha de fer és tornar-se a posar al dia
      // en silenci**; l'app pren la mostra igualment la propera vegada que s'obre (les dues ho fan a l'arrencar la pàgina), i el
      // registre diu quantes voltes s'ha perdut. **Una alarma d'una persona no és això**: porta `raise`, i una que s'ha perdut
      // s'ensenya encara que la placa hagi estat dies parada (docs/30, docs/60).
      log_printf(pal::kLogInfo, "ALARM",
                 "#%u for %s was missed %u time(s) while the board was down: it is re-armed and no page is opened",
                 static_cast<unsigned>(entry.id), entry.app, static_cast<unsigned>(entry.missed));
    } else if (!owner_running) {
      // **Ningú té l'app carregada: se li obre una finestra, i la pàgina del davant s'aparta i torna** (0.192.70, l'amo, quan el
      // tick es perdia amb la pàgina tancada: *«es fa una crida a l'app, com es fa amb les alarmes.»*). It is the same road an
      // alarm without `raise` takes —the page steps aside, the app is loaded, the hook runs and the page comes back as the person
      // left it—, i per això el tick i l'alarma es diuen amb la seva etiqueta i no amb una de sola (docs/30, docs/60).
      if (parked[0] == '\0' && shell::app_running()) {
        snprintf(parked, sizeof(parked), "%s", shell::app_id());
        // **El fitxer es copia ara i no després**: `close_app` se'n va amb l'intèrpret, i el que queda de la pàgina és aquesta
        // paraula (docs/30, docs/60).
        snprintf(parked_path, sizeof(parked_path), "%s", luabind::app_path());
        parked_detached = shell::app_detached();
        parked_tag = tag;
        // **I el nom de la pàgina no es perd per apartar-se** (0.200.71): this is the one door of `close_app` that does not end an app —
        // the page comes back when the window is over, on top of the drawing it left—, o sigui que la franja continua dient de qui és
        // el vidre mentre la finestra dura (docs/30, docs/60).
        shell::close_app(/*say=*/false, /*the_page_comes_back=*/true);
        log_printf(pal::kLogInfo, tag, "the page of %s steps aside for the window", parked);
      }
      // **I la pàgina, comptada com el nucli sap comptar-la** (0.200.54): the number of the glass's passes is a door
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
  // **I la pàgina torna com la va deixar la persona**: the app is started the way a wake starts it, with `restore`, so it
  // reads the `state` it parked a moment ago and its page is the one that was on the glass (docs/30, docs/60).
  if (parked[0] != '\0' && !shell::app_running()) {
    shell::AStart back;
    back.id = parked;
    // **I el fitxer que tenia obert**, que és el que fa que un llibre torni a ser el mateix llibre i no el prestatge (0.200.45).
    back.path = (parked_path[0] != '\0') ? parked_path : nullptr;
    back.come_back = true;
    // **And the glass is still its own when nobody painted on it** (0.200.54): the page comes back to the drawing it left, and
    // what the app does with that is the app's —the reader presents nothing and the person never sees `Opening book`— (docs/30,
    // docs/60).
    //
    // **I un vidre que s'havia adormit no té el dibuix de ningú** (0.200.59): a window that a background alarm opens does not touch the
    // glass, o sigui que el comptador no es mou i la pàgina semblava que podia tornar en silenci — però el que hi ha al vidre no és la
    // pàgina, és l'última cosa que s'hi va pintar abans d'adormir-se, i `shell::run_app` el despertarà amb un `splash::hide()` que
    // **renta el panell sencer**. Amb `quiet` l'app compon la pàgina i no la presenta, i el que quedava era un vidre en paper fins que
    // la persona el tocava. El que mana és el que el vidre ensenya i no el comptador: si ha dormit, la pàgina s'ha de pintar (docs/30,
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

// **I el canvi de la llista d'apps, que només sent l'app que `cfg home` nomena** (0.189.23): `repo install` i `apps
// remove` deixen el canvi a la porta (`apps::note_a_change`) i es lliura aquí, entre dos torns, com una alarma —la coroutine
// de l'app és sempre suspesa quan el ganxo corre—. Si l'app que hi ha al vidre no és el llançador registrat, el canvi es
// llença i no es perd res: la propera arrencada de la pàgina torna a preguntar la llista a la porta i la veu sencera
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
    // **La línia del vidre només ha despertat el torn** (0.190.119): the frame is read by `touch::poll` below, which asks the chip every turn
    // it hears a line; l'event no porta res i no ha de fer res (docs/50).
    case pal::kEventTouch:
      break;
    default:
      log_printf(pal::kLogDebug, "SYS", "unhandled event type %u", static_cast<unsigned>(ev.type));
      break;
  }
}

}  // namespace

// **Què queda de la pila en cada passa de l'arrencada** (0.190.290, l'amo: *«posa les linies, son informatives»*). `stack_free` és el
// *high-water mark* de FreeRTOS —el mínim que ha quedat lliure en aquesta tasca des que va arrencar—, o sigui que un número per passa diu
// **quina** de les passes cava els kilobytes que una Paper i una T5S3 no comparteixen, i costa una línia de registre a cada una
// (docs/75). Una placa sense FreeRTOS contesta un negatiu i no s'escriu res: el número del PC és el del PC (docs/85).
namespace {

void say_the_stack(const char* when) {
  const int32_t left = pal::system().stack_free();
  if (left <= 0) return;
  // **`log_bootf` i no `log_printf`** (0.190.292): the mirror of the log is closed on a serial wire since 0.190.185, o sigui que aquestes
  // quatre línies no arribaven a la placa que les demanava; són d'un moment que passa una vegada i es queden al cable (docs/30, docs/75).
  log_bootf(pal::kLogInfo, "STACK", "%s: %d B of the task's stack left", when, static_cast<int>(left));
}

}  // namespace

void boot(hal::IPlatform& platform) {
  // **El corrent de la placa, abans de qualsevol altra cosa** (0.189.24, l'amo: *«El poweroff deixa la placa tonta? no puc
  // arrencar-la sense punxarla a un usb?!»*): a board whose supply is held by a pin —the Paper, with the SY7088— gives up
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
  g_running = true;
  // **El run nou comença net** (0.190.68): un son profund que ha estat una arrencada del xip deixa el flag posat perquè el torn d'abans
  // s'aturi, i aquesta línia és el que el torna a baixar —si no, el torn següent el llegiria i es tornaria a arrencar el nucli per sempre
  // més— (docs/60, docs/85).
  power::clear_the_restart();
  // **I la petició de reinici també, quan la placa la pot atendre** (0.192.7): on the board `reboot()` never comes back and this is
  // nothing; on a host that keeps the process, the restart is this very `boot` and the flag it asked for goes down here, next to the
  // one of the chip (docs/60, docs/85).
  pal::system().the_restart_is_done();
  log_init();
  // **La primera mesura de la pila, aquí i no a `main_idf`** (0.190.291): the number that was asked for before the kernel —the one of the PAL
  // and of everything the IDF did on the way in— is this one, said by the system's own log. **No pot anar per `ESP_LOGI`**: the Paper keeps
  // the IDF at WARN on purpose (0.190.167, the drivers' `I (39632) gpio: …` would fall in the middle of the log a person reads), o sigui que
  // una línia de la IDF no arriba mai a aquella placa i les dues bandes no es podrien comparar (docs/50, docs/75).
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

  // **D'on ve aquesta arrencada, decidit abans que res no pinti** (0.189.180, l'amo: *«Abans de tocar la pantalla. s'ha de saber
  // si es ve d'un deepsleep, una arrencada nova o un reinici. Segons d'on es vé es farà un arranc d'una manera o unaltre»*): the
  // power, a restart of a chip that never lost it, or a deep sleep that goes on. La resposta es diu al registre amb la seva
  // paraula i la resta de l'arrencada la llegeix —el `state` de les pàgines, la targeta del començament i el que vingui— en lloc
  // de desfer el camí cadascú pel seu compte (docs/50, docs/60, docs/75).
  const power::BootKind booted = power::note_the_boot(platform);

  // **Un despert per una alarma no toca el vidre** (0.190.19, l'amo: *«Al despertar de DeepSleep, si es una alarma no has de tocar la
  // pantalla per res … el procés es realitza i tornem a deepsleep sense molestar ni gastar pantalla»*): the glass keeps the image the sleep
  // left on it, and this switch is what makes every paint of this run stay in memory instead of going to the panel —la barra del boot,
  // la pàgina d'una finestra, el que sigui—. **L'app que demana el vidre el desperta** (`shell::run_app`), que és la meitat que l'amo vol:
  // una alarma que només treballa de fons no canvia ni un píxel de la pantalla (docs/30, docs/50, docs/60).
  // **I s'apaga també explícitament**, perquè el que decideix és aquest boot i no el de la prova d'abans (docs/80): the switch is the
  // state of a run and a run that is not a wake for an alarm leaves it where a glass is: awake (docs/30, docs/50).
#if LUNOK_GLASS
  // **I un reinici en silenci tampoc no toca el vidre** (0.200.70): the "Please wait" sign of `reboot_silently` is on the paper and the page
  // that comes back is what takes it away —the same pass that `splash::hide` owes it—, o sigui que this run paints nothing on the panel until
  // a page asks for it (docs/30, docs/50).
  display::set_the_glass_asleep((booted == power::BootKind::kSleep && power::woken_by_an_alarm()) ||
                                booted == power::BootKind::kSilent);
#endif

  // **La forma de cada pàgina comença de zero a cada arrencada de debò** (0.189.167, l'amo: *«el session state de totes les
  // apps s'ha d'esborrar al iniciar el sistema»*), **i no quan la placa torna d'un son profund** (0.189.176, el mateix amo:
  // *«Al tornar d'un deep sleep no has d'esborrar les sessions state»*). The `state` block is the shape of the page a person
  // left, and a board that starts starts at the beginning: a tab, a page of a list and a ring of yesterday are a view of a run
  // that is over —and of an app that may not even have that shape any more—. But a deep sleep is **not** the end of a run: the
  // board goes down with the page of a person and comes back to it, o sigui que el que hi havia al disc és exactament el que
  // `restore_session` ha de trobar (docs/30, docs/45, docs/60, docs/75).
  // **I un reinici en silenci tampoc no esborra la forma de les pàgines** (0.200.70, l'amo: *«Recorda que la sessió de l'app no s'ha
  // d'esborrar en reiniciar en aquest cas»*): the board started again so the radio could have the memory, not so the person lost the page
  // they had, o sigui que les tres claus de la sessió i el `state` de cada app es queden on eren (docs/30, docs/60).
  if (booted == power::BootKind::kSleep || booted == power::BootKind::kSilent) {
    log_printf(pal::kLogInfo, "MEMORY", "the pages come back with the board: the 'state' of the apps stays");
  } else {
    // **I amb les paraules de l'arrencada i no les de la comanda**: `say` és fals perquè una línia de «0 file(s)» a cada
    // arrencada és un registre que no es pot llegir, i només es diu quan hi havia alguna cosa a oblidar (docs/30).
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
  // **El que el panell necessitarà, dit abans de demanar-l'hi** (0.191.1): la taula de conversió d'epdiy és **un bloc de 64 KiB de
  // memòria interna** i `heap_caps_malloc` no el pot fer si el més gran que queda és més petit —i llavors epdiy crida `abort()` sense
  // dir res més—. Aquesta línia és el número que diu si hi cap, i va per `log_bootf` perquè és d'un moment que passa una vegada
  // (docs/50, docs/75).
  {
    const pal::HeapInfo memory = pal::system().heap();
    if (memory.valid) {
      log_bootf(pal::kLogInfo, "MEMORY", "before the panel: %u B free of internal memory, the biggest block is %u B",
                static_cast<unsigned>(memory.free_bytes), static_cast<unsigned>(memory.largest_free_bytes));
    }
  }
  display::boot(platform);
  // **El gir que la persona va triar, abans de la primera tinta** (0.190.281, l'amo: *«Afegeix comanda»*): the driver is turned
  // here and not when the page of the day is made, perquè tot el que ve després —la imatge del boot, la barra i la primera
  // pàgina— neixi amb la forma que la persona va triar. Un vidre que no en vol cap ho diu i es queda com va venir; i la imatge
  // del boot, que és un pla de 540 × 960, es refusa amb el seu motiu en una pàgina apaïsada, que és el que aquesta casa fa amb
  // un pla d'una altra mida (docs/30, docs/50).
  if (display::rotation() != cfg::rotation() && !display::set_rotation(cfg::rotation())) {
    log_printf(pal::kLogWarn, "UI", "this glass cannot be turned to %u degrees: it stays as the panel came",
               static_cast<unsigned>(cfg::rotation()));
  }
  // **I hi ha vidres que es renten sencers a l'arrencada** (0.192.10, l'amo: *«Que aquest model SEMPRE al boot netegi la pantalla amb
  // splash hide (que neteja al màxim)»*): the board that says `kCapWashAtBoot` keeps a ghost of what it was showing —the ED047TC1 of the
  // T5S3 does— i el que hi ha al vidre quan una persona encén la placa no és de ningú: ni el dibuix d'un son, ni la pàgina d'un run que
  // s'ha acabat. El rentat és **un sol cop i és el primer**, abans de la targeta de la bateria, de la del boot i de qualsevol pàgina, i és
  // un `gc16` del vidre sencer (`splash::hide`) — el màxim que aquest panell sap netejar (docs/30, docs/50).
  //
  // **I un despert per una alarma NO es renta** (0.192.37, l'amo: *«quan arrenca del deep sleep per alarma i torna a dormir ... la pantalla
  // es queda en blanc perqué et vaig dir que netegessis al tornar del deepSleep... Fes-ho només en cas de despertar per l'usuari»*): el
  // rentat de la placa és una passada del vidre sencer i **esborra la imatge que el son hi va deixar**, i com que una alarma que no demana
  // el primer pla no torna a pintar-hi res, el que quedava era un panell **en blanc** fins que algú encenia la placa —que és exactament el
  // que la regla de l'alarma existeix per no fer (0.190.19). O sigui que la placa renta el seu paper quan **hi ha algú** (una tecla, el
  // botó, el tàctil si està habilitat, un reinici) i quan **una pàgina ve al davant** —això últim ho paga `shell::run_app` amb el mateix
  // `splash::hide`—, i un despert que només treballa de fons no toca ni un píxel (docs/30, docs/50, docs/60).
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
  // **La bateria decideix la imatge de l'arrencada** (0.183.0): the gauge is asked here and not by `power::boot`, which has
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
  // **I la placa que torna d'un son no torna a ensenyar la seva targeta** (0.189.180): el vidre té la imatge del son i el que ve
  // després és la pàgina de la persona —el camí de tornada el sap `restore_session`—; una targeta de més són dos parpelleigs per
  // res. La pàgina que arriba sí que deu el rentat, perquè el que hi ha al vidre és una altra cosa. Una bateria baixa és
  // l'excepció: és una cosa que la persona ha de saber i no una targeta de cortesia (docs/30, docs/50, docs/60).
  // **I un vidre que no s'ha de tocar no rep cap imatge** (0.190.19): a wake for an alarm runs with the panel exactly as the sleep left it,
  // o sigui que ni la targeta del boot ni la de la bateria baixa s'hi pinten —la bateria baixa es diu al registre i la pàgina de la persona
  // la trobarà quan hi sigui— (docs/30, docs/50, docs/60).
  const bool show_it =
      ((booted != power::BootKind::kSleep) || (boot_moment == splash::kLowBattery)) && !display::the_glass_is_asleep();
  if (!show_it) {
    // **I el retorn d'un son neteja el vidre sencer, a fons** (0.191.8, l'amo: *«al tornar de deepsleep has de netejar la pantalla a fons»*).
    // El dibuix del son no ha passat per la pàgina de ningú: la pàgina que arriba pinta el seu damage i deixa la tinta vella a tots els
    // forats —i a les dues franges del sistema, que no són de cap app—. El que ho esborra és un `gc16` del **vidre** i no de la vista, o
    // sigui que es paga aquí, abans que cap pàgina dibuixi, i després la pàgina no deu res (docs/30, docs/50).
    //
    // **I no es paga quan el vidre dorm**: un despert per una alarma no toca ni un píxel a posta (0.190.19) i el que hi ha al vidre és
    // la imatge que el son hi va deixar; quan la persona hi sigui, la pàgina que arribi sí que neteja.
    // **I és un `splash hide` i és el primer que fa el vidre** (0.192.9, l'amo: *«al arrencar de DeepSleep has de fer un splash hide (que
    // faci neteja completa del paper) abans de continuar i arrencar l'app»*): the pass happens here —before the alarms, before the shell,
    // before `power::boot` brings the page of the person back— and it is the same door every other clean of this house uses, `gc16` of
    // the whole glass. `splash::wash()` and `splash::hide()` are one function since 0.192.1; the name said here is the one the owner
    // asked for, so a log and a mouth say the same thing (docs/30, docs/50).
    if (the_board_cleans_the_paper) {
      // **Ja està net**: la placa ha fet el seu `gc16` unes línies més amunt, i pagar-ne un segon per la mateixa pàgina seria tinta
      // tirada (0.192.10). El que queda per fer aquí és no pintar res més (docs/30, docs/50).
    } else if (booted == power::BootKind::kSleep && !display::the_glass_is_asleep()) {
      if (splash::hide()) {
        log_printf(pal::kLogInfo, "UI", "back from a sleep: splash hide, the whole paper, before the page comes back");
      } else {
        log_printf(pal::kLogWarn, "UI", "back from a sleep and the splash hide did not take: %s",
                   splash::last_error());
        ui::owe_the_page();
      }
    } else {
      // **I es diu per què el vidre no es toca** (0.192.3): un despert per una alarma no pinta ni un píxel a posta, i sense aquesta línia el
      // registre d'un retorn que encara no ha netejat i el d'un que no netejarà mai són el mateix text. El que neteja és la primera pàgina
      // que necessiti el vidre (`shell::run_app` fa el `splash hide` abans de dibuixar-hi res) (docs/30, docs/60).
      if (booted == power::BootKind::kSilent) {
        // **El cartell del reinici encara hi és** (0.200.70): el `Please wait` que el torn anterior va pintar al mig del vidre es queda fins
        // que la pàgina de la persona torni, i és la pàgina la que el treu amb el `gc16` que ja deu (`shell::run_app`) (docs/30, docs/50).
        log_printf(pal::kLogInfo, "UI",
                   "this run is the silent restart of a radio that did not fit: the paper keeps its sign until the page comes back");
      } else {
        log_printf(pal::kLogInfo, "UI",
                   "the glass stays asleep: this run came back for an alarm, and the first page that needs it washes it whole");
      }
      ui::owe_the_page();
    }
  } else if (!splash::show(boot_moment)) {
    // **Una arrencada sense imatge també neteja el vidre sencer** (0.191.10, l'amo: *«i es neteja bé la pantalla quan el sistema arrenca o
    // desferta?»*): the picture is the pass that washes the whole panel —`splash::show` asks for a `gc16` of all of it—, o sigui que una
    // placa sense `/res/splash` (o amb la imatge d'un moment que no hi és) només netejava **la vista**, i les dues franges del sistema
    // —els quaranta-vuit rengles de dalt i els vint de baix— es quedaven amb la tinta de l'execució anterior, que és el que es veu com una
    // ombra al rellotge i a la ratlla de baix (docs/30, docs/50).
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

  // **I la ràdio, amb el vidre ja fet** (0.191.1, l'amo: *«abort() was called … could not allocate LUT»*): la taula de conversió del
  // panell és **un bloc de 64 KiB de memòria interna** i NimBLE en deixa trenta en un grapat de trossos; amb la ràdio a dalt el bloc més
  // gran que queda no arriba als seixanta-quatre i epdiy crida `abort()` a l'arrencada. El que encén la ràdio és `cfg::start_the_radio`
  // i això és el seu lloc: després del panell i de la imatge del començament, i abans que cap app pugui voler-la (docs/50, docs/75).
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
  // **I els ajustos, llegits per una app** (0.189.13): a page that has to obey a switch —the launcher and `sort apps by
  // usage`— reads what `cfg` prints, and the prompt is the only door that writes one (docs/30, docs/40).
  install_settings_ops();
  // **I la taula de comptadors, per a una pàgina** (0.189.108): `sys.stats()` is how the panel of the settings says what a turn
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
  luabind::set_session_ops(session_ops);
  // **I el port sèrie, que una app pot demanar per a ella** (0.189.20): `serial.claim()`, `serial.release()` i
  // `serial.claimed()` des de Lua, amb el nom de l'app posat aquí (docs/30, docs/50).
  luabind::SerialOps serial_ops = {};
  serial_ops.claim = &serial_claim;
  serial_ops.release = &serial_release;
  serial_ops.claimed = &serial::claimed;
  luabind::set_serial_ops(serial_ops);
  // **I l'aritmètica d'un secret** (0.190.258): `crypto.random`, `crypto.key`, `crypto.seal` i `crypto.open`, que és el que l'app
  // `password` demana al sistema i l'única cosa que li demana. És programari pur —la entropia la porta el PAL— o sigui que totes les
  // bandes la tenen, i per això s'instal·la aquí i no dins d'un `#if` (docs/30, docs/45).
  crypto::boot();
  net::boot(platform);
  // **La càmera, el servei web i l'anunci** (1.1.0): tres portes que només existeixen a la banda que les té, i que s'instal·len
  // sempre perquè una app ho pugui preguntar abans de muntar res (docs/30, docs/47).
  camera::boot();
  web::boot();
  mdns::boot();
  // **I el camí de les tecles de l'aire** (0.190.188): the radio hands the eight bytes of a HID report to this system, and from here they
  // are the same bytes as the wire's —`shell::feed`—, o sigui que el prompt i les apps no han de saber d'on vénen. S'instal·la sempre i no
  // quan algú s'hi lliga: un punter instal·lat no costa res i el camí ja hi és el dia que el teclat truca (docs/30, docs/50).
  bt::set_the_host_sink();
  // **I la ràdio que no hi cabia, tornada a provar aquí** (0.200.70, l'amo: *«Que es torni a intentar arrencar la radio dessitjada. Si no
  // es possible informar que no es pot aixecar.»*): a board that started again so a radio could have the memory tries the same one now,
  // amb el muntanyís de memòria d'una arrencada que encara no ha obert cap pàgina— and it says what happened. **Es diu al registre i prou**
  // (l'amo: «nomes_log»): el paper deu la pàgina de la persona i no un avís, i el registre surt pel port de totes les bandes, amb vidre o
  // sense (docs/30, docs/50, docs/75).
  if (booted == power::BootKind::kSilent) {
    const power::Radio wanted = power::the_radio_we_want();
    if (wanted == power::Radio::kNone) {
      log_printf(pal::kLogWarn, "POWER", "the silent restart came back and the radio it wanted is not written down: nothing to try");
    } else {
      const char* which = (wanted == power::Radio::kBluetooth) ? "bluetooth" : "wifi";
      // **I el commutador torna a dir el que la persona va demanar**: `set_bt_on`/`set_wifi_on` són els mateixos que la targeta dels ajustos,
      // o sigui que el que es restableix no és només la ràdio sinó també el que la pàgina ha d'ensenyar després. La seva resposta no es mira:
      // el que diu és si el commutador ha quedat encès, i això és exactament el que la ràdio acaba de contestar (docs/30, docs/50).
      if (wanted == power::Radio::kBluetooth) {
        (void)cfg::set_bt_on(true);
      } else {
        (void)cfg::set_wifi_on(true);
      }
      // **I el Bluetooth d'aquesta banda pot ser la font de so** (0.200.75): el commutador que s'acaba de tornar a dir encén la ràdio que
      // aquest build tingui, o sigui que el que es mira és la mateixa pregunta que fa `cfg::set_bt_on` i no el servei del teclat, que en
      // aquesta placa no hi és (docs/30, docs/50).
      const bool the_source = a2dp::is_the_bluetooth_radio();
      bool up = (wanted == power::Radio::kBluetooth) ? bt::is_on() : net::radio_is_on();
      if (wanted == power::Radio::kBluetooth && the_source) up = a2dp::is_on();
      if (up) {
        log_printf(pal::kLogInfo, "POWER",
                   "the silent restart paid off: the %s radio is up with the memory of a run that has no page yet", which);
      } else {
        // **I el perquè, que són dues coses molt diferents** (0.200.72): a board without room and a radio that does not answer said the
        // same sentence here, and the owner asked to be told which one it was. El driver és l'únic que ho sap, i el nucli el pregunta
        // després de l'intent (docs/50, docs/75).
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
  // **I la llum del vidre no s'encén si aquesta arrencada és una alarma** (0.190.161, l'amo: *«Quan es desperta d'un deepsleep per alarma
  // no s'ha d'encendre el backlight i tornar a dormir ... Menys que l'app demani "raise"»*): the page of the sleep stays on the glass and
  // the board goes down again, o sigui que el llum espera una pàgina que algú hagi demanat (docs/30, docs/50, docs/60).
  led::boot(platform, (booted == power::BootKind::kSleep) && power::woken_by_an_alarm());
  button::boot(platform);
  // The sensor of the board, on the band that has one: the Lite says it has none and
  // imu.read() answers that, instead of the API being absent (docs/50).
  imu::boot(platform);
  // The air, the same way: the Paper has an SHT30 and the ATOMs have nothing, and env.read() answers
  // which of the two this is (docs/30, docs/50).
  env::boot(platform);
  // **I la ràdio que només escolta** (0.192.49): el SX1262 de la placa, que una app fa servir de monitor. Sense el xip no hi ha
  // cap taula `lora` a Lua, i el servei no fa res (docs/30, docs/50).
  lora::boot(platform);
  // **I el receptor del cel** (0.192.63): el mòdul GNSS de la placa, que no té la línia d'interrupció connectada —el pinmap de la placa
  // només hi porta la UART— o sigui que algú l'ha de llegir a cada volta. Sense el mòdul no hi ha cap taula `gps` a Lua i el servei no
  // fa res (docs/30, docs/50).
  gps::boot(platform);
  // **I la ràdio que envia so** (0.200.75): the A2DP source of the one band that carries Bluedroid. On every other band the platform
  // has no such object, no `a2dp` table reaches Lua and nothing here costs a byte (docs/30, docs/50, docs/80).
  a2dp::boot(platform);
  // **I la lletra escrita a mà** (0.192.71): els dos models del teclat que l'amo demana, que no depenen de cap xip de la placa
  // —una persona els entrena amb l'app i el que hi ha és el que s'ha desat a `/data/handwrite`— o sigui que les portes hi són
  // sempre i la taula `hand` de Lua també (docs/30, docs/90).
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
  // **I la targeta que penja de la franja de baix** (0.192.23): empty for now, and a boot is a glass nobody has touched.
  panel_low::boot();
  // The canvas an app draws on, at the size of the glass **under the bar**, made once and re-made only
  // when the system asks for another size. The board's buffer stays the system's (docs/30).
  ui::boot(platform, bar::height());
  // **La franja es torna a pintar quan la lletra del disc ja hi és** (0.189.57): `bar::boot` painted before `ui::boot` read the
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
  // **I el terminal del cable, abans del primer prompt** (0.190.222, l'amo: *«Vull una migració completa de la shell a aquest terminal
  // serie»*): si aquesta consola en pot tenir, és qui edita la línia d'aquí endavant —cursor, fletxes, historial i tabulador— i el tauler
  // de noms és el del shell. Una consola que no en pot tenir (l'emulador, una placa on el controlador no arrenca) contesta que no i el
  // shell es queda amb el seu editor: **el camí de bytes no desapareix, o una placa sense terminal es quedaria sense prompt** (docs/30,
  // docs/50, docs/85).
  {
    pal::IConsole* the_console = pal::system().console();
    if (the_console != nullptr) {
      uint8_t name_count = 0;
      const char* const* names = shell::command_names(name_count);
      if (the_console->start_the_terminal(names, name_count)) {
        log_printf(pal::kLogInfo, "CONSOLE", "the shell is on the terminal of the console component");
        // **I l'historial que la sessió de l'última vegada va deixar, aquí** (0.190.236): el terminal ja és qui edita la línia, i `linenoise`
        // reclama la llista abans que cap prompt es torni a dibuixar (docs/30, docs/50).
        shell::load_the_history();
      }
    }
  }
  // **La cua de les ordres, abans que la shell pugui demanar-ne cap** (0.190.244): the shell of the board is a task of its own and what it
  // asks the turn for waits here, mutex-protected because two tasks touch it (docs/50).
  orders::make_the_queue();
  g_turn_lock = pal::make_lock();
  shell::start();
  // **I la tasca de la shell ABANS que res del que pinta** (0.190.246, l'amo: *«La gràcia d'executar-lo en una tasca separada era precisament
  // per evitar aquests bloquejos. Fes el favor de llençar abans la Shell i després la HOME_APP del #define»*). El que va veure a la T5S3: el
  // port contestava els registres de l'`epdiy` —`diff: 17ms, draw: 352ms, total: 374ms` per pàgina— i el prompt no hi era enlloc, perquè la
  // tasca encara no havia nascut: la 0.190.244 la creava **al final** de l'arrencada, i una arrencada en aquesta placa són segons de pintar.
  // Ara neix tot just després que la shell tingui el seu estat i abans de les alarmes, de l'app de la sessió i de la pàgina de casa, o sigui
  // que el port és viu mentre el vidre treballa: les línies que arribin mentre l'arrencada encara va es queden a la cua (`kernel/orders`) i
  // el torn les fa al primer `poll` (docs/30, docs/50). Una línia que arriba dins d'un `draw` de quatre-cents mil·lisegons no ha d'esperar
  // que el vidre hagi acabat per existir.
  if (shell::start_the_task()) {
    log_printf(pal::kLogInfo, "CONSOLE", "the shell listens in its own task");
  }
  // **I la resta de l'arrencada amb el pany del torn a la mà** (0.190.246): la tasca de la shell ja és viva, o sigui que el seu eco pot
  // entrar —`feed` dona la tecla a l'intèrpret i a la caixa que té el focus— mentre l'arrencada encara arrenca apps i pinta pàgines. El que
  // toca el vidre i l'intèrpret es fa amb el mateix pany que el torn fa servir, i el que una persona escrigui mentrestant espera a la cua
  // fins al primer `poll`, que és on el torn les executa (docs/30, docs/50).
  TurnGuard the_boot_has_the_turn;
  // **Les alarmes que van tocar mentre la placa no hi era es fan abans que cap pàgina torni** (0.189.175): a board that wakes
  // from a deep sleep is a board that boots, and the session app used to come back *before* the queue was looked at, o sigui
  // que la finestra de la mostra es refusava i la nit sencera es perdia. Amb el vidre buit la finestra és la de sempre, i
  // l'app que la persona hi tenia torna després (docs/60, docs/90).
  deliver_alarms();
  // **I un despert per una alarma no és un despert per a una persona** (0.189.182, l'amo: *«un gestor que permeti arrencar sense
  // canviar res de la pantalla, executar l'app amb les dades de l'alarma, esperar a que acabi i tornar al deepsleep»*): si el que
  // ha despertat la placa és el rellotge del xip —i l'alarma no ha demanat ningú amb `raise`—, el que ha vingut a fer-ho ja està
  // fet (les finestres de dalt), el vidre té la imatge del son i la pàgina de la persona espera. El pany i la casa no s'obren, i
  // el bucle la torna a dormir al primer torn (docs/60, docs/90).
  const bool for_an_alarm = (power::boot_kind() == power::BootKind::kSleep) && power::woken_by_an_alarm() &&
                            !shell::app_running();
  if (for_an_alarm) {
    log_printf(pal::kLogInfo, "POWER", "nothing to paint: the board came back for an alarm and goes down again");
  } else {
    // **I quan hi ha pàgina, la llum sí** (0.190.161): a `raise` has put an app in front, the session is coming back or a person is
    // here, i el vidre s'il·lumina amb el nivell que la persona va triar —que la 0.190.161 li havia deixat a zero perquè venia d'una
    // alarma— (docs/30, docs/60).
    led::the_glass_is_wanted();
  }
  // Last, because it speaks to the console and may bring an app back: a board that wakes from a deep
  // sleep is a board that boots, and the session record is what makes the app come back where it was
  // (docs/90).
  power::boot(platform, for_an_alarm);

  // **I el topall de l'arrencada ja no es demana aquí** (0.192.5): the mount, the panel, the settings, the picture of the boot, the radio
  // and the alarms —the heaviest second of this system— happen **abans** de `power::boot`, i el que queda després és `lock::boot()`, una
  // línia a la cua de comandes i res més: la pàgina de casa demana la seva pròpia finestra quan arrenca (`run_app`, *an app is starting*).
  // O sigui que aquest `hold_cpu` pujava el rellotge, escrivia dues línies —`cpu 240 MHz from 80 (boot)` i la tornada— i no cobria cap
  // feina (l'amo, amb la primera al registre: *«que collons es això?»*) (docs/50, docs/60).

  // **The app the settings call home** (0.119.0): a board that has one comes up showing that page instead of the
  // prompt —a launcher, a clock, the page a person wants to see—. It goes last and only when nothing came back,
  // because the session record is the more precise answer (a board that went to sleep inside an app returns to that
  // app and not to the launcher) and a home app never starts on top of anything. A name that is not on the disk is a
  // line in the log and the prompt: a boot that insists on an app that is not there is a boot loop nobody asked for
  // (docs/30, docs/40, docs/90).
  // **I la pàgina del pany és la primera** (0.189.159, l'amo: *«Arrenca abans el lock i després si hi ha home definida l'arrenques
  // desde device_lock»*): el commutador de `cfg.lock_on` i l'app que `cfg lock` nomena decideixen si el vidre s'obre tapat. Si
  // sí, **la targeta del pany és la del començament** i la casa no s'arrenca aquí —la demana la mateixa pàgina del pany quan
  // s'obre (`device_lock` llegeix `cfg home`)—, perquè una casa que s'arrenca darrere la cortina és una casa que no hi és quan
  // la cortina s'aixeca (docs/30, docs/40, docs/60).
  const char* lock_page = (for_an_alarm) ? nullptr : lock::boot();

  // **El nom que entra a la cua és el que la placa obre** (1.1.19): `cfg::home_app()` pot ser un nom desat que aquesta placa no té, i
  // la línia del registre deia `*about (asked to the queue)` mentre la pàgina que pujava era una altra (docs/30, docs/40).
  const char* home = shell::the_home_that_opens();
  bool home_asked = false;
  if (lock_page == nullptr && home != nullptr && home[0] != '\0' && !for_an_alarm && !app_running()) {
    // **I la pàgina de casa, la demana la shell** (0.190.247, l'amo: *«Mira que és fàcil tu!, shell fa "run home_eink &" només entrar i
    // santes pàsques!»*): the boot does not start it any more. It writes `run <LUNOK_HOME_APP> &` to the queue of commands and the turn runs
    // it —el mateix camí que una línia escrita a mà—, o sigui que la pàgina del sistema arriba **després** de l'arrencada, amb el cable ja
    // viu, i al darrere del prompt (`&`). El que es deixa enrere: **la imatge de l'error** d'una placa que no troba la seva app, perquè el
    // que la diu ara és el `run` mateix al cable; la pàgina del pany (`device_lock`) la demana ella quan s'obre, com sempre (docs/30, docs/40).
    // **I el que contesta aquesta porta és la veritat del moment** (0.190.250): `false` vol dir que la pàgina no hi és o que la cua no la
    // va prendre —davant d'una arrencada, la primera—, o sigui que la línia del registre és la que sempre era (docs/30, docs/40).
    // **La resposta es llegeix sempre** (1.0.0): era una variable per al cartell del mig, que només existeix amb vidre, i a una banda
    // sense panell quedava assignada i sense llegir —l'avis del compilador per una cosa que el registre sí que necessita— (docs/30).
    home_asked = shell::ask_for_the_home_app();
    log_printf(home_asked ? pal::kLogInfo : pal::kLogWarn, "HOME",
               home_asked ? "%s (asked to the queue)" : "no app '%s' on this disk; the prompt is yours", home);
  }

#if LUNOK_GLASS
  // **I el cartell del mig no es queda mai sol** (0.200.70): the sign of a silent restart waits for the page that takes it away —the
  // `gc16` that `shell::run_app` pays when the glass is still asleep—, o sigui que una arrencada que no torna cap pàgina (ni sessió, ni
  // app de casa, ni pany) deixaria una persona llegint `Please wait` per sempre. Aquí es mira el que hi ha després del restabliment i, si
  // no ve cap pàgina, el vidre es desperta i es renta sencer: el cartell se'n va amb la tinta vella (docs/30, docs/50).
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

  // **I el sistema carregat treballa a la velocitat de repòs** (0.179.38): the boot is one window and the home app is part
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

// **Els dos comptes de la volta** (0.189.85), llistats per `stats`: quants torns venen d'un esdeveniment i quants de l'espera
// que s'ha esgotat.
uint32_t g_turns_with_event = 0;
uint32_t g_turns_on_timeout = 0;
void turns(uint32_t& with_event, uint32_t& on_timeout) {
  with_event = g_turns_with_event;
  on_timeout = g_turns_on_timeout;
}

void poll() {
  if (!g_running) return;
  // **El primer torn, mesurat un sol cop**: és el que diu quant queda després que l'app del davant hagi fet el seu primer torn (docs/75).
  static bool said_the_first_turn = false;
  if (!said_the_first_turn) {
    said_the_first_turn = true;
    say_the_stack("the first turn");
  }
  // **Un torn sencer amb el pany a la mà** (0.190.244): the shell of the board executes its lines in another task, o sigui que el torn i la
  // shell es fan la tornada i cap dels dos no troba la pissarra a mitges (docs/30, docs/50).
  TurnGuard the_turn_is_mine;
  // **I el reinici que una ràdio va demanar, pres aquí** (0.200.70): the driver said the radio did not fit in the memory, and this is the
  // first turn that can act on it —no Lua call is in flight here and the lock is in this hand—. `reboot_silently` paints the sign, writes
  // the page down and never comes back: the boot that follows brings the page and tries the radio again (docs/30, docs/50, docs/75).
  // **I el torn s'acaba aquí**: a la placa el xip ja no hi és; en un amfitrió que segueix el procés, el que queda d'aquest torn tornaria a
  // pintar sobre el cartell del mig (docs/30, docs/85).
  // **Not an `if` with a declaration**: the emulator's band is built with the language of its own, i `if (x; y)` no hi és (docs/85).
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
  // **I la mà mana sobre la becaina** (0.190.71): the turn is ten milliseconds when the board has a key or a glass, i el que pot esperar
  // és **el que un dit no nota**: quaranta mil·lisegons si la placa dorma entre voltes, deu si no. La 0.190.70 va deixar l'espera en un
  // segon i el tàctil es va morir de latència; la 0.190.72 la va deixar en quaranta i es va morir igual —perquè el que el matava no era
  // l'espera sinó la línia del panell que la becaina deixava girada (0.190.74, `touch::rearm`)— (docs/30, docs/50, docs/95).
  bool hand = button::available();
#if LUNOK_GLASS
  hand = hand || touch::available();
#endif
  if (hand) {
    const int32_t most = (power::nap_on() && power::can_nap()) ? power::nap_slice_ms() : kInputPeriodMs;
    if (wait > most) wait = most;
  }

  // **Què ha despertat la volta** (0.189.85): a turn that came back because something happened and a turn that came back
  // because its ten milliseconds were over are two different lives for the board, and the wait is measured apart from the
  // work so that «the loop costs eighteen milliseconds» stops being a number nobody can take apart (docs/95).
  pal::Event ev;
  bool woke = false;
  {
    meter::Scope waiting(meter::kQueueWait);
    // **Esperar, o deixar que el xip dormi?** (0.190.63, l'amo: *«[X] Light sleep instead of wait. Aplica lightSleep allá on puguis»*;
    // 0.190.178, *«activem el lightsleep automàtic d'idf»*). La volta del nucli espera pel que hi hagi a la cua fins a un segon quan no
    // hi ha cap app, i tenir el processador despert per fer-ho és el corrent més fàcil d'estalviar: `open_the_sleep` obre les portes de
    // la placa —una tecla, el dit i la consola— i **deixa que la gestió de potència adormi el xip dins del `pop`**, que és qui sap
    // quant falta pel proper temporitzador i qui compensa el tick quan el xip s'ha aturat. Torna zero quan aquesta volta no s'ha de
    // dormir —el commutador apagat, un dit a sobre, el port en ús o cedit, una placa que no en sap— i llavors l'espera és exactament la
    // d'abans (docs/50, docs/60, docs/95).
    const int32_t napping = power::open_the_sleep(wait);
    const int64_t waited_from_ms = pal::system().millis();
    // **I mentrestant la pissarra no és de ningú** (0.190.244): an espera d'un segon amb el pany a la mà seria una tecla que espera un segon,
    // o sigui que el torn el deixa anar just el temps que no té res a fer i el torna a prendre quan el que arriba és feina seva (docs/30, docs/50).
    give_the_turn();
    woke = pal::system().queue()->pop(ev, (napping > 0) ? napping : wait);
    take_the_turn();
    power::close_the_sleep(pal::system().millis() - waited_from_ms);
    power::note_the_nap_end(woke);
    // **I la línia del panell no es pregunta aquí** (0.200.55): the nap arms that GPIO as a level wake and the chip leaves it that way,
    // and without the restore the glass answers nothing after the first nap —which is exactly what happened twice on the Paper—
    // (docs/50). It is asked from `power::close_the_sleep` and `power::request_sleep` (`power::the_glass_has_woken_up`), which are the
    // exits of **all three** light sleeps and not just this one; the gate that lived here —only with *Wake on touch* on— is what left
    // the panel with the interrupt of a nap it never undid (l'amo: *«el panell tàctil no respon després d'un sleep a vegades»*).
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

  // **La càmera que ningú no vol i els intents dolents d'una clau** (1.1.0, docs/47): el sensor s'adorm quan fa estona que no el
  // demana ningú —la cel·la de la TimerCamera és de 270 mAh— i el client que ha encertat malament tres cops torna a poder
  // provar quan passa la seva estona. Dos rellotges i dues comparacions per torn.
  {
    const int64_t now = pal::system().millis();
    camera::tick(now);
    web::tick(now);
  }
  // **El nivell de la bateria, cap a qui l'escolti per BLE** (0.196.0): the radio cannot read a gauge —que és del nucli— i el servei de la
  // bateria vol un número que canvia poc: es llegeix cada deu segons i només es diu quan ha canviat, o sigui que el que costa en un torn
  // és un rellotge i una comparació (docs/30, docs/50). Una lectura d'un indicador és una conversa amb un xip, i per això no va a cada
  // torn.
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
  // **I un vidre que es va quedar sense pagament es paga aquí** (0.192.30): the whole glass belongs to the app that asked for it
  // and it goes with that app. A page that ended by a road the shell does not see —an error, a page the kernel replaced— left the
  // next one with the whole glass: the bar was old ink and every finger on its rows went to the page, o sigui que les dues
  // targetes del sistema eren mortes i res al vidre ho deia (l'amo: *«No es despleguen el panells de sistema»*) (docs/30).
  ui::give_back_a_stray_glass();
  // **And the hand of the panel** (0.179.22): a drag down from the bar pulls the card of the system out, and while it is out
  // the gestures the panel did not take are nobody's —the app under it never learns that the panel exists— (docs/30).
  // **I la mà de la targeta de baix, abans que la de dalt** (0.192.23): the card that is out has the first word on the gesture that closes
  // it, and that is what stops one drag from closing the top card and opening the bottom one at the same time. With nothing out, each one
  // reads its own strip and there is no gesture that opens both.
  panel_low::poll();
  panel::poll();
#endif  // LUNOK_GLASS

  // **I la pantalla que es tapa, entre torns** (0.189.150): the counter of the idle minutes and the page a sleep owes. It goes
  // here and not inside the sleep or inside a hook because starting an app closes the one in front, and that is a thing the
  // kernel does between turns and never from the middle of somebody's call (docs/30, docs/60).
  lock::poll();

  // **L'APP NO CORRE MENTRE LA TARGETA DEL SISTEMA ÉS A SOBRE** (0.179.42): the card hangs from the bar, the fingers on it
  // are the panel's and the ink of the page under it is held, so the turn of the app is a turn under a page that nobody is
  // looking at —and the one way an app could end the card by itself—. The owner asked for it in one sentence: *«un cop el
  // desplegable es a la pantalla l'app es queda en pausa … Es deixa com estava i es resumeix l'execució de l'app lua»*. The
  // coroutine of the app is suspended between turns anyway, so what a pause costs is its next turn and nothing else: the
  // alarms, the light, the network and the prompt keep running, and the app goes on from where it was the moment the card
  // goes (docs/30, docs/50).
#if LUNOK_GLASS
  const bool the_card_is_out = panel::open() || panel_low::open();
  // **I LA BANDA DEL TECLAT TAMPOC NO DEIXA CÓRRER L'APP** (l'amo: *«Quan el teclat o un panell desplegable del sistema
  // estàn funcionant, l'app està en PAUSA»*, i el dia que es va fer: *«pausa dura, només s'actualitza la caixa de text»*).
  // The band is the system's and so is every pixel it puts on the glass, o sigui que un torn de l'app sota la banda és un
  // torn que no ha demanat ningú —i una app que anima es passaria la vida pintant sota una persona que està escrivint—.
  // El que continua passant mentre la banda és a sobre: les tecles (que són del nucli i escriuen a la caixa), el bloc del
  // cursor que parpelleja, la caixa que es repinta amb el que hi ha escrit i `on_resize`, que és una crida del sistema amb
  // la coroutine suspesa i no un torn (docs/30, docs/90).
  // **Una banda que és el paper d'una pàgina no la posa en pausa** (1.1.79, l'amo: *«el botó next no fa res»*): the game of the band
  // reads what the band has read and paints its own page between two letters, o sigui que una pàgina que ha dit `kb.keep` ha de
  // seguir girant amb la banda a sobre —el que la pausa protegix és una app animant-se davall d'un teclat que algú està fent
  // servir, i ací el teclat és el joc— (docs/30, docs/90).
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

  // **I un son profund que ha estat una arrencada del xip acaba el torn aquí mateix** (0.190.68): a la placa la crida no torna mai, o
  // sigui que res del que ve després d'aquest punt s'executaria; a l'emulador el procés segueix viu i el que queda del torn seria feina
  // d'un run que ja no hi és —una barra pintada, el cursor d'una app tancada, un byte de consola donat a un intèrpret que ha deixat de
  // ser-hi—. El `kernel::boot` el fa qui porta l'executable, que és el que fa el xip sol (docs/50, docs/60, docs/85).
  if (power::the_chip_restarted()) return;

  // **Qui llegeix la consola** (0.190.244): on the board the shell is a task of its own and the line, the bytes and the prompt are hers,
  // o sigui que el torn no mira el port; al PC no hi ha tasca i el torn serveix la consola com sempre, amb un sol camí per volta i mai tots
  // dos, o la meitat de les tecles anirien a un editor i l'altra meitat a l'altre (docs/30, docs/50, docs/85).
  if (!pal::tasks_are_here()) shell::serve_once(0);
  // **I les comandes que la shell ha llegit es fan aquí** (0.190.245, l'amo: *«tota execució amb "run ...." o "comanda" ha d'executar-se al fil
  // de sistema»*): the shell only reads and echoes, o sigui que cada línia acabada espera a la cua i el torn l'executa al començament de la
  // volta, on viuen el vidre i l'intèrpret (docs/30, docs/50).
  shell::carry_out_the_orders();
  // **I un `deepsleep` escrit al prompt és el mateix que la baixada de la política** (0.190.68): la línia ha adormit el xip, o sigui que
  // el que queda del torn —l'app, el cursor, la barra— seria feina d'un run que ja s'ha acabat i el torn s'acaba aquí (docs/50, docs/60).
  if (power::the_chip_restarted()) return;

  // The app gets its turn after the events and the console, so a byte that has
  // just arrived is already queued when it wakes up. **And it does not get it while the card of the system is out**
  // (0.179.42, the pause above): the coroutine waits, the hooks wait, and the page under the card is left as it was.
  // **Ni mentre la banda del teclat és a sobre**: the band is a page of the system as much as the card is, i una app que
  // segueix girant sota ella és una app gastant la placa per a ningú (l'amo: *«l'app està en PAUSA»*, docs/30, docs/90).
  if (!the_card_is_out && !the_band_is_up) shell::poll_app();
  // **I la sessió del cable, que tanca sola** (0.190.184): five minutes without a byte is a person who is not there, and the session closing
  // is what lets the chip sleep again (docs/30, docs/60).
  shell::poll_idle();

  // **The caret of the keyboard blinks without the app** (0.92.0): the block of the box the keys go to is turned here,
  // between turns, and the box is painted with a `du`; an app that only waits still has a cursor (docs/30, docs/90).
  // **And a card over the page means no caret** (0.179.42): the ink belongs to a page nobody is reading.
  if (!the_card_is_out) luabind::caret_poll();

  // **Y EL QUE DEU LA BANDA TAMPOC NO ESPERA L'APP** (0.179.36): `MAY` and `123` change the band and nothing of the page,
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
  // **I una ràdio que algú va deixar escoltant** (0.192.49): el xip en recepció gasta mil·liampers i l'única cosa que pot
  // preguntar per un paquet és l'intèrpret, o sigui que si no n'hi ha el torn el posa en repòs i ho diu una vegada.
  lora::poll();
  // **I el to que no ha de sonar en un saló buit** (0.200.75): una app que mor sense parar-lo deixaria l'altaveu xiulant fins que
  // algú desendollés la placa (docs/30, docs/50).
  a2dp::poll();
  // **I el cel, a cada volta** (0.192.63): llegir el que el receptor tingui no espera ningú —el que hi hagi a la UART és el que es llegeix—,
  // i és l'única manera de saber que ha arribat una frase en una placa on el mòdul no avisa (docs/30, docs/50).
  gps::poll();

  // **I el torn del vidre** (0.190.140): un panell que ha de baixar les seves tensions quan ningú no hi pinta. És una línia per volta i el que
  // fa és mirar el rellotge (docs/50).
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
#endif  // LUNOK_GLASS

  // A moment of the system that ended gave the app its light back, and the app may have changed
  // its mind while the light was not its own: `on_light()` is the one turn it gets to redraw
  // (docs/30). It runs between turns, with the app's coroutine suspended, like every hook.
  if (led::released() && luabind::running()) luabind::call_hook("on_light");

  // **I la llista d'apps que ha canviat** (0.189.23): the same place as `on_light`, and for the same reason — it is a hook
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

// **El pany del torn, fora de l'anonimat** (0.190.244): les tres portes les declara `kernel/kernel.h` i les crida la shell, que viu en una altra
// tasca —una funció dins de l'anonimat té enllaç intern i el que hi hauria és un `undefined reference`—, i el pany el fa l'arrencada amb el de
// la cua de les ordres (docs/30, docs/50).
pal::Lock the_turn() { return g_turn_lock; }
void take_the_turn() { pal::take_lock(g_turn_lock); }
void give_the_turn() { pal::give_lock(g_turn_lock); }

}  // namespace kernel
