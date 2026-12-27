# 80 · Build and tests

### The camera and mDNS components (1.1.0, docs/47)

`src/idf_component.yml` carries two new ones, both from Espressif's registry and both **pinned by this IDF's
component manager**:

| Component | Version | Why this one |
|---|---|---|
| `espressif/esp32-camera` | **2.0.8** | from 2.0.9 onwards its manifest carries `repository_info`, which the IDF 5.1.2 manager does not know ("Invalid manifest format / Unknown keys") |
| `espressif/mdns` | **1.1.0** | the same, since 1.2.0 |

Both are compiled on **all** the environments and what decides who links them is the code: `LUNOK_WEB` and
`LUNOK_MDNS` are only in `m5-timer-camera-f-idf` (`platformio.ini`) and `lib/hal_timercam` is in the
`lib_ignore` of the others, so what is not called never reaches the binary. **The camera environment is
2 010 137 B of 2 621 440** (76.7 % of the partition) with the sensor, HTTPS and mDNS inside.

Three things about this environment are not obvious and cost you a while if you discover them by testing:

- **`CONFIG_ESP_HTTPS_SERVER_ENABLE`** (not `CONFIG_ESP_TLS_SERVER`) is the symbol that makes
  `esp_https_server` have code; without it the header is there and `httpd_ssl_start` is not, and the link
  fails with `undefined reference` (docs/50);
- **`esp_https_server` has to be required from `main`** (`src/CMakeLists.txt`, under the same symbol): a PIO
  library does not declare IDF components, and the IDF does not know that `lib/hal_esp32` asks for them;
- **the HTTPS server header goes with an `-I`** in the camera env, because the list of paths PIO gives a
  library was computed before switching the symbol on.
**And this environment's watchdog is at thirty seconds** (`CONFIG_ESP_TASK_WDT_TIMEOUT_S=30`): the first boot
makes the **EC P-256** key and the certificate signature with mbedTLS inside the kernel's turn, and at 80 MHz
that goes past the stock five seconds. It was seen on the board: `task_wdt: IDLE (CPU 1) … CPU 1: pal_line`,
which is what this project already has written as "the dead board" in `console_line.cpp`. **It does not
reboot** (`CONFIG_ESP_TASK_WDT_PANIC` is not there) but it looks like it hangs, and it does not: it is doing
work. Raise the time and it happens once per board, because the certificate stays on the disk (docs/47,
docs/95).
**And this machine does not resolve `api.components.espressif.com`** (Espressif's component registry): the
first build that has to **resolve** the dependencies is done with the API URL through the public host, which
is the same service:

```sh
IDF_COMPONENT_REGISTRY_URL=https://components.espressif.com/api/ pio run -e m5-timer-camera-f-idf
```

Once `dependencies.lock` and the components in `managed_components/` are written, the following builds need
nothing (it was tried: seven seconds and no network).


## Ten environments

**The eight environments are ESP-IDF and nothing else** (0.190.171, the owner: *"now get rid of the arduino
env's, we already have them in esp_idf"*): each board had its Arduino environment and its IDF one while the
migration was being tested, and the day the six compiled green the Arduino ones left `platformio.ini`. **No
file has been deleted** —the board files in `boards/`, the `lib/hal_*` and the code the ports share stay—,
and the old names are no longer any environment: `-e m5-atom` answers `UnknownEnv`, and whoever wants the same
chip has to say `-e m5-atom-lite-idf`. What remains is therefore **ten**: the eight environments —the ATOM
Lite counts twice, because the same chip is compiled with two radios, and the eighth is
**`m5-timer-camera-f-idf`** since 1.0.20 (docs/50)—, the emulator and the tests.

**And the name says the board and the radio** (0.200.75, the owner: *"make it very clear m5-atom-lite-idf and
m5-atom-lite-bluedroid-idf"*): `m5-atom-idf` was called that while the ATOM was a single one; the day the same
chip had to be compiled with Bluedroid and A2DP, two rows "atom" and "atom lite" without saying the radio were
two lines you could not read, so the plan is `m5-atom-lite-idf` and the one with the manufacturer's stack is
`m5-atom-lite-bluedroid-idf`.

| Environment | Platform | What for |
|---|---|---|
| `lilygo-t5s3-idf` | espressif32 + **ESP-IDF** (5.1.2) | **The T5 E-Paper S3 Pro with the `sdkconfig` in our hands** (0.190.90): 64 B cache line, which is what makes the screen run at **20 MHz** instead of 10, the flash in **QIO** as the manufacturer's guide says (0.190.99), and 600 KB less flash and 30 KB less RAM than the same board with Arduino. It is the only environment in the project that is not an ESP32-D0WDQ6: the chip is an **ESP32-S3** (docs/50) |
| `esp32-devkit-idf` | espressif32 + **ESP-IDF** (5.1.2) | **The minimum board with the `sdkconfig` in our hands** (0.190.170): 4 MB, no PSRAM, the same configuration as the ATOM. 21.7 % RAM and 57.7 % flash |
| `ttgo-t-koala-idf` | espressif32 + **ESP-IDF** (5.1.2) | **The T-Koala with the `sdkconfig` in our hands** (0.190.170): WROVER-B with **PSRAM QSPI** and the flash in QIO, that is the Paper's configuration with the 4 MB table. The HAL counts the PSRAM in the heap, like the Paper's. 21.9 % RAM and 62.7 % flash |
| `m5-atom-lite-idf` | espressif32 + **ESP-IDF** (5.1.2) | **The ATOM Lite with the `sdkconfig` in our hands** (0.190.168, and the name since 0.200.75): 4 MB of flash, 327 KB of RAM and **no PSRAM**, so its configuration carries neither the heap canaries nor TLS in PSRAM, and the WiFi goes outside the IRAM. Its light is a WS2812 strip whose frame is written with the IDF's RMT (`rmt_write_items`) when the Arduino kernel is not there. **NimBLE and BLE alone**, which is what the keyboard uses. 28.3 % RAM and 86.9 % flash |
| `m5-atom-lite-bluedroid-idf` | espressif32 + **ESP-IDF** (5.1.2) | **The same chip with the manufacturer's stack and A2DP** (0.200.75, the owner: *"here we will use bluedroid instead of nimble, we will use A2DP to send tones to a bluetooth speaker"*): Bluedroid with Classic on and the A2DP source, which is the only way to sound a speaker from this chip —NimBLE has no Classic in this IDF (docs/50)—. It carries the three apps that use it —`speaker`, `tones` and `elise`— and **does not** carry NimBLE. 33.0 % RAM and 93.3 % flash, that is **174 759 B of room** to grow (docs/75) |
| `m5-atom-matrix-idf` | espressif32 + **ESP-IDF** (5.1.2) | **The Matrix with the ATOM's `sdkconfig`** (0.190.169): the same chip, the `board_matrix` identity and the `rainbow` demo on the disk. **Written whole and without `extends`**: with the parent, the IDF compilation joins the `-I` of both and `board_atom` goes first —the build said `m5stack-atom` in `sys.board` and the strip was the AIR's—, and `build_unflags` does not remove it. The HAL is the ATOM's and what changes is who says which board it is |
| `m5-paper-idf` | espressif32 + **ESP-IDF** (5.1.2) | **The M5 Paper with the `sdkconfig` in our hands** (0.190.166, the owner: *"Make a new board, the m5-paper-idf, we will migrate this board to esp_idf"*): the Paper's HAL already spoke IDF and the panel is the system's `esp32_it8951`, so what changes is the environment —`boards/m5stack-paper.json` declares both frameworks and the configuration is `sdkconfig.defaults.m5-paper-idf`, which cannot be confused with the generated `sdkconfig.m5-paper-idf`—. The WiFi goes **outside the IRAM** because this build did not fit by 624 bytes | **And since 0.190.201 this environment carries Bluetooth** —NimBLE, with the controller in BLE-only mode, which on the classic ESP32 does exist— and that was paid for with IRAM: `region iram0_0_seg overflowed by 21296 bytes` until the chip's **revision 3** was declared (the `ESP32-D0WDQ6-V3` of docs/50), which removes `CONFIG_SPIRAM_CACHE_WORKAROUND` and the half libc that went to the IRAM, and until the IDF was compiled with `-Os`. Today the image is **smaller** than before the radio: 2 006 397 B.
| `emulator` | native | The same code compiled for the PC |
| `test` | native | The native tests (Unity) |
| `android-apk` | native | **The APK of the phone** (26/12/2026): no sources and one target, `apk` (`targets = apk`), which is `tools/android/build_apk.py` running gradle on `android/`. It is the emulator's own code for Android, and the environment exists so that building it is a `pio run` like the others (docs/86) |

```ini
[platformio]
default_envs = test
boards_dir = boards        ; the Paper is not a board that the platform knows

[env:m5-atom-lite-idf]
platform = espressif32@6.5.0
board = m5stack-atom
framework = espidf
board_build.partitions = partitions.csv
board_build.filesystem = littlefs
custom_apps_in_disk = no
extra_scripts =
    pre:tools/make_disk.py
    pre:tools/check_fs_names.py
monitor_speed = 115200
monitor_rts = 0
monitor_dtr = 0
; **This board's configuration and not another one's**: `sdkconfig.defaults.<env>` is what is
; read when the generated `sdkconfig.<env>` does not exist yet (see below).
board_build.cmake_extra_args =
    -DSDKCONFIG_DEFAULTS="${PROJECT_DIR}/sdkconfig.defaults.m5-atom-lite-idf"
build_flags =
    -std=gnu++11
    -Ilib/board_atom/include
    -DLUNOK_HOME_APP=\"\"
    -Wno-error=cpp                 ; the four `-Wno-error` are the same on all eight environments (docs/50)
    -Wno-deprecated-declarations
    -Wno-error=format
    -Wno-error=volatile
lib_ignore = board_t5s3, hal_t5s3, hal_emulator, pal_host, board_matrix, board_paper,
             board_esp32, board_tkoala, hal_tkoala, hal_paper, …
; and the Arduino network ones, which are not of this build but that the platform offers anyway

[env:m5-atom-matrix-idf]
; **Written whole and not `extends = env:m5-atom-lite-idf`**: with the parent, the IDF compilation joins the `-I`
; of both and `board_atom` goes first, and `build_unflags` does not remove it (0.190.169, docs/50).
platform = espressif32@6.5.0
board = m5stack-atom
framework = espidf
custom_apps = rainbow
build_flags = -std=gnu++11 -Ilib/board_matrix/include …    ; the rest, like the ATOM

[env:esp32-devkit-idf]
platform = espressif32@6.5.0
board = esp32dev
framework = espidf
board_build.partitions = partitions.csv
board_build.cmake_extra_args =
    -DSDKCONFIG_DEFAULTS="${PROJECT_DIR}/sdkconfig.defaults.esp32-devkit-idf"
build_flags = -std=gnu++11 -Ilib/board_esp32/include …

[env:ttgo-t-koala-idf]
platform = espressif32@6.5.0
board = ttgo-t-koala          ; boards/ttgo-t-koala.json: WROVER-B, PSRAM QSPI, QIO (docs/50)
framework = espidf
board_build.cmake_extra_args =
    -DSDKCONFIG_DEFAULTS="${PROJECT_DIR}/sdkconfig.defaults.ttgo-t-koala-idf"
build_flags = -std=gnu++11 -Ilib/board_tkoala/include …

[env:lilygo-t5s3-idf]
platform = espressif32@6.5.0
board = lilygo-t5s3-epaper-pro
framework = espidf
board_build.partitions = partitions_16mb.csv   ; 4 MB of app and 11,9 MB of disk (docs/70)
board_build.filesystem = littlefs
custom_apps_in_disk = yes
build_flags = -std=gnu++11 -Ilib/board_t5s3/include -DLUNOK_CONSOLE_USB=1 …

[env:m5-paper-idf]
platform = espressif32@6.5.0
board = m5stack-paper
framework = espidf
board_build.partitions = partitions_16mb.csv
board_build.filesystem = littlefs
board_build.cmake_extra_args =
    -DSDKCONFIG_DEFAULTS="${PROJECT_DIR}/sdkconfig.defaults.m5-paper-idf"
build_flags = -std=gnu++11 -Ilib/board_paper/include -DLUNOK_HOME_APP=\"home_eink\" …
; hal_esp32 is not ignored: it is what this board shares with the ATOM (docs/50)

[env:emulator]
platform = native
build_unflags = -std=gnu++11 -std=gnu++14 -std=gnu++17
build_flags = -std=c++11 -Ilib/hal_emulator/include
; SDL2 when it is there, X11 as a fallback, or no window: this script chooses it (docs/85).
extra_scripts = pre:tools/make_disk.py, pre:tools/select_gui.py
lib_ignore = hal_atom, hal_paper, hal_esp32, hal_t5s3, pal_esp32,
             board_atom, board_matrix, board_paper, board_esp32, board_tkoala, hal_tkoala

[env:test]
platform = native
test_framework = unity
test_build_src = yes
build_unflags = -std=gnu++11 -std=gnu++14 -std=gnu++17
build_flags = -std=c++11 -Ilib/hal_emulator/include
lib_ignore = hal_atom, hal_paper, hal_esp32, hal_t5s3, pal_esp32,
             board_atom, board_matrix, board_paper, board_esp32, board_tkoala, hal_tkoala
```

The real text is in `platformio.ini`, with one comment per line; here is its shape. The Arduino network
libraries are outside the build on purpose (docs/50), and **each environment ignores the identities of the
other six boards** so that the build sees exactly one; the emulator has none of `lib/board_*` and carries
its own in `lib/hal_emulator/include/board/`.
**The emulator links nothing for the network**: the page that asks for `http` is downloaded by this machine's
`curl`, in a child process, and a `curl` that is not there does not break the build — the request answers
`E_HTTP` and says so on the console (docs/85).
`extra_scripts = pre:tools/check_fs_names.py` is in all the board environments, the six of them: the
LittleFS image tool silently drops any name in `data/` longer than 32 characters and still says SUCCESS, and
this script turns that into a failed build (docs/70).

**And the same with each app's permissions** (1.0.0): `pre:tools/check_permissions.py` is in all the
environments —the eight environments, the emulator and the suite— and refuses the app whose manifest does not
state the system tables its code uses, or that states one it does not touch. It is what turns "this app
crashes with `attempt to index a nil value`" into a build line that says which app and which table, and the
reason the `permissions` rule can be enforced without going through fifty-four apps by hand (`--write`
writes them all when needed, docs/40).

**And the build configuration the code assumes** (1.1.84): `pre:tools/check_sdkconfig.py` is in all the
environments and holds three things that are lost without a word. **The shared files are settings**: a line of
`sdkconfig.defaults` that is neither blank, nor a comment, nor `CONFIG_…` is dropped by the generator with one
warning that goes by in a configure of two hundred lines —what left one, on 14/12, was a sentence broken in two
with a line beginning with a backtick— so the build refuses it and says the file, the line and the text. **And
the API of FatFs is UTF-8**: `CONFIG_FATFS_API_ENCODING_UTF_8` is a `choice`, and a `sdkconfig.<env>` that already
exists wins over `sdkconfig.defaults`, so an environment whose file was generated before the line keeps
`ANSI_OEM` for ever and the card saves `cançó` as `canÃ§Ã³` while the app still shows it right, because
`hal::to_latin` undoes the conversion on the way back (docs/70). **And the shared files carry the choice**:
every `sdkconfig.defaults` and `sdkconfig.defaults.<env>` has to say `CONFIG_FATFS_API_ENCODING_UTF_8=y`; the
default of the IDF is `ANSI_OEM`, so a fresh environment without that line would be generated in the wrong
encoding, and a shared file that is not UTF-8 text is refused with its name instead of a traceback. The build
brings that one line of the `sdkconfig.<env>` of the environment being built to UTF-8 and says so; and on its
own, `python3 tools/check_sdkconfig.py` repairs the files of every environment of the tree, and `--check` only
says what is wrong.

Six things this configuration enforces:

1. **C++11 everywhere.** The eight board environments compile with `-std=gnu++11` —each one says so again in
   `build_flags`— and the PC with `-std=c++11`; if the PC code used C++17, the project would break silently
   when it reached the board. It compiles the same everywhere and the problem is over.
2. **Warnings are errors, but only ours.** Every `library.json` has
   `"build": {"flags": ["-Wall", "-Wextra", "-Werror"]}`. It is not put in `build_flags` because it would
   also apply to **the IDF**, which has warnings of its own —its headers (`driver/adc.h`, `uart_ll.h`) and
   epdiy's `printf`s— and it is not this project's job to fix them: that is why every board environment has
   the four `-Wno-error` (docs/50). That way the build comes out clean and our code does not pass a single
   one.
3. **`lib_ignore` and `src/board_link.cpp`.** Each environment never sees the code of the other boards: the
   `lib_ignore` and the include path (`-Ilib/board_<id>/include`) say so, and that is what makes
   `#include "board/identity.h"` and `#include "board/impl.h"` resolve to this environment's board and not
   to the others. (The emulator and the tests have no `lib/board_*`: their identity is inside
   `lib/hal_emulator/include/board/`.) But that alone is not enough: PlatformIO discovers the libraries in
   `lib/` by following the
   `#include`s, and since `board/impl.h` is not named like any library (`hal_atom`, `pal_esp32`…), with
   nobody naming them (`undefined reference to hal::platform()`) they are never compiled.
   `src/board_link.cpp` includes `board/impl.h`, which is the only file that drags in `hal_atom.h` +
   `pal_esp32.h` (or `hal_emulator.h` + `pal_host.h`), and that is why the tests also compile `src/`. Each
   board's identity is a header library (`lib/board_<id>/`) and `lib_ignore` leaves only the environment's
   one: `hal_atom` serves two boards, and two headers with that name on the path would let the order decide,
   silently (docs/50). They cannot be outside `lib/`: the dependency finder only follows library headers
   (measured on 31/10, docs/50).
4. **The entry points.** `src/main_idf.cpp` is the current one: `app_main` under `ESP_PLATFORM && !ARDUINO`,
   with the same body as the board's `setup()`/`loop()` and the IDF headers our code uses quoted there so
   that the dependency finder sees them. `src/main.cpp` only compiles under `ARDUINO` —no environment
   defines it, so it is a stub today, and it stays because PlatformIO refuses to compile an environment whose
   `src/` is left empty— and the emulator's `main()` lives in
   `lib/hal_emulator/`, closed with `#if !defined(UNIT_TEST) && !defined(PIO_UNIT_TESTING)` so that when
   `pio test` runs the tests' `main` is in charge.
5. **Who depends on whom is said by `library.json`.** PlatformIO's dependency finder follows the
   `#include`s, and that fails in two ways that have already happened: `lib/luabind` did not find `lauxlib.h`
   (the finder does not know that `lua` is a library until somebody says so) and, when it found it, the
   `lua` objects were linked **before** those that call them and the linker said they were not there. The
   solution is two lines of `lib/luabind/library.json`:

   ```json
   "dependencies": { "lua": "*", "pal": "*" },
   "build": { "flags": ["-Wall", "-Wextra", "-Werror"], "libArchive": false }
   ```

   With `libArchive` at `false`, `lua` and `luabind` enter the link as **objects** and not as `.a` files,
   and the order no longer matters. `lib/lua` carries it the same way. No `-Ilib/lua/include` is needed in
   `platformio.ini`: the declared dependency already puts it there.
6. **No board `#ifdef`.** When two environments have to do different things, it is done with a header
   **with the same name and different content** on each board (`board/identity.h`, `board/impl.h`) and the
   environment's include path. The preprocessor never decides which board the code is for, and therefore
   there is no dead branch that nobody compiles or tests.

`src/main_idf.cpp` is the real entry point of the eight environments (`app_main`, the IDF provides it) and
`src/main.cpp` only exists for the Arduino build, which is no longer there: it stays as a stub. In the
emulator and in the tests, the `main()` is in `lib/hal_emulator/`.
## How it is compiled

```
pio run -e emulator        # binary for the PC
pio run -e android-apk     # the APK of the phone (gradle on android/, docs/86)
pio test                   # native tests (and `pio test -e test`, what the CI runs)

# **The eight environments** (0.190.171; the seventh since 0.200.75 and the eighth since 1.0.20): all of them are ESP-IDF and the name says so;
# the flashing tests are done by the owner
pio run -e m5-atom-lite-idf       # the ATOM Lite firmware
pio run -e m5-atom-lite-bluedroid-idf   # the same chip with A2DP (speaker and tones)
pio run -e m5-atom-matrix-idf     # the panel board: 25 lights on the same GPIO27
pio run -e esp32-devkit-idf       # the minimum: an ESP32 DevKit, with nothing on top
pio run -e ttgo-t-koala-idf       # the LilyGO T-Koala: WROVER-B, PSRAM mapped, LED and SD
pio run -e m5-paper-idf           # the M5 Paper: 16 MB, PSRAM and the IT8951 panel
pio run -e lilygo-t5s3-idf        # the T5 E-Paper S3 Pro: ESP32-S3 and the ED047TC1 panel
pio run -e m5-timer-camera-f-idf  # the TimerCamera-F: ESP32, 4 MB, the OV3660 camera and no glass (docs/47)

# **Each board is two images**: the app and the disk
pio run -e lilygo-t5s3-idf            # `.pio/build/lilygo-t5s3-idf/firmware.bin`
pio run -e lilygo-t5s3-idf -t buildfs # the disk; `littlefs.bin`, 305 files and 49 apps (measured on 9/12)
pio run -e lilygo-t5s3-idf -t upload  # bootloader + table + app
pio run -e lilygo-t5s3-idf -t uploadfs # the disk at 0x410000
```

`-e m5-atom`, `-e m5-paper`, `-e esp32-devkit`, `-e ttgo-t-koala` and `-e lilygo-t5s3` **are not any environment
since 0.190.171**: PlatformIO answers `UnknownEnv` and what has to be said is the same name with `-idf`.

**And the speed at which it is flashed is the manufacturer's: 921600** (0.190.90). LilyGO's guide for this board
says `Upload Speed: 921600` and `USB Mode: Hardware CDC and JTAG`, and our old project also flashed it that way;
what we carried in `boards/lilygo-t5s3-epaper-pro.json` was **460800**, and that is where the first upload of
this environment got stuck —`Changing baud rate to 460800` and right after `No serial data received`, which is
`esptool`'s stub losing the port in the change—. With 921600 the stub stays, which is how the manufacturer does
it. If an upload fails anyway, its FAQ says the same as the physics of this board: **BOOT pressed, RST press
and release, and flash again** (docs/50).

**And the `sdkconfig` is touched in the defaults file, and the generated one rules** (0.190.99):
`sdkconfig.defaults` is what is read **when `sdkconfig.<env>` does not exist yet**, and `kconfgen` does not
apply a default again over a symbol that already has a value in the generated file. So adding a line there and
compiling **does nothing** if the file was already there —it happened to me with the flash in QIO: the default
was there, the build said `[SUCCESS]` and the image stayed in DIO—. The way to do it is to delete the generated
one and let it be rebuilt, because the file belongs to the build and not to the project (it is not in git):

```
rm sdkconfig.lilygo-t5s3-idf && pio run -e lilygo-t5s3-idf
```

Afterwards what counts is what the generated one says (`grep FLASHMODE sdkconfig.lilygo-t5s3-idf`), and on the
board, the `SPI Mode` line of the bootloader, which it writes itself (docs/50).

**And a symbol that is `y` by default is not switched off by deleting its line** (0.190.220, the owner: *"I
asked you to disable the ANSI of the esp_idf configuration… can you find it and take it out?"*):
`CONFIG_LOG_COLORS` —the ANSI colour of the IDF's lines and of its bootloader— has **`default "y"`** in
`components/log/Kconfig` of this IDF, so the line that keeps it off is `# CONFIG_LOG_COLORS is not set` and
**removing it turns it back on**. The eight environments have it written by hand; `pal_esp32.cpp` carries an
`#error` if the symbol ends up defined, because the Kconfig default is not what this project wants. And what
you look at to know whether an image speaks in codes is the binary and not the configuration:
`python3 -c "print(open('firmware.elf','rb').read().count(b'\x1b[0;'))"` has to say **zero**. What there is in
`firmware.elf` is `␛[A`, `␛[B`, `␛[3~` and company: they are the cursor keys that the **Bluetooth keyboard**
sends to the other device, and taking them out would be breaking the keyboard (docs/50).

**And there are no more** (the owner: *"is there any other value related to ansi?"*). The four symbols that
exist, and what each one is:

| Symbol | Where | Value here | What it is |
|---|---|---|---|
| `CONFIG_LOG_COLORS` | `components/log/Kconfig` (`default "y"`) | **`is not set`** in the eight environments | the **only** one that paints the IDF's lines and its bootloader's |
| `CONFIG_UNITY_ENABLE_COLOR` | `components/unity/Kconfig` (`default n`) | `is not set` | the colour of the Unity tests; it is not in the firmware (`UnityBegin` is not there) |
| `CONFIG_FATFS_API_ENCODING_ANSI_OEM` | `components/fatfs/Kconfig` (a choice with `UTF_8`) | **`y`** | **it is not colour**: it is the **code page** with which the FAT API reads and writes the names. Touching it changes how the files on the disk are named |
| `CONFIG_ARDUHAL_LOG_COLORS` | the Arduino frameworks | does not exist | the same symbol of Arduino, which this project no longer compiles |

And the **second one that really writes codes in the IDF** is not a symbol: it is `linenoise`
(`components/console`), which does `␛[6n`, `␛[2J` and syntax colours — and **it is not in the binary**
(`linenoise` and `esp_console` appear there zero times), because this project has its own shell and does not
link `esp_console`. The day somebody adds `esp_console` there, the codes would come back and they would not
come from any `sdkconfig`. What does **take** codes out is `wpa_supplicant` (`utils/common.c`): when an SSID
carries them, it cleans them before saying it.

**And the first time, `pkg_resources`** (0.190.90): the ESP-IDF framework builder of platform 6.5.0 imports
`pkg_resources`, which the Python 3.14 of `~/.platformio/penv` no longer carries —`setuptools` is not there—
and the compilation dies with `ModuleNotFoundError` before starting. It is solved with one line and it is not
a change to the project:

```
~/.platformio/penv/bin/python -m pip install "setuptools==70.0.0"
```

**The version is 70 and not the latest, and that is on purpose** (0.190.90): from 78 on the same
`pkg_resources` already spews `UserWarning: pkg_resources is deprecated as an API` on **every** compilation of
this environment; at 70 the warning is still a `DeprecationWarning`, which Python does not show outside
`__main__`, so the build is silent. Neither of the two things is the project's: it is the platform's builder,
and it will disappear the day the platform carries an `espidf.py` that does not ask for `pkg_resources`
(docs/80).

No automated session uploads anything to the board. Compiling yes; flashing, no.

**`pio test` without `-e` runs in the test environment** (0.179.56): `pio test` takes `default_envs` when
nobody tells it anything, and since 0.179.56 this value is **`test`** —the environment that has its own disk,
the copied apps (`custom_apps_copied`) and `LUNOK_HOME_APP` empty—. Every compilation of this project says its
environment (`pio run -e emulator`, `-e m5-paper-idf`, …); the only one that did not was the tests' one, and
that is why the default value is its own. `[env:emulator]` says `test_ignore = *`: it is not a test
environment and it cannot be, because a test compilation there does not link the PAL and, above all, **writes
the suites' binary to the same `program`** that one runs to look at the screen —on 13/11 a test binary was left
there answering `43 Tests 0 Failures`, and `pio run -e emulator` said it was up to date—. If this is ever seen
again: `rm .pio/build/emulator/program` and `pio run -e emulator`.

**An emulator without a screen, to see what a board without a panel boots** (0.179.9): the five boards without
a screen compile the system without the page, the reader, the faces or `epub`/`ttf`/`img`, and the PC is the
only way to see that boot without flashing a chip. The emulator's identity is the usual one (`LUNOK_GLASS 1`)
and the value can be given from outside:

```
PLATFORMIO_BUILD_FLAGS=-DLUNOK_GLASS=0 pio run -e emulator
./.pio/build/emulator/program --board m5stack-atom --no-gui --no-delay --no-touch
```

The binary that comes out is the PC's and **overwrites the usual one**: afterwards, `pio run -e emulator` makes
it again with a screen, or `pio test -e test` recompiles whatever is needed. What has to be seen is
`[I][UI] no glass on this board: no page, no reader and no faces` at boot, `splash` answering
`no glass on this board`, a `lua` that works and an app that starts and says there is no page (docs/50,
docs/85).

**A single test, to hunt one down red** (0.152.5): the whole suite lasts a minute, and
hunting a red case asked for a minute per question. Unity has no filter, so `main`
of `test/test_apps/test_main.cpp` replaces its `RUN_TEST` with one that looks at the
environment before running the case:

```
LUNOK_TEST=test_the_shelf_has_a_foot_of_its_own pio test -e test --filter test_apps
```

Without the variable all the cases run as always, and the summary counts the ones that
have run (a skipped case counts neither as green nor as red). The name is the
function's, as the `RUN_TEST` summary lists it.

## The CI

`.github/workflows/ci.yml` runs on every push and on every pull request:

- **law 10**: `tools/check_version.py` walks the commits of the push or of the pull request and refuses
  the one that changes files without raising `kernel::kVersion`; the two commits of 0.88.2 that slipped
  through are the reason (docs/80). **And since 0.186.0 it also looks at the folders**: the commit that touches
  `apps/<id>/` has to raise the `version` of its manifest and the one that touches `lib/<name>/` the one of its
  `library.json`, because "everything has to go up a version if it is modified" (the owner, 14/11). The commit
  `ff66590` touched six libraries without raising any, and that is what the new checker found on the
  first day; the task `lunokOS: check versions` does both checks (the commit range and the
  `libs.txt` of About) before making the commit (docs/40, docs/45);
- **the disk and the manifests, said before compiling** (1.0.12): `tools/gen_index.py` and
  `tools/check_permissions.py` are `pre:` scripts of every environment, and that is why an `apps/index.txt`
  that is not what the manifests say —or an app that uses a table and does not declare it— came out as a red
  inside the first `pio run`, mixed with the compiler and after downloading the tool. The CI runs them alone,
  at the beginning, and the task `lunokOS: check versions` does the same before a commit (docs/40, docs/80);
- the pass of **clang with `-Wunreachable-code`** over the kernel, `luabind` and our own libraries; it is
  the only one that sees the code GCC lets through, because in GCC `-Wunreachable-code` is a no-op (the two
  dead `meter::Scope` lived there, fixed at 0.89.1, docs/30). **The include directories are
  deduced from `lib/*/include`** (0.177.2) and are not a hand-written list: the one there was stayed
  behind the reader, `kernel/ui.h` started asking for `epub/page.h` and **every push failed here** with
  `fatal error: 'epub/page.h' file not found` for forty commits. **And the files are also deduced from
  `lib/*/src/*.cpp`** (0.177.3) for the same reason: the written list had stopped at ten libraries and
  `epub`, `zip` and `hal` —three that the host compiles— were looked at by nobody, which is exactly the trap
  that had already happened with the directories. What is left out is the rule of the emulator's `lib_ignore`
  —the board identities and the ESP32 halves, which are none of the host's business— and **Lua, because it is
  C**: the pass runs `clang++` and the interpreter as C++ is not the same program — **and neither is the
  seventh board's HAL, which this said before it was true** (0.200.53): `lib/hal_t5s3` arrived with its own HAL
  (0.190.29), which opens `esp32/i2c.h`, `driver/gpio.h` and `Arduino.h`, and **it was not in either of the
  two lists**; this page said since 0.190.61 that it was, but the workflow file did not have a single line of
  it (`git log -S hal_t5s3 -- .github/workflows/ci.yml` returns nothing), so the pass was **red on every push
  since the seventh environment**: seven `fatal error: file not found` that said nothing about the code. Now it
  is there, in both places, and what a board half needs is the ESP-IDF compiler, which is a `pio run`;
- the **856 native tests** (`pio test -e test`), and **none of them red** (0.179.16: counted on 11/11 in
  3 min 17 s, on 16/11 in 6 min 9 s, on 17/11 in 6 min 25 s, on 18/11 in 5 min 49 s, on 19/11 in 6 min 35 s and
  on 20/11 in 6 min 36 s; **on 3/12 in 8 min 35 s, the 849 and none red**, and **on 5/12 in 8 min 27 s, the 856
  and none red** —the seven extra are the icon grid with the split title (`test_ui`), the RAM map of `stats` and
  `sys.heap()` (`test_luabind`), and **the silent-reboot notice**, which has to be a box in the middle and not a
  wash of the page the person had in front of them (`test_shell`, 5/12)—): the twelve of 0.169.0 were four code
  errors and eight cases that had aged, and the crash of `test_book` hid forty-nine cases of `test_apps` that had
  never run (docs/75, docs/90, `kernel/version.h`). **On 9/12 there are 870 and six of them were red**, and no
  wonder this line does not say "none red" if they are not: `about` concatenated `sys.name` as if it were a
  string but since 1.1.0 it is a function (`sys.name()`), and its case **hung** instead of failing —the error
  page waits for its `Dismiss` with no time limit and the suite never reached the end—; the other five were
  three of the camera and the web service in the test environment, one of the turn of a long loop and one of the
  lock (docs/30, docs/40, docs/47). **The six were code that said one thing and did another, and the same 9/12,
  after fixing them, the suite does 870 and none red in 8 min 25 s**:
  - `sys.name()` in `about` and in `luaperf`, which read it as a value (two apps, and each one's version
    raised);
  - **the emulator asks the board every time**: `camera.cpp`, `web.cpp` and `mdns.cpp` stored the HAL's first
    answer in a `static` and, since the suite changes model between two cases, the TimerCamera was left
    without a `camera` table because a previous case had asked for it while being the ATOM;
  - **the board's model, and not a fixed line, says whether there is a key**: `caps` said `input` on all the
    emulator environments and the TimerCamera and the T-Koala have no key that the HAL reads, and `input()`
    returned a `FakeInput` where the board returns `nullptr`;
  - **the three ESCs of an app that does not read the console**: the ones that close an app that has stopped
    listening were lost the day a line that nobody reads became the shell's (1.1.20), and the app that needs
    them most is exactly the one that does not ask for any line (a loop of five million steps);
  - **the lock and the home page**: the order of the `home` that the boot leaves in the queue was carried out
    **after** the lock had taken the screen, so the launcher went over it; `start_the_home_page` starts nothing
    with the lock on.
  Three cases of the suite also said things the code does not do —the `run` sentence when the app does not name
  the board, a space in front of `port`, and a cell that that run had not placed— and they have been adjusted to
  the rule of docs/40 and docs/85 (docs/30, docs/47).
  The four of 0.171.0 are the two new
  doors (`test_luabind`) and the draft page with a card and without (`test_apps`), the one of 0.171.1 is the
  volume that fills up, empties and is still a volume (`test_disk`), the one of 0.173.0 is the face of the
  clock's keys (`test_font`), the two of 0.173.1 are the card that takes the focus traversal and the focus that
  comes back —where two system errors were found— and the folder made with the parents it needs (`test_apps`),
  and the one of 0.173.2 is the card that leaves and leaves the page as it was, counted pixel by pixel, with the
  rounded corner and with what the app drew by hand (`test_apps`, and the composition rule in `test_ui`), and
  the two of 0.173.3 are that same card over a page that **has `on_draw`**: the hole that is left is the app's
  —with no paper wash at all and with a single ink region instead of two— and the view's drawing paints it
  again clipped to that frame (`test_ui` and `test_apps`), and the one of 0.174.0 is **`net.ntp` answering an
  app** and not only the console (`test_luabind`, which fails without the fix), with the case of the time zone
  page walking the dial through its three widgets and pressing them —the second is the daylight saving box
  (0.179.50), which moves the band and the number that is stored— (`test_apps`), and the two of 0.174.1 are
  **the door of `/fonts`** with the two disks and the copy mark of the card (`test_apps`) and **the viewer
  opening the four formats** that the kernel reads, with a finger on a row and the return through the button
  (`test_apps`), and the one of 0.174.2 is **a list's foot being the system's pager** —the ball of the page
  being read is a disk, the others a ring and the foot falls below the last row— (`test_ui`, which is red with
  the code of 0.174.1), and the one of 0.177.3 is **what it costs to move a grid's ring**: two cells and not
  the page, counted in ink regions and in frame pixels, with two witness pixels in the cells the ring does not
  cross (`test_ui`), and the one of 0.177.4 is **what one dial step costs on the desktop**: 277 968 pixels in
  nine painted before and 184 500 in four after, with the count of the console's `paint` lines and the refusal
  of the two-row band (`test_apps`, which is red with the first version's joining), and the two of 0.178.0 are
  **the turned box** —the 0 becomes 15, the 5 becomes 10, what the control owes is respected and twice is
  once— (`test_ui`) and **a cell's icon turning with the cell**, counted in page pixels: ink when the dial is
  there and paper when it leaves, and red if the child does not feel which face it draws on (`test_apps`), and
  the three of 0.179.11 are **the cursor of a grid of kernel cells that costs the cell and not the page**
  —10 200 pixels against the 90 000 of a whole wash, and red with the defect put back—, **the field an app has
  never written and reads with the default value** instead of `nil` and **a box that joins and swallows the
  pieces it covers** (a single region of `10,10,10,21` instead of three; `test_apps` and `test_ui`), and the two
  of 0.179.15 and 0.179.16 are **a screen plane that is painted as it is** —the file's bytes are the page's
  pixels, a plane of another size is refused and `.e4` wins over the `.bmp` of the same moment; `test_apps`— and
  **`panel` answering where a partial painting starts**, with the change and its refusal (`test_shell`), and the
  one of 0.179.16 that closes the count is **the game of the tiles run for real**: the app from the repository
  copied to the suite's disk, the board of sixteen cells read from the console, a finger that shakes and moves
  nothing, a slide that moves the board and makes the sum grow, and the game that comes back when the app closes
  and opens —**the New key does not touch it**, because the finger this suite knows how to make does not reach
  the app's `tap` gesture— (`test_apps`). **Measured on 11/11: 591 green cases in 3 min 17 s** (106 of `test_ui`
  and 211 of `test_apps`). **Measured on 16/11: 710 in 6 min 9 s, on 17/11 there are 731 in 6 min 25 s and on
  18/11 there are 732 in 5 min 49 s**, with the cases that came out of the review of the twenty-seven commits
  —the two tests that had aged, which write to the suite's disk and left it dirty for the next one (docs/45)—
  and the ones of the `Battery`: the system graph in `test_ui` and two app ones in `test_apps`, one sample taken
  by the page and another by an **alarm window**, with the app closed (0.189.144 and 0.189.145); and the three
  of 0.189.172 are **the dot of a day that has something on the calendar**, in ink and in paper when the cell is
  the chosen one (`test_ui`), **the same promise found in the queue** —the period and the payload in one that
  repeats, the instant to the second in a one-shot— (`test_alarms`) and **the answer of two ends of `alarm.at`**
  with the recipe of deleting and asking again (`test_luabind`); and the two of 18/11 are **the alarm window that
  moves the front page aside and brings it back with its `state`** (`test_apps`, green only since 0.189.175:
  before, the window was refused with a page on the screen) and **the return of a deep sleep, which does not
  erase the pages' `state`** (`test_apps`, green only since 0.189.176), and **the three
  boots** —new, reboot and sleep— that the kernel says before drawing anything (`test_apps`, 0.189.180) and
  **a single cursor per view** —two boxes, the focus on one and the block only on the focused one—
  (`test_apps`, 0.189.181), and the one of 19/11 is **an alarm closer than the download and a boot**: the board
  does not sleep and the monotonic clock does not jump (`test_apps`), and **a console that does not see its line
  says yes at once**, which is the default value of the new port (`test_pal`, 0.190.21), and the one of
  **0.200.53** is **every script of every app in the repository, compiled**: the suite only starts the apps that
  a case knows how to drive (the `files`, the `tetris`, the `holder`…), and the rest —the weather, Jellyfin,
  Moonlight, GPS, LoRa, painting— were not parsed anywhere before reaching the board, so a missing `end` in one
  of them was a red seen on the screen and not here. The case asks the question the kernel asks before starting
  one, **compiling the span and not executing a single line of it** (`luabind::compiles`, the door 0.200.53 adds
  for those with no app to start), and checks that the checker knows how to say no with a span that has a hole
  (`test_apps`);
- **the silent reboot of a radio, in the emulator** (0.200.70): the board that runs out of memory for a radio
  starts again without touching the screen, tries the same radio once more and brings the page and its `state`
  back, and no unit test can see this because the whole path is a real reboot. The pass does **three runs** —the
  Paper with `--wifi-nomem` (the notice, the page that comes back and the state read from the disk), the ATOM
  with `--bt-nomem` (the same without a screen) and the Paper with `--nomem-always` (it cannot get up and there
  is **no second reboot**)— and refuses if any of the sentences is missing or if a run has rebooted more than
  once (docs/75, docs/85);
- the **nine environments**: `emulator` (with SDL2, so that the window is compiled too) and the **seven
  boards** —`m5-atom-lite-idf`, `m5-atom-lite-bluedroid-idf`, `m5-atom-matrix-idf`, `m5-paper-idf`,
  `esp32-devkit-idf`, `ttgo-t-koala-idf` and `lilygo-t5s3-idf`— plus the tests, which are the default
  environment. **The environment names are the boards'**, with dashes and not with spaces, and it is the whole
  name that goes to `-e`: `pio run -e m5-paper-idf`. **The seven board ones are compiled by the CI** (0.177.3,
  and since 0.190.171 with the IDF names): `ttgo-t-koala` was not there, and a board outside the job is a board
  that can stop compiling with no red anywhere — the last one arrived on 19/11 and it is the first **that is not
  an ESP32-D0WDQ6**: the ESP32-S3 has its own PSRAM, SPI and wake-up headers, and a change that compiles on the
  other five may not compile there (docs/50). **And the seventh is the Bluedroid one** (0.200.75), which is the
  only one that compiles the whole A2DP: `bluetooth.cpp` has a NimBLE branch that the other environments do not
  see and `a2dp.cpp` has its own, so a stack without its pass in the CI is an environment that can stop
  compiling silently (docs/50, docs/75).

The CI **does not flash any board or take any field measurement**: that is still a person's job (docs/95).
## What has to go on the board (31/10)

**Two different things** go into the Paper's flash, and one order does not do the other:

| What | Order | Where it goes |
|---|---|---|
| The firmware | `pio run -e m5-paper-idf -t upload` | the `app0` partition, 4 MB (`partitions_16mb.csv`) |
| The disk: the system's `res/` | `pio run -e m5-paper-idf -t uploadfs` | the `littlefs` partition, 11.9 MB, with the contents of `build/disk/m5-paper-idf` (**the system alone**: `res/`, `http/` and `data/`, **16 files and 130 217 B** measured on 8/11) |

**`uploadfs` rewrites the whole partition, and whatever is not in the image is lost there.** The disk it
writes comes from `build/disk/<env>`, and that image's `data/` is the system's (the repository's empty disk)
and not what the board has there: the battery log, the clock's marks, the agenda's events and the weather
samples **disappeared with every `uploadfs`** (found by the owner on 18/11: *"why do the Battery and
TimeClock history data get lost when uploading a new firmware?"*). Since 0.190.8 **`/data` follows the
preferred disk** —`cfg auto|sd|littlefs`, the *Preferred disk* row of the Disk tab— and with `auto`, which is
the default, `/data` is on the card when there is one in the slot: then no flash touches it, because
`uploadfs` is the flash and the card is another drive. `mounts` says the drive of the `/data` row and `cfg`
without arguments says it in words; **`cfg littlefs` puts it back on the flash** and from then on every
`uploadfs` takes whatever is there. The NVS (the alarms and `cfg`'s keys) is a separate partition and neither
order touches it.

- **A board's image carries no apps** (0.118.3, the owner: *"no board may contain apps in the littlefs when
  flashing"*): each environment's disk is assembled by `tools/make_disk.py` at **`build/disk/<env>`** with the
  system's `data/` and nothing else. **Two exceptions, and since 0.190.80**: the Paper, which since 0.179.16
  says `custom_apps_in_disk = yes`, and the **T5S3**, which too —its image is the same as the Paper's and by
  the same rule, because its screen already draws and a board with a page and a card wants the launcher and
  the apps—, so the two **carry all the ones that name the `esp32` family** —**18 apps, 80 files and
  847 997 B** measured on 16/11, with `battery` already inside— instead of the written list of ten. A build
  that wants to carry them asks for them in its `platformio.ini` —`custom_apps = id1,id2` for an exact list,
  or `custom_apps_in_disk = yes` for the ones that name the board by id or the `esp32` family, which is the
  rule with which the kernel refuses an app at `run`— and then each app on the disk is **a link** to its
  folder in `apps/` (the `test` environment copies them, because its tests write to the disk). The detail is
  in docs/70, "How to add apps to the disk image".
- **The emulator does carry them all** (8/11, the owner: *"add all the apps to the emulator"*): the `emulator`
  environment says `custom_apps_in_disk = yes` and, since the emulator has no board, `make_disk`'s filter lets
  them all through —**19 apps, 84 files, 880 939 B** measured on 16/11— and puts them **linked**, so the
  emulator reads what is in `apps/` and not a copy. Until 8/11 it carried one, the launcher, and `apps` in a
  freshly made emulator said `no apps`; now it says nineteen names and the launcher's grid has nineteen cells.
  Trying an installed app is still what the board does when the disk that is read is a board's
  (`--flash build/disk/m5-paper-idf`, and then `repo install <app>` or `--sd`, docs/70, docs/85).
- **And the card is not filled with apps** (11/11, the owner: *"take the apps off the SD for now"*): between 10/11 and
  11/11 the same `make_disk` had a second job when the environment said `custom_card_apps = emulator/sd` —one
  link per app inside `emulator/sd/apps`—, and **it has been taken out**: a card is somebody's and what is
  there is what is there, like a board's. The emulator carries the apps on the flash disk
  (`custom_apps_in_disk = yes`), and that is what makes `apps` list **eleven names and not twenty-two** and
  the launcher have ten cells and not twenty-one on two pages (docs/70, docs/85). The emulator build copies only
  the Card Kingdom deck folders to `emulator/sd/decks/` (without their `source/` and `prompt/`), because
  the decks live on the card and not in littlefs; the `custom_apps_copied` option of the `test` environment has
  nothing to do with this and stays.
- **If a build asks for too many, it says so and does not lose files silently.** `make_disk` assembles the
  image with `mklittlefs` —the same partition from the table, page `0x100` and block `0x1000`— and, if the
  tool leaves files out, **refuses the `-t buildfs`/`-t uploadfs` order** instead of writing a short image
  that PlatformIO would take as good (the guard is `check_it_fits`, in `tools/make_disk.py`). On every build
  the line says it and the number is the measurement: `the tool takes every one of the N files in P B of
  partition, so it fits`, or **`this disk does not fit`** with how many are left out and which names.
  **What there is today, measured on 11/11**: `apps/` are **51 files and 398 951 B**, and the system's
  `data/` **29 files and 1 892 888 B** (what the repository carries; `data/data/` is an app's state and is
  not in git; the nine extra files compared with 10/11 are the eight OFL faces and their licence, 217 083 B,
  docs/30). **The disk is not the sum** and its size is given by `make_disk` on every build: on 11/11 it
  wrote *`build/disk/emulator is 2296267 B in 82 files, 11 apps, linked to apps/`* and
  *`build/disk/m5-paper is 2294790 B in 80 files, 11 apps, linked to apps/`*, and both images fit (the
  Paper's, in the 12 451 840 B partition). **On the five 4 MB boards it does not fit**: with no app at all,
  `build/disk/m5-atom` is **1 892 888 B in 29 files** and the `partitions.csv` partition is **1 441 792 B**,
  so `-t buildfs` stops there as long as the three splash bitmaps (`data/res/splash`, 1 558 434 B for the
  three and 1 595 456 B for the folder) are in `data/` (docs/70). The figure that was here —*148 files and
  418 720 B for "all of `apps/`"*, and the image leaving two files out— **is not from this tree**
  (`git ls-tree -r apps` gives 37 on 9/11) and has been withdrawn: what remains of that measurement is the
  guard, which is true, and not the numbers. The reason no board carries them is not the size but the owner's
  decision and the fact that an image with apps goes stale (docs/70).

- **A board flashed with the system image has no app**: `apps` comes out empty, `run reader` says it does not
  find it, and that is not a system error. The apps arrive with `repo install <id>` or with a card (docs/40).
  The system's `data/` does have to be uploaded when it changes: `res/`, the bar's fonts and the splash's
  weave travel here.
- **Nothing has to be put on the SD card**: the slot is a card and that is it. If there is one, `/sd` appears
  and `cfg auto` stores the settings there; no file is mandatory.
- **`emulator/littlefs` is never uploaded**: it is the private copy of an emulator that asks for `--flash
  emulator/littlefs`; the emulator's disk, by default, is `build/disk/emulator` (docs/85).
- A file name in `data/` or in `apps/` cannot be longer than 32 characters: `tools/check_fs_names.py` turns
  it into a failed build instead of letting the image lose it silently (docs/70).
- **An app states the permissions it uses** (1.0.0): `tools/check_permissions.py` reads each app's code
  —without comments or strings— and refuses the manifest that does not state them. Without this check, an app
  that asks for `ui` and not `sys` is not seen until the page crashes with a `nil`, and one that asks for an
  extra one pays memory for nothing (docs/40).
- To know that everything is there, after flashing: `version` (the version and the board), `caps` (**16 of
  19** on the Paper with a card and a battery, or **17** if the terminal answers ANSI), `mem` (the three
  numbers of the extra memory), `mounts` (up to
  nine rows, with `/rtc` and `/fram`) and `apps` (the disk's apps). And a table of 60 000 integers from
  `lua`, which is the missing half of measurement E-4 of `docs/95`.

## The version: X.Y.Z, and it goes up on every change (31/10)

The version is **`kernel::kVersion`** (`lib/kernel/include/kernel/version.h`) and it appears in the banner of
every boot, in `version` and in `app.version`. The rule is the project owner's, and it is not optional:

| Digit | When it goes up | Examples |
|---|---|---|
| **Z** (patch) | a fix, a number that has been measured, a document that said something false | a margin that was a minute short, the drift that counted the boot, `docs/70` which said `/fram` was not there |
| **Y** (minor) | something **new** that a person or an app can use | a Lua call, a prompt command (`poweroff`), a piece of hardware driven (the FRAM, the PSRAM), `run <id> [path | -switch ...]` |
| **X** (major) | a **real rewrite**, one of those that make an app that worked have to be looked at again | changing the app model or the Lua contract in a way that breaks |

- **Each change raises one of the three, and the number goes up in the same commit as the change.** A turn
  that touches code and does not touch `kVersion` is half a turn.
- If a turn does several things, the **biggest** one rules: two new calls and a patch are a **Y**.
- **`version.h` is the number and not a history** (the owner: *"version.h is not a place to leave a history of
  changes. Take it all out"*): the file has the guard, the namespace's name and `kVersion`, and that is it.
  **What changed is said by the commit that changed it** —the message and the diff— and by the documents
  that describe it; a list of changes inside a header is a second place that has to be maintained and that
  nobody reads
  when looking for why something is the way it is.
- **`app.version` is not this one**: it is each app's and the person who writes it raises it (docs/40).
- **The `0.200` series fell short, and 1.0.0 fixes it** (the owner: *"how can the kernel still be at version
  200 if we have completely changed the way apps are loaded?"*). Each app's permissions **break the manifest
  contract**: an app that does not say which tables it wants is left without any table, so an app that worked
  **has to be looked at again**. That is the **X** of the table above and not a patch of the series, and that
  is why the version goes from `0.200.80` to **`1.0.0`**. From here on, a new table or a new command is a
  **Y**, and a measurement or a sentence that said something false is a **Z**: the number that goes up is said
  by the kind of change and not by how many lines the diff has.

## What a test is here

Five levels, and each thing goes to its own:

| Level | Where | What it checks |
|---|---|---|
| **Unit** | `test/test_json/` | Path resolution, mounts, listing of `/`, JSON parser |
| **Unit** | `test/test_alarms/` | The alarm queue: order, repeats, missed ones and the copy in the NVS |
| **Unit** | `test/test_qr/` | The symbol read back as a scanner would read it: BCH, unmask and Reed-Solomon |
| **Unit** | `test/test_led/` | The effects engine: the five effects as a function of time, the two layers, the system's interruption (save, paint, restore and notify `on_light`) and the board's brightness ceiling |
| **Unit** | `test/test_orientation/` | The turn: the Paper's four corners, the quarter turn and that chaining a turn on the same object does not read its own output |
| **Unit** | `test/test_line_editor/` | The cursor of a line: a letter in the middle, the backspace that takes it away, home/end, and **the history**: eight commands, the one being typed that comes back when going past the newest, and neither empty lines nor the immediate repetition get in |
| **Unit** | `test/test_ui/` | The widget layer against the emulator's screen: the view and the canvas, the damage with its quality, the rectangle that starts at an odd pixel, the list of eight that fills up, the composition **children first**, the widgets **without a view** (they paint on the first canvas that contains them, clipped to their frame), the redraw clipped to the box the widget owes, the hole a child that moves leaves, the clean-up before releasing with **a single rectangle per subtree**, the **frame and generation** that make a dead object answer `E_INVAL`, the **ink model** (the trail of a `du`, the clean-up of a `gc16`, the time of each quality, the flashing of `a2` in three moments and the bus price that squares with the 1 985 ms of the board on 1/11) and **the window** (the warm colour of the sixteen levels and the step to pixel with scale), and **which board has a screen**: the model says the Paper has one and the ATOMs do not, and an option does not give a screen to a board that has none, and **the way back from the window's pixel to the page's pixel** (the centre of the scale block and the border for a pointer outside), and **the strip of keys** (the column is up/centre/down, its geometry —96 wide, buttons of 80 × 54 centred— and that a click on the void presses no key), and **the widgets**: the UILabel clip, and the UIButton frame with the pressed border, the fill clipped to the button and the fill that is drawn again when the frame changes, and **UICheckbox** (the box with the tick of its own colour, the pressed hole and the focus ring outside the box) |
| **Unit** | `test/test_touch/` | The Paper's panel in the emulator: **what a reading costs** (400 µs with no finger since 0.174.4, 1 830 with one and 2 550 with two, and the 186-byte probe of the boot), **one frame per sweep** —the second reading of the same window says there is nobody—, this unit's configuration (two fingers, sizes 28 and 30, the point outside the frame refused), the finger that goes away, the **chip slower than the turn** (40 ms against 20: half of the readings say nobody), and a finger that ends in a `long` gesture with the view's coordinates (100,200 on the screen are 100,152 on the view) |
| **Unit** | `test/test_battery/` | The battery: the **curve in both directions** (4 200 mV full, 3 300 empty, every row comes back as it went in, and the voltage only goes up with charging), the **machine's battery** read from some kernel files (63 %, charging or not, and a `150` that is not a battery), the **borrowed cell** (100 % is 4 200 mV, 63 % is 3 847, and a machine with no battery leaves the cell at the **nominal charge, 3 700 mV**, because a Paper always has one), and that **asking the gauge pays the ADC** (400 µs) and does not pay it with the times off |
| **Unit** | `test/test_font/` | The portable font: a text file that becomes a face (the size, the hole, the codes in order and each `#` where it belongs), **the width of a line** with the scale and without a hole at the end, the glyphs **as pixel spans** clipped to the label's box, and every way a file stops being a face with its reason. And **the BDF**: the hexadecimal rows onto the same block of sixteen by sixteen (with two bytes per row when the glyph goes past eight columns), the `COMMENT` and the properties that say nothing, `ENCODING -1 <n>`, its ways of saying no, and that the **sniffer** (`font::load_any`) picks the reader by what the file says and skips the comments in front. And **the PCF**, with the real file `bdftopcf` wrote from the app's BDF: **the same block comes out, byte for byte**, and a truncated directory, a table outside the file, the bits reversed, a two-byte encoding or a code that points beyond the glyphs are refused. And **the clock's face marks** (0.173.0): the face the app embeds —six glyphs, 1 792 units of body—, the width of the five codes it writes at the level it draws, the ink of each figure measured with `ttf::render`, and that a code six and a line break are still a hole |
| **Unit** | `test/test_inflate/` | The deflate read back: a stream compressed by the real zlib —dynamic block and fixed block— comes back as it was, the **two checksums** of the containers (the zlib's Adler-32 and the zip's CRC-32) with the values everybody quotes, and what **is not a stream** is refused with its reason: a truncated stream, a fourth block type that does not exist, a length that does not match its complement, an output that does not fit, a preset dictionary, and a null pointer, which is not the same case as an empty buffer |
| **Unit** | `test/test_ttf/` | A TrueType's outlines: what the font says about itself (64 units of body, seven glyphs, the ascender), the code that finds its glyph through the `cmap` and the one that is not there, the **glyph step** in pixels and at any size, and the drawing: **the `A` at eight pixels comes out with the eight rows of the `font-bdf`**, column by column, and at sixteen it is double with the ink box it is due. A file that is not a font, an `OTTO` (CFF), a truncated directory, a table outside the file and a glyph that does not fit the block are refused |
| **Unit** | `test/test_crypto/` | **The arithmetic of a secret against its own standard** (0.190.258): SHA-256 with FIPS 180-4 appendix B —`abc`, the empty message and two exact blocks— and **the million `a`s given byte by byte** (B.3), which is the only thing that tests half of the stream; HMAC-SHA256 with cases 1, 2 and 6 of RFC 4231 —the 6 is the 131-byte key, which is the branch that encrypts the key first—; PBKDF2 with the four prices of RFC 7914 and **the sixty-four bytes of a house**, which walk the second block of the same `i`; ChaCha20 with the keystream of RFC 8439 §2.3.2 and the sunscreen sentence of §2.4.2 (the one that catches ChaCha20's little end against SHA-256's big end); and **the two properties the vault rests on**: a block comes back with its key, a changed byte is refused, a wrong key too, and two seals of the same text are two blocks because the nonce is new |
| **Unit** | `test/test_disk/` | The emulator's disk, device by device: the **table** of `emu/disk.h` (blocks of 4 KB and 819 µs of flash, 45 ms of erase, 512 B and 410 µs of card, **90 µs per byte** of FRAM), that a flash block pays its cable and not an error, that a **write pays the sector** littlefs has to erase, that eight bytes of FRAM cost the I2C bus, and that with the times off the same write block asks the clock for nothing |
| **Unit** | `test/test_bar/` | The bar: that it keeps the top 48 rows, that it paints when something of its own changes, that it does **not** paint when nothing changes and that the turn takes it away with the view |
| **Contract** | `test/test_luabind/` | Every function of `30 · API`: that it exists, that it returns what it says, and **what it does when the capability is not there**. And what the interpreter **costs**: with an environment that says the price of one instruction, a loop of two thousand sums pays double at four thousand, and an environment that says zero —a board— pays none (docs/85) |
| **Shell** | `test/test_shell/` | The prompt's commands answer and do not crash, `cat` and `hexdump` included, **and what it costs is counted**: a call through the VFS is a row of its counter with its time, `stats` shows it and `stats reset` puts it back to zero, and a log line always carries its level letter and its tag |
| **App** | `test/test_apps/` | Whole Lua apps: the manifest, the interpreter, the promises, the console and the exit code together, **and the counter of a call that returns a promise, which has to carry the waiting time and not the call's**. The console is written to a file (`dup2` over `STDOUT_FILENO`) and what the app has written is checked letter by letter. Also **a person's path through the widgets**: the dial changes the focus, the centre activates the button and the touch does the same with the view's coordinates, with a generic `ui.control` that is also focusable. And **the clock's face with the face of its buttons** (0.173.0): the face is on the test's disk, the line that says the keys say words does **not** come out in the log, and the screen has ink inside each of the three keys — counted over `level_at`. And **a page's faces** (0.177.1): the `fonts` app opens **four** samples in a row, goes back to the shelf between one and the other, and the fourth cannot say "there is no room for another face" because each sample's face is given with its page |
| **Hardware** | `test/device/` | A list of checks that can only be done with the board in hand (not there yet) |

Rules:

- **One test per change.** Short, and that measures the **consequence**, not that the function exists.
- **Tests have to fail, not crash.** If a test crashes instead of failing, the test is
  badly written.
- **Broken on purpose.** Every new test has to be seen red at least once, breaking the code
  it watches. A test that has not been seen failing cannot be known to look at anything.
- A new test for a Lua call has to include the **missing capability case**: it is the path that
  will break most often.
- **What a test stores, a test gives back.** Two things in this emulator are not the process's but the
  launching person's terminal, and both have been seen left broken (4/11):
  - **The console.** `pump_captured`, `feed_captured` and `capture_begin` put `stdout` into a file with
    `dup2` to read what an app says. A `TEST_ASSERT` that fails comes out through a Unity `longjmp` and
    **never goes through the line that puts it back**: the failure and all the tests after it were written
    to the file, and `pio test` was left waiting for a summary that never came (and it killed it with
    SIGHUP). The console is put back in `tearDown`, which Unity calls whatever happens, and **whatever was
    captured is said again** when the test has failed, which is the only time anybody wants to read it.
  - **The terminal.** `pal::init()` puts it in raw mode (no echo and no line) and `pal::shutdown()` puts it
    back, but a suite never says anything about it: it ended with the terminal of whoever had launched the
    tests without echo until a `reset`. The emulator's PAL installs `atexit` when switching to raw mode, so
    the terminal is put back even if the process ends in an `exit` from a failure. Checked with a pty
    (`script -q -c 'stty -g; …;
    stty -g'`): without the hook the `stty` after it is another one, and with the hook it is the same.
- **The suite's disk is one, and it is all runs'** (0.189.141): `test_apps` shares one emulator disk between
  cases **and between executions**, and what an app stores in the key memory (`cfg freq`, `cfg dst`, `cfg tz`)
  or in its `/data` stays there. A case that dies before giving back what it wrote
  —`TEST_ASSERT_TRUE(cfg::freq_allowed(240))` when the run before had left 240 forbidden— **makes the next
  run red, and the next, and all of them**: the red is not from order but inherited, and it is seen when the
  case passes alone and fails in series. Each case puts what it needs at the beginning (deletes
  `/data/life/settings.txt`, writes the speed mask and the daylight saving time) and gives it back at the
  end; `LUNOK_TEST=<case>` and `LUNOK_FROM=<case>` are for finding it, not for declaring it passing.
- **No wait is forever.** A test loop that waits for an app ends with a turn budget
  (`kTurnBudget`) and says it has not finished; what cannot happen is that the whole suite stops in a loop
  that never ends and nobody knows why.
- **No test pays the hardware's time.** `Options::delays` is born **false**, so a suite
  does not wait the 1 ms of a disk reading, nor the 86.8 µs of a port byte, nor the bus and the ink
  of a paint, nor the three touch transactions; the one that measures time sets it to true and says so
  (`test_ui`, `test_touch`). In the binary it is the other way round: the times are always paid, and
  `--no-delay` is the same switch for a script (docs/85).
- **And a time measurement has margin for the scheduler.** `test_disk` measures what writing to the flash
  and to the NVS costs with `delay_us`, which is a real `sleep_for`: a hundred and twenty-eight sleeps on a
  loaded runner stretch by the millisecond the operating system gives to whoever is not there, and a ceiling
  of 200 000 µs over a nominal 134 600 asked for half a millisecond on average per sleep (the CI of 13/11
  came out red exactly like that). The margin is put on the side of the failure the case distinguishes —a
  sector against one per key is 5.7 s— and not on the side of the fine number (0.179.58).
- **And the ink that is paid is the clock of whoever presses.** `test_apps` pays the ink —an app's first page
  is a 450 ms `gc16` of the model— and the turn of the app that reads the gesture queue waits behind this
  painting: a case that presses and looks forty milliseconds later reads a capture that was closed before
  the app said anything, and it passes when it runs alone —the previous execution's painting has already
  finished— and fails in the suite. The recipe is `press_finger`'s: `pump_turns(1200)` before putting the
  finger and enough turns afterwards for the movement and its painting to fit (0.179.53, the 2048 case).
- **And a test owns what it reads, also an app's storage.** `test_apps`'s disk is the suite's and
  the apps leave there whatever they leave: `2048` stores the game at `/data/2048/game.txt`, and the
  `run 2048 seed=7` that came after a `run 2048 keys` **loaded** the previous execution's game, made with
  Lua's dice, and the seed did not get in: half of the time the two tiles were a four and a game with the
  tiles at the left wall swallowed the swipe without saying anything. The case deletes the file, makes the
  game with the seed and loads it again to read it (0.179.53).
- **And the `state` of an app that a case wants to bring back has to be written after emptying the memory**
  (1.1.45): the session block lives **in RAM** between two runs of the same boot, and
  `kernel::session::release_all()` stores it on the card
  *before* letting it go —it is the memory pressure path, which cannot lose what an app had (docs/75)—. A
  case that writes `/session/<id>/state` and then calls `release_all()` sees its file overwritten by the old
  block and the app starts as if they had told it nothing: first it is emptied, then it is written. And for
  the block to survive the boot, the board has to come back **from a sleep** (the `power`/`slept` mark in the
  store, docs/30), which is what makes `restore_session` not erase this key.
- **The user's screen is not touched.** If a test or a check needs the emulator's window, it opens in its own
  X —a virtual X (`xvfb-run -a`, or `Xvfb :99`) or an X server that the test starts and stops—, never on the
  `DISPLAY` of whoever is working. That way the mouse is not moved, the focus is not stolen and no windows
  are covered. `pio test` does not link SDL2 or X11 and does not open any window; the window is SDL2 when it
  is there and X11 as a fallback (docs/85).

## That a Lua app works in the emulator means…

…that the app's code, the manifest, the promises, the console, the VFS and the budgets work. It does **not**
mean that the board runs: on the board there is a real clock, a real flash and a real serial port.

## What cannot be tested without hardware

| Thing | Why |
|---|---|
| Power consumption | The emulator has no battery |
| Real time of a flash or SD `read` | The emulator reads from the disk, which is thousands of times faster |
| Flash wear | There are no cycles to count |
| Waking from deep sleep | There is no sleep |
| Serial port and monitor latency | It depends on the board's USB bridge |
| Real memory | 320 KB cannot be simulated; the VM is **limited** with `--mem-cap`, which is an approximation |

The port's latency **can** be measured, only from outside the board: it is
`tools/serial_ping.py`. It starts an app that answers `pong` to every line, sends it ten lines and
times each round trip from the PC. The board has to be at the prompt and the app that answers on the disk:

```
tools/serial_ping.py --port /dev/ttyUSB0 --rounds 10
```

It gives minimum, median and maximum. The number includes the port, the console's reader task, the kernel's
turn, the promise and the return; it is not the time of one app operation. **The port can be `ttyUSB0` or
`ttyACM0`** depending on the board's bridge (docs/50), and `tools/serial_bridge.py` says which one it is
without opening it.

**If a firmware upload fails** with `timeout` or `Failed to write to target RAM`, before touching
anything: look at which bridge it is (`tools/serial_bridge.py`), and if it is a WCH check that the port is
the real one. The plan B that always works is to lower the speed to 115 200 in `boards/<id>.json`
(`upload.speed`).

When a number from this list appears in a report, it has to carry the words "measured on the board" and
with what. If not, it is marked as pending.

## The stack is also measured before uploading anything: `tools/check_stack.py` (0.118.0)

A stack that overflows is seen neither by the compiler nor by the emulator: the board sees it, and it sees
it as a reboot (`***ERROR*** A stack overflow in task loopTask has been detected`). The compiler, on the
other hand, can say **how much each function spends**, and it does so with `-fstack-usage`.
`tools/check_stack.py` compiles a library that way and fails if a function goes past the budget:

```
python3 tools/check_stack.py                        # lib/img, 1 024 B per function
python3 tools/check_stack.py --all --budget 4096    # the map of the whole firmware
```

- **The one with a tight budget is `lib/img`**, because its decoders run in the app's task
  (`stack 7320 B free` in the boot log) and one GIF image took 16 656 B (docs/75).
- **The libraries that need the board's headers** (`pal_esp32`, `hal_paper`, …) cannot be compiled on the
  PC: the tool **says they are skipped** and does not measure them, instead of crashing.
- **It is not a test and it does not execute firmware code**: it compiles objects and reads the `.su` the
  compiler leaves. That is why it can be run without permission, like `pio run`.

## Tests that have to exist before the first milestone

- The timer queue orders and schedules **only the first**.
- A 5 KB file read with a 512 B window does the accesses it should and does not load the file.
- A path with `..` gives `E_INVAL` and does not reach the backend.
- An `await` outside a task gives `E_NOTASK`.
- An alarm from an app that is not loaded runs in the alarm window and the foreground continues.
- An error inside an alarm window does not bring down the foreground.
## A test that reads pixels turns the screen on (0.118.1)

**The emulator is born with everything off** —no screen, no touch, no card— because that is what a
measurement of the board's work wants, and `use_board("m5stack-paper")` changes the model **without turning
anything on**. A test that reads pixels has to ask for it before doing the boot:

```cpp
emu::Options opts = emu::options();
opts.board = "m5stack-paper";
opts.display = true;
emu::set_options(opts);
kernel::boot(hal::platform());          // `hal::platform().display()` is null until this line
```

Without this, `hal::platform().display()` is `nullptr` and `emu::memory_surface()` gives a page that has never
been painted: the test reads paper everywhere and the image it claims to check is not there. Two tests of turn
0.118.0 failed like that and not because of the code they tested (docs/85, docs/92 §33).

**And an app that the test has to see on the screen has to stay alive** (`while true do sys.delay(20):await()
end`), because when an app ends the system cleans the screen (`ui::attach`, 0.37.0) and what the test wants to
read is no longer there (docs/30).

**And the screen's test bench is a sibling project, not an environment** (0.190.127, the owner: *"I want you to
make this 60hz thing possible"*). This project's `CMakeLists.txt` globs `src/` and does not respect any `src_dir`, so any new environment in `platformio.ini`
would start the whole lunokOS with the bench's `main` on top. That is why it lives in `tools/epd_video_probe`,
with its own `platformio.ini`, its own `CMakeLists.txt` and its own `sdkconfig.defaults` (copied from the one
above: octal PSRAM, 16 MB QIO flash and the console on the USB-Serial-JTAG), and **it does not share a single
line with `src/` or with `lib/`**. It is compiled and flashed from its own folder:

```
cd tools/epd_video_probe && pio run -t upload    # the bench
cd ../.. && pio run -e lilygo-t5s3-idf -t upload # and the system, to come back
```

It carries the same partition table as the system, so the flash does not have to be laid out again and the disk
and the NVS are not touched; what does happen is that the bench **overwrites the application partition**, and
that is why the way back is a flash of the system and not a reboot (docs/70, docs/85, docs/95).

**And the linker script is also generated, and it is what made the Paper crash** (0.190.201): `memory.ld` and
`sections.ld` come out of `memory.ld.in` **preprocessed with `sdkconfig.h`**, and what is inside that changes
with the configuration is not a cousin of what does not: the DRAM line is

```
dram0_0_seg (RW) : org = 0x3FFB0000 + CONFIG_BTDM_RESERVE_DRAM
```

so **switching Bluetooth on moves where `.data` starts** (from `0x3ffb0000` to `0x3ffbdb60` on this board),
because the first forty-six and a half kilobytes of DRAM are the controller's. What happened: deleting the
`sdkconfig` and recompiling **did** redo the `sdkconfig.h`, but the `memory.ld` stayed with the previous
configuration's (`+ 0`), and the binary was left linked with `.data` at `0x3ffb0000` —the same address as the
region the controller reserves—. The symptom is not from the link but from the boot, and it is entirely
cryptic:

**And it happened again on the ATOM Matrix** (0.190.214, the owner: *"I am compiling it on the matrix to
test"* and the board said the same assert): the `sdkconfig.m5-atom-matrix-idf` was from 00:59 and the `memory.ld` from 00:53, so the new configuration
reserved `0xdb5c` for Bluetooth and the map still said `dram0_0_seg org = 0x3FFB0000 + 0`. **The rule is not
only "when a memory option changes"**: deleting the root `sdkconfig` so that a new key from
`sdkconfig.defaults` gets in **is also** a configuration change, and the map has to be redone with it. That is:
every time a `sdkconfig.defaults` is touched —or the `sdkconfig.<env>` is deleted— also delete
`.pio/build/<env>` before compiling, or what is flashed boots into an assert that says nothing about the cause.

**And the cheap remedy, which is not deleting the whole build** (0.190.214, checked on the ATOM Matrix): the
`memory.ld` is the only one of these generated files that **is not** an output of the build but of the
configuration, so a new `sdkconfig` leaves it old and the build does not touch it. Deleting only it, the build
makes it again:

```sh
rm -f .pio/build/<env>/memory.ld
pio run -e <env>          # 53 s, not a whole compilation
```

And it is checked in a second on the `elf`: `nm | grep _data_start` has to give an address **above**
`0x3FFB0000 + CONFIG_BTDM_RESERVE_DRAM` (on the Matrix, with `0xdb5c`, they are `0x3ffbdb60`); if it gives
`0x3ffb…0…` low, the map is old and what has been flashed boots into the assert.

```
W (860) esp_psram: Virtual address not enough for PSRAM, map as much as we can. 4MB is mapped

assert failed: s_prepare_reserved_regions memory_layout_utils.c:94 (reserved[i + 1].start > reserved[i].start)
```

`reserved[i + 1].start > reserved[i].start` means **two reserved regions that start at the same address**:
`rom_bt_em` (0x3ffb0000, the controller's) and `dram_data` (`_data_start`, which with the old script was
0x3ffb0000 too). The way to check it without the board is to read the `.reserved_memory_address` table of the
`elf` (fourteen pairs of eight bytes) and see that the start addresses all go up; and the remedy is
**`rm -rf .pio/build/<env>`** when an option that moves the memory map is touched
(`CONFIG_BTDM_RESERVE_DRAM`, `CONFIG_ESP32_TRACEMEM_RESERVE_DRAM`, the `himem`, the PSRAM size). It is the third
time that something generated is left behind and says yes (docs/80, §the generated one rules).
