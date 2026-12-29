# 30 · Lua API

This is the contract between an app and the system. Anything not here does not exist.

## How to read it

- **Synchronous** means it returns at once and waits for nothing.
- **⏳ asynchronous** means it **returns a promise** and the kernel does not stop while the thing
  happens. The result is taken with `:await()` or with `:then(...)`.
- **Immediate error**: the function throws a `{code, message}` table. **Asynchronous error**: the
  promise is rejected with the same table.
- The modules are **flat globals** (`sys`, `time`, `alarm`…). There is no `lunok.` table wrapping
  them: it takes more memory and brings nothing.

### `require(name)`: one app in more than one file (0.148.0)

`require('shelf')` reads **`shelf.lua` from the folder where the app was installed** and runs it **once**;
the value it returns is the same on every following `require` with that name, and a module that returns
nothing is worth `true`. What stays loaded lives in **`package.loaded`**, which is the only thing the
`package` table has — **there is no `package.path`, no `cpath`, no searchers, no preload**.

- **The name**: `require('pages/chapter')` is `pages/chapter.lua`, inside the same app. It cannot go up
  (`..`), it cannot start with `/` and **it carries no dots**; the kernel is the one that checks it, because it is the one
  that knows where the app is (docs/70).
- **The module is no door to the disk**: it only reaches that app's folder, and `load`, `loadfile` and
  `dofile` are still `nil` (docs/20).
- **The reason is size**: every module is a chunk with its own code ceiling and its own 200 locals, that is,
  an app of one thousand five hundred lines can grow (docs/46, D6).
- **The size**: a module carries the ceiling of a file of an app, **98 304 B** (docs/75), and the block it is read
  into is the size of the text and not the ceiling; a module over it is refused before it is read, with its size
  and the ceiling in the message (`too big to run`).
- **Errors**: a name that is no file, a name that leaves the app and a module that blows up are a **Lua
  error** (they can be caught with `pcall`); the one of a module that blows up says the file name and the line
  (`part.lua:1: boom`).

```lua
local shelf = require('shelf')     -- reads shelf.lua and saves it in package.loaded.shelf
local again = require('shelf')     -- the same value, without reading anything again
assert(shelf == again)
```

## What is there today (30/10)

The contract of this document is the whole one; the code is not yet. Already there:

- `print(...)`, `console.print(...)` and `console.write(s)`.
- `sys.version`, `sys.board`, `sys.emulator`, `sys.lua` (values, without calling anything) and **`sys.name()`**, which is a
  call since 1.1.0 (the name of the board).
- `sys.heap()`, `sys.gc(mode)`, `sys.time_ms()`, `sys.turn()`, **`sys.idle_ms()`** (the person's inactivity, the same
  one that puts the board to sleep), **`sys.delay(ms)`** and **`sys.caps()`**, and since
  0.189.108 **`sys.stats([<word>])`**, the counters that `stats` prints.
- **`console.read_line()`** and, with it, **the app's keyboard**: while an app lives, everything typed goes to it and not to the shell.
- **`term`**: only `width` and `height`, the size of a text page. **No escape codes** —the six there were (`clear`,
  `reset`, `color`, `move` and the two cursor ones) left in 0.190.187, and the colour constants with them— (see the `term`
  section below): what an app wants to say to the terminal it says with `console.print` and spaces.
- **`Promise`**: `p:await()`, `p:and_then(ok[, err])`, `p:catch(err)`, `p:finally(fn)`,
  `p:timeout(ms)`, `p.state`, and `Promise.resolve/reject/is`. Errors `E_NOTASK`, `E_TIMEOUT`,
  `E_INVAL` and `E_BUSY` with the `{code, message}` table.
- **`net`** (connect, scan, add, erase, provisioning and `ntp`), **`http.get`** (one
  page with TLS), **`fs`**, **`qr`**, **`json`**, **`time`**, **`alarm`**, **`term`**, **`app`**,
  **`power`** (the two kinds of sleep, the processor speed and the battery), **`led`** (the light),
  **`imu`** (the Matrix sensor) and **`button`** (the button, and the `on_button` hook).
- **`cfg`** (0.189.106): the system settings an app can **write**, through the same door as the prompt's
  `cfg` command —keyboard, boot image, start app, sort by usage, the instructions of a turn,
  the cursor blink, plus the two lists a drop-down needs. **And the preferred disk is also the floor of
  `/data`** (0.190.8): an app needs no new door to know it — `fs.mounts()` tells it the `type` of the row.
- **`admin`** (0.189.99): the package of an app that the manifest allows with `admin` in its
  `permissions`.
- **`crypto`** (0.190.258): `random`, `key`, `seal` and `open`, which is what an app needs to keep a secret and nothing more
  (see the section, and `docs/45` for the app that gave birth to it).
- **`a2dp`** (0.200.75): the speaker on the other side of the air, with the search, the pairing and the tone. **It is the only table in this
  document that exists on one board only** —the ATOM Lite with Bluedroid—, so an app has to ask `a2dp == nil`
  before doing anything with it (see the section).

**And since 1.0.0 this list is what the machine has, not what it could have**: the app's manifest says in
`permissions` which tables it wants and the VM is made with those and no more —a table that is not asked for is a `nil`, and `if a2dp ~= nil`
is the question a page can ask—. With no name in the manifest there is no table at all. **`admin` is not a separate key**: it is one
more permission in the list. The why (memory: 27 206 B of tables
for everybody, 14 461 B of Lua library behind) and the detail of what happens when a table does not exist on this board
are in docs/40; the list of names that can be asked for is the one of the tables of this document.

**Not there yet**, and an app that calls it blows up with “attempt to call a nil value”:
`console.flush()`, `console.read()`, `console.on_data()`, `time.format`/`parse`/`sync`,
`Promise.all`/`race`, `app.spawn`/`raise`/`save`/`restore`, `net.softap`, `power.off`, and the modules
`store` and `log`. (`console.read_byte`, `time.utc` and `time.tz` are there since 0.125.0 and are no longer in
this list; `time.local` will never be, because `local` is a Lua word and the call is named
`time.date`.) The tables of this document mark it with
⏳, and what is still scheduled is in `docs/90`.

`term.width()` and `term.height()` return **80 and 24**, which is the default value of the contract: the
file `cfg/console.json` is not read yet.

## Errors

| Code | When |
|---|---|
| `E_UNSUPPORTED` | The board does not have the capability the call asks for |
| `E_NOENT` | The path or the key does not exist |
| `E_EXIST` | **Reserved**: no call returns it today (what there is is `E_NOENT` when something is missing and the policy refusal of `docs/70` when it does not apply) |
| `E_NO_HANDLES` | The pool of open files is full |
| `E_INVAL` | Bad parameter |
| `E_TIMEOUT` | It took longer than was said |
| `E_IO` | Disk or port error |
| `E_NOMEM` | The app's memory budget has run out |
| `E_PERM` | The manifest does not declare the permission. **The first one to use it is the locked screen** (0.189.99): a `ui.full_screen(false)` while an administrator app holds the lock returns it with this code and the reason written (see `admin`). **And since 1.0.18 so does whoever wants to flip a killswitch without being an administrator**: `cfg.bt(on)`, `cfg.wifi(on)`, `cfg.gps(on)`, `gps.on()` and `gps.off()` are the keys of the panel, and a page that does not carry `admin` in the manifest only reads them (docs/30, docs/50) |
| `E_TOOBIG` | The result does not fit in the ceiling allowed |
| `E_NOSPC` | No room left: the disk or the memory for the response |
| `E_UNAVAIL` | What is asked for is not there on this board now (for example, a card that has not been mounted) |
| `E_TLS` | The server's certificate is not accepted, or the encrypted connection could not be made |
| `E_HTTP` | The server was not there, or it folded before finishing its response |
| `E_INSTALL` | **An install chain has not reached the end** (0.200.9): the listing has not come, a file has failed, the app has come without `manifest.json` or the name could not be taken. The door is `admin.install` and the reason comes written in `message`, which is the same as `repo install` would say (docs/41) |
| `E_NONET` | The board is on no network: the radio has not come up, or it has been lost |
| `E_BUSY` | There is already an operation in progress on this resource, or the **light is busy** with a system moment (docs/30) |
| *(the words of the hardware)* | Since 0.118.10, when what has refused is a driver and the driver knows it, **the code is not `E_BUSY` but its whole sentence**, with the name of the framework error and the free memory: `the radio did not come up (ESP_ERR_NO_MEM; 4 120 B free, largest 1 536 B)`. `E_BUSY` stays for the real case —a radio busy with another job—, and the rest can be told apart without another flash (docs/50) |
| `E_NOTASK` | `await` has been called outside a task |
| `E_NOTFOREGROUND` | **Reserved**: no call returns it today. Inside an alarm window what happens is that `console.is_foreground()` says `false` and what is written to the console stays in the log (docs/60) |
| `E_BUDGET` | **Reserved**: the budget per turn already exists and makes the app yield (0.90.0), but killing it with this code after two warnings does not yet (docs/20, docs/75) |

## Capabilities

`sys.caps()` returns a flat table. Every key is `true` or `false`:

`console`, `display`, `input`, `led`, `imu`, `env`, `littlefs`, `sd`, `nvs`, `rtc`, `rtc_wake`,
`net_wifi`, `net_http`, `net_prov`, `battery`, `sleep_light`, `sleep_deep`, and since 0.192.63 the two
radios that were missing: `lora` and `gps`. **And the ones the board that is a phone has** (26/12/2026):
`notifications`, `launcher`, `accessibility`, `clipboard` and `microphone` — the clipboard is the text a person copied
in the phone, which a long press on a box of text pastes at the caret, and the microphone is the sound the Chat records
and posts to the speech service (27/12/2026, docs/85, docs/86, docs/90).

`rtc` is the **RTC domain of the chip** —the timer and the memory that survives deep sleep—, not a
clock with a battery: it gives the time while there is current and **loses it on disconnecting**. `input` and `led` are
the board's, and that is why no chip has them on its own.

The rule of the list, so that nobody looks for what is not there:

- **An entry is a question the app asks before choosing a path**, and the answer is what tells it whether it
  has to do one thing or another. When the answer is no, the call does not fail in a strange way:
  it gives `E_UNSUPPORTED`.
- **And what the manifest already says is not asked** (1.0.19, the owner: *"since the manifest gives the list of capabilities, there is no need
  for the apps to ask whether there is a screen or not, right?"*): a page that **can do nothing** without the screen, the touch, the sensor,
  the radio or the sky says so in `needs` of the manifest and the system refuses it before making any VM —with the missing piece in the
  sentence—, so inside it there is no `if not caps.display then … return`. The forty guards there were have been removed
  (docs/40). What **is** asked is what the app takes advantage of if it is there —one more row in Settings, an optional
  receiver on the map—, and that is said as `optional` in the manifest and looked at with `sys.caps()` (docs/40).
- **There are interfaces and there are properties of an interface.** `console`, `display`, `input`, `led`,
  `imu`, `env`, `littlefs`, `sd`, `nvs`, `rtc` and `net_wifi` are interfaces (a piece that can be
  `nullptr`); `rtc_wake`, `sleep_light`, `sleep_deep` and `battery` are properties of the clock and
  power ones, and `net_http` and `net_prov` of the network one. **All of them are hardware or a way of
  talking about it**: `ansi` left with the escape codes (0.190.187).
- **Numbers and shapes are not capabilities, they are data**: how many keys there are and of which kind is
  `button.list()`; how many lights, `led.count()`; how many bytes are left, `fs.space()` and `sys.heap()`. A
  capability that said “three keys” would be a second truth that can contradict the first.
- **Therefore the keys are there under `input`** (one key or a three-way dial gives the same `input:
  yes`) and the **RTC memory is there under `rtc`**, with the file that uses it in `mounts` (`/rtc`,
  7 168 B). **The FRAM is the only piece that is not there**: it is only seen as `/fram` in `mounts`, while
  `/sd`, `/nvs` and `/rtc` have a bit **and** a mount. It is an open decision in `docs/90`.

On today's ATOMs `caps` answers **13 of 19**, the Matrix **14 of 19** because it adds `imu`, the Paper
**15 of 19** with the SHT30 answering, the screen and the GT911, and without battery or card —**16** with the
battery read **or** the card, **17** with both, which is the ceiling of this board: the ten of the
chip, `littlefs`, `sd`, `input`, `battery`, `env`, `touch` and `display`— and the emulator **what the
model it imitates says**: 13 on the ATOM model (12 if the terminal is not ANSI), 14 on the Matrix and **17** on
the Paper one (16 without ANSI), which already carries the `emulator/sd` card, the screen, the GT911 and the battery that the
emulator lends itself, and takes them away with `--no-display` / `--no-touch` (docs/50, docs/85). The numbers of the
Paper **are not a forecast**: on 1/11 the board said **15 of 18** with 0.10.1 (battery and card
in) and one reading from the air gave `air 21.1 C 63.5 %` there (docs/95, E-5).

---

## `sys`

`sys` is a flat table: what is a value is read without calling anything, and what does work is a
function.

| Name | Returns | Notes |
|---|---|---|
| `sys.name()` | string | **The name of this board** (1.1.0): `lunokOS-A1B2`, from the last two bytes of the eFuse, the same one the Bluetooth keyboard uses and without Bluetooth in the middle. **Until 1.0.19 it was a value and not a function** —the string `"lunokOS"`—, so an app that reads it without calling it concatenates a function and blows up; the change is from 1.1.0 and what reads the name to announce itself (the camera, `mdns.start`) calls it (docs/47, docs/50) |
| `sys.version` | string | The system version, the same one `version` answers |
| `sys.board` | string | The name of the board **as it appears in `board =` of `platformio.ini`** (`m5stack-atom`), or the proper name of the board in the family that changes what can be touched (`m5stack-atom-matrix`). On the PC it is the model the emulator has received at `--board` (docs/85) |
| `sys.emulator` | boolean | True only on the PC: it says that the board of `sys.board` is a fake |
| `sys.lua` | string | The version of Lua the system carries |
| `sys.caps()` | capability table | See above |
| `sys.heap()` | `{free, used, limit, peak, extra_total, extra_free, extra_chip, ram_free, ram_largest, ram_total, ram_used, ram_booked, ram_blocks, extra_booked, books_lost, himem_total, himem_free, himem_window, stack_bytes, stack_free, stack_tasks}` | Bytes of the app's budget and, behind it, the **extra memory** of the board (the Paper's PSRAM): `extra_total` is what the CPU **can address** (4 MB, not the 8 of the data sheet) and `extra_free` what is left of it; both are **zero** on a board that does not have it, which is the truth and not an error. **`ram_free` and `ram_largest` are the board's RAM** (the other house, the one the drivers and the file system need) and not the sum with the PSRAM: it is the number that explained an `ENOMEM` of `fopen` with 1,7 MB of PSRAM free, and the floor `pal::kHomeReserveBytes` is what keeps it (0.151.20, docs/75). **`ram_total` is what the heap of that house can give and `ram_used` what has been taken from it** (the total minus the free): it is against this total that `ram_free` is read, and without it a page compared 170 KB with the 8 MB of the PSRAM. `ram_booked` are the bytes of that house that the memory books know who they belong to and `ram_blocks` how many blocks are written there; `books_lost` says how many requests did not fit, that is, how much of what is taken has no name (0.192.92, docs/75). **And since 0.200.68 there is the half of the board that is not a heap**: `extra_chip` is the size of the PSRAM chip (eight megabytes where `extra_total` says four), `himem_total` and `himem_free` are the **bank behind the switch** —memory the CPU only sees through a window and therefore has no pointer to give— and `himem_window` are the pages the switch itself needs, which are a hole and not anybody's memory. `stack_bytes` is what the stacks of the tasks cost (control block included), `stack_free` what has never been touched and `stack_tasks` how many there are (zero on a board that cannot make the list, like the emulator). It is what draws the **vertical map of the RAM** of the Stats (docs/45, docs/75) |
| `sys.gc("step")` | — | Does one collector step |
| `sys.gc("full")` | — | Full collection (expensive; not used in the middle of a drawing) |
| `sys.gc("count")` | integer | KB in use |
| `sys.delay(ms)` ⏳ | promise | Waits without touching the alarm queue or the serial port |
| `sys.time_ms()` | integer | Monotonic clock in milliseconds. **Never jumps backwards** |
| `sys.idle_ms()` | integer or `nil, error` | **The counter of the person's inactivity** (0.190.9, the owner: *"the system exposes this value to the lua apps that want to know it. it is the user's idle counter"*): the milliseconds since the last thing a hand did on the board —a console byte, a finger on the screen or a key of the dial—. It is **the same counter** that triggers deep sleep and the screen lock: there is one and not three, and an app that steps forward, that pauses a game or that says “you have been reading for an hour” asks it here instead of counting it on its own (docs/30, docs/60) |
| `sys.turn()` | integer | **How many instructions one turn of the app is worth** (0.174.7): the budget the interpreter's counter compares, which is a setting of the board —`cfg turn <n>`— and not a constant. An app that reasons about turns (`luaperf` measures their price) asks it here and does not copy the number, because the one who changes it is a person at the prompt (docs/20, docs/75) |
| `sys.session(key, bytes)` | **an object** or `nil, error` | **A session memory, which the kernel keeps for this app under this key** (0.179.0): it asks once and finds it every time the app boots again. **And since 0.189.8 it is not lost when the board powers off either**: the block is written to **`/session/<id>/<key>`** (the card, or the flash if there is none) when the app ends —the block stays in memory and only the allocator takes it when memory is short— and the request that comes after a boot reads it from the disk: `[I][MEMORY] home_eink asks for 'apps': 32768 B, restored 32768 B from the disk`. **With one exception, the `state` key**: the kernel erases it on every boot (0.189.167, § the `state` session), so what an app finds again after a restart is its cache (`apps`, `index`…) and not the shape of the view. **And before powering off or restarting the board all the blocks that are in memory are written** (`park_all`, 0.189.11), with one line per block that says the `id`, the `key`, the bytes, the path and the reason: `lua parks 'one': 1024 B to /session/lua/one in 13 ms, 120 B on the disk, 904 B saved (88%) (the board is going off)`. **And a block whose bytes are already on the disk is not written** (0.189.53): the kernel keeps a footprint of the bytes the disk has and a save that finds it —and the file is there with the plain size the block has— does not touch the flash: `home_eink does not park 'apps': the 32768 B on the disk are the ones it has (the app has ended)`. So saving the shape twice in a row costs a comparison and not a write, and the summary of the save says both figures (`0 session block(s) written, 3 already there`, docs/75). **`sessions` at the prompt** says what is in memory now **and what is only a file** —`id`, `key`, bytes, `memory`/`memory+disk`/`disk only` and **the VFS path**—, and **`sessions destroy [<id> [<key>]]`** erases from memory and from the disk (0.189.11, and with a single word since 0.189.17): **with nothing, everything**; **with an id, everything of one app**; **with two, that session and no more**; the keys are **the app's and not the system's** (`"apps"` is one block for the launcher and another one for the app that comes after), the block is **at zero** the first time (so an app can tell a cold cache from a warm one) and can be smaller than what was asked: `size()` says what it really has. `read(offset, n)`, `write(offset, text)` —which returns the bytes that fitted—, `clear()`, `size()`, **`release()`** (0.179.3, the app gives the block back before ending) and **`alive()`** (0.179.8, and it is the question a block asks when the system may have taken it: `true` while it is the block the kernel gave, `false` from the moment the allocator's relief has given it away for lack of memory; the other calls of a block that has gone raise `the session memory was given back` and read nothing, and an app that asks before using it and asks for another one when the answer is `false` does not lose the page, docs/75); `nil, E_NOMEM` means there is no room and the app goes on without a cache. **And every movement of its own comes out in the log** (0.179.3): `[I][MEMORY] home_eink asks for 'apps': 32768 B, made`, `… and it has them`, `… grown from 4096`, `[I][MEMORY] hog gives back 'hog': 4096 B` and, when it is the system that takes it, `[I][MEMORY] … the memory is short` with `[W][MEMORY] the memory is short: 2 block(s), 1081344 B given back for an ask of 1024 B` behind it —**the system only goes there when a request has failed**, and the block the request is moving stays: `[I][MEMORY] home_eink keeps 'apps': 32768 B, it is the block that asked` (0.179.6, docs/75). **And the lack of memory has an order** (0.189.11): first the caches of the apps that are **not** on the screen go to the disk and only if that does not cover the request the one of the app that is there, which finds it again when it asks for it. **And the number of sessions of an app has no ceiling** (0.189.36, the owner: *"The apps must be able to make all the sessions they want. until the ram or the disk blows up!"*): the kernel's eight-block table has left and a block is a forty-eight-byte node that is made when it is asked for and given back when it is given back, so the only answer that is not a block is the one of memory (`there is no room`), and `sessions` and `mem` say the number there is and not the one that fitted. **And since 0.190.174 a block of 32 KB and up lives in the memory behind the chip's switch bank** (the owner: *"use himem for the sessions"*), where there is no pointer and only a 32 KB window is mapped at a time: `read(offset, n)`, `write(offset, text)` and `clear()` are the same calls and the app does not notice —the kernel reaches it by offset, which is how this API was born—, but **`cv:capture` and `cv:blit` use the block where it lies when it is in the extra memory, and copy only the requested rectangle row by row when it is banked** (1.1.93). `sessions` says how many blocks are in the bank (`3 of them are in the banked memory`) and **a single one** fits at a time: the second large block stays in the PSRAM and does not fail (docs/50, docs/75) |
| `sys.session_destroy(key)` | **a table** or `nil, error` | **An app throws away a session of its own** (0.189.16): the one of the `key`, **from memory and from the disk**, and the other sessions of the app are not touched. It is the only one of the three doors that does it for real: `release()` gives the block **and saves it to the disk**, and `clear()` sets the bytes to zero and the next boot reads the file again. It returns `{blocks, files, bytes}` —what there was and what has been erased: `32768` bytes of a cache, or zeros if it was not there, which is no error—, and the generation clock makes an object of the app that still holds the block answer `alive() == false` and its calls raise `the session memory was given back` (docs/30, docs/75). It is what a page uses when it has to erase its cache when the person asks for it, without going through the prompt |
| `sys.reboot([reason])` | does not return | **Restarts the board** (0.171.0): the image of the moment (the `reboot` drawing of the splash) goes to the screen, the ink is waited for and the board boots again. `reason` is what stays in the log —`[I][APPS] wipe restarts the board: the NVS was erased`—, and the one that does the work is the same `reboot` of the prompt (docs/50). **It does not return**: the app's VM dies with the board, and that is why what has to be saved must be saved before |
| `sys.deepsleep([reason])` | does not return, or `nil, error` | **The board sleeps with the keys alive** (0.189.25): the `sleep` image goes to the screen, the app closes with its farewells, the sessions are written and the chip sleeps **keeping the current**, with the **dial key (GPIO38)** as the wake-up. It is the moon of the card in the bar and the `deepsleep` of the prompt, and the three things are the same path (docs/50). **And since 0.190.15 it is the same path as the rest of the descents**: with an alarm in the queue the board also wakes at the hour said (`the_hour_of_a_sleep`), because sleeping is not taking the alarms away. **It is not `power.off()`**, which cuts the current and arms nothing, nor `sys.reboot`, which returns on its own: here it returns when a person presses a key or when the next alarm arrives, and **the app starts again** —a deep sleep is a reset— with the page in the ink meanwhile. `reason` goes to the log with the name of whoever asks for it. A board that has no key on a pin the chip watches **nor any alarm in the queue** answers `nil, E_UNSUPPORTED` **without spending the image**. **And there is one board where the real button cannot be the door**: on the T5 E-Paper S3 Pro the `S3` hangs from the expander and its line (`PCA_INT`, GPIO38) is no RTC GPIO, so it **cannot** wake a deep sleep; what it can is the **BOOT of the chip** (GPIO0), which is what the manufacturer arms, and the finger on the screen (GPIO3) when “Wake on touch” says so (0.190.108, docs/50) |
| `sys.shell()` | session object or `nil, error` | **A session of the system shell** (0.159.0): the same shell that serves the prompt, with **three pipes** instead of a terminal. See “A session of the shell” below |
| `sys.commands()` | **a table of words** | **The commands the prompt answers** (0.189.9, and `55` since 0.190.281 with `rotate`), the same ones the kernel reads at `help` and in the text line, because a page that lists them and the prompt cannot contradict each other. It is what the command selector of the `shell` app uses, which puts one row per word and leaves the chosen one in the prompt line **without sending it** |
| `sys.stats([<word>])` | **a table of words** or **five numbers**, or `nil, error` | **The system counters, for a page** (0.189.108, the owner: *"if possible take the timings of the lua apps from the statistics, so one can judge which is the magic number and which values are safe for both systems"*): with no arguments, **the words of the counters this build has** (`kernel.loop`, `lua.run`, `lua.own`, `lua.call`, `glass.flush`, `sd.read`…), so a page lists what there is and does not copy the list; with one word, **the calls and the microseconds** of that counter (two integers), and `nil` for a word that is no counter. **And since 0.192.36, behind them, the shortest, the longest and when it was the last one** (three more integers: microseconds, microseconds and milliseconds since the last `stats reset`), which are the three columns of the table that were not there: one who takes two values stays the same, because Lua throws away what nobody collects. **What a page wants is the average and not the total**: `us / calls` is what one turn of the system costs, a `lua.run` between the kernel's turns is what Lua is in there, and `lua.call` is the price of a call from an app to the system (docs/30, docs/75, docs/95) |
| `sys.settings()` | **a table of twelve fields** or `nil, error` | **The system settings, read by an app** (0.189.13): the same as `cfg` prints at the prompt, because a page that has to obey a switch cannot invent it. The fields are `unit` (the unit where the apps live: `sd`, `littlefs` or empty), `keyboard`, `boot` (the boot image), `home` (the app that comes out with the board, or empty), **`settings_app`** (the app that the panel's settings button opens, or empty; 0.189.109), `week` (`monday`/`sunday`), `tz` (the offset written as the prompt does, `+01:00`), `dst` and **`sort_by_usage`** (booleans), `turn` (the Lua instructions one turn is worth) and **`cursor`** (the cursor blink, in milliseconds; 0.189.106). **It is read-only**: the one that writes a setting is `cfg`, and the preferences are the person's —an app that needs a switch of its own keeps it in its own session (docs/30, docs/75)—. A system that does not know (or that does not have the store) answers `nil, E_UNSUPPORTED` or `nil, E_UNAVAIL`, and a page that tolerates it stays with the order and the values it had. The first reader is `home_eink`, which draws the grid from most used to least when `sort_by_usage` is true (docs/40) |

## `sys.name()`: the name of this board (1.1.0)

The same one the Bluetooth keyboard uses —`lunokOS-A1B2`, from the last two bytes of the eFuse— and **without Bluetooth in the middle**:
a build that does not carry the radio has no `bt` table and does have a name. It is what a camera announces and what is read in the URL
(docs/47).

## The `state` session: the view as the person left it (0.189.12)

**Every app that has a page has a session named `state`, and what is in it is the shape of the view and nothing more.** It is
what makes it possible for an app to be closed —or for a person to leave for a sub-view and come back half an hour later, or for the board
to power off— and for the page to come back **exactly as it was left**: the widget that had the circle, the page of a list, the
chosen tab, the ticked boxes, what is written in the boxes and how far a long box was scrolled.

**They are not preferences.** A preference is a decision of the person about how they want the app —the theme, the unit, the language,
the order of the elements— and it lives in `/cfg` or in the app's data file (`fs.data`), not here. The rule, in one line: **if
the app can decide it on its own and the person would not miss it, it is shape; if the person chooses it and wants it to last, it is a
preference.** A dark theme is a preference even if it changes the view; the tab where they were is shape.
### The block and the format

`sys.session('state', 1024)` —**one kilobyte is plenty**: eighty lines of forty characters— and a text format with
**one thing per line**, which is what makes it readable with a `hexdump` and able to survive a version of the app:

| Line | What it says |
|---|---|
| `v1` | **the first line is the format version** (see “when the view changes shape”) |
| `focus=<name>` | the widget that had the ring, by the **name the app gives it** and not by its number |
| `page=<n>` | the page of a `ui.list` or of a `ui.icon_grid` |
| `tab=<n>` | the tab of a `ui.tabs` |
| `scroll=<n>` | the first visible row of a `ui.textbox_multiline` or of a long list |
| `marked=<n>` | the chosen row of a list, when the choice is part of the view |
| `check:<name>=0\|1` | a checkbox |
| `text:<name>=<text>` | the content of a box, with `\n` and `\\` escaped |

**And a list of things is saved by repeating the key** (0.189.165): the calculator keeps the history of the operations there with one
line `h=<what was done>` per operation —`h=2 + 3 = 5`—, from the oldest to the newest, and the one that does not fit is the first one
to go. It is the same one-thing-per-line format, and it holds for a list that cannot be named (`focus`, `page`) because every
entry is a different thing and not a value of the page. **It does not carry the `text:` escapes** and it must not: a line
of the calculator can only have digits, the four signs, a dot, a space, an `=` and the `e` of an exponent.

**The code that saves and restores is the same in all the apps** and is copied whole: it is not something every app can
invent on its own, because an app that does it its own way is an app where the format changes without anybody seeing it.

**And the name of the document the app has open is not shape** (0.192.56, the owner: *"Paint must remember the image it is painting
with session status"*): the `state` is erased on every real boot, so a page that read the path of its
document there would always come back to the default one —Paint saved the drawing to its file and on coming back opened the draft of
another drawing, which is what was seen—. What has to be remembered about a document goes in **a session of its own**, with its own
key and its own bytes (`sys.session('status', 256)` and the path inside), which is what the kernel saves to the card before
powering off and reads again when the app boots. **And what is a draft is not saved there as if it were a name**: `''` means the
person has not named it yet, and that is what makes the following `Save` ask where it goes again.

**A step back is also a session and not a stack** (0.192.56): Paint saves **a capture of the paper** before painting a
stroke in a block the size of the paper (`sys.session('undo', …)`) and gives it back with a `blit`. Two captures would be one hundred
and eighty kilobytes more for a drawing, so what there is is **a single step**, and the block is thrown away with
`sys.session_destroy('undo')` when the page leaves —a block that lives is written to the card at every pause— (docs/75).

```lua
-- The state of this page, and the pair that writes it and reads it. **Copy this block into the app** and change
-- `kLayout`: it is the same in every app because "which control had the ring" is the same question everywhere
-- (docs/30, docs/45).
local kStateBytes = 1024
local kLayout = 'v1'   -- bumped when a control is renamed or the page changes shape

local state = nil      -- the block: asked once and kept for the life of the app
local function the_state()
  if state == nil then
    local block = sys.session('state', kStateBytes)
    if block == nil then return nil end
    state = block
  end
  return state
end

local function escape(text)
  return (tostring(text or ''):gsub('\\', '\\\\'):gsub('\n', '\\n'))
end

local function unescape(text)
  -- **A Lua pattern does not escape with a backslash** —`%` is its escape— so one `\\` in the literal is one
  -- backslash in the text, and `\\(.)` would be asking for two of them (found by running this very snippet, 0.189.12).
  return (text:gsub('\\(.)', function(c) return (c == 'n') and '\n' or c end))
end

-- **What the page is now**, one line per thing: the four numbers, the checkboxes and the boxes.
local function save_state(now)
  local block = the_state()
  if block == nil then return false end
  local lines = { kLayout }
  for _, key in ipairs({ 'focus', 'page', 'tab', 'scroll', 'marked' }) do
    if now[key] ~= nil then lines[#lines + 1] = key .. '=' .. tostring(now[key]) end
  end
  for name, value in pairs(now.check or {}) do
    lines[#lines + 1] = 'check:' .. name .. '=' .. (value and '1' or '0')
  end
  for name, value in pairs(now.text or {}) do
    lines[#lines + 1] = 'text:' .. name .. '=' .. escape(value)
  end
  block:clear()
  block:write(0, table.concat(lines, '\n'))
  return true
end

-- **What the page was**: `nil` when there is nothing to read back, or when the state is of another shape —a state that is
-- not this page's is worse than no state, because it would put the ring on a control that no longer exists.
local function load_state()
  local block = the_state()
  if block == nil then return nil end
  local body = block:read(0, kStateBytes) or ''
  -- **The block is one thousand and twenty-four bytes and what is written into it is shorter** (0.189.52): what is behind it is the zero
  -- the kernel filled the block with, and a line with zeros behind it is no value —`tonumber` takes `nil` out of it and a name
  -- stops being the name—, so the text ends at the first mark of zero. **This hole made no app come back
  -- where it was**: the block was read as if it were the page, but the last line was worth nothing or was worth zero.
  local zero = body:find('\0', 1, true)
  if zero ~= nil then body = body:sub(1, zero - 1) end
  local now = { check = {}, text = {} }
  local first = true
  for line in body:gmatch('[^\n]+') do
    if first then
      first = false
      if line ~= kLayout then return nil end
    elseif line:sub(1, 6) == 'check:' then
      local name, value = line:match('^check:([^=]+)=(%d)$')
      if name ~= nil then now.check[name] = (value == '1') end
    elseif line:sub(1, 5) == 'text:' then
      local name, value = line:match('^text:([^=]+)=(.*)$')
      if name ~= nil then now.text[name] = unescape(value) end
    else
      local key, value = line:match('^([%w_]+)=(.*)$')
      if key ~= nil then now[key] = value end
    end
  end
  -- **A block without even the shape line is not an empty state, it is a block that is not this page's**: an empty session
  -- reads as nothing, so an app that is opened for the first time builds its page and decides everything itself.
  if first then return nil end
  return now
end
```

- **The numbers come back as text** (`now.page` is `"2"`): the app does `tonumber` and **clamps** the value before using it
  (`math.min(math.max(1, page), #pages)`), because a list that has three pages today and had five yesterday cannot
  leave the page on one that does not exist.
- **The text ends at the first zero mark** (0.189.52): `read(0, 1024)` returns the whole block and what has been written
  is shorter, so what is behind it is the zero the block was made with —and the one of the page that was longer before—.
  Without cutting there, the last line arrives with zeros behind it and is worth nothing: `tonumber` gets `nil` out of it and a name stops being
  the name. **It is the hole that made none of the apps that already had the block come back where it was**, and the piece of `load_state` that
  closes it is part of the code that is copied.
- **The focus goes by the name and not by the number**: the names are the app's (`'ok'`, `'search'`, `'tab-settings'`) and the number of a
  widget is a hole in the canvas table that changes when the page is made again.
- **A `nil` from `sys.session` is no error**: it means there has been no room for the block and the app goes without a memory.
- **And a function saved before its declaration is a global that does not exist** (0.1.11): `local function cellAt(...)`
  only makes a `local` on the line where it is, so a `save_state` written **further up** in the file and that calls `cellAt` is
  compiled as a `GETGLOBAL` and what it finds is `nil` — “attempt to call a nil value (global 'cellAt')” every time that path
  opens, and the path is the one an alarm uses—. What is declared before is **the name** (`local cellAt` at the top), and the
  real declaration further down assigns to it (`cellAt = function(...)`), or the `local` below would shade the name again. Tetris
  suffered it from 1.0.7 to 0.1.11: the demonstration that an alarm sets aside blew up and what stayed on the screen was
  the error page.
- **And the block does not survive a real boot** (0.189.167): the system throws the `state` of every app away as it boots, so
  a page never comes back to the shape of yesterday —a tab, a page of a list, a ring—, which is what an app does
  when it changes shape and the old shape no longer means anything. **It is the `state` and not everything**: the own keys (`apps`, `index`…) and what
  the app has in `fs.data` stay. **And coming back from a deep sleep is not a real boot** (0.189.176, the owner: *"On
  coming back from a deep sleep you must not erase the state sessions"*): there the `state` stays, because the board comes back to the page
  it had and `restore_session` rebuilds it with what was on the disk.

### When it is saved and when it is read

| Moment | What is done |
|---|---|
| **When building the page** (`build()`) | the block is read **before** placing anything, and the page is made with the tab, the page and the focus it says |
| **Every time the shape changes** | it is saved: a chosen tab, a page turned, a checkbox pressed, a letter typed, a row marked. **Writing to the block is copying a kilobyte to the PSRAM**, not a write to the disk: it costs what a line of text costs |
| **Before leaving for a sub-view** | it is saved, and the sub-view that comes back reads it and leaves the page as it was |
| **`on_pause`, `on_save` and `on_close`** | the three doors the shell calls when the app ends (docs/40): it is saved here **too**, because an app may not have seen the closing coming |
| **Powering off or restarting the board** | it is not the app's business: the kernel saves all the blocks before folding (0.189.11, docs/75) |
| **Booting the board** | **the `state` of all the apps is erased** (0.189.167, the owner: *"the session state of all the apps must be erased when the system starts"*): the shape of a page is the one of a run and a boot starts from the beginning. What an app remembers **within** the same run is not touched —the block is saved when the app ends and read again when it opens—, and the other keys (`apps`, `index`…) neither: the kernel forgets this one and only this one (`session::forget_key("state")`, the same door as `sessions destroy state`) |
| **Coming back from a deep sleep** | **nothing is erased** (0.189.176, the owner: *"On coming back from a deep sleep you must not erase the state sessions"*): a deep sleep is not a run that ends —the board goes down with the page of a person and comes back to it, and the `state` on the disk is what makes `restore_session` make it again as it was—. What tells the two boots apart is the mark the sleep leaves in the store (`power::coming_back_from_a_sleep`), and it is consumed by the one that reads it: the next boot does start from the beginning |

### When the view changes shape

The first line is the shape, and **when an app changes the name of a widget, removes one or adds a new one, `kLayout` goes up
a number** (`v1` → `v2`). The state from before is thrown away and the page starts like a new app: it is better than a ring on a
widget that does not exist or a checkbox that is named like something else. **And it is not migrated**: migrating a shape of the view
from one version to another is code nobody will look at again.

### What is **not** in there

- **Preferences**: the theme, the unit, the language, the order, the font size chosen by the person → `/cfg` or
  `fs.data` (docs/40, docs/70).
- **The app's documents and data**: the 2048 game, the open book, the notes → its file with `fs.data`.
  The *position* where the book was is shape; the book is data.
- **What the app builds again by reading the disk** (a cache, a list of files): that is another session, with its
  own key (`apps`, `index`…), not `state`.
- **Nothing of the hardware or of the person**: neither the battery, nor the time, nor the name.

**And a page that draws something expensive to make draws it again from a copy** (0.189.26): the font gallery
(`fonts`) saves **a sample of every face per session** —the font's name drawn with its own font— and the
title of the row is a `cv:blit` of that block and not a font composed at every open. **And only the ones of the page that is seen**
(0.189.30, the owner: *"Load from the sessions only the fonts you need for this page … Do not load them
all at once"*): the rows are made empty and the title is asked for when the row is on the screen and when a page turns, so
a shelf of nine faces does not open nine faces to show three. The key of a session is fifteen
bytes and a file name is longer, so the key is a hash of the name (`s1a2b3c4`) and **the header of the block says which
file and which size it is**: a name that fell on the same key is seen in the header and a face that has changed is
drawn again. It is the same pattern as the launcher's icon cache, with its version number in the header
(docs/75).

### Why a session and not a file

Because the block lives in the PSRAM while the app runs —saving to it is a copy, and a page that turns every two hundred
milliseconds does not touch the card— and **the kernel does the disk** when it is due: on closing the app, when memory runs short and before
powering off (0.189.7 and 0.189.11, docs/75). A file of its own would be the same with half the guarantees, and the day the
allocator runs short the cache of the file could not be given back. And it can be erased with one command: `sessions destroy [<id>
[<key>]]` or `sys.session_destroy(key)` from inside the app (docs/75).

## A session of the shell (0.159.0)

**The shell belongs to the system and not to the thread** where it happens to speak. `sys.shell()` asks for a session and returns an object
with the three pipes of one —`stdin`, `stdout` and `stderr`—, and the shell underneath is the same one that serves the
prompt: the line written to the first is a command the system executes, what it answers comes out through the second and what
it complains about through the third. With no console in the middle, **no prompt and no echo**: a pipe is not a terminal, and what
the app reads is what the command has said and nothing more (docs/75).

```lua
local sh = sys.shell()
if sh == nil then
  console.print('no session')
  return
end

sh.stdin:write('version\n')          -- one command per line, as at the prompt
local said = sh.stdout:read()        -- what it has answered (a string; empty means nothing yet)
sh.stdin:write('no_existeix\n')
local why = sh.stderr:read()         -- what it has complained, on its side
sh:close()                           -- or write 'exit\n' to stdin, which is how a shell is left
```

- **`stdin:write(text)`** → `true` if the shell has taken it. A line ends with `\n`; a `\r` is ignored, because a
  terminal sends two of them and a pipe one. A line of more than **127 bytes** is refused and it is said through `stderr`.
- **`stdout:read([max])`** and **`stderr:read([max])`** → what is there right now, up to the maximum (1 024 B as a
  ceiling); an empty string is an empty pipe and not the end of anything.
- **`sh:dropped()`** → how many bytes have been lost because nobody was reading. It is the number that says an app has
  run short of reading; **the shell never stops for a full pipe**.
- **`sh:close()`** or an `exit`/`logout` on `stdin`: the session ends and the pipes are given back. `__gc` does it
  too if the app forgets.
- **`lua` cannot be asked for from a session**: the interpreter is the console prompt's and draws a view of its own; the
  shell says so and does not do it. `run` neither, because an app is already in the foreground when it asks for the session.
- **What it costs**: 1 024 B of answers and 256 B of complaints **asked from the heap** while the session lives, and nothing when it is
  closed. **One session at a time**: the second one gets `E_BUSY` with the reason, and not a queue nobody empties (docs/75).

### The shell executes no command: the system thread does them (0.190.245)

The owner: *"the app goes on its execution thread and the shell terminal on the serial port goes on another. That is why every execution with "run ...." or "command"
has to be executed on the system thread"*. On the board the shell lives in **a task of its own** (docs/50) and the screen, the interpreter and the app are the **turn's**,
so the shell **reads, echoes and nothing more**: the line a person has finished —the one of the terminal or the one of the byte path— is left in
`kernel/orders` and the turn executes it at the beginning of the next lap with the same `execute` as always. There is no command done
outside the system thread, neither `run`, nor `kill`, nor `splash`, nor `panel`.

- **The queue is of four lines of one hundred and twenty-eight bytes**, with a **mutex**, and what does not fit is refused out loud: a command lost in
  silence would be a key that has done nothing.
- **`kill`** is the command that was missing: it closes the app that is in the foreground, and with no app it says there is none.
- **And every boot goes through a single door** (0.190.251): `shell::start_a_page(AStart)`, with named fields (`id`, `path`, `card`,
  `come_back`, `wash`, `alarm`, `late_ms`). **`wash`** (0.190.294, the owner: *"the screen is left dirty with the sleep drawing and it stays when coming back
  home… add a bool parameter to clean before coming back to the app (false by default)"*) is what makes the system wash **the whole view
  with a `gc16` before the app draws anything**: the first page of an app paints only its damage, and the ink of the sleep drawing stayed
  in the holes. The sleep path sets it and, by default, it is false. The ten doors that boot a page —the person, the launcher, the clock, the lock, the memory and an app
  that asks for another one— say what they want instead of passing six positional booleans, which is what made the `home` command show the
  card that the boot took away from it (docs/40).
- **`run <another one>` still closes the app that is in the foreground**: one app on the screen at a time, and that is not changed by whoever executes the command. What
  changes is that now it is the turn that executes it, so `run` cannot leave the screen half done (docs/50).
- **On the PC there is no queue in practice** (`pal::tasks_are_here` says no): the turn serves the console itself and empties the queue within
  the same turn, which is what the suite and the emulator expect (docs/85).

### The home page is a command (0.190.247)

The owner: *"See how easy you are!, shell does "run home_eink &" right on entering and job done!"*. Until today `kernel::boot` called `shell::start_app`
and the system page —with its first drawing, which on a T5S3 is hundreds of milliseconds per page— happened **inside the boot**.
Now the same happens as with any other command: `shell::ask_for_the_home_app()` writes `home` to `kernel/orders` and the
turn executes it on the first turn.

- **The `home` command and not a `run … &`** (0.190.249): the boot page **wants no card** —the screen already has the boot image— and `run`
  has no way of saying so, so `home` boots the app from `cfg home` without a card and behind the prompt. It is a word the
  tabulator already offered and that had no hand to answer it, and now it has one.
- **`&` because the wire is the person's**: the app is on the screen and the prompt is alive, which is what was wanted. An app that asks for another one from
  the launcher **is still of the background** (0.160.0), so the behaviour is the same for everything booted from there.
- **The console travels with the chain, and that is the rule** (0.190.278, the owner: *"I want the apps to inherit the state of the terminal. If I close or go to
  home or go back… If I have booted with an app in the terminal foreground everything in the foreground. If I do it with a detached app its children
  must be too. The home app boots as detached the first time"*). Every page that boots keeps the console of the one there was:
  `app.run`, the return when an app has ended or has been closed, the home page coming back, an alarm that comes up, the house key of the
  panel, the lock and the waking up. What decides is **who has booted the first step**: the boot boots the house **behind the prompt**
  (`Wire::kDetached`) and everything hanging from it is of the background; a `run x` written at the prompt boots **in the foreground** (`Wire::kAttached`) and everything hanging
  from it is of the wire, home included.
- **Why it had to be said twice** (0.190.276 and 0.190.278): the first version made the home page **always** of the background, and
  that closed the hole (closing an app with the cross or with the pinch left the launcher with the wire in its hand: *"the shell loses control of the
  serial and the program log is seen"*) but left the owner with no way of seeing his own page on the wire —*"if now the home app
  always boots detached from the serial, how do I debug it then?"*—. Today's rule has no exceptions per app and does have a single place where it is said:
  `AStart::wire`, which the single door reads (`kOfThePageBefore` inherits, `kAttached` and `kDetached` say it). `close_app` leaves the state of the
  page that leaves in `g_was_detached`, which is what the ones that arrive inherit when there is none in the foreground (docs/30, docs/50).
- **An attached app is no prison**: `␛` three times and `!!exit` still close what is in the foreground even if the wire is its,
  and the prompt comes back right after (docs/30). **If the app does not read the console, the way out is `kill`** (1.1.20): that app receives no bytes and the
  emergency path is the system's —the lines belong to the person again, `kill` closes the page and `reboot` the board—.
- **What is left behind**: the error image (`splash::kOops`) of a board that does not find its app; what says it now is the `run` itself
  on the wire, which is a more precise answer and not an image (docs/50).
- **The lock page does not change**: `device_lock` asks for it itself when it opens (`cfg home`), as always (docs/40, docs/60).
- **And a board can fix its own** (1.1.22, the owner: *"the camera_on_demand app has to be the HOME boot app on the camera-f board"*):
  `-DLUNOK_HOME_FIXED=1` makes the build's serial name **override the memory** —the `cfg/home` key is not read—, and `cfg home`
  refuses the change saying so (`cfg: this board starts camera_on_demand and its store is not asked (LUNOK_HOME_FIXED)`). It is for a
  board that is born to do one single thing and that has nobody to write it a command: the TimerCamera-F has booted more than once at
  the prompt with the memory of a previous life. The other boards do not have it and `cfg home` rules as always.
- **A saved name that this board does not have is no page** (1.1.19): `LUNOK_HOME_APP` is **the serial name** of every board and the
  memory (`cfg home`) replaces it for ever when a person chooses one ([cfg.cpp:655](../lib/kernel/src/cfg.cpp)) — so
  a board that has changed job, or that has been left with the name of an app that lived on the card and the card is not there, booted
  with a line in the log and the prompt, which on a board without a wire is a screen without a page. Now `shell::the_home_that_opens()` is
  the only answer: the saved name if it is an app of this board, and if not **the build's serial name**, with a warning
  (`[W][HOME] *about is not on this board; the page of the start is home_eink`). **The memory is not rewritten**: the person's name
  rules again the day their app is there again, and a board that does not have even its serial name stays without a page as always.
## The `shell` app: the terminal with tabs (0.162.0, the menus since 0.189.29)

**`apps/shell` is the system shell on the screen and not a second implementation**: every tab is a
session of `sys.shell()` and the app only plays the page. The composition is that of a terminal —**the menu
bar at the top, the tabs below and the black box with white font** for the rest—, and that is why it does not
look like any other document of the system: here one does not read, here one writes.

| The piece | What it does |
|---|---|
| `ui.menu_bar` with **File** and **Commands** | the menus are **the system's** (0.189.29, the owner: *"it has to be with context menus like the editor. You have made a mess with buttons and extra views. Use UIControls whenever you can"*): `File` has `New session`, `Rename session`, `Close session` and `Close others` —the two closing ones with `enabled = false` when they cannot be done— and `Commands` has **the themes** |
| `ui.menu` per theme | **the list of commands does not fit in one menu** (the kernel answers fifty of them and a `ui.menu` holds twelve), so `Commands` offers the themes —`Files`, `Disk`, `Apps`, `System`, `Power`, `Time`, `Network`, `Hardware` and `Other`— and a finger on a theme opens a card with its words. A word the kernel adds and the table does not know goes to `Other` and is not lost |
| `ui.tabs` with `closeable = (#tabs > 1)` | one tab per session. **The cross is there only when there is more than one**: the last one cannot be closed (the owner: *"It can close all of them but the last one"*), and the page does not allow it through `File` either. **A long touch on a tab asks for its name** in a system card (`Cancel` / `Name it`), and the name reaches the `state` block |
| `ui.textbox_multiline` with `color = 15`, `background = 0` and `blink = true` | the terminal sheet. **White font on black is a decision of the page**, and colour 0 does not mean “no colour” but black. `blink` is what makes the cursor be there with the keyboard lowered |
| `session.stdin:write` / `stdout:read` | what a person writes on the last line goes to the session; what the session answers is appended to the text of the tab |

- **The box takes keys always, and what falls before the prompt is put back** (0.189.29): the rule
  of “the box is read-only and the last line is not” was right as an idea and **could not be met**,
  because the system asks `readonly` and `keyboard` **at the moment of the touch** and the touch that had to
  move the cursor went to a box that said it took no keys: the band never came up (the owner:
  *"The keyboard does not work for it either, I press on the cursor and it does not unfold"*). Now `readonly` is false
  always and `on_the_line` **undoes** any edit that does not start with the text of the tab and the prompt.
- **A line that ends in a line break is a command** and leaves the sheet: the shell is the one that echoed it, and
  the answer comes back through `stdout` like all the rest. A line that does not end in a break stays on the
  page, which is what a terminal does while one types.
- **The cross is a promise**: `on_close` calls `session:close()` before taking the tab away. A
  tab that leaves with the session open leaves a session nobody reads (and the second session
  gets `E_BUSY`, so the page would be left with no possible new tab).
- **The ink is the exact one** (0.189.29, the owner: *"The app must refresh as little as possible. Only the areas
  affected and with the right ink quality (the exact and necessary one to cover what is there)"*): the
  widgets are made **once** and `layout()` places them again when the view changes (the keyboard
  band, the whole screen), instead of freeing them and making them again at every change; a line that
  arrives is a `du` of the box —it writes over what is there without blinking— and a page that has not
  changed pays no ink.
- **And the view is remembered** (0.189.29): `state` saves `tabs`, `tab` and a `text:t<n>`/`text:l<n>` per
  tab —the title and **the last lines** of the terminal—, and the second open comes back with the same
  tabs, the same names and the same tab in the foreground. **The session does not come back** —a pipe of an app
  that has gone is nobody's pipe— and what comes back is what a person reads: their piece of
  scrollback with new sessions below it (docs/45).

## Knowing where it runs

An app can end up running on a board it has never seen. `sys.board` is the only thing that tells it
where it is, and it is **the name the board has in `platformio.ini`** (`board = m5stack-atom`), not any alias
invented by the system. On the PC there is no board and no `board =` line, and the way of not inventing
any name is to say which model the emulator plays: `sys.board` answers that model (the ATOM if nothing is said) and
`sys.emulator` says, apart, that the hardware underneath is fake.

| `sys.board` | What there is | What there is not |
|---|---|---|
| `m5stack-atom` | console, LittleFS, NVS, Wi-Fi radio with TLS, provisioning, sleep, one light, one button, one Grove I2C port | screen, battery, keyboard, SD card, inertial sensor |
| `m5stack-atom-matrix` | the same, with **twenty-five lights** and an **inertial sensor** | the same as the Lite |
| `m5stack-paper` | the same as the Lite as far as the chip goes (console, disk, NVS, radio with TLS, provisioning, sleep), with **three keys**, an **SD card** in the slot (at `/sd`) and no light at all | screen, battery, touch and sensor, yet (docs/90) |
| `ttgo-t-koala` | the same as the Lite as far as the chip goes, with **4 MB of mapped PSRAM** (8 MB on the chip), an **SD card** at `/sd` and a **green LED** on GPIO5 | screen, touch, sensor, keys, battery indicator and powering off, yet (docs/50, docs/95) |
| `lilygo-t5s3-epaper-pro` | the same as the Lite as far as the chip goes, with **one button** —the one of the expander, on the right face—, an **SD card** at `/sd`, screen, touch and **one light**: the **backlight of the screen**, which is asked for like any other (docs/50) | inertial sensor and battery indicator, yet |

On the PC the table of a model is the one of the board **with the fake pieces on top** (docs/85): the emulator has the
dial of keys, the panel and the sensor at the same time because what is not there cannot be tested. This is where
`sys.emulator` comes in, which is **true only on the PC** and is not the same as asking `sys.board == "emulator"`
(which never happens any more): the name says where you are, the boolean says that the hardware is fake.

How it has to be used: **look first and decide after**, never assume. An app that draws on a
screen that may not be there:

```lua
if sys.board == "m5stack-atom" then
  -- the path meant for this board
elseif sys.emulator then
  -- on the PC there is no real hardware: the logic is tried and that is all
end
```

Two rules:

- **The coarse check is the name of the board; the fine one is `sys.caps()`**, which says what this board really
  has. The name serves for the cases where **the way** of using the hardware changes,
  not only whether it is there or not.
- **An unknown name cannot be ignored.** If `sys.board` is none of the ones the app understands, it says so and
  exits; it does not stay testing hardware blindly.

### The API is the same on all the boards, and it is the call that says no (0.190.183)

The owner: *"Leave lua as it is, just return that it is not possible. The API should be the same for all, otherwise what is the point?"*. Until
0.190.182 the tables of the page —`ui`, `canvas`, `keyboard`, `font`, `epub` and `term`— **did not exist** on a board without a screen, because their
code was not compiled (0.179.9). What an app saw was:

```lua
attempt to index a nil value (global 'ui')
```

and that is a lie about the API: it says “this function is not of this system” when what happens is “this board cannot do it”. **Now the
tables are there on all the boards and the call answers**:

```lua
local box, why = ui.label(120, 24)
-- box = nil, why = { code = 'E_UNSUPPORTED', message = 'this board has no display' }
```

So an app can be written once and check the answer, and it does not have to ask which board it is on before deciding whether the code
can exist. **`sys.caps().display` is still the way to know it before drawing anything** —asking is cheaper than trying—, but it is no
longer the only door: a call that cannot be made returns `nil, error` like any other.

**What is still not compiled is the hardware**: the whole page of the kernel (`ui.cpp`, `font.cpp`, `book.cpp`, `splash.cpp`,
`display.cpp`, `bar.cpp`, `touch.cpp`) and the libraries that support them (`epub`, `zip`, `inflate`, `ttf`, `img`) are left out of the build
with a `LUNOK_GLASS 0`, and `no_glass.cpp` answers the same symbols with a short answer. What changes is the **Lua bridge**, which is the
same everywhere: 79 KB of code and 840 B of RAM on the ATOM, which is the price of having a single API (docs/50, docs/75).

**And the QR is not included** (the owner: *"I would not get rid of qr if you have the possibility of generating an ASCII text"*): `qr.encode` returns `modules`, the
matrix of modules, so a board without a screen can print it in text through the serial port or on a page of a SoftAP.

## `apps`

**The door of the apps, for a launcher** (0.153.0, and 0.154.0 with the names and the manifest separated). The system is the one that
knows what is on the disk —`/apps` is the door of `kernel::apps`, with the two disks together (docs/40)—, and an app that read it
by walking `/apps` would be a second reader of the same file.

| Call | Returns | Notes |
|---|---|---|
| `apps.list()` | table of strings | **The names of the door and nothing more**: one `id` per app, in the order the disk gives them. **It opens no manifest**, so it is what a launcher can show at once —the name with a generic icon— and what arrives before the disk produces anything |
| `apps.opener(name)` | `id, switches` or `nil, error` | **Who opens a file, asked to the manifests** (0.190.257): the `id` of the app that says it opens the extension of `name` and the switches that app asks for when a browser hands it a file (`opensArgs`, which is how the `Editor` says `-ro` without the browser knowing what an editor is), or `nil` and the sentence that names the extension nobody wants. **The extension is read from the last dot and in lower case**, so a card written on a computer (`FOTO.PNG`) is the same kind of file here as there; **the first app that asks for it wins**, in the order of the door, because two apps that open `.txt` is a decision somebody took by putting the one they wanted first; and **a hidden name has no opener on purpose**: the `.foto.png.cache.ics` next to a photo is a thumbnail and opening it would be offering the cache as if it were the file. It is the question of the old `paperos.opener` and it lives in the system for the same reason as `apps.info`: the manifests are the door's, and a second reader is the one that gets it wrong (docs/40, docs/45) |
| `apps.judge(text[, id])` | `true` or `false, why` | **Whether this board can run a manifest that is not on the disk** (1.0.5): the whole text of a `manifest.json` goes through the same reader and the same three checks as an app of `/apps` —the boards, the tables and the hardware—, and what it returns is the system's answer and not a second opinion. The store is the one that uses it before installing anything (docs/40, docs/41) |
| `apps.info(id)` | table or `nil, error` | **The manifest of that app**, read when the app asks for it: `{id, title, icon, version, launcher, card, works_here}`. `icon` is **the path the disk answers** (`/apps/<id>/res/icon.png`), or `""` if the manifest does not name any; `version` is the `"version"` of the manifest as it is written (`"0.2.0"`), or `""` if it carries none (0.189.22: it is the number that lets a launcher know that the cell it has kept is from an older app); `launcher` is the `"launcher": true`; `card` says which disk it has come from and `works_here` whether this board can boot it. The no says why (`E_INVAL`): a name the door does not have, or a manifest this system does not read; **and since 1.0.5 it carries `why` (the sentence when it does not run here), `needs` and `permissions` of the manifest and the rest of the record** (`boards`, `author`, `entry`, `description`), so that no detail page has to open the manifest again. **And since 1.0.10, `optional`**: the hardware the page takes advantage of if the board has it and on which it does not depend —the receiver of the map—, which is no reason for `works_here` to say no (docs/40) |

**Why they are two calls and not one** (0.154.0): a page that waits for all the manifests and all the images before
showing anything arrives late, and a slow app or a broken manifest stops the others. With the two, the launcher draws
the names at once and goes asking for the manifest of one app per turn: every cell goes from the name of the disk and a letter to the icon and
the real name, and the ones that cannot be read stay with what is known about them.

**What is not there**: the apps of another board **come out in the list** (an app that is there and cannot be booted is something
a person has to be able to see and understand, and `apps.info` says it with `works_here`), and the app that is a launcher **comes out**
with `launcher` at `true`: the filter belongs to whoever draws the grid, not to the door. `home_eink` is the launcher of this
system and is the first client of these two calls.

**And the launcher does not make all of them every time** (0.179.0): `home_eink` keeps the manifests and the icons already decoded
in a **session memory** (`sys.session('apps', …)`, below) and, when it comes back —which on a three-key board is every
time an app ends—, the page is whole **on the first turn**: the log says `home: cache warm, 10 apps, 9 pictures` and there
is no `home: app` at all, because the queue of manifests is empty and every icon is a `cv:blit` of a block and not a read nor a
decoding.

**And the door is asked after the page, not before** (0.179.1): with a warm block the launcher draws the grid
**without reading anything** and it is the **next turn** that asks `apps.list()`; if the list is the one of the page nothing happens, and if
an app has been installed or uninstalled in this session the page is made again with the list of the door and only the manifest of
the new ones is asked. The log of a return says, in this order, `home: cache warm, …`, `home: 10 cells`
—the page, from the block—, `home: 10 ids: …` —the door, which agrees— and no `home: app`; and the one of an installed app
says `home: 11 ids`, `home: 11 cells` and `home: app newone` (measured on the emulator with a folder put on the card
while it was running).

**And what the page would not draw does not count as a change** (0.189.19): the door lists the app that needs another board
and the one that is another launcher, and the page draws neither. Finding it out one turn later, in the queue, made
**another whole page** for a cell that was never there, and it happened **on every boot**, because the block only keeps
what the page has drawn and the door always answers one more. Measured: the launcher painted the screen **three times**
on coming back (`gc16` of the page of the block, `gl16` of the list of the door and `gl16` without the app that does not run here); now the
filter is done **before comparing**, with **one manifest read per id the page did not know** —the same one the queue
would have paid one by one—, and the page that does not change **is not made again**: a single paint.

**And a version short is a cell that lies** (0.189.22, the owner: *"If you have an app in a previous version you must
discard the entry of that app from the cache of the "apps" session to refresh the icon and the version number"*): the block
keeps the **version** of every app in addition to the title, the icon and the number of the drawing, and on coming back the launcher **checks one
app per turn** against the disk —not all at once: the same rhythm with which the manifests arrive when the cache is cold, and the
page is already on the screen—. When the number has changed, the cell is painted again with the **icon from the disk** and the **new title**,
its drawing is saved again **at the same number** (the app is the same app) and the block is left with today's version; the log
says `home: alpha is 0.2.0 (was 0.1.0), the picture is read again`. A manifest that cannot be read today **does not erase** what
there was, and an empty version in the manifest also counts as a change (an app with no number is not an app that has not
changed). Since the registry was born without this field, the block now carries the `HEC3` mark (0.190.279, and before `HEC2` for
this same reason): the first boot after a format change is a cold cache and that is all.

**And the registry says the icon by the name inside and not by the whole path** (0.190.279): `apps.info` gives the absolute path
(`/apps/about/res/icon.png`) and thirty-one of the thirty-two apps on the disk say exactly `res/icon.png`, so the
block kept 802 B of the 1 697 of the list —almost half— repeating on every line the name of the app that is already next to it. Now
the field is empty when it is the default one, `-` when the manifest does not name any, and the path inside the app when it is another one: the
list goes down to 808 B with the thirty-two and what the block read is the same path the door would give (docs/40, docs/75).

**And the text has no ceiling** (0.190.279, the owner: *"It is assumed that there are no limits…"*): the list lives **at the end of the block** and the
header says its length, with the images in front and at fixed places —so a list that grows one day because of an app
installed does not cool a single pixel of the ones that were already there—. The budget is the block: if the list does not fit, the launcher
asks for a bigger one (`sys.session` lets a block grow) and, if the board cannot give it, writes the whole lines that
fit instead of writing nothing —which is what happened with the fixed window of 1 528 B there was since 0.179.0—.

**And a registry from the block is not a manifest** (0.189.28, and it is an error that was seen on the board): `reconcile` decides what
the grid has to have by asking `launcher` and `works_here`, and **what comes from the block only carries title, icon and version** —
with the two fields absent, all the apps of a warm page were read as “needs another board” and the grid was left with
zero cells (`12 ids`, twelve “needs another board”, `0 cells`). Now the registry says what the page really knows —**a
row of the block is a row this page drew**, and this page only draws what runs here— and the one that has
the last word is the **check of one version per turn**, which now also looks at `launcher` and `works_here`: an app that has
changed manifest leaves the grid and the page is made again (docs/40, docs/75).

**And when the list changes with the page on the screen, the system calls it** (0.189.23): `repo install <id>` and `apps remove
<id>` leave the change at the door of the apps —the number of the list goes up and the registry says `[I][APPS] the list changed
(install squares), generation 3`— and the kernel's loop delivers it, **between two turns**, to the app `cfg home` names, with
`on_event({kind = "apps", what = "install"|"remove", generation = n})`. **There is no notification**: the
system cannot draw inside an app (`ui.notification_bar` is a widget the page paints, not a channel), and what there
is is the same path as `on_alarm` and `on_light` —a global hook, called with the app's coroutine suspended, that **cannot
wait** and has to **mark and return**—. **The name of the installed app does not travel to the event**: the page asks for the
whole list again and the name was forty bytes of DRAM up (docs/75). The page does the work on its turn: `home_eink` puts a mark, asks
the door for the list again and adds or removes the cells that have changed, without making the whole grid again (docs/40, docs/75).
An app that does not declare `on_event` receives nothing and the log says so; an app that is not the one of `cfg home` neither, and it does not need to
receive it: it reads the list again when it boots.

## The usage count: `cfg sort` and the `usage` session (0.189.13, 0.189.14)

**A boolean of the system says whether the apps are shown from the most used to the least**, and the counter is **a session of a
page** and not a table of the kernel:

- **`cfg sort on|off`** (`true`/`false` and `yes`/`no` are the same thing) is the setting —the prompt has it in the list of
  commands of the README and its use comes out in `cfg`—, and **`sys.settings().sort_by_usage`** is how an app reads it. See the
  row of `sys.settings()` above.
- **The count lives in the `usage` session of the page that draws the grid** —today `home_eink`—, with **one line per
  app**: `id<TAB>count`. The keys of a session are the app's (docs/75), and the name `usage` is the part that is the system's: **the
  prompt reads it by the name of the key and not by the app's**, so a launcher that is named otherwise works
  the same (docs/40).
- **`apps` and the grid say the same**: the command reads **the same bytes** (`session::copy`, the memory if it is there and the
  file if not) and sorts them the same —from most used to least and the name as a tie-breaker—, and on top of that **says the number on every
  line** (`[3 uses]`) because a list in an order that is not explained looks shuffled. Zero uses is no error: it is what
  an app nobody has opened has, and it comes after the ones that do.
- **A count is not a preference and does not go to `state`**: what the person chooses is *whether* it is sorted (that is `cfg`), and the
  number is what the page has learned.

## `app`

| Call | Returns | Notes |
|---|---|---|
| `app.id` | string | The name of the app's directory |
| `app.args` | table or `nil` | `{path, ext, source}` when the app is opened to open a file, or when the prompt points it there: `run editor /data/editor/notes.txt` and a row of `Files` that chooses it are the same for the app —**and `open` is no command of this system**, even if that row named it: the one that opens a file is `apps.opener`, and the one that uses it is `Files` (0.192.28)—. **And since 0.200.54 there is `quiet`** when the screen still has the drawing of the page that comes back (the owner: *"the epub should not show anything and the user would not notice anything"*): a page an alarm window set aside comes back to a screen nobody has painted, and the app that knows it **must not present anything there** —what is there already is what has to stay—, so it composes and does `ui.forget_damage()` (docs/30, docs/60). **It is not `restore`**: a sleep leaves the sleep image on the screen and the page does have to be painted. **And it does not arrive when the screen had gone to sleep** (0.200.59): then the window has painted nothing and the counter has not moved, but what is on the screen is not the page and the system will wake it with a whole wash, so the return is painted like any other and `quiet` is not there. **Since 0.120.0 there is also `flags`** when the manifest declares `opensArgs`: the line of switches of the app (`-ro`), as it is written and without the system reading anything of it |
| `app.info()` | table | `{id, title, version, opens}` of the app: what the kernel keeps of it, **not** the whole manifest. **`opens` is the whole list** the manifest declares, with the names separated by spaces —`"txt md lua"`—; an app that opens none receives `""` (0.120.0) |
| `app.spawn(fn)` ⏳ | promise | Creates a task; the promise resolves with what `fn` returns |
| `app.exit([code])` | does not return | Closes the app; `code` defaults to `0`, and the shell says `app exit N` if it is not zero. **It can be called from anywhere**, also from the hook of a widget: the farewell is an intention and not an error, and the kernel's turn carries it out when the hook has returned (0.192.49; before, inside an `on_click`, the error was eaten by the hook and the app did not end) |
| `app.run(id[, back[, flags[, path]]])` | `true`, or `nil, error` | **Boots another app** (0.153.0): the app that is in the foreground closes with its farewells and the one of the `id` takes its place. It is **a wish and not an immediate change** —the one that asks is the same app the interpreter has below it, and closing it inside the call would destroy the state where the call runs—: the kernel carries it out at the end of the turn, and until then `app.run` has answered `true` and nothing has happened. **`back` is the return and is worth `true` if it is not said**: when the app that has been opened ends —or three keys close it— the one that asked comes back to the screen, which is what a launcher wants and the only way back on a three-key board. `app.run(id, false)` is a handover with no return. **The reason for the no is the system's**: the app that asks for itself, an `id` that is not on the disk and an app of another board are said with their `message` (`E_INVAL`), and nothing else happens. **`flags` are the switches of the app that is booted** (0.189.161) and arrive as `app.args.flags`, the same door as the `opensArgs` of a manifest; `app.run('appinfo', '-d battery')` is a second string and means the switches with the default return, and `app.args` is there even if the app receives no file. **And the fourth argument is the file** (0.190.257): `app.run('editor', true, nil, '/sd/notes.txt')` gives the app the path like the `run` of the prompt, and it reads it in `app.args.path`; it is the second half of `apps.opener`, because a browser that already knows who opens a file would have no way of giving it to it without this. A path that does not fit is refused with the reason and is not cut (docs/45, docs/70). **And the console travels with the app** (0.190.278): an app booted from one that has the wire keeps it, and one that comes from one that was in the background leaves the person there, whichever it is —the home page included— (docs/30) |
| `app.view()` | integer | **The view of an app, which is why it is the number of pages it has on top of the first one** (0.163.0): `0` is an app that has only one page, and it is what the system reads when a pinch asks to go back (see `app.view_push`) |
| `app.view_push()` | integer | **One page on top of the one there was** (0.163.0): an app that opens a detail on top of the list says so with this call, and returns the new number. It is the number that makes a pinch give the detail instead of closing the app |
| `app.view_pop()` | integer | **The page on top, gone back** (0.163.0): the same one the pinch lowers and the one a Back button lowers. It stays at zero and does not go below zero |
| `app.raise()` | — | Asks to come to the foreground (it only makes sense inside an alarm window) |
| `app.save(t)` ⏳ | — | Saves a small table to `/data/<id>/state.json` |
| `app.restore()` ⏳ | table or `nil` | Recovers what `app.save` saved |

Today there are `app.id`, `app.args`, `app.info()`, `app.exit` and `app.run`; the rest not yet, and calling them gives
“attempt to call a nil value”. Where they go: `app.save`/`app.restore` to **M4** (they need to write to the disk
and a JSON writer), and `app.spawn`/`app.raise` when an app asks for them. All of it is in
`docs/90`.

## `Promise`

| Call | Returns | Notes |
|---|---|---|
| `p:and_then(ok[, err])` | new promise | Chains: the return passes to the new promise (if it is a promise, it follows it) |
| `p:catch(err)` | new promise | Same as `and_then(nil, err)` |
| `p:finally(fn)` | new promise | Runs whatever happens and lets the original result through |
| `p:await()` | the value, or throws | **Only inside a task**; if not, `E_NOTASK` |
| `p:timeout(ms)` | new promise | It is rejected with `E_TIMEOUT` once the time has passed |
| `p.state` | `"pending"`, `"ok"`, `"err"` | A field, not a method |
| `Promise.all(list)` ⏳ | promise | Resolves with a table of results |
| `Promise.race(list)` ⏳ | promise | Resolves with the first one to finish |
| `Promise.resolve(v)` / `Promise.reject(e)` | promise | To make code uniform |
| `Promise.is(v)` | boolean | |

**It is not called `p:then`**: `then` is a reserved word of Lua and could only be called as
`p["then"](p, ...)`, which is a trap for whoever writes an app. The name is `and_then`.

## `console`

| Call | Returns | Notes |
|---|---|---|
| `console.write(s)` | bytes written | Synchronous, with a buffer |
| `console.print(...)` | — | The global `print` does the same |
| `console.flush()` ⏳ | — | Forces the output |
| `console.read_line()` | promise with the string without `\n` | One read at a time: the second one gives `E_BUSY` |
| `console.read(n)` ⏳ | string (up to `n` bytes) or `nil` | |
| `console.read_byte()` ⏳ | promise with the integer 0–255 | **The next byte of the keyboard**, without line and without echo: what an editor needs (0.65.0) |
| `console.raw([on])` | boolean | **The keyboard is the keyboard's and not the line's** (0.65.0): no echo, no editing and no translated CRLF; it is read with `console.read_byte`. With no argument it says how it is |
| `console.on_data(fn)` ⏳ | — | Push mode: `fn(chunk)` for every span that arrives |
| `console.is_foreground()` | boolean | `false` inside an alarm window |

**Today there are** `console.print`, `console.write`, `console.read_line`, `console.read_byte`, `console.raw` and
`console.is_foreground`.

### Raw mode: the keys and not the lines (0.65.0)

A prompt wants a line; **an editor wants the keys**. `console.raw(true)` changes what the keyboard is:

- **There is no echo and there is no editing**: backspace erases nothing and `Enter` ends nothing, because what
  arrives are bytes and what the app does with them is its own business.
- **The arrows arrive whole**: `ESC [ A` are three bytes the app reads as it likes, and the system does not
  eat them.
- **`console.read_byte()` is the path**: it returns a promise with the integer of the next byte. The bytes that arrive
  with nobody waiting for them **are kept in a queue of 256** and the next read finds them at once, which is
  what makes typing faster than the kernel's turn (docs/75).
- **The emergency exit is still the system's**: three ESC in a row close the app, but an arrow does not
  count as an ESC. A `:q!` of the editor is the normal door; the three ESC are the one for when the app does not listen.
- **`console.raw(false)` undoes it**, and what was in the queue is thrown away: half a line is no key and half
  a key is no line.

```lua
console.raw(true)
term.clear()
local b = console.read_byte():await()   -- 27 when ESC is pressed
if b ~= 27 then console.write(string.char(b)) end
console.raw(false)
```

This is what an app that wants the whole keyboard for itself does: `term` to draw and
`console.read_byte` to read (docs/85).
### While an app lives, the keyboard is its own

It is not a comfort: it is the contract. When an app boots, the shell **stops looking at what is
typed**; the bytes go to the app, which uses them for `console.read_line()` or for nothing. The
shell listens again when the app closes.

**With one exception, and it is the one that left the port dead** (1.1.20): if the app **is not reading the
console** —neither a `console.read_line()` waiting nor raw mode—, the bytes belong to the person again. Without this, an app without a
terminal (`camera_on_demand`, a clock, anything that only does its own job) took the lines to `finish_console_line`, which had nobody
to give them to and threw them away: the port echoed, printed the `lunok>` and **executed nothing** — neither an `ls` nor a `reboot`.
With the new rule the prompt rules again while that app runs, and the bytes pass to the app the
moment it asks for a line (`luabind::console_takes_lines()`).

**And the emergency exit changes hands in this case**: `␛` three times and `!!exit` belong to the path of
the app, so with an app that does not read what is left is **`kill`** (the prompt command that
closes the app on the screen, docs/30 §the home page) or `reboot`.

- **`console.read_line()`** returns a promise at once and resolves it when Enter is pressed, with the line
  without the break. The echo and the backspace are done by the system, like any terminal.
- **One read at a time.** A second call while the first one waits gives `E_BUSY`.
- **`nil` never arrives yet**: there is no end-of-input signal in the PAL of this version, so
  the promise resolves with a line or does not resolve. When the app closes, the whole state goes away.
- **The emergency exit is the system's, not the app's**: three ESC within 1,5 s close the app and give
  the prompt back even if it is not reading; and a line that says `!!exit`, when the app **is not**
  inside a `read_line`, does the same. If it is reading, `!!exit` is a line like any other, and
  the app decides what it does with it.
- **And three ESC also stop a command that waits for the radio** (31/10). It is not an app, but it is something
  that lasts: a `provision` waiting for a phone could not get out with the key everybody tries, and
  there was only `wifi stop`. Now ESC ESC ESC does the same as `wifi stop`: it leaves the job and gives the
  prompt back.
- A cursor or function key arrives as `ESC [ …`: it **does not count** as an ESC of the emergency
  exit.
- The terminal sends `\r\n`, and the two halves may arrive apart: **the LF that follows a CR is not
  a second Enter** nor an empty line that answers the next read.

```lua
console.print("write something")
local line = console.read_line():await()
console.print("you said: " .. line)
```

## `term`

**The size of a text page, and nothing that escapes** (0.190.187, the owner: *"There are still things with ansi!
Search the whole code for ansi remains and take it out"*). There were `term.clear`, `reset`, `color`, `move` and the
two cursor ones, and all six wrote `ESC [ … m` to the port: text a person has not written, that the log must not carry and that
on a pipe or on the screen console is rubbish. With them went the colour constants, which only existed for `term.color`.

| Call | Notes |
|---|---|
| `term.width()` / `term.height()` | Width and height in characters, from `cfg/console.json`; 80×24 by default |

What an app wants to do with a text page —erase it, change line, paint a title— it does
with `console.print` and with the spaces needed: **the system speaks no escape codes**, and `clear`
of the prompt cleans by pushing the paper up (twenty-four empty lines), which is what everybody understands.

## `time`

| Call | Returns | Notes |
|---|---|---|
| `time.now()` | integer | Seconds since the epoch (UTC) |
| `time.now_ms()` | integer | Milliseconds since the epoch |
| `time.mono_ms()` | integer | **Milliseconds since the board powered on** (0.200.73): the clock that does not jump and that `time.set` does not move, for an app that has to know **how long ago** something happened on a board that does not know what time it is. A `time.now()` of zero means nobody has ever set the time, and then `mtime` cannot be compared with anything: this is the only number left. **It starts again at zero on every boot**, so a value saved on the disk and bigger than the current one means the board has been restarted and nothing can be known about that (docs/30, docs/60, docs/70) |
| `time.utc([t])` | table `{year, month, day, hour, min, sec, wday, yday}` | The moment as the chip counts it, or the `t` it is given |
| `time.date([t])` | table | The same moment **in the person's time**: `time.utc(t)` plus `time.offset()`. It is what all the pages that show a time have to read |
| `time.offset()` | integer | **The effective offset in minutes** (0.189.130): the one of the map plus sixty if daylight saving is on. To show it, and **never** to compose a time by hand |
| `time.epoch(year, month, day, hour, minute)` | integer or `nil, error` | **The inverse of `time.date()`** (0.189.130): the epoch of a wall-clock time, with the effective offset subtracted. It is the door to set a time from a page (and it is the same one passed to `time.set`). **A day that does not exist is refused with `E_INVAL`** (0.189.142) and is not rounded to the one of the next month: the thirty-first of February is not the second of March, and February has twenty-nine when the year is a leap one, which is counted from the date |
| `time.tz([offset])` | integer | The offset **of the map** in minutes: it reads on its own and is written with an argument. It is the setting, and not anybody's time —for that there is `time.offset()`— |
| `time.leap()` | boolean | **Whether February of the year in the clock has the twenty-nine** (0.170.0, and it is only asked since 0.192.57): it is counted from the date with the calendar rule and **it is not written** —a leap year is not a setting—, so `time.leap(true)` is `E_INVAL` (docs/60) |
| `time.dst([on])` | boolean | **Daylight saving** (0.182.0): it reads on its own and is written with `true`/`false` or `on`/`off`. It is an option of the system and it is saved, so `time.date()` gives **the timezone of the map plus sixty minutes** when it is true, and a clock app that flips it makes it change at once; `time.tz()` still says what the map says |
| `time.week([day])` | integer | **Which day the week starts on** (0.170.0): `1` Monday —the system's value— or `7` Sunday, in the same count as `wday`, and the words `monday`/`sunday`. `ui.month` turns its seven columns with this |
| `time.format(t, fmt)` | string | `%Y-%m-%d %H:%M:%S` — **not there yet** |
| `time.parse(s, fmt)` | integer or `nil, error` | **Not there yet** |
| `time.set(epoch)` | integer or `nil, error` | **Writes the board's time** (0.189.106): `epoch` is seconds since the epoch in **UTC**, and it returns what the clock has accepted —the same number, or the one the board could save—. It is the door of the prompt's `date <epoch>` and the one the settings panel uses to set the time and the date (docs/60). What is running is not touched: an app that needs to measure durations still has `sys.time_ms()` |
| `time.sync()` ⏳ | promise | NTP; it needs a network (today there is `net.ntp`, which is the one that does the work) |
| `time.caps()` | `{source, synced, wake, chip, cell}` | `source` is `"soc"`, `"rtc"` or `"none"`; `wake` is `"yes"` or `"no"` (whether this board can arm a wake-up for an alarm). **`chip` and `cell` say which clock it is and whether it can carry it** (0.190.153, the owner: *"Add the information to the Battery app"*): `chip` is the model of the chip with a battery the board has soldered —`"PCF8563"` on the T5 E-Paper S3 Pro, `"BM8563"` on the Paper, empty where there is none— and **the name is given by the board and not by the driver**, because the two chips speak the same registers and are not the same component. `cell` is what that chip says about itself: `"ok"` that it keeps the time, `"lost"` that its battery left it (the VL bit of the reading), `"silent"` that it does not answer or that what it answers is not a time, and `"none"` that there is no chip. An app that lives from an alarm needs it: a sample that depends on a clock without a battery only arrives while the board is on (docs/50, docs/60) |

`time.now()` can **jump forwards** when a synchronisation arrives. To measure durations, always
`sys.time_ms()`.

**But a duration that has to survive a restart needs both things**: `sys.time_ms()` is the run of this
boot and does not live through a restart, and `time.now_ms()` is the moment of the world and does cross it. What an app does is measure with
the first one and **keep the epoch at which it booted** so it can calculate again when it comes back: so a stopwatch that was counting
when the board was unplugged comes back counting with its time. The whole case, with the file and the code, is in
**docs/45 § “5 ter · What runs”** and in `apps/clock`.

**Today there are** `time.now()`, `time.now_ms()`, `time.utc`, `time.date`, `time.offset`, `time.epoch`, `time.tz`, `time.leap`,
`time.week`, `time.dst`,
`time.set` and `time.caps()`. `format`, `parse`, `tz` with zone names and `sync` do not exist yet; the time is given by the
clock and everybody breaks it as they like (docs/60).

**Writing the time is an epoch and nothing more, and the offset is put by the system**: `time.set` counts in UTC and `time.epoch(y, m, d, h, min)`
is the door that does the subtraction with the effective offset, so a page that shows a person's time —“half past nine in the
morning of the 16th of November”— gives the five numbers to `time.epoch` and passes what it returns to `time.set`. **The arithmetic of the civil day is
needed nowhere**: it was in `apps/settings` until 0.189.130, and it let go of it when the call arrived (docs/60).

### `time.utc` and `time.date`: the moment in words (0.125.0)

A number is not a date, and **the calendar lives once** in this system (`hal/civil.h` goes from epoch to date and
`kernel/calendar.h` says which day of the week it is). These two calls are the door so that an app does not have to write
the leap year rule again:

```lua
local t = time.date()          -- the person's time
console.print(string.format('%04d-%02d-%02d %02d:%02d', t.year, t.month, t.day, t.hour, t.min))
console.print('wday ' .. t.wday .. ' yday ' .. t.yday)
```

- **`wday` is 1 for Monday and 7 for Sunday**, the same count the rest of the system does (docs/60), and `yday`
  starts at 1 on the first of January.
- **`min` and not `minute`**: it is the name of the field, and a table of eight fields is read at a glance.
- **`time.date` and not `time.local`**: `local` is a Lua word and `time.local()` does not even parse —the same wall that
  made an alarm say `in_ms` and not `in`—, and `date` is the name the paper project gave this call.
- **With no offset, `time.date()` is `time.utc()`**, which is the truth of a board nobody has told where it lives.

### `time.tz`: which offset the person's time has (0.125.0)

The chip's clock counts **UTC** and a person reads their time: the only number that joins them is the offset, and
it is a setting of the system (`cfg tz` on the console says and writes the same value, docs/60).

```lua
time.tz()          -- the minutes the local time is ahead of UTC (0 by default)
time.tz('+01:00')  -- the same as `cfg tz +01:00`, and it returns 60
time.tz(90)        -- ninety minutes, that is +01:30
```

- **A text that is not an offset is refused with `E_INVAL`**, and the parser is the kernel's: the console and an app
  accept the same words. **A number alone is always minutes** (`60` is one hour, `-90` one hour and a half to the west)
  and the `±HH:MM` form is the one that carries the two dots: `0130` never means an hour and a half.
- **There is no table of zones**: this is a two-byte offset and not the map of the world, and a board where the time changes
  twice a year has to be told the new number twice a year (docs/60).
- **The two numbers are two, and a page that shows one and saves another has to say so** (0.189.141): `time.tz` is the
  number of the map and `time.offset` the one of the screen —one hour more when summer is marked—, and the **Time zone** row of the settings
  panel separates them: it shows the effective one and saves the one of the map minus the hour of the checkbox, so accepting the value that is already
  on the screen does not move the clock. Until 0.189.140 it saved what it showed (docs/45, docs/60).
- **Writing to it saves at once** (`cfg::set_tz_minutes` → `remember_tz`): there is no “save it now” nor any way of
  undoing it, so an app that wants to save the choice **on closing** has to keep it in memory and make the call in
  `on_close`, not on touching the map. It is what the time zone app asks for (docs/90).

### `time.week`, `time.dst` and `time.leap`: a person's calendar (0.170.0)

**The decision of a calendar that a person chooses is the first day of the week**, and daylight saving is the one of the time.
**The leap day is not chosen** (0.192.57, the owner: *"we know how to calculate whether it is a leap year or not… there is no need for a manual
toggle. Take all reference to the system from this option"*): a leap year is a fact of the Gregorian calendar, so `time.leap()`
**is counted from the date** and has no writing. Everything that asks how many days February has —`ui.month`, `time.epoch` and
any page— crosses the same rule, which lives once in `hal::is_leap_year` (docs/50, docs/60).

```lua
time.leap()          -- true if the clock's year is a leap year; 2026 no, 2028 yes
time.dst(true)       -- summer time: `time.date()` becomes the map's zone + 01:00
time.dst('off')      -- and it is saved, so the next boot finds it the same
time.week()          -- 1, the week starts on Monday
time.week('sunday')  -- 7, and it returns 7
```

- **`time.leap` takes no argument**: `time.leap(true)` is `E_INVAL` with the reason written, because what used to be a
  setting is now a fact of the calendar and a page that wants to flip it has to know it cannot.
- **The day of the week of a date does not move**: the 29th of February of 2024 falls on a Thursday, and 2100 will not be leap
  because the rule of the centuries is what it is. What a page counts is **how many days February has**, and that is said by the
  system.
- **`time.week` takes Monday or Sunday and nothing more** (1 or 7, or the two words): a week that starts on Wednesday
  is not a calendar a person asks for, and what cannot be read from the disk is not written to it. A number or a
  word that are not these give `E_INVAL`.
- **Writing to it saves at once**, like `time.tz`: there is no “save it now”, so an app that wants to save the
  choice on closing has to make the call in `on_close`.
- **`ui.month` turns with the first day**: the seven names of `weekdays` that the app gives are **from Monday to Sunday** and the
  system turns them with the setting, so an app writes one list and the screen shows the week the person has
  chosen (docs/30, docs/92).

## `cfg`: the system settings, read and written (0.189.106)

**`cfg` is the table of system settings for an app, and it is the writing sibling of `sys.settings()`**: what
`sys.settings()` reads, `cfg` reads **and writes**, and every door answers **what stands** —the value the
system has accepted, not the one the app has asked for—. It is the same path as the prompt's `cfg` command, with the same
parser and the same checks, and that is why a settings page cannot leave the system in a state the
console would not accept (docs/30, docs/70).

| Call | Returns | What it is |
|---|---|---|
| `cfg.keyboard([id])` | string or `nil, error` | **The software keyboard** (`qwerty`, `azerty`, `serial`, the one the build carries): it reads on its own and is written with a word. An id this build does not have is `E_INVAL` |
| `cfg.keyboards()` | table of words | **The ones this build carries**, so that a drop-down offers the ones that exist and not a list written in the app |
| `cfg.boot([word])` | string or `nil, error` | **The boot image** (`boot`, `sleep`, `poweroff`, `lowbatt`), of the ones the disk has |
| `cfg.boots()` | table of words | The boot words the disk really has |
| `cfg.home([id])` | string or `nil, error` | **The app that comes out with the board**, with `none` for having none; an id the disk does not have is `E_INVAL` |
| `cfg.sort([on])` | boolean | **Sort the apps by number of uses** (`cfg sort`), which is what `home_eink` reads for its grid |
| `cfg.turn([n])` | integer | **The Lua instructions one turn is worth** (`cfg turn`): the number the interpreter's counter compares, that is, the speed setting `luaperf` measures |
| `cfg.cursor([ms])` | integer | **The cursor blink** in milliseconds (`cfg cursor delay <ms>`) |
| `cfg.mem([kb])` | integer | **What the interpreter can take from the extra memory** (0.192.94): zero —the default value, which is `auto`— means **half of what the board gives** (4 096 KB on the T5S3, 2 048 on the Paper) and a number is kilobytes, never above what the chip has. Since 0.192.94 the Lua interpreter lives **only** in the extra memory, and that ceiling is what separates an app that grows from the system that has to keep painting, because the canvases of the page are in the same house (docs/20, docs/75) |
| `cfg.freq([mhz, on])` | table of numbers | **The floor and the ceiling of the speed** (0.189.107, and two since 0.190.175): with no arguments, the list of the steps allowed in order (`{80, 240}`); with a step and a boolean, it flips it and returns the list that is left. **The ones that count are 80 and 240** —the chip moves between these two and decides the in-between frequencies itself—, so `160` is `E_INVAL` (it cannot be allowed nor forbidden), as is a flip that would leave the board with none (`cfg freq 240 off`) |
| `cfg.settings([id])` | string | **The app that opens the settings button of the panel** (0.189.109): it reads on its own and is written with an id, or with `none` (which comes back as the empty string). The name is checked by the kernel: an app this board does not have cannot be saved here, and the panel looks at it before asking for it (docs/30, docs/40) |
| `cfg.lock([id])` | string or `nil, error` | **The app that covers the screen when the system locks** (0.189.150): `device_lock` by default, with `none` for having none (which comes back as the empty string). If the choice is not the app that has to come, it is `E_INVAL` and the value is not touched: **an app that is not there would be a screen that never gets covered** |
| `cfg.lock_on([on])` | boolean | **Whether the lock is active** (0.189.150, `cfg lockon on`): with the switch true the system opens `cfg.lock` **on boot —before home—** and **on waking from a light sleep**, and opens it again when the board has spent `cfg.lock_after` minutes with no contact, no key and no console byte (docs/60) |
| `cfg.lock_after([minutes])` | integer | **The minutes without touching anything before locking** (0.189.150, `cfg lockafter <minutes>`): five, ten or fifteen —the default is ten— and any other number is `E_INVAL` and is not saved, because it is the list the page knows how to show (docs/30, docs/60) |
| `cfg.sleep([on])` | boolean | **Whether the board puts itself to sleep** (0.190.5, `cfg sleep on|off` and the *Sleep when idle* switch of the Battery tab): true —the default— means that, when nobody has touched it for the time of `cfg.idle` (five minutes by default), the board **powers off**: until the next alarm if there is one more than twenty seconds away, and **until a key of the dial** if the queue is empty (docs/60). False, the board stays awake until somebody says otherwise, and the answer is saved, so the next boot does not go back to the system's policy. The value it returns is the one the policy has (`power::idle_sleep_allowed`), not the one the page has asked for. **Note**: `power idle off` is the same switch but only for this run; this is the one that remembers (docs/30, docs/60) |
| `cfg.software_button([on])` | boolean | **Whether the button under the screen is a key** (0.190.110, `cfg swbutton on\|off` and the *Use software button* switch of the Input tab): **on by default** on the boxes that have the ring. What it does is turn **the middle of the bottom strip** of the screen (twenty rows of height since 0.190.288, 120 px wide, and the rest of the strip is not the key) into the second key of the system, which **acts as *back*** —the same path as three presses of the dial key: back one view, or close the app— and which never reaches the page; a long press is a `long` the app does hear (docs/30, docs/50) |
| `cfg.touch_adaptive([on])` | boolean | **The regime of the screen scans** (0.190.107, `cfg touchscan on\|off` and the *Adaptative touch scan* switch of the Input tab): **on by default**, the screen drops to ten scans per second when nobody is there and goes up to the rate of the unit with a finger; off, it stays **at the maximum while the board is awake**. **Sleep does not go through it**: a nap or a deep sleep put the screen in the regime they need (low or off), and on coming back the one the person chose is recovered (docs/30, docs/50, docs/60) |
| `cfg.backlight([on])` | boolean | **Whether the board lights the screen** (0.190.106, `cfg backlight on\|off` and the *Use backlight* switch of the System tab): **off by default**, because a light nobody has asked for is current nobody has asked for. On, the board's light stays **at the chosen level** when it has nothing to say —the effects and the colour of an app rule while they last and on ending it goes back— and a board with no light declared as a backlight accepts it and does nothing with it (docs/30, docs/50) |
| `cfg.backlight_level([v])` | integer | **How much light** (0.190.106): the level of the drop-down of the System tab, from **one** up to the ceiling of the board's light (`led.caps().max`, 255 on this one). Zero is not there: turning it off is the switch, and that way the chosen level is not lost (docs/30, docs/50) |
| `cfg.dim_when_idle([on])` | boolean | **Whether the screen's light goes off when nobody is looking** (0.190.118, `cfg dimidle on\|off` and the *Dim when idle* switch of the System tab, below the level): **on by default**. With the switch true and *Use backlight* on, the light goes down to zero **after one minute** with no contact, no key and no console byte —the counter is the one of `power::quiet_ms()`, the same that triggers the lock and the sleep— and **the first touch on the screen only turns it back on**: that contact does not reach the page nor the button under the screen, because what is under a dark screen has not been seen (docs/30, docs/50). The chosen level is not touched and is the one recovered. **A page that paints** —a colour, an effect, a note, the radio or a system moment— rules over the switch and stops the dim while it lasts (docs/30, docs/50) |
| `cfg.breathe_while_charging([on])` | boolean | **Whether the screen breathes while the cable charges** (0.190.162, `cfg breathe on\|off` and the *Breathe while charging* switch of the Battery tab): **on by default**. With the switch true, the kernel asks the charger every twenty seconds and, while the cell takes current, the screen's light does the **breathing of the house** (`EffectKind::kBreathe`, the same one as the boot, with the level the person chose) and **stops when the cable goes or the cell says it is already full**. The quietness counter does not turn it off: a cable is the board saying something. A board without a backlight saves it and does nothing with it (docs/30, docs/50) |
| `cfg.announce_charge([on])` | boolean | **Whether the screen shows the cable image when one is plugged in** (0.190.165, `cfg announce on\|off` and the *Announce charge* switch of the System tab): **on by default**. The kernel asks the gauge every two seconds and, **on the edge** —the board that had no cable and now has one—, paints `/res/splash/charging.png` and **keeps the glass and the page**: the picture eats the fingers —a tap on it is not a tap on the app behind— until one of them ends a contact or its five seconds pass, and then the page comes back whole (26/12/2026, the owner: *«the splash screens have to eat the touch events while they are visible: the charging one sends the taps to the app and things get touched without meaning to»*, docs/30) The first reading of a run only remembers how the board is, so a wake-up with the cable already on is not a cable that has been plugged in, and **until it is unplugged it does not come out again**: it is a warning per cable and not a blink per turn (docs/30, docs/50) |
| `cfg.touch_wake([on])` | boolean | **Whether a finger on the screen wakes the board from a deep sleep** (0.190.16, `cfg touchwake on\|off` and the *Wake on touch* switch of the Battery tab): **off by default**, because hearing a finger means leaving the panel rail and the touch controller on for the whole sleep —the current a deep sleep exists to save— (docs/50, docs/60). With the switch on, the descent **does not cut the panel rail** and arms the GT911 line (`GPIO36`, which the chip pulls down when it has a frame) in addition to the key and the time, which are always armed. The value it returns is **the one that has been saved**, and a board without touch **accepts it and does nothing with it** —the parameter is ignored, not refused (0.190.17)—. **And on the T5 E-Paper S3 Pro it is the door that saves the most** (0.190.105): on, the controller stays awake in its lowest-consumption regime —ten scans per second and the line at low level— and the first finger brings it back, not the first contact the chip already had inside; off, the controller **sleeps with the chip** and the board only comes back by the BOOT or by the clock, which are always armed (0.190.108, docs/50) |
| `cfg.uart_wake([on])` | boolean | **Whether the console can wake a nap** (0.190.147, `cfg uartwake on|off` and the *Wake from UART* switch of the Battery tab): **on by default**, `esp_sleep_enable_uart_wakeup(0)` arms the cable as one more door of the light sleep, next to the timer, the key and the screen —without it, a chip that sleeps in pieces eats what a person writes at the prompt—. Off, the nap is only undone by a key or a finger, and the log says it with a warning, because the console is the only way of talking to a board without a keyboard. **The deep sleep never listens to it, neither on nor off**: the path of `SleepMode::kDeep` cleans all the sources before arming its doors, so this switch is the nap's and that is all (0.190.152). A board with the console on the chip's own USB —the T5 E-Paper S3 Pro— **accepts it and does nothing with it**, and the `POWER` line of the boot says so (docs/50, docs/60) |
| `cfg.nap([on])` | boolean | **Whether the board's waits are spent sleeping** (0.190.63, `cfg nap on|off` and the *Light sleep instead of wait* switch of the Battery tab): true —the default— means that every wait of the system long enough is a **light sleep** instead of an awake wait: the kernel's turn when there is nothing, the ink of the screen and the margin of the card before cutting the current. The RAM, the interpreter and the page are there on coming back (a light sleep is not a reset) and the RTC timer undoes it, or a key, the finger or the console before its time. A board that does not know how —the emulator, the one with the USB as console— **accepts it and does nothing with it** (docs/50, docs/60, docs/95) |
| `cfg.bt([on])` | boolean | **The Bluetooth killswitch** (1.0.16, the owner: *"These buttons are killswitches, if these are not ON, no app can use the services"*): with the key closed **none** of the doors of the radio opens —neither the keyboard, nor the beacon, nor the battery service, nor the console over BLE, nor the host side— and all of them answer no with the line in the log. **Whether the board offers itself as a Bluetooth keyboard** (0.190.180, `cfg bt on|off` and the *Bluetooth keyboard* switch of the Input tab): turning it on opens the radio for real —NimBLE, BLE-only, with the HID service and the appearance of a keyboard— and saves it to the store, and turning it off closes it and gives back the **29 544 B** of heap it takes (measured on the ATOM on 21/11, docs/75). **It comes off by default**, and not for what it costs but because while it is on the chip **does not nap**: a light sleep stops the clocks the link lives on, so `wants_the_chip_awake` closes the turn's lock and the waits are spent awake. A board without a radio in the build **accepts it and does nothing with it**, and `bt.available()` says so (docs/50, docs/60). It is also a **killswitch** (1.0.18): flipping it belongs to an administrator app and to the person, so a page that does not carry `admin` in the manifest only reads it and the rest of the calls the key plays (docs/30, docs/40, docs/50) |
| `cfg.gps([on])` | boolean | **The switch of the sky's receiver** (1.0.12, `cfg gps on|off` and the button of the `gps` app): the same pair as `cfg.wifi` —a word saved to the store and the real module—, and **what makes the sky stay alive with the page closed**: on, the kernel reads the receiver on every turn and writes every new position to `/sd/logs/gps.log`. Off, the watcher stops trying. A board without a receiver **accepts it and does nothing with it**, and `sys.caps().gps` says so (docs/30, docs/50, docs/70). It is also a **killswitch** (1.0.18): flipping it belongs to an administrator app and to the person, so a page that does not carry `admin` in the manifest only reads it and the rest of the calls the key plays (docs/30, docs/40, docs/50) |
| `cfg.wifi([on])` | boolean | **On the phone the three radios are always on** (27/12/2026, the owner: *«revisa si wifi, bluetooth i gps estan permesos al inici de la versió android-device … android disposa del seu panell desplegable superior propi amb els seus killswich de les radios i gps. Sería confús usar ambdós alhora»*): on `android-device` `cfg.wifi`, `cfg.bt` and `cfg.gps` answer **true whatever a page saved**, and turning one off does nothing but a line in the log —the switches are Android's own panel and the save of this system is not read (docs/50, docs/86). **The killswitch of the wifi radio** (1.0.16: with the lock closed **no job of any app raises the radio** and the answer is `E_NORADIO`, not a radio that looks broken). **The lock of the wifi radio** (0.200.56, the owner: *"The on/off is a software lock, the radio always off and only opened when necessary. and this lock is the same as the one of the top drop-down panel of the bar"*): it is **the same switch as the Wi-Fi key of the bar's drop-down panel** and the one of `cfg wifi on|off`, so `cfg::set_wifi_on`, which is the only one there is. Turning it on **raises the radio for real**; if it does not come up, the lock **does not stay on** and the log says so. Turning it off lets go of whatever there was. **It does not mean “connected”**: this system uses the network and lets it go when the job ends, and the lock says “the radio can work” (docs/30, docs/50, docs/75). The `wifi` app is the one that uses it from a page. It is also a **killswitch** (1.0.18): flipping it belongs to an administrator app and to the person, so a page that does not carry `admin` in the manifest only reads it and the rest of the calls the key plays (docs/30, docs/40, docs/50) |
| `bt.available()` | boolean | **Whether this board has a Bluetooth radio** and the build carries it inside (0.190.180). A page that asks it does not have to show a widget that can do nothing (docs/50) |
| `bt.connected()` | boolean | **Whether there is a device connected on the other end** (0.190.180): a keyboard that does not say so sends characters into the void (docs/50) |
| `bt.type(<text>)` | integer | **Write a text to the connected device** (0.190.180), character by character, and the answer is how many have come out. **Zero is no error**: it means the keyboard is off or there is nobody on the other end, and what has not come out is not invented. The table of characters is the one of the US keyboard (letters, digits, space, carriage return, tabulator and the symbols with Shift); a character that is not there sends nothing. **And since 0.190.204 `\b` is the backspace key** (Usage 0x2A), which is what a box erases with when it has one (docs/30) |
| `bt.ready([<which>])` | boolean | **Whether the other end has turned the reports on** (0.190.208, the owner: *"it connects, but it does not send well yet it seems"*): `bt.connected()` says there is a device on the other side; this says that it has also written the CCCD of the input characteristic, which is what makes a notification reach it. Between the two things there is a moment when the board sends and the other end receives nothing yet, and a page that knows it says so instead of leaving a person typing into the void (docs/50). **And since 0.191.0 either of the two reports can be asked for** (`'keyboard'` or `'mouse'`), because the board publishes both and the other end may have turned on the keyboard's and not the pointer's —a page that moves a pointer wants to know about the mouse and not about the pair—; with no argument it answers “either of the two”. A word that is neither of the two is `nil, E_INVAL` (docs/30, docs/50) |
| `bt.keyboard([on])` | boolean | **Whether this board writes the keys** (0.200.58, the owner: *"and enable/disable keyboard and mouse in dev mode"*): the map of reports it announces has carried **both** since 0.191.0 and does not change —a device that pairs with it reads it once and does not read it again—, so the switch says whether the board **writes** on that side and not whether it has announced it. With no argument it answers; with one, it leaves it as asked and answers what is left (docs/50) |
| `bt.mouse([on])` | boolean | **Whether this board moves the other end's pointer**: the same as `bt.keyboard` for the mouse, and turning it off **lets go of the buttons first** —a pressed button is a button the other end never lets go of— (docs/50) |
| `bt.battery([on])` | boolean or `nil, error` | **The Battery Service of the device side** (0.200.57, the `bt dev battery on\|off` of the prompt): the level, readable at `0x2A19` and notified when it changes. Turning it on turns the device side on if needed, because a service nobody can see is a switch that does nothing (docs/50). **And if the radio does not come up, what it returns is `nil` and an `E_BUSY` table with the driver's reason** (0.200.63): `the radio did not come up (-1): the battery service has nothing to use. Internal memory before the stack: 41 000 B free` is not the same as a service that is off, and a page that reads the `pcall` and nothing more will tell a lie (see the note below) |
| `bt.console([on])` | boolean or `nil, error` | **The system console over BLE** (0.200.57, `bt dev console on\|off`): the Nordic UART Service, the one the terminal apps of BLE for phones speak. What is written there is a line of the prompt and what the system writes is what is seen on the serial port (docs/30, docs/50). The refusal is the same as the battery's: `nil` and `E_BUSY` with the driver's words (0.200.63, docs/50) |

- **A door that refuses does not throw** (0.200.63): `cfg.bt(on)`, `bt.battery(on)`, `bt.console(on)`, `bt.keyboard(on)` and
  `bt.mouse(on)` return **`nil` and a `{code, message}` table** when they cannot do what is asked of them —they raise no error—,
  so `pcall` does **not** tell a refusal from an answer. The way to read them is the one of three answers: true, false, or
  the reason.

  ```lua
  local function the_answer(ok, kept, why)
    if not ok then return false, tostring(kept) end
    if kept ~= nil then return kept == true, nil end
    if type(why) == 'table' then
      return false, tostring(why.code) .. ': ' .. tostring(why.message)
    end
    return false, nil
  end
  ```

  The `bluetooth` app read `pcall` as if a refusal were an exception: `asked` was true, the value was `nil` and the line said
  “the service is off” for a service that had never managed to start. What the person saw was a switch that
  went back without saying anything —*"Battery level nor Console cannot be enabled"*— (docs/30, docs/50).
| `bt.host([on])` | boolean | **The host side** (0.200.57, the owner: *"put itself in host mode"*): the board stops being a keyboard for the others and starts listening to one, and what that one writes enters the prompt by the same path as the bytes of the cable. It is the `bt host on\|off` of the prompt (docs/50) |
| `bt.host_status()` | string | `off`, `listening`, `paired` or `connected`: one word and not two booleans, because it is what a person reads on a page (docs/30) |
| `bt.host_scan([ms])` | table | **Who is nearby** (0.200.57): a table of `{name, rssi, hid}`, five seconds by default. **It blocks** whoever asks for it —the radio cannot scan and serve at the same time—, so the page has to say so before and do it on the turn of the loop. `nil` when this build does not have the host role (docs/30, docs/50) |
| `bt.host_pair(n)` | `true` or `nil, error` | **Pairing with number `n` of the last scan** and waiting for the device to accept the subscription; the bond is saved to the radio's store (docs/50) |
| `bt.host_reconnect()` | `true` or `nil, error` | **Coming back with the one that was already there**, without scanning; `E_NONET` when there is no bond (docs/50) |
| `bt.host_forget()` | `true` | **Erasing the bonds of this board**; the other end's half —taking the device off its list— has to be done by a person (docs/50) |
| `bt.name()` | string | **The name with which this board announces itself** (0.190.204), that is, what a person looks for in the phone's list: `lunokOS-A1B2`, with the last two bytes of the radio's address (docs/50) |
| `bt.move(<dx>, <dy>)` | boolean or `nil, error` | **A relative movement of the pointer** (0.190.204), and the rest report goes behind the movement one so that the cursor stays still when the finger stops. **The report carries from −127 to 127 and the system splits the bigger movement** (`bt::move_for_a_page`, 0.190.259): a finger that drags six hundred pixels is five reports and not an `E_INVAL`, because a page does not have to know the sign of a byte and a refused movement is a pointer that stays halfway. False means there is nobody on the other end or this board is not a mouse (docs/30, docs/50) |
| `bt.click([<button>])` | boolean or `nil, error` | **A click** (0.190.204): `'left'` if nothing is said, `'right'` or `'middle'`. It presses, waits for what a finger puts there and lets go, because a button pressed for ever is what the other end sees if it is not let go (docs/50) |
| `cfg.loglevel([word])` | string or `nil, error` | **How many lines a person wants to see** (0.190.89, `cfg loglevel debug\|info\|warn\|error` and the *Log level* row of the System tab): the **threshold of the system log** and not a filter of the app, so it is worth the same for the lines of the drivers, for the kernel's and for the sentences. **`debug` is the default and means everything** —what the system has always written—; `info` leaves out the work lines, `warn` the ones that only say what happens and `error` only the ones that fail. Lowering it **erases nothing of what is already there** in the circle, it only makes what comes not reach it. A word that is none of the four is `E_INVAL` and the threshold stays as it was; the value comes back as the one the log obeys and **it is saved** (docs/50). **And there are lines it does not filter** (0.190.114): the one of the change of every setting (`[I][NVS] cfg/<key> = <value>`) and the one that says the store has been written on the descent, because they are answers to something a person has done and not traces (docs/70) |
| `cfg.idle([seconds])` | integer or `nil, error` | **How much quietness before the deep sleep** (0.190.9, `cfg idle [5\|10\|15]` and the *Sleep after* row of the Battery tab): the seconds the policy waits with no hand on the board before powering it off. **Three hundred, six hundred or nine hundred —five, ten or fifteen minutes, the same three as the lock— and nothing else** —another number is `E_INVAL` and is not saved—, the default is five minutes, and what it returns is what the policy will read on the next turn, not what the page has asked for. **The API is in seconds and the prompt command in minutes** (0.190.186): `cfg idle 5` and `cfg idle 300` are the same, because what a person says is five minutes and what an app writes are seconds (docs/30, docs/60) |

- **The reading and writing ones are the same call and the value is the answer**: `cfg.cursor()` says what is there and
  `cfg.cursor(600)` writes and returns what is left, so a page that shows what it has asked for **cannot lie**
  even when the system refuses. It is the rule of `time.tz` and `time.dst`, and the one that makes a row of a
  settings panel readable again after writing it (docs/45).
- **Writing to it saves at once** to the preferences store (`/cfg`), like `time.tz`: there is no “save it now”.
- **What is the app's is not there**: `cfg` has neither the theme of a page nor the tab where a person was. That is the `state`
  session (docs/30 § “The `state` session”), and the line between the two is the usual one: **a preference of the system is
  `cfg`'s and what the person left half done on the screen is `state`'s**.
- **The Bluetooth host has no Lua API, and it is on purpose** (0.190.188): the prompt commands are the only door, because what
  they do is **pair with a device that is in the air** —an action of a person at a moment, like plugging in a keyboard— and an app
  that paired on its own would be an app deciding for whoever has the board in their hand. Since 0.190.192 the two sides of the radio name
  themselves: **`bt dev ...`** is what the board **is** (`on|off`, the pointer to try it: `move <dx> <dy>|click`, `beacon` to announce itself
  as an iBeacon instead of a keyboard, and `battery`/`console` to open the battery level and the shell over BLE) and **`bt host ...`** what it
  **listens to**
  (`on|off|scan [seconds]|pair <n>|reconnect|forget`). **What the keyboard writes arrives at the console as if it came from the cable** (docs/50).
- **What is not there yet**: the white list of CPU frequencies, the thumbnail policy, the sessions on the disk, the
  NTP at boot, the wallpaper, the PIN and the sleep times are not in `cfg` because **the kernel does not have them
  as settings yet**: a door that does nothing is worse than a door that is not there (docs/45 § “The settings panel”).

```
lunok> cfg
[I][CFG] /cfg on sd (asked for auto), keyboard qwerty, boot boot, tz +00:00, dst off, week monday,
         turn 20000, sort apps by usage off, cursor delay 850 ms, cpu allows 80,160,240
[I][CFG] the apps a person chose: home home_eink, settings settings, lock device_lock; the lock is off and waits 10 min
```

**And they are two lines because one did not fit** (0.189.150): a line of the registry is 192 bytes and the summary had grown past
them, so the tail —the `settings app` since 0.189.109 and the lock since now— was written and not seen. The first
line is the board and the second the apps a person has chosen, which is the System tab of the settings panel read out
loud (docs/45, docs/85).

**And `cfg camera idle [0|30|60|120|300]`** (1.1.1, docs/47): when the camera's sensor goes to sleep. `0` is never and the rest are seconds
of quietness; it is saved to the NVS and `camera.status().idle_ms` says what it is worth. It is the console's and nobody else's —an app does not change how much
cell the board spends when it is not there (docs/30, docs/75).
## `admin`: the package of an administrator app (0.189.99)

**A table that exists or does not exist.** The manifest says `admin` in `permissions` and the Lua machine of that app is made with the
`admin` table inside it; any other app does not have it, and `admin` is `nil` —not a table that refuses, not a call that returns
`E_PERM`—, because the difference between “you cannot” and “there is nothing here” is what stops a page from going around trying the
system to see what it answers (docs/40). **It is not a permission asked for at run time**: it is read with the manifest, before the
app runs a single line, and an app copied to the card carries it with itself.

| Call | Returns | What it does |
|---|---|---|
| `admin.LockScreen([on])` | boolean or `nil, error` | **The system bar out and the key turned**: with no argument it says whether the screen is locked; with `true` it closes and with `false` it opens, and it always returns what is there now |
| `admin.triple_tap_close([on])` | boolean or `nil, error` | **The three taps on the screen, given up to the page** (0.189.101): with no argument it says whether the three taps close the app; with `true` the system keeps them and with `false` they are left to the page, which reads them with `touch.gesture()` as a `triple`. It always returns what is there now |
| `admin.uninstall(id)` | `{files, bytes, alarms, sessions}` or `nil, error` | **Erases an app from `/apps`** (0.189.157): the folder with everything inside it, the alarms it has left in the system queue and its session cache. **It does not touch `/data/<id>` nor `/cfg/<id>`** —the data and the settings are the person's and not the app's— and it refuses the app that asks for it (an app does not erase itself while it runs) and an empty `id` |
| `admin.forget_cache(id)` | `{blocks, files, bytes}` or `nil, error` | **An app's cache, out** (0.189.157): the session blocks of memory and the files of `/session/<id>`, which is what `sessions destroy <id>` does from the prompt. Neither the folder, nor the data, nor the settings are touched |
| `admin.install(id)` | promise of `{files, folders, bytes}`, or an error table | **Install an app from the repository with the system chain** (0.200.9): `admin.install(id)` is exactly `repo install id` —the listing of the GitHub API, the folders down to the bottom, `res/shots` which does not travel, the working folder, the name taken once with the `.old` that brings back the previous one if the last step fails and the `manifest.json` that says that this is an app— and the page only waits for it: the call returns a promise that is settled with the numbers of what has arrived or with `E_INSTALL` and the reason. **The chain is the kernel's and there is no second one in the store**, so what `repo install` does and what the install button does cannot contradict each other. One at a time (`E_BUSY`), and a page does not install itself while it runs (docs/30, docs/41) |
| `admin.space_of(id, ground)` | `{files, folders, bytes, blocks}` or `nil, error` | **What an app takes up outside its folder** (0.189.160): `ground` is `"data"` (`/data/<id>`), `"cfg"` (`/cfg/<id>`) or `"cache"` (the blocks and the files of `/session/<id>`). The app's folder is read by any app —`/apps/<id>` is public (docs/70)—, and these three grounds are its own and nobody else's: the ground of the files refuses them, and a page that walked them by hand would read zero. A ground that does not exist is `nil`; a folder the app has never written is zero and not an error |

- **And the lock page is the first one of the board** (0.189.159, the owner: *"The Lock of the boot fails on ending with device_lock it does not
  boot home… You can see how home boots and then lock and on ending lock it does not go back to home. On boot do: is the
  lock enabled? does lock exist? → Boot lock → On ending boot Home (if it exists)"*): the boot looks at **the switch** and **whether the app
  `cfg lock` names is on the disk**, and if they are it boots the lock and **does not boot home**; when the lock opens it is the one that asks
  for the start page (`device_lock` reads `cfg home` and does `app.run`, which is the wish the kernel executes at the end of the
  turn and which closes the page that asked for it). With no switch, with no app or with an app that is not there, home boots as
  always. An app that comes back from a session —a board that has gone to sleep inside a page— **is not stepped on**: the lock goes on top and
  the page comes back when it opens (docs/30, docs/40, docs/60).
- **What a locked screen is.** It is the whole screen —the one of `ui.full_screen(true)`: the bar is not there, the view is the
  panel and the app receives `on_resize`— **with the doors back closed**. The system card, the one with the cross that
  closes the app below, opens with a gesture downwards **from the bar**, so without a bar there is no card, and therefore
  there is no way of closing the app that is behind (docs/50).
- **And it is a lock and not a wish**: the three taps that give the whole screen back to any other app **do nothing** while it lasts
  —and they are not taken from the queue, so the app sees them and a lock screen can count them— and a
  `ui.full_screen(false)` is refused with **`E_PERM`** (`the screen is locked by an administrator`), which is the code the
  error table has for a permission the manifest does not give. The only way of giving the bar back is this call with `false`.
- **And the lock goes away with the app**: an app that ends —by itself, by three presses of the key or by an error— gives
  the screen back and the lock with it. A board left without a bar and without a page is a board nobody can use, and
  the system does not let a page leave it like that (docs/50).
- **The three taps close the app in front, and that is why they can be asked for** (0.189.101, the owner: *"Deactivate the 3 taps so that the
  system does not send it app.exit()"*): the gesture is the system's —it takes it from the queue before the page reads it, so that it is
  the way out of every app— and a lock screen that counted the taps to open itself found that the third tap closed
  the app instead of opening it. `admin.triple_tap_close(false)` **leaves the gesture in the queue**: the page reads it with
  `touch.gesture()` (a `triple`, or three `tap` if the hand is slow), the system closes nothing, and **the way back is the one
  the page draws**. The three presses of the middle key are **not** touched: they are another road and they are the valve that
  leaves a board with a page that does not open well within a person's reach.
- **And the new page does not inherit them**: like the lock, the three taps go back to the system when the app ends (docs/50).
- **And how much it takes up, said by the system** (0.189.160, the owner: *"In the Application Info app the size of the cache never comes out, it always says 0B 0
  files"*): `admin.space_of` is the sibling of `admin.forget_cache` for a record page —the counts come out of the same
  walk (`session::each` and `vfs::measure`) and that is why what the record says and what the button takes away cannot
  contradict each other—, and it exists because `/data/<id>`, `/cfg/<id>` and `/session/<id>` are one app's and the ground of the files does not let
  any other read them (docs/70).
- **What goes away with a deleted app, and what stays** (0.189.157): `admin.uninstall(id)` erases **the folder, the
  alarms and the cache**; `/data/<id>` and `/cfg/<id>` stay. The reason is who owns each thing: the folder is the
  app's and goes away with it, the alarm of an app that is no longer there would only serve to wake the board for a page that cannot
  run —and the system discards it when it is due, but better not to have it armed (docs/60)—, and the cache is a copy
  of what the app already knows how to do again; on the other hand the data is what a person wrote and the settings are theirs
  (docs/70).
- **And the list of the apps finds out**: every erase raises the generation of the list, which is the number with which the
  launcher knows that its grid has changed (docs/40).
- **AND THE ADMINISTRATOR WALKS THE DISK** (0.190.257, the owner: *"reuse "admin": true, the administrator package"*): the
  manifest key that gives this table **also widens the door of the filesystem**, and it is the one exception of the model of
  grounds (docs/70). An administrator's `fs.list`, `fs.stat`, `fs.read`, `fs.write`, `fs.mkdir`, `fs.remove`, `fs.measure`,
  `fs.remove_all`, `fs.rename`, `fs.space` and `fs.open` reach **every mount of the tree** —`/littlefs`, `/sd`, `/data`, `/cfg`, `/apps`, `/res`, `/fonts`,
  `/session`— read and write, and `/cfg` and `/res` are the ones of the tree and not its own room. It is the prompt's
  authority, and it exists because **a file manager that cannot see the files is not a file manager**: the page that walks the
  disk is the one that changes it, and the two halves are the same page. Nothing else changes: `/nvs` is the system's
  bookkeeping and its row of the mount table is read-only, so it is read and never written, and `/rtc` and `/fram` are raw
  memories whose format the writer decides —which is what the mount table already says—. A key that is read with the app and
  before its machine exists, like every other power of this table: an app copied to the card carries its own answer
  (docs/30, docs/40, docs/70).
- **What it does not do**: it gives no access to the hardware and it jumps no memory limit. **The file permissions it does
  widen**, and only it: the `admin` table and the wide door of the disk are the same manifest key, and the other apps
  keep their own ground (docs/30, docs/70).

```lua
-- **A page that shows the apps and can erase them** (what `appinfo` does): an app's alarms are counted with the
-- name `alarm.list()` gives, and the uninstall says what the system has carried away with it.
local taken, why = admin.uninstall('battery')
if taken == nil then
  console.print('could not erase it: ' .. tostring(why and why.message))
else
  console.print(string.format('%d file(s), %d B, %d alarm(s), %d session(s)', taken.files, taken.bytes,
                              taken.alarms, taken.sessions))
end

-- An admin app that wants there to be no way out of its page, and that the three taps that open it be its own
-- (what `device_lock` does).
admin.LockScreen(true)
admin.triple_tap_close(false)     -- the system will not close this app with three taps
ui.clear(15)
-- ... the page, with the padlock as a control (`focusable = true` and `on_click`) ...
while true do
  if unlock_wanted then           -- the count is kept by `on_click`, and the door is crossed from here
    admin.LockScreen(false)       -- the bar comes back, and the system lets it be taken out again by whoever asks
    app.exit()                    -- it can be done from here or from the control's hook: the closing is carried out by the
                                  -- kernel when the hook has returned (0.192.49, docs/30, docs/90)
  end
  local gesture = touch.gesture()
  while gesture do gesture = touch.gesture() end
  sys.delay(20):await()
end
```

## The page of an app that has died (0.189.162, the button since 0.190.1)

**An error of an app ends on the screen and not only in the log.** The owner: *"If an app blows up, the least is to know why with the
screen and the fingers. A modal with the error message? I want details of why an app blows up"*. When an app ends with an error
—a line that blows up on the first turn, or an error between two turns— the system paints the whole screen with:

- **the name of the app**, with the title of the manifest;
- **the message the interpreter has said**, with the file and the line (`[string "app.lua"]:2: attempt to index a nil value (local
  'nothing')`) —the span is named by the file name and not by the path of the disk, which is something a person has to read twice—;
- **the trace of the calls** (`stack traceback`), which is what says **from where** what blew up was called;
- and a **`Dismiss` button** at the bottom, which is the only thing that takes the page off the screen (0.190.1).

**And it waits for the button and nothing more** (0.190.1, the owner: *"the modal ... has to have a "Dismiss" button and until it is pressed you do not leave the app.
Right now for some reason there is no time to read the message, since Home boots again at once"*). Before, any touch on the screen took it
away —and the finger that had made the app blow up was still in the queue when the page was painted, so the page could leave with the hand
that had caused it— and on top of that it closed itself after **thirty seconds**, which is less than it costs to read a trace. Now:

- **a touch or a long press inside the button** is the answer; a touch in the middle of the message, a drag or a touch on the system
  bar **are not** (`app_error::it_is_an_answer`, which is the same door the wait uses);
- **there is no time limit**: the number of the page is **zero**, which means waiting as long as needed, and only one case of the suite gives it
  a short number so that a suite with a page that does not leave never ends (docs/80);
- **a key** takes the page away only on a board without a finger, which otherwise would be left with no door (docs/50).

**And the page is also for a start that never became an app** (26/12/2026, the owner: *"when a Lua app blows up a modal with the error
and a Dismiss button is shown... why is the modal with the error not shown when the error happens loading the app (too big, not enough
memory and things like that)?"*). The four doors that refuse a start before the app has an interpreter said it only to the console, which
on a phone nobody reads: `find_app` (no such app, another board, a table this build has not, the hardware it asks for), `read_source`
(`too big to run`, `no memory for the source`, `cannot read`), `luabind::start` (`cannot start the interpreter`) and the compile of the
chunk. What a person was left with was the picture of the splash —the picture goes up before the source is read— or the page of the app
before, with nothing that said why. Now the same words go to the console and to this page, and when it is dismissed the page that asked
for this one comes back, which is what takes the splash away. An alarm window still paints nothing: its reason goes to the log and the
page of the person stays where it is (docs/30, docs/40, docs/50).

**And this has a price, which is the one of every page that waits**: while it is on the screen, the kernel's turn is **its own**, so the alarms
are not delivered until the button is pressed. It is what the owner asked for —an error page that has to be read— and it is the reason
the page only exists for the app **on the screen**: an alarm window that blows up never paints it, because `run_window` says its reason
and goes on (docs/50, docs/60).

**And the button is a button, not a drawing** (0.190.4, the owner: *"The dismiss button is not a button, it is a drawing, WHY?"*). A `ui.button`
of this system is **a widget of an app**: it lives in a slot of the app's canvas, its `ui.present` draws it and it answers with its
`on_click` inside the app's turn — and this page exists precisely because the app is no longer there (the view of the app that goes is
emptied whole, widgets included, `ui::give_back_the_glass`). What it does have to be is **a key of the system**, with the drawing of
all of them: the box is the shadow, the face is raised four pixels off the bottom of the box —the four that remain in sight are the shadow it
sinks into—, the face carries a one-pixel border and **the finger turns it whole**: ink face and paper word (`paint_the_button`, the
rule of `ui`'s as always, docs/90). And **it answers before the finger comes up**: the page looks at the finger on every lap of its wait and
paints the key pressed while it is on top of it, with an `a2` of the button's rectangle and not of the page —a button that says nothing until the
finger leaves is the drawing of a button— (docs/50, docs/80).

**And the finger was forty-eight pixels below the button** (0.190.4, found by doing this very thing). The page is painted **on the whole screen**
(`display::surface`, 540x960 on the Paper) and the fingers the kernel delivers —the points of `touch::points` and the point of every
gesture— come in the frame of the app's **view**, which is the page that is left below the system bar (then 540x912 at 0,48; since 0.190.287
540x892, because the bottom strip takes twenty of them):
`turn_frame` takes the view's displacement off them. Comparing them was comparing two different measures, so the `Dismiss` answered to
a finger that fell on the bottom bar and not to the one you see —the case of the suite that puts the finger there was the one that said so—. Now the page
asks `touch::on_the_glass` before asking anything: the way back of `turn_frame`, which is the view's displacement added to the
point (docs/50, docs/90).

**And the screen of a wake-up by an alarm is not touched** (0.190.19): while the run is a wake-up by an alarm with nobody in front, every
paint stays in memory and does not reach the panel (`display::set_the_glass_asleep`), and the image on the screen is the one the
sleep left. The app that asks for the foreground —a `raise`— is the one that turns it on, and then its page is owed whole (docs/50, docs/60).
**The page of an app that has died is not painted either** in such a run: the why goes to the log, which is the only reader there is when there is
nobody in front of the screen.

**And the host is looked at while it waits** (0.190.3, the owner: *"you see the error in the log and then the emulator hangs "program" is not
responding"*). The kernel's turn is **the one that looks at the emulator's window** —its events, the finger on the screen, the
frames of a paint— and this page stops that turn: the window stopped answering the window manager, the mouse no longer
reached the screen and the `Dismiss` that is the only door of the page could never be pressed. Now the page asks for **a look at the host**
on every lap of its wait (`pal::pump`, docs/85), and the answer of that look is the second door: **a person who closes the
window is a person who wants the run to end**, and the page lets it go instead of waiting for a button that is no longer anywhere. On a
board there is nothing to look at and the hook does nothing (docs/50).

The text is the same one the log and the console have received (`luabind::last_error_text`), so the page and the log cannot
contradict each other. **And the text is asked for and is not static** (0.190.8): the block grows while the message and the trace do not fit, it is given back when
an app starts, and **it is asked for smaller and smaller —down to thirty-two bytes— if the board has not even that for it** (0.190.14), because
the error that matters most to read is precisely the one that says there is no memory. If even then there is not a single byte, the page says
`(the interpreter said nothing)` and the console and the log have the whole text (docs/75). A board without a screen paints nothing and goes on as always (docs/50, docs/85).

**And it can be caused on purpose**: the `brokenapp` app —*Broken App Test*— has seven buttons and each one blows up in a different way (indexing a `nil`,
calling a global that is not a function, an `error` with a message, an `error` with a table, two tables compared, a recursion with no end and a
string that does not fit in memory). **The button does not blow up**: an error inside an `on_click` is collected by the
system's hook and the app would go on as if nothing —the same road that made `app.exit()` inside a hook not close the app
(0.189.101)—, so the button leaves a wish and **the turn of the page** is the one that breaks (docs/30, docs/40, docs/90).
## `alarm`

Alarms **keep no Lua functions**. They keep an identifier and a payload, and when they are due the
system calls the owning app's `on_alarm(id, payload, meta)`. That is what allows them to
survive a restart and the destruction of the VM.

| Call | Returns | Notes |
|---|---|---|
| `alarm.at(spec)` | integer (id) and, **if it was already there, `true`** | `spec` = `{on=epoch}` or `{in_ms=ms}`, plus **`payload`** (mandatory), `repeat`, `raise`, `persist` |
| `alarm.after(ms, payload)` | integer (id) | Shortcut: one-shot alarm, and **the payload is mandatory there too** |
| `alarm.cancel(id)` | boolean | |
| `alarm.list()` | table | `{id, on, repeat, persist, raise, app}` of every alarm — **`app` is whose it is** (0.189.157), which is what an apps page counts before erasing one |
| `alarm.caps()` | `{max, min_period_ms, wake, keeper}` | `max` simultaneous alarms; `wake` says whether the board can wake up on its own (`"yes"`/`"no"`); **`keeper` says where the wake-up has been left** (0.189.149): `"chip"` is the board's clock with a battery (the BM8563 of the Paper), `"timer"` is the SoC's counter and `"none"` is that nothing is armed |

Fields of `spec`:

- **`on`**: the time **in epoch seconds** (what `time.now()` returns, not milliseconds), or **`in_ms`** for a relative
  wait. One of the two is enough, and `in_ms` has a floor of one hundred milliseconds. **A calendar date is asked for with
  `time.epoch(year, month, day, hour, minute)`**, which carries the board's zone and daylight saving, and a relative time with
  `in_ms` or the shortcut `alarm.after(ms)`.
- **`payload`: what the app will receive when the alarm rings, and it is not optional** (0.190.7, the owner: *"every alarm carries a payload that
  is given to the app when it receives the alarm"*). A string or a number until there is a JSON encoder; an alarm without
  payload is refused with `E_INVAL`, because the payload is **the only thing the app will know about what has rung**: when the hook runs
  the page may be a window or a `raise` that has opened it from scratch, and there is no variable of the app there that remembers it
  (docs/60).
- `repeat`: `nil` (once), a number (seconds) or `"daily"`.
- `raise`: if it is `true`, when it is due the app comes to the foreground.
- `persist`: if it is `true`, it survives a restart. `true` by default if `repeat` is there.

**And the three edges of the contract** (0.189.156, the owner: *"the apps must be able to set alarms, both timed… and at an
hour:minute day/month/year"*):

- **an epoch in the past is not refused**: the board has no wall clock, there is no way of knowing whether the person means
  “yesterday” or “twelve months from now”, so the alarm is due at once and arrives with `meta.late_ms` —the same path as a
  saved alarm that has survived a power cut—, and the log says what has happened;
- **an absolute time without a clock is `E_INVAL`**: a board that does not know what time it is cannot place any date (an
  `in_ms`, on the other hand, needs to know nothing);
- **and a far-away time is armed in stages**: the clock chip counts up to 255 minutes and its clock alarm goes to the
  minute, so a wait of a day or more does not fit in one go: the board wakes **early**, finds nothing in
  the queue, saves the time and goes back to sleep with the rest, without opening the app (docs/60).

The `meta` that `on_alarm` receives is `{late_ms, missed}`: how late it has been delivered and how many repetitions
have been lost while the system was off. **And a repetition lost entirely may not arrive** (0.190.62): an alarm that has
lost whole periods and that **does not ask for the foreground** (`raise` false) is re-armed in silence when the board comes back —the
log says how many turns have been lost— because opening an app's page for a sample worth the same ten minutes from now
is not what anybody has asked for; the app takes it when it opens. An alarm with `raise` (one of the `Clock`, a notice from a person)
is delivered anyway (docs/60).

**A promise that is already there is not armed again** (0.189.172, the owner: *"the alarms of the apps multiply, make the
system able to tell the app that it already has an alarm with this configuration. The app can decide whether to erase it and create
a new one or do nothing"*). `alarm.at` returns **two values**: the id of the alarm that stays in the queue with that configuration and
`true` when it was already there and nothing has been added.

```lua
local id, same = alarm.at{ in_ms = 600000, payload = 'sample', ["repeat"] = 600, persist = true }
if same then
  -- **Two ways, and the app chooses**: the six-hundred-second promise that is already counting, or a new one with the old one erased.
  if wanted_a_fresh_one then
    alarm.cancel(id)
    id = alarm.at{ in_ms = 600000, payload = 'sample', ["repeat"] = 600, persist = true }
  end
end
```

- **What “the same configuration” means**: the `payload`, the `repeat`, the `raise` and the `persist`. **An alarm that
  repeats has no time of its own** —it goes back to the queue at its next occurrence— and that is why its period and its payload are
  the whole configuration; a one-shot one is its time, and it is compared **to the second**, because two calls that ask for the same
  instant half a second apart are the same promise and not two.
- **An app that only reads the first value has to do nothing**: it keeps receiving a valid id and its alarm is not
  duplicated. The ones that are already there (`battery`, `meteo`, `clock`, `agenda`) work as before.
- **The system leaves the line in the log**: `[I][ALARM] meteo already has #2 with this configuration: nothing added`.
- **And `alarm.cancel` only erases its own**: an app that empties the queue by looking at `alarm.list()` **has to filter by
  `app`**, or it takes away the others' notices and the others arm them again on the next load —which is half of the
  multiplication this call comes to stop—.

**Everything that happens with an alarm comes out in the log** (0.189.149, the owner: *"I want that when an app adds, removes or receives an
alarm it comes out in the log"*). They are lines of the system and not of the app, and so an app has to do nothing to have them —but it does
have to know how to read them, because they explain why an alarm has not rung:

```
[I][ALARM] zzalarm adds #2; 2 of 8, the nearest is #2 (zzalarm) in 3 s
[I][ALARM]   #2 zzalarm: in 3 s, at 19:13:30, payload text 4 B
[I][ALARM]   #1 battery: in 378 s, at 19:19:44, repeats every 600 s, persist, payload text 6 B
[I][ALARM] #2 armed on the clock chip for 19:13:30 on 2015-11-15 (3 s from now)
[I][ALARM] #2 fired for zzalarm, 0 ms late, 1 left in the queue
[I][ALARM] zzalarm cancels #3; 2 of 8, the nearest is #2 (zzalarm) in 3 s
```

- **the first line says who has set it, which id it has, how many there are and which one is the nearest**, and then **one line per
  alarm** in the order in which they will ring: what it has left, the person's time (or nothing, if the board has no time), whether it repeats,
  whether it is saved, whether it raises the app and which payload it carries;
- **`armed on ...` says the device**: the clock chip when the board has one (it is the one that arrives with the current cut), the
  SoC's timer when it has not, and **`kept by the turn of the loop` when the board cannot wake up in any way** —an
  alarm like that only rings with the board awake, and before it said so nowhere—;
- **`fired for ...` always comes out**, also when the app is in front and its `on_alarm` answers: it is the case that left no
  line and the one that makes an alarm that does not ring distinguishable from one that rings and is not seen;
- **a removal that cannot be done is also said** (`cannot cancel #3: it is not one of its alarms`), which is the reason and not the
  silence of a `false`.

And **`alarm` at the prompt** shows the same queue when the person wants to look at it, with one more line only the prompt can give:
`wake: the clock chip` —or `wake: the RTC timer of the SoC` or `wake: nothing armed`—, because where the wake-up is belongs to the
board's clock and not to the queue (0.189.149, docs/50, docs/60).

**Today there are** `alarm.at`, `alarm.after`, `alarm.cancel`, `alarm.list`, `alarm.caps`, `on_alarm` and
`console.is_foreground()`. Five things the app has to know:

- **`in_ms` and not `in`**: `in` is a reserved word of Lua and a table written `{in = 1000}` does not even
  parse (`unexpected symbol near 'in'`, measured on 31/10). The old form
  `{["in"] = 1000}` still works, but the good name is `in_ms`, as in `power.sleep`.
- **And `a.repeat` cannot be written either**: the field `alarm.list()` returns is named `repeat` and
  is a reserved word, so it is read as `a["repeat"]`.
- **The payload is a string or a number, and there has to be one of them always.** A table gives `E_INVAL` until there is a
  JSON encoder; saying so is better than returning something different from what was saved. And an alarm without a payload is also
  `E_INVAL` (0.190.7): it is the only thing the hook will know about what has rung, and an alarm that says nothing is a wake-up
  with no work.
- **`on_alarm` cannot wait**: it is called between two turns of the app, when the app's coroutine is
  suspended, and not from inside it. A call to `await` there gives an error.
- Inside a **window** (the app was not loaded), what the app writes goes to the foreground
  prompt: there is no separate console for the window yet.

**If the app arms alarms in its main chunk, it has to do it only in the foreground.** A window
runs the entry to load the app, and then calls `on_alarm`: without the guard, every window arms
a new alarm and the system calls itself for ever. Tried on the board and on the emulator
(30/10), and it is what the example app `clock` does:

```lua
function on_alarm(id, payload, meta) ... end
if not console.is_foreground() then return end   -- inside a window, nothing else
```

The three calls of an alarm, one by one: `alarm.list()` is the **system queue** —how many fit,
which ones there are and in what order, and cancelling one in the middle—; `alarm.after(ms)` arms a timer that
proves that the suspended app does not stop the kernel; and a **persistent alarm with `raise`** is the one that makes
the system power the board off and turn it on again with the clock (docs/60). `app.exit()` inside an
`on_alarm` is the whole case: the app arms the alarm, leaves and comes back through the alarm window when the time
arrives.

**`persist` is there**: a persistent alarm is saved to the NVS with the **epoch inside** (the
monotonic one starts again on every boot), and on boot the due ones are fired with their
`late_ms`. Without an epoch nothing is written, because a relative time means nothing after a
restart (docs/60).

**An alarm for a day and a time, whole** (0.189.156): the whole road an app has to walk —the date, what is saved, the
window and what the hook does— and not one of the three calls on its own. `time.epoch` carries the zone and the summer time, `persist`
makes it survive a cut, `raise` makes it ring on the page, and the hook reads what it has to rewrite **before** writing to it,
because a window has read nothing:

```lua
local armed = {}   -- the ids this page has set and what they mean

-- **The person's date, not the machine's**: time.epoch takes the local time and returns its epoch.
local function arm_a_date(year, month, day, hour, minute, payload)
  local on, why = time.epoch(year, month, day, hour, minute)
  if on == nil then
    return nil, (why and why.message) or 'this board has no hour: a date cannot be placed'
  end
  local ok, id = pcall(alarm.at, { on = on, raise = true, persist = true, payload = payload })
  if not ok or type(id) ~= 'number' then
    return nil, tostring(ok and id or (id and id.code) or 'the queue said no')
  end
  armed[id] = payload
  return id
end

-- **The hook cannot wait**: it is called between two turns and the VM dies right after. Whatever it has to read from the disk it reads
-- here, and whatever it has to write it writes here (docs/30, docs/60).
function on_alarm(id, payload, meta)
  if not read_the_log_once() then return end          -- a window starts with its memory empty
  note_that_it_rang(id, payload, meta.late_ms, meta.missed)
  armed[id] = nil
  if meta.missed > 0 then
    console.print(string.format('it was missed %d time(s) while the board was off', meta.missed))
  end
end

-- **Inside a window, nothing else**: the entry runs to load the app and then on_alarm arrives; if the chunk below
-- armed an alarm, the system would call itself for ever.
if not console.is_foreground() then return end
build_the_page()
local id, why = arm_a_date(2026, 12, 24, 7, 30, 'presents')
if id == nil then console.print('no alarm: ' .. why) end
```

And **an alarm can only be taken out by whoever set it** (`alarm.cancel(id)` answers `false` for the ones of the other apps), because
the queue is the whole system's and not one app's (docs/60).

## `tick`

**An app's clock while the board is awake** (0.192.60, the owner: *"I would like the Stats app to receive a call every minute,
but only if the board is awake. I do not want it to go to the RTC and wake the board. A periodic call, asked for by the app and that
the system calls whenever it is awake (leaving it undone if it falls into sleeep, and coming back when it wakes up) Let us not call it alarm
(but it works the same, making a call to the lua app)"*). **It is not an alarm** even though it shares the queue with them: an alarm is
a promise the system keeps for an app that is not there —it saves it to the NVS, arms the chip's clock and opens the page or a
window when it is due—, and a tick is **a step of the app while somebody has the board on**. The three differences are the three things
a tick does not do: **it never arms the wake-up** (an app that asks for one every minute does not make the clock chip ring once), **it is not
saved** (the NVS is not written on every lap, and the tick lives as long as the board is on) and **it does not count the lost laps** (a board that
has slept half an hour has lost no tick, because it was for nobody).

| Call | Returns | Notes |
|---|---|---|
| `tick.every(seconds, payload[, options])` | integer (id) and, **if it was already there, `true`** | The period **is five seconds minimum**; `payload` is optional (a string or a number, like the alarms); `options` = `{raise = true}` |
| `tick.cancel(id)` | boolean | Only the app's own ones, like `alarm.cancel` |
| `tick.list()` | table | `{id, period, payload, raise}` of the ticks **of this app** — the whole queue is `alarm.list()` |
| `tick.caps()` | `{max, min_period_ms, wake}` | `max` is the same ceiling as the alarms' (they share a queue); **`wake` is always `false`**, and it is the only promise of the API |

**And an app has one tick, not a collection** (0.192.63, the owner: *"I am also worried about the opposite… do the ticks repeat in the queue?
Only one tick per app. If an app asks for another one, the previous one is erased and the one they have just asked for is made"*). The queue is eight
entries for the whole system and a page that changes its rhythm does not ask for two clocks: `tick.every` **erases the ticks of the
app itself before adding the new one** and says so in the log (`stats asks for another tick and its 1 old one(s) go`). The only
exception is the same configuration, which returns the same `id` and a `true` and touches nothing —if it were not so, a page that asks for
its clock on every boot would never see it run—. **What belongs to another app is never touched**: the others' ticks are
there the same before and after.

**The hook is `on_tick(payload, meta)`** and not `on_alarm`: a page that receives both things has to be able to tell them apart by the name of the
hook and not by a field. `meta` carries `id` (the one `tick.every` returned), `period_ms` and `late_ms`; **there is no `missed`**, for the
reason above. Like all the hooks, it runs between two turns with the app's coroutine suspended, so **it cannot wait**.

**And the hook can say what it has done** (0.192.65, the owner: *"I see the tick, but not the call to the app :-? … How can I know if the readings
are being made or if they are being saved or what"*): returning `false` means “there was nothing to do with this one”, and anything
else —including not returning anything, which is what the apps written before this do— means yes. The answer is said in the log, at the level
of detail, right after the line of the tick: `[D][TICK] #4 for stats: the app had nothing to add` or `… the app answered it`. It is
the only way a person outside has of knowing what the app has done with the call: the `fired for` line only says that the queue has
given it, and when the hook is not there or the app is not in front the log already has a line of its own.

**And by default a tick opens nothing** (the owner: *"But only if the app asks for the foreground first. By default it does not open a window."*): if the app
is not in front, the lap is discarded with a line in the log (`#4 for stats is dropped: the app is not in front, and a tick does
not open a window`) and that is all —opening a window every minute would be setting the person's page aside to put it back—. The only
way a tick touches another app's page is to ask for it with `raise`, and then it goes by the same path as the `raise` of an
alarm.

```lua
-- **A sample every minute while the board is on** (what `apps/stats` does with the Load tab): the tick does not wake
-- the board and, if the page is not in front, the lap is lost and nothing happens.
local tick_id = nil

local function arm_the_tick()
  local ok, id = pcall(tick.every, 60, 'sample')
  if ok and type(id) == 'number' then tick_id = id end
end

function on_tick(payload, meta)
  -- With the charts tab on the screen the loop already takes one every ten seconds: the tick is for when the page looks at some
  -- other thing.
  if load_chart ~= nil then return false end
  return take_a_sample()
end

arm_the_tick()
```

**And the clock does not go away with the page** (0.192.69, the owner: *"does the "tick" call disappear when the app closes?… if so what is
it for?… The idea of the tick is that it lasts the whole session until restart or power off"*). The tick belongs to the app and to the session:
if an app cancels it in `on_close`, what it has is a clock that is only worth something while the page is on the screen —and there the loop of the
page already turns much faster—, so **it is not cancelled on closing**. It stays in the queue until the board powers off or
restarts (it is written nowhere and it does not arm the clock chip), and when the page opens again the same configuration gives it back
**the same id**: the cadence is never restarted.

**And with the page closed the call is made all the same** (0.192.70, the owner: *"a call is made to the app, as is done with the alarms."*): if
the app has no interpreter, the page on the screen **is set aside**, the app opens in a **window**, the hook runs and the page
comes back as the person left it —the path of a background alarm, with its lines said with the `[TICK]` label—. What the
hook writes to its session cache **goes down to the disk when the window closes**, so a sample taken in a window
is a sample that is there when the page comes back. The price is that of a window: on this screen, a repaint of the page that had been
set aside (some hundred-tens of milliseconds of ink), and that is why a period of ten seconds is not what anybody wants.

The log lines carry **`[TICK]`** and not `[ALARM]`, because the queue is one and what is inside is not the same:
`[I][TICK] stats ticks every 60 s as #4, only while it is in front`, `[I][TICK] #4 fired for stats, 1 ms late, repeating, 3 left in
the queue` and `[I][TICK] stats cancels #4`. **`alarm` at the prompt and the bell of the bar do not count them**: the bell is for the
alarms that will come to the screen (`raise`), and a tick does not come there.
## `hand`: the letter written by hand (0.192.71)

**The keyboard that learns this person's hand** (the owner: *"You have to create a new software keyboard: "Handwrite" … The
user makes the stroke letter by letter and the keyboard keeps giving the character. How? with perceptrons to recognise the
character … This keyboard needs a training app"*). The model lives in the kernel because the keyboard band is the kernel's: the
same table is read by the app that trains it and by the band that writes on the page, and what is learnt in one session is what
the other uses without restarting anything (docs/90).

| Call | Returns | Notes |
|---|---|---|
| `hand.caps()` | table | `{grid = 12, cells = 144, levels = 3, far, near, margin, candidates = 3, capacity, zone_h = 228, zones = {'letters', 'symbols'}}` (the two zones are two models, and which one is read is told by the `abc`/`123` button at the foot of the band; the paper, on the other hand, is a single one since 1.1.65): the grid is the model's since 1.1.54 and **`zone_h` is the height of the band's surface**, which is what the paper of a teaching page has to be (the place and the size are counted in eighths of it and two papers of two heights cannot be compared) |
| `hand.grid(strokes [, w, h] \| [, x, y, w, h])` | table or `nil, error` | The drawing placed on the grid: `{cells = '012…', strokes, aspect, inked, winding}`, with **one digit from 0 to 2 per cell** (one hundred and forty-four since 1.1.54: the grid is 12×12). **`winding`** (1.1.78) is how much the path has turned, in octants of a turn and without sign —an `o` makes seven or eight, a `c` six, an `s` three and a straight line none—, and it is what separates two characters that have the same ink. And —when the field it has been drawn in is given— also `{at_x, at_y, size}` in eighths of the field |
| `hand.add(zone, character, strokes [, field])` | boolean | A new sample with its label. False means it was already there or the block is full |
| `hand.guess(zone, strokes [, field])` | table or `nil, error` | `{text, distance, confident, count, candidates = {{text, distance}, …}}`; `E_NOTFOUND` when no character is close |
| `hand.count(zone, character)` | integer | How many samples that character has —what makes a page say "`e`: 2 of 5"— |
| `hand.save(zone)` / `hand.load(zone)` / `hand.forget(zone)` | — / integer / — | The file of `/data/handwrite` and the model's memory; `load` returns how many samples it has found |

**A drawing is a list of strokes and each stroke a list of points**, written `{x = , y = }` or `{x, y}` as the app likes: a
single stroke is also accepted as a list of points and nothing more. The character is **one byte** —this system writes accents
in one byte, like the rest of the text— and a zone that is not `letters` or `symbols` is refused with `E_INVAL`.

**The grid is 7×7 and of three levels** (0 nothing, 1 the stroke passes once, 2 it passes twice or turns). What the grid
**cannot say** travels with it and counts towards the distance: the number of strokes (which is what separates an `i` from an
`l`), the aspect ratio of the frame (what separates `-`, `|` and `o`) and **the direction of each stroke** (1.1.47). The frame
is scaled **by its longest side** and centred, so a thin stroke is never stretched.

**The stroke direction is the third of the frame where the finger has started and where it has lifted**, for each stroke and in
the order they were made: three thirds and not seven cells, because the same letter a little lower has to still be the same. It
is what separates two characters that make **the same drawing** —an `n` and a `u`, a `6` and a `9`, a `b` and a `d`—, and it
counts towards the distance with a weight of four per third of difference: a `6` and a `9` are sixteen apart and two different
letters twenty-five or more (the owner: *"the Handrwrite must also store the stroke direction, that way it will be easier to
detect the correct character"*; docs/30, docs/90).

**Who decides whether it is written or asked** are three numbers, and they can be read in `caps` so that a page does not guess
them: a candidate further than `far` is not any character of the model; the first, if it is under `near` and takes `margin` off
the second, is written alone; and the rest are the strip of three candidates. **The tap of a candidate is a new sample**: the
person has just said which letter it was, and the model learns with use (the owner: *"the user will personalise their strokes,
we need something that learns"*). **And the question is only asked by a band that is being taught** (1.1.83, the owner: *«it worked
until it did not detect which letter it was, and from then on the keyboard stopped emitting keys»*): in a page that is being written
into —no `learning`, no `teach`— a drawing the model cannot choose between is written as the nearest candidate, because a keyboard that
waits for a finger that may never come is a keyboard that types nothing; a drawing further than `far` is still refused (docs/30, docs/90).

**Why compare and not a perceptron**: with three or five examples per character —what a person draws in one go— what wins is
comparing with the examples themselves, which learns instantly and does not need any training pass; a linear classifier over a
handful of cells is a plane per letter, and `c` and `e` are not separated by any plane that holds up to tomorrow's stroke. The
model is **k nearest neighbours** over the same samples, with a distance that counts cells, strokes, proportion and the
direction of each stroke, and the day there are hundreds of examples what will have to be added is the linear head, not a
change to this.

```lua
-- **What the training app does after the 1,2 seconds** (docs/45): the drawing becomes a grid, it is seen and it is learned.
local grid = hand.grid(strokes, 420, 280)    -- what the model sees, to show it: the paper is 420x280
if grid ~= nil then
  hand.add('letters', 'a', strokes, 420, 280)      -- the letter the person has said
  local answer = hand.guess('letters', strokes, 420, 280)
  if answer ~= nil and not answer.confident then
    show_the_candidates(answer.candidates)   -- and the tap of one of them is a new sample
  end
end
```

## `gps`: the sky the board looks at (0.192.63)

**The board's GNSS receiver** —a T5S3 carries one soldered on, a `MIA-M10Q` or an `L76K` depending on the batch— and what it
says, with the two doors that govern it: turning it on and off, and **whether the clock believes it**. The `gps` table **only
exists on the board that looks at the sky**, like the `lora` one, that is, an app asks `sys.caps().gps` before drawing
anything (docs/30, docs/50).

| Call | Returns | Notes |
|---|---|---|
| `gps.caps()` | table or `nil, error` | `{chip, baud, powered, last_error}`: the name of the module (`"MIA-M10Q"`, `"L76K"` or `"unknown"` while it has not answered), the baud rate it has answered at and whether the rail is on |
| `gps.on()` / `gps.off()` | `true` or `nil, error` | **The panel's master switch** since 1.0.16: they are `cfg::set_gps_on`, that is the same saved switch as the `GPS` key of the panel, the app's button and `cfg gps on|off`, and they answer what is left. A page **cannot turn the receiver on below the key**: with the key closed `gps.info()` and `gps.sky()` give nothing and `gps.caps().powered` is false (docs/30, docs/50). **And since 1.0.18 only an administrator app turns them**: they are the panel's killswitch, and another page gets `E_PERM` and what it does is look at it (`gps.info`, `gps.sky`) (docs/30, docs/50) |
| `gps.info()` | table | **Everything the receiver says**: `fix` (whether there is a position), `quality` (0 none, 1 GPS, 2 DGPS, 4 RTK fix, 5 RTK float, 6 estimated), `lat`/`lon` in degrees and `lat_e7`/`lon_e7` as the receiver gives them, `altitude` and `geoid` in metres, `speed` in m/s, `course` in degrees and `course_name` (`N`, `NE`…), `satellites_used`/`satellites_seen`, `hdop`/`vdop`/`pdop`, `time` (`{valid, year…hundredths}`, **UTC**), `sentences`, `bad_sentences`, `powered` and —when the system has believed it— `synced_ms` (how many milliseconds ago) and `shift_ms` (how much the clock moved) |
| `gps.sky()` | table | The satellites of the last GSV: `{id, elevation, azimuth, snr, used}` for each one, which is what is drawn on a sky map |

### `mic` — the microphone of the phone (27/12/2026)

**Only the board that is a phone has it** (`android-device`, `sys.caps().microphone`), and the table does not exist on the
rest: an app that offers a key of voice asks `sys.caps().microphone` first (docs/30, docs/50, docs/86). The manifest asks
for the table with `"mic"` in `permissions` and for the hardware with `"microphone"` in `needs`. The door to Android is an
`AudioRecord` (`HostAudio.java`, the permission `RECORD_AUDIO` is asked for at the start and granted once by the person);
without the permission the recorder opens nothing and `mic.caps().allowed` says so.

| Call | Returns | Notes |
|---|---|---|
| `mic.caps()` | table or `nil, error` | `{present, allowed, hz, format, microphone}`: whether the board records, whether the platform lets this app do it, the rate a WAV is made at —**16 000 hertz**, one channel and sixteen bits a sample, the wideband of a voice note of the phone— and **`format`**, `"ogg"` on a phone that records Ogg Opus and `"wav"` on a board of samples (docs/86) |
| `mic.start([ms])` | `true` or `nil, error` | **Open the recorder for at most `ms` of sound** (`15 000` if it is not said, and never more than that): the sound of one recording is kept in the kernel until the next `start`, and what comes after the ceiling is not read. The block —a hundred and twenty-eight thousand bytes for an Ogg file, four hundred and eighty thousand for the samples of a WAV— is asked from the memory at the first `start` of a board that has a microphone and given back when the board boots again (docs/75) |
| `mic.pump()` | integer | **What has been said since the last call**, in milliseconds, and **it never waits**: a page reads the microphone in its own loop, which is what lets the glass go on answering while the person speaks. **On a phone that records Ogg Opus the file is only written when the recorder closes**, so this is the time the recorder has been open and the ceiling closes it here (docs/86) |
| `mic.stop()` | integer | Close the recorder and answer the milliseconds recorded |
| `mic.sound()` | string or `nil, error` | **The recording as the file that travels**: on a phone of Android 10 and on **Ogg Opus** —the file the platform wrote, as it is— and on a board of samples a **WAV** —a header of forty-four bytes, PCM, one channel, sixteen thousand hertz, sixteen bits, and the samples—. `mic.caps().format` says which. Nothing answers `E_INVAL` with «nothing has been recorded yet» |

**Ogg Opus and not a WAV** (27/12/2026, the owner: *«I no pot ser que android tingui ja la possibilitat de rebre en opus?»*):
Android writes Ogg Opus with `MediaRecorder` since API 29 —`OutputFormat.OGG` is «Opus data in a Ogg container» and
`AudioEncoder.OPUS` came with it—, and the speech service takes exactly that container. A note of fifteen seconds at
twenty-four kilobits is **forty-five kilobytes** instead of the four hundred and eighty of PCM, it is what a voice note of
WhatsApp or Telegram carries, and the encoder of Opus works at forty-eight thousand hertz, so the wideband is whole. A
phone of before Android 10 keeps the WAV: the kernel asks `IMicrophone::opus()` and `mic.caps().format` says which.

**Why sixteen thousand and not eight** (27/12/2026, the owner: *«Diría que no m'entén gaire bé... quina qualitat usen
telegram o whatsapp?»*): the service takes 8 000, 16 000, 22 050, 24 000, 32 000, 44 100 and 48 000 Hz and detects the
language from the audio (there is no language parameter). Eight thousand was tried first and it is the telephone band —
what a phone call carries: the consonants live above four thousand hertz and the recorder cuts them, so the words came out
wrong. Sixteen thousand is the wideband of a voice note of WhatsApp or Telegram (Opus, mono, 16 000 hertz) and what a
recogniser is tuned for; the audio leaves the board in the body of a POST and every byte of it is paid for, so the two
rates above it —22 050 and up— are not sent: they double the data for a band a recogniser does not need. A stereo
recording is recognised by its left channel alone, so one channel is sent as well. **The service has no Catalan** among its
languages —it lists Chinese, Cantonese, English, Japanese, Korean, German, French, Spanish, Portuguese, Italian, Russian,
Arabic, Hindi, Indonesian, Vietnamese, Thai, Turkish, Malay, Filipino, Polish and Hungarian—, so a phrase in Catalan is
written down as the nearest language it knows (docs/86).

### `notif` — the notifications of the phone (26/12/2026)

**Only the board that is a phone has them** (`android-device`, `sys.caps().notifications`), and the table does not exist on
the rest: an app that draws them asks `sys.caps().notifications` first (docs/30, docs/50, docs/85). The manifest asks for
the table with `"notif"` in `permissions` and for the hardware with `"notifications"` in `needs`. The door to Android is a
`NotificationListenerService` (`HostNotifications.java`), which the system binds once the person grants the access in the
settings of the phone; without that access nothing arrives and `notif.caps().enabled` says so.

| Call | Returns | Notes |
|---|---|---|
| `notif.caps()` | table or `nil, error` | `{present, enabled, posted, dropped}`: whether the board reads notifications, whether the person gave the app the access, and how many have arrived and how many were lost since the boot —which is what tells «nobody has written to me» from «the access is not given»— |
| `notif.list()` | table | **The notifications the phone has right now** (26/12/2026): the shade, newest first, one record each (see **A record** below). It is a **snapshot and not the stream of `next`**: a page that opens when the phone has been quiet for an hour has to show what is there and not what has arrived since the page opened. Up to 24 records fit in the answer |
| `notif.ask()` | `true` or `nil, error` | **Opens the page of Android's settings where the person grants the app the access** to the notifications of the phone, which is the only way out of a page that has none because nobody gave it (docs/85) |
| `notif.next()` | table or `nil, "no more notifications"` | **The oldest record nobody has read**, taken out of the queue: the same record as one of `list()`. **A record is taken out**: asking twice does not give the same one twice |
| `notif.forget()` | `true` | **The queue thrown away**: what a page that has read them all does |

**A record** (26/12/2026, the owner: *«Amplia l'app de Notifications, vull tota l'informació que té la notificació»*):

| Field | What it is |
|---|---|
| `app` | the package that posted it (`com.android.settings`) |
| `label` | the name the phone calls that app (empty when the phone does not know it) |
| `title`, `text` | what the notification says: its title and its **short** line |
| `big_text` | **the whole body** (`EXTRA_BIG_TEXT`), which is what a notification of several lines carries —the short `text` is its summary—; empty when it has none |
| `lines` | **the lines of an inbox** (`EXTRA_TEXT_LINES`: the messages of a conversation, the subjects of a mail), joined with ` \| ` |
| `subtext` | `EXTRA_SUB_TEXT`, the line a notification that is part of a group says (`2 new messages`) |
| `channel` | the channel of the app on Android, by its name (`Battery`) or its id when it has no name: it is where a person turns those notifications on and off |
| `category` | `Notification.category`: `msg`, `call`, `alarm`, `progress`, `event`… empty when the app names none |
| `actions` | **the buttons of the notification** (`Reply`, `Mark as read`), joined with ` \| ` |
| `group` | `Notification.getGroup()`: two notifications of the same conversation carry the same |
| `when_ms` | the moment it was posted, in **milliseconds since the epoch** —zero when nobody has told the board what time it is— |
| `number` | the badge Android draws on the icon, zero when the app gives none |
| `progress`, `progress_max` | the bar of a task in progress, both **-1** when there is none |
| `color` | the colour the app asks for (`0xRRGGBB`), zero when it asks for none |
| `importance` | how important the phone says it is: 0 `none`, 1 `min`, 2 `low`, 3 `default`, 4 `high`, 5 `max`, **-1** when the phone does not say |
| `ongoing`, `foreground`, `silent`, `clearable`, `summary`, `indeterminate` | the flags as booleans: a task in progress, an app that keeps itself alive with it, no sound and no vibration, the person can swipe it away, it holds a conversation together, a bar with no number |
| `removed` | the phone took it away and not that it arrived, which only the stream of `next()` knows |

The strings are cut to the size of the record of the board (a `big_text` of six hundred bytes is a message the board
cannot carry whole), and `notif.list()` crosses to Android once for the whole shade (docs/50, docs/85).

### `launcher` — the phone as a home screen (26/12/2026)

**Only the board that is a phone is a launcher** (`android-device`, `sys.caps().launcher`), and there the table does not
exist on the rest: an app that draws a grid of the phone's apps asks `sys.caps().launcher` first (docs/30, docs/50,
docs/85). The manifest asks for the table with `"launcher"` in `permissions` and for the hardware with `"launcher"` in
`needs`. The app of the phone declares the HOME intent (`android.intent.category.HOME`), so Android offers it as a home
screen; **choosing it is the person's** and `launcher.ask_home()` is the door to the switch.

| Call | Returns | Notes |
|---|---|---|
| `launcher.caps()` | table or `nil, error` | `{present, is_home, count}`: whether the board is a phone, **whether this app is already the home screen of the phone** and how many apps the phone has |
| `launcher.apps()` | table | The apps of the phone that have a launcher entry: `{id, label}` each, where `id` is the package (`com.android.settings`) and `label` the words the phone calls it. It is a list and not a stream: a page draws a grid of them. **Up to 256 apps** —a phone has two hundred— and `caps().count` says how many there are; from Android 11 the phone gives only the packages it is asked for, which is what the `<queries>` of the manifest of this app names (docs/85) |
| `launcher.icon(id)` | string of bytes or `nil, error` | **The picture of an app of the phone** (26/12/2026): the PNG that Android drew for the icon of its launcher entry —96 pixels a side, the drawable and not a bitmap of it, so the mask of an adaptive icon is applied— which the app writes into its own ground with `fs.write` and packs once with `fs.pack`. An app the phone has no picture for is a `nil` and the reason, which is a cell with the first letter and not a page without a grid |
| `launcher.run(id)` | `true` or `nil, error` | **Starts an app of the phone** by the `id` that `apps()` gave, with the intent its launcher entry asks for. An app the phone does not have is a `nil` and the reason |
| `launcher.home()` | `true` or `nil, error` | **The door back to the home screen of the phone**, whoever the home is |
| `launcher.ask_home()` | `true` or `nil, error` | Opens the page of Android's settings where the home screen is chosen |

### `access` — the accessibility service of the phone (26/12/2026)

**Only the board that is a phone has it** (`android-device`, `sys.caps().accessibility`), and the table does not exist on
the rest: the manifest asks for it with `"access"` in `permissions` and for the switch with `"accessibility"` in `needs`
(docs/30, docs/40, docs/50, docs/85). Android opens the screen of the whole device to one thing only, an
`AccessibilityService` (`HostAccessibility.java`), which the person turns on in the settings of the system and which the
system binds; `takeScreenshot` is what gives the picture of what the phone is showing —another app and not this board's
page— and it is the door of this table.

| Call | Returns | Notes |
|---|---|---|
| `access.caps()` | table or `nil, error` | `{present, enabled, bound, screenshot, tree}`: whether the board has the accessibility service of a phone, whether the person turned it on, **whether Android has it bound right now** (27/12/2026: the switch can say «on» over a service in the list of crashed ones —the process was killed and the system does not bind it again until the person turns the switch off and on—, and then every door answers nothing), whether the service of the phone can give a picture of its screen (`canTakeScreenshot`, Android 11 and up) and **whether it gives the tree of its windows** (27/12/2026, `canRetrieveWindowContent`, which the service of this app declares) |
| `access.screenshot(path)` | bytes, name or `nil, error` | **A picture of the screen of the phone**, in PNG, written at `path`: `.png` is put on a path that says no extension and any other extension is refused with its reason (`E_INVAL`). The answer is **how many bytes** were written and **the name the file has** —the one a person reads, with the extension that was put on—. **The picture goes into a file and not into a string**: a screen of a phone is a megabyte or two of PNG and the free memory of this board is a hundred and sixty kilobytes, so the bytes are written as they arrive (docs/50, docs/75). A picture that fails halfway is erased: half a PNG is worse than no file. **The path goes through the same door as `fs.write`** (26/12/2026): the ground of the app (`/data/<id>/`), its settings and the raw memory, and nothing else (docs/70) |
| `access.ask()` | `true` or `nil, error` | Opens the page of Android's settings where the person turns the service on, which is the only way to get it: the board cannot grant it to itself (docs/85) |
| `access.tree()` | table or `nil, error` | **The tree of the window in front of the phone** (27/12/2026): `window` —the package that owns it—, `count` and **one record per control**, in the order of the walk that the actions use (see **A node** below). `E_MEM` when the block of the tree does not fit in the memory of the board and `E_IO` when the phone gave none (docs/30, docs/50, docs/85) |
| `access.act(id, what[, text])` | `true` or `nil, error` | **An event to a control of the phone**: `click`, `long_click`, `set_text` (the words in the third place), `scroll_forward`, `scroll_backward` and `focus`, on the node whose `id` the tree gave. **A node that cannot be clicked lends the action to the first ancestor that can**, which is how a person presses a row drawn as text inside a button (docs/30, docs/85) |
| `access.global(what)` | `true` or `nil, error` | **An action of the system**: `back`, `home`, `recents` and `notifications` (docs/30, docs/85) |

**A node** of `access.tree()`:

| Field | What it is |
|---|---|
| `id`, `parent` | Its place in the walk of the tree and the `id` of the node it hangs from (`-1` is the root). **An `id` is the walk of the moment**: it is the same control while the phone has not changed what it shows |
| `depth` | How deep it is, the root at zero |
| `class` | The class of the control on the phone (`android.widget.Button`) |
| `text`, `desc` | The words it says and the description it carries —the one a screen reader reads aloud and the one an icon of the phone has— |
| `res` | The name of its resource on the phone (`com.android.settings:id/title`), what identifies a control of an app whose screen a person knows |
| `x`, `y`, `w`, `h` | Its rectangle **in the pixels of the screen of the phone**, which is 1080 × 2400 and not the 540 × 960 of this board's page (docs/85, docs/86) |
| `click`, `long_click`, `enabled`, `checkable`, `checked`, `scroll`, `focusable`, `focused`, `edit`, `selected`, `visible` | What it is and what it can be told to do, which is the set of actions of `AccessibilityNodeInfo` that this table answers |

The picture and the tree are counted in the meters as `access.shot` and `access.tree`, which are the slowest of the doors
of the phone: one is a whole screen of Android compressing a PNG and the other is the walk of its windows (docs/30,
docs/50). **The tree is read into a block of its own** —thirty-two kilobytes asked from the extra memory the first time
it is asked for— because a screen of a phone is a hundred nodes and a tree that does not fit says so instead of being cut
in half (docs/30, docs/75).

- **Why it is read on every turn**: this board **does not have the module's interrupt line connected** —the manufacturer's
  pinmap only carries the UART— so the kernel does `gps::poll()` on every turn and the page only decides when it draws (docs/50).
- **Who believes the time**: `cfg.gps_sync()` (the Settings→Clock switch and `cfg gpssync on|off` at the prompt). On, a good date
  sets **the clock's epoch —which the HAL also saves to the chip's RTC— and the time zone with the longitude**, because NMEA
  carries no zone and the sun does: the longitude rounded to the hour is what is saved, and the log says so
  (`[I][GPS] the clock is the sky's: …` and `and the hour of the person is the sun's: longitude …`). **Nothing is touched if the
  clock was already there to less than two seconds** nor more than once a minute (docs/30, docs/60).
- **And at the prompt**: `gps` says the module, whether it is on, the position or why there is none, the sky, the satellite time
  and when the clock has believed it; `gps on` and `gps off` are the two doors (docs/30).
- **The receiver that stays on** (1.0.12, the owner: *"Make the GPS able to keep working in the background … a button like the
  bluetooth and wifi one is the way"*): `cfg.gps([on])` is the receiver's **saved** switch —the same as `cfg gps on|off` and as
  the button of the `gps` app— and it is the sibling of `cfg.wifi`: turning it on starts the module for real and turning it off
  lets it go, and the word stays in the store (`cfg/gps`). **On means the system reads the sky on every turn and writes every new
  position to the card's log without any app asking for it** —the log used to be an app's door and now it is the system's
  (docs/70)—, and it is what lights the GPS sight in the bar (which goes off if the module is only on for the sky's clock: the
  sight says **in use** and not **with current**, docs/50). A module that does not answer at once **does not undo the choice**:
  the `gps` watcher tries it again with a wait that doubles up to eight minutes, and the bar's icon shows the real module and
  not the word (docs/30, docs/50).

## `epub`

**A book from the disk, one of its chapters and a page of the chapter drawn on a canvas** (7/11, 0.132.0). It is the
reader's door: the engine —the zip, the tokeniser and the paginator— is the system's and the app only asks for pages.

| Call | What it does |
|---|---|
| `epub.open(path)` | opens the book from an absolute path (`/littlefs/epub/x.epub`); `true`, or `nil` and the reason |
| `epub.entries()` | how many entries the book has |
| `epub.name(i)` | the name of entry `i` (counting from one) |
| `epub.first_chapter()` | the name of the first file that looks like a chapter |
| `epub.chapter(name)` | **inflates** that chapter and says how many bytes it has |
| `epub.read(name)` | **a small chip of the whole book** (`META-INF/container.xml`, the OPF, the index, a style sheet): the bytes, or `nil` and the reason (0.142.0). The block is the book's —it is asked for the first time and it is 64 KB— and the door makes a copy of it into a Lua string |
| `epub.picture(canvas, name)` | **a picture of the book on the canvas, by its full name inside the book** (`OEBPS/img/cover.png`) and **centred**: `true`, or `nil` and the reason (0.144.0). It is the cover: the name comes already resolved from the OPF and not from a chapter, and **the picture keeps its paper** (it is not inverted on the dark page; docs/46, C7 and C9) |
| `epub.thumbnail(name[, max])` | **the book's den, written next to the book** (0.146.0): the picture `name` scaled to `max` pixels on the longest side (`64` if not given, and 256 as a ceiling) and saved as an `ICS1` in a hidden file with the book's name inside, `.<book file>.cache.ics` (`/epub/.la-vaca-cega.epub.cache.ics`). Returns `true` when the den is there —written now, already there or no room for it— and `nil` and the reason when the picture cannot be read. **The system writes it because an app does not write next to the book** (docs/46, C11), **it does not rewrite it if it is already there** and **it asks for the space before scaling**; whoever wants reads the den, because it is a picture of this system |
| `epub.font(name)` | **the font that the book carries** (0.150.0, docs/46 D6): the zip entry `name` —a TrueType, an OpenType or a **WOFF**, which the kernel opens table by table— turned into a **face**, which is the same object that `ui.load_font` returns (`font:release()`, and it is given to `epub.page` as `face` or `title_face`). **An app's three faces are three for both doors**: a book face takes one of the three places. `nil` and the reason when the book does not carry that file, when it is a **WOFF2** (it is Brotli, and this system has none) or when the face cannot be read |
| `epub.page(canvas, from, opts)` | lays out a page from byte `from` and **draws it on that canvas**; returns `next, ended, used, has_picture, overlap`. **The fifth is from 1.1.48** (docs/46 C20): with `overlap = n` in `opts`, the byte of the first word of the last `n` lines of the page —what makes the next page start two lines earlier and the thread of a paragraph not be lost—, or `-1` when none has been asked for (that is, an app that does not ask for it has to change nothing) |
| `epub.anchor(chapter, name)` | **the byte where a name of the chapter is** (1.1.48, docs/46 C14): the `id="cap3"` of a tag or the `<a name="nota7">`, with the byte of its `<`, which is where the page that jumps there has to start. `nil` and `E_NOTFOUND` when the chapter or the name are not there. The chapter is inflated and walked once, so the answer arrives in one turn and no table is needed |
| `epub.word(x, y)` | **the word of the composed page under a point** (1.1.48): `{at, after, text, x, y, w, h}`, with the bytes of the word and of the next one —so the selection of one word is `[at, after)` and of three is `[first.at, last.after)`— and its box. The coordinates are **of the page's paper** and not of the view; `nil` and `E_NOTFOUND` when there is no word there. **And the door** (1.1.82, docs/46 C22): `link` is the `href` of the `<a>` that has the word inside —as the book writes it, with the `#fragment` if it has one— or `nil` when the word is not a link, which is what the reader looks at before deciding whether the finger that has landed on the text opens a note |
| `epub.mark(canvas, from, to[, level])` | **the line of an annotation** (1.1.48, docs/46 C17): two pixels of ink —or of paper, if `level` is 15, which is what a dark page needs— **under each word of the composed page that falls inside the span `[from, to)`**, and not a straight line from one side to the other: the words of a line have their holes and the line respects them, and a word with a tail (`p`, `g`) does not cross it. Returns true when there was some word of the span on this page —false means the mark is on another one, and then nothing has been drawn— |
| `epub.garbled()` | **whether the words of the open chapter are text** (1.1.82, docs/46 C23): true when the chapter is neither UTF-8 nor Latin-1 —a UTF-16 file, a span of binary—, that is, what is seen on the page is not the book. The signal is not "it is not UTF-8" (a book from the nineties is not and it reads fine) but the bytes that neither of the two encodings uses as a letter: the controls, `0x7F` and the five that Windows-1252 has undefined, and more than 1 % of the chapter is what makes it say yes |
| `epub.text_of(from, to)` | **the words of the chapter of a span** (1.1.48, docs/46 C17): the bytes `from..to` with the tags out and the spaces between the words put in by this system, which is what is saved with an annotation and what the book's list shows. Returns a string (empty if the span has no words) and the chapter has to be open |
| `epub.close()` | closes the book and gives the memory back |

`opts` is `{face, title_face, small_face, scale, title_scale, small_scale, indent, measure, dark, overlap}`, and each field has
a default value (the system's face and the steps of a book page). The faces are **the object that `ui.load_font` returns**, not
a number. `measure = true` lays out and does not draw (to count or to go backwards), and **`dark = true`** (0.137.0) draws
**the same page with ink and paper swapped**: the same text in the same places, white ink and black paper —which is what the app
has to leave on the canvas with `cv:clear(0)`— and **the plates inverted when copying them** (docs/46, C9).

**The reading position is a byte inside the chapter** and not a page number: `epub.page` returns `next`, which is the byte
where the next page starts. A reader saves `(chapter, byte)`. When `ended` is true the chapter is over.

There is **a single open book** in the system: the chapter is half a megabyte of extra memory and the reader is one. That is
why the module acts as the book and no object with a metatable or `__gc` is needed: `open` closes whatever was there.

What the reader **does not** do: neither CSS, nor columns, nor hyphenation, nor vertical text (docs/46, A2). Images **are**
decoded since 0.133.0 and drawn on the page. **The OPF is not read by the system**: the app reads it with `epub.entries`,
`epub.name` and `epub.read`, and **the order of the chapters is the book's `spine`**, not the file names' (0.142.0, docs/46
C2).

## `qr`
| Call | Returns | Notes |
|---|---|---|
| `qr.encode(text[, level[, mode]])` | table or `nil, error` | `level`: `"l"`, `"m"` (default), `"q"`, `"h"`; `mode`: `"auto"` (default), `"numeric"`, `"alnum"`, `"byte"`. **Since 0.190.202 the four kilobytes where the symbol is drawn are asked for by this call and returned on the way out** —from `pal::extra_memory()`, that is from the PSRAM when the board has it—, and what can happen is that there is no room: that is `nil, E_NOMEM` and the app has to do nothing more than not draw the code (docs/75) |
| `qr.caps()` | table | `{max_version=20, max_side=97, limit=4096, levels="lmqh"}` |

`qr.encode` returns `{side, version, mask, level, mode, modules}`:

- **`modules`** is a string of `side × side` characters `'0'` and `'1'`, row by row: module (0,0) is
  the first character. A table of tables would cost one allocation per module, and that in a 64 KB
  heap does not hold (docs/75).
- **`mode`** is the one that has been used for real: `"auto"` picks the densest that fits (numbers
  go at 10 bits for every three digits, alphanumeric at 11 for every two characters, byte at 8 per
  character). A forced mode that cannot carry the text gives `E_INVAL` instead of switching by itself.
- **`level`** is the real correction level (how much of the symbol can be dirtied and still read). With
  more level, a bigger symbol for the same text.
- **An app's limit is 4 096 modules** (`limit`, a 64×64 symbol, version 11): more than that does not
  fit under the VM's ceiling and `E_TOOBIG` is answered. The **system** does not have this 4 096 limit: it can
  draw up to version 20 (97×97).
- The text has to be UTF-8/bytes; the **kanji mode is not there** (it needs a conversion to Shift-JIS that
  this project does not have yet) and it is not invented: if it is ever needed, it will be one more call.

## `json`

| Call | Returns | Notes |
|---|---|---|
| `json.get_string(text, key)` | string or `nil` | Translates the escapes —`\n`, `\t`, `\r`, `\b`, `\f`, `\"`, `\\`, `\/` and **`\uXXXX`** (26/12/2026: the code point goes out as UTF-8 and a pair of surrogates as the letter they are, which is how a service that writes its JSON with the ASCII of the document sends an `é` or an emoji), and **no ceiling**: the value is built as it is read, so a paragraph of two kilobytes arrives whole (docs/75). The key counts at any depth of the text, so a value inside a list of objects is found too |
| `json.get_int(text, key)` | integer or `nil` | Only numbers without a decimal part |

**There is no `json.decode`**: building a document's tree costs RAM, and the system reads manifests
of four keys without a tree (docs/75). If an app needs a tree, it is discussed and the number is looked
at first, like everything that grows.

## `rle`

**The system's compressor, the way `zip` is for a container** (0.189.6): a byte *run-length*, which is
what an icon cache —paper nibbles with a dark mark in the middle— asks for. It lives in `lib/rle`, it has no memory
allocation and whoever wants uses it, the kernel included (docs/75).

| Call | Returns | Notes |
|---|---|---|
| `rle.pack(text)` | string or `nil, error` | The compressed text: **`R`, `L`, `E` and the size it decompresses to** (seven bytes) and then the runs. `""` for an empty text; `E_NOMEM` if there is no room for the temporary block |
| `rle.unpack(text)` | string or `nil, error` | The whole text, or `E_INVAL` if what has been read is not a stream of runs or it is cut. **The size is asked for before decompressing**, so a stream that lies does not get to make half an image |

- **The format is PackBits**, what a control byte says on its own: a control from `0..127` is a **literal run**
  of `control + 1` bytes that come as they are, and one from `128..255` is a **repeat** of the next byte `257 - control`
  times (from two to one hundred and twenty-nine). A run of three equal bytes or more is a repeat and the rest is literal,
  so the worst case grows **one byte every one hundred and twenty-eight** (`rle::packed_capacity`). The same `RLE` that
  Windows BMPs read, but with its own header so that a blob of this house can be recognised.
- **`rle` is not a `zip`**: `lib/inflate` decompresses deflate and it is used by `.epub`, `.woff` and PNG; an
  icon cache is not worth a thirty-two kilobyte window of history and a Huffman table, and a paper image
  is exactly what a run-length does well. **The image decompressor did not have one to reuse**: the BMP
  reader **refuses the format's RLE** (`kUnsupported`, `lib/img/src/bmp.cpp`) and PNG does not have it —it is deflate—, so
  `lib/rle` is what was missing and not what was already there (docs/30, docs/75).
- **The temporary block is from the extra memory and it is given back before returning**: what is compressed is the size of the
  cache, and a block asked for and returned inside the same call is not an allocation that stays (docs/75).

## `camera`: the image's sensor (1.1.0)

It is only there on the board that has one —`sys.caps().camera` says so before—, and the list of commands is **the same table** as
the one of `/control/` of the web service (docs/47). Permission `camera`, hardware `camera`.

| Call | Answer |
|---|---|
| `camera.caps()` | `{camera = true, sensor = "OV3660"}` |
| `camera.begin{size = "svga", quality = 12}` | opens the sensor (the sizes: `qqvga`, `qvga`, `vga`, `svga`, `xga`, `uxga`) |
| `camera.ready()` | whether the sensor is open |
| `camera.set("hmirror", 1)` | a command by name, with its range; `nil, {code = "E_RANGE"}` if it does not fit |
| `camera.get("quality")` | the value it has |
| `camera.flash(true)` | the board's LED, which here is the flash |
| `camera.sleep()` | puts it to sleep now (it comes back by itself after sixty seconds without use) |
| `camera.status()` | `{camera, ready, open, asleep, size, quality, pictures, idle_ms}` |

**The frame has no door in Lua on purpose**: a hundred kilobyte JPEG in a string is the hole that killed Paint with the
capture of a drawing. Whoever wants it is the web service, which sends it from the PSRAM without copying it (docs/47, docs/75).

## `web`: what this board listens to (1.1.0)

Permission `web`, service `net_web`. Without the stack, the table does not exist and `web.start` cannot even be named.

| Call | Answer |
|---|---|
| `web.start{port = 443, key = <key>}` | `{port, tls, fingerprint}` or `nil, {code = "E_WEB"}` |
| `web.stop()`, `web.status()` | stop and know how it goes (`on, port, tls, fingerprint, requests, pictures, refused, bytes_out`) |
| `web.key()`, `web.rotate_key()` | the key it has and a new one |
| `web.route("GET", "/la_meva", fn)` | **a page of the app**: `fn` receives `{method, path, query, client}` and returns `{status, type, body}` |
| `web.poll()` | the app's turn: it answers the parked requests. Without this call, the app's routes give 503 |

**The path is split by the server**: `query` arrives whole (`key=…&size=vga`) and `hal::web_query`/`web_field` read it. The body of
the answer is copied when `web.poll()` returns, that is, **4 KB is the maximum of an app's page** (docs/47).

## `mdns`: the name of this board on the network (1.1.0, on every band with radio since 1.1.9)

Permission `mdns`, service `net_mdns`. **It is there on all the bands that have wifi** (1.1.9, the owner: *"MDNS FOR ALL THE BOARDS
WITH WIFI"*): what decides whether a band carries it is `-DLUNOK_MDNS=1` in its environment and the `espressif/mdns` component
being there, and a board with radio that does not announce itself is a board that the others cannot find.

| Call | Answer |
|---|---|
| `mdns.start([name])` | announces this board; without a name, the one of `sys.name()` |
| `mdns.service("_lunokcam", "_tcp", 443, {kind = "camera"})` | a service with its TXT (**eight pairs at most**, since 1.1.7; four before, and what the camera said about itself was lost on the way). **`key` is refused** |
| `mdns.find("_lunokcam", "_tcp", 1500)` | `{{name, host, port, address, txt}, …}`: who is there. **`address` is the IPv4 that came with the answer** (1.2.2), and it is what a URL wants: `host` can be a name without the `.local` that the resolver does not know how to resolve, and `getaddrinfo` with that returns `202` | **There is no need to have announced yourself before** (1.1.10): if the mDNS stack is not on yet, the question is raised with the board's name and **without any service inside** — whoever only wants to see does not have to announce anything, but without the stack `mdns_query_ptr` cannot even send the question, and that was making an app that only asks receive a refusal that looked like an empty house of cameras | **`txt` is a single string** `key=value;key=value` (and what fits is three hundred and twenty bytes, which is what makes a camera's certificate fingerprint fit) |
| `mdns.stop()` | stops announcing |

## `net`

| Call | Returns | Notes |
|---|---|---|
| `net.caps()` | table | `{wifi, http, tls, prov}`: a bit is only true if the board has it for real |
| `net.connect(ssid[, pass[, ms]])` | **promise** | Resolves with `true` when the network is up; 20 000 ms by default. **Does not touch the list of saved networks**: a key given there is used for this connection and nothing more, and whoever wants it saved has to go through `net.add` —a page that lets the key of a network in the list be corrected and calls `net.connect` makes it work now and fail again tomorrow, which is what the `wifi` app had to fix in 0.200.59 (docs/30, docs/50)— |
| `net.provision([pop[, service[, ms]]])` | **promise** | Opens the provisioning AP and resolves when the board **is on the network**; 180 000 ms by default |
| `net.provisioned()` | boolean | The board already has a saved network |
| `net.ntp([server[, ms]])` | **promise** | Sets the clock with a time server (`pool.ntp.org` by default) and resolves `true` when the clock is already there. It does **not** leave the radio on: the answer is a time, not a connection. **Since 0.174.0 the promise resolves for real in an app**: until then the bridge did not save it where the network looks for it and a `net.ntp():await()` waited forever, while the console's `ntp` command answered (found by the `tz` app's case, docs/85) |
| `net.add(ssid[, pass[, ms]])` | **promise** | Saves the network to the board **and connects to it**, with no app in the middle |
**Everything goes through a queue.** `net.connect`, `net.scan`, `net.add`, `net.provision`, `net.forget`,
`net.ntp` and `net.connect_stored` do nothing at once: they enter a **request queue** of the kernel,
which does **one at a time**. If the radio is free, the request starts at once (that is why a `net.status()`
just after asking already says `connecting`); if not, it is refused with `E_BUSY`, because an app has **a
single promise slot** and queueing a second one would be leaving a promise that would never resolve.

**The radio never stays on for anyone.** When the queue empties, it disconnects and switches off. A
task that needs the network —`net.ntp` and `http.get`— **asks for it itself**: first it
connects with what the board has saved and then does the work, all inside the same request. There is no
"I am connected" state that lasts: being on a network is something a task does for a while
(docs/75, docs/90).

| `net.scan([ms])` | **promise** | Resolves with **how many** access points can be read afterwards with `scan_record`. It is always a number: a scan that finds nothing answers `0` (never `true`, which would crash a `for`) |
| `net.scan_record(i)` | table or `nil` | `{ssid, rssi}` of network `i` (1 to N) of the last scan |
| `net.stored()` | string or `nil` | The **name** of the network the radio has in its copy, which is the last one that answered |
| `net.known()` | table | **The networks the board knows** (0.200.56): a table of `{ssid, pass, last}` in the order of the list, with `last` true on the one that worked last —the pointer of the round—. **The key is there** because it is what the `wifi` command already shows and a network whose key cannot be seen cannot be checked; the page that shows it hides it. It is the list of the `wifi` app, which is who uses it (docs/50) |
| `net.connect_stored([ms])` | **promise** | **The round through the list of networks** (0.200.47): it starts with the last one that worked, tries each saved network a single time and stops at the first one that comes up |
| `net.forget([ssid])` | `true` or `nil, error` | **Erases one network or all of them** (0.200.56): with a name, it takes it out of the list **and out of the driver's copy** —the path of `wifi forget <name>`— and the others stay; without a name, it empties the whole list. It goes through the queue like the rest and **it does not ask for the radio**: taking a saved network out is not connecting to it. It is a decision of the person and not a side effect (docs/50) |
| `net.disconnect()` | `true` or `nil, error` | Lets the radio go |
| `net.status()` | string | `"off"`, `"connecting"`, `"up"` or `"failed"` |

- **`net.connect` never blocks**: it starts the association and returns at once. The kernel looks at how it goes
  on every turn, and the **deadline is counted by the system**, not by the radio: if it arrives before the network, the
  attempt is dropped and the promise fails with `E_TIMEOUT` (and the radio disconnects).
- **One attempt at a time**: if there is one running, `net.connect` gives a promise that already carries
  `E_BUSY`, without touching the first one.
- **Errors arrive as a throw**, like every promise (`await` throws, docs/30 §promises): they are
  collected with `pcall`. Codes: `E_UNSUPPORTED` (the board has no radio), `E_BUSY`, `E_NONET` (the network
  has refused) and `E_TIMEOUT`.
- **If the app dies while connecting**, the attempt is dropped: nobody wants it and the radio must not
  stay on for nothing (docs/75).

`net.ip()` and `net.rssi()` (1.1.0): **where the board is** and with what signal. The address is given by the DHCP and not by the
configuration, so a board that has not come up yet answers `E_NONET` instead of an invented number. It is what a camera publishes
when mDNS does not arrive (docs/47).
### Provisioning: the network is carried by the phone

The password **is not written anywhere in the repository**. The board opens its own access point and
**Espressif's app** (ESP SoftAP Provisioning, Android and iOS) hands it the network:

1. The `provision` command (or an app with `net.provision('lunokos', 'lunokos-prov')`) opens the
   provisioning **over Bluetooth**, which is what the manufacturer recommends (docs/50).
2. On the phone: open the app, choose the device `PROV_xxxxxx`, write the **proof of possession**
   (`lunokos`) and the network and the password.
3. The promise resolves **when the board is on the network**, not when it receives the password: if the association
   fails, the app gets `E_NONET` and the credentials stay saved to try again.

- **Where the credentials go** (0.200.47): **the list of networks is the system's** and it lives in the NVS (`lunoknet/list`,
  with `lunoknet/last` for the pointer) and **what a phone provisions enters it when the provision ends** (0.200.48): the system
  asks the driver for the pair and saves it as one more network. `wifi forget` without a name empties the list and the driver's
  copy; with a name, it takes one out. The key stays **inside this list and in the driver's copy** and travels nowhere else: what
  the `wifi` command does is show it, because a network whose key cannot be seen is a network that cannot be checked
  (0.200.49).
- **The POP is what stops somebody else from provisioning the board** while the AP is open. The ATOM has no
  screen to show a different one every time, so it is a constant of the app: **change it**
  if this moment worries you.
- **A board that already has a network does not open the AP again**: `net.provision()` connects there directly with
  what it has saved.
- **After a restart it does not connect by itself** (yet): the app that wants a network calls
  `net.connect_stored()`. Turning the radio on at boot is an energy decision and it is taken at M6
  with the number in hand.
- **`net.scan()` resolves with a number**, not with a list: to know whether the radio sees anything that is
  enough, and the list does not fit in a 64 KB heap. It is the first question when an app on the phone
  shows an empty list.
- **`net.add(ssid, pass)` is the path that does not depend on the phone**: it saves the network to the board and connects
  to it in a single promise. It is useful when Espressif's app cannot list the networks (the list
  is asked **of the board**, and if the scan fails the app shows an empty list), and it is useful for a
  board with nobody in front of it. The `wifi add` command does it with the name and the password on the
  serial port — with the warning that **the password is seen while it is typed**, which is the price of having no
  screen.

## `http`

One page, and that is all: one call, one promise, and the answer is the status code and the body.

| Call | Returns | Notes |
|---|---|---|
| `http.get(url[, max_bytes[, ms]])` | **promise** | Resolves with `{status, body, bytes}`; **16 384 B** of body and **20 000 ms** of deadline by default. **And the second place can also be a table** (1.1.7): `{max_bytes =, ms =, cert =, insecure =}` |
| `http.download(url, path[, ms])` | **promise** | Resolves with `{status, path, bytes}`; **the whole page goes to the file** and does not pass through the heap, however long it is. The third place can also be a table `{ms =, cert =}` (1.1.7) |
| `http.post(url[, ms \| options])` | **promise** | Resolves with `{status, body, bytes}` like a page. A number is **a command** (0.199.3): `POST` with an empty body, which is what a media server asks for `PlayPause`, `Seek` or `ToggleMute`. **A table** (26/12/2026) is a request that carries something: `{body =, headers = {Name = value}, ms =, max_bytes =}` |

- **It goes through the queue like the rest.** There is no need for `net.connect` before: the request carries the network
  itself (with what the board has saved) and lets it go when it finishes (docs/75).
- **`http.post` carries a body and its headers since 26/12/2026** (asked for by the chat app of DeepSeek): the second place
  is a table with `body` —a string— and `headers`, a table of `Name = value` pairs. It was born as a command with an empty
  body for Jellyfin's `405` (*"This system cannot POST: the command did not go"*) and that form is still there: a number in
  the second place is an order that carries nothing. The rest of the path is that of a page: the queue, the network that is
  turned on and let go, the deadline and the code. A command that answers `204` is a command that has gone well.
- **The body of a POST is two kilobytes on the boards and sixteen on the emulator and the phone** (26/12/2026,
  `kHttpPostCap` and `kHttpHeaders` of docs/50, and a kilobyte until the agent mode of the chat asked for the definition
  of the tools in the same body; sixteen since 27/12/2026, `LUNOK_POST_CAP` in `platformio.ini` and in the CMake of the
  APK, because the session of a conversation with the model travels in that body and two kilobytes are what the `.bss`
  of a chip can pay): a longer body, or a third header, is refused with `E_TOOBIG` and **nothing is sent** — half a
  request is worse than an error, and the server would answer something about a body it did not receive whole. A header
  name is 32 bytes and its value 160.
- **The body and the headers are the request's and not the system's**: the kernel writes them down in its own statics
  for the length of one page, and a request refused leaves them behind (docs/50).
- **`status` is the HTTP code and it is not an error**: a `404` is an answer and it arrives with its body.
  The errors are the ones in the list below.
- **The body is a string of bytes** (`body`, and `bytes` says its length): it may not be text and it may
  have zeros inside.
- **`max_bytes` is a ceiling and not a piece of advice**: if the page is longer, the promise fails with
  `E_TOOBIG` and **nothing arrives cut**. Half a page read as a whole page is worse than
  an error.
- **The address has a maximum of 192 B** (what the queue carries): a longer one is refused with
  `E_TOOBIG` instead of being cut, because half an address asks for another page.
- **A page that fits nowhere is not lost: it goes to a file.** `http.download` leaves it whole at
  the path it is given —`{status, path, bytes}`, and the file is for whoever reads the disk, with
  `fs.open`—, and at the prompt `http <url>` does the same on its own when the page goes over 16 384 B: it
  saves it to the card (or to the flash if there is none) and says its path. **Half a page never arrives**: a
  file that is not the whole page is erased and the promise fails (docs/70).
- **The place the page goes to is a file's**, and not just any one: an app writes where it would write
  with `fs.write` —its `/data/<id>/`—, and the prompt, to any writable mounted disk (docs/70).
  A path that is not from a disk of this board refuses the request with `E_UNAVAIL` before asking anything
  of the server.
- **Every page says who asks for it** (1.0.10): the board's client carries a `User-Agent` for the whole system —`lunokOS (ESP32;
  +https://github.com/lunokjod/lunokOS)`— and not one per app, and the emulator uses the same name with its `curl`. It is what
  a service that gives its data without a key asks for —the OpenStreetMap tiles are the case that made it be put in— and what
  makes the requests of this board not be confused with anyone's (docs/40, docs/50, docs/85).
- **TLS cannot be switched off and no certificate lives in the repository**: the board uses the bundle
  of authorities that the Arduino build carries, and a server that is not under one of them bounces with `E_TLS`
  (docs/50).
- **And a server with its own certificate can be pinned** (1.1.7): `cert` is the **PEM** of the certificate that is expected, and
  with it the session is verified **against this one and against no other** —the bundle of authorities does not enter and the
  server's name is no longer what decides anything—. A `cert` that is not the server's makes the connection fail with `E_TLS`,
  and the PEM is given whole (a thousand bytes at most; what does not fit is refused with `E_TOOBIG`).
- **And `insecure` is the other face, the one that cannot validate anything** (1.2.5, and it was born from this system's camera):
  the certificate of a self-signed device is made by the device itself and no authority backs it, so **there is nothing to
  validate**. With `insecure = true` the connection is made **encrypted with the certificate the server gives**: the key, the
  body and the answer do not travel in the clear, and what cannot be stated is that the server is who it says it is. It is not
  a shortcut for real servers —for those there is the build's bundle— but what is left when the only possible thing is to
  encrypt. If there is `cert` and `insecure` at the same time, `cert` rules.

```lua
-- The picture of a camera of this house: its certificate is pinned and the key goes in the URL (docs/47).
-- This system's camera: its certificate is self-signed and what is asked for is encryption, not identity (docs/47).
local r = http.download('https://lunokOS-5346.local:443/take_picture/?key=' .. key, fs.data('foto.jpg'),
                        { ms = 30000, insecure = true }):await()
```
- **Codes**: `E_NONET` (the board has no saved network to connect to), `E_TIMEOUT`, `E_TOOBIG`,
  `E_TLS`, `E_HTTP`, `E_NOSPC`, `E_IO` (the disk has not been able to write the page), `E_UNAVAIL` (the
  place it had to go to is not there) and `E_BUSY`.
- **`E_BUSY` is a "later" and not a "no"**, and its `message` says which of the two it is (0.200.60): a
  page's error table always carries `code` and `message`, and `the network is doing something else`
  means that **the page has not even been asked for** —the radio was doing a connection round, a
  scan or another page at that moment—, while `the page did not come` means that it was
  asked for and that what refused was the driver (and then `code` is the driver's sentence
  when it has one, like the rest of the network does). An app that downloads something **has to try again**, and
  not give the work up for lost on the first turn: the three second window, a scan of twenty or
  another page make the first turn fall very often. What must not be done is wait for
  a promise: a page refused like that has never started (docs/30, docs/75).
- **And `E_IO` says why** (0.200.62): the disk also has words of its own. When the volume refuses the page —it does not
  fit, it does not open the file, it stays half written— the `message` is not the generic `the page did not
  come` but what the driver has seen, with the figures: `the page is 12 000 B and the volume has 3 000 B
  free`, `the volume did not open /data/weather/forecast.json`, `the volume stopped after 4 096 B`. A
  full card and a path that does not open do not look alike, and the person has to be able to tell them apart without one
  more flash (docs/30, docs/70, docs/75).
- **The radio does not stay on**, and the page does not stay anywhere: the body lives inside the Lua string and,
  when the app lets it go, the collector picks it up; the one of an `http.download` lives on the disk and is for whoever
  opens it.

```lua
local ok, page = pcall(function() return http.get('https://example.com/'):await() end)
if not ok then
  console.print('no page: ' .. tostring(page and page.code))
  return
end
console.print(page.status .. ' (' .. page.bytes .. ' bytes)')
console.print(page.body)
```

A page that does not fit in the heap is downloaded to a file and read by spans:

```lua
local r = http.download('https://example.com/gran.html', '/data/jo/gran.html'):await()
console.print(r.status .. ' (' .. r.bytes .. ' bytes a ' .. r.path .. ')')
local f = fs.open(r.path, 'r')
console.print(f:read(200))
f:close()
```

What is seen in an app is what the promise returns: `{status, body, bytes}`, with the whole body in
memory when it fits.

## `fs`

| Call | Returns | Notes |
|---|---|---|
| `fs.mounts()` | table | `{path, type, writable}` of each mount, without the space (see `fs.space`). The order is the one of the kernel's table and **ten** fit |
| `fs.space([path])` | table or `nil, error` | `{total, free}` of the mount where the path lives; `E_UNSUPPORTED` if the backend does not know |
| `fs.list(path)` | table | `{name, type, size, mtime}` of each entry |
| `fs.stat(path)` | table or `nil, error` | `{type, size, mtime}` |
| `fs.measure(path)` | `{files, folders, bytes}` or `nil, error` | **What is inside a folder, without touching it** (1.0.12): the same walk as `rm -r` without the erasing, which is the kernel's (`vfs::measure`) and not a second recursion. It is what a page asks before saying what a deletion takes away: the Files card says it with these three numbers. A folder that is not there is zeros and not an error, and the walk stops at the six levels where every tree of this system stops (docs/70) |
| `fs.remove_all(path)` | `{files, folders, bytes}` or `nil, error` | **A folder and everything inside it, gone** (1.0.12): the recursion that the prompt (`rm -r`) and the uninstaller already had in the kernel (`vfs::drop_tree`), told to an app, and it answers what has gone so that it can be said in one line. **A file is not this door**: `fs.remove` takes it, and asking for it for a file gives `E_INVAL` instead of a deletion that has not happened (docs/70) |
| `fs.mkdir(path)` / `fs.remove(path)` / `fs.rename(a, b)` | — | The files' permission model does not exist yet and today writing is decided by the app's ground, not by the manifest: the only permission there is is `admin` in the manifest's list, which is a table of calls and not a right over the disk (0.189.99, docs/40) |
| `fs.format(path)` | `{erased}` or `nil, error` | **Empties the volume where the path lives** (0.171.0, and the flash since 0.171.1): every file and every folder of its root, and `erased` says how many have gone. At `/nvs` it erases **all the keys** of the store; at `/sd` it leaves the card empty and **with its FAT**, and at `/littlefs` it empties the system flash and leaves it its superblock, because what is erased is the content and not the file system. The path has to be a volume and not a folder, and **the page has to be an administrator**: a page that is not reads `E_PERM` and nothing is erased (26/12/2026) (docs/70) |
| `fs.pack(path, to[, side[, gamma]])` | integers or `nil, error` | **A picture converted to the screen's format, where the app says** (1.0.10): the system decodes the file, fits it in a frame of `side` pixels a side (`256` if not given, and never more than 256) and writes it **to `to`** as the same four-bit `ICS1` that the screen takes and that `ui.image`/`canvas:image` draw without decoding anything. Returns the bytes written. **It is not `fs.thumbnail`**: a den lives next to its picture and is never the picture itself, and this goes exactly where it is told **even if the picture already has the size of the frame** —what is asked for is the packing and not a smaller drawing—. It is what makes a piece of the map a copy of the card and not a decompression on every draw. **And `gamma` is the tone** (1.0.12): the curve with which a pixel's grey becomes a level of the screen, `1.0` if not given —the grey as it is, which is what a book's face wants— and bigger darkens the mid tones and leaves paper and ink where they were. The map uses it with `3.0` because OpenStreetMap's paper is 242 of 255 and a building 213, that is **fourteen and thirteen of sixteen**, and without the curve the drawing is a wash (docs/40, docs/46, docs/70) |
| `fs.open(path[, mode])` | file object | `mode`: `"r"`, `"w"`, `"a"`, `"r+"` |
| `fs.read(path[, max])` | string or `nil, error` | The whole file, or `max` bytes at most |
| `fs.read_at(path, offset, len)` | string or `nil, error` | Random access without opening |
| `fs.write(path, data)` | integers | Writes whole (temporary + rename) |
| `fs.data([sub])` | string | `/data/<id>` (without a trailing slash, which is what the code says) or `/data/<id>/<sub>` with a name inside |
| `fs.cfg([unit])` | table or `nil, error` | `{unit, dir}`: where this app's settings go. With `"auto"`, `"sd"` or `"littlefs"` it moves them (docs/70) |
| `fs.thumbnail(path[, max])` | path or `nil, error` | **A file's face, made by the system** (0.192.38, the owner: *"the apps must not be the ones making the thumbnails, the system must. Let it check whether there is a thumbnail and if there is not, it generates it"*): the path of the den that is **next to** the picture —`.<name>.cache.ics`, a four-bit `ICS1` per pixel— and, if it is not there, the system writes it before answering; or **the path of the picture itself** when it is already as small as a face. `max` is the longest side of the den, `64` if not given and `256` as a ceiling. **The app does not scale, does not encode and writes nothing**: it says which file it draws and receives a picture that `ui.image` knows how to draw, and that way a file's icon can be the file. A den that is there and is whole **is not written**, the space is asked **before** scaling and a write that fails **erases** what it has left; the head of the file is read before the whole file, that is, a text or a book is refused with half a kilobyte. What is written is **the system's** and not the app's, like a book's den (docs/46, C11, docs/70). **And a face that does not fit the memory fails without taking anybody's**: the two blocks of a decode —the file and the scratch of the decoder— are asked with `try_allocate`, so a screenshot of 1080 × 2400 —ten megabytes of scratch— says «there is no memory to decode the picture» and leaves the session blocks of the apps where they are, instead of running the relief and destroying them for a cache it will not succeed in making (27/12/2026, found on the phone with the Files app, docs/75, docs/86) |

**Today there is** `fs.open`, `fs.list`, `fs.stat`, `fs.read`, `fs.read_at`, `fs.write`, `fs.mkdir`,
`fs.remove`, `fs.measure`, `fs.remove_all`, `fs.rename`, `fs.format`, `fs.data`, `fs.mounts`, `fs.space`,
`fs.thumbnail`, `fs.pack` and `fs.cfg`.

From the **file object** (`f = fs.open(path[, "r"|"w"|"a"|"r+"])`):

- `f:read(n)` and `f:read("*l")` return **`nil`** at the end of the file (like Lua); `f:read("*a")` returns the rest and, if none is left, the empty string.
- `f:write(s)` returns the bytes written, and **it is not atomic**: to leave a whole file or nothing, `fs.write`.
- `f:seek(["set"|"cur"|"end"[, off]])` returns the new position; `f:size()`; `f:close()`.
- `f:flush()` does nothing: every write already goes to the backend, and the file is whole when it is closed.
- **There are eight open files at most**, and the ninth gives `E_NO_HANDLES`. Whole reads and writes
  (`fs.read`, `fs.write`) also open and close by the same path, so with eight open files
  nothing else fits until one of them is closed.

What an app has to know:

- **No file is too big to read it**: the system reads it in **512 B windows** that keep
  filling the Lua string, so neither does the whole file fit in a C buffer nor does the app have to know
  anything about windows. The only limit is the **interpreter's memory**; that is why a big file is read in
  spans with `fs.open` and `file:read(n)`.
- `fs.read(path[, max])`: with `max`, **at most** those bytes (a prefix of a bigger file);
  without `max`, the whole file. `file:read(n)` returns up to `n` bytes, `file:read("*a")` up to the end
  and `file:read("*l")` a **whole** line, however long it is.
- `fs.write` is **atomic**: it writes a temporary next to it and renames it. If it fails halfway, the
  old file stays whole. It returns the bytes written.
- **An app only writes inside its ground**, `/data/<id>/` (`fs.data([sub])` gives the path),
  `/cfg/` (which is its `cfg/<id>/`) and **`/rtc`**, and it cannot read another's: that gives
  `E_INVAL`, not `E_NOENT`. Outside its ground it can only **read** `/res/` —its own, which is
  `apps/<id>/res/` next to the app—, `/apps/` and `/sd/`; the system's units (`/littlefs/`,
  `/nvs/`) are not its own and they also answer `E_INVAL` (docs/70).
- **`fs.format` is the only door that reaches outside the app's ground** (0.171.0). It is not a hole in the
  model: it is what emptying a volume means, and what closes it is the warning card that a person has to answer
  —the `wipe` page does nothing without an accept— (docs/70, docs/90). **The path has to be a
  volume** and not a folder: `/nvs`, `/sd` and `/littlefs` are and `/sd/notes` answers `E_INVAL`.
  **And a folder of a volume is not one either** (0.171.1): `/data`, `/apps`, `/res` and `/fonts` are rows of
  the same flash, so emptying one of them would empty the whole disk under the name of a folder, and the
  kernel refuses it with `E_INVAL` (docs/70).
- **`/littlefs` is a volume like the card** (0.171.1): it is emptied file by file and folder by folder and
  **it keeps its superblock**, because what is erased is the content and not the file system.
  It is the door that leaves the board with the prompt and nothing else —the system's apps, their images and the
  faces live there— and that is why the `wipe` warning card describes it like that (docs/70).
- **`/rtc` and `/fram` are the exception and they are raw memory**: 7 168 B that survive a deep sleep and
  256 B that do not need the current, with no map and no keys, and **the format is decided by the app that writes
  there** (`/rtc` plain, which is the whole file). It is written with a handle —`fs.open('/rtc',
  'w')` and `file:write(…)`— or with `fs.write` since 0.65.1, which goes **in place** because an
  atomic write would need a rename that a memory does not have: the bytes at the beginning and the
  rest of the memory at zero, and `E_NOSPC` if it does not fit whole. `fs.space` says the size of each one and
  all of it free, because nothing is allocated there (docs/50, docs/70).
- **There is no quota**: whatever the disk gives. When it is over, the write answers `E_NOSPC` and the old
  file stays whole, because `fs.write` is atomic.
- `fs.stat` returns `{type = "file"|"dir", size, mtime}`; `mtime` is **the modification time in epoch seconds** as
  the disk keeps it —the littlefs one, which saves it (`LITTLEFS_USE_MTIME`), and the card's—, and **0 when that backend has
  none** (a memory has no clock, and a `/nvs` keeps entries and not files). A zero does not mean "very old": it means
  "nobody knows", and an app that decides with a file's age goes down when it reads it like that (0.199.0, docs/70).
- `fs.list` returns a table of `{name, type, size, mtime}` in the order the directory gives.
- **`/cfg/` is the place of the app's settings and there is no need to know where it is**: `fs.write('/cfg/s.json', s)`
  ends up in `cfg/<id>/s.json` of the unit the system has chosen —the card if there is one, the flash
  if not—, and `fs.cfg()` says it (`{unit = "sd"|"littlefs", dir = "/sd/cfg/<id>"}`) when the app is
  interested in showing it. `fs.cfg("sd")` moves it; a unit that is not there answers `nil, E_UNAVAIL`, and
  the files that were already there **are not moved** (docs/70).
- **To see it by hand**: `mounts` at the prompt lists the mounts and the space of each one.
- **`fs.mounts()` does not ask for the space**: the list comes from what the kernel has mounted, and that is all. Asking for
  the space means walking the file system, and an app that only wants the list must not
  pay for it.
- **`fs.space(path)` is the one that asks**, and it tells the truth: `nil, {code = "E_UNSUPPORTED"}` when
  the backend does not know. In the emulator it gives **the board's numbers** —the flash partition, the
  16 GB card and, at `/rtc`, its size, all free—, and on the board the real ones; `/nvs` does not
  give them on either band, because it keeps entries and not bytes (docs/70, docs/85).
- **Paths with spaces go between quotes** in the shell, not in Lua: `cat "res/el meu fitxer.txt"`.
  From Lua the path is a string and the spaces are spaces.

File object: `f:read(n)`, `f:read("*l")`, `f:read("*a")`, `f:write(s)`,
`f:seek([whence[, off]])`, `f:flush()`, `f:size()`, `f:close()`. If it is not closed, the collector
closes it, but the counter of open files is 8: closing is the app's business.

## `store` ⏳

**Today it is not there.** It is the contract of something that has not been asked for yet: a small per-app key-value,
over `/data/<id>/store.json`, with keys of 15 characters at most.

| Call | Returns |
|---|---|
| `store.get(k)` | value or `nil` |
| `store.set(k, v)` | — |
| `store.remove(k)` | — |
| `store.all()` | table |
| `store.clear()` | — |


## `serial`: the serial port lent (0.189.20)

A board's serial port is **two things at once**: the way in when there is no screen —the prompt, the log, the echo— and
a wire that an app may need **whole**. This module is the switch, and it is **a single owner**:

| Call | Returns | Notes |
|---|---|---|
| `serial.claim()` | `true` or `nil, error` | **The port becomes the app's.** While it is, **the system writes nothing to it** —no prompt, no log echo, no `stats` table— and the app's words (its `console.print`, its `sys.read_line`, the `term` codes) **keep going there**, because it is the one that has it. `E_BUSY` if it is already somebody else's: two owners of a wire is the mess this door exists to avoid |
| `serial.release()` | `true` or `nil, error` | And it goes back to the system. `E_UNAVAIL` if it was not lent; only the one that has it can give it |
| `serial.claimed()` | boolean | Whether the port is somebody's, which is what a page asks before saying "the port is mine" on the screen |

- **Who reads**: the system reads the port **once per turn** (`kernel::poll`) and `shell::feed` hands what arrives to
  the app that is in front and **keeps nothing** (0.160.0). That is, "the system does not read" is already what happens when an app
  is there; what the lending adds is **the silence on the way back**.
- **Who gives the port**: `serial.release()`, and **the kernel when the app ends** —the same rule as the M5Atom's light: a port
  lent to an app that is no longer there is a port that a person cannot recover—. The person's own is not touched.
- **And from the prompt** there is the `serial` command (with nothing it says whose it is), `serial claim`, `serial release` and
  **`serial send <path>`** (0.192.61, the owner: *"Create a subcommand in serial called "send" "serial [send] [/path/filename]"
  that allows sending a file over the serial port, using the serial lock to avoid noise."*). A person who lends the port is left
  with **a keyboard that does not echo** so that they can type `serial release` blind: it is the only way back without
  unplugging the board (docs/50).
- **`serial send` is one file and nothing more down the cable**: it takes the lock itself (if the person has it, it uses it and
  does not give it back, because it was not its own), writes the file **byte by byte and without the code filter** —a `0x1b`
  inside gets there, which a `cat` would not do— and lets it go when it finishes, with a `flush` before so that the UART's queue
  does not get mixed with what comes later. If the port is an app's **it sends nothing** and says whose it is: two things on the
  same cable is what the lock exists to avoid. **Control+C stops it** (the same key that stops `log follow`), and since while the
  port is lent there is no console, what has happened is written **after** giving it back —and if it was the person's, only to
  the log, which is read with `serial release` and a `log` behind it—. The line is
  `[I][SERIAL] sent 33 B of /sd/x.bin to the wire in 4 ms` (docs/30, docs/50, docs/70).
## `crypto`: the arithmetic a secret needs (0.190.258)

**Four calls and nothing more**, because a password file needs exactly four things —entropy, a key, a seal and an
opening— and all the rest (the file's format, the screens, what is written around the block) is the app's. It is
`paperos.crypto` of the paper project with the same four names **and the same block**, that is, a vault written there
opens here and the other way round (`docs/45`).

```lua
local salt = crypto.random(16)                  -- 16 bytes from the board's generator
local key  = crypto.key(password, salt, 10000)  -- 64 bytes, and it is what it costs
local blob = crypto.seal(key, text)             -- nonce(12) | ciphertext | tag(16)
local back = crypto.open(key, blob)             -- the text, or nil and the reason
```

| Call | Returns | Notes |
|---|---|---|
| `crypto.random(n)` | string of `n` bytes | `n` is **from 1 to 64**: a salt and a nonce are what it is for, and whoever wants more asks for it more times. `E_UNAVAIL` if the band has no source of randomness, and then **a salt that everybody knows is not returned** |
| `crypto.key(password, salt, iterations)` | 64 bytes or `nil, error` | **This is the slow one, and it is on purpose**: PBKDF2-HMAC-SHA256. The password cannot be empty (128 B at most), the salt from 8 to 64 B, the iterations **from 1 000 to 100 000**, and every derivation leaves its line —`[CRYPTO] key: 10000 iterations, 16 bytes of salt, 93 ms`— and its row of counters (`crypto.key` in `stats`), because the price is chosen with a measured number and not with a comment |
| `crypto.seal(key, text)` | `nonce \| ciphertext \| tag` or `nil, error` | ChaCha20 with the counter at zero and the tag are the **first sixteen bytes of an HMAC-SHA256** of the nonce and the ciphertext —encrypt and then authenticate, that is, a changed byte is **refused** and not decrypted into rubbish—. The nonce is **new on every call**: sealing the same text twice does not give the same bytes, and a stream cipher that repeats a nonce with a key repeats its stream |
| `crypto.open(key, blob)` | the text or `nil, error` | A wrong key and a changed file are **the same answer on purpose**: telling them apart would tell whoever has the file whether the password was close |

- **The key is 64 bytes and it is ONE string**: the first 32 are ChaCha20's and the last 32 the HMAC's. A key with two
  jobs is the classic way of turning two good primitives into a bad one, and a script that had to split it would be
  a script that can split it wrong.
- **Comparing a tag is not `memcmp`**: `equal_bytes()` reads the whole tag, that is, the time it takes says
  nothing about which byte was the bad one.
- **A block's text is 16 KB at most** —a block entry is a whole vault and one write to the disk— and what does not
  fit is said with its reason.
- **The arithmetic is the kernel's and comes from the paper project whole** (`lib/kernel/src/crypto.cpp`): SHA-256, HMAC-SHA256,
  PBKDF2-HMAC-SHA256 and ChaCha20, **without mbedTLS**. It is not an oversight: this system's suite is a PC's that does not have
  ESP-IDF inside, and the block these four make is the one the paper project saves (`docs/45`). Each primitive has its
  own standard in `test/test_crypto`, with the section named next to the numbers.
- **And randomness**: `pal::random_bytes()` is the door that **asks the band for entropy every time** —on the board the chip's
  generator, with the documented window when the radio is not there; on the PC the shaker that the run seeded—, and not the
  usual `random()`, which is enough to seed a simulation and not for a salt.

## `led`

The board's light: **one** LED on the ATOM Lite and **twenty-five** on the Matrix (5 by 5, a panel). The
contract is the same on both —`led.set` draws **the whole light** in one colour and `led.pixel` draws
**one**— and what changes is how many there are, which `led.caps().count` says (docs/50).

**And a light can be the screen's backlight** (0.190.99): the T5 E-Paper S3 Pro has **one** light behind the panel, white, and the
contract is the same because the app must not know what is on the other side of the pin. What changes is that **a colour there is a
brightness**: the board takes the luminance out of it (0.299 of red, 0.587 of green and 0.114 of blue), so `led.set(255, 255,
255)` is the light at maximum, `led.set(0, 0, 0)` turns it off and any colour gives the brightness the eye would give it.
`led.caps().count` says **1** and the maximum is 255, like on any other board. It is born off —the light is current that nobody has
asked for— and **the system's effects do not touch it** (0.190.112): the boot breath,
the SOS of an error, the radio and the alarm are things the board **says**, and a backlight says nothing. What there is is the level
chosen in *Use backlight*, and the colour an app asks for while it is in front (docs/50). **And the
number you ask for is the duty, straight and eight bits** (0.190.102, the owner: *"the led thing was a bad idea, leave it as before"*):
between 0.190.100 and 0.190.101 there was a curve of perception with twelve bits and a hardware ramp, and the board said no —
it made the same jumps and the light went off earlier—. What there is is what there always was (docs/50).

**Two layers and nothing more.** The **system** says what the board does —it boots, the radio works, an
alarm goes off, something has failed—, and **the app** can put on it whatever it wants while it lives: what
the app asks for wins while it lasts, and when it goes the light is the system's again (docs/50).

| Call | Returns | Notes |
|---|---|---|
| `led.caps()` | `{count, max, taken, role, backlight}` | How many lights the board has, **up to what value** a channel can be lit, whether somebody has taken them (an app with a colour or with an effect) and **what this light is** (0.190.106): `role` is `light` —a light that says things: the breath, the SOS, the colour an app asks for— or `backlight` —the light that **lights the screen** and that is governed by `cfg.backlight`—, and `backlight` is the boolean of the same question. A page that wants to show the screen's switch asks this and not the board's name (docs/50) |
| `led.set(r, g, b)` | `true` or `nil, error` | The colour the app wants **while it is in front**, on every light. **`E_BUSY`** if the light is taken (see "The interruption") or if the app has a running effect |
| `led.pixel(i, r, g, b)` | `true` or `nil, error` | **One** light: `i` counts from zero, and an index the board does not have is refused with `E_INVAL`; `E_BUSY` if the light is taken |
| `led.off()` | `true` or `nil, error` | The same as `led.set(0, 0, 0)`, and it reads better |
| `led.play(t)` | `true` or `nil, error` | An **effect** that runs on its own while the app does its work (see below) |
| `led.stop([ms])` | `true` or `nil, error` | Lets the light go: **now** (without a number) or with a **fade to black** of `ms` milliseconds |
| `led.effect()` | table or `nil` | The effect the app is playing, with `kind`, `color`, `period`, `cycles`, `pixel`, `level` and **`elapsed`** (how many ms it has been running). `nil` if there is none |
| `led.system([name[, t\|"default"]])` | table or `true` or `nil, error` | The system's four effects: without arguments all four, with a name that one, with a table it changes it, with `"default"` it puts the manufacturer's back |

### `led.play`

```lua
led.play{kind = 'breathe', color = {0, 0, 200}, period = 3000, cycles = 2, level = 120}
led.play{kind = 'sos', color = {200, 0, 0}}                       -- a distress call
led.play{kind = 'blink', period = 500, cycles = 0}                -- until it is stopped
led.play{kind = 'breathe', pixel = 12, period = 2000, cycles = 0} -- a panel light
```

| Field | By default | What it is |
|---|---|---|
| `kind` | **mandatory** | `breathe` (the intensity goes up and down like a breath), `blink` (on and off), `sos` (the Morse code of the distress call), `bounce` (a ball that bounces faster and faster), `steady` (**still**, at the level it asks for and without movement, which is the fifth since 1.0.2) or `none`/`off` (none) |
| `color` | white | `{r, g, b}`, each channel from 0 to 255 and clipped by the board's ceiling |
| `color2` | the same as `color` | The other end of the **ramp**: the effect goes from the first colour to the second along each cycle, which is what makes a breath drift and a bounce change tone as it gets faster |
| `period` | **15 000** breathe, **800** blink, **200** sos, **700** bounce | A **whole cycle** in milliseconds; at `sos` it is **a dot** and nothing more, and one round of the message is 34 dots with their silences. **At `steady` it is not used**: a light that is there has no speed |
| `cycles` | `0` | How many cycles before letting the light go. **`0` means forever**: until it is stopped or until the app leaves |
| `pixel` | `-1` | `-1` is **the whole light**; a number is **one** light of the panel, counted from zero, and the rest stay off. A number the board does not have is refused with `E_INVAL` |
| `level` | **20** | The brightest this effect can reach, out of 255. Twenty by default because a light that says something must not be the brightest on the table; an app that wants more asks for it, and the board's ceiling still rules above |

- **An effect stops neither the app nor the kernel.** There is no new thread and no wait: the kernel asks
  at the end of every turn which colour is due **in that millisecond**, and it draws it if it has changed. If a
  turn arrives late, the frame of that moment is drawn and not a queue of pending frames, that is,
  the light cannot go either late or stretched (docs/10, docs/75). The price is that of an app that does not
  yield: the light stays still just like the whole system (docs/20).
- **A period below 120 ms is rounded to 120.** A light that blinks every millisecond is not
  a message, it is a nuisance, and the floor is the kernel's and not the app's (docs/50).
- **`led.set` stops the effect**: the last thing the app asks for is what the light does. And taking it
  also ends a moment of the system that was happening, because a moment is a note and not a state
  (see below).
- **`led.stop(ms)` fades from what is being seen** and then gives the light to the system, which here
  means turning it off if there is nothing else to say.

### The interruption: who rules when

The **system interrupts the app** when it has to say something of its own (an alarm, an error). And what the app
had put there **is not lost**:

1. **Before saying anything**, the system saves what the app had —the colour, the frame drawn light by light or
   the effect, with the point of the cycle where it was— and clears the app's layer.
2. **During the moment, the light is the system's**, and the app cannot touch it: `led.set`, `led.pixel`,
   `led.off` and `led.play` answer **`E_BUSY`**. To touch the light by hand, nothing must be animating it.
3. **When the moment ends**, the app's light **comes back exactly as it was** (the effect carries on where
   it was, not at the end of the interruption) and the kernel calls the app's **`on_light()`**, because during the
   moment the app may have changed its mind and the light has not listened to it (docs/40).

```lua
function on_light()
  -- The system has finished saying its own and the light is mine again.
  led.set(0, 0, 40)
end
```

**Who wins, in order**: an error covers an alarm, an alarm covers the radio and anything covers
the boot breath. The **radio** and the boot breath **are not interruptions**: they are the
background, and a colour or an effect of the app replaces them without waiting or having to come back.
An **error** that jumps while a weaker moment is on replaces it (and does not save it: the moment is not
the app's).

**And a person rules over both**: `led 00ff00` on the console stops the moment, saves nothing and puts the
colour the person asks for (docs/30).

### The four moments of the system

| Moment | What it does by default | When |
|---|---|---|
| `boot` | **white** breath that drifts to pale blue, 4 cycles of 15 s, level **20** | when the board boots, and **it ends**: a light that breathes all the time on a table is energy spent for nobody. A colour or an effect of the app replaces it without notice and without it coming back |
| `radio` | **blue** breath that drifts to cyan, 9 600 ms, level **48** | while the radio works (Wi-Fi, Bluetooth or ESP-NOW), and **only when Bluetooth has nobody on the other side** (see "Bluetooth, which has three ways of saying itself") |
| `alarm` | **turquoise** bounce that drifts to green | when an alarm of the clock is due, whoever's it is; **it interrupts** |
| `error` | **red** SOS that drifts to orange | when the kernel writes an error to the log (`E`), which is what a person sees when the console is closed; **it interrupts** |

**And the breath does the triple since 0.190.234** (the owner: *"make the animation of the breath leds three times longer"*): fifteen
seconds per turn at boot, nine thousand six hundred on the radio and fifteen the default period of `led.play`, because the gesture of
the house is one.

**The screen's breath is not touched**: the backlight while charging stays at four seconds (`cfg.breathe_while_charging`), which is
another drawing and another lock.

The order rules: an **error** is not covered by an alarm, and an alarm is not covered by the radio. And the four
are **the app's**: `led.system()` reads them, `led.system('alarm', {...})` changes them and
`led.system('alarm', 'default')` puts the manufacturer's back. A machine's light is not a
taste that the kernel keeps.

- **The light is the system's and the app takes it while it lives.** When the app goes, what it had taken
  **is let go and it does not go back to the colour it had before**: a light that survives its app is energy
  spent for nobody. The same happens if the app ends by itself, if they close it with three taps or if it dies.
- **On the Matrix the image is the app's and they are twenty-five lights.** A `led.pixel` gives it the whole
  light, and it is an image and not a colour: twenty-five calls make a frame. `led.set` draws the whole thing again
  in one colour if the app changes its mind, and what never happens is that the image stays
  lit when the app leaves — on leaving, **all** the lights go off (docs/50, docs/75).
- **On a board without a light this step costs nothing**: `led.*` answers `E_UNSUPPORTED` and letting go
  of the colour does nothing, because there is nothing to turn off (docs/30).
- **A channel's ceiling is not always 255.** `led.caps().max` says which is the real one: **255** on the
  Lite and **20** on the Matrix, which is the number the manufacturer gives because twenty-five LEDs of 2020
  in a closed case get hot and can be damaged. **The Lite has no ceiling reduced by the
  manufacturer** —a single WS2812 at 255 is what its data sheet says—, but the **default level
  of every effect is 20** anyway, because a light that says something must not be the brightest on the
  table. The ceiling is enforced by **the system**, not by the driver: an app that asks for 255 on the panel
  draws 20, and the shell says so when it is passed (`led: 00ff00 (this board stops at 20)`). An app that
  wants a ramp that reaches the top has to count with `max`, like `rainbow` does —the Matrix's rainbow, docs/40— (docs/50).
- **Nothing has to be done for it to be seen**: the kernel draws it at the end of the turn and only when it changes. A frame is
  a write to the wire and the light costs too (docs/75).
- **The levels are low on purpose** (`level`'s default of each moment is the one in the table above, and
  an app's is 255 if it says nothing): a light that says something must not be the brightest on the
  table.
- With `sys.caps().led` an app knows whether all this exists before asking for it, and the example is the app
  which effect it plays and how long it lasts.

### Bluetooth, which has three ways of saying itself

Bluetooth is not a radio that just works: **it can have somebody on the other side and it can be sending things to them**, and they are
three states that a person wants to tell apart at a glance (the owner: *"While bluetooth works on the atom I want the blue led, if it has
no device associated I want the led to do the fade effect. If there is a device I want fixed blue. And if data is being sent I would like
it to blink"*). The light says them like this, all with **the same blue and the same level 48** of the radio's breath, because it is the
same light and not two blues that have to be compared:

| State | What the light does | Where it knows it from |
|---|---|---|
| Bluetooth on and **nobody on the other side** | the usual **blue** breath (`radio`) | `bt::radio_is_working()` and no device |
| **With a device** (the BLE keyboard or an A2DP speaker) | **fixed blue** (`EffectKind::kSteady`) | `bt::a_peer_is_there()` |
| **Passing data** (the sound of the A2DP source) | **blue blink** of 400 ms | the sound source's counter (`bt::data_calls()`) |

- **The blink is not a state, it is what happens while something happens**: when the last sample has been more than **four hundred
  milliseconds** without moving, the light goes back to fixed blue on its own, without any call and without any timer that somebody
  has to cancel (docs/50).
- **It goes before the Wi-Fi's `radio`**: if the network also works while a speaker is paired, what a person looks at is
  the device they have and not the network they were given.
- **Bluetooth is looked at every one hundred milliseconds and not thirty-three times per second**: the breath is nine thousand six
  hundred milliseconds and the blink four hundred milliseconds, so a frame every hundred draws it just as well, and what is needed
  when the light is still is to see whether the counter moves. It is what makes the *fade* seen with Bluetooth on on a board that has
  nothing else to do (docs/75).



## `env`

The air: **temperature and humidity**, from the Paper's SHT30, on the internal I2C that it shares with the
clock and the FRAM (docs/50). A single call because the same reading gives both things.

| Call | Returns | Notes |
|---|---|---|
| `env.temperature[i]`, `power.temperature[i]`, `imu.temperature[i]` | table of sensors | **The hardware said in magnitudes and not in chips** (0.190.158, the owner: *"what I want is for it to be exactly like this! they are not aliases, they are the basis of how to list and get all the devices ... env.temperature[0].read ... imu ... power"*). `env`, `power` and `imu` **are not chips**: they are the air, the energy and the movement, so an app that says `power.temperature[1]` knows no hardware —it knows what the number is about. Each magnitude is a table of objects and **every object is a sensor with `read()`**: `env.temperature[1].read()` reads now. The tables are there **always**, even if they are empty (`#env.pressure` is zero on a board without a barometer), so nothing has to be asked before. **The indices start at 1**, like every Lua table, and **the sensor's identity is `.id`**, which is the number that does not depend on the board (see the row below) |
| `sensors.list()` | table of `{id, kind, where, unit, read}` | **The aggregator**: all the sensors of this board, in id order and without scope, for the page that wants "everything the board measures" (which is what Energy does). The objects are **the same** ones that hang from `env`/`power`/`imu` |
| `sensors.count([kind])` | integer | How many there are, and how many of a magnitude: `sensors.count('temperature')` is the owner's "how many thermometers does this board have" |
| `sensor:read()` | number or `nil, error` | The reading. `nil, E_IO` if that sensor does not answer now — which is not the same as not existing, and that is why the empty tables say it with their count |
| `sensor.id` / `.kind` / `.where` / `.unit` | — | `id` **0** ambient temperature, **1** cell temperature, **2** chip temperature, **3** ambient humidity, **4** cell voltage, **5** input voltage, **6** system voltage, **7** cell current (**negative while it powers the board**), **8** input current, **9** cell charge (%). `kind` is the magnitude, `where` the place (`air`, `cell`, `chip`, `input`, `system`) and `unit` the unit, with the value already converted: **V** with decimals, **°C** with one decimal, **mA** and **%** integers |
| `env.read()` | `{celsius, humidity}` or `nil, error` | Temperature in **°C** and **relative humidity in %** (0..100). **It is an alias** of `sensors.read(0)` and `sensors.read(3)` and it stays so that nothing that already exists stops working (0.190.157); what new apps have to use is `sensors`, which says the same without knowing which chip is behind it |

- **`E_UNSUPPORTED` on a board without a sensor** (the ATOMs) and **`E_IO` if the chip is there and does not answer**.
  They are two different things and an app has to be able to tell them apart: the first will never change, the second
  can be a wire or a bus.
- **It never returns zeros**: a zero is a real temperature and a real humidity, and inventing it would make
  an app unable to know whether what it reads is true.
- **It is not a promise, and it costs about six milliseconds.** The chip measures when it is asked and, while it
  measures, it holds the clock line: the kernel turn that does the reading lasts that and nothing more. More
  than a promise for a number that is read once a minute, and said here so that it is not a surprise
  (docs/50). **That wait has to be allowed by the bus**: the I2C driver gives thirteen
  milliseconds of margin (0.10.1) and, with what it carried from the factory —one hundred microseconds—, the chip was taken
  for dead and `env.read()` answered `E_IO` with the whole board saying there was no sensor (docs/50).
- **Two CRCs** are checked before giving the number: a reading with a crossed CRC is a reading
  that has not passed and returns `E_IO`, because no number is better than a false number.
- An app that reads it every two seconds has enough with `env.read()` inside its loop.

## `lora`: the air, and only looking at it (0.192.49)

The LoRa radio of the SX1262 of the T5 E-Paper S3 Pro: **a receiver and nothing more**. There is no door to
transmit in this table nor will there be —a radio that only listens can be left on without anybody's permission
and cannot cover anybody else's voice—, and that is why what a page can do with it is **search for signals**:
measure how much energy there is on each channel and, when there is some, try to get a packet out of it.

**On a board without the chip, the `lora` table is not there** (it is not a table with all the calls returning
`E_UNSUPPORTED`: the page can ask with `lora == nil` before drawing a spectrum).

| Call | Returns | Notes |
|---|---|---|
| `lora.caps()` | `{present, min_hz, max_hz, min_sf, max_sf, chip}` | The **chip's** range (150 to 960 MHz, SF5 to SF12) and its name (`SX1262`). What is legal in each country is not said by the driver: it is decided by whoever runs it |
| `lora.begin()` | `true` or `nil, error` | Starts the chip —the rail, the reset, the rest, the image calibration— and it can be called twice. `E_IO` if the chip does not answer |
| `lora.frequency([hz])` | hertz | **Where it is listened to**: without an argument it answers where it is; with one, it goes there and returns what the chip has accepted. Outside the chip's range it is `E_INVAL` and **it does not approximate** |
| `lora.reception{...}` | `true` or `nil, error` | **With what it is listened to**: `sf` (5 to 12), `bw` (the chip's code: **7 is 125 kHz**, 8 is 250 and 9 is 500), `cr` (1 to 4, that is 4/5 to 4/8), `sync` (**`0x34` is LoRaWAN's public word** and `0x12` the private one), `preamble`, `crc` and `invert`. The fields that are not given stay as they were |
| `lora.listen([ms])` | `true` or `nil, error` | **To listen**: the radio stays in reception until a packet arrives or the deadline passes (`0` or nothing is forever). **It does not block**: the one that looks is `lora.poll()` |
| `lora.sniff()` | `true` or `nil, error` | **To look at how much energy there is**, without waiting for any packet: continuous reception and the channel's instantaneous level. It is what a sweep does |
| `lora.rssi()` | **tenths of dB** | The level of the channel being listened to: `-1043` is −104.3 dBm. It is a reading and not an average |
| `lora.poll()` | the packet's table or `nil` | **`nil` means "not yet"** and not an error. The packet carries `data` (the string of bytes), `length`, `rssi` (tenths of dB), `snr` (**quarters of dB**), `offset_hz` (the signal's shift), `hz`, `ms` and `crc`. **A packet with a bad CRC also arrives** with `crc = false`: a signal that is there and that could not be read is information and not a silence |
| `lora.idle()` · `lora.sleep()` | boolean | The chip stops listening, and the second one puts it to sleep. **It is not the board's sleep**: the radio goes quiet and the processor carries on |

- **The numbers are the chip's and not a translation**: the RSSI arrives in tenths of dB and the SNR in quarters, and whoever
  shows them divides them. A page that rounded on entry would lose the half dB that separates two nodes.
- **The window is the kernel's**: `set_frequency` does not recalibrate the image if the band is not changed (the chip has
  five declared), so a sweep of seventy channels does not pay for seventy.
- **An orphan radio closes itself**: if the chip is in reception and the interpreter is no longer there —an app that has
  crashed—, the kernel's turn puts it in rest and says so once in the log. A page that leaves also does so
  in `on_close`, but the system does not trust it.
- **Three new counters**: `lora.listen`, `lora.sniff` and `lora.poll` in `sys.stats()`, and only on a board
  that has the chip.
- **The emulator has an invented air and says so** (`docs/85`): three nodes at 868.1, 868.3 and 868.5 with SF9, SF7 and
  SF12, and a continuous carrier at 433.92 that gives no packet, so that a sweep page can be tried
  without a board in hand.
## `a2dp`: the radio that sends sound (0.200.75)

The API exclusive to this band (the owner: *"the api exposed to lua exclusively (which for now only this device has)"*): the board is
the **source** —A2DP's *source*— and a speaker or a pair of headphones are the **receiver**, that is, the sound comes out of the board
and never goes in. It is the only table in this document that **is not there on every band**: where there is no such radio,
`a2dp == nil` and an app can ask before drawing anything (`lora` does the same, and it is the same reason: a table with all the calls
returning `E_UNSUPPORTED` is a table that a page has to try call by call).

| Call | Returns | Notes |
|---|---|---|
| `a2dp.available()` | boolean | Whether this build carries the sound source. **It is the same as `a2dp ~= nil`** and it exists for an app that wants to ask without looking at the global |
| `a2dp.start([name])` | `true` or `nil, error` | **Turns the stack on**: the controller, Bluedroid, GAP and the source. `name` is the name with which the board goes on the air (the house's if not given). **It can be called twice** and the second does nothing. `E_IO` with the manufacturer's reason if it does not start |
| `a2dp.stop()` | `true` | Turns the whole stack off and lets go of the controller's memory. The tone and the link die with it |
| `a2dp.on()` | boolean | Whether the stack is already on —which stops an app from turning it on twice— |
| `a2dp.scan([ms])` | `true` or `nil, error` | **To look for devices**: the Classic inquiry, five seconds by default. **It returns at once** because the turn cannot stay five seconds: whoever wants the list looks at `a2dp.state()` until it is no longer `searching` and then asks `a2dp.devices()`. The duration goes in steps of 1.28 s, which is the unit of the air |
| `a2dp.devices()` | table of `{address, name, rssi}` | What has answered, with the address `aa:bb:cc:dd:ee:ff`, the name (empty if the device does not say it) and the signal in dBm. **The row's index is what is passed to `a2dp.connect`**, so the list and the choice cannot disagree. Every `scan` empties the list |
| `a2dp.connect(what)` | `true` or `nil, error` | **To link to it**: the number of a row of `a2dp.devices()`, a device's name or its address. Three ways and a single door, because whoever writes a script is not the one who chooses a row. The pairing is done by the stack (Just Works: a speaker has no keyboard to put a PIN in) |
| `a2dp.disconnect()` | `true` | Closes the channel and the link. The device stays paired in the NVS and the next `connect` asks for nothing again |
| `a2dp.connected()` | `true, name` or `false` | Whether there is a speaker linked, and its name |
| `a2dp.state()` | `state[, address]` | The state word —**`off`, `idle`, `searching`, `connecting`, `ready` or `sending`**— and, when there is one, the device's address |
| `a2dp.tone(hz[, ms])` | `true` or `nil, error` | **To make it sound**: a square wave at this frequency, for these milliseconds. **Without `ms` the tone does not end by itself** and the one that stops it is `a2dp.silence()`. `E_INVAL` if the frequency is not between 1 Hz and half the rate, and `E_IO` if there is no speaker linked |
| `a2dp.silence()` | `true` | To be quiet. **The tone also falls silent by itself when the app that made it sound is no longer there** (see below) |
| `a2dp.playing()` | boolean | Whether there is a tone sounding at this moment. A tone with `ms` goes off by itself when it ends, and this is what says so |
| `a2dp.volume([percent])` | the volume, 0 to 100 | **The level inside the samples**, not the speaker's button —this build does not carry AVRCP and cannot move it—. Without an argument it answers what there is; with one, it sets it. **It is saved to the store** like the Bluetooth switch, so it survives a restart, and 100 % stays a little below the bottom because a square wave at full range clips. `E_INVAL` outside 0 to 100 |

- **The tone is composed by the driver and not by the interpreter**: the stack calls its buffer fill from **its own** task and entering
  Lua from there would be asking the turn for something the radio's task cannot wait for. What an app does is say "440 Hz
  for two seconds" and carry on with its life; what the speaker hears is what the driver composes, and what measures it is
  `sys.stats()`.
- **A radio never stays whistling in an empty living room**: if the app that made the tone sound dies, is killed or its page leaves, the
  kernel's turn silences it and says so once in the log. An app also does so in `on_close`, but the system does not trust it
  (`kernel::a2dp::poll`).
- **The state is ruled by the stack and not by the app**: `ready` means that there is a device linked and the channel open; `sending` that
  the sound runs there. An app that wants to wait for the link looks at `a2dp.state()` with `sys.delay`, which is what `speaker` does.
- **At the prompt, `bt` changes sides**: on this band `bt` is the same command with the sound source inside —`bt on`, `bt off`,
  `bt scan`, `bt devices`, `bt connect`, `bt disconnect`, `bt tone`, `bt silence`, `bt volume [0-100]` and `bt play <name> [tempo]`— and **a
  `bt sink` is a
  refusal with the reason**, because this build does not carry the receiver (docs/50). **`bt play` reads the melody from a file**
  (`/apps/<name>/res/tune.txt`, one line `<note> <sixteenths>`) and leaves it to the driver, which the sound task walks through: the prompt
  does not wait eight seconds, and the same data is read by the app that wants to play it (docs/30, docs/50).
- **The two apps that use it** are `speaker` (search and link) and `tones` (make sound), both shell apps and without a
  page: what a person reads is the port (docs/40).
## `ui`

The app's view: **its own canvas**, and the moment when it asks the system to put it on the screen.
The screen has a single buffer and it is the system's; the app draws on its own, and `ui.present` is the only thing that
makes it reach the screen. **The system never draws an app's page** —no splash, no clearing when
an app leaves—: every app decides **what** is drawn, with **what quality** and **when** (docs/50).

The only thing the system draws is **the top 48 rows**: the bar with the time, the app's title and the
charge, which is no app's (docs/50, "The system bar"). That is why an app's view starts at
row 48 and `ui.caps().y` says so.

**And the 48 rows can be the app's** (0.136.0, docs/46 D1): `ui.full_screen(true)` asks the system to take the
whole screen, and the system gives it —the view becomes **540 × 960** and starts at row 0, and
the bar hides and is not drawn again until the page stops being whole—. The system tells it the
new size with `on_resize`, which is the same hook as a rotation. **The way out is not the app's**: three taps
in a row on the screen are the system's, which takes them off the queue before the app reads them, and they put
the bar and everybody's view back. And **an app that ends gives the screen back** —for good or because it dies—,
because the next page and the bar are not its to keep.

| Call | Returns | Notes |
|---|---|---|
| `ui.caps()` | `{width, height, levels, x, y}` | The size of the **view**, its levels (16) and **where it is** inside the screen. The height is **what is left above the keyboard** while the band is on the screen (0.84.0) |
| `ui.clear(level, [mode])` | `true` or `nil, error` | The whole view in one level. **And the widgets that were there are drawn again** (0.186.0): the view's paper takes away the ink of all of them, and the system asks them for the drawing as it does with a hole in the page —before, a widget that had not moved its box never came back and the page was left without it (the `New` button of `2048`, docs/45, docs/90)— |
| `ui.rect(x, y, w, h, [level], [mode])` | `true` or `nil, error` | A rectangle; `level` 0 by default (black) |
| `ui.pixel(x, y, [level], [mode])` | `true` or `nil, error` | A pixel |
| `ui.invert(x, y, w, h, [mode])` | `true` or `nil, error` | **Turns a box round: ink becomes paper and paper ink**, level by level (5 becomes 10), which is the drawing that says "this is the one that will answer" on this screen (0.178.0). It is a primitive and not a way of drawing because what is turned is **what is already there**: a picture's paper, its greys and the letter in the middle (docs/92) |
| `ui.present([mode])` | `true` or `nil, error` | **The system composes** what has changed into the screen's buffer and asks for the painting. Without `mode` **the system chooses the page's quality** (0.179.5): `gl16` —sixteen levels and no flash— and `gc16` when the panel has already taken so many passes that ghosting is left; **a quality that the app named in a drawing is respected**. With `mode`, everything that is pending is drawn with that one and nothing else —**in its own boxes**, because two boxes that do not touch do not become a single one that also covers the air in the middle (0.179.57, docs/50)—. **If the panel says no because it is still moving the ink of the previous painting, the page is not lost** (0.118.2): it stays pending and the system asks for it again on its own when the screen can take it, that is, a `nil` here does **not** mean that the page will never be seen (docs/50, docs/92 §33) |
| `ui.damage()` | number | How many regions are waiting for a `present` |
| `ui.forget_damage()` | `true` or `nil, error` | **What has been drawn owes nothing to the screen** (0.200.54, the owner: *"the epub should show nothing and the user would notice nothing"*): it empties the page's damage **and the damage of every widget inside it**, with the drawing each one still owed —a widget born on this page carries `needs_draw`, and without this the first `present` would draw it and mark its box—. It is what a **silent return** does (docs/46, docs/60): the page is composed —the buffer has to tell the truth, or the next box would compose a hole— and what is on the screen is already this same page, so presenting it would be a whole pass to put the same drawing back. **And the kernel draws the page before it drops the damage**: the walk a `present` does, root and children, which composes every control that was never drawn —a key, an hour sign, the map of a page built a moment ago— into the page's buffer and paints nothing. Without it a control was white paper in that buffer and the first paint that covered it took the drawing away from the glass. **It is not for any app**: the one that says it is the one that knows the screen is still its own (docs/50) |
| `ui.present_over()` | `true` or `nil, error` | **The present of a boot** (0.189.38, the owner: *"that way the splash stays with the progress bar that grows while the app loads completely"*): the app has put an image in the manifest, the system has washed the screen with it and **owes the whole page**, and this debt is what takes it away. This call puts on the screen **the boxes of what the app has drawn** —the progress bar, and nothing more— on top of the image and **leaves the debt whole**, that is, the app's page arrives entirely with the final `ui.present()`. With a page that is not owed it does the same as `ui.present()`, and with a system card on top the card's rule rules (nothing goes up). **An app that never pays the debt never shows its page** (docs/50) |
| `ui.title(text)` | `true` or `nil, error` | The title that appears **on the system bar**. **It is not needed to put the app's name there**: the system already writes the `title` of `manifest.json` when it opens the app. The call is to say **something else** there and for a concrete reason — the reader puts the open book, the attendance clock puts the day— |
| `ui.rotation([degrees])` | the current rotation | **Turns the whole page**: 0, 90, 180 or 270. The screen, the bar and the fingers turn with it, and the app receives `on_resize` with the new size. **It is not saved**: the rotation a person chooses is said with the `rotate` command (0.190.281) and it is what the day page has at boot; an app that asks for one for itself gives it back on farewell (`btkbd` does) |
| `ui.full_screen([on])` | whether it has the whole screen, with an argument; `true` or `nil, error`, without | **The whole screen** (0.136.0): the bar of the 48 rows goes away and the view is the whole screen, `540 × 960` from row 0, and the app receives `on_resize`. Without an argument it only answers whether it has it (the same shape as `ui.rotation`). **The way back is the system's and not the app's**: three taps in a row on the screen bring the bar back, the app never hears them and only receives `on_resize` with the size back; and an app that ends —for good or through an error— gives the screen back on its own. **While an administrator app has the screen locked, giving it back is refused with `E_PERM`** and the three taps are not there (see `admin`, 0.189.99) |
| `ui.idle()` | boolean | Whether the previous painting has finished. **It does not say yes before the engine has had time to mark itself busy**, that is, it can be asked right after `present`. **And it is the moment when the system draws what the panel refused** (0.118.2): waiting here for a page that has not gone up is the way to see it arrive (docs/50) |
| `ui.resize(w, h)` | `true` or `nil, error` | A view of another size: the system makes another one, white, and calls `on_resize` |
| `ui.splashes()` | table of words | **The moments of this build**, in the system's order: `boot`, `poweroff`, `reboot`, `charging`, `sleep`, `lowbatt` and `oops` (0.183.0). It is the same list that `splash` gives at the prompt, that is, a page cannot name a moment the system does not have (docs/50) |
| `ui.splash(word)` | `true` or `nil, error` | **The image of a moment on the screen** (0.183.0): the whole panel is washed and the drawing goes in the middle, at its size and without scaling, over **the page that its edge asks for** (`/res/splash/<word>.png`). With a path (`/res/x.png`) it is any image, and `'hide'` turns the screen back to paper. **It draws outside the page**: the app's view does not change, and the way back is the app's —give the page and make it again, or mark it whole— because the system has nothing to repaint there; the system bar comes back with the first page that is presented (docs/50, docs/90) |
| `ui.canvas(w, h)` | **an object** or `nil, error` | A widget **with its own view**: a buffer and a place, which the system composes with the rest when the app does `ui.present` (see below) |
| `ui.control(w, h)` | **an object** or `nil, error` | A widget **without a view**: a frame with children that **costs no pixel** and that draws on the canvas that contains it, cut to its frame. A grid, a box or a spacer are this; with `focusable = true` it also enters the dial's and the touch's traversal, with `on_activate` as a click |
| `ui.map(w, h)` | **an object** or `nil, error` | **The map, a widget of the system** (1.1.30): the card's tiles, the zoom, the middle and everything on top of it —the street of a search, the drop, the destination, the person, the scale, the boxes on the side and the search capsule— **are drawn by the kernel** (`kernel/mapview.cpp`), and the widget keeps nothing of the drawing: what is on the screen is what its fields say. **The tiles' queue, on the other hand, is
its own** (12/12): `map:pump()` downloads what is missing and the page only reads the numbers. See § the map |
| `ui.view3d(w, h)` | **an object** or `nil, error` | **The 3D view, a widget of the system** (1.1.83): a model of the disk, the turn, the camera and the two inks are the page's and **the projection and the sample of the textures are the kernel's** (`kernel/view3d.cpp`). The fields are `model`, `rotation` (nine numbers), `zoom`, `camera`, `shift_x`, `shift_y`, `paper`, `ink`, `block` and `edges`; `view:load()` and `view:forget()` own the model, and the painting is the present's. See § the 3D view |
| `ui.label(w, h)` | **an object** or `nil, error` | A **viewless** widget that is a line of text: background, colour, face, alignment and clipping with `...` (see below) |
| `ui.button(w, h)` | **an object** or `nil, error` | A **viewless** widget with a background and a border that can have a child; the child is put with `button:add` and is cut to the button's frame. **`framed`** (0.185.0) leaves it **without border and without shadow**: its page's paper is its face and the ink is only the content, and **`icon`** (0.185.0) puts **a mark of the system** there instead of the word —`back`, `close`, `settings`, `reboot`, `poweroff`, `deepsleep` (the moon, 0.189.25), `home`, `lock`, `bluetooth`, `wifi`, `gps`, the two of the games, `pause` and `play` (0.192.26), and **the two of the drawing app**, `bucket` (the paint bucket) and `brush` (the big brush) (0.192.47), and **the three of the store**, `trash` (the bin), `thumb` (the thumb up) and `upgrade` (the two chevrons upwards) (0.200.0), **the plus**, `plus` (1.1.46), **the book**, `book` (26/12/2026, the open pages of the diary of the game, the `book-open` of the clipart), **the four of the chat** (26/12/2026): `send` the paper plane that sends —27/12/2026, the owner: *«La fletxa d'enviar es massa bàsica, jo preferiria un avió de paper»*, `paper-plane` of the clipart in place of the arrow—, `mic` the microphone, `person` the head and the shoulders of the person who wrote and `robot` the machine that answered (27/12/2026 — the robot and not the mobile, *«Canvia l'icona de l'LLM (un movil negre) per un de mes simpàtic»*), **the two of the list of chats** (26/12/2026): `pencil` the pencil that renames and `down` the chevron that unfolds, and **the sheet of a clean conversation** (27/12/2026), `sheet` the blank page with the corner folded and its **contour** —the `file` of the regular family of the clipart, *«Canvia l'icona del "+" per una icona d'una fulla en blanc»* and then *«La fulla negra que representa una nova conversa es massa fosca, pots fer-la blanca amb vores negres?»*—, `settings` being the `cog` of the same family drawn hollow for the same reason (*«L'icona de settings es massa fosc»*), **the square of the stop** (29/12/2026), `stop`, the key of the chat that stops the model while it answers, which is the whole set of thirty-one of `tools/iconart.py`—. **It is focusable and clickable** with the dial and with touch (see below) |
| `ui.checkbox(w, h)` | **an object** or `nil, error` | A **viewless** widget that is a row: **the capsule of a switch** on the left —the character `U+F204`/`U+F205` of the clipart, which is **filled with white with the knob on the left** when it is off and **all black with the knob hollowed on the right** when it is on— and the place of the words, which are a child. **It is focusable and clickable**, and the click **turns the state** and warns with `on_change` (see below) |
| `ui.progress(w, h)` | **an object** or `nil, error` | A **bar**: background, track and the part done, all from the system. `value` is 0 to 100 and **a negative is "I do not know yet"**. **It is not focusable** (3/11, 0.69.0) |
| `ui.slider(w, h)` | **an object** or `nil, error` | **A number that the dial and the finger move**: the track, the knob and the number with its unit (`suffix`). **It is focusable**: the arrows change `value` from `step` to `step`, and the app knows it through `on_change(self, value)`. **Since 0.117.0 it has to be entered with the centre button** (`editing`): outside, the arrows keep walking the dial; inside, they are the number, and the centre gives them back to the system (3/11, 0.69.0, 0.117.0). **And since 0.192.34 a finger on the tube puts the number where it has landed**, which is the only way to move a slider on a board with a screen and no dial —the app hears it through `on_change` anyway and the widget **does not** enter `editing`— (docs/90) |
| `ui.row(w, h)` | **an object** or `nil, error` | **A list row**: `title` on the left, `detail` on the right, `subtitle` below and the separator's hairline. `marked` turns it round. **It is not focusable** (3/11, 0.69.0) |
| `ui.panel(w, h, [flow])` | **an object** or `nil, error` | **The page's VBox or HBox**: `'vertical'` (by default), `'horizontal'` or `'overlay'`, with `padding` and `gap`. The children are put with `panel:add(child)`, and each cell says **its percentage of the box with `child.share`** (0.103.0) or its part of the free place with `child.weight` (3/11, 0.70.0). **`panel.background` does not draw it** —a panel is the place it lays out, not an opaque box—: a view's paper is a `ui.label` with `background` (0.192.40) |
| `ui.tabs(w, h)` | **an object** or `nil, error` | A **strip of tabs**: `items` (an array of words, eight at most) and `index` (1 to n, and 0 = none). **It is focusable, with one stop per tab**: the arrows go from one tab to the next, the centre chooses the one of the circle and `on_change(self, index)` warns; `focus_index` says which one has the circle (3/11, 0.70.0 and 0.99.0). **And the circle follows the chosen tab** (0.192.49): when an app puts the focus on the strip (`ui.focus(tabs)`), the inversion goes to the tab that `index` says and not to the dial's first stop, which is what made a page say one thing and show another (found in the `lora` app). `focus_index` is also written, for an app that wants the circle on a tab other than the chosen one. **And a strip that can be closed** (0.161.0): with `closeable = true` each tab carries a **`X` on the right, centred vertically**, and `tabs:tap(x, y)` says what the finger has done —if it was a cross it calls **`on_close(self, index)`** and it is the app that frees what was behind it— and `on_change` if it was the word of a tab |
| `ui.tree()` · `ui.tap(x, y)` · `ui.poke(c, what)` · `ui.swipe(dx, dy)` · `ui.key(name)` | table · table or `nil, error` · `true` or `nil, error` · `true` or `nil, error` · `true` or `nil, error` | **The page seen from outside** (0.200.5): `ui.tree()` returns every widget —`n`, `kind`, `slot`, `x`, `y`, `w`, `h`, `text`, `title`, `focused`, `focusable`, `parent` and the widget itself— from the parent to the children; `ui.tap(x, y)` presses the deepest widget of that point that has `on_click`, as the finger would; `ui.poke(c, what)` sends `'click'`, `'press'`, `'release'` or `'focus'`; **`ui.swipe(dx, dy)`** puts a `drag` in the screen's queue and moves the pages that only read `touch.gesture()`; and **`ui.key('centre' | 'up' | 'down')`** presses a key of the board through the dial's path and `on_button`. The five are **Lua on top of the tree and of the system's two doors** (`touch.feed` and `button.press`) and not kernel functions: what they have to call has to run inside the app's VM, which is where the finger calls it (docs/30, docs/90) |
| `ui.focus(control)` | **nothing** | **Where the dial is**: the app puts it on one of its widgets when its page has been built again and the one that was there is no longer there. Without this the round starts at the first widget of the tree —the strip of tabs— and the arrows change the tab forever (7/11, 0.97.4). A widget that cannot be focused does nothing |
| `ui.dots(w, h)` | **an object** or `nil, error` | **The system's pager**: `pages`, `current`, `level` (the ink, 0 by default) and `background`, with the ball of the page you are on full and bigger (25) and the others as rings (19), joined by a bar of 3 (0.94.1); if the pages do not fit, the window of the ones that fit and **three smaller balls at each end** that does not reach (0.139.0). **It is not focusable**, and with a single page it draws its paper and no ball (0.176.0). **The design box is 37** (the ball of 25 and twelve of air below) and a lower box shrinks the whole strip by the same factor: **the foot of a list and the foot of a grid always ask it for this box**, that is, the pager is the same everywhere (0.176.0, docs/92 §27). **It takes up to 512 pages** (0.138.0): before they were one byte with a cap of 32, and a chapter of a book has more |
| `ui.list_entry(w, h)` | **an object** or `nil, error` | **A row of a list that the app builds** (0.104.0): paper, ink, separator, `marked` and focus, and the content is a child |
| `ui.grid_entry(w, h)` | **an object** or `nil, error` | **A cell of a grid that the app builds** (0.105.0): the same widget as `ui.list_entry` without the separator line, and the content is a child (an icon with its name, a box of two cells, an image) |
| `ui.list(w, h)` | **an object** or `nil, error` | **Rows in pages and never scroll**: `items` (a list of tables with `title`, `detail` and `subtitle`, or of strings, which are the title), `row_height`, `page` and `marked` (the chosen row of the whole list, 1 to n, or 0). **The foot is the system's pager** (0.174.2, the same drawing as `ui.dots` and **with the same box of 37 and the same ink as the widget**: ball of 25, rings of 19 and the bar that threads them) and it goes **at the bottom of the box, as low as it can be** (0.183.2, the owner: *"the pager has to be as low as possible in the widget to leave as much space as possible for the entries"*), and **the dial's arrows change the page** with `on_page(self, page)` (3/11, 0.71.0; the design box since 0.176.0). **A finger that walks sideways —also passes it, and one pass beyond the last visible row too** (0.179.4; **sideways and nothing more**, 0.188.5; **right is the previous page and left the next one**, 0.189.1), and **the gesture is of the list where the finger landed** even if the finger leaves the row (0.183.2) |
| `ui.textbox(w, h)` | **an object** or `nil, error` | **A line where you type**, with the block cursor: `text`, `cursor` (how many bytes are before the cursor), `caret` (the block, which **is born off**: the system turns it on in the box that has the focus and makes it blink; the app reads it), `mask` (dots instead of letters), `color`, `scale`, **`keyboard`** (`'alpha'` by default or `'numeric'`), **`readonly`** (a page that is read and not written: the cursor is there and the keyboard never goes up, 0.116.0), **`framed`** (whether the widget has a border; `false` leaves it out and the page's paper reaches the edge, 0.116.0) and **`clear`** (the cross button that empties the box, **put by default**; `false` takes it away, 0.184.0). **Since 1.1.81 a finger that drags over the box moves the cursor** at a rate of one character every twelve pixels of travel: since the text window follows the cursor, this is what allows travelling along a line that does not fit —finger on the left shows the beginning of the sentence and finger on the right the end—, which on a board without buttons had no other door. **It is focusable** (3/11, 0.72.0, 0.91.0, 0.92.0, 0.116.0) |
| `ui.keyboard()` | **an object of the system** | **The keyboard, which is not a widget**: `kb.target = box` (where it writes), **`kb.learning`** (1.1.69: the hand band's learning mode —what is drawn is not written and it is a sample—, which is also changed from the band's `Settings`), **`kb.teach = 'a'`** (the letter that a training page is teaching, `''` to ask again with the candidates —the three are the page's and are put back when the band goes down, 1.1.83—), **`kb.write = false`** (1.1.74: the drawing is read and is **not** written to the box —the result stays in `kb:ink()` with a `seq` that grows for every letter read—, which is what a page that judges what has been drawn wants), **`kb:clear()`** (1.1.75: the stroke is thrown away —the ink box, the band's line, the strip of candidates and the reading the page was expecting—, for a person who sees that what they have drawn is not the letter) **, **`kb.keep`** (1.1.76: the band is the page's paper —the focus that goes away to a button of the page neither closes it nor forgets the box—, and **since 1.1.80 the page is not paused either while the band is on top**: a page that reads what the band has read and draws its view between two strokes has to keep turning, and that is the difference with an app that animates underneath a keyboard somebody is using) and **`kb:ink()`** (the last drawing: `any`, `text`, `strokes`, `points`, `ms`, `distance`, `side`, `seq` and `cells`, the grid of twelve cell by cell), `kb:show('alpha'\|'numeric')` (it needs a text box), `kb:hide()`, `kb:height()` (the band it takes) and `kb:visible()`. The keyboard **draws the system**, not the app; since 0.83.0 it is a QWERTY of lower case with capitals, space bar and icons, and the band makes four rows in both sets. **Since 0.84.0 the app's view is what is left above the band** (`ui.caps().height` drops to 656 and the app receives `on_resize`). **And what an app does in `on_resize` is place its controls, never make them again** (26/12/2026, the owner: *«no es veu el cursor i passen coses rares. Al xat en quant toques la caixa, es desplaça sobre el teclat! Revisa com es redueix la vista del programa per encabir el teclat i al amagar-se es restaura»*): the box that is being written into is the target of the band and the owner of the caret block, and a page that releases it there leaves a band that types nowhere and a box with no cursor — **the editor is the model**: `on_resize` resizes and places the box it already has, washes the page and presents it again (docs/90, docs/94). **Since 0.91.0 it follows the focus**: a finger on a box that takes keys (one that is not `readonly`) opens the band and the box becomes the target; a finger outside closes it (3/11, 0.72.0, 0.91.0). **Since 0.107.0 the keys are 64 pixels high** and the letter takes the key's height, and the backspace has the icon of its symbol. **And since 27/12/2026 the band has three sizes and the finger changes them** (the owner: *«Fer que el teclat pugui créixer o encongir-se segons les necessitats del usuari. Només farem 1 pas més petit i un dit més llarg · Swipe amunt començant sobre el teclat => ampliar teclat · Swipe avall que acaba sobre el teclat => encongir teclat»*): **48, 64 and 84 pixels a key** —one step down, and a finger of nine millimetres up—; a swipe up that begins on the keys makes them taller and a swipe down that ends on them makes them shorter, the page hears `on_resize` because the band takes rows of its view and gives them back, and the page hears nothing of the contact that shrank it. **A key is pressed when the finger lifts** and not when it lands, so a swipe that crosses a key types no letter, and the band still never takes more than two fifths of the view |
| `ui.dialog(w, h)` | **an object** or `nil, error` | **A card over the page**: `title`, `text` (which **wraps** into lines and is not cut), `note`, `accept` and `cancel`, `emphasis` (the door that is inverted: 0 none, 1 the cancel, 2 the accept) and `choice` (the door where the dial is). The finger chooses the door it touches; the centre presses `on_accept`/`on_cancel` (3/11, 0.73.0) |
| `ui.sparkline(w, h)` | **an object** or `nil, error` | **The shape of the last samples**: one bar per sample (the oldest on the left), the height against **the window's peak**, and `top` for a second series that is part of the same total (it is drawn hollow). It is not focusable (3/11, 0.74.0) |
| `ui.chart(w, h)` | **an object** or `nil, error` | **A series in time, with a scale and hours** (0.189.144): `values` (the numbers, the oldest first), `times` (the minute of the day of each one, **negative when the board has no clock**), `suffix` (what is written after the three numbers, `'%'`), `scale` (the step of the numbers), `min`/`max` (the series' **physical range**, zero and a hundred by default), **`decimals`** (0, 1 or 2: the value arrives multiplied by the power of ten that this field says, 0.189.169), **`left`/`right`** (the two texts of the axis, which are the app's because an hour is not a date), **`gap`** (the minutes of the hole, `60` by default —six samples of a ten minute log— and **`0` = there is none**, which is what an already pruned series asks for) and **`span`** (0.192.50: the window that does not move, in the same units as `times`; `0` is the one of the samples and a number makes the curve walk), and the two tones. It draws the frame, three guides with their number on the left, the line through the points, the square of the last sample and the two tips of the axis; **one hundred and ninety-two samples at most** (0.192.60, which are half an hour at ten seconds and not the forty-eight of 0.189.144) and the line is cut where the log has a hole. **It is not focusable**. **And the numbers' font** (0.200.38): `face` is the object that `ui.load_font` returns —the same as `cv:font(f)`— and `nil` goes back to the system's; the size is said by `scale` (1 to 8) and with the two things a chart is read from afar (docs/30, docs/90) |
| `ui.pie(w, h)` | **an object** or `nil, error` | A **pie of four slices at most**: `slices` (values; the angles come out of the sum) and the darkest tone; the other three are four steps further, which is how the app can draw the legend (3/11, 0.74.0) |
| `ui.month(w, h)` | **an object** or `nil, error` | **A calendar month**: `year`, `month` (1 to 12), `selected` and `today` (a day of the month, or 0), `weekdays` (seven short names, which are the app's business **and go from Monday to Sunday**), **`marks`** (the list of days that carry a dot, 0.189.171), `color`, `dim` and `scale`. Seven columns and **six weeks always**; the chosen one is inverted **while the keys are used** (it is the cursor) and today's carries a rounded ring. The arrows walk the days and the centre chooses with `on_pick(self, day)` (3/11, 0.75.0). **Since 0.170.0 the first column and the names turn with `time.week`** and February has the days the calendar says |
| `ui.menu(w, h)` | **an object** or `nil, error` | **The context menu**: a card of options over the page. `items` (an array of words, or of tables with `label`, `tag`, `hidden` and `primary`, twelve at most), `index` (the option where the dial is, 1 to n), `title`, `color`, `dim` and `scale`. **An option that the app cannot do now is hidden** (`hidden`) and is not shown dead; the `primary` one carries **a one pixel hairline** and the dial's one is a **band of ink from end to end** (0.177.0: it was a key with relief and the primary one was inverted). The arrows skip the hidden ones and the centre, or a finger, chooses with `on_pick(self, index)` (3/11, 0.76.0). **It is a card** (0.192.39): the page behind does not receive the finger and a tap outside closes it through `on_cancel` |
| `ui.menu_bar(w, h)` | **an object** or `nil, error` | **A menu bar**: `items` (up to five titles; each one `{title=..., items={...}}`), `open` (the unfolded title, 1 to n, or 0), `index` (the entry where the dial is), `bar_height`, `color`, `dim` and `scale`. An entry is a word, `{label=, checked=, enabled=}` or `'-'` for a line — **with `checked` the entry carries the box, full or empty, and without the field it carries none**. **A choice calls `on_pick(self, title, entry)` and the system folds the menu** (3/11, 0.77.0) |
| `ui.textbox_multiline(w, h)` | **an object** or `nil, error` | **A field of several lines**: `text`, `cursor` (bytes before the cursor), `caret` (the block, which is born off like the one of the single line box), `wrap` (whether long lines are broken), `top` (the first row seen, or `-1` for the cursor to choose it), `color`, `background`, `border`, `scale`, **`keyboard`** (like the one of a line), **`readonly`** (it is read and not written: the cursor is there and the keyboard does not go up, 0.116.0) and **`framed`** (with or without a border, 0.116.0); **`box:rows()`** says how many rows are seen and **`box:lines()`** how many the text has. **If the text does not fit, the right side is a scroll bar** that the finger moves if the app has registered the gesture with `on_swipe`. **Return writes a line break** and the finger puts the cursor where it touches (3/11, 0.78.0, 0.88.0, 0.91.0, 0.92.0, 0.116.0) |
| `ui.picker(w, h)` | **an object** or `nil, error` | **The drop-down of a choice** (0.189.102): the system card with `title`, `items`, `index` (1..n, 0 = none) and `page` (1..n, 0 = the one of the chosen), the rows of a page with the columns that the longest text asks for, and **two keys at the foot** that turn the page. The finger, the dial and the centre are its own: a row chooses (`on_pick`), a key turns and **does not choose**, and the centre chooses where the band is |
| `ui.selector(w, h)` | **an object** or `nil, error` | **A field that is chosen and not typed**: `label` (the question, in the `dim` tone and small), `items` (the options), `index` (**the chosen one, 1 to n, and 0 = none**, which is a real state), `empty` (how "none" is said in the app's language) and `choosing` (whether the list is on top, which inverts only the arrow's column). **The list is not in the widget**: the finger or the centre fire `on_open(self)` and the app puts a `ui.menu` there (3/11, 0.79.0) |
| `ui.notification_bar(w, h)` | **an object** or `nil, error` | **The band of notices**: `items` (each notice is a word or `{title=, text=}`, **the newest at the end**), `color`, `dim`, `background`, `border` and `scale`. The cards stack upwards with **the newest at the bottom**, three at most; what does not fit **is not lost**: it is counted with a `+N`. The cross fires `on_close(self, item)` and the card `on_pick(self, item)` (3/11, 0.80.0) |
| `ui.icon_grid(w, h)` | **an object** or `nil, error` | **A grid of cells with pages**: `items` (a word, or `{label=, mark=}`, where `mark` is the short word of the icon's box), `index` (the cell where the dial is, 1 to n, or 0), `marked` (the chosen one, which is inverted), `columns` (0 = the widget decides by the width), `color`, `dim`, `scale` and `lines` (**the lines a name can make, 1 by default and 0 for the whole text**, 0.200.67). **The page follows the cursor** and the arrows walk the cells; the centre and the finger choose with `on_pick(self, index)` (3/11, 0.81.0). The foot is the **system's pager** and **a finger that walks sideways passes the page** (0.175.0; sideways and nothing more, 0.188.5, docs/30; **right is the previous page and left the next one**, 0.189.1). **The cursor is written by the system** when a cell takes the circle (0.179.4) |
| `ui.frame(x, y, w, h, [level], [mode])` | `true` or `nil, error` | The **surround** of a box, of one pixel, and the middle untouched |
| `ui.line(x0, y0, x1, y1, [level], [mode])` | `true` or `nil, error` | From point to point |
| `ui.circle(cx, cy, r, [level], [mode])` | `true` or `nil, error` | The circle's **line** |
| `ui.disc(cx, cy, r, [level], [mode])` | `true` or `nil, error` | The circle **filled** |
| `ui.text(x, y, text, [scale], [level], [mode])` | `true` or `nil, error` | A text with the canvas's face and, if it has none, with the system's font, `scale` times its size (1 to 16) |
| `ui.text_width(text, [scale])` | pixels | How long the text is with the system's face: what centres a text in a box of fixed width |
| `ui.wrap_height(text, width, [scale], [lines])` | pixels | **How tall a text is when it breaks at the last space that fits** in this width (0.200.67), with the same breaking that a `label` draws. `lines` is the widget's ceiling, **zero —the default value— for the whole text**. It is what an app asks before making a widget as tall as its words: a grid cell is as tall as the name it carries inside |
| `ui.line_height([scale])` | pixels | **The height of a line** with the system's face (0.121.0). `ui.text` puts **the top** of the line at `y`, that is, a text centred in a box is `y + (height − ui.line_height(scale)) / 2`. It is the other half of `ui.text_width` and **it is not assumed**, because the system's two faces do not make the same line: the disc's outline one makes eleven pixels of line per step and the flash's five by seven table makes seven (docs/92) |
| `ui.image(x, y, path, [w], [h], [mode], [mask], [silhouette], [silhouette level])` | `true` or `nil, error` | **An image from a file**: without `w` or `h` it is drawn at the file's size; with a size, it is scaled to the nearest. **`mask`** (0.169.0, the seventh) leaves the pixels that the PNG says are transparent as they were underneath instead of painting the alpha's white on them. **`silhouette`** (1.1.98, the eighth) is the thickness in pixels, 0 to 5, of the entity silhouette: the kernel streams the sprite's opacity rows through a bounded row window, dilates them and paints the ring around the opaque pixels with **`silhouette level`** (the ninth, 0 to 15, paper 15 by default) after the sprite is drawn, skipping the sprite's own opaque pixels. It needs no extra tilepack assets and is not a Lua pixel loop; a value outside 0 to 5 or a level outside 0 to 15 is `E_INVAL` |
| `ui.image_info(path)` | `{format, width, height}` or `nil, error` | What the file's header says, **without drawing it** |
| `ui.sprite_box(path)` | `{w, h, ax, ay}` or `nil, error` | **The box of a sprite of a tile pack** (1.2.12): a path `pack.tpk#name`, and the width and height of its picture and the anchor its pack carries in the entry of the sprite (`TPK2` version 2, docs/75). It is what places a tile: `x = cell_x - ax`, `y = cell_y - ay`. A pack of version 1 has no box (`E_INVAL`, `the pack carries no box for this sprite`) and a name that is not in the pack is `E_NOENT` |
| `ui.load_font(path)` | `font` or `nil, error` | **A face from a file**: from its `res/` (`/res/x.lfont`, `.bdf`, `.pcf` or `.ttf`) or from the disk's faces folder (`/fonts/dejavusans.ttf`, see below, docs/70); the block of glyphs is the app's and counts towards its budget, and a `.ttf` is the whole file |
| `ui.font(font)` · `cv:font(font)` | `true` or `nil, error` | The view's face and a canvas's; `nil` goes back to the system's |
| `font:text_width(text, [scale])` | pixels | How long a line is with this face |
| `font:size()` | width, height, glyphs | What the face says about itself |
| `font:release()` | `true` | Gives the block back; the canvas that was using it goes back to the system's |

- **`ui.idle()` is the question of the painting, and the number comes from counting from before.** `ui.present` does not
  wait for the screen: **it returns at once** and the ink carries on by itself, and `ui.idle()` is what says
  when it has finished. To measure how long a page takes, it is counted **from before the `present`** until
  `idle()` says yes, and **no sleep is put in the middle**: an app that sleeps 120 ms and then asks
  takes out a 120 ms that is its own and not the ink's (which is what happened with a whole page until 0.19.2, and it
  is written in `docs/95`, E-7). The controller's engine does not mark itself busy in the same instant it receives
  the command, and that is why the system does not answer "it has finished" until some milliseconds have passed: it is a guard
  of the driver and not a measurement (`docs/50`).
- **Images are files and not tables of pixels in memory.** `ui.image` reads the header, downloads the
  rows one by one and leaves them on the canvas, and what is left in the heap when it returns is what was there before. The
  formats read today are **PNG** (colour types 0, 2, 3, 4 and 6, depths 1 to 16, all the
  filters, **and the rows in as many `IDAT` as the program that wrote it wants**: 0.189.55 —one every
  65 536 bytes of stream is what a drawing editor makes, and until then the reader refused any image with more
  than one, which is what `the file is not a picture this system reads` was on a good photo; the bodies are copied to the
  caller's block when there is more than one, because this project's zlib is a single call—), **JPEG** (base and extended sequential, with any sampling factor and restart markers),
  **BMP** (1, 4, 8, 16, 24 and 32 bits, with or without a palette, top or bottom up), **GIF** (87a and 89a, the first
  image, LZW, transparency and interlacing —**and only the first**: an e-ink page shows an image and not
  an animation, and the decoder passes the rest of the file without reading it; an animation on the screen is **a
  sequence of PNGs and a loop**, which is what the `loading` app does with `tools/gif_to_frames.py`, 0.189.59—), **ICO** (a BMP image or a PNG inside) and the
  **netpbm** family (`PBM`, `PGM` and `PPM`, in text and in raw), **`ICS1`**, the kind of file of a den of this system
  (four bits per pixel, the width always even): a book's den that `epub.thumbnail` writes is read
  here like any other photo, which is what makes an app leave a thumbnail and another one be able to draw it
  (0.146.0), **`RLE2`**, a two-bit RLE picture (0 transparent, 1 ink, 2 paper; row runs, an all-transparent
  row token and a repeated-row token) with transparency, and **`RLE4`**, its four-bit extension for the shaded
  tile packs (a run token of one to fifteen pixels of any of the sixteen levels, transparent runs of their own,
  the same row tokens). A path of the form `/res/tiles/tiles.tpk#name` selects one sprite from a `TPK2` tile pack (a hash
  table and fixed directory of names, offsets and sizes); the pack is one file on the flash instead of hundreds
  of PNGs. **A directory entry of version 2 carries the box of the sprite as well** (1.2.12, docs/75): 64 bytes —
  its name, the offset and the size of the payload and `w`, `h`, the anchor `x` and the anchor `y` — so the anchor
  of a tile travels in the pack with its picture and `ui.sprite_box(path)` is the door that answers it; a pack of
  version 1 has no box. **A pack may keep its sprites in an atlas**: the directory payload of a sprite can be a `CRP2`
  descriptor —the atlas's offset and size in the pack, the rectangle `x, y, w, h` of the sprite in the atlas and
  one to four rectangles of other sprites packed inside it to clear— and the kernel cuts the rectangle out of the
  `RLE2` atlas at draw time (`decode_rle2_crop`), walking its rows up to the sprite and building only the rows of
  the crop; the picture is the crop, so its size is the rectangle and not the atlas. **An atlas may be stored
  compressed with LZ4**: the payload is an `LZ4A` container —the magic, the size the block unpacks to and the
  width and height of the picture— with an LZ4 block of the `RLE2` bytes (`lib/lz4`, docs/70), so the pack keeps
  the compressed atlas on the card and in memory and the kernel unpacks it into the scratch when a sprite is cut
  from it (`scratch_bytes` asks for the plain atlas and the four rows of the crop). What is not read is said with a code and is not drawn
  wrongly: an interlaced PNG (Adam7), a progressive or arithmetic JPEG, a JPEG of four components (CMYK) and
  a BMP compressed with RLE are `E_UNSUPPORTED`; a file that says it is an image and is not, `E_IO`; one more
  than two megabytes or an image of more than 4 096 pixels a side, `E_INVAL`/`E_NOSPC`.
- **The colour is the paper's.** A colour image is converted to the screen's sixteen inks with the
  **luminance** (0.299·R + 0.587·G + 0.114·B, in integer arithmetic) and an **ordered dither** of 4×4: an
  eight bit gradient looks like a gradient and not like sixteen bands, and a pure black is black everywhere. An
  image with transparency is composed **over the white paper**, which is what is underneath it (docs/50).
- **The size that is asked for is a scaling to the nearest.** `ui.image(x, y, path, w, h)` draws the image at
  `w`×`h`; an image of 96×72 at 480×360 takes twice the pixels of the page and is not interpolated, because sixteen
  levels have nothing to interpolate (docs/30).
- **An entity silhouette is made by the kernel, not by extra tiles** (1.1.98): the optional `silhouette` argument
  of `ui.image` and `cv:image` (0 to 5 pixels) dilates the opaque pixels of the picture by that box radius and paints
  the outer ring in the requested level —paper 15 unless the app names another— after the sprite, skipping its own
  opaque pixels. Opacity is read row by row from the decoder or from the cached image (compact `RLE2` codes or the
  cached one-bit mask), and the dilation runs in C over a small ring of `2 * radius + 1` rows: the scratch is
  `window * (ceil(w / 8) + ceil((w + 2r) / 8)) + ceil((w + 2r) / 8)` bytes, independent of the height, and it is
  taken with the no-relief allocation door. If the cached row window cannot be allocated, the cached picture falls
  back to the direct ring scan; the damage box grows by the same radius, so a partial repaint does not cut the ring.
  Zero disables it and keeps the ordinary image path. Opacity masks are emitted by the formats that define one
  today (`PNG`, `GIF`, `ICO`, `RLE2`, `RLE4`); the other families (`JPEG`, `BMP`, `PNM`, `ICS1`) are treated as
  fully opaque by the silhouette.
- **Every drawing keeps its region and, if the app names it, its quality.** `ui.rect(0, 40, 60, 120, 7,
  'gc16')` notes "from (0,40) to (60,160), and let it look good"; `ui.rect(0, 220, 40, 40, 0, 'du')` notes "this
  box, and fast". **A named quality is the app's and the system does not argue it**; what does not carry one
  is from a widget that draws asking for `du`, which is the cheap one and not a promise about the panel (0.179.5).
  `ui.present()` gives the regions that do not carry one the page's quality, and since the controller can only
  paint one thing at a time, the second waits for the first to finish (docs/50).
- **What can be joined is joined.** Two regions of the same quality that touch (within two pixels)
  are painted in one go, and two runs of text are one. If an app draws more than eight different regions
  before a `present`, all of them become one, with the strongest quality of the ones there
  were, and this region includes the last one that has been drawn; `ui.damage()` says it before paying for it.
  **Before it was a `gc16`** (0.179.5): a page of nine widgets became the painting that makes the flash
  without anybody having asked for it, and now the one that decides is the `present` as in the rest of the pages (docs/50).
- **A page is a single painting** (0.179.5): if what has changed covers **half the screen or more**, or they are **four
  boxes or more**, it is painted in one go —the panel paints one box each time and every pass waits for the ink, that is,
  four boxes are four passes for one page—. Two boxes are two: the circle that leaves one
  widget and the one that arrives at another do not touch, and joining them would paint the air in the middle.
- **And what is joined cannot paint the air in the middle** (0.177.4). The union of two regions that do not touch
  is a rectangle that also covers what nobody has changed, and that is ink in the wrong place on a
  panel that flashes when something is written on it. A cell of the first row of a grid and the one of the row
  below were painted as **a single region of 500×246** —the two rows— for two cells of 250×123; now what
  is joined can add a fourth part of the small piece and nothing more, that is, the letters of a word
  are still one painting and the bands are not.
- **A piece that the map already owes is not put there again** (0.177.4): if what is noted is already inside a
  pending region, the region keeps the strongest quality of the two and nothing is added. It is what
  made the drawing of an icon be painted **after** the cell that already had it.
- **The view is not the screen.** A canvas has a size and **a place** (`ui.caps().x`/`.y`), and both are
  the system's: the day two apps share the screen, or the system keeps a strip, an app's
  view will be smaller and will be in another place. The drawing and the `present` do not notice —the
  coordinates are always the view's— and it is the system that translates them to the screen, cutting what is left
  out (docs/50).
- **And the row that decides whether a finger is the bar's is the screen's, not the view's** (0.192.32): `turn_frame` asked `ui::canvas().y` —the offset of the app's view— which rows were the bar's, that is, a view that said it started at
  row zero (the whole screen of an app) made **every finger on the first 48 rows the page's**: the log said
  `the contact at 286,6 is the page's` and the gesture that arrived did not carry `on the bar`, and the system's two cards hung from a
  bar that nobody could touch. Now it asks `bar::visible()` and `bar::height()`, and the same holds for the bottom strip
  (`display::height() - bar::strip_rows()`), and the contact's line says what it has counted with: `the contact at 286,6 is the page's
  (page turn 0, bar 1 of 48 rows, view at 48)`.
- **And the two cards are asked for the screen's number, not for a conclusion** (0.192.33): `take_a_drag_down_from_the_system_rows` and
  `take_a_drag_up_from_the_system_rows` open the top card or the bottom one when the finger landed on the first `bar::height()` rows
  of the screen or on the last `bar::strip_rows()`, **reading `Gesture::glass_y`** —the point of the whole page before taking the view's
  offset out of it— and not the `on_the_bar`/`on_the_strip` flags, which are what the frame's turn concluded. The difference is what
  left the board without panels for a whole night: the GT911's touch said that its screen was `0x0` after a sleep —the configuration was not
  in the register when it asked for it—, the turn refused every finger and **every contact on the first 48 rows was the page's**. With
  this, neither a view that says it starts at row zero nor a chip that does not know its size can leave the system's bars
  without fingers. And an app with the whole screen —which is legitimate, it has asked for it (docs/46 D1)— has the same gesture: bring the bar back and open the
  card; a tap and a drag sideways on the same rows are still the app's.
- **And the whole screen is of the app that asked for it, and goes away with it** (0.192.30): the view can only be taken by a page, and a
  turn that finds the glass taken while **another** page is in front gives it back —`ui::give_back_a_stray_glass`, beside the
  three taps— and says the two names in the log (`the glass was taken by 'reader' and 'home_eink' is in front: the bar comes
  back`). Between that and the three taps, a board can no longer be left with the bar away: with `ui::canvas().y` at zero every
  finger on the top rows is the page's, and the two cards of the system hang from the bar —so the panels were dead and the glass
  still showed the old ink of a bar that was not there any more—. A `make_view(false)` that says no for want of memory is left
  **owed** and asked again on the next turn (docs/30, docs/50).
- **The view is the app's and not the screen's.** `ui.clear`, `ui.rect` and `ui.pixel` write on a canvas that
  the system makes when the app starts (**240 840 B on the Paper**, 4 bits per pixel: 540 × 892, which is the page
  of 540 × 960 minus the 48 rows of the bar and the 20 of the bottom strip); nothing reaches the screen until `ui.present`. An app that draws one corner leaves the previous page around it, and one that wants
  the whole page starts with `ui.clear(15)`.
- **And the twenty bottom rows are the system's even when the bar is not there yet** (0.192.28): coming back from the whole
  screen makes the view **before** the bar is seen again, and the page kept the twenty rows of the strip
  (912 instead of 892) with the strip painted on top —and, on the way, the finger that landed there was never "from the bottom", that is,
  the bottom card did not open—. What is asked is `bar::strip_rows()`, which is what the bar
  will occupy, and not `bar::bottom_height()`, which is what it occupies now. The touch suite found it (docs/30, docs/46).
- **The levels are 0 (black) to 15 (white)**, which is what the panel's four bits have (docs/50).
- **The modes are the chip's own**, and an app chooses the price: `du` (text and menus), `du4`, `gc16`
  (quality images and clearing the ghost), `gl16`, `glr16`, `gld16`, `a2` and `init` (the first one, the
  two seconds one). By default, `du`. A name that is not in the table is **refused**; it is not rounded to
  another. **The data sheet's times are not what the board does**: measured on 1/11 (docs/95, E-7),
  `gc16` paints and clears (450 ms), `du` paints but leaves a trace (120 ms), and **`du4` and `a2` did not paint
  anything** —`present` said `true` and the screen did not change—. Until this is solved, painting with `du` and
  **erasing with `gc16` over the same region** is what leaves the white clean.
- **A face can come from four formats, and the file itself says which one.** `ui.load_font` looks at the first
  line: `lunok-font 1` is the project's own format —a line of directives and the glyphs in `#` and `.`— and
  `STARTFONT` is a **BDF**, the bitmap that an X server read: `FONTBOUNDINGBOX` with the box, and
  for every `STARTCHAR` its `ENCODING` and the rows of the `BITMAP` in hexadecimal, with the leftmost pixel on
  the most significant bit. The third is a **PCF**, which is a compiled BDF: it starts with four bytes
  that are not text (`01 66 63 70`), it carries the indexed tables —metrics, bitmaps and encoding— and the
  numbers of each table go in the byte order that **that** table says (the directory, always small). What
  comes out is **the same block as always** —sixteen by sixteen, up to 96 codes from 0x20 to 0x7F, in order— and
  therefore nothing of what it draws changes: the file's face is drawn next to the system's and comes out
  of the **same font** whether it comes from a `.bdf` or from a `.pcf` (the `.pcf` is the `.bdf` passed through `bdftopcf`, and
  the test checks that the block of the two is identical byte by byte). A file that
  does not start with any of the three things is refused with `E_INVAL` and the reason (`not a font: neither a lunok
  font, a bdf nor a pcf`), and also a BDF or a PCF with a glyph of more than sixteen columns
  (`a bdf glyph is up to sixteen columns wide`, `a pcf glyph is up to sixteen columns wide`). From a PCF what is not
  known is not read and is not guessed: a two byte encoding, a bitmap unit larger
  than a byte, or the bits the other way round are refused with their reason. A **`.pcf.gz`** (the one the
  Linux distributions have) is not opened yet: it is missing gzip, which is the same deflate with a header.
- **A TrueType's outlines, read and drawn** (1/11, 0.41.0, `lib/ttf`). A `.ttf` is not a table of
  glyphs but **a directory of tables**, and what a page needs are seven: `head` (the body's size and how
  the offsets are), `hhea` and `hmtx` (the step of each glyph), `maxp` (how many glyphs there are), `loca` and `glyf` (where
  each contour starts) and a `cmap` **of format 4**, which is the ASCII segment map. A glyph is a
  list of contours of points: the ones the curve crosses and the ones it bends at, that is **quadratic**, which
  are cut into six straight pieces —up to **384 edges** per glyph, and a glyph that asks for more is cut again
  with **four and then three pieces per curve** before refusing it, because a corner is seen and a
  missing letter is not a letter— and they are filled by the **winding rule**: every edge that crosses the middle of a row
  says where it goes, and a pixel is ink when the count on its left is not zero —this is what makes the
  hole of a letter a hole and not a second blob—. What is not read is refused with the reason:
  `OTTO` (CFF contours, another format), a glyph made of pieces (`kComposite`), a glyph that does not fit even with three
  pieces per curve, and a code the map does not carry (`kNoGlyph`). **And it reaches the apps**: `ui.load_font('/res/x.ttf')`
  recognises it by the first four bytes, and what changes with respect to the bit faces is twofold: **the face's block
  is the whole file** (counted in the app's budget, up to 128 KB, and the 3 072 B of the glyph block are not spent) and
  **`scale` means the body's size in eighths of a pixel** (`kOutlineBody` = 8), that is,
  `text(x, y, s, 3)` is a line of 24 pixels of body. `font:text_width` adds the steps of each glyph instead
  of multiplying a cell, `font:size()` says `0, 8, 0` (the width is each glyph's and the number of glyphs is
  the file's). The outline reader reads the same as the bit ones: a `.ttf` with the same six letters
  as the test face gives the same strokes at two, four and six sizes. The real faces are on the disk
  (`/fonts`): DejaVu Sans, Serif and Sans Mono, cut down to printable ASCII with
  `pyftsubset --unicodes=U+0020-007E` (8 084 to 10 896 B each), with the licence next to them
  (`/fonts/LICENCE.txt`). There are three because **three is what the system keeps at once**, and the fourth —the
  bold one— enters when the app gives one of the others back: `release()` is what makes room.
- **When the system changes the view's size** —a screen rotation, one day, or the keyboard band that
  comes in and goes out (0.84.0)— the app receives `on_resize(width, height)`. The system does not know what goes there: the work of drawing
  again is the app's, and `cv:resize(w, h)` is what a `panel` needs to take the new size. An app without
  `on_resize` is a legal app; it simply never draws the new view.
- **And with the band on top the app is paused** (1.1.37, the owner: *"When the keyboard or a system drop-down panel
  are working, the app is PAUSED"*, and on doing it: *"hard pause, only the text box is updated"*): the kernel **does not
  run the app's coroutine** while the keyboard is on the screen, just like it does with the system card, that is, a
  page that animates stops spending the board under a person who is typing. **What keeps happening** is what is the
  kernel's and not the page's: the keys write to the box and the box **repaints itself**, the cursor's block blinks,
  `on_change` and the other hooks of the widgets are called with the coroutine suspended (that is, an app can still close
  the band from `on_change` with `kb:hide()`), and `on_resize` arrives when the band comes in or out. **What does not happen** is a
  free turn of the app: a loop that waits stays where it is until the band goes away, and the way out that does not need the
  page is the finger outside the band, which closes it (docs/30, docs/90).
- **When the system gives a view back** (0.163.0), the app receives `on_back(depth)` with **the views it has
  left**: the pinch from big to small that comes from the very top is the system's, and what it does is go down one of
  the ones the app noted with `app.view_push()` and call this hook so that the page below comes back to the
  screen. `depth = 0` means that the pinch has been the last page that was left, and **the hook must not
  go down anything again**: the number has already been taken down by the system. An `on_back` that calls `app.view_pop()` leaves
  the counter one view below what is on the screen (docs/30).
```lua
local view = ui.caps()
ui.clear(15)                              -- the page; the system has already left it white at the start
ui.rect(0, 200, view.width, 40, 0, 'du')  -- a notice that moves often, and fast: the quality is the app's
ui.present()                              -- the one that carries none, the one that asks for the page's ink
while not ui.idle() do sys.delay(100):await() end

function on_resize(width, height)
  -- the view is another one: draw what there was on it again
end
```

- **Text and faces.** `ui.text` and `cv:text` draw with **the canvas's face** and, if it has none,
  with the system's font (5 × 7, **the two letter boxes, 455 bytes of table** in `lib/kernel/font.cpp`).
  Until 0.82.2 this face had only capitals and folded the lower case to its capital; since 0.83.0
  it carries both alphabets (the codes `' '` to `'z'`), and that is why a letter written in lower case looks
  lower case in the box, in the label and in the editor. An app can load others with `ui.load_font` from
  `/res/fonts`, which are text files (see the section on faces, below).
- An app that draws on its view and waits for the screen to finish has the whole pattern here: `ui.clear`,
  `cv:text`, `cv:present` and `ui.wait`.
### Faces: a typeface that is a text file

**A face is a table of glyphs and a way of reading them**, and the system's font is a face like any
other. An app loads another face from a file with `ui.load_font` —from its own `res/` or from `/fonts`, the
disk's faces folder— and what is inside is **plain text** in the case of a `.lfont`: one glyph per block and `#`
for ink. The format, the reasons why a file is refused and how the memory is paid for are in
[`85 · Emulator`](85-emulator.md), which is where the work tools live; what this table fixes is the call
and the contract.

- **The disk's faces are a single copy for everybody** (3/11, 0.68.0). A real face makes ten to twenty
  kilobytes, and until today an app that wanted one put it in `apps/<id>/res/`: the same DejaVu travelled
  inside two apps and the disk paid for it twice. `/fonts` is the disk's `res/fonts/` seen from
  the root (docs/70), and an app **reads it and does not write there**, like `/apps`.
- **And since 0.174.1 `/fonts` is a door of three places and not an alias** (the owner: *"/fonts has to be like /apps
  it has to join /littlefs/fonts and /sd/fonts. In the case of what the app sees it also adds its own /apps/<id>/fonts"*):
  the disk —`res/fonts/`, which is where `ui::boot` looks for the system face—, the card —`fonts/`, and the folder
  is created if it is not there— and, **when it is an app that reads, its `apps/<id>/fonts/`**. The order is the app's,
  the disk's and the card's, and a name that two places have is presented twice with the asterisk of
  `/apps` on the card's copy (`*dejavusans.ttf`), that is, **every name is a path that can be read**.
  An app that carries its own copy of a face **sees it itself and the rest of the board does not**, and the disk's listing
  from the prompt does not include it: the folder belongs to the running app (docs/70).
  What there is today: `dejavusans.ttf` (9 948 B), `dejavusans-bold.ttf` (**9 416 B**), `dejavusansmono.ttf`
  (8 084 B), `dejavuserif.ttf` (10 896 B), `dejavusans-latin1.ttf` (21 360 B), `dejavuserif-latin1.ttf`
  (23 856 B) and **`dejavusans-bold-latin1.ttf`** (20 312 B, 0.189.170) —the first four cut down to printable
  ASCII with `pyftsubset`, and the three `-latin1` ones with `tools/ttf_latin1.py`, the serif and sans ones with
  `--set latin1` (for books and for a number that carries the degree sign) and the system one with `--set signs`
  (below)—, **one of each bit format that the kernel reads** —`sample-8x8.bdf` (862 B),
  `sample-8x8.pcf` (968 B) and `dejavusansmono-6x12.lfont` (9 017 B, made with `tools/ttf_to_lfont.py` at a body of
  ten pixels)—, and DejaVu's licence next to them, `/fonts/LICENCE.txt`. The reader and the editor use them
  and keep no copy, and **the three bit ones are there because the board shows the four readers
  on a single page**: it is what the `fonts` app does (docs/40, docs/90).

  **And the shelf is of faces and nothing else** (0.189.32, the owner: *"Take out the files that are not recognised fonts from the list"*):
  `/fonts` is a folder where a person leaves a licence, a readme or a face of a format that this kernel does not read,
  and the row of that file was a grey row that could not be pressed and took the place of a face. Now **it is not listed**: the
  rows are the faces, the subtitle counts the ones that have been left out and **the reason is written to the console, one line per
  file** (`fonts: LICENCE.txt none 8 147 not a face`), which is where the question "my font does not show up" is answered (docs/30,
  docs/70). **And all the text on the page is bigger** (the owner: *"Make all the text bigger, especially the title"*): the title
  of a row —the sample of the face— at six steps (66 px) and the three sentences below at three (33 px), and on the detail page
  the name at `kSpecHead` and the sentences at `kSpecNote`, two steps above what they had (docs/30, docs/92).

  **And a face's page says what it is and goes back to the shelf through a door with the system's mark**
  (0.189.31): the name at `kSpecHead` and the sentences at `kSpecNote` —bigger than the rest of the page—, the rows of
  the sample at the usual four sizes, **a `ui.textbox_multiline` without borders and read-only between the details and
  the door**, full of five passages of *The Time Machine* (H. G. Wells, 1895, public domain) —one paragraph per line and
  with `wrap`, that is, the size of the page and not of the file decides where each line ends, and the finger moves it when it does
  not fit—, and the back button **at the very bottom, with `icon = 'back'` on the left and the word on the right**
  (`icon_side = 'left'`), which is the drawing of `res/icons/back.png` and not one of this app. The frame of the passages takes
  with a **`weight`** what the details and the button leave, that is, the page of a face with four lines and the one of a face with
  nine make the same drawing (docs/90).

  **AND THREE MORE THINGS, SO THAT THE PAGE CAN BE LOOKED AT** (0.189.33, the owner: *"The "back" button of the detail view is very
  ugly, the icon is horrible, find a better one. Make the button smaller and discreet, so it does not take the whole width, aligned
  to the left. Check the TextBox Multiline, it does not look like the typeface above, make the typeface bigger.
  Add a progressbar in the middle of the screen while the splash is there. You only have to show this bar when the app
  starts (before drawing anything)"*):
  - **the door is small and goes on the left**: `kDoorW` by `kDoorH` (200 × 72) and the word `Back`. A button the width of the
    column was a door as wide as the page, and the mark —a square the height of the button— was a 64 px image
    enlarged to 108, which on this screen is a blob of steps. Inside a **row** of horizontal flow the child keeps
    the width it was made with (a vertical panel stretches them all to the width of the column), and the row, which is of
    the width of the column, leaves it on the left (docs/30, docs/90);
  - **the back mark is a solid chevron and not an arrow of strokes** (`tools/iconart.py`, Font Awesome's `angle-left`
    glyph instead of `arrow-left`): a thin diagonal is the first thing that this panel turns into a staircase, and the chevron is
    read at forty pixels and at one hundred and sixty (docs/45, docs/92);
  - **the passages are drawn with the copy's face** (`cv:font`, the same field as a `ui.label`) and at `kSpecNote`
    instead of `kBody`: a page of a face where the prose below is another face is a page that lies, and the body goes up
    one step. The rows of the frame are broken with the measure of that face and not with the system's (docs/30, docs/90);
  - **and a progress bar in the middle of the screen while the boot lasts**: the page has to ask the kernel for **each
    file of the door** before drawing any row —each one is a face opened and given back, what this app does most
    slowly— and while it lasts there is the app's card on the screen, which the kernel painted before the script existed. The bar
    fits **without erasing it**: the app's page is white and has drawn nothing, that is, the widget damages its
    box and `ui.present()` paints that box and nothing more (a named mode is the whole page, and the whole page is the
    card that goes away). It is done **once**, before `build_shelf`, and it is let go before the shelf: a page that
    is built again does not show it again, and the bar walks **eight times at most** because a bar that costs
    what it informs is a page that has been made slower to say it was working (docs/30, docs/50).

  **AND THREE THINGS THAT WERE ASKED ABOUT THE PAGE** (0.189.35):
  - **the row of accents says what it is** (the owner: *"Where it says "l'hora i el rellotge" of the Fonts app, in the font's detail view,
    what does it mean? is it a kind of placeholder?"*): it was no clock and no filler —it was a Catalan sentence
    chosen because it carries accents **inside words** (`l'hora`, `rellotge`), on a page that is in English and that therefore
    could not say so—. Now the row is **the accented codes of the Latin-1 set and a sentence that says what they are** (`À É Í Ó Ú à è ì
    ò ù Ç ç · the accented letters of a page`), written with `string.char` like the rest of the row and measured with the face
    (`fit_face`) like the four above, and the note below keeps saying the half that is missing (`the codes a face has not
    are blank`) (docs/30);
  - **the block of a sample that does not fit is asked for from a row that is not seen** (the owner: *"have you put a limit on the number of
    sessions? And the size? is that limited too?"*): the short answer was that the number was the kernel's table's —eight
    blocks— and the size this app's (16 512 B); the one that arrived with **0.189.36** is that **the table is no longer there** and the
    number is whatever the memory gives (docs/75). What the app can choose is which block stays, and it chooses it: when `sys.session`
    says no, **it gives the block of a row that is not on the page back** with `sys.session_destroy` and **asks again
    once** (`fonts: the block of <name> is given back for this page`) —a page that frees sixteen kilobytes from a row
    that is not seen is a request that does fit—. The drawing is on the row's canvas and not in the block, that is, what is
    lost is only that the next start draws it again (docs/75);
  - **and the sideways swipe is the door back, in whichever direction** (the owner: *"On the detail view register the swipe to
    the left to do "back""* and, at 0.189.37, *"how do I do it to the right?"*): the system has no gesture named
    `swipe` —a finger that slides is a `drag` with a `dx` and a `dy` (docs/30)— and what comes back is the `drag` that has walked
    sideways **`kBackSlop` (64) pixels or more**, to the left or to the right, with more sideways travel than up and down (the sign
    only stays in the log: `fonts: back by the swipe, 240 px` is a finger to the right). It takes the same path as the button
    (`go_back`: the view goes away and the circle stays on the row that had been opened), and outside a copy the shelf's `drag`
    is thrown away as before, because there is nowhere to go back to there. A `drag` that goes mostly up or down is still
    the frame of the passages sliding.

  **AND THE DOOR BACK IS NO LONGER THERE** (0.3.17, the owner: *"Take out the UI "back" button of the Fonts detail view"*): the button of
  `icon = 'back'` and what used it (`door_row`, `kDoorW`, `kDoorH`) have been taken out and **the frame of the passages goes down
  to the last row of the screen**, which is what the page meant since 0.189.33. The three ways out are the
  ones of any other page of this house: the system card's arrow, a finger that walks sideways more than
  `kBackSlop` pixels and the pinch. Nothing of the path has moved: `go_back` is what the swipe and the card's `on_back` do,
  and the swipe's log keeps saying the path (`fonts: back by the swipe, 240 px`).

  **AND THE START'S BAR GROWS OVER THE SPLASH AND THE PAGE ARRIVES WHOLE AT THE END** (0.189.38, the owner: *"the intention is
  to show a progress bar over the Fonts splash: Make it so that on starting the app it does not refresh its view (not communicating
  damage to the panel?) on the eink screen, that way the splash stays with the progress bar that grows while the app loads
  completely … Once it is done, we hide the progress bar and refresh the whole view"*): the manifest's `res/splash.png`
  is drawn on the screen before the script exists and the system **owes the whole page** —this debt is what takes
  the image away—, that is, the `ui.present()` of the bar paid the debt and painted the app's white page **on the first
  step**. Now the bar and its eight passes do `ui.present_over()`: the screen receives **only the bar's box**, on top of
  the image, and the debt is kept for the `ui.present()` that `build_shelf` already does once the bar has been let go, which is the
  app's whole and clean page (docs/30, docs/50).

  **AND THE BAR IS A LINE AND NOTHING MORE** (0.189.40 and 0.189.41, the owner: *"Make the bar thinner, put it lower down, below
  the "loading" and below that, I want you to put a label with the name of the typeface that is being loaded"* and, when he saw it,
  *"Lower the progressbar a bit more and make it thinner (less tall) the text looks horrible. Take it out. With the bar it will be
  enough"*): the `res/splash.png` measured on the screen has the title's emoji down to row **433**, the line at **501**,
  "Fonts" at **529..560**, "loading..." at **594..609** and the "lunokOS" mark from **669**. The bar was the thickness of the letter's
  body and was **in the middle of the page, over the word "Fonts"**; now it is **320 × 9** at row **636**, inside the
  sixty free pixels between the sentence and the mark, and **there is no name below it**: the `ui.label` of the family being
  read was taken out because a line of text under a line of ink is not something one wants to look at. **Nine pixels is the
  minimum**: the frame of a bar of this system makes one pixel and is only drawn above eight, that is, eight or fewer is
  a track without a border and, on paper, a blob. **The place goes in rows of the screen and not of the view** —the view starts
  forty-eight rows further down— and the family's name is not lost: it comes out **in the log**, `fonts: loading <family>`, one
  line per pass of the bar (eight and not seventeen) (docs/30, docs/50, docs/85).

  **AND A LIBRARY OF EIGHT MORE FACES, ALL UNDER THE OFL** (11/11, 0.178.4): `literata-latin1.ttf`
  (31 120 B), `merriweather-latin1.ttf` (28 728 B), `atkinsonhyperlegible-latin1.ttf` (22 328 B),
  `opendyslexic-latin1.ttf` (20 660 B), `bitter-latin1.ttf` (26 000 B), `sourceserif-latin1.ttf`
  (33 600 B), `inter-latin1.ttf` (24 056 B) and `ibmplexsans-latin1.ttf` (22 444 B) — two book serifs,
  two screen ones, one for easy reading and one designed for dyslexia—, **208 936 B the eight** and
  their licences at `/fonts/OFL.txt` (8 147 B, which are 217 083 with the faces). Every file is a **subset** of the original family: the
  system reads a face from a file of at most 128 KB (`kFontFileBytes`, below) and the originals
  go from 328 KB to 4.6 MB, that is, all eight are **Modified Versions** of the OFL and they say so in the
  licence file: cut down to the code set of the `-latin1` faces (`--set latin1`), the variable
  families fixed to the Regular instance (weight 400), and **3 of the 8 renamed inside the file** because
  their copyright line reserves the name —Merriweather is `Lunok Serif`, IBM Plex Sans is `Lunok Sans`
  and OpenDyslexic is `Lunok Readable`—, which is what section 3 of the licence asks for. The name of the
  file does say the family, which is what a person looks for in the `/fonts` listing.
  **OpenDyslexic is, moreover, a conversion**: it is only published in CFF and this kernel refuses CFF by name
  (`a font of CFF outlines is not read`, `lib/ttf`), that is, its outlines have been passed to TrueType
  before cutting them down (docs/85).

- **The system's face also carries the signs of a key** (8/11, 0.158.0). `dejavusans-bold.ttf` was
  printable ASCII and nothing more, and a sign like `÷`, `×` or `±` **was not there**: the byte was written, the line
  advanced and the screen was left empty. The face is now made with `python3 tools/ttf_latin1.py --ttf
  <DejaVuSans-Bold.ttf> --out data/res/fonts/dejavusans-bold.ttf --set signs`, and this set is ASCII plus
  nine codes: the `±` (`U+00B1`), the `×` (`U+00D7`), the `÷` (`U+00F7`), the four arrows (`U+2190` to
  `U+2193`) and the backspace (`U+232B`). They are **104 glyphs**, **9 416 B** instead of 8 548 (868 B more of disk and
  of RAM while the system's face is loaded), and the biggest glyph of 78 points and 5 contours, inside what
  the reader accepts (docs/75). They are exactly the signs that the paper project picked up in its bitmap
  faces (`tools/fontgen.py`, 216 codes with the arrows), and the reason is the usual one: the calculator
  writes the key's sign and not the name of the operation (docs/92 §34). The test that measures it is the calculator's
  case in `test_apps`, which reads the width of the four signs and a width of zero is a red test. What does not fit is still a hole: the
  system's face does **not** carry the letters with accents, and an app that wants them loads
  `/fonts/dejavusans-latin1.ttf` with `ui.load_font`.

- **And the same happens with a thermometer's degree sign** (0.189.170, `Meteo`): `°` is code **176** of Latin-1, the system's
  face does not carry it and the number ended in a hole. `dejavusans-bold-latin1.ttf` is the **same family and the same
  weight** with the Latin-1 set inside (201 codes, 20 312 B, `tools/ttf_latin1.py --set latin1` over `DejaVuSans-Bold.ttf`), and the
  page asks for it for itself with `ui.font(ui.load_font('/fonts/dejavusans-bold-latin1.ttf'))`. **The widgets keep
  the system's face** —a label or a button draw nothing but ASCII in this system— and the page's face is the one used by the
  text that the app draws by hand (`ui.text`), which is where the degree sign comes out. A face that is not there is no
  error: `ui.load_font` returns `nil` and the page works with the usual hole (docs/30, docs/45).

- **A face that has to live with the others is put on the system's line** (11/11, 0.178.4):
  `tools/ttf_latin1.py` has `--fit-line`, which scales the face's ink to the line the kernel gives it and
  puts the baseline where the ink says. One step of `scale` is a body of **nine** pixels (`kOutlineBody`) and
  a line of **eleven** (`kOutlineLine`), and the baseline is calculated with the file's `ascent`: a
  family with the ink of 1.86 em —OpenDyslexic— escapes the box of the label it is drawn in and the
  lines of a page step on each other. The DejaVu faces do not need it (their ink is 1.207 em, which is
  the line); the eight of the library do, and with the option they all stay with **1.212 em** of ink inside the 11
  pixels of the line, which is checked with `--check` on every file.

- **An outline face carries the codes the file carries, and the byte is the code** (7/11, 0.127.0). Until
  0.127.0 the drawing of a text skipped any byte above `0x7F` before asking the
  face anything —two lines, one for the width and one for the drawing—, and that meant that an `é` could not be
  written even with a file that had it inside. Today the one that decides is the face: if the file carries the
  code, the letter advances and is drawn; if not, it is a hole and the line advances anyway. The text of this system,
  then, **is one byte per character** —Latin-1 when the face is—, and converting UTF-8 to this byte is
  the job of whoever reads the text and not of whoever draws it.
- **The book's face, and the glyphs made of pieces** (7/11, 0.127.0). `dejavuserif-latin1.ttf` comes from
  `python3 tools/ttf_latin1.py --ttf <DejaVuSerif.ttf> --out data/res/fonts/dejavuserif-latin1.ttf`: 232
  glyphs —ASCII, the letters from `U+00A0` to `U+00FF`, the long dashes, the quotes, the ellipsis
  and the bullet—, **23 856 B**, and the biggest glyph of 85 points and 5 contours (the reader wants 256 and 64,
  docs/75). The `e` with an accent is what needs explaining: DejaVu writes it as **a glyph made of pieces**
  (the `e` and the accent, each with its own drawing and an offset) and `lib/ttf` refuses that by name, that is,
  the file just cut down gave the right width and **no ink**. The tool walks the pieces with
  `DecomposingRecordingPen` and what comes out is the drawing; with the **55** composites flattened, the `é` is
  drawn. The test that measures it is the case `test_a_latin1_face_draws_the_accented_letters` of `test_font`.

- **A face can be partial**: a code that is not there is drawn as a hole and the line advances anyway, that is,
  a face of ten digits is a legal face and the text around it is not displaced.
- **The bytes from `0x80` to `0x9F` are the Windows-1252 characters** (0.156.0): this range has no
  image in Latin-1 and it is where 1252 puts the quotes, the long dashes, the ellipsis and the bullet, which is
  the convention with which a book page writes. The tokeniser (`lib/epub`) already converted `&#150;` into a single
  byte `0x96`, and `lib/ttf` answered "there is no such glyph" and the dash **disappeared**; now the byte is translated to the
  character it means before looking for it in the file (`ttf::glyph_of`), that is, a book in CP1252 and a
  numeric entity draw the same. What the face does not carry is still a hole.
- **The five codes that 1252 leaves empty are the arrows and the backspace** (8/11, 0.158.0). The range
  `0x80`–`0x9F` has a hole at `0x81`, `0x8D`, `0x8F`, `0x90` and `0x9D`, and there can never be any character
  of a file there; the system gives them to the signs that a text **cannot be written any other way**, because a
  text is one byte per character and the Unicode arrow (`U+2190`) does not fit: `0x81` is `←`, `0x8D` is `→`,
  `0x8F` is `↑`, `0x90` is `↓` and `0x9D` is `⌫`. **The paper project did not need this** because its text
  was UTF-8 and its faces were indexed by code point (`OLD/PaperOS/src/gfx/text.cpp` decodes the
  string before looking for the glyph); here the byte is the code and nothing more, and these five are the only place where an arrow
  can live (the table is in `lib/ttf/src/ttf.cpp`, docs/92 §34).
- **And the codes below space are the place of the marks** (9/11, 0.173.0). A byte from `0x01` to `0x1F`
  is not any drawing —until 0.172.2 the width and the drawing of an outline face skipped it—, but neither
  is it anything that a real text can mean, and when the text is one byte per character it is the only chamber that
  no page and no book will ever use. **An outline face that carries a figure in one of these
  codes draws it**; the one that does not carry it answers a hole, exactly as before, and that is why no existing text
  changes either its size or its ink. The five marks of the attendance clock —the play, the pause, the stop, the eye
  that opens the week and the arrow back— are codes `1` to `5` of `apps/timeclock/res/keys.ttf`, which
  `tools/make_keys.py` makes with the glyphs of `FontAwesome.otf` (the same ones the paper project's `keys.pof` came from),
  and they are drawn by **the button's title** with `button:font(face)` —the face that the button uses to
  measure and to draw its `title`—, which is what that project's key does with its `set_text()`
  (docs/45).
- **Whoever turns the face into pixels is the kernel, and nobody else.** The whole chain is
  `cv:text`/`ui.text` → `luabind` (`text_at`) → `ui::canvas_text` (`lib/kernel/src/ui.cpp`) → `draw_text` →
  `font::runs(face_of(canvas.face), …)`, which walks the glyphs and leaves each run as a rectangle in the canvas's
  buffer. **A typeface's bitmap never leaves the kernel**: what arrives in Lua is a handle number
  (`ui.load_font`), three numbers that describe the face (`font:size`) and a width (`font:text_width`). An
  app processes no font, and if it tried it would have nothing to do it with: the `font` object has no field of glyphs and
  no call that returns them.
- **And the ink of a line of a book is also the kernel's** (7/11, 0.129.0): `font::Ink` carries the **bold**
  (the same rectangle one pixel further right, which is what a single weight face does), the **italic** (a
  slant row by row, a fifth of the glyph's height) and the **shift** of `sup`/`sub` (a third of a line up,
  a fifth down, without making the line grow). `ui::canvas_text_styled` is the call that does it on a
  canvas, and **it has no door in Lua**: the one that needs it is the book reader, which is the system's, and an app
  must not be able to ask for a bold that the face it has loaded does not have (docs/46, A4 and D5).
- **The memory is the app's**: the block of glyphs (`96 × 16 × 2 = 3 072` bytes) counts towards the budget
  (docs/75) and it goes back when the app calls `font:release()` or when the app ends; a canvas that was using it
  goes back to the system font instead of reading a block that is no longer there.
- **To look at it**: the reader loads a face from the disk and draws it next to the system's, and says on the
  console the numbers of each face (size, line width and block bytes).
### `ui.canvas`: an app's canvas, which is a widget

**A canvas is a buffer with a place inside the container that holds it.** The app's view is the root canvas (the one
`ui.clear`, `ui.rect` and `ui.pixel` use), and `ui.canvas(w, h)` makes another one **inside the view**.
Canvases are kept in a **tree**: when the app calls `ui.present`, each canvas is composed at its place inside
its parent, and the parent inside its own, until the view is a single image on the screen. The order is the
order of appearance: **a canvas made later stays in front of** the one that was already there.

| Method | Returns | Notes |
|---|---|---|
| `cv:rect(x, y, w, h, [level], [mode])` | `true` or `nil, error` | Like `ui.rect`, but on its own canvas |
| `cv:pixel(x, y, [level], [mode])` | `true` or `nil, error` | One pixel |
| `cv:invert(x, y, w, h, [mode])` | `true` or `nil, error` | Like `ui.invert`, but on its own canvas (0.178.0): it is what the launcher uses so that the icon turns with the cell where the dial is |
| `cv:fill(x, y, level, [mode])` | `true` or `nil, error` | **The bucket** (0.192.47): the region of the tone that is at `x, y` becomes `level`, and the tone that is read is **the canvas's ink** and not the one the app believes it has drawn —a thick stroke leaves slits, and a bucket that read a model of the drawing would leave them white—. It is a kernel primitive (`canvas_flood`) and not a Lua loop: the page of a drawing is hundreds of kilobytes of four bits and the interpreter would pay for them in turns. The span stack comes from the extra memory and whatever does not fit leaves the region half painted and that is it (docs/30, docs/50) |
| `cv:capture(session, [offset[, bits]])` | integer or `nil, error` | **The canvas's pixels in session memory** (0.179.0): four bits per pixel and the width of the canvas, that is, what `cv:blit` paints back; it returns how many bytes have been written and `E_NOMEM` if the block is smaller than the canvas. It is how an app saves an image it has already decoded (docs/75). **With `bits = 1`** (1.1.93) it packs one bit per pixel, paper as 1 and ink as 0, most significant bit first, with a stride of `ceil(width / 8)` bytes: it is for a canvas whose pixels are only 0 and 15 and makes the block four times smaller. The pixels go straight from the canvas to the block, without a temporary copy. **And the block does not know what width it has**: whoever makes it stores it, and the width given to `cv:blit` must be **exactly the one of the canvas that was captured**. A canvas has a whole number of bytes per row and `ui.canvas` **trims an odd width** (315 asked for are 314), that is, an app that stores the 315 it asked for writes the rows with 157 bytes and reads them back with 158: the image comes out **skewed two pixels per row**, and the page looks like diagonal lines and not a copy (found in the `fonts` app, 15/11). The width of a sample is asked for even (`w + w % 2` when it still fits in the box) and the head of the block and the `blit` say the same number |
| `cv:blit(session, offset, x, y, w, h, [mode[, source_stride, source_x, source_y[, bits]]])` | `true` or `nil, error` | **A block of pixels on the canvas** (0.179.0): a copy and not a decode —neither file nor scale—, which is what makes the launcher paint the icon of a cell without reading anything from the disc. It is the same primitive that a book page uses for its plates (docs/46). **The optional source rectangle** (1.1.93) takes `source_stride` bytes per row, starts at `source_x` (a pixel on a byte of the picture: even for four bits, a multiple of 8 for one) and `source_y` rows, and cuts just that box: a linear block is read where it lies, and a banked block is read row by row into a small piece. **`bits = 1`** (1.1.93) reads a one-bit block packed as `cv:capture(..., 1)` writes it |
| `cv:export(path[, code])` | integer or `nil, error` | **The canvas, written as the image of a file** (0.192.51, the owner: *"If exporting the image to png is too heavy for the lua app, let the system do it (you pass it the canvas and it saves)"*): the app gives the **path** and the system writes an **eight-bit grey PNG** with its pixels into it; it returns how many bytes the file has, or `nil, ENOENT` if the path cannot be resolved and `nil, EIO` if the write fails. **The path is an app's and it goes through the door of the filesystem** (26/12/2026): its ground and nothing else, `/littlefs/…` or `/sd/…` is refused with `E_INVAL` (docs/70). **The app does not pass a single byte**: the pixels are already inside the kernel and what travels is the canvas slot, that is, this does not have the cost of a `cv:capture` followed by a `files.write` —and it is what makes the Paint `Export` stop hanging the turn, because before it was five hundred and forty rows read from Lua and written back. The `code` is the licence of the file, as in `files.write` (by default `EACCES`). The PNG is **eight-bit grey** and not one bit: Paint's paper is antialiased and a bit keeps only the border; zlib goes **stored**, which is as valid as any other and bigger, because this project knows how to decompress and not to compress (`png_bytes`, `lib/img`). What is saved is **the whole canvas, raw**, without the scale or the crop that `ui.image` does when reading it: the export is the drawing and not its view |
| `cv:clear([level], [mode])` | `true` or `nil, error` | The whole canvas |
| `cv:place(x, y)` | `true` or `nil, error` | Where it sits inside the parent, in parent pixels |
| `cv:resize(w, h)` | `true` or `nil, error` | **Another size** for a widget that has no pixels of its own (a panel, a label, a text box): the size of the group; what needs it is an `on_resize` that places the page again (0.84.0). A canvas **with a buffer** refuses it: its pixels are a block asked for with a size, and another size is another canvas |
| `cv:rect`, `cv:frame`, `cv:line`, `cv:circle`, `cv:disc`, `cv:text` | `true` or `nil, error` | The same primitives as the view, drawn on the widget's own canvas |
| `cv:image(x, y, path[, w[, h[, mode[, mask[, silhouette[, silhouette level]]]]]])` | `true` or `nil, error` | **An image from a file, inside this canvas** (0.153.0), with the same `mask` as `ui.image` (0.169.0) and the same optional **entity silhouette** (1.1.98, the ninth and tenth arguments, 0 to 5 pixels and a level of 0 to 15): it is what the launcher uses to put an app's icon inside the cell of the grid, and it is `ui.image` with the widget's own canvas as destination and not the page. The path is what an app can read (docs/70), and `/apps/<id>/res/icon.png` is one: a manifest is public |
| `cv:add(fill)` | `true` or `nil, error` | The child becomes **inside** this canvas, and it is the last one (the front layer). A canvas has **a single parent** |
| `cv:draw()` | `true` if it has drawn, `false` if there was nothing | **It draws itself and then asks the children**, in the order in which they were added. **If it has no change, it does nothing** |
| `cv:invalidate([x, y, w, h])` | `true` or `nil, error` | "Something I show has changed". With a box, **this** is what has to be painted; without, the whole canvas |
| `ui.root()` | **the view object** | The same one every time: the view is also a widget, with its `add`, `draw` and children |
| `cv:parent()` | the parent, or `nil` | The canvas that holds it; `nil` means it is the view |
| `cv.on_draw` | the field the app sets | `function(self)` that paints its own canvas; optional. **On the view** (`ui.root()`) it is what makes the system ask it for the hole a card leaves instead of filling it with paper (0.173.3): the drawing is called **clipped to that frame**, that is, it has to paint what is its own and it must not do anything else when a modal goes away (docs/30, docs/90) |
| `cv.children` | table | The children, in the order in which they were added (`cv:add` keeps it) |
| `cv:caps()` | `{width, height, x, y}` | Its size and its place |
| `cv:damage()` | number | How many of its regions are waiting to be composed |
| `cv:release()` | `true` | **Asks** for the widget to disappear: the object is dead right away, and the buffer is cleared and goes **back at the end of the next `present`**, when the page has already been covered |

- **A widget is a canvas with children, and drawing it is asking them.** `cv:draw()` calls its
  `on_draw(self)` and **then each child with its `draw()`**, in the order in which they were added: a widget's
  view is composed by calling the children, and what was added later stays in front. A widget
  without `on_draw` is a widget that only passes the turn. The order of the children is the order of the layers, and the
  system composes in the same order when the app calls `ui.present`.
- **Whoever redraws only paints what it owes.** While an `on_draw` runs, **all the primitives of that
  canvas are clipped to the change box**: an app can ask for the whole canvas and the system lets it
  paint only the span. And with the quality each primitive asks for, which is the one that travels to the screen.
  A widget that paints a clock digit that has changed pays the box of the digit, not the page.
- **The signal does not always go up.** A widget that has changed its content **does not make the parent
  repaint**: its layer is composed on top of the parent's buffer at `present`. What makes the parent repaint is what leaves a
  hole: **moving** a widget (the parent repaints exactly the rectangle the child occupied) and **removing it**
  (the parent repaints the place where it was).
- **A widget that goes away is cleaned before being released.** `cv:release()` **does not release anything**: it marks the
  widget (and its children), tells the first widget that paints **a single rectangle —the one of the widget that is leaving**,
  not one per child, because the children's are all inside its own— and at the end of the next `present` —when
  that area has already been covered— **it erases the buffer** (leaves it white) and gives the place back. That way no
  ghost remains either on the paper or in the buffer that will receive another canvas. **The destructor is not within
  Lua's reach**: what the app calls is the request, and the release is done by the system when the page is clean.
- **An object that points to a widget that is no longer there is not a dangling pointer.** The Lua object stores
  **the slot and the generation**, and every call checks both: if the widget has gone, the call answers
  `nil, E_INVAL` ("this canvas is no longer on the screen"), `tostring` says `canvas (gone)`, and the collector
  does not free anything twice. A new canvas can occupy that slot, but **nothing can be written through
  the old object**, because the generation of the slot has moved on.
- **A widget with nothing new is not drawn.** Every canvas knows whether it has anything to redo: it is born with the
  signal set, it loses it when it has been drawn, and it has it again when it **moves**, when it changes parent, when
  a new `on_draw` is assigned to it or when the app calls `cv:invalidate()`. The signal **goes up to the parents**,
  because a child that has moved leaves its pixels inside the parent's buffer and it is the parent that has to
  cover them. `ui.present()` draws what has changed and that is it: **`on_draw` is not called if there is nothing to
  do**, and the second `present` after any change does not paint a single region.
- **A single parent.** `cv:add(fill)` takes the child out of the canvas where it was and puts it at the end of this one; its
  `place(x, y)` now counts in the pixels of the new parent. A canvas cannot go inside itself
  nor inside one of its children, and the app's view is nobody's child.
- **The primitives are the same on the view and on a canvas**, and each one leaves **a single damage
  region** —the box it occupies— and not one per pixel: a diagonal line must not look like two hundred drawings,
  or the list of eight fills up and the whole canvas is painted in one go (docs/50). A horizontal or vertical straight
  line is painted as a rectangle and is exact; the rest is Bresenham. The circle and the disc
  are the midpoint algorithm, without floating point.
- **Colour is the level**, from 0 (black) to 15 (white), because that is what the screen has: there is no real
  colour on this panel and none is invented (docs/50).
- **A canvas has a border.** What is drawn outside its size **is not painted** —neither on the canvas nor on the parent,
  nor on the page— and a rectangle bigger than the canvas is clipped at the border. It is the same that a
  text does with the box it cannot fit into (`docs/50`).
- **An image drawn at its own size is copied by rows** (1.0.10): `cv:image(x, y, path, 256, 256)` of a
  256×256 image does not walk the pixels one by one —the span of a map is already what the screen takes and the loop cost twenty-five milliseconds—; the
  whole row goes in one go when the drawing falls on an even pixel, and the rest of the sizes do the scaling as always (docs/75).
- **A decoded picture of the app's read-only room is kept** (1.1.94): `ui.image` and `cv:image` cache the
  decoded rows and the transparency mask of `/apps/...` pictures in a bounded LRU in the extra memory (64 entries,
  1 MB, at most 64 KB per picture, only when 192 KB stay free). `RLE2` frames keep their two-bit states instead
  of a four-bit row and a separate mask; `RLE4` frames are cached like any other four-bit picture, with their
  one-bit mask. A later draw of the same path draws from the cache
  without asking flash for the file; up to eight `TPK2` packs share a total of 512 KB of extra memory (1.25 MiB on a
  board with PSRAM), with LRU eviction and a short list of failed packs of its own (a failure never evicts a cached
  pack, is still remembered when every slot holds a pack, and a decoded picture never evicts a pack either), and
  changing the app or the allocator's relief clears the list of failures.
  The allocator's relief also gives them back before any session memory, except the pack a draw is reading.
  A pack that does not fit the first time is asked again with the relief and its failure is written to the log;
  a sprite of a pack that could not be preloaded is cached too, validated by the size and time of the pack file,
  so the fallback reads and decodes the card once per sprite and not on every paint.
  Decoded pictures under `/data` or `/sd` are not cached, except the sprites of a `TPK2` pack (`path#sprite`):
  a sprite of a pack already in extra memory asks neither a `stat` nor a read of the card, and its decoded crop
  stays while the slot that loaded the pack lives (a slot released, evicted or reloaded drops its crops)
  (docs/75).
- **And an image can start outside the canvas** (1.0.10): `cv:image(-118, -47, path, 256, 256)` paints the span that falls inside and
  leaves the rest at the border, like any other primitive. Before, the Lua bridge refused a negative `x` or `y` with `E_INVAL` and
  the image **was not painted whole**, that is, a mosaic of equal spans on the map lost the whole top row and the whole
  left column (the `map` app, docs/40). The ceiling of 4096 pixels per side is still there.
- **What costs is what has changed.** A canvas remembers what it has painted since the last composition, and the
  parent only copies that: a canvas that has painted nothing **costs nothing**, and a text on top of an image does not
  need any transparency and no mask (docs/90).
- **The quality travels with the ink**: the `mode` with which a region has been painted is the one used when the
  region reaches the screen, through whatever canvases it passes.
- **A single ceiling**: the widgets that fit are **the ones the extra memory table
  allows** —thousands, and the number is said by the log at boot (docs/75)—, and the one of the views of their own **is no longer
  a number of the header** (0.174.5: they were **eight** counting the app's one, and the launcher of eleven apps was
  left four cells without an icon because the eighth image answered `nil`). A widget without a view does not
  spend a single byte of pixel; if there is no room, `ui.canvas` or `ui.control` answer `nil` with `E_NOMEM`, and
  the launcher **says why** an image has no box (`home: <id> has no picture: …`), because a grid
  of names with half a dozen icons missing and not a line about what memory answered is a
  page that hides (docs/90).
- **A widget without a view is not a hole in the tree**: its children are composed the same, with the
  offset of each layer added, and what it draws falls on the canvas that holds it (the first one that has one) and
  **is clipped to its frame**: it cannot paint outside its box. A `UILabel` needs no buffer.
- **A view made anew takes them away**: if the system makes the view again (a rotation, a `ui.resize`),
  the canvases inside die, and an object the app still has **answers `nil, E_INVAL`** instead
  of writing to the canvas that has occupied its place.
- **Moving a canvas does repaint what it leaves behind**: the parent (or the first widget that paints,
  if the parent has no buffer) receives exactly the rectangle the child occupied, and the child is composed at the new place.
- Two canvases placed and composed with a single `ui.present` is what a text editor with the sheet and the
  scrollbar on top does: each one has its buffer and the parent composes them.

### `ui.map`: the map, a system widget (1.1.30)

**A map is a widget and not a page that draws** (the owner: *"Turn the map into a UI widget, and the Map app uses it. That way the
redraw can be done in C++ faster"*): before, every frame of a finger asked for twelve spans of the card and painted the street, the
drop, the destination, the person, the scale, three boxes, the capsule and the credit from Lua —a bridge call for each thing and a
field table walked before each one— and the map answered when the finger left. The drawing is the kernel's since 1.1.30
(`kernel/mapview.cpp`), the spans are decoded **once into a cache that belongs to the whole system** and a frame of the finger is a call.

**The widget has no state of its own**: the map on the screen is what its fields say, that is, a page that moves it writes two
numbers and presents. The fields are:

| Field | What it is |
| --- | --- |
| `lat`, `lon` | the middle of the map, in degrees (with decimals: it is what `pan` and `zoom_by` return) |
| `zoom` | the level, from 3 to 18 |
| `tiles`, `look` | the folder of the spans (`/data/<id>/tiles` if not said) and the layer, which is a folder of looks of the same world (`ink`) |
| `buttons`, `scale`, `credit`, `search` | whether the widget draws the boxes of the side —the zoom, the target, the gear and the layers—, the metres bar, the licence credit and the search capsule (all true) |
| `credit_text` | **whose the drawing is** (1.1.52): the text of the credit of the layer being looked at —a humanitarian layer and a topographic one have distinct licences—. If not said, the widget puts the one of the `look` layer (docs/40) |
| `follow` | the target of the side, full when the map goes with the person |
| `results_h` | the height of the paper painted under the capsule for the list of answers of a search |
| `pin_lat`, `pin_lon` | the drop of the place a search has found, or `nil` |
| `goal_lat`, `goal_lon` | the destination, with its dotted line, or `nil` |
| `mark_lat`, `mark_lon`, `mark_course`, `mark_moves` | the person: where it is, where it walks to and whether it walks (the line of the mark) |
| `way` | the street a search has found: a list of points `{lat=, lon=}` or a list of lists, with a gap between two lists |
| `have`, `needed` | what the last drawing could paint and what was needed, for the strip below |

The methods:

| Call | What it does |
| --- | --- |
| `map:pan(dx, dy)` | the finger pushes the paper: the middle goes towards the opposite side and they return the new `lat` and `lon` (which also stay in the fields) |
| `map:zoom_by(steps)` | the zoom on what is being looked at, with the middle still; it returns the new level |
| `map:hit(x, y)` | what is under a finger: `'plus'`, `'minus'`, `'follow'`, `'lens'`, `'search'`, `'results'`, `'gear'`, `'layers'`, `'map'` (with the coordinates of the place) or `'none'` |
| `map:pump()` | **one turn of the queue of the spans, which belongs to the widget** (12/12): it enqueues what the view finds missing, crowns the look-ahead when the view is already served, downloads **one** span at most and, when there is nothing to download, brings a span of the card up to memory. It returns `{pending=, arrived=, warmed=, x=, y=, z=, said=, worked=}`, which is what the strip below says (docs/40). **`arrived` is a span the view asked for and not one of the crown**: the look-ahead ones and the ones of a view that has gone are downloaded the same and do not make the page repaint, because nothing changes on the screen. **And a span that was already on the card counts as arrived** (1.1.59): nothing has been asked of the network and the map can paint it right away, that is, a view that is looked at again fills in a second instead of staying with holes until the queue empties |
| `map:layers()` | **the layers of the server**, as `{name=, url=, gamma=, credit=}`: the name, the address (with three `%d`), the tone and the credit of each style without a key. The page makes the menu out of it (docs/40) |
| `map:missing()` | the missing spans, the closest to the middle first, as `{z=, x=, y=}`: it is what `pump()` reads, and a page must not call it |
| `map:warm()` | a span of the outer strip, in memory before the finger reaches it (one per call, and `true` when it has loaded one): `pump()` does it too |
| `map:proj(lat, lon [, zoom])`, `map:unproj(x, y [, zoom])` | the world and the map: spans of 256 pixels with the widget's zoom when none is said |
| `map:metres(lat [, zoom])` | how many metres one pixel makes, which is the number of the bar |
| `map:cache([forget])` | how many spans the system cache has (and it empties it with `true`) |

- **The map that follows the finger is not what this board does, and it is the bus** (the owner: *"the drag is an error I hadn't thought
  that the eink panel and the touch panel share the bus... put it disabled by default"*): the widget knows how to move the paper at every frame and paint it
  with the fast pass (`du`), and it is what was measured in the emulator —four passes of 267-349 ms in a drag of 1.3 s, with the strip
  below still while the finger walks, because two boxes that touch are a single one and the kernel does not dare a `du` of the whole screen—,
  but **the GT911 and the ink panel hang from the same bus**: painting while the finger walks is writing to the screen and asking the
  touch at the same time. That is, **the Map app drags with `drag` and that is it** (`kFollowTheFinger = false` in the page): the finger
  walks without anything being painted and the map moves when it leaves, with **a single clean pass**, which is what the page did before the
  widget. Another board, or another page, can ask for it by setting it to `true`.
- **The gesture is the system's but the path too**: since 1.1.30 `touch.gesture()` says **`move`** at every frame the finger walks
  —with the span of path since the last reading— and **`drag`** when the finger leaves, with the whole path of the contact. A page that moves the
  thing under the finger reads `move`; a page that only wants the slip already had `drag` and does not change. **Today no page reads it**
  (the map does not, because of the bus), and it is information the kernel gives and that costs nothing to whoever does not want it.
- **The two boxes below are the app's and the widget only draws them** (1.1.31): the **gear** at the bottom left —and
  the graphic scale goes up above it, because the number was already there— and the **layers** on the right, under the "minus". The widget says which
  of the two the finger has touched (`'gear'`, `'layers'`) and **does nothing else**: the cache view and the layers menu are the page's
  (docs/40). A board that does not want them sets `buttons = false` and that is it.
- **The layer is chosen and saved** (1.1.31): `look` is the folder of the spans, that is, changing layer is changing folder and what
  an app's menu has to list is **what is on the card** —a look that is not there has no span—; the page that chooses it
  saves it with the view so that a person finds it on coming back (docs/40, docs/45).
- **The spans touch and do not step on each other** (1.1.41, the owner: *"the map comes out with cuts, like badly aligned"*): the position of a span is
  `floor((tx - left) * 256 + 0.5)` and, since the step between two spans is exactly 256, **the fractional part does not count**: two neighbours
  always fall 256 pixels from each other and the drawing goes from one to the other without a seam. What broke it was **a slip at an
  even pixel** that came from a fast path of another primitive (`image_row`, which copies whole rows) and that **rounds towards
  zero**: `-101 % 2` is `-1` and `155 % 2` is `1`, that is, the left span moved one pixel to the right and the right one
  one to the left and two neighbours stepped on each other by two pixels —a notch at the seam and the letter of a street written twice—. This
  widget goes through `canvas_bitmap` and not through that path, and the span goes **where the arithmetic says, with the odd or even border that
  corresponds** (docs/30, docs/90). The case `test_the_tiles_of_a_map_are_joined_and_do_not_overlap` measures it with a span of ink, one of paper and
  the column where they meet.
- **The span of the border is read by its column** (1.1.42, and it is the second half of the same symptom): the left span
  of a view **starts on a negative pixel** (`px = -68` in the Passeig de Gràcia view) and the top one on a negative row, and the
  blit (`canvas_bitmap`) has to read them **by the column and the row that fall inside the canvas**. What it did was clip against the
  repaint box **without advancing the origin**: `clip_to_redraw` left it `x = 0` and `w = 101` and the blit read it as if the span
  started at its column zero —that is, the first column of the file went to the border of the screen and the rest of the span
  shifted 155 pixels—. On the screen you saw what the owner said: *"the map comes out with cuts, like badly aligned"*, with the left border and
  the top row different from the rest of the map. Now the clipping against the canvas, against the widget's frame and against what the
  widget owes **also walks `from_x`/`from_y`**, and the case `test_the_tile_of_the_edge_is_drawn_from_its_own_column` measures it with a
  span of ink, a hole of paper at column 200 and a strip of another tone in the last six rows (docs/30, docs/90).
- **What goes on top of the map is composed again after the map** (1.1.42): `ui.map` is a widget with its own buffer and drawing it
  composes it on the page —the paper of the search capsule passes over it—, and a widget on top is only composed when it has its own
  load: a text box that is on top has to be asked again (`box:invalidate()`) after each `the_map:draw()`, or
  what was written on the screen disappears until a finger touches it. It is what happened to the name of the map search, which was inside and
  could not be seen (the owner: *"the map's text box cannot be used"*, docs/30, docs/90).
- **The spans belong to the system**: the cache is thirty decoded spans in the memory that is not the heap (`extra_memory`, the same
  as the sessions) and **all the maps of all the apps share it**; the card is only read for what is not there, and what
  has been downloaded is never erased. A span that does not have the size of the format or that is not `ICS1` is not painted and does not
  stay in the cache.
- **And everything the map counts is in the same block** (1.1.33): the spans, the thirty books of the cache, the list of the missing ones and
  the two rows of pixels of a street —and the points of the street that the bridge copies, four kilobytes— **are not in `.bss`**: they are in a
  single block of PSRAM asked for the first time a map is drawn. 1.1.30 put them in `.bss` and the link of the Paper board said
  no (`dram0_0_seg overflowed by 2912 bytes`), because the DRAM of that board is full to the last byte
  (docs/75). A page that draws no map pays nothing, and `map:cache(true)` does not give the block back: it empties it.
- **What the widget does not do is ask**: what it lacks it says in `missing()` and the page downloads **the disc first and the network after**,
  with the policy of the service in a single place —one request per second, no downloads in advance and the credit in view—, which is
  what the recipe of the OpenStreetMap spans asks for (docs/40, docs/70).

### `UILabel`: a line of text inside a frame

**A label is a widget without a view** (`ui.label(w, h)`): its frame is the border that clips the text and the
background it paints, and it does not spend a single byte of pixel. It is placed with `place`, added to a parent with `add` and
`ui.present` paints it like any other widget.

| Field | Value | What it does |
|---|---|---|
| `label.text` | string or `nil` | The text. Changing it for another different one asks for a redraw |
| `label.color` | 0–15 | The level of the text (0 black, 15 white) |
| `label.background` | 0–15 (15 by default) | The level of the frame's background; the label is opaque |
| `label.align` | `"left"`, `"center"`/`"centre"`, `"right"` | The horizontal alignment |
| `label.valign` | `"top"`, `"middle"`, `"bottom"` | The vertical alignment |
| `label.scale` | 1–16 (1 by default) | The size of the body, like the `scale` of `ui.text` |
| `label.lines` | 0–8 (1 by default) | **How many lines the text can make** (0.200.67). `1` clips with `...`; from `2` up it breaks at the last space that fits and continues below, and the last line says with `...` that the text goes on; **`0` is the whole text**, as many lines as needed, and then the frame has to be measured by the app with `ui.wrap_height` |

- **The face is the canvas's**: `label:font(f)` (or `label:font(nil)` for the system one) puts a face from
  `ui.load_font` on it; the label uses it to measure and to draw. **And the widget keeps the number and not the object**
  (0.177.1): if the app gives the face while the widget still has to draw it —or lets the Lua collector take it
  away, which is the same—, the widget goes on painting with the system face and says so nowhere. A face a
  page uses lives as long as the page, and it is given **after** the widgets (docs/75).
- **If the text does not fit, it ends with `...`**: the longest prefix that, with the three dots, fits the
  width of the frame is kept; if not even the dots fit, the dots are what is drawn and the frame clips them.
- **And with `lines` the text continues below** (0.200.67): the break is the one of a text box's paragraph —the last
  space that fits— and the block of lines is placed by `valign` (each line, by `align`). **`lines = 0` is the whole text**:
  not a letter outside the frame, and that is why the app measures the text before making the widget with `ui.wrap_height` and
  gives it that height (it is what the launcher does with the name of each app, 0.200.67).
- **And the default was another one** (1.0.4): the table above says that `lines` is **1** when the app says nothing, and what the
  bind did was read a field that was not there and keep the **zero** of `lua_tointeger` — that is, **every label
  of this system wrapped** without anyone having asked for it, and the text that did not fit came out split in two lines
  inside a one-line frame (seen in the Wi-Fi app: the name of a network in two strips inside a row, the owner: *"the text is too
  big for the size of the cells"*). An app that wants the whole text says so with `lines = 0`, and `home_eink` is the only
  one that does it (docs/30, docs/90).
- **It is only redrawn when needed**: the label is born with the signal to draw itself, and afterwards only when the
  text changes —or the colour, the background, the alignment, the size or the face— and only if the value is different. A
  `ui.present` without changes does not call its `on_draw`. When the view is made again (a rotation or a
  `ui.resize`), the app receives `on_resize` and makes the labels again, which are drawn once.
- **The background is opaque on purpose**: the widget without a view writes to the canvas that holds it and its frame has no
  transparency; a label on top of a dark panel wants `label.background` of the level of the panel (docs/90).
- **It is painted with `du`** —it is a widget and makes no promise about the panel— and **the quality of the page is
  chosen by the system** at `present` (0.179.5): a label is a text page in miniature and what has to stay
  clean is what the system knows about the screen, not a guess of the widget (docs/50, docs/90).
- `label.on_draw` is a system function; an app that changes it no longer has a label and has a normal widget.

```lua
local title = ui.label(220, 32)
title.text = 'Hello, world'
title.align = 'center'
title.valign = 'middle'
title.color = 0
title.background = 15
title:place(20, 20)
title:font(face)          -- a face of ui.load_font, or nil for the system's
ui.present()
```

What a `UILabel` does is the text of a page: changing its text or its colour draws one, and a present
without changes draws nothing.
### `UIButton`: a frame with a child inside

**A button is the first widget that is a container with a frame** (`ui.button(w, h)`): it paints a background and a
border, and its child is another widget —a `UILabel`, for example— that is placed with `button:add(fill)` and
that is drawn **after** the button and **clipped to the same frame**. The child does not spend a byte of its own and its
coordinates are the button's, not the page's. **It is also the first widget that receives a
person**: the system can focus it, press it and click it with the board's dial or with a finger on the screen, and
the app only says what the click means (docs/30, docs/90).

**And the child that cannot be seen is the one that has a buffer** (0.200.45): a `ui.label` child is painted on the page and comes out
after the frame, but **a `ui.canvas` child does not** — its buffer is composed before the button paints the face, that is,
the mark is left covered and, if the composition falls on the band, only a span of it comes out. **A key that has to
carry a drawing paints itself** and is not a button: the `mastermind` cushion is six paper frames with the
token of its value inside, painted with the same primitives as the board, and the finger reads it by geometry
(`ui.touch`), which is what it did anyway because those keys were not stops of the dial (the owner: *"don't use
numbers on the bottom buttons, use the symbols chosen by the user"*).

| Field | Value | What it does |
|---|---|---|
| `button.background` | 0–15 (15 by default) | The level of the frame's background |
| `button.border` | 0–15 (0 by default) | The level of the border |
| `button.title` | string or `nil` | **The word of the button, painted by the button itself** and centred in what is left of the frame: it measures it and draws it with the widget's face (`button:font(f)`), clips it with `...` like a label, and **changes ink with the state** —the `color` when it is calm and the level of the background when the focus or a finger inverts it—, which is what a child placed on top does not know how to do (0.173.0, docs/45) |
| `button.tag` | string or `nil` | A small label inside a box at the left of the `title`, with the same ink and the same face |
| `button.color` | 0–15 (0 by default) | The level of the `title` and of the `tag` |
| `button.scale` | 1–16 (1 by default) | The size of the `title`, like the `scale` of a label |
| `button.primary` | `true` or `false` (false by default) | The button's frame is **three** pixels instead of one |
| `button.pressed` | `true` or `false` (false by default) | While it is true, **the relief is inverted** and the button looks sunk |
| `button.focused` | `true` or `false` (false by default) | **The state of the focus**, which the system carries: while it is true, the frame paints **a two-pixel pause and a seven-pixel band** —the double frame of the selected widget—, black on a light background and white on a dark one |
| `button.focusable` | `true` or `false` (true by default) | Whether the dial and the touch can stop on it. A button with `false` is still painted and can receive clicks from the app, but it does not enter the system traversal |
| `button.framed` | `true` or `false` (true by default) | **Without borders and without shadow** (0.185.0): the paper of its page is the button's face and the ink is only the content. **It sinks by turning**: with the finger on it the face goes to the ink and the mark to the paper, which is the same signal a selected button already used |
| `button.icon` | a word or `nil` | **A system mark instead of the word** (0.185.0): `back` (the chevron that goes back, 0.189.33), `close` (cross), `settings`
(gear), `home` (the house, 0.189.139), `reboot` (circular arrow), `poweroff` (the power symbol), `deepsleep` (the
moon, 0.189.25), **`lock`** (the padlock, 0.189.150) or **`plus`** (the plus, 1.1.46). The kernel draws it, in two levels and of the size
of the face, and **a word that is not of the set draws none** |
| `button.icon_side` | `'above'`, `'left'` or `'right'` | **Where the mark goes when the button also carries a word** (0.185.3): above (`'above'`, by default), at the left of the title or at the right. The mark keeps a square of the height of the face and the word is centred in the rest, that is, in a button wider than it is tall the two things go side by side. **A button without a title has the mark in the middle** and this field is not read |

- **The title keeps sixteen pixels at each side** (0.200.36): the word is centred inside `width - 32`, which is the same margin
  the `tag` keeps, and a button that does not reach it **clips the word with `...`**. Ten keys in a row of 540 pixels leave fourteen for
  the figure and come out clipped; five per row leave it whole. It is what made the sudoku and the kakuro put the keyboard in
  two rows of five instead of one of ten (docs/30, docs/90).
- **A button without borders is its mark** (0.185.0, the owner: *"I want them to be UIButton, but without borders (add a property to the button
  if it doesn't have one) and with an image/icon as content"*): `framed = false` removes the border and the shadow, and `icon` puts in one of the
  sixteen marks the system knows how to draw, so that a key of the taskbar and a button of an app are **the same
  widget** with the same mark. On the screen, still, only the drawing is seen; with the finger on it, the face turns —ink for background and
  mark for paper—, which is the signal this system already uses for a selected button.


| Callback | What it does |
|---|---|
| `button.on_click(self)` | The click of the centre or of a finger on it. If it exists, it is what is called |
| `button.on_activate(self)` | The same click when there is no `on_click`; it is the generic name for a widget that is not a button |
| `button.on_focus(self, focused)` | When the dial or the touch move the focus: it arrives (`true`) or goes away (`false`). The first widget of a page is already born focused, and that is why its `on_focus` is not called when creating it |
| `button.on_long(self)` | **The finger that stays** (0.189.161, the owner: *"when long-pressing Home on an app: start the App Info app with the app as parameter"*): a contact that lasts a second without walking is a `long` for the system and arrives here, and **it replaces the click** —the widget that has it does nothing else with that contact: no `on_click`, no page turn, no ring—. A widget that does not have it does not change at all. It is the gesture of the launcher on a cell, which opens the sheet of the requested app. **A box of text that has no `on_long` pastes the clipboard of the phone on that same long press** (26/12/2026, docs/90, docs/94): the words land at the caret and the app hears `on_change` with the text the box holds now |
| `box.on_swipe(self, rows)` | **The gesture of a box of several lines** (0.88.0): a finger that goes over the box moves the `rows`-row window —the system writes `top` and presents the page— and the app hears it here, to say where it is inside the file. Registering it is what turns the gesture on: without this function the finger puts the cursor in and there is no swipe |
| `box.on_move(self, cursor)` | **The cursor moved by the dial keys** (0.116.0): once the box has been entered with the centre, the two dial keys are the cursor —one letter in a line, one row in a field of several— and the app hears it here to say where it is (the line below the page). The system has already written `cursor` and `top` and paints the block; the app must not present |

- **A bit face is sixteen by sixteen, and a table can be made from a real font** (2/11, 0.55.0). The cell
  was eight by eight —what a doubled 5 × 7 asked for— and now it is **sixteen by sixteen with two bytes per
  row** (`kGlyphRowBytes`), because sixteen columns do not fit in a byte: the block of a face goes from 768 to
  **3 072 B** and what does not change is the path that draws it. And to have a big rounded letter with
  upper and lower case without paying a rasteriser on every page, there is **`tools/ttf_to_lfont.py`**:
  it converts a `.ttf` into a `.lfont` at a chosen size (Pillow, the glyph centred in the cell because the table is
  fixed width, the stroke optional) and refuses what does not fit in sixteen. The price of the fixed table: every glyph occupies the whole cell, that is, a
  text with a `.lfont` is wider than the same text with the `.ttf` (169 px against 138 for
  `Handgloves`), and that is why the two faces exist.

- **The button's frame has weight** (3/11, 0.56.2). Three pixels of border in a button bigger than 24 (two in a
  small one, one in a chip), the relief **one pixel thinner than the border** (one pixel in a chip), the hole of
  pressed with as many rings as the border. A light hairline reads as a box drawn around a
  word; a frame with weight reads as something a finger can press (docs/50, docs/90).

- **And the focus is the strongest double frame of the page** (3/11, 0.56.2): after the border, the **two pixels
  of the relief act as a pause** and then comes a **seven-pixel band** —the border and four— of the colour that cannot be
  confused, and the body goes back inside. A ring that only doubles the border reads as a thicker border
  and not as "this is the one that has the focus"; the pause is what says that there are two elements and that the inner one is
  the focus. And since the focus change is a state change of the page, what was there has to be **washed**:
  a `du` leaves the previous ring at a quarter of the ink, which is a grey ring nobody asked for. The system does it
  on its own with the present of the focus (`gl16`, which cleans and makes no flash) and an app that presents
  without saying the quality receives the same (docs/50, docs/90).

- **The page of buttons no longer carries a bit table** (3/11, 0.56.2): a page of buttons loads
  **Lato Black** from an outline `.ttf` clipped to printable ascii (`pyftsubset --unicodes=U+0020-007E`,
  **19 340 B**, the OFL licence next to it, `/res/LICENCE-lato.txt`) and draws the eight labels at **24 px**
  (`scale = 3`), the title at 32 and the notes at 16, with the same typeface. It is a real **round** letter —the
  `g` has ninety-one points and is the glyph that had to be clipped with fewer curve spans— and an outline face
  is **proportional**: the widths come from the file's table and the text does not have the breathing of
  the fixed cell; the price is that the kernel has to draw every glyph, and that is why the two faces coexist
  (docs/85).

- **The button has shape and volume, and the focus cannot be lost sight of** (2/11, 0.51.0): the frame is a **box
  with rounded corners** (twelve pixels, and never more than a third of the smaller side — a button that is all corner
  is a pill and not a button), with a two-pixel border —three in a page button since 0.56.2—. Inside
  there is the **relief**: a light edge at the top and at the left and a shadow at the bottom and at the right, and **while
  it is pressed the two change place**, which is the whole difference between a button that comes out and one that sinks. **And
  the relief is paper and ink and not a grey** (0.85.4): a light body has no lighter edge and its shadow is
  ink, and a dark body has the sheen of paper and no shadow —an edge of greys (`background ± 4`) was a widget that
  asked for the wash of sixteen levels and that left a grey ghost when it moved—. The **focus is a ring**
  five passes in, in the level that cannot be confused: black on a light button and white on a dark one.
  It is a pixel of ink and not a gradient, because what is seen is an edge. The thickness of the border and the one of
  the ring are those of 0.56.2, above.
- **The child is a real widget**: `button:add(label)` takes it out of the previous parent and puts it inside the button;
  `label:place(x, y)` now counts in button pixels. `button:add` and `button:place` are the
  same methods as any canvas (docs/30).
- **The frame is opaque and the child goes on top**: the button has to be painted before the child, and the child has to be
  drawn again when the frame changes; otherwise the new background would cover the label. The kernel does it on its own: when a
  `UIButton` is redrawn, it invalidates its children and the present paints them again. A child with an opaque background
  —like a `UILabel`— has to carry the same level as `button.background` if the whole button is to be seen.
- **The system is the one that has the focus and the `pressed`**: the first focusable widget of a page is born with the
  focus; `up`/`left` go to the previous one, `down`/`right` to the next and `centre` is Enter, with the
  complete loop. The system reads the `spot` of the HAL and not the number of the key, and a board with a single
  key only has the centre. If the app changes `pressed` to show a state, the system lets it go again
  when the click ends; `pressed` is state and not an event.
- **The touch is the same event**: lowering a finger on the widget focuses it and leaves it pressed, moving
  outside raises it and coming back presses it again, and raising it inside clicks it. The coordinates are the
  view's —the same that `touch.read()` gives— because `touch::poll` has already turned and shifted them before
  passing them to the widget; the first finger is the one in charge.
- **A widget that is not a button can also be pressable**: any widget with `focusable = true` enters
  the same traversal and can receive `on_activate`. Since a `ui.control` has no focus drawing of its own,
  the app can paint it by looking at `focused` in its `on_draw` (docs/90).
- **A page with widgets is not closed with three taps of the centre**: the centre is Enter, and the system cannot
  have both things at once. The emergency exit is still `ESC` and a `Quit` widget of
  the app (docs/30).
- **The button has no text of its own**: the text is a `UILabel` child, with its face, its colour and its
  size. That is what allows a button with two lines, a drawn icon or any other widget
  inside.
- `button.on_draw` is a system function; if an app changes it, it no longer has the button frame and has a
  normal widget with its own drawing.

```lua
local button = ui.button(240, 100)
button.background = 0
button.border = 15
button:place(20, 20)

local label = ui.label(220, 80)
label.text = 'A label inside'
label.color = 15
label.background = 0
label:place(10, 10)
button:add(label)

button.on_focus = function(self, on)
  console.print('focus: ' .. tostring(on))
end
button.on_click = function(self)
  console.print('clicked')
end

ui.present()
```

Eight labels of the same face —Lato Black, the one of the title and the notes— at **three sizes** (16, 24 and 32 px)
inside **eight white buttons** is what a page of buttons does. The eighth is pressed and released with
a `gc16` that cleans the hole, the focus is washed when it moves, and the console counts show that a button
that changes also draws its child again.

### `UICheckbox`: a switch's capsule and the state

**A checkbox is a row** (`ui.checkbox(w, h)`): **a switch's capsule** at the left and, at the right, the
place of the words that say what is being marked. The words are a `UILabel` child that is placed with `cb:add(label)`,
exactly like the text of a button, and it is placed with **`cb:box()`** —the pixels the capsule occupies plus the two of
the focus ring at each side, which are the kernel's and not a field—. The widget's frame is the row and what it draws is
the capsule inside (docs/30, docs/90).

| Field | Value | What it does |
|---|---|---|
| `checkbox.background` | 0–15 (15 by default) | The level of the row, which is **opaque**: the words go on top of it |
| `checkbox.border` | 0–15 (0 by default) | The level of **the capsule's ink**: the frame and the knob when it is off, and the whole band when it is on |
| `checkbox.mark` | 0–15 (0 by default) | **It does nothing**: the clipart is of a single colour and the white of the knob is the hole of the image, which is the paper of the row (0.189.90) |
| `checkbox.checked` | `true` or `false` (false by default) | **The state**: the app reads it and writes it, and the system's click turns it |
| `checkbox.pressed` | `true` or `false` | **It lowers the capsule one pixel**, like the face of a key: a third drawing of the switch for the finger would say a state, and the state is not the finger (0.189.90) |
| `checkbox.focused` | `true` or `false` | The state of the focus, which the system carries: **the outer ring** (two pixels of band and one of pause). **It does not invert the tones**, because a turned capsule would say the opposite of what it says (0.189.90) |
| `checkbox.focusable` | `true` or `false` (true by default) | Whether the dial and the touch stop on it |

| Callback | What it does |
|---|---|
| `checkbox.on_change(self, checked)` | The click, **after** turning the state: `checked` is what is there now |
| `checkbox.on_focus(self, focused)` | The same as a button's: the focus arrives and goes away |

- **The click means one thing and the system does it.** A checkbox **does not call `on_activate` nor `on_click`**, because
  its click already has a meaning. The `checked` field already has the value it must have when `on_change` arrives, and that is why
  an app that only listens cannot leave the drawing and the state saying different things. An app that had to
  turn it itself would be an app that can forget, and a checkbox that does not mark the page is a checkbox that has
  lied (docs/30, docs/90).
- **The capsule is the kernel's and it is measured with `cb:box()`.** It is **the character of the clipart** and not a kernel drawing:
  the two images —`U+F204 TOGGLE OFF` and `U+F205 TOGGLE ON` of Font Awesome— are rasterised by
  `tools/make_toggle_mark.py` into a bit table of **60 by 40** pixels, and the kernel only chooses which of the two
  it puts. `cb:box()` is these 60 plus **four pixels of air**, two at each side, where the focus ring fits: a
  widget cannot paint outside its frame (0.189.90, docs/30, docs/50).
- **The state is the image and not a cross** (0.189.90, the owner: *"the checkbox is too basic"* and later *"instead of a
  classic checkbox I want one in the shape of a capsule, an empty band and the other black. If "Yes" is set it is all black, if it is
  "No" it comes out filled with white"*): off, the capsule is **filled with white with a one-pixel frame and the knob of ink at
  the left**; on, it is **all of ink with the knob holed at the right**, and through the hole you see the paper of the row.
  Two images of the same character, and no drawing by hand.
- **The focus is the ring and not an inversion**, and it is the only thing of this widget that is not the clipart: a button turns the
  face because it has no state of its own, and a switch does —turned, the black band of on would be the white band
  of off while the dial is on top of it—. The ring is what the system already draws outside a widget, two pixels of
  band and one of pause. The row is the app's, and an app that wants the words to say the focus can paint them in
  its `on_focus`; if the capsule goes inside a button with the circle, the child swaps its tones on its own (0.101.0,
  docs/30, docs/90).
- **The row is opaque, like the frame of a button**: the words are composed after the checkbox and are left covered
  by the new background, that is, a checkbox that is redrawn **invalidates its children** and the present paints them again
  (docs/30, docs/90).
- **It is painted with `du`** and the change is washed by the present the system chooses (0.179.5): a capsule that is on is a lot of
  ink and one that is off is a frame, but a capsule that has been turned leaves the ghost of before and what cleans it is
  what the system knows about the screen (docs/50, docs/90).
- `checkbox.on_draw` is a system function; if an app changes it, it no longer has a checkbox and has a normal widget
  with its own drawing.

```lua
local cb = ui.checkbox(300, 48)
cb:place(20, 80)
cb.checked = true

local words = ui.label(230, 40)
words.text = 'The clock'
words.scale = 2
words.valign = 'middle'
words:place(cb:box() + 12, 4)   -- after the box, which is what cb:box() says
cb:add(words)

cb.on_change = function(self, on)
  console.print('clock ' .. tostring(on))
end
ui.present()
```

A page of five rows: **the words inside each row**, a row that **is born marked**, one that the dial
**cannot touch** (`focusable = false`, and the system traversal skips it), a dark one with the X and the border
white, and a line that counts how many are on. Each change says to the
console the name and the new state, and the page is washed so that the ring that has moved does not leave its trace there: the
quality is chosen by the system's `present` (0.179.5).

### `ui.view3d`: the 3D view, a system widget (1.1.83)

**A 3D view is a widget and not a page that projects** (the owner: *"make the 3D control a UI control and the die a model loaded with
its textures … the app can create a View3D UI … this control has to serve every kind of 3D view"*): a page that drew a die from Lua paid
the projection of every vertex, the cutting of six textures and **every pixel through the bridge**, in the loop of a finger. The
drawing is the kernel's since 1.1.83 (`kernel/view3d.cpp`): the model is a file of the disk, the projection and the sample of the
textures are C++, and the page says only three things — which model, from where it looks at it and how the model is turned.

**The pose is the page's and the pixels are the system's.** What happens inside the view — a die that rolls and lands, a planet that
turns, a model of a viewer that stands still — is the page's, and the widget paints what its fields say, which is why the same widget is
a game and a viewer (docs/40, docs/90).

| Field | What it is |
| --- | --- |
| `model` | the `V3D1` file of the model, or `nil` for a view that paints nothing |
| `rotation` | **the turn**, nine numbers: the three rows are where the model's own axes point in the view's frame, which is the matrix a page also multiplies its normals by |
| `zoom` | the fit: 1 fills 80 per cent of the shorter side of the widget, 0.72 is a die that has fallen to the floor and 1.4 a detail |
| `camera` | the camera's distance in radii of the model (3.5 by default); 0 is no perspective at all |
| `shift_x`, `shift_y` | where the middle of the model sits in the widget, in pixels: the floor a die falls to and the lift it comes back with |
| `paper`, `ink` | the two inks of the drawing (15 and 0) |
| `block` | the size of a sample of a texture, in pixels (3): the pose that stays is worth a finer one than the frames of a roll |
| `edges` | whether the line of every face is drawn (`true`) |
| `ready`, `vertices`, `faces`, `textures`, `error` | what `load` has found: whether the model is there, what it holds and, when it is not, why |

The methods:

| Call | What it does |
| --- | --- |
| `view:load()` | loads the model of `model` into the widget, without drawing it, and answers whether it is there; it also fills `vertices`, `faces`, `textures` and `error` |
| `view:forget()` | lets the model go and gives its block of the memory that is not the heap back (docs/75) |
| `view:draw()` | paints the view: every control has this call, and on a 3D view it is the model (docs/30) |

- **The painting is `ui.present`'s**: the page writes the fields, calls `view:invalidate()` and presents — the present draws the
  widgets that changed and asks the glass for the paint, so the pose of a frame is one call of C++ and not a pixel through the bridge.
  The quality of the pass (`du`, `gl16`) is the present's, as with any other drawing of the page.
- **The model is `V3D1`** and it is a text a person can write:

  ```
  V3D1
  v 1 -1 1            # a vertex, in the model's own units
  t 0 0               # a texture coordinate, from 0 to 1
  f face3.ics 1/1 2/2 3/3 4/4   # a face: its texture and its three or four corners
  ```

  A texture is a path beside the model or an absolute one, and `-` is a face with no texture. The corners of a face are its own top
  left, top right, bottom right and bottom left, which is the order the texture is read in. A `#` starts a comment.
- **And `v` goes down and not up** (1.1.86): the sample of a texture is `texel` with `y = v * h`, so **`v = 0` is the top row** of
  the image and the top left corner of a face is `t 0 0`. It is the opposite of the way a picture is usually written up and it cost
  a whole afternoon: a square of pips reads the same upside down and the cube of the dice looked right while the numbers of the
  dodecahedron came out on their head —and, being pentagons cut into three triangles, broken—. A model written the other way round
  is a model whose textures hang from the bottom.
- **A face is a triangle or a quad and nothing else** (`kMostCorners` 4): a pentagon or a hexagon goes in as two triangles or three
  that share the one texture. The fill under the seams is the same paper and a mark in the middle does not touch them.
- **A texture is two inks**: the sample of the texture is the **ink** of its nibble and nothing else —the faces are paper first and only
  the ink blocks are put down—, so a texture of the glass is a texture that the `du` pass carries without losing anything and a grey of
  a four-bit file is a grey that this widget does not paint (docs/93). The `ICS1` files of the app are generated by
  `tools/make_dice_faces.py`, which writes the model too.
- **The model is kept in the memory that is not the heap** (`extra_memory`, docs/75): the geometry and the nibbles of the textures are
  read once for the widget, and a control that changes model, or that goes away, gives the block back with `forget`. A model that does
  not load says why in the log and is not read again until the widget changes. **And a texture is read straight into that block**
  (1.1.88): the eight kilobytes of the scratch that reads the text of the model are not its ceiling, which is what refused a card of a
  hundred and forty kilobytes saying *a texture of the model was not read*.
- **What is painted is the painter's algorithm**: the faces from the furthest to the nearest, each one with its paper and its ink, so a
  front face covers the one behind it. It is what a model of a handful of faces needs and it costs a sort of six elements.
- **The faces are culled by nothing and the model by nothing**: a face whose projection has no area is not painted and that is all,
  which keeps a model that is not closed from losing a face to a normal that points the other way.

### `ui.progress`, `ui.slider` and `ui.row`: what the system draws (0.69.0)

**No widget is drawn in Lua.** An app says the fields, places the widget and decides when the page goes to the
screen; every pixel —the track, the knob, the number, the X, the inverted frame of the focus— is put there by
`lib/kernel/src/ui.cpp`. It is what makes two apps have the same widgets, and what allows a page
of widgets to cost one repaint and not one per widget (docs/30, docs/90).

| Widget | Fields | Focusable |
|---|---|---|
| `ui.progress(w, h)` | `value` (0 to 100, or **−1 = I don't know yet**), `background`, `border`, `track` (the track), `fill` | **no**: a bar is not a thing that is pressed |
| `ui.slider(w, h)` | `value`, `min`, `max`, `step`, `suffix` (the `%`), `background`, `border`, `track`, `fill`, `text`, `scale`, `editing` | **yes**: once entered with the centre, the arrows move the number and `on_change(self, value)` warns, with the field already written; outside, the arrows walk the dial. **And a finger on the tube puts the number where it has fallen** (0.192.34), with the same geometry with which the tube's knob is drawn: a board with a screen and a single key has no dial, and a widget that only the dial moves is a widget nobody can change |
| `ui.row(w, h)` | `title`, `detail`, `subtitle`, `text`, `dim`, `background`, `scale`, `marked`, `separator` | **no**: a row is the drawing of a list |

- **A slider's number is the widget's**: while it has the focus, the arrows move it from `step` to `step` and at
  the end of the traversal **the key returns to the dial traversal** —which is what prevents a page with a
  slider from being a dead end—, and this is done by the system, not the app (docs/30).
- **A bar that says something always shows something**: one per cent of a wide bar is a round tip
  and not a pixel of nothing, and a negative `value` leaves the track alone because a page that shows the bar
  full before knowing anything is a page that lies.
- **A marked row is inverted, not greyed**: at sixteen levels, "this is the one that is selected" is said by the
  ink and the paper swapped. Each line is clipped with `...` at its column, and the detail goes to the right with
  the width it has left, that is, the name and the size never step on each other.

```lua
local bar = ui.progress(300, 28)
bar.value = 50
bar:place(20, 60)

local s = ui.slider(300, 56)
s.value = 30
s.suffix = '%'
s.step = 5
s.scale = 3
s:place(20, 110)
s.on_change = function(self, value) console.print('slider ' .. value) end

local row = ui.row(300, 64)
row.title = 'Res'
row.detail = '1 033 B'
row.subtitle = 'the sample files of the disk'
row.separator = true
row.marked = true
row:place(20, 190)
ui.present()
```

A bar half done, a slider that the dial moves and four list rows with the third one marked are the three
widgets at once. The tests that measure the consequence are `test_a_progress_bar_fills_a_prefix_of_its_track`,
`test_a_slider_puts_the_knob_where_the_value_says` and
`test_a_row_puts_its_detail_on_the_right_and_inverts_when_it_is_marked` in `test_ui`, and
`test_the_dial_moves_the_value_of_a_slider` in `test_apps` (docs/80).
### `ui.panel`: the page is a declaration (0.70.0)

**A panel is a place, not a drawing**: it has no buffer, it occupies no pixel, and the only thing it does is give each child its
frame. Three flows: `'vertical'` (a column: each child below the previous one, with the `gap` in the middle), `'horizontal'`
(a row: each child to the right of the previous one) and `'overlay'` (all at the same point, the last one added in front).

- **The `padding` is inside the panel** and the `gap` is what there is between two children; neither of them is a constant of the
  system, because a page of four lines and one of two do not want the same air.
- **A child is as big as what it asked for** (`ui.label(200, 20)`), and **across the flow** it is as big as the panel:
  a line of a column is as wide as the column. That is what makes the app not have to say any coordinate.
- **`child.share` is a percentage of the box** (0.103.0): `1` to `100`, and it is **of the inside of the box** and not of what is left,
  that is, a cell that says `50` is half the panel whether the siblings are fixed, with weight or not there. It is
  the way to say a VBox of two halves or an HBox of 25/75 without counting what the others have asked for.
- **`child.weight` splits the place that is left**: cells with weight 0 keep the size they have, the ones with
  `share` have already taken their span, and what is left is spread by weight with **the last one taking the remainder** (or a hundred
  pixels of rounding would leave a strip of page at the bottom of the panel). A weight from 0 to 15.
- **Three ways of placing oneself, and each cell chooses its own**: `share` (the percentage), `weight` (what is left) or
  neither (the size with which it was made). There is no need to say it on all of them: a fixed cell lives with a percentage one and
  with a weight one.
- **When is the layout done?** When the panel is drawn. That is why a turned page, a view of another size or
  a child added anew place themselves: the app does not have to recalculate anything.
- **The child that is not of the panel is not touched**: if a widget has been moved somewhere else, the panel skips it, or it would leave
  a hole where there is nobody.

```lua
local page = ui.panel(300, 400, 'vertical')
page:place(20, 60)
page.padding = 12
page.gap = 8

local title = ui.label(10, 40)
title.text = 'Alarms'
title.scale = 3
page:add(title)

local body = ui.label(10, 100)
body.text = 'Nothing to wake up for'
body.weight = 1          -- it keeps the room that is left over
page:add(body)

-- **And a cell that wants 40 % of the box**, whatever the size of the others:
local half = ui.panel(10, 10, 'vertical')
half.share = 40
page:add(half)
ui.present()
```

### `ui.tabs` and `ui.dots`: where you are on the page (0.70.0)

- **`ui.tabs`**: `items` is an array of words (eight at most) and `index` is which one is selected, 1 to n; **0 means
  none**. **A tall strip has more than one row** (0.189.106, the owner: *"The tab widget will have to be able to work with
  several rows of tabs"*): the rows are the ones that fit with **a floor of 52 pixels per row** —the floor of a finger,
  the same as the one of a row of a menu— and the tabs are spread in columns, that is, 156 pixels give three rows
  of three cells of 172 and a settings page can have seven or eight tabs in one strip. **The cell is what decides for
  the finger and the dial**: the drawing, the dial stop and the box a tap takes come out of the same grid, and a
  tab of the second row answers where the screen has painted it (what was missing, found with the settings panel in hand). The columns are equal, and **the selected one is the one without the line below**: at two tones there is no bold nor
  colour, and removing the line is what says "you are here" (what the old one learned in `tab_strip.h:44`). **Every tab
  is a dial stop** (0.99.0, as in the paper project, where the tabs are buttons): the arrows enter the
  strip and go from one tab to the next, and leave the strip by either of the two ends; **the centre chooses the
  tab where the circle is**, and then the app knows it through `on_change(self, index)`. **The tab of the circle is painted
  inverted** —the face takes the ink and the word the paper, and the line and the frame behind go backwards—, which is
  the same signal any focused widget uses. `focus_index` says which one it is (1 to n, 0 = the circle is on
  another widget) and an app can read it.
- **`ui.dots`**: `pages` and `current`, and the one of the page where you are **is a full and bigger ball**, while the others
  are **rings with paper inside**, all threaded on a **pole** that is only seen in the air between two balls (0.94.1). They are
  two tones and that is it —black and paper—, and that is why the strip can be painted and erased with the binary waveform; a strip of
  greys stayed blurry there in the old project. **With a single page it draws no ball** —a single dot says nothing and
  would cost a repaint of the panel to say it— **but it does paint its paper** (0.176.0): it is a widget and its frame
  has to be covered, because a widget that paints nothing does not erase what was there (the reader of a chapter of a single page
  found there the balls of the previous chapter, docs/90). The place of every ball is the one of the biggest one, or the strip would move
  sideways when the big one changes end. **If the pages do not fit**, the strip draws as many as fit and the window
  of them that contains the page where you are: the counter never leaves its box and the page you read is always one
  of the balls. **And at the ends where the window does not reach the real pages, it closes it with three balls that get
  smaller** (0.139.0): **16, 12 and 8** pixels at the side of the 25 ball —2/3, 1/2 and 1/3 of it—, with **8** of air between
  two and **16** of separation from the strip, which is the drawing of the paper paginator (its foot strip writes 8, 6 and 4
  next to a ball of 12, and the proportions are the same; that ball of 12 was of the project from which the drawing was
  brought, and not the strip that the reader of this tree drew, which is a `ui.dots` since 0.176.0).
  These marks are what says that there are many more pages than can be drawn; a window that only
  slides says it to nobody. A box too narrow for
  the three marks (at 37 pixels of height it wants 68 at each end) keeps the usual window, without marks.
  **The number of pages goes from 1 to 512** (0.138.0): it was a byte with a ceiling of 32, which is fewer than the
  pages of a real chapter.

  **The sizes are those of the paper project, exact** (0.112.0): a ball of **19** pixels for the pages that are not
  open, with a ring of **2** pixels of ink and paper inside; a ball of **25** for the one being read, **solid**, and
  it is the width of **all** the cells; **7** pixels of air between two balls and a **pole of 3** that threads them. The box
  the design asks for is **37** pixels —the big ball and **12** of air below, so that the strip does not stick to the border—
  and the strip is painted **at the top of its box**, with what is left below. A box lower than 37 shrinks the whole
  strip with the same factor (the aspect does not change); a higher one leaves it the air below. **The width is the page's**:
  the strip is centred inside what it is given and is clipped at the frame, that is, an app has to give it the width
  where it wants it to be seen (in the apps on the disc: `ui.dots(view.width - 2 * 12, 37)`).

  **And the paginator is the same everywhere, which is what makes it understandable** (0.176.0). The design box and the ink
  of the widget are not a recommendation for whoever uses it: **the foot of a list and the one of a grid ask for this
  box of 37 and the ink of the widget** (`color`/`text`, black) and not the `dim` of a secondary word. Before it was not
  like that —a list gave the strip a third of the row, with a floor of 24 and a ceiling of 37 (that is, a ball of 20 to 33
  depending on the row), a grid a band of 28 (ball of 24) and a `ui.dots` a ball of 25, and the one of the grid went in
  grey—, and the owner saw it at once: *"why is the paginator so grey? isn't it a UIControl? why is it different
  every time you use one? … the paginator has to be the same everywhere, otherwise you don't understand that it is a paginator
  widget"*. **A single drawing, a single size, a single ink**; an app that gives it a lower box is the only one that
  makes it small, and it does so on purpose (docs/92 §27).
- Neither of the two is a drawing of the app: they are kernel widgets, like the rest (docs/92 §10).

### `ui.focus`: where the dial is when the page is built again (0.97.4)

**A page that is built again loses the widget where the dial was**, and the loop starts
at the first widget of the tree, which in an app with a strip of tabs is the first tab.
Until 0.99.0 this was a trap: the strip was **a single** stop, the arrows walked it
changing the tab, the page was built again at every movement and the loop started
again at the strip. With the board in hand, the owner said it on 7/11: *"I can't press anything, and the
physical buttons only move me through the tabs"*. **That trap is no longer there** —every tab
is a stop and the arrows choose nothing—, but a page that is built again for another
reason (a button that changes it, a datum that arrives) still loses the dial, and that is why the
call exists.

`ui.focus(control)` says where the dial has to go:

```lua
local first = nil
local function keep(control)
  if first == nil and control.focusable == true then first = control end
  return control
end
-- ... the page is built ...
if first ~= nil then ui.focus(first) end
```

**And the circle comes out on the screen at once**, without waiting for the page's `present`: this
call is made right after building, and a circle that is not seen is no answer.

**And the page is erased before building it** (`ui.clear(15)`): a widget paints its
rectangle and no more, that is, a page of three widgets behind one of six leaves the
three of before on the screen.

### One stop per tab: the strip as in the paper project (0.99.0)

**On the strip, the dial does not choose: it walks.** Every tab is its own stop —the paper
project makes the tabs `Button`s and makes the navigator walk them one by one
(`tab_strip.h`: *"The tabs ARE `Button`s and the strip hands them to the navigator as
focusable"*)—, and the centre is what chooses the tab where the circle is:

- the **arrows** enter the strip, go from one tab to the next and **leave** by either
  of the two ends towards the page below, that is, the strip no longer swallows any key;
- the **centre** sets `index` to the tab of the circle and the app hears it in `on_change(self, index)`;
- the **tab of the circle is painted inverted** (the face takes the ink, the word the paper and
  the line and the frame go backwards), which is the same signal a focused button uses;
- `focus_index` says which tab has the circle (1 to n, and 0 when the circle is on another
  widget), and an app can read it.

**The test on the screen** is in the emulator: two new tests —one stop per tab, and the inversion
read pixel by pixel from the surface— and both turn red when the line
they test is removed.

### How many widgets fit: as many as memory leaves (0.102.0)

**There is no number of widgets.** The table of widgets is taken by the kernel from the **extra memory** (the PSRAM of the
Paper) when it boots, and `ui::canvas_count()` says how many there are: half a megabyte of table are **2 978 widgets** of 176
bytes each (measured in the registry, `[I][UI] the table of canvases: 2978 slots of 176 bytes`, and what is left of PSRAM
is for the buffers, which is what really costs (a view of 540 × 892 is 241 KB). If the block does not fit, the size
is split in two until it fits, that is, a board with little extra memory has fewer and does not run out of
screen. **`allocate` falls to the chip's RAM when there is no extra memory**, and that is what makes, on a board without
PSRAM, the table eat internal RAM before any app runs: it is the pending risk that
[`75`](75-memory-budget.md) §"The canvas table and the internal RAM" explains.

**A widget has no ceiling of children**: the list of children is linked (the first and the next), and a panel of
forty rows is placed whole. Before there was `kMaxControls = 32` written in the header, and it was **three** things at once:
how many widgets fitted, how many children a widget could have, and —at the bridge— how many stops the dial could walk. The
three are now the same: memory.

**And a view with a buffer neither** (`0.174.5`): until then there were **eight** widgets with buffer at once —the app's view
included—, written in the header as `kMaxCanvases`, and it was the last number of that file that memory could not
say. The launcher of eleven apps asked for eleven of 72 × 72 and the eighth returned `nil, E_NOMEM`, that is, **four
cells of the grid were left without an icon** and the page said nothing about it (found by the owner, 10/11). Now what does not
fit is said by the allocator, and an app that receives `nil` has the reason in the second return: `local box, why = ui.canvas(w, h)`
(docs/75, docs/90).

### What can hold what: the widget that nests (0.101.0)

**A widget that contains another widget is a canvas with children.** All widgets are the same object —a view or
a box with a place inside the parent— and the drawing is done by the parent and **then** the children, clipped to the parent's frame. That is
why `pare:add(fill)` exists everywhere; what changes is **whether the parent paints its content itself**.

| Widget | Child | Why |
|---|---|---|
| `ui.root()` / `ui.canvas()` | **yes** | the app's view |
| `panel` | **yes, and it places** | `flow` vertical/horizontal/overlay, `padding`, `gap` and `weight`: it is the only one that splits the space |
| `button` | **yes** | the child is composed on the face; **the inverted face reaches the child** (see below) |
| `checkbox` | **yes** | the box at the left; from `cb:box()` to the right the frame is the app's |
| `label` | **no** | it is a line of text and the painter fills the whole frame → `E_INVAL` |
| `dots` | **no** | they are the balls of the page and there is no place for anything else → `E_INVAL` |
| `tabs`, `list`, `menu`, `menu_bar`, `month`, `icon_grid`, `notification_bar`, `selector`, `dialog` | **not yet** | their elements are **fields** (words and numbers): there is not a place per child per element nor geometry per element, and the painter draws the word itself |
| `row`, `progress`, `slider`, `sparkline`, `pie`, `textbox`, `textbox_multiline` | technically yes | but the parent paints the whole frame and the child stays on top: it is not a useful container |

**The inverted face reaches the children.** A button with the circle (or with the finger on it) paints the face of ink; what it
carries inside is drawn **on ink** and swaps its two tones, that is, a label inside a focused button
is **paper on ink** and not a white hole inside a black box. `label`, `row`, `checkbox`,
`sparkline` and `pie` do it; a `panel` paints nothing and only passes the baton. **An image does not do it**, because an image
is not a widget but a call (`ui.image`).

**And the widget that turns says it itself** (0.106.0): what happens to the children is not a list of names inside the
drawing, but a property of the widget (`button`, `checkbox`, `row` and the entries of list and grid carry it).
A widget that paints its own face of ink when it has the circle, the finger or the mark **directs its children to
the other face**; if it is already on ink, the swap turns it back to paper, which is the same one level down. Before
this rule the list was inside the drawing and only had the button and the checkbox, and that is why a **marked entry
left its labels on paper**: a white patch on top of the ink of the row.

```lua
local b = ui.button(400, 80)
local words = ui.label(360, 44)      -- the button's painter does not touch it: the label draws it
words.text = 'inside'
b:add(words)
```

The inversion **is not a state of the system**: it travels as an argument of the drawing (`draw(self, depth, inverted)`), because
a drawing that fails and leaves the interpreter would leave a flag on and the rest of the page would come out turned (docs/92 §15).

**And a child that does not know how to draw itself does not turn** (0.178.0): a `ui.canvas` without `on_draw` composes the same pixels
it has, and that is why the launcher's icon stayed like a **white square** on top of the black block of the cell. What
fixes it is what the old project did with a single call over the selected cell (`invertRoundRect`): the canvas of the
image has an `on_draw` that paints it again and, when the second argument says it is on ink, **turns the whole box**
with `cv:invert(0, 0, w, h)` — the paper of the icon becomes the black of the cell and the greys of the drawing stay,
which is what makes the icon look like it has no box.

### The states of a widget: selected, pressed and disabled (0.100.0)

A widget is not a photo: it has states, and every state is seen on the screen and says what can happen if you press it.

| State | Field | How it is seen | What it answers |
|---|---|---|---|
| **Normal** | — | the usual drawing | everything |
| **Selected** (has the dial) | `focused` | inverted or with a ring, depending on the widget, **and only while the keys are being used** (0.179.7) | the centre, and the arrows if it has a value |
| **Pressed** | `pressed` | the face goes down four pixels and the border changes | nothing while it lasts: it is the moment |
| **Disabled** | `disabled` | its ink goes down to the `dim` of the widget (8 by default) | **nothing**: not the dial, nor the finger, nor the keyboard |

**`disabled = true` is the state that says "not now".** The widget stays on the page and is drawn —a person has to be
able to read what is not available—, but **the ink falls to the `dim` of the widget itself** (the same one a secondary
word already uses) and the paper is not touched: the background, and the track of a slider, stay as they were. It is painted **without
the ring**, because it cannot have the focus.

**And it receives nothing**: `ui_target_is_focusable` refuses it, and it is the question the three entry paths ask —the loop of the
dial, the finger and the keyboard (which only opens in a box that the loop has given it)—. That is, a disabled widget cannot
be focused, nor pressed with the finger, nor written into.

**The state goes down to the children**, as in any system: disabling a button disables the label it carries inside, and enabling it again
enables it. And **it goes down the same if the child arrives later** (0.106.0): a widget added to a disabled parent **is born
disabled**, because otherwise the parent was disabled when the child was not there yet and the page was left with a hole through which the
dial went in.

**A child the app has disabled on its own is not enabled again by the parent** (0.106.0): the system keeps who each `disabled` comes
from (`__off_father`), that is, enabling a panel again returns the children it disabled and leaves
disabled the ones the app decided. Before, enabling the parent enabled everything inside and ate the app's
decision.

```lua
local save = ui.button(300, kButton)
save.disabled = true          -- it is drawn faint and answers nothing
-- ... the connection arrives ...
save.disabled = false         -- it goes back to the usual drawing and the ring can stop on it
```

**Writing `disabled` repaints the widget** (and its children), and if the widget had the dial, it takes it back: leaving
the ring on a widget that no key can touch is a page that lies about where a press will fall.

### Who has the focus: `focusable` belongs to each widget (0.106.0)

**Only one widget has the focus, and the children do not have it: they draw it.** A button with a label inside is **one
stop** of the dial —the button— and the label is none; what happens is that the inverted face of the button reaches the child and
the word comes out on paper. The confusion of "who has the focus here" is undone with a single question: **who is in the
traversal**, and that is said by `focusable`, which is a field of **all** widgets.

| Widget | `focusable` by default | Why |
|---|---|---|
| `button`, `checkbox`, `slider`, entries of list and grid | `true` | they are what a person presses or moves |
| `tabs`, `list`, `icon_grid`, `menu`, `menu_bar`, `selector`, `notification_bar`, `month`, `dialog`, `textbox`, `textbox_multiline` | `true` | they have a value or a page that the arrows move: the dial has to be able to fall on them |
| `panel`, `row`, `progress`, `sparkline`, `pie`, `dots`, `label`, `ui.canvas`, `ui.control` | `false` | they are a drawing or a cell: the widget that matters is the one inside, or none |

- **`control.focusable = true`** puts any widget in the traversal —a label, a cell of a `panel`,
  `ui.control(w, h)`—, and **`= false`** takes out one that was there by default. It is what makes a physical button know whom it can
  give the focus to: the loop, the finger and the centre ask the same (`ui_target_is_focusable`), and a widget that says
  `false` never receives it in any of the three ways.
- **`focusable = false` does not mean disabled**: the widget is painted the same and the app can press it on its own; what it does not
  do is enter the system traversal.
- **The value is `true` or `false` and nothing else**: a `3` is an error (`a control's focusable is true or false`), because it is
  the only field that decides whether a person can reach a widget.
- **A disabled widget is not focusable even if it says `focusable = true`**: the `disabled` rules. And if it loses the
  dial at the moment it is disabled, it takes it back, and the first focusable widget that appears picks it up.
- **The focus is placed by the app with `ui.focus(control)`** when a page has been built again, and it does nothing if that
  widget is not in the traversal.

```lua
local b = ui.button(400, 80)
b.focusable = false           -- it is painted, but the ring does not stop on it
local w = ui.label(400, 44)
w.focusable = true            -- a label that does: the centre presses it
```

**The entries of a menu bar already had their `enabled`** since 0.68.0, with the same disabled drawing and skips in
the loop; now it is the same tone and the same rule. **The options of a card menu do not**: there what cannot be done
is hidden, because a card is the list of what can be done **now** (docs/92 §14).
### The selector is seen when the keys are used (0.179.7)

**The ring is not decoration: it says where the press of the centre will fall.** A person who reads the page with the finger does not
need this notice —the finger already says where it is— and the ring is ink that has to be cleaned every time another
thing is touched. The owner asked for it like this: *"If the finger is used the focus selector has to hide. If the physical buttons
are used again it has to come back. By default the focus selector has to be disabled until the buttons are used"*.

- **To begin with it is not there**: a page that has just been opened shows the widgets with the usual drawing, without any
  ring, even if the dial is already on one of them.
- **The first key makes it come out** where the dial already was, and the same key does what it had to do: a button that only says
  "enter" paints the ring before entering, that is, the person sees where it was before seeing it change.
- **The first finger hides it again**, and the page is repainted in the same turn: the widget that had it is left without a ring
  even if nothing else of the page has changed.
- **And nothing is lost**: `focused` still means "the dial is here" and the app still receives `on_focus` while
  the ring is not seen, and the next key walks **from where it was** and not from the beginning of the page. A hidden ring is not
  a lost dial.
- **Every app starts without a ring**: the state lives with the app's machine, that is, opening another one is going back to the
  default —hidden— and the first button of that app makes it come out. That is what "by default" means: the one that has not yet
  seen a key.

### The key paints itself: the system is the one that receives it (0.98.0)

**`ui_button_event` takes the key before the app knows anything about it.** The dial loop and the
lowering of a button are changes of the tree, and the app only paints when it asks for a `ui.present`: an
app that waits inside a `sys.delay` does not ask for any, that is, the circle moved and the
screen said nothing. With the board in hand, the owner read it as what it is: *"the Showcase app does not
respond to the user"*. Measured in the emulator, the loop was already there —three stops on the page and the centre
received— and the screen did not move a single pixel.

That is why **the system paints what it has changed itself**, and it does it through the same path as the app: it draws
what a drawing owes, composes the tree and asks for the painting. Since only the regions that
have changed travel, a circle that moves costs the box of its widget and not the page. It is the
`feedback()` of the paper project (`src/ui/button.cpp`: *"the pressed state is immediate
feedback: it is what the user is waiting for"*), and it happens in four places: when the dial moves,
when `ui.focus` places the circle, on the lowering and on the raising of a button, and **when a key moves
a value** (0.179.11): the cursor of a grid, the page of a list, the number of a slider or
the day of a calendar said yes to the key and the screen did not move until the app presented on its
own, which is a page that looks dead.

**What a press does, on the other hand, is the app's**: the system only shows that the widget has
received the key. A page whose widgets have no `on_click` responds to the dial and says
nothing when pressed, and that is a mute app and not a system that does not respond. The sample app shows
it: every widget it gives to the dial writes what has been pressed on the bottom line.

### The page is a ring, and what is not seen is not a stop (0.156.1)

The traversal is **circular over the widgets of the page**: from the last one of the page you go to the
first and from the first to the last, and that is why there is no key that leaves the person anywhere —neither at the
beginning nor at the end of the page, which is what a loop that stopped at the ends would do—.
**The list of stops is the page's and not the tree's**: a widget whose frame falls
outside the parent is not there, and that is why the circle cannot go to a thing that is not seen. **The exception is
the cell of a grid** (0.157.0): the cells of a `ui.icon_grid` are stops even if they are
of another page of the widget, because **the page has to be able to follow the circle** —the cell where the dial falls
is placed by the grid when its `index` moves—. Without that, a page with more cells than
fit could never be walked beyond the first one.

**And the end of a page is not the end of the path** (0.179.4): the rows of a list of the other
pages are outside the frame too, but **one step beyond the last visible row turns the page** and the
circle goes to the first one of the new one —and one step back from the first one turns to the previous page with the
circle on its last row—. It is the same promise of the grid said for the rows, and it is what makes
a list with more rows than fit walkable with the keys and not only with the finger. On
the last page the key returns to the traversal and leaves the list, which is the ring of the page and not a
dead end (docs/90).

**A grid with the app's cells inside is a box and not a stop** (0.156.1, and it is a
fix asked for with the owner's words: *"it seems you can get out on the left and on the
right with the focus"*). The stops are the cells it carries, and the grid as its own stop was
a ghost where the circle could fall —the circle was the whole box of the grid, which the widget does not
paint, that is, it seemed that the focus had left the page— and from there the loop followed
the order of the tree and not the one of the page. A grid with the `items` of the widget itself **is**
a stop: there the cells are the widget's and `index` walks them.

**The pages of a grid are the grid's, and its foot is the paginator** (0.157.0, and the paginator since
0.175.0): `ui.icon_grid` leaves the cells of the other pages outside the frame and **paints the foot with the paginator of the
system** —the same drawing of `ui.dots` and of the foot of a list, the dots threaded on a rod with the page being
read bigger—, that is, **an app must not make any paginator**: the grid counts its cells, knows which
page each one is on and the rest is its own. What before was a band of two buttons and a number written by the app (0.154.1)
the owner had it removed: *"always use the UIControls that exist before making a new one"* (8/11). Until 0.175.0 the foot was the words `N / M` and two marks that wanted to look like
arrows —a third paginator drawn by hand inside this file— and the owner threw them out: *"what is the 1 / 2 that is under the
grid? use the Dots paginator … don't invent widgets or draw fake widgets"*.

**And the page is turned with the finger, from left to right or from right to left** (0.175.0): a finger that walks sideways
over the grid —forty pixels or more, twice the threshold of a tap— turns it to the next page if it goes to
the left and to the previous one if it goes to the right, and **the circle goes to the first cell of the new page**, which is what
makes the page follow it. The gesture is **one page per contact** and it is never a press: the cell where the finger is raised
is not selected. A grid that is on the last page does nothing if the finger goes to the left —it does not loop—, and an
app must not register any gesture: it is the widget and that is it (docs/30, docs/90).

**And the cursor is written by the system** (0.179.4): the page of a grid is the one of its `index`, and until 0.179.3 every
launcher had to write that number in the `on_focus` of **every** cell —one line per cell, and the app that
forgets has a page that never turns—. The circle is the system's and the focus arrives in a single place, that is, `index`
is set there, before the circle is painted: a cell of another page that takes the circle is a page that the
grid places again, and its foot says where you are without asking the app. A grid with the `items` of the widget
itself has no cells to follow: there `index` is the cursor and the arrows move it (docs/30, docs/90).

### `ui.list` with entries: rows that are widgets (0.104.0)

**A list of data is the short path and a list of entries is the complete one.** Until 0.103.0 a list could only
show what fits in three fields —`title`, `detail`, `subtitle`—; now the row can be **an app's widget**:

```lua
local list = ui.list(420, 180)
list.row_height = 56
local entry = ui.list_entry(420, 56)     -- the row: paper, separator, mark and focus
local words = ui.label(300, 44)          -- whatever is inside is the app's
words.text = 'row 1'
words:place(12, 6)
entry:add(words)
list:add(entry)                          -- and the list places it
```

- **`ui.list_entry(w, h)`** is the row: it paints the paper —or the ink when it is the `marked` one or the one that has the circle— and the
  **separator line**, and **it does not paint any word**. The content is what the app puts in it: a label, a row of
  two cells (`ui.panel(…, 'horizontal')`), a box with an image and a name.
- **The list places the entries of the page where it is**: `row_height` rules, and the foot of the pages is reserved on its own. The
  entries of the other pages are placed **outside the frame**, where the clipping does not compose them and the dial does not reach them.
- **The arrows turn the pages** the same as with data, and the app hears it in `on_page(self, page)`. The number of rows is
  the one of children when there are no `items`.
- **And the finger too, and the page is the list's and not the app's** (0.179.4): a sideways gesture turns the page and one
  step beyond the last visible row does too, with the circle placed on the first row of the new page. **The app must not
  read any gesture nor write any page**: until 0.179.3 the `about` had a `touch.gesture()` and a `kSlidePx`
  of its own to turn this list, and they were a half-made paginator inside an app (docs/30, docs/90).
- **The gesture is the list's where the finger fell, and the foot is at the bottom of the box** (0.183.2, the owner with the
  faces list in hand: *"the list does not paginate and at the end of the gesture the item under the finger stays selected"*, and *"the paginator has
  to be as low as possible in the widget"*). Three things of the system, not of the app:
  - **the page that turns is the one of the list where the contact began** and not the one of the widget that is under the finger on the
    row that has already walked enough —a hand that leaves the row it had touched is the normal case of a swipe—, which is the
    rule the bar and the page already followed: *"the event has to be received by the object that is under it when the action begins"*.
    **And a control inside the row is the row** (28/12/2026): a switch or a key that the app puts inside its `ui.list_entry` is
    two levels under the list, and a swipe that begins on it turns the page the same as one that begins on the paper;
  - **a gesture never ends in a tap**: a contact that has walked does not click on raising, and the contact that arrives
    **up to one hundred and fifty milliseconds** after a gesture does not either —it is the same finger or a panel that has split the
    contact in two, and the tap that falls in the middle is what was selecting the row and not the page—;
  - **and the contact lives as long as the screen lives**: the silence window the kernel waits before taking the finger as
    raised is **three scans of the chip that is there** (never less than thirty milliseconds), and the raising is said by the
    panel itself when it delivers a frame without points, instead of guessing it with a clock (docs/50).
- **A press is the widget's that received the finger, and it is let go when the finger leaves it** (0.183.3). A row is pressed
  on lowering and comes loose **when the finger leaves it**, not on raising it over another row: the raising went to the widget
  that was under the finger at that moment, and the row where the gesture had begun **stayed pressed on the screen** —the
  dark row under the finger after a swipe—. The cost does not change: sixty-four pixels of row, and not the sheet. And if the
  finger leaves the widget because the page is rebuilt, the raising lets them all go before closing the contact.
- **`items` and the entries coexist**: if the list has children, they are placed and the widget only paints the background and the
  foot; if it has none, the rows of data are painted as always. A list does not have to be migrated to start using
  entries.
- **Every entry is a dial stop** (it is a child, and the traversal goes down the tree), that is, a list of
  six rows has six stops in addition to the list itself (which is the one that turns the pages).

### `ui.icon_grid` with entries: cells that are widgets (0.105.0)

**The grid is a page with a lattice, and the cells were data.** Until 0.104.0 a cell could only be a
short word (`mark`) and a long one (`label`); now the cell can be **an app's widget**, and it is what a
real launcher asks for: an image with its name, a box of two cells, a thumbnail:

```lua
local grid = ui.icon_grid(500, 400)
grid.columns = 4
grid.scale = 2
local cell = ui.grid_entry(100, 100)      -- the cell: paper and focus
local box = ui.label(80, 40)              -- whatever is inside is the app's
box.text = 'A'
box:place(10, 10)
cell:add(box)
grid:add(cell)                            -- and the grid places it
```

- **`ui.grid_entry(w, h)`** is the cell: the same widget as `ui.list_entry` —paper, ink, `marked` and the circle— and
  **without the separator line**, because a lattice has no separated rows. **It does not paint any word**: the content is
  what the app puts in it.
- **Who says where each cell goes is the kernel**, with the same arithmetic as the painting and the finger: the grid gives it the
  box to the app (`icon_grid_cell`, inside the bridge) and the bridge puts the widget there with `canvas_resize` and
  `canvas_place`. A cell of a page where the grid is not **has no box**, and the bridge places it outside the frame, there
  where the clipping does not compose it and the dial does not reach it.
- **`items` and the entries coexist**, as in the list: if the grid has children, the cell is the child and the widget
  only paints **the paper of the page and the foot**; if it has none, the cells of data are painted as always. **The number
  of cells of a grid of entries is the one of children**, and with it the pages the foot says are counted.
- **The arrows walk the cells and the page follows the cursor**, the same as with data: there is nothing to do in the app —not
  even setting `index`, which the system writes where the circle arrives (0.179.4)— apart from hearing it in `on_page(self, page)`
  if it suits it.
- **Every cell is a dial stop** by the fact of being a child, like the entries of the list.

### `ui.list`: rows in pages, and never scroll (0.71.0)
**On ink there is no scrolling**: a scroll is a hundred small paintings and a page is a single one. That is why a
list **paginates**, and the foot says which page you are on.

- **`items` is a table of tables** (`{title=..., detail=..., subtitle=...}`) or **of strings**, which are the title.
  The rows are painted with the same painter as `ui.row` —a single painter, or the list and the row will diverge— and the
  `marked` row is inverted.
- **How many rows fit and how many pages come out is a single arithmetic**, and the question is answered by the kernel: the
  foot only exists if there is more than one page and, when it is there, it keeps its band and the rows are counted **anew**
  in what is left. A list that said "2 / 4" over the rows of the fifth page would be a list that lies.
- **The foot is the system paginator and goes below the last row** (0.174.2, the owner: *"in the bottom part have you put a
  pager? why does it take so much space and is seen so small? is this paginator the system's?"*). Yes it is, and now it is
  completely: the foot of a list and `ui.dots` are **a single drawing** —the balls of the paper project, the pole that
  threads them, the ball of the page being read full and bigger, the others as a ring and the three balls that will shrink
  when the pages do not fit— **with the same design ball in both** (0.176.0: before the list scaled it to the
  band and the same widget came out 20 pixels in a list of short rows, 24 under a grid and 25 inside a
  `ui.dots`), and not four dots of four pixels that were a second copy of the same idea and the small one. **The band no
  longer depends on the row**: they are the 37 of the design box plus the 4 of the line that closes the rows. **And the foot goes at the bottom
  of the box, as low as it can be** (0.183.2, the owner: *"the paginator has to be as low as possible in the widget
  to leave the maximum space for the entries of the list"*): 0.174.2 painted it **where the last row ended** —the air
  stayed between the rows and the foot, which read as a foot that takes half a page— and 0.183.2 puts it back at the bottom
  border, which is where a page ends. When the box is so narrow that the strip does not fit, the widget paints the number
  (`2 / 4`) and that is it (docs/30, docs/92).
- **`marked` is a row of the whole list** and the widget paints one page: a row of another page is not the
  selected one of this one, and the widget knows it (zero).
- **The dial arrows change the page** while the list has the focus and the app knows it through `on_page(self, page)`.
  The foot only shows the chevron of the side where there is something, and at the end of the traversal the key returns to the dial.
- **And the finger changes it the same** (0.179.4): a gesture of forty pixels turns to the previous page towards the left and to the
  next one towards the right (0.188.6: the finger drags the page, and until then it was the other way round). **Only the sides** (0.188.5, the owner: *"to turn the page I want right/left not
  up/down… remember the screen is turned, the touch is reading verticals where they are horizontals"*): the vertical gesture
  (0.179.51) has been removed, because with the screen turned it was the one that took away the sideways gesture. Up to forty
  pixels of dragging are forgiven, and past that margin the finger was really going up or down and asks for nothing. It is **one
  page per contact and never a press** —the row where the finger is raised is not selected—, and a list that is on the last page does nothing if
  the finger goes to the left: it does not loop. It is the same gesture of the grid and the same notice through `on_page`, that is,
  **an app must not read any gesture to turn a page**: the paginator is the widget's and the widget turns it itself
  (docs/30, docs/90).
- **The gesture begins at the widget and ends wherever it wants** (0.179.51): what makes a widget receive a gesture is **where the finger falls**,
  and that holds for the paginator the same as for a button —a slip that begins on a row of the list turns it even
  if the finger ends outside the widget and outside the list—. The zones that are not of any row (the foot with the balls, the
  margins of the box) are no stop for anything and a finger that falls there does not turn the page: the gesture has to be begun **on a
  row**.
- **The page never stays behind the circle** (0.179.4): the rows of the other pages are outside the frame and are not
  stops, that is, one step beyond the last visible row **is the page** —and the circle goes to the first one of the
  new one—, and one step back from the first one turns to the previous one with the circle on the last. On the last page the key returns
  to the dial and leaves the list.
- **There is no `visible` and no hidden widget**: the list has no children, but a table of data. A list made of
  `ui.row` widgets is possible, but then the rows that are not due would be drawn anyway and what should be
  done is another thing (docs/90).
- **A list that has to fill the page is placed with `weight = 1`** (0.174.3): the panel splits the place that is left and the
  box of the list reaches the bottom margin, that is, **more rows fit and it goes to another page less often**. A
  height measured by hand —`view.height` minus the lines of the header and a few rows of margin— is a guess that leaves
  paper below, and a list with more room than rows leaves that paper **inside** its box: what the panel gives
  with `weight` is the only height that is not wrong (docs/30, docs/90).

```lua
local l = ui.list(view.width - 32, 360)
l:place(16, 120)
l.row_height = 56
l.separator = true
l.items = {
  { title = 'Res',  detail = '1 033 B', subtitle = 'the sample files' },
  { title = 'Apps', detail = '48',      subtitle = 'the apps of this build' },
  { title = 'Data', detail = '4 096 B', subtitle = 'what the apps wrote' },
}
l.marked = 2
l.on_page = function(self, page) console.print('page ' .. page) end
ui.present()
```
### `ui.textbox` and the system keyboard (0.72.0)

**The cursor is the important half of a text box**, and here it is **the cell of the turned letter**: the letter under
the cursor is painted with the text and the block is its **inverted** rectangle —every level changed for its opposite—, which is the
same primitive with which the system turns the selected cell of a grid or the face of a pressed button (0.179.37). In a
two-tone box this is ink and paper, and in a box of greys **the shape of the letter is preserved**: a full block would cover it
and an outline would be a box drawn over another box. **At the end of the text, where there is no letter, the
block is the width of an `M`** and not the three-pixel bar of the first boxes (0.92.0, docs/90).

- **And the letter under it is always there** (0.179.37): before, the header stopped at the cursor and the rest began after
  it, that is, the letter of the cursor was only painted by the block —and half a blink was a box with a hole in the
  text—. Now it is painted with the text and the block turns it, and the off phase is the whole text and not a hole.
- **The text is a window**: if the line does not fit, the letters at the beginning fall until the cursor is
  on the screen. Without that, whoever writes at the end of a long word writes in a place that is not seen (docs/90).
- **A box is born without a block and the focus gives it one** (0.189.181, the owner: *"In a view there cannot be two cursors... the TextBox
  has a cursor while it has no focus! The cursor has to appear when the widget has the focus"*): the block is the focused box's and the
  system is the one that writes the field —`caret_start` when a box takes the focus, a finger or the band, and `caret_stop` when
  it loses it—, that is, **the second field of a form cannot show a cursor** and a page with two boxes has one and
  not two. An app that wants the block in a box that is not the focused one —a page that is read— says it itself (`caret = true`,
  as `fonts` does), and `readonly` keeps it (docs/30, docs/90).
- **The blinking is the system's** (0.92.0): while the box is the keyboard's, the kernel turns `box.caret` every
  six hundred milliseconds and paints the cursor cell again with a `du` —**the smallest part that can be asked of the
  screen**, one letter, and always at the minimum quality—; the app must not carry any clock nor call `present`
  to make the cursor blink. Writing a key turns the block visible again and restarts the counter.
- **And it stops blinking when nothing happens** (0.179.35): six blinks after the last thing that has moved it —a
  focus, a key— the block stays **on** until the next one. A cursor that blinks while someone reads is ink
  nobody has asked for and, on this panel, a mark that grows: every `du` leaves five sixteenths of what it finds
  (docs/50, docs/90).
- **`mask`** draws a dot per letter: it is the same frame with the dots in the place of the letters, and therefore the
  cursor falls where it would fall and the width of what has been written is not filtered.
- **`cursor` is how many bytes there are before the cursor**, not a letter: a letter can take two bytes.
- **And the right of the box is a button that empties it** (0.184.0, the owner: *"add to the TextBox widget a UIButton without borders
  at the far right with a black X (erases the content of the TextBox buffer if pressed)"*). It is a box without border with
  the cross of a remote, **of the height of a line of the face**, at the right end of the inside of the frame, and **it takes its
  room from the text**: a long line is clipped where the cross begins and never passes under it —a letter under a
  remote is a letter nobody reads—. Putting the finger on it **empties the `text`, sets the `cursor` to zero, gives the focus
  to the box and opens the band** (the edit mode), and the app hears it in `on_change(self, '')` **before the band arrives**: opening the
  band changes the size of the view, and an app that has its own copy of the words makes the page again from
  that copy —the clock note came back with the text that had just been erased because the app remade the page first and
  knew the empty text afterwards (measured in the emulator, and
  `test_the_cross_of_a_text_box_empties_it_and_tells_the_app_first` holds it)—. **In a single-line box the cross is always
  there, also while writing** (the owner: *"Does the "X" button of the text box work? I tap it and it doesn't erase the content!"*): before
  it was hidden on entering the edit mode —the owner himself had asked for it, *"it is not possible to press it when it is in edit
  mode, so better hide it in that mode"*, because the finger could not press it— and what a person who was writing a name and
  then pressed where the cross was saw is a remote that does nothing. Now the drawing and the finger ask the same two fields and the
  cross is pressed in both modes, that is, hiding it has no reason; **the window of the text already stops where the cross begins**,
  and therefore there is no letter under the button. The edit mode is the field **`editing`** —and not the `focused`, which a page that is
  made again leaves false while the new box is the one being written—. **A box of several lines keeps the previous rule** and
  hides the cross while writing: a document erased with a finger and with no way back is not a button that should be offered, and
  there the `gc16` of one pass takes it away —the fast pass of this panel paints and does not clean, and the frame that takes it away asks for a
  clean pass of the box and that is it, which `test_the_cross_of_a_text_box_goes_away_with_the_clean_pass` holds—. **A box
  where it does not fit (a frame of less than ten pixels per side) carries no button and the text keeps all of the inside.**
- **A key asks for the letter and the cursor, and not the box** (the owner: *"is the whole box redrawn at every key?? only
  the affected part should be redrawn (the new letter and the cursor, no?)"*). The system knows where the cursor block was on the
  screen —the last painting put it there— and the letter falls in that same cell, that is, a key marks **the three
  cells from one before the cursor to one after**: the new letter, the block that falls in the next cell and the cell that
  a backspace takes away. In the map search a key asked for the whole box, `346x40`, and now it asks for about forty
  pixels of its line —`paint 20,71 40x18` instead of `paint 114,14 346x40`—. **The whole box is marked when these
  three cells would be a lie**: a letter written at the front of text moves all that text one cell to the right, and a
  window with the cursor on the last cell takes the front of the words to the next letter. A box of several lines
  marks the row of the cursor and the two that one letter can touch, for the same reason (docs/30, docs/50).
- **`keyboard` is the alphabet the box wants** (0.91.0): `'alpha'` by default and `'numeric'` for digits. The system
  reads it when the box takes the focus, and `kb:show('numeric')` also writes it in the box. **Whether there is a band or not is decided
  by the system** (0.189.118): a text box is for writing in and the finger makes the band come out; what is not written is
  `readonly`, which is the word that says it and which also keeps the cursor. The third value of 0.91.0, `false`, said the
  same as `readonly` hiding the cursor, and it does nothing any more.

**The keyboard is not a widget, it is the system's, and since 0.91.0 it follows the focus.** It is a **band** that the kernel
paints at the bottom of the view, over the page already composed, and that **takes the finger and the dial before the widgets of the
page**. **When a text box that takes keys receives the focus, the band comes out and the box becomes the target; when
the focus goes to a button, to a card or to the empty page, the band closes** (docs/30, docs/90). **And with the finger,
the band arrives when the contact ends and not when it falls** (0.179.35): the band changes the height of the page, that is,
opening it with the finger on top is spoiling the gesture that was beginning right there —a text box that has to be able to be
walked with the finger cannot lose the page at the moment of touching it—. A tap brings the band there; a finger that walks
displaces the text there (docs/30, docs/90).

**Since 0.93.0 the keyboard is a class with a common parent.** `Keyboard` has the band, the finger, the dial, the block of the
selected key and the face; each child (`QwertyKeyboard`, `AzertyKeyboard`, and since 0.189.21 `SerialKeyboard`) only
says its id, its rows and, if it is the cable one, that it draws nothing. The app changes nothing: `ui.keyboard()` and the
same calls speak with the child the system has chosen. It is chosen in
the console with **`cfg keyboard qwerty`**, **`cfg keyboard azerty`** or **`cfg keyboard serial`** —`cfg keyboard` gives the list—, the choice is saved
in the NVS and the boot puts it back. A new keyboard is one more child and one row in the list, not another band
(docs/70, docs/90).

**The third is the cable** (0.189.21): `serial` paints no band —`kb:height()` is **zero** and `ui.caps()` does not go down— and what
it does when a box that takes keys asks for it (`kb:show()`, or a finger on the box) is **claim the serial port** as
`serial.claim()` does: the system stops writing to it and **every byte that arrives through the port enters the focused box** through the
same door as the band keys (that is, `on_change` sees it and the prompt does not). `\r` and `\n` are the `Enter`, `8` and
`127` the erase key and **any byte that is not ASCII is discarded** (the door of the key only takes one letter below
127). When the box loses the focus —`kb:hide()`, or a finger outside— the port **returns to the system** and the keyboard only gives
what it took: an app that had claimed the port for itself keeps it. If the port was already someone else's, `show`
fails and the band is not there (docs/30, docs/50, docs/90).

**And who reads the cable is not who writes to it** (0.199.2, the owner: *"Fix the Serie keyboard that doesn't work well... I can't write
calmly"*): the handover silences the **writers** of the system and that is it —`serial::console()` is `nullptr` while the port is ceded—,
and the reader of the turn asks for the port with **`serial::port()`**, which gives it whoever it belongs to. With the console for both
things, the focused box was left without any key: the port was ceded, `console()` answered `nullptr`, `serve_once`
came out and **nobody read the cable**. And while the cable keyboard is up what arrives **does not pass through the line editor
of the terminal** —the letter would go to the line of the prompt, which is not where the person writes—: the bytes go straight to `feed`, which is
the one that gives them to the focused box. And the name with which the port was taken **is saved** so that it returns it and not whoever
is in front when the box closes (docs/30, docs/50).

| Call | What it does |
|---|---|
| `kb.target = box` | The box where it writes. The system moves it to the box that takes the focus; the app can write it before a `kb:show` |
| `kb:show('alpha')` · `kb:show('numeric')` | The band comes out for the target, with the set that is asked for. **It requires a live text box that takes keys**: without a target, with an object that is not a box, or with `readonly`, it returns `nil, E_INVAL` |
| `kb:hide()` | The band goes away (and it goes away on its own when the app ends). **It does not erase the target**: a box that still takes keys opens it again when the finger comes back; for it not to do so, `box.readonly = true` |
| `kb:height()` | **The band it takes** —256 on the Paper since 0.107.0, four rows of 64—, which since 0.84.0 no longer has to be subtracted from anything: it is what is asked to paint a bar of one's own just above it |
| `kb:visible()` | Whether it is on the screen |

**And what a page says of the band is that page's** (1.1.83, the owner: *«the handwrite keyboard does not emit keys? the Editor
app does not compose texts with this keyboard»*): `kb.learning`, `kb.write` and `kb.teach`, with the drawing half done and the
candidates of the foot, **are put back when the band goes down** —`kb:hide()`, the end of the app, the next page—. The band is
one object of the system and it outlives the page, and the page that came next had not said any of it: the Editor opened after the
training page —which learns, and says so— learned the drawings of the person and typed none of them (docs/30, docs/90).

**The app's view is what is left over the band** (0.84.0). `ui.caps().height` and `ui.height()` say **636 and not 892**
while the keyboard is on the screen, and the app receives **`on_resize(width, height)`** when the band comes out and when it goes —the same hook
of a view that changes size or turns—, that is, a page that is made from `ui.caps()` is already right and does not have to
subtract anything. The canvas below is not asked for again (it does not cost a byte: the band is painted over its last 256
pixels), and `ui.canvas().height` still says the height of the canvas for whoever needs the physical size.

```lua
local kb = ui.keyboard()
kb.target = box             -- the system does it too when the finger falls there
kb:show('alpha')            -- the band first (or the finger, since 0.91.0)
local view = ui.caps()      -- and the view is already what is left: 656
local page = ui.panel(view.width, view.height, 'vertical')

function on_resize(width, height)   -- the band has come or has gone
  page:resize(width, height)
  ui.present()
end
```

- **The app does not send any key**: every key arrives at the box it has named, the box writes the field and right away
  warns with `on_change(self, text)`. The **13** is not a letter: it is the `OK`, and the box says `on_enter(self)` and does not
  touch the text.
- **And the 13 of a single-line box ends the edition and lowers the band** (1.1.42, the owner: *"the map's text box cannot be
  used... I write and <enter> doesn't seem to do anything"*): while the band is on top **the app receives no turn** —it is the pause
  the owner asked for—, that is, an `on_enter` that left the band up left what the app had saved **without any turn
  to do anything with it**: the map search only ran when a finger closed the band by chance. The 13, then, says `on_enter`,
  removes the focus and the `editing` of the box, forgets the destination of the band and lowers it: the page recovers its height and the next turn
  is the app's (docs/30, docs/50, docs/90). The case `test_the_enter_of_a_box_of_one_line_tells_the_app` measures it with
  an app that counts its turns.
- **And `on_enter` can say that it keeps the band** (1.1.43): if the hook **returns `true`**, the system does nothing else —the box
  keeps the focus, the `editing`, the destination of the band and its keys— and what comes next is written by the app. It is what
  the Bluetooth keyboard page (`btkbd`) does, which sends the enter to the other device, empties the box and **goes on writing into it**:
  with the rule of 1.1.42 the first enter took the keys away from it. A hook that is not there, that returns nothing or that returns a false
  leaves the system rule, which is the one above; `test_the_enter_of_a_box_can_keep_the_band_when_the_app_says_so` measures it with
  two letters and two enters.
  **And on the cable keyboard**, which has no band on the screen, the same means that the span of bytes ends where the edition ends: a
  paste of two lines in a box that closes the edition at the first `\r` has nowhere to put the second one, and the kernel says so in the
  registry instead of making it disappear in silence (docs/30, docs/50, docs/90).
- **The focus of the page and the one of the keyboard are the same when there is a finger** (0.91.0): a finger on a box
  focuses it (`focused`) and gives it the keyboard; a finger on a button focuses the button and closes the band; a finger outside any
  widget removes the focus, closes the band and forgets the target. **Text boxes are a target of the finger and not of the dial**:
  the dial does not walk them, and the band that is already on the screen is the one that takes the keys. On a board without a finger, the app opens
  the band with `kb:show()`.
- **A band is not opened without a box** (0.91.0): `kb:show` without a target, or with a box that says
  `readonly`, is `E_INVAL`; a box with `readonly` does not open the band when the finger falls on it either. What
  the finger does on a read-only box is put the cursor there and let it be displaced if it has `on_swipe`.
- **The dial arrows walk the keys** and the centre presses the one that is there: a board of three keys can write as well.
  The traversal goes **through the keys that are seen**, in the order in which they are painted, and not through a grid of
  empty cells (0.83.0).
- **The key where you are is inverted** and the rest are letters and that is it: since 0.83.0 the keyboard does not draw any button, and
  what says "this is the one you are pressing" is the block of ink.
- **The letters are a real typeface** (0.85.0): `DejaVu Sans Bold` of `/fonts`, drawn with
  `font::load_ttf`, and the 5 × 7 face of the system only when the disc does not carry `/fonts`. The alpha set is a staggered QWERTY
  —the row of the `a` goes half a key further to the right than the one of the `q`— with the **space bar** in its place,
  the **shift** key (`MAY`) at the left of the `z` and the **backspace** one at the right of the `m`. The keys
  that are not letters are drawn with the sign and not with the word: the **pentagon with a cross inside** to erase
  (0.107.0), ↵ for the enter, and the word `space` for the bar.
- **The two drawn symbols are a single piece and are centred** (0.109.0): the stroke of a diagonal is drawn
  **centred on its line** —before every step put the block of the stroke at the corner, and the cross of the backspace came out half a
  stroke to the right and touched the side of the pentagon—, the cross is measured from the **body** of the pentagon and not from the
  box, and the bar of the enter **reaches the stroke that goes down**, with the tip at the left end; before the bar ended
  `head` pixels before the stroke and the key was seen as two segments with a hole. The symbol is **three fifths of
  the height of the key** (38 pixels in a key of 64): with two fifths, twenty-five, the pentagon and the cross touch.
- **The key is 64 pixels tall and the letter occupies the height of the key** (0.107.0): before they were 44 and the letter
  stayed at two body steps —eighteen pixels in a band of one hundred and seventy-six—, and the owner said it as it is seen on the
  screen: *"the keyboard has to be taller and with bigger keys and letters, they can hardly be pressed"*. This panel
  reads a finger at about six pixels per millimetre, that is, 64 is a little more than a centimetre, the smallest a
  thumb presses without looking. **The band never goes over two fifths of the view** and, on a small screen, it shrinks itself
  (minimum 32); the ceiling of the letter is **5 steps**, which is what fits in the ninety-six-pixel block of the glyph of four
  samples.
- **Every letter is painted at double size and every pixel of the key is decided by four samples** (0.85.0, 0.179.36):
  the face gives curves and the block of the glyph is double size, that is, the diagonal of an `x` is decided with four
  samples and not with a pixel scale. **And what reaches the screen is two levels and not four** (0.179.36): the ink
  of the key or its paper, and nothing in between —`the keyboard uses basic black and white so that it can be painted and erased
  fast`—. The file is **8.5 KB** of the extra memory and it is held while the band is on the screen.
- **`MAY` is a lock and not a shift** (0.85.0): pressed, all the letters are painted in upper case and the key stays
  turned; **it stays like that until it is pressed again**. A letter does not deactivate it —a one-letter shift is the one of a
  phone, and a page that is written with the dial wants the mode where the person has put it—.
- **Pressing a letter does not repaint the band** (0.85.0, and since 0.179.36 not with the finger either): what changes is the box,
  and the drawing of the keyboard is only made again when the lock changes, the alphabet, or when the page passes over
  the band (`ui.clear`, a rectangle or a pixel): the band lives on the canvas and the system puts it back at the next
  `present`. **The finger writes and does not move the dial block**: the block is the pointer of the dial and the finger is its own pointer,
  that is, a key pressed with the finger does not change a single pixel of the band —before it moved the block two cells for every
  written letter, and that was a `gld16` of four hundred and fifty milliseconds per letter— (docs/50, docs/90).
  **And the change of case or alphabet does not wait for the app**: it is a painting that the kernel does itself at the turn of the key,
  because an app that only waits never presents (docs/30, docs/50).
- **The band makes four rows in both sets** (0.83.0): a change of set changes the keys and not the height, or the
  page that has been placed on top would move when pressing the `123`.
- **The band is painted with `gld16` and not with `du`** (0.83.0, 0.179.36): a new set puts ink where the letters of the
  old one were, and a fast update leaves the old ones half erased —two keyboards in the same band, which is what was
  seen on the bench when changing set—. The `du` costs one hundred and twenty milliseconds but **leaves five sixteenths** of what it
  finds, that is, it does not erase; `gld16` leaves two, lands at the level and **makes no flash**, and it is the fastest
  of the three that erase (`gl16` and `gc16` are the other two, and the two blink) (docs/50, docs/90).
- **And only what has changed is sent to the screen** (0.83.1): the band is painted on the canvas at every `present` because it is the
  top layer, but a letter, a space or a backspace **do not change any pixel of it** and do not mark any. The block of the
  key that moves is two cells, and the change of set or case is the whole band. Without that the keyboard
  **blinked every six hundred milliseconds**, which was how long the app writing in it took to make the
  cursor of its box blink; since 0.92.0 the blinking is the system's (docs/50, docs/90).

- **A page that is typed on has to paint what has been typed, and with a quality that cleans** (0.84.1). A `du`
  leaves **five sixteenths** of what was there —that is the point of the fast mode and what makes the page be seen as a
  page of ink— and in a text box that is the letters of the previous key below the new ones, which is what
  was seen in a page that was typed on with five keys. What an app that writes does is `ui.present('gl16')` in its `on_change`
  —a clean with a flash— and leave the `du` for the cursor, which is a block and the next key cleans it.
  **An app that does not present paints nothing**: the box keeps the text and the screen does not find out until the next
  `present`, that is, a keyboard that "does not work" can be a page that is never painted again.

```lua
local box = ui.textbox(view.width - 32, 56)
box.scale = 3
box.cursor = 0
box.on_change = function(self, text)
  console.print('now "' .. text .. '"')
  ui.present('gl16')                -- the text goes to the glass, and clean
end

local kb = ui.keyboard()
kb.target = box
kb:show('alpha')
view = ui.caps()                  -- and what the page has is what is left: 656 (0.84.0)
ui.present()
```

A box, the keyboard, the cursor that blinks and what the `on_enter` says are the whole page.
### `ui.dialog`: a card and two doors (0.73.0)

**A dialog is an opaque card over the page** —the three-pixel frame is what says that it is on top and not a
part of the page— with a title, a **message that wraps in lines** and two doors.

- **The message is not clipped with `...`**: a card that says half a question is a card that nobody can
  answer. The lines break where they fit (at the last space that fits) and the space that is left above the doors is
  what decides how many there are — six at most (docs/90).
- **`emphasis` says which door is the default one** and it is inverted (ink with the words on paper); **`choice` says where
  the dial is** and it carries the ring. Two signals because on this screen there is no colour to say "this is the good one".
- **The arrows walk the two doors** and the centre presses the one that is there: `on_accept(self)` or `on_cancel(self)`.
- **The finger chooses the door it touches**, not the one that had the ring: the geometry of the doors is a single one and it is asked
  by the drawing and by the finger (docs/90).
- **Closing the card is the app's**, with the rule of the old one: read the action, close and then execute it —that way an
  action can restart the board without the card on top (`OLD/PaperOS/src/ui/modal.h:44`).
- A narrow card puts **a single door** across the whole width; the one it is called is the `accept`.

```lua
local card = ui.dialog(380, 260)
card:place(80, 200)
card.title = 'Delete?'
card.text = 'This card deletes every note you wrote and there is no way back'
card.note = 'Only yours'
card.accept = 'Delete'
card.cancel = 'Keep'
card.emphasis = 1                       -- cancel is the default one
card.on_accept = function(self) console.print('deleted') end
card.on_cancel = function(self) console.print('kept') end
ui.present()
```

A card and that is enough is what is needed to try the dialog with the dial and with the finger: `ui.dialog` returns the door
the user has chosen, or `nil` if they have closed it.

- **The message has the room that is left inside the card and not the one of the page** (0.171.0): until 0.170.2
  the line count mixed the row of the text —measured inside the card— with the row of the doors
  —measured inside the page—, and a card that was not in the first row of the screen was left with **zero
  lines of message** and only showed the title. It was found with the `wipe` card on the emulator
  (9/11) and now the room is measured inside the card, which is what the drawing had always meant
  (docs/30, docs/90).
- **A card over the page takes the dial, the finger and the centre, and gives them back when it goes** (0.172.0 and
  0.172.1): while a `ui.dialog` is alive, **the only stops of the traversal are the card and what is
  inside it**, that is, an arrow or the centre cannot fall on a widget of the page behind and a
  person cannot answer without wanting a question they have not read. The widget that had the ring loses it
  (and the app hears it in `on_focus(self, false)`, 0.173.1) and the card takes it; **when the card goes away, the ring
  returns to that widget** in the same `present` that closes the card, that is, an app must not call
  `ui.focus(card)` nor give the focus back by hand —the only thing it has to do is close the card when it receives the
  answer—. **And a finger that falls outside the card is its cancel**: the tap does not reach the page
  behind, and the contact is spent, because the finger that has closed a question must not press the button that was
  below it (0.173.1). **An open `ui.menu` and the dropdown of a `ui.menu_bar` are cards too** (0.192.39, the owner:
  *"If a contextual menu is unfolded there are only its options and outside the menu … It closes like the virtual keyboard or
  a modal: touching outside"*): while one is open, the path of the finger only sees the card, and a finger that falls outside **calls
  the app's `on_cancel` and then the system folds the menu** —a `ui.menu` is released and a dropdown sets `open = 0`—, that is,
  the app has to do two things and that is it: say `menu.on_cancel = function(self) self:release(); menu = nil end` and not
  open it again while the variable is not `nil`. A `ui.month` is not a card and does not have this rule (docs/30,
  docs/90).
- **And the card has no pixels of its own, that is, the hole it leaves has to be painted again** (0.173.2 and
  0.173.3): a card without a buffer paints its ink **inside the pixels of the page**, and nobody keeps a
  copy of what was below. When the app lets it go, the frame is left **owed to the page**, and who pays for it
  depends on a single thing: **whether the view has an `on_draw`**.
  - **With `on_draw`, the hole is painted by the app** (0.173.3): the `present` calls the drawing of the view **clipped to
    that frame**, and what the app paints there is the page as it wants it, **primitives included**. The system **does not
    put paper there**: doing so would be painting paper over a page that someone else repaints right away, and the frame would be
    painted twice —a wash of `gl16` and the drawing of the app on top, two passes of ink for a single
    hole—. It is the preferred path and what having an `on_draw` on the view means.
  - **Without `on_draw`, the hole is paper** (0.173.2): the system **fills the frame with the paper of the page**
    —the level of the app's last `ui.clear`, and white if it has not done any— and **asks every widget that was
    inside it to paint itself again**, with its own buffer or without. The frame is drawn **with the radius of the
    card** (twelve pixels), because the rounded corners are the page's and not the card's. A page of
    cards, buttons, labels and canvases comes back whole on its own —the `wipe` case—; **what has been painted with
    primitives** (`ui.text`, `ui.rect`, `ui.line`…) **is lost**, because a primitive is not a widget and does not know how to
    draw itself.
  - **The recipe**: an app that paints its page by hand sets `ui.root().on_draw` and **does not have to do anything else** when
    a card goes away —the system asks it for the frame and that is it—. The editor did it by hand (`ui.clear` and painting
    everything again when the card closed); with `on_draw` this is the same function it already has (docs/30, docs/90).
- **A page that an app raises like a question is a card with `modal = true`** (0.192.40): a `ui.panel` that covers the
  screen —with its own paper (a `ui.label` of background), its title and its doors— is a card in everything but its name, and the
  field `modal = true` says so. **While it is on top, the finger only sees the card** and the page behind does not respond —which is what
  keeps a button of the question from pressing the row under it—, and **the cursor of a box falls silent** (a painting of one cell under
  a card is a painting nobody sees). A card of the system over it —a `ui.menu`, a `ui.dialog`, the dropdown of a bar— **is
  the one that answers**. **A finger outside the app's card is its `on_cancel`** when the card also says
  `focusable = true` —the rule of the cards of the system looks for the card among the stops of the walk, and a canvas is
  not one of them unless it says so— and the app closes it there (docs/30, docs/50, docs/90).

### `ui.sparkline`, `ui.chart` and `ui.pie`: the shape of some numbers (0.74.0, and the chart at 0.189.144)

- **`ui.sparkline`**: a bar per sample, the oldest on the left, and **the height against the peak of the window** and not
  against a fixed maximum —the shape reads the same with a scale of ten as with one of ten thousand, and that is what is
  asked of a sparkline—. A sample that is not zero **always shows a pixel**: one per cent in a chart of forty
  is less than a pixel, and a bar of nothing reads as a zero.
- **`top` is the second series and it is drawn empty**: when the two data are parts of a same total (awake time and
  asleep time of an interval), the bottom one is solid and the top one only its border, and the proportion is seen before
  reading any number. It is what the old one learned in `sparkline.h`.
- **`ui.pie`**: four slices at most, the angles of their sum, and **the pie starts at twelve and turns to the
  right**. The tones are `color`, `color+4`, `color+8` and `color+12` (cut at 15): the app can compute them the same for the
  legend, and that is why the widget returns no colour number.
- **And every slice is clipped at 65535** (0.192.36): a bigger value is not an error, it is a ceiling, and a pie that receives
  **microseconds** —what the kernel measures— goes past it at once, that is, the slices that are not equal come out
  equal. What has to travel is the small **proportion** (tenths of a point, for example) and the real number, in the legend, which
  is what `stats` did when it showed three slices of the same colour.
- **`ui.chart` is the chart that says the numbers and the time** (0.189.144): the sparkline is the shape of some samples and says no
  number; a page that has to answer *"how much, and when"* —the battery of the last hours, the temperature of a day— wants
  the two tips of the scale written on the left and the time of the two tips of the window written below. **The scale is
  the window's** (a 96 % that goes down to 92 % in six hours is a straight line under a scale from zero to a hundred) and **the air
  of a point above and below does not cross the physical range**, which is what the app says with `min`/`max`: a full battery still
  says 100.
- **And the window is the app's, not the widget's**: the widget draws the samples it is given, with the time of each one. A
  window of an hour, of six or of a day is a decision of the page —how many samples pass and which ones—, and what the widget
  does is say them with an honest scale. **The minutes have to go up**: a clock that goes backwards is a series without a time
  line, and what the page has to do is give it the minutes in negative and let the axis say `no clock` (docs/60).
- **And the hole is said**: six lost samples —the board off, the alarm that has not arrived— are a hole in the record, and the
  line stops there. Joining the two sides with a straight segment would say that the level went smoothly from one value to the other,
  and nobody has measured that.
- **The three are for looking only**: they are not focusable and have no state. A chart is not pressed, and what changes is the
  data, which the app puts there.
- **And the window can stay still** (0.192.50, the owner: *"if the graph fills it keeps moving to the right (scroll)"*): with
  `span`, the left of the chart is **the last sample minus that span** and it does not move when a new one arrives —the new one enters by the
  right and the oldest leaves by the left—, and the ones that are already outside the window are not drawn. Without `span` what the curve does is
  rescale at every sample, which is the usual drawing and what a page that only shows a record wants. A page that
  samples, on the other hand, wants to see the movement: `apps/stats` puts **half an hour** there (one hundred and eighty-one samples of ten seconds, with the
  history in its session and a `tick` that takes one when the tab is not on the screen, 0.192.60) and **no longer needs the `span`**: the
  window is clipped by the history it has, that is, what is seen is always the last real half hour and the curve walks by itself
  when it fills (docs/30, docs/90).
- **And four more fields, which `Meteo` asked for** (0.189.169): `decimals` (0, 1 or 2; **the value arrives multiplied** by the
  power of ten, that is, a thermometer gives hundredths with `decimals = 1` and the number of the band comes out `22.5`), `left` and
  `right` (**the two texts of the axis are the app's**, because a window of a day says an hour and the one of a quarter says a date, and
  that a widget that only receives minutes cannot know) and `gap` (the minutes of hole; **`0` means "no hole
  possible"**, which is what a series the app has already thinned asks for, because two points separated by their own sampling are not
  a hole in the record). Without saying any, the drawing is the one of 0.189.144: zero decimals, the time the widget computes and a
  hole of sixty minutes. **And the sign of a number that does not reach unity is preserved** (0.189.174): the integer division
  of a value between −1 and 0 gives a zero without a sign, that is, a guide of `-0.5` was written `0.5` —the colour of the guide is not
  the number, and a temperature chart that crosses zero said half a truth—.
- **The numbers of the band are measured by the widget and not by the file**: the band is the widest number of the three plus the span of
  guide that comes out of the frame, and the number is the top one (the `max`), that is, a page that wants to put another drawing at the
  side —the humidity bars of `Meteo`— counts its band with the same number and the same face, and the two
  charts share the left margin and the time axis.
- **A chart does not compare its table**: two Lua tables are never the same, so assigning `samples` or
  `slices` is always a repaint. It is what an app that has just measured something wants.

```lua
local chart = ui.chart(500, 300)
chart.values = { 96, 95, 95, 94 }
chart.times  = { 540, 570, 600, 630 }   -- the minute of the day; negative if the board has no clock
chart.suffix = '%'
chart.gap = 180                         -- six lost samples are a hole; 0 = there are none
chart:place(20, 140)

local spark = ui.sparkline(300, 60)
spark.samples = { 12, 18, 9, 24, 20, 31, 28, 33 }
spark:place(20, 100)

local pie = ui.pie(160, 160)
pie.slices = { 5, 3, 2 }
pie:place(20, 200)
ui.present()
```

### `ui.month`: the calendar (0.75.0)

- **Seven columns and six weeks always**: a month that begins on Sunday needs six, and a row that appears in
  March and disappears in April moves everything that is under the calendar.
- **The names of the days are put by the app** (`weekdays`, seven strings): how a Tuesday is called is a language, and the language
  is not the kernel's. The week begins on **Monday**.
- **Which day of the week the 1st falls on and how many days the month has are known by the kernel** (`kernel/calendar.h`, and the leap rule a single time in
  `hal::is_leap_year`): the dial stops on the last day of the month because it asks the same
  function (docs/50, docs/60).
- **Two signals, and the top one follows the keyboard**: the day where you are is **inverted** and today's carries **a ring**; on this
  screen there is no colour for two things. **And the inversion is the cursor and is only drawn while the keys are used** (0.190.275,
  the owner: *"Use the black box for the keyboard focus (this T5S3 model doesn't have one)"*): the rule is the one of the other widgets
  —`g_ui_ring_shown`, which is false until a real key arrives and falls again with the first finger—, that is, on a board
  of a single button and no arrows, like the T5 E-Paper S3 Pro, what stays on the screen is **only the ring of today**, which is the signal that
  does not lie. The finger does not walk: it chooses, and that is why it does not need any cursor. **And the ring goes inwards, not at the border** (0.190.274, the owner: *"How would you
  mark today's day in the calendar?"*):
  it was a one-pixel frame one pixel inside the cell, and with cells of seventy-one pixels the frames of two neighbours stay two
  pixels from each other —that is, the eye read it as a **grid line** and not as "today"—. Now it is **a ring of two
  pixels, four pixels inwards and with rounded corners** (radius eight, the one of the system card), which is what the
  paper calendar did (`c.inset(6)`) with the ink of this screen: the
  shape is different from the other two (the cell of the selected one is full, the dot of the appointments is a disc) and leaves a pixel of air
  over the dot. **Over the selected cell the ring is drawn in paper**, like the number and the dot, because a mark of ink
  over ink is not there.
- **The days with something carry a dot** (`marks`, 0.189.171): the app says which ones and the drawing turns them into a
  dot under the number, which is what the paper calendar does. It goes in the tone of the paper when the cell is the selected one, because
  otherwise the dot would disappear under the ink. The widget knows nothing about what "something" is: that is the app's
  (`Agenda` puts the days with events there).
- **And the dot is a disc, not a crumb** (0.190.270, the owner: *"it doesn't mark the days with appointments with a filled black circle
  under the numbers like the previous one did"*): nine pixels of diameter —the weight of the eight of the paper, which there was a square
  because *"at eight pixels a circle drawn by hand is a square with the corners bitten off"*—, centred under the number and with
  six pixels of air. The number and the dot are treated as **a block that is centred in the cell**, and the room of the dot is
  discounted in all cells the same so that all the numbers fall on the same line even if the month has only one of
  them; a cell too low for the block does not draw the dot and never leaves the number displaced.
- **The arrows walk the days** and the centre chooses one with `on_pick(self, day)`; **a finger chooses the day where it is**, with
  the same cells as the drawing.

```lua
local grid = ui.month(300, 300)
grid.year = 2026
grid.month = 11
grid.selected = 3
grid.today = 5
grid.weekdays = { 'dl', 'dt', 'dc', 'dj', 'dv', 'ds', 'dg' }
grid.marks = { 3, 18, 24 }
grid.on_pick = function(self, day) console.print('day ' .. day) end
ui.present()
```

### `ui.menu`: the contextual menu (0.76.0)

It is the widget that comes out **over the page when a person asks what can be done with a thing**. The app creates it, tells it
the options and places it where it wants —normally where the finger is, and that is why it is contextual—, and the rest is the system's.

- **The options are words and not icons**: a word says what it does and does not have to be guessed. And **it does not carry any
  "Close" row**: the finger outside the card and the back key are already the exit, and a "Close" row in a menu of three is
  the fourth option.
- **An option the app cannot do now is hidden and not shown dead** (`hidden`): this screen has two tones and there is no
  way of drawing a disabled row that is distinguished from an active one, and a row that seems to do something and does
  none is worse than not having it. A hidden option **occupies no place, cannot be touched and the dial does not pass through it**.
- **An option per box, and one column before the next**: a menu of four in a wide card are two columns
  of two, and the columns are split whole. **No box is less than 52 pixels tall** —the minimum this
  system allows itself for anything that has to be touched with the finger— and the boxes **grow** until they fill the card: three
  options in a tall card are three tall doors.
- **The row is a line of words and not a key** (0.177.0): the word written on the paper of the card, and **the
  row where the dial is, a band of ink from end to end with the word turned** —the contextual menu of the paper project,
  `MenuBar::draw()`, and not a stack of keys with the face raised four pixels and a shadow below— (docs/92).
- **Two signals, as in the calendar**: the row of the dial is the band of ink, and the option of `primary` carries **a one-pixel
  hairline**, which is all that is left of the three-pixel frame of a key. The row of the dial carries none, because the band already
  says everything.
- **`tag`** is a short word **at the end of the row**, on the right ("sys" for a system app, "lua" for a
  script), and it goes in the `dim` tone, because what a person reads is the label.
- **The arrows walk the options that are on the card** (the hidden ones it skips) and **the centre chooses one** with
  `on_pick(self, index)`, where `index` is the number of the option inside `items`. **A finger chooses the box it presses**, not the
  one that had the ring. **Closing the menu is the app's**: the usual rule, read the action, close and then do it.
- **A page that an app raises like a question is a card with `modal = true`** (0.192.40): `ui.panel` that covers the screen,
  with its paper (a `ui.label` of background), the title, its doors and `card.modal = true`. While it is on top, **the finger only
  sees the card** and the page behind does not respond —which is what keeps a button of the question from ending up pressing the row that is
  below— and **the cursor of a box falls silent**. A card of the system (a `ui.menu`, a `ui.dialog`, a dropdown) that is
  over it **rules itself**. A finger outside the app's card reaches its `on_cancel(self)` when the card also says
  `focusable = true` (a canvas is a stop of the walk only then), and the app closes it there (docs/30, docs/90).
- **And the finger outside closes it by the system** (0.192.39): while the menu is open, **the page behind does not see the finger** —
  an unfolded menu is not a layer that can be crossed, and what is left below is not an answer to anything—. A contact
  that falls outside the box calls your `on_cancel(self)` and then **releases the menu** (if you have not done it before), that is,
  the app has to do exactly two things:
  ```lua
  menu.on_cancel = function(self)
    self:release()
    menu = nil          -- without this, the `if menu ~= nil then return end` does not let it open again
  end
  ```
  The contact is spent, like the one of a card: the finger that has closed a menu does not press the row that was below it.
- **If `index` points to a hidden option no ring is drawn** —the app is pointing at a thing that is not on the
  card— and the first arrow takes it to the one that is in that direction. And a card that does not fit is a card
  that the app has measured badly: the options that have no box are not drawn.
- **A card that appears under a finger that is already there is pressed with that same finger**: the kernel sees it at the next
  turn, presses it and, on raising it, chooses the option where the dial is —the first—. That is why **a contextual menu is opened when
  the finger is raised** and not when it touches (`apps/menu` does it that way): a menu with "Delete" inside that fires because the finger
  that asked for it was still there is not a detail.

```lua
-- A contextual menu: it comes out where the finger is and does something with what is there.
local card = ui.menu(300, 220)
card.title = 'Note'
card.items = {
  { label = 'Open', tag = 'lua' },
  { label = 'Rename', hidden = true },   -- nothing to rename yet
  { label = 'Delete', primary = true },
}
card.on_pick = function(self, index)
  console.print('option ' .. index)
  card:release()                         -- closing it is the app's
end
card:place(80, 200)                      -- or where the finger was when it was raised
ui.present()
```
### `ui.menu_bar`: the menu bar (0.77.0)

A row of words with a line below it and **the menu hanging from the word that is dropped down**. It is the widget of a
page with work to do —an editor, a file manager— where the actions do not fit in buttons.

- **Five words and sixteen entries at most**, and **a single level**: an entry carries no submenu, because where a
  submenu opens is a drawing decision this system has not taken (the old one made the same choice). The words that do
  not fit are split into equal columns, because a word with its end cut off is read by nobody.
- **The widget's frame is the whole page and the widget only draws two boxes**: the row and the dropped-down menu. The
  rest belongs to the app, and that is why a bar that gives the whole page height does not erase what is below it
  (docs/90).
- **An entry the app cannot do now is disabled** (`enabled = false`) and is drawn **in the `dim` tone**, and **it is not
  hidden**: unlike the contextual menu, the row stays where it is so that the menu does not change size the day I am
  available again. And **it answers neither the finger nor the dial**.
- **A line (`'-'`) is a line between two entries**, with its own space: it is not a row the finger presses nor a stop
  of the dial.
- **An X is a box with the middle marked** (`checked`): two tones and no grey, that is, "it is on" is the box that has
  the X inside and "it is off" is the one that is empty. **For the empty box to come out the field has to be there**,
  even if it is `checked = false`: an entry with the field is a switch and an entry without the field is an order, and
  that is how they are told apart without a single word. **The one that knows the state is the app**: it writes
  `checked` and gives the `items` table again, which is always a repaint.
- **The finger**: on a title it folds or unfolds its menu (and the unfolded title is inverted); on an entry it puts it
  on the dial and **releasing chooses**. **The dial**: with a menu unfolded, the arrows walk the entries that can be
  chosen and the centre chooses; **with no menu, the arrow goes back to the dial's focus traversal**, which is what
  stops a page with a bar from being a dead end.
- **A choice calls `on_pick(self, title, entry)` with the menu already folded**: the usual rule, read the action, fold
  and then do it. `title` and `entry` are the numbers inside `items` of the title and of its menu.
- **And the dropdown is a card** (0.192.39): while one is open the page behind does not see the finger, and a contact
  outside calls `on_cancel(self)`, sets `open = 0` and **clears the rectangle the card had drawn** —the bar has no
  buffer and its ink lives in the page's pixels, that is, folding without clearing it left the menu drawn below, with
  the real rows in pieces (docs/30, docs/90)—. A tap on the bar that hits neither a title nor an entry also folds, and
  **it does not run the `index` that was there before**.
- **A dropdown is folded before the next one opens** (0.192.44, the owner: *"When a contextual menu opens, close the
  others that are open … when moving from menu to menu horizontally they keep unfolding and they do not stop until you
  leave the menu"*): the title being touched folds the menu that was there **in the same step** and opens its own, that
  is, on the page there are never two menu cards and the app does not have to do anything for that. The rectangle that
  is left goes back to paper and the widgets that were below come back by themselves —those that have a buffer are
  composed from their buffer and those that do not are drawn again—, and only that rectangle is drawn (docs/30, docs/50,
  docs/90).

```lua
local bar = ui.menu_bar(500, 300)
bar:place(20, 40)
bar.items = {
  { title = 'File', items = { {label = 'Open'}, '-', {label = 'Save'},
                             {label = 'Quit', enabled = false} } },
  { title = 'View', items = { {label = 'Wrap', checked = true},
                             {label = 'Read Only', checked = false} } },
}
bar.on_pick = function(self, title, entry)
  console.print('menu ' .. title .. ' entry ' .. entry .. ' (open ' .. self.open .. ')')
end
ui.present()
```

### `ui.textbox_multiline`: the multi-line field (0.78.0)

The sibling of `ui.textbox` with room to fall into: **the same frame, the same block cursor and the same cursor in
bytes**. What changes is what it does with a text that does not fit.

- **The window follows the cursor**: the text does not scroll by itself, the rows that are seen are the ones that
  contain the cursor, and when the text is shorter than the box the rows stay on top where the person wrote them. A
  multi-line field that lets you write off the screen is a field where nobody sees what they type (docs/90).
- **`wrap` is a way of drawing and not a change to the text**: off, a row is a line and a line longer than the box is
  cut at the border; on, a row is split at the last space that fits —and the space that splits it is not drawn—.
  **Not a single byte is written inside the text** either way.
- **Where a row ends and where the cursor is come from a single function**, that is, the drawing cursor and the finger
  cursor cannot contradict each other; **the cursor is a block of ink with the letter below it in paper**, as in the
  one-line field.
- **The finger puts the cursor where it touches** (0.78.0, refined in 0.85.2): the row by `y` and the letter by `x`,
  measured with the font, which is the only thing that knows how wide a letter is. A point past the end of a row is the
  end of that row; **a point below the last letter is the end of the whole text** —the row the finger has found has no
  letter and the cursor cannot stay in the middle of the last line, which is not the height that was touched—, and **a
  row that is there and is empty is a row**: the cursor goes there, at the finger's height. And the system **draws the
  cursor it has moved itself**: a finger on the text is not a key, and the box has no `on_change` that notifies the
  app, so the page presents itself with `gld16` (which clears and does not flash) and the cursor from the previous
  place does not stay on the screen.
- **Return writes a line break and does not end the editing**, which is what it does in a one-line field (`on_enter`).
  The text arrives whole at `on_change(self, text)` after every key, and **`box:rows()`** says how many rows are seen,
  asked to the same arithmetic as the drawing. **`box:lines()`** says how many rows the whole text has, which is what an
  app wants to say "row 12 of 40" on its status line (0.88.0).
- **A text that ends in a line break has one more row** (0.108.0): the cursor of a text box can be **behind the last
  byte**, and if that byte is a `\n` the cursor is at the start of a row that has no letter yet — the state of any
  document right after the enter that opened its last line—. Before, this row was not counted, the cursor at the end did
  not belong to any row of the traversal and was drawn **at the first one**, over the words of the document, while the
  text grew below. `box:lines()` says it: `one\ntwo\n` are **three** rows.

#### The scroll bar and the gesture (0.88.0)

**When the text does not fit in the box, the right side is a bar**: a track of one pixel of ink with a thumb inside, as
long as the part of the text that is seen, which walks the rest of the track according to the first row shown. Two
things and not three: the track says how much text there is and the thumb where the person is. **The text never goes
under the bar** —the window is measured with the room that is left, and what that does is split long lines a bit
earlier—, and a box where the text fits does not have one, a bar (docs/90).

- **`top` is the first row that is seen and `-1` means "the one the cursor asks for"**: with `-1` the box behaves as
  always, and an app that writes a number rules over the cursor, which is what makes a bar moved by the finger not go
  back to the cursor's row on the next draw. The box **yields `top` to the limits of the text**: an app does not have
  to know how many rows there are to move the window.
- **The app registers the gesture** with `box.on_swipe = function(self, rows) end`. Without this function the box has
  no gesture and the finger puts the cursor as always: a swipe over a box nobody has prepared must do nothing.
- **The system does the arithmetic and draws**: a finger that travels the box pays one row every fourteen pixels (the
  ones a row makes, which is what `box` says), writes the new `top`, presents the page and then calls `on_swipe` with
  the rows it has moved —positive towards the end of the text, negative towards the start—. The pixels that do not
  reach a row are kept for the next movement, that is, a slow finger does not lose what it has travelled.
- **While the finger walks it is drawn with `du` and the `gld16` is paid a single time, on lifting the finger**
  (0.179.35): before, every row travelled cost a `gld16` —four hundred and fifty milliseconds per step, that is four
  and a half seconds for a swipe of ten rows, which reads as a page that does not move—. Now the path puts the rows with
  the fast pass (a hundred and twenty milliseconds) and the clean one arrives once when the finger leaves, which is
  when nobody looks at the blur; and two `du` are not asked with less than sixty milliseconds between them, because a
  fast finger crosses several rows between two draws of the screen and a queue of draws survives the gesture (docs/50,
  docs/90).
- **A tap and a swipe are not confused**: with the gesture registered, the cursor **does not** move on putting the
  finger down —it can still be a swipe— and it goes to the place touched when the finger releases without having moved
  more than twelve pixels. A finger that has walked enough no longer leaves a cursor even if it goes back to the
  starting point.
- **The gesture belongs to the page and not to the system**: the start of the finger, the missing pixels and the
  waiting cursor are cleared when the page enters and when it leaves, that is, an app that ends with the finger on top
  does not leave any gesture half done to the one that comes next —the press of the second one is a new press—. The
  `top` the system has written does not travel either: the boxes belong to the page (docs/30, docs/90).
- **The gesture only reaches the box that has the focus, and while the finger is on top** (0.113.0): on every movement
  the system asks the widget two things —that it has `focused` and that the finger falls inside the drawing rectangle
  of the box— and, if either fails, the gesture stops there and the rows it had travelled **are lost**: a window that
  jumps when the finger returns is worse than one that has stayed still. An app that gives the dial to another widget
  from `on_swipe` does not see the first box keep moving, and a finger that leaves the box does not keep scrolling it.
- **A box that is released is left without a gesture** (0.113.0): `box:release()` —and the collector, when nobody has
  it any more— forgets the contact, and the finger still on the screen **presses nothing** until it is lifted: the box
  the app builds in the same place does not receive the swipe of a contact that began on the one that has gone. The
  keyboard that was writing in that box is also left without a target.
- **`wrap` counts everywhere, and it is what makes a document scroll for real** (0.113.0): the bar —the track, the
  thumb— and the finger's scrolling count **the rows that are seen** and not the line breaks of the file, that is, with
  `wrap = true` a long paragraph is three rows and the window goes down to the last of the three. The kernel's count
  already did it before 0.113.0; what there was, was that no test said it, and
  `test_the_bar_and_the_window_of_a_box_of_lines_count_the_rows_of_the_glass` measures it with the bar's thumb and with
  the last window.
- **The box is a stop of the dial** (0.116.0, and it was finger-only since 0.85.2): a board with keys and no touch has
  to be able to reach a field, and the dial falls into it with the **cursor inside and no band** —the band is what buys
  entering it—. That is why `ui.focus(box)` also works from 0.116.0, and that is why a page that only has fields is no
  longer a lost stop.

#### Entering a box: the centre and the two keys (0.116.0)

**The dial stops at the box and the cursor is there; the centre enters it and the band rises.** It is the same shape a
slider has with its value: the widget that has the focus is left to be moved by the dial's two keys, and a text field
is no exception. Once inside,

- **a one-line box** moves one **letter** per key —forwards and backwards—, and a letter is a code point and not a byte:
  the accent of "my file" cannot be split;
- **a multi-line box** walks **the letter and not the row** (0.182.1): the two keys do the same as in the one-line box,
  forwards and backwards through the text, and the window follows the cursor;
- **up is the next letter and down the previous one, and left and right do the same** (0.182.1): it is the reverse of
  the dial —which walks the page with `up` as the previous widget— and it is on purpose, because inside a box the two
  keys are the line being written and not the walk (the owner asked for it: *"for me down is left, up right"*);
- **the window follows the cursor**: `top` goes back to `-1` when the cursor moves with a key, the same as when a letter
  is written, because a cursor that has left the box is a person editing a row they do not see;
- **the app hears it at `box.on_move(self, cursor)`**, which is where the line below the page says the row. The system
  has already written `cursor` and `top` and draws the page after the hook: the app does not have to present.

**Outside the box (or before entering it) the two keys belong to the dial**, which is what makes a page with fields
traversable. The centre leaves the box again, and the cursor stays there: the focus and the cursor are the same thing.

#### A slider is touched after entering it (0.117.0)

**The slider does not take the arrows just because it has the focus.** At first it was like that —the widget that has
the dial was left to be moved—, and the result is that a page with a slider was left without the walking keys: the
arrows always reached it and the number moved when the person wanted to go to the widget below. Now **the focus is the
focus**:

- with the slider focused, up and down **keep changing focus**, as always;
- **the centre button enters it** (`slider.editing` is true inside), and then the two keys are the number, from `step`
  to `step`, with `on_change(self, value)` on every movement;
- **the centre button leaves it** and the keys go back to the system to move the focus. The app hears the press of the
  centre on both sides through `on_click(self)`, that is, a slider with a callback loses nothing;
- the `editing` **goes off by itself** when the dial goes to another widget: whoever comes back has to say "enter"
  again.

**Widgets with a centre that already means something do not enter**: a menu, a card, a calendar, a grid and a list
choose something with the centre button, and taking that meaning away from them would be changing two things at once.
The rule lives in a single function (`ui_enters_to_move`) so that adding a new widget is one line and it is visible what
it has to meet: not having any action of its own on the centre.

#### The images of the moments, from a page (0.183.0)

**`ui.splashes()` is the list and `ui.splash(word)` the image**, and they are the same two things the prompt says with
`splash` and `splash <word>`: the page does not copy the list of moments, it reads it, and a moment the kernel gains
tomorrow reaches the app without touching a single line of it. The image is drawn **outside the page** —the whole panel
washed with a `gc16`, the drawing in the middle at its size, and the page around it is the one the drawing asks for—
and the app's view does not change at all. Two consequences that are worth having written:

- **The way back belongs to the app**, because the system has nothing to repaint there: the page is released and built
  again (`screen:release()` and build it anew), which is what the `splash` app from the disk does and what the editor
  does with its two screens. Marking the widgets one by one with `control:invalidate()` is also there, but a page that
  comes back can come back with a piece less (it was seen with the title of the images page).
- **The system bar comes back with the first page that presents itself**, not with the image: a bar drawn while the
  drawing is on the screen is a strip of the system on top of a drawing.
- **And the touch that chooses a row is not the touch that brings the page back**: the gesture of a widget is read by
  the widget and is not kept, and the gesture of a tap arrives **on the turn after the one of the lifted finger**, that
  is, the app has to digest it before starting to look at gestures. The `splash` app does it with a short loop after
  drawing the image.

```lua
local words = ui.splashes()
local ok, why = ui.splash(words[1])      -- the first moment of the list
if not ok then console.print('splash: ' .. tostring(why)) end
```

#### A field that is read and not written (0.116.0)

**`box.readonly = true` is a property of the widget and not a way of saying it with another**: the box **never** raises
the keyboard, neither with the finger nor entering it with the centre, and **the cursor is there all the same** —a page
that is read is a place where a person is, and the line below says where—. Before this version, an app had to say it
with `keyboard = false` and it took the block away with the keyboard (it is what the editor did). Both boxes, the
one-line one and the multi-line one, carry the field.

**How it is done, in four lines.** A sheet of text that is read and scrolled —what used to be said with
`keyboard = false`—:

```lua
local sheet = ui.textbox_multiline(w, h)
sheet.text = text
sheet.readonly = true                        -- the band never rises; the cursor stays there
sheet.caret = false                         -- a page that is read does not blink any block
sheet.framed = false                        -- the page's paper reaches the border
sheet.on_swipe = function(self, rows) end    -- and the finger scrolls it (docs/90)
```

And a box where one writes **says nothing**: `keyboard` only chooses the alphabet (`'alpha'` or `'numeric'`) and the
band is put there by the system when the finger falls on it. **`keyboard = false` is no way of doing it** since
0.189.118: it is read as `'alpha'` and, if what is wanted is that nothing can be written there, the field is
`readonly`.

**And `box.framed = false` takes the border away.** The widget draws the border in `border` and the inside in
`background`, that is, a frame of the inside colour is no frame: the flag gives the second as the first and the page's
paper reaches the border of the widget, which is what a document that is the whole page wants. It is a flag and not a
fourth colour because what an app wants to say is "no border".

```lua
local box = ui.textbox_multiline(500, 300)
box:place(24, 80)
box.scale = 2
box.wrap = true
box.text = 'Notes\n\nThe enter key starts a new line here.'
box.cursor = 0
console.print('rows ' .. box:rows() .. ' of ' .. box:lines())
-- The finger scrolls the box and the bar says where in the text it is; written here, that is a setting of the page.
box.on_swipe = function(self, rows) console.print('moved ' .. rows .. ' to ' .. tostring(self.top)) end
local kb = ui.keyboard()
kb.target = box
kb:show('alpha')
box.on_change = function(self, text) saved = text end
ui.present()
```
### `ui.selector`: the field that is chosen (0.79.0)

**The question in the `dim` tone and small on the left, the answer in ink on the right, and a column with an arrow at the
right border: that column is the door.** A value from a known set does not want a keyboard: writing a whole date and time
on this screen brings the view down to 581 px, the digits are small and a wrong digit is a value that looks correct.

- **The list is not in the widget**: the field is a door, and the finger or the centre trigger **`on_open(self)`**, where
  the app puts a **`ui.picker`** (0.189.102, the dropdown of a choice, further down), a `ui.menu` or a `ui.list`. The
  system cannot keep a table that is not its own, and the app already has it.
- **And the card opens on the next turn, not inside the hook** (0.189.171, and it is what `Clock` has done since
  0.189.102): the system writes the field **after** the hook —it is the one that puts it in the "open" tone, which is
  `choosing`— and a card placed there stays below, with the field's row stamped on top. The field leaves the wish and the
  app's loop opens it when the finger is already gone.
- **The ring goes to the card** (`ui.focus(card)`): while it is on the screen it is the only place where the dial and the
  fingers stop, and the field below answers nothing. When the card leaves, the ring comes back by itself.
- **The empty value is a real state**: `index = 0` and the field draws `empty` —what the app says in its language— where
  the value would go. A field that always has a value lies about what has been decided.
- **Open, the field is still paper**: only the arrow column is inverted. A field that turns black from end to end reads as
  if the whole page has gone off.
- **Two tones and two sizes**: the question is small and grey and the answer is body and ink, and not a third colour, which
  is what keeps the widget serviceable with a `Du` pass.
- Whoever writes `index` is the app (inside the `on_pick` of its menu) and **the one that turns `choosing` off too**: the
  widget draws and that is it.

```lua
local hour = ui.selector(480, 56)
hour:place(24, 90)
hour.label = 'Hour'
hour.items = { '08', '09', '10' }
hour.empty = '-'

-- **The wish, and the loop does it**: opening the card inside the hook is opening it inside the touch that asks for it.
local wanted = nil
hour.on_open = function(self)
  wanted = function()
    local card = ui.picker(480, 400)        -- the system card, which is the dropdown
    card.title = self.label
    card.items = self.items
    card.index = self.index                 -- 1..n, and 0 = none chosen
    card.on_pick = function(that, index)
      self.index = index
      self.choosing = false
      card:release()
      ui.present()
    end
    card:place(24, 82)
    ui.focus(card)                          -- the ring belongs to the card while it is on the screen
    ui.present()
  end
end

while true do
  if wanted ~= nil then
    local doing = wanted
    wanted = nil
    sys.delay(300):await()                  -- the system finishes writing the field after the hook
    doing()
  end
  sys.delay(120):await()
end
```

### `ui.picker`: the dropdown of a field (0.189.102)

**A card over the page with the name of the field, the values of one page and two keys at the foot that turn it**: it is
the `OptionPicker` of the paper project —"a dropdown that shows you a modal with the minutes/hours/days and two buttons to
go forwards and backwards"— and it exists because a list of sixty minutes cannot be drawn by hand from an app without
inventing the widget again.

- **The rows and the columns belong to the system**: **the columns are given by the width of the longest text** (sixty
  seconds are four columns; "September" takes the whole card) and **a row is never lower than a finger's floor** (52 px).
  The app measures nothing.
- **The fields**: `title` (the name of the field), `items` (the words, or tables with `label`), `index` (**the chosen one,
  1..n, and 0 = none**, the same contract as the field above), `page` (**1..n, and 0 = the page of the chosen value**),
  `color`, `dim`, `background` and `scale`.
- **The foot is only there if there is more than one page**: the left key and the right key are 52 px a side and between
  them there is the system's pager, which is the same drawing as the one of a list.
- **The finger and the dial belong to the system**: a row chooses (`on_pick(self, index)` with the whole value of the
  list), a key of the foot **turns the page and chooses nothing**, the centre chooses the value where the ink band is, and
  the dial's two arrows walk the values **crossing pages** (the card is put back on the page of the chosen value).
- **The finger that walks sideways turns the card** (0.189.107, the owner: *"The picker's pager … does not answer drag, but
  it does answer focus with the gpio buttons"*): a card is a list of values by pages and the gesture is the list's —**right
  backwards and left forwards**, a hair of drift forgiven—, the contact is used up (lifting the finger does not choose the
  value where it is) and at both ends there is no page and the gesture is kept by another. The two keys of the foot and
  the dial's arrows are the other two ways, for a hand that is not on the screen.
- **It is a card**: while it is on top, the finger and the dial are its own and the page below does not answer. Closing it
  belongs to the app, as with a `ui.menu`; **and the way out without choosing is a touch outside the card** —which the app
  reads from `touch.gesture()` and not from `touch.read()`, because a system card is the owner of the fingers that fall on
  it and the page reads none of them—.

```lua
card = ui.picker(516, 817)
card.title = 'Day'
card.items = days
card.index = daySel.index
card.on_pick = function(self, index)
  wanted = function()                     -- read, close and then do
    card:release()
    card = nil
    daySel.index = index
    ui.present()
  end
end
card:place(12, 83)
ui.present()
```

### `ui.notification_bar`: the band of the notices (0.80.0)

A card from one end to the other for each notice, with a title, a text and a cross, **stacked upwards with the newest at
the bottom**: it is the one that is left closest to the finger and the one that leaves first.

- **Three at most on the screen, and what does not fit is not lost**: the band says it with a **`+N`** on top. A notice
  that disappears without saying so is a notice someone has lost.
- **The cross discards through the input path** (dismissing is an order and not a state of pressing) and **the rest of the
  card opens through the output path**, like any other choice of the system. The cross knows which notice it is:
  `on_close(self, item)`.
- **The centre discards the newest one**, because a notice a board without touch cannot dismiss is a notice that stays
  forever.
- **The list of notices belongs to the app**: the widget draws them and does not keep them.
  `table.remove(band.items, item)` and giving the table again is all that is needed.

```lua
local band = ui.notification_bar(540, 240)
band:place(0, 672)
band.items = { { title = 'Battery', text = 'low' },
               { title = 'Saved', text = 'your note' } }
band.on_close = function(self, item)
  table.remove(band.items, item)
  band.items = band.items
  ui.present()
end
ui.present()
```

### `ui.icon_grid`: the grid of cells (0.81.0)

**An icon with the name below it, in pages.** It is the widget of a menu of things: **the mark in the box is what is
recognised at a glance and the name is what confirms it**, and that is why a menu of apps is a grid and not a list.

- **The page follows the cursor**: the app gives the whole list (**96 cells at most**) and **never turns a page**; the foot
  says where it is (`2 / 3`) in the `dim` tone, and the pass is the same as a list's.
- **And the ceiling is what the disk fits** (1.1.43): `ui.icon_grid` takes the whole list, that is, `kMaxGridItems` is the
  number of apps a launcher can show. It was forty-eight and the disk had fifty-five: what the owner saw was **a blank
  launcher** (*"the app hangs"*). They were sixty-four and the disk reached **sixty-six** with the four apps of the phone, so
  since 27/12/2026 they are **ninety-six**, and there is a case,
  `test_the_ceiling_of_the_grid_holds_every_app_of_the_disc`, that **counts the apps of `apps/index.txt`** and asks the
  ceiling to hold all of them: the fifty-sixth one is found by nobody without the case saying the number has to move
  (docs/40, docs/75, docs/90).
- **And the ceiling belongs to the widget and is not a care of the app** (1.1.40): `icon_grid_cells` indexes a table of
  measurements of `kMaxGridItems` and it was the only one of its functions that did not bound the number there, that is,
  **a grid of forty-nine cells wrote outside the table** and the page counter that was on top was left at zero: **no cell
  was placed** and the launcher of a board with more than forty-eight apps came out **blank**. It was the day two more apps
  on the disk —`contacts` and `energy`, which until then was refused— passed it (the owner: *"the app hangs"*). The ceiling
  is now **ninety-six** and the number is bounded at the start of the function, which is the place where it cannot be
  forgotten (docs/75, docs/90).
- **Two signals as in the calendar**: the `marked` cell is **inverted** (the icon's box turns to ink and the mark to paper)
  and the cell where the dial is carries **the ring** inside the cell.
- **The name stays in ink even if the cell is chosen**: it sits on the page's paper and not inside the icon's box, and
  therefore it does not follow the inversion. A chosen cell with the name in paper on paper would be an invisible name.
- **The icon is a box with a short word inside** (`mark`): this kernel has no bitmap map of its own —a table of bytes per
  icon is something nobody can check by reading it— and an app that wants a real image already has `ui.image` in a canvas
  of its own.
- **The arrows walk the cells** and at the first and at the last the key goes back to the dial's focus traversal; the
  centre and the finger choose with `on_pick(self, index)`. **A finger chooses the cell it presses**, not the one that had
  the ring.
- **`columns = 0`** lets the widget decide the columns by the width, with ninety-six pixels as the narrowest cell: two
  halves of a target are not two things that can be pressed.
- **Moving the ring costs two cells and not the page** (0.177.3): when the dial walks inside the grid, when the focus
  traversal gives it the focus and when it takes it away, the only thing that changes is the ring, and what has to be drawn
  is the rectangle the cell it leaves and the cell that enters occupy —both whole, because the grid's paper covers the air
  in the middle—. A cell that jumps page is indeed the whole widget: the cells are placed again and the foot says another
  number. And in a grid of app widgets (`ui.grid_entry`) **nothing** has to be drawn: every cell draws its own ring, and
  an app that invalidated the grid on every focus change was drawing the nine icons for one ring.

```lua
local grid = ui.icon_grid(500, 400)
grid:place(20, 60)
grid.items = {
  { label = 'Notes', mark = 'N' }, { label = 'Clock', mark = 'C' },
  { label = 'Files', mark = 'F' }, { label = 'Paint', mark = 'P' },
}
grid.marked = 1
grid.on_pick = function(self, index) console.print('cell ' .. index) end
ui.present()
```

#### The height of a cell is the height of its name (0.200.67)

**A grid does not have one cell height: it has one per cell.** A row is as tall as the tallest cell there is, and **the
pages are counted by walking the rows and not by multiplying** (`columns × rows` was the count before): a cell can make
two lines of name and the one beside it one, and then the page has neither a fixed number of rows nor a fixed number of
cells. The painter, the finger, the swipe and the ring read **the same walk**, that is, the cell that is drawn is the one
that is pressed and the page the foot says is the one that turns.

It is the app that says the height, and that is why there are two doors:

- **A cell of the app** (`ui.grid_entry(w, h)`): **the `h` is the height the cell wants**, and the grid gives it exactly
  that. The app is the one that measures what it puts there:
  ```lua
  local name_h = ui.wrap_height(title, name_w, scale, 0)   -- the whole name, uncut
  local cell = ui.grid_entry(cell_w, kIcon + 8 + name_h + 8)
  local name = ui.label(name_w, name_h)
  name.lines = 0
  name:place(kPad, kIcon + 8)
  cell:add(name)
  ```
- **A cell of the kernel** (`grid.items`): `grid.lines` is the ceiling, `0` is the whole text, and the grid measures every
  name with the same breaking the label draws. The name is split with `...` on the last line when the ceiling cuts it.

**What it costs** is space: in Paper, with two columns and names of 33 pixels, the page goes from **14 cells to 12** when
the names make two lines, and the foot says one page more. It is the price of not cutting any name, and whoever does not
want it leaves `lines` at one and has the usual behaviour.
## What it costs, counted at the door

**`stats` is not a log line and it carries no labels**: it is a table, and a person reads it. The columns are fixed
and aligned (`meter`, `calls`, `total`, `mean`, `last call`) and every time goes in the scale that is read.

**Every call that reaches a device is counted and timed**, and also the moment the last one was made. It is not a
debug register that is switched on: it is a fixed table that is always there and that the prompt shows with `stats`
(docs/30, docs/50, docs/75). And **every row is there even if it has never been called**: a zero is a measurement
—it means that device has not received a single request since the last `stats reset`— and the four time columns of a
row without calls are a dash, because there is no call to speak of. What is **not** there is what this build and this
board do not have: an ATOM has no screen row and the Paper has no light row (docs/50, docs/85).

```
lunok> stats
meter           calls      total       mean        min        max       last
boot                1    108.2ms    108.2ms    108.2ms    108.2ms    108.0ms
flash.read         36     83.5ms      2.3ms      2.1ms      4.0ms      2.16s
flash.list          3    136.4ms     45.4ms      2.4ms     80.0ms      2.15s
flash.stat         71      517us        7us        2us       24us      2.15s
sd.read             0        0us          -          -          -          -
glass.flush         4        2us        0us        0us        1us      3.20s
touch.read          2      1.7ms      866us      860us      872us      3.20s
clock.now           1        0us        0us        0us        0us      3.20s
clock.mono          9        3us        0us        0us        1us      4.20s
clock.wake          0        0us          -          -          -          -
keys.read           4        1us        0us        0us        1us      4.20s
kv.get              1       45us       45us       45us       45us        0us
kernel.loop         4      4.00s      1.00s      1.00s      1.00s      4.20s
lua.run             1     40.1ms     40.1ms     40.1ms     40.1ms      2.20s
lua.own             1        6us        6us        6us        6us      2.20s
psram.alloc         3       31us       10us        0us       25us      2.16s
power.battery       0        0us          -          -          -          -
env.read            0        0us          -          -          -          -
lua.call            2     40.3ms     20.1ms      177us     40.1ms      2.20s
layers: 1 calls into the system, 40.1ms in them
turns 4, kernel 4.00s of 4.33s up, idle 334.3ms
lua 40.1ms: 19us the app's own code (the rest is calls into it)
doors 220.5ms (5.0 % of the uptime)
```

**What is in the table, and what is not.** Everything that can be counted at the door is there:

| Group | Rows |
|---|---|
| Boot | `boot` — the system from the first byte to the prompt |
| Disk | **five units × four doors**: `flash.*`, `sd.*`, `nvs.*`, `rtc.*`, `fram.*`, each with `.read`, `.write`, `.list`, `.stat` |
| Screen | `glass.flush` (all the draws), `glass.gc16` (the ones that clear), `glass.idle` |
| Touch | `touch.read` |
| Clock | `clock.now`, `clock.mono`, `clock.wake` |
| Keys | `keys.read` |
| Settings | `kv.get`, `kv.set` |
| Kernel and interpreter | `kernel.loop`, `lua.run`, `lua.own`, `lua.call` |
| Extra memory | `psram.alloc`, `psram.free` |
| Power | `power.battery`, `power.sleep`, `power.cpu` |
| Light | `led.show` |
| Sensors | `imu.read`, `env.read` |
| Radio | `net.wifi`, `net.http`, `net.ntp` |

**The list is the one of this build and this board**: `sd.*` and `fram.*` are only there where the slot and the chip
are, `glass.*` and `touch.read` only on the Paper, `led.show` only on the ATOMs, `imu.read` only on the Matrix,
`env.read` and `power.battery` on the Paper, `net.*` when the build carries radio and `psram.*` when the board has
extra memory. And **every row that is there always comes out**, with zero if it has not been called: a row that is
missing is a row that does not exist on this board, and a row at zero is a row that exists and has not been used.

- **Every time goes in the scale that is read** —`845us`, `12.3ms`, `1.98s`, `3m07s`, `1h23m`— and never in a count
  of milliseconds that has to be divided in the head. Without spaces, because the table has to fit in eighty columns
  with six columns of numbers.
- **The three figures of a row**: how many times, how long in total (and the mean), and **when the last one was**,
  counted from the last `stats reset` and not from the power-on: an absolute number of a board that has been on for
  hours is read by nobody. And **the minimum and the maximum of a single call**, because a mean of two milliseconds
  can be one call of four and a thousand of one: they are two different problems and the mean hides them.
- **One door and one unit, one counter.** The file system has one row per unit and per door because a card and a flash
  do not cost the same and a single number would hide what matters (docs/70). And the clock too: the **monotonic
  counter** (`clock.mono`) is a read of the RTC chip like the time, and the button, the light and the radio ask for it
  every turn.
- **`lua.call` is every call of an app to the API** —`fs.read`, `ui.rect`, `sys.delay`, all of them— with the
  interpreter's own hook and without one closure per function: the ATOM gives 64 KB to an app and the closures would
  eat five of them. And since the interpreter is made anew for every app, the row **`app <id>`** gives the difference
  since its own one started — that is the "per app".
- **And a call that returns a promise is measured until the promise is resolved**, not until the call returns.
  `sys.delay(50)` returns at once and does not cost the eight microseconds of the call: it costs the **fifty
  milliseconds** the app waited. Measured on the emulator: `lua.call 2 51.1ms` and
  `probe: 1 calls into the system, 50.8ms in them`.
- **The count is complete, and nothing is counted twice.** The three lines at the end say it:
  - `turns N, kernel X of Y up, idle Z` — the kernel's turns, what they have cost, and what is left of life without
    the kernel going round.
  - `lua R: O the app's own code` — the app's whole turn, and the part that is its own code (the rest are calls into
    the system).
  - `doors D (P % of the uptime)` — the sum of the doors. **The meters that contain others** (`boot`, `kernel.loop`,
    `lua.run`, `lua.own`, `lua.call`) **do not enter the sum**, or the same microsecond would be counted three times
    and the total would go past a hundred per cent (it happened: 138 %).
- **The life of the system is counted from the boot** (the clock of the counters starts with `boot`) **or from the
  last `stats reset`**. `stats reset` sets the table and the clock to zero: the measurement is of one run and not of
  a life.
- **What is not there yet**: the memory peak of a call and the split of the draws by each mode (today only `gc16` has
  a row of its own).

## The log

**All the lines of the system have the same shape**, whether the kernel or a driver writes them:

```
26/12 18:07:39.123 [I][CFG] /cfg on littlefs (asked for littlefs)
26/12 18:07:39.130 [I][VFS] 9 mounts
26/12 18:07:39.512 [I][BOOT] board=m5stack-paper caps=14/19
26/12 18:07:40.004 [I][UI] view 540x912 at 0,48, 246240 bytes of canvas
26/12 18:07:40.281 [W][I2C] read of 5d failed (ESP_FAIL)
```

- **`[level][label] message`**: the level is one letter (`D`, `I`, `W`, `E`) and the label is the driver or the part
  of the system that speaks —`PANEL`, `TOUCH`, `SD`, `I2C`, `WIFI`, `POWER`, `FS`, `VFS`, `APPS`, `UI`, `METER`…—. A
  line without a label does not exist, with the single exception of the phrases made for a person that the next point
  mentions.
- **And when it happened, in front** (26/12/2026, the owner: *«els logs no tenen data i hora amb milisegons ?»*): every
  line that goes into the ring carries **the local date and hour with its milliseconds** —`26/12 18:07:39.123`—, that
  is the epoch of the board plus the zone of the settings (the same hour the bar and `time.date()` show), put there by
  the kernel at the single door of the ring, so a driver's line has it too. **A board that has never been set has no
  day**: its stamp is the milliseconds since the boot —`+123456ms`—, which still orders the lines and does not invent
  an hour of 1970. The stamp is part of the line in the ring and in `log`, and the level keeps being painted with its
  colour where it is, after the stamp (docs/50, docs/75).
- **The register is not copied to the cable** (0.190.185, the owner: *"make the log not be sent to the serial. that is
  what the log command is for"*): on the serial port the system lines are noise in the middle of what a person types,
  that is, the mirror only opens by itself where the console is an emulator or the screen, and on the cable it is
  asked for —`log` pours out the **2 KB ring** and `log follow` runs it until Control+C or a single Escape is
  pressed—. A `[E]` line always goes through there and out of turn: the board that does not get to draw the prompt
  has no `log` to ask anything of (docs/50, docs/85). **And the boot is the exception** (0.190.292, the owner: *"the
  M5 code doesn't have it!"*): the four lines of the stack (`[I][STACK] …`) come out on the cable even if the mirror
  is closed, because they say a moment that happens once and, by the time a person gets to typing `log`, the two
  kilobyte ring has already thrown them out. They go through `log_bootf`, which leaves them in the ring like all the
  others and on the cable if the mirror has not taken them there itself (docs/75).
- **The drivers do not depend on the kernel and cannot call it**: they format the line and give it to a *sink* that
  the kernel installs, and that is why a driver's line ends up in the same ring as the others (docs/50, docs/85).
- **A line says numbers**: how many bytes, how many milliseconds, which address. A sentence without a single number
  is a line that is of no use when the board is in your hand.
- **the serial port, when it receives some, is a copy of the ring and not a second output** (0.179.55): everything
  that comes out through the system port is in the ring, and `log` shows it again. The lines that were written
  directly to the port and not to the ring —the three presses and the sleep— went there with `log_say`, which kept
  them **with their own words**; and since 0.190.289 they go there **with a label** (`[I][BUTTON]`, `[I][POWER]`),
  because a line without the shape of the others cannot be grepped with them (the owner: *"There are also some
  messages in the log that are not in the system format"*). They are phrases for a person and not records, and that
  is why they do not carry `[level][label]`. They are the only exception to the shape, and not a second kind of log.
- **who does not go through the ring is the shell and the apps**: the prompt and what an app writes with
  `console.print` go to the port (or to its session) and not to the log, because they are the port's user and not
  the system (docs/40).

The three ways of looking at it, all of them at the prompt:

| Command | What it does |
|---|---|
| `log` | Pours out the ring and returns |
| `log follow` | The ring **live**: the line comes out as it is written. The keyboard belongs to the register until **Control+C** or **a single Escape** is pressed —then the prompt returns— and what is written there in the meantime is no command line |
| `verbose on` / `verbose off` | Leaves the mirror open or closed **for good**, which is what `log follow` does for a while |

The mirror stays as `verbose` leaves it, and a `logout` brings it back to what the console is: open on the emulator
and on the screen, closed on the cable (docs/60).
## `touch`

The board's screen: the GT911 of the Paper (docs/50). Three calls and no promise, and that is a decision: a finger is
a **state that is read in a loop**, not a thing an app waits for, and an app that waits for a touch is an app that does
nothing else.

| Call | Returns | Notes |
|---|---|---|
| `touch.caps()` | `{points, width, height}` | How many fingers at once and **the size of the app's view**, which is the frame in which the coordinates count (`ui.caps()` says the same) |
| `touch.read()` | table of `{id, x, y, size}` | The fingers there are **now**, from the kernel's last read (the kernel asks the chip on every turn). Empty table when nobody touches, not `nil`, so that a loop can walk it without asking |
| **`!!lua <code>`** (console line of an app) | — | **The remote control of an app that has the console** (0.200.5): when an app opens with the finger or with `run <id>`, it is the app that reads the lines and the prompt sees none of them; a line that starts with `!!lua ` is read by **the system** and what comes after it is compiled on the next turn inside the app's VM, with the same functions as `lua --attach` (`ui.tree`, `ui.tap`, `ui.poke`, `ui.swipe`, `ui.key`). `!!exit` still closes the app, and a chunk that fails says the reason and leaves the app alive (docs/30, docs/90) |
| `touch.feed(kind, [x, y, dx, dy])` | `true` or `nil, error` | **A gesture that does not come from the screen** (0.200.5): it puts it in the same queue as the chip's fingers, with the same order and the same read by `touch.gesture()`, and it touches neither the screen nor the counters. The names are the usual ones (`tap`, `drag`, `double`…) and the gesture is of one finger and does not fall on the bar. It is what `ui.swipe` does (docs/30) |
| `touch.gesture()` | `{kind, x, y, dx, dy, spread, held_ms, fingers}` or `nil` | The last gesture, and **it is taken once**: asking twice does not repeat it. The `kind` are `tap`, `double`, `triple`, `drag` and `pinch` |
| `touch.pinch_close([on])` | boolean or `nil, error` | **Whose the closing pinch is** (1.1.28, the owner: *"can you add two gestures to the map? pinch in and out, to do zoom in zoom out"*): with no argument it says whether the large-to-small pinch closes the app; with `false` the gesture is left in the page's queue (`touch.gesture()` gives it as a `pinch` with its `spread`) and the system closes nothing, and with `true` it is its own again. It always returns what there is now. **It is the same deal as `touch.triple_tap_close`**: the gesture belongs to the system because it means "exit" on any page, but a page that does something else with it —a map that zooms— can ask for it, and **the screen gives it back when the app ends** (`ui::give_back_the_glass`), that is, no page leaves the board without its way out. The system's threshold is sixty pixels back; the page's gesture has none (docs/30, docs/50) |
| `touch.triple_tap_close([on])` | boolean or `nil, error` | **Whose the three taps of the screen are** (0.190.254, the owner: *"Disable the 3 taps on Tetris, Snake and any game that does not have it disabled"*): with no argument it says whether the three taps close the app; with `false` the gesture is left in the page's queue (`touch.gesture()` gives it as a `triple`) and the system closes nothing, and with `true` it is its own again. It always returns what there is now. **It is the same gesture as `admin.triple_tap_close`, without the administrator package**: a game that reads every touch cannot have the system closing its game on the third one, and giving it the whole `admin` for that would be giving it `uninstall`. The three presses of the middle key are another way and nobody touches them, and when the app ends the system recovers the three taps by itself (`ui::give_back_the_glass`). **And it is not only about games** (0.190.266): the mouse of *bt HID* also asks for them for itself, because at the other end of the link **a touch is a click** and the third one cannot be the system closing the page with the phone already paired |

- **A frame that has not arrived is not a finger that lifts** (3/11). The chip delivers the frame of a scan **once** and
  the driver keeps it, that is, whoever asks faster than the screen reads "there is nobody" between two frames of the
  same finger. The kernel read those gaps as a lift: **a single touch on a card chose two options**, a held button was
  released by itself, and the gesture came out as a row of taps. Now the frame that does not arrive **keeps what there
  was** until the screen is silent for a whole scan (30 ms, three of the chip's ten); the rotation of the frame is done
  only when a new one arrives, because it is done on the same buffer and rotating a stored one rotated it once per turn
  (the point kept leaving on its own).

- **The gestures are made by the system, not by the chip.** The GT911 has gestures of its own and neither M5's driver nor
  Espressif's reads them. Here they are **shapes of the stream of points**: `tap` (falls and lifts in less than 400 ms
  without moving more than 20 px), `double` and `triple` (two and three touches in a row, with 350 ms between one and the
  next), `long` (held one second, said when the threshold is crossed and not on lifting), `drag` (**with one finger or
  with two**, and `fingers` says it: two fingers that move together are a pan, with `dx`/`dy` of the middle point), `two`
  (the second finger arrives, with the middle point) and `pinch` (the two fingers have come closer or apart: `spread` is
  how many pixels, positive outwards). They mean the same on any screen and can be tried on the PC (docs/85).
- **A touch is said 350 ms after lifting the finger**, and it is the price of `double` and `triple`: until the window
  closes, a touch is not known to be alone. The other way —saying it at once and then amending it— would make every app
  undo what it had already done with the first touch. The `triple` does come out at once, because there is nothing longer
  than three.
- **The kernel decides before the page hears anything** (0.189.0, the owner: *"make a method to delay the events sent to
  the UIControl. If it is decided that it is a gesture the events are never sent and the gesture is sent"*). While the
  finger is on top, the widgets **receive no frame**: the contact is kept and, when the finger leaves, the kernel says
  **a single thing** —the press and the release of a touch, or **a gesture** (`ui_gesture`) with the point where it fell
  and the travel of the whole contact—. For a gesture: a `ui.list` or a `ui.icon_grid` turn **one** page (the whole
  travel, the side and that is it, and no turn if the contact does not go sideways —**right is the previous page and left
  the next one**—), a multi-line box with `on_swipe` moves its window by the rows the finger has walked, and **a row, a
  button or a card receive nothing**: no ink, no focus, no click. **Still and without crossing the second it is a
  touch**, even if it lasts eight hundred milliseconds; past the threshold it is already a `long`, and a gesture that is
  not a touch activates nothing. A contact that has walked **is never a press**: `kernel::touch::last_contact()` says
  what has been said from it to the page (`kNothing`, `kAPress` or `kAGesture`), with the point, the travel, the frames
  and the time.
- **And an app only hears the contacts that begin when it is already there** (0.189.100, the owner: *"coming back to
  Home apps have opened by themselves … it gives me the feeling that we do not manage the touch events well … is it
  simply that an event of the previous view arrives at the new (current) view?"* — and it was, by three ways). **The
  first**: a widget's click is delivered on lifting the finger and **at the point where it fell**, and it was delivered
  to the page there was at that moment —a finger that was on the screen when the app changed clicked the widget of the
  new page that was below that pixel, and on a launcher that is **the cell that was there, and a cell opens an app**: an
  app that opens by itself—. **The second**: the queue of gestures survived the app change, and since a touch is said
  **three hundred and fifty milliseconds after** lifting the finger, the touch of the previous page arrived at an app
  that did not exist when it happened (and the second touch of a `double` that counted the previous page was not the
  first of a `double` of this one). The kernel clears it when an app leaves and when another one arrives
  (`kernel::touch::forget_the_page_before`): the queue, the window of the touches and the pair of fingers, and **the
  finger that is on the screen becomes nobody's until it is lifted** —it is not a press, it is not a `tap` and it puts
  nothing in the queue—. **And there is a third way, which is the one that happens when the page takes time to
  arrive**: the chip scans by itself and **keeps the frame of the last scan that found someone until a read takes it
  away**, and the kernel does not turn while an app is being read and compiled, that is, a touch made on an empty screen
  is delivered **after** the page is there and clicked the launcher cell that was below the finger. That is why the new
  page **has to see the empty screen before anything is its own**: the first contact read after the change is not its
  own, and the first one that begins with the screen already empty is.
- **Every gesture comes out in the register, with the place and with how many fingers** (0.179.28): one `[I][TOUCH]` line
  per gesture, of the type `[I][TOUCH] tap 200,400 dx 0 dy 0 spread 0, 1 finger(s), 380 ms`, and the same for `drag`,
  `long`, `two`, `pinch`, `double` and `triple` (`2 finger(s)` when the gesture is of two). A gesture is **an event and
  not a frame** —a slide is said once, on lifting the finger, and a touch when the multi-touch window closes—, that is,
  the register does not fill up. **`move` is not written**: it is the path frame of the finger and would fill the register
  with one line per frame. It is the line that says what the system has done with a hand when what the person sees
  does not match what the board does (docs/85).
- **A two-finger gesture is said by the largest of the two it can make**: if the distance has changed more than the
  middle has moved, it is `pinch`; if the middle has moved more, it is `drag` with `fingers = 2`. And **both numbers
  always go in the message** (`spread` and `dx`/`dy`), so an app that wants the whole story does not depend on the name.
- **The large-to-small pinch belongs to the system and means "close"** (0.163.0). The closing gesture is not each app's:
  **the system takes it from the queue before the app reads it** and does one of three things. If the app has **views on
  top of the first one** (`app.view_push`), it drops the top one and the app receives `on_back(depth)` so that it draws
  the page below again. If **it has none**, it closes the app, and the page that opened it comes back to the screen as
  with the three taps. And if the app is **a launcher** (`"launcher": true` in the manifest), **it is not closed**: a
  board without any page is a board that has to be fetched with a cable. The threshold is **60 pixels** back, which is
  the step the paper project gave its pinches; **a pinch that opens the fingers, or that goes back less than sixty
  pixels, is not the system's** and the app reads it with `touch.gesture()` as always.
- **And the pinch can be yielded to the page** (1.1.28): the rule above is the system's because a gesture every app has
  to implement is a gesture one of them will not, but **a page that does something else with it** —a map, which zooms
  with two fingers— asks for it with `touch.pinch_close(false)` and reads it in `touch.gesture()`. It is the same deal
  as the three taps and the same return: the page that ends gives it back, and the next one to open has to have the
  screen.
- **And the other ways out take the same path** (0.163.1): the **three taps of the middle key** and the **three taps on
  the screen** also drop a view and only close when none is left —a page with another one on top is not the app—. It is
  a single kernel function (`shell::go_back_one_view`) and three who call it, because "going back" means one thing and
  three places that decide it are three places that can contradict each other. The register line says which of the two
  has happened: `button: three taps, back one view` or `button: three taps, closing the app`. **The launcher is the
  exception of the pinch and not of the keys**: three taps of the middle key close a launcher, because that gesture is
  the way out of a page that has stopped being heard (and on the home page it does not arrive: a grid of cells is
  focusable and the middle key there is Enter).
- **The finger's path, frame by frame** (1.1.30, the owner: *"the user has no feedback until he lifts the finger and
  everything is redrawn"*): the machine said a `drag` **only when the finger left**, with the whole travel in it, that
  is, a page that moves what is below the finger received nothing until the finger left. Now `touch.gesture()` says
  **`move`** on every frame the finger walks, with the span of the path since the last read, and **`drag`** still means
  the whole contact and arrives on lifting it, which is what a page that only wants the slide already had. **The `move`s
  accumulate in a single one in the queue**: a finger that moves seventy times per second would fill the four places of
  the queue in sixty milliseconds, and the page would read four frames of path and lose the rest —a map that falls
  behind and never catches the finger—. That is, the page always reads the whole path it has not seen yet.
  **And the `move` is in the queue of whoever reads it**: no page of this system uses it today —the map, which is the one
  that asked for it, cannot draw while the finger walks because the touch panel and the screen share a bus (docs/40,
  docs/50)—, that is, the gesture is there for when a board with two buses wants it.
- **While there are two fingers, the machine of one finger is stopped**: a `pinch` is not a `drag` of the finger the
  board lists first, nor is a long press of two fingers a `long`. Measured on the Paper on 1/11, which was exactly what
  happened before fixing it (docs/50).
- **`size` is not a pressure**: it is the area the chip measures below the finger. Two fingers that press equally hard
  give two sizes, and no scale is invented (docs/50).
- **`read()` does not ask the chip again**: the screen gives a frame once and whoever takes it cleans it, that is, the
  kernel reads it on its turn and the call gives that copy.
- **If the finger falls on a focusable widget, the system receives it first**: the widget takes the focus and is set
  `pressed` on lowering, and the click arrives on lifting it inside; the app keeps seeing the same frame and the same
  gesture in `touch.read()` and `touch.gesture()`, because the widget does not hide the finger, it only decides what the
  click does (docs/30, docs/90).
- **The event is received by the object that is below when the action starts** (0.179.34): a contact has **a single
  owner**, decided on the frame the finger falls and not asked again —the system bar, the keyboard band or the page—,
  and all the frames that come go to that one. From there come the three things that are seen:
  - a **slide that begins on the bar** is the system's, and the page never hears it (the rows of the bar and the first
    ones of the view are the same numbers, and that is why the question is asked on the first pass, when it is still
    known where the finger comes from);
  - a **touch or a slide that begins on a button** belongs to the button, and one that begins on a multi-line box
    belongs to the box (which makes it scroll);
  - and **a slide that ends on top of a button is nobody's**: the finger began somewhere else, and a button that answers
    the end of a gesture is a button that acts for something it has not heard. The same goes for the keyboard band: **a
    slide that crosses it writes nothing**, because the band is only asked once, with the row where the finger fell
    (before it was asked on every frame and it wrote the key that passed over it).
- **And inside the page, twenty pixels make the widget stop being anybody's** (0.179.29): past the same number with
  which `tap` or `drag` is decided, the widget lets go and **does not click on lifting even if the finger ends inside its
  frame**. The still touch keeps clicking: what is discarded is the contact that walks.
- **And what rules is the travel of the whole contact, not the frame where it ends** (0.186.1): the lift looks at how far
  the finger has walked **from where it fell** to where it is —the number is the same twenty as above— and, if it has
  walked, it activates nothing: neither the row where it has stopped, nor the button, nor the focus the finger put on
  falling (it goes back to whoever had it, and if nobody had it, nobody has it). **A gesture that finds no page chooses
  nothing either**: rubbing backwards on the first page of a list does not open the row below the finger and does not
  leave it chosen —the owner: "*I'm swiping left/right and items of the list get selected… it is impossible to change
  page, an element gets selected and it ends up opening (it receives the touch and it should not, the gesture does not
  leave touches)*"—. The page is asked for by the travel, and it is asked **twice**: on every frame of the path (a slow
  slide) and on lifting (a fast rub the panel said in a single jump)
  (`lib/luabind/src/luabind.cpp`, `ui_turn_the_page_of_a_travel`).
- **And the gesture of a list or of a grid belongs to the whole widget** (0.187.0; before it was only the strip of the
  pager since 0.186.3 and the whole bottom third since 0.186.4): **anywhere in the box** —the rows, the middle, the
  dots— asks for the page, because the pager is **inside** the widget and a gesture on top of it is a gesture of the
  widget like any other. The owner: *"can you make the whole widget claim the swipe? if afterwards it is done on the part
  of the pager it will still be inside the list or grid widget, right?"*. No zone is needed because **a contact that has
  walked is already a gesture and not a touch** (since 0.186.1, the twenty pixels of `kTapSlop`): a slide on top of a
  row does not choose it nor open it, and therefore the list has nothing to protect. **A still touch is still a touch**
  and opens the row below the finger, and a touch on top of the dots jumps to that page (docs/30, docs/90).
  **And the white part of a grid too, which was the one that was missing** (0.189.155, the owner: *"the UI Grid widget
  has to answer the swipe also on the white part without icons"*): a grid with app cells **is not a stop of the dial** —
  the cells are, one by one, and the grid's box is not traversed—, that is, a finger that ended between two cells found
  no widget and the page did not turn. The gesture now asks **which grid is below the point where the finger fell**
  (`ui_grid_under`, the same walk of the tree the dial does but looking at `__icon_grid`), and what falls outside every
  box is nobody's.
- **And the gesture that changes nothing does not repaint the list** (0.186.4, the owner: *"is the list redrawn even
  though it has not got dirty?"*): the focus the finger had taken on falling goes back to whoever had it, but **it is only
  drawn if it was another one**; a slide that finds no page and does not move the ring leaves the screen as it was
  (docs/30, docs/90).
- **And the side rules when in doubt** (0.188.1, the owner: *"it does not detect the left/right swipe well on the
  lists"*): a hand that slides sideways **always** drags somewhat down or up, and before the axis with more travel took
  the wall —a slide to the left with a bit of drag could come out as "down", which is the **previous** page, and the
  contact was left used up—. Now **up to forty pixels of drag are forgiven** (`kPageSwipeSlop`) and, since **0.188.5,
  the vertical no longer turns the page**: the page's gesture is the side and that is it, because with the screen rotated
  it was the vertical that took the gesture for real (the owner: *"to change page I want right/left not up/down"*). **A
  gesture that finds no page chooses nothing** and does not leave the contact used up (docs/30, docs/90).
- **And the rhythm of the screen is the screen's** (0.188.1): the kernel closes a contact when the chip has been silent
  for **three scans**, and the number of a scan comes from the chip's configuration (`0x8056`, twenty hertz on this
  unit, that is fifty milliseconds). With a window of thirty assumed milliseconds, a swipe of a hand broke into
  contacts of a single frame and the page only turned with a fast rub (docs/50, docs/95).
- **A slow touch is a touch** (0.179.29): the ceiling of four hundred milliseconds a `tap` had left a hole —a finger
  pressed for six hundred milliseconds and lifted still was neither `tap` nor `long`, and an app that reads
  `touch.gesture()` received nothing while the widget below clicked—. `held_ms` says how long it has lasted. A `long` is
  said while the finger is still there and **does not also count as a touch** when it leaves.
- **And another gesture closes the window of the touches** (0.179.29): a touch, a short slide and another touch came out
  as a `drag` and a `double`, because the window of the three hundred and fifty milliseconds did not look at what had
  happened in between. The touch that was waiting is said **before** the gesture that closes the window, which is the
  order in which it happened.
- **Without a screen**: the three calls answer `nil, E_UNSUPPORTED` and `sys.caps().touch` says `false`.
- **The frame is the app's view's, and not the chip's.** The chip counts in 540 × 960 and the page an app sees too, and
  on top **the right way up**: it was measured on 1/11 touching the four corners (docs/95, E-6) and the finger arrives
  where it has been put, with a single rotation that with the factory page (270) is worth zero. The conversion is done by
  the system in a single place (`turn_frame()` of `lib/kernel/src/touch.cpp`) and the `dx`/`dy` of the gestures come out
  already rotated: **an app never has to turn anything**. A finger that falls on the bar does not disappear and **is not
  counted as a finger of the page's first row**: it stays in the bar's frame while the gesture lasts —its `y` is the
  page's and it is above the view— and what is done with it belongs to the system, which is the one that knows whether
  it is a pull of the panel or a press of the time (docs/50, "The system panel").
- What the panel reads in a loop and writes the fingers and the gestures has it in front: `ui.touch()` returns the
  position and `ui.touch_progress()` the gesture being made there.

### The cable's terminal (0.190.222)

The owner: *"I want a complete migration of the shell to this serial terminal. Being able to move the cursor, do effects, and colours gives a lot of life :)"*.
What changes is **how the line is written on the cable**, and nothing of what is below: the shell keeps being the virtual terminal of this system
—the commands, the answers, the sessions, the `execute`— and whoever edits the line is the **IDF's `console` component**.

- **Who edits**: `linenoise`. Left/right arrows, Home/End, Delete, up/down through the history (sixteen commands), **tab** that
  completes with the shell's command table (`kCommandNames`, the same as `help`), and the hints in grey when there are any.
- **The answers have format, and whoever does not want colour does not get it** (0.190.238, the owner: *"make the output of the commands nicer
  with colours, text format, spaces, columns, bold, underlines... help could be quite pretty to consult. Or stats. mem needs us to round the
  values to bytes, Kilobytes, Megabytes...."*): six inks —a bold and underlined title in the prompt's cyan, a table head in bold, a row
  key, what is quiet in the grey of the middle of the screen, and the green and the red of the register for a yes and a no— and three aids (`title`,
  `row` of eighteen columns and `row_inline`). **Everything goes through the single writing door**, that is, `ansi off` takes the codes away and the text stays
  aligned the same. **The bytes are rounded to the unit that is said** (`human_bytes`: `984 B`, `1.4 KB`, `11.9 MB`, `3.7 GB`, with integer
  division and without floating point), and `mem`, `mounts`, `sessions` and `caps` become tables. `help` carries a title, the syntax in bold and colour, the
  tips in grey and a foot that says how to ask for a command; **and the syntax with three inks** (0.190.240): the name in the cyan, what
  has to be written `<like this>` in white and bold and what can be added `[like this]` in grey, with the brackets read one by one because there
  are nested ones. `ls` says the path on top, the type and the size in grey, the name of a folder in cyan and how many things there are at the end, and `stats` draws the
  calls in grey, the total and the mean in white, and the shortest in green and the longest in amber. And `free` and `history`, which came up in the tab
  without having any hand to answer them, no longer come up (docs/50, docs/70, docs/75). **`apps` was added to it in 0.190.277** (the owner: *"the apps command is missing
  colours"*), which was the only plain text table: the name in the cyan of what rules, the version in grey, the title in white, `[card]` in grey
  because it is a separate thing and `[needs …]` in the amber of a notice because it says that will not start here. **And `mem count` since 0.200.72** (the owner: *"find a way to be able to disable it easily in case everything goes too slow"*): the
count of the whole heap has three levels —`off`, `big` (blocks of 1 KiB or more) and `all`— and the command with no argument says which one it is in and what
it has counted, **or that it has counted nothing**, which is not the same as zero (docs/75). **And `mem blocks` and `version` in 0.190.289**
  (the owner: *"the "mem blocks" command has no colours. Look for the commands that have no colours"*): the list of blocks carries the title, the who of
  every row in the grey of a subject, the counts in the cyan of what rules, the units and the pointers in the grey of what nobody has come to
  read, and **the ones that do not fit in amber**; `version` puts the number in the cyan and the board in the grey. The rows have an aid of their own
  (`field_left` and `field_right`) because the padding of a column is counted in letters and not in codes. **What is still plain text**, because
  the answer belongs to another module and it has to be done module by module: `bt`, `wifi`, `ntp`, `provision`, `serial`, `panel`, `splash`,
  `hexdump`, `ansi` and `verbose` — `log` and `stats` already have colour (the line's level and the meter's palette).
- **And the history survives the restart** (0.190.236, the owner: *"but using the disk preferred by the user, if there is an SD installed, it is the SD to
  avoid damaging the flash"*): it is saved in **`/<disk>/data/history.txt`** when the session closes —not on every command, which would be a disk write
  per key— and it is loaded again when the terminal turns on. The disk is the person's **preferred** one (`cfg auto|sd|littlefs`, the row
  *Preferred disk*): with a card the file lives there and the flash is not written, and without a card it goes to the flash, which is all there is. The two
  copies of the history —the terminal's and the file's— are the same: `linenoiseHistorySave`/`Load` and that is it (docs/50, docs/70).
- **The prompt is drawn by whoever edits**: the shell leaves the text and does not write it (or there would be two, and the kernel's would stay below the line).
  It goes with **colour** —cyan for `lunok> `, yellow for `lua> `— because the terminal speaks it; **the register is still plain text**
  (`CONFIG_LOG_COLORS` is still off) and what was taken away in 0.190.92/0.190.187 does not come back anywhere else.
- **`clear` clears for real** (`ESC [ 2 J` and the cursor at the top) when there is a terminal; without a terminal, forty line breaks as always.
- **The probe is asked once, before switching the editor on**: `linenoise` measures the width and the prompt by asking the terminal (`␛[6n`) and waits for the
  answer; if the other end is not a terminal, the first character of every line would eat the probe. That is why it is asked first with
  `linenoiseProbe()` (half a second, without blocking) and, if nobody answers, **there is no terminal and the shell stays with its own editor**.
  Espressif's REPL (`esp_console_new_repl_uart`) is not used: when the probe fails it stays with a `fgets`, which is worse than what this
  house already has. **Practical consequence**, and IDF 5.1's documentation says it (*Console → Line editing*): a monitor that only
  shows the raw bytes of the port cannot live with the editor, and the ones known to work are **GNU screen, minicom and
  `esp-idf-monitor`** (`idf.py monitor`). With `pio device monitor` there are none and what is left is the usual editor (docs/50, docs/85).
- **It is asked whether the terminal speaks codes, and it is said** (0.190.223): the probe not only decides whether the editor turns on, but **its
  answer is the datum** `IConsole::speaks_ansi` —that the other end understands the cursor, the colour and the screen clear—. The prompt with its
  colour and `clear` ask that, and **not** whether there is an editor: they are two things and a band can have one without the other. And the register says it
  in both directions —`[I][CONSOLE] the terminal is up and speaks ANSI` or `[W][CONSOLE] the other end of the cable does not answer escape
  codes (no terminal)`—, because whoever looks at the register with the board in their hand has to know whether what fails is the cable or the driver. **The
  `ansi` capability of 0.190.187 does not come back**: that was a permission to write codes from outside, and this is a datum for whoever already writes the
  ones that are theirs (docs/50, docs/85).
- **Where it is**: `IConsole::has_a_line_editor`/`speaks_ansi`/`start_the_terminal`/`set_the_prompt`/`take_a_line` in `pal/pal.h`, the terminal in
  `pal_esp32/src/console_line.cpp`, and in the kernel the turn chooses between **lines** (terminal) and **bytes** (`feed`, the usual one) once per
  turn and never both (docs/50).
- **And what is lost**: `Ctrl+C` and `ESC` belong to the editor (they abandon the line, which is what a terminal does); the **three ESC** that stopped a
  radio job and the "any key" that stopped `log follow` become a line (Enter). On the emulator and on the screen console nothing
  changes: there is no terminal there and the byte path is the usual one (docs/85).
- **A debt that shows more**: the Bluetooth keyboard enters its keys through `shell::feed`, that is, through the byte path, and with the cable terminal
  up there would be **two editors on the same screen**. The keyboard in the air should enter through the same door as the cable;
  it is said and pending (0.190.223).
- **`terminal`, which asks again** (0.190.230): the probe is made once at boot and the session remembers it; if the monitor appears
  later —the case of flashing and opening it by hand—, `terminal` makes it again right now, switches the line editor on if it answers and decides the
  colour again (`cfg/ansi` and the answer). If it does not answer, it says so and everything stays as it was (docs/50, docs/85).
- **The palette is the 256-colour one** (0.190.229, the owner: *"I want a 256-colour ANSI monitor terminal"*): `ESC [ 38 ; 5 ; N m`, with **51**
  for `lunok> `, **220** for `lua> ` and, in the register, **196** for `[E]`, **214** for `[W]`, **41** for `[I]` and **244** for `[D]` —only the
  three characters of the level, not the whole line—. **Colour is a layer that is put after the filter**: what enters the filter is what
  the system has written, and what comes out of it is what reaches the line (docs/50, docs/85).
- **Colour is a switch and it belongs to each terminal: `ansi on|off`** (0.190.226, the owner: *"all the outputs have ansi, but with this option
  it is filtered before sending to the line"*, and 0.192.45: *"the value of ansi (yes/no) has to be per terminal, not global for the system"*). The code carries the
  codes always and **`shell::filter_ansi`** takes every sequence `ESC [ … <letter>` away before it reaches the line when the switch says `off`; it is applied
  to the only door of the kernel towards the console and also to the line of the register.
  - **On the console** the switch is `g_ansi`, it is saved in `cfg/ansi` and it is born `on`; **the boot sets it to `off` by itself if the console does not speak
    codes** (`speaks_ansi`), without touching the preference, and it says so in the register. `ansi` alone says the state of the session and the saved one; `ansi on` in a
    monitor that is not a terminal warns that the codes will reach it written out.
  - **Inside a session of an app, no**: every session has its own switch (`Session::ansi`), **it is born plain text** and `ansi on|off` only changes
    the one of that tab —neither the console's, nor the preference, nor the others—. It is what makes Lua's `shell` never see a code: the
    answer of a command is what is read on a page, and an `ESC` there is a row of letters nobody has asked for (docs/30, docs/50).
  - **And `clear`**: with colour off it cannot clear with codes —the filter would eat them— and it makes forty lines go up (docs/50, docs/85).
- **`log follow` stops with a line when there is a terminal** (0.190.226): `Control+C` and `Escape` belong to the editor and the register learned
  nothing; with the cable terminal what arrives is **Enter**, and it says so when it starts. While it lasts, **the prompt leaves** (the editor had already
  drawn one, and a `lunok> ` in front of the register is rubbish) — without a terminal, the usual key (docs/50).
- **The session counter counts lines and not keys**: five minutes with nothing is a session that closes by itself (0.190.184), and with the
  terminal what counts is **the last finished line** —the keys are the editor's and the kernel does not see them—. A person who types for more than five
  minutes without pressing Enter would find the session closed and the line lost; it is the price of not having two readers and it is said (docs/30, docs/60).
### The system panel: the gesture of the bar (0.179.22)

The system bar is the strip at the top of the screen, and **the finger that falls on it is the system's** (docs/50). Since this
version, **dragging it downwards opens the system panel**: a white card of the rows that its keys need (a third of the page
until 0.192.24) that is below the bar, with the line that closes it and the handle at the bottom border —the shape of the
system bar, which is the grabber of the way in: the ways back are a touch outside the card and a slide upwards that begins
there (0.179.42, 0.179.49)— and, inside, **seven keys in two rows** since 0.192.24 (and **eleven in three rows** between
0.190.219 and 0.192.23): on top the four that stop the board —`Poweroff`, `Sleep`, `Reboot` and `Lock`— and, hanging from the
handle, the row of the radios —`Bluetooth`, `WiFi` and `GPS`—. **The four that navigate —`Settings`, `Home`, `Close` and
`Back`— are on the bottom card since 0.192.24** (the owner: *"All the row buttons of Settings have to go down: Settings, Home,
Close and Back to the bottom system panel"*), in the order of 0.189.158 and with the same drawing, and what they know and what
they do keeps being `panel`'s (`a_page_key_is_there`, `press_a_page_key`) so that there are not two ideas of the same key
(docs/30, docs/50). Until 0.189.150 the card was the cross and the arrow at the two top corners and a row of four in the
middle. **The ways of closing it are all the person's: a touch outside the card** —on the page below or on the bar it hangs
from— **or a slide upwards that begins there**, and nothing else (0.179.42, 0.179.49).

- **What is a pull and what is not**: the finger has to fall **on the bar** (the 48 top rows, which are not any app's) and go
  down **60 pixels or more, and more than it has moved sideways**. A pull that begins one row lower belongs to the page and not
  to the system: same length, same direction and the app reads it with `touch.gesture()` as always. **The 60 pixels are counted
  on the finger's movement and not on the view's**: a finger that falls on the bar stays in the bar's frame while the gesture
  lasts, that is, dragging a hundred pixels is a hundred and not a hundred minus forty-eight.
- **While the card is there, the page is not**: `ui.present` and `ui.present_all` **compose what the app has drawn and do not
  send it to the screen** —the frame would stay below the card and would have to be erased again—, the widgets of the page **do
  not receive the finger** (they hear the lift, not the press) and **no gesture reaches the app**: the system keeps all of them.
  It is the same decision as the three taps and the closing pinch: a thing the system shows and governs cannot be undone by an
  app that does not see it.
- **And when the card leaves, the page comes back whole**: a single `gc16` of the whole view, which erases the card's ink and
  shows at once the frames the app had made in the meantime. An app does not have to do anything for that —there is no new
  event and no new call from Lua—: the system gives it the page as when an app changes.
- **If the page goes, the card goes with it**: changing app, turning the screen, changing the size of the view or going to full
  screen drops the card without drawing anything, because the change behind it already washes the screen, and it says so in the
  register (0.179.42). **In full screen there is no pull**: the bar is not there and the gesture does not exist.
- **And an app cannot close it, and on top of that it does not run there** (0.179.42): the card hangs from the bar, the fingers
  on it are the panel's and the page's ink is held back, that is, the app's turn is a turn below a page nobody looks at. While
  the card is there the kernel **does not run the app's coroutine** (`shell::poll_app`), nor the blinking cursor, nor the
  present of the keyboard band: the app is **paused** and comes back where it was when the card leaves. The owner asked for it
  like that: *"once the dropdown is on the screen the app stays paused … It is left as it was and the execution of the lua app
  is resumed"*. It is what makes it so that **no app can close the panel**: there is no path by which an app brings down what
  the system has on top (docs/30).
- **The corner button closes the front app, and now it closes it for real** (0.179.23, and 0.185.0). The owner: *""Close" has
  to close the app, not go back, that is what "Back" is for"*. Until 0.184.0 the touch went through the single way out of a
  page (`shell::leave_one_page`), which **brings back one view** when there is one on top and leaves the app open; now it goes
  through `shell::close_the_app`, which closes **the whole app** with the views it has on top and makes the page that opened it
  come back. A launcher is never closed (the system asks before drawing) and, if the door does not open, the card stays where
  it is. The card goes with the app that is closing: if there is already a page that has to wash the screen, that is the one
  that erases the card and the closing does not pay two passes; if not, the page below comes back whole.
- **And the arrow brings back one view** (0.179.52). The owner: *"Add a "back" button to the sliding panel of the system bar.
  To throw the app to the previous view. On the left part of the panel, on the right the "close" as until now. The back has to
  be an icon, like the close"*. The touch invents no path: it asks `shell::go_back_one_view`, the same door as the
  large-to-small pinch, that is, the app receives the view it pushed, hears `on_back(depth)` and draws the one below again. The
  card lets the page go **without drawing** and declares that the system owes the whole page, and the `present` the app makes
  inside its `on_back` is the one that washes the screen and takes the card away: one pass and not two.
  **How it is drawn today** (0.185.1 and 0.189.152): the mark is the chevron `U+F104` of the clipart —`data/res/icons/back.png`,
  drawn by `tools/iconart.py`— and the word is `Back`, in two steps, below the mark; it is the **third of the four keys of the
  bottom row** (96 × 104), next to the house, and it is not drawn when there is no view below. What is left of the first
  version is the history: it was a square of sixty-four at the left corner (`kBackLeft` and `kCrossRight`, both twenty-four)
  and its word was an **arrow `←`** of a single byte —`0x81`, the code CP1252 leaves empty and that the face answered with
  `U+2190` (0.158.0), because here a text is **one byte per character** and the three UTF-8 bytes of an arrow were three
  characters (`â†↓` on the screen, which is how it was found)—, and the clipart chevron replaced it when the marks of the
  system became drawings from the disk.
- **And with a single page the arrow is not there**: an app that has not pushed any view has nowhere to go back to, and a
  button that cannot do anything is worse than no button —the same rule as the cross on a launcher (0.179.25) and as the
  house when you are already there (0.189.153)—. The system asks it before drawing (`apps::views() > 0`), and the key's place
  on the card is paper: a touch there is a touch on the card.
- **And the keys are the same button, without borders** (0.185.0, the owner: *"add to the sliding panel … the Reboot, Poweroff
  and Settings icon … these buttons should have no borders, the icon is all that is seen and like any button it sinks when
  pressed"*). **The eight keys of the card go in two rows since 0.189.151** (the owner: *"At the very top Poweroff, Sleep,
  Reboot a bit smaller (slightly, not as small as "Home" is now) at the upper part of the panel. At the very bottom Home,
  Close and Settings in the size that PowerOff Sleep and Reboot have now"*, and then *"Let's put them in order: "Home" always
  in the centre: Settings, Home, Close. Put the lock with poweroff, sleep and reboot: Power off, Sleep, Reboot, Lock"*,
  *"Back next to home"* and, when the arrow ended up next to the house, *"in the system dropdown panel "Back" is next to
  "Home"... let's put it like this: Settings, Home, Close, Back"* (0.189.158)): **on top, the four that stop the board** —
  `poweroff`, **`deepsleep` (the moon, 0.189.25)**, `reboot` and **`lock` (the padlock, 0.189.151)**, in that order: the sleep
  between the power and the restart, which is what the owner asked for with *"you add it to the system dropdown panel between
  the poweroff button and the reboot one"*, and the padlock at the end—, of **104 × 88** (the mark on top and the word below,
  a bit smaller than the ones below); **at the bottom, the four of the system** —`settings` (cogwheel), `home` (**the
  house**, 0.189.139), `close` (the cross) and `back` (the arrow), in that order since 0.189.158: the two that go somewhere
  on the left and the two that close on the right, with the cross before the arrow because closing is what is left when going
  back is not there—, of **96 × 104**, the size the four in the middle had. **These four are no longer on this card**
  (0.192.24): `panel_low` draws them, next to the bottom strip, with the same size, the same mark and the same word, and here
  the seven of the top stay with the row of the radios hanging from the handle so that the third of the card is not left with
  a band of empty paper (docs/50).
  All of them with `framed = false` and `icon` at the same key of the system: the card's paper is their face, the mark is all
  the ink there is, and **the button sinks by turning over** when the finger is on it (one `du` pass of the key and then the
  action). They are all computed in a single table (`key_is_there`, `key_box`, `key_icon`, `run_the_key` —the four bottom ones,
  in `panel_low`, with the same table and the actions of `panel`, 0.192.24—) and the one that cannot do anything is not drawn
  nor can it be pressed —the house without `cfg home`, the wheel without `cfg settings` and **the padlock without `cfg lock`**
  (0.189.150)—. **And the moon comes out when the board can come back from a deep sleep** (`power::can_deep_sleep()`): the
  time of an alarm or **something that wakes the chip**. On the T5 E-Paper S3 Pro nobody said the latter and the key
  disappeared when the alarm queue was empty —which is the normal case—; since 0.190.97 the board declares it, and since
  0.190.102 what it declares is **the finger on the screen and the alarm** and not the key: the BOOT of this board is a
  *strapping* one and waking it is a reset, that is, the key that asked to come back left the pin low and the board booted in
  download mode (docs/45, docs/50). The restart and the power off go through **the same path as the console**
  (`shell::reboot` and `shell::power_off`), and **`settings` opens the settings app, and which one it is is said by `cfg`**
  (0.189.109, the owner: *"Link the Settings button of the system dropdown panel with the app <id: settings> If the app is not
  there nothing happens"*): the key reads `cfg settings <id>` —`settings` by default, and `none` for a wheel that does nothing—
  and **looks at it before asking for it**, because the shell closes the front page before starting the one it is asked for and
  a name that is not on the disk would leave the board at the prompt with the page that asked for it in nobody's memory. A
  wheel that does not find the app **does nothing** and says so in the register (`there is no app 'x' on this board`), and when
  it finds it, it asks for it with the page behind (`back`), so that closing the settings goes back where it was (docs/30,
  docs/40, docs/45). **The padlock is the same door** (0.189.151, `open_a_chosen_app`) and goes with the ones that stop the
  board: it opens the page `cfg lock` says —`device_lock` by default, and `none` for a padlock that covers nothing— and decides
  nothing about the lock: the three moments in which the system covers itself are `kernel::lock`'s, and this key is the person
  asking for it now (docs/30, docs/60).
- **And the marks are drawings from the disk, made as in PaperOS** (0.185.1, the owner: *"make the icons of the buttons of
  the system dropdown panel again, use the same you did with PaperOS"*). `tools/iconart.py` draws every mark in a box of 448
  units —one function per mark, the palette of sixteen tones with names, the ink border of 15 units that the reduction does not
  swallow— and saves two things: the **master** in `tools/icons/system/` and the **64 × 64 icon** in `data/res/icons/`, which
  is what the disk carries. The kernel reads `/res/icons/<name>.png` (`ui::picture_of_a_mark`), decodes it and writes it on the
  key's face **mapping the levels** —the drawing's paper is the face and the ink is the mark, and turned over when the key
  sinks—, and if the file is not there it draws the lines this system had (`ui::draw_icon`), which is what a board without the
  folder sees. **The key sinks while the finger is on it** (0.185.2): the contact of the last turn is the one that turns it,
  and a finger that stays on it for a second is also a touch, that is, the `long` gesture does the same as the `tap`
  (docs/45, docs/92).
- **And the marks are clipart, not a drawing of mine** (0.185.2, the owner: *"use a clipart, clearly you are not drawing like
  you did the other day in PaperOS"*). The first attempt drew them with primitives and what came out was a set of house icons;
  what the paper project does for its interface is **take them from an icon family** (Font Awesome, with `tools/make_keys.py`
  already doing it for the five letters of the clock). `tools/iconart.py` now rasterises the glyphs **`angle-left` (the
  chevron of 0.189.33), `times`, `cog`, `redo`, `power-off`, `moon` and `house`** of **Font Awesome Free** (5.15.4, and the
  seventh when it is the only one there is: `U+F015` is the house in both), fits them to 80 % of the box and saves them the
  same: master of 448 in `tools/icons/system/` and icon of 64 in `data/res/icons/`. `--only <name>` remakes a single mark,
  which is how the house was added without touching the six the owner had already looked at. **Licences**: SIL OFL 1.1 glyphs,
  CC BY 4.0 icons, credit in the `README`.
- **The three radio keys, and what they say** (0.190.219, the owner: *"Put 3 new icons in the system panel: A bluetooth icon to
  turn on/off, a wifi one and a ble-mesh one"*, and the third is **GPS** since 1.0.13, when the mesh left the system). They are
  the third row of the card, in the middle, and they are the only keys of the system that **have a state**: `Bluetooth`, `WiFi`
  and `GPS`, each with its mark and its word, and **the ink is the state** —black when the thing is on, grey when it is not—,
  which is the same pair of tones of the whole card and not a new switch. Each key turns on and off **the path the prompt
  already has**: `cfg::set_bt_on` (the one of `cfg bt on|off`), `cfg::set_wifi_on` (the one of `cfg wifi on|off`, 0.190.221) and
  `cfg::set_gps_on` (the one of `cfg gps on|off` and the one of the app's button, 1.0.13). In all three **what is read
  afterwards is the result and not the wish**: a radio that does not start undoes the choice and says so in the register.
  - **The wifi one is a switch since 0.190.221** (the owner: *"It is quite simple... the same as cfg/bt cfg/wifi on/off. If
    you turn the wifi on (you go to "on") it is off at that moment, it is initialised"*): its ink says what `cfg/wifi` says,
    turning it on **starts the radio** if it was not (the driver stays installed and what is turned on and off is
    `esp_wifi_start`/`esp_wifi_stop`) and turning it off releases whatever there was. The first attempt connected to the saved
    network, and on a board with no saved network that was a reaction that reached nowhere. **What keeps being true** is that
    this system uses the network and releases it when the work is done: the switch says "the radio can work", not "connected",
    and that is why it does not turn off by itself when a task ends.
  - **And the three are not there if the board cannot do them**: `bt::available()`, `net::available()` and `gps::available()`
    are the same honest question as the cross on a launcher and the moon of a board that does not know how to sleep —a key
    that says it can turn on a radio in a build that does not carry one says a thing that is not (0.179.25)—.
  - **And the key is always black: the state is said by a ring** (0.192.46, the owner: *"The buttons of the upper system
    dropdown panel: Bluetooth, Wifi and the other have to be always visible, black colour and a black ring around (without
    black fill) and if it is activated a white icon with a black filled ring. Make the icons a bit bigger"*). Before, the ink of
    the mark and of the word was the state —black on, grey off— and a grey word on paper read as a key that cannot be pressed,
    which is the only thing this card never draws. Now **the three are always seen in black** and what changes is
    `kMarkRingOff` (a ring of three pixels around the mark, without fill, with the mark in the same ink) and `kMarkRingOn` (the
    filled ring and the mark in the paper). The ring is an option of `ui::paint_a_button` —`kMarkPlain`, `kMarkRingOff` and
    `kMarkRingOn`—, that is, the drawing of the ring and the one of the key are a single one, and a `ui.button` of an app does
    not see it (docs/30, docs/92).
  - **And inside the ring, the mark is the one of the lines and not the one of the file** (0.192.46): `picture_of_a_mark` puts
    the drawing's paper over the whole **frame** of the PNG —that is how an image of one level is put over a face—, and inside
    a ring those four corners are a rectangle that sticks out of the disc (found on the emulator with Bluetooth and WiFi:
    square background, round ring). The three radios have their drawing of lines in `ui::draw_icon`, that is, the ring keeps
    the drawing and that is it.
  - **Where they are and how they fit**: the row is of three keys of 156 × 100 with sixteen of air —a hundred, and not
    eighty, since 0.192.46: the ring takes a band of three pixels and the icon has to stay a bit bigger than before, not
    smaller, that is, the key grows by what the ring takes (the mark goes from 58 to 68 pixels of box)—. **Since 0.192.24 they
    are two rows and not three**, and the row of the radios **hangs from the handle**: `switch_row_y()` puts it at
    `card_height()` minus the block of the handle and of the line, and that way no band of empty paper is left below it. **And
    since 0.192.25 the card is these rows and that is it** (the owner: *"Now the panels are very big for the content they have,
    right?"*): `card_height()` stops being the third of the screen and becomes what the content asks for —two hundred and forty
    rows on a screen of nine hundred and sixty, against the three hundred and four of before—, with the third only as a
    ceiling for a screen lower than the keys (docs/30, docs/92).
  - **And their marks are of the same clipart as the other eight** (the owner: *"I don't know where you got these new buttons
    from but they have nothing in common. Look in fontawsome"*): the Bluetooth rune is **`bluetooth-b`** (`U+F294`, the rune
    alone and not the square badge of `U+F293`), the fan is **`wifi`** (`U+F1EB`) and the receiver's sight is **`crosshairs`**
    (`U+F05B`, the ring with the four marks and the middle point, which is the drawing of `bar_icons::kGps` and the one of the
    app's icon; `location-crosshairs`, `U+F601`, would be the good sister one and it is paid, and the clipart of this project
    is the Free one —1.0.13—). `tools/iconart.py` rasterises them like the others —the master of 448 in
    `tools/icons/system/` and the icon of 64 in `data/res/icons/`, which is what the disk carries—, and **the Bluetooth is in
    the `brands` family of the clipart** and not in `solid`, that is, an entry of the table of `MARKS` can say its family
    (docs/45, docs/92). `ui::draw_icon` draws the three of them with the primitives of this tree when the board has no `/res`,
    which is what it already does with the other eight (docs/50).
- **And the eight keys carry their word** (0.185.3, the owner: *"add text for the buttons; "Back" and "Close" next to the icon
  … on the Settings, Reboot and Powerdown buttons put text below each icon"*). **The word is inside the button** and not
  outside, that is, pressing the name is pressing the key, and since 0.189.151 **the eight are of the same drawing** —the mark
  on top and the word below, inside the same rectangle— because the card is of two rows of a single kind: 104 × 88 the top
  ones and 96 × 104 the bottom ones. The wide corners of 0.185.3 —`← Back` and `Close ✕` of 190 × 64, with the mark at the
  outer border— and the separation of forty-eight pixels that the owner's drawing marked with `|||` went away with the row of
  four in the middle. The word goes at **two steps** of the system face: at one step it makes eleven pixels and is not read
  (measured on the emulator), and at two the widest one, `Poweroff` —ninety-one pixels—, fits in a key of ninety-six
  (docs/30, docs/92).
- **And the house, the second of the bottom row** (0.189.139, the owner: *"We will add a new button to the system panel, an
  icon of a house to start HOME APP"*): `Home` opens **the home page**, `cfg home <id>`. With a page below it asks for it like
  the wheel (`ask_run` with `back`); **with no page it starts it**, which is the case that makes it necessary: a board that
  comes back from a sleep with nothing in front. **And the key is not drawn when you are already at home** (0.189.153, the
  owner: *"No, the home one should not come out if we are at home, just as the back does not come out if there is no back or
  Close either if we are at home"*): the house of the card is a way **to** the page of the start, and a page that is already
  in front has nothing to be asked of it —the same rule as the arrow with zero views and as the cross on a launcher—. Between
  0.189.140 and 0.189.152 the key was drawn there and started it again, which is how an *"I don't see the home button in the
  panel"* was answered on an emulator that boots **over the launcher**: what was gained with that —a way out for a stuck home
  page— is lost, and what is gained is a card that does not show keys that take you nowhere. If `cfg home` names no app the
  key is not there either, because there is nothing to open (docs/30, docs/40, docs/45).
- **And a board with a home page never runs out of page** (0.189.139): closing the app —the cross of the card, a pinch, the
  three taps— when there is no app that asked for it left **the prompt** in front, which on a board without a cable is a
  screen with a page nobody has drawn: the bar answered, the card opened and all the keys said there was no app to ask. The
  way out now ends at `cfg home <id>`, like the boot (docs/30, docs/40, docs/90).
- **And over a launcher the cross is not there** (0.179.25): the launcher is the only page that is not left, and a button that
  cannot do anything is worse than no button. The key's place on the card is paper, and a touch there is a touch on the card,
  which does nothing (0.179.42). The system asks it before drawing (`shell::the_page_in_front_can_be_left`, the same question
  the way out asks) and does not guess it from the app's name: it is said by `"launcher": true` in the manifest (docs/40).
- **The rows of the card are its own** (0.179.42): a touch **on top** of the card does not close it —the rows of switches
  that will come will take their own touches, and a touch that discards the card would be a switch that can never be
  pressed—. What closes it is a touch **outside** it. If the card closes for something that is not a finger, it says so in
  the register (`the card went with the page it was over`), because it was a closing that could not be explained with what was
  in the log.
- **And a slide upwards that begins outside it** (0.179.49): the same gesture the page below would use to scroll, and that is
  why 0.179.42 took it away —but since 0.179.42 the page **does not run** while the card is there, that is, there is nothing to
  scroll there and the finger can only be saying that the card should go—. They are forty pixels upwards and more upwards than
  sideways. **A slide that begins on top of the card does not close it**: those rows are the card's, and it is the usual rule
  (the owner of the contact is decided where the finger falls). The owner asked for it with the board in his hand: *"also add
  the swipe up from outside the panel, which makes the closing much more natural"*.

## `imu`

The inertial sensor: **the Matrix carries one** (MPU6886, on the internal I2C, docs/50) and the ATOM Lite does not. A single
call, because the three things the chip answers arrive in the same reading and an app that wants to orient itself wants all
of them at once.

| Call | Returns | Notes |
|---|---|---|
| `imu.read()` | `{ax, ay, az, gx, gy, gz, celsius}` or `nil, error` | Acceleration in **g**, turn in **degrees per second** and the chip's temperature in **°C** |

- **On a board that does not have one, `E_UNSUPPORTED`.** The call is there all the same and what it never does is return
  zeros: a zero means "flat and still", and an app could not tell it apart from "there is nothing here".
- **`E_IO` if the chip does not answer.** It is a chip on a shared bus and it may not answer; then the call returns the error
  instead of staying waiting.
- **It returns at once and it is not a promise**: the reading is on the same chip and there is nothing to wait for. An app
  that wants it every 100 ms says so itself with `sys.delay(100):await()`.
- **The three things of the same reading** are on purpose: taking acceleration and turn in two calls is two samples of two
  different instants, and an app that computes an orientation does not want that.
- **The axes are the chip's, and the direction of each one on this board has not been measured yet** on the hardware
  (pending). An app that depends on it has to be able to check it in a second, and that is why the one there is, `tilt`,
  **shows the numbers on the console** as well as drawing the light.
- **It is not nine axes**: there is no compass or magnetometer, that is, the orientation that can be taken from it is the one
  of gravity and of the turn, not the one of north.
- **The sensor is not the system's and has no policy of its own**: it is only read when an app asks for it. There is nothing
  started in the background and no periodic sampling.
- With `sys.caps().imu` an app knows whether all this exists before asking for it.

## `button`

The button: **the only thing a person can press** on this board (docs/50).

| Call | Returns | Notes |
|---|---|---|
| `button.count()` | integer | How many keys the board has: **1** on the ATOM and **3** on the Paper |
| `button.list()` | table | **All** the keys described: `{key, face, spot, kind, group}` of each one. It is what an app reads once at the start |
| `button.info(key)` | table or `nil, error` | The same description of one key; one that is not there gives `E_INVAL` |
| `button.wait([ms])` | **promise** | It resolves with `{key, kind = "press"\|"long", held_ms}` of the first key pressed; **20 000 ms** by default |
| `button.press(key)` | `true` or `nil, error` | **A key nobody has pressed** (0.200.5): the key goes through the same path as the board's edge —the dial, the promise and `on_button`—, that is, a page that only listens to keys can be moved from the cable. The number comes from `button.list()`; `ui.key` puts the name there (`centre`, `up`, `down`) (docs/30) |
| `button.down(key)` | boolean | This key is pressed **now** (it is read at the moment of asking) |
| `button.held(key)` | integer | How many ms it has been pressed, or `0` if it is not |
| `button.subscribe(fn, [mode])` | integer or `nil, error` | **The app enters the queue of the keys** (0.180.0): `fn(e)` receives every event as `{kind, key, spot, held_ms}`, and `mode` is `"cascade"` (default) or `"exclusive"` |
| `button.unsubscribe([handle])` | boolean or `nil, error` | **Leaves the queue** (0.180.0). With no argument it gives its own place; with a number it only accepts it if it is its own |
| `button.handle()` | integer or `nil` | The number of the app's place in the queue, or `nil` if it is not there (0.180.0) |
| `button.software()` | boolean | **Whether this box has a button under the screen** (0.190.110): true means the system makes it **one more key** —the last of `button.list()`, face `front` and spot `centre`— when *Use software button* is on in the Input tab. It is the second button of this board, which is no button: a circle drawn in the box that is pressed through the screen (docs/50) |

```lua
local press = button.wait(10000):await()
console.print('kind ' .. press.kind .. ', held ' .. press.held_ms .. ' ms')
```

- **Key 0 is the main one**: on the ATOM it is the only one there is and on the Paper it is the **central** one, the one in
  the middle of the dial. The others are the app's, except on a page with focusable widgets: there the system uses them to go
  from one widget to another (see `UIButton`, above).
- **And there is a board where the keys are not for the page** (0.190.103, the owner: *"on this board we only have one real
  physical button, it is no use for focus. On this board there is no focus option for buttons"*): on the T5 E-Paper S3 Pro the
  system does **not** use the keys to move the ring nor to press the widget that has it, because what there is is one real
  button —the chip's BOOT— and the second key is the expander's, and neither of the two is made for that. That is, **every
  press belongs to the app** (`button.wait`, the queue or `on_button`) also on a page with widgets, and the ring is moved with
  the finger. The board says it (`keys_are_for_the_page`), and the three presses that close the app lose nothing there: they
  are counted **before** the queue (docs/50).

### The bottom strip (0.190.287)

**The system has a second strip, of twenty rows, at the foot of the screen** (the owner: *"We will add another system bar at
the bottom. This will make the view of the applications a bit smaller"*). It is white, with the line of two pixels on top —the
edge it shares with the page— and for now there is nothing drawn inside. What it does is **reserve the band**, and it has
three consequences an app will notice:

- **the view is twenty rows shorter**: `ui.caps()`, `ui.height()` and `ui.canvas().height` give 892 and not 912 on the Paper,
  and an app that is made from `ui.caps()` already comes out right (docs/30 § the view);
- **the finger that falls there is the system's**, like the one of the top bar: it does not reach any widget of the page, **it
  does not write any letter of the keyboard band** and **it does not press the false button under the screen**
  (`cfg swbutton`), which was what caused mischief in that band. The owner is decided with the row where the finger falls and
  the strip goes **before** the band and before the button (docs/50);
- **an app that asks for the whole screen has neither of the two strips**: `ui.full_screen(true)` takes both and the canvas
  becomes the whole page again.

The gesture of the **second sliding panel** (a slide upwards that begins there) is not there yet: what there is today is the
strip and the owner of the contact, which is what will make, the day it is there, the gesture be read here and **not reach the
app**, as happens with the top panel (docs/30 § the system panel).
### Where each key is, and how it is made

An app does not have to know GPIO or key numbers: what it has to know is **where** the key is and **what** it is. The system
says it with the same words on every board:

| Field | Values | What it means |
|---|---|---|
| `key` | integer | The key number, the same one passed to `down`/`held` |
| `face` | `"front"`, `"back"`, `"left"`, `"right"`, `"top"`, `"bottom"` | **The face of the box** it is on: the board is a box of six faces |
| `spot` | `"centre"`, `"up"`, `"down"`, `"left"`, `"right"` | **Where, inside that face**: the middle and the four sides |
| `kind` | `"simple"` or `"compound"` | **How it is made**: a single key, or several of a single component |
| `group` | integer | The keys of the **same component** share a group number |

What it is for: an app gives **a role to a position**, not to a number. The one in the middle of the face is the same
position on a single button as on a dial of three, and what up and down do must not change because the board has one key or
three:

```lua
local keys = button.list()          -- {key, face, spot, kind, group}
for i = 1, #keys do
  local key = keys[i]
  if key.spot == 'up' then ... elseif key.spot == 'down' then ... end
end
```

- **`kind` is not a detail**: the ATOM's button and the Paper's dial are the same contact and they are not the same thing to
  touch. `"compound"` says that those three keys are **a single component**, and `group` says **which**: a board with two
  separate buttons and a dial would have two groups.
- **The positions are the board's and not the screen's**: the key is where the contact is, and the rotation of the view
  (`ui.rotation`) does not move it (docs/50).
- **One board can say `up`/`down` where another says `left`/`right`** (0.181.2): the Paper's dial has its three keys in
  vertical and calls them `up` and `down`, and an app that writes `spot == 'left'` hears nothing on this board. You read the
  `spot` and treat the pairs as what they are —up and left are the same "backwards", down and right the same "forwards"—,
  which is what the system does with the dial.
- `button.list()` returns an empty table on a board without keys, and `button.info` of a key that is not there gives
  `E_INVAL`: neither of the two invents anything.
- **If the page has widgets, the dial is the system's**: `up`/`left` go to the previous widget, `down`/`right` to the next one
  and `centre` activates the one that has the focus, going all the way round. These presses **do not reach** `on_button`; the
  app receives them as `on_focus` and `on_click` of the widget. If no widget is focusable, the dial belongs to the app again
  and none of this changes.
- **There are three ways of receiving a press and the app chooses them**:
  1. **Waiting for it** with `button.wait(ms)`, which is a promise: the app does not freeze, the kernel keeps turning and the
     rest of the system works (docs/30).
  2. **Receiving it** with the hook **`on_button(kind, held_ms, key)`**, which is called between two turns with the coroutine
     suspended —exactly like `on_alarm`— and therefore **cannot wait**. The key goes **at the end** on purpose: an app written
     for the ATOM that declares `on_button(kind)` or `on_button(kind, held)` keeps working.
  3. **Asking for it** with `button.down(key)` and `button.held(key)` inside the app's loop, which is what is needed to
     repeat while a key is held.
- **If there is an open wait, the wait wins**: the hook is only called when nobody is waiting, and that way an app does not
  receive the same press twice. **And the promise is resolved on the next turn**, which on a board with keys is ten
  milliseconds at most (0.179.21, docs/10): before, the whole term of the promise could be waited for, that is, a
  `button.wait()` of twenty seconds was a button that did not answer until the twenty seconds were up.
- **`kind` is `"press"` or `"long"`**: `"long"` arrives **once**, when the press passes **1 s**, and not when the finger
  lifts.
- **The system keeps the closing gesture, and only of the main key**: **three taps within 1.5 s close the front app**, and
  they are counted **before** notifying the app, that is, no app can swallow them. It is the same gesture as three ESC on the
  console, with the same window, because a person should not have to remember two. The third tap **does not reach** the app:
  it closes it. **Three taps of a side key close nothing**: they belong to a menu, not to a way out. **On a page with
  focusable widgets the centre is Enter** and the three taps are three activations, not a way out: the emergency exit is
  `ESC` or a `Quit` widget of the app (docs/90).
- **The repeat is not the system's, it is the app's.** What a held key does depends on what the key does —a keyboard repeats
  letters, a volume key repeats steps, a menu key repeats nothing— and that is why the system only says **whether** it is
  pressed and **for how long**; the rhythm is put by the app. The `keys` app is the example: the first repeat at **500 ms** and
  then every **125 ms**, which is the rhythm of a keyboard. And it asks `button.count()` before drawing anything, that is,
  the same app works with the single key of the ATOM and with the three of the Paper.
- **With no app in front nothing happens**: the presses are not counted nor kept, and an app that starts does not find a
  gesture half done (docs/30).

### The queue of the keys (0.180.0)

**The keys emit events whether there is someone listening or not**: the kernel reads the board on every turn, and who
receives them is decided by **the queue of subscribers** there is at that moment. The system is always there, as the first
subscriber, and it is where the dial, the `button.wait` promise and the `on_button` hook live.

| Mode | What it means |
|---|---|
| `"cascade"` (default) | It is called **with the others**, in the order they registered. It is the mode of an app that wants to see the keys and let the system and the widgets do their work |
| `"exclusive"` | **Only it receives them**: the rest of the queue does not see the event —the system included— until it gives it up. It is the mode of a widget that has kept the keys while an edition lasts, and the one of the last to register there, that is, a widget can keep them over the app's queue |

```lua
local handle = button.subscribe(function(e)
  console.print(string.format('%s %s (%d ms)', e.spot or e.key, e.kind, e.held_ms))
end, 'cascade')
-- ... and when it is no longer needed
button.unsubscribe(handle)
```

- **An app has a single place**: a second call to `subscribe` changes the function and returns the same number. Whoever wants
  a queue for two consumers makes a single one that splits —or listens to the widget, which is what it already does—.
- **The events stay in your function and do not reach `on_button`**: an app that has put itself in the queue chose the queue,
  and the hook is not called as well. The `button.wait` promise keeps winning, because an app that waits for a key is waiting
  for exactly that one.
- **If the app ends, the place is given up by itself**: the system takes it down when it closes the interpreter —whether it
  ends well, with an error, with three taps or because another app takes the page—, that is, an app that dies quickly does
  not leave the queue with a dead name inside.
- **The widgets make the most of it, and it is a single rule**: the **entered** widget —a one-line box, a multi-line one, a
  `slider`, which say `editing`— has the keys while the edition lasts, as an **exclusive** subscriber, and gives them when it
  leaves: the centre enters and leaves, the dial that takes it away too, and a box that does not want keys (a read-only
  document) keeps them all the same because what rules is the widget and not the keyboard. Inside the box the two keys are
  the cursor —left and right on one line, up and down on a multi-line one, with the column they had— and inside the slider
  they are the number; a key that cannot move anything is consumed all the same and does not walk the dial (0.181.0).
- **The system's gesture does not enter the queue**: three taps of the main key close the app are counted before handing out
  the event, and no subscriber can swallow them.
- **The number of places is eight** and a full queue gives `E_NOMEM`: the system has one, a widget takes another one, your
  app one, and the rest is margin for a dialogue over a page that had already taken them.


## `power`

| Call | Returns | Notes |
|---|---|---|
| `power.caps()` | `{sleep_light, sleep_deep, battery, charging, wake}` | A bit is only true if the board really has it; `wake` says **what** it can be woken from (`"timer, button"`, `"timer"`, `"timer, clock, button"` on the Paper —the chip's time and the PWR key of the dial— or `"none"`) |
| `power.battery()` | `{mv, pct, charging, ma?, mah?, mah_full?, temp_c10?, health?, cycles?, mah_design?}` or `nil` | `nil` is **"this board does not know"**, and it is not the same as zero volts. `mv` is a measurement and `pct` a **curve** (a lithium cell is not a straight line, `hal/battery.h`); `charging` is only true if the board can ask it, and on the Paper and on the emulator it is always false. **`ma`, `mah` and `mah_full` are only there where the board has a coulomb counter** (0.190.155, the owner: *"Look at the battery examples (is it the hardware we have?) ... If they are of use to us, add the information to the battery app"*): the T5 E-Paper S3 Pro carries a **BQ27220** at `0x55` that says the current that enters or leaves the cell —**negative while it feeds the board**— and the charge that is left and the one it holds, which is what its maker's example prints with `getCurrent`, `getRemainingCapacity` and `getFullChargeCapacity`. **The field the chip does not say is not in the table** and does not arrive as zero: zero milliamperes is a still board and an absence is not a measurement. `ma` does not say the sign of the cable: that is `charging`. **And since 0.190.156 the cell also says how it is**: `temp_c10` (the temperature of its own sensor, in tenths of a degree, `Temperature()` at `0x06` in tenths of kelvin), `health` (`StateOfHealth()` at `0x2E`), `cycles` (`CycleCount()` at `0x2A`) and `mah_design` (`DesignCapacity()` at `0x3C`, the one the cell was when new) **By hand**: `lua` with `power.battery()` shows the two paths |
| `power.charger()` | `{vbus_mv?, ichgr_ma?, vsys_mv?, ntc_pct?, input?, charge?, good}` or `nil` | **The other battery chip** (0.190.156, the owner: *"We have the PMU very abandoned ... Look for which model we have on the T5S3 Pro and implement it"*): the T5 E-Paper S3 Pro carries a **BQ25896** at `0x6B` —the maker's README says so and `lib/XPowersLib/src/PowersBQ25896.tpp` is its driver— and what it adds to the indicator is the other half of the frame. `input` is `"no input"`, `"USB host"`, `"adapter"` or `"OTG"` (`BUS_STAT`, REG0B); `charge` is `"not charging"`, `"pre-charge"`, `"fast"` or `"done"` (`CHRG_STAT`); `good` is the good supply (`PG_STAT`). `vbus_mv` (REG11, 100 mV from 2.6 V) is the cable and is **absent when there is none**; `ichgr_ma` (REG12, steps of 50 mA) is what enters the cell and **zero when it does not charge** —the register keeps the last value and the filter is put there by the state, as the maker's own driver does—; `vsys_mv` (REG0F, 20 mV from 2.304 V) is the rail of the system; and `ntc_pct` (REG10) is the thermistor **as a percentage of REGN and not a temperature**, because the cell's is said by the BQ27220. `nil` on a board that does not have one |

| `power.sleep(opts)` | **promise** | `{mode="light" or "deep", in_ms=<ms> or until=<epoch in seconds>}`; it resolves `true` when the board comes back |
| `power.keep_awake(b)` | boolean | The app says it is doing something that must not be interrupted |
| `power.cpu()` | number | The processor's speed, in MHz |
| `power.cpu(mhz)` | number or `nil, error` | It fixes it. **The steps are 80, 160 and 240**: another number is refused with `E_INVAL` and **it is not rounded**. Since 0.190.175 the step it asks for is **the floor and the ceiling at once** (a range of a single value) and **it turns off the automatic scale**, that is, it is not bounded by the mask: `power.cpu(160)` leaves the board at 160 and that is it, and the number it returns is the one the board runs |
| `power.cpu_auto([on])` | boolean | **The automatic policy of the speed** (0.189.107): it is read by itself and written with `true`/`false`. `power.cpu(<mhz>)` stops it (a person who fixes a step does so to measure) and this is the door that turns it on again |
| `power.load()` | **tenths of a point** and the word | **The load of the system** (0.192.48, the owner: *"In the Stats app: add a new tab: "Load", and go monitoring the load of the system (load command) drawing a graph"*): the span of the last window —a quarter of a second, or the time since the last time someone asked for it if it is longer— that the kernel has spent working and not waiting —the same number `load` prints at the prompt and the same one that moves the speed policy—, **in tenths of a point** (`3.4 %` arrives as `34`, because a graph of a hundred lines cannot lose the decimal) and, behind it, the word of the policy (`low`, `normal` or `high`). **Two things and not one** because they are two readers: a graph wants the number and a person wants the word. **The window is the kernel's and not the app's**: `power.load()` makes it move forward —two readings of the counters separated by the window—, that is, whoever samples it every ten seconds sees the mean of those ten seconds and not the window of whoever asked before (docs/30, docs/50, docs/60) |
| `power.off()` ⏳ | boolean | It turns the board off for real: it cuts the power, arms nothing and only the button turns it on again. **At the prompt it is already there** (`poweroff`, which says so if the board has no control for it, docs/50); from Lua not yet —`sys.reboot()` is there since 0.171.0, and this is the one it is missing—. **`sys.deepsleep()` is not this** (0.189.25): it leaves the power on and the chip sleeps with a key to come back, which is another kind of going down |

- **A sleep needs a time to come back.** Without `in_ms` or `until` there is nothing to let go and it is refused with
  `E_INVAL`: a board that sleeps without a time waits for a finger on the button (docs/60). It is also refused if the board
  does not know what time it is: `ntp` first or someone to set it.
- **`in_ms` and not `in`**: `in` is a reserved word of Lua and a table with `in=1000` is not even parsed
  (`unexpected symbol near 'in'`, measured on 31/10).
- **The light sleep comes back and the promise closes** with `true`: the memory, the interpreter and the console are there,
  and the app goes on exactly where it was — but **it can be earlier than it had asked for**: a button cuts it, and so does
  the next alarm of the queue, which is the system's and must not queue behind an app that sleeps. The app that needs the
  whole rest has to ask for it again (docs/60).
- **Before sleeping, the line has been flushed**: what has been written to the console comes out whole and not cut in the
  middle, because the UART stops with the chip (docs/50).
- **The deep sleep does not come back.** Before stopping the chip, the system **saves which app is in front** and closes it
  with its farewells (`on_pause`, `on_save`, `on_close`); on booting, it opens it again with **`app.args.restore = true`** so
  that it reads what it saved (docs/70, `fs.data`). That is why what has to be remembered has to go to **disk**: the RAM does
  not survive.
- **The promise of the deep sleep never closes**, and it is not a defect: the app is no longer there when the chip comes
  back. The app that wants to do work on waking does it at the boot, looking at `app.args.restore`.
- **On the Paper, a deep sleep is a power off**: the board stops having power and the clock turns it on again at the
  requested time (docs/50). What can be expected: the chip **counts in seconds** up to 4 h 15 min (its countdown counter)
  and, for longer waits, in minutes (the clock alarm). More than a day is armed **in batches**: the board wakes early, does
  not give the app as awake —nor does it open it again—, and turns off again until the right time. A board with the cable
  plugged in does fall into the chip's sleep, which is the only thing that can work there (docs/60).
- **`power.keep_awake(true)`** stops the idle policy: the system **does sleep by itself** when the board has a clock chip,
  there is an alarm pending and nobody uses it (docs/60), and that is what the app can prevent while it is doing something
  that must not be interrupted.
- **Where each board wakes**: the ATOM by the **RTC timer** and by the **button** (`GPIO39`); the Paper by the RTC timer and,
  when it is off, by **the clock alarm** (`"timer, clock"`); the PC does not sleep: it moves the clock (docs/85). The
  emulator **does not restart** after a deep sleep, and that is why the tests call `kernel::power::restore_session()` by
  hand.
- **The three speeds can be limited** (0.189.107): `cfg.freq()` says which ones the governor can use and `power.cpu_auto()`
  whether it chooses them on its own; what the list limits also counts for a window that asks for the top step to draw
  (docs/50, docs/60).
- **`power.cpu` goes from 80 to 240 and that is it.** Below 80 the APB goes down with the CPU and **no peripheral of the
  core is configured again** (there is not a single `onApbChangeCallback` registered in `cores/esp32`): the serial port would
  come out with the wrong baud rate, and it is the only interface of this board. The value it returns is **the one the board
  really runs** and not the one it has been asked for: a chip rated for 160 answers 160 when it is asked for 240.
- **And the system no longer always runs at the same speed** (0.179.38): it works at **160** and only asks for the top when
  the work is predictably heavy —**the boot** and **starting an app**, three seconds of window— and leaves it alone when the
  window ends. That is, an app that wants to go fast has to ask for it itself with `power.cpu(240)`, and **the speed someone
  asks for is the one the system puts back** when a window closes; `power cpu <mhz>` on the console does the same. **Every
  change is a line of the register** (`[I][POWER] cpu 240 MHz from 160 (an app is starting)`), and the window closes with the
  line of the way back (docs/50, docs/60).

```lua
-- What is needed is saved before going down, and it is read on coming back.
function on_save()
  local file = fs.open(fs.data('estat.txt'), 'w')
  if file then file:write(page) file:close() end
end

if app.args and app.args.restore then
  page = tonumber(fs.read(fs.data('estat.txt'))) or 1
end

power.sleep({ mode = 'deep', in_ms = 300000 }):await()   -- five minutes
```

The one that sleeps five minutes, saves how many times it has done it and reads it again when the board boots is `env`
(docs/46). And what is measured with a sleep is **how far the waking has drifted** from the requested time: `rtc.now()`
before going to sleep, `rtc.now()` on coming back, and the difference against the milliseconds that were asked for.

## `syslog` — the log of the system (26/12/2026)

**The ring of the kernel, read from a page**: the same lines the `log` command prints at the prompt, without ever
reaching the flash (they live in RAM: 4 KB on the boards with PSRAM, 1 KB on the ATOMs, and one record is the formatter's
line of 192 bytes). The manifest asks for the table with `"syslog"` in `permissions`; it needs no hardware, so no `needs`.
**The table is `syslog` and not `log`**: `log` is the name an app gives its own alias of `console.print` (`dungeon_o_clock`
writes `local log = console.print`), so a permission called `log` in a manifest would be a lie about what an app touches.

| Call | Returns | Notes |
|---|---|---|
| `syslog.lines([n])` | table | **The lines of the ring, oldest first**, without their line break; with `n`, the last `n` of them. A line that is longer than the record of the walk comes cut |
| `syslog.dump([n])` | string | **The same as one text**, lines joined by `\n`. What a page puts in a read-only box (`ui.textbox_multiline` with `wrap`) |
| `syslog.bytes()` | integer | **How much of the ring the lines of this moment take**: the number that says whether what a person looks for has already been thrown away |
| `syslog.level()` | string | **The word of the threshold that rules now** —`debug`, `info`, `warn` or `error`—, which is what the head of a page of the log says. Changing it is `cfg.loglevel(word)` (or *Log level* in Settings) |

**The lines are the level's**: a line below the threshold does not reach the ring at all (docs/30, docs/50), so a page
that reads at `error` sees only what failed — what a person chooses in *Log level* is how many lines they want to exist.

**What an app writes is not in this ring**: the ring is the system's (`log_printf`, `log_markf`, the sentences of
`log_say`). What an app prints with `console.print` goes to the console, which is the `shell` app on the glass.
