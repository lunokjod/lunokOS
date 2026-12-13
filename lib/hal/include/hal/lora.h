// **The LoRa radio: listen, and only listen** (0.192.49).
//
// A LoRa interface is not a network: there is no address, no association and no acknowledgement, that is, what
// an app can do there is **look at the air** —measure how much energy there is in a frequency and, when there is, try to
// pull a packet out of it—. That is what a monitor does and that is what this interface knows how to do; **there is no way to
// transmit it**, and there is none because there is no need: a device that only listens can be left on without anyone's permission
// and cannot cover anyone else's voice (docs/30, docs/50).
//
// **The chip is of the HAL and the policy is of the app**: who chooses the frequency, the SF and what is done with what has been heard is
// the page; the HAL only says how the chip is put to listen and how what has arrived is read from it (docs/50).
#ifndef LUNOK_HAL_LORA_H
#define LUNOK_HAL_LORA_H

#include <stdint.h>

namespace hal {

// **A reception configuration**, and not a transmission one: the frequency in hertz, the spreading factor (5 to 12), the bandwidth
// code (the number of the chip: 7 is 125 kHz, 8 is 250 and 9 is 500), the coding rate (1 to 4, that is
// 4/5 to 4/8), the sync word and the preamble that is expected. **The numbers are the ones of the chip** because an app that
// shows it has to be able to say what it has asked for, and the correspondence table is in docs/50 (docs/30).
struct LoraConfig {
  uint32_t hz = 868100000;
  uint8_t sf = 9;
  uint8_t bw = 7;
  uint8_t cr = 1;
  // **`0x12` is the private word and `0x34` the public one** (the one of LoRaWAN): a sniffer does not know which one is used by what is
  // in the air, and that is why this is a field and not a constant of the driver (docs/50).
  uint8_t sync = 0x12;
  uint16_t preamble = 8;
  // **CRC at the tail**: a packet with a bad CRC is a signal that is there and could not be read, and that a
  // page has to be able to say instead of pretending nothing has happened (docs/30).
  bool crc = true;
  // The IQ inversion, which only the network that speaks LoRaWAN downwards uses: the driver leaves it as the app says
  // so that a monitor can try it (docs/50).
  bool invert_iq = false;
};

// **What arrives**: the bytes, and what the chip has measured of the packet. The RSSI goes in **tenths of dB** and the SNR in
// **quarters of dB**, which are the units the chip gives and that lose nothing; whoever shows it divides it (docs/30).
struct LoraPacket {
  uint8_t data[256];
  uint16_t length = 0;
  int16_t rssi_dbm10 = 0;
  int16_t snr_db4 = 0;
  int32_t freq_offset_hz = 0;
  uint32_t hz = 0;
  uint32_t ms = 0;
  bool crc_ok = true;
};

// **What an app needs to know before touching anything.** The range of the chip is the manufacturer's and not the board's: the
// module can be soldered for 868 or for 915, and who decides what is legal in each country is the person who runs it
// (docs/50).
struct LoraCaps {
  bool present = false;
  uint32_t min_hz = 150000000;
  uint32_t max_hz = 960000000;
  uint8_t min_sf = 5;
  uint8_t max_sf = 12;
  // **The name of the chip**, so that the page says `SX1262` and not «the radio» (docs/50).
  const char* chip = "SX1262";
};

class ILora {
 public:
  virtual ~ILora() {}
  virtual LoraCaps caps() const = 0;
  // **Turn the chip on**: the rail, the reset, the idle state and the image calibration. It can be called twice and the
  // second one does nothing, which is what this house asks of everything that touches a register (docs/50).
  virtual bool begin() = 0;
  // **Where it listens**, and the calibration is only repeated when the band is changed —the chip has five declared— because
  // a sweep of fifty channels cannot pay for one calibration per channel (docs/50).
  virtual bool set_frequency(uint32_t hz) = 0;
  virtual uint32_t frequency() const = 0;
  // The modulation with which it listens; without this the chip receives nothing (docs/50).
  virtual bool set_reception(const LoraConfig& config) = 0;
  virtual LoraConfig reception() const = 0;
  // **Listen**: the radio stays in reception until a packet arrives or the deadline passes (`0` is forever), and whoever
  // asks does not block: `poll()` is what says if there is one (docs/30, docs/50).
  virtual bool listen(uint32_t timeout_ms) = 0;
  // **Look at how much energy there is**, without waiting for any packet: continuous reception and the instantaneous level of the channel. It is what
  // a sweep does, and what cannot be done with `listen` because an empty channel never gives any packet (docs/50).
  virtual bool sniff() = 0;
  // **The level of the channel, in tenths of dB** (`-1234` is −123,4 dBm). It is a reading and not an average: whoever wants an
  // average makes it with the samples wanted (docs/30).
  virtual int32_t rssi_dbm10() = 0;
  // **If there is a packet ready**: it fills it and takes it out of the chip's queue. False means «not yet», and not an error (docs/30).
  virtual bool poll(LoraPacket& packet) = 0;
  // Idle and sleep: the chip stops listening and the rail can stay as it is. **A sleep of the chip is not the sleep of the board**:
  // this is the radio that goes quiet, not the one that turns the processor off (docs/50).
  virtual bool idle() = 0;
  virtual bool sleep() = 0;
  // What the driver failed at, in words, for the log line of whoever asked for it (docs/50).
  virtual const char* last_error() const = 0;
};

}  // namespace hal

#endif  // LUNOK_HAL_LORA_H
