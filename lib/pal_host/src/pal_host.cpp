// PAL for POSIX, used by the emulator and by the native tests.
//
// There is no threading here on purpose: the emulator is single threaded, and
// "block until an event or a deadline" becomes select() on stdin.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <chrono>
#include <thread>

#include <csignal>

#include <sys/ioctl.h>
#include <sys/select.h>
#include <termios.h>
#include <unistd.h>

#include "pal/pal.h"

namespace {

// How many times the console was flushed. It lives outside `pal` because the tests ask for
// it by name (`pal_host::console_flushes`) and the object of the PAL is private (docs/85).
uint32_t g_flushes = 0;

// **What the terminal was, in a place a signal handler may read** (0.110.0): `atexit` is not reached by a process that
// dies on a fault or on a signal, and the raw mode of this emulator —a key at a time, no echo, no line— then stays in the
// terminal of whoever ran the tests until a `reset`. The handler restores this and lets the signal kill the process as
// it would have (docs/80, docs/85, docs/92).
struct termios g_saved_terminal;
volatile sig_atomic_t g_terminal_is_raw = 0;

// **Putting the terminal back from a handler**: `ioctl` is on the list of the calls a signal handler may make, and
// `tcsetattr` is not, which is why the restore of the way out is this one and not the class's (docs/85).
void put_the_terminal_back_now() {
  if (g_terminal_is_raw == 0) return;
  g_terminal_is_raw = 0;
  ioctl(STDIN_FILENO, TCSETS, &g_saved_terminal);
}

// The handler: the terminal goes back and the signal kills the process with the signal it was, so a suite that stops on
// a fault still says how it stopped.
void on_the_way_out(int number) {
  put_the_terminal_back_now();
  std::signal(number, SIG_DFL);
  std::raise(number);
}

// The speed of the console, when it is a wire and not a file: zero is no wait at all, which is what
// a test wants, and the emulator asks for 115200 (docs/85).
uint32_t g_baud = 0;
// **Whether the console of this run can be hung up** (0.158.0): off is a serial port —the board— and it is the
// default, because a console that is a file or a pipe is nobody's session (docs/30, docs/85).
bool g_virtual_terminal = false;
int64_t g_wire_free_ns = 0;  // when the last byte handed over would finish leaving the UART
// **The emulator console's second mouth** (0.196.0): the mirror and whether it is already inside, as on the board's wire.
pal::IConsole::Mirror g_console_mirror = nullptr;
bool g_in_the_mirror = false;
// **What the heap costs and what the extra memory moves**, in nanoseconds a node of the allocator's
// walk and bytes a microsecond (docs/85). Zero is the PC's heap: it answers at once, which is what every
// test wants, and the emulator sets the numbers of the board's allocator and its PSRAM.
uint32_t g_step_ns = 0;
uint32_t g_bytes_per_us = 0;
// What a wait that expired costs before its deadline is delivered, in microseconds (docs/85).
uint32_t g_dispatch_us = 0;
// The longest a wait of the queue may block: zero is a wait that lasts as long as it was told (docs/85).
uint32_t g_wait_slice_ms = 0;
// **What the host looks at while the kernel waits for a person** (0.190.3): the emulator's window and the finger on its
// glass, and null on a run with no window and in every test (docs/85).
bool (*g_pump)(void*) = nullptr;
void* g_pump_ctx = nullptr;
uint32_t g_walk_ns = 0;  // what the walks have run up but not yet paid

// **The two homes of the board's memory, each one a heap of its own** (docs/75, docs/85). The PC has
// memory and no chip to be faithful to, so both homes start without a region —a plain heap, nothing
// counted— and the model of the board the run is emulating gives them theirs when the run begins
// (`set_memory_bytes`). 0 is the board's own RAM and 1 is its extra memory (the PSRAM of the Paper).
//
// A home is **one region of bytes cut into chunks**, and the chunks tile it: `size` is the whole chunk,
// header included, and `prev_size` is the one before it, so a release can look at both neighbours. The
// free ones are also chained by `next_free`, which is what the allocator walks, and a block that is let
// go is merged with a free neighbour —that is what keeps a heap from turning into confetti— while the
// pieces that no longer touch stay apart, which is what a real heap does and what makes a block of a
// page fail on a heap with a page free in pieces (docs/75).
struct Chunk {
  uint32_t size;       // the whole chunk, header included, a multiple of eight
  uint32_t prev_size;  // the chunk before this one, or 0 at the start of a region
  uint32_t next_free;  // the next free chunk, as an offset in the region, or kNoChunk
  uint8_t home;
  uint8_t used;
  uint16_t pad;
};
static_assert(sizeof(Chunk) == 16, "a chunk header is sixteen bytes, as the board's allocator costs one");

constexpr size_t kChunkHeader = sizeof(Chunk);
constexpr size_t kAlign = 8;
// The smallest piece worth keeping apart: a header and the alignment of a small object.
constexpr size_t kMinSplit = kChunkHeader + 32;
constexpr uint8_t kHome = 0;
constexpr uint8_t kExtra = 1;
// A block of a home that has no ceiling: it comes from the PC's heap and nothing is counted.
constexpr uint8_t kPlain = 255;
constexpr uint32_t kNoChunk = 0xFFFFFFFFu;

struct Home {
  uint8_t* base = nullptr;
  size_t size = 0;      // bytes of the region, and the ceiling while it is there
  size_t used = 0;      // the chunks that are taken, headers included
  size_t peak = 0;
  uint32_t free_head = kNoChunk;
};
Home g_home[2];

size_t round_up(size_t bytes) { return (bytes + (kAlign - 1)) & ~(kAlign - 1); }
size_t round_down(size_t bytes) { return bytes & ~(kAlign - 1); }

Chunk* chunk_at(const Home& home, size_t offset) {
  return reinterpret_cast<Chunk*>(home.base + offset);
}

size_t chunk_offset(const Home& home, const Chunk* chunk) {
  return static_cast<size_t>(reinterpret_cast<const uint8_t*>(chunk) - home.base);
}

// **The next chunk in memory**, or nullptr at the end of the region.
Chunk* chunk_after(const Home& home, const Chunk* chunk) {
  const size_t end = chunk_offset(home, chunk) + chunk->size;
  if (end >= home.size) return nullptr;
  return chunk_at(home, end);
}

// The `prev_size` of the chunk that follows is what points back, and it has to be kept true every time
// a chunk changes size: a neighbouring block that moved would otherwise merge with the wrong bytes.
void fix_prev_of_next(const Home& home, Chunk* chunk) {
  Chunk* next = chunk_after(home, chunk);
  if (next != nullptr) next->prev_size = chunk->size;
}

void free_list_remove(Home& home, const Chunk* chunk) {
  const size_t wanted = chunk_offset(home, chunk);
  uint32_t offset = home.free_head;
  uint32_t previous = kNoChunk;
  while (offset != kNoChunk) {
    Chunk* node = chunk_at(home, offset);
    if (offset == wanted) {
      if (previous == kNoChunk) {
        home.free_head = node->next_free;
      } else {
        chunk_at(home, previous)->next_free = node->next_free;
      }
      node->next_free = kNoChunk;
      return;
    }
    previous = offset;
    offset = node->next_free;
  }
}

void free_list_push(Home& home, Chunk* chunk) {
  chunk->next_free = home.free_head;
  home.free_head = static_cast<uint32_t>(chunk_offset(home, chunk));
}

size_t home_free(uint8_t home) {
  const Home& h_home = g_home[home];
  if (h_home.base == nullptr) return 0;
  return (h_home.used < h_home.size) ? (h_home.size - h_home.used) : 0;
}

size_t home_lowest(uint8_t home) {
  const Home& h_home = g_home[home];
  if (h_home.base == nullptr) return 0;
  return (h_home.peak < h_home.size) ? (h_home.size - h_home.peak) : 0;
}

// **The biggest block a home could hand out now**: the free chunks are not one heap, and a page that
// does not fit in any of them is a page that fails with room to spare (docs/75).
size_t home_largest(uint8_t home) {
  const Home& h_home = g_home[home];
  size_t largest = 0;
  uint32_t offset = h_home.free_head;
  while (offset != kNoChunk) {
    const Chunk* node = chunk_at(h_home, offset);
    const size_t payload = (node->size > kChunkHeader) ? (node->size - kChunkHeader) : 0;
    if (payload > largest) largest = payload;
    offset = node->next_free;
  }
  return largest;
}

// **What a walk costs**, in nanoseconds, saved until it is a microsecond or more: a heap that is not
// walking does not sleep, and the walks of a script add up to what they would cost on the board. The
// board's allocator is not a list of every block —a bitmap of levels finds a free chunk in a handful of
// steps—, so **a walk stops costing after sixteen nodes**: what the emulator charges is what the chip's
// allocator costs and not the length of this emulator's own list (docs/75, docs/85).
const size_t kMaxWalkSteps = 16;

void pay_walk(size_t steps) {
  if (g_step_ns == 0) return;
  if (steps > kMaxWalkSteps) steps = kMaxWalkSteps;
  g_walk_ns += static_cast<uint32_t>(steps) * g_step_ns;
  if (g_walk_ns >= 1000) {
    pal::delay_us(g_walk_ns / 1000);
    g_walk_ns %= 1000;
  }
}

// A block that has to move is copied through the bus, and the PSRAM moves twenty megabytes a second:
// a page of canvas that changes home costs what the board would pay for it (docs/75).
void pay_copy(size_t bytes) {
  if (g_bytes_per_us == 0 || bytes == 0) return;
  pal::delay_us(static_cast<uint32_t>((bytes + g_bytes_per_us - 1) / g_bytes_per_us));
}

int64_t now_ns() {
  const auto now = std::chrono::steady_clock::now().time_since_epoch();
  return std::chrono::duration_cast<std::chrono::nanoseconds>(now).count();
}

void sleep_until(int64_t when_ns) {
  const int64_t wait = when_ns - now_ns();
  if (wait <= 0) return;
  std::this_thread::sleep_for(std::chrono::nanoseconds(wait));
}

// **The wire has two directions and both cost the same**: a byte that arrives from the terminal is ten
// bits at the speed of the port, so a line that is pasted into the emulator arrives over the time it
// would take to type it and not as a block that appears at once. Zero —the default and every test— is a
// console that answers when it is read (docs/85).
void wire_receive(size_t bytes) {
  if (g_baud == 0 || bytes == 0) return;
  const int64_t ns_per_byte = 10000000000LL / static_cast<int64_t>(g_baud);
  if (ns_per_byte <= 0) return;
  sleep_until(now_ns() + static_cast<int64_t>(bytes) * ns_per_byte);
}

}  // namespace

namespace pal {
namespace {

const uint16_t kQueueLength = 16;

// **The seed the run asked for**, zero for "this machine's own": `pal::set_random_seed`.
uint32_t g_seed_request = 0;

class HostSystem : public ISystem, public IQueue, public IConsole {
 public:
  bool bring_up() {
    // **The state that is saved is the one of a terminal nobody has touched** (0.88.17): `bring_up` runs once per test
    // of the suites that boot the interpreter again and again —`test_luabind` says `pal::init()` forty-three times in one
    // run— and a second `tcgetattr` saved the raw mode that the first call had just put there. The restore at the end of
    // the process then put the **raw** mode back, and the terminal of whoever ran the tests was left with no echo and no
    // line until a `reset` (found the 4/11, docs/80, docs/85).
    if (!raw_active_ && isatty(STDIN_FILENO) != 0 && tcgetattr(STDIN_FILENO, &saved_) == 0) {
      struct termios raw = saved_;
      raw.c_lflag &= static_cast<tcflag_t>(~(ICANON | ECHO));
      raw.c_cc[VMIN] = 0;
      raw.c_cc[VTIME] = 0;
      if (tcsetattr(STDIN_FILENO, TCSANOW, &raw) == 0) {
        raw_active_ = true;
        g_saved_terminal = saved_;
        g_terminal_is_raw = 1;
      }
    }
    // **Where the numbers of this run come from**: the seed the run asked for —`--seed` of the emulator, and a case
    // that needs the same page twice— or, when it asked for none, the clock in nanoseconds and the process, so that two
    // runs are not the same run (docs/20, docs/85).
    seed_ = (g_seed_request != 0) ? g_seed_request
                                  : (static_cast<uint32_t>(now_ns()) ^ static_cast<uint32_t>(getpid() << 8));
    if (seed_ == 0) seed_ = 0x9e3779b9u;
    return true;
  }

  void restore_terminal() {
    if (!raw_active_) return;
    tcsetattr(STDIN_FILENO, TCSANOW, &saved_);
    raw_active_ = false;
    g_terminal_is_raw = 0;
  }

  // ISystem -----------------------------------------------------------------

  IQueue* queue() override { return this; }
  IConsole* console() override { return this; }

  int64_t millis() const override { return now_ns() / 1000000; }
  int64_t micros() const override { return now_ns() / 1000; }

  void reboot() override { reboot_ = true; }
  bool reboot_requested() const override { return reboot_; }
  // **And the restart the host has served** (0.192.7): this process is the chip, so the `kernel::boot` that comes after a restart is
  // done here and the flag goes down with it —a flag left up would stop the run it has just started (docs/85).
  void the_restart_is_done() override { reboot_ = false; }

  uint32_t random() override {
    // xorshift32: **deterministic when the seed is, which is the whole point of `--seed`**, and it is stepped here so
    // that a caller that asks twice gets two numbers and not the clock again (docs/85).
    seed_ ^= seed_ << 13;
    seed_ ^= seed_ >> 17;
    seed_ ^= seed_ << 5;
    return seed_;
  }

  HeapInfo heap() const override {
    // **The board's own RAM, with the board's books**: when the run gave the emulator the memory of the
    // model, these are the two numbers `mem` reads on the glass —what is left and the least that was
    // left— counted on everything the system and the apps took through `pal::extra_memory()` (docs/75,
    // docs/85). A run with no ceilings says so instead of inventing a number.
    HeapInfo info;
    info.valid = (g_home[kHome].base != nullptr);
    info.free_bytes = static_cast<uint32_t>(home_free(kHome));
    info.min_free_bytes = static_cast<uint32_t>(home_lowest(kHome));
    info.largest_free_bytes = static_cast<uint32_t>(home_largest(kHome));
    // **And the whole region of the model** (0.192.92): the bytes the run gave this home, which is what `free` is read against. A home with
    // no ceiling has no total to tell, and zero is that answer (docs/75, docs/85).
    info.total_bytes = static_cast<uint32_t>(g_home[kHome].size);
    return info;
  }

  // **The host has no task of its own to measure**: the process has a stack the kernel gave it and nobody
  // here knows where it started (-1 is "not measured", which is not zero, docs/75).
  int32_t stack_free() const override { return -1; }

  // IQueue ------------------------------------------------------------------

  bool push(const Event& ev, uint32_t timeout_ms) override {
    (void)timeout_ms;  // never full at the sizes we use; see capacity below
    if (count_ == kQueueLength) return false;
    ring_[tail_] = ev;
    tail_ = static_cast<uint16_t>((tail_ + 1) % kQueueLength);
    ++count_;
    return true;
  }

  bool pop(Event& out, int32_t timeout_ms) override {
    if (count_ == 0) wait_for_input(timeout_ms);
    // **A wait that has expired with nothing is a look at the window** (0.190.3): the turn of the kernel is not the only
    // place a host may be looked at, because a page that waits for a person —or a paint that waits for its ink— is inside
    // the kernel and not coming back to it. Without this a window that is waiting for a `Dismiss` stops answering the
    // window manager and the mouse never reaches its glass (found on the window, docs/85).
    if (count_ == 0 && g_pump != nullptr) g_pump(g_pump_ctx);
    if (count_ == 0) return false;
    out = ring_[head_];
    head_ = static_cast<uint16_t>((head_ + 1) % kQueueLength);
    --count_;
    return true;
  }

  uint16_t size() const override { return count_; }
  uint16_t capacity() const override { return kQueueLength; }

  // IConsole ----------------------------------------------------------------

  // **And the mirror, as on the board's wire** (0.196.0): what a second reader gets is what the console gets, and the emulator has it too
  // so that a test can see what the radio would see (docs/85).
  void mirror(pal::IConsole::Mirror sink) override { g_console_mirror = sink; }

  size_t write(const void* data, size_t len) override {
    if (g_console_mirror != nullptr && len > 0 && !g_in_the_mirror) {
      g_in_the_mirror = true;
      g_console_mirror(static_cast<const uint8_t*>(data), len);
      g_in_the_mirror = false;
    }
    // **One wire, and in the order it was written.** On the board the kernel's own lines (`printf`) and
    // the console go out of the same UART, so the order of the two is the order they were produced
    // here a `printf` sits in a buffer of its own while the console writes with `::write`, and the boot
    // lines came out after the prompt and after an app's output (measured on the emulator, 1/11). What is
    // buffered is pushed out first (docs/85).
    ::fflush(stdout);
    if (g_baud == 0 || len == 0) {
      const ssize_t plain = ::write(STDOUT_FILENO, data, len);
      return (plain < 0) ? 0 : static_cast<size_t>(plain);
    }
    // The bytes go out at the speed of the wire, one slice at a time: a whole screen handed over in
    // one `write` and then a wait at the end would look like a paste, and what a person sees on the
    // glass is the characters arriving (docs/85). A byte is ten bits at 8N1, so 115200 baud is
    // 86,8 us per byte and a slice of two milliseconds is about twenty-three of them.
    const uint8_t* bytes = static_cast<const uint8_t*>(data);
    const int64_t ns_per_byte = 10000000000LL / static_cast<int64_t>(g_baud);
    uint32_t slice = static_cast<uint32_t>(2000000LL / ((ns_per_byte > 0) ? ns_per_byte : 1));
    if (slice == 0) slice = 1;
    size_t done = 0;
    while (done < len) {
      const size_t left = len - done;
      const uint32_t take = static_cast<uint32_t>((left < slice) ? left : slice);
      // The wire may still be busy with what was written before: wait for it to be free and only
      // then put this slice on, which is what the UART does when the buffer is full.
      const int64_t start = (now_ns() > g_wire_free_ns) ? now_ns() : g_wire_free_ns;
      sleep_until(start);
      const ssize_t n = ::write(STDOUT_FILENO, bytes + done, take);
      if (n <= 0) return done;
      g_wire_free_ns = start + static_cast<int64_t>(n) * ns_per_byte;
      done += static_cast<size_t>(n);
    }
    return done;
  }

  // A pipe to a person's terminal has no buffer of ours to wait for, but the count is
  // kept so a test can see that the kernel did ask before sleeping (docs/85).
  void flush() override {
    ::fflush(stdout);
    ++g_flushes;
  }

  size_t read(void* data, size_t len) override {
    if (len == 0) return 0;
    uint8_t* out = static_cast<uint8_t*>(data);
    size_t done = 0;
    // **What the queue took to tell a key from an idle stdin comes back first**: the queue may read one
    // byte to find out whether select() meant data or end of file, and the console is the owner of it
    // (docs/85).
    while (done < len && pushed_count_ > 0) {
      out[done++] = pushed_[0];
      --pushed_count_;
      memmove(pushed_, pushed_ + 1, pushed_count_);
    }
    if (done == len || input_eof_) return done;
    // A terminal in raw mode has VMIN=0: read() returns 0 when there is simply
    // no data yet, and that is NOT end of file. Ask select() first and only
    // treat a 0 that comes after "readable" as EOF. Getting this wrong declares
    // the console dead on the first empty poll and loses every later keystroke,
    // which is exactly what happened once.
    fd_set fds;
    FD_ZERO(&fds);
    FD_SET(STDIN_FILENO, &fds);
    struct timeval tv;
    tv.tv_sec = 0;
    tv.tv_usec = 0;
    const int ready = select(STDIN_FILENO + 1, &fds, nullptr, nullptr, &tv);
    if (ready <= 0) return done;
    if (FD_ISSET(STDIN_FILENO, &fds) == 0) return done;
    const ssize_t n = ::read(STDIN_FILENO, out + done, len - done);
    if (n < 0) return done;
    if (n == 0) {
      input_eof_ = true;  // the pipe is closed or the terminal went away
      return done;
    }
    // **A line pasted into the terminal arrives at the speed of the port**: the console hands it to the
    // kernel after the wire has carried it, which is what a person sees when they paste a script
    // (docs/85).
    wire_receive(static_cast<size_t>(n));
    return done + static_cast<size_t>(n);
  }

  // **The console of the emulator is a virtual terminal** (0.158.0) when the program that carries it says so: it is a
  // session somebody opened on a PC and can hang up, so `logout` ends the run. The default is a serial port, which
  // cannot hang up, and that is what a test wants —its console is a file and its case models the board— (docs/30,
  // docs/85). What the console is belongs to the console; what `logout` does with it is the shell's decision.
  bool virtual_terminal() const override { return g_virtual_terminal; }

 private:
  void wait_for_input(int32_t timeout_ms) {
    // **A wait is cut to the slice of the emulator**, when there is one: the window of the run and the finger on
    // its glass are looked at between waits, and a wait of six hundred milliseconds would be six hundred
    // milliseconds of a mouse that is not seen (docs/85, docs/90). The deadline is not lost: it is dispatched
    // on the slice that reaches it, and the next turn asks the queue again.
    int32_t slice = timeout_ms;
    if (g_wait_slice_ms > 0 && (slice < 0 || slice > static_cast<int32_t>(g_wait_slice_ms))) {
      slice = static_cast<int32_t>(g_wait_slice_ms);
    }
    if (input_eof_) {
      // Nothing can arrive any more: still honour the deadline, without spinning.
      sleep_ms(slice);
      dispatch_deadline(slice);
      return;
    }
    fd_set fds;
    FD_ZERO(&fds);
    FD_SET(STDIN_FILENO, &fds);

    struct timeval tv;
    struct timeval* ptv = nullptr;
    if (slice >= 0) {
      tv.tv_sec = slice / 1000;
      tv.tv_usec = (slice % 1000) * 1000;
      ptv = &tv;
    }

    const int ready = select(STDIN_FILENO + 1, &fds, nullptr, nullptr, ptv);
    if (ready <= 0 || FD_ISSET(STDIN_FILENO, &fds) == 0) {
      dispatch_deadline(slice);
      return;
    }
    // **Readable is not data.** A /dev/null or a pipe at EOF is readable for ever, and a console event
    // for it turns `pop(timeout)` into a spin: the native suite binds stdin to /dev/null, and three UI
    // tests and a long press failed on exactly this (docs/85). The byte is kept for the console, which
    // is the one that owns stdin, and a read of zero is the end of the input for good.
    if (pushed_count_ >= sizeof(pushed_)) {
      // The console has not taken what was already put aside: it will find the rest in stdin.
      Event ev;
      ev.type = kEventConsoleRx;
      ev.a = 0;
      ev.b = 0;
      push(ev, 0);
      return;
    }
    uint8_t byte = 0;
    const ssize_t n = ::read(STDIN_FILENO, &byte, 1);
    if (n <= 0) {
      if (n == 0) input_eof_ = true;
      sleep_ms(timeout_ms);
      dispatch_deadline(timeout_ms);
      return;
    }
    // The byte crossed the wire before the kernel could read it (docs/85).
    wire_receive(1);
    pushed_[pushed_count_++] = byte;
    Event ev;
    ev.type = kEventConsoleRx;
    ev.a = 0;
    ev.b = 0;
    push(ev, 0);
  }

  static void sleep_ms(int32_t timeout_ms) {
    if (timeout_ms <= 0) return;
    std::this_thread::sleep_for(std::chrono::milliseconds(timeout_ms));
  }

  static void sleep_us(int64_t us) {
    if (us <= 0) return;
    std::this_thread::sleep_for(std::chrono::microseconds(us));
  }

  // **A deadline is dispatched on the next turn and not the instant it expires**: the board's queue
  // wakes on a tick and the task that waited for it runs in the turn after, which is the extra
  // millisecond a promise of one costs there (measured, docs/75). Only when the run is paying the times
  // of the hardware (`--no-delay` leaves it at zero) and the wait had a deadline (docs/85).
  static void dispatch_deadline(int32_t timeout_ms) {
    if (g_dispatch_us > 0 && timeout_ms >= 0) sleep_us(static_cast<int64_t>(g_dispatch_us));
  }

  Event ring_[kQueueLength];
  uint16_t head_ = 0;
  uint16_t tail_ = 0;
  uint16_t count_ = 0;

  struct termios saved_;
  bool raw_active_ = false;
  bool input_eof_ = false;
  bool reboot_ = false;
  uint32_t seed_ = 1;
  // The byte the queue took from stdin to tell a key from an idle stdin, kept for the console.
  uint8_t pushed_[64];
  size_t pushed_count_ = 0;
};

HostSystem g_system;

// **The heap of a home, when the run gave it a ceiling**: a first fit over the free chunks, a split that
// leaves the rest for somebody else and a merge with a free neighbour on the way out. A block that does
// not fit anywhere is refused, which is what the board's allocator does; a block that does not fit but
// the heap has room for in pieces is refused too, and that is fragmentation (docs/75).
Chunk* head_of(void* block) { return static_cast<Chunk*>(block) - 1; }

// **The relief of a heap that is full** (0.179.0): the kernel's session memories go first, and the ask is tried again
// once. It is a pointer and not a call into the kernel because this layer is below it (docs/30, docs/75).
void (*g_relief)(void* keep, size_t bytes) = nullptr;
bool g_relieving = false;

// **Once and not in a circle**: the relief frees through `release()`, which does not allocate, but a relief that did
// would find the flag and be ignored instead of finding itself.
// **`keep` is the block the ask is about**, when it is about one: a block that is being moved must not be given back by
// the relief and then moved (0.179.6, docs/75).
void relieve(void* keep, size_t bytes) {
  if (g_relief == nullptr || g_relieving) return;
  g_relieving = true;
  g_relief(keep, bytes);
  g_relieving = false;
}

class HostExtraMemory : public IExtraMemory {
 public:
  // **The books, and the table that is theirs** (0.190.0): the emulator's books live in a block of this machine's heap —and not in
  // one of the two homes it simulates—, so a run that measures the memory of a board is not measuring its own list, and the table does not
  // point at itself because it does not go through any of the doors (docs/75, docs/85).
  void begin_the_books_once() {
    if (books_ != nullptr) return;
    // **The table comes from the memory this platform simulates** and not from the PC's (0.190.0): the eight kilobytes of the books are
    // part of what the board has, so `mem` counts them where it should and a run with `--mem-cap` does not see a board with eight kilobytes
    // more (docs/75, docs/85). And they do not go through the door, which is what makes the books not count themselves.
    void* table = take(kExtra, pal::kMemoryBookBytes);
    if (table == nullptr) table = take(kHome, pal::kMemoryBookBytes);
    if (table == nullptr) return;
    pal::memory_books_begin(table, pal::kMemoryBookBytes);
    books_ = table;
  }

  void* books() const override { return books_; }

  void open_the_books() override { begin_the_books_once(); }

  // **A block's home, by the header the way back already reads** (0.192.92): the emulator's two homes are two regions and
  // every chunk says which one it belongs to, so the map of the memory splits them the same way the board does with its pointers
  // (docs/75, docs/85). A block of a run with no ceilings is in neither of the two and it is not the extra memory.
  bool in_the_extra(const void* block) const override {
    if (block == nullptr) return false;
    const Chunk* chunk = head_of(const_cast<void*>(block));
    return chunk->home == kExtra;
  }

  // **The sizes have changed and the table was one of them** (0.190.0): `set_memory_bytes` gives the two homes back and makes them again with
  // the new ceilings, so the books of the old ones are books of nothing —and a table that is still pointed at is a table that is read
  // after it was freed (found by the suite, 18/11: a SIGSEGV on the second case of this file)— (docs/75, docs/85).
  void forget_the_books() { books_ = nullptr; }

  // **Does this run have the big house?** (0.192.94): the extra memory exists when the model of the board gave it a region, so a
  // run without ceilings —and the whole suite before `set_memory_bytes`— has none and the interpreter goes through the usual door (docs/75, docs/85).
  bool has_the_extra() const override { return g_home[kExtra].base != nullptr; }

  void* allocate(size_t bytes, bool prefer_extra) override {
    return take_and_book(bytes, prefer_extra, false, true);
  }
  void* try_allocate(size_t bytes, bool prefer_extra) override {
    return take_and_book(bytes, prefer_extra, false, false);
  }

  // **Only the extra memory** (0.192.94): no fallback to the board's RAM, which is all this door means (docs/75).
  void* allocate_in_the_extra(size_t bytes) override { return take_and_book(bytes, true, true, true); }
  void* try_allocate_in_the_extra(size_t bytes) override { return take_and_book(bytes, true, true, false); }

  void* resize(void* block, size_t bytes, bool prefer_extra) override {
    return resize_and_book(block, bytes, prefer_extra, false);
  }

  void* resize_in_the_extra(void* block, size_t bytes) override { return resize_and_book(block, bytes, true, true); }

  void release(void* block) override {
    if (block == nullptr) return;
    release_raw(block);
    pal::memory_book_released(block);
    pal::note_a_release();
  }

 private:
  // **One request and its row, one way or the other** (0.192.94): the four doors are two wishes —where a block may live and
  // whether the other home is allowed— and the books are written here so that no door can forget them (docs/75).
  void* take_and_book(size_t bytes, bool prefer_extra, bool only_extra, bool relieve_on_fail = true) {
    void* block = allocate_raw(bytes, prefer_extra, only_extra, relieve_on_fail);
    if (block != nullptr) {
      pal::memory_book_taken(block, bytes);
      // **And the heap counter, here because on the host there are no IDF hooks** (0.200.72): this is the lowest point this
      // board has, so it is the equivalent place —and never both at once, or it would be counted twice— (docs/75, docs/85).
      pal::note_an_allocation(static_cast<uint32_t>(bytes), pal::extra_memory().in_the_extra(block) ? 1u : 0u);
    }
    return block;
  }

  void* resize_and_book(void* block, size_t bytes, bool prefer_extra, bool only_extra) {
    void* moved = resize_raw(block, bytes, prefer_extra, only_extra);
    if (moved != nullptr) {
      pal::memory_book_moved(block, moved, bytes);
    } else if (block != nullptr && bytes == 0) {
      pal::memory_book_released(block);
    }
    return moved;
  }

 private:
  // **The table of the books is asked for once and not given back** (0.190.0): it is the list of every block of the run, so it lives as
  // long as the run does and it is never given back (docs/85).
  void* books_ = nullptr;

  void* allocate_raw(size_t bytes, bool prefer_extra, bool only_extra, bool relieve_on_fail = true) {
    if (bytes == 0) return nullptr;
    // **Only the big house** (0.192.94): a door that cannot fall back. What it does when the extra memory is full is what any other door
    // does when there is no room —the session memories of the apps are given back once and it is asked again— and nothing else (docs/75).
    if (only_extra) {
      if (void* block = take(kExtra, bytes)) return block;
      if (!relieve_on_fail) return nullptr;
      relieve(nullptr, bytes);
      return take(kExtra, bytes);
    }
    // **The same rule as the board** (0.151.20, `pal::take_from_the_extra`): a small block goes home while the
    // home keeps its floor and to the extra memory when it would lose it. An emulator that did otherwise would let a
    // test pass on a board that fails —which is exactly what this cost to find (docs/75, docs/85).
    const uint8_t first = take_from_the_extra(home_free(kHome), bytes, prefer_extra) ? kExtra : kHome;
    if (void* block = take(first, bytes)) return block;
    // **The other home before saying no**: a block is a block and the app does not have to know where
    // it lives. On the Paper this is what keeps a small font out of the PSRAM's way and a page of
    // canvas out of the chip's (docs/75).
    if (void* block = take((first == kExtra) ? kHome : kExtra, bytes)) return block;
    if (!relieve_on_fail) return nullptr;
    // **And what can be made again goes before the refusal** (0.179.0): the session memories of the apps, once, and
    // the ask is tried again in the two homes in the same order. It is a *failed* ask and not a heap that looks full: a
    // block that fits is never paid for with somebody's cache (0.179.6, docs/75).
    relieve(nullptr, bytes);
    if (void* block = take(first, bytes)) return block;
    return take((first == kExtra) ? kHome : kExtra, bytes);
  }

  void* resize_raw(void* block, size_t bytes, bool prefer_extra, bool only_extra) {
    if (block == nullptr) return allocate_raw(bytes, prefer_extra, only_extra, true);
    if (bytes == 0) {
      release_raw(block);
      return nullptr;
    }
    Chunk* chunk = head_of(block);
    if (chunk->home == kPlain) return plain_resize(block, bytes);
    // **And growing without changing house** (0.192.94): a block of the extra memory that changes size stays there, and one that cannot is a
    // refusal that leaves the block as it was (docs/75).
    if (only_extra) {
      if (chunk->home == kExtra) {
        if (void* same = grow(block, bytes)) return same;
        if (void* moved = move_into(block, bytes, kExtra)) return moved;
      } else if (void* moved = move_to(block, bytes, kExtra)) {
        return moved;
      }
      relieve(block, bytes);
      if (chunk->home == kExtra) {
        if (void* same = grow(block, bytes)) return same;
        return move_into(block, bytes, kExtra);
      }
      return move_to(block, bytes, kExtra);
    }
    const uint8_t want = take_from_the_extra(home_free(kHome), bytes, prefer_extra) ? kExtra : kHome;
    if (chunk->home == want) {
      if (void* same = grow(block, bytes)) return same;
      // The home that was asked for is full right here: the same block in the other one, and if that one
      // has no room either, **any other free piece of its own** —a block of eighty-eight kilobytes does not
      // need the space right behind it, only somewhere (docs/75).
      if (void* moved = move_to(block, bytes, (want == kExtra) ? kHome : kExtra)) return moved;
      if (void* moved = move_into(block, bytes, chunk->home)) return moved;
    } else {
      if (void* moved = move_to(block, bytes, want)) return moved;
      // **A block that cannot move stays where it is**: a resize that fails leaves the block untouched and
      // the caller decides, and the bytes it holds are not lost (docs/75).
      if (void* grown = grow(block, bytes)) return grown;
      if (void* moved = move_into(block, bytes, chunk->home)) return moved;
    }
    // **And the session memories go before the refusal here too** (0.179.0), with the block untouched and the same
    // three roads tried again. **The block that is being moved is not given back**: it is the one the ask is about, and a
    // realloc of what the relief has just freed is a block used after it was given away (0.179.6, docs/75).
    relieve(block, bytes);
    if (void* moved = move_to(block, bytes, want)) return moved;
    if (void* grown = grow(block, bytes)) return grown;
    return move_into(block, bytes, chunk->home);
  }

  void release_raw(void* block) {
    if (block == nullptr) return;
    Chunk* chunk = head_of(block);
    if (chunk->home == kPlain) {
      ::free(chunk);
      return;
    }
    Home& home = g_home[chunk->home];
    home.used = (home.used > chunk->size) ? (home.used - chunk->size) : 0;
    chunk->used = 0;
    // **The neighbours come back together**: a heap that let its free pieces stay apart would run out of
    // room with room to spare, and the pieces that no longer touch stay apart, which is the other half
    // of the truth (docs/75).
    Chunk* next = chunk_after(home, chunk);
    if (next != nullptr && !next->used) {
      free_list_remove(home, next);
      chunk->size += next->size;
      fix_prev_of_next(home, chunk);
    }
    if (chunk->prev_size != 0) {
      Chunk* previous = chunk_at(home, chunk_offset(home, chunk) - chunk->prev_size);
      if (!previous->used) {
        free_list_remove(home, previous);
        previous->size += chunk->size;
        fix_prev_of_next(home, previous);
        chunk = previous;
      }
    }
    free_list_push(home, chunk);
    pay_walk(1);
  }

 private:
  // A block in that home, or nullptr when no free chunk of it is big enough. The walk is the free list
  // and not every chunk, which is what the board's allocator walks (docs/85).
  static void* take(uint8_t home, size_t bytes) {
    Home& h_home = g_home[home];
    if (h_home.base == nullptr) return plain_take(bytes);
    const size_t want = round_up(bytes);
    uint32_t offset = h_home.free_head;
    uint32_t previous = kNoChunk;
    size_t steps = 0;
    while (offset != kNoChunk) {
      Chunk* node = chunk_at(h_home, offset);
      ++steps;
      if (node->size - kChunkHeader >= want) {
        if (previous == kNoChunk) {
          h_home.free_head = node->next_free;
        } else {
          chunk_at(h_home, previous)->next_free = node->next_free;
        }
        node->next_free = kNoChunk;
        carve(h_home, node, want);
        pay_walk(steps);
        return node + 1;
      }
      previous = offset;
      offset = node->next_free;
    }
    pay_walk(steps);
    return nullptr;
  }

  // The rest of a free chunk stays free if it is worth a chunk of its own; if it is not, the block keeps
  // it, because a header and a handful of bytes is not a block anybody can use (docs/85).
  static void carve(Home& home, Chunk* node, size_t want) {
    const size_t spare = node->size - kChunkHeader - want;
    if (spare >= kMinSplit) {
      node->size = static_cast<uint32_t>(kChunkHeader + want);
      Chunk* rest = chunk_at(home, chunk_offset(home, node) + node->size);
      rest->size = static_cast<uint32_t>(spare);
      rest->prev_size = node->size;
      rest->next_free = kNoChunk;
      rest->home = node->home;
      rest->used = 0;
      fix_prev_of_next(home, rest);
      free_list_push(home, rest);
    }
    node->used = 1;
    home.used += node->size;
    if (home.used > home.peak) home.peak = home.used;
  }

  // A block of a home with no ceiling: the PC's heap, and nothing counted (docs/85).
  static void* plain_take(size_t bytes) {
    Chunk* head = static_cast<Chunk*>(::malloc(bytes + kChunkHeader));
    if (head == nullptr) return nullptr;
    head->size = static_cast<uint32_t>(bytes);
    head->prev_size = 0;
    head->next_free = kNoChunk;
    head->home = kPlain;
    head->used = 1;
    return head + 1;
  }

  static void* plain_resize(void* block, size_t bytes) {
    Chunk* again = static_cast<Chunk*>(::realloc(head_of(block), bytes + kChunkHeader));
    if (again == nullptr) return nullptr;
    again->size = static_cast<uint32_t>(bytes);
    again->home = kPlain;
    return again + 1;
  }

  void* move_to(void* block, size_t bytes, uint8_t home) {
    Chunk* chunk = head_of(block);
    if (chunk->home == home) return grow(block, bytes);
    return move_into(block, bytes, home);
  }

  // **A block that does not grow where it is can go to any other spot of its memory**, not only to the other one: a
  // real heap does not ask that the block have the free room right behind it, and the one of the PSRAM of this emulator
  // said no to a block of 88 572 B with **four megabytes free** because the neighbour was taken and it only tried the
  // other home, which is the small one (found with the editor opening a file of 1.3 MB, 4/11) (docs/75).
  void* move_into(void* block, size_t bytes, uint8_t home) {
    Chunk* chunk = head_of(block);
    void* fresh = take(home, bytes);
    if (fresh == nullptr) return nullptr;
    size_t moved = chunk->size - kChunkHeader;
    if (moved > bytes) moved = bytes;
    memcpy(fresh, block, moved);
    // The bytes cross a bus: the PSRAM of the Paper moves twenty megabytes a second, and a block that
    // changes home is a copy (docs/75).
    pay_copy(moved);
    release(block);
    return fresh;
  }

  // The same block, bigger or smaller, in the home it already has. It grows into the chunk after it when
  // that one is free and big enough, and it gives the tail back when the caller asked for less; when
  // neither is possible the answer is nullptr and **the block is untouched** (docs/85).
  void* grow(void* block, size_t bytes) {
    Chunk* chunk = head_of(block);
    Home& home = g_home[chunk->home];
    const size_t want = round_up(bytes);
    const size_t capacity = chunk->size - kChunkHeader;
    size_t steps = 1;
    if (want > capacity) {
      Chunk* next = chunk_after(home, chunk);
      if (next == nullptr || next->used ||
          (chunk->size + next->size - kChunkHeader) < want) {
        pay_walk(steps);
        return nullptr;
      }
      free_list_remove(home, next);
      chunk->size += next->size;
      home.used += next->size;
      fix_prev_of_next(home, chunk);
      steps += 1;
    }
    const size_t spare = chunk->size - kChunkHeader - want;
    if (spare >= kMinSplit) {
      chunk->size = static_cast<uint32_t>(kChunkHeader + want);
      Chunk* rest = chunk_at(home, chunk_offset(home, chunk) + chunk->size);
      rest->size = static_cast<uint32_t>(spare);
      rest->prev_size = chunk->size;
      rest->next_free = kNoChunk;
      rest->home = chunk->home;
      rest->used = 0;
      fix_prev_of_next(home, rest);
      free_list_push(home, rest);
      home.used -= spare;
    }
    if (home.used > home.peak) home.peak = home.used;
    pay_walk(steps);
    return block;
  }
};

HostExtraMemory g_extra;

}  // namespace

// **The terminal goes back the way it was when the process ends, however it ends**: the raw mode is this emulator's —a key
// read one at a time, without echo and without a line— and it is not the shell's. `shutdown` puts it back, but a suite
// of this machine ends in `UNITY_END` and a program that stops on a failing assertion ends in `exit`, and neither of
// them calls it: the terminal of the person who ran the tests was left with no echo until a `reset` (found the 4/11,
// docs/80, docs/85).
void the_terminal_back() { g_system.restore_terminal(); }

bool init() {
  // **A test begins with a console that is a session** (0.190.187): the default used to be a serial port —«which cannot hang up, and that
  // is what a test wants»— and that stopped being true the day the cable started its session closed, held the sleep lock and kept the log
  // off the wire: a case that sends keys and then looks for `login:` or for a line of the log in `g_out` was testing a board that is not the
  // one it models. **What wants to model the cable says so** (`pal::set_virtual_terminal(false)`, as the `logout` cases of
  // `test_shell` do), and the real board does not pass through here: its `IConsole` is not this one and the interface's default is `false` (docs/30, docs/85).
  g_virtual_terminal = true;
  if (!g_system.bring_up()) return false;
  static bool hooked = false;
  if (!hooked) {
    hooked = true;
    atexit(&the_terminal_back);
    // **And a run that dies on a fault puts it back too**: a suite that stops on a segmentation fault, or an emulator killed
    // with a signal, ends without `atexit` and left the terminal of the person with no echo until a `reset`
    // (docs/80, docs/85).
    const int kFatal[] = {SIGSEGV, SIGBUS, SIGABRT, SIGTERM, SIGINT, SIGHUP, SIGQUIT};
    for (size_t i = 0; i < sizeof(kFatal) / sizeof(kFatal[0]); ++i) {
      std::signal(kFatal[i], &on_the_way_out);
    }
  }
  return true;
}

void shutdown() { g_system.restore_terminal(); }

// The host has no interrupt and no cache to lose, so this is the plain queue. It exists because the glass's interrupt handler is
// written once for every platform (0.190.206).
void wake_the_kernel_from_isr() {
  pal::IQueue* queue = g_system.queue();
  if (queue == nullptr) return;
  pal::Event ev = {};
  ev.type = kEventTouch;
  queue->push_from_isr(ev);
}

ISystem& system() { return g_system; }

IExtraMemory& extra_memory() { return g_extra; }

MemoryLeft memory_left(bool extra, bool with_largest) {
  const uint8_t home = extra ? kExtra : kHome;
  MemoryLeft out = {};
  out.counted = (g_home[home].base != nullptr);
  if (out.counted) {
    out.free_bytes = home_free(home);
    out.lowest_free_bytes = home_lowest(home);
    if (with_largest) out.largest_free_bytes = home_largest(home);
  }
  return out;
}

// **The room, from the spans of the home**: the emulator's heap is a list of its own and walking it is what the PC
// does for a living, which is why this PAL still answers `largest_free_bytes` and a board does not (docs/75, docs/85).
bool memory_can_give(bool extra, size_t bytes) {
  if (bytes == 0) return true;
  const uint8_t home = extra ? kExtra : kHome;
  if (g_home[home].base == nullptr) return false;
  return home_largest(home) >= round_up(bytes);
}

// **The region of a home, cut into one free chunk**: the run says how big the board's two homes are and
// this is where they become a heap. Calling it again starts the books over —the old regions are given
// back— so it only makes sense before the system takes its first block (docs/85).
void set_memory_bytes(uint32_t home_bytes, uint32_t extra_bytes) {
  for (uint8_t home = 0; home < 2; ++home) {
    if (g_home[home].base != nullptr) ::free(g_home[home].base);
    g_home[home] = Home{};
  }
  const uint32_t budgets[2] = {home_bytes, extra_bytes};
  for (uint8_t home = 0; home < 2; ++home) {
    const size_t size = round_down(budgets[home]);
    if (size < kChunkHeader + kMinSplit) continue;
    uint8_t* base = static_cast<uint8_t*>(::malloc(size));
    if (base == nullptr) continue;
    Home& h_home = g_home[home];
    h_home.base = base;
    h_home.size = size;
    h_home.free_head = 0;
    Chunk* first = chunk_at(h_home, 0);
    first->size = static_cast<uint32_t>(size);
    first->prev_size = 0;
    first->next_free = kNoChunk;
    first->home = home;
    first->used = 0;
  }
  g_walk_ns = 0;
  // **The table of the books was of those houses and they are no longer there** (0.190.0): the homes are made again with the new ceilings, so the
  // table of the old ones is a table of nothing. **And it is not asked for again here**: it is asked for when the first mark arrives —the first
  // function of the system that says who it is—, so what a run has free before that is what the board has, and a test that sets
  // ceilings and asks for blocks with no owner does not find eight kilobytes it did not ask for (docs/75, docs/85).
  g_extra.forget_the_books();
}

void set_console_baud(uint32_t baud) {
  g_baud = baud;
  g_wire_free_ns = 0;  // a new speed starts from a wire that is free
}

// **What the console is** (0.158.0): a virtual terminal can hang up and a serial port cannot. It is the program that
// carries the console who says so —`main_host` says yes for the emulator— and a test leaves it off, because its console
// is a file and its case is the board (docs/30, docs/85).
void set_virtual_terminal(bool on) { g_virtual_terminal = on; }

bool virtual_terminal() { return g_virtual_terminal; }

void set_dispatch_us(uint32_t us) { g_dispatch_us = us; }

void set_wait_slice_ms(uint32_t ms) { g_wait_slice_ms = ms; }

// **What the host looks at while the kernel waits for a person** (0.190.3): `main_host` puts the window of the emulator here, and a
// run with no window —and every case of the suite— leaves it empty, which is a `pump` that looks at nothing.
void set_pump(bool (*fn)(void*), void* ctx) {
  g_pump = fn;
  g_pump_ctx = ctx;
}

bool pump() { return (g_pump != nullptr) ? g_pump(g_pump_ctx) : false; }

// **The seed of this machine's numbers** (0.174.8): zero is "from the clock and the process", and any other number makes
// the whole run repeat —the same page, the same shuffle, the same seed of the interpreter— which is what `--seed` of the
// emulator is for (docs/20, docs/85). It is read by `bring_up`, so it goes before `pal::init()`.
void set_random_seed(uint32_t seed) { g_seed_request = seed; }

void set_memory_relief(void (*relief)(void* keep, size_t bytes)) { g_relief = relief; }

// **The PC has neither canaries nor hardware watchpoints** (0.190.101): the emulator's blocks are the C library's and the sanitizers are
// what a person runs there; the doors answer that there is nothing to arm, and `heapguard` ho diu en comptes de fingir-ho (docs/85).
void debug_watch_a_block_of(size_t bytes) { (void)bytes; }
void debug_watch_off() {}
uint32_t debug_guards_on() { return 0; }
bool debug_heap_check() { return true; }

void set_heap_timing(uint32_t step_ns, uint32_t bytes_per_us) {
  g_step_ns = step_ns;
  g_bytes_per_us = bytes_per_us;
  g_walk_ns = 0;
  // **The table of the books was of those houses and they are no longer there** (0.190.0): the homes are made again with the new ceilings, so the
  // table of the old ones is a table of nothing. **And it is not asked for again here**: it is asked for when the first mark arrives —the first
  // function of the system that says who it is—, so what a run has free before that is what the board has, and a test that sets
  // ceilings and asks for blocks with no owner does not find eight kilobytes it did not ask for (docs/75, docs/85).
  g_extra.forget_the_books();
}

void delay_us(uint32_t us) {
  if (us == 0) return;
  std::this_thread::sleep_for(std::chrono::microseconds(us));
}

// **The PC has neither tasks nor locks** (0.190.244): the emulator and the suite run the shell in the turn and in one thread, so a lock is a null
// pointer that costs nothing and a task is an answer of no (docs/85).
Lock make_lock() { return nullptr; }
void take_lock(Lock) {}
void give_lock(Lock) {}

bool tasks_are_here() { return false; }

bool start_a_task(const char*, uint32_t, uint8_t, void (*)(void*), void*) { return false; }

void delay_ms(uint32_t ms) {
  std::this_thread::sleep_for(std::chrono::milliseconds(ms));
}

}  // namespace pal

namespace pal_host {

uint32_t console_flushes() { return g_flushes; }

}  // namespace pal_host
