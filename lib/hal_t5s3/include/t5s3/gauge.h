// **The battery of this board is not a divider on an ADC** (docs/50): it is a **BQ27220** (0x55) that
// counts the coulombs and already knows the percentage, and a **BQ25896** (0x6B) that charges and says whether there is
// a cable. Neither of them is the one the Paper carries, so this file is what the board has and
// not what the chip has.
//
// The board is the LilyGO T5 E-Paper S3 Pro and the two chips are on the shared I2C bus of
// GPIO39/GPIO40, the same two wires as the clock chip and the touch controller (docs/50).
#ifndef LUNOK_T5S3_GAUGE_H
#define LUNOK_T5S3_GAUGE_H

#include <stdint.h>

#include "esp32/i2c.h"
#include "hal/hal.h"

namespace hal {

class T5Gauge {
 public:
  // `bus` may be nullptr: that is a board whose bus did not come up, and every answer here is then
  // false instead of a crash (docs/50).
  explicit T5Gauge(II2c* bus) : bus_(bus) {}

  // Millivolts of the cell, the percentage the gauge has counted and whether a cable is charging it.
  // **False is «this board cannot say»**, which is the honest answer of a gauge that does not reply:
  // zero volts and zero per cent are a board that is off, not one that cannot tell (docs/30, docs/50).
  bool read(int& mv, int& pct, bool& charging);

  // **What this gauge knows beyond that** (0.190.155): the BQ27220 counts coulombs, so it knows the current that is going in or
  // out of the cell and the capacity it has left. The maker's own example prints all three (`getCurrent`, `getRemainingCapacity`,
  // `getFullChargeCapacity`), so what is missing is not the chip but asking it. Every field that does not pass its range stays at
  // `kUnknown` instead of being passed off as a measurement (docs/50, docs/95).
  bool detail(IPower::BatteryDetail& out);

  // **The other chip of the battery** (0.190.156): the BQ25896 charges and is the one that knows whether a cable is in, what kind it is,
  // how much of it is going into the cell and what the system rail is doing. The map is the one of the manufacturer's driver
  // (`PowersBQ25896.tpp`: REG0B for the state, REG0F the VSYS, REG11 the VBUS and REG12 the current), not a deduction (docs/50, docs/95).
  bool charger(IPower::ChargerDetail& out);

  // **Cutting the current for real** (0.190.33, the manufacturer's code: `LilyGoT5_Shutdown`): the only way to switch this
  // board off is the charger's `BATFET_DIS` bit —register 9, bit 0x20—, which opens the field-effect transistor between
  // the cell and the board. **It only works on the battery**: with the cable in, the board stays up and the bit does
  // nothing (the maker's own note), so a board that is plugged in and says it is off is a board that has not been switched off
  // (docs/50).
  bool shut_down();

  // **The charger, set the way the manufacturer sets it** (0.192.13, the owner: *«The battery never charges to 100%, why?»*): the chip charges with
  // whatever it brought from the factory until somebody configures it, and the manufacturer does configure it in its factory firmware
  // (`examples/factory/main/main.cpp`, `bq25896_init`): input at 3250 mA (its comment says the series value is **500**), the `ILIM` pin
  // off (otherwise the charge current follows the pin and not the register), 4208 mV of target voltage, 1024 mA of fast charge, 64 mA of
  // pre-charge, the system rail at 3300 mV, the ADC on (without it there are no VSYS/VBUS/IBAT measurements) and the watchdog off. **That is
  // what makes a cell reach 100 %**: the constant voltage phase has to end with the current drop that the coulomb counter
  // necessita per declarar-la plena (docs/50, docs/95).
  bool set_the_charger_as_the_maker_does();

  // **And the battery model, which is the other half of the same problem** (0.192.14): the `StateOfCharge()` of the BQ27220 comes from a CEDV model
  // that lives in its *data memory*, and this board came out with a model of **3000 mAh** on a cell of **1500** — so the number that
  // the bar shows is half of what it is (the owner: *«the cell says 0 mA, 1136 of 3000 mAh of 3000»* on a cell at 4158 mV). This method
  // writes the profile of the manufacturer's factory firmware (`bq27220_data_memory.c`), with its sequence: chip number, open the latch,
  // compare, and **only if it does not match** reset, full access, configuration mode, write, exit by resetting and close the latch
  // (docs/50, docs/95).
  bool write_the_maker_profile();

  // **The temperature of the cell, in whole degrees** (1.0.12): `Temperature()` of the BQ27220 at 0x06, in tenths of kelvin, which is what
  // the manufacturer itself prints (`getTemperature() / 10.0` in its example and `ui_battery_27220_get_temperature()` in its
  // firmware). **It is the thermometer this board has** and the one the panel uses to choose the range of the waveform: the cell
  // sits on the board next to the glass, it is a number the chip tabulates, and it does not move with what the processor is doing —
  // which the die of the chip does—. It is a **proxy** and the docs say so; `panel temp <c>` has one set by hand (docs/50, docs/95).
  // False is a gauge that does not answer or a number outside what a lithium cell can say.
  bool cell_celsius(int& celsius);

  // **Whether there is a cable in** (0.190.272, fixed in 1.0.3): `VBUS_STAT` of REG0B —001 a USB host and 010 an adapter—, which
  // is **a state of the input** and falls on its own when the cable leaves. It is the question the manufacturer asks before switching anything off —its
  // `shutdown` example says it in so many words: *«The shutdown function can only be used when the battery is connected alone, and cannot be
  // shut down when connected to USB»*—. **False also means that it could not be asked**, so a board that does not answer is not
  // declara endollada (docs/50, docs/95).
  bool on_a_cable() const;

 private:
  II2c* bus_;
};

}  // namespace hal

#endif  // LUNOK_T5S3_GAUGE_H
