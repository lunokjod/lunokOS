# 90 · Roadmap

## General rule

A milestone is not done because the code compiles. It is done when **its criterion passes** on the
emulator and, when it depends on it, on the board. Each milestone says what has to be measured, and
the number that comes out is recorded in `75 · Memory budget`. **The hardware measurements, with the
command and where each number goes, are in the field sheet: `docs/95-board-measurements.md`.**

This document only holds **what is missing**. What is already done is read in the code and in the git
history, and what the system **does** today is explained in the other documents: `10` (map), `20`
(interpreter), `30` (Lua API), `40` (apps), `50` (hardware), `60` (time), `70` (files), `75`
(memory), `80` (build) and `85` (emulator).

State today, in one line: **M0, M1, M2, M3, M4, M5, M6 (mechanism) and M7 are done**; what remains
is the field measurements of M5, M6 and M7, **M8** (the shape of the keys in the emulator; the window
already presses them with the mouse, and the doors of the terminal and of the scripts are missing),
two calls nobody has asked for yet (`net.softap` and writing to `/nvs`), the rest of the Lua
contract that has no code behind it (`docs/30`, table of ⏳) and the decisions that need hardware or
a person in front.

## The Lua contract that still has no code

An app that calls any of these crashes with "attempt to call a nil value", and each one has its own
reason:

| Call | Why it is not there | Where it goes |
|---|---|---|
| `console.flush`, `console.read`, `console.on_data` | no app has asked for them; `read_line` and `read_byte` cover the keyboard (`read_byte` is already there) | M1 |
| `time.format`, `parse`, `set` | the clock gives the time and the parts of the day; formatting it has not been asked for by any app (`utc`, `date` and `tz` have been there since 0.125.0) | M3 |
| `time.sync` | there is already `net.ntp`, which is what does the job | M5 |
| `Promise.all`, `Promise.race` | no app has needed to wait for two things at once | M1 |
| `app.spawn`, `app.raise` | an app has a single thread and an alarm window already comes to the foreground with the alarm's `raise` | M2 |
| `app.save`, `app.restore` | an app saves where it survives, on disk (`fs.data`), and that has been enough | M2 |
| `store` | it is a small file per app, and `fs` can already do it | M4 |
| `log` | an app writes to the console, and the system's log ring already exists for it | M1 |
| `net.softap` | the HAL knows how to bring up an AP for provisioning; the call is missing, and no app has asked for it | M5 |

The list is not a promise: **one of these calls is added when an app asks for it**, with the policy
inside the system and its test, like any other (docs/10). **And three rows that were there are no
longer there**, because 0.171.0 closed them on 9/11: `sys.reboot`, `fs.format(<volume>)` and the
wiping of the NVS, which is the same door as formatting a volume (`fs.format('/nvs')`, docs/30,
docs/70).

## M0 · Both bands boot and talk

Done. What remains is what remains of the whole list: nothing specific.

## M1 · Console and promises

| | |
|---|---|
| **What remains** | The console calls from the table above, `Promise.all`/`race` and the `log` module. |
| **Criterion to close them** | Each one with its test: an app that reads bytes without losing the keyboard, a reboot that says why, and two promises that are fulfilled at the same time. |

## M2 · Apps and manifest

| | |
|---|---|
| **What remains** | `app.spawn`/`raise`/`save`/`restore`, if an app asks for them. The extension picker always asks now and `open <app> <path>` imposes one. |
| **To be measured, and not measured yet** | The time to scan the apps of a full disk, and the peak memory of reading a manifest. Today there is no number. |

## M3 · Time and alarms

| | |
|---|---|
| **What remains** | `time.format`/`parse`/`set`/`sync`, if an app asks for them —`time.utc`, `time.date` and `time.tz` have been there since 0.125.0—. Alarms persist, are replayed with `late_ms` and count the missed repetitions. |
| **To be measured, and not measured yet** | The delivery error with the system awake, on the board; and how many alarms fit in the NVS before it says no. |

## M4 · Disk

| | |
|---|---|
| **What remains** | **Writing to `/nvs`**: the mount is read-only and the write side is not there. And the `store` module, if an app wants it. |
| **Out of scope** | The SD card **on the ATOM**: there is no hardware. On the Paper it is there and its HAL mounts it (docs/90, step 7). |
| **To be measured, and not measured yet** | The space an empty LittleFS takes, and the time of an atomic write with the disk full. |

## M5 · Network

| | |
|---|---|
| **What remains** | `net.softap` (an app bringing up its own access point: the HAL already knows how to do it for provisioning). And deciding whether the board connects by itself at boot, which is a power decision. |
| **Must be tested on the board** | That `network:` comes out with the name after provisioning and that a reboot remembers it; `ntp` against a real server and the offset that comes out of it; and a download of a page with TLS, with the heap during the handshake and the time it takes. |
| **Note** | With Bluetooth up there is very little heap left, and the `mbedtls` buffers of this build are 16 384 B: **TLS and provisioning over Bluetooth cannot coincide**. It is not an opinion, it is a number (docs/75). |

## M6 · Power

| | |
|---|---|
| **What remains** | **The two measurements of the milestone**: the consumption with a USB meter (idle and active) and the **clock deviation after N hours of sleep** (the ATOM carries the internal RC RTC, which is the worst case). And the decision on whether the system should go to sleep by itself, which needs a screen: a character that arrives while it sleeps is lost and this board has nothing to tell the person about it. |
| **Note** | The ATOM has no battery: the consumption is measured, the autonomy is not promised. The deviation number that the system already says (`power: woke on the timer, +N ms from the hour it was given`) is the one to note in `docs/75` when it is taken on the board. |

## M7 · The hardware that is there

| | |
|---|---|
| **What remains** | **Measuring on the board** the microseconds of a light frame (today they are a calculation, not a measurement), the current of a light on and off with the USB meter, and **what an effect costs**: 30 fps of a 30 µs frame is 0.09 % of CPU in theory, and on the board it has not been measured. And **the Matrix's sensor**: the driver is written from the manufacturer's sheet and has not been seen in hardware, so the **direction of the axes** on this board and the quality of the measurement are still to be checked (`imu.read()` on a page shows them on the console). |
| **Criterion** | What already holds: the three-tap gesture closes the foreground app, an app receives the presses, and a light that an app has taken does not outlive it. |

## M8 · The emulator is a board

The emulator is **one** board since 31/10: `--board m5stack-atom|m5stack-atom-matrix|m5stack-paper|ttgo-t-koala`
says which one and **it is mandatory**; without the option the binary refuses and lists the four
(the identity's `default_model()` is only the answer of a hand-built emulator). `sys.board` answers
**that name** and not `emulator`, which is not a board; `sys.emulator` is still true and is the
question that must make an app change its behaviour because it is on the emulator. Since
`board_name()` answers **one** name, `boards` of the manifest is compared on the PC exactly as on the
board: an app for the model runs and one for another stays listed with the warning and is refused
saying which this board is. `version` and the header say `m5stack-paper (emulator)`, both things at
once.

The fake hardware **already comes from the model** (`emu_model.cpp` is the only list of what each
board carries, and `hal_emulator.cpp` reads it for the capabilities, the lights, the number of keys,
the sensor, the battery, the slot and the FRAM). What **does not yet** follow the model is the
**shape** of the keys —face, position and whether they are composite—, which today is always the
Paper's dial:

| Piece | How it is | What is missing |
|---|---|---|
| Capabilities | Done: they come from the model (`kCapLed` out on the Paper, `kCapImu` out on the Paper, `kCapBattery` only with an indicator and one cell —`--battery-mv` or the borrowed one—, `kCapSd` only with a slot and a card that exists, `kCapDisplay` with the model's screen, which `--no-display` removes) | nothing |
| Lights | Done: the counter is the model's (1 on the ATOM, 25 on the Matrix, **0 on the Paper**) and the channel ceiling is **20 on all of them**, by decision: an emulator that let 255 through would hide the panel's limit (`lib/hal_emulator/include/board/identity.h`) | deciding whether the ceiling must be each model's (255 on the ATOM) or stay at 20 |
| Keys (how many) | Done: `IInput::count()` is the model's (1 on the ATOM and the Matrix, 3 on the Paper) | — |
| Keys (shape) | **Pending**: the face, the position and whether it is composite are always the Paper's (`hal_emulator.cpp`, the dial on the right face) | a row per model in `emu_model.cpp` and `IInput::info()` reading it |

**Memory and the clock are also the model's** (3/11, 0.58.0): `Model::free_heap_bytes` and
`Model::extra_free_bytes` are the chip's two pools —**338 864 B** of internal RAM on the ATOMs,
**162 728 B** and **4 095 KB** of PSRAM on the Paper, the numbers the board gives at the prompt— and
`pal::set_memory_bytes()` gives them to the PC's PAL, which counts every block with its sixteen
header bytes, tries the other pool before saying no and **refuses** what does not fit: a table of
400 000 integers dies on the emulator with the same `not enough memory` as on the board, and when the
table is released the memory comes back to the byte (docs/75). And the kernel's **turn** pays the
850 µs it costs on the board, that is, a thousand one-millisecond waits take 1 888 ms here and
1 990 ms on the screen. What is **not** the model's: the PC's heap fragmentation, the wear of the
blocks and the Xtensa instruction, which is not there and is charged separately (`--lua-cpu`,
docs/85).

**And what the board remembers, the emulator remembers too** (3/11, 0.59.0): the **network
credentials** go to the NVS (`lunoknet/ssid` and `wifidrv/pass`) as the board stores them, so a run
that starts afterwards says the same `network:`; the **time** lives in `<state>/clock.bin` with the
time the board has been stopped, and the Paper reads it (the BM8563's stack) and so does any model
with `--persist`; and `--persist` is **the board that has not been unplugged**, which keeps the RTC
RAM on the ATOM too. The NVS and the FRAM do not depend on anything: they are flash and ferrite
(docs/60, docs/70, docs/85).

The profiles **live in a table at run time** (`emu_model.cpp`): the identity of the chip boards is a
header chosen by `-I` (docs/50) and the emulator cannot see three of them at once. The chip boards
keep the header and the emulator has one row per model with the same numbers. **The test is missing**
that checks that each row says the same as the `lib/board_<id>` of its board.

And to be able to press a key by hand there is a single path and thin doors. None of the doors is a
new source of truth: all of them call the same `emu::press_key`.

| # | Door | What for | Criterion |
|---|---|---|---|
| 1 | Terminal prefix, `Ctrl-A` like `tmux`: `Ctrl-A 1` is a tap, `Ctrl-A 1 h` / `Ctrl-A 1 u` is press and release | Daily use and batch mode; it depends on nothing and goes over SSH | An app that reads a line never sees these bytes, and a press is seen in `button` |
| 2 | `--control <socket>` with lines `key 0 down`, `key 0 up`, `tap 0 120` | Scripts, tests and any outside tool (a window too) | It is read without blocking before `kernel::poll()` and is off by default |
| 3 | `--events <file>` with `ms key down` / `ms key up` | Replaying a session with a real `held_ms` | The same file always gives the same result |
| 4 | Window (`--gui`), **already done** (0.33.0–0.34.2) | **Pressing the model's keys in the window**: the mouse over the key strip calls `emu::press_key`, and over the page it is the GT911's finger (docs/85). The keys follow the input's descriptor (one column per face that says so) | Done: a click presses and releases the key, and with `--verbose` it leaves the line `gui: key … down`/`up`; the window of an ATOM, which has no screen, is only its button |

Doors 1, 2 and 3 are missing; the window is already there and already presses keys. The order that
remains is 1 and 2 first, 3 if needed — and what the window still does not have is not the page or
the fingers, but **the shape of the model's keys** (the "Keys (shape)" row of this table).

Traps this work must respect:

- **A tap does not fit in one pass.** `button::poll()` runs once every `kAppIdleMs` = **20 ms**, that
  is, the "down" has to survive a turn: the tap is a **scheduled** rise, not an immediate one.
- **`--time-scale` multiplies the monotonic clock** (`elapsed_ms()` × scale). At 1000×, a 120 ms tap
  is 120 s of `held_ms` and comes out `long` at once, and the **1.5 s** window of the three taps
  becomes 1.5 ms. The doors must state times in **simulated ms** and the emulator must do the
  conversion.
- **The terminal does not give the "up".** Without the prefix with `h`/`u` only pulses can be made,
  and `kind == "long"` cannot be tested by hand.
- **A single `stdin` reader.** With `--script`, `stdin` may be feeding the app: the prefix filter
  goes inside the path that already routes the bytes, not in a second reader competing with it.
- **A fake tap must bring a side down for real.** The tap counter looks at the fall and the rise: a
  door that leaves the key down for ever leaves the app unable to close.
- **The system key cannot be a scattered constant.** Today it is 0 by convention (`button.cpp`: only
  0 counts taps, and three taps close the app). On the ATOM it is the only one and on the Paper it is
  the middle one, so it is a fact of the profile.

It is closed when: an app that names a board (the `matrix`, which names `m5stack-atom-matrix`) runs
with `--board m5stack-atom-matrix` and `--board m5stack-atom` refuses it; the `keys` runs with the
three profiles; a key pressed from the terminal reaches an app that is reading a line **without
dirtying the line**; batch mode can press keys with `printf`; and the existing tests do not change
shape, because `emu::press_key` is still the truth.

**One small debt, stated**: the emulator's `--fs` **does nothing** since the disk is `--flash` (the
binary always sets `flash_dir`), and `Options` only falls back to it. Either it is removed, or it
becomes another name for `--flash`; while it is there, `docs/85` says what it really does.

When it is done, `docs/30`, `docs/40`, `docs/85` and the binary's `--help` are changed in the same
commit.

## The M5 Paper, step by step

The `paper` environment is there and the firmware **compiles**: it carries the console, the disk,
the NVS, the SoC clock, the two depths of sleep, the *main power hold*, the three keys, the radio it
inherits from the chip and the card when there is one in the slot. **Measured on 1/11 with 0.10.1**:
2 098 905 B of flash (50.0 % of 4 MB) and 93 652 B of static RAM (docs/75). **It has been flashed and
it boots**: the banner (`lunokOS <version>  board m5stack-paper`, which on 31/10 said `0.6.0`) and
the prompt are there. What is missing has an order because each step needs the previous one:

| # | Step | Criterion to call it done |
|---|---|---|
| 1 | **That it boots**: `pio run -e m5-paper`, flash it and see the prompt. The *main power hold* of GPIO2 is the first thing the HAL does, because without it the board powers off and looks like a crash | The prompt answers `help` and `caps` says **15 of 18**, which is this board's ceiling (it has neither light nor inertial sensor, and the only one missing is the screen) — measured on 1/11 with battery and card |
| 2 | **The panel**: its own driver for the **IT8951E** (SPI: CS 15, SCK 14, MOSI 12, MISO 13, BUSY 27, with power on GPIO23 and GPIO5) and an `ISurface` of 960×540 with 16 levels. **Done in code and seen on the screen** (1/11, 0.13.0): the handshake answers (`panel: 960x540, image at 0x001236e0`) and a test page draws the frame, the 16-level scale and five squares on it, straight | A white page and a black rectangle for real, with the `INIT` and `GC16` modes measured — the page is there, and the two times are missing (docs/95, E-7) |
| 3 | **The keys**: done. `IInput` carries the index, the face, the position, whether it is simple or composite and the group, and the app receives all that with `button.list()` to give a function to each **position** (docs/30, docs/50). The reading is the chip's (`GpioKeys`) and what belongs to this board is the table: the **top of the dial is `GPIO37`**, because it is what makes pressing the top key say `up` (docs/50). The manufacturer's library contradicts itself (header: `GPIO37` left and `GPIO39` right; README: the other way round) | Pressing the top key and seeing `button` say `up`: if it says `down`, two lines of the `kKeys` table of `lib/hal_paper/` are swapped |
| 4 | **The BM8563 clock** (I2C 0x51): **done in code** (31/10). The chip's I2C bus (`esp32/i2c.h`), the chip (`esp32/bm8563.h`: time in BCD and the VL bit that says whether it has lost the battery) and `RtcClock`, which reads the chip at boot and writes it at every `set_epoch`; `time.caps().source` says `"rtc"`. The date-to-epoch converter is in `hal/civil.h` and has its own test on the PC. **And its alarm, which does not go to any GPIO, goes to the power circuit**: `sleep deep` with a time arms `Bm8563::arm_at` and drops GPIO2, that is, **the board really powers off** and the alarm turns it back on (`deep_powers_off()` is true here; docs/50). **Two fire tests are missing**: unplugging the Paper for a minute and seeing that the time is there, and checking that the current falls and that the alarm brings it back up | `time.caps().source` says `"rtc"`, `sleep deep <time>` comes back by itself at the requested time (to the second up to 4 h 15, to the minute beyond that), and a ten-minute sleep comes back on time |
| 5 | **The battery**: **done in code** (31/10). The GPIO35 divider (×2) is read with ADC1 and the eFuse calibration (`esp32_battery`), and the % comes out of the curve of `hal/battery.h`; `kCapBattery` is only announced if the reading is a number that can be a cell. **The measurement is missing**: two points with the multimeter at `BAT` and `GND` (full and half) to see whether `mv` matches or whether the factor has to be corrected | `power.battery()` gives mV and % that match the meter |
| 6 | **The radio**: **tested on the board and it works** (31/10). The code is the ATOM's and this board's `net()` returns it (`lib/hal_esp32/src/net.cpp`, moved and not copied; the capabilities come from `esp32_caps()`) | `provision`, `ntp` and `http` work like on the ATOM |
| 7 | **The microSD card**: **done** (31/10). `esp32_sd()` mounts the card at `/sd` with FATFS over SPI (CS GPIO4, SCK/MOSI/MISO shared with the panel), only if a card answers and with a single attempt per boot. Two things the board said: the **panel's CS (GPIO15) must be deselected** before touching the bus —it boots selected because it is a *strapping* pin— and the card goes at **10 MHz**; whether 20 MHz also works is not known, because both changes were made together | `mounts` lists `/sd` with numbers and `ls /sd` reads the directory |
| 8 | **The GT911 touch** (0x14 or 0x5D, INT on GPIO36). **Done in code on 1/11**: `ITouch` in the HAL, the driver of `esp32/gt911.h` (both addresses, the 186-byte configuration, the five-point frame and the zero that closes it), `touch.caps`/`read`/`gesture` in Lua with the gestures done by the kernel (`tap`, `long`, `drag`, `two`) and an app that reads the panel. The detail of the chip is in docs/50 §"The touch". The frame is measured (four taps, one at each corner of the page, 1/11): the chip counts in the frame of the page, upright and without mirroring. **Missing**: the sample rate (docs/95, E-6) and the **power policy** of this step: `GPIO23` and `GPIO5` are only on while they are being used (docs/50). The SHT30 of this step is no longer there: tested on the chip on 1/11 (`env yes` and `air 21.1 C 63.5 %`) | A finger says where it is, an app that reads the panel shows it, the capability is announced and the gestures come out; the rate measured on the chip |

**Two pieces of the board that do not appear in this table and are also missing** (the whole debt,
piece by piece, is in `docs/50` §"What the system does today"):

- **The 8 MB of PSRAM, of which 4 are the usable ones**: **done in code on 31/10**. `extra_memory()`
  on the platform (returns `{chip_bytes, total_bytes, free_bytes}`), `pal::IExtraMemory` to allocate
  there, and the interpreter puts the blocks of 4 KB and up into PSRAM without the app knowing; the
  Paper's ceiling becomes the **mapped** PSRAM (4 096 KB, not the 8 192 of the data sheet) and
  `sys.heap()` and `mem` say the free space (docs/75). It is still to be tested on the chip
  (docs/95).
- **The other 4 MB (the `himem`): decision taken, nothing to do today.** The ESP32 only addresses
  4 MB of external memory; the remaining half of the chip only exists through a bank switcher of
  32 KB (`esp_himem`, `CONFIG_SPIRAM_BANKSWITCH_RESERVE`) that **moves memory under the pointers**,
  and therefore it cannot be transparent to an app: neither a table, nor a string, nor any Lua object
  can live there. Two ways out and neither good: (a) reserving banks in the `himem` **takes** memory
  from the transparent pool, that is, an app would have less; (b) giving a "big memory" call to run
  a file or a buffer in spans there, which is not transparent and which today nothing asks for.
  **It is not done until there is a real consumer** (a file cache, the image of a deployment, a
  network stream): when there is one, the door is `esp_himem` with a copy-in and copy-out API, and it
  will be a **new and explicit** Lua call, not a change behind the app.
- **The FM24C02** (256 B of FRAM on I2C 0x50): **done in code on 31/10**. The chip is the file
  (`esp32/fm24c02.h`, without a copy in RAM), it is mounted at `/fram` and the emulator already had
  its model. It is still to be tested on the chip and looked at with `hexdump /fram` (docs/95). **And
  one open decision**: the rest of the volumes (`/littlefs`, `/sd`, `/nvs` and `/rtc`) have a bit in
  `sys.caps()` and the FRAM does not, that is, an app cannot ask about it without walking the
  mounts. If it is added, it is a `kCapFram` with seven places: `hal.h`, `hal_paper` (only when the
  chip answers), `emu_model.cpp`, `docs/50`, `docs/30`, `docs/85` and the test that looks at it, and
  it raises the **Y** version because it is a new name in the API.
- **The three HY2.0 ports** (A G25/G32, B G26/G33, C G18/G19). There is **no** way for an app to
  touch a GPIO, and that is a new Lua call (`gpio.*`) more than a driver: who opens it, with what
  policy and what an app can do with a pin is a decision, and that is why it is not done without
  talking about it.
- **Rotation, and it is a single one for the screen, the page and the fingers.** **Done** (0.17.0,
  0.18.0 and 0.18.1), and the detail lives in `docs/50`: `display.rotation()` is the only value
  —**270**, vertical, from the factory—, the screen is rotated entirely in software,
  `touch.caps()`/`read()`/`gesture()` give the app's view and the conversion is done **once** in
  `turn_frame()`. The chip's frame and the page's frame are the same and upright: four taps, one at
  each corner, said so on 1/11 (docs/95, E-6). **What remains is a decision and not a measurement**:
  the Paper has no accelerometer (`imu` is not announced), that is, it cannot know how you hold it;
  today it is fixed in vertical, and if it has to be a setting that is saved, it is settings work
  (docs/30).

  **The hole is already there** (0.14.0): an app draws in its view and `ui.resize(w, h)` makes a new
  canvas —white— and calls `on_resize(width, height)` on the app, which is the one that knows what
  had to go there (docs/30). What is missing is rotating the screen itself and the touch with the
  same order, and passing it the rotation as a parameter instead of calling it by hand.


**The duty to save battery, stated as pending work** (docs/50, docs/60):
1. **Measuring how much sleep drifts.** On the Paper it is now counted by the chip's **quartz**
   (`sleep deep` powers the board off and the countdown turns it back on), and on the boards without
   a chip by the SoC timer, which counts with the internal RC
   (`CONFIG_ESP32_RTC_CLK_SRC_INT_RC=y`). **The mechanism is already there**: the kernel saves in the
   NVS how much the last wake-up drifted and `power last` shows it, with `(clock)` or `(timer)`
   next to it. And the number is already **the clock's and not the firmware's**: on the Paper, a 20 s
   sleep came out `+1.2 s` because the boot second was inside it, and `hal::wake_error_ms` removes it
   (31/10). The ten-minute sleep **with battery** is missing: a persistent alarm, unplug it and
   `power last` when it comes back, and the number in `docs/60` (`docs/95`, A-2).
2. **Measuring the idle policy on the board**: the kernel already powers itself off until the next
   alarm when the board has a clock chip (`kernel::power`, docs/60) and `power idle` shows it and can
   disable it. It is still to be seen doing it: an alarm ten minutes away, nothing else, and the
   board off until then.
3. **Telling apps who woke them**: `power last` already says `(clock)` or `(timer)` on the console
   and the chip leaves the `AF` bit (`RtcClock::woke_by_alarm()`), but the Lua `power` table does not
   have it.
4. **Turning off what can be turned off when the system sleeps**: the panel's `PON`/`POFF`, the rest
   of the GT911 and of the SHT30 when they arrive, and telling `power.caps().wake` who can really
   wake it.
5. **Deciding who rules when an app sleeps deeply and there is an alarm before**: today deep sleep
   wins and the alarm is delivered late (`late_ms` says so); a light sleep, on the other hand, is
   already cut by the alarm. To do it well in deep sleep it has to be decided whether the system must
   wake the board to deliver the alarm and **put it back to sleep** afterwards, or whether the app's
   plan is the one that counts. **Decided on 18/11 (0.189.182)**: the sleep an app asks for is
   respected —it is its plan and the board does not break it—, and what the system does is its own
   path: when the board has nobody in front it goes down until the next alarm, comes back **only**
   for the window (without drawing the boot card, without restoring the page, without lock or home)
   and goes back down on the first turn (docs/60 §"How the board boots" and §"Sleep"). What is still
   to be measured is the cost of a whole cycle on the board.

**One thing that had been seen on the board (31/10, before taking the radio as good)**: provisioning
**over Bluetooth** reached `CRED_SUCCESS`, the device got an address… and on stopping the manager it
crashes: `wifi_prov_mgr: Failed to create prov_stop_task!` and `abort()`. A task's stack can only
come from **internal DRAM** and not from PSRAM, that is, what was missing was internal memory at that
instant (`docs/75`). The Paper's `INet` was tested later and **works**; if the `abort()` comes out
again when closing provisioning over Bluetooth, the path is this one and the DRAM number is not
there yet.
## M9 · The widget layer (design in progress, 1/11)

**UICanvas is the basic widget: a buffer**, and every image is a UICanvas. Widgets are put inside one
another and are drawn **in cascade by layers** until the whole interface is composed, and what
reaches the screen is the result. **UILabel is a widget without a view with a text inside**, and that
is why the text **is cut at the widget's border** instead of trampling on what it has next to it:
there is no margin arithmetic outside, there is a border that cannot be crossed.

- **Events and gestures are registered inside the view of a UICanvas**, and each widget that
  registers one must receive the information **adapted to its local coordinate space**: the point,
  the `dx`/`dy` and the start of the gesture, subtracting the offset of every layer above it. It is
  the same conversion that `turn_frame()` does today once, extended to a chain; and the gesture
  belongs to a single widget —the one that had the finger on it when it began— or every one of the
  stack would receive the same gesture.
- **Still to talk about and decide**: the functions to load an image inside a UICanvas, and three
  things the model forces to choose (a UILabel's fonts are no longer a question: they are a face, and
  they are loaded with `ui.load_font` and set with `cv:font`):
  - **what composing one widget over another means**: a copy of bytes (the child is opaque and
    carries its background) or only the ink (the child keeps a mask apart). With four bits and
    sixteen levels, a "transparent level" does not fit without forbidding white on black;
  - **the memory**: a full-page canvas is 251 640 B of PSRAM on the Paper (measured: the boot line of
    0.18.x), that is, a widget tree cannot be full-page layers; each widget must be its own size;
  - **the price of composing**: each layer is a pass of pixels, and ink is not free (docs/50).

**What there is, on 1/11 (0.19.0)**: the first span is already code and is tested on the emulator —
**the canvas as an object** (`ui.canvas(w, h)` in Lua, `ui::create` in the kernel): a four-bit buffer
with its place, a tree of canvases inside the view, the cascade composition at every `ui.present`
(the order of appearance is the order of the layers), the clipping at the border of each canvas, and
**what it costs is what has changed**: the parent only copies what the child has drawn since the last
composition, that is, there are no masks or alphas and a canvas with nothing drawn costs nothing.
There were eight canvases at once including the view —**and on 10/11 they are no longer there**
(`0.174.5`): the ceiling is memory and not a number in the header, because the launcher of eleven
apps asked for eleven images and the eighth returned `nil`, that is, four cells of the grid were
left without an icon—, and a view made anew (a rotation, a `ui.resize`) takes them with it: the
object the app still has answers `E_INVAL` instead of writing to the canvas that has taken its place.
A page of two canvases and a button is the proof that is seen.

**And on the board it says the same, number by number** (1/11, 0.19.0): the page of two canvases and
a button on the Paper gives the six lines identical to the emulator's with `--display` —the counts
`1 / 1 / 2`, the parent in slot 3, the frame without a view and `canvas (gone)`—, and the boot line
says `ui: view 540x932 at 0,28, 251640 bytes of canvas` (docs/95, E-8).

**And the primitives, which belong to the canvas**: `rect` and `frame`, `line`, `circle` and `disc`,
and `text` with the system font, the size and the colour chosen —the same in the app's view and in
any canvas, and each one with **a single damage region** instead of one per pixel—. A canvas's text
**is cut at its border** because the glyph path (`font::runs`) already carries the clip box: it is
what the `UILabel` will do with nothing new.

**And the widget tree**: a canvas can have **children** (a single parent, in the order in which they
are added, and that order is the one of the layers) and **drawing itself means asking the children**
—`cv:draw()` calls its `on_draw(self)` and then the `draw()` of each child—, with `on_draw` and
`children` kept next to the object, in a field the app can write.

**And the redraw, which is what makes this a system and not a drawing:** every canvas knows whether
it has something to redo (`needs_draw`), it is born with the flag set and loses it when it has been
drawn; the flag is set when the canvas **moves**, when it **changes parent**, when a new **`on_draw`**
is assigned to it or when the app says `cv:invalidate()`, and **it rises to the parents** because a
child that has moved leaves its pixels inside the parent's buffer. `ui.present()` draws what has
changed and no more: **the hole of moving a widget and leaving the trace behind is closed**, because
the parent is drawn again whole (its `on_draw` paints its canvas from the start) and the child is
composed at the new place.

**And the redraw is cheap by construction**: while a widget is redrawn because it has changed, the
system opens a **box** —the rectangle it owes— and **all the primitives of that canvas are clipped
inside it**; the quality of each span is the one the drawing asks for, and it travels to the screen.
The flag does not rise to the parents: the parent only repaints when a child **leaves a hole** (it
moves, or disappears), and then it repaints exactly the rectangle the child occupied. A widget that
changes its content and a widget that moves are two different cases and cost different things. And
**what has been painted is paid for**: the view's box is spent when the `present` paints what was
there, because a box that outlives its painting comes in again inside the next reason and repaints a
span of page that was already clean (the suite found it, 1/11: the rectangle a `place` left came
back inside the rectangle of a `release`).

**What remains of this step, and it is deliberately left for later** (1/11, decided with the owner):

| What | Why it is postponed | What doing it will mean |
|---|---|---|
| **Loading an image inside a canvas** | No app asks for it, and an image opens the usual questions: which format, how much memory and who has it | an `image` object (4 bits per pixel, the same packing as the canvas) and `cv:image(x, y, img)`, which is a copy of bytes with clipping. The composition is already done |

**And the `UILabel` is already there** (2/11, 0.44.0): `ui.label(w, h)` is a widget without a buffer
with `text`, `color`, `background`, `align`, `valign` and `scale`, the face of `cv:font`, the
clipping with `...` when the text does not fit and the redraw only when one of these fields changes
value (docs/30).

**And the `UIButton` is already there** (2/11, 0.45.0): it is the first widget that is a
**container with a frame**: `ui.button(w, h)` has `background`, `border` and `pressed`, and the child
is put with `button:add(child)` and placed in the button's coordinates. The child is composed after
the frame and is cut at the same rectangle; since the frame is opaque, redrawing the button
invalidates the children so that the new background does not cover them. A button can carry eight
labels of the same outlines face —Lato Black— at three sizes inside eight white buttons (docs/30).

**And the `UICheckbox` is already there** (4/11, 0.67.0): `ui.checkbox(w, h)` is a **row** with **the
capsule of a switch** on the left and the place for the words on the right, which are a child
`UILabel` placed with `cb:box()`. It is the first widget **whose click means one thing and the system
does it**: `checked` is flipped before the app learns about it (`on_change(self, checked)`), and that
is why it does not call `on_activate`. The capsule is **the clipart character** —`U+F204`/`U+F205`,
rasterised by `tools/make_toggle_mark.py` (0.189.90)— and the focus ring goes **outside** it, which
is the only place where it fits. A page of five rows with one the dial does not touch and a dark one
is what can be made of it (docs/30, docs/90).

**And the button's frame has weight, and a page's present is again what the app asks for** (3/11,
0.56.2): the border is **three pixels** on a button larger than 24 (two on a small one, one on a
chip), the relief is one pixel thinner than the border (one pixel on a chip) and the pressed hole has
as many rings as the border. And `ui.present('gc16')` **was a present without a mode**: the root
canvas that the drawing left on the stack covered the app's argument and the `lua_pop` took it away,
that is, every present painted with the `du` the widgets ask for and the ghost of a text that had
moved stayed on the screen. The stack goes back to the height it had before the root, and the app's
`gc16` rules (docs/30, docs/50).

**And the focus is the strongest double frame on the page, and the page is white and round** (3/11,
0.56.2): after the border, the two pixels of the relief act as a **pause** and then comes a **band of
seven pixels** of the colour that cannot be mistaken, with the body inside —a ring that only doubles
the border reads as a thicker border—. Since a focus change is a state change, the app **washes it
with `gc16`** on the next turn; a `du` leaves the trace of the previous ring there. The page of
buttons becomes **eight white buttons** and **Lato Black** (19 340 B, OFL licence), a real round one:
its `g` has ninety-one points and did not fit in the block of edges with six spans per curve, and
that is why the reader now **cuts curves again with four and then three spans** before refusing a
glyph (docs/30, docs/50, docs/75).

**And the button already receives the person** (2/11, 0.49.0): the system gives the focus to the
first focusable widget, `up`/`left` and `down`/`right` walk the pressable widgets, `centre`
activates the one that has the focus, and the touch does the same with the finger on it. `focused`,
`focusable`, `on_focus`, `on_click` and `on_activate` are the contract; the system carries `pressed`
while the contact lasts, and any widget with `focusable = true` enters the same traversal even if it
is not a `ui.button` (docs/30).

**And the keyboard follows that focus** (0.91.0): a text box that takes keys (`box.keyboard`) opens
the band and receives the keys from it; a button or the empty page close it; the boxes are a target
of the finger and not of the dial (docs/30).

**And the cursor is the letter's cell flipped, and it blinks by itself** (0.92.0, 0.179.37): the
system flips it every 600 ms and marks **that cell** so that it is painted again with a `du`; the app
does not have to carry any clock. The flip is the same primitive as the selected cells —every level
changed for its opposite—, that is, in a two-tone box it is ink and paper and in a grey one the
letter keeps its shape. The cell is the width of the character under the cursor and, at the end of
the text, the one of an `M`; an empty box has it too, the cursor never leaves the box's frame, and
the letter under the cursor is drawn with the text (docs/30).

**And the band grows and shrinks with a swipe of the finger** (27/12/2026, the owner: *«Fer que el
teclat pugui créixer o encongir-se segons les necessitats del usuari. Només farem 1 pas més petit i un
dit més llarg · Swipe amunt començant sobre el teclat => ampliar teclat · Swipe avall que acaba sobre
el teclat => encongir teclat»*): **three sizes of key** —48, 64 and 84 pixels, the last one nine
millimetres and the finger of the rule— and two gestures. A swipe **up** that begins on the keys
(`kKeySwipePx`, forty pixels, is what makes a finger a swipe and not a thumb that slipped) takes the
band one step taller; a swipe **down** that began on the page and **ends over the band** —asked by the
router of `touch.cpp` when a page contact is over— takes it one step shorter. **A key is pressed when
the finger lifts** (`let_go`): it had to be, or the letter the swipe crossed would be typed, and the
two calls of the router that only say «there is no finger here any more» are now `keyboard_forget`.
The band still never takes more than two fifths of the view, so a glass too short for the step the
person asked for keeps the band it can hold, and the page is told with `on_resize` because the rows
the band takes are rows the page does not have. At the smallest step the swipe down is the page's
again (docs/30, docs/90, docs/93).

**And the keyboard is a class with a common parent** (0.93.0): `Keyboard` has the band, the finger,
the dial, the chosen block, the face and the geometry, and the children only say their id and their
rows. `QwertyKeyboard` is the usual keyboard and `AzertyKeyboard` the second, with the `a` and the
`q` at the head of the rows and `MAJ` on the shift key; a new keyboard is one more child and a row in
the list. The state belongs to the object and not to the file, and choosing one is changing the
object the free functions talk to: if the band is on screen, it goes down and comes back up with the
same alphabet. **The choice is a system setting** and not an app's: `cfg keyboard` gives the list,
`cfg keyboard <id>` saves it to the NVS (`cfg/keyboard`) and the boot reads it, with `qwerty` as a
fallback and a line if the name does not exist (docs/30, docs/70).

**And the fourth child is not a grid of keys** (0.192.71, the owner: *"You have to create a new
software keyboard: "Handwrite" … one band for numbers and symbols, the other for letters … The user
draws the stroke letter by letter and the keyboard gives the character"*): `handwrite` is the band
where one **draws** —two surfaces, one for letters and one for numbers and symbols, with the line of
what has been written on top— and what the parent asks of it is not a layout but four things:
`paints_itself`, `own_height`, `paint_own` and `own_touch`. The contact and the painting of the paper
are still the parent's, and the finger receives **every frame of the path** (a key is asked once,
where the finger falls; a letter needs the whole path). The 1.2 second pause that closes the letter
lives in the turn the kernel already asks for every lap (`ui::keyboard_owes_paint`), the model is the
kernel's (`hand.*`, docs/30) and what the model doubts comes out as **three candidates**, where the
tap of one of them is a new sample (docs/30, docs/45).

**And what makes the model really recognise** (1.1.54, the owner: *"handwriting recognition is
painful… it doesn't get a single one right. Review the code carefully, we'll have to widen the data
saved about the strokes, the size of the grid and the algorithm"*): three things and all three
measured. **The grid is twelve and not seven** (`ink::kSide`): with seven, a cell was fifteen percent
of the letter and an `e` and a `c` fell in the same forty-nine —no classifier separates them—; with
twelve, over a hundred synthetic glyphs drawn with scale, place and tremor, the model's hit rate goes
from 89 to 95 percent. **The other terms of the distance double with it** (proportion 6, strokes 18,
direction 8, place 4/24 and size 20) and the three thresholds go with them (`kFar` 140, `kNear` 40,
`kMargin` 20), and the size of the drawing is counted **in eighths of the field's height** and not of
its longest side, because the field's width is not what makes a letter big (and since 1.1.65 the
field is **a single one** for both zones, so what changes by eighths is the height and never the
width). **And the strokes narrow the list before comparing** (1.1.61, the owner: *"the letter a is a
single stroke… the i has two… the k has 3; with this you can limit the list to compare and be
faster"*): `guess` compares first only with the examples that have the **same strokes** as the
drawing —a sample of one stroke does not pay the hundred and forty-four cells of the distance for a
drawing of three— and, if that is not enough to write without asking, it makes a second pass with one
stroke more or one less, because a hand draws the same `a` one way or two.

**AND WHAT IS NOT READ IS A SAMPLE** (1.1.73, the owner: *"when no character is detected in the
Handwrite app the context must be used (which letter we were trying) and the user's stroke must be
used to train. That way we also make use of the detector's "misses""*). Until now a drawing the model
did not recognise was said on the band's line and thrown away: half the work done for nothing. Now
the letter the page asks for travels in both modes (`kb.teach`), that is, **the stroke nobody has
read is learnt as that letter** and is saved at once, with the note `nothing read: kept it as 'a'`.
What it costs is what it teaches: the failed attempts fatten the model (docs/30, docs/90).

**AND THE HAND BAND DOES EVERYTHING, AND THE PAGE ONLY TELLS IT WHAT** (1.1.69, the owner:
*"reorganise the app so that it uses the real keyboard and at the top the recognition box integrate
it into the keyboard… The handwrite app only enables learning mode or not… The learning mode could be
masked as a generic option of all keyboards, a "Settings" mode"*). The training app had its own
paper, its own pen and its own grid, and the band had another one: **two frames for the same letter**.
Now the paper is a single one —the band— and the app is left with a row of nine millimetres with the
letter it is the turn of, the box where the keyboard writes and three buttons: `Learn`, `Test` and
`Next`. The page says the letter (`kb.teach`) and turns the mode on (`kb.learning`); the keyboard
recognises, learns, **draws the twelve matrix it has read** and saves the sample at once. **The model
is asked with `hand.count`**, that is, the page knows how many samples each letter has and moves to
the next when it has three, and `Test` turns the mode off and counts the hits. **And the mode is an
option of the keyboard**: a gear at the foot of the band opens this keyboard's `Settings` —a door for
all of them—, where handwrite has `Model: letters/numbers` and `Learning: on/off`; the app can turn
it on anyway from Lua, because a page that teaches must not ask the person to go to the keyboard's
menu.

**AND THE QUEUE IS WHAT EACH LETTER NEEDS AND NOT THE ALPHABET** (1.1.84, the owner: *«the handwrite
app always repeats from a to z; it should reinforce the ones it does not detect well. Change the
order of the letters by need of samples»*). The page walked `a` to `z` and started again, so a letter
the model did not read came back only when its turn arrived. The queue is now ordered by **what each
letter still needs**: the samples it is missing (`kGoal` less `hand.count`) plus the times it has been
failed —a wrong reading, a `next`, a letter left after `kTries`, a drawing the band did not read—, and
the alphabet only decides a tie. A letter that has just failed steps back one place, so the same one
is not asked twice in a row, and the round that comes after starts with what failed in the one before
(docs/30, docs/90).

**AND A LETTER THAT THIS HAND WRITES WITH TWO STROKES IS NOT A DRAWING OF ONE** (1.1.68, the owner:
*"I write a "c" which has a single stroke and the keyboard recognises "f" (IMPOSSIBLE, IT HAS TWO
STROKES!) the method you use to detect is PATHETIC… if the Handwrite app and the keyboard have a
different size and position the strokes will not coincide!"*). The recogniser is a **k-NN over a 12×12
grid of three levels** (the cell counts passes of the path and not ink), with a Manhattan distance of
3 points per cell plus the proportion of the box (6), the number of strokes (18) and the direction of
each stroke (8 per third step), and three thresholds: `kNear` 40 writes without asking, `kMargin` 20
takes the second out of the first, and `kFar` 140 says the drawing is not any letter of the model.
The second pass, which was born because a hand counts micro-strokes, **also looked at the letters with
MORE strokes than the drawing**, and that comparison is what made a `c` of one stroke like an `f` of
two: now **a letter with more strokes is never compared** —the hand has not written it— and the second
pass only goes downwards. And **the size of the drawing inside the field has come out of the
distance** (`size`): it said how much of the field the drawing occupies, and the same small `c` on the
keyboard and a big one in the app added two eighths, forty points, which is the whole margin of
`kNear`; the grid is already scaled by the drawing's box, that is, the letter does not depend on the
size the finger made it with nor on where it fell inside its frame. What remains of the place is
`at_y` (24), which is what separates a `-` in the middle from an `_` at the foot, and the two bands
of the system have the same field height (`hand.caps().zone_h`, docs/30).

**And the band is a single paper** (1.1.65, the owner: *"I don't want zones, I want "abc" "123"
buttons, the Space, back and enter are ridiculous"*): the strip had two boxes with the name of each
model in the corner and the zone was chosen by **where the finger fell**, that is, a letter begun on
the left and finished on the right changed model in mid-stroke. Now the paper is the whole width of
the band, the model is said by an `abc`/`123` button at the foot —which only comes out when there are
no candidates, because a read character occupies that place—, and the foot is eighty with keys of
seventy-two: eight millimetres is what this screen asks for a thing that is touched (docs/93). The
keys are the house's round box with relief and the return and backspace icon is at **three fifths** of
the key, which was what made the pentagon and the cross look like scribbles.

**And the editor has three doors and a card that can be touched** (1.1.67, the owner: *"The Editor app
must only have "New", "Save" and "Save as". The "Open" option is done from the Files app. No
application must have "Open", it is always done through "Files"… the modals of "New" and the one of
"Save as" are small, horrible and badly drawn"*). `File → Open` opened the same path card as
`Save as` and did the file manager's job, that is, the editor has been left with **`New`, `Save`,
`Save as` and `Close`**. And the card was two hundred and eight pixels with the title at **scale 2**
—a blot, says docs/93— and two buttons of **56** (six millimetres): now it is counted in millimetres
as sheet 93 commands —title at scale 5, field and buttons of **nine** (81 px), margin of four, frame
of two pixels—, and when the view is short (the hand band on the T5S3 leaves **136 px**) the card
steps down: buttons at the minimum of seven, without a title, and margins of eight and of two.
**`Save` shows nothing**: it saves and that is it, and only the page without a name asks where it
goes.

**And the editor does not lose what a person has written** (1.1.66, the owner: *"The editor app loses
context between runs and with the interruption of an alarm, the buffer goes back to the default file,
losing everything it had written… the buffer must be saved somewhere if it has not been saved… Don't
use a default file if you start for the first time in the session, use a clean buffer"*). The editor
always opened the same example document copied to `/res`, and both a reboot and an alarm opened it
again on top of what was half done. Now **every open page is copied to `/data/editor/buffer`** —four
header lines with the path, whether it has changes and where the cursor was, and the document after
them— and this copy is what is opened when there is no better path: the path the prompt names rules,
unless the copy is of this same document and has changes, which is exactly the case of an alarm. The
save goes **every two seconds while there are changes** and at `on_pause`, `on_save` and `on_close`,
because a write is a temporary file and a rename and cannot be paid on every key. **And without a
copy the page is clean and has no name**: the example document stays in `/res` for whoever wants to
open it, but the editor no longer opens anything on its own account (docs/30, docs/70).

**And the trainer's paper is the same height as the band's zone** (`hand.caps().zone_h`): the model
counts **where** the drawing falls and **how much of the field it occupies** in eighths, that is, a
paper of 280 and a zone of 228 are two rules for the same letter and the same stroke falls an eighth
away in one and in the other. It does not come to make nothing be recognised —the threshold to write
without asking is 40 and an eighth of place is 24—, but it eats more than half the margin of each
letter, and when the size also changes by an eighth (20 more) the drawing is no longer clear enough to
write it alone. With the paper at the height of the zone, teaching and recognising look at the same
rule. The model file changes its mark (`INK4`) and the ones from the previous grid are refused whole
(docs/30, docs/70).

**And the whole path has a case** (1.1.57, the owner: *"it seems the app does not save the strokes to
the letters… I am always on the "a""*):
`test_the_band_reads_the_letter_that_the_trainer_taught` teaches a letter to the app with the screen's
finger, saves the model, opens a text box with the handwriting band and draws the same stroke in the
letters zone; what is asserted is what the box has afterwards, that is, the trainer and the keyboard
cannot say two different things without the suite saying so (docs/30, docs/45).

**And the LilyGO T-Koala is one more board** (0.94.0): the ESP32-WROVER-B of 4 MB of flash and 8 MB of
PSRAM —4 mapped— comes in as the `tkoala` environment, with its own board definition because the
platform does not carry any with `BOARD_HAS_PSRAM` and QSPI. Its HAL only says what is its own: the
**green LED of GPIO5** is a normal LED and not a WS2812 (it is switched on or off, the colour does not
fit), it has no key the firmware reads (the only button is RST) and the **microSD** goes to the HSPI
group that the manufacturer's silkscreen puts next to the slot (CS 15, SCK 14, MOSI 13, MISO 12). The
PSRAM is the chip's and `heap_limit_kb()` answers 4 096 only if the chip answers; a WROOM version
without PSRAM does not promise memory it does not have. The battery is not announced until the divider
has been measured (docs/50, docs/95). The emulator has the same model, with a card and without a
screen (docs/85).

**And a face is a file, which is what that table said was missing** (1/11, from 0.36.0 to 0.39.0).
The system's 5 × 7 font becomes **one more face of the same path**: `font::system_face()` and the
faces of a file share `font::width` and `font::runs`, and the drawing reads rectangles and does not
know where they come from. `ui.load_font(path)` gives **a `font` object** with `:text_width`, `:size`
and `:release`; `cv:font(f)` and `ui.font(f)` set it on a canvas or on the view (`nil` goes back to
the system's); and the block of glyphs is the app's and counts in its budget —768 B per face then,
**3 072 B since 0.55.0**, three faces at once—. A face was **up to 8 × 8** (now **16 × 16**) and of
**96 codes from 0x20 to 0x7F, in order and without holes**, and there are **four formats and the file
itself says which**: its own (`lunok-font 1`, a line of directives and the glyphs in `#` and `.`),
the **BDF** of an X server (`STARTFONT`, the `BITMAP` rows in hexadecimal), the **PCF**, which is a
compiled BDF (`bdftopcf`), with indexed tables and each table in the byte order it itself says, and
the **TTF**, which is not a table of bits but **outlines** (`lib/ttf`): a face of the latter has no
cell, its block is the whole file and `scale` means the body size in eighths of a pixel. A file that
is neither one thing nor the other is refused with the reason, and so is a BDF with a box of more than
sixteen columns. Eight cases of `test/test_font` and three of `test/test_ttf` prove it, refusals
included, with the real `.pcf` coming out **identical to the `.bdf`** it was compiled from and with
the `A` of the `.ttf` coming out **with the eight rows of the `.bdf`**. **Who converts a face into
pixels is the kernel and not the app**: Lua asks for `text` and that is it, because the clipping, the
scales and the accounting of the damage live in a single place.

**And a widget that goes away is cleaned before being released** (1/11): `cv:release()` **asks**, it
does not do. The widget and its children are left marked, the widget that paints receives **a single
rectangle, the parent's one** —the children's are all inside it, and filling the list of eight with
spans of the same hole ends in a `gc16` of the union, which is the opposite of cheap—, and the buffer
is cleared to white and the space goes back to the system **at the end of the next `present`**, when
that span of page has already been painted over. A ghost on the paper and an old block given to the
next canvas are the same error seen from two sides.

**And an object that points to a widget that is no longer there is not a dangling pointer**: the Lua
object keeps **the slot and the generation**, and every call checks both. If the widget has
disappeared, the call answers `nil, E_INVAL` ("this canvas is no longer on the screen"), `tostring`
says `canvas (gone)`, the collector does nothing (there is nothing to free twice) and no new canvas
can write through that object because the slot's generation has moved on. The only theoretical hole
is that the generation wraps around after the 65 536 canvases made.

**And the frame is no longer the buffer** (1/11): there are up to **32 widgets** and only **eight** with
a view of their own, and a widget without a view —a grid, a box, a spacer— **paints on the canvas that
contains it, clipped to its frame**, and its children are composed with the offset of each layer added
up. This is what makes a page with twenty labels possible, and it is what makes a `UILabel` need no
buffer.

**And since 0.102.0 the ceiling of 32 is no longer there**: the canvas table is taken from extra
memory at boot —**512 KB, 2 978 slots of 176 B**, expandable or trimmed by the board's memory— and the
list of children is linked (docs/30). **What remains pending is the price of this table on a board
without extra memory**: the call prefers PSRAM and falls back to the chip's RAM, that is, on the ATOM
the table eats internal RAM before any app runs. The risk, the numbers and what will be done about it
are in [`75`](75-memory-budget.md) §"The canvas table and internal RAM".

The **registry of events and gestures per widget**, with the local coordinates, is the next step: the
point, the `dx`/`dy` and the start of the gesture are computed **on the frame** (the place and the
chain of parents) and not on the buffer, that is, a widget **without a view must be able to receive
them too** —a grid that moves with the finger, a carousel that is swiped—, and what decides who
receives them is what contains the point, not what has pixels.

While the UILabel does not exist, `bar.cpp` carries an honest patch, and **the patch is the clipping**:
the title is written in the middle of the bar with a box (between the time and the load) and what
comes out of it is not drawn, that is, the text is already cut at the border and tramples on nothing.
What is missing is that the box be **a widget** and not two numbers computed in `bar.cpp`: the
clipping lives in `font::draw` (`Clip` parameter), which is where it has to live so that any text uses
it (1/11).
## What it costs, and how it is looked at (done on 1/11)

**Forty-six counters at the door** and `stats` at the prompt (docs/30, docs/50): every device, every
unit of the disk, the clock, the touch, the PSRAM, the kernel and the interpreter, with counts,
times, minimum, maximum and the moment of the last call. **The table is this build's and this
board's** —an ATOM has no screen and the Paper has no light— and every row that is there comes out
with zero if it has not been used (3/11, 0.57.1). It costs **9 076 B of flash and 1 208 B of RAM** on
the Paper (docs/75) and the whole system's log has a single shape, `[level][tag] message`
(docs/30, docs/85).

**What remains of this piece**, and it is not much:

| What | Why |
|---|---|
| The memory peak of a call | today the time is counted and not the bytes; `sys.heap()` gives the peak of the whole app and not of a call |
| The split of the paintings per mode | only `gc16` has a row of its own: `du`, `du4` and `a2` go together with `glass.flush` |
| A `stats` in JSON format or in a separate command | for a test script that wants the numbers without reading a table by eye |

## The EPUB reader, and why it is not an app (7/11)

PaperOS's EPUB reader **lays nothing out**: it asks the system for the page already
composed and draws it, because measuring words and deciding where each line goes is arithmetic over a
buffer and, in Lua, it would have to be done in spans because a callback has a budget. That is, porting
it is, above all, **porting an engine**: the ZIP container, the XHTML tokeniser, the paginator and the
open book —3 319 lines of C++ and 1 344 of tests in PaperOS— and then the app of 3 959 lines.

The whole plan, feature by feature and with the order of the phases, is in
[`46 · The EPUB: the engine and the port`](46-epub-engine-and-port.md). What has to be known from here:
three of the engine's pieces are already there —the **ZIP** (7/11, 0.126.0: `lib/zip`), the **XHTML
tokeniser** (7/11, 0.128.0: 186 + 805 lines and 12 cases) and the **paginator** (7/11, 0.130.0: 138 +
646 lines and 12 cases, which brings out a page as a plan: words with their place, rules and photo
boxes)—, the **line ink** has been there since 0.129.0 (bold, italic and `sup`/`sub` in
`lib/kernel/src/font.cpp`), the clock and the disk are there too, and the **faces with accents** are
there for the book's face (0.127.0: `à è é ç · " "` are drawn; the three system faces are still
ASCII). And the **open book** is already there (7/11, 0.131.0: `kernel/book.h` and `book.cpp`, 88 +
390 lines and 4 cases, with a real `.epub` written to the test's disk and a chapter inflated to
512 KB into extra memory). The **page drawn on a canvas** (0.132.0), the **Lua door** (0.132.0), the
**photo on a canvas** (0.133.0), the **reader app** (0.134.0, with the fingers and the keys on
0.135.0), the **full screen** (0.136.0), **the menus with the dark page** (0.137.0), **the foot with
the page count** (0.138.0) and, in 0.140.0, **the tap that turns the page** (the right half forwards
and the left one backwards), **the loading screen** (C8), **the page pass** (C10: `du` when both pages
are two-tone), **the error as a warning** (C12) and the **two faces of the book** (C13: a serif for
the body and a sans for the titles, both with Latin-1) are already there. And in 0.142.0 **the OPF
really read** (C2: `META-INF/container.xml` → OPF → `dc:title` and the `spine`, with `epub.read` and
the ZIP door, B6), which is what says the book's title and **the order of its chapters**. What is not
there and the reader asks for, with its sheet in docs/46: the **shelf thumbnail** (C16) —a book's cell
with its cover read from the cache, which is what the Files app does with a file's preview: the cache
has been written since 0.146.0 (C11) and no cell reads it yet—, with its **settings** (D7). **The
index (C14) is there since 0.143.0**, **the cover as a state (C7) since 0.144.0**, **going to a page
by number (C15) since 0.145.0** and **the shelf foot since 0.147.0**. And the **thumbnail cache
(C11) since 0.146.0**: the cover scaled to 64 pixels next to the book, written by the system and read
like one more photo. **And what comes behind, decided by the owner on 8/11**: the book's **embedded
fonts** (**done on 8/11, 0.150.0**: `epub.font`, the WOFF opened table by table and the book's face on
the page), **fixed layout**, **SVG** as an image and, at the very end, **the fourteen layout holes**;
and the `zip` doors (**B7** and **B8**) so that another app —a **file browser**— can open a `.zip`.
And on 8/11 **D6 is settled on both sides**: **`require`** (0.148.0) and the ceiling of a file at
**98 304 B** (0.149.0), with the reader split into **four files** —`reader.lua` **49 215 B**,
`chapters.lua`, `notice.lua` and `library.lua`, **64 411 B** in total—, that is, **49 089 B** of
margin at the largest file.

## The two apps the owner asked for on 9/11

Neither of the two is missing: **the time zone one** has been there since 0.170.0 (`tz`, with
`time.week` and, since 0.179.50, the daylight saving box instead of the leap one) and **the wipe one**
since 0.171.0 (`wipe`, with `fs.format` and `sys.reboot`), and both with their own icon and their case
in `test_apps` (docs/30, docs/40, docs/70). **And on 9/11, the same day, he asked for a third door** —
*"add also the littlefs format button to the wipe app"*—, which is 0.171.1: the system's flash is a
volume like the card and it is wiped with the same call (docs/30, docs/70).

**And on 12/11, a demo for a board without a screen**: *"make a demo app for the M5Atom Matrix:
multicolour LEDs like a rainbow and with smooth tone changes and movement"*. It is `apps/rainbow`
(0.179.18) and it asks for nothing the system does not have —`led.caps`, `led.pixel`, `sys.delay`,
`button.down`—: four fields that blend in tone and level, the panel's ceiling of twenty respected, and
the button to move to the next one. The whole contract, in docs/40; on the PC it is seen with the
window of 0.179.17 (`--board m5stack-atom-matrix --gui --run rainbow`, docs/85).

### What the wipe app left said

- **The card and the flash are wiped but not reformatted**: the format leaves the card's FAT and the
  littlefs superblock as they were and removes all the files and folders. Remaking them means
  unmounting and mounting the volume again, and **there is no board to test it on**; it stays here as
  an open decision, with the risk of leaving a volume the board does not recognise if it is done
  halfway (docs/70).
- **A volume and a folder of a volume are not the same**: `/data`, `/apps`, `/res` and `/fonts` are
  rows of the same flash, and `IStorage::format` does not receive any path, that is, the door looks at
  the mount's prefix and refuses a folder. The day there is a format per folder it will be another
  call and not this one (0.171.1, docs/70).
- **The bar cannot say how much is missing**: `fs.format` is a call and no more, that is, the page
  shows "I do not know yet" (`value` negative) and puts it at 100 when the answer arrives. A real bar
  would need a format in spans, and neither of the boards has one (docs/30).
- **And the page is the only thing that prevents an unwanted `fs.format`**: the system has no
  permission model and an app can call the door whenever it wants. What makes it honest is the
  warning card with the dial on the safe door; the day there are permissions (the reserved `E_PERM`
  of docs/30), this is the first door that should go through them.

### The foot of the list, which was the small paginator (10/11)

The owner, looking at the face viewer: *"at the bottom have you put a pager? why does it take so much
space and look so small? is this paginator the system's?"*. Yes it was —the foot of `ui.list`, in
0.167.0— and it had two real defects (0.174.2):

- **it was a separate drawing**: four balls of a four-pixel radius, when the system already has **the
  paginator of the PaperOS project** (`ui.dots`, in 0.112.0: balls of 19 and 25, a two-pixel ring,
  the bar that threads them and the three balls that shrink when the pages do not fit). Now **it is
  the same drawing**: `paint_dots` is a function of a box and a ball, the `ui.dots` call and the foot
  of a list, both with **the same ball of the design** since 0.176.0, and all the other numbers (the
  ring, the bar, the air) are **fractions of the ball**. A single idea, a single place (docs/30,
  docs/92);
- **it was painted at the bottom of the box and not under the rows**: with a box of 588 px and seven
  rows of 72, the air of 60 px fell **in between** the last row and the foot, and that read as a pager
  that takes half a page. The foot is painted now **where the last row of the page ends**, and the
  paper that is left over is under the foot, where a page ends. To know where it ends, `list_draw`
  receives **the rows the page has** (`rows`) as well as the ones it paints (`count`): a list of
  entries paints none —each entry paints itself— and the foot must fall under the last one anyway
  (docs/90);
- **and the band does not depend on the row** (0.176.0): it was a third of the row with a minimum of
  24 px (before 20) and a maximum of 37, that is, **the same widget came out at 20 pixels in a list of
  short rows, at 24 under a grid and at 25 inside a `ui.dots`** —three sizes of one thing—. Now
  `list_footer` does not look at the row and always returns **41**: the 37 of the design's box (ball
  of 25 and 12 of air below) plus the 4 of the line that closes the rows, which is where the strip
  starts under a grid and inside a `ui.dots` (docs/30, docs/92 §27).

- **and an app's list takes the whole page with `weight`** (0.174.3, the same day's next question:
  *"and why does the list widget not take the whole view down to the bottom?"*). Because the app gave
  it a **hand-measured** height —the view minus the header and a few rows of margin—, and a panel
  gives each child exactly the size it has unless the child says `weight`. The face viewer and the
  `about` say it now, the list's box reaches the bottom margin and, on the way, the viewer goes from
  two pages to one (ten files fit there) and the `about` from three to four pages of eight rows. From
  the `about` the header arithmetic also went —`motto_lines`, `summary_lines` and `used`—, which was
  the count needed when the list had to be measured by hand (docs/30, docs/90).

The `about` and the face viewer are the two pages that show it, and the case
`test_the_foot_of_a_list_is_the_paginator_of_the_system` holds it: the ball of the page being read is
a disc and the one of the others is a ring (both things fail with the code of 0.174.1). The third
thing it held —the foot **under the last row**— was undone by 0.183.2, which puts it back at the
bottom of the box (docs/30).

### `/fonts` is a door, and the face viewer (10/11)

The owner: *"/fonts must be like /apps, it must join /littlefs/fonts and /sd/fonts. In the case of what
the app sees it also adds its /apps/<id>/fonts"*, and right after: *"make a font viewer app. That it
opens all the formats supported by the system and shows the font"*. Until 0.174.0 `/fonts` was an
**alias** of a single folder of the disk (`res/fonts/`); now it is a **door of three places** with the
same shape as the apps' one (docs/30, docs/70).

- **The three places and their order**: the app's first (`apps/<id>/fonts`, only when it is an app who
  reads), the disk's after (`res/fonts/`, which is where `ui::boot` looks for the system face and where
  all the documents look for it) and the card's at the end (`fonts/`, and the folder is created at boot
  like the apps' one). **The disk has not moved**: the system face is where it was and
  `/fonts/dejavusans-bold.ttf` still means the same;
- **a name in two places is seen twice**, with the `/apps` asterisk on the card's copy
  (`*dejavusans.ttf`), and each name is a path that is read — it is the same mark and the same
  resolution, and there are not two different ones for two doors (docs/70);
- **an app's folder is not the board's**: the app's one is only seen by the app, because the disk reads
  `/fonts` with the prompt's session and there is no current app there. What the app finds there,
  however, **rules over the disk's**: an app that carries its own copy of a face sees it, and the
  disk's listing does not repeat it (docs/30);
- **and the viewer** (`apps/fonts`, with its own icon: a sheet with an `Aa` over a rule) opens **the
  kernel's four readers** —`.lfont`, `.bdf`, `.pcf` and TrueType— because the format is said by **the
  file and not the extension**: the same sniffing of four signatures that `font::load_any` uses. Each
  file is loaded once and returned, because this board keeps three at a time, and a file that is not a
  face **is not a row**: the console says the reason and the shelf only shows faces (the folder's
  `LICENCE.txt` is the case that shows it, 0.189.32);
- **a face's page** is what the face knows how to do: the name and what the kernel has taken from it
  —outlines or a cell of bits, how many codes, which line— and then the same words drawn with it at the
  sizes that are its due. **A face of bits stays at its size and at its doubles** (a cell of 6x12
  enlarged four times is a blot and not a bigger letter) and **a face of outlines is drawn at every
  size**; the page says so with a line and the reader does not guess it;
- **and the way back is the button and the pinch**, with `app.view_push` like the detail of `about`: the
  system's gesture puts a view down and the app hears it in `on_back` (docs/30);
- **the disk now carries a face of each format** so that the viewer shows the four on the board and not
  only on the emulator: `sample-8x8.bdf` (862 B), `sample-8x8.pcf` (968 B) and
  `dejavusansmono-6x12.lfont` (9 017 B, coming out of `tools/ttf_to_lfont.py` at a body of ten pixels)
  in addition to the six of DejaVu. They are **9 KB** on a disk of 1.4 MB, and what they buy is that a
  board without a PC next to it can say **what it knows how to read** (docs/30).

### The time zone, with the system widgets (10/11)

The owner, with the page on the emulator: *"the dropdown there is in TimeZone with "Week stats" has no
look that shows it is a dropdown list? on the other hand, the NTP sync button does not look like a
system button either... are they UI widgets or do you use something else? the focus seems not to work
with them"*. **All four things were true and had a single cause**: the page had no widget at all. The
dropdown was a `ui.frame` with a text, a two-line arrow and a `ui.rect` for the chosen row; the button
was a one-pixel frame with the word inside; the box was a one-pixel square with a `ui.line` cross; and
the focus did not reach them because **there was nothing focusable** (docs/30, docs/92).

- **Now they are the system widgets**: a `ui.button` with `title` and `primary`, a `ui.checkbox` with
  its label inside and a `ui.selector` with `label` and `items`, and the list of the two days is a
  system `ui.menu` under the field (0.174.0). The map **stays with primitives**: it is an image and a
  band of fifteen degrees, and the finger is the only thing that reads it;
- **and the dial is the system's again**: the arrows walk the ring and the centre is Enter, that is,
  the time is chosen with the finger —the app needs a touch screen to start— and the three options with
  the dial. **The three taps of the centre no longer close the page**: they are three activations, and
  the exit is the screen's pinch, which is the rule of any page with widgets (docs/30);
- **`net.ntp()` never answered an app** —a real error of the bridge, since the call exists—:
  `net_progress` resolves the promise the registry keeps in `kNetKey` and `l_net_ntp` was **the only
  one of the seven network calls** that did not put it there, that is, a `net.ntp():await()` of an app
  waited for ever while the console's `ntp` command answered (the console waits for the native waiter
  and not this promise). The case of the `tz` page found it, which is the first app of the tree that
  asks a server for the time, and `test_net_ntp_answers_the_app_and_not_only_the_shell` holds it, which
  fails without the fix (docs/30, docs/85);
- **and a refusal arrives as a throw, not as a `nil`** (the contract of every promise of this system):
  the button of a board without saved network —the most normal board there is— took the app with it.
  The request goes inside a `pcall` and each code says its sentence to a person (`no network saved`,
  `the server did not answer`, `the radio is busy`). The click is a hook and a hook cannot wait, that
  is, the button leaves the wish and it is the page's loop who asks for the time —the rule the accept of
  a card already follows—; while it waits, the button is `disabled`, and the request has **eight
  seconds** of deadline and not the system's twenty (docs/30).

### The card that did not clean (10/11)

The owner: *"it seems the modals do not clean the screen correctly when they close"*. It was true, and
the cause is one of design: **a card has no buffer** —it costs no pixel, which is what we wanted— and
therefore it paints its ink **inside the page's pixels**. Nothing keeps a copy of them, and the
`release` only marked the rectangle: the page kept the card's frame and words for ever (measured on the
emulator with a page of labels and buttons, 10/11).

- **What the system does now** (0.173.2): it fills the card's frame **with the page's paper** (the
  level of the app's last `ui.clear`, white if it has done none) and **asks every widget that was
  inside it to paint itself again**; the frame is drawn with the card's radius, because the corners are
  the page's. A page of widgets —the case of `wipe`, and the one of any app that uses
  `ui.label`/`ui.button`/`ui.canvas`— **comes back whole by itself**;
- **what cannot come back is what the app has painted with primitives** (`ui.text`, `ui.rect`…): that
  is not a widget and does not know how to draw itself, and it is the app who must paint the page again
  when the card leaves. It is the recipe the editor already used and that `docs/30` did not say
  anywhere;
- **and the hole is the app's when the view has an `on_draw`** (0.173.3, and it is a question of the
  owner: *"the app should repaint its damaged area, no?"*). The mechanism was already there —
  `ui.present` calls the drawing of the root, clipped in the rectangle it owes—, that is, it was enough
  **not to cover it with paper**: the system marks the hole, the app's drawing repaints it and the page
  comes back **with its primitives**. Without the flag, the hole was painted twice —a wash of `gl16` for
  a drawing of `du` that covered it straight away—, which on this screen is a pass of ink for nothing.
  It is the preferred path: **an app that paints its page by hand sets `ui.root().on_draw` and has to do
  nothing else when a modal leaves**. The paper remains as a fallback for the pages that have no drawing
  of their own, which is the case of `wipe` (docs/30, docs/75);
- **the copy of the pixels under the card is no longer on the list** (it was the open decision of
  0.173.2: 49 400 B for a card of 380 × 260). With `on_draw` a page comes back whole without any copy,
  and an app that paints with primitives and does not want its `on_draw` is an app that can be written
  the good way; the budget of the board without PSRAM would not pay it (docs/30, docs/75).

## Out of v1

| Thing | Why it stays out |
|---|---|
| SD card on the ATOM | There is no hardware (on the Paper it is there, and it is step 7) |
| Firmware update (OTA) | The partition table already leaves the hole, but the two slots were merged to make Bluetooth fit |
| Audio | Neither hardware nor need |
| Several apps at once | It is a non-goal, not a pending milestone |

## How a milestone is closed

1. The criterion passes on the emulator, with a test script.
2. The criterion passes on the board, or it is said exactly which part could not be tested and why.
3. The measured numbers are written in `75`.
4. If a decision has changed, the document of the matter is changed **before** closing the milestone.

## Handwriting: where the ink falls and how much it occupies (0.195.0)

**What was failing and it was not the grid** (the owner: *"it does not detect the symbols well, maybe
the grid is too small? … I want it to understand me"*). `ink::raster` found the box **of the drawing**,
scaled it by the longest side and centred it; that is, the place where the person had drawn and the
size of what had been drawn were thrown away before reaching the grid. Measured with a program on the
PC against `lib/ink`:

| Pair | Distance before | Now |
|---|---|---|
| `-` and `_` | **0** (the same seven cells) | **36** |
| `.` and `-` | **0** (a tap of four pixels was a whole line) | **48** |
| `'` and `,` | **0** | **60** |
| `:` and `;` | 6 | 28 |
| `-` drawn a little higher than another `-` | 0 | 12 (under `kNear`: it is still the same one) |
| `o` and `0` | 0 | 0 (a narrow `0` was separated by the proportion, not by this) |

**What has been added**: `Grid` carries three more numbers —`at_x`, `at_y` and `size`, in eighths of
the field where it has been drawn— and the distance counts them with different weights: **12** per
eighth of `at_y`, because the writing line is what separates the middle from the foot; **10** per
eighth of `size`, because it is what separates a dot from a line; and **2** for `at_x`, because the
training paper is wide and *where, across, a person draws is noise*.

**The field is said by someone**: `ink::Field` (a rectangle in the coordinates of the points). The
training app passes it its paper (`hand.grid(strokes, w, h)`, or `hand.add`/`hand.guess` with the same
two numbers) and the kernel's band passes it **the zone** where it has been drawn —the half of the
letters or the one of the symbols, not the whole band—. A field that is not said (zero width or height)
leaves the grid as it was, which is what a caller that does not pass it sees.

**A tap is a dot**: a drawing with all the points in the same place was refused —"a press is not a
letter"— and the `.` could not be written. Now it is a glyph of one cell, and its zero `size` is what
separates it from a line.

**And the price, said clearly**: the model file goes from sixteen bytes per sample to **nineteen** and
the mark from `INK1` to `INK2`, that is, **the models saved before are refused** and have to be trained
again. The thresholds of the decision (`kFar` 70, `kNear` 20, `kMargin` 10) are not touched, because the
part of the distance that comes from the cells has not changed.

## 1.1.47 — the direction of the stroke, and a `Save` that did not go out

**The direction, which is what the ink does not say** (the owner: *"the Handrwrite must also save the
direction of the stroke, that way it will be easier to detect the right character"*). Until now the
model saved **where** the ink is —the forty-nine cells, the number of strokes, the proportion of the
frame and the place and the size inside the field— and not **where the finger goes**, that is, two
characters that make the same drawing (an `n` and a `u`, a `6` and a `9`, a `b` and a `d`) were, for
the model, the same character. Measured with a program on the PC against `lib/ink` (the same path of
points, given backwards):

| Pair | Distance with the cells | With the direction |
|---|---|---|
| A line and the same line begun from the other end | **0** (the same seven cells, the same frame, one stroke) | **16** |
| An arc of three strokes and the same arc backwards | **0** | **48** |
| A line and the same one twelve pixels higher | 0 | **0** (the third does not move: the one who draws the same stroke a little lower is still the same letter) |

**What has been added**: `Grid` carries a `Way` —where **each** of the six strokes **begins** and
**ends**, in thirds of the frame and in the order in which they were made— and the distance counts it
with a weight of **4 per third of difference**: the same drawing made backwards is two steps per stroke
and sixteen points, which is enough for a `6` and a `9` not to be confused when everything else is
equal, and little next to the twenty-five that separate two different letters. **Three thirds and not
seven cells** because the same letter begun a little further on has to keep being the same one.

**The price, and this time it is not paid**: the model file goes from nineteen bytes per sample to
**thirty-one** —twelve more, two for each one of the six strokes— and the mark from `INK2` to `INK3`;
but an `INK2` **is still read** (the nineteen bytes it carries are the first nineteen of an `INK3`),
that is, what a person had learnt is not thrown away: the old samples have no direction and do not
count in this part of the distance, and the ones added afterwards already carry it.

**And the `Save` that could not be pressed** (the owner: *"the Handwrite app does not let you save,
"save" is grey"*): the key went out when the model already had the drawing that had just been made, and
a **repeated** sample is not a new one —the model refuses it because it is the same—, that is, the
person was left with the letter alive on the paper, the `Save` grey and no way to close that attempt
other than `Skip`. Now the key lights up with anything in the hand: what is being drawn, what is on the
paper or what is not in the disk yet. **And the paper shows where each stroke begins** —a hole of paper
in the middle of the pen, at the first point—, which is what makes the direction the model saves
visible.
