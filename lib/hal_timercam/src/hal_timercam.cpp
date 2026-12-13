// Board: the M5Stack TimerCamera-F (ESP32-D0WDQ6-V3, 4 MB of flash, 8 MB of PSRAM of which the chip maps 4, a
// fisheye OV3660, a BM8563 with a coin cell, a 270 mAh cell behind a divider and a latch on its own supply). See
// docs/50-hal-and-boards.md for the sheet and for what is deliberately absent.
//
// What belongs to the chip is not written here: the filesystem, the key-value store, the sleep, the radio and the
// console are the ESP32's, all of it in lib/hal_esp32 (docs/50). What is left is what only this board can say: the
// pin of its light, the latch that keeps it alive, the divider of its cell and the clock chip it was born with.
//
// **Everything here is from the manufacturer's sheet** (docs.m5stack.com/en/unit/TimerCamera-F, PinMap section, and
// the `Sch_M5TimerCAM` schematic of M5, and its own library `m5stack/TimerCam-arduino`: `Power_Class.h` says
// `POWER_HOLD_PIN 33`, `POWER_LED_PIN 2` and `BAT_ADC_PIN 38`, and `Power_Class.cpp` gives the voltage as
// `esp_adc_cal_raw_to_voltage(raw) / 0.661`). None of this is a measurement of this table: the board is not here, and
// what has not been measured is not invented (docs/50, docs/95).
//
// No <Arduino.h> here: this file talks to the IDF directly, like every board HAL of the project.
#include <cstdio>
#include <cstring>

#include <driver/gpio.h>
#include <esp_heap_caps.h>
#include <esp_sleep.h>

#include "board/identity.h"
#include "esp32/battery.h"
#include "esp32/web.h"
#include "esp32/bluetooth.h"
#include "esp32/bm8563.h"
#include "esp32/caps.h"
#include "esp32/clock.h"
#include "esp32/extra_memory.h"
#include "esp32/net.h"
#include "esp32/nvs.h"
#include "esp32/power.h"
#include "esp32/reset.h"
#include "esp32/rtc_clock.h"
#include "esp32/rtc_memory.h"
#include "esp32/storage.h"
#include "hal/hal.h"

namespace hal {
namespace {

// **The latch of the supply** (GPIO33): the cell of this board reaches the chip through a latch that this firmware
// has to hold up, and letting it go is the board switching itself off. The maker's library drives it high in its own
// `begin()`; a board that boots and does not drive it is a board that dies the moment the cable is pulled (docs/50).
const uint8_t kPowerHoldPin = 33;

// **The status light** (GPIO2): a plain LED and not an addressable chip, so the HAL turns the pin on and there is no colour
// (docs/50).
const uint8_t kLedPin = 2;

// **The cell, behind the divider of the board** (GPIO38): the maker reads it on ADC1 channel 2 with an eleven decibel
// attenuation and divides what the ADC says by **0.661**, so the divider is 1000/661 and not the double of any other
// board. With two the number would be a third higher than the cell and the battery page would lie (docs/50, docs/95).
const BatteryPins kBatteryPins = {38, 1000, 661};

// **The real clock of this board**: a BM8563 on its own I2C —SCL GPIO14 and SDA GPIO12 on the maker's PinMap,
// and not the ones of the HY2.0 port, which are G13 and G4— with the coin cell behind it, which is what makes the hour survive
// al cable (docs/50, docs/60).
const uint8_t kBm8563SdaPin = 12;
const uint8_t kBm8563SclPin = 14;
const uint8_t kBm8563Address = 0x51;

// **The pins of the camera, and who drives them** (docs/50, docs/47): the OV3660 of this board is on the pins the maker
// prints —SIOC G23, SIOD G25, XCLK G27, VSYNC G22, HREF G26, PCLK G21, D0 G32, D1 G35, D2 G34, D3 G5, D4 G39,
// D5 G18, D6 G36, D7 G19, RESET G15 and no PWDN—. The list was written in 1.0.20 so as not to start guessing, and
// since 1.1.0 it is `camera()` of this file that puts it into `CameraWiring`, with the 10 MHz clock of the
// fabricant (docs/50, docs/90).

// A light with one channel, driven by a GPIO: the painted frame becomes on or off. The colour is lost because the
// hardware has no colour to lose, and `max_value` stays 255, which is the range every page already paints in
// (docs/50).
class GpioLed : public ILed {
 public:
  explicit GpioLed(uint8_t pin) : pin_(pin) {}

  uint32_t count() override { return 1; }
  uint32_t max_value() override { return 255; }

  bool fill(uint8_t r, uint8_t g, uint8_t b) override { return pixel(0, r, g, b); }

  bool pixel(uint32_t index, uint8_t r, uint8_t g, uint8_t b) override {
    if (index != 0) return false;
    on_ = (r != 0 || g != 0 || b != 0);
    return true;
  }

  void show() override {
    if (!ready_) {
      gpio_config_t out = {};
      out.pin_bit_mask = 1ULL << pin_;
      out.mode = GPIO_MODE_OUTPUT;
      out.pull_up_en = GPIO_PULLUP_DISABLE;
      out.pull_down_en = GPIO_PULLDOWN_DISABLE;
      out.intr_type = GPIO_INTR_DISABLE;
      gpio_config(&out);
      ready_ = true;
    }
    gpio_set_level(static_cast<gpio_num_t>(pin_), on_ ? 1 : 0);
  }

 private:
  uint8_t pin_;
  bool on_ = false;
  bool ready_ = false;
};

// **The latch, set once and never taken down by accident** (docs/50): the cell reaches the chip through here, so
// the first thing this band does is hold it, before any page or any application exists.
void hold_the_supply() {
  static bool held = false;
  if (held) return;
  held = true;
  gpio_config_t out = {};
  out.pin_bit_mask = 1ULL << kPowerHoldPin;
  out.mode = GPIO_MODE_OUTPUT;
  out.pull_up_en = GPIO_PULLUP_DISABLE;
  out.pull_down_en = GPIO_PULLDOWN_DISABLE;
  out.intr_type = GPIO_INTR_DISABLE;
  gpio_config(&out);
  gpio_set_level(static_cast<gpio_num_t>(kPowerHoldPin), 1);
}

// **Taking the latch down is switching the board off** (docs/50): the chip keeps running on the cable, so the deep sleep after it is
// what stops a board that has no supply to lose (the maker's `powerOff()` is these two lines and nothing else).
void let_the_supply_go() {
  gpio_set_level(static_cast<gpio_num_t>(kPowerHoldPin), 0);
  esp_deep_sleep_start();
}

// The BM8563, which is the clock of this board: the one with a coin cell behind it.
Bm8563* the_chip() {
  static Bm8563 chip(esp32_i2c(kBm8563SdaPin, kBm8563SclPin), kBm8563Address);
  return &chip;
}

// The clock this board hands over: the ESP32 counts, the chip remembers. It is the same shape the Paper uses, because
// it is the same chip with a cell behind it (docs/60).
IClock* timer_clock() {
  static RtcClock clock(the_chip(), esp32_clock(), "BM8563");
  static bool adopted = false;
  if (!adopted) {
    adopted = true;
    clock.adopt();
  }
  return &clock;
}

// **The energy of this board, which has a thing no other one has: the current in its hand** (docs/50, docs/60).
class TimerCamPower : public Esp32Power {
 public:
  // No key: the PWR button of this board is the supply and the RST button is the chip's reset, so the
  // timer is the only door of the chip (docs/50).
  TimerCamPower() : Esp32Power(-1) {}

  // The cell behind the maker's divider: the millivolts are a measurement and the percentage is the curve every board
  // of this house uses (hal/battery.h). `charging` says nothing and stays false, which is the truth of a board with no
  // pin to ask (docs/30, docs/50).
  bool battery(int& mv, int& pct, bool& charging) override {
    int read_mv = 0;
    if (!esp32_battery(kBatteryPins, read_mv)) return false;
    mv = read_mv;
    pct = static_cast<int>(battery_percent(read_mv));
    charging = false;
    return true;
  }

  // **This board can cut its own current** (docs/50): the latch of GPIO33 is the supply, and the maker's own
  // library lets it go to switch the board off.
  bool can_power_off() const override { return true; }
  bool deep_powers_off() const override { return true; }

  // **The way down is the maker's** (`Power_Class::timerSleep`): disarm the chip, arm it for the hour that was asked
  // for, and let the supply go. The chip's interrupt reaches the power circuit, so it is what turns the board back on
  // —the chip's own RTC timer would be armed on a board whose supply is gone— (docs/50, docs/60).
  //
  // **Sense hora, el corrent es queda aguantat**: a board that is only told to nap keeps its supply and comes back on
  // the chip's timer, which is what `Esp32Power` already does and what the cable case of the Paper does (docs/50).
  bool sleep(SleepMode mode, int64_t at_epoch_ms, bool keep_the_panel = false) override {
    if (mode != SleepMode::kDeep || at_epoch_ms <= 0) return Esp32Power::sleep(mode, at_epoch_ms, keep_the_panel);
    Bm8563* chip = the_chip();
    if (chip == nullptr || !chip->arm_at(at_epoch_ms)) {
      // **A time the chip does not know how to arm is no time at all**: the board keeps its supply and the chip's timer brings it
      // back, and the log says so instead of leaving a dead board until somebody presses PWR (docs/50, docs/60).
      fprintf(stdout, "power: the clock chip did not take the hour; the supply stays on\r\n");
      return Esp32Power::sleep(mode, at_epoch_ms, keep_the_panel);
    }
    fprintf(stdout, "power: the supply goes, and the BM8563 is what turns the board back on\r\n");
    let_the_supply_go();
    return true;  // the compiler's; the supply went and this never comes back
  }

  // **Apagar-se del tot** (docs/50): no alarm, no timer, only a person pressing PWR. The chip is disarmed first,
  // so that an alarm armed by a previous sleep does not switch on again a board that somebody has switched off.
  bool power_off() override {
    if (Bm8563* chip = the_chip()) chip->disarm();
    fprintf(stdout, "power: the supply goes and only the PWR key brings it back\r\n");
    let_the_supply_go();
    return false;  // never reached
  }
};

class TimerCamPlatform : public IPlatform {
 public:
  // **The latch before anything** (docs/50): the constructor runs before `app_main`, so the cell holds the chip
  // des del primer instant del boot i no des del primer `caps()`.
  TimerCamPlatform() { hold_the_supply(); }

  const char* id() const override { return board::id(); }
  const char* family() const override { return board::family(); }
  bool emulator() const override { return board::emulator(); }

  ResetCause reset_cause() const override { return esp32_reset_cause(); }

  const Caps& caps() const override {
    if (!built_) {
      built_ = true;
      // Everything the chip gives, and then only what this board has of its own (docs/50).
      caps_ = esp32_caps();
      // The filesystem is advertised only when it really mounts (docs/70).
      if (esp32_storage("/littlefs", kDataPartition) != nullptr) caps_.add(kCapLittlefs);
      // The status LED is one thing this board does with a person (docs/50).
      caps_.add(kCapLed);
      // **The cell, only when the divider gives a number that can be a battery**: the same rule as the card and the disk
      // (docs/50).
      int probe_mv = 0;
      if (esp32_battery(kBatteryPins, probe_mv)) caps_.add(kCapBattery);
      // **And the camera, which is what this board is** (1.1.0, docs/47): the sensor is soldered to the board and the driver of the
      // project (`espressif/esp32-camera`, docs/80) goes to all the bands, so the capability is a property of the
      // box and not a question to the build —`caps()` is `const` and `camera()` is not because it opens the sensor when a
      // photo is asked of it—. Without this line `sys.caps().camera` was false on the board that **is** a camera, and the `run` refused it with
      // `needs camera and this board has not got it` (measured on the board, 8/12).
      caps_.add(kCapCamera);
      // And nothing else: there is no screen, no finger, no key the firmware can read, no card (docs/50).
    }
    return caps_;
  }

  // **The mapped PSRAM is the ceiling of an app** (docs/75): 8 MB on the chip and 4 MB behind the window of the ESP32.
  uint32_t heap_limit_kb() const override {
    return (heap_caps_get_total_size(MALLOC_CAP_SPIRAM) > 0) ? 4096 : 0;
  }

  ExtraMemory extra_memory() const override {
    ExtraMemory out;
    out.chip_bytes = esp32_chip_psram_bytes();
    out.total_bytes = static_cast<uint32_t>(heap_caps_get_total_size(MALLOC_CAP_SPIRAM));
    out.free_bytes = static_cast<uint32_t>(heap_caps_get_free_size(MALLOC_CAP_SPIRAM));
    if (out.chip_bytes == 0) out.chip_bytes = out.total_bytes;
    const ExtraMemory bank = esp32_extra_memory();
    out.himem_bytes = bank.himem_bytes;
    out.himem_free_bytes = bank.himem_free_bytes;
    out.himem_window_bytes = bank.himem_window_bytes;
    return out;
  }

  bool extra_memory_round_trip(uint32_t bytes) override { return esp32_extra_memory_round_trip(bytes); }

  IBankedMemory* open_banked_memory(uint32_t bytes) override { return esp32_open_banked_memory(bytes); }
  void close_banked_memory(IBankedMemory* block) override { esp32_close_banked_memory(block); }

  // **The real clock chip** (docs/60): the BM8563 behind, which is what makes the hour survive the cable.
  IClock* clock() override { return timer_clock(); }

  // One filesystem: the flash. There is no card slot on this board and no FRAM behind it (docs/50, docs/70).
  IStorage* storage(const char* mount) override {
    if (mount == nullptr || mount[0] != '/') return nullptr;
    if (strcmp(mount, "/rtc") == 0) return esp32_rtc_memory();
    if (strcmp(mount, "/sd") == 0) return nullptr;
    return esp32_storage(mount, kDataPartition);
  }

  IKeyValue* nvs() override { return esp32_nvs(); }
  INet* net() override { return esp32_net(); }

  // **The three doors of 1.1.0** (docs/47): the server and the announcement are the chip's and the camera is this board's, with the wiring
  // of the manufacturer. The sixteen pins are from the PinMap of M5 (`docs.m5stack.com/en/unit/TimerCamera-F`) and were already written in the comment
  // of this file since 1.0.20: this is the line that uses them (docs/50).
  ICamera* camera() override {
    const CameraWiring wiring = {
        /*pin_pwdn=*/-1, /*pin_reset=*/15, /*pin_xclk=*/27, /*pin_sccb_sda=*/25, /*pin_sccb_scl=*/23,
        /*pin_d7=*/19, /*pin_d6=*/36, /*pin_d5=*/18, /*pin_d4=*/39, /*pin_d3=*/5, /*pin_d2=*/34, /*pin_d1=*/35,
        /*pin_d0=*/32, /*pin_vsync=*/22, /*pin_href=*/26, /*pin_pclk=*/21,
        // **The clock of the sensor at 10 MHz, which is what the manufacturer puts in its own firmware of this board**
        // (`TimerCam-idf`, branch `FishEye`, `timer_cam_config.h`: `#define CAM_XCLK_FREQ 10000000`), and not the 20 that had been
        // put there from memory. A sensor of this family **without its clock does not answer the SCCB**, and what fails
        // when that happens is not the photo but the **detection of the sensor** (docs/47, docs/95).
        /*pin_flash=*/2, /*xclk_hz=*/10000000};
    return esp32_camera_with(wiring);
  }
  IWebServer* web() override { return esp32_web(); }
  IMdns* mdns() override { return esp32_mdns(); }
  IBluetooth* bluetooth() override { return esp32_bluetooth(); }
  IPower* power() override { return &power_; }
  // No screen: this board has a serial port and a light, and that is its way in and out (docs/50).
  ISurface* display() override { return nullptr; }
  ILed* led() override { return &led_; }
  // No key the firmware can read: PWR is the supply and RST is the chip (docs/50).
  IInput* input() override { return nullptr; }
  IImu* imu() override { return nullptr; }

 private:
  static constexpr const char* kDataPartition = "littlefs";
  mutable Caps caps_;
  mutable bool built_ = false;
  TimerCamPower power_;
  GpioLed led_{kLedPin};
};

TimerCamPlatform g_platform;

}  // namespace

IPlatform& platform() { return g_platform; }

}  // namespace hal
