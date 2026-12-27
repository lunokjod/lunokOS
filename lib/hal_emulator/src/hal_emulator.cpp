#include <chrono>
#include <ctime>
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <sys/wait.h>
#include <unistd.h>

#include "emu/camera.h"
#include "emu/web.h"
#include "hal/hal.h"
#include "hal/log.h"

#include "board/identity.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "emu/options.h"
#include "emu/gt911.h"
#include "emu/gps.h"
#include "emu/hostbattery.h"
#include "emu/hostnotifications.h"
#include "emu/hostlauncher.h"
#include "emu/hostaccess.h"
#include "emu/hostclip.h"
#include "emu/hostmic.h"
#include "emu/hosttime.h"
#if defined(__ANDROID__)
#include "emu/hosthttp.h"
#endif
#include "emu/lora.h"
#include "emu/gui.h"
#include "emu/memories.h"
#include "emu/model.h"
#include "emu/sleep.h"
#include "emu/surface.h"
#include "emu_nvs.h"
#include "emu_storage.h"
#include "pal/pal.h"

// **How many times the kernel has taken the current of the board** (0.189.24): a PC has none to hold, and what a
// test can measure is that the call is there and that it is made before anything else (docs/50, docs/85). It lives at the file's
// own scope because the platform is one namespace and the counter a test reads is another.
static uint32_t g_held_the_power = 0;

namespace emu {
namespace {

Options g_options;

// **What the last page that went out carried** (26/12/2026, the DeepSeek chat): the body of a POST and its headers, kept
// as they were sent so a case can say the JSON and the `Authorization` went out whole (docs/85).
const int kAskedHeaders = 2;
// **The same cap the kernel was given** (27/12/2026): the two buffers of a POST of this board are the size the build
// says, which is two kilobytes by default and sixteen on the emulator and the phone (docs/30, docs/50).
#ifndef LUNOK_POST_CAP
#define LUNOK_POST_CAP 2048
#endif
char g_asked_body[LUNOK_POST_CAP + 1] = {0};  // the cap and the terminator
// **And the address it went to** (27/12/2026): the speech service is a path of its own and a case that only weighed the
// body could not say the recording went to `/v1/tools/asr` and not to the chat (docs/86).
char g_asked_url[192] = {0};
int g_asked_header_count = 0;
char g_asked_name[kAskedHeaders][32] = {{0}};
char g_asked_value[kAskedHeaders][160] = {{0}};

}  // namespace

// **The canned answers of the fake wire**, one per address (0.88.6): a page is one answer and a chain of downloads is
// many, and the first key that appears in the address is the one that answers. The bodies are copies, so a test can
// build them in a local or in a static buffer of its own (docs/85).
namespace {
struct Answer {
  char key[96];
  char body[kHttpAnswerCap];
  int32_t status;
  bool used;
};
Answer g_answers[kMaxHttpAnswers];
uint8_t g_answer_count = 0;

const Answer* answer_for(const char* url) {
  if (url == nullptr) return nullptr;
  for (uint8_t i = 0; i < g_answer_count; ++i) {
    if (g_answers[i].used && strstr(url, g_answers[i].key) != nullptr) return &g_answers[i];
  }
  return nullptr;
}

// **An answer that does not fit is refused and not cut**: half a listing would be an install that fails for a reason
// that is not the one the test is about, and a body cut in the middle is a page that looks real (docs/85).
bool copy_into(char* out, size_t cap, const char* in) {
  const size_t len = strlen(in);
  if (len >= cap) return false;
  memcpy(out, in, len + 1);
  return true;
}
}  // namespace

bool http_canned(const char* key, const char* body, int32_t status) {
  if (key == nullptr || body == nullptr || g_answer_count >= kMaxHttpAnswers) return false;
  Answer answer = {};
  if (!copy_into(answer.key, sizeof(answer.key), key)) return false;
  if (!copy_into(answer.body, sizeof(answer.body), body)) return false;
  answer.status = status;
  answer.used = true;
  g_answers[g_answer_count] = answer;
  ++g_answer_count;
  return true;
}

void http_canned_clear() {
  for (uint8_t i = 0; i < kMaxHttpAnswers; ++i) g_answers[i] = Answer();
  g_answer_count = 0;
}

Options::Options()
    : state_dir(nullptr),
      flash_dir(nullptr),
      fs_dir("emulator"),
      board(nullptr),
      sd_dir(nullptr),
      battery_mv(0),
      battery_ma(0),
      battery_temp_c10(0),
      battery_from_host(false),
      script(nullptr),
      run_app(nullptr),
      now_epoch(0),
      mem_cap_kb(0),
      wake_early_ms(0),
      baud(-1),
      time_scale(1),
      seed(0),
      verbose(false),
      // **The three fields of the glass that were left to whatever the stack held**: `display` and `gui`
      // have been read before ever being written, and the ink is off here —a test wants a paint that is
      // instant and exact— and turned on by `main`, which is what a person wants (docs/85).
      display(false),
      gui(false),
      gui_scale(0),
      ink(0),
      // **The panel of the emulator is off unless the run asked for it**: an emulator nobody is touching does
      // not read a bus once a turn, and a test wants a board that answers nothing here (docs/85).
      touch(false),
      touch_scan_ms(0),
      // **The times of the hardware are not paid unless the run asks for them**: a test wants the model
      // and not the clock, and `main` turns them on for the binary —`--no-delay` leaves them off (docs/85).
      delays(false),
      // **A cold start unless the run says otherwise**: the RTC RAM of a model without a coin cell is
      // wiped, which is what unplugging the board does (docs/85).
      persist(false),
      // **The app's own code is CPU time and it is not free on the glass**: sixty nanoseconds an
      // instruction at 160 MHz is the model's number, and `main` turns it on with the rest of the times
      // (-1 is "the emulator's own number" and 0 is "free") (docs/85).
      lua_ns_160(-1),
      wifi_ms(300),
      wifi_absent(false),
      wifi_fail(false),
      refuse_why(nullptr),
      scan_count(1),
      prov_ms(2000),
      prov_ssid("casa"),
      prov_pass("secret"),
      prov_never(false),
      prov_fail(false),
      // **The page is the real one unless the run asks for the canned one** (docs/85).
      http_fake(false),
      http_ms(50),
      http_status(200),
      http_body(nullptr),
      http_fail(false),
      imu_fail(false),
      // Flat on a table, which is the reading an app that starts must survive.
      imu_ax(0.0f),
      imu_ay(0.0f),
      imu_az(1.0f),
      imu_gx(0.0f),
      imu_gy(0.0f),
      imu_gz(0.0f),
      imu_celsius(25.0f),
      env_fail(false),
      // A room, which is the reading an app that starts must survive.
      env_celsius(25.0f),
      env_humidity(50.0f),
      // **The radio the model carries is born on, with four devices in the air**: an emulator of the ATOM without the radio is a board that
      // does not sell itself, and an empty scan does not say whether the path works (docs/50, docs/85).
      bt_absent(false),
      bt_fail(false),
      bt_peers(4),
      bt_connected(false),
      bt_type(nullptr) {}

const Options& options() { return g_options; }

void set_options(const Options& opts) { g_options = opts; }

const char* active_board() {
  const char* asked = g_options.board;
  if (asked == nullptr || asked[0] == '\0') return board::default_model();
  // A name that is not one of the models is not a board this emulator can be, and the
  // option is checked when it is parsed; this is the belt for a caller that set the
  // struct by hand, and the default is the honest answer there too.
  for (uint32_t i = 0; i < board::models_count(); ++i) {
    const char* name = board::model(i);
    if (name != nullptr && strcmp(name, asked) == 0) return name;
  }
  return board::default_model();
}

namespace {
// The emulator has three keys: key 0 is the ATOM's only button and the Paper's
// middle one, and keys 1 and 2 are the Paper's sides (docs/50, docs/85).
const int kEmuKeys = 3;
bool g_key_down[kEmuKeys] = {false, false, false};
// **The ways down counted** (0.190.66): the state of a key is not enough for a sleeping chip, which is what sees is an edge.
uint32_t g_key_presses = 0;
// **The RESET of the case asked for and not attended to yet** (0.192.7): a flag and not a call, because whoever has asked for it is the window and who
// can attend to it is the thread that makes the turns.
bool g_reset_requested = false;
}  // namespace

// **The usual key goes through the same path**: if not, a press made with `press_button` would not count and a sleeping chip would not
// wake up with the button of the ATOM (0.190.66, docs/85).
void press_button(bool down) { press_key(0, down); }

void press_key(int key, bool down) {
  if (key < 0 || key >= kEmuKeys) return;
  // **Cada baixada compta** (0.190.66): a chip that is asleep does not see levels, it sees an edge, i una premsa i un alliberament
  // inside one single wait would leave the level as it was. The counter is what makes that press exist (docs/85).
  if (down && !g_key_down[key]) ++g_key_presses;
  g_key_down[key] = down;
}

uint32_t key_presses() { return g_key_presses; }

// **And the two buttons that are not keys of the kernel** (0.192.7): the RESET is the chip's `EN` —the main thread sees it and starts again
// (`take_reset`), and the system knows nothing of it because a real reset says goodbye to nobody—, and the BOOT of GPIO0 **does** wake a sleeping
// chip (the wait of the sleep counts presses) but **is not** a key while the board runs (docs/50, docs/85).
void press_reset() { g_reset_requested = true; }

void press_boot() { ++g_key_presses; }

bool take_reset() {
  const bool asked = g_reset_requested;
  g_reset_requested = false;
  return asked;
}

bool button_down() { return g_key_down[0]; }

bool key_down(int key) {
  if (key < 0 || key >= kEmuKeys) return false;
  return g_key_down[key];
}

// **The zone of this PC** (`--host-time`): the offset the C library has just applied to this instant in `localtime_r`,
// which is what a person reads on their own clock —summer time included— and the number that goes into the board's
// `cfg/tz` (docs/60, docs/85).
int32_t host_tz_minutes() {
  const std::time_t now = std::time(nullptr);
  std::tm local = {};
  if (localtime_r(&now, &local) == nullptr) return 0;
  return static_cast<int32_t>(local.tm_gmtoff / 60);
}

bool remember_host_zone(hal::IKeyValue* store) {
  if (store == nullptr) return false;
  const int32_t minutes = host_tz_minutes();
  const int32_t magnitude = (minutes < 0) ? -minutes : minutes;
  char tz[16];
  snprintf(tz, sizeof(tz), "%c%02d:%02d", (minutes < 0) ? '-' : '+', static_cast<int>(magnitude / 60),
           static_cast<int>(magnitude % 60));
  // **The hour of summer of the board goes off**: the offset of this PC is the one of the clock a person reads, so a
  // second hour added to it would be a zone nobody lives in (docs/60).
  return store->set("cfg", "tz", tz, strlen(tz)) && store->set("cfg", "dst", "off", 3);
}

const char* http_asked_body() { return g_asked_body; }

// **The address the last page went to** (27/12/2026): the speech service of the chat is a path of its own and a case says
// so with this instead of weighing the body and hoping (docs/86).
const char* http_asked_url() { return g_asked_url; }

int http_asked_headers() { return g_asked_header_count; }

const char* http_asked_header(const char* name) {
  if (name == nullptr || name[0] == '\0') return "";
  for (int i = 0; i < g_asked_header_count && i < kAskedHeaders; ++i) {
    if (strcmp(g_asked_name[i], name) == 0) return g_asked_value[i];
  }
  return "";
}

bool the_phone_switches_are_on(hal::IKeyValue* store) {
  if (store == nullptr) return false;
  // **The three switches of the card of the bar** —the radio, the keyboard and the sky— are the ones that a phone has
  // already on: the radio is the network of the phone and its receiver is the one the phone carries (docs/30, docs/50,
  // docs/85). **A store that has the word is a person's decision** and it is not written over, so one of the three that
  // was turned off from the Settings app stays off.
  static const char* const kKeys[] = {"wifi", "bt", "gps"};
  bool all = true;
  for (int i = 0; i < 3; ++i) {
    char word[8] = {0};
    size_t len = 0;
    if (store->get("cfg", kKeys[i], word, sizeof(word) - 1, len) && len > 0) continue;
    if (!store->set("cfg", kKeys[i], "on", 2)) all = false;
  }
  return all;
}

}  // namespace emu

namespace hal {
namespace {

// **What a byte of the internal I2C costs**: the bus runs at 100 kHz and a byte is nine bits on it —the
// eight of the data and the acknowledge—, so ninety microseconds, which is the number the GT911's
// transactions and the FRAM's pages already come from (docs/50). The address, the start and the stop are
// part of the count of the bytes a transaction moves.
const uint32_t kI2cByteUs = 90;

// What a transaction of that bus costs, in microseconds.
uint32_t i2c_us(uint32_t bytes) { return bytes * kI2cByteUs; }

// **What the BM8563 moves when the hour is read or written**: the register and the seven bytes of the
// time, at ninety microseconds a byte (docs/50, docs/60).
const uint32_t kRtcBusBytes = 10;

// The hardware of this emulator is `emu::model()`, which is the model `--board` named: one list and
// not two, because an emulator that answers for another board teaches the wrong thing (docs/85).
int64_t mono_ms() {
  const auto now = std::chrono::steady_clock::now().time_since_epoch();
  return std::chrono::duration_cast<std::chrono::milliseconds>(now).count();
}

// **The wall clock of this PC**, which is what a time server on the other side of the radio would say: `system_clock` and not
// `steady_clock`, because the second one is the counter that never jumps (docs/85).
int64_t wall_ms() {
  const auto now = std::chrono::system_clock::now().time_since_epoch();
  return std::chrono::duration_cast<std::chrono::milliseconds>(now).count();
}

// The PC has one clock and it is the host's. The epoch is the one `--now` says,
// and **only** that one: without `--now` the emulator is a board that never
// synced, so the epoch is 0 and the source is "none", the same as the real board
// (docs/85). The monotonic counter is the host's either way.
class HostClock : public IClock {
 public:
  HostClock()
      : mono_start_(mono_ms()),
        epoch_base_(0),
        scale_(1),
        known_(false),
        pinned_epoch_(emu::options().now_epoch),
        pinned_host_(emu::options().host_time) {
    const emu::Options& opts = emu::options();
    scale_ = (opts.time_scale > 0) ? opts.time_scale : 1;
    if (opts.now_epoch > 0) {
      epoch_base_ = opts.now_epoch * 1000;
      known_ = true;
      return;
    }
    // **The hour of this PC** (`--host-time`, 0.194.x): the board starts at the hour of the machine the emulator runs
    // on, as a board a person has just synchronised. `--now` still rules over it —a run that says what day it is tells
    // the board— and the hour of the last run is only read when the run asks for a board that was never unplugged
    // (docs/60, docs/85).
    if (opts.host_time) {
      epoch_base_ = wall_ms() - elapsed_ms();
      known_ = true;
      return;
    }
    // **The hour a board comes back with**: a chip with a coin cell behind it kept it while the board
    // was off, and `--persist` is a board that was never unplugged at all, so the run starts at the
    // hour the run before left. A board with neither starts at zero —a board nobody has set— which is
    // what the emulator did before and what the hardware is (docs/50, docs/60, docs/85).
    if (opts.persist || emu::model().keeps_the_hour) {
      const int64_t kept = emu::load_clock_ms();
      if (kept > 0) {
        epoch_base_ = kept - elapsed_ms();
        known_ = true;
        // **The hour is read from a chip over the I2C**: seven registers behind an address, which is
        // what the board pays once at boot (docs/50, docs/60).
        if (emu::model().keeps_the_hour && opts.delays) pal::delay_us(i2c_us(kRtcBusBytes));
      }
    }
  }

  // **The hour of the emulator may be set after this clock exists** (0.152.5): the board has one clock and so has the
  // emulator —this object is built on the first turn of the process, which the comment on `host_clock` below explains—,
  // so a case of the suite that asks for nine in the morning asked *after* the first boot had already built it with
  // the default options, and its board "never synced": the time clock opened with no day at all. The options are read
  // here, where the hour is read, and only when they have changed, because an emulator moved with `emulator_advance_clock`
  // has to keep the hour it was moved to.
  int64_t epoch_ms() override {
    const int64_t wanted = emu::options().now_epoch;
    const bool host = emu::options().host_time;
    if (wanted != pinned_epoch_ || host != pinned_host_) {
      pinned_epoch_ = wanted;
      pinned_host_ = host;
      // **`--now` rules over the hour of this PC**, and a board that asks for neither keeps what it has: the hour of
      // the chip or none at all (docs/60, docs/85).
      known_ = (wanted > 0) || host;
      epoch_base_ = (wanted > 0) ? (wanted * 1000 - elapsed_ms()) : (host ? (wall_ms() - elapsed_ms()) : 0);
    }
    return known_ ? (epoch_base_ + elapsed_ms()) : 0;
  }
  // **The monotonic of this IDF does not count a nap** (0.190.77): on the board `esp_timer_get_time()` advances only by what entering
  // and leaving the sleep costs, and the `esp_timer_private_advance` that the IDF is supposed to do is not what this build of the core
  // does — the owner's board made 4 002 naps and its quiet counter had not reached half a minute (docs/50, docs/95). The model of this
  // bench can say it, and then the counter of the quietness can only be honest if it looks **also** at the hour (docs/85).
  int64_t monotonic_ms() override { return elapsed_ms() - nap_skew_ms_; }

  bool set_epoch_ms(int64_t ms) override {
    if (ms < 0) return false;
    epoch_base_ = ms - elapsed_ms();
    known_ = true;
    // **Writing the hour is writing a chip**: the board's `RtcClock` puts it in the BM8563 over the I2C
    // on every change of the epoch, and that is a transaction of ten bytes (docs/50, docs/60).
    if (emu::model().keeps_the_hour && emu::options().delays) {
      pal::delay_us(i2c_us(kRtcBusBytes));
    }
    return true;
  }

  // The wake is a promise this band can keep: the fake power moves the clock
  // instead of stopping the PC (docs/85).
  bool arm_wake(int64_t at_epoch_ms) override {
    armed_ = at_epoch_ms;
    keeper_ = emu::model().keeps_the_hour ? "chip" : "timer";
    return true;
  }

  void disarm_wake() override {
    armed_ = 0;
    keeper_ = "none";
  }

  // **The model of the board, which is what the line of the log has to say** (0.189.149): the Paper has a clock chip behind its
  // power circuit and the ATOMs have only the SoC's timer, which is the same answer `last_wake()` gives and the same one
  // `source()` gives for the hour —the emulator of a board does not invent a keeper the board does not have (docs/85)—.
  const char* wake_keeper() const override { return keeper_; }

  WakeCause last_wake() override {
    // **What has woken the chip, said by whoever has put it to sleep** (0.190.66): when the way down has been the real model, the cause is
    // known by the wait —the hour, a key, the screen or the current coming back— and must not be deduced from the clock. In the skip model (and in
    // a way down that was cut early) there is no wait that says it, so the clock is looked at as always.
    if (slept_by_known_) {
      switch (slept_by_) {
        case emu::WakeBy::kTimer:
          // On the Paper the alarm is the chip's, so a wake that was armed is the clock's; on the ATOMs there is no chip and the
          // timer is the only thing that can have brought the board back (docs/50, docs/60).
          return emu::model().keeps_the_hour ? WakeCause::kClock : WakeCause::kTimer;
        case emu::WakeBy::kKey:
          return WakeCause::kOther;
        case emu::WakeBy::kGlass:
          return WakeCause::kTouch;
        default:
          // The current coming back, the window closing or a run that had no door: nothing says what ended it, which is
          // exactly what a board whose supply blinked answers (docs/85).
          return WakeCause::kPowerOn;
      }
    }
    const int64_t at = (slept_ > 0) ? slept_ : armed_;
    if (at > 0 && epoch_ms() >= at) {
      return emu::model().keeps_the_hour ? WakeCause::kClock : WakeCause::kTimer;
    }
    return WakeCause::kPowerOn;
  }

  // The sleep this band just did, told by the fake power: it is what makes the wake cause the timer's
  // when the hour was reached, and nothing's when it was not (docs/85).
  // **And with the chip really asleep it says too what has brought it back** (0.190.66): the wait knows, and guessing it from the clock would
  // answer «the timer» for a key that arrived two seconds before the hour.
  void note_sleep(int64_t at_epoch_ms) {
    slept_ = at_epoch_ms;
    slept_by_known_ = false;
  }
  void note_sleep(int64_t at_epoch_ms, emu::WakeBy why) {
    slept_ = at_epoch_ms;
    slept_by_ = why;
    slept_by_known_ = true;
  }

  // **And the monotonic counter goes back to zero when the chip has restarted** (0.190.68): on the board `esp_timer` starts with the firmware, and
  // `wake_error_ms` subtracts the time since the start precisely for that —what is measured of a sleep is the clock and not the firmware—.
  // If this counter went on counting, a modelled deep sleep would measure as drift all the time the process has lived. **The hour
  // does not move**: what moves is the origin, and the base is recomposed so that `epoch_ms()` does not make a jump backwards (docs/50, docs/60,
  // docs/85).
  void note_the_chip_restarted() {
    const int64_t epoch = known_ ? (epoch_base_ + elapsed_ms()) : 0;
    mono_start_ = mono_ms();
    epoch_base_ = known_ ? epoch : 0;
    // **A new run has the counter at zero**: the shift of the naps is this run's and not the process's (docs/85).
    nap_skew_ms_ = 0;
  }

  // **What a nap does not count, when the model says so** (0.190.77): what has been slept is subtracted from the monotonic one and not from the hour, which
  // is exactly what this IDF does on the board (docs/50, docs/95).
  void skip_the_nap(int64_t ms) {
    if (emu::options().mono_skips_naps && ms > 0) nap_skew_ms_ += ms;
  }

  bool can_wake() const override { return true; }

  // **The chip of the model, and which one keeps it** (0.190.153): the emulator of a board with a clock chip answers with the part that board
  // carries, so a page that says which clock keeps the samples says the truth on both sides of the cable (docs/50, docs/85).
  const char* chip_name() const override { return emu::model().clock_chip; }
  const char* chip_state() const override {
    const char* chip = emu::model().clock_chip;
    if (chip == nullptr || chip[0] == '\0') return "none";
    return emu::model().keeps_the_hour ? "ok" : "none";
  }
  const char* source() const override {
    if (!known_) return "none";
    // `rtc` is an hour that a chip with a coin cell keeps; `soc` is the board's own counter. The
    // Paper has the chip and the ATOMs do not (docs/50, docs/60).
    return emu::model().keeps_the_hour ? "rtc" : "soc";
  }

  // Both clocks jump: the epoch and the monotonic one, because the alarm queue is
  // on the monotonic side and a sleep that does not move it would leave every
  // alarm in the past (docs/60).
  void advance_ms(int64_t delta) {
    if (delta <= 0) return;
    mono_start_ -= delta / static_cast<int64_t>(scale_);
  }

 private:
  int64_t elapsed_ms() const { return (mono_ms() - mono_start_) * static_cast<int64_t>(scale_); }

  int64_t mono_start_;
  int64_t nap_skew_ms_ = 0;
  int64_t epoch_base_;
  uint32_t scale_;
  bool known_;
  // The `now_epoch` and the `host_time` of the options this clock is holding, so a change of them is noticed in
  // `epoch_ms` (0.152.5, 0.194.x).
  int64_t pinned_epoch_;
  bool pinned_host_;
  int64_t armed_ = 0;
  int64_t slept_ = 0;
  emu::WakeBy slept_by_ = emu::WakeBy::kTimer;
  bool slept_by_known_ = false;
  // Where the last arming went, for the line of the log (0.189.149).
  const char* keeper_ = "none";
};

// One clock for the whole band: the power has to move the same one the kernel
// reads, and it is built on first use because `--now` and `--time-scale` are set
// after the first static of this file runs (docs/85).
HostClock& host_clock() {
  static HostClock instance;
  return instance;
}

}  // namespace

// The emulator's clock, moved by hand. It is the only way a test can watch a five-second breath in a
// millisecond, and it moves **the same clock the kernel reads**, so an effect and the turn that
// paints it agree (docs/30, docs/85). It is here and not in `emu` because the clock is this
// translation unit's secret and the anonymous namespace is not reachable from outside.
void emulator_advance_clock(int64_t delta) { host_clock().advance_ms(delta); }

// **And the monotonic counter that the `EN` pin takes back to zero** (0.192.8): a reset is not a wake-up, and the chip's own counter starts again
// with the firmware. The hour does not move —that is what `note_the_chip_restarted` says for a deep sleep too— and the pin takes the
// same door (docs/50, docs/60).
void emulator_the_chip_was_reset() { host_clock().note_the_chip_restarted(); }


namespace {

// The board sleeps and this one does not: the virtual clock jumps to the hour it
// was told, and the wake is the timer's. There is no gauge here either, and the
// emulator says so instead of inventing a voltage (docs/85).
// The panel of the Matrix, and the colours it is showing: the fake records them
// instead of shining (docs/85). It has the twenty-five lights of the biggest light
// of the family, so an app written for the panel runs here the same as on the
// board, and a strip that is painted light by light can be checked without
// hardware.
const uint32_t kEmuLights = 25;

// **What writing a strip costs**: a WS2812 takes twenty-four bits at 1.25 us each —thirty microseconds a
// light— and then the line is held low so the chips latch the frame. The Atom has one light, the Matrix
// twenty-five, and a person sees the light appear when the strip has finished, not when the call was made
// (docs/50, docs/85).
const uint32_t kWs2812LightUs = 30;
const uint32_t kWs2812LatchUs = 80;

// **What the MPU6886 of the Matrix moves over the bus for one measurement**: the address of the chip and
// the register it is asked for, the address again and the fourteen bytes that come back (docs/50).
const uint32_t kImuReadBytes = 17;
// **What the SHT30 of the Paper takes to answer**: medium repeatability with clock stretching is four and
// a half milliseconds typical and six at most (SHT3x datasheet, tMEAS,m), and ten bytes of the bus —the
// command and the six that come back— are on top (docs/50, docs/85).
const uint32_t kSht30MeasureUs = 4500;
const uint32_t kSht30BusBytes = 10;
class FakeLed : public ILed {
 public:
  // **The paper of the light belongs to the model** (0.192.35): the light of the T5S3 is the panel's backlight —the HAL of that board says
  // `kBacklight`— and the one of an ATOM is a strip that says things. The emulator answered `kLight` for everybody, so the row
  // «Breathe while charging» of Settings came out grey on its own board, and the dim, the level and the effect of the button were not
  // (docs/50, docs/85).
  LedRole role() const override { return emu::model().backlight ? LedRole::kBacklight : LedRole::kLight; }
  uint32_t count() override { return emu::model().lights; }
  // **The ceiling belongs to the model** (0.192.35): twenty on the Matrix's panel —a PC that let 255 through would hide the limit the board
  // has— and 255 on a strip or on the PWM of a backlight. It was the Matrix's twenty for every board, which kept the T5S3's
  // illumination at eight per cent (docs/50, docs/85).
  uint32_t max_value() override { return emu::model().led_max; }

  bool fill(uint8_t r, uint8_t g, uint8_t b) override {
    for (uint32_t light = 0; light < kEmuLights; ++light) pixel(light, r, g, b);
    return true;
  }

  bool pixel(uint32_t index, uint8_t r, uint8_t g, uint8_t b) override {
    if (index >= kEmuLights) return false;
    lights_[index].red = r;
    lights_[index].green = g;
    lights_[index].blue = b;
    return true;
  }

  // **A strip is written a bit at a time and nobody is talking to it while that happens**: twenty-four
  // bits in thirty microseconds, one light after another, and the line held low after the last one so
  // the chips latch it. It is the RMT of the chip doing it with interrupts off, which is why a person
  // sees the light appear at once and the system is a millisecond older (docs/50, docs/85).
  //
  // **And what latches is what the window shows** (0.179.17): the frame goes to the face of the board in the window
  // here and not when a pixel is written, because that is when a person sees it on the board (docs/85).
  void show() override {
    ++frames_;
    const uint32_t lights = emu::model().lights;
    emu::LightColour frame[kEmuLights] = {};
    for (uint32_t light = 0; light < lights && light < kEmuLights; ++light) {
      frame[light] = {lights_[light].red, lights_[light].green, lights_[light].blue};
    }
    emu::gui_show_lights(frame, static_cast<uint8_t>((lights > kEmuLights) ? kEmuLights : lights));
    if (!emu::options().delays) return;
    pal::delay_us(lights * kWs2812LightUs + kWs2812LatchUs);
  }

  // The first light, which is all a board of one light has: the tests that ask the
  // band for "the colour" keep asking the same question (docs/85).
  uint8_t red() const { return lights_[0].red; }
  uint8_t green() const { return lights_[0].green; }
  uint8_t blue() const { return lights_[0].blue; }
  uint32_t frames() const { return frames_; }

  bool light(uint32_t index, uint8_t& r, uint8_t& g, uint8_t& b) const {
    if (index >= kEmuLights) return false;
    r = lights_[index].red;
    g = lights_[index].green;
    b = lights_[index].blue;
    return true;
  }

 private:
  struct Rgb {
    uint8_t red;
    uint8_t green;
    uint8_t blue;
  };

  Rgb lights_[kEmuLights] = {};
  uint32_t frames_ = 0;
};

// The sensor the PC does not have: it answers what the options say, so an app that
// reads it can be tried without a board, and `imu_fail` is a chip that is not there
// (docs/85).
class FakeImu : public IImu {
 public:
  bool read(float& ax, float& ay, float& az, float& gx, float& gy, float& gz,
            float& celsius) override {
    const emu::Options& opts = emu::options();
    if (opts.imu_fail) return false;
    // **The chip is behind a bus and the bus is not free**: the register address, the address of the
    // chip twice and the fourteen bytes of the measurement, at ninety microseconds a byte — a hundred
    // kilohertz, which is what this board's internal bus runs at (docs/50).
    if (opts.delays) pal::delay_us(i2c_us(kImuReadBytes));
    ax = opts.imu_ax;
    ay = opts.imu_ay;
    az = opts.imu_az;
    gx = opts.imu_gx;
    gy = opts.imu_gy;
    gz = opts.imu_gz;
    celsius = opts.imu_celsius;
    return true;
  }
};

// The air of this band, which is what the options say it is: a PC has no SHT30 and a room is not a
// test, and `env_fail` is the chip that did not answer (docs/85).
class FakeSensor : public ISensor {
 public:
  bool read(float& celsius, float& humidity) override {
    const emu::Options& opts = emu::options();
    if (opts.env_fail) return false;
    // **The chip measures while the bus waits for it**: medium repeatability with clock stretching is
    // 4.5 ms typical and 6 ms at most (SHT3x datasheet, tMEAS,m), and the command and the six bytes that
    // come back are ten bytes of a hundred-kilohertz bus more (docs/50, docs/85).
    if (opts.delays) pal::delay_us(kSht30MeasureUs + i2c_us(kSht30BusBytes));
    celsius = opts.env_celsius;
    humidity = opts.env_humidity;
    return true;
  }
};

// The button is what the test says it is, and how long it has been held is the
// host's clock, the same one the kernel counts with (docs/85).
class FakeInput : public IInput {
 public:
  uint32_t count() override { return emu::model().keys; }

  bool pressed(uint32_t key) override {
    if (key >= kKeys) return false;
    const bool down = emu::key_down(static_cast<int>(key));
    if (down && !down_[key]) started_ms_[key] = mono_ms();
    down_[key] = down;
    return down;
  }

  int64_t held_ms(uint32_t key) override {
    if (key >= kKeys || !down_[key]) return 0;
    return mono_ms() - started_ms_[key];
  }

  // **Every model has its shape, and the model says it** (0.192.6, the owner: *«the T5S3 emulator shows the buttons badly, what definition of
  // buttons does it have?»*): until today this was **the table of the dial of the Paper** —three composite keys on the right face— for any board, so
  // a model with a single key came out with the face, the place and the kind of a dial it does not have. What is answered is what the
  // board declares in its descriptor (docs/50, docs/85).
  Face face(uint32_t) override { return emu::model().key_face; }
  Spot spot(uint32_t key) override {
    // **The dial of the Paper is the only one with three places**: the other bands have one key and its place is the model's (docs/85).
    if (emu::model().keys >= 3) {
      if (key == 1) return Spot::kUp;
      if (key == 2) return Spot::kDown;
      return Spot::kCentre;
    }
    return emu::model().key_spot;
  }
  KeyKind kind(uint32_t) override { return emu::model().key_kind; }
  uint32_t group(uint32_t) override { return 0; }

 private:
  static const uint32_t kKeys = 3;
  bool down_[kKeys] = {false, false, false};
  int64_t started_ms_[kKeys] = {0, 0, 0};
};

// **What reading the battery costs on this chip**: four conversions of a twelve-bit ADC averaged, at
// about a hundred microseconds each, plus the characterisation of the channel the first time, which
// reads the eFuse (docs/50, docs/85). The numbers are the datasheet's and the driver's, not a
// measurement of this unit.
const uint32_t kAdcConversionUs = 100;
const uint32_t kAdcSetupUs = 1000;

// **The word of the supply of the phone** (26/12/2026): the vocabulary of the charger of this system
// —`no input`, `USB host`, `adapter`, `OTG`— and the two kinds Android has that it does not, a
// wireless charger and a dock (docs/85).
const char* plugged_word(int plugged) {
  switch (plugged) {
    case 1:
      return "adapter";
    case 2:
      return "USB host";
    case 4:
      return "wireless";
    case 8:
      return "dock";
    case 0:
      return "no input";
    default:
      return "adapter";
  }
}

class FakePower : public IPower {
 public:
  bool battery(int& mv, int& pct, bool& charging) override {
    // **The Android device has the cell of the phone it is running on** (26/12/2026): the reading is
    // the one the Java side handed over, live, and not the `--battery-mv` of the run (docs/85).
    if (emu::model_is("android-device")) {
      const emu::DeviceBattery device = emu::device_battery();
      if (!device.present) return false;
      pct = device.percent;
      mv = (device.mv > 0) ? device.mv : static_cast<int>(battery_mv(static_cast<uint32_t>(device.percent)));
      charging = device.charging && !device.full;
      return true;
    }
    const int32_t set = emu::options().battery_mv;
    // Zero is a board that cannot say, which is what `power.battery()` answers with nil:
    // a fake battery always at 100 % would hide every path of the real one (docs/85). And a board
    // without a gauge cannot say even when the person put a number in: the ATOMs have no cell to
    // read (docs/50).
    if (set <= 0 || !emu::model().gauge) return false;
    // **The reading is an ADC behind a divider and it is not free**: four conversions of the chip's ADC
    // at about a hundred microseconds each, and the characterisation of the channel once, which reads
    // the eFuse (docs/50, docs/85). It is paid only when the run is paying the times of the hardware.
    if (emu::options().delays) {
      static bool characterised = false;
      uint32_t us = 4 * kAdcConversionUs;
      if (!characterised) {
        characterised = true;
        us += kAdcSetupUs;
      }
      pal::delay_us(us);
    }
    mv = static_cast<int>(set);
    pct = static_cast<int>(battery_percent(mv));
    // **The cable, when the run says so** (0.189.56): `--charging` puts the board on a cable, which is the one thing of the
    // battery that the model could not say before and the mark of the port and the bolt of the figure are painted from
    // (docs/50, docs/85).
    // **And the full cell is not a charge** (0.192.12): `--charge-done` is a cable in and a BQ25896 answering `done`, so the bolt
    // of the figure is not there and the mark of the port is (docs/50, docs/85).
    // **And a board with a divider does not know whether it is charging** (0.192.35): the Paper's HAL says `charging = false` always, because a divider on
    // an ADC sees a voltage and not a current. The emulator answered the run's `--charging` on every board with a gauge, so the
    // fake Paper showed a bolt that the board cannot light (docs/50, docs/85).
    charging = emu::model().charger && emu::options().charging && !emu::options().charge_done;
    return true;
  }

  // **And the cable, which the run says with `--charging`** (0.192.12): the mark of the port of the bar comes out of here and not of `--battery-ma`, because a
  // cable is not a current: the model does not have the `done` state of the BQ25896 and what it can say is what it knows (docs/85).
  bool on_a_cable() const override {
    if (emu::model_is("android-device")) return emu::device_battery().on_cable;
    // **The cable is seen by the charger and not by the divider** (0.192.35): `on_a_cable` is the BQ25896's `VBUS_STAT` (since 1.0.3, which
    // before was the bit of a measurement and stayed stuck there), and the Paper's HAL does not
    // implement it (the interface answers false). Asking `gauge` made the Paper of the emulator lie about the mark of the port
    // (docs/50, docs/85).
    return emu::model().charger && (emu::options().charging || emu::options().charge_done);
  }

  // **What the coulomb counter would say** (0.190.155): the emulator of a board whose battery is a BQ27220 answers the two
  // numbers that a divider on an ADC cannot —the current and the capacity—, and takes them out of the cell the run has asked for and of the
  // capacity of the model, which is what the hardware has soldered there. `--battery-ma` is the current; zero is a board that is not
  // charging and not doing much, which is not the same as a gauge that cannot say (docs/50, docs/85).
  bool battery_detail(BatteryDetail& out) override {
    // **What the phone says of its cell** (26/12/2026): the current it draws or takes, the temperature
    // of its sensor and the mAh that are left on the model's cell (docs/85).
    if (emu::model_is("android-device")) {
      const emu::DeviceBattery device = emu::device_battery();
      if (!device.present) return false;
      // **The mAh are not said because Android does not say them** (26/12/2026): the capacity of a
      // cell is not in its public API, its own files answer `Permission denied` to an app and the
      // charge counter of this phone disagrees with its own percentage. The health and the cycles are
      // the same: the system gives a word for the state of the cell and nothing of a count. What is
      // unknown stays unknown and the page leaves the row out instead of printing the 3000 mAh of the
      // model (docs/85).
      if (device.current_known) out.current_ma = device.ma;
      if (device.temp_c10 > 0) out.temp_c10 = device.temp_c10;
      out.declared_full = device.full;
      return true;
    }
    // **What only a coulomb counter knows** (0.192.35): a board with a divider answers the interface's no, and it is what the HAL
    // of the Paper does. The model says it with `counts_the_charge` and not with `gauge`, which means «a battery that can be read» (docs/50, docs/85).
    if (emu::options().battery_mv <= 0 || !emu::model().counts_the_charge) return false;
    out.current_ma = static_cast<int>(emu::options().battery_ma);
    out.full_mah = static_cast<int>(emu::model().cell_mah);
    // **The cell is new in an emulator** (0.190.156): the one thing a fake board can say without lying more than it has to is that
    // its cell is whole and has never been cycled; the temperature is only said if the run asks for it, because an invented number beside
    // a measurement is the worst of the two (docs/50, docs/85).
    out.design_mah = out.full_mah;
    out.health = 100;
    out.cycles = 0;
    if (emu::options().battery_temp_c10 > 0) out.temp_c10 = static_cast<int>(emu::options().battery_temp_c10);
    if (out.full_mah <= 0) return out.current_ma != 0;
    out.left_mah = (out.full_mah * static_cast<int>(battery_percent(emu::options().battery_mv))) / 100;
    return true;
  }

  // **And the charger, which is the BQ25896 of the board** (0.190.156): with the cable, what the board sees is an adapter charging in
  // a hurry; without it, there is no input. The current that goes in comes out of `--battery-ma` when it is positive, so what the run asks
  // for the cell and what the charger says it puts there are the same number (docs/50, docs/85).
  bool charger_detail(ChargerDetail& out) override {
    // **The charger of the Android device is the one of the phone** (26/12/2026): the cable it sees, what
    // is going into the cell and whether the charge has reached the top (docs/85).
    if (emu::model_is("android-device")) {
      const emu::DeviceBattery device = emu::device_battery();
      if (!device.present) return false;
      // **What the phone says of its input, and nothing it cannot** (26/12/2026): the kind of supply
      // is `EXTRA_PLUGGED` and the state of the charge is `EXTRA_STATUS`. The volts of the cable, the
      // rail of the system and the current the charger puts into the cell are registers of the
      // BQ25896 and Android publishes none of them, so they stay unknown and the page says nothing
      // —the cell's own current is the closest thing and it is already the row of the cell— (docs/85).
      out.input = plugged_word(device.plugged);
      out.charge = device.full ? "done" : (device.charging ? "fast" : "not charging");
      out.power_good = device.on_cable;
      return true;
    }
    // **And the charger, if the board has one** (0.192.35): the BQ25896 is a chip of the T5S3 and the Paper does not carry one, so
    // the Paper answers the «no» of the interface like the real board (docs/50, docs/85).
    if (emu::options().battery_mv <= 0 || !emu::model().charger) return false;
    if (!emu::options().charging) {
      out.input = "no input";
      out.charge = "not charging";
      out.ichgr_ma = 0;
      out.vsys_mv = static_cast<int>(emu::options().battery_mv);
      out.power_good = false;
      return true;
    }
    out.input = "adapter";
    // **The state the charger knows how to say and the model did not have** (0.192.12): `--charge-done` is the full cell on a cable, which is `done` in the
    // `CHRG_STAT` del BQ25896 i no `fast` (docs/50, docs/85).
    out.charge = emu::options().charge_done ? "done" : "fast";
    out.power_good = true;
    out.vbus_mv = 5100;
    out.vsys_mv = static_cast<int>(emu::options().battery_mv) + 100;
    const int32_t asked = emu::options().battery_ma;
    out.ichgr_ma = (asked > 0) ? static_cast<int>(asked) : 350;
    return true;
  }

  bool sleep(SleepMode mode, int64_t at_epoch_ms, bool keep_the_panel = false) override {
    (void)keep_the_panel;
    const char* depth = (mode == SleepMode::kDeep) ? "deep" : "light";
    // **A board that refuses the way down** (0.191.11): the board is asked last, when the session is written, the rails are down and the
    // picture of the sleep is on the screen, and what the kernel has to do with all that is what this option exists to see. The
    // real bands have three ways of saying no —no door that can be armed, a chip that does not take them, an hour that has already
    // gone— and no model of this emulator had any of them (docs/50, docs/85).
    if (emu::options().cannot_sleep && mode == SleepMode::kDeep) {
      fprintf(stderr, "power: %s sleep refused by the board (this run stays awake)\n", depth);
      return false;
    }
    // **And a model that does not sleep never sleeps** (0.200.75): the capabilities of this band already say no and the kernel does not get here,
    // but the model is what rules and what is said is the same as with a real board with `board::sleeps()` false (docs/50, docs/85).
    if (!emu::model().sleeps) {
      fprintf(stderr, "power: %s sleep refused by the board (this board does not sleep)\n", depth);
      return false;
    }
    // **Two models, and what rules is whether this run pays for the time of the hardware** (0.190.66). With `--no-delay` —and in the whole suite—
    // the clock jumps to the hour and the chip does not stop: it is the model of always and what makes a test of ten minutes cost one
    // millisecond. With the real times the chip **sleeps**: the kernel makes no turn until an interrupt brings it back, and what brings it
    // back is the hour, a key or the screen (docs/50, docs/85).
    if (!emu::options().delays) {
      host_clock().note_sleep(at_epoch_ms);
      if (at_epoch_ms > 0) {
        const int64_t now = host_clock().epoch_ms();
        int64_t jump = (now > 0) ? (at_epoch_ms - now) : 0;
        // An emulator told to come back early does it here, which is the button of the glass and the supply
        // that blinked: the board lands before its hour and the kernel has to say so (docs/85).
        const int64_t early = emu::options().wake_early_ms;
        if (early > 0 && jump > early) jump -= early;
        host_clock().advance_ms(jump);
      }
      // To stderr and not to the console: it is this band talking about itself and
      // it must not be mixed with what the system says to a person (docs/85).
      if (at_epoch_ms > 0) {
        // **The same hour in words as the board** (0.190.269): an epoch of milliseconds is a number for a machine, and the two
        // bands say the same words so that two runs of the same script can be compared line by line (docs/50, docs/85).
        int y = 0, mo = 0, d = 0, h = 0, mi = 0, s = 0;
        hal::epoch_ms_to_civil(at_epoch_ms, y, mo, d, h, mi, s);
        char wait[32] = "";
        char other_day[24] = "";
        const int64_t now = host_clock().epoch_ms();
        if (now > 0) {
          hal::human_wait(wait, sizeof(wait), at_epoch_ms - now);
          hal::human_other_day(other_day, sizeof(other_day), at_epoch_ms, now);
        }
        fprintf(stderr, "power: %s sleep until %02d:%02d UTC%s (%s) (the clock jumps; the PC does not sleep)\n", depth, h, mi,
                other_day, wait);
      } else {
        // **Zero is not an hour, it is the key** (0.190.15): the same words as the board, so two runs can be compared line by line.
        fprintf(stderr, "power: %s sleep until a key of the board (the PC does not sleep)\n", depth);
      }
      return true;
    }

    // **The chip really stops**: the line of the board is its own, and the one of the emulator says what has happened.
    if (at_epoch_ms > 0) {
      int y = 0, mo = 0, d = 0, h = 0, mi = 0, s = 0;
      hal::epoch_ms_to_civil(at_epoch_ms, y, mo, d, h, mi, s);
      char wait[32] = "";
      char other_day[24] = "";
      const int64_t now = host_clock().epoch_ms();
      if (now > 0) {
        hal::human_wait(wait, sizeof(wait), at_epoch_ms - now);
        hal::human_other_day(other_day, sizeof(other_day), at_epoch_ms, now);
      }
      fprintf(stderr, "power: %s sleep until %02d:%02d UTC%s (%s) (the chip stops; the hour, a key or the glass wakes it)\n",
              depth, h, mi, other_day, wait);
    } else {
      fprintf(stderr, "power: %s sleep until a key of the board (the chip stops)\n", depth);
    }
    const emu::WakeBy why = emu::wait_while_asleep(at_epoch_ms, emu::options().wake_early_ms, wake_on_touch());
    host_clock().note_sleep(at_epoch_ms, why);
    // **And a deep sleep is a restart of the chip** (0.190.68): on the board the call does not come back —the chip starts and the kernel does a whole
    // boot, with the page of the person coming back from the session—, and here what can be done is to say it so that the turn ends with that
    // `kernel::boot`. The RTC RAM stays (it is what the chip does), so the mark of the start and the hour are there (docs/60, docs/85).
    // **And the RESET is the pin that stops the chip** (0.192.7): it is not a waking from a sleep, it is a start with the cause of the pin, and what
    // was sleeping has nothing to say about it (docs/50, docs/85).
    if (why == emu::WakeBy::kReset) {
      fprintf(stderr, "reset: the pin EN while the chip was asleep, and it starts again\n");
      emu::note_the_reset(hal::ResetCause::kExternal);
      emu::note_the_restart();
      host_clock().note_the_chip_restarted();
    } else if (mode == SleepMode::kDeep) {
      emu::note_the_reset(hal::ResetCause::kDeepSleep);
      emu::note_the_restart();
      host_clock().note_the_chip_restarted();
    }
    const char* how = "nothing";
    switch (why) {
      case emu::WakeBy::kTimer:
        how = (emu::model().keeps_the_hour && mode == SleepMode::kDeep) ? "the clock chip" : "the RTC timer";
        break;
      case emu::WakeBy::kKey:
        how = "a key of the board";
        break;
      case emu::WakeBy::kGlass:
        how = "a finger on the glass";
        break;
      case emu::WakeBy::kSupply:
        how = "the supply coming back before its hour";
        break;
      case emu::WakeBy::kClosing:
        how = "the window being closed";
        break;
      case emu::WakeBy::kReset:
        how = "the RESET pin, which is a restart and not a wake";
        break;
      default:
        how = "nothing at all (this run has no hour and no window to press anything)";
        break;
    }
    fprintf(stderr, "power: awake after %u turn(s) asleep, woken by %s\n",
            static_cast<unsigned>(emu::sleep_turns()), how);
    return true;
  }

  // The Paper comes back on the chip's alarm when it is powered off, and on its own timer when it
  // is not; the ATOMs have no chip and only know the timer (docs/50).
  // **The doors, with the words of the model** (0.192.4): the long sentence of a board belongs to the board, and the one of this bench is what it imitates
  // really —the timer, the clock, the key and the finger— (docs/50, docs/85).
  // **A model that does not sleep comes back from nowhere** (0.200.75): the same answer the board gives with `board::sleeps()` false, because a
  // page that reads `power.caps().wake` does not promise an alarm on a board that will not wake (docs/50, docs/85).
  const char* wakes() override { return emu::model().sleeps ? emu::model().wakes : "none"; }

  // **And the deep sleep of this board is the supply going away** (0.189.182): the emulator of a board with a clock chip jumps the
  // hour to the alarm and the board comes back on the chip, which is a full power off and not a timer of the chip —so the idle
  // policy is allowed to take this board down to its next alarm, and a run can show the board sleeping and coming back for it—
  // (docs/50, docs/85). The ATOMs keep no hour and keep their own timer, which is not a power off (docs/50).
  // **And the model says it, instead of deducing it from the clock** (0.192.4): the Paper's deep sleep is the supply going away and the T5S3's is
  // the chip's own with the cell still feeding the board, and both have a clock chip with a cell (docs/50, docs/85).
  bool deep_powers_off() const override { return emu::model().deep_sleep_is_a_power_off; }

  // **And whether the sleep is a way of saving when there is nobody** (0.192.4): the T5S3 goes down even if it is no shutdown; the ATOMs and the
  // T-Koala have no door to come back (docs/50, docs/60).
  bool can_sleep_on_idle() const override { return emu::model().sleeps_on_idle; }

  // A board whose supply is cut stops being a board, and an emulator whose supply is cut stops being a
  // process: the answer is yes, the kernel leaves its loop, and the memories that are not a volume
  // go to their files on the way out, the same as they do after a deep sleep (docs/85). It is said
  // to stderr because it is this band talking about itself and not the system talking to a person.
  bool power_off() override {
    // A board that cannot cut its own supply says no here as well: the emulator answers what the model
    // does and not what the PC could do (docs/85).
    if (!emu::model().powers_off || emu::options().cannot_power_off) return false;
    // **And a board with the charger giving VBUS cannot be cut** (0.192.4): the T5S3's BQ25896 keeps it up through the cable and its own
    // maker says so —`battery_25896_is_vbus_in()` before the bit—, so with `--charging` the model says no (docs/50, docs/85).
    if (emu::model().charger && emu::options().charging) {
      fprintf(stderr, "power: off refused (a cable is keeping the board up)\n");
      return false;
    }
    fprintf(stderr, "power: off (the emulator ends; rtc.bin and fram.bin are written)\n");
    return true;
  }

  // **I la mateixa resposta, preguntada** (0.189.18): the shutdown asks this before the margin, so that a board that cannot
  // be cut does not wait two seconds to be told so (docs/75).
  // **And the same answer, with the cable in included** (0.192.4): `--cannot-power-off` is a board with no latch and `--charging` is a board
  // with the charger holding it, which is the real case of the T5S3 (docs/50, docs/85).
  bool can_power_off() const override {
    if (!emu::model().powers_off || emu::options().cannot_power_off) return false;
    return !(emu::model().charger && emu::options().charging);
  }
  bool can_sleep_with_the_keys() const override { return emu::model().keys_wake; }

  // **The finger as a door, which this model can say** (0.190.16): the PC has no touch controller to keep awake, so what is imitated is
  // the capability of the model —a board with no glass cannot hear a finger— and the switch, which every board keeps (0.190.17, docs/50,
  // docs/85).
  bool can_wake_on_touch() const override { return emu::model().touch; }

  // **The nap is not this bench's business** (0.190.63): the PC has no light sleep to take and a run that *stopped* for a few
  // milliseconds on purpose would only make every case slower than the model it is checking. The answer is the honest one —this
  // band cannot nap— and the system waits awake here exactly as it did before the setting existed (docs/50, docs/85).
  // **And the nap can be modelled** (0.190.66): with the hardware's times on, a nap is the chip stopped for those
  // milliseconds and a key, the screen or the timer bringing it back; with the clock skipped there is no time to sleep, so
  // the answer is the usual one and the system waits awake as before (docs/50, docs/85).
  // **And the model says whether this board does naps** (0.192.4): the T5S3 does not, because its console is the USB of the chip and a light sleep stops it; the
  // Paper and the ATOMs do (docs/50, docs/85).
  bool can_nap() const override { return emu::options().delays && emu::model().naps; }

  // **The console as a door** (0.192.4): the one of the Paper is a serial bridge that keeps listening while the chip sleeps; the one of the T5S3 is the USB of the
  // propi xip i una becaina la deixa sorda (docs/50, docs/85).
  bool the_console_can_wake() const override { return emu::model().console_wakes; }


  // **The question of the restart, which the kernel makes from the path of the way down** (0.190.68): true once when the last deep sleep
  // has been a start, and false when the model is the skip one (the clock that jumps, which is the one of the suite) because there what
  // the kernel expects is to go on its way (docs/85).
  bool take_the_restart() override { return emu::options().delays && emu::take_the_restart(); }

  bool nap(int32_t max_ms) override {
    if (!emu::options().delays) return false;
    const int64_t was_mono = host_clock().monotonic_ms();
    // **The screen is a door of a nap whenever the board has one** (0.190.66): the panel is powered while the board is
    // awake —listening to its line costs nothing— and it is the difference between a tap that feels instant and one that waits a
    // second for the nap to end. The switch of the finger (`cfg touchwake`) is another thing: it is the door of a deep sleep, which is what
    // costs current the whole night (docs/50, docs/60).
    const emu::WakeBy why = emu::wait_for_ms(max_ms, /*the_glass_is_a_door=*/true);
    // **And how long it has lasted is said in the log, which is what knows whether the monotonic one has to count it** (0.190.77): `--mono-skips-naps` is the model
    // of the IDF of this board, and without it a test of the quietness with naps would prove nothing (docs/85).
    host_clock().skip_the_nap(host_clock().monotonic_ms() - was_mono);
    return why != emu::WakeBy::kNothing;
  }

  // The PC does not change its speed, and this band says so instead of pretending:
  // the value is remembered so the call and its refusals can be used and tested,
  // and it starts at the 160 MHz a board boots with (docs/85).
  // **The speed of the phone is the phone's** (26/12/2026): its governor rules and the board cannot ask
  // it for another step, so what this answers on the Android board is the frequency the first core is
  // really at. The gears of the model stay where they are for the rest of the emulator (docs/85).
  uint32_t cpu_mhz() override {
#if defined(__ANDROID__)
    if (emu::model_is("android-device")) {
      const int mhz = emu::device_cpu_mhz();
      if (mhz > 0) return static_cast<uint32_t>(mhz);
    }
#endif
    return cpu_mhz_;
  }
  bool set_cpu_mhz(uint32_t mhz) override {
    if (mhz != 80 && mhz != 160 && mhz != 240) return false;
    cpu_mhz_ = mhz;
    // **A single value is a range of a single value** (0.190.175): the board's power management would answer the same, and a model of
    // the chip that does not keep the floor and the ceiling in step is a model that lies about the next lock (docs/85).
    low_mhz_ = mhz;
    high_mhz_ = mhz;
    return true;
  }

  // **The range and the lock of the ceiling, as the chip would have them** (0.190.175): the model moves the number between the floor and the
  // ceiling with the top-step lock, so the cases of the policy see the same board the Paper does. With no range set —a case that
  // never asks for one— the range is the step the model is on (docs/50, docs/85).
  bool set_cpu_range(uint32_t min_mhz, uint32_t max_mhz) override {
    if (min_mhz == 0 || min_mhz > max_mhz) return false;
    low_mhz_ = min_mhz;
    high_mhz_ = max_mhz;
    cpu_mhz_ = top_taken_ ? high_mhz_ : low_mhz_;
    return true;
  }

  bool hold_cpu_top(bool on) override {
    top_taken_ = on;
    cpu_mhz_ = on ? high_mhz_ : low_mhz_;
    return true;
  }

  // **The model rules** (0.190.227): the one of the two ATOMs does not scale the clock and the rest do, and the tests can see both bands with the
  // mateix binari (docs/50, docs/85).
  bool scales_the_clock() const override { return emu::model().dfs; }

 private:
  uint32_t cpu_mhz_ = 160;
  uint32_t low_mhz_ = 160;
  uint32_t high_mhz_ = 160;
  bool top_taken_ = false;
};

// The network of this band is a **fake** and docs/85 says so: it takes `--wifi`
// milliseconds of simulated time to come up and then goes nowhere. The page is the
// exception: it is the one the address really answers, fetched by `curl`, because a
// page of this machine's network is exactly what a person wants to see on the glass
// (docs/85). `--http-fake` puts the canned page back.
class HostNet : public INet {
 public:
  ~HostNet() override {
    if (http_op_ != 0) http_release(http_op_);
  }

  bool wifi_start(const char* ssid, const char* pass) override {
    if (emu::options().wifi_absent) return false;
    if (ssid == nullptr || ssid[0] == '\0') return false;
    (void)pass;
    // **The network this radio does not know is not there** (0.200.47): with `--wifi-only`, every other name is an access point that
    // cannot be found, which is what a round of networks has to walk past (docs/85).
    const char* only = emu::options().wifi_only;
    no_ap_ = (only != nullptr) && (strcmp(only, ssid) != 0);
    started_ms_ = mono_ms();
    state_ = NetState::kConnecting;
    return true;
  }

  NetState wifi_state() override {
#if defined(__ANDROID__)
    // **The network of the board is the network of the phone** (26/12/2026): the phone has no second
    // antenna to be configured with, so the radio of `android-device` answers that it is up while the
    // phone itself is on a network —which is the one the requests of the apps really go out on— and
    // that it has failed when the phone has none. `--no-wifi` and `--wifi-fail` still take it away
    // (docs/85).
    if (emu::model_is("android-device")) {
      if (emu::options().wifi_absent) return NetState::kOff;
      if (emu::options().wifi_fail) return NetState::kFailed;
      return emu::device_online() ? NetState::kUp : NetState::kFailed;
    }
#endif
    if (state_ != NetState::kConnecting) return state_;
    const int64_t wait = emu::options().wifi_ms;
    if (mono_ms() - started_ms_ < wait) return state_;
    state_ = (emu::options().wifi_fail || no_ap_) ? NetState::kFailed : NetState::kUp;
    return state_;
  }

  // **The radio of this emulator** (0.190.221): what the switch of the card switches on and off. `--wifi-absent` is a board with no
  // radio and answers no, like `wifi_start`; the rest is a switch that does not lie about the state, so switching it off leaves the
  // xarxa a `kOff` i encendre-la no connecta res (docs/50, docs/85).
  bool wifi_radio_on() override {
    refused_memory_ = false;
    if (emu::options().wifi_absent) return false;
    // **The board that does not fit, a single time** (0.200.70): the same one-shot refusal the Bluetooth model has, so as to be able to see the restart in
    // silence through the other radio: the first attempt does not fit, the one of the board that has started again does (docs/50, docs/85).
    const bool no_room = emu::options().wifi_nomem || emu::options().nomem_always;
    if (no_room && (emu::options().nomem_always || nomem_left_ > 0)) {
      if (!emu::options().nomem_always) --nomem_left_;
      refused_memory_ = true;
      return false;
    }
    radio_on_ = true;
    return true;
  }
  // **And whether what was missing was the memory** (0.200.70): the number of the driver when what did not fit was the radio, which is what the kernel
  // asks to decide whether the board has to start again (docs/50, docs/85).
  bool last_refusal_was_memory() const override { return refused_memory_; }

  bool wifi_radio_off() override {
    if (!radio_on_) return true;
    radio_on_ = false;
    state_ = NetState::kOff;
    started_ms_ = 0;
    return true;
  }

  bool wifi_radio_is_on() const override { return radio_on_; }

  // **Where this board is** (1.1.0, docs/47): the model gives a home address when the network is up, and what this makes possible to try
  // is the path —the kernel publishes it, the URL carries it and `/status/` shows it— without a single packet leaving the process (docs/85).
  bool wifi_ip(char* out, size_t cap) override {
    if (out == nullptr || cap == 0) return false;
    out[0] = '\0';
    if (wifi_state() != NetState::kUp) return false;
    snprintf(out, cap, "192.168.1.42");
    return true;
  }

  int32_t wifi_rssi() const override {
    if (state_ != NetState::kUp) return 0;
    return -52;
  }
  // **The model has no disconnection number**: a failure here is `--wifi-fail` and that is it, so the answer is zero, which is «the radio
  // knows nothing about it» and makes the job not be retried (docs/85).
  int32_t wifi_last_reason() const override { return no_ap_ ? 201 : 0; }

  bool wifi_disconnect() override {
    state_ = NetState::kOff;
    started_ms_ = 0;
    return true;
  }

  // Connects with what provisioning left behind, which is the board's own store: the pair is in the
  // key-value store and not in this object, so a run that starts again on the same state directory
  // remembers the network it was told (docs/70, docs/85).
  bool wifi_start_stored() override {
    if (!provisioned_ && !recall()) return false;
    return wifi_start(stored_ssid_, stored_pass_);
  }

  bool wifi_scan_start() override {
    if (emu::options().wifi_absent) return false;
    // A radio that turns the scan down and says why, for the emulator of a board whose radio did not come
    // up (0.118.10, docs/85).
    if (emu::options().refuse_why != nullptr) return false;
    scanning_ = true;
    scan_started_ms_ = mono_ms();
    return true;
  }

  // The words of the hardware, when it has them (docs/30): empty is a radio that is really busy.
  const char* last_error() const override {
    if (refused_memory_) return "not enough memory for the radio (--wifi-nomem)";
    return (emu::options().refuse_why != nullptr) ? emu::options().refuse_why : "";
  }

  bool wifi_scan_done() override {
    if (scanning_ && mono_ms() - scan_started_ms_ >= 50) scanning_ = false;
    return !scanning_;
  }

  uint32_t wifi_scan_count() override {
    if (scanning_) return 0;
    return (emu::options().scan_count > 0) ? static_cast<uint32_t>(emu::options().scan_count) : 0;
  }

  bool wifi_scan_record(uint32_t index, char* ssid, size_t cap, int32_t& rssi) override {
    if (scanning_ || ssid == nullptr || cap == 0) return false;
    if (emu::options().scan_count <= 0) return false;
    if (index >= static_cast<uint32_t>(emu::options().scan_count)) return false;
    // The first one is the network of this band; the others are names that only
    // exist to make a list of more than one line (docs/85).
    snprintf(ssid, cap, "%s", (index == 0) ? emu::options().prov_ssid : "neighbour");
    rssi = -50 - static_cast<int32_t>(index);
    return true;
  }

  bool wifi_stored_ssid(char* out, size_t cap) override {
    if (out == nullptr || cap == 0) return false;
    // **A board with no radio has no network saved** (0.190.145): `--no-wifi` is a board with no radio at all, and this answered the
    // network of the key-value store all the same —the one the fake provisioning left behind on an earlier run—, so a page
    // that asked whether there was a network said «home» on a board that cannot have one. It was found by the `Sync from the network` button
    // of the settings, which had to be seen disabled and came out full (docs/30, docs/85).
    if (emu::options().wifi_absent) return false;
    if (!provisioned_ && !recall()) return false;
    if (stored_ssid_[0] == '\0') return false;
    snprintf(out, cap, "%s", stored_ssid_);
    return true;
  }

  // **The whole pair, like the one of the board** (0.200.48): the fake provisioning leaves the pair where a phone would, so
  // what the system reads from it is the same as it would read from a real driver (docs/50, docs/85).
  bool wifi_stored_pair(char* ssid, size_t ssid_cap, char* pass, size_t pass_cap) override {
    if (!provisioned_ && !recall()) return false;
    if (stored_ssid_[0] == '\0') return false;
    if (ssid != nullptr && ssid_cap > 0) snprintf(ssid, ssid_cap, "%s", stored_ssid_);
    if (pass != nullptr && pass_cap > 0) snprintf(pass, pass_cap, "%s", stored_pass_);
    return true;
  }

  // **The credentials go to the key-value store, as the board's do**: the driver keeps the pair in its
  // own namespace and the system keeps the name it was given, so `wifi` on the next run answers the
  // network that was added in this one (docs/50, docs/70, docs/85).
  bool wifi_store(const char* ssid, const char* pass) override {
    if (ssid == nullptr || ssid[0] == '\0') return false;
    snprintf(stored_ssid_, sizeof(stored_ssid_), "%s", ssid);
    snprintf(stored_pass_, sizeof(stored_pass_), "%s", (pass != nullptr) ? pass : "");
    provisioned_ = true;
    remember();
    return true;
  }

  // The provisioning here is a fake and docs/85 says so: the access point is up
  // for `prov_ms`, then the network it "received" is the one the options name.
  bool prov_start(const char* pop, char* service_name, size_t cap,
                  ProvTransport transport) override {
    (void)pop;
    (void)transport;  // the fake board has no Bluetooth and does not need one
    if (service_name != nullptr && cap > 0) snprintf(service_name, cap, "%s", "PROV_000000");
    if (emu::options().wifi_absent) return false;
    if (prov_running_ || prov_provisioned()) return false;
    prov_running_ = true;
    prov_started_ms_ = mono_ms();
    return true;
  }

  // The time server of this band is a fake too: it answers after `wifi_ms`, and
  // the time it gives is the one the band started with (docs/85).
  bool ntp_start(const char* server) override {
    (void)server;
    if (emu::options().wifi_absent) return false;
    ntp_started_ms_ = mono_ms();
    ntp_running_ = true;
    return true;
  }

  // **The fake server says the real hour of this PC** (0.189.142): it answered the fixed epoch `1700000000` —the fourteenth
  // of November of 2023, the anchor of the paper project— and the owner pressed Sync in the page of the time zone and read
  // *«tz: synced 2023-11-14 22:13»* while his hour was the sixteenth of November of 2026. An emulator that answers a date nobody
  // has is worse than one that refuses: the app is right and the page looks broken (docs/85). **`--now` still pins it**, and it
  // pins both sides —the board and the server agree— because a run that says what day it is must not be told another one by a
  // fake radio (the same rule as `--battery-mv` over the cell of the machine).
  bool ntp_synced(int64_t& epoch_ms) override {
    if (!ntp_running_) return false;
    if (mono_ms() - ntp_started_ms_ < emu::options().wifi_ms) return false;
    ntp_running_ = false;
    epoch_ms = (emu::options().now_epoch > 0) ? emu::options().now_epoch * 1000 : wall_ms();
    return true;
  }

  ProvState prov_state() override {
    // **And a board with no radio is not provisioned and saves nothing** (0.190.145): the fake access point is a radio too, and with `--no-wifi`
    // this wrote `casa` into the key-value store and answered `kDone`, which is how a board with no radio came back with a network in
    // its memory (docs/85).
    if (emu::options().wifi_absent) {
      prov_running_ = false;
      return ProvState::kOff;
    }
    if (!prov_running_) return provisioned_ ? ProvState::kDone : ProvState::kOff;
    if (emu::options().prov_never) return ProvState::kRunning;
    if (mono_ms() - prov_started_ms_ < emu::options().prov_ms) return ProvState::kRunning;
    prov_running_ = false;
    if (emu::options().prov_fail) return ProvState::kFailed;
    snprintf(stored_ssid_, sizeof(stored_ssid_), "%s", emu::options().prov_ssid);
    snprintf(stored_pass_, sizeof(stored_pass_), "%s", emu::options().prov_pass);
    provisioned_ = true;
    // What provisioning received is what a person expects to find after a restart, and on the board
    // the driver writes it to the flash for the next boot (docs/50, docs/85).
    remember();
    return ProvState::kDone;
  }

  bool prov_stop() override {
    prov_running_ = false;
    return true;
  }

  // **A board with a network in its store has been provisioned**, whatever run put it there: on the
  // glass the question is answered by the record in the flash and not by a flag of the run (docs/50,
  // docs/85).
  bool prov_provisioned() override { return provisioned_ || recall(); }

  bool prov_forget() override {
    provisioned_ = false;
    stored_ssid_[0] = '\0';
    stored_pass_[0] = '\0';
    state_ = NetState::kOff;
    // **The name goes, the driver keeps its blob**: that is what `wifi forget` does on the board —
    // `own_record_erase()` and nothing else— and what the system trusts is the name, so the network is
    // forgotten even though the password is still in the flash (docs/50, docs/85).
    hal::IKeyValue* kv = hal::emu_nvs();
    if (kv != nullptr) kv->erase(wifi_namespace(), wifi_ssid_key());
    return true;
  }

  // **The page is fetched for real unless the run asked for the canned one**: `http_get_start`
  // hands the URL to a child of this emulator and returns at once, and the body and the status are
  // read when that child is done. The child is `curl` and not the board: what the kernel measures
  // is still the queue, the deadline and the codes (docs/85).
  uint32_t http_get_start(const char* url, const HttpOpts& opts) override {
    if (emu::options().wifi_absent || url == nullptr || url[0] == '\0') return 0;
    if (opts.max_bytes == 0 && opts.sink == nullptr) return 0;
    if (strlen(url) >= sizeof(http_url_)) return 0;
    if (http_op_ != 0) return 0;
    snprintf(http_url_, sizeof(http_url_), "%s", url);
    http_max_bytes_ = opts.max_bytes;
    http_sink_ = opts.sink;
    http_sink_path_[0] = '\0';
    if (opts.sink != nullptr && opts.sink_path != nullptr) {
      snprintf(http_sink_path_, sizeof(http_sink_path_), "%s", opts.sink_path);
    }
    if (http_sink_ != nullptr && http_sink_path_[0] == '\0') return 0;
    http_post_len_ = 0;
    http_header_count_ = 0;
    emu::g_asked_body[0] = '\0';
    snprintf(emu::g_asked_url, sizeof(emu::g_asked_url), "%s", url);
    emu::g_asked_header_count = 0;
    if (opts.post && opts.post_body != nullptr && opts.post_len > 0) {
      const size_t keep = (opts.post_len < sizeof(http_post_body_)) ? opts.post_len : sizeof(http_post_body_) - 1;
      memcpy(http_post_body_, opts.post_body, keep);
      http_post_body_[keep] = '\0';
      http_post_len_ = static_cast<uint32_t>(keep);
      memcpy(emu::g_asked_body, opts.post_body, keep);
      emu::g_asked_body[keep] = '\0';
    }
    if (opts.post && opts.header_count > 0 && opts.header_names != nullptr && opts.header_values != nullptr) {
      for (uint8_t i = 0; i < opts.header_count && i < kHttpHeaders; ++i) {
        snprintf(http_header_name_[i], sizeof(http_header_name_[i]), "%s", opts.header_names[i]);
        snprintf(http_header_value_[i], sizeof(http_header_value_[i]), "%s", opts.header_values[i]);
        ++http_header_count_;
        snprintf(emu::g_asked_name[i], sizeof(emu::g_asked_name[i]), "%s", opts.header_names[i]);
        snprintf(emu::g_asked_value[i], sizeof(emu::g_asked_value[i]), "%s", opts.header_values[i]);
        emu::g_asked_header_count = i + 1;
      }
    }
    http_started_ms_ = mono_ms();
    http_real_ = !emu::options().http_fake;
    if (http_real_) {
      // **An address the board's client does not speak is a request that fails and not a request
      // that is never made**: `esp_http_client` opens and comes back with an error, so this does
      // too — `E_HTTP` and not a radio that refuses the task (docs/85).
      http_bad_scheme_ = !web_url(url);
      if (!http_bad_scheme_ && !real_start(url, opts)) {
        http_real_ = false;
        return 0;
      }
    }
    http_op_ = 1;
    return http_op_;
  }

  bool http_poll(uint32_t op, bool& done, HttpResult& out) override {
    if (op == 0 || op != http_op_) return false;
    if (http_real_) return real_poll(done, out);
    if (mono_ms() - http_started_ms_ < emu::options().http_ms) return true;
    done = true;
    if (emu::options().http_fail) {
      out.error = HttpError::kConnect;
      return true;
    }
    char text[512];
    const char* body = emu::options().http_body;
    // **A canned answer of its own wins over the one page of the options**: it is what lets a test walk a chain of
    // downloads, where the listing of the app, the listing of a folder and every file are four different answers from
    // the same wire (docs/85).
    const emu::Answer* answered = emu::answer_for(http_url_);
    int32_t status = emu::options().http_status;
    if (answered != nullptr) {
      body = answered->body;
      status = answered->status;
    }
    if (body == nullptr) {
      snprintf(text, sizeof(text), "page for %s", http_url_);
      body = text;
    }
    const size_t len = strlen(body);
    // **A page that does not fit goes to the volume the kernel picked**: the whole body, from its
    // first byte, which is what makes the file worth opening afterwards (docs/30, docs/85).
    if (http_sink_ != nullptr && (http_max_bytes_ == 0 || len > http_max_bytes_)) {
      out.status = status;
      if (!sink_write(body, static_cast<uint32_t>(len), out.note, sizeof(out.note))) {
        out.error = HttpError::kStorage;
        return true;
      }
      out.saved = true;
      out.body_len = static_cast<uint32_t>(len);
      return true;
    }
    // **A page that goes on and has no file to go to is kept up to the last byte that fits**, which is
    // what the board does with the same buffer (`http_fetch` in lib/hal_esp32/src/net.cpp): the caller
    // gets the status, the beginning of the page and `kTooBig`, and not an empty answer (docs/30).
    const size_t keep = (len > http_max_bytes_) ? http_max_bytes_ : len;
    http_body_ = static_cast<char*>(malloc(keep + 1));
    if (http_body_ == nullptr) {
      out.error = HttpError::kNoMemory;
      return true;
    }
    memcpy(http_body_, body, keep);
    http_body_[keep] = '\0';
    out.status = status;
    out.body = http_body_;
    out.body_len = static_cast<uint32_t>(keep);
    if (len > http_max_bytes_) out.error = HttpError::kTooBig;
    return true;
  }

  void http_release(uint32_t op) override {
    if (op == 0 || op != http_op_) return;
    free(http_body_);
    http_body_ = nullptr;
    // **The kernel gave up on this page, or the run is over**: the download is the emulator's and it
    // stops with the answer, or a `curl` nobody reads would go on writing a file. SIGTERM first and
    // SIGKILL if the tool is stuck, because a turn of the emulator never waits on a dead page (docs/85).
    if (http_pid_ > 0) {
      kill(http_pid_, SIGTERM);
      int status = 0;
      for (int tries = 0; tries < 20; ++tries) {
        if (waitpid(http_pid_, &status, WNOHANG) != 0) {
          http_pid_ = -1;  // reaped, or gone without a word: either way there is nobody to wait for
          break;
        }
        usleep(10000);
      }
      if (http_pid_ > 0) {
        kill(http_pid_, SIGKILL);
        while (waitpid(http_pid_, &status, 0) < 0 && errno == EINTR) {
        }
        http_pid_ = -1;
      }
    }
#if defined(__ANDROID__)
    if (http_android_) emu::http_release();
    http_android_ = false;
#endif
    if (http_body_path_[0] != '\0') unlink(http_body_path_);
    if (http_cert_path_[0] != '\0') {
      unlink(http_cert_path_);
      http_cert_path_[0] = '\0';
    }
    if (http_meta_path_[0] != '\0') unlink(http_meta_path_);
    if (http_post_path_[0] != '\0') unlink(http_post_path_);
    http_body_path_[0] = '\0';
    http_meta_path_[0] = '\0';
    http_post_path_[0] = '\0';
    http_post_file_arg_[0] = '\0';
    http_real_ = false;
    http_bad_scheme_ = false;
    http_sink_ = nullptr;
    http_sink_path_[0] = '\0';
    http_op_ = 0;
  }

 private:
  // **The page is bigger than any page a board carries**: the file `curl` writes is capped so a
  // link to a film does not fill this machine's temporary directory, and the bytes the caller asked
  // for are the ones that are read out of it. **A page that goes to a volume is bounded by the volume**
  // and not by a number of this file: the board refuses it when it does not fit where it was going, and
  // the emulator asks the unit how much room it has —with a gigabyte as a lid, because a filesystem reports
  // its free space in blocks and a link to a film is not a page (docs/85).
  static const unsigned kRealBodyCeiling = 4u << 20;
  static const unsigned long long kRealFileCeiling = 1ull << 30;
  // What `curl` exits with when it is not on this machine at all.
#if !defined(__ANDROID__)
  static const int kCurlMissing = 127;
#endif

  // **What was missing on the last attempt** (0.200.70): the wi-fi radio of a board that does not fit, said once so the system can start again
  // and try again, exactly like the Bluetooth model (docs/50, docs/85).
  bool refused_memory_ = false;
  int nomem_left_ = 1;

  // The temporary file of one download, made by `mkstemp` so two runs do not share a name.
  static bool make_temp(char* path, size_t cap) {
    const char* dir = getenv("TMPDIR");
    if (dir == nullptr || dir[0] == '\0') dir = "/tmp";
    const int written = snprintf(path, cap, "%s/lunok-http-XXXXXX", dir);
    if (written <= 0 || static_cast<size_t>(written) >= cap) {
      path[0] = '\0';
      return false;
    }
    const int fd = mkstemp(path);
    if (fd < 0) {
      path[0] = '\0';
      return false;
    }
    close(fd);
    return true;
  }

  // **The request is a process of this machine's and the board waits for it in its own time**:
  // `curl` writes the body to one file and the status code to another, so nothing of the download
  // has to fit in this process and the poll is a `waitpid` (docs/85).
  bool real_start(const char* url, const HttpOpts& opts) {
    // The certificate, if whoever asks fixes it: it is saved before the fork and the child only has to read the path.
    if (opts.cert_pem != nullptr && opts.cert_pem[0] != '\0') {
      if (!make_temp(http_cert_path_, sizeof(http_cert_path_))) return false;
      const int fd = open(http_cert_path_, O_WRONLY | O_TRUNC);
      if (fd < 0) {
        unlink(http_cert_path_);
        http_cert_path_[0] = '\0';
        return false;
      }
      const size_t len = strlen(opts.cert_pem);
      const bool wrote = write(fd, opts.cert_pem, len) == static_cast<ssize_t>(len);
      close(fd);
      if (!wrote) {
        unlink(http_cert_path_);
        http_cert_path_[0] = '\0';
        return false;
      }
    }
    if (!make_temp(http_body_path_, sizeof(http_body_path_))) {
      if (http_cert_path_[0] != '\0') {
        unlink(http_cert_path_);
        http_cert_path_[0] = '\0';
      }
      return false;
    }
    unsigned long long limit = kRealBodyCeiling;
    if (opts.sink != nullptr) {
      uint64_t total = 0;
      uint64_t free_bytes = 0;
      limit = (opts.sink->space(total, free_bytes) && free_bytes > 0) ? free_bytes : kRealFileCeiling;
      if (limit > kRealFileCeiling) limit = kRealFileCeiling;
    }
#if defined(__ANDROID__)
    // **The phone has no `curl` to run** (26/12/2026): the request goes to its own client on a thread
    // of its own, the body lands in the same file `curl -o` writes and the poll is a look at that
    // thread instead of a `waitpid` (docs/85).
    // **The names and the values as the list of pointers the bridge asks for**: the buffers are arrays of chars and a
    // list of them is not a `const char* const*` (found by this phone build, 26/12/2026, docs/85).
    const char* header_names[kHttpHeaders] = {http_header_name_[0], http_header_name_[1]};
    const char* header_values[kHttpHeaders] = {http_header_value_[0], http_header_value_[1]};
    if (!emu::http_start(url, kWhoAsks, opts.post, opts.insecure, http_cert_path_,
                         static_cast<int>(opts.timeout_ms), static_cast<long long>(limit), http_body_path_,
                         http_post_body_, static_cast<int>(http_post_len_), header_names, header_values,
                         http_header_count_)) {
      unlink(http_body_path_);
      http_body_path_[0] = '\0';
      if (http_cert_path_[0] != '\0') {
        unlink(http_cert_path_);
        http_cert_path_[0] = '\0';
      }
      return false;
    }
    http_android_ = true;
    return true;
#else
    if (!make_temp(http_meta_path_, sizeof(http_meta_path_))) {
      unlink(http_body_path_);
      http_body_path_[0] = '\0';
      return false;
    }
    char seconds[16];
    snprintf(seconds, sizeof(seconds), "%u", static_cast<unsigned>((opts.timeout_ms + 999) / 1000));
    // **The body of a POST in a file of its own** (26/12/2026): `curl` sends it with `--data-binary @file`, which is the
    // only form that carries a JSON with its newlines and its quotes as they were written (docs/85).
    if (http_post_len_ > 0) {
      if (!make_temp(http_post_path_, sizeof(http_post_path_))) {
        unlink(http_body_path_);
        http_body_path_[0] = '\0';
        return false;
      }
      const int post_fd = open(http_post_path_, O_WRONLY | O_TRUNC);
      if (post_fd < 0) {
        unlink(http_post_path_);
        http_post_path_[0] = '\0';
        unlink(http_body_path_);
        http_body_path_[0] = '\0';
        return false;
      }
      const bool wrote = write(post_fd, http_post_body_, http_post_len_) == static_cast<ssize_t>(http_post_len_);
      close(post_fd);
      if (!wrote) {
        unlink(http_post_path_);
        http_post_path_[0] = '\0';
        unlink(http_body_path_);
        http_body_path_[0] = '\0';
        return false;
      }
      snprintf(http_post_file_arg_, sizeof(http_post_file_arg_), "@%s", http_post_path_);
    }
    char ceiling[24];
    snprintf(ceiling, sizeof(ceiling), "%llu", limit);
    const int meta_fd = open(http_meta_path_, O_WRONLY | O_TRUNC);
    const int null_fd = open("/dev/null", O_WRONLY);
    if (meta_fd < 0 || null_fd < 0) {
      if (meta_fd >= 0) close(meta_fd);
      if (null_fd >= 0) close(null_fd);
      unlink(http_body_path_);
      unlink(http_meta_path_);
      http_body_path_[0] = '\0';
      http_meta_path_[0] = '\0';
      return false;
    }
    const pid_t pid = fork();
    if (pid < 0) {
      close(meta_fd);
      close(null_fd);
      unlink(http_body_path_);
      unlink(http_meta_path_);
      http_body_path_[0] = '\0';
      http_meta_path_[0] = '\0';
      return false;
    }
    if (pid == 0) {
      // Between `fork` and `exec` only what a signal handler may call: no allocation, no stdio.
      // `-q` is the first argument so a `~/.curlrc` of this machine cannot change the answer.
      dup2(meta_fd, STDOUT_FILENO);
      dup2(null_fd, STDERR_FILENO);
      close(meta_fd);
      close(null_fd);
      // **The address goes in through `--url`**, so a string that begins with a dash is a page and
      // not an option of the tool (docs/85).
      // **And the method is an option and not another path** (0.199.3): `-d ""` is a POST with `Content-Length: 0`, which is
      // exactly what the board's client does with `esp_http_client_set_method` and no body (docs/30, docs/85).
      char* argv[40];
      int n = 0;
      argv[n++] = const_cast<char*>("curl");
      argv[n++] = const_cast<char*>("-q");
      argv[n++] = const_cast<char*>("-sS");
      argv[n++] = const_cast<char*>("-L");
      argv[n++] = const_cast<char*>("--globoff");
      argv[n++] = const_cast<char*>("--max-redirs");
      argv[n++] = const_cast<char*>("10");
      argv[n++] = const_cast<char*>("--max-time");
      argv[n++] = seconds;
      argv[n++] = const_cast<char*>("--max-filesize");
      argv[n++] = ceiling;
      // **Whoever asks, said with its name** (1.0.10): the tile server of the OpenStreetMap refuses —and it is right to— a client
      // that does not say who it is, and the emulator has to ask with the same name the board asks with or the run would pass
      // here and fail there (docs/40, docs/85).
      argv[n++] = const_cast<char*>("-A");
      argv[n++] = const_cast<char*>(kWhoAsks);
      // **A POST with a body or without one** (26/12/2026): the body goes in a file and `--data-binary` sends it exactly
      // as it is —the JSON of a chat carries newlines and quotes that `-d` would eat—, and without a body it is the empty
      // form `-d ""` of 0.199.3 (docs/30, docs/85).
      if (http_post_len_ > 0) {
        argv[n++] = const_cast<char*>("--data-binary");
        argv[n++] = http_post_file_arg_;
      } else if (opts.post) {
        argv[n++] = const_cast<char*>("-d");
        argv[n++] = const_cast<char*>("");
      }
      // **And the headers the caller named**, each one as `-H 'Name: value'` (docs/85).
      for (int h = 0; h < http_header_count_; ++h) {
        snprintf(http_header_arg_[h], sizeof(http_header_arg_[h]), "%s: %s", http_header_name_[h],
                 http_header_value_[h]);
        argv[n++] = const_cast<char*>("-H");
        argv[n++] = http_header_arg_[h];
      }
      // **The certificate is not checked if whoever asks says so** (1.2.5): `-k` is exactly what the board does with
      // `CONFIG_ESP_TLS_SKIP_SERVER_CERT_VERIFY`, no more and no less (docs/30, docs/85).
      if (opts.insecure) argv[n++] = const_cast<char*>("-k");
      // **The expected certificate and no other**: what `esp_http_client` does with `cert_pem` on the board (docs/47).
      if (http_cert_path_[0] != '\0') {
        argv[n++] = const_cast<char*>("--cacert");
        argv[n++] = http_cert_path_;
      }
      argv[n++] = const_cast<char*>("-o");
      argv[n++] = http_body_path_;
      argv[n++] = const_cast<char*>("-w");
      argv[n++] = const_cast<char*>("%{http_code}");
      argv[n++] = const_cast<char*>("--url");
      argv[n++] = const_cast<char*>(url);
      argv[n] = nullptr;
      execvp("curl", argv);
      _exit(kCurlMissing);
    }
    close(meta_fd);
    close(null_fd);
    http_pid_ = pid;
    return true;
#endif
  }

  // The cause, said as the board says it and not as `curl` says it (docs/30): a certificate that is
  // not under the roots of this machine is `kTls`, a server that is not there is `kConnect`, and a page
  // that went past the room is `kTooBig` when it was to be held in memory and `kStorage` when it was
  // going to a volume — the board says the same two things (docs/30, docs/85).
  static HttpError curl_cause(int status, bool to_file) {
    if (!WIFEXITED(status)) return HttpError::kConnect;
    switch (WEXITSTATUS(status)) {
      case 35: case 51: case 53: case 54: case 58: case 59: case 60: case 64: case 66: case 77:
      case 80: case 82: case 83: case 90: case 91:
        return HttpError::kTls;
      case 63:
        return to_file ? HttpError::kStorage : HttpError::kTooBig;
      default:
        return HttpError::kConnect;
    }
  }

  // The status code `curl` was told to leave in its `-w`: zero when the child never got one.
  static int read_code(const char* path) {
    FILE* file = fopen(path, "r");
    if (file == nullptr) return 0;
    char text[16] = {0};
    const size_t got = fread(text, 1, sizeof(text) - 1, file);
    fclose(file);
    text[got] = '\0';
    return atoi(text);
  }

  // http and https are what the board's client speaks, and `curl` would happily read a file of this
  // machine: the scheme is what is asked, and the tool is never given a URL that is not a page.
  static bool web_url(const char* url) {
    return strncmp(url, "http://", 7) == 0 || strncmp(url, "https://", 8) == 0;
  }

  // **The page that is already in its file**: the bytes the client wrote are read here, the same way for
  // the `curl` of the PC and for the phone's client, because both of them leave the body in
  // `http_body_path_` (docs/85).
  bool the_page_in_its_file(int code, HttpResult& out) {
    if (code < 100) {
      out.error = HttpError::kConnect;
      return true;
    }
    out.status = code;
    FILE* file = fopen(http_body_path_, "rb");
    if (file == nullptr) {
      out.error = HttpError::kConnect;
      return true;
    }
    fseek(file, 0, SEEK_END);
    const long size = ftell(file);
    fseek(file, 0, SEEK_SET);
    const uint32_t total = (size > 0) ? static_cast<uint32_t>(size) : 0;
    // **The page goes to the volume when it does not fit, and not a byte of it stays here**: the file
    // the caller will open has to have the page from its first byte, or it is a file nobody asked for
    // (docs/30, docs/85).
    if (http_sink_ != nullptr && (http_max_bytes_ == 0 || total > http_max_bytes_)) {
      fclose(file);
      uint32_t written = 0;
      if (!sink_copy(http_body_path_, written, out.note, sizeof(out.note))) {
        out.error = HttpError::kStorage;
        return true;
      }
      out.saved = true;
      out.body_len = written;
      return true;
    }
    const bool too_big = total > http_max_bytes_;
    const uint32_t keep = too_big ? http_max_bytes_ : total;
    char* body = static_cast<char*>(malloc(keep + 1));
    if (body == nullptr) {
      fclose(file);
      out.error = HttpError::kNoMemory;
      return true;
    }
    const size_t read = (keep > 0) ? fread(body, 1, keep, file) : 0;
    fclose(file);
    body[read] = '\0';
    http_body_ = body;
    out.body = body;
    out.body_len = static_cast<uint32_t>(read);
    if (too_big) out.error = HttpError::kTooBig;
    return true;
  }

  bool real_poll(bool& done, HttpResult& out) {
    if (http_bad_scheme_) {
      http_bad_scheme_ = false;
      done = true;
      out.error = HttpError::kConnect;
      return true;
    }
#if defined(__ANDROID__)
    // **The answer of the phone** (26/12/2026): the thread that carries the request says when it has
    // come, and its number is the status of the page or one of its causes (docs/85).
    if (http_android_) {
      if (emu::http_state() < 2) return true;
      const int answer = emu::http_answer();
      emu::http_release();
      http_android_ = false;
      done = true;
      if (answer < 0) {
        const bool to_file = http_sink_ != nullptr;
        if (answer == emu::kHttpTlsFailed) {
          out.error = HttpError::kTls;
        } else if (answer == emu::kHttpTooBig) {
          out.error = to_file ? HttpError::kStorage : HttpError::kTooBig;
        } else if (answer == emu::kHttpFileFailed) {
          out.error = HttpError::kStorage;
        } else {
          out.error = HttpError::kConnect;
        }
        return true;
      }
      return the_page_in_its_file(answer, out);
    }
#endif
#if defined(__ANDROID__)
    // No thread of the phone was asked for this page, so there is no page coming (docs/85).
    done = true;
    out.error = HttpError::kConnect;
    return true;
#else
    int status = 0;
    pid_t got = 0;
    do {
      got = waitpid(http_pid_, &status, WNOHANG);
    } while (got < 0 && errno == EINTR);
    if (got == 0) return true;  // still on the wire
    http_pid_ = -1;
    done = true;
    if (got < 0) {
      out.error = HttpError::kConnect;
      return true;
    }
    if (!WIFEXITED(status) || WEXITSTATUS(status) != 0) {
      out.error = curl_cause(status, http_sink_ != nullptr);
      if (out.error == HttpError::kTooBig) {
        // The page went past the ceiling, so there is no first part to give: the bytes above the
        // ceiling were never written anywhere (docs/85).
        out.status = read_code(http_meta_path_);
      } else if (WIFEXITED(status) && WEXITSTATUS(status) == kCurlMissing) {
        warn_missing_curl();
      }
      return true;
    }
    return the_page_in_its_file(read_code(http_meta_path_), out);
#endif
  }

  // **The page goes whole into the volume the kernel resolved**: one open, chunks of four kilobytes —
  // the write that the volume's timing is charged for — and a close that says whether it all went in.
  // A write that fails removes the file, because half a page is a lie about what the server sent
  // (docs/30, docs/75).
  // **The reason of the page that has not been written, said as the board would say it** (0.200.62): `E_IO` does not say whether the volume
  // has not opened the file or whether it has been left half written, and the real driver does say it (docs/30, docs/85).
  bool sink_write(const char* data, uint32_t len, char* note, size_t cap) {
    hal::FileSlot slot;
    if (!http_sink_->open(http_sink_path_, hal::OpenMode::kWrite, slot)) {
      snprintf(note, cap, "the volume did not open %s", http_sink_path_);
      return false;
    }
    const int32_t wrote = (len > 0) ? http_sink_->write(slot, data, len) : 0;
    const bool closed = http_sink_->close(slot);
    const bool whole = (len == 0) || (wrote == static_cast<int32_t>(len));
    if (!closed || !whole) {
      snprintf(note, cap, "the volume stopped after %u B",
               static_cast<unsigned>((wrote > 0) ? wrote : 0));
      http_sink_->remove(http_sink_path_);
      return false;
    }
    return true;
  }

  bool sink_copy(const char* path, uint32_t& written, char* note, size_t cap) {
    FILE* file = fopen(path, "rb");
    if (file == nullptr) return false;
    hal::FileSlot slot;
    if (!http_sink_->open(http_sink_path_, hal::OpenMode::kWrite, slot)) {
      snprintf(note, cap, "the volume did not open %s", http_sink_path_);
      fclose(file);
      return false;
    }
    bool ok = true;
    written = 0;
    size_t got = 0;
    while ((got = fread(http_chunk_, 1, sizeof(http_chunk_), file)) > 0) {
      if (http_sink_->write(slot, http_chunk_, static_cast<uint32_t>(got)) !=
          static_cast<int32_t>(got)) {
        ok = false;
        break;
      }
      written += static_cast<uint32_t>(got);
    }
    if (ferror(file)) ok = false;
    fclose(file);
    if (!http_sink_->close(slot)) ok = false;
    if (!ok) {
      snprintf(note, cap, "the volume stopped after %u B", static_cast<unsigned>(written));
      http_sink_->remove(http_sink_path_);
      written = 0;
    }
    return ok;
  }

  static void warn_missing_curl() {
    static bool said = false;
    if (said) return;
    said = true;
    fprintf(stderr,
            "lunokOS emulator: `http` needs `curl` on this machine and it was not found: install it, "
            "or pass --http-fake for the canned page\n");
  }
  // **The name is the system's record and the pair is the driver's**, exactly as on the glass: the
  // system trusts `lunoknet/ssid` and the password lives in the blob of the driver, which on the board
  // is another namespace of the same flash (docs/50, docs/70, docs/85).
  static const char* wifi_namespace() { return "lunoknet"; }
  static const char* wifi_ssid_key() { return "ssid"; }
  static const char* driver_namespace() { return "wifidrv"; }
  static const char* driver_pass_key() { return "pass"; }

  void remember() {
    hal::IKeyValue* kv = hal::emu_nvs();
    if (kv == nullptr) return;
    kv->set(wifi_namespace(), wifi_ssid_key(), stored_ssid_, strlen(stored_ssid_));
    kv->set(driver_namespace(), driver_pass_key(), stored_pass_, strlen(stored_pass_));
  }

  // The pair the run before left, or false when the store has no name in it. A password that is not
  // there is an open network, which is a pair with one half and not an error.
  bool recall() {
    hal::IKeyValue* kv = hal::emu_nvs();
    if (kv == nullptr) return false;
    size_t len = 0;
    char ssid[sizeof(stored_ssid_)] = {0};
    if (!kv->get(wifi_namespace(), wifi_ssid_key(), ssid, sizeof(ssid) - 1, len) || len == 0) {
      return false;
    }
    ssid[len] = '\0';
    size_t pass_len = 0;
    char pass[sizeof(stored_pass_)] = {0};
    if (kv->get(driver_namespace(), driver_pass_key(), pass, sizeof(pass) - 1, pass_len)) {
      pass[pass_len] = '\0';
    }
    snprintf(stored_ssid_, sizeof(stored_ssid_), "%s", ssid);
    snprintf(stored_pass_, sizeof(stored_pass_), "%s", pass);
    provisioned_ = true;
    return true;
  }

  NetState state_ = NetState::kOff;
  int64_t started_ms_ = 0;
  // **This network is not there** (0.200.47): the name of the attempt that `--wifi-only` says cannot be found, so the failure and
  // its reason are the ones of a driver that looked for an access point and did not see it (docs/85).
  bool no_ap_ = false;
  // **Whether the switch of the radio is on** (0.190.221), which is not the same as being connected.
  bool radio_on_ = false;
  bool scanning_ = false;
  int64_t scan_started_ms_ = 0;
  bool prov_running_ = false;
  int64_t prov_started_ms_ = 0;
  bool ntp_running_ = false;
  int64_t ntp_started_ms_ = 0;
  bool provisioned_ = false;
  char stored_ssid_[33];
  char stored_pass_[65];
  uint32_t http_op_ = 0;
  int64_t http_started_ms_ = 0;
  uint32_t http_max_bytes_ = 0;
  char http_url_[192];
  char* http_body_ = nullptr;
  // The real fetch: the child of this emulator that is asking for the page, and the two files it
  // leaves behind (docs/85).
  bool http_real_ = false;
  bool http_bad_scheme_ = false;
  // Where a page that does not fit goes, and the chunk the copy goes through (docs/30, docs/85).
  hal::IStorage* http_sink_ = nullptr;
  char http_sink_path_[160] = {0};
  char http_chunk_[4096] = {0};
  pid_t http_pid_ = -1;
  // **The page that the phone's client is carrying** (26/12/2026): true while the thread of the
  // request is the one that will answer, so the poll does not wait on a child there is none of.
  bool http_android_ = false;
  char http_body_path_[256] = {0};
  char http_meta_path_[256] = {0};
  // **The certificate expected, in a file so that `curl` can read it** (1.1.7, docs/47): the board gives it to the client
  // of `esp_http_client` and here it goes with `--cacert`, so the same thing that happens on the board happens on the PC and a self-signed
  // camera can really be tried before having it at hand.
  char http_cert_path_[256] = {0};
  // **What a POST carries** (26/12/2026): the body in a file so that `curl` can send it exactly as it is
  // (`--data-binary @file`) and the headers in two short lists, which is what an API of a language model asks for.
  char http_post_path_[256] = {0};
  char http_post_body_[LUNOK_POST_CAP + 1] = {0};
  uint32_t http_post_len_ = 0;
  static const int kHttpHeaders = 2;
  char http_header_name_[kHttpHeaders][32] = {{0}};
  char http_header_value_[kHttpHeaders][160] = {{0}};
  int http_header_count_ = 0;
  // **The two things `curl` reads on its command line**: the path of the body as `@file` and each header as
  // `Name: value`. They live as long as the child does, because `argv` points at them (docs/85). On the phone there is
  // no `curl` and no `argv`: the headers go to the phone's client as pairs (docs/85).
  char http_post_file_arg_[288] = {0};
#if !defined(__ANDROID__)
  char http_header_arg_[kHttpHeaders][200] = {{0}};
#endif
};

// ---- the fake radio (0.190.200) ----
//
// **The radio this band does not have, made of three tables and a counter.** NimBLE is a stack of the chip and here there is none, so
// at the prompt there would be no radio and the keyboard of the air could not be looked at or measured without the board in hand (the owner: *«that way we can
// measure everything in detail and make the emulator more realistic»*). What this lie has of honest: **whoever decides whether there is a radio is the build
// of the model** —the ATOM carries it in its `sdkconfig` and the Paper does not, so an emulator of the Paper still has no radio—, the devices
// of the air are a table of this file and not a scan of anybody's room, and the addresses are all `C0:FF:EE:…` so that whoever
// reads the list does not think they have found a real phone (docs/50, docs/85).
namespace {
struct FakePeer {
  const char* name;
  uint16_t appearance;
  uint16_t service;
  int8_t rssi;
  uint8_t addr[6];
};

// **One of each thing an announcement can say** (0.190.196): a keyboard with the HID service, a mouse, a phone, a television called
// like the ones of the living room and one that does not say what it is called —which is the case that made it clear that the name travels in the response of the scan—. It is the
// list that is looked at when `bt host scan` is touched and the one the tests of this path can use (docs/50, docs/85).
const FakePeer kPeers[] = {
    {"Living room keyboard", 0x03C1, 0x1812, -58, {0xC0, 0xFF, 0xEE, 0x00, 0x00, 0x01}},
    {"Tablet mouse", 0x03C2, 0x1812, -71, {0xC0, 0xFF, 0xEE, 0x00, 0x00, 0x02}},
    {"Marta's Pixel", 0x0040, 0x180F, -66, {0xC0, 0xFF, 0xEE, 0x00, 0x00, 0x03}},
    {"[TV] Samsung AU7025", 0x0C41, 0, -83, {0xC0, 0xFF, 0xEE, 0x00, 0x00, 0x04}},
    {"", 0, 0, -90, {0xC0, 0xFF, 0xEE, 0x00, 0x00, 0x05}},
};
const uint8_t kPeerCount = static_cast<uint8_t>(sizeof(kPeers) / sizeof(kPeers[0]));

// **A character and its Usage ID**: the report of a boot keyboard is the modifiers, a byte that is not used and six Usage IDs, and a
// fake keyboard that did not know how to write would be a keyboard that only links (docs/50, docs/85).
bool usage_of(char c, uint8_t& usage, uint8_t& mods) {
  mods = 0;
  if (c >= 'a' && c <= 'z') {
    usage = static_cast<uint8_t>(0x04 + (c - 'a'));
    return true;
  }
  if (c >= 'A' && c <= 'Z') {
    usage = static_cast<uint8_t>(0x04 + (c - 'A'));
    mods = 0x02;  // the left Shift of the HID
    return true;
  }
  if (c >= '1' && c <= '9') {
    usage = static_cast<uint8_t>(0x1E + (c - '1'));
    return true;
  }
  switch (c) {
    case '0': usage = 0x27; return true;
    case ' ': usage = 0x2C; return true;
    case '-': usage = 0x2D; return true;
    case '_': usage = 0x2D; mods = 0x02; return true;
    case '.': usage = 0x37; return true;
    case '/': usage = 0x38; return true;
    case ':': usage = 0x33; mods = 0x02; return true;
    default: return false;
  }
}
}  // namespace

// **The whole fake radio, both sides at once**: our keyboard (which here has nobody at the other end unless the run says so) and
// the host, which scans the table above, links to it and receives what the keyboard of that end writes. What it does **not** do is lie about
// the state: `keyboard_connected` and `host_connected` are false until the run or a command makes them true, and the `bt` of the prompt says
// the same as it would say on the board (docs/50, docs/85).
class FakeBluetooth : public IBluetooth {
 public:
  // **The radio is there if the model carries it**: the platform only hands this object out when the build of the board has it, and that is why
  // these two always answer yes —the only way of not having it is not having the object (docs/50).
  bool can_bluetooth() const override { return true; }
  bool can_host() const override { return true; }

  bool keyboard_start(const char* name) override {
    refused_memory_ = false;
    if (emu::options().bt_fail) return false;
    // **The board that does not fit, a single time** (0.200.70): the first attempt is the one of a run that already has a page in front and does not
    // fit; the ones after it are the attempts of a board that started again with its heap empty. El model recorda quants intents queden i
    // read the option twice, because what has to be able to happen once and that is it (docs/50, docs/85).
    const bool no_room = emu::options().bt_nomem || emu::options().nomem_always;
    if (no_room && (emu::options().nomem_always || nomem_left_ > 0)) {
      if (!emu::options().nomem_always) --nomem_left_;
      refused_memory_ = true;
      return false;
    }
    device_on_ = true;
    snprintf(name_, sizeof name_, "%s", (name != nullptr && name[0] != '\0') ? name : "lunokOS");
    return true;
  }
  void keyboard_stop() override { device_on_ = false; }
  // **A phone at the other end only if the run puts it there** (`--bt-connected`): a keyboard that said somebody is there when they are not would send
  // characters into the void, which is what this question exists to prevent (docs/50).
  bool keyboard_connected() const override { return emu::options().bt_connected; }
  const char* device_name() const override { return name_; }

  bool keyboard_tap(uint8_t mods, uint8_t usage) override {
    (void)mods;
    (void)usage;
    return device_on_ && emu::options().bt_connected;
  }
  // **The latch of the sleep, like the one of the board**: the radio wants the chip awake while the keyboard is on or while somebody is linked at
  // the other end (docs/50, docs/60).
  bool wants_the_chip_awake() const override { return device_on_ || beacon_on_ || battery_on_ || console_on_ || paired_ >= 0; }

  // **The beacon, like the one of the board** (0.194.0): the model keeps the four numbers and says it is on, so the prompt and the tests
  // can see what the board will see without a real radio —which there is not here— (docs/50, docs/85).
  bool beacon_start(const Beacon& beacon) override {
    if (emu::options().bt_fail) return false;
    beacon_ = beacon;
    beacon_on_ = true;
    return true;
  }
  void beacon_stop() override { beacon_on_ = false; }
  bool beacon_on() const override { return beacon_on_; }

  // **The battery and the console of the model** (0.196.0): the emulator keeps the two switches and says so, and what comes out through the console is
  // **written in the log** —it is what a phone app would receive, and that way a test can see that the mirror works— (docs/50, docs/85).
  bool battery_on() override {
    if (emu::options().bt_fail) return false;
    battery_on_ = true;
    return true;
  }
  void battery_off() override { battery_on_ = false; }
  bool battery_is_on() const override { return battery_on_; }
  // **The reason of the model** (0.200.63): the same sentence the board's driver gives when its radio does not come up, so
  // a test can see that what reaches the page is the reason and not the code alone (docs/30, docs/85).
  const char* last_error() const override {
    if (refused_memory_) return "not enough memory for the stack (--bt-nomem)";
    return emu::options().bt_fail ? "the radio of this model does not answer (--bt-fail)" : "";
  }
  // **And the question of the kernel** (0.200.70): the driver is the only one that knows whether the radio was refused for memory or for a fault.
  bool last_refusal_was_memory() const override { return refused_memory_; }
  bool battery_level(uint8_t percent) override {
    level_ = percent;
    ++levels_seen_;
    return battery_on_ && emu::options().bt_connected;
  }
  void console_sink(ConsoleSink sink) override { console_sink_ = sink; }
  bool console_on() override {
    if (emu::options().bt_fail) return false;
    console_on_ = true;
    return true;
  }
  void console_off() override { console_on_ = false; }
  bool console_is_on() const override { return console_on_; }
  bool console_send(const uint8_t* data, uint16_t len) override {
    if (!console_on_ || !emu::options().bt_connected) return false;
    // **What the other side would receive, in the log of the run**: the bytes of the console as a notification would carry them, which is what makes
    // a test be able to say «the console has answered» (docs/85).
    hal::logf(pal::kLogDebug, "BT", "console out (%u B): %.*s", static_cast<unsigned>(len), static_cast<int>(len),
              reinterpret_cast<const char*>(data));
    return true;
  }

  bool host_on() override {
    if (emu::options().bt_fail) return false;
    host_on_ = true;
    return true;
  }
  void host_off() override {
    host_on_ = false;
    paired_ = -1;
  }
  bool host_is_up() const override { return host_on_; }

  uint8_t host_scan(uint32_t ms, Peer* out, uint8_t cap) override {
    if (emu::options().bt_fail || out == nullptr || cap == 0) return 0;
    // The board switches the stack on to scan, and the scan blocks whoever asks for it: here they are the seconds the prompt has asked for, and
    // `--no-delay` is an emulator that does not pay the clock (docs/50, docs/85).
    host_on_ = true;
    if (emu::options().delays && ms > 0) usleep(static_cast<useconds_t>(ms) * 1000u);
    uint8_t seen = 0;
    for (uint8_t i = 0; i < kPeerCount && seen < cap; ++i) {
      if (static_cast<int32_t>(i) >= emu::options().bt_peers) break;
      Peer& peer = out[seen++];
      memset(&peer, 0, sizeof peer);
      memcpy(peer.addr, kPeers[i].addr, sizeof peer.addr);
      peer.addr_type = 0;
      snprintf(reinterpret_cast<char*>(peer.name), sizeof peer.name, "%s", kPeers[i].name);
      peer.hid = (kPeers[i].service == 0x1812);
      peer.rssi = kPeers[i].rssi;
      peer.appearance = kPeers[i].appearance;
      peer.service = kPeers[i].service;
    }
    return seen;
  }

  bool host_pair(uint8_t index) override {
    if (emu::options().bt_fail) return false;
    if (static_cast<int32_t>(index) >= emu::options().bt_peers || index >= kPeerCount) return false;
    host_on_ = true;
    paired_ = static_cast<int8_t>(index);
    type_the_text_of_the_other_side();
    return true;
  }
  bool host_connected() const override { return paired_ >= 0; }
  // **Coming back on their own if there is a link**: the board asks the store of the NVS and here the link is `paired_`, so a
  // emulator just born has nothing to come back to and says so (docs/50, docs/85).
  bool host_reconnect() override {
    if (emu::options().bt_fail || paired_ < 0) return false;
    host_on_ = true;
    return true;
  }
  void host_forget() override { paired_ = -1; }
  // **The lights of the virtual keyboard**: here nobody asks for them, and a zero is what the board says when none has arrived. What
  // is true is that the question exists and that the path that reads it can be tried (docs/50).
  uint8_t keyboard_leds() const override { return leds_; }

  // **The fake radio listens when there is somebody**: what the model wants is for a page to behave the same as on the board, and there the CCCD
  // arriba de seguida (0.190.208).
  bool reports_enabled() const override { return keyboard_connected(); }
  // **The two things, and no choice** (0.191.0): the board always publishes the keyboard and the mouse, so the model answers the same as
  // the real board and there is no door to change it (docs/50, docs/85).
  bool report_enabled(hal::IBluetooth::Report which) const override {
    (void)which;
    return keyboard_connected();
  }
  bool mouse_move(int8_t dx, int8_t dy) override {
    (void)dx;
    (void)dy;
    return device_on_ && emu::options().bt_connected;
  }
  bool mouse_press(uint8_t buttons) override {
    if (!device_on_ || !emu::options().bt_connected) return false;
    buttons_ = buttons;
    return true;
  }
  bool mouse_click(uint8_t buttons) override {
    if (!mouse_press(buttons)) return false;
    buttons_ = 0;
    return true;
  }
  uint8_t mouse_buttons() const override { return buttons_; }

  void host_sink(HostSink sink) override { sink_ = sink; }

 private:
  // **What the keyboard of the other end writes when it links** (`--bt-type`): the eight bytes of a boot report, one key at a time, and
  // the path is the real one —`host_sink` is `kernel::bt::keys_arrived` and from there it goes to `shell::feed`—, which is what makes this option
  // a test of the report and not a sentence written at the prompt (docs/50, docs/85). **The carriage return is not faked**: a key
  // that ran a command from inside another command would go back into the shell, and what is wanted here is the report.
  void type_the_text_of_the_other_side() {
    const char* text = emu::options().bt_type;
    if (text == nullptr || sink_ == nullptr) return;
    static uint8_t quiet[8] = {};
    for (const char* c = text; *c != '\0'; ++c) {
      if (*c == '\r' || *c == '\n') break;
      uint8_t usage = 0;
      uint8_t mods = 0;
      if (!usage_of(*c, usage, mods)) continue;
      const uint8_t pressed[8] = {mods, 0, usage, 0, 0, 0, 0, 0};
      sink_(pressed, 8);
      sink_(quiet, 8);
    }
  }

  char name_[32] = "lunokOS";
  bool device_on_ = false;
  bool host_on_ = false;
  // **What was missing on the last attempt** (0.200.70) and how many attempts without memory are left: a single one, because what is imitated is a board
  // that does not fit until it restarts (docs/50, docs/85).
  bool refused_memory_ = false;
  int nomem_left_ = 1;
  // **The beacon of the model** (0.194.0): the four numbers in the air and whether it is there.
  bool beacon_on_ = false;
  Beacon beacon_ = {};
  // **And the two services of 0.196.0**: the switches, the level that was sent and how many times.
  bool battery_on_ = false;
  bool console_on_ = false;
  uint8_t level_ = 0;
  uint32_t levels_seen_ = 0;
  ConsoleSink console_sink_ = nullptr;
  int8_t paired_ = -1;
  uint8_t leds_ = 0;
  uint8_t buttons_ = 0;
  HostSink sink_ = nullptr;
};

// **The name of this board in the emulator** (1.1.0, docs/47): the real one comes out of the eFuse of the chip and a PC does not have one, so the
// model gives a stable `lunokOS-XXXX` and different for every model —which is what makes the URL of an emulated camera readable and
// what makes two copies of the same model say the same name, like the board (docs/85)—. It is no invention of the board: the real name
// is the one of the Bluetooth keyboard and this is the substitute for what is not here.
void emulator_name(char* out, size_t cap) {
  if (out == nullptr || cap == 0) return;
  uint32_t hash = 2166136261u;
  const char* id = emu::model().name;
  for (const char* at = id; at != nullptr && *at != '\0'; ++at) {
    hash = (hash ^ static_cast<uint8_t>(*at)) * 16777619u;
  }
  snprintf(out, cap, "lunokOS-%04X", static_cast<unsigned>(hash & 0xFFFFu));
}

// **The boards the Android device answers to** (26/12/2026): no manifest names `android-device`, so the
// model accepts the names of every board of this emulator —the six models and the bare ESP32 of the
// DevKit— and the apps arrive as they do on the PC (docs/40, docs/85).
const char* const kAndroidBoards[] = {
    "android-device", "m5stack-atom", "m5stack-atom-matrix", "m5stack-paper",
    "ttgo-t-koala",   "lilygo-t5s3-epaper-pro", "m5-timer-camera-f", "esp32dev"};
const uint32_t kAndroidBoardCount = static_cast<uint32_t>(sizeof(kAndroidBoards) / sizeof(kAndroidBoards[0]));

class EmulatorPlatform : public IPlatform {
 public:
  const char* id() const override { return board::id(); }
  const char* family() const override { return board::family(); }
  bool emulator() const override { return board::emulator(); }

  uint32_t board_count() const override {
    return emu::model_is("android-device") ? kAndroidBoardCount : 1;
  }
  const char* board_name(uint32_t index) const override {
    if (!emu::model_is("android-device")) return (index == 0) ? id() : nullptr;
    return (index < kAndroidBoardCount) ? kAndroidBoards[index] : nullptr;
  }

  // **The state of the start** (0.190.68, the owner: *«remember that the esp32 has states at start»*): on the board it is said by
  // `esp_reset_reason()` and here it is said by the model of the sleep —the current arriving, a deep sleep or a restart asked for—, so the
  // kernel can say the same on a PC as on the board (docs/50, docs/85).
  ResetCause reset_cause() const override { return emu::the_reset(); }

  // **A PC has no pin that holds its supply** (0.189.24): the call is counted so a case of this suite can say
  // that the boot asks for it, which is the half of the Paper's problem a host can check (docs/50, docs/85).
  void hold_the_power() override { ++g_held_the_power; }

  // **The circle under the screen, if the run puts it there** (0.190.288): no model of this emulator has the false button of the T5S3's front, so
  // the switch of the Input tab would have no key to try itself on (docs/50, docs/85).
  // **Whether the keys walk the page, which is a question of the board** (0.192.6): the dial of the Paper moves the ring; the single key of the T5S3
  // does not, and the HAL of the board says it. Here the model says it (docs/30, docs/50).
  bool keys_are_for_the_page() const override { return emu::model().keys_for_the_page; }

  // **The circle of the front, which belongs to the model or to the run** (0.192.4): the T5S3 has a real one and `--swbutton` still serves to put one
  // on a model that does not have it (docs/50, docs/85).
  // **Whether painting is computing, which is a question of the board** (0.192.4): on the T5S3 there is no panel controller and the rows have to be
  // gathered by the processor, so the clock cannot go down in the middle of a paint; the Paper has a controller and waits for ink
  // (docs/50, docs/95).
  bool a_paint_is_work() const override { return emu::model().paint_is_work; }

  bool a_button_under_the_glass() const override {
    return emu::model().sw_button || emu::options().button_under_the_glass;
  }

  // One board, and it is the one this emulator was told to be: an app is accepted or
  // refused here exactly as it would be on that board, which is the only way a manifest
  // tried on the PC means anything on the glass (docs/40, docs/85). The default of
  // IPlatform is already this answer, so there is nothing to override.

  const Caps& caps() const override {
    // The emulator can be told to be another board between two boots —`use_board` in the tests does
    // exactly that— and a cached answer from the model before would be a lie about the hardware: the
    // cache is keyed by the model, not by "already built once" (docs/85).
    const char* model = emu::model().name;
    if (!built_ || built_for_ != model) {
      built_ = true;
      built_for_ = model;
      caps_ = Caps();
      caps_.add(kCapConsole);
      // /littlefs is mandatory: it is the directory <fs_dir>/littlefs.
      if (emu_storage("/littlefs") != nullptr) caps_.add(kCapLittlefs);
      // The card is advertised only when one is in the slot, the same rule as the board
      // and the same as the flash: a capability that is not there is not promised
      // (docs/50, docs/70). The ATOMs have no slot at all, so a directory in the state does not
      // give them one.
      if (emu::model().slot && emu_storage("/sd") != nullptr) caps_.add(kCapSd);
      // The battery is a number the person sets, and only on a board that has a gauge (docs/85).
      if (emu::model().gauge && (emu::options().battery_mv > 0 || emu::device_battery().present)) caps_.add(kCapBattery);
      caps_.add(kCapRtc);
      // The key-value store is one file per key under <state_dir>/nvs (docs/70).
      caps_.add(kCapNvs);
      // A fake radio, not the PC's network: it connects to nothing, and the
      // provisioning access point is a fake too (docs/85).
      if (!emu::options().wifi_absent) {
        caps_.add(kCapWifi);
        caps_.add(kCapProvisioning);
        // A page: this band serves a fake one and docs/85 says so (docs/30).
        caps_.add(kCapHttp);
      }
      // Both sleeps are a fake and they say so: the clock jumps instead of the PC
      // stopping (docs/85).
      // **And only if the model sleeps** (0.200.75, the owner: *«the m5-atom models (all of them) have neither sleep nor light nor deep enabled … The
      // system and the settings of cfg have to agree with the lack of sleep of the esp32»*): the model of an ATOM has no nap and no key
      // that wakes it, so announcing the two depths was a table that said the opposite of the model —and the `sleep` of the prompt,
      // the idle policy and the switch of the settings all read it— (docs/50, docs/60, docs/85).
      if (emu::model().sleeps) {
        caps_.add(kCapSleepLight);
        caps_.add(kCapSleepDeep);
      }
      caps_.add(kCapRtcWake);
      // **The glass and the finger are the model's** (`Model::glass`, `Model::touch`): the Paper draws
      // and a finger goes through it, and the binary turns both on unless the run says no. Without this
      // line an app that asks `sys.caps().display` was told no on an emulator that had one, while the view
      // behind it was there and the boot line said so (found running `layers` on the emulator, 1/11).
      if (emu::model().glass && emu::options().display) {
        caps_.add(kCapDisplay);
        // **And the screen of this model is washed whole at every start** (0.192.10): the panel of the T5S3 keeps the ghost of what it
        // was showing, and the model says so with the same capability the board's HAL adds (docs/50, docs/85).
        if (emu::model().wash_at_boot) caps_.add(kCapWashAtBoot);
      }
      if (emu::model().touch && emu::options().touch) caps_.add(kCapTouch);
      // The light and the sensor are the hardware of the model and of nobody else (docs/50).
      if (emu::model().lights > 0) caps_.add(kCapLed);
      // **A key the firmware can read, and the model says it** (1.1.23): it was a fixed line and the TimerCamera and the
      // T-Koala —neither of the two has a key the HAL reads— answered yes, while their board says no
      // (docs/50, docs/85).
      if (emu::model().keys > 0) caps_.add(kCapInput);
      if (emu::model().imu) caps_.add(kCapImu);
      // The air: the model's, and only the model's (docs/50, docs/85).
      if (emu::model().env) caps_.add(kCapEnv);
      // **And the LoRa radio, if the model carries it** (0.192.49): the T5S3 is the only board of this emulator with an SX1262, and
      // the model says it so that a sweeping app can say «this board does not listen» instead of drawing an empty air
      // (docs/30, docs/50, docs/85).
      if (emu::model().lora) caps_.add(kCapLora);
      // **And the sky receiver, if the model carries it** (0.192.63): the same rule as the radio, so that a page of the sky can
      // say «this board does not look at the sky» instead of drawing a map with the sky empty (docs/30, docs/50).
      if (emu::model().gps) caps_.add(kCapGps);
      // **And the notifications, when the model is a phone** (26/12/2026): the capability says that the board reads the
      // notifications of its phone, and it is what an app asks before drawing a page of them (docs/30, docs/50, docs/85).
      if (emu::emu_notifications() != nullptr) caps_.add(kCapNotifications);
      // **And the launcher of the phone** (26/12/2026): the capability says that this board can list the apps of its
      // phone and be its home screen, which is what an app asks before making a page of them (docs/30, docs/50).
      if (emu::emu_launcher() != nullptr) caps_.add(kCapLauncher);
      // **And the accessibility service of the phone** (26/12/2026): the capability says that this board can ask the
      // phone for a picture of its screen, which is what an app asks before mounting a page of it (docs/30, docs/50,
      // docs/85).
      if (emu::emu_accessibility() != nullptr) caps_.add(kCapAccessibility);
      // **And the clipboard of the phone** (26/12/2026): the text a person copied in the phone, which a long press on a
      // box of text pastes at the caret. Only the model that is a phone has it (docs/30, docs/50, docs/85).
      if (emu::emu_clipboard() != nullptr) caps_.add(kCapClipboard);
      // **And the microphone of the phone** (27/12/2026): the sound the person speaks, recorded by Android. Only the model
      // that is a phone has it (docs/30, docs/50, docs/85).
      if (emu::emu_microphone() != nullptr) caps_.add(kCapMicrophone);
      // **And the image sensor, if the model carries it** (1.1.0, docs/47): the TimerCamera-F is the only board of this emulator
      // with a camera, and the model says it so that an app can say «this board does not take photos» before setting anything up (docs/85).
      if (emu::model().camera && !emu::options().camera_absent) caps_.add(kCapCamera);
      // **And the name of the model** (1.1.0): what `sys.name()` and the mDNS say, installed here because it is read before anything.
      hal::set_board_name(&emulator_name);
    }
    return caps_;
  }

  uint32_t heap_limit_kb() const override {
    // What the model's board answers, and only that: the Paper says its PSRAM (8 MB) and the ATOMs say
    // nothing, which is the kernel's own ceiling. `--mem-cap` may lower it and never raise it, because
    // the firmware on the glass is the one being emulated (docs/75, docs/85).
    const uint32_t board = emu::model().app_limit_kb;
    const int32_t kb = emu::options().mem_cap_kb;
    if (kb <= 0) return board;
    const uint32_t asked = static_cast<uint32_t>(kb);
    const uint32_t most = (board > 0) ? board : emu::model().heap_kb;
    return (asked > most) ? most : asked;
  }

  // Built on first use: the options that say which clock it is (`--now`,
  // `--time-scale`) are set by main() after this object exists.
  // What the model's board carries as extra memory, and **what is left of it**: the blocks come from
  // the PC's heap, but their books are the board's —the ceilings the run set from the model— so `mem`
  // and `sys.heap()` say what the glass would say and a block that does not fit is refused (docs/75,
  // docs/85). A run with no ceilings counts nothing and answers the total, which is what it did before
  // the books existed.
  ExtraMemory extra_memory() const override {
    ExtraMemory out;
    out.chip_bytes = emu::model().psram_chip_kb * 1024u;
    out.total_bytes = emu::model().psram_kb * 1024u;
    const pal::MemoryLeft left = pal::memory_left(true, false);
    const uint32_t counted = static_cast<uint32_t>(left.free_bytes);
    out.free_bytes = left.counted ? ((counted > out.total_bytes) ? out.total_bytes : counted)
                                  : out.total_bytes;
    // **What the chip has and the CPU cannot address** (0.200.68): the model says how big the chip is and how much of it this
    // board maps, and the rest is the memory a switcher of banks would have to reach —four megabytes on the Paper, none on the
    // T5S3, which maps all eight—. It is not a heap here either: the emulator has no switcher, and what it answers is what the
    // board would say about it (docs/50, docs/75, docs/85).
    if (out.chip_bytes > out.total_bytes) {
      out.himem_bytes = out.chip_bytes - out.total_bytes;
      out.himem_free_bytes = out.himem_bytes;
    }
    return out;
  }

  IClock* clock() override { return &host_clock(); }
  IStorage* storage(const char* mount) override { return emu_storage(mount); }
  IKeyValue* nvs() override { return emu_nvs(); }
  INet* net() override {
    if (emu::options().wifi_absent) return nullptr;
    static HostNet instance;
    return &instance;
  }
  // **The radio belongs to the model and to its build** (0.190.200): the ATOM carries one and the Paper does not, and an option cannot make a hardware appear
  // that the board does not have —what it can do is take it out (`--no-bt`) or make the stack not start (`--bt-fail`)— (docs/50, docs/85).
  IBluetooth* bluetooth() override {
    if (!emu::model().bt || emu::options().bt_absent) return nullptr;
    static FakeBluetooth instance;
    return &instance;
  }
  // **The camera of the model** (1.1.0): a sensor with a real JPEG inside, or none with `--no-camera` (docs/47, docs/85).
  ICamera* camera() override { return emu::the_camera(); }
  // **The web service of the model** (1.1.0): a real socket at 127.0.0.1, without TLS, or nullptr with `--web-port 0` (docs/85).
  IWebServer* web() override { return emu::the_web_server(); }
  IMdns* mdns() override { return emu::the_mdns(); }
  IPower* power() override {
    static FakePower instance;
    return &instance;
  }
  ISurface* display() override {
    // **The glass of the model**: the Paper draws on a panel and the ATOMs have no screen, so an option
    // cannot make one appear — an emulator of an ATOM with a glass is a board nobody can buy. The binary
    // turns `Options::display` on for a model that has one (docs/85).
    if (!emu::model().glass || !emu::options().display) return nullptr;
    return emu::memory_surface();
  }
  ILed* led() override {
    // A board with no light has no light to return, the same as the real one (docs/50).
    if (emu::model().lights == 0) return nullptr;
    static FakeLed instance;
    return &instance;
  }
  // **The LoRa radio** (0.192.49): only the model that carries it, and only to listen. What it gives is an invented air
  // —three nodes at 868 and a button at 433.92— that gives a page of sweeping something to show (docs/50, docs/85).
  ILora* lora() override { return emu::emu_lora(); }
  IGps* gps() override { return emu::emu_gps(); }
  // **The notifications of the phone** (26/12/2026): the queue the Android band fills from its
  // `NotificationListenerService`, and `nullptr` on every model that is not a phone (docs/50, docs/85).
  INotifications* notifications() override { return emu::emu_notifications(); }
  // **And the phone as a launcher** (26/12/2026): the apps of the phone, the door to start one and its home screen.
  // `nullptr` on every model that is not a phone (docs/50, docs/85).
  ILauncher* launcher() override { return emu::emu_launcher(); }
  // **And the accessibility service of the phone** (26/12/2026): null on every board that is not a phone (docs/50, docs/85).
  IAccessibility* accessibility() override { return emu::emu_accessibility(); }
  // **And the clipboard of the phone** (26/12/2026): null on every board that is not a phone (docs/50, docs/85).
  IClipboard* clipboard() override { return emu::emu_clipboard(); }
  IMicrophone* microphone() override { return emu::emu_microphone(); }
  IImu* imu() override {
    if (!emu::model().imu) return nullptr;
    static FakeImu instance;
    return &instance;
  }
  ISensor* sensor() const override {
    if (!emu::model().env) return nullptr;
    static FakeSensor instance;
    return &instance;
  }
  IInput* input() override {
    // **A board with no key the firmware reads gives none** (1.1.23): the TimerCamera and the T-Koala
    // returned a `FakeInput` here and their HAL returns `nullptr`, so `button.available()` said one thing and
    // `sys.caps().input` another on the same board (docs/50, docs/85).
    if (emu::model().keys == 0) return nullptr;
    static FakeInput instance;
    return &instance;
  }
  uint32_t simulated_instruction_ns() override {
    // **The instructions of the app at the frequency the board is set to**: an emulator that is not paying the
    // times of the hardware does not pay these either, and a board is not asked because its instruction
    // already takes the time it takes (docs/85). 160 MHz is the frequency every board of this family
    // starts at, and the number the option is given is the cost at that speed.
    const emu::Options& opts = emu::options();
    if (!opts.delays || opts.lua_ns_160 <= 0) return 0;
    IPower* supply = power();
    const uint32_t mhz = (supply != nullptr && supply->cpu_mhz() > 0) ? supply->cpu_mhz() : 160;
    return static_cast<uint32_t>(opts.lua_ns_160) * 160u / mhz;
  }
  ITouch* touch() const override {
    // **The panel of the model**, when the run has not taken it away (`--no-touch`): a GT911 in the frame
    // of this unit that costs what the bus costs and hands a frame over once. The ATOMs have no panel at
    // all (docs/85).
    if (!emu::model().touch || !emu::options().touch) return nullptr;
    return emu::touch_panel();
  }

 private:
  mutable Caps caps_;
  mutable bool built_ = false;
  // Which model the cached capabilities are about. A board is a board and the emulator changes which
  // one it is, so the answer has a name attached (docs/85).
  mutable const char* built_for_ = nullptr;
};

EmulatorPlatform g_platform;

}  // namespace

IPlatform& platform() { return g_platform; }

}  // namespace hal


// What the fake light shows, for the tests: the band answers for itself and not
// through the kernel, so a policy that decides a colour and never paints it is
// caught (docs/85).
namespace emu {

uint8_t led_red() {
  hal::ILed* light = hal::platform().led();
  return (light != nullptr) ? static_cast<hal::FakeLed*>(light)->red() : 0;
}

uint8_t led_green() {
  hal::ILed* light = hal::platform().led();
  return (light != nullptr) ? static_cast<hal::FakeLed*>(light)->green() : 0;
}

uint8_t led_blue() {
  hal::ILed* light = hal::platform().led();
  return (light != nullptr) ? static_cast<hal::FakeLed*>(light)->blue() : 0;
}

uint32_t led_frames() {
  hal::ILed* light = hal::platform().led();
  return (light != nullptr) ? static_cast<hal::FakeLed*>(light)->frames() : 0;
}

bool led_pixel(uint32_t index, uint8_t& r, uint8_t& g, uint8_t& b) {
  hal::ILed* light = hal::platform().led();
  if (light == nullptr) return false;
  return static_cast<hal::FakeLed*>(light)->light(index, r, g, b);
}

// The emulator's clock, moved by hand: a test that watches a five-second breath does not wait
// five seconds for it (docs/30, docs/85).
void advance_ms(int64_t delta) { hal::emulator_advance_clock(delta); }

// **And the monotonic counter that the `EN` pin takes back to zero** (0.192.8): a reset of the chip is not a wake-up —the `esp_timer` starts again
// with the firmware—, so what measures a sleep does not count the time the process has lived before the pin. **The hour does not move**,
// which is what `note_the_chip_restarted` already says for the deep sleep, and that is why the pin comes in through the same door (docs/50, docs/60).
void the_chip_was_reset() { hal::emulator_the_chip_was_reset(); }

uint32_t held_the_power() { return g_held_the_power; }

}  // namespace emu
