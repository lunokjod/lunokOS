// The gauge of the T5 E-Paper S3 Pro: a BQ27220 that counts and a BQ25896 that charges (docs/50).
#include "t5s3/gauge.h"

#include <cstring>

#include "hal/log.h"

#include <freertos/FreeRTOS.h>
#include <freertos/task.h>

namespace hal {
namespace {

// **The two addresses and the three commands of this chip** (BQ27220, SLUUBE7): `Voltage()` at 0x08 and
// `StateOfCharge()` at 0x2C, both of two bytes and the first one the lowest —little endian, like
// the whole family—, and a command byte that stays in the chip's register between reads.
const uint8_t kGaugeAddress = 0x55;
const uint8_t kVoltage = 0x08;
const uint8_t kStateOfCharge = 0x2C;
// **The manufacturer's map, read from its own file and not deduced** (0.190.155, the owner: *«The addresses 0x0C/0x0E/0x10 I have
// deduced them from the chip's map <- check the manufacturer's examples»*). `lib/BQ27220/bq27220_def.h` of the board's repository says
// `CommandCurrent 0x0C`, `CommandRemainingCapacity 0x10` and `CommandFullChargeCapacity 0x12`, so **the capacities are not
// where I put them**: the map jumps from the current (0x0C, two bytes) straight to the charge that is left, and the 0x0E I had
// supposed does not exist. The units are the ones its example prints: mA with sign, mAh and mAh (docs/50, docs/95).
const uint8_t kCurrent = 0x0C;
const uint8_t kRemainingCapacity = 0x10;
const uint8_t kFullChargeCapacity = 0x12;
// **And the four that say how the cell is** (0.190.156, the same `bq27220_def.h` of the manufacturer): `Temperature()` at 0x06
// —**tenths of kelvin**, which is what its example prints with `getTemperature() / 10.0`—, `CycleCount()` at 0x2A,
// `StateOfHealth()` at 0x2E and `DesignCapacity()` at 0x3C, which is what the cell was when new and against which the health is read.
// **The state register of the battery** (0.192.16): `BatteryStatus` at `0x0A`, with bit 9 `FC` («full-charged is detected») and bit 6
// `TCA` («terminate charge alarm»), which is the counter's word on whether the cell is full. The map is the one of the manufacturer's `bq27220.h`.
const uint8_t kBatteryStatus = 0x0A;
const uint16_t kFullCharged = 1u << 9;
const uint16_t kTerminateChargeAlarm = 1u << 6;
const uint8_t kTemperature = 0x06;
const uint8_t kCycleCount = 0x2A;
const uint8_t kStateOfHealth = 0x2E;
const uint8_t kDesignCapacity = 0x3C;
// **Kelvin to centigrade, in tenths**: 273.15 K is zero, so 2731 is the offset of a tenth of a degree and the number the
// app shows is exact to the tenth the part measures (docs/50, docs/95).
const int kKelvinToCelsius10 = 2731;

// And the charger's one register: REG0B, where bits 4:3 are `CHRG_STAT` —00 not charging, 01
// pre-charge, 10 fast charge, 11 done— and bit 5 is `PG_STAT`, the power that is good (BQ25896,
// SLUSCQ1). What a person sees is the bolt: a cable that is feeding the cell.
const uint8_t kChargerAddress = 0x6B;
const uint8_t kChargerStatus = 0x0B;
// **The four measuring registers of the charger** (0.190.156, the manufacturer's `PowersBQ25896.tpp`): VSYS at REG0F, the thermistor at
// REG10, VBUS at REG11 and the charge current at REG12. The scales are its own too: 20 mV from 2.304 V, 0.465 % from 21,
// 100 mV from 2.6 V and 50 mA per step with the seven low bits (docs/50, docs/95).
const uint8_t kChargerVsys = 0x0F;
const uint8_t kChargerNtc = 0x10;
const uint8_t kChargerVbus = 0x11;
const uint8_t kChargerCurrent = 0x12;
// **And the register that switches the board off** (0.190.33): REG09 bit 5 is `BATFET_DIS`, the transistor between the cell and the
// board, and it is the maker's own way of switching this board off (`LilyGoT5_Shutdown` in its repository). It does
// nothing while the cable is in (docs/50).
const uint8_t kChargerControl = 0x09;
const uint8_t kBatteryFetDisable = 0x20;
// **The seven registers that configure the charge** (0.192.13, the `bq25896_init` of the manufacturer's factory firmware and
// `PowersBQ25896.tpp`): REG00 the input limit and the `ILIM` pin, REG02 the ADC, REG03 the system rail and the charge on, REG04 the
// fast charge current, REG05 the pre-charge one, REG06 the target voltage and REG07 the watchdog. The scales are its own and are
// written at the edge of every write (docs/50, docs/95).
const uint8_t kChargerInput = 0x00;
const uint8_t kChargerAdc = 0x02;
const uint8_t kChargerPowerPath = 0x03;
const uint8_t kChargerFastCurrent = 0x04;
const uint8_t kChargerPreCurrent = 0x05;
const uint8_t kChargerVoltage = 0x06;
const uint8_t kChargerWatchdog = 0x07;

// **The BQ27220 wakes up when it sees activity on the bus** (0.190.31, the log of 19/11): the gauge of this board answered
// `ESP_ERR_TIMEOUT` on a bus where the touch controller (0x5D) and the clock chip (0x51) answered at once, and the
// datasheet's own answer to that is that the chip leaves SHUTDOWN when something talks to it —the first transaction is
// the one it can lose—. So a read that fails is asked again a couple of times with a few milliseconds between, and that
// is not a blind loop: it is the wake the chip describes (docs/50).
const uint8_t kTries = 3;
const uint32_t kWaitMs = 3;

bool read_with_a_wake(II2c* bus, uint8_t command, uint8_t* out, size_t len) {
  for (uint8_t attempt = 0; attempt < kTries; ++attempt) {
    if (bus->read(kGaugeAddress, command, out, len)) return true;
    vTaskDelay(pdMS_TO_TICKS(kWaitMs));
  }
  return false;
}

// **There is input, said by the state and not by a measurement** (1.0.3, the owner: *«The disconnection of the USB is not reflected in the bar of the
// T5S3 Pro, which always shows the USB icon in the bar of the top system»*): `VBUS_STAT` is field 7:5 of REG0B —000 means
// no input, 001 a USB host, 010 an adapter and 011 OTG, which is the chip feeding the port and not receiving from it—, and it is **a state**:
// it falls on its own when the cable leaves. Bit 7 of REG11 (`VBUS_GD`) lives in the measuring register of VBUS, and those registers **stay with
// the last conversion** when the input disappears —the same file says so of the current—, so the mark of the port lit up with the
// first cable and never went out. It is the field that `charger()` already translates and the one the manufacturer filters by (docs/50, docs/95).
bool has_input(uint8_t status) {
  const uint8_t bus = static_cast<uint8_t>((status >> 5) & 0x07);
  // **Only two values are an input** (1.0.3): 001 a USB host and 010 an adapter. 000 is no input, 011 OTG and the rest
  // (100 to 111) is no state of the chip — and a bus that returns 0xFF, which is what a wire with nobody at the other end does, falls here and
  // is not mistaken for a cable (docs/50, docs/95).
  return bus == 1 || bus == 2;
}

uint16_t little_endian(const uint8_t* bytes, size_t len) {
  uint16_t value = 0;
  for (size_t i = 0; i < len && i < 2; ++i) value = static_cast<uint16_t>(value | (bytes[i] << (8 * i)));
  return value;
}

}  // namespace

// **The charger, set the way the manufacturer sets it** (0.192.13): the numbers are the ones of its factory firmware and the register
// arithmetic is the one of its own driver (`PowersBQ25896.tpp`), **except one defect of its driver that we do not copy**: its
// `setSysPowerDownVoltage` shifts the whole register one bit to the left and ends up turning OTG on; here the field of the system rail is
// touched in its place (bits 3:1). Every write is read-modify-write, because the register carries other bits that are not ours (docs/50).
//
// **Why this makes the cell reach 100 %**: with the series value the input limit is **500 mA** and the `ILIM` pin rules over the
// charge current, so the constant voltage phase drags on and the current drop that the coulomb counter needs to
// declare the cell full never arrives; with the manufacturer's numbers (3250 mA of input, 1024 mA of charge, 4208 mV target) the
// charge ends as it has to end and the percentage of the BQ27220 goes up to 100 (docs/50, docs/95).
bool T5Gauge::set_the_charger_as_the_maker_does() {
  if (bus_ == nullptr) return false;
  bool ok = true;
  uint8_t value = 0;
  // REG00: `EN_ILIM` off (bit 6) and the input limit at 3250 mA —50 mA per step from 100 mA—, which is the ceiling of the chip and what the
  // manufacturer sets (docs/95).
  if (bus_->read(kChargerAddress, kChargerInput, &value, 1)) {
    uint8_t next = static_cast<uint8_t>(value & 0xC0);
    next = static_cast<uint8_t>(next | ((3250 - 100) / 50));
    const uint8_t write_in[2] = {kChargerInput, static_cast<uint8_t>(next & 0xBF)};
    ok = bus_->write(kChargerAddress, write_in, sizeof(write_in)) && ok;
  } else {
    ok = false;
  }
  // REG02 bit 6: the ADC in continuous mode. Without it the measurements of VSYS, VBUS and IBAT are not updated and what is read is what
  // havia (el comentari del fabricant: *«To obtain voltage data, the ADC must be enabled first»*) (docs/95).
  if (bus_->read(kChargerAddress, kChargerAdc, &value, 1)) {
    const uint8_t write_in[2] = {kChargerAdc, static_cast<uint8_t>(value | 0x40)};
    ok = bus_->write(kChargerAddress, write_in, sizeof(write_in)) && ok;
  } else {
    ok = false;
  }
  // REG03: the system rail does not go below 3300 mV (bits 3:1, 100 mV per step from 3000) and the charge stays on (`CHG_CONFIG`, bit 4).
  if (bus_->read(kChargerAddress, kChargerPowerPath, &value, 1)) {
    uint8_t next = static_cast<uint8_t>(value & ~0x0E);
    next = static_cast<uint8_t>(next | (((3300 - 3000) / 100) << 1));
    next = static_cast<uint8_t>(next | 0x10);
    const uint8_t write_in[2] = {kChargerPowerPath, next};
    ok = bus_->write(kChargerAddress, write_in, sizeof(write_in)) && ok;
  } else {
    ok = false;
  }
  // REG04: the fast charge current, 64 mA per step, up to 1024 mA (bit 7 is the one of the temperature limitation and stays as it is).
  if (bus_->read(kChargerAddress, kChargerFastCurrent, &value, 1)) {
    const uint8_t next = static_cast<uint8_t>((value & 0x80) | (1024 / 64));
    const uint8_t write_in[2] = {kChargerFastCurrent, next};
    ok = bus_->write(kChargerAddress, write_in, sizeof(write_in)) && ok;
  } else {
    ok = false;
  }
  // REG05: the pre-charge, 64 mA per step from 64 mA, so the first rung (the one of least current) —what the manufacturer sets.
  if (bus_->read(kChargerAddress, kChargerPreCurrent, &value, 1)) {
    const uint8_t next = static_cast<uint8_t>((value & 0x0F) | (((64 - 64) / 64) << 4));
    const uint8_t write_in[2] = {kChargerPreCurrent, next};
    ok = bus_->write(kChargerAddress, write_in, sizeof(write_in)) && ok;
  } else {
    ok = false;
  }
  // REG06: the target voltage, 16 mV per step from 3840 mV, so **4208 mV** —the manufacturer's number and the one of this cell.
  if (bus_->read(kChargerAddress, kChargerVoltage, &value, 1)) {
    const uint8_t next = static_cast<uint8_t>((value & 0x03) | (((4208 - 3840) / 16) << 2));
    const uint8_t write_in[2] = {kChargerVoltage, next};
    ok = bus_->write(kChargerAddress, write_in, sizeof(write_in)) && ok;
  } else {
    ok = false;
  }
  // REG07 bits 5:4: the watchdog at zero, which is what its `init()` does before touching anything. With the watchdog armed and nobody to
  // pet it, the chip resets itself half way through a charge (docs/95).
  if (bus_->read(kChargerAddress, kChargerWatchdog, &value, 1)) {
    const uint8_t write_in[2] = {kChargerWatchdog, static_cast<uint8_t>(value & 0xCF)};
    ok = bus_->write(kChargerAddress, write_in, sizeof(write_in)) && ok;
  } else {
    ok = false;
  }
  if (ok) {
    logf(pal::kLogInfo, "GAUGE",
         "the charger is set as the maker sets it: input 3250 mA, charge 1024 mA, target 4208 mV, the ADC on and no watchdog");
  } else {
    logf(pal::kLogWarn, "GAUGE", "the charger did not take the maker's settings: a register of it did not answer");
  }
  return ok;
}

// **La temperatura de la cel·la, en graus sencers** (1.0.12): the same register the battery's detail reads —tenths of kelvin at
// 0x06— rounded to the degree, which is what the table of the waveform asks for. The range check is the detail's: a lithium cell
// answers between 220 and 350 K, and anything else is a register that answered something else (docs/50, docs/95).
bool T5Gauge::cell_celsius(int& celsius) {
  uint8_t raw[2] = {0, 0};
  if (!read_with_a_wake(bus_, kTemperature, raw, sizeof(raw))) return false;
  const int kelvin10 = static_cast<int>(little_endian(raw, sizeof(raw)));
  if (kelvin10 <= 2200 || kelvin10 >= 3500) return false;
  const int tenths = kelvin10 - kKelvinToCelsius10;
  celsius = (tenths < 0) ? ((tenths - 5) / 10) : ((tenths + 5) / 10);
  return true;
}

// **The cable, asked on its own** (0.190.272, fixed in 1.0.3): `VBUS_STAT` of REG0B and not bit 7 of REG11, because the first is
// a state and the second a measurement that stays with the last value. A read that does not arrive answers no: a board does not declare
// itself plugged in for a bus that keeps quiet (docs/50, docs/95).
bool T5Gauge::on_a_cable() const {
  if (bus_ == nullptr) return false;
  uint8_t status = 0;
  if (!bus_->read(kChargerAddress, kChargerStatus, &status, 1)) return false;
  return has_input(status);
}

bool T5Gauge::shut_down() {
  if (bus_ == nullptr) return false;
  // **Read, or, write**: the register has other bits in it and the maker's own example keeps them, so what
  // is turned is a single bit and the rest stays as it was (docs/50).
  uint8_t value = 0;
  if (!bus_->read(kChargerAddress, kChargerControl, &value, 1)) return false;
  const uint8_t off[2] = {kChargerControl, static_cast<uint8_t>(value | kBatteryFetDisable)};
  return bus_->write(kChargerAddress, off, sizeof(off));
}

bool T5Gauge::detail(IPower::BatteryDetail& out) {
  out = IPower::BatteryDetail{};
  if (bus_ == nullptr) return false;
  uint8_t raw[2] = {0, 0};
  bool any = false;

  // **The current, with sign** (0.190.155): the gauge counts coulombs, so the sign is the direction —positive while the
  // cell is charging and negative while it feeds the board— and it is the number that explains the slope of the chart. A value outside
  // eight amps is not a measurement: it is a bus that has answered something else (docs/50, docs/95).
  if (read_with_a_wake(bus_, kCurrent, raw, sizeof(raw))) {
    const int16_t ma = static_cast<int16_t>(little_endian(raw, sizeof(raw)));
    if (ma > -8000 && ma < 8000) {
      out.current_ma = static_cast<int>(ma);
      any = true;
    }
  }

  // **The capacities, and one validates the other**: the full one is the cell this board was sold with (a thousand-odd mAh) and the
  // remaining one can never be more than it; if they do not add up neither is given, because a number alone cannot be contradicted
  // (docs/50, docs/95).
  int full = IPower::kUnknown;
  int left = IPower::kUnknown;
  if (read_with_a_wake(bus_, kFullChargeCapacity, raw, sizeof(raw))) {
    const int mah = static_cast<int>(little_endian(raw, sizeof(raw)));
    if (mah >= 100 && mah <= 20000) full = mah;
  }
  if (read_with_a_wake(bus_, kRemainingCapacity, raw, sizeof(raw))) {
    const int mah = static_cast<int>(little_endian(raw, sizeof(raw)));
    if (mah >= 0 && mah <= 20000) left = mah;
  }
  if (full != IPower::kUnknown && left != IPower::kUnknown && left <= full) {
    out.full_mah = full;
    out.left_mah = left;
    any = true;
  }

  // **The cell as it is, not as it was** (0.190.156): the temperature in tenths of a degree Celsius, the health the gauge trusts,
  // the cycles it has counted and the capacity the cell was sold with. Each one with its range and independent: a cell that does not give
  // the health must not make the current be lost (docs/50, docs/95).
  uint8_t raw2[2] = {0, 0};
  if (read_with_a_wake(bus_, kTemperature, raw2, sizeof(raw2))) {
    const int kelvin10 = static_cast<int>(little_endian(raw2, sizeof(raw2)));
    // From 220 to 350 K is what a lithium cell may say; outside that it is a register that has answered something else.
    if (kelvin10 > 2200 && kelvin10 < 3500) {
      out.temp_c10 = kelvin10 - kKelvinToCelsius10;
      any = true;
    }
  }
  if (read_with_a_wake(bus_, kStateOfHealth, raw2, sizeof(raw2))) {
    const int pct = static_cast<int>(little_endian(raw2, sizeof(raw2)));
    if (pct > 0 && pct <= 100) {
      out.health = pct;
      any = true;
    }
  }
  if (read_with_a_wake(bus_, kCycleCount, raw2, sizeof(raw2))) {
    const int count = static_cast<int>(little_endian(raw2, sizeof(raw2)));
    if (count >= 0 && count < 10000) {
      out.cycles = count;
      any = true;
    }
  }
  if (read_with_a_wake(bus_, kDesignCapacity, raw2, sizeof(raw2))) {
    const int mah = static_cast<int>(little_endian(raw2, sizeof(raw2)));
    if (mah >= 100 && mah <= 20000) {
      out.design_mah = mah;
      any = true;
    }
  }

  // **And what the gauge says of the full one** (0.192.16): `FC` and `TCA` of `BatteryStatus`. It is what turns a «38 %» into a sentence: the counter
  // does not consider the cell full, and with 4159 mV that means what is off is its model (docs/50, docs/95).
  uint8_t state[2] = {0, 0};
  if (read_with_a_wake(bus_, kBatteryStatus, state, sizeof(state))) {
    const uint16_t bits = little_endian(state, sizeof(state));
    out.declared_full = (bits & kFullCharged) != 0;
    out.terminate_alarm = (bits & kTerminateChargeAlarm) != 0;
    any = true;
  }

  // **One line, once, so that a fire test can be done from the prompt** (0.190.155): the numbers of a gauge that has
  // never been read on this hardware are worth what a person can check them against, and the log is the place where they are seen beside
  // the voltage and the percentage that were already good (docs/50, docs/95).
  static bool said = false;
  if (!said && any) {
    said = true;
    logf(pal::kLogInfo, "GAUGE",
         "the cell says %d mA, %d of %d mAh of %d, %.1f C, health %d, %d cycles", out.current_ma, out.left_mah,
         out.full_mah, out.design_mah, static_cast<double>(out.temp_c10) / 10.0, out.health, out.cycles);
  }
  return any;
}

bool T5Gauge::charger(IPower::ChargerDetail& out) {
  out = IPower::ChargerDetail{};
  if (bus_ == nullptr) return false;
  bool any = false;

  // **The state in a single register** (0.190.156, `PowersBQ25896.tpp`): REG0B carries `BUS_STAT` in bits 7:5, `CHRG_STAT` in 4:3 and the
  // good supply in 2. The manufacturer translates them with the same tables that are here, and the words are its own (docs/50, docs/95).
  uint8_t status = 0;
  if (bus_->read(kChargerAddress, kChargerStatus, &status, 1)) {
    static const char* const kInputs[8] = {"no input", "USB host", "adapter", "OTG", "?", "?", "?", "?"};
    static const char* const kCharges[4] = {"not charging", "pre-charge", "fast", "done"};
    out.input = kInputs[(status >> 5) & 0x07];
    out.charge = kCharges[(status >> 3) & 0x03];
    out.power_good = (status & 0x04) != 0;
    any = true;
  }

  // **The current that goes into the cell**: REG12, seven bits and steps of 50 mA, and **zero when it is not charging** —the register
  // stays with the last value if the cable leaves, and the manufacturer filters it by the state just like this (docs/50, docs/95).
  uint8_t current = 0;
  if (bus_->read(kChargerAddress, kChargerCurrent, &current, 1)) {
    if (strcmp(out.charge, "not charging") == 0) {
      out.ichgr_ma = 0;  // the register keeps the last value; the state is the one that says nobody is charging
      any = true;
    } else {
      const int ma = (current & 0x7F) * 50;
      if (ma >= 0 && ma <= 6000) {
        out.ichgr_ma = ma;
        any = true;
      }
    }
  }

  // **And the two voltages the chip measures on its own**: VBUS at REG11 (the seven low bits are 100 mV from 2.6 V) and VSYS at REG0F (20 mV
  // from 2.304 V), which is the rail the board lives from when the cell cannot feed it. **What says whether there is a cable is the state and not
  // bit 7 of this measurement** (1.0.3): with no input, the register stays with the last conversion and the millivolts of a cable that is no
  // longer there would be read as if it were (docs/50, docs/95).
  uint8_t vbus = 0;
  if (bus_->read(kChargerAddress, kChargerVbus, &vbus, 1)) {
    if (has_input(status)) {
      out.vbus_mv = (vbus & 0x7F) * 100 + 2600;
      any = true;
    }
  }
  uint8_t vsys = 0;
  if (bus_->read(kChargerAddress, kChargerVsys, &vsys, 1)) {
    if ((vsys & 0x7F) != 0) {
      out.vsys_mv = (vsys & 0x7F) * 20 + 2304;
      any = true;
    }
  }

  // **The thermistor, in percentage of REGN and not in degrees**: the BQ25896 measures the NTC against its own rail, so what
  // comes out of it is a control number of the charger and not a temperature; the one of the cell is given by the BQ27220 (docs/95).
  uint8_t ntc = 0;
  if (bus_->read(kChargerAddress, kChargerNtc, &ntc, 1)) {
    if ((ntc & 0x7F) != 0) {
      out.ntc_pct = ((ntc & 0x7F) * 465) / 1000 + 21;
      any = true;
    }
  }
  return any;
}

bool T5Gauge::read(int& mv, int& pct, bool& charging) {
  if (bus_ == nullptr) return false;
  uint8_t raw[2] = {0, 0};
  if (!read_with_a_wake(bus_, kVoltage, raw, sizeof(raw))) return false;
  const uint16_t millivolts = little_endian(raw, sizeof(raw));
  // A number outside a single cell is not a measurement: under a volt is a gauge that is not there
  // and over five is a bus that answered something else (docs/50).
  if (millivolts < 1000 || millivolts > 5000) return false;
  if (!read_with_a_wake(bus_, kStateOfCharge, raw, sizeof(raw))) return false;
  const uint16_t percent = little_endian(raw, sizeof(raw));
  if (percent > 100) return false;
  mv = static_cast<int>(millivolts);
  pct = static_cast<int>(percent);
  // **I el cable**: a register that does not answer is «not charging» and not a failure —the cell's
  // two numbers are already a good answer, and a board on a cable that cannot be read is a board
  // whose bolt is missing, not a board without a battery (docs/50).
  charging = false;
  uint8_t status = 0;
  if (bus_->read(kChargerAddress, kChargerStatus, &status, 1)) {
    const uint8_t charge_state = static_cast<uint8_t>((status >> 3) & 0x03);
    // **And a cell that fills needs an input** (1.0.3): `CHRG_STAT` can stay with the last state the charger saw,
    // so the lightning of the figure stayed on with the cable out. What rules is that there is input and that the chip says it fills,
    // and neither of the two on its own (docs/50).
    charging = has_input(status) && (charge_state == 1 || charge_state == 2);
  }
  return true;
}

}  // namespace hal
