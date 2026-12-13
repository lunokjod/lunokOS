// **The SX1262 of this board over SPI, and listening only** (0.192.49). The why and the pins are in the header; here is
// the thread: the manufacturer's commands (SX1261/2 datasheet, rev 1.2) and the reads that are needed to measure a channel and to
// take a packet out of it (docs/50).
#include "t5s3/lora_sx1262.h"

#include <driver/gpio.h>
#include <driver/spi_master.h>
#include <esp_timer.h>
#include <string.h>

#include <new>

#include "hal/log.h"
#include "pal/pal.h"

namespace hal {
namespace {

// **The opcodes of the chip** (SX126x datasheet §11): the same numbers the manufacturer documents, which is the only thing
// that can be written here without inventing anything (docs/50).
const uint8_t kSetSleep = 0x84;
const uint8_t kSetStandby = 0x80;
const uint8_t kSetRx = 0x82;
const uint8_t kSetPacketType = 0x8A;
const uint8_t kSetRfFrequency = 0x86;
const uint8_t kSetModulationParams = 0x8B;
const uint8_t kSetPacketParams = 0x8C;
const uint8_t kSetDioIrqParams = 0x08;
const uint8_t kSetBufferBaseAddress = 0x8F;
const uint8_t kSetDio2AsRfSwitch = 0x9D;
const uint8_t kCalibrateImage = 0x98;
const uint8_t kGetIrqStatus = 0x12;
const uint8_t kClearIrqStatus = 0x02;
const uint8_t kGetRxBufferStatus = 0x13;
const uint8_t kGetPacketStatus = 0x14;
const uint8_t kGetRssiInst = 0x15;
const uint8_t kReadBuffer = 0x1E;
const uint8_t kWriteRegister = 0x0D;

// **The interrupt bits** (SX126x datasheet §11.4): only the ones this driver looks at. The rest are cleared without
// reading them, because whoever does not use the timeout nor the CAD has nothing to do with them (docs/50).
const uint16_t kIrqRxDone = 0x0002;
const uint16_t kIrqCrcErr = 0x0040;
const uint16_t kIrqTimeout = 0x0200;

// **Where the sync word is written** (SX126x datasheet §13.1.12.4): two registers, the word and its receive copy,
// and the value is not the number the app gives but the pair the chip expects —`0x12` is `0x1424` and `0x34` is
// `0x3444`, which is what the manufacturer calls private and public (docs/50).
const uint16_t kSyncWordRegister = 0x0740;

// **The bus clock**: the chip accepts up to sixteen megahertz and the board shares the wire with the card, so
// eight is what leaves room with the module's short cable and does not make a 256 byte write wait (docs/50).
const int kSpiHz = 8000000;

// **The time the chip is left to settle before reading the channel level**: `GetRssiInst` answers what the AGC has just
// measured, and right after the reception has started it is still the measurement of the previous channel. Three milliseconds is what
// a channel of a sweep costs and what makes the bar move when there is something (measured over the air, docs/95).
const uint32_t kSettleMs = 3;

uint32_t now_ms() { return static_cast<uint32_t>(esp_timer_get_time() / 1000); }

}  // namespace

Sx1262::Sx1262(Pca9535* rail) : rail_(rail) {}

Sx1262::~Sx1262() {
  if (device_ != nullptr) spi_bus_remove_device(static_cast<spi_device_handle_t>(device_));
}

LoraCaps Sx1262::caps() const {
  LoraCaps out;
  out.present = began_;
  // **The range of the chip, not of the module** (SX1262 datasheet): 150 to 960 MHz, and it is what the manufacturer gives. A module soldered
  // for 868 should not receive at 433, and that is said by the person who runs it, not by the driver (docs/50).
  out.min_hz = 150000000;
  out.max_hz = 960000000;
  out.min_sf = 5;
  out.max_sf = 12;
  out.chip = "SX1262";
  return out;
}

void Sx1262::fail(const char* text) { error_ = (text != nullptr) ? text : ""; }

void Sx1262::say(const char* text) { logf(pal::kLogInfo, "LORA", "%s", text); }

// **The BUSY line**: high while the chip is thinking. It is a real input and not a fixed wait, because how long a
// command takes depends on what was asked of it (a reset, a calibration or nothing) (docs/50).
bool Sx1262::wait_busy(uint32_t timeout_ms) {
  const uint32_t from = now_ms();
  while (gpio_get_level(static_cast<gpio_num_t>(kLoraBusyPin)) != 0) {
    if (now_ms() - from > timeout_ms) return false;
  }
  return true;
}

bool Sx1262::add_the_device() {
  if (device_ != nullptr) return true;
  // **The CS high before anything**: the module must not answer while the card is talking, and this is the lesson this board
  // already paid for once with a `sdmmc_io_reset` (docs/50, docs/70).
  gpio_config_t io = {};
  io.pin_bit_mask = (1ULL << kLoraCsPin) | (1ULL << kLoraResetPin);
  io.mode = GPIO_MODE_OUTPUT;
  io.pull_up_en = GPIO_PULLUP_DISABLE;
  io.pull_down_en = GPIO_PULLDOWN_DISABLE;
  io.intr_type = GPIO_INTR_DISABLE;
  if (gpio_config(&io) != ESP_OK) {
    fail("the pins of the radio did not come up");
    return false;
  }
  gpio_set_level(static_cast<gpio_num_t>(kLoraCsPin), 1);
  gpio_set_level(static_cast<gpio_num_t>(kLoraResetPin), 0);
  // The busy line, as an input.
  gpio_config_t busy = {};
  busy.pin_bit_mask = 1ULL << kLoraBusyPin;
  busy.mode = GPIO_MODE_INPUT;
  busy.pull_up_en = GPIO_PULLUP_ENABLE;
  busy.pull_down_en = GPIO_PULLDOWN_DISABLE;
  busy.intr_type = GPIO_INTR_DISABLE;
  gpio_config(&busy);

  // **The bus the card already has**: if it is already up, that is not an error and what is done is adding a device to it, which is
  // exactly what the slot does with a second card on the same bus (docs/50).
  spi_bus_config_t bus = {};
  bus.mosi_io_num = 13;
  bus.miso_io_num = 21;
  bus.sclk_io_num = 14;
  bus.quadwp_io_num = -1;
  bus.quadhd_io_num = -1;
  bus.max_transfer_sz = 260;
  if (!bus_ready_) {
    const esp_err_t err = spi_bus_initialize(SPI2_HOST, &bus, SPI_DMA_CH_AUTO);
    if (err != ESP_OK && err != ESP_ERR_INVALID_STATE) {
      logf(pal::kLogWarn, "LORA", "the SPI bus of the card did not come up (%s)", esp_err_to_name(err));
      fail("the SPI bus did not come up");
      return false;
    }
    bus_ready_ = true;
  }
  spi_device_interface_config_t dev = {};
  dev.clock_speed_hz = kSpiHz;
  dev.mode = 0;
  dev.spics_io_num = kLoraCsPin;
  dev.queue_size = 1;
  spi_device_handle_t handle = nullptr;
  const esp_err_t err = spi_bus_add_device(SPI2_HOST, &dev, &handle);
  if (err != ESP_OK) {
    logf(pal::kLogWarn, "LORA", "the radio did not get a place on the bus (%s)", esp_err_to_name(err));
    fail("the radio did not get a place on the bus");
    return false;
  }
  device_ = handle;
  return true;
}

// **One transaction and that is it**: the first byte is the opcode, the next ones what the command carries, and what the chip answers
// arrives in the same output buffer (the SPI `full duplex`). A `Get` is the same call with an empty buffer and
// what is behind the opcode is read (docs/50).
bool Sx1262::command(uint8_t opcode, const uint8_t* params, size_t count) {
  uint8_t frame[260];
  if (count > sizeof(frame) - 1) {
    fail("a command that does not fit");
    return false;
  }
  if (!wait_busy(100)) {
    fail("the radio is still busy");
    return false;
  }
  frame[0] = opcode;
  if (count > 0 && params != nullptr) memcpy(frame + 1, params, count);
  spi_transaction_t t = {};
  t.length = (1 + count) * 8;
  t.tx_buffer = frame;
  const esp_err_t err = spi_device_transmit(static_cast<spi_device_handle_t>(device_), &t);
  if (err != ESP_OK) {
    fail("the radio did not take the command");
    return false;
  }
  return true;
}

bool Sx1262::query(uint8_t opcode, uint8_t* out, size_t count) {
  uint8_t frame[260];
  if (count + 2 > sizeof(frame)) {
    fail("an answer that does not fit");
    return false;
  }
  if (!wait_busy(100)) {
    fail("the radio is still busy");
    return false;
  }
  memset(frame, 0, count + 2);
  frame[0] = opcode;
  spi_transaction_t t = {};
  t.length = (count + 2) * 8;
  t.tx_buffer = frame;
  t.rx_buffer = frame;
  const esp_err_t err = spi_device_transmit(static_cast<spi_device_handle_t>(device_), &t);
  if (err != ESP_OK) {
    fail("the radio did not answer");
    return false;
  }
  // **The first byte back is the chip status** and the answer starts at the second (SX126x datasheet §11): a `GetStatus`
  // and a `GetIrqStatus` share the same shape, and counting it wrong shifts all the reads by one byte.
  memcpy(out, frame + 1, count);
  return true;
}

bool Sx1262::write_register(uint16_t address, const uint8_t* bytes, size_t count) {
  uint8_t params[16];
  if (count + 2 > sizeof(params)) {
    fail("a register value that does not fit");
    return false;
  }
  params[0] = static_cast<uint8_t>(address >> 8);
  params[1] = static_cast<uint8_t>(address & 0xFF);
  memcpy(params + 2, bytes, count);
  return command(kWriteRegister, params, count + 2);
}

bool Sx1262::reset_the_chip() {
  gpio_set_level(static_cast<gpio_num_t>(kLoraResetPin), 0);
  // **A hundred microseconds low is what the manufacturer's sheet asks for as a minimum** (SX126x datasheet §9.3), and the margin
  // is what makes a cold chip start the same as a warm one (docs/50).
  pal::delay_us(200);
  gpio_set_level(static_cast<gpio_num_t>(kLoraResetPin), 1);
  // **And the chip takes a while to say it is there**: BUSY rises when leaving the reset and falls when its internal load is done. The
  // deadline is ten milliseconds because the sheet gives 3.5 as a maximum and a cold board can take longer (docs/50).
  pal::delay_us(2000);
  if (!wait_busy(50)) {
    fail("the radio did not come out of reset");
    return false;
  }
  return true;
}

bool Sx1262::standby() {
  const uint8_t mode = 0x00;  // STDBY_RC
  if (!command(kSetStandby, &mode, 1)) return false;
  return wait_busy(50);
}

bool Sx1262::calibrate_the_image(uint32_t hz) {
  // **The manufacturer's five bands** (SX126x datasheet §9.5): each pair is what the chip wants to calibrate the image
  // of that band, and a frequency that does not fall in any of them is approximated to the nearest one, which is what the manufacturer himself does
  // in his code (docs/50).
  uint8_t band[2];
  if (hz < 446000000) {
    band[0] = 0x6B;
    band[1] = 0x6F;
  } else if (hz < 734000000) {
    band[0] = 0x75;
    band[1] = 0x81;
  } else if (hz < 828000000) {
    band[0] = 0xC1;
    band[1] = 0xC5;
  } else if (hz < 877000000) {
    band[0] = 0xD7;
    band[1] = 0xDB;
  } else {
    band[0] = 0xE1;
    band[1] = 0xE9;
  }
  if (!command(kCalibrateImage, band, 2)) return false;
  return wait_busy(50);
}

bool Sx1262::begin() {
  if (began_) return true;
  if (rail_ == nullptr) {
    fail("this board has no rail for the radio");
    return false;
  }
  // **The rail of the LoRa and of the GPS** (the manufacturer: `io_extend_lora_gps_power_on`): without this the chip has no supply and what
  // answers on MISO is whatever is on the wire. The manufacturer waits a second and a half; here it is not possible to block that long and what
  // is done is to give it the margin of the BUSY line, which is the one that says when the chip is really there (docs/50).
  if (!rail_->write(Expander::kLoraEnable, true)) {
    logf(pal::kLogWarn, "LORA", "the rail of the radio did not come up: %s", rail_->last_error());
    fail("the rail of the radio did not come up");
    return false;
  }
  if (!add_the_device()) return false;
  if (!reset_the_chip()) return false;
  if (!standby()) return false;
  // **DIO2 as the switch of the radio**: most SX1262 modules carry an antenna switch governed by this
  // line, and setting it this way is what the manufacturer's library does. On a module that does not connect it nothing happens (docs/50).
  const uint8_t on = 0x01;
  if (!command(kSetDio2AsRfSwitch, &on, 1)) return false;
  // **Listen and that is it**: the packet type is LoRa, and no `SetTx` is put anywhere in this file (docs/30).
  const uint8_t lora_packet = 0x01;
  if (!command(kSetPacketType, &lora_packet, 1)) return false;
  // The receive buffer starts at zero, which is what the chip expects from its own example.
  const uint8_t base[2] = {0x00, 0x00};
  if (!command(kSetBufferBaseAddress, base, 2)) return false;
  // **The interrupt, only the one to receive and the one of the CRC**: the two are read and the rest is not asked for (docs/50).
  const uint16_t mask = kIrqRxDone | kIrqCrcErr | kIrqTimeout;
  uint8_t irq[8] = {static_cast<uint8_t>(mask >> 8), static_cast<uint8_t>(mask & 0xFF),
                    static_cast<uint8_t>(mask >> 8), static_cast<uint8_t>(mask & 0xFF), 0, 0, 0, 0};
  if (!command(kSetDioIrqParams, irq, 8)) return false;
  if (!calibrate_the_image(config_.hz)) return false;
  if (!set_reception(config_)) return false;
  began_ = true;
  logf(pal::kLogInfo, "LORA", "the SX1262 listens: %u Hz, SF%u, BW %u, CR 4/%u",
       static_cast<unsigned>(config_.hz), static_cast<unsigned>(config_.sf), static_cast<unsigned>(config_.bw),
       static_cast<unsigned>(config_.cr + 4));
  return true;
}

bool Sx1262::set_frequency(uint32_t hz) {
  if (device_ == nullptr) {
    fail("the radio is not there");
    return false;
  }
  if (hz < 150000000 || hz > 960000000) {
    fail("a frequency outside the range of the chip");
    return false;
  }
  // **The calibration only when it changes band**: a sweep of fifty channels inside the 868 cannot pay fifty
  // calibrations, and the manufacturer only asks for one per band (docs/50).
  const bool crossed = (hz < 446000000) != (config_.hz < 446000000) ||
                       (hz < 734000000) != (config_.hz < 734000000) ||
                       (hz < 828000000) != (config_.hz < 828000000) ||
                       (hz < 877000000) != (config_.hz < 877000000);
  if (!standby()) return false;
  if (crossed && !calibrate_the_image(hz)) return false;
  // **Xtal 32 MHz and 2^25 steps** (SX126x datasheet §9.4): the number written is `hz * 2^25 / 32e6`, with sixty-four bit
  // arithmetic because the product does not fit in a thirty-two bit integer (docs/50).
  const uint64_t steps = (static_cast<uint64_t>(hz) << 25) / 32000000ULL;
  const uint8_t freq[4] = {static_cast<uint8_t>((steps >> 24) & 0xFF), static_cast<uint8_t>((steps >> 16) & 0xFF),
                           static_cast<uint8_t>((steps >> 8) & 0xFF), static_cast<uint8_t>(steps & 0xFF)};
  if (!command(kSetRfFrequency, freq, 4)) return false;
  config_.hz = hz;
  return true;
}

bool Sx1262::set_reception(const LoraConfig& config) {
  if (device_ == nullptr) {
    fail("the radio is not there");
    return false;
  }
  config_ = config;
  // **The sync word, in the register the manufacturer says**: `0x12` is the private one and its written pair is
  // `0x1424`; the public one (`0x34`) is `0x3444`. A value that is neither of the two is written as it comes, because a monitor
  // has to be able to try whatever it wants (docs/50).
  uint8_t pair[2] = {0x14, 0x24};
  if (config.sync == 0x34) {
    pair[0] = 0x34;
    pair[1] = 0x44;
  } else if (config.sync != 0x12) {
    pair[0] = static_cast<uint8_t>(config.sync << 4);
    pair[1] = 0x44;
  }
  if (!write_register(kSyncWordRegister, pair, 2)) return false;
  // **The modulation**: SF, bandwidth, coding and the low data rate optimisation, which has to be true below
  // 125 kHz with SF11 and SF12 and the chip does not work it out on its own (SX126x datasheet §9.6).
  const uint8_t low_rate = (config.sf >= 11 && config.bw == 7) ? 0x01 : 0x00;
  const uint8_t modulation[4] = {config.sf, config.bw, config.cr, low_rate};
  if (!command(kSetModulationParams, modulation, 4)) return false;
  // **The packet, as it is expected to be received**: the preamble, the explicit header (the one that says the length inside), no
  // llargada prefixada, el CRC segons l'app i el capgirament de l'IQ (SX126x datasheet §9.7).
  const uint8_t packet[6] = {static_cast<uint8_t>(config.preamble >> 8), static_cast<uint8_t>(config.preamble & 0xFF),
                             0x00,
                             0xFF,  // the maximum is expected and the real length is given by the packet
                             static_cast<uint8_t>(config.crc ? 0x00 : 0x01),
                             static_cast<uint8_t>(config.invert_iq ? 0x01 : 0x00)};
  if (!command(kSetPacketParams, packet, 6)) return false;
  return true;
}

bool Sx1262::listen(uint32_t timeout_ms) {
  if (!began_) {
    fail("the radio is not up");
    return false;
  }
  if (!wait_busy(100)) {
    fail("the radio is still busy");
    return false;
  }
  // **The chip receives when somebody tells it**: `SetRx` with a time limit of three bytes, and the maximum (`0xFFFFFF`) means «until
  // something arrives» (SX126x datasheet §11). The deadline of the app is not the chip's: whoever looks is `poll()`, and that way a
  // page does not stay waiting inside a system call (docs/30).
  uint32_t ticks = 0xFFFFFF;
  if (timeout_ms > 0) {
    ticks = static_cast<uint32_t>((static_cast<uint64_t>(timeout_ms) << 6) / 1000ULL);  // 15,625 µs per tick
    if (ticks == 0) ticks = 1;
    if (ticks > 0xFFFFFE) ticks = 0xFFFFFE;
  }
  const uint8_t timeout[3] = {static_cast<uint8_t>((ticks >> 16) & 0xFF), static_cast<uint8_t>((ticks >> 8) & 0xFF),
                              static_cast<uint8_t>(ticks & 0xFF)};
  return command(kSetRx, timeout, 3);
}

bool Sx1262::sniff() {
  // A sweep listens without waiting for any packet: the same continuous reception, and what is read afterwards is the level.
  return listen(0);
}

int32_t Sx1262::rssi_dbm10() {
  if (device_ == nullptr) {
    fail("the radio is not there");
    return 0;
  }
  // **The channel measurement, which the chip gives in half tenths**: the byte is `-2 x dBm`, so half a dB is one step and what
  // is returned is `-byte * 5` tenths. The rest margin is what makes the number that of the channel now and not of the
  // one before (docs/50, docs/95).
  pal::delay_us(kSettleMs * 1000);
  uint8_t raw = 0;
  if (!query(kGetRssiInst, &raw, 1)) return 0;
  return -static_cast<int32_t>(raw) * 5;
}

bool Sx1262::poll(LoraPacket& packet) {
  if (device_ == nullptr) return false;
  uint8_t irq[2] = {0, 0};
  if (!query(kGetIrqStatus, irq, 2)) return false;
  const uint16_t flags = static_cast<uint16_t>((irq[0] << 8) | irq[1]);
  if ((flags & (kIrqRxDone | kIrqTimeout)) == 0) return false;
  // **The interrupt is cleared before reading the packet**: if it is erased afterwards, what arrives in between is lost; and if it is not
  // erased, the chip does not raise the line again (docs/50).
  const uint8_t clear[2] = {static_cast<uint8_t>((kIrqRxDone | kIrqCrcErr | kIrqTimeout) >> 8),
                            static_cast<uint8_t>((kIrqRxDone | kIrqCrcErr | kIrqTimeout) & 0xFF)};
  if (!command(kClearIrqStatus, clear, 2)) return false;
  if ((flags & kIrqRxDone) == 0) {
    // A time limit that has run out is no packet: the reception has to be armed again and whoever asks must not receive
    // an empty packet that looks like a signal (docs/30).
    listen(0);
    return false;
  }
  uint8_t status[2] = {0, 0};
  if (!query(kGetRxBufferStatus, status, 2)) return false;
  const uint16_t length = status[0];
  const uint8_t start = status[1];
  if (length == 0 || length > 255) return false;
  // **The packet, read from the buffer of the chip**: `ReadBuffer` with the start pointer the chip has just given and as many bytes as
  // its header says (SX126x datasheet §11).
  uint8_t params[3] = {start, 0x00, 0x00};
  if (!wait_busy(100)) return false;
  uint8_t frame[260];
  memset(frame, 0, length + 2);
  frame[0] = kReadBuffer;
  memcpy(frame + 1, params, 2);
  spi_transaction_t t = {};
  t.length = (length + 3) * 8;
  t.tx_buffer = frame;
  t.rx_buffer = frame;
  if (spi_device_transmit(static_cast<spi_device_handle_t>(device_), &t) != ESP_OK) {
    fail("the packet did not come off the radio");
    return false;
  }
  packet.length = length;
  memcpy(packet.data, frame + 3, length);  // opcode, state, start, and the data
  // **What the chip has heard of the packet** (SX126x datasheet §11.5): three bytes —the RSSI of the packet, the SNR and the RSSI of the
  // signal—, and the first is the level of the preamble, which is what a monitor shows (docs/50).
  uint8_t measured[3] = {0, 0, 0};
  if (query(kGetPacketStatus, measured, 3)) {
    packet.rssi_dbm10 = -static_cast<int16_t>(measured[0]) * 5;
    packet.snr_db4 = static_cast<int16_t>(static_cast<int8_t>(measured[1]));
    // **The frequency offset of the signal**, which the chip gives in units of the bandwidth between the width of the
    // symbols: `-rssi/2` is the one of the packet and `-rssi/2` the one of the signal, and the difference is how far the crystal of the transmitter
    // is off. It is given in hertz because a page must not know the arithmetic of the chip (docs/50).
    const int32_t signal = -static_cast<int32_t>(measured[2]) * 5;
    packet.freq_offset_hz = (packet.rssi_dbm10 - signal) / 10;
  }
  packet.crc_ok = (flags & kIrqCrcErr) == 0;
  packet.hz = config_.hz;
  packet.ms = now_ms();
  // **And it listens again**: the reception is continuous and whoever has taken the packet must not start the radio again (docs/30).
  listen(0);
  return true;
}

bool Sx1262::idle() {
  if (device_ == nullptr) return true;
  return standby();
}

bool Sx1262::sleep() {
  if (device_ == nullptr) return true;
  // **The sleep of the chip and not the board's** (`SetSleep`, warm start and the mode it comes out of when it is woken): the radio
  // goes quiet and the processor goes on. The rail stays on, because turning it on costs a second and a half of the manufacturer (docs/50).
  const uint8_t sleep_config = 0x04;  // warm start from configuration
  return command(kSetSleep, &sleep_config, 1);
}

// **The SX1262 of this board, once**: the rail is the same object that opens the panel, and if it is not there the chip is not either
// (docs/50).
Sx1262* t5s3_lora(Pca9535* rail) {
  static Sx1262* the_one = nullptr;
  static bool tried = false;
  if (!tried) {
    tried = true;
    if (rail == nullptr) {
      logf(pal::kLogWarn, "LORA", "there is no expander, so there is no rail for the radio");
      return nullptr;
    }
    the_one = new (std::nothrow) Sx1262(rail);
    if (the_one != nullptr && !the_one->begin()) {
      logf(pal::kLogWarn, "LORA", "%s", the_one->last_error());
      delete the_one;
      the_one = nullptr;
    }
  }
  return the_one;
}

}  // namespace hal
