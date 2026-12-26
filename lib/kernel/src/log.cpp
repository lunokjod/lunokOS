#include "kernel/log.h"

#include "luabind/luabind.h"

#include <stdarg.h>
#include <stdio.h>

#include <string.h>

#include "hal/civil.h"
#include "hal/hal.h"
#include "hal/log.h"
#include "kernel/cfg.h"
#include "kernel/led.h"
#include "kernel/meter.h"
#include "kernel/serial.h"
#include "kernel/shell.h"

#include "pal/pal.h"

// **Whether this board has extra memory** (0.192.95): the board's build says so (the three boards with PSRAM), and on a board that has none the
// reserve ring of the `.bss` is the only one there will be. `LUNOK_EXTRA_MEMORY` is 1 in the builds of a board with PSRAM and 0 here
// (docs/50, docs/75, docs/80).
#ifndef LUNOK_EXTRA_MEMORY
#define LUNOK_EXTRA_MEMORY 0
#endif

namespace kernel {
namespace {

// **Four kilobytes since 0.192.95** (the owner: *«Widen the log to 4Kb»*): twice the lines in the same block, which on a PSRAM of seven
// megabytes is nothing and in a diagnosis is half an afternoon (docs/30, docs/75).
//
// **And one kilobyte on the three boards of the ATOM** (0.200.75, the owner: *«the log ring on the m5-atom series(lite/bluedroid/matrix) has to be
// 1kb not 4»*): four kilobytes are free on a board with PSRAM —they are not even DRAM, they come from `extra_memory()`— and on a chip of
// 327 KB with no extra memory they are a block the log keeps forever. The number is said by the environment (`-DLUNOK_LOG_RING_BYTES`) and not
// by a `#ifdef` of a board: the half that decides is the same one that decides whether there is extra memory, and a new board only has to say
// its figure in `platformio.ini` (docs/30, docs/75, docs/80).
#ifndef LUNOK_LOG_RING_BYTES
#define LUNOK_LOG_RING_BYTES 4096
#endif
const size_t kRingBytes = LUNOK_LOG_RING_BYTES;
// **The line of the ring is the line of the formatter** (0.189.139): a hundred and ninety-two, the one `hal::logf` writes, or a line
// that fits there would be cut here a second time (docs/30).
const size_t kLineBytes = 192;

// **The log lives in the extra memory and not in the one for life** (0.190.166, the owner: *«sure static things we do not need because we can
// make it dynamic with psram»*): two kilobytes of DRAM for a text a person reads and nobody goes through in a hurry, so the block
// is asked of the same `pal::extra_memory()` as the faces and the images —PSRAM on the boards that have it— and what is left here is a reserve
// ring for a board with no extra memory. What the board gains is **1536 bytes of DRAM** and what it does not lose is a single line: where there is PSRAM
// the ring is the usual one (docs/30, docs/75).
// **The static reserve is only there on the boards with no extra memory** (0.192.95, the owner: *«what is g_fallback? is it ours? a reserve of
// what? If it is static I do not want it compiled on the boards with PSRAM»*). It is ours: it is the ring of 512 bytes in `.bss` that is used
// when the big block cannot be had. On a board with PSRAM those five hundred bytes are a block nobody wants and they are **not
// compiled** (`LUNOK_EXTRA_MEMORY`); on a board without (the ATOMs), they are the only ring there will be, because there the RAM is what it is
// (docs/30, docs/75, docs/80).
#if !LUNOK_EXTRA_MEMORY
const size_t kRingFallbackBytes = 512;
char g_fallback[kRingFallbackBytes];
#endif
// **The ring may not exist** (0.192.95): on a board with extra memory the block is asked for and, if it cannot be had, the log **has no
// ring** —the lines go to the mirror and that is it— instead of having a small one that would lie about how many lines there are. `mem` says so
// with a zero (docs/30, docs/75).
char* g_ring = nullptr;
size_t g_ring_bytes = 0;
size_t g_head = 0;   // next byte to write
size_t g_count = 0;  // bytes currently stored
bool g_echo = false;
// **The threshold, and the one by default is the usual one** (0.190.89): `Debug`, that is everything the system has ever written.
pal::LogLevel g_level = pal::kLogDebug;

// **The log is plain text** (0.190.92, the owner: *«take the ANSI texts out of the code»*): the line goes to the port as the
// formatter has formatted it, with no escape code. The level is there —`[E]`, `[W]`, `[I]`, `[D]`—, which is what a person reads and what a
// search finds (docs/30).
// **The colour of the level, from the 256 table** (0.190.229, the owner: *«I want an ANSI monitor terminal of 256 colours and that it shows inside the fucking
// vscode»*): the `[E]`, the `[W]` and the `[I]` are what a person looks for with the eyes in a pile of lines, and painting them is what makes the
// log readable. The numbers are from the 256 palette: **196** the red of failure, **214** the amber of warning, **41** the green of information
// and **244** the grey of debug; the `[D]` is never painted when the line is a trace of a level that is already usually filtered. **And the colour is a
// layer and not a write**: first the line is filtered (which takes out whatever it carries when `ansi off`) and then the house colour is put, and
// that is why the filter and the colour never fight (docs/30, docs/50, docs/85).
const char* level_colour(char letter) {
  switch (letter) {
    case 'E': return "\033[38;5;196m";
    case 'W': return "\033[38;5;214m";
    case 'I': return "\033[38;5;41m";
    case 'D': return "\033[38;5;244m";
    default: return nullptr;
  }
}

// **When it happened** (26/12/2026, the owner: *«els logs no tenen data i hora amb milisegons ?»*): every line that goes into the ring
// starts with the local date and hour —`26/12 18:07:39.123`—, the epoch of the board plus the zone of the settings (`cfg::offset_minutes`,
// the same pair the bar and `time.date()` use). **A board that has never been set has no day**: the stamp is then the milliseconds since
// the boot (`+123456ms`), which orders the lines anyway and does not invent an hour of 1970. The buffer is the widest of the two stamps
// plus its space, and the line that is cut by the formatter is never cut here (docs/30, docs/50).
const size_t kStampBytes = 20;
hal::IPlatform* g_platform = nullptr;

size_t stamp_of_now(char* out, size_t cap) {
  if (out == nullptr || cap < 8) return 0;
  hal::IClock* clock = (g_platform != nullptr) ? g_platform->clock() : nullptr;
  const int64_t epoch_ms = (clock != nullptr) ? clock->epoch_ms() : 0;
  if (epoch_ms <= 0) {
    const int written = snprintf(out, cap, "+%lums ", static_cast<unsigned long>(meter::uptime_ms()));
    return (written > 0 && static_cast<size_t>(written) < cap) ? static_cast<size_t>(written) : 0;
  }
  const int64_t local_ms = epoch_ms + static_cast<int64_t>(cfg::offset_minutes()) * 60000;
  int year = 0;
  int month = 0;
  int day = 0;
  int hour = 0;
  int minute = 0;
  int second = 0;
  hal::epoch_ms_to_civil(local_ms, year, month, day, hour, minute, second);
  int millis = static_cast<int>(local_ms % 1000);
  if (millis < 0) millis += 1000;
  const int written = snprintf(out, cap, "%02d/%02d %02d:%02d:%02d.%03d ", day, month, hour, minute, second, millis);
  return (written > 0 && static_cast<size_t>(written) < cap) ? static_cast<size_t>(written) : 0;
}

// The line as the ring keeps it: the stamp and then what the formatter wrote (newline included). Zero when there is no room for it.
size_t with_the_stamp(char* out, size_t cap, const char* line, size_t len) {
  if (out == nullptr || line == nullptr || len == 0) return 0;
  const size_t stamp = stamp_of_now(out, cap);
  if (stamp == 0) return 0;
  const size_t room = cap - stamp;
  const size_t take = (len < room) ? len : room;
  memcpy(out + stamp, line, take);
  return stamp + take;
}

// The first `[X]` of the line, which is the level: the stamp of the hour goes before it, so the line is walked and not assumed.
const size_t kNoLevel = static_cast<size_t>(-1);
size_t level_at(const char* text, size_t len) {
  for (size_t i = 0; i + 2 < len; ++i) {
    if (text[i] != '[' || text[i + 2] != ']') continue;
    if (level_colour(text[i + 1]) != nullptr) return i;
  }
  return kNoLevel;
}

void write_line(pal::IConsole* console, const char* line, size_t len) {
  if (console == nullptr) return;
  // **And the line of the log goes through the same filter as the rest** (0.190.226, the owner: *«every line that has to go to the client through the
  // terminal will be filtered»*): the log is plain text since 0.190.92 and what the filter takes out is what somebody has put there on top. The
  // buffer is one line of the ring with its stamp (docs/30, docs/50).
  char text[kLineBytes + kStampBytes];
  const size_t used = shell::filter_ansi(line, len, text, sizeof(text));
  // **The level, painted only if the session speaks codes**: `[E]` and that is it, three characters, because the rest of the line is what a person reads
  // and the colour must not dye it all. What is before the level —the stamp of the hour— is paper (docs/30, docs/85).
  const size_t at = level_at(text, used);
  const char* const colour = (at != kNoLevel && shell::ansi_on()) ? level_colour(text[at + 1]) : nullptr;
  if (colour == nullptr) {
    console->write(text, used);
    return;
  }
  if (at > 0) console->write(text, at);
  console->write(colour, strlen(colour));
  console->write(text + at, 3);
  static const char kReset[] = "\033[0m";
  console->write(kReset, sizeof(kReset) - 1);
  console->write(text + at + 3, used - at - 3);
}

void append(const char* data, size_t len) {
  if (g_ring == nullptr || g_ring_bytes == 0) return;
  for (size_t i = 0; i < len; ++i) {
    g_ring[g_head] = data[i];
    g_head = (g_head + 1) % g_ring_bytes;
    if (g_count < g_ring_bytes) ++g_count;
  }
}

// **The ring is where a line from a driver lands too.** The drivers do not depend on the kernel —they
// cannot, the arrow goes the other way— so they format their line and hand it to this sink, installed
// when the log comes up (docs/30, docs/50).
// **The line goes to the ring and, if the mirror is open, to the serial port** (0.179.55): a single place for the three doors —the
// driver, the `log_printf` and the sentence—, because the serial port is a copy of the log and not a second output. The order is
// this one and not the other way round: first the ring and then the copy, so a page the port refuses does not leave the log without
// the line (docs/50).
// **A line below the threshold does not even reach the ring** (0.190.89): the level is the second byte of the line (`[D]`, `[I]`, `[W]`,
// `[E]`), which is the shape `vformat_log` gives to every line of the system; a line that does not have this shape is a sentence of
// `log_say` and always passes, because a sentence is an answer to a person and not a trace (docs/30, docs/50).
bool below_the_level(const char* line, size_t len) {
  if (line == nullptr || len < 3 || line[0] != '[' || line[2] != ']') return false;
  uint8_t at = 0;
  switch (line[1]) {
    case 'D': at = pal::kLogDebug; break;
    case 'I': at = pal::kLogInfo; break;
    case 'W': at = pal::kLogWarn; break;
    case 'E': at = pal::kLogError; break;
    default: return false;
  }
  return at < static_cast<uint8_t>(g_level);
}

// **The wire only receives what is a failure** (0.190.185, the owner: *«make the log not be sent to the serial. that is what the
// log command is for»*): the mirror is shut on the wire, so the lines of a session are read with `log` or followed with `log
// follow`. A `[E]` still goes out, and out of turn: the board that cannot reach its prompt has no shell to ask, and the
// wire is the only window left (docs/30, docs/60).
bool a_failure(const char* line, size_t len) {
  return line != nullptr && len >= 3 && line[0] == '[' && line[1] == 'E' && line[2] == ']';
}

void emit(const char* line, size_t len) {
  if (below_the_level(line, len)) return;
  char stamped[kLineBytes + kStampBytes];
  const size_t put = with_the_stamp(stamped, sizeof(stamped), line, len);
  append((put > 0) ? stamped : line, (put > 0) ? put : len);
  // **And while the port is lent, the mirror keeps quiet** (0.189.20): `serial::console()` is nullptr and `write_line` already knows
  // what to do with a console that is not there; the ring keeps the line, so `log` still has it when the port comes back
  // (docs/30, docs/50). The mirror hears the same line the ring has, stamp included.
  if (g_echo || a_failure(line, len)) write_line(serial::console(), (put > 0) ? stamped : line, (put > 0) ? put : len);
}

// **And the door of the lines that are not filtered** (0.190.114): the ring and the mirror, without the level in the middle —what a person
// has just asked for is not a trace (docs/30, docs/50).
void emit_anyway(const char* line, size_t len) {
  char stamped[kLineBytes + kStampBytes];
  const size_t put = with_the_stamp(stamped, sizeof(stamped), line, len);
  append((put > 0) ? stamped : line, (put > 0) ? put : len);
  if (g_echo) write_line(serial::console(), (put > 0) ? stamped : line, (put > 0) ? put : len);
}

void sink(const char* line, size_t len) { emit(line, len); }

}  // namespace

void log_set_platform(hal::IPlatform* platform) { g_platform = platform; }

void log_init() {
  // **And the big ring, if the board has it** (0.190.166): the block is asked once, so that a board with no PSRAM keeps the reserve one and
  // does not say it twice; the one that has it, the usual one (docs/30, docs/75).
  //
  // **And it is asked for with a mark** (0.192.95, the owner: *«Ask for it with a mark»*): the ring is the system's and the books have to say so —until now the
  // row said `nobody`— (docs/30, docs/75).
  if (g_ring == nullptr) {
    pal::MemoryTag who_asks(pal::kMemoryKernel);
    if (void* block = pal::extra_memory().allocate(kRingBytes, true)) {
      g_ring = static_cast<char*>(block);
      g_ring_bytes = kRingBytes;
    }
#if !LUNOK_EXTRA_MEMORY
    else {
      // **The reserve, where there is no big house**: a board with no extra memory has no big block to ask for, and what is left is the ring of the
      // `.bss` (docs/30, docs/75).
      g_ring = g_fallback;
      g_ring_bytes = sizeof(g_fallback);
    }
#endif
  }
  g_head = 0;
  g_count = 0;
  // **The mirror is of the console that is not the wire** (0.190.185, the owner: *«make the log not be sent to the serial»*): when the console
  // is an emulator or the glass, the lines that say what the board has found are the diagnosis and are seen on their own; on the serial port
  // they are noise in the middle of what a person writes and asks for (`log`, `log follow`). The filter is the usual one —what the
  // console says of itself— and not a list of boards (docs/30, docs/60).
  pal::IConsole* console = pal::system().console();
  g_echo = console != nullptr && console->virtual_terminal();
  hal::set_log_sink(&sink);
}

void log_echo(bool on) { g_echo = on; }

bool log_echo_enabled() { return g_echo; }

// **The four words of the threshold** (0.190.89): the ones of the `nvs`, the ones of the Settings row and the ones of the prompt, which are the same because
// a person must not translate anything. What is none of the four changes nothing and says so (docs/30, docs/50).
void log_set_level(pal::LogLevel level) { g_level = level; }

// **The word of the level that rules now**, which is what the page of the log puts in its head (docs/30).
const char* log_level_name_of() { return log_level_name(g_level); }

pal::LogLevel log_level() { return g_level; }

const char* log_level_name(pal::LogLevel level) {
  switch (level) {
    case pal::kLogInfo: return "info";
    case pal::kLogWarn: return "warn";
    case pal::kLogError: return "error";
    case pal::kLogDebug:
    default: return "debug";
  }
}

bool log_level_from_name(const char* name, pal::LogLevel* out) {
  if (name == nullptr || out == nullptr) return false;
  static const struct {
    const char* word;
    pal::LogLevel level;
  } kWords[] = {{"debug", pal::kLogDebug}, {"info", pal::kLogInfo}, {"warn", pal::kLogWarn},
                {"warning", pal::kLogWarn}, {"error", pal::kLogError}};
  for (size_t i = 0; i < sizeof(kWords) / sizeof(kWords[0]); ++i) {
    const char* a = name;
    const char* b = kWords[i].word;
    size_t j = 0;
    for (; a[j] != '\0' && b[j] != '\0'; ++j) {
      char c = a[j];
      if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
      if (c != b[j]) break;
    }
    if (a[j] == '\0' && b[j] == '\0') {
      *out = kWords[i].level;
      return true;
    }
  }
  return false;
}

void log_say(const char* text) {
  if (text == nullptr) return;
  const size_t len = strlen(text);
  if (len == 0) return;
  emit(text, len);
}

size_t log_bytes() { return g_count; }

void log_printf(pal::LogLevel level, const char* tag, const char* fmt, ...) {
  char line[kLineBytes];

  // A failure is also a light. The SOS is asked for here and not at every place that logs
  // one, because a place that has to remember to say it is a place that will forget, and
  // the light of the board is the only thing a person sees when the console is closed
  // (docs/30). It does nothing on a board with no light, and nothing before the light is
  // up, which is why it can be called from the first line of the boot.
  if (level == pal::kLogError) led::note(led::Trigger::kError);

  va_list args;
  va_start(args, fmt);
  const size_t used = hal::vformat_log(line, sizeof(line), level, tag, fmt, args);
  va_end(args);
  if (used == 0) return;

  emit(line, used);
}

// **A line of the boot that goes out on the wire even if the mirror is shut** (0.190.292, the owner: *«the code of the M5 does not have it!»* — and the
// code was there, but the mirror of the log to the serial port has been shut since 0.190.185 on purpose: the wire only receives what is a
// failure, and the rest is read with `log`, `log follow` or `verbose on`). **The boot is the exception that makes sense**: what it says happens
// once, and when a person gets to type `log` the ring of two kilobytes has already thrown it away. The line goes to the ring like all of them
// and, if the mirror has not taken it there, it stays on the wire with the same filter and the same level colour (docs/30, docs/75).
void log_bootf(pal::LogLevel level, const char* tag, const char* fmt, ...) {
  char line[kLineBytes];
  va_list args;
  va_start(args, fmt);
  const size_t used = hal::vformat_log(line, sizeof(line), level, tag, fmt, args);
  va_end(args);
  if (used == 0) return;
  emit(line, used);
  if (g_echo) return;
  char stamped[kLineBytes + kStampBytes];
  const size_t put = with_the_stamp(stamped, sizeof(stamped), line, used);
  write_line(serial::console(), (put > 0) ? stamped : line, (put > 0) ? put : used);
}

void log_markf(const char* tag, const char* fmt, ...) {
  char line[kLineBytes];
  va_list args;
  va_start(args, fmt);
  const size_t used = hal::vformat_log(line, sizeof(line), pal::kLogInfo, tag, fmt, args);
  va_end(args);
  if (used == 0) return;
  emit_anyway(line, used);
}

void log_dump() {
  pal::IConsole* console = serial::console();
  if (console == nullptr) return;

  if (g_ring == nullptr || g_ring_bytes == 0) {
    // **A log with no ring says so**: where there has been no room for it, what a person reads is this and not an `(empty log)` that
    // would look like a truly empty log (docs/30, docs/75).
    static const char kNone[] = "(no log ring: there was no room for it)\r\n";
    console->write(kNone, sizeof(kNone) - 1);
    return;
  }
  if (g_count == 0) {
    static const char kEmpty[] = "(empty log)\r\n";
    console->write(kEmpty, sizeof(kEmpty) - 1);
    return;
  }

  // **One line at a time**, because the colour of a line is decided by its first three bytes and a chunk of
  // sixty-four does not know where a line begins. The buffer is a line of the ring plus its newline.
  const size_t start = (g_head + g_ring_bytes - g_count) % g_ring_bytes;
  char line[kLineBytes + kStampBytes + 2];
  size_t used = 0;
  for (size_t done = 0; done < g_count; ++done) {
    const char byte = g_ring[(start + done) % g_ring_bytes];
    line[used++] = byte;
    if (byte == '\n' || used == sizeof(line)) {
      write_line(console, line, used);
      used = 0;
    }
  }
  if (used > 0) write_line(console, line, used);
}

// **The walk of the ring** (26/12/2026): from the oldest line the ring still has, one line at a time. The two numbers are
// the kernel's and not a caller's: the walk is used inside one call of the interpreter, which cannot be cut in half by
// another turn (docs/30).
size_t g_walk_start = 0;
size_t g_walk_done = 0;

void log_rewind() {
  if (g_ring == nullptr || g_ring_bytes == 0 || g_count == 0) {
    g_walk_start = 0;
    g_walk_done = 0;
    return;
  }
  g_walk_start = (g_head + g_ring_bytes - g_count) % g_ring_bytes;
  g_walk_done = 0;
}

bool log_next(char* out, size_t cap) {
  if (out == nullptr || cap == 0) return false;
  if (g_ring == nullptr || g_ring_bytes == 0 || g_count == 0) return false;
  if (g_walk_done >= g_count) return false;
  size_t used = 0;
  while (g_walk_done < g_count) {
    const char byte = g_ring[(g_walk_start + g_walk_done) % g_ring_bytes];
    ++g_walk_done;
    if (byte == '\n') break;
    if (byte == '\r') continue;
    if (used + 1 < cap) out[used++] = byte;
  }
  out[used] = '\0';
  return true;
}

void log_install_ops() {
  luabind::LogOps ops = {};
  ops.rewind = &log_rewind;
  ops.next = &log_next;
  ops.bytes = &log_bytes;
  ops.level = &log_level_name_of;
  luabind::set_log_ops(ops);
}

}  // namespace kernel
