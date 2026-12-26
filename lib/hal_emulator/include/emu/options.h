// Options the emulator accepts on the command line. See docs/85-emulator.md.
#ifndef LUNOK_EMU_OPTIONS_H
#define LUNOK_EMU_OPTIONS_H

#include <stdint.h>

#include "hal/hal.h"

// **The disk this binary was built to read**, given by its environment (`platformio.ini`): every build has its
// own, `build/disk/<env>`, which `tools/make_disk.py` assembles from `data/` and the apps of `apps/` (docs/80).
// The emulator and the tests are two builds and do not share a disk, so one cannot write over what the other is
// about to read (docs/85).
#ifndef LUNOK_DISK_DIR
#define LUNOK_DISK_DIR "build/disk"
#endif

namespace emu {

// **Every field has a default, and that is not tidiness**: this is a plain struct with no constructor, so
// `Options opts;` used to be whatever the stack had — and a garbage `dump` in it is a picture of the glass
// (518 415 bytes of it) written to a garbage file name on every paint. That is how the root of the
// repository filled with files on 8/11, from five test files and one line of `tearDown` that were sure the
// stack was clean (docs/85). A default of `= 0` here is the same as the global `g_options`, which is
// zero-initialised, so nothing behaves differently: it just cannot come out as rubbish any more.
struct Options {
  // Where the emulator keeps the memories that are **not a volume**: the key-value store
  // (`<state_dir>/nvs`, one file per key) and, when they exist, the RTC RAM and the FRAM. nullptr
  // means "the same directory as the disk", which is what a test wants: everything of one run in
  // one place it can wipe (docs/85).
  const char* state_dir = nullptr;
  // The directory that **is** the emulated flash volume, or nullptr for `<fs_dir>/littlefs`. **nullptr is
  // the default here and the disk of the build is the binary's default** (`main_host`, `LUNOK_DISK_DIR`):
  // `data/` plus the apps this build carries, assembled by `tools/make_disk.py`, so what a person edits is
  // what the emulator runs and nothing has to be copied. A test builds its own options and wants the volume
  // next to `fs_dir`, which is where it copied its fixtures — with the build's disk as the default of this
  // struct, every suite read the repository's disk and its own copy was never looked at (found the 4/11
  // with `test_img`: five pictures that were there and an emulator that said they were not) (docs/85).
  const char* flash_dir = nullptr;
  const char* fs_dir;    // where the emulated disks live
  // Which board this emulator is, by the name the board has in platformio.ini. nullptr is
  // the default (`board::default_model()`, the ATOM): an app asks `sys.board` and gets a
  // board that exists, never a name invented by the system (docs/50, docs/85).
  const char* board = nullptr;
  // The card in the slot: the directory that is its volume, or nullptr for a board with
  // an empty slot —which is a board with no `/sd` at all, the same as the real one
  // (docs/70, docs/85). A card's data is somebody's, so the emulator never invents one.
  const char* sd_dir = nullptr;
  // What the fake battery reads, in millivolts, or 0 for a board with no battery to
  // report. The percentage is the curve of a cell and not a second number to set, so the
  // emulator cannot say 3,9 V and 100 % at once (docs/50, docs/85).
  int32_t battery_mv = 0;
  // **El corrent de la cel·la, en mil·liamperes** (0.190.155, `--battery-ma`): negative while the cell feeds the board, which is
  // the direction the gauge of the T5 S3 Pro counts and the number that explains the slope of the battery's chart. Zero is a
  // board that is neither charging nor doing much — and it is the default, porque un corrent inventat seria un pendent inventat
  // (docs/50, docs/85).
  int32_t battery_ma = 0;
  // **The temperature of the cell, in tenths of a degree** (0.190.156, `--battery-temp-c`): the gauge of the T5 S3 Pro has a sensor on
  // the cell and the emulator had no way to say it. Zero is «this run does not say», which is what a board without the part would
  // answer too (docs/50, docs/85).
  int32_t battery_temp_c10 = 0;
  // **A battery lent by the machine the emulator runs on** (`--battery-host`): its percentage on the curve
  // of the board's cell, which is 1150 mAh and full at 4,2 V (docs/85). Off by default, because a test
  // that changed its answer with the hardware of whoever runs it is not a test.
  bool battery_from_host = false;
  // **The board plugged in** (0.189.56, `--charging`): a board that is being fed says so with the bolt of the battery figure and
  // with the mark of the port, and there was no way to put the emulator on a cable —the real Paper cannot tell either, and
  // the field was a `false` written in the model—, so the two drawings had no case that could be looked at. It says nothing
  // about the charge: `battery_mv` is still the cell of the board (docs/50, docs/85).
  bool charging = false;
  // **And the cable with the cell full** (0.192.12, `--charge-done`): the hardware has a third state that `--charging` cannot say —a cable in and
  // a cell that is full, which the BQ25896 answers as `done` and not as charging— and it is exactly the state in which the mark of the port
  // of the bar used to go dark with the cable in (the owner: *«And why is the usb icon not seen when it is plugged in?»*). A cable is in, the cell
  // is not filling, and the two drawings of the strip have their case to look at (docs/50, docs/85).
  bool charge_done = false;
  // **The strip of a demonstration** (0.189.57, `--signs`): the five icons of the bar lit at once. The ones of the signal cannot all be
  // lit for real in a single run —the provisioning wants the Bluetooth, the NTP wants the network and the timer is a queue
  // of alarms—, and looking at the whole strip is what a person wants to do when he touches it (docs/50, docs/85).
  bool signs = false;
  // **How the pixels are sent to the screen** (0.189.66, `--flush rows|burst|2bit`): the three ways of the board, modelled with
  // their three prices, so a person can see what a burst buys before the driver of the Paper has been measured. It is the
  // setting the glass is born with; `panel flush` changes it while the run goes on (docs/50, docs/85).
  hal::FlushStyle flush = hal::FlushStyle::kRows;
  const char* script;    // batch file, or nullptr
  const char* run_app;   // app to start, or nullptr
  int64_t now_epoch;     // 0 = no epoch at all (source "none"), like a board that
                         //     never synced; anything else is the start time
  int32_t mem_cap_kb;    // 0 = board default
  // How much earlier than its hour the emulator comes back from a sleep, in milliseconds: zero is the
  // honest clock and anything else is a sleep that was cut short —a finger on the button, a cable
  // that blinked— so the case where the board never reaches its hour can be tried on the PC
  // (docs/60, docs/85).
  int32_t wake_early_ms = 0;
  // The speed of the serial port, in baud: the console is stdin/stdout, but the board's UART is a
  // wire at 115200 and a screen that appears instantly here is a screen a person waits a third of a
  // second for there (docs/85). -1 is the board's speed, 0 is no wait at all, which is what a test
  // wants — its console is a file, not a wire.
  int32_t baud = 0;
  uint32_t time_scale;   // 1 = real time
  uint32_t seed;         // 0 = seed from the system
  bool verbose;          // mirror the log to the console
  // A board with a glass. **Off in `Options()`, which is what a test builds**: the binary turns it on
  // when the model has one (`Model::glass`, the Paper) and `--no-display` takes it away, because an emulator
  // of a Paper with no screen is a board nobody can buy (docs/85). The glass is the Paper's: 960x540
  // and four bits per pixel.
  bool display = false;
  // **A window with the glass in it**, for the runs that are looked at instead of read: it needs the
  // glass (`--display` is turned on with it) and it changes nothing of what the emulator simulates —the
  // window is a way to look, and the ink is still not there (docs/85).
  bool gui = false;
  // **How big the page is in the window** (`--gui-scale`): zero is the smallest scale that fits the
  // screen, which is what a window nobody sized wants, and 1 to 4 is the size the run asked for even when
  // the page would fit bigger — 2 is the page at half (docs/85).
  uint8_t gui_scale = 0;
  // **A picture of the glass on this machine's disk** (`--dump <file>`, a PGM of eight bits per pixel): every
  // paint writes the whole page over the file, so the last one is the screen the run ended with. It is how the
  // look of this system is looked at from a session that has no window, and it changes nothing of what the
  // emulator simulates (docs/85).
  const char* dump = nullptr;
  // **Whether the glass moves ink or switches pixels.** On —one— a paint takes what the mode takes, a
  // `du` keeps a quarter of the page before it and the traces add up; off —zero— a paint is instant and
  // exact, which is what a test wants and what the emulator was before this (docs/85). `main` turns it on.
  int32_t ink = 0;
  // **A board with a touch panel**: the same as the glass —off in `Options()` and on in the binary when
  // the model has one (`Model::touch`, the Paper)— and `--no-touch` takes it away. Without it the model's
  // panel is a chip that does not answer, and `sys.caps().touch` says so (docs/50, docs/85).
  bool touch = false;
  // How often the panel reports, in milliseconds: **0 is the chip's own** (10 ms, the datasheet's and
  // a measurement the board still owes, docs/95 E-6). A larger number is a chip slower than the turn of
  // the kernel, which is the hardware problem a caller that polls too fast has to survive (docs/85).
  int32_t touch_scan_ms = 0;
  // **The line through which the panel warns** (0.188.0): the GT911 of this board pulls INT down when a scan has a frame, and
  // a driver that listens to it reads nothing —not even the status— on a turn where nobody warned. On by default because
  // that is what the board has; `--no-touch-int` is the glass of a driver that has to ask, which is the model of 0.174.4 and
  // the one `--touch-scan` is about (docs/50, docs/85).
  bool touch_interrupt = true;
  // **A chip that does not say its size** (0.192.33): the board, on coming back from a deep sleep, showed a touch that gave frames and said
  // that its screen was `0x0` —the configuration was not in the register yet when it was read—, and the turn of the frame refused every finger: the
  // two cards of the system dead and the pages working. The model can imitate it because this is the repair that has to be tried:
  // the kernel cannot depend on what the chip says (docs/50, docs/85, docs/95).
  bool touch_frame_zero = false;
  // **Whether the emulator pays the time the hardware takes.** On —the binary— a read of the disk sleeps
  // what the flash sleeps, a paint sleeps the bus and the ink, a read of the panel sleeps its three
  // transactions and the console goes out at the speed of the UART: that is what makes a run with
  // `--gui` cost what the board costs. Off —`--no-delay`, and every test— the model is the same one and
  // only the clock is skipped, which is what a test that is not about time wants (docs/85).
  bool delays = false;
  // **The monotonic of this IDF does not count the naps** (0.190.77): the model of the owner's board, where `esp_timer_get_time()`
  // advances only by the cost of entering and leaving a light sleep. It is off by default —the clock of this band counts everything—
  // and a run that wants the board's arithmetic turns it on (docs/50, docs/85, docs/95).
  bool mono_skips_naps = false;
  // **A glass that says no like the panel of the Paper** (`--ink-refuse`, 0.118.2): the driver of the board refuses a
  // paint that arrives while another one is still moving ink (`wait_paint`, three seconds), and an emulator that always
  // waits cannot tell a caller that waits for the ink from one that gets lucky. On, `flush` answers false with the
  // driver's own reason while the ink of the paint before is running; the callers that are right wait and ask again
  // (docs/50, docs/85).
  bool ink_refuse = false;
  // **A glass that keeps its times and leaves nothing behind** (`--ink-clean`): the ink still takes what its quality takes, the
  // blinks and the bus are the panel's, but every paint lands exactly on the level it asked for —no trace of the page
  // before, no dirt and no grain—, which is what a window wants to show the page as the app drew it (docs/85).
  bool ink_clean = false;
  // **The glass of the run** (`--glass <w>x<h>`, 26/12/2026): the panel's own frame, in the
  // landscape orientation a board has it (the T5S3 is 960x540) which the kernel turns a quarter to
  // the page. Zero is the model's glass; the Android band passes the screen of the phone measured
  // at 9.2 px/mm, so the page has the proportions of the phone and fills it (docs/85).
  int32_t glass_w = 0;
  int32_t glass_h = 0;
  // **A board that was never unplugged** (`--persist`): the run starts where the run before it left
  // the board. The key-value store is flash and is kept either way, the FRAM is not volatile and is
  // kept too, but the **RTC RAM** dies with the power —so a model without a coin cell starts it at
  // zero— and the hour of a board without a clock chip dies with it as well. With this on, the RTC
  // RAM and the hour are the ones of the run before, which is what a reset does to the chip and what
  // a cold start does not (docs/60, docs/85).
  bool persist = false;
  // **The hour and the zone of this PC** (`--host-time`, 0.194.x): the run starts at the hour of the machine it runs on
  // and writes that machine's offset into the board's own store (`cfg/tz`, docs/60), which is what a person who pressed
  // Sync and picked their zone would have. **Off in `Options()`, which is what a test builds** —a test whose board
  // changed with the clock of whoever runs it is not a test— and the binary turns it on, like the glass and the
  // fingers of the model (docs/85).
  bool host_time = false;
  // **What one instruction of the app costs at 160 MHz**, in nanoseconds: zero is an emulator that does not
  // price the app's own code. It is the number that makes a loop cost here what it costs on the glass,
  // and it is the model's —a measurement of this board's interpreter is still owed (docs/95)—
  // (docs/85).
  int32_t lua_ns_160;
  // The network of this band is a fake and it says so (docs/85): connecting
  // takes wifi_ms of simulated time and goes nowhere. `wifi_absent` is a board
  // with no radio at all, `wifi_fail` a network that refuses.
  int32_t wifi_ms = 0;
  bool wifi_absent = false;
  bool wifi_fail = false;
  // **The camera and the web service of the model** (1.1.0, docs/47, docs/85): the fake sensor can be taken out (`--no-camera`) and the
  // server listens on a port of the host, so that a real `curl` can talk to the real camera that this app is. The
  // zero means that it listens nowhere.
  bool camera_absent = false;
  int32_t web_port = 8080;
  // **The only network this fake radio knows** (0.200.47): with a name, every other one is a network that is not there
  // —`NO_AP_FOUND`— and the one named comes up. It is what makes it possible to try the turn through the list, which is what cannot be
  // seen with a radio that always says yes (docs/85).
  const char* wifi_only = nullptr;
  // **A radio that refuses and says why** (0.118.10): when it is not nullptr, a scan and a provisioning
  // are turned down and `last_error()` answers this sentence, which is what a real driver does with the
  // name of the framework's error. It is how the emulator checks that the reason of the hardware reaches
  // the person at the prompt instead of a `E_BUSY` that hides four different faults (docs/85).
  const char* refuse_why = nullptr;
  // How many networks the fake radio sees in a scan. Zero is a board in a field
  // and it is the case that broke the promise: an empty scan answers 0 (docs/85).
  int32_t scan_count = 0;
  // Provisioning of this band is a fake too: the access point is up for prov_ms,
  // then the network it "receives" is the one these options say unless
  // prov_never is set, which is a board nobody ever provisions (docs/85).
  int32_t prov_ms = 0;
  const char* prov_ssid = nullptr;
  const char* prov_pass = nullptr;
  bool prov_never = false;
  bool prov_fail = false;
  // **The page of this band is the one the address really answers**: the emulator hands the URL to
  // `curl` and the body and the status come back from the wire, with the certificate checked
  // against the roots of this machine (docs/85). `http_fake` puts the canned page back — and the
  // other four options are that same canned page: after http_ms it answers http_status with
  // http_body (or a line naming the address when nothing was set), and `http_fail` is a server
  // that never answers.
  bool http_fake = false;
  int32_t http_ms = 0;
  int32_t http_status = 0;
  const char* http_body = nullptr;
  bool http_fail = false;
  // The IMU of this band is a fake like the rest: it answers what these options say,
  // and `imu_fail` is a chip that does not answer at all (docs/85). Acceleration in
  // g, turn rate in degrees per second, temperature in degrees Celsius.
  bool imu_fail = false;
  float imu_ax;
  float imu_ay;
  float imu_az;
  float imu_gx;
  float imu_gy;
  float imu_gz;
  float imu_celsius;
  // The air, for the model that has an SHT30: the two numbers a reading returns, and
  // `env_fail` for a chip that does not answer at all (docs/85).
  bool env_fail = false;
  float env_celsius;
  float env_humidity;
  // **The Bluetooth radio of this band** (0.190.200, the owner: *«that way we can measure everything in detail and make the emulator more realistic»*): the
  // model that carries the radio in the build (the ATOM, and the Matrix, which is the same firmware) has one here, with invented devices in the air.
  // `--no-bt` is a board without a radio, `--bt-fail` a stack that does not start, `--bt-scan` how many devices a scan finds (four,
  // and zero is an empty room), `--bt-connected` a phone at the other end of our keyboard and `--bt-type` what that phone writes
  // when the link is made —the whole path of the report up to the line editor, without a real keyboard in hand— (docs/50, docs/85).
  bool bt_absent = false;
  bool bt_fail = false;
  // **And a board that does not fit** (0.200.70): `--bt-nomem` refuses the first attempt saying that what was missing was the memory and lets the
  // following ones through, which is exactly what the chip does when the kernel restarts the board with the heap empty —the first attempt does not fit and
  // the second one does—. `--wifi-nomem` does the same with the other radio, and the two are what make a silent restart provable on the PC (docs/50, docs/85).
  bool bt_nomem = false;
  bool wifi_nomem = false;
  // **And a board where it never fits** (0.200.70): `--nomem-always` refuses every attempt with the memory, which is the branch of «it cannot
  // be brought up» —the system has to say it and leave the system as it was, without restarting again— (docs/50, docs/85).
  bool nomem_always = false;
  // **A board that cannot cut its own current** (0.191.9, the owner: *«if it cannot be switched off while plugged in, simply do not show the button»*): the
  // emulator's models say whether the supply can be cut (`powers_off`), and the boards with a glass can all do it —which is why nothing
  // could test the one thing that matters, a key that must not be painted—. With this, the T5S3 plugged in can be imitated: the charger
  // holds the board and the system must not show any shutdown (docs/50, docs/85).
  bool cannot_power_off = false;
  // **And a board that refuses the way down** (0.191.11): a deep sleep has three ways to say no —no door that could be armed, a chip that did
  // not take them, an hour that went past—, and what the kernel does with what it has already prepared depends on this answer: take the drawing of the
  // sleep away and give the page back. No model of this band could say no, so that path could not be seen (docs/50, docs/85).
  bool cannot_sleep = false;
  int32_t bt_peers = 0;
  bool bt_connected = false;
  const char* bt_type = nullptr;

  // **The case with the circle under the screen** (0.190.288): a case that answers yes to `a_button_under_the_glass`, which is what the T5S3
  // does and what no model of this emulator has —the Paper does not have one and the ATOM has no screen—. Without it, the false button of the front cannot be
  // tried on the PC at all (docs/50, docs/85).
  bool button_under_the_glass = false;

  Options();
};

const Options& options();
void set_options(const Options& opts);

// **A canned answer for one address** (0.88.6): `http_fake` puts the same page back for every URL, which is a page and
// not a chain —an install of an app asks for the listing of the app, the listing of each of its folders and every one of
// its files, and each of those is its own answer—. The answers are asked in the order they were given and the first
// whose `key` appears in the address wins, body and status included; with none of them the canned page of the options is
// what answers. A body of up to `kHttpAnswerCap` bytes is copied, so a test can build it in a local. Cleared with
// `http_canned_clear`, which is what a test does before its own chain (docs/85).
// **A body of the fake wire fits a listing of a real app**: the answer of the contents API for an app of ten folders is
// about six hundred bytes, and the cap used to be five hundred and twelve —a listing that does not fit is refused and
// not cut, so the cap is the one that has to grow (docs/30, docs/85).
const uint16_t kHttpAnswerCap = 1024;
// **As many answers as an app needs to be installed**: the listing of the app, a listing per folder and a body per file.
// The app of the test of the whole chain has ten folders and twelve files, which is twenty-three, and the list is of
// twenty-four so that the test is not the ceiling (docs/85).
const uint8_t kMaxHttpAnswers = 24;
bool http_canned(const char* key, const char* body, int32_t status);
void http_canned_clear();

// The keys of this band are the test's to press: there is no finger on a PC, and a
// scripted press is what makes the path through the kernel runnable (docs/85).
// Key 0 is the main one —the ATOM's only button, the Paper's middle key— and the
// emulator has three, so a board with more than one can be tried on the PC.
void press_button(bool down);            // key 0
void press_key(int key, bool down);      // 0, 1 or 2

// **The buttons of the case that are not keys of the system** (0.192.7, the owner: *«Always define the buttons and show them in the emulator. Even if
// they are buttons that do not serve to program the ESP32, they are useful to emulate the operation.»*):
//
//   - **`press_reset()`** is the `RESET`: the `EN` pin of the chip. It does not go through the system —no goodbyes nor saved session, which is what a real reset
//     does— and the main thread sees it and does a `kernel::boot` again (`take_reset()`).
//   - **`press_boot()`** is the `BOOT` (GPIO0): the kernel does not read it as a key, but the chip **does** see it when it sleeps, so
//     it counts as a press for the wait of the sleep and for nothing else (docs/50, docs/85).
void press_reset();
void press_boot();
bool take_reset();
bool button_down();                      // key 0
bool key_down(int key);
// **How many times a key has been pressed in this run** (0.190.66): the state of a key is not enough for a chip that is asleep
// —a press and a release inside one wait would leave the level where it was—, so what counts is the number of falls,
// which is what the wait of the sleep looks at to know whether a key has woken it (docs/85).
uint32_t key_presses();

// What the fake light is showing. A test asks the band and not the kernel, so a
// policy that never paints is caught (docs/85).
uint8_t led_red();
uint8_t led_green();
uint8_t led_blue();
uint32_t led_frames();
// One light of the fake panel, for the tests of a board with more than one. False
// when there is no such light (docs/85).
bool led_pixel(uint32_t index, uint8_t& r, uint8_t& g, uint8_t& b);

// Moves the emulator's clock forward without waiting. It is the only way a test can watch a
// five-second breath in a millisecond, and it moves **the same clock the kernel reads**,
// so the effect and the turn that paints it agree (docs/30, docs/85).
void advance_ms(int64_t delta);

// **How many times the start has taken the current of the board** (0.189.24): a PC has no pin that holds its
// own supply, and what can be measured is that the kernel asks for it **before anything else** —which is
// what the Paper board needs and what its factory firmware does at the first instruction— (docs/50, docs/85).
uint32_t held_the_power();

}  // namespace emu

#endif  // LUNOK_EMU_OPTIONS_H
