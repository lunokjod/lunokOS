# 10 · Architecture

## The layers

```mermaid
graph TD
  A["apps/<id>/*.lua"] --> B["luabind<br/>sys · app · Promise · console · term · time<br/>alarm · fs · net · http · qr · json · led · imu · button · power"]
  B --> C["kernel<br/>scheduler · events · alarms<br/>apps · vfs · clock · memory · log · shell"]
  C --> D["PAL<br/>queue · timer · console · log · uptime"]
  C --> E["HAL<br/>IPlatform · IClock · IStorage · IKeyValue · INet<br/>IPower · ILed · IInput · IImu · IDisplay"]
  D --> F["pal_esp32 / pal_host"]
  E --> G["hal_atom / hal_emulator"]
```

Three ideas that explain the rest:

1. **The kernel does not know what hardware is there.** It only asks `Platform::caps()` and calls
   interfaces.
2. **The kernel does not know what system is underneath.** It does not call Arduino nor FreeRTOS
   nor `esp_*`: it asks the PAL for a queue, a timer, a clock and a console.
3. **The two layers underneath are interchangeable by build.** `lib_ignore` makes the ATOM
   environment never see the emulator's code and vice versa.

## Who can call Lua

| Context | Can call `lua_*` |
|---|---|
| Kernel task | **Yes**, and only it |
| Auxiliary tasks (network, disk) | No. They only let POD events go on the queue |
| Interrupts | No. They only enqueue POD events |
| Serial console (read) | No. The kernel reads it and then dispatches |

This is the rule that makes any lock around the interpreter unnecessary. If a `mutex` is ever needed
to touch Lua, it means this rule has been broken.

## The kernel loop

```
forever (kernel::poll):
  wait       = the nearest short one: app turn, deadline of a promise, the
               next alarm or the hand's cadence (if there is none, idle)
  event = queue.receive(wait)              # blocks until the event or the deadline
  if event: dispatch(event)
  net::poll()                              # the radio, asked and never waited for
  deliver the alarms that are due, and arm the next one
  button::poll()                           # the button, asked on every turn
  power::poll()                            # a sleep an app has asked for, between turns
  save the alarms if the queue has changed
  read the console and route it (to the app or to the shell)
  shell::poll_app()                        # the app's turn: resumes the coroutine if due
  led::poll()                              # the light, drawn at the end of the turn, only if it changes
```

Four things follow from the loop:

- **There is no `delay` in the code.** When the system has nothing to do, the queue blocks it until
  the next deadline, and so consumption at rest depends on the hardware and not on the code.
- **But the wait cannot exceed the hand** (0.179.21): the keys and the screen **are asked on the
  turn and push no event**, that is, what the queue waits for is exactly what a press has to wait
  for. While the board has a key or a screen, the block is cut to **ten milliseconds** —the period
  with which the GT911 sweeps the panel, docs/50—, and not to whatever deadline is nearer. Before
  this there were two real cliffs: at the prompt it waited **a whole second**, and with an app
  waiting for a promise it waited **the deadline of that promise** —`button.wait()` has twenty by
  default and a `net.connect` eight—, that is, the board did not hear its own button. A board with
  neither key nor screen (the T-Koala) keeps the long wait, because there is no hand to miss.
- **Alarms are not queue events**: they are looked at on every turn, and that is why the wait
  shortens to their deadline. An alarm that falls due while the kernel is attending to something
  else is not delayed by more than one turn.
- **The hardware is asked, not notified**: the radio, the button and the light are polled on every
  turn. An interrupt would only serve to gain milliseconds that this system does not need —and the
  price of not having one is that the turn has to look again often, which is what the hand's
  cadence does—.
- **The app has the last turn.** When its turn comes, the console has already been read and the
  alarms have already been delivered, that is, a byte that has just arrived is already in the queue
  when the app wakes up.

**What there is, is an instruction budget per turn**: 20 000 since 0.174.7 —it used to be 100 000—
and adjustable with `cfg turn <n>`, and when they run out the task does `lua_yield` and the kernel
takes the turn back. An app that does not yield does not hang the board: it runs in pieces, and
`!!exit`/3 ESC close it. The number is not about performance but **about latency**: it is what a
finger on the screen or a key can expect the kernel to look again. Killing with `E_BUDGET` after
two warnings is not there yet (docs/20, docs/75).

## Events

All events are fixed-size structures (POD), with no pointer to dynamic memory, with a fixed-size
queue. The queue is the system's `xQueueSend`: if it fills up, the queue refuses the event and
whoever asked for it gets `false`; there are no priorities to discard.

The kernel dispatches **three** types, and the rest of the turn's work does not go through the
queue:

| Type | Who generates it | What the kernel does |
|---|---|---|
| `kEventSystem` | the system itself (`a == 1` means "quit") | stops the loop |
| `kEventConsoleRx` | the console | nothing here: the console is read on every turn |
| `kEventTimer` | timers | nothing here: the deadlines are counted on every turn |

The rest of the PAL types (`kEventAlarmDue`, `kEventPromiseDone`, `kEventAppExit`,
`kEventPower`) are declared there for the day a real queue is needed; today the alarms, the
promises, the exit of an app and the sleep are looked at on every turn (docs/60).

## Boot

1. The PAL boots (console, monotonic clock, queue) and the log starts in the RAM ring. Then it
   waits for the console to fall silent: the board opens the UART before us and the first bytes
   after a reset are garbage, and the shell must not answer bytes that nobody wrote. **It is not a
   clock**: the line says how long it has had no edge and no byte, and the quarter of a second is
   only the ceiling of a line that does not fall silent (a quiet line is taken as good after
   ~12 ms, docs/50).
2. The board is asked what it has (`Platform::caps()`).
3. The volumes are mounted. `/littlefs` is **mandatory** and is always mounted; `/nvs` is there if
   the board has it, and `/sd` only on the board that has a slot and with a card inside (the Paper:
   docs/50). If `/littlefs` does not mount, the error is logged and the system continues without
   apps.
4. `cfg/` is read (if it is not there, the default configuration is taken and it is said in the
   log).
5. The clock is initialised with the best available source.
6. The persistent alarms that fell due while the system was off are replayed.
7. The `lunok>` prompt is opened.

**There is no app registry at boot**: `/apps` is read when someone asks for the list, and boot time
does not depend on how many apps there are (docs/40).

If any step from 2 to 6 fails, the system **does not stop**: it leaves the log on the console and
opens the prompt with fewer capabilities. **There is no safe mode** (yet): a board that boots with
an app that crashes closes it and goes back to the prompt, which is the recovery path that exists
today.

## States of an app

```mermaid
stateDiagram-v2
  [*] --> Loading
  Loading --> Running: on_load + on_open
  Loading --> Error: manifest, syntax or memory error
  Running --> Paused: another app moves to the foreground
  Paused --> Running: back to the foreground
  Running --> Closing: app.exit() or exit sequence
  Paused --> Closing: it closes without coming back
  Closing --> [*]: on_pause, on_save, on_close
  Error --> [*]: the VM is discarded, log and prompt
```

`Paused` exists in the documentation, but in v1 it is not reached with a second live app: when an
alarm brings an app to the front, the foreground one is **closed** (`Closing`) and is rebuilt
afterwards if its turn comes. Two apps are never loaded at the same time.

## Repository map

```
platformio.ini          ten environments: atom-lite (two bands, one per radio), atom-matrix,
                        paper, esp32-devkit, tkoala, t5s3, timer-camera, emulator and test
partitions.csv          its own partitions (app + littlefs + nvs + coredump)
src/main_idf.cpp        the IDF's app_main(): the call into the kernel (and main.cpp is a stub
                        that boots nothing)
lib/
  kernel/               scheduler, events, app manager, vfs,
                        clock, memory, log, shell, the policy of the light,
                        of the button, of the power and of the radio; the view of an
                        app (ui.cpp), the screen buffer (display.cpp), the
                        system bar (bar.cpp) and its font (font.cpp),
                        and the touch with the gestures and the rotation (touch.cpp,
                        orientation.cpp)
  alarms/               the alarm queue, with nothing of Lua inside
  lua/                  vendored Lua 5.4, with the flags of 20 · The interpreter
  luabind/              the Lua layer: a single file with the whole API of 30
  hal/                  the interface headers (it has no code)
  hal_esp32/            what belongs to the chip and not to any board: LittleFS, NVS,
                        clock, sleep, keys on a GPIO, WS2812 strip, radio,
                        SD card, camera, web server and mDNS (the seven boards
                        use it, docs/50)
  pal/                  the platform layer headers (it has no code)
  hal_atom/             what belongs to the M5 ATOM family: its identity, the pin
                        of the light and of the button and the Matrix's MPU6886
  board_atom/           the Lite's identity, headers only: identity.h says the
                        name and 1 light, impl.h says what to link
  board_matrix/         the same for the Matrix: "m5stack-atom-matrix" and 25 lights;
                        the two are never seen at the same time (lib_ignore, docs/50)
  board_paper/          the Paper's identity: "m5stack-paper", no light and no
                        sensor (docs/50)
  hal_paper/            what belongs to the M5 Paper: the *main power hold*, the
                        three-key dial, the card in the slot and the internal
                        I2C bus, with the panel (IT8951) and the touch (GT911)
                        on top of what belongs to the chip, in hal_esp32 (docs/50)
  board_esp32/          the bare DevKit's identity: "esp32dev" (docs/50)
  board_t5s3/           the identity of the LilyGO T5 E-Paper S3 Pro:
                        "lilygo-t5s3-epaper-pro" (docs/50)
  hal_t5s3/             what belongs to the T5S3: the ED047TC1 panel by epdiy, the
                        TPS65185 power and the touch, on top of hal_esp32
  board_tkoala/         the LilyGO T-Koala's identity: "ttgo-t-koala", one LED
                        and no sensor (docs/50)
  hal_tkoala/           what belongs to the T-Koala: the GPIO5 LED, the card
                        on the HSPI pins and the PSRAM of the WROVER-B
  board_timercam/       the identity of the M5 TimerCamera-F: "m5-timer-camera-f",
                        a status LED, no screen and no key (docs/50)
  hal_timercam/         what belongs to the TimerCamera-F: the GPIO2 LED, the
                        current latch on GPIO33, the cell of GPIO38 and the
                        BM8563 at the back, with the sleep that is a shutdown (docs/50)
  hal_emulator/         implementation for the PC (it includes the emulator's main());
                        same headers, and the identity answers the model that
                        it has been told (`--board`, docs/85)
  pal_esp32/            FreeRTOS/ESP-IDF
  pal_host/             POSIX
  json/                 pull JSON parser, for manifests and cfg
  qr/                   any QR that this build can draw
boards/                 board definitions that PlatformIO does not carry: the Paper's,
                        the T-Koala's, the T5S3's and the TimerCamera's
                        (boards_dir in platformio.ini, docs/80)
apps/                   the project's apps, one folder per id (`apps/<id>/`),
                        with its `manifest.json` and, if it has them, its `res/`
data/                   what belongs to the system in the LittleFS image: `res/` and
                        `data/`. The apps are not there: the disk of each board is
                        mounted by `tools/make_disk.py` at `build/disk/<environment>`
                        (docs/70)
emulator/               the emulator's test disk (outside git)
test/                   native tests (Unity) and scripts for the emulator
docs/                   these documents
```

## The documentation

These documents explain **how the project works today**, and they have three rules:

- **The code has the final say.** If a document and the code do not say the same thing, the
  document is wrong. When something is changed, the document that describes it is changed **in the
  same commit**.
- **It is not a history.** What has been fixed, when and with how much flash is said by git
  (`git log`), and the live metrics are in `75`. A document that fills up with chronicles stops
  being readable just when it is needed most.
- **What is not there is said.** A call of the contract with no code behind it is marked, and what
  has not been measured is said to be **pending** instead of giving a number that nobody has taken.

`90 · Roadmap` is the only list of work, and it only has what is missing.

## Where each new thing goes

| I want to add… | Where it goes |
|---|---|
| A new call of Lua | `lib/luabind/` + contract in `30 · API` + test |
| A new piece of hardware | Interface in `lib/hal/`; if it belongs to the chip and not to a board, in `lib/hal_esp32/`; if not, in each `hal_<board>` |
| A new board | `lib/board_<id>/` with `include/board/identity.h` (the board's name and how many lights it has) and `impl.h`, its `-I` in `platformio.ini` and the other boards in `lib_ignore`; if the board has no HAL, also `lib/hal_<id>/` |
| A rule that applies to all boards | `lib/kernel/` |
| Something that depends on the system underneath | `lib/pal/` and the two `pal_*` |
| An app | `apps/<id>/`, never inside the kernel; the disk of each board is mounted by `tools/make_disk.py` |
| A utility library | `lib/<name>/`, and **exposed to Lua** (see below) |

## Every utility library is visible from Lua

**The rule (30/10):** a library that does something useful and that no app can call is half a
library. If the computation does not depend on anything in the system (it does not touch hardware,
it does not touch files), **it is exposed to Lua** with its table; if it depends on the system, it
is exposed through the kernel call that decides (like `net.*`, which is not the HAL but the
kernel's policy). And if it is not exposed, **it is said why** in this same document.

| Library | What it does | How it is seen from Lua |
|---|---|---|
| `alarms` | ordered alarm queue, with repeats and a lost counter | table `alarm` (`alarm.at`, `after`, `cancel`, `list`, `caps`) |
| `json` | read a field of a JSON text without building any tree | table `json` (`json.get_string`, `json.get_int`) |
| `qr` | any QR: versions 1-20, L/M/Q/H levels, numeric, alphanumeric and byte modes | table `qr` (`qr.encode`, `qr.caps`) |
| `lua` | the interpreter | it is what is underneath everything; the app already uses it |
| `hal` | the hardware | **never directly**: `fs.*`, `net.*`, `time.*`, `console.*` go through the kernel, which is what decides when to switch on, when to wait and when to say no |
| `pal` | serial port, console, queues | `console.*` and `term.*` |
| `kernel` | VFS, shell, network, apps | `fs.*`, `net.*`, `http.get`, `app.*`, `sys.*` |
| `epub` | the EPUB: the zip, the OPF, the XHTML and the paginator | table `epub` (`epub.open`, `books`, `page`, `picture`…, docs/46) |
| `img` | PNG, JPEG, BMP, GIF, ICO and netpbm, with the mask and the dither | **not directly**: `ui.image`, `cv:image` and `ui.image_info` go through the kernel, which is what has the canvas where the drawing goes |
| `inflate` | deflate in a block of the caller's | **not directly**: `zip` and `img` use it; an app has nothing to do with it |
| `lz4` | the LZ4 block of the compressed atlases, read back | **not directly**: `img` uses it for the `LZ4A` atlases of the tile packs; an app has nothing to do with it |
| `zip` | the zip of a book: central directory, `stored` and `deflate` entries | **not directly**: `epub` goes over it (docs/46 B8 leaves `zip.extract` as pending) |
| `ttf` | an outline face of a `.ttf` | **not directly**: `ui.load_font` and the faces of `/fonts` go through the kernel |

A new library that does not appear in this table is an oversight, not a decision: when one is
added, it is added here with what Lua sees of it, or with the reason for seeing nothing there.
