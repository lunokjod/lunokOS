// Board: the M5Stack TimerCamera-F (ESP32-D0WDQ6-V3, 4 MB of flash, 8 MB of PSRAM of which the chip maps 4, a
// fisheye OV3660, a BM8563 with a coin cell, a 270 mAh cell behind a divider and a latch on its own supply). See
// docs/50-hal-i-plaques.md for the sheet and for what is deliberately absent.
//
// What belongs to the chip is not written here: the filesystem, the key-value store, the sleep, the radio and the
// console are the ESP32's, all of it in lib/hal_esp32 (docs/50). What is left is what only this board can say: the
// pin of its light, the latch that keeps it alive, the divider of its cell and the clock chip it was born with.
//
// **Todo el que hi ha aquí és del full del fabricant** (docs.m5stack.com/en/unit/TimerCamera-F, secció PinMap, i
// l'esquemàtic `Sch_M5TimerCAM` de M5, i la seva pròpia llibreria `m5stack/TimerCam-arduino`: `Power_Class.h` diu
// `POWER_HOLD_PIN 33`, `POWER_LED_PIN 2` i `BAT_ADC_PIN 38`, i `Power_Class.cpp` dona la tensió com
// `esp_adc_cal_raw_to_voltage(raw) / 0.661`). Res d'això no és una mesura d'aquesta taula: la placa no hi és, i el
// que no s'ha mesurat no s'inventa (docs/50, docs/95).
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

// **El pany de l'alimentació** (GPIO33): the cell of this board reaches the chip through a latch that this firmware
// has to hold up, and letting it go is the board switching itself off. The maker's library drives it high in its own
// `begin()`; a board that boots and does not drive it is a board that dies the moment the cable is pulled (docs/50).
const uint8_t kPowerHoldPin = 33;

// **El llum d'estat** (GPIO2): una LED plana i no un xip adreçable, o sigui que el HAL encén el pin i no hi ha color
// (docs/50).
const uint8_t kLedPin = 2;

// **La cel·la, darrere el divisor de la placa** (GPIO38): the maker reads it on ADC1 channel 2 with an eleven decibel
// attenuation and divides what the ADC says by **0.661**, o sigui que el divisor és 1000/661 i no el doble d'una placa
// qualsevol. Amb dos el número seria un terç més alt que la cel·la i la pàgina de la bateria mentiria (docs/50, docs/95).
const BatteryPins kBatteryPins = {38, 1000, 661};

// **El rellotge de debò d'aquesta placa**: a BM8563 on its own I2C —SCL GPIO14 and SDA GPIO12 on the maker's PinMap,
// i no els del port HY2.0, que són G13 i G4— amb la pila de botó al darrere, que és el que fa que l'hora sobrevisqui
// al cable (docs/50, docs/60).
const uint8_t kBm8563SdaPin = 12;
const uint8_t kBm8563SclPin = 14;
const uint8_t kBm8563Address = 0x51;

// **El camí de la càmera, escrit i no conduït** (docs/50): the OV3660 of this board is on the pins the maker prints —
// SIOC G23, SIOD G25, XCLK G27, VSYNC G22, HREF G26, PCLK G21, D0 G32, D1 G35, D2 G34, D3 G5, D4 G39, D5 G18,
// D6 G36, D7 G19, RESET G15 and no PWDN—. Aquest sistema no té cap porta de càmera: ni `ICamera` a `hal/hal.h`, ni
// taula `camera` a Lua, ni cap app que dispari. El que hi ha aquí és la llista perquè el dia que la porta existeixi no
// comenci endevinant, i el que no hi és es diu en lloc d'anunciar-se (docs/50, docs/90).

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

// **El pany, posat una vegada i mai més baixat sense voler** (docs/50): la cel·la arriba al xip per aquí, o sigui que
// el primer que fa aquesta banda és aguantar-lo, abans que cap pàgina ni cap aplicació existeixin.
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

// **Baixar el pany és apagar la placa** (docs/50): the chip keeps running on the cable, so the deep sleep after it is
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

// **L'energia d'aquesta placa, que té una cosa que cap altra no té: el corrent a la mà** (docs/50, docs/60).
class TimerCamPower : public Esp32Power {
 public:
  // No key: the PWR button of this board is the supply and the RST button is the chip's reset, o sigui que el
  // temporitzador és l'única porta del xip (docs/50).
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

  // **Aquesta placa pot tallar-se el corrent** (docs/50): the latch of GPIO33 is the supply, and the maker's own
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
      // **Una hora que el xip no sap armar no és cap hora**: the board keeps its supply and the chip's timer brings it
      // back, i el registre ho diu en lloc de deixar una placa morta fins que algú premi PWR (docs/50, docs/60).
      fprintf(stdout, "power: the clock chip did not take the hour; the supply stays on\r\n");
      return Esp32Power::sleep(mode, at_epoch_ms, keep_the_panel);
    }
    fprintf(stdout, "power: the supply goes, and the BM8563 is what turns the board back on\r\n");
    let_the_supply_go();
    return true;  // the compiler's; the supply went and this never comes back
  }

  // **Apagar-se del tot** (docs/50): no alarm, no timer, only a person pressing PWR. The chip is disarmed first,
  // perquè una alarma armada per una dormida anterior no torni a encendre una placa que algú ha apagat.
  bool power_off() override {
    if (Bm8563* chip = the_chip()) chip->disarm();
    fprintf(stdout, "power: the supply goes and only the PWR key brings it back\r\n");
    let_the_supply_go();
    return false;  // never reached
  }
};

class TimerCamPlatform : public IPlatform {
 public:
  // **El pany abans que res** (docs/50): the constructor runs before `app_main`, o sigui que la cel·la aguanta el xip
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
      // **La cel·la, només quan el divisor dona un número que pot ser una pila**: the same rule as the card and the disk
      // (docs/50).
      int probe_mv = 0;
      if (esp32_battery(kBatteryPins, probe_mv)) caps_.add(kCapBattery);
      // **I la càmera, que és el que aquesta placa és** (1.1.0, docs/47): el sensor va soldat a la placa i el driver del
      // projecte (`espressif/esp32-camera`, docs/80) va a totes les bandes, o sigui que la capacitat és una propietat de la
      // caixa i no una pregunta al build —`caps()` és `const` i `camera()` no ho és perquè obre el sensor quan li demanen una
      // foto—. Sense aquesta línia `sys.caps().camera` era fals en la placa que **és** una càmera, i el `run` la refusava amb
      // `needs camera and this board has not got it` (mesurat a la placa, 8/12).
      caps_.add(kCapCamera);
      // I res més: no hi ha vidre, ni dit, ni tecla que el firmware pugui llegir, ni targeta (docs/50).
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

  // **El rellotge del xip de debò** (docs/60): la BM8563 del darrere, que és el que fa que l'hora sobrevisqui al cable.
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

  // **Les tres portes de l'1.1.0** (docs/47): el servidor i l'anunci són del xip i la càmera és d'aquesta placa, amb la cablada
  // del fabricant. Els setze pins són del PinMap de M5 (`docs.m5stack.com/en/unit/TimerCamera-F`) i ja eren escrits al comentari
  // d'aquest fitxer des de la 1.0.20: aquesta és la línia que els fa servir (docs/50).
  ICamera* camera() override {
    const CameraWiring wiring = {
        /*pin_pwdn=*/-1, /*pin_reset=*/15, /*pin_xclk=*/27, /*pin_sccb_sda=*/25, /*pin_sccb_scl=*/23,
        /*pin_d7=*/19, /*pin_d6=*/36, /*pin_d5=*/18, /*pin_d4=*/39, /*pin_d3=*/5, /*pin_d2=*/34, /*pin_d1=*/35,
        /*pin_d0=*/32, /*pin_vsync=*/22, /*pin_href=*/26, /*pin_pclk=*/21,
        // **El rellotge del sensor a 10 MHz, que és el que el fabricant posa a la seva pròpia firmware d'aquesta placa**
        // (`TimerCam-idf`, branca `FishEye`, `timer_cam_config.h`: `#define CAM_XCLK_FREQ 10000000`), i no els 20 que s'hi
        // havien posat de memòria. Un sensor d'aquesta família **sense el seu rellotge no contesta la SCCB**, i el que falla
        // quan això passa no és la foto sinó la **detecció del sensor** (docs/47, docs/95).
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
