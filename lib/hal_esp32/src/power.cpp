// The sleep of the ESP32: the RTC timer, the two depths, and the frequency of the
// processor.
#include <cstdio>

#include <esp_attr.h>
#include <esp_sleep.h>
#include <esp_timer.h>

#include <driver/gpio.h>
#include <hal/gpio_ll.h>
#include <soc/gpio_struct.h>

// The core's own speed control: it is the one that also moves the APB and the
// FreeRTOS tick when the frequency changes (read on disk, docs/50).
// **And without the Arduino core the door is the IDF's** (0.190.90): `rtc_clk_cpu_freq_*` is exactly what the core uses for
// inside, so the behaviour is the same and what changes is who says it (docs/50).
#include <soc/rtc.h>

// **The governing of the chip's speed** (0.190.175): `esp_pm` moves the clock, the tick and the PLLs at once and keeps the count of who
// asks for the ceiling. It is only in the IDF build and with `CONFIG_PM_ENABLE`; everywhere else the register of always rules (docs/50, docs/60).
#if defined(CONFIG_PM_ENABLE)
#include <esp_pm.h>
// **And the lock of the automatic nap** (0.190.178): the power management asks before every light sleep it takes on its own, and
// this is the declaration of the question. It is a private IDF header and the function only exists with tickless started, so
// everything that depends on it goes under the same `#if` (docs/50, docs/95).
#if defined(CONFIG_FREERTOS_USE_TICKLESS_IDLE) && CONFIG_FREERTOS_USE_TICKLESS_IDLE
#include <esp_private/pm_impl.h>
#endif
#endif

#include "board/identity.h"
#include "hal/civil.h"
#include "hal/log.h"
#include "esp32/clock.h"
#include "esp32/power.h"

namespace hal {

Esp32Power::Esp32Power(int wake_pin, int second_wake_pin, int glass_pin, int more_pin)
    : wake_pin_(wake_pin), second_wake_pin_(second_wake_pin), glass_pin_(glass_pin), more_pin_(more_pin) {}

namespace {

// **El xip ha refusat la becaina, i quantes vegades** (0.190.69): a light sleep that the chip does not take is a call that returns
// at once and leaves nothing slept. Asking once and finding out is information; asking on every turn of a board that has said no is
// a system paying for a question whose answer is known. The counter belongs to the run and what it does is stop asking after three
// equal answers, saying it once (docs/50, docs/95).
uint8_t g_nap_refusals = 0;
bool g_nap_refused = false;
const uint8_t kNapRefusalsMost = 3;

// **Whether the glass has ever woken a nap** (0.190.72): it is not declared, it is seen. The chip comes back from a light sleep saying why, and if what
// brought it back is the panel's GPIO with the finger line low, then that line **is** a door and a long wait no longer
// leaves the touch dead. Until this is seen, the answer is no and the core sleeps no more than a crumb (docs/50, docs/95).
bool g_glass_is_a_door = false;

// **The lock of the automatic sleep** (0.190.178): open means the doors of the board are armed and the chip can stop the
// clocks if the power management asks for it; closed means it cannot. It is `volatile` because a critical section of the
// scheduler reads it and the thread of the core writes it (docs/50, docs/95).
volatile bool g_doors_open = false;
// What has been armed and what was on each line, so that closing them brings the panel back to what it was (0.190.74: the touch of the Paper was
// left dead twice by a level interrupt that nobody undid) (docs/50, docs/95).
int g_armed_line[4] = {-1, -1, -1, -1};
int g_saved_int_type[4] = {-1, -1, -1, -1};

// **The question the chip asks before falling asleep on its own** (0.190.178): it is called inside a critical section and before every automatic sleep,
// so it can only read a boolean —no registers, no logs, nothing that can wait—. A closed lock is a `no`, and the
// board waits awake as it has always done (docs/50, docs/95).
bool IRAM_ATTR the_doors_are_shut() { return !g_doors_open; }

// **The disarming, which does not depend on the latch** (0.190.178): there is a path that leaves `open_the_nap_doors` without having opened it —the console that has not
// been able to be armed— and the lines are already armed; if the disarming were guided by the latch, the panel would be left with a level interrupt for
// ever, which is what killed the touch of the Paper twice (0.190.74) (docs/50, docs/95).
void rest_the_lines() {
  esp_sleep_disable_wakeup_source(ESP_SLEEP_WAKEUP_ALL);
  // The count of the timer is set to zero with it, or the next `disarm` would ask the IDF to take out a waking that is no longer there.
  esp32_note_wake_cleared();
  gpio_dev_t* hw = &GPIO;
  for (int i = 0; i < 4; ++i) {
    if (g_armed_line[i] < 0) continue;
    gpio_wakeup_disable(static_cast<gpio_num_t>(g_armed_line[i]));
    // **And the line goes back to what it was** (0.190.74): without this, the pin is left with a level interrupt that drove the register of
    // the panel mad —the falling edge of the GT911— and the touch no longer answered (docs/50, docs/95).
    if (g_saved_int_type[i] >= 0) {
      gpio_ll_set_intr_type(hw, static_cast<gpio_num_t>(g_armed_line[i]),
                            static_cast<gpio_int_type_t>(g_saved_int_type[i]));
    }
    g_armed_line[i] = -1;
    g_saved_int_type[i] = -1;
  }
}

// **Whether the chip listens to this latch** (0.190.178): the register is made once and the answer is saved, because `esp_pm_configure` needs it
// to turn automatic sleep on and `open_the_nap_doors` to know whether opening it means anything. A band without tickless sleep on says no,
// and then the nap is asked for the way it has always been asked for (docs/50, docs/95).
bool the_pany_holds() {
  // **A board that does not sleep does not open the latch of the automatic sleep** (0.200.75): `esp_pm_configure` receives it as `light_sleep_enable`, so
  // this line is the only one needed so that the chip does not fall asleep between turns on a board that has said it does not sleep
  // (docs/50, docs/60).
  if (!board::sleeps()) return false;
#if defined(CONFIG_FREERTOS_USE_TICKLESS_IDLE) && CONFIG_FREERTOS_USE_TICKLESS_IDLE
  static bool known = false;
  static bool holds = false;
  if (!known) {
    known = true;
    holds = esp_pm_register_skip_light_sleep_callback(the_doors_are_shut) == ESP_OK;
    if (!holds) hal::logf(pal::kLogWarn, "POWER", "the chip did not take the pany of the sleep: the waits are spent awake");
  }
  return holds;
#else
  return false;
#endif
}

}  // namespace

// **Two doors at once, when the chip knows how** (0.190.29): `ext1` on a chip after the ESP32 has an «any of them low»
// mode, and the two lines a board like the T5 E-Paper S3 Pro wires to it are exactly that —a button to ground and the
// open-drain INT of a clock chip—, so one call arms both. **On the ESP32 that mode does not exist**: its two are «all
// low», which would ask for the key *and* the alarm at once, and «any high», which is the idle state of both lines;
// so there the `ext0` door stays and the second one is not armed (docs/50, docs/60).
bool Esp32Power::arm_the_doors() {
#if !defined(CONFIG_IDF_TARGET_ESP32) || !CONFIG_IDF_TARGET_ESP32
  if (wake_pin_ >= 0 && second_wake_pin_ >= 0 && wake_pin_ < 32 && second_wake_pin_ < 32) {
    const uint64_t mask = (1ULL << wake_pin_) | (1ULL << second_wake_pin_);
    if (esp_sleep_enable_ext1_wakeup(mask, ESP_EXT1_WAKEUP_ANY_LOW) == ESP_OK) return true;
    hal::logf(pal::kLogWarn, "POWER", "the chip did not take the two doors (%d and %d); the key alone is armed",
              wake_pin_, second_wake_pin_);
  }
#endif
  if (wake_pin_ < 0) return false;
  return esp_sleep_enable_ext0_wakeup(static_cast<gpio_num_t>(wake_pin_), 0) == ESP_OK;
}

// **The nap** (0.190.63, the owner: *«[X] Light sleep instead of wait. Apply lightSleep wherever you can»*): the chip stops its clocks
// and the RTC brings it back with a timer of `max_ms` —or before, if a key, the finger or the console wakes it—, and what is in the
// RAM is the same on coming back because a light sleep is not a reset. It is what the system uses instead of waiting (docs/50, docs/60,
// docs/95).
//
// **Every door has to be armed here and disarmed on the way out**: the IDF keeps the wakings in a static structure that the deep sleep
// also reads, so a nap that leaves the console armed would end up waking a deep sleep for a key that is no longer
// (docs/50).
bool Esp32Power::can_nap() const {
  // A key or the screen: a board without either of the two would only have the timer and the console, and what is gained there does not pay
  // for what it costs to lose a key there (docs/95).
  //
  // **And a chip that has said no does not take any more in this run** (0.190.70): the kernel uses this answer to decide whether the turn can
  // wait for the nap or whether it has to look at the hand every ten milliseconds, so saying yes to a board that refuses the sleep would be leaving a
  // key unread for up to a second (docs/50, docs/30).
  return board::sleeps() && (wake_pin_ >= 0 || glass_pin_ >= 0) && !g_nap_refused;
}

// **Who has woken the nap, in one word** (0.190.64): the timer is the normal case and says nothing, but a nap
// that has ended early is exactly what a person wants to read when the touch seems slow or when a key has not
// arrived —so the line says which door has opened and how many milliseconds it has lasted (docs/50, docs/95).
const char* nap_cause_word(esp_sleep_wakeup_cause_t cause) {
  switch (cause) {
    case ESP_SLEEP_WAKEUP_TIMER:
      return "its own timer";
    case ESP_SLEEP_WAKEUP_GPIO:
      return "a key or the glass";
    case ESP_SLEEP_WAKEUP_UART:
      return "the console";
    default:
      return "something else";
  }
}

bool Esp32Power::open_the_nap_doors() {
  if (g_doors_open) return true;
  // **A board that has said no is not asked again** (0.190.69, the log of 20/11: *«the chip has not taken the nap (259)»*):
  // 259 is `ESP_ERR_SLEEP_REJECT`, and what it does is make the system pay for a call that does not sleep on every turn (docs/50, docs/95).
  if (g_nap_refused) return false;
  // And if the chip does not listen to the latch, opening it puts nobody to sleep: what whoever waits has to do is ask for the nap (docs/50, docs/95).
  if (!the_pany_holds()) return false;

  // Whatever a previous sleep has left armed is undone before arming: the deep sleep reads the same structure and must not
  // inherit anything from here (docs/50). And the count of the timer is set to zero with it, or the next `disarm` would ask the IDF to
  // take out a waking that is no longer there.
  esp_sleep_disable_wakeup_source(ESP_SLEEP_WAKEUP_ALL);
  esp32_note_wake_cleared();

  // **The keys and the screen, by level**: in a light sleep the `gpio_wakeup_enable` works for any GPIO and not only for the ones of the
  // RTC domain, which is what makes listening to the line of the touch possible (docs/50).
  //
  // **And only a door that is now closed is armed** (0.190.69): a level door that is already low makes the chip **refuse** the whole
  // sleep (`ESP_ERR_SLEEP_REJECT`), and a touch line left low by the contact that has just ended —or a key still held— would turn
  // every nap of the run into a refusal. The door is armed when it can be opened, which is when it is closed; the one that is open has already woken
  // the system and the next turn will find it (docs/50).
  int lines[4] = {wake_pin_, second_wake_pin_, glass_pin_, more_pin_};
  // **The type of interrupt the line had before** (0.190.74): `gpio_wakeup_enable` writes the `int_type` of the pin —it arms it by **level**— and
  // `gpio_wakeup_disable` does not put it back. What there was was a falling edge, so after the first nap the line of the
  // panel stopped being an edge: the touch of the Paper was left dead twice because of this, and what is saved here is what is put back
  // on the way out (docs/50, docs/95).
  gpio_dev_t* hw = &GPIO;
  bool a_button = false;
  for (int i = 0; i < 4; ++i) {
    g_armed_line[i] = -1;
    g_saved_int_type[i] = -1;
    if (lines[i] < 0) continue;
    if (gpio_get_level(static_cast<gpio_num_t>(lines[i])) == 0) continue;
    const int saved = static_cast<int>(hw->pin[lines[i]].int_type);
    if (gpio_wakeup_enable(static_cast<gpio_num_t>(lines[i]), GPIO_INTR_LOW_LEVEL) != ESP_OK) continue;
    g_saved_int_type[i] = saved;
    g_armed_line[i] = lines[i];
    a_button = true;
  }
  if (a_button) esp_sleep_enable_gpio_wakeup();

  // **And the console**, which is the door that cannot be lost: this board has no keyboard and the prompt is the only way of talking to it. If
  // the chip cannot take it, it does not sleep: a nap that eats what a person writes is worse than saving nothing (docs/50).
  // **And only if the person wants it** (0.190.147): with the switch off the console is not armed at all and the wait is a sleep that
  // only a key or the glass undoes; with it on, a console that cannot be taken refuses the nap, which is what has always been here.
  // **And only if the board has a console that a light sleep does not switch off** (0.190.152): the switch says whether the person wants the console
  // to be a door, and the board says whether a console can be one at all (docs/50, docs/30).
  const bool the_console = wake_from_uart() && the_console_can_wake();
  const bool ok = !the_console || esp_sleep_enable_uart_wakeup(0) == ESP_OK;
  // **And if the chip does not take the console as a door, it is said** (0.190.71): this `no` was mute, and a nap that is not asked for because its
  // door has not been able to be armed is exactly what a person cannot tell apart from a board that does not sleep (docs/50).
  if (!ok) {
    ++g_nap_refusals;
    if (g_nap_refusals == 1) {
      hal::logf(pal::kLogWarn, "POWER", "the console cannot be a door of the light sleep, so there is none");
    }
    g_nap_refused = true;
    rest_the_lines();
    return false;
  }
  // What is half written has to come out before the chip stops the clocks, or the line that explains why it sleeps never arrives.
  fflush(stdout);
  g_doors_open = true;
  return true;
}

void Esp32Power::close_the_nap_doors() {
  if (!g_doors_open) return;
  g_doors_open = false;
  rest_the_lines();
}

const char* Esp32Power::the_word_of_the_last_nap() {
  const esp_sleep_wakeup_cause_t cause = esp_sleep_get_wakeup_cause();
  if (cause == ESP_SLEEP_WAKEUP_UNDEFINED) return nullptr;
  return nap_cause_word(cause);
}

bool Esp32Power::nap(int32_t max_ms) {
  // Below this time, going into and out of the sleep costs more than waiting awake.
  const int32_t kLeastMs = 20;
  if (max_ms < kLeastMs || !can_nap() || g_nap_refused) return false;

  // **And a finger that is already on it does not wait for a second** (0.190.70): if the line of the screen is already low, it is not armed —it cannot wake anything that
  // is already awake— and what brings the chip back is the timer; so the nap is shortened so that the contact is read often and what
  // a person notices is not a finger that goes in jumps (docs/50, docs/30).
  const int32_t kContactMs = 50;
  if (glass_pin_ >= 0 && gpio_get_level(static_cast<gpio_num_t>(glass_pin_)) == 0 && max_ms > kContactMs) {
    max_ms = kContactMs;
  }

  if (!open_the_nap_doors()) return false;
  // **This nap is the one the kernel asks for and waits for** (0.190.178): the one the chip does on its own arms no timer, because the power
  // management sets it according to what is left in the queue; here the time is the one whoever calls has asked for, so the timer is ours.
  esp_sleep_enable_timer_wakeup(static_cast<uint64_t>(max_ms) * 1000ULL);
  bool ok = true;
  {
    const int64_t before_us = esp_timer_get_time();
    const esp_err_t asked = esp_light_sleep_start();
    const int64_t slept_ms = (esp_timer_get_time() - before_us) / 1000;
    // **What the chip says, and not what the call returns** (0.190.69): the return value of `esp_light_sleep_start` is not an
    // `ESP_OK`/error but the reason of the waking —the 259 of the log of 20/11 was an `ESP_ERR_SLEEP_REJECT`, so a nap
    // that the chip had not taken, but a good nap also returns a number—. The honest question is answered by
    // `esp_sleep_get_wakeup_cause()`: if it says it does not know why it has woken, it is that it has not slept (docs/50, docs/95).
    // **And the time lived says it too**: a nap that has lasted a millisecond has put nobody to sleep, and the reason there may be in the
    // log would be another one's (docs/95).
    const esp_sleep_wakeup_cause_t cause = esp_sleep_get_wakeup_cause();
    if (cause == ESP_SLEEP_WAKEUP_UNDEFINED || slept_ms < 2) {
      ok = false;
      ++g_nap_refusals;
      if (g_nap_refusals == 1) {
        hal::logf(pal::kLogWarn, "POWER",
                  "the chip did not take the light sleep (%d): a door was already open, or this board cannot take one",
                  static_cast<int>(asked));
      }
      if (g_nap_refusals >= kNapRefusalsMost) {
        g_nap_refused = true;
        hal::logf(pal::kLogWarn, "POWER", "no more light sleeps in this run: the waits are spent awake");
      }
    } else {
      g_nap_refusals = 0;
      // **And what the chip has returned is looked at to learn something from it** (0.190.72): if it has been the GPIO of the panel and the line of the finger is
      // low, the screen is a real door and the kernel can stop waiting in crumbs. It is said once, because it is what changes the
      // behaviour of the board (docs/50, docs/95).
      if (!g_glass_is_a_door && glass_pin_ >= 0 && cause == ESP_SLEEP_WAKEUP_GPIO &&
          gpio_get_level(static_cast<gpio_num_t>(glass_pin_)) == 0) {
        g_glass_is_a_door = true;
        hal::logf(pal::kLogInfo, "POWER", "the glass woke the chip from a light sleep: it is a door, and the waits can be long");
      }
      // **And a nap that has not finished its time is said too**: the one the timer has let go is the normal case and
      // does not fill the log, but the one that has cut a key, the finger or the console is the line that explains why the board is
      // awake early (docs/50, docs/95).
      if (cause != ESP_SLEEP_WAKEUP_TIMER) {
        hal::logf(pal::kLogDebug, "POWER", "a nap of %lld ms ended by %s", static_cast<long long>(slept_ms),
                  nap_cause_word(cause));
      }
    }
  }
  close_the_nap_doors();
  return ok;
}

bool Esp32Power::battery(int& mv, int& pct, bool& charging) {
  (void)mv;
  (void)pct;
  (void)charging;
  return false;
}

// **The line of the sleep, in words** (0.190.269, the owner: *«It would be good to put it in human language, don't you think?»* about
// `deep sleep until 1794347273309`): an epoch of milliseconds is a number for a machine and it was the only thing this line said.
// What a person wants to know is **when** the board comes back, **how long** that is, and **which day** when it is not today.
//
// **The hour is UTC and it says so**: this band does not know the offset of the person —the kernel knows it, in `cfg`— and a local hour that
// is invented would be worse than a certain one with its name beside it. What never deceives is the «how long is left», which is the same at
// qualsevol fus (docs/50, docs/60).
void Esp32Power::say_the_way_down(SleepMode mode, int64_t at_epoch_ms) {
  const char* what = (mode == SleepMode::kDeep) ? "deep sleep" : "light sleep";
  // **And the doors it will have, in the same line** (0.191.6, the owner: *«what solution do you give me?»* about why the board does not come back): what
  // a person needs to know before leaving the board on a shelf is **where it comes back from**, and the doors are known by the board
  // (`wakes()`), not by this file. A line that says «deep sleep until a key» without saying which key is a line that helps nobody
  // (docs/50, docs/60).
  const char* doors = wakes();
  if (at_epoch_ms <= 0) {
    hal::logf(pal::kLogInfo, "POWER", "%s with nothing to come back for: its doors are %s", what, doors);
    return;
  }
  int y = 0, mo = 0, d = 0, h = 0, mi = 0, s = 0;
  hal::epoch_ms_to_civil(at_epoch_ms, y, mo, d, h, mi, s);
  const int64_t now = esp32_wall_ms();
  char wait[32] = "in a moment";
  char other_day[24] = "";
  if (now > 0) {
    hal::human_wait(wait, sizeof(wait), at_epoch_ms - now);
    hal::human_other_day(other_day, sizeof(other_day), at_epoch_ms, now);
  }
  hal::logf(pal::kLogInfo, "POWER", "%s until %02d:%02d UTC%s (%s), and its doors are %s", what, h, mi, other_day, wait, doors);
}

bool Esp32Power::sleep(SleepMode mode, int64_t at_epoch_ms, bool keep_the_panel) {
  // A board with no panel of its own has nothing to keep: the whole of it is the chip (docs/50).
  (void)keep_the_panel;
  // **And a board that does not sleep says so before touching the chip** (0.200.75): the kernel no longer lets it get here —the capabilities are not
  // there—, but the driver does not trust another's path not to put to sleep a board that has said no (docs/50, docs/60).
  if (!board::sleeps()) return false;
  // A key that wakes the chip is the one thing a person can press, and it works from
  // either sleep. A board without one and without a deadline would be a board that is
  // gone until the cable is pulled, and the kernel refuses that on its own as well
  // (docs/60).
  // **And the deep sleep inherits no door of the nap** (0.190.152, the owner: *«Are you sure it does not keep hooking onto the UART to
  // wake?»*): the sources of waking live in a static structure of the IDF, so a chip that has had a nap before came
  // back for activity on the port instead of sleeping. It is cleared **before** arming, or what would be erased would be the real doors
  // (docs/50, docs/60).
  if (mode == SleepMode::kDeep) esp_sleep_disable_wakeup_source(ESP_SLEEP_WAKEUP_ALL);
  // **A light sleep has the doors of the light sleep** (0.200.19, the owner: *«when it is in sleep and "Wake on touch" is activated, on coming back it seems
  // not to work well»*): `arm_the_doors` is the one of the deep sleep —`ext0`/`ext1`, which in a light sleep arm nothing— and what listens to the finger in a
  // nap is `gpio_wakeup_enable`, which is what `open_the_nap_doors` does. So a `sleep light` with «Wake on touch» was left with
  // the timer and the cable, and the finger did not bring it back; `nap()` did arm it and this path did not (docs/50, docs/60).
  const bool a_door = (mode == SleepMode::kLight) ? (open_the_nap_doors() || arm_the_doors()) : arm_the_doors();
  if (at_epoch_ms > 0) {
    // The timer is armed in one place only, so that taking it down again knows whether it is
    // ours (docs/60).
    esp32_arm_timer_wake(at_epoch_ms);
  } else if (!a_door) {
    return false;
  }
  // **The console is a door of the light sleep, whichever the path that leads to it** (0.190.152, the owner: *«the UART does have to
  // wake the lightSleep, otherwise the shell cannot be used over serial (it eats characters) but not from DeepSleep»*). `nap()` armed it and
  // this path did not, so the light sleep really asked for was the only one that did not listen to the cable; and the deep sleep never takes it,
  // because `arm_the_doors()` of every board clears all the sources before arming its own (docs/50, docs/60).
  if (mode == SleepMode::kLight && wake_from_uart() && the_console_can_wake()) {
    if (esp_sleep_enable_uart_wakeup(0) != ESP_OK) {
      hal::logf(pal::kLogWarn, "POWER", "the console cannot be a door of this light sleep");
    }
  }
  say_the_way_down(mode, at_epoch_ms);
  // **L'última línia abans que el xip s'aturi** (0.191.11, l'amo: *«al donar al botó de Sleep no s'apaga»*): a deep sleep is a reset, o
  // so the log of a board that has fallen asleep ends here and what comes next is a start. **A line that comes
  // after this one means that the chip has not stopped** —or that it has come back at once—, and without it the log of a board that is on and
  // the one of a board that sleeps and comes back at once are the same text (docs/50, docs/60, docs/95).
  if (mode == SleepMode::kDeep) {
    hal::logf(pal::kLogInfo, "POWER", "the chip stops here: a line after this one is a chip that came back");
  }
  // The chip goes quiet with the clocks: what is still in the UART has to leave
  // before, or the line that says why it sleeps never arrives.
  fflush(stdout);

  if (mode == SleepMode::kDeep) {
    esp_deep_sleep_start();  // does not return: the board restarts (docs/90)
    return false;
  }
  const int64_t before = esp32_wall_ms();
  esp_light_sleep_start();
  // **And the lines are put back as they were** (0.200.19): `open_the_nap_doors` arms by **level** and disarming does not undo it on its own, so
  // what there is here is what gives the falling edge back to the pin of the screen. Without this the touch is left with a level interrupt
  // for ever, which is the defect that already killed the panel of the Paper twice (docs/50, docs/95).
  close_the_nap_doors();
  hal::logf(pal::kLogInfo, "POWER", "awake after %lld ms (%d)",
            static_cast<long long>(esp32_wall_ms() - before),
            static_cast<int>(esp_sleep_get_wakeup_cause()));
  return true;
}

const char* Esp32Power::wakes() {
  // **A board that does not sleep comes back from nowhere** (0.200.75): what is said is what the board does, not what the chip would know how to do.
  if (!board::sleeps()) return "none";
  if (wake_pin_ >= 0 && second_wake_pin_ >= 0) return "timer, button, clock";
  return (wake_pin_ >= 0) ? "timer, button" : "timer";
}

uint32_t Esp32Power::cpu_mhz() {
  rtc_cpu_freq_config_t config;
  rtc_clk_cpu_freq_get_config(&config);
  return config.freq_mhz;
}

// 240, 160 and 80 and nothing else. Below 80 the APB follows the CPU down and **no
// peripheral of the core reconfigures itself** (there is not one
// onApbChangeCallback registered anywhere in cores/esp32), so the serial port would
// come out at the wrong baud: the board's only interface would be garbage (docs/50).
// A value the board does not do is refused and not rounded.
bool Esp32Power::set_cpu_mhz(uint32_t mhz) {
  if (mhz != 80 && mhz != 160 && mhz != 240) return false;
  // **With the PM of the chip on, a speed is a range of a single value** (0.190.175): `rtc_clk_cpu_freq_set_config` must not be
  // called when the PM carries the PLLs and the tick, and the way to leave the board at one step and that is it is to tell it that the floor and the ceiling
  // are that step (docs/50, docs/60).
#if defined(CONFIG_PM_ENABLE)
  if (set_cpu_range(mhz, mhz)) return cpu_mhz() == mhz;
#endif
  rtc_cpu_freq_config_t config;
  if (!rtc_clk_cpu_freq_mhz_to_config(mhz, &config)) return false;
  rtc_clk_cpu_freq_set_config(&config);
  // A chip rated for 160 only answers 160 when asked for 240: the answer is what the
  // board is really running at, not what it was asked for.
  return cpu_mhz() == mhz;
}

// **The range the chip can walk on its own** (0.190.175): `esp_pm_configure` is the one call that turns dynamic frequency scaling on.
// **And the light sleep, which since 0.190.178 is its own too** (the owner: *«let us enable the automatic lightsleep of idf»*): the power management
// sleeps the chip when the scheduler is left with no work, and **it asks before every sleep** —`the_doors_are_shut`— whether the board wants it, so
// the idea of quietness is still `kernel::power`'s (the finger, the page on the screen, the ten seconds of the port and the shortest
// nap) and what changes is who does the sleeping and who compensates the tick (docs/50, docs/60).
// **And what the board says of itself** (0.190.227): it comes from `board/identity.h`, which is where everything this house knows about a board comes from
// before compiling it. The two ATOMs say they do not scale the clock and the rest say they do (docs/50, docs/60).
bool Esp32Power::scales_the_clock() const { return board::scales_the_clock(); }

bool Esp32Power::set_cpu_range(uint32_t min_mhz, uint32_t max_mhz) {
#if defined(CONFIG_PM_ENABLE)
  if (min_mhz > max_mhz || min_mhz == 0) return false;
  esp_pm_config_t config = {};
  config.max_freq_mhz = static_cast<int>(max_mhz);
  config.min_freq_mhz = static_cast<int>(min_mhz);
  config.light_sleep_enable = the_pany_holds();
  const bool ok = esp_pm_configure(&config) == ESP_OK;
  // **And the latch is said once, because it is the only thing that explains a board that does not sleep** (0.190.178): the automatic sleep has no call
  // that sees it, and a board that has not switched it on looks a lot like one that does not know how. This line is the one that tells them apart (docs/50, docs/95).
  if (ok && config.light_sleep_enable) {
    static bool said = false;
    if (!said) {
      said = true;
      hal::logf(pal::kLogInfo, "POWER",
                "the chip sleeps on its own: the waits of the turn are spent asleep, and the pany is shut for everything else");
    }
  }
  return ok;
#else
  // unused
  (void)min_mhz;
  (void)max_mhz;
  return false;
#endif
}

// **El sostre, agafat i deixat** (0.190.175): the lock of `ESP_PM_CPU_FREQ_MAX` is what makes the chip run at the top of the range, and
// it counts its takes —the old `hold_cpu` window is this counter and nothing else—. The lock is made here the first time so that a
// board that never needs the top does not pay for it (docs/50, docs/60).
bool Esp32Power::hold_cpu_top(bool on) {
#if defined(CONFIG_PM_ENABLE)
  if (top_lock_ == nullptr) {
    esp_pm_lock_handle_t lock = nullptr;
    if (esp_pm_lock_create(ESP_PM_CPU_FREQ_MAX, 0, "lunok", &lock) != ESP_OK) return false;
    top_lock_ = lock;
  }
  esp_pm_lock_handle_t lock = static_cast<esp_pm_lock_handle_t>(top_lock_);
  if (on) {
    if (esp_pm_lock_acquire(lock) != ESP_OK) return false;
    top_taken_ = true;
    return true;
  }
  if (!top_taken_) return true;
  if (esp_pm_lock_release(lock) != ESP_OK) return false;
  top_taken_ = false;
  return true;
#else
  (void)on;
  return false;
#endif
}

// **The long latch of the sleep** (0.190.184): the same shape as `hold_cpu_top` — a lock created the first time it is needed, so a board that
// never opens a console pays nothing for it. `ESP_PM_NO_LIGHT_SLEEP` is counted by the IDF itself, so two things can have it
// at once and the chip only sleeps when it goes down to zero (docs/50, docs/60).
bool Esp32Power::hold_no_light_sleep(bool on) {
#if defined(CONFIG_PM_ENABLE)
  if (sleep_lock_ == nullptr) {
    if (!on) return true;
    esp_pm_lock_handle_t lock = nullptr;
    if (esp_pm_lock_create(ESP_PM_NO_LIGHT_SLEEP, 0, "lunok-console", &lock) != ESP_OK) return false;
    sleep_lock_ = lock;
  }
  esp_pm_lock_handle_t lock = static_cast<esp_pm_lock_handle_t>(sleep_lock_);
  if (on) {
    if (sleep_taken_) return true;
    if (esp_pm_lock_acquire(lock) != ESP_OK) return false;
    sleep_taken_ = true;
    return true;
  }
  if (!sleep_taken_) return true;
  if (esp_pm_lock_release(lock) != ESP_OK) return false;
  sleep_taken_ = false;
  return true;
#else
  (void)on;
  return false;
#endif
}

}  // namespace hal
