# 50 · HAL and boards

### The notifications of the phone (26/12/2026, docs/30, docs/85)

**`INotifications`** (`hal/notifications.h`): a device of the model that is a phone and of no other board, so
`IPlatform::notifications()` answers `nullptr` everywhere else and `kCapNotifications` does not turn on. It is **a stream
and a state**: `next()` takes the oldest record out of the queue and `forget()` throws the rest away, and `list()` is
**the shade** —the notifications the phone has right now, newest first, the snapshot a page that lists them draws—.
`caps()` says whether the person granted the app the access to the notifications of the phone, which is the difference
between «nobody has written to me» and «the access is not given», and `ask()` opens the switch of the system where it is
granted. On Android the queue is filled by a `NotificationListenerService` (`HostNotifications.java`) and the shade is
its `getActiveNotifications()`; in the emulator both are fed by `emu::post_notification` (docs/85).

**A record carries every piece the phone gives** (26/12/2026, the owner: *«Amplia l'app de Notifications, vull tota
l'informació que té la notificació»*): `app` (the package), `label` (the name the phone calls it), `title`, `text` (the
short line), `big_text` (the whole body of a big text), `lines` (the lines of an inbox, joined with ` | `), `subtext`,
`channel` (the name of the channel of Android, or its id), `category`, `actions` (the labels of its buttons, joined with
` | `), `group`, `when_ms` —the moment it was posted, in milliseconds since the epoch—, `number` (the badge),
`progress`/`progress_max`, `color`, `importance` (0 `none` … 5 `max`, -1 when the phone does not say), the bits of
`flags` —`kNotifOngoing`, `kNotifClearable`, `kNotifSilent`, `kNotifGroupSummary`, `kNotifIndeterminate`,
`kNotifForeground`— and `removed`. A record is a kilobyte and a quarter, which is why the shelf that `notif.list()` fills
lives in the extra memory and not on the stack (docs/30, docs/75).

### The launcher of the phone (26/12/2026, docs/30, docs/85)

**`ILauncher`** (`hal/launcher.h`): the second device of the model that is a phone, `IPlatform::launcher()` and
`kCapLauncher`. It answers what a home screen needs: `list()` copies the apps that have a launcher entry into records
of `{id, label}` —a list and not a stream, because a page draws a grid of them—, **`icon(id, out, cap)`** copies the PNG
the phone drew for the icon of one of them —with `cap` zero it is only how many bytes it has—, `launch(id)` starts one by
its package name, `home()` goes back to the home screen of the phone, `ask_home()` opens the switch where the person
chooses it and `caps()` says whether this app already is that home. On Android it is `HostLauncher.java` over
`PackageManager`; in the emulator, `emu::set_launcher_apps` and `emu::set_launcher_icon` are the phone a test pretends to
have (docs/85).

### The accessibility service of the phone (26/12/2026, docs/30, docs/85)

**`IAccessibility`** (`hal/accessibility.h`): the third device of the model that is a phone, `IPlatform::accessibility()`
and `kCapAccessibility` — so `sys.caps().accessibility` and the `access` table exist on the phone and nowhere else.
`caps()` says whether the person turned the service on in the settings of Android and whether it can give a picture of the
screen, `ask()` opens the switch where it is turned on and `screenshot(sink)` gives **the PNG of the whole screen written
into a sink as it arrives**. **A sink and not a buffer** (docs/75): a screen of a phone is a megabyte or two and the free
memory of this board is a hundred and sixty kilobytes, so the kernel opens the file and writes the pieces; the JNI of the
phone copies them from the block of Java four kilobytes at a time. On Android it is `HostAccessibility.java`, an
`AccessibilityService` whose file (`res/xml/accessibility_service.xml`) declares `canTakeScreenshot`; in the emulator a
case gives a PNG and `emu::set_screenshot_png` is the phone it pretends to have (docs/85).

**`bound` is the second question and it is not the same one** (27/12/2026, the owner: *«l'app phoneui funcionava ahir,
ara no...si polso home, no fa res»*): the switch of the settings may say «on» over a service that Android keeps in its
list of crashed ones —the process was killed and the system does not bind it again until the person turns the switch off
and on— and then every door answers nothing. `caps().bound` is `live != null` in `HostAccessibility.java` and
`emu::set_accessibility_bound` is the phone of a case that says «on» and gives nothing (docs/85, docs/86).

**And the tree of its windows** (27/12/2026, the owner: *«Usem les funcions d'asistencia d'android per obtenir
l'estructura de les apps i poder interactuar amb els controls UI enviant-los events. També servirà perqué un LLM gstioni
el teléfono»*): the same service declares `canRetrieveWindowContent` and `flagReportViewIds`, and `tree(out, cap, wrote)`
gives the walk of the window in front as **text**, one line per node —`id`, parent, depth, class, text, description,
resource, rectangle and flags— because the tree of a screen is a hundred nodes and a table of C structs would be a
format of this board and not what the phone says (docs/30, docs/50). `act(id, what, text)` is `performAction` of the
node with that identifier —`click`, `long_click`, `set_text`, `scroll_forward`, `scroll_backward`, `focus`— and
`global(what)` is `performGlobalAction` —`back`, `home`, `recents`, `notifications`—. The identifier is the place of the
node in that same walk, so the traversal of `tree` and the one of `act` are one function of the file of Java. In the
emulator a case gives a tree and `emu::set_accessibility_tree` is the phone it pretends to have, `emu::accessibility_action`
is the last event it was told to send (docs/85).

**And the picture of the phone is not the phone's tree**: the rectangle of a node is in the pixels of the screen of the
phone (1080 × 2400) and the page of this board is 540 × 960, so the page that draws the tree prints the rectangle and
the picture is the job of the Screenshot app (docs/85, docs/86).

### The clipboard of the phone (26/12/2026, docs/30, docs/85, docs/90)

**`IClipboard`** (`hal/clipboard.h`): the last device of the model that is a phone, `IPlatform::clipboard()` and
`kCapClipboard` — so `sys.caps().clipboard` is true on the phone and false on every other board of this project.
**One call and nothing else**: `text(out, cap)` writes the words a person copied in the phone as a C string, cut at the
ceiling of the caller, and answers how many bytes it wrote —zero when there is nothing copied or the phone does not give
it—. A `ClipboardManager` of Android gives them only to the app that is in front, and that is exactly when a finger is on
the page of this board: the long press of a box of text asks for them (`HostClipboard.java`, the JNI in
`android_clip.cpp`, and the emulator's `emu::set_clip_bridge`). **The emulator keeps the words of a case**:
`emu::set_clipboard_text` is the phone a test pretends to have, and a run of the PC with no such thing has an empty
clipboard, so a long press does what it always did (docs/85).

### The microphone of the phone (27/12/2026, docs/30, docs/85, docs/86)

**`IMicrophone`** (`hal/microphone.h`): the fifth device of the model that is a phone, `IPlatform::microphone()` and
`kCapMicrophone` — so `sys.caps().microphone` is true on the phone and false on every other board of this project.
**The calls**: `allowed()` —the `RECORD_AUDIO` of Android, which the person grants once—, `start(hz)` —open the
recorder at that rate, one channel and sixteen bits a sample—, `read(out, frames)` —what has been said since the last
call, and it never waits, which is what lets a page record in its own loop—, `stop()` and `recording()`. **And the two of
Ogg Opus** (27/12/2026): `opus()` —whether one recording is a file of Ogg Opus and not samples— and `file(out, room)` —
the bytes of the file once the recorder has closed—, which is what the phone of Android 10 and on answers. On Android it
is `HostAudio.java`: `MediaRecorder` with `OutputFormat.OGG` and `AudioEncoder.OPUS` writing `voice.ogg` in the cache of
the app, and on a phone of before API 29 an `AudioRecord` on a thread of its own with the samples in one array; the JNI
is `android_mic.cpp` and the emulator keeps a **square wave of a case**: `emu::set_mic_tone` is the sound a test pretends
to hear, `emu::set_mic_allowed` the permission it pretends to have and `emu::set_mic_opus` the phone that writes Ogg —
sixty-four bytes that begin with the mark of the container— (docs/85, docs/86). **The sound is not a static array of the
kernel**: the block of a recording —a hundred and twenty-eight thousand bytes for an Ogg file, four hundred and eighty
thousand for the samples of a WAV— is asked from the extra memory at the first `start` of a board that has a microphone
—no firmware of paper pays for a part it has not got— and given back on the next boot (docs/75).

### The camera, the web server and mDNS (1.1.0, docs/47)

Three new interfaces in the HAL, all with the usual rule —**a board that does not have it answers `nullptr` and the
capability does not turn on**—:

- **`ICamera`** (`hal/camera.h`): a sensor that gives **a frame loaned and not copied** (`camera_frame` +
  `camera_release`), its controls by name (`CameraKnob`, the single table of docs/47) and the `camera_sleep` that turns it
  off so as not to drain the cell. The wiring of the sixteen pins belongs to the board (`CameraWiring`,
  `esp32_camera_with`), and the driver is the official component `espressif/esp32-camera` (docs/80).
- **`IWebServer`** (`hal/web.h`): the service, with the kernel's **handler** (`web_set_handler`) called on the server
  task, and the **pump** (`web_park`/`web_take`/`web_answer`) for the routes that the app's turn answers. On the board it
  is `esp_https_server` with `CONFIG_ESP_HTTPS_SERVER_ENABLE`; in the emulator, a host socket (docs/85).
- **`IMdns`** (`hal/mdns.h`): this board's name on the local network, a service with its TXT (four pairs at most) and the
  question of who is there. On the board it is the component `espressif/mdns`; in the emulator, a registry.

And two more doors in `INet`: **`wifi_ip`/`wifi_rssi`**, which is where the board is and with what signal (what a camera
publishes when mDNS does not arrive). **The access point is not there yet** —owner: *"we will do the ap too.... but not
now"*—: it will be `ap_start/ap_stop/ap_ip/ap_clients` and the mode `WIFI_MODE_APSTA` that provisioning already uses.

**The board's name** comes from a single place: `hal::the_board_name()` (the last two bytes of the Bluetooth eFuse) and
what makes `sys.name()`, mDNS and the Bluetooth keyboard all say the same thing. The ESP32 HAL installs it in
`esp32_caps()`, which is where every band of the chip passes.

## Two layers underneath, not one

- **HAL** (*Hardware Abstraction Layer*): the **devices**. Clock, disks, network, power, light,
  button, sensor. Each board implements the ones it has.
- **PAL** (*Platform Abstraction Layer*): the **system underneath**. Event queue, console,
  monotonic clock, reset. Each operating system (FreeRTOS or POSIX) implements one.

If something is "a device that can be plugged in", it is HAL. If it is "a way of doing queues", it is PAL.

## HAL interfaces

They are all classes with pure virtual functions, without dynamic memory and without exceptions. A board
that does not have a device returns `nullptr` and its capability is `false`.

| Interface | What it abstracts | Lite | Matrix | Paper | T-Koala | Emulator |
|---|---|---|---|---|---|---|
| `IClock` | wall-clock time, monotonic clock, **a single** alarm, and retaking the time from the chip | ✓ | ✓ | ✓ (**with the BM8563**: the time survives the cable, the chip arms the wake and corrects the counter after every sleep) | ✓ | ✓ |
| `IStorage` | a mounted volume: stat, list, open, read, write, seek, close, remove, mkdir, rename, space, **`flush`** (0.189.18: whatever the backend has half done; in the emulator it is a `sync()` of the PC and on the ESP32 there is none linkable, because every file is closed inside the call that writes it) | ✓ | ✓ | ✓ | ✓ (LittleFS and card) | ✓ |
| `IKeyValue` | keys and values, exposed as files under `/nvs`, and **`commit`** (0.189.18: the shutdown asks for it before cutting the power, and the board's backend already does it on every `set`) | ✓ | ✓ | ✓ | ✓ | ✓ |
| `INet` | the radio: connect, scan, provisioning, NTP and a page | ✓ | ✓ | ✓ (tried on the board) | ✓ (the same code; still to be tried on the board) | **the radio is fake and the page is not**: `curl` really downloads it (docs/85) |
| `IPower` | battery, sleep (**only on the boards that do it**: `board::sleeps()` is false on both ATOMs since 0.200.75), **turning off** (really cutting the power), processor speed, and whether deep sleep is a **power-off**; **`can_power_off()`** (0.189.18) says whether the board has the power in hand **without trying it**, so that the shutdown does not spend a card's standby on a board that cannot be turned off; **`can_sleep_on_idle()`** (0.190.272) is another question —whether the idle policy can put it to sleep— because "sleep is a power-off" and "sleep saves the board" are not the same, and confusing them left the T5 without `Sleep after` | **speed and that is all** since 0.200.75 (**it does not sleep**: neither light nor deep, `board::sleeps()` is false); **it cannot be turned off**, it does not have its own power; `on_a_cable()` says whether the charger sees a good input (the `VBUS_STAT` of the `BQ25896`, 1.0.3) | ✓ (the same) | ✓ (battery and sleep; deep sleep turns it off; `power_off` does **the manufacturer's sequence**: disarms the clock chip, waits 600 ms, takes **GPIO23** low (panel), **GPIO5** (ports), **GPIO2** (main power) down and puts the chip into deep sleep, that is, only the button turns it back on) | ✓ (the battery through the **BQ27220** and the cable through the **BQ25896**; deep sleep is an ESP32 sleep and **not** a power-off, but `can_sleep_on_idle` says yes; `power_off` cuts the charger's **`BATFET`** and **cannot do it with the cable plugged in**, which is the manufacturer's rule; the shutdown sets the light to zero, takes the panel rails down and holds the resets of the touch and of the LoRa, like its `ui_sleep()`) | ✓ (sleep and speed; **there is no battery indicator** and it cannot be turned off) — the Koala **does** sleep (0.200.75) | fake (the Paper's model ends the process; **the two ATOM models do not sleep**, `Model::sleeps`) |
| `ILed` | a light or a strip: how many there are, the channel's ceiling, drawing | 1 | 25 | — (it has none) | 1 (green LED on GPIO5, on/off only) | the model's: 1, 25, 0 or 1 |
| `IInput` | the keys: how many there are, whether one is pressed and for how long | ✓ (1) | ✓ (1) | ✓ (3) | — (no key; the button is RST) | ✓ (the model's) |
| `IImu` | acceleration, rotation and temperature of the inertial chip | — | ✓ | — | — | fake |
| `IA2dp` | **the radio that sends sound** (0.200.75): find the Classic speakers, bond to them and compose the tone that plays —never receive it, which would be the *sink* side and this build does not carry it— | ✓ (**only the Bluedroid band**, `m5-atom-lite-bluedroid-idf`; the rest of the bands return `nullptr` and the `a2dp` table of Lua is not there) | — | — | — | — |
| `ISensor` | the air: relative temperature and humidity | — | — | ✓ (**SHT30**, on the internal I2C; it is measured when asked and has no state) | — | fake (the Paper's model) |
| `ISurface` (over an empty `IDisplay`) | the screen: the size, the drawing modes and waiting for the ink | — | — | ✓ (e-ink **IT8951E**, with `init`, `du`, `gc16`, `gl16`, `glr16`, `gld16`, `du4` and `a2` and the `engine flag` line of the log) | — | ✓ (the model's screen, with `--display` and the window with `--gui`, docs/85) |

The whole contract, with all the functions and the comments that explain them, is in
`lib/hal/include/hal/hal.h`. **When this document and the header do not say the same, the
header wins**: here is the why of the decisions, not a copy of the signatures.

```cpp
class IPlatform {
 public:
  virtual const char* id() const = 0;      // "m5stack-atom", "m5stack-atom-matrix"; in the emulator, the model
  virtual const char* family() const = 0;  // "esp32": what a manifest means by "esp32"
  virtual bool emulator() const = 0;       // true only on the PC
  // The boards this band answers for: its `id()` and that is all, also in the emulator,
  // which answers the model it has been told to be. It is against this and the family that
  // `boards` is compared (docs/40).
  virtual uint32_t board_count() const { return 1; }
  virtual const char* board_name(uint32_t index) const {
    return (index == 0) ? id() : nullptr;
  }
  // **The board's power, taken before anything else** (0.189.24): a board that keeps itself powered
  // with a pin receives this call on the first line of the boot; the one that does not, does nothing (docs/50 § "Turning off
  // everything that can be turned off"). It is idempotent and it cannot fail.
  virtual void hold_the_power() {}
  virtual const Caps& caps() const = 0;
  virtual uint32_t heap_limit_kb() const = 0;
  virtual IClock* clock() = 0;
  virtual IStorage* storage(const char* mount) = 0;   // "/littlefs", and "/sd" where there is a slot
  virtual IKeyValue* nvs() = 0;
  virtual INet* net() = 0;
  virtual IPower* power() = 0;
  virtual ISurface* display() = 0;   // nullptr on the boards without a glass (the ATOMs and the T-Koala)
  virtual ILed* led() = 0;
  virtual IInput* input() = 0;
  virtual IImu* imu() = 0;
  // **The radio that sends sound** (0.200.75): it is not a pure function because hardly any board has it, and a band that does not
  // carry it must write nothing —the same rule as the LoRa and the GPS, with a `nullptr` as the default answer— (docs/30, docs/50).
  virtual IA2dp* a2dp() { return nullptr; }
};
```

Three decisions that hold for all the interfaces:

- **Nobody waits for the hardware.** The radio, the scan, provisioning, NTP and one more download
  start and **return at once**; the kernel asks how it is going on every turn. A call that stays
  waiting for a chip is a prompt that does not respond (docs/30, docs/60).
- **Nobody reserves memory.** The buffers are fixed and of a known size; when there are none, the error
  is returned as a value and it is said. The budget is in docs/75.
- **A single alarm.** `arm_wake` arms the next deadline and that is all: two alarms mean that one
  of them will not be met (docs/60).

## What belongs to the chip and not to the board

A board is not only a chip, but everything that belongs to the chip is the same on all the boards of this
project, and writing it twice is writing it twice. It lives in **`lib/hal_esp32/`**, and a board
library copies nothing from it: it uses it and states the pins.

| In `lib/hal_esp32/` | Why it belongs to the chip |
|---|---|
| `esp32/caps.h` | The capabilities that the chip has on any board: console, ANSI, the SoC clock and its alarm, NVS, both sleeps and the radio with provisioning and page. A board **inherits them and only adds** what it has of its own |
| `esp32/storage.h` | LittleFS over the data partition, found by its label |
| `esp32/nvs.h` | The key-value store over the `nvs` partition |
| `esp32/clock.h` | The SoC clock and the epoch in RTC memory, which survives deep sleep |
| `esp32/power.h` | Both sleeps, the RTC timer and the three processor frequencies. It receives which pin wakes the chip, or none |
| `esp32/gpio_keys.h` | The **reader** of keys on a GPIO: active low, without interrupt, 10 ms of debounce. **The chip has no key**: which ones there are, on which pin and on which face is stated by the board's table |
| `esp32/ws2812.h` | The **controller** of a WS2812 strip through RMT. **The chip has no light**: the pin and how many there are are template parameters that the board sets (the buffers are the size of that board's strip, docs/75) |
| `esp32/net.h` | The radio: `esp_wifi` directly, scans, provisioning (AP and Bluetooth), NTP and a page with TLS |
| `esp32/sd_card.h` | A card in the board's **slot**: FATFS over SPI and the file calls. **The chip has no slot**; the four pins and the SPI host are stated by the board. The Paper's card and panel share a bus |
| `esp32/i2c.h` | The I2C bus: a pair of pins and the two transactions that all these chips speak (write, and write a register and read it back). **The chip has no chip hanging from it**; what is on the line is stated by each board |
| `esp32/bm8563.h` | The **battery-backed clock** of this family of chips: time in BCD, the VL bit that says whether it has lost the battery, and the write. The board states the address and the bus |
| `esp32/rtc_clock.h` | The pattern of any board with a battery-backed clock on top of the chip's one: the SoC counts (monotonic and alarm) and the chip remembers (it is read at boot and written on every `set_epoch`) |

The line that separates the two libraries is this: **if the code does not know which board it runs on, it
belongs to the chip; if it has to know a pin, a partition label or how many lights there are, it belongs to
the board.** And what the chip **does not** have is any key and any light: what is in `hal_esp32` are the
**readers and the controllers** of what a board attaches there, not the devices. That is why `esp32_caps()`
does not say `input` or `led`, and each board that really has them says so.

## The board's identity

The identity is not inside any HAL: it is a library of its own per board, in `lib/board_<id>/include/board/`,
with two headers of a fixed name:

| `board/identity.h` | What it says |
|---|---|
| `id()` | the board's name: `m5stack-atom`, `m5stack-atom-matrix`, `m5stack-paper`, `esp32dev`, `ttgo-t-koala`, `lilygo-t5s3-epaper-pro` and `m5-timer-camera-f`; in the emulator, the model it has been told it is |
| `family()` | the chip: `esp32`, and it holds for the seven boards. **It is not any name of `boards`** since 1.0.5: a manifest states the board by its name (docs/40) |
| `emulator()` | true only on the PC, and it is what says that the board under `id()` is fake |
| `led_count()` | how many lights: 1 on the Lite, 25 on the Matrix, none on the Paper, 1 on the T-Koala, 1 on the T5S3 (the charger's) and 1 on the TimerCamera. **On the DevKit ESP32 it is 1 and there is no light on the board**: the driver's frame is a template over this number and zero is not a frame, that is, `led.play` writes to a pin with nothing behind it. **In the emulator it is not there**: the number of lights is stated by the model (`emu::model().lights`: 1 on the Lite, the T-Koala, the T5S3 and the TimerCamera, 25 on the Matrix and 0 on the Paper) |
| `led_max()` | the ceiling of a channel: 255 on the Lite, the T-Koala, the T5S3, the TimerCamera and the DevKit (and 0 on the Paper, which has none); **20 on the Matrix**, which is M5Stack's number because more brightness heats the acrylic |
| `has_imu()` | whether the board carries an inertial sensor |
| **`LUNOK_GLASS`** | **whether this build carries a screen**, and it is a `#define` and not a function: 1 on the Paper, the T5S3 and the emulator; 0 on both ATOMs, the DevKit ESP32, the T-Koala and the TimerCamera |

The emulator has something no board has: **`models_count()`, `model(i)` and `default_model()`**, the six models
it knows how to be —`m5stack-atom`, `m5stack-atom-matrix`, `m5stack-paper`, `ttgo-t-koala`, `lilygo-t5s3-epaper-pro` and
`m5-timer-camera-f`—. It does not answer all of them at once:
the person tells it which one it is (`--board m5stack-paper`, and **it must be said**: the emulator does not choose a
board) and `id()` and `board_name()` answer **that one**, so that an app is accepted or refused on the PC just as on the
board (docs/40, docs/85). `sys.emulator` is still true: the name is that of a board that exists and the
hardware underneath is fake.

The fake hardware **follows the model** that the emulator has received —capabilities, number of lights, number of
keys, sensor, battery indicator, slot and FRAM all come from `emu::model()`—, so that an app that asks for more than
its board has does not find it in the emulator and does not believe a fake number. The only thing
that is still common to the four models is the **shape of the keys** (the Paper's composite dial: left face,
`centre`/`up`/`down`), and that is what is left in M8 (docs/90).

`board/impl.h` drags in the real headers (the HAL of this board and its PAL), and only
`src/board_link.cpp` includes it.

### `LUNOK_GLASS`: the screen and what hangs from it (0.179.9)

**A `#define` and not a function, because the question is asked before the compiler.** `LUNOK_GLASS` is the only thing in
the identity that cannot be a function: what it decides is **which translation units exist**, and a function cannot
take a file out of a build. The real question —whether the board that runs has a screen— is still the HAL's
(`kCapDisplay`, and `sys.caps` answers it), and `hal/hal.h` includes `board/identity.h` and blows up with an `#error` if an
identity does not say which of the two values it is, so that a new board that forgets it does not get compiled in
silence as a system without a page.

| What | With `LUNOK_GLASS 1` | With `LUNOK_GLASS 0` |
|---|---|---|
| `kernel/ui.cpp`, `font.cpp`, `book.cpp`, `splash.cpp`, `display.cpp`, `bar.cpp`, `touch.cpp`, `orientation.cpp` | the whole file | the file is empty |
| the `epub`, `zip`, `inflate`, `ttf` and `img` libraries | in the build | **not a single byte is linked** (`qr` does: a QR is printed as text) |
| the Lua bridge | all the tables | **the same tables, and they answer** (0.190.183): `ui.label(...)` returns `nil, {code = "E_UNSUPPORTED", message = "this board has no display"}` instead of not existing, because an API that disappears tells a lie about the system (the owner: *"The API should be the same for everyone, otherwise what is the point?"*) |
| the console's commands | all of them | all of them, and the page ones answer what is true: `splash` says `no glass on this board` and `cfg keyboard` says that this build carries none; `lua`, `run`, `apps`, `mem`, `net` and the rest do not change |

**And what the system still calls from a page that is not there answers from a single file** (`kernel/src/no_glass.cpp`):
an `attach()` that does nothing, a bar that says nothing, a finger that is not there. It is what makes the shell and the
kernel not have to ask which board they are on at every line: the path without a screen is the same code with the
short answers.

**And every new door of the shell must have its answer there, or the five boards do not link** (0.189.141): `display.cpp`
is all inside `#if LUNOK_GLASS`, that is, a call that `shell.cpp` makes to `display::` —`surface()`, the one that says
whether there is a screen to go back to with the panel's home— exists in the code and **has no definition** in this build:
it compiles and does not link, and what you see is `undefined reference to 'kernel::display::surface()'` in a
`pio run` of the Atom. The six builds are what watches over it (docs/75, docs/80).

**The price, measured** (11/11, `pio run` of the five boards, `firmware.bin`): the ATOM Lite and the DevKit ESP32 go from
**2 302 464 B to 2 105 456 B** (−197 008 B, 8.6 %), the Matrix from 2 302 576 to 2 105 536 and the T-Koala from 2 378 240 to
2 172 960 (−205 280). The 2 621 440 B slot goes from **319 KB free to 516 KB**: half of what the page that these four
boards cannot show used to take up (docs/75). **And since 0.190.183 the Lua bridge is not saved either**: 79 KB of code and
840 B of RAM on the ATOM come back to the build so that the tables are there and answer, that is, the real saving is the
page and not its API (docs/30).

**And it can be seen on the PC**: the emulator's identity is `#ifndef LUNOK_GLASS / #define … 1`, that is,
`PLATFORMIO_BUILD_FLAGS=-DLUNOK_GLASS=0 pio run -e emulator` makes an emulator without a page —the same kernel, the same
shell, the same interpreter— and it is the way of seeing what a board without a screen boots without flashing a chip
(docs/80, docs/85).

**How a board is chosen, without any `#ifdef`.** Each environment of `platformio.ini` adds
`-Ilib/board_<id>/include` and does a `lib_ignore` of the other identities, that is, each build sees
**exactly one**. Two precautions that this mechanism imposes:

- **The identities must be inside `lib/`.** PlatformIO's dependency finder only follows
  headers that belong to a library: with `board/impl.h` in a project directory, the finder
  did not see `hal_atom` and the build blew up with `hal_atom.h: No such file or directory`. Now it fails **loudly**,
  which is what is wanted.
- **`lib_ignore` must be complete.** PlatformIO puts the libraries' `-I` **before** those of the
  `build_flags` (`piolib.py`: `PrependUnique(CPPPATH=…)` against the `Append` of the flags), that is,
  two `board/identity.h` headers on the path would be decided by order and in silence. With `lib_ignore` there
  are not two.

**The Matrix is not a PlatformIO board**: both environments write `board = m5stack-atom` because the
chip, the flash and the partition table are the same, and that name cannot tell them apart. That is why the
Matrix's identity says `m5stack-atom-matrix`, and an app that has to choose a hardware path has a name
to do it with (docs/40).

**The T-Koala is a board of its own in PlatformIO**, `boards/ttgo-t-koala.json`, because the WROVER-B is not
any of the modules that the platform carries with PSRAM: the file states the 40 MHz QIO flash, the QSPI
PSRAM, `BOARD_HAS_PSRAM` and the chip's cache fix. The identity is `ttgo-t-koala` and the HAL is
`lib/hal_tkoala/`, which only adds what is its own: **green LED on GPIO5** (a normal LED, not a WS2812:
it is on or off, and the colour the app asks for does not fit), **no key that the firmware can read** (the only button is RST, which
restarts the chip) and **microSD card on the HSPI pins** —CS 15, SCK 14, MOSI 13, MISO 12—,
which is the group that the manufacturer's silkscreen puts next to the slot. The PSRAM is the
WROVER-B's: the chip has 8 MB and the ESP32 maps 4 of it, and `heap_limit_kb()` answers 4 096 only if the chip
answers that it has it; a WROOM-32 version without PSRAM falls to zero and does not promise memory that is not there.
**The battery is not announced**: the board has a charger and a connector, but the divider is not documented
by the manufacturers and no reading has been taken on the hardware; the field sheet of docs/95 is where it will be closed.

**And the mounts are what they are**: the chip's `/rtc`, the flash at `/littlefs` and the card at `/sd`, and nothing
else. This board **has no FRAM**, and the path that the Paper uses —"if it is not the flash, try the card"—
gave `/fram` the whole card: a raw memory that does not exist there, with somebody's files under a
name that promises 256 bytes. `storage()` answers each mount by its name and returns `nullptr` for the rest, that
is, `ls /` and `mounts` show neither `fram` nor anything that the board does not have (docs/70).

### A whole page in `gl16` and the task watchdog (1.1.21)

What the board showed: a whole page painted in sixteen greys (`[I][UI] paint 0,0 540x892 mode 3 gl16`) and, behind it,
`task_wdt: Task watchdog got triggered … CPU 0: epd_prep, CPU 1: epd_prep`, again and again every five seconds.

It was not any hang: **the two `epd_prep` threads of epdiy run at the highest priority while they write a frame** —it is how the
LCD peripheral asks for the lines— and the IDLE task of both cores does not run while it lasts. A whole page in `gl16` on this screen
is of the order of ten seconds, that is, the five-second watchdog always falls there. Two things:

- **`CONFIG_ESP_TASK_WDT_TIMEOUT_S=30` in this band** (`sdkconfig.defaults.lilygo-t5s3-idf`), the number that the camera already had.
  It is not `PANIC`: the watchdog speaks and the board does not restart. It still watches over a real hang, which would last much longer.
- **And epdiy now has its own deadline** (`lib/epdiy/src/output_lcd/render_lcd.c`): five seconds waiting for the turn of a line and eight
  waiting for the frame. Before, if the peripheral really stopped, the threads spun forever and the wait for the frame was
  `portMAX_DELAY`: what was left was a dead board that only came out of it by restarting. Now the frame is given up for lost, it is said in the
  log and the system carries on.
- **And the panel's current does not drop halfway through a paint** (`Epd47::painting_`): `poll()` cuts the voltages when the screen
  has been silent for two seconds, and a long paint cannot be left without rails along the way.

### The M5Stack TimerCamera-F, the first board with a camera (1.0.20)

**It is not any board of the platform**: it is `boards/m5-timer-camera-f.json`, an ESP32-D0WDQ6-V3 with **4 MB of QIO
flash at 40 MHz and 8 MB of QSPI PSRAM** (the chip maps four), because the module is not any of the ones the platform
carries with PSRAM. The identity is `m5-timer-camera-f` and the HAL is `lib/hal_timercam/`, and everything this band
adds comes **from the manufacturer's sheet** (`docs.m5stack.com/en/unit/TimerCamera-F`, its PinMap table, the schematic
`Sch_M5TimerCAM` and its own library `m5stack/TimerCam-arduino`): nothing is a measurement of this table.

- **The power latch is GPIO33 and the firmware has to hold it**: the cell reaches the chip through a latch, and the
  HAL sets it high in the platform's constructor —before `app_main`— and takes it low only to turn itself off. A board
  that boots and does not set it turns itself off within two seconds of unplugging the cable (docs/50).
- **The status light is GPIO2**, a flat LED like the T-Koala's: `led_count()` 1, `led_max()` 255 and the colour is lost
  because the hardware does not have it.
- **The cell goes behind the manufacturer's divider** (GPIO38, ADC1 channel 2): its library gives the voltage as
  `raw_to_voltage(raw) / 0.661`, that is, the divider is **1000/661** and not the double of any board —with two,
  the battery page would say a third more than there is—. `BatteryPins` gained the divider for this (docs/50).
- **The clock is a BM8563 with a battery behind it**, on its own I2C (**SCL GPIO14 and SDA GPIO12**, which are not those of the
  HY2.0 port), and it is what makes the time survive the cable. Its `INT` goes to the power circuit and not to any
  GPIO, as on the Paper: **the deep sleep of this board is a real power-off** and what turns it back on is the clock
  chip with the time that has been armed in it (docs/60).
- **There is no screen, no finger, no key and no slot**: `display()`, `input()`, `imu()` and the `/sd` mount return
  `nullptr`, and the way of talking to it is the console over UART0 with the board's FTDI bridge.
- **The camera, which is what this board is** (1.1.0, docs/47): the HAL's `camera()` gives the `ICamera` with the
  manufacturer's wiring —SIOC G23, SIOD G25, XCLK G27, VSYNC G22, HREF G26, PCLK G21, D0 G32, D1 G35, D2 G34, D3 G5, D4 G39,
  D5 G18, D6 G36, D7 G19, RESET G15, without PWDN— and the sensor's clock at **10 MHz**, which is the number of
  `TimerCam-idf`; the kernel has the `camera` table and the HTTPS server, and what uses it is `camera_on_demand`
  (docs/47, docs/50).
- **Who runs on it**: `camera_on_demand` (the home app of this band, which is the camera), `luaperf` (it measures and writes to
  the cable) and `rainbow` (the light). All the other apps ask for `display` in the manifest and the system refuses them before running any
  VM (docs/40).
## The light

One interface, two sizes: the Lite has **one** WS2812 and the Matrix **twenty-five** 2020 WS2812C on the
same pin. The contract is the same —`count()`, `max_value()`, `fill()`, `pixel()`, `show()`—, and the
policy belongs to the kernel and not to the driver: the one that rules what is painted is `lib/kernel/src/led.cpp` (docs/30).

| | Lite | Matrix |
|---|---|---|
| Lights | 1 | 25 |
| Channel ceiling | 255 | **20** (M5Stack's number: more brightness heats the LEDs and the acrylic) |
| How it is written | the core's `neopixelWrite` (RMT, 100 ns tick, GRB) | a single RMT frame with the 25 lights |
| Cost of a frame | **30 µs**, blocking | **750 µs**, blocking |

**One write per light is not an option**: every write is a frame with its pause and the strip would stay
at the first one. The channel ceiling is a constant of the identity and not a matter of taste, and the system
enforces it **before** anything reaches the driver; the emulator has the same ceiling so that the PC does not hide a
limit that the board has. **And the PC shows them**: the emulator window has the light strip below the screen
—five by five on the Matrix, a point on the Lite and the T-Koala— with the colour of the frame that the strip has caught
(0.179.17, docs/85).

**What the light says, and why there are two layers.** The driver only knows how to paint; the one that decides the colour is
`lib/kernel/src/led.cpp`, and it does it in two layers (docs/30):

- **the system**, with four moments and four effects: white breathing at boot, blue blinking
  while the radio works, turquoise bounce when an alarm expires and red SOS when the log writes
  an error. Order rules: an error is not covered by an alarm, and an alarm is not covered by the radio;
- **the app**, with `led.play`: while it lasts, what the app says is the light, and on leaving it is released (and
  releasing means turning off, not going back to the previous colour).

The five effects are `breathe`, `blink`, `sos`, `bounce` and `steady`, and **there is no new thread**: an effect is
a function of the time since it started, and the kernel paints it at the end of every turn asking
`ILed` only for the change (docs/30, docs/75). What this buys is that an animation cannot run
late or stretched: a turn that arrives late paints the frame of that millisecond.

**A light that is on is current**, and that is why the engine has three saving rules: the effects have a
level ceiling (`level`) that is not 255 if it is not needed; a system moment **always ends**; and the
power policy does not let the board turn off while the light has something to say (docs/60).

## The keys

The ATOM has **one button** on **GPIO39**; the Paper, **three keys** on **GPIO38** (the central one, which is also the
power button), **GPIO37** and **GPIO39** (the side ones). They are all inputs without a configured pull-up:
the board carries the resistor and pressing them takes them to GND. The debounce is **10 ms**, the same that
the manufacturer's library uses, and they are read **on every kernel turn** (every 20 ms while an app is
alive), without any interrupt: a finger does not go below 50 ms, and a press that does not reach a turn is not a
press.

**Key 0 is the main one** —the only one on the ATOM, the central one on the Paper— and it is the only one that counts the
closing gesture; the side ones belong to the app (docs/30).

**And every key says where it is**, so that an app gives a function to a position and not to a number. The model is
that of a box: the board has **six faces** and the key is on one of them, in one of the **five places** of the
face. On top, the key says **how it is made** and which **component** it belongs to (docs/30):

| | ATOM (Lite and Matrix) | Paper |
|---|---|---|
| Keys | 1 | 3 |
| Face | `top` (the big button on top) | `right` (the dial on the right side of the page) |
| Place | `centre` | `centre` (the central one), `up` and `down` (the other two, which are the **top and the bottom** of the dial) |
| How it is made | `simple` | `compound` |
| Component (`group`) | 0 | 0 for the three: **it is a single dial** |

The `kind` is not decoration: the ATOM's button and the three positions of the Paper's dial are the same
contact and are not the same thing to touch, and an app that draws a menu has to know whether it has one button or
three positions of a wheel.

## The inertial sensor (Matrix)

The Matrix carries a six-axis **MPU6886** —acceleration and rotation, **without a compass**— on the internal I2C:
SDA on **GPIO25**, SCL on **GPIO21**, **100 kHz**, address **0x68**, and `WHO_AM_I` (0x75) must answer
**0x19**. One reading is **14 consecutive bytes** from 0x3B:

| Quantity | Scale | Arithmetic |
|---|---|---|
| Acceleration | ±2 g | 16 384 counts per g |
| Rotation | ±250 °/s | 131 counts per degree per second |
| Temperature | — | 326.8 counts per degree, with a +25 °C offset |

- **The three things come together** because they are in the same burst of registers: taking them in two calls
  is two samples from two different instants (docs/30).
- **The chip may not answer**: it is a chip on a shared bus, and the call returns `false` instead of
  hanging there.
- **The direction of each axis on this board has not been measured** (docs/90). Whoever depends on it has to be able to
  check it in a second: that is why an app that prints `imu.read()` gives the numbers on the console.

## The radio

**The system speaks to `esp_wifi` directly; Arduino's WiFi class is never initialised.** It is not a matter of taste:
`WiFiGeneric` answers **every** `ARDUINO_EVENT_WIFI_SCAN_DONE` with `_scanDone()`, which reads the
scan list and **frees it**, and `wifi_prov_mgr` reads it on its own inside its own
handler. Two libraries wanting the same list leave the phone with what is left over.

In the HAL there is `esp_netif_init`, the event loop, `esp_wifi_init` and `esp_wifi_start`, and **the station's
state comes from the events** (`WIFI_EVENT_STA_CONNECTED`, `WIFI_EVENT_STA_DISCONNECTED`,
`IP_EVENT_STA_GOT_IP`), not from `WiFi.status()`. Arduino's network libraries are out of the build
with `lib_ignore` (docs/80).

Rules that this imposes and that the code complies with:

- **One job at a time.** Scanning, connecting and provisioning are not mixed; when one is running,
  `net::busy_with()` says which one it is (`scanning`, `connecting`, `provisioning`) and the rest answers `E_BUSY`
  with that name.
- **`esp_wifi_set_mode()` restarts the controller.** A connection asked for just before that restart is
  lost **without error and without any event**. That is why there is a single place that decides the association
  (`ask_station()`): if the controller is not yet in station mode, the mode is changed and the connection is
  asked for at `WIFI_EVENT_STA_START`, which is the moment when it is ready; if it already is, it is asked for
  at once.
- **The board has its own registry of the network.** `esp_wifi` may hold credentials from a previous firmware
  —the `nvs` partition is not erased when reflashing—, and believing them means saying that there is
  a network when there is none. The system only believes its registry (`lunoknet/ssid`), which is written when a
  network answers. **The list of networks lives in the system's NVS** (`lunoknet/list`, one line per network
  with the name, a tab and the key; and `lunoknet/last`, the name of the last one that worked) and it is the source of
  truth: the driver's copy is the convenience that makes `wifi_start_stored` still tell the truth
  (0.200.47).
- **Connecting with the saved network is the driver's business.** Arduino's `WiFi.begin()` with no arguments does not
  connect (it answers `WL_CONNECT_FAILED` at once): what connects is `esp_wifi_get_config` +
  `esp_wifi_connect`, and that is what `wifi_start_stored` does. **But since 0.200.47 the one that connects is the
  walk over the list**: `wifi_start(ssid, key)` for each network, which is a function that was already there, and the
  driver is only used when the list is empty (a board that has only ever seen one phone).
- **Commands that wait can be stopped.** `wifi stop` cuts whatever job there is and takes the board
  off the network; `wifi forget` first stops and then erases, because erasing is the person's decision
  and is worth more than the job that was running. **And since 0.200.47 it can erase one**: `wifi forget
  <ssid>` takes that one out of the list, and the rest stay.
- **Turning the radio on at every boot is a power decision, not an oversight.** A board that has saved
  a network boots with `network: <ssid>` and `state: off`; whoever wants it connected asks for it (`wifi
  connect`) (docs/75).

### The walk over the network list (0.200.47)

The owner: *"I want several to be saveable and for it to connect to the first one that works, the list must have a "pointer" that
points to the last one that worked. A circular list, that is walked a single time per attempt, if a known wifi
is not found it stops trying"*.

- **Eight networks and a pointer.** The list is in the NVS (`lunoknet/list`) and the pointer is the name of the last one that answered
  (`lunoknet/last`). It is the only memory of the system: there is no counter of times or of time, and the pointer does not move when the
  connection is asked for but **when a network answers**.
- **One walk and that is all.** `net::connect_stored` starts with the pointer, tries every network **a single time** and stops at the first one that
  comes up. When all the ones in the list have been asked for, the answer is `E_NONET` and it stops: there are no retries or long
  waits. The one that fails or does not answer in time passes the turn to the next one; the one that the driver refuses at once does not spend anybody's
  turn.
- **`wifi add` saves and tries**, and the walk starts with the one just given —if it works, the pointer goes there; if not, the rest of
  the list has its chance—. The message says **the one that answered** and not the one that was typed.
- **`wifi` says the name and the key of each network** (0.200.49, the owner: *"I want it with the rest of the wifis and like any other
  one. I also want the key"*): the key is a field of a network like the name, that is, the listing shows both in
  two columns and a network without a key says `(open)` instead of a blank that cannot be distinguished from an error. **A phone's
  provisioning enters here like any other**, with its key, and it can be checked, connected and erased like the rest.
- **`wifi connect [ssid]`** starts with the pointer, or with the one a person names. **`wifi forget [ssid]`** takes one out or
  empties all of them, and if the one that leaves is the one the driver has in flash, the copy goes too: a board that said `network:
  casa` after `wifi forget casa` would be a board that lies.
- **The usual retries stay for an app's connection** (`net.connect(ssid, key)`), which does not go through the list:
  there what fails is one network and three attempts with the same one still make sense.
- **A phone's network also enters the list** (0.200.48, the owner: *"can't we get the key during provisioning?"*
  — yes: `esp_wifi_get_config` has it, because `wifi_prov_mgr` leaves it in the driver and not with us—). When provisioning says
  `kDone`, the system asks the driver for the **whole pair** (`INet::wifi_stored_pair`, which has a default definition so that a
  band that does not know how to answer changes nothing), saves it in the list and does the walk starting with it. From there on there is
  **a single list and a single pointer**, and `wifi forget <ssid>` erases what a person sees. And a board that already had a network
  saved before this version picks it up the first time it is needed, that is, nothing is lost.

### Scanning

`wifi_scan_start` and `wifi_scan_done` do not wait, and `wifi_scan_count` says how many records can be
read. The list an app receives is **the HAL's own table**, copied from the controller: the
controller's can be emptied by any other component that asks, and a list that disappears is not a
list. A network that does not state its name comes out as `(hidden network)`: an entry that hides is the same as
a scan that has returned nothing.

### Provisioning: Espressif's component, without inventing anything

Provisioning is the **`wifi_provisioning`** component of the ESP-IDF with **Security 1** (a word of
proof of possession), which is what the **ESP BLE Provisioning** and **ESP SoftAP
Provisioning** apps from Espressif expect. There is no protocol of its own and no invented endpoint.

| | Bluetooth (`provision`) | `provision softap` |
|---|---|---|
| Transport | `wifi_prov_scheme_ble` over **Bluedroid** | `wifi_prov_scheme_softap` |
| Why | it is what the chip manufacturer recommends and it does not take the phone off its network | it does not need Bluetooth |
| The radio | only the advertisement | AP+STA, and **mDNS** so that the phone finds the service |
| The name it advertises | the one **the board** says (`PROV_xxxxxx`, from the last bytes of the MAC) | the same |

- **Who rules over the name is the board.** The name travels in a buffer that the kernel passes and it is the same one that
  the radio and the QR advertise: if the QR said one name and the advertisement another, the phone would find nothing.
- **mDNS is not optional on SoftAP**: if it is not started, Espressif's code only writes a warning and
  carries on, and the result is a phone connected to the AP that does not find the service. It is initialised before
  opening the AP and it is advertised **after** the AP is up.
- **The QR comes out on the serial port** (`lib/qr`, level M, `{"ver":"v1","name":…,"pop":…,"transport":…}`) with
  the label of the app that applies according to the transport. If the payload did not fit in one symbol, the text
  is written so that the person can type it.
- **The component folds up when it finishes.** `wifi_prov_mgr_deinit()` at `WIFI_PROV_END`: without that the manager
  stays alive with the radio in AP+STA and the prompt does not return. What is left after is an association like
  any other, with its short deadline.
- **Bluetooth is turned on when somebody asks for it and is released on finishing**: `bt_ready()` does the controller and
  Bluedroid, and the scheme lets them go. A board that is never provisioned does not pay the stack in heap,
  only the code in the binary.
- **The controller's mode must be the one of the configuration**: this build is BTDM
  (`CONFIG_BTDM_CTRL_MODE_BTDM=y`) and asking for `ESP_BT_MODE_BLE` with a BTDM configuration gives
  `ESP_ERR_INVALID_ARG`. The HAL adjusts the `mode` field of the configuration and then does
  `esp_bt_controller_enable(ESP_BT_MODE_BLE)`.
- **`btInUse()` is defined by this project.** `initArduino()` does
  `if (!btInUse()) esp_bt_controller_mem_release(ESP_BT_MODE_BTDM)`, and in the core there are **two**
  weak definitions of `btInUse()` —one that says no and one that says yes—, that is, which one remained in the
  binary depended on the linker and, with the one that says no, the controller's memory was released and
  `esp_bt_controller_init` answered `ESP_ERR_INVALID_STATE`. Our HAL defines a **strong** one
  that says yes, which is the hook that the core itself documents. The price is that the controller's
  memory is always reserved (docs/75).
- **A single job with the radio, and the controller must not be left halfway**: when the manager has
  finished, the radio is the system's again and it is said (`prov: the radio is ours again`).

### NTP

`net.ntp` and `ntp` set the clock with lwip's `esp_sntp`. The client sets the system clock itself and
the kernel tells the clock the time **once again** through the usual path
(`IClock::set_epoch_ms`), because the fake band has no lwip and both have to take the same path
(docs/60). Without a network it is refused **on the spot** with `E_NONET`: a time server does not answer if there is no
network, and waiting the whole deadline to find out is wasting the time of whoever asks.

## Bluetooth, which is a keyboard (0.190.179)

The owner: *"add bluetooth to the project, let's do an experiment"*, and right after *"Are you sure it does not have nimble?"*. The radio of this chip can
do a single thing that this system needs —**be a keyboard** for a phone or a computer—, and it is not a network: there is nothing to
connect, there are characters to write. That is why it does not live in `net` but in `hal::IBluetooth`, and the policy lives in `kernel::bt`.

- **NimBLE and not Bluedroid**. The manufacturer's stack costs **684 KB of flash and about 50-70 KB of heap** (measured on 31/10, docs/75) and on a
  chip without PSRAM they are not there —Wi-Fi no longer starts with 43 KB free—. With NimBLE the ATOM binary goes from **1 516 693 B to
  1 759 081 B** (+233 KB) and the static RAM from **71 124 B to 88 456 B**, that is, the 2.5 MB slot still has 865 KB to grow.
  The radio is initialised in **BLE-only** (`CONFIG_BTDM_CTRL_MODE_BLE_ONLY`), which is the only thing a keyboard needs and saves the
  Classic half of the controller.
- **The HID profile is written here** because `esp_hid` of this IDF only has a transport for Bluedroid: its `CMakeLists.txt` links
  `ble_hidd.c` under `CONFIG_BT_BLUEDROID_ENABLED`. In `lib/hal_esp32/src/bluetooth.cpp` there is the **0x1812** service with the report map of
  six keys, the input report (0x2A4D), the protocol mode, the boot report and the report descriptor; in the advertisement go the name, the
  service and **the keyboard appearance (0x03C1)**, which is what makes a phone show a keyboard and not an "unknown device".
- **Pairing is Just Works with bonding**: a keyboard has no screen to show a number, and the bond is saved in the NVS so that
  it lasts beyond a power-off.
- **The radio rules over sleep**. A light sleep stops the clocks that the link lives on, that is, `wants_the_chip_awake()` is one of the
  doors of `power::open_the_sleep`: while the keyboard is on the turn waits awake as before 0.190.63, and `bt on` says so.
- **The bands that do not carry it pay nothing**: all the live radio is under `CONFIG_BT_ENABLED` and the rest of the file are answers that
  say no, that is, the devkit and the T-Koala compile the same and the prompt tells them `this board has no radio` (docs/30). The
  ones that carry it are **three**: the **ATOM** (and the Matrix, which is the same firmware), the **T5S3 Pro** and the **Paper**. The last two
  did not inherit anything from the ATOM's `sdkconfig.defaults` and `CONFIG_BT_ENABLED` was nowhere: the T5S3 had it at 0.190.198 and
  the Paper at 0.190.201 (docs/85).
### And the other direction: the Bluetooth host (0.190.188)

The owner: *"We already have a bluetooth HID device, let's do the Bluetooth HID Host"*. The same radio, with the board as
**host** and somebody else's keyboard. `esp_hid` has a host, and it is Bluedroid's, which does not fit on this chip; that is,
the path is the same as on the device side: **GATT by
hand**, now as a client.

- **The role was already there**: `CONFIG_BT_NIMBLE_ROLE_CENTRAL=y` is NimBLE's default and it was already travelling in the binary, that is,
  the GATT client and the central link do not cost a single line of `sdkconfig`. What has been written is the client: discover (`ble_gap_disc`), connect
  (`ble_gap_connect`), discover the **0x1812** service, discover its characteristics and descriptors, and subscribe to the report.
- **The boot protocol is what saves the parser**: `0x00` is written to the **Protocol Mode (0x2A4E)** and the keyboard sends the report of
  **eight bytes** of all time —modifiers, one reserved byte and six Usage IDs— instead of the report that its report map describes. A
  keyboard that does not accept it says so in the log and its reports are read anyway, which is what happens when the report is the same
  eight bytes.
- **The bond, if the keyboard wants it**: the subscription is refused with `Insufficient Authentication` and what is done is
  `ble_gap_security_initiate` and wait for the `ENC_CHANGE` event, which is what asks for the subscription again. There is no retry in a loop.
- **The keys go the way of the cable**: the radio gives the eight bytes and that is all; the one that makes text of them is `kernel::bt`, which translates Usage ID to
  character with **the same table of the device turned around** (`key_of`, without a second table that contradicts it) and calls **`shell::feed`**. That
  is, the prompt, the apps, the line editor, the arrows, `Ctrl+D` and `Escape` are exactly those of the serial port, and the keyboard from the
  air does not invent a second dialect of keys.
- **What it does not do**: it does not reconnect on its own. The owner chose it that way (*"the person chooses"*): `bt scan` listens for three seconds and makes the list,
  `bt pair <n>` keeps one, and `bt forget` erases the bond on both sides. A prompt that bonds itself to a device that was passing
  by is a prompt that does not ask.
- **And the sleep latch rules on this side too**: `wants_the_chip_awake` is true while there is a keyboard bonded even if this board's
  virtual keyboard is off, because a link that sleeps is not a link.
- **What it costs**: **+8 192 B** of flash on the ATOM (from 1 852 848 to 1 861 040 B, that is, from 70.7 % to 71.0 % of the slot). The heap of a
  BLE link is a couple of kilobytes and it is paid when there is a keyboard, not at boot.
- **And what could not be tried here**: the real board. Since 0.190.200 the emulator **does have a radio** —a fake one, with a table
  of devices and a keyboard at the other end that writes through the real path— when the model carries it in its build, that is, `bt scan` and `bt pair`
  can be looked at on the PC; what still asks for a keyboard in the hand is the hardware: the NimBLE stack, the bond with a phone and what that phone
  really does with it (docs/85).

#### Both sides have a name (0.190.192)

The owner: *"if I do bt on I only see the keyboard … Let's do it properly"*. The radio has two ends that were said with a single word, and now they are said for
themselves:

```
bt                       the state of the two halves, in three or four lines
bt dev [on|off]          this board as a device: a keyboard and a mouse
bt dev forget            forget the other end (and it has to be taken off its list)
bt dev move <dx> <dy>    move the cursor of the other device (the test of the link)
bt dev click [left|right|middle]
bt dev beacon [on|off]    this board as an iBeacon, instead of the keyboard
bt dev battery [on|off]   the battery's level, readable and notified over BLE
bt dev console [on|off]   this system's shell over BLE, the same as the serial one
bt dev beacon <uuid> [<major> [<minor>]]  change the beacon's identity
bt dev beacon power <dbm>  the signal it should give at one metre
bt host [on|off]         this board as a host, without offering itself to anybody
bt host scan [seconds]   who is in the air
bt host pair <n>         keep one
bt host reconnect        go back to what was already bonded
bt host forget           erase the bonds
bt type <text>           write on the device of the other end
```

**`bt` says both halves**: `this board is: a keyboard, offered` and `on the other side: a keyboard writing into this console` (or
`free`).

**And the short words had to be taken back** (0.190.194, the owner: *"bt off turns everything off, bt on does not turn on either dev or host, they have to
be activated one by one: bt dev on. If both dev and host are set to off, bt has to be off"*): a `bt on` that turned everything on was the same
mess as the old `bt on`, that is, **`bt on` turns nothing on** —it says the two doors there are— and **`bt off` turns off the device and
the host**. And **`bt` says `off` only when both are**: `on, a keyboard`, `on, a host`, `on, a keyboard and a host`, with whatever
is connected added to the sentence. To know it, something the HAL did not have was needed —**whether the host side has been asked for**, because the
radio turned on by the device does not mean that somebody is listening— and it is `host_is_up`: true on `host_on`, on scanning, on pairing and on reconnecting, and
false on `host_off`.

**`bt host off` takes the radio down only if the device is out too**: both halves share the NimBLE stack and killing it on one
side would be closing the other.

### The battery and the console over BLE (0.196.0)

**Two services of the GATT table that can be opened and closed** (the owner: *"Add to bt dev battery on/off to notify the battery"* and
*"bt dev console on/off to expose the system shell (the same as seen via serial, but over ble)"*).

| Service | UUID | What it does |
|---|---|---|
| **Battery Service** | `0x180F`, level at **`0x2A19`** | the percentage, readable and notified. It is the standard Bluetooth service: a phone or a watch already knows how to read it without any app |
| **Nordic UART Service** | `6E400001-B5A3-F393-E0A9-E50E24DCCA9E`, with **`…0002`** to write to and **`…0003`** to receive notifications from | the system shell: what is written there enters `shell::feed` and what the console writes comes out of it |

**Closed they do not answer, and that is the switch**: the services are in the table from the first pairing —NimBLE does not allow adding one
after starting the host (`ble_gatts_mutable` is false)— that is, what is chosen is not that they exist but what they do: with the battery
one closed the level reads **zero** and no notification comes out; with the console one closed a write is refused
(`WRITE_NOT_PERMITTED`) and does not reach any shell.

**The console is "the same as serial", and it is done with a mirror**: `pal::IConsole::mirror()` gives a second mouth to what comes out through the
wire —the prompt, the answer to a command and the log when `verbose` puts it here—, and the kernel connects it to the radio when
`bt dev console on` is done. **The mirror cannot block the console** (a board that waits for the radio to write the prompt is a board that has no
prompt) and **it cannot feed on itself**: the PAL does not call it while it is already inside, which is what prevents a line of the
log written by the notification path from entering it again.

**The battery level is read by the kernel, not by the radio**: an indicator is a chip on a bus and the radio knows nothing about it. The turn looks at whether
the service is open and, every ten seconds, reads the gauge with `power::battery` and only says the number if it has changed —that is, what a turn
costs is a clock and a comparison (docs/30, docs/50).

**And both need the board to be pairable**: if the device side is off, `bt dev battery on` and `bt dev console on`
turn it on and say so, because a service nobody can see is a switch that does nothing (docs/30).

**What a switch really changes is the advertisement, and the advertisement has to be put back in the air** (0.200.7): the console's UUID is only
there while it is open, and an advertisement put up with the previous table is a phone that does not show the board in its list. `battery_on`,
`battery_off`, `console_on` and `console_off` rebuild the advertisement —**only if there is nobody connected**, because when connected it is not advertised and
asking for it leaves a line that says the keyboard is not offered when it really is; when the other side leaves, the disconnect event already
puts it back.

**And the change of services is said** (0.200.7, the owner: *"when bluetooth devs are activated or deactivated, is the changed update of avis sent over
bluetooth?"* — the answer was no, and not because it was not needed but because it was not there). The GATT table never changes, that is, no
client has to discover anything again; what happens is that a phone that had already discovered does not look again, and
`ble_svc_gatt_changed(0x0001, 0xFFFF)` —the **Service Changed indication (`0x2A05`)** of the generic attribute service (`0x1801`)— is
the only thing Bluetooth has to tell it. Only the one who has written the CCCD receives it; to the one who has not written it nothing arrives and it is not
needed either.

### Everything open by default, and the console only for whoever has paired (0.200.10)

The owner: *"I want all the bt dev functions to be available by default"*. The keyboard and the mouse were already there (`bt::start`, which is
a radio and an advertisement); what has been opened at boot —in `cfg::start_the_radio`, after the screen and not before— is the **battery
level** and **the console**: two functions that until today had to be discovered with `bt dev battery on` and `bt dev console on`. `bt dev
... off` closes them for the rest of the session and `cfg bt off` opens none.

**And the console is not open to anybody who passes**: the characteristic that is written to is the system shell, that is, writing there is writing
commands. It carries `WRITE_ENC` and `min_key_size` 16, which mean **encrypted link** —what there is when the other side has paired with
this board—, and a phone that only connects without pairing receives the refusal and the log says so. Until today the console was opened
by hand and was within reach of anybody who connected, which is what cannot be when it lives on.

**And the beacon, wherever the radio can carry it with the keyboard** (0.200.11). The problem is the packet: a legacy advertisement is **a single
payload** of thirty-one bytes, and an iBeacon has to be **non-connectable** (a beacon that accepts a link is not a beacon) while the
keyboard has to be connectable and carry the appearance and the HID UUID. They are two contradictory modes of the same advertisement.

The **ESP32-S3** (this board) carries BLE 5 and the controller has **multiple advertisement sets**, that is, with
`CONFIG_BT_NIMBLE_EXT_ADV` there are **two advertisements at once**: instance 0 is the keyboard (legacy PDU, the one that phones from
always understand) and instance 1 the beacon (extended PDU). Only one instance can be legacy, and that is why the keyboard's is the one that is. The
beacon turns itself on at boot with **this board's identity**: the first ten bytes are the house's (`lunokOS` in ASCII and a
version byte) and the last six are the radio's address, that is, two boards do not advertise the same and what is read with `bt dev
beacon` is this one's. `bt dev beacon off` stops it and the keyboard does not notice.

On the **ESP32** (the ATOM and the Paper) there is no BLE 5: there the beacon still **takes the turn** of the keyboard while it lasts, and that is why the kernel
does not turn it on by default —`bt::beacon_can_live_with_the_keyboard()` is what asks it and what makes a board without a keyboard never
be what comes out of a `cfg bt on`—. The file's legacy path is the usual one (docs/50).

### A board without a screen does not offer itself as a keyboard (0.200.12)

The owner: *"on boards without a screen do not emit keyboard or mouse by default"*. This system's keyboard is a **band of keys on
the screen** and the mouse is the **finger that drags** over the page: a board without a page has nothing to write and nothing to tap, that is,
offering itself as a keyboard would be offering something it cannot do. `cfg::start_the_radio` looks at it with `LUNOK_GLASS` —the same line of
`board/identity.h` that decides whether the kernel carries `no_glass.cpp`— and does not call `bt::start`.

**What is not done is turning anything off by hand**: `bt dev on` still offers the keyboard if a person asks for it, and the `cfg bt on` setting still
opens what that board can give. And where there is no keyboard, **the beacon does turn itself on by default**: what kept it out was
taking the turn from the keyboard's advertisement, and without a keyboard there is no turn to take. A board without a screen that advertises as a beacon is
exactly what it can do well.

**And from the factory it comes on on the ones without a screen** (0.200.13): the switch of `cfg bt` is `off` on a board with a glass —a keyboard costs a
radio and the naps it takes away, and what is not asked for is not paid— and **`on` on a board without one**, because there it saves nobody anything:
there is no page, there is no page keyboard and there is nothing to tap, that is, what is left of Bluetooth for it is what it gives. A virgin ATOM
boots, then, with the beacon in the air and the console and the battery level open; a virgin T5S3 boots with `bluetooth: off` until
a person asks for it.

| | keyboard and mouse | battery | console | beacon |
|---|---|---|---|---|
| **with a screen and BLE 5** (the T5S3) | yes | yes | yes | yes, in a second instance |
| **with a screen and BLE 4.2** (the Paper) | yes | yes | yes | no: it would take the keyboard's turn |
| **without a screen** (the ATOM) | **no** | yes | yes | yes: there is no turn to take |

Tried on the emulator with `-DLUNOK_GLASS=0` (the header lets the answer be given from outside on purpose): with the setting saved at `on` it comes out
`the beacon of this board is in the air` and `services: battery on, console on`, and **no** `the keyboard and the mouse are on`; with the
usual build, the keyboard is back (docs/50).

### The iBeacon (0.194.0)

**The same advertisement, with another payload** (the owner: *"can you integrate this (iBeacon) into ble dev? `ble dev beacon on`"*, with the Mynewt
tutorial). An iBeacon wants no link and carries no report map: what it does is repeat four numbers in the air so that a phone locates the board
in space.

**The format is Apple's and the stack does it**: `ble_ibeacon_set_adv_data(uuid, major, minor, measured_power)` from NimBLE, which is what the
Mynewt tutorial uses, writes the twenty-five bytes of manufacturer data and the flags:

```
02 01 06   the flags: generally discoverable, and without BR/EDR
1A FF 4C 00 02 15  <UUID 16 B>  <major 2 B BE>  <minor 2 B BE>  <power 1 B signed>
```

`4C 00` is Apple as the company identifier, `02 15` is the iBeacon mark, and the power is the signal calibrated at one metre in dBm
(`-59` by default here). Thirty bytes of the thirty-one that fit in a legacy advertise: **that is why an iBeacon carries no name**.

**What is this house's decision**:

- **A legacy advertise is a single payload**, that is, the beacon and the keyboard cannot be in the air at the same time: `bt dev beacon on`
  takes the turn and the keyboard is left off but not forgotten, and `bt dev beacon off` puts it back if it was on. `bt dev on` with the beacon
  in the air **is refused and says so**, instead of taking it away without warning. `bt dev off` and `bt off` take both away.
- **It is not connectable** (`BLE_GAP_CONN_MODE_NON`) and **it has no scan response**: an iBeacon that accepts a link is not an iBeacon, and one
  that answers the `SCAN_REQ` is a device that a person can confuse with the keyboard.
- **The default identity is this house's**: `6c756e6f-6b4f-5321-0000-000000000001` —`lunokOS!` in bytes and then zeros—, `major` 1,
  `minor` 1 and `-59 dBm`. A proximity UUID is not registered anywhere; what it has to do is not match the one of another thing that a
  person already has, and that is why it can be changed: `bt dev beacon <uuid> [<major> [<minor>]]` (with or without hyphens) and `bt dev beacon power
  <dbm>`. **Changing any of the four turns it back on with the other three as they were**, and a UUID that is not one leaves the beacon as
  it was.
- **The radio is not turned off while the beacon lasts**: `wants_the_chip_awake()` is true with the beacon, that is, the turn does not open the latch of the
  nap —an advertisement that sleeps is an advertisement that is not there—. When it turns off and there is nothing else, the stack goes down and the kilobytes come back, as with the
  keyboard (docs/60, docs/75).
- **What is not done**: there is no persistence (the beacon lives until the board restarts or `bt dev beacon off`), nor random `major`/`minor`,
  nor Eddystone (which is another format and another decision).
### A single map: the keyboard and the mouse, always (0.191.0)

The owner: *"and can't we advertise both devices always? after that whether there is a keyboard app or a mouse app is irrelevant, take the bt dev
<device> on/off out, make it bt dev on/off and both are always published"*.

**What there was** (and why it was stopped): since 0.190.193 the board was **a keyboard or a mouse and it was chosen**, and since
0.190.204 there was a third mode, `both`, with the two reports and report IDs. The choice had a price that was not seen until a phone was
there: **a new map does not fit in an old bond**. The host reads the report map when it pairs and never reads it again, that is,
changing mode meant erasing the bond at the other end and pairing again —and, in between, the board could be left with the map of one
side and the bond of the other, which is the "it connects but does not send" that the owner saw once and again—.

**What there is now**: a single map, always the same, with both reports and their IDs.

| | |
|---|---|
| Report map (`0x2A4B`) | the keyboard's **and** the mouse's, with `Report ID 1` and `2` — the one of `kBothReportMap`, read whenever it is read |
| Input reports | **8 bytes** for the keyboard (modifiers, reserved and six keys) and **4** for the mouse (buttons, x, y and wheel), each through its own characteristic. **The ID is not inside**: it is carried by the *Report Reference* descriptor of each characteristic |
| Reference descriptor (`0x2908`) | 1 on the keyboard and 2 on the mouse |
| Appearance of the advertisement | `0x03C1`, keyboard: Bluetooth has no word for "both things" and what this board does most is writing |
| Boot protocol | **no**: a device with report IDs cannot serve it, and the one that wanted it was a PC's keyboard before the operating system |

- **There is nothing to choose and nothing to advertise again**: `bt dev on` turns the device on and `bt dev off` turns it off. The appearance, the map and the
  service are the same always, that is, **no change on the board invalidates a bond** —which is the real reason for this work—.
- **What an app does with the board is the app's business**: `apps/btkbd` writes keys and `apps/bthid` moves the pointer, and what the other device
  read when it paired serves for both. Changing app **does not ask for a new pairing**.
- **The movement is relative and the rest report follows the movement one**, that is, the cursor stays still when the finger stops; and
  a mouse report carries from **−127 to 127**, that is, a larger movement is done in more than one report and the system splits it
  (`bt::move_for_a_page`) instead of refusing it.
- **The click is pressure, thirty milliseconds and letting go**, the same shape as a key: a button held forever is what the other end
  sees if it is not released.
- **The keyboard lights** (`0x2A32` and the output report) are five bits in a byte and that is all: the output report has its own
  characteristic with the reference `(1, output)`, and what arrives is the byte of the lights without any ID in front.

#### The report does not carry the ID (0.191.3)

The owner, with the map of both reports on the board: *"the Mouse does not work well… It only moves vertically and horizontally… it looked like it was in
wheel mode or something… but it went badly with the axis and it has hung my pc"*, and after pairing again: *"as soon as I pair everything goes to
shit, it leaves my pc half hung"*.

**The culprit was this code and not the host.** Since 0.190.204 the report was sent with **the HID ID in front** —`[2, buttons, x, y,
wheel]`, nine bytes on the keyboard—, and in HID-over-GATT **the ID does not travel inside the value**: it is carried by the *Report Reference* descriptor of each
characteristic, and the value is exactly what the map declares. The one that says so is the same example that this house copied (Zephyr/Nordic:
`Report ID (1)` in the map and a notification with the `sizeof` of its buttons structure, without any ID byte), and it is the reason why the
single-report modes —which did not put it— did work.

With the extra byte, the host reads:

| what the board sends | what the host sees in it |
|---|---|
| `[2, buttons, x, y, wheel]` | buttons = `2` → **the right button pressed always**; `x` = buttons; `y` = `x`; **wheel = `y`** |
| `[1, mods, 0, key, 0…]` (keyboard) | mods = `1` → **left Ctrl pressed always**; and one key more in the set of the six |

From there comes everything that was seen: a pointer that only walks on one axis, a wheel that moves with the finger, a desktop with a button pressed that
is not released and —on the keyboard— **shortcuts galore with Ctrl stuck down**, which is what leaves a PC half hung.

**What has been changed**: the keyboard sends eight bytes (modifiers, reserved and six keys), the mouse four (buttons, x, y and wheel), the report
read answers the same sizes and the lights' output report reads the **first** byte and not the second. **And the output report
has its reference** (`1, output`), which it did not have at all: a `0x2A4D` characteristic without a *Report Reference* is one that the profile does not know how to
read.

**And the lesson, which holds for any map**: the map and the report must say the same and the ID only lives in the descriptor. A test that could
have been done before flashing is counting the bytes: **eight and four**, and if nine and five come out somebody has put the ID where it does not belong.

**`bt dev forget` stays** (0.191.2) because a host **keeps the report map that it read when it paired** and never reads it again:
if the map is ever changed again, the old bond has to be undone on both sides —the board with this command and the other end taking
the device out of its list—. With this change the map has not been touched, that is, **what is already paired does not have to be paired again**.

**And what was learned along the way, which holds for any map**: two input characteristics that say the same `Report ID` are a
service that does not comply with HID-over-GATT (that is why the map carries real IDs); the report read must have **the size that the map
declares** (a size that is not that of any report makes a serious host close the link); and `send_report` **looks at the CCCD** before
sending, because a notification on a characteristic that the other end has not turned on is a protocol violation and some hosts answer it
by closing.

**And connected is not listened to**: the CCCD of each input characteristic is what decides whether a notification arrives.
`BLE_GAP_EVENT_SUBSCRIBE` is read and said in the log —*"the other side asked for the mouse report"*—, and `IBluetooth::report_enabled()`
(with `bt::reports_enabled(<word>)` and **`bt.ready([<word>])`** in Lua) says whether the other device already hears **one report or the other**: the
board publishes two and the other end may have turned on the keyboard's and not the pointer's. `bt.ready()` without a word answers "either of the two",
which is what a person wants to know at a glance. The in-between is what a person sees as "it connects but does not send".

**And why the link fell on its own** (0.190.211, the owner: *"a device is connected" → "the device went away"*, once and again, *"the connection is
not made"*). Three things, all three of them protocol:

| What was happening | Why it drops a link | What has been done |
|---|---|---|
| The report read returned **always** the size of the composite mode (9 and 4) | on `keyboard` the map declares eight and on `mouse` three; a host that compares the value with the map sees a size that is not that of any report | `report_access` answers the size of the mode of now |
| `send_report` sent **everywhere**, and `ble_gatts_notify_custom` **does not look at the CCCD** | a notification on a characteristic that the other end has not turned on is a protocol violation, and some hosts answer it by closing | `send_report` looks at `g_report_subscribed`/`g_mouse_subscribed`, which were already read since 0.190.208 |
| Changing mode left the **old bond** | the other end read another map and on reconnecting the keys (MIC) cross | `device_be` erases the bonds and **closes the link** when the mode changes |

And what was missing to be able to see it: **the reason for the disconnection**. `BLE_GAP_EVENT_DISCONNECT` carries a code (`0x08` time expired, `0x13`
the other end has closed it, `0x05`/`0x3D`/`0x3E` authentication and MIC, `0x16` the other end for a reason of its own) and it was thrown away; now it comes out in the log with
the connection's parameters (interval, latency, supervisor) and with **every access** to the service at job level. And the keys that are
handed out carry the identity (`ENC | ID`), which is what a phone expects from a real keyboard.

#### A real mouse, and the one of the example (0.190.259)

The owner: *"We will continue with the bthid app, rename it to "bt HID". Remember, the idea is to use the panel as a mouse. Make one of the
devices work, either the mouse or the keyboard. When it works we will put them together"*, with the `esp_hid_device` example of IDF 5.2.1 in hand. Three
things, and all three are protocol and not taste:

- **The mouse map carries the wheel, and it is the one of its example, byte by byte**: `X`, `Y` and `Wheel` with `Logical Minimum (−127)` and
  `Maximum (127)` and `Report Count (3)`, that is, **four bytes of report** —buttons, x, y, wheel—, which is what its `send_mouse()`
  sends with `esp_hidd_dev_input_set(dev, 0, 0, buffer, 4)`. Before, the map declared two axes and the report was three bytes: legal, and
  it is what this house had, but **what everybody tries first is the three-axis one** and a wheel that the map does not declare is a wheel
  that the report cannot carry. The map of both reports carries the same wheel (four bytes: buttons, x, y and wheel).
- **Two input characteristics that say the same `Report ID` are a service that does not comply with HID-over-GATT.** In the single
  report mode the map declares **one** report and no ID, and the two characteristics (the ones the composite mode needs) answered both
  `0, input`: a host that reads them does not know which one is the map's and the one it picks may be the one with the other's size. Now the
  second answers **`0xFF`**, an ID that the map does not have, that is, **the host sees exactly one input report** and the door through which
  this board sends is one. The other way would have been registering the service again on every mode change, and the service is
  shared with the rest of the stack (`ble_gatts_start` is a global NimBLE call).
- **And the size that a host reads is the one of the map of now**: `report_access` answers four bytes in the `mouse` mode (before it said eight on
  the first characteristic and three on the second, that is, the value the host read before subscribing was not that of any
  report of the map).

**And two lines that say where it stops**, because this is what a person can read from this side without an analyser: one when there is
something to send and the other end has not yet written the CCCD —*"this board has something to send and the other side has not asked for
the reports yet"*— and one when the first report really goes out —*"the first report went out: 4 bytes on 0x…"*—. They are once per bond,
not one per frame, because a mouse sends a report for every frame of the finger (docs/50, docs/95).

#### Changing face and the bonds (0.190.296)

**`bt dev mouse on` restarted the board** (0.190.296, the owner: *"bt dev mouse on → Guru Meditation Error … LoadProhibited"*, and right after
*"on the other hand: bt dev keyboard on … device: on, a keyboard, offered"*). The `LoadProhibited` was not from the mouse path but from the erasing of the
bonds: `ble_store_util_delete_all(<type>, nullptr)` passes NimBLE a **null** key and `ble_store_config_find_sec` dereferences it
(`ble_addr_cmp(&key_sec->peer_addr, BLE_ADDR_ANY)`). **The loop only opens when the store has an entry**, that is, a board without
bonds never showed it and the first one that had them —a paired phone— restarted just at the moment of changing face. Now
they are erased with **`ble_store_clear()`**, which is the door NimBLE documents for this, which uses a zeroed key and which also takes
the CCCD registry away with it.

**And that explains the "it connects but does not send" from before**: every attempt to fix it by changing face restarted the board, and the board came back
**with the bond of the other face** —a map that the other end already read and will not read again—.

**And 0.190.296 made the two words compress the mode** (`bt dev keyboard on` did not save it and could say "the keyboard is
offered" while offering a mouse)… **and it lasted a few hours**: in 0.191.0 the mode disappeared and the two words melted into `bt dev
on|off`, that is, the problem that that symmetry fixed no longer exists. What is left of that afternoon is the crash, which was real.

**And the mode chosen with the radio off is no longer a question** (0.191.0): there is no mode, that is, there is nothing to apply at boot and
no bond that a boot can leave orphaned. This was the last thing the choice had in exchange for being of no use.

**And `bt status` says which reports the other end has asked for** (0.190.295, and finer since 0.191.0): the device line said *"and a
device is connected"* and that was all, that is, a link where the other end had not yet written the CCCD looked the same as one that was already receiving —which is
exactly the "it connects but does not send" that the page already knew how to say and the prompt did not—. Now it says *"…and it asked for both reports"*, *"…and it
asked for the mouse report"*, *"…and it asked for the keyboard report"* or *"…and it has not asked for the reports yet"*, and it is the same
number that a page reads with `bt.ready(<word>)`.

**And the app is a pointer** (`apps/bthid`, title *btHID Mouse*, 0.4.0): that is, the waiting page has **a single button** (the switch
of the radio, which does not turn itself on) and the live view is the pad: the finger that walks moves the other device's cursor and the touch that does not walk is a
click. **It no longer chooses anything** (0.191.0): it turns the radio on and that is all, because the board publishes the keyboard and the mouse always; what the
person has left is the view (the `state` session).

**And the mouse has its three buttons** (0.190.267, and the keyboard's icon with the badge at 0.190.268, the owner: *"add 2 or 3 buttons to the "btHID Mouse" app at the top of the panel that
acts as a mouse, below the system bar to act as mouse buttons"*): in the live view there is a row of three boxes —`Left`, `Middle` and
`Right`— at the very top, below the system bar, and **the pointer pad starts below the row**. A button that the finger presses is a `bt.click`
of its word and **the pad does not see it**, because the rectangle the finger walks (`pad_rect`) does not reach the row; a click that does not go out is
said in the line and in the log, and one that goes out says nothing —a mouse that writes to the log on every click is a log that cannot be read.

**And the movement also speaks when it does not travel** (0.190.295, the owner: *"it connects, but it does not seem to send the mouse signals, nor the buttons :-("*):
`bt.move` returns false when the other end has not yet turned on the mouse report, and the page threw that answer away —that is, it kept quiet
just when a sentence was needed—. The first movement of a bond that does not travel leaves its line ("the other device has not switched the reports
on yet", or "the movement does not travel: the other side is not taking the pointer") and that is all: a finger that moves is a report every frame, and
a sentence per frame is a log that cannot be read. **The mouse path was not touched there**: what there was was a mute page,
not a lost report. And since 0.191.0 the question is about the mouse report and not about "either" (`bt.ready('mouse')`), which was a page
that believed itself a pointer with the keyboard's door open.

#### The keyboard, and the box that has to be at the top (0.190.267)

The owner asked for the keyboard version —*"Now do the keyboard version of the "btHID Keyboard" app, check the requirements
https://novelbits.io/bluetooth-hid-device-design-example-project/"*— and pointed out its difficulty before we fell into it: *"You'll have to
put a TextBox under the system bar at the very top... If there is no focus, the software keyboard does not come out or stay"*.

**And he was right, and it is the system's and not the app's**:

- **The keyboard band follows the focus** (docs/30, docs/90): it comes out when a box that takes keys has it and leaves when the focus goes away. A
  box **not focused** is a page where the keyboard does not come out, and a page that only waits for the finger to find the box is a dead page on
  a board that has no physical keys. What `apps/btkbd` does on entering the live view is give it the focus and raise the band itself
  (`kb.target = box` and `kb:show('alpha')`), and `on_resize` puts it back in place when the band appears or leaves.
- **The band takes the bottom 256 px**: a box there would be a box covered by the keyboard that it itself brings out. That is why it goes **at the top
  of the view, next to the system bar**, and what is left in the middle is what says what is happening.

**What is on the page** (`apps/btkbd`, 0.1.1): the box at the top, the status line and the note; the band is put there by the system. What
is written goes out **letter by letter** with the `bt.type` that already existed, and what counts is the difference with what has already gone out —what has
been erased are backspaces and what has been added are the keys, in that order—, that is, a letter written in the middle is a backspace
and the tail written again, which is what a real keyboard does. **The band's carriage return travels as Enter and does not stay inside the
box**: a one-line box with a break inside it is not what a person has written.

**The article's requirements, one by one** (novelbits, *Bluetooth HID Device Design*) and what this band does with them: the `0x1812` service with
*HID Information*, *Control Point*, *Report Map*, *Protocol Mode* and the *Input Report* with its CCC and the *Report Reference* were already there since
0.190.204 (docs/50); **what the article remembers and here is complied with** is that the report must fit in what the map declares —the
keyboard is eight bytes and the keys that come out of it are never more than six at once, with the modifiers in the first octet— and that what
arrives from the host (the *Control Point* and the *Protocol Mode*) is read and not ignored.

**And what is said on both pages, so that it does not mislead** (0.191.0): the two apps **share the bond**, because the map is a single
one —the keyboard and the mouse with their IDs— and it does not depend on which app is in the foreground. Going from one to the other **does not ask for a new
pairing**; this sentence said the opposite until 0.190.296 and it is the reason why the choice disappeared.
**And the icon is what the app does** (0.190.265, and remade at 0.190.268, the owner: *"change the logo, now it is the bluetooth logo, put a mouse
with a bluetooth logo, better"* and then *"The mouse icon does not have detail either.. work on it"*): the body of a mouse with the two buttons in
the light tone and the body in the shadow, the line that separates them and the wheel with its ridges, and **the Bluetooth logo in a badge** at the
corner —paper disc, ink ring and the rune of always, which is the same gesture as the `About` disc.

**The two icons follow the house palette and not a catalogue** (0.190.268): paper 255, body 221, shadow 187, detail 170 and ink 68 —the
values that come out of counting the twenty-eight drawings of `tools/icons/`—, a sixteen-pixel outline and forty-four corners. The
first attempt, with Lucide's drawings as they come, was of a thin and white line and was not of this set (docs/45).

#### A controller that was already on (0.190.263)

From the owner's board, on opening *bt HID* and pressing the switch:

```
[I][APP] bt hid: bringing the radio up
[I][NVS] cfg/bt = on
E (83461) BLE_INIT: controller init failed
[W][BT] the radio did not come up (259): the keyboard and the mouse have nothing to use
```
**259 is `ESP_ERR_INVALID_STATE`** and it says exactly one thing: `esp_bt_controller_init()` has found the controller **already initialised**. It is
the same lesson as the wifi of 0.190.221 —what is initialised once is not initialised twice—, but here what left it on
was not our code:

- **A `nimble_port_deinit()` that fails halfway**: `esp_nimble_deinit()` returns early when `esp_nimble_hci_deinit()` says no, and
  then `esp_bt_controller_disable`/`deinit` **are never reached**. The controller stays on for the rest of the boot and
  every following attempt receives the same 259.

And there was a second thing, worse because it was invisible: **`g_the_stack_is_up` was not undone** in `keyboard_stop()` or `host_off()`. After
taking the stack down, the next `bt on` thought it was already there, skipped `nimble_port_init` and went off to register services on a dead host.

What [`the_stack_up`](../../lib/hal_esp32/src/bluetooth.cpp) does now:

1. **The flag goes down with the stack** in the two places that undo it.
2. **The state is asked before initialising** (`esp_bt_controller_get_status()`). If it is not `IDLE` **it is nobody's** → it is undone here
   (`disable` + `deinit`) and the radio is tried again. The log line says the state that was there and what has been done with it, that is, a 259
   does not come back without an explanation. *(1.0.13 removed the mesh, which was the only thing that could leave the controller up without being
   ours: this branch was the refusal that was counted on, and now there is nobody else to ask.)*

#### The `-1` was the host without memory, and the word was a keyboard's (0.190.264)

The second board, with the controller remedy already inside, got **further and failed at the next step** —which is exactly what it had
to do if the first hole was the real one—:

```
I (32181) BLE_INIT: BT controller compile version [59725b5]
I (32182) BLE_INIT: Bluetooth MAC: 30:ed:a0:ad:0a:fe
E (32214) BLE_INIT: hci inits failed
E (32215) BLE_INIT: nimble host init failed
[W][BT] the radio did not come up (-1): the keyboard has nothing to use
```
And the owner, reading it: *"'the keyboard' maybe we are confusing ourselves?"*. Yes: the door is called `keyboard_start` since all this was a keyboard and the
message came out of that name, on a board that is a mouse.

- **`-1` is not any error code**: it is what `nimble_port_init` answers whenever the host fails (`return ESP_FAIL` written by hand inside IDF),
  that is, it hides the reason. Inside it, the first thing the host does is `os_msys_buf_alloc`, and **this one does return `ESP_FAIL` when a
  `calloc` does not fit**: the host could not take its work blocks (12 × 256 + 24 × 320, plus the event, command and
  ACL queues) in the internal RAM, because the radio's controller had already eaten some thirty kilobytes of it.
- **The remedy**: `CONFIG_BT_NIMBLE_MEM_ALLOC_MODE_EXTERNAL=y`, which makes `bt_osi_mem_calloc` ask for `MALLOC_CAP_SPIRAM`. It goes to the two
  bands that have a radio **and** PSRAM (`lilygo-t5s3-idf` and `m5-paper-idf`, in `sdkconfig` and in `sdkconfig.defaults`); the ATOM and the devkit, which
  do not have it, stay as they were. **The controller does not move there** —its memory must be internal—, and what moves there is the host: some
  twenty kilobytes that thus do not depend on how many are left free when an app turns Bluetooth on.
- **And the log says what it did not say before**: the internal memory free and the largest block at the moment of bringing the stack up, and a second
  line when the code is `ESP_FAIL` that names the two possible causes —the host's blocks, or an HCI callback already taken—.
- **The word, fixed**: the sentence comes out of `g_device_mode` —`the mouse`, `the keyboard`, `the keyboard and the mouse`— and success says
  `the device is up as "lunokOS-XXYY" (the mouse)`.

**Tried**: `lilygo-t5s3-idf` and `m5-paper-idf` compile with the `sdkconfig` change (a whole IDF rebuild on both, because
`sdkconfig` is not a code file), and `emulator` still compiles. **What cannot be tried without the board is that the mouse shows up on the
phone**: what should come out in the log now is `the radio is up for the mouse: N B of internal memory before, M B after`.

#### The wifi radio has a switch (0.190.221)

The owner: *"If I tap the bluetooth icon I see in the log: `[I][NVS] cfg/bt = on`. But on the wifi one I have not seen any reaction. It is quite simple... the same
as cfg/bt cfg/wifi on/off. If you activate the wifi (you go to "on") it is off at that moment, it initialises"*. And he was right that there was no
reaction: the wifi key called `net::connect_stored`, that is, **it tried a connection**, and on a board that has no saved network
it answered with a warning about a connection that nobody had asked for.
- **`cfg/wifi`, a word in the store like `cfg/bt`**: `cfg wifi on|off` at the prompt and the card's key do the same, and what is read
  afterwards is **the result and not the wish** —a radio that does not start undoes the choice and says so.
- **And to do it, the driver had to be separated from the radio**, which this band had in a single `espWifiReady()`: `esp_netif_init`, the event
  loop, the two interfaces and `esp_wifi_init` **cannot be done twice** (the second answers `ESP_ERR_INVALID_STATE`), and
  what is turned on and off is `esp_wifi_start`/`esp_wifi_stop`, which can be done as many times as needed. `wifi_driver_up` does the first
  (once) and `wifi_radio_up`/`wifi_radio_off` the second; the old name `espWifiReady` stays as an alias of the second, because all the paths
  that were already there meant exactly that.
- **Turning the radio on installs it if needed**: this is what the owner asked for with "if you go to on and it is off at that moment, it initialises".
  Turning it off releases whatever there was (`esp_wifi_disconnect`) and stops the driver **without uninstalling it**, that is, turning it back on
  does not pay for the driver again.
- **The saved word is honoured at boot**: `kernel::net::boot` looks at `cfg::wifi_on()` and turns the radio on, as the Bluetooth keyboard does since
  0.190.180; if it does not start, the switch turns itself off again and the log says why.
- **And what it does not mean is on, either**: this system uses the network and lets it go when the job is done (`net::poll` closes the radio
  **three seconds** after the last answer, since 0.197.0 —docs/75—). The switch says "the radio can work", and that is why the key
  does not turn itself off when a task ends: what does the job is `wifi connect`/`http get`/`ntp`, and the switch is the person's door
  (docs/30, docs/75).
- **And the radio that the person has turned on is not closed by the kernel**: with the switch true, a job does its thing and the three-second window does not
  open; turning it off is the business of whoever turned it on.
- **When the association fails, the HAL says why**: `INet::wifi_last_reason()` returns the IDF code (`WIFI_REASON_AUTH_FAIL` 15, 201
  `NO_AP_FOUND`, 204 `HANDSHAKE_TIMEOUT`…). The kernel uses it so as not to retry what is already known to come back the same: a bad password
  is not retried three times, and a network that cannot be seen is (docs/30, docs/75).
- **And when what is missing is room, the HAL says so** (0.200.70): `INet::last_refusal_was_memory()` and `IBluetooth::last_refusal_was_memory()`
  separate a board that has no memory for the radio from a broken radio —from outside both say the same—, because what has to be
  done is the opposite: the first wants a restart with the heap empty and another attempt, and the second does not. Wifi has the exact code
  (`ESP_ERR_NO_MEM` from `esp_wifi_init`); Bluetooth guesses it from the largest block that was there before asking for the NimBLE stack
  (`kRadioNeedsBytes`, 29 544 B). **Since 0.200.72 this number is what the board has learned** (`bt/need`, written by the delta of
  internal memory of the first good boot) and the 29 544 B is only the reserve of the first time, which is the only thing that can be said
  before this board has ever had the radio up. What the kernel does with this answer is in docs/75.
- **Where it is**: `INet::wifi_radio_on/off/is_on` in `hal/hal.h` (with a default definition, like the rest of the HAL), `wifi_driver_up` and
  `wifi_radio_up` in `hal_esp32/src/net.cpp`, the emulator in `hal_emulator`, `kernel::net::radio_on/off/is_on`, `cfg::wifi_on`/`set_wifi_on` and the
  `WiFi` key of the panel's card.

#### What has been added along the way (0.190.189 → 0.190.191)

- **The name of this board carries the address** (0.190.197): `lunokOS-A1B2` with the last two bytes of the radio's MAC (`ESP_MAC_BT` of
  the eFuse, which can be read before the stack synchronises), and `lunokA1B2` if the name did not fit in the scan response. A name equal on
  all the boards is a list of keyboards that nobody can tell apart.
- **And the bonds are really saved** (0.190.197): `CONFIG_BT_NIMBLE_NVS_PERSIST` was not there, that is, the radio's store lived in RAM.
  The symptom was not any error but two things that never worked: a phone's keyboard had to be paired again on every restart, and
  `bt host reconnect` could not find anything. Now the bonds go to the NVS partition that the system already has for the settings.
- **The names in the list** (0.190.189). A device's name does not fit in the thirty-one bytes of the advertisement: what carries it is the **scan
  response**, which arrives as a second event of the same address. The row is updated instead of being discarded, and the discovery is
  active and without a duplicate filter. **It was a mistake of mine** and the owner saw it from the board: *"0 (no name) 68:13:85:87:EE:3B other
  … There are no names?"*.
- **`bt scan [seconds]`** (0.190.191): three seconds by default and up to sixty, because a device that sleeps is not seen in three seconds.
- **And the list says what each device is** (0.190.196, the owner: *"I don't believe it does not fish a single name! nor identify the type, nor any additional
  info (battery signal… I don't know some more data)"*). What was read from the advertisement was the name and that was all; now three things that
  are there and were thrown away are also taken out: the **signal** (`disc->rssi`, in dBm), the **appearance** (`0x19` of the Bluetooth registry: phone, computer,
  keyboard, mouse, television…) and the **first sixteen-bit service** it advertises (`0x1812` is a HID, `0x110B` an audio device). The type
  is the appearance, and if there is none the service; and when the tables do not know it, the line below says the numbers instead of inventing a name.
  **What cannot be had in the scan, and it is said**: the name of a device that does not advertise it can only be read **by connecting** (GAP Device Name,
  `0x2A00`), and the battery the same (`0x180F`); they are the two jobs left in this list.
- **Going back on its own** (0.190.191): the bonds live in the radio's store, that is, `host_reconnect` asks
  `ble_store_util_bonded_peers` and throws the link at boot, **without waiting** —the boot must not cost half a second of prompt.
- **And if there is nothing to go back to, the radio does not turn on to ask** (0.190.203). The empty-store path came out leaving
  `g_host_wanted` true and the stack on, and that was seen on the Paper at every boot: `bt` said `host: on` without anybody having
  asked for it, and the controller —and the PHY with it— ran for a bond that did not exist. The first boot of a board that has never
  paired anything took it all away, and the log says it with two lines that do not look like the same subject: `W (861) esp_psram: … 4MB
  is mapped` and, two and a half seconds later, `W (5480) phy_init: failed to load RF calibration data (0x1102), falling back to full
  calibration` —the `phy_init` partition was empty because in this build the radio had never run, and the full PHY
  calibration is what was in between—.
- **And the remedy is not to take the stack down right there, and that was learned with a panic**: the first version of this fix called
  `host_off` just after having brought the stack up, and the board answered `Guru Meditation Error … LoadProhibited` with the trace in
  `ble_hs_event_start_stage2 → ble_hs_start → ble_hs_sync → npl_freertos_callout_is_active` and `EXCVADDR 0x0`, announced every two seconds
  with `NimBLE: Host not enabled. Dropping the packet!`. **A `nimble_port_deinit()` just after `nimble_port_freertos_init()` leaves
  the host's running task with its structures already freed.** Getting rid of the stack is only safe when the stack has finished
  being born, and the place where it is done is the `bt off` of the prompt.
- **The good answer is not to turn it on**: a one-byte mark in the NVS (`bt/paired`, written on the `ENC_CHANGE` without error and erased on
  `bt host forget`) answers `host_remembers()` without opening the stack, and the boot only reconnects if it says yes. A virgin board does not
  touch the radio and does not pay the PHY calibration for nothing; the `bt host reconnect` of the prompt goes over the mark, because there
  a person has asked for it. The mark tells the truth in both directions: if it says yes and the store is empty —the other end has
  forgotten us—, the mark is erased and what is left is what there is (docs/50, docs/60, docs/70).
- **The keys of the virtual keyboard** (0.190.191): the HID's **output report** is what the phone writes to turn on Caps Lock, and
  now it is read (the `0x2A32` of the boot and an output **Report** characteristic `0x2A4D` for whoever speaks the report protocol) and it is said
  in the log and in `bt`. The board has no physical keyboard: knowing it is the only thing that can be made of it.
- **The mouse** (0.190.191): the same `0x1812` service with a report of **three or four bytes** instead of eight. It is distinguished by the
  **size** and it is counted —where it is and which buttons it has, in `bt`—, and the click goes to the log when it changes (a movement does not: a mouse makes dozens
  per second). **The cursor on the page is not there**: that is a UI job and not this file's, and doing it halfway would be a mouse that
  moves an invisible pointer.
- **What is still not there, and it is said**: the keyboard's **battery** (`0x180F`/`0x2A19`) wants a second service discovery inside the
  chain of callbacks that makes the keyboard work, and this chain has not been wanted to be tangled for a piece of garnish data.
- **And what it costs, row by row** (0.190.199, the owner: *"the stats command is falling behind… I cannot find the bluetooth and I am sure there are
  many more missing, probes are needed everywhere"*). The radio and opening an app were the only two jobs that had no row in `stats`,
  and now they have five: **`radio.up`** (turning the stack on, through the device door or the host one: the price is the same and it is what
  decides whether the radio fits on a board without PSRAM), **`radio.scan`**, **`radio.pair`** (bonding or going back to a known one), **`radio.tap`**
  (one key, with the wait for press and release inside) and **`app.start`** (the interpreter and the first turn, around `luabind::start`).
  None of them is inside the HAL: **the HAL measures nothing** —the probes are put by the kernel around the calls—, which is the same rule
  that makes a driver not know that `stats` exists (docs/75).
- **`keys_arrived` is not measured, and it must be said why**: the keys that arrive from the air are handled on the **NimBLE thread** and not on the turn, and
  the metre has no latch. A write from there would fight with the kernel's `stats`, and a counter that breaks is worse than a
  dark one: what is counted is the **turn that the key wakes up**, which is already in `kernel.loop` and in `queue.wait`.

## A2DP: the radio that sends sound (0.200.75)

The owner: *"on this one we will use bluedroid instead of nimble, we will use A2DP to send tones to a bluetooth speaker"*. It is the first radio
of this project that **is neither a keyboard nor a network**, and what changes is not an option: it is the whole stack.

### Why a new band and not an option of the ATOM

- **NimBLE does not have Classic in this IDF.** A2DP is a profile of **Classic Bluetooth**, and the host that carries it is Bluedroid
  (`esp_a2d_source_*`). The `BT_CLASSIC_ENABLED` of the Kconfig depends on `BT_BLUEDROID_ENABLED` and on `IDF_TARGET_ESP32`, and that is all: on the
  S3 it does not exist. That is, a build cannot have NimBLE's keyboard and A2DP at the same time, and that is why the same chip has **two
  bands**: `m5-atom-lite-idf` (NimBLE, the usual one) and `m5-atom-lite-bluedroid-idf` (this one) (docs/80).
- **The controller runs in dual mode (BTDM)** even though BLE is not used here: the IDF's `wifi_provisioning` has a BLE part
  that calls `esp_ble_gatts_*`, and these symbols only exist if the *host* compiles the BLE half —with the host halfway
  the link fails with half a dozen `undefined reference`, checked by compiling—. With the whole host and the controller halfway
  the stack is not in the combination the manufacturer supports: what is paid is **one** BLE link (`BTDM_CTRL_BLE_MAX_CONN=1`) and
  what is saved is a boot that nobody has been able to try.
- **What it costs**: 33.0 % of static RAM and 93.3 % of flash of the 2.5 MB slot, against 28.3 % and 86.9 % of the NimBLE
  band. The numbers and what is left free are in docs/75.

### What the driver does, and what it does not

| Piece | Where it lives | Why |
|---|---|---|
| The stack (controller → Bluedroid → GAP → A2DP) | `lib/hal_esp32/src/a2dp.cpp` | It belongs to the chip and not to the board: the same code would serve any ESP32 with Classic |
| The tone generator | the same file, inside the fill callback | The stack calls it **from its task** when it wants more samples, and entering the interpreter from there would be asking the turn for something the radio's task cannot wait for (docs/30) |
| The rest when the app that made it sound is no longer there | `lib/kernel/src/a2dp.cpp` (`poll`) | A radio that sends whistles to an empty living room is worse than a radio that is on, and an app that dies cannot silence itself |
| The prompt's words (`bt` in source mode) | `lib/kernel/src/shell.cpp` | It is the same command as the ATOM's keyboard, with another side |

### Three things that were learned from the manufacturer's source

- **A device's name does not arrive as a property.** In this stack the result of a discovery carries **three** properties —the
  class, the signal and the EIR— and the name's (`ESP_BT_GAP_DEV_PROP_BDNAME`) is never set (`btc_gap_bt.c`, `BTA_DM_INQ_RES_EVT`).
  That is, looking at it would be a branch that never runs.
- **And the EIR is not a string**: it is a list of items `[length][type][data]`, and the name is the item of type **0x09** (whole)
  or **0x08** (short). Copying the whole block gives a name that starts with a length byte —and it is what would be seen in the list—, that
  is, it is walked item by item, as the *Supplement to the Bluetooth Core Specification* says.
- **Pairing is *Just Works***: no input/output capability and a variable PIN, which is what a speaker can answer
  because it has no keyboard to put a number on. Without saying it, the stack asks for a pairing that nobody can answer and the link is
  left half done.

### The sound tap

1. The link comes up and the event says `CONNECTED`: the driver **asks** whether the media channel is ready
   (`ESP_A2D_MEDIA_CTRL_CHECK_SRC_RDY`) —it cannot open it blindly—.
2. The answer arrives as a `MEDIA_CTRL_ACK`, and then yes: `ESP_A2D_MEDIA_CTRL_START`.
3. The stack starts asking for PCM, and the generator fills it. **Without a tone, the buffer goes in silence and the stream is not stopped**: a
   link that opens and closes for every tone is a stack that never finishes sounding.
4. `tone(hz, ms)` counts the samples that are left; when it reaches zero the buffer stays in silence by itself. `tone(hz, 0)` does not end:
   `silence()` or the kernel's turn stops it.

**The wave is square**, and not out of laziness: a square is a counter and a comparison —`2^32 · f / 44100` is the phase step
in 32-bit fixed point, and the overflow is the turn of the wave—, that is, no table and no floating point are needed to sound an
exact number, and what is heard is the frequency. The level is **half range** (8 000 of 32 767) because a tone at full
range clips at the converter and sounds distorted.

### The position log, which belongs to the system (1.0.9)

The owner: *"The coordinates obtained by the GPS have to be saved to the SD with the time. The system has to do this, not an app. It is passive, it does not make
calls to the GPS, when any app asks for the GPS the system takes the opportunity to obtain the position and save it together with the time in a text log
on the SD, before sending it to the lua app"*.

- **Where**: at the door that all the apps use (`kernel::gps::fix`), **before** answering. What an app reads and what the
  card has cannot disagree, and no app or new call to the receiver is needed: what is saved there is the position that the app has asked for.
- **And with nobody asking** (1.0.12, the owner: *"Make the GPS able to keep working in the background (the system receiving nmea lines and
  saving it to the SD as I told you to do)"*): if the receiver's switch is on (`cfg.gps()`, the button of the `gps` app and
  `cfg gps on`) the kernel's turn (`kernel::gps::poll`) writes the line itself, that is, the log keeps growing with the
  screen on another page or with no app open. The door of `fix` does nothing more: the duplicated line is taken out by the comparison
  with the last one saved.
- **File**: `/sd/logs/gps.log`, one line per position and plain text:
  `1765000000 41.3874000 2.1700500 8` — the time in epoch seconds (or `-` if the board does not have it), the latitude and the longitude with seven
  decimals, and how many satellites have been used. An app reads it with `fs` and converts it with `time.date`.
- **Without duplicates**: the same place twice is the same place, and the log grows with the trip and not with the clock. The
  comparison is with the last one written in this power-on, and at boot **the last line of the file** is read (ninety-six
  bytes, not the whole file) so that the first point of a restart is not written again (docs/50, docs/70).
- **And a position that has not moved is not a position** (1.0.17, the owner: *"the gps log cannot have repeated entries, if the position has not
  moved there is no record, it is only written when the coordinate changes"*): exact equality was not enough, because the
  receiver has its own noise and a still board gives a different `*_e7` at every rounding. What is compared is **the distance**:
  less than thousandths of a thousandth of a degree in both coordinates —some eleven metres north to south and some eight east to west— is the
  same point and does not deserve a line. The floor is `kMovedE7` in `kernel/src/gps.cpp`.
- **The card is the condition**: if there is none, nothing is saved and nothing crashes; the day there is one, the log starts.
- **What it does not have yet** (and which will be needed when there are months of data): a size or a rotation of the file. Today it grows without limit.

### The two faces of the device and the apps that turn them on (1.0.8)

The report map of this board carries the keyboard **and** the mouse, and what can be turned off is what the board **writes** for that
side (`bt.keyboard([on])` and `bt.mouse([on])`, and at the prompt `bt dev keyboard|mouse on|off`). The **Bluetooth** app is the one that rules: the
two switches are its own and a person leaves them as they want.

**And the pages that use a side turn it on when they open** (the owner: *"If the app opens it has to activate bt dev keyboard on. The mouse
HID one has to do the same with bt dev mouse on"*): `btkbd` turns the keyboard on and `bthid` the mouse, because a page that sends
keys or moves a cursor with the side off does nothing and does not say it anywhere —what is seen is an app that does not work—. **And they turn it off again
on leaving only if they turned it on**: the device that a person has configured in the Bluetooth app has to keep being theirs.
When an alarm window pushes the page aside, `on_close` leaves it as it was and the app's body turns it on again on returning (docs/30).

### How it is known that data is passing (1.0.2)

The board's light says Bluetooth in three ways —it breathes when there is nobody, steady blue when there is a device, blinking while
data is being sent (docs/30)— and the "while data is being sent" **is not an estimate**: it is a counter.

- **`IA2dp::fed_calls()`** is the number of times the stack has asked for samples; the driver's fill callback increments it, that
  is, **the same place that fills the buffer**, and it is reset to zero when the stream is opened and when it is closed. The kernel reads it through the service
  (`kernel::a2dp::fed_calls()`) and Bluetooth makes of it the question that the light wants (`bt::data_calls()`), without the light knowing what
  the audio is.
- **It is a one-word number and not a latch**, like the rest of this file: the stack's task writes it and the kernel's turn reads it,
  and the worst that can happen is that a turn sees the number from a microsecond ago.
- **The bands that do not have A2DP answer zero** (the interface has it by default), that is, the light stays with the breath and the steady blue
  of the BLE keyboard and there is no `#if` in the kernel.
- **What counts is the sound and not the keyboard**: a keyboard that writes characters does not make the light blink because what the owner wanted to see
  blinking is what is being sent (the audio); the connected keyboard does make the steady blue, which is the question `bt::a_peer_is_there()`.

### Two tasks and no latch

What is in `a2dp.cpp` is written from the stack's task (the callbacks) and is read from the kernel's turn, and all that the
two touch is **a one-word number** (`the state`, the tone's counters) or a row that only changes while the discovery
is running —and a person reads the list when it has already stopped—. A latch here would be a latch that the sound task would have to take
for every sample, that is, a block on the speakers' path to protect a name.

### Memory, which in this band is what decides (learned on the board, 6/12)

- **The sound source is this band's Bluetooth**, that is, it goes through the same path as the ATOM's keyboard: if
  `esp_bt_controller_init` (or Bluedroid, or the source) returns `ESP_ERR_NO_MEM`, the kernel's service asks for the **silent restart** —the
  `Please wait` card, the saved page, a single chance— and the next boot tries it again with the heap empty. The driver
  says whether what was missing was memory with `last_refusal_was_memory()`, and the Bluetooth switch of the settings turns on the source
  of this band and not the keyboard (docs/30, docs/75).
- **Two ACL links and not one** (`CONFIG_BTDM_CTRL_BR_EDR_MAX_ACL_CONN=2`, the manufacturer's value): with a single one, a second attempt to
  bond to it while the first link was still closing was rejected by **our** controller with `HCI_ERR_MAX_NUM_OF_CONNECTIONS`
  (0x09), and the stack said it as `SDP - Rcvd conn cnf with error: 0x9` and `BTA_AV_OPEN_EVT::FAILED status: 2` (`BTA_AV_FAIL_SDP`).
  1.2 KB of DRAM so that a retry does not fall on its own.
- **The two figures in the log**: before asking for the stack it is said what there is (`B free, N in one piece`) and, when it comes up, what has been left and
  how much it has cost. It is the number that the next board asks itself before trying it (docs/75).

### What this band does not do

- **It is not a receiver** (`sink`): neither the driver nor `bt` carry it, and a `bt sink` is a refusal with the reason.
- **There is no AVRCP**, that is, the board does not control the speaker's volume nor tell it what is playing; and **there is no codec selector**:
  what the stack negotiates is SBC, which is the only thing this IDF carries as a source.
- **It has not been tried with a real speaker**: this session has neither the board nor the port (and the port is the owner's). What is
  checked is that the band compiles and that the stack links whole; the first `run speaker` on the board is what will say it.

### What the board has taught about the tone (6/12, 0.200.75)

- **The prompt's tone does not silence itself**: `bt tone 1000 1000` comes out of the prompt, where **there is no page in the foreground**, and the first version
  silenced it on the next turn —the tone lasted zero and what reached the headphones was silence, with the stream open and all—. What is
  remembered is whether the tone was asked for by a **page**; the rule ("a tone does not survive the app that made it sound") still holds only
  for it, and the prompt's one is stopped by `bt silence` or by its own `ms`.
- **The stream opens with the first tone and closes when it is over**: opening it costs the SBC encoder and its TX buffers
  —`osi_malloc(4096+16)` per packet, and on the board a link without any tone left an app without memory to start—, that is, a
  paired and silent speaker costs the link and nothing more.
- **The `STOP` is asked for once**: it is asynchronous and the state does not change until the stack answers, that is, asking for it on every turn
  filled the queue (`un-acked a2dp cmd: 3`) and left the `bta_av_str_stopped: audio_open_cnt=1` in the log. And a tone that arrives while
  it was closing **opens it again**.
- **What has travelled is said**: on opening the stream the two heap figures are written (`54 328 B free, 49 152 in one piece`) and on
  closing it, **how many bytes of PCM the encoder has swallowed and in how many calls**. A tone that sounds and a stream that has not carried a single
  byte look the same from outside —no sound— and want to be fixed in opposite ways (docs/75, docs/95).
- **And the device's name is not lost when bonding by address**: `bt connect aa:bb:…` left `sink: (no name)` for a speaker that
  the discovery had already named; now the name is looked up in the list.

### The melody, and why it is played from the prompt (0.200.79)

**The app and the source do not fit at the same time on this chip, and it is measured**: the board has **181.1 KB** of heap; with the source on
**59.0 KB** are left, and the peak of a Lua interpreter in this band is **54.3 KB**. What is left for the SBC encoder is 4.7 KB when it
wants about sixteen, and the `min free heap` of the log reached **624 B**. It is not a matter of order: it is that some fifteen kilobytes are missing.

The paths to recover them and why they have not been taken (yet): the **BLE of the host** cannot be removed because `protocomm_ble.c` is compiled
whenever there is Bluedroid (`if(CONFIG_BT_BLUEDROID_ENABLED)` in `components/protocomm/CMakeLists.txt`) and without its symbols
the link fails; the **encoder's buffers** (4 × 4 112 B) are fixed by the IDF; and **making the interpreter cheaper** means registering the
API tables on demand, which is surgery at the heart of `luabind` and has to be tried on the board.

**What does fit is the melody as data**: `bt play elise` reads `/apps/elise/res/tune.txt` —one line `<note> <sixteenths>`, and
the lines that start with `#` are comments—, turns it into steps and gives them to the driver, which **walks them inside the sound task** (the fill
callback counts samples and changes note when it is due, with ninety per cent of the time sounding and ten per cent of gap). That is,
the prompt returns at once, the tone stops by itself at the end, and the same melody is read by the `elise` app with `fs.read`: **a single copy**
(docs/30, docs/75).

### The volume, which is the inside one and not the outside one (0.200.80)

`a2dp.volume(p)` and `bt volume [0-100]` move **the amplitude of the wave inside the samples** —from 0 to 32 000 of 32 767, that is, the 100 % stays
a little below the background because a square at full range clips—, not the speaker's knob: there is no AVRCP in this
build, and therefore this board cannot turn the potentiometer on the other side of the wire (docs/50).

**The number is saved** in the store (`bt/vol`) when the driver accepts it, and the service's `boot` puts it back in the source when it finds it: it is
a decision of the person and not a number of the driver, like the Bluetooth switch. The default is the **25 %** that before was
written by hand (`8 000`), and the level is recalculated instantly, that is, a `bt volume` with a melody half played is noticed at once.

### The three apps that use this API

`speaker` (find and bond), `tones` (make it sound) and `elise` (a melody), all three from the shell and without a page: what a person
reads is the port (docs/40). **`elise` plays the opening theme of *Für Elise*** —Beethoven, 1810, that is, public domain— as those
QBasic programs did with one `PLAY` after another: **one note at a time**, with the left hand interleaved and the whole written in
**sixteenths of 150 ms**, which is what makes the melody sound as everybody remembers it with a single tone. `-2` plays it twice, `-f` and `-s`
move the tempo, and an empty line or `stop` end the app (the owner: *"make an app that plays Für Elise with tones"*).
## A page, with TLS, without stopping the system
`http_get_start` does not download anything: it saves the address and raises a task with **10 240 B** of stack, which is the one that does
the job. The kernel asks `http_poll` on every turn and gives the answer as a promise.

| Who | What it does |
|---|---|
| Task | `esp_http_client_init` → `open` → `fetch_headers` → read → `close` → publish (or throw away, if nobody wants it) |
| Kernel | asks the state on every turn, counts the deadline, copies the body and **frees** |
| Radio | is brought up because the request carries `needs_network` and is closed three seconds after the last job (0.197.0, docs/75) |

- **The TLS, thin** (0.197.9, the owner: *"Remove the old protocols and read the page to save some stack and heap"*): the numbers
  are **from the IDF 5.2.1 documentation** (§ *Mbed TLS → Reducing heap usage*, the `https_request` example with the server validation
  on) and not measurements of this house: by default **42 196 B**, variable-size buffers 42 120 B, without saving the other end's
  certificate 38 533 B, and **with dynamic buffers 22 013 B**. That is, what is gained is twenty kilobytes, and the difference
  matters because `esp-aes` needs a **contiguous piece of internal RAM** to decrypt every record —the `Failed to allocate
  memory` with which the weather app was left without a forecast (0.197.8)—. What has been put in `sdkconfig.defaults`:
  `CONFIG_MBEDTLS_DYNAMIC_BUFFER`, `DYNAMIC_FREE_CONFIG_DATA`, `DYNAMIC_FREE_CA_CERT` and `SSL_VARIABLE_BUFFER_LENGTH`; the other end's
  certificate is not saved (`SSL_KEEP_PEER_CERTIFICATE`); and **out go the protocols and curves that are not used**: TLS 1.3
  (experimental, client only and incompatible with the dynamic buffers), DTLS, the client session tickets, and the
  Brainpool curves and the 192 and 224 bit ones (docs/50, docs/75).
- **TLS**: `esp_crt_bundle_attach`, the build's bundle of authorities
  (`CONFIG_MBEDTLS_CERTIFICATE_BUNDLE=y`). There is no certificate written in the repository and there is no
  way of disabling the verification.
- **The errors are said by their name**: what is `>= 0x8000` comes from the TLS stack; the four codes that
  are from the socket and not from the certificate (`CANNOT_RESOLVE_HOSTNAME`, `CANNOT_CREATE_SOCKET`,
  `FAILED_CONNECT_TO_HOST`, `CONNECTION_TIMEOUT`) stay as `kConnect`. The rest is `kTls`, and the kernel
  makes `E_TLS` of it instead of making believe that the server was not there.
- **A page that does not fit is refused, not cut**: on reaching the ceiling **one more byte** is read; if
  the server still has it, the error is `kTooBig`.
- **If nobody wants it** (`http_release` with the job half done, or `wifi stop`), the task frees by
  itself what it had asked for.
- **`HttpResult` carries no headers**: nobody has asked for them and a list costs memory (docs/75).
- **A POST carries a body and its headers since 26/12/2026** (the chat app of DeepSeek): `hal::HttpOpts` grew
  `post_body`, `post_len`, `header_names`, `header_values` and `header_count`, and the board writes them with
  `esp_http_client_open(client, post_len)` + `esp_http_client_write` and one `esp_http_client_set_header` for each
  header. The caps are the kernel's (docs/30): a kilobyte of body and two headers, which is what a request of a chat
  needs and what fits in the static block of `lib/hal_esp32/src/net.cpp` — the job is one `static HttpJob`, not a
  thing of the kernel's stack, because a kilobyte of body on that stack is a stack that does not come back. **Two
  kilobytes since 26/12/2026**: the agent mode of the chat carries the definition of the tools in the same body.

## Power: sleep and speed

- **Two depths.** `kLight` keeps memory, the interpreter and the console and the system carries on where it was;
  `kDeep` only keeps what is in RTC memory and the board **boots again**, and what was running comes back
  from the session log (docs/30).
- **It wakes by the RTC timer and by the button.** The wall clock survives deep sleep
  because the IDF saves it in RTC memory and we keep the mark there (`RTC_DATA_ATTR`), and
  `esp_timer_get_time` keeps counting, that is, on returning the system knows how much it has drifted.
- **This chip's RTC is the internal RC oscillator** (there is no 32 kHz crystal on the board): the drift
  is real and it is a number that has to be measured (docs/90).
- **The serial port does not wake it.** `esp_sleep_enable_uart_wakeup` exists, but a character that arrives
  while it sleeps is lost; and that is why a board **without a clock chip does not sleep on its own**: a board without
  a screen that falls asleep when nobody writes would eat the person's keys. On the Paper it does,
  and only when there is a pending alarm (docs/60).
- **The line has been flushed before stopping the clock.** A `write()` to the console returns when the byte is
  in the port's buffer, not when it has come out through the wire, and both sleeps stop the UART: without waiting, the last
  line a person reads arrives **cut in half**. The kernel asks the console for it
  (`IConsole::flush()`) just before calling the board's `sleep`, whichever sleep it is; on the ESP32
  that is the PAL's `flush`, which waits for the FIFO and the UART's shift register to be empty
  (with a ceiling of one hundred milliseconds, 0.190.69). It is in the kernel and not on each board because the console
  belongs to the system and not to the chip.
- **The processor starts at 160 MHz** and can go to **240 or 80**, never below: the clock is moved by
  `esp_pm` since 0.190.175 —which keeps the APB and the tick in step— and below 80 the APB goes down and no peripheral
  reconfigures itself —not even the serial port, which is the only interface of this board. A value that is not one of the
  steps is refused, not rounded.
- **And the line has also been flushed before moving the processor** (0.179.43): the serial port's speed
  comes from the bus clock, and the chip recalculates it when the frequency changes. The bytes that are already
  in the FIFO and in the shift register come out at the previous speed and the port shows them as
  **garbage**, that is, the corruption falls on the **last line written before the change** and not on the one that
  comes after. It was seen in the board's log: `[D][PANEL] paint 60,356 72x76 … (page 108lx␘␂����2,
  76 rows of 36 B)` with `[I][POWER] cpu 160 MHz from 240` on the next line. `move_to` and `set_cpu_mhz`
  flush the console (`IConsole::flush()`) before calling the board, for the same reason as sleep.
- **And the console does not hang from the APB** (0.190.177, seen on the ATOM on 21/11: `lunok> [I][P��f␙�X] cpu 80 to␀␘L␓␘…`): the ESP32's UART takes
  the baud from its source clock, and `UART_SCLK_DEFAULT` is the **APB** — the same one that the DFS moves. The PAL declares it with **REF_TICK**
  (1 MHz, which the IDF keeps when the APB changes) on the ESP32 and with the **crystal** on the S3; 115 200 over 1 MHz is a divisor of 8.68 that the
  peripheral accepts with the fractional part (docs/60).
- **And there is DFS since 0.190.175** (before, this line said the opposite): `CONFIG_PM_ENABLE` is in the eight bands and the
  clock is moved by `esp_pm` between a **floor** and a **ceiling** that `power::apply_the_range` tells it. The chip keeps the tick, the APB and the
  PLLs in step when it changes, and the drivers of **SPI master, I2C, I2S and SDMMC take their APB lock** during the transaction, that is,
  the screen, the touch, the T5S3's panel and the card do not notice the change. **And the automatic light sleep, since 0.190.178,
  is there too** —0.190.175 left it off on purpose and this line said that the tickless would have its own idea of quiet:
  what was missing was not the idea but **the question**. The power management calls `the_doors_are_shut()` before every sleep, and this
  latch is only open while the kernel's turn waits on the queue with the board's doors armed (`open_the_nap_doors`, docs/60).
- **And the floor and the ceiling can be limited** (0.189.107 and 0.190.175, the owner: *"[X] Frequency scaling allowed: [X] 80Mhz
  [X] 160Mhz [X] 240Mhz"*, and then *"the middle toggle, out"*): `Allow 80 MHz` and `Allow 240 MHz` are the only two settings and
  they are the `min_freq_mhz` and `max_freq_mhz` that the chip receives —`cfg freq 240 off` brings the ceiling down to 80 and `cfg freq all` brings them back—
  and **the ceiling holds for everybody**, also for a job that asks for the top to paint, because a setting that is only a
  suggestion is not a setting. **The 160 is not a setting**: `cfg::set_freq_allowed(160, …)` answers no, because the DFS can go
  through any frequency between the floor and the ceiling and one that cannot be allowed or forbidden must not be a toggle (docs/30,
  docs/60).
- **And a finger on the screen wants the top** (0.190.87, the owner: *"If the finger is touching the screen and there is cpu scaling => 240mhz"*).
  While there is a contact, `power::note_a_finger` takes the ceiling lock —the finger releases it and not a clock— and the chip has nothing to
  decide: the load of a still finger is that of a bored board, and what that finger expects is the answer of a widget. **It goes through the
  same `hold_cpu` as always**, that is, with the scaling off it moves nothing and the `Speed:` row rules (docs/60).

## Turning off everything that can be turned off

> **No hardware is added without its power policy.** Sleeping is the only way of saving
> battery, and a piece that only knows how to turn on is half done.

Three questions before writing the driver of a new piece, and the answers go to the board's
document, not into the head of whoever wrote it:

1. **Does it have a supply that can be cut?** It is turned on just before using it and turned off again
   at once; never on "just in case".
2. **Does it have a rest mode of its own?** (the IT8951E panel has `PON`/`POFF`, the GT911 accepts a reset, the
   SHT30 takes a measurement and goes back to sleep.) It is entered when the system sleeps and when nobody is looking at it.
3. **Can it wake the system?** If it can, it must appear in `power.caps().wake` and it must be a real wake
   source: a promise that the hardware does not keep is worse than not having one.

And what there is today, without promising anything that has not been measured:

| Rail or piece | State |
|---|---|
| Main power hold (**GPIO2**) | **Always on**: without it the board turns off. Letting it go is the last step of **turning it off** (`poweroff`), and the whole sequence is the manufacturer's: **GPIO23** (panel supply), **GPIO5** (HY2.0 ports), **GPIO2** and deep sleep of the chip. With the cable plugged in the current does not drop, and that is why the last step is the sleep: the board goes quiet anyway (measured in the code of `M5Paper_FactoryTest`, `Shutdown()`) |
| Panel supply (**GPIO23**) | **Off**, and it stays that way until the panel driver arrives (docs/90) |
| Supply of the HY2.0 ports (**GPIO5**) | **Off**, the same |
| SD card | **It has no switch**: whatever is in the slot consumes while the board is on. It is a fact of the board and not a decision |
| BM8563 (coin cell) | The system does not govern it: the cell keeps it when there is no power. What the I2C consumes at rest **is not measured** |
| WS2812 lights | A light that is on consumes while it is there; the kernel turns them off when the app leaves (docs/30) |

**The hold of the current goes first, and that was a two-second error** (0.189.24, the owner: *"Does the poweroff leave the board
stupid? I can't start it without plugging it to a usb?!"*): the **GPIO2** was held from `caps()`, and `caps()` arrives
**after the splash** —a `gc16` of the whole panel, seconds of ink—. The SY7088's switch lets the board go **about
a second** after pressing the key, that is, with the battery the board **turned itself off halfway through its own
boot** and only the cable held it. Now it is done **before anything else**: in the board's `setup()` and on the
first line of `kernel::boot()`, which is how the manufacturer's own library does it (`M5EPD::begin()` does
`enableMainPower()` on the first instruction). It is `IPlatform::hold_the_power()`, a call that on the emulator only counts
(`emu::held_the_power()`) and that on boards that do not hold their power with a pin does nothing.

**And turning it on when it is off is a key, not a GPIO**: the Paper board has no way of starting the ESP32 from the
buttons, because **when it is off the ESP32 has no power**. The only two inputs are the **PWR of the dial, pressed and
held for about 2 s** (the manufacturer's manual says so: *"Power on: Press and hold the power button (rotary switch)"*), which is
a circuit, and **the BM8563's alarm**, which reaches the same power circuit and is what `M5.shutdown(5)`
of the official `RTC_WakeUp` example uses. **With the cable plugged in it is another story** (0.189.24): the board cannot be turned off
—the manufacturer says so— and what leaves it quiet is the **deep sleep**, which before was armed with no wake and left
a board that only a reset turned on again. Now the sleep arms **`ext0` on GPIO38** (the PWR key, which is in the RTC
domain), and pressing it wakes it again; with the battery the current has already dropped before this line and the arming means nothing.
An `esp_sleep_enable_ext1_wakeup` on GPIO37/38/39 would be a **sleep with the current held** (a key wakes it and the
page starts again), which is another thing than `poweroff`, and it is what the **`deepsleep`** of 0.189.25 does: the board
**does not take GPIO2 down**, puts the panel to sleep and takes GPIO23 and GPIO5 down and arms **`ext0` on GPIO38**; a press of the
dial's key turns it on again. **The rest costs**: the chip and eight megabytes of PSRAM in self-refresh are a few
milliamps and not zero, that is, days of battery and not months, and that is why it is a separate command (`deepsleep`, the moon of the
card, `sys.deepsleep()`) and not what `poweroff` does.

**And since 0.190.15 the clock chip is not disarmed in this sleep**: the board only has one (`IPower::sleep`) and
what decides whether the clock stays armed is **the time** it has been told, not who asks for it. With an alarm in
the queue —also if it is a person who asks for the sleep— the clock stays armed and its `INT` turns the board on again if the current really goes
away, and the chip's timer brings it back if the current holds; without any alarm the clock is disarmed, because nobody
has asked for it to come back on its own (docs/60). `sleep_with_the_keys` no longer exists in the HAL: a board with a key sleeps with
`sleep(kDeep, 0)`.

**And the third door is the finger, and this board's `IPower` says it** (0.190.16): `wake_on_touch()` /
`set_wake_on_touch()` are the question and the switch, off by default. With the switch on, the Paper's power-down **does not cut
`kPanelPowerPin`** —the GT911 lives on that rail and a controller without power does not hear anybody—, rests the screen and arms `ext1` on
**GPIO36** with `ESP_EXT1_WAKEUP_ALL_LOW`: the GT911 takes the line down when a scan has a frame, and with a single pin "all low" is
"this one low". **And the line is not armed until the chip has let it go** (M5Unified #91): the GT911 has it low while there is a frame that
nobody has read —and pulses it again while the host does not read—, that is, a sleep armed with the line already low wakes
at once, and again on every attempt. The power-down reads the state and writes it to zero (`ITouch::flush`, the `M5.TP.flush()` of the
original) and waits for GPIO36 to be high before arming; if it is not after one second, the finger is not a door of that sleep and the rail
of the panel is cut again (except for a wake by an alarm, which keeps it for the image). What it costs is the panel's and
the touch's current during the whole sleep, and that is why it comes off. `ext0` (the key) and `ext1` (the finger) coexist: they are two conditions of the RTC block and the board wakes with whichever
arrives first. **And the chip says which of the two it was** (0.190.19): `ESP_SLEEP_WAKEUP_EXT1` is `WakeCause::kTouch` and `EXT0` is the
button, that is, the wake log says "a finger on the screen" or "the dial's key" and not both at once.

**And a power-down that has not touched the screen does not take the panel's rail down** (0.190.19): `IPower::sleep(mode, at, keep_the_panel)` is the
parameter that says it, and the Paper receives it when the run has been a wake by an alarm with nobody in front. The panel's controller
keeps its state and the image it shows —what it costs is the controller's rest current— that is, the next wake
does not have to reinitialise the panel or repaint it. The three
power-downs of the board are thus: **`poweroff`** cuts the current (months, and only the dial's key), **`sleep <time>`**
cuts the current with an alarm that turns it on again, and **`deepsleep`** leaves the current on with a key to come back.
What **cannot** be done is waking a chip that has no current: no board does that.

**And the fourth thing that is known how to do with power is not to spend it waiting** (0.190.63, the owner: *"[X] Light sleep instead of wait. Apply
lightSleep everywhere you can"*). `IPower::nap(max_ms)` is a **light sleep with a short return time**: the chip stops the clocks, the RAM and
the state are not lost (it is not a reset) and the RTC timer brings it back; the answer is always, that is, whoever asked for it follows
its path. `can_nap()` is the previous question, because the wake doors are the board's:

| board | `can_nap()` | why |
|---|---|---|
| Paper | **yes** | the dial's key (GPIO38), **the GT911's line** (GPIO36, which falls while there is a finger and rises when the frame has been taken: it is the edge that a light sleep wants) and the console |
| ATOM, Matrix, T-Koala, ESP32 | **yes** | the board's key and the console |
| T5 E-Paper S3 Pro | **no** | its console is the **chip's USB** and a light sleep stops that peripheral: the prompt would go deaf on every nap |
| the emulator | **no** | the PC does not sleep, and a run that stopped on purpose would only make the tests slower |

The console is **the door that cannot be lost**: `esp_sleep_enable_uart_wakeup(0)` and, if the chip does not take it, the nap is not done. Each
door is armed with `gpio_wakeup_enable` (low level, which is what a key to ground and the touch's open line do) and **it is all
disarmed on leaving** with `esp_sleep_disable_wakeup_source(ESP_SLEEP_WAKEUP_ALL)`: the IDF keeps the wakes in a static structure that
deep sleep also reads, that is, a nap that left the console armed would end up waking a deep sleep for a key that
is no longer —and the timer's count is set to zero with them (`esp32_note_wake_cleared`), or the `disarm` of afterwards would ask the chip
to take out something that is no longer there— (docs/60, docs/95).

### The paths of the sleep, and the touch (0.200.55)

**The owner: *"review all the shutdown paths for sleep (there should be a single path!)"*.** There were **five** ways of bringing the board down and
the panel was put back in **three** different ways, one of which was tied to a switch that has nothing
to do with it. The table, which is the one this version leaves written so that it does not come unstitched again:

| path | who asks for it | what it does to the touch on going down | what it does to it on coming back |
|---|---|---|---|
| **the turn's nap** (`open_the_sleep` + `close_the_sleep`) | the loop, when it has nothing to do | `open_the_nap_doors` arms **all** the lines (the screen included) by **level**; `rest_the_lines` comes out of it by setting back the type register that it had saved | **`power::the_glass_has_woken_up`** → `touch::rearm` |
| **the nap the chip does on its own** (`esp_pm` + the `the_doors_are_shut` latch) | the IDF, inside the `pop`, with the doors open | the same (the path above opens them) | the same `close_the_sleep` |
| **the nap an app asks for** (`power.sleep{mode='light'}`) | an app | `Esp32Power::sleep` → `open_the_nap_doors` (the same doors) | **the same** `the_glass_has_woken_up`, from `request_sleep` |
| **deep sleep** (`SleepMode::kDeep`) | the idle policy, an alarm, `power.sleep` | `T5S3`: with *Wake on touch* off, `sleep_now` (the chip sleeps) **and the reset held**; with the switch on, the chip stays awake and scanning; `Paper`: the panel rails go down | **it is a restart**: `hold_the_power` lets the latches go and does the reset pulse, and `Gt911::probe` opens the whole screen again |
| **the power-off** (`power_off`) | the person | `Paper`: `glass_->rest()` and the rails to zero (the GT911 loses power); `T5S3`: the `BATFET` | the button, and a cold boot |

**And the rule that comes out of it is one**: **what arms a line by level is the board's path, and what makes it act again on a falling
edge is the controller, in a single place** (`kernel::power::the_glass_has_woken_up`, which calls `touch::rearm`). Before there were three exits of a
light sleep and only one asked anything of the screen —the loop's nap, and **only with "Wake on touch" on**—, and the T5S3 (where `can_nap()` is
false, that is, the only possible light sleep is the one an app asks for) was precisely the band where this call never happened. The
log says it once per run: `POWER: the glass's line is a falling edge again after the light sleep` (docs/50, docs/60, docs/95).

**And what the chip answers when it has not yet loaded its configuration is not written over** (0.200.55): the controller a deep
sleep left asleep answers at `0x8140` before it has loaded `0x8047`, so the block read back is a hundred and eighty-six zeros —and the
driver used to write the checksum of that empty block and the `fresh` byte that makes it the chip's own, asking for a rate and a line mode
it could not take. `Gt911::set_config_byte` now refuses a block that is not a configuration (`x_max` or `y_max` zero), says it once
(`TOUCH: the glass has no configuration to change yet`) and leaves the unit's own settings alone (docs/50, docs/95).

**And deep sleep never listens to it, the nap does** (0.190.152, the owner: *"the UART does have to wake lightSleep, otherwise the shell cannot be
used over serial (it eats characters) but not DeepSleep"*). They are two questions and both have to be asked
separately: the **switch** of the Battery tab (`cfg.uart_wake`, key `uartwake`, `cfg uartwake on|off`) says whether the person wants the cable
to wake the nap, and the **board** says whether its console can be a door with `IPower::the_console_can_wake()` — the T5 S3 Pro
answers no, because its console is the chip's USB. With both in favour, it is armed in `nap()` and in the explicit `sleep light`; in
`SleepMode::kDeep` it is never armed, because the deep sleep path clears **all** the sources before arming its doors. A
nap that eats what a person writes is worse than not saving anything, and closing this door leaves a warning in `CFG`
(docs/30, docs/60).

### The T5S3's deep sleep doors, and the one that cannot be one (0.191.5)

The owner: *"the T5S3 pro has problems with deep sleep…. review the manufacturer's code and find out how to do deepsleep with IO48, rtc alarm and
touch on the touch panel as wake sources"*.

**First, the hard answer: `IO48` cannot wake this chip from a deep sleep, and there is no way of doing it in software.** An
ESP32-S3 only accepts as a door a line of the RTC domain, which are **GPIO0 to GPIO21** —`SOC_RTCIO_PIN_COUNT` is 22, and
`esp_sleep_is_valid_wakeup_gpio()` is literally `RTC_GPIO_IS_VALID_GPIO()`—, and the IDF call says it by its name:
`gpio 48 is an invalid deep sleep wakeup IO`. And on this board **GPIO48 is `EP_CKV`**, the panel's vertical clock
(`#define EP_CKV (48)` in the manufacturer's `docs/pin_define.md`): an **output** that this house moves to paint and that has nothing to say about
when it has to wake. The light sleep does accept any GPIO (`gpio_wakeup_enable` + `esp_sleep_enable_gpio_wakeup`), and that is why
the `S3` button and the console are there as doors of the nap; deep sleep, no.

**The three doors that this board really has**, and all three are in the RTC domain:

| door | pin | who takes it down | what is needed for it to be a door |
|---|---|---|---|
| the module's BOOT | **GPIO0** | a person | nothing: it is what the manufacturer arms (`esp_sleep_enable_ext0_wakeup(BOARD_BOOT_BTN, 0)`). **The catch**: it is a *strapping* pin and, pressed at the moment of the reset, the board boots in download mode |
| the clock's alarm | **GPIO2** | the PCF8563, when its alarm goes off | that its line be high before arming —if it is already low, the door is open and the wake would be immediate, and the code leaves it out and says so— |
| the touch | **GPIO3** | the GT911, when a scan has a finger on it | "Wake on touch" on, the controller **awake** and scanning for the whole sleep |

**And what the manufacturer leaves commented in its code is a false lead**: `// esp_sleep_enable_ext1_wakeup((1UL << KEY_BTN),
ESP_EXT1_WAKEUP_ANY_LOW);`. That `KEY_BTN` **is not defined anywhere** in its repository, and the board's real button —the `S3`— hangs
from the expander with its interrupt on **GPIO38**, which is not in the RTC either. It is not that he did not want it: it is that there is no pin to do it with.

**What this board does with the minimum** (the owner's decision, 24/11: *"Nothing more: the BOOT and the alarm, and that is all (minimum consumption)"*): the
"Wake on touch" switch stays **off by default** and the touch controller is held in reset before sleeping, which is what spends the least;
the `S3` button is not added (it cannot). That is, the doors of such a board are **the timer, the BOOT and the clock's
alarm**, and the power-down line says them before going down:

```
[I][POWER] deep sleep with nothing to come back for: its doors are the timer, the BOOT key (a short press: held down
           it wakes in the ROM's download mode) and the clock's alarm (the board's own key cannot wake a deep sleep)
```

**And the warning about the short press is not a detail**: GPIO0 is the *strapping* pin of the download mode and the chip looks at it again in the reset
that is a wake, that is, a long press boots the board into the ROM's loader and it looks dead. There is nothing to do in
software —when the chip looks at the pin, this code is not running yet—, and what can be done is saying it where a person reads it.

**And two things were wrong in this band**, both found reading its `ui_sleep()` next to our `sleep()`:

- **The touch's reset was always held low.** The manufacturer does it (`digitalWrite(BOARD_TOUCH_RST, LOW)`, `gpio_hold_en`,
  `gpio_deep_sleep_hold_en()`) because its sleep only comes back with the BOOT, but we copied it **also when "Wake on touch" was
  on**: a low held reset leaves the GT911 in forced rest, that is, it does not scan, its line never goes down and the door that
  had just been armed never opened. The finger could not wake the board, and the code said it could. Now the reset is only held when the screen
  **is not** a door, and a controller that had fallen asleep (because the switch was off in a previous sleep) is woken with
  `wake_up()` before being one.
- **The LoRa and GPS rail** was only turned off at boot. The manufacturer closes it in its `ui_sleep()`
  (`io_extend_lora_gps_power_on(false)`) and now it is also closed before going down: a board with that rail on would sleep with the
  module powered and the GPS writing to its port.

**And the wake line no longer misleads.** `esp_sleep_get_wakeup_cause()` only knows how to say "a line of the `ext1`", and the chip's clock
translated it to *"woken by a finger on the glass"* whether it had been a finger, the BOOT or the alarm. Now the board answers which of the three
has gone down —`esp_sleep_get_ext1_wakeup_status()`, which gives the pin map— through a new HAL door (`IPower::the_door_that_opened()`), and
the two lines say it with its name:

```
[I][BOOT] back from a deep sleep, woken by the clock chip's alarm: an alarm, nobody in front, the glass is not touched
[I][POWER] last sleep #3 after 184203 ms up: armed clock+key+glass, open nothing, low lines c1 k0 g0, and it came back by the key of the board
```
### A key that cannot do anything is not drawn (0.191.9)

The owner: *"the poweroff doesn't work? it is plugged in and it stays with the poweroff button enabled, but I don't see the poweroff splash"*, and then:
*"if it cannot be turned off while plugged in, simply don't show the button"*.

**The system card asked the board about almost all of its keys and not about the shutdown**: the cross (`can_be_left`), the arrow
(`views()`), the wheel (`g_present.settings`), the padlock, the moon (`can_deep_sleep`) and the three of the radio (`available()`). `Poweroff` was
`return true` and that was it. And with the cable in, the T5S3 **cannot cut its own power** —the charger holds it up, and that is the manufacturer's rule, which
its example states with `battery_25896_is_vbus_in()`—, so the key was drawn, the person pressed it and nothing happened.

Now `key_is_there` asks `power::can_power_off()` like all the others, and the top row of the card **goes from three to four keys**
depending on the board:

| board | the top row |
|---|---|
| with a latch on the supply and no cable | **Poweroff** · Sleep · Reboot · Lock |
| with the cable in, or without the latch | Sleep · Reboot · Lock |

**And the prompt path said two contradictory things in two consecutive lines**:

```
lunok> poweroff
powering off...
this board cannot cut its own power: it holds nothing to switch off, or the cable is keeping it up
```

The "powering off" was written **before** asking. Now it asks first and one of the two comes out: the promise, or the reason. **And the
refusal no longer touches anything**: until today the app was closed —with its goodbyes and the page lost— and right after it said no, so the
board stayed on having done half the job.

**And if the power does not go away even though the board could do it** —a bus that does not answer, a charger that refuses—, the screen does not keep saying
yes: the image of the way down is removed, the home page comes back and the log says so.

### Coming back from a sleep washes the screen thoroughly (0.191.8, and the boot with no image in 0.191.10)

The owner: *"when coming back from deepsleep you have to clean the screen thoroughly"*, and then: *"and is the screen cleaned properly when the system
boots or wakes?"*. The answer, looked up in the log and not assumed:

| path | who washes the screen |
|---|---|
| **waking from a deep sleep** | `splash::wash(kGc16)` of the whole panel, before any page draws (0.191.8) |
| **boot with the system image** | `splash` itself: `show` and `show_plane` ask for a `gc16` of the whole panel, so the image **is** the wash |
| **waking from an alarm** | nobody, and deliberately: the screen sleeps and what is there is the image the sleep left on it (0.190.19) |
| **boot with no image** | nobody until 0.191.10 → now `splash::wash(kGc16)` |

The last one was the hole: with no image, what remained was `ui::owe_the_page()`, which pays **the view** (540×892 at 0.48) and nothing more, so
the forty-eight rows of the bar and the twenty of the bottom strip only received the `gld16` of the bar —which over dark ink leaves a
ghost— and the board showed the shadow of the clock and of the line of the previous run.

### A whole strip that has another page below it washes (0.200.42)

The owner: *"clean it with the quality it takes"*. The ghost above was not only the button's: **every time the page below the bar
changed** —an app that starts, a page coming back from the whole screen, a new size— the strip was drawn whole with `gld16`, which
does not flicker at all and leaves two sixteenths of what was there plus one of dirt. Over the black letter of the page that was there, the paper of
the bar landed on level thirteen instead of fifteen, and on leaving the full screen the first letter of the title of the page could be read
inside the bar.

Now two doors and two modes, which is what the change asks for: **a strip that is drawn because what it has below is something else**
(`g_whole_changed`: `refresh()`, `show(true)` and the first turn of the button) goes with **`gl16`**, which washes the sixteen levels with a single
flicker; and **a strip that is only redrawn because an icon has appeared and the title has more or less room**
(`signs_changed`) stays with `gld16`, because down there nothing is anything but its own. The boxes of the hour and of the title are not touched:
a box does not change the page below.

### On coming back from a sleep, `splash hide` goes before the app (0.192.2)

The owner: *"when coming back from deep sleep you have to do splash hide before continuing with the app"*.

The return has two halves and until today only one of them washed. When **there is somebody** in front, `kernel::boot` washes the whole screen before
asking for the home page (0.191.8). But when the wake is **from an alarm** the screen stays asleep on purpose and the boot **touches nothing**;
if later a page has to come out —the alarm that raises the Clock, the page of the person coming back—, `shell::run_app` limited itself to
marking **the page's debt**, and a debt is paid with **the view** (540×892 at 0.48) and with **the mode the app asks for**: the drawing of the
sleep stayed on the two strips of the system —which belong to no app— and in all the holes where the page has nothing, and a `du` or a `gl16`
over that ink left it half erased.

Now `run_app`, when it finds the screen asleep, wakes it and does **`splash::hide()`** —the whole screen with a `gc16`— **before** the app
draws. Two things that make it fit:

| case | who washes |
|---|---|
| the wake of a person | `kernel::boot`, before asking for the home page; `run_app` finds the screen awake and pays nothing |
| the alarm that raises an app, or a page coming back with the screen still asleep | `run_app`, before the first ink of the app |
| an app with its own image (`shows_a_picture`) | nobody here: the image washes the whole screen a little further down, and two passes in a row would be half a second for nothing |

### Every splash washes the whole paper (0.192.1)

The owner: *"every splash has to do a complete wash of the paper."*

The doors of this file were three and one did something else: `show` (the image of a moment) and `show_plane` (a plane of the screen)
asked for **`gc16` of the whole panel** from the start, and `hide()` —the "back to paper", which is what `splash hide` does, what an
app with `ui.splash_hide()` does and what is paid when a download does not go through— asked for **`gld16`** since 0.190.42. A `gld16` over the
ink of an image or of a page does not take it away: it leaves it half erased, and what has been seen is the drawing of the sleep or the page from before
in the shape of a ghost.

Now **all three ask for sixteen levels of the whole screen**, and the door says so: `splash::wash()` no longer has a mode, because the only thing that
called it with a `gld16` was `hide()` and a door that only knows how to say one thing must not ask it. The price is the half
second flicker that the `gld16` saved, and what is bought is that behind a splash nothing that is not paper remains, ever.

### What the cell carries when the board goes down, and what it has cost (0.192.0)

The owner: *"I want the system to log the battery load and the time before entering poweroff or DeepSleep, so if you wake up very quickly
we can know. Also count the battery consumption while asleep/off."*

A board that has really slept and one that has come back at once had **the same log**: the one of the way down. What separates them is
what the cell has lost while nobody was there, and that is why the measurement is two lines and one row in the store.

**Before going down** (`power::note_the_load_before_the_way_down`, called by the deep sleep and by the power off):

```
[I][POWER] the deep sleep at 21:47 UTC: 4020 mV, 82 % of the cell, 943 mAh left, 74 mA going out
[I][POWER] the power off at 21:47 UTC: 4080 mV, 88 % of the cell, 1012 mAh left, 0 mA at rest
```

**And the boot that comes reads it, compares it and spends it** (`power::say_what_the_way_down_spent`, in `power::boot`):

```
[I][POWER] the board was asleep 10 min (21:47 UTC → 21:57 UTC): the cell 4020 → 4014 mV and 82 → 81 %, and 12 mAh gone = 72 mA on average
[I][POWER] the board was off 50 min (21:47 UTC → 22:37 UTC): the cell 4080 → 4072 mV and 88 → 87 %, and 12 mAh gone = 14 mA on average
```

Three things make it honest:

| what | how |
|---|---|
| **the mV and the points** | on all boards (`IPower::battery`) |
| **the mAh and the average mA** | only on the board with a coulomb counter (`IPower::battery_detail`, the BQ27220 of the T5S3); what is not known stays at `-1` and the line says *"this board cannot count the charge"* |
| **the time** | the time of the board's clock, and a board that has none says so and shows the numbers anyway, without an average that would be an invented division |

**The row goes to the store before `settle_before_leaving`** (`power/before`, `kind hour mv points mAh mA`): a write after that
point would stay in RAM and the chip would take it with it. And **a spent row is not read again**, because a wake that found the row of
another run would count the same consumption twice.

### The wake that said it was an alarm and was a person (0.191.11)

The owner: *"Review DeepSleep again, pressing the Sleep button it does not turn off, and on coming back it does not clean???"*.

`esp_sleep_get_wakeup_cause()` only knows how to say "it was a line", and on the T5S3 **the three doors of the deep sleep are the same line** of
the `ext1`: the alarm of the PCF8563 (GPIO2), the BOOT (GPIO0) and the finger (GPIO3). What there was until 0.191.10 was `RtcClock::last_wake()`,
which answered "the clock" whenever the PCF8563 had the alarm flag set —and the previous sleep had set it, or an alarm already
delivered—. With that answer the kernel believed the board had come back **for an alarm**, and an alarm does not touch the screen:
`display::set_the_glass_asleep(true)` makes **every** paint stay in memory. What a person sees is a board that comes back with the
drawing of the sleep on the screen, whose page never appears and whose screen is never washed.

Now the question has a name and it is answered by whoever holds the map of the lines:

```cpp
enum class Door : uint8_t { kUnknown = 0, kTimer, kKey, kGlass, kClock, kMore };
virtual Door the_door_that_opened() const;
```

`hal_t5s3` answers it with `esp_sleep_get_ext1_wakeup_status()` and the three pins, and the kernel makes the policy: **a line that is a person
wins over the clock** —if the finger or the BOOT are among those that came down, there is somebody in front and the screen has to wake—, and a board
that cannot say it answers `kUnknown` and leaves the answer of its clock as it was. The boot line comes out of it telling the truth:

```
[I][BOOT] back from a deep sleep, woken by the key of the board: a person, the page comes back
[I][UI] the glass comes back from a sleep: washed whole with gc16
```

**And a way down that the board refuses does not leave the drawing of the sleep on the screen.** `power::request_sleep` draws the image, waits for the ink and then
asks the board to go down. If the board says no —no door that can be armed, an `ext1` that the chip does not take, the time that has passed while
the session was being written and the drawing was being painted—, what remained was a board **on** with the drawing of the sleep and the app already closed. Now the
same is done as when a power off does not happen: the image is removed, the home page comes back and the log says so.

**And the way down says where it stops**, because the log of a sleeping board and that of one that has come back at once were the same text:

```
[I][POWER] deep sleep with nothing to come back for: its doors are the timer, the BOOT key (…)
[I][POWER] the chip stops here: a line after this one is a chip that came back
```

**And the wash of the screen leaves its line since 0.192.4**: the paints of `splash` go **straight to the `ISurface`** and do not pass through
`display::present`, which is who writes `[D][GLASS] flush …` —so a pass of the whole screen was **invisible to the log** and that of a
return that washed and that of one that did not looked the same: they did not look—. Now `splash::wash()` says what it has painted and what it has cost
(`the whole glass, gc16, 320 ms: paper`), which is the line that says whether the panel has taken the wash or not.

**And the order of the touch, which the log showed** (0.191.11): the real way down carried `[W][I2C] write to 5d failed (ESP_FAIL)` just
before going to sleep. `T5Power::sleep` held `TOUCH_RST` low —what the manufacturer does— and then `arm_the_doors` sent it the sleep of the
GT911 over I2C (`writeCommand(0x05)`): the bus was calling a chip in forced rest. Now the sleep of the controller comes **first** and the held reset
is **the last** thing done to it, inside `arm_the_doors` and only when the doors are already armed, so a refused way down does not leave the screen
without touch until the next reset.

The drawing of the sleep is painted by `splash` **outside anybody's page** (`hal::ISurface`, not the canvas), so the first page of a run
that comes back left it in all the holes: the app paints **its damage** and the old ink stays where it has nothing —and in the two strips of the
system, which belong to no app—. The page's debt (`ui::owe_the_page`) covered it halfway, because what it pays is **the view** and not the
screen.

**Now it is paid on the screen and before any page draws**: `splash::wash()` is the same pass as `hide()` —the whole panel, not the
view— and since 0.192.1 **always `gc16`**, both on waking from a sleep and on `splash hide`:

```
[I][BOOT] back from a deep sleep, woken by the power coming back: a person, the page comes back
[I][UI] the glass comes back from a sleep: washed whole with gc16
```

After this wash the page **owes nothing**: what remains below the first page is paper, and the first drawing of the app only paints its
own boxes.

**And it is not paid when the screen sleeps**: a wake by an alarm does not touch a single pixel on purpose (0.190.19) and what is on the screen is the image
that the sleep left there; when the person is there, the page that arrives washes. The price of the wash is a whole pass of the panel —on the
T5S3, some eight hundred milliseconds— and it is what a clean screen is worth.

## The console

The first bytes that come out of a terminal at 115200 **are not ours**: before the PAL opens the console the
chip has already printed what its ROM prints (the reset line and the `ets Jun 8 2016…`) at **74880
bauds**, and a terminal at another speed reads a pile of `0x00` bytes out of it. What is ours is
washing **the input**: `pal::init()` empties whatever has arrived and the kernel waits for the line to go quiet
before reading the first order. **It does not wait for a clock** (0.190.21): the UART counts the edges of the
RX pin, shows the level of the line and keeps the bytes nobody has read, and
`IConsole::wait_quiet()` returns when there has been no edge and no byte and the line is high for
~12 ms —the maximum of the chip's RX timeout, 126 symbols at 115200—. The quarter of a second is only the
**ceiling** of a line that does not go quiet; a `break` (low line) does not count as quiet, and neither does a byte in the
FIFO or in the driver's ring. On battery, the bridge on the other side has no power and the pin
is left floating: the wait puts the internal pull-up on it, which is what makes "high and quiet" mean
"nobody is talking".

### How long a key takes to reach the prompt (0.190.190)

The owner: *"can we make the keyboard on the serial port more responsive? … I suppose it is the kernel's turn"*. It was not the turn, and neither was the
nap: the path of a byte has **four** stations and the two that weighed have been trimmed.

| Station | Before | Now |
|---|---|---|
| The peripheral receives the byte | driver ISR, 1 024 B ring | same |
| **The PAL thread finds out** | asked `available()` **every 5 ms** | **the driver's event queue**: the ISR unblocks it |
| The turn picks it up | `pop` from the queue, woken by the event | same |
| **The echo to the terminal** | **the whole line on every key**: `\r` + prompt + the whole line | **one byte**, when the cursor is at the end |

- **The driver's queue is the interrupt** the owner was asking about, and the peripheral was already there to do it: `uart_driver_install` with
  `queue_size` makes the ISR leave a `UART_DATA` in it and the PAL thread blocks on it with `portMAX_DELAY`. **The bytes are not touched**:
  the event says there are some and whoever reads is the turn. And on the **USB-Serial-JTAG** board, which has no driver with a queue (the FIFO is read by
  hand), the polling drops from five milliseconds to one.
- **The echo was what was noticed the most**: [`redraw_line`](/home/sharek/code/lunokOS/lib/kernel/src/shell.cpp:423) rewrote the whole line
  for every character, so typing an order of sixty characters was seven bytes of prompt plus sixty **on every key**, and the
  cost grew with what you had already written. With the cursor at the far right, now the character is written and that is it; when the cursor is in the middle,
  or there are spaces to erase, it is rewritten, which is when the redraw is what is needed.
- **What has not been touched**: the `wait` of the turn (up to a second when there is no app) does not change the latency, because the event wakes it;
  and the nap does not come in while you type, because every byte renews the quiet counter and the gate is ten seconds.

### The cable terminal: who reads the keys now (0.190.222)

The owner: *"I want a complete migration of the shell to this serial terminal. Being able to move the cursor, do effects, and colours gives a lot of life :)"*.
What is below the prompt is still the same shell, and what changes is **who reads the bytes**. There are three decisions and none of them is
free:

- **A single reader**. The `console` component carries `linenoise`, which reads through `stdin`; if the `pal_rx` thread kept notifying the turn and the turn
  kept reading, there would be **two editors** over the same ring and the keys would be split at random. With the terminal up
  (`IConsole::has_a_line_editor`) **the turn does not read** —`read()` answers zero— and the PAL thread **does not notify**, but it keeps **emptying the
  event queue** of the driver: the UART ISR leaves one `UART_DATA` per burst and a full queue makes the driver shout and lose
  events, which is a fault in the log that is no fault.
- **A single write path**. With the terminal, everything the kernel writes —the log, a table, a notice— goes through the VFS `write` and
  not through the peripheral's FIFO. Two pens on the same paper step on each other: a log line would fall **in the middle** of an order being
  edited and the `linenoise` cursor would be left out of place.
- **And the terminal is multitasking** (0.190.243, the owner: *"the serial terminal has to be multitasking… so we can keep serving the user even if
  the screen is stealing a lot of turn time"*): **two tasks and the turn does not touch the wire**. `pal_rx` reads and edits the line;
  **`pal_tx`** is initialised with the console and stays waiting, and what the kernel writes is left in a **2 KB queue** (from the
  heap, since the Paper's DRAM has none to spare for a fixed one) that this task empties in contiguous spans —two writes never mix—. The turn
  only waits if the queue is full, with a ceiling of 200 ms. **And the writes that do not go through the queue** (`linenoise`, the probe and the
  wash, which belong to the component) **are done with the queue empty**: `flush` before each one. The emptying has two steps: the queue and then the
  peripheral's register, or whatever was left in the queue would not arrive before a `poweroff` (docs/30, docs/75).
- **The VFS driver, and the two consoles are not treated alike**. `linenoise` reads from descriptor 0, and that is why the console has to be in the
  VFS with a read that **blocks**. On the **UART0** the driver was already there since 0.190.190 (with its queue) and it only needs to be given to the VFS
  with `esp_vfs_dev_uart_use_driver`; the line endings are set explicitly (`ESP_LINE_ENDINGS_CR` on input, `LF` on output) and
  `stdin` without a buffer. **And `LF` on output means "do not touch anything"** (0.190.237, `components/vfs/vfs_uart.c`: the CR is only inserted
  when the mode is **not** `LF`), so the `CRLF` that this house writes by hand come out whole — which is what the IDF documentation
  asks for (*Console → Configuring UART*: the terminal sends CR when Enter is pressed and expects **CR LF** to go down a line). The manufacturer's `CRLF` mode
  (`esp_console_repl.c`) makes the same drawing from the other side: its code writes `\n` and the driver puts the CR in. On the **USB-Serial-JTAG** there was no
  driver since 0.190.91 —that board reads the FIFO with the low-level calls— and the terminal asks for one: it is installed with
  `usb_serial_jtag_driver_install` and given to the VFS. **If it does not start, the terminal does not
  come on**: `start_the_terminal` answers no and this board stays with the byte path as always, because a board without a terminal
  must have a prompt anyway.
- **The probe, once and before everything**. `linenoise` measures the prompt and the width by asking the other end (`␛[6n`) and waits for the
  answer through `stdin`: in a pipe that is not a terminal —`pio device monitor`, `cat`— the answer does not arrive and the first character of
  every line would eat the probe. So it is asked with `linenoiseProbe()` (half a second, without blocking) and, if nobody answers,
  **`start_the_terminal` says no and the shell stays with its own editor**. Espressif's REPL (`esp_console_new_repl_uart`) is not used
  because when the probe fails it is left with an `fgets` in ugly mode, and what this house has is better. The command names
  are registered with `esp_console` **only** for the tab and the hints (`esp_console_cmd_register` does not ask for any function), and the `help` of
  the house is not touched: whoever executes the line is the `shell` (docs/30).
- **What does not get through**: `linenoise` cleans the line with `sanitize()` before returning it, and what is not `isprint` in the C character set
  **falls**. So on the cable terminal an accented letter **does not arrive** at the shell —the byte path, the emulator and the
  screen console lose none—. It is a limitation of the component and it is said (docs/30, docs/85).
- **The memory**: the longest line is one hundred and twenty-seven characters, the history sixteen orders, and the finished lines go through a queue of
  four. If the queue fills, the oldest is dropped: a lost order is worse than two in a row, but whoever reads is the turn and the
  turn can take long.
- **The escape codes are filtered at the door and not at the writer** (0.190.226): the code always carries the colour and `shell::filter_ansi` takes it out
  when `ansi off`, at the only door of the kernel towards the console and also on the log line. What the person chooses lives in `cfg/ansi` and
  **nothing that they have not chosen is saved** (docs/30, docs/85).
- **And who decides when nobody has chosen is the probe** (0.200.14, the owner: *"ansi seems to have broken, make ansi off by default unless the
  sensor detects ansi"*): `IConsole::speaks_ansi()` of the ESP32 PAL answered **always yes** since 0.190.231 —the reasoning was that a
  cable can carry codes even if the monitor does not answer—, and with the factory value on the board sent colours and erasures to whatever
  there was at the other end. Now `speaks_ansi()` answers what `ESC [ 6n` answered (`the_terminal_speaks_ansi`, which is born false), and
  `shell::the_codes_go_out()` states the whole rule: **if `cfg/ansi` is there, the person decides; if it is not, the probe decides**. `ansi on` forces the
  codes on a monitor that is silent but paints —the one of `pio`, which eats the answers (docs/30, docs/50, docs/85).
- **The board must not get stuck, and that rules over the cursor** (0.190.225, the owner: *"It got stuck and I could not move the cursor"*,
  with `task_wdt: CPU 1: pal_line` in the log): `linenoise` lives off a **state on the stack** —the buffer, the prompt and **the width**— and off a
  width measured at the other end. If the stack fills or the measurement comes out wrong, `refreshMultiLine` **divides by zero** (on this chip, with no
  hardware division, the library routine spins forever) and `refreshSingleLine` walks a `size_t` down until it wraps:
  the task eats the processor and the `IDLE` of the second core never gets to run. Two defences: **eight kilobytes of stack** for the task
  —there were four— and **the width asked beforehand** (`␛ [ 6 n`, answer `␛ [ rows ; columns R`); if it is not a real terminal (twenty
  columns or more), the terminal does not come on and the shell stays with its own editor. And the log says how many bytes of stack are left after the
  first line (docs/50, docs/75, docs/85).
- **The console thread polls again** (0.190.225): it looks at the port every millisecond instead of sleeping on the driver's queue.
  **The interrupt has not been erased** —it is in `pal_esp32.cpp`, inside an `#if 0` and with its name— and with the polling the driver's queue is emptied
  **whole** on every round, because when it fills the UART ISR shouts from the interrupt (docs/50, docs/85).

- **And the probe is washed when nobody answers** (0.190.224): on a terminal the question is invisible, but on a monitor that is not one it is left
  written as `␛[5n` and it is the first thing a person reads on boot. It is covered with `\r` and eight spaces, and the log says what it takes to
  have a cursor and colours. **The list of monitors that work is not this house's**: the IDF 5.1 documentation (*Console → Line
  editing*) says that a monitor that only shows the raw bytes of the port cannot live with the line editor, and that the ones known to
  work are **GNU screen, minicom and `esp-idf-monitor`** (or `idf.py monitor`); `pio device monitor`, with any filter, is **not** one of them:
  it eats the terminal's answers. **There is no switch to force it**: without an answer, `linenoise` would eat the keys a
  person types until an `R` came out (docs/50, docs/85).
- **The size of the view is really asked for** (0.190.233, the owner: *"since it is an ansi session, you can get the size of the view, right?"*): two
  questions and neither is a bare `ESC[6n`. First **`ESC[18t`** (*report window size in chars*, an xterm extension), which answers
  `ESC[8;rows;columns t` —both data at once and the cursor still— and which **is not standard**: xterm.js implements it but turns it off by
  default (`windowOptions.getWinSizeChars`) and VS Code turns it on. If it stays silent, the `linenoise` method (`getColumns`): `ESC[999C` pins the
  cursor to the right margin and `ESC[6n` returns the column, which **is** the width, and the cursor is restored with `ESC[nD`. **Until 0.190.232
  it asked `ESC[6n` alone** and called width the column where the cursor was —which in the IDF log is the length of the last log line,
  because it ends in `\n`—, so the number in the log was not the size of anything. Both are saved (`g_columns`, `g_rows`) and **zero
  rows means "it has not said it"**. The reason of the refusal is also a reason: `kNoTerminal`, `kNoSize` or `kNoVfs`, because saying "no terminal" when
  the probe has answered is a log that lies (docs/30, docs/85).
- **And the console's tables can be read** (0.190.238): the inks are six and they are the house's (the pale cyan of the prompt, the grey of the middle
  of the screen, the green and the red of `log.cpp`), and the tables are made with `title`, `row` —a key of eighteen columns counted in visible
  characters— and `row_inline`. `stats` does not go through the shell and that is why it filters its table with the same `shell::filter_ansi` and the same decision
  `shell::ansi_on`: a second rule for the same switch would be the kind of thing this house does not want (docs/30, docs/85).
- **And every log line has the shape of the log** (0.190.289, the owner: *"There are also some messages in the log that are not in the system
  format"*): `log_say` left a sentence **without** the `[I][TAG]` prefix, and a line that does not have the shape of the others cannot be grepped
  with them. Those of the button below the screen and those of three presses now go through `log_printf(KLogInfo, "BUTTON", …)` and those of the sleep and the
  wake through `log_printf(KLogInfo, "POWER", …)`. The words are the same and the tag says who speaks; the `power: ` at the beginning has
  gone —it was the way of saying the same tag twice— (docs/30, docs/50).
- **And a session opened over the cable shows the owner's art** (0.190.232): five lines of boxes in white and blue (`ESC[0;97m`, `ESC[0;94m`,
  `ESC[0;34m`), the drawing the owner chose in `data/res/logo2.ans`, which is said when a session opens —the first Enter with the terminal
  closed— **and not on boot**, where it would come out on every flash. It goes **after** `login: a new session`, which still says what has happened, and **only
  on the cable**: `a_wire_console()` is the same door as the sleep latch, so the console that is hung (the screen, the emulator, the
  tests) does not say it. **The bytes of the `.ans` are inside the kernel and are not read from the disk**: `data/res` lives in `littlefs` and changing one
  letter there needs `uploadfs`, which rewrites the whole partition — and on the ATOM, with no card, it takes `/data` with the battery log inside.
  Every line of the literal ends in `CRLF` (the `.ans` carries a lone `LF`) and the last code is an `ESC[0m`, so that **the art does not paint the prompt**
  (docs/30, docs/70).
- **And it is drawn on the right, with the session and not in the corner** (0.190.234, the owner: *"put it aligned on the right at the top, as high as possible and
  as far right as possible"*, and then *"too high, it gets lost up there with the carriage return and I also see it jump from the right to the left
  before going up"*). **A terminal that scrolls has no corner**: putting the drawing on row one of the view makes the first line jump of the
  session push it up and take the first line with it, and the next one the second. So the art is drawn **in its place**, right after
  `login: a new session` and line by line, and it goes up with what the person types like any other line. The right is found **without
  asking the size**: on every line, `ESC[999C` leaves the cursor pinned to the right margin —the terminal does not let it pass, whatever the
  width— and `ESC[58D` brings it back the width of the drawing minus one (the five lines make 59 columns). **The cursor is hidden while it is
  placed** (`ESC[?25l` / `ESC[?25h`): what must be seen is the drawing and not the path. The size that 0.190.233 measures only serves not to
  draw too much (a terminal that declares fewer than 59 columns or fewer than 5 rows does not get the art), and **without ANSI nothing is drawn**
  (*"If there is no ansii, do not show the art"*). **And below the drawing, centred on its 59 columns**, goes the caption in white and bold
  (`ESC[1;97m`): the version and the board (0.190.239) — centred on the drawing and not on the screen, which is whose the caption is (docs/30, docs/85).

### The shell has its own task, and what it cannot do it asks for (0.190.244)

The owner: *"the Shell in an independent task cannot start apps by itself, it sends them to a queue so the kernel can execute them. Same to kill
an app. It is sent to the turn's task and there the app is killed or started. These queues have to be protected with mutexes"*.

Until now the line was read in one task (`pal_rx`), written in another (`pal_tx`) and **executed on the turn**: the terminal was
multitasking and the order of the tasks was the worst possible, because the line waited for the turn and the turn waited for the line. Now they are three
pieces:

- **`lunok_shell`**, the new task: it is initialised **right after the shell has its state and before the alarms, the app of the
  session and the home page** (0.190.246) and it stays waiting (`IConsole::wait_for_a_line`, twenty milliseconds of ceiling) for what `pal_line`
  leaves there. **The order is what makes it useful**: on a T5S3 every `epdiy` page is a `draw` of three hundred to four hundred milliseconds, and
  a task born after the home app would leave the port mute for the whole boot (the owner saw it: the `epdiy` logs and no
  prompt). The lines that arrive while the boot is still going stay in the queue and the turn carries them out on the first `poll`, and **the rest of the boot
  is done with the turn's latch in hand** so that the echo of a key does not come in while the screen and the interpreter are being mounted.
  **Six kilobytes** of stack: it reads, does the echo and leaves the line in the queue, so the orders that draw are carried out on the turn's stack, where they were
  carried out before all this. Priority above the turn, and it takes nothing from it: it spends its life waiting. **And this stack is in PSRAM since
  0.192.95** (`xTaskCreateWithCaps`), like the one of the line editor and the two of the cable: a stack is not code nor a DMA buffer, so it is
  what the big heap has to spare (docs/75). **But only where the chip allows it** (0.200.37): on the ESP32
  `CONFIG_SPIRAM_ALLOW_STACK_EXTERNAL_MEMORY` is `n` by default —its own Kconfig says that *"tasks cannot be safely run with their
  stack residing in external memory"*— and `xTaskCreateStaticPinnedToCore` calls `abort()` if the stack is not internal, so asking for
  PSRAM there was the Paper that did not boot; on the S3 it is `y` and the stack goes there as always (`esp32/stack.h`, `the_stack_can_be_in_the_extra`).
- **`kernel/orders`**, the queue: **four lines** of one hundred and twenty-eight bytes with **mutex** (`pal::make_lock`) and **whoever asks for it**. The
  latter is not a detail: on the cable the session starts **closed** (0.190.184, so the chip can nap), and the line of a person who is closed
  **opens the session and is not executed**; a system order —the home page of a boot— has to run anyway. Without the distinction, the
  first `home` of every boot was eaten by the `login` and the system page never came out on the board (0.190.251, docs/30). Since 0.190.245 what goes in
  are not "starts" but **whole orders**: the shell only reads and does the echo, and what a person has written is a line in this queue. What
  does not fit **is refused saying so**: a silently lost order would be a key that has done nothing, and whoever sees it refused can press
  Enter again. The turn empties them at the beginning of every round (`shell::carry_out_the_orders` → `take_a_line`), **before the app**, so an
  order is carried out on the same turn in which it arrives (docs/30).
- **`kill`**, the new order: it closes the app that is on the screen. It is a normal order because all orders are carried out on the turn; until today, from the
  prompt there was no path to close one in the background.

**And the turn has the latch in hand** (`kernel/the_turn`, made at boot with the one of the queue): it takes it for the whole round and lets it go
**just for the length of the event wait** —when there is nothing to do—. The shell task executes no order, so the only thing that
still touches the turn is **the echo of the byte path** (`feed` writes the key and, if an app is in front, gives it to its interpreter), and that is why
the latch stays here. The result is what the owner asked for: the prompt and the echo stay alive while the panel draws, and what is really
done is always done on the system thread (docs/30).

**What has not changed, and it is said**: on the PC (`pal_host`) there are no tasks —`pal::tasks_are_here` answers no, the latch is null and `start_a_task`
says no— and the turn serves the console itself with `shell::serve_once(0)`, which is what the suite and the emulator expect (docs/85). There the
line is left in the queue and the turn empties it inside the **same** turn, so nothing changes for now.

**And what this closes**: 0.190.244 left `splash`, `panel` and `wipe` running on the shell task with the latch in hand. Since
0.190.245 **there is no order that is executed outside the system thread**, so what they draw is also drawn by the turn (docs/30).


### A single pen on the wire, and the IDF's lines at home (0.190.247)

The owner, with the log in hand: *"The epdiy repaints are seen on the serial channel!! hadn't we agreed that everything went to the kernel's circular log?"*.
Two things, and neither of them was ours:

- **The lines `I (761007) epdiy: …` are the library's**, not this code's: they write with `ESP_LOGx`, and the IDF's `vprintf` puts them
  **straight to the console descriptor**, without passing through the circular log or through the rule of what comes out on the cable. **The hook**
  (`esp_log_set_vprintf` in `pal::init`) takes them to `hal::say_a_line`, which is the same well as ours: the log, the mirror and the queue.
  An IDF line already comes made and no prefix is put on it; what changes is where it goes.
- **And four tasks writing on the same paper**: the shell, the log, the line editor and `pal_tx`. What there was was a latch **per span**
  of queue. Now there is **the wire's pen** ([`LunokSerial`](/home/sharek/code/lunokOS/lib/pal_esp32/src/pal_esp32.cpp)): a recursive mutex
  made with the object, taken for the **whole** write and let go at the exit, so two lines from different tasks do not mix.
  **And it does not wait with the pen in hand when the queue is full** —whoever empties it is `pal_tx`, and a held latch would be a dead latch—: it lets go,
  waits a millisecond and tries again. What stays outside the latch is what the line editor writes through the VFS on its own account
  (`linenoise`), which could only be caught by putting a driver of its own there (docs/30, docs/50).

### The `login` drawing that arrived broken (1.0.0)

The owner: *"on the m5-atom strange things happen with the serial"*, and what was seen was the login drawing with the code
of a colour printed in the middle (`4m`), the drawing shifted far to the right and one character broken (`��`). It was not the
terminal nor the baud: it was **the escape codes that did not arrive**.

The drawing is **1 991 bytes with ANSI codes = 173 ms at 115 200 bauds**, and it reaches the wire in some thirty
small writes. **But what was breaking was not the time: it was two writers.** `linenoise` draws the prompt
and the echo with `fwrite(stdout)` —it is component code and it cannot be told to write anywhere else— and fd 1 went to the
IDF's `_write`, which is **another way into the same UART** as this PAL's queue: two tasks, no order between
them and no way to wait for them. Hence the prompt out of time, the prompt in the middle of an order and the split codes.
**The solution is only one: the output descriptor is ours.** fd 1 and 2 are registered with their own VFS
(`wire_write_from_the_descriptor`) which writes to the **same queue** and with the **same pen**, and `stdout` goes without a
buffer (`_IONBF`): the order and the prompt are now in the same queue, one after the other, and they cannot cross. On the board
of the USB-Serial-JTAG this is not done —there the wire belongs to the IDF driver, with its latch and its interrupts, and the
descriptor already has its path—.

**About flow control**, which is what seems to be missing there: the ESP32 UART has hardware (RTS/CTS) and software (XON/XOFF) flow control,
but on the M5 ATOM the CP2104 bridge **does not have those lines wired to the ESP32** (the bridge's DTR and RTS
go to the reset and boot circuit) and `XON/XOFF` is not reliable with a log that can carry any byte.
**And it is not needed**: with `tx_buffer_size = 0` the driver blocks when the FIFO is full, so the chip loses nothing; what was
losing were the three doors below, and all three are closed:

- **The wire's queue has a ceiling** ([`LunokSerial::write`](/home/sharek/code/lunokOS/lib/pal_esp32/src/pal_esp32.cpp)):
  when the 2 KB queue is full, whoever writes waited at most **200 ms** and then **abandoned the rest in
  silence**. Now it waits until it fits (the cable is the only limit) and, if some day it abandons, **it counts it**:
  `mem` has a `wire left behind` row that only comes out when it is not zero. If this row is not there, what is missing from the
  port is the terminal's and not the system's.
- **`flush` also had a 100 ms ceiling**, and the drawing asks for 173: the line editor drew the prompt
  over a drawing that was still coming out. Now it looks at **the queue and the span that has already left the queue but is still going to the
  cable** (`wire_in_flight_`) —an empty queue is not a quiet wire— and the ceiling is one second, five times the
  worst case of a full queue.
- **`uart_write_bytes` was called once and what did not fit was lost**, because the bytes had already left
  the queue. Now it has the same loop as the USB-Serial-JTAG path.

Two notes on why it looked like that: `\x1b[58D` is the six-byte order that moves the cursor back from the right margin,
and when it falls the whole drawing is shifted; and `\x1b[0;34m` cut leaves `4m` printed as if it were part of the drawing.
What is **hardware and not code**: the ATOM Lite is an ESP32-PICO-D4 **without PSRAM** and **without a screen**,
so everything the system says goes over the cable and the queue reaches the `login` already loaded with the log of
the boot — that is why it was seen here and not on a board with a screen (docs/30, docs/75).

**And the home page is no longer started by the boot**: `kernel::boot` asks for `shell::ask_for_the_home_app()`, which writes `home` —the order
that starts the app of `cfg home` **without a card**, 0.190.249— to the orders queue, and the turn executes it on the first turn. So the system page arrives **after**
the `boot`, with the cable alive, and
**behind the prompt** (`&`): a person can ask for things while the loader is on the screen (docs/30, docs/40).

## PAL interfaces

```cpp
enum EventType : uint16_t {  // fixed-size POD, no pointer inside
  kEventNone, kEventConsoleRx, kEventConsoleOwner, kEventTimer, kEventAlarmDue,
  kEventPromiseDone, kEventAppExit, kEventPower, kEventSystem, kEventTypeCount
};
struct Event { uint16_t type; uint16_t a; int32_t b; };

class IQueue {
 public:
  virtual bool push(const Event& ev, uint32_t timeout_ms) = 0;  // 0 = try once
  virtual bool pop(Event& out, int32_t timeout_ms) = 0;         // <0 = forever
  virtual uint16_t size() const = 0;
  virtual uint16_t capacity() const = 0;
};

class IConsole {
 public:
  virtual size_t write(const void* data, size_t len) = 0;
  virtual size_t read(void* data, size_t len) = 0;   // what there is now; does not block
  virtual bool wait_quiet(uint32_t quiet_ms, uint32_t cap_ms);  // the line has gone quiet; `cap_ms` is the ceiling
  virtual bool virtual_terminal() const;  // if what is at the other end is a session that can be hung

  // **The real terminal** (0.190.222): who edits the line, and whether it is there.
  virtual bool has_a_line_editor() const { return false; }   // if somebody other than the kernel reads the keys
  virtual bool speaks_ansi() const { return false; }         // if the other end understands the codes (cursor, colour, erase)
  virtual void set_the_prompt(const char* text) {}           // the prompt is drawn by whoever edits the line
  virtual int start_the_terminal(const char* const* names, uint8_t count) { return 0; }  // <0: there is none
  virtual int take_a_line(char* out, size_t cap) { return -1; }  // 1: line, 0: none, <0: patience
  virtual bool wait_for_a_line(char* out, size_t cap, int32_t timeout_ms) { return false; }  // the same, waiting for it (0.190.244)
};

class ISystem {
 public:
  virtual IQueue* queue() = 0;
  virtual IConsole* console() = 0;
  virtual int64_t millis() const = 0;      // monotonic, never backwards
  virtual void reboot() = 0;
  virtual bool reboot_requested() const = 0;
  virtual uint32_t random() = 0;           // the chip's noise, stirred (see "The board's numbers")
  virtual HeapInfo heap() const = 0;       // free_bytes, min_free_bytes
};

bool init();  void shutdown();  ISystem& system();
void set_random_seed(uint32_t seed);      // zero is "seed me yourself"; on the board it does nothing

// **What crosses tasks** (0.190.244): the PAL is the only layer that knows how to make a latch and a task on both bands. On the board a recursive
// mutex and `xTaskCreate` with the stack in bytes; on the PC a null pointer —which costs nothing— and a task that answers no (docs/85).
using Lock = void*;
Lock make_lock();  void take_lock(Lock);  void give_lock(Lock);
bool tasks_are_here();
bool start_a_task(const char* name, uint32_t stack_bytes, uint8_t priority, void (*entry)(void*), void* argument);
```

The PAL console gives **bytes**, not lines. Whoever splits the lines, whoever watches the output sequence
and whoever does the echo is the kernel, because it has to do it the same on all boards. **And this is still the rule**: the four doors of
`IConsole` that are below (`has_a_line_editor`, `set_the_prompt`, `start_the_terminal`, `take_a_line`) **are all born with the answer
"no"**, and a board that says yes to them takes the editing of the line upon itself: then the kernel **does not read bytes** and does no echo, and what
arrives to it is a whole line through `take_a_line` —or through `wait_for_a_line` when whoever asks for it is the shell task and not the turn
(0.190.244)—, which it puts in the same `execute` as always. Today only the IDF cable says yes
(`pal_esp32/src/console_line.cpp`, docs/30); the emulator and the screen console touch nothing and stay with the byte path (docs/85).

**And `speaks_ansi` is a fifth question that is not the editor's** (0.190.223): it says whether what is at the other end understands the escape
codes, and it is what the kernel asks before writing one —the colour of the prompt and the `clear` that washes the screen—. The cable terminal
answers it with the probe; a pipe, a file and the monitor of a `pio` that is not a terminal say no. The two questions are separated
because a board can have the terminal without the editor (the USB driver that does not start) and then the prompt has to be written anyway, with
its colour (docs/30, docs/85).

## Capability table

| Capability | Lite | Matrix | Paper | Emulator | Notes |
|---|---|---|---|---|---|
| `console` | ✓ | ✓ | ✓ | ✓ | UART at 115200 / raw stdin-stdout |
| `display` | — | — | ✓ with the IT8951 answering | ✓ on the Paper model (`Model::glass`), and `--no-display` takes it out | The screen: an app draws there and the kernel paints nothing of its own. It is announced when `display()` is not null —the controller answered on boot—, and **on the emulator the model says it** (docs/50, docs/85) |
| `input` | ✓ | ✓ | ✓ | ✓ | One button on the ATOM, three keys on the Paper and, on the emulator, those of the model |
| `touch` | — | — | ✓ with the GT911 answering | ✓ on the Paper model (`Model::touch`), and `--no-touch` takes it out | The finger that crosses the screen. It is announced when the chip answers the probe (0x5D or 0x14): **on the emulator when the model has it** (the Paper; an ATOM has none at all), and the finger can be the **window's mouse** of `--gui`. What the emulator simulates —the sample rate, the cost of the bus and the frame it takes— is in `docs/85` |
| `led` | ✓ | ✓ | — | ✓ on the model that has it (not the Paper's) | The Paper has no light |
| `imu` | — | ✓ | — | ✓ on the Matrix model | The Lite has none and the call answers `E_UNSUPPORTED` |
| `littlefs` | ✓ | ✓ | ✓ | ✓ | Mandatory: without it there are no apps |
| `sd` | — | — | ✓ with a card | ✓ with `--sd`, if the model has a slot | SD card over SPI (FATFS), mounted at `/sd` at **10 MHz**. It is only announced if a real card has mounted: on the Paper when there is one in the slot, on the emulator when it is told `--sd <dir>` **and** the imitated model has one (the Paper; the ATOMs have none) |
| `nvs` | ✓ | ✓ | ✓ | ✓ | NVS partition / file directory |
| `rtc` | ✓ | ✓ | ✓ | ✓ | It gives the time while there is power. **On the Paper it is real**: the BM8563 with a coin cell is read on boot and written on every `set_epoch`, so `time.caps().source` says `"rtc"` and the time survives unplugging (docs/60). On the ATOM and the Matrix it is the **chip's RTC domain**, which loses it |
| `rtc_wake` | ✓ | ✓ | ✓ | ✓ | Waking by the RTC timer (and by the button, on the ATOM) |
| `net_wifi` | ✓ | ✓ | ✓ | ✓ | The real radio / the fake one (docs/85); the Paper's is the chip's and **it is proven on the board** (31/10) |
| `net_http` | ✓ | ✓ | ✓ | ✓ | `esp_http_client` with TLS / the fake page |
| `net_prov` | ✓ | ✓ | ✓ | ✓ | Espressif's component / the fake AP |
| `battery` | — | — | ✓ | ✓ if the model has a gauge, and **with no flag at all** | The Paper reads it from the divider of GPIO35 and the emulator, with a model that has one (**the Paper; the ATOMs have none**), from **this machine's battery passed through the same curve** —the percentage, not the voltage— or from `--battery-mv` if the command line gives one, which wins. It is only announced when the reading is a number that can be a cell; `charging` is **always false** because none of these boards has a pin to ask (docs/30, docs/85) |
| `sleep_light` | ✓ | ✓ | ✓ | fake | On the PC the clock jumps instead of waiting |
| `sleep_deep` | ✓ | ✓ | ✓ | fake | On the board, coming back means booting |

`caps` and `sys.caps()` say the same and come out of this table. Every ESP32 board **starts from `esp32_caps()`** (10 of 19: console, ANSI, NVS, clock, RTC wake, the two sleeps and the radio with provisioning and page) and adds only what is its own: the file system it mounts, and so **13 of 19** on the Lite, **14 of 19** on the Matrix (which adds `imu`), **15 of 19** on the Paper with the SHT30 answering, the screen and the GT911, and without battery or card —**16** with the battery read **or** the card, **17** with both, which is the maximum of this board— and **what the model says** on the emulator: **13 of 19** on the ATOM's (**12** if the terminal is not ANSI), **14** on the Matrix's and **17** on the Paper's (which already has the `emulator/sd` card, the screen, the GT911 and **the battery that lends itself**; **16** if the terminal is not ANSI), which drops to **15** with `--no-touch --no-display`. And the nineteen exist in some model, counting the emulator.

### The two ATOMs do not scale the clock (0.190.227)

The owner: *"look for the LightSleep system that naps between turns on the atom lite and matrix boards. Disable Dynamic Frequency Scaling
for the M5 Atom Lite and the M5 Atom Matrix. Only for these two models. Let them always run at 240Mhz"*.

**They are two things inside a single call and only one of them is touched**: `Esp32Power::set_cpu_range` tells `esp_pm` the floor and the ceiling of the frequency
(**the DFS**) and whether the chip can sleep when the scheduler runs out of work (**the light sleep**, `light_sleep_enable`). With the floor and the ceiling
at the same number, the light sleep stays the same and what disappears is the trip between 80 and 240.

- **The board is the one that says it**: `board::scales_the_clock()` in `board/identity.h` —**false** on the Lite and the Matrix, **true** on the rest— and
  `IPower::scales_the_clock()` (answering yes by default) which `Esp32Power` reads from there. It is the same rule as always: nobody writes a
  board `#ifdef`.
- **The kernel asks once at boot** (`kernel::power::boot`): if the answer is no, it **does not read either the saved speed or the saved policy**,
  it puts the rest state at 240 and turns the policy off; and the log says so (`this board does not scale its clock: the cpu is always at 240 MHz, and the
  light sleep is untouched`). **What is saved is not erased** —an NVS card can end up in a board that does scale—.
- **The three doors that changed the clock say so and do nothing**: `power auto on`/the Settings switch (it touches nothing and says so),
  `power cpu <mhz>` (it refuses anything that is not 240 and says why) and the step mask (it is not applied).
- **And the emulator knows it from the model** (`emu::Model::dfs`), so an emulated ATOM always runs at 240 and an emulated Paper scales as always: that is
  what the case `test_a_board_without_dfs_runs_at_the_top_and_the_paper_still_scales` guards (docs/85).

## Sheet: M5 ATOM and ATOM Matrix

| | |
|---|---|
| Name (`sys.board`) | `m5stack-atom` / `m5stack-atom-matrix` |
| Chip | ESP32-PICO-D4, 240 MHz, boots at 160 |
| Flash | 4 MB |
| RAM | 320 KB, **no PSRAM** |
| Screen | The model's: the Paper and the T5S3 have one (960 × 540, four bits and the GT911 on top) and the ATOMs and the T-Koala do not |
| Input | One button on **GPIO39** (input only, the resistor is on the board) with 10 ms of bounce |
| Light | Lite: one **WS2812** on **GPIO27**. Matrix: **25 WS2812C of 2020** on the same pin, ceiling 20 |
| Sensor | Matrix: **MPU6886** on the internal I2C (G25/G21, 0x68). Lite: none |
| Expansion | One Grove I2C port (G26/G32) |
| Clock | Only the SoC's; the sleep RTC is the internal RC |
| Console | USB-serial bridge, `/dev/ttyUSB*` |
| Sleep | **None** (0.200.75): neither light, nor deep, nor nap. `board::sleeps()` is false and there is no `kCapSleepLight` nor `kCapSleepDeep` |

Consequences that this board imposes:

- It is the **worst case of memory**: everything measured here is the floor of the system (docs/75).
- It is the **case with no screen**: all the paths of "absent capability" are proven here first.
- **And the case with no sleep** (0.200.75, the owner: *"the m5-atom models (all of them) have no sleep, neither light nor deep, enabled, the shell calls are
  mokups and the lua calls return false. The system and the cfg settings have to agree with the lack of sleep of the esp32"*): the chip would
  know how, but this board does not use it and **the whole chain says so** —the capabilities do not carry the two depths, `sleep` from the prompt
  answers `this board has no light sleep: it does not sleep at all`, `power` says `sleep: none` and `wake from: none`, `power.caps()` of Lua
  returns false on both, the idle policy does not come down to it and **the Battery tab of Settings shows none of the four sleep rows**
  (docs/30, docs/60). The latch of the IDF's automatic sleep does not open either (`light_sleep_enable` is false), so the chip does not
  sleep between turns even with tickless on.
- **The Grove is free I2C**: if the path of a real RTC chip has to be tested, a module can be put there without
  changing boards.

## Sheet: ESP32 DevKit (the board of the minimum)

| | |
|---|---|
| Name (`sys.board`) | `esp32dev` |
| Environment | `esp32`, with the `esp32dev` board that the platform already carries |
| Chip | Standard ESP32 (WROOM-32), 240 MHz, boots at 160 |
| Flash | 4 MB |
| RAM | 320 KB, **no PSRAM** |
| Screen | No |
| Input | **No key**: the family reads **GPIO39**, and on a DevKit there is nothing connected |
| Light | **None**: the family paints on **GPIO27**, and there is no chip to listen to it |
| Sensor | None |
| Clock | Only the SoC's |
| Console | The one of the USB-serial bridge |

**What it is there for: to prove the minimum.** It is the `esp32dev` of always, the most common board there
is, and it is the floor of memory and of capabilities: if a change does not fit here, it does not fit anywhere. **It is not
the sheet of any sold device**: it has only been compiled, it has never been flashed, and that is said.

What the system does there: the same as on the ATOM minus what this board does not have —the light, the key, the
inertial sensor and the screen—. It shares `hal_esp32` (which is the family's HAL) and `pal_esp32`, and what
is its own is only the identity, in `lib/board_esp32/`. The input and output path of an app is the
console, and the output of the light has no chip to receive it: `led.play` writes to a pin that goes nowhere.

It is measured with `pio run -e esp32-devkit-idf` every time the memory is touched: **107 008 B of static RAM of
327 680 (32.7 %) and 2 081 225 B of flash of 3 145 728 (66.2 %)** (2/11). It has no row in the capability
table because it would be the ATOM's with dashes on top, and it would say the same thing twice.

## Sheet: LilyGO T5 E-Paper S3 Pro (0.190.29, the first chip that is not an ESP32)

| | |
|---|---|
| Name (`sys.board`) | `lilygo-t5s3-epaper-pro` (the manufacturer's board is `H752-01`) |
| Environment | `lilygo-t5s3`, with the project's definition in `boards/lilygo-t5s3-epaper-pro.json` |
| Chip | **ESP32-S3-WROOM-1**, 240 MHz, boots at 160 |
| Flash | 16 MB, the `partitions_16mb.csv` table (4 MB of app and 11.9 MB of disk) |
| RAM | 320 KB, and **8 MB of OPI PSRAM**, all mappable |
| Screen | **ED047TC1, 4.7", 960 × 540, sixteen levels, in parallel and with no controller** — the driver is not there yet |
| Input | The module's BOOT key (GPIO0). The board's `S3` button is on the PCA9535 expander and will arrive with it |
| Light | **The panel's white backlight LED, on GPIO11, with PWM** (0.190.99): it is not a strip —a single dot, no colour— and the HAL declares it `KBacklight`, so it is governed by the level a person chooses and not by an app's colour. The sheet said "none" because the driver is later (docs/30, docs/50) |
| Sensor | None (it has **LoRa SX1262**, which since 0.192.49 listens, and GPS, with no driver) |
| Clock | **PCF85063** (0x51) with a coin cell, and the SoC's. The manufacturer's sheet says PCF85063 and its `rtc_pcf8563` example says PCF8563: it is the same register map, and the board's adds the four-digit year |
| Battery | **BQ27220** (0x55) as a gauge and **BQ25896** (0x6B) for charging, over I2C. The cell the counter has written in its *data memory* is **3000 mAh**, the one the board came with from the factory (see the charger section) |
| Console | The chip's UART0, **GPIO43/GPIO44**, which also go to the GPS |

**Why it is a sheet and not a line in the Paper's**: because **the chip is not the same**. Until
0.190.29 all the boards of this project were ESP32-D0WDQ6 and `hal_esp32` was, in fact, the HAL of the
chip *and* of the family at once. The ESP32-S3 has its own PSRAM headers (`esp32/spiram.h` and not
`esp_spiram.h`), its own SPI layout (`SPI2_HOST` and `SPI3_HOST` are both devices, and
there is no `HSPI` of the D0WDQ6) and its own set of wake-up sources. So this board is
**the proof that `lib/hal_esp32` belongs to the family and not to the chip**: what is written there is what the two
chips share, and what is not lives in `lib/hal_t5s3/`.

**What it does today** (0.192.63): the prompt, the alarms, the card, the NVS, the radio, the time of the PCF8563,
the GT911 touch, the battery gauge, **the screen**, **the LoRa, which only listens** and **the GNSS receiver**.

**The LoRa of this board** (`lib/hal_t5s3/src/lora_sx1262.cpp`, 0.192.49): an SX1262 with the manufacturer's pins
(`docs/pinmap.md`: CS 46, DIO1 10, RST 1, BUSY 47) and the `LORA_EN` rail of the expander, on the
**same SPI2 bus as the card** (SCK 14, MOSI 13, MISO 21), so the driver **adds a
device** to a bus that may already be up instead of initialising it. What it knows how to do is put itself to
listen —`SetRx`, the level of the channel with `GetRssiInst` and the packet with `GetRxBufferStatus`,
`ReadBuffer` and `GetPacketStatus`— and **it has no `SetTx`**: this radio does not speak, and the page that uses it
(`apps/lora`) is a monitor of the air and not a communications device (docs/30). **The GPS on the
same rail has had its own since 0.192.63** (see the GNSS paragraph, further down).

**The GNSS receiver of this board** (`lib/hal_t5s3/src/gps_m10q.cpp`, 0.192.63): the manufacturer's legs
(`docs/pinmap.md` §GPS) are **GPIO43 for the chip's TX towards the module's RX and GPIO44 the other way**, the `LORA_EN` rail of the
expander —**the same one as the LoRa**, so turning it on turns both on and turning it off would silence the radio, and that is why the
receiver's driver never turns it off— and **no interrupt line**: the module does not notify, and what arrives is read on every
turn of the loop (`gps::poll`). **This board can use legs 43 and 44, which are those of UART0, because its
console is the native USB** (`CONFIG_ESP_CONSOLE_USB_SERIAL_JTAG=y` and `CONFIG_ESP_CONSOLE_UART_NUM=-1`): the driver opens
**UART1** and takes it there with the chip's matrix, so it touches nothing of what the system already has. **And the board can carry
two modules with the same foot** —u-blox's `MIA-M10Q` at **38 400 bauds** and Quectel's `L76K` at **9 600**—, so
the driver tries **the Quectel one first** —it is the one the manufacturer's example opens—, waits one thousand two hundred milliseconds for a
**whole sentence with a good checksum** and, if it hears none, switches to the u-blox one: a board assembled with the other module is not left
mute. The five sentences it reads are the ones an M10Q gives from the factory (NMEA
0183: **RMC, GGA, GSA, GSV and VTG**), and whoever understands them is **`hal::nmea`** (`lib/hal/src/nmea.cpp`, 0.192.90), which does not know what
a UART is and is tested on the PC with real sentences (`test_nmea`). The **XOR checksum is checked** —a sentence that does not add up is not
read, because a character lost in a long cable gives a number that looks like a latitude— and **no configuration frame is
sent**: a UBX written blind is the kind of thing that leaves a receiver in a state nobody knows how to undo (docs/30,
docs/95). What the manufacturer does in its example is talk to it (`$PCAS03`/`$PCAS04`/`$PCAS11` on the L76K and recovery UBX on
the M10Q): communication goes both ways, and a factory receiver **does not need it** because it already vomits its
own cycle every second.

**Who listens and who ties the cable again** (0.192.90). The kernel reads the receiver **on every turn** (`gps::poll`), which is
the only way on a board without the module's interrupt; what was missing was what happens when there is nothing to listen to. Three
things tie the cable now:

1. **The probe wants a whole sentence and not a byte**: at a wrong rate the UART also gives bytes —what it gives is
   garbage from a broken frame—, so the driver opens the Quectel's rate (9 600, the one the manufacturer opens) and, if
   in 1.2 seconds `hal::nmea` has not understood **any sentence with a good checksum**, it tries the u-blox one (38 400). Before, it was believed that the
   module spoke from the first byte and it could get stuck on the wrong rate forever.
2. **A watchdog on the turn**: if the module is wanted and eight seconds have passed with no sentence arriving, the UART is closed and it is probed
   again; if the module is not there, it is retried with a wait that doubles (half a minute, one, two… up to eight) so that a board without a
   receiver does not pay a probe of two and a half seconds every half minute. **Turning it off is a person's job** (`gps.off` and the switch):
   the watchdog does not turn it back on.
3. **And what the page has to say**: `gps.caps().last_error` is what the driver knows —"it does not answer at either 9 600 or 38 400"—, and
   the sky page shows it when no sentence has arrived.

**And the sky page says WHICH of the four things is happening** (`gps` 0.1.10, the owner: *"I never get the position"*): not having a
position has four reasons and each one is mended in a different way, so the first line of the box says which one it is —
**the switch closed** (`the receiver is off`, and the button below is the one that opens it), **the module silent** (`the module has not said
anything`, with the driver's reason and "check the wire and the bauds"), **no satellite in view** (`no satellite in view`: the antenna,
the sky or the rail) or **the sky seen and the circle still open** (`no position yet`, with the satellites and the sentences counted)—. Before
it said `no position yet` in all four cases and whoever had the receiver off read the zero satellites as an antenna problem. And the
two words of the head (the subtitle and the foot) are painted with `gld16` **when they change**: a sentence that shortens left the tail of the
old one on the screen (`the sky: 6 of 10 sats, dop 0.9/1.2/1.5in view`), because this panel does not erase by itself (docs/30, docs/90).

**What is read and what is not**, which is what 0.192.90 has fixed after reviewing the manufacturer's example: a
**two-dimensional** position (GSA type 2 or 3) is a position —before it was discarded and the page said "no position yet" with the
position in hand, and since the GSA arrives after the RMC within the same cycle, what was seen depended on the moment of the
reading—; the marks of "this satellite counts" are the GSA's and **survive the GSV** that sweeps the sky (before they were erased
and the map never showed which ones count); `satellites_seen` is what the GSV says and it **goes down** when the sky shrinks (before it was a
maximum that never went down); and the century of a two-digit date follows everybody's convention —from eighty up it is the
last century— so that a date of 1994 is not read as 2094.

The panel driver is
`lib/hal_t5s3/src/epd47.cpp` and the expander's is `lib/hal_t5s3/src/expander.cpp`, and what is inside
are three things the Paper never had to do:

1. **The parallel bus**: eight data lines and a clock with the chip's i80 peripheral, at twenty
   megahertz. **And two traps that cost one flash each**: the bus **cannot be created without a
   `dc_gpio_num`** even though the panel has no command line —it is GPIO46, the LoRa's *chip select*, which the driver keeps high always, which is its
   rest state—, and with `lcd_cmd_bits` at eight the driver
   sends **one command byte before every transfer** that would fall on the shift register and would make
   the row slide four pixels. Zero bits mean zero command cycles.
2. **The power**, which belongs to the **TPS65185** (0x68) but is opened by the **PCA9535** (0x20): `EP_MODE` **high**,
   `EP_OE` high, and then `WAKEUP`, `PWRUP` and `VCOM_CTRL`; the expander's `POWER_GOOD`; the enable
   register at `0x3F`; **VCOM at 1560 mV** —the value this board comes out of the factory with, not the
   1600 of epdiy's code—; and the *power good* register at `0xFA`, which is the only thing that says that the
   panel can be painted. **And the third trap, which is the one that cost the first light** (0.190.34): the
   PCA9535 configuration register says which pin is an **input** with a `1`, and the first version of the
   HAL passed it the **negation** of the input mask. The five power pins
   (`IO1_0..IO1_5`) stayed as **inputs** and the `PWR_GOOD` (`IO1_6`) as an **output**: the TPS65185
   never woke up, it did not answer at `0x68` (`write to 68 failed`) and the good pin read zero for
   ever, with no error saying so. Three things remain: the mask is written as it is
   (`0xC400`), **it is read back** and compared —a chip that answers and does not keep the configuration
   is an error invisible from outside—, and the doors are also closed when the power fails halfway.
   **And the fourth trap** (0.190.35): the `EP_MODE`/`GMOD` has to be **high** while painting. epdiy's `epd_board_v7`
   leaves it low because it is another board; the firmware this board carries from the factory —FastEPD,
   `EPDiyV7EinkPower`, `bbepPCA9535DigitalWrite(9, 1); // GMOD on`— sets it high, and with the GMOD low the
   panel does not take the two-bit codes of each pass: the font rises, the good register says `fa`, the
   rows come out on the bus (2.7 s of work) and **the ink does not move at all**.
   **And two more from the same hole, which are the ones that cost the second and the third flash** (0.190.36): the
   `EP_STH` (GPIO41) **is not a quiet pin** —it is the "horizontal start" and goes to the peripheral as
   `cs_gpio_num`, pulsed on every row, just as `bbepWriteRow` does—, and the **`CKV` has to go up before every
   transfer**, because it is what advances the gate one line. With the `STH` quiet and the `CKV` low, the bus
   works 2.7 s per painting and there is not a single pixel that receives the code that belongs to it.
3. **The waveform**, which is the only part that is not code of this project: `t5s3/epd47_waveform.h`,
   the `u8GrayMatrix` of **FastEPD** (Apache-2.0, BitBank Software), which is the same table that the
   board's factory firmware carries because its example is `epdiy`'s `epd_board_v7`.

**And the price of having no controller, put plainly**: an update is **the whole waveform, thirty-
eight passes** —one per phase, with the `ROW_START` at the beginning of each pass and the `LE` on every row—, so
refreshing a whole page costs **2.5 seconds** and not milliseconds (measured on the board: 125 µs
per row, of which 96 are the cable at twenty megahertz and the rest the peripheral). **What can be
trimmed, and is already done** (0.190.37): since the kernel marks the rectangle that has changed, a painting
scans **only up to the last marked row** —the rows above the rectangle come out with the code that
does nothing, because the gate has to be traversed from the first line, and the ones below do not come out at all— and a
painting with nothing marked is not spent. So a narrow strip near an edge costs a fraction of what
a page costs.

**And the three levers of speed** (0.190.38), which can all three be tested together and each one
alone:

1. **The short waveform**: `du`, `du4` and `a2` are two-ink and do not need the panel's thirty-eight
   phases. `kFastPhases` has six —two towards the opposite rail and four towards the destination one,
   which is what keeps the ghost in check—, and **it belongs to this project and not to the panel**, said in
   `epd47_waveform.h`; the kernel's `gc16`, which does use the panel's table, is what washes what the
   short ones leave. The UI is all `du` (the kernel only raises it to `gc16` when the region is seven
   eighths of the screen), so this is the lever that is noticed.
2. **The bus clock, hot**: `set_bus_mhz` reopens the peripheral with the new clock and leaves
   the frame, the panel and the font where they are. The `panel bus <mhz>` order of the prompt was already waiting for it, so
   20, 26, 32 and 40 MHz are tested in a single session with no flash.
3. **The measurement**: every painting says rows, phases, milliseconds of cable, milliseconds of the rest and the
   megahertz, and with that one knows which of the three has won.

**And the window, which is what stops a digit from repainting a whole column** (0.190.40): the rectangle that the
kernel marks is translated into **whole** screen coordinates —the four corners, because the 270° rotation inverts
one axis— and a painting only gives code to the **columns inside** that rectangle; the rest of the row comes out with the
code that does nothing, and the rows outside do not come out. Without this a `du`, which is two-ink, pushed all
nine hundred and sixty columns of the band of rows towards black or white and took away the greys of what was at the edge
—which is exactly what was seen: few tones and a whole column repainted to change one digit—. The price of what remains
is the usual one in ink: inside the window, a `du` leaves two inks and the kernel's `gc16` is what puts sixteen
back.

**And the difference engine** (0.190.41), which is what makes a partial update really partial: the
screen keeps **the frame that is already there** —259 200 B more of PSRAM, and seven mega were to spare— and a painting only gives code
to the pixels that have changed, which is FastEPD's `pPrevious`. `gc16` and `init` do not join it (they go over the whole
rectangle on purpose, and they are the ones that take the ghost out) and neither does the first painting of a boot (the screen may hold
the image from before). **And the window shrinks to what has really moved**: the kernel's rectangle is what it has
*drawn*, and a page redrawn whole is 540 rows for two digits; comparing the two frames row by row gives
the box of what is not equal, so the panel walks only up to the last row that has changed and a painting where nothing has
changed is not spent at all.

**And the fourth lever, which is the one that has been worth the most** (0.190.39): the same whole page costs **2.67 s with the
processor at 80 MHz and 1.2 s at 240**, because here the chip waits for nothing —it converts the frame into the panel's
codes row by row and feeds the i80 on every row— and the cable is only twelve microseconds of a row
of seventy-eight. That "when sending data to the eink, 80 MHz" was true on a board **with** a controller, which
paints from its own memory. **It is the board that decides and not the driver**: two boards can carry
the same panel and the same driver and not cost the same, so the question is `IPlatform::a_paint_is_work()`
—false by default, true here— and the rest of the boards do not change their behaviour.

This board still animates nothing: what there is is a short update, not a video.

**The real trap of this board, and it is like the Paper's but the other way round**: it has no power
latch —the cell's current reaches the chip and that is it— and the only way to **turn it off** is the bit
`BATFET_DIS` of the **charger** (BQ25896, register 9, bit 0x20), which opens the transistor between the cell
and the board. It is what `LilyGoT5_Shutdown` does in the manufacturer's repository, and that is why `can_power_off()`
is true on this board and `poweroff` is a real shutdown. **With the cable in it does nothing**, so
a plugged-in board that says it has turned off is a board that has not turned off.

**And "there is a cable" is asked of the field that is a state and not of the one that is a measurement** (1.0.3, the owner: *"The USB
disconnection is not reflected in the T5S3 Pro's bar, which always shows the USB icon in the top system bar"*): the port mark of the
bar came from bit 7 of **REG11**, which is the chip's `VBUS_GD` —correct according to the data sheet and the Linux driver— but which
lives inside the **VBUS conversion register**, and those registers **keep the last reading** when the input disappears
(the same file already said it of the charging current: *"the register keeps the last value"*). So the icon came on with the
first cable —and the board always boots with the cable in, which is how the firmware is flashed onto it— and it never went off again. The question
is now `VBUS_STAT` of **REG0B** (bits 7:5): `001` a USB host, `010` an adapter, `000` no input and `011` OTG —the chip
feeding the port and not receiving from it—, and any other value (the `0xFF` of a bus that has nobody at the other end) **is not a cable**.
It is the same field that `charger()` already translates, and the bolt of the figure only comes on if there is input **and** the `CHRG_STAT` says it
is charging (docs/50, docs/95).

**And since 0.190.272 it asks before** (the owner: *"this version doesn't seem to do it right"*): `can_power_off()`
is false with a cable in and the sequence of the way down stops **before the first ink**, with a line
that says why. Without this the bit was written, nothing happened —the cable keeps the board on— and the kernel
called `kernel::shutdown()`: the board stayed **alive, mute and with the last image**, and the only way out was
the QON or pulling the cable. It is the rule the manufacturer has written in its `shutdown` example and on
its factory screen: *"The shutdown function can only be used when the battery is connected alone,
and cannot be shut down when connected to USB."*

**And the charger is set as the manufacturer sets it, once at boot** (0.192.13, the owner: *"The battery never charges to 100%,
why?"*). Until now we only **read** it: the chip charged with the values it carries from the factory, and its factory firmware
(`examples/factory/main/main.cpp`, `bq25896_init`) configures it before letting it work. What `hold_the_power()` does —the
hook the kernel calls before anything else— is this same list, with the register arithmetic of its driver
(`PowersBQ25896.tpp`) and **with one of its defects corrected**: its `setSysPowerDownVoltage` shifts the whole register one bit to
the left and ends up turning the OTG on; here the system rail field is touched in its place.

| register | value | why |
|---|---|---|
| `REG00` | `EN_ILIM` off, input **3250 mA** | the default value is **500 mA** (the manufacturer's comment) and the `ILIM` pin ruled the charging current |
| `REG02` bit 6 | continuous ADC on | *"To obtain voltage data, the ADC must be enabled first"*: without this `VSYS`, `VBUS` and `IBAT` are not updated |
| `REG03` | system rail **3300 mV** and `CHG_CONFIG` on | the rail must not drop below what the board needs, and charging has to be on |
| `REG04` | fast charge **1024 mA** | 64 mA per step; the chip's ceiling is 3008 |
| `REG05` | pre-charge **64 mA** | the first step, which is the one the manufacturer sets |
| `REG06` | target voltage **4208 mV** | 16 mV per step from 3840; it is the voltage of this cell |
| `REG07` bits 5:4 | watchdog **off** | its `init()` turns it off: with the watchdog armed and nobody to pet it, the chip resets itself halfway through charging |

**And it is what makes the cell reach 100 %**: the number of the bar is the `StateOfCharge()` of the BQ27220, and it only declares
the cell full (`FC` of its `BatteryStatus`) when it sees the **current drop** of the end of the constant-voltage phase. With the
input limit at 500 mA and the `ILIM` ruling, that tail dragged and the percentage stayed at 97 with the cell already at
4170 mV.

**And the first thing the boot does is undo what the sleep held** (0.192.15, the manufacturer's `idf_setup()`: *"gpio_hold_dis(TOUCH_RST);
gpio_hold_dis(LORA_RST); gpio_deep_sleep_hold_dis();"*). The way down holds the **GT911 reset at zero** so the controller does not eat
current while the board sleeps, and a digital hold **survives the chip's reset** (it lives in the RTC RAM): with "wake on touch" off, every
return from a sleep found the controller **in reset** and our driver does not know how to start it —it only pulses the interrupt line—,
so the finger was dead until the next power cycle. `T5Platform::hold_the_power()` undoes the two holds, does the
pulse of the touch reset (10 ms at zero and the chip starts) and leaves the LoRa at reset; its CS high and its reset low are already on the
SD's quiet pins (`kSdQuietPins`), and the PCA9535 keeps coming in with its pull-up resistor.

**And a return from a sleep that still found the screen without a finger** (1.1.23, the owner: *"On coming back from deep sleep on the T5S3 Pro board the
touch panel doesn't seem to react"*). With "Wake on touch" off —this board's default— the way down does three things to the
controller: it sends it the sleep over I2C (`0x8040 = 0x05`), holds its reset at zero and leaves its line as an **output at zero**.
A chip **in reset is not a sleeping chip**: it does not answer I2C and no pulse on the line takes it out of there, and what takes it out is the pulse of its
reset. The return had four weak points, and all four are fixed:

- **the order of the latch is the manufacturer's**, `gpio_hold_dis` of each pin and **then** `gpio_deep_sleep_hold_dis()` —its `idf_setup()`—;
  they were done the other way round, and the global latch is what freezes the hold of all the pads;
- **the driver knows how to start its chip** (1.1.23): `esp32_gt911` receives the reset pin (GPIO9 here, none on the Paper, where the reset is not
  a GPIO) and, when the chip does not answer, does **the manufacturer's pulse** —ten milliseconds at zero, the chip starts and **fifty** before the
  first byte of the bus, which is what its `begin()` expects—. Before, the driver only knew how to pulse the interrupt line, and a
  controller held by somebody else stayed mute for the whole session;
- **three chances and not one** to find it after the wake pulse, twenty milliseconds between one and the next: the unit of this
  board sometimes takes longer than the ten milliseconds there were;
- **and a "no" is not forever**: the answer of the first probe was the session's, so a controller that was still coming out of the
  sleep when the boot asked it cost the screen until the next power cycle. Now it is asked again, with a second between
  attempts and five attempts at most, and what is repeated is the whole `probe` (a configuration of 186 bytes) and not only the "who is there",
  because a chip that answers before loading its block is a 0×0 screen (0.192.33).

What is read in the log of a return is, then, this: `the holds of the sleep are let go: the glass's reset (9) is 1 and its
line (3) is …` on the boot line, and —if the chip did not answer the first time— `the controller was out of reset and pulsed and it
answered at 0x5d`. A return where the finger is not there yet says `no answer at 0x5d or 0x14` and the profile of the screen, which is what says
whether what is missing is the chip, the bus or the current (docs/50, docs/60, docs/95).

**And the coulomb counter also carries its model, and this board carried a bad one** (0.192.14). The `StateOfCharge()` of the
BQ27220 does not come out of the voltage: it comes out of a CEDV model that lives in its *data memory*, and the board arrived with a model of **3000 mAh** in a
cell of **1500** — the log of 25/11 said `1136 of 3000 mAh of 3000` while the cell was at 4158 mV and the bar showed **38 %**. The
manufacturer writes that model in its factory firmware (`lib/BQ27220/bq27220_data_memory.c` and its `BQ27220::init()`), and our code
had never written anything there.

Now `T5Gauge::write_the_maker_profile()` puts **its profile there, figure by figure**: design and full **1500 mAh**, EMF 3743,
C0/R0/T0/R1 149/867/4030/316, TC 9, C1 0, the eleven `StartDOD`, the three `EDV`, the dead band of the current at 1, the rest current at 1 mA,
`GaugingConfig` `0x0D31` and the two `OperationConfig` `0x0C8C` and `0x4C`. With its sequence: chip number (`0x0220`, or nothing is touched),
**unseal** (`0x0414`/`0x3672`), **compare**, and only if it does not add up → **reset** → full access (`0xFFFF`) → `0x0090` (configuration
mode) → the twenty-eight parameters with their checksum at `0x60`/`0x61` → `0x0091` (exit by resetting) → **seal** (`0x0030`).
**If the profile is already there nothing is written**, and what has remained is checked by reading it back: `the gauge took the maker's profile…` or
`the gauge did not take the maker's profile: N setting(s) are still its own`.

**And the way down of this board has three more things than the chip's** (0.190.272), which are the ones its
`ui_sleep()` does by hand and which were not done here: the **screen's light at zero** before the pads lose their
state; the **panel rails down** (`Epd47::rest()`) —after painting the sleep image the TPS65185 stayed
on for the whole sleep, because the turn of the two seconds that takes them down no longer runs, and the
image stays the same because the ink is pigment—; and the **two resets held** with `gpio_hold_en` and
`gpio_deep_sleep_hold_en()` (touch on **GPIO9** and LoRa on **GPIO1**), because in a deep sleep the digital
domain goes off and a floating pad is not a decision. **The way down of an alarm does not go through there** (`keep_the_panel`,
0.190.19): there what the next wake has to find is exactly the image that is there.

**What this board shares with the Paper and has not been written twice**: the GT911 (the same
controller, other pins: `INT` 3 and `RST` 9) and the clock —the **PCF8563 is the chip the BM8563
clones**, so the driver of `lib/hal_esp32/bm8563.cpp` reads and writes it without one more line—.
**And the doors of the sleep** (0.190.29, and 0.190.102 as far as the key is concerned): the PCF85063 line (GPIO2) and the touch one (GPIO3),
armed with **`ext1` in the "any low" mode**, which is what this chip has and the ESP32 does not —its two modes are "all low",
which would ask for both at once, and "any high", which is the rest state of both lines—. So here a sleeping board
comes back **with a finger on the screen** or with the clock's alarm, and `power.caps().wake` says so: `timer, clock, glass`.

**And the key that returns from a deep sleep is the BOOT, which is what the manufacturer arms** (0.190.108, the owner: *"The physical button does not wake from
deepsleep. Review the manufacturer's examples"*). Its `ui_sleep()` ends with `esp_sleep_enable_ext0_wakeup(BOARD_BOOT_BTN, 0)` —**GPIO0, low
level**— and carries **commented out** the line that would have armed the expander's button (`// esp_sleep_enable_ext1_wakeup((1UL << KEY_BTN), ...)`),
because that line is `PCA_INT` on **GPIO38** and on the S3 only GPIO 0–21 belong to the RTC (`SOC_GPIO_SUPPORT_DEEPSLEEP_WAKEUP` is not there): the
`S3` button **cannot** wake a deep sleep on this board, and that is why the manufacturer arms the BOOT. This project does the same: the BOOT
enters the `ext1` with the clock and —if "Wake on touch" says so— the screen. **The price, and it is hardware**: waking is a *reset*, and in a reset
the chip looks at the *strapping*; if the BOOT is still pressed when the chip reads them, it boots in **ROM download mode** (screen still,
console mute). A short touch does not fall into it; a long press does, and it is what happens to the manufacturer's firmware too. **And what it does not share** (with the Paper): the battery, which here is not a divider on an ADC but two
chips that talk; and the wake, because here there is no power latch like the Paper's GPIO2 (`deep_powers_off()` is false: the
current does not go away, the chip sleeps and the cell keeps it).

**The pin map is the manufacturer's** (`docs/pinmap.md` of the board's repository) and this project
does not invent it: I2C 39/40, panel `CKH` 4 and `D0..D7` 5-8 and 15-18, `STV` 45, `CKV` 48, `STH` 41, `LE` 42,
card `CS` 12 `SCK` 14 `MOSI` 13 `MISO` 21, touch `INT` 3 `RST` 9, `PCA_INT` 38, `RTC_INT` 2,
`BL_EN` 11.

**And the flash is read in QIO, as the manufacturer reads it** (0.190.99): its configuration table says *Flash Mode QIO 80MHZ* and its
Arduino build carries it in the `qio_opi` package; our ESP-IDF environment was born in **DIO** —two bits per clock instead of four—,
because PlatformIO forces `dio` in the header of the images and the `sdkconfig` symbol was the IDF's default. With
`CONFIG_ESPTOOLPY_FLASHMODE_QIO=y` the **bootloader** puts the chip in QIO at boot (`bootloader_enable_qio_mode`, which is only compiled
with that symbol), and from there on all the code and data that come from the flash travel at double the width. The image header still
says `dio` —it is what the platform writes and what makes the ROM load the bootloader without surprises—, and what rules from that
moment on is what the bootloader configures. On the board it is seen in its own line: `SPI Mode : QIO`.

**And there is one button, and it is not a pin of the chip** (0.190.104, the owner: *"the expander's S3 is the real button; the BOOT only serves for
download mode"*). What a person presses on this board hangs from the **PCA9535** (`IO1_2`, next to `POWER_GOOD` and the
supply's interrupt) and the HAL reads it over the bus, so the system declares **one** key and not two. **And the descriptor says where
it really is** —the same vocabulary as the Paper's dial: a face of the box and a place inside that face—: *"the real physical button
the board has is physically on the right face, at 1/3 of the height counting from the bottom"*, so `kRight` and the bottom
place (0.190.104). It serves two things that are not the painting: an app gives a function to a position (`button.list()`) and the emulator puts the
column of keys **on the right of the page** instead of a row below, which is what the previous `kTop` said (docs/30, docs/85).

**And the BOOT (GPIO0) is not a system key**: it is the pin the chip looks at on boot to enter **download mode** —pressing it
while plugging the cable in leaves the board waiting for a flash and not booting— and it is still a door of the **nap**, which resets
nothing (docs/50, docs/60). The board's wiki had listed `IO48` as a button by inheritance from other boards of this house; in the manufacturer's
map (`H752-01`) `IO48` is **`EP_CKV`**, the panel's row clock —the one this project generates with the RMT at thirteen
microseconds per row—, so a button there does not fit.

**And this panel is washed whole on every boot** (0.192.10, the owner: *"Make this model ALWAYS clean the screen at boot with splash
hide (which cleans as much as possible)"*): the ED047TC1 keeps the ghost of what it was showing, and the drawing of a sleep or the page of a run that has ended
are ink that belongs to nobody. The board declares it with the `kCapWashAtBoot` capability —next to `kCapDisplay`, when the panel answers—
and the kernel does a `splash::hide()` there (a `gc16` of the whole screen) as the first ink of the boot, **before** the boot card, the
alarms, the shell and the person's page. The Paper and the ATOMs do not declare it (docs/30, docs/60, docs/85).

**And it is not washed when what has come back is an alarm** (0.192.37, the owner: *"when it boots from deep sleep for an alarm and goes back to sleep ... the
screen stays white because I told you to clean it when coming back from deepSleep... Do it only in case of a wake by the user
(power button, reset or touch panel if it is enabled). If it is a wake by alarm do not touch the panel until the app asks you to put
itself in the foreground"*). A wake by an alarm that does not ask for the foreground **paints nothing again** —the screen sleeps (`display::present`
discards the paintings) and the board goes down with the image of the sleep— and the wash of the boot is a whole pass of the screen that **erases
precisely that image**: the panel stayed **white** until somebody turned it on, which is the opposite of what this path exists to
do. So the condition is `kCapWashAtBoot` **and** an awake screen, and the wash is paid when there is somebody (a key, the button, the finger if
the switch has it armed, a reboot) or when **a page comes to the front** —the latter with the same `splash::hide` of `shell::run_app`, which
is not touched—; and `splash::wash()` also asks it on its own account, which is the only door that paints the whole screen. The two lines of the
log say it: `this board cleans the whole paper and there is somebody in front: splash hide, …` or `the glass stays asleep: this run
came back for an alarm, and the first page that needs it washes it whole` (docs/30, docs/60).

**And the wash has to go down to the panel, which is another matter** (0.192.11, the owner: *"I STILL SEE THE SLEEP IMAGE UNDER THE HOME GRID"*): the
first version of this washed the *buffer* and not the screen. `epd_hl_init` sets **both** buffers of epdiy's high-level state to `0xFF` —the one that
says "what is on the screen" is born white on every boot, because a chip that comes back from a sleep cannot know it— and `epd_hl_update_area` **compares** and
sends nothing if there is no difference: `clear(15)` + `gc16` over the drawing of the sleep is white against white, zero pixels, and the log saying that
it had been washed. What really erases is **the panel's own cycle** (`epd_clear()`: three rounds of black and white over the whole screen, with the
time of the waveform and no buffer in between), and that is what `ISurface::wash_the_glass()` does on this board; the rest of the screens inherit the
`clear(15)`+`gc16` of always (docs/30, docs/95).

**And there is a second button, and it is not a button** (0.190.110, the owner: *"We will make a virtual button (nothing must be drawn), for the system it will be like any
physical button (define it as such) but in reality it will be a touch on this area of the touch panel, under the panel there is a circle that looks
like a touch button, and it is false... It will be exposed to the system as a 2nd button, it is on the front, just below the eink screen, horizontally centred, like an
iphone button. It will act as "back""*). The box has a **circle** moulded under the screen that is not a button: pressing it is touching the panel with the tip
of the finger, and what the system makes of it is **a real key** —face `front`, place `centre`, `kSimple`, alone— that is declared like the others and that
`button.list()` shows like any other. The area is the **bottom strip of the system** —twenty rows since 0.190.288, the height of the bottom
bar— and **only the centre**: 120 × 20 px, so the rest of the strip is the strip's and a finger that falls outside the middle presses nothing. The
circle is small and a thumb is not, and an area the size of the circle would be a button that works sometimes, but an area of eighty rows ate
the last widget of the page (the owner: *"now make the software button have the height of that bar, but only the centre"*). **The contact belongs to the system from the first frame** —the page receives neither
the touch nor the gesture, and whatever is drawn below the circle must not be pressed— and it acts **when the finger lifts**: a short press is
the **way back** (the same as three presses of the dial: back one view, or close the app and return to the page that asked for it), a
finger that walks more than sixteen pixels is not a press, and a long press is a `long` that the app hears (docs/30, docs/45, docs/50).

**And the switch is in `Settings → Input`** (`cfg.software_button`, `cfg swbutton on|off`, `button.software()` for whoever has to ask).
Off, that strip is the page's again like any piece of screen. **The other boxes do not have it**: the Paper has the same GT911 and no
circle there, so the board says it (`a_button_under_the_glass`) and the settings row only comes out where the circle is. **And it cannot wake
the board**: the touch panel is only there when the board is awake, and that is why there is *Wake on touch* in the Battery tab, which is the whole screen
(docs/30, docs/50, docs/60).

**And the keys are not for the page** (0.190.103, the owner: *"on this board we only have one real physical button, it is no good for the focus. On
this board there is no option for focus with buttons"*). The Paper has a three-key dial that walks the circle and the middle one presses the widget
that has it; here there is **a single button**, the expander's, which is not made to move around a page. So the board answers no to `keys_are_for_the_page`, and every press goes to the app as it went before there
was a circle; the circle moves with the finger, and the **three presses that close the app** are still counted because they are counted before
the queue, which is what stops an app from closing its own door (docs/30, docs/90).

**And the expander has its own interrupt line** (`PCA_INT`, GPIO38), which is what makes the button askable without asking
anything: the PCA9535 pulls it low when **any** of its inputs moves and **leaves it low until somebody reads the input ports**,
so the line is not a pulse but a state —"the expander has news"— and it is read with a register, with no bus in between. The driver
only touches the I²C when the line is low, with a background read every two hundred milliseconds, because a button that only works when an
interrupt arrives is a button that stops working in silence.

**And on that pin there is no interrupt handler of this project, and there cannot be** (0.190.99): epdiy's `epd_board_v7` already
has one attached —`gpio_isr_handler_add(GPIO_NUM_38, interrupt_handler, …)`, which raises an `interrupt_done` that **nobody ever reads
it**— and the chip's interrupt service accepts **a single handler per pin**. Touching it would break the panel or receive nothing; and it is not needed:
the level of the line already says everything the ISR would have to say.

**And the same line is a door of the light sleep** and not of the deep one: GPIO38 is not an RTC GPIO —the S3's are 0–21—, and the deep
sleep only listens to those. It is the fourth place of `arm_wake`, with the same saving and restoring of the interrupt type as the other
three, so pressing `S3` takes the board out of a nap like the BOOT key (docs/60).

**And the backlight is an `ILed`** (0.190.99, the owner: *"we have a leds interface in lunokOS, you know how to do it"*): GPIO11 goes to
the `EN` of the PT4103B23F booster, which regulates the screen's backlight with a PWM. The `ILed` interface talks about colours and this board
has **a white light**, so an app's colour is converted into an intensity with the weight of the eye (0.299 of red, 0.587 of
green and 0.114 of blue): `led.fill(255, 255, 255)` is the maximum, `fill(0, 0, 0)` is off, and no app has to learn a second API to
ask for the same thing. The PWM is **one kilohertz**, which is what the PT4103 sheet asks for —the manufacturer's factory app moves it with
`analogWrite`, at the same 0–255—, and it is born **off** because that is how the manufacturer's is born: the backlight is current nobody has
asked for until an app or a person asks for it. **And the system's effects do not touch it** (0.190.112, the owner: *"When starting a board with an led it does the SOS thing for errors and the breathing... Don't
do it on this board, on declaring itself a backlight it is not touched at first"*). The breath of the boot and the SOS of a failure are a **language**,
and a light the board declares as a **backlight** has no language to speak with: it illuminates what is painted and nothing else. So on
this board there is no breath at boot, nor SOS when a log line is an error, nor radio blinking, nor light-show of the
alarm: what there is when it turns on is the **level a person has chosen** and nothing else. The door is a single one —`system_now`, which is who decides
whether the board says anything— and `note()` and `set_state()` are added to it so as not to spend even the frames (docs/30, docs/50).

**And the light of this board is a *backlight*, and it says so** (0.190.106, the owner: *"Leds can be declared as "backlight", so the system
can identify which led to use to illuminate the screen. The led of this board is a backlight"*). `ILed` has a **role**: `light` —a
light that says things, which is what the ATOM's, the Matrix's and the T-Koala's are and what counts by default— and `backlight` —the light that illuminates the
screen and says nothing—. This board answers `backlight`, so the system knows that its only light is the panel's, and what it does with it is
**leave it at the level a person has chosen** when it has nothing to say: the system's effects and an app's colour rule there while they last and
when they end it goes back to the level, not to black (docs/30, docs/50).

**And that is what the `kCapLed` capability could not say** (0.190.106): before this the board advertised a light and nothing more, so
the row *Use backlight* of the System tab could not exist —a board with a status LED and a board with a backlight were the same thing— and the
settings page shows the switch and the drop-down **disabled** when the board has neither, which is what the owner asked for
(docs/30, docs/45).

**And the light turns itself off when nobody is looking** (0.190.118, the owner: *"Add to Settings->System->below the % backlight selector another Toggle
"Dim when idle" like the Sleep when idle or the Lock the screen. This one in 1 minute that the screen is not touched the backlight turns off and turns back
on when they touch the panel"*). The *Dim when idle* switch (`cfg.dim_when_idle`, `dimidle` in the NVS, **on by default**) is in the System tab,
below the level, and what it governs is `led::dim_when_idle`, which is asked on every turn: with *Use backlight* on and a minute of quiet
—`power::quiet_ms()`, the only counter of this house, the same one that triggers the lock and the sleep—, the screen is painted black **without
touching the chosen level**, which is what comes back. Since the counter is everybody's, anything that counts as a person —a finger, a key,
a console byte— undoes it; and a page that paints (a colour, an effect, a note, the radio, a moment of the system) **rules over the
switch**: the dim steps aside and the light stays as it was. **The first touch only turns it on**: `led::wake_the_light()` tells the touch that the black
was this module's, and that contact stays in `kNobodys` —neither the page, nor the bar, nor the button below the screen hears it— because what is
below a dark screen has not been seen and pressing blind is not pressing. Turning the switch off with the screen dark turns it back on instantly, and a
board with no light declared as a backlight accepts it and does nothing with it (docs/30, docs/50).

**And the duty is a straight line, and it stays that way** (0.190.102, the owner: *"the led thing was a bad idea, leave it as before"*). Between
0.190.100 and 0.190.101 there was a **perception curve** (gamma 2.2 over twelve bits, with the booster's floor and the `ledc` *fade*
engine to smooth the steps) and the board's verdict is that **it was not better**: it made the same jumps and the light
went off earlier, so a light that does not do what the number says reads worse. What there is is the usual one and it is what stays:
the colour an app asks for converted into **an intensity** by the weight of the eye, and a **linear eight-bit** duty at one kilohertz. The lesson
noted: what is seen in jumps in a backlight **is not the PWM** but the steps of the level the kernel asks for, and that is not covered up with
a curve in the driver (docs/30, docs/50).


**And the two units of the bytes, which is what was cutting the strip** (0.190.43): the screen frame is four bits per
pixel —one of its bytes is **two** pixels— and the row that comes out on the bus is two bits per pixel —one of its bytes is
**four**—. The window was converted from columns to bytes always dividing by two, so every painting gave code
at double the width and shifted: the system strip was cut on the left and the wash of the splash began twenty
columns further in. The comparison with the previous frame goes in bytes of the frame, the row of the bus in bytes of the row, and each
one has its factor.

**And the table speaks from white, and that had to be honoured** (0.190.42): `u8GrayMatrix` is "from white" —the
manufacturer's note says *from white (15) to each gray*— and applying it over a pixel that is not white is a pixel that
ends where it should not. Every pixel that has to move now goes through **eight passes towards white** before the table (the
same code that level 0 spends to go from white to black), and what was seen as few tones disappears. The price is
20 % more passes in the quality modes; the `du`, which already start with two passes towards white, do not pay it.
**And the wash of the splash asked for two inks**: `splash::hide()` did an `a2` over the whole page, and a two-ink
mode is partial —over a photo only the darks are pushed and the lights are left half erased—; from there it asked for
`gld16`, and **since 0.192.1 it asks for `gc16` like the rest of the file** (see "Every splash washes the whole paper").

**And what really had to be there: the manufacturer's code, not mine** (0.190.55). Between 0.190.46 and
0.190.54 this sheet accumulated a series of numbers that were my inventions —a gate window counted by
hand, a white-to-black path of thirteen and a half microseconds, "passes" instead of time, a 2×2 frame— and
the owner cut it with reason: *"LilyGO's example code does the job and does it well... would you please
copy what they do?"*. What they do is, exactly:

1. **Their table**: `u8_103Grays` from their `examples/FastEPD/grayscale_test`, sixteen levels in **eighteen
   passes**, installed with `setCustomMatrix()` ("determines how the shades of gray look in 4-bpp mode").
   It is in `t5s3/epd47_waveform.h` **without a figure touched**, with the attribution of FastEPD (BitBank Software,
   Apache 2.0). Inside each row there are the **two inks** —`1` towards black and `2` towards white—, which is what
   separates sixteen levels with eighteen sweeps.
2. **Their row sequence** (`bbepWriteRow`): `ROW_STEP` —`CKV` low and pulse of `LE`— and right after
   **`CKV` high for the whole transfer**, not a counted window; what closes the gate is the pulse of the
   next row. The window I put there in 0.190.48 is, literally, the one that ate my
   contrast and made me look for seven different waveforms over six versions.
3. **Their clock**: twenty-six and a half megahertz (`initPanel(BB_PANEL_EPDIY_V7, 26666666)`), not the twenty of
   the panel's table.
4. **Their rest between passes**: 230 µs, and a neutral-code pass at the end to discharge the
   panel's drivers.

The `panel gate` and `panel road` orders **are not there**: they were levers on a mechanism that was not the right one.

**And the two things still missing from their code** (0.190.56). With their matrix, `panel bars` scaled but
with interleaved colours and the drawing came out *"too dark"*. Both are in `bbepFullUpdate`:

1. **The wash goes before the table.** Their `fullUpdate()` is `CLEAR_SLOW` by default: four passes towards
   black, eight towards white, four towards black, eight towards white and one neutral —**the page is left white**— and
   only then the eighteen passes of the matrix. The matrix counts from a white paper; without the wash, what there
   was on the screen stays below. That is what makes the window that washes (`kInit`, `kGc16`) slow and the
   partial one not: 25 more passes.
2. **The row gate, which was open for too long.** They close the gate with the `ROW_STEP` of the next row and
   manufacture the row with the gate still open. Here the manufacturing read the PSRAM frame byte by byte and spent
   **seventy microseconds** on it, so the gate stayed open eight times longer than the panel's line and the
   ink received eight times more charge per pass —which is exactly what made their eighteen-pass matrix
   saturate at four colours. Now the gate is closed **before** manufacturing the row, and the row is manufactured
   with two mirrors of 256 entries like theirs (`pGrayUpper`/`pGrayLower`), not with four searches per byte.

**And the manufacturer's waveform yes, its duration no** (0.190.57). The ten-inch matrix of their
`grayscale_test` (`u8_103Grays`) gave sixteen bars but *"not in the right order, with colours repeated in
two columns and three or four black bars on the left"*: it was another panel's table. What both screens do
share is the **structure**, and it is the one of the panel's sixteen-grey mode
(`epd_wp_epdiy_ED047TC1_16_0`):

- **fifteen passes**, and each level receives a push towards black **while it needs it** —the 0 all fifteen, the
  15 none, the 14 one—, with no push back;
- **and the count is made from a white paper**: their table only gives code to the pixel that comes from white, and that is
  why the firmware that uses it washes the screen before (`epd_clear()` before `MODE_GC16`).

What **cannot** be copied is how long each push lasts, because this screen moves some seven times more
quickly: with the gate open for the whole transfer —their way— it saturates on the second pass and the page
is left in three colours. With the gate counted, the thirteen and a half microseconds of the path are shared out into
**fifteen pushes of nine hundred nanoseconds** and sixteen steps come out. `panel gate <us>` (with a comma) moves the
fineness; the ceiling is the whole path.

**And our own driver, out: epdiy carries this screen** (0.190.59). After seven versions chasing sixteen
greys with a software loop, the owner cut it: *"integrate the library and abandon your own driver"*. And he is
right, because what was missing was not a number but a whole piece: its `lib/epdiy` 2.0.0 is the driver that
the factory firmware uses, and it carries things a loop cannot give —

- the **LCD bus** sending the frame and the **`CKV` generated by RMT**, with the twelve-microsecond line and the
  gate open for six (half of it), which is what the ink expects;
- the waveform as a **16×16 transition matrix** chosen by **temperature**, not a destination table;
- the **wash** (`MODE_GC16` washes) and the difference (`MODE_GL16` does not wash), which is what makes a burnt page
  and a changing hour not cost the same.

What remains on our side is **the page and nothing more**: the map between the page and the screen of
960 × 540 —**the four rotations since 0.190.281**: a quarter turn gives the vertical page of 540 × 960 of always and no
turn gives the screen itself, 960 × 540, which is what the keyboard of `btkbd` asks for to have the keys twice as wide—, the
level of a pixel, the rectangle that has changed, and the translation of the kernel's four qualities
into its modes (`kGc16`/`kInit` → `MODE_GC16`, `kGl16`/`kGlr16`/`kGld16` → `MODE_GL16`, `kDu`/`kDu4`/`kA2` →
`MODE_DU`). The `panel gate` and `panel bus` levers no longer exist: the clock and the gate belong to its
`epd_board_v7` and the prompt says so.

**And the licence, put plainly**: epdiy is **LGPL-3** and travels with its `LICENSE` in `lib/epdiy/`, without a
line touched. It is not code of this project and it must not be presented as such.

**And what this revision of the board is, according to the manufacturer** (0.190.80, its wiki): the product sheet says that
**version `H752-01` —the one we have— adds *partial refresh* and *adjustable VCOM***, which are precisely the two
things this sheet has had to discover by banging on it: epdiy's window (`epd_hl_update_area`) and `panel vcom <mv>`.
It also confirms what is already there: `qio_opi` (flash QIO 80 MHz and OPI PSRAM), USB in *Hardware CDC and JTAG* mode, the kernel and
the events on core 1, and the exact pin map. **Two things from the wiki cannot be taken literally**: the
list of buttons says `RST + BOOT + IO48 + PWR`, and **IO48 is the panel's `CKV`** (the repository's pin map and its
own `epd_board_v7` say so), so it is a list inherited from the previous revision; and the partition table
of the IDE is 3 MB of app and 9.9 MB of FAT, while this project makes 4 and 11.9 of LittleFS on purpose (docs/70).

**And the surroundings of the painting, which is what was left to copy** (0.190.60). The panel they initialise —`epd_board_v7`,
`ED047TC1`, `EPD_LUT_64K`, the default waveform, and `EPD_ROT_INVERTED_PORTRAIT` as rotation— is exactly what is already
there, and the rotation is the same page map this file makes. What was missing is what they do **around** it:

- their factory `screen_update()` is `epd_poweron()` → `epd_hl_update_screen(&hl, MODE_GL16, epd_ambient_temperature())`
  → `epd_poweroff()`: **the voltages do not stay on** between two hours;
- the sixteen-grey example does **`epd_clear()` before** `MODE_GC16`, and it is what puts the white paper the table assumes;
- the **VCOM** is 1560 mV in its NVS and **adjustable from its factory menu** (0 to 5.1 V, steps of 10 mV): it is a
  number per unit, and that is why `panel vcom <mv>` exposes it.

**And the conversion table of one kilobyte and not 64** (0.200.73, the owner: *"the Moonlight app cannot either: no room for the download
task"*). `epd_init` asked for `EPD_LUT_64K` on the ESP32-S3 and **epdiy does not use it**: `epd_hl_update_area` paints an image of
differences (`MODE_PACKING_1PPB_DIFFERENCE`), and for that mode `calculate_lut` calls `waveform_lut_S3_VE` —which writes **256
entries of four bytes, 1 024 B**— and `get_lut_function` returns `calc_epd_input_1ppB_1k_S3_VE`, which reads those 1 024 B. The
library says it itself: *"Using optimized vector implementation on the ESP32-S3, only 1k of %d LUT in use!"*
(`lib/epdiy/src/render.c:162`). So the 64 KiB that were being asked for were **sixty-three kilobytes of internal RAM that nobody read**,
on the board where internal RAM is precisely what is missing. With `EPD_LUT_1K` the painting path is the same code and the board
recovers 63 KiB: the log that said `no room for the download task (18247 B free)` goes on to have plenty for the 10 KB task
of the download (docs/75, docs/95).

**And the TPS65185, reviewed whole** (0.190.285). The value is **1560 mV** and it is **the same one the two examples of the
manufacturer use** (`display_bw_cycle` and `display_test`, both with `epd_set_vcom(1560)`, `epd_board_v7`, `ED047TC1`,
`EPD_LUT_64K`, `Wire.begin(39, 40)` and `EPD_ROT_INVERTED_PORTRAIT`). The whole path: `set_vcom` only **saves** the number
in epdiy's state, and whoever writes it to the chip is `epd_board_poweron` on every power-on —`VCOM2` (`0x04`) with the top bit and `VCOM1`
(`0x03`) with the eight lower ones, that is `0x00` and `0x9C` for the 156 steps of 10 mV—, after `ENABLE = 0x3F` and before
checking the `PG`. Three things have been fixed here:

- **the wait for `POWER_GOOD` has a ceiling** (`lib/epdiy/src/board/epd_board_v7.c`): epdiy's loop had no time limit **and
  gave up no turn** (`while (!(… & PWRGOOD)) {}`), so a rail that does not rise was a board hung inside a painting and
  with no line in the log —not even the idle task watchdog could run to say it—. Half a second, like the one of the `PG` on the side, and
  what is not there is said (`TPS65185 did not raise POWER_GOOD`) and the painting goes on without it;
- **`panel vcom <mv>` leaves the rails as they were**: the VCOM only reaches the chip when the voltages are up, so the
  order takes them down, writes and brings them back up — and until now they **stayed on** even though the screen was sleeping,
  which is exactly what the driver promises not to do. Now it is remembered whether they were up, and the log says so ("… and the rails are
  up/down");
- **the number is in a single place** (`kVcomMillivolts` next to `vcom_mv_`): the constant of the `.cpp` was read by nobody and the
  real value was the member of the header, so two truths for the same figure.

**And the wash of the whole screen, out** (0.190.82). 0.190.60 copied the `epd_clear()` of the sixteen-grey
example without looking at what it does: it washes **the whole screen**, and then only the marked window was repainted — so every
painting that washed was paid as a whole screen (twenty-five passes) and left white everything that remained outside.
The owner saw it at once: *"the redraw on the T5S3 is a disaster, whole screen, very slow"*. **And it was not needed**:
the `MODE_GC16` of this panel is a **16 × 16** transition matrix —every level has code for every output level,
checked in the 38 frames of `epd_wp_ED047TC2_2_9_data`—, so it knows how to take a pixel from any grey to
any other. The wash is only needed in the modes that count from white paper, which this system does not ask for.

**And the card, which failed one boot yes and one no** (0.190.83). The symptom was exactly this: sometimes
`[SD] /sd mounted, 30436 MB` and other times `sdmmc_io_reset: unexpected return: 0x104` with
`sdmmc_card_init failed`. The cause is in **their own example** (`sd_card`, in a comment): *"LORA、SD use the
same spi, in order to avoid mutual influence; before powering on, all CS signals should be pulled high and in an
unselected state"*. We never touched the **LoRa's CS (GPIO46)**: floating, the SX1262 answers on MISO and
the card's orders come back spoiled. Now the board declares the chips that share the bus
(`kSdQuietPins = {46, 1}`, CS high and reset low) and the mount puts them that way before the first transfer. **And
it retries**: 10 MHz → 5 MHz → 400 kHz, three attempts, because a card that answers the probe and then gives up
is a card too hurried and not a broken disk.

**What a painting costs, measured on the screen with IDF** (0.190.94, the owner: *"I want the paintings on screen to be the minimum
necessary and at the quality suitable for each area to paint"*). The number that decides everything that comes after is this:

| Fact | Number | Where it comes from |
|---|---|---|
| One row of the screen | **13 µs** | `line width: 13us, 260 cycles` from the boot; 248 pixels at 20 MHz |
| One whole pass (540 rows) | **7.0 ms** | 540 × 13 µs |
| `gc16` (wash, sixteen greys) | **38 passes → 442 ms** | the TC2 frames at 18–21 °C |
| `gl16`/`gld16` (soft wash) | **46 passes → 415 ms** | the same ones |
| `du`/`a2` (two inks) | **2 passes → 110 ms** | the same ones |

**And the consequence, which turns an old rule upside down**: the panel is painted **frame by frame and every frame is always the whole
screen** —the rows that do not change are sent as white, they are not saved—, so **a painting costs the frames of the ink and not
the surface**. A 33×273 strip with `gld16` costs the same (427 ms) as the whole screen with `gld16`; what saves time is **choosing an
ink of few frames** and **not doing two passes where one fits**. That is where the decisions of this batch come from: the boxes of the strip —the
clock and the title— go with `a2` and are washed every ten changes (427 → ~160 ms on average, with the ghost bounded to nine), and joining two
boxes that do not touch **costs no time at all** if they are the same ink. What does scale with the clock is the row: that is why the step from 10 to
20 MHz halved the paintings (818 → 478 ms) and the frames cannot be touched (docs/50, docs/95).

**And the screen's clock, which was running at a quarter** (0.190.84). The board's log said it and I did not see it:
`Reducing the pixel clock from 20 MHz to 10 MHz` and right after `from 10 MHz to 5 MHz`, in the same boot. It is not the
panel: the library's `epd_lcd_init` calls `check_cache_configuration()` **twice** —once
from `assign_lcd_parameters_from_config` and once itself— and that function **divides the clock by two** every
time, because this project's Arduino sets the data cache in lines of 32 bytes and epdiy wants them of 64. With the
duplicated call, every row cost four times what it should: a window of 48 × 540 was paid in **1661 ms**. The
duplicate has been removed (a local change marked inside `lib/epdiy`), and `panel bus <mhz>` moves the clock hot so that it is the
board that says whether it takes the twenty.

**And the speed of the CPU, all by the scale** (0.190.85). The owner turned off `Automatic scaling` and still saw
`cpu 240 MHz from 80 (the glyphs of a page)`. Three holes:

- **`hold_cpu` asked nothing**: it was the only door of the speed outside the policy, and through it went
  the boot (`kernel::boot`, at 240) and the start of an app (`shell`, at 240). With the scale off, the CPU rose anyway and
  the log said the reason of a path that should have kept quiet. Now a push moves nothing if the scale is off.
- **The switch and the step were not saved**: `Automatic scaling` and `Speed:` lived only in RAM, so on the first
  reboot the board went back to automatic scaling and to 240. Now they are saved in the NVS (`cpuauto`, `cpuspeed`) and the boot
  respects them.
- **And with the scale off it has to be brought down**: an ESP32-S3's clock boots at 240, so it is not enough to
  stop raising it; `power::boot` goes down to the chosen step.

**And FAT ran without long names** (0.190.96, the `errno 22` when closing an app). The card mounted —`/sd mounted, 30436 MB`— and on
saving the sessions it said:

```
[W][SD] cannot open /sd/session/home_eink/state for w: errno 22 (5 file(s) at once is the cap of this mount)
```

The number was not the box of five files (that is only the context of the line): **`EINVAL` is `FR_INVALID_NAME`** in the IDF's
FAT error table, and `home_eink` has **nine** characters in an 8.3 name system. The difference was one of configuration and not of code: the
Arduino core carries `CONFIG_FATFS_LFN_STACK=y` and our `sdkconfig` is born with `CONFIG_FATFS_LFN_NONE=y`, so **the card
mounted and no file with a long name could be created there** —the sessions of the apps, and any path of `/apps` or `/data` with a name of more
than eight characters—. Now it is there with the stack, like the manufacturer's, and the ceiling is the same 255 characters (docs/50, docs/70).

**The heap poison, on for a while and off** (0.190.95). The first flash of this environment did a `StoreProhibited` at address `0xb`
inside the PSRAM's `tlsf` (`remove_free_block`), so somebody had written outside their block and the list of free ones had been left
broken; the crash arrived with `run home_eink &` and has never been seen again. `CONFIG_HEAP_POISONING_COMPREHENSIVE` was turned on
to hunt it —it stops the code **on the write** and names the culprit— and it did not shout once. **Its price is what makes it a
diagnostic and not a way of life**: eight bytes per block (`0xABBA1234` in front and `0xBAAD5678` behind) and a `memset` of the whole block on every
`malloc` (`0xCE`) and every `free` (`0xFE`), which in this system are blocks of 32 KB —the sessions of the apps— and of 246 KB —the canvas—.
Off; if the crash comes back, it is turned on for a while and reproduced with it in place (docs/50, docs/75).

**And an ESP-IDF build to have the `sdkconfig`** (0.190.90, the owner: *"could we port the project to esp_idf and thus compile things however we
damn well like?"*). Yes, and it is less than it seemed: **eight files** touched the Arduino core and what was used there were
three things —`Serial`, `ESP.restart()` and `delay()`—, because epdiy, the HALs, the wifi, Lua, the JSON, the inflate and the EPUB were already IDF or portable
C. The `lilygo-t5s3-idf` environment (docs/80) builds the same board with **real IDF 5.1.2**, and what it took was this:

| Piece | What there was | What there is |
|---|---|---|
| The entry | `setup()`/`loop()` of the core | `app_main` in `src/main_idf.cpp`: the current of the board, the PAL, the kernel and the turn forever |
| The console | `Serial` (the core's USB CDC) | the five answers the PAL asks for over the chip's **USB-Serial-JTAG**, or the UART0 on the other boards; without Bluetooth the IDF log keeps quiet and the system's ring is the only one that speaks |
| The NVS | `Preferences` (an Arduino wrapper) | `nvs_*` directly, which is what the wrapper does inside; and **the iterator has two shapes** —4.4 returns an iterator, 5.1 returns `esp_err_t` and takes it by parameter— |
| The disk | the core's `LittleFS` object | `esp_vfs_littlefs_register` with `format_if_mount_failed = 0` (the rule of never formatting is not touched) and POSIX for the rest; a `LunokFile` of four calls does the job of `File` |
| The CPU | `setCpuFrequencyMhz` of the core | `rtc_clk_cpu_freq_*`, which is exactly what the core uses inside |
| mDNS and BLE | always | `__has_include` and `CONFIG_BT_ENABLED`: without them the provisioning goes over **SoftAP** and says so |
| epdiy's asm | `lut.S` | `lut_asm.S`: the espidf builder was giving two objects the same name |

**And since 0.190.176 those two doors are not there** (the owner: *"remove all the arduino code you can if you have an equivalent
implemented in esp_idf"*): the twenty-nine `#if defined(ARDUINO)` conditions of twelve files, the `src/main.cpp` of `setup()`/`loop()`
and the `"arduino"` key of the three sheets of `boards/` went away, and every branch had its IDF twin which is the one that was already
compiled. **And a trap went with them**: the Arduino branch of `lunok_serial_begin` called itself, an infinite recursion that
would have blown up the day it was compiled. What has **not** been touched is the `ESP_PLATFORM` guard of `src/main_idf.cpp`: it is not Arduino code,
it is what stops the IDF entry from being compiled on the emulator (docs/80, docs/85).

**What this buys**, measured: RAM **100 128 B against 132 320 B** (30.6 % against 40.4 %), flash **1 863 941 B against 2 295 113 B**
(44.4 % against 54.7 %), the disk identical (149 files, 24 apps) and **`CONFIG_ESP32S3_DATA_CACHE_LINE_SIZE 64`** in the
`config/sdkconfig.h` of the build, which is the number epdiy looks at before deciding the screen's clock: with the Arduino core it is 32
and **it cannot be changed** —its libraries come compiled with that number inside—, and that is why the screen ran at 10 MHz. **What
is not proven is the hardware**: the first flash has to say `epdiy 2.0.0, 960x540 of glass at 20 MHz` with no `Reducing the pixel
clock`, and if the screen comes out with a row shifted by one byte or the right edge of a stretched line, this board stays at 10 MHz with the
library's check (docs/80, docs/95).

## Sheet: M5 Paper v1.0 and v1.1

| | |
|---|---|
| Name (`sys.board`) | `m5stack-paper` (both versions, a single firmware: see below) |
| Environment | `paper`, with the project's board definition in `boards/m5stack-paper.json` |
| Chip | ESP32-D0WDQ6-V3, 240 MHz, **8 MB of PSRAM** |
| Flash | **16 MB**, with the `partitions_16mb.csv` table: 4 MB of application and 11.9 MB of disk. **The bus runs at 80 MHz** (0.200.69): proven on the board on 5/12, and the boot says it itself (`SPI Speed : 80MHz`). It is what the two boards that rule now say —`board_build.f_flash` of the board's json and `CONFIG_ESPTOOLPY_FLASHFREQ`— after years of disagreeing (docs/95) |
| Screen | **4.7-inch E-ink, 960 × 540** (540 × 960 vertical), **16 grey levels**, **IT8951E** controller over SPI |
| Input | **Three keys** (a central `PWR` and the two on the side) **and a GT911 touch panel** over I2C |
| Sensor | SHT30 (temperature and humidity) and an FM24C02 EEPROM |
| Clock | **BM8563** with a coin cell, on the internal I2C (0x51): it is read at boot and the time is written on every epoch change, so **it survives unplugging**. Its `INT` **does not reach any GPIO** —in the manufacturer's map only the GT911 has one, on GPIO36—: it reaches the **power circuit** (the SY7088), and that is why its alarm is what **turns the board back on** when it has been fully switched off (see "Turning off for real", below). **Which of the two clocks got the wake is said by `IClock::wake_keeper()`** (0.189.149): `"chip"`, `"timer"` or `"none"`, and it is what the log writes on the `armed on …` line and what `alarm.caps().keeper` answers an app, because "an armed alarm" without saying where does not explain why one board wakes up and another does not |
| Battery | 1150 mAh, with a divider on **GPIO35** (×2): it is read (`esp32_battery`, ADC1 channel 7) and the % comes from the curve of `hal/battery.h`. The reading is **four ADC conversions** (~100 µs each) and the characterisation of the channel once (~1 ms), so **~400 µs per reading**, which on the emulator are paid with the timings on. **Pending cross-checking with a multimeter**, which is the only thing that says whether the divider and the ADC tell the truth. By hand: `power.battery()` from `lua`. On the emulator the cell is **this machine's, lent by itself**: the **percentage** goes through this same curve and not the laptop's voltage, and `--battery-mv` puts a number there if you want to choose it (docs/85) |
| Expansion | Three HY2.0-4P ports (A: G25/G32, B: G26/G33, C: G18/G19) and a microSD slot |
| Console | USB-serial bridge: **CP2104 or CH9102** depending on the unit (see the block below) |

Pins that the HAL uses, and which are those of the manufacturer's library (`M5EPD.h`):

| What | Pin |
|---|---|
| **Main power hold** (it has to be kept high or the board turns off) | **GPIO2** |
| EPD: CS, SCK, MOSI, MISO, BUSY | 15, 14, 12, 13, 27 |
| Power of the panel / of the HY2.0 ports | GPIO23 / GPIO5 |
| microSD: CS (shares SCK/MOSI/MISO with the panel) | GPIO4 |
| Internal I2C: SDA, SCL | GPIO21, GPIO22 |
| GT911 (0x14) with INT on GPIO36 · SHT30 (0x44) · BM8563 (0x51) · FM24C02 (0x50) | on the same bus |

### The panel's VCOM: −2.30 V, and why nothing more can be known (0.200.69)

This board's controller is an **IT8951E**, and the VCOM —the common voltage of the screen— is written to it at power-on:
`WriteCommand(0x0039)` and two words, `0x0001` and **2300**, which is −2.30 V. The HAL does exactly that (`kArgsVcom` in
`it8951.cpp`), and it does it because **it is what the manufacturer does**: `M5EPD_Driver::begin()` of its own library writes
the same number, for both revisions of the board.

**And here ends what can be known.** The real VCOM is **per unit** —one panel and another from the same batch
want slightly different numbers, and that is why on e-paper modules the value is printed on the label of the flex—, and on
this board **there is no way to read it**:

- the controller only has the order to **write it** (`0x0039`, "tcon vcom set"): there is no "get" in the register map
  of the IT8951;
- the **FM24C02** of the internal bus (0x50) is never touched by the manufacturer's library —it has been looked at, and there is not a single
  read or write of that address anywhere—, so it is not where this unit's VCOM lives;
- the waveform and the VCOM that the controller has in its own flash are the factory ones.

So: if a unit showed **ghosting** or weak contrast, the first suspect is this number, and the only way to
know the right one is **the panel's label** (or the manufacturer's factory menu). Until then, −2.30 V is the
manufacturer's value and not a measurement of this board.

### The touch: a GT911 that speaks in two-byte registers (1/11)

What is known about the chip, and where it comes from: from the **register map** that the two code bases of the
manufacturer use —`M5GFX`'s `Touch_GT911` (the one M5 maintains) and Espressif's `esp_lcd_touch_gt911`—, which
agree with each other and with what the board has already said:

| What | Value |
|---|---|
| Address | **0x14** or **0x5D**, chosen by the level of the `INT` line during the reset. Here `INT` is **GPIO36, which is an input**: the firmware cannot choose it, and that is why the driver **asks both** and keeps the one that answers. The question is `II2c::present(address)` —a one-byte read that says nothing— and not a read of the product id: asking at an address where nobody is **is not a fault** and must not write any error line at boot (it was `i2c: read of 14:8140 failed (ESP_FAIL)` until 0.13.0) |
| Identity | `0x8140`, three characters: `9`, `1`, `1` (and a zero). A chip that answers anything else is another device on the same wires |
| Registers | Of **two bytes** (`0x814E` is a state, not a byte): the HAL's bus has a 16-bit register read for that (`II2c::read16`) |
| The configuration | `0x8047`, **186 bytes** and a checksum at the end. The version is the first byte, the two maxima (the frame) at `0x8048` and `0x804A`, and **how many fingers** at `0x804C` |
| A frame | The state at `0x814E` —bit 7 = "there is a frame", bits 3:0 = how many fingers— and up to **five** points of **eight bytes** from `0x814F`: trace `id`, x, y, **size** of the contact and one reserved byte |
| To close the frame | **A zero is written to `0x814E`**. Without this the same finger is read forever more, which is the easiest way to make an app that does not breathe |
| Fingers at once | The chip can report **five**, but **its configuration rules**: the Paper unit says **2** (`0x804C`, config 66, measured on 1/11), which is the "two-point touch" the manufacturer announces. The driver reads this number and what will never happen is what an app has to receive |
| "Pressure" | The **size** field is the area the chip measures under the finger, not a pressure: two fingers pressing equally hard give two different sizes. It is exposed as `size` and no scale is invented |
| Speed | It is a value of the chip's configuration, and **it is read**: the byte of `0x8056` —fifteen after the start of the block— is the hertz everybody uses (`5 + (byte & 0x0F)`, the formula `M5GFX` applies), and the driver turns it into the milliseconds of a scan (0.188.1). The Paper unit says **twenty hertz**, so **one scan every fifty milliseconds**, and the boot line says so (`…, 2 fingers, 50 ms a scan`). **It matters because the kernel closes a contact after three scans of silence**: with ten milliseconds assumed the window was thirty and a finger that walked was taken for gone between two of its frames —the swipe broke into one-frame contacts and the page turned "when it wanted"— (0.188.1, docs/95) |
| Gestures | The chip has some of its own, and **neither M5's driver nor Espressif's reads them**. Here neither: a tap, a long press, a drag or two fingers are **shapes of the stream of points**, they mean the same on any screen and can be tested on the PC with a fake; a gesture the chip invents can only be used by one board (docs/85) |
| What reading it costs | **Three transactions on the chip's bus, which is 100 kHz** and nine bits per byte (eight and the acknowledge), so **90 µs per byte**: read the state, the frame of the points and write the zero that closes it. With no finger it is **400 µs** since 0.174.4 (four bytes and one transaction: the zero is not written when the chip has no frame), with one finger **1 830** (nineteen bytes) and with two **2 550** (twenty-seven). The boot's probe is the product id plus the **186 bytes** of configuration: **~17 ms**, once (measured in the code and in the emulator, 1/11, docs/85) |

**Who asks and when (0.174.4)**: the screen scans the panel by itself and **keeps the frame until somebody takes it**, and the
kernel asks it **once per scan** —ten milliseconds, `ITouch::scan_ms()`— and not on every turn. A one-millisecond turn asking every time is 80 % of
the processor on a hundred-kilohertz I2C that is also the clock's, the FRAM's and the SHT30's, and the answer cannot be any other than
the one of the previous read; the emulator counts these reads as `missed` since the first day. A screen that does not say its speed (`scan_ms()` at zero) is
asked on every turn, which is what was done before. And the closing zero **is only written when the chip has a frame**
(bit 7 of the state), as the two manufacturer drivers do: telling it that it has nothing when it has nothing was three bytes on the bus on
every read (docs/95).

**And since 0.188.0, the screen notifies instead of being asked.** The GT911 has an `INT` output that **goes low when a
scan has a frame**, and on the Paper that line is **GPIO36**: the same one the chip looks at when coming out of reset to choose
an address (0x14 or 0x5D) and which, since it is an **input**, cannot be driven but **can be listened to**. It is what the
manufacturer's code does —`M5EPD.cpp` calls `TP.begin(21, 22, 36)` and `GT911::begin` hangs `attachInterrupt(pin_int, ...,
FALLING)` on it— and what this HAL does now:

- `esp32_gt911(bus, int_pin)` configures the pin as **`GPIO_INTR_NEGEDGE`** with no pull (the chip drives it) and hangs a
  **RAM** handler on it that only raises a `volatile bool`. An interrupt cannot wait for the flash, and **the bus is not an
  interrupt's business**: the frame is read outside, on the turn.
- `read()` answers **zero without touching the bus** when the line has not notified yet, and lowers the flag when it has read the
  frame, when the state says there is none and when the chip does not answer.
- `ITouch::warns()` says whether this screen notifies, and the kernel trusts it: **a screen that notifies is asked on every turn**
  (it costs nothing) and one that does not is asked at the rhythm of `scan_ms()`. The door of the ten milliseconds of 0.174.4
  stays for those that do not notify.

**What is gained and what is not**: with nobody at the screen, the reads of **400 µs** every ten milliseconds —a **4 %** of a
100 kHz bus that is shared with the clock, the FRAM and the SHT30— **disappear**, and the frame is taken **the turn the flag
arrives** instead of up to ten milliseconds later. With a finger, the read is the same (**1 830 µs** per
frame) because the frame has to be read anyway. **The precision does not change**: the points are the chip's and the line only says
"there is something" (docs/95).

**And since 0.189.0 the kernel decides before the page feels anything.** Every frame of the screen went to
`luabind::ui_touch_progress` and the page decided on each one what it meant; the widgets, then, saw **the frames
of a gesture** and whether a slide was a press depended on how many frames arrived —which is what opened a row
with a swipe when a painting swallowed the turns (docs/95, 0.188.9)—. Now `kernel::touch::poll()` **sends no
frame** while the finger is on it: at the end of the contact it says a single thing to the page —the press and the relief of the
point where it fell (`ui_touch_progress`), or **a gesture** (`ui_gesture`) with the point and the journey of the whole contact— and the
decision is left written in `kernel::touch::last_contact()`, which is what the `test_touch` test measures. The gesture is not
a touch: a contact that has walked never activates a row, a button or a card (docs/30).

**And the contact belongs to the page where it started, not to the one that is there when it ends** (0.189.100, the owner: *"on returning to
the Home apps have opened by themselves … is it simply that an event of the previous view arrives at the new view (current)?"*).
The press of a widget is delivered on lifting the finger and **with the point where it fell**, so a finger that was on the screen
when the app changed clicked the widget of the new page that was under that pixel —on a launcher, a cell, and
a cell opens an app—; and the queue of gestures and the window of the taps survived the change, so the tap of the previous page
(which is said 350 ms after lifting the finger) arrived at an app that was not there when it happened. `shell` says so with
`kernel::touch::forget_the_page_before()` when an app goes away and when another arrives: the queue and the taps are emptied, the
pair of fingers is forgotten and **the contact that is on the screen is marked as nobody's (`kNobodys`)** —`poll()` says nothing
to the page nor to the queue until the screen says the finger is no longer there— (docs/30). And the new page **does not inherit what the chip
still has inside**: the GT911 scans by itself and keeps the frame of the last scan that found somebody until a read
takes it away, and the kernel does not turn while an app is being read and compiled, so a touch on an empty screen is delivered
after the change (`g_page_wants_an_empty_glass`) and clicked the cell of the launcher under the finger. The new page has to
see the empty screen before any contact is its.

**And what an app cannot do: eat the turns** (0.189.65, the owner: *"it is not possible, since it blocks the reads of the
touch and does not "catch" the gestures for lack of samples"*). The touch is asked **once per turn** —`touch::poll` is in the
`kernel::turn`—, so **the rhythm of the turn is the ceiling of the resolution of a gesture**: an app that paints a frame of
64 × 64 with `du` spends **194 ms** per round and the touch is read at **five hertz**, and a slide of three hundred
milliseconds arrives with one or two samples, which is a contact that has not walked. The proof is the `loading` app, which is not an
app for a person and says so: **an animation on the screen of this system eats the gestures**, and it is not a defect of
the animation but of the sampling. An app that wants both has to paint **less often than the touch reads** or leave
the turns free between frames.

**What there is written, on 1/11**: `ITouch` in the HAL, the whole driver (the two addresses, the configuration,
the frame of the five points, the closing zero), **the three calls of Lua** (`touch.caps`, `touch.read`,
`touch.gesture`), the gestures made by the kernel (`tap`, `double`, `triple`, `long`, `drag` with one finger or
with two, `two` and `pinch`, with the same window as the button), an app that reads the panel in a loop and the
boot line —`touch: GT911 at 0x14, config N, 540x960, 5
fingers`— that says what this unit is without an oscilloscope. **The capability is announced** when the chip
answers, because now an app can use it. The **rotation shared with the panel** is already there
(0.18.1): a single rotation for drawing and for touch, with the `x`/`y` and the `dx`/`dy` of the gestures
converted in a single place. **What is missing**: a measurement on the chip —**at what speed it samples** (docs/95,
E-6)— and, from step 8, the power policy of the I2C and of the supplies.

### The GT911 and power: what the chip has, and what is done with it (0.190.105)

The owner asked *"Save as much power as possible on the panel... Keep the panel at a low consumption until a finger is detected, then
you raise the panel's power for a few seconds and you leave it back in LOW_LEVEL_QUERY"*, and the answer comes from the manufacturer's driver
(`TouchDrvGT911.hpp` from `SensorLib`), which is the only thing the chip really has:

| What the chip has | Where | What it does |
|---|---|---|
| **Four line modes** | `0x804D`, bits 1:0 | `0x0` rising edge, `0x1` falling edge, **`0x2` low level**, `0x3` high level. The low-level one (*"Keep high level when idle, and switch to low level when touched"*) is the one its example calls the lowest consumption: the line stays low while a finger is there and the host does not have to ask anything |
| **The scan rate** | `0x8056` | `5 + (byte & 0x0F)` hertzs, that is, **from five to twenty**: it is the only lever that changes what the chip spends scanning |
| **Sleep and wake** | `0x8040 = 0x05` | the chip's sleep command; waking is a pulse of eight milliseconds on the line (`sleep()`/`wakeup()` from the manufacturer) |
| **How many fingers** | `0x804C` | this unit declares two of them (measured on the Paper, 1/11) |
| **The home button** | point list | the manufacturer has a call for the panel's "home button"; it is not used here because **a gesture is a shape of the point stream and not something the chip invents** (docs/50, docs/85) |
| **Its own gestures** | — | the chip has them and **neither M5's driver nor Espressif's read them**; this one does not either (the same reason) |

**And what this project does with it, which is what he was asking for**: the chip is born and stays in **`LOW_LEVEL_QUERY` and ten scans per
second** (`kGt911QuietHz`); when a frame carries a finger, the rate rises **to the one the unit has from the factory** (twenty on this one) and stays there
**five seconds** after the last finger (`kGt911HoldFastMs`), and when the glass goes quiet it goes back to the floor. Switching regime costs one read of
186 bytes and three writes —the configuration, the `checksum` at `0x80FF` and the "fresh" at `0x8100`, which is the sequence of the
manufacturer's `reloadConfig`— and that is why it is done when the regime changes and not on every frame. **The ten and not the five** because the first touch of a
sleeping glass waits for a scan: at five hertzs that is two hundred milliseconds before the chip notices the finger, and one hundred is what a page that
takes half a second to draw can hide (docs/50, docs/95).

**And the regime can be disabled from the Input tab** (0.190.107, the owner: *"add to Settings->Input a toggle that says 'Adaptative touch
scan', this option enables or disables the panel's behaviour of lowering the sensitivity and raising it when there is a finger. Leaving the panel at
maximum speed while the device is awake. In the case of lightsleep or deepsleep each mode will configure it as it needs (low/off)"*).
The *Adaptative touch scan* switch (`cfg.touch_adaptive`, `touchscan` in the NVS) on is what has been there since 0.190.105; off, the
controller **stays at the unit's rate** while the board is awake and only goes down when it has to sleep. **And who commands in sleep is sleep**,
not the switch: a deep sleep that listens for a finger puts the glass on the floor (`quiet_now`) before arming the line —because what has to happen is
that it falls, not that it falls precisely—, and one that does not listen for it **puts it fully to sleep**; on return, the person's regime is put back
(docs/30, docs/50, docs/60).

**And the sleep floor was not a guard regime** (0.192.28, the owner: *"Do the system's drop-down panels stop working on coming back
from sleep? ... I am sure you lower the rate and do not raise it again on waking. Because if I press buttons it does work ... it does let me
swipe sideways and change the grid page"*). What the paragraph above said was true for half a truth: `quiet_now` lowered the chip to
ten scans per second before **any** sleep, and **no path raised it again**. With the glass's light on it was not noticeable, because
`set_brisk` (and `settle`, which is the one that writes the byte) bring back the light's rate; with the light off —which is how *Sleep* is pressed at night— the
adaptive `settle` only knew how to **go down** (its branch only acts when the rate is already the unit's) and the board stayed scanning at
ten hertzs until a finger raised it. And at ten hertzs one scan every one hundred milliseconds, the first gesture after sleep —a **short rub
on the bar**, which is how a top or bottom panel is opened— falls between two scans and arrives as a tap, while a long sideways rub,
the one that turns the grid page, does fit: exactly what the owner saw, and what a `Reboot` fixed because a
boot reads the chip's rate again. The T5S3 **only goes down to the floor when the board really goes down** (`g_going_deep`), because a
nap comes back at once and the panel has to feel like before on it, and both lines come out in the log (`the panel goes to 10 Hz for the
sleep`, `the panel is back from the sleep at 20 Hz`) (docs/30, docs/50, docs/60, docs/95). *(Half of that fix could not
work and is explained in the next paragraph.)*

**And the half that was supposed to remember it lived in the RAM of an object that sleep takes away** (0.200.19, the owner: *"when it is in sleep and
"Wake on touch" is activated, on return it seems not to work well... does it go back to 20hz?"*). 0.192.28 left a mark (`Gt911::napping_`) that `quiet_now`
set before going down and that the first `settle` read on return. **A deep sleep is a boot**: the board restarts, the driver is born new and
the mark is always false, that is, the branch never ran; and with the glass's light off —which is how *Sleep* is pressed at night— the
adaptive `settle` raised nothing either, because its branch only goes down when the rate is already the unit's. The result was what the owner
saw: **with "Wake on touch" on, the board came back to ten scans per second and stayed there**.

Now what decides the rate is `probe`, and it asks the chip: **`esp_sleep_get_wakeup_cause()`** says whether this boot comes from a sleep, and
then the panel starts at the **ceiling of its table (twenty hertzs)** with the five seconds of the *burst*, because the first gesture after
sleeping is exactly the one a person expects to happen quickly. `settle` is **a single policy** and has three things: the glass's light, the
*burst* of a finger or a wake, and the floor of a glass nobody is looking at. And the rate has **a single voice**: the read of a finger no longer writes the
byte on its own —it only moves the *burst* clock and asks `settle`—, because two writers of the same byte made the chip go up and down on
every frame of the same contact and every write is a read of 186 bytes and three more (docs/50, docs/95).

**And the light sleep listens for the finger, which it did not before** (0.200.19): `Esp32Power::sleep` armed `arm_the_doors` for **both** sleeps, and the
deep ones' doors (`ext0`/`ext1`) arm nothing in a light sleep; what listens to a GPIO in a nap is `gpio_wakeup_enable`, which is what
`open_the_nap_doors` does —and `nap()` did use it and this path did not—. So a `sleep light` with "Wake on touch" was left with the
timer and the cable, and the finger did not bring it back. Now the light sleep opens the nap's doors (and closes them again on the way out, which is
what restores the falling edge of the glass's pin), and if they cannot be opened it falls back to the usual path (docs/50, docs/60).


**And the worst was further down: the row that decides who receives the finger was the view's** (0.192.32, the owner: *"IT IS THE CODE THAT DOES NOT REACT...
check how they are after coming back from sleep. a thousand bucks they are not there"*). The short rub that opens a panel did not arrive because the touch asked
**the app's view** (`ui::canvas().y`) which rows were the bar's, and with an app's whole glass —offset zero— every finger in
the first forty-eight rows was the page's: the owner's log said `the contact at 286,6 is the page's` over and over and no
gesture carried `on the bar`, which is what `panel::poll` looks at. Now the row that decides is **the glass's** (`bar::visible()` and `bar::height()`,
and `display::height() - bar::strip_rows()` for the strip), the contact's line says what it counted with (`bar 1 of 48 rows, view at 48`) and a
whole glass has the way back: going down from the first rows brings the bar back and opens the top card, and going up from the last ones opens
the bottom one (docs/30, docs/46 D1, docs/50).

**And the log said `outside the glass of 0x0`** (0.192.33, the owner: *"WHY THE FUCK NOT THE SYSTEM BARS? and why only after
the Sleep? WHAT DO YOU DO DIFFERENTLY AT BOOT DAMN?"*, and right after *"the log is different from before sleeping"* — and he was absolutely right—). A deep sleep leaves the
glass controller **asleep** and holds its reset, and the return makes the reset pulse before anything else (`hold_the_power`); the GT911, when
its configuration is asked for right after, has not loaded it yet at `0x8047` and **the read returns one hundred and eighty-six zeros**: the driver was
left with a **`0×0`** glass and the profile's line —the one that on a cold boot says `config 66, 540x960`— said `0x0`. With a frame of
zero, `orientation::turn` **refuses every finger**, that is, the bar's flag and the strip's are never set and **every contact in the
first forty-eight rows was the page's**: both cards dead, the pages working, and nothing in the log saying so. Three
repairs, from the deep to the outer: the driver **asks for the configuration up to five times** (twenty milliseconds between one and the other) and a
size of zero does not count; if it does not arrive, it stays with what the unit has from the factory and says so in the profile; **the kernel does not depend on the
chip's number** (a frame of zero is the page turned backwards, `turn_frame`); and **both cards ask for the glass row where the finger
fell** (`Gesture::glass_y`, taken before removing the view's offset) instead of the flag that the frame's turn concluded, that is,
neither a view nor a chip can leave the system bars without fingers (docs/30, docs/50, docs/95).

**And the panel runs at the pace of the light** (0.190.119, the owner: *"The touch works by interrupt, right? why does it take so long to
respond? it looks like polling"*). The
GT911's line **is indeed an interrupt** and the ISR only raises a flag (the bus is not touched from an interrupt), but what gave the
*polling* impression was the chip: this unit scans the glass at **ten hertzs** —its own configuration said so at boot, `10 Hz quiet, 10 Hz
awake`— and the floor the driver put on it was the same number, that is, the five-second *burst* after a finger **had nothing to raise**:
one frame every one hundred milliseconds and a tap that needs **two** (the down and the up) are two hundred milliseconds before a page knows
anything. Now `Gt911::set_brisk` puts the chip at **twenty hertzs** while the glass's light is on (`led::glass_is_lit`: backlight, switch
on, level different from zero and the dim has not turned it off) and puts it back on the floor when the light goes off; the touch asks it on every turn and the driver
only writes to the chip when the regime changes. **And the edge wakes the kernel**: the ISR pushes a `pal::kEventTouch` there with
`IQueue::push_from_isr` (`xQueueSendFromISR` on the ESP32), so that the turn does not wait its ten milliseconds —nor the forty of a
nap— to look at the glass; the frame is still read from the turn and not from the interrupt (docs/30, docs/50, docs/95).

**And the interrupt claimed to be in IRAM and was not** (0.190.206, the owner, after the second `Interrupt wdt timeout`: *"Do not touch the interrupt!
find out why it fails"*). `on_the_line` was `IRAM_ATTR` with this comment next to it —*"an interrupt can arrive while the flash is being read"*— and
**three of its four calls were to the flash**: the `pal::system()` accessor (0x4010526c), `queue()` (0x4022cd80) and the virtual `push_from_isr`
with its thunk (0x40104a0c and 0x40104a70). With the flash cache off —a session page, a font, a drawing— a call to the
flash **does not wait**: it executes whatever is there, and the chip goes into a loop inside an interrupt that the interrupt watchdog kills. The window is
small (between `vTaskSuspendAll` and `esp_intr_noniram_disable`, `spi_flash/cache_utils.c`) but a finger that falls in it finds it, and that is why the
crash was reproducible by touching the glass and not constant.

**What has been done is not to remove the push, it is to make it true**: `pal::wake_the_kernel_from_isr()` is a free function —no virtual method table
on the way— that calls a **non-virtual** method of `EspSystem` (`wake_an_isr_here`, also `IRAM_ATTR`) and that pushes `kEventTouch` to the queue; behind it
only `xQueueSendFromISR`, `xTaskGetSchedulerState` and `_frxt_setup_switch` are left, which this IDF already has in IRAM, and `memset`, which is in the ROM.
`push_from_isr` still exists for the emulator platform and for anyone who is not an interrupt, but the ISR no longer calls it. And the line raises the
flag and pushes **once per frame**: the chip lowers it once per scan and the frame is read by the turn, that is, a second edge before
the turn reads the first has nothing to say. The interrupt is shared level 1 (`gpio_install_isr_service(0)` → `ESP_INTR_FLAG_SHARED` →
`LEVEL1`), which is the condition for `portYIELD_FROM_ISR` to be legal; and the handover is asked for only if the scheduler can take it, because the
write's window has it suspended. **Checked on the Paper's binary** with `nm`/`objdump`: `on_the_line` 0x40088ed0 → `wake_the_kernel_from_isr`
0x400817d8 → `wake_an_isr_here` 0x40081760 → `xQueueGenericSendFromISR` 0x40097244 / `xTaskGetSchedulerState` 0x40098938 / `_frxt_setup_switch`
0x400997fc, all inside IRAM (0x40080404–0x4009e77c), and `memset` 0x4000c44c in the ROM (docs/50, docs/95).

**And what a drawing costs is asked to the board, with `panel bench`** (0.190.123, the owner: *"More little things for the eink screen! I want you to make that
60hz thing possible"*). This panel's waveform —the TC2 that the build carries compiled— has **twenty-two phases for `du`** and **thirty-eight for `gc16`** at
ambient temperature, and a phase costs about twelve and a half milliseconds on a full screen: so the fastest mode this glass has is ~275 ms and
there is no parameter that lowers it, because what moves is the ink. The manufacturer's example's 60 fps (`epd_60fps_probe`) **are not this path**:
it is its own video driver, I80 + DMA, that **skips the LUT** and sends two bits per pixel with pulse counters per pixel (its own README says
it is for refresh and ghosting experiments). To stop discussing it from memory, `panel bench` draws three areas (the whole glass —960×540, and not
the 540×960 page, which was the first mistake— a strip of forty-eight rows and a cell of 120×80) with the three qualities, discards the first
drawing of each combination and gives the average of three with the ceiling of images per second. **The measurement drawing has to have a real change**:
`ISurface::paint_for_the_count` follows the same path as a drawing —voltages up, waveform, voltages down— but **flips the framebuffer's area**
before and flips it again on the next call, because the first version measured an area that was already painted and epdiy answered **1 ms** (the `diff`, not
any drawing: the owner saw it with a thousand images per second on a strip). The number of calls per combination is **even**, so the image ends where
it was (docs/50, docs/95).

**And the number that changed what the UI does is that the area does not count** (0.190.141): the same bench session, with the bus at twenty-four and the
hot voltages, gives **448 ms** for the page, **456** for the strip of forty-eight rows and **456** for the 120 × 80 cell with `gl16`
—and 383, 383 and 393 with `gc16`—. That is, drawing a cell costs the same as drawing the whole glass, because epdiy always sends the 540 rows and the
ones that have not changed go there in white. So **what a UI saves on this glass is the number of drawings and not the size of the boxes**, and that is
what the turn's damage joiner does: see *damage control* (docs/50, docs/95).

**And epdiy's eight tables can be chosen by name** (0.190.135, the owner: *"could you add all the waveforms? I want to try them"*). `builtin_waveforms.c`
of the library includes **every table it carries** —the two of our panel (`ed047tc1` and `ed047tc2`) and the six of its other glasses (`ed060sc4`,
`ed060sct`, `ed060xc3`, `ed097oc4`, `ed097tc2`, `ed133ut2`)—, that is, they are all in the binary and what was missing was the name to choose one. `panel wave`
lists them with an asterisk on the one present, and `panel wave <nom>` changes the state's pointer. **The six that are not this panel's are not there for
quality**: they are from six, nine and thirteen inch glasses and what they will do is draw with the waveform of another ink —they are tried to understand the
greys, not to stay with them—, and a table that does not have the requested mode says so on the drawing's line (`with an error`), it does not hang (docs/50, docs/95).

**And the waveform can be changed hot, and this board has two** (0.190.134, the owner: *"can you change `epdiy_ED047TC2.h` and if we try the
C1? The colours on the C2 do not seem totally correct... the 2, 4 and 8 colours look fine, but the 16 not so much"*). The build carries compiled the
two tables of the panel, and what decides which one is used is **a pointer of epdiy's state** (`state->waveform`), that is,
`panel wave tc1|tc2` changes them **without restarting** and the next drawing consults the new one. And they are not the same table: the **C2** has **seven
temperature ranges** (3 °C each, from 0 to 48) and **three modes** —`du`, `gc16` and `gl16`—, while the **C1** has **a single range (20-30 °C)** and
**five modes**: the three from before plus `MODE_EPDIY_WHITE_TO_GL16` (0x10) and `MODE_EPDIY_BLACK_TO_GL16` (0x11), which are the counts that start
from a white paper or from a black paper and that the other table does not carry. **The C1's sixteen-grey mode is what our old driver called
that** ("fifteen pushes in which each level gets towards black while it needs to, and only for a pixel that comes from white"); if the C2's greys
do not come out, the candidate is this one, and it asks for a white clean before the matrix (docs/50, docs/95).
**And the C1 has been tried and left**: 0.190.284 booted with the manufacturer's examples table (`ED047TC1` with
`EPD_BUILTIN_WAVEFORM`) and 0.190.286 goes back to the C2 (the owner: *"leave the C2 at the end"*). Both are in the binary and what decides
which one is drawn is a pointer of epdiy's state: `panel wave tc1|tc2` changes them hot, and the boot's log says which one is there
("the waveform is the …"). The milliseconds of `panel bench` above are the C2's, which is the one that stays.

**And the temperature with which the range is chosen was a constant** (1.0.12, the owner: *"is the temperature range manual?"*). The C2's table
has **seven ranges of three degrees from 0 to 48 °C**, and epdiy chooses **one on every drawing** (`epd_hl_update_area(..., temperature, area)`); what
was happening is that the board we gave it —`epd_board_v7`— always answers **twenty degrees** (`epd_board_ambient_temperature()` is
`return 20;`, in our `lib/epdiy` and in LilyGO's), that is, the range never changed and a board in winter or in the sun was drawn with
the office's. Now the panel asks **the thermometer this board does have**: the cell's BQ27220 `Temperature()` (0x06, tenths of
kelvin), which is the number the manufacturer itself prints (`getTemperature() / 10.0` in its example). It is read **at most every ten seconds**
—a drawing of five milliseconds must not pay an I2C transaction to say the same— and it is said in the log
when it is known (`the waveform is chosen for …`). **It is a proxy and not the glass**: the panel's thermometer is not there, the cell is on the
same board and does not move with what the processor does (the chip's internal sensor does), and `panel temp <c>` has one set by hand to
compare two ranges on the same image; `panel temp auto` puts it back to the cell. If the gauge does not answer, the usual twenty stays and
the prompt says so (docs/50, docs/95).

**And the frame cannot be cut with epdiy's pipeline** (0.190.126, the owner tried `panel bands on` and the board hung on a *task watchdog*). The
idea was good and this house's driver did it before epdiy —finishing the frame at the last dirty row, which is what makes a strip of forty-eight
rows cost forty-eight rows and not five hundred and forty—, but epdiy's render is not a row loop: they are **two preparation tasks** that
split the lines into two queues of thirty-two, an ISR that consumes them and a DMA that asks for them, and the frame starts when line **sixty-three**
is already prepared so that the DMA has a reserve. With a frame of ninety-six rows, the margin left after the trigger is thirty-three, the ISR
runs out of queue (`EPD_DRAW_EMPTY_LINE_QUEUE`, 0x400 → `line buffer underrun occurred!`) and `epd_prep` never returns: the task watchdog kills the
board. **The switch has been removed from the kernel** instead of leaving it hung there; if it comes back, it is with a scaled trigger and with the board at hand (docs/50,
docs/95).

**And the dim's black goes through the accountant of what has been drawn** (0.190.122, the owner: *"I do not see the backlight recover on touching the screen again...
does it take a long time to turn on for some reason? does information about the backlight's off and on appear in the log?"*). Turning it off drew the black **from
behind** —`fill` and `show` bare— and left `g_shown` saying the previous level, that is, when the finger came back `paint` saw the same colour it thought was
there, saw nothing to do and **turned nothing on**; the light came back when something else in the system set the dirty flag, and that is the "it takes a long
time". Now the black is a `paint(0, 0, 0)`, which records what it has drawn, and the three transitions are said in the log as **marks** (the level does not filter
them): `[I][LED] the glass's light is out: 60 s with nobody on the board`, `… is back at 42: a finger on the glass` and `… is back at 42: the board
is in use again` (the last one when what undoes it is a key or a console byte, which also move the quietness) (docs/30, docs/50, docs/75).

**And the finger that has asked for sleep is not a finger that wakes the board** (0.190.121, the owner: *"When activating the sleep with the touch connected (settings->battery),
the device wakes up at once. Did something similar happen with the m5paper, do you remember?"* — and yes: it was the same, and on the Paper it was already solved since
0.190.16). This board's deep sleep is armed with `ext1` and **`ANY_LOW`**: the question is not "is there a finger" but "**is any of these lines low
right now**", and the finger that has just pressed the switch —or the frame the controller has not delivered yet, or the line that `LOW_LEVEL_QUERY` leaves
low while the contact lasts— make the chip come back before it has gone to sleep, over and over. What clears the line is **reading the frame and
giving it its status back** (`flush`, the `0x814E` at zero from M5Unified #91) and what says whether it is high already is the pin, that is, the arming is a **loop**: release,
look, and if the finger is still there wait ten more milliseconds, with the same one-second cap as the Paper (`kTouchReleaseMostMs`). If it does not go up, the
touch **is not a door of this sleep** and the log says so: better to come back by the clock and by the key than not to sleep at all. And since `ANY_LOW` holds for
all three lines, the other two are also looked at before arming: a clock that has not released its interrupt yet and a BOOT that is already
pressed are open doors and are said with their pin (docs/50, docs/60, docs/95).

**And the `Wake on touch` switch in the Battery tab has work on this board** (0.190.105). On means the controller
stays awake, in its lowest-consumption regime, during the whole deep sleep, and that its line (GPIO3) is a door: **a finger on the glass
brings the board back**. Off means **the controller sleeps with the chip** (`writeCommand(0x05)`) and that the board only comes back by the clock;
with no alarm in the queue, then, there is no way back and the system does not even offer the descent (`can_deep_sleep()`). And the line is
cleaned before arming it: a controller with an untaken frame has it low, and a sleep armed on "this line low" would come back at
once, over and over (docs/30, docs/60).

### The board's numbers: the chip's RNG, and why the radio or the ADC is needed (0.174.8)

**What Espressif says, and it is half true.** The IDF header of `esp_random()` that this build links
(`esp_hw_support/include/esp_random.h`) says, literally: *"If Wi-Fi or Bluetooth are enabled, this function returns
true random numbers"*, and in any other case it sends you to the "Random Number Generation" chapter of the guide. The reason
is in the chip and not in the documentation: in this family —the lifelong ESP32, the Paper's and the ATOM's— **the random
number has no register of its own**: it is read from the **Wi-Fi peripheral's** register, `WDEV_RND_REG`
(`soc/esp32/include/soc/wdev_reg.h`, `0x60035144`, "hardware random number generator"), and what stirs it is the
**radiofrequency noise** of the radio stage. With the radio off the register does not refresh and `esp_random()`
can return **the same number over and over** —which is exactly the worst possible case for a seed: not
a bad seed, but a constant seed.

**And the same IDF carries the answer for a system that does not want the radio on**: `bootloader_random_enable()`
(`bootloader_support/include/bootloader_random.h`), which the header describes as *"Enable an entropy source for RNG if RF
is disabled"* and which, in its words, mixes internal noise from the **ADC (SAR)** into the generator; it also says that
**it can be used from the application's code, at the very beginning**, and that it must be undone with
`bootloader_random_disable()` **before the RF, the ADC or the I2S are initialised**.

That is why the band (`lib/pal_esp32/src/pal_esp32.cpp`) does **a one-microsecond window at boot**, inside
`pal::init()` and before anything else of the board:

1. `bootloader_random_enable()`,
2. `esp_fill_random()` of **eight bytes**,
3. `bootloader_random_disable()`,

and the result is mixed with `esp_timer_get_time()` —two boots of the same board are two different moments— and
goes to its own **xorshift32**, which is what `ISystem::random()` answers. The stirring is not decoration: if the chip
repeated a number, what the band answers **does not** repeat it (`docs/20`). The window goes in `pal::init()` and not in the
first call of `random()` precisely because the documentation orders that the ADC must not be initialised when the entropy
source is on, and on the Paper **the battery indicator is an ADC** (GPIO35, see the fact sheet): the first battery reading
arrives later and has nothing to do with it.

**And with the radio on the number is the chip's** (0.178.6): `esp_random()` is real **while the Wi-Fi or the Bluetooth
are on**, because the entropy is the RF stage's noise, and what the band answers is this number and not the
xorshift when the driver says the radio is on (`radio_is_up()`, `esp_wifi_get_mode()` different from
`WIFI_MODE_NULL`). Every word from the chip **also stirs the stirrer's state**, that is, the sequence it answers
when the radio is turned off again is not the one seeded at boot. With the radio off, the usual xorshift.
It is worth saying what it is and what it is not: with the radio on the words are unpredictable and good for a game, a colour or
a salt; they are **not** a cryptographic source (there is no entropy estimation or source health) and for real keys
you would need a certified TRNG or the chip's generator read with a DRBG on top.

**And the last word the board has said stays in the RTC memory** (0.178.8): `RTC_NOINIT_ATTR` puts a block of
sixteen bytes there —a magic, the state, a boot counter and a checksum— and each boot's seed is stirred with
it, that is, **two runs of the same board cannot share a sequence even if the entropy source
answers the same twice**, which is the failure this block exists to close. It is the same memory as the
`/rtc` file (`docs/70`), written **without touching the flash** —which would wear out with one write per boot— and
invisible to the apps, because it is the band's and not a file on the disk. **What survives and what does not, plainly**:
it survives a restart, a panic and a deep sleep; it does **not** survive removing the power, and then the boot starts
again with the ADC's noise and the clock, which is exactly the case the window exists for. **On the Paper, the RTC that carries a battery is the BM8563 and that one only keeps the time**:
the coin cell feeds the clock and not the chip's RTC domain, and that is why the block is not inside it. A block that survived the power would mean NVS or a flash page
—which wear out— or a ferroelectric memory like the ATOM's, and it has not been done: what must be protected is that two
boots do not resemble each other, and for that what is there is enough.

**What is not done**: the radio is not turned on **only** to have numbers. It costs tens of milliseconds and milliamps, and
this system turns the Wi-Fi off when it has no work (docs/75); the ADC does the seed's work in one microsecond. But when the
radio is already on for something else, it costs nothing to ask it. **And a seed cannot be fixed on a board**:
`set_random_seed()` is a no-op in the ESP32 band, because a firmware that can make its sequences repeat is a
firmware whose keys can be guessed (docs/20).

### The bus must let the chip hold the clock (measured on 1/11)

An I2C chip can **hold the clock line low** while it thinks, and that is
clock stretching: the master has to wait and cannot count it as a failure. This IDF's driver
(**v4.4.6**, the one the build links; `tools/sdk/versions.txt` of the framework package says so) puts a default ceiling on it at `i2c_ll_cal_bus_clk`:

```c
clk_cal->tout = half_cycle * 20;   // ten bus cycles
```

At 100 kHz and 80 MHz of APB that is **8 000 cycles = 100 µs**. The SHT30, with clock stretching and
medium repeatability, holds the clock for up to **6 ms**: fifty times more. The consequence, on the board:

```
i2c: read of 44 failed (ESP_ERR_TIMEOUT)
  env  no
```

and, on top of that, the driver **resets the whole bus** when that happens (`i2c_hw_fsm_reset`), which is
why the rest of the I2C chips (the clock, the FRAM) kept working and the sensor was nowhere. 0.10.1 sets the ceiling to the
**register's maximum**, `0xFFFFF` cycles = **13.1 ms at 80 MHz**, with `i2c_set_timeout()` **after**
`i2c_param_config()` (which is what writes the ten-cycle ceiling). Two notes this leaves tied:

- **medium repeatability is what fits**: the high one is **15 ms** and would not pass the
  ceiling; that is why the driver asks for `0x2C 0x0D` and not `0x2C 0x06` (docs/50, `esp32/sht30.h`);
- **the ceiling survives a bus reset**: `i2c_hw_fsm_reset` saves and rewrites the
  timeout, that is, a timeout does not leave it low forever.

**Checked on the board on 1/11 with 0.10.1**: `caps` says `env yes` and `env.read()` gives
`21.1 C 63.5 %` twice in a row, with no `i2c:` line in the log (docs/95, E-5).


### The CS does not stay low without the bus locked (measured on 1/11)

The panel is not just any device on the board's bus: its frame is **a prefix and
its word with the CS low between the two**, and the controller wants to look at the BUSY line in between. With
`spi_device_transmit()` that is done with `SPI_TRANS_CS_KEEP_ACTIVE`, and the IDF **refuses it** if the
device has not locked the bus before (`spi_master.c` of v4.4.6, inside `spi_device_queue_trans`):

```c
/* Even when using interrupt transfer, the CS can only be kept activated if the bus has been
 * acquired with `spi_device_acquire_bus()` first. */
if (host->device_acquiring_lock != handle && (trans_desc->flags & SPI_TRANS_CS_KEEP_ACTIVE)) {
    return ESP_ERR_INVALID_ARG;
}
```

The consequence on the board is a line that misleads, because it talks about the bus and not about what happens:

```
panel: SYS_RUN did not go out: bus refused the prefix (busy reads 1) (no panel)
```

The `busy reads 1` is the good half of the news —the panel is there— and the `refused the prefix` is
`ESP_ERR_INVALID_ARG` because of the rule above. The driver now does the same as the SD card's:
`spi_device_acquire_bus(handle, portMAX_DELAY)` before the first transaction that has to leave the CS
low, and `spi_device_release_bus()` when the frame is over. Three more things the board taught
the same day:

- **the panel's rail wants a second, and only the cold pays it** (0.190.22): `M5EPD::begin` turns on GPIO23 and
  waits **1000 ms** before the first word. With 100 ms the BUSY line still reads low and the handshake gives
  up at `SYS_RUN` (`M5EPD_Driver::begin` presses no reset: its `rst` is `-1` in series). **And a
  panel that is already hot does not pay it again**: `It8951::begin` asks the BUSY line before
  `power_on()`; if it is high, it arms the controller without cycling the rail, and the twenty words of `GetDeviceInfo`
  are the ones that refuse an `ffff`. The second is only paid by a cold glass —the battery, the `poweroff`—; a
  restart or a wake that has kept the rail saves the second (docs/60);
- **a single data preamble per frame, and then the bytes as they are**: the manufacturer puts a
  `0x0000` in front of each word (`write32(0x0000FFFF)` in `Clear()`), but **raises the CS every pair of
  words** and the controller resynchronises on that edge. With the CS held for the whole row —which is what
  this driver does— a second preamble is read as two more pixels, the row overflows the next one and
  the page comes out **skewed** (measured on the board on 1/11, docs/95 E-7). Inside a frame: one `0x0000` and
  the stream of bytes of the surface, with nothing in between, in spans of up to 2000 bytes (the bus's
  ceiling is 4000);
- **every step says its name**: the four ways of failing the handshake (busy low, bus that does not
  lock, write refused, read that does not return) give four different lines, because guessing
  between them costs a flash each time.

**And the register addresses are sums, not numbers.** The manufacturer's `utility/IT8951_Defines.h` writes them as
`IT8951_MCSR_BASE_ADDR + 0x0008` and `IT8951_DISPLAY_REG_BASE + 0x0224`, and that gives
**`LISAR` at 0x0208 (low word) and 0x020A (high word)** and **`LUTAFSR` at 0x1224**. Writing `0x0200` there —which
is `IT8951_MCSR`, a status register of the memory converter— leaves the image at the controller's default
address while `DPY_AREA` draws another one, and a **skewed** page comes out on the glass
(measured on the board on 1/11, docs/95 E-7).


### The buffer is the system's, and the app draws on its view (1/11)

The glass has **a single buffer** and it is the system's: the driver's (`It8951::image_`, 253 KB in the PSRAM).
An app **does not reach it**: it draws on **its own canvas** (`kernel/ui.h`) that the system makes for it when it
boots, and `ui.present` is what composites the rectangle that has changed onto the system's buffer and
asks for the drawing. Three things this gives, and none is ceremony:

- **the system can own the glass** without any app knowing: a rotation, the bar or a
  second view are changes in a single place;
- **an app cannot push another off the glass** by accident, because it does not touch the memory that is drawn;
- **`ui.resize` and the rotation go through the same hole**: the system makes the canvas again, white, and
  tells the app with `on_resize(width, height)`, which is the one that knows what had to go there. `ui.rotation(n)` does
  the three things at once —the glass, the bar and the fingers— with the same value (docs/50, "The page is
  turned in software…") and the fingers' conversion is in `touch.cpp`.

### The drivers' log, and what is counted (1/11)

**A driver does not write loose sentences to the console.** It formats the line with `hal::logf(level, tag, fmt,
...)` —`[I][PANEL] 540x960 turned 270 (glass 960x540), …`— and leaves it to a *sink* that the kernel installs:
that way a driver's line and the kernel's are the same thing in the same ring, and the
driver does not have to know that the kernel exists (docs/30, docs/85). Before 0.20.0 they were **thirty-eight
`printf`** with the prefix written by hand inside the text; now the level letter and the tag are put by the
format, and a line that does not carry a tag does not compile.

**And the ring has a threshold** (0.190.89, the owner: *"Add "Log level" to Settings->System With the log levels, by default Debug (like the
log command)"*). `debug`, `info`, `warn` or `error`, and **the filter is at the log's single door** —the function that receives the line before the
ring—, that is, the same place looks at it for a driver, for `log_printf` and for a sentence: the level is the second byte of the
line (`[D]`, `[I]`, `[W]`, `[E]`), which is the form the format gives to everything this system writes, and a line that does not have this
form is a `log_say` sentence and always passes, because a sentence is an answer to a person and not a trace. **The serial one is `debug`**,
which is what the system has always done; the threshold is stored (`cfg loglevel`, NVS) and applied at boot, and the boot's line says it next to
the keyboard (`… keyboard qwerty, log debug, boot boot …`), because a board with the log silenced must not look the same as one with
nothing to say (docs/30, docs/60).

**And what is counted at the door** (docs/30). The review is this, and it is what says which row of `stats`
pays for each thing:

| Device | Call | Counted in |
|---|---|---|
| `IStorage` | `stat`, `list`, `space`, and open/read/write/seek/close/delete/rename | **one row per unit and door**: `flash.read`, `sd.read`, `nvs.write`, `rtc.stat`, `fram.list`… |
| `ISurface` | `flush` | `glass.flush` (all the drawings) |
| | `flush` of a mode that cleans (`gc16`, `gl16`, `glr16`, `gld16`) | `glass.gc16` (the slow ones, the ones that remove the ghost) |
| | `idle` | `glass.idle` |
| | `set_rotation` | `glass.flush` — a turn makes the image again and sends the whole page |
| `ITouch` | `read` | `touch.read` |
| `IClock` | `epoch_ms` | `clock.now` |
| | `monotonic_ms` | `clock.mono` — **it is also the chip**, and the button, the light and the radio ask it every turn |
| | `arm_wake`, `disarm_wake`, `last_wake` | `clock.wake` |
| `IInput` | `pressed`, `held_ms`, once per turn | `keys.read` |
| `ILed` | `fill`, `pixel`, `show` | `led.show` |
| `IImu` | `read` | `imu.read` |
| `ISensor` | `read` | `env.read` |
| `IPower` | `battery` / `sleep` / `set_cpu_mhz` | `power.battery` / `power.sleep` / `power.cpu` |
| `IKeyValue` | `get`, `set` (and the `erase`) | `kv.get`, `kv.set` |
| **The PSRAM** | a block asked for or given back (`pal::extra_memory`) | `psram.alloc`, `psram.free` |
| **The kernel** | a whole turn | `kernel.loop` |
| **The interpreter** | one turn of an app, and what of it goes in the app's code | `lua.run`, `lua.own`, `lua.call` |
| `INet` | scan, connection, saving and forgetting the network | `net.wifi` |
| | a page | `net.http` |
| | the time | `net.ntp` |
| `IBluetooth` | turning the stack on, by either of the two doors (`start`, `host_on`) | `radio.up` |
| | a scan | `radio.scan` |
| | binding to a device (`pair`, and `reconnect` of a known one) | `radio.pair` |
| | a key sent (`tap`) | `radio.tap` |
| **The kernel** | opening an app: the interpreter and the first turn | `app.start` |

**What is not counted, and why**: `count()`, `width()`, `height()`, `caps()`, `rotation()`,
`max_value()`, `face`/`spot`/`kind`/`group`, `last_error()`, `wifi_state()` and `prov_provisioned()` are
fields in the driver's or the board's memory, not trips to the hardware: counting them would fill the table with
rows that always cost zero and would hide the ones that do not. The radio is the same with `state_word()`, `name()`,
`host_connected()` and `host_is_up()`, which are questions to the stack's memory.

**And a row that is only there if the board can do it** (0.190.199): `radio.up` does not appear on a board without Bluetooth in the build, and
`radio.scan`/`radio.pair` do not appear on one that does not act as a host. A zero that means "this board does not have it" and a zero that means
"it has never been done" cannot be written the same, and `available()` is the door that separates them.

The panel's driver does not count its calls one by one: the count is carried by the kernel, which is the one that knows
whose call it is and which has to be able to show it with `stats` (docs/75).

**And the `idle()` that did not tell the truth** (1/11, 0.19.2): the controller **does not mark itself busy at the same
instant** it receives the drawing command, and a question asked one millisecond later read zero with the
page still to start. Two consequences, both bad: an app that measured said "0 ms", and
a `present` of two qualities could send the second drawing on top of a first that had not started. The
driver now stores **when the drawing was asked for** and does not say it is finished until **20 ms** have passed
(`kEngineStartMs`), which is a **guard and not a measurement** —nobody has timed how long the engine takes to
mark itself busy, and the number can only make the answer later, never earlier—. It shows the same in `idle()`
and in the wait of the previous drawing, because both ask the same question.

**And something the glass has said and the data sheet does not** (measured on the board on 1/11, docs/95
E-7): with the four-bit image, **`du` draws but does not clean** and **`du4` and `a2` drew nothing** —the
`present` answered `true` and the glass stayed the same—. That is why the path used is **drawing with
`du` and erasing with `gc16` on the same region**: the white comes back clean and it only costs the region.

The canvas is **4 bits per pixel with the same packing as the glass** (one byte for two pixels, the left one in the high nibble), that is,
compositing is one copy per row and not half a million pixels one by one:
that is what the `blit` the HAL added to `ISurface` does (docs/50).

### Damage control: what has been touched, and at what quality (1/11)

Every drawing of an app leaves a note: **the region and the quality it wants** (`du`, `gc16`, whichever
one). The system keeps up to **eight**, joins the ones of the same mode that touch (within two pixels) and,
when `ui.present` arrives, draws **one region per mode**. Three numbers this fixes:

- **a page of a single mode is a single drawing**, and a small change (a clock's digit) is a region
  of 20 × 30 pixels and not the whole page;
- **an app that draws more than eight regions** before presenting them sees them turned into a single one
  with the strongest quality of those present, and it can know it with `ui.damage()` before paying for it. **The
  `gc16` that used to be there** (up to 0.179.4) made every page of more than eight widgets turn into the
  drawing the flash does without anyone having asked for it; now the one that decides is `present` (see below).
  **And that big region includes the piece that has just arrived**: the first version assumed the new piece
  already fell inside what was there and threw it away when that was not true, that is, eight pieces at the top and
  one at the bottom were drawn as one region of 430 rows and the bottom one was left undrawn (found by the
  native suite on 1/11: it expected 510);
- **the coordinates are the view's and the glass wants others**: the translation is done **in a single
  place** (`ui.cpp`, inside `paint`), adding the place where the system has put the view and cutting what
  falls outside the panel. A view is not the glass: it can be smaller and be somewhere else.

**The region is stored in whole nibbles and the drawing is exact to the pixel.** One byte carries two pixels, that is,
a region that starts or ends on an odd pixel shares a byte with its neighbour: the region
is rounded out to the whole byte —so the copy is byte by byte and not pixel by pixel— and what is at the
edge is the canvas's own pixel, which is the view's truth. That is why `fill_rect`, in `ui.cpp` **and in the
panel's driver**, writes both ends nibble by nibble: drawing the whole byte drew the neighbour, and the
bar's text —which is a run of rectangles for each character— fattened a column of pixels on
every letter (found by the native suite on 1/11: a rectangle at `x = 101` drew pixel 100).

**And the controller only draws a rectangle that starts at column 0 of its memory** (0.118.7, measured on the
board with the 0.118.6 log): the splash (`0,0 960x540`) and the bar at boot (`0,0 48x540`) went up on the glass, and
**all** the others —the `images` page at `48,0 912x540`, its four widgets at `56,12`, `484,12`, `616,12` and
`876,12`, the bar's clock at `4,104`— the controller **accepted them and drew nothing**: it loaded an image that
was not the one it showed and the previous page came back on the glass. A rectangle with `x ≠ 0` does not cover the whole row of
the image, and this controller does not walk it. From this version **the load and the drawing always start at column
0** of the glass —the pixels between the edge and the change are paid with the change, and the bar's ones are in the driver's image,
so redrawing them is redrawing the truth—, and **a drawing that cleans cleans the whole glass** when it already covered half the
panel or more (the splash and an app's first page); the ones that only move a number ask for `du` and do not change.

**And that measurement was not clean** (0.179.16): the same boot had a second error, found the next day —the
panel was not selected again after the splash (0.118.9)—, and **all** the drawings after the
first failed whatever their rectangle. **The proof is this board's other project**: PaperOS has been drawing
arbitrary boxes on this same panel for weeks with `LD_IMG_AREA` and `UpdateArea` with the real rectangle and
nothing else (`src/plat/m5epd_hal.cpp`), and the only precaution it takes is **rounding to four** —the x, and the
y when the frame is the panel's, which is our case because this driver turns in software—. From this version
**the area is the change's box and starts where the change is**. It is not a detail: the page is turned 90°, that is,
the glass's x is the page's y, and forcing the left edge meant "from the top of the page to the
change": a cell of the launcher cost a **column of the page** —168 px in the first row and 652 in the last,
against the 107 the cell has (measured on the board on 11/11)—. `panel [edge|box]` says what this glass does and
changes it, and `edge` is the way back without flashing if a drawing never appeared (docs/30).

#### The quality of a `present`: the one of what has changed (0.179.5)

The owner, with the code in front of him: *"Given that all apps start with a clean panel and a clean buffer. Why do
they all refresh with so much quality when it is not needed? always use the suitable mode needed for the buffer changes
that want to be pushed to the eink"*. He was right and the counter was the worst part: **every app asked for `gc16` on every page**, and
`gc16` is the pass that does four flashes, on a glass the system had already washed before leaving the
paper to it. What the system does now:

- **a page is a single drawing** (0.179.5): if what has changed covers half the glass or more, or is four boxes or
  more, it is drawn in one go —the panel draws one box at a time and every pass waits for its ink, that is,
  four boxes are four passes for one page—; **two boxes are two**, because the circle that leaves and the one that
  arrives do not touch and joining them would draw the air in the middle (0.177.4). This also holds for the focus's present
  (`present_each`), which before could draw the whole page in five passes when an app asked for `ui.focus()`
  before the first `present`;
- **and `ui.present(mode)` does not join what does not touch either** (0.179.57): `present_all` is the present with a
  quality for the whole page, and it made a single box with **all** the pending regions —the union of two boxes
  that only share air is a box that also covers what nobody has changed—. On the editor's keyboard that
  was `paint 6,54 534x602` for one letter and the footer line, and now they are two passes of `532x74` and `528x28`. What
  it does join is what touches, with the same two-pixel margin as `damage_add`, and **a page that is owed
  whole is still a single region** (the `gc16` wash, which is one pass and not forty);
- **the quality is the one the ink asks for**: `gl16` —sixteen levels and no flash— and `gc16` when the panel has received
  so many passes that it has a ghost left. The ghost budget is **the one of passes and not the one of boxes**: the
  passes the glass has received since the last wash are counted (`kManyPaints`, 32) and not the rectangles with
  which the page has been drawn, because forty words are one page and forty passes are forty stains;
- **and the turn of a page does not name any mode** (0.189.2, the owner: *"it is a fucking list of white and black text, the list
  will not decide at what quality to draw itself, the elements of the list will do it one by one"*). The turn of a `ui.list` and the
  one of a `ui.icon_grid` said `gl16` and the whole box was drawn with that mode, trampling what each row had
  asked for: the `about`'s list —25 rows of letters— paid **450 ms and no flash per swipe** when its
  ink is two levels. Now the turn names nothing and the system does what the rule already said: **the strongest of the
  qualities the regions have named**, and if none has been named, the one of the ink of what has changed
  (`cleaner_for`: `a2` for text, `gl16` for a few greys, `gc16` for a photograph). **Measured on
  the emulator** (glass of 50 ms, `about`): the turn was `paint 20,312 500x580 mode 3 gl16` and now it is
  `paint 20,312 500x580 mode 7 a2`;
- **and the only thing that remains of the old rule is the danger this panel measured** (0.189.2): a pass
  of two levels **of the whole view** left the engine without an image —`blit 0,48 540x912` and `LUTAFSR` unread
  for 3006 ms, 0.179.64—, that is, damage that is the whole view keeps paying `gl16`
  (`the_damage_is_the_whole_view`). A widget's box is not the view: half a glass of letters goes with `a2`, and that is
  what **must be confirmed on the board** with the `about` list at hand;
- **a quality the app named is respected**: `ui.rect(…, 'gc16')` is the app saying what its ink needs, and a region
  that does not carry one is from a widget drawn with `du`, which is the cheap one and not a promise
  about the panel (`Damage::named`). The `present` with `mode` does not change: what the app says is what goes to the glass;
- **and the present the system makes does not overwrite it either** (0.179.41): the circle that moves, the widget that
  lets go and the value that has changed are drawn with `present_each`, which before wrote its mode on **all** the
  regions. The result on the board was what the owner saw and asked about —*"Why does the editor refresh so much
  and at that quality???"*—: the first touch on the editor page drew its **whole document box**
  (550 of the 912 pixels tall, that is, more than half the glass) with a `gl16` of 450 ms and a flash, on the `du`
  of 120 ms the app had asked for by name. Now a region that has named its quality keeps it, and the one that does not
  carry one receives the present's pass;
- **and the present's pass is `a2` and not `gl16`** (0.179.41): 290 ms against 450, and the two-level waveform
  is the one a circle's ink and a pressed face have. A page a present joins keeps the strongest quality
  the app named, and only takes the present's when the app named none;
- **the wash between two apps counts passes** (0.169.2 and 0.179.5): `cleaner_for` looks at the page's levels and
  the passes budget, and what before counted boxes made every text page reach thirty-two
  and take a `gc16` between app and app. With the pass counter, a text page is washed with `a2` and one
  of greys with `gl16`;
- **the boot's image is the exception the system states** (0.179.5): the splash draws the whole glass and
  its ink has not passed through the page, that is, the first page that covers it is owed **whole and clean**
  (`ui::owe_the_page()`, the same path as when an app brings a view back). Before, this was said by the `gc16`
  that every launcher wrote on the first line of its page; now the system says it, which is the one that knows what is
  on the glass.
- **and the first page of a new page goes to the glass in one pass** (0.190.28, the owner: *"Why does the device_lock app draw item
  by item on the screen? I have also seen it in "Broken App Test""*): `paint_root` sends **one ink pass per box**, and the
  boxes of a page that has just been built never touch —every widget has its hole—, that is, the page of the
  Broken App Test was **eight `gc16` of 470 ms** (3.7 s for a page that comes out at once) and the lock's five. `present()` now
  joins the boxes into a single region **when that is the page's first pass** (`g_updates == 0`, the ink pass counter,
  which goes back to zero every time the page is given or a whole wash goes up on it). The rest of the page's life
  goes on with its boxes: an animation wants to send only what has changed (docs/30, docs/50, docs/95);
  **and only if all the holes are the same ink** (0.190.61, found by the suite on 20/11): joining them takes the strongest
  quality, that is, a photo that asks for `du4` and the text line that asks for `gc16` would have gone up together with the text's mode
  and the photo would have lost its own. Two qualities are two drawings, and that is what `test_two_qualities_are_two_paints` says;
- **and a whole debt is already the wash** (0.190.27): when the system owes the page —a wake by an alarm that raises an
  app, a splash image—, the app's first present draws it **whole and clean** (`present_all(kGc16)`), that is,
  washing the white page at `attach` was paying the same glass twice: in the 19/11 log, `799 ms` of a `gld16` of white
  and right after `782 ms` of the app's `gc16`. It is the same argument `attach_under_a_picture` already used, and what is
  looked at in `stats` is the `boot` of an alarm boot, which must go down by about eight hundred milliseconds (docs/30, docs/95);
- **and the debt is the view and not the page's boxes** (0.179.53): `present_all` joined the damage that was there and
  added none, and a page the system has given white makes the app's `ui.clear(15)` free (0.168.0) — that
  is, the app that brings a view back and has drawn nothing asked for a whole page, found no region and the
  glass kept the panel's card on top. Now the pass that pays the debt marks the whole view with the
  quality it has been given, and the boxes that were there are discarded because the page covers them all.
- **and the debt can be left unpaid to draw on top of it** (0.189.38, the owner: *"that way the splash stays with the
  progress bar that grows while the app loads completely"*): the debt is what pushes the boot's image out, that is,
  an app that wants a progress bar on top of its own splash could not use
  `ui.present()` —it drew the white page on the first step—. `ui::present_over()` composites the page the same way and puts on
  the glass **only the boxes** of what the app has drawn since the last present, with the whole debt still pending
  for the `ui.present()` at the end, which is the one that pays it with `gc16` and shows the app's page whole and clean.

- **and the cover of a control is only the piece it covers, and in the quality the cover was painted with**
  (0.200.76): a clear of the page or the hole of a card asked every buffered control under it for **its whole box**
  in `gl16` (`invalidate_covered`), and the quality was `gl16` even when the page had been cleared in `du`. The
  owner's rule for the game view —*«no permetis refrescs a pantalla completa ni de mes qualitat que 2 colors al
  canvas del joc»*— met exactly that: a canvas of 524 x 500 under a card of 500 x 320 owed the whole view in
  sixteen levels for a corner it had taken, and a `ui.clear(15)` of an app was painted in `gl16` around its
  canvases. Now the damage is the **intersection** of the control with the cover, the control is asked to draw only
  that piece (`invalidate_rect`), and the quality is the one the cover was painted with (`wash`: `du` after a
  `ui.clear(level)` with no mode, `gl16` for the hole of a card, which keeps the wash it always had).

**Measured on the emulator, changing from the home screen to an app**: what was a `gc16` of 540×912 (the wash)
and a `gc16` of the page is now an `a2` of 540×912 and a `gl16` of the page; the launcher's boot with ten
apps goes from twenty `gc16` of two boxes to twenty `gl16` of two boxes, and the `about` page —five boxes— from five
drawings to one.

**The turn is paid once, and not once per region** (0.190.141 and 0.190.142, the owner: *"everything that has been learned has
to be applied to the UI interface, draw the widgets more efficiently"* and, the next day, *"device_lock draws one by one¿? I do not
understand why... other apps do the same, they draw one by one"*). The damage control above assumes that **drawing fewer pixels
costs less**, and in practice that is not so anywhere in this house: the price of a drawing is **the mode's ink**, a wait
from 120 ms (`du`) to 450 ms (`gc16`) that is paid in full even if the box is three pixels, and on the T5S3's panel it does not even
look at the area, because epdiy's render always sends the 540 rows (a strip of 48 rows costs the same
**390 ms** as the whole page; measured, docs/95). That is, six regions of damage are not six sixths of a drawing:
they are **six drawings**.

Measured on the emulator with `--run device_lock`, a single `ui.present('gl16')` made six of them —the two phrases, the three dots and the
padlock—, because `paint_root` draws **region by region** and the ones that do not touch are never joined. Now, before the loop,
**the turn's damage is joined into a single region** with the **strongest** mode of those that enter it: the clean one draws the final
result of the fast one and more, and six `gl16` are drawn `gl16` and not `gc16` (on the emulator, 483 ms against 642). The lock's page
goes from ~3 000 ms to 801. Two things are not joined:

- **when the union would scale a fast one up to `gc16`** (seven eighths of the glass, the usual threshold) **and there are fewer than
  four regions** (`kJoinFrom`): three `du` of 128 ms are fewer than one `gc16` of 414, and joining them would be a loss;
- **when there is an `a2`**, which is the video engine's mode and another way of writing the glass.

And two more things that came out of the tests and not of the head:

- **a union that exceeds eight times the area of what has changed is not made** (0.190.143). A finger on the battery-life cell and the counter
  at the other end are half a glass of union with `du`: in time it is cheaper than two passes and in ink it is not what a person wants to see, because
  it leaves the ghost of a fast pass over half a page. The lock's turn —six boxes, 2.2 times— enters; the cell with the counter
  —23 times— does not;
- **the union's mode is the strongest of the ones that clean, and not the one with the widest range in the table**: `a2` has its own range and is not a wash, that
  is, a strip that asked for `gld16` and a piece that asked for `a2` go up as the one that leaves the glass like the page. It was found by
  `test_bar` with the title strip going up in `a2`.

The retry, the counters and the drawing debt are exactly the ones that were there, because the loop does not change.

**And the log says who asks for each drawing** (0.190.142, the owner: *"what do I have to look for in the log?"*). There are seven doors that end at
`paint_root` —`present`, `page` (the whole page), `over` (the boxes on top of an image), `wash` (the wash on
attaching a view), `attach` (the new view on top of ink that is on the glass), `turn` (the repaint of the pending one) and `due` (the
cursor's blink)— and all of them made the same line. Now `[D][UI] paint x,y wxh mode N <nom> (<porta>)` says the door, and
what has to be counted in the log is `[GLASS] flush`: **one line per real drawing**, against the `paint` lines of the regions.

And one thing the board commands and the code cannot skip: **the controller draws one at a time**. Every
`DPY_AREA` starts a LUT engine, and the manufacturer's driver waits (`CheckAFSR`) for the previous one
to have finished —**and it comes out by clearing the flag**, which is a **write of 1** to `LUTAFSR` (0x1224), and not
just reading it. This was learned on the board (0.118.4): our driver read it and never cleared it, and
a flag that stayed raised left the glass **without any further drawing** —the boot logo
goes up because it is the first drawing of a boot, and after that nothing goes up: the app runs and is not seen—. And **the flag never goes down on its own** (0.118.5, measured on the board with the 0.118.4 log at hand): after
**every** drawing it is up again six seconds later, that is, it is a **latch** the hardware does not clear.
What the manufacturer's code does is **answer it** —a write of 1 to `LUTAFSR`— **before** the drawing, and not
read it afterwards; that is what the driver does now, at the beginning of `flush`. And what it waits for are the two things that do not
lie: the panel's **BUSY line**, which it has at zero while it works, and **the mode's ink time**, which is the
manufacturer's table (docs/95): **120 ms** for `du` and `du4`, **290** for `a2`, **350** for `gl16` and `glr16`,
**450** for `gc16` and `gld16`. The wait can only be longer than the data sheet, never shorter, and it costs one
pin read and a counter. Gaining by it: the page goes up **without any six seconds of waiting** (docs/92 §33). That is why `It8951::flush` waits —with a three-second ceiling— if there is still a
drawing in progress: **the first drawing of a `present` never waits, the second one does**. The alternative was
sending the second on top of the first and the controller ignoring it, which on the glass looks like half a page.

### The modes' names: two are swapped, and "60 Hz" is not this panel's (14/11)

**The names in the table above are M5Stack's, and two of them are swapped with respect to E Ink's data sheet**
(E Ink 800-1101 REV01, "AF 16 Tone Grayscale 5-bit Waveform Flash File Spec", tables 1 and 2; the text is
copied literally in `M5EPD_Driver.h`). E Ink's numbering is: `0 init, 1 du, 2 gc16, 3 gl16, 4 glr16, 5 gld16,
6 A2, 7 du4`, and the sheet's descriptions say:

| Code | E Ink's name | What it does | Time at 85 Hz |
|---|---|---|---|
| 1 | `du` | from any grey to **only white and black**, **very fast and without flash** | 260 ms |
| 6 | **`A2`** | **fast and without flash**, meant for page turns and for **black-and-white animation** | **120 ms** |
| 7 | `du4` | fast like `du` and without flash, **four levels** | 290 ms |

`M5EPD_Driver.h` puts the names the other way round: value **6** it calls `DU4` ("120 ms, fast page flipping") and **7**
`A2` ("290 ms, anti-aliased text") —the descriptions are the other one's—, and M5GFX repeats it. **This project
copied it as it was** (`hal.h`: `kDu4 = 6, kA2 = 7`), that is, what is written here as `du4` is the authentic **A2**
(120 ms, without flash, for black-and-white animation) and what is written here as `a2` is the **DU4** (290 ms).
A growing suspicion: measurement E-7 of 1/11 (docs/95) says that *"`du4` and `a2` drew nothing"* with the
four-bit image —and the A2 **wants** data of 1 or 2 bits per pixel, which is what the controller's FAQ calls mode
1bpp (`UP1SR` bit 2, `BGVR` for background and ink)—. **No name has been changed**: a renaming touches the HAL, half
the tree and all the tests, and what is used today (`du`, mode 1) is correct with both sheets.

**And the "driver that does not flicker by setting the panel to 60 Hz" does not exist for this controller** (the owner
remembered it well, but it was another device): the **IT8951 has no frame rate register accessible to
the host**. The `0x0004` that looks like a "TCON setting" is `I80CPCR` (Intel-80 mode and packed write) and all
the drivers write `0x0001` there; the `0x1000` block the drivers call *"TCon registers"* is the one of the LUT
tables (`LUT0EWHR`, `LUTAFSR`…), and the frequency lives **in the waveform file** (WBF, offset `0x18`, `0x55 = 85 Hz`)
and, at most, in a field of the controller's firmware (`SCCR`) with no published order. The story of 60 Hz is
the **M5PaperS3**'s, which **has no controller**: its ESP32 writes the panel's edge directly, and that is
what this project's own notes say (`OLD/PaperOS/notes/trampes-maquinari.md`). Here there is no software path
for that.

**And the three ways of sending the image, selectable hot** (0.189.66): the controller's mode is one thing and **how
the pixels get there** another, and the driver now has all three with `hal::FlushStyle`:

| style | what it does | what it costs |
|---|---|---|
| `rows` | the usual path: **one SPI transaction per row**, with its prefix and its CS edge | **1 100 µs per row** measured on the board, against the 216 the wire would want |
| `burst` | the rows are joined into spans of **2 000 bytes** that go with **a single prefix and the CS held** until the end of the span | the wire: 800 ns per byte and forty microseconds per span |
| `2bit` | the same as a burst with **half the bytes**: the image goes down to four tones and travels at `IT8951_2BPP` | half the wire —**and on the board only 17 % less**, because the wire is not the bottleneck (docs/95) |

**It is chosen with `panel flush rows|burst|2bit`** and it deliberately does not survive a restart: a style that stays and leaves every
page wrong is a board that has to be flashed again to go back. **What must be watched**: one extra prefix
with the CS held the controller reads as two pixels and **the page slides** (measured on 1/11). The span of 2 000 bytes
**lives in the PSRAM and not in the DRAM**: it does not fit in the DRAM —the linker said `region dram0_0_seg overflowed by 1 688 bytes`— and
the SPI driver already copies every transaction into its DMA buffer.

**And the board said the model was false, and then it said why** (0.189.68 and 0.189.69). With a whole page of
960 × 540 and the line already split in two:

| style | wire | joining the rows | total |
|---|---|---|---|
| `rows` | 282 ms | 383 ms | 665 ms |
| `burst` | 229 ms | 433 ms | 662 ms |
| `2bit` | 111 ms | 441 ms | 552 ms |

That is: **the wire is indeed what the model said** (229 ms for 259 200 B is 1.1 MB/s, ten megahertz well used, and
`2bit` does exactly half), but **half of what a page costs is not the wire but joining the rows**: 433 ms
for 518 400 pixels is **133 cycles per pixel**, which is exactly a **PSRAM cache miss per pixel**. The
cause is the rotation: at ninety degrees, a row of the glass is a **column** of the image, and the loop reads it with a jump of
270 bytes per pixel — every read, a new cache line (518 400 × ~100 cycles / 160 MHz = 324 ms, which is the
measured number). **What a page costs is not sending it: it is turning it.**

And the price of a row on the usual path is measured in passing, twice and with the same result: **about one hundred
microseconds of transaction per row** (282 − 229 on one page, 66 − 10 on a strip of 540 rows). The emulator's `kRowUs = 1100` was
an inference and was **ten times what it is** (docs/95, E-11).

**And the turn, done in pieces** (0.189.70): the turn is still software and follows the same path, but a span's rows
are joined **in a single pass** (`hal::gather_band`, in `hal/gather.h`) instead of one by one. A band's rows are neighbours
in `x`, that is, **one thirty-two-byte read of the image brings eight** with the wide format and sixteen with the narrow one, and
the cache misses go down from 518 400 to about 65 000. The function is **pure** —no bus, no panel, no PSRAM— and has a
test that compares the band with its rows one by one: the page must come out the same and only what is spent in time must change
(docs/95, E-11). In passing, the bus span goes from 2 000 to **3 840 bytes** —eight rows of a page of 960 pixels at four
bits, sixteen at two, and below the 4 092 that fit in a transaction of this bus—: a page is 68 spans and not 130.
**And the band's first measurement said two things** (board, 15/11): the page with `burst` went down from 662 to **537 ms**
(wire 216, joining **321** —not the 100 expected—) and, on the other hand, the usual path **got worse**: 383 → **527 ms**
of joining, because it was also made to go through the new function, which with a band of one row is slower than the old loop.
Two fixes, neither of them a change of idea:

1. **The byte is made in the register**: the first version kept an accumulator, a count and a place **per row of the band**, three
   arrays indexed by a variable —more memory traffic than the pixels they carried—. Now the `per_byte` pixels of a byte are
   read in a row and the byte is written once (docs/95).
2. **The usual path also joins by bands**: the sending is still one row per transaction —that is the style— but the
   rows come out of a band gathered in one pass, so the slow path is not slow because of the turn.

**And on the board it ended up going down to 99 ms** (0.189.75, docs/95): three steps, and none of them was what it seemed. The first,
the rows in bands (433 → 321). The second, seeing that the number did not answer to the code and
asking **the clock** —318 ms at 160 MHz and 232 at 240, that is, it was code and not memory—. The third, reading the binary:
the loop did **35 instructions and 13 loads per pixel**, eight of which were the variables a `[&]` lambda captures
by reference, re-read from a pointer on every pixel. Without the lambda, with both formats as compile specialisations and
the image walked with pointers: **11 instructions per pixel and 99 ms**.

**The bus clock is changed hot** (0.189.77): `panel bus` says at how many megahertz the pixels go and `panel bus 20` changes
it, so that the number still to be measured does not cost a flash and a session per value. The panel accepts from five to
twenty-four; **no restart remembers it**, like the style, and if the controller stopped answering at too high a clock,
a restart puts it back to ten.

**And the bus cannot carry two clocks with a single CS** (0.189.82, and this is what left the board not waking up): the
attempt was two devices on the same bus —ten megahertz for the words, twenty-four for the image— and **it cannot work**, because
`spi_bus_add_device` **reserves one of the peripheral's three CS lines and connects it to the GPIO you give it**
(`spicommon_cs_initialize(host, spics_io_num, freecs, …)`): the second device asked for the same pin and **the second routing
takes the pin away from the first**, so the panel's commands were never selected again and the board answered nothing at all.
The correct path, when it is tried again, is the manufacturer's: **CS by GPIO** (both devices with `spics_io_num = -1` and
the line raised and lowered by hand), which is how `M5EPD_Driver::WriteCommand` does it. **In the meantime the bus goes at ten megahertz and
what was gained with the bands and the loop stays**, which is from 662 to 313 ms of preparation.

**And the bus is two clocks and not one** (0.189.81, **withdrawn**): at twenty-four megahertz the pixel writes go fine and **the
reads come back as garbage** —the panel believed itself to be 270 × 480 with the image at `0x010e010e`, and the screen stayed as
it was—, that is, the bus carries **one device for the words at ten megahertz** (commands, registers, the boot's `GetDeviceInfo`)
and **another one for the image** at the clock `panel bus` asks for. It is what the reference driver does. And the
handshake is refused if its four words are the same, which is what a MISO that does not arrive writes (docs/95).

**And what was left was the bus, and the bus was raised** (0.189.78): with `panel bus` moving the clock hot, the board
said 214 ms of wire at ten megahertz, 136 at sixteen, 110 at twenty and **84 at twenty-four**, with the page well drawn at all four.
**The SPI goes at twenty-four from the factory** and the preparation of a page is left at **182 ms** (84 of wire and 98 of turn) against the
662 it started from. **And the last crumb, the band's size** (0.189.80): the rows of a band are neighbours in `x`, so a band of sixty-four rows is
what a thirty-two-byte line of the PSRAM's cache carries at four bits a pixel — with eight rows, seven eighths of every line
were thrown away. The gathering and the sending stop being the same buffer: thirty-two kilobytes to gather into, and four
thousand and ninety-two byte chunks out to the bus.

**And here ends what the driver can do**: with 182 ms of preparation and 1 150 of ink, what dominates
a page is the ink, and that is no longer a number of this file but of the quality every drawing asks for.

**The third style was one bit per pixel and could not be** (0.189.67, corrected): the format field of `LD_IMG_AREA` has
**four values and no fifth** —`IT8951_2BPP 0`, `IT8951_3BPP 1`, `IT8951_4BPP 2`, `IT8951_8BPP 3`, in the manufacturer's `IT8951_Defines.h`
—, that is, the `0` that was sent meant **two bits per pixel** and the controller read half the
image. And on top of that the format was written to `UP1SR` (0x1138), which is the **update parameters** register and not any
format register: none of the manufacturer's three libraries ever puts a format there. The style now asks for what the controller
has (`2bit`, with the image brought down to four tones) and **touches no register**. **The one-bit mode is still an
open question**, and the clue that remains is in this same document: the controller's FAQ calls it `UP1SR` **bit 2**
with `BGVR` (0x1250) for the two colours, which is a mechanism different from the format field —and which would have to be tried with a
read-modify-write of that bit, not with the whole format.

**And what this already says on the emulator, which models the three prices**: a frame of 64 × 64 costs **194 ms of present with `rows`,
5 with `burst` and 4 with `2bit`** —that is, the bottleneck becomes the `du` ink, which is 120 ms, and not the wire—. On the board
the number has to be measured with the log, and that is the work left for fast refresh (docs/95, E-11).

**And every drawing now says what it cost** (0.189.67): `display::present` measures the clock before and after asking for the
drawing and writes one line for each one,

```
[D][GLASS] flush du 194 ms (rows)
[D][GLASS] flush du 5 ms (burst)
[D][GLASS] flush gc16 1669 ms (rows)
```

which is **what the call cost** —the transfer of the rectangle and the command, which are paid at that moment— and not the
ink, which comes later and is asked by `idle()`.

**But the call's number does not compare the three styles** (0.189.68, the board on 15/11): a drawing **pays first the
previous page's ink**, because the engine has to be still before loading an image on top of it, and that is up to
more than a second. It was seen at once: the same strip of 48 × 540 said `1 661 ms (rows)` and `1 670 ms (burst)` —the
same number for two sendings that do not resemble each other—, and that `stats` confirms it from the other side
(`glass.flush` 10 calls, 964.8 ms average, 1.67 s the worst). The number that compares the styles is the one the **driver**'s
line now carries, which comes out for every drawing from any door —including the splash's, which do not go through `present`—:

```
[I][PANEL] paint 0,0 48x540 mode 5 gld16 at 0x1236e0 (page 0,0 540x48, 540 rows of 24 B, 11 ms on the wire as burst, 1 223 ms of ink before it)
```

**`on the wire` is what changes with the style** and `of ink before it` is the same for all three.

**`LUTAFSR` is the LUT engine's state and not the measurement of the ink** (0.179.41): `0x1224` is `0000` when no
LUT engine of the controller is running, and the log writes it at the **first** read that answers, with the
milliseconds that have passed **from the drawing to the question** —and not the drawing's duration—. A line like
`LUTAFSR 0000 3632 ms after the paint` means that the question was asked three and a half seconds after sending the
page. What made it take so long was the driver itself: the minimum that is waited before asking
(`measured_ms_`) was learned from a measurement that ended when the register answered, that is, a read that
the bus held back for two seconds was stored as **two seconds of ink** and, since the number only grows, **all**
the pages of the run waited that before asking a register that would have said `0000` at once. Now a
read that has had to be repeated measures nothing and the learned minimum has a ceiling of **1 200 ms**
(`kEngineFloorCeilingMs`): the panel's answer decides again, and not the bus's worst day.

**And the read that was made right after the drawing is not there** (0.179.41): it was a 0.118.8 debug —the line
`engine status read after the paint`— **whose result was not used** (it only said whether the read had
worked), and since `read_words` waits for the **BUSY** line before taking a word, that line waited **the whole
drawing** (from 120 to 450 ms, and the three-second ceiling when the engine went slow) with the kernel's turn inside,
in a drawing this driver asks for **without waiting**. On top of that it was inside the `now - painted_ms_` from which the
next wait learns a page's ink, that is, the driver recorded its own blocking as ink.
The owner asked about it with the log at hand: *"are they necessary to do the work? or is it an old debug doing
unnecessary queries to the eink, making it slower?"*. What the engine says is still read, where it means
something: at `wait_paint`. And **`idle()` does not block there either**: now it looks at the pin first (a GPIO, low means
"still drawing") and only asks the register when the line says the ink has stopped, or when a page's
ink has already passed without the line moving.

**And three seconds of ceiling mean the big drawing may not have finished** (0.118.2): a whole page
in `gc16` moves the ink for two or three seconds, that is, a `flush` that arrives right after receives a **no**,
with the driver's reason (`the previous paint did not finish`, `last_error()`). What draws a whole page
and has nobody waiting —the system's one-moment **splash**— **waits for the ink and asks
again** (`splash.cpp`, `settle`: asks `idle()` every 20 ms up to 6 s) and, if even so the panel does not
take it, the message carries the HAL's reason and not only "the panel did not take the image". It came up on the
board: `splash boot-alt` two seconds after booting answered `the panel did not take the picture`
because the boot's whole clean was still moving (docs/92 §33).

**And a refused page is not thrown away** (0.118.2): the `ui.present` path keeps the damage the panel
has not taken (`paint_root` puts it back in the list) and asks for it again when the glass can take it —
`ui::owes_paint()` says so, and the kernel's turn asks `ui::idle()` when there is something owed, and
the app's `ui.idle()` too—. Before this the list was erased whatever happened, and an app that makes
**a single `present` and stays waiting** was left with the boot's page on the glass: **the app runs
and shows nothing**, which is what the owner saw on the board (docs/92 §33).


### The system bar: the time, the title and the charge (1/11)

The system has a strip of its own at the top of the glass (`lib/kernel/bar.cpp`, **in C++ and not in Lua**) with
the time on the left, the foreground app's title in the middle and the charge on the right, on white and with a
black line of two pixels below. **48 rows**, and an app's view starts at row 48: a page that
comes out wrong cannot take the time away with it (docs/30).

**And since 0.190.287 there is a second one at the bottom, of twenty rows** (the owner: *"We will add another system bar at the bottom. This will make
the app's view a bit smaller"*): white, with the two-pixel line **above** —the edge it shares with the
page— and empty for now. It is not decoration: the twenty rows are the system's, the finger that falls there **is not any app's nor the fake button
below the glass** (`touch.cpp` decides the owner with the row where the finger falls, before the keyboard band), and it is where the gesture
of the second sliding panel the owner has in mind will go. It is drawn with the same pass as the top one (`paint_ground`), that is, it does not cost
one more drawing, and it disappears with it when an app asks for the whole glass. An app's view becomes **540 × 892** on the Paper
(960 − 48 − 20) and 240 840 B of canvas (docs/30, docs/75, docs/85).

- **It draws itself and only when something of its own changes**: a new minute, a new title, a new charge.
  Every review is a `present` of its strip and nothing more. **A turn with no news is two
  comparisons and that is it**: no clock read, no ADC read, no drawing. And what is compared is what is
  drawn: the reading is taken **once** and the values travel to the `paint`, because reading them another
  time inside the drawing made the bar repaint itself every half minute with nothing having changed
  (measured on the board on 1/11).
- **The charge has a dead band of two points**: the gauge is an ADC behind a divider and a
  reading of 83 comes back as 84 the next time. The bar shows the number but does not repaint for one pixel
  of electricity, because a repaint is ink and ink is not free. The clock is read at most
  every 2 s and the charge every 30 s.
- **And the bar's icons are the paper project's, at their size** (0.189.56, the owner: *"the PaperOS project has some exquisite icons in its
  system bar, usb, wifi, bluetooth and the battery icon, I would say also the charge one… Let us bring these icons to the lunokOS system bar. The lunokOS system
  bar is lower than the PaperOS one, I want to use the same icons, without scaling for the difference in the bar's height"*):
  `lib/kernel/src/bar_icons.cpp` is the port **number by number** of `drawWifiGlyph`, `drawSerialGlyph`,
  `drawBluetoothGlyph`, `drawNtpGlyph`, `drawBatteryGlyph` and `fillBolt` from `PaperOS/src/ui/title_bar.cpp` —the WiFi
  fan, the tilted USB mark, the Bluetooth rune, the NTP hourglass and the battery figure with
  its bolt—, and **they are not a pixel file but a drawing of lines**: that is why they can be carried without scaling, because
  each one is measured against the box it receives and the bar gives them **the paper project's box**, 40 × 28 for the
  glyphs and 46 × 26 for the figure. A bar of 48 rows does not touch them: what the bar decides is **where** they go. The inks
  measured on the paper project's glass (18/10) and checked here with a `test_bar` case that counts the pixels:
  the fan **31 × 27**, the port mark **38 × 21**, the rune **18 × 26**, the hourglass **19 × 21** and the figure
  **46 × 26**. **And what each icon says is a kernel fact and not decoration**: the fan is the radio on (`net::state()`
  or a job in progress), the rune is **the Bluetooth radio on** —`bt::is_on()`, and not just a provision for BLE as
  0.189.56 said since 1.0.12 a keyboard, a mouse or the beacon also turn it on, and since 1.0.16 the panel's key closes **everything**
  the radio can turn on (keyboard, beacon, battery, console over BLE and the host side), that is, the mark goes away with it—, the port mark is **the cable** —the board
  is being powered or an app holds the port— and the figure's bolt is the battery being charged. The title is centred **on the span it has left** between the time and the icons, which is exactly the paper project's
  rule (`titleRect`). **And on a phone it is written where it begins and not centred** (27/12/2026, the owner: *«A la
  barra del sistema hi ha un notch, l'ignorarem per ara, però el que si farem es posar el títol de la finestra a
  l'esquerra, rera l'hora amb un espai prudencial»*): the strip of a phone reads from the hour outwards, the notch is
  nobody's for now and the air between the hour and the name is `kPhoneTitleGap` —twenty rows, a little over two
  millimetres of that glass— in place of the eight of a board (docs/86). **And the two radio marks of a phone mean «in
  use»** (27/12/2026, the owner: *«Ningú està utilitzant bluetooth i veig l'icona a la barra de tasques... si solucionem
  això, hi haurá lloc per el gps»*): its two radios are Android's and are on all the time —they are its own switches, and
  this board does not let anybody close them—, so the fan is lit while the phone **has a network** (`net::is_up()`,
  which on the phone is Android answering that the phone is on one) and the rune while somebody is at the other end of
  the radio or a host side is up (`bt::a_peer_is_there()`, `bt::host_is_up()`). **«A request on the wire» was the first
  reading of the fan and it left it dark** (27/12/2026, the owner: *«revisa perqué no surt l'icona wifi a la barra de
  sistema amb android i la wifi conectada»*): a job lasts a moment and the strip is read when nothing is running, while a
  network that is up is being used. On a board of paper they still say «the radio is on», which is what a person turns off
  from its own panel. The room that frees is the room of the sight of the sky, which on the phone was landing under the
  camera hole of the top edge (docs/86).
- **And the sky's sight** (1.0.12, the owner: *"The GPS will show an icon in the system bar like wifi, serial, bluetooth...
  Review the code to make sure the icons are shown when they should be"*): `bar_icons::kGps` is a drawing of lines of its own —a
  ring of nine pixels of radius, four marks outside and the dot in the middle, **25 × 25**—, and it is the same sight as the `gps` app's icon
  (`apps/gps/res/icon.png`) so that the bar and the page speak the same language. It goes to the right of the title, **after the
  rune**, that is, it is the first to be left out on a narrow glass (docs/30, docs/50).
  **And it lights up when the receiver is in use and not when it has power** (1.0.15, the owner: *"the GPS icon in the bar only when the GPS
  is in use"*): `gps::in_use()` and not `gps::powered()`. The module can be on with nobody consuming it —the sky's
  clock (`gpssync`) turns it on at boot and leaves it on, and a manual `gps on` too—, and a mark that says "it has power" leaves the
  strip with a sight that does nothing. **The panel's key is the door** (1.0.16): with the firewall closed the mark is dark even if
  the sky's clock has the radio on. And with the door open two things count: **the NMEA sentences that arrive**
  (the owner: *"When the system reads nmea to save history YES it is shown (while lines are being received, it is active use)"*, that is, a
  silent receiver has the mark dark even if the switch says yes) and **a page that has asked for the position or the sky less
  than five seconds ago** (`gps::fix` and `gps::satellites` leave the mark; five seconds cover a page that asks every second and make
  the icon fall by itself half a second after closing it). Tried on the T5S3 emulator: key open and sentences arriving → on; key
  open and app open → on; key closed with the sky's clock reading → off.
- **And the icons' boxes are the width of their ink, not 40** (0.189.57): the box of the paper project is
  40 × 28 and the drawings are narrower —the fan 31, the port 38, the rune 18, the hourglass 19—, so a box of 40 for a
  drawing of 18 is 22 pixels of air the title cannot use, and with five icons on a strip of 540 that air **is** the title.
  `bar_icons::ink_of()` is what the bar asks, and **an icon that is not lit has no box at all**: the title takes the room
  back. The price is that the title grows when an icon goes out, and that is a whole strip on the turn the signs change
  —a handful of times an hour, when the radio comes on or the cable goes in— and not a jump on every turn, because
  the boxes are still the same while the signs are the same. **And the pass is the one that cleans** (1.0.16, the owner: *"When deactivating
  bluetooth from the drop-down panel the icon does not go"*): it was a `gld16`, which arrives near the level and not at the level, that is,
  the icon turned off stayed there as a grey ghost and the title left half a letter in its old place. An icon that goes has to go: the
  whole strip is washed with `gl16` —one blink and that is it— as when the glass below has changed (docs/50, docs/92).
- **Two more icons, and they are on the left** (0.189.57, the owner: *"Also add next to the clock the alarm like an
  alarm clock and the hourglass for the timer"*): the **bell** says an alarm is set —a repeating one, the
  one a person sets for a time of day— and the **hourglass** says something is counting down, which is the clock being set
  from the network **or** a timer somebody left (`alarms::has_once()`). They sit between the hour and the title, so the
  strip reads outwards from the clock.
  **And they only light for the alarms that ring** (0.189.154, the owner: *"I see the alarm icon in the system bar, is it
  active for some reason?"*): the system queue also carries an app's background work —`battery` arms an alarm there that
  repeats every ten minutes to take a sample, and it is `persist`, that is, it was in the queue on every boot— and the bell
  lit for it as if a person had set an alarm. The bar's two questions now count **only the
  alarms that have to come to the glass** (`raise_to_front`): the every-day clock's and the countdown ask for it, the battery
  sample does not, and therefore the strip says what a person has set and not what the system has ordered itself (docs/60). The alarm is **`U+23F0 ALARM CLOCK`** —a bedroom alarm clock: two bells, the hammer,
  the face, the two handles and the hand— and it is the only icon of this bar that is a **table of bits** and not lines. It is
  a drawing that was tried three times by hand and did not work at twenty pixels: two bells over a face is a smiley, the bells
  glued to the ring are an eyebrow, and a bigger bell with the hammer between the two is an `M`. The table is generated and
  not edited: `python3 tools/make_bar_icon.py` writes `lib/kernel/src/bar_icons_art.h`, it takes the glyph from **Noto Color
  Emoji** at its only size and steps it down to the height asked for, and `ink_of` publishes **18 × 21**, which is the table.
  **Licence**: the font is SIL OFL 1.1 and Noto's code is Apache 2.0 (`https://github.com/googlefonts/noto-emoji`), and
  the attribution lives in the generated file. The hourglass is **19 × 21** and is a drawing of lines from the paper project.
- **And the system's checkbox is the other drawing that comes from clipart** (0.189.90): the owner found it *"too basic"* when it was a
  square with an X and wanted it **as a capsule** —*"I am quite sure you will find what you are looking for in fontawesome"*—, and the two
  images are `U+F204 TOGGLE OFF` and `U+F205 TOGGLE ON` from **Font Awesome 6 Free (Solid)**, rasterised at **60 × 40** by
  `python3 tools/make_toggle_mark.py` (which writes `lib/kernel/src/toggle_mark_art.h`, and is not edited by hand either). The body is searched
  for and not asked for —what commands is the ink's height—, it is drawn at four times the size and brought down with the average of each
  block, which is what makes the round caps round. **The thickness makes the size and nothing else**: a step of fattening the ink after
  rasterising it closes the gap between the button and the frame and leaves white threads there (seen on the emulator and discarded by the owner:
  *"no bold"*). **Licence**: Font Awesome's icons are CC BY 4.0 and the font SIL OFL 1.1, and the attribution lives in the
  generated file and in the README.
- **And `Device Lock`'s padlock** (0.189.97): the view draws it with the canvas's primitives —two bars and four
  discs make a box of round corners, and the system's disc does the rest— and the app's icon is **the same drawing at
  another size**, which is what makes the menu cell and the screen the same padlock: the proportions are a
  single set of numbers in `apps/device_lock/device_lock.lua` and in `python3 tools/make_lock_icon.py` (448 × 448, the same
  side as the rest of the menu's icons). It comes from `OLD/PaperOS/src/apps/lock_app.cpp`, where the owner had to ask twice
  for the padlock to be **a drawing of lines and not a slab**: the body is an outline, the handle a ring with the legs
  inside the body, and the ink is only the lock's plate, the hole, the slot and the two rivets (docs/45).
- **And a menu entry's checkbox, which was the last one still made by hand** (0.189.91): the checkable entry of a menu
  —the editor's View menu, `read only` and `wrap`— carried a square of two strokes of two pixels and a square of ink
  inside them, drawn by `menu_bar_draw`. A menu row has no room for a capsule, so the same tool writes a second pair,
  `U+F0C8 SQUARE` and `U+F14A CHECK-SQUARE` **from the Regular weight** (in Solid the box is filled, ■, and it is not a checkbox) at
  **18 × 18**, and the kernel puts them with the same `draw_bits` as the capsule.
- **And the charge is asked to `platform` and not to `power::`** (0.189.57): `bar::boot` runs before `power::boot`, which is
  after the shell because it may bring an app back from a sleep, so the first read of the gauge answered nothing and the
  strip said `--` with no figure beside it **for the whole half minute of the read rhythm**. The boot asks the gauge the
  same way for the picture it shows, and the bar does it here (docs/60, docs/85).
- **The quality it chooses, and the region too** (0.85.2): the strip is **three text boxes** —the time, the title
  and the charge, each measured with the widest text it can carry— plus the three of the icons and the one of the figure, and
  what changes is its box
  and not the strip. A new title is the middle of the bar and not the bar; a minute is the digit and not the middle. The
  quality is **`gld16`, which cleans and does no flash**: `du` draws but does not clean —and the previous digit
  stays on the glass—, `gc16` cleans in exchange for two jolts and `a2` leaves two sixteenths of what was there. It is the
  rule the project already had written: nothing that blinks reaches the glass, and cleaning is `gld16`
  (docs/92). **And the whole strip also goes to `gld16` since 0.179.40**: the boot, a page return and
  an image that has washed the glass are a whole strip, and `gc16` there were two flashes of the whole strip
  every time; the strip is **two levels** (paper 15, line and letters 0, `font::draw` goes down a single level), that is,
  the wash that leaves two sixteenths lands **at** the level and not near it —what is left of the page below is a
  thirteen and not a black band—, and a case of the suite checks that there is no pixel of the strip that is not zero
  or fifteen (`test_the_strip_of_the_bar_is_two_tones`, docs/50).
- **And the finger that falls there is the system's** (0.179.22): dragging it down opens the **system panel**, a
  white card hanging from the strip —of a third of the page up to 0.192.24, and of the rows its keys need since
  then (0.192.25)—, and the page below is held while it is there. **The button in the right corner closes the foreground app**
  (0.179.23) and does it through the single way of leaving a page —and **it is not drawn on a launcher** (0.179.25), which
  is the page that is not left—, and **the left one, an arrow, takes the app back to the view below** (0.179.52) through the same
  way as the big-to-small pinch, and it is not drawn either when the app has no view on top of the first. The ways of closing the card are all the person's: a touch outside it and a
  upward swipe that starts in it (0.179.49). The gesture, the threshold, the round and what the app
  feels there are in docs/30, "The system panel".
- **And the bottom strip has its own card** (0.192.23, the owner: *"I want a drop-down panel in the bottom bar that drops down
  like the top one but the other way round"*): `panel_low` is the twin of the top one —it is born from the bottom strip, **goes up** with a pull of
  sixty pixels, and goes away with forty downwards that start outside it or with a touch outside—. **The gesture that closes one does not open
  the other**: `kernel::poll` calls the bottom one **before** the top one and every card that is outside keeps the gesture that closes it, that is,
  with the top one on top an upward pull from the strip closes it and does not open the bottom one, and with the bottom one on top a pull
  downwards from the bar closes it and does not open the top one (docs/30). **And the contact a card has kept is its own and that is it** (0.192.24):
  a slow pull is a `long` and a `drag` of the same finger, and the `drag` that comes after the `long` that has closed one card does not open the other
  (`touch::forget_gestures` spends the contact, docs/85).
- **And the Settings row is at the very bottom** (0.192.24, the owner: *"All the row buttons of Settings must go down: Settings, Home,
  Close and Back in the bottom system panel"*): the four that navigate —the gear, the house, the cross and the arrow— are drawn by `panel_low`
  close to the bottom strip, in the usual order (`Settings`, `Home`, `Close`, `Back`), and the top card keeps the seven that
  stop the board and turn the radios on (`Poweroff`, `Sleep`, `Reboot`, `Lock` and `Bluetooth`, `WiFi`, `GPS`), with the radios' row
  hanging from the handle so that no band of empty paper is left below it. **And the three are firewalls and not switches** (1.0.16,
  the owner: *"These buttons are firewalls, if these are not ON, no app can use the services"*): with a key closed it is not enough
  that the service is stopped — **no app can open it underneath**: the Bluetooth closes the keyboard, the beacon, the battery service,
  the console over BLE and the host side (`bt::stop`), and all the `bt::` doors answer no; the GPS closes `gps.info()` and
  `gps.sky()`; and the Wi-Fi refuses any job with `E_NORADIO` —not a search, not a download, not the time— and does not raise the radio even by hand.
  **And turning them is the person's and an administrator app's** (1.0.18, the owner: *"the buttons of the drop-down panel Wifi, Bluetooth and GPS
  are killswitch. The admin apps can also activate and deactivate the killswitch. The apps without admin can only check if they have
  permission and if they make any request the system allows them or not according to the state of the killswitch"*): the five Lua doors that turn a key
  —`cfg.bt(on)`, `cfg.wifi(on)`, `cfg.gps(on)`, `gps.on()` and `gps.off()`— answer **`E_PERM`** to a page that does not have `admin` in the
  manifest, and only read it; the pages that do turn it are the three of the service (`bluetooth`, `wifi`, `gps`) and `settings`,
  which are administrator ones. What another page does is **ask for the service** and the system gives it or not according to the key: `btkbd` and
  `bthid`, which before turned the Bluetooth on by themselves to be able to write there, today say that the key is closed and that is it. The strip's icon
  only lights when the service is open **and** it is working (see the GPS sight and the rune, below), that is, a key
  off does not leave any mark lit (docs/30, docs/40, docs/50). **And a page that asks for the service says which key is missing** (1.0.19):
  the wifi's refusal has a name of its own —`E_NORADIO`— precisely so that the page can say "open the Wi-Fi" and not "the radio does not answer", and the ones
  that ask for it already translate it: the map, the weather, the Jellyfin, the store, the clock, the Wi-Fi page and Settings' sync
  say *the Wi-Fi key of the panel is off* instead of the code (docs/30).
  **The third of the radios is the GPS** (1.0.13, the owner: *"Remove the
  "Mesh" functionality, remove the Mesh icon from the drop-down panel and put the GPS"*): Font Awesome's `crosshairs` sight
  (`data/res/icons/gps.png`), with the word `GPS` below, and what it turns on is **the same stored switch as the app's button and as
  `cfg gps on|off`** (`cfg::set_gps_on`), that is, the key commands the sky receiver and the bar's icon (`bar_icons::kGps`) says
  what it does. **The circle says the state**, as in the other two: empty off, filled with the paper mark on. **What they know has not moved**: `a_page_key_is_there`
  and `press_a_page_key` are from `panel` —the portal says which apps there are, the shell says which page can be left and how many views it has— and the
  bottom card only draws them and touches them, that is, there are not two ideas of the same key (docs/30, docs/45).
- **And both cards make the rows they need** (0.192.25, the owner: *"Now the panels are very big for the content they have, no?"*):
  the handle, its line, the air and the keys, and nothing more —**one hundred and fifty-six rows** the bottom one and **two hundred and forty** the top one, against
  the third of the glass (three hundred and four) that had been their shape since 0.179.22 and that was the size of a card of three rows—. The third
  only comes back as a ceiling for a glass lower than its keys (docs/30, docs/92).
- **And an administrator app can remove the bar and leave it out** (0.189.99): `admin.LockScreen(true)` is the whole
  glass of 0.136.0 with the padlock in place, and what it closes is **this card**: the gesture that opens it starts **at the
  strip**, that is, without a strip there is no card, and without a card there is no cross that closes the foreground app nor the
  arrow that goes back to the view below. It is what a lock screen needs —`apps/device_lock`, which is the only
  app with the `admin` permission today—: a door that is left open by a system gesture is not a door. **The padlock is not a
  way of closing the system**: the board's key and the end of the app open it again, because a board that was
  left without a strip and without a page cannot be used by anyone (docs/30, docs/40).
- **And the three taps that close the app can also be given away** (0.189.101): the system takes the queue's `triple` before the
  page reads it —it is every app's way out, and a page must not be able to hide it— and `admin.triple_tap_close(false)` leaves it
  in the queue for an app that needs it, which is what a lock screen that counts taps to open itself does.
  The queue takes them back when the app ends, and the three presses of the middle key are not touched: they are the other road and
  the valve of a page that does not answer. **And a `ui.button` without borders on a page has no buffer** (0.189.101): its
  face is drawn on the parent's canvas, and the `draw_clear` of the corners erased the whole page; now the face is the button's box
  (found with `Device Lock`'s padlock, docs/30).
- **And when the glass is left clean under it, it has to be said** (0.164.3): a boot image of the app
  (`splash::show`) washes **all** the glass —the strip with it— and the bar, which is only drawn when something of its own changes,
  afterwards did not know that the time and the charge had disappeared: the new title repainted the
  **title's box** and that was it. That is why the system asks for a `bar::refresh()` (a whole drawing of the
  strip, `gc16`) **right after an image that has washed the glass** —the app's in `run_app` and the one somebody
  asks for with the `splash` order— and **on coming back from the whole screen** (`ui::make_view`). **The moments
  that bring the board down do not ask for it**: `poweroff`, `reboot` and sleep draw their image and the bar
  does not have to come back to it until the next boot.
- **A splash is not a drawing-program image: it is the glass's plane** (0.179.15). A `.bmp` of 540 by
  960 with eight bits is **519 478 B** and the panel has four, that is, the old path read the whole file,
  converted 518 400 pixels with a luminance and a dither threshold **one by one**, wrote a
  second memory of 246 240 B and blitted it. What the board reads now is an **`.e4`**: four bits per
  pixel, one byte for two, the left one in the high nibble, `width/2` bytes per row and **no header** —
  exactly the packing of the controller's image—, which are **259 200 B** of the 540 by 960 glass (the
  system strip included, which is drawn on top afterwards).
  It is read in a single block and blitted at `0,0` with a `memcpy` per row: no decoding, no second
  memory, no previous wash (the blit covers every pixel). The extension order makes **`e4` win** over
  the PNG, the BMP and the JPEG of that moment, and a plane that is not the size of this glass is refused with the reason
  ("the plane is not the size of this glass") instead of being drawn in a corner.
  **`tools/e4pack.py`** is the one that makes it, and its arithmetic is the decoder's and not a second one: the
  luminance 601 (`(77r + 150g + 29b + 128) >> 8`) and the ordered dither of four by four
  (`(grey * 15 + bayer[y & 3][x & 3] * 16) / 255`), that is, a packed image is the one the system
  would have drawn, pixel by pixel. **`make_disk` uses it on every build** of a board with a glass and leaves the
  `.bmp` out of the image: the three boot images go from 1 558 434 B to 777 600 B, and what
  reaches the controller for each one goes down from 519 478 B read and decoded to 259 200 B copied.
- **And an image that is not a plane is trimmed to its ink and the page's background is said by its margin** (0.179.39):
  the PNG/BMP path decodes the file, measures **the outer ring** of the image —if more than half of its
  pixels are dark, the page is ink (0), and if not paper (15); a tie is paper— and **discards the uniform air** around
  the drawing (a pixel is drawing when it is more than two levels from the background, which is what the dither of a flat
  area leaves), that is, what is blitted and what the panel moves is **the drawing and that is it**, centred. The column where
  it starts is made **even**, because the left nibble of a byte is the pixel beside it. The version stamp is
  drawn with the level **opposite** to the page's (ink on paper, paper on ink), and the log's line says
  the drawing and the page: `SPLASH /apps/x/res/splash.png, 302x448 at 119,256, a drawing of 420x520, the page is paper`
  (docs/30, docs/40).
- **And the image has to finish moving before the board goes away** (0.165.1): `splash::show` waits for the ink
  that was moving **before** its image and then asks for a `gc16` of the whole panel, which is half a second of
  ink. A `reboot` that cuts the board where the call has found it leaves the glass with the previous page: what
  the owner saw was the image "too late, and it is not seen". `splash::wait()` gives the panel a turn —the
  driver takes the drawing's order on the next turn— and then waits for `idle()` with the ceiling the splash
  already had, because a panel that does not answer must not hold a board. The **three moments that
  bring the board down** ask for it: `reboot`, `poweroff` and deep sleep (docs/50).
- **The text is a font of 5 × 7 pixels** (`lib/kernel/font.cpp`), scaled to double and drawn with one
  rectangle per horizontal run and not one per pixel: 295 bytes of table and no decoder. **Uppercase only**: a
  lowercase is drawn as its uppercase, which is what a title bar did for decades (docs/30).
- **The time is the clock's, in UTC**, because the system has an epoch and no zone: a zone is an adjustment,
  and the day there is one it will be a line from here and not a guess (docs/60).
- **The charge is read at most every 30 s and the time every 2 s** —a reading is the ADC and not a
  register— and without a battery indicator the bar says `--` (docs/50).


### A single orientation for the glass, for the page and for the fingers (1/11, measured)

The touch chip counts in a frame of its own —its configuration says **540 × 960**— and the page an app draws
on is also **540 × 960** (vertical), because the glass's turn is all done in software. **The two frames
are the same, and the right way up**: four touches, one at each corner of the page, and what the chip said (board,
1/11, docs/95 E-6)

| Touch | The chip's `raw` | Page |
|---|---|---|
| top left (the clock) | `46,28` | `46,0` |
| top right | `515,49` | `515,21` |
| bottom left | `31,926` | `31,898` |
| bottom right | `500,920` | `500,892` |

The `x` grows to the right and the `y` downwards, just as the page is drawn: **no quarter turn and no
mirror**. The previous `touch.caps()` gave the chip's frame and `ui.caps()` the glass's, and an app that
drew a button and checked whether it had been touched had to turn the numbers itself; now it does not.

| Who | What it gives |
|---|---|
| `display.rotation()` | 0, 90, 180 or 270: how much the glass's content is turned with respect to the chip's frame (270 from the factory) |
| `touch.caps()` | **the size of the app's view** (540 × 892 with the 48 rows of the top and the 20 of the bottom), which is where it draws |
| `touch.read()` and `touch.gesture()` | coordinates **of the app's view**, not of the chip |

The conversion is done **once only**, in `turn_frame()` of `lib/kernel/src/touch.cpp`, right when the frame
is read from the chip (`kernel/orientation.h`, which is pure arithmetic and has its own test on the PC) and afterwards it is
displaced to the view's place. Since at **270** the chip's frame and the page's coincide, the turn is
**zero** with the factory page (`kChipPage = 270`): turning the page 180 degrees turns the finger 180 degrees, and
that is it.

**No point is discarded.** The first version threw away the points that did not fall inside the frame it expected, and
the result was **a touch that did not answer at all** (board, 1/11): a filter that, when it gets it wrong,
leaves the app without touch is worse than not filtering. A finger that falls on the bar is the bar's, but it stays
—it is filtered at the view's edge—.

To measure it there was, during 0.18.0 and 0.18.1, a console line with the first frame of every
touch (`touch: raw 46,28 (chip 540x960) -> page 46,0 (view 540x932)`). **It is no longer there** (0.18.2): the four
corners are noted down here and the PC test keeps the four numbers, and a console that spews one
line per touch is not the console of a system that can be used. If some day the panel is changed or a mirror is
suspected, it goes back in the same place: it is one line.


### The image of a moment: the splash (0.111.0)

**There is a single thing in the system that draws the panel outside a page**, and it is the image of a moment: at
boot, when the board goes down, when it is on the cable. It is done this way because those are precisely the moments when there is
no app in the foreground —a board that is coming up does not even have a prompt yet, and one that is going down has just closed its app—.

- **The clean is of the whole panel**: `clear(15)` and a single `flush(gc16)`, which is the mode that takes away the ghost of
  what was there and not only the image's rectangle. An image centred on a piece of the previous page is an
  image with a ghost below it.
- **The image goes in the middle and is never scaled**: an image bigger than the glass is cut through its centre and one that
  fits is left as it is. Scaling four bits is a blur, and what the splash does is show what is in the file.
- **And the file is the drawing, not the page** (0.183.4, the owner: *"why are the charging and lowbatt splash full
  screen? they are white in the background!"*): what was drawn was already the drawing —`splash::show` takes away the uniform edge of the image
  (`drawing_of`) and centres it—, but the paper around it was written to the disk, read whole, decoded and
  thrown away: 540 × 960 of white for a badge of 456 rows. The six images of the moments are trimmed **to the ink's box**
  (system rule: a pixel more than two levels from the paper is drawing) and the glass does not change a single pixel, because
  what was drawn was the drawing and it is still centred. **The boot's drawings are not touched**: they are pages of the whole
  glass and the page is the drawing.
- **The moments are words**, and the word is the file's name: `/res/splash/<moment>.png` (or `.bmp`, `.jpg`) and,
  if the moment has none, `/res/splash.png` for all. A moment without an image **draws nothing and says why**: a
  splash that draws a guess is a board hiding a broken file. Since 0.114.0 they are the words of
  the command, and since 0.183.0 they are **seven**: `boot`, `poweroff`, `reboot`, `charging`, `sleep`, `lowbatt` and `oops` —
  the same set the command accepts and that a manifest can name with `splash` (docs/40). **`boot-alt` is no longer there**
  (the owner, 11/11: *"boot-alt.png and boot.png must not be in the boot list"*): the boot is not one drawing but **the
  drawings the disk carries**, and a second word for a second logo was a switch of the drawing that the images already do.
- **And the boot has more than one** (0.178.5): a moment can carry several images with the word and a tail —`boot-2.bmp`,
  `boot-3.bmp`, `boot-5.bmp`—, and **one of them is chosen with `ISystem::random()` on every start**, that is, the
  same board does not say the same thing twice (and an emulator `--seed` does, which is what makes a test repeatable).
  A tail that is **the word of another moment** is not a drawing of this one —`boot-alt.png` was one moment's and is
  not—, and a name that is not of an image this system reads does not enter the draw. `splash` and `cfg boot`
  show **the image that would be drawn**, and not the moment's plain name, because a list that said `boot.png` while
  the boot draws `boot-3.bmp` would be a list that lies.
- **The sleep one is a drawing and not a word** (0.189.55, the owner: *"I want to change the Sleep state's splash for an adorable
  image of a sleepy brown bear… I want it with a transparent background"*): `sleep.png` is a bear that sleeps, and **the "transparent background"
  of an electronic ink is the paper**: the panel has no alpha, and what the system does with an image is wash the glass
  with the colour of the image's **edge** (`splash::background_of`) and draw the drawing in the middle. The file that arrived
  was a WebP **without an alpha channel and with the white and grey checkerboard drawn in the pixels** —the false transparency
  of a preview—, that is, `tools/make_bear_sleep.py` takes the checkerboard out with a **flood fill from a corner**
  and a tolerance of sixty (the checkerboard's two greys are 255 and 239, forty-eight apart adding the bands, and the
  brown is at two hundred), eats **one pixel of the edge's air** —the drawing was antialiased against the grey squares
  and that edge would be read as a grey band on white paper—, trims the drawing, leaves **twenty-four pixels of
  paper** around it (which makes the edge `background_of` reads paper and the page come out white) and leaves it at
  **500 × 310**, which is what is seen on the glass. **The `by cleanpng.com` line the file carried below the grass is not
  there**: it is not the drawing, and the drawing is what is drawn. The source stays in `tools/splash-sources/` like the others.
- **And the PNG reader had to learn to join the stream's chunks** (0.189.55): at 79 KB, this is the first
  image in the tree that a drawing program writes in **more than one `IDAT`** (one every 65 536 bytes of stream), and the reader
  refused it —`the file is not a picture this system reads`— because the comparison that had to say "these two `IDAT`s go
  together" demanded that the two bodies touched, and between two bodies there are **twelve bytes** (the CRC of the one in front, the size
  of this one and its type). Now it joins them, and since this project's zlib is a single call, the bodies are copied
  into the caller's block when there is more than one (docs/30, docs/75).
- **What is on the disk, on 15/11**: **six PNGs, all at the size of their drawing** (0.183.4) —`poweroff.png`
  **306 × 118** (3 383 B), `reboot.png` **249 × 123** (2 343 B), `sleep.png` **500 × 310** (79 032 B, the bear that sleeps), `oops.png`
  **257 × 113** (2 632 B), `charging.png` **293 × 200** (2 317 B) and `lowbatt.png` **540 × 456** (9 719 B); before they were
  four of 460 × 200 and two pages of 540 × 960—, and the **three boot drawings**, `boot-2.bmp`, `boot-3.bmp` and
  `boot-5.bmp`, of **540 × 960** and eight bits (519 478 B each), which are three pages of a wireframe and fill the whole
  glass. **`lowbatt.png` cannot be narrower**: the line `The battery is running out.` is 548 px at its face of
  36 and the old project's page has 540, that is, the copy trims it at both edges —that is how PaperOS drew it and that is how
  it was copied— and the minimum of that drawing is the glass's width. **The two logo images are no longer there**
  (0.178.5): `boot.png` was **a photograph of the Moon** (`as11-44-6667`, the full moon photographed from Apollo
  11, a work of the United States government and therefore public domain) with the sky taken out, and `boot-alt.png` was the same
  moon **as clipart**; both live in the project's history (`git show 9dfa038:data/res/splash/boot.png`) and
  `tools/make_splash_images.py` no longer writes them. **No moment on the disk is left without an image** since 0.183.0 (`sleep`
  had none and it was the case a test used to check that a moment without an image says so); this path is
  tested by `splash::show` with a path that is not there.
- **The two pages are from the old project, copied** (0.183.1, the owner: *"for the battery splash take the one from the old PaperOS
  project… make an exact copy"* and *"do the same with charging"*): `lowbatt.png` is
  `drawPowerOffScreen(canvas, PowerOffNotice::BatteryLow)` from `PaperOS/src/ui/power_screen.cpp` —the badge of
  `drawBatteryLowMark`: the cell of four cells with the bottom one full and the warning triangle with the paper edge and
  the exclamation mark— with that project's theme (`padLarge` **18**, `gap` **10**) and its three faces
  (`font_ui48b`/`ui36b`/`ui28b`, which are DejaVuSans-Bold at 48, 36 and 28 px with 57/45, 43/34 and 33/26 of height and ascent); and
  `charging.png` is `ChargingApp::arrange` and `::onDraw` from `PaperOS/src/apps/charging_app.cpp` —the body of 40 % of the
  short side, the wall of 7 %, the terminal of 10 % and the six-point bolt of `title_bar.cpp` (`fillBolt`)—.
  `tools/make_splash_from_paperos.py` is the port number by number, and **the source image that was there stays in
  `tools/splash-sources/`** (the PaperOS screenshot for the cell one; of the charging card there is none, because
  its `ui_preview.cpp` does not draw it, and the source is the code). The copy was checked against the screenshot: the ink's box is
  the same (**251..707**) and the badge differs in **67 pixels out of 11 468** of ink, which is the antialiasing
  of the triangle's edge. **The only thing that is not a copy is the system's name**: the first line says `lunokOS` and
  not `PaperOS`, because this board is not the other one.

From the console: **`splash`** (the list of moments and the image there is),
**`splash boot|poweroff|reboot|charging|sleep|lowbatt|oops`** (the moment's), **`splash /path/to/file.png`** (any
image) and **`splash hide`** (the glass goes back to paper). From an app they are the same two things with two names:
**`ui.splashes()`** (the words this build has, in the system's order) and **`ui.splash(word)`** (the image), and the `splash`
app on the disk is the page that shows them all (docs/30).
The order in which they light is the system's, and **the boot's is the first possible moment** (0.115.0): in
`kernel::boot`, right after the mounts and the settings (the drawing is a file and it is what the person has
chosen) and **before the rest of the hardware** —the alarms that have survived the cut, the radio, the sensors, the
bar—, that is, all that is done while the glass already says lunokOS. It is the same call the
`splash boot` command makes, and a board without a screen answers `no glass` and goes on, which is the only place it can say so. **Which
of the drawings comes out is not chosen by anyone**: it is chosen by itself, on every start (0.178.5), and what the person can choose is the
word —`cfg boot boot`, the only one there is— which is what is stored in the NVS (`cfg/boot`) and what makes a `splash`
say **which drawing would come out now** (docs/30, docs/70).

**The moments and what lights them, since 0.183.0** (`power::boot_picture` and `power::going_down_picture`, which is where
the whole rule lives):

| moment | when | which word comes out |
|---|---|---|
| `boot` | in `kernel::boot`, before the hardware | the drawing of `cfg boot`, or **`lowbatt`** if the battery is below the threshold and there is no cable |
| `sleep` | in `power::sleep`, before the chip stops the clocks and **only in a deep sleep** (a light one is a nap and draws nothing) | `sleep`, or `lowbatt` if the battery is the reason |
| `poweroff` | in the `poweroff` command, before the rail goes down | `poweroff`, or `lowbatt` if the battery is the reason |
| `reboot` | in the `reboot` command, before restarting | `reboot` |
| `charging` | the cable's moment, which no path lights by itself yet | `charging` |
| `lowbatt` | at boot and on going down, when the battery is below the threshold | `lowbatt` |
| `oops` | when the system cannot present its own page —the home app does not start at boot— and the prompt is the only door left | `oops` |

- **The threshold is a number and a function** (`power::kLowBatteryPercent`, **five per cent**): a battery that is read, a
  cable that is not there and a charge at the threshold or below. A board that does not read the battery never says "empty", and a
  board on the cable never says it is over (docs/50).
- **A panic cannot be drawn**: the chip that panics is not driving the glass, and a `gc16` from the panic handler is a
  page that does not arrive. That is why `oops` is the face of a system that **has decided** it cannot go on and not the face of an abort.
- **An app that puts an image and returns** (`ui.splash`) leaves the system bar owed: the image washes the whole panel
  and the time's strip with it, and it is the page that returns that draws it again (`present_for_lua`, `bar::refresh`), not
  the image's moment —a bar drawn while the image is on the glass is a strip of the system on top of a drawing.
**An app's image** that names it in its manifest (`"splash": "res/logo.png"`) is drawn the same way
right before the interpreter starts, and the first page the app presents takes it away (docs/30, docs/40).

### The page is turned in software, and it is vertical by default (1/11)

The panel lives in **960 × 540** (the controller's frame) and **an app draws on a page of 540 × 960**:
vertical. The turn is done **all in software**, inside the driver, and the controller only sees its frame.

- **The image is kept in the page's frame** (`It8951::image_`, 540 × 960), so compositing into it is
  a copy and not a transformation.
- **The turn is only paid for what is sent**: in `flush`, every row of the glass is **gathered** from the image
  (`gather_row`) turning it pixel by pixel, and the `LD_IMG_AREA`/`DPY_AREA` command carries the rectangle already in the
  glass's frame (`logical_to_native`). A whole page is 518 400 pixels; a square of 40 × 40, 1 600.
- **There is a single call and a single value**: `ui.rotation([degrees])` from Lua, `ui::set_rotation` and
  `display::rotation()` in the kernel. Returning it does three things at once: the driver makes the image again with the
  sides swapped, the system makes the app's page again (`on_resize` tells it) and the bar is repainted
  whole at the top of the new page.
- **The fingers turn too**: `touch` makes the reverse turn of the page with respect to **270**, which is the turn at
  which the chip's frame and the page's are the same (docs/50, "A single orientation…").

The number the turn cannot invent is **at which turn the chip's frame and the page's coincide**
(`kChipPage` in `touch.cpp`): it is measured at **270** touching the four corners (docs/95, E-6). The other
three turns come out of it, and no number is left to guess.


### What the system does with it, today (1/11)

| Part | State | What is missing |
|---|---|---|
| ESP32-D0WDQ6-V3, 240 MHz, 520 KB of SRAM | **done**: console, disk, NVS, network, sleep | — |
| 16 MB of flash | **done**: 2 108 973 B (50.3 %, measured with 0.13.0 on 1/11) and 11.9 MB of disk | — |
| **8 MB of PSRAM** (4 MB mapped) | **done in code and measured on the board** (31/10): `extra_memory()` on the platform returns the three numbers (chip, addressable, free) and `pal::IExtraMemory` allocates in the PSRAM; the interpreter puts its whole arena of segments there (1.2.15, docs/20) and the apps' ceiling is the **mapped** PSRAM (4 096 KB). `mem` says `extra memory 4067 of 4095 KB usable, of 8192 KB on the chip (psram)` and `sys.heap()` gives the bytes. The other 4 MB are in the **`himem`** (`mem` says the free, the total and the window, and `mem himem` writes and re-reads 32 KB there, 0.190.173) and **they are not transparent**: they move the blocks under the pointer, and that is why **the session caches of 32 KB and up live there** (`read_at`/`write_at`, one region at a time, 0.190.174) and what is in the PSRAM are the faces, the fonts and the images (docs/75, docs/90) | checking that an app of 1 MB fits there (docs/95, E-4) |
| **e-ink panel ED047TC1/ET047TC1 + IT8951E** (SPI 15/14/12/13, BUSY 27, power GPIO23) | **done in code and with a Lua call** (1/11): `ISurface` in the HAL (a four-bit surface with the dirty rectangle and a `flush` that does not wait), the driver in `esp32/it8951.h` (16-bit frames, `GetDeviceInfo`, the card's bus at **10 MHz** —the manufacturer's— until the handshake is seen on the glass, with a ceiling of 26.7 MHz because of the GPIO matrix, measured on 1/11—, the eight modes) and, since 0.14.0, no Lua reaching the glass directly: an app draws on its view (`ui.*`) and `ui.present` is what composites. The capability **announces itself** when the controller answers. **The system only draws the bar**, the 48 rows at the top; the page is always an app's | **done** (1/11, 0.13.0): the image arrives and comes out straight; missing are the sense of the levels and the time of a `gc16` (docs/95, E-7) and the power-on policy of GPIO23. The **text** is there already for the bar (a font of 5 × 7, 0.16.0) and not for an app |
| **GT911**, two-finger touch with gestures (I2C 0x14 or 0x5D, INT GPIO36) | **done in code and with a Lua call** (1/11): `ITouch` in the HAL, the driver in `esp32/gt911.h` (both addresses, the 186-byte configuration, the five-point frame and the zero that closes it), `touch.caps`/`read`/`gesture` in Lua and an app that reads the panel; the system makes `tap`, `double`, `triple`, `long`, `drag` (with one finger or two), `two` and `pinch`. The capability **announces itself** when the chip answers (see "The touch", below) | the **sample rate** (counting frames with a finger, docs/95 E-6) and the power policy of step 8; the frame is already measured with four touches, one at each corner (1/11) |
| **SHT30** (I2C 0x44) | **done and tried on the chip** (1/11): `ISensor` in the HAL (`read(celsius, humidity)`), the driver in `esp32/sht30.h` —the command, the two CRCs and the two formulas of the data sheet— and `env.read()` from Lua. The capability announces itself **only if a whole measurement arrives with the two CRCs good**. The first sending to the board (1/11, 0.10.0) said `env no` with `i2c: read of 44 failed (ESP_ERR_TIMEOUT)`: **the bus only allowed 100 µs of clock stretching** and the chip holds six milliseconds (see "The bus must let…", below); with 0.10.1 the board says **`env yes`** and `env.read()` gives `21.1 C 63.5 %` (docs/95, E-5) | that the temperature **matches a thermometer** in the same room (docs/95, E-5) |
| **FM24C02**, 256 B (I2C 0x50) | **done** (31/10): `esp32/fm24c02.h`, an `IStorage` that **is the chip** —it reads and writes over the I2C, with no copy in RAM— mounted at `/fram`, and the emulator has it as `fram.bin` (`Model::fram`) | trying it on the chip: that it answers at 0x50 and that the bytes are there with the battery removed (docs/95) |
| **BM8563** with a cell (I2C 0x51) and its alarm on the SY7088 | **done**: the time, the wake, and `poweroff` | the two fire tests (docs/95, A-2) |
| **SY7088** and the three supplies (hold GPIO2, EPD GPIO23, ports GPIO5) | **half done**: the hold is kept and released, and the other two **are closed** on `poweroff` | **turning them on only while they are used** (docs/90 step 8): it is the policy that saves current |
| Battery of 1150 mAh (ADC GPIO35 ×2) | **done in code** | the measurement with the multimeter (docs/95, B-1) |
| Dial of three keys (37/38/39) | **done** | checking which one is `up` (docs/95, E-1) |
| microSD (CS 4, bus shared with the panel, 10 MHz) | **done and tried** | whether 20 MHz also goes there (docs/95, C-2) |
| **3 HY2.0-4P ports**: A G25/G32 (I2C), B G26/G33 (DAC/ADC), C G18/G19 (UART) | **nothing**: there is no way for an app to touch a GPIO | **a Lua call** (`gpio.*`) or nothing: it is a policy decision, not a driver |
| USB-serial bridge CP2104 or CH9102 | **done** | the latency (docs/95, D-1) |
| 2.4 GHz radio (Wi-Fi and BLE) | **done**: `wifi`, provisioning, `ntp`, `http` | the `net.softap`, which nobody has asked for |
| **There is no** light, no inertial sensor, no speaker | **correct**: `kCapLed` and `kCapImu` never announce themselves on this board | — |

That is: **17 of the 19 capabilities**, and the only one missing on this board is `imu`, which is not there.
| Keys: right, middle (`PWR`), left | GPIO39, 38, 37 |

### The glass stops answering: the one that cuts its power is the driver (8/11, measured)

The EPUB reader left the Paper **with a dead glass**: it drew nothing at all and, from that moment on, no other
app could draw until a restart ("after the reader nobody can touch the screen until the restart"). The same with
the *splash*.

The board's second run, with the guard that turned the `du` into `gc16` already in place, showed that **the quality had
nothing to do with it**: the log says `a a2 of 0,0 540x960 is the whole glass, and it goes up as a gc16`, the drawing comes out
as `mode 2`… and the panel dies just the same, on the next drawing:

```
[I][UI] paint 0,0 540x960 mode 7
[D][UI] a a2 of 0,0 540x960 is the whole glass, and it goes up as a gc16
[I][PANEL] paint 0,0 960x540 mode 2 at 0x1236e0 (page 0,0 540x960, 540 rows of 480 B)
[I][UI] paint 0,0 540x960 mode 2
[W][UI] the glass refused a page (0,0 540x960, gc16): the panel stopped answering
```

**And since 0.158.0 the line says the quality's name and not only the number** (8/11, asked for by the owner):
that run had to be read with `mode 2` and the header beside it, and that is something the log must not
make you do. Now `hal::mode_name` (`lib/hal/include/hal/hal.h`) is the only table of names and the panel, the UI
and the emulator use it, and the three lines read themselves:

```
[I][UI] paint 0,0 540x960 mode 3 gl16
[I][PANEL] paint 0,0 960x540 mode 3 gl16 at 0x1236e0 (page 0,0 540x960, 540 rows of 480 B)
[W][UI] the glass refused a page (12,486 516x120, du): the previous paint did not finish
```

The number stays there because it is what travels in the controller's command (`DPY_BUF_AREA`, see below) and
the name is what is read.

What killed the glass is **the order of things inside `flush()`**, and it is my mistake in three acts:

1. `flush()` **read `LUTAFSR`, cleared it and read it again before waiting** for the previous drawing to finish.
   That is, the first three SPI accesses of a drawing fell **while the previous drawing was still moving ink**.
2. A controller that is running `DPY_AREA` does not answer over MISO, and those reads return `ffff`.
3. The driver read `ffff` as "the panel has stopped answering" and did what it does with a deaf panel: **it cut its
   power**. With its own waveform half done. It did not come back from there: the rest of the reads are `ffff`, the three
   tries of `kReviveTries` run out and `dead_` leaves the glass undrawn for everybody.

That is why it happened with the reader and with the *splash* and with no other app: they are the only two that draw **whole pages
in a row**, and a whole page is the only thing that leaves the engine running long enough for the next drawing to
find it working.

What there is now, and it is all in the driver (`it8951.cpp`):

- **`wait_paint()` goes first**, before touching the controller: it uses the BUSY line and the mode's time and **no
  SPI**.
- **A `ffff` does not buy a rail cycle.** Before cutting the power it is asked two more times, with 250 ms in between
  (`kSilentTries`, `kSilentPauseMs`): a controller that is only busy answers again and the board is not killed.
- **The waiting time is measured, not assumed.** `wait_paint()` measures how many milliseconds the panel has been BUSY low
  after `DPY_AREA`, and if the drawing covered **half a page or more** that number becomes the minimum for the
  next one —it can only grow, and a cursor that blinks does not touch it, because **it only applies to the drawings that are
  waiting for a page** (0.151.4: the first version applied it to everything and the system was left at one frame per second)—.
  It is said in the log: `the panel held busy %u ms for a page (the table says %u)`.
  **Measured on 8/11 with 0.151.3: a whole page has the ink for 1051 ms**, not the 450 of the manufacturer's row.
- **`arm()` does not believe a `ffff`** (0.151.2): a device information all at `ffff`, a geometry bigger than
  `kMaxGlassSide` (4 096) or an image at `0xffffffff` are "there is no panel", and `revive()` returns false instead of
  pretending it has recovered it.

### The manufacturer's driver commands: `LUTAFSR == 0`, and `LD_IMG_END` (8/11, 0.151.6)

The official `M5EPD` is on the disk (`OLD/PaperOS/.pio/libdeps/m5stack-paper/M5EPD`) and its sequence for a drawing is
this, with nothing else, **and in this order**:

1. `SetTargetMemoryAddr`: `LIS_HIGH` and then `LIS_LOW`;
2. `LD_IMG_AREA` (0x0021) with five words: format, x, y, w, h;
3. the pixels, in 32-bit words with the CS low;
4. **`LD_IMG_END` (0x0022)**, which closes the load (`WritePartGram4bpp`);
5. **`CheckAFSR()`**: it reads `LUTAFSR` and waits for it to be zero, three seconds at most (`M5EPD_Driver.cpp:308`);
6. `DPY_BUF_AREA` (0x0037) with seven words: x, y, w, h, mode and the image's address (low, high).

**The position of the `CheckAFSR` is the detail that was missing** (0.151.7): it goes **after the load and right before the drawing
command**, not at the beginning. A `LUTAFSR` read one millisecond after a `DPY_AREA` is **zero**, because the engine
has not marked itself busy yet —the board's log says so: `engine status 0000 after the paint`—, and a wait that
asks at the beginning of the drawing waits for nothing. Loading a page is two hundred milliseconds of SPI, and at
the end it already says what it is.

My driver did **1 with the BUSY pin and a table of milliseconds** instead of the register. The board said how
wrong it was: the pin said a page took 1052 ms, then 3000 (a time run out), then 2613 — three
numbers for the same page. **The BUSY pin goes up before the engine has finished**, and that is why the next `LD_IMG_AREA`
fell on top of an engine that was still reading the image: that is how this controller stops answering.

And two more things that were bad for the same reason:

- the driver **wrote a 1 to `LUTAFSR` before every drawing** (0.118.5) because "the flag never went down": it did not go down
  because the engine never finished. The manufacturer only reads it, and now here too;
- `read_register()` returned **zero** when the command did not come out, and zero is exactly what is read as "the engine is stopped".
  Now it returns `ffff`, which is the sentence the rest of the driver understands.

Everything that already matched the manufacturer, word for word: the prefixes (0x6000 command, 0x0000 data, 0x1000
read), the codes (0x0021, 0x0022, 0x0034, 0x1224), the pixel format (`B_ENDIAN`, 4 bpp, rotation 0), the VCOM (0x0039,
0x0001, 2300), the packed-write register, the image's address (0x001236E0), the SPI at 10 MHz in mode 0 and the
BUSY active low.

### A read that fails is not a panel that is silent (8/11, 0.151.8)

`read_register()` returned a number whatever happened, and when that number became `ffff` (0.151.6) a **failed
read** became indistinguishable from a **panel that does not answer** — and this driver's answer to a panel that does not
answer is **to cut its power**. The reader draws the whole glass twice on starting; the second drawing asks for
the register one millisecond after the first has come out, the bus is still busy with the loading of the second
page, the read fails, and the power is cut to a panel that was fine.

Now:

- **`read_register(reg, value)` says whether it has read**. A failed read is a retry of the wait and **never** a rail
  cycle. Only a successful read that is `ffff` is silence, and silence wants **three** such reads;
- **the wait has a floor, and a page's floor is the measured time of a page**: the board said **1051 and 1052 ms**
  for a whole page, twice. The driver starts with 1050 ms and can only make it grow with what the panel
  says about itself (`a page held the engine %u ms`). A page that arrives one millisecond after another **cannot**
  load the image inside an engine that is still reading the previous one;
- **the wait is asked twice**: before loading the image and before `DPY_BUF_AREA` (the manufacturer's place),
  and `idle()` asks with the same floor.

### The disk is read with the glass quiet (8/11, 0.151.9)

The seven logs of that afternoon all have the same moment of death: **the drawing that fails is always the first that comes
after the app has read the disk**. The faces of `/fonts` (flash) and the books' path (`epub.books`, flash **and
card**) are read while the wash of the whole page still has the waveform running —more than a second—, and the
next drawing finds the controller at `ffff`. At boot, on the other hand, between the splash and the bar there is no reading,
and all goes well.

That is why the reader now does the slow work **before** asking for the whole glass: the two faces, the list of books, and
then `ui.full_screen(true)` and the page. The `on_resize` that arrives afterwards does not touch the disk again (`shelf_read`).

This is the hypothesis with the most evidence we have and **it is not proven**: if the glass holds with the reader tidied up, the
cause is this one and the rule has to move to the kernel (no disk read while `display::idle()` is false after a
big drawing); if it does not hold, the next step is the SPI: who has the bus and the CS between `give_bus()` and the next
read.

### What is not yet known (8/11, and it is what has to be measured)

In three runs in a row the glass dies **between the two drawings of an app's boot**: the wash of the whole page
goes up (the panel accepts it), the app starts, and the next drawing finds `ffff` **before sending anything**. Between these two
drawings the reader does exactly two heavy things: it walks the books (`epub.books`, which goes through the **flash and the
card**) and loads **two faces** from `/fonts`. None of our drawings is moving at that moment, and even so the
controller stops answering: either it restarts, or it loses power.

The candidates, in order: **the SD card, which shares the SPI bus with the panel** (and which is read right at that
moment), and the two faces. The experiment that separates them takes two minutes and needs nothing more than the board:

1. `splash boot` — a whole page and no app: it has to go up.
2. `ls /epub` — walks the flash and the card and draws nothing.
3. `splash boot` again — if the glass does not answer now, the fault is the card's; if it goes up, it is not.
4. And `run reader` once **with the card out** of the slot (`/cfg` falls back to the flash and the reader starts the same).

In the meantime, what is indeed fixed (0.151.5) is that a dead glass **costs nothing**: `flush()` refuses it before
waiting, `engine_over()` says there is no ink moving, and the sentence of a refused page is said **once
while the reason does not change** — before, every turn of the system paid three seconds and spat out the same warning.

And a rule that stays even if it was not the culprit: **a `du` does not cover the whole page**. The two-level
waveform is *partial* and a whole page is a wash; the kernel turns into `gc16` any `du`, `du4` or `a2`
that covers seven eighths of the glass or more (`ui.cpp`, `paint()`), and the reader asks for `gc16` on its shelf
wash. The threshold is generous on purpose, so that a block of text that fills the view and the bar's clock
are still `du`.

### Really going off: this board's deep sleep is not a sleep

The manufacturer's pin map has an `INT` column in the internal I2C table, and only
the GT911 (GPIO36) has it filled. The BM8563 has a dash there, and for a while this was read here as "its
alarm cannot be used". **It is half false**: it does not reach a GPIO, but it does reach the power
circuit. The manufacturer's library says it plainly:

```
M5EPD::shutdown(int seconds)  =  RTC.clearIRQ(); RTC.setAlarmIRQ(seconds); disableMainPower();
```

`disableMainPower()` is **lowering GPIO2**, the same pin the HAL raises so that the board does not
turn itself off. That is:

- **`sleep deep` here turns the board off:** the chip is armed (`Bm8563::arm_at`, with the countdown or
  the clock alarm depending on which reaches further and more exactly), GPIO2 is lowered, and the board is
  left without power. The coin cell keeps the clock counting and its `INT` turns the
  SY7088 back on at the requested time: the pin is **open drain**, that is, with the board without power
  it can still lower the line, which is exactly what the power circuit needs. It is the lowest
  consumption this board can do, and it is what the README's power rule asks for.
- **With the cable in the board cannot be turned off** (the manufacturer says so): lowering GPIO2 does not bring it down,
  and the hold is **raised again at once** because the sleep that comes is the chip's and the board must not
  be left hanging from the cable to stay on —a cable that blinks is a board that comes back by itself and
  never reaches its hour—. It falls to the chip's deep sleep, which wakes with its
  timer. Nothing is lost: the time is in the chip.
- **The chip's time is aligned before arming it.** While the board runs, nobody writes the chip (it is only
  written when somebody sets the epoch), that is, it can be days behind the time the system
  gives the apps. Since the requested date has been expressed in the system's time, that time is written
  there before arming: otherwise the board would stay off for the wrong time.
- **Three guards before cutting the power**, and each one is a board that would not come back: that there be
  a time to write there (a board nobody has set cannot arm any wait, and a dead cell
  would never sound), that the wait be **less than a day** (beyond that, the chip does not know how to express it), and
  that there be something to wait for.
- **The chip has two ways of warning, and the most exact one that arrives is used** (`hal/alarm.h`):
  - the **countdown** (`0x0E` + `0x0F`), with a tick per second up to **255 s** and a
    tick per minute up to **255 minutes** (4 h 15 min) — it is what makes an alarm at 30 s sound on
    the second and not on the minute;
  - the **clock alarm** (`0x09`–`0x0C`, hour and minute) for waits of more than four hours, which
    is rounded **up**: waking early would make the board arm the same hour and minute again, and that is tomorrow;
  - and for a wait **of more than a day** there is nothing more, but it is not needed either: the first
    match is armed, the board wakes early, finds that it is not due and **arms again**. The quartz
    counts the same and the price is one extra boot per day, which is less than having the board on
    waiting. **The app is not considered woken in one go**: the kernel stores the time left, does not
    restore it and turns off again (docs/60).
- **Who decides to turn off is not an app: it is the kernel.** On every turn, `kernel::power` looks at whether there is
  an alarm pending and whether nobody is using the board —the quietness the person chooses in *Sleep
  after*, no app open and no `keep_awake`— and, if the wait is **twenty seconds or more**, it turns off
  until that alarm. With less than twenty seconds it stays awake: a wake from an off state is a
  boot, and coming down alone already spends a few. `power idle off` deactivates it while a
  person works at the prompt. **With no alarm in the queue it goes down anyway, until the key** (0.190.12).
- **Who woke it**: after an off, a wake by alarm and a press of the `PWR` button
  are the same boot. The only thing that distinguishes them is the chip's wake reason, which is read
  **before** disarming it (`RtcClock::woke_by_alarm`), and since 0.190.19 the first line of the
  log says it with what it means: `back from a deep sleep, woken by the clock chip: an alarm,
  nobody in front, the glass is not touched` or `… woken by the key of the dial: a person, the page
  comes back` (docs/60, docs/90).

What is not yet proven on the board: that the current really falls and that the alarm brings it
up again. It is the first thing in the measurement list of `docs/90`.

### `poweroff`: turning off without coming back

`sleep deep` turns the board off **so that it comes back**; `poweroff` turns it off and arms nothing. The sequence is not
just lowering GPIO2, and it is the one the manufacturer's factory firmware uses
(`M5Paper_FactoryTest`, `Shutdown()` in `global_setting.cpp`):

```
fflush  →  wait 600 ms  →  PANEL REST  →  GPIO23 = 0  →  GPIO5 = 0  →  GPIO2 = 0  →  esp_deep_sleep_start()
```

The first two are **the panel's power** and the **HY2.0 ports**'; the last is the chip
put to sleep, because with the cable in the current does not fall and the board must be silent anyway. The
library's `M5EPD::shutdown()`, the one without a time, only does `disableMainPower()`.

**The panel's rest is the step that was missing** (0.183.0, and it is the first of the manufacturer's
`Shutdown()`): `M5.EPD.Sleep()` writes **`IT8951_TCON_SLEEP`** (the `0x0003` command, with no arguments) to the
controller before its rail goes down — an awake controller on a supply that is leaving is
a controller asking for what it no longer has, and the glass's image stays there because it is pigment and not
memory. It is `hal::ISurface::rest()`: the board has it in `It8951::rest`, the emulator says the line and **refuses
to draw there afterwards** (`the panel has gone to sleep`), and the board calls it from
`PaperPower::power_off()` with the glass that `PaperPlatform::display()` passes to it. **The deep sleep does not
use it**: it lowers the main supply and the panel dies with it.

The only thing added is **disarming the BM8563 before**: the library's `shutdown()` does not
look at the alarm, and one that came from a previous sleep would turn on a board again that someone has asked
to turn off. Its own `shutdown(seconds)` does start with `RTC.clearIRQ()`, that is, the
library does it too when it thinks about the clock.

And since the deep sleep has no wake source, **the only way to turn it on again is the
button** (or taking the cable out and putting it back in).

The **panel's CS (GPIO15) has to be set high before touching the bus**: it is a *strapping* pin that
the board carries low, that is, the IT8951E starts **selected** and shares MISO with the card.
The HAL deselects it at boot (docs/90, step 7).

**What changes between v1.0 and v1.1**, and it is all:

| | v1.0 (SKU K049, discontinued) | v1.1 (SKU K049-B) |
|---|---|---|
| Panel | **ED047TC1**, rigid | **ET047TC1**, flexible |
| USB-serial bridge | **CP2104** | **CP2104 or CH9102** (the manufacturer puts one or the other) |
| Weight | 87.1 g | 81.6 g |
| Consumption announced at rest (`RTC` alone) | — | 3.7 V at **10 µA** |

**And what does not change**: the chip, the flash, the PSRAM, the panel's controller (**IT8951E** on both), the
touch, the clock, the sensor, the EEPROM, the battery and **the whole pin map**. That is why there is **a single
environment and a single firmware**: the panel's difference lives inside the IT8951's own flash (the waveform
and the VCOM are its own) and the USB-serial bridge's is a PC driver, not a line of code.
The only thing to watch is the bridge's: if the port does not appear, it is the CP2104 or the
CH9102 driver, not the firmware.

**What there is today on this board** (docs/90): console, LittleFS, NVS, **the BM8563 clock with a cell**
(the only time that survives taking the cable out), the two sleep forges with the wake by the
RTC's timer, the processor's speed, **the three keys** (docs/30), **the radio** —the
same as the ATOM's, because it is the chip's: `wifi`, `provision`, `ntp` and `http`—, **tried on this
hardware and working** (31/10), **the microSD card** when there is one in the slot (SPI: CS 4,
sharing SCK/MOSI/MISO with the panel) and **the battery**, which is read from the divider of GPIO35.
**Not there yet** are the panel (IT8951E) and the touch (GT911): the capability table says so instead
of promising it. And two things are written but **not verified on this hardware**: that the battery's
`mv` matches a multimeter, and that the time is still there after unplugging it.

**What is proven and what is not**: `pio run -e m5-paper` **compiles clean** (zero warnings of its own, docs/75) and the
binary that comes out carries the Paper's identity and none of the ATOM's. **It has been flashed and it boots**
(31/10 with 0.6.0 and 1/11 with 0.10.1): the banner says `lunokOS <version>  board m5stack-paper`, the
prompt answers, `caps` gives **15 of 18** with battery and card in (12 of 18 with 0.6.0, which did not
yet have the sensor or the `led`), `mounts` lists `/sd` with **15 193 MB**, `ls sd` reads it, `cfg` says the
card, `env.read()` gives temperature and humidity, and **the radio works**: this board's `INet` is
proven on this hardware (31/10).
What **has not been seen yet** on this hardware is the panel and the touch; what has been seen and
verified is in the list above, with what is still pending said right there.

**The USB-serial bridge: which one it is, and how to know.** It is a chip that sits between the USB and the ESP32's UART, and
**the firmware cannot see it**: there is no data line between them beyond TX and RX, no I2C and
no GPIO that connects it to the chip. From the PC it can be seen, and it is what decides three things:

| | CP2104 (Silicon Labs, `10c4`) | CH9102 (WCH, `1a86`) |
|---|---|---|
| Linux driver | `cp210x`, **in the kernel forever** | **CDC-ACM** (`cdc_acm`, in the kernel too), or WCH's `ch343` |
| The port | `/dev/ttyUSB0` | `/dev/ttyACM0` (or `ttyCH343USB0` with WCH's driver) |
| Maximum speed | 2 Mbaud | 4 Mbaud |

At 115 200 and at 460 800 —the ones we use— both are more than enough, and the reset circuit by
DTR/RTS is the same. The practical difference is **the port's name** and **the driver**: if the board does not
appear or a firmware upload crashes, it is that and not the firmware.

To know it: `tools/serial_bridge.py` says it in one line, without opening the port,

```
$ tools/serial_bridge.py
/dev/ttyUSB0: Silicon Labs CP2104 (10c4:ea60) driver cp210x
```

or by hand, `lsusb` (`10c4:ea60` is the CP2104 and `1a86:…` a WCH) and `ls -l /dev/serial/by-id/`, which gives
the bridge's name and the unit's serial number.

**The keys' discrepancy, closed** (5/12): the manufacturer's library has the keys' names in two places and they do not
say the same —`M5EPD.h` defines `KEY_RIGHT_PIN 39` and `KEY_LEFT_PIN 37`, and the same library's README says
right=37 and left=39—. **The owner has confirmed it with the board at hand: what the code says is what it is** —37 up, 39
down, and 38 the middle, which is also the power-on—, that is, the manufacturer's header commands and its README is
wrong.

## Fact sheet: emulator (PC)

| | |
|---|---|
| Name (`sys.board`) | The model it has been told to be: `m5stack-atom` (default), `m5stack-atom-matrix`, `m5stack-paper`, `ttgo-t-koala` or **`lilygo-t5s3-epaper-pro`**. Never `emulator`, which is not a board (docs/85) |
| Platform | POSIX (Linux) |
| RAM | The PC's, but **limited to the same ceiling as the board** |
| Files | A directory of the disk (`emulator/`) with `littlefs/` and `nvs/`, and a card with `--sd` |
| Clock | The PC's, or virtual (`--time-scale`, `--now`) |
| Console | stdin/stdout in raw mode |
| Network, power and sensor | **Fake and they say so**, except the page, which `curl` downloads from this machine's network (docs/85) |
| Screen | No |

The details of each lie are in `85 · Emulator`.

## Adding a board

1. If the board shares a chip with another one (like the Matrix with the Lite), nothing is copied: `lib/hal_esp32/`
   is used and what is left is what the board decides. If it does not share a HAL with any other,
   `lib/hal_<id>/` with its `library.json` and its dependencies in the `library.json`.
2. Write `lib/board_<id>/include/board/identity.h` with the name, the family, `emulator()` as `false`,
   the lights it really has and whether it carries a sensor, and `impl.h` with this board's headers and its
   PAL's.
3. Implement `IPlatform` and the interfaces the board really has. The ones it does not, `nullptr`.
4. Add an `[env:<id>]` to `platformio.ini` with its `-Ilib/board_<id>/include`, its `lib_ignore`
   (**all** the other identities) and the PAL that corresponds. If PlatformIO does not know the board, it is
   described in `boards/<id>.json` and the `[platformio]` already carries `boards_dir = boards`: that way the definition
   travels with the project and does not depend on the platform's version (the Paper is this case).
5. Add the fact sheet in this document and the row in the capability table.
6. Tell the truth in the fact sheet: what has been tried and what has not. A board that only compiles does not "work".

## Rules for whoever writes a driver

- **Never** call `lua_*`: the HAL does not know that an interpreter exists.
- **Never** block the kernel's task for more than a hardware operation costs; what takes long goes to an
  auxiliary task and comes back as an event or a promise.
- **Never** allocate dynamic memory: fixed buffers, and if there are none, an error.
- Errors are returned as a value, they are not hidden.
- A hardware read is not repeated in a loop inside a call: if the chip does not answer, it is said.
- A driver does not decide **what** has to be done with the hardware; that is the kernel's. The driver says what it
  can do and what it costs.

## mDNS, on every band with a radio (1.1.9)

The owner: *"MDNS FOR ALL THE BOARDS THAT HAVE WIFI"*. **It is not new hardware and it is not a piece per band**: the `espressif/mdns`
component travels with the project and what each environment declares with `-DLUNOK_MDNS=1` is that it starts it. `esp32_mdns()` gives it
only if the header is there (`__has_include(<mdns.h>)`), that is, a band that does not declare it breaks nothing: what it does is
**not offer** the `mdns` table to Lua, and an app that asks for it in the manifest is refused with its reason (`needs the mDNS
announcement, which this band does not carry (LUNOK_MDNS)`), which is what happened with the `cameras` app on the T5S3 before
this line (docs/30, docs/40).

