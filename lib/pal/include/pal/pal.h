// Platform abstraction layer.
//
// The kernel asks for a queue, a console, a monotonic clock and a way to reboot.
// It never talks to FreeRTOS, POSIX or Arduino directly. Each system implements
// this header once: pal_esp32 for the board, pal_host for the emulator.
#ifndef LUNOK_PAL_PAL_H
#define LUNOK_PAL_PAL_H

#include <stddef.h>
#include <stdint.h>

namespace pal {

// Event types travel through the queue as fixed-size PODs. Not one of them
// carries an owning pointer: the queue must never be a source of leaks.
enum EventType : uint16_t {
  kEventNone = 0,
  kEventConsoleRx = 1,
  kEventConsoleOwner = 2,
  kEventTimer = 3,
  kEventAlarmDue = 4,
  kEventPromiseDone = 5,
  kEventAppExit = 6,
  kEventPower = 7,
  kEventSystem = 8,
  // **The finger has knocked** (0.190.119): the line of the panel fell, which is the only moment this board has news a person is waiting for.
  // There is nothing to read in the event —the frame takes it from the turn's `touch::poll`— and what it does is **wake the queue**, because the turn that
  // was sleeping its ten milliseconds (or the forty of a nap) is not a turn that arrives late (docs/50, docs/95).
  kEventTouch = 9,
  kEventTypeCount = 10
};

struct Event {
  uint16_t type;
  uint16_t a;
  int32_t b;
};

enum LogLevel : uint8_t {
  kLogDebug = 0,
  kLogInfo = 1,
  kLogWarn = 2,
  kLogError = 3
};

class IQueue {
 public:
  virtual ~IQueue() {}
  // Never blocks for more than timeout_ms (0 = try once).
  virtual bool push(const Event& ev, uint32_t timeout_ms) = 0;
  // Blocks until an event or the timeout. timeout_ms < 0 means forever.
  virtual bool pop(Event& out, int32_t timeout_ms) = 0;
  // **From an interrupt** (0.190.119): the same push without the right to block, for the one caller that cannot —the line of the
  // glass—. A platform whose queue is not an interrupt's business answers false and the world is as it was (docs/50).
  virtual bool push_from_isr(const Event& ev) {
    (void)ev;
    return false;
  }
  // **And the door that does work for a real interrupt** (0.190.206): `push_from_isr` is virtual, and a virtual call from
  // an interrupt goes through a table and through a thunk that live in the flash —the touch handler is in the IRAM precisely because it can
  // arrive while the flash cache is off, and with the cache off a call to the flash runs rubbish (it was the
  // `Interrupt wdt timeout` of the Paper: see `wake_the_kernel_from_isr`)—. This free function is all in the IRAM and does not go through
  // any virtual method table.
  virtual bool wake_from_isr() { return false; }
  virtual uint16_t size() const = 0;
  virtual uint16_t capacity() const = 0;
};

class IConsole {
 public:
  virtual ~IConsole() {}
  virtual size_t write(const void* data, size_t len) = 0;
  // Returns what is available right now, 0 if nothing. Never blocks.
  virtual size_t read(void* data, size_t len) = 0;
  // **When the line has gone quiet** (0.190.21): the boot throws away what the UART had before the system
  // existed, and a fixed quarter of a second is a wait that a quiet line does not owe. This says when
  // there have been no edges, no bytes and a high line for `quiet_ms`; `cap_ms` is the ceiling of a
  // line that does not go quiet. A console that cannot see its own line (the host's pipe) returns at
  // once and says it is quiet, which is the truth there (docs/50).
  virtual bool wait_quiet(uint32_t quiet_ms, uint32_t cap_ms) {
    (void)quiet_ms;
    (void)cap_ms;
    return true;
  }
  // **Whether this console is a session that can really end** (0.158.0): a **virtual terminal** —the console of
  // the emulator, which is a program on a PC that somebody started and can hang up— is a session, and `logout` ends
  // it. **The serial port of a board is not one**: nobody can hang it up and it is the only way into a board
  // with no glass, so `logout` says the session is closed and waits for an Enter, and the console starts again
  // (docs/30, docs/50).
  virtual bool virtual_terminal() const { return false; }
  // Waits until what was written has left the port. A serial line keeps bytes in flight
  // after write() returns, so the last thing a person reads before the board stops has to
  // be pushed out first or it is a word cut in half (docs/50).
  virtual void flush() = 0;
  // **The bytes this console has left along the way** (1.0.0): a board whose wire is a real UART can give up on a piece of a
  // write when the line does not move —the queue it hands bytes to has a ceiling— and what it owes a person is the number. A zero
  // here is the truth for the consoles that cannot lose anything: the host's pipe and the glass (docs/30, docs/50, docs/75).
  virtual uint32_t the_bytes_left_behind() const { return 0; }
  // **A second mouth for the same thing that goes out on the wire** (0.196.0, the owner: *«bt dev console on/off to expose the system shell (the
  // same thing that is seen via serial, but over ble)»*): the mirror is called with every piece that goes to the console —the prompt, the
  // answer of a command and the log when `verbose` puts it there—, so whoever receives it sees exactly what the serial sees. **It does not
  // wait and it does not stop**: a mirror that blocks the console would make the console the second thing the board has to wait for, and the
  // mirror of this house (the radio) is the one that has to be able to lose a line (docs/30, docs/50).
  typedef void (*Mirror)(const uint8_t* data, size_t len);
  virtual void mirror(Mirror sink) { (void)sink; }

  // ---- the terminal that edits the line (0.190.222) ----
  //
  // **The wire of a board has a real terminal, and the one of this system is the IDF's `console`** (the owner: *«I want a complete
  // migration of the shell to this serial terminal. Being able to move the cursor, do effects, and colours gives a lot of life»*). What changes
  // is **how the line is written**: the cursor, the arrows, the history, the tab and the hints are carried by `linenoise`, and what the
  // line says when it ends goes to the same `shell` as always (docs/30, docs/50).
  //
  // **A console that does not edit lines answers no and that is it**: the emulator's and the glass's receive bytes and the shell has its own
  // editor, which is what makes a test not depend on a terminal. With these four doors, the kernel does not have to know which of the
  // two it has underneath (docs/45, docs/85).
  virtual bool has_a_line_editor() const { return false; }
  // **Whether what is at the other end understands the escape codes** (0.190.223): a real terminal —the wire's, when it answers the
  // probe— yes; a pipe, a file or the monitor of a `pio` that is not a terminal, no. **They are two questions and not one**: who edits the line
  // is the editor and who understands the cursor is the terminal, and one side can have one without the other (the USB driver that does not start leaves
  // the terminal with no editor and with the codes). What writes codes asks here; what reads keys, at `has_a_line_editor`
  // (docs/30, docs/50, docs/85).
  virtual bool speaks_ansi() const { return false; }
  // **And what size the view has, when the terminal says it** (0.190.234): rows and columns, asked to the other end a single time at boot.
  // **False means this console does not know** —the emulator, the glass, a pipe, or a terminal that does not understand the question of the
  // size—, and whoever wants to place anything on the screen has to be able to say it instead of guessing it (docs/50, docs/85).
  virtual bool the_size(int& rows, int& columns) const {
    (void)rows;
    (void)columns;
    return false;
  }
  // **The prompt belongs to the shell and the terminal draws it**: the shell says the word and whoever puts it on the screen is whoever edits the line, so
  // it is not written twice (docs/30).
  virtual void set_the_prompt(const char* text) { (void)text; }
  // **Turns the terminal on, with the names the tab completes**, and answers whether it is there: the command table lives in the kernel and the
  // terminal only needs it to offer it. **False means this console cannot have one** —the emulator, a board where the
  // driver does not start— and then the shell keeps its usual editor, which is what makes a board that cannot have
  // the terminal still have a prompt (docs/30, docs/45, docs/85).
  virtual bool start_the_terminal(const char* const* names, uint8_t count) {
    (void)names;
    (void)count;
    return false;
  }
  // **And the same line, waiting for it** (0.190.244): a shell that is a task of its own cannot spin, so it waits here for what the line
  // editor leaves, with a ceiling. False when there is none within the time —which is what this side always answers on a PC, where the
  // shell is carried by the turn (docs/30, docs/50).
  virtual bool wait_for_a_line(char* out, size_t capacity, int32_t timeout_ms) {
    (void)out;
    (void)capacity;
    (void)timeout_ms;
    return false;
  }
  // **A line that a person has finished**, without the newline and without blocking. False when there is none waiting.
  virtual bool take_a_line(char* out, size_t capacity) {
    (void)out;
    (void)capacity;
    return false;
  }
  // **The session history, which can survive a reboot** (0.190.236): the path is decided by the kernel —the person's **preferred
  // disc**, that is the card when there is one— and whoever writes the file is the terminal, which is the one that has the list in memory. False when
  // this console has no line editor and, therefore, has no history and no file to touch (docs/30, docs/50, docs/70).
  virtual bool load_the_history(const char* path) {
    (void)path;
    return false;
  }
  virtual bool save_the_history(const char* path) {
    (void)path;
    return false;
  }
};

struct HeapInfo {
  bool valid;             // false on platforms without a heap to report
  uint32_t free_bytes;
  uint32_t min_free_bytes;
  // **The room of the heap itself** (0.192.92): what this home can give when nothing is taken, which is the number a person needs to
  // read `free` against. It is not the chip's RAM —the code, the statics and the ROM take their share before the heap exists— and
  // saying `170 KB of 8192 KB` was comparing this heap with the PSRAM (docs/75).
  uint32_t total_bytes;
  // **The biggest block that would fit right now**, which is not `free_bytes`: a heap with 200 KB free
  // in a thousand pieces cannot give a page of 100 KB, and the board says so with
  // `heap_caps_get_largest_free_block` (docs/75). Zero on a build that cannot ask.
  uint32_t largest_free_bytes;
};

class ISystem {
 public:
  virtual ~ISystem() {}
  virtual IQueue* queue() = 0;
  virtual IConsole* console() = 0;
  // Monotonic milliseconds. Never goes backwards, never jumps.
  virtual int64_t millis() const = 0;
  // Monotonic microseconds, for the meters: a call to a device is measured in microseconds or it is not
  // measured at all, and it is the same clock the milliseconds come from (docs/30).
  virtual int64_t micros() const = 0;
  virtual void reboot() = 0;
  // True once reboot() has been called on systems that cannot reboot in place.
  virtual bool reboot_requested() const = 0;
  // **And the request that has already been served** (0.192.7): a board the `reboot()` never comes back —the chip is gone before the next
  // instruction—, but a host that keeps the process alive has to be told when the restart it asked for has happened, or the
  // flag would stop the run it just started again (docs/75, docs/85). A band that reboots in place does nothing here.
  virtual void the_restart_is_done() {}
  // **A 32-bit number of this band**: on the board it comes from the chip —the true word of its generator while the
  // radio is up, and a mixer seeded from the SAR ADC's noise and the clock when it is not, docs/50— and on a PC from a
  // mixer the run seeded. It is what the interpreter starts its own generator with, and what an app that needs a seed
  // asks for (docs/20, docs/75).
  virtual uint32_t random() = 0;
  // **And the chance that has to be good for a secret** (0.190.258): `random()` is a word of the band's *mixer* —a xorshift on
  // the PC and on the board too, seeded once from the noise of its own boot— and that is what a seed or a simulation
  // wants. A salt and a nonce are the other question: a stream of them has to be unguessable, and a mixer read a few times
  // can be followed from its own output. So this one **asks the band for entropy every time** —the board opens the chip's
  // own source for a few bytes, the PC reads the run's— and the default below is "the same mixer, word by word", which is
  // what a band with no other source has to answer (docs/30, docs/50).
  virtual bool random_bytes(uint8_t* out, uint32_t len) {
    if (out == nullptr) return false;
    uint32_t i = 0;
    while (i < len) {
      const uint32_t word = random();
      for (uint32_t b = 0; b < 4 && i < len; ++b, ++i) {
        out[i] = static_cast<uint8_t>(word >> (b * 8u));
      }
    }
    return true;
  }
  virtual HeapInfo heap() const = 0;
  // **How much of the task's own stack is left at its lowest point**, in bytes, or -1 on a build that
  // cannot ask. A page of controls, a font of outlines and the interpreter share one task, and a stack that
  // overflows does not say so: it corrupts a backtrace and reboots (measured on the Paper, 2/11).
  virtual int32_t stack_free() const = 0;
  // **One row of `mem stacks`**: the name of a task, the bytes it was given and the bytes it has never
  // touched. `stack_free` answers for the task that asks; this one answers for **every** task of the band,
  // which is the only way to decide which stack can be slimmed and which cannot —a stack that falls short does not
  // warn, it breaks a backtrace and reboots the board— (docs/50, docs/75).
  struct StackRow {
    char name[17];
    uint32_t allocated;
    uint32_t free_bytes;
  };
  struct StackTotals {
    uint32_t allocated;   // what the stacks of every task cost, control blocks included
    uint32_t free_bytes;  // how much of that no task has ever touched
    uint8_t tasks;        // how many tasks were summed, and zero when the band cannot list them
    StackTotals() : allocated(0), free_bytes(0), tasks(0) {}
  };
  // Fills `out` and answers how many rows there are, or zero on a band that cannot list its tasks.
  virtual uint8_t stack_rows(StackRow* out, uint8_t cap) const {
    (void)out;
    (void)cap;
    return 0;
  }
  // **The stacks of the band added up** (0.200.68): the same walk as `stack_rows` and no table to carry, because a page that
  // paints the memory of the board wants one number —how much of the RAM that is taken is stacks— and not fifteen names
  // (docs/50, docs/75). Zero tasks is a band that cannot list them, which is the emulator and not a board without tasks.
  virtual StackTotals stack_totals() const { return StackTotals(); }
};

// Brings the layer up: console mode, queue allocation, reader tasks.
bool init();
void shutdown();

// Valid after init().
ISystem& system();

// The speed of the console, when the console is a wire whose speed matters. A real UART at 115200
// baud carries ten bits per byte (8N1), and a console that prints a screen instantly is faster than
// the board in a way a person notices (docs/85). Zero —the default, and what the tests want— is no
// wait at all: a file is not a wire. Only a host whose console is a terminal calls this.
void set_console_baud(uint32_t baud);

// **Whether the console is a session that can really end** (0.158.0), which is the `IConsole`'s policy and the one
// the shell asks before it closes anything: a **virtual terminal** —the console of the emulator, a program on a PC that
// somebody started and can hang up— is, and `exit`, `logout` and Ctrl+D end the run; a **serial port** is not, and
// there the session is not closed at all —the board says so and the Enter of the terminal opens a new one— (docs/30,
// docs/50, docs/85). False is the default and what a test wants: its console is a file or a pipe and its case models
// the board.
void set_virtual_terminal(bool on);
bool virtual_terminal();

// **What the heap of the emulator costs**, because on the board a block is not free: the allocator walks
// its free list before it hands one over, and moving a block that has to move is a copy of its bytes
// through the bus. `step_ns` is one node of that walk and `bytes_per_us` is what the extra memory
// moves in a microsecond (the PSRAM of the Paper is 20 MB/s); zero —the default, and what every test
// wants— is a heap that answers at once and copies for free (docs/85).
void set_heap_timing(uint32_t step_ns, uint32_t bytes_per_us);

// **What dispatching a deadline costs**, in microseconds: on the board a wake-up lands on a tick and the
// task that was waiting for it runs on the **next turn**, which is why a hundred awaits of one
// millisecond take 199 ms there and 115 ms on a PC (measured, docs/75). The emulator pays this after a wait
// that expired with nothing to read, so a promise of one millisecond costs what it costs on the glass.
// Zero —the default, and what every test wants— is a wait that is over when it is over (docs/85).
void set_dispatch_us(uint32_t us);

// **The longest a wait of the kernel's queue may block, in milliseconds.** On the board the chip's own tick
// wakes the system many times a second, and a wait that ends when the chip says so is the chip's business. On
// a PC the queue sleeps in one `select` until the console has a byte or the deadline arrives, and everything
// that is not the console —the window of the emulator and the finger on its glass— is looked at between those
// waits: a click that comes and goes inside one of them is drained in a batch with the next one, which is two
// taps poured into the panel at once and therefore one tap (found on the emulator, docs/85, docs/90). Zero —the
// default, and what every test wants— is a wait that lasts as long as it was told (docs/85).
void set_wait_slice_ms(uint32_t ms);

// **Keep the host alive while the kernel waits for a person** (0.190.3). The turn of the kernel is what looks at the window of
// the emulator and at the finger on its glass, and a page that waits for a person —the page of an app that has died, which waits
// for its `Dismiss` with no end (docs/30)— stops that turn: the window stops answering the window manager, the mouse stops
// reaching the panel and the button nobody can press is a run that never ends (found on the window: *«the error is seen in the log and
// then the emulator hangs»*, docs/85). A host that has something to look at while it waits registers it here, and the second
// rule is the important one: **a wait of the queue that expires with nothing to read is a look at the window too**, so a wait
// inside a paint or a page is kept alive by the same function as a wait in a turn.
//
// The function answers **true when the person has asked the run to end** —the corner of the window of the emulator—, and the
// page lets go of a run that is ending instead of waiting for a Dismiss that is no longer on any screen. A board registers
// nothing: its glass is the panel and there is no window to pump (docs/50).
void set_pump(bool (*fn)(void*), void* ctx);
// Looks at the host once. False when there is nothing to look at, which is every board.
bool pump();

// **A seed for the numbers of the band, when the run wants to be told which ones** (0.174.8): zero —the default— is
// "seed me from this machine", which on a PC is the clock and the process and on a board is the hardware RNG; any other
// number makes `ISystem::random()` repeat the same sequence, which is what `--seed` of the emulator is for and what a
// case that draws a page at random needs to be reproducible (docs/20, docs/85). On a board it does nothing: the chip
// has one source of noise and a firmware that could freeze it would be a firmware that can be made predictable.
void set_random_seed(uint32_t seed);

// **What a home of the memory has left**, in bytes: the board's own RAM (`extra` false) or its extra
// memory (`extra` true). `counted` is false on a PAL that hands blocks out of the machine's heap and
// keeps no books, which is what a test wants and what an emulator without a model is (docs/85).
struct MemoryLeft {
  size_t free_bytes;
  size_t lowest_free_bytes;  // the least that was left since the ceilings were set
  size_t largest_free_bytes; // the biggest block the home could hand out now, where the PAL can say it without walking
  bool counted;
};
// **`largest_free_bytes` is only filled where the PAL can answer it cheaply** (1.2.17, the owner's board): the board's
// figure is a walk of the whole TLSF pool holding the heap's lock with the interrupts masked, and on the eight megabytes
// of the T5S3 Pro that walk outlived the interrupt watchdog and panicked the board, so a board leaves it at zero and the
// emulator, whose heap is its own list, fills it. `with_largest` is still said by the caller because the answer is a
// question of the PAL and not of the caller (docs/75, docs/95).
MemoryLeft memory_left(bool extra, bool with_largest = true);

// **Whether a home can hand out one block of `bytes`** (1.2.17, docs/75): the bytes free are not the room —a pool
// fragmented in pieces of thirty kilobytes has megabytes free and no pack of six hundred— and on a board the biggest
// piece cannot be walked, so the board **asks the allocator by asking**: a reservation of that size, given back at
// once. It is exact, it costs a few milliseconds on the path of a failed ask, and it never holds the heap's lock
// with the interrupts masked.
bool memory_can_give(bool extra, size_t bytes);

// **The ceilings of the two homes, in bytes**: the board's own RAM and its extra memory, as the board
// really has them (docs/75). The blocks of `extra_memory()` are what is counted against them, which is
// what makes an app that asks for more than the glass has die here and not on the paper. Zero is a
// home with no ceiling, and a call starts the books again, so it goes once and before the system takes
// its first block. On a board it does nothing: the chip is the chip (docs/85).
void set_memory_bytes(uint32_t home_bytes, uint32_t extra_bytes);

// **Wait this many microseconds.** The kernel does not use it —its waits are events and alarms— and it
// is here for the one thing that has to spend time on purpose: an emulator that simulates a processor it is
// not running on, where the interpreter's instructions cost what they cost on the board (docs/85). On
// the board it is the chip's own busy wait and nothing calls it with a number.
void delay_us(uint32_t us);

// **A lock for the queues that cross tasks** (0.190.244, the owner: *«These queues have to be protected with a mutex»*): the kernel runs on the
// board in more than one task and on the PC in one, so what two of them touch needs a lock, and the PAL is the only layer that knows how to
// make one in both. A null lock is the PC's, and taking it is doing nothing (docs/50, docs/85).
using Lock = void*;
Lock make_lock();
void take_lock(Lock lock);
void give_lock(Lock lock);

// **A task that the kernel asks for** (0.190.244): the shell of the board is its own task and the shell of the PC is the turn itself, so
// this is answered by the PAL and not by the kernel. `start_a_task` answers whether the task exists; `tasks_are_here` says whether this build has them (docs/50, docs/85).
bool tasks_are_here();
bool start_a_task(const char* name, uint32_t stack_bytes, uint8_t priority, void (*entry)(void*), void* argument);

// **Waiting while letting the others run** (0.190.137, the owner: *«panel bench kills the machine... is the wathdog still disabled? do not disable it»*). A
// wait that gives the processor back, which is what the task watchdog of this board watches: `delay_us` is a busy wait and a command that
// spends fourteen seconds painting inside the shell never lets the idle task run, so the watchdog does what it has to do and kills the board.
// One tick at the least, because it is what the system knows how to count (docs/50, docs/95).
void delay_ms(uint32_t ms);

// The extra memory of the board (PSRAM on the M5Paper) as a place to allocate from.
//
// It exists so the interpreter does not have to ask which board it is on: it asks for big blocks
// from here and small ones from the normal heap, and a board without extra memory takes all of them
// from the normal heap and says zero in `HeapInfo` (docs/75).

// **The floor of the board's own RAM, and the rule that keeps it** (0.151.20): a block goes to the chip's
// RAM only while what is left after it stays above this, and to the extra memory after that. The rule is here
// and not in a PAL so that the board and the emulator obey the same one, and so that a test can hold it.
//
// **Why it exists** (measured on the Paper, 8/11): the Lua machine of the reader asks for about 120 KB in
// small tables and strings, and with every block under 4 KB going home it took the pool the file system needs
// for a `FILE` and the card for a DMA buffer. `fopen` then answered `ENOMEM` with 1,7 MB of PSRAM free,
// `ls /littlefs` printed nothing and a read of the card failed with an `ESP_ERR_INVALID_CRC`, until the board
// was rebooted. `mem` says the board's RAM has **125 464 B free at rest**, so sixty-four thousand leaves the
// drivers room for the pieces they ask for in one block (docs/75).
constexpr size_t kHomeReserveBytes = 64 * 1024;

// True when the block should be taken from the extra memory first: the caller asked for it, or the board's own
// RAM would drop below its floor by giving it away. A block that asked for the extra memory and does not get it
// falls back home in every PAL, so a board with no PSRAM keeps working exactly as it did.
inline bool take_from_the_extra(size_t free_home, size_t bytes, bool prefer_extra) {
  if (prefer_extra) return true;
  return free_home < bytes + kHomeReserveBytes;
}

class IExtraMemory {
 public:
  virtual ~IExtraMemory() {}
  // A block of `bytes`, from the extra memory when `prefer_extra` and the board has it, and from the
  // normal heap otherwise. When the preferred home is full it tries the other one before saying no:
  // a block is a block and an app does not have to know where it lives. nullptr is a refusal.
  virtual void* allocate(size_t bytes, bool prefer_extra) = 0;
  // **The same ask without running the session relief** (1.2.1): an optional cache that cannot fit
  // must fail without giving back another app's or the app in front's memory.
  virtual void* try_allocate(size_t bytes, bool prefer_extra) = 0;
  // The same block, grown or shrunk. It is **moved** when its home changes —one that grows past the
  // caller's threshold goes to the extra memory and one that comes back goes home— and stays where
  // it is when it does not. On failure the block is untouched and nullptr is returned.
  virtual void* resize(void* block, size_t bytes, bool prefer_extra) = 0;
  virtual void release(void* block) = 0;
  // **The bytes the platform really asks from its home for a block of `bytes`**, guards included.
  virtual size_t allocation_bytes(size_t bytes) const { return bytes; }
  // **The table of this platform's books** (0.190.0): nullptr until the first block has been asked for —the table is the
  // PAL's to give and it is given once— and nullptr for ever on a platform whose books are off. The books of `lib/pal` find their
  // way back here instead of keeping a pointer of their own (docs/75).
  virtual void* books() const { return nullptr; }
  // **And it is the tag that asks for it first** (0.190.0): a tag that arrives before the table exists would write its owner into nothing and
  // the first hundreds of blocks of the run —the VM of the launcher, which is the first thing that asks— would have no owner at all.
  // The constructor of `MemoryTag` calls this door and the table is there before the first request (docs/75).
  virtual void open_the_books() {}
  // **Which home a block is from** (0.192.92): the books write down the pointer, the bytes and who asked, and a map of the memory needs
  // one more thing —whether those bytes are the board's own RAM or its extra memory—. The platform is the one that can tell, and it
  // tells it **from the pointer** and not from a flag kept per block, so a block that moved between the two homes is never counted
  // in the wrong one (docs/75).
  virtual bool in_the_extra(const void* block) const {
    (void)block;
    return false;
  }

  // **A block that can only live in the extra memory** (0.192.94, the owner: *«from now on all the memory Lua asks for has to be PSRAM
  // exclusively»*). What asks through this door does not accept the chip's RAM as a second option: either the block is in the big home, or
  // the request fails. It is what the Lua interpreter does, because **a Lua machine is the biggest thing this system asks for** and the
  // internal RAM is where the drivers, the stack and the file system are argued over (docs/20, docs/50, docs/75).
  //
  // **And the board with no extra memory still runs an app**: `has_the_extra()` is the question asked before choosing the door, and on
  // a board that does not have it, the usual one is taken —the only one there is—, because what cannot be is that the same app does not start on a
  // board just for not having PSRAM (docs/50, docs/75).
  virtual bool has_the_extra() const { return false; }
  // The two extra-only doors: what does not fit **does not** fall back to the other home (what `prefer_extra` does). The stock
  // implementation is the usual one, because a platform that says nothing about it must not stop working (docs/75, docs/85).
  virtual void* allocate_in_the_extra(size_t bytes) { return allocate(bytes, true); }
  virtual void* try_allocate_in_the_extra(size_t bytes) { return try_allocate(bytes, true); }
  virtual void* resize_in_the_extra(void* block, size_t bytes) { return resize(block, bytes, true); }
};

// **Waking the kernel from an interrupt, and nothing more** (0.190.206). What is underneath this call is **all in the IRAM**: the
// platform is a global and not a call, the queue is touched by a non-virtual method, and what is left (`xQueueSendFromISR`,
// `xTaskGetSchedulerState`) the IDF already has in the IRAM. The reason is what was seen on the Paper: an IRAM handler that calls flash code
// stays half done when the cache goes off, and the chip goes to an `Interrupt wdt timeout` without saying why (docs/50, docs/95).
void wake_the_kernel_from_isr();

// Valid before and after init(): the object is a static of the platform, because the interpreter may
// allocate before anybody brought the layer up.
IExtraMemory& extra_memory();

// **THE BOOKS OF THE MEMORY** (0.190.0, the owner: *«Does the system keep track of the memory that is asked for and released? could we make a
// list of pointer, size and who asked for it?»*): every block that leaves the door of `IExtraMemory` is written down —the pointer,
// the bytes and **who asked**—, and `mem blocks` lists them and adds them up per owner. The question had no answer: `mem` said
// the totals of each home and the peak of the glass app, and **no block knew whose it was** (docs/75).
//
// **The books are of the system and not of the app**: a Lua machine asks for tens of thousands of blocks in a second, and what a
// person needs to know is which module is eating the memory and not which string of a table it was (measured on the emulator: 24 000
// requests of less than 256 B in twelve seconds, 478 medium ones and 28 big ones).
//
// **The table is small on purpose and says what it has lost**, and the big blocks have a part of it for themselves: a block of
// four kilobytes or more can always be written down while the small ones fill the rest, because what has to be seen first is the
// block that does not fit and not the string that is left over (docs/75).

// **Who is asking.** The word is the module —the app in front is the second half of the answer and it comes from `set_app_now`—,
// and the words live in the flash like the names of the counters of the port (docs/75, docs/95).
enum MemoryOwner : uint8_t {
  kMemoryNobody = 0,
  kMemoryKernel,
  kMemoryShell,
  kMemoryUi,
  kMemorySession,
  kMemoryBook,
  // **The face of a photo** (0.192.38): the block of the picture being scaled into a cache, which is neither the page
  // nor the book and is worth its own word in `mem blocks` (docs/75).
  kMemoryThumb,
  kMemorySplash,
  kMemoryLua,
  kMemoryMeter,
  kMemoryNet,
  kMemoryBoard,
  kMemoryOther,
};
const char* memory_owner_word(MemoryOwner who);

// **The mark of what is being asked now**: a stack, so a module that calls another one and the other one that asks for memory ends
// with the block under the innermost mark —`pal::MemoryTag who_asks(pal::kMemoryUi, shell::app_id());` at the top of the function
// that asks— (docs/75). An object and not a call to remember and another to forget, because the way out of a function has to be the
// way out of the mark. **The app is the one of the moment of the mark** and not the one of every request: a function that asks for twenty blocks already knows whose
// they are, and asking it for every block would be a `strncpy` per block for the same answer.
//
// **Zero static bytes**: the mark lives in the table of the books, which is the platform's —the PAL object is already in RAM—, so
// this header does not add a single byte to the Paper, which does not have one free (docs/75).
class MemoryTag {
 public:
  MemoryTag(MemoryOwner who, const char* app = nullptr);
  ~MemoryTag();
  MemoryTag(const MemoryTag&) = delete;
  MemoryTag& operator=(const MemoryTag&) = delete;

 private:
  void* books_;
  uint8_t was_owner_;
  char was_app_[16];
};

// **A block that is given back by itself** (0.190.206): the same door as `extra_memory()` with the way out of a function built in, because a
// function that has nine exits and a kilobyte in its hand does not have to remember it nine times. It asks with a mark —that is how the block comes out with an owner in
// `mem blocks` and not as «other»— and gives it back in the destructor. A block that could not be taken is `false` and `get()` returns `nullptr`, so
// whoever asks for it has to look before using it.
class Scratch {
 public:
  explicit Scratch(size_t bytes, MemoryOwner who = kMemoryOther, bool prefer_extra = true);
  ~Scratch();
  Scratch(const Scratch&) = delete;
  Scratch& operator=(const Scratch&) = delete;

  void* get() const { return block_; }
  explicit operator bool() const { return block_ != nullptr; }

 private:
  void* block_;
};

// **One row of the listing**: the pointer the caller has, the bytes it asked for, who asked, and the app that was in front when
// it asked. The name is copied here —a row outlives the app that asked it— with the sixteen bytes a session name takes (docs/75).
struct MemoryBlock {
  const void* block = nullptr;
  uint32_t bytes = 0;
  uint8_t owner = kMemoryNobody;
  char app[16] = {};
};

// **The live blocks, the biggest first**: `cap` is the room of the caller's array and the answer is how many blocks the books
// hold, which is not how many fitted in it (docs/75).
uint32_t memory_blocks(MemoryBlock* out, uint32_t cap);

// **What each owner holds**, the biggest first: a row per module and app, because a leak is a name and a number (docs/75).
struct MemoryBill {
  uint8_t owner = kMemoryNobody;
  char app[16] = {};
  uint32_t blocks = 0;
  uint32_t bytes = 0;
};
uint32_t memory_bills(MemoryBill* out, uint32_t cap);

// **A list that is not the whole list says so**: how many asks did not fit in the table and how many rows it has, and **how many
// blocks it is holding** —the number of rows is the room and not the answer— (docs/75).
uint32_t memory_lost();
uint32_t memory_slots();
uint32_t memory_live();

// **What the books hold in one home** (0.192.92, the owner: *«Are we sure we are getting the real occupied memory?»*): the two
// homes are two heaps with two totals —the board's RAM and its extra memory—, and a bar that paints the occupied bytes needs the
// books split the same way. `home` is 0 for the RAM and 1 for the extra memory; the blocks are counted by the pointer, which is
// the only thing that says where a block really lives (docs/75).
struct MemoryHeld {
  uint32_t blocks = 0;
  uint32_t bytes = 0;
};
MemoryHeld memory_held(uint8_t home);
// **And the requests that did not fit, per home**: a table that lost rows lost them in one home or the other, and a bar that says
// «and this much is unknown» has to know which part of the picture it is not painting (docs/75).
uint32_t memory_lost_in(uint8_t home);

// **THE COUNTER OF THE WHOLE HEAP** (0.200.72): the books write the rows of the blocks that pass through the PAL's door, and a board
// also asks for memory through doors this layer does not see —the two sixteen-kilobyte blocks of mbedTLS, the epdiy table, the FreeRTOS
// stacks—. A hook at the very bottom of the heap counts every reservation (block and bytes) **without writing a row in it**: a row per reservation is
// exactly what makes a heap trace cost what it measures, and what is wanted here is one number per owner, per home and per phase.
//
// **The live bytes do not come from here**: they come from the chip's census (`heap_caps_get_info`), which is exact. This counts what is asked.
struct HeapAsks {
  uint32_t blocks = 0;
  uint32_t bytes = 0;
  // **False means «it was not counted», and it does not mean zero**: a number that was not measured cannot be printed as a zero, which is the
  // sin this house already committed with the `0 KB of 158.9 KB` of the Stats (docs/30, docs/75).
  bool counted = false;
};

// **The three levels of the counter** (the owner: *«find a way to be able to disable it easily in case everything is too slow»*): `kBig`
// counts only the blocks of `counting_from()` bytes or more, which is 99 % of the bytes with a handful of calls —measured in docs/75: 24 000
// requests of less than 256 B, 478 medium ones and 28 big ones in twelve seconds— (docs/75, docs/85).
enum class Counting : uint8_t { kOff = 0, kBig = 1, kAll = 2 };
void set_the_counting(Counting how);
Counting the_counting();
void set_the_counting_from(uint32_t bytes);
uint32_t counting_from();

// **A reservation and a release, as the side sees them**: the board receives them from the IDF's hooks and the host from its allocator —never
// both, or it would be counted twice— (docs/75).
void note_an_allocation(uint32_t bytes, uint32_t in_extra);
void note_a_release();
uint32_t heap_releases();

// **A mark: what has been asked between two instants**, which is the measure of a phase —«what did turning the radio on cost»— (docs/75).
class HeapMark {
 public:
  HeapMark();
  HeapAsks since() const;

 private:
  uint32_t blocks_;
  uint32_t bytes_;
  bool counted_;
};
HeapAsks heap_asks(MemoryOwner who);
HeapAsks heap_asks_in(uint8_t home);

// **The doors of the books, for a PAL**: `allocate`/`resize`/`release` of `IExtraMemory` call them, and nothing else does —the
// books cannot see the heap and the heap cannot book itself—. `memory_books_begin` is the table, which the PAL gives from the
// extra memory when the board has one and from home when it does not; a table of zero bytes is a build with no books, and then
// every ask is lost and `mem` says it (docs/75, docs/85). The table stays the PAL's and `IExtraMemory::books()` is how the books
// find it again, which is what makes `lib/pal` have not a single static pointer.
constexpr uint32_t kMemoryBookBytes = 8 * 1024;
void memory_books_begin(void* table, size_t bytes);
void memory_book_taken(void* block, size_t bytes);
void memory_book_moved(void* was, void* block, size_t bytes);
void memory_book_released(void* block);

// **What to give up when an allocation fails** (0.179.0, and the rule said by the owner in 0.179.6: *«It only has to be done
// if an allocation of memory of an app or the system fails. (it is erased and retried transparently for the app)»*): the
// kernel installs a function that frees what can be made again —the session memories of the apps (docs/30)—, and **it is
// called from the one place where an ask has already failed in every home and nowhere else**: never by a threshold of free
// bytes and never before trying. What comes after it is the same ask again, so the app that asked never learns that its
// own cache was the price.
//
// **`keep` is the block the ask is about**, when it is about one —a `resize` of a block that is already there— and the
// relief must not give it back: freeing it and asking the allocator to move it afterwards is a block used after it was
// given away. `allocate` passes nullptr; `resize` passes the block.
//
// It is here and not in a PAL so that the board and the emulator obey the same rule and a test can hold it: a session
// cache is the first thing to go and the last thing anyone misses. The function is not called from inside itself, so a
// relief that frees through `release()` cannot recurse.
void set_memory_relief(void (*relief)(void* keep, size_t bytes));

// **The canaries of the memory** (0.190.101, the owner: *«let us rather do the tests you wanted to do with the canaries and the whole catch»*). A
// block that comes out of the door of `IExtraMemory` can carry a **header and a tail** with a mark and its size, and then whoever
// writes past what it asked for leaves a trace that is seen **at the first `release` or `resize` of that block** —which is
// exactly the moment when the chip's `tlsf` falls with a `StoreProhibited` without saying why—. It is a diagnostic build and not a
// life one: `LUNOK_MEMORY_GUARDS` turns it on, and the price is thirty-two bytes per block and a copy at every `resize` (docs/75, docs/95).
//
// **And `debug_watch_a_block_of` is the second half**: when the canaries have already said which block it is about, this door arms a
// **hardware watchpoint** on the tail of the next block of that size, and the crash stops being at the place where the dead is found and
// becomes the place where it is killed —with its `PC` and its stack— (docs/95).
void debug_watch_a_block_of(size_t bytes);
void debug_watch_off();
uint32_t debug_guards_on();
// The integrity of the two memory mounds, said by whoever manages them: it walks them and says **where** the hole is (docs/95).
bool debug_heap_check();

}  // namespace pal

#endif  // LUNOK_PAL_PAL_H
