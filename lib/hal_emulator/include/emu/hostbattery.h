// **The battery of the machine this emulator runs on**, which is a battery the board does not have
// (docs/85).
//
// The Paper carries a cell of 1150 mAh at 3,7 V and reads it as millivolts behind a divider on GPIO35;
// a laptop carries whatever it carries and the kernel tells a percentage. What is lent is the
// **percentage and not the voltage**: 63 % of a laptop is 63 % of the Paper's cell, which on that curve
// is 3 847 mV, and it is the curve of `hal/battery.h` that says so (docs/50, docs/85).
#ifndef LUNOK_EMU_HOSTBATTERY_H
#define LUNOK_EMU_HOSTBATTERY_H

namespace emu {

struct HostBattery {
  bool present = false;   // the machine has a battery and it says where it is
  int percent = 0;        // what it says it has left, 0 to 100
  bool on_cable = false;  // it is charging or full, as far as the kernel knows
};

// **The battery of the phone this emulator is running on** (26/12/2026): the Android band reads it
// from the device (`BatteryManager`) and hands it over here, and it is the cell of the
// `android-device` model —the real one: what is left, the cable, what goes in or out of it and its
// temperature (docs/85). The other bands never fill it in and answer the empty one.
struct DeviceBattery {
  bool present = false;
  bool charging = false;  // filling right now
  bool full = false;      // the charger stopped at the top
  bool on_cable = false;  // there is something plugged in
  // **What kind of supply it is**: the value of `BatteryManager.EXTRA_PLUGGED` —1 is AC, 2 is USB,
  // 4 is a wireless charger and 8 a dock—, so the board can say which cable it has instead of
  // guessing one (26/12/2026, docs/85).
  int plugged = 0;
  int percent = 0;        // what is left, 0 to 100
  int mv = 0;             // the voltage the device says, 0 when it does not
  int ma = 0;             // the current, negative while the cell feeds the device
  bool current_known = false;  // the device answered the current and it is not a zero by default
  int temp_c10 = 0;       // tenths of a degree Celsius, 0 when unknown
};

// **The speed the phone's processor is really at** (26/12/2026), in MHz, read from the first core's
// own file and answered instead of the gear of the model: Android's governor is the one that rules
// and a board cannot ask it for another. Zero when it cannot be read.
int device_cpu_mhz();

// The last reading the device gave (the Java side writes it on every change of the battery) and
// the one the HAL reads when the model asks for its cell.
void set_device_battery(const DeviceBattery& battery);
DeviceBattery device_battery();

// The battery of this machine, from `/sys/class/power_supply`: the first entry of the kernel's own list
// that says it is a battery and has a percentage.
HostBattery host_battery();

// **The same read from a directory of files**, so a test can be a laptop with a battery of its own and
// the reading is proof without one (docs/85).
HostBattery host_battery_in(const char* dir);

// Where the cell of a board that has a gauge starts when the run typed no voltage: the nominal charge of a
// cell that has been on a shelf, which is the 3 700 mV row of the curve of `hal/battery.h`. An emulator on a
// desk is still a Paper, and a Paper with no battery at all is a board nobody can buy (docs/85).
const int kNominalCellPct = 42;

// **What the board reads when no run typed a voltage**: the charge of this machine through the curve of the
// board's cell, or the nominal charge of the cell when there is no battery to lend. It is a function of its
// own so that a test can be a laptop, and a laptop with no battery, without a command line (docs/85).
int lent_cell_mv(const HostBattery& host);

}  // namespace emu

#endif  // LUNOK_EMU_HOSTBATTERY_H
