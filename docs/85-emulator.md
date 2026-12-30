# 85 · Emulator

### The camera and the web service of the model (1.1.0, docs/47)

The TimerCamera-F model carries **a real camera where it matters**: `esp_camera` is not there, but `--no-camera` is not passed and
`/take_picture/` returns **a real JPEG** —64 × 48, a 240-byte gradient generated with ImageMagick for this
project—, so the whole path (the key, the route, the header, the bytes) can be tested on the PC.

`--web-port <n>` (8080 by default, `0` = nowhere) makes the app's server listen **on a real socket** at `127.0.0.1`, with
a host task that accepts, calls the kernel handler and answers. **What it does not model is TLS**: the model says
`web.caps().tls` false and an empty fingerprint, and encryption is validated on the board (docs/47).

mDNS is **a registry and not a protocol** (the host's 5353 belongs to avahi): it records what would be announced, refuses what the board
refuses —a key in a TXT— and `mdns.find` answers what has already been announced in this same process.

## Why it is there

So that the working cycle is not "edit, build, flash, look at the port, do it again". With
the emulator the cycle is "edit, `run <id>`, look at the console". And so that the real tests —the ones that
run a whole app— can be done on a laptop without having the board plugged in.

**The emulator is not a mock-up: it is the same code.** Same kernel, same interpreter, same VFS,
same promises, same budgets. Only the two layers underneath change.

## How it starts

There are two ways and **only one of them is interactive**:

| Way | What happens |
|---|---|
| The binary directly, in a terminal | It is the good one: stdin and stdout are the terminal and the prompt answers |
| `pio run -e emulator -t exec` or `-t upload` | They cannot pass `--board`, and the binary refuses before doing anything (`which board is this emulator?`). Even if they were given it, PlatformIO runs the program with the output piped: the prompt stays in the buffer and **what you type reaches nowhere** |

The repository has the VS Code task **lunokOS: emulator**, which builds and runs the binary with the terminal really connected. It can also be done by hand:

```
pio run -e emulator
.pio/build/emulator/program --board m5stack-paper
```

**The board is mandatory and says the hardware**: `--board m5stack-paper` gives the emulator with glass, GT911,
card, FRAM, clock with battery backup and battery; without the option the binary refuses and lists the four.

**And `--board ttgo-t-koala` is the LilyGO T-Koala** (0.94.0): the model of the WROVER-B with **4 MB of PSRAM
mapped** (8 MB on the chip), a card in its directory and a light. It has no glass and no touch and the
emulator does not give them to it either; the battery is not announced because the charger's divider is not documented
nor measured (docs/50, docs/95). It is the same model that the firmware answers as `sys.board`, that is,
an app can carry `"boards": ["ttgo-t-koala"]` and be tested here before flashing.

**The prompt is edited** (2/11, 0.46.0): left and right move the cursor along the line, up and down
walk the **eight most recent** commands (and going down beyond the newest brings back what was being
written), and Home/End/Del are there too. **The line is redrawn with spaces and backspaces and nothing else**
(0.190.92, and since 0.190.187 there is no escape code left in the system): the same drawing that any
port understands, the cable and the glass included (docs/30, docs/75). At the `lua>` prompt, **Ctrl+D** closes the
interpreter session just like `exit`; the line that was being written is discarded.

**And at the shell prompt, `exit`, `logout` and Ctrl+D close the session** (8/11, 0.158.0, asked for by the owner), and
**what closing means is said by the console and not by the shell** —`IConsole::virtual_terminal`, which the emulator turns on from
`main_host` with `pal::set_virtual_terminal(true)`:

- **On a serial port**, which is the console of a board, **the session does not really close**: there is nobody on
  the other side to hang up the thread and it is the only door of a system without glass. The system says `logout: the
  session is closed; press Enter to open a new one`, the line that was being written is discarded, **what
  arrives is not a line** —not a letter, not an arrow— and **Enter opens a new session** (`login: a new
  session`) and the console starts again. It is what a *getty* does.
- **In a virtual terminal**, which is the emulator's console —a PC program that somebody has started and can
  hang up—, **the session really closes**: the line is said, the port is drained (`flush`) and **the execution
  stops**, which in the emulator is the same as what `poweroff` does.

**Ctrl+D at the shell prompt** is the same as `exit`; at the `lua` one it still means "leave the interpreter".

**`help` with a command is the help of that command** (0.88.1): `help repo` is the three lines of `repo` and no
other, `help repo install` is that of that syntax, and a word that is only the beginning of a command is not
—`help pow` answers `no such command: pow` and says where the whole list is— (docs/30).

**And there is no palette** (0.190.92, the owner: *"delete the "ansi" command and take the ANSI texts out of the code"*): the
prompt, the errors, `ls`, `help` and `log` write plain text, and the level of a log line is read at
`[W]` and at `[E]` and not in a colour. `clear` cleans by pushing the paper up, which is what everybody understands (docs/30, docs/50).

**The page of the emulator is the real one** (3/11, 0.61.0): `http <url>` at the prompt and an app's `http.get`
really download the address. The emulator gives it to `curl` in a process of its own —`-q`, without `~/.curlrc`, up to
ten redirects, with the certificate checked against the authorities of **this** machine— and the body and
the code come back from the server, that is, the command shows the beginning of the page that somebody has
asked for and not a line that says the address. The path does not change at all: the queue, the promise, the 40 s
deadline, the 16 384 B and the `E_*` codes are those of the kernel, and whatever the server takes is really paid. An
address that the board's client does not speak (`ftp://`, a path of this disk) is `E_HTTP` and not a refused
task. **A page that does not fit in memory goes whole to a file**: `http <url>` saves it to the
card or to the flash when it goes over 16 384 B and says the path, `http <url> <path>` always saves it there, and
an app does the same with `http.download` inside what it can write (docs/30, docs/70). A
`curl` that is not on this machine gives `E_HTTP` and says it once on the console. **And it says who it is** (1.0.10): the same
`User-Agent` of the whole system that the board carries (`-A lunokOS (ESP32; +https://github.com/lunokjod/lunokOS)`, docs/30 § `http`), so that
a service that asks the name of the client sees it here as it will see it on the board. **`--http-fake`**
returns the fake page, and the other four `--http-*` options ask for it by themselves: it is what
a test that must not depend on the network wants. And each run says it once on the error console —a line
that begins with `emulator:` and says that `http` really downloads the page—, because a request that leaves
this machine must not be a surprise.

**A POST that carries something, on this machine** (26/12/2026, the chat app of DeepSeek): the body is written to a
temporary file that `curl --data-binary @<file>` reads —it does not pass through the argument list, so a body with a
zero inside and a body of a kilobyte arrive whole— and each header is one `-H "Name: value"`. The answers of a fake
server show what left: `emu::http_asked_body()`, `emu::http_asked_headers()` and `emu::http_asked_header(<name>)`, which
are what a test asks to know that the JSON and the key reached the wire. **And it is the same door on the board**
(`esp_http_client_set_header` and `esp_http_client_write`, docs/50) and on the phone (docs/85 § the phone).

**An emulator that only knows how to answer one page cannot test a chain** (4/11, 0.88.6): `repo install <app>`
asks for the app's listing, the listing of each folder and each file, and all of them are different answers from the same
server. That is why the fake network has, besides the page of the `--http-*`, **a table of answers per address**:
`emu::http_canned(<address span>, <body>, <code>)` adds one —the first one that matches the requested
address is the one that answers, and if there is none, the usual page answers— and `emu::http_canned_clear()`
leaves the network without any, which is how a test starts its own chain. The table belongs to the emulator and not to the
kernel: the kernel knows nothing about it, and the download that arrives is the real one, with the file being written by the way of the
volumes. **A body that does not fit in the table is refused** and is not cut, because half a listing is an install that fails
for a reason that is not the test's. With that, the chain of a `repo install` is tested whole on the emulator
(`test_the_repo_command_installs_an_app_with_its_folders` and
`test_an_install_that_hits_a_404_says_so_and_can_be_tried_again`).

These are the options of the binary:

| Option | What it does |
|---|---|
| `--flash <dir>` | The directory that **is** the flash volume (by default the one the build received from `platformio.ini`, `build/disk/emulator`, which is `data/` and nothing else: **the emulator's flash carries no apps**, 0.88.2 —apps arrive there through the card, 0.174.9—); `/littlefs/res` is `data/res` and nothing is copied |
| `--state <dir>` | Where the memories that are not a volume live: `nvs/` and, when there is one, the RTC, the FRAM and the time that the chip remembers (by default `emulator/`) |
| `--persist` | **The board has not been unplugged**: the run starts where the previous run left the board, that is, the **RTC RAM** is not erased even on the ATOM (a restart does not power off the RTC domain) and **the time** of `clock.bin` is also read on models without a backup battery, with `source` = `"soc"`. The NVS and the FRAM do not depend on this: they are flash and ferrite and are always saved (docs/60, docs/85) |
| `--fs <dir>` | **Spare** of the disk when there is no `--flash`: `Options` falls back to it if `flash_dir` is null (`emu_storage.cpp`). The binary always ends up putting `--flash` at `data`, that is, **from the binary it does nothing**; the tests use it, which mount their own options |
| `--sd <dir>` | **The card**: this directory is its volume and is mounted at `/sd`. By default `emulator/sd`, **which the emulator creates by itself if the model has a slot** (`make_slot`, and the same with the directory it is told). **What it carries is decided by the directory**; the emulator build copies the Card Kingdom decks from `apps/card_kingdom/res/decks/` to `emulator/sd/decks/` without their `source/` and `prompt/`, and leaves everything else in the directory alone (11/11: the apps of this emulator are those of the flash disk, and the card is not filled with apps) —an empty card is a slot with `apps` saying `no apps`, and a deleted directory is an empty slot (0.88.2, docs/70, docs/85) |
| `--battery-mv <mv>` | **A fake battery**: what `power.battery()` reads. **It rules over the machine's one** (the one of the point below), and the `%` is not put: it comes from the curve of `hal/battery.h`, the same one the Paper uses. A model **without an indicator** (the ATOMs) gives `nil` even if it is told a number, which is what the board would do (docs/30) |
| `--battery-ma <mA>` | **The cell current** (0.190.156, `power.battery().ma` and the power of the Energy app): negative while it feeds the board, which is the sign that the coulomb counter of the T5 S3 Pro gives. Zero —the default— is a board that does nothing, and the current that the charger says goes in comes out of this same number when it is positive (docs/50, docs/85) |
| `--battery-temp-c <C>` | **The temperature that the cell sensor would say** (0.190.156, `power.battery().temp_c10` in tenths): a model with an indicator and without this option **says none**, because an invented number next to a measurement is worse than an absence (docs/50, docs/85) |
| `--charging` | **The board plugged in** (0.189.56): the battery model said `charging = false` always —the real Paper cannot tell the cable—, that is, the lightning of the battery figure and the mark of the port in the bar had no case that could be looked at. With this flag the emulator's `battery()` says yes and touches nothing else: the cell is still the one of `--battery-mv` (docs/50, docs/85) |
| `--flush <how>` | **How the pixels reach the glass** (0.189.66): `rows` (the path of today's board, 100 µs per row), `burst` (the cable, one transaction per span of 2 000 bytes) or `1bit` (a quarter of the bytes). The emulator's glass has no controller and draws the same with the three, but **it charges what the board charges** —the model is the usual one, with the row at 100 µs —counted by the driver on 15/11, docs/95 E-11— and the cable at 800 ns per byte—, that is, a run with `--flush burst` shows what would be saved before the Paper driver is measured. It is changed live with `panel flush` (docs/50, docs/85) |
| `--signs` | **The strip of a demonstration** (0.189.57): the five icons of the bar lit at once —the wifi fan, the port mark, the Bluetooth rune, the hourglass and the bell of the alarm—. Those of the signal cannot all really be lit in a single run: provisioning wants the Bluetooth, NTP wants the network, the cable is `--charging` and the timer is a queue of alarms. It is useful to look at the whole bar at once, which is what is wanted when it is touched; on the board there is nothing that lights an icon that does not tell the truth (docs/50, docs/85) |
| `--battery-host` | **The battery of this machine, lent to the board, and it asks for it rarely because it comes by itself**: on a Linux, a model with an indicator reads the `%` of `/sys/class/power_supply` at boot without any flag (on another host there is nothing to read and the cell starts at nominal) and passes it through the **cell curve of the model** (1150 mAh, 4.2 V full), that is, 99 % of this laptop are **4 190 mV of the Paper** and not the 12 V of a three-cell battery. If the machine has none, the cell starts at **its nominal charge (3 700 mV, 42 %)** and the emulator says so, because a board with an indicator always reads something. The flag is for **asking for it out loud** (and for being told that an ATOM has no indicator); together with `--battery-mv`, the emulator refuses it (docs/50, docs/85) |
| `--board <name>` | **Which board the emulator is, and it is mandatory**: `m5stack-atom`, `m5stack-atom-matrix`, `m5stack-paper`, `ttgo-t-koala`, **`lilygo-t5s3-epaper-pro`** or **`m5-timer-camera-f`** (1.0.20, with the light, the cell, the current latch, the BM8563 and **a fake camera** since 1.1.0 —the real one and its HTTPS service are tested here without a sensor, docs/47, docs/50). `sys.board` answers this name, `sys.emulator` is still true, and the manifest's `boards` is compared with this and not with the model (docs/50). **The hardware is the model's**: an ATOM has a light and one key, the Matrix the panel of 25 and the sensor, the Paper the three keys, the battery indicator, the card and the clock with a backup battery, and the **T5S3** the 960×540 glass with the GT911, the BQ27220, the BQ25896, the PCF8563 and the deep sleep of three doors — the same that the data sheet of docs/50 says, no more and no less |
| `--mem-cap <KB>` | **Lowers** the ceiling of the VM (never above the one the model has, which is refused: 320 KB on the ATOMs and 4 096 KB on the Paper, docs/75): put the model's one there to see the peak. It is the **app's** budget, and below it there is the board's one: since 0.58.0 the PAL counts the internal RAM and the PSRAM of the model and refuses the block that does not fit even if the app's ceiling would let it through (docs/75, docs/85) |
| `--baud <n>` | The speed of the serial port, in baud: **115 200** by default, the one of the board's UART, that is **86.8 µs per byte** (10 bits at 8N1). `0` removes the wait, which is what a test wants, because its console is a file and not a cable |
| `--wake-early <ms>` | That the emulator come back from a sleep **this long before** the time it has been given: `0` (by default) is the honoured clock, and anything else is a sleep that has been cut —a finger on the button, a cable, a supply that flickers— so as to be able to test the case in which the board does not reach its time (docs/60) |
| `--host-time` / `--no-host-time` | **The hour and the zone of this PC** (0.194.x): what the binary starts with, and `--no-host-time` is a board that keeps the hour and the zone it was left with. The hour is the machine's clock (`HostClock`, moving), and the zone is `cfg/tz` in the board's store with the offset a person reads on their own clock and `cfg/dst` off (docs/60) |
| `--now <epoch>` | Fixes the boot time, and **it rules over what the board remembers**. **It is read where the time is read and not only when starting** (0.152.5): the board has a clock and the emulator too —a single object per process—, and the suite makes many "starts" inside the same process, that is, a test that asked for nine in the morning found a clock built at the first start with the default options and the board "never synchronised" (`source` = `"none"`, epoch 0). Without this option the time comes from `clock.bin` when the board has a backup battery behind the clock (the Paper, `source` = `"rtc"`) or when the run says `--persist` (`source` = `"soc"`); if there is nothing to remember, the clock is 0 and `time.caps().source` is `"none"`, like a board that has never been synchronised, until somebody sets it (`ntp` or an app) |
| `--time-scale <N>` | Speeds time up N times (1000 = a day in 86 seconds) |
| `--seed <n>` | **The seed of all the numbers of the run** (0.174.8): the interpreter's —the one that `math.random` gives— and the one of `pal::system().random()`, that is, the same number gives the same run twice; without the switch the seed is this machine's clock and its process, and two runs do not look alike. On the board there is no such switch and there cannot be: the chip's number is its noise, and making it predictable would be a fault, not a convenience (docs/20, docs/50) |
| `--wifi <ms>` | How long the **fake network** takes to come up (300 simulated ms by default) |
| `--no-wifi` | A board without a radio: `net()` is `nullptr` and `net.caps().wifi` is false |
| `--wifi-fail` | A network that refuses: the promise of `net.connect` fails with `E_NONET` |
| `--wifi-only <ssid>` | **The only network that this fake radio knows** (0.200.47): any other name is an access point that is not there (`NO_AP_FOUND`, the number 201) and the one that is named does come up. It is what makes it possible to test the way round through the list of networks, which with a radio that always says yes is never seen |
| `--wifi-scan <n>` | How many networks the fake radio sees (1 by default). With `0` it is a board in the middle of a field: `net.scan` answers `0`, not `true` |
| `--prov-ms <ms>` | How long the **fake provisioning AP** is open (2 000 ms by default) |
| `--prov-ssid <s>` / `--prov-pass <s>` | The network that the fake provisioning "receives" (`casa` / `secret`) |
| `--prov-never` | A board that nobody ever manages to provision: the kernel's deadline fires |
| `--prov-fail` | A provisioning that fails: `E_NONET` and the AP closes |
| `--http-fake` | **The fake page**: the download does not leave this machine and the body and the code are the ones the three options below say. It is what a test that must not depend on the network wants (docs/85) |
| `--http-ms <ms>` | How long the **fake page** takes to arrive (50 ms; asks for `--http-fake` by itself) |
| `--http-status <n>` | The code that the fake page answers with (200; asks for `--http-fake` by itself) |
| `--http-body <s>` | The body that the fake page answers with. Without this option it answers `page for <url>`, with the address inside so that it is seen that what has been asked for is what comes back (asks for `--http-fake` by itself) |
| `--http-fail` | A server that does not answer: `E_HTTP` (asks for `--http-fake` by itself) |
| `--imu-ax <g>` / `--imu-ay <g>` / `--imu-az <g>` | What the **fake sensor** reads on each axis. By default 0, 0 and 1, which is the board flat on the table |
| `--imu-temp <C>` | The temperature that the sensor gives (25 by default) |
| `--imu-fail` | A sensor that does not answer: `imu.read()` answers `E_IO` |
| `--env-celsius <C>` | The temperature that the **fake ambient sensor** gives (25 by default) |
| `--env-humidity <%>` | And the humidity (50 by default) |
| `--env-fail` | An ambient sensor that is there and does not answer: `env.read()` answers `E_IO`, which is not the same as a board without a sensor |
| `--no-bt` | **A board without Bluetooth**: `IPlatform::bluetooth()` is `nullptr` and `stats` has no `radio.*` row (docs/50) |
| `--bt-fail` | **The radio is there and the stack does not start**: `keyboard_start` and `host_on` answer false and the prompt says it with the HAL's reason |
| `--bt-nomem` | **The radio does not fit on the first attempt and does on the second** (0.200.70): `keyboard_start` refuses with `last_refusal_was_memory()` true once and the following ones work, which is what the chip does when the kernel restarts the board with the heap empty. It is the only way to see the silent restart from the PC (docs/50, docs/75, docs/85) |
| `--wifi-nomem` | The same for the wifi radio, and it is the band with glass: with this line the `Please wait` sign is seen in the middle of the paper, the page coming back and the switch of the settings saying again what the person asked for |
| `--nomem-always` | **A board on which it never fits** (0.200.70): every attempt is refused with memory, which is the branch of "it cannot come up". What must be seen there is that **there is no second restart** —a single chance— and that the system is left as it was, with the radio off and the reason in the log |
| `--bt-scan <n>` | How many devices the **fake radio** sees in a scan (4 by default). With `0` it is an empty room and `bt host scan` returns a list with no line |
| `--charge-done` | **A cable with the cell full** (0.192.12): the cable is there and the BQ25896 answers `done`, that is, `charging` is false and `on_a_cable()` true — the figure of the bar shows its four bars and **the port icon yes**. It is the third state that `--charging` cannot say, and the case that made the USB icon turn off with the cable plugged in (docs/50, docs/85) |
| `--bt-connected` | **A phone at the other end of our keyboard**: `keyboard_connected` is true and `bt type` writes instead of saying that there is nobody |
| `--cannot-power-off` | **A board that cannot cut its supply** (0.191.9): `can_power_off` and `power_off` answer false, like a T5S3 with the cable in or an ATOM. It is the only way to test that the system card **does not draw** the `Poweroff` key, because all the models with glass could power off |
| `--cannot-sleep` | **A board that refuses the descent** (0.191.11): `sleep(kDeep, …)` answers false, like a T5S3 with no door that can be armed, with an `ext1` that the chip does not take or with a time that has passed while the session was being written. It is the only way to see the refusal path: the drawing of the sleep is removed, the home page comes back and the log says why |
| `--swbutton` | **A case with the circle under the glass** (0.190.288): `a_button_under_the_glass` is true and the second key of the system —the middle of the bottom strip, which acts as *back*— exists as on the T5S3. No model of this emulator has the circle, that is, without this line the switch of the Input tab would have no key to test (docs/50, docs/85) |
| `--bt-type <s>` | **What that keyboard types when the link is made**: the eight bytes of a boot report, one key at a time, by the usual path (`host_sink` → `keys_arrived` → `shell::feed`). The carriage return is not faked there: a key that ran a command from inside another would enter the shell again (docs/50) |
| `--run <id>` | Starts an app by the same path as `run <id>` of the shell and **exits** with the result: `0` if the app has ended well and `1` if it could not start, has died with an error or has exited with a code other than zero. **The orders the boot left in the queue are carried out first** (26/12/2026): `kernel::boot` asks for the home app in the queue of commands, and a run that asked for its app before that line had run found the launcher starting in front of it and closing it one turn later —the app ended with no error in the log and no page of an error, which read as a fault of the app—. One turn before the sentence empties the queue, and the same is done before `--script` |
| `--script <file>` | Batch mode: runs commands and exits |
| `--glass <w>x<h>` | **The glass of the run, in the landscape frame a board declares it** (26/12/2026): `emu::MemorySurface` is born that size and `set_rotation` turns it a quarter, so the page of the 270° that the kernel has by default is `<h>x<w>` portrait, and the frame that the touch panel of the model reports is that same page. It is what the phone passes (`--glass 1422x640`, below): the screen of a phone measured with the 9.2 px/mm of the system, which has the proportions of the phone and fills it with no black band. Without it the glass is the model's, 960×540, and a `.e4` plane of the splash —which is the glass itself and has no size of its own— is only of the page it was packed for |
| `--display` | **The glass of the model, which is there by itself**: the Paper's panel, 960x540 and four bits per pixel, in a buffer of that size (`emu::MemorySurface`), **and the `display` capability with it** —`sys.caps().display` says the truth, which it did not say until 0.19.0: the glass was there and the emulator said no—. The one that says it is the model (`Model::glass`): the Paper has one and the ATOMs do not, and a `--display` on an ATOM is refused saying that that board has no screen. The flag is so that a script says that it needs glass; what turns it off is `--no-display` (docs/30, docs/50) |
| `--no-display` | **A board without a screen, with all the rest of the model**: console only, and **without the emulator panel or the app view** —neither the 246 240 B of the view's canvas nor the 259 200 B of the panel image nor the 518 400 B of the two ink buffers, which are not created. It is what a measurement that is not about pixels wants (docs/85) |
| `--gui-scale <1..4>` | **How many pixels of the page one pixel of the window is**, forced: `1` is the page as it is and `2` is the page at half, even if the screen leaves it whole. Without the option the window chooses **the smallest whole scale that fits** (1 to 4), which is what makes a small screen show the whole page and not a piece. It does not change the page (540×960): only how it is seen (docs/85) |
| `--gui` | **A single window with everything the board has to touch and to see** (0.34.0). If the model has glass, **the page in a window (SDL2, or X11 as a fallback)**, drawn every time the panel is painted or a **phase of the blink** changes —the same buffer of the `MemorySurface` and **the page as the app draws it** (540x960), with the sixteen levels in the paper's colours— and **the keys beside it that the descriptor of the input says**, one button per key of the model; a board without a screen brings out only the keys, which is what it does have. The window shows **what the glass shows** and not what was painted, that is, the ghost of a `du` is seen there and the blink of a `gc16` or an `a2` goes through its phases there. The mouse is the finger on the page and is the finger that presses a button. **The emulator of this build opens it by itself** (0.155.0, `LUNOK_GUI_BY_DEFAULT` in `platformio.ini`): a run without arguments already shows the page, and `--no-gui` is the way to have the console emulator. **A request and a default are not the same**: the `--gui` that has been asked for is refused with `--no-ink`, and the default that nobody has asked for goes away with a line (`gui: no window, --no-ink paints a page no panel has`) and the run goes on; **`--no-delay` is the speed of the run and not its window** (30/12/2026, the owner: *«--no-delay se suposa que es perqué l'emulador vagi a la máxima velocitat, sense delays artificials... No te res a veure amb treure la finestra visible»*): a run without the times of the hardware keeps its window and shows the page as fast as it is painted; it opens when there is a screen to open it on and, if there is none, the emulator says so and goes on without a window. **And it opens before the board starts** (0.174.6): the window is there —white, which is what a panel with nothing written has— before `kernel::boot`, that is, the splash of the boot goes through it, then its `gc16` blink and then the page of the launcher. Until 0.174.5 it opened **after** the boot and everything the boot painted went to a glass that nobody saw (the owner saw it, 10/11, docs/85) |
| `--no-gui` | **No window**, not even the one of the build (0.155.0): the run is the console and, if the page is wanted, `--dump`. It is the emulator of a measurement and what makes a script not depend on a screen to open it on (docs/85) |
| `--ink-refuse` | **A glass that says no like the Paper's panel** (0.118.2): while the ink of the previous paint is still moving, `flush` answers **false** with the driver's reason (`last_error()` = `the previous paint did not finish`), which is what the real controller does when a paint arrives halfway through another. It is used to test the paths that wait for the ink: without this flag the emulator always waits and one that does not wait passes all the same (see `test_the_splash_waits_for_the_ink_of_the_page_before` and `test_a_page_the_panel_refused_is_painted_when_it_can`). **It needs the time started** (`--ink` or a test with `delays`): without ink time there is nothing to refuse |
| `--no-ink` | **A glass that changes pixels and does not move ink**: a paint is instant and exact, the page is the one that has been painted without anything of what was there before and **nothing is sent to the bus**. It is what the tests use —they do not pay half a megabyte of buffers, nor half a second of ink, nor a second of bus per page— and what is left if the drawing is to be compared with the one from before the model (docs/85) |
| `--ink-clean` | **The ink of the panel without what it leaves behind**: the paint still takes the time of its quality, the blinks and the bus are the panel's, but every pixel lands exactly on the level it was asked for —no trace of the page before, no accumulated dirt and no grain—. It is for looking at a page in the window as the app drew it with the glass still on; `--no-ink` is the one that also takes the time away and cannot be asked with `--gui` (docs/85) |
| `--touch` | **The touch of the model, which is there by itself**: a GT911 in the frame of this unit (540x960, two fingers) that **costs what the bus costs** —400 µs per read without a finger, 1 830 with one and 2 550 with two— and that **gives the frame once**, with the `touch` capability. The one that says it is the model (`Model::touch`): the Paper has one and a `--touch` on an ATOM is refused. What turns it off is `--no-touch`, and then `IPlatform::touch()` is `nullptr`: the board of that test has no chip, which is what a test that is not about touch wants (docs/50, docs/85) |
| `--no-touch` | **No finger**: the model's board has no panel (`touch()` is `nullptr`, the capability is not announced) and it costs no read (docs/85) |
| `--touch-scan <ms>` | How often it **samples** the panel: `0` is the chip's one (10 ms). **It is also the number with which the kernel decides when to ask it** (0.174.4, `ITouch::scan_ms()`), that is, a number larger than the kernel's turn is a glass that answers "nobody" to whoever reads it by hand, which is the case that must be reproducible (docs/85). **Since 0.188.0 this number only rules on a glass that does not warn**: with the interrupt line (the one the board has by default) the kernel asks at every turn and the model answers without spending bus when there is nothing (docs/50) |
| `--no-touch-int` | **The panel without the interrupt line** (0.188.0): the Paper's GT911 has `INT` on GPIO36 and uses it to say that a scan has a frame, and this is the default board. With this flag the panel is that of a driver that must ask the status register, which is the world of `--touch-scan` and where reads are counted as `missed` (docs/50, docs/85) |
| `--no-delay` | **No wait**: the model of the disk, of the port, of the ink and of the touch is the same and the clock is not touched — nor the kernel's turn, which stops costing the 850 µs it costs on the board (`kTurnOverheadUs`). It is what a test or a measurement that is not about time uses. **It is the speed of the run and nothing else**: the window of the build is still there, as with `--gui`, showing the page as fast as it is painted (docs/85) |
| `--lua-cpu <ns>` | What **one interpreter instruction** costs at 160 MHz: **60 ns** by default (the model; the board's number is given by `run luaperf` since 0.169.3, docs/95), and `0` so that the app's code is free, which is what the emulator was until 0.29.0. It is divided by the simulated frequency, that is, at 240 MHz an instruction costs 40 ns and at 80, 120 |
| `--verbose` | The log also comes out on the console, and with it **every paint of the glass**: `gui: paint 12,9 116x28 gld16` is the region and the quality that has been asked for, which is how it is checked that a new title does not repaint the whole strip (0.85.2) |

In batch mode, each app that starts is left to finish before the next line, and **so is each command that
works** (`wifi add`, `ntp`, `http`): a command that waits for the radio would have the next line
finding it busy, which is what happened when only the apps were waited for (31/10). And after
**each** line two turns are given, so that what is done at the end of a turn —the light, to give one case— has
happened before the next line; without that a script saw a board that never painted anything (31/10). The limit is
**60 s** per line: an app that waits for a key that does not come cannot hang the script, and a real page needs up to the 40 s deadline of the kernel plus the association. If the script
starts an app that reads, the input can be routed through stdin, and it must arrive **while the app is already
running**:

```sh
printf 'run calculator\n' > /tmp/s.txt
( sleep 0.4; printf 'hola mon\r' ) | ./.pio/build/emulator/program --board m5stack-atom --script /tmp/s.txt
```

### The T5 E-Paper S3 Pro (0.192.4)

The owner: *"Add the fucking T5S3 board to the emulator and let's stop playing the idiot, I don't trust you with changes, it is clear that you don't do
what I say."* And he was right that it was the way: every fix of the sleep had to be tested burning flash, and half a dozen faults of the return
from a sleep could not be seen anywhere.

`--board lilygo-t5s3-epaper-pro` is that board. **What the model answers like the board** and not like it was convenient:

| question | the T5S3 | the Paper |
|---|---|---|
| `deep_powers_off()` | **false** (the sleep is the chip's, with the cell on) | true (it cuts the current) |
| `can_sleep_on_idle()` | true | true |
| `can_nap()` / `the_console_can_wake()` | **false and false** (the console is the chip's USB) | true and true |
| `a_button_under_the_glass()` | true (the circle on the front) | false |
| `can_power_off()` with `--charging` | **false** (the BQ25896 holds the board) | — |
| `a_paint_is_work()` | **true** (there is no panel controller) | false |
| the panel's `rest()` | **it lowers the rails and the next paint raises them again** | the controller goes to sleep and what comes next is refused |
| `wakes()` | `timer, clock, key and glass` | `timer, clock` |
| the keys (`IInput`) | **one**: `right/down/simple`, and `keys_are_for_the_page` **false** | three: compound dial on the right, and the page yes |
| `a_button_under_the_glass()` | true | false |

**The keys of each model, whole** (0.192.6): the counter, the face, the place, the kind and whether the keys walk the page. Before
the shape was **that of the Paper's dial for everybody** —three compound places on the right face— and the T5S3 came out
with two keys it does not have. It is read from the prompt with `button.list()`:

| model | `button.list()` |
|---|---|
| `lilygo-t5s3-epaper-pro` | `0 right/down/simple` + `1 front/centre/simple` (the circle on the front, which is the key under the glass) |
| `m5stack-paper` | `0 right/centre` · `1 right/up` · `2 right/down`, compound |
| `m5stack-atom` and `-matrix` | `0 top/centre/simple` |
| `ttgo-t-koala` | none |

**What is not there**: `lib/hal_t5s3` **does not run on the emulator**. Epdiy, the waveform of the ED047TC1, the TPS65185 and the registers of the PCF8563
are still only the board's; what does run is **everything on top** —the kernel, the sleep, the doors, the sleeping glass, the
wash, the sessions, the battery— which is where the faults were.

**And the buttons of the case, which are not keys** (0.192.7, the owner: *"Right part: RESET button, POWER button, SD slot. Left part: BOOT button,
IO48 button … Always define the buttons and show them on the emulator"*): each model declares the whole table —name, face, place and
**role**— and the window draws one per button, with the name inside, in the column of its face and from top to bottom. Before the window only
knew about keys and the three buttons that are not keys were not there; and the `RESET`, when it was there, only left a line and did not restart anything.

| button | where it is | role | what it does on the emulator |
|---|---|---|---|
| `RESET` | right, at the top | `kReset` | the `EN` pin and nothing else: **it does not paint a single pixel** —neither `restarting…` nor `/res/splash/reboot.png`, which belong to the restart of the system and not to the pin—, it lets go of the page **without goodbyes and without saving any session** (`shell::lose_the_page_to_the_pin`), it loses the blocks of the RAM (`session::lose_every_block`) and starts the chip with the cause of the pin (`this boot is the reset pin`). With the chip asleep it is one more door of the sleep (`WakeBy::kReset`) and what comes back is a boot, not a wake |
| `POWER` | right, at the bottom | `kKey` | the system key of the T5S3 (`S3` of the expander): it goes down and up like any key, and the kernel reads it |
| `BOOT` | left, at the top | `kBoot` | the `GPIO0` pin: it counts presses so that the sleeping chip sees it as a door, and **it is no key while the board runs** |
| `IO48` | left, at the bottom | `kNone` | **nothing**: on the manufacturer's map (`H752-01`) this IO is `EP_CKV`, the row clock of the panel, and there is no button (docs/50) |

**And the glass of the T5S3 is washed whole at every boot** (0.192.10, the owner: *"That this model ALWAYS cleans the screen at boot with splash
hide (which cleans as much as possible)"*): the model answers `kCapWashAtBoot` —like the board's HAL, because its ED047TC1 keeps the ghost of
what was there— and the boot does a `splash hide` there (the `gc16` of the whole glass) before any card and before any page, **when there is
somebody or a page** (0.192.37): a wake for an alarm that goes back to sleep does not touch the paper, and the model must not wash it either —if it
did, the emulator's panel would be left white and the real board too—. The Paper and the ATOMs do not declare it and do the usual:

```
[I][SPLASH] the whole glass, gc16, 307 ms: paper
[I][UI] this board cleans the whole paper and there is somebody in front: splash hide, gc16 of the glass
[I][SPLASH] /res/splash/boot-5.e4, 540x960 at 0,0, a plane of 259200 B
```

And the wake of an alarm says its own, and the panel is left with the image of the sleep:

```
[I][BOOT] back from a deep sleep, woken by the clock chip: an alarm, nobody in front, the glass is not touched
[I][UI] the glass stays asleep: this run came back for an alarm, and the first page that needs it washes it whole
```

**The pin and the restart are two different things, as in the hardware** (0.192.8): the restart of the system —the card of the bar, the
`reboot` of the prompt— closes the page with its goodbyes, saves the sessions, commits the store and **paints the frame** (`kReboot`); the
`RESET` of the case is the `EN` pin, which has no time to do any of all that. A `RESET` with the home page on top leaves this
log, and the cache that was only in the RAM is lost like on the chip (`asks for 'state': 1024 B, made`):

```
reset: the pin EN of the case, and the chip starts again with nothing written
[I][MEMORY] the pin EN takes the memory: 4 session block(s) gone, nothing written
[I][APPS] home_eink dies with the chip: no goodbye and nothing written
lunokOS 0.192.8  lilygo-t5s3-epaper-pro (emulator)
[I][BOOT] the chip restarted and the power never went away: the reset pin
[I][SPLASH] /res/splash/boot-5.e4, 540x960 at 0,0, a plane of 259200 B
[I][POWER] this boot is the reset pin
```

The models without these buttons (the Paper, the ATOMs, the Koala) declare only their keys and the window does not draw any other: a
case that does not exist is not shown. `--verbose` leaves one line per button pressed (`gui: button 0 (RESET) down`), which is what distinguishes
a button that does nothing from a button that nobody has pressed.

**And for the return from a sleep to be seen in a single run** two things that were missing were needed: `deepsleep` must not kill the process when the
chip has restarted (`power::the_chip_restarted()`), and the wash must leave its line (the paints of `splash` do not go through
`display::present`, which is the one that writes `[D][GLASS] flush`). With both, the whole path is read in one go:

```
[I][BOOT] back from a deep sleep, woken by the clock chip: an alarm, nobody in front, the glass is not touched
[I][UI] the glass stays asleep: this run came back for an alarm, and the first page that needs it washes it whole
[I][SPLASH] the whole glass, gc16, 320 ms: paper
[I][UI] the page of alarmtest wakes the glass: washed whole with gc16 before it draws
[I][POWER] the board was asleep 8 min 46 s (21:52 UTC → 22:01 UTC): the cell 4170 → 4170 mV and 97 → 97 %, and 0 mAh gone = 0 mA on average
```

**How to make it sleep and come back in one run**: a script with an app that arms an alarm with `raise` and then `deepsleep`. Time is speeded up
with `--time-scale`, and mind the descent: it costs a few real seconds, that is, at 40× almost two hundred simulated ones are eaten and
the alarm must be beyond that (ten minutes is fine).
## The working disk

**The emulator's disk is the one of its build, `build/disk/emulator`**, and the path reaches it compiled
(`-DLUNOK_DISK_DIR` in `platformio.ini`), that is, two builds do not share a disk and the emulator does not read
what the tests have just written. `/littlefs` is `data/` and nothing else —`/littlefs/res` is `data/res`—, and what an
app writes goes to `data/data/<id>/`, which is state and not code and is therefore in the `.gitignore`.

**The emulator carries all the apps of `apps/`** (8/11, the owner: *"add all the apps to the emulator"*). Until today it
carried one —the launcher, which is the app it starts with and which must be on the disk it reads— and the rest stayed
out, that is, a freshly made emulator showed a grid of one cell (`no apps` on `apps` and `no such app` on
`run`). Now the `emulator` environment says `custom_apps_in_disk = yes` and, since the emulator **has no board**, the filter of
`tools/make_disk.py` puts them all in: **11 folders, 51 files, 398 951 B** measured on 10/11 in `apps/` (about,
calculator, editor, fonts, home_eink, luaperf, reader, shell, timeclock, tz and wipe) and **73 files and 2 098 449 B**
of image according to the line of the same `make_disk` (`build/disk/emulator is 2098449 B in 73 files, 11 apps, linked to
apps/`). They go in **linked** and not copied (`os.symlink`, and the
emulator follows it because it uses `stat()`), that is, **editing an app is seen on the next run without remaking the disk**, and
a new app in `apps/` is there with a `pio run -e emulator` and without touching a single line of configuration. The boards are not
like that and cannot be: their image is the system alone, and the Paper names its seven because 4 MB of
LittleFS do not fit (docs/70).
**And during development the card is the repository itself** (0.118.3, when the image of the boards
stopped carrying apps): `--sd .` puts `apps/` of the root at `/sd/apps` and the emulator runs what is in the
repository without copying anything or remaking the disk —`--flash build/disk/m5-paper-idf --sd .` and the reader starts
the app of the day—. It is the way to test an app on the emulator when the disk that is read is a board's, which carries
no app (`repo install` and a card of its own with `--sd <dir>` are the other two, docs/70).
Besides the disk there are the memories that **are not a volume**, and all of them live in a single directory
(`--state emulator`, by default):

```
emulator/
  nvs/…                 the key-value store (today one file per key)
  rtc.bin               the chip's RTC memory, 7 168 B, binary
  fram.bin              the Paper's FM24C02, 256 B, binary
  clock.bin             the time that the chip remembers: epoch in ms and the PC clock that wrote it
  sd/                   the card, when this directory exists
```

The key-value store **is not inside the disk** because on the board it is not either: the NVS is a
partition of its own and not a file that is seen at `/littlefs`. Its size on the board is given by
`partitions.csv` (16 KB); here it is a tree of files and has no ceiling, and `stats()` says so by returning 0.
**The NVS is flash and always survives**: what one run writes there the next one finds, and since
0.59.0 what is there is also **the network**: `nvs/lunoknet/ssid` is the system's record and
`nvs/wifidrv/pass` plays the part of the driver's blob —on the board the password is inside the driver's
NVS and the record of its own only keeps the name— (docs/50, docs/70). `wifi` after a restart says the
name that was saved, and `wifi forget` erases the name and leaves the blob, which is what
`own_record_erase()` does on the board.

**The other memories are binary files of the exact size of the hardware**, and they are kept between
runs like the memory of a device (`emu/memories.h`):

| File | Size | Whose it is | When it is lost |
|---|---|---|---|
| `rtc.bin` | **7 168 B** | the slow RTC memory of the SoC (docs/50) | with the current: `--persist` keeps it (a restart does not power off the RTC domain) and without the option it is erased on all four models, because a run of the emulator is an unplugged board — the battery behind the clock keeps the time of `clock.bin` and not this memory (0.189.180) |
| `fram.bin` | **256 B** | the Paper's FM24C02 (docs/50) | **never**: a ferroelectric memory is not volatile |
| `clock.bin` | **16 B** | the time that the chip or the battery remembers (docs/60) | when the board has no battery behind the clock and the run does not say `--persist`: then it is not read and the epoch is 0 |

The time **is not inside `rtc.bin`**, because it is not a byte of the chip's memory: it is what a chip with a
button battery counts while the board is dead. The file carries the epoch and the second of the PC at which it was
written, and when reading it the emulator adds the time the board has been unplugged — which is
exactly what the battery does (docs/60).

**The files are created by the emulator itself, and only the ones the model has** (`emu/model.h` is the only list of
what each board carries): an ATOM has `rtc.bin` and, if the run got to know the time, `clock.bin`; a
Paper has `rtc.bin`, `fram.bin`, `clock.bin` and the card. A model without FRAM does not get `fram.bin`, and
`emu::fram()` returns `nullptr` — the same as a board without that chip.

That is, a run of the emulator is a **power cycle**: `emu::power_cycle()` erases the
chip's RTC. With `--persist` the cycle is a **restart** and not a power cycle —the RTC domain
is not powered off— and the RTC is kept on all six models; the NVS and the FRAM never change, because they are
flash and ferrite. **And the battery behind the clock has nothing to do with it** (0.189.180): what the
BM8563 remembers is **the time**, which goes to `clock.bin`, and the RTC RAM is the chip's and dies when the board is
unplugged; that is, the Paper does not keep it between two runs either. It is what makes
the boot able to say where it comes from (`[I][BOOT] a new run` / `the chip restarted` / `comes back from a deep
sleep`), with the four bytes that the kernel leaves at the beginning of `/rtc` (docs/60, docs/70).

**The memory and the clock are two different things**, but both follow the same pattern: the emulator
does not have the BM8563 and what it does is what the chip that is there does. The epoch comes from `--now` when the run
says it; if not, from **the hour of this PC** (`--host-time`, 0.194.x, which the binary starts with): the board begins as
a synchronised one, with the clock of the machine it runs on and with that machine's offset written into the board's own
`cfg/tz` —the key and the text the page of the time zone saves, `+01:00`, and `cfg/dst` off because the offset already
carries the summer time—, so the emulator a person opens says their hour and their zone and not UTC; `--no-host-time`
leaves the board as it was and `--now` rules over both (the hour is pinned and the store left alone). A test builds its
own options and the host is off there: a test whose board changed with the clock of whoever runs it is not a test.
Without any of the three it comes from `clock.bin` when the board has a battery (the Paper, with `source` = `"rtc"`) or
when the run says `--persist` (on the ATOM, with `source` = `"soc"`, which is the SoC's counter that survives a
restart); and if there is none of those either, it is **0** and `source` is `"none"`, which is a board that nobody
has set (docs/60). The content of `/rtc`, which an app can read and write, is the chip's memory and not the battery's: it only
survives with `--persist` (0.189.180).

**And the emulator's time server says the time of this PC** (0.189.142): `net.ntp` and `ntp` of the prompt end in a
fake `ntp_synced`, and until here it answered **a fixed epoch** —1 700 000 000, the fourteenth of November 2023, the anchor of the
Paper project—, that is, a person pressed Sync on the time zone page and read *"tz: synced 2023-11-14
22:13"* with their clock at 2026. Now it answers the machine's system clock (`system_clock`, not the counter that does not
jump), and **`--now` still rules**: a run that says which day it is tells the server too, because a board and a server that
do not agree are two times on the same glass (the same rule as `--battery-mv` ruling over the machine's cell).

**The card is put there by the emulator itself if the model has a slot**: a Paper starts with `emulator/sd` created, that
is, `/sd` is there and so are the mount and the `sd` capability, like on the real board. An ATOM or a
Matrix have no slot and get nothing; and if the directory is erased, the slot is left empty and `/sd`
disappears, which is the case of a card taken out (docs/70). `--sd <dir>` changes the directory (and it is also
created there). With the card in, `cfg auto` saves the settings there, and that is what makes the way of the
card testable whole on the PC. **The emulator build fills `emulator/sd/decks/` with the Card Kingdom decks** from
`apps/card_kingdom/res/decks/`, replacing each deck folder and leaving any other folder on the card alone; their
`source/` and `prompt/` folders are not copied (docs/41, docs/70).

**And the apps of this emulator are the disk's, once** (8/11, and on 10/11 it had them on the card too —until
the owner threw them out on 11/11: *"take the apps out of the SD for now"*—). The flash disk carries them
(`custom_apps_in_disk = yes`, linked to `apps/`), and the card of the slot is a directory of this machine that nobody
fills through the build: whatever is there, is there —an app from `repo install`, `cfg/`, `http/`, `fonts/`—. **The result is
`apps` with eleven names and the launcher with ten cells** —it does not list itself—; when the card carried them too,
they were twenty-two names, each app twice with the `*` and the word `[card]` on the card's one
(`*about  About-SD  [card]`), and the launcher had twenty-one cells on two pages. The door knows how to show both
sides; what it must not do is invent one.

**The battery on the emulator comes from outside, and it comes by itself**: on the board it is a divider connected to a pin, and here there is no
ADC; what there is is **this machine's `%`** (`/sys/class/power_supply/*/capacity`), which a model with an
indicator lends itself at boot without anybody asking for it and which goes through the cell curve of the
Paper. A machine without a battery (a desktop) leaves the cell at **its nominal charge, 3 700 mV**, and says
so; `--battery-mv` puts whatever number you want there and rules over the loan.

An emulator that wants its own disk (a test, a data set) says `--flash <dir>` and puts the volume
there. `tools/sync_emulator.sh` and the **lunokOS: seed emulator disk** task keep working for
that case, but with the real disk (`data/`) they are no longer needed.

The space is also the board's. `fs.space('/sd')` says **16 GB** (what is really left on the
PC's disk is the free space, and what is missing is shown as used), and `fs.space('/littlefs')` or `/data`
say the model's partition (`Model::disk_bytes`) with what the files add up to as used. Measured
on the Atom on 31/10: `/data littlefs rw  915701 of 917504 B free` (1 803 B inside the disk).

It can be edited with any editor. It can be erased to start clean. A small test set can be versioned
inside the repository and the rest left out of git.

To have the apps of a build that carries them, they are copied once:

```
tools/sync_emulator.sh
```

It does the same as `mkdir -p emulator/littlefs && cp -rL build/disk/emulator/apps emulator/littlefs/`, but it
**erases first** `apps/` and `res/` of the emulator's disk: it is a copy, not a merge, and an app taken out of
`apps/` must disappear from here too. There is also the VS Code task **lunokOS: seed emulator disk**.
**The emulator's disk has none, of `apps/`** (0.88.2), that is, with the default disk this script puts no
app there and says so.

**Why this is worth remembering** (only for an emulator that copies its disk, `--flash emulator/littlefs`):
editing an app in `apps/` **changes nothing** in that copy; what runs is the working disk.
With the build's disk —the default path, `build/disk/emulator`— that does not happen, because its
apps are links to the repository.

## One single output, and in order

The kernel writes its lines with `printf` and the console with `IConsole::write`. On the board both
come out through the same UART, that is, the order is the order in which they were written; on the emulator they are two different
streams and the boot lines came out **after the prompt** and after what an app had written (measured on 1/11). The emulator's
console drains `stdout` before writing, and so what is seen is the
same as what a person with the board plugged in would see (docs/85).

## Virtual time

The wall clock and the monotonic one move fast when there is `--time-scale`, but **the system does not
know**: the queue of alarms, the sleep and the turns behave the same.

- `--time-scale 1000` with an alarm at 6:00 the next day: it is seen to fire in less than two
  minutes of wall clock.
- `--now` fixes the boot, which is what makes a test reproducible. Without `--now` the
  wall clock is **0** and says it has none, which is the case of the board before anybody sets
  the time (docs/60).
- Hardware timers do not exist: the PC's clock is enough.

## Batch mode

`--script guio.txt` reads commands like those of the prompt (`run epub`, `ls /apps`, `alarms`…) and, on
finishing, exits with a code:

| Code | It means |
|---|---|
| `0` | Everything has gone well |
| `1` | A command has failed, an app has died or has exited with a code other than zero, or a line has not finished inside the limit |
| `2` | The arguments are not understood |

There is no other code: a command or an app that fails makes **1**, and there is no `3` in the binary. The
check is the same one the shell does with a person: `luabind::failed()` and the app's exit code, and a line that does not finish in **60 s** is also a `1`.

That is what the tests of the "app" level use: a script, a test app and an exit code.
No comparing text by eye.
## The window: looking at the glass instead of guessing it (1/11)

Without a window, the emulator's glass is a buffer that only the tests see. With **`--gui`** the same
buffer is copied to an **SDL2** window —or X11, if the build has no SDL2— every time the panel is painted
—it asks for the `MemorySurface`'s counter of paints, that is, a turn without a paint does not cost even
one conversion— and what the app has drawn is seen:

```
$ .pio/build/emulator/program --board m5stack-paper --gui --script guio.txt
gui: the page 540x960 is in a window at half, one pixel of the window is 2 of the page
```

- **The window is SDL2 and has X11 as a fallback**: the code lives behind `-DLUNOK_GUI_SDL` or
  `-DLUNOK_GUI_X11`, and `tools/select_gui.py` chooses the first one it finds. With SDL2 the same window
  works on X11, Wayland, macOS and Windows; Xlib is still the way of the POSIX machines that do not
  have SDL2. It can be forced with `LUNOK_GUI=sdl`, `LUNOK_GUI=x11` or `LUNOK_GUI=none`; for a copy of
  SDL2 that `pkg-config` does not know, `SDL2_CFLAGS` and `SDL2_LIBS`. The selector looks at `sdl2-config`, then
  `pkg-config` and, if they are not there, at these two variables. Without either of them, the emulator builds and runs
  the same, saying that it has no window. On Debian/Ubuntu the development dependency is `libsdl2-dev`; on
  macOS, `brew install sdl2`; on Windows, an SDL2 with `sdl2-config` in the `PATH` (MSYS2) or the two paths and
  the two libraries in `SDL2_CFLAGS`/`SDL2_LIBS`.
- **The geometry does not depend on the backend**: the paper's colours, `gui_expand`, `gui_page_point`, the scale
  that fits and the geometry of the keys live in `gui_common.cpp`, and the backend only opens the window,
  draws and translates the events. The tests of `test_ui` prove the part that does not need a
  screen. `pio test` links neither SDL2 nor X11: it builds the empty backend of `gui_none.cpp`.
- **What is still POSIX**: the console (`termios`/`select`) and the disk (`dirent`/`statvfs`) are not
  portable yet; SDL is only the window. The next phase is the common host layer for
  console, files, clock and battery, with a Win32 implementation besides the POSIX one. Until it is
  there, the emulator runs whole on Linux and macOS, and on Windows only when these pieces have been
  ported there.
- **The window shows the page, not the glass lying down**: the `MemorySurface` lives in the frame in which the app
  draws (540 × 960 with the factory page), and the window does the same. The physical glass is 960 × 540 and
  the rotation is the conductor's business; if the rotation changes the frame of the page, **the window is opened again with
  the new frame** instead of staying with the last frame (2/11).
- **And it shows what the glass shows, not what was painted** (`shown_bits()`): with the ink model,
  the ghost of a `du` and the grain are seen there, which is exactly what a person would have in their hands. With
  `--no-ink` the two buffers are the same and the window shows the clean paint.
- **The scale is chosen by the window, and it says so**: the window manager does not give a page of 960 points
  of height, and a page cut by the frame is worse than a whole page at half. The window
  takes **the smallest whole scale that fits** (1 to 4, with a margin for the manager's bar) and says it on
  the first line: on this machine, 540 × 960 end up as **270 × 480** and each pixel of the window is
  a block of 2 × 2 of the page. **`--gui-scale <1..4>` forces a concrete scale** —`2` is the page at
  half— even if the screen leaves it whole, and the window says so all the same. The step from four bits
  to pixel and the scale are the pure function (`emu::gui_expand`) and the choice is too (`emu::gui_fit_scale`),
  both with a test in `test_ui`, because it is the part that can be tested without a screen.
- **The test window is not the user's** (2/11): with the X11 backend, `--gui` needs a
  `DISPLAY` —Wayland has its `WAYLAND_DISPLAY` and SDL2 chooses it by itself—, and what a test receives must be
  **an X of the test's own**, not the one of the person working. The short way is `xvfb-run`, which lights
  a virtual X, points `DISPLAY` at it and closes it on exit:

  ```sh
  xvfb-run -a -s "-screen 0 800x600x24" ./.pio/build/emulator/program \
    --board m5stack-paper --gui --run editor
  ```

  For a session with captures or clicks, `Xvfb :99` is lit separately and the emulator is run there with
  `DISPLAY=:99`; that way the user's mouse does not move, the focus is not stolen and no window is opened on their side.
  The size of the virtual screen decides the automatic scale (800x600 leaves the page at half;
  1920x1080 leaves it whole), that is, a graphical test must fix the size it wants or pass
  `--gui-scale`. `pio test` opens no window: it links neither SDL2 nor X11.
- **A rotation of the page opens the window again** (2/11): if `ui.rotation` changes the frame of the glass,
  `gui_show` closes the window and opens it with the new page —the keys and the requested scale do not change— and
  the rotated page takes again the scale that fits. What is not done is leaving the last frame frozen on
  the screen while the glass is already another rectangle (docs/30, docs/85). **And the rotation travels with the
  page** (0.190.283): `gui_show` receives the degrees so that the mouse can undo them, and there is no need to ask the kernel
  anything.
- **Closing the window ends the run**, like three ESC.
- **The mouse is a finger** (0.32.0): the window is the glass and this board's glass is touched. Pressing the
  left button is the finger going down **on the page pixel** that is under the pointer, moving it with the button
  pressed is the finger moving and letting it go is the finger going up (`emu::Gt911Panel`, the same chip the
  tests read). With scale 2, the window's pixel is a block of 2 × 2 of the page and the finger
  falls **in the middle of the block** (`emu::gui_page_point`, with a test in `test_ui`); a pointer outside the page
  sticks to the border.
  Without `--touch` nothing is sent there.
  **And with the glass rotated the mouse gets there all the same** (0.190.283): the model's chip counts in the frame of the
  panel —540x960, the one of `emu::Gt911Panel`, always— and the landscape page is another rectangle, that is,
  the point of the pointer, which is the page's, walks backwards the quarter turn that the kernel applies to the finger
  (`gui_page_turn` and `gui_chip_point`, the four corners copied from `kernel::orientation::turn` because
  the HAL is below the kernel). Until 0.190.282 a page of 960x540 let go of the click with a line
  —*"the page is 960x540 and the touch panel counts in 540x960"*— and since then the finger falls on the key
  that is pointed at: measured with the landscape keyboard of `btkbd` in the window, three keys of the band and
  the <enter> that empties the box. **What the mouse cannot do is a two-finger pinch**: that is the test's or the script's job.
  **A click is a finger and not a frame**: the chip scans every ten milliseconds and whoever is not there in one scan is not
  there anywhere, that is, the emulator keeps the touch until a read takes it away and the kernel's queue
  is shortened to twenty milliseconds with the window open (0.83.0). Measured on the bench, twelve clicks of 90 ms
  on the same key of the keyboard: **one letter before the three fixes and ten now**, with a key
  pressed for 1.8 s that writes **one** letter and not a burst. The two missing are clicks that enter together
  into the panel while a write of the glass holds the thread (docs/90).
- **The window is a board and not a blank sheet** (0.35.0): the page is the panel and it is light; everything that is not
  the page —the strip of the keys and what is left of the window— is painted with the **dark grey of the case**,
  and the buttons are grey with light text. A button **pressed is painted with the colour of the paper**, that is, a
  click has an answer that is seen; and with `--verbose` each key leaves a line (`gui: key 0 (Centre) down` and
  its `up`), which is what distinguishes a button that does nothing from a button that nobody has pressed.
- **The keys, in the same window** (0.33.0 → 0.34.2): the glass on the screen does not let the dial be pressed, and
  the strip of keys asked for a key that nobody could give. Now there is **one button per key of the model** inside the
  glass's window, placed **where the descriptor of the input says**: `IInput::face()` gives the face of the
  key and `IInput::spot()` its position, and the emulator makes **a column on that side** —the dial of the
  Paper is on the **right** face, with `Spot::kUp` at the top and `Spot::kDown` at the bottom (docs/50)— or a **row below the
  page** when the key is on the top face, like the one of an ATOM. It is **the same window as the glass**: the
  page is painted on the side the keys leave free and there is nothing to place nor two things to look at;
  a board without glass has the keys and the light (0.179.17, the bullet below).
  Pressing is `press_key(key, true)` and letting go `press_key(key, false)` —the way of the test and of the script— and
  the button is painted full while it is pressed, because a key that goes down and up without saying anything is not checked
  by eye. **A click on a button is a key and a click on the page is a finger**, and it is the position of the pointer that
  says it. The buttons are measured in window pixels and not page ones, that is, they will not shrink with
  the scale; **the gaps between buttons press nothing** and the map from click to key (`emu::gui_key_at`) has a test
  in `test_ui`.
- **The sign of a key is a drawing** (0.85.1): the three of the dial said `Up`, `Centre` and `Down` with the
  table of the bar, and a word inside an eighty-pixel button makes the window look like a form.
  Now `gui_key_icon` gives the sign as **runs of one pixel** —an arrow up, a **filled circle** and an
  arrow down— and SDL and X11 paint it the same, that is, the drawing and the map of the click come out of the
  same house. A board of **a single key** has no sign: there the button is the whole side and the word
  stays. And the buttons are **forty by forty with six of gap** (they were eighty by
  fifty-four with eight): what is needed with a mouse is that the column does not eat the page.
- **The lights of the board, in the window** (0.179.17, the owner: *"the atom matrix and the atom lite emulator have to have
  the LEDs corresponding to their emulator window (they already have the button) the way it is done with the m5paper"*). An ATOM
  Lite is **one** WS2812 and a Matrix **twenty-five** in five by five, and the window showed them the button and nothing else: the
  face of the board was half. Now the window has **three parts** —the glass, the strip of lights and the keys— and the strip is
  **below the page and above the row of keys**, which is the order of the board's face: the panel at the top and the button
  below. A board without glass (ATOM, Matrix, T-Koala) has it at the very top, and one without any light (the Paper) has none.
  - **Five per row and as many rows as needed**: twenty-five is the Matrix's square and one is a single dot, both
    with the same dot size (twelve window pixels, four of gap and six of margin), that is, the light of a
    Lite does not shrink with the page because there is no page. The geometry is **pure** (`emu::gui_lights_height`,
    `gui_lights_width` and `emu::gui_light_place`) and has a test in `test_ui`;
  - **the colour is the one of the frame that the strip has caught**, not the one the kernel is animating: `FakeLed::show()` is the one that
    sends it to the window, just as the glass is only copied when the panel paints something;
  - **and the window is a photo of the panel in the dark, with the board's ceiling as the exposure** (0.179.20): the
    ceiling of the Matrix is **twenty**, and painting the byte as it arrives made the strongest light that that board can give
    —(20, 20, 0)— **darker** than the grey of a light that is off —#242424, thirty-six—, that is, the five by five
    came out as a grid of holes and not as a panel lit up (the owner: *"I don't see that the rainbow app works"*). What
    the window paints is `v * 255 / led_max()`, that is the light at the very top of the board as a whole colour, and a light
    that is off is **#0A0A0A**, darker than the ceiling. **The number that a test reads does not change**: `emu::led_pixel` returns
    what the strip received —(20, 0, 0) for a `led ff0000`— because a window is a photo and not a measurement;
  - **and what the window does not claim to be** is the physical map of the chip: it numbers the lights **row by row from top to
    left**, which is the number that `led.pixel` takes (docs/30). The emulator has the same channel ceiling as the board
    —twenty— and that is why a `led ff0000` at the Matrix prompt is a red of (20, 0, 0) here too;
  - **a board of only lights has a window**: the rule that opened the window looked at the keys, and the T-Koala —no
    key, one green LED— had none and its light was not seen anywhere. Now the window is what the board has: the
    glass, the lights, the keys, and whatever combination (found in the window, on 12/11).
  - **and to look at it there is an app**: `apps/rainbow` is the Matrix's rainbow (0.179.18, docs/40) and the short way
    to have the panel lit in the window is `--board m5stack-atom-matrix --gui --run rainbow`, or `--board
    m5stack-atom` to see the same field on a single light. On the Matrix the app is already **in the board's image**
    (`custom_apps = rainbow`, 0.179.19, docs/70) and on the PC it is on the disk the emulator opens, with all the others; the Lite
    receives it with `repo install` or with the same `custom_apps` in its environment.
  - **a mouse click lasts at least one turn** (0.179.21): the keys are sampled once per turn and the mouse goes down and
    up inside the same pump of the queue —a quick click, and the one of a script is instant—, that is, the window gives it
    **forty milliseconds** of descent (`kClickHoldMs`) before letting it go, and the pump is the one that applies it.
    It is the window's business and not the band's: a test fixes the level it wants and no floor is imposed on it. Measured in the
    window: an instant click reaches the app in **118 ms** —forty of the floor, forty of the app's frame, the rest
    of the window and of the model— and a held press in **26 ms**.
  - **and one thing that the suite's case taught**: `emu::advance_ms` moves **the board's** clock —the one that
    `led` and the alarms read— and `sys.time_ms` is `pal::system().millis()`, which on the PC is the machine's real
    counter. An app that counts milliseconds is made to advance **with turns** (a turn is a millisecond) and not with
    `advance_ms`, which moves a clock it does not read.

- **What is not seen there**: the **time** of the ink, which is only noticed because the window waits and the
  prompt does not come back —the number is read with `stats` or by painting a whole page, not by eye—, and the movement of the
  pigment inside each moment (the window shows white, black and the image, not the steps in between). That is
  why the window is good for **seeing what an app draws**, and what is seen by eye is still the one of
  the board (docs/95).

## The ink of the glass: the page that nobody has seen (1/11)

An e-ink panel does not light pixels: it moves pigment. What was there **does not disappear in one paint**, and
only the qualities that clean (`gc16` and company) bring the page back. The emulator simulates it with a table and
a mix of integers (`lib/hal_emulator/src/emu_ink.cpp`):

| Quality | How long it takes | What it leaves | Blinks |
|---|---|---|---|
| `gc16` | **450 ms** | nothing: it cleans, and the dirt of the pixel goes back to zero | **four** (black, white, black, white) |
| `gl16` | **450 ms** | nothing: it cleans | **two** (black, white) |
| `glr16`, `gld16` | **450 ms** | **a sixteenth** of what was there, and neither dirt nor grain of its own: they do not blink and, for that very reason, they do not bring the page back | none |
| `du` | **120 ms** | **an eighth** of what was there (two sixteenths), and it leaves a dot of dirt | none |
| `du4` | 120 ms | **four sixteenths**, and twice the dirt | none |
| `a2` | 290 ms | nothing: it lands on the level, and the dirt goes back to zero | **two** (white, black) |
| `init` | 2000 ms | everything, and the dirt of the whole panel | **four** |

- **The trace is what was there and not a haze**: what is left is a part of the path that the pixel should
  have made, that is, **the ghost of a page of sixteen levels is that page with less
  contrast** —the dark still dark, the light still light— and the one of a flat page is a flat page a little
  grey. It is what is seen on the glass: a redrawn photo leaves the photo, and redrawn text leaves the text.
  The test that separates it is `test_the_trace_of_a_rich_page_is_richer_than_a_flat_one`: a step of sixteen
  levels painted with `du` leaves **two levels** of travel on the bands, and the same paint over a
  flat page leaves **zero**.
- **The dirt accumulates, has a ceiling and is not earned by painting the same thing** (0.200.59, the owner: *"the emulator exaggerates the
  dirt a lot"*): each quick paint adds a sixteenth of dirt to a pixel that **has moved** —a paint that writes the level the
  pixel already shows moves no pigment and leaves nothing, that is, a box repainted four times with the same
  paper did not accumulate four sixteenths of darkness for nothing—, and the pixel keeps at most **four**. That dirt counts
  **one sixteenth for every four of dirt** (`dirt >> 2`) in the trace of one pass and no quick pass keeps more than
  **eight**. Until 11/12 it counted **three sixteenths** of eight possible and could keep **ten** of sixteen —more than half
  the panel, which is no quick pass—, and it was what made the emulator show a page much dirtier than this
  glass is (the owner: *"the refresh of the ink panel exaggerates the redraws and the dirt too much. It has to be realistic"*).
  **It does not freeze**: a page that stays still is not a page, and what the glass does is get dirty; a `gc16`
  brings the dirt back to zero.- **Not blinking has a price, and it is what the system pays** (0.88.18): `glr16` and `gld16` are the
  qualities with which an app presents its page, with which the bar repaints a box of the time and with
  which the band of the keyboard is washed —**because they do not blink**, which is the rule of this project—, and a
  waveform that does not blink does not recover the page either: it lands near the level and not on the level.
  It leaves **a sixteenth** of what was there —lighter than a `du` and much darker than a `gc16`— and it adds
  neither dirt nor grain of its own: the dirt it shows is the one a quick pass left, and only a blink takes it
  away. **Until 0.88.18 the emulator said the opposite** ("they clean without deafening the page") and that made
  free, here, the only decision the system takes everywhere: a page that never gets dirty.
  The test that separates it is `test_a_gld16_leaves_a_trace_and_a_gc16_takes_it_away`.- **The grain**: **two out of every thousand** pixels of a paint of `du` do not reach the level they were asked
(for five out of every thousand with `du4`), and **one out of every four times the failure is of two levels** and not of one. The quality of every day
has none.
The pixel stays there until something cleans the area. It is deterministic —a hash of the place and not a
`random`— because a page that changes on every throw cannot be tested.
- **And the quick pass keeps less** (30/12/2026, the owner: *«la pantalla emulada d'eink deixa massa rastre. Exagera els
  efectes»*): the `du` kept five sixteenths of what it found, so a new black over paper landed grey and the blink of a
  cursor left its block showing; today it keeps **two** and the `du4` **four**, the grain goes down with them, and the
  quality of every day (`gld16`, `glr16`) adds neither dirt nor grain of its own. **And a mode that cleans does not see
  the dirt**: `ink_blend` returns the level asked for as soon as `keep_of_16` is zero, before the dirt is summed in, so
  `gc16`, `gl16` and `a2` land on the level however dirty the pixel was (docs/85).
- **And the paint takes its time**: `idle()` does not say yes until the emulator's clock passes the bus
  of the region **and** the duration of the quality, that is, a whole page on the emulator gives the number of the board
  (see the bus, below).
- **The colour is the paper's and not a screen's**: level 15 is `#EFEADC` (warm paper), 0 is
  `#1A1B18` (the darkest ink that the pigment reaches) and the fourteen in the middle are the straight line between the two.
  The panel has no colour and the window invents none.
- **The blink, in phases and in its time**: the first two thirds of the paint are the **blinks**
  of the quality —four on the `gc16`, two on the `gl16` and on the `a2`, none on the `du`— and the last third is **the image
  arriving**, in **two** visible spans that go from the level of the last blink to the one the paint asked for. They were six
  until 11/12, and six slowed-down steps are a redraw that anybody looks at: half a metre from the glass what is seen is the
  blink and the page, and that is it.
  `step_ink()` is what moves it, and both things that look at the glass ask for it: `idle()` —an app that
  waits for the ink waits for the blink and the arrival— and the window, which is why it redraws when the
  counter of blinks changes (`ink_steps()`) and not only when the counter of paints changes. A blink that is not
  drawn is not a blink. **And the qualities that do not blink say it with the time**: a `du` does not
  change the page until its 120 ms have passed, because the ink is not there before. The blinks and
  the times are the manufacturer's sheet's and not this unit's: on the board, `a2` was measured as painting
  nothing (docs/95, E-7), that is, here the emulator is more optimistic than the glass somebody has in their hands.
- **The glass works while the driver waits** (0.64.0). A paint has its caller stopped **more than a
  second** —the bus of the whole page, and the ink— and the panel does not stop: the controller keeps doing
  the blinks of the region it has been given. The emulator drew the window **once per turn**, and a turn
  is a paint, that is, it swallowed exactly what the window had to show: between the page
  before and the one after there was no frame (found in the window, 4/11: a page with images went from
  the shell's page to the image without a black). From here on `MemorySurface::wait_and_pump()` splits
  every wait of the glass —the `wait_paint` of the previous paint and the sending over the bus— into spans of
  **10 ms** and calls the window's *pump* between span and span, which is `pump_gui` and the same
  `step_ink()` as always. With a recording at 25 frames per second of a text page at `--gui`: **two
  black frames, two white ones, two black ones, two white ones** and then the two spans of the arrival
  —which are the 450 ms of the `gc16`—, and the window answers the keyboard the whole time. The model changes no
  number: only who looks and when.
### The bus, which is not the ink and is paid too (1/11)

Between the app and the ink there is the cable. The driver sends **the region that changes** to the controller before
asking it to paint (`It8951::flush`), and that sending has two prices: the bytes and the rows.

| Part | How much it costs | Where it comes from |
|---|---|---|
| One byte | **0.8 µs** | the driver's bus, **10 MHz** (`kSpiHz`): four bits per pixel, that is two pixels per byte |
| One row | **100 µs** | **counted by the driver** (15/11, docs/95 E-11): with the microseconds taken around each transaction, a page of 540 rows of 480 bytes spent **282 ms** with one row per transaction and **229 ms** in bursts, that is, the transaction costs **about one hundred microseconds** and not the millisecond that had been inferred on 1/11 (a whole page of text of 1 985 ms minus the ink and the cable). The inference was **ten times** what it is |

- **The whole page, with the 48-row bar, is 360 ms of bus**: **912 rows** of 270 bytes at
  0.8 µs plus the 912 transactions of one hundred microseconds (the view of an app is 540 × 892 since 0.190.287,
  since the bottom strip takes twenty of it). The bar of the sixteen
  levels, 37 ms. With the ink (120 of the `du` and 450 of the `gc16`), a whole page of text gives **902 ms in the model**.
  **The measurement of 1/11** —with the 28-row bar, 1 970 ms on the emulator and 1 985 ms on the board— fitted with
  a row of 1 100 µs because the row was **an inference**; on 15/11 the driver counted it and it is one hundred
  microseconds, that is, those two numbers were **false from top to bottom** (docs/95, E-7 and E-11).
- **And what a whole page prints on the emulator is larger, and with reason**: **around 2 840 ms** on 3/11 with the bar of
  48 rows, because the **system bar** is repainted with `gc16` while the app waits for the ink and
  the app's `ui.idle()` waits for that ink too. `stats` counts **five `glass.flush`**: the `du` of
  the page and four `gc16` —the one of the scale and those of the bar that is repainted. It is what the board does when
  the bar changes; in the measurement of 1/11 the bar did not move and that is why it is not there.
- **And a paint waits for the previous one**: a `present` of two qualities is **two paints**, and the second sends
  nothing until the first has finished its ink (`wait_paint`, docs/50). It is what makes the page the
  **sum** —1 200 of bus of the `du`, 120 of its ink, 157 of bus of the `gc16` and 450 of its own— and not
  a race between two things that on the glass go one at a time.
- **And the bus stops the kernel, as on the board**: the emulator does the wait inside `flush` with `pal::delay_us`
  —`std::this_thread::sleep_for` on the PC— and the thread does not advance, which is what happens while the bus is
  busy. It is the same criterion as the serial port at 115 200 baud and as the reads of the disk: the cost
  is paid there, it is not saved in a number.
- **And the app's code costs too** (0.29.0): the board runs each instruction of the interpreter at
those milliseconds, and the PC at a gigahertz, that is, a loop that on the glass lasts a second here lasts
a millisecond. The interpreter's hook counts **two thousand** and pays the price
(`--lua-cpu`, **60 ns** at 160 MHz, divided by the simulated frequency) when the sum goes over half
a millisecond, and what is left is paid at the end of the turn; with that, `lua.own` and `lua.run` of `stats` give
the same order of number on the board and on the emulator. It is the number of the model and not a measurement: it is taken on the
board with a loop and the `lua.own` row (docs/95).
- **And the turn costs too** (0.58.0, 0.60.0): a turn of the kernel is **1 ms** on the board —FreeRTOS, the
drivers and the round of the loop— and **0.15 ms** on the PC, and the difference is paid **after every
turn** (`kTurnOverheadUs` = 850 µs, `--no-delay` takes it away). And **a deadline is dispatched on the next
turn**: when the wait ends, the emulator still pays the turn that the board takes to resume the task
(`kDispatchUs` = 1 000 µs), which is the extra millisecond that makes a hundred waits of 1 ms cost 199 ms
on the board and 115 on the PC (docs/75). The instruction of the Xtensa is not modelled: the **turn** is modelled.
Measured on 3/11: 1 000 waits of 1 ms take **2 107 ms** on the emulator with the model on and **1 064 ms**
with `--no-delay`, against the **1 990 ms** of the board: **+5 %**, which is the wake-up resolution
of this PC and not a decision.
- **That is why a page on the emulator is noticed**: with `--gui`, a paint of a whole page has the caller still
for more than a second. It is not a fault of the window: it is what the board does. And since 0.64.0 the window
**does not stay still there**: the glass walks its ink during the wait and the blinks are seen.

**`--no-ink`** removes the model and leaves the usual glass: instant and exact paint **and no sending**
(a glass that changes pixels has nothing to send). It is what the tests use —which must not pay half
a megabyte of buffers, half a second of ink or a second of bus per page— and it is what is left if somebody wants
to compare the drawing with the one from before.

**How much these two buffers cost**: the model keeps *what the glass shows* and *the dirt of each
pixel*, four bits each, that is **259 200 B per buffer** on the factory page —**518 400 B for the
two—**. It is PC memory and not the board's, but it is the reason why **the model is born off in the
tests**: `set_ink(true)` is what a test says when it wants to look at the ink, and the rest do not pay the half
megabyte nor the half second of a page.

**What is still not the panel**: the ink moves **in phases and not in a continuous curve** —four
blinks and two spans of arrival are six frames, not the real slope of a pigment—, the cost of a row
is **a measurement since 15/11** (282 ms against 229 for the same 540 rows, that is one hundred microseconds per
transaction) but it is not broken down: it is known how much it costs, not why it costs that, and the
times of the ink are the manufacturer's sheet's and have not been seen on this unit. Everything that is model is
in one file (`emu_ink.cpp`), so that one day on the board it can be changed (docs/95).

## The fonts: a text file, and nothing more (1/11, 0.36.0)

The system's text had a single font —5 × 7, capitals only, 295 bytes of table in the flash— and now
**a face is something that can be loaded**: `ui.load_font('/res/fonts/whatever.lfont')`. The format is
plain text, one glyph per block and `#` for ink, that is, it is written with any editor and the system carries
no decoder.

```
; a lunok font, one glyph per block
lunok-font 1
width 3
height 5
gap 1
char 48
###
#.#
#.#
#.#
###
```

| Directive | What it says |
|---|---|
| `lunok-font 1` | The first thing of the file, once. Another version is refused |
| `width <1..16>` | Columns of a glyph. It must be before the first `char` |
| `height <1..16>` | Rows of a glyph, and the lines that are read after each `char` |
| `gap <0..4>` | Blank columns between two glyphs |
| `char <code>` | The code that the following `height` lines draw, **in order and without gaps** |

- **A file that is not a face is refused with the reason**, and the reason is what the app must show to whoever has
  written it: `not a lunok font`, `width is one to sixteen`, `height is one to sixteen`, `a glyph has fewer
  rows than the face is tall`, `the glyphs of a face come in order`, `a face with no glyph`. A line that
  is not a directive is not ignored either: a typo in a file is a face that does not work and that must be
  said.
- **A face can be partial**: a code that is not there is a hole and the line advances all the same, so a
  face of ten digits is legal and the text around it does not shift.
- **What it costs**: `96 × 16 × 2 = 3 072` bytes per face —since 0.55.0 the cell is sixteen by sixteen
  with two bytes per row—, asked of the extra memory and counted in the app's budget (docs/75), plus the
  text of the file while it is read (the block is returned at once). The face goes back when the app does
  `font:release()` or when the app ends, and a canvas that was using it goes back to the system font
  instead of reading a block that is no longer there.
- **And a face can be made from a real font**: `tools/ttf_to_lfont.py` converts a `.ttf` into an `.lfont`
  at a chosen size (Pillow, the glyph centred in the cell because the table is of fixed width, the stroke optional)
  and refuses what does not fit in sixteen; it is what the reader loads with the face that the book carries (docs/30). And an app can also load the
  whole `.ttf`: a page of buttons does it with Lato Black at 24 px and the kernel draws the outlines, which is the
  way that has no bitmap table (docs/30).
- **And a face can carry the accents** (7/11, 0.127.0): `tools/ttf_latin1.py` trims a `.ttf` to Latin-1 and
  **writes the glyphs that are made of pieces**, which is the half that is not seen. The system's reader reads
  a glyph as a list of contours and refuses a glyph assembled from pieces, and half of Europe's fonts write
  `é` as the `e` and the accent with an offset: the file only trimmed gave the right width and **no ink**.
  The tool walks the pieces (`DecomposingRecordingPen`) and writes them again as a drawing (`TTGlyphPen`), and
  takes the hints out because this reader never runs an instruction of a glyph. Measured on the face of the book:
  232 glyphs, 55 flattened, the largest of 85 points and 5 contours, **23 856 B**. The same order with `--set ascii`
  makes the faces of the system as they are now, and what the test measures is the case
  `test_a_latin1_face_draws_the_accented_letters` of `test_font`.
- **And it is looked at in a page**: the system font and a loaded face on the same page, with what each face says
  about itself and the width of a line on the console, and all the
  glyphs of the system inside their cell, which is what says whether the bits fall where they should. Both go with
  `--display` (or `--gui`) and end by themselves.
- **What is not there**: neither kerning, nor a table below `0x20` or above `0x7F` **in a face of
  bits**. A face of bits is a bitmap and a text file describes it whole; a face of **outlines**
  (`.ttf`) is the other way, the kernel draws it at the size asked for and **it carries the codes the
  file carries** (since 0.127.0 all its bytes are asked, not only ASCII; docs/30).

## The touch: a finger that costs what it costs (1/11)

The emulator's glass had eyes and no fingers. **The panel belongs to the model** (`Model::touch`): a Paper of the emulator carries
its **GT911** from the moment it starts, and what is simulated is not "where the finger is" but the chip: on this board what
squeezes an app is what is between the finger and the data sheet
(`lib/hal_emulator/src/emu_gt911.cpp`, docs/50). With `--no-touch` **the panel is not there**: `IPlatform::touch()` answers
`nullptr` and the kernel does not have the `touch` capability nor does it ever read it, which is the case of a test that is not about touch
—the same as a board without the chip, and not a chip that keeps quiet— (docs/50, docs/85).

| What | The emulator | Where it comes from |
|---|---|---|
| The frame | **540 × 960**, and it is the page's: a finger at (100, 200) is at (100, 152) of the view, below the 48 rows of the bar | the configuration of this unit, measured with four touches on 1/11 (docs/95, E-6) |
| The fingers | **2**, not the five that fit in the frame | `0x804C` = 2 in config 66 of this unit |
| The size of the contact | **28** on the first finger and **30** on the second | the two numbers that the board gave with two fingers (docs/95, E-6) |
| What a read costs | **400 µs** without a finger (the status and nothing else: since 0.174.4 the zero is not written when the chip has no frame), **1 830** with one and **2 550** with two (the status, the frame and the zero): at 100 kHz and nine bits per byte. Measured on the emulator with the 800 µs read from before 0.174.4, `touch.read` gave **935 µs – 1.1 ms**: the wait is `pal::delay_us` (`std::this_thread::sleep_for` on the PC) and the scheduler adds the rest | the physics of the chip's bus (docs/50) |
| The probe of the boot | **~17 ms**, once: the product id and the 186 bytes of configuration, and the line `[I][TOUCH] GT911 at 0x5d, config 66, 540x960, 2 fingers` | the board's driver (docs/50) |
| The time between samples | **10 ms** (`--touch-scan`), and a read can find the frame already taken | the manufacturer's sheet; **the board has not counted it yet** (docs/95, E-6) |

**The real problem, and the reason for simulating it**: the chip **scans by itself and gives the frame once**. The
driver takes it away with a zero in the status register, and a read that arrives inside the same window
finds **nobody** even if there is a finger on top. If what reads goes faster than the glass —a
turn of 20 ms against a chip of 40— half of the reads say that there is nobody, and what must
survive that is the kernel, not the emulator. `--touch-scan 40` is exactly this case, and
`Gt911Panel::missed()` counts the times that the frame was already taken.

**And the kernel does not fall into it any more (0.174.4)**: it asks the chip **once per scan** —whatever
`ITouch::scan_ms()` says, ten milliseconds on this glass— and not once per turn, that is, a run of the
emulator with an app that turns fast leaves `missed()` at zero and the `touch.read` row of `stats` counts
one read per scan and not one per turn. The counter still makes sense: whoever asks the chip by hand
—a test, a probe app— still sees it grow.

- **The fingers are the test's, the script's or the mouse's**, like the keys: `emu::touch_panel()->finger_down(0, 100,
  200)`, `finger_move`, `finger_up`, and with `--gui` the left button of the window does the same on the pixel
  it points at. A point outside the frame is not a finger and is refused; the third finger too.
- **A touch that begins and ends between two reads is still the frame of the last scan** (0.83.0): the
  chip scans by itself and **keeps what it has found** until a read takes it away, and the emulator does the
  same. Without that, the mouse of the window —which lets go of the button in the same turn in which it
  pressed it— never reached the glass: **one out of every eight presses** on the bench, measured with eight clicks of
  90 ms on a key (docs/90). The touch is delivered **once and only once**: the next read says there is no
  one there.
- **`finger_still_down()` says whether the frame is of a finger that is still there** (0.83.0): the kernel asks it and, when
  the answer is that it is not, delivers the touch as a press **and its release at the same time**. It is what makes a finger
  that lies on a key write one letter and a finger that touches and goes away write its own, without counting
  time or guessing anything (docs/50, docs/90).
- **A wait of the kernel's queue is cut at twenty milliseconds when there is a window** (0.83.0,
  `pal::set_wait_slice_ms`): a PC thread sleeps in a `select` over the console until the next deadline
  —six hundred milliseconds in an app that waits—, and the window is only looked at between waits, that is,
  two clicks could enter the panel together and come out as one. The cut is twice the scan period
  of the chip and touches neither the model nor the tests, which leave it at zero.
- **A wait that ends with nothing is a look at the window** (0.190.3, `pal::set_pump`): the cut above makes
  the kernel come back to its turn and its turn is what looks at the window, but there are waits that **do not come back to the kernel** —the ink
  of a paint, which has its own `set_wait_pump`, and **the page of an app that has died**, which waits for its `Dismiss`
  with no time limit (docs/30)—. With the window only being looked at from the turn, that page left the window without
  answering the window manager and the mouse never reached the glass: *"the error is seen in the log and then the emulator
  hangs 'program' is not responding"* (the owner, 18/11). Now the `pop` of an empty host queue does **one look** at what the run
  has registered (`--gui` puts the window there; a run without a window and the whole suite put nothing), and the page asks for it
  too on every round. The answer of the look is the second door of the page: **whoever closes the window wants the run
  to end**, and the run also ends when the page waits —the script of a `--script` stops reading lines and the loop of a
  run without a script goes out—, which otherwise was a run that could only be killed.
- **The window is there from the first moment** (0.174.6): `set_ink`, `gui_open` and the `set_wait_pump` go **before** the curve of the
  boot and of `kernel::boot`, and that is why the panel of the window is white before any line of the system comes out, the splash of the
  boot is seen arriving with its blink and the page of the launcher comes behind. What was seen for a time is the
  opposite: the window opened with the page of the launcher already painted and the twenty lines of paints of the boot went to a
  buffer that was on no screen.
- **What is not there, and must be known**: on the emulator **there is no bus**, that is, the touch shares nothing
  with the clock, the FRAM or the SHT30 and there is no NAK nor any conflict; the chip of the emulator answers
  always on the first try, when on the board the probe had to ask at two addresses (docs/50); and the frame
  it gives is the one of less than `--touch-scan` ms ago and not that of a concrete scan.
- **What the board still has to say**: the **sample rate** (counting frames with the finger, docs/95
  E-6) and **the cost of a read**, which on the emulator is the physics of the bus and which `stats` already counts in the
  `touch.read` row on both sides.

## The times of the emulator, and the switch that turns them off (1/11)

A run of the emulator **pays the same time as the board**, because an app that here goes well and there goes badly
is of no use: the disk (**819 µs** per block of 4 KB of flash and **45 ms** of erasing for each sector that
is written, 410 µs per sector of card, **90 µs per byte** of FRAM), the **serial port** (86.8 µs per byte
at 115 200), the **ink** (0.8 µs per byte and 100 µs per row, and the quality of each paint) and the
**touch** (400 µs per read without a finger, 1 830 with one and 2 550 with two, and one read per scan since 0.174.4). **Everything is a single
switch** (`Options::delays`), because a run either pays the time of the hardware or is a test, and whoever
pays half of it measures nothing:

| How it is started | The times | What for |
|---|---|---|
| **the binary, by default** | **they are paid** | looking at what a board costs: a whole page says **around 2 840 ms** of paint (3/11, 48-row bar) |
| **`--gui`** | **they are paid, and the ink is mandatory** | a window is for seeing what a board costs; `--gui --no-ink` when there is glass is refused, with a line that says why. **`--no-delay` is not refused**: the window stays and only the waits go. **Except `android-device`**, which is the phone: there the window is the only thing a person has and the times and the ink are not paid (docs/85) |
| **`--no-delay`** | **no wait** | a script or a measurement that is not about time: the same whole page gives **11 ms**, which is the 10 ms polling of the app and nothing of the hardware. **The window stays open**, and **`android-device` forces it** (docs/85) |
| **the tests** | **no wait** (the field is born false) | no suite pays the clock; the one that measures time (`test_ui`, `test_touch`) sets it to true |

**The model does not change with the switch**: the ghost of a `du`, the dirt, the size of the contact and the
frame that is given once are there all the same. What is saved is the clock and not the model, which is
exactly what a test of pixels wants.

## The sleep: a chip that stops and some interrupts that bring it back (0.190.66)

The owner: *"The emulator has to be able to simulate LightSleep and DeepSleep of the esp32 so as to be able to test the rtc or the gpio of the physical
buttons or the touch panel sending interrupts to the sleeping SoC"*. Until 0.190.65 a descent **did not sleep**: `FakePower::sleep`
moved the clock up to the time and came back, that is, the kernel kept turning and what was tested was the path of the wake and not
the sleep.

With the times of the hardware on (the binary and `--gui`; **not** with `--no-delay` nor in the suite) the chip **really stops**:

| | what happens |
|---|---|
| **the kernel** | it does no turn: `FakePower::sleep` does not come back until there is a reason, and the loop, the alarms and the app are stopped as in a stopped chip |
| **the board's clock** | it keeps counting (and with `--time-scale` it counts faster, that is, ten minutes of sleep can be looked at in ten seconds) |
| **the window** | it keeps being pumped (`gui_pump`), because a window that does not answer is not a window where anything can be pressed |

**The doors are the hardware's**, and all four can be tested from the window:

- **the timer of the RTC**: the board's clock reaches the time it was given → `WakeBy::kTimer` (and `kClock` if the model has a clock chip and the descent is deep, which is the current that goes away);
- **a key** (`ext0`, the Paper's GPIO38): a click on a button of the window, or `press_key` → `kKey`, and the kernel sees it as `WakeCause::kOther`;
- **the touch panel** (`ext1`, the GT911's line): a finger in the window → `kGlass` (`WakeCause::kTouch`), **only if the finger's switch is on** —which is the board's rule—;
- **the current coming back early** (`--wake-early`) → `kSupply`, which is what the board says when the cable has moved.

A run **without a window and without a time** waits for nobody: there is no way to press anything, and the emulator says it (`kNothing`) instead of
hanging the process. And what is heard on the line of the emulator is:

```
power: deep sleep until 1795170172654 (the chip stops; the hour, a key or the glass wakes it)
power: awake after 1823 turn(s) asleep, woken by a key of the board
```

`sleep_turns()` is the number of one-millisecond rounds that the sleep has cost, and it is what says whether that has slept when there is no
window to look at it.

**And the nap of the system is modelled too** (0.190.63): with the times on, `can_nap()` says yes and `nap(max_ms)` stops the
chip for those milliseconds with the same doors —a key, the glass or the timer—, that is, the *Light sleep
instead of wait* switch of the Battery tab can be seen working on a PC. With `--no-delay` the answer is the usual one (it cannot
sleep there, because the clock does not pass) and the system waits awake as before (docs/50, docs/60, docs/95).
**And this bench follows the path of the requested nap** (0.190.178): the automatic sleep of the chip is `esp_pm`'s business, which is not here, and the
board says no to `open_the_nap_doors`; what `power::open_the_sleep` does is ask `nap()` for the nap and return zero, that is, the
turn waits exactly as before and the nap counters move the same. The latch that opens the automatic sleep is only tested on
a real board (docs/50, docs/85).

### A deep sleep is a restart of the chip, and the emulator does it (0.190.68)

On a board a deep sleep **does not come back**: the chip restarts and what comes next is a whole `kernel::boot`, which reads the mark
of the sleep, the time and the saved session and opens the person's page again where it was. On the emulator the process cannot be restarted, and
until 0.190.67 what happened is that the kernel **went on** after the descent: the run from before a deep sleep stayed alive,
the mark of the sleep was never read again and the session was not restored. Now the model says it and the `boot` is done:

- `FakePower::sleep` marks the restart (`IPower::take_the_restart`) when the sleep has been **deep** and the run pays the times of the
  hardware; with the jump model (`--no-delay`, the suite) it never marks it, because there the kernel must be able to follow its path and a
  test of ten minutes cannot cost a boot;
- `power::sleep` **does not do the way back** —it does not measure, it does not say the wake, it does not touch the latch— and the turn of the kernel ends at
  `kernel::poll`, which is what the chip would do by stopping;
- and the `kernel::boot` is done by **whoever carries the executable** (`main_host`), which is the place that plays the chip: when it looks at the flag, it pays the
  time of the boot (`boot_us`, the image of the flash and the test of the PSRAM, the same as the first start) and starts the system
  once more. The person's page comes back, because what is on the disk is what the descent left there (docs/60, docs/75).

**And the reason of the start is also the model's** (0.190.68): `EmulatorPlatform::reset_cause()` answers `emu::the_reset()`, which is
`kPowerOn` on the first start and `kDeepSleep` after a modelled deep sleep —what the ESP32 would answer—, and `the_reset()` is
also what makes it possible to test the crossroads of paths of docs/60 (a mark of sleep that is there, one that has been lost) without hardware.

**And the monotonic counter goes back to zero with that restart**, like `esp_timer` on the board: if it went on counting, the drift that is measured
from a deep sleep would be all the time the process has lived. The time does not move (the origin is displaced and the base is recomposed), that is,
the run makes no jump backwards. What is **not** emptied is the book of the PC's memory: the chip would erase the RAM and here what
there is is a process that goes on, that is, a run with many deep sleeps shows a `mem` that has not gone back to zero —a difference of
fidelity and not a fault of the system— (docs/75, docs/85).
## The disk: each device with its time (1/11)

A single millisecond per read was the emulator's number for everything, and it is not the one of anywhere: the Paper's disk
is **three different devices** and one does not look like the other (`emu/disk.h`, docs/50).

| Device | Unit | Reading one | Writing it | Where it comes from |
|---|---|---|---|---|
| the **flash** (littlefs) | **4 KB** | **819 µs** of cable + 60 of command | **6 400 µs** of program + **45 000 µs** of erasing the sector | SPI nor at **40 MHz**, pages of 256 B at 0.4 ms and sectors of 45 ms, the manufacturer's numbers |
| the **card** (FATFS) | **512 B** | **410 µs** + 200 of command | 1 500 µs | the card's bus at **10 MHz** (docs/50) and the card's own time |
| the **FRAM** (FM24C02) | **1 byte** | **90 µs** | 90 µs, with no wait | I2C at **100 kHz**, nine bits per byte |
| the **NVS** | a partition of the flash | the flash's | the flash's | it is the same flash (docs/70) |
| the **RTC RAM** | — | nothing | nothing | it is RAM of the chip, and charging for it would be inventing a chip |

- **Why a write is so expensive**: littlefs **does not write on top** of what is there. Saving a small file
  takes a new block, and a new block means **erasing the whole sector first** —45 ms—. It is what makes
  saving something that is thought about twice, and on the emulator it is paid the same.
- **The PSRAM pays what can be paid**: the block the kernel asks for costs the **walk of the
  allocator (20 µs)**. The bytes are not charged: reading and writing PSRAM is a cache miss and a bus,
  which is CPU time, and this emulator has no CPU clock. Where the PSRAM is really paid is on the bus of the
  panel, because each row that is sent is copied from the PSRAM (docs/85).
- **`--read-delay` is no longer there**: it was the flat clock that has been fixed. What makes things go fast is
  `--no-delay`, which turns off the whole disk with the rest.
- **What the board can confirm**: the `flash.read` and `flash.write` row of `stats` on both sides;
  what is here is the physics of each device and not a measurement of this unit.

## The battery: yours, in the board's body (1/11)

The Paper carries **a cell of 1150 mAh at 3.7 V** and reads it as millivolts behind a divider at
**GPIO35** (×2), with four conversions of the ADC; the laptop the emulator runs on carries whatever it carries and the kernel
says a **percentage**. What is lent is **the percentage and not the voltage**, and it is lent **by itself** (a
model with an indicator reads it at boot; `--battery-host` only asks for it out loud): 63 %
here are 63 % there, and the curve of `hal/battery.h` —the same one the board uses— says that this is
**3 847 mV**. A three-cell battery lent literally would give 11 V, and no board of this family
reads 11 V.

- **It is read from the kernel, and only when the kernel is Linux**: `/sys/class/power_supply/*/capacity` and
  `/status`, the first device of the list that is a battery and has a percentage. A `150` or a `0`
  is not a battery and the emulator does not believe it; and if the machine has none —or the system is macOS or
  Windows, where this path does not exist—, the cell of the model starts at **its nominal charge (3 700 mV,
  42 %)**, which is what a Paper with a factory cell would say —not `nil`, because a Paper does not have
  that state.
- **The cable is said but is not said to the app**: `status` says whether the machine is charging, and the emulator writes
  it on the start line; `power.battery().charging` is still **false**, because the Paper has no
  pin to ask it and an app must not receive something the board does not know (docs/30, docs/50).
- **And the clock is paid**: four conversions of the ADC at ~100 µs and the characterisation of the channel the first
  time (~1 ms), that is **400 µs per read** with the times on. With `--no-delay`, nothing.
- **The explicit option is not there for convenience**: the loan comes by itself, but `--battery-mv` rules and a test does not
  depend on it (a test builds its own options and never reads this machine).

**And what counts the coulombs is said by the model and not by the fact of having a battery** (0.192.35, the owner: *"it has to support the same as the real
hardware! (and also emulate the limitations)"*). `battery_detail` and `charger_detail` are things that only a **BQ27220** and a **BQ25896** know, and
the Paper's divider cannot answer them —its HAL leaves both at the interface's "no"—. The emulator answered them on any model
with `gauge`, that is, the fake Paper said mAh, current and a charger that the board does not have, and it even lit the port mark
with `--charging` when the paragraph above says that `charging` is always false on this board. Now the model has two more questions
(`counts_the_charge` and the `charger` that was already there) and the answer is the board's. **And the same with the FM24C02**: `/fram` only exists on the
Paper, and the emulator gave it to everybody; an emulated ATOM and T5S3 already answer `no such directory` like the case (docs/50, docs/70).
- **It is read once, at boot**: the laptop's percentage does not go down inside the emulator,
  because the emulator does not draw the board's consumption —it has a row of its own in the fidelity table— and a
  battery that goes down by itself would be an invented number.

## The clock: each model says whether it scales (0.190.227)

`emu::Model` now carries `dfs`, and it is what answers `IPower::scales_the_clock` when the emulator plays that board: **false** on the two ATOMs —which go
always at 240, like the real board— and **true** on the Paper and the T-Koala. It is what makes the same binary able to test both sides: the case
`test_a_board_without_dfs_runs_at_the_top_and_the_paper_still_scales` starts as an ATOM, checks that the switch moves nothing and that one step
lower is refused, and then starts as a Paper and finds the usual DFS (docs/50, docs/60).

## The Bluetooth: a fake radio that says so (0.190.200)

The owner: *"that way we can measure everything in detail and make the emulator more realistic"*. The radio was the only thing of the system that this side could not
show: `bt` said that that board had none and the five rows of `stats` of the radio —`radio.up`, `radio.scan`, `radio.pair`,
`radio.tap` and the `app.start` that accompanies them— could not be looked at anywhere without the board in hand. Now it is there, and what has been made of it is
what a radio does:

```
$ xvfb-run -a ./.pio/build/emulator/program --board m5stack-atom --no-gui --script guio.txt
lunok> bt host scan 2
bluetooth: listening for 2 second(s)...
  0  Living room keyboard     C0:FF:EE:00:00:01   -58 dBm  keyboard
     appearance 0x03C1, service 0x1812, and it announces HID
  1  Tablet mouse             C0:FF:EE:00:00:02   -71 dBm  mouse
     appearance 0x03C2, service 0x1812, and it announces HID
bluetooth: bt host pair <n> takes one of them
lunok> bt host pair 0
bluetooth: pairing...
```

- **Who decides whether there is a radio is the model's build, and not an option**: `Model::bt` is true on the ATOM —and on the Matrix, which is the same
  firmware—, on the Paper and on the T5S3, because their `sdkconfig.defaults` ask for NimBLE, and false on the T-Koala and the devkit. An emulator
  of a board without a radio with a radio would be a board that is not sold, which is the same rule that makes a `--display` on an ATOM be
  refused (docs/50).
- **The devices are a table of this binary**: one of each thing that an announcement can say —a keyboard with the HID service, a mouse, a
  phone, a television that is named like the ones in the living room and one that does not say what it is called—, with the signal of each one. **The addresses are all
  `C0:FF:EE:…`**: a lie that is confused with the hardware is worse than having none, and the log says that the radio is a model.
- **The scan costs what it costs on the board**: with the times on, `bt host scan 2` stays there two seconds and the `radio.scan` row
  says so; with `--no-delay`, nothing.
- **A keyboard that really types, and by the usual path**: `--bt-type hola` makes the keyboard at the other end send the eight bytes of a
  boot report, one key at a time, when the link is made —`host_sink` is `kernel::bt::keys_arrived` and from there it goes to `shell::feed`, that
  is, what is tested is the report and not a phrase written at the prompt—. **The carriage return is not faked there**: a key that
  ran a command from inside another would enter the shell again, and that is not what is wanted to be looked at here.
- **What it does not do**: it has no real stack, it links nothing with anybody outside and it does not remember the links between two runs —`host_reconnect`
  answers no until something has been linked in this same run—. The tests of the path of the report and of the scan list are here;
  those of the hardware still ask for a keyboard in hand.

## The LoRa: an invented air that declares itself (0.192.49)

The T5S3 model says that it carries an SX1262 (`Model::lora`) and `lib/hal_emulator/src/emu_lora.cpp` gives it **an air
that this file invents and that the documentation states**: there is no chip on the other side of anything, and what there is is
what is needed so that a scan page can be looked at without a board in hand.

- **Three LoRa nodes in the 868 band**: 868.1 MHz with SF9 and −67 dBm, 868.3 with SF7 and −104 dBm, and 868.5 with SF12 and
  −88 dBm. Each one gives a packet every two, two and a half and three seconds with its text (`n1 temp 21.4 hum 48`, `n2 batt
  87%…`, `n3 counter 4172`), and **one out of every eight arrives with the CRC wrong**, so that a page that shows the CRC
  can also be tested with a loss.
- **A continuous carrier at 433.92 MHz** that gives no packet: it is what a monitor must know how to distinguish from a
  signal, and what makes `apps/lora` not be a list of pretty numbers.
- **A noise floor that moves** around −121 dBm, and **the bandwidth of the receiver rules**: what falls outside
  the channel that is being listened to does not count, that is, a scan with a 100 kHz step sees the three peaks and one of 200 sees none.
- **What it does not do**: it transmits nothing (the interface has no door to do it), it does not simulate the thread of the SPI and its
  clock is the run's.

## The wash between two apps: the system looks at what the page has shown (1/11, 0.37.0)

When an app leaves, the view goes white and **the glass must be left clean**, and what it costs to clean it is not
the same for all pages: a page of text does not need the same wash as a photograph. The
system counts it by itself, and does not ask the app, because **no app knows what was there before**.

- **What it counts**: `ui::levels_shown()` is one bit for each of the sixteen levels that the page has shown since
  the last wash (it is marked in `put_pixel` and in `put_rect`, which is where all the primitives and the text end up), and
  `ui::paints_since_clean()` counts the boxes of pixels that have been put there.
- **What it decides** (`ui::cleaner_for`, with a test in `test_ui`):

| The page has shown | Wash | Why |
|---|---|---|
| nothing | `du` | there is nothing to clean, and the cheapest is the one that does nothing |
| only levels 0 and 15 | **`a2`** | it is the wash of two levels: 290 ms instead of 450 |
| four greys or fewer | `gl16` | sixteen levels without the black flash |
| a photograph (many levels) | `gc16` | only the full wash leaves the paper clean |
| **32 quick paints or more** | `gc16` | past this number what is seen is the ghost of the paints, whichever the page is |

- **And who pays**: the wash is asked for at `ui::attach()`, when the view passes to the next app, and **it is not waited for**:
  the first paint of the app that comes is queued behind. The number `32` is a constant stated in a single place
  (`kManyPaints`, `ui.cpp`) so that somebody counts it on the board and changes it (docs/50).
- **What is seen on the emulator**: `docs/85` already knows how much each quality costs; what this adds is that the change of app
  costs 290 ms and not 450 when the app was of text, and that an app that has painted nothing costs nothing.
## The terminal is not asked (and since 0.190.187 nothing is written to it)

The prompt's line is redrawn on every key with **spaces and backspaces**: the same drawing with the codes that
any port understands, and no `ESC [ K` nor `ESC [ n D`.

There used to be a detection —the *Device Attributes* query, `ESC [ c`, with a 400 ms wait and up to three
questions— and a colour palette that depended on it, and both went away on **0.190.92** (the owner: *"delete the
"ansi" command and take the ANSI texts out of the code"*). The parser that read them, `shell::ansi_reply`, stayed there
orphaned until **0.190.187**, which took it out with the rest of the codes: the `clear` of the prompt, the six functions of
Lua's `term` and the `ansi` capability, which said that the terminal understands colours and was the invitation to write them.
**What is left of code with a `0x1b` is reading keys**, which is not the same as writing them: an arrow is
`ESC [ A` and a pressed key arrives like that (docs/30).

### And the emulator does not have the cable's terminal (0.190.222)

The real terminal —`linenoise`, the cursor, the history, the tabulator— **lives on the cable's side** and not here. The emulator says no to
`IConsole::has_a_line_editor` and stays with the usual path of bytes: the prompt is redrawn with spaces and backspaces and **no `ESC [`
is written to it**. It is not an exception, it is the default answer of the port: a side that does not want an editor has to do nothing (docs/50). And that is
what makes this house testable without any board.

**Whoever tests the terminal on the cable must know two things about the monitor**:

- **`pio device monitor` is not a terminal**: it carries a filter that sends the whole line when Enter is pressed (`send_on_enter`) —with it the
  arrows do not reach the terminal and there is no way to move the cursor; `--filter direct` sends them there— and, above all, **it answers no
  terminal question**. Since `linenoise` measures the prompt and the width by asking (`␛[6n`), the probe at the beginning fails and **what
  is left is the shell's own editor**, with spaces and backspaces, exactly as on the emulator. It is no fault: it is the monitor that is not a
  terminal.
- **And if the board started before the monitor was open, there is the `terminal` command** (0.190.230): the probe is done a single time, on the second
  of starting, that is, flashing with `pio run -t upload` and opening the monitor afterwards left the session without cursor or colours until the next
  restart. `terminal` at the prompt asks again with the monitor already listening and, if it answers, lights the editor and the colour of the session; if not,
  it says that the monitor is not a terminal and the shell stays with its plain-text editor (docs/30, docs/50).
- **Inside VS Code the colours do come out, if the monitor does not touch them**: the integrated terminal is xterm.js and understands the 256 palette; what
  decides is `monitor_filters = direct` in `platformio.ini` (no filter in the middle and the keys on the first press) and that the terminal answers
  the probe. **The line that says it belongs to the log**: `[I][CONSOLE] the terminal is up and speaks ANSI (cursor, colour, history) on 120
  column(s)`; if this line is not there and a line of `does not answer escape codes` comes out instead, what fails is the monitor, not the colour.
- **To see the cursor and the colours, a real terminal is needed**: `tio`, `minicom`, `screen` or whatever editor, one that answers the probe.
  With one of these, the prompt comes out with its colour, the arrows move the cursor and the tabulator completes. **And the answer of the probe is a
  datum that the kernel reads** (`IConsole::speaks_ansi`, 0.190.223): it says whether what is at the other end understands the codes, and it is what decides whether
  the prompt carries colour and whether `clear` cleans the screen or pushes forty lines up. The emulator answers no, and that is why this house can be
  tested without any board (docs/30, docs/50).

And **what cannot be written to it**: the line of the terminal goes through `sanitize()`, which takes out what is not `isprint` in the C character set, that
is, **an accented letter does not arrive** at the shell through the cable. On the emulator and on the glass's console nothing is lost, because it does not go
through there (docs/30, docs/50).

### The board that gets stuck with `pal_line` (0.190.225)

The owner saw it on the board: writing a letter and the console not coming back, with this in the log:

```
lunok> m
E task_wdt: Task watchdog got triggered. The following tasks/users did not reset the watchdog in time:
E task_wdt:  - IDLE (CPU 1)
E task_wdt: CPU 1: pal_line
```

It is the task of the editor eating the processor: the second core does not even reach `IDLE`, that is, it is not a wait, it is a **loop**. And the
loop is inside `refreshMultiLine`, which works with **the width that the terminal has answered** and with the state of the editor, which lives on the
task's stack: a width of zero divides there (and this chip's division routine turns for ever) and a full stack makes
the width be whatever is there. That is why 0.190.225 carries **eight kilobytes of stack** instead of four, **asks the width before**
lighting the editor (and stays out of it if it is not a real terminal), and **says in the log how many bytes of stack are left** after the
first line. And the thread of the console goes back to the **polling** of one millisecond, with the interrupt saved in the code (docs/30, docs/50, docs/75).

### When the board shows `␛[5n` on starting (0.190.224)

It happened to the owner: *"And the support for ansi? I don't see colour anywhere"*, with this on the screen:

```
type 'help' and Enter.
␛[5n
the session is closed: press Enter to open one
```

**It is no fault, it is the answer that is not there.** `␛[5n` is the probe —the *Device Status Report* question— and the monitor has **written** it
instead of answering it. A monitor like that is not a terminal: if it does not understand this code it would not understand the colour ones either, that is, there
would be no colours even with the probe in favour. The system does what it must do: `speaks_ansi` says no and the shell writes plain text.

- **The question is washed**: when nobody answers, what is on the screen is covered with a carriage return and eight spaces, and on a
  real terminal nothing is seen (neither the probe nor the wash).
- **The log says what is needed**: `[W][CONSOLE] the other end of the cable does not answer escape codes (no terminal) … a terminal of truth
  answers -- tio, screen, minicom, or \`pio device monitor --filter direct\``. With that, the prompt comes out with its colour, the arrows move
  the cursor and the tabulator completes.
- **And there is no switch to force it**: `linenoise` measures the width and the prompt by asking (`␛[6n`) and, if nobody answers,
  **it eats the keys** until an `R` comes out. A forced "yes, I have a terminal" on a monitor that is not one would leave the keyboard worse than
  before; what is needed there is plain text, which is what there is (docs/30, docs/50).
## What to look at, and with which app (1/11)

**On the emulator, the model's hardware is there from the start**: the glass and the GT911 of a Paper are there without any flag (and `--no-display` / `--no-touch` take them away), that is, an app that draws with the finger goes with `--board m5stack-paper` and nothing else. **And with `--gui` the finger is the mouse**: it is pressed and dragged over the window. What is never there is what the model does not have: a `--display` on an ATOM is refused saying that that board has no screen.

**`cat` prints the whole file** since 0.82.2 (before it stopped at the first 1 024 B without saying so) and
`hexdump` read it whole since always: what a big page takes is the **cable** —1.3 MB at 115 200
baud are about two minutes— and not a hidden ceiling. On the emulator, `cat /sd/http/watch` with a real card
(`--sd emulator/sd`) brings out the 1 327 963 B and the last line is there; `hexdump /sd/http/apps` gives 2 783 lines and
the last one begins at `0000ade0`, which is the last span of 16 B of the file (docs/30, docs/70).

**What was needed for the editors to open a real file**: a block of the PSRAM that could not grow
where it was moved only to the other memory, and if the neighbour was busy the emulator said `not enough memory` with four
megabytes free (docs/75, the section of the emulator's heap). Now it can go to any spot of its own.

**The eleven apps of the disk are the ones seen on the emulator and on the glass, and they are the same**: what is seen on
one side and on the other is the same page, and the numbers can be compared there. **And all eleven carry an icon** (0.170.1,
the rule of docs/40): the grid draws the PNG of each app, and the letter in a box that is seen for an instant while
the image arrives is nobody's icon. The demo apps that
tested each widget one by one are no longer there —what is left is what a person uses— and what
each one tested is said by the tables of docs/50 and docs/92.

| App | What it tests | What to look at |
|---|---|---|
| **`run home_eink`** | **the launcher** (0.153.0): the grid of the apps of the disk, with the page arriving before the images, **the system's dot pager at the foot** (0.175.0) and the pages that are turned **with a finger walking sideways** or with the dial | that the first page comes out at once with the name of each app and a generic image, that the images arrive one by one, that a finger on an image starts that app, that **a finger to the left passes to the next page and to the right goes back** (and that the foot says it with the dots, not with an `N / M`), that the gesture **starts nothing** and that the launcher comes back when the app leaves |
| **`run calculator`** | **the calculator** (0.121.0): the keyboard of nineteen keys painted by hand, the signs of the original and a line of result | that the keys are where they must be and that a number and an operation give what they gave in the original |
| **`run editor [path]`** | **the graphical editor** (0.87.0): a page that is written with the system keyboard and is commanded with the **system menu bar** —**File** opens, saves, saves as and closes, and **View** carries `Read Only` and `Word wrap` with a box inside the menu—, with the path in a card | that the menu folds by itself and does not leave the card painted on the paper, that `Read Only` hides the keyboard and the page grows, that `Word wrap` moves the rows, that **a long file carries the scroll bar on the right side and the swipe moves it** and that saving **really writes the file** |
| **`run reader [path]`** | **the EPUB reader** (0.120.0 and beyond): the zip of the book, the HTML of each chapter and the page composed with the face and the images that the book carries | that a real book opens whole and can be leafed through, that the images are there, that **the pinch from big to small closes it** and that the page lasts what a page change lasts and not half an hour |
| **`run shell`** | **the terminal on the glass** (0.163.0): the system prompt with tabs that close and the small fixed face | that a command is written and answers on the page, that the tabs close and that **leaving an app goes back to the view below before closing** |
| **`run timeclock`** | **the clock-in clock** (0.125.0): three keys, the day below and the week behind an eye | that the three keys open, close and stop the day, that the list of marks grows and that the week is drawn |
| **`run wipe`** | **the eraser** (0.171.0, and the flash door since 0.171.1): the page that empties the **key store**, **the card** and **the system flash**, the three doors with a warning card that the person must answer yes to —and the dial starts on the safe door—, the bar that says "I don't know yet" while the call works and the 100 when the answer arrives, and the final card that offers to restart with `sys.reboot` | that the card of the warning is drawn **whole** (title, five lines of message and the foot), that without a card in the slot the SD button comes out weak and the dial passes it by, that a `run wipe boxes` gives the three boxes and which of the three hatches is open, and that **nothing is written before the accept**: afterwards, the log says `wipe: nvs erased N` or `wipe: lfs erased N` and the volume is empty (docs/30, docs/70) |
| **`run fonts`** | **the face viewer** (0.174.1): the shelf of everything there is in `/fonts` —the faces of the disk, those of the card and, if the app carries them, its own— with the format and the bytes of each file, and the page of a face with its name, what the kernel has made of it and the same words drawn with its letters at the sizes that belong to it | that the four readers of the kernel come out with their name —`BDF`, `PCF`, `lunokOS` and `TrueType`— and that **a file that is not a face is not a row**: the reason is said by the console (`fonts: LICENCE.txt none 8 147 not a face`) and the page counts those it has left out, that a finger on a row opens the face and draws it with itself, that `run fonts shelf` gives the place of each row, that **a page of the shelf is turned with a finger to the left or upwards** (0.179.51, `fonts: page 2`) and that the way back is the button and the pinch (`fonts: back`) |
| **`run tz`** | **the person's time on a world map** (0.170.0): the map of 500 x 250 with the zones marked as a graph —a band at the top and one at the bottom with a line at every hour—, the sentence `Selected timezone: +01:00` that a touch updates, the NTP button, the **summer time** box (0.179.50, which adds one hour to the zone) and the drop-down of the first day of the week | that the touch on a band says the time it is and **does not save it** (it is saved on closing, and the log says `tz: saved +04:00` with summer time on), that the summer box moves the band and the sentence and that the drop-down changes the system calendar at once (`cfg week` says so), and that `run tz zones` gives the map, the place of each hour and that of each widget so that a test puts its finger there (docs/30, docs/60) |
| **`run luaperf`** | **the price of a Lua instruction** (0.169.3, remade 0.2.0 on 26/12/2026): a loop of three instructions counted in the bytecode, the count grown x4 until the clock of the millisecond sees twenty of them and the smallest of three runs with the glass still —a paint only ever adds time—, then what a batch of the instructions that a turn is worth is worth —the ones `sys.turn()` says, 20 000 by default since 0.174.7— against the 10 ms that a hand does not notice. **Four more probes since 0.2.0** —a Lua call, a table write and its read back, a `string.format` and a call into the system—, each one with a key of nine millimetres, and **the four meters of `sys.stats` that are about Lua** on the page (`lua.call`, `lua.own`, `lua.run`, `kernel.loop`, since the boot) | that the lap gives the ns per instruction that the model says (120 ns here with the slice of 20 000, which are 60 of model, the turn of 850 µs inside and 9.6 turns, and 66 ns with the slice of 100 000 that 0.169.3 measured), that the page says the same as the console, that the five probes answer a number and that the number is the one that decides whether the budget is cut or not (docs/95, E-9) |
| **`cfg keyboard`** | **the keyboards** (0.93.0): `cfg keyboard` gives the list —`qwerty`, `azerty` and `serial`— and `cfg keyboard azerty` chooses one, saves it in the NVS (`cfg/keyboard`) and the start puts it back; `cfg` shows what is there with the rest of the settings | that the first key of the top row is a `q` with qwerty and an `a` with azerty, that the list refuses a name that is not there, and that the choice survives a restart |
| **`cfg turn`** | **the Lua slice that a turn is worth** (0.174.7): `cfg turn` says the number in force and the build's default, `cfg turn 50000` changes it **at once** (the next turn of the app already uses it) and saves it in the NVS (`cfg/turn`) as decimal text; the range is from 2 000 (one block) to 200 000 and what stays in force is the whole block above, that is, `cfg turn 20001` leaves 22 000 and `cfg turn` says so | that `run luaperf` says `a turn of 50000 instructions` after the change and `a turn of 20000` after a restart, that the number is the one of `cfg turn` and of `sys.turn()` at the same time, and that a number outside the range is refused with the range on the line (docs/20, docs/75) |
| **`cfg cursor delay`** | **the blink of all the cursors** (0.189.34, the owner: *"Create a new cfg option called "cursor delay" Make the cursor blink longer, at 850milis. This value is common to all the cursors of the system"*): `cfg cursor delay` says the milliseconds in force and the build's default, `cfg cursor delay 1200` changes them **at once** (the next blink already uses it) and saves them in the NVS (`cfg/cursor`) as decimal text; the range is from 100 to 5 000 ms and the number lives in `luabind`, which is the module that has the cursor clock | that the box of one line, the one of several and the shell's terminal blink at the same rate, that `cfg` (with nothing) says `cursor delay: 850 ms`, that a number outside the range or a word that is not a number is refused with both ends on the line and **moves nothing** of what is there, and that `cfg cursor speed 300` is not an option (docs/30, docs/90) |
| **`cfg boot`** | **the word of the boot drawing** (0.115.0, and a single word since 0.178.5): `cfg boot` gives the list with the word, the image that would be drawn now and a star on the word in force; `cfg boot boot` saves it in the NVS (`cfg/boot`). The drawing that comes out is not chosen by the person: it comes out **at random** among those the disk carries (`boot-2.bmp`, `boot-3.bmp`, `boot-5.bmp`), that is, the `SPLASH` line of the log changes from one run to another and **a `--seed` fixes it** (docs/50) | that the log says `CFG ... boot boot` and a line `SPLASH /res/splash/boot-<n>.bmp` that is one of the three drawings and never `boot-alt`; that `cfg boot boot-alt` is refused with the list, and that the emulator's test compares the middle pixel of the glass with the image it has written itself |
| **`repo`** (prompt command, not an app) | **the apps the repository has, said by the repository** (0.82.0): it asks the GitHub contents API for the `apps/` directory of `lunokjod/lunokOS` —the raw version of that browser page— and lists its folders; **`repo info <app>`** (0.82.1) reads its raw `manifest.json` and makes a card of it with title, version, author, entry, extension, boards and description; **`repo install <app>`** (0.86.0) downloads the whole directory —folders included— to the disk that `cfg` says, and on the emulator it is checked with a real card (`--sd`) and this machine's curl: `repo: images in /sd/apps/images, 11 files, 1 folder, 67494 bytes` | that the listing arrives **whole** (the JSON of the `apps/` directory is **6 113 B and eight folders** on 9/11, that is, it goes with `http_download` to `/littlefs/http/apps` and is read in spans of 2 KB) and that the **eight** folders come out with their name; that the card fits in **2 KB of memory** and that an app without `entry` is said to be `not a usable app`; on the emulator it needs a real network or `--http-fake`, and with `--no-wifi` it says that the board has no radio |
## Fidelity: what looks alike and what does not

| Aspect | On the emulator | On the board |
|---|---|---|
| Kernel, Lua, VFS, promises | **Identical** | Identical |
| **The boot** (0.60.2) | **What the board does before the kernel exists**: the bootloader reads the image of the board —**2 097 008 B** on the ATOM, **2 182 672 B** on the Paper (3/11) and **2 286 000 B** on the T-Koala (5/11), the `firmware.bin` of each environment— at **10 MB/s** (dual at 40 MHz, the mode it starts in), and then ESP-IDF's **PSRAM test** (`CONFIG_SPIRAM_MEMTEST`, active by default) writes and reads the 4 MB mapped at **20 MB/s** (quad at 40 MHz): **210 ms on the ATOM and 638 ms on the Paper**. The emulator pays them before the banner, and the prompt arrives when it would arrive on the glass: **0.39 s and 0.84 s** up to the prompt (before, 0.19 and 0.20). `--no-delay` does not pay them. What is **not** of the model: what the ROM and the bootloader take beyond reading the image, and the first refresh of the panel | The same, plus what the ROM itself takes |
| Path resolution and permissions | Identical | Identical |
| Memory ceiling | **The board's, and no more**: the ATOM answers the default ceiling (64 KB, `Model::app_limit_kb` = 0, which means "the board says none"), the **Paper and the T-Koala answer the mapped PSRAM (4 096 KB, of the 8 MB the chip has)**. `--mem-cap` can **lower** it to see the peak, and asking for more is refused with the number the model has. `sys.heap()` gives the app's budget (`free`, `used`, `limit`, `peak`) and the extra memory of the model (`extra_total`, `extra_free`), **and what the chip has and the model does not map** (`extra_chip` minus `extra_total` = `himem_total`, 0.200.68: the four megabytes that the Paper has behind the switcher and the T5S3 Pro has mapped), and `mem` writes the three numbers of the model (`Model::psram_kb` mapped and `Model::psram_chip_kb` of the chip) | 320 KB of SRAM on the chip and, on the Paper, **4 MB of mapped PSRAM** where the blocks of 4 KB and up go (docs/75) |
| **Real RAM, a real heap** (0.58.0, 0.60.0) | **The two heaps of the chip and a heap inside each one** (`pal::set_memory_bytes`, `pal::memory_left`): `Model::free_heap_bytes` (338 864 B on the ATOM, on the Matrix and on the T-Koala, 162 728 B on the Paper) and `Model::extra_free_bytes` (4 095 KB on the Paper and the T-Koala, none on the ATOMs). The T-Koala inherits the two numbers —the same RAM of the chip and the same window of PSRAM— because none has been taken from the hardware yet; docs/95 has the order to do it. A heap is **a region of bytes cut into spans** with a 16 B header —size, size of the previous span, heap and whether it is taken— and the free ones go in a list that the allocator walks: **the first one that fits is split** if what is left is worth it (48 B), and when a block is let go **it is joined again with the free neighbour before and the one after**. The spans that are no longer touched stay apart, which is what makes a page **not fit in the total free with plenty to spare**: `mem` says the **largest block** that fits now (`HeapInfo::largest_free_bytes`, like `heap_caps_get_largest_free_block`) and not only the free. A block that does not fit in the heap it wants goes to the other, and one that does not fit in either **is refused**. **The time is paid too**: each node of the list that is walked is **100 ns** (up to sixteen, which is what the chip's search costs) and a block that changes heap is copied at **20 MB/s**, which is what the PSRAM gives in quad SPI at 40 MHz. Measured on 3/11: a table of 400 000 integers (~6.4 MB) on the Paper dies with `lua: not enough memory` and the PSRAM comes back whole when the block is let go; 64 blocks of sizes that do not match give **every byte** back on being freed. What is **not** of the model is the **stack of the tasks**: on the emulator there is none (it is the PC's process) and `stack_free` returns −1 instead of an invented number (docs/75) | ESP-IDF's `heap_caps_malloc` with its regions and its bitmap of levels; and each task has its stack, counted in these 320 KB |
| **CPU clock: the turn** (0.58.0) | **What a turn of the kernel costs, paid after every turn** (`kTurnOverheadUs` = **850 µs**, the difference measured in `docs/75`: 100 waits of 1 ms take 199 ms on the board and 115 ms on the PC). With the model on and the dispatch of the deadline, 1 000 waits of 1 ms take **2 107 ms** on the emulator (1 064 ms with `--no-delay`), and what is **not** modelled is the instruction: there is no Xtensa here and what a line of Lua costs is charged with `--lua-cpu`, not with the PC's clock | FreeRTOS waking every millisecond with its context switches, and the instruction at the pace of the glass |
| **Images (0.63.0)** | **The same decoders, byte for byte**: `ui.image` opens the file through the emulator's VFS and passes it through `lib/img`, which is the code that also compiles for the board —PNG, JPEG, BMP, GIF, ICO and netpbm—, and the rows fall on the canvas with the same four-bit packing. **What is not the same**: the JPEG transform is in floating point, and the emulator has double precision and the chip single —the sixteen shades are much thicker than the difference, and the tests check it with a margin of one level—; and the disk of the image is paid by the same layer that charges the reads (docs/70, docs/75) | The same code at 240 MHz: what takes time is the transform and the inflate, and the refresh of the ink is much longer |
| Cost of a read | **Simulated per device** (`emu/disk.h`): the flash reads **blocks of 4 KB in 819 µs** (SPI nor at 40 MHz) plus 60 of command, the card **sectors of 512 B in 410 µs** (10 MHz) plus 200 of command, and the FRAM **90 µs per byte** (I2C at 100 kHz). A write to the flash pays the **sixteen page programs of 0.7 ms** that a block of 4 KB has —**11.2 ms**, the typical tPP of the W25Q32JV, not the 0.4 ms the first table said— **and the 45 000 of the sector that has to be erased** (the typical tSE of the same data sheet), which is where the seconds of writing a file come from. **The NVS does not pay the sector on every key**: the chip's store adds entries of 32 B to a page of 4 KB and erases it when it fills, that is, a key is **one page program (0.7 ms)** and the sector of 45 ms falls **once every 126 keys** (`emu_nvs.cpp`), which is what `nvs_set` does and not what a commit of littlefs does (docs/70, docs/85) | Milliseconds of flash or SD |
| Cost of an I2C chip | **For the bytes it moves, at 100 kHz**: a byte is nine bits on the wire —**90 µs**, the eighth and the acknowledge—, and the sum of the bytes of each transaction is what is paid. **An air measurement** (SHT30, `env.read`) is the data sheet's **tMEAS,m, 4.5 ms typical and 6 maximum**, plus the ten bytes of the command and the answer: **5.4 ms** measured in `stats`. **A measurement of the Matrix's sensor** (MPU6886, `imu.read`) is the address, the register and the fourteen bytes of the measurement, **1.5 ms**. **The clock** (BM8563) is ten bytes when it is read at boot and when the time is written to it (`set_epoch`), **0.9 ms**. And the **FRAM** already paid them. The temperature and the humidity take what they take because the chip really measures; the emulator does not invent them (docs/50, docs/85) | Some tens of milliseconds per measurement on the real chip (docs/95) |
| Cost of a light | **What the RMT takes to write the wire**: twenty-four bits per light at 1.25 µs are **30 µs per light** and **80 µs of closing**, that is **110 µs** on the Atom's button and **830 µs** on the 25 panel of the Matrix, with the interrupts stopped while it lasts (`led.show`). Measured in `stats`: **906 µs** on average on the Matrix, which includes the resolution of the PC's wake-up (docs/50, docs/85) | The same, and a thread that does not come back until the RMT has finished |
| Card (SD) | **A directory of the disk, and only if the model has a slot** (the Paper and the T-Koala): the same POSIX backend as the flash, that is, what is read here is read on the board. It presents itself as a card of **16 GB** with the PC's free space, and what is missing up to 16 GB is the used part | FATFS over SPI on the Paper: CS GPIO4, 10 MHz and the panel's CS (GPIO15) deselected before touching the bus. On the T-Koala: CS GPIO15, SCK GPIO14, MOSI GPIO13 and MISO GPIO12, at 10 MHz (docs/50) |
| The emulator's glass (`Model::glass`) | **A buffer that is the panel** (`emu::MemorySurface`, 4 bits per pixel): it remembers **the dirty rectangle of each paint** —the same one that the panel's driver sends, marked on every write and emptied at `flush`— and the quality that was asked for, and it keeps the **last eight**. Since 0.22.0 **the paint moves ink** —a `du` leaves a part of what was there and accumulates dirt, a `gc16` cleans, and two out of every thousand pixels fail one level or two— and since 0.23.0 **it pays the bus**: 0.8 µs per byte at 10 MHz and 100 µs per row, and `idle()` does not say yes until the bus and the ink have passed (docs/85). Since 0.64.0 **the blink reaches the window**: the waits of the glass are done in spans of 10 ms and `pump_gui` comes in between, that is, a `gc16` is two black frames, two white ones, two black ones and two white ones before the image (recorded at 25 fps, 4/11). The tests run there with the model off (`--no-ink`). **And the rotation is different**: rotating it makes the buffer again, that is, the emulator forgets what was there, which an ink glass never does | The real glass: the ink stays there and a rotation forces the whole page to be sent again. The measurement of 1/11, with the 28-row bar, was the same on both sides (1 985 ms on the board, 1 970 on the emulator, 1 954 on the model) because the row was **an inference** of 1 100 µs; on 15/11 the driver counted the transactions and a row is **one hundred microseconds**, that is, today's page is **902 ms** (docs/95, E-11) |
| Flash wear | It does not exist | It exists |
| Consumption | It does not exist | It exists |
| Wake from sleep | Simulated | Real or non-existent depending on the board |
| **The sleep, whole, and only where there is one** (0.200.75) | **The model says whether this board sleeps** (`Model::sleeps`: the two ATOMs no, the rest yes) and the three things come from there: the capabilities (`kCapSleepLight`/`kCapSleepDeep` are **not** there on a model that does not sleep), the nap and the `sleep` of the bench itself. A `sleep` on a fake ATOM stops with `power: deep sleep refused by the board (this board does not sleep)` in the trace and the run goes on awake, which is what the real board does (docs/50, docs/60) | The chip really sleeps: `esp_light_sleep_start` or a restart |
| **The sleep with the keys alive** (0.189.25) | **The model says whether it has them** (`Model::keys_wake`: the Paper yes, the ATOMs no) and `sleep_with_the_keys()` ends the process as a chip that restarts ends, with the line `power: asleep with the keys awake (the emulator ends; the supply is kept)` in the trace. What is **not** imitated is the rest: a PC cannot stop consuming, and the Paper's number of milliamps in this mode does not come from here (docs/50) | The current is left on and the chip sleeps until the key of the dial (GPIO38) is pressed |
| The time between runs (0.59.0) | **It remembers it as the board would remember it**: `clock.bin` carries the epoch and the second of the PC at which it was written, and the time the board has been unplugged is added on reading it, which is what a battery does. On the Paper always (`source` = `"rtc"`), on the ATOMs only with `--persist` (`"soc"`, because a restart does not empty the RTC domain), and `--now` rules over both | The BM8563 with a battery on the Paper, and the SoC's RTC counter on the ATOMs |
| Free space (`fs.space`, `mounts`) | **The card yes**: it is a card of **16 GB** and the free space is what is really left on the PC's disk, so what is missing up to 16 GB is shown as **used** (`free 6587 MB of 16384 MB`, 31/10). **The flash too**, since 31/10: the total is the one of the board's partition (`Model::disk_bytes`, 0x0E0000 = 917 504 B on the Atom, 0xBE0000 = 12 451 840 B on the Paper, and **512 MB on the phone** —26/12/2026: the twelve mega of the partition were less than the books and the apps it carries, so `space()` answered **0 B** and the shelf of the reader could not write the cache of a cover—) and the used part is what the files of the directory add up to, with whatever is left on the PC's disk as a ceiling (if the PC fills up, it is shown as used). Measured on the Atom: `/data littlefs rw  915701 of 917504 B free`. `/nvs` still says `E_UNSUPPORTED` on both sides, because it keeps entries and not bytes | Real numbers (`/littlefs` 634 880 B free of 917 504 on 30/10, and `/nvs` says `E_UNSUPPORTED` on both sides) |
| Serial port | stdin/stdout in raw mode, **and at the board's speed in both directions**: 115 200 baud, that is 86.8 µs per byte. The bytes **come out** in batches of two milliseconds as they would come out of the cable instead of coming out all at once, and the ones that **arrive** are delivered to the kernel when the wire would have carried them, that is, a line pasted into the terminal arrives over the time it would take to type it (0.60.1). Measured: 2 563 B cost 0.21 s (86.8 µs × 2 563 = 0.22 s); and a whole `help` in a pseudo-terminal, **2 577 B in 0.79 s**, which is the wire (0.22 s) plus the kernel's own waits between lines. `--baud <n>` changes it and `--baud 0` takes the wait away from both directions | UART at 115 200 |
| Network | **Fake**: it connects to nothing in `--wifi` ms and leaves nowhere. **What is not fake is what is remembered**: since 0.59.0 the name and the password go to the NVS (`lunoknet/ssid` and `wifidrv/pass`, as the board saves them), that is, a run that starts afterwards says the same `network:` and `wifi connect` goes back there | The real one (`WiFi.begin`, which does not wait) |
| Provisioning | **Fake**: an AP that does not exist and some credentials that come out of the options | Espressif's component: the ESP SoftAP Provisioning app of the phone really finds it |
| Pages (`http.get`) | **The page is the real one and the path is the same**: the queue of requests, the promise, the deadline that the kernel counts, the maximum body and the `E_*` codes are the kernel's, and the body and the code are the ones the server answers. Whoever asks for it is `curl` in a process of this machine (`-q`, without `~/.curlrc`, following up to 10 redirects, with the certificate checked against the authorities **of this machine** and not against the bundle of the build), and the emulator pays what the server really takes. A `curl` that is not there gives `E_HTTP` and says it on the console; `--http-fake` returns the fake page for a test that must not depend on the network. **What is not the same**: the certificate errors are those of this machine's store —a server with an authority that the build does not carry passes here and not on the board, and the other way round— and the emulator does not have the model's radio, that is, it does not pay the time of the association nor that of the packet. **A page that goes to a volume does pay the disk**: the body is copied from `curl`'s file to the volume by the same layer that charges the writes, that is, half a megabyte of flash are its 0.7 ms for each 819 B (docs/70, docs/75) | `esp_http_client` with TLS and the bundle of authorities of the build; the code, the body and the certificate errors are the real ones |
| Power (`power.*`) | **Fake and says so**: a model with an indicator (the Paper) answers the battery **without anything being needed** —this machine's `%` passed through the cell curve, or 3 700 mV if the machine has none— and `--battery-mv` puts a number there and rules; a model without an indicator (the ATOMs) answers `nil` always. And sleeping means that **the virtual clock jumps** up to the requested time. The PC does not stop. `poweroff` is real in what matters: **the Paper model answers yes and the process ends** (the state of the memories is saved on exit, as in a power-off), and the ATOM model answers no because it has no control of its current — the emulator says what the board says | Battery if the board has one; the sleep is the real one: `esp_light_sleep_start` and, deep, the board restarts; `poweroff` does the manufacturer's sequence (GPIO23, GPIO5, GPIO2 and deep sleep) and the board is left without current |
| The books of the memory (0.190.0) | **The table is of the memory that the emulator simulates** and not of the PC: it comes out of the model's PSRAM when there is one and of the RAM when not, that is, `--mem-cap` sees it and a run that measures a ceiling does not see eight kilobytes extra. What it **does not** imitate is the time of the search: the row of a block is found by walking the table, and here that costs nothing (docs/75) | The table is a real block of the PSRAM and the search costs what it costs to do it |
| Coming back from a deep sleep | **It does not happen**: the emulator is not restarted in the middle of a call, and that is why the tests call `kernel::power::restore_session()` by hand, which is exactly what the boot does —and the wake by an alarm, which does not call it, is tested with a whole `kernel::boot` (0.189.182)—. **What is real is that the board can be let fall**: the model of a board with a clock chip answers `deep_powers_off()` yes (0.189.182), that is, the idle policy does its whole path there —`idle sleep`, the jump of the clock, the alarm window and another descent— and a run without `--gui` can show it | The chip restarts and starts: the boot reads the note of the sleep and opens the app again with `app.args.restore` |
| Processor speed | **Fake in the clock and real in the price**: the PC does not change gear, but the number is saved (it starts at **160** and accepts 80, 160 and 240) and **the app's code is charged at that speed** (`--lua-cpu`, 60 ns per instruction at 160 MHz): a loop that on the glass lasts a second here lasts a millisecond with the model off and whatever it is with the model on. And the **turn** is charged too: 850 µs after every turn (see the row of the CPU clock). **And since 0.190.175 the model has the chip's range and lock** (`set_cpu_range` and `hold_cpu_top`): with the scale on the number goes from the floor to the ceiling with the lock, as on the Paper, that is, a case of the policy sees the same board as the glass | `esp_pm_configure` really on the board (`CONFIG_PM_ENABLE`), with the APB and the tick of FreeRTOS moving with it |
| Light (`led.*`) | **Fake**: the colour is saved and the test can ask for it (`emu::led_red()`… and `emu::led_frames()`, which counts the frames). The **number of lights is the model's** (1 on the ATOM, 25 on the Matrix, none on the Paper, **1 on the T5S3**) and **the ceiling of the channel is the model's too** (0.192.35): **20** on the Matrix panel and **255** on a strip and on the PWM of a backlight —before it was the twenty of the Matrix on all models and the T5S3 stayed at eight per cent—; `emu::led_pixel(i, …)` reads one. **And the role of the light, too** (0.192.35): the T5S3's is `kBacklight` —the glass's, governed by the level of `cfg.backlight`— and the rest are `kLight`, which is what the HAL of each board declares, that is, the *Breathe while charging* row of Settings and the dim are there as on the board. The effects are tested **by moving the clock by hand** (`emu::advance_ms`), which is the same time the kernel reads: a breath of five seconds is looked at in a millisecond | The real `neopixelWrite` and the RMT frame, on the WS2812 or the 25 of the panel at GPIO27; and the glass's light in the window is painted as a light of the strip and not as an illuminated paper |
| Apps and manifest (`boards`) | **The emulator is a board, the one it is told and it is mandatory to tell it**: `--board m5stack-atom`, `m5stack-atom-matrix`, `m5stack-paper`, `ttgo-t-koala`, `lilygo-t5s3-epaper-pro` or `m5-timer-camera-f`, and it answers **that** name (and the family `esp32`, which is not a value of `boards`, docs/40). An app of its model runs without saying `emulator` in the manifest; one of another model comes out listed with the warning and `run` refuses it saying the boards it wants and which one this is. It is the same criterion as on the board, and that is why testing it on the PC means something (docs/40) | `apps` lists it with what it needs and `run` refuses it saying the boards it wants and which one this is |
| Sensor (`imu.read`) | **Fake and in the test's hand**: it answers what the options say (`--imu-*`), and `--imu-fail` is a chip that is not there. What is tested here is the path of the datum —from Lua to the HAL and back to the app— and not the quality of the measurement, which can only be seen on the hardware | The MPU6886 over the internal I2C, with the scales of the manufacturer's sheet (docs/50) |
| Air (`env.read`) | **Fake and in the test's hand**: the Paper's model has a sensor and the ATOMs do not, and the two figures are what `--env-celsius` and `--env-humidity` say; `--env-fail` is a chip that is there and does not answer, which is `E_IO` and not `E_UNSUPPORTED` | The SHT30 over the internal I2C: one command, six bytes and two CRCs (docs/50). **The emulator has no bus**: there is no clock stretching that can be counted, so a sensor that the emulator reads well can be a sensor that the board gives up for dead (it happened on 1/11: `env yes` on the PC and `env no` on the board, docs/50) |
| Keys (`button.*`, `on_button`) | **Fake and in the test's or the mouse's hand**: `emu::press_button(true/false)` presses the main one and `emu::press_key(n, true/false)` any of the keys **of the model** (up to three; one on the ATOM and the Matrix, three on the Paper, none on the T-Koala), and with `--gui` the buttons of the window do the same with a click. The time that is counted is the PC's. The shape, however, is still the Paper's on all models: a compound dial on the **right** face (`centre`, `up` and `down`), that is, an app that chooses by position can be tested on the PC. Making the shape follow the model is what is left of M8 (docs/90) | The ATOM's GPIO39 and the three of the Paper; the T-Koala only has RST, which is not a key, with 10 ms of bounce |
| Touch (`touch.*`) | **A simulated GT911** (`Model::touch`, `emu::Gt911Panel`): the frame of the page, two fingers, the size of the contact and the three transactions of the bus at 100 kHz (**800, 1 830 and 2 550 µs** according to the fingers). **It scans by itself and gives the frame once**, that is, a reader faster than the glass reads "nobody" half of the times (docs/85) | The real GT911: the same protocol, and on top a bus that it shares with the clock, the FRAM and the SHT30, with clock stretching of up to 6 ms from the sensor and possible NAKs |
| LoRa (`lora`, the `lora` app) | **Fake and only on the T5S3** (0.192.49): `Model::lora` and an invented spectrum —three nodes of 868 and a carrier at 433.92— that declares itself above. What it imitates is the contract of the SX1262 and not the wire (docs/50, docs/85) |
| Bluetooth (`bt`, `bt host`) | **Fake, and only where the model's build has it** (0.190.200): `Model::bt` is true on the ATOM, on the Matrix, on the Paper and on the T5S3 —the four that carry NimBLE in their `sdkconfig`— and false on the T-Koala and the devkit. Where there is one, the scan finds a table of devices of this binary —a keyboard, a mouse, a phone, a television and one that does not say what it is called—, with addresses `C0:FF:EE:…` that exist nowhere, and `--bt-scan <n>` chooses how many. `--bt-connected` fakes a phone at the other end of our keyboard and `--bt-type <s>` makes that keyboard type by the real path when it links, which is the only way to test the HID report without a keyboard in hand (docs/50, docs/85) |

**And what survives from one run to the next, checked on the emulator on 3/11 with 0.59.0** and the same
`--state` on every run: `wifi add mynet secret` leaves `nvs/lunoknet/ssid` (`mynet`) and
`nvs/wifidrv/pass` (`secret`), and the next run says **`network: mynet`** before doing anything and
`wifi connect` goes back there; `wifi forget` erases the name and `wifi` says `network: none` again.
**And since 0.200.47 the whole list survives**: `nvs/lunoknet/list` carries the networks and `nvs/lunoknet/last` the pointer, that
is, the next run starts the round with the one that answered —checked with `--wifi-only` changing from run to run—. On the ATOM, an `rtc.bin` started with `ABCD` goes back to zeros
after a run without `--persist` and **is there with `--persist`** (a restart does not power off the domain of the
RTC); on the Paper it is always there. And the time: `--now 1700000000` on the Paper and, on the next run without `--now`,
the line is **`[CLOCK] source rtc epoch …`** and the number has grown with the time the emulator has been
stopped (the battery counts); on the ATOM without `--persist` it goes back to **`source none epoch 0`** and with
`--persist` to **`source soc`**.

**And the bank switcher of the chip is not simulated** (0.190.173): the Paper and the Koala have four megabytes
more of PSRAM behind the `himem`, and on the emulator the model answers **zero** to `himem_bytes` —the bank is
chip hardware, and an emulator that said it had one and could not write to it would be worse than one that does not
have it—: `mem` does not bring out the line and `mem himem` says `this chip has no bank switcher`. On the board, `mem`
gives the free, the total and the window and `mem himem` writes and reads back 32 KB (docs/50, docs/75).

**Checked on the emulator on 31/10 with 0.8.2**, with `--board m5stack-paper --sd <dir>` and a script:
`mem` says `extra memory 4096 of 4096 KB usable, of 8192 KB on the chip (psram)`, `mounts` says
**`mounts: 9`** (with `/rtc` and `/fram` in between, and `/nvs` giving `entries 1`), `mounts` lists
nine with the bytes of each one, and `help` shows `sleep at <epoch seconds>`. The `free heap` line
**is there too since 0.58.0** and gives **the model's number and not an invented one** —`free heap
162728` on the Paper, `338864` on the ATOMs, which is what the board says at the prompt (docs/75)—, because the
emulator carries the book of the two heaps of the memory (see the row of the RAM). And since 0.60.0 the
line of the **`largest block`** is there and says what the free does not say: at the Paper prompt, `free heap
162728` and `largest block 162712` (the whole block minus the header); after an app that asks for memory and its
`sys.gc('full')`, the free goes back to **162728** and the largest block stays at **154416**, which is
the fragmentation that an app of one megabyte leaves (measured on 3/11).

**And the layer of widgets says the same on both sides** (1/11, 0.19.0): a page with layers gives **the six
lines the same** on the emulator with the model's glass and on the Paper —the counts `1 / 1 / 2`, the parent at slot 3, the frame
with no view and `canvas (gone)`—, that is, the composition and the damage that are tested here are the ones that happen
there (docs/95, E-8). The only thing the emulator cannot say is the **time of the ink**, which is precisely what
`docs/95` still has pending.

**What it still does not do.** The fake hardware **already follows the model** —capabilities, lights, number of keys,
sensor, battery indicator, slot and FRAM come out of `emu::model()`—, and what is left is the **shape of
the keys**: the Paper's compound dial is the one of all models, when the ATOM's model should
have a simple one on the top face. Pressing a key **by hand** can be done: with `--gui`, the mouse
on the strip of keys calls `emu::press_key` (and the section of the window says so). The shape of the
keys is in [`90 · Roadmap`](90-roadmap.md), M8.

**And a line of the log that does not fit says so** (0.189.139): the buffer of a line is a hundred and ninety-two characters —it was a
hundred and sixty, and the line of a paint of the panel —the rectangle, the page, the rows, the two milliseconds and the
style— is exactly a hundred and sixty, so it was cut at `... ms of ink before i`— and what does not fit ends in **three dots**.
The owner read that line and asked whether the `(` had ever been closed: it had, and the answer was a cap, not a format
(docs/30, docs/50).

**And the emulator's log is the board's** (1/11, 0.20.0): the same lines with the same shape
(`[I][CFG] /cfg on littlefs (asked for littlefs)`, `[I][UI] view 540x892 at 0,48, 240840 bytes of
canvas`) and the same counters, with one difference that is honest and must be known: **on the emulator the time
of a device is the PC's**. `vfs.list` can cost 40 ms here because of the simulated read of 1 ms per
file. Since 0.22.0 a paint **does cost** what its quality costs —450 ms a `gc16`,
120 a `du`— and since 0.23.0 the bus of the region comes in too, 0.8 µs per byte and 1 100 µs per row,
which is what makes `glass.flush` in `stats` show half a second for a page. What is measured here is
**how many times** something is asked for and which path is taken; what it really costs with the real hardware
is measured on the board (docs/95).

## The heap counter, which here does not come from the same place (0.200.72)

On the board the counts of the heap are fed by IDF's hooks (`CONFIG_HEAP_USE_HOOKS`, called from `heap_caps_malloc` and
`heap_caps_free`). Here there is no IDF, that is, they are fed by the allocator of `pal_host`, which is the lowest point this
side has —and the equivalent place, because on the emulator all the memory that the system and the apps ask for goes through `pal::extra_memory()`—.
The contract is the same (`mem count off|big|all`, the same sums, and "not counted" instead of a zero) and that is why the test of the three
levels is `test_pal`'s, without any board. **What cannot be tested here is that the IDF's hook is linked**, which is what is
looked at with `nm` in the binary of a side: a weak reference does not take any object out of an archive, and the hooks must live in a file that
the linker already takes with it (docs/75, docs/80).

## Working advice

1. Write the app with the emulator, with `--mem-cap` set to the board's number.
2. Move it to the test script in batch mode before touching the board.
3. Flash and test there **only** what the emulator cannot say: time, real memory and the serial port.
4. If something works on the board and not on the emulator, it is a fault of the system and it is fixed; if it works
   on the emulator and not on the board, it is a difference of hardware and it is written down in the board's sheet.

## What must not be done

- Do not add to the emulator any convenience that the board does not have (for example, making `console.read_line`
  return at once). The emulator must be **boring**: if it diverges, it stops being useful.
- Do not use the emulator to hide an `#include <Arduino.h>` that has slipped into the kernel. The `grep` of
  `80 · Build and tests` is what watches over it.
- **Do not do the graphical tests on the user's `DISPLAY`.** The emulator's window opens on a virtual X
  (`xvfb-run -a`) or on an X of its own, and it is closed on finishing; the mouse, the focus and the
  windows of whoever works are not touched.
- **No probe app on the emulator's disk unless the owner asks for it** (14/11). `build/disk/<env>/apps`
  is the disk of the repository: a rubbish app that only serves to look at a repaint
  (`clrcheck` was one) is not left there, not even while the measurement lasts if somebody else has to
  see it. It is measured with an app of the repository, with `--dump` or with a written test; if a new
  app is really needed, **it is asked for first** (docs/40).

## The fake sky (0.192.63)

**The T5S3 model says that it carries a GNSS receiver and the emulator gives it one** (`lib/hal_emulator/src/emu_gps.cpp`), because a
page of the sky without a sky cannot be tested: an empty screen does not distinguish "there is no position yet" from "the driver reads
nothing". What it does is what a real receiver does, with its three phases: **the first second it measures nothing** (the SNR is zero and
there is no sky yet), **at six seconds it has a position** —like a warmed-up M10Q, and little enough not to make a test wait half an hour— and
afterwards **it walks**: a metre and a half per second to the north-east from Plaça de Catalunya (41.387 °N and 2.170 °E), with ten
satellites on its horizon, those it counts for the position, and the time of the sky advancing with the board's clock —minutes and
hours that turn, because a sky that always said the same minute would make the board's clock go backwards on every resynchronisation
(1.0.17)—. The path is **centimetres converted to seven digits of a degree** and not some tenths: with the divisor from before the walk went
a hundred times more slowly than this paragraph says, and the GPS log written by the emulator looked like that of a still board.

**And it speaks NMEA** (26/12/2026): the model writes the five sentences that a MIA-M10Q gives from the factory —RMC, GGA, GSA,
GSV and VTG, with their XOR seal— once per second of the board, from the fix and the sky it has invented, and it hands them to **the
same parser of `hal::nmea` that reads the cable of the board**, which is where the fix, the sky, the time and the count of
sentences of the emulator come from. What is not imitated is the UART —the six seconds and the polling of bauds belong to the
board's driver— and what is the same is everything else: the module is called `MIA-M10Q` and it answers at 38 400 baud. **And since the clock of the sky is another one than the
board's** —the model puts it at 26 November 2026 at 13:30 UTC—, the synchronisation of Settings→Clock can really be seen:
`cfg gpssync on` brings out `[I][GPS] the clock is the sky's: …` with the number that has moved (docs/30, docs/60).

## Looking at the page: `--dump`

`--dump <file>` writes **the whole glass** to a PGM of eight bits per pixel after every paint, that is, the
file that is left is the last screen of the run. It is the way to look at what the system draws from a session that
has no window: `run editor` with `--dump /tmp/p3.pgm` and the PGM is converted with any tool (with Python,
`PIL.Image.open('/tmp/p3.pgm').save('/tmp/p3.png')`). It changes nothing of what the emulator simulates; it lights the glass as
`--gui` does and nothing else.

**`--dump` is never what is on the stack (8/11).** `emu::Options` is a flat structure, without a constructor, and
until 0.151.1 it had no default value: an `emu::Options opts;` was whatever was on the stack, and a rubbish `dump`
is a PGM of the glass **written to a rubbish file name on every paint**. With the 540×960 of the
Paper, each file is exactly 518 415 octets (15 of header and 518 400 of pixels), and more than
forty of them were gathered in the root of the project in an afternoon of tests: five test files that said `emu::Options opts;` and the
line of the `tearDown` that said `emu::Options fresh;`. Now **every field has its default value** (`nullptr`,
`0`, `false`, which is what the global `g_options` already had, which is initialised to zero, so nothing behaves
differently) and every place that declares one says it with braces (`emu::Options opts{};`). The emulator already covered this from the
beginning: `parse()` puts `opts.dump = nullptr` before looking at the arguments.

## The phone: the emulator on Android (26/12/2026)

**The emulator is also an Android app**, in `android/`: the same kernel, the same Lua and the same
emulator HAL, with SDL2's own Android port for the window. The phone is the seventh model of this
emulator, `android-device` (below), and says `sys.emulator` true as the PC does: what is ported is
the band that runs it, not the system.

**What is reused and what is new.** `lib/pal_host` and `lib/hal_emulator` compile with the NDK as they
are, and so do `lib/kernel`, `lib/lua`, `lib/luabind`, `lib/hal` and the portable libraries. The new
pieces are:

| Piece | What it does |
|---|---|
| `android/` | The Gradle project (AGP 8.10.1, Gradle 8.11.1, JDK 17 or newer) with the manifest, the icon, `MainActivity` and the NDK `CMakeLists.txt` |
| `tools/android/sdl2.sh` | Downloads SDL2 2.32.10 into `build/android/SDL2` and its Java classes (`SDLActivity`) into `build/android/sdl2-java`; both are generated and not in the repository |
| `tools/android/make_assets.py` | Assembles `build/android/assets` with the same rule as `make_disk.py`: `disk/` with the contents of `data/` at its root —`res/`, `epub/`—, an empty `data/`, every app of `apps/` without the leavings, and `card/decks/` (the decks of Card Kingdom without their sources). **The splash is the one thing that stays a `.bmp`** (26/12/2026): a `.e4` plane is the glass of one size and the page of the phone is the size of the phone, so the drawings travel as they were drawn and the kernel decodes and centres them on whatever page they land on. **And the tiles of an app travel in the disk**: the bundle does not apply `custom_apps_without` (docs/70), so the packs of Tamagotchi and of Dungeon o'clock —which the T5S3 keeps on the card— are inside the APK and the phone finds them at `/res/tiles/` |
| `MainActivity` | Copies `assets/disk` to `filesDir/disk` and the decks of `assets/card` to the card the first time (the APK has no links and its assets are read-only) **and again on every new APK**: the marker that said «copied once» kept an app changed in the repository from ever reaching the phone —the palette of Tamagotchi kept its old buttons after installing the build— so a stamp of the hour of the install of the package (`filesDir/.disk-stamp`, `PackageInfo.lastUpdateTime`) copies both trees over the old ones, and `copyTree` keeps what the assets do not carry, which is what the apps wrote in `/data` (26/12/2026) and passes `--board android-device --glass … --flash … --state … --sd …` to `SDL_main`; the glass is the screen it is running on, measured from `DisplayMetrics` |

**The board of the phone is `--board android-device`** (26/12/2026), the seventh model of this
emulator and the one the APK passes: the T5S3's glass and finger —the page of 540×960 at 4.7 inches,
already portrait from the boot, the kernel's own 270°— **without its case**: no `RESET`, `POWER`,
`BOOT` or `IO48` and no light, so the window is the page alone, drawn at its physical size in the
middle of the screen. Three options are not asked for on this model and the run forces them:
**`--persist`** (the chip is never unplugged), **`--no-delay`** and **`--no-ink`** (26/12/2026: the
phone has the power of a phone, so the board pays no bus, no boot, no turn, no console baud and no
blink of the panel — the paint is instant and exact, the page is the one that was painted, and the
`gui` that a PC run refuses without the ink is here the only thing a person has).
**Its cell is the cell of the phone**: `MainActivity` listens to `ACTION_BATTERY_CHANGED`, reads
`BatteryManager` (percentage, the voltage it says, the current, its temperature, the cable and whether
it is charging) and hands it to `emu::set_device_battery` through `nativeBattery` (JNI,
`android/app/src/main/cpp/android_device.cpp`); the `IPower` of the model answers from those live
values. The model answers to the names of the six boards, of the bare ESP32 and of `android-device` itself
(`EmulatorPlatform::board_count/board_name`), so an app of the others arrives as on the PC and **an app that is only of the
phone names it** —`"boards": ["android-device"]`—, which is what `tools/check_permissions.py` accepts since 26/12/2026.

**And what Android does not say is not invented** (26/12/2026): `EXTRA_PLUGGED` gives the kind of
supply (AC, USB, wireless or a dock) and `EXTRA_STATUS` the state of the charge, so the charger of
this board answers `adapter`, `USB host`, `wireless`, `dock` and `fast`/`done`/`not charging` with
nothing invented beside them: **the capacity of the cell in mAh, the health, the cycles, the volts of
the cable (`VBUS`), the rail of the system (`VSYS`) and the current the charger puts into the cell are
left unknown** and the pages of Energy show no row for them — a real phone's public API has none of
them, its own files answer `Permission denied` to an app and the charge counter of the phone of the
tests disagrees with its own percentage (4 972 with the cell at 100 %). A `CURRENT_NOW` that the device
does not answer travels as `Integer.MIN_VALUE` so that a zero is never printed as a measurement.
**The speed of the processor is the phone's**: `cpu_mhz()` of this board reads
`/sys/devices/system/cpu/cpu0/cpufreq/scaling_cur_freq` (500 MHz on the phone of the tests) instead of
the model's gear, because the governor of Android is the one that rules.

**The back of the system is the gesture of Android** (26/12/2026): the board has no case and no key
under its glass either, so `MainActivity.onBackPressed` hands the gesture over with `nativeBack` and
`emu::ask_the_back` (`lib/hal_emulator/include/emu/hostback.h`), and the host turn asks the kernel for
`shell::leave_one_page` —the one road out of a page, which is what the circle of the T5S3 takes—. A
gesture goes back one view of the app, closes the app to the page that asked for it, and does nothing
at the launcher, which is the one page that is not left. The gesture of the system is consumed there
and it never closes the activity: the board does not go away with the phone's back.

**The entry is SDL's.** `SDLActivity` loads `libSDL2.so` and `libmain.so` and calls `SDL_main` on its
own thread when the surface is ready. `main_host.cpp` includes `<SDL_main.h>` under `__ANDROID__`
(which renames `main` and asks for C linkage) and the options are the array `getArguments()` returns.
The one library is built by `android/app/src/main/cpp/CMakeLists.txt` with the NDK 28.2
(`arm64-v8a`) and the definitions the emulator environment has in `platformio.ini`
(`LUNOK_GUI_SDL`, `LUNOK_GUI_BY_DEFAULT`, `LUNOK_HOME_APP="home_eink"`).

**The screen is measured in millimetres** (docs/93), and **the page of the phone is the phone**
(26/12/2026). 540×960 at 9.2 px/mm is 58.7×104.3 mm, the 4.7 inches of the panel, and a phone of
1080×2400 px is another rectangle: the glass of this board is the screen measured with that same
ruler, so the page has the proportions of the screen and fills it edge to edge. `MainActivity`
reads `DisplayMetrics` (`xdpi` and the pixels of the screen), asks for a page of
`pixels × 9.2 / (xdpi / 25.4)` and passes it as `--glass <pageH>x<pageW>`, which is the landscape
frame a board declares and which the kernel's 270° turns into the portrait page — on the Xiaomi of
the tests, 1080×2400 at 394 dpi is a page of 640×1422 px, the screen held whole instead of a
letterboxed 540×960 with black bands at the sides. **Everything that is drawn keeps its
millimetres**: a letter of scale 4 is still 28 page px, which the window zooms by `px_per_mm / 9.2`
(about 1.69 on that phone) to the same 2.5 mm of cap height, and a touch target is still 9 mm
because the finger is the finger and not the page. The band of lights follows under the page at
the same zoom, and **the buttons of the case go in a row at the bottom, 9 mm high** on a board that
has any —the phone has none— (1 mm of air between them). SDL2 turns the finger into the mouse of
the window, so the touch goes through the same pump as the PC's click and is walked back to the
page's own pixels. The splash of the bundle is a `.bmp` and not a plane, so the boot decodes it and
centres the drawing on this page, whatever size the phone made it. **The finger counts in the page
that is there**: the GT911 model reports the frame of the glass of the run (`--glass`), so on this
phone it is 640×1422 and not the 540×960 of the T5S3's panel — a chip that kept saying 540×960
refused every point with an x of 540 or more or a y of 960 or more, which was the whole bottom third
and the right of the screen not answering the finger (found on the phone, 26/12/2026).

**The card is a folder of the phone**, `/sdcard/Android/media/org.lunokos.emulator/sd` (from
`getExternalMediaDirs()`), and it is the `/sd` the kernel mounts: the decks and the files the apps
write are there. It is under `Android/media` and not under `Android/data` on purpose: that one is
hidden from file managers and MTP since Android 11, and this one is not, and an app reaches its own
`Android/media/<package>` with no permission at all. **A file put there by the file manager, by the PC
over MTP or by `adb push … /sdcard/Android/media/org.lunokos.emulator/sd/`** is seen by the kernel at
once (tried with a deck copied by `adb shell` and listed by `files` and `card_kingdom`, 26/12/2026).
The flash and the state stay in `filesDir`, which is the app's own private place.

**Build it** —`tools/android/sdl2.sh` one time and then `pio run -e android-apk`, or gradle by hand—, with
the SDK, the NDK 28.2, CMake 3.31.6 and a JDK that has `javac` (the one this machine has by default is
25 and Gradle 8.11.1 needs 21). **The whole recipe, what the build does and what each failure means are
in docs/86**; what belongs here is what the APK is.

On a HyperOS phone the install is refused with `INSTALL_FAILED_USER_RESTRICTED` until **Instal·lació per USB**
is turned on in the developer options; the whole procedure of putting it on the phone is docs/86. **Tried on a Xiaomi 2312DRAABG (Android 15, 1080×2400 at 440 dpi, 26/12/2026)**:
`SDLActivity` runs `SDL_main` of `libmain.so`, a tap opens an app and the board boots to its launcher,
with no error in the log. Until the page became the phone the 540×960 sheet landed 911 px wide (59 mm,
the 4.7 inches of the panel) with black bands above and below; since `--glass` the page is 640×1422
and fills the screen.

**`http` on the phone is the phone's own client** (26/12/2026): an APK has no `curl` to run, so the
request goes to `HttpURLConnection` through JNI (`org.lunokos.emulator.HostHttp`, called from
`android_http.cpp` on a thread of its own while the kernel keeps turning) and the body lands in the
same temporary file `curl -o` writes —`TMPDIR` is the cache of the app, because `/tmp` does not exist
on a phone—, so the rest of the path (the bytes to memory, to a volume, the causes `kTls`, `kTooBig`,
`kStorage`) is the one of the PC. The client speaks https with the trust store of the system, `-k`
what `insecure` asks, the pin of `cert_pem`, ten redirects, GET and the POST with its body and its headers
(`setFixedLengthStreamingMode` and `getOutputStream`, the headers one by one), and the
`usesCleartextTraffic` of the manifest is what lets a page in the clear through. **The Wi-Fi key of the
panel is the same firewall it is on every board**: on a fresh state it is off and no app reaches the
network —`E_NORADIO`—, and the switch is in the card of the bar, where the board's radios are
switched on. **On the phone the three switches come on** (26/12/2026, the owner: *«En la versió
android deshabilita el desplegable superior, habilita tot, Bluetooth, wifi i gps per defecte. Recorda
a treure el gest també»*): the radio of `android-device` is the network of the phone, the keyboard is
the Bluetooth of the phone and the receiver is the one it carries, so the emulator writes
`cfg/wifi`, `cfg/bt` and `cfg/gps` as `on` in the store of the board when it has no word there —once,
so a person who turns one of them off in the Settings app keeps it off—. **And the two cards of the
system do not exist on a phone**: `panel::poll` and `panel_low::poll` answer nothing when the board
is a phone, so neither the drop-down card of the top nor the one of the bottom, nor the two gestures
that pull them out, are the system's there —the two drags stay in the queue and are the page's, which
is what a finger that walks the top or the bottom of an app on a phone expects—. **And the band of the
bottom is not painted either**: `bar::strip_rows()` answers zero on a phone, so the twenty rows of the
strip that hangs the bottom card are the page's and the glass under the bar is all of it. **The radio of
`android-device` is the network of the phone**: `wifi_state()` asks `ConnectivityManager` (a second
of cache) and answers `kUp` while the phone is on a network and `kFailed` when it is not, because the
board has no antenna of its own to be configured with (`--no-wifi` and `--wifi-fail` still take it
away). **And it is the network the phone is on, whatever it is**: `getActiveNetwork()` with
`NET_CAPABILITY_INTERNET` is true for the Wi-Fi, for the mobile data, for a cable and for a VPN, and
the board does not tell them apart — its `wifi` is the word the ESP32 gives the radio, and what it
answers is what the phone has. A Wi-Fi with no way out (a captive portal) claims the capability all
the same; the request fails with `E_HTTP` and `NET_CAPABILITY_VALIDATED` is what would tell them
apart the day that matters. Tried on the phone: the Map downloads its eighteen tiles of Barcelona from
`tile.openstreetmap.org` and draws the city.

**The clipboard of the phone is where a box of text pastes from** (26/12/2026, the owner: *«La placa android
disposa del portapers d'android (has d'implementar poder rebre cadenes de text del portapers d'android al
buffer que tingui cursor de lunokOS ("pegar" de tota la vida) Haurás d'ampliar l'UI per aquesta versió. Una
polsació llarga a una caixa de text enganxa el portapers a la posició del cursor. Aixó només ha d'estar actiu a
la compilació d'android»*): a finger that stays a second on a box of text pastes the words of the clipboard at
the caret —`ui_paste_the_clipboard` in the interpreter, on the `long` the kernel already makes out of a still
finger— and the app hears `on_change` with what the box holds now (docs/30, docs/94). The words come from
`HostClipboard.java`, which reads the `ClipboardManager` of the phone **on its main thread** and waits for the
answer with a latch of two seconds, because Android 10 and up give the clipboard only to the app that is in
front; `android_clip.cpp` copies them into the buffer of the caller. **A kilobyte of clipboard**: a phone's
holds a whole document and the box of this system is not that big (docs/50, docs/75). **And it is the phone's
alone**: on every other board `IPlatform::clipboard()` is `nullptr`, `sys.caps().clipboard` is false and the
long press is the gesture it always was; the model `android-device` of the emulator is the only one with the
device, and there `emu::set_clipboard_text` is the phone a test pretends to have (docs/50, docs/85).

**The GPS of the phone is the receiver of the board** (26/12/2026): the GPS model of `android-device`
answers from the phone's GNSS instead of the invented sky. `LocationManager.addNmeaListener` delivers
the NMEA 0183 sentences of the phone's receiver —the same GGA, RMC, GSA, GSV and VTG that the MIA-M10Q
of the T5S3 says—, `android_gps.cpp` passes them through JNI to a buffer, and `poll()` of the model
feeds them to `hal::nmea`, which is the parser the board's own driver feeds; the fix, the satellites,
the time of the sky and the health counters are therefore the same code and mean the same thing
(`android/app/src/main/java/org/lunokos/emulator/HostGps.java`). **It needs `ACCESS_FINE_LOCATION`**:
the app asks for it the first time it runs and Android refuses the position and the sentences without
it, and the location switch of the phone has to be on — `gps on` answers no and says which of the two
is missing. The chip name is `the phone's GNSS`, because Android does not name the hardware it has,
and the baud is zero because there is no wire. `gps on` and `gps off` subscribe to and unsubscribe from
the phone's receiver, which is what its GNSS spends battery on.

**The notifications of the phone are a device of the board** (26/12/2026, the owner: *«the app has to read every
notification; I think it was a NotificationListenerService, implement it in the android board»*):
`android/app/src/main/java/org/lunokos/emulator/HostNotifications.java` is a `NotificationListenerService` —
the only door Android opens to the notifications of the whole phone— and the manifest declares it with
`android.permission.BIND_NOTIFICATION_LISTENER_SERVICE`. Every notification it hears posted or removed
crosses through `android_notifications.cpp` to `emu::post_notification`, which keeps a queue of sixteen
records and **the shade** —what the phone has right now, the same notification posted twice being one—; the kernel reads
it as the device `hal::INotifications` and Lua as the table `notif` (`notif.caps()`, `notif.list()`, `notif.next()`,
`notif.forget()`, `notif.ask()`, docs/30). **The shade of the phone is `getActiveNotifications()`** and it is asked on
every call, with the label of each package and the sign of its group summary left out —Android posts one to hold a
conversation together and it has no text of its own—; the moment the phone says is brought to the clock of the board
there.

**A record carries every piece the phone gives** (26/12/2026, the owner: *«Amplia l'app de Notifications, vull tota
l'informació que té la notificació»*): `HostNotifications.fieldsOf(StatusBarNotification)` fills **eighteen words** and
they cross as a flat `String[]` —`kFields = 18` on both sides, the same order, one place to read it— which is what
`android_notifications.cpp` turns into a `hal::Notification`: the label, the package, the title, the short text, the
moment, the whole body (`EXTRA_BIG_TEXT`), the lines of an inbox (`EXTRA_TEXT_LINES` joined with ` | `), the subtext,
the channel of Android —its name, looked up in the `NotificationManager` of the phone, or its id— and its importance, the
category, the labels of the actions, the group, the badge (`number`), the bar of progress (`EXTRA_PROGRESS` and its
maximum, or `kNotifIndeterminate`), the colour, and the flags of the record —ongoing, clearable, silent, summary,
foreground—. **The short line of a notification that gives none** is filled from the summary, the lines or the whole body,
in that order: a row of the page that said nothing is a row that lies. The two doors —a notification posted or removed,
and the shade— hand over the same words. **The access is the person's**: Android answers nothing until the app is
granted «notification access» in the settings of the system, and `notif.caps().enabled` says whether it has been granted;
`notif.ask()` is the door to that switch, which `HostNotifications.openSettings()` opens with SDL's context. **And the
service is asked to bind again at the start of the activity** (`HostNotifications.askToBind`, `requestRebind`): with the
access granted and the app closed by Android —or stopped from the settings— the system does not bind the listener on its
own, and the shade is empty although the permission is there (found on the phone).
`emu::forget_notifications()` and `emu::post_notification(...)` are what a test uses to be a phone with notifications of
its own, and `emu::notifications_asked()` says whether the switch was opened from a page.

**And the phone gives a picture of its screen** (26/12/2026, the owner: *«pots implementar
AccessibilityService.takeScreenshot() accesible a Lua ?»*): `HostAccessibility.java` is an `AccessibilityService` —the only
door Android opens to the screen of the whole device— declared in the manifest with
`android.permission.BIND_ACCESSIBILITY_SERVICE` and with `android/app/src/main/res/xml/accessibility_service.xml`, which is
where `android:canTakeScreenshot="true"` says that the service can take the picture; the person turns it on in the
settings of the system and the system binds it. **The picture is `takeScreenshot`**: Android hands it over in a
`HardwareBuffer` on a thread of the caller, `Bitmap.wrapHardwareBuffer` reads it without a copy and the PNG is compressed
out of it; `HostAccessibility.screenshot()` waits for that callback —a latch of five seconds— because the other end is a C
call that has to answer, and `android_access.cpp` copies the bytes into the sink of the kernel four kilobytes at a time
(docs/50). `MainActivity` calls `nativeAccessibilityInit()` with the class and its four methods, the same way as the
notifications. In the emulator `emu::forget_accessibility()`, `emu::set_screenshot_png(...)`,
`emu::set_accessibility_enabled(...)` and `emu::accessibility_asked()` are what a case uses to be a phone of its own, and
the picture a case gives is written into a file by the kernel with the same code a real phone's is.

**And the phone is a launcher** (26/12/2026, the owner: *«add a HOME intent to the android board. To be able to act as
a launcher, list apps, run them...»*): the activity declares a second intent-filter with
`android.intent.category.HOME` and `DEFAULT`, so Android offers the app as a home screen and the person can choose it in
the settings; `HostLauncher.java` answers the rest over `PackageManager` —the apps of a MAIN/LAUNCHER intent as
`packageName<TAB>label`, `getLaunchIntentForPackage` to start one, `resolveActivity` of a HOME intent to know whether
this app is that home, and the two intents of going home and of opening the switch—. `android_launcher.cpp` takes that
class and its methods once and calls them for the kernel, which reads it as the device `hal::ILauncher` and Lua as the
table `launcher` (`launcher.caps()`, `launcher.apps()`, `launcher.icon(id)`, `launcher.run(id)`, `launcher.home()`,
`launcher.ask_home()`, docs/30). **The picture of an app** (`launcher.icon`, 26/12/2026) is the drawable of its launcher
entry —adaptive icons of Android 8 and up are two layers and a mask, and the mask is applied there— rasterised at ninety-six
pixels a side and compressed as a PNG, which crosses as the bytes of the picture and which the app writes into its own
ground. `emu::set_launcher_apps(...)` and `emu::set_launcher_icon(...)` are the phone a test pretends to have. **And the whole list
needs the question written in the manifest** (26/12/2026, the owner: *«perquè no surten totes les apps?»*): from Android 11 an
app sees only the packages it asks for, so a drawer that does not declare `<queries>` with the `MAIN`/`LAUNCHER` intent gets
the dozen apps that are visible by accident —its own and the ones it shares something with— instead of the two hundred the
phone has. The door gives up to 256 apps (the shelf of the records lives in the extra memory, docs/75).

**And the page comes back from behind another app** (26/12/2026, the owner: *«Al tornar a lunokOS des d'una altra app... l'app
lunokOS es queda en negre»*): while an app of the phone is in front, SDL backs the EGL context of the window up and tries to
restore it on return, and what the texture of the page held is lost —while the plane of the window (`g_pixels`), the last page
the band drew, is this emulator's own memory—. `gui_sdl.cpp` uploads that plane again into the texture when the window is
exposed and when SDL says `SDL_APP_DIDENTERFOREGROUND`, and redraws: before, nobody asked for a page and the drawer came out
when the clock of the bar happened to paint the minute.

**What the phone does not have yet.** The console is stdin/stdout and Android has no tty: the shell is the
`shell` app on the glass. Only the first finger arrives (SDL's synthetic mouse); the GT911 of the
model counts two. The web server of the model, the mDNS, the Bluetooth, the LoRa and the sky are the
emulator's own fakes. The light and the storage of the phone are not read: the model's are (the cell,
the charger and the speed of the processor are the phone's, above).
