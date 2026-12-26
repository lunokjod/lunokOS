# 75 · Memory budget

### What a camera costs (1.1.0, docs/47)

Measured with `pio run -e m5-timer-camera-f-idf` (2 010 137 B of the 2 621 440 of the partition, 76,7 %): the sensor,
HTTPS with mbedTLS and mDNS fit in with **610 KB of headroom**. In RAM, the camera puts nothing: **both frames are in
PSRAM** (~60–90 KB each at SVGA and quality 12) and the JPEG **is never copied** —it is sent from where it is and
returned to the driver when the last byte has gone out—. What does take internal RAM is the server's TLS (one connection
at a time, ~30 KB) and the two server tasks (443 and 80).

## The rule

**The only thing that allocates dynamically is Lua.** Everything else is fixed tables, pools and buffers, decided at
compile time and counted here. If a kernel piece needs to grow at run time, it is a design error and it is discussed
before it is written.

Where the rule comes from: the reference board has **320 KB of RAM and that is it** (no PSRAM, nothing). A system that
fragments memory lasts three hours and then dies, and that cannot be debugged.

## Ceilings

| Level | Who sets it | Value |
|---|---|---|
| Board RAM | The hardware | 320 KB on the M5 ATOM, without PSRAM |
| Free heap with the prompt | **Measured on the ATOM, 30/10, with LittleFS mounted and Lua in the binary** | **338 864 B** |
| Minimum heap seen | **Measured on the ATOM, 30/10** | **327 496 B** with the prompt alone; **315 944 B** with an app that waits; **301 640 B** with an app that draws, waits and reads |
| VM ceiling | `kDefaultHeapBytes` in `lib/kernel/src/shell.cpp` | **131 072 B** while `heap_limit_kb()` does not say another number (it was 65 536 until 0.81.2, see the section on the floor) |
| Ceiling per app | `IPlatform::heap_limit_kb()` | The VM's (131 072 B) while the board does not say another one |
| **Code ceiling of an app** | `kSourceCap` in `lib/kernel/src/shell.cpp` and `kModuleCap` in `lib/luabind/src/luabind.cpp` | **98 304 B** since 0.149.0, and it was **65 536 B** since 0.143.0. It is the ceiling of **one file**, entry or module: an app can be more than one with `require` (0.148.0), each module asks for the block of its own size since 1.2.11, and `kModuleCap` caught up with `kSourceCap` then (it was 65 536 B) |
| **Interpreter floor** | Measured on the emulator's ATOM, 4/11, with `sys.heap()` when an app starts | **29 842 B** before the app runs a line: 13 021 of Lua and its libraries, 13 200 of the UI library (canvas, keyboard, faces) and 3 600 of the other globals. It is what an app **cannot** use of its ceiling |
| **Extra memory (PSRAM)** | `IPlatform::extra_memory()` (returns `{chip_bytes, total_bytes, free_bytes}`) and `pal::IExtraMemory` | **4 096 KB on the Paper** (the chip has 8 MB and the ESP32 maps half of it) and nothing on the ATOMs. It is the ceiling of an app on this board (docs/50) |
| Where the interpreter blocks live | `counting_alloc` in `lib/luabind/src/luabind.cpp`, the arena of `lib/luabind/src/arena.cpp` and `IExtraMemory::allocate_in_the_extra` in `lib/pal` | **Inside the arena of the interpreter** since 1.2.15: the PAL gives a few big segments (the first is `limit/8`, clamped to **16–128 KB**) and every Lua value is carved out of them, so the books of the memory see **one row per segment** and not the 2 432 small blocks of the launcher (docs/20). **All in the extra memory** since 0.192.94 (the owner: *"from now on all memory Lua asks for must be PSRAM exclusively"*); before it was a size —4 096 B, `kExtraThreshold`— and below that they went to the chip's RAM. On a board without PSRAM, the chip's RAM and that is it (docs/20) |
| Instruction budget | **20 000 per turn** by default since 0.174.7 (they were 100 000, 0.90.0) and **adjustable** with `cfg turn <n>`, from 2 000 to 200 000 | When it runs out, the app does `lua_yield` and the kernel recovers the turn; **it is not killed**. It is the latency of the system, not its throughput: a shorter turn is a finger that waits less (docs/20, docs/30) |
| Ceiling seen on the **Paper** | **Measured on the board, 31/10**, with a hundred promises in a row and `mem` | `heap used 37 883 B, peak 37 883 B`: the measurement is from before 0.7.0, when the board still answered the default ceiling. **Today** `IPlatform::heap_limit_kb()` says **4 096 KB** there (the mapped PSRAM) and the same measurement gives `limit 4 194 304 B` |

Note on the 338 864: it is larger than the 320 KB of the chip's data sheet because the ESP-IDF heap includes
instruction regions that can also be used as memory. The number that counts for us is the one the system reports, not the
sum in the datasheet. The 346 524 B and 341 200 B that were there before were **from before the filesystem and Lua** and
are replaced by these, not inherited.

## The interpreter floor, table by table (1.0.0)

The **29 842 B** of the floor are not a number that falls from the sky: they are the Lua library plus **thirty-three
tables** that were all made, always, before the app ran a line. Measured on the emulator with the prologue
instrumentation (2/12, counter of the `luabind` allocator):

| What | Bytes |
|---|---|
| The Lua library and its libraries | **14 461** |
| The system tables, all together | **+12 745** |
| — `json` | 2 248 |
| — `bt` | 2 022 |
| — `cfg` | 1 747 |
| — `sys` | 1 611 |
| — the other twenty-eight, on average | ~185 each |
| Compiling and starting to run an app | ~19 700 (a chunk of 91 B leaves it at 50 552 B at most; one of 6 329 B, at 70 219 B) |

Since **1.0.0** the machine is made with the tables the app's manifest allows (`permissions`, docs/40) and not with all
of them. What this saves is measured with what an app does not ask for: a page that only wants `console`, `sys` and `ui`
does not pay `json`, nor `bt`, nor `cfg`, nor `net`, nor `http` — which are, between them, more than **6 kB**. The
account of the launcher and of the games is the case that gave birth to it: **54,3 KB** at most with the whole machine and
**~41,6 KB** with the counted tables, that is, **~12,7 KB** that stay for the app's code — and on the ATOM Lite with
Bluedroid this is, exactly, the SBC encoder that did not fit (docs/50, docs/60).

**What does not change**: the Lua floor (14 461 B) and the cost of compiling (19 700 B) are from an app that exists and
not from a list; an app that does not ask for any table does not save the compiler. And the code of each table is in the
binary anyway: what is saved is the **construction** of the table, which is what is paid on the heap.

## Static consumption

| Component | Reserve | Consumption |
|---|---|---|
| Event queue | 16 × `sizeof(Event)` | **128 B** (16 × 8 B) |
| Log ring | 2 KB | **2 048 B** |
| Light effects engine (`led`) | 4 system effects + the app's layer | **about 250 B**, calculated with `sizeof` (see §"The effects engine"); the 0.10.0 build adds **+312 B** of RAM with the `env` module inside, and they cannot be separated without removing one |
| Shell line editor | 1 line of 128 B + 1 draft of 128 B + 8 commands × 128 B | **1 304 B** (measured with `sizeof`) |
| App line buffer (`luabind`) | 1 × 128 B | **128 B** |
| Extension selector (`shell`) | 8 candidates × 32 B + path (128 B) + extension (16 B) | **400 B** (measured: removing the saved choice lowered static RAM from 28 948 to 28 756 B, and widening the path from 96 to 128 B raised it 32 B, to 28 788 B) |
| Kernel command buffer | 1 × 128 B | **128 B** (on the stack) |
| Log line | 1 × 160 B | **160 B** (on the stack) |
| Stack of the console reader task | 2 048 words | **8 192 B** |
| Mount table (`vfs`) | 10 entries (9 occupied on the Paper: `/littlefs`, `/apps`, `/res`, `/data`, `/sd`, `/rtc`, `/fram`, `/nvs` and `/cfg`; 7 on the ATOM, which has neither card nor FRAM) | **10 × (name + state + 40 B)** |
| File pool (`fs_ops`) | 8 × (handle, position, size) | **288 B** in total with Lua's object (measured: the ATOM's static RAM has gone from 31 044 to 31 332 B) |
| Timer queue | — | **there is no separate one**: an app's `tick` is an alarm that repeats (`spec.repeat_ms`, 0.192.68) and occupies one of the eight entries of the alarm queue, so what it costs is the row below |
| Alarm queue (`lib/alarms`) | 8 entries of 112 B | **896 B** (measured with `sizeof`: `alarms::Entry` is 112 B) |
| Copy of the app's name (`luabind`) | 1 × 32 B | **32 B** (the `Boot` carries pointers from the caller and they can die before the app) |
| GitHub listing reader (`repository`) | 1 × `sizeof(Listing)` | **2 280 B** (measured with `sizeof` on 4/11: window of 2 KB + 48 B of name + 148 B of address + the handle). **It is static and there is only one** (`Listing::one()`, 0.88.4): it was a local of `entry_at` and two of `print_listing`, that is up to 4 560 B of stack on a path that already comes from the shell with the download on top, and the `loopTask` stack is 16 384 B (the QR of 4 096 B made it crash with `canary watchpoint`, §"Stack") |
| `/nvs` value buffer (`kernel`) | 1 × 1 024 B | **1 024 B** (a whole value in memory: opening a file cannot reserve; docs/70) |
| Painters' blocks (`ui`) | `paint_row` 3 × 256 B and the title of a card 96 B | **864 B**. **The title was born at 192 B and the Paper's link said no**: `dram0_0_seg overflowed by 32 bytes` (0.189.102). A block that can be counted is what makes the next one be measured before raising it —and a painter's cannot be stack, since a widget is drawn inside another's turn— |
| An app's last error, copied for the page (`luabind`) | a text for the error page | **512 B**, and the Paper is the one who set the number: with the 640 it had at birth the link said `dram0_0_seg overflowed by 128 bytes` (0.189.162), and the page that does not fit says what is missing with its three dots. The first version of the page kept **the twenty-four lines** already split (2 304 B) and the Paper's link said no before any test: now the text is walked **twice** —once to count the lines and once to draw them— with a line of 96 B on the stack and no table in `.bss` (docs/30, docs/50) |
| The CPU policy and its ceiling (`power`) | a `bool` and a `uint8_t` | **they were 8 B of `.bss` with their filling** and the Paper's link said no again (`overflowed by 8 bytes`, 0.189.107) the day the second one arrived: now they are **a single byte of bits** —the three steps the person allows and, on the fourth, whether the policy is on— and the two doors of the `.bss` are paid with the title of a menu that goes down from 192 to 128 B. **When a board's `.bss` is already full, a byte is a byte**; the measurement of the linker error is what says how much is missing, and not an estimate |
| The map (`kernel/mapview` and the bridge) | the thirty books of the cache (30 × 84 B), the list of what is missing (48 × 16 B), the two rows of pixels of a street (2 × 256 × 4 B) and the points of the street (256 × 16 B) | **9 432 B that `1.1.30` put into `.bss` and the Paper's link refused**: `dram0_0_seg overflowed by 2912 bytes`, with the order of bands that the CI did not compile. Since **1.1.33** they are **in the same PSRAM block as the spans**, asked once (`mapview::cache_ready`) and counted as a single thing; in `.bss` five 4 B pointers remain. A page without a map does not pay anything for it, and a board without PSRAM does not compile the map (it is screen code, docs/30) |
| The chart (`ui.chart`) | 192 values of 2 B and 192 times of 4 B, on the **stack** of the call and not in `.bss` | **1 152 B** (0.192.60, and they were 288 B with forty-eight samples in 0.189.144): the bridge walks the two Lua tables into the `chart_draw` frame at **every draw**, and a series of samples never becomes a static that the Paper has to make fit. This board's `.bss` is already full and a series lives as long as the page that draws it. **The ceiling is one hundred and ninety-two and not forty-eight** because the `Stats` window is half an hour (one hundred and eighty-one samples of ten seconds): what grows is the frame of **one** drawing path, and the `loopTask` stack (16 384 B) pays it only while it draws (docs/30, docs/45) |

### What the radio costs (measured on 30/10, ATOM)

| What | Before | With the radio | Cost |
|---|---|---|---|
| Flash | 482 909 B | **932 645 B** | **+449 736 B** |
| Static RAM | 31 340 B | **52 460 B** | **+21 120 B** |

And the **provisioning** (Espressif's component, with SoftAP and Security 1) on top: flash
**932 645 → 1 034 765 B** (**+102 120 B**) and static RAM **52 460 → 52 516 B** (**+56 B**).
And the **QR** that is drawn on the console: flash **1 034 765 → 1 038 889 B** (**+4 124 B**) and static RAM
**52 516 → 56 532 B** (**+4 016 B**, almost all the symbol's matrix, which is static so as not to reserve anything when
drawing it).

The general QR (versions 1-20, four levels, three modes) and its Lua call: flash **1 038 889 →
1 042 333 B** (**+3 444 B**) and static RAM **56 532 → 62 980 B** (**+6 448 B**). Of these, the
library has `g_fn` (function module map, 1 177 B) and two codeword buffers of 1 200 B, and
`luabind` has the 4 096 B of the symbol that can be returned to an app (`qr.encode`). **The version 20
limit is exactly this price**: raising it to 40 would ask for some 12 KB more of RAM for a symbol that fits
nowhere. **530 567 B** remain free.

### The stack is memory too, and on 30/10 it ran out

The first version of the general QR had an error correction block matrix **on the stack**:
`uint8_t ec[64][64]`, 4 096 B. On the emulator it was never seen because the PC's stack is big; on the
board it crashed right away:

```
Guru Meditation Error: Core 1 panic'ed (Unhandled debug exception).
Debug exception reason: Stack canary watchpoint triggered (loopTask)
```

The **`loopTask` stack is 8 192 B** and the call chain (`poll` → `provision_start` →
`print_qr` → `qr::encode` → `build_codewords`) took more than half of it in one go.

- **The rule, now**: no big buffers on the stack. Anything beyond a few tens of bytes goes to **static**
  (one encoder at a time, a second copy would buy nothing). Cost of the change: **+952 B** of static RAM,
  which is less than it occupied on the stack and is not lost.
- **What watches over it**: `test_the_table_fits_the_working_buffers` checks that the table never asks for
  more than **25 blocks** nor more than **30** correction codewords per block between versions 1 and 20, which
  is the size of the buffers. If someone raises the version limit, this test says so before the board does.

The Wi-Fi network alone (without TLS) eats **449 736 B**, 28,6 % of the app partition. TLS has been there
since 31/10 and costs **+196 348 B** more, already measured and in the "The price of TLS" section above.

The rows that say "does not exist yet" are not holes: they are components of later milestones and they are
measured when they are made. The rest are measurements taken from the code and from the linker map, with a date.

Linker measurements on the ATOM on 31/10 (`pio run -e m5-atom`), with Lua 5.4.7, `run`, the promises and the
download of a page with TLS inside, plus the settings module (`/cfg`), the rewrite of `/res`, the console
flush before sleeping and the measurement of the last wake: **+3 612 B of flash and +40 B of RAM** over the
previous measurement of the same day (2 005 361 B and 92 624 B).

| What | Value |
|---|---|
| Flash | **2 020 769 B** of 3 145 728 (64,2 %) — the application partition is 3 MB since 31/10 |
| Free flash | **1 124 959 B** |
| Static RAM | **93 096 B** of 327 680 (28,4 %) |
| **Measured with 0.10.0** (1/11, `pio run -e m5-atom`): it is today's total, and what grows from the middle column of this section are `/rtc`, `/fram`, `poweroff`, the extra memory, the light effects and the ambient sensor. The `atom_matrix` gives **2 020 781 B** and **95 464 B** (29,1 %) | — |
| Peak of an app that waits for nothing, on the ATOM | **10 897 B** of 65 536 (Lua allocator, **measured on the board on 30/10** with `mem` and a three-line app, with 0.10.0 and the floor of then). **With 0.81.2 and the 128 KB ceiling, the same app on the emulator's ATOM gives 31 655 B of 131 072** — the interpreter floor is what has grown, not the app |
| Peak of an app that waits for nothing, on the emulator | **31 655 B** of 131 072 (measured on 4/11 with 0.81.2; they were **14 364 B** of 65 536 with 0.10.0, and what has gone up is the UI library that every interpreter registers when starting) |
| Peak of an app with `sys.delay(1000)` on the ATOM | **13 402 B** of 65 536 (**measured on the board on 30/10** with `mem`) |
| Peak of an app that draws and waits, on the ATOM | **26 821 B** of 65 536 (**measured on the board on 30/10**, twice: 26 808 and 26 821); minimum heap seen, **301 640 B** |
| Peak of an app with `sys.delay(1000)` on the emulator | **17 285 B** of 65 536 (the same code on the PC) |
| Peak of an app with **100 promises in a row**, on the emulator | **38 205 B** of 65 536 (100 × `sys.delay(1)`, 115 ms); before the loop, 19 969 B |
| Peak of an app with **100 promises in a row**, on the ATOM | **27 018 B** of 65 536 (**measured on the board on 30/10**); before the loop, 15 665 B → **11 353 B** of overhead; 100 waits of 1 ms in **199 ms** |

## The price of Bluetooth, measured (31/10)

Bluetooth provisioning is what the manufacturer recommends, and the stack that
this build links is **Bluedroid** (`CONFIG_BT_ENABLED=y`, `CONFIG_BT_NIMBLE_ENABLED`
no; there is no `libnimble.a` in the package). Side by side with the number in front:

| | Before (SoftAP) | With Bluedroid |
|---|---|---|
| Flash | 1 050 677 B | **1 761 265 B** (+699 940 B, ~684 KB) |
| Static RAM | 68 392 B | **84 408 B** (+16 016 B: +12 856 from Bluetooth, +1 344 from the queue, +1 856 from the time client) |
| Application partition | 1 572 864 B → **111,3 %** | 3 145 728 B → **55,7 %** |

That is: **it did not fit**. With the partition table of before the build said
`Flash: 111.3% (used 1750617 bytes from 1572864 bytes)` and failed. The two slots
of 1,5 MB have been merged into one of 3 MB (`partitions.csv`), which the same table
already foresaw: the second slot was for OTA, and OTA does not exist. The price is that **there is
no over-the-air update**; the firmware comes in through the cable, which is what is done today.
If OTA ever comes back, the first thing that has to go is Bluetooth provisioning
with Bluedroid.

**And with NimBLE, the same Bluetooth costs a third** (0.190.179, the owner: *"add bluetooth to the project"* and *"Are
you sure it doesn't have nimble?"*). Measured on the ATOM with today's partition table and the whole kernel on top:

| | Without radio | With NimBLE (BLE-only) |
|---|---|---|
| Flash | 1 516 693 B (57,9 % of 2 621 440) | **1 759 081 B (67,1 %)** — +242 388 B |
| Static RAM | 71 124 B | **88 456 B** — +17 084 B |
| Internal heap before/after opening the keyboard | — | **169 364 B → 139 820 B**, that is **29 544 B** |

That is, the small stack does the same service as the manufacturer's for **+242 KB instead of +684 KB** of flash, and it
is what makes a Bluetooth keyboard fit on a chip without PSRAM. **And it fits with room to spare** (measured on the ATOM
on 21/11, with the whole kernel loaded):

```
lunok> bt on
[I][BT] the keyboard is up as "lunokOS": 169364 B of internal memory before, 139820 B after (29544 B spent)
```

The **43 156 B free** of that Wi-Fi note were from a much worse moment —with the network radio asking for its share— and
they are not this chip's budget: the kernel at rest has **169 KB** of it, and the keyboard spends **29 KB**. What remains
after opening it is what an app that draws has to have, and that is why the switch (`cfg bt`) can be on by default
(docs/50).

Bluetooth **does not come on at boot**: `bt_ready()` raises it when someone asks for
`provision` and the scheme releases it when done (`WIFI_PROV_SCHEME_BLE_EVENT_HANDLER_FREE_BTDM`).
A board that is never provisioned does not pay the stack in RAM, only the code in the binary.

## The source code ceiling, raised to 8 KB (31/10)

`run` reads the app's Lua file into a static buffer before compiling it, and this buffer was
**4 096 B** (`kSourceCap`). A source of eleven ramps makes **4 407 B**: the system answered
`too big to run: /apps/matrix-app/matrix.lua`, which is a limit saying no to an app that fits on the
board. The ceiling is now **8 192 B**, and it is paid in static RAM, which is what the table says:

| | Before | With the ceiling at 8 KB |
|---|---|---|
| Static RAM | 88 256 B | **92 456 B** (+4 200 B) |
| Flash | 1 987 113 B | **2 000 681 B** (+13 568 B) |

The +4 200 B of RAM are **+4 096 from the buffer** and some **+104 from the IMU** (the driver's table and
state); the flash goes up much more because this turn also brings in the work of the boards, of the
`lua` session and of an app that reads the sensor. A bigger buffer **does not** mean an app can be as big as it
wants: what rules is the app's memory, and the ceiling is what says when an app does not fit before
spending a single byte of heap.

## The source code ceiling, raised to 16 KB (2/11)

The `kSourceCap` ceiling was **8 192 B** since 31/10. The `buttons` example, when the real callbacks were added to it (an
`on_click`, an `on_activate` and an `on_focus` per button, with the counts beside them), reached **9 329 B** and the
system said `too big to run: <the app's path>`. An example that does not start is not an example, and what had grown was
not filler: it was what the app teaches. The ceiling is now **16 384 B**, and the price is exactly twice the buffer:

| | With the ceiling at 8 KB (0.49.1) | With the ceiling at 16 KB (0.50.0) |
|---|---|---|
| Static RAM | 116 020 B | **124 212 B** (+8 192 B) |
| Flash | 2 165 137 B | **2 165 137 B** (+0 B) |

The flash does not move because the buffer is data and not code. **What does not change is what rules**: the ceiling says
when an app does not fit *before* spending a single byte of heap, and what really limits an app is its memory, not this
number.

## The source code goes to the heap (2/11)

The 16 384 B buffer was **static**, and on 2/11 the price was seen: with the board identity of the
minimum inside the project, `pio run -e m5-atom-matrix` stopped linking with

```
region `dram0_0_seg' overflowed by 1184 bytes
```

This buffer is used **a single time per app start** and lasts as long as a `luaL_loadbuffer`, which
compiles it and does not look at it again. Keeping it always reserved is paying sixteen kilobytes for one
millisecond; the `ATOM Matrix`, which is the worst case, does not have them. What it does now is **ask for
it from the heap in `load_source()` and return it right after compiling** (in `run_app` and in
`run_window`, and also when the interpreter does not start).

| | Static buffer (0.55.0) | Buffer on the heap (0.56.0) |
|---|---|---|
| Static RAM of the ATOM | 123 392 B | **107 008 B** (−16 384 B) |
| Static RAM of the Matrix | **did not link** (1 184 B too many in `dram0`) | **109 376 B** |
| Flash of the ATOM | 2 081 113 B | 2 081 225 B (+112 B) |
| Flash of the Paper | 2 166 817 B | 2 166 893 B (+76 B) |

The +112 B of flash are the `malloc`/`free` and the three exits that release it. **It does not contradict the rule of not
putting big buffers on the stack** (above): the rule forbids the **stack**, not the **heap**, and a block that is asked for
and returned before the app runs a line is not paid by anyone when it is not used. If the `malloc` fails, the system says
so (`no memory for the source`) and does not start the app, which is what it has to do.

## The source code ceiling, raised to 64 KB (8/11, 0.143.0)

This system's EPUB reader is **49 710 B** of Lua —the shelf, the page, the foot, the menus, the index and the
two faces— and the 49 152 B ceiling said `too big to run` to it just when C14 arrived. The ceiling is now
**65 536 B**, and the price is the same as before and for the same reason: the block is from the heap and it is returned
before the app runs a line (0.56.0), that is, **64 KB are 32 KB of heap while an app starts and nothing while it runs**.
The flash does not move.

What it is **not**: the decision of docs/46 D6, which wants to choose between a much bigger ceiling and a `require` for
the apps. The reader's chunk and the cost of this step on the emulator **have not been measured** and remain in docs/95.

## A module's block (8/11, 0.148.0)

**And the block of an app's code is asked for by its size and not by the ceiling** (0.200.75): `read_source` reserved
**98 304 B for any app** before knowing how big the file was, and that is a quarter of the ATOM's heap to start a
four-kilobyte app. On the Bluedroid target, which has fifteen kilobytes more of `.bss`, the ceiling no longer fit in one
piece and `run speaker` said **`no memory for the source`** with an app of 4 198 B (the owner, 6/12). Now the size is
asked for, the size **plus one byte** is reserved —which says whether the file has grown between the question and the
read— and a file that fills the ceiling is refused the same as before (docs/30, docs/40). **The module takes the same
trim and the same ceiling** (1.2.11): `require` asks `module_size` first and takes the block of the text, plus one
byte, and `kModuleCap` is **98 304 B** as `kSourceCap` is — before, it was 65 536 B, and `tile_anchors.lua` of
`dungeon_o_clock`, 65 641 B, said only that the path did not fit (docs/46 D6). **And `tile_anchors.lua` went down to
3 412 B** (1.2.12): the boxes of the tiles are no longer a table of the app; each pack carries the box of every sprite
in its directory entry and the app asks `ui.sprite_box(path)` (docs/30).

`require` reads a module inside a block **of its own size** and returns it **before the module runs a line**: the chunk
already has its strings and the text must not live while the module waits. That is, the cost is **one block the size of
the module while it is being read** and nothing else: there is no second ceiling and there is no module text kept beside
the app. A text that fills the ceiling is refused before it is read, with its size and the ceiling in the message, and a
text that grew between the question and the read is refused too (`E_TOOBIG`), because a text that has been cut is not a
module.

## The box of a tile is in its pack (1.2.12)

The sixteen packs of `dungeon_o_clock` are `TPK2` version 2: the directory entry of a sprite is 64 bytes —name, offset,
size, `w`, `h`, anchor `x`, anchor `y` (`uint16`, `uint16`, `int16`, `int16`)— so the anchor travels in the same file as
the picture and the table of boxes the app carried (`tile_anchors.lua`, 65 641 B) is gone. Each sprite is four bytes
more in its pack (343 sprites of `abbey` are 1 372 B): nothing beside the 200 KB of a pack. The kernel reads both
versions, so a pack of version 1 still draws, and `ui.sprite_box(path)` says a version 1 pack has no box instead of
guessing one (docs/30). The cost in the app is the opposite of a table: the boxes of the zone on screen are remembered
by `tile_anchors.lua` while it is open, as the table was (`zone_cache`), and a cache miss is one `ui.sprite_box` call
that a preloaded pack answers from its own bytes.
## The face of a book, and its two blocks (8/11, 0.150.0)

A face that the book carries inside itself asks for **two temporary blocks** and **one permanent one**, and none of the
three is the app's code:

| Block | Size | How long it lives |
|---|---|---|
| the font file, as it comes out of the zip | **128 KB** (`kFontFileBytes`, the ceiling of a book font) | until the book's `close`, and it is used again at every `font` |
| its sfnt, when it was a `.woff` | up to **512 KB** (`kFontSfntBytes`, the `totalSfntSize` of the header) | idem, and it is only opened when a book brings one |
| the face that the system draws | the whole file of a TTF of outlines, or the glyph table | while the book is open: **it is one of the three face slots of the app** (docs/30) |

That is, a book with a 60 KB font in a `.woff` costs some **60 KB of file, 150 KB of sfnt and 150 KB of face** while it is
open, and nothing when it closes: the book's blocks are returned at `close` and the face is given back with
`font:release()` when the app opens another book or returns to the shelf. On the Paper (4 MB of extra memory) it is a
third of what fits; on the ATOM it does not fit and the refusal is clean —"there is no room for the face of the book"— and
the book is read with the disk font.

## The reader in four files, and the ceiling at 96 KB (8/11, 0.149.0)

The decision of docs/46 **D6** taken from both sides at once, which is how the owner asked for it:

- **the reader is four files**: `reader.lua` (the entry and the page: **1 203 lines and 49 215 B**, **101 locals** in the
  main chunk and 39 functions), `chapters.lua` (**204 lines, 8 722 B**: the `container.xml`, the OPF, the `nav` and the
  `toc.ncx`), `library.lua` (**68 lines, 2 865 B**: the shelf and the position of each book) and `notice.lua`
  (**90 lines, 3 609 B**: the band and the notice card, with its state). Total **1 565 lines and 64 411 B**, and the
  biggest file goes down from 60 930 to **49 215**;
- **and `kSourceCap` goes from 65 536 to 98 304 B**, because what remains in the entry —the page, its pagination and the
  foot— is still a chunk and the three things that come add lines to it. The headroom of one file is now **49 089 B**, more
  than the whole app of today.

The price is the same as before and for the same reason: the block is from the heap and it is returned before the app runs
a line, that is, **96 KB are the biggest block an app start asks for and nothing while it runs**. The board with the least
heap is the ATOM, with **338 864 B** free measured, and the block is a quarter of it during the start.

**What has not been split, and why**: the page, the page count, the string of beads, the foot, the lists and the
menu **share the app's state** (the book, the byte, the page table, the running count, the key mode…), and touching them
means passing this state to a table that everyone reads and writing `S.` on every line of the app. It is a change that has
to be made **with the tests running**, not blindly, and that is why it remains as its own work if it is ever needed: today
the headroom is 49 089 B and it is not needed.

## A block that does not grow does not run out of room (4/11)

The emulator's heap (`pal_host`, `HostExtraMemory`) has **two houses** like the board: the chip's RAM and the extra memory
(the Paper's PSRAM). A `resize` that could not grow where it was tried the other house and that was it, and if the block
was in the PSRAM and the neighbour behind it was taken, it said no — **with four megabytes free in the same
PSRAM**. It came up opening the 1,3 MB file of an `http` page: the `luaL_Buffer` of `fs.read_at` asked for
88 572 B and the interpreter said `not enough memory` with `home free 50 568 / extra free 4 056 272` in hand.

Now a `resize` that does not fit where it is **moves the block to any other spot of its house** (`move_into`), which is
what a real heap does: a block of eighty-eight kilobytes does not need the place right behind it, only
some place. It is an error of the emulator and not of the board —the `esp32` brings its own `malloc`— and that is why what
changes is the model, not the system (docs/85).

## The ceiling of an app, at 128 KB (4/11)

The default ceiling had been **65 536 B** since the beginning, and on 4/11 it stopped being enough **without
any app having grown**: the same `writer` that the test used to write six files of 15 000 B on 3/11 began to say
`not enough memory` with the widget library inside, and the editor (31 937 B of code, 32 KB of input buffer) did not start
on the ATOM. The reason is the **floor**: every interpreter spends **29 842 B** before the app runs a line.

| | With 0.67.0 (before the widgets) | With 0.81.2 |
|---|---|---|
| Interpreter floor on the ATOM | some 12 000 B | **29 842 B** |
| Peak of an app that waits for nothing | 14 364 B of 65 536 | **31 655 B** of 65 536 |
| The test's `writer` (6 × 15 000 B) | passes | **`not enough memory`** |

The ceiling is now **131 072 B**, and the number is not a taste: the ATOM answers **338 864 B free** (measured
with `mem`, docs/95), that is, 128 KB is 39 % of what there is and the system keeps 208. The Paper never reaches
it —it says its own ceiling of 4 MB of PSRAM— and the boards without extra memory (the ATOM, the Matrix)
are the only ones that use it.

**What this is not**: a permit to spend. The 29 842 B floor is what has to be looked at when an app says
`not enough memory`, and an app that asks for 128 has to be able to justify it with a measurement like the one in this
paragraph.

## The code ceiling, at 32 KB (4/11)

The vim-like editor that existed then (`apps/edit/edit.lua`, which is no longer on disk) makes **26 644 B** and on 4/11 the
system said `too big to run: /apps/edit/edit.lua` to it: the ceiling was 16 384 B. What had grown was not filler —it is a
real editor, with undo, search and the save commands— and an editor that does not start is not an editor.

| | Ceiling at 16 KB (0.56.0) | Ceiling at 32 KB (0.65.0) |
|---|---|---|
| Static RAM | 107 008 B (ATOM) | **107 008 B** (+0 B) |
| Heap while the app compiles | 16 384 B | **32 768 B** |
| Heap while the app runs | 0 B | **0 B** |
| Flash | 2 081 225 B (ATOM) | the same code, +0 B of data |

The buffer has been on the heap since 0.56.0 and **it is returned right after compiling** (`drop_source`), that is, what
goes up is a transient block of 16 KB that lasts as long as a `luaL_loadbuffer`. The number that limits an app in real
terms is still its heap (docs/75, above), not this one.

## The M5 Paper, with the inherited radio (31/10)

`pio run -e m5-paper` of 31/10, with what this board inherits from the chip (`esp32_caps()`, `esp32_net()`,
docs/50):

| | |
|---|---|
| Flash | **2 108 973 B** of 4 194 304 (50,3 %) — the application partition of `partitions_16mb.csv`, **measured with 0.13.0** on 1/11 |
| Free flash | **2 085 331 B** for whatever comes (the text and the fonts are first) |
| Static RAM | **94 188 B** of 327 680 (28,7 %); the build reports 2,1 % because the board's denominator includes the 4,5 MB of PSRAM |

**The battery and the clock with a cell are what the ATOM does not pay**; the wake measurement, on the other hand, is
kernel code and it does reach it. The first two are from the chip: `hal_esp32/battery.cpp` (ADC1 and
the eFuse), `hal_esp32/bm8563.cpp` (the I2C chip), `hal_esp32/i2c.cpp` (the bus) and the curves and the
calendar of `hal/`. Side by side on the same day: **+5 276 B of flash and +48 B of RAM** for the battery,
**+13 376 B and +152 B** for the bus and the clock (2 069 285 B and 92 972 B → 2 082 661 B and 93 124 B) and
**+692 B** for the last wake measurement, which is kernel and that is why it **does** reach the ATOM
(2 008 281 → 2 008 973 B). The other two do not reach it because no call touches them and
the linker does not take them.

**The price of inheriting the radio, measured with the two builds of the same day**: the Paper without radio was
**553 665 B** of flash and **52 336 B** of RAM; with `esp_wifi`, the provisioning, the NTP and
`esp_http_client` with the certificate bundle it is 2 083 369 B and 93 124 B, that is **+1 529 704 B of
flash and +40 788 B of RAM**. It is the same block that the ATOM already paid: what costs is not the board, it is the
chip (docs/50).

## The price of the keys, measured (31/10)

The keys with their description —how many there are, on which face, in which place, whether they are simple or
composite and from which group— cost this:

| | Before | With the keys |
|---|---|---|
| `atom` | 2 000 681 B of flash / 92 456 B of RAM | **2 002 389** / **92 480** (+1 708 / +24) |
| `atom_matrix` | 2 000 673 B of flash / 94 824 B of RAM | **2 002 405** / **94 848** (+1 732 / +24) |
| `paper` | 551 201 B of flash / 52 248 B of RAM | **553 665** / **52 336** (+2 464 / +88) |

The 24 B of RAM of the ATOM are the kernel's per-key tables (state, `long` already said) and the description in
the Lua layer; on the Paper the state of three keys is added instead of one. The flash that grows is
the code of the description and the new call, and it does not depend on how many keys the board has. **The row of the
Paper is from before the radio**: the delta is still valid, and today's totals are in the section
of the Paper.

## The price of the light and the button, measured (31/10)

| | Before | With the light and the button |
|---|---|---|
| Flash | 1 971 281 B | **1 986 613 B** (+15 332 B) |
| Static RAM | 87 592 B | **88 152 B** (+560 B) |

The +560 B are the light's policy (state, colour taken, what is being shown), the button's state
(bounce, tap counter, open wait) and the Lua tables.

**And the light is only on when it says something nobody sees**: since 31/10 the policy has **two**
states (`kRadio` and `kOff`), and when an app that had taken the colour leaves, the light **goes off** and does not
return to a previous colour. A light turned on for nobody is precisely what this budget does not want.

**The light also costs in current, and that is a note for M6**: a WS2812 that is on lets out up to
**~20 mA** at full white and **close to 1 mA when it is "off"** (the chip's resting current, according to the data
sheet). That is why the policy's colours are dim and why the light is drawn **only when it
changes**: one frame costs 24 bits at 1,25 µs = **30 µs** of CPU and one write, not a loop. **Neither of these two
currents has been measured** and it is not invented: the USB meter is needed.

## The price of sleep, measured (31/10)

Sleep is what M6 brings: the kernel's power policy (`lib/kernel/src/power.cpp`), the two
depths in the ATOM's HAL, `power.*` in Lua and the path to come back from an app.

| | Before | With sleep |
|---|---|---|
| Flash | 1 957 613 B | **1 971 281 B** (+13 668 B, with sleep and `power.cpu`) |
| Static RAM | 87 408 B | **87 592 B** (+184 B) |
| 3 MB partition | 62,2 % | **62,7 %** (free: 1 174 447 B) |

The +184 B are the counter of the power work and what it costs the policy to know whether there is an app
waiting for the answer. **There is no new buffer**: a sleep note is four short strings in the NVS
(`session/app`, `session/path`, `session/detached` —since 0.190.278, so that an app that was sleeping in the
background comes back to the background— and `session/wake_at`) and the epoch mark lives in the RTC's memory.

**What remains to be measured, and it is said**:
- **Consumption at rest and active.** The ATOM has no battery and consumption is measured with a **USB meter**
  between the cable and the board; no number has been taken. What the firmware does change: with the radio
  off and the chip awake, the consumption is the `loopTask`'s at 240 MHz; in light sleep the chip stops and
  comes back; in deep sleep only the RTC is left.
- **The price of speed.** The time of an app at 80 against 240 MHz and the mA of each step: the
  USB meter is needed and, for the time, an app that looks at `sys.time_ms()` around the same loop. No
  number has been taken.
- **Drift of the hour after N hours of sleep.** The measurement is given by the system itself: `sleep` and,
  on returning, `power: woke on the timer, ±N ms from the hour it was given`. The ATOM's RTC is the
  **internal RC**, which is the worst case; the number is what M6 has to leave written here.

## The price of TLS, measured (31/10)

Downloading a page means `esp_http_client` + `esp-tls` + `mbedtls` + the build's authority bundle. Side by side with
the number in front, which is what docs/90 asked for before deciding:

| | Before | With TLS |
|---|---|---|
| Flash | 1 761 265 B | **1 957 613 B** (+196 348 B) |
| Static RAM | 84 408 B | **87 408 B** (+3 000 B) |
| 3 MB partition | 56,0 % | **62,2 %** (free: 1 188 115 B) |

Of the +3 000 B of RAM, **1 536** are the 192 B address that each of the 8 queue slots carries
(`Request`), and the rest are the work's slot and what `mbedtls` has as static.

**What has not been measured, and it is said**: the **heap during the handshake** on the board. What is known
without measuring it is the floor: `CONFIG_MBEDTLS_SSL_MAX_CONTENT_LEN=16384` means buffers of 16 KB
in and 16 KB out, and with Bluetooth on top **12 152 B** of heap are left (measured on 31/10).
That is, **TLS and BLE cannot coincide**, and it is not an opinion but a subtraction. At the prompt, with
Bluetooth down, there are **338 432 B** free, which is where the download lives.

The stack of the download task is **10 240 B** (the handshake runs on top of it).

## The wait of the promises, measured

`sys.delay(ms)` is compared with what the app says it has waited (it measures it itself with
`sys.time_ms()`), on 30/10:

| Where | Asked | Measured | Difference |
|---|---|---|---|
| ATOM (a `tick` of 500 ms) | 500 ms | **501 ms** | +1 ms |
| ATOM (a `sys.delay` of 1000 ms) | 1000 ms | **1001 ms** | +1 ms |
| ATOM (the same, another app) | 1000 ms | **1001 ms** | +1 ms |
| Emulator (a `tick` of 500 ms) | 500 ms | **501 ms** | +1 ms |
| Emulator (a `sys.delay` of 1000 ms) | 1000 ms | **1001 ms** | +1 ms |

The extra millisecond is the resolution of the kernel's turn (`kernel::poll` waits until the expiry and
then dispatches the console events before resuming the task), not a clock error. A `sys.delay` is not
good for counting time: for that there are `sys.time_ms()` and the alarms (`60 · Time and alarms`).

The peak of the apps that wait **on the ATOM** is **13 402 B** (measured on 30/10). The difference with
an app that waits for nothing is **2 505 B** on the ESP32 and **2 921 B** on the PC: that is what it costs
to have promises in flight (the `Promise` metatable, the pending table, a userdata with its user
value and the continuation table) plus the promise of this `sys.delay`.

The same code makes **14 364 B on the PC and 10 897 B on the ESP32** (an app that waits for nothing) and **17 285 B on the PC and
13 402 B on the ESP32** (an app that waits): 24 % less on the board, because on the PC pointers are 8 bytes and on the ESP32 they are
4. The number that counts for the budget is the board's; the PC's serves to compare changes
without flashing.

A hundred promises in a row cost **11 353 B** on the ESP32 and **18 236 B** on the PC above the starting
point, and the loop takes **199 ms on the board against 115 ms on the PC**: that is **1 ms of overhead per
turn** on the ESP32 (100 waits of 1 ms → 199 ms) against 0,15 ms on the PC. It is the first number we have
of the cost of a kernel turn, and what the instruction budget (then 100 000 per turn, today
20 000 and adjustable) has to let through between turns.

**Since 0.58.0 the emulator pays it** (`kTurnOverheadUs` = 850 µs, the measured difference, after
every turn and outside `--no-delay`), and since 0.60.0 **the expiry is also dispatched on the next
turn** (`kDispatchUs` = 1 000 µs on a wait that expires): **1 000 waits of 1 ms take
2 107 ms on the emulator and 1 990 ms on the board** (measured on 3/11, with the loop of a hundred promises extended to a thousand), against
the **1 064 ms** they take with the model off. The extra 6 % is the resolution of the PC's wake
and not a decision: the number that is saved is the one of the difference between the two targets, and the board has
its own ±5 %. What is **not** modelled is the instruction: there is no Xtensa in the emulator and the code of
Lua is charged separately (`--lua-cpu`, 60 ns per instruction at 160 MHz, docs/85).

The "real consumption" column is never invented: it comes from `sys.heap()`, from the `mem` command and from the map of
the linker (`pio run -e m5-atom -t size`), and the number and the day are noted down.

## The Lua allocator

It wraps `malloc`/`free` over the **arena of the interpreter** (`lib/luabind/src/arena.cpp`, since 1.2.15) and:

- Keeps count of what it has given and what has been returned.
- Compares with the app's ceiling **before** giving memory: if what is asked does not fit, it fails. The ceiling is
  the live bytes of Lua, not the reservation of the arena.
- Keeps the **peak** (the maximum that has been used) to be able to say "this app reaches X KB".
- Does not ask the PAL for one block per value: the arena takes **a few big segments** —the first `limit/8`, clamped
  to 16–128 KB, and another each time a request does not fit— and carves every string, table and coroutine out of
  them, with free lists by size class and coalescing. That keeps the fragmentation inside its segments and leaves
  the books of the memory with one row per segment (docs/20). If an app's peak is too close to the ceiling, the
  ceiling is lowered and one sees where it crashes.

`sys.heap()` gives `{free, used, limit, peak, extra_total, extra_free}` and, since 0.200.68, also **the half of the board that is not
a heap**: `extra_chip` (the size of the PSRAM chip), `himem_total`/`himem_free` (the bank behind the switch) and
`himem_window` (the pages the switch needs, which are a hole), plus `stack_bytes`/`stack_free`/`stack_tasks` (the stacks
of the tasks). It is what the Stats RAM map reads (see below).

## The RAM map of the page's map (0.200.68)

**The owner**: *"I want that bar to show the ram map as well as possible, with holes and all the memory together... If some
device has ram that the other does not (himem or fram for example) it is added to the total of the map of each device."*

The Stats column was a proportion bar over the internal heap and that was it. Now it is a **map**: the column is all the memory
of that board and each pixel is worth the same bytes in the whole drawing, that is, the column of one board and that of another can be
read side by side. The bands, from bottom to top, are **one for each memory that the board has**:

| Band | Where it comes from | What it means |
|---|---|---|
| the house RAM | `ram_total`, `ram_used`, `ram_booked` | the 8-bit internal heap, what the drivers and the filesystem ask for |
| the stacks | `stack_bytes` | inside what is taken: what the tasks cost (control block included) |
| the mapped PSRAM | `extra_total`, `extra_free`, `extra_booked` | what the CPU can address, with the **switch window** marked as a hole |
| the bank behind | `himem_total`, `himem_free` | the four megabytes of the Paper that the CPU only sees through a window |

The tones are: **black** what a book has written, **dark** the stacks, **grey** what is taken and nobody has written, **paper** what
can still be given, and **hatched** the switch's hole. A **line** marks where one memory ends and the next begins: without
it, paper touching paper is a column that does not say that the PSRAM ends halfway through the drawing.

**Why the map of one board does not look like another's**: the Paper has eight megabytes of PSRAM with **four mapped** and four
behind the switch, and the T5S3 Pro has eight and maps them all. The two maps add up to eight megabytes, but the Paper's has three
bands and the T5S3's two, and what the Paper has as a hole (the window) the T5S3 has as memory. It is exactly what the owner asked
for: what one board has and the other does not **is added to the total of its map** and is not counted anywhere else (docs/45, docs/50).
## The extra memory: the PSRAM, and transparent for the app (31/10)

The Paper carries **8 MB of PSRAM** and the other boards none, and what the system does is what
anyone would do: **big blocks go there and small ones stay in the chip's RAM**.

- **Who decides where a block lives is the interpreter and not the app**: `pal::extra_memory()`, and since 0.192.94 **the Lua interpreter
  goes entirely to the extra memory** (`allocate_in_the_extra`: every block, however small, or none). Until 0.192.93 there was a size
  —`kExtraThreshold`, 4 096 B— and below it the blocks went to the internal RAM, which is faster and where a thousand small objects fragment a thousand
  times less; the policy was changed because the chip's RAM is what the drivers and the filesystem argue over, and a
  Lua machine is what asks the most of this system (docs/20). **The price, said**: the PSRAM is slower. An app knows nothing of all
  this: it asks for memory and that is it.
- **And the chip's RAM has a floor since 0.151.19** (`pal::kHomeReserveBytes`, **64 KB**, and the rule
  `pal::take_from_the_extra()` in `lib/pal/include/pal/pal.h`, since 0.151.20): a small block goes there
  **only while what remains of it after giving it stays above the floor**, and if not, it goes to the
  PSRAM. **The rule is the PAL's and not the chip's** because the emulator has to obey it all the same: `pal_host` sent every
  small block to the house it was asked for and a test could pass on the emulator where the board failed. The 4 KB threshold alone was not
  enough: the reader's Lua machine asks for some **120 KB** in small tables and strings, takes them all
  from the chip's RAM, and the system is left without the block that the `FILE` of a file and the
  card's DMA buffers need. Measured on the board: `mem` said **125 464 B free (the biggest piece
  110 580 B)** with the prompt, and after starting an app `fopen` answered `ENOMEM` with 1,7 MB of
  PSRAM free, `ls /littlefs` listed nothing and a read of the card failed with a CRC error
  (`sdmmc_read_blocks failed (257)`) until the board was restarted. With the floor, the reader opens both
  books and saves the position again. **The free bytes with an app alive are not measured** (the
  prompt does not answer while an app has the console): the 64 KB number is reasoned and is a constant.
- **The free bytes of this floor are read every 256 requests and not on each one**: walking through
  the heap for each of the thousands of blocks a Lua machine asks for would cost more than the block, and a
  floor that is read two hundred and fifty-six requests late is still a floor.
- **If the preferred house is full, the other is tried before saying no**. A block can live in
  either of the two, and a full PSRAM is not an app error.
- **The ceiling of an app on the Paper is the mapped PSRAM** (`heap_limit_kb` = 4 096 KB), because what
  the system has to protect is its own RAM, not the memory the app has to spare. On the ATOMs the
  ceiling continues to be the default one (**65 536 B**), which is what there is.
- **8 MB of chip, 4 MB for real.** The M5Paper carries 8 MB of PSRAM and the **ESP32 can only map
  4**. It is not a decision of the system: it is the way the chip addresses external memory. The
  ESP-IDF documentation says it with these words —"only the first 4 MiB can be used as such"
  and "the length of this region is the same as the SPI RAM size, up to the limit of 4 MB"— and, for the
  rest, the `himem` is needed: **32 KB banks** that are mapped when wanted and that leave the pointers
  useless when the emulator is switched. A Lua table that lived there would break when mapping the next emulator,
  and therefore **it cannot be made transparent**: what is transparent is what the CPU can
  address, and that reaches nowhere (docs/90).
- **And the `himem` is already visible and already tested** (0.190.173, the owner: *"Let's enable the himem"*, with
  the IDF's `system/himem` example in front). It did not need turning on: `CONFIG_SPIRAM_BANKSWITCH_ENABLE`
  is `default y` in the IDF's Kconfig and had been in `sdkconfig.h` since the first IDF build of the Paper
  and of the Koala; what was missing was saying it and being able to check it. `IPlatform::extra_memory()` now carries
  **`himem_bytes`**, **`himem_free_bytes`** and **`himem_window_bytes`**, `mem` writes the himem line
  below the PSRAM's, and **`mem himem` writes and re-reads 32 KB at the very top** and answers `yes` or `no`,
  which is the same question the IDF's example asks. It is still **not a heap**: what the
  command demonstrates is that the hardware is there and that it holds what is written to it, not that an app can
  keep a table there (docs/50).
- **Measured on the board on 21/11 (0.190.173, the Paper with the apps and the card)**:
  **`extra memory 2940 of 4096 KB usable, of 8192 KB on the chip (psram)`** and, below it,
  **`himem 4352 of 4352 KB free, 256 KB of window (bank switching)`**. And the two numbers do not add up to the
  chip's: **4 096 + 4 352 = 8 448 against 8 192**, that is, **the 256 KB of the window are counted
  twice**. The IDF starts the himem at `4 MB − window` —"the reserved banks can't have an unity
  mapping to be used by malloc anymore; we treat them as himem instead"— and discounts the window from the
  heap region in `esp_psram.c`, **but this build's heap says it has 4 096**: the strong symbol
  `esp_himem_reserved_area_size` is there in the binary and the PSRAM calls it (checked with `objdump` on the
  `firmware.elf`, not by reading the source code). With the data in hand, **what this system says and uses
  is what is left after the window**: `mem` writes **`4096 of 4096 KB free`** and the test starts
  at block 8 —`esp_himem_alloc` numbers from the beginning of the himem, and the first eight blocks are the ones of
  the window— so as never to write inside what the heap believes is its own. If some day the heap goes down to 3 840 KB
  on its own, this line can return to the IDF's; what is lost now is 256 KB that could not be
  used without risk anyway.
- **And what lives there are the session caches** (0.190.174, the owner: *"use himem for the sessions"*). A session block
  of **32 KB or more** —the launcher's `apps` is exactly 32 KB— is no longer a pointer: `Block` has `bytes` or `banked`, and
  `store_read`/`store_write`/`store_zero`/`store_hash` are the only doors to its bytes, so the piece of the block that is
  being read is mapped in the window, copied and unmapped (32 KB at a time, with the region's own window of one block). The
  API of the app does not change, because it was already by offset: `block:read(at, n)` and `block:write(at, text)` are the
  same calls, and `cv:capture`/`cv:blit` —which do need a pointer— bring the piece to the extra memory, use it and give it
  back. The park to the disk also goes in pieces (`write_block`/`restore_block`, a 4 KB chunk at a time, compressed with LZ4
  since 1.2.16), so a two-megabyte cache never needs two megabytes of the board's own RAM. What changes is what the PSRAM keeps for: **the faces, the fonts and the
  pictures**, which is what it was put there for (docs/30, docs/50).
  **One region at a time**, because the chip has one window and not two: the second big block asked for stays in the PSRAM (**it does
  not** fail, and the page does not notice), and the first one to leave it gives it back. And blocks under 32 KB are still pointers, which
  is what makes a small cache pay no mapping.
- **And the chip's size is the chip's again** (0.190.173): since the migration to IDF (0.190.166) the
  question was asked of the heap, and `mem` said `of 4096 KB on the chip` where the data sheet, this document
  and docs/95 say **8 192**. It is `esp_psram_get_size()` (`esp_psram.h`) and the heap still answers
  what is addressed.
- **The system says the three numbers and not one alone** (31/10), because the first thing seen on the
  board was a contradiction: `mem` said `extra memory 4067 of 8192 KB free`, which is a pool
  of 4 MB counted against a chip of 8. `IPlatform::extra_memory()` now returns
  `{chip_bytes, total_bytes, free_bytes}` —what the data sheet says, what the CPU addresses and what
  is left of it— and `mem` writes it all: **`extra memory  4067 of 4095 KB usable, of 8192 KB on the chip
  (psram)`**. On the ATOM the chip is zero and the line says `none on this board`, which is the truth of the
  hardware and not an error.
- **Measured on the board with 0.7.1 (31/10)**, with the prompt alone: `free heap 162 728 B`, `min free
  heap 156 648 B` and **`extra memory 4067 of 4095 KB free (psram)`**. The 4 095 and not 4 096 are the
  accounting of the allocator itself (`heap_caps_get_total_size` discounts what the region eats),
  and the app's ceiling continues to be **4 096 KB**: an app that asks for the whole 4 MB will die at
  4 095 with a Lua memory error, which is what has to happen and not a rounded number.
- **The free space is what the board says**, not the PC: `IPlatform::extra_memory()` comes from
  `esp_spiram_get_size()` (the chip), `heap_caps_get_total_size` and `heap_caps_get_free_size` with
  `MALLOC_CAP_SPIRAM` (what can be used), and on the console `mem` shows it with the three
  numbers. **And since 0.58.0 the emulator counts them for real** (`pal::set_memory_bytes`,
  `pal::memory_left`): the chip's two houses have their book —**338 864 B** of internal RAM on the
  ATOMs, **162 728 B** on the Paper, and **4 095 KB** of PSRAM on the Paper— and every block that the system or
  an app asks for carries **16 B of header** (the house and the size) that are discounted too, as the
  board's `malloc` does. A block that does not fit in the house it wants tries the other, and one that does not fit in either
  **is refused**: it is what makes an app that is too big die on the emulator before dying on the board
  (docs/85). What cannot be there is the wear of the blocks or real fragmentation.
- **Measured on the emulator with the ceilings set (3/11)** —the proof that the refusal is the board's and not the
  PC's—: a table of **400 000 integers** (~6,4 MB) on the Paper, with the app's ceiling already at the maximum
  of its 4 MB (`--mem-cap 8192` is refused: "this board has 4096 KB of memory and no more"), dies
  with **`lua: not enough memory`** and the PSRAM returns exact (`extra free 4189168 B` before and after,
  `lua peak 2125981 of 4194304 B`); and **60 000 integers** (~1 MB) on the ATOM, with the ceiling at the maximum
  of its 320 KB, die the same with the peak at **290 956 B** and `free heap` returns to **338 864 B**. And
  the same table of 60 000 integers, when it fits, still fits on the Paper and shows the exact book:
  **4 189 168 → 3 140 576 → 4 189 168 B** of free PSRAM.
- **The heap is a heap and not a counter** (3/11, 0.60.0): each house is **a region of bytes cut into
  pieces** of 16 B of header, with the list of the free ones, first fit, splitting what is left
  when it is worth it (48 B) and **merging with the free neighbour before and the one after** on freeing. That is why the
  **total free is not what one page can take**: `mem` says the **biggest block**
  (`largest block`, the board's `heap_caps_get_largest_free_block`) and a request that does not fit is
  refused with the free space to spare. Measured: 16 blocks of 4 080 B in a house of 64 KB leave **eight holes
  of 4 096 B** and a request of **6 000 B is refused** with 32 KB free; and 64 blocks of sizes that do not
  match, released half and half, return the house to the exact **131 072 B**. Time is paid too:
  **100 ns per node** of the list that is walked (up to sixteen, which is what the chip's search costs) and
  **20 MB/s** for each block that changes house and is copied.
- **Measured on the board on 31/10**, with the prompt alone: `free heap 162 728 B` and `min free heap
  156 648 B` of internal RAM (less than on the ATOM, which has 338 864: the Paper pays the card, the I2C,
  the clock and the three keys).
- **Measured on the emulator on 31/10**: the same app (a table of 60 000 integers, ~1 MB) **does not fit on
  the ATOM** (ceiling of 64 KB) and **does fit on the Paper** (ceiling of 4 MB), and the app only says
  `sys.heap()` to show `limit 4194304  extra 4194304`. It is the proof that memory is
  transparent: the same code, the same call, and what changes is the board.
- **The view's canvas is a real block, and the number is the accounting's**: the start-up line
  says today `ui: view 540x892 at 0,48, 240840 bytes of canvas`, which is **540 × 892 / 2**
  —four bits per pixel— in **a single block** of the PSRAM (since 0.190.287; before it said `540x912` and
  246 240 B, and on 1/11, with the bar of 28 rows, `540x932 at 0,28, 251640 bytes`). **The ceiling of eight canvases is no longer there** (0.174.5): while it was, eight
  full-page canvases would have been **1 969 920 B** (1 924 KiB) of the 4 096 an app has —**almost
  half**—, and that is why **each widget is its own size** and a widget **without a view does not spend a single byte**, which
  continues to be what rules now that the number is not there: what is asked for is what is reserved and what does not fit
  says so (docs/90, M9).
- **What is not measured yet**: how many real blocks go to the PSRAM in a real app and how many to
  the internal one (`sys.heap().used` and the peak come out of it, but the split is not saved anywhere). It is measured
  when there is an app that needs it, with `docs/95` beside it.

## The session memory: the first thing given when memory is short (0.179.0)

**One block per (app, key) that the kernel keeps and the app finds again**: `sys.session('apps', 32768)` is a cache that the
launcher builds once and finds at every start of the app —which on a board with three keys is every time an
app ends— until the board is switched off or restarted. The keys are **the app's**: the kernel knows who is running (`luabind::app_id`)
and the block is a pair (app, key), that is, `"apps"` is not the same block for two apps. Each name is **sixteen
bytes** and the block is asked from the extra memory with `pal::extra_memory().allocate(bytes, true)` and is counted in the
app's budget like any other.

**And the number of blocks has no ceiling** (0.189.36, the owner: *"the number... we had already talked that I don't want artificial limits. The
apps have to be able to make all the sessions they want. until the ram or the disk blows up!"*): until 0.189.35 it was **a
table of eight rows** (`session::kMaxBlocks`) and an app that asked for a ninth received `nullptr` with the board empty —a gallery
of seventeen faces stopped at the eighth and the log said `and the table of 8 is full`, which is a ceiling that has nothing to
do with memory—. Now a block is **a node of a list**: **forty-eight bytes in the board's RAM** (the pointer, the
two names of sixteen bytes, the pointer to the bytes and the size) that is made when the app asks for the block and is returned when the block is returned.
The ceiling is whatever the allocator answers and that is it: forty-eight bytes are what a row of the old table cost, that is,
**a hundred sessions cost what one face of a font costs** (4 800 B of nodes and the bytes of each cache in the extra
memory). When there is no room the log says so once —`there is no room for the row of a session`, or `there is no room`
for the bytes— and the app continues **without a cache**, which is not its error. The board's RAM **drops 344 B** (124 572 →
124 228 B) because the table of eight rows was static and the nodes do not exist until they serve.

**And it is the first thing given when a request fails**, which is the part that makes this memory cheap to have.
**When it is decided that memory is short is a question for the owner** (0.179.6): *"It should only be done if an allocation of
memory of an app or system fails. (it is deleted and retried transparently for the app)"*. And it is exactly like that: the PAL has a
relief pointer (`pal::set_memory_relief`) that the kernel fills with `session::release_all`, and **every allocator calls it from
the place where the request has already said no to all the memories and nowhere else** —never for a threshold of free bytes and never before
trying—, and right after **it makes the same request again**, that is, the app that made it never gets to know that the price
was a cache (the PC's and the chip's, with the `resize` included). A block that has never been given does not reach the relief,
and one that has been given leaves its generation behind, so the app's object that had it answers
`the session memory was given back` instead of writing to free memory (docs/30, docs/90).

**And the price is paid by an app even if the request is another's** (0.179.8, and this is what was seen on the screen): the
cache can be the launcher's own while it asks for another thing —`[W][MEMORY] the memory is short: 1 block(s), 32 768 B
given back for an ask of 95 296 B`— and then the app that had it **has to find out**. The transparency is of the request and
not of the block: `sys.session` returns an object that answers **`alive()`**, and the rest of the calls of a block that has gone
raise instead of reading free memory. An app that asks before using it and asks for another one when the answer is
`false` does not lose the page; one that does not do it draws the error at every draw, which is exactly what happened with the
launcher until 0.179.6 (`present: … [string "/apps/home_eink/home_eink.lua"]:248: the session memory was given back`,
four times, and a page of letters without icons). The launcher does it like that, and the next turn asks for the block
again outside any drawing: with the usual steps (32 768 → 24 576 → 16 384 → 8 192 → 1 544), that is, from a board
that is still short a block of the names comes out, or none, and the page is still a page (docs/30).

**And the block that the request is moving is not touched** (0.179.6). The relief receives two things: **the block** of whoever the request is
—`nullptr` if it is a new reserve, the block if it is a `resize`— and **how many bytes it wanted**. A `resize` that fails gives the
block to the allocator so it can move it, and giving it to the relief beforehand would be leaving the allocator moving a block that is no longer there; the
relief leaves it alone and says so: `[I][MEMORY] home_eink keeps 'apps': 32 768 B, it is the block that asked`. The rest of the
blocks do go there, and the yellow line says what for:
`[W][MEMORY] the memory is short: 1 block(s), 32 768 B given back for an ask of 1 024 B`.

**And every block that comes and goes says so in the log** (0.179.3), because a memory that the system can run out of without warning is a
memory that makes a page disappear and nobody knows why: `[I][MEMORY] <app> asks for '<key>': N B, made` when it is made,
`… and it has them` when it is found, `… grown from M` when it grows, `[I][MEMORY] <app> gives back '<key>': N B` when it is the app
that gives it (`block:release()`), and when it is the system —the allocator's relief— **one line per block** with the reason
`the memory is short` and **a yellow one with the total and the request that made it go there**: `[W][MEMORY] the memory is short:
2 block(s), 1 081 344 B given back for an ask of 1 024 B` (0.179.6).
A request that does not fit is also said, with `[W]`: `there is no room`, or `there is no room for the row of a session` when
what does not fit is the forty-eight-byte node (0.189.36). **There is no longer a second way of saying no**: the table of
eight rows left with 0.189.36 and with it the `and the table of 8 is full`, which was a ceiling that had nothing to do
with memory (docs/30).

**What is kept there and at what price, measured on the emulator**: the launcher leaves the manifests there (title, icon path and
**the version number** since 0.189.22) and
**the icons already decoded** (72 × 72 at four bits are 2 592 B each, ten apps are 25 920 B and the whole block
32 768), and the second page **does not read a single file**: the log says `home: cache warm, 11 apps, 10 pictures` and there is no
`home: app` because the manifest queue is empty, and the screen dump of the warm page is **identical** to the one of the
cold page (1 377 pixels of difference, all inside the system bar, which is the clock). `mem` says how many blocks there
are and how many bytes: `session memory  32 KB in 1 block(s)`.

**And the version number goes to the same record** (0.189.22): what the block keeps of an app is
`id<TAB>title<TAB>icon<TAB>slot<TAB>picture<TAB>version`, with the manifest's version at the end, which is what lets
the page know that the cell it has in the block is from an app of before. A record of the old shape must not be read halfway, and
that is why the block's mark goes up (`HEC2` in 0.189.22 and `HEC3` in 0.190.279): the first start after a change of
format is a cold cache and that is it (docs/30, docs/40).

**And the list no longer has a window or any ceiling** (0.190.279, the owner: *"home: too many apps for the cache of the session — I don't
understand. It is supposed that there are no limits…"*): the block was `[8 B of header][1 528 B of records][the rest, images]`, and with
thirty-two apps the text made 1 659 and the launcher **wrote nothing** —every start read the manifests again and
decoded all the icons—. Now it is `[8 B][images at fixed places][records at the end]`, the header says how many bytes the
records make and the budget is the block: with thirty-two apps the list makes **808 B** (it was 1 659, and 802 of those there were
the absolute path of the icon, which thirty-one of the thirty-two apps say the same) and the block of 32 768 has 31 200 to spare for
the images. If some day it does not fit, `sys.session` lets the block grow and, if the board cannot give it, the whole
lines that fit are written instead of writing none (docs/30, docs/75).

**And the notice of the list of apps costs eight bytes of DRAM, counted** (0.189.23): the first attempt kept the name of the app
that had changed and the verb in a `struct` of 56 B, and the board's link said what the budget does not forgive —
`region 'dram0_0_seg' overflowed by 40 bytes`—. What stayed there is a `uint32_t` with the list's number and a
`uint8_t` with the verb (nobody, on the other side, needs the name: the page asks for the whole list again), and the name is
said by the log at the moment of the change. Measured: the DRAM of the target goes from **124 548 B to 124 556 B** and the flash from
2 414 569 B to 2 415 297 B (docs/30, docs/40).

**And the same launcher has a second block there, much cheaper** (0.189.13): with `cfg sort on` the page is drawn from the
most used to the least, and the count is **a key of its own** (`sys.session('usage', …)`) of **one line per app**,
`id<TAB>count` —a score of apps are less than 400 B—, which goes down from 1 024 to 512 or 256 B if the system does not have that
many, and if the whole one does not fit **the most used are kept** and the log says how many are left out. It is the block that the
allocator's relief can take without the page losing anything it cannot count again: an app that does not have the
block is drawn in the order of the door, which is what it did before the setting.

**And the prompt reads it without being its owner** (0.189.14): `apps` asks for the block's bytes with `session::copy` —the
memory if it is there, the file if not— and what it receives is **a copy** and not a pointer, because the relief can give it in that
same turn; what it reads are 1 024 B and a table of twenty-four rows on the stack (id of forty bytes and the number),
which is the size the block can have with the longest ids (docs/30, docs/40).

**And the font gallery keeps one sample per face** (0.189.26, and the size of 0.189.30 and 0.189.32): the title of a
`fonts` row is the font's name drawn with its own font, and what is kept is **the drawing and not the font** —a
face occupies one of the three
face slots of the system, and a shelf of nine does not fit in them—. Each block is **128 B of header and 16 384 B of pixels**
(16 512 B, always asked in the same size because the size of a sample is only known after drawing it): the title went
up to six steps in 0.189.32 and a sample of a 480 x 66 name is 31 680 pixels, that is 15 840 B, and with the 8 192 B of
0.189.30 a quarter of the samples would never have been kept. A sample that does not fit **is not kept** and the row is
drawn all the same: the cache is a saving and not a condition of the page. **And the image kept there has to be one the
canvas can have**: the width is kept **even**, because `ui.canvas` trims an odd width and `cv:blit` reads the
rows with the width it is told —a 315 asked for and a 314 of canvas are rows of 157 bytes read as 158, that is a
sample that comes back skewed two pixels per row— (0.189.49, docs/30). The ceiling is **the board's memory and not a
number** (0.189.36): the table of eight blocks that left a gallery of more than **seven** faces without a block is no longer there, that is,
a shelf of seventeen takes seventeen samples if the PSRAM has them, and **seventeen samples are 280 704 B of PSRAM and the
same 280 704 B of disk** when they are saved (docs/30).

**AND THE BLOCK OF A ROW THAT IS NOT SEEN IS RETURNED** (0.189.35, the owner: *"[W][MEMORY] fonts asks for 's12201f79': 16512 B, and the
table of 8 is full <- have you put a limit on the number of sessions? And the size? is it limited too?"*): the first answer was
that the limit was the kernel table's (eight blocks) and the size the app's (16 512 B always asked in the same size);
the second, the one that came with **0.189.36**, is that the table is not there and that the ceiling is memory. What the app can
choose is **which block stays**, and now it chooses: when `sys.session` says no, the gallery **returns the block of a row
that is not on the page** (`sys.session_destroy` of its key) and **asks again** once. Nothing is lost that a
person can see: the block is the **copy that survives the app** and the drawing is already on the screen, on the canvas of its row —what
is lost is that the next start draws it again with the face, which is what saving cost—.
The log says `fonts: the block of <name> is given back for this page` and, if the second request also fails, the row is
drawn and the kernel's notice remains as a witness (docs/30).

**And only the samples of the page are asked for** (0.189.30, the owner: *"Load only the fonts you need for this page from the sessions. If the
user turns the page you will load those. Do not load them all at once"*): the rows of a shelf page are made empty and the title
—the copy of the block or the face that opens and draws it— is made **when the row is on the screen**. A shelf of
nine faces no longer opens nine faces to show three: what a page turn costs is what its rows cost and that is it.

### Saving them before shutting down, and the order when memory is short (0.189.11)

**A block that was in the PSRAM when the board went off was lost**: the disk only received what was written when closing an app
or when the allocator's relief took it, and a `poweroff` or a `reboot` with a warm cache threw it away. Now there are
three doors and all three say the same, block by block:

| When | Who calls it | What the log says |
|---|---|---|
| `poweroff` | `shell::power_off` | `lua parks 'one': 1024 B to /session/lua/one in 13 ms, 120 B on the disk, 904 B saved (88%) (the board is going off)` |
| `reboot` | `shell::reboot` | `… (the board is restarting)` |
| `logout` of a virtual terminal | `shell::close_console_session` | `… (the session of the console was closed)` |

And the summary behind, which is the line a person looks for:
`sessions parked (the board is going off): 2 written, 0 already there, 3072 B in 2 block(s), at /session`. **The blocks are not
returned**: the run can still read them and what leaves is the board, not the table.
### A block that has not changed is not written again (0.189.53)

**A park is asked for by four paths** —the app has ended (every close!), the board is going away, memory runs short and
an app gives the block back— and until 0.189.52 **all four wrote the file whether a byte had moved or not**. A
launcher that saves the form at every movement of the dial and closes without anyone having touched anything wrote the same kilobyte
at every app that ended, and its `apps` of thirty-two kilobytes as well. The owner said it like this: *"If it is the same block, there
is no need to write it, we will only wear out the flash sooner"*.

**The question is answered by the content and not by a signal**: each block carries a **32-bit FNV-1a fingerprint** of the bytes
the disk has of it (`seen`), put in when the block is born —the one that has been restored, or the zeros when there was no file— and after
every write. A park that finds the same fingerprint **and the file with the block's plain size and compressed** (`stat` and
the header of 1.2.16) writes nothing:

```
[I][MEMORY] home_eink does not park 'apps': the 32768 B on the disk are the ones it has (the app has ended)
[I][MEMORY] home_eink ended: 0 session block(s) written to /session, 3 already there
```

- **Why a fingerprint and not a "someone has written" signal**: all the apps of this system save the form with a
  `clear()` and a `write()` (docs/30), that is, a signal would say "written" every time the page is the same as the one on the
  disk. The number is what the bytes are.
- **Why also the `stat`**: a file deleted with `sessions destroy`, or a card that has changed, cannot be confused
  with a park that has been done. A `stat` costs much less than a program page (0,7 ms) and what it buys is that "it is already there"
  is true.
- **How much it costs to look**: a kilobyte is some microseconds and the launcher's thirty-two kilobytes less than a millisecond,
  against the **11,2 ms** of a program page and the **45 000** of the sector that is erased (docs/95). Measured on the emulator:
  the second close of an app says `0 session block(s) written, 1 already there`.
- **What a fingerprint collision would cost**: a park that is not done on some bytes that are not the block's —one in
  four billion—, that is, a cache or a page that stays as it was half a step back, and the next park
  fixes it. What can never happen is losing a change because of having written too much, which is what happened before.

And the two numbers go separate on the line (`Parked{written, unchanged}`) because **"I have written nothing" and "there was nothing to
write" read differently in a log**, and a `0 of 3` would read as a failure.

### The session files are compressed with LZ4 (1.2.16)

The owner: *«the session memory blocks must be compressed when saved to disk and decompressed when the data is claimed, use
LZ4 for the compression. Put the disk saving in the log»*. The card, and above all the flash, is where the caches of the apps
live, and a page's `state` or the launcher's `apps` is text that repeats itself: it takes a fraction of its bytes there.

- **The file**: a header of twelve bytes —the magic **`LZ4S`**, the plain size of the block and the chunk of 4096— and, for each
  chunk, a two-byte length whose high bit says the bytes went plain (when LZ4 does not make them smaller) and the bytes
  themselves. `lib/lz4` has the compressor since 1.2.16 (`lz4::compress`, greedy with a table of 512 positions the caller
  lends, so the library keeps no static bytes and allocates nothing) next to the decompressor that the packs already used.
- **The buffers**: the compressor and the unpacker borrow one block of ten kilobytes with **`try_allocate`**, without the
  relief of the allocator, because a session that is being written or restored must not give another block back in the middle.
  A board with no room for it writes the file plain, exactly as before, and reads it the same.
- **The log says the saving**: `[I][MEMORY] home_eink parks 'apps': 32768 B to /session/home_eink/apps in 106 ms, 5120 B on
  the disk, 27648 B saved (84%) (the app has ended)`. A file that does not lose bytes says `0 B saved`, and a park that does
  not need writing says it as it always did.
- **A file of the versions before is still a session**: no header means the bytes are the block. The first park whose bytes
  have moved (or that finds an old file) writes it compressed. `disk_shape` is the one door that tells the three apart:
  whether the file is there, whether it is compressed, the plain size its header says and the bytes it takes.
- **The books of the memory**: the scratch block appears and goes in `mem blocks` with the `session` owner; it lasts one
  write or one restore.

**And the relief has two steps**, which is what the owner asked for: the caches of the apps that are **not** on the screen first, and the
one of the app that is there only if the first pass does not cover the request. Measured: with a block of 1 024 B of the app in front and
2 560 B of two caches of another app, a request of **512 B** is held **only** by the other app's, and the app in
front pays nothing; one of **8 192 B** does not fit and then the one in front does go to the disk, which will find it again when it
asks for it (`restored … from the disk`). The block that the request is moving is never touched (0.179.6) and the yellow line says the
two passes: `the memory is short: 2 block(s) of other apps (2560 B) and 0 of the app in front (0 B) given back for an
ask of 512 B`.

The PAL gives **a single function pointer** (`void (*)(void*, size_t)`), so the kernel cannot pass it the id of the app that
is on the screen: it installs an intermediate step —`relieve_memory` in `kernel.cpp`— that reads `luabind::app_id()` and calls
`session::relieve(current, keep, asked)`. `session::release_all` remains as the door of always —"there is no app to
protect, they all go"—, which is what the tests use and the case of a request that fails without an app.

**`sessions` also shows what is only a file**: after a restart, with no app that has asked for anything, the row
says `disk only   /session/lua/probe` with the key and the bytes, which is the cache that will come back the next time the app
starts. And **`sessions destroy [<id> [<key>]]`** erases from memory **and from the disk** —an empty memory with the file in place is
a destroy that comes back on the next start—; the three forms are the three questions: **`sessions destroy`** (everything),
**`sessions destroy <id>`** (everything of one app) and **`sessions destroy <id> <key>`** (one alone, and the others of the same
app stay); measured: `sessions destroy lua: 1 block(s) and 1 file(s), 4096 B` and `sessions destroy (every app): 0
block(s) and 2 file(s), 0 B`. **The same from inside an app**: `sys.session_destroy(key)` makes the pair with the id that
the kernel puts, with the same pair of halves —the memory block and the file of `/session/<id>/<key>`, and the folder if it
has been left empty— (docs/30).

### Writing is not having written: the count, the flush and the settle (0.189.18)

**A `poweroff` that said `2 of 2 block(s), 33792 B` in 119 ms and cut the current right after** left the owner with a
reasonable doubt —*"Will it have given time to write it all to the SD?? everything went off very fast"*—, and the doubt is correct: that
`write_block` returns means the system has written, not that the medium has the bytes. The board's shutdown now has **five
steps and they all come out in the log**:

| Step | What it does | The line |
|---|---|---|
| 0 | **the app that is on the screen closes with its farewells** (`on_pause`, `on_save`, `on_close`) and its caches go to the disk | `app closed` |
| 1 | the picture of the moment and **the console flushed** (`console->flush()`), which is the serial port's buffer | `[I][SPLASH] /res/splash/poweroff.png, …` |
| 2 | the ink is waited for (`splash::wait`), so that what a person reads and the screen say the same | — |
| 3 | **`session::park_all`**, one file per block | `home_eink parks 'apps': 32768 B to /session/home_eink/apps in 106 ms, 5120 B on the disk, 27648 B saved (84%)` |
| 4 | **`session::check_parked`**, which is what answers the question: a `stat` is made of each file and **the plain size of its header is compared with the block's** | `2 of 2 session file(s) are on the disk` (and with `[W]` if not) |
| 5 | **`power::settle_before_leaving`**: console, **each volume once** even if five doors point at it (`/apps`, `/cfg`, `/fonts`, `/session`, `/nvs`), the key store, and **the settle** | `…: the console, 2 of 2 volume(s) and the store are written` and `a margin of 2000 ms before the current goes (a card finishes writing after the last sector)` |

- **The settle is what no call can do for the card**: a card's controller copies its own buffer to the flash memory a few
  milliseconds after the last sector has arrived, and cutting the current in the middle of that is how a folder is lost. They
  are **2 000 ms** (`power::kLeavingMs`) and they can be changed from one place (`power::set_leaving_ms`), which is what a
  test does not to wait for them.
- **The `flush()` of a volume says the truth of each backend and not a decorative call**: on the emulator the disk is a folder
  of the PC and a real `sync()` is made; **on the ESP32 there is no `sync()` that can be linked** (declared in `unistd.h` and
  with no implementation —the linker said so on 14/11—) and the backend answers that it has nothing half done, which is true: each
  file is opened, written and closed inside the same call, and littlefs and FatFs write on close.
- **`can_power_off()`** (new in the HAL): the shutdown asks **before** whether the board has the current in its hand, because a board
  powered by the cable must not wait two seconds to feel that it cannot be switched off. The Paper says yes, the emulator says
  what the model says, and the ATOM no.
- **The restart goes through the same path**: `reboot` also checks the files, washes the volumes and settles, because a restart
  cuts the buses of the volumes just like a shutdown. **And step 0 is there too since 0.189.54**: neither the shutdown nor the
  restart closed the app, that is, a shutdown with a page open skipped its `on_close` —the hour of `tz`
  is written there, and a page's form too— while sleep with the keys did close it (0.189.25). Now the three
  shutdowns do the same: farewells, picture, files, settle and current.

**And what is synchronous, layer by layer** (the owner's question: *"does poweroff respect the necessary times… is all this
synchronous?"*). Yes, and each thing is for a reason that can be said:

| Layer | Is it synchronous? | Why |
|---|---|---|
| **littlefs** (`/apps`, `/cfg`, `/session` of the flash) | **yes** | Each file is opened, written and closed inside the call that writes it, and littlefs writes the block and its metadata on `lfs_file_close` — the call does not answer until the flash has it (`lib/hal_esp32/src/storage.cpp`, docs/70) |
| **The card** (FatFs) | **yes, and with an asterisk** | `fclose` writes the data and the FAT entry and waits for its sectors; the asterisk is the **card's own controller**, which may still be programming its internal flash for a few milliseconds after the last sector — that is the 2 000 ms margin, which no call of the filesystem can replace (there is no `sync()` in this IDF to link against, measured on the board, docs/70) |
| **The FRAM** (`/fram`, I2C) | **yes** | Each write is one blocking `i2c_master_write_to_device` — the STOP is on the wire when it answers — and an FM24C02 is FRAM: the byte is stored by the end of the transaction, with no write cycle to wait for (`lib/hal_esp32/src/fm24c02.cpp`, docs/50) |
| **The key store** (NVS) | **yes** | `Preferences::putBytes` commits the namespace inside the call, and `settle_before_leaving` asks `commit()` on the store as the belt to that (docs/70) |
| **The screen** (the picture of the moment) | **yes, with `splash::wait`** | A present is a queue: the ink is waited on before anything else happens, so what a person reads and what the panel has are the same thing (docs/50) |
| **The serial port** | **yes, with `console->flush()`** | A UART keeps bytes in flight after a write returns, so the line is emptied twice: before the picture and in `settle_before_leaving` (docs/50) |

## The canvas table: born small and grows (0.193.0)

**The canvas table is not a code constant: it is memory asked from the big house** (0.102.0). In `lib/kernel/src/ui.cpp`,
`kFirstSlots` are **256 slots**, and `sizeof(Canvas)` is **184 B** today —80 of the damage list (`Damage[8]`), 48 of the three
rectangles (`redraw`, `clip`, `caret`), 36 of the real fields and 20 of padding—, that is, the table is born with **47 104 B**. The log
says it once: `[I][UI] the table of canvases: 256 slots of 184 bytes`.

**What there was before and why it was changed** (the owner: *"ControlsUI ? I don't want a limit, let everything be dynamic"*): until 0.192.99 the
table was `kSlotTableBytes = 512 KB` **asked all at once at the first draw and never returned** —2 849 slots—, and the biggest page
ever measured, the home, makes **256**. Half a megabyte for 1 in every 11 slots; on the board, with 2.3 MB of PSRAM in use, the table was
almost a quarter of everything that was asked for.

**How it grows**: `create()` looks for a free slot (`a_free_slot()`); if there is none, `make_room()` doubles the table with `resize_in_the_extra`
and looks again. **It never leaves the big house** —a six-megabyte table in the chip's RAM would be the chip's whole heap— and **if the
`resize` cannot, the block from before is not touched** and the widget being asked for is left unmade, which is what already happened with the full
table. While drawing it does not grow: `g_painting` is the flag that says someone has a `Canvas&` in hand and the table cannot move
under them.

**How it goes down again**: when `attach()` has given back everything that is not the view —the app that leaves—, `shrink_the_table()` leaves it
as it was born. That way a page of two thousand widgets does not leave them asked for the one that comes behind.

**And the ceiling**: memory. The only number that remains is the slot's, which is an `int16_t`: **32 767 slots of 184 B are six
megabytes of PSRAM**. A `resize` that does not fit is a refusal and not a loss.

**Measured:**

| What | Number | How |
|---|---|---|
| `sizeof(Canvas)` | **184 B** | `[I][UI] the table of canvases: 256 slots of 184 bytes` on the board and on the emulator |
| The table at birth | **47 104 B** | 256 × 184, and `mem blocks` lists it as `psram` |
| The biggest known page | **256 widgets** (the home) | `[I][UI] the list of stops: 256 of 256 slots, 8192 B` |
| That it grows and comes back | **yes** | `test_ui::test_the_table_of_canvases_grows_and_comes_back_down`, with 257 widgets and a new view behind |
| The view of an app | **240 840 B** | 540 × 892 at four bits per pixel, and it is returned when the app leaves |

## The page that a board without a screen does not compile (0.179.9)

**Half of an ATOM's firmware was code the board cannot run.** The screen, the EPUB reader, the font faces and the
libraries that support them (`epub`, `zip`, `inflate`, `ttf`, `img`) were there because the kernel asked for them
at boot, and what is worse: `ui::boot()` **asked for half a megabyte** of canvas table on a board of 320 KB of RAM
—the loop halved it until it fit, and the log said how many slots had been left—. With a single
`LUNOK_GLASS 0` in `board/identity.h` these five boards do not compile a single line of it (docs/50), and what is left is the
system: console, disk, VFS, network with TLS, alarms, lights, keys, sensors and the interpreter.

**What has disappeared from the binary** (ATOM link map, `pio run -e m5-atom`, 11/11):

| Piece | Before | Now |
|---|---|---|
| `ui.cpp` | 52 482 B | — |
| `font.cpp` | 7 623 B | — |
| `book.cpp` | 8 664 B | — |
| `splash.cpp`, `bar.cpp`, `touch.cpp`, `display.cpp`, `orientation.cpp` | 7 964 B | — |
| `luabind.cpp` the links of the page and of the reader | 107 688 B | **39 813 B** |
| `epub` + `zip` + `inflate` + `ttf` + `img` | 33 666 B | **0 B** |
| `qr` | 4 782 B | **4 750 B** (it stays: a QR is printed in text) |
| `no_glass.cpp` (the short answers) | — | **189 B** |

**And the number that counts, `firmware.bin`** (11/11, the five boards):

| Board | Before | Now | Saving | Free in the 2 621 440 B slot |
|---|---|---|---|---|
| `m5-atom` | 2 302 464 B | **2 105 456 B** | −197 008 B (8,6 %) | from 318 976 to **515 984 B** |
| `m5-atom-matrix` | 2 302 576 B | **2 105 536 B** | −197 040 B | from 318 864 to **515 904 B** |
| `esp32-devkit` | 2 302 464 B | **2 105 456 B** | −197 008 B | from 318 976 to **515 984 B** |
| `ttgo-t-koala` | 2 378 240 B | **2 172 960 B** | −205 280 B | from 243 200 to **448 480 B** |
| `m5stack-paper` | 2 390 128 B | 2 390 336 B | **+208 B: it is the version's text and the two new sentences of the shell, and it has a screen** | 231 104 B |

**And the RAM, which is the gift that had not been counted**: without `ui::boot()` the canvas table is not asked for, that is,
the ATOM does not try again to reserve 524 128, 262 064, 130 944… bytes to stay with the one that fits (see the chapter
above, which remains **closed for these five boards**: there is no table because there is no page). `mem` on the ATOM says `extra
memory none on this board` and the interpreter's peak when starting an app goes down from the ~29 800 B of floor to the **~13 000 B**
that is Lua and that is it, because the UI library is not there.

**The price is a frontier that the apps have to know**: `ui`, `canvas`, `keyboard`, `font` and `epub` do not exist in these
four builds and an app that touches them crashes at the first line (docs/30). It is what was meant with "they are not needed": not a
table that answers no, but a table that is not there.

## The counters of the door (1/11)

The table of counters is **fixed and small on purpose**: **forty-six rows** of twenty bytes (counts,
moment of the last call, accumulated microseconds, minimum and maximum), the names in *flash* and a row of
`stats` for each one that has been used.
**Measured**: the Paper's image goes from **2 130 497 B to 2 139 573 B** of flash (**+9 076 B**, the
names of the forty-six rows, the counters and the time scale) and the RAM from **100 188 B to 101 396 B**
(**+1 208 B**). It is the price of knowing what each
thing costs, and no app pays it: the table is the system's and not the app's budget (docs/30, docs/95).

## The light effects engine (31/10)

The five effects (`breathe`, `blink`, `sos`, `bounce`, `steady`) and the two layers do not cost a single dynamic
byte: everything is fixed state in `lib/kernel/src/led.cpp`.

| What | How it is counted | How much |
|---|---|---|
| The four system effects | `4 × sizeof(led::Effect)` | **96 B** (24 B each: kind, two ramp colours, period, cycles, strip light and level) |
| **The Bluetooth blue, two faces** (1.0.2) | `2 × sizeof(led::Effect)` | **48 B**: the quiet of a linked device and the blinking while data passes (docs/30) |
| The app's layer **and the state kept** by an interruption | two more `Effect` plus the start instant and the cycle point | **some 90 B** |
| **Total** | **calculated with `sizeof`**; the 0.10.0 build (1/11) adds **+312 B** of RAM for this engine **and** the `env` module, and 1.0.2 adds the two Bluetooth effects | **some 300 B** of static RAM (the first two groups and the Bluetooth one) |

**And what it costs while running**, which is the number that counts on a board that wants to sleep:

- a frame is **30 µs** on the Lite and **750 µs** on the Matrix, and the engine asks for one every **33 ms** (some 30
  per second) only while it has something to say. On the Lite they are **0,09 % of CPU** and on the Matrix **2,3 %**,
  calculated and not measured;
- when there is no effect and no moment, `next_frame_ms()` returns `-1` and the kernel goes back to waiting for the
  what it was waiting for: **a light that does not move does not keep the board awake**, and the code says so and not the good
  will of whoever calls it;
- **Bluetooth is the exception and for a reason**: while the radio works the light has to see whether the
  data counter moves, that is, it asks for a frame every **100 ms** (ten per second and not thirty) and
  the breathing is really seen on a board that has nothing else to do (docs/30, docs/50);
- while there is an effect, the power policy **does not let the board switch off**: an effect has to be
  drawn at every turn, and a board that switches off in the middle of a breath is a light that lies
  (docs/60).

## Instruction budget

**Implemented in its first half in 0.90.0.** `lua_sethook` with a counter every 2 000
instructions; each **turn** of the app has a maximum of **20 000 instructions** (ten blocks) since
0.174.7, and before 100 000. When it runs out, the hook does `lua_yield` and the task returns to the queue; the kernel
serves the console, the alarms, the button, the screen and the radio before resuming it.

**The number is a setting of the system and it was made short for a reason of latency, not of throughput**
(0.174.7): the owner's question was *"I want a system that responds quickly to the buttons and the touch"*, and the
answer is that the budget is exactly the time a finger or a key can wait for the kernel
to look again. With the 100 000 of before and the 60 ns model they were **6 ms** of app code between two looks at the
screen; with 20 000, **1,2 ms**. `cfg turn <n>` changes it —from 2 000 (one block, the floor: below it the counter
would not see it and it would never be cut) to 200 000 (12 ms, the ceiling: beyond it the loop is the app's)—, the value
is saved in `cfg/turn` of the NVS as text and `sys.turn()` says it from Lua. What is paid is throughput:
less code per turn and more turns, and that is why the number is the board's and not this document's.

- A turn is not a punishment: an app that does a long loop simply spreads itself over turns.
- **The app is not killed**: a `while true do end` runs for ever, but the board does not hang, and
  `!!exit`/3 ESC close it.
- The yield is only done if `lua_isyieldable` (outside a C call); if not, the next safe point
  is waited for. The counter does not see what happens inside a C function either, nor can it yield inside a hook that
  the kernel calls with `lua_pcall` (`on_click`, `on_alarm`, `on_draw`…).
- **Pending**: the **two warnings in a row** and the killing with `E_BUDGET`, the shorter budget of the
  alarm window, the `lua` prompt (which does `lua_pcall` and is not a coroutine) and the coroutines that
  the app creates (a yield there returns to `coroutine.resume`, not to the kernel).

## Collector

- One incremental step per kernel turn, with a time budget.
- Never a full collection in the middle of an operation the user is watching.
- `sys.gc("full")` exists for the tests and for dead moments, not for general use.
- An app cannot change the collector's parameters; if it wants to touch them, it has a design problem
  that has to be looked at.

## The serial port latency, measured

`tools/serial_ping.py`, 20 lines with a warm-up one, ATOM at 115200 baud, 30/10:

| What | Value |
|---|---|
| Minimum | **3,4 ms** |
| Median | **4,1 ms** |
| Maximum | **8,1 ms** |

What it is made of: the console reader task looks at the port every **5 ms** (`kReaderPeriodMs` in
`pal_esp32.cpp`), and from there comes the quantisation —the samples fall in two groups, ~4 ms and ~8 ms—. The
kernel turn and the promise add **less than 1 ms**; the rest is the port and the USB bridge.

The **first** line of a port just opened takes **400 ms**, always the first and only once:
it is the port's first send, not the system. That is why the tool discards a warm-up one; without
it, the median comes out fine all the same but the maximum misleads.

## The radio comes on for work, not for state (31/10)

An app **does not** keep the radio on. The model is: there are things in the queue → the radio comes up; the queue
empties → it closes. And a task that needs the network (`net.ntp`) **takes it along itself**: it connects with
what is saved and does the work inside the same request, in two passes (`needs_network` and
`on_the_network`).

Consequences that are seen on the serial port:

```
lunok> wifi start
wifi: connecting to MOVISTAR-A210-IOT
wifi: address 192.168.1.37
network: MOVISTAR-A210-IOT
lunok> wifi
network: MOVISTAR-A210-IOT
state: off                  ← the connection lasted as long as the request lasted

lunok> ntp                  ← without any `wifi start` in front
ntp: asking pool.ntp.org
time: 1793407338 (epoch seconds, from soc)
```

If the board has no network saved, `ntp` cannot even connect and says so:
`ntp: the board has no network to use, try `wifi add``.
### The three-second margin and the person's switch (0.197.0)

The original rule had three parts and the code had kept only two. The third —*"Wait about 3 of
margin, if it does not receive more tasks, close the wifi"*— disappeared when the window was
removed for being useless, and what was left closed the radio **on the first turn with nothing in the queue**: that
is why `wifi connect` looked like a connection that falls by itself, and two consecutive jobs paid two associations.

Now:

- **The window opens when the last job has been answered** (`g_quiet_ms`, three seconds by default) and
  any request that enters it cancels it. Two consecutive jobs pay **one** association.
- **The person's switch rules.** If the radio is on with `cfg wifi on` (or `wifi start`), the
  window does not open and nothing closes: the job is done and the radio stays as it was. The radio is not the
  kernel's when someone has turned it on.
- **The association is retried three times** before saying that there is no network, within the job's
  deadline. **A bad password is not retried**: `AUTH_FAIL` (15) and the handshake (204) would return
  the same answer three times, and the new `wifi_last_reason()` door of the HAL is what says so.
- **The queue is a list in the extra memory**, not eight fixed slots of half a kilobyte: each job asks
  for its block when it arrives and returns it when it has been answered, with a ceiling of sixteen for safety. The
  4 064 B block that was asked for at boot —for a queue that in practice carries one— is no longer there.

The margin can be touched from the kernel (`net::set_the_quiet_ms`, 0 by default no: zero means closing right
away) and what an app sees does not change at all: the request is answered the same and whatever radio there is is a
detail of the house.

### The counter of the whole heap, and the cost of the radio learned (0.200.72)

Two questions that until here had no answer: **what the memory asks for when it does not go through the books** —the two blocks of sixteen kilobytes
of mbedTLS, the 64 KiB table of epdiy, the FreeRTOS stacks— and **how much the radio of this board costs**, because the 29 544 B is a
measurement of the ATOM and the decision "was it the memory?" was taken with that number on all targets.

**The heap hooks.** `CONFIG_HEAP_USE_HOOKS=y` (on the eight targets, `sdkconfig.defaults*`) makes `heap_caps_malloc`/`calloc`/
`realloc`/`aligned_alloc` and `heap_caps_free` call `esp_heap_trace_alloc_hook` and `esp_heap_trace_free_hook` after every good
operation. They are `weak` and are resolved at link time, that is, they are active from the first reserve of the boot, and the path goes through it whole:
newlib's `malloc` → `_malloc_r` → `heap_caps_malloc_default` → `heap_caps_malloc`. **The two functions live inside `pal_esp32.cpp` and not
in a file of their own** for a linking reason that is worth having written: the call is a **weak** reference and a weak reference does not
pull any object out of an archive, that is, a `pal_heap_hooks.cpp` inside `libpal_esp32.a` was compiled, the linker threw it away and the
counters stayed at zero without saying anything (seen right here, with `nm` giving zero symbols in the binary).

**What they count and what they do not.** What is **asked for** is counted —blocks and bytes— per owner, per house and between two marks; **what is
returned is not** counted, because the free hook only carries the pointer and comes after `multi_heap_free`, and the live bytes do not come out
of here but from the chip's census (`heap_caps_get_info`), which is exact. One row per reserve would be a heap trace, and a heap trace
costs what it measures.

**The three levels, and how they are got out of the way** (the owner: *"find a way to be able to disable it easily in case everything goes too slow"*):

| Level | How | What it costs |
| --- | --- | --- |
| `off` (by default) | `mem count off` | one read and one jump per reserve |
| `big` | `mem count big`, blocks of 1 KiB or more | a few calls: 24 000 requests of less than 256 B, 478 medium and **28 big** in twelve seconds |
| `all` | `mem count all` | two atomic sums per reserve |
| none (at all) | removing `CONFIG_HEAP_USE_HOOKS=y` and deleting the generated `sdkconfig.<environment>` | **nothing**: `CALL_HOOK` compiles to nothing |

And to measure it with the eyes: `stats` with the counter on and off, and `kernel.loop` and `idle` are compared.

**The cost of the radio, learned.** `the_host_start` already measured the delta of internal memory around the start and said it in the
log and that was it. Now it saves it in the store (`bt/need`) and **the number that decides whether a refusal was a lack of room is this
board's**; the 29 544 B remains as what it is, the reserve of the first start of a board's life, because the first refusal cannot be
learned from a success that does not exist yet. The log says where the number comes from:

```
[W][BT] the radio did not come up (-1): … largest block 26112 B, and this radio needs 29544 B (the T5S3's measurement, nothing learned yet)
[I][BT] this board's radio needs 31040 B, and that is the number a refusal is judged by from now on
```

And the retry of the silent restart no longer always says the same: with `last_refusal_was_memory()` in the kernel's
hand, a radio without room says **"it does not fit in the memory"** and a radio that does not answer says **"and the memory was not the reason: the radio did not
answer"**.

### The download that does not fit, and the 63 KiB that nobody read (0.200.73)

The owner, with the T5S3: *"the Moonlight app cannot either"*, and in the log:

```
[W][HTTP] no room for the download task (18247 B free)
[I][APP] moonlight: the repository did not answer: E_BUSY
```

Two things were behind, and neither of the two was the network.

**The 63 KiB that nobody read.** `epd_init(&epd_board_v7, &ED047TC1, EPD_LUT_64K)` asked for a conversion table of
64 KiB **of internal RAM** —the house where precisely there is none— and on the S3 epdiy does not use it: the mode that draws this screen is
a difference image, and for that mode the library writes **1 024 B** and reads **1 024 B**. It says so itself
(*"only 1k of %d LUT in use!"*, `render.c:162`). With `EPD_LUT_1K` the board recovers **63 KiB** of internal RAM and the drawing path is
the same code; the download line goes on to have 81 KB free instead of 18 (docs/50).

**And the second, the Weather one.** That app asked for both answers at **every opening** when the board did not know what time it
was: `age_of` compared the files' `mtime` with `time.now()`, and a board without an hour answers zero, that is, the age was
unknown and what cannot be proven to be from today is not taken for good. With two downloads per opening the heap ran out and what
came out was `no room for the download task`. Now the app saves with the answers **when it downloaded them** (`kept.txt`: `mono=` the
clock that does not jump, `at=` the real hour when there is one and `ok=` if the attempt arrived), and with that it knows the age within the same
power-on; and if an attempt did not arrive, **it does not ask for it again until ten minutes have passed** within the same power-on, which is what
makes a board short of memory not ask for two pages every time someone opens the app (docs/30, docs/70).

### When the radio does not fit: the silent restart (0.200.70)

A board without PSRAM can reach the state in which the NimBLE stack —some 29 544 B, docs/50— or the wifi
driver no longer fit. Until 0.200.69 this was a refusal and that was it: the switch went off again and the person was left without a radio
until they restarted the board by hand. What is done now is what the owner asked for: *"If when turning on bluetooth or wifi the
system is left without memory, I want: That the system restarts without touching the screen at any moment. That the
desired radio is tried to start again. If it is not possible report that it cannot be brought up. In any of the cases the system has to be restored
so that it is not noticed that it has restarted. Add a "Please wait" sign in the middle of the
screen before restarting and remove it when you have finished restoring the state. Remember that the app's session
must not be erased when restarting in this case."*

**Who knows it, and who decides it.** The driver is the only one that distinguishes a board without room from a radio
that is broken —both say the same from outside—, that is, the HAL gained
`last_refusal_was_memory()` in `IBluetooth` and in `INet`: true means that what was missing was memory
(wifi has it exact, `ESP_ERR_NO_MEM`; Bluetooth guesses it by the biggest block that was there before
asking for the stack). The kernel does not restart from inside the call —there can be a turn of a page
halfway—: it leaves the wish noted (`power::ask_for_a_silent_restart`) and the first `kernel::poll` that
has no Lua call inside takes it.

**The whole path**, and each piece has a job:

| Piece | What it does |
| --- | --- |
| `shell::say_in_the_middle("Please wait")` | A paper box with a frame and one line in the middle of the screen, and a `gc16` **of the box only** |
| `power::remember_the_page()` and `session::park_all` | The session of the app in front and all the blocks to the disk, as a shutdown does |
| `power::mark_the_silent_restart(radio)` | Two words in the store: `silent = on` and `radio = bt` or `wifi`, which the next start reads and erases |
| `power::note_the_boot` | With the mark, the start is `BootKind::kSilent` and it rules over the `/rtc` mark |
| `kernel::boot` | With `kSilent` **it does not erase the `state`**, it does not show the boot card and does not wash the paper —the screen stays asleep and the sign stays—, and **it tries the radio again before restoring the page** |
| `kernel::boot` (the retry) | It goes through the usual switches (`cfg::set_bt_on(true)`, `cfg::set_wifi_on(true)`), that is, it does not only bring the radio back: what the settings card has to show also stays as it was |
| `shell::run_app` | The `gc16` of the whole screen that the page already owed is what **removes the sign** |
| `kernel::boot` (the end) | If no page comes back —neither a session, nor a home app, nor a lock— the screen wakes up and is washed whole: the sign is never left alone |

**A single opportunity.** `ask_for_a_silent_restart` does nothing when the start is `kSilent`: a restart
that has not solved the memory will not solve it twice, and a board that restarted for ever would be
worse than a radio that is off. What is left is the log line:

```
[W][POWER] the wifi radio cannot come up on this board even after starting again: it does not fit in the memory
```

**How it is said no.** The owner chose *"nomes_log"*: nothing on the screen. The reason is that the
paper owes the page that was there and not a notice, and the log comes out through the port of all targets, with or without a screen.

**On the emulator** it is seen whole with `--wifi-nomem` (or `--bt-nomem`) and `--dump`: the sign, the restart,
the chip's log losing the RAM (`the restart the radio asked for takes the memory`), the page that
comes back where it was and the switch at `on`. With `--nomem-always` the branch that cannot be brought up is seen, and that
**there is only one restart** (docs/85).

## What counts and what does not

| Counts in the app's budget | Does not count there |
|---|---|
| Tables, strings, functions, coroutines | The kernel's static buffers |
| File objects (small) | The read windows (they are from the pool) |
| The promises and their continuations | The event queue |
| The text spans that `fs.read` returns | The console's buffer |

If an app wants a big buffer (an EPUB page), it pays for it from its budget and it is the first place to look when an app does not fit.

## How it is measured

1. `mem` at the prompt: it gives free, used, peak and limit of each live app.
2. `mem blocks` at the prompt: **the list of blocks** —pointer, bytes and who asked for it— and the summary per owner (§"The books of the memory").
   **And `mem stacks`**: each task with what it costs, what it has eaten and the hole it has never stepped on (§"The hole of each stack").
3. `sys.heap()` from inside the app, at the moments that interest.
4. `pio run -e m5-atom -t size` for the flash consumption and the use of static RAM.
5. On the emulator, `--mem-cap=<KB>` to reproduce the board's ceiling on the PC and see the peak there without
   having to flash.

## The hole of each stack (0.200.51)

The owner: *"I have the feeling that there is an enormous wasted hole"*. A stack is a reserve that is made once and that almost
never fills up, and **a stack that runs short does not warn**: it breaks a trace and restarts the board. That is, the question "how much is left over"
cannot be answered by looking at the code, and until 0.200.51 the system only knew how to say that of the task that asked (`mem`).

**`mem stacks`** says, of **each** task of the board —ours, the IDF's, the radio's and NimBLE's—, what it costs, what it has eaten
and what it has never touched, ordered by what has been eaten, with the hole in amber when it is more than half. At the end, the figure that answers
the question: **how many bytes have been given to stacks and how many have never been used**.

Three things that have to be known to read it well:

- **The number is not the one that was asked of `xTaskCreate`**: FreeRTOS of this IDF does not carry the stack depth in
  `TaskStatus_t`, that is, it is asked of the heap (`heap_caps_get_allocated_size` of the beginning of the block). The stack and its control block are asked
  **together**, so the figure is what the task costs —a little more than the stack alone—, which is exactly the
  question of this table.
- **What is left is the deepest point of the whole life of the task** (`uxTaskGetStackHighWaterMark`), not what is left now: a stack
  that one day went down to eight hundred bytes never looks wide again, and it is what has to rule to slim it down.
- **`uxTaskGetSystemState` lives inside `configUSE_TRACE_FACILITY`** (`CONFIG_FREERTOS_USE_TRACE_FACILITY=y`): the list of every task
  is not something FreeRTOS gives for free, and the price is some tens of bytes of the scheduler. The line is in `sdkconfig.defaults`
  and in each `sdkconfig.defaults.<board>`, because the targets that do not read the common file (the Paper, the ATOM, the Koala, the devkit)
  had to say their own. **And the emulator does not have it**: there `mem stacks` says that this target does not know how to list its tasks.

The stacks that this system makes: the turn **16 KB** in the chip's RAM (it has to be there: writing the flash requires it, see
`kTurnStack`), `lunok_shell` 6 KB, and in the big house —where they can go— `pal_line` 8 KB, `pal_tx` 3 KB and `pal_rx` 2 KB. The IDF's
come out of its `sdkconfig`: the event loop 4 KB, the clock 3,5 KB, the IPC 2 × 1,25 KB, lwIP 3 KB and the NimBLE host
5 KB.

## The books of the memory (0.190.0)

**The owner's question** —*"Does the system keep track of memory that is asked for and freed? could we make a list of pointer,
size and who asked for it?"*— had no answer until today. What there was was all that the block is and nothing of whose it is:

| What was known | Up to which level |
|---|---|
| `mem`: free, minimum and biggest block of each house | **totals**, no block |
| `luabind`: peak and ceiling of the app on the screen | **per app**, no block |
| `sessions`: owner, key, bytes and where it lives | **only** the blocks an app asks for with `sys.session` |
| `meter`: the counters of the door | **time** of each call, not bytes nor owner |

Now **every block that goes through the door of `pal::extra_memory()` is noted** in a table with the pointer, the bytes and two words: the
**module** that asked for it and **the app that was on the screen** at that moment. The mark is a scoped object, like the counters of the
port:

```cpp
pal::MemoryTag the_books(pal::kMemoryUi, shell::app_id());
```

and what is below —`ui` asking for a canvas, the book asking for its chapter, the interpreter asking for its table— is noted
with the name of the one above, because the innermost name is what rules. Today's owners: `kernel`, `shell`, `ui`, `session`, `book`,
`splash`, `lua`, `meter`, `net`, `board` and `other`; the words in *flash*, like the counters'.

**Where the table lives and how much it costs.** It is **a block of eight kilobytes of the extra memory** (the Paper's PSRAM) and, on a board that does not
have it, of the RAM it has left; **it is not a static variable**, and that is not a detail: the Paper has the DRAM full to the last
byte and the first version of this work did not fit there (the linker said *"region `dram0_0_seg' overflowed by 24 bytes"*).
Who gives it is the PAL, which is the only one that knows which houses the board has, and the table asks it again on every request through
`IExtraMemory::books()`; the books do not have a single pointer of their own. The table opens with **the first mark** —that is, with the first
function of the system that says who it is— and not with the first block: that way what a run has free before that is what the board has.

**A quarter of the table is for the big blocks.** A Lua machine has thousands of small live blocks and a few big ones, and a table
that is given to whoever arrives first fills up with small ones and loses exactly what a person has come to see. A block of **4 KB or more**
can use the reserved rows even if the rest is full; the small ones never touch them. **And what does not fit is counted**:
`mem` says `198 block(s) of 255 rows, 3256 ask(s) not written down`, that is, a list that is not the whole says so where it is looked at.

**The list, as it comes out on the emulator** (Paper, the launcher in front, after `mem blocks`):

```
  198 block(s) written down in 255 rows, 3256 ask(s) did not fit
  who                 blocks        bytes
  ui                      3       779873 B
  session (home_eink)      1        32768 B
  lua (home_eink)       194        28764 B
  the blocks, the biggest first:
       524216 B  0x7702b2404510  ui
       246240 B  0x7702b24844d8  ui
        32768 B  0x7702b24c75b8  session (home_eink)
         9417 B  0x7702b2402030  ui
         8192 B  0x7702b2e42548  lua (home_eink)
  ... and 186 more; the smallest is 192 B
```

The three rows in front are the launcher's whole page: **the canvas of 540×892 (524 216 B), the view (240 840 B) and the `apps` cache
(32 768 B)**, and all three with `ui` and `session` as owner. It is the answer that was wanted: who has the megabytes.

**The price, measured before writing it** (emulator, `--run about`, twelve seconds): **24 070 requests of less than 256 B, 478 of
256 B to 4 KB and 28 of 4 KB or more**. That is, what matters are hundreds of blocks and not tens of thousands, and the search for a row
per request is not noticed. What is noticed is what the table **cannot** hold: Lua's small blocks are thousands and the table
keeps what fits —and it says so. **Since 1.2.15 the interpreter asks the PAL for its arena's segments instead of one block per value**,
so those thousands of small blocks no longer reach the table: what is lost are the blocks of the rest of the system, if any.

**A block that moves does not change owner**: a `resize` updates the pointer and the bytes of its row and leaves the name as it was, because
a `resize` is not a new request but the same block that has changed size. **And a `resize` of a block that was not there is a new
block**: `realloc(NULL, n)` is how the interpreter asks for a block it has never had, and looking for a row with a null pointer found
**the first free row** —which is nobody's— and left the block without owner for ever. It was seen on the emulator with two hundred and forty-nine
`nobody` rows and all of Lua's with an owner; now there is a case in `test_pal` that keeps it.

## When it does not fit

- The allocator fails, Lua throws `E_NOMEM`, the app receives the error and closes with the message.
- **The last 256 B of the ceiling are not the app's** (0.156.0, `luabind::kErrorReserve`): Lua **cannot throw
  `E_NOMEM` if it has nothing to write the message with** —the string `not enough memory` asks for a few bytes and
  the allocator says no— and then it throws nothing: **it aborts the process** (`luaD_throw` with nobody to
  catch it, and then `abort()`). It was seen on the emulator on 8/11 (a `SIGABRT` of the suite) and on the board it would have been a
  kernel restart in the middle of an app that was only asking too much. The reserve is what the message needs and the app never
  sees it as its own: `sys.heap().limit` still says the ceiling and what is left to spend is 256 B less.
- **The thread of a chunk is also asked for protected** (0.156.0): `lua_newthread` outside a `lua_pcall` is a ceiling that
  says no and a process that goes; now the thread is created inside a protected call and the refusal is an `E_NOMEM` that
  the app reads (`luabind::make_the_task`).
- Another app is not killed to make room: there is no other.
- If what does not fit is the kernel when starting, the prompt opens with fewer capabilities and the log says
  which one has been disabled.
## The repository listing, in one pass (4/11, 0.88.5)

`kernel::repository::entry_at(path, index, …)` answers an index **re-reading the document from the
beginning**: an `open`, a pass over the 2 KB window and a parse, for every element asked of it.
`repo install` called it once per **file of the app**, that is, an app of twenty
files paid twenty openings and twenty passes over the same ~44 KB document: O(n²) in the number
of entries.

Now the install **walks the open listing**: `repository::start` opens the document, `next` returns
the next entry (the reader shares the same object as `entry_at`, which is the static one of 2 280 B
of §"Static consumption") and `stop` returns it to the backend. The `g_install_entry` index has disappeared: the
reader already knows where it is.

**Measured on the emulator** (`test_a_listing_is_walked_once_and_not_once_per_entry`, 40 entries of some hundred
bytes each, the relief of the API's real response):

| Way | Cost |
|---|---|
| One call to `entry_at` per entry (the one of before) | **3 131 µs** — 40 openings and 40 passes |
| A single walk with `start`/`next` | **110 µs** — 1 opening and 1 pass |

It is **28 times** less in this document, and the gain grows with the number of entries because one
way is O(n²) and the other O(n). The number is the PC's and not the board's: on the flash, where a read of
4 KB costs 819 µs, what counts is the number of passes, and that is the one that has changed.

## A network page does not eat the handshake's memory (7/11, 0.97.1)

**What happened on the board, with the log in hand.** On the M5Paper, `repo` answered:

```
E (719547) esp-tls-mbedtls: mbedtls_ssl_setup returned -0x7F00
E (719547) esp-tls: create_ssl_handle failed
[W][HTTP] could not open https://api.github.com/repos/lunokjod/lunokOS/contents/apps (ESP_ERR_HTTP_CONNECT)
```

`-0x7F00` is **`MBEDTLS_ERR_SSL_ALLOC_FAILED`**: the library says that **it could not have a block**, and it has nothing to
do with the certificate, with the DNS nor with the network — which had already gone well. On the emulator the same download order brings sixty
folders because a PC has all the memory it wants, and that is why the emulator did not see it.

**Where the number comes from.** A TLS handshake asks the **chip's own RAM** for some **forty kilobytes in pieces**
(16 KB of read buffer, 16 KB write, the session and the cipher transforms). And before the handshake,
this function asked for **the whole page** from the same RAM: the shell's `kHttpBytes` are **16 384 B** in a single
block, plus the client's `malloc`. With the two counted, on the Paper they did not fit.

**The rule, which is the one the interpreter already used** (`counting_alloc`): **a big block goes where there is room and the
small ones stay at home**. A download's page now goes to the board's **extra memory**
(`pal::extra_memory().allocate(bytes, true)`, PSRAM on the Paper) and only falls to the internal one when there is none. Lua's small blocks
already did it with `kExtraThreshold`.

**And the request says the numbers**, before opening and when it cannot open:

```
[I][HTTP] 16384 B for the page, 96 000 B of RAM free (40 000 in one piece), 4 067 000 B of extra
```

If a board says `-0x7F00` again, the line above says **how much** there was and **whether it was in one piece**: `free_bytes` is
the total and `largest_free_bytes` the biggest block, which is what a `malloc` can really give.

**And the mbedTLS hook.** The Arduino core carries `MBEDTLS_PLATFORM_MEMORY` turned on, that is, the library asks
for its memory through `mbedtls_platform_set_calloc_free()`. The request installs the hooks before the first client:
**a block of 4 KB or more goes to the extra memory** and the small ones stay in the chip's RAM. The two buffers of sixteen
kilobytes of the handshake are the biggest block this firmware asks for and now they live in the PSRAM. The PSRAM is not DMA and
does not need to be: these buffers are walked by the processor, and the radio has its own.

**Measured on the board after the change (7/11, M5Paper):**

```
[I][HTTP] 0 B for the page, 28944 B of RAM free (26612 in one piece), 3650839 B of extra
repo: 61 folders in lunokjod/lunokOS/apps (40251 B of JSON)
repo: the answer is in /sd/http/apps
```

That is: **with the same 28 944 B of internal RAM** that failed before, now the handshake passes, because its
big blocks no longer come out of there.

### The server's certificate is also a record (0.199.5)

**`-0x7100` at the handshake is neither the DNS, nor the key, nor the URL's length.** The board returned it at every request of the
weather app —`esp-tls-mbedtls: mbedtls_ssl_handshake returned -0x7100`— while **the same URL answered fine in the PC's browser**, and
that is what says where the hole is: the browser has no record limit, and this board does.

`MBEDTLS_ERR_SSL_BAD_INPUT_DATA` at the handshake, with TLS 1.3 off, comes out of a single side: **`mbedtls_ssl_fetch_input`** when
it asks for more bytes than fit in the record buffer ("requesting more data than fits"). And what did not fit was **the
server's certificate**, which arrives in **a single handshake message** and which mbedTLS has to know whole inside that buffer.
Measured from this PC, which is the measurement that counts:

```
$ openssl s_client -connect api.openweathermap.org:443 -servername api.openweathermap.org -showcerts
4 certificates: 1 860 + 1 616 + 1 689 + 1 506 = 6 671 B of DER
message Certificate (handshake + list): 6 690 B   ->   record of 6 695 B with the header
```

With `MBEDTLS_SSL_IN_CONTENT_LEN=4096` —the size 0.198.2 chose so that decryption had a span of internal RAM
— **6 695 B do not fit**, and that is why it fails *always*, at the same height and in 60-90 ms (a single round trip:
the `ClientHello` and the `ServerHello`, and the `Certificate` that no longer fits).

**And the reason why 4 KB was the size was false.** What asks for internal RAM is not the buffer —with
`CONFIG_MBEDTLS_EXTERNAL_MEM_ALLOC` **all** of mbedTLS's allocations come from the PSRAM (`esp_mem.c`:
`heap_caps_calloc(..., MALLOC_CAP_SPIRAM)`)— but the cipher, and the port already has it solved: `esp-aes` **splits the external input into
pieces of 1 600 B** (`AES_MAX_CHUNK_WRITE_SIZE`, `port/aes/dma/esp_aes.c`), GCM falls to the software path when the buffer is not
internal RAM (`esp_aes_gcm_input_support_hw_accel`), and the S3's SHA does DMA over the PSRAM (`SOC_PSRAM_DMA_CAPABLE`,
`Cache_WriteBack_Addr`). That is, what is asked of internal RAM **does not grow with the record size** and the record can
go back to being what the protocol allows: **16 384 B of read** (and 4 096 of write, which is what this house sends).

**The lesson for next time**: the size of the input record is not a memory decision, it is **what the server is allowed
to send**. If some day another certificate chain does not fit, the number to look at is
`openssl s_client -showcerts` and not the log's `largest_free_bytes`.

## The image decoders' stack, and the page that crashed (0.118.0)

The owner brought the board's log: a page with three photos and

```
***ERROR*** A stack overflow in task loopTask has been detected
```

The question was direct —"does the image loader use PSRAM?"— and the honest answer is **yes and no**. The file and the
working block already came from `pal::extra_memory()` (the PSRAM, docs/75 "The extra memory"), but **each decoder's own
state was inside the decoder**: tables and rows in local variables, which means on the stack of the
task that runs the app. The emulator never shows it because the PC's stack is big; the app's task **says how much
is free when starting** (`stack 7320 B free`) and the GIF asked for two and a half times that.

**Measured with `-fstack-usage`** (`python3 tools/check_stack.py`, 0.118.0, before and after):

| Function | Before | After |
|---|---|---|
| `decode_gif` | **16 656 B** | **256 B** |
| `decode_jpeg` | **6 432 B** | **912 B** |
| `jpeg_info` / `jpeg_scratch` | **3 504 B** | **90 B** |
| `decode_png` | **2 320 B** | **256 B** |
| `decode_bmp` | **2 288 B** | **240 B** |
| `decode_ico` | **2 288 B** | **208 B** |
| `decode_pnm` | **2 256 B** | **208 B** |
| `inflate::raw` (inside a PNG) | 224 B | 224 B |

- **Where the bytes went**: into the block the caller already reserved, behind what the image asks for. Each family
  now has a function that says **where** its state begins inside the block (`gif_state_at`, `jpeg_state_at`,
  `png_state_at`, …) and another that says **how much** it makes (`*_state_bytes()`), and the sum enters `scratch_bytes()`. The
  contract is the usual one and now it is met: **the number `scratch_bytes` answers is the one the decoder uses, and a smaller block is
  refused with `kNoRoom`** (`test_a_block_that_is_smaller_than_the_picture_needs_is_refused`).
- **The row goes there too**: the six decoders built the row they give to the `RowSink` in a local of
  `(kMaxSide+1)/2` —2 048 B, the widest page possible—. It is in the block, behind the state, aligned to four bytes.
- **And the GIF stopped copying a row**: the compressed row that came out of the LZW was **the same** as the one
  written to the block, so the copy to a local of 2 048 B disappeared.
- **And the boot says the stack at each step** (0.190.290, the owner: *"put the lines, they are informative"*): `[I][STACK] the kernel starts`,
  `the view is up`, `the first page is up` and `the first turn`, with the bytes that remain in the task. **The four come out on all targets
  because they are the system's log**: 0.190.290 had a fifth one for `ESP_LOGI` ("the stack after the pal") and on the Paper it would never
  have been seen —this board has the IDF at `WARN` on purpose since 0.190.167, since its warnings about every pin would fall in the middle of the
  log that a person reads (the owner saw it: *"the M5 code doesn't have it!"*)—, that is, the number before the kernel is the
  first of these four. **And they come out on the cable even if the log mirror is closed** (`log_bootf`, 0.190.292): the cable does not
  receive the log since 0.190.185, but these four say a moment that happens once and the 2 KB ring no longer has them when
  a person types `log`. The number is FreeRTOS's *high-water mark* —the minimum that has ever been left free—, that is, the series says
  **which step eats** the kilobytes and allows comparing two targets at the same moment of the session's life; two readings of
  different moments cannot be compared, because the number only goes down. The two targets have the same stack (`CONFIG_ESP_MAIN_TASK_STACK_SIZE`
  at 16384, checked in the compiled `sdkconfig.h` of each environment): what changes is how far each board's code reaches (docs/50, docs/75).
- **The ceiling that watches over it**: `tools/check_stack.py` compiles a library with `-fstack-usage` and fails if a function
  goes past the budget (1 024 B for `lib/img`, which is what the app's task calls). With `--all --budget 4096`
  it gives the map of the whole firmware and the libraries that need the board's headers are **said to be skipped** and
  are not measured (docs/80). The worst frame of the whole project today is `kernel::shell::execute`, 2 272 B, in the console's
  task.

## The decoded-image cache (1.1.94)

`canvas_image()` used to read and decode a sprite on every draw. It now keeps decoded rows of app pictures in a
small LRU in `pal::extra_memory()` (tagged `kMemoryUi`): up to **64 entries**, **1 MB total**, **64 KB per
picture** and a **192 KB reserve** of free extra memory before an entry is allowed. The block of an entry holds
the path and the decoded pixels. An `RLE2` frame (the tile pack) is stored as **two bits a pixel** with the three
states transparent, ink and paper, so a 128×160 sprite is about 5.2 KB and a 240×180 one about 10.9 KB; other
formats keep four bits a pixel and a one-bit transparency mask (128×160 about 12.5 KB). The entry table itself is
about 3 KB of static RAM; the decoded pixels are extra-memory blocks. Paths under `/apps/` and sprites of a
preloaded `TPK2` pack (`path#sprite`) are cached: a hit of the read-only room does not ask flash for the file,
and a pack crop is tied to the **generation** of the slot that loaded the pack —a slot released or evicted drops
its decoded crops, and a crop whose slot is gone is validated by the size and time of the pack file— so a card
file an app or a person can change is never stale, and a sprite of a pack already in memory asks neither a
`stat` nor a read of the card. The cache is released when the app changes (`attach_the_view`). When
the cache cannot allocate without eating the reserve, the picture is decoded and drawn as before and not cached;
the cache block asks the no-relief door so caching never gives back a session memory or falls into the chip's RAM
while the extra memory exists.

The `TPK2` tile packs are also read whole into the extra memory when they fit: up to **eight** packs share a total
budget of **512 KB** on a board with no extra memory and **1.25 MiB** on the one that has PSRAM (`kPackCacheSlots`,
`kPackPreloadBytes` and `kPackPreloadPsramBytes` in `ui.cpp`); a room draws from up to eight packs (creatures, its
zone, trees, seasons, items, arches, bushes and benches). **The budget is one block and not eight** (25/12/2026,
the board: `pack creatures.tpk: no contiguous 604622 B of the extra memory` with megabytes free): a long run
fragments the extra memory —since 0.192.94 the Lua machine asks every one of its blocks there, a string of seven
bytes included— and a pack of six hundred kilobytes no longer finds one piece of its size. On a board with the extra
memory the whole budget is asked **once**, when the first pack is preloaded (`pack_arena_open`), and every slot is
carved out of that arena by first fit over the pieces of the live slots (`pack_arena_room`, at most eight): a pack
of the biggest size fits while the arena is there. The relief gives the arena back whole when no draw is reading a
pack (`pack_arena_close`). A board with no extra memory asks the same arena of its own RAM, where half a megabyte
usually does not fit and it asks pack by pack as before. A preload that fails
writes the bytes free and the size it asked for in the log —the largest piece was there once and left (1.2.17,
docs/95): it is a walk of the whole TLSF pool holding the heap's lock with the interrupts masked, and on the eight
megabytes of the T5S3 Pro it outlived the interrupt watchdog—. The entity silhouette does not allocate a full mask
or a full dilated copy: it streams opacity rows through a ring of `2 * radius + 1` rows (for a 240×180 sprite with
radius 5 about 714 bytes, and about 11.8 KB at the maximum 4096-pixel width, independent of height), taken with the
no-relief allocation door. If that small block cannot be allocated, a cached picture falls back to the direct ring
scan without a scratch; the ordinary image-cache and pack-cache budgets are not disturbed. A pack requested while the budget is full evicts the
least recently used one, a failed load is remembered in a short list of its own until the app attaches or the
allocator relieves the caches (a failure never evicts a cached pack, and is still remembered when every slot holds
a pack), and the preload asks the allocation door that relieves the caches and the session memories once —a pack
that does not fit the first time is not forgotten as dead for the rest of the app, and the failure is written to
the log. A sprite of a pack that could not be preloaded is cached as well, validated by the size and time of the
pack file, so the fallback reads and decodes the card once per sprite and not on every paint (docs/30, docs/75).
**A decoded picture never evicts a pack either**: the sprite being decoded may
point into that pack, so the image cache evicts only old pictures and draws without keeping the new one when they do
not make room. **Both caches are under the allocator's relief**: when an ask fails, the kernel gives back the decoded
pictures and the preloaded packs —never the pack a draw is reading— before the session memories, and does not
touch the sessions when the freed bytes already cover the ask (docs/75) — **both numbers**, the free bytes and the
room for a piece of the size asked (`there_is_room_for` in `kernel.cpp`, and `pal::memory_can_give` asks the allocator
instead of walking: a reservation of that size given back at once, which is the only answer a board can give):
with megabytes free and no piece of the size asked, the relief used to stop as if there were room and the ask failed
again. **Nobody walks the pool on a board** (1.2.17, measured on the owner's T5S3 Pro): `largest_free_bytes` is a
walk of the whole TLSF pool under the heap's lock —a portmux critical section, interrupts masked— and the interrupt
watchdog is three hundred milliseconds; a `mem` with ninety blocks in the PSRAM spent them there and the board
panicked in `multi_heap_get_info_tlsf`, so `pal::memory_left` no longer fills that figure on a board —the emulator,
whose heap is a list of its own, still does—, `mem` no longer prints the `extra largest` row it had, and the caches
have never asked for it (docs/75, docs/95). A sprite cache miss reads its
frame from RAM instead of opening the pack and seeking in flash; if the allocation fails the old flash path stays
(docs/30, docs/75). **A sprite cut out of an `RLE2` atlas** (`CRP2`, docs/30) is decoded through the same four
rows of the scratch block: the rows of the atlas up to the sprite are walked for their tokens and only the
`(w + 1) / 2` bytes of the crop's row are built, so the memory of the crop is the memory of a whole frame. **When
the atlas is the `LZ4A` container** (docs/30) the scratch also holds the plain atlas the LZ4 block unpacks to
(at most 64 KiB, and the atlases of the packs stay under 16 KiB): the block unpacks at the start of the scratch
and the four rows of the crop work in the piece after it.

## The manifest, the data sheet and the kilobyte that changed place (0.120.0)

Reading five more keys of a manifest does not cost data RAM —they are fields of an `apps::Entry` that already existed— but it does cost
**stack**: the reader carries the whole manifest there in a local buffer and the `Entry` it fills lives in the visitor's frame.
Measured with `-fstack-usage` (`python3 tools/check_stack.py --all --budget 4096`, before and after):

| Function | 0.119.0 | 0.120.0 |
|---|---|---|
| `kernel::apps::load` | 1 488 B | **1 568 B**, and then **~520 B** with the static buffer (see below) |
| `WalkSink::on_entry` | (inside the visitor) | **1 104 B** |
| `kernel::shell::run_app` | 944 B | **1 056 B** |
| `kernel::shell::print_manifest` | (inside `radio_done`, 1 664 B) | **1 376 B** in its own frame |
| `kernel::shell::execute` | 2 272 B | **2 640 B** |

- **The worst frame continues to be `shell::execute`**, now 2 640 B (it was 2 272 B): what grew there is
  `apps info`, which fits inside with the app's path and the manifest's.
- **The manifest's kilobyte and the data sheet's are static and not stack**: `load` was the deepest point of the
  chain that starts an app (`execute` → `run_app` → `load_source` → `for_each` → `on_entry` → `load`, **6,7 KB
  of the task's eight** with the two kilobytes on the stack). Neither of the two functions can be called again inside
  itself —`read` and the walk are done one by one, in the same task, and no visitor loads another manifest— that
  is, the two buffers are a single one and **2 048 B of `.bss`** instead of stack.
- **The price, with numbers**: the ATOM Matrix's internal RAM goes from **119 096 B (36,3 %)** to **121 144 B (37,0 %)**
  and the flash from 2 218 733 B to 2 218 681 B. The deepest chain goes down to **~5,6 KB**, which is less than it was before
  this change even with three more frames.

## The finger's list of targets, from 91 168 B to 8 192 B (0.189.10)

**The traversal that decides where a finger or the dial can fall reserved one target for each place of the canvas table**
and did it **at every event**: every frame of a contact, every key, every turn of the dial. With this board's
table they are `2 849 × 32 B = 91 168 B` per event, and that had two consequences that were
seen together:

- **the 91 168 B request is the one that left memory short**: it does not fit in a page that already has its
  canvases (the Paper's view is 246 240 B), the PAL calls the relief, and **it is the relief that takes the
  session memories of the apps** (docs/75, the section on session memory). The launcher's log said it
  with the two numbers: `home_eink gives back 'apps': 32768 B, the memory is short` and
  `the memory is short: 1 block(s), 32768 B given back for an ask of 91168 B`. That is, **the launcher paid
  its own cache for every touch it answered**;
- **and when the block could not be got, the traversal was left with zero targets and the page stopped
  answering everything** —neither the dial's circle, nor the finger, nor the keys— without a line in the log. The twelve
  cells of the launcher were walked, were seen with the right box, and none became a target: a touch falls on
  the page and opens nothing (measured on the emulator, 14/11).

Now:

| | Before | Now (0.189.10) |
|---|---|---|
| Size of the block | 91 168 B (one entry per place) | **8 192 B** (256 targets) |
| When it is asked for | at every event, and it is returned | **once per app**, it stays until the interpreter ends |
| If memory does not have it | `capacity = 0`: the page does not answer | **a smaller one is asked for**: 256 → 128 → 64 → 32 → 16, and the page answers the ones that fit |

- **The block stays between events** and is returned in `luabind::stop()`, which is when the app has ended: the
  request goes from sixty per second to one per app, and the relief no longer has any reason to take a session
  memory.
- **The minimum is what one page makes**: 256 targets are **five times the longest page of the system** (the
  53 stops of the shell's command list, with title, sentence and `Back`) and **twenty times the launcher's twelve
  cells**. A page that does not fit says so in the log and the next turn asks for twice as much, up to the
  table's ceiling.
- **And the zero practically disappears**: if the extra memory cannot give the 8 192 B, the traversal asks for half,
  and half again, down to **16 targets (512 B)** —which is half a dozen cells and half a hundred pages of the system smaller
  than the launcher's—. **There is no static reserve block**: the 8 192 B of `.bss` I tried to put there
  do not link the Paper (`region `dram0_0_seg' overflowed by 8088 bytes`), and a resource that does not link is not a resource. If not even
  16 targets can be got, the page says so in the log instead of keeping quiet and asks again at the next
  event.
- **Measured on the emulator**: `[I][UI] the list of stops: 256 of 2849 slots, 8192 B` comes out **a single time** per
  app; the launcher's cache is recovered from the disk (`asks for 'apps': 32768 B, restored 32768 B from the disk`) and
  stays there (`home: cache kept`); and a touch on the 2048 cell opens the app with the warm cache and with the cold one.

## What was paid always and only served sometimes (0.190.202)

The owner, looking at a note of his about the Wi-Fi that did not start on an ATOM: *"look for things hosted statically and make them dynamic, move to
psram everything you can"*. The note said `ESP_ERR_NO_MEM; 43156 B free, largest 32756 B` —a heap with forty-three kilobytes and no hole of
thirty-two— and what was behind was **thirteen and a half kilobytes of fixed tables** that the board paid at boot for jobs that
many times are never done:

| What | Bytes | When it is used | What has been done with it |
|---|---|---|---|
| The provisioning QR symbol | **2 025** | once in a lifetime, if someone provisions by code | it is asked of `pal::extra_memory()` and returned when drawing it |
| The Lua `qr.encode` modules | **4 096** | when an app draws a QR | the same, for that call and that is it |
| The encoder's three working blocks | **3 577** | the same moment | a `Scratch` that asks for them on entering `encode` and gives them on leaving, by any path |
| The zeros for erasing a block of the bank | **4 096** | when a session block lives in the `himem` | a hundred and twenty-eight bytes on the stack, instead of four thousand and ninety-six in the `.bss` |

**Measured on the ATOM, with the same code and the same `sdkconfig`** (`xtensa-esp32-elf-size` on the `firmware.elf`):

| | before | after |
|---|---|---|
| `.bss` | 61 796 B | **52 100 B** |
| `.data` | 385 697 B | **381 617 B** |
| Static RAM that the platform counts | 89 976 B (27,5 %) | **80 280 B (24,5 %)** |

- **The door is the usual one and not a new one**: `pal::extra_memory()` already gives PSRAM when the board has it and the house memory when not, and
  the blocks come out in `mem blocks` with their owner, that is, a leak of these is seen like any other.
- **The QR encoder is pure and knows nothing of the PSRAM**: `lib/qr` does not depend on `pal` and must not add the dependency for a
  working block. Its three blocks are lent with `malloc`/`free` inside `encode`, and what stays is what is a table and not a
  block: the two logarithms of the Galois body (768 B), which are calculated once.
- **The block is lent and not split**: `data_modules()` draws over the same function module map and can be called while
  `encode` works, that is, its `Scratch` receives the block that is already there and does not ask for a second one. That was a `SIGSEGV` of the
  QR suite the first time —the function that draws without encoding asked for nothing—, and it is the reason why the test is there.
- **What was left as it was in this pass, and why**: the network's request queue (4 064 B) and the value of an NVS key
  (1 024 B) stayed in the `.bss` because making them dynamic *per call* would take them out of where they are to put them in the same place an instant
  later —and because the NVS value has to survive between the calls of the same open file—. **Two versions later they were moved
  all the same, but not per call but once and it stays** (see the 0.190.207 section). The listing reader (2 264 B) has its
  own comment and its reason —the loop's stack is sixteen kilobytes and a reader of two and a half on top crashed once—, and it was not
  touched **until 0.190.260**, which is the section below.

### The listing's window, once and it stays (0.190.260)

The owner, after looking at the board's `mem`: *"we need to save memory... But little things and always explaining to me what the change is
before changing anything!"*. The repository listing reader had its comment since 0.88.4 —it cannot be a local, because the
loop's stack is sixteen kilobytes— and **that has not changed**: what has changed is that the object no longer carries the window inside.

| What | Before | After | When it is used |
|---|---|---|---|
| `repository::Listing` (the 2 048 B window + the name and the address) | **2 264 B** of `.bss` | **220 B** of `.bss` + a block of 2 048 B that is asked for | a `store`, an `install` or the listing of a repository |

- **The block is asked for at the first `open()` and stays**: `pal::extra_memory()` gives PSRAM when the board has it and the house memory when not.
  It is not returned at every `close()` because an `entry_at` opens and closes the document once per entry, and what would be saved would be
  asking for and returning the same block twenty times in a row (docs/30, docs/70).
- **No call has changed**: `one()` still returns the same reference and `entry_at`, `start`, `next`, `stop` and the prompt's listing do
  exactly the same. What has changed is where the two kilobytes come from.
- **A board that cannot give any** —neither PSRAM nor two kilobytes of heap— has no listing and `open` says `false`, which is what would already have
  happened on not being able to open the file.
- **The measurement on `lilygo-t5s3-idf`**: `.dram0.bss` 79 416 → **77 376 B** and the symbol 2 264 → **220 B** (docs/50, docs/75).
### The manifests of the apps' door (0.190.261)

The second little thing of the same afternoon: `apps_ops` had **two `static Entry`** —the whole manifest, 772 B each—, one in `lua_run`
(`app.run`) and one in `lua_info` (`apps.info`), and the board paid them all the time while it only touches them when the launcher presses a cell
or when a visitor of a listing asks for a manifest.

| What | Bytes | When it is used | What has been done with it |
|---|---|---|---|
| `app.run`'s manifest | **772** | when an app wants to start another one | `pal::Scratch` inside the call, returned by any path |
| `apps.info`'s manifest | **772** | for each cell a launcher draws | the same |

- **It is the door that was already there**: the same one that makes the manifest's *text* dynamic in `apps::load` since 0.190.206. The block is filled
  with a placement `Entry()`, that is, it starts at zero exactly like the `static` that was there —a field that a manifest does not say
  cannot arrive with dirt from the block before.
- **If there is no block, it is said**: `there is no memory to read its manifest`, which is better than saying that the app does not exist.
- **Tested on the emulator with the real interpreter** (0.190.261): `apps.info("files")` returns `Files`, `0.1.0`, `works_here = true`;
  `apps.info("nosuchapp")` fails with its error table; `app.run("nosuchapp")` says *"there is no such app on this disk"* and
  `app.run("files")` reads the manifest and reaches the shell.
- **The measurement**: `.dram0.bss` 77 376 → **75 832 B** (1 544 B).

### The prompt's history, letter by letter in a block (0.190.262)

The owner asked the question that was needed: *"if the command history takes too much it is because it is a fixed list, no? don't you think it is better
that they are kept letter by letter in their own psmalloc"*. Yes. `history_[kHistoryEntries][kLineBytes]` was **eight drawers of 128 B** —
1 024 B of internal RAM— and a command of three letters wasted a hundred and twenty-four.

| What | Before | After |
|---|---|---|
| `shell::g_editor` | **1 292 B** of `.bss` | **280 B** of `.bss` + a block of 2 048 B |
| Commands that are remembered | **8** | a little more than **a hundred** of sixteen letters |
| Where the history lives | internal RAM, always | the block of `pal::extra_memory()`, asked for at the first byte |

- **The block is asked for when someone types and not at boot**: a board nobody ever types a command at does not pay for it, and when
  the first key arrives the memory books are already open, that is, the block comes out in `mem blocks` **with its owner** (`shell`) and not as
  "nobody" —which is what came out the first time, and it is the reason why the call goes with a `pal::MemoryTag`—.
- **The line and the draft do not move**: `line_[128]` and `draft_[128]` are touched **at every key** and stay in the internal RAM, inside
  the object. What is cold is the history: it is only read when ↑ or ↓ is pressed.
- **The editor still does not allocate anything of its own**: `history_in()` gives it the block and `line::Editor` continues to be the pure class of always
  —the block is put there by whoever has it, like the QR's `Scratch`—. Without a block: line yes, history no, and a line in the log.
- **The command that does not fit is not broken**: the oldest one is thrown away and the rest are moved down; a command longer than the whole block is
  discarded whole, because half a command is worse than none.
- **Tested**: the editor's suite with **7 cases** —two new ones: forty commands are remembered and the walk reaches the first one, and a prompt
  without a block does not crash— and on the emulator through the real path (keys on the port): `mem blocks` shows `shell 1 2048 B` and `mem` + ↑ + Enter
  runs `mem` again.

## What the `.bss` had for one-off jobs (0.190.207)

The owner went back to the load: *"if you see that it is because memory is missing, let us dig in the code, surely we will find more declarations of static
queues. When we can make the most of the PSRAM and make everything reasonably more dynamic as possible..."*. **It was not a lack of memory** —three
targets did not compile because of a broken *stub*, and that is a link and not a budget—, but the question was good and the answer is **7 136
bytes** of the Paper:

| What | Bytes | When it is used | What has been done with it |
|---|---|---|---|
| The network's request queue | **4 064 → one node per job** | eight requests of half a kilobyte that a board without radio never fills | **Out since 0.197.0**: the queue is a list in the extra memory, one node per request, made when the request arrives and returned when it has been answered |
| An app's manifest | **1 024** | every time the system reads an app | `pal::Scratch` in `apps::load`: it is asked for on entering and returned on leaving, by any of the nine exits |
| `apps info`'s manifest | **1 024** | when a person types the command | the same, with `pal::kMemoryShell` |
| The value of an NVS file | **1 024** | when an app browses `/nvs` as files | a block that is taken once and stays, because the `read` walks it with `g_pos` between calls |

| | before | after |
|---|---|---|
| Paper RAM (`pio run -e m5-paper-idf`) | 105 860 B | **98 724 B** |
| ATOM Lite RAM (`pio run -e m5-atom-lite-idf`) | 80 280 B | **73 208 B** |

And the rest of the targets, with the same change: **Matrix 55 436 B**, **devkit 55 364 B**, **T-Koala 56 000 B** and **T5S3 93 024 B** (these
four do not carry the radio and what they gain is the queue, which they never fill).

- **`pal::Scratch` is new and it is the tool that was missing**: `pal::extra_memory()` with the return inside the destructor, with a mark (the block
  comes out with an owner in `mem blocks`) and with a `false` when the block could not be taken instead of a pointer that kills. A function with nine
  exits no longer has to remember to return a kilobyte.
- **A block of the extra memory does not reach zero, and the `.bss` does**: the eight requests of the queue are built with placement new, not
  with `memset` —`Request` has default values and the compiler is right to refuse the sweep—, because `page_pending` reads the `kind`
  of an entry that nobody has written yet.
- **What has NOT been moved, and it is on purpose**: the ttf rasteriser's workshop (`g_edges` 6 144 B, `g_points` 3 072 B, `g_crossing`
  1 536 B, plus the direction of each edge) and the antialiasing rows (`g_aa_rows`, 1 152 B) are **the inner loop of a letter**:
  each row of a glyph walks its edges, and that passed through the PSRAM of an ESP32 —which is read through the **same** cache
  as the flash code— is trading ink for drawing speed on a board that draws text all the time. `zip::g_window`
  (1 024 B) stays because the library's data sheet says "with no allocation of its own" and that is a property, not an accident.
- **And what remains on the list, with the number in hand**: the three ttf blocks and the antialiasing one are **12 096 B** and they are the only
  big thing that remains that is ours; moving them asks first for a measurement of what it costs to draw a page with text when the workshop is in
  the PSRAM, and that measurement is not there yet.

## A 64 KiB block and the radio's mound of pieces (0.191.1)

The owner, with the T5S3 in hand and 0.191.0 flashed: *"abort() was called at PC 0x420c49d7 on core 0"*, right after the splash. Deciphered with
the ELF of the same firmware: `abort` ← `epd_renderer_init` (render.c:285) ← `epd_init` ← `Epd47::begin` ← `display::boot`.

**Line 285 is not any panel error: it is its conversion table**, `heap_caps_malloc(64 KiB, MALLOC_CAP_INTERNAL)`, and epdiy calls
`abort()` there if it returns null because it has no way out. The table cannot be made small (with `EPD_LUT_1K` the `gc16` answers
`EPD_DRAW_LOOKUP_NOT_IMPLEMENTED`, already tried and discarded).

**What was taking the block was Bluetooth**, and the boot order is the whole story:

| Moment | Internal memory of the T5S3 |
|---|---|
| Before the panel, with the radio off | ~169 KB free, a single big block |
| `cfg::boot` turns the device on (the person left it on) | **−29 544 B** in a handful of blocks: NimBLE pools, queues and task stacks |
| `display::boot` asks for **one** block of 64 KiB | the biggest one left does not reach it → `abort()` |

That is, **the total was not the problem and the biggest piece was**: a hundred and forty kilobytes free do not make a table of sixty-four if
they are split. 0.190.296 passed by a little; 0.191.0 moved a few tens of bytes of data and the cut fell on the other side.

**What has been done**: `cfg::boot` no longer turns the radio on. What it does is read the settings, and `cfg::start_the_radio()` is called **after
`display::boot`**, when the screen already has its table. It costs nothing —the screen does not read the radio for anything and the first thing that wants it is an
app— and it is the rule that holds for anything big in this house: **what asks for a contiguous block is done before what leaves the heap of
small blocks**.

**And the number is left written at every boot**, so that next time there is no need to decipher any address:

```
[I][MEMORY] before the panel: 162728 B free of internal memory, the biggest block is 162712 B
```

It goes through `log_bootf` (0.190.292) and not through `log_printf`: it is from a moment that happens once and it has to reach the cable.

## The radio's buffers, reserved at boot (0.191.4)

The owner, with the report's map already sent: `E (77948) BLE_INIT: Malloc failed`, right after the other end read `0x2A4B`.

**Where this line comes from**: `components/bt/controller/esp32c3/bt.c` has a `malloc_internal_wrapper` which is what the BLE controller
uses for its buffers —`heap_caps_malloc(size, DEFAULT | INTERNAL | DMA)`— and that **only says "Malloc failed"**: neither the size, nor the
biggest block that was there, nor who was asking for it. It is the worst kind of line and it is the one a whole afternoon was spent looking at.

**The controller has two ways of having the transmission buffers** (the Kconfig itself says it):

| `BT_CTRL_BLE_STATIC_ACL_TX_BUF_NB` | How a packet travels |
|---|---|
| `0` (the default) | a buffer is asked for **before every TX** and released afterwards: each packet depends on the biggest block there is at that moment |
| `> 0` | they are reserved **once in `esp_bt_controller_init`** and are not returned until the controller is undone |

With `0`, a map read, an announcement or a key can fail depending on how the heap is at that instant —and this board's heap has the
panel asking for **a single 64 KiB block** and the stacks saying their own. **Now four are reserved** and what failed stops depending on
the moment.

**And what was being asked for in excess**: `BT_CTRL_BLE_MAX_ACT` was **six** air instances of **828 B** each, and this board can only use
three at once —an announcement, a scan and **one** link, because the keyboard that is offered and the one that is listened to do not coexist with two devices—.
It stays at three. And `BT_NIMBLE_MAX_CONNECTIONS` goes down from three to **one**: the state of three devices that are never there.

**And the number that was missing, from now on, says itself** every time a device connects:

```
[I][BT] internal memory: N B free (M B in the biggest block), of the DMA ones N B free (M B in one block)
```

What counts **is not the total but the biggest block**, and even more the biggest one that is DMA: a hundred kilobytes free in fifty pieces do not
make a packet of two hundred and sixty bytes, and that is what this line has to say next time something does not fit.

## The task stacks: what could be moved and what could not (0.192.95–0.193.0)

This section was lost with a badly made edit of mine on 27/11 and it has been written again with what is measured; if anyone finds a
line missing that was there, that is it (docs/80).

| Task | Stack | What it does with it | Where it is |
|---|---|---|---|
| `main` (the IDF's, `app_main`) | **3 584 B** (+512 of the IDF) | the board's current and the PAL; **it returns**, and its stack goes to the heap | **chip RAM** |
| `lunok_turn` | **16 384 B** | the kernel's turn: the canvases, the outline fonts, the Lua parser, newlib's `printf`, and **the flash** | **chip RAM**, and asked for **first** |
| `lunok_shell` | **6 144 B** | the command keyboard; `feed` settles promises and can run an app's `then`, which can write a file | **chip RAM** |
| `pal_line` (the line editor) | **8 192 B** | `linenoise`: editing, history, completion | **extra memory** |
| `pal_tx` (the wire) | **3 072 B** | emptying the queue of bytes to the port | **extra memory** |
| `pal_rx` (the reader) | **2 048 B** | looking at how many bytes are waiting and putting an event in the queue | **extra memory** |

**What was gained there, and it is all that could be gained**: **13 312 B** of the chip's RAM —the line editor, the two tasks of the
cable, 8 192 + 3 072 + 2 048— plus the log ring, which lives in the extra memory and which on the targets with PSRAM no longer compiles any static
reserve (`-DLUNOK_EXTRA_MEMORY=1`, `lib/kernel/src/log.cpp`). Over an internal heap of **271.5 KB** they are **one per cent**: it is what is seen in
`free heap`, and that is why nothing is seen there.

**And the ring's block is not the same on all targets** (0.200.75, the owner: *"the log ring in the m5-atom series (lite/bluedroid/matrix) has to
be 1kb not 4"*): on the ones that have PSRAM they are four kilobytes that do not cost DRAM —the block comes from `extra_memory()`—, and on the three of the ATOM,
which do not have it, they are a block that the chip pays from its only heap: there the number is said by the environment (`-DLUNOK_LOG_RING_BYTES=1024`) and not by a
condition inside the code, because the question is the same as the one of the extra memory (docs/30, docs/80).

**The turn's stack cannot go to the PSRAM, and that was learned by restarting** (0.192.96 → 0.192.97): `spi_flash_disable_interrupts_caches_and_other_cpu`
**asserts** that the current's stack pointer is in the DRAM (`cache_utils.c:154`, `esp_task_stack_is_sane_cache_disabled`), because
writing or erasing the flash turns the cache off and a stack in the PSRAM would be an unreadable page in the middle of the operation. With the stack in the PSRAM the
board answered, right after the banner:

```
assert failed: spi_flash_disable_interrupts_caches_and_other_cpu cache_utils.c:154 (esp_task_stack_is_sane_cache_disabled())
```

**And `xTaskCreate` cannot give it the PSRAM even if it wanted to**: in IDF 5.1 FreeRTOS's `pvPortMalloc` is
`heap_caps_malloc(size, MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT)` (`freertos/heap_idf.c:71`), that is, the stack of any task that is not
created with the capabilities door comes from the chip's RAM, always.

**What is chosen is WHEN these sixteen kilobytes are asked for** (0.192.98). 0.192.96 asked for them at the end of `app_main`, with the
heap already populated, and a `malloc` of sixteen kilobytes there **splits the biggest hole that was there in the middle**. What came out was not
"less memory" but **less biggest hole**, and the radio needs a single one of thirty kilobytes:

```
free heap 79.3 KB · largest block 31.0 KB
wifi: the radio did not come up (ESP_ERR_NO_MEM; 53623 B free, largest 26612 B)
```

Since 0.192.98 the kernel's task is born **the first of all**, at the point where the IDF created it when the turn was the IDF's task, and
it waits for a signal until the console exists. **And the number where the result is looked at is `largest block` and not `free heap`.**

**Measured on the board**: `[I][STACK] the kernel starts: 15236 B of the task's stack left` (that is, the kernel's boot spends a little more than
a kilobyte) and `[LUNOK] the boot needed 1952 B of the main task's stack, of 3584` — both read in the log of the first boot of 0.192.96.

## What it costs to be a sound source (0.200.75)

The Bluedroid target (`m5-atom-lite-bluedroid-idf`) is the same chip as the NimBLE one with another stack, and that is, the
difference of the two measurements is the price of A2DP. **Measured with `pio run -e <environment> -t size` on 6/12, chip of 327 680 B of RAM
and slot of 2 621 440 B**:

| Target | Static RAM | Flash |
|---|---|---|
| `m5-atom-lite-idf` (NimBLE, the usual one) | 92 780 B (**28,3 %**) | 2 277 297 B (86,9 %) |
| `m5-atom-lite-bluedroid-idf` (Bluedroid + Classic + A2DP) | 108 132 B (**33,0 %**) | 2 446 681 B (**93,3 %**) |

That is: **15 352 B of `.bss` and 169 384 B of flash** to change stack and be able to send sound, and **174 759 B of slot free** —
a 6,7 %—, which is little to grow and is the number to look at before adding anything there. Half of what is added is not
mine: `wifi_provisioning` drags the host's BLE and Classic drags its own (docs/50).

What this table **does not** say is the run-time heap: the Bluedroid stack asks for its blocks when it turns on, and the number that
counts is `mem` with the source off and with the source on. **This one is not measured in this table** because this session does not have
the board; what is checked is that the target links whole, and the first real boot is what will give the pair of
numbers.
