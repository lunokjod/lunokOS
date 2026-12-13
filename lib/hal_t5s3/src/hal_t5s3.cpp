// Board: the LilyGO T5 E-Paper S3 Pro (`H752-01`; the repository calls it T5S3-4.7-e-paper-PRO).
// The identity header says which board is being built (docs/50). See docs/50-hal-and-boards.md for
// the sheet and for what is deliberately absent.
//
// What belongs to the chip is not written here: the filesystem, the key-value store, the sleep, the
// radio, the key reader and the card are the ESP32's, and on this chip that is the ESP32-**S3**'s —
// `lib/hal_esp32` is written against the family and this is the first board of the project that is
// not the D0WDQ6— (docs/50). What is left here is what only this board can say: which identity it
// is, the pins of its bus, its gauge, and the panel that is still to come.
//
// **The glass is not there yet** (docs/50, docs/90): this board's ED047TC1 has no controller —the
// chip has to drive it in parallel, with the panel's waveform tables— and that is the piece that is
// missing. Until it is there, this board is a console: the prompt, the alarms, the card, the time
// and the touch panel, and no page.
// **The Arduino core's header, only when the core is there** (0.190.90): this file uses nothing from it —the console is the
// PAL's and the panel is epdiy's— and the ESP-IDF environment does not have it (docs/50).
#include <driver/gpio.h>
#include <esp_heap_caps.h>
#include <driver/rtc_io.h>
#include <esp_sleep.h>
#include <esp_timer.h>
// **The size of the PSRAM, told by whoever knows it** (0.190.90): the Arduino core carries it in `esp32/spiram.h` and the IDF in `esp_psram.h`; the
// number is the same and what changes is the name of the call (docs/50).
#include <esp_psram.h>

#include <cstdio>
#include <cstring>

#include <driver/spi_master.h>
#include <memory>

#include "board/identity.h"
#include "esp32/backlight.h"
#include "esp32/web.h"
#include "esp32/bm8563.h"
#include "esp32/caps.h"
#include "esp32/clock.h"
#include "esp32/gpio_keys.h"
#include "esp32/gt911.h"
#include "esp32/i2c.h"
#include "esp32/bluetooth.h"
#include "esp32/net.h"
#include "esp32/nvs.h"
#include "esp32/power.h"
#include "esp32/reset.h"
#include "esp32/rtc_clock.h"
#include "esp32/rtc_memory.h"
#include "esp32/sd_card.h"
#include "esp32/storage.h"
#include "hal/hal.h"
#include "hal/log.h"
#include "t5s3/epd47.h"
#include "t5s3/expander.h"
#include "t5s3/gauge.h"
#include "t5s3/gps_m10q.h"
#include "t5s3/lora_sx1262.h"

namespace hal {
namespace {

// **The two wires of the I2C of this board** (docs/pinmap.md of the board's repository): everything that
// is not the panel or the card is here —the PCF8563 clock, the GT911 touch, the BQ27220 gauge,
// the BQ25896 charger and the PCA9535 expander that is not touched yet— (docs/50).
const int kI2cSdaPin = 39;
const int kI2cSclPin = 40;

// The touch controller: the same GT911 as the Paper, its warning line on GPIO3 and its reset on
// GPIO9 (docs/50).
const int kTouchIntPin = 3;

// **The key a person can press**: the BOOT key of the module, on GPIO0, which is one of the
// pins the chip can watch while it sleeps (an RTC pin). The board's own function button `S3` is not a
// GPIO —it hangs from the PCA9535— and it will arrive with the expander (docs/50).
const int kBootKeyPin = 0;

// **The port expander, which is half of the panel** (0.190.33): the sixteen pins of a PCA9535 carry the panel's output
// enable and mode, the four gates of its supply and the button of the board, so without this chip the screen does not
// exist. Its inputs are the supply's `POWER_GOOD` and interrupt and the button (docs/50).
const uint8_t kExpanderAddress = 0x20;
// **The interrupt of the expander** (0.190.99): the PCA9535 answers on GPIO38 and it goes low when any of its inputs moves —the board's
// button `S3`, the supply's `POWER_GOOD` and the supply's `TPS_INT`—. It is the way of not asking it anything over I²C when nothing has
// happened, and, since it is not an RTC GPIO, it serves to wake from light sleep and not from deep sleep (docs/50).
const int kExpanderIntPin = 38;
// **The backlight**: GPIO11 goes to the `EN` of the PT4103B23F booster, and the PWM is how it is regulated (docs/50).
const int kBacklightPin = 11;
// **The two resets the board has and that the sleep has to hold** (0.190.272, the manufacturer's pins: `BOARD_TOUCH_RST` 9 and
// `BOARD_LORA_RST` 1): in a deep sleep the digital domain goes off and the pads stay floating, and the manufacturer leaves them low
// and held in its `ui_sleep()`. The touch is the same one the driver does not govern (it only touches its interrupt) and the LoRa
// stays out of the bus at the start (`kSdQuietPins`), so what was missing was holding them (docs/50).
const int kTouchResetPin = 9;
const int kLoraResetPin = 1;
// **What is input and what is output, in the configuration register of the chip itself** (0.190.34, and it is the second trap
// of this board): on a PCA9535 a `1` in this register means **input**, so `0xC400` are the three
// inputs of the board —IO1_2 the `S3` button, IO1_6 the `PWR_GOOD` of the supply and IO1_7 the interrupt of the supply— and all the
// rest outputs. **This mask is written as it is**: the first version of this file negated it at the call site
// («the mask is the config register» in one place and «the mask is the inputs» in the other), so the chip ended
// up with the five pins of the supply as inputs and with `PWR_GOOD` as an output —the panel never woke
// and the supply did not answer at 0x68— and that is what the log of the first light showed (docs/50, docs/95).
const uint16_t kExpanderInputs = 0xC400;

// **The second door**: the PCF8563's interrupt line, on GPIO2. A PCF8563 pulls it low when its alarm
// or its countdown fires and lets it go when the flags are cleared, so it is a door of the deep
// sleep exactly like the key —a line that is an input and goes down— and the chip of this board can watch
// both at once with `ext1` in its «any low» mode (docs/50, docs/60).
const int kClockIntPin = 2;

// **THE THREE DOORS OF THE DEEP SLEEP, AND THE ONE THAT CANNOT BE** (0.191.5, the owner: *«find out how to do deepsleep with IO48, rtc alarm and touch
// on the touch panel as wake sources»*).
//
// An ESP32-S3 can only wake from a deep sleep through a line of the RTC domain, and that domain is **twenty-two pins**:
// GPIO0 to GPIO21 (`SOC_RTCIO_PIN_COUNT` is 22 in `soc_caps.h`, and `esp_sleep_is_valid_wakeup_gpio()` is literally
// `RTC_GPIO_IS_VALID_GPIO()`). A line outside that range —**GPIO48 included**— is not a door: the IDF call itself refuses it with
// `ESP_ERR_INVALID_ARG` and says `gpio 48 is an invalid deep sleep wakeup IO`. And on this board **GPIO48 is `EP_CKV`**, the vertical clock of the
// panel (`docs/pin_define.md` of the manufacturer: `#define EP_CKV (48)`), so an output that this house moves to paint and that has nothing to
// say about when it has to wake. What is a door of this board is exactly three lines, and all three are there:
//
//   - **`kBootKeyPin` = GPIO0**, the BOOT of the module. It is what the manufacturer arms in its `ui_sleep()`
//     (`esp_sleep_enable_ext0_wakeup(BOARD_BOOT_BTN, 0)`), and it has the defect of a *strapping* key: pressed at the moment of the reset, the chip
//     starts in download mode (docs/50, docs/60);
//   - **`kClockIntPin` = GPIO2**, the interrupt of the PCF8563: it goes down when its alarm fires and comes up again when the flags are cleared. It is
//     the real alarm, the one that counts on the quartz and not on the clock of the chip (docs/60);
//   - **`kTouchIntPin` = GPIO3**, the interrupt of the GT911: the controller takes it down when a scan has a finger on it. **It is only a
//     door if somebody has turned on «Wake on touch»**, because hearing a finger means leaving the controller scanning the whole sleep (docs/30, docs/50).
//
// **The ones that are not there, and why**: the `S3` button of the board hangs from the expander and its line is `PCA_INT` on **GPIO38** (outside the domain of
// the RTC); the backlight is GPIO11 and it is not an input; and the LoRa and the GPS have no warning line to the RTC. The manufacturer tried the
// `S3` and left it commented in its code —`// esp_sleep_enable_ext1_wakeup((1UL << KEY_BTN), ESP_EXT1_WAKEUP_ANY_LOW);`—: it is not that it did not
// want it, it is that that `KEY_BTN` was not any pin of this board (it is not defined anywhere in its repository).
//
// **And the way of waking for any other line is another thing**: light sleep does accept any GPIO
// (`gpio_wakeup_enable()` and `esp_sleep_enable_gpio_wakeup()`), and that is why the `S3` button and the console are there as doors of the nap. A
// board that wants GPIO48 to wake it from a deep sleep has to wire it to an RTC pin, and there is no way of doing it in software.

// **The clock of the clock chip**: the PCF8563 has a coin cell behind it and keeps the hour
// across the cable, and its registers are the ones the BM8563 driver already speaks (both are
// PCF8563 clones). Its own interrupt line is GPIO2, which is a wake pin of the chip and the door
// this board will have when the sleep is taught to arm it (docs/50, docs/60).
const uint8_t kClockAddress = 0x51;

// **The two chips that share SPI2 with the card** (0.190.83, and its example says so: *«LORA、SD use the same spi, in
// order to avoid mutual influence; before powering on, all CS signals should be pulled high and in an unselected state»*): el
// CS of the LoRa and its reset, and both have to stay out of the bus before the first transfer of the card. Without
// that the radio module, with the CS floating, answered on MISO and the mount failed with `sdmmc_io_reset: unexpected return:
// 0x104` — one start yes and one no (docs/50, docs/70).
const int kSdQuietPins[] = {46, 1};        // LORA_CS, LORA_RST
const uint8_t kSdQuietLevels[] = {1, 0};   // the CS high and the reset low: the radio is not there
// The card slot, on its own SPI bus —the panel is parallel and does not use it— (docs/50, docs/70).
const SdPins kSdPins = {12, 14, 13, 21, SPI2_HOST, 10000, kSdQuietPins, kSdQuietLevels,
                        sizeof(kSdQuietPins) / sizeof(kSdQuietPins[0])};

// The label of the data partition in partitions_16mb.csv: the filesystem is found by it, never by
// the core's default (docs/70).
const char kDataPartition[] = "littlefs";

// **Where the real button is, and not where a datasheet puts it** (0.190.104, the owner: *«the real physical button the board has is
// physically on the right face, at 1/3 of the height counting from the bottom»*). The descriptor is the same one the Paper uses for its dial
// —a **face** of the box, a **place** inside that face, how it is made and of which group—, and it serves two things that are not the
// painting: an app gives a function to a position (`button.list()`, `face` and `spot`), and the emulator puts the column of keys beside
// what the face says —a row under the page if the face is the top one, a column on the right if it is the right one— (docs/30, docs/50, docs/85).
//
// **And the real button is no pin of the chip** (0.190.104, the owner: *«the S3 of the expander is the real button; BOOT only serves for
// download mode»*). What a person presses on this board hangs from the **PCA9535**, and the descriptor —the same vocabulary as the
// dial of the Paper: a **face** of the box, a **place** inside that face, how it is made and of which group— puts it where it really is:
// *«the real physical button the board has is physically on the right face, at 1/3 of the height counting from the bottom»*. It serves two
// things that are not the painting: an app gives a function to a position (`button.list()`) and the emulator puts the column of keys beside
// what the face says —on the right, and not a row under the page— (docs/30, docs/50, docs/85).
//
// **`kRight` and `kDown` and not `kTop` and `kCentre`**, which is what there was: the button is not on the top face —the side the cable
// plugs into— but on the right, and it is not in the middle of the box but **a third of the height from the bottom**, which is the bottom place of the three that
// the vocabulary has on a vertical face (the dial of the Paper is, exactly, up, centre and down on the right).
const KeySpot* const kNoKeysThere = nullptr;

// **The screen, for whoever has to put it to sleep** (0.190.105): the way down needs the touch controller —to put it to sleep when nobody is going to
// listen for a finger, and to clean its line when somebody is— and the driver is the singleton the platform's own `touch()` returns.
// It is declared before the power class because its `arm_the_doors` asks for it (docs/50).
ITouch* t5s3_touch() {
  return esp32_gt911(esp32_i2c(kI2cSdaPin, kI2cSclPin), kTouchIntPin, kTouchResetPin);
}

// **A door that is already open wakes the chip at once** (0.190.121, the owner: *«When activating sleep with the touch connected (settings->battery), the
// device wakes up straight away»*). The deep sleep of this board is armed with `ext1` and **`ANY_LOW`**, so the question is not «is there a finger»
// but «is any of these lines low right now»: the finger that has just pressed the switch on the settings page, or the frame that the controller
// has not delivered yet, make the chip come back before having fallen asleep —once and again—. What takes the line away is **reading the frame and
// give it back its state** (`flush`), and what says whether it is already high is the pin; that is why this is not a call but a loop: it is released, looked at, and if the finger
// if it is still there a little longer is waited for, with a cap that is what a person takes to lift it. If it does not come up, the touch **is not a door
// of this sleep**: it is better to come back by the clock and by the key than not to sleep at all (docs/50, docs/60).
// **A second is what a finger is given to get up**, and it is the same number as the Paper (0.190.16, `kTouchReleaseMostMs`): two bands, a single
// criterion for the same question (docs/50).
const uint32_t kTouchReleaseMostMs = 1000;

// **What the board remembers of a sleep** (0.190.149): the RTC RAM is the only memory that survives a deep sleep —the domain is left on
// for the doors—, and this is the one place where the answer to «why did it come back at once?» can wait for the person who plugs the
// console back in. One bit per door, armed or found open; it is emptied when it has been said (docs/50, docs/60).
RTC_DATA_ATTR static uint8_t g_doors_armed = 0;
RTC_DATA_ATTR static uint8_t g_doors_open = 0;
// **Everything a single test has to say** (0.190.151, the owner: *«put everything I need in this test, I do not want to do more»*): the raw
// level of the three lines at the moment of arming —a line that is low is a door already open and the wake is immediate—, how long the board
// had been up, and how many sleeps it has done in a row. With that and the cause of the reset, a single sleep says whether the chip has not fallen asleep, whether
// it has fallen asleep and has come back for a line, or whether the supply has let it go (docs/50, docs/60, docs/95).
RTC_DATA_ATTR static uint8_t g_lines_low = 0;   // bit 0 clock, 1 key, 2 glass: 1 = the line was low
RTC_DATA_ATTR static uint32_t g_up_at_arming = 0;
RTC_DATA_ATTR static uint32_t g_sleeps_in_a_row = 0;

const uint8_t kDoorClock = 1;
const uint8_t kDoorKey = 2;
const uint8_t kDoorGlass = 4;

// **Whether the way down being prepared is the deep one** (0.191.11): `arm_the_doors` is of both sleeps and the touch has to be put to sleep only when
// the chip really stops. This latch is what makes `TOUCH_RST` be held **only** when the doors are already armed and the board goes down —
// and not before, which is what happened until now: the reset was held at the beginning of `sleep` and afterwards the controller was spoken to over
// I2C (`[W][I2C] write to 5d failed (ESP_FAIL)`), and a refused way down would have left the screen without touch until the next restart (docs/50).
bool g_going_deep = false;

// **A buffer per call and not a static one** (0.190.149): the line says the doors it armed **and** the ones it found open, and a static
// shared by the two calls would print the second one twice —a line that lies about the very thing it exists to explain (docs/50).
void doors_words(uint8_t bits, char* said, size_t cap) {
  if (said == nullptr || cap == 0) return;
  if (bits == 0) {
    snprintf(said, cap, "nothing");
    return;
  }
  said[0] = '\0';
  size_t used = 0;
  const struct {
    uint8_t bit;
    const char* word;
  } kWords[] = {{kDoorClock, "clock"}, {kDoorKey, "key"}, {kDoorGlass, "glass"}};
  for (const auto& one : kWords) {
    if ((bits & one.bit) == 0) continue;
    const size_t len = strlen(one.word);
    if (used + len + 2 >= cap) break;
    if (used > 0) said[used++] = '+';
    memcpy(said + used, one.word, len);
    used += len;
    said[used] = '\0';
  }
}

// **Which door has opened**, in the words of above (0.191.5): `esp_sleep_get_ext1_wakeup_status()` is the only way to know it, because
// `esp_sleep_get_wakeup_cause()` says «ext1» and that is it —the three lines of this board are the same wake source— and a line that says
// «the key of the dial» when what has woken the board is a finger is a line that misleads exactly what is asked of it (docs/50, docs/60).
uint8_t the_doors_that_opened() {
  if (esp_sleep_get_wakeup_cause() != ESP_SLEEP_WAKEUP_EXT1) return 0;
  const uint64_t opened = esp_sleep_get_ext1_wakeup_status();
  uint8_t doors = 0;
  if (opened & (1ULL << kClockIntPin)) doors |= kDoorClock;
  if (opened & (1ULL << kBootKeyPin)) doors |= kDoorKey;
  if (opened & (1ULL << kTouchIntPin)) doors |= kDoorGlass;
  return doors;
}

// **The expander of the board, a single one and for everybody** (0.191.5): the panel asks it to open its doors, the `S3` button to
// read it and the sleep to leave the rail of the LoRa and of the GPS off. The three have to speak of the **same** object, because what is saved in
// `outputs_` is the state of the chip and a second object would write it back to zero when it was configured (docs/50).
Pca9535* the_expander() {
  static Pca9535 chip(esp32_i2c(kI2cSdaPin, kI2cSclPin), kExpanderAddress);
  if (!chip.configured()) {
    if (chip.configure(kExpanderInputs)) {
      // **The rail of the radio and the GPS starts off** (docs/50): the board says it is not always enabled, and a
      // module that nobody uses does not have to draw current.
      chip.write(Expander::kLoraEnable, false);
    } else {
      logf(pal::kLogWarn, "BOARD", "the expander is not usable: %s", chip.last_error());
    }
  }
  return &chip;
}

bool the_line_is_free(ITouch* glass, int pin) {
  const int64_t deadline = pal::system().millis() + static_cast<int64_t>(kTouchReleaseMostMs);
  for (;;) {
    glass->flush();
    if (gpio_get_level(static_cast<gpio_num_t>(pin)) != 0) return true;
    if (pal::system().millis() >= deadline) {
      logf(pal::kLogWarn, "POWER",
           "the line of the glass (%d) is still low: this deep sleep wakes on the clock and the button only", pin);
      return false;
    }
    pal::delay_us(10000);
  }
}

// The sleep of the chip, with the BOOT key as the way back, and the gauge of this board in place of
// the divider the Paper reads (docs/50).
class T5Power : public Esp32Power {
 public:
  // **Four doors of the light sleep** (0.190.99): the BOOT of the chip —which is not a key of the system but is a real button—, the
  // clock's interrupt, and the line of the expander —the button `S3` and the supply's `POWER_GOOD`—, which is not an RTC pin and o sigui
  // that cannot wake from a deep sleep (docs/50, docs/60).
  T5Power(int wake_pin, int second_wake_pin, int glass_pin, int more_pin)
      : Esp32Power(wake_pin, second_wake_pin, glass_pin, more_pin) {}

  // **A deep sleep here does not cut the board's own supply**: there is no latch to let go, the
  // cell feeds the chip and the panel's rails are the TPS65185's business. So `deep_powers_off` is
  // false, and the policy does not treat this board as one that is powered off between two alarms
  // (docs/50, docs/60).
  bool deep_powers_off() const override { return false; }
  // **And even though it is not a shutdown, this board can let go when there is nothing to do** (0.190.293, the owner: *«the T5S3 board does not
  // yet fall asleep when it should with the timeout»*). The idle policy asks `can_sleep_on_idle` and the series answer is
  // `deep_powers_off` —the one above, which here is **false** on purpose—: so 0.190.272 changed the question and **never gave the
  // answer to this band**, and the timer of `Sleep after` went on firing nothing. What rules is whether going down saves —yes: the
  // light at zero, the rails of the TPS65185 down, the screen at rest and the chip stopped— and whether there is a door to come back, of which there are three (the
  // BOOT, the chip's clock and the finger, `can_wake_on_touch`). So the answer is yes (docs/50, docs/60).
  bool can_sleep_on_idle() const override { return true; }
  // **And the key that comes back from a deep sleep is the BOOT of the chip** (0.190.108, the owner: *«The physical button does not wake from deepsleep. Check the
  // manufacturer's examples»*). The real button of the board —the `S3` of the expander— **cannot** be a door: its line is `PCA_INT` on
  // GPIO38 and GPIO38 is no GPIO of the RTC; the manufacturer tried it and left it commented in its example (`// esp_sleep_enable_ext1_wakeup((1UL <<
  // KEY_BTN), ...)`), and what it left armed is this: `esp_sleep_enable_ext0_wakeup(BOARD_BOOT_BTN, 0)`, so **GPIO0, level low**.
  // This file does the same, with the clock and the finger on the same `ext1` (docs/50, docs/60).
  bool can_sleep_with_the_keys() const override { return true; }


  // **The doors of the deep sleep, and what each one has** (0.190.102 and 0.190.108, the owner: *«sure? it never wakes»*). Waking from a deep
  // sleep is a **reset**, and the chip looks at its *strapping* again in that reset: GPIO0 is the BOOT, so the same key that
  // asks to come back leaves it **low** just when the chip decides what to start, and a long press can make the board start in **mode
  // of ROM download** —the screen does not change, the console goes quiet and the board looks dead until a flasher talks to it—. It is no
  // error of the IDF nor of the code: it is the pin.
  //
  // **And even so the BOOT is armed**, and that is a decision and not an oversight: it is what the manufacturer arms in its `ui_sleep()`
  // (`esp_sleep_enable_ext0_wakeup(BOARD_BOOT_BTN, 0)`), and without it a board with no alarm and with «Wake on touch» off **would have no
  // door at all** and would refuse to sleep (`arm_the_doors` with the mask at zero). The other two are the lines the board wires to GPIOs
  // of the RTC and that stay **low while they mean something**: the alarm of the clock (GPIO2) and the controller of the touch while a
  // finger is over the screen (GPIO3, which at rest is high and goes low with the contact). So this board comes back with a touch on the screen, with
  // the alarm, or with BOOT —and BOOT is the last one, and asks for a short touch (docs/50, docs/60).
  size_t describe_the_last_sleep(char* out, size_t cap) override {
    if (out == nullptr || cap == 0) return 0;
    if (g_doors_armed == 0 && g_doors_open == 0 && g_up_at_arming == 0) return 0;  // a boot that did not come from a sleep
    char armed[32] = {0};
    char open[32] = {0};
    char came_back[64] = {0};
    doors_words(g_doors_armed, armed, sizeof(armed));
    doors_words(g_doors_open, open, sizeof(open));
    // **And why it has come back** (0.191.5): the run that reads this is the one that came back, so the chip still carries in the register
    // which line of the `ext1` has gone down. With a timer the timer is said, and with nothing (a board that has not slept) nothing is said.
    const uint8_t opened = the_doors_that_opened();
    if (opened != 0) {
      char doors[16] = {0};
      doors_words(opened, doors, sizeof(doors));
      snprintf(came_back, sizeof(came_back), ", and it came back by the %s", doors);
    } else if (esp_sleep_get_wakeup_cause() == ESP_SLEEP_WAKEUP_TIMER) {
      snprintf(came_back, sizeof(came_back), ", and it came back by the timer of the chip");
    }
    snprintf(out, cap, "last sleep #%u after %u ms up: armed %s, open %s, low lines c%d k%d g%d%s",
             static_cast<unsigned>(g_sleeps_in_a_row), static_cast<unsigned>(g_up_at_arming), armed, open,
             (g_lines_low & kDoorClock) ? 1 : 0, (g_lines_low & kDoorKey) ? 1 : 0, (g_lines_low & kDoorGlass) ? 1 : 0,
             came_back);
    return strlen(out);
  }

  bool arm_the_doors() override {
    // **And the lines have to have their high while the chip sleeps** (0.190.102): the PCF8563's INT is **open drain** and the GT911's is
    // driven, and in a deep sleep the pads of the digital domain are no longer there — what counts is the resistance of the RTC, which comes switched off from
    // the factory—. Without this a line that floats can be read as a zero and the board wakes on its own; and that is why the domain of the RTC
    // stays on, which is the price of having doors (docs/50, docs/60).
    rtc_gpio_pullup_en(static_cast<gpio_num_t>(kClockIntPin));
    rtc_gpio_pulldown_dis(static_cast<gpio_num_t>(kClockIntPin));
    // **The finger is a door only if a person has asked for it** (0.190.105, the owner: *«Check the function of Settings->Battery->Wake on
    // touch»*): listening for a finger means keeping the touch controller scanning and powered for the whole sleep, which is exactly the
    // current a deep sleep exists to stop —the switch of the Battery tab is that decision and it says so in its own words—. With the
    // switch off **the controller falls asleep** (`writeCommand(0x05)`, the same as the manufacturer's driver) and the board only comes back
    // by the clock; with the switch on it stays in its mode of least consumption (ten scans a second, the line at level low) and
    // its line is the door (docs/30, docs/50, docs/60).
    // **The three doors of this board, and the manufacturer's** (0.190.108): the clock's alarm, the chip's BOOT key —`ext0` at level low in the
    // maker's own `ui_sleep()`, which is the only key of this board that reaches a pin of the RTC—, and the screen when «Wake on touch» says so.
    // The BOOT has the pull-up resistance of the board (it is a *strapping*), and the one of the RTC is put there too because in the sleep the digital domain is not
    // there (docs/50, docs/60).
    rtc_gpio_pullup_en(static_cast<gpio_num_t>(kBootKeyPin));
    rtc_gpio_pulldown_dis(static_cast<gpio_num_t>(kBootKeyPin));
    // **And a door that is already open is not armed** (0.190.148, the owner: *«Sleep keeps waking up immediately... but only the first
    // time... the second one sleeps well»*). `ANY_LOW` with a line that is already low is not a door: it is an immediate waking, and the board
    // restarted at once the first time it fell asleep with one of them down —the flag of an alarm that the clock had not yet
    // let go, or a key pressed— and the second one went well because the restart had cleared the flag. That is what
    // becaina des de la 0.190.69 (docs/50, docs/60).
    uint64_t mask = 0;
    g_doors_armed = 0;
    g_doors_open = 0;
    if (gpio_get_level(static_cast<gpio_num_t>(kClockIntPin)) != 0) {
      mask |= 1ULL << kClockIntPin;
      g_doors_armed |= kDoorClock;
    } else {
      g_doors_open |= kDoorClock;
    }
    if (gpio_get_level(static_cast<gpio_num_t>(kBootKeyPin)) != 0) {
      mask |= 1ULL << kBootKeyPin;
      g_doors_armed |= kDoorKey;
    } else {
      g_doors_open |= kDoorKey;
    }
    ITouch* glass = t5s3_touch();
    if (wake_on_touch() && glass != nullptr) {
      // **And a controller that had fallen asleep has to be woken before being a door** (0.191.5): `sleep_now()` leaves the line as an
      // **output at zero** (it is what the manufacturer's driver does so that the chip does not listen), and with the line held at zero what is armed is not
      // a door but an immediate waking —and `the_line_is_free` would refuse it and the finger would never open anything—. The pair is the one of the driver:
      // `wake_up()` gives a pulse and puts the line back as an input with its edge (docs/50, docs/60).
      glass->wake_up();
      // **The floor is the deep sleep's and not the nap's** (0.192.28, the owner: *«Do the drop-down panels of the system stop working on
      // coming back from sleep?»* and *«I am sure you take the rate down and you do not take it back up on waking»*): `quiet_now` takes the chip down to ten
      // scans a second, and what a nap pays is the first gesture on coming back —a short rub on the bar, which at ten hertz falls
      // between two scans and does not exist, while a long one along the side does fit—. A deep sleep is a whole night with the
      // chip on guard and the floor is worth it there; a light one comes back at once and the panel has to feel as it did before going down (docs/50,
      // docs/60). What has not been lost is the real floor: the chip that falls asleep completely (`sleep_now`, further down) and the one of the night.
      if (g_going_deep) glass->quiet_now();
      if (the_line_is_free(glass, kTouchIntPin)) {
        rtc_gpio_pullup_en(static_cast<gpio_num_t>(kTouchIntPin));
        rtc_gpio_pulldown_dis(static_cast<gpio_num_t>(kTouchIntPin));
        mask |= 1ULL << kTouchIntPin;
        g_doors_armed |= kDoorGlass;
      } else {
        g_doors_open |= kDoorGlass;
      }
    }
    // **And the other two doors, said when they are already open** (0.190.121): `ANY_LOW` would wake the chip for any of the three lines, so
    // an alarm that the clock has not let go yet —or a BOOT that is already pressed— has the same effect as the finger of before and is seen nowhere.
    // The line only comes out when it is low, which is when it explains something (docs/50, docs/60).
    if (gpio_get_level(static_cast<gpio_num_t>(kClockIntPin)) == 0) {
      logf(pal::kLogWarn, "POWER", "the clock's line (%d) is low before the sleep: it is a door that is already open", kClockIntPin);
    }
    if (gpio_get_level(static_cast<gpio_num_t>(kBootKeyPin)) == 0) {
      logf(pal::kLogWarn, "POWER", "the key's line (%d) is low before the sleep: it is a door that is already open", kBootKeyPin);
    }
    // **And with no door at all it does not sleep** (0.190.148): a deep sleep that nothing can undo is a board that a person has to unplug, and what
    // has to be seen is why the three are open and not a board that restarts on its own in a loop (docs/50, docs/60).
    if (mask == 0) {
      logf(pal::kLogWarn, "POWER",
           "every door of the deep sleep is already open: the board stays awake instead of coming back at once");
      return false;
    }
    // **And the raw state of the three lines, which is what a single test needs** (0.190.151): the level of each line **before** anything is
    // armed, so a wake that comes at once can be told from a sleep that was never taken without asking for a second run.
    g_lines_low = 0;
    if (gpio_get_level(static_cast<gpio_num_t>(kClockIntPin)) == 0) g_lines_low |= kDoorClock;
    if (gpio_get_level(static_cast<gpio_num_t>(kBootKeyPin)) == 0) g_lines_low |= kDoorKey;
    if (gpio_get_level(static_cast<gpio_num_t>(kTouchIntPin)) == 0) g_lines_low |= kDoorGlass;
    g_up_at_arming = static_cast<uint32_t>(pal::system().millis());
    ++g_sleeps_in_a_row;
    // **The deep sleep inherits nothing from the nap** (0.190.152, the owner: *«Are you sure it does not keep hooking onto the UART to wake?»*). The
    // nap arms the UART (`esp_sleep_enable_uart_wakeup`) and this path only added its `ext1`: so a chip that had had a
    // nap before came back for activity on the port —the cable, the monitor, a DTR— instead of sleeping, and the next day the second sleep went well
    // because the nap was already refused and armed nothing. **Everything** is cleared and only what this file wants is armed (docs/50, docs/60).
    esp_sleep_disable_wakeup_source(ESP_SLEEP_WAKEUP_ALL);
    esp_sleep_pd_config(ESP_PD_DOMAIN_RTC_PERIPH, ESP_PD_OPTION_ON);
    const bool armed = esp_sleep_enable_ext1_wakeup(mask, ESP_EXT1_WAKEUP_ANY_LOW) == ESP_OK;
    // **The controller falls asleep only if the board really sleeps** (0.190.105): sleeping the chip and then staying awake —a door that did
    // not take— would leave a board whose glass answers nothing, which is worse than one that draws a milliamp. So the order is the
    // arming first and the controller after it, and if the chip does not take them, it is said (docs/50).
    if (!armed) {
      logf(pal::kLogWarn, "POWER", "the chip did not take the doors of the deep sleep (%d and the glass)", kClockIntPin);
      return false;
    }
    // **And the touch, the last one and in the order of the manufacturer** (0.191.11, found in the owner's log: *«[W][I2C] write to 5d failed
    // (ESP_FAIL)»* just before going down). The controller has to receive its sleep **while the bus still speaks to it**, and the held reset comes
    // afterwards and is the last thing done to it —it is what its `ui_sleep()` does: `gpio_hold_en(TOUCH_RST)` with the pin at zero—. Before, the reset was
    // held at the beginning of `sleep`, so this write went to a chip in forced rest and the `ESP_FAIL` looked like an error.
    // **And only if the board really goes down** (`g_going_deep`) and the screen is not a door: a light sleep leaves the chip awake and the finger has to
    // be able to touch the screen (docs/50, docs/60).
    if (g_going_deep && !wake_on_touch() && glass != nullptr) {
      glass->sleep_now();
      gpio_set_direction(static_cast<gpio_num_t>(kTouchResetPin), GPIO_MODE_OUTPUT);
      gpio_set_level(static_cast<gpio_num_t>(kTouchResetPin), 0);
      gpio_hold_en(static_cast<gpio_num_t>(kTouchResetPin));
      // **And the global latch, once more and at the end**, which is the manufacturer's order in its `ui_sleep()` (`gpio_hold_en` of each pin and
      // then `gpio_deep_sleep_hold_en()`): `T5Power::sleep` had already asked for it before the rest of the holds, and this line is the
      // one that leaves the reset of the touch held when the chip stops. Calling it twice does nothing (docs/50).
      gpio_deep_sleep_hold_en();
    }
    return true;
  }

  // **The switch of the Battery tab has work on this board** (0.190.105): the board can hear a finger while its chip sleeps
  // —the glass's line is on an RTC pin and the controller stays powered at its lowest rate— and that is what `can_wake_on_touch` says.
  // What decides whether it is armed is the switch (`wake_on_touch()`, which the kernel puts there from `cfg.touch_wake`) (docs/30, docs/50).
  bool can_wake_on_touch() const override { return true; }
  // **And the current can be cut** (0.190.33, the trap of this board): the charger's `BATFET_DIS` bit is the
  // only switch between its cell and the board —the maker's `LilyGoT5_Shutdown` example is that one write—, so
  // `poweroff` here is a real shutdown and not a sleep. **With the cable in it does nothing**, because the board cannot
  // disconnect from a supply that is not its own (docs/50).
  //
  // **With the cable in it cannot, and the manufacturer says so**: `PPM.shutdown()` is the same bit and its factory example
  // starts by asking `battery_25896_is_vbus_in()` and, if there is a cable, **it switches nothing off and writes it on the screen** —*«The shutdown
  // function can only be used when the battery is connected alone, and cannot be shut down when connected to USB»*—. Sense
  // this question, `poweroff` with the cable wrote the bit, nothing happened and the kernel called `kernel::shutdown()`: the board
  // stayed alive, mute and with the last image, and only came out of it with QON or taking the cable out (0.190.272, the owner: *«this
  // version does not seem to do it well»*) (docs/50, docs/60).
  bool can_power_off() const override { return !gauge_.on_a_cable(); }

  // **And the charger, set the way the manufacturer sets it** (0.192.13): the platform holds the board at the boot and this board's supply is the
  // charger's business, so the door is here and the call is from there. Once and that is it: four bus transactions are not a task
  // per torn (docs/50, docs/95).
  void set_the_charger_as_the_maker_does() {
    if (charger_set_) return;
    charger_set_ = true;
    gauge_.set_the_charger_as_the_maker_does();
    // **And the battery model, which is the other half** (0.192.14): the gauge counted on 3000 mAh in a cell of 1500. It goes after the
    // charger because what is read from the chip —and what is compared with the profile— depends on the voltages the charger has just configured
    // (docs/50, docs/95).
    gauge_.write_the_maker_profile();
  }

  // **The way down of this board, which is not the chip's alone** (0.190.272). The common path of an ESP32 deep sleep arms the
  // doors and stops the clocks, and here that leaves three things on that the manufacturer switches off by hand in its `ui_sleep()`:
  //
  //   - **the light of the screen**, which is a PWM and which in the sleep stays at what the person chose —the manufacturer writes a
  //     zero there (`analogWrite(BOARD_BL_EN, 0)`) and then holds the pins—;
  //   - **the rails of the panel**, which the TPS65185 has up because the image of the sleep has just been painted and `Epd47::poll` —the
  //     turn of the two seconds— will not run again: the manufacturer calls `epd_poweroff()` there and the image stays the same,
  //     because the ink is pigment and not memory (docs/50);
  //   - **the resets of the touch and of the LoRa**, which without any hold stay floating while the digital domain is off, and the
  //     manufacturer holds them with `gpio_hold_en` and `gpio_deep_sleep_hold_en()`.
  //
  // **And what is painted on the screen is not touched when the way down is one of an alarm** (0.190.19): `keep_the_panel` means that
  // somebody will come back to this image with nobody in front, so the rails stay where they are and the next waking does not have to
  // reinicialitzar el panell ni repintar res (docs/50, docs/60).
  bool sleep(hal::SleepMode mode, int64_t at_epoch_ms, bool keep_the_panel) override {
    // **Which sleep is being prepared**, which is what `arm_the_doors` needs to know to put the touch to sleep (0.191.11, docs/50).
    g_going_deep = (mode == hal::SleepMode::kDeep);
    if (mode == hal::SleepMode::kDeep) {
      // **The light, at zero, before anything**: the pins lose their state with the chip and a floating `EN` of the boost is a
      // backlight nobody decided about (docs/50).
      if (ILed* light = hal::platform().led()) {
        light->fill(0, 0, 0);
        light->show();
      }
      if (!keep_the_panel) {
        if (ISurface* glass = hal::platform().display()) {
          if (glass->rest()) logf(pal::kLogDebug, "PANEL", "the panel's supply is down for the sleep");
        }
      }
      // **The touch is not touched here** (0.191.11): its sleep and the held reset are `arm_the_doors`'s, which is the last thing that runs before
      // the chip stops —so they are only done if the way down really happens—. Until 0.191.10 the reset was held at this
      // point, and with it held the controller no longer answered the write of its sleep (docs/50, docs/60).
      gpio_set_direction(static_cast<gpio_num_t>(kLoraResetPin), GPIO_MODE_OUTPUT);
      gpio_set_level(static_cast<gpio_num_t>(kLoraResetPin), 0);
      gpio_hold_en(static_cast<gpio_num_t>(kLoraResetPin));
      gpio_deep_sleep_hold_en();
      // **And the rail of the LoRa and of the GPS, off before going down** (0.191.5): the manufacturer does it in its `ui_sleep()`
      // —`io_extend_lora_gps_power_on(false)`— and here it was only done at the start, so a board that came from sleeping with the rail on
      // would sleep with the module fed and the GPS writing to its port. The switch of the expander is the source of that rail and its
      // memory survives the sleep because the chip does not disconnect from the cell (docs/50, docs/60).
      if (Pca9535* rail = the_expander(); rail->configured()) {
        (void)rail->write(Expander::kLoraEnable, false);
      }
    }
    const bool back = Esp32Power::sleep(mode, at_epoch_ms, keep_the_panel);
    // **And a refused way down leaves nothing held**: `arm_the_doors` has not touched the touch because it has not reached the end, so
    // what is left is undoing the latch of this run and saying so (docs/50).
    if (!back) g_going_deep = false;
    return back;
  }
  bool power_off() override {
    if (gauge_.on_a_cable()) {
      logf(pal::kLogWarn, "POWER",
           "the board cannot switch itself off on a cable: the charger's supply keeps it up (the maker's own rule)");
      return false;
    }
    return gauge_.shut_down();
  }
  bool battery(int& mv, int& pct, bool& charging) override { return gauge_.read(mv, pct, charging); }
  // **And the cable, asked to the charger and not to the charge state** (0.192.12): «there is an input» is what the port mark of the
  // bar means, and `CHRG_STAT` says another thing —«the cell is filling»— which with the cell full answers `done`, so the
  // icon went out with the cable in (the owner: *«And why is the usb icon not seen when it is plugged in?»*, docs/50). **Since 1.0.3 the
  // question is `VBUS_STAT` of REG0B and not bit 7 of REG11**, which lives in the measuring register of VBUS and stays stuck there (the owner:
  // *«The disconnection of the USB is not reflected in the bar of the T5S3 Pro, which always shows the USB icon»*, docs/50, docs/95).
  bool on_a_cable() const override { return gauge_.on_a_cable(); }
  // **And what the coulomb counter knows beyond that** (0.190.155): the current going in or out of the cell and the capacity that is
  // left, which a board with a divider on an ADC cannot say. The gauge answers false when the bus is not there (docs/50, docs/60).
  bool battery_detail(BatteryDetail& out) override { return gauge_.detail(out); }
  // **I el carregador** (0.190.156): the other half of the battery's picture, which the same board and the same two wires answer.
  bool charger_detail(ChargerDetail& out) override { return gauge_.charger(out); }
  // **What really wakes it** (0.190.108): the key of the chip (the BOOT), the clock and —if a person has turned on «Wake on touch»— the finger.
  // The timer of the chip is the fourth, when there is an hour (docs/50, docs/60).
  // **The doors, said with their name and with the truth of this board** (0.191.6): the word `button` is the BOOT of the module, and the button
  // of the board —the `S3` of the expander— **is not there** because its line (GPIO38) is not of the RTC domain; what is there is the finger
  // when the person has asked for it. A line that said «button» and nothing else would make one think that any button brings the board back (docs/50, docs/60).
  const char* wakes() override {
    if (wake_on_touch()) return "the timer, the BOOT key, the clock's alarm and a finger on the glass";
    // **And the BOOT asks for a short press** (0.191.6, and it is the only thing that can be done from here): GPIO0 is the *strapping* pin of the mode of
    // download, and the chip looks at it again in the reset that is a waking. With the finger on it during the start, the board enters the loader
    // of the ROM and looks dead —there is nothing to do in software, because this code does not run yet—, so what can be done is
    // to say it where a person reads it before leaving the board on a shelf (docs/50, docs/60).
    return "the timer, the BOOT key (a short press: held down it wakes in the ROM's download mode) and the clock's alarm "
           "(the board's own key cannot wake a deep sleep)";
  }
  // **Which door has woken the board, said by whoever has the map of the lines** (0.191.5, the owner: *«find out how to do deepsleep with IO48,
  // rtc alarm and touch on the touch panel as wake sources»*). Three lines can wake this board and the chip does not say which one: what
  // it says is that it was a line of the `ext1`, and with three armed at once that is the same as nothing. What knows which ones they were is this file
  // —the three are declared here—, so the answer is made here and the kernel puts it in the line of the start instead of its own.
  hal::IPower::Door the_door_that_opened() const override {
    const uint8_t opened = the_doors_that_opened();
    // **A line that is a person rules over the clock** (0.191.11): if the finger or the BOOT are among the ones that have gone down, there is somebody in
    // front and the screen has to wake, even if the clock has fired too.
    if (opened & kDoorGlass) return hal::IPower::Door::kGlass;
    if (opened & kDoorKey) return hal::IPower::Door::kKey;
    if (opened & kDoorClock) return hal::IPower::Door::kClock;
    if (opened != 0) return hal::IPower::Door::kMore;
    if (esp_sleep_get_wakeup_cause() == ESP_SLEEP_WAKEUP_TIMER) return hal::IPower::Door::kTimer;
    return hal::IPower::Door::kUnknown;
  }

  // **This board does not do naps, and it is the console that says so** (0.190.63): its console is the chip's own USB (`ARDUINO_USB_CDC_ON_BOOT`),
  // and a light sleep stops that peripheral: the prompt would go deaf for every nap and the bytes typed meanwhile are gone. Until the USB
  // side of a nap is worked out, the honest answer is that this board waits awake (docs/50, docs/95).
  bool can_nap() const override { return false; }
  // **And the console is not a door of this board** (0.190.152): the console is the chip's USB, which a light sleep stops, so
  // arming `esp_sleep_enable_uart_wakeup` would only serve to wake the chip for a pin that is not there (docs/50, docs/60).
  bool the_console_can_wake() const override { return false; }

  // **El gauge, per al panell** (1.0.12): the waveform's range is chosen by temperature and the only thermometer of this board is the
  // cell's, so the glass asks the power half for it instead of opening a second handle on the same bus (docs/50).
  T5Gauge* gauge() { return &gauge_; }

 private:
  T5Gauge gauge_{esp32_i2c(kI2cSdaPin, kI2cSclPin)};
  // **Si el carregador ja s'ha posat com el fabricant el posa** (0.192.13): `hold_the_power` la plataforma el crida una vegada a l'arrencada
  // and that makes it idempotent, which is what this house asks of everything that touches a register (docs/50).
  bool charger_set_ = false;
};

class T5Platform : public IPlatform {
 public:
  // **And on this board a paint is work** (0.190.39, the owner: *«the driver must not touch the speed, each device
  // decides»*): the ED047TC1 has no controller, so the chip **is** the driver —it turns the frame into the codes of the
  // panel row by row and feeds the i80 at every row— and the same whole page measured here costs **2.67 s at 80 MHz and
  // 1.2 s at 240**. The answer is the board's and not the screen's nor the driver's: two boards can carry the same panel and the
  // same driver and not cost the same, because the chip, the bus and the peripheral are its own (docs/50, docs/95).
  bool a_paint_is_work() const override { return true; }
  const char* id() const override { return board::id(); }
  const char* family() const override { return board::family(); }
  bool emulator() const override { return board::emulator(); }

  // **And the charger is set the way the manufacturer sets it, a single time at the start** (0.192.13, the owner: *«The battery never charges to 100%,
  // why?»*): the hook is this one because `kernel::boot` calls it **before anything else** and because what is done here is
  // exactly that: holding the board —and on this board what holds it and charges it is the charger (docs/50, docs/95).
  //
  // **And before anything, the pins the sleep held** (0.192.15, its `idf_setup()`: *«gpio_hold_dis(TOUCH_RST);
  // gpio_hold_dis(LORA_RST); gpio_deep_sleep_hold_dis();»*): the way down of this board leaves the **reset of the GT911 held at zero** and
  // the one of the LoRa too, and a digital hold **survives the reset of the chip** —it is in the RAM of the RTC, which the sleep does not take away—, so
  // every return from a sleep found the controller of the screen in reset and the finger was not there. The hold is let go, the
  // pulse of the reset of the touch is made again (ten milliseconds at zero and the chip starts) and the LoRa stays **in reset and with its CS high**, which is how
  // this house wants to have it: the radio is not there (docs/50).
  void hold_the_power() override {
    if (!the_pins_are_free_) {
      the_pins_are_free_ = true;
      // **The manufacturer's order, and it is its own**: `gpio_hold_dis` of each pin and **then** `gpio_deep_sleep_hold_dis()`, which is
      // what its `idf_setup()` says. They were done the other way round, and the order is not decorative: the global latch is what freezes the
      // hold of all the pads while the digital domain goes off (1.1.23, docs/50).
      gpio_hold_dis(static_cast<gpio_num_t>(kTouchResetPin));
      gpio_hold_dis(static_cast<gpio_num_t>(kLoraResetPin));
      gpio_deep_sleep_hold_dis();
      gpio_set_direction(static_cast<gpio_num_t>(kTouchResetPin), GPIO_MODE_OUTPUT);
      gpio_set_level(static_cast<gpio_num_t>(kTouchResetPin), 0);
      pal::delay_us(10000);
      gpio_set_level(static_cast<gpio_num_t>(kTouchResetPin), 1);
      gpio_set_direction(static_cast<gpio_num_t>(kLoraResetPin), GPIO_MODE_OUTPUT);
      gpio_set_level(static_cast<gpio_num_t>(kLoraResetPin), 0);
      // **The two levels, in the line of the start** (1.1.23): the line said «out of reset» and nothing else, so a
      // return from a sleep where the finger was not there did not say why. Now it says what has been left at the two pins the sleep held, and the
      // level of the touch is what decides the address of the chip on coming out of the reset (`0x5D` with the line low, `0x14` with it
      // alta) (docs/50, docs/95).
      logf(pal::kLogInfo, "BOARD",
           "the holds of the sleep are let go: the glass's reset (%d) is %d and its line (%d) is %d; the radio is kept in reset",
           kTouchResetPin, gpio_get_level(static_cast<gpio_num_t>(kTouchResetPin)), kTouchIntPin,
           gpio_get_level(static_cast<gpio_num_t>(kTouchIntPin)));
    }
    power_.set_the_charger_as_the_maker_does();
  }

  // **Why the chip has restarted** (0.190.68, the owner: *«remember that the esp32 has states at start, so the firmware will know if it has
  // woken normally or from a deep sleep»*): it is the hardware that answers it and not a saved mark, which is what makes a start
  // sayable even if the NVS has been lost (docs/50, docs/60).
  ResetCause reset_cause() const override { return esp32_reset_cause(); }

  const Caps& caps() const override {
    if (!built_) {
      built_ = true;
      // Everything the chip gives —the radio with its provisioning and a page included— and then
      // only what this board has of its own (docs/50).
      caps_ = esp32_caps();
      if (esp32_storage("/littlefs", kDataPartition) != nullptr) caps_.add(kCapLittlefs);
      if (esp32_sd("/sd", kSdPins) != nullptr) caps_.add(kCapSd);
      // The key of the module, read on every turn like the one of the ATOM (docs/50).
      caps_.add(kCapInput);
      // **The battery only if the gauge answers**: a promised gauge that never answers is worse
      // than one that is not announced (docs/50).
      int probe_mv = 0;
      int probe_pct = 0;
      bool probe_charging = false;
      if (const_cast<T5Power&>(power_).battery(probe_mv, probe_pct, probe_charging)) {
        caps_.add(kCapBattery);
      }
      // The touch: the chip answers and the kernel takes touches from it (docs/50).
      if (touch() != nullptr) caps_.add(kCapTouch);
      // **The screen**: the panel answers —the supply says its power is good and the bus is there— and from that moment an
      // app can draw on it (docs/50). It is the last one because it is the most expensive question of this function: it
      // brings up the parallel bus, the supply and a frame of 259 200 bytes (docs/75).
      if (const_cast<T5Platform*>(this)->display() != nullptr) {
        caps_.add(kCapDisplay);
        // **And this screen is washed whole at every start** (0.192.10): the ED047TC1 keeps the ghost of what it was showing and the
        // picture of a sleep is ink that belongs to nobody, so the boot of this board cleans the whole paper with a `gc16` before
        // anything else is painted —the page of the person, a window of an alarm or the card of the boot— (the owner: *«That this model
        // ALWAYS cleans the screen at boot with splash hide (which cleans to the maximum)»*, docs/50).
        caps_.add(kCapWashAtBoot);
      }
      // **And the backlight is there** (0.190.99): the supply took the PWM, so an app can ask for its intensity as it asks for the
      // one of a strip. It is asked after the screen because a board without a screen has nothing to light either (docs/30, docs/50).
      if (const_cast<T5Platform*>(this)->led() != nullptr) caps_.add(kCapLed);
      // **And the LoRa radio, if the chip answers** (0.192.49): the SX1262 hangs from the rail of the expander and the question is the one
      // the driver does once —reset, rest and the calibration of the image—. A board where it is not must not say that
      // it listens: a flat spectrum is an answer and a radio that is not there is not (docs/30, docs/50).
      if (const_cast<T5Platform*>(this)->lora() != nullptr) caps_.add(kCapLora);
      // **And the look at the sky** (0.192.63): the module is there if the rail is —the pinmap says it comes soldered—, and what is not known until
      // it is asked is which of the two models it is (docs/50).
      if (const_cast<T5Platform*>(this)->gps() != nullptr) caps_.add(kCapGps);
    }
    return caps_;
  }

  // **The ceiling of an app is the PSRAM of this chip, and on this one it is all mappable**: the S3 maps its
  // 8 MB of OPI PSRAM through the MMU, so there is not the 4 MB window that limits the Paper
  // (measured there, 31/10, docs/75). It is the room the interpreter may take, and the number is the
  // chip's so that `mem` says the truth about this board and not about the other one (docs/50).
  uint32_t heap_limit_kb() const override { return heap_caps_get_total_size(MALLOC_CAP_SPIRAM) / 1024; }

  ExtraMemory extra_memory() const override {
    ExtraMemory out;
    out.chip_bytes = static_cast<uint32_t>(esp_psram_get_size());
    out.total_bytes = static_cast<uint32_t>(heap_caps_get_total_size(MALLOC_CAP_SPIRAM));
    out.free_bytes = static_cast<uint32_t>(heap_caps_get_free_size(MALLOC_CAP_SPIRAM));
    return out;
  }

  IClock* clock() override { return t5s3_clock(); }
  IStorage* storage(const char* mount) override {
    if (mount != nullptr && strcmp(mount, "/rtc") == 0) return esp32_rtc_memory();
    IStorage* flash = esp32_storage(mount, kDataPartition);
    return (flash != nullptr) ? flash : esp32_sd(mount, kSdPins);
  }
  IKeyValue* nvs() override { return esp32_nvs(); }
  INet* net() override { return esp32_net(); }
  // **And the radio that is not a network** (0.190.179): the Bluetooth keyboard, which is an object that says it cannot on a
  // band whose build has no radio in it (docs/50).
  IBluetooth* bluetooth() override { return esp32_bluetooth(); }
  IPower* power() override { return &power_; }
  // **The SX1262, which only listens** (0.192.49): the driver of the chip is `t5s3/lora_sx1262.cpp` and its rail is the same
  // expander that opens the panel. It is built the first time it is asked for, like the screen and the backlight (docs/50).
  ILora* lora() override { return t5s3_lora(expander()); }
  // **And the sky receiver** (0.192.63): the MIA-M10Q (or the L76K, depending on the batch of the board) on the rail it shares with the radio and on
  // the UART of legs 43/44, which this board can use because its console is the native USB (docs/50).
  IGps* gps() override { return t5s3_gps(expander()); }
  // **The screen** (0.190.33): the expander opens the doors of the panel and the TPS65185 gives it the voltages, so the
  // driver of the two is what builds it. **And it is asked for real** (0.190.34): a panel whose bus or frame did not
  // come up answers nothing and this says `nullptr` with the reason in the log, because a board without a screen has to
  // come out as a board without a screen and not as a board that paints in a place where there is nothing (docs/50).
  ISurface* display() override {
    // **And the gauge, which is the thermometer of this board** (1.0.12): the waveform table is chosen by temperature and this panel asks
    // the cell, because the chip that measures it is already here and the die of the processor is not the glass (docs/50, docs/95).
    ISurface* panel = t5s3_epd47(expander(), esp32_i2c(kI2cSdaPin, kI2cSclPin), power_.gauge());
    auto* glass = static_cast<Epd47*>(panel);
    if (glass == nullptr || !glass->begin()) {
      logf(pal::kLogWarn, "PANEL", "%s", glass != nullptr ? glass->last_error() : "there is no panel");
      return nullptr;
    }
    return panel;
  }
  // **The backlight, which is an LED** (0.190.99, the owner: *«we have an interface for leds in lunokOS, you know how to do it»*): this board's
  // panel is lit from behind by one white LED on GPIO11 and the supply regulates it with a PWM, so **it is not a strip** —a single
  // point, without colour— and what the `ILed` interface finds there is the intensity the colour asks for (docs/30, docs/50). It is built
  // the first time it is asked for and not before: a peripheral that nobody has asked for must not be started at boot.
  ILed* led() override {
    if (!backlight_tried_) {
      backlight_tried_ = true;
      backlight_.reset(new Backlight(kBacklightPin));
      if (!backlight_->ready()) backlight_.reset();
    }
    return backlight_.get();
  }
  // **And the `S3` button of the board, which is no GPIO** (0.190.98, the owner: *«expose the buttons!»*): the second button of this board
  // hangs from the PCA9535, which already has it declared as an input beside `POWER_GOOD` and the interrupt of the supply, and until now
  // it did not reach the system. It is presented as a second key, **behind BOOT** so that the number of the ones that were already there does not
  // change. **And the interrupt line of the expander is there** (0.190.99): GPIO38 goes low when one of its inputs moves,
  // so the button is read when something has happened and not every twenty milliseconds, and the same line is a door of the light
  // sleep —not of the deep one, because GPIO38 is no RTC GPIO— (docs/50, docs/60).
  IInput* input() override {
    // **Una vegada i prou**: the register of the extra key is the same in every turn and `add` answers false when the room is
    // gone, so a second call does nothing (docs/50).
    if (!s3_added_) {
      arm_the_expander_line_once();
      KeyElsewhere s3;
      // **The face and the place, said by whoever has the board in their hand** (0.190.104): right, a third of the height from the bottom (docs/50).
      s3.face = Face::kRight;
      s3.spot = Spot::kDown;
      s3.kind = KeyKind::kSimple;
      s3.group = 0;
      s3.pressed = &T5Platform::read_the_s3;
      s3.context = this;
      s3_added_ = keys_.add(s3);
    }
    return &keys_;
  }
  // **And here the keys are not for the page** (0.190.103, the owner: *«on this board we only have one real physical button, it does not serve for the
  // focus. On this board there is no option of focus by buttons»*). A dial of three keys walks the ring and the middle one presses what is
  // under it, and that asks for a set of keys thought for it; here there is **a real button** —the BOOT of the chip— and the second key is the one of
  // the expander, both in the same place and neither of them made to move around a page. So every press goes to the app as
  // it went before there was a ring: the promise of `button.wait`, the queue of whoever has taken it or the `on_button` (docs/30, docs/50).
  bool keys_are_for_the_page() const override { return false; }

  // **And it has a real button under the screen** (0.190.110, the owner: *«under the panel there is a circle that seems to be a touch button, and it is false... it is on the
  // front, just under the eink screen, horizontally centred, like an iphone button»*): the circle is moulded into the case and pressing it
  // lands a finger on the last rows of the panel. It is a property of this case and not of the GT911, so it is declared here (docs/30, docs/50).
  bool a_button_under_the_glass() const override { return true; }
  IImu* imu() override { return nullptr; }
  // **With its reset** (1.1.23): a deep sleep of this board holds `TOUCH_RST` down, and a driver that knows the pin can take
  // the controller out of it instead of believing the first «no» of the boot (docs/50, docs/60).
  ITouch* touch() const override {
    return esp32_gt911(esp32_i2c(kI2cSdaPin, kI2cSclPin), kTouchIntPin, kTouchResetPin);
  }

 private:
  // **L'expansor, construït una vegada i configurat a la primera pregunta** (docs/50): the panel and the board's own
  // button live on it, and configuring a chip is an I2C transaction that must happen once.
  // **The button, read when the line of the expander says there is news** (0.190.99): the kernel asks every key on every turn and this
  // one costs an I²C transaction of two bytes, so the answer is kept until the line goes down again, and the debate of
  // `GpioKeys` is what decides that that is a press afterwards (docs/50).
  bool s3_button_pressed() {
    // **It is asked when the line says there has been a change, and that is it** (0.190.99): the `PCA_INT` of this board goes low when any of the
    // expander's inputs moves —the button, the supply's `POWER_GOOD`, the supply's interrupt— and it stays low until the input ports are
    // read, so **the line itself is the signal** and no interrupt handler is needed to have it. The bus is only touched when it is
    // low, and a background read every two hundred milliseconds is left for a board where the line does not come: a button that only answers
    // when an interrupt arrives is a button that stops working in silence (docs/30, docs/50).
    const int64_t now = esp_timer_get_time() / 1000;
    // **Twenty milliseconds of floor always** (0.190.99): if a read fails, the latch of the expander is not cleared and the line stays
    // low, so without this door the failure would turn into an I²C read on every turn —which the driver did precisely
    // not to do— (docs/50).
    if (now - s3_read_ms_ < 20) return s3_pressed_;
    const bool news = gpio_get_level(static_cast<gpio_num_t>(kExpanderIntPin)) == 0;
    if (!news && now - s3_read_ms_ < 200) return s3_pressed_;
    s3_read_ms_ = now;
    bool level = true;
    // **It closes to ground**: the board pulls the pin up and the switch closes it, so a zero is the finger.
    s3_pressed_ = expander()->read(Expander::kButton, level) && !level;
    return s3_pressed_;
  }

  // **The line of the expander, as an input** (0.190.99): an input with its pull-up and no interrupt of ours. **There cannot be one**:
  // `epd_board_v7` of epdiy already has one hooked to this same GPIO38 —its `interrupt_handler` raises an `interrupt_done` that
  // nobody ever reads— and the interrupt service of the chip accepts **a single handler per pin**, so adding ours would be breaking
  // the panel or receiving nothing. The line is an input and that is it: the level already says everything the ISR would have to say (docs/50).
  void arm_the_expander_line_once() {
    if (expander_line_armed_) return;
    expander_line_armed_ = true;
    gpio_config_t config = {};
    config.pin_bit_mask = 1ULL << kExpanderIntPin;
    config.mode = GPIO_MODE_INPUT;
    config.pull_up_en = GPIO_PULLUP_ENABLE;  // it is an open drain output: the resistance is what keeps it high
    config.intr_type = GPIO_INTR_DISABLE;    // the interrupt of the nap is asked for in `arm_wake`, and that is it
    if (gpio_config(&config) != ESP_OK) logf(pal::kLogWarn, "BOARD", "the line of the expander did not come up");
  }

  static bool read_the_s3(void* context) {
    return static_cast<T5Platform*>(context)->s3_button_pressed();
  }

  Pca9535* expander() { return the_expander(); }

  // The hour: the PCF8563 is the memory and the chip's counter is the clock, exactly as on the Paper
  // —the chip is adopted once, when somebody first asks for the clock, which is before the boot reads
  // the epoch— (docs/50, docs/60).
  static IClock* t5s3_clock() {
    static Bm8563 chip(esp32_i2c(kI2cSdaPin, kI2cSclPin), kClockAddress);
    // **The model of the chip is given by the board** (0.190.153): the manufacturer calls it PCF8563 in the example of its own board
    // (`examples/rtc_pcf8563`, SDA 39, SCL 40, IRQ 2, `0x51`), and the code that reads it is the same as the one of the BM8563 because
    // both speak the same registers (docs/50).
    static RtcClock clock(&chip, esp32_clock(), "PCF8563");
    static bool adopted = false;
    if (!adopted) {
      adopted = true;
      clock.adopt();
    }
    return &clock;
  }

  mutable Caps caps_;
  mutable bool built_ = false;
  // **And whether the holds the sleep left have already been let go** (0.192.15): the reset of the touch and the one of the LoRa are held at the
  // way down and the hold survives the reset of the chip, so the first thing this start does is undo them (docs/50).
  bool the_pins_are_free_ = false;
  // **Four doors**: the BOOT key, the interrupt of the clock, and the one of the expander, which is the one that makes the `S3` button and the
  // `POWER_GOOD` bring the board back from a nap (0.190.99). The screen is not there as a door because the line of the finger is not of this
  // board; the fourth place is the one of the expander (docs/50, docs/60).
  T5Power power_{kBootKeyPin, kClockIntPin, -1, kExpanderIntPin};
  // **No key on a pin of the chip** (0.190.104): the one button of this board is read through the expander, and the BOOT stays for the
  // download mode and for the nap, which is what it is (docs/50).
  GpioKeys keys_{kNoKeysThere, 0};
  int64_t s3_read_ms_ = -1000;
  bool s3_pressed_ = false;
  bool s3_added_ = false;
  bool expander_line_armed_ = false;
  std::unique_ptr<Backlight> backlight_;
  bool backlight_tried_ = false;
  // **The announcement of this board on the network** (1.1.9, the owner: *«MDNS FOR ALL THE BOARDS THAT HAVE WIFI»*): the class is the
  // same on all the bands of the ESP32 and what decides whether it is there is `LUNOK_MDNS` and the header of the component; a board that does not
  // declare it receives `nullptr` and the kernel does not offer the `mdns` table to any app (docs/30, docs/47, docs/50).
  IMdns* mdns() override { return esp32_mdns(); }
};

T5Platform g_platform;

}  // namespace

IPlatform& platform() { return g_platform; }

}  // namespace hal
