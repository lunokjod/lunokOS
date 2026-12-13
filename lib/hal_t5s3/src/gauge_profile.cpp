// **The profile of the coulomb counter, set the way the manufacturer sets it** (0.192.14, the owner: *«The battery never charges to 100%, why?»*,
// and after seeing what the chip said: *«the cell says 0 mA, 1136 of 3000 mAh of 3000»* on a cell of **1500**).
//
// The BQ27220 guesses nothing: its `StateOfCharge()` comes from a battery model —the CEDV curve— that lives in its *data memory* and that somebody has to
// write there. The board came out of the factory with a model of **3000 mAh** on a cell of 1500, so the number the bar shows is
// half of what it is: 1136 mAh real over a «full» of 3000 are the 38 % the owner saw with the cell at 4158 mV.
//
// The manufacturer's factory firmware writes it there (`lib/BQ27220/bq27220_data_memory.c` of its repository) and this file is **that profile,
// figure by figure**: design and full capacity 1500 mAh, EMF 3743, C0/R0/T0/R1 149/867/4030/316, TC 9, C1 0, the eleven `StartDOD` and the three
// `EDV`, the dead band of the current at 1 and the rest current at 1 mA, with its `GaugingConfig` and the two `OperationConfig`.
//
// **The sequence is the one of its `BQ27220::init()`**: check the chip number, open the latch (unseal), compare what is there with the profile, and
// **only if it does not match** reset the gauge, ask for full access, enter configuration mode, write the parameters, leave it
// by resetting and close the latch again. If it is already there, nothing is written: that is what saves the EEPROM of the chip on every start (docs/50, docs/95).
#include "t5s3/gauge.h"

#include <cstring>

#include "hal/log.h"

#include <freertos/FreeRTOS.h>
#include <freertos/task.h>

namespace hal {
namespace {

const uint8_t kGaugeAddress = 0x55;
// The control register and the subcommands this file uses (SLUUBE7, and the manufacturer's `bq27220_def.h`).
const uint8_t kControl = 0x00;
const uint8_t kOperationStatus = 0x3A;
const uint8_t kSelectSubclass = 0x3E;
const uint8_t kMacData = 0x40;
const uint8_t kMacDataSum = 0x60;
const uint8_t kMacDataLen = 0x61;
const uint16_t kDeviceNumber = 0x0001;
const uint16_t kReset = 0x0041;
const uint16_t kSealed = 0x0030;
const uint16_t kEnterConfigUpdate = 0x0090;
const uint16_t kExitConfigUpdateReinit = 0x0091;
const uint16_t kUnsealKey1 = 0x0414;
const uint16_t kUnsealKey2 = 0x3672;
const uint16_t kFullAccessKey = 0xFFFF;
const uint16_t kTheChip = 0x0220;  // the device number of a BQ27220
// The timings of the manufacturer's driver, which are the ones of bqStudio: the pause between the two keys, the one after choosing a subclass, the one
// after writing a parameter and the one after writing its CRC (docs/95).
const uint32_t kMagicDelayMs = 5;
// The two keys of the latch, as close together as the bus allows.
const uint32_t kKeyGapMs = 2;
const uint32_t kSelectDelayMs = 1;
// **The chip number wants fifteen milliseconds, and the manufacturer's driver says so**: *«Enterprise wait (MAC read fails if less than 500us), bqstudio
// uses ~15ms»*. With a single try and one millisecond, the board answered `0x0000` and the profile was not written to it (found on the serial port,
// 25/11) (docs/95).
const uint32_t kDeviceNumberDelayMs = 15;
const uint8_t kDeviceNumberTries = 3;
const uint32_t kWriteDelayMs = 1;
const uint32_t kConfigDelayMs = 10;
// **Configuration mode does not arrive in forty milliseconds**: the manufacturer's driver waits for it up to **two seconds**
// (`BQ27220_TIMEOUT_COMMON_US` = 2 000 000 with turns of one millisecond), and on 25/11 ours waited forty turns and said it was not
// there. It is the same number it uses for the reset (docs/50, docs/95).
const int kConfigUpdateTries = 2000;
const int kInitCompleteTries = 2000;

// **The profile, as the manufacturer has it written** (`bq27220_data_memory.c`): address of the data memory, value and size in bytes. The values of two
// bytes go **big-endian** on the wire, which is how the chip asks for them (docs/95).
struct Setting {
  uint16_t address;
  uint16_t value;
  uint8_t size;
};

const Setting kMakerProfile[] = {
    {0x929B, 0x0D31, 2},  // GaugingConfig: CCT, SC, FIXED_EDV0, FCC_LIM, FC_FOR_VDQ, IGNORE_SD
    {0x9206, 0x0C8C, 2},  // OperationConfigA
    {0x9208, 0x004C, 1},  // OperationConfigB
    {0x929D, 1500, 2},    // FullChargeCapacity, mAh
    {0x929F, 1500, 2},    // DesignCapacity, mAh
    {0x92A3, 3743, 2},    // EMF
    {0x92A9, 149, 2},     // C0
    {0x92AB, 867, 2},     // R0
    {0x92AD, 4030, 2},    // T0
    {0x92AF, 316, 2},     // R1
    {0x92B1, 9, 1},       // TC
    {0x92B2, 0, 1},       // C1
    {0x92BD, 4173, 2},    // StartDOD0
    {0x92BF, 4043, 2},    // StartDOD10
    {0x92C1, 3925, 2},    // StartDOD20
    {0x92C3, 3821, 2},    // StartDOD30
    {0x92C5, 3725, 2},    // StartDOD40
    {0x92C7, 3665, 2},    // StartDOD50
    {0x92C9, 3619, 2},    // StartDOD60
    {0x92CB, 3585, 2},    // StartDOD70
    {0x92CD, 3515, 2},    // StartDOD80
    {0x92CF, 3439, 2},    // StartDOD90
    {0x92D1, 2713, 2},    // StartDOD100
    {0x92B4, 3031, 2},    // EDV0
    {0x92B7, 3385, 2},    // EDV1
    {0x92BA, 3501, 2},    // EDV2
    {0x91DE, 1, 1},       // CurrentDeadband
    {0x9217, 1, 2},       // PowerSleepCurrent, mA
};
const uint8_t kProfileCount = static_cast<uint8_t>(sizeof(kMakerProfile) / sizeof(kMakerProfile[0]));

// **The gauge sleeps and the first one that talks to it can lose it** (0.190.31): the chip comes out of its rest when it sees activity on the bus, so the
// first transaction is the one that can be on the way. A register that is always there is read —the voltage— a few times before
// asking it for anything from internal memory (docs/50, docs/95).
bool wake_the_gauge(II2c* bus) {
  uint8_t raw[2] = {0, 0};
  for (uint8_t attempt = 0; attempt < kDeviceNumberTries; ++attempt) {
    if (bus->read(kGaugeAddress, 0x08, raw, sizeof(raw))) {
      const uint16_t mv = static_cast<uint16_t>(raw[0] | (raw[1] << 8));
      if (mv > 1000 && mv < 5000) return true;
    }
    vTaskDelay(pdMS_TO_TICKS(kSelectDelayMs));
  }
  return false;
}

bool write_a_command(II2c* bus, uint16_t command) {
  const uint8_t bytes[2] = {static_cast<uint8_t>(command & 0xFF), static_cast<uint8_t>(command >> 8)};
  return bus->write(kGaugeAddress, bytes, sizeof(bytes));
}

uint16_t the_status(II2c* bus) {
  uint8_t raw[2] = {0, 0};
  if (!bus->read(kGaugeAddress, kOperationStatus, raw, sizeof(raw))) return 0xFFFF;
  return static_cast<uint16_t>(raw[0] | (raw[1] << 8));
}

// **The three latches** (SLUUBE7): bits 2:1 of the state, `11` closed, `10` open and `01` full access. An `0xFFFF` means that the register has not
// answered and it is not mistaken for any of the three.
enum : uint8_t { kSealedState = 3, kUnsealedState = 2, kFullAccessState = 1 };

uint8_t the_lock(II2c* bus) {
  const uint16_t status = the_status(bus);
  if (status == 0xFFFF) return 0xFF;
  return static_cast<uint8_t>((status >> 1) & 0x03);
}

bool wait_for_the_flag(II2c* bus, uint16_t flag, int tries) {
  for (int i = 0; i < tries; ++i) {
    const uint16_t status = the_status(bus);
    if (status != 0xFFFF && (status & flag) != 0) return true;
    vTaskDelay(pdMS_TO_TICKS(kSelectDelayMs));
  }
  return false;
}

// **Reading a parameter of the data memory**: the subclass is chosen (the address of the data memory, two bytes little-endian, behind the register
// `0x3E`) and the bytes of the MAC block are read.
bool read_a_setting(II2c* bus, uint16_t address, uint8_t* out, uint8_t size) {
  const uint8_t which[3] = {kSelectSubclass, static_cast<uint8_t>(address & 0xFF),
                            static_cast<uint8_t>(address >> 8)};
  if (!bus->write(kGaugeAddress, which, sizeof(which))) return false;
  vTaskDelay(pdMS_TO_TICKS(kSelectDelayMs));
  return bus->read(kGaugeAddress, kMacData, out, size);
}

// **Writing a parameter**: the block, the checksum at `0x60` and the length at `0x61`, which is what the chip expects after every write
// (the manufacturer's driver does exactly this and the sum is `0xFF` minus the sum of the address and the data).
bool write_a_setting(II2c* bus, const Setting& one) {
  uint8_t block[5] = {0, 0, 0, 0, 0};
  block[0] = static_cast<uint8_t>(one.address & 0xFF);
  block[1] = static_cast<uint8_t>(one.address >> 8);
  if (one.size == 1) {
    block[2] = static_cast<uint8_t>(one.value & 0xFF);
  } else {
    block[2] = static_cast<uint8_t>(one.value >> 8);
    block[3] = static_cast<uint8_t>(one.value & 0xFF);
  }
  const size_t in_the_block = static_cast<size_t>(one.size) + 2;
  uint8_t frame[6] = {kSelectSubclass, 0, 0, 0, 0, 0};
  memcpy(frame + 1, block, in_the_block);
  if (!bus->write(kGaugeAddress, frame, in_the_block + 1)) return false;
  vTaskDelay(pdMS_TO_TICKS(kWriteDelayMs));
  uint8_t sum = 0;
  for (size_t i = 0; i < in_the_block; ++i) sum = static_cast<uint8_t>(sum + block[i]);
  // The sum at `0x60`, the length at `0x61` and the block behind: register + `2 + size` bytes, which is the frame of the manufacturer's driver.
  const uint8_t sum_frame[5] = {kMacDataSum, static_cast<uint8_t>(0xFF - sum), static_cast<uint8_t>(in_the_block + 2),
                                block[2], block[3]};
  if (!bus->write(kGaugeAddress, sum_frame, static_cast<size_t>(one.size) + 3)) return false;
  vTaskDelay(pdMS_TO_TICKS(kConfigDelayMs));
  return true;
}

// **The profile is there or it is not**: every parameter is read and compared. One that does not answer is a «no», because what could not be read is not
// pot donar per bo.
// `say` says which parameter did not take the value, which is what is missing to close it.
bool the_profile_is_there(II2c* bus, uint8_t& first_wrong, uint8_t& wrong, bool say) {
  first_wrong = 0xFF;
  wrong = 0;
  for (uint8_t i = 0; i < kProfileCount; ++i) {
    const Setting& one = kMakerProfile[i];
    uint8_t got[2] = {0, 0};
    uint16_t value = 0xFFFF;
    if (read_a_setting(bus, one.address, got, one.size)) {
      value = (one.size == 1) ? got[0] : static_cast<uint16_t>((got[0] << 8) | got[1]);
    }
    if (value != one.value) {
      ++wrong;
      if (first_wrong == 0xFF) first_wrong = i;
      if (say && wrong <= 6) {
        logf(pal::kLogWarn, "GAUGE", "0x%04x is 0x%04x and the maker says 0x%04x", one.address, value, one.value);
      }
    }
  }
  return wrong == 0;
}

}  // namespace

bool T5Gauge::write_the_maker_profile() {
  if (bus_ == nullptr) return false;
  // **The chip number, first**: writing a profile to a chip that is not this one is worse than writing none. And the chip has to be woken
  // before asking it, or the first question is lost and the answer is an `0x0000` that means nothing (25/11, on the serial port).
  if (!wake_the_gauge(bus_)) {
    logf(pal::kLogWarn, "GAUGE", "the gauge did not answer even its voltage: its profile is not touched");
    return false;
  }
  // **The state of the chip, said before anything**: the operation register (0x3A) and the latch (bits 2:1) are half of the diagnosis when the chip number
  // does not arrive, and a line that says them is worth more than three blind tries (0.192.17, the board of 25/11 answered `0x0000` three times).
  const uint16_t status = the_status(bus_);
  logf(pal::kLogInfo, "GAUGE", "the gauge's operation status is 0x%04x and its lock is %u", status,
       static_cast<unsigned>(the_lock(bus_)));
  // The two keys, with three tries: the first write to the chip can fail and must not leave the latch closed for ever.
  bool was_locked = false;
  for (uint8_t attempt = 0; attempt < 3 && the_lock(bus_) == kSealedState; ++attempt) {
    was_locked = true;
    write_a_command(bus_, kUnsealKey1);
    vTaskDelay(pdMS_TO_TICKS(kKeyGapMs));
    write_a_command(bus_, kUnsealKey2);
    vTaskDelay(pdMS_TO_TICKS(kMagicDelayMs));
  }
  if (the_lock(bus_) == kSealedState) {
    logf(pal::kLogInfo, "GAUGE", "the gauge's lock did not open: its profile is not read and nothing is written");
    return false;
  }
  // **La prova d'identitat que sí que funciona: la memòria de dades del propi xip** (0.192.18). El número de dispositiu d'aquest gauge no
  // ever arrives —three tries, fifteen milliseconds and the latch open, and always `0x0000`—, but the *data memory* does: the **design
  // capacity** is asked for (`0x929F`) and, if it is a number of mAh of a cell (from 100 to 20 000), this chip is a real counter and its profile can
  // be written. A read that does not arrive or a zero is a chip that is not what we believe, and then it is not touched (docs/50, docs/95).
  uint8_t design[2] = {0, 0};
  const bool design_read = read_a_setting(bus_, 0x929F, design, sizeof(design));
  const uint16_t design_mah = static_cast<uint16_t>((design[0] << 8) | design[1]);
  if (!design_read || design_mah < 100 || design_mah > 20000) {
    // **And the device number, as information**: it is asked once and what it answered is said, because it is what the manufacturer looks at and
    // the log has to be able to explain why it has not been used here (docs/85, docs/95).
    write_a_command(bus_, kDeviceNumber);
    vTaskDelay(pdMS_TO_TICKS(kDeviceNumberDelayMs));
    uint8_t id[2] = {0, 0};
    bus_->read(kGaugeAddress, kMacData, id, sizeof(id));
    logf(pal::kLogWarn, "GAUGE",
         "the gauge's data memory does not answer (design capacity %u mAh, the device number 0x%04x): its profile is not touched",
         static_cast<unsigned>(design_mah), static_cast<unsigned>(id[0] | (id[1] << 8)));
    if (was_locked) {
      write_a_command(bus_, kSealed);
      vTaskDelay(pdMS_TO_TICKS(kMagicDelayMs));
    }
    return false;
  }
  logf(pal::kLogInfo, "GAUGE", "the gauge's data memory answers: %u mAh of design capacity",
       static_cast<unsigned>(design_mah));
  // **And if the profile is already there, nothing is written to it**: the comparison is what saves the EEPROM of the chip on every start.
  uint8_t first = 0xFF;
  uint8_t wrong = 0;
  if (the_profile_is_there(bus_, first, wrong, /*say=*/false)) {
    if (was_locked) {
      write_a_command(bus_, kSealed);
      vTaskDelay(pdMS_TO_TICKS(kMagicDelayMs));
    }
    logf(pal::kLogInfo, "GAUGE", "the gauge already has the maker's profile: 1500 mAh, nothing written");
    return true;
  }
  logf(pal::kLogWarn, "GAUGE",
       "%u of %u setting(s) of the gauge are not the maker's (the first is 0x%04x): it is reset and written", wrong,
       static_cast<unsigned>(kProfileCount), kMakerProfile[first].address);
  // **Reset the gauge and ask for full access**, which is what the manufacturer does before writing the data memory.
  if (!write_a_command(bus_, kReset)) return false;
  vTaskDelay(pdMS_TO_TICKS(kMagicDelayMs));
  if (!wait_for_the_flag(bus_, 0x0020, kInitCompleteTries)) {  // INITCOMP, bit 5 of the operation state
    logf(pal::kLogWarn, "GAUGE", "the gauge did not finish its reset: nothing is written");
    return false;
  }
  // **A reset closes the latch again, so it is opened again**: what is opened once cannot be taken for open after a restart.
  if (the_lock(bus_) == kSealedState) {
    write_a_command(bus_, kUnsealKey1);
    vTaskDelay(pdMS_TO_TICKS(kMagicDelayMs));
    write_a_command(bus_, kUnsealKey2);
    vTaskDelay(pdMS_TO_TICKS(kMagicDelayMs));
  }
  write_a_command(bus_, kFullAccessKey);
  vTaskDelay(pdMS_TO_TICKS(kMagicDelayMs));
  write_a_command(bus_, kFullAccessKey);
  vTaskDelay(pdMS_TO_TICKS(kMagicDelayMs));
  if (the_lock(bus_) == kSealedState) {
    logf(pal::kLogWarn, "GAUGE", "the gauge did not give full access: nothing is written");
    return false;
  }
  // The two commands of configuration mode go through the pointer of the data memory: on this chip the control register does not take them.
  bool in_the_configured_mode = false;
  {
    const uint8_t which[3] = {kSelectSubclass, static_cast<uint8_t>(kEnterConfigUpdate & 0xFF),
                              static_cast<uint8_t>(kEnterConfigUpdate >> 8)};
    if (bus_->write(kGaugeAddress, which, sizeof(which))) {
      in_the_configured_mode = wait_for_the_flag(bus_, 0x0400, kConfigUpdateTries);
    }
  }
  if (!in_the_configured_mode) {
    logf(pal::kLogWarn, "GAUGE", "the gauge did not enter its configuration mode (status 0x%04x): nothing is written",
         the_status(bus_));
    return false;
  }
  logf(pal::kLogInfo, "GAUGE", "the gauge is in its configuration mode");
  // Every parameter is checked after writing it and a second try is made if it has not been taken.
  bool ok = true;
  for (uint8_t i = 0; i < kProfileCount; ++i) {
    const Setting& one = kMakerProfile[i];
    uint16_t value = 0xFFFF;
    bool wrote = false;
    for (uint8_t attempt = 0; attempt < 2; ++attempt) {
      wrote = write_a_setting(bus_, one);
      uint8_t got[2] = {0, 0};
      if (read_a_setting(bus_, one.address, got, one.size)) {
        value = (one.size == 1) ? got[0] : static_cast<uint16_t>((got[0] << 8) | got[1]);
      }
      if (wrote && value == one.value) break;
    }
    if (!wrote || value != one.value) {
      ok = false;
      logf(pal::kLogWarn, "GAUGE", "0x%04x stays at 0x%04x and the maker says 0x%04x", one.address, value, one.value);
    }
  }
  // Leave by resetting, through the same pointer: it is what makes the gauge re-read the model it has just received.
  {
    const uint8_t which[3] = {kSelectSubclass, static_cast<uint8_t>(kExitConfigUpdateReinit & 0xFF),
                              static_cast<uint8_t>(kExitConfigUpdateReinit >> 8)};
    ok = bus_->write(kGaugeAddress, which, sizeof(which)) && ok;
  }
  vTaskDelay(pdMS_TO_TICKS(kMagicDelayMs));
  // The latch is closed again as best it can: if the control register does not take it, the gauge stays open, which is not a running problem.
  write_a_command(bus_, kSealed);
  vTaskDelay(pdMS_TO_TICKS(kMagicDelayMs));
  // **What the chip itself has left said**, comparing again: a write that has not been taken has to be seen here and not a month from now.
  if (!write_a_command(bus_, kUnsealKey1)) return false;
  vTaskDelay(pdMS_TO_TICKS(kMagicDelayMs));
  write_a_command(bus_, kUnsealKey2);
  vTaskDelay(pdMS_TO_TICKS(kMagicDelayMs));
  uint8_t still = 0;
  const bool there = the_profile_is_there(bus_, first, still, /*say=*/true);
  write_a_command(bus_, kSealed);
  vTaskDelay(pdMS_TO_TICKS(kMagicDelayMs));
  if (there) {
    logf(pal::kLogInfo, "GAUGE",
         "the gauge took the maker's profile: 1500 mAh of design and full, and the CEDV curve of this cell");
  } else {
    logf(pal::kLogWarn, "GAUGE", "the gauge did not take the maker's profile: %u setting(s) are still its own",
         static_cast<unsigned>(still));
  }
  return there && ok;
}

}  // namespace hal
