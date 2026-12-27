# lunokOS

Minimal system for ESP32 that runs **one Lua app at a time** and exposes the hardware as optional
capabilities. The same code compiles for the board and for the PC, where an emulator makes it work
with the same prompt, the same file system and the same memory ceiling.

> **Status: M0 to M7 done, with the field measurements of M5, M6 and M7 pending** (M4 includes the SD
> card, which on the Paper already mounts and reads); of **M8** the identity is already there —the
> emulator receives the board it has to be (`--board`) and `sys.board` says its name— and the fake
> hardware that comes from the model, and what is left is the shape of the keys and being able to
> press them by hand. The eight boards compile, the emulator is interactive and **runs Lua apps**:
> `run calculator` starts a real app on the screen, **on the board too**. Apps can **wait with
> promises** (`sys.delay(300):await()`) without stopping the kernel, **read lines** with
> `console.read_line()`,
> **write with colours** with `term`, ask what there is with `sys.caps()`, open a file with `open`
> (which asks which app, **every time**) and **set alarms**: `alarm.at`/`after`/`cancel`/`list`/`caps`,
> with `on_alarm` delivered to the app that is running, in a **window** if it is not there, or bringing
> it to the front with `raise`. There are also `time.now`/`now_ms`/`caps`, and **alarms that survive a
> reboot** (`persist`, in the NVS). An app that closes to make way for another receives
> `on_pause`/`on_save`/`on_close`. **870 native tests** in **29 suites**, and on 9/12 the 870 green
> —the six that were red and why, in docs/80—. On the ATOM (10/11): **2 273 525 B** of flash (86.7 % of
> the application partition, 2 621 440 B) and **122 776 B** of static RAM (37.5 % of 327 680 B).
>
> **The files** can already be read and written from Lua: `fs.list`/`stat`/`read`/`read_at`/`write`
> (writing is **atomic**: a temporary file and a rename), `mkdir`/`remove`/`rename`, `fs.data()` for its
> own corner, and `fs.open` with a **file object** (`read`/`write`/`seek`/`size`/`close`, **eight open**
> at most). Each app touches **eight places and no more**: `/data/<id>/` and `/cfg/`, which are
> writable; `/rtc` and `/fram`, which are **raw memory** (the chip's RTC one and the FRAM) and can also
> be written; and `/res/` (its own: `apps/<id>/res/`), `/apps/`, `/fonts/` (the disk's faces, the
> card's and the ones the app itself carries) and `/sd/`, which are only read; and **the limit is the
> disk**: there is no quota. **`fs.format('/nvs')`, `fs.format('/sd')` and `fs.format('/littlefs')` are
> the only door that reaches outside this ground** —they wipe the key store, the card and the system's
> flash, which is what the `wipe` app does with three buttons and a warning card for each—, and
> `sys.reboot()` is the reboot the same page offers at the end. A path with spaces can be written in
> quotes (`cat "res/el meu fitxer.txt"`). **`/cfg/` is a door and not a disk**: it points to `cfg/<id>/`
> of the card if there is one and of the flash if not, and the person chooses it (`cfg` on the console,
> `fs.cfg()` in Lua).
>
> **The network** already lights up without stopping anything: `net.connect(ssid, pass)` returns a
> **promise** and the kernel checks how it goes at every turn, with the deadline counted by the system
> (`E_TIMEOUT`) and a single attempt at a time (`E_BUSY`). And the password is not written anywhere:
> **provisioning is Espressif's** (Security 1 with proof of possession, and **Bluetooth** by default,
> with `provision softap` as the path without Bluetooth), so the network is carried in by the phone with
> the *ESP BLE Provisioning* app; `net.provision()` **draws the QR on the serial port** (written here,
> `lib/qr`), is resolved when the board is on the network and `net.forget()` erases it. That library
> makes **any QR** (levels L/M/Q/H, numeric/alphanumeric/byte modes) and **can also be called from Lua**
> (`qr.encode`), just like JSON (`json.get_string`): every useful library is seen from Lua, and it is
> written in `docs/10`.
>
> **The radio is the system's and it is turned on for a job, not for a state**: `wifi`, `provision`,
> `ntp` and `http` are **commands** of the shell (not apps), they go through a **queue of requests** one
> at a time, and when the queue empties the radio is turned off. A task that needs the network carries
> it itself: `ntp` and `http.get` connect with what the board has saved and let it go at the end.
> `http.get(url)` downloads a **page with TLS** (the build's bundle of authorities, no certificate in
> the repository) and returns a promise with `{status, body, bytes}`. The NVS can be looked at in **read
> only** as a directory (`ls /nvs`).
>
> **All the apps carry an icon** (0.170.1): the manifest declares it, the PNG is in `res/` and the
> launcher draws it in the cell; an app without an icon is a cell with a letter, and the suite turns it
> red the day it appears (`test_every_app_of_the_repository_carries_an_icon`, docs/40).
>
> **The page knows how to show images.** `ui.image(x, y, path[, w, h[, mode[, mask]]])` draws a file of
> the disk in the app's view and `ui.image_info(path)` says its family and its size without drawing it:
> **PNG, JPEG, BMP, GIF, ICO** and the netpbm **PBM/PGM/PPM**, all with the same code that compiles for
> the board. The colour falls to the sixteen inks with their luminance and an **ordered dither** —a
> gradient looks like a gradient—, an image with transparency is composed over the paper, and an image
> the system does not read says so with a code instead of coming out crooked. Who uses them is the
> reader, which draws the book's cover and figures.
>
> **There is a real editor.** `run editor [path]` is a graphical text editor commanded with the system's
> menu bar —**File** opens, saves, saves as and closes; **View** makes it read-only and splits the long
> lines, both with a box inside the menu— and the path is written in a card with the keyboard. The file
> the person names at the prompt is the only one on that disk the app can save (`E_INVAL` from another
> path), and the console knows how to be **raw** (`console.raw` and `console.read_byte`: whole arrows,
> no echo and no line) for an app that wants to read the keys itself.
>
> **The page has widgets and the system draws them.** `ui.panel`, `ui.list`, `ui.textbox`,
> `ui.textbox_multiline`, `ui.selector`, `ui.checkbox`, `ui.progress`, `ui.slider`, `ui.row`, `ui.tabs`,
> `ui.dots`, `ui.dialog`, `ui.sparkline`, `ui.chart`, `ui.pie`, `ui.month`, `ui.menu`, `ui.menu_bar`,
> `ui.notification_bar` and `ui.icon_grid`: each one is a slot of the kernel where the app puts fields
> and the system paints, keeps the focus and the pressed key, and **only passes the arrows to the widget
> that wants them**. The disk's faces live a single time in `/fonts` (`res/fonts/`, read-only) and not
> one copy per app. Those that use them are the apps of the disk —the reader, the editor, the
> calculator, the clock, the wipe app, the battery and the launcher—, and the review of the old project
> that brought them is in [docs/92](docs/92-ui-of-the-old-project.md).
> **A long file, in the editor, carries its scroll bar at the right side of the box** —the track says
> how much text there is and the thumb where the person is— and **it moves with a swipe** over the text:
> the gesture is registered by the app (`on_swipe`), the system does the arithmetic of the rows and the
> thumb, and the window does not outlive the page that opened it.
> **The keyboard** (`ui.keyboard`) is a band of the system and not a widget: since 0.85.0 the letters
> are **DejaVu Sans Bold** from `/fonts`, drawn at double size and brought down to four levels of ink
> —the curve of a letter and not a scale of pixels—, with `MAY` as a **caps lock** (not a one-letter
> shift) and the backspace and the enter drawn. The finger and the dial take it before the page, and
> since 0.84.0 **the app's view is what is left above the band**: `ui.caps().height` goes down with the
> keyboard open and the app receives `on_resize`, that is, no page has to subtract anything by hand.
> **Pressing a letter does not paint the band again**: only the lock and the change of alphabet do
> (0.85.0). **Since 0.91.0 the band follows the focus**: it comes out when a box that takes keys
> (`box.keyboard`) receives the finger or a `kb:show()`, and it closes when the finger falls on a button
> or on the page; `box.keyboard = false` leaves a read-only box without a keyboard. **The cursor is a
> block of the letter's width and it blinks by itself** (0.92.0): the system flips it every 600 ms and
> paints the box again, and the app does not have to carry any clock. **The keyboard is a class with a
> common parent** (0.93.0): `QwertyKeyboard` and `AzertyKeyboard` share the band, the finger, the dial
> and the face, and only change the rows; it is chosen with `cfg keyboard qwerty`, `cfg keyboard azerty`
> or `cfg keyboard serial` and the choice survives the boot.
>
> **The board knows how to sleep.** `sleep [light|deep] <ms>` on the shell and
> `power.sleep({mode, in_ms})` from Lua: the light sleep comes back and the deep one reboots the
> board, and on returning the app that was in front **opens itself again** with `app.args.restore`
> (after `on_save`, which is where it saves what it wants to remember). The wake-up is the **RTC
> timer** and the **button**, and the system says how much it has drifted: `power: woke on the timer,
> +N ms from the hour it was given`.
> `power.battery()` says `nil` where there is no indicator, which is different from zero volts. **On the
> Paper the system powers itself off until the next alarm** —clock chip, battery, and nobody using it;
> `power idle off` stops it—, and on the boards without a clock it never sleeps by itself, because a
> console that eats the keys is worse than spending. The two measurements of M6 —consumption and clock
> deviation— are still pending. And the **processor** can be taken from **80 to 240 MHz** by hand
> (`power cpu 240`, `power.cpu(mhz)`): the system does not move it by itself —there is no DFS in this
> framework— and a number that is not one of the steps is refused instead of being rounded.
>
> **And the two things this board has for a person.** The **LED** (a WS2812 on G27) is the system's,
> which says four moments with four effects —white breathing at boot, blue while the radio works
> (which breathes if Bluetooth has nobody and stays fixed when it has a linked device), turquoise
> bounce when an alarm expires and red SOS when something fails—, and an app can take it while it
> lives (`led.set(0,0,40)`) or **play effects on it**
> (`led.play{kind="breathe", color={0,0,40}, period=3000}`, with `blink`, `sos`, `bounce` and
> `steady`, a number of times or for ever, and `led.stop(800)` to leave with a fade). The effects run
> **without any new thread and without stopping anything**: the kernel paints them at the end of every
> turn and only when they change. The four
> moments of the system are the app's, which can change them with `led.system(...)`. **When the app
> leaves the light goes out**, it does not go back to any previous colour, because a light switched on
> for nobody is energy. On the shell, `led 00ff00` and `led off`. The **button** (G39) is read at every
> turn of the kernel: `button.wait(ms)` gives a promise with `{kind="press"|"long", held_ms}` and
> `on_button(kind, held)` is the hook of whoever does not want to wait. **Three taps within 1.5 s close
> the app** and the system counts them before telling the app, that is, no app can swallow them. The
> contract is **per strip**: `led.pixel(i, r, g, b)` paints **one**, and the **Matrix** is painted whole
> like that, with the usual premise: when the app leaves, they all go out.
>
> **And the Matrix's sensor**: `imu.read()` returns in **a single** reading the acceleration in g, the
> rotation in degrees per second and the chip's temperature in °C. The Lite does not have it and the call
> answers `E_UNSUPPORTED` instead of inventing zeros.
>
> **And the Paper's air**: `env.read()` returns the temperature and the humidity of the SHT30 in a single
> reading —two numbers and two CRCs that are checked before giving them—, and on the ATOMs it answers
> `E_UNSUPPORTED` because there is no chip.
>
> **What remains** is in [90 · Roadmap](docs/90-roadmap.md), and what has not been measured yet
> is marked as **pending** in the documentation and no number is given for it as if it had been
> measured.

## In one sentence

One Lua app in front, clock alarms for the background work, and all the hardware —screen, buttons,
card, network, battery— behind a table of capabilities that each board fills in as it can.

## Two boards, one code

| | Board | PC |
|---|---|---|
| Platform | ESP32 (M5 ATOM, ATOM Matrix, Paper, LilyGO T-Koala and M5 TimerCamera-F) | Linux |
| PlatformIO environment | `m5-atom-lite-idf`, `m5-atom-lite-bluedroid-idf`, `m5-atom-matrix-idf`, `m5-paper-idf`, `esp32-devkit-idf`, `ttgo-t-koala-idf`, `lilygo-t5s3-idf` and `m5-timer-camera-f-idf` | `emulator` (and `test` for the tests) |
| Its name (`sys.board`) | `m5stack-atom` / `m5stack-atom-matrix` / `m5stack-paper` / `ttgo-t-koala` / `lilygo-t5s3-epaper-pro` / `m5-timer-camera-f` | the model it receives at `--board`, which is **mandatory**, never `emulator` |
| It is real (`sys.emulator`) | `false` | `true` |
| Console | UART | stdin/stdout in raw mode |
| Files | LittleFS + NVS, and the SD card on the Paper and on the T-Koala | a directory of the disk, and `--sd` for a card |
| Clock | SoC RTC | PC clock or virtual time |

The kernel, the interpreter and the Lua dependencies are the same on both boards. Only the board
implementations change. The rule that makes it possible: **`#include <Arduino.h>` only exists in
`lib/pal_esp32/` and `src/main.cpp`** —the entry point, which only compiles under `ARDUINO`—, and in
the rest of the project there is none. It is checked with a `grep`.

## Documentation index

| Document | What is there |
|---|---|
| [00 · Vision](docs/00-vision.md) | Principles, non-goals and glossary |
| [10 · Architecture](docs/10-architecture.md) | Layers, kernel loop, boot, states of an app, map of the repository |
| [20 · Lua interpreter](docs/20-lua-interpreter.md) | Version, flags, modules, sandbox, budgets, errors |
| [30 · Lua API](docs/30-lua-api.md) | Reference of all the modules an app sees |
| [40 · Apps and manifest](docs/40-apps-and-manifest.md) | Format of an app, manifest, life cycle, extension handlers |
| [41 · Moonlight Installer](docs/41-moonlight-installer.md) | The app store: the repository listing, the search, the sheet, installing and removing from the screen |
| [45 · Porting an app from the paper project](docs/45-porting-an-app-from-the-paper.md) | The procedure to port an app from `OLD/PaperOS` with the same face: resources, icons, sizes and the traps of this system |
| [46 · The EPUB: the engine and the port](docs/46-epub-engine-and-port.md) | The PaperOS EPUB reader, feature by feature, and the plan to port it here |
| [47 · The camera and its web service](docs/47-the-camera-and-its-web-service.md) | What the camera app turns on, the key it publishes, which route answers what, what every error number means and how another lunokOS finds it |
| [50 · HAL and boards](docs/50-hal-and-boards.md) | Interfaces, table of capabilities, how a board is added |
| [60 · Time and alarms](docs/60-time-and-alarms.md) | Sources of time, queue of alarms, alarm window, sleep |
| [70 · File system](docs/70-file-system.md) | Virtual mounts, read window, quotas |
| [75 · Memory budget](docs/75-memory-budget.md) | Allocation rules and what is measured |
| [80 · Build and tests](docs/80-build-and-tests.md) | Environments, native tests, what cannot be tested without hardware |
| [85 · Emulator](docs/85-emulator.md) | How it is used and what it does not simulate |
| [86 · Building the Android APK](docs/86-android-apk.md) | What the phone build needs, how it is asked of PlatformIO and of gradle, what ends up inside the APK, how it is installed on the phone and what each failure means |
| [90 · Roadmap](docs/90-roadmap.md) | What remains, milestone by milestone, with the criterion to close it |
| [92 · The UI of the old project](docs/92-ui-of-the-old-project.md) | Review of `OLD/PaperOS`: the widgets, the e-ink rules and what is worth porting |
| [93 · Interface design](docs/93-interface-design.md) | The size and contrast rule: millimetres, minimum sizes, ink on paper, the back door of every page, and how a size is checked |
| [94 · The UI controls](docs/94-ui-controls.md) | The map of the controls: what exists, what each one is for, what it does with a finger and with the dial, the sizes and the traps |
| [95 · Measurements on the board](docs/95-board-measurements.md) | The field sheet: what has to be measured in hardware, with which command and where each number goes |
| [96 · Dungeon o'clock performance](docs/96-dungeon-o-clock-performance.md) | Where Dungeon o'clock spends its time, the view cache and the plans that were implemented, with the numbers measured and what remains open |
| [Entity silhouette worksheet](docs/SILHOUETTE_WORKSHEET.md) | The survey, redesign decisions and validation gates of the entity silhouette of Dungeon o'clock and its kernel primitive |

## Laws that are not broken

1. **One app at a time.** Never two live VMs.
2. **No C call blocks** the kernel; what waits, waits with a promise.
3. **No file is loaded whole**; it is read by window.
4. **No `String` or `std::string`** in the kernel: fixed buffers.
5. **C++11** strict, because that is what the Arduino kernel compiles for the ESP32.
6. **No board `#ifdef`.** What changes between boards is a header with the same name and a different
   content (`board/identity.h`, `board/impl.h`), and the environment's include path decides which one is
   seen.
7. The memory and time counters that have not been measured are called **pending**.
8. **The code rules over the documentation.** If a document and the code do not say the same, the
   document is wrong and it is changed in the same commit as the code. The documentation explains **how
   the project works today**; what was fixed and when is said by git, not by the documents.
9. **No hardware without its power policy.** Sleeping is the only way to save battery: each piece that
   has a switched supply, a rest mode or a reset is implemented with both halves —how it is turned on
   when needed and how it is left off when not—, and the wake-up is armed by **the most exact clock
   there is** and not the first that works (docs/50, docs/60). And if the board knows how to **switch
   itself off completely** and turn itself back on, that is what it does when it has to sleep a lot: on
   the Paper, `sleep deep` is not a sleep, it is a power-off with the clock's alarm armed. And who
   decides it **is not the app that asks but the kernel**: at every turn, if there is a pending alarm
   and nobody is using the board, it powers off until that alarm and the quartz counts it.
10. **Every change raises the version, and raises it in the same commit** (`kernel::kVersion`, docs/80):
    **Z** if it is a patch —a fix, a measured number, a document that said something false—, **Y** if it
    is something new that a person or an app can use —a Lua call, a command, a piece of hardware
    driven—, and **X** if it is a real rewrite, one of those that make an app that was working have to be
    looked at again. The CI checks it with `tools/check_version.py`: a commit that changes files and does
    not raise the number does not pass.

## Build and emulator

```
# for --gui: SDL2 (recommended) or, if it is not there, Xlib
# Debian/Ubuntu: sudo apt install libsdl2-dev
pio run -e emulator      # binary for the PC
./.pio/build/emulator/program --board m5stack-atom
# the emulator is named after the board it is: --board m5stack-atom (mandatory),
# m5stack-atom-matrix, m5stack-paper, ttgo-t-koala, lilygo-t5s3-epaper-pro or
# m5-timer-camera-f. `sys.board` answers this name and `sys.emulator` stays true
pio run -e m5-atom-lite-idf  # firmware (the owner uploads it, never an automatic session)
pio run -e m5-atom-lite-bluedroid-idf  # the same ATOM Lite with Bluedroid and A2DP: it sends sound to a speaker
pio run -e m5-atom-matrix-idf # the panel board: 25 lights on the same GPIO27
pio run -e m5-paper-idf      # the M5 Paper (v1.0 and v1.1): e-ink, 16 MB, PSRAM (docs/50)
pio run -e esp32-devkit-idf  # the minimum: an ESP32 DevKit of 4 MB, with no PSRAM and nothing on top
pio run -e ttgo-t-koala-idf  # the LilyGO T-Koala: WROVER-B, 4 MB of mapped PSRAM, LED and SD
pio run -e lilygo-t5s3-idf   # the T5 E-Paper S3 Pro: ESP32-S3, 16 MB and the ED047TC1 panel
pio run -e m5-timer-camera-f-idf  # the M5 TimerCamera-F: ESP32, 4 MB, OV3660 camera, cell and BM8563 (no glass)
pio test -e test             # native tests
```

**The eight boards are ESP-IDF and the old names do not exist** (0.190.171, and the eighth since
1.0.20): `-e m5-atom`, `-e m5-atom-idf`, `-e m5-paper`, `-e esp32-devkit`, `-e ttgo-t-koala` and
`-e lilygo-t5s3` answer `UnknownEnv`, and the files of their HALs and their sheets in `boards/` stay in
the repository (docs/80). **The ATOM Lite counts twice** (0.200.75): the same chip is compiled with two
radios —NimBLE for the keyboard, which is `m5-atom-lite-idf`, and Bluedroid with the A2DP to make a
speaker sound, which is `m5-atom-lite-bluedroid-idf` and carries the `speaker` and `tones` apps—, and the
name says which one it carries because two rows "atom lite" could not be read.

`LUNOK_GUI=sdl`, `LUNOK_GUI=x11` or `LUNOK_GUI=none` forces the window backend; with none of them, the
build chooses SDL2 if it finds it, then X11, and finally an emulator without a window.

At the emulator's prompt: `help`, `version`, `caps`, `mem`, `apps` (`cfg sort on` makes it come out
**from the most used app to the least**, with the number of each one and the ones nobody has opened at
the back, in the order of the door), `apps remove <id>` (deletes the app of that name —`reader` or
`reader-SD`, which is the card's copy—, from the disk where it is, and its settings and data stay),
`mounts`, `run <id> [path] [&]` (the ampersand at the end **leaves the app in the background**: the
prompt comes back straight away, the app's `stdin`, `stdout` and `stderr` are detached from this console
and what the app prints goes to the `log`; there is no thread and no second task, the app is still
attended in the same turn as always —and a second word that begins with a dash are the app's
**switches**, which arrive at `app.args.flags`: `run appinfo -d battery` opens the battery's sheet—),
`lua` (the prompt becomes the interpreter, with the whole API, and `exit` leaves it), `ls`,
`cat <file>`, `hexdump <file>` (the bytes in hex and in visible), `open [app] <path>`, `wifi` (`scan`,
`add`, `connect`, `forget`, `stop`), `provision [softap]`, `ntp`, `http <url>`, `repo [owner/repo] [dir]`
and `repo info <app>` (the folders of a repository directory and an app's manifest, from GitHub),
`repo install <app>` (the whole directory of an app, to the disk `cfg` says), `power [cpu [mhz]]`,
`power last` (how much the last sleep drifted), `power idle [on|off]` (whether the board can sleep by
itself until the next alarm), `led`, `button`, `sleep [light|deep] <ms>` (or `sleep at <time>` for a
specific time), `serial` (`claim` and `release`: the serial port is handed over to whoever asks for it
and while it is **the system does not write to it**), `cfg` (`auto`, `sd` or `littlefs`: where the apps'
settings go; and `cfg keyboard`, `cfg boot`, `cfg home`, `cfg tz`, `cfg leap`, `cfg week` and `cfg sort`,
the system's settings, the one of the person's time, the two of the calendar and the one of the order of
the launcher's apps), `log`, `verbose on|off`, `clear`, `reboot` and `poweroff` (cuts the board's power
if it has control of it; if not, it says so). **`exit` and `logout`** close the console session, and
what closing means depends on the console: **on a serial port** (the board) the session cannot really be
closed, so the system says so and waits for an **Enter** to open a new one; **in a virtual terminal**
(the emulator) the session really closes and the run stops. **Ctrl+D** does the same as `exit`. `cat`
and `hexdump` always need a path: a path the prompt guesses is the path that has not been asked for,
and `/rtc` —which is what used to come out when nothing was said— is looked at by saying it
(`hexdump /rtc`).

The emulator's disk is the one of its build, **`build/disk/emulator`** —the system's `data/` and **all
the apps of `apps/`**, linked and not copied since 8/11: the emulator has no board, so it receives all of
them, and the launcher shows them in the grid—, and `--flash <dir>` chooses another one; the
**lunokOS: seed emulator disk** task of VS Code copies the apps of `apps/` to `emulator/littlefs`, which
is what is used when a disk of its own is wanted (`--flash emulator/littlefs`) — and it is a **copy**,
which after editing an app is **not** refreshed by itself—. To run a script without sitting in front:
`./.pio/build/emulator/program --board m5stack-atom --script <file>`.

The tests that open the emulator's window (`--gui`) are done **in an X of their own**, never on the
user's `DISPLAY`: a virtual X (`xvfb-run -a`, for example) or an X server that the test starts and stops.
That way the mouse does not move, the focus is not stolen and no windows are covered. The emulator's
window is **SDL2** when it is there, with **X11** as a fallback; `pio test` links neither of the two and
opens no window. The details are in [80 · Build and tests](docs/80-build-and-tests.md) and
[85 · Emulator](docs/85-emulator.md).

## Licence

**GNU Affero General Public License, version 3** — the whole text is in `LICENSE`, at the root. It is
copyleft and, unlike the GPL, it also counts **network** use: whoever uses a modified version as a
service has to publish the code behind it.

**The marks of the bar's card are clipart and are not mine**: `data/res/icons/*.png` and the masters of
`tools/icons/system/` come from **Font Awesome Free 5.15.4** —the glyphs under **SIL OFL 1.1** and the
icons under **CC BY 4.0**—, which is the same family PaperOS took its marks from. The
credit is Font Awesome's (<https://fontawesome.com>) and the whole catalogue and the licence are in the
package; `tools/iconart.py` only rasterises them.

**The reader takes several ideas from KOReader** (<https://github.com/koreader/koreader>), the e-ink
reader under the AGPL-3.0, the same licence as this project: the configurable foot, the refresh
counter, the overlap of the page, the settings of each book, the footnotes as a popup and the CSS
tweaks are cited in [46 · EPUB](docs/46-epub-engine-and-port.md).
