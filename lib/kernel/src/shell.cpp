// The serial shell: line editing, the command table, and the app console once
// there is an app to run. It is the only user interface there is, because the
// board has no screen (docs/10 and docs/50).
//
// **The sections of this file, in order**:
//   - the console: output, the prompt, the words of a line and the help;
//   - what the system says about itself: version, caps, mem, apps and mounts;
//   - the files: ls, cat, hexdump and open;
//   - the apps: run, the source of an app and the choice of a handler;
//   - the radio: wifi, ntp, http, provision, and the repo listing;
//   - repo install: the plan, the download and apps remove;
//   - the board: power, sleep, led, button and cfg;
//   - the app lifecycle: the window of an alarm, the turn and the close;
//   - the command table in `execute()`, and the console feed, the line editor and the Lua prompt.
#include "kernel/session.h"
#include "kernel/shell.h"
#include "kernel/screenshot.h"
#include "kernel/splash.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "hal/hal.h"
#include "json/json.h"
#include "kernel/app_error.h"
#include "kernel/a2dp.h"
#include "kernel/apps.h"
#include "kernel/bluetooth.h"
#include "kernel/button.h"
#include "kernel/cfg.h"
#include "kernel/display.h"
#include "kernel/font.h"
#include "kernel/gps.h"
#include "kernel/kernel.h"
#include "kernel/led.h"
#include "kernel/line_editor.h"
#include "kernel/log.h"
#include "kernel/fs_ops.h"
#include "kernel/meter.h"
#include "kernel/lock.h"
#include "kernel/net.h"
#include "kernel/orders.h"
#include "kernel/serial.h"
#include "kernel/usage.h"
#include "kernel/bar.h"
#include "kernel/power.h"
#include "kernel/repository.h"
#include "kernel/touch.h"
#include "kernel/ui.h"
#include "kernel/version.h"
#include "kernel/vfs.h"
#include "luabind/luabind.h"
#include "pal/pal.h"

namespace kernel {
namespace shell {

// **The colours of an answer** (0.190.238): the six this house uses for a table, and they are here and not inside the anonymity because the
// tables that do not write through the shell —the `stats`, which goes through `meter.cpp`— must be able to say the same. The palette is the usual one: the light cyan
// of the prompt, the grey of the middle of the glass, the green and the red of the log (docs/30, docs/50).
const char* const kStyleTitle = "\033[1;4;38;5;51m";   // bold + underline + the light cyan of the system
const char* const kStyleHead = "\033[1;38;5;51m";      // bold, for the head of a table
const char* const kStyleKey = "\033[38;5;250m";        // what a row of a table is about
const char* const kStyleQuiet = "\033[38;5;244m";      // a unit, a dash, an aside
const char* const kStyleYes = "\033[38;5;41m";
const char* const kStyleNo = "\033[38;5;196m";
const char* const kStyleWarn = "\033[38;5;214m";      // the amber of a warning: the worst call of a meter
const char* const kStyleOn = "\033[0m";

// **The page that asked for the one that is ending** (0.153.0), said here because a start that ends in its own first turn
// asks for it from inside `run_app` (0.179.48) and its body is with the rest of the ways out, further down (docs/30).
bool start_the_one_that_asked();
// **What is done with a finished line** (0.190.251): defined further down with the console service, and the turn the call from
// `carry_out_the_orders`, which is before (docs/30, docs/50).
void run_a_line(const char* text);

namespace {

const size_t kPrintCap = 1024;
// **The name under which the prompt has the serial port** (0.192.61): `serial claim` sets it and `serial send` checks whether what is there is its own
// to use it and not return a lock it had not asked for (docs/30, docs/50).
const char kPromptOwner[] = "the prompt";
// Largest entry chunk that will be run. It was 4 096 B and the `matrix` app grew past it; it was 8 192 B and
// the `buttons` example grew past it at 9 329 B, which is a limit saying no to an app that fits the board. It
// was 16 384 B and the editor that speaks vim grew past it at 26 644 B (4/11), and the buffer is not static
// RAM since 0.56.0: it is asked of the heap and given back the moment the chunk is compiled, so **32 768 B
// costs 16 KB of heap while an app starts and nothing while it runs** (docs/75). It does not grow again
// without a number and a paragraph in docs/75.
//
// **48 KB since 0.125.0**: the port of the paper project's Timeclock is **44 545 B** of Lua —the day, the week, the
// chart and the page, with the comments that say why each number is what it is— and the 32 KB cap said no to an app
// that fits the board. What it costs is the moment of the load and nothing after it: the block is freed before the app
// runs a line, and the chunk the compiler keeps is **21 578 B** stripped (43 499 B with the debug names), which fits the
// 131 072 B ceiling of an interpreter with its 29 842 B floor to spare (docs/75, measured on the emulator).
//
// **64 KB since 0.143.0**: the reader of EPUB of this system is **49 710 B** of Lua —the shelf, the page, the foot, the
// menu, the index and the two faces— and the 48 KB cap said no to an app that fits the board. The block is the heap's
// and it is given back before the app runs a line (0.56.0), so 64 KB are **32 KB of heap while an app starts and
// nothing while it runs**.
//
// **96 KB since 0.149.0, and this *is* the decision of docs/46 D6**: an app may now be **more than one file** —`require`
// reads each of them into a block of its own (0.148.0)— and the ceiling of **one** file goes up as well, because the
// reader still has a page, its count and its foot in a single chunk and the next three things it wants (the faces of
// the book, the fixed layout and SVG) all add lines to it. **98 304 B** is three halves of 64 KB: the reader's own file
// is **49 215 B** and the room left is **49 089 B**, which is more than the whole app is today. What it costs is the
// moment of the load and nothing after it —the block is given back before the app runs a line— and the board that has
// to carry it is the one with the smallest heap: on the ATOM the free heap is **338 864 B** measured (docs/95), so the
// block is a quarter of it while an app starts. The whole app is now **4 files / 64 411 B** (docs/75, docs/46 D6).
//
// **And since 0.200.75 this number is the ceiling and not what is asked for**: `read_source` reserves the size of the file and refuses one
// that fills this block, so an app of four kilobytes costs four kilobytes —the ceiling is a limit and not a price— (docs/30, docs/75).
const size_t kSourceCap = 98304;
// **The ceiling of a script run with `lua --attach`** (0.200.5): twenty-four kilobytes, three times the largest code file
// of this system, and what does not fit says so instead of eating the page's memory (docs/30).
const size_t kAttachCap = 24576;
// **The ceiling of an app's interpreter when the board does not say one**: 131 072 B since 4/11, and it was
// 65 536 B. The number is measured and not chosen: on an ATOM the interpreter is **29 842 B** before the app
// has run a line (13 021 of Lua itself, 13 200 of the UI library and the rest the other globals), so a 64 KB
// ceiling left about 35 KB for the app —and the same app that wrote six files of 15 000 B on the 3/11 died
// with `not enough memory` on the 4/11, because a `string.rep` of 15 000 B is two blocks of 15 000 while Lua
// builds and pools it. The ATOM answers **338 864 B free** (`docs/95`, measured with `mem`), so 131 072 is
// still 39 % of it and the system keeps 208 KB. The Paper is untouched: it says its own ceiling (4 MB of
// PSRAM) and never reaches this line (docs/75, docs/85).
const size_t kDefaultHeapBytes = 128 * 1024;  // used until the board ceiling is measured

// **The ceiling given to the interpreter, which is what an app may take** (0.192.94): the board says how much it has —the PSRAM of
// this chip— and the half of that is what an app may take, because **the big house is shared by the system and the app**: the canvases of the
// page (523 616 B the view and the canvas, measured), the thumbnails, the photos and the session memories are right there, and an app that
// grows to the last byte leaves the system without a page. `cfg mem <kb>` changes it and `cfg mem auto` puts it back to the half. **A board that
// does not say how much it has** —the ATOM, without PSRAM— has no half and what rules is the default of this line (docs/20, docs/75).
size_t the_ceiling_of_the_interpreter() {
  const uint32_t board_kb = platform().heap_limit_kb();
  uint32_t kb = cfg::interpreter_mem_kb();
  if (kb == 0) {
    kb = cfg::interpreter_mem_default_kb(board_kb);
  } else if (board_kb > 0 && kb > board_kb) {
    kb = board_kb;
  }
  return (kb > 0) ? (static_cast<size_t>(kb) * 1024) : kDefaultHeapBytes;
}
// **The turns given to a page raised by an alarm before telling it what has rung** (0.190.7): they are turns
// until the app waits on a timer —one or two for every page of this tree— and the ceiling is for a page that never
// settles, which must not stop a start (docs/30, docs/60).
const uint8_t kSettlingTurns = 12;
// A word of a command line is 127 bytes at most, and a path with spaces goes between quotes:
// `cat "res/el meu fitxer.txt"`. There is no escaping, because a quote is a quote and nothing in a file
// system of this size needs more.
const size_t kWordCap = 128;

line::Editor g_editor;
// The prompt is kept because redrawing the line after a cursor move has to put it back: the prompt of
// the `lua` session and the question of the app selector are not the same line (docs/30, docs/85).
char g_prompt[40] = "lunok> ";
size_t g_prompt_len = 7;
// **And how many bytes the prompt text takes**, codes included: `g_prompt_len` are the letters that are seen and that is what is written (0.190.231).
size_t g_prompt_bytes = 7;
size_t g_visible = 0;  // characters of the prompt and the line that are on the terminal
bool g_last_was_cr = false;
// The app that is alive between turns: while it is, the prompt is not shown and
// the keyboard is not the shell's.
bool g_app_alive = false;
// **Whether the app in front is detached from this console** (0.160.0): `run calculator &` starts it and the prompt
// comes back at once —`feed` goes to the shell and not to the app, and the app's own console words go to the log
// instead of the wire—. There is no thread and there is no second task: the app is polled by the same turn of the
// kernel as before, one thing at a time, which is the whole point (docs/30, docs/50).
bool g_app_detached = false;
// **Whether the next app to start goes to the background**: the `&` of a line says it and it lives for one start.
bool g_start_detached = false;
// True while the prompt is an interpreter (the `lua` command): the lines are not
// commands, they are Lua, and the prompt says so (docs/30).
bool g_lua = false;
// **True while the console session is open** (0.158.0): `exit` and `logout` close it —the prompt stops and the
// lines that arrive do not run— and the first byte that comes after it opens a new one. The board goes on running
// the queue and the alarms meanwhile; what closes is the session and not the machine, which is what `poweroff`
// does (docs/30, docs/50).
bool g_session_open = true;

// **`log follow` is a mode of the prompt** (0.190.185, the owner: *«Add to log the parameter "follow". log follow shows the log in real
// time until <Control>+<C> or <esc> is pressed (a single time)»*): while it lasts the wire is the log's and not the line editor's, which
// is why the flag is here and not in the editor: the prompt has to stop asking for a line and the two stop keys have to be caught
// before the escape parser sees them (docs/30).
bool g_log_follow = false;
// **The colour of this line** (0.190.226): what is stored in `cfg/ansi` and what the terminal answers, together. It is what the
// filter of the console reads, and **not** what is stored: a monitor that does not answer the probe leaves the session without codes even if the
// preference says yes, and that must not touch what the person chose (docs/30, docs/50).
bool g_ansi = true;

// **The wire session closes by itself, and while it is open the chip does not sleep** (0.190.184, the owner: *«The shell of lunokOS has an inactivity
// timer. If 5 minutes go by without typing anything or receiving anything the session closes […] At that moment the lock is released or whatever
// it is so that idf can go on doing lightsleeps. If the user wants to come in, press <enter> and the lightsleep lock is taken again»*).
// Both halves were already there —`close_console_session()` is from 0.158.0 and a closed session is reopened with an Enter— and what was missing was
// **the time and the lock**: while a session is open on a wire the chip takes no naps, because a light sleep eats the characters that
// arrive and makes the wake wait (the owner: *«keys are lost because the esp32 is half asleep or coming back»*) (docs/30, docs/50, docs/60).
const int64_t kConsoleSessionIdleMs = 300000;  // five minutes
int64_t g_last_wire_activity_ms = 0;

// **Only the wire**: `virtual_terminal()` is true in the emulator and in the console of the glass, which keep the bytes in a queue and lose none of them;
// and the serial port of a board is neither of these two things (docs/50).
bool a_wire_console() {
  pal::IConsole* console = pal::system().console();
  return console != nullptr && !console->virtual_terminal();
}

// The lock, taken or left in a single place, or there would be two paths that touch it and one that would forget it.
void sync_the_wire_lock() {
  hal::IPower* power = hal::platform().power();
  if (power == nullptr) return;
  (void)power->hold_no_light_sleep(g_session_open && a_wire_console());
}
// ESC pressed in a row: three of them stop a command that is waiting, the same
// way they leave an app (docs/30). An arrow or a function key is `ESC [ …` and is
// one key press, so the parser below keeps its state between feeds.
const uint8_t kEscToStop = 3;
uint8_t g_esc = 0;
enum class Escape : uint8_t { kNone, kEsc, kCsi, kCsiNum, kSs3 };
Escape g_escape = Escape::kNone;
uint32_t g_csi_number = 0;

// ---- the sessions of the shell that are not the console (0.159.0) ----
//
// **A session is a shell somebody asked for**: an app writes lines into it and reads what the shell answers, and the
// console is not involved at all. It is what makes the shell a thing of the **system** and not of the wire it happens
// to be talking to, and it is three pipes —the lines in, the answers out and the complaints out— because that is what
// a shell of a system is to whoever calls it (docs/30, docs/75).
//
// **Three at a time, and the rings are the heap's** (0.192.42, l'amo: *«kMaxSessions = 3»*): the money is the ring of the
// answers (1 KB), the ring of the complaints (256 B) and the line being typed (128 B), 1 408 B each while a session lives
// and nothing after it —a little over four kilobytes for the three, which is what the `shell` of this system keeps open at
// once—. The number was one while the second tab of the shell was a call that said no; the slots are the same block and the
// same `Editor` for each, so what was missing was the room and not the machine (docs/30, docs/75).
const uint8_t kMaxSessions = 3;
const size_t kSessionOutBytes = 1024;  // what the shell answers and nobody has read yet
const size_t kSessionErrBytes = 256;   // the complaints, which are shorter than the answers
const size_t kSessionLineBytes = 128;  // one line of a session, the width of a word of a command

enum class Pipe : uint8_t { kOut = 0, kErr = 1 };

// **A ring inside a block**: `head` is where the next byte goes and `tail` where the next one is read, both counted
// modulo the cap. A byte that does not fit is dropped and counted, because an app that stops reading must not stop
// the shell (docs/30).
struct Ring {
  uint8_t* bytes = nullptr;
  uint16_t cap = 0;
  uint16_t head = 0;
  uint16_t tail = 0;
  uint32_t dropped = 0;

  void put(const void* data, size_t len);
  size_t get(char* out, size_t cap);
  uint16_t used() const { return static_cast<uint16_t>((head + cap - tail) % cap); }
};

struct Session {
  bool in_use = false;
  Ring out;
  Ring err;
  char line[kSessionLineBytes];
  uint16_t line_used = 0;
  bool close_asked = false;
  // **Every terminal has its own colour switch** (0.192.45, the owner: *«Take the ansi out of the terminals of the lua Shell app, the value of ansi
  // (yes/no) has to be per terminal, not global to the system»*): a session's answer is a pipe an app paints in its own glass, and an
  // escape code there is a row of letters nobody asked for —so a session is born **plain** and says otherwise only if the person
  // writes `ansi on` in that tab—. The console keeps its own `g_ansi`, which is the wire and the saved preference (docs/30, docs/50).
  bool ansi = false;
};

Session g_sessions[kMaxSessions];
// **Where the shell's own words go**: zero is the console and anything else is a session (`id`, one based). Every
// `out` of this file goes through `out_bytes`, which is why one number is the whole of the redirection (docs/30).
uint8_t g_sink = 0;
// **Whether the words are the answer or the complaint**: `error_out` says so for the length of one line, and
// `out_bytes` sends it to the other pipe when it is (docs/30).
bool g_to_error = false;

Session* session_of(uint8_t id) {
  if (id == 0 || id > kMaxSessions) return nullptr;
  Session& session = g_sessions[id - 1];
  return session.in_use ? &session : nullptr;
}

// **A session goes back to nothing**: the block of its pipes is the caller's to give back and the rest is the shape
// of a session that is not there (docs/30).
void reset_session(Session& session) {
  session.in_use = false;
  session.out = Ring();
  session.err = Ring();
  session.line_used = 0;
  session.close_asked = false;
  session.ansi = false;
}

// **The bytes that did not fit are counted and not lost in silence**: an app that never reads would otherwise make
// the shell look quiet. `dropped` is the number it can ask for (docs/30).
void Ring::put(const void* data, size_t len) {
  if (bytes == nullptr || cap == 0) return;
  const uint8_t* in = static_cast<const uint8_t*>(data);
  for (size_t i = 0; i < len; ++i) {
    const uint16_t next = static_cast<uint16_t>((head + 1) % cap);
    if (next == tail) {  // full: the byte is dropped and said
      ++dropped;
      continue;
    }
    bytes[head] = in[i];
    head = next;
  }
}

size_t Ring::get(char* out, size_t cap) {
  if (bytes == nullptr || cap == 0) return 0;
  size_t got = 0;
  while (got + 1 < cap && head != tail) {
    out[got++] = static_cast<char>(bytes[tail]);
    tail = static_cast<uint16_t>((tail + 1) % cap);
  }
  out[got] = '\0';
  return got;
}

void session_put(uint8_t id, Pipe pipe, const void* data, size_t len) {
  Session* session = session_of(id);
  if (session == nullptr) return;
  ((pipe == Pipe::kErr) ? session->err : session->out).put(data, len);
}

// **The colour switch belongs to the terminal it is written to** (0.192.45, the owner: *«Take the ansi out of the terminals of the lua Shell app, the value
// of ansi (yes/no) has to be per terminal, not global to the system»*): the console has its own (`g_ansi`, which is the wire and the saved
// preference) and every session has its own, and a line is decided by **where it goes** and not by how the system is. Without this the answer of a
// session carried the codes of the tables and of the prompt into a page an app paints with letters (docs/30, docs/50).
bool ansi_here() {
  if (g_sink != 0) {
    const Session* session = session_of(g_sink);
    return session != nullptr && session->ansi;
  }
  return g_ansi;
}

// **The same filter for the wire and for a pipe** (0.192.45): one pass, a block at a time and with nothing reserved, because a line
// of a log or a `cat` of a big file go through it too. An escape leaves whole and the letters around it stay (docs/30, docs/50).
template <typename Put>
void put_without_the_escapes(Put put, const void* data, size_t len) {
  const char* in = static_cast<const char*>(data);
  char block[128];
  size_t used = 0;
  size_t at = 0;
  while (at < len) {
    if (static_cast<unsigned char>(in[at]) == 0x1b) {
      at = skip_the_escape(in, len, at);
      continue;
    }
    block[used++] = in[at++];
    if (used < sizeof(block)) continue;
    put(block, used);
    used = 0;
  }
  if (used > 0) put(block, used);
}

void out_bytes(const void* data, size_t len) {
  // **And the filter, here and nowhere else** (0.190.226): this is the only door of the kernel to the console —the table, the warning, the prompt and the
  // one a command answers—, that is, filtering here means that no line escapes the colour the terminal does not want. **Since
  // 0.192.45 the sessions too**, which are the other end of the same decision (docs/30, docs/50, docs/75).
  if (g_sink != 0) {
    const Pipe pipe = g_to_error ? Pipe::kErr : Pipe::kOut;
    if (ansi_here()) {
      session_put(g_sink, pipe, data, len);
      return;
    }
    const uint8_t id = g_sink;
    put_without_the_escapes([id, pipe](const void* block, size_t used) { session_put(id, pipe, block, used); }, data, len);
    return;
  }
  // **While the port is lent to an app, the system does not write on it** (0.189.20): `serial::console()` answers nullptr and
  // every line of the prompt, of an error and of a table goes nowhere. The app's own words do not come through here —they
  // go through the interpreter's console— and that is why the app that has the port keeps it (docs/30, docs/50).
  pal::IConsole* console = serial::console();
  if (console == nullptr) return;
  if (g_ansi) {
    console->write(data, len);
    return;
  }
  put_without_the_escapes([console](const void* block, size_t used) { console->write(block, used); }, data, len);
}

void out(const char* text) { out_bytes(text, strlen(text)); }

void newline() {
  out("\r\n");
  g_visible = 0;
}

void spaces(size_t count) {
  while (count > 0) {
    out(" ");
    --count;
  }
}

// **Neither colour nor detection** (0.190.92, the owner: *«delete the "ansi" command and take the ANSI texts out of the code»*): what this house writes
// is plain text, and the `term` module of Lua keeps the width and the height (0.190.187). **Since 0.190.222 there are two exceptions and they are
// of the terminal, not of the log**: the prompt with its colour and the `clear` that cleans the screen, and only when the console has a **line
// editor** —the `console` of the IDF on the wire—; without a terminal (the emulator, the console of the glass) what is written is exactly what there was
// before, letter by letter. **And the probe**: the `␛[6n` that 0.190.92 had taken out of the code of this house is now asked by the component, a
// single time and before turning anything on, and only if the monitor at the other end is a real terminal that answers it (docs/30, docs/50, docs/85).

// **Cleaning is pushing the paper up** (0.190.188, the owner: *«just like with "clear" you pass some lines (pass more!) do the same with
// logout/exit»*): forty line jumps are more than the screen of any terminal —24 is what this system promises and 40 what
// a real one has— and what was above goes away by itself, without any code that only an emulator understands. One constant and not two numbers,
// because `clear` and the goodbye cannot clean with different measures (docs/30, docs/85).
const int kWipeLines = 40;

void wipe_the_paper() {
  // **And with the terminal on top, cleaning is cleaning** (0.190.222): `clear` pushed forty lines because the prompt did not speak codes and the
  // paper was the only way to make what was above go away. A terminal that moves the cursor does speak them, that is, what is
  // asked for is what any terminal asks for —`ESC [ 2 J` and the cursor at the very top— and the screen is really clean. Without a terminal,
  // forty line jumps are still the way (docs/30, docs/85).
  // **Cleaning with codes depends on the colour and not on the editor** (0.190.223, and since 0.190.226 the colour is the switch): what has
  // to understand `ESC [ 2 J` is what is at the other end of the line, and whoever edits the line has nothing to do with it. **When the filter takes the
  // codes out, the screen cannot be cleaned with them** —the filter would eat them and `clear` would do nothing—, that is, the paper goes up with
  // forty line jumps, which is what everybody understands (docs/30, docs/50, docs/85).
  if (ansi_here()) {
    out("\033[2J\033[H");
    g_visible = 0;
    return;
  }
  for (int i = 0; i < kWipeLines; ++i) out("\r\n");
}

void error_out(const char* text) {
  // **A complaint is the other pipe of a session** (0.159.0): the flag lives for one line and `out_bytes` reads it,
  // so a session sees what went wrong on its own pipe and an app does not have to guess it from the answers
  // (docs/30).
  const bool was = g_to_error;
  g_to_error = true;
  out(text);
  g_to_error = was;
}

void good_out(const char* text) {
  out(text);
}

void usage_out(const char* text) {
  // **A usage line is a complaint and not an answer** (0.159.0): a session has a pipe for each, so what went wrong is
  // asked for where it went, and `execute` answering false is the same thing said to the caller (docs/30).
  const bool was = g_to_error;
  g_to_error = true;
  out(text);
  g_to_error = was;
}

// **The prompt is the text and nothing more** (0.190.92): the name in green and the `>` in grey were escape codes, and this house writes none any more.
// The bytes of `g_prompt` were always the visible text —a redraw counts characters and not codes—, so what goes away is only the
// colour (docs/30).
void write_prompt() { out_bytes(g_prompt, g_prompt_bytes); }

const size_t kWordsBad = static_cast<size_t>(-1);

// Words of an argument, or kWordsBad: a quote left open, a word too long, or
// more words than the command takes. The shell's own line is cut at 128 B before
// it gets here, so a word over 127 B only comes from a caller with a longer
// line, and then it is refused instead of cut.
size_t split_words(const char* text, char words[][kWordCap], size_t max_words) {
  size_t count = 0;
  const char* cursor = text;
  while (true) {
    while (*cursor == ' ') ++cursor;
    if (*cursor == '\0') return count;
    if (count >= max_words) return kWordsBad;
    size_t used = 0;
    bool quoted = false;
    while (*cursor != '\0' && (quoted || *cursor != ' ')) {
      if (*cursor == '"') {
        quoted = !quoted;
        ++cursor;
        continue;
      }
      if (used + 1 >= kWordCap) return kWordsBad;
      words[count][used++] = *cursor++;
    }
    if (quoted) return kWordsBad;
    words[count][used] = '\0';
    ++count;
  }
}

// Says why a line was refused, in one place, so every command refuses it with
// the same words.
bool read_words(const char* argument, char words[][kWordCap], size_t max_words, size_t& count) {
  count = split_words(argument, words, max_words);
  if (count != kWordsBad) return true;
  count = 0;
  error_out("bad line: a quote is open, a word is over 127 B, or there are too many words\r\n");
  error_out("a path with spaces goes in quotes\r\n");
  return false;
}

void out_num(uint32_t value);

// **The answers of this house can also be read** (0.190.238, the owner: *«make the output of the commands nicer with colours, text
// format, spaces, columns, bold, underlining... help could be quite nice to consult. Or stats. mem needs us to round the values to
// bytes,Kilobytes, Megabytes....»*).
//
// **The codes are carried by the code and who decides whether they come out is the single writing door** (`out`): with `ansi off` the filter takes them out and what
// is left is the same text, aligned the same, without colour. That is, an answer must not have two faces: it is enough that the codes do not
// count as characters —and they do not count, because the filter and the terminal eat them— (docs/30, docs/85).
//
// **The palette is the house's and not a new one**: the light cyan (51) of the prompt for the titles, the grey of the middle of the glass (244) for what
// is not what a person came to read —units, dashes, warnings—, the usual white for the values, and the green and the red that the
// log already uses for a yes and a no (41 and 196, `log.cpp`). The underline is for the titles and no more: a whole underlined column is
// a rule and the rule is already made by the columns (docs/30, docs/50).
// **A title says what the table below is, and it is one line**: a blank line before it, the words in bold and underlined, and nothing
// after it. The blank line is there because a table glued to the command that asked for it reads as if the command had answered with a
// word of its own (docs/30).
void title(const char* text) {
  out("\r\n");
  out(kStyleTitle);
  out(text);
  out(kStyleOn);
  newline();
}

// **A row of a table**: a key of at most eighteen columns, a value, and the key coloured so that the eye can skip the left column. The
// padding is counted on the visible characters —the codes are not letters— and a key longer than the column pushes its value one space to
// the right instead of cutting it (docs/30).
const size_t kRowKeyColumns = 18;
void row(const char* key, const char* value) {
  out("  ");
  out(kStyleKey);
  out(key);
  const size_t len = strlen(key);
  spaces((len < kRowKeyColumns) ? (kRowKeyColumns - len) : 1);
  out(kStyleOn);
  out("  ");
  out(value);
  newline();
}

// **Half of a row, when the left part is drawn by the caller**: `mounts` has already written the path and the type with its colour, and what
// is left is to align the number to the usual column. `label` goes there in the colour of what the row is, and empty means that there is only a value
// (0.190.238, docs/30).
void row_inline(const char* label, const char* measure, const char* value) {
  out(kStyleQuiet);
  out(label);
  if (measure[0] != '\0') {
    out(" ");
    out(measure);
  }
  out(kStyleOn);
  out("  ");
  out(value);
}

// **A field of a table with its width** (0.190.289): `%6u` pads on the left and a code of the palette is not a letter, that is
// the padding is counted here and the text goes alone. It is what makes `ansi off` leave the table exactly as it was (docs/30).
void field_left(const char* text, size_t width, const char* style) {
  out(style);
  out(text);
  const size_t len = strlen(text);
  if (len < width) spaces(width - len);
  out(kStyleOn);
}

void field_right(const char* text, size_t width, const char* style) {
  const size_t len = strlen(text);
  if (len < width) spaces(width - len);
  out(style);
  out(text);
  out(kStyleOn);
}

// **A number of bytes that a person can read** (0.190.238): bytes below a kilobyte, and one decimal above it —kilobytes, megabytes,
// gigabytes— because `917504 B` is a number nobody counts and what the eye wants is `896.0 KB`. **The roundness is in the unit that is said**:
// the number is split into tenths and rounded to the nearest tenth, and what a person reads is what there is, not what there was
// (docs/30, docs/75).
//
// **Without floating commas**: `%f` may not exist in this build (`CONFIG_NEWLIB_NANO_FORMAT`) and the calculation of the tenths is an integer
// division; a number for a person must not cost a floating point library (docs/45, docs/75).
void human_bytes(uint64_t bytes, char* out_text, size_t capacity) {
  const uint64_t kilo = 1024ULL;
  const uint64_t mega = 1024ULL * 1024ULL;
  const uint64_t giga = 1024ULL * 1024ULL * 1024ULL;
  if (bytes < kilo) {
    snprintf(out_text, capacity, "%u B", static_cast<unsigned>(bytes));
    return;
  }
  const char* unit = "KB";
  uint64_t scale = kilo;
  if (bytes >= giga) {
    unit = "GB";
    scale = giga;
  } else if (bytes >= mega) {
    unit = "MB";
    scale = mega;
  }
  // Tenths, rounded to the nearest one: `(bytes * 10 + scale / 2) / scale`. With a megabyte of room to spare the multiplication does
  // not overflow a sixty-four bit number (the largest thing this board can count is a card of some gigabytes).
  const uint64_t tenths = (bytes * 10ULL + scale / 2ULL) / scale;
  snprintf(out_text, capacity, "%u.%u %s", static_cast<unsigned>(tenths / 10ULL), static_cast<unsigned>(tenths % 10ULL), unit);
}

void out_num(uint32_t value) {
  char buf[12];
  size_t i = sizeof(buf) - 1;
  buf[i] = '\0';
  if (value == 0) {
    buf[--i] = '0';
  } else {
    while (value > 0 && i > 0) {
      buf[--i] = static_cast<char>('0' + (value % 10));
      value /= 10;
    }
  }
  out(&buf[i]);
}

// **How many letters of a text with codes are seen** (0.190.231): the prompt may carry colour —and since today it carries it too when the editor is
// this house's—, and the drawing of the line counts visible characters while what is written is the whole text. `filter_ansi` is no good for
// this because it respects the switch: here the codes are always taken out, which is what the terminal does when it paints them (docs/30, docs/50).
size_t visible_bytes(const char* text, size_t len) {
  size_t seen = 0;
  size_t at = 0;
  while (at < len) {
    if (static_cast<unsigned char>(text[at]) == 0x1b) {
      at = skip_the_escape(text, len, at);
      continue;
    }
    ++at;
    ++seen;
  }
  return seen;
}

// The prompt that a redraw has to put back. The selector asks its own question and the interpreter says
// `lua>`, so the text is a value and not a call to `prompt()` (docs/30).
void set_prompt_text(const char* text, bool write) {
  size_t len = strlen(text);
  if (len >= sizeof(g_prompt)) len = sizeof(g_prompt) - 1;
  memcpy(g_prompt, text, len);
  g_prompt[len] = '\0';
  // **The bytes that are written and the letters that are seen are two numbers** (0.190.231): the prompt is stored with its codes —it is what
  // is sent to the line and what is given to the editor— and `g_prompt_len` is what the cursor of this house's drawing counts (docs/30).
  g_prompt_bytes = len;
  g_prompt_len = visible_bytes(g_prompt, len);
  // **Who draws the prompt is who edits the line** (0.190.222): with the wire terminal, the text is left to it —which puts it with the
  // cursor behind it and with the colour of the system— and it is not written here, or there would be two and what the kernel wrote would stay under the
  // line that is being edited. Without a terminal, this is the usual line (docs/30, docs/50).
  pal::IConsole* console = serial::console();
  if (console != nullptr && console->has_a_line_editor()) {
    console->set_the_prompt(g_prompt);
    g_visible = g_prompt_len;
    return;
  }
  if (write) write_prompt();
  g_visible = g_prompt_len;
}

// **The line is redrawn from the prompt and the cursor is put back where it belongs**, with spaces to wash the old tail and backspaces
// to reach the cursor: that is the picture the shell has always drawn for a terminal that does not speak ANSI, and since 0.190.92 it is
// the only one it draws. The line is short, so a redraw per key is cheaper than keeping a second copy of the screen (docs/30).
void redraw_line() {
  const size_t len = g_editor.length();
  const size_t cursor = g_editor.cursor();
  const size_t old_line = (g_visible > g_prompt_len) ? g_visible - g_prompt_len : 0;
  out("\r");
  write_prompt();
  out_bytes(g_editor.text(), len);
  const size_t pad = (old_line > len) ? old_line - len : 0;
  spaces(pad);
  const size_t back = len + pad - cursor;
  for (size_t i = 0; i < back; ++i) out("\b");
  g_visible = g_prompt_len + len;
}

// **The syntax of a line of help is what is before the two spaces** —`repo info <app>`, `cat <path>`—, and it is
// what goes in bold; the description is the rest of the line and it stays as it was. A line without a description
// —the two pieces of advice at the end— has no syntax to be a command (docs/30).
const char* help_syntax(const char* text) {
  while (*text == ' ') ++text;
  return text;
}

size_t help_syntax_len(const char* text) {
  const char* start = help_syntax(text);
  const char* end = strstr(start, "  ");
  return (end == nullptr) ? 0 : static_cast<size_t>(end - start);
}

// **Whether the syntax of a line answers to the words a person asked for**: the words are a whole command and not
// the beginning of one —`help pow` is not `power`—, so what follows them has to be the end of the syntax or a space
// (0.88.1, docs/30).
bool help_matches(const char* text, const char* only) {
  const size_t len = help_syntax_len(text);
  if (len == 0) return false;
  const size_t asked = strlen(only);
  if (asked == 0 || asked > len) return false;
  if (strncmp(help_syntax(text), only, asked) != 0) return false;
  return asked == len || help_syntax(text)[asked] == ' ';
}

// **How many lines of the list answered the question**: `print_help` clears it and a word that answers to nothing is
// the one thing that is said back (0.88.1, docs/30).
uint8_t g_help_written = 0;

// **Whether the line before this one was printed**, which is what a line of continuation hangs from (0.170.0). `splash`
// and `cfg` do not fit one row of this console, so they take two, and the second one has no syntax of its own: it said
// where the command starts and nothing else, and a `help splash` that filters on the syntax of a line dropped it —the
// sentence ended in a comma— (found by reading the list, 9/11, docs/30).
bool g_help_previous = false;

// **The syntax of a command, with the two things a person has to be able to tell apart** (0.190.240, the owner: *«Decorate the help more, the
// [optional] and the <required>»*): the name in the cyan of the house, **what has to be written** (`<app>`, `<path>`) in white and bold, and **what
// may be added** (`[on|off]`, `[<ms>]`) in the grey of the middle of the glass. The brackets are read one by one because there are nested ones
// —`sessions destroy [<id> [<key>]]`—, and what rules is what has been opened furthest inside: a `<>` inside a `[]` is required **if you want
// the option**, and painting it grey like the bracket would be saying that it may not be written (docs/30).
const char* const kStyleRequired = "\033[1;97m";   // bold bright white: what has to be written

void help_syntax_styled(const char* text, size_t len) {
  int optional = 0;
  size_t at = 0;
  while (at < len) {
    const char c = text[at];
    if (c == '[') {
      ++optional;
      out(kStyleQuiet);
      out("[");
      ++at;
      continue;
    }
    if (c == ']') {
      if (optional > 0) --optional;
      out(kStyleQuiet);
      out("]");
      ++at;
      continue;
    }
    if (c == '<') {
      const char* close = static_cast<const char*>(memchr(text + at, '>', len - at));
      const size_t piece = (close != nullptr) ? static_cast<size_t>(close - (text + at)) + 1 : (len - at);
      out(kStyleRequired);
      out_bytes(text + at, piece);
      out(kStyleOn);
      at += piece;
      continue;
    }
    size_t end = at;
    while (end < len && text[end] != '[' && text[end] != ']' && text[end] != '<') ++end;
    out((optional > 0) ? kStyleQuiet : kStyleHead);
    out_bytes(text + at, end - at);
    out(kStyleOn);
    at = end;
  }
}

// **One line of the list, or nothing when the person asked for another command.** The syntax goes in bold and in the colour of the
// system —it is the part a person copies— and the description stays plain, which is what makes a list of ninety lines readable at a
// glance (0.190.238, the owner: *«help could be quite nice to consult»*). The advice lines at the end have no syntax and they go quiet:
// they are not a command and they do not have to look like one (docs/30).
void help_line(const char* text, const char* only) {
  const size_t len = help_syntax_len(text);
  g_help_previous = (only == nullptr) || (len > 0 && help_matches(text, only));
  if (!g_help_previous) return;
  ++g_help_written;
  if (len == 0) {
    out(kStyleQuiet);
    out(help_syntax(text));
    out(kStyleOn);
    out("\r\n");
    return;
  }
  out("  ");
  help_syntax_styled(help_syntax(text), len);
  out(help_syntax(text) + len);
  out("\r\n");
}

// **The rest of the sentence of the line before**: printed when that one was, and only then —a continuation has no
// syntax to be asked about, so it cannot answer a word of its own— (0.170.0, docs/30).
void help_continuation(const char* text, const char* only) {
  if (only != nullptr && !g_help_previous) return;
  ++g_help_written;
  out(text);
  out("\r\n");
}

void print_help(const char* only) {
  g_help_written = 0;
  // **And a title when what has been asked for is the whole list**: a person who has written `help` wants to know what there is, and what there is is
  // a table of commands with the name on the left and what it does on the right (0.190.238, docs/30).
  if (only == nullptr) title("the commands of this shell");
  help_line("  help [command]    this list, or the lines of one command (`?` is the same word)", only);
  help_line("  version           version and board", only);
  help_line("  caps              what this board has", only);
  help_line("  mem [blocks|stacks|himem|lua|check]  free memory and buffers, the block of each owner, the stack of", only);
  help_continuation("                    each task with the hole it never walks in, the memory behind", only);
  help_continuation("                    the chip's bank switcher, what the Lua interpreter costs at this moment, or a walk of", only);
  help_continuation("                    both heaps to see whether one of them is broken", only);
  help_line("  sessions          the memory of a session each app is holding, and where it is", only);
  help_line("  sessions destroy [<id> [<key>]]  forget every session, all of one app, or one of them, in the memory", only);
  help_continuation("                    and on the disk", only);
  help_line("  apps              the apps of the flash and of the card", only);
  help_continuation("                    (with `cfg sort on`, from the most used to the least, with the count of each,", only);
  help_continuation("                    and the ones nobody has opened after them in the door's order)", only);
  help_line("  apps info <id>    the manifest of an app of this disk, key by key", only);
  help_line("  apps remove <id>  delete an app, on the disk it lives on (settings and data stay)", only);
  help_line("  mounts            the mounted file systems and their room", only);
  help_line("  cfg idle [5|10|15]  the quiet before the board sleeps: five minutes (the", only);
  help_continuation("                      default), ten or fifteen. With no alarm, a key wakes it", only);
  help_line("  splash [<moment>|hide|<path>]  a picture on the glass, washed whole (boot,", only);
  help_continuation("                    poweroff, reboot, charging, sleep, or the path of a file)", only);
  help_line("  screenshot [<path>]  the glass as a picture: .ics (four bits a pixel, the", only);
  help_continuation("                    default) or .png, at /sd/capture.ics with no path)", only);
  // **What the command really has** (0.200.49, and the eighth shape in 1.0.12): the line said two shapes of a command that has
  // eight —`bars`, `bench`, `wave` and `temp` are the measurements of the glass and `flush` the way a picture goes out—, that is
  // half of the command did not come out in the help (docs/30, docs/50).
  help_line("  panel [edge|box|bus [mhz]]  where a partial paint starts: the edge of the image or the change,", only);
  help_continuation("                    and the bus of the glass; `panel bars` draws the sixteen levels, `panel bench`", only);
  help_continuation("                    measures an area, `panel wave [name]` and `panel vcom [mv]` are the waveform", only);
  help_continuation("                    and its bias, `panel temp [c|auto]` the temperature its range is chosen by, and", only);
  help_continuation("                    `panel flush [rows|burst|2bit]` is how a picture goes out", only);
  help_line("  rotate [n]        the turn of the glass (0, 90, 180 or 270), saved for the next boot", only);
  help_line("  cfg [auto|sd|littlefs|keyboard [<id>]|boot [<word>]|home [<id>]]  settings: where the apps' cfg", only);
  help_continuation(
      "                    lives (and `/data`, which a flash does not keep), the keyboard, the picture of the boot and", only);
  help_continuation("                    the app that comes up with the board;", only);
  help_continuation(
      "                    `cfg tz [<offset>]`, `cfg dst [on|off]`, `cfg week [monday|sunday]` and", only);
  help_continuation("                    `cfg sort [on|off]`, whether the launcher draws the apps by how many times they",
                    only);
  help_continuation("                    have been opened, and `cfg turn [<instructions>]`, the slice of Lua a turn is worth",
                    only);
  help_continuation("                    and `cfg cursor delay [<ms>]`, how long the block of ink lasts before it turns", only);
  help_continuation(
      "                    and `cfg freq [<mhz> on|off|all]`, the floor and the ceiling of the processor", only);
  help_continuation("                    and `cfg mem [<kb>|auto]`, what the interpreter may take of the extra memory", only);
  help_continuation("                    and `cfg settings [<id>|none]`, the app the gear of the panel opens", only);
  help_line("  run <id> [path] [&]  run an app, optionally pointed at a file; `&` leaves it in the background", only);
  help_continuation("                    and `run <id> -switch ...` gives the app the flags of `app.args.flags`", only);
  help_line("  kill              close the app that is in front of the glass", only);
  help_line("  home              bring the page of the start (cfg home) with no card, and keep the prompt", only);
  // **The list, the pair and the pointer** (0.200.49): the words said one stored network while the system keeps eight and a
  // pointer, that is, a help that said the usual thing would send a person to look for a command that no longer says the same
  // (docs/30).
  help_line("  wifi              the networks of the board, their keys and the one that worked last", only);
  help_line("  wifi scan         the networks the radio sees", only);
  help_line("  wifi add <ssid> [password]  store a network and try it, and the list keeps the rest", only);
  help_line("  wifi connect [ssid]  try the list from the pointer, or from the network named, one by one", only);
  help_line("  wifi forget [ssid]  drop one network, or all of them with no name", only);
  help_line("  wifi stop         drop whatever the radio is doing", only);
  help_line("  provision [pop]   the QR and the Espressif app, over Bluetooth", only);
  help_line("  provision softap [pop]  the same over the board's own access point", only);
  help_line("  bt                the radio: `bt dev on [name]|off` offers this board as a keyboard and a mouse,", only);
  help_continuation("                    `bt dev move <dx> <dy>|click [button]` tries its pointer and `bt dev forget`", only);
  help_continuation("                    forgets the other side; `bt host on|off|scan|pair|reconnect|forget` uses", only);
  help_continuation("                    somebody else's keyboard and `bt type <text>` writes into it", only);
  help_continuation("                    `bt dev beacon on|off|<uuid> [<major> [<minor>]]` is an iBeacon instead of a keyboard,", only);
  help_continuation("                    `bt dev battery on|off` opens the battery level and `bt dev console on|off` the shell", only);
  help_continuation("                    of this system over BLE, which is what the serial shows, and `bt dev beacon power", only);
  help_continuation("                    <dbm>` is the signal the beacon says it gives", only);
  help_line("  ntp [server]      set the clock from a time server", only);
  help_line("  http <url> [path]  fetch a page, and save it when it is too big", only);
  help_line("  repo [owner/repo] [dir]  the folders of a directory of the repository, from GitHub", only);
  help_line("  repo info <app> [owner/repo]  the manifest of one app of the repository", only);
  help_line("  repo install <app> [owner/repo]  the whole folder of an app, onto the disk `cfg` names", only);
  help_line("  alarm [list]      the queue of alarms, the nearest first, and where the wake is armed", only);
  help_line("  cfg lock [<id>|none]  the page that covers the screen, and `cfg lockon on|off` with `cfg lockafter 5|10|15`", only);
  help_line("  cfg gpssync on|off  whether the clock is set from the sky, which is the switch of Settings->Clock", only);
  help_line("  cfg sleep on|off      whether the board sleeps until its next alarm when nobody uses it", only);
  help_line("  cfg touchwake on|off  whether a finger on the glass wakes the board from a deep sleep", only);
  help_line("  cfg nap on|off        whether the waits of the board are spent in a light sleep", only);
  help_line("  cfg wifi on|off   the wifi radio, on or off: it is the switch of the card of the bar,", only);
  help_continuation("                    and turning it on starts the radio if it was off", only);
  help_line("  cfg gps on|off    the receiver of the sky, on or off: on, the system reads it and", only);
  help_continuation("                    writes every place to /sd/logs/gps.log with no app asking", only);
  // **The tail of a line that is no longer there** (0.200.49): this one was the second line of `cfg btmode [keyboard|mouse|both]`, which
  // went away in 0.191.0 when the board always published both things. What was left was half a loose sentence in the block of the
  // end —`kept: a mouse makes the glass the pointer of the other one`—, which is a help that says a command that does not exist
  // (docs/30).
  help_line("  load              how busy the processor is, in a word and a percentage", only);
#if LUNOK_MEMORY_GUARDS
  help_line("  heapguard [<bytes>|off]  the guards of the heap, which only a build of diagnosis has: watch the", only);
  help_continuation("                    tail of the next block of that size, or forget the watch", only);
#endif
  help_line("  power [cpu [mhz]]  what this board can do about energy", only);
  help_line("  power auto [on|off]  whether the clock follows the load by itself", only);
  help_line("  power last        how far the last sleep was from the hour it was given", only);
  help_line("  power idle [on|off]  whether the board may sleep on its own to the next alarm", only);
  help_line("  led [rrggbb|off]  the light of the board", only);
  help_line("  serial [claim|release]  cede the serial port to an app, or take it back: while it is ceded the", only);
  help_continuation("                    system writes nothing here and the log stays in the ring", only);
  help_line("  gps [on|off]      the receiver of the sky: what it sees, and whether it sets the clock", only);
  help_line("  serial send <path>  send a file out of the port, byte for byte and with the port claimed so", only);
  help_continuation("                    that nothing of the system lands in the middle of it (Control+C stops it)", only);
  help_line("  button            the button, right now", only);
  help_line("  sleep [light|deep] <ms>  sleep, and come back at a time", only);
  help_line("  sleep at <epoch seconds>  the same, at a time of the clock", only);
  help_line("  open [app] <path>  open a file with the app that handles it", only);
  help_line("  ls [path]         list a directory or one file (default /)", only);
  help_line("  cat <path>        print a file", only);
  help_line("  hexdump <path>    the bytes of a file in hex and in visible letters", only);
  help_line("  mkdir <path>      make a folder, and the folders on the way to it", only);
  help_line("  cp [-r] <from> <to>  copy a file, or a folder with -r, to a path or into a folder", only);
  help_line("  mv <from> <to>    move or rename a file or a folder; two disks copy and take the old one away", only);
  help_line("  rm [-r] <path>    take a file away, or a folder and everything inside it with -r", only);
  help_line("  rmdir <path>      take an empty folder away; one with something inside is `rm -r`", only);
  help_line("  lua               the prompt becomes the interpreter (`exit` or Ctrl+D leaves)", only);
  help_line("  lua --attach <c>  run <c> in the app in front (`run <id> &` first); inside an app: `!!lua <code>`", only);
  help_line("  log               last lines of the log ring", only);
  help_line("  log follow        the log as it is written; a line stops it (Control+C or Escape on a wire", only);
  help_continuation("                    without a terminal)", only);
  help_line("  stats [reset]     what each device cost: calls, time, last call", only);
  help_line("  verbose on|off    mirror the log to the console too", only);
  help_line("  clear             clear the screen", only);
  help_line("  terminal          ask the other end again whether it is a terminal, and take its cursor, its", only);
  help_continuation("                    colour and its line editor if it answers", only);
  help_line("  ansi [on|off]     the escape codes of this terminal: `off` filters them out before the wire,", only);
  help_continuation("                    it is each terminal's own switch, and a session of an app is born plain", only);
  help_line("  mem count [off|big|all]  count every ask of the heap, or only the big ones", only);
  help_line("  reboot            restart", only);
  help_line("  poweroff          cut the power of the board, if it can (docs/50)", only);
  help_line("  deepsleep         sleep with the supply still on, and come back when a key is pressed", only);
  // **Two lines and not one with a comma** (0.158.0): `help` answers a word of the syntax, and a line that says
  // `exit, logout` answers neither of the two —the rule is `help pow` is not `power`, and a comma is not a
  // space— (docs/30).
  help_line("  exit              close this session of the console; a key opens it again (Ctrl+D the same)", only);
  help_line("  logout            the same as exit", only);
  help_line("three ESC in a row leave an app, or stop a command that waits", only);
  help_line("a path with spaces goes in quotes: cat \"res/el meu fitxer.txt\"", only);
  // **A word that answers to nothing is said and not swallowed**: `help` alone lists them all, and a person who
  // typed a command that is not there is one line away from the whole list (0.88.1, docs/30).
  if (only != nullptr && g_help_written == 0) {
    error_out("no such command: ");
    out(only);
    newline();
    out("  `help` lists them all");
    newline();
    return;
  }
  // **And the foot, when the list is all of it**: how many commands there are and how to ask for one, which is what a person who has come
  // this far needs to know (0.190.238, docs/30).
  if (only == nullptr) {
    out("\r\n");
    out(kStyleQuiet);
    out("  `help <command>` for one of them, and `help` with no word for this list");
    out(kStyleOn);
    newline();
  }
}

// **The version, with the colours of the house** (0.190.289): the name and the figure are what a person came to read (the cyan of the title), and
// the board is the context (the grey of the middle) —the text is exactly the usual one and `ansi off` leaves it the same (docs/30).
void print_version() {
  out(kStyleKey);
  out("lunokOS ");
  out(kStyleHead);
  out(kVersion);
  out(kStyleOn);
  out("  ");
  out(kStyleQuiet);
  out("board ");
  out(kStyleKey);
  out(platform().id());
  out(kStyleOn);
  // The board and the emulator are both true at once on the PC (docs/85).
  if (platform().emulator()) {
    out(" (emulator)");
  }
  newline();
}

void print_caps() {
  title("what this board has");
  const hal::Caps& caps = platform().caps();
  for (uint32_t i = 0; i < hal::cap_count(); ++i) {
    const bool has = caps.has(static_cast<hal::Capability>(hal::cap_bit(i)));
    // **The yes and the no with the colour of the log** (0.190.238): the green and the red that `log.cpp` uses for a level, that is
    // a person reads it without counting the letters (docs/30, docs/50).
    out("  ");
    out(kStyleKey);
    out(hal::cap_name(i));
    const size_t len = strlen(hal::cap_name(i));
    spaces((len < kRowKeyColumns) ? (kRowKeyColumns - len) : 1);
    out(kStyleOn);
    out("  ");
    out(has ? kStyleYes : kStyleNo);
    out(has ? "yes" : "no");
    out(kStyleOn);
    newline();
  }
}

// **`sessions`: the session memories that are in the PSRAM right now, and the ones that are only a file on the disk** (0.189.7):
// who holds one, under which key, how many bytes, and **the path of the VFS of the cold copy** —which is the difference
// between a cache this board has today and a cache it will still have after a restart, and the thing a person needs to see
// to know that a session was parked— (docs/30, docs/70, docs/75). The rows come from the same table the allocator gives back
// when the memory is short, so what a person reads is what the board is really holding.
// **One row of `sessions` on the glass, and the two numbers its tail needs** (0.189.36): a visitor and not an array of rows,
// because the sessions of this board are however many the apps have asked for and the stack of the task that prints them is
// eight kilobytes —an array of rows was a ceiling dressed as a caller, and a session that did not fit in it was a session a
// person could not see— (docs/30, docs/75).
struct SessionRows {
  uint32_t rows = 0;
  uint32_t in_memory = 0;
};

bool print_one_session(const session::Entry& row, void* user) {
  SessionRows* mine = static_cast<SessionRows*>(user);
  ++mine->rows;
  if (row.in_memory) ++mine->in_memory;
  const char* place = row.in_memory ? (row.on_disk ? "memory+disk" : "memory    ") : "disk only  ";
  // **The quotes are stuck to the name** (0.189.16): it was `'%-12s'`, so a key of four letters came out as `'apps        '`
  // and the column that a person reads was padded inside the quotes; the padding is now outside them.
  char quoted[24];
  snprintf(quoted, sizeof(quoted), "'%s'", row.key);
  char line[120];
  snprintf(line, sizeof(line), "  %-14s %-14s %7u B  %s %s\r\n", row.app, quoted, static_cast<unsigned>(row.size), place,
           row.path);
  out(line);
  return true;
}

void print_sessions() {
  title("the memories a session is holding");
  char value[64];
  char held[24];
  human_bytes(session::bytes_held(), held, sizeof held);
  snprintf(value, sizeof value, "%u block(s), %s", static_cast<unsigned>(session::count()), held);
  row("session memory", value);
  SessionRows mine;
  (void)session::each(print_one_session, &mine);
  if (mine.rows == 0) out("  (none: no app is holding a cache)\r\n");
  if (mine.rows > 0 && mine.in_memory < mine.rows) {
    out("  ");
    out_num(mine.rows - mine.in_memory);
    out(" of them are only a file, at ");
    out(session::kDoor);
    out("\r\n");
  }
  // **And how many live in the banked memory** (0.190.174): two rooms and not one —the PSRAM of the board and the four
  // megabytes behind the chip's switcher—, and a person looking at a board that is short of memory needs to know which one
  // is full (docs/30, docs/75).
  if (session::banked() > 0) {
    out("  ");
    out_num(session::banked());
    out(" of them are in the banked memory\r\n");
  }
}

void print_mem() {
  title("memory");
  char value[64];
  char other[24];
  const pal::HeapInfo heap = pal::system().heap();
  if (heap.valid) {
    human_bytes(heap.free_bytes, value, sizeof value);
    row("free heap", value);
    human_bytes(heap.min_free_bytes, value, sizeof value);
    row("min free heap", value);
    // **What a page could still take**: the free bytes can be in pieces, and a block that does not fit in
    // any of them fails on a heap with room to spare. The board has the number and so does the emulator
    // (docs/75, docs/85).
    human_bytes(heap.largest_free_bytes, value, sizeof value);
    row("largest block", value);
    // **And what the house has to give, with what somebody has eaten of it** (0.192.92, the owner: *«Are we sure we are getting the memory
    // really used?»*): the three lines above are what is left; this one is what is left **against what there was**, which is the
    // question —a board with 158 KB free of 380 is a healthy board and one with 158 KB free of 8 000 was comparing the RAM with the
    // PSRAM (docs/75).
    if (heap.total_bytes > 0) {
      const uint32_t used = (heap.total_bytes > heap.free_bytes) ? (heap.total_bytes - heap.free_bytes) : 0;
      human_bytes(used, value, sizeof value);
      human_bytes(heap.total_bytes, other, sizeof other);
      snprintf(value + strlen(value), sizeof value - strlen(value), " of %s (%u %%)", other,
               static_cast<unsigned>((used * 100u) / heap.total_bytes));
      row("ram in use", value);
    }
  } else {
    row("heap", "not available on this build");
  }
  // **What is left of the stack of this task**: a page of controls, a font of outlines and the interpreter
  // share it, and an overflow does not say so —it corrupts a backtrace and reboots— so the number is here
  // (docs/75).
  const int32_t stack_left = pal::system().stack_free();
  if (stack_left >= 0) {
    human_bytes(static_cast<uint64_t>(stack_left), value, sizeof value);
    row("stack left", value);
  }
  // The extra memory of the board (the PSRAM of the Paper), with the three numbers that are not the
  // same: what the chip says it has, what the CPU can address, and what is left. It was one number
  // and it read as a bug —`4067 of 8192 KB`— because a pool of 4 MB was counted against an 8 MB chip
  // (docs/75). On a board with none, the line says so and that is not an error.
  const hal::ExtraMemory extra = platform().extra_memory();
  if (extra.chip_bytes > 0) {
    human_bytes(extra.free_bytes, value, sizeof value);
    human_bytes(extra.total_bytes, other, sizeof other);
    snprintf(value + strlen(value), sizeof value - strlen(value), " of %s usable", other);
    row("extra memory", value);
    human_bytes(extra.chip_bytes, other, sizeof other);
    snprintf(value + strlen(value), sizeof value - strlen(value), ", of %s on the chip (psram)", other);
    row("", value);
    // **And the biggest piece it could give in one block is not printed** (1.2.17, the owner's T5S3 Pro): that number
    // is a walk of the whole TLSF pool holding the heap's lock with the interrupts masked, and on eight megabytes it
    // outlived the interrupt watchdog; the bytes free are the number a person reads here (docs/75, docs/95).
  } else {
    row("extra memory", "none on this board");
  }
  // **The megabytes the chip has behind the bank switcher** (0.190.173): the other half of the
  // Paper's and the Koala's 8 MB, which cannot be handed to an app as a pointer —the chip moves them
  // in and out of a window— and for that reason they were not in the line above. `mem himem` proves
  // that they hold what is written there (docs/50, docs/75).
  if (extra.himem_bytes > 0) {
    human_bytes(extra.himem_free_bytes, value, sizeof value);
    human_bytes(extra.himem_bytes, other, sizeof other);
    snprintf(value + strlen(value), sizeof value - strlen(value), " free of %s", other);
    row("himem", value);
    human_bytes(extra.himem_window_bytes, other, sizeof other);
    snprintf(value, sizeof value, "%s of window (bank switching)", other);
    row("", value);
  }
  // **The virtual machine, if there is one at this moment** (0.192.91, the owner: *«the mem command has to include the cost of the lua
  // virtual machine at that moment (if it is active)»*): the interpreter of an app is the biggest single thing this system asks for and
  // it lives between two turns, that is, a memory table that does not count it is saying which heap is left **without saying who has
  // eaten it**. The number is the one of its allocator, which is the one that has the ceiling, and `mem lua` breaks it down by house —RAM of the chip and
  // PSRAM— because these two are not the same (0.192.93, docs/20, docs/75).
  if (luabind::running()) {
    human_bytes(static_cast<uint64_t>(luabind::used_bytes()), value, sizeof value);
    human_bytes(static_cast<uint64_t>(luabind::limit_bytes()), other, sizeof other);
    snprintf(value + strlen(value), sizeof value - strlen(value), " now of %s allowed", other);
    row("lua", value);
  }
  // The last app, if one has run: what it asked for and what it was allowed.
  if (luabind::limit_bytes() > 0) {
    human_bytes(static_cast<uint64_t>(luabind::peak_bytes()), value, sizeof value);
    human_bytes(static_cast<uint64_t>(luabind::limit_bytes()), other, sizeof other);
    snprintf(value + strlen(value), sizeof value - strlen(value), " of %s allowed", other);
    row("lua peak / limit", value);
  }
  // **The memories of a session an app is keeping** (0.179.0): the first thing the allocator gives back when a block does not
  // fit, so a person looking at a board that is short of memory sees what is being held and by whom it is held (docs/30,
  // docs/75).
  if (session::count() > 0) {
    human_bytes(session::bytes_held(), value, sizeof value);
    snprintf(value + strlen(value), sizeof value - strlen(value), " in %u block(s)", static_cast<unsigned>(session::count()));
    row("session memory", value);
  }
  pal::IQueue* queue = pal::system().queue();
  snprintf(value, sizeof value, "%u of %u", static_cast<unsigned>(queue->size()), static_cast<unsigned>(queue->capacity()));
  row("event queue", value);
  human_bytes(static_cast<uint64_t>(log_bytes()), value, sizeof value);
  row("log ring", value);
  // **And what the wire has left behind on the way** (1.0.0): a board whose console is a real UART may abandon a piece
  // of a write when the line does not move, and what a person has to be able to see is the number —if it is not zero, what is missing on the
  // port is the system's and not the terminal's, which is the difference that costs an afternoon of looking— (docs/30, docs/50, docs/75).
  pal::IConsole* console = serial::console();
  const uint32_t left = (console != nullptr) ? console->the_bytes_left_behind() : 0;
  if (left > 0) {
    snprintf(value, sizeof value, "%u B", static_cast<unsigned>(left));
    row("wire left behind", value);
  }
  // **And the books, in one line** (0.190.0): `mem blocks` shows them one by one; here it is enough to know that they are there and **what is not
  // there**, because a list that is not all of it has to say so where it is looked at (docs/75).
  if (pal::memory_slots() == 0) {
    row("memory books", "none on this build");
  } else {
    snprintf(value, sizeof value, "%u block(s) of %u rows, %u ask(s) not written down",
             static_cast<unsigned>(pal::memory_live()), static_cast<unsigned>(pal::memory_slots()),
             static_cast<unsigned>(pal::memory_lost()));
    row("memory books", value);
  }
}

// **The test of the bank switcher** (0.190.173): a block of 32 KB —the unit the bank maps— written and read
// back in the memory that is left behind the switcher of the chip, which is the half of the PSRAM of the Paper and of the Koala that
// cannot be given to anybody as a pointer. If what comes back is not what went there, what fails is the hardware and not the command
// (docs/30, docs/50, docs/75).
void print_mem_himem() {
  const hal::ExtraMemory extra = platform().extra_memory();
  if (extra.himem_bytes == 0) {
    out("  himem              none on this board: this chip has no bank switcher\r\n");
    return;
  }
  char line[128];
  snprintf(line, sizeof(line),
           "  himem              %u KB behind the bank switcher, %u KB free, %u KB of window\r\n",
           static_cast<unsigned>(extra.himem_bytes / 1024), static_cast<unsigned>(extra.himem_free_bytes / 1024),
           static_cast<unsigned>(extra.himem_window_bytes / 1024));
  out(line);
  out("  32 KB written and read back: ");
  out(platform().extra_memory_round_trip(hal::kExtraMemoryBlockBytes) ? "yes\r\n" : "no\r\n");
}

// **`mem lua`: the cost of the virtual machine, broken down** (0.192.91, the owner: *«and mem lua (this one I want you to do now)»*), and **where
// it lives** (0.192.93, the owner: *«What kind of memory is it talking about? 384.1Kb is a lot... where does it get it from? which part is dram which psram which
// other kinds?»*). Every row answers a different question and none is the sum of another:
//
//   · **asked for** is what its allocator has asked for: the sum of the bytes of every live Lua value (a string, a table, a
//     closure, the state), which is the number that has to square with the ceiling;
//   · **arena** is what the PAL has given for all of it, in segments, and **arena in RAM** and **arena in PSRAM** split those
//     segments between the two houses of the board: every Lua value lives inside the arena, so the books of the memory see the
//     segments and not the thousands of small blocks a machine has open (1.2.15, docs/20, docs/75);
//   · **worst** is the worst moment (the number that says whether the app was about not to fit) and **how full** the piece of the ceiling that is full;
//   · **outside it** are the session memories, which live outside the allocator of the interpreter (docs/30, docs/20, docs/75).
//
// **There is no row of the collector** and it is on purpose: `lua_gc(LUA_GCCOUNT)` in this Lua returns exactly the same sum
// (`totalbytes + GCdebt`, which is what the allocator has given and taken away), so a row that copies it is the same number two
// times with two names. What was not known was which house each piece went to, and that is what there is now (0.192.93).
//
// Without an interpreter the command says so instead of writing zeros, because zero bytes and «it is not there» are not the same (docs/30).
void print_mem_lua() {
  if (!luabind::running()) {
    out("  ");
    out(kStyleQuiet);
    out("no interpreter is up: start an app, or `lua` for the prompt");
    out(kStyleOn);
    newline();
    return;
  }
  title("the interpreter");
  char value[64];
  char other[24];
  const size_t now = luabind::used_bytes();
  const size_t peak = luabind::peak_bytes();
  const size_t limit = luabind::limit_bytes();
  const luabind::ArenaStats arena = luabind::arena();
  const char* who = luabind::app_id();
  row("running", (who != nullptr && who[0] != '\0') ? who : "the prompt's own");
  human_bytes(static_cast<uint64_t>(now), value, sizeof value);
  row("asked for", value);
  human_bytes(static_cast<uint64_t>(arena.reserved_bytes), value, sizeof value);
  snprintf(value + strlen(value), sizeof value - strlen(value), " in %u segment(s)",
           static_cast<unsigned>(arena.segments));
  row("arena", value);
  human_bytes(static_cast<uint64_t>(arena.reserved_in_ram), value, sizeof value);
  snprintf(value + strlen(value), sizeof value - strlen(value), " in %u segment(s)",
           static_cast<unsigned>(arena.segments_in_ram));
  row("arena in RAM", value);
  human_bytes(static_cast<uint64_t>(arena.reserved_in_extra), value, sizeof value);
  snprintf(value + strlen(value), sizeof value - strlen(value), " in %u segment(s)",
           static_cast<unsigned>(arena.segments_in_extra));
  row("arena in PSRAM", value);
  human_bytes(static_cast<uint64_t>(peak), value, sizeof value);
  if (limit > 0) {
    human_bytes(static_cast<uint64_t>(limit), other, sizeof other);
    snprintf(value + strlen(value), sizeof value - strlen(value), " of %s allowed (peak)", other);
  }
  row("worst", value);
  if (limit > 0) {
    const unsigned used = static_cast<unsigned>((now * 100u) / limit);
    snprintf(value, sizeof value, "%u%% of the ceiling", used);
    row("how full", value);
  }
  // **And what the interpreter does not count**: the session memories the app has asked the kernel for, which live outside its allocator and
  // are the first ones given when a block does not fit (docs/30, docs/75).
  if (session::count() > 0) {
    human_bytes(static_cast<uint64_t>(session::bytes_held()), value, sizeof value);
    snprintf(value + strlen(value), sizeof value - strlen(value), " in %u block(s) of session memory",
             static_cast<unsigned>(session::count()));
    row("outside it", value);
  }
}

// **What a Bluetooth device is, by what it declares itself** (0.190.196, the owner: *«I don't believe it does not catch a single name! nor identify
// the type, nor any extra info (battery signal… I don't know some more data)»*). The advertisement carries the **appearance** —a sixteen bit word of the
// register of Bluetooth— and the **services** it offers, and they are the answer to «what is this» when the device does not say what it is called. The tables are
// short on purpose: what is not there is not invented (docs/50, docs/85).
// **What this board is, in one sentence** (0.190.204, and the same since 0.191.0): it was the word of the mode written in a sentence because
// «on, a both» is not; now the mode does not exist and the sentence does not change either —what a person reads at the prompt is what the board is
// to the other end, and it is always the same— (docs/30, docs/50).
// **The three services, with what is off too** (0.200.14, the owner: *«I want a bt dev that says which ones are active and which are not»*): the line
// used to come out only when one of the two was open, so «it is not there» and «it is closed» read the same and the beacon never came out.
// Now there are always three lines, each one with its on or its off, and the beacon one says the four numbers it is on the air with (docs/30, docs/50).
void say_the_bt_services() {
  char line[kPrintCap];
  out("  beacon: ");
  if (bt::beacon_on()) {
    snprintf(line, sizeof(line), "on, %s (major %u, minor %u, %d dBm at one metre)", bt::beacon_uuid_text(bt::beacon_uuid()),
             static_cast<unsigned>(bt::beacon_major()), static_cast<unsigned>(bt::beacon_minor()),
             static_cast<int>(bt::beacon_power()));
    out(line);
  } else {
    out("off");
  }
  newline();
  out("  battery: ");
  out(bt::battery_on_now() ? "on" : "off");
  if (bt::battery_on_now()) out(" (0x180F, the level is readable and notified)");
  newline();
  out("  console: ");
  out(bt::console_on_now() ? "on" : "off");
  if (bt::console_on_now()) out(" (NUS, the shell of this system over BLE)");
  newline();
}

// **Whether the escape codes go out to the other end** (0.200.14): what a person chose —`ansi on` or `ansi off`— wins, and when nobody has
// chosen anything the answer is the probe's, which is born false and only turns on if the terminal has answered that it understands the cursor and the colour
// (docs/30, docs/50, docs/85).
bool the_codes_go_out() {
  pal::IConsole* console = pal::system().console();
  if (console == nullptr) return false;
  if (cfg::ansi_chosen()) return cfg::ansi_on();
  return console->speaks_ansi();
}

const char* device_phrase() {
  // **The word of what the board is says what it is saying on the air** (0.194.0): with the beacon on the device end is not offering a
  // keyboard, and a line that said «a keyboard and a mouse» would be half a truth the other way round from the one of 0.191.0 (docs/30, docs/50).
  return bt::beacon_on() ? "a beacon" : "a keyboard and a mouse";
}

// **The state of the radio, whole and with what is off too** (0.200.14, the owner: *«the messages of cfg and bt give room for error... I want a
// bt dev that says which ones are active and which are not»*): the radio, the two ends and the three services, each one with its on or its off,
// because a list that only shows what is on leaves what is not there as a riddle. `bt` and `bt dev` both ask for it
// (docs/30, docs/50).
// **The state of a radio that is not a keyboard** (0.200.75): in this band Bluetooth is an A2DP source —the board makes the sound and a
// speaker receives it—, so what `bt` has to say is not how many reports the other end has asked for but **who is listening and what
// is playing**. And the side that is not there is said: a command that promises a sink this build does not carry is worse than one that keeps quiet
// (docs/30, docs/50).
void say_the_a2dp_status() {
  char buf[kPrintCap];
  out("bluetooth: ");
  out(a2dp::is_on() ? "on" : "off");
  newline();
  out("  mode: source (this board makes the sound)");
  newline();
  out("  name: ");
  out((a2dp::local_name()[0] != '\0') ? a2dp::local_name() : "(off)");
  newline();
  snprintf(buf, sizeof(buf), "  state: %s", a2dp::state());
  out(buf);
  newline();
  if (a2dp::connected()) {
    out("  sink: ");
    out(a2dp::peer_name());
    if (a2dp::peer_name()[0] == '\0') out("(no name)");
    out("  ");
    out(a2dp::peer_address());
    newline();
  } else {
    out("  sink: none (bt scan, then bt connect <n>)");
    newline();
  }
  snprintf(buf, sizeof(buf), "  tone: %s", a2dp::tone_playing() ? "playing" : "silent");
  out(buf);
  newline();
  snprintf(buf, sizeof(buf), "  volume: %u %%", static_cast<unsigned>(a2dp::volume()));
  out(buf);
  newline();
  const char* why = a2dp::last_error();
  if (why != nullptr && why[0] != '\0') {
    out("  last: ");
    out(why);
    newline();
  }
  out("  bt on|off                     bring the source up, or take it down");
  newline();
  out("  bt scan [seconds]             look for speakers and headphones around");
  newline();
  out("  bt devices                    what the last scan found");
  newline();
  out("  bt connect <n|name|address>   link to one of them");
  newline();
  out("  bt disconnect                 let it go");
  newline();
  out("  bt tone <hz> [ms] | silence   make it sound, and stop it");
  newline();
  out("  bt play [name] [tempo]        a tune from /apps/<name>/res/tune.txt (100 is its own tempo)");
  newline();
  out("  bt volume [0-100]             how loud the tone and the tunes are, and it is kept");
  newline();
  out("  bt sink                       not in this build: there is no receiver here");
  newline();
}

// **The words of this band** (0.200.75): the source has its own verbs and they are not the keyboard's, so they are
// dispatched here and not mixed with `bt dev` and `bt host` (docs/30, docs/50).
// **The name of a note, in hertz** (0.200.77): the same twelve names Lua uses —a letter, an optional `#` or `b`, and the octave—, and
// what is not a note says so and is not guessed. A table of twelve semitones and the formula of 440, which is the same one of the app (docs/30).
bool note_hz(const char* text, uint16_t& out) {
  if (text == nullptr) return false;
  size_t len = strlen(text);
  if (len < 2) return false;
  int semitone = -1;
  switch (text[0] | 0x20) {
    case 'c': semitone = 0; break;
    case 'd': semitone = 2; break;
    case 'e': semitone = 4; break;
    case 'f': semitone = 5; break;
    case 'g': semitone = 7; break;
    case 'a': semitone = 9; break;
    case 'b': semitone = 11; break;
    default: return false;
  }
  size_t at = 1;
  if (text[at] == '#') {
    ++semitone;
    ++at;
  } else if (text[at] == 'b') {
    --semitone;
    ++at;
  }
  if (at >= len) return false;
  char* end = nullptr;
  const long octave = strtol(text + at, &end, 10);
  if (end == text + at || (end != nullptr && *end != '\0')) return false;
  if (octave < -1 || octave > 9) return false;
  const int midi = 12 * (static_cast<int>(octave) + 1) + semitone;
  const double hz = 440.0 * pow(2.0, (midi - 69) / 12.0);
  if (hz < 20.0 || hz > 12000.0) return false;
  out = static_cast<uint16_t>(hz + 0.5);
  return true;
}

// **`bt play [name] [tempo]`** (0.200.77, the owner: *«make an app that plays Für Elise with tones»*, and the app does not fit with the font on): the
// melody lives in **one file** —`/apps/<name>/res/tune.txt`, one `<note> <sixteenths>` a line— and this command reads it, turns it into
// steps and hands it to the driver, which the sound task walks. So the prompt does not wait eight seconds and the app `elise`
// reads the same file: a single copy of the melody (docs/30, docs/50, docs/75).
bool play_a_tune(const char* name, long tempo_percent) {
  static hal::A2dpStep steps[64];
  char path[80];
  snprintf(path, sizeof(path), "/apps/%s/res/tune.txt", name);
  // **The whole file in a block of the prompt's stack and not of the heap**: a melody is a kilobyte and what does not fit says so (docs/30).
  static char text[1536];
  size_t len = 0;
  if (!vfs::read_file(path, text, sizeof(text) - 1, len)) {
    out("bluetooth: there is no tune at ");
    out(path);
    newline();
    return true;
  }
  text[len] = '\0';
  const uint32_t sixteenth = (tempo_percent > 0)
                                 ? static_cast<uint32_t>((150L * tempo_percent) / 100L)
                                 : 150u;
  uint8_t count = 0;
  char* line = text;
  while (line != nullptr && *line != '\0' && count < 64) {
    char* next = strchr(line, '\n');
    if (next != nullptr) *next++ = '\0';
    if (*line != '#' && *line != '\0' && *line != '\r') {
      char note[16] = {0};
      char beats[8] = {0};
      if (sscanf(line, "%15s %7s", note, beats) == 2) {
        uint16_t hz = 0;
        const long sixteenths = strtol(beats, nullptr, 10);
        if (note_hz(note, hz) && sixteenths > 0) {
          steps[count].hz = hz;
          steps[count].ms = static_cast<uint16_t>(sixteenths * sixteenth);
          ++count;
        }
      }
    }
    line = next;
  }
  if (count == 0) {
    out("bluetooth: the tune at ");
    out(path);
    out(" has no note this build can read\r\n");
    return true;
  }
  // **What has been understood, in the log**: the count and the slot of a sixteenth are what tell a melody that was read wrong from one that
  // could not sound (docs/30, docs/50).
  log_printf(pal::kLogInfo, "SHELL", "the tune of %s: %u note(s), a sixteenth of %u ms", name,
             static_cast<unsigned>(count), static_cast<unsigned>(sixteenth));
  if (!a2dp::tune(steps, count)) {
    out("bluetooth: the tune did not start");
    if (a2dp::last_error()[0] != '\0') {
      out(": ");
      out(a2dp::last_error());
    }
    newline();
    return true;
  }
  char said[64];
  snprintf(said, sizeof(said), "bluetooth: playing %s (%u note(s)), and it ends on its own\r\n", name,
           static_cast<unsigned>(count));
  out(said);
  return true;
}

bool the_a2dp_words(char words[][kWordCap], size_t count) {
  char buf[kPrintCap];
  if (count == 0 || strcmp(words[0], "status") == 0) {
    say_the_a2dp_status();
    return true;
  }
  if (strcmp(words[0], "on") == 0) {
    if (!a2dp::start(nullptr)) {
      out("bluetooth: the source did not come up");
      if (a2dp::last_error()[0] != '\0') {
        out(": ");
        out(a2dp::last_error());
      }
      newline();
      return true;
    }
    // **The name is the source's and not the keyboard's** (0.200.75): in this band the keyboard service is not there and its name does not
    // mean anything; what the speaker will see is what the source has announced (docs/30, docs/50).
    // **And the warning this board needs** (0.200.77, after seeing `lua: not enough memory` in it): the source of this band holds
    // the memory an interpreter needs —measured: 54 KB free with it up and 205 KB at the boot—, so a source turned on by hand and an
    // app do not fit at the same time. What has to be done is to let the app ask for it itself, which is what `speaker`, `tones` and
    // `elise` (docs/30, docs/50, docs/75).
    out("bluetooth: the source is up, and it is called ");
    out((a2dp::local_name()[0] != '\0') ? a2dp::local_name() : "(no name)");
    newline();
    out("  it holds the memory an app needs: let the app ask for it (`run speaker`) instead of turning it on first\r\n");
    return true;
  }
  if (strcmp(words[0], "off") == 0) {
    a2dp::stop();
    out("bluetooth: off\r\n");
    return true;
  }
  // **The side this build does not carry, said with the reason** (0.200.75): a receiver would need the sink half of A2DP, and the
  // sound would go the other way (docs/30, docs/50).
  if (strcmp(words[0], "sink") == 0) {
    out("bluetooth: this build carries the source only: it makes the sound and a speaker receives it\r\n");
    out("  the sink half is not in this driver\r\n");
    return true;
  }
  if (strcmp(words[0], "scan") == 0) {
    uint32_t ms = 5000;
    if (count > 1) {
      const long seconds = strtol(words[1], nullptr, 10);
      if (seconds > 0) ms = static_cast<uint32_t>(seconds) * 1000;
    }
    if (!a2dp::discover(ms)) {
      out("bluetooth: the inquiry did not start");
      if (a2dp::last_error()[0] != '\0') {
        out(": ");
        out(a2dp::last_error());
      }
      newline();
      return true;
    }
    snprintf(buf, sizeof(buf), "bluetooth: looking around for %u s\r\n", static_cast<unsigned>(ms / 1000));
    out(buf);
    return true;
  }
  if (strcmp(words[0], "devices") == 0) {
    const uint8_t total = a2dp::peer_count();
    snprintf(buf, sizeof(buf), "bluetooth: %u device(s)\r\n", static_cast<unsigned>(total));
    out(buf);
    for (uint8_t i = 0; i < total; ++i) {
      hal::A2dpPeer peer;
      if (!a2dp::peer(i, peer)) continue;
      snprintf(buf, sizeof(buf), "  %u. %-24s %02x:%02x:%02x:%02x:%02x:%02x  %d dBm\r\n", static_cast<unsigned>(i + 1),
               (peer.name[0] != '\0') ? peer.name : "(no name)", peer.address[0], peer.address[1], peer.address[2],
               peer.address[3], peer.address[4], peer.address[5], static_cast<int>(peer.rssi));
      out(buf);
    }
    if (total == 0) out("  nothing yet (bt scan)\r\n");
    return true;
  }
  if (strcmp(words[0], "connect") == 0) {
    if (count < 2) {
      out("bluetooth: bt connect <n|name|address>\r\n");
      return false;
    }
    bool ok = false;
    const long index = strtol(words[1], nullptr, 10);
    if (index > 0 && index <= 255) {
      ok = a2dp::connect(static_cast<uint8_t>(index - 1));
    } else {
      ok = a2dp::connect_to(words[1]);
    }
    if (!ok) {
      out("bluetooth: it did not answer");
      if (a2dp::last_error()[0] != '\0') {
        out(": ");
        out(a2dp::last_error());
      }
      newline();
      return true;
    }
    out("bluetooth: linking, and the state is ");
    out(a2dp::state());
    newline();
    return true;
  }
  if (strcmp(words[0], "disconnect") == 0) {
    a2dp::disconnect();
    out("bluetooth: letting it go\r\n");
    return true;
  }
  if (strcmp(words[0], "tone") == 0) {
    if (count < 2) {
      out("bluetooth: bt tone <hz> [ms]\r\n");
      return false;
    }
    const long hz = strtol(words[1], nullptr, 10);
    const uint32_t ms = (count > 2) ? static_cast<uint32_t>(strtoul(words[2], nullptr, 10)) : 0;
    if (!a2dp::tone(static_cast<uint32_t>(hz), ms)) {
      out("bluetooth: the tone did not start");
      if (a2dp::last_error()[0] != '\0') {
        out(": ");
        out(a2dp::last_error());
      }
      newline();
      return true;
    }
    snprintf(buf, sizeof(buf), "bluetooth: %ld Hz%s\r\n", hz, (ms == 0) ? " until `bt silence`" : "");
    out(buf);
    return true;
  }
  if (strcmp(words[0], "silence") == 0) {
    a2dp::silence();
    out("bluetooth: silent\r\n");
    return true;
  }
  // **`bt volume [0-100]`** (0.200.80): the level that is inside the samples, stored in the store like the switch of Bluetooth. Without a
  // number it answers with what there is, which is what every door of this house does (docs/30, docs/50).
  if (strcmp(words[0], "volume") == 0) {
    if (count > 2) {
      usage_out("usage: bt volume [0-100]\r\n");
      return false;
    }
    if (count == 2) {
      char* end = nullptr;
      const long asked = strtol(words[1], &end, 10);
      if (end == words[1] || (end != nullptr && *end != '\0') || asked < 0 || asked > 100) {
        out("bluetooth: the volume is a number of 0 to 100\r\n");
        return false;
      }
      if (!a2dp::set_volume(static_cast<uint8_t>(asked))) {
        out("bluetooth: the driver did not take that volume\r\n");
        return false;
      }
    }
    snprintf(buf, sizeof(buf), "bluetooth: the volume is %u %%\r\n", static_cast<unsigned>(a2dp::volume()));
    out(buf);
    return true;
  }
  // **`bt play [name] [tempo]`** (0.200.77): the melody of the file, which plays by itself and does not block the prompt (docs/30, docs/50).
  if (strcmp(words[0], "play") == 0) {
    const char* name = (count > 1) ? words[1] : "elise";
    const long tempo = (count > 2) ? strtol(words[2], nullptr, 10) : 0;
    return play_a_tune(name, tempo);
  }
  out("bluetooth: this board sends sound, so the words are on|off, scan, devices, connect, disconnect, tone, silence, play and volume\r\n");
  return false;
}

void say_the_bt_status() {
  char buf[kPrintCap];
  // **Three lines and no more** (0.190.195, the owner: *«You could be clearer: bluetooth: on/off, device: on/off, host: on/off»*): the whole
  // radio first and then each end, which is what a person wants to know at a glance; the detail of each one goes behind its
  // word, and not in a sentence that mixes the two sides (docs/30, docs/50).
  if (!bt::available()) {
    out("bluetooth: this board has no radio\r\n");
    out("  device: off\r\n");
    out("  host: off\r\n");
    return;
  }
  const bool device = bt::is_on();
  const bool host = bt::host_is_up();
  out(device || host ? "bluetooth: on\r\n" : "bluetooth: off\r\n");
  // **The address of this board, which is the real half of the beacon** (0.200.14, the owner: *«may the bt command show the mac of the beacon»*): it is the
  // radio's own address, the one the other side sees in its list and the one the UUID of the beacon ends in, so with the two lines
  // together one can know which board the beacon that somebody else is looking at belongs to (docs/30, docs/50).
  out("  address: ");
  out(bt::address_text());
  newline();
  out("  device: ");
  out(device ? "on" : "off");
  // **A beacon is not offered to anybody: it is said** (0.194.0): the lines of a link —connected, asked for the reports— do not apply to a
  // device that does not accept one, and what a person wants to know is with which numbers it is on the air (docs/30, docs/50).
  if (bt::beacon_on()) {
    // **The numbers are on the beacon line and not twice** (0.200.14): the device line says *what* this board is on the air and the
    // beacon line says with which four numbers, so repeating them here was saying half of the job twice (docs/30, docs/50).
    out(", a beacon\r\n");
    out("  host: ");
    out(host ? "on" : "off");
    if (!bt::can_host()) {
      out(" (this build has no host side)");
    } else if (host) {
      out(bt::host_connected() ? ", a keyboard is writing into this console" : ", free (bt host scan)");
    }
    newline();
    say_the_bt_services();
    return;
  }
  if (device) {
    out(", ");
    out(device_phrase());
    // **Connected and listened to are two things, and `bt status` only said one** (0.190.295, the owner: *«it connects, but it does not seem to send the
    // signals of the mouse»*): a link where the other side has not written the CCCD yet is a link where nothing travels, so the
    // line says both things —`bt::reports_enabled()` is the same number the page reads with `bt.ready()`— (docs/30, docs/50).
    if (!bt::connected()) {
      out(", offered");
    } else {
      out(", a device is connected");
      // **And which of the two reports** (0.191.0): the board publishes two, and the other end may have turned one on and not the other —so
      // «it asked for the reports» fell short and what a person wants to know is whether the pointer has a door (docs/30, docs/50).
      if (!bt::reports_enabled()) {
      out(" and it has not asked for the reports yet");
      } else if (bt::reports_enabled("keyboard") && bt::reports_enabled("mouse")) {
      out(" and it asked for both reports");
      } else {
      out(bt::reports_enabled("mouse") ? " and it asked for the mouse report" : " and it asked for the keyboard report");
      }
    }
  }
  newline();
  out("  host: ");
  out(host ? "on" : "off");
  if (!bt::can_host()) {
    out(" (this build has no host side)");
  } else if (host) {
    out(bt::host_connected() ? ", a keyboard is writing into this console" : ", free (bt host scan)");
  }
  newline();
  // **The details of what is at the other end**: the lights the host asked for and the mouse that is moving, which are two things a
  // person cannot see any other way (docs/30, docs/50).
  if (host && bt::host_connected()) {
    if (bt::leds() != 0) {
      snprintf(buf, sizeof(buf), "  the lights it was told: caps %s, num %s, scroll %s",
             (bt::leds() & 0x02) != 0 ? "on" : "off", (bt::leds() & 0x01) != 0 ? "on" : "off",
             (bt::leds() & 0x04) != 0 ? "on" : "off");
      out(buf);
      newline();
    }
    if (bt::mouse_seen()) {
      snprintf(buf, sizeof(buf), "  a mouse: %d, %d and button(s) %u", static_cast<int>(bt::mouse_x()),
             static_cast<int>(bt::mouse_y()), static_cast<unsigned>(bt::mouse_buttons()));
      out(buf);
      newline();
    }
  }
    say_the_bt_services();
}


const char* appearance_name(uint16_t appearance) {
  switch (appearance) {
    case 0x0040: return "phone";
    case 0x0080: return "computer";
    case 0x00C0: return "watch";
    case 0x0140: return "display";
    case 0x0180: return "remote";
    case 0x02C0: return "scanner";
    case 0x0340: return "heart rate";
    case 0x03C1: return "keyboard";
    case 0x03C2: return "mouse";
    case 0x03C3: return "joystick";
    case 0x03C4: return "gamepad";
    case 0x0900: return "pulse oximeter";
    case 0x0940: return "weight scale";
    case 0x0C41: return "television";
    case 0x0C42: return "set-top box";
    default: return nullptr;
  }
}

const char* service_name(uint16_t service) {
  switch (service) {
    case 0x1800: return "access";
    case 0x1801: return "gatt";
    case 0x180A: return "device info";
    case 0x180D: return "heart rate";
    case 0x180F: return "battery";
    case 0x1812: return "HID";
    case 0x181A: return "environment";
    case 0x1108: return "headset";
    case 0x110A: return "audio source";
    case 0x110B: return "audio sink";
    case 0x111E: return "hands-free";
    case 0x111F: return "phone";
    default: return nullptr;
  }
}

// **The books of the memory** (0.190.0, the owner: *«could we make a list of pointer, size and who asked for it?»*): the blocks of the
// books, **the biggest first**, with the module and the app that asked for each one and the sum per owner —because a leak is a
// name and a number and not a figure alone— (docs/75). The two arrays are of the call and not of the system: the shell runs at the prompt,
// where the stack is the only thing that is free, and a person who wants more runs the command again after freeing something.
const uint32_t kShownBlocks = 12;
const uint32_t kShownOwners = 8;

// **`mem stacks`: the hole of each stack** (0.200.51, the owner: *«I have the feeling that there is a huge hole wasted»*). `mem` says
// how much stack is left in the task that asks, and that is not enough to decide anything: the seventeen kilobytes of the turn, the eight of the
// line editor and the five that the NimBLE host is given are all holes of a different size, and the one that matters is the one
// nobody walks in. The table says, for every task, **what it has been given and what it has never touched**, and at the end the number that answers the
// question: how many kilobytes have been given to stacks and how many have not been used (docs/50, docs/75).
void print_mem_stacks() {
  pal::ISystem::StackRow rows[24] = {};
  const uint8_t count = pal::system().stack_rows(rows, 24);
  if (count == 0) {
    out("  ");
    out(kStyleQuiet);
    out("this band cannot list its tasks: ");
    out(kStyleWarn);
    out("no stack is written down");
    out(kStyleOn);
    out("\r\n");
    return;
  }
  title("the stacks of the tasks");
  // **The fattest first**: the row that takes the most bytes is the one a person came to look at, so the table is
  // sorted by what the task **has eaten** and not by what it has been given (docs/30).
  for (uint8_t i = 1; i < count; ++i) {
    pal::ISystem::StackRow one = rows[i];
    uint8_t j = i;
    while (j > 0 && (rows[j - 1].allocated - rows[j - 1].free_bytes) < (one.allocated - one.free_bytes)) {
      rows[j] = rows[j - 1];
      --j;
    }
    rows[j] = one;
  }
  char line[24];
  out("  ");
  out(kStyleQuiet);
  out("task");
  out(kStyleOn);
  spaces(14);
  out(kStyleQuiet);
  out("given");
  out(kStyleOn);
  spaces(7);
  out(kStyleQuiet);
  out("used");
  out(kStyleOn);
  spaces(7);
  out(kStyleQuiet);
  out("spare");
  out(kStyleOn);
  newline();
  uint32_t given = 0;
  uint32_t spared = 0;
  for (uint8_t i = 0; i < count; ++i) {
    const pal::ISystem::StackRow& one = rows[i];
    const uint32_t used = (one.allocated > one.free_bytes) ? (one.allocated - one.free_bytes) : 0;
    given += one.allocated;
    spared += one.free_bytes;
    out("  ");
    out(kStyleHead);
    out(one.name);
    out(kStyleOn);
    spaces((strlen(one.name) < 16) ? (16 - strlen(one.name)) : 0);
    snprintf(line, sizeof(line), "%5u B", static_cast<unsigned>(one.allocated));
    out(line);
    snprintf(line, sizeof(line), "%6u B", static_cast<unsigned>(used));
    out(line);
    snprintf(line, sizeof(line), "%7u B", static_cast<unsigned>(one.free_bytes));
    // **What has not been touched, in amber when it is more than the half**: a stack that is half empty is the number a person is looking
    // for, and a number that says it with the colour does not force anybody to divide anything (docs/30).
    out((one.free_bytes * 2u > one.allocated) ? kStyleWarn : kStyleOn);
    out(line);
    out(kStyleOn);
    newline();
  }
  snprintf(line, sizeof(line), "%u", static_cast<unsigned>(given));
  out("  ");
  out(kStyleQuiet);
  out("stacks: ");
  out(kStyleOn);
  out(line);
  out(" B given, ");
  snprintf(line, sizeof(line), "%u", static_cast<unsigned>(spared));
  out(kStyleWarn);
  out(line);
  out(kStyleOn);
  out(" B never touched\r\n");
}

// **The table of the books, with the palette of the house** (0.190.289, the owner: *«the "mem blocks" command has no colours»*): the same numbers and
// the same columns as before —`ansi off` leaves every line exactly as it was— with the who of a row in the grey of a subject, the counts in
// the cyan of what matters and the units in the grey of what nobody came to read. **The ones that do not fit, in amber**: a row that did not fit
// is the number that says the books are losing something (docs/30, docs/75).
void print_mem_blocks() {
  if (pal::memory_slots() == 0) {
    out("  ");
    out(kStyleQuiet);
    out("the books are off on this build: ");
    out(kStyleWarn);
    out("no block is written down");
    out(kStyleOn);
    out("\r\n");
    return;
  }
  title("the blocks of the memory");
  pal::MemoryBlock rows[kShownBlocks] = {};
  const uint32_t total = pal::memory_blocks(rows, kShownBlocks);
  char line[32];
  out("  ");
  snprintf(line, sizeof(line), "%u", static_cast<unsigned>(total));
  out(kStyleHead);
  out(line);
  out(kStyleOn);
  out(" block(s) written down in ");
  snprintf(line, sizeof(line), "%u", static_cast<unsigned>(pal::memory_slots()));
  out(kStyleHead);
  out(line);
  out(kStyleOn);
  out(" rows, ");
  snprintf(line, sizeof(line), "%u", static_cast<unsigned>(pal::memory_lost()));
  out(pal::memory_lost() > 0 ? kStyleWarn : kStyleOn);
  out(line);
  out(kStyleOn);
  out(" ask(s) did not fit");
  newline();
  // **And what the books are of** (0.192.99, the owner: *«why don't I see an improvement in ram?»* looking at this same table): a book can only
  // count what passes through the door of this house (`pal::extra_memory()`); the stacks FreeRTOS makes, what the IDF asks for, the
  // radio driver and the LittleFS go through `pvPortMalloc` and **are not there**, so a table full of blocks of the PSRAM does not say
  // anything about the kilobytes of the chip's RAM that `mem` counts in `ram in use` (docs/50, docs/75).
  out("  ");
  out(kStyleQuiet);
  out("this house's door only: the stacks FreeRTOS makes, the IDF and the radio do not pass through it");
  out(kStyleOn);
  newline();
  pal::MemoryBill bills[kShownOwners] = {};
  const uint32_t owners = pal::memory_bills(bills, kShownOwners);
  if (owners > 0) {
    out("  ");
    out(kStyleHead);
    out("who                 blocks        bytes");
    out(kStyleOn);
    newline();
  }
  for (uint32_t i = 0; i < owners; ++i) {
    char who[32];
    if (bills[i].app[0] != '\0') {
      snprintf(who, sizeof(who), "%s (%s)", pal::memory_owner_word(static_cast<pal::MemoryOwner>(bills[i].owner)), bills[i].app);
    } else {
      snprintf(who, sizeof(who), "%s", pal::memory_owner_word(static_cast<pal::MemoryOwner>(bills[i].owner)));
    }
    char number[16];
    out("  ");
    field_left(who, 18, kStyleKey);
    out(" ");
    snprintf(number, sizeof(number), "%u", static_cast<unsigned>(bills[i].blocks));
    field_right(number, 6, kStyleHead);
    out("  ");
    snprintf(number, sizeof(number), "%u", static_cast<unsigned>(bills[i].bytes));
    field_right(number, 11, kStyleHead);
    out(" ");
    out(kStyleQuiet);
    out("B");
    out(kStyleOn);
    newline();
  }
  if (total > 0) {
    out("  ");
    out(kStyleHead);
    out("the blocks, the biggest first:");
    out(kStyleOn);
    newline();
  }
  for (uint32_t i = 0; i < total && i < kShownBlocks; ++i) {
    char who[32];
    if (rows[i].app[0] != '\0') {
      snprintf(who, sizeof(who), "%s (%s)", pal::memory_owner_word(static_cast<pal::MemoryOwner>(rows[i].owner)), rows[i].app);
    } else {
      snprintf(who, sizeof(who), "%s", pal::memory_owner_word(static_cast<pal::MemoryOwner>(rows[i].owner)));
    }
    char number[16];
    out("  ");
    snprintf(number, sizeof(number), "%u", static_cast<unsigned>(rows[i].bytes));
    field_right(number, 11, kStyleHead);
    out(" ");
    out(kStyleQuiet);
    out("B");
    out(kStyleOn);
    // **And which memory it is of** (0.192.99): the pointer alone does not say it to a person —`0x3c37…` is the extra memory on this chip and
    // nothing on another—, and it is the first thing a person reading the table wants to know when the question is where the memory
    // went (docs/50, docs/75).
    const bool in_the_extra = pal::extra_memory().in_the_extra(rows[i].block);
    out("  ");
    out(kStyleQuiet);
    snprintf(number, sizeof(number), "%p", static_cast<const void*>(rows[i].block));
    out(number);
    out(kStyleOn);
    out("  ");
    out(kStyleQuiet);
    out(in_the_extra ? "psram" : "ram  ");
    out(kStyleOn);
    out("  ");
    out(kStyleKey);
    out(who);
    out(kStyleOn);
    newline();
  }
  if (total > kShownBlocks) {
    char number[16];
    out("  ");
    out(kStyleQuiet);
    out("... and ");
    snprintf(number, sizeof(number), "%u", static_cast<unsigned>(total - kShownBlocks));
    out(number);
    out(" more; the smallest is ");
    snprintf(number, sizeof(number), "%u", static_cast<unsigned>(rows[kShownBlocks - 1].bytes));
    out(number);
    out(" B");
    out(kStyleOn);
    newline();
  }
}

// The app list is not stored anywhere: it is walked and printed as it is found,
// one manifest at a time (docs/40).
// **And the count of the uses rides along when the page that counts is read** (0.189.14): `context` is a `PrintApps` or
// nothing, and with it a line says how many times the app has been opened and an app that was already printed in that
// order is not printed twice.
struct PrintApps {
  const usage::Table* uses = nullptr;  // the count of the uses, or nullptr when the listing is not in that order
  bool skip_used = false;              // true for the pass that prints the apps the count does not name
  uint32_t printed = 0;                // the lines that went to the glass, so a board with no app says it
};

bool print_app(const apps::Entry& entry, void* context) {
    // **The list is everything there is on the disk** (1.0.5, the owner: *«The apps command has to show all the apps, but marking the not
  // compatible ones»*): an app of another board was already listed with the boards it wants, and the one that wants a table or a piece of
  // hardware this build has not got was **hidden** —which left an app on a person's disk and no trace of where it was—. Now it is there with its
  // mark and the long reason is said by `apps info` (docs/40).
  PrintApps* print = static_cast<PrintApps*>(context);
  const uint32_t opened = (print != nullptr && print->uses != nullptr) ? usage::count_of(*print->uses, entry.id) : 0;
  if (print != nullptr && print->skip_used && opened > 0) return true;
  const size_t id_len = strlen(entry.id);
  const size_t version_len = strlen(entry.version);
  // **The name rules and what surrounds it is the frame** (0.190.277, the owner: *«the apps command is missing colours»*): the listing was the
  // only one of this house that printed without the palette —`ls`, `mounts`, `caps` and `help` have had it since the 0.190.238 and
  // this table was left plain—, so the id takes the cyan of a name that matters (the folder of `ls`, the mount of `mounts`), the
  // version the grey of what nobody came to read, and the title stays the white of a value. **The codes do not count as characters**:
  // the padding is the same and `ansi off` leaves this line exactly as it was, letter for letter (docs/30, docs/85).
  out("  ");
  out(kStyleHead);
  out(entry.id);
  spaces((id_len < 16) ? (16 - id_len) : 1);
  out(kStyleQuiet);
  out(entry.version);
  spaces((version_len < 10) ? (10 - version_len) : 1);
  out(kStyleOn);
  out(entry.title);
  // **The app of the card says so** (0.87.1): the same id may sit on the flash and on the card, and the two are presented
  // apart —`<id>` and `<id>-SD`— so a person who is trying a version can read which of the two copies each line is
  // (0.88.20, docs/40, docs/70). **In the grey of what is not what one came to read** (0.190.277): it is an aside, not a
  // warning and not a value (docs/30).
  if (entry.on_card) {
    out("  ");
    out(kStyleQuiet);
    out("[card]");
    out(kStyleOn);
  }
  // **The mark, in the amber of the warning** (0.190.277, and the same for the three things that may be missing since 1.0.5): an app of
  // another board says the boards it wants, and one that is short of a table or of a piece of hardware says which one —`[needs a2dp]`
  // is the flavour, and the whole sentence («needs the A2DP source, which only the `m5-atom-lite-bluedroid-idf` band carries») is in `apps
  // info`— (docs/40).
  if (!apps::runs_here(entry)) {
    out("  ");
    out(kStyleWarn);
    if (!entry.works_here) {
      out("[needs ");
      for (uint32_t i = 0; i < entry.board_count; ++i) {
        out((i == 0) ? "" : " or ");
        out(entry.boards[i]);
      }
      out("]");
    } else {
      out("[needs ");
      out(entry.lacks[0] != '\0' ? entry.lacks : "more");
      out("]");
    }
    out(kStyleOn);
  }
  // **Why this line is above the one under it** (0.189.14): the listing is ordered by how many times an app has been
  // opened, and a list in an order nobody can see the reason of is a list that looks shuffled. The number is only said
  // when the person asked for that order with `cfg sort on` (docs/30, docs/40).
  if (opened > 0) {
    out("  ");
    out(kStyleQuiet);
    out("[");
    out_num(opened);
    out(opened == 1 ? " use]" : " uses]");
    out(kStyleOn);
  }
  newline();
  if (print != nullptr) ++print->printed;
  return true;
}

// **The apps of the disk, in the order the person asked for** (0.189.14): with `cfg sort on` the list goes from the app
// that has been opened most to the least and then the ones nobody has opened yet, and without it the list is the door's,
// which is what it always was (docs/30, docs/40, docs/75).
//
// **The counted apps are read one by one** (`apps::read`) and the rest by a single walk, which is what keeps the listing
// what it was: no table of apps in memory, no ceiling on how many there may be, and the same walk as before for the ones
// the count does not name.
void print_apps() {
  usage::Table uses;
  const uint8_t counted = cfg::sort_by_usage() ? usage::read(uses) : 0;

  PrintApps print;
  if (counted > 0) {
    print.uses = &uses;
    // **From the most used to the least**, and an id the disk no longer has is skipped: the count of an app that was
    // removed stays in the block, because the day it comes back its number comes with it (docs/40).
    for (uint8_t i = 0; i < uses.rows; ++i) {
      if (uses.count[i] == 0) continue;
      apps::Entry entry;
      if (!apps::read(uses.ids[i], entry)) continue;
      print_app(entry, &print);
    }
    // **And the ones that have never been opened come after**, in the door's order: an app that has just been installed
    // has no count yet and it belongs on the list, after the ones the person uses (docs/40).
    print.skip_used = true;
  }

  (void)apps::for_each(nullptr, &print_app, &print);
  if (print.printed == 0) {
    // **An empty table says so in the grey of the house** (0.190.277), like the `(nothing here)` of `ls`: it is not an error and it must not shout
    // more than what would have been there (docs/30).
    out("  ");
    out(kStyleQuiet);
    out("no apps");
    out(kStyleOn);
    newline();
  }
}


// **`panel`**: which rectangle a partial paint asks the glass for, and whether it takes one that does not start at the
// edge of its own image (0.179.12). The rule of the 0.118.7 costs the pixels between that edge and the change on every
// partial paint —**the whole height of the page for a cell at the bottom of a launcher**— and it was decided on a night
// where the panel was never selected again after the splash (0.118.9), so it is a question a person can put to the
// glass and read in the log: `paint 24,60 108x242` instead of `paint 0,274 168x242` (docs/30, docs/50).
// **The eight shapes of `panel` in one line** (0.200.49, the eighth in 1.0.12): the shapes of this command are the measure of
// the glass —the edge of a partial paint, the bus, the sixteen levels, an area benched, the waveform, its bias, the temperature its
// range is chosen by and the way a picture goes out—, and a help that names half of them is a person who does not know that the other
// half is there (docs/30, docs/50).
const char kPanelUsage[] =
    "panel [edge|box] | panel bus [mhz] | panel bars | panel bench | panel wave [name] | panel vcom [mv] | "
    "panel temp [c|auto] | panel flush [rows|burst|2bit]\r\n";

bool command_panel(const char* rest) {
  char both[2][kWordCap];
  size_t many = 0;
  if (!read_words(rest, both, 2, many)) return false;
  if (many == 0) {
    if (!display::available()) {
      out("panel: no glass on this board\r\n");
      return true;
    }
    out(display::partial_from_the_box() ? "panel: a partial paint starts at the box of the change\r\n"
                                        : "panel: a partial paint starts at the left edge of the image\r\n");
    out("panel: the pixels go out as ");
    out(display::flush_style_name(display::flush_style()));
    out("\r\n");
    // **A single usage line for the whole command** (0.200.49): the two doors of `panel` said two different halves of it —one
    // without `bars` and `vcom`, the other without `bus` and `flush`—, so neither of the two said how the command is
    // (docs/30).
    out(kPanelUsage);
    return true;
  }
  // **`panel bars`** (0.190.45): the sixteen levels of the glass, drawn as sixteen vertical bars, black on the left and white
  // on the right. **It is not a command for a person reading a manual: it is the measure** —a panel whose mid greys are
  // missing looks like a handful of wide bars, and what says whether the driver, the waveform or the VCOM are where they belong is counting
  // how many steps are seen— (docs/50, docs/95).
  if (strcmp(both[0], "bars") == 0) {
    hal::ISurface* glass = display::surface();
    if (glass == nullptr) {
      out("panel: this board has no glass\r\n");
      return true;
    }
    const uint16_t wide = glass->width();
    const uint16_t tall = glass->height();
    const uint16_t each = static_cast<uint16_t>(wide / 16u);
    for (uint16_t i = 0; i < 16; ++i) {
      glass->fill_rect(static_cast<uint16_t>(i * each), 0, (i == 15) ? static_cast<uint16_t>(wide - i * each) : each, tall,
                       static_cast<uint8_t>(i));
    }
    if (!display::present(hal::UpdateMode::kGc16)) {
      out("panel: the glass did not take the bars\r\n");
      return false;
    }
    out("panel: sixteen bars, black on the left\r\n");
    return true;
  }
  // **`panel wave`** (0.190.134 → 0.190.136, the owner: *«can you change `epdiy_ED047TC2.h` and we try the C1? The colours in the C2 do not seem
  // quite right... the 2, 4 and 8 colours look fine, but the 16 not so much»*, and then *«could you add all the waveforms?»* and *«that on
  // putting "panel wave" it says the current one and gives the list»*). With no argument it says which one is used and **lists the eight the build carries**, with
  // the modes and the temperature ranges of each table; with a name it changes it. What decides which one is used is a pointer of the state
  // of epdiy, so the change is hot and the next paint consults the new table (docs/50, docs/95).
  if (strcmp(both[0], "wave") == 0) {
    if (many < 2) {
      out("panel: the waveform is ");
      out(display::waveform());
      out("\r\n");
      for (uint8_t i = 0;; ++i) {
        uint8_t modes = 0;
        uint8_t ranges = 0;
        const char* name = display::waveform_at(i, &modes, &ranges);
        if (name == nullptr) break;
        char said[96];
        snprintf(said, sizeof(said), "%s %-9s %u mode(s), %u temperature range(s)\r\n",
                 (strcmp(name, display::waveform()) == 0) ? "  *" : "   ", name, static_cast<unsigned>(modes),
                 static_cast<unsigned>(ranges));
        out(said);
      }
      out("panel wave <name>\r\n");
      return true;
    }
    if (!display::set_waveform(both[1])) {
      out("panel: this build does not carry that waveform\r\n");
      return false;
    }
    out("panel: the waveform is ");
    out(display::waveform());
    out("\r\n");
    return true;
  }
  // **`panel temp [c|auto]`** (1.0.12, the owner: *«is the temperature range manual?»*): the panel's table has seven ranges of three
  // degrees and epdiy chooses one at **every paint**, but the board we gave it always answered twenty degrees; now the thermometer
  // of the chip answers. This number is what decides which range is painted, and what a person can do with this command is **put it
  // by hand** to compare two ranges on the same picture and give it back to the chip with `auto` (docs/30, docs/50, docs/95).
  if (strcmp(both[0], "temp") == 0) {
    // **A board without glass has no range to choose** (1.0.12): the five boards without a panel answer `panel` with
    // a sentence and not with a zero, so this shape of the command does the same before saying any number
    // (docs/30, docs/50).
    if (!display::available()) {
      out("panel: no glass on this board\r\n");
      return true;
    }
    if (many < 2) {
      // **Where the number comes from, said whole** (1.0.12): three answers and not two —the chip's thermometer, a number a person held, or
      // the constant the board has always given—, because whoever reads the prompt has to know whether what is there is a measurement or a
      // number nobody has measured (docs/30, docs/50).
      const char* from = display::temperature_is_held() ? "a number a person held, `panel temp auto` gives it back"
                           : display::temperature_is_measured() ? "the chip's own thermometer"
                                                                : "the board's own number, which measures nothing";
      char said[160];
      snprintf(said, sizeof(said), "panel: the waveform is chosen for %d C (%s)\r\n", display::temperature(), from);
      out(said);
      out("panel temp <celsius> | panel temp auto\r\n");
      return true;
    }
    if (strcmp(both[1], "auto") == 0) {
      if (!display::clear_temperature()) {
        out("panel: this glass has no thermometer of its own to follow\r\n");
        return false;
      }
      char said[96];
      snprintf(said, sizeof(said), "panel: the waveform follows the chip again, %d C\r\n", display::temperature());
      out(said);
      return true;
    }
    const int celsius = atoi(both[1]);
    // **The limits are the chip's and not the table's**: a number a person holds may be outside the seven ranges on purpose —to see
    // what epdiy does when no range covers it—, but ‑40 and 85 are where the sensor of this chip stops meaning anything (docs/50).
    if (celsius < -40 || celsius > 85) {
      out("panel: a temperature is between -40 and 85 C\r\n");
      return false;
    }
    if (!display::set_temperature(celsius)) {
      out("panel: this glass has no waveform to choose a range of\r\n");
      return false;
    }
    char said[96];
    snprintf(said, sizeof(said), "panel: the waveform is chosen for %d C\r\n", display::temperature());
    out(said);
    return true;
  }
  // **`panel bench`** (0.190.123, the owner: *«I want you to make that 60hz thing possible»*). Three qualities and three areas, and what each one really costs:
  // what a paint of this panel takes is **the area and the mode** —the waveform of this glass has twenty-two phases for `du` and thirty-eight for
  // `gc16`— so the number that decides whether an animation is possible is this one, and not one of memory. The measuring paint **turns the area** so that
  // epdiy sees a real change in it and it turns it an even number of times, so the picture ends where it was; the first time is discarded because it is not the
  // steady state, and the mean of three is given. The last number is the ceiling of pictures per second that mode allows at that area (docs/50, docs/95).
  if (strcmp(both[0], "bench") == 0) {
    hal::ISurface* glass = display::surface();
    if (glass == nullptr) {
      out("panel: this board has no glass\r\n");
      return true;
    }
    // **The sizes of the glass and not the ones of the page** (0.190.124): the page of this glass is 540×960 and the glass is 960×540, so asking for it
    // with `width()` asked for an area that does not fit and the whole page was discarded in silence —which is what happened the first time— (docs/50).
    const uint16_t wide = glass->glass_width();
    const uint16_t tall = glass->glass_height();
    struct Shape {
      const char* name;
      uint16_t x;
      uint16_t y;
      uint16_t w;
      uint16_t h;
    };
    // **The three areas this house really paints**: the whole page, the strip of the bar and a cell of the launcher with its name (docs/50).
    const Shape shapes[3] = {
        {"the whole page", 0, 0, wide, tall},
        {"a strip of 48 rows", 0, 0, wide, static_cast<uint16_t>((tall > 48) ? 48 : tall)},
        {"a cell of 120x80", 0, 0, static_cast<uint16_t>((wide > 120) ? 120 : wide),
         static_cast<uint16_t>((tall > 80) ? 80 : tall)},
    };
    const hal::UpdateMode modes[3] = {hal::UpdateMode::kDu, hal::UpdateMode::kGc16, hal::UpdateMode::kGl16};
    {
      char said[96];
      snprintf(said, sizeof(said), "panel: counting at %u MHz, and the glass flips while it does (it ends where it started)\r\n",
               static_cast<unsigned>(display::bus_mhz()));
      out(said);
    }
    // **And the processor at the top while it lasts** (0.190.138, the owner's log: `error flag is set: 400` and `line buffer underrun occurred!`): the
    // render of epdiy prepares the lines in two tasks while the DMA eats them, so it **needs the whole processor**: at eighty
    // megahertz the queues run out and the paint comes out half done. The kernel already asks for it when it paints a page; a command that paints thirty-six times
    // without going through the kernel has to ask for it itself (docs/50, docs/95).
    power::hold_cpu(power::kBusyMhz, 0, "a bench of the panel");
    bool any = false;
    for (const hal::UpdateMode mode : modes) {
      for (const Shape& shape : shapes) {
        uint32_t most = 0;
        uint32_t least = 0xFFFFFFFFu;
        uint32_t total = 0;
        bool took = true;
        // **An even number of paints leaves the glass as it was** (0.190.124): every call turns the area and the next one turns it back —it is its own
        // undo—, so one too many and the picture the person is looking at stays turned until something else repaints it (docs/50).
        int calls = 0;
        int measures = 0;
        for (int turn = 0; turn < 4; ++turn) {
          const uint32_t took_ms =
              glass->paint_for_the_count(shape.x, shape.y, shape.w, shape.h, mode);
          if (took_ms == 0) break;
          ++calls;
          if (turn == 0) continue;  // the first one is the rails coming up, not the paint
          if (took_ms > most) most = took_ms;
          if (took_ms < least) least = took_ms;
          total += took_ms;
          ++measures;
        }
        if (calls == 0) continue;
        if ((calls % 2) != 0) {
          // **I si el compte ha quedat senar, es desgira** (0.190.124): count is not a measurement, it is the way back (docs/50).
          (void)glass->paint_for_the_count(shape.x, shape.y, shape.w, shape.h, mode);
          took = false;
        }
        if (!took) continue;
        any = true;
        const uint32_t mean = (measures > 0) ? (total / static_cast<uint32_t>(measures)) : 0;
        char said[128];
        snprintf(said, sizeof(said), "panel: %-4s %-18s %ux%u: %u ms (from %u to %u), %u a second at best\r\n",
                 hal::mode_name(mode), shape.name, static_cast<unsigned>(shape.w), static_cast<unsigned>(shape.h),
                 static_cast<unsigned>(mean), static_cast<unsigned>(least), static_cast<unsigned>(most),
                 static_cast<unsigned>((mean == 0) ? 0 : (1000u / mean)));
        out(said);
      }
    }
    power::rest_cpu("the bench of the panel is over");
    if (!any) out("panel: this glass cannot be told to paint for a count\r\n");
    return true;
  }
  // **`panel flush`** (0.189.66): three ways of sending the same picture, and the one that wins is the one measured on this
  // board. Nothing is remembered across a boot yet: the style lives as long as the run, because a setting that survives and
  // makes every page wrong is a board that has to be reflashed to come back (docs/50).
  if (strcmp(both[0], "flush") == 0) {
    if (many < 2) {
      out("panel: a picture goes out as ");
      out(display::flush_style_name(display::flush_style()));
      out("\r\n");
      return true;
    }
    hal::FlushStyle wanted = hal::FlushStyle::kRows;
    if (!display::flush_style_of(both[1], wanted)) {
      usage_out("usage: panel flush [rows|burst|2bit]\r\n");
      return false;
    }
    if (!display::set_flush_style(wanted)) {
      out("panel: this glass does not have that way\r\n");
      return false;
    }
    out("panel: ");
    out(display::flush_style_name(display::flush_style()));
    out("\r\n");
    return true;
  }
  // **`panel gate <us>`** (0.190.57): the time the gate of a line is open, which is what cuts the road from white to black into
  // steps and therefore decides how many greys the glass separates. **It is asked in microseconds and the comma is allowed** (`panel gate
  // 0.9`) because the step of this glass is finer than a microsecond; inside it is counted in nanoseconds. Changing it is a test
  // paint, and a flash per value is a session per value (docs/50, docs/95).
  if (strcmp(both[0], "gate") == 0) {
    if (many < 2) {
      if (display::gate_ns() == 0) {
        out("panel: this glass has no gate of its own\r\n");
        return true;
      }
      char said[64];
      snprintf(said, sizeof(said), "panel: the gate is open %u ns per line\r\n",
               static_cast<unsigned>(display::gate_ns()));
      out(said);
      return true;
    }
    const uint32_t whole = static_cast<uint32_t>(atoi(both[1]));
    uint32_t frac = 0;
    const char* dot = strchr(both[1], '.');
    if (dot != nullptr) {
      uint32_t scale = 100;
      for (const char* p = dot + 1; *p >= '0' && *p <= '9' && scale > 0; p++, scale /= 10) {
        frac += static_cast<uint32_t>(*p - '0') * scale;
      }
    }
    if (!display::set_gate_ns(whole * 1000u + frac * 10u)) {
      out("panel: the glass did not take that gate\r\n");
      return false;
    }
    char said[64];
    snprintf(said, sizeof(said), "panel: the gate is open %u ns per line\r\n",
             static_cast<unsigned>(display::gate_ns()));
    out(said);
    return true;
  }
  // **`panel vcom [mv]`** (0.190.60): the common voltage of the ink in millivolts, which is the only electrical number a driver can
  // turn and the one the factory firmware lets a person calibrate. A value inherited from another unit is a burnt page: if the
  // ink saturates at once, this is the number that has to be moved (docs/50, docs/95).
  if (strcmp(both[0], "vcom") == 0) {
    if (many < 2) {
      if (display::vcom_mv() == 0) {
        out("panel: this glass has no VCOM of its own\r\n");
        return true;
      }
      char said[56];
      snprintf(said, sizeof(said), "panel: VCOM is %u mV\r\n", static_cast<unsigned>(display::vcom_mv()));
      out(said);
      return true;
    }
    const uint32_t mv = static_cast<uint32_t>(atoi(both[1]));
    if (!display::set_vcom_mv(static_cast<uint16_t>(mv))) {
      out("panel: the supply did not take that VCOM\r\n");
      return false;
    }
    char said[56];
    snprintf(said, sizeof(said), "panel: VCOM is %u mV\r\n", static_cast<unsigned>(display::vcom_mv()));
    out(said);
    return true;
  }
  // **`panel bus <mhz>`** (0.189.77): the clock of the bus the pixels travel on, which is the last piece of a paint that is
  // still worth moving. It takes the place of a flash and a session per speed.
  if (strcmp(both[0], "bus") == 0) {
    if (many < 2) {
      if (display::bus_mhz() == 0) {
        out("panel: this glass has no bus of its own\r\n");
        return true;
      }
      char said[48];
      snprintf(said, sizeof(said), "panel: the pixels travel at %u MHz\r\n",
               static_cast<unsigned>(display::bus_mhz()));
      out(said);
      return true;
    }
    const uint32_t mhz = static_cast<uint32_t>(atoi(both[1]));
    if (!display::set_bus_mhz(mhz)) {
      out("panel: the bus did not take that clock\r\n");
      return false;
    }
    char said[48];
    snprintf(said, sizeof(said), "panel: %u MHz\r\n", static_cast<unsigned>(display::bus_mhz()));
    out(said);
    return true;
  }
  if (strcmp(both[0], "edge") != 0 && strcmp(both[0], "box") != 0) {
    usage_out("usage: ");
    usage_out(kPanelUsage);
    return false;
  }
  if (!display::set_partial_from_the_box(strcmp(both[0], "box") == 0)) {
    out("panel: this glass does not have the choice\r\n");
    return false;
  }
  out(strcmp(both[0], "box") == 0 ? "panel: box\r\n" : "panel: edge\r\n");
  return true;
}

// **`screenshot [<path>]`**: the screen, saved as a picture (0.192.59, the owner: *«A command to take a capture of the screen and choose
// output format (ics by default) "screenshoot /sd/capture.ics"»*). **The format is said by the extension**: `.ics` —four bits per pixel,
// the cheapest file this system has and the one it reads itself like any picture— and `.png`, which is what any program
// opens; a path with no extension is an `ICS1` and the command says the name it has written. **With no path it goes to `/sd/capture.ics`**, which is
// where a card makes it findable from any computer. The pixels are read from the glass one row at a time and do not go through any
// block of two hundred and sixty kilobytes (docs/30, docs/50, docs/70).
bool command_screenshot(const char* rest) {
  char words[1][kWordCap];
  size_t count = 0;
  if (!read_words(rest, words, 1, count)) return false;
  if (count > 1) {
    usage_out("usage: screenshot [<path>] (.ics, the default, or .png)\r\n");
    return false;
  }
  char path[128];
  if (count == 0) {
    snprintf(path, sizeof(path), "/sd/capture.ics");
  } else {
    snprintf(path, sizeof(path), "%s", words[0]);
  }
  char written[160];
  const char* code = "";
  const char* reason = "";
  if (!screenshot::capture(path, written, sizeof(written), code, reason)) {
    out("screenshot: ");
    out((reason[0] != '\0') ? reason : code);
    out("\r\n");
    return false;
  }
  out("screenshot: ");
  out(written);
  out("\r\n");
  return true;
}

// **`splash`**: the picture of a moment on the glass, washed whole, or the glass given back to paper. With no
// word it says which moments this build carries a picture for, which is the question a person asks before
// writing a picture of their own (0.111.0, docs/30, docs/92).
bool command_splash(const char* rest) {
  char words[1][kWordCap];
  size_t count = 0;
  if (!read_words(rest, words, 1, count)) return false;
  if (count == 0) {
    const uint8_t moments = splash::count();
    // **A build with no pictures of the moments has no glass to paint them on** (0.179.9): it says so instead of a usage
    // line that reads as a command that forgot its arguments (`LUNOK_GLASS`, docs/30, docs/50).
    if (moments == 0) {
      out("splash: no glass on this board\r\n");
      return true;
    }
    for (uint8_t i = 0; i < moments; ++i) {
      const splash::Kind kind = splash::at(i);
      const char* name = splash::word(kind);
      char path[96];
      out("  ");
      out(name);
      spaces(strlen(name) < 10 ? 10 - strlen(name) : 1);
      // **The picture that would be drawn** and not the plain name of the moment (0.178.5): a moment that carries
      // several drawings shows one of them at random, and a list that said `boot.png` while the boot draws `boot-3.bmp`
      // would be a list that lies (docs/30).
      if (splash::picture_of(kind, path, sizeof(path))) {
        out(path);
      } else {
        out("no picture");
      }
      out("\r\n");
    }
    out("splash [<moment>|hide|<path>]\r\n");
    return true;
  }
  if (strcmp(words[0], "hide") == 0) {
    if (!splash::hide()) {
      out("splash: ");
      out(splash::last_error());
      out("\r\n");
      return false;
    }
    out("splash: the glass is paper\r\n");
    return true;
  }
  // **A word of a moment or a path**: a picture the caller names is what an app or a person tries before it is
  // put where the system looks for it.
  const splash::Kind kind = splash::kind_of(words[0]);
  const bool painted = (kind != splash::kNone) ? splash::show(kind) : splash::show(words[0]);
  if (!painted) {
    out("splash: ");
    out(splash::last_error());
    out("\r\n");
    return false;
  }
  out("splash: ");
  out((kind != splash::kNone) ? splash::word(kind) : words[0]);
  out("\r\n");
  // **The strip of the system comes back over the picture** (0.164.3): the moment was asked for by a person, the page
  // is still the app's and the glass under the bar is not the bar any more (docs/30, docs/50). **And the page under it is
  // owed whole** (0.179.5): the picture is ink the page did not draw, so the app's next present is the whole view with the
  // pass that washes it —the same rule the boot follows— (docs/50).
  bar::refresh();
  ui::owe_the_page();
  return true;
}

// One line per mount: what it is, whether it can be written and how much room is
// left. Two of the numbers M4 asks for come from here (docs/90).
void print_mounts() {
  title("the file systems of this board");
  const uint32_t count = vfs::mount_count();
  char value[64];
  for (uint32_t i = 0; i < count; ++i) {
    const char* path = vfs::mount_path(i);
    const char* kind = vfs::mount_kind(i);
    out("  ");
    out(kStyleHead);
    out(path);
    const size_t path_len = strlen(path);
    spaces((path_len < 12) ? (12 - path_len) : 1);
    out(kStyleOn);
    out(kStyleQuiet);
    out(kind);
    spaces((strlen(kind) < 10) ? (10 - strlen(kind)) : 1);
    out(kStyleOn);
    // **Writable or not, with the colour of the log**: `rw` green and `ro` red, because it is what a person looks at before saving anything there
    // (0.190.238, docs/70).
    const bool writable = vfs::mount_writable(i);
    out(writable ? kStyleYes : kStyleNo);
    out(writable ? "rw" : "ro");
    out(kStyleOn);
    out("  ");

    uint64_t total = 0;
    uint64_t free_bytes = 0;
    if (vfs::space(path, total, free_bytes)) {
      // **The bytes that can be read** (0.190.238): `free 11.9 MB of 15.8 MB` is what the code already did by hand above the megabyte and
      // now it does it for the three units, also for a card of sixteen gigabytes, which in bytes is a number nobody counts
      // (docs/70).
      char free_text[24];
      human_bytes(free_bytes, free_text, sizeof free_text);
      human_bytes(total, value, sizeof value);
      snprintf(value + strlen(value), sizeof value - strlen(value), " in all");
      row_inline("free", free_text, value);
    } else {
      // Not "no room": the values of the NVS are not files and there is no byte count to
      // give. What there is, is a number of entries, and that is the number a person needs
      // before the next thing that has to be saved does not fit (docs/70).
      uint32_t used_entries = 0;
      uint32_t total_entries = 0;
      hal::IKeyValue* kv = platform().nvs();
      if (kv != nullptr && kv->stats(used_entries, total_entries)) {
        if (total_entries > 0) {
          snprintf(value, sizeof value, "%u of %u entries", static_cast<unsigned>(used_entries),
                   static_cast<unsigned>(total_entries));
        } else {
          snprintf(value, sizeof value, "%u entries", static_cast<unsigned>(used_entries));
        }
        row_inline("entries", "", value);
      } else {
        row_inline("space", "", "unknown");
      }
    }
    newline();
  }
}

class ListPrinter : public hal::ListSink {
 public:
  // **A name is the answer and the rest is the frame round it** (0.190.240, the owner: *«ls is the same, it needs a bit of style»*): the type and the
  // size in the grey of the middle of the glass, **the name of a folder in the cyan of the house and the one of a file in the usual white**, and the size in the
  // units that are read (`1.4 KB` and not `1433`). It is the first use of colour there is —a name that rules over what surrounds it— and the
  // usual comment already said it; what was missing was doing it (docs/30, docs/85).
  bool on_entry(const hal::ListEntry& entry) override {
    const bool folder = (entry.type == hal::NodeType::kDir);
    char size[24];
    human_bytes(entry.size, size, sizeof size);
    out("  ");
    out(kStyleQuiet);
    out(folder ? "<dir>   " : "file    ");
    out(kStyleOn);
    out(folder ? kStyleHead : kStyleOn);
    out(entry.name);
    out(kStyleOn);
    if (!folder) {
      out("  ");
      out(kStyleQuiet);
      out(size);
      out(kStyleOn);
    }
    newline();
    ++rows;
    return true;
  }

  // **And how many things there are**, which is what a person counts when the list is long and what tells them whether the folder is empty (docs/30).
  void summary() {
    out("  ");
    out(kStyleQuiet);
    if (rows == 0) {
      out("(nothing here)");
    } else {
      char line[32];
      snprintf(line, sizeof line, "%u entr%s", static_cast<unsigned>(rows), (rows == 1) ? "y" : "ies");
      out(line);
    }
    out(kStyleOn);
    newline();
  }

  uint32_t rows = 0;
};

// **Eight names and no more**: the hint of a path that is not there has to fit on one screen, and what is needed
// is seeing the name that is there next to the one that was typed (docs/30).
const uint8_t kHintEntries = 8;

// Prints the names of a directory as a list of one line, or counts them when `quiet` says so: the backend lends a
// name for the length of one call, so a header that says what is coming cannot wait for the walk to end (docs/50).
class NamePrinter : public hal::ListSink {
 public:
  explicit NamePrinter(bool quiet) : quiet_(quiet) {}
  bool on_entry(const hal::ListEntry& entry) override {
    if (shown_ == kHintEntries) {
      ++more_;
      return true;
    }
    if (!quiet_) {
      out((shown_ == 0) ? " " : ", ");
      out(entry.name);
    }
    ++shown_;
    return true;
  }
  uint8_t shown() const { return shown_; }
  uint32_t more() const { return more_; }

 private:
  bool quiet_;
  uint8_t shown_ = 0;
  uint32_t more_ = 0;
};

// **Where what was typed is**: a path that is not there is said with the piece that is there and what it holds,
// because seeing `apps` next to an `app` is what finds the letter that is missing. Without it, a `cannot list`
// leaves a person looking at a path that seems right (docs/30, docs/70).
void say_where_it_is(const char* path) {
  char trial[128];
  snprintf(trial, sizeof(trial), "%s", (path != nullptr) ? path : "");
  while (true) {
    char* slash = strrchr(trial, '/');
    if (slash == nullptr) return;
    // The last component goes; if what is left is not a directory, another one goes. The root is the last answer.
    if (slash == trial) {
      trial[1] = '\0';
    } else {
      *slash = '\0';
    }
    hal::Stat info;
    if (vfs::stat(trial, info) && info.type == hal::NodeType::kDir) {
      NamePrinter count(true);
      if (!vfs::list(trial, count) || count.shown() == 0) return;
      out("  ");
      out((strcmp(trial, "/") == 0) ? "the root" : trial);
      out(" has:");
      NamePrinter names(false);
      vfs::list(trial, names);
      if (names.more() > 0) {
        out(" and ");
        out_num(names.more());
        out(" more");
      }
      newline();
      return;
    }
    if (slash == trial) return;
  }
}

void list_at(const char* path) {
  hal::Stat info;
  if (!vfs::stat(path, info)) {
    error_out("no such directory: ");
    out(path);
    newline();
    say_where_it_is(path);
    return;
  }
  // **A file is listed too**: a person who asks about a path wants to know what is there, and a file has a name
  // and a size like any entry of a folder (docs/30).
  if (info.type != hal::NodeType::kDir) {
    hal::ListEntry one;
    const char* base = strrchr(path, '/');
    one.name = (base != nullptr) ? base + 1 : path;
    one.type = info.type;
    one.size = info.size;
    title(path);
    ListPrinter printer;
    printer.on_entry(one);
    return;
  }
  // **The path, at the top, and how many things there are, at the bottom** (0.190.240): a list of thirty names without saying which folder they are of is a list
  // that a person has to rebuild from memory, and an empty folder and a folder that could not be read look the same (docs/30, docs/70).
  title(path);
  ListPrinter printer;
  if (!vfs::list(path, printer)) {
    error_out("cannot list: ");
    out(path);
    newline();
    return;
  }
  printer.summary();
}

// cat: prints the file, and says which of the two things went wrong instead of
// one word for both. It looks first so a missing file is not an error inside the
// backend, which logs it (docs/70).
class StorageReadClock {
 public:
  explicit StorageReadClock(hal::IStorage* storage)
      : id_(meter::storage_id(meter::kOpRead, vfs::unit_of(storage))) {}
  ~StorageReadClock() { meter::add(id_, us_); }
  void begin() { start_ = meter::now_us(); }
  void end() { us_ += meter::now_us() - start_; }

 private:
  uint8_t id_;
  uint32_t start_ = 0;
  uint32_t us_ = 0;
};
bool print_file(const char* path) {
  hal::Stat info;
  if (!vfs::stat(path, info)) {
    error_out("no such file: ");
    out(path);
    newline();
    // **And where the one that is there lives**: the same `ls` does, because a path typed by hand gets it wrong the
    // same way in both (0.86.1, docs/30).
    say_where_it_is(path);
    return false;
  }
  if (info.type != hal::NodeType::kFile) {
    error_out("that is not a file: ");
    out(path);
    newline();
    return false;
  }
  hal::IStorage* storage = nullptr;
  char rel[128];
  if (!vfs::resolve(path, storage, rel, sizeof(rel)) || storage == nullptr) {
    error_out("cannot read: ");
    out(path);
    newline();
    return false;
  }

  // **The whole file and not its first thousand bytes** (4/11): this used to read one window of 1 024 B with
  // `vfs::read_file` and print it, so a `cat` of a page of `http` stopped after a screen and a half without saying
  // anything —the worst of both worlds, because a cut output looks like a cut file. It is read in windows up to the
  // end now, and what it costs is the wire: 1.3 MB at 115 200 baud is about two minutes, which is what the board
  // would take (docs/30, docs/50, docs/70).
  hal::FileSlot slot;
  StorageReadClock clock(storage);
  clock.begin();
  const bool opened = storage->open(rel, hal::OpenMode::kRead, slot);
  clock.end();
  if (!opened) {
    error_out("cannot read: ");
    out(path);
    newline();
    return false;
  }
  char buf[kPrintCap];
  uint32_t total = 0;
  char last = '\n';
  while (true) {
    clock.begin();
    const int32_t got = storage->read(slot, buf, static_cast<uint32_t>(sizeof(buf)));
    clock.end();
    if (got <= 0) break;
    out_bytes(buf, static_cast<size_t>(got));
    last = buf[got - 1];
    total += static_cast<uint32_t>(got);
  }
  clock.begin();
  storage->close(slot);
  clock.end();
  // A file that does not end in a newline gets one, or the prompt would be glued to its last line.
  if (total > 0 && last != '\n') newline();
  return true;
}

// **A file over the wire, with the port handed over** (0.192.61, the owner: *«Create a subcommand in serial called "send" "serial [send]
// [/path/filename]" that allows sending a file over the serial port, using the serial lock to avoid noise.»*). The lock is
// what does the work: while the port is handed over the system **writes nothing into it** —not the prompt, not the log mirror, not the
// table of a command—, so what reaches the other end of the cable is the file and nothing more (docs/30, docs/50).
//
// **And the bytes go in without the filter of the codes** (0.192.61): `out_bytes` strips the escape sequences because whoever writes
// a page means a colour, and a file is not a page —a binary with a `0x1b` inside would arrive changed and not even the size
// would match—. That is why this path takes the PAL console directly; what this command **says** does go through `out`,
// which is what makes a session of the Shell read the answer on its page.
const size_t kSendCap = 1024;

bool send_file_to_the_wire(const char* path) {
  hal::Stat info;
  if (!vfs::stat(path, info)) {
    error_out("no such file: ");
    out(path);
    newline();
    say_where_it_is(path);
    return false;
  }
  if (info.type != hal::NodeType::kFile) {
    error_out("that is not a file: ");
    out(path);
    newline();
    return false;
  }
  hal::IStorage* storage = nullptr;
  char rel[128];
  if (!vfs::resolve(path, storage, rel, sizeof(rel)) || storage == nullptr) {
    error_out("cannot read: ");
    out(path);
    newline();
    return false;
  }
  // **The file is opened before asking for the port** (0.192.61): a lock that wraps a file that cannot be read is a
  // silence for nothing, and the person would be left with the port handed over and without knowing why.
  hal::FileSlot slot;
  StorageReadClock clock(storage);
  clock.begin();
  const bool opened = storage->open(rel, hal::OpenMode::kRead, slot);
  clock.end();
  if (!opened) {
    error_out("cannot read: ");
    out(path);
    newline();
    return false;
  }

  pal::IConsole* wire = pal::system().console();
  if (wire == nullptr) {
    error_out("serial: this board has no port to send it to\r\n");
    clock.begin();
    storage->close(slot);
    clock.end();
    return false;
  }
  // **And if the port belongs to an app, the file does not go through it** (0.192.61): two things writing to the same cable is exactly what
  // the lock exists to prevent, so it is said whose it is and nothing is sent there. If the one holding it is **the person** (`serial
  // claim`), the lock is already there: it is used and it is not returned at the end, because it was not this command's.
  const bool already = serial::claimed();
  if (already && strcmp(serial::owner(), kPromptOwner) != 0) {
    error_out("serial: the port is ");
    error_out(serial::owner());
    error_out("'s: a file cannot go out through it\r\n");
    clock.begin();
    storage->close(slot);
    clock.end();
    return false;
  }
  if (!already && !serial::claim(kPromptOwner, "a file is going out")) {
    clock.begin();
    storage->close(slot);
    clock.end();
    return false;
  }

  const uint32_t started = pal::system().millis();
  char buf[kSendCap];
  uint32_t total = 0;
  bool aborted = false;
  bool stuck = false;
  while (true) {
    clock.begin();
    const int32_t got = storage->read(slot, buf, static_cast<uint32_t>(sizeof(buf)));
    clock.end();
    if (got <= 0) break;
    // **A chunk the line does not take whole is asked for again** (0.192.61): at 115 200 bauds what is in the queue of the
    // chip is smaller than the window, and taking the transfer as good when the `write` returns short is a cut file that
    // nobody sees until the other end opens it.
    size_t at = 0;
    while (at < static_cast<size_t>(got)) {
      const size_t went = wire->write(buf + at, static_cast<size_t>(got) - at);
      if (went == 0) {
        stuck = true;
        break;
      }
      at += went;
    }
    total += static_cast<uint32_t>(at);
    if (stuck || at < static_cast<size_t>(got)) break;
    // **And it can be stopped**: a file of one mega at 115 200 bauds is two minutes, and the key that stops the live log
    // (`log follow`) is the same one that stops this —Control+C—; whatever arrives meanwhile that is not this is dropped, which is the price
    // of looking into it (docs/30).
    char key = 0;
    if (wire->read(&key, 1) > 0 && key == 0x03) {
      aborted = true;
      break;
    }
  }
  clock.begin();
  storage->close(slot);
  clock.end();
  // **What is left inside the port is pushed before returning it** (0.192.61): a serial line keeps bytes in flight after the
  // `write`, so returning the port before the `flush` would make the queue of the log and the queue of the system mix.
  wire->flush();
  if (!already) (void)serial::release("the file went out");
  const uint32_t took = pal::system().millis() - started;

  // **And what happened is written when the port is no longer handed over**: while it was, `out` had nowhere to write. If the port was the
  // person's and it is still theirs, the answer does not reach the cable —the silence is the contract of `serial claim`— and the line of the
  // log is the only one that says it, and it is read with `serial release` and a `log` behind it (docs/30, docs/50).
  // **The two numbers, with the type the `printf` asks for** (0.192.97): in this tool `uint32_t` is `unsigned long`, and a `%u` with an
  // `unsigned long` is a warning the board spits out on every build; what rules the true type is the `static_cast`, and that is what the
  // rest of the file does (docs/80, docs/95).
  log_printf(aborted ? pal::kLogWarn : pal::kLogInfo, "SERIAL", "sent %u B of %s to the wire in %u ms%s",
             static_cast<unsigned>(total), path, static_cast<unsigned>(took),
             aborted ? " (stopped with Control+C)" : (stuck ? " (the port took nothing more)" : ""));
  if (!serial::claimed()) {
    (aborted ? error_out : good_out)(aborted ? "serial: stopped after " : "serial: ");
    out_num(total);
    out(" B of ");
    out(path);
    out(aborted ? " (Control+C)\r\n" : " went to the wire\r\n");
  }
  return !aborted && !stuck;
}

// Hexdump: a file as eight digits of offset, sixteen bytes in hex, and the same sixteen between bars.
// It is a command of the shell and not an app (docs/30, docs/70): it is how a person looks at the RTC
// memory or the FRAM when there is no app for it, and it must work before the interpreter does.
const size_t kHexChunk = 256;

void hexdump_row(uint32_t offset, const uint8_t* data, size_t len) {
  static const char kHex[] = "0123456789abcdef";
  char line[96];
  size_t at = 0;
  for (int shift = 28; shift >= 0; shift -= 4) {
    line[at++] = kHex[(offset >> shift) & 0x0F];
  }
  line[at++] = ' ';
  line[at++] = ' ';
  for (size_t i = 0; i < 16; ++i) {
    if (i > 0) line[at++] = ' ';
    if (i < len) {
      line[at++] = kHex[data[i] >> 4];
      line[at++] = kHex[data[i] & 0x0F];
    } else {
      // A short last row stays aligned with the ones above it.
      line[at++] = ' ';
      line[at++] = ' ';
    }
  }
  line[at++] = ' ';
  line[at++] = ' ';
  line[at++] = '|';
  for (size_t i = 0; i < 16; ++i) {
    if (i >= len) {
      line[at++] = ' ';
    } else {
      line[at++] = (data[i] >= 32 && data[i] <= 126) ? static_cast<char>(data[i]) : '.';
    }
  }
  line[at++] = '|';
  out_bytes(line, at);
  newline();
}

// The last byte that is not zero and whether there is one at all. The empty tail is not printed: a
// memory is mostly zeros and the zeros teach nothing (docs/70).
bool hexdump_scan(hal::IStorage* storage, const char* rel, uint32_t size, uint32_t& last, bool& any) {
  uint8_t buf[kHexChunk];
  hal::FileSlot slot;
  meter::Scope scope(meter::storage_id(meter::kOpRead, vfs::unit_of(storage)));
  if (!storage->open(rel, hal::OpenMode::kRead, slot)) return false;

  uint32_t at = 0;
  while (at < size) {
    const uint32_t left = size - at;
    const uint32_t want = (left < kHexChunk) ? left : static_cast<uint32_t>(kHexChunk);
    const int32_t got = storage->read(slot, buf, want);
    if (got <= 0) break;
    for (int32_t i = 0; i < got; ++i) {
      if (buf[i] != 0) {
        last = at + static_cast<uint32_t>(i);
        any = true;
      }
    }
    at += static_cast<uint32_t>(got);
  }
  storage->close(slot);
  return true;
}

// The rows are printed while the file is open, so the console time must not land in the read meter:
// a `Scope` would include every `hexdump_row` between the open and the close (docs/30).

bool hexdump_rows(hal::IStorage* storage, const char* rel, uint32_t last) {
  uint8_t row[16];
  hal::FileSlot slot;
  StorageReadClock clock(storage);
  clock.begin();
  const bool opened = storage->open(rel, hal::OpenMode::kRead, slot);
  clock.end();
  if (!opened) return false;
  clock.begin();
  const bool sought = storage->seek(slot, 0);
  clock.end();
  if (!sought) {
    clock.begin();
    storage->close(slot);
    clock.end();
    return false;
  }

  uint32_t at = 0;
  while (at <= last) {
    const uint32_t left = last - at;
    size_t got = 0;
    while (got < sizeof(row)) {
      clock.begin();
      const int32_t n = storage->read(slot, row + got, static_cast<uint32_t>(sizeof(row) - got));
      clock.end();
      if (n <= 0) break;
      got += static_cast<size_t>(n);
    }
    if (got == 0) break;
    hexdump_row(at, row, got);
    if (got > left) break;
    at += static_cast<uint32_t>(got);
  }
  clock.begin();
  storage->close(slot);
  clock.end();
  return true;
}

bool hexdump_file(const char* path) {
  hal::Stat info;
  if (!vfs::stat(path, info)) {
    error_out("hexdump: no such file: ");
    out(path);
    newline();
    return false;
  }
  if (info.type != hal::NodeType::kFile) {
    error_out("hexdump: that is not a file: ");
    out(path);
    newline();
    return false;
  }

  hal::IStorage* storage = nullptr;
  char rel[128];
  if (!vfs::resolve(path, storage, rel, sizeof(rel))) {
    error_out("hexdump: cannot read: ");
    out(path);
    newline();
    return false;
  }

  uint32_t last = 0;
  bool any = false;
  if (!hexdump_scan(storage, rel, info.size, last, any)) {
    error_out("hexdump: cannot read: ");
    out(path);
    newline();
    return false;
  }
  out("hexdump: ");
  out(path);
  out(" is ");
  out_num(info.size);
  if (!any) {
    out(" B and every one of them is zero\r\n");
    return true;
  }
  out(" B, ");
  out_num(last + 1);
  out(" in use and ");
  out_num(info.size - last - 1);
  out(" zero after\r\n");
  if (!hexdump_rows(storage, rel, last)) {
    error_out("hexdump: cannot go back to the start\r\n");
    return false;
  }
  return true;
}


// ---------------------------------------------------------------- mkdir, cp, mv: carrying files around (0.197.3)

// **Three commands and a single kind of work** (the owner: *«implement "mv" and "cp" in the shell to be able to carry files around»*, and right
// after *«and the mkdir»*): until today the prompt knew how to read —`cat`, `hexdump`, `ls`— and did not know how to move anything, so changing a
// file from one folder demanded an app or the cable. **The permissions are the usual ones and not some others** (docs/70): it is read from where
// it can be read —another app's corner, no— and it is written only where the disk is writable, which is what `vfs::is_writable`
// asks with the real path and not with the alias.

namespace {

// One window and no more: a file of this system can be an epub of two megabytes, and a copy that asked for all of them would be a
// copy that fails on the board that has to store them.
const size_t kCopyWindow = 512;

struct Copied {
  uint32_t files = 0;
  uint32_t folders = 0;
  uint32_t bytes = 0;
};

// **One more piece onto a path**, and without a double slash when the path already carries one.
bool join_a_name(const char* dir, const char* name, char* out, size_t cap) {
  const size_t used = strlen(dir);
  const bool slash = (used > 0 && dir[used - 1] == '/');
  const int written = snprintf(out, cap, "%s%s%s", dir, slash ? "" : "/", name);
  return written > 0 && static_cast<size_t>(written) < cap;
}

// The last piece of a path: the name a copy takes with it when the destination is a folder.
const char* the_last_name(const char* path) {
  const char* base = path;
  for (const char* at = path; *at != '\0'; ++at) {
    if (*at == '/') base = at + 1;
  }
  return base;
}

// **A copy is a read and a write**, and half a copy is not left behind: the destination is erased when the read or the write
// fails. The folder of the destination is made the way a write makes it, so `cp /sd/x /sd/a/b/c` is one command and not three
// (docs/70).
bool copy_a_file(const char* from, const char* to, uint32_t& bytes) {
  bytes = 0;
  hal::Stat about;
  if (!vfs::stat(from, about) || about.type != hal::NodeType::kFile) return false;
  if (!vfs::is_writable(to)) return false;
  hal::IStorage* source_storage = nullptr;
  char source_rel[128];
  hal::IStorage* target_storage = nullptr;
  char target_rel[128];
  if (!vfs::resolve(from, source_storage, source_rel, sizeof(source_rel)) || source_storage == nullptr) return false;
  if (!vfs::resolve(to, target_storage, target_rel, sizeof(target_rel)) || target_storage == nullptr) return false;
  app_make_way(to);

  hal::FileSlot in;
  if (!source_storage->open(source_rel, hal::OpenMode::kRead, in)) return false;
  hal::FileSlot out;
  if (!target_storage->open(target_rel, hal::OpenMode::kWrite, out)) {
    source_storage->close(in);
    return false;
  }
  uint8_t window[kCopyWindow];
  bool ok = true;
  for (;;) {
    const int32_t got = source_storage->read(in, window, sizeof(window));
    if (got < 0) {
      ok = false;
      break;
    }
    if (got == 0) break;
    if (target_storage->write(out, window, static_cast<uint32_t>(got)) != got) {
      ok = false;
      break;
    }
    bytes += static_cast<uint32_t>(got);
  }
  source_storage->close(in);
  target_storage->close(out);
  if (!ok) target_storage->remove(target_rel);
  return ok;
}

bool copy_a_tree(const char* from, const char* to, Copied& done);

// **A folder is the same copy, path inside**: folders are made before the files that go in them and a name that does not fit
// stops the whole path instead of leaving half a folder done, which is what a person cannot undo by looking at the disk.
class CopySink : public hal::ListSink {
 public:
  CopySink(const char* from, const char* to, Copied& done) : from_(from), to_(to), done_(done) {}

  bool on_entry(const hal::ListEntry& entry) override {
    if (entry.name == nullptr) return true;
    char source[128];
    char target[128];
    if (!join_a_name(from_, entry.name, source, sizeof(source)) ||
        !join_a_name(to_, entry.name, target, sizeof(target))) {
      too_long_ = true;
      return false;
    }
    if (entry.type == hal::NodeType::kDir) return copy_a_tree(source, target, done_);
    if (!copy_a_file(source, target, done_.bytes)) return false;
    ++done_.files;
    return true;
  }

  bool too_long() const { return too_long_; }

 private:
  const char* from_;
  const char* to_;
  Copied& done_;
  bool too_long_ = false;
};

bool copy_a_tree(const char* from, const char* to, Copied& done) {
  if (!vfs::is_writable(to)) return false;
  hal::Stat about;
  if (!vfs::stat(to, about)) {
    hal::IStorage* storage = nullptr;
    char rel[128];
    if (!vfs::resolve(to, storage, rel, sizeof(rel)) || storage == nullptr) return false;
    app_make_way(to);
    if (!storage->mkdir(rel)) return false;
    ++done.folders;
  } else if (about.type != hal::NodeType::kDir) {
    return false;
  }
  CopySink sink(from, to, done);
  if (!vfs::list(from, sink)) return false;
  return !sink.too_long();
}

// **The destination of a copy or of a move**: a folder means «inside it, with the name it carried» and anything else is the
// path that has been written, which is the rule of a lifetime (docs/30).
bool the_target_of(const char* from, const char* to, char* out, size_t cap) {
  hal::Stat about;
  if (vfs::stat(to, about) && about.type == hal::NodeType::kDir) {
    const char* name = the_last_name(from);
    if (name[0] == '\0') return false;
    return join_a_name(to, name, out, cap);
  }
  const int written = snprintf(out, cap, "%s", to);
  return written > 0 && static_cast<size_t>(written) < cap;
}

bool make_a_folder(const char* path) {
  if (!vfs::is_writable(path)) {
    error_out("mkdir: that disk is read only: ");
    out(path);
    newline();
    return false;
  }
  hal::Stat about;
  if (vfs::stat(path, about)) {
    error_out("mkdir: there is something there already: ");
    out(path);
    newline();
    return false;
  }
  hal::IStorage* storage = nullptr;
  char rel[128];
  if (!vfs::resolve(path, storage, rel, sizeof(rel)) || storage == nullptr) {
    error_out("mkdir: that is not a path: ");
    out(path);
    newline();
    return false;
  }
  // **The whole path and not the leaf**: `mkdir /sd/a/b` makes `a` and `b`, which is what a write with the folders above does.
  app_make_way(path);
  if (!storage->mkdir(rel)) {
    error_out("mkdir: the disk did not take it: ");
    out(path);
    newline();
    return false;
  }
  out("mkdir: ");
  out(path);
  newline();
  return true;
}

bool copy_it(const char* from, const char* to, bool recursive) {
  hal::Stat about;
  if (!vfs::stat(from, about)) {
    error_out("cp: no such file: ");
    out(from);
    newline();
    say_where_it_is(from);
    return false;
  }
  char target[128];
  if (!the_target_of(from, to, target, sizeof(target))) {
    error_out("cp: that is not a destination: ");
    out(to);
    newline();
    return false;
  }
  if (strcmp(from, target) == 0) {
    error_out("cp: that is the same file\r\n");
    return false;
  }
  if (about.type == hal::NodeType::kDir) {
    // **A folder asks for `-r`** and it says so: a copy that took a whole folder without asking would be a copy that
    // a person has not asked for, and the word is the one of a lifetime (docs/30).
    if (!recursive) {
      error_out("cp: that is a folder, and a folder is `cp -r`: ");
      out(from);
      newline();
      return false;
    }
    Copied done;
    if (!copy_a_tree(from, target, done)) {
      error_out("cp: could not copy the folder: ");
      out(target);
      newline();
      return false;
    }
    out("cp: ");
    out_num(done.folders);
    out(" folder(s) and ");
    out_num(done.files);
    out(" file(s), ");
    out_num(done.bytes);
    out(" B, to ");
    out(target);
    newline();
    return true;
  }
  uint32_t bytes = 0;
  if (!copy_a_file(from, target, bytes)) {
    error_out("cp: could not write: ");
    out(target);
    newline();
    return false;
  }
  out("cp: ");
  out_num(bytes);
  out(" B to ");
  out(target);
  newline();
  return true;
}

bool move_it(const char* from, const char* to) {
  hal::Stat about;
  if (!vfs::stat(from, about)) {
    error_out("mv: no such file: ");
    out(from);
    newline();
    say_where_it_is(from);
    return false;
  }
  char target[128];
  if (!the_target_of(from, to, target, sizeof(target))) {
    error_out("mv: that is not a destination: ");
    out(to);
    newline();
    return false;
  }
  if (strcmp(from, target) == 0) {
    error_out("mv: that is the same path\r\n");
    return false;
  }
  if (!vfs::is_writable(from)) {
    // **A thing that cannot be erased is not moved**: the disk of the source is read only, and saying so saves a copy that
    // leaves two identical things on two disks and a person who does not know which is which (docs/70).
    error_out("mv: that disk is read only, so the source cannot be taken away; `cp` copies it: ");
    out(from);
    newline();
    return false;
  }
  if (!vfs::is_writable(target)) {
    error_out("mv: that disk is read only: ");
    out(target);
    newline();
    return false;
  }
  hal::IStorage* source_storage = nullptr;
  char source_rel[128];
  hal::IStorage* target_storage = nullptr;
  char target_rel[128];
  if (!vfs::resolve(from, source_storage, source_rel, sizeof(source_rel)) || source_storage == nullptr ||
      !vfs::resolve(target, target_storage, target_rel, sizeof(target_rel)) || target_storage == nullptr) {
    error_out("mv: that is not a path: ");
    out(from);
    newline();
    return false;
  }
  app_make_way(target);
  if (source_storage == target_storage) {
    if (!target_storage->rename(source_rel, target_rel)) {
      // **The rename of this card does not replace** (0.190.25): POSIX's `rename` overwrites the destination and FatFs
      // answers `FR_EXIST` when the name is taken, so the destination is erased before —which is what POSIX does on its own— and the
      // move is tried again once.
      const char* name = the_last_name(target);
      if (name[0] != '\0') target_storage->remove(target_rel);
      if (!target_storage->rename(source_rel, target_rel)) {
        error_out("mv: the disk did not take the name: ");
        out(target);
        newline();
        return false;
      }
    }
    out("mv: ");
    out(from);
    out(" -> ");
    out(target);
    newline();
    return true;
  }

  // **Two different units are not renamed**: the source is copied and erased, and if the erasing does not go what is left is a copy
  // made and an original, which is what the line says instead of saying that the move went well (docs/70).
  if (about.type == hal::NodeType::kDir) {
    Copied done;
    if (!copy_a_tree(from, target, done)) {
      error_out("mv: could not copy the folder: ");
      out(target);
      newline();
      return false;
    }
  } else {
    uint32_t bytes = 0;
    if (!copy_a_file(from, target, bytes)) {
      error_out("mv: could not write: ");
      out(target);
      newline();
      return false;
    }
  }
  vfs::Dropped gone;
  if (!vfs::drop_tree(from, gone)) {
    error_out("mv: copied to ");
    out(target);
    out(", but the source could not be taken away: ");
    out(from);
    newline();
    return false;
  }
  out("mv: ");
  out(from);
  out(" -> ");
  out(target);
  newline();
  return true;
}

// **A counter of folders for `rmdir`** (0.197.3): an empty folder is a folder whose listing has no entry, and the walk
// stops at the first one because a folder with something in it is not empty however many things it has.
struct IsThereAnything : public hal::ListSink {
  bool on_entry(const hal::ListEntry& entry) override {
    (void)entry;
    anything = true;
    return false;
  }
  bool anything = false;
};

bool remove_it(const char* path, bool recursive) {
  hal::Stat about;
  if (!vfs::stat(path, about)) {
    error_out("rm: no such file: ");
    out(path);
    newline();
    say_where_it_is(path);
    return false;
  }
  if (!vfs::is_writable(path)) {
    error_out("rm: that disk is read only: ");
    out(path);
    newline();
    return false;
  }
  if (about.type == hal::NodeType::kDir) {
    // **A folder asks for `-r` and the refusal says what to do**: `rm /sd/fotos` that emptied a folder of somebody's photographs
    // without asking is the one mistake this prompt must not make easy (docs/30, docs/70).
    if (!recursive) {
      error_out("rm: that is a folder, and a folder is `rm -r` (or `rmdir` if it is empty): ");
      out(path);
      newline();
      return false;
    }
    vfs::Dropped gone;
    if (!vfs::drop_tree(path, gone)) {
      error_out("rm: the disk did not take it away: ");
      out(path);
      newline();
      return false;
    }
    out("rm: ");
    out_num(gone.folders);
    out(" folder(s), ");
    out_num(gone.files);
    out(" file(s) and ");
    out_num(gone.bytes);
    out(" B gone: ");
    out(path);
    newline();
    return true;
  }
  hal::IStorage* storage = nullptr;
  char rel[128];
  if (!vfs::resolve(path, storage, rel, sizeof(rel)) || storage == nullptr || !storage->remove(rel)) {
    error_out("rm: the disk did not take it away: ");
    out(path);
    newline();
    return false;
  }
  out("rm: ");
  out(path);
  newline();
  return true;
}

bool remove_a_folder(const char* path) {
  hal::Stat about;
  if (!vfs::stat(path, about)) {
    error_out("rmdir: no such folder: ");
    out(path);
    newline();
    say_where_it_is(path);
    return false;
  }
  if (about.type != hal::NodeType::kDir) {
    error_out("rmdir: that is not a folder, and a file is `rm`: ");
    out(path);
    newline();
    return false;
  }
  if (!vfs::is_writable(path)) {
    error_out("rmdir: that disk is read only: ");
    out(path);
    newline();
    return false;
  }
  IsThereAnything anything;
  if (vfs::list(path, anything) && anything.anything) {
    // **A folder with things inside is not emptied by accident**: the word that does it is `rm -r`, and a person who typed
    // `rmdir` meant the empty one (docs/30, docs/70).
    error_out("rmdir: the folder is not empty, and `rm -r` is the word that takes it with what is inside: ");
    out(path);
    newline();
    return false;
  }
  hal::IStorage* storage = nullptr;
  char rel[128];
  if (!vfs::resolve(path, storage, rel, sizeof(rel)) || storage == nullptr || !storage->remove(rel)) {
    error_out("rmdir: the disk did not take it away: ");
    out(path);
    newline();
    return false;
  }
  out("rmdir: ");
  out(path);
  newline();
  return true;
}

}  // namespace

// The entry chunk is handed to the interpreter whole, because Lua compiles a script from its source and cannot
// be fed a line at a time. **It is taken from the heap and given back as soon as it has been compiled**, and
// not kept as a static block: sixteen kilobytes reserved for the millisecond of a `run_source` are sixteen
// kilobytes the plain ESP32 does not have to give away for ever —with a static buffer the ATOM Matrix came out
// **1 184 B over `dram0`** (measured, 2/11, docs/75). The ceiling is still checked before reading (docs/20).
char* g_source = nullptr;

void drop_source() {
  if (g_source != nullptr) {
    free(g_source);
    g_source = nullptr;
  }
}

struct RunTarget {
  char path[96];
  char title[48];
  char version[16];
  // **The extensions of the app, joined the way a manifest writes them** (0.120.0): `"txt md lua"` is what the app
  // reads at `app.info().opens`, and it is the same text whatever way the manifest wrote it. 96 B is the most a list
  // of eight names can take, which is what `apps::Entry` carries (docs/30, docs/40).
  char opens[96];
  // **The switches the app wants when it is handed a file** (0.120.0): `opensArgs` of the manifest, which the app
  // reads at `app.args.flags` and the system never reads itself (docs/30, docs/40).
  char opens_arg[32];
  // **The picture of the app, if its manifest names one** (0.114.0): a path inside the app, said with the whole
  // door in front —`/apps/<id>/res/logo.png`— when it is painted, so the card's copy of an app shows its own
  // picture and not the flash's (docs/40).
  char splash[48];
  // The boards the app asks for, and whether this one is among them: the refusal
  // says both things, because being refused by name is not a mystery (docs/40).
  char boards[apps::Entry::kMaxBoards][24];
  uint32_t board_count;
  bool works_here;
  // **And whether the hardware it asks for is there** (1.0.19): `needs` —the glass, the touch panel, the sensor, the sky—, which is the third question of the
  // verdict and the one missing here: a page that asked for a glass started on a board of lights and died at the first line
  // that touched it, when the manifest already said so and the answer is a sentence before making any VM (docs/30, docs/40, docs/50).
  bool needs_here;
  // **What the app may touch** (1.0.0): the `permissions` of its manifest, which is what `Boot.permissions` carries to the
  // machine —a list and not a table, because the machine is going to ask "is this one in it" once per table— and whether this
  // build can make all of them (docs/30, docs/40).
  char permissions[apps::Entry::kMaxPermissionsBytes];
  bool tables_here;
  char why_not[80];
  bool found;
};

bool find_entry(const apps::Entry& entry, void* context) {
  RunTarget* target = static_cast<RunTarget*>(context);
  // **The app is where the door says it is** (0.88.20): `/apps/<id>`, which is the flash's copy for `squares` and the
  // card's for `squares-SD` —the same answer the listing and the `res/` of the app get— (docs/40, docs/70).
  char root[96];
  if (!apps::root_of(entry.id, root, sizeof(root))) return true;
  const int written = snprintf(target->path, sizeof(target->path), "%s/%s", root, entry.entry_file);
  if (written <= 0 || static_cast<size_t>(written) >= sizeof(target->path)) return true;
  memcpy(target->title, entry.title, sizeof(target->title));
  memcpy(target->version, entry.version, sizeof(target->version));
  apps::opens_text(entry, target->opens, sizeof(target->opens));
  memcpy(target->opens_arg, entry.opens_arg, sizeof(target->opens_arg));
  memcpy(target->splash, entry.splash, sizeof(target->splash));
  memcpy(target->boards, entry.boards, sizeof(target->boards));
  target->board_count = entry.board_count;
  target->works_here = entry.works_here;
  target->tables_here = entry.tables_here;
  target->needs_here = entry.needs_here;
  memcpy(target->permissions, entry.permissions, sizeof(target->permissions));
  memcpy(target->why_not, entry.why_not, sizeof(target->why_not));
  target->found = true;
  return false;  // stop the walk: there is nothing else to look for
}

// **The why of a start that never became an app** (26/12/2026, the owner: *«why is the modal with the error and Dismiss not shown
// when the error happens loading the app —too big, not enough memory and things like that—?»*): the page of an error is painted by
// `app_error::show`, and it was asked for only where the interpreter was already running the app. Everything that happens before
// that —the manifest, the read of the source, the machine itself, the chunk that does not compile— said it to the console alone,
// which on a phone nobody reads, and what was left on the glass was the splash picture (the picture goes up before the read) or
// the page of the app before, with nothing that said why. The sentence is built once here and goes to the two places, the wire
// and the page, and it is a static of the file because the refusal is written in one function and painted by the one that called
// it (docs/30, docs/40).
char g_start_why[256] = {0};

void start_why_begin() { g_start_why[0] = '\0'; }

void start_why_add(const char* piece) {
  if (piece == nullptr) return;
  const size_t at = strlen(g_start_why);
  if (at + 1 >= sizeof(g_start_why)) return;
  snprintf(g_start_why + at, sizeof(g_start_why) - at, "%s", piece);
}

// **And the refusal said to the console, as it always was**: the error pipe keeps the line it had.
void start_why_say() {
  if (g_start_why[0] == '\0') return;
  error_out(g_start_why);
  newline();
}

// **Where the app is and what its manifest says, with nothing read and no VM**
// (0.151.17): the picture a start shows is the one the manifest names, so it has
// to be known *before* anything that costs time begins —the source read and the
// building of the interpreter both come after it.
bool find_app(const char* id, RunTarget& target) {
  target.path[0] = '\0';
  target.found = false;
  start_why_begin();
  apps::for_each(id, &find_entry, &target);
  if (!target.found) {
    start_why_add("no such app: ");
    start_why_add(id);
    start_why_say();
    // **Where it was looked for, said once and in full** (0.88.20): the apps live in the door `/apps`, which is the
    // flash's `apps/` and the card's together, so a person who does not find it knows where to look before doubting the
    // name they typed —and a name the flash has and the card also has is the one without the mark— (docs/40, docs/70).
    out("  apps are in ");
    out(apps::kAppsDoor);
    if (!apps::card_here()) out(", and there is no card in the slot");
    newline();
    return false;
  }
  // An app of another board is refused **here**, before a VM is built, and it says
  // which boards it wants and which board this is: a listed app that will not run is
  // the one thing a person must not have to guess (docs/40).
  if (!target.works_here) {
    start_why_add(id);
    start_why_add(" runs on");
    for (uint32_t i = 0; i < target.board_count; ++i) {
      start_why_add((i == 0) ? " " : ", ");
      start_why_add(target.boards[i]);
    }
    start_why_add(" and this board is ");
    start_why_add(platform().id());
    if (platform().emulator()) start_why_add(" (the emulator is told with --board)");
    start_why_say();
    return false;
  }
  // **And an app that asks for a table this build does not have** is refused here too, before a machine is built: the app is
  // on the disk and there is nothing a person can do about the radio this board does not carry, so the line says the table
  // and not a suspicion (1.0.0, docs/40).
  if (!target.tables_here) {
    start_why_add(id);
    start_why_add(" ");
    start_why_add(target.why_not);
    start_why_say();
    return false;
  }
  // **And the hardware, which is the third question of the same verdict** (1.0.19): a page that needs the glass on a board of lights is
  // refused here with the piece it is missing, before making any VM and with the same words as the listing and the shop (docs/40).
  if (!target.needs_here) {
    start_why_add(id);
    start_why_add(" ");
    start_why_add(target.why_not);
    start_why_say();
    return false;
  }
  return true;
}

// Reads the entry chunk of an app that `find_app` has already found. It is the
// expensive half of a start —98 304 B of heap and a file read— and it is kept
// apart from the lookup so that a start can put its picture on the glass first
// (docs/30, docs/40).
bool read_source(const RunTarget& target, size_t& len) {
  // **The block asked for is the app's and not the ceiling** (0.200.75): `kSourceCap` is the biggest file an app may have, and this
  // block used to be asked **at that ceiling for every app** —98 304 B— before anybody knew how big the file was. That was the quarter
  // of the heap an app paid to start on the ATOM, and on the band of Bluedroid, whose `.bss` is fifteen kilobytes bigger, the ceiling no
  // longer fits in one piece: `run speaker` said **`no memory for the source`** with an app of four kilobytes (the owner, 6/12). What a
  // start costs has to be what its size says, and the ceiling stays as a ceiling (docs/30, docs/40, docs/75).
  hal::Stat info;
  if (!vfs::stat(target.path, info) || info.type != hal::NodeType::kFile) {
    start_why_add("cannot read: ");
    start_why_add(target.path);
    start_why_say();
    return false;
  }
  // **A file that fills the block is refused, as always**: the ceiling is the block and not one byte less, and the question is asked of
  // the size before the read so that a big file is refused without ever being taken into the memory (docs/30, docs/46 D6).
  if (info.size + 1 >= kSourceCap) {
    start_why_add("too big to run: ");
    start_why_add(target.path);
    start_why_say();
    return false;
  }
  // **One byte more to know whether the file grew between the question and the read**: the block is the file's size and the spare byte
  // is what makes a file that grew in between a refusal and not a cut in the middle of a line (docs/70).
  g_source = static_cast<char*>(malloc(info.size + 1));
  if (g_source == nullptr) {
    start_why_add("no memory for the source");
    start_why_say();
    return false;
  }
  if (!vfs::read_file(target.path, g_source, info.size + 1, len)) {
    drop_source();
    start_why_begin();
    start_why_add("cannot read: ");
    start_why_add(target.path);
    start_why_say();
    return false;
  }
  if (len > info.size) {
    drop_source();
    start_why_begin();
    start_why_add("too big to run: ");
    start_why_add(target.path);
    start_why_say();
    return false;
  }
  return true;
}

// **The two halves together, for a caller with nothing to say to the glass in
// between** (0.151.17): an alarm window is not a start, it shows no picture and
// it owns no page, so it goes straight to the source (docs/60).
bool load_source(const char* id, RunTarget& target, size_t& len) {
  return find_app(id, target) && read_source(target, len);
}

// **The app another app asked for** (0.153.0): `app.run` writes it and the end of the turn takes it. It is one name and
// not a queue: a launcher starts one app per press, and a second wish in the same turn is refused where it is asked, in
// the words a person reads (docs/30, docs/90).
char g_run_wanted[40] = {0};
// **The switches of the wish** (0.189.161): the switches the app that asked carried, given to the next start as `app.args.flags`
// and spent with the wish —a string of the wish and not of the manifest, which is what `run appinfo -d battery` says (docs/30).
char g_run_flags[48] = {0};
// **The file the wish gives to the app** (0.190.257): `app.run(id, back, flags, path)` is the browser handing a file to
// whoever opens it, and a path is as long as the drive lets it be —the same ceiling the virtual file system uses, so a
// path that fits there fits here— (docs/30, docs/70).
char g_run_path[128] = {0};
// **The switches the next start has to receive** (0.189.161): filled by the consumer of the wish —or by the prompt— and
// read by the start that follows, which is the one the wish was about.
char g_start_flags[48] = {0};
// **The app to come back to** (0.153.0): the launcher that asked for another one and wants it back when that one ends,
// which is what makes a launcher usable on a board whose only way out of an app is three presses of a key. Empty when
// the app that asked handed the glass over for good (docs/30, docs/90).
char g_run_back[40] = {0};
// **The console the page that has gone away had** (0.190.276, and the name says what it is since 0.190.278): the launcher that asked
// for an app was in the background (the boot's page is), and a page that comes after it —the one that asked, or the home page that takes
// the glass back— has to come the way it was. It is taken by `close_app`, which is the only moment the state still exists, and it is the
// value every start inherits (`Wire::kOfThePageBefore`, docs/30).
bool g_was_detached = false;
// Whether the app that asked wants the glass back when the other one ends.
bool g_run_wanted_back = false;

// **What a start that did not happen leaves on the glass** (26/12/2026): the same as a death of an app —the page of the error
// with its Dismiss, the view and the bar of the system back— and, when the person has read it, the page that asked for this
// one returns, which is what takes the splash picture away instead of leaving a board that looks stuck (docs/30, docs/50).
// The words are the ones `find_app` and `read_source` built, or the compiler's own when the chunk is what failed.
bool after_a_start_refused(const char* id, const char* why) {
  const char* words = (why != nullptr && why[0] != '\0') ? why : g_start_why;
  ui::give_back_the_glass();
  bar::title("");
  if (words[0] != '\0') app_error::show(id, words);
  if (g_run_back[0] != '\0') {
    start_the_one_that_asked();
    return true;
  }
  return false;
}

// **The switches of this start, copied in one go** (0.189.163, and the trap found in the review of 17/11): the
// string of a wish or of a `run` is taken here and the global is cleared **before anything can go wrong**, because a
// start that fails —an app that is not on the disk— left the switches set and the next app, chosen from wherever, received
// them (seen with `run appinfo -d battery` on a board without `appinfo`). It is a static and not the stack because the
// machine is built further down and the text has to be there when it is (docs/30, docs/40).
static char g_switches_of_this_start[48] = {0};

bool run_app(const char* id, const char* open_path, bool restore = false, bool splash = true,
             const alarms::Entry* alarm = nullptr, int64_t late_ms = 0, bool wash = false,
             bool quiet = false) {
  // **A start needs the interpreter, and the one in front still has it** (0.166.3): `luabind::start` answers no while a
  // state is alive —`if (g_state != nullptr) return false`—, so `run <id>` asked for while an app was in front said
  // `cannot start the interpreter` **for every app of the disk**, which a person reads as a name that does not resolve
  // and is not one (found on the emulator on 8/11 with the launcher in front, docs/30, docs/40). The app in front goes the
  // way it goes when another app asks for the glass: its goodbye hooks, its views, its colour and the bar with it.
  if (g_app_alive) close_app();
  RunTarget target;
  // **Where the app is and what its manifest says, with nothing read yet**
  // (0.151.17): the picture a start shows is the one the manifest names, and a
  // start that shows it has to know its name before it pays for the source block
  // and for the interpreter. Only the lookup happens here —a walk of the listing
  // and a string copy— and it is also what refuses an app of another board.
  if (!find_app(id, target)) return after_a_start_refused(id, nullptr);

  // **The switches are taken here and spent with the start**: the wish's own string, or the manifest's `opensArgs`
  // when there is none; a switch of a wish is not a switch of the app, and the next start of it —from the launcher, from the
  // prompt— is a start without them (docs/30, docs/40).
  //
  // **And those of the manifest only when it is handed a file** (0.192.85, the owner: *«I turn on the keyboard in settings, go to the editor and …
  // NO KEYBOARD COMES OUT»*): `opensArgs` is `-ro` in the editor —a switch for **a page the system opens for somebody**— and
  // it applied to all starts, also to the start of the home page, so the editor opened **read only** always and
  // without a keyboard, and what looked like a broken keyboard was a page that should not be written to. Now the manifest rules only when
  // the start carries a path (`open_path`), which is the case the field exists for (docs/30, docs/40).
  //
  // **And not when the page comes back** (0.200.45): a return carries the path the page had and it is not the system opening a file for
  // somebody, so the editor would come back read only and the person would find the document they were writing closed at the
  // pen. The switch belongs to the door and not to the file (docs/30, docs/40, docs/60).
  snprintf(g_switches_of_this_start, sizeof(g_switches_of_this_start), "%s",
           (g_start_flags[0] != '\0')
               ? g_start_flags
               : (((open_path != nullptr) && !restore) ? target.opens_arg : ""));
  g_start_flags[0] = '\0';

  // **An app that starts asks for the top step for a while** (0.179.38): reading its source, building an interpreter and laying
  // its first page out is the heaviest thing this system does on purpose and it is foreseeable, so the processor is at
  // the top step **before** any of it begins and the window ends alone —`power::poll` sees it, not the app— (docs/50,
  // docs/60). A step that were never given back is a battery burnt on a page that is already on the glass.
  power::hold_cpu(power::kBusyMhz, power::kStartBusyMs, "an app is starting");

  // **THE TITLE FIRST, BEFORE CLEANING ANYTHING** (0.179.27): the name of the app that is coming goes to the middle of the
  // bar of the system —which is the system's and not the app's— and it is painted **here**, with the page of the app
  // before still on the glass and before the clean that comes next. A person who presses an app sees which one it is
  // while the glass is being cleaned and not after, and the clean does not take the name away: the wash of `ui::attach`
  // is the rows of the view and never the strip (docs/30, docs/50).
  //
  // **The one start that cannot have it here is the one that shows a picture**: the splash washes the whole glass —the
  // bar with it—, so a name painted before it is a name nobody sees (the rule of 0.118.1, docs/40). That one gets the
  // title again after the picture, below, and `flush()` there paints only what the splash took.
  //
  // **AND THE PAINTING IS THE STARTER'S AND NOT THE APP'S** (0.179.33): `splash` is the caller's word. The boot of a home app
  // does not want it —the glass already has the picture of the boot— and the way back to a launcher does (docs/30,
  // docs/40).
  const bool shows_a_picture = splash && (target.splash[0] != '\0') && !restore;
  // **And an app that raises asks for the glass** (0.190.19): a wake for an alarm keeps the glass exactly as the sleep left it, and what
  // truly wakes it is a page somebody has to see —a `raise` of an alarm, or the person's page—.
  //
  // **And what the glass has to do before carrying on with the app is the `splash hide`** (0.192.2, the owner: *«when coming back from deep sleep you have to do
  // splash hide before carrying on with the app»*). Until today only **the page's debt** was marked here, and a debt is paid with **the
  // view** (540×892 at 0.48) and with **the mode the app asks for**: the drawing of the sleep stayed on the two bands of the system —which are not of
  // any app— and on all the holes where the page has nothing, and a `du` or a `gl16` over that ink left it half erased. Now the whole
  // glass goes back to paper with a `gc16` (`splash::hide`) and **then** the app draws: what is left under its first page is paper.
  //
  // **And a single pass for a return**: when there is somebody in front, the one that does this work is `kernel::boot` (which washes before asking for the
  // home page) and here the glass no longer sleeps; this path is the one of the wake that wakes **an app** —the alarm that raises the Clock— and
  // the one of a page that comes back when the glass still has the drawing of the sleep. If the app brings a picture of its own it is not paid: the picture washes the
  // whole glass a few lines below (docs/30, docs/50, docs/60).
#if LUNOK_GLASS
  if (display::the_glass_is_asleep()) {
    display::set_the_glass_asleep(false);
    // **And it says which of the two things has happened** (0.192.3): the line the boot wrote says the glass was left asleep, so
    // this one is the one that says who has cleaned it —the app's own picture or the `splash hide`— and, if it could not, with the reason
    // (docs/30, docs/60).
    if (shows_a_picture) {
      log_printf(pal::kLogInfo, "UI", "the page of %s wakes the glass, and its own picture washes it whole", id);
    } else if (splash::hide()) {
      log_printf(pal::kLogInfo, "UI", "the page of %s wakes the glass: washed whole with gc16 before it draws", id);
    } else {
      log_printf(pal::kLogWarn, "UI", "the page of %s wakes the glass and the wash did not take: %s", id,
                 splash::last_error());
      ui::owe_the_page();
    }
  }
#endif
  // **And a page that comes back in silence does not paint the strip** (0.200.54): the glass already says the name of the page —the
  // window does not announce itself and it does not touch the strip—, that is, what `quiet` saves is **the ink pass** and not
  // el nom (docs/30, docs/50, docs/60).
  //
  // **And the name, always** (0.200.71, the owner: *«the title bar loses the running app's title at some point»*): the title of the strip
  // is the name of the page in front and this line is the one that keeps it true. `quiet` says nothing is painted now, not that the bar may
  // forget whose the glass is: **a return from sleep** left the strip with nobody's name at hand (`bar::boot` empties it) and the glass with the
  // name in the ink, and the first minute cleared the box and the name vanished on its own. With the name written and without `flush`, the next paint of
  // the strip puts the name there if the ink did not have it and pays nothing if it was already there, because `title()` changes nothing when it is the same.
  bar::title(target.title);
  if (!quiet && !shows_a_picture) bar::flush();

  // The app gets a view of its own, white and with nothing pending; the glass is
  // not touched until it presents (docs/30).
  //
  // **AND WHEN THERE IS A PICTURE BEHIND, THE WASH BETWEEN TWO APPS IS NOT PAID** (0.189.39, the owner: *«Check how many
  // refreshes happen from the moment the app that called you closes, the splash and then our app»*): the picture washes the
  // whole panel a few lines below, so the clean page of the app that has just gone was a whole `gc16` and its 290 to 450 ms
  // painting a page that nobody was going to see. The view is the same white one and the page the app draws is owed whole
  // and clean by `owe_the_page()`, which is the pass that takes the picture away (docs/30, docs/50).
  // **And a page that comes back to a glass which is still its own washes nothing** (0.200.54): the window of an alarm paints
  // nothing, so what is on the glass is the page that stepped aside, and a wash between two apps would be a whole pass to leave
  // the same drawing there —which is what the owner saw as `Opening book` every ten minutes— (docs/30, docs/50, docs/60).
  if (shows_a_picture || quiet) {
    ui::attach_under_a_picture();
  } else {
    ui::attach();
  }
  // **And the page that comes back pays the glass's debt before drawing anything on it** (0.190.294): with `wash` the view goes to the glass
  // **whole and clean now**, which is the pass that takes the picture of the sleep away. Without that, the first
  // page of the app paid the debt **with the mode it asked for** —a `du` or a `gl16` over the ink of a picture that is not its own— and the drawing of the
  // sleep stayed underneath, which is what the owner saw on coming home (docs/30, docs/50). A page with the picture of its manifest
  // pays none: the picture washes the whole glass a few lines further down.
  if (wash && !shows_a_picture) ui::present();
  // **The app's own picture, before the app is loaded and before the Lua machine
  // exists** (0.151.17, and 0.114.0 before it): a manifest that names one gets
  // the whole glass washed and the image in the middle —the system's `splash` and
  // not a paint of the app's, because an app cannot paint before it runs— and the
  // first page it presents takes it away. **It goes after `ui::attach()` and not
  // before**, because the attach washes the glass whole when the page before it
  // had painted something, and a wash after the picture is a picture nobody ever
  // sees: that is exactly what the test of this found on the emulator, where the
  // page of the test before had left its ink counted (docs/30, docs/40).
  // It is skipped for an app that comes back from a sleep: a resume is not a
  // start. A picture that is not there is a line of the log and nothing else; the
  // app runs all the same.
  if (shows_a_picture) {
    char root[96];
    char picture[160];
    const int made = apps::root_of(id, root, sizeof(root))
                         ? snprintf(picture, sizeof(picture), "%s/%s", root, target.splash)
                         : -1;
    if (made > 0 && static_cast<size_t>(made) < sizeof(picture)) {
      if (!splash::show_before_the_app(picture)) {
        log_printf(pal::kLogDebug, "SPLASH", "%s: %s", id, splash::last_error());
        // **The page is owed all the same** (0.189.39): the clean page between two apps was not paid and the picture that was
        // going to cover it is not on the glass, so the first page of this app is the one that has to arrive whole and clean
        // or it lands on the ink of the app before (docs/30, docs/50).
        ui::owe_the_page();
      } else {
        // **The picture washes the strip of the system and nothing else says so** (0.164.3): the splash washes the whole
        // glass —the bar with it— and the bar paints itself only when something of it changes, so the title that comes
        // after it repainted the box of the title and not the strip, and the hour and the battery stayed erased. The
        // refresh is asked **here** and not inside the splash, because a moment that goes down (poweroff, reboot) must
        // not paint a strip on the picture (docs/30, docs/50).
        bar::refresh();
        // **And the page is owed whole** (0.179.5): the picture is on the glass and the page of the app that starts did not
        // put it there, so its first present washes it —the launcher's `gc16` of the whole first page is this rule said by
        // an app that could not know it— (docs/50).
        ui::owe_the_page();
      }
    }
  }
  // **And the name once more, for what could not have it before** (0.179.27): with a picture the strip was washed
  // under the title, so it is painted whole here —which is what `bar::refresh()` asked for—; without one the title is
  // already on the glass and this paints nothing at all, because the flag went with the paint above.
  if (shows_a_picture) {
    bar::title(target.title);
    bar::flush();
  }

  // **Now the expensive part**: 98 304 B of heap, a file read and a Lua machine.
  size_t len = 0;
  if (!read_source(target, len)) {
    // **The view and the bar are already the app's, and the app is not coming**
    // (0.151.17): the attach and the title happened before this read, so a start
    // that dies here gives both back, as an app that could not compile does —and
    // the why goes to the glass, which until 26/12/2026 was the splash picture
    // left there for ever (docs/30, docs/50).
    return after_a_start_refused(id, nullptr);
  }

  luabind::Boot boot;
  boot.board = platform().id();
  boot.version = kVersion;
  boot.emulator = platform().emulator();
  boot.app_id = id;
  boot.app_title = target.title;
  boot.app_version = target.version;
  boot.app_opens = target.opens;
  // **The app's own switches, never the system's** (0.120.0): `opensArgs` of the manifest goes to the app as
  // `app.args.flags` and nowhere else —the system does not read it, does not split it and does not act on it— (docs/30).
  // **The switches are the ones copied on entry** (0.189.163): a start that is not a wish has the manifest's own,
  // and the start that asked for them took them away already (docs/30, docs/40).
  boot.args_flags = g_switches_of_this_start;
  // True when the app is being brought back from a sleep: it is how an app knows
  // to read what it saved instead of starting from nothing (docs/90).
  boot.args_restore = restore;
  // **And whether the glass is still its own** (0.200.54): the page comes back to a glass that already has its drawing, and an
  // app that knows it must not present anything —the reader does not say `Opening book` again, nor composes the page— (docs/30,
  // docs/60).
  boot.args_quiet = quiet;
  // **And what the app may touch, which is its own and nobody else's** (1.0.0): the machine is built with what the manifest allows and
  // no more, so an app that does not ask for `a2dp` does not get a table that refuses the calls —it gets a nil, and its page can
  // ask (docs/30, docs/40). **`admin` is one of those permissions** and it is said once in the log, which is how an app that
  // changes the system is found without reading its page.
  boot.permissions = target.permissions;
  if (strstr(target.permissions, "admin") != nullptr) log_printf(pal::kLogInfo, "APPS", "%s is an administrator", id);
  char extension[16];
  if (open_path != nullptr) {
    const bool has_ext = apps::extension_of(open_path, extension, sizeof(extension));
    boot.args_path = open_path;
    boot.args_ext = has_ext ? extension : nullptr;
    boot.args_source = restore ? "sleep" : "open";
  }

  const size_t limit = the_ceiling_of_the_interpreter();
  // **A breadcrumb before the interpreter takes over the task**: a page of controls, a font of outlines and
  // Lua share one stack, and when that stack dies the only thing left is what was said before it did
  // (measured on the Paper with `run buttons`, 2/11, docs/75).
  // **And the line says what is done and not just a name** (0.190.252, the owner: *«Change the line for something easier to understand»*): `[I][APPS]
  // Launch app 'home_eink'` is a sentence that reads on its own in the log; `[I][APPS] home_eink` was a bare name that, between the breadcrumb and
  // the note of the background, looked like an app started twice (docs/30, docs/50).
  const int32_t stack_left = pal::system().stack_free();
  if (stack_left >= 0) {
    log_printf(pal::kLogInfo, "APPS", "Launch app '%s', stack %d B free", boot.app_id, static_cast<int>(stack_left));
  } else {
    log_printf(pal::kLogInfo, "APPS", "Launch app '%s'", boot.app_id);
  }
  // **Opening an app, measured**: the interpreter comes up and the chunk is compiled here, that is, what a person waits for
  // after pressing a cell is this row and not the app's meter, which is not running yet (docs/30, docs/75).
  bool the_interpreter;
  {
    meter::Scope metering(meter::kAppStart);
    the_interpreter = luabind::start(boot, limit);
  }
  if (!the_interpreter) {
    drop_source();  // the text was read and nobody is going to compile it
    // **The view and the bar are already the app's here too** (0.151.17): an
    // interpreter that does not come up is a start that did not happen.
    start_why_begin();
    start_why_add("cannot start the interpreter");
    start_why_say();
    return after_a_start_refused(id, nullptr);
  }
  // The app is measured on its own from here (docs/30).
  meter::note_app_start(boot.app_id);

  // The app is compiled and given a task, but not run here: the first turn is
  // the first poll, and from then on the kernel keeps turning (docs/30).
  const bool compiled = luabind::run_source(target.path, g_source, len);
  // **The text is the interpreter's from here**, which has compiled it into its own state: the block goes back
  // before the app runs a single line (docs/20, docs/75).
  drop_source();
  if (!compiled) {
    // **The sentence is the compiler's**: the interpreter has already said it to the console, and it is copied before the
    // machine goes away, which is what the page of the error reads (docs/30).
    snprintf(g_start_why, sizeof(g_start_why), "%s", luabind::last_error_text());
    luabind::stop();
    // **An app that did not even start gives back what it was given** (0.136.0, docs/46 D1): the title of the bar and
    // the view, if the text it could not compile had asked for the whole glass before it failed.
    return after_a_start_refused(id, nullptr);
  }
  // **The app is in front from the moment its first line runs** (0.153.0): the first turn of its entry is a turn like the
  // ones that come after, and an app that asks for another one from its own first lines —`app.run` in the start of a
  // launcher is exactly that— must not be answered "no app is in front" by a system that is running it.
  g_app_alive = true;
  // **And the touch of the page that was there is not this one's** (0.189.100, the owner: *«on coming back to Home apps opened on their own
  // … is it simply that an event of the previous view reaches the new view?»*): the finger that was down when the app
  // changed clicked the control of the new page under the pixel it landed on —a cell of the launcher, which starts an app—,
  // and the tap that the queue still owed (a tap is said three hundred and fifty milliseconds after the finger leaves) was
  // read by an app that did not exist when it happened. An app hears only the contacts that begin after it is here
  // (docs/30, docs/50).
  touch::forget_the_page_before();
  // **And it starts on its only page** (0.163.0): the views of the app before it go with the app before it, or the
  // first pinch of a page would take away a view nobody pushed (docs/30).
  apps::reset_views();
  // **`run calculator &` is an app whose console is not this one** (0.160.0): it is polled like any other and the
  // prompt stays where it is, so the person at the terminal keeps their shell while the app runs. What it prints
  // goes to the log and not to the wire, because two writers on one prompt is the mess `&` exists to avoid
  // (docs/30, docs/50).
  g_app_detached = g_start_detached;
  g_start_detached = false;
  luabind::set_console_attached(!g_app_detached);
  if (g_app_detached) {
    // **And the background is a choice of whoever asked for it, not an accident** (0.190.252, the owner: *«goes to the background (user choice)»*): `&` at the
    // prompt or `app.run` from an app; what needs to be known on reading it is that the console is not this app's and that it goes to the log (docs/30).
    log_printf(pal::kLogInfo, "APPS", "%s goes to the background (user choice)", id);
  }
  if (!luabind::poll()) {  // it never waited: it is already over
    // **An app that dies in its first turn also has its why** (0.189.162): an app whose first line is an error —which is what a
    // page that was never tested looks like— ended here and not in `poll_app`, so the page of the error had to be asked for in this
    // path too, or the owner's example app would have died in silence (docs/30, docs/50).
    char who[40];
    char why[520];
    const bool died = luabind::failed();
    who[0] = '\0';
    why[0] = '\0';
    if (died) {
      snprintf(who, sizeof(who), "%s", id);
      snprintf(why, sizeof(why), "%s", luabind::last_error_text());
    }
    g_app_alive = false;
    g_app_detached = false;
    luabind::set_console_attached(true);
    const int code = luabind::exit_code();
    luabind::stop();
    if (died && why[0] != '\0') {
      ui::give_back_the_glass();
      bar::title("");
      app_error::show(who, why);
    }
    // **And the page that asked for it takes the glass back** (0.179.48): an app that ends in its first turn is an app
    // that ended, and the promise of `app.run` is the same one for both halves —the ended path of `poll_app` is the other
    // half—: the page that asked for this one comes back, with the card its manifest names. Without this the wish stayed
    // in `g_run_back` and **the next app that ended went back to a page nobody had asked for**, while the launcher whose
    // app had already ended —a page that only prints and leaves, which an app is allowed to be— never came back at all
    // (found by the case of the launcher's card, docs/30, docs/40).
    if (g_run_back[0] != '\0') {
      ui::give_back_the_glass();
      bar::title("");
      start_the_one_that_asked();
      return true;
    }
    // **An app that ends in its first turn is an app that ended** (0.136.0, docs/46 D1): same two lines as an app that
    // ends between two turns, or a page that failed would keep the bar away and its title on it (docs/30).
    ui::give_back_the_glass();
    bar::title("");
    if (code != 0) {
      out("app exit ");
      out_num(static_cast<uint32_t>(code));
      newline();
    }
    return true;
  }
  // The light says nothing about an app being in front: it is on the console, and a
  // light that is on costs milliamps (docs/30, docs/75).
  //
  // **And what made the app come up is told when the page is standing** (0.190.7): a raise is a window that stays —the same
  // entry, the same hook, the same `meta`— and the only difference is that the machine is not thrown away when the hook
  // returns.
  //
  // **But not in the first turn**: the first turn runs the block up to the first `await`, which may be in the middle of `build()`
  // —the `Agenda` and the `Clock` have them—, and a hook that gets there writes on a page that has not finished being made and
  // then the block itself erases the flag: seen on the emulator on 18/11, the clock raised by an alarm was showing
  // the face. What is waited for is what the system already knows of an app that is in front: **that it waits for a timer**, or
  // that is, that its loop has asked for the next turn. `until_next_ms() > 0` is exactly that; the ceiling of turns is for
  // a page that never stops, which must not hang the start (docs/30, docs/60).
  if (alarm != nullptr && g_app_alive) {
    for (uint8_t turn = 0; turn < kSettlingTurns; ++turn) {
      const int32_t wait = luabind::until_next_ms();
      if (wait > 0) break;
      if (!luabind::poll()) break;
    }
    if (!g_app_alive) return true;
    if (!luabind::call_alarm(*alarm, late_ms)) {
      log_printf(pal::kLogWarn, "ALARM", "%u for %s: the app has no on_alarm", static_cast<unsigned>(alarm->id), id);
    } else {
      log_printf(pal::kLogInfo, "ALARM", "%u told to %s in the page it raised (%lld ms late)",
                 static_cast<unsigned>(alarm->id), id, static_cast<long long>(late_ms));
    }
  }
  return true;
}

// When more than one app handles the same extension, the shell asks which one,// every time. Remembering the answer was wrong: it hides the other app and there
// is no way to reach it without naming it on the command line. docs/40 says how
// it behaves.
const int kMaxChoices = 8;
// The same ceiling the virtual file system uses: a path that fits there fits here.
const size_t kChoicePathBytes = 128;

char g_choice_ext[16];
char g_choice_path[kChoicePathBytes];
// **The ids of the apps that can open a file** (0.88.20): the name the door of the apps presents, which carries `-SD` on the
// copy of the card, so the table is as wide as `apps::Entry::id` and an app is never offered by a cut name.
char g_choice_ids[kMaxChoices][40];
uint32_t g_choice_count = 0;
bool g_choosing = false;

void copy_text(char* dst, size_t cap, const char* src) {
  if (cap == 0) return;
  size_t i = 0;
  for (; src[i] != '\0' && i + 1 < cap; ++i) dst[i] = src[i];
  dst[i] = '\0';
}

bool collect_choice(const apps::Entry& entry, void* context) {
  (void)context;
  if (entry.opens_count == 0) return true;
  if (!apps::handles(entry, g_choice_ext)) return true;
  if (g_choice_count >= static_cast<uint32_t>(kMaxChoices)) return false;
  copy_text(g_choice_ids[g_choice_count], sizeof(g_choice_ids[0]), entry.id);
  ++g_choice_count;
  return true;
}

// Asks which app to use and leaves the shell waiting for the number.
bool ask_which_app(const char* ext, const char* path) {
  // A path that does not fit is refused here and said out loud: a cut path would
  // start the app with a file nobody asked for.
  const size_t path_len = strlen(path);
  if (path_len >= sizeof(g_choice_path)) {
    out("that path is too long to keep while asking: ");
    out_num(static_cast<uint32_t>(path_len));
    out(" bytes, the most is ");
    out_num(static_cast<uint32_t>(sizeof(g_choice_path) - 1));
    newline();
    return false;
  }
  copy_text(g_choice_ext, sizeof(g_choice_ext), ext);
  copy_text(g_choice_path, sizeof(g_choice_path), path);
  g_choice_count = 0;
  apps::for_each(nullptr, &collect_choice, nullptr);
  if (g_choice_count == 0) {
    out("no app opens .");
    out(ext);
    newline();
    return false;
  }

  out("more than one app opens .");
  out(ext);
  out(":\r\n");
  for (uint32_t i = 0; i < g_choice_count; ++i) {
    out("  ");
    out_num(i + 1);
    out(") ");
    out(g_choice_ids[i]);
    newline();
  }
  char question[40];
  snprintf(question, sizeof(question), "which one? (1-%u) ", static_cast<unsigned>(g_choice_count));
  out(question);
  // **The question is the prompt for the line editor**: an arrow or a correction on this line has to
  // put the question back, not the shell's `lunok> ` (docs/30).
  set_prompt_text(question, false);
  g_choosing = true;
  return true;
}

// The line that answers the question: a number, or anything else to give up.
bool answer_choice(const char* line) {
  g_choosing = false;
  while (*line == ' ') ++line;
  uint32_t chosen = 0;
  for (const char* p = line; *p >= '0' && *p <= '9'; ++p) {
    chosen = chosen * 10 + static_cast<uint32_t>(*p - '0');
  }
  if (chosen == 0 || chosen > g_choice_count) {
    out("cancelled\r\n");
    return true;
  }

  AStart start;
  start.id = g_choice_ids[chosen - 1];
  start.path = g_choice_path;
  // **The answer is written at the prompt** (0.190.278): the app that is chosen keeps the cable, which is what the person is using to
  // triar-la (docs/30).
  start.wire = Wire::kAttached;
  return start_a_page(start);
}

// open [app] <path>: the file's extension picks the app, unless the app is named.
//
// **`background` is the `&` of the line** (0.190.278): the console this start takes is the prompt's, and the only thing that changes
// it is the `&`—which `execute` has already taken out of the line— (docs/30).
bool open_file(const char* argument, bool background) {
  // One word is a path; two are an app and a path. The words come from the one
  // tokenizer, so a path with spaces goes between quotes and a long path is
  // refused instead of being cut (docs/70).
  char words[2][kWordCap];
  size_t count = 0;
  if (!read_words(argument, words, 2, count)) return false;
  if (count == 0) {
    usage_out("usage: open [app] <path>\r\n");
    return false;
  }

  // **The name of an app as the door presents it** (0.88.20): `reader`, or `reader-SD` for the copy of the card, which is
  // what `run` and the listing answer to.
  char app_id[40];
  app_id[0] = '\0';
  const char* path = words[count - 1];
  if (count == 2) {
    if (strlen(words[0]) + 1 > sizeof(app_id)) {
      out("no app has a name that long: ");
      out(words[0]);
      newline();
      return false;
    }
    copy_text(app_id, sizeof(app_id), words[0]);
  }

  hal::Stat info;
  if (!vfs::stat(path, info)) {
    error_out("no such file: ");
    out(path);
    newline();
    return false;
  }
  if (info.type != hal::NodeType::kFile) {
    error_out("that is not a file: ");
    out(path);
    newline();
    return false;
  }

  char extension[16];
  if (!apps::extension_of(path, extension, sizeof(extension))) {
    out("that file has no extension to open it with\r\n");
    return false;
  }

  if (app_id[0] != '\0') {
    AStart start;
    start.id = app_id;
    start.path = path;
    start.wire = background ? Wire::kDetached : Wire::kAttached;  // the prompt is asking (0.190.278)
    return start_a_page(start);  // the app was named
  }

  apps::Entry handler;
  uint32_t matches = 0;
  if (!apps::find_for_extension(extension, handler, matches)) {
    out("no app opens .");
    out(extension);
    newline();
    return false;
  }
  if (matches == 1) {
    AStart start;
    start.id = handler.id;
    start.path = path;
    start.wire = background ? Wire::kDetached : Wire::kAttached;  // the prompt is asking (0.190.278)
    return start_a_page(start);
  }

  // More than one app handles it: the shell asks, every time (docs/40).
  return ask_which_app(extension, path);
}

// ------------------------------------------------------------- the radio
// `wifi` and `provision` are commands like the rest, not apps: the network of the
// board is the system's, and having to install an app to reach it was a detour
// (docs/30, docs/50). A command does not block: it starts the job and hears the
// answer in the kernel's turn, where the prompt comes back.
const uint32_t kScanMs = 15000;
const uint32_t kAddMs = 20000;
const uint32_t kProvisionMs = 180000;
const uint32_t kNtpMs = 40000;
// A page gets the deadline of a slow server with room to spare, and it may cost
// this much memory out of the free heap (docs/75).
const uint32_t kHttpMs = 40000;
const uint32_t kHttpBytes = 16384;
// How much of the page is printed by hand. A console is not a browser and the rest
// is said as a number instead of shown (docs/30).
const uint32_t kHttpShow = 800;

enum class RadioJob { kNone, kScan, kAdd, kConnect, kProvision, kNtp, kHttp, kRepository, kInstall };
RadioJob g_job = RadioJob::kNone;
char g_job_ssid[33];
// **Where the listing of the repository went**: the command starts the download and folds, and the one that receives
// it when the radio has finished is `radio_done`, so the path has to live outside the stack of that call (docs/30).
char g_repo_path[128];
char g_repo_name[64];
// **What has to be done with the answer**: the list of a directory or the manifest of an app. The command starts the
// work and folds, and the one that carries on when the radio has finished is `radio_done` (docs/30).
bool g_repo_info = false;
char g_repo_app[32];
// **If what has arrived is the repository's index and not the list of folders** (1.0.6).
bool g_repo_index = false;

// **`repo install` is a chain and not a call** (0.86.0): the listing of a folder is one download and every file is
// another, and between two of them the radio comes back to the kernel. What has to live outside the stack is the
// plan —where it goes, what is left to do and which file of the listing it is on—, which is all of this
// (docs/30, docs/70, docs/75).
char g_install_app[32];
char g_install_repo[64];
// **Where the app is and where it is being made** (0.88.14): the name of the app is taken only when every file is there,
// so what is downloaded lives in a folder of its own inside `apps/` and a chain that dies half way does not leave half
// an app that `apps` would count as one (docs/30, docs/70).
char g_install_root[96];   // "/sd/apps/notes", and what a message says
char g_install_work[112];  // "/sd/apps/.notes.install"
char g_install_url[208];   // the address in flight
// **The path of the file in flight, whole**: the folder of the work (a hundred and eleven), the folder being read
// (forty-seven) and the name (forty-seven) are two hundred and eight with the two slashes and the terminator, and a
// destination of two hundred cut the path —the compiler found it on the board's build, 4/11—, which is a file written
// somewhere the system did not mean (docs/30, docs/70).
char g_install_dest[224];  // where the file in flight lands
char g_install_list[176];  // the listing of the folder being read
char g_install_dir[48];    // the folder being read, empty for the root of the app
// **The queue of folders is a file of the app's folder and not a table in RAM** (0.88.9): six of them was a ceiling that
// an app has no reason to respect —an app of nine folders was an install that said so and stopped—, and a folder inside
// a folder had no room in it at all. One line per folder, with the path it has inside the app, and the disk is the
// ceiling (docs/70, docs/75).
char g_install_plan[112];        // "<root>/.folders"
uint16_t g_install_folders = 0;  // folders in the plan
uint16_t g_install_folders_done = 0;
// **Whether the reader is walking the listing of this folder**: it is opened on the first entry and it stays open until
// the folder is finished, which is what turns a listing of twenty files from twenty passes over the document into one
// (0.88.5, docs/75). There is no index to keep: the reader knows where it is.
bool g_install_walking = false;
uint16_t g_install_files = 0;
uint32_t g_install_bytes = 0;
bool g_install_listing = false;  // what is in flight: a listing or a file
bool g_install_pending = false;  // the next step waits for the turn after
// **Who asked for this chain** (0.200.9): `repo install` reads it at the prompt and prints it, and `admin.install` reads it in a
// promise and paints it on its page — and what is printed in the middle of a page is a line on the wire that nobody asked for
// (docs/30, docs/41).
bool g_install_from_a_page = false;

void out_int(int32_t value) {
  if (value < 0) {
    out("-");
    out_num(static_cast<uint32_t>(-value));
    return;
  }
  out_num(static_cast<uint32_t>(value));
}

void print_stored() {
  char ssid[33];
  if (net::stored_ssid(ssid, sizeof(ssid))) {
    out("network: ");
    out(ssid);
    newline();
  } else {
    out("network: none\r\n");
  }
}

// **The whole list, with the one that worked marked** (0.200.47): the pointer is the whole memory of the round, that is, a
// person must be able to see where the next attempt will start. `*` is the one that answered last time and the one that carries no
// mark is one that will be tried behind it (docs/30, docs/50).
void print_the_networks() {
  const uint8_t count = net::network_count();
  if (count == 0) {
    out("networks: none\r\n");
    return;
  }
  out("networks: ");
  out_num(count);
  newline();
  const int8_t last = net::network_last();
  // **The name and the key, in two columns** (0.200.49, the owner: *«I want it with the rest of the wifis and like any other. I want
  // the key too»*): the key is a field of a network like its name, that is, what shows them tells both — a
  // network whose key cannot be seen is a network that cannot be checked (docs/30, docs/50).
  size_t widest = 0;
  for (uint8_t i = 0; i < count; ++i) {
    char ssid[33];
    if (!net::network_at(i, ssid, sizeof(ssid))) continue;
    const size_t len = strlen(ssid);
    if (len > widest) widest = len;
  }
  for (uint8_t i = 0; i < count; ++i) {
    char ssid[33];
    char key[65];
    if (!net::network_at(i, ssid, sizeof(ssid), key, sizeof(key))) continue;
    out("  ");
    out((i == static_cast<uint8_t>(last)) ? "* " : "  ");
    out_num(i + 1);
    out("  ");
    out(ssid);
    spaces(widest - strlen(ssid) + 2);
    // **Una xarxa oberta es diu oberta**: a blank column would be a column a person cannot tell from a mistake (docs/50).
    if (key[0] == '\0') {
      out("(open)");
    } else {
      out(key);
    }
    newline();
  }
  if (last >= 0) out("* is the one that worked last: the next try starts there\r\n");
}

void print_networks(uint32_t count) {
  out("networks: ");
  out_num(count);
  newline();
  for (uint32_t i = 0; i < count; ++i) {
    char ssid[33];
    int32_t rssi = 0;
    if (!net::scan_record(i, ssid, sizeof(ssid), rssi)) continue;
    out("  ");
    out_num(i + 1);
    out(") ");
    // A network that does not say its name is listed as such: an entry that is
    // skipped is indistinguishable from a scan that returned nothing (docs/50).
    out((ssid[0] != '\0') ? ssid : "(hidden network)");
    out("  (");
    out_int(rssi);
    out(" dBm)");
    newline();
  }
}

void say_failed(const char* what, const char* code) {
  error_out(what);
  out((code != nullptr) ? code : "E_NONET");
  newline();
}

// The answer of the one radio job that was running. It arrives in the kernel's
// turn, so this is where the prompt comes back (docs/30).
// **A manifest is small by definition** (the reader of the disk keeps 1 024): two kilobytes are margin and not an
// open door to any page (docs/40, docs/75).
const uint32_t kManifestBytes = 2048;

// **The listing is painted when the radio has finished**, and this function is further down because it is long: what
// `radio_done` needs is the name (docs/30).
void print_listing(const char* path, const char* repo, uint32_t bytes);
// **`repo apps`, the table of the repository's index** (1.0.6): the listing of the API gives the names of the folders and nothing else, that
// is, the table that says what each app asks for and the one that leaves out the ones that do not run here comes from `apps/index.txt`, which the repository
// publishes with `tools/gen_index.py` (docs/40, docs/41).
bool print_index(const char* path, const char* repo, uint32_t bytes);
void print_manifest(const char* text, size_t len, const char* app, const char* label, const char* where);
// **The install, started by the command and carried on in `radio_done`**: it returns true while steps are left, and
// then the prompt does not come back (docs/30, docs/70).
bool install_step();
bool install_done(bool ok, const char* code);

void radio_done(bool ok, const char* code, uint32_t count) {
  const RadioJob job = g_job;
  g_job = RadioJob::kNone;
  if (job == RadioJob::kScan) {
    if (ok) {
      print_networks(count);
    } else {
      say_failed("wifi: the scan failed, ", code);
    }
  } else if (job == RadioJob::kAdd) {
    if (ok) {
      // **The one that answered and not the one that was given** (0.200.47): with a list, `wifi add` may end up in another one —the new
      // one is not there and the usual one is—, and saying the name that was written would be saying it connected to a network that did not answer.
      char on[33] = {0};
      good_out("wifi: on the network ");
      out(net::stored_ssid(on, sizeof(on)) ? on : g_job_ssid);
      newline();
    } else {
      // **La volta sencera ha fallat** (0.200.47): saying how many were tried is what tells a person whether the board found
      // nothing or the list is wrong (docs/30, docs/50). The count goes on the same line, that is, it is written before the line break.
      error_out("wifi: no network came up (");
      out_num(net::network_count());
      out(" tried), ");
      out((code != nullptr) ? code : "E_NONET");
      newline();
    }
  } else if (job == RadioJob::kNtp) {
    if (ok) {
      // The clock is the board's and it has just been set: what a person wants to
      // see is the time it now believes (docs/60).
      hal::IClock* clock = platform().clock();
      const int64_t epoch = (clock != nullptr) ? clock->epoch_ms() : 0;
      good_out("time: ");
      out_num(static_cast<uint32_t>(epoch / 1000));
      out(" (epoch seconds, from ");
      out((clock != nullptr) ? clock->source() : "none");
      out(")\r\n");
    } else if (code != nullptr && strcmp(code, "E_NONET") == 0) {
      // It could not even get on a network, and that is worth its own sentence:
      // "no time came back" would send a person looking at the time server.
      error_out("ntp: the board has no network to use, try `wifi add`\r\n");
    } else {
      say_failed("ntp: no time came back, ", code);
    }
  } else if (job == RadioJob::kConnect) {
    if (ok) {
      print_stored();
    } else {
      say_failed("wifi: the board did not get on the network, ", code);
    }
  } else if (job == RadioJob::kProvision) {
    if (ok) {
      print_stored();
    } else {
      say_failed("provision: nothing came of it, ", code);
    }
  } else if (job == RadioJob::kHttp) {
    // **A page that arrived is an answer and not a failure**: a 2xx in green, anything else in red,
    // and the bytes after it as they were (docs/30). A page longer than what the shell carries
    // arrived too —the board keeps the first bytes and answers `E_TOOBIG`—, so the status and the
    // beginning are shown and the rest is said as a number (docs/30, docs/85).
    const bool cut = !ok && code != nullptr && strcmp(code, "E_TOOBIG") == 0;
    if (ok || cut) {
      uint32_t len = 0;
      const char* body = net::http_body(len);
      const int32_t status = net::http_status();
      if (status >= 200 && status < 300) {
        good_out("http: ");
      } else {
        error_out("http: ");
      }
      out_int(status);
      out(" ");
      out_num(len);
      out(" bytes");
      const bool saved = net::http_saved();
      if (saved) {
        // **Where the whole page is**: a path a person can `cat`, `app` or copy to the card, which is
        // the point of downloading a page that does not fit (docs/30, docs/70).
        out(", saved to ");
        out(net::http_saved_path());
      }
      if (cut) {
        error_out(", and the page is longer than the ");
        out_num(kHttpBytes);
        error_out(" bytes this shell carries");
      }
      out("\r\n");
      // The body is bytes and not text, so it goes out with its length and only
      // the beginning of it: the rest is a number and not a screenful nobody
      // asked for (docs/30). A page that went to a file is read back from there,
      // because that file is the page (docs/30, docs/70).
      uint32_t shown = (len < kHttpShow) ? len : kHttpShow;
      if (saved) {
        size_t got = 0;
        char head[kHttpShow];
        if (vfs::read_file(net::http_saved_path(), head, sizeof(head), got) && got > 0) {
          out_bytes(head, static_cast<uint32_t>(got));
          shown = static_cast<uint32_t>(got);
        } else {
          shown = 0;
        }
      } else if (body != nullptr && shown > 0) {
        out_bytes(body, shown);
      }
      if (shown < len) {
        out("... ");
        out_num(len - shown);
        out(" bytes more");
      }
      newline();
    } else if (code != nullptr && strcmp(code, "E_NONET") == 0) {
      error_out("http: the board has no network to use, try `wifi add`\r\n");
    } else if (code != nullptr && strcmp(code, "E_TLS") == 0) {
      error_out("http: the certificate was not accepted\r\n");
    } else if (code != nullptr && strcmp(code, "E_IO") == 0) {
      // The page had a file to go to and the volume did not take it: no room, or a write that did not
      // go in. It is said as what happened and not as a code (docs/30, docs/70).
      error_out("http: the page did not fit where it was going\r\n");
    } else {
      say_failed("http: nothing came back, ", code);
    }
  } else if (job == RadioJob::kInstall) {
    if (install_done(ok, code)) return;  // another download is on its way: the prompt is not due
  } else if (job == RadioJob::kRepository) {
    // **A 200 is the list and everything else is an answer that is not**: the 404 of a repository or of a directory
    // that is not there is said with the number, because looking it up in the documentation of GitHub is what a
    // person would do (docs/30).
    const int32_t status = net::http_status();
    if (ok && status == 200 && g_repo_info) {
      uint32_t len = 0;
      const char* body = net::http_body(len);
      if (body == nullptr || len == 0) {
        error_out("repo: the manifest came empty\r\n");
      } else {
        // **Where the manifest came from, in one string**: the card says it in parentheses and the two callers
        // —the repository and the disk— differ only in that (0.120.0, docs/30).
        char where[128];
        snprintf(where, sizeof(where), "%s/apps/%s", g_repo_name, g_repo_app);
        print_manifest(body, len, g_repo_app, "repo: ", where);
      }
    } else if (ok && status == 200) {
      hal::Stat info;
      uint32_t bytes = 0;
      if (vfs::stat(net::http_saved_path(), info)) bytes = info.size;
      if (g_repo_index) {
        (void)print_index(net::http_saved_path(), g_repo_name, bytes);
        g_repo_index = false;
      } else {
        print_listing(net::http_saved_path(), g_repo_name, bytes);
      }
      out("repo: the answer is in ");
      out(net::http_saved_path());
      newline();
    } else if (ok && g_repo_info) {
      error_out("repo: the server answered ");
      out_int(status);
      error_out(", and a manifest is a 200 (is the app name right?)");
      newline();
    } else if (ok) {
      error_out("repo: the server answered ");
      out_int(status);
      error_out(", and a listing is a 200 (is the repository and the directory right?)");
      newline();
    } else if (code != nullptr && strcmp(code, "E_NONET") == 0) {
      error_out("repo: the board has no network to use, try `wifi add`\r\n");
    } else if (code != nullptr && strcmp(code, "E_TLS") == 0) {
      error_out("repo: the certificate was not accepted\r\n");
    } else if (code != nullptr && strcmp(code, "E_IO") == 0) {
      error_out("repo: the answer did not fit where it was going\r\n");
    } else {
      say_failed("repo: nothing came back, ", code);
    }
  }
  prompt();
}

bool take_radio(RadioJob job) {
  if (!net::available()) {
    // Not "this board has no radio": every ESP32 has one, and the Paper is a
    // board whose HAL does not implement it yet. Saying which of the two it is
    // saves the next person the same question (docs/50, docs/90).
    out("no radio in this build: the HAL of this board does not provide one\r\n");
    return false;
  }
  if (g_job != RadioJob::kNone || net::busy()) {
    // Saying what it is doing, because "busy" with no subject left the board
    // locked: a provisioning waiting for a phone answered `the radio is busy` to
    // everything and there was no way out (measured on the board, 31/10).
    out("the radio is busy: ");
    out(net::busy_with());
    out(", use `wifi stop` to drop it\r\n");
    return false;
  }
  g_job = job;
  net::set_done(&radio_done);
  return true;
}

void drop_radio() {
  g_job = RadioJob::kNone;
  net::set_done(nullptr);
}

// Drops whatever the radio is doing. False when it was doing nothing, which is
// not an error: the person asked to stop something that was already stopped.
bool stop_radio_now() {
  const bool doing = (g_job != RadioJob::kNone) || net::busy() || net::is_up();
  if (!doing) return false;
  // The radio goes off the network too: a board that nobody asked to keep
  // connected does not stay connected (docs/75).
  net::stop();
  if (g_job != RadioJob::kNone) drop_radio();
  return true;
}

// wifi: what the board has, a scan, a network added by hand, a network forgotten.
bool command_wifi(const char* argument) {
  char words[3][kWordCap];
  size_t count = 0;
  if (!read_words(argument, words, 3, count)) return false;

  if (count == 0) {
    if (!net::available()) {
      error_out("wifi: no radio in this build: the HAL of this board does not provide one\r\n");
      return false;
    }
    // **The list and the state** (0.200.47): with more than one network stored, `network: casa` was the whole answer and there
    // was no way to know what else the board would try. The list carries the pointer marked and the state says whether the radio is there
    // (docs/30, docs/50).
    print_the_networks();
    print_stored();
    out("state: ");
    out(net::state_name());
    newline();
    return true;
  }

  if (strcmp(words[0], "scan") == 0) {
    if (count != 1) {
      usage_out("usage: wifi scan\r\n");
      return false;
    }
    if (!take_radio(RadioJob::kScan)) return false;
    if (!net::scan_start(kScanMs)) {
      drop_radio();
      error_out("wifi: the radio did not start the scan\r\n");
      return false;
    }
    return true;
  }

  // Getting on the network the board already knows, which is what a person
  // expects after a reboot: the record is there, the radio is not, and this is
  // the word that puts them together (docs/50).
  // `start` is the same word as `connect`: it is what a person types when the
  // board is off and they want it on (docs/50).
  if (strcmp(words[0], "connect") == 0 || strcmp(words[0], "start") == 0) {
    if (count > 2) {
      usage_out("usage: wifi connect [ssid]\r\n");
      return false;
    }
    // **The list or what the driver has** (0.200.47): a board set up by a phone has no list and still knows a network, that is
    // the question is whether there is anything to connect to and not whether the list is full (docs/50).
    char any[33];
    if (net::network_count() == 0 && !net::stored_ssid(any, sizeof(any))) {
      error_out("wifi: the board has no network to connect to\r\n");
      return false;
    }
    // **With a name, the round starts with that one** (0.200.47): `wifi connect feina` is a person saying where to start, and the
    // rest of the circle is still tried if it does not answer (docs/30, docs/50).
    const char* from = (count == 2) ? words[1] : nullptr;
    if (from != nullptr) {
      char found[33];
      bool there = false;
      for (uint8_t i = 0; i < net::network_count(); ++i) {
        if (net::network_at(i, found, sizeof(found)) && strcmp(found, from) == 0) there = true;
      }
      if (!there) {
        error_out("wifi: that network is not in the list, see `wifi`\r\n");
        return false;
      }
    }
    if (!take_radio(RadioJob::kConnect)) return false;
    copy_text(g_job_ssid, sizeof(g_job_ssid), (from != nullptr) ? from : "");
    if (!net::connect_named(from, kAddMs)) {
      drop_radio();
      error_out("wifi: the radio did not start the connection\r\n");
      return false;
    }
    return true;
  }

  if (strcmp(words[0], "add") == 0) {
    if (count < 2 || count > 3) {
      usage_out("usage: wifi add <ssid> [password]\r\n");
      return false;
    }
    if (!take_radio(RadioJob::kAdd)) return false;
    copy_text(g_job_ssid, sizeof(g_job_ssid), words[1]);
    // The password goes on the command line, so it is in the terminal and in the
    // shell's history: there is no screen to type it on, and that is the price
    // (docs/50).
    if (!net::add_network(g_job_ssid, (count == 3) ? words[2] : "", kAddMs)) {
      drop_radio();
      error_out("wifi: the board did not take the network\r\n");
      return false;
    }
    return true;
  }

  if (strcmp(words[0], "forget") == 0 || strcmp(words[0], "del") == 0) {
    if (count > 2) {
      usage_out("usage: wifi forget [ssid]\r\n");
      return false;
    }
    // **One network or all of them** (0.200.47): with a name it goes out of the list and the others stay, which is what is needed when
    // the neighbour's is no longer there. With no name it is the usual one: the list and the driver's copy (docs/30, docs/50).
    const char* which = (count == 2) ? words[1] : nullptr;
    if (which == nullptr) {
      // Forgetting is the person's decision over the radio, so whatever was
      // running is dropped first: a command that cannot answer leaves the board
      // with no way out (measured on the board, 31/10).
      if (stop_radio_now()) out("radio: stopped\r\n");
      if (!net::forget()) {
        error_out("wifi: the board did not let go of the network\r\n");
        return false;
      }
      out("network: none\r\n");
      return true;
    }
    bool there = false;
    char found[33];
    for (uint8_t i = 0; i < net::network_count(); ++i) {
      if (net::network_at(i, found, sizeof(found)) && strcmp(found, which) == 0) there = true;
    }
    if (!there) {
      error_out("wifi: that network is not in the list, see `wifi`\r\n");
      return false;
    }
    // **The one that is erased may be the one that is connected**: if it is, the radio goes first, because a board connected to a
    // network it no longer knows is a board that cannot be disconnected (docs/50).
    char up[33];
    if (net::stored_ssid(up, sizeof(up)) && strcmp(up, which) == 0) {
      if (stop_radio_now()) out("radio: stopped\r\n");
    }
    if (!net::forget_named(which)) {
      error_out("wifi: the board did not let go of that network\r\n");
      return false;
    }
    out("network: ");
    out(which);
    out(" is out of the list\r\n");
    return true;
  }

  // The way out of a job that is going nowhere: the access point goes down and
  // the prompt comes back (docs/30).
  if (strcmp(words[0], "stop") == 0) {
    if (count != 1) {
      usage_out("usage: wifi stop\r\n");
      return false;
    }
    if (!stop_radio_now()) {
      out("radio: nothing to stop\r\n");
      return true;
    }
    out("radio: stopped\r\n");
    return true;
  }

  usage_out("usage: wifi | wifi connect [ssid] | wifi scan | wifi add <ssid> [password] | wifi forget [ssid] | "
            "wifi stop\r\n");
  return false;
}

// ntp [server]: sets the clock from a time server. Short on purpose: it is the
// command a person types to see whether the board knows what day it is (docs/60).
bool command_ntp(const char* argument) {
  char words[1][kWordCap];
  size_t count = 0;
  if (!read_words(argument, words, 1, count)) return false;
  if (!take_radio(RadioJob::kNtp)) return false;
  // `ntp` is a task of the queue: it brings the network up by itself and lets go
  // of it when it is done, so a person does not have to connect first (docs/75).
  if (!net::ntp((count > 0) ? words[0] : nullptr, kNtpMs)) {
    drop_radio();
    error_out("ntp: the radio did not take it\r\n");
    return false;
  }
  return true;
}

// The name a page gets on a volume: the last part of the address, without the query or the anchor, and
// only the characters a file name can have — `index.html?x=1` is `index.html` and not a path of its own
// (docs/70).
void page_name(const char* url, char* out, size_t cap) {
  const char* begin = url;
  const char* end = url;
  for (const char* p = url; *p != '\0'; ++p) {
    if (*p == '?' || *p == '#') break;
    if (*p == '/') begin = p + 1;
    end = p + 1;
  }
  size_t used = 0;
  for (const char* p = begin; p < end && used + 1 < cap; ++p) {
    const char c = *p;
    const bool plain = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
                       (c >= '0' && c <= '9') || c == '.' || c == '-' || c == '_';
    out[used++] = plain ? c : '_';
  }
  if (used == 0) {
    const char kDefault[] = "page.html";
    const size_t take = (sizeof(kDefault) - 1 < cap - 1) ? sizeof(kDefault) - 1 : cap - 1;
    memcpy(out, kDefault, take);
    used = take;
  }
  out[used] = '\0';
}

// **Where a page that does not fit goes**: the card when the board has one that can be written, the
// flash when it has not, and a directory of pages that is made here so the path a person reads is a
// path that exists (docs/30, docs/70). False when neither volume takes it, and then the page is asked
// for in memory only, which is what the shell did before there was a place to put it.
bool page_place(const char* url, char* out, size_t cap) {
  const char* dir = "/littlefs/http";
  hal::Stat probe;
  if (vfs::stat("/sd", probe) && vfs::is_writable("/sd")) dir = "/sd/http";
  hal::IStorage* storage = nullptr;
  char rel[96];
  if (!vfs::resolve(dir, storage, rel, sizeof(rel)) || storage == nullptr) return false;
  if (!vfs::is_writable(dir)) return false;
  hal::Stat there;
  if (!storage->stat(rel, there)) storage->mkdir(rel);
  char name[32];
  page_name(url, name, sizeof(name));
  const int written = snprintf(out, cap, "%s/%s", dir, name);
  return written > 0 && static_cast<size_t>(written) < cap;
}

// http <url> [path]: a page, downloaded and shown. It is a task of the queue like the time: it brings
// the network up by itself and lets go of it afterwards, so a person does not have to connect first.
// **With one word the page is held in memory and, when it does not fit, it goes to a file whole** —a
// page is asked for to be read, and half a page is not one—; with two, memory holds nothing and the
// page goes straight to the path (docs/30, docs/70, docs/75).
bool command_http(const char* argument) {
  char words[2][kWordCap];
  size_t count = 0;
  if (!read_words(argument, words, 2, count)) return false;
  if (count == 0) {
    usage_out("usage: http <url> [path]\r\n");
    return false;
  }
  char spill[128];
  spill[0] = '\0';
  const char* place = nullptr;
  if (count == 2) {
    place = words[1];
  } else if (page_place(words[0], spill, sizeof(spill))) {
    place = spill;
  }
  if (!take_radio(RadioJob::kHttp)) return false;
  const luabind::NetRefuse refused =
      (count == 2) ? net::http_download(words[0], place, kHttpMs)
                   : net::http_get_spill(words[0], kHttpBytes, place, kHttpMs);
  if (refused != luabind::NetRefuse::kOk) {
    drop_radio();
    if (refused == luabind::NetRefuse::kTooBig) {
      // The address does not fit, and it is said with the number: half an address
      // is a page nobody asked for (docs/30).
      error_out("http: that address is longer than the ");
      out_num(net::http_url_cap());
      out(" bytes the system carries\r\n");
    } else if (refused == luabind::NetRefuse::kInval) {
      error_out("http: there is no address to fetch\r\n");
    } else if (refused == luabind::NetRefuse::kNoVolume) {
      error_out("http: that is not a place this board can write\r\n");
    } else {
      error_out("http: the radio did not take it\r\n");
    }
    return false;
  }
  return true;
}

// **The manifest of an app, read from the body that arrived**: the seven keys a manifest has and what each of them
// means. The JSON reader of the system is the same one that reads the manifests of the disk —pull, no tree— so what
// comes out here is what the system would see if the app were on the board (docs/40, docs/75).
//
// **The same card answers for an app of this disk** (0.120.0): `label` and `where` are what the first line says it is
// looking at —`repo: <title> (<repo>/apps/<id>)` for one of the repository and `app: <title> (<door>)` for one that is
// already here—, and nothing else changes, because the manifest is the same kind of file in both places.
void print_manifest(const char* text, size_t len, const char* app, const char* label, const char* where) {
  char title[64] = {0};
  char version[24] = {0};
  char author[48] = {0};
  char entry[48] = {0};
  // **A list of extensions and not a name** (0.120.0): the card shows `opens` as the manifest writes it —the fifteen
  // names of PaperOS's Editor are fifty-five bytes— so the room is what a whole list of the system takes (docs/40).
  char opens[96] = {0};
  char opens_arg[32] = {0};
  char icon[48] = {0};
  char description[256] = {0};
  char boards[8][lunok::json::kStringItemCap];
  uint32_t board_count = 0;
  uint32_t board_total = 0;
  // **A card that shows a dash for a list of nine is a card that lies**: the list is read the same way the board reads
  // it, and when it is longer than this system carries the card says how long it is (docs/30, docs/75).
  const lunok::json::Strings boards_read =
      lunok::json::get_strings(text, len, "boards", boards, 8, board_count, &board_total);

  const bool has_title = lunok::json::get_string(text, len, "title", title, sizeof(title));
  const bool has_entry = lunok::json::get_string(text, len, "entry", entry, sizeof(entry));
  lunok::json::get_string(text, len, "version", version, sizeof(version));
  lunok::json::get_string(text, len, "author", author, sizeof(author));
  lunok::json::get_string(text, len, "opens", opens, sizeof(opens));
  // **The two keys of 0.120.0**: the switches the app wants when it is handed a file and the badge a listing would
  // paint. Both are optional and the card says so with a dash instead of hiding them (docs/30, docs/40).
  lunok::json::get_string(text, len, "opensArgs", opens_arg, sizeof(opens_arg));
  lunok::json::get_string(text, len, "icon", icon, sizeof(icon));
  lunok::json::get_string(text, len, "description", description, sizeof(description));
  // **What a manifest carries and the card did not say** (0.189.99): `launcher`, which is a yes or a no, and since 1.0.0 the
  // list of permissions, which is what decides which tables the machine will have —and `admin` is one of them and not a separate sign—.
  // The dash means the same as in the rest of the card: that the manifest does not say it (docs/30, docs/40).
  bool launcher = false;
  const bool has_launcher = lunok::json::get_bool(text, len, "launcher", launcher);
  char permissions[apps::Entry::kMaxPermissionsBytes];
  const bool has_permissions =
      lunok::json::get_names(text, len, "permissions", permissions, sizeof(permissions)) == lunok::json::Strings::kOk;
  // **And the hardware it asks for** (1.0.5): `needs`, which is what says the flavour —an A2DP app only fits in the Bluedroid side— and
  // that until now the manifest could write and the card did not know how to read (docs/30, docs/40).
  char needs[96];
  const bool has_needs =
      lunok::json::get_names(text, len, "needs", needs, sizeof(needs)) == lunok::json::Strings::kOk;
  // **And what it takes advantage of if it is there** (1.0.10): `optional` is the hardware the page uses when the board has it and on which it does not depend —the
  // map receiver is the first—, that is, the sheet says it apart from what it asks for (docs/30, docs/40).
  char optional[96];
  const bool has_optional =
      lunok::json::get_names(text, len, "optional", optional, sizeof(optional)) == lunok::json::Strings::kOk;
  const char* launcher_text = launcher ? "true" : "false";

  good_out(label);
  out((has_title) ? title : app);
  out(" (");
  out(where);
  out(")");
  newline();

  // **One key per line and the name on the left**, which is what makes a card readable: what is not there is said
  // with a long dash and is not hidden (docs/30).
  struct Field {
    const char* name;
    const char* value;
    bool known;
  };
  const Field fields[] = {
      {"title", title, has_title},
      {"version", version, version[0] != '\0'},
      {"author", author, author[0] != '\0'},
      {"entry", entry, has_entry},
      {"opens", opens, opens[0] != '\0'},
      {"opensArgs", opens_arg, opens_arg[0] != '\0'},
      {"boards", nullptr, board_count > 0 || boards_read == lunok::json::Strings::kTooMany},
      {"launcher", launcher_text, has_launcher},
      {"permissions", permissions, has_permissions},
      {"needs", needs, has_needs},
      {"optional", optional, has_optional},
      {"icon", icon, icon[0] != '\0'},
      {"description", description, description[0] != '\0'},
  };
  for (const Field& field : fields) {
    out("  ");
    out(field.name);
    for (size_t pad = strlen(field.name); pad < 12; ++pad) out(" ");
    if (!field.known) {
      out("--");
    } else if (field.value == nullptr) {
      if (boards_read == lunok::json::Strings::kTooMany) {
        out_num(board_total);
        out(" in the manifest, more than this system carries");
      } else {
        for (uint32_t i = 0; i < board_count; ++i) {
          if (i > 0) out(", ");
          out(boards[i]);
        }
      }
    } else if (strcmp(field.value, "") == 0) {
      out("--");
    } else if (strcmp(field.name, "description") != 0) {
      out(field.value);
    } else {
      // **The description is the only line that does not fit**: it is broken at the space before column 80 and the
      // continuations go under what the field says, which is what makes a card readable (docs/30).
      const size_t kLine = 80;
      size_t used = 12;
      const char* word = field.value;
      bool first = true;
      while (*word != '\0') {
        const char* space = strchr(word, ' ');
        const size_t len = (space != nullptr) ? static_cast<size_t>(space - word) : strlen(word);
        // **The first word goes after what the field says and the others are separated by a space**: counting it
        // wrong glues two words together, and a card that says "Amodal" cannot be read (seen on the console, 4/11).
        const size_t gap = first ? 0 : 1;
        if (!first && used + gap + len > kLine) {
          newline();
          spaces(14);
          used = 14;
        } else if (!first) {
          out(" ");
          ++used;
        }
        out_bytes(word, len);
        used += len;
        first = false;
        word += len;
        if (*word == ' ') ++word;
      }
    }
    newline();
  }
  // **An app without `title` or without `entry` cannot be run by anybody**: the manifest is there and the system
  // refuses it, so the card says it instead of pretending it is an app like the others (docs/40).
  bool usable = has_title && has_entry;
  if (!usable) {
    error_out("  not a usable app: ");
    out(!has_title ? "no title" : "no entry");
    newline();
  }
  // **And the question a person really asks** (1.0.5): can it run here or not, and why. It goes through the same judge as the list,
  // the gate of `run` and the shop —`apps::judge`— so that this card and the shop cannot give two answers (docs/40, docs/41).
  if (usable) {
    apps::Entry entry;
    if (apps::judge(text, len, app, entry)) {
      if (apps::runs_here(entry)) {
        good_out("  runs here: ");
        out(platform().id());
        newline();
      } else {
        out("  not here: ");
        out(apps::why_not(entry));
        newline();
      }
    }
  }
}

// **`apps info <id>`** (0.120.0): the manifest of an app that is already on the disk, read and shown with the card of
// the repository —one card for the two, because a manifest is the same kind of file wherever it is—. A name the door
// does not have is said as a missing app and not as an empty card, since a card of a file that is not there would be
// the one answer that is a lie (docs/30, docs/40).
bool apps_info(const char* id) {
  char root[96];
  if (id == nullptr || id[0] == '\0' || !apps::root_of(id, root, sizeof(root))) {
    usage_out("usage: apps info <id>\r\n");
    return false;
  }
  char path[128];
  const int made = snprintf(path, sizeof(path), "%s/manifest.json", root);
  if (made <= 0 || static_cast<size_t>(made) >= sizeof(path)) {
    error_out("apps: that name is too long to read a manifest from\r\n");
    return false;
  }
  // **The ceiling of the scan, not one of its own**: 1 024 B is what the reader of the disk keeps, and a card that
  // could show more than the system reads would be showing something the board would not see (docs/40, docs/75).
  // **The buffer is the command's and not the stack's** (0.120.0): a whole manifest is a kilobyte, `apps info` is
  // inlined into `execute` —measured with `-fstack-usage`: 2 272 B became 2 640 B—, and one command runs at a time on
  // the task of the console, so a block of its own is better than a kilobyte of the stack that an app shares with
  // everything else. **And it is not a static block** (0.190.206): was a `.bss` kilobyte of the board for a command a person
  // types once; now it is `pal::Scratch`, which takes it from the extra memory and returns it on exit, with a single exit per
  // path and nothing to remember (docs/75).
  pal::Scratch manifest(1024, pal::kMemoryShell);
  char* text = static_cast<char*>(manifest.get());
  if (text == nullptr) {
    error_out("apps: no memory to read a manifest\r\n");
    return false;
  }
  size_t len = 0;
  if (!vfs::read_file(path, text, 1023, len)) {
    error_out("no such app: ");
    out(id);
    newline();
    return false;
  }
  text[len] = '\0';
  print_manifest(text, len, id, "app: ", root);
  return true;
}

// **The listing, in columns and without holding it whole**: one walk of the file to count the folders and know the
// width of the widest one, and another to paint them. What is kept is a row, not the list: the document is tens of
// kilobytes and the board does not have to hold them anywhere (docs/75).
void print_listing(const char* path, const char* repo, uint32_t bytes) {
  char name[48];
  uint32_t count = 0;
  size_t widest = 0;
  {
    // **The listing is not a local**: it is about 2 300 B of window and the board's stack is sixteen kilobytes with the
    // shell, the radio and the install already on it. The two walks of this function take turns on the same object
    // (docs/75).
    repository::Listing& measure = repository::Listing::one();
    if (!measure.open(path)) {
      error_out("repo: the answer is not where it was saved\r\n");
      return;
    }
    while (measure.next(name, sizeof(name))) {
      ++count;
      const size_t len = strlen(name);
      if (len > widest) widest = len;
    }
    measure.close();
  }
  good_out("repo: ");
  out_num(count);
  out(" folders in ");
  out(repo);
  out(" (");
  out_num(bytes);
  out(" B of JSON)");
  newline();
  if (count == 0) {
    out("repo: the directory is empty, or it is not a directory of that repository\r\n");
    return;
  }
  const uint16_t kColumns = 80;
  size_t step = widest + 2;
  if (step < 8) step = 8;
  size_t per_row = static_cast<size_t>(kColumns) / step;
  if (per_row == 0) per_row = 1;
  if (per_row > 4) per_row = 4;
  char row[8 * 50];
  size_t used = 0;
  size_t in_row = 0;
  repository::Listing& listing = repository::Listing::one();
  if (!listing.open(path)) return;
  while (listing.next(name, sizeof(name))) {
    const size_t len = strlen(name);
    if (len + 1 > sizeof(row) - used) break;
    memcpy(row + used, name, len);
    used += len;
    ++in_row;
    const bool last = (in_row == per_row);
    const size_t pad = last ? 0 : (step - len);
    for (size_t i = 0; i < pad && used + 1 < sizeof(row); ++i) row[used++] = ' ';
    if (last) {
      row[used] = '\0';
      out(row);
      newline();
      used = 0;
      in_row = 0;
    }
  }
  if (used > 0) {
    row[used] = '\0';
    out(row);
    newline();
  }
  // **The shared reader does not go back to the prompt with a file open**: the next command asks it for another one
  // and its `open` would close this one anyway, but a handle held for nobody is a handle (docs/70, docs/75).
  listing.close();
}

// **`repo apps`: the repository's apps, with what they ask for and only the ones that run here** (1.0.6, the owner: *«The repo command must be
// updated to report the permissions of the apps described in manifest.json»* and *«they must filter out the incompatible apps»*): the
// file is the index the repository publishes (`apps/index.txt`, one line per app with its boards, its needs and its tables), so
// this is one download and not forty manifests. Each line goes through `apps::verdict` —the same three questions the kernel asks of an
// app of the disk— and **the ones this board cannot run are not printed**: the count at the top says how many were left out, because a
// list that hides things and does not say so is an empty list (docs/30, docs/40, docs/41).
bool print_index(const char* path, const char* repo, uint32_t bytes) {
  // **The whole file fits in a block and not on the stack**: the index of fifty-one apps is seven and a half kilobytes, and the reader of the
  // disk keeps a kilobyte (docs/75).
  const size_t kIndexCap = 12288;
  pal::Scratch block(kIndexCap, pal::kMemoryShell);
  char* text = static_cast<char*>(block.get());
  if (text == nullptr) {
    error_out("repo: no memory to read the index\r\n");
    return false;
  }
  size_t len = 0;
  if (!vfs::read_file(path, text, kIndexCap - 1, len)) {
    error_out("repo: the answer is not where it was saved\r\n");
    return false;
  }
  text[len] = '\0';
  uint32_t total = 0;
  uint32_t here = 0;
  uint32_t left_out = 0;
  good_out("repo: ");
  out(repo);
  out(" (");
  out_num(bytes);
  out(" B of index)");
  newline();
  char* line = text;
  while (line != nullptr && *line != '\0') {
    char* end = strchr(line, '\n');
    if (end != nullptr) *end = '\0';
    // The six cells, in the order `tools/gen_index.py` writes them: id, title, version, boards, needs, permissions.
    char* cells[6] = {nullptr, nullptr, nullptr, nullptr, nullptr, nullptr};
    char* at = line;
    for (int i = 0; i < 6 && at != nullptr; ++i) {
      cells[i] = at;
      char* tab = strchr(at, '\t');
      if (tab != nullptr) {
        *tab = '\0';
        at = tab + 1;
      } else {
        at = nullptr;
      }
    }
    if (cells[0] != nullptr && cells[0][0] != '\0') {
      ++total;
      char why[96];
      why[0] = '\0';
      const bool judged = apps::verdict(cells[3], cells[4], cells[5], why, sizeof(why));
      if (judged && why[0] == '\0') {
        ++here;
        out("  ");
        out(kStyleHead);
        out(cells[0]);
        out(kStyleOn);
        if (cells[2] != nullptr && cells[2][0] != '\0') {
          out("  ");
          out(kStyleQuiet);
          out(cells[2]);
          out(kStyleOn);
        }
        if (cells[4] != nullptr && cells[4][0] != '\0') {
          out("  [");
          out(cells[4]);
          out("]");
        }
        newline();
      } else {
        ++left_out;
      }
    }
    line = (end != nullptr) ? (end + 1) : nullptr;
  }
  out("  ");
  out_num(here);
  out(" of ");
  out_num(total);
  out(" app(s) run here");
  if (left_out > 0) {
    out(", ");
    out_num(left_out);
    out(" not for this board");
  }
  newline();
  return true;
}

// repo [owner/repo] [path]: **the folders of a directory of the repository, said by the repository** (4/11).
// The browser page is HTML; what a command wants is the list, and the contents API gives it as JSON. It takes the
// radio the way `http` does and lets it go when it is done, and **the answer is too big for the memory**: it goes to a
// file of the disk and is read in pieces (docs/30, docs/70, docs/75).
// ---- repo install: the whole folder of an app, one download at a time (0.86.0) ----

// **A file the system made goes with the system's own hand**: `vfs::resolve` says which drive it is on and the path
// inside it, and the backend removes it (docs/70).
bool drop_file(const char* path) {
  hal::IStorage* storage = nullptr;
  char rel[128];
  if (!vfs::resolve(path, storage, rel, sizeof(rel)) || storage == nullptr) return false;
  return storage->remove(rel);
}

// **A path the system can carry, or nothing**: `vfs::resolve` refuses a path of a hundred and twenty-eight bytes or
// more (docs/70), and a `snprintf` that does not fit writes half a path, which is a file somewhere nobody asked for. So
// every path the install makes is said whole or the install stops and says why (docs/30, docs/70).
const size_t kPathCap = 128;

bool path_fits(int made, size_t cap) {
  return made > 0 && static_cast<size_t>(made) < cap && static_cast<size_t>(made) < kPathCap;
}

// The path the next file of the listing lands on: the folder the download is being made in, the folder being read, and
// the name (docs/70). False when it does not fit, and then nothing is downloaded to it (docs/30).
bool install_file_path(char* out, size_t cap, const char* name) {
  int made = 0;
  if (g_install_dir[0] == '\0') {
    made = snprintf(out, cap, "%s/%s", g_install_work, name);
  } else {
    made = snprintf(out, cap, "%s/%s/%s", g_install_work, g_install_dir, name);
  }
  return path_fits(made, cap);
}

// **A folder goes with everything inside it**: an install that dies half way leaves the files it already had in its
// folder, and the folder of the download has to be thrown away whole —a `remove` of a folder that is not empty does
// nothing— (docs/70). The tree of an app is two or three levels of what the listing says and the walk is capped there,
// because a folder that is deeper than anything this system makes is not worth a stack.
//
// **What was thrown away is counted** (0.89.0): the same three numbers `repo install` says when it puts an app in, so an
// app that is deleted says how much room came back. A caller that does not care passes nothing.
//
// **And the recursion is only one** (0.189.157): `vfs::drop_tree` is the one the erasing of an app uses and the one that moves a
// folder, that is, this shell only passes it the count (docs/70).
struct Dropped {
  uint32_t files;
  uint32_t folders;
  uint32_t bytes;
};

void drop_tree(const char* path, uint8_t depth, Dropped* counted = nullptr) {
  (void)depth;
  vfs::Dropped gone;
  if (!vfs::drop_tree(path, gone)) return;
  if (counted == nullptr) return;
  counted->files += gone.files;
  counted->folders += gone.folders;
  counted->bytes += gone.bytes;
}

// **`apps remove <id>`: the app goes, and only the app** (0.89.0). The id is the name `apps` and `run` show —`squares`
// for the copy of the flash and `squares-SD` for the copy of the card— so one of two copies leaves the disk without the
// other, which is the whole reason the door presents them apart. **Its settings and its data stay** (`/cfg/<id>` and
// `/data/<id>`): those are what the app left behind and not the app, and a person who wants them gone says so with
// another path, not with this one (docs/30, docs/40, docs/70).
bool apps_remove(const char* id) {
  // **The same door as `admin.uninstall`** (0.189.157): the folder, the alarms the app had armed and the sessions it had
  // written, all in `apps::remove`; the prompt only says what went. **Its settings and its data stay** (docs/30,
  // docs/40, docs/70).
  if (id == nullptr || id[0] == '\0') {
    usage_out("usage: apps remove <id>\r\n");
    return false;
  }
  apps::Removing gone;
  if (!apps::remove(id, gone)) {
    // **The two errors are two and they are worded differently** (docs/40): a folder that is not there and a folder that is there but
    // carries no manifest are not the same mistake, and a person typing a name has to know which one they made.
    if (gone.missing == apps::Removing::Missing::kNotDropped) {
      error_out("apps: ");
      out(id);
      out(" is still there (a read-only disk, or a file the disk would not remove)\r\n");
    } else if (gone.missing == apps::Removing::Missing::kNoManifest) {
      error_out("not an app: ");
      out(id);
      out(" has no manifest.json\r\n");
    } else {
      error_out("no such app: ");
      out(id);
      out("\r\n");
    }
    return false;
  }
  good_out("apps: ");
  out(id);
  out(" removed from ");
  out(gone.disk);
  out(", ");
  out_num(gone.gone.files);
  out((gone.gone.files == 1) ? " file" : " files");
  if (gone.gone.folders > 0) {
    out(", ");
    out_num(gone.gone.folders);
    out((gone.gone.folders == 1) ? " folder" : " folders");
  }
  out(", ");
  out_num(gone.gone.bytes);
  out(" bytes");
  if (gone.alarms > 0) {
    out(", ");
    out_num(gone.alarms);
    out((gone.alarms == 1) ? " alarm" : " alarms");
  }
  if (gone.session_blocks > 0) {
    out(", ");
    out_num(gone.session_blocks);
    out(" session block(s)");
  }
  if (gone.session_files > 0) {
    out(", ");
    out_num(gone.session_files);
    out(" file(s) of cache");
  }
  out("\r\n");
  return true;
}

// **A folder of the disk moves**, and only inside the same one: an app is not moved from the card to the flash by a
// rename, and a caller that asked for that is asking for the wrong thing (docs/70).
bool path_rename(const char* from, const char* to) {
  hal::IStorage* a = nullptr;
  hal::IStorage* b = nullptr;
  char rel_a[128];
  char rel_b[128];
  if (!vfs::resolve(from, a, rel_a, sizeof(rel_a)) || a == nullptr) return false;
  if (!vfs::resolve(to, b, rel_b, sizeof(rel_b)) || b == nullptr) return false;
  if (a != b) return false;
  return a->rename(rel_a, rel_b);
}

// **The app goes into place in one step** (0.88.14): every file was downloaded into a folder of the system, and the name
// of the app is only taken when the chain has arrived whole. An app that was already there is moved out of the way first
// and put back if the last move fails, so an update that dies leaves the app of before and not a mixture of the two
// (docs/30, docs/70).
bool install_place() {
  hal::Stat info;
  const bool there = vfs::stat(g_install_root, info) && info.type == hal::NodeType::kDir;
  char old[112];
  const int made = snprintf(old, sizeof(old), "%s.old", g_install_root);
  if (made <= 0 || static_cast<size_t>(made) >= sizeof(old)) return false;
  if (there) {
    // A folder of an install that died in the middle of this step is not a wall.
    drop_tree(old, 0);
    if (!path_rename(g_install_root, old)) return false;
  }
  if (!path_rename(g_install_work, g_install_root)) {
    if (there) path_rename(old, g_install_root);
    return false;
  }
  if (there) drop_tree(old, 0);
  return true;
}

// **A folder of the plan, one per line**: the path it has inside the app, so a folder inside a folder is one more line
// and not a second level of a table that never had room for it (docs/30, docs/70).
bool install_plan_add(const char* path) {
  hal::IStorage* storage = nullptr;
  char rel[128];
  if (!vfs::resolve(g_install_plan, storage, rel, sizeof(rel)) || storage == nullptr) return false;
  hal::FileSlot slot;
  if (!storage->open(rel, hal::OpenMode::kAppend, slot)) return false;
  const size_t len = strlen(path);
  bool ok = storage->write(slot, path, static_cast<uint32_t>(len)) == static_cast<int32_t>(len);
  if (ok) ok = storage->write(slot, "\n", 1) == 1;
  storage->close(slot);
  return ok;
}

// **The k-th folder of the plan**: the file is read from its first byte every time, which is one pass over a few bytes
// per folder —ten folders are a hundred and twenty bytes, next to the two kilobytes of the listing it walks— and not a
// table in RAM with a ceiling on it (docs/70, docs/75).
bool install_plan_line(uint16_t index, char* out, size_t cap) {
  if (out == nullptr || cap == 0) return false;
  out[0] = '\0';
  hal::IStorage* storage = nullptr;
  char rel[128];
  if (!vfs::resolve(g_install_plan, storage, rel, sizeof(rel)) || storage == nullptr) return false;
  hal::FileSlot slot;
  if (!storage->open(rel, hal::OpenMode::kRead, slot)) return false;
  char chunk[128];
  uint16_t line = 0;
  size_t used = 0;
  bool found = false;
  int32_t got = 0;
  while (!found && (got = storage->read(slot, chunk, sizeof(chunk))) > 0) {
    for (int32_t i = 0; i < got; ++i) {
      const char c = chunk[i];
      if (c == '\n') {
        if (line == index) {
          found = true;
          break;
        }
        ++line;
        used = 0;
        continue;
      }
      if (line == index && used + 1 < cap) out[used++] = c;
    }
  }
  storage->close(slot);
  out[used] = '\0';
  return found;
}

// **The queue of folders**: the app has as many as it has, and a folder inside a folder is queued with the path it has
// inside the app —which is what its listing is asked for and where its files land— (docs/30, docs/70, docs/75).
bool install_queue_dir(const char* name) {
  if (name[0] == '\0') return true;
  char path[48];
  int made = 0;
  if (g_install_dir[0] == '\0') {
    made = snprintf(path, sizeof(path), "%s", name);
  } else {
    made = snprintf(path, sizeof(path), "%s/%s", g_install_dir, name);
  }
  // **A path that does not fit is said and not cut**: half a path is a folder that is never asked for and an app that
  // arrives without it (docs/30, docs/75).
  if (made <= 0 || static_cast<size_t>(made) >= sizeof(path)) return false;
  if (!install_plan_add(path)) return false;
  ++g_install_folders;
  return true;
}

// The last word, and the state goes back to where it started: the next install is a new one (docs/30).
void install_report(bool ok, const char* why) {
  // **The reader goes back with it**: an install that ends in a failure in the middle of a folder leaves no file of the
  // listing open, and the next command finds the reader as it was (docs/70, docs/75).
  repository::stop();
  g_install_walking = false;
  // **A listing left behind is not left behind**: the folder of the app is the app's and a temporary file of the
  // system in it would be a file its own `fs.list` reads (docs/70).
  if (g_install_list[0] != '\0') drop_file(g_install_list);
  g_install_list[0] = '\0';
  // **The plan goes with it**: the queue of folders is the system's too, and the app's own `fs.list` would read it
  // (docs/70).
  if (g_install_plan[0] != '\0') drop_file(g_install_plan);
  // **An install that installed nothing is not an install**: a 200 that carried no entry is a page that is not a
  // listing, and saying "zero files" with a green face is a lie (docs/30).
  if (ok && g_install_files == 0) {
    ok = false;
    why = "nothing came: is that an app of that repository?";
  }
  // **And the manifest is what says that that is an app** (0.200.9): the shop has had this door since 0.200.0 and the prompt's chain
  // did not, that is, a repository name that was a folder of files without a manifest took an app's name and left a
  // folder that the door does not show and that `apps remove` will not erase (it is not an app). It is the same rule on both sides
  // because now it is the same code (docs/30, docs/40, docs/41).
  if (ok && g_install_work[0] != '\0') {
    char manifest[160];
    const int made = snprintf(manifest, sizeof(manifest), "%s/manifest.json", g_install_work);
    hal::Stat info;
    if (made <= 0 || static_cast<size_t>(made) >= sizeof(manifest) || !vfs::stat(manifest, info) ||
        info.type != hal::NodeType::kFile) {
      ok = false;
      why = "the app came with no manifest.json";
    }
  }
  // **The app takes its name only now** (0.88.14): every file is in the folder of the work, and what is on `apps/<id>`
  // after this line is either the app whole or nothing of it —a chain that dies at the fifth file of nine throws the
  // folder of the work away and leaves the app of before, if there was one, untouched— (docs/30, docs/70).
  if (ok && g_install_work[0] != '\0' && !install_place()) {
    ok = false;
    why = "the app could not be put in place (a disk that is gone or full)";
  }
  // **What the work folder has of the app goes with the failure**: half an app of files is not a folder a person has to
  // clean up by hand (docs/70).
  if (!ok && g_install_work[0] != '\0') drop_tree(g_install_work, 0);
  // **And the launcher has to know it** (0.189.23): the list of apps changed in this very chain, and the app that draws it —the one
  // `cfg home` names— is told between two turns. **Whoever asked for it**: a shop that installs and does not say so leaves
  // the grid of the home with one app less than the disk (docs/30, docs/40).
  if (ok) apps::note_a_change("install", g_install_app);
  // **And if what has been installed does not run on this board, it is said now** (1.0.5): the app is on the disk and the listing will mark it and
  // `run` will refuse it with the same sentence, but a person who has just downloaded twenty-five kilobytes deserves to hear it at that
  // moment and not when they look for it in the list. The judgement is the kernel's and not this line's (docs/40, docs/41).
  if (ok) {
    apps::Entry installed;
    if (apps::read(g_install_app, installed) && !apps::runs_here(installed)) {
      const char* why_not_here = apps::why_not(installed);
      if (g_install_from_a_page) {
        log_printf(pal::kLogWarn, "REPO", "%s is installed and does not run here: %s", g_install_app, why_not_here);
      } else {
        error_out("repo: installed, and it will not run here: ");
        out(why_not_here);
        newline();
      }
    }
  }
  // **Who reads the answer** (0.200.9): a page waits for it in a promise and paints it on its own page, that is, here nothing is
  // printed —the wire is not somebody's page (docs/30, docs/41).
  if (g_install_from_a_page) {
    log_printf(ok ? pal::kLogInfo : pal::kLogWarn, "REPO", "%s: %s", g_install_app,
               ok ? "installed for a page" : ((why != nullptr) ? why : "the install did not finish"));
    luabind::install_progress(ok, why, g_install_files, g_install_folders, g_install_bytes);
  } else if (ok) {
    good_out("repo: ");
    out(g_install_app);
    out(" in ");
    out(g_install_root);
    out(", ");
    out_num(g_install_files);
    out((g_install_files == 1) ? " file" : " files");
    if (g_install_folders > 0) {
      out(", ");
      out_num(g_install_folders);
      out((g_install_folders == 1) ? " folder" : " folders");
    }
    out(", ");
    out_num(g_install_bytes);
    out(" bytes\r\n");
    // **A copy that lands beside one the flash already has is run by its redirected id** (0.164.0): the door presents
    // the flash's copy as `<id>` and the card's as `*<id>` —whose name says the unit, `Editor-SD`—, so a person who
    // installed an app to try a version has to know which name runs what they have just downloaded. The question is the
    // presenter's own —does the flash carry an app of that name?— and not a stat of `/apps/<id>`, which the card would
    // answer too (docs/40, docs/70).
    if (strncmp(g_install_root, "/sd/", 4) == 0 && apps::is_an_app("/littlefs/apps", g_install_app)) {
      out("  the flash has a ");
      out(g_install_app);
      out(" too: run *");
      out(g_install_app);
      out(" to run this copy\r\n");
    }
  } else {
    error_out("repo: ");
    out((why != nullptr) ? why : "the install did not finish");
    newline();
  }
  g_install_app[0] = '\0';
  g_install_dest[0] = '\0';
  g_install_files = 0;
  g_install_bytes = 0;
  g_install_folders = 0;
  g_install_folders_done = 0;
  g_install_dir[0] = '\0';
  g_install_from_a_page = false;
}
// **Every download of the chain takes the radio again** (0.86.0): `radio_done` lets it go when an answer arrives and
// the chain starts another one, so the work in progress has to be said again —if not, the prompt comes back with a
// download in the air and its answer falls into a job that no longer exists— (docs/30, docs/70).
bool install_fetch(const char* url, const char* dest, bool listing, bool address_in_place) {
  g_install_listing = listing;
  // **The address is copied unless the caller says it is already the one in the state** (0.88.14): two of the three
  // callers build it in `g_install_url` and one hands a buffer of its own, and which one it is is now a word of the
  // call and not a comparison of pointers —a pointer comparison is a rule about the caller's buffer that neither the
  // compiler nor a reader can check— (found in the review of 4/11, docs/75).
  if (!address_in_place) snprintf(g_install_url, sizeof(g_install_url), "%s", url);
  if (!take_radio(RadioJob::kInstall)) {
    install_report(false, "the radio is busy with something else");
    return false;
  }
  if (net::http_download(g_install_url, dest, kHttpMs) != luabind::NetRefuse::kOk) {
    drop_radio();
    install_report(false, "the radio did not take a download of the app");
    return false;
  }
  return true;
}

// **The next step, and the prompt only when none are left**: the next file of the listing, or the listing of the next
// folder, or the summary. True means a download is in the air and the radio will call again (docs/30, docs/70).
bool install_step() {
  while (true) {
    repository::Kind kind = repository::Kind::kFile;
    char name[48];
    char url[192];
    // **The listing is opened once and walked on**: `entry_at` answers an index by reading the document from its first
    // byte, so asking it for the twenty files of an app was twenty opens and twenty passes over the whole listing (44 KB
    // with the sixty apps of that day, 6 KB with the eight of today). The reader is the same object and it only has to be
    // where it left off (0.88.5, docs/75).
    if (!g_install_walking) {
      if (!repository::start(g_install_list)) {
        drop_radio();
        install_report(false, "the answer is not where it was saved");
        return false;
      }
      g_install_walking = true;
    }
    if (!repository::next(kind, name, sizeof(name), url, sizeof(url))) {
      // The folder is read: the reader gives the file back, its listing goes away and the next folder, if there is one,
      // is asked for.
      repository::stop();
      g_install_walking = false;
      drop_file(g_install_list);
      // **The next folder comes out of the plan, which is a file on the disk**: there is no ceiling but the disk, and a
      // folder that the plan says it has and the file does not give is a disk that went away in the middle and not a
      // finished install (docs/70, docs/75).
      if (!install_plan_line(g_install_folders_done, g_install_dir, sizeof(g_install_dir))) {
        if (g_install_folders_done < g_install_folders) {
          drop_radio();
          install_report(false, "the plan of the install is not where it was saved");
          return false;
        }
        install_report(true, nullptr);
        return false;
      }
      ++g_install_folders_done;
      // **The listing of a folder is a call to the API**, and it is what says which files it has (docs/30).
      const int made = snprintf(g_install_url, sizeof(g_install_url), "https://api.github.com/repos/%s/contents/apps/%s/%s",
                                g_install_repo, g_install_app, g_install_dir);
      if (made <= 0 || static_cast<size_t>(made) >= sizeof(g_install_url)) {
        drop_radio();
        install_report(false, "that folder has a name this system does not carry");
        return false;
      }
      // **Where the listing of that folder is saved is a path like any other**: it is said whole or the install stops
      // (docs/30, docs/70).
      const int made_list =
          snprintf(g_install_list, sizeof(g_install_list), "%s/%s/.listing.json", g_install_work, g_install_dir);
      if (!path_fits(made_list, sizeof(g_install_list))) {
        drop_radio();
        install_report(false, "the listing of that folder has a path longer than this system carries");
        return false;
      }
      return install_fetch(g_install_url, g_install_list, true, true);
    }
    if (kind == repository::Kind::kDir) {
      // **The screenshots folder is not downloaded** (0.200.5, the owner: *«The Moonlight downloads must ignore the directo
      // ry res/shots of the apps (they are not downloaded nor counted for the app's size)»*): `res/shots` are portraits for whoever looks at
      // the shop and not app code —nine megabytes in twenty apps—, and an install that takes them fills half of LittleFS with
      // photos the board does not read for anything. The gallery asks the repository for them when somebody wants them (docs/30, docs/41, docs/70).
      // **And the decks of Card Kingdom are not downloaded either**: they live on the SD card in `/sd/decks` and the owner uploads them there.
      if (strcmp(name, "shots") == 0 || strcmp(name, "shoots") == 0 ||
          (strcmp(g_install_dir, "res") == 0 && strcmp(name, "decks") == 0))
        continue;
      if (!install_queue_dir(name)) {
        drop_radio();
        install_report(false, "a folder of this app has a path this system does not carry");
        return false;
      }
      continue;
    }
    // **A file of the app**: the raw address the listing gives, written where the app lives —the system makes the
    // path and the folders of the path too, which is what a download does (docs/30, docs/70). **And a path that does not
    // fit is said and not cut**: half a path is a download that lands where nobody asked for it (docs/70).
    if (url[0] == '\0') continue;
    if (!install_file_path(g_install_dest, sizeof(g_install_dest), name)) {
      drop_radio();
      install_report(false, "a file of this app has a path longer than this system carries");
      return false;
    }
    return install_fetch(url, g_install_dest, false, false);
  }
}

// **What came back**: the listing of a folder or one of the files. True while there is work left (docs/30, docs/70).
bool install_done(bool ok, const char* code) {
  const int32_t status = net::http_status();
  char why[128];
  if (g_install_listing) {
    if (!ok || status != 200) {
      drop_radio();
      if (ok) {
        snprintf(why, sizeof(why), "the server answered %ld for a folder, and a listing is a 200",
                 static_cast<long>(status));
      } else {
        snprintf(why, sizeof(why), "the folder did not come (%s)", (code != nullptr) ? code : "E_HTTP");
      }
      install_report(false, why);
      return false;
    }
    g_install_pending = true;
    return true;
  }
  if (!ok || status != 200) {
    drop_radio();
    if (ok) {
      snprintf(why, sizeof(why), "the server answered %ld for a file of the app", static_cast<long>(status));
    } else {
      snprintf(why, sizeof(why), "a file of the app did not come (%s)", (code != nullptr) ? code : "E_HTTP");
    }
    install_report(false, why);
    return false;
  }
  hal::Stat info;
  if (vfs::stat(g_install_dest, info)) g_install_bytes += info.size;
  ++g_install_files;
  // **The chain waits for the turn after**: the page that has just arrived is still the board's until the answer
  // returns, and a download asked for from inside is a second page with one pending — `E_BUSY` (docs/30, docs/75).
  g_install_pending = true;
  return true;
}

// **A repository install, whoever asks for it** (0.200.9, the owner: *«are the download and install steps common?»*):
// `repo install` and `admin.install` are the same chain —the API listing, the folders, the screenshots that are not part of the app, the
// working folder, the name taken once and the manifest that says that that is an app— and the only difference is **who reads the
// answer**: the prompt prints it and a page waits for it in a promise and paints it (docs/30, docs/41). `from_a_page` is this
// difference, and `why` is where a refusal the page has to show goes —the prompt's says it right here (docs/30).
bool start_an_install(const char* app, const char* where, bool from_a_page, char* why, size_t cap) {
  auto refuse = [&](const char* text) -> bool {
    if (from_a_page) {
      if (why != nullptr && cap > 0) copy_text(why, cap, text);
    } else {
      error_out("repo: ");
      out(text);
      newline();
    }
    return false;
  };
  if (app == nullptr || app[0] == '\0' || where == nullptr) return refuse("that is not an app of a repository");
  // The two are what goes into an address and into a path: a space, a quote or a `..` is not a name of either
  // (docs/30, docs/70).
  if (strpbrk(app, " \"/") != nullptr || strstr(app, "..") != nullptr ||
      strpbrk(where, " \"?") != nullptr || strstr(where, "..") != nullptr) {
    return refuse("that is not an app of a repository");
  }
  // **A page does not install itself over itself while it runs**: its own files would go under its feet, which is the rule
  // `admin.uninstall` has had since 0.189.157 (docs/30, docs/40).
  if (from_a_page && app_running() && strcmp(app_id(), app) == 0) {
    return refuse("a page does not install itself while it runs");
  }
  // **One chain at a time**: the plan of a chain is the state of this file, so two at a time would tread on each other (docs/70).
  if (g_job != RadioJob::kNone || g_install_pending) return refuse("the radio is busy with something else");
  const char* unit = cfg::unit();
  if (unit == nullptr || unit[0] == '\0') {
    return refuse("there is nowhere to install it (neither the flash nor a card)");
  }
  // **The disk `cfg` chose**: the card when there is one and the flash when not, which is what the command says
  // (docs/70). The directory is `apps/<app>` and not another one: it is where the system looks for apps (docs/40).
  const int made_root = snprintf(g_install_root, sizeof(g_install_root), "%s/apps/%s",
                                 (strcmp(unit, "sd") == 0) ? "/sd" : "/littlefs", app);
  // **The folder the download is made in**, next to the app and with a dot in front so a person reading `ls apps`
  // knows it is not an app: the app takes the name of the folder only when it is whole (0.88.14, docs/70).
  const int made_work = snprintf(g_install_work, sizeof(g_install_work), "%s/apps/.%s.install",
                                 (strcmp(unit, "sd") == 0) ? "/sd" : "/littlefs", app);
  copy_text(g_install_app, sizeof(g_install_app), app);
  copy_text(g_install_repo, sizeof(g_install_repo), where);
  g_install_files = 0;
  g_install_bytes = 0;
  g_install_folders = 0;
  g_install_folders_done = 0;
  g_install_dir[0] = '\0';
  g_install_dest[0] = '\0';
  g_install_from_a_page = from_a_page;
  const int made_url = snprintf(g_install_url, sizeof(g_install_url), "https://api.github.com/repos/%s/contents/apps/%s",
                                where, app);
  const int made_list = snprintf(g_install_list, sizeof(g_install_list), "%s/.listing.json", g_install_work);
  // **The plan of the folders**, next to the listing and for the same reason: inside the folder of the work, so it is
  // the disk `cfg` chose that carries it (docs/70).
  const int made_plan = snprintf(g_install_plan, sizeof(g_install_plan), "%s/.folders", g_install_work);
  if (made_root <= 0 || static_cast<size_t>(made_root) >= sizeof(g_install_root) || made_work <= 0 ||
      static_cast<size_t>(made_work) >= sizeof(g_install_work) || made_url <= 0 ||
      static_cast<size_t>(made_url) >= sizeof(g_install_url) || made_list <= 0 ||
      static_cast<size_t>(made_list) >= sizeof(g_install_list) || made_plan <= 0 ||
      static_cast<size_t>(made_plan) >= sizeof(g_install_plan)) {
    return refuse("that app has a name longer than this system carries");
  }
  // **A folder of work left by an install that died is not the folder of this one**: it goes whole before the first
  // file, so what lands there is this chain and nothing of the one before (docs/70).
  drop_tree(g_install_work, 0);
  return install_fetch(g_install_url, g_install_list, true, true);
}

bool command_repo(const char* argument) {
  char words[3][kWordCap];
  size_t count = 0;
  if (!read_words(argument, words, 3, count)) return false;
  // **`repo install <app>` downloads the whole directory of the app** (0.86.0): the manifest, the code and whatever
  // it carries in `res/`, onto the disk the person chose with `cfg` —the card when there is one with `auto`, the
  // flash when not—. The listing of the API says which files every folder has and the raw address to download them
  // from, and each one is a download of the queue: the command starts the first and folds, and `radio_done` carries
  // on (docs/30, docs/70). **The chain is the same as a page's** (0.200.9): `start_an_install` is the one body,
  // and the only difference is who reads the answer (docs/30, docs/41).
  if (count > 0 && strcmp(words[0], "install") == 0) {
    if (count < 2) {
      usage_out("usage: repo install <app> [owner/repo]\r\n");
      return false;
    }
    const char* where = (count > 2) ? words[2] : "lunokjod/lunokOS";
    return start_an_install(words[1], where, false, nullptr, 0);
  }
  // **`repo info <app>` wants the manifest and not the list**: it is a file of one kilobyte and there is no disk
  // needed, so it goes with `http_get` into the memory and `print_manifest` paints it (docs/30, docs/75).
  if (count > 0 && strcmp(words[0], "info") == 0) {
    if (count < 2) {
      usage_out("usage: repo info <app> [owner/repo]\r\n");
      return false;
    }
    const char* app = words[1];
    const char* where = (count > 2) ? words[2] : "lunokjod/lunokOS";
    // **The raw manifest and not the one of the API**: the API gives it with the contents in base64 inside an object,
    // and what is wanted is the file as it is (docs/30).
    char raw[192];
    const int made = snprintf(raw, sizeof(raw), "https://raw.githubusercontent.com/%s/main/apps/%s/manifest.json",
                              where, app);
    if (made <= 0 || static_cast<size_t>(made) >= sizeof(raw) || strpbrk(app, " \"/") != nullptr ||
        strpbrk(where, " \"?") != nullptr) {
      error_out("repo: that is not an app of a repository\r\n");
      return false;
    }
    // **The two names are copied with what fits**: what does not fit is refused by the length of the address above,
    // which is the same as the one of the two words (docs/75).
    copy_text(g_repo_name, sizeof(g_repo_name), where);
    copy_text(g_repo_app, sizeof(g_repo_app), app);
    g_repo_info = true;
    if (!take_radio(RadioJob::kRepository)) return false;
    if (net::http_get(raw, kManifestBytes, kHttpMs) != luabind::NetRefuse::kOk) {
      drop_radio();
      g_repo_info = false;
      error_out("repo: the radio did not take it\r\n");
      return false;
    }
    return true;
  }
  g_repo_info = false;
  // **`repo apps`**: the repository's index, with what each app asks for and only the ones this board can run (1.0.6).
  if (count > 0 && strcmp(words[0], "apps") == 0) {
    const char* where = (count > 1) ? words[1] : "lunokjod/lunokOS";
    char url[192];
    const int made = snprintf(url, sizeof(url), "https://raw.githubusercontent.com/%s/main/apps/index.txt", where);
    if (made <= 0 || static_cast<size_t>(made) >= sizeof(url) || strpbrk(where, " \"") != nullptr ||
        strpbrk(where, "?") != nullptr) {
      error_out("repo: that is not a repository\r\n");
      return false;
    }
    if (!page_place(url, g_repo_path, sizeof(g_repo_path))) {
      error_out("repo: there is no volume to hold the answer\r\n");
      return false;
    }
    copy_text(g_repo_name, sizeof(g_repo_name), where);
    g_repo_index = true;
    if (!take_radio(RadioJob::kRepository)) {
      g_repo_index = false;
      return false;
    }
    if (net::http_download(url, g_repo_path, kHttpMs) != luabind::NetRefuse::kOk) {
      drop_radio();
      g_repo_index = false;
      error_out("repo: the radio did not take it\r\n");
      return false;
    }
    return true;
  }
  const char* repo = (count > 0) ? words[0] : "lunokjod/lunokOS";
  const char* dir = (count > 1) ? words[1] : "apps";
  // The two are what goes into a URL, so a space or a `?` is not a name of either: it is refused here, before
  // an address nobody meant is asked (docs/30).
  char url[192];
  const int written = snprintf(url, sizeof(url), "https://api.github.com/repos/%s/contents/%s", repo, dir);
  if (written <= 0 || static_cast<size_t>(written) >= sizeof(url) ||
      strpbrk(url + 8, " \"") != nullptr) {
    error_out("repo: that is not a repository and a directory\r\n");
    return false;
  }
  if (!page_place(url, g_repo_path, sizeof(g_repo_path))) {
    error_out("repo: there is no volume to hold the answer\r\n");
    return false;
  }
  // The two words are copied and the pair is cut if it would not fit: the line above is the one that says
  // what is being asked, and a name cut is better than a buffer written past its end (docs/75).
  const int named = snprintf(g_repo_name, sizeof(g_repo_name), "%s/%s", repo, dir);
  if (named <= 0) g_repo_name[0] = '\0';
  if (!take_radio(RadioJob::kRepository)) return false;
  const luabind::NetRefuse refused = net::http_download(url, g_repo_path, kHttpMs);
  if (refused != luabind::NetRefuse::kOk) {
    drop_radio();
    if (refused == luabind::NetRefuse::kTooBig) {
      error_out("repo: that address is longer than the ");
      out_num(net::http_url_cap());
      error_out(" bytes the system carries\r\n");
    } else if (refused == luabind::NetRefuse::kNoVolume) {
      error_out("repo: that is not a place this board can write\r\n");
    } else {
      error_out("repo: the radio did not take it\r\n");
    }
    return false;
  }
  return true;
}

// power: what this board can do about energy, with the numbers and not with
// adjectives (docs/30, docs/90).
// **`alarm`: the queue of alarms, the nearest one at the front** (0.189.149, the owner: *«I want the system to show the list
// of alarms it has and which one is the nearest when an alarm is added or removed»*). The name was in the list of `help` and
// it had no body: a person who typed it got the usage of nothing. The words of each line are the library's
// (`alarms::describe`), which is the same formatter the log uses, and what this command adds is **where the wake-up is**,
// which is half of the question the log answers when it arms (docs/30, docs/60).
bool command_alarm(const char* argument) {
  char words[2][kWordCap];
  size_t count = 0;
  if (!read_words(argument, words, 2, count)) return false;
  if (count > 0 && strcmp(words[0], "list") != 0) {
    usage_out("usage: alarm [list]\r\n");
    return false;
  }
  hal::IClock* clock = platform().clock();
  const uint32_t total = alarms::count();
  out("alarms: ");
  out_num(total);
  out(" of ");
  out_num(alarms::max());
  out("\r\n");
  if (total == 0) {
    out("  the queue is empty\r\n");
  } else {
    const int64_t mono_now = (clock != nullptr) ? clock->monotonic_ms() : pal::system().millis();
    const int64_t epoch_now = (clock != nullptr) ? clock->epoch_ms() : 0;
    for (uint32_t i = 0; i < total; ++i) {
      char line[160];
      if (alarms::describe(i, mono_now, epoch_now, cfg::offset_minutes(), line, sizeof(line)) == 0) continue;
      out("  ");
      out(line);
      out("\r\n");
    }
  }
  // **Where the wake-up is, which is what the queue cannot say by itself**: the queue knows which alarm is the next one and does not
  // know on which chip it has been left, because that belongs to the board's clock (docs/50, docs/60).
  if (clock == nullptr) {
    out("wake: this board has no clock to arm\r\n");
    return true;
  }
  out("wake: ");
  if (!clock->can_wake()) {
    out("the turn of the loop (this board cannot wake itself)\r\n");
    return true;
  }
  const char* keeper = clock->wake_keeper();
  if (strcmp(keeper, "chip") == 0) {
    out("the clock chip\r\n");
  } else if (strcmp(keeper, "timer") == 0) {
    out("the RTC timer of the SoC\r\n");
  } else {
    out("nothing armed\r\n");
  }
  return true;
}

bool command_power(const char* argument) {
  char words[2][kWordCap];
  size_t count = 0;
  if (!read_words(argument, words, 2, count)) return false;

  // power cpu [mhz]: the speed of the processor, read or moved. It is part of the
  // same decision as the sleep, and the steps are the board's (docs/50).
  if (count > 0 && strcmp(words[0], "cpu") == 0) {
    if (count == 1) {
      out("cpu: ");
      out_num(power::cpu_mhz());
      out(" MHz\r\n");
      return true;
    }
    if (count != 2) {
      usage_out("usage: power cpu [mhz]\r\n");
      return false;
    }
    const int32_t asked = static_cast<int32_t>(strtoll(words[1], nullptr, 10));
    if (asked <= 0) {
      usage_out("usage: power cpu [mhz]\r\n");
      return false;
    }
    if (!power::set_cpu_mhz(static_cast<uint32_t>(asked))) {
      // The number is said back: a speed that is not one of the board's steps is
      // refused and not rounded, and the person has to know which ones there are.
      // **And on a board that does not scale there is only one** (0.190.227).
      out("cpu: this board does not run at ");
      out_int(asked);
      if (power::scales_the_clock()) {
        out(" MHz (80, 160 or 240)\r\n");
      } else {
        out(" MHz: it does not scale its clock and runs at 240 always\r\n");
      }
      return false;
    }
    out("cpu: ");
    out_num(power::cpu_mhz());
    out(" MHz\r\n");
    return true;
  }

  // **`power auto [on|off]`**: the automatic policy of the speed (0.189.94). `power cpu <mhz>` stops it and leaves it
  // stopped; this one turns it back on and the board sets itself to the step the load says on the same line (docs/50, docs/60).
  if (count > 0 && strcmp(words[0], "auto") == 0) {
    if (count == 1) {
      out("cpu: the automatic scaling is ");
      out(power::cpu_auto() ? "on" : "off");
      out("\r\n");
      // **And on a board that does not scale there is nothing to start** (0.190.227): the clock is always at the top, and that has to be said when it
      // is asked and not when it is pressed (docs/50, docs/60).
      if (!power::scales_the_clock()) {
        out("cpu: this board does not scale its clock; it runs at ");
        out_num(power::cpu_mhz());
        out(" MHz always\r\n");
      }
      return true;
    }
    if (count != 2 || (strcmp(words[1], "on") != 0 && strcmp(words[1], "off") != 0)) {
      usage_out("usage: power auto [on|off]\r\n");
      return false;
    }
    const bool on = strcmp(words[1], "on") == 0;
    power::set_cpu_auto(on);
    if (!power::scales_the_clock()) {
      // **The switch changes nothing here, and what is said is the board's truth** (0.190.227): not that what was asked for has been turned off,
      // but that this chip has no scale (docs/50, docs/60).
      out("cpu: this board does not scale its clock; it runs at ");
      out_num(power::cpu_mhz());
      out(" MHz always\r\n");
      return true;
    }
    out("cpu: the automatic scaling is ");
    out(on ? "on" : "off");
    out(", ");
    out_num(power::cpu_mhz());
    out(" MHz\r\n");
    return true;
  }

  // **`power nap [ms]`**: a nap and what has come back from it (0.190.71). It is the instrument that says whether this board can really sleep: a
  // one-second light sleep is asked for, the glass is touched or a key is pressed, and the log says which door opened and how many milliseconds
  // it lasted —or that the chip did not take it— (docs/50, docs/95).
  // **`power last`**: **what the last sleep did** (0.190.151, the owner: *«put everything it needs in this test, I do not want to do any more»*).
  // A deep sleep is a reset and the console does not wait for it: this is the one question that answers the whole thing after the cable is
  // back —which doors were armed, which were already open, and the raw level of the three lines (docs/50, docs/60, docs/95).
  if (count > 0 && strcmp(words[0], "last") == 0) {
    power::say_the_last_sleep();
    return true;
  }
  if (count > 0 && strcmp(words[0], "nap") == 0) {
    int32_t ms = 1000;
    if (count == 2) {
      const int32_t asked = static_cast<int32_t>(strtoll(words[1], nullptr, 10));
      if (asked > 0) ms = asked;
    }
    if (!power::can_nap()) {
      out("nap: this board does not take a light sleep\r\n");
      return false;
    }
    const bool slept = power::nap_now(ms);
    out("nap: ");
    out(slept ? "slept " : "did not sleep ");
    out_num(static_cast<uint32_t>(slept ? ms : 0));
    out(" ms");
    if (!slept) out(" (the chip refused it, or there was no door to come back from)");
    out("\r\n");
    return slept;
  }

  if (count > 0 && strcmp(words[0], "last") == 0) {
    if (count != 1) {
      usage_out("usage: power last\r\n");
      return false;
    }
    // The number of the last sleep, kept where it can be read after a deep sleep has
    // taken the console line with the restart (docs/60).
    char report[48];
    if (!power::last_wake_report(report, sizeof(report))) {
      out("no sleep has been measured yet\r\n");
      return true;
    }
    out("last wake: ");
    out(report);
    newline();
    return true;
  }

  if (count > 0 && strcmp(words[0], "idle") == 0) {
    if (count > 2) {
      usage_out("usage: power idle [on|off]\r\n");
      return false;
    }
    if (count == 2) {
      if (strcmp(words[1], "off") == 0) {
        power::set_idle_sleep_allowed(false);
      } else if (strcmp(words[1], "on") == 0) {
        power::set_idle_sleep_allowed(true);
      } else {
        usage_out("usage: power idle [on|off]\r\n");
        return false;
      }
    }
    out("idle sleep: ");
    out(power::idle_sleep_allowed() ? "on" : "off");
    out(" (only with an alarm pending and a board that keeps the hour in a chip)\r\n");
    // **And the stillness, which is the real number** (0.190.77): the switch says whether the policy may sleep and this says whether it
    // is about to: how many seconds nobody has touched the board, how many the policy wants and who the last hand was. It is the line that
    // turns «it does not fall asleep» into a subject, and what the owner had to ask on 20/11 with two thousand six hundred naps on the
    // log and no deep sleep at all (docs/30, docs/60).
    char report[128];
    if (power::idle_report(report, sizeof(report))) {
      out(report);
      out("\r\n");
    }
    return true;
  }

  if (count != 0) {
    usage_out("usage: power | power cpu [mhz] | power idle [on|off] | power last\r\n");
    return false;
  }
  // **`power` on its own also says the stillness** (0.190.77): the first thing a person asks when the board does not go to sleep is how
  // long it has been quiet, and the answer has to be one word away (docs/30, docs/60).
  {
    char report[128];
    if (power::idle_report(report, sizeof(report))) {
      out(report);
      newline();
    }
  }
  out("sleep: ");
  const bool light = power::can_sleep(hal::SleepMode::kLight);
  const bool deep = power::can_sleep(hal::SleepMode::kDeep);
  if (light) out("light");
  if (deep) out((light ? " deep" : "deep"));
  if (!light && !deep) out("none");
  newline();
  out("wake from: ");
  out(power::wakes());
  newline();

  int mv = 0;
  int pct = 0;
  bool charging = false;
  if (power::battery(mv, pct, charging)) {
    out("battery: ");
    out_int(mv);
    out(" mV (");
    out_int(pct);
    out(charging ? " %, charging)" : " %)");
    // **And the three answers a «38 %» does not give** (0.192.16, the owner: *«why if the batt is at 38% is it not charging?»*): the cell is the one of the
    // gauge, the **cable** is the charger's (`VBUS_STAT` since 1.0.3), the **charge state** is another field of the same register (`CHRG_STAT`: `done` means
    // that the cell is full for it) and the **full** is the counter's (`FC` of its `BatteryStatus`). With the four things on one line, a 38 %
    // with 4159 mV stops being a mystery: it is seen which of the four disagrees (docs/30, docs/50).
    hal::IPower* gauge = platform().power();
    if (gauge != nullptr && gauge->on_a_cable()) out(", on a cable");
    hal::IPower::ChargerDetail charger;
    if (power::charger_detail(charger) && charger.charge[0] != '\0') {
      out(", the charger says ");
      out(charger.charge);
    }
    hal::IPower::BatteryDetail detail;
    if (power::battery_detail(detail)) {
      out(detail.declared_full ? ", the gauge calls the cell full" : ", the gauge does not call the cell full");
    }
    newline();
  } else {
    // Not zero volts: "cannot tell", which is what this board means (docs/75).
    out("battery: no gauge on this board\r\n");
  }
  out("keep awake: ");
  out(power::keeping_awake() ? "yes" : "no");
  newline();
  // The policy that puts the board down on its own, and whether a person has turned it
  // off (docs/60).
  out("idle sleep: ");
  out(power::idle_sleep_allowed() ? "on" : "off");
  newline();
  out("cpu: ");
  out_num(power::cpu_mhz());
  out(" MHz\r\n");
  return true;
}

// sleep [light|deep] <ms> | at <epoch>: the person asks the board to stop, and
// writes down the hour it has to come back at. It is the command the energy
// numbers are measured with (docs/90).
bool command_sleep(const char* argument) {
  char words[3][kWordCap];
  size_t count = 0;
  if (!read_words(argument, words, 3, count)) return false;

  hal::SleepMode mode = hal::SleepMode::kLight;
  size_t first = 0;
  if (count > 0 && strcmp(words[0], "light") == 0) {
    mode = hal::SleepMode::kLight;
    first = 1;
  } else if (count > 0 && strcmp(words[0], "deep") == 0) {
    mode = hal::SleepMode::kDeep;
    first = 1;
  }
  if (count <= first) {
    usage_out("usage: sleep [light|deep] <ms> | at <epoch seconds>\r\n");
    return false;
  }
  // **A board that does not sleep says so here and not after having tried it** (0.200.75, the owner: *«the m5-atom models (all of them) have no sleep
  // neither light nor deep enabled … The system and the cfg settings must be in agreement with the lack of sleep of the esp32»*): the two depths are
  // the chip's and the board says whether it uses them, that is, the answer is its own and not a failure of a path that does not exist
  // (docs/30, docs/50, docs/60).
  if (!power::can_sleep(mode)) {
    const bool the_other = power::can_sleep((mode == hal::SleepMode::kDeep) ? hal::SleepMode::kLight
                                                                           : hal::SleepMode::kDeep);
    out("sleep: this board has no ");
    out((mode == hal::SleepMode::kDeep) ? "deep sleep" : "light sleep");
    out(the_other ? "; the other one is there, and it is asked for by its own word\r\n"
                  : ": it does not sleep at all\r\n");
    return false;
  }

  hal::IClock* clock = platform().clock();
  const int64_t now = (clock != nullptr) ? clock->epoch_ms() : 0;
  if (now <= 0) {
    // Without an hour there is no hour to come back at, and a board that sleeps
    // without one is a board that waits for a finger (docs/60).
    out("sleep: the board does not know the hour; set it first (`ntp`)\r\n");
    return false;
  }

  int64_t at = 0;
  if (count == first + 2 && strcmp(words[first], "at") == 0) {
    at = strtoll(words[first + 1], nullptr, 10) * 1000;
  } else if (count == first + 1) {
    const int64_t ms = strtoll(words[first], nullptr, 10);
    if (ms <= 0) {
      out("sleep: the time to sleep is a positive number of ms\r\n");
      return false;
    }
    at = now + ms;
  } else {
    usage_out("usage: sleep [light|deep] <ms> | at <epoch seconds>\r\n");
    return false;
  }
  if (at <= now) {
    out("sleep: that hour is already past\r\n");
    return false;
  }

  out("sleep: ");
  out((mode == hal::SleepMode::kDeep) ? "deep" : "light");
  out(" until ");
  out_int(static_cast<int32_t>(at / 1000));
  newline();
  if (!power::sleep(mode, at)) {
    out("sleep: the board did not sleep\r\n");
    return false;
  }
  // Only a light sleep comes back here: a deep one restarts the board and whoever
  // reports the wake is the boot (docs/90). This band says which one it is.
  out((mode == hal::SleepMode::kDeep) ? "sleep: the board did not restart (this band does not)\r\n"
                                     : "sleep: awake\r\n");
  return true;
}

// Six hex digits, the way a colour is written everywhere: 0 is black, 0xffffff is
// white and the middle is what matters here.
bool parse_colour(const char* text, uint8_t& r, uint8_t& g, uint8_t& b) {
  if (text == nullptr || strlen(text) != 6) return false;
  uint32_t value = 0;
  for (const char* p = text; *p != '\0'; ++p) {
    uint8_t digit = 0;
    if (*p >= '0' && *p <= '9') {
      digit = static_cast<uint8_t>(*p - '0');
    } else if (*p >= 'a' && *p <= 'f') {
      digit = static_cast<uint8_t>(*p - 'a' + 10);
    } else if (*p >= 'A' && *p <= 'F') {
      digit = static_cast<uint8_t>(*p - 'A' + 10);
    } else {
      return false;
    }
    value = (value << 4) | digit;
  }
  r = static_cast<uint8_t>((value >> 16) & 0xFF);
  g = static_cast<uint8_t>((value >> 8) & 0xFF);
  b = static_cast<uint8_t>(value & 0xFF);
  return true;
}

void print_colour(uint8_t r, uint8_t g, uint8_t b) {
  const char kDigits[] = "0123456789abcdef";
  char text[7];
  text[0] = kDigits[(r >> 4) & 0xF];
  text[1] = kDigits[r & 0xF];
  text[2] = kDigits[(g >> 4) & 0xF];
  text[3] = kDigits[g & 0xF];
  text[4] = kDigits[(b >> 4) & 0xF];
  text[5] = kDigits[b & 0xF];
  text[6] = '\0';
  out(text);
}

// led [rrggbb|off]: the light of the board, by hand. It is the colour an app takes,
// so `led off` gives it back to the system and the shell says which one is showing
// (docs/30, docs/50).
// **`gps [on|off]`** (0.192.63, the owner: *«Create a /gps [on|off] command»*): the receiver of the sky as a person's command —it is on
// or off, what it sees, and what the clock has believed—, and the same as the app's page does when a button is pressed (docs/30, docs/50).
//
// **There is no «gps fix» and no «gps status»**: with no word the command already says what there is —the module, whether it is on,
// the position or the reason there is none, the sky and the last time the clock was set—, and a second word to say the same with
// another name would be a command a person has to remember for no reason (docs/30).
bool command_gps(const char* argument) {
  char words[1][kWordCap];
  size_t count = 0;
  if (!read_words(argument, words, 1, count)) return false;
  if (count > 0 && strcmp(words[0], "on") == 0) {
    if (!gps::available()) {
      out("gps: this board does not look at the sky\r\n");
      return false;
    }
    if (!gps::turn_on()) {
      error_out("gps: the receiver does not answer: ");
      out(gps::last_error());
      newline();
      return false;
    }
    out("gps: the receiver is on, and the clock is set from it while the switch is on\r\n");
    return true;
  }
  if (count > 0 && strcmp(words[0], "off") == 0) {
    if (!gps::available()) {
      out("gps: this board does not look at the sky\r\n");
      return false;
    }
    const bool was = gps::turn_off();
    out(was ? "gps: the receiver is off, and it draws nothing from the rail\r\n" : "gps: the receiver was already off\r\n");
    return true;
  }
  if (count > 0) {
    usage_out("usage: gps [on|off]\r\n");
    return false;
  }
  if (!gps::available()) {
    out("gps: this board does not look at the sky\r\n");
    return false;
  }

  hal::GpsCaps caps;
  gps::caps(caps);
  out("gps: ");
  out(caps.chip);
  out(", ");
  out(caps.powered ? "on" : "off");
  out(", ");
  out_num(caps.baud);
  out(" bauds\r\n");

  hal::GpsFix info;
  const bool has = gps::fix(info);
  char line[224];
  if (!has) {
    // **The difference that matters**, said with both faces: the receiver talks and has no position yet, or the cable is dead (docs/30).
    if (info.sentences == 0) {
      out("  no sentences: the module has not said anything yet\r\n");
    } else {
      snprintf(line, sizeof(line), "  no position yet: %u sentence(s), %u of them bad, %u satellite(s) in view",
               static_cast<unsigned>(info.sentences), static_cast<unsigned>(info.bad_sentences),
               static_cast<unsigned>(info.satellites_seen));
      out(line);
      newline();
    }
  } else {
    // **The degrees with seven decimals and the side of the world with one letter**: 10⁻⁷ of a degree is one centimetre on the ground, that is,
    // all the decimals the receiver gives are seen (docs/30, docs/50).
    snprintf(line, sizeof(line), "  %0.7f %c, %0.7f %c", static_cast<double>(info.lat_e7) / 10000000.0, (info.lat_e7 < 0) ? 'S' : 'N',
             static_cast<double>(info.lon_e7) / 10000000.0, (info.lon_e7 < 0) ? 'W' : 'E');
    out(line);
    newline();
    snprintf(line, sizeof(line), "  %0.2f m over the sea (geoid %0.2f m), %0.2f m/s at %0.1f deg, %u of %u satellite(s), hdop %0.1f",
             static_cast<double>(info.altitude_cm) / 100.0, static_cast<double>(info.geoid_cm) / 100.0,
             static_cast<double>(info.speed_cm_s) / 100.0, static_cast<double>(info.course_deg10) / 10.0,
             static_cast<unsigned>(info.satellites_used), static_cast<unsigned>(info.satellites_seen),
             static_cast<double>(info.hdop_x10) / 10.0);
    out(line);
    newline();
  }
  if (info.time.valid) {
    snprintf(line, sizeof(line), "  the sky says %04u-%02u-%02u %02u:%02u:%02u UTC", info.time.year, info.time.month, info.time.day,
             info.time.hour, info.time.minute, info.time.second);
    out(line);
    newline();
  }
  const int64_t synced = gps::last_sync_ms();
  if (synced >= 0) {
    snprintf(line, sizeof(line), "  the clock was set from it %lld s ago (%+lld ms)",
             static_cast<long long>(synced / 1000), static_cast<long long>(gps::last_shift_ms()));
    out(line);
    newline();
  } else if (cfg::gps_sync()) {
    out("  the clock will be set from it when there is a date\r\n");
  }
  out(cfg::gps_sync() ? "  Settings->Clock: the sky sets the clock and the hour of the person\r\n"
                      : "  Settings->Clock: the sky does not set the clock\r\n");
  return true;
}

bool command_led(const char* argument) {
  char words[1][kWordCap];
  size_t count = 0;
  if (!read_words(argument, words, 1, count)) return false;
  if (!led::available()) {
    out("led: this board has no light\r\n");
    return false;
  }
  if (count == 0) {
    uint8_t r = 0;
    uint8_t g = 0;
    uint8_t b = 0;
    led::current(r, g, b);
    out("led: ");
    out_num(led::count());
    // **And what this light is, said** (0.192.35): a board whose light is the panel's is not a board with a light that says things, and
    // the two are governed by different settings —the level of the glass against the colour an app asked for—. A line that said only
    // «one light» left the person without the one word that explains why the colour of an app goes nowhere (docs/30, docs/50).
    out(led::is_a_backlight() ? " backlight, showing " : " light, showing ");
    print_colour(r, g, b);
    out(led::has_colour() ? " (taken)\r\n" : " (the system's)\r\n");
    return true;
  }
  if (strcmp(words[0], "off") == 0) {
    led::clear_colour();
    out("led: the light is the system's again\r\n");
    return true;
  }
  uint8_t r = 0;
  uint8_t g = 0;
  uint8_t b = 0;
  if (!parse_colour(words[0], r, g, b)) {
    usage_out("usage: led [rrggbb|off]\r\n");
    return false;
  }
  // A person at the prompt outranks a machine: this stops whatever the system was saying and takes
  // the light, which is why it is not the call an app uses (docs/30).
  if (!led::take(r, g, b)) {
    out("led: this board has no light\r\n");
    return false;
  }
  out("led: ");
  print_colour(r, g, b);
  // The panel of the Matrix stops at the maker's number, and a message that only
  // said what was asked would be a lie about what is shining (docs/30, docs/50).
  const uint32_t ceiling = led::max_value();
  if (r > ceiling || g > ceiling || b > ceiling) {
    out(" (this board stops at ");
    out_num(ceiling);
    out(")");
  }
  newline();
  return true;
}

// **`mem check`, the health of both heaps** (0.193.1, the owner asking whether `heapguard` was needed): the walking of both heaps with
// `heap_caps_check_integrity` was inside the command of the guards, and it has nothing to do with that —a broken heap is looked at the same with canaries
// as without—, that is, now it lives in `mem`, next to `ram in use` and `largest block`. What it says is which of the two heaps is broken
// and not who broke it: for that there are the canaries, which are not on all boards (docs/30, docs/75, docs/95).
void print_mem_check() {
  title("the two heaps, walked");
  const bool whole = pal::debug_heap_check();
  char value[64];
  snprintf(value, sizeof(value), "%s", whole ? "both are whole" : "a heap is broken, see the log");
  row("heap integrity", value);
  if (!whole) {
    out("  ");
    out(kStyleQuiet);
    out("the walk is done with `heap_caps_check_integrity`; who wrote past a block is what the guards of the extra memory say, "
        "and those are a build of their own (docs/95)");
    out(kStyleOn);
    newline();
  }
  // **And what the heap has to give at this moment**, because a check without the numbers next to it does not say whether the hole is of
  // memory or of chunks (docs/75).
  const pal::HeapInfo heap = pal::system().heap();
  if (heap.valid) {
    human_bytes(heap.free_bytes, value, sizeof value);
    row("free heap", value);
    human_bytes(heap.largest_free_bytes, value, sizeof value);
    row("largest block", value);
  }
}

#if LUNOK_MEMORY_GUARDS
// **heapguard [bytes|off]**: the memory canaries, said at the prompt (0.190.101, the owner: *«better we do the tests you wanted to do with the
// canaries and all the rest»*). This is the tool of a build that fell inside the `tlsf` with a `StoreProhibited` and no name: the guards
// of the extra memory say **which block and how big** the moment it is given back, and the watchpoint says **who** wrote past it, with
// its own `PC` and stack (docs/75, docs/95).
//
// **And the command only exists where the canaries exist** (0.193.1): the guards left the board's build —the RAM is for the radios— and
// a command that could only answer "this build has no guards" is gone with them: not in `help`, not in the tabulador (docs/30).
bool command_heapguard(const char* argument) {
  char words[1][kWordCap];
  size_t count = 0;
  if (!read_words(argument, words, 1, count)) return false;
  if (count == 0) {
    out("heapguard: guards on, nothing broken yet or something was (see the log)\r\n");
    out("  heapguard <bytes>   watch the tail of the next block of that size\r\n");
    out("  heapguard off       forget the watch\r\n");
    out("  and `mem check`     walk both heaps and say where the hole is\r\n");
    return true;
  }
  if (strcmp(words[0], "off") == 0) {
    pal::debug_watch_off();
    out("heapguard: the watch is off\r\n");
    return true;
  }
  const long asked = strtol(words[0], nullptr, 10);
  if (asked <= 0) {
    usage_out("usage: heapguard [bytes|off]\r\n");
    return false;
  }
  pal::debug_watch_a_block_of(static_cast<size_t>(asked));
  out("heapguard: the next block of ");
  out_num(static_cast<uint32_t>(asked));
  out(" B will be watched\r\n");
  return true;
}
#endif  // LUNOK_MEMORY_GUARDS

// button: what the finger is doing right now, and the gesture the system keeps for
// itself. It is how a person sees the board feel the press before blaming the app
// (docs/50).
bool command_button(const char* argument) {
  char words[1][kWordCap];
  size_t count = 0;
  if (!read_words(argument, words, 1, count)) return false;
  if (count != 0) {
    usage_out("usage: button\r\n");
    return false;
  }
  if (!button::available()) {
    out("button: this board has no button\r\n");
    return false;
  }
  const uint32_t keys = button::count();
  out("keys: ");
  out_num(keys);
  newline();
  for (uint32_t key = 0; key < keys; ++key) {
    out("  ");
    out_num(key);
    button::Info where = {};
    if (button::info(key, where)) {
      out(": ");
      out(hal::face_name(where.face));
      out("/");
      out(hal::spot_name(where.spot));
      out(" ");
      out(hal::kind_name(where.kind));
      if (where.kind == hal::KeyKind::kCompound) {
        out(" group ");
        out_num(where.group);
      }
    }
    out(button::down(key) ? ", down (" : ", up");
    if (button::down(key)) {
      out_int(static_cast<int32_t>(button::held_ms(key)));
      out(" ms)");
    }
    newline();
  }
  out_num(button::taps_to_close());
  out(" taps in a row close the app\r\n");
  return true;
}

// provision [pop]: the access point, the QR and the Espressif app. The name and
// the password come from the phone (docs/50).
bool command_provision(const char* argument) {
  char words[2][kWordCap];
  size_t count = 0;
  if (!read_words(argument, words, 2, count)) return false;
  // Bluetooth is the transport the maker of the chip recommends, and the phone
  // does not have to leave its own network for it. The access point is still
  // here with a word, because it needs no Bluetooth at all (docs/50).
  hal::ProvTransport transport = hal::ProvTransport::kBle;
  size_t first = 0;
  if (count > 0 && strcmp(words[0], "softap") == 0) {
    transport = hal::ProvTransport::kSoftAp;
    first = 1;
  } else if (count > 0 && strcmp(words[0], "ble") == 0) {
    first = 1;
  }
  const char* pop = (count > first) ? words[first] : nullptr;
  if (!take_radio(RadioJob::kProvision)) return false;
  if (!net::provision(pop, nullptr, transport, kProvisionMs)) {
    drop_radio();
    error_out("provision: the board did not start it\r\n");
    return false;
  }
  return true;
}

// The two ways out of the interpreter share one goodbye: the light it took, the VM and the prompt state
// all go together (docs/30). `exit` calls it from `lua_line`, and Ctrl+D calls it from `feed`.
bool leave_lua() {
  led::clear_colour();
  led::set_state(led::State::kOff);
  luabind::stop();
  // **And the store, written when the Lua session closes** (0.190.116): `cfg.sort(true)` from a session is the same as the row of a page,
  // that is, closing the session is the same moment of writing it to the flash (docs/30, docs/70).
  if (hal::IKeyValue* store = platform().nvs()) store->commit();
  g_lua = false;
  out("lua: session closed\r\n");
  return true;
}

// **The session of the console closes, and what that means is the console's business** (0.158.0, asked for by the
// owner). A **virtual terminal** —the console of the emulator, a program on a PC that somebody started— is a session
// somebody opened and can hang up, so `exit`, `logout` and Ctrl+D **end it for real**: the line is written and the
// run stops, the same way `poweroff` stops it on the emulator. **A serial port cannot be hung up** —nobody is on the
// other side to close the wire and it is the only way into a board with no glass— so the session is not closed: the
// board says so, stops taking lines, and **the Enter of a terminal opens a new one**, which is what a getty does
// (docs/30, docs/50, docs/85).
//
// **The session of the console and the session of an app are two doors of the same shell** (0.159.0), which is why
// **Where the terminal's history lives** (0.190.236): the person's preferred disk, and not another one. `/data` is the door that already follows it
// (0.190.8), but `linenoise` writes with `fopen` and what `fopen` understands is the IDF's VFS path —`/littlefs` and `/sd`, the two disks
// that are mounted there—, that is, here the door is translated into the path: `/<unitat>/data/history.txt`. With a card the file is born on the
// card and the flash is not written; without a card, to the flash, which is the only one there is (docs/30, docs/50, docs/70).
bool history_path(char* out, size_t cap) {
  const char* unit = cfg::unit();
  if (unit == nullptr || unit[0] == '\0' || out == nullptr || cap < 24) return false;
  snprintf(out, cap, "/%s/data/history.txt", unit);
  return true;
}

// this is `close_console_session` and the other one is `close_session` of `kernel/shell.h`.
bool close_console_session() {
  // **And what has been written is saved before closing** (0.190.236): a session that leaves does not take the commands the person has written; it is
  // done here and not on every line, because a disk write per key pressed is not a price a board has to pay (docs/30, docs/70).
  keep_the_history();
  g_editor.reset();
  // **And the follow does not outlive the session** (0.190.185): a mirror left open is a wire that starts getting the log again after the
  // logout, which is the very thing this console stopped doing. The mirror goes back to what the console is, not to zero.
  g_log_follow = false;
  log_echo(!a_wire_console());
  // **And the farewell leaves the screen as `clear` leaves it** (0.190.188, the owner: *«just like with "clear" you pass some lines (pass
  // more!) do the same with logout/exit»*): the paper goes up before the message, that is, the last thing a person reads is that the
  // session has closed and how to come back, and not what was underneath. It happens the same on both consoles —the cable one and the one that hangs—
  // because both understand line breaks (docs/30, docs/85).
  wipe_the_paper();
  pal::IConsole* console = pal::system().console();
  if (console != nullptr && console->virtual_terminal()) {
    // **The console session ends and the caches are saved before** (0.189.11): the run goes away with the program, and a
    // cache that was in the memory and not on the card would go with it. The lines of what is parked are the ones of
    // `park_all`, one per block, with the app, the key, the bytes and the path (docs/30, docs/75).
    session::park_all("the session of the console was closed");
    out("logout: the session is closed\r\n");
    console->flush();  // the line has to be out before the run stops, or it is a word cut in half
    shutdown();        // on the emulator it is the program that ends, which is the session going away
    return true;
  }

  g_session_open = false;
  out("logout: the session is closed; press Enter to open a new one\r\n");
  // **And the terminal is left without a prompt** (0.190.222): a closed session that still shows `lunok> ` is a prompt asking for something
  // that cannot be done. What it asks for is an Enter, and that is what the message above says (docs/30).
  if (console != nullptr) {
    if (console->has_a_line_editor()) console->set_the_prompt("");
    console->flush();
  }
  // **And the lock is released here** (0.190.184): the closed session is what allows the chip to nap again, and the wake-up by the
  // console takes it back when a person presses Enter (docs/60).
  sync_the_wire_lock();
  return true;
}

// **Where the words of a detached app go** (0.160.0): `run calculator &` gives the console back to the shell, so the
// app's `print` cannot land on the same wire —two writers on one prompt is the mess `&` exists to avoid— and it goes
// to the log of the system instead, one line each and cut to what a line of the log holds. The app is not silent and
// the prompt is not a mess (docs/30, docs/50).
void console_away(const char* text, size_t len) {
  char line[128];
  const size_t room = sizeof(line) - 1;
  size_t used = (len < room) ? len : room;
  while (used > 0 && (text[used - 1] == '\n' || text[used - 1] == '\r')) --used;
  if (used == 0) return;
  memcpy(line, text, used);
  line[used] = '\0';
  log_printf(pal::kLogInfo, "APP", "%s", line);
}

}  // namespace

// **And the two history doors, outside the anonymous namespace** (0.190.236): `kernel/shell.h` declares them and the kernel calls them, and a function inside
// the anonymous namespace has internal linkage and what remains is an `undefined reference` at link time — which is exactly what happened when this
// house wrote such a function inside an anonymous block for the first time (docs/30).
void load_the_history() {
  pal::IConsole* console = serial::console();
  char path[48];
  if (console == nullptr || !history_path(path, sizeof path)) return;
  if (console->load_the_history(path)) log_printf(pal::kLogInfo, "CONSOLE", "the history of the session came back from %s", path);
}

void keep_the_history() {
  pal::IConsole* console = serial::console();
  char path[48];
  if (console == nullptr || !history_path(path, sizeof path)) return;
  (void)console->save_the_history(path);
}

// **The colour of the prompt** (0.190.222, the owner: *«Being able to move the cursor, do effects, and colours give a lot of life»*): the cable terminal
// understands escape codes and is what puts the prompt on the screen, that is, the shell's word goes there with its colour —the cyan
// of what this house uses for what is the system's— and the rest of the port continues to be plain text (docs/30, docs/50).
// **And with the 256-colour palette, which is what a real terminal has** (0.190.229, the owner: *«I want a 256-colour ANSI monitor terminal and
// that it is visible inside the fucking vscode»*): `38;5;N` is colour N of the 256 table —not the usual eight— and 51 is the light cyan, 220
// the amber and 45 the clock's cyan. **A single form for all the colours of this house**: the prompt, the log and whatever comes
// next come out of the same table (docs/30, docs/50, docs/85).
//
// Each one is `ESC [ 38 ; 5 ; N m` … `ESC [ 0 m` and that is it: the filter (`ansi off`) takes them out whole, and the visible width of the prompt is measured
// by the terminal when it answers (`ESC[6n`), that is, the codes do not count as characters and do not misplace the cursor (docs/30).
const char* const kTerminalPrompt = "\033[38;5;51mlunok>\033[0m ";
const char* const kTerminalLuaPrompt = "\033[38;5;220mlua>\033[0m ";

void prompt() {
  // **A closed session does not ask**: the prompt is what says the console is listening, and every caller keeps
  // asking for it —the end of an app, a new line, a command— because it is one place and not ten (docs/30).
  if (!g_session_open) return;
  // **And a session of an app is a pipe and not a terminal**: no prompt and no echo, so what the app reads is what
  // the command printed and nothing else (docs/30).
  if (g_sink != 0) return;
  g_esc = 0;
  g_escape = Escape::kNone;
  // **The prompt's word is said by the terminal, not by the path** (0.190.222, and they are two questions since 0.190.223): **the colour** depends on
  // the other end understanding the codes (`speaks_ansi`) and **who writes it** depends on there being a line editor (`has_a_line_editor`). With the cable
  // they usually come together and not always: a USB driver that does not start leaves the terminal without an editor and with the codes, and then the prompt
  // has to be written by this house —with the colour anyway, because that is why the terminal understands them—. And a monitor that is not a terminal does not speak it,
  // that is, the prompt arrives there with letters and nothing more (docs/30, docs/50, docs/85).
  // **And the colour is decided by the switch and nothing more** (0.190.226, and since 0.190.231 without asking anything else): the prompt's word carries the
  // codes whenever `g_ansi` is on, and who draws it is the editor if there is one and this house if there is not. **They are two questions and they are not
  // separated by taste**: the editor needs the terminal to answer (it measures the width and the prompt), the colour only needs the terminal
  // paints what arrives — and the one inside VS Code paints and does not answer (docs/30, docs/50, docs/85).
  pal::IConsole* console = serial::console();
  const bool terminal = console != nullptr && console->has_a_line_editor();
  const char* const word = g_lua ? (g_ansi ? kTerminalLuaPrompt : "lua> ") : (g_ansi ? kTerminalPrompt : "lunok> ");
  set_prompt_text(word, !terminal);
}

bool app_running() { return g_app_alive; }

// **Half of the page of the repository chain** (0.200.9): `admin.install(id)` comes here and is the same chain as `repo
// install`, with a page waiting for it in a promise instead of a prompt that prints it (docs/30, docs/41). It is outside the
// anonymous namespace because the kernel asks for it from an administrator's table and not from this file.
bool install_from_the_repository(const char* id, char* why, size_t cap) {
  return start_an_install(id, "lunokjod/lunokOS", true, why, cap);
}

// **And if the one in front belongs to the background** (0.190.278): the parking of a session writes this down with the name of the app, so a board
// that wakes with an app in front comes back with the console where the person left it —the app on the wire, or the prompt— (docs/30, docs/90).
bool app_detached() { return g_app_detached; }

// **The picture of the moment goes up before the board goes**: a restart is a moment a person sees, and the glass it
// leaves is the one the boot paints over (docs/50). A board without the picture is a board that restarts all the same.
// **And it goes up whole** (0.165.1): a restart cut in the middle of the `gc16` of the picture leaves the page of before
// on the glass, which is exactly what a person saw — the picture opened too late and was never seen—. The line is
// written first and the ink is waited on after it, so the wire and the glass say the same thing.
#if LUNOK_GLASS
// **The sign in the middle of the glass** (0.200.70): a box of paper with a frame and one line of ink, painted **over** what is on the glass and
// without washing anything —the page of the person has to be under it when the board comes back, and the sign is what tells a hand that
// the wait is the system's—. The panel only sends the rectangle that changed (`ISurface::flush` is the damaged box), so what
// is paid for is the sign and not the sheet. False on a board with no glass or with the glass asleep, which is the whole of the answer for the
// boards that answer false (docs/30, docs/50).
bool say_in_the_middle(const char* text) {
  hal::ISurface* surface = display::surface();
  if (surface == nullptr || text == nullptr || text[0] == '\0' || display::the_glass_is_asleep()) return false;
  const uint8_t scale = 3;
  const font::Face& face = font::system_face();
  const uint16_t pad = 18;
  const uint16_t box_w = static_cast<uint16_t>(font::width(face, text, scale) + 2 * pad);
  const uint16_t box_h = static_cast<uint16_t>(face.height * scale + 2 * pad);
  const uint16_t width = surface->width();
  const uint16_t height = surface->height();
  if (box_w + 8 >= width || box_h + 8 >= height) return false;
  const uint16_t x = static_cast<uint16_t>((width - box_w) / 2);
  const uint16_t y = static_cast<uint16_t>((height - box_h) / 2);
  surface->fill_rect(x, y, box_w, box_h, 15);
  surface->fill_rect(x, y, box_w, 2, 0);
  surface->fill_rect(x, static_cast<uint16_t>(y + box_h - 2), box_w, 2, 0);
  surface->fill_rect(x, y, 2, box_h, 0);
  surface->fill_rect(static_cast<uint16_t>(x + box_w - 2), y, 2, box_h, 0);
  font::draw(*surface, static_cast<uint16_t>(x + pad), static_cast<uint16_t>(y + pad), text, scale, 0);
  // **`gc16` and not `du`**: the box is ink under paper and a quick mode leaves it grey; and it is the box's own rectangle, because the
  // surface sends what changed (docs/50, docs/92).
  return surface->flush(hal::UpdateMode::kGc16);
}
#else
bool say_in_the_middle(const char* text) {
  (void)text;
  return false;
}
#endif

// **A restart that must not be noticed** (0.200.70, the owner: *«May the system restart without touching the screen at any moment... and may it not
// be noticed that it has restarted»*): a radio did not fit in the memory and the board has to start again with its heap empty. What makes this a
// different thing from `reboot` is everything it does **not** do: no splash, no wash, no goodbye, and the page and its `state` come back
// on the other side —which is why the session is written and the boot is told, with a word, that this is a silent one— (docs/30, docs/50).
bool reboot_silently(power::Radio which) {
  const char* name = (which == power::Radio::kBluetooth) ? "bluetooth" : "wifi";
  log_printf(pal::kLogInfo, "APPS", "the radio of %s did not fit in the memory: the board starts again with its heap empty", name);
  // **The sign, first and with the page still underneath**: it is the only thing a person sees of a restart that is not one (docs/30).
  const bool said = say_in_the_middle("Please wait");
  if (said) {
    log_printf(pal::kLogInfo, "UI", "the sign of the wait is on the glass: 'Please wait', and it stays until the page comes back");
  } else {
    log_printf(pal::kLogDebug, "UI", "the sign of the wait is not on the glass (no glass, or asleep)");
  }
  // **The page and its state, on the disk** (0.189.11): the same two calls the way down makes, so the app comes back where it was: the
  // session of the app in front, and every block of every app parked (docs/30, docs/75).
  power::remember_the_page();
  const session::Parked parked = session::park_all("the board restarts silently for the radio");
  log_printf(pal::kLogInfo, "MEMORY", "%u session block(s) written, %u already there",
             static_cast<unsigned>(parked.written), static_cast<unsigned>(parked.unchanged));
  power::settle_before_leaving("the board restarts silently");
  // **And the mark that the next boot reads**: that this is a silent one and which radio it owes a second chance (docs/50, docs/60).
  if (!power::mark_the_silent_restart(which)) {
    log_printf(pal::kLogWarn, "MEMORY",
               "the mark of the silent restart is not in the store: this boot will be an ordinary one and the pages start over");
  }
  out("restarting for the radio...\r\n");
  pal::system().reboot();
  return true;
}

bool reboot(const char* reason) {
  if (reason != nullptr && reason[0] != '\0') {
    log_printf(pal::kLogInfo, "APPS", "%s restarts the board: %s", luabind::app_id(), reason);
  }
  // **And a restart also closes the app first** (0.189.54): the same hole as the way off and the same reason —a restart swaps the
  // PSRAM for a boot and an app that was not closed never said goodbye—, and the picture of the restart is painted after it
  // so the glass ends on the picture (docs/30, docs/40, docs/75).
  if (g_app_alive) close_app();
  splash::show(splash::kReboot);
  out("restarting...\r\n");
  splash::wait();
  // **And the caches, on the disk before the PSRAM goes away** (0.189.11): a restart is the same loss of memory as a power
  // off, and the picture is already on the glass, so the card is written while a person looks at it. One line per block
  // with the app, the key, the bytes and the path of the file (docs/30, docs/75).
  session::park_all("the board is restarting");
  // **And the same as on the way off** (0.189.18): the file that is really on the disk, the console, the volumes, the store
  // and the rest of the card —a restart also cuts the boards of the volumes for a moment, and a card that is written and
  // then restarted without its pause is a card that loses the folder it was writing— (docs/70, docs/75).
  const session::Checked parked = session::check_parked();
  log_printf(parked.ok == parked.files ? pal::kLogInfo : pal::kLogWarn, "MEMORY", "%u of %u session file(s) are on the disk",
             static_cast<unsigned>(parked.ok), static_cast<unsigned>(parked.files));
  power::settle_before_leaving("the board is restarting");
  pal::system().reboot();
  return true;
}

bool native_running() { return g_job != RadioJob::kNone || g_install_pending; }

const char* app_id() { return g_app_alive ? luabind::app_id() : ""; }

bool ask_run(const char* id, bool back, const char* flags, const char* path, char* why, size_t why_cap) {
  if (id == nullptr || id[0] == '\0') {
    snprintf(why, why_cap, "%s", "an app with no name");
    return false;
  }
  if (strlen(id) >= sizeof(g_run_wanted)) {
    snprintf(why, why_cap, "%s", "a name longer than an app of this system has");
    return false;
  }
  if (!g_app_alive) {
    snprintf(why, why_cap, "%s", "no app is in front to ask for another one");
    return false;
  }
  if (g_run_wanted[0] != '\0') {
    snprintf(why, why_cap, "%s", "an app was asked for already in this turn");
    return false;
  }
  if (flags != nullptr && strlen(flags) >= sizeof(g_run_flags)) {
    snprintf(why, why_cap, "%s", "switches longer than an app of this system takes");
    return false;
  }
  // **The file travels with the wish** (0.190.257): a path that does not fit is refused here and said, because a cut path
  // would start the app on a file nobody asked for —the lesson of the book with spaces in its name— (docs/30, docs/45).
  if (path != nullptr && strlen(path) >= sizeof(g_run_path)) {
    snprintf(why, why_cap, "%s", "a path longer than this system keeps while an app starts");
    return false;
  }
  snprintf(g_run_wanted, sizeof(g_run_wanted), "%s", id);
  g_run_wanted_back = back;
  snprintf(g_run_flags, sizeof(g_run_flags), "%s", (flags != nullptr) ? flags : "");
  snprintf(g_run_path, sizeof(g_run_path), "%s", (path != nullptr) ? path : "");
  return true;
}

// **The page the person comes back to** (0.153.0): the app that asked for the one that has just stopped being in front is
// started again. It is a function because there are two ways for an app to stop on its own —it ends, or three presses of
// a key ask it to— and a launcher that comes back in one of the two is a launcher that works half the time (docs/90).
bool start_the_one_that_asked() {
  if (g_run_back[0] == '\0') return false;
  char back_to[sizeof(g_run_back)];
  snprintf(back_to, sizeof(back_to), "%s", g_run_back);
  g_run_back[0] = '\0';
  // **And the page that comes back carries its card** (0.179.33): the launcher arrives with the card of its manifest, because
  // this is the moment it was drawn for —an app just ended and the person is going back to it— and not a boot the board has
  // already shown a picture for (docs/30, docs/40).
  AStart start;
  start.id = back_to;
  // **And the console, which was what was missing** (0.190.276, the owner: *«if I close the app from the drop-down panel and use the "Home" button all
  // is fine, but if I use "Close" or the pinch gesture to close the app, the shell loses control of the serial and the program's log is seen»*):
  // the return came attached whatever it was before, so the boot's launcher —which belongs to the background— came back holding the console and
  // the prompt stopped being able to see. Since 0.190.278 this function does not say it and the door does: `kOfThePageBefore` is the console of the
  // page that has just left, which is exactly the one this one had when it asked for the other (docs/30).
  return start_a_page(start);
}

bool app_run_wanted(char* out, size_t cap, bool& back, char* flags, size_t flags_cap, char* path,
                    size_t path_cap) {
  if (g_run_wanted[0] == '\0') return false;
  if (out != nullptr && cap > 0) snprintf(out, cap, "%s", g_run_wanted);
  if (flags != nullptr && flags_cap > 0) snprintf(flags, flags_cap, "%s", g_run_flags);
  if (path != nullptr && path_cap > 0) snprintf(path, path_cap, "%s", g_run_path);
  back = g_run_wanted_back;
  g_run_wanted[0] = '\0';
  g_run_flags[0] = '\0';
  g_run_path[0] = '\0';
  g_run_wanted_back = false;
  return true;
}

// **Going back one view, which is what every way out asks for first** (0.163.1): the app gives the page on top back
// and hears `on_back(depth)`, and the answer says whether there was one —true means the app is still in front and the
// caller does not close it—. **It is one function because «go back» has one meaning and three ways of asking for
// it**: the pinch from big to small, the three taps of the middle key, and the three taps on the glass (docs/30).
bool go_back_one_view() {
  if (apps::views() == 0) return false;
  const uint8_t left = apps::view_pop();
  if (!luabind::call_back(left)) {
    log_printf(pal::kLogWarn, "APPS", "%s went back to %u views and has no on_back", app_id(), left);
  }
  return true;
}

void close_app(bool say, bool the_page_comes_back) {
  if (!g_app_alive) return;
  // **And what the prompt's line says, which is what this parameter means** (0.189.175): a page that steps aside for an alarm window
  // is not gone, and the window's line is the one the log gets, so `say == false` is the alarm's road. **The line has been quiet since
  // 22/11** (the owner left it commented out chasing where `app closed` came from), and the parameter stays because the alarm's road
  // takes it and the day the line comes back it must come back with the same meaning (docs/30, docs/50).
  (void)say;
  // **And the serial port the app had goes back to the system** (0.189.20, the same rule as the light): a wire ceded to an app that
  // is not there any more is a port a person cannot get back, and giving it back here —before anything is written— is what
  // makes `app closed` readable at the prompt (docs/30, docs/50).
  (void)serial::release_owner(app_id(), "the app that had it is gone");
  // The colour the app took goes with it, and it goes **off** and not back to some
  // other colour: a light that outlives its app is power spent by nobody. On a board
  // with no light both calls do nothing (docs/30, docs/75).
  led::clear_colour();
  led::set_state(led::State::kOff);
  // docs/40: an app that is about to be closed gets to say goodbye, in this
  // order. Each one is optional and each one is short: they run here, between
  // turns, so they cannot await.
  luabind::call_hook("on_pause");
  luabind::call_hook("on_save");
  luabind::call_hook("on_close");
  // **The app's cache goes to the disk before the memory goes back** (0.189.7): the app id is read **before** the interpreter
  // goes, because the id is the interpreter's, and the blocks of this app are written to `/session/<id>/<key>` so the next
  // run of the app starts warm. **The block stays in the memory**: what a person sees in `sessions` after this is the
  // cache the app built, and the allocator takes it away only when something else does not fit (docs/30, docs/75).
  char parked_id[24];
  snprintf(parked_id, sizeof(parked_id), "%s", app_id());
  // **And the keyboard goes down with the page that raised it** (0.189.21): the band's object is the system's and does not outlive the page
  // that asked for it (`ui::attach` already says it for the next app); with the `serial` keyboard it is not a picture but **a
  // claim on the port**, and one left behind would make the prompt that comes after it deaf. It goes with a live interpreter,
  // so the box it was typing into is forgotten the way it should be (docs/30, docs/50).
  ui::keyboard_hide();
  luabind::stop();
  // **And the two figures of the saving, separate** (0.189.53): a block whose bytes the disk already has is not written again
  // —the flash is what a session would wear out—, so a close that changed nothing says zero written and a close that saved
  // something says what it saved. Without the second number, «0 block(s)» would read as a failure (docs/30, docs/75).
  const session::Parked flushed = session::flush(parked_id);
  if (flushed.written > 0 || flushed.unchanged > 0) {
    log_printf(pal::kLogInfo, "MEMORY", "%s ended: %u session block(s) written to /session, %u already there", parked_id,
               static_cast<unsigned>(flushed.written), static_cast<unsigned>(flushed.unchanged));
  }
  g_app_alive = false;
  // **And the key store is written when an app ends** (0.190.116, the owner: *«[I][NVS] the store was read at the boot: 0 setting(s)»*).
  // Since 0.190.109 the settings are held in the RAM and go down to the flash on the way down —which is what saves the 4 KB pages—, but
  // that left the bad case: changing half a dozen things in Settings, restarting the board with the button and finding the store empty. Closing
  // an app is the moment a person has finished what they were doing with that page, so it is **here** that what has changed goes to the
  // flash: one write per settings session and not one per touch, and nothing lost to a restart (docs/30, docs/70, docs/75).
  if (hal::IKeyValue* store = platform().nvs()) store->commit();
  // **And the finger that was on the glass, or the tap the queue still owed, is not the coming page's** (0.189.100): the same
  // rule as a start, said at the other end —the page that is gone leaves nothing of its own behind for the one that comes,
  // not a finger and not a tap (docs/30, docs/50).
  touch::forget_the_page_before();
  // **The views go with the app that had them** (0.163.0): a count that outlived its app would make the next one
  // open with pages on top of its first one, which are pages nobody pushed (docs/30).
  apps::reset_views();
  // **The console is the shell's again** (0.160.0): an app that goes takes its detachment with it, so the prompt
  // that comes after it is a prompt that answers (docs/30). **And whoever comes next inherits it as it was** (0.190.276, and the name of the
  // variable says it since 0.190.278): the state is copied here because here is the last moment it exists —two lines below it is
  // gone—, and every start that replaces this page inherits it (`Wire::kOfThePageBefore`), which is what makes a chain of pages
  // a single session and not two (docs/30).
  g_was_detached = g_app_detached;
  g_app_detached = false;
  luabind::set_console_attached(true);
  // **A wish dies with the app that wished it**: an app that asked for another one and was closed by something else
  // —three escapes, a raise, its own end— must not leave the name behind for the next app to be replaced by
  // (0.153.0, docs/30).
  g_run_wanted[0] = '\0';
  g_run_wanted_back = false;
  // **An app that took the whole glass gives it back when it goes** (0.136.0, docs/46 D1): the bar of the system and the
  // view of every app come back here, so the page that comes next —or the console— is not left without its hour, and the
  // system is not left with a view nobody asked for (docs/30).
  ui::give_back_the_glass();
  // The bar goes back to nobody's title: the app that was in front is not any more (docs/30).
  // **And a page that only steps aside keeps its own** (0.200.71, the owner: *«the title bar loses the running app's title at
  // some point»*): a page that steps aside for the window of an alarm comes back to the drawing it left, and the window
  // **does not touch the strip at all** —it is not a page and its name would be two passes of ink (0.200.54)—. Emptying the title here
  // was what left the strip with no name: the window did not put it back and the page that returns did not ask for it either, because
  // `run_app` with `quiet` does not touch the strip. What is left with no name is the page that really goes (docs/30, docs/60).
  if (!the_page_comes_back) bar::title("");
  // **And the prompt's line is only for the page that really goes** (0.189.175): a page that steps aside for an alarm
  // window is not gone, and the window's line is the one the log gets (docs/30, docs/60).
  //if (say) out("app closed\r\n");
}

// **The `EN` pin** (0.192.8, the owner: *«I want the hardware's behaviour exactly emulated in the emulator»*): on a board this is not a
// function and not a way down —the pin pulls `EN`, the chip stops between two instructions and the memory is gone before anybody can
// say anything—. What the emulator needs is the other half of that sentence: its process does not stop, so the page, its interpreter and
// its claims have to be let go here or the next boot would find a run that nobody closed. **Nothing is written**: no `on_close`, no
// session parked, no store committed and not one pixel painted, and the blocks of the session memory go with the RAM (docs/30, docs/50).
// **And the restart the system asks itself for is the same loss of RAM** (0.200.70): on a board `reboot()` never comes back and
// the next thing is a chip with nothing in it; in a host that keeps the process the page has to be let go here, or the boot that follows
// would find a run nobody closed. What changes with respect to the pin is **what had been written**: the silent restart has already parked the session and the
// store before asking for it, and the pin has never written anything (docs/30, docs/50, docs/85).
//
// Nothing is painted, no `on_close` is run and no store is committed here: the blocks of the session memory go with the RAM, which is what
// the chip would do (docs/30, docs/75).
static void let_the_page_go(const char* why) {
  char lost[24] = {};
  const bool there_was_one = g_app_alive;
  if (there_was_one) snprintf(lost, sizeof(lost), "%s", app_id());
  // The wire and the light are given up first and silently: an app that was on the glass is not there any more, and a port left to a
  // page the chip took is a prompt that cannot read (docs/30, docs/50).
  if (there_was_one) {
    (void)serial::release_owner(lost, why);
    led::clear_colour();
    led::set_state(led::State::kOff);
    ui::keyboard_hide();
    luabind::stop();
    g_app_alive = false;
  }
  const uint32_t gone = session::lose_every_block();
  log_printf(pal::kLogInfo, "MEMORY", "%s takes the memory: %u session block(s) gone", why, static_cast<unsigned>(gone));
  if (there_was_one) log_printf(pal::kLogInfo, "APPS", "%s dies with the chip (%s): no goodbye", lost, why);
  // The rest is the bookkeeping the next boot would find as a page nobody closed: the finger, the views, the console of the chain and
  // the glass that an app had taken (docs/30, docs/40).
  touch::forget_the_page_before();
  apps::reset_views();
  g_was_detached = g_app_detached;
  g_app_detached = false;
  luabind::set_console_attached(true);
  g_run_wanted[0] = '\0';
  g_run_wanted_back = false;
  ui::give_back_the_glass();
  bar::title("");
}

void lose_the_page_to_the_pin() { let_the_page_go("the pin EN"); }

void lose_the_page_to_the_restart() { let_the_page_go("the restart the radio asked for"); }

// **The single door, and that is it** (0.190.251): the six positional arguments of `run_app` are turned into fields with names here and nowhere else,
// so the outer doors say what they want and not a combination of booleans. The three that were there (`start_app`, `restore_app`,
// `raise_app`) were exactly that and are gone; **`raise_app` closed the page in front twice** because `run_app` already does it
// (docs/30, docs/40).
//
// **The console's rule is here and that is it** (0.190.278, the owner: *«I want the apps to inherit the terminal's state. If I close or go home or
// go back… If I started with an app in the terminal's foreground, everything in the foreground. If I do it with a detached app its children
// must be too. The home app starts as detached the first time»*). 0.190.276 made the home page always belong to the background and that
// left the owner with no way to see his own page's log on the wire; what he wants is the console to **travel with the chain** and
// the only thing that decides it to be who started the first step: `start.wire` says who talks, and the doors that do not say it get
// the state of the page that has just left (`g_was_detached`, taken in `close_app`) —so inheriting is the series and not the exception— (docs/30).
bool start_a_page(const AStart& start) {
  if (start.id == nullptr || start.id[0] == '\0') return false;
  // **The console of the chain**: the one of the page in front, and if there is none, the one of the last that left —which is the
  // same value, because it is what `close_app` left there—. It is looked at **before** `run_app`, which is the one that closes the one in front (docs/30).
  const bool of_the_chain = g_app_alive ? g_app_detached : g_was_detached;
  const bool was = g_start_detached;
  switch (start.wire) {
    case Wire::kAttached: g_start_detached = false; break;
    case Wire::kDetached: g_start_detached = true; break;
    case Wire::kOfThePageBefore:
    default: g_start_detached = of_the_chain; break;
  }
  const bool started =
      run_app(start.id, start.path, start.come_back, start.card, start.alarm, start.late_ms, start.wash, start.quiet);
  g_start_detached = was;
  return started;
}

// A window of an alarm (docs/60): the app is loaded for one call and thrown
// away. It never runs on top of another app, and its console writes are at the
// foreground prompt because there is no separate log console yet.
bool run_window(const char* id, const alarms::Entry& entry, int64_t late_ms) {
  // **The window says what opened it** (0.192.69): a tick and an alarm share the road and the queue, so their
  // lines have to say which of the two things it is (docs/30, docs/60).
  const char* tag = entry.awake_only ? "TICK" : "ALARM";
  const char* what = entry.awake_only ? "tick" : "alarm";
  // **The why it could not be done, said truthfully** (0.189.175): the single sentence `no window (app gone or no on_alarm)` said two
  // things and neither of them was the one that happened —the owner's log of the 18th had the page of the launcher in front
  // and the app well and truly on the disk—, so each door says its own and the one that asks for it adds nothing
  // (docs/30, docs/60).
  if (g_app_alive) {
    log_printf(pal::kLogWarn, tag, "%u for %s: no window (the page of %s is in front)",
               static_cast<unsigned>(entry.id), id, app_id());
    return false;
  }
  RunTarget target;
  size_t len = 0;
  if (!load_source(id, target, len)) {
    log_printf(pal::kLogWarn, tag, "%u for %s: no window (the app is not on the disk)",
               static_cast<unsigned>(entry.id), id);
    return false;
  }

  luabind::Boot boot;
  boot.board = platform().id();
  boot.version = kVersion;
  boot.emulator = platform().emulator();
  boot.window = true;  // the app is not in front, and it can tell (docs/60)
  boot.app_id = id;
  boot.app_title = target.title;
  boot.app_version = target.version;
  boot.app_opens = target.opens;
  boot.args_flags = target.opens_arg;
  // **An alarm window also knows whether the app is an administrator's** (0.189.99): the machine is built the same way whatever
  // the window is for, and a manifest that lists `admin` says it in a window too (docs/30, docs/40, docs/60).
  // **A window gets the same permissions as the page it stands for** (1.0.0): the manifest is the same file and the machine
  // is built the same way, so a hook that asks for `battery` and `alarm` finds them in a window too (docs/30, docs/40, docs/60).
  boot.permissions = target.permissions;

  const size_t limit = the_ceiling_of_the_interpreter();
  // **And the window says that it opens** (0.190.65, the owner: *«Why isn't the app seen? shouldn't the app say something? (lua
  // loading it, the call, the closing…) I don't see the app being told anything!»*). A window ran a whole app —loaded the text,
  // built the machine, called the hook and destroyed it— and the log only said `1 delivered to battery in a window`: what a
  // person needs is to see **the life of the window** and what the app says in it, and both things are said here (docs/30, docs/60).
  log_printf(pal::kLogInfo, tag, "a window opens for %s (%lld ms late): loading it", id,
             static_cast<long long>(late_ms));
  // **Opening an app, measured**: the interpreter comes up and the chunk is compiled here, so what a person waits for
  // after pressing a cell is this row and not the app's meter, which is not running yet (docs/30, docs/75).
  bool the_interpreter;
  {
    meter::Scope metering(meter::kAppStart);
    the_interpreter = luabind::start(boot, limit);
  }
  if (!the_interpreter) {
    drop_source();  // the text was read and nobody is going to compile it
    log_printf(pal::kLogWarn, tag, "%u for %s: no window (no room for another interpreter)",
               static_cast<unsigned>(entry.id), id);
    return false;
  }
  meter::note_app_start(boot.app_id);
  // **A window does not wash the glass** (0.189.175): the page of the app that stepped aside is still on the glass, and a window
  // that asks for a clean page pays a whole wash —the `a2` the emulator showed— to paint nothing on it. The view is the same
  // and the glass is not touched, which is the rule the window already has: what the hook does not do is draw (docs/30, docs/60).
  ui::attach_under_a_picture();
  // **And the window does not inherit the touch of the page underneath** (0.189.100): the same rule as a start —a finger that is down
  // and the tap the queue still owed are the page's that is being covered, not this one's (docs/30, docs/50).
  touch::forget_the_page_before();
  // **And the strip does not say whose the window is** (0.200.54, the owner: *«the user would not notice anything»*): the strip used to
  // carry the name of the app of the alarm while the window lasted, and that is **a whole pass of ink twice** —the name of the
  // window and, on the way back, the name of the page— at a moment when the glass has to say nothing about anybody: a window is
  // not a page, what is on the glass is the page that stepped aside and its name is already there. A `raise` does say the name,
  // because that one is a page (docs/30, docs/50, docs/60).

  // **And what the app says goes to the log and not to the prompt** (0.190.65): inside a window nobody is reading the console —the
  // prompt is the person's and what was there would get mixed in—, and throwing its words away is worse than taking them to the system's
  // log, which is what this house does with an app that is not in front since 0.160.0 (`console_away`, docs/30).
  luabind::set_console_attached(false);
  bool ok = luabind::run_source(target.path, g_source, len);
  // **The text is the interpreter's now**, which has compiled it into its own state: the block goes back before
  // the app runs a single line (docs/20, docs/75).
  drop_source();
  if (ok) {
    // One turn: the entry runs to its first wait or to its end. A window is not a
    // session, and it does not get the keyboard.
    luabind::poll();
    ok = luabind::call_alarm(entry, late_ms);
    // **And the window has painted the glass** (0.190.18): the page of an app that is not there any more is what a person would find when the
    // board goes back down to wait, so the system notes it down to put the picture of sleep back. **With the glass asleep it has painted
    // nothing** (0.190.19): a wake for a background alarm leaves the screen exactly as it was, and noting a page down would make the
    // way down paint a picture there again for nothing (docs/30, docs/60).
    if (ok && !display::the_glass_is_asleep()) power::note_a_page_on_the_glass();
    log_printf(ok ? pal::kLogInfo : pal::kLogWarn, tag, "%s %s the %s", id,
               ok ? "answered" : "did not answer", what);
  } else {
    log_printf(pal::kLogWarn, tag, "%s did not load: the window has no hook to call", id);
  }
  luabind::stop();
  // **And what the window has written to its cache goes down to the disk** (0.192.70): a page flushes its blocks when it closes
  // (`close_app`), and a window that only comes to take a sample had no moment to do it, so the sample
  // stayed in the memory and faded with the interpreter. It is what makes a tick with the page closed be of some use
  // (docs/30, docs/60, docs/75).
  const session::Parked flushed = session::flush(id);
  if (flushed.written > 0) {
    log_printf(pal::kLogInfo, tag, "%s: %u session block(s) written to /session", id,
               static_cast<unsigned>(flushed.written));
  }
  // **And the console is the prompt's again**: the next thing that writes to it is the person (docs/30).
  luabind::set_console_attached(true);
  // **A window is an app too, for the glass** (0.136.0, docs/46 D1): whatever it asked for is given back when it goes,
  // because the page of a window is not a page anybody asked for and the bar is not its (docs/30, docs/60). **And the glass is not
  // touched**: the page under it is the one of the app that stepped aside, and `give_back` frees the view without painting
  // (0.189.175).
  ui::give_back_the_glass();
  log_printf(pal::kLogInfo, tag, "the window of %s closes", id);
  return ok;
}

int32_t app_wait_ms() {
  if (!g_app_alive) return -1;
  return luabind::until_next_ms();
}

// **How far the two fingers come back for a pinch to mean «close»** (0.163.0): sixty pixels is the step the paper
// project gave its pinches (`pinchStepPx` of its `touch_manager.h`) and it is a palm's width on this glass, so a hand
// that rests on the page does not close it. **A pinch that comes back less than this is the app's**, and it reads it
// with `touch.gesture()` like any other gesture (docs/30).
const int16_t kPinchClosePx = 60;

// **Whether the app in front is a launcher** (0.163.0): the manifest says `"launcher": true` and that is the app's own
// declaration, so it is read from the door and not guessed from its name; an app started by a path the door does not
// present answers no (docs/40).
static bool app_in_front_is_a_launcher() {
  const char* id = app_id();
  if (id == nullptr || id[0] == '\0') return false;
  apps::Entry entry = {};
  return apps::read(id, entry) && entry.launcher;
}

// **The same question the road out asks, asked before it is taken** (0.179.25): the panel of the system draws its cross only when
// there is a page that can be left, and a button that would answer «is a launcher» is a button nobody should be offered (docs/30,
// docs/45).
bool the_page_in_front_can_be_left() { return g_app_alive && !app_in_front_is_a_launcher(); }

// **A board with a home page never ends up with no page** (0.189.139): the owner, with the board in his hand —*«when coming back from Sleep
// with an app in the foreground that is not Home, pressing Back on the panel does not go back to home, and the system is left with no app in the
// foreground and no possibility of going on doing anything, only the reset»*—. The two roads out (○) closed the app, found that nobody had
// asked for another one and left the **console prompt** in front, which on a board with no cable is a glass with a page nobody
// painted: the bar still answers, the card still opens, and every key of it says there is no app to ask —and the only way back was
// the reset. A board that has a page of the start comes back to it, exactly as the boot does (docs/30, docs/40, docs/90).
// **The home page, with the two ways of asking for it in a single body** (0.190.251): `card` is the only difference between the return to a
// page —an app has ended and the person has to see which one arrives (0.179.33)— and the `home` command of the start, where the glass already has the picture
// of the boot. Before they were two bodies with the same three lines and one of them was left without the app's check (docs/30, docs/40).
//
// **And which console keeps it, which is what changed twice** (0.190.276 and 0.190.278): 0.190.276 took the parameter away and
// made it always belong to the background —the owner: *«if I use "Close" or the pinch gesture to close the app, the shell loses control of the serial»*—, and that
// left him with no way to see his own page on the wire (*«how do I debug it then?»*). Now `wire` is a parameter again and says
// what it is: **the return inherits** the console of the page that has left (a chain of pages is a single session) and **the start leaves it
// at the prompt** (a board that has just started has nobody typing in it). Both things are said here because this function is the only one that knows
// which of the two doors it is (docs/30, docs/50).
// **The home page this board can really open** (1.1.19): the memory keeps the name a person chose, and a
// board that changes job —or a card out of its place— leaves that name pointing at nothing: the boot was left with a line in the
// log and the prompt, which on a board with no cable is a glass with no page. **The build's serial name is what this board
// has to run**, so it is the one that answers; **the memory is not rewritten** (the person's name rules again the day that
// its app is there again), and a board that does not even have its serial name is left with no page as always (docs/30, docs/40).
const char* the_home_that_opens() {
  static char said[40] = {0};
  const char* home = cfg::home_app();
  if (home == nullptr || home[0] == '\0') return nullptr;
  apps::Entry entry;
  if (apps::read(home, entry)) return home;
  const char* fallback = cfg::home_default();
  if (fallback == nullptr || fallback[0] == '\0' || strcmp(fallback, home) == 0) return nullptr;
  if (!apps::read(fallback, entry)) return nullptr;
  // **It is said once and that is it**: the start asks the same name twice —the queue's line and the page— and two warning
  // lines for the same thing look like two failures (docs/30).
  if (strcmp(said, home) != 0) {
    snprintf(said, sizeof said, "%s", home);
    log_printf(pal::kLogWarn, "HOME", "%s is not on this board; the page of the start is %s", home, fallback);
  }
  return fallback;
}

bool start_the_home_page(bool card, Wire wire) {
  // **A lock on the glass wants no home page on top of it** (1.1.23, docs/46 D1): the wish for the page of the start is a line
  // in the queue —`ask_for_the_home_app`, posted by the boot—, and the lock of the boot gets there first, so the queue used to
  // carry the launcher out **after** the lock had taken the glass: the padlock closed and the home ran over it, and the
  // page the board opened was `home_eink` and not the padlock (measured in the emulator and in the suite, 9/12). The legitimate
  // way back is the page's own: the padlock opens and it is the one that asks for the home with `app.run` (docs/30, docs/46, docs/90).
  if (lock::locked()) {
    log_printf(pal::kLogInfo, "HOME", "the glass is locked: no page of the start comes up behind it");
    return false;
  }
  const char* home = the_home_that_opens();
  if (home == nullptr) return false;
  AStart start;
  start.id = home;
  start.card = card;
  start.wire = wire;
  return start_a_page(start);
}

bool start_the_home_app() {
  // A board with no glass has no page to come back to and its prompt is where a person wants to be (docs/50).
  if (display::surface() == nullptr) return false;
  if (!start_the_home_page(/*card=*/true, Wire::kOfThePageBefore)) {
    log_printf(pal::kLogWarn, "HOME", "%s is the page of the start and it did not come up", cfg::home_app());
    return false;
  }
  log_printf(pal::kLogInfo, "HOME", "%s: the page of the start takes the glass back", cfg::home_app());
  return true;
}

// **The one road out of a page** (0.167.0): the owner's complaint was that three presses of the middle key closed the app
// and **the launcher did not come back** —the page he came from was lost and the prompt was what he found—, while a pinch
// came home. It is one function now, and all three gestures call it: a page with another one on top gives the top one
// back and stays; a page that is the only one goes with the app and **the page that asked for it takes the glass back**;
// and a launcher is the one page that is not left, because a board with no page at all is a board a person has to reach
// with a cable (docs/30, docs/45).
LeaveOutcome leave_one_page() {
  if (!g_app_alive) return LeaveOutcome::kNothing;
  if (app_in_front_is_a_launcher()) {
    log_printf(pal::kLogInfo, "APPS", "%s is a launcher: it is the one page that is not left", app_id());
    return LeaveOutcome::kLauncher;
  }
  if (apps::views() > 0 && go_back_one_view()) {
    // **The page below is refreshed by the system and not by the app** (0.167.0): giving a view back is a change of page
    // that the system made, so it is the system that owes the paint —the whole page and clean, because the page below
    // was drawn before the one on top of it and its ink is not under the glass any more— (docs/30, docs/50).
    ui::owe_the_page();
    return LeaveOutcome::kBack;
  }
  close_app();
  if (start_the_one_that_asked()) return LeaveOutcome::kClosedHome;
  if (start_the_home_app()) return LeaveOutcome::kClosedHome;
  prompt();
  return LeaveOutcome::kClosed;
}

// **Really closing the app** (0.185.0, the owner: *«"Close" has to close the app, not go back, that is what "Back" is for»*): the road out
// of a page gives **one page** back and the app stays in front, which is what a pinch means. The cross of the card says «close»
// and closes the **app**, whatever pages it has on top: the views go with it and the page that asked for it takes the glass
// back, which is the return the last page already has. A launcher is refused, because a board with no page at all is a board a
// person has to reach with a cable (docs/30, docs/45).
LeaveOutcome close_the_app() {
  if (!g_app_alive) return LeaveOutcome::kNothing;
  if (app_in_front_is_a_launcher()) {
    log_printf(pal::kLogInfo, "APPS", "%s is a launcher: it is the one page that is not left", app_id());
    return LeaveOutcome::kLauncher;
  }
  log_printf(pal::kLogInfo, "APPS", "%s is closed with %u view(s) on top", app_id(),
             static_cast<unsigned>(apps::views()));
  close_app();
  if (start_the_one_that_asked()) return LeaveOutcome::kClosedHome;
  if (start_the_home_app()) return LeaveOutcome::kClosedHome;
  prompt();
  return LeaveOutcome::kClosed;
}

// **The system's way down, once** (0.185.0): the `poweroff` line of the prompt did this in its own body and the card of
// the panel needs the same four steps —the picture of the moment, the line out, the wait for the glass, and the supply—, so it is
// a function and not a second copy: a power off that skips the wait leaves the last page of somebody's app on the glass (docs/50).
bool power_off(const char* reason) {
  if (reason != nullptr && reason[0] != '\0') log_printf(pal::kLogInfo, "POWER", "power off: %s", reason);
  // **A board that cannot be cut says so before touching anything** (0.189.18, and moved here in 0.191.9): the picture, the wait and the
  // margin are for a board that is really going to lose its supply; one that is powered by its cable says so and goes on running.
  //
  // **And now it really is first**, and this is what the owner found: asking for `poweroff` with the cable plugged in **closed the app** —its
  // goodbyes, the page lost— and right after it said no, so the board stayed on at the prompt's page having done
  // half the work. What cannot happen must not touch anything: not an app, not a drop of ink, not a two second rest (docs/30, docs/50).
  const bool can_go = platform().power() != nullptr && platform().power()->can_power_off();
  pal::IConsole* console = pal::system().console();
  if (!can_go) {
    log_printf(pal::kLogWarn, "POWER", "the board goes on: it has no hold on its supply, or a cable is keeping it up");
    if (console != nullptr) console->flush();
    return false;
  }
  // **The app that is on the glass is closed with its goodbyes before the current is cut** (0.189.54): the way off parked the
  // sessions and cut the supply **without closing the app**, so an `on_pause`/`on_save`/`on_close` never ran —the hour of
  // `tz` is written there, and the shape of a page and whatever a page wants to write are too— while
  // `power::deep_sleep_with_the_keys` did close it (0.189.25). The prompt that says `poweroff` has no app in front and this
  // is nothing there. It goes **before the picture**, so the last ink on the glass is still the picture of the moment, and
  // before the margin, because a hook may write (docs/30, docs/40, docs/75).
  if (g_app_alive) close_app();
  splash::show(power::going_down_picture(/*deep=*/false));
  if (console != nullptr) console->flush();  // the line has to be out before the supply goes
  splash::wait();
  // **And every session goes to the disk before the current is cut** (0.189.11): this is the last moment the memory of the
  // board can be read, and a cache that is not written here is a cache lost for ever. The picture is up, so the card is
  // written while a person sees that the board is going down (docs/30, docs/75).
  session::park_all("the board is going off");
  // **And it is checked, and everything that can be flushed is flushed, and it rests** (0.189.18): the number of session files that are
  // really on the disk, the console and the two volumes, the store, and the two seconds a card needs after the last sector
  // —which is the part no call of the filesystem can do for it—. All of it before the supply goes, and only if the supply
  // can go (docs/70, docs/75).
  {
    const session::Checked parked = session::check_parked();
    log_printf(parked.ok == parked.files ? pal::kLogInfo : pal::kLogWarn, "MEMORY",
               "%u of %u session file(s) are on the disk", static_cast<unsigned>(parked.ok),
               static_cast<unsigned>(parked.files));
    // **And what the battery holds and the time, before the rest** (0.192.0, the owner: *«I want the system to put the battery's load in the log and
    // the time before entering poweroff or DeepSleep»*): the same two lines the deep sleep leaves, so a power off and a sleep
    // can be compared, and the start that comes after says how long it lasted and how much it cost (docs/50, docs/60).
    power::note_the_load_before_the_way_down(power::WayDown::kPowerOff);
    power::settle_before_leaving("the board is going off");
  }
  // **And if the current does not go, the glass is not left saying yes** (0.191.9): the write of the supply's own bit can fail —a bus that
  // does not answer, a charger that refuses— and until now the board painted «powering off», parked everything and then returned with the
  // picture of the way down still on the glass and nobody to repaint it. What is done is to take the picture away and bring the home page back, and
  // to say it: a board that stays on saying «powering off» is worse than one that has tried nothing (docs/30, docs/50).
  if (platform().power() == nullptr || !platform().power()->power_off()) {
    log_printf(pal::kLogWarn, "POWER", "the supply did not go: the board stays on and its page comes back");
    splash::hide();
    (void)ask_for_the_home_app();
    if (console != nullptr) console->flush();
    return false;
  }
  shutdown();  // on the emulator it is a process that ends; on the glass the line below is never read
  return true;
}

// **The sleep that leaves the board on and the keys alive** (0.189.25, the owner: *«Do the B … you add it to the drop-down panel of
// the system between the poweroff button and the reboot one»*): what a person asks for when they want the page to stay on the glass and
// the board to be there when a key is pressed —no `poweroff`, which leaves a board that only a key of the supply brings back,
// and no `sleep`, which on this board is the same thing with an hour—. The way down is `power::deep_sleep_with_the_keys`, which
// closes the app with its goodbye hooks, writes the sessions, paints the picture of the sleep and puts the chip down with the
// supply **held**; the app comes back at the next boot, because a deep sleep is a reset and not a resume (docs/30, docs/50,
// docs/90).
bool deep_sleep(const char* reason) {
  if (reason != nullptr && reason[0] != '\0') log_printf(pal::kLogInfo, "POWER", "deep sleep: %s", reason);
  // **A board that cannot wake on a key says so before spending the picture and the rest** (0.189.25): the same rule
  // the way off follows with `can_power_off` (0.189.18), so a board without a key of the RTC domain answers now and not after
  // two seconds of a picture that promised a sleep nobody can leave (docs/50, docs/75).
  if (!power::can_deep_sleep()) return false;
  if (!power::deep_sleep_with_the_keys()) return false;
  // **A chip that has restarted does not switch off** (0.192.4): on the board the sleep call does not come back and this line is never read; in the emulator
  // with the hardware's timings the sleep **does** come back —the process cannot be restarted— and what has to happen is what happens on the board:
  // a whole `kernel::boot`, with its `power::boot`, its mark and its wash. `power::the_chip_restarted()` is the one that says it, and
  // without that the whole way back was the only thing the emulator could not show (docs/60, docs/85).
  if (power::the_chip_restarted()) return true;
  shutdown();  // on the emulator it is a process that ends; on the glass the line below is never read
  return true;
}

// **Commands are done here and not in the shell's task** (0.190.245, the owner: *«the app runs on its own execution thread and the shell terminal on the serial
// port goes on another. That is why every execution with "run ...." or "command" has to run on the system thread»*): the shell of the board only
// reads and echoes, so what a person has written is a line in a queue and what runs it is the turn, where the glass lives,
// the interpreter and the app. It is emptied whole every time and before anything else: a command that waits one more turn is a key that seems to have done
// nothing (docs/30, docs/50). `take_a_line` is exactly the road of a line of the terminal, so what is done here is what has always been
// done in there —the prompt at the end included— and not a second way of doing commands.
// **The home page is a command like any other** (0.190.247, the owner: *«Look how easy you are!, the shell does "run home_eink &" on entering and
// that is that!»*): until today the start itself began it (`shell::start_app`), so the system's page and its first drawing
// happened inside the `boot` and the wire was left with no prompt until the glass had finished —seconds, on a T5S3—. Now it is written in the queue of
// commands and the turn does it: the road of a line written by hand, with the same `run_app` and the same goodbyes.
//
// **And it is not `run <id> &`, it is `home`** (0.190.249): `run` has no way of saying «without a card» and the page of the start does not want one —the glass
// already has the boot's picture (0.179.33)—, so the `home` command is the one that starts the app of `cfg home` **without a card and behind the
// prompt**, which is exactly what the start did with `start_app(home, /*splash=*/false)` and what a `run … &` did not know how to say (docs/30, docs/40).
bool ask_for_the_home_app() {
  // **The name that answers is the one this board can open** (1.1.19): `the_home_that_opens` is the only door that decides between the
  // saved name and the build's serial one, and it says it twice the same day —here, for the queue's line, and in `start_the_home_page`,
  // for the page— (docs/30, docs/40, docs/50).
  if (the_home_that_opens() == nullptr) return false;
  // **And that is it**: what is left is a line in the queue. **There is no way back** (0.190.250): 0.190.249 had a direct `run_app` in case
  // the queue refused it, and it was dead code —at the start the queue is empty and they run it before the shell—, so a door that can never happen
  // and that, if it happened, would start the app **inside the `boot`**, which is exactly what this function exists not to do (docs/30, docs/50).
  return orders::post_a_line("home", orders::kTheSystem);
}

void carry_out_the_orders() {
  char line[orders::kLineBytes];
  orders::Who who = orders::kPerson;
  while (orders::take_a_line(line, sizeof(line), who)) {
    // **An order of the system opens no session** (0.190.251): it runs and says what it has to say, and the login of the wire stays where it
    // was —waiting for a person to press Enter— (docs/30, docs/50).
    if (who == orders::kTheSystem) {
      run_a_line(line);
      continue;
    }
    take_a_line(line);
  }
}

bool poll_app() {
  // **The next step of an install, in the turn and not inside the answer** (0.86.0): the queue of the radio has to be
  // empty and the page of before given back, and that is the turn after (found on the emulator, 4/11, docs/30, docs/75).
  if (g_install_pending) {
    g_install_pending = false;
    if (!install_step()) prompt();
    return false;
  }
  if (!g_app_alive) return false;
  // **A pinch from big to small closes** (0.163.0): the gesture is the system's because it means «leave this page» in
  // every app, and a gesture every app has to implement is a gesture one of them will not. It is taken out of the
  // queue here so the app never reads it (the pinches that open the fingers, or that come back by less, stay for it).
  // **Three wishes, in this order**: an app with views on top of its first one gives the last of them back and keeps
  // the glass —it hears `on_back(depth)` and puts the page below it back—; an app on its only page is closed, and the
  // page that asked for it comes back the way it does for the three taps; and **a launcher is the one page that cannot
  // be closed**, because a board with no page at all is a board a person has to reach with a cable (docs/30, docs/45).
  // **And a page that zooms with the pinch can ask for it for itself** (1.1.28, the owner: *«can you add two gestures to the map? pinch in
  // and out, to zoom in zoom out»*): `ui::set_pinch_close(false)` leaves the gesture in the queue and the page reads it, which is the
  // same deal as the three taps (docs/30, docs/50).
  if (ui::pinch_closes()) {
    touch::Gesture pinch{};
    if (touch::take_pinch_in(kPinchClosePx, pinch)) {
      const LeaveOutcome out = leave_one_page();
      if (out == LeaveOutcome::kBack || out == LeaveOutcome::kLauncher) return true;
      if (out == LeaveOutcome::kClosed || out == LeaveOutcome::kClosedHome) return g_app_alive;
    }
  }
  // **And three taps on the glass are the same way out** (0.167.0): the gesture is taken out of the queue here, as the
  // pinch is, so an app cannot swallow the one gesture that means «leave this page» in every app of this system. It used
  // to be the way back from a page that covers the whole glass and nothing else (docs/30).
  // **With the band on the screen it is not taken** (0.181.4): the owner: *«it still closes on 3 taps on the unfolded keyboard»* —
  // three taps of a finger on the keyboard are three letters and not a way out, and the gesture was leaving the app in the middle
  // of a note. The band is the system's own keyboard, so this is the system not taking its way out while it is there; a page with
  // no band keeps it, and the three taps of the middle **key** are a different road and untouched by this one (docs/30).
  // **And an administrator's app can ask for them for itself** (0.189.101, the owner: *«admin.triple_tap_close(false) — turns off the 3
  // taps so the system does not send it app.exit()»*): with the gesture left in the queue the page's `touch.gesture()` gives it
  // a `triple`, which is what a lock screen counts to open; the road out of that page is then its own, and the three presses
  // of the key are still the system's (docs/30, docs/46 D1).
  if (ui::three_taps_close()) {
    touch::Gesture triple{};
    // The gesture is taken out of the queue in both cases: three taps on a keyboard are not an app's gesture either, and the
    // triple that arrives after the band is a gesture of its own and not a leftover of the ones typed on the keyboard (docs/30).
    if (touch::take_gesture_of("triple", triple) && !ui::keyboard_visible()) {
      const LeaveOutcome out = leave_one_page();
      if (out == LeaveOutcome::kBack || out == LeaveOutcome::kLauncher) return true;
      if (out == LeaveOutcome::kClosed || out == LeaveOutcome::kClosedHome) return g_app_alive;
    }
  }
  // Three ESC in a row, or a line that says !!exit, are the way out of an app
  // that has stopped listening. The app does not get a say, but it still gets
  // its goodbye hooks (docs/30 and docs/40).
  if (luabind::exit_requested()) {
    // **And a way out goes back before it closes** (0.163.1): the same road as the pinch and the three taps of the
    // middle key, because the wish is «leave this page» and a page with another one on top of it is not the app.
    // The wish is spent on the view it took, or the next turn would close the app anyway (docs/30).
    if (go_back_one_view()) {
      luabind::clear_exit_request();
      return true;
    }
    close_app();
    // **And the page the person came from takes the glass back** (0.153.0): the three presses that close an app are the
    // way out of a launcher's app on a board with no keyboard, so they end where they started and not at a prompt.
    if (start_the_one_that_asked()) return g_app_alive;
    prompt();
    return false;
  }
  if (luabind::poll()) {
    // **The app another app asked for comes up here** (0.153.0): `app.run` is a wish and the end of the turn is where it
    // is carried out, because the app that asked is the one the interpreter belongs to —closing it inside the call
    // would destroy the state the call is running in—. The launcher goes away with its goodbye hooks, which is what
    // `close_app` does, and the one it asked for comes up in its place; a start that fails leaves the prompt, because
    // the app that asked is already gone (docs/30, docs/90).
    char wanted[sizeof(g_run_wanted)];
    char switches[sizeof(g_run_flags)];
    char wanted_path[sizeof(g_run_path)];
    bool back = false;
    if (app_run_wanted(wanted, sizeof(wanted), back, switches, sizeof(switches), wanted_path,
                       sizeof(wanted_path))) {
      // **The switches of the wish, and only of this start** (0.189.161): the start of the app that was asked for reads
      // them where the manifest's `opensArgs` go, and a wish without any leaves the manifest's own in place (docs/30).
      snprintf(g_start_flags, sizeof(g_start_flags), "%s", switches);
      // The app that asked is the one that goes away, and **it leaves its name behind when it wants the glass back**:
      // the wish is set after `close_app`, which clears whatever an app that is going away was holding (0.153.0).
      char asked_by[sizeof(g_run_back)];
      snprintf(asked_by, sizeof(asked_by), "%s", app_id());
      // **A detached app that asks for another one stays detached** (0.160.0): `close_app` gives the console back
      // and the one that comes in its place is the continuation of the same wish and not a new page in front of a
      // prompt somebody is typing at (docs/30). **And this is no longer copied by hand** (0.190.278): `close_app` leaves the state in
      // `g_was_detached` and the door puts it back, which is the same rule for this start and for the return.
      close_app();
      if (back) snprintf(g_run_back, sizeof(g_run_back), "%s", asked_by);
      AStart start_of_the_wish;
      start_of_the_wish.id = wanted;
      // **And the wish's file, if it carries one** (0.190.257): the app that asked was a browser, and what it resolved is the
      // file the new page opens with —`app.args.path`, the same door the prompt's `run` uses— (docs/30, docs/45).
      if (wanted_path[0] != '\0') start_of_the_wish.path = wanted_path;
      if (!start_a_page(start_of_the_wish)) prompt();
      return g_app_alive;
    }
    return true;
  }
  const int code = luabind::exit_code();
  const bool died = luabind::failed();
  // **The why, copied before the machine goes away** (0.189.162): the interpreter that said the error is destroyed two lines
  // below, so the words and the traceback are taken here —and the name of the app with them, because `app_id()` answers nothing
  // once the app is no longer in front— (docs/30, docs/50).
  char who[40];
  char why[520];  // the size of the text the interpreter keeps (kErrorTextCap and the traceback)
  who[0] = '\0';
  why[0] = '\0';
  if (died) {
    snprintf(who, sizeof(who), "%s", app_id());
    snprintf(why, sizeof(why), "%s", luabind::last_error_text());
  }
  // **A detached app that ends says so** (0.160.0): the prompt was the shell's the whole time, so a line is the only
  // sign that the app in the background is over, and without it a person keeps waiting for a page that is gone
  // (docs/30).
  const bool was_detached = g_app_detached;
  if (was_detached) {
    char ended[72];
    snprintf(ended, sizeof(ended), "[%s ended in the background]\r\n", app_id());
    out(ended);
  }
  luabind::stop();
  g_app_alive = false;
  // **And the why on the glass, which is what a person has in front** (0.189.162, the owner: *«If an app crashes, the least is to know the
  // why with the screen and the fingers»*): a board with a glass paints the page of the error —the app, the message and the
  // traceback— and waits for a finger or a key; a board with no glass says the line and goes on, which is all it ever had
  // (docs/30, docs/50).
  if (died && why[0] != '\0') {
    ui::give_back_the_glass();
    app_error::show(who, why);
  }
  // **The console is the shell's again** (0.160.0): the detachment goes with the app that asked for it.
  g_app_detached = false;
  luabind::set_console_attached(true);
  // **The app that asked for this one gets the glass back** (0.153.0): a launcher opens an app and is the page the person
  // comes back to when they close it, which is the whole reason `app.run` remembers who asked. It is started before the
  // report of how this one ended, so the page a person sees is the launcher and not the prompt of a board with no
  // keyboard (docs/30, docs/90).
  if (g_run_back[0] != '\0') {
    ui::give_back_the_glass();
    bar::title("");
    // **And the console comes back as it was** (0.190.276): the page the person comes back to is the one that sent this app to run, so
    // it comes back the way it was —the state is in `g_was_detached`, captured when this app replaced it— and the `was_detached`
    // of this path is only what the line above says (docs/30).
    if (start_the_one_that_asked()) return g_app_alive;
    prompt();
    return false;
  }
  // **However the app ended, the view of the system comes back** (0.136.0, docs/46 D1): an app that asked for the whole
  // glass and died —a mistake in its Lua, a reset of the interpreter— would otherwise leave the bar away and the page of
  // a stranger on the glass, with no way back for the person in front of it (docs/30).
  ui::give_back_the_glass();
  bar::title("");  // the app in front is over (docs/30)
  // However the app ended, the light goes off: the console is where an error is
  // read, and a red light left on for nobody is the energy this system does not
  // spend (docs/30, docs/75).
  led::clear_colour();
  led::set_state(led::State::kOff);
  if (code != 0 && !died) {
    out("app exit ");
    out_num(static_cast<uint32_t>(code));
    newline();
  }
  prompt();
  return false;
}

// **The session's timer** (0.190.184, the owner: *«if it is not used for 5 minutes the shell closes (logout/exit) and if they want the shell
// they will have to press <enter>»*): the turn watches it, and only on the wire. An app in front does not count as inactivity —the prompt is not what the
// person is using—, and a session that is already closed has nothing to close (docs/30, docs/60).
void poll_idle() {
  if (!g_session_open || !a_wire_console() || g_app_alive) return;
  if (g_last_wire_activity_ms == 0) {
    g_last_wire_activity_ms = pal::system().millis();
    return;
  }
  if (pal::system().millis() - g_last_wire_activity_ms < kConsoleSessionIdleMs) return;
  close_console_session();
}

void start() {
  g_editor.clear();
  g_last_was_cr = false;
  g_app_alive = false;
  // **A start is a session** (0.158.0): a board that has just booted has its console open, whatever a session
  // before it did —an emulator that re-boots in a test would otherwise stay closed— (docs/30, docs/85).
  //
  // **And on a wire no, and that is what makes the padlock work** (0.190.184, the owner: *«The trap: "session open" is always <- Make it so that on
  // starting it does the <enter> thing»*). If a board starts with the session open, the prompt exists from the first second and the chip could never
  // take a nap: the padlock would stay taken for ever and the five minute timer would only turn on to take it again. So
  // **the wire starts closed** —the chip can sleep straight away, which is what a board with the cable plugged in and nobody in front has to do— and
  // whoever wants the prompt presses Enter. In the emulator and in the glass console no: there is no wire, no character is lost and a test run must not
  // start by pressing Enter (docs/30, docs/50, docs/85).
  g_session_open = !a_wire_console();
  // **The colour is decided by the person if they chose it, and by the terminal if not** (0.200.14, the owner: *«ansi seems to have broken, make ansi off
  // by default unless the sensor detects ansi»*). 0.190.231 made it depend only on `cfg/ansi` being on by default, and with that a
  // new board sent colours and erases to whatever was at the other end. Now: if `cfg/ansi` is there, it rules; if it is not, the terminal's probe
  // rules —and `ansi on` is the door for a monitor that is silent but paints (docs/30, docs/50, docs/85).
  {
    pal::IConsole* console = pal::system().console();
    g_ansi = the_codes_go_out();
    if (g_ansi && !console->has_a_line_editor()) {
      log_printf(pal::kLogInfo, "CONSOLE",
                 "the other end does not answer as a terminal (no cursor, no history); the codes still go out -- `ansi off` filters them");
    }
  }
  // **And the log's mirror, to what is the console and not to what is the wire** (0.190.185, the owner: *«make the log not be sent to the serial»*).
  // It is decided here and not in `log_init()` because this is the moment there is a console for real —a test run of the emulator has one and a
  // board too— and because a `start()` that did not leave the mirror right would leave it on from a previous run (docs/30, docs/50).
  g_log_follow = false;
  log_echo(!a_wire_console());
  g_last_wire_activity_ms = pal::system().millis();
  sync_the_wire_lock();
  // **No app is detached at a start** (0.160.0), and the console of an app is the terminal's until one says
  // otherwise: the log is where a detached app's words go, and it is installed here because it is the shell who
  // knows what a console is (docs/30, docs/50).
  g_app_detached = false;
  g_start_detached = false;
  luabind::set_console_attached(true);
  luabind::set_console_away(&console_away);
  g_esc = 0;
  g_escape = Escape::kNone;
  g_visible = 0;
  // **Nothing is asked of the terminal** (0.190.92): the line is redrawn with spaces and backspaces and the log goes as plain text, so
  // what is at the other end does not change what this house writes (docs/85).
  newline();
  if (g_session_open) {
    prompt();
  } else {
    // **And it says how to get in** (0.190.184): the same sentence as a logout, because a silent console that does not answer is the worst that can
    // happen to a board that can only be used through this cable (docs/30, docs/50).
    out("the session is closed: press Enter to open one\r\n");
  }
}

// cfg: the settings of the system and where the settings of the apps are kept. `/cfg` is a door and not a disk, so the
// person has to be able to see which unit is behind it and to move it; the choice is saved in the key-value store and
// survives a reboot. **The keyboard is the other setting** (0.93.0): the id of one of the children of the UI, chosen
// here and read at boot (docs/30, docs/70).
void say_keyboards() {
  // **A board with no glass has no band of keys and says so** (0.179.9): `cfg keyboard` on one of the five boards
  // without a panel used to end its sentence with the word `are` and nothing after it, which reads as a list that
  // failed to load (`LUNOK_GLASS`, docs/30, docs/75).
  if (ui::keyboard_count() == 0) {
    out("cfg: this build carries no keyboard\r\n");
    return;
  }
  out("cfg: keyboards are");
  for (uint8_t i = 0; i < ui::keyboard_count(); ++i) {
    out(" ");
    out(ui::keyboard_at(i));
  }
  newline();
}

// **The two drawings of the logo, with the one that comes up marked** (0.115.0): a person who changes this setting is
// going to restart the board to see it, so the answer says which picture the disk has for each word —a word with no
// picture is a boot that paints nothing and says why, and it is better to know it before the restart than after it
// (docs/30, docs/50).
void say_boot_pictures() {
  // **A board with no glass paints no picture at the boot**, so there is no word to list and the sentence says that
  // instead of ending in a colon with nothing behind it (`LUNOK_GLASS`, docs/30, docs/50).
  if (splash::count() == 0) {
    out("cfg: this build paints nothing at the boot: the board has no glass\r\n");
    return;
  }
  out("cfg: boot pictures are\r\n");
  for (uint8_t i = 0; i < splash::count(); ++i) {
    const splash::Kind kind = splash::at(i);
    if (kind != splash::kBoot) continue;
    const char* name = splash::word(kind);
    out((strcmp(cfg::boot_splash(), name) == 0) ? "  * " : "    ");
    out(name);
    char path[96];
    if (splash::picture_of(kind, path, sizeof(path))) {
      out("  ");
      out(path);
    } else {
      out("  no picture");
    }
    newline();
  }
}

bool command_cfg(const char* argument) {
  // **One usage list and not two** (0.190.186): the settings door had two, and the one that answers a line too long had lost `idle` and `tz`
  // while the other kept them — a list that contradicts itself and that the person reads precisely when the command has not
  // understood what it was told (docs/30).
  static const char* const kUsage =
      "usage: cfg [auto|sd|littlefs|keyboard [<id>]|boot [<word>]|home [<id>|none]|tz [<offset>]|lock [<id>|none]|"
      "dst [on|off]|week [monday|sunday]|sort [on|off]|turn [<instructions>]|freq [<mhz> on|off]|"
      "settings [<id>|none]|lockon [on|off]|lockafter [5|10|15]|idle [5|10|15]|nap [on|off]|wifi [on|off]|gpssync [on|off]|"
      "bt [on|off]|camera idle [0|30|60|120|300]|cursor delay [<ms>]]\r\n";
  char words[3][kWordCap];
  size_t count = 0;
  if (!read_words(argument, words, 3, count)) return false;
  if (count > 3) {
    usage_out(kUsage);
    return false;
  }
  // **The cursor's blinking** (0.189.34, the owner: *«Create a new cfg option called "cursor delay"… This value is
  // common to all the cursors of the system»*): the option is two words and the number is a third, so it is asked before the
  // rest of the door and with the whole argument in hand —`cfg cursor delay` says what it is, `cfg cursor delay 850` writes
  // it, and a number that is not a blink is refused with the two ends of the range— (docs/30, docs/90).
  if (strcmp(words[0], "cursor") == 0) {
    if (count >= 2 && strcmp(words[1], "delay") != 0) {
      usage_out("usage: cfg cursor delay [<ms>]\r\n");
      return false;
    }
    if (count == 3) {
      int32_t delay = 0;
      if (!cfg::parse_cursor_delay(words[2], delay)) {
        out("cfg: cursor delay is ");
        out_num(cfg::cursor_delay_default());
        out(" ms by default, and a blink goes from ");
        out_num(luabind::caret_blink_min_ms());
        out(" to ");
        out_num(luabind::caret_blink_max_ms());
        out(" ms\r\n");
        return false;
      }
      const bool kept = cfg::set_cursor_delay(delay);
      out("settings: cursor delay ");
      out_num(cfg::cursor_delay());
      out(" ms\r\n");
      if (!kept) out("cfg: the choice lives until the board restarts (there is no key-value store)\r\n");
      return true;
    }
    out("settings: cursor delay ");
    out_num(cfg::cursor_delay());
    out(" ms (this build's default is ");
    out_num(cfg::cursor_delay_default());
    out(")\r\n");
    return true;
  }

  // **`cfg camera idle [<s>]`** (1.1.1, docs/47): when the camera's sensor falls asleep. Zero is «never», and the others are seconds of
  // quiet: it is what the TimerCamera's cell pays when a camera stays on looking at a wall (docs/30, docs/75).
  if (strcmp(words[0], "camera") == 0) {
    if (count >= 2 && strcmp(words[1], "idle") != 0) {
      usage_out("usage: cfg camera idle [0|30|60|120|300]\r\n");
      return false;
    }
    if (count == 3) {
      char* stop = nullptr;
      const long asked = strtol(words[2], &stop, 10);
      if (stop == words[2] || (stop != nullptr && *stop != '\0') || asked < 0 || asked > 65535) {
        usage_out("usage: cfg camera idle [0|30|60|120|300]\r\n");
        return false;
      }
      const bool kept = cfg::set_camera_idle_seconds(static_cast<uint16_t>(asked));
      if (cfg::camera_idle_seconds() != static_cast<uint16_t>(asked)) {
        out("cfg: the camera sleeps after 0, 30, 60, 120 or 300 seconds without being asked\r\n");
        return false;
      }
      out("settings: the camera sleeps after ");
      out_num(cfg::camera_idle_seconds());
      out(" s of quiet");
      if (cfg::camera_idle_seconds() == 0) out(" (never)");
      newline();
      if (!kept) out("cfg: the choice lives until the board restarts (there is no key-value store)\r\n");
      return true;
    }
    const uint32_t seconds = cfg::camera_idle_seconds();
    out("settings: the camera sleeps after ");
    out_num(seconds);
    out(seconds == 0 ? " s (never: the sensor stays on)" : " s of quiet");
    newline();
    out("usage: cfg camera idle [0|30|60|120|300]\r\n");
    return true;
  }

  if (count == 2) {
    // **The app that comes up with the board** (0.119.0): it is checked against the door of the apps, which is what
    // knows whether there is such an app on this board, so a typo is refused here and not discovered at the next
    // restart. `none` is the word that puts the prompt back (docs/30, docs/40).
    if (strcmp(words[0], "home") == 0) {
      // **A band with the name fixed accepts no change, and what is said is the reason** (1.1.22): what the person asks for will not be
      // done at the next start, and a command that says «done» when it is not is worse than one that touches nothing (docs/30, docs/40).
      if (cfg::home_app_is_the_builds()) {
        out("cfg: this board starts ");
        out(cfg::home_default());
        out(" and its store is not asked (`LUNOK_HOME_FIXED`)\r\n");
        return false;
      }
      if (strcmp(words[1], "none") == 0) {
        const bool kept = cfg::set_home_app(nullptr);
        out("settings: home none (the prompt)\r\n");
        if (!kept) out("cfg: the choice lives until the board restarts (there is no key-value store)\r\n");
        return true;
      }
      apps::Entry entry;
      if (!apps::read(words[1], entry)) {
        out("cfg: no app '");
        out(words[1]);
        out("' that runs on this board; `apps` lists what is there\r\n");
        return false;
      }
      // **The name the door gave back**, which carries the `-SD` suffix when the app is the card's copy: the boot has
      // to start the one the person chose and both halves of the door have the same folder name (docs/40).
      const bool kept = cfg::set_home_app(entry.id);
      out("settings: home ");
      out(cfg::home_app());
      newline();
      if (!kept) out("cfg: the choice lives until the board restarts (there is no key-value store)\r\n");
      return true;
    }
    // **The app the panel's settings button opens** (0.189.109, the owner: *«Link the Settings button of the system's drop-down panel
    // with the app <id: settings> If the app is not there nothing happens»*): the same door as the app of the start —the name is checked
    // against the apps of this board, so a typo is refused here and not discovered by a gear that opens nothing— and `none` is the
    // word that says the gear does nothing at all (docs/30, docs/40).
    if (strcmp(words[0], "settings") == 0) {
      if (strcmp(words[1], "none") == 0) {
        const bool kept = cfg::set_settings_app(nullptr);
        out("settings: the gear of the panel opens nothing\r\n");
        if (!kept) out("cfg: the choice lives until the board restarts (there is no key-value store)\r\n");
        return true;
      }
      apps::Entry entry;
      if (!apps::read(words[1], entry)) {
        out("cfg: no app '");
        out(words[1]);
        out("' that runs on this board; `apps` lists what is there\r\n");
        return false;
      }
      const bool kept = cfg::set_settings_app(entry.id);
      out("settings: the gear of the panel opens ");
      out(cfg::settings_app());
      newline();
      if (!kept) out("cfg: the choice lives until the board restarts (there is no key-value store)\r\n");
      return true;
    }
    // **The page that covers the glass** (0.189.150): the same door as the app of the start and the gear —the name is checked
    // against the apps of this board, so a typo is refused where it is typed— and `none` is the word that leaves the screen
    // with no lock at all, which is also what the panel key of Settings does when nothing is chosen (docs/30, docs/40).
    if (strcmp(words[0], "lock") == 0) {
      if (strcmp(words[1], "none") == 0) {
        const bool kept = cfg::set_lock_app(nullptr);
        out("settings: the screen has no lock page\r\n");
        if (!kept) out("cfg: the choice lives until the board restarts (there is no key-value store)\r\n");
        return true;
      }
      apps::Entry entry;
      if (!apps::read(words[1], entry)) {
        out("cfg: no app '");
        out(words[1]);
        out("' that runs on this board; `apps` lists what is there\r\n");
        return false;
      }
      const bool kept = cfg::set_lock_app(entry.id);
      out("settings: the screen locks with ");
      out(cfg::lock_app());
      newline();
      if (!kept) out("cfg: the choice lives until the board restarts (there is no key-value store)\r\n");
      return true;
    }
    // **`cfg lockon on|off`**: the switch of the Privacy tab, which is what makes the page come up at the start and after a
    // sleep and what arms the idle counter (0.189.150, docs/30, docs/60).
    if (strcmp(words[0], "lockon") == 0) {
      bool on = false;
      if (strcmp(words[1], "on") == 0) {
        on = true;
      } else if (strcmp(words[1], "off") != 0) {
        out("cfg: the lock of the screen is on or off\r\n");
        return false;
      }
      const bool kept = cfg::set_lock_on(on);
      out("settings: lock ");
      out(on ? "on" : "off");
      newline();
      if (!kept) out("cfg: the choice lives until the board restarts (there is no key-value store)\r\n");
      return true;
    }
    // **`cfg gpssync on|off`** (0.192.63): the switch of Settings→Clock, which is whether the clock believes the sky. Turning it on also turns
    // the receiver on —a switch that says yes and never asks the time would be a promise not kept— and turning it off does not
    // turn it off, because the module is another thing and a page may be looking at it (docs/30, docs/50).
    if (strcmp(words[0], "gpssync") == 0) {
      if (!gps::available()) {
        out("cfg: this board does not look at the sky\r\n");
        return false;
      }
      bool on = false;
      if (strcmp(words[1], "on") == 0) {
        on = true;
      } else if (strcmp(words[1], "off") != 0) {
        out("cfg: the sky sets the clock or it does not: on or off\r\n");
        return false;
      }
      const bool kept = cfg::set_gps_sync(on);
      if (on) (void)gps::turn_on();
      out("settings: gps sync ");
      out(on ? "on" : "off");
      newline();
      if (!kept) out("cfg: the choice lives until the board restarts (there is no key-value store)\r\n");
      return true;
    }
    // **`cfg sleep on|off`**: the switch of the System tab, which is whether the board powers itself off until its next alarm when
    // nobody has touched it (0.190.5, the owner: *«Where is the option in Settings to turn it off?»*). It is kept, or the answer would not
    // survive the boot that the same policy is about, and `power idle` (a switch of the run) is the other door: this one is what a
    // board remembers (docs/30, docs/60).
    if (strcmp(words[0], "sleep") == 0) {
      bool on = false;
      if (strcmp(words[1], "on") == 0) {
        on = true;
      } else if (strcmp(words[1], "off") != 0) {
        out("cfg: the sleep of the board is on or off\r\n");
        return false;
      }
      const bool kept = cfg::set_sleep_on(on);
      out("settings: sleep ");
      out(on ? "on" : "off");
      newline();
      if (!kept) out("cfg: the choice lives until the board restarts (there is no key-value store)\r\n");
      return true;
    }
    // **`cfg touchwake on|off`**: the third door of a deep sleep —a finger on the glass wakes the board—, which is off by default because
    // hearing a finger means keeping the panel's rail and its touch controller awake for the whole sleep (0.190.16, docs/30, docs/60).
    if (strcmp(words[0], "touchwake") == 0) {
      bool on = false;
      if (strcmp(words[1], "on") == 0) {
        on = true;
      } else if (strcmp(words[1], "off") != 0) {
        out("cfg: the glass of the sleep is on or off\r\n");
        return false;
      }
      const bool kept = cfg::set_wake_on_touch(on);
      out("settings: touch to wake ");
      out(cfg::wake_on_touch() ? "on" : "off");
      newline();
      // **And if this board cannot hear it, it is said once and it is not an error** (0.190.17): the setting is kept like on any other board and the
      // board does nothing with it, which is the difference between ignoring a switch and refusing it (docs/30, docs/50).
      if (!power::can_wake_on_touch()) out("cfg: this board has no glass to wake it, and the setting is kept all the same\r\n");
      if (!kept) out("cfg: the choice lives until the board restarts (there is no key-value store)\r\n");
      return true;
    }
    // **`cfg loglevel debug|info|warn|error`** (0.190.89, the owner: *«Add "Log level" to Settings->System With the log levels, by
    // default Debug (like the log command)»*): the same setting as the row of the System tab, said by the prompt and applied in the same
    // moment; what is not one of the four words is refused and the log stays as it was (docs/30, docs/50).
    if (strcmp(words[0], "loglevel") == 0) {
      pal::LogLevel at = pal::kLogDebug;
      if (!log_level_from_name(words[1], &at)) {
        out("cfg: the log is debug, info, warn or error\r\n");
        return false;
      }
      const bool kept = cfg::set_log_level(words[1]);
      out("settings: the log is ");
      out(cfg::log_level());
      newline();
      if (!kept) out("cfg: the choice lives until the board restarts (there is no key-value store)\r\n");
      return true;
    }
    // **`cfg swbutton on|off`** (0.190.110, the owner: *«Add to Settings->Input a Toggle to enable or disable it "Use software
    // button"»*): the button under the glass, said by the prompt. On, the touch makes one more key of it; off, that area is the page's again
    // (docs/30, docs/50).
    if (strcmp(words[0], "swbutton") == 0) {
      bool on = false;
      if (strcmp(words[1], "on") == 0) {
        on = true;
      } else if (strcmp(words[1], "off") != 0) {
        out("cfg: the button under the glass is on or off\r\n");
        return false;
      }
      const bool kept = cfg::set_software_button(on);
      out("settings: the button under the glass ");
      out(cfg::software_button() ? "on" : "off");
      newline();
      if (!button::software_button_exists()) out("cfg: this case has no button under the glass, and the setting is kept all the same\r\n");
      if (!kept) out("cfg: the choice lives until the board restarts (there is no key-value store)\r\n");
      return true;
    }
    // **`cfg dimidle on|off`** (0.190.118, the owner: *«This one in 1 minute without touching it the screen the backlight goes off and comes back on when
    // they touch the panel»*): the switch of the System tab, said by the prompt. The minute is not touched from here —it is the system's— and turning the
    // switch off with the glass dark turns it back on at once (docs/30, docs/50).
    if (strcmp(words[0], "dimidle") == 0) {
      bool on = false;
      if (strcmp(words[1], "on") == 0) {
        on = true;
      } else if (strcmp(words[1], "off") != 0) {
        out("cfg: the light goes out when nobody looks, on or off\r\n");
        return false;
      }
      const bool kept = cfg::set_dim_when_idle(on);
      if (!on) led::wake_the_light();
      out("settings: the light goes out when nobody looks ");
      out(cfg::dim_when_idle() ? "on" : "off");
      newline();
      if (!led::is_a_backlight()) out("cfg: this board has no light for the glass, and the setting is kept all the same\r\n");
      if (!kept) out("cfg: the choice lives until the board restarts (there is no key-value store)\r\n");
      return true;
    }
    // **`cfg breathe on|off`** (0.190.162, the owner: *«Add a Toggle to the Settings->Battery app that says "Breathe while charging"»*): the
    // same setting as the row of the Battery tab, said by the prompt. The breathing itself is not touched from here —the charger is what says whether there
    // is current and the kernel the one that does it—, so what this line changes is whether the glass does it or not (docs/30, docs/50).
    if (strcmp(words[0], "breathe") == 0) {
      bool on = false;
      if (strcmp(words[1], "on") == 0) {
        on = true;
      } else if (strcmp(words[1], "off") != 0) {
        out("cfg: the glass breathes on a cable, on or off\r\n");
        return false;
      }
      const bool kept = cfg::set_breathe_while_charging(on);
      out("settings: the glass breathes while charging ");
      out(cfg::breathe_while_charging() ? "on" : "off");
      newline();
      if (!led::is_a_backlight()) out("cfg: this board has no light for the glass, and the setting is kept all the same\r\n");
      if (!kept) out("cfg: the choice lives until the board restarts (there is no key-value store)\r\n");
      return true;
    }
    // **`cfg announce on|off`** (0.190.165, the owner: *«a toggle in Settings->System "Announce charge"»*): the picture of the cable when it is plugged in, said
    // by the prompt. The edge is watched by the kernel every two seconds and what this line changes is whether the board shows it (docs/30, docs/50).
    if (strcmp(words[0], "announce") == 0) {
      bool on = false;
      if (strcmp(words[1], "on") == 0) {
        on = true;
      } else if (strcmp(words[1], "off") != 0) {
        out("cfg: the glass says the charge when a cable comes in, on or off\r\n");
        return false;
      }
      const bool kept = cfg::set_announce_charge(on);
      out("settings: the glass says the charge ");
      out(cfg::announce_charge() ? "on" : "off");
      newline();
      if (!kept) out("cfg: the choice lives until the board restarts (there is no key-value store)\r\n");
      return true;
    }
    // **`cfg touchscan on|off`** (0.190.107, the owner: *«add to Settings->Input a toggle that says "Adaptative touch scan"»*): the same
    // setting as the row of the Input tab, said by the prompt and applied to the glass at the same moment. A board with no glass says so and the value
    // is kept all the same (docs/30, docs/50).
    if (strcmp(words[0], "touchscan") == 0) {
      bool on = false;
      if (strcmp(words[1], "on") == 0) {
        on = true;
      } else if (strcmp(words[1], "off") != 0) {
        out("cfg: the scan of the glass is adaptive or at its top speed (on or off)\r\n");
        return false;
      }
      const bool kept = cfg::set_touch_adaptive(on);
      touch::set_adaptive_scan(on);
      out("settings: adaptive touch scan ");
      out(touch::adaptive_scan() ? "on" : "off");
      newline();
      if (!touch::available()) out("cfg: this board has no glass, and the setting is kept all the same\r\n");
      if (!kept) out("cfg: the choice lives until the board restarts (there is no key-value store)\r\n");
      return true;
    }
    // **`cfg backlight on|off` and `cfg backlight <1..max>`** (0.190.106, the owner: *«Add to Settings->System a toggle with "Use backlight" and a
    // drop-down selector with all the possible values of the backlight»*): the same two settings as the rows of the System tab, said by the
    // prompt and applied on the spot —the level goes to the light of the glass and not to a light that says things—. A board with no
    // light declared as a backlight says so and the value is kept all the same (docs/30, docs/50).
    if (strcmp(words[0], "backlight") == 0) {
      if (strcmp(words[1], "on") == 0 || strcmp(words[1], "off") == 0) {
        const bool kept = cfg::set_backlight(strcmp(words[1], "on") == 0);
        led::apply_the_backlight();
        out("settings: the light of the glass is ");
        out(cfg::backlight() ? "on" : "off");
        newline();
        if (!led::is_a_backlight()) out("cfg: this board has no light for the glass, and the setting is kept all the same\r\n");
        if (!kept) out("cfg: the choice lives until the board restarts (there is no key-value store)\r\n");
        return true;
      }
      const long asked = strtol(words[1], nullptr, 10);
      // **The ceiling of a board with no light is two hundred and fifty-five** (0.190.111): the setting is kept on every board —it is a preference and
      // not a promise—, so a board that has no light must not refuse the number a person writes; what it has to say is that there is
      // nothing to light, and that is said below (docs/30, docs/50).
      const long ceiling = (led::max_value() > 0) ? static_cast<long>(led::max_value()) : 255;
      if (asked < 1 || asked > ceiling) {
        out("cfg: the light of the glass is a level from 1 to ");
        out_num(static_cast<uint32_t>(ceiling));
        newline();
        return false;
      }
      const bool kept = cfg::set_backlight_level(static_cast<uint8_t>(asked));
      led::apply_the_backlight();
      out("settings: the light of the glass is at ");
      out_num(cfg::backlight_level());
      newline();
      if (!led::is_a_backlight()) out("cfg: this board has no light for the glass, and the setting is kept all the same\r\n");
      if (!kept) out("cfg: the choice lives until the board restarts (there is no key-value store)\r\n");
      return true;
    }
    // **`cfg nap on|off`**: the waits of the system, spent sleeping or awake (0.190.63, the owner: *«[X] Light sleep instead of wait. Apply
    // lightSleep wherever you can»*). It is the same setting as the row of the Battery tab, and the answer also says what this board does with it:
    // one that does not know how waits as always (docs/30, docs/50).
    if (strcmp(words[0], "nap") == 0) {
      bool on = false;
      if (strcmp(words[1], "on") == 0) {
        on = true;
      } else if (strcmp(words[1], "off") != 0) {
        out("cfg: the nap of the waits is on or off\r\n");
        return false;
      }
      const bool kept = cfg::set_nap_on(on);
      out("settings: light sleep instead of wait ");
      out(cfg::nap_on() ? "on" : "off");
      newline();
      if (!power::can_nap()) out("cfg: this board does not take a light sleep, and the setting is kept all the same\r\n");
      if (!kept) out("cfg: the choice lives until the board restarts (there is no key-value store)\r\n");
      return true;
    }
    // **`cfg bt on|off`**: the Bluetooth keyboard (0.190.180). It is the same setting as the row of Settings, and what it does is open or close the
    // radio for real; **while it is on the board takes no naps**, so the answer says so (docs/30, docs/50, docs/60).
    if (strcmp(words[0], "bt") == 0) {
      bool on = false;
      if (strcmp(words[1], "on") == 0) {
        on = true;
      } else if (strcmp(words[1], "off") != 0) {
        out("cfg: the radio of the board is on or off\r\n");
        return false;
      }
      const bool kept = cfg::set_bt_on(on);
      // **`bluetooth` and not `bluetooth keyboard`** (0.200.14, the owner: *«the messages of cfg and bt give rise to error»*): the switch is of the
      // radio, and since 0.200.10 the radio is also the battery, the console and the beacon —a line that says keyboard makes one think that this is
      // all there is—. And on a board with no glass what it means is said, because the keyboard will not be there (docs/30, docs/50).
      out("settings: bluetooth ");
      out(cfg::bt_on() ? "on" : "off");
      newline();
#if !LUNOK_GLASS
      out("  no glass on this board: it gives the beacon, the console and the battery, and no keyboard\r\n");
#endif
      if (!bt::available()) out("cfg: this board has no radio, and the setting is kept all the same\r\n");
      if (!kept) out("cfg: the choice lives until the board restarts (there is no key-value store)\r\n");
      return true;
    }
    // **`cfg wifi on|off`** (0.190.221, the owner: *«It is quite simple... the same as the cfg/bt cfg/wifi on/off. If you turn the wifi on (you go to "on") it is
    // off at that moment, it is initialised»*): the switch of the wifi radio, the same one as the key of the bar's card. Turning it on
    // means the driver up and the station started —not connected: this system uses the network and lets it go when the work is over— and what
    // is said is what the radio has done and not what it was asked (docs/30, docs/50).
    if (strcmp(words[0], "wifi") == 0) {
      bool on = false;
      if (strcmp(words[1], "on") == 0) {
        on = true;
      } else if (strcmp(words[1], "off") != 0) {
        out("cfg: the wifi radio is on or off\r\n");
        return false;
      }
      const bool kept = cfg::set_wifi_on(on);
      out("settings: wifi radio ");
      out(cfg::wifi_on() ? "on" : "off");
      newline();
      if (!net::available()) out("cfg: this board has no wifi radio, and the setting is kept all the same\r\n");
      if (!kept) out("cfg: the choice lives until the board restarts (there is no key-value store)\r\n");
      return true;
    }
    // **`cfg gps on|off`** (1.0.12, the owner: *«Make the GPS able to keep working in the background … a button like the one of bluetooth and wifi is
    // the way»*): the switch of the receiver, the same one the GPS app and the icon of the bar read. On means that the system
    // reads the sky and writes the position to the card even if no app asks for it, and it is saved like the other keys (docs/30, docs/50).
    if (strcmp(words[0], "gps") == 0) {
      bool on = false;
      if (strcmp(words[1], "on") == 0) {
        on = true;
      } else if (strcmp(words[1], "off") != 0) {
        out("cfg: the gps receiver is on or off\r\n");
        return false;
      }
      const bool kept = cfg::set_gps_on(on);
      out("settings: gps receiver ");
      out(cfg::gps_on() ? "on" : "off");
      newline();
      out("  the position goes to /sd/logs/gps.log with nobody asking: ");
      out(gps::powered() ? "the receiver answers" : "the receiver is dark");
      newline();
      if (!gps::available()) out("cfg: this board has no receiver, and the setting is kept all the same\r\n");
      if (!kept) out("cfg: the choice lives until the board restarts (there is no key-value store)\r\n");
      return true;
    }
    // **`cfg uartwake on|off`**: whether the console at the back wakes the board from its nap (0.190.147). It is the same setting as the `Wake from
    // UART` row of the Battery page, and the answer also says what this board does with it (docs/30, docs/50).
    if (strcmp(words[0], "uartwake") == 0) {
      bool on = false;
      if (strcmp(words[1], "on") == 0) {
        on = true;
      } else if (strcmp(words[1], "off") != 0) {
        out("cfg: wake from the console is on or off\r\n");
        return false;
      }
      const bool kept = cfg::set_uart_wake(on);
      out("settings: wake from the console ");
      out(cfg::uart_wake() ? "on" : "off");
      newline();
      if (!kept) out("cfg: the choice lives until the board restarts (there is no key-value store)\r\n");
      return true;
    }
    // **`cfg lockafter <5|10|15>`**: the minutes without a hand on the board. The three of the list and nothing else, because
    // it is a choice of one page and not a number a person can make up (0.189.150, docs/30, docs/60).
    if (strcmp(words[0], "lockafter") == 0) {
      const int minutes = atoi(words[1]);
      if (!cfg::set_lock_after_minutes(static_cast<uint8_t>(minutes))) {
        out("cfg: lock after is 5, 10 or 15 minutes (now ");
        out_num(cfg::lock_after_minutes());
        out(")\r\n");
        return false;
      }
      out("settings: lock after ");
      out_num(cfg::lock_after_minutes());
      out(" minutes\r\n");
      return true;
    }
    // **The drawing of the logo that comes up with the board** (0.115.0): the word is checked against the moments
    // the splash carries, so a typo is refused here and not discovered at the next restart (docs/30, docs/50).
    if (strcmp(words[0], "boot") == 0) {
      if (!cfg::is_a_boot_word(words[1])) {
        out("cfg: no boot picture '");
        out(words[1]);
        out("'\r\n");
        say_boot_pictures();
        return false;
      }
      const bool kept = cfg::set_boot_splash(words[1]);
      out("settings: boot ");
      out(cfg::boot_splash());
      newline();
      if (!kept) out("cfg: the choice lives until the board restarts (there is no key-value store)\r\n");
      return true;
    }
    // **El calendari de la persona** (0.170.0): the first day of the week, the setting the app of the time zone writes from
    // Lua with the same words —`monday`/`sunday`— so that a person and an app never disagree about what a calendar is
    // (docs/30, docs/60). **The leap day is no longer one of them** (0.192.57): it is counted from the date (docs/60).
    // **I l'hora d'estiu** (0.182.0): the box of the Time zone page has the same setting and the same two words, so the prompt and
    // the app never disagree about whether the board is in summer (docs/30, docs/60).
    if (strcmp(words[0], "dst") == 0) {
      bool on = false;
      if (strcmp(words[1], "on") == 0) {
        on = true;
      } else if (strcmp(words[1], "off") != 0) {
        out("cfg: the hour of summer is on or off\r\n");
        return false;
      }
      const bool kept = cfg::set_dst(on);
      out("settings: dst ");
      out(cfg::dst() ? "on" : "off");
      newline();
      if (!kept) out("cfg: the choice lives until the board restarts (there is no key-value store)\r\n");
      return true;
    }
    if (strcmp(words[0], "week") == 0) {
      uint8_t first = 0;
      if (strcmp(words[1], "monday") == 0) {
        first = 1;
      } else if (strcmp(words[1], "sunday") == 0) {
        first = 7;
      } else {
        out("cfg: a week begins on monday or on sunday\r\n");
        return false;
      }
      const bool kept = cfg::set_week_start(first);
      out("settings: week ");
      out((cfg::week_start() == 7) ? "sunday" : "monday");
      newline();
      if (!kept) out("cfg: the choice lives until the board restarts (there is no key-value store)\r\n");
      return true;
    }
    // **The order of the apps of a home page** (0.189.13): the launcher draws the apps in the order the door gives
    // them, and this switch is the person's word for it to draw them by how many times they have been opened. The setting
    // is read by the page (`sys.settings()`, docs/30) and the counting is the page's own session (docs/75); here it is
    // only the switch, and `cfg` stays the one door that writes a setting of the system.
    if (strcmp(words[0], "sort") == 0) {
      bool on = false;
      if (!cfg::parse_switch(words[1], on)) {
        out("cfg: sort apps by usage is on or off\r\n");
        return false;
      }
      const bool kept = cfg::set_sort_by_usage(on);
      out("settings: sort apps by usage ");
      out(cfg::sort_by_usage() ? "on" : "off");
      newline();
      if (!kept) out("cfg: the choice lives until the board restarts (there is no key-value store)\r\n");
      return true;
    }
    // **The speeds the policy may use** (0.189.107, the owner: *«[X] Frequency scaling allowed: [X] 80Mhz
    // [X] 160Mhz [X] 240Mhz»*): the three steps of this chip and the person's choice of which ones the governor may move
    // between. `cfg freq` says them, `cfg freq 240 off` takes the ceiling down to 160 and `cfg freq all` gives it back; the
    // step that is not allowed is refused here, so a `power cpu 240` that lands on 160 is not a mystery (docs/50, docs/60).
    if (strcmp(words[0], "freq") == 0) {
      char text[12] = {0};
      cfg::freq_text(text, sizeof(text), cfg::freq_mask());
      if (count == 1) {
        out("settings: cpu allows ");
        out(text);
        out(" MHz (the running step is ");
        out_num(power::cpu_mhz());
        out(")\r\n");
        return true;
      }
      if (count == 2 && (strcmp(words[1], "all") == 0 || strcmp(words[1], "auto") == 0)) {
        uint8_t mask = 0;
        cfg::parse_freq(words[1], mask);
        // **Dos i no tres** (0.190.175): el terra i el sostre; el mig el decideix el xip (docs/50, docs/60).
        const bool kept = cfg::set_freq_allowed(80, true) && cfg::set_freq_allowed(240, true);
        cfg::freq_text(text, sizeof(text), cfg::freq_mask());
        out("settings: cpu allows ");
        out(text);
        out(" MHz\r\n");
        if (!kept) out("cfg: the choice lives until the board restarts (there is no key-value store)\r\n");
        return true;
      }
      if (count == 2) {
        uint8_t mask = 0;
        if (!cfg::parse_freq(words[1], mask)) {
          out("cfg: the steps of this board are 80, 160 and 240 MHz, or `all`\r\n");
          return false;
        }
        // **A list takes them all away and leaves these**, which is what a person means with `cfg freq 160` (docs/50).
        for (uint8_t step = 0; step < 3; ++step) {
          const uint32_t mhz = (step == 0) ? power::kIdleMhz : ((step == 1) ? power::kRestingMhz : power::kBusyMhz);
          cfg::set_freq_allowed(mhz, (mask & (1u << step)) != 0);
        }
        cfg::freq_text(text, sizeof(text), cfg::freq_mask());
        out("settings: cpu allows ");
        out(text);
        out(" MHz\r\n");
        return true;
      }
      // `cfg freq <mhz> on|off`
      bool on = false;
      if (!cfg::parse_switch(words[2], on)) {
        out("cfg: freq takes on or off for a step\r\n");
        return false;
      }
      uint8_t mask = 0;
      if (!cfg::parse_freq(words[1], mask)) {
        out("cfg: the steps of this board are 80, 160 and 240 MHz\r\n");
        return false;
      }
      // **A list of two words is a single step**: `cfg freq 80 240 on` means nothing, and it is refused instead of guessing it.
      uint32_t mhz = 0;
      for (uint8_t step = 0; step < 3; ++step) {
        if ((mask & (1u << step)) == 0) continue;
        if (mhz != 0) {
          out("cfg: one step at a time, like `cfg freq 240 off`\r\n");
          return false;
        }
        mhz = (step == 0) ? power::kIdleMhz : ((step == 1) ? power::kRestingMhz : power::kBusyMhz);
      }
      if (mhz == 0 || !cfg::set_freq_allowed(mhz, on)) {
        out("cfg: that would leave the processor with no step at all\r\n");
        return false;
      }
      cfg::freq_text(text, sizeof(text), cfg::freq_mask());
      out("settings: cpu allows ");
      out(text);
      out(" MHz\r\n");
      return true;
    }
    // **The slice of Lua a turn is worth** (0.174.7): the one number that decides how long a finger on the glass and a
    // key of the board wait for the app to give the turn back. It is applied at once —the next turn of the app already
    // uses it— and kept in the store for the next boot, like every other setting of this door (docs/20, docs/75).
    if (strcmp(words[0], "turn") == 0) {
      uint32_t instructions = 0;
      if (!cfg::parse_turn(words[1], instructions)) {
        out("cfg: a turn is ");
        out_num(cfg::turn_default());
        out(" instructions by default, and a slice goes from ");
        out_num(luabind::turn_budget_min());
        out(" to ");
        out_num(luabind::turn_budget_max());
        out("\r\n");
        return false;
      }
      const bool kept = cfg::set_turn_instructions(instructions);
      out("settings: turn ");
      out_num(cfg::turn_instructions());
      out(" instructions per turn\r\n");
      if (!kept) out("cfg: the choice lives until the board restarts (there is no key-value store)\r\n");
      return true;
    }
    // **The memory ceiling of the interpreter** (0.192.94): the number an app may take of the extra memory, which from the 0.192.94 is the only
    // house the interpreter uses —the pages, the sessions and the pictures are there too—. `cfg mem` with nothing reads, `cfg mem auto` goes back
    // to half of what the board gives and `cfg mem 3072` puts three megabytes; the new value rules the next app that starts, because the
    // ceiling is decided when it starts (docs/20, docs/30, docs/75).
    if (strcmp(words[0], "mem") == 0) {
      const uint32_t board_kb = platform().heap_limit_kb();
      uint32_t kb = 0;
      if (!cfg::parse_interpreter_mem(words[1], kb, board_kb)) {
        out("cfg: the interpreter may take ");
        out_num(cfg::interpreter_mem_default_kb(board_kb));
        out(" KB (the half of what this board gives");
        if (board_kb > 0) {
          out(", ");
          out_num(board_kb);
        }
        out("), and `cfg mem <kb>` puts another, never above that\r\n");
        return false;
      }
      const bool kept = cfg::set_interpreter_mem(kb);
      out("settings: the interpreter may take ");
      out_num((kb > 0) ? kb : cfg::interpreter_mem_default_kb(board_kb));
      out(" KB of the extra memory");
      if (kb == 0) out(" (auto)");
      newline();
      if (!kept) out("cfg: the choice lives until the board restarts (there is no key-value store)\r\n");
      return true;
    }
    // **The three times, in minutes and with no translation** (0.190.186, the owner: the help said *«in seconds: five minutes»*, so the door asked for
    // one thing and the text explained another): the three are the five, ten and fifteen of the row of Battery and the same three of `cfg
    // lockafter`, and a person says them in minutes. **The seconds are still accepted** because they are what `cfg.idle` writes from Lua and
    // what those who read the old help already have at their fingertips (docs/30, docs/60).
    if (strcmp(words[0], "idle") == 0) {
      const int asked = atoi(words[1]);
      const int seconds = (asked == 5 || asked == 10 || asked == 15) ? asked * 60 : asked;
      if (seconds != 300 && seconds != 600 && seconds != 900) {
        out("cfg: the board sleeps after 5, 10 or 15 minutes of quiet\r\n");
        return false;
      }
      const bool kept = cfg::set_idle_seconds(static_cast<uint16_t>(seconds));
      out("settings: the board sleeps after ");
      out_num(static_cast<uint32_t>(cfg::idle_seconds() / 60));
      out(" minutes of quiet\r\n");
      if (!kept) out("cfg: the choice lives until the board restarts (there is no key-value store)\r\n");
      return true;
    }
    if (strcmp(words[0], "keyboard") != 0 && strcmp(words[0], "tz") != 0) {
      usage_out(kUsage);
      return false;
    }
    // **The hour of the person** (0.125.0): the chip counts UTC and this is the one number that joins them, because a
    // time clock that says "07:00 to 19:00" has to mean the seven of the person and not the seven of the quartz
    // (docs/30, docs/60). `utc` and `none` put it back to zero, which is a real setting and not a cleared one.
    if (strcmp(words[0], "tz") == 0) {
      int32_t minutes = 0;
      if (strcmp(words[1], "utc") == 0 || strcmp(words[1], "none") == 0) {
        minutes = 0;
      } else if (!cfg::parse_tz(words[1], minutes)) {
        out("cfg: '");
        out(words[1]);
        out("' is not an offset; write +01:00, -03:30 or a number of minutes\r\n");        return false;
      }
      const bool kept = cfg::set_tz_minutes(minutes);
      char text[8] = {0};
      cfg::tz_text(text, sizeof(text), minutes);
      out("settings: tz ");
      out(text);
      newline();
      if (!kept) out("cfg: the choice lives until the board restarts (there is no key-value store)\r\n");
      return true;
    }
    if (!ui::keyboard_select(words[1])) {
      out("cfg: no keyboard '");
      out(words[1]);
      out("'\r\n");
      say_keyboards();
      return false;
    }
    const bool saved = cfg::set_keyboard(ui::keyboard_current());
    out("settings: keyboard ");
    out(ui::keyboard_current());
    newline();
    if (!saved) out("cfg: the choice lives until the board restarts (there is no key-value store)\r\n");
    return true;
  }

  if (count == 1) {
    // **`cfg bt` alone says the switch, which is what anybody asks** (0.200.14, the owner: *«the messages of cfg and bt give room for
    // error»*): without this branch the word falls into the block of the unit and what came out was `cfg: auto, sd or littlefs` and a line of the
    // keyboard — two answers that have nothing to do with what was asked. The other keys already had theirs (~`cfg tz`, `cfg
    // keyboard`, `cfg nap`), and this one did not (docs/30, docs/50).
    if (strcmp(words[0], "bt") == 0) {
      out("settings: bluetooth ");
      out(cfg::bt_on() ? "on" : "off");
      newline();
      if (!bt::available()) {
        out("cfg: this board has no radio, and the setting is kept all the same\r\n");
      } else if (!bt::is_on() && !bt::beacon_on()) {
        out("cfg: the radio is down: bt dev on offers the device side, bt host on listens\r\n");
      }
#if !LUNOK_GLASS
      out("  no glass on this board: it gives the beacon, the console and the battery, and no keyboard\r\n");
#endif
      return true;
    }
    if (strcmp(words[0], "boot") == 0) {
      say_boot_pictures();
      return true;
    }
    // **The hour the person lives in, and whether it is the chip's own** (0.125.0): the offset is the setting and UTC is
    // what the clock counts, and the line says which of the two the glass is showing (docs/30, docs/60).
    if (strcmp(words[0], "tz") == 0) {
      char text[8] = {0};
      cfg::tz_text(text, sizeof(text), cfg::tz_minutes());
      out("settings: tz ");
      out(text);
      out((cfg::tz_minutes() == 0) ? " (the clock counts UTC)\r\n" : "\r\n");
      return true;
    }
    // **The app that comes up with the board, and what this board's build says** (0.119.0): the two numbers are the
    // setting and its default, because the person wants to know whether they are looking at what they chose or at
    // what the board came with (docs/30, docs/40).
    if (strcmp(words[0], "home") == 0) {
      out("settings: home ");
      out((cfg::home_app()[0] != '\0') ? cfg::home_app() : "none");
      out(" (this board's default is ");
      out((cfg::home_default()[0] != '\0') ? cfg::home_default() : "none");
      out(")\r\n");
      return true;
    }
    // **The app of the gear button of the settings, and what this build says** (0.189.109): the two answers a person wants to tell apart, like the
    // app of the start (docs/30, docs/40).
    if (strcmp(words[0], "settings") == 0) {
      out("settings: the gear of the panel opens ");
      out((cfg::settings_app()[0] != '\0') ? cfg::settings_app() : "none");
      out(" (this board's default is ");
      out(cfg::settings_default());
      out(")\r\n");
      return true;
    }
    // **How much stillness before the sleep** (0.190.9, the owner: *«add a time selector for the idle of settings->battery (to do the
    // DeepSleep)»*): the seconds of the three the page offers, with the one that stands marked, and the number the policy reads
    // before turning the board off (docs/30, docs/60).
    if (strcmp(words[0], "idle") == 0) {
      out("settings: idle sleep after ");
      out_num(cfg::idle_seconds());
      out(" s (this build's default is ");
      out_num(cfg::idle_default());
      out(")\r\n");
      return true;
    }
    // **The lock of the screen, the three things** (0.189.150): the page, the switch and the minutes, with the default of
    // this build beside the page for the reason `cfg home` says it (docs/30, docs/40).
    if (strcmp(words[0], "lock") == 0) {
      out("settings: the screen locks with ");
      out((cfg::lock_app()[0] != '\0') ? cfg::lock_app() : "none");
      out(" (this board's default is ");
      out(cfg::lock_default());
      out("), lock ");
      out(cfg::lock_on() ? "on" : "off");
      out(", after ");
      out_num(cfg::lock_after_minutes());
      out(" minutes\r\n");
      return true;
    }
    if (strcmp(words[0], "gpssync") == 0) {
      out("settings: gps sync ");
      out(cfg::gps_sync() ? "on" : "off");
      newline();
      return true;
    }
    if (strcmp(words[0], "lockon") == 0) {
      out("settings: lock ");
      out(cfg::lock_on() ? "on" : "off");
      newline();
      return true;
    }
    if (strcmp(words[0], "lockafter") == 0) {
      out("settings: lock after ");
      out_num(cfg::lock_after_minutes());
      out(" minutes\r\n");
      return true;
    }
    if (strcmp(words[0], "keyboard") == 0) {
      out("settings: keyboard ");
      out(ui::keyboard_current());
      newline();
      say_keyboards();
      return true;
    }
    // **El sostre de l'intèrpret, i el que mana si no s'hi ha dit res** (0.192.94): the number an app may take and the half that this board
    // gives by itself, which is the two a person wants to tell apart —like the app of the start and its default— (docs/20, docs/75).
    if (strcmp(words[0], "mem") == 0) {
      const uint32_t board_kb = platform().heap_limit_kb();
      const uint32_t chosen = cfg::interpreter_mem_kb();
      out("settings: the interpreter may take ");
      out_num((chosen > 0) ? chosen : cfg::interpreter_mem_default_kb(board_kb));
      out(" KB of the extra memory");
      if (chosen == 0) out(" (auto: the half of what the board gives)");
      newline();
      return true;
    }
    // **The slice of a turn, and the default of this build** (0.174.7): the two numbers a person wants to tell apart,
    // like the home app and its default (docs/20, docs/75).
    if (strcmp(words[0], "turn") == 0) {
      out("settings: turn ");
      out_num(cfg::turn_instructions());
      out(" instructions per turn (this build's default is ");
      out_num(cfg::turn_default());
      out(")\r\n");
      return true;
    }
    // **The calendar, read in the same words it is written** (0.170.0).
    if (strcmp(words[0], "sort") == 0) {
      out("settings: sort apps by usage ");
      out(cfg::sort_by_usage() ? "on" : "off");
      newline();
      return true;
    }
    if (strcmp(words[0], "dst") == 0) {
      out("settings: dst ");
      out(cfg::dst() ? "on" : "off");
      newline();
      return true;
    }
    if (strcmp(words[0], "week") == 0) {
      out("settings: week ");
      out((cfg::week_start() == 7) ? "sunday" : "monday");
      newline();
      return true;
    }
    // **The leap day is not a setting** (0.192.57): a finger that still asks for it —or an app from before— finds a sentence
    // that says so, and not the «auto, sd or littlefs» of the door below, which would be an answer to another question (docs/30).
    if (strcmp(words[0], "leap") == 0) {
      out("cfg: the leap day is not a setting; it is counted from the date\r\n");
      return false;
    }
    if (!cfg::set_unit(words[0])) {
      // The reason is named: a person who asked for the card needs to know whether the
      // word was wrong or the card is missing.
      if (strcmp(words[0], "sd") == 0) {
        out("cfg: there is no card\r\n");
      } else if (strcmp(words[0], "littlefs") == 0) {
        out("cfg: the flash is not mounted\r\n");
      } else {
        out("cfg: auto, sd or littlefs\r\n");
        say_keyboards();
      }
      return false;
    }
  }

  if (cfg::unit()[0] == '\0') {
    out("settings: nowhere (neither the flash nor a card)\r\n");
    out("  keyboard: ");
    out(ui::keyboard_current());
    newline();
    out("  idle sleep after: ");
  out_num(cfg::idle_seconds());
  out(" s\r\n");
  out("  cursor delay: ");
    out_num(cfg::cursor_delay());
    out(" ms\r\n");
    out("  home: ");
    out((cfg::home_app()[0] != '\0') ? cfg::home_app() : "none");
    newline();
    return true;
  }
  out("settings: ");
  out(cfg::unit());
  out(" (asked for ");
  out(cfg::preference());
  out(")\r\n");
  // **And the floor of the apps, which is this same choice** (0.190.8): one setting and one line, because two rows for the same
  // question are two answers that can disagree —and a flash is where the data of the apps is lost— (docs/30, docs/70).
  out("  the data of the apps: ");
  out((cfg::unit()[0] != '\0') ? (strcmp(cfg::unit(), "sd") == 0 ? "the card (/sd/data)\r\n" : "the flash (/littlefs/data)\r\n")
                                : "nowhere\r\n");
  out("  keyboard: ");
  out(ui::keyboard_current());
  newline();
  out("  boot: ");
  out(cfg::boot_splash());
  newline();
  out("  home: ");
  out((cfg::home_app()[0] != '\0') ? cfg::home_app() : "none");
  newline();
  out("  week: ");
  out((cfg::week_start() == 7) ? "sunday" : "monday");
  newline();
  out("  sort apps by usage: ");
  out(cfg::sort_by_usage() ? "on" : "off");
  newline();
  out("  turn: ");
  out_num(cfg::turn_instructions());
  out(" instructions of Lua\r\n");
  // **And the blinking of the cursor, which belongs to every cursor of the system** (0.189.34): one number for the box of one line,
  // the box of several lines and the terminal of the shell, said here so a person sees the one the board is using (docs/30).
  out("  cursor delay: ");
  out_num(cfg::cursor_delay());
  out(" ms\r\n");
  char dir[64];
  if (cfg::dir_for_app(dir, sizeof(dir), "<id>")) {
    out("  an app's: ");
    out(dir);
    newline();
  }
  // **Where the apps that are installed end up**: `repo install` downloads them to `apps/` of the disk above, and the
  // system looks for them on the card first and on the flash after (0.86.0, docs/40, docs/70).
  out("  apps install into: ");
  out((strcmp(cfg::unit(), "sd") == 0) ? "/sd/apps" : "/littlefs/apps");
  newline();
  return true;
}

// `lua`: the prompt becomes the interpreter. It is the same state an app gets —the
// whole API of docs/30, the same ceiling, the same ground—, one line at a time and
// with the kernel still turning between lines, so the button, the light and the
// alarms keep working while somebody programs (docs/30).
// **`lua --attach <code | file>`** (0.200.5): the chunk runs **inside the VM of the app that is in front**, which is the state
// the prompt would only get by starting one of its own —and the page of an app is only in that one—. Un app arrencada i el
// what is written there is what a finger would do: `ui.tree()` to see what is there, `ui.tap(x, y)` and `ui.poke(c, 'click')` to
// press it (docs/30).
//
// **The code is a path if it starts with `/` or ends in `.lua`**, and if not it is code. A path is read and what runs is the
// whole file, which is what a script of ten lines needs (docs/30, docs/70).
bool attach_and_run(const char* rest) {
  while (*rest == ' ') ++rest;
  if (*rest == '\0') {
    error_out("usage: lua --attach <code | file>\r\n");
    return false;
  }
  // **The app must have been sent to the back** (`run <id> &`), which is what leaves the console at this prompt: an app with the
  // console hooked takes the lines and the one from here would never arrive (docs/30).
  if (!app_running()) {
    error_out("lua --attach needs an app in front: `run <id> &` (docs/30)\r\n");
    return false;
  }
  if (!app_detached()) {
    error_out("that app has this console: `run <id> &` keeps the prompt (docs/30)\r\n");
    return false;
  }
  // **What the chunk says goes to this console** (0.200.5): an app sent to the back sends its `print` to the log —which is right
  // for an app and wrong for a person who has just typed a line and is waiting for the answer—, so while the
  // chunk lasts the output of the app is that of the prompt and everything that is not visible from the game goes to paper. It comes back as it was on the way out,
  // and if the chunk fails the reason is also read here (docs/30).
  struct Console {
    Console() { luabind::set_console_attached(true); }
    ~Console() { luabind::set_console_attached(!app_detached()); }
  };
  const Console to_this_prompt;
  const size_t len = strlen(rest);
  const bool a_file = (*rest == '/') || (len > 4 && strcmp(rest + len - 4, ".lua") == 0);
  if (!a_file) {
    const bool ok = luabind::eval(rest, len);
    newline();  // the prompt starts on a new line and does not eat what the chunk has said (docs/30)
    return ok;
  }
  // **The file is asked for its size** (0.200.5, the owner: *«if it is dynamic memory you have the space you need»*): a script
  // someone writes to the card has no reason to fit in the block of `run` —which is that of an app—, so what is reserved is the
  // what the file says and no more, with a ceiling so a path of a strange card does not eat the memory of the page (docs/30,
  // docs/70).
  hal::Stat info;
  if (!vfs::stat(rest, info) || info.type != hal::NodeType::kFile || info.size == 0) {
    error_out("lua: cannot read ");
    error_out(rest);
    error_out("\r\n");
    return false;
  }
  if (info.size > kAttachCap) {
    error_out("lua: that file is too big to run here\r\n");
    return false;
  }
  char* text = static_cast<char*>(malloc(info.size + 1));
  if (text == nullptr) {
    error_out("lua: no memory for the file\r\n");
    return false;
  }
  size_t size = 0;
  if (!vfs::read_file(rest, text, info.size, size) || size == 0) {
    free(text);
    error_out("lua: cannot read ");
    error_out(rest);
    error_out("\r\n");
    return false;
  }
  text[size] = '\0';
  const bool ok = luabind::eval(text, size);
  free(text);
  newline();
  return ok;
}

bool command_lua(const char* rest = nullptr) {
  // **The door of the app** (0.200.5): `--attach` does not start any interpreter, it enters the one that is already there.
  if (rest != nullptr) {
    while (*rest == ' ') ++rest;
    if (strncmp(rest, "--attach", 8) == 0) return attach_and_run(rest + 8);
    if (*rest != '\0') {
      error_out("usage: lua [--attach <code | file>]\r\n");
      return false;
    }
  }
  if (g_lua) return true;
  luabind::Boot boot;
  boot.board = platform().id();
  boot.version = kVersion;
  boot.emulator = platform().emulator();
  // A session is a band of its own: `fs.data()` is `/data/lua`, and an alarm it arms
  // has no app to be run from once the session is closed. That is what a prompt is
  // (docs/40).
  boot.app_id = "lua";
  boot.app_title = "lua";
  boot.app_version = kVersion;
  const size_t limit = the_ceiling_of_the_interpreter();
  // **Opening an app, measured**: the interpreter comes up and the chunk is compiled here, so what a person expects
  // after pressing a cell is this row and not the meter of the app, which is not running yet (docs/30, docs/75).
  bool the_interpreter;
  {
    meter::Scope metering(meter::kAppStart);
    the_interpreter = luabind::start(boot, limit);
  }
  if (!the_interpreter) {
    error_out("cannot start the interpreter\r\n");
    return false;
  }
  // The app is measured on its own from here (docs/30).
  meter::note_app_start(boot.app_id);
  g_lua = true;
  ui::attach();  // the session is an app too, and it draws on a view of its own (docs/30)
  bar::title("lua");
  out("lua: one line at a time, the whole API (docs/30). `exit` or Ctrl+D leaves.\r\n");
  return true;
}

// One line of the session. `exit` is the way out and it is checked before the line
// reaches the interpreter, because a bare word would not even compile (docs/30).
bool lua_line(const char* line) {
  if (strcmp(line, "exit") == 0 || strcmp(line, "quit") == 0 ||
      strcmp(line, ".exit") == 0) {
    // What a session took goes with it, light included: a light left on by a
    // prompt nobody is at is the energy this system does not spend (docs/30,
    // docs/75).
    return leave_lua();
  }
  return luabind::eval(line, strlen(line));
}

bool execute(char* line) {
  while (*line == ' ') ++line;
  // The shell asked which app to use: this line is the answer, not a command.
  if (g_choosing) return answer_choice(line);
  size_t len = strlen(line);
  while (len > 0 && (line[len - 1] == ' ' || line[len - 1] == '\t')) {
    line[--len] = '\0';
  }
  if (*line == '\0') return true;

  // **A line that ends with `&` asks for the background** (0.160.0): the command starts and the prompt comes back at
  // once, with its three streams —the lines in, the answers out, the complaints out— detached from this console. It
  // is **only an app** that can go there: every other command of this shell is over before a person could type the
  // next one, so a `&` on one of them is said out loud and not obeyed in silence (docs/30).
  bool background = false;
  if (len > 0 && line[len - 1] == '&') {
    line[--len] = '\0';
    while (len > 0 && (line[len - 1] == ' ' || line[len - 1] == '\t')) {
      line[--len] = '\0';
    }
    background = true;
  }
  if (*line == '\0') return true;
  const bool starts_an_app = (strncmp(line, "run", 3) == 0 && (line[3] == '\0' || line[3] == ' ')) ||
                             (strncmp(line, "open", 4) == 0 && (line[4] == '\0' || line[4] == ' '));
  if (background && !starts_an_app) {
    error_out("only an app goes to the background: `run <id> &`\r\n");
    return false;
  }

  // Inside a session the prompt is the interpreter and nothing else: `apps` is a
  // Lua expression there, and the way out is `exit` (docs/30).
  if (g_lua) return lua_line(line);

  // **`exit` and `logout` close the session of the console** (0.158.0, asked for by the owner): they are one verb
  // with two names —a serial session is a session and a person types whichever their habits give them— and what
  // they close is the prompt and not the board. `exit` inside the interpreter is the one of `lua_line`, above: a
  // session of Lua is a smaller thing and it ends before this line is reached (docs/30, docs/50).
  //
  // **And in a session of an app they close that session** (0.159.0): the app asked for a shell and `exit` is how a
  // shell is left, so the door is its own. The block is not given back here —the caller is running inside it— so the
  // line is marked and `session_write` closes it when the command has returned (docs/30).
  if (strcmp(line, "exit") == 0 || strcmp(line, "logout") == 0) {
    if (g_sink != 0) {
      if (Session* session = session_of(g_sink)) session->close_asked = true;
      return true;
    }
    return close_console_session();
  }

  // **`help` with a command is the lines of that command**: `help repo` is the three lines of `repo`, and a word
  // that is the beginning of a command is not the command (0.88.1, docs/30).
  if (strncmp(line, "help", 4) == 0 && (line[4] == '\0' || line[4] == ' ')) {
    // **The words of the question, as they were typed and with one space between them**: `help repo install` asks for
    // the one line of `repo install`, and a run of spaces is not another command (0.88.1, docs/30).
    char asked[64];
    size_t used = 0;
    for (const char* c = line + 4; *c != '\0' && used + 1 < sizeof(asked); ++c) {
      if (*c == ' ') {
        if (used == 0) continue;                  // the air before the first word and after the last one is not a word
        if (asked[used - 1] == ' ') continue;     // a run of spaces is one space
        asked[used++] = ' ';
        continue;
      }
      asked[used++] = *c;
    }
    if (used > 0 && asked[used - 1] == ' ') --used;
    asked[used] = '\0';
    print_help((used > 0) ? asked : nullptr);
    return true;
  }
  if (strcmp(line, "?") == 0) {
    print_help(nullptr);
    return true;
  }
  if (strcmp(line, "version") == 0) {
    print_version();
    return true;
  }
  if (strcmp(line, "caps") == 0) {
    print_caps();
    return true;
  }
  if (strcmp(line, "mem") == 0) {
    print_mem();
    return true;
  }
  // **The Bluetooth keyboard, from the prompt** (0.190.179, the owner: *«add bluetooth to the project, let's do an experiment»*): the
  // radio is the one part of this system that has no page and no app, and the prompt is the way to turn it on, see whether a phone has
  // found it, and write into it without a keyboard that works yet (docs/30, docs/50).
  //
  //   bt                 what this board knows about the radio, in a line
  //   bt on [name]       offer the keyboard under that name (lunokOS by default)
  //   bt off             stop offering it and give the memory back
  //   bt type <text>     write that text into the device on the other end
  // **Bluetooth, with its two ends apart** (0.190.192, the owner: *«if I set bt on I only see the keyboard … Let's do it right: bt dev on/off,
  // bt dev keyboard on/off, bt dev mouse on/off, bt host on/off, bt host pair <num>»*). The radio of this board has two ends and they are
  // not the same thing: **`dev`** is what this board *is* for somebody else —a keyboard— and **`host`** is what it *listens to*
  // —somebody else's keyboard and mouse—. Before there was a single `bt on` that mixed them, and what came out was a keyboard that said nothing
  // about the other half (docs/30, docs/50).
  //
  //   bt                       the two ends, in a few lines
  //   bt dev [on|off]          this board as a device, whatever it offers
  //   bt dev keyboard on|off   and the keyboard on its own
  //   bt dev mouse on|off      and a mouse of its own (not written yet: it says so)
  //   bt host [on|off]         this board as a host: the radio up and nothing offered
  //   bt host scan [seconds]   who is there
  //   bt host pair <n>         stay with one of them
  //   bt host reconnect        go back to the one that was paired here
  //   bt host forget           forget the bonds
  //   bt type <text>           write into the device on the other end
  if (strncmp(line, "bt", 2) == 0 && (line[2] == '\0' || line[2] == ' ')) {
    char words[5][kWordCap];
    size_t count = 0;
    if (!read_words(line + 2, words, 5, count)) return false;
    char buf[kPrintCap];

    // **On this end the radio is not a keyboard: it is a source of sound** (0.200.75): Bluedroid and the A2DP have nothing to do with the
    // NimBLE of the keyboard, so the words of this command are different ones and they are dispatched apart (docs/30, docs/50).
    if (a2dp::is_the_bluetooth_radio()) {
      return the_a2dp_words(words, count);
    }

    // ---- the state of the two ends, which is what `bt` alone asks for ----
    if (count == 0 || strcmp(words[0], "status") == 0) {
      say_the_bt_status();
      return true;
    }

    // **`bt on` turns nothing on** (0.190.194, the owner: *«bt on turns on neither dev nor host, they have to be enabled by hand each one»*): the radio has
    // two ends and turning it on is a decision of each one —be a keyboard for somebody, or listen to somebody—, so what this word
    // does is say the two there are (docs/30).
    if (strcmp(words[0], "on") == 0) {
      out("bluetooth: this board has two ends and each one is asked for itself:\r\n");
      out("  bt dev on    offer this board as a keyboard and a mouse\r\n");
      out("  bt host on   listen to somebody else's keyboard or mouse\r\n");
      return true;
    }
    // **And `bt off` turns both off** (the owner: *«bt off turns it all off … If both dev and host are set to off, bt has to be off»*).
    if (strcmp(words[0], "off") == 0) {
      bt::stop();
      bt::host_off();
      out("bluetooth: off\r\n");
      return true;
    }

    // ---- the device: what this board is for somebody else ----
    //
    // **One word to turn it on and one to turn it off** (0.191.0, the owner: *«take `bt dev <device> on/off` out, make it bt dev on/off and they are
    // always published both»*): there used to be `bt dev keyboard|mouse|both on|off` because the board chose what it published, and now it publishes
    // always the keyboard and the mouse —a single map, the one of the two reports with their IDs—, so what was left was a choice that
    // changed nothing and that, on top, was paid for by erasing the bond of the other end (docs/30, docs/50). What does stay is the pointer, which
    // are the two commands that say whether a report really comes out.
    if (strcmp(words[0], "dev") == 0) {
      const char* which = (count > 1) ? words[1] : nullptr;
      if (which == nullptr) {
        // **The table of the states, and the commands below** (0.200.14, the owner: *«I want a bt dev that says which are active and which are not»*): what
        // a person wants from `bt dev` is what this board has *now*, and what is off is there too; the list of what can be done no longer
        // has to act as an inventory (docs/30, docs/50).
        say_the_bt_status();
        // **What this end can be, whole** (0.196.1, the owner: *«the help is out of date about the bt dev and bt itself too»*):
        // the list was two lines that named the pointer and nothing else, so the beacon, the battery and the console existed and did not
        // appear anywhere. It is the same list `help bt` gives, in one line each (docs/30, docs/50).
#if LUNOK_GLASS
        out("  bt dev on|off                 offer this board (a keyboard and a mouse), or take it away\r\n");
#else
        // **Without glass there is no keyboard or mouse to offer** (0.200.14): the device end still comes up —and the pointer commands still
        // move the other side's cursor, which is a console order and not a page—, but saying «a keyboard and a mouse» on a board that
        // has none would be the other half truth (docs/30, docs/50).
        out("  bt dev on|off                 bring this board's device end up (no glass here: no keyboard and no mouse)\r\n");
#endif
        out("  bt dev move <dx> <dy>|click   try the pointer on the other side\r\n");
        out("  bt dev beacon on|off|<uuid>   be an iBeacon instead: four numbers in the air and no link\r\n");
        out("  bt dev battery on|off         the battery level, readable and notified (0x180F, 0x2A19)\r\n");
        out("  bt dev console on|off         the shell of this system over BLE, the same the serial shows\r\n");
        out("  bt dev forget                 forget the other side (and remove it from its list too)\r\n");
        return true;
      }
      if (strcmp(which, "on") == 0) {
        if (!bt::available()) {
          out("bluetooth: this board has no radio\r\n");
          return true;
        }
        // **A legacy advertise is a single content** (0.194.0): the beacon and the keyboard cannot be in the air at once, and what
        // is not done is take the beacon away without saying it (docs/30, docs/50).
        if (bt::beacon_on()) {
          out("bluetooth: the beacon holds the air (bt dev beacon off puts the keyboard back)\r\n");
          return true;
        }
        if (!bt::start(nullptr)) {
          out("bluetooth: the radio did not come up, and the reason is in the log\r\n");
          return true;
        }
        snprintf(buf, sizeof(buf), "bluetooth: this board offers %s as \"%s\"\r\n", device_phrase(), bt::name());
        out(buf);
        out("  the waits of this board are spent awake while it is on\r\n");
        return true;
      }
      if (strcmp(which, "off") == 0) {
        bt::stop();
        out("bluetooth: this board offers nothing\r\n");
        return true;
      }
      // **Forgetting the other end** (0.191.2): a host keeps the report map it read when it paired, so the map this
      // board publishes since 0.191.0 only reaches it if the bond is made again. This erases the bonds of this end and closes
      // the link; **the half of the other end belongs to a person** —taking the device off the list— and the answer says it (docs/50).
      if (strcmp(which, "forget") == 0) {
        if (!bt::available()) {
          out("bluetooth: this board has no radio\r\n");
          return true;
        }
        bt::forget_the_device();
        out("bluetooth: this board forgot the other side and is offering itself again\r\n");
        out("  remove it from the other side's list too, or it keeps the map it read when it paired\r\n");
        return true;
      }
      // ---- the battery and the console, over BLE (0.196.0) ----
      //
      // **Two services of the radio that can be opened and closed** (the owner: *«Add to bt dev battery on/off to notify the battery»* and
      // *«bt dev console on/off to expose the system shell (the same that is seen via serial, but over ble)»*). The one of the battery is
      // the Battery Service of Bluetooth and the one of the console the Nordic UART Service, which is what the BLE terminal apps of a
      // phone speak. **Both need this board to be pairable**, so if the device is off it is turned on and it is said
      // (docs/30, docs/50).
      //
      //   bt dev battery [on|off]    the level, readable and notified
      //   bt dev console [on|off]    the shell of the system over BLE: you write there and it answers
      if (strcmp(which, "battery") == 0) {
        if (!bt::available()) {
          out("bluetooth: this board has no radio\r\n");
          return true;
        }
        if (count == 2) {
          out(bt::battery_on_now() ? "bluetooth: the battery service is on\r\n" : "bluetooth: the battery service is off\r\n");
          out("  bt dev battery on|off  makes the level readable and notified (Battery Service, 0x180F)\r\n");
          return true;
        }
        if (strcmp(words[2], "on") == 0) {
          // **Without a device there is nothing to connect to**: a service that nobody can reach is a switch that does nothing, so
          // the device end is turned on as `bt dev on` does (docs/30, docs/50).
          if (!bt::is_on() && !bt::beacon_on()) {
            if (!bt::start(nullptr)) {
              out("bluetooth: the radio did not come up, and the reason is in the log\r\n");
              return true;
            }
            snprintf(buf, sizeof(buf), "bluetooth: this board offers %s as \"%s\" (the service needs it)\r\n", device_phrase(),
                     bt::name());
            out(buf);
          }
          if (!bt::battery_on()) {
            out("bluetooth: the battery service did not come up, and the reason is in the log\r\n");
            return true;
          }
          out("bluetooth: the battery service is on: the level is readable and it is notified when it changes\r\n");
          return true;
        }
        if (strcmp(words[2], "off") == 0) {
          bt::battery_off();
          out("bluetooth: the battery service is off: the level reads zero\r\n");
          return true;
        }
        usage_out("usage: bt dev battery [on|off]\r\n");
        return false;
      }
      if (strcmp(which, "console") == 0) {
        if (!bt::available()) {
          out("bluetooth: this board has no radio\r\n");
          return true;
        }
        if (count == 2) {
          out(bt::console_on_now() ? "bluetooth: the console is on the air\r\n" : "bluetooth: the console is off the air\r\n");
          out("  bt dev console on|off  the shell of this system over BLE: you write into it and it answers\r\n");
          return true;
        }
        if (strcmp(words[2], "on") == 0) {
          if (!bt::is_on() && !bt::beacon_on()) {
            if (!bt::start(nullptr)) {
              out("bluetooth: the radio did not come up, and the reason is in the log\r\n");
              return true;
            }
            snprintf(buf, sizeof(buf), "bluetooth: this board offers %s as \"%s\" (the console needs it)\r\n", device_phrase(),
                     bt::name());
            out(buf);
          }
          if (!bt::console_on()) {
            out("bluetooth: the console did not come up, and the reason is in the log\r\n");
            return true;
          }
          out("bluetooth: the console is on the air: pair it and write into it (Nordic UART Service)\r\n");
          out("  what you see on the serial port is what comes back, and what you write is a line of this prompt\r\n");
          return true;
        }
        if (strcmp(words[2], "off") == 0) {
          bt::console_off();
          out("bluetooth: the console is off the air\r\n");
          return true;
        }
        usage_out("usage: bt dev console [on|off]\r\n");
        return false;
      }
      // ---- the iBeacon (0.194.0) ----
      //
      // **Another content for the same announce** (the owner: *«can you integrate this (iBeacon) into ble dev? `ble dev beacon on`»*): what
      // the phone looks for to place the board in space. The four numbers are the usual ones —proximity UUID, `major`, `minor` and the
      // signal calibrated at one metre— and the format is Apple's, which is what `ble_ibeacon_set_adv_data` does on the side of the chip
      // (docs/50).
      //
      //   bt dev beacon                       what is in the air right now, and with which numbers
      //   bt dev beacon on                    put it in the air (the keyboard steps aside while it lasts)
      //   bt dev beacon off                   take it away, and the keyboard comes back if it was on
      //   bt dev beacon <uuid> [<major> [<minor>]]  change the identity, and restart it if it was on
      //   bt dev beacon power <dbm>           the RSSI it is expected to give at one metre
      if (strcmp(which, "beacon") == 0) {
        if (!bt::available()) {
          out("bluetooth: this board has no radio\r\n");
          return true;
        }
        char said[96];
        if (count == 2) {
          snprintf(said, sizeof(said), "bluetooth: the beacon is %s\r\n", bt::beacon_on() ? "in the air" : "off");
          out(said);
          snprintf(said, sizeof(said), "  uuid %s, major %u, minor %u, %d dBm at one metre\r\n",
                   bt::beacon_uuid_text(bt::beacon_uuid()), static_cast<unsigned>(bt::beacon_major()),
                   static_cast<unsigned>(bt::beacon_minor()), static_cast<int>(bt::beacon_power()));
          out(said);
          out("  bt dev beacon on|off|<uuid> [<major> [<minor>]]|power <dbm>\r\n");
          return true;
        }
        if (strcmp(words[2], "off") == 0) {
          bt::beacon_stop();
          out("bluetooth: the beacon is gone from the air");
          out(bt::is_on() ? ", and the keyboard and the mouse are back\r\n" : "\r\n");
          return true;
        }
        // **The new identity is tried before touching anything**: a UUID that is not one leaves the beacon as it was, close to the lesson of
        // 0.193.1 —a command that says yes and does nothing is worse than one that says no (docs/30).
        uint8_t uuid[16];
        memcpy(uuid, bt::beacon_uuid(), sizeof uuid);
        uint16_t major = bt::beacon_major();
        uint16_t minor = bt::beacon_minor();
        int8_t power = bt::beacon_power();
        // **`on` changes no number: it starts the ones there already are** (0.194.0).
        if (strcmp(words[2], "power") == 0) {
          if (count < 4) {
            usage_out("usage: bt dev beacon power <dbm>\r\n");
            return false;
          }
          const int dbm = atoi(words[3]);
          if (dbm < -126 || dbm > 20) {
            out("bluetooth: the calibrated power of a beacon is -126 to 20 dBm\r\n");
            return true;
          }
          power = static_cast<int8_t>(dbm);
        } else if (strcmp(words[2], "on") != 0) {
          if (!bt::beacon_uuid_from_text(words[2], uuid)) {
            out("bluetooth: that is not a UUID (32 hexadecimal digits, the dashes are free)\r\n");
            return true;
          }
          if (count > 3) major = static_cast<uint16_t>(atoi(words[3]));
          if (count > 4) minor = static_cast<uint16_t>(atoi(words[4]));
        }
        if (!bt::beacon_start(uuid, major, minor, power)) {
          out("bluetooth: the beacon did not come up, and the reason is in the log\r\n");
          return true;
        }
        snprintf(said, sizeof(said), "bluetooth: a beacon in the air: major %u, minor %u\r\n",
                 static_cast<unsigned>(major), static_cast<unsigned>(minor));
        out(said);
        out("  uuid ");
        out(bt::beacon_uuid_text(uuid));
        out(" (a phone reads it as a place, and nothing connects to it)\r\n");
        return true;
      }
      // **The pointer, tried from the prompt**: a movement and a click are the two things a person can see on the other device, so
      // they are the proof that tells a link apart from a pad that sends nothing (docs/30, docs/50).
      if (strcmp(which, "move") == 0) {
        if (count < 4) {
          out("bluetooth: bt dev move <dx> <dy>\r\n");
          return true;
        }
        if (!bt::connected()) {
          out("bluetooth: nobody is connected, so there is nowhere to move\r\n");
          return true;
        }
        const int dx = atoi(words[2]);
        const int dy = atoi(words[3]);
        // **The report of a mouse is a hundred and twenty-seven either way**: a larger movement has to be done in pieces, and what is done here is to say it
        // instead of letting the sign overflow (docs/50).
        if (dx < -127 || dx > 127 || dy < -127 || dy > 127) {
          out("bluetooth: a report carries -127 to 127; ask for it in more than one move\r\n");
          return true;
        }
        if (bt::move(static_cast<int8_t>(dx), static_cast<int8_t>(dy))) {
          snprintf(buf, sizeof(buf), "bluetooth: moved by %d, %d\r\n", dx, dy);
        } else {
          snprintf(buf, sizeof(buf), "bluetooth: the movement did not go out (%s)\r\n",
                   bt::reports_enabled() ? (!bt::reports_enabled("mouse") ? "the other side has not asked for the mouse report"
                                                                        : "the report did not leave")
                                         : "the other side has not asked for the reports yet");
        }
        out(buf);
        return true;
      }
      if (strcmp(which, "click") == 0) {
        if (!bt::connected()) {
          out("bluetooth: nobody is connected, so there is nothing to click\r\n");
          return true;
        }
        const char* button = (count > 2) ? words[2] : "left";
        uint8_t bits = 0x01;
        if (strcmp(button, "right") == 0) bits = 0x02;
        if (strcmp(button, "middle") == 0) bits = 0x04;
        if (bits == 0x01 && strcmp(button, "left") != 0) {
          out("bluetooth: bt dev click [left|right|middle]\r\n");
          return true;
        }
        if (bt::click(bits)) {
          snprintf(buf, sizeof(buf), "bluetooth: clicked %s\r\n", button);
        } else {
          snprintf(buf, sizeof(buf), "bluetooth: the click did not go out (%s)\r\n",
                   bt::reports_enabled() ? (!bt::reports_enabled("mouse") ? "the other side has not asked for the mouse report"
                                                                        : "the report did not leave")
                                         : "the other side has not asked for the reports yet");
        }
        out(buf);
        return true;
      }
      out("bluetooth: bt dev [on|off|forget|move <dx> <dy>|click [left|right|middle]]\r\n");
      return true;
    }

    // ---- the host: what this board listens to ----
    if (strcmp(words[0], "host") == 0) {
      if (!bt::can_host()) {
        out("bluetooth: this board cannot be a host: no radio, or no central role in this build\r\n");
        return true;
      }
      const char* which = (count > 1) ? words[1] : nullptr;
      if (which == nullptr) {
        snprintf(buf, sizeof(buf), "bluetooth: the host is %s",
                 bt::host_connected() ? "a keyboard writing into this console" : "up and free");
        out(buf);
        newline();
        return true;
      }
      if (strcmp(which, "on") == 0) {
        out(bt::host_on() ? "bluetooth: the host side is up; `bt host scan` looks for a keyboard\r\n"
                          : "bluetooth: the radio did not come up\r\n");
        return true;
      }
      if (strcmp(which, "off") == 0) {
        bt::host_off();
        out("bluetooth: the host side is down\r\n");
        return true;
      }
      // **How many seconds, and three by default** (0.190.191, the owner: *«Make the bluetooth scan a bit longer, add a parameter
      // to bt scan [seconds]»*): three seconds is enough for a device that is advertising and not for one that is asleep, so the
      // number is the person's. Sixty is the ceiling (docs/30, docs/50).
      if (strcmp(which, "scan") == 0) {
        uint32_t seconds = 5;
        if (count > 2) {
          const int asked = atoi(words[2]);
          if (asked < 1 || asked > 60) {
            out("bluetooth: bt host scan [seconds], from one to sixty\r\n");
            return true;
          }
          seconds = static_cast<uint32_t>(asked);
        }
        snprintf(buf, sizeof(buf), "bluetooth: listening for %u second(s)...\r\n", static_cast<unsigned>(seconds));
        out(buf);
        bt::Peer peers[8] = {};
        const uint8_t found = bt::host_scan(seconds * 1000, peers, 8);
        if (found == 0) {
          out("bluetooth: nobody answered\r\n");
          return true;
        }
        for (uint8_t i = 0; i < found; ++i) {
          const bt::Peer& peer = peers[i];
          // **What it is and with what signal** (0.190.196): the appearance if it declared one, the service if not, and the signal always —a
          // list of addresses does not say whether the keyboard is half a metre away or at the other end of the house, and what is not said is not made up (docs/50).
          const char* what = (peer.appearance != 0) ? appearance_name(peer.appearance) : nullptr;
          if (what == nullptr) what = (peer.service != 0) ? service_name(peer.service) : nullptr;
          if (what == nullptr && peer.hid) what = "HID";
          snprintf(buf, sizeof(buf), "  %u  %-24s %02X:%02X:%02X:%02X:%02X:%02X  %4d dBm  %s", static_cast<unsigned>(i),
                   (peer.name[0] != '\0') ? peer.name : "(no name)", peer.addr[0], peer.addr[1], peer.addr[2],
                   peer.addr[3], peer.addr[4], peer.addr[5], static_cast<int>(peer.rssi),
                   (what != nullptr) ? what : "other");
          out(buf);
          newline();
          // **And what the announce does not say in words**: the appearance and the service are printed as numbers when the tables above do not
          // know them, because a piece of data that is not understood is worse than one that is not there (docs/50).
          if ((peer.appearance != 0 && appearance_name(peer.appearance) == nullptr) || peer.service != 0) {
            snprintf(buf, sizeof(buf), "     appearance 0x%04X, service 0x%04X%s", static_cast<unsigned>(peer.appearance),
                     static_cast<unsigned>(peer.service), peer.hid ? ", and it announces HID" : "");
            out(buf);
            newline();
          }
        }
        out("bluetooth: bt host pair <n> takes one of them\r\n");
        return true;
      }
      if (strcmp(which, "pair") == 0) {
        if (count < 3) {
          out("bluetooth: bt host pair <n>, with the number of the list\r\n");
          return true;
        }
        const int index = atoi(words[2]);
        if (index < 0 || index >= 8) {
          out("bluetooth: that is not a device of the list\r\n");
          return true;
        }
        out("bluetooth: pairing...\r\n");
        if (!bt::host_pair(static_cast<uint8_t>(index))) {
          out("bluetooth: the keyboard did not take it; the reason is in the log\r\n");
          return true;
        }
        out("bluetooth: the keyboard is yours, and what it writes comes to this console\r\n");
        return true;
      }
      if (strcmp(which, "reconnect") == 0) {
        if (bt::host_reconnect()) {
          out("bluetooth: going back to the one that was paired here; `bt` says when it answers\r\n");
        } else {
          out("bluetooth: there is no bond to go back to (bt host scan)\r\n");
        }
        return true;
      }
      if (strcmp(which, "forget") == 0) {
        bt::host_forget();
        out("bluetooth: the bonds are gone\r\n");
        return true;
      }
      out("bluetooth: bt host [on|off|scan [seconds]|pair <n>|reconnect|forget]\r\n");
      return true;
    }

    // ---- the virtual keyboard writing into the other device ----
    if (strcmp(words[0], "type") == 0) {
      // Everything after the verb, spaces included, is the text: a person writing into a keyboard writes a line, not a word.
      const char* text = line + 2;
      while (*text == ' ') ++text;
      if (strncmp(text, "type", 4) == 0) text += 4;
      while (*text == ' ') ++text;
      if (*text == '\0') {
        out("bluetooth: nothing to write (bt type <text>)\r\n");
        return true;
      }
      if (!bt::connected()) {
        out("bluetooth: nobody is connected, so there is nowhere to write\r\n");
        return true;
      }
      snprintf(buf, sizeof(buf), "bluetooth: %u character(s) written", static_cast<unsigned>(bt::type(text)));
      out(buf);
      newline();
      return true;
    }
    out("bluetooth: bt [dev [on|off|move <dx> <dy>|click [button]|beacon [on|off]|battery [on|off]|console [on|off]|forget]\r\n");
    out("           | host [on|off|scan [seconds]|pair <n>|reconnect|forget] | type <text>]\r\n");
    return true;
  }
  // **And the blocks, one by one** (0.190.0): `mem` says the totals of each house and who has how much; `mem blocks` goes down to the list of
  // pointers, sizes and owners, which is the question asked when a figure does not add up (docs/30, docs/75).
  if (strncmp(line, "mem stacks", 10) == 0 && (line[10] == '\0' || line[10] == ' ')) {
    print_mem_stacks();
    return true;
  }
  if (strncmp(line, "mem blocks", 10) == 0 && (line[10] == '\0' || line[10] == ' ')) {
    print_mem_blocks();
    return true;
  }
  // **The counter of the whole heap and its three levels** (0.200.72, the owner: *«find a way to be able to switch it off easily
  // in case everything is too slow»*): `off` touches nothing, `big` counts the blocks of 1 KiB or more and `all` all of them. It is the switch-off that does not ask for
  // a recompile, and the one the compiler asks for is taking the line out of the `sdkconfig` (docs/30, docs/75).
  if (strncmp(line, "mem count", 9) == 0 && (line[9] == '\0' || line[9] == ' ')) {
    const char* what = line + 9;
    while (*what == ' ') ++what;
    if (*what != '\0') {
      if (strncmp(what, "off", 3) == 0) {
        pal::set_the_counting(pal::Counting::kOff);
      } else if (strncmp(what, "big", 3) == 0) {
        pal::set_the_counting(pal::Counting::kBig);
      } else if (strncmp(what, "all", 3) == 0) {
        pal::set_the_counting(pal::Counting::kAll);
      } else {
        usage_out("usage: mem count [off|big|all]\r\n");
        return false;
      }
    }
    out("memory counting: ");
    switch (pal::the_counting()) {
      case pal::Counting::kBig: {
        char from[32];
        snprintf(from, sizeof(from), "big (>= %u B)", static_cast<unsigned>(pal::counting_from()));
        out(from);
        break;
      }
      case pal::Counting::kAll:
        out("all");
        break;
      default:
        out("off");
        break;
    }
    newline();
    const pal::HeapAsks ram = pal::heap_asks_in(0);
    const pal::HeapAsks extra = pal::heap_asks_in(1);
    if (!ram.counted) {
      out("  nothing is being counted, and nothing that was not counted is a zero\r\n");
      return true;
    }
    char value[96];
    snprintf(value, sizeof(value), "%u block(s), %u B in the RAM; %u block(s), %u B in the extra",
             static_cast<unsigned>(ram.blocks), static_cast<unsigned>(ram.bytes),
             static_cast<unsigned>(extra.blocks), static_cast<unsigned>(extra.bytes));
    out("  ");
    out(value);
    newline();
    out("  a block that comes back is counted only with `all`: the free hook gives no size\r\n");
    return true;
  }
  // **`mem himem`, the proof of the bank switcher** (0.190.173, the owner: *«Let's enable the himem»*): the IDF's own
  // `system/himem` example writes and reads back the memory that the chip keeps behind its bank switcher, and this is the
  // same question asked from the prompt (docs/30, docs/50).
  // **`mem lua`, the cost of the virtual machine** (0.192.91): what the interpreter of an app has asked for at this moment, the worst it has
  // been and the ceiling it was given, because the line of `mem` gives the number and the breakdown is another question (docs/30,
  // docs/75).
  if (strncmp(line, "mem lua", 7) == 0 && (line[7] == '\0' || line[7] == ' ')) {
    print_mem_lua();
    return true;
  }
  if (strncmp(line, "mem himem", 9) == 0 && (line[9] == '\0' || line[9] == ' ')) {
    print_mem_himem();
    return true;
  }
  // **`mem check`, the two heaps walked** (0.193.1): the walk was in `heapguard check`, and it is not the guards' business —a broken
  // heap is looked at the same with canaris and without them— (docs/30, docs/75, docs/95).
  if (strncmp(line, "mem check", 9) == 0 && (line[9] == '\0' || line[9] == ' ')) {
    print_mem_check();
    return true;
  }
  if (strncmp(line, "sessions", 8) == 0 && (line[8] == '\0' || line[8] == ' ')) {
    char words[3][kWordCap];
    size_t count = 0;
    if (!read_words(line + 8, words, 3, count)) return false;
    if (count == 0) {
      print_sessions();
      return true;
    }
    // **`sessions destroy [<id> [<key>]]`** (0.189.17): the only door that throws a cache away on purpose, and the three
    // forms are the three questions a person asks in front of the listing —everything, all of one app, or that one
    // session—. It has to do it in the memory **and** on the disk: a file that stays is the very cache a person asked to
    // forget, and the next run of the app would read it back (docs/30, docs/75).
    //
    // **The word of a single argument can be an app or a key** (0.189.16): the list of `sessions` shows both things,
    // `home_eink` **and** `apps`, and a word that is on the screen cannot be left without effect. It is tried as an app —all the
    // sessions of that page— and, if there is no app with that name, as a key —that session, of the app that
    // has it—; the line says which of the two it has been.
    if (strcmp(words[0], "destroy") == 0 && count <= 3) {
      session::Forgotten gone;
      bool by_key = false;
      if (count == 1) {
        gone = session::forget(nullptr);
      } else if (count == 2) {
        gone = session::forget(words[1]);
        if (gone.blocks == 0 && gone.files == 0) {
          const session::Forgotten named = session::forget_key(words[1]);
          if (named.blocks > 0 || named.files > 0) {
            gone = named;
            by_key = true;
          }
        }
      } else {
        gone = session::forget(words[1], words[2]);
      }

      out("sessions destroy");
      if (count == 1) {
        out(" (every app)");
      } else if (by_key) {
        out(" (the session '");
        out(words[1]);
        out("', of every app)");
      } else {
        out(" ");
        out(words[1]);
        if (count == 3) {
          out(" '");
          out(words[2]);
          out("'");
        }
      }
      out(": ");
      out_num(gone.blocks);
      out(" block(s) and ");
      out_num(gone.files);
      out(" file(s) forgotten, ");
      out_num(static_cast<uint32_t>(gone.bytes));
      out(" B of memory\r\n");
      // **And a word that is nothing is said**, with the list below: a destroy that answers plain zeros leaves a person
      // wondering whether the name was mistyped or the command does nothing (docs/30).
      if (count == 2 && !by_key && gone.blocks == 0 && gone.files == 0) {
        out("sessions: nothing is called '");
        out(words[1]);
        out("'; `sessions` lists the apps and the keys\r\n");
      }
      return true;
    }
    error_out("sessions: use `sessions` or `sessions destroy [<id> [<key>]]`\r\n");
    return false;
  }
  if (strncmp(line, "apps", 4) == 0 && (line[4] == '\0' || line[4] == ' ')) {
    char words[2][kWordCap];
    size_t count = 0;
    if (!read_words(line + 4, words, 2, count)) return false;
    if (count == 0) {
      print_apps();
      return true;
    }
    // **`info` is the manifest of an app of this disk** (0.120.0): the same card `repo info` shows for one of the
    // repository, with the keys the manifests of PaperOS carry —author, description, icon, opensArgs— (docs/30, docs/40).
    if (strcmp(words[0], "info") == 0 && count == 2) return apps_info(words[1]);
    // **`remove` is a whole word and not a beginning** (0.89.0): `apps remove <id>` deletes the app of that name —the
    // name the listing shows, so `squares` or `squares-SD`— and anything else after `apps` is the usage line instead of a
    // listing that quietly ignored what a person typed (docs/30, docs/40).
    if (strcmp(words[0], "remove") != 0 || count < 2) {
      usage_out("usage: apps [info <id> | remove <id>]\r\n");
      return false;
    }
    return apps_remove(words[1]);
  }
  // **`lua` and `lua --attach <code>`** (0.200.5): the first makes the prompt the interpreter; the second runs a chunk inside the
  // VM of the app that is in front, which is the door a person with a console needs to look at a page and press it (docs/30).
  if (strncmp(line, "lua", 3) == 0 && (line[3] == '\0' || line[3] == ' ')) {
    // **The interpreter is the console's and a session cannot take it** (0.159.0): `lua` makes the prompt of the
    // console the interpreter and paints a view of its own, which is not a thing an app's pipe can hold. Said and
    // not swallowed, because a session that asks for it has to know (docs/30).
    if (g_sink != 0) {
      error_out("a session cannot take the interpreter of the console\r\n");
      return false;
    }
    return command_lua(line + 3);
  }
  if (strcmp(line, "mounts") == 0) {
    print_mounts();
    return true;
  }
  if (strncmp(line, "splash", 6) == 0 && (line[6] == '\0' || line[6] == ' ')) {
    return command_splash(line + 6);
  }
  if (strncmp(line, "screenshot", 10) == 0 && (line[10] == '\0' || line[10] == ' ')) {
    return command_screenshot(line + 10);
  }
  if (strncmp(line, "panel", 5) == 0 && (line[5] == '\0' || line[5] == ' ')) {
    return command_panel(line + 5);
  }
  // **`rotate [0|90|180|270]`** (0.190.281, the owner: *«Add command»*): the turn of the glass, the one the page, the bar and the
  // fingers share —a quarter turn gives the portrait page of 540 × 960 and no turn gives the glass frame, 960 × 540— and what is
  // decided here **is saved**, because a taste of the glass that is erased at every restart is no taste: the page of the day is born with
  // this turn (docs/30, docs/50).
  if (strncmp(line, "rotate", 6) == 0 && (line[6] == '\0' || line[6] == ' ')) {
    // **A board without glass turns nothing and says so**: the command exists on every build —the list of words of the prompt is a
    // single one— and what changes is the answer (docs/30, docs/50).
#if LUNOK_GLASS
    char word[kWordCap];
    size_t count = 0;
    if (!read_words(line + 6, &word, 1, count)) return false;
    if (count == 0) {
      out("rotate: ");
      out_num(display::rotation());
      out(" (the saved turn is ");
      out_num(cfg::rotation());
      out("); 0, 90, 180 or 270, and the page is made again with it\r\n");
      return true;
    }
    const long asked = strtol(word, nullptr, 10);
    if (asked != 0 && asked != 90 && asked != 180 && asked != 270) {
      usage_out("usage: rotate [0|90|180|270]\r\n");
      return false;
    }
    if (!ui::set_rotation(static_cast<uint16_t>(asked))) {
      error_out("rotate: this glass cannot be turned that way; it stays as it is\r\n");
      return false;
    }
    (void)cfg::set_rotation(static_cast<uint16_t>(asked));
    out("rotate: ");
    out_num(static_cast<uint32_t>(asked));
    out(" degrees, and the glass is ");
    out_num(display::width());
    out("x");
    out_num(display::height());
    newline();
    // **And the prompt is drawn again with the new page** (0.190.231): changing the turn and not seeing it until the next line
    // is guessing whether it worked (docs/30).
    prompt();
    return true;
#else
    out("rotate: this board has no glass to turn\r\n");
    return true;
#endif
  }
  if (strncmp(line, "run", 3) == 0 && (line[3] == '\0' || line[3] == ' ')) {
    // A second word is the file the app is pointed at: `run txt res/notes.txt` is the app and what
    // it has to look at, which is the same thing `open txt res/notes.txt` says. The app reads it from
    // `app.args.path` and nothing else changes (docs/30, docs/40).
    char words[2][kWordCap];
    size_t count = 0;
    // **The switches are not words that are counted** (0.189.163, found in the review of 17/11): `read_words` with two words
    // refused `run appinfo -d battery` —three words— with «too many words», so the command that docs/40 shows did not
    // start anything. The first word is read alone and, if the second starts with a dash, **the rest of the line is what the app
    // receives** and it is not split (docs/30, docs/40).
    const char* rest = line + 3;
    while (*rest == ' ') ++rest;
    const char* after_id = rest;
    while (*after_id != '\0' && *after_id != ' ') ++after_id;
    const char* tail = after_id;
    while (*tail == ' ') ++tail;
    // **A second word that starts with `-` are switches and not a path** (0.189.161, the owner: *«run <id_app_info> -d <id_app>»*): what
    // is passed to the app is `app.args.flags`, which is where the `opensArgs` of a manifest goes, and a path that starts with a short dash
    // does not exist in this system.
    const bool switches_here = (*tail == '-');
    if (switches_here) {
      const size_t id_len = static_cast<size_t>(after_id - rest);
      if (id_len == 0 || id_len >= kWordCap) {
        usage_out("usage: run <id> [path | -switch ...]\r\n");
        return false;
      }
      memcpy(words[0], rest, id_len);
      words[0][id_len] = '\0';
      count = 1;
    } else if (!read_words(rest, words, 2, count)) {
      return false;
    }
    if (count == 0) {
      usage_out("usage: run <id> [path | -switch ...]\r\n");
      return false;
    }
    // **The switches of one start are not those of the next**: the string is set on every `run`, empty when the command
    // has none, so a start that fails half way cannot leave the switches of another one behind (docs/30).
    snprintf(g_start_flags, sizeof(g_start_flags), "%s", switches_here ? tail : "");
    const char* open_path = (count > 1) ? words[1] : nullptr;
    // **`&` is read by `run_app` and not here** (0.160.0): the flag lives for one start, so an app that asks for
    // another one from its own turns is not detached by accident.
    AStart start;
    start.id = words[0];
    start.path = open_path;
    // **The wire belongs to the prompt and no further** (0.190.278): `run` can only be written with the prompt alive, so what starts keeps
    // the console the person is using —except for `&`, which means exactly the opposite— (docs/30).
    start.wire = background ? Wire::kDetached : Wire::kAttached;
    return start_a_page(start);
  }
  if (strncmp(line, "open", 4) == 0 && (line[4] == '\0' || line[4] == ' ')) {
    return open_file(line + 4, background);
  }
  if (strncmp(line, "kill", 4) == 0 && (line[4] == '\0' || line[4] == ' ')) {
    // **Killing an app from the prompt** (0.190.245, the owner: *«To kill an app the same. It is sent to the task of the turn and there it kills or starts
    // the app»*): the command itself runs in the turn —every command runs there since 0.190.245—, so here there is no queue and what
    // there is is the truth of the moment: if no app is there, it is said (docs/30, docs/50).
    if (!app_running()) {
      out("no app is running\r\n");
      return false;
    }
    close_app();
    prompt();
    return true;
  }
  if (strncmp(line, "home", 4) == 0 && (line[4] == '\0' || line[4] == ' ')) {
    // **The home page, as the boot wants it** (0.190.249): the boot used to start it with `start_app(home, /*splash=*/false)` —the glass
    // already has the picture of the boot, so the app's own card is a card nobody asked for (0.179.33)— and as a command that was lost: a
    // `run <id> &` shows the card of the app, because `run` has no way to say «without card». This is the door that does, and it is the one
    // `ask_for_the_home_app` uses to ask for the page of the boot (docs/30, docs/40).
    const char* home = cfg::home_app();
    if (home == nullptr || home[0] == '\0') {
      out("home: this board has no page of the start (cfg home)\r\n");
      return false;
    }
    // **And behind the prompt, like the `&`**: the person who types this wants the page on the screen, not to lose the cable (docs/30).
    const bool started = start_the_home_page(/*card=*/false, Wire::kDetached);
    if (!started) out("home: it did not come up\r\n");
    return started;
  }
  if (line[0] == 'l' && line[1] == 's' && (line[2] == '\0' || line[2] == ' ')) {
    char words[1][kWordCap];
    size_t count = 0;
    if (!read_words(line + 2, words, 1, count)) return false;
    list_at((count == 0) ? "/" : words[0]);
    return true;
  }
  if (strcmp(line, "cat") == 0) {
    usage_out("usage: cat <path>\r\n");
    return false;
  }
  if (strncmp(line, "cat ", 4) == 0) {
    char words[1][kWordCap];
    size_t count = 0;
    if (!read_words(line + 4, words, 1, count)) return false;
    if (count == 0) {
      usage_out("usage: cat <path>\r\n");
      return false;
    }
    return print_file(words[0]);
  }
  if (strncmp(line, "hexdump", 7) == 0 && (line[7] == '\0' || line[7] == ' ')) {
    char words[1][kWordCap];
    size_t count = 0;
    if (!read_words(line + 7, words, 1, count)) return false;
    // **A command that opens a file says which file** (0.164.4; the owner: *«if cat asks for <path> why does hexdump
    // <path> per defecte?»*): `hexdump` answered with the 7 168 B of `/rtc` and nobody had asked for them, which is the
    // one path a person is most likely to want and the one thing this prompt must not guess. Same line as `cat`
    // (docs/30, docs/70).
    if (count == 0) {
      usage_out("usage: hexdump <path>\r\n");
      return false;
    }
    return hexdump_file(words[0]);
  }
  // **`mkdir`, `cp` i `mv`** (0.197.3): the three words a person needs to put a file where they want it. `-r` is the
  // only flag and only `cp` takes it, because a folder that moves is a folder that moves.
  if (strcmp(line, "mkdir") == 0 || strncmp(line, "mkdir ", 6) == 0) {
    char words[4][kWordCap];
    size_t count = 0;
    if (!read_words(line + 5, words, 4, count)) return false;
    if (count == 0) {
      usage_out("usage: mkdir <path> [<path> ...]\r\n");
      return false;
    }
    bool all = true;
    for (size_t i = 0; i < count; ++i) all = make_a_folder(words[i]) && all;
    return all;
  }
  if (strcmp(line, "cp") == 0 || strncmp(line, "cp ", 3) == 0) {
    char words[3][kWordCap];
    size_t count = 0;
    if (!read_words(line + 2, words, 3, count)) return false;
    size_t first = 0;
    bool recursive = false;
    if (count > 0 && strcmp(words[0], "-r") == 0) {
      recursive = true;
      first = 1;
    }
    if (count < first + 2 || count > first + 2) {
      usage_out("usage: cp [-r] <from> <to>\r\n");
      return false;
    }
    return copy_it(words[first], words[first + 1], recursive);
  }
  if (strcmp(line, "mv") == 0 || strncmp(line, "mv ", 3) == 0) {
    char words[2][kWordCap];
    size_t count = 0;
    if (!read_words(line + 2, words, 2, count)) return false;
    if (count != 2) {
      usage_out("usage: mv <from> <to>\r\n");
      return false;
    }
    return move_it(words[0], words[1]);
  }
  if (strcmp(line, "rm") == 0 || strncmp(line, "rm ", 3) == 0) {
    char words[5][kWordCap];
    size_t count = 0;
    if (!read_words(line + 2, words, 5, count)) return false;
    size_t first = 0;
    bool recursive = false;
    if (count > 0 && strcmp(words[0], "-r") == 0) {
      recursive = true;
      first = 1;
    }
    if (count <= first) {
      usage_out("usage: rm [-r] <path> [<path> ...]\r\n");
      return false;
    }
    bool all = true;
    for (size_t i = first; i < count; ++i) all = remove_it(words[i], recursive) && all;
    return all;
  }
  if (strcmp(line, "rmdir") == 0 || strncmp(line, "rmdir ", 6) == 0) {
    char words[4][kWordCap];
    size_t count = 0;
    if (!read_words(line + 5, words, 4, count)) return false;
    if (count == 0) {
      usage_out("usage: rmdir <path> [<path> ...]\r\n");
      return false;
    }
    bool all = true;
    for (size_t i = 0; i < count; ++i) all = remove_a_folder(words[i]) && all;
    return all;
  }
  if (strcmp(line, "log") == 0) {
    log_dump();
    return true;
  }
  // **The live log, and only when it is asked for** (0.190.185, the owner: *«make the log not be sent to the serial. that is what the command
  // log is for»*, and *«log follow shows the log in real time»*): the mirror that a wire no longer gets is opened by hand, and the prompt stops
  // taking lines until the two keys that stop anything here stop this —Control+C and one Escape— because a line typed in the middle
  // of a stream is a line lost to the stream (docs/30).
  if (strcmp(line, "log follow") == 0) {
    log_echo(true);
    g_log_follow = true;
    // **Who stops the log depends on who reads the keys** (0.190.226, the owner: *«the "log follow" command is broken because of console»*):
    // with the cable's terminal, `Control+C` and `Escape` are eaten by the line editor —they are its own— and what arrives is **a line**, so what
    // stops the log is Enter; without a terminal, the bytes arrive at the shell and it is the usual key. **And the prompt leaves while it lasts**: the
    // log is written over a line nobody is typing, and a `lunok> ` in front of every line would be the log with rubbish in it
    // (docs/30, docs/50).
    pal::IConsole* console = serial::console();
    const bool terminal = console != nullptr && console->has_a_line_editor();
    if (terminal) {
      set_prompt_text("", false);
      // **And the cursor at the start of the line**: the editor has already drawn the previous prompt and cannot erase it; the first log would fall
      // behind it. One carriage return and that is it (docs/30, docs/50).
      out("\r");
    }
    out(terminal ? "log: following. Enter (a line) stops it\r\n" : "log: following. Control+C or Escape stops it\r\n");
    return true;
  }
  // **What the system costs, counted at the door.** A count, a time and the moment of the last call for
  // every device the system has touched, and `stats reset` for a run that has to be measured from zero
  // (docs/30, docs/95).
  if (strcmp(line, "stats") == 0) {
    meter::dump();
    return true;
  }
  if (strcmp(line, "stats reset") == 0) {
    meter::reset();
    out("meters: back to zero\r\n");
    return true;
  }
  // **`terminal`: asking again whether the other end is a terminal** (0.190.230, the owner with the log in his hand: *«the other end of the cable
  // does not answer escape codes (no terminal)»* and the monitor opened inside VS Code). The probe is done **once, in the second the board boots**,
  // and if the monitor was not there yet the session went without a cursor for ever. This is the door: it is asked again now, with the
  // monitor already listening, and if it answers the editor and the colour of the session turn on (docs/30, docs/50, docs/85).
  if (strcmp(line, "terminal") == 0) {
    pal::IConsole* console = serial::console();
    if (console == nullptr) {
      error_out("terminal: the port is ceded to an app\r\n");
      return false;
    }
    if (console->has_a_line_editor()) {
      out("terminal: the line is edited by the console component and speaks ANSI already\r\n");
      return true;
    }
    uint8_t names_count = 0;
    const char* const* names = command_names(names_count);
    if (!console->start_the_terminal(names, names_count)) {
      // **And what failed is said**, which is the same thing the log says at boot: what does not answer is not a terminal, and what does not
      // answer is the monitor, not the board (docs/30, docs/85).
      out("terminal: the other end of the cable did not answer (the monitor is not a terminal, or it is filtered)\r\n");
      out("terminal: the shell keeps its own line editor\r\n");
      return false;
    }
    // **And the colour is decided again, as at boot**: the preference is the same (`cfg/ansi`) and what has changed is that now the
    // terminal contesta (docs/30, docs/50).
    g_ansi = the_codes_go_out();  // the probe has just answered, and `cfg/ansi` rules if a person chose it
    out("terminal: the line is edited by the console component");
    if (g_ansi) {
      out(", with cursor, colour and history");
    }
    newline();
    if (!g_ansi) out("terminal: and it does not answer as ANSI, so the codes are filtered out\r\n");
    prompt();
    return true;
  }
  // **`ansi on|off` belongs to the terminal and not to the system** (0.190.226, the owner: *«add the ansi on/off command (all the outputs have ansi,
  // but with this option it is filtered before being sent to the line)»*, and since 0.192.45 *«the ansi value (yes/no) must be per terminal, not
  // global to the system»*): the code always carries the codes and this switch says whether the filter lets them through. **On the console it is `g_ansi`
  // and it is saved** (`cfg/ansi`), because the wire line is only one and a plain-text session must be so on every boot; **inside a
  // session it is that session's switch and it touches nothing else** —not the console's, not the preference, not the other tabs—, and a
  // session is born of plain text (docs/30, docs/50, docs/85).
  if (strncmp(line, "ansi", 4) == 0 && (line[4] == '\0' || line[4] == ' ')) {
    Session* session = session_of(g_sink);
    const char* word = line + 4;
    while (*word == ' ') ++word;
    if (*word == '\0') {
      out("ansi: ");
      out(ansi_here() ? "on" : "off");
      if (session != nullptr) {
        out(" (escape codes in what this terminal writes, and it is this session's switch)\r\n");
        return true;
      }
      out(" (escape codes in what this session writes), and the setting is ");
      out(cfg::ansi_on() ? "on" : "off");
      newline();
      return true;
    }
    const bool on = (strcmp(word, "on") == 0);
    if (!on && strcmp(word, "off") != 0) {
      usage_out("usage: ansi [on|off]\r\n");
      return false;
    }
    if (session != nullptr) {
      session->ansi = on;
      out("ansi: ");
      out(on ? "on" : "off");
      out(" (this terminal)\r\n");
      return true;
    }
    g_ansi = on;
    (void)cfg::set_ansi(on);
    out("ansi: ");
    out(on ? "on" : "off");
    newline();
    // **And the prompt is redrawn with the new colour** (0.190.231): changing the switch and not seeing its effect until the next line
    // seria endevinar si ha funcionat (docs/30).
    prompt();
    // **And if the terminal does not understand them, it is said**: an `on` on a monitor that does not answer is not an error —the filter does what it is asked—,
    // but what a person will see are the written codes, and that is not a surprise to be guessed (docs/30, docs/85).
    pal::IConsole* console = serial::console();
    if (on && (console == nullptr || !console->has_a_line_editor())) {
      out("ansi: the codes go out, but this console does not answer as a terminal (no cursor, no history);"
          " if your monitor writes them as letters, `ansi off`\r\n");
    }
    return true;
  }
  if (strcmp(line, "clear") == 0) {
    // **A terminal without codes is cleared by pushing the paper up** (0.190.187, the owner: *«There are still things with ansi! Search the whole code
    // for ansi leftovers and remove it»*): `ESC [ 2 J` is only understood by a terminal and is rubbish anywhere else, and what everyone understands —the
    // wire, the glass, a pipe— are the line feeds (docs/30, docs/85).
    wipe_the_paper();
    return true;
  }
  if (strcmp(line, "reboot") == 0) {
    if (!reboot(nullptr)) {
      error_out("reboot: this board cannot restart itself\r\n");
      return false;
    }
    return true;
  }
  // **Sleep with the keys alive** (0.189.25): the board keeps its power and the chip sleeps until a key is pressed; the page
  // stays on the glass and the app comes back at the next boot. It is the middle way between `sleep` —which waits for an hour—
  // and `poweroff`, which leaves a board nothing but the key of the supply brings back (docs/30, docs/50).
  // **And the promise is only made if the board can go there** (0.191.11, the same as 0.191.9 did with `poweroff`): the reason for the
  // refusal was here a single sentence —«no key of it can wake the chip»— and since 0.191.11 a board can also say no **when everything
  // is already prepared** (no gate that can be armed, an `ext1` the chip does not take, the hour that has passed), and in that case the sentence was
  // a lie about a board that does have keys. It is asked first, and what remains afterwards is what the board said (docs/50).
  if (strcmp(line, "deepsleep") == 0) {
    if (!power::can_deep_sleep()) {
      error_out("this board cannot sleep with its keys awake: no key of it can wake the chip\r\n");
      return false;
    }
    out("deep sleep...\r\n");
    if (!deep_sleep("the prompt")) {
      error_out("the board did not go down: it stays awake and its page comes back\r\n");
      return false;
    }
    return true;
  }
  // Cutting the power is not a sleep: nothing is armed and the button is the only way back in. The
  // board that can do it does not come back from the call at all, so the only line that can follow
  // is the one of a board that cannot —the ATOMs hold nothing to switch— and the person is told
  // instead of being left in front of a board that did nothing (docs/50).
  if (strcmp(line, "poweroff") == 0) {
    // **The picture of the moment, and then the supply**: the sequence is `power_off`, the same one the card of the panel
    // asks for, so the prompt and a finger do exactly the same thing to the glass (0.185.0, docs/50).
    //
    // **And the promise is only made if there is a switch-off** (0.191.9, the owner with the wire plugged in: *«lunok> poweroff / powering off... / this board
    // cannot cut its own power…»*): the line that promises the way off was written **before** asking, that is, the board was saying two
    // contradictory things in two consecutive lines and the person was left staring at the glass waiting for an image that never arrived. Now it is
    // asks first and one of the two comes out: the promise, or the reason (docs/30, docs/50).
    if (!power::can_power_off()) {
      error_out("this board cannot cut its own power: it holds nothing to switch off, or the cable is keeping it up\r\n");
      return false;
    }
    out("powering off...\r\n");
    if (!power_off("the prompt")) {
      error_out("the supply did not go: the board stays on\r\n");
      return false;
    }
    return true;
  }
  if (strncmp(line, "verbose", 7) == 0) {
    const char* argument = line + 7;
    while (*argument == ' ') ++argument;
    if (strcmp(argument, "on") == 0) {
      log_echo(true);
      out("log mirroring: on\r\n");
      return true;
    }
    if (strcmp(argument, "off") == 0) {
      log_echo(false);
      out("log mirroring: off\r\n");
      return true;
    }
    usage_out("usage: verbose on|off\r\n");
    return false;
  }

  if (strncmp(line, "wifi", 4) == 0 && (line[4] == '\0' || line[4] == ' ')) {
    return command_wifi(line + 4);
  }
  if (strncmp(line, "provision", 9) == 0 && (line[9] == '\0' || line[9] == ' ')) {
    return command_provision(line + 9);
  }
  if (strncmp(line, "ntp", 3) == 0 && (line[3] == '\0' || line[3] == ' ')) {
    return command_ntp(line + 3);
  }
  if (strncmp(line, "http", 4) == 0 && (line[4] == '\0' || line[4] == ' ')) {
    return command_http(line + 4);
  }
  if (strncmp(line, "repo", 4) == 0 && (line[4] == '\0' || line[4] == ' ')) {
    return command_repo(line + 4);
  }
  if (strncmp(line, "alarm", 5) == 0 && (line[5] == '\0' || line[5] == ' ')) {
    return command_alarm(line + 5);
  }
  if (strncmp(line, "power", 5) == 0 && (line[5] == '\0' || line[5] == ' ')) {
    return command_power(line + 5);
  }
  // **`load`**: the load of the system in three words (0.189.93, docs/60). It is the share of the last quarter of a second
  // that the kernel spent working and not waiting, and it is the number the policy of the speed of the processor will be
  // built on: **low, normal or high**, with a band between them so a clock does not move at every turn. The percentage goes
  // beside the word because a word with no number under it is a word nobody can tune (the owner: *«make a command that gives the
  // low, normal or high value and we will use this value to tune the 3 CPU speeds 80, 160, 240»*, docs/50).
  if (strncmp(line, "load", 4) == 0 && (line[4] == '\0' || line[4] == ' ')) {
    const power::Load value = power::load();
    out(power::load_name(value));
    out(" (");
    out_num(power::load_percent10() / 10);
    out(".");
    out_num(power::load_percent10() % 10);
    out(" %)\r\n");
    return true;
  }
  if (strncmp(line, "cfg", 3) == 0 && (line[3] == '\0' || line[3] == ' ')) {
    return command_cfg(line + 3);
  }
  if (strncmp(line, "led", 3) == 0 && (line[3] == '\0' || line[3] == ' ')) {
    return command_led(line + 3);
  }
#if LUNOK_MEMORY_GUARDS
  if (strncmp(line, "heapguard", 9) == 0 && (line[9] == '\0' || line[9] == ' ')) {
    return command_heapguard(line + 9);
  }
#endif
  // **`serial`**: the serial port ceded to an app —or to a person— and the silence of the system while it is so (0.189.20). With no word
  // it says who has the port, `claim` takes it and `release` gives it back, and the one who took it is the one who can give it
  // back. **And `send` enters there with a path** (0.192.61, the owner: *«Create a subcommand in serial called "send" "serial [send]
  // [/path/filename]" that allows sending a file over the serial port, using the serial lock to avoid noise.»*), that is,
  // the list of words has two and not one (docs/30, docs/50).
  if (strncmp(line, "gps", 3) == 0 && (line[3] == '\0' || line[3] == ' ')) {
    return command_gps(line + 3);
  }
  if (strncmp(line, "serial", 6) == 0 && (line[6] == '\0' || line[6] == ' ')) {
    char words[2][kWordCap];
    size_t count = 0;
    if (!read_words(line + 6, words, 2, count)) return false;
    if (count == 0) {
      if (serial::claimed()) {
        // **And while it is ceded nothing can answer**: the system writes nothing to the port, so this line goes nowhere and
        // is written anyway —it costs nothing and it is the log that keeps it (docs/30).
        out("serial: ceded to ");
        out(serial::owner());
        out("\r\n");
      } else {
        out("serial: the system's (nothing is ceded)\r\n");
      }
      return true;
    }
    // **`serial send <path>`** (0.192.61): the file goes out of the port with the port ceded, that is, what the other end
    // receives is the file and nothing else (docs/30, docs/50). It comes before claim and release because it is the only one of the three that eats a
    // second word; and the path can go in quotes, which is how this house writes a path with spaces (`read_words`).
    if (strcmp(words[0], "send") == 0) {
      if (count < 2) {
        usage_out("usage: serial send <path>\r\n");
        return false;
      }
      return send_file_to_the_wire(words[1]);
    }
    // **And the other two want no more**: `serial claim foo` is refused with the usage line instead of being guessed.
    if (count > 1) {
      error_out("usage: serial [claim|release] | serial send <path>\r\n");
      return false;
    }
    if (strcmp(words[0], "claim") == 0) {
      if (serial::claimed()) {
        error_out("serial: the port is already ");
        error_out(serial::owner());
        error_out("'s\r\n");
        return false;
      }
      // **The answer is written before closing the port**, because otherwise the silence would swallow its own confirmation.
      out("serial: the port is the prompt's, and the system writes nothing to it until `serial release`\r\n");
      return serial::claim(kPromptOwner, "a person asked for it");
    }
    if (strcmp(words[0], "release") == 0) {
      // **And the return is announced after recovering it**, which is when it can be read: while it was ceded the line would have
      // anat al no-res igualment.
      const bool had = serial::release("a person asked for it");
      out(had ? "serial: the port is the system's again\r\n" : "serial: nothing was ceded\r\n");
      return true;
    }
    error_out("usage: serial [claim|release] | serial send <path>\r\n");
    return false;
  }
  if (strncmp(line, "button", 6) == 0 && (line[6] == '\0' || line[6] == ' ')) {
    return command_button(line + 6);
  }
  // `sleep` takes the whole line, because the mode is a word and the hour is a
  // number: there is no third shape.
  if (strncmp(line, "sleep", 5) == 0 && (line[5] == '\0' || line[5] == ' ')) {
    return command_sleep(line + 5);
  }
  // **A command that is not there is a complaint** (0.159.0): the session of an app reads it on its own pipe, and a
  // person at the console sees the same three lines as ever (docs/30). One call per line, because a newline outside
  // it would go to the other pipe.
  char complaint[kWordCap + 32];
  snprintf(complaint, sizeof(complaint), "unknown command: %s\r\n", line);
  error_out(complaint);
  error_out("try 'help'.\r\n");
  return false;
}

// **The banner of a session is the owner's letters, and I am in here** (0.190.232, the owner: *«The text I have selected is the banner you have
// to show after starting a session on the board over serial»*, and right after *«Change the ansi for what I have selected in the editor»*).
// The art is its `data/res/logo2.ans` —it has the trials beside it, `logo1.ans` and `logo3.ans`, and this is the one it chose—, and **what
// is here are its bytes, escape by escape**: the colour codes (`ESC[0;97m`, `ESC[0;94m`, `ESC[0;34m`) and the drawing boxes
// (UTF-8) are from the file and not from this house, which only shows them (docs/30, docs/50).
//
// **Why the bytes and not the file** (and it is not taste): `data/res` lives in the `littlefs` partition, and changing one letter there means
// `pio run -t uploadfs`, which **rewrites the whole partition** — and on the ATOM, which has no card, that takes `/data` with whatever is there (the
// battery log, the clock marks). What is seen with **a single firmware flash** is this literal, and the `.ans` is
// the original from which it is copied again if the art changes (docs/30, docs/50, docs/70).
//
// **And the line feed is already there**: an `.ans` carries the feed alone (`LF`), and here every line ends in `CRLF` like all the rest of what this
// system writes to the console, because **that is what the terminal needs to go down a line** (the IDF documentation says so at *Console →
// Configuring UART*: the terminal sends CR when Enter is pressed and expects CR LF to return to the start of the next line). The VFS driver, in
// `LF` mode, **does not touch what is written** (0.190.237, `vfs_uart.c`), and the byte path writes it as it is (docs/30, docs/50).
const char* const kBanner[] = {
    "\x1b[0;97m┌─\x1b[0;94m──\x1b[0;97m┐\x1b[0;94m \x1b[0;97m┌─\x1b[0;94m──\x1b[0;34m┐\x1b[0;94m───\x1b[0;34m┐\x1b[0;97m┌─\x1b[0;94m─┐ ┌──\x1b[0;34m┐\x1b[0;97m┌─\x1b[0;94m──────\x1b[0;34m┐\x1b[0;97m┌─\x1b[0;94m─┐┌──\x1b[0;34m┐\x1b[0;97m┌─\x1b[0;94m──────\x1b[0;34m┐\x1b[0;97m┌─\x1b[0;94m─────\x1b[0;34m┐\x1b[0;94m \x1b[0m",
    "\x1b[0;94m│   \x1b[0;34m│\x1b[0;94m │   │   \x1b[0;34m│\x1b[0;94m│  └\x1b[0;34m┐\x1b[0;94m│  \x1b[0;34m│\x1b[0;94m│   \x1b[0;34m┬\x1b[0;94m   \x1b[0;34m│\x1b[0;94m│  └\x1b[0;97m┘\x1b[0;94m  \x1b[0;34m│\x1b[0;94m│   \x1b[0;34m┬\x1b[0;94m   \x1b[0;34m│\x1b[0;94m│   \x1b[0;97m──\x1b[0;94m─┴\x1b[0;34m┐\x1b[0m",
    "\x1b[0;94m│   \x1b[0;34m│\x1b[0;94m \x1b[0;34m│\x1b[0;94m   \x1b[0;97m┘\x1b[0;94m   \x1b[0;34m││\x1b[0;94m  \x1b[0;34m┌\x1b[0;94m└\x1b[0;97m┤\x1b[0;94m  \x1b[0;34m││\x1b[0;94m   │   \x1b[0;34m││\x1b[0;94m    \x1b[0;34m┌─\x1b[0;94m┘\x1b[0;34m│\x1b[0;94m   │   \x1b[0;34m│├─\x1b[0;94m───\x1b[0;34m┐\x1b[0;94m  \x1b[0;34m│\x1b[0m",
    "\x1b[0;34m│\x1b[0;94m   \x1b[0;34m└┐│\x1b[0;94m       \x1b[0;34m││\x1b[0;94m  \x1b[0;34m│└\x1b[0;94m┐  \x1b[0;34m││\x1b[0;94m   \x1b[0;97m┴\x1b[0;94m   \x1b[0;34m││\x1b[0;94m  ┌┐  \x1b[0;34m││\x1b[0;94m   \x1b[0;97m┴\x1b[0;94m   \x1b[0;34m││\x1b[0;94m   \x1b[0;34m─┘\x1b[0;94m  \x1b[0;34m│\x1b[0m",
    "\x1b[0;34m└────┘└───────┘└─\x1b[0;94m─┘ └\x1b[0;34m──┘└───────┘└──┘\x1b[0;97m└\x1b[0;34m──┘└───────┘└───────┘\x1b[0m",
};
const size_t kBannerLines = sizeof(kBanner) / sizeof(kBanner[0]);
// **The banner is for the wire and not for just any console**: the console that is attached (the glass, the PC emulator) has its own line and its own
// size, and five lines of art there are noise. `a_wire_console()` is the same answer the sleep lock uses (docs/50).
//
// **The art goes aligned to the right, and it goes on the session's line** (0.190.234, the owner: *«put it aligned to the right at the top, as high as possible and
// as far right as possible»*, and later, with the board in hand: *«too high, it gets lost upwards with the carriage return and I also see how it jumps from
// the right to the left before going up»*).
//
// **Why it is not fixed to the first row of the screen**: a terminal that scrolls has no corner. Putting the cursor at `ESC[1;1H` and painting
// the drawing there leaves it at row one **of the view**, and the first line feed of the session —the one of the blank line that was behind— makes
// the paper go up and takes the first line of the art with it, and the second takes the second. That is, the art **goes with the session and not in the
// corner**: it is painted in its place, line by line, and it goes up with what the person writes like any other line, which is what makes it not
// is never lost (docs/30, docs/50).
//
// **And the right is found with the cursor, without asking the size**: on every line, `ESC[999C` leaves the cursor **stuck to the right margin** —the
// terminal does not let it go past, whatever the width— and `ESC[58D` brings it back the width of the drawing minus one (the five lines make
// fifty-nine columns), so the last box falls in the last column. It is the method with which `linenoise` measures the width (`ESC[999C`
// and asking where it ended up), but here it is not asked where it ended up: it is enough to go back. **And it depends on no answer**: the first
// attempt put the cursor with the column the terminal had answered, and with `pio device monitor` in the middle that answer never arrives —
// the monitor eats what the terminal answers, as with the probe of 0.190.223 (docs/50, docs/85).
//
// **And the cursor hides while it is placed**: the jumps to the margin and back would be seen as a cursor running across the screen before going up,
// which is exactly what the owner saw. `ESC[?25l` before and `ESC[?25h` after, and what is seen is the drawing, not the path (docs/30, docs/85).
//
// **The size, when it says it, only serves not to draw too much**: a terminal that declares fewer than 59 columns or fewer than 5 rows does not get
// the art, because what would be left is the drawing folded and broken. If it does not say it, it is drawn anyway — the right does not depend on it (docs/50).
//
// **And without ANSI there is no art** (the owner: *«If there is no ansii, do not show the art»*): the drawing is colour and cursor codes, and with the
// switch off the filter would strip them and what would be left would be a jumble of boxes with no meaning (docs/30, docs/85).
// **And under the drawing, centred, who this board is and which version runs on it** (0.190.239, the owner: *«Under the entry banner put centred
// (under the banner) in white bold text the version number and the board..»*). The white and the bold are what make it read as a
// legend and not as one more line of the session —`ESC [ 1 ; 9 7 m`, the bright white—, and **the centring is inside the fifty-nine columns of the
// drawing and not of the screen**: the legend belongs to the drawing, and a text centred on the screen would look shifted with respect to what it has above.
// The column is found with the same trick as the lines of the art —the right margin, which is what the terminal knows, minus what is left over from the
// drawing— that is, **no size is asked here either** (docs/30, docs/50).
const char* const kStyleLegend = "\033[1;97m";

void say_the_banner() {
  if (!a_wire_console() || !g_ansi) return;
  const int kBannerColumns = 59;   // the width of every line of the art, colour codes not counted (data/res/logo2.ans)
  const int kFewestRows = 5;
  int rows = 0;
  int columns = 0;
  pal::IConsole* console = serial::console();
  const bool knows = (console != nullptr) && console->the_size(rows, columns);
  if (knows && columns >= 1 && columns < kBannerColumns) return;
  if (knows && rows >= 1 && rows < kFewestRows) return;
  out("\x1b[?25l");   // the cursor out of sight: what is seen is the drawing, not the path
  for (size_t i = 0; i < kBannerLines; ++i) {
    out("\x1b[999C");
    out("\x1b[58D");
    out(kBanner[i]);
    out("\r\n");
  }
  // **The legend, centred under the drawing**: the number and the board, which is what a person looks at when the session opens and does not need
  // ask for it with `version` (docs/30).
  char legend[64];
  const int written = snprintf(legend, sizeof legend, "%s  %s", kVersion, platform().id());
  if (written > 0) {
    const int columns = (written < kBannerColumns) ? written : kBannerColumns;
    int back = (kBannerColumns - 1) - (kBannerColumns - columns) / 2;
    if (back < 0) back = 0;
    char move[24];
    snprintf(move, sizeof move, "\x1b[999C\x1b[%dD", back);
    out(move);
    out(kStyleLegend);
    out(legend);
    out(kStyleOn);
    out("\r\n");
  }
  out("\r\n");
  out("\x1b[?25h");
}

// **A whole line, which is what arrives when the wire has a terminal** (0.190.222, the owner: *«I want a complete migration of the shell to this
// serial terminal»*). The byte path and this one do the same job and that is why what rules is the same `execute`: what changes is **who
// has drawn the line** —the `console` editor, with the cursor and the colours— and that is why neither the line nor the feed is written here, which are already
// on the screen. What is done is everything the byte path does before executing: the session, the continuous log and an app with
// la consola (docs/30, docs/50).
// **A line that has finished goes to the queue and not to `execute`** (0.190.245): the shell reads and echoes; the command is the turn's. When the queue is
// full it is said right here —a key that disappears in silence is worse than a refused key— and the person can press Enter again, which
// will send the same line again (docs/30, docs/50).
namespace {
void hand_the_line_over(const char* text) {
  lock::note_activity(power::Hand::kConsole);
  if (orders::post_a_line(text)) return;
  error_out("the turn already has four commands waiting: nothing queued\r\n");
}
}  // namespace

// **The console service, which is what the shell task does** (0.190.244): look at the console once —a line if the terminal has an
// editor, bytes if it does not— and execute what came. `wait_ms` is how long the wait for a line may last, and zero is the turn asking
// whether there is one and going on with its work, which is the PC and the emulator (docs/30, docs/50, docs/85).
void serve_once(int32_t wait_ms) {
  // **The port is asked from `serial::port()` and not from `serial::console()`** (0.199.2): the cession silences what the system **writes**,
  // and the reader is not a writer. With `console()` for both things, a box with the focus that raised the keyboard of the
  // wire was left with no key at all —the port was ceded, `console()` said `nullptr` and nobody read the wire— (docs/30, docs/50).
  pal::IConsole* port = serial::port();
  if (port == nullptr) return;

  // **With the wire keyboard raised, what arrives belongs to the box and not to the prompt** (0.189.21): the line editor of the
  // terminal would eat it —the letter would go to the prompt line, which is not where the person writes—, so the path is the
  // byte one and nothing else: `feed` is the one that gives them to the box with the focus, and it is the same path as the keyboard band (docs/30).
  take_the_turn();
  const bool wire_keyboard = ui::keyboard_is_the_wire();
  give_the_turn();

  if (wire_keyboard) {
    char raw[64];
    size_t got = port->read(raw, sizeof(raw));
    while (got > 0) {
      lock::note_activity(power::Hand::kConsole);
      take_the_turn();
      feed(raw, got);
      give_the_turn();
      got = port->read(raw, sizeof(raw));
    }
    return;
  }

  // **Two ways for a line to arrive and a single shell** (0.190.222): with the wire terminal, what arrives is the line the editor has
  // finished —with the colours and the cursor already drawn— and what is done with it is the same; without a terminal (the emulator, the glass console,
  // a board where the driver does not start) bytes arrive and the shell has its own editor. **A single path at a time** and never both, or
  // half the keys would go to one editor and the other half to the other (docs/30, docs/50).
  if (port->has_a_line_editor()) {
    char line[orders::kLineBytes];
    if (wait_ms > 0) {
      if (port->wait_for_a_line(line, sizeof(line), wait_ms)) hand_the_line_over(line);
      return;
    }
    while (port->take_a_line(line, sizeof(line))) hand_the_line_over(line);
    return;
  }
  char buf[64];
  size_t n = port->read(buf, sizeof(buf));
  while (n > 0) {
    // A person is at the keyboard: the board is being used and does not put itself to sleep until the prompt has been quiet for a while
    // (docs/60). **A counter and nothing else**: `lock::note_activity` moves the one of `power` since 0.190.9 (docs/30, docs/60).
    lock::note_activity(power::Hand::kConsole);
    // **The echo does belong to this task, and that is why the turn lock** (0.190.245): `feed` writes the letter that has been pressed and, if the app is in
    // front, gives it to its interpreter —which lives in the turn—, so this piece is the only one of this task that touches what belongs to the turn. The
    // command that comes out of it is not done here: it goes to the queue like the one from the terminal (docs/30, docs/50).
    take_the_turn();
    feed(buf, n);
    give_the_turn();
    n = port->read(buf, sizeof(buf));
  }
}

void serve() {
  // **A task that waits and does not spin** (0.190.244): with a line editor the wait is the queue's and twenty milliseconds is the pause of a
  // person between two keypresses, so the key is read at once and the task sleeps. **And without an editor there is nothing to wait for**
  // —the byte path reads what is there and returns—, and a task at shell priority that spun without stopping would eat the whole turn;
  // then the loop is the usual one, ten milliseconds, which is what the turn did with the console before 0.190.244 and what lets
  // the board keep doing other work (docs/30, docs/50, docs/60, docs/95).
  for (;;) {
    // **And the question is the port's and not the system's** (0.199.2): with the wire keyboard raised the port is ceded and the
    // system console is not there, but what the wire waits for is a key of a box and the path is the byte one (docs/30).
    pal::IConsole* port = serial::port();
    const bool editor = port != nullptr && port->has_a_line_editor() && !ui::keyboard_is_the_wire();
    serve_once(editor ? 20 : 0);
    if (!editor) pal::delay_ms(10);
  }
}

namespace {
void serve_task(void*) { serve(); }
}  // namespace

bool start_the_task() {
  // **Six kilobytes, because this task no longer executes any command** (0.190.245): it reads a line, echoes the bytes and leaves the line to
  // the turn, so what it needs is what the line, the echo and the port driver cost —`splash`, `panel` and `wipe` are done again
  // on the turn's stack, which is where they were done before 0.190.244—. The priority is above the turn so that a key does not wait for a
  // frame, and the task spends its life waiting, so it takes nothing from it (docs/30, docs/50, docs/75).
  return pal::start_a_task("lunok_shell", 6 * 1024, 3, &serve_task, nullptr);
}

// **What is done with a finished line, whoever it comes from** (0.190.251): `log follow`, the console of an app that lives on the wire, `execute` and the
// prompt. The session is not there: opening it belongs to the person and not to a system order, and mixing it was the fault that ate the first
// command of every boot (docs/30, docs/50).
void run_a_line(const char* text) {
  const size_t len = (text != nullptr) ? strlen(text) : 0;
  // **`log follow` has the keyboard while it lasts**: any line stops it, which is the same as any key did (docs/30).
  if (g_log_follow) {
    g_log_follow = false;
    log_echo(!a_wire_console());
    out("log: not following any more\r\n");
    prompt();
    return;
  }
  // **An app that lives on the wire receives the lines**, and its console is the one that must say what to do with them (docs/30). **But only if it reads them**
  // (1.1.20): an app that has no `console.read()` waiting does not keep them —the `finish_console_line` path threw them away and the port
  // was left echoing without commands, which is what happened with the camera running—, so what the person writes belongs again to the
  // sistema (docs/30, docs/50).
  if (g_app_alive && !g_app_detached && luabind::console_takes_lines()) {
    luabind::feed_console(text, len);
    luabind::feed_console("\n", 1);
    prompt();
    return;
  }
  // **The line is copied and executed**: `execute` cuts it and writes it, and what arrives from the terminal belongs to it and is not touched (docs/45).
  char line[128];
  snprintf(line, sizeof line, "%s", (text != nullptr) ? text : "");
  if (line[0] != '\0') execute(line);
  // **The prompt returns if the port is the person's** (1.1.20): an attached app that reads the console has it, and one that does not
  // read it cannot leave the line without an answer (docs/30, docs/50).
  const bool the_wire_is_the_persons = !g_app_alive || g_app_detached || !luabind::console_takes_lines();
  if (the_wire_is_the_persons && !g_choosing && !native_running() && !g_log_follow) prompt();
}

void take_a_line(const char* text) {
  g_last_wire_activity_ms = pal::system().millis();
  // **A closed session is opened with the first Enter**, as on the wire: the terminal can do nothing else there, and the line written there is not
  // the first letter of anything (docs/30). **And this only happens with a line from a person**: a system order starts the home page
  // with the session closed, and what cannot happen is that its first turn is eaten by a `login` (0.190.251, docs/30, docs/50).
  if (!g_session_open) {
    g_session_open = true;
    g_editor.reset();
    out("login: a new session\r\n");
    say_the_banner();
    sync_the_wire_lock();
    prompt();
    return;
  }
  run_a_line(text);
}

// **The prompt history lives in its own block and not in the `.bss`** (0.190.262, the owner: *«if the command history takes up too much
// it is because it is a fixed list, no? don't you think it is better that they are stored letter by letter in their own psmalloc»*): eight
// slots of a hundred and twenty-eight bytes were 1 024 B of internal RAM for eight commands, and a command of three letters
// wasted a hundred and twenty-four of its slot. Now the letters go back to back in **two kilobytes asked once** from
// `pal::extra_memory()` —PSRAM when the board has it— and some hundred and twenty commands of sixteen letters fit.
//
// **It is asked at the first byte a person writes and not at boot**: a board nobody ever types a command at does not pay
// for it, and by the time a key arrives the books of the memory are open, so the block is in `mem blocks` with its owner. A
// block that cannot be had is a prompt with no history —the line and the arrows of the line still work— and the log says it.
void ensure_the_history() {
  static bool asked = false;
  if (asked) return;
  asked = true;
  // **The mark is what makes the block come out with an owner in `mem blocks`** and not as «nobody»: it is the shell's two kilobytes,
  // and a person looking at the books has to see whose they are (docs/75).
  pal::MemoryTag mine(pal::kMemoryShell);
  char* block = static_cast<char*>(pal::extra_memory().allocate(line::kHistoryBytes, true));
  g_editor.history_in(block, line::kHistoryBytes);
  if (block == nullptr) {
    log_printf(pal::kLogWarn, "SHELL", "no memory for the history of the prompt: up and down will do nothing");
  }
}

void feed(const char* data, size_t len) {
  // **A byte is a person on the wire** (0.190.184): the clock of the session starts again with every byte, and what the turn asks is whether
  // five minutes have gone by since this one (docs/60).
  g_last_wire_activity_ms = pal::system().millis();
  // **With the wire keyboard, what arrives through the port belongs to the box with the focus** (0.189.21): the `serial` keyboard is a
  // claim on the wire and nothing on the glass, and every byte that arrives while a box that takes keys has the focus is a
  // key of that box —the same door the band uses—. Neither the prompt nor the console of the app sees it, which is the whole
  // point: `cat /dev/ttyUSB0` and type (docs/30, docs/50, docs/90).
  if (ui::keyboard_type_the_wire(data, len)) return;
  // While an app runs the keyboard is the app's: it echoes, it edits, and it is
  // the one that gets the lines (docs/30). The shell sees nothing of this.
  // **Unless the app is detached** (0.160.0): `run x &` gave the console back to the shell, so the lines are the
  // shell's and the app never sees them (docs/30).
  // **And if the app does not read the console, neither** (1.1.20, and it is what left the port dead with the camera running): some letters that
  // `finish_console_line` has nobody to give to were lost —the port echoed and nothing more, not an `ls` nor a `reboot`—, so the
  // line belongs to the person when the app is not reading there, and it belongs to the app again the moment it asks for one (docs/30, docs/50).
  if (g_app_alive && !g_app_detached) {
    if (luabind::console_takes_lines()) {
      luabind::feed_console(data, len);
      return;
    }
    // **And the three ESC belong to the system even if the app does not read** (1.1.23): the emergency exit of an app that stopped
    // listening was lost the day a line that nobody reads started going to the shell —the 1.1.20 above—, and the app that
    // needs it most is the one that never asks for a line: five million steps in a turn is an app with no console at all
    // (measured, 9/12: the case of docs/80 was red and the loop could not be closed). The bytes that are not an escape are
    // still the person's, which is what 1.1.20 is about (docs/30, docs/50).
    if (luabind::count_the_escapes(data, len)) return;
  }

  // **The two kilobytes of history, here and only once**: the first byte a person types at the prompt is the moment the
  // history is worth having, and every path below this line may use it (docs/30, docs/75).
  ensure_the_history();

  for (size_t i = 0; i < len; ++i) {
    const char c = data[i];

    // A terminal sends \r\n; the second half is not a new command.
    if (c == '\n' && g_last_was_cr) {
      g_last_was_cr = false;
      continue;
    }
    g_last_was_cr = (c == '\r');

    // **A closed session opens again only with the Enter of a terminal** (0.158.0): a serial port cannot be hung
    // up, so the session is not closed at all —the board says so and starts again when the person presses Enter—
    // and nothing else counts as a line: a letter typed while it is closed is not the first letter of anything,
    // and an escape is not a key (docs/30, docs/50).
    if (!g_session_open) {
      if (c != '\r' && c != '\n') continue;
      g_session_open = true;
      g_editor.reset();
      newline();
      out("login: a new session\r\n");
      say_the_banner();
      prompt();
      // **And the lock returns** (0.190.184): the wake by the console and this Enter are the same moment, so the chip must not be able to
      // fall asleep again while the person is at the prompt (docs/60).
      sync_the_wire_lock();
      continue;
    }

    // **`log follow` has the keyboard while it lasts** (0.190.185): the bytes of a person who is watching a stream are not the first
    // letters of a line —the prompt is not asking for one—, so the only two that mean anything are the two that stop it:
    // Control+C and **one** Escape, caught here before the escape parser turns them into a key of a sequence (docs/30).
    if (g_log_follow) {
      if (c == 0x03 || c == 0x1b) {
        g_log_follow = false;
        log_echo(!a_wire_console());
        newline();
        out("log: not following any more\r\n");
        prompt();
      }
      continue;
    }

    // **Ctrl+D is `exit`** (0.158.0): in the interpreter it leaves the session of Lua, which is what it has always
    // done, and at the prompt of the shell it closes the session of the console, because the end of the input of a
    // terminal and the four letters `exit` are the same wish. The line being typed is discarded and not run
    // (docs/30, docs/85).
    if (c == 0x04) {
      g_editor.reset();
      newline();
      if (g_lua) {
        leave_lua();
      } else {
        close_console_session();
      }
      prompt();
      continue;
    }

    // **An escape starts a key, not a command.** Three lone ESC still stop the radio, but an arrow is
    // `ESC [ A` and is one press: the parser keeps its state when the sequence arrives in pieces
    // (docs/30, docs/85).
    if (c == 0x1b) {
      g_escape = Escape::kEsc;
      if (native_running() && ++g_esc >= kEscToStop) {
        g_esc = 0;
        g_escape = Escape::kNone;
        if (stop_radio_now()) {
          newline();
          out("radio: stopped\r\n");
          prompt();
        }
      } else if (!native_running()) {
        g_esc = 0;
      }
      continue;
    }

    bool consumed = true;
    if (g_escape == Escape::kEsc) {
      if (c == '[') {
        g_escape = Escape::kCsi;
        g_esc = 0;
      } else if (c == 'O') {
        g_escape = Escape::kSs3;
        g_esc = 0;
      } else {
        // A lone ESC that is not a sequence: drop it and let the byte be a normal key.
        g_escape = Escape::kNone;
        g_esc = 0;
        consumed = false;
      }
    } else if (g_escape == Escape::kCsi) {
      g_esc = 0;
      if (c >= '0' && c <= '9') {
        g_csi_number = static_cast<uint32_t>(c - '0');
        g_escape = Escape::kCsiNum;
      } else {
        switch (c) {
          case 'A': if (g_editor.previous()) redraw_line(); break;
          case 'B': if (g_editor.next()) redraw_line(); break;
          case 'C': if (g_editor.right()) redraw_line(); break;
          case 'D': if (g_editor.left()) redraw_line(); break;
          case 'H': if (g_editor.home()) redraw_line(); break;
          case 'F': if (g_editor.end()) redraw_line(); break;
          default: break;
        }
        g_escape = Escape::kNone;
      }
    } else if (g_escape == Escape::kCsiNum) {
      if (c >= '0' && c <= '9') {
        g_csi_number = g_csi_number * 10 + static_cast<uint32_t>(c - '0');
      } else {
        if (c == '~') {
          switch (g_csi_number) {
            case 1: if (g_editor.home()) redraw_line(); break;
            case 3: if (g_editor.erase_forward()) redraw_line(); break;
            case 4: if (g_editor.end()) redraw_line(); break;
            default: break;
          }
        } else {
          switch (c) {
            case 'A': if (g_editor.previous()) redraw_line(); break;
            case 'B': if (g_editor.next()) redraw_line(); break;
            case 'C': if (g_editor.right()) redraw_line(); break;
            case 'D': if (g_editor.left()) redraw_line(); break;
            case 'H': if (g_editor.home()) redraw_line(); break;
            case 'F': if (g_editor.end()) redraw_line(); break;
            default: break;
          }
        }
        g_escape = Escape::kNone;
      }
    } else if (g_escape == Escape::kSs3) {
      switch (c) {
        case 'A': if (g_editor.previous()) redraw_line(); break;
        case 'B': if (g_editor.next()) redraw_line(); break;
        case 'C': if (g_editor.right()) redraw_line(); break;
        case 'D': if (g_editor.left()) redraw_line(); break;
        case 'H': if (g_editor.home()) redraw_line(); break;
        case 'F': if (g_editor.end()) redraw_line(); break;
        default: break;
      }
      g_escape = Escape::kNone;
    } else {
      consumed = false;
    }
    if (consumed) continue;

    if (c == '\r' || c == '\n') {
      newline();
      // **The command is done by the turn and here it is only read** (0.190.245): the line goes to the queue the same way the one the terminal edits
      // does, and the prompt at the end is put by whoever executes it. An empty line goes there too: it is how a closed session is opened and how the
      // prompt comes back, so it is nothing to do here (docs/30, docs/50).
      if (!g_editor.empty()) {
        hand_the_line_over(g_editor.data());
        g_editor.remember();
      } else {
        g_editor.reset();
        hand_the_line_over("");
      }
    } else if (c == 0x7f || c == 0x08) {
      // **At the end of the line only the character goes** (0.190.190, the owner: *«can we make the keyboard on the serial port more responsive? … sometimes
      // typing is hard»*): rewriting the whole line for every key, writing a long command costs seven bytes of prompt plus the whole
      // line **on every key**, and that grows with what you have written. With the cursor at the far right, a `\b \b` is the same drawing and
      // three bytes. When the cursor is in the middle —or there are spaces to erase— it is rewritten, which is when the redraw is what is needed (docs/30, docs/85).
      const bool at_the_end = (g_editor.cursor() == g_editor.length());
      if (g_editor.backspace()) {
        if (at_the_end) {
          out("\b \b");
          if (g_visible > g_prompt_len) --g_visible;
        } else {
          redraw_line();
        }
      }
    } else if (c >= 0x20 && c < 0x7f) {
      g_esc = 0;
      const bool at_the_end = (g_editor.cursor() == g_editor.length());
      if (g_editor.insert(c)) {
        if (at_the_end) {
          // **A byte and nothing else**: the line grows to the right and the terminal already has the rest, so what is written is the
          // character that has been pressed and not the line (docs/30, docs/85).
          out_bytes(&c, 1);
          ++g_visible;
        } else {
          redraw_line();
        }
      }
    }
  }
}

// ---------------------------------------------------------- the sessions (0.159.0)
//
// **The shell is the system's and not the wire's**: whoever calls `open_session` gets a handle and talks to a shell
// through three pipes —the lines in, the answers out, the complaints out— with no console in the middle, no prompt
// and no echo. The work of the line is the same `execute` the console uses, which is the whole point: one shell, two
// doors (docs/30, docs/75).

uint8_t open_session(char* why, size_t why_cap) {
  for (uint8_t i = 0; i < kMaxSessions; ++i) {
    Session& session = g_sessions[i];
    if (session.in_use) continue;
    session.in_use = true;
    session.line_used = 0;
    session.close_asked = false;
    // **A session is born of plain text** (0.192.45): the glass of an app is not a terminal and a code there is a row of letters.
    session.ansi = false;
    session.out = Ring();
    session.err = Ring();
    session.out.bytes = static_cast<uint8_t*>(malloc(kSessionOutBytes));
    session.err.bytes = static_cast<uint8_t*>(malloc(kSessionErrBytes));
    if (session.out.bytes == nullptr || session.err.bytes == nullptr) {
      // **A session without its pipes is not half a session**: what was asked for goes back and the caller is told,
      // because an app that got a handle it cannot read from is an app that hangs (docs/30, docs/75).
      free(session.out.bytes);
      free(session.err.bytes);
      reset_session(session);
      if (why != nullptr && why_cap > 0) {
        snprintf(why, why_cap, "no room for the pipes of a session");
      }
      return 0;
    }
    session.out.cap = static_cast<uint16_t>(kSessionOutBytes);
    session.err.cap = static_cast<uint16_t>(kSessionErrBytes);
    return static_cast<uint8_t>(i + 1);  // ids are one based: zero is the console
  }
  if (why != nullptr && why_cap > 0) {
    snprintf(why, why_cap, "this board holds %u session%s at a time", static_cast<unsigned>(kMaxSessions),
             (kMaxSessions == 1) ? "" : "s");
  }
  return 0;
}

void close_session(uint8_t id) {
  Session* session = session_of(id);
  if (session == nullptr) return;
  free(session->out.bytes);
  free(session->err.bytes);
  reset_session(*session);
}

bool session_open(uint8_t id) { return session_of(id) != nullptr; }

// **One line of a session runs as the console's would**, with the shell's words going to its own pipe: the sink is
// the one number that says it, and it is asked and given back around the call so a command that prints by another
// road still prints to the console (docs/30).
void run_session_line(uint8_t id, Session& session) {
  char line[kSessionLineBytes];
  const uint16_t used = session.line_used;
  memcpy(line, session.line, used);
  line[used] = '\0';
  session.line_used = 0;
  if (used == 0) return;

  const uint8_t was = g_sink;
  g_sink = id;
  execute(line);
  g_sink = was;
  if (session.close_asked) close_session(id);  // `exit` or `logout`, asked by the line itself
}

bool session_write(uint8_t id, const char* data, size_t len) {
  Session* session = session_of(id);
  if (session == nullptr || data == nullptr) return false;
  for (size_t i = 0; i < len; ++i) {
    const char c = data[i];
    // A pipe carries `\n` and a terminal `\r\n`: one Enter and not two (docs/30).
    if (c == '\r') continue;
    if (c == '\n') {
      run_session_line(id, *session);
      // The line may have closed the session, and the pipes with it.
      if (!session_open(id)) return true;
      continue;
    }
    if (static_cast<size_t>(session->line_used) + 1 >= sizeof(session->line)) {
      // **A line that does not fit is said and not grown**: the block of a session is fixed and a name of a command
      // is a hundred and twenty-eight bytes (docs/30, docs/75).
      session->err.put("line too long\r\n", 15);
      session->line_used = 0;
      continue;
    }
    session->line[session->line_used++] = c;
  }
  return true;
}

size_t session_read(uint8_t id, char* out, size_t cap) {
  Session* session = session_of(id);
  return (session == nullptr) ? 0 : session->out.get(out, cap);
}

size_t session_read_error(uint8_t id, char* out, size_t cap) {
  Session* session = session_of(id);
  return (session == nullptr) ? 0 : session->err.get(out, cap);
}

uint32_t session_dropped(uint8_t id) {
  Session* session = session_of(id);
  return (session == nullptr) ? 0 : (session->out.dropped + session->err.dropped);
}

// **The prompt commands, in a single list** (0.189.9): the words a person can type, in the order `help` says them.
// It is the list the app of the shell offers in its menu (`sys.commands()`), so a person picks a command instead of typing
// it, and it is the same list `help` walks for its lines —one list and not two, because two lists of the same commands is
// one list that will disagree with itself (docs/30).
const char* const kCommandNames[] = {
    // **In the order of `help`, and with what really exists** (0.192.91): the list had eighteen words that no hand of this shell
    // answered —`battery`, `touch`, `imu`, `cd`, `rm`, `date`, `tz`, `fonts`…, which are **apps** and not commands— and it was missing nine of
    // the ones that do (`bt`, `power`, `gps`, `open`, `http`, `verbose`, `button`, `exit`, `logout`): the tab offered what does not exist
    // and hid what does exist. Now the list is the one of `help`, in its order, and the proof is that the two can be compared
    // (docs/30, docs/45).
    "help",     "version",  "caps",     "mem",      "sessions",
    "apps",     "mounts",   "cfg",      "splash",   "screenshot",
    "panel",    "rotate",   "run",      "kill",     "home",
    "wifi",     "provision", "bt",       "ntp",      "http",
    "repo",     "alarm",    "load",
#if LUNOK_MEMORY_GUARDS
    "heapguard",
#endif
    "power",    "led",      "serial",   "gps",      "button",
    "sleep",    "open",     "ls",       "cat",      "hexdump",
    "mkdir",    "rmdir",    "cp",       "mv",       "rm",
    "lua",      "log",      "stats",    "verbose",  "clear",
    "terminal", "ansi",     "reboot",   "poweroff", "deepsleep",
    "exit",     "logout",   "?",
};

// **The command names for the terminal's tab** (0.190.222): the table above is the usual one and a copy of it is not made, because what
// the terminal completes and what `help` lists can never disagree (docs/30, docs/45).
const char* const* command_names(uint8_t& count) {
  count = static_cast<uint8_t>(sizeof(kCommandNames) / sizeof(kCommandNames[0]));
  return kCommandNames;
}

// **What the app of the shell asks for** (0.189.9): the names, and how many there are. The pointers are this file's and they
// outlive the call, which is what a caller needs to print or list them (docs/30).
uint8_t shell_commands(const char** names, uint8_t cap) {
  const uint8_t total = static_cast<uint8_t>(sizeof(kCommandNames) / sizeof(kCommandNames[0]));
  if (names == nullptr || cap == 0) return total;
  const uint8_t copied = (total < cap) ? total : cap;
  for (uint8_t i = 0; i < copied; ++i) names[i] = kCommandNames[i];
  return copied;
}

// **The table the interpreter reads** (0.159.0): the kernel is the only one that knows how a session is opened and
// given back, and `luabind` never includes the kernel, so the six calls arrive as six function pointers
// (docs/20, docs/30).
void install_shell_ops() {
  luabind::set_shell_ops(luabind::ShellOps{&open_session, &close_session, &session_write, &session_read,
                                           &session_read_error, &session_dropped, &shell_commands});
}



// **`filtra_ansi`: the code carries the codes and this filter decides whether they reach the line** (0.190.226, the owner: *«all the outputs have
// ansi, but with this option it is filtered before being sent to the line»*). With the colour on, the text passes as it is; with the colour off,
// every sequence `ESC [ … <final letter>` goes whole —and a lone `ESC` too—, and what is left is the same text without formatting. It is the only
// way for a session without a terminal to receive what has to be read and not what has to be drawn (docs/30, docs/50, docs/85).
//
// **And the measurement of the sequence lives in a single function**, because the whole filter and the one that writes in pieces must count it the same: an
// `ESC [` without a final takes the rest —a broken line cannot leave half a sequence on the screen of someone who cannot read it— and what
// this code does not use (`ESC ] … BEL`, the character sets) goes too (docs/30, docs/50).
size_t skip_the_escape(const char* text, size_t len, size_t at) {
  ++at;
  if (at >= len) return at;
  const char kind = text[at];
  if (kind == '[') {
    ++at;
    while (at < len) {
      const unsigned char d = static_cast<unsigned char>(text[at]);
      ++at;
      if (d >= 0x40 && d <= 0x7e) break;
    }
    return at;
  }
  if (kind == ']' || kind == '(' || kind == ')') {
    ++at;
    while (at < len && static_cast<unsigned char>(text[at]) != 0x07) ++at;
    if (at < len) ++at;
    return at;
  }
  return at;
}

bool ansi_on() { return g_ansi; }

size_t filter_ansi(const char* text, size_t len, char* out, size_t cap) {
  if (text == nullptr || out == nullptr || cap == 0) return 0;
  size_t used = 0;
  size_t at = 0;
  while (at < len && used + 1 < cap) {
    if (static_cast<unsigned char>(text[at]) == 0x1b && !g_ansi) {
      at = skip_the_escape(text, len, at);
      continue;
    }
    out[used++] = text[at++];
  }
  out[used] = '\0';
  return used;
}

}  // namespace shell
}  // namespace kernel
