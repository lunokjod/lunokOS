// The sleep of an ESP32 and the speed of its processor.
//
// Both are the chip's and not the board's: the RTC timer, the two depths and the
// three frequencies are the same on every ESP32 of this family. What the board
// decides is whether a key is wired to a wake source, and that is the one thing
// asked for here (docs/50, docs/60).
#ifndef LUNOK_ESP32_POWER_H
#define LUNOK_ESP32_POWER_H

#include <stdint.h>

#include "hal/hal.h"

namespace hal {

class Esp32Power : public IPower {
 public:
  // `wake_pin` is the GPIO the board wires to EXT0, or a negative number when the
  // board has no key that wakes the chip (the Paper's keys switch the power off
  // instead, docs/50).
  //
  // **And a second door, for the board that has two** (0.190.29): the T5 E-Paper S3 Pro wires the BOOT key
  // and the line of its clock chip (a PCF8563 whose INT goes low when the alarm fires) to two pins, and both are
  // ways back from a deep sleep. A chip **after** the ESP32 watches several pins at once with `ext1` in its «any
  // of them low» mode, which is exactly what a button to ground and an open-drain line are; on the ESP32 that mode
  // does not exist —`ALL_LOW` asks for every pin at the same time— so there the one door is `wake_pin` and the
  // second is not armed. `-1` is the default and keeps every board that came before this one exactly as it was
  // (docs/50, docs/60).
  // **And a fourth door, which is not for the deep sleep** (0.190.99): the expander of the T5 E-Paper S3 Pro has an interrupt line of its
  // own (GPIO38) and it goes low when any of its inputs moves —the board's button, the supply's good line and the supply's interrupt—.
  // GPIO38 is not an RTC pin, so **it cannot wake the chip from a deep sleep**, but it can from a light sleep, which is where this
  // board spends its life waiting. It is the same door as the key and the glass through the `gpio_wakeup` path (docs/50, docs/60).
  explicit Esp32Power(int wake_pin, int second_wake_pin = -1, int glass_pin = -1, int more_pin = -1);

  // The chip has no fuel gauge of its own, and no board of this project reads one yet
  // —the Paper has the divider on GPIO35 and it is not calibrated—: what is not
  // measured is not invented, and `power.battery()` says nil, which is not zero volts
  // (docs/90).
  bool battery(int& mv, int& pct, bool& charging) override;

  bool sleep(SleepMode mode, int64_t at_epoch_ms, bool keep_the_panel = false) override;

  // **The nap** (0.190.63): a light sleep of at most `max_ms` that comes back by its timer **or before**, when somebody presses a
  // key, touches the glass or writes to the console. It is a light sleep and not a reset: the RAM, the interpreter and the page are there on return,
  // so it is what the system does instead of waiting. A board that cannot listen to anything while asleep answers no to
  // `can_nap` (docs/50, docs/60, docs/95).
  bool can_nap() const override;
  bool nap(int32_t max_ms) override;
  // **The lock of the nap the chip does by itself** (0.190.178): opening the doors lets the power management put the chip to sleep while the
  // kernel waits on the queue; closing them forbids it and leaves the panel as it was. If opening them fails, it must not sleep (docs/50, docs/60).
  bool open_the_nap_doors() override;
  void close_the_nap_doors() override;
  // **Who has woken the last nap, if anybody asks** (0.190.178): the nap of the turn is no longer put to sleep by `nap()` but by the power
  // management, so the reason cannot be read where it was read. The log keeps saying which door cut a wait —which is what
  // explains a tap that seems slow— and this is the word the line is missing. Null means that the chip does not know why it has woken,
  // and then nobody has slept (docs/50, docs/95).
  const char* the_word_of_the_last_nap() override;

  // Said by the wiring: the RTC timer for the alarms, and the key when there is one.
  const char* wakes() override;

  uint32_t cpu_mhz() override;
  bool set_cpu_mhz(uint32_t mhz) override;
  // **The chip's PM, which is what moves the clock since 0.190.175** (docs/50, docs/60): the range the chip may move between and the
  // top-step lock. A build without `CONFIG_PM_ENABLE` falls back to `rtc_clk_cpu_freq_set_config`, which is what the two
  // above do, so a band that has not been migrated keeps working.
  bool set_cpu_range(uint32_t min_mhz, uint32_t max_mhz) override;
  bool scales_the_clock() const override;
  bool hold_cpu_top(bool on) override;
  // **The sleep lock** (0.190.184): the `ESP_PM_NO_LIGHT_SLEEP`, taken while the cable's console has a session open, because a chip
  // that falls asleep in pieces eats the characters that arrive and makes the wake-up wait (docs/50, docs/60).
  bool hold_no_light_sleep(bool on) override;

 private:
  // The chip's top-step lock, made the first time it is asked for: a board that never asks the processor for the top has no lock
  // and no bytes spent on it.
  void* top_lock_ = nullptr;
  bool top_taken_ = false;
  // **And the one of the sleep** (0.190.184): the `ESP_PM_NO_LIGHT_SLEEP` of the cable's console, with the same pattern (it is made when needed) (docs/60).
  void* sleep_lock_ = nullptr;
  bool sleep_taken_ = false;

 public:

 protected:
  // **The line of the way down, the same in every way down** (0.190.15): the idle policy, the system's card and the `deepsleep`
  // of the prompt are three questions and **one** answer, and a person who compares two logs has to read the same line in both. Zero is
  // not an hour: it is the key of a board that keeps its supply.
  void say_the_way_down(SleepMode mode, int64_t at_epoch_ms);

  // **The doors of the wake, armed as the board has them** (0.190.29): the one pin of `ext0`, the two of `ext1`, or
  // neither. True when at least one of them took the arming, which is what says whether a board with no hour has
  // anywhere to come back from (docs/50).
  //
  // **And it is the board's and not the chip's** (0.190.102, the owner: *«sure? it never wakes»*): waking from a deep sleep is a **reset**, and a
  // pin that the chip looks at when booting (a *strapping*) cannot be the door that wakes it if the finger that wakes it leaves it low —
  // it would boot in another mode. The chip does not know which of its pins the board put a button on and which of them it also reads
  // at boot, so the list is the board's (docs/50, docs/60).
  virtual bool arm_the_doors();

 private:
  int wake_pin_;
  // The second door, or -1: the line of a clock chip that goes low when its alarm fires (docs/50, docs/60).
  int second_wake_pin_;
  // **And the glass's, which is not a door of a deep sleep but is one of a nap** (0.190.63): the INT line of the touch
  // controller falls while a finger is on the glass and rises when the frame is taken, so it is exactly the edge a light sleep
  // needs; it is not a door of the deep sleep because that one needs a level and this line pulses (docs/50).
  int glass_pin_;
  int more_pin_;
};

}  // namespace hal

#endif  // LUNOK_ESP32_POWER_H
