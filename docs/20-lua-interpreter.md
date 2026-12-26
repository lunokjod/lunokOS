# 20 · Lua interpreter

## Version and why

**Lua 5.4.x**, vendored in `lib/lua/` (it is not a dependency that is downloaded on its own: the code is
in the repository and `luaconf.h` can be touched).

Why 5.4 and not 5.1 (NodeMCU style) nor 5.3:

- **Real integers.** Without integers, half the time and file API becomes a mess of floating-point
  numbers.
- **`<close>` and `goto`** mean app code does not have to perform contortions to close files.
- **Mature coroutines**, which are the base of promises.
- 5.1 is frozen and has nothing we need that we do not have.

## Compilation flags

The two number types **are not fixed on the command line**: in 5.4.7 `luaconf.h` defines
`LUA_INT_TYPE` and `LUA_FLOAT_TYPE` unconditionally and a `-D` is overwritten. That is why the sources
are in the repository and are not a dependency that is downloaded to compile: the modified line is

```c
#define LUA_FLOAT_DEFAULT   LUA_FLOAT_FLOAT /* lunokOS: 32-bit floats */
```

There is **a second patch** in the same file, and it is not a matter of taste but of need: the
`newlib` of the ESP32 hides `LLONG_MAX` when the header is included from C++, and then `luaconf.h`
crashes with "Compiler does not support 'long long'". Next to the `#include <limits.h>` this is added:

```c
#if !defined(LLONG_MAX) && defined(__LONG_LONG_MAX__)
#define LLONG_MAX   __LONG_LONG_MAX__
#define LLONG_MIN   (-__LONG_LONG_MAX__ - 1LL)
#define ULLONG_MAX  (__LONG_LONG_MAX__ * 2ULL + 1ULL)
#endif
```

And a trap that is not a patch but must be known: **Lua's headers carry no `extern "C"` of their own**
(in 5.4.7 that lives in `lua.hpp`). Whoever includes them from C++ must do

```cpp
extern "C" {
#include "lauxlib.h"
#include "lua.h"
#include "lualib.h"
}
```

Otherwise the symbols come out with a mangled name (`_Z15lua_pushintegerP9lua_Statex`) and the linker
says that `liblua` does not have them, when it does.

| Decision | Value | Reason |
|---|---|---|
| Integers | 64 bits (`LUA_INT_LONGLONG`) | The Unix epoch in seconds does not fit in 32 bits (2038) |
| Floats | 32 bits (`LUA_FLOAT_FLOAT`) | Enough for times, sizes and coordinates, and it saves RAM |
| `LUAI_MAXSTACK` | the original one, pending adjustment | The default stack is thought for a PC |
| `LUA_USE_POSIX` | **no** | There is no `popen` nor `system` |

Consequences that the user documentation has to remember:

- An **integer** is 64 bits and is always exact. A **timestamp** (time in seconds, milliseconds) has to
  travel as an integer.
- A **number** (`lua_Number`) is a 32-bit `float`: **it loses precision above 16 777 216**. An app must
  not count milliseconds in a `float` (that is why `sys.time_ms()` returns an integer).
- Operations with integers stay integers; there is no automatic promotion to floating point.

## Modules that are there

The ones that are opened, and **only** those (`open_libraries` in `lib/luabind/src/luabind.cpp`):

| Module | State |
|---|---|
| `base` | Yes |
| `coroutine` | Yes: it is the base of promises |
| `table` | Yes |
| `string` | Yes |
| `math` | Yes. **`math.random` is seeded with the noise of the band** (0.174.8), and since 0.178.6 the two seed words are **from the chip** when the radio is on (`esp_random()`, docs/50): every boot has its own sequence, and `math.randomseed(n)` fixes it when an app wants to reproduce itself (see "Determinism") |
| `utf8` | Yes |
| `os`, `io`, `package`, `debug` | **They are not there**: neither `os.time` nor `io.write`. Time is given by `time.*`, the console by `console.*`, and files by `fs.*` (docs/30). `package` is there **since 0.148.0 as a table with a single field, `loaded`**, and it has neither `path` nor `cpath` nor searchers: `require` is a door and not a loader (see "Sandbox") |
| C modules, precompiled binaries | **They are not there**: `dofile`, `loadfile` and `load` are set to `nil`, and no `.so` can be opened |

## Sandbox

Every app runs with its own `_ENV`:

- There are only the globals of the base library that do not allow escaping from it, the modules of the
  table of `30 · API` and the functions the app declares.
- `dofile`, `loadfile` and `load` **are not there** (they are set to `nil`): an app cannot open a file and
  call it.
- **`require` is there since 0.148.0 and it is a door with a policy, not a loader** (docs/46, D6):
  `require('shelf')` reads **`shelf.lua` from the folder where the app was installed** —the flash or the
  card, and the app never knows which—, runs it **once** and saves what it returns in `package.loaded`;
  the name answers the same value at every following `require` and a module with no value is `true`.
  **The name cannot go up (`..`), cannot start with `/` and carries no dots**: `/` is a folder inside the
  app (`require('pages/chapter')` is `pages/chapter.lua`), and the one that checks this is the kernel,
  which is the one that knows where the app is. **There is no search path**, nor `package.path`, nor C
  modules, and `load`/`loadfile`/`dofile` stay at `nil`.
  The reason is **space**: every module is its own chunk, with its code ceiling and its **200 locals**,
  and an app of fifteen hundred lines (the EPUB reader) does not have to squeeze all of it into the main
  chunk. A module that does not fit in the 64 KB block is refused whole (`E_TOOBIG`) and is not run
  halfway.
- **Two modules that require each other do not hang**: the name is marked as loaded **before** running
  the module, so they answer `true` instead of walking the interpreter stack until it is exhausted.
- `print` goes to the app console (not to the stdout of the kernel).

## Budgets

| Budget | How it is counted | What happens when it is exceeded |
|---|---|---|
| **Memory** | The Lua allocator keeps count of what it has given and compares it with a ceiling that is **half of what the board gives** since 0.192.94 (`IPlatform::heap_limit_kb()/2`: **4 096 KB on the T5S3**, 2 048 on the Paper; if the board does not say any, the **131 072 B** of `kDefaultHeapBytes`). It is changed with `cfg mem <kb>` and goes back with `cfg mem auto`; the number that rules is decided **when the app starts** and never goes above what the chip has | The allocator fails, Lua throws `E_NOMEM` and the app receives the error |
| **Instructions** | `lua_sethook` with a counter: **20 000 per turn** by default (0.174.7, it used to be 100 000), in blocks of 2 000, and it is **a board setting**: `cfg turn <n>`, from 2 000 to 200 000, which `sys.turn()` reads from Lua | When they run out, the task does `lua_yield` and returns to the kernel; **it is not killed**. A `while true do end` runs in pieces and the board does not hang; `!!exit`/3 ESC close it (docs/75) |
| **Turn time** | The counter cuts the turn: an app that yields returns to the kernel at every wait, and one that does not yield returns to it anyway when the counter runs out | It goes back to the task queue |

**Why the turn is short** (0.174.7): the budget is **the latency of the system and not its throughput**. A
turn of the app that goes to the end is a turn in which nobody has read the screen, the keys or the radio,
and the owner's question was exactly this —*"I want a system that responds quickly to the buttons and the touch"*—:
with 100 000 instructions (6 ms on the 60 ns model) a finger waited six milliseconds for the kernel to look
at it; with 20 000 it is 1.2. The price is the usual one in this house: less app code per turn and more
turns, that is, what is won is responsiveness and what is paid is a little throughput, and the number is
chosen by the board because it is the board that suffers it (`cfg turn`). The floor is **one block**
(2 000: below that, the counter would not see the budget and would never cut) and the ceiling **200 000**
(12 ms: beyond that the loop belongs to the app and the kernel only passes through now and then, which is
exactly what this door exists to prevent choosing without knowing).

The counter does not distinguish an app drawing a game from one that has hung; that is why what is cut is
the **turn** and not the execution: an app can live for hours. The yield is only done if `lua_isyieldable`
(outside a C call); if not, the next safe point is waited for. **There is still no** killing with
`E_BUDGET` after two warnings, nor a budget of its own for the alarm window, nor for the `lua` prompt, nor
for the coroutines the app creates, nor for the hooks the kernel calls with `lua_pcall` (docs/75, docs/90).

## Where the memory of the interpreter comes from, and in which house it lives (0.192.93, arena 1.2.15)

The owner, in front of `mem lua` with an `asked for 384.1 KB`: *"What kind of memory is it talking about? 384.1Kb is a lot... where does it take it from?
which part is DRAM, which is PSRAM, which are other kinds? And what does 'in the collector' mean?"*.

**One arena of segments, and inside it every Lua value** (1.2.15). The allocator of the interpreter is
`counting_alloc` (`lib/luabind/src/luabind.cpp`), and it does not ask the PAL for one block per value: it asks
**`lib/luabind/src/arena.cpp`**, which takes a few big segments from `pal::extra_memory()` and carves every Lua
value out of them —a string, a table, a closure, a coroutine stack, the state itself—. So what `mem lua` calls
"asked for" is **the sum of the bytes of every live value**: it is not a reservation, it is not a cache and it
is not the ceiling; it is what is inside the machine at that instant.

**Why an arena** (1.2.15): a Lua machine keeps two thousand four hundred small blocks open (the launcher on the
emulator, `mem lua` before the arena: 210.3 KB in 2 432 blocks) and the books of the memory
(`kMemoryBookBytes`, 8 KB, about 254 rows on the emulator) could not write them all down: nine of every ten
requests only raised `ask(s) did not fit`, and each request also walked the table. With the arena the books see
**one block per segment** —the one of a small app, a handful for the launcher— and the fragmentation of the
extra memory that the small blocks of Lua caused is contained in its segments (docs/75, the pack arena).

The arena is a `malloc`/`realloc`/`free` of its own over those segments: a chunk header with its size and
whether it is free, alignment of 8 bytes on the board and 16 on the emulator, free lists by size class and
coalescing of neighbours; `realloc` grows in place when the next chunk is free and otherwise copies and frees.
A request that does not fit in any segment asks for another one: the first is `limit/8` clamped to **16–128 KB**,
and a bigger request gets a segment of its own size (rounded to 4 KB). The state of the arena lives in its
first segment, so it costs no byte of the board's RAM, and all the segments are given back when the interpreter
stops. **The ceiling does not change**: `limit` is still compared with the live bytes the interpreter has asked
for, not with the reservation; if the arena cannot grow, the request fails the same way.

**And the house is chosen by whoever asks, with a rule that has no size** (0.192.94, the owner: *"Let us change this policy completely... from
now on all the memory Lua asks for must be PSRAM exclusively"*):

| Who asks | Where it goes |
|---|---|
| **The arena of the interpreter** | **only to the extra memory** (`allocate_in_the_extra`), every segment; and on a board that has none, to the RAM of the chip, because an app has to run all the same |
| **The rest of the system** | the usual rule: the small one to the RAM of the chip while more than **64 KB** remain (`pal::kHomeReserveBytes`) and the big one (≥ 4 KB) to the extra memory |

Until 0.192.93 the interpreter followed the rule of the second row: a block of four kilobytes or more went to
the PSRAM and the small ones stayed in the RAM while there was room. Since 0.192.94 every request of the
interpreter comes out of the big house or fails, and the door is called `IExtraMemory::allocate_in_the_extra`.
The price is the usual one and has to be said: the PSRAM is slower than the RAM of the chip, and a table, big
or small, that lives there is read with more cycles.

**Measured on the emulator before the arena** (0.192.93, T5S3, the launcher in front, `mem lua`):

```
asked for           210.3 KB
in the board's RAM   0 B in 0 block(s)
in the PSRAM        210.3 KB in 2432 block(s)
```

Since 1.2.15 those two last rows are the arena: `arena`, `arena in RAM` and `arena in PSRAM`, with the bytes
and the segments of each house, because the live bytes all live inside it. `mem blocks` no longer loses rows
for Lua.

**And the RAM of the chip is left almost untouched**: `mem` says `ram in use 352 B of 158.9 KB` with the launcher
and its page running, where it used to say 96.0 KB. The two thousand four hundred requests are, almost all of
them, small tables and strings that used to be spread over the two houses.

**Why three hundred and eighty kilobytes.** The launcher has, at that moment, thirty-six manifests read and
turned into tables, the thumbnails of twelve images, its page, and the whole system API in globals and
metamethods (`ui`, `sys`, `fs`, `net`, `touch`, `canvas`…). A Lua value costs: an empty table is **56 B** and
every field adds an entry of sixteen; a string carries the header, the hash and the final zero; a closure is
forty bytes plus the upvalue. Three hundred and eighty kilobytes are some ten thousand entries, and the peak
(`worst`, 392.8 KB) is the moment in which the launcher rebuilds the list of apps with the old one and the new
one at the same time.

**There is no collector row and it is on purpose.** `lua_gc(LUA_GCCOUNT)` in this Lua (5.4) returns
`totalbytes + GCdebt`, which is **exactly** the same sum that `counting_alloc` carries —the bytes the allocator
has given minus the ones it has taken away—: the row that used to be there ("in the collector") was the same
number twice with two names, and the comment that justified it said something that is not true (that the
collector counts the headers of every value there; it adds none). What indeed was not known is which house
every piece went to, and that is what there is now (0.192.93).

**And this is not a reservation**: `limit` is the **total PSRAM** of the board (`IPlatform::heap_limit_kb()`: 8 192 KB
on the T5S3, 4 096 on the Paper, 128 KB by default on a board that does not say any). That is why `how full` says
2 or 4 %: it is not that the app is about to not fit, it is that **the ceiling is twenty-five times the size this
app has**. The number an app has to look at is its peak against the ceiling, and the number the system has to
look at is `ram in use` from `mem`, which is another thing.

**How it is initialised, in order** (for whoever wants to follow the whole path):

1. `run <app>` (or the `lua` of the prompt, or an alarm window) → `luabind::start(Boot, limit)`.
2. `lua_newstate(&counting_alloc, &g_alloc)`: **Lua asks for its own state** around two kilobytes, and from then
   on everything goes through the same allocator; the first request opens the first segment of the arena. If it
   does not fit, `start` returns `false`, the arena closes and nothing is left.
3. `open_everything` inside a `lua_pcall`: the libraries (base, string, table, math, coroutine, utf8), the
   promises, the shell session, the administrator package if the manifest asked for it, and **the globals are
   sealed** (`seal_globals`): after this an app cannot invent a global.
4. `lua_sethook(..., LUA_MASKCALL|MASKRET|MASKCOUNT)`: the same hook counts the instructions of the turn and
   measures the calls to the API.
5. The app code is read from the VFS (**up to 98 304 B**, `kSourceCap`), it is compiled with
   `luaL_loadbuffer` and wrapped in a **coroutine** (`make_the_task`, inside a `lua_pcall` because running out of
   ceiling here would kill the process instead of returning an error).
6. Every turn of the kernel is **one `lua_resume`** of that coroutine: the app runs until it waits for a promise
   or until the counter takes the turn away (20 000 instructions by default).
7. `stop()` → `lua_close`: every block returns to the arena and `pool::close()` gives the segments back to the
   PAL through the door they came in, and the RAM and the PSRAM stay as they were.

**Nothing of the machine lives on the C stack**: the Lua stack, the tables and the coroutines are chunks of the
arena like any other, and that is why `mem` counts them in `lua` and `mem lua` says the arena and its segments.

## The prompt as an interpreter (`lua`)

`lua` on the shell turns the prompt into an interpreter session: the same state an app receives, with **the whole
API of `30 · API`** (console, `fs`, `led`, `button`, `net`, `power`, `sys`, alarms), but with no app underneath.
It is for programming and for tests without writing a file and rebooting.

- **One line at a time, and the kernel keeps turning** between lines (every line arrives as any command): the
  button, the light and the alarms keep working while you type. There is no C loop waiting for the keyboard.
- **Everything can be done there except waiting for a promise.** There is no coroutine underneath, so
  `sys.delay(100):await()` does not work there: the answer is a one-line error and the session continues. To
  wait, an app.
- **Every line is first tried as an expression** (`return <line>`) and, if it does not compile that way, as a
  statement. The order is this one and not the opposite because a call is both things: `fs.data()` compiles as a
  statement and would answer nothing, when what whoever writes it wants is the value. Thus `1 + 1` answers `2`,
  `fs.data()` answers the path, `x = 21` falls to the second attempt and answers nothing, and a call that
  returns nothing (`print(1)`, `led.set(...)`) adds no extra line. The value of a line is shown because at a
  prompt the value **is** the answer (31/10: the suite caught this with `fs.data()` answering blank).
- **An error does not eat the session**: `lua: prompt:1: …` comes out and the variables you already had are there.
- **The session is a band with a name of its own**: `sys.board` is the one of the board (or the one of the model
  the emulator imitates, docs/85), its `fs.data()` is `/data/lua` and nobody looks at the `boards` list (there is
  no manifest). A clock armed in it has no app to return to when the session is closed.
- **Leaving**: `exit` (or `quit`), and what the session had taken —the light— is let go, as when an app leaves
  (docs/75).
- **While the session is open, the interpreter is its own**: an alarm window cannot start (there is only one state
  at a time), and the log says so.

## Determinism

**The seed is put by the kernel and comes from the hardware** (0.174.8). Until now the one there was was Lua's
own —`setrandfunc` of `lmathlib.c` seeds with `time(NULL)` and with **the address of the state**—, and on this
board that meant two bad things at once: `time(NULL)` is **zero** until somebody sets the time (this system does
not touch the newlib clock, its own is `time.now()`), and the address of the state is the same at every boot
because the heap is the heap. So **two boots could give exactly the same sequence**, which is the worst a
generator can do.

Now, after opening the libraries, `open_libraries()` calls `math.randomseed(a, b)` with **two words of
`ISystem::random()`**: on the board the generator of the chip, with the ADC window that docs/50 explains —and,
with the radio on, the real number of the chip (0.178.6)—; on the emulator, the clock of the machine and its
process. And **an app that wants to reproduce itself calls `math.randomseed(n)` and that is it** —it is Lua's door
and nothing has been taken away from it—, which is what a suite case that needs the same page twice does.

**The emulator has `--seed <n>`**: with a number, the same run twice (the same figures, the same order of a deck,
the same seed of the interpreter); without a number, every run is its own. It is what a test that wants a
repeatable result without touching the app uses. On the board there is no such switch: `set_random_seed` is a
no-op there, because a firmware whose sequences can be made to repeat is a predictable firmware (docs/50).

## Errors

- Every call to Lua goes through `lua_pcall` with a message handler that adds the `traceback`.
- The errors of the kernel are tables `{ code = "E_...", message = "..." }`; the errors of the app code are what
  the app throws (usually a string).
- When an app dies from an error, the console receives the message and the first lines of the traceback. **There
  is no error page**: the console is the only one that says it, also on the board with a screen (docs/30).
- An error inside an alarm window **does not** kill anything else: it is logged, the window is closed and the
  foreground continues.

## A single API

There are no API versions and the manifest does not declare any. There is one API and that is it: if a call
changes shape, it changes for everybody at once, and there is no number an app can compare to keep the old one.

When the moment comes to break something, the way will be to add the new call next to the old one, keep both for
a season and remove the old one when no app of the image uses it. The `version` field of the manifest and the log
are what is left to know what every app had installed.

## Things the user of this documentation has to know

- `string.pack`/`unpack` are there, but an app should not use `struct` to read big file formats: that is what the
  read window of `70 · File system` is for.
- Concatenating in a loop spends memory of the budget. To build long text, `table.concat`.
- Every new coroutine costs a stack; an app must not make hundreds of them.
