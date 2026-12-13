// **L'aire de mentida de l'emulador: portadores i paquets d'on no n'arriba cap** (0.192.49).
//
// The model of the T5S3 says it carries an SX1262, and an emulator with nothing at the other side of the antenna would make a page
// of sweeping that cannot be tried: a flat line that does not tell apart an empty air from a driver that reads nothing. What there
// is here is **an invented and declared spectrum**: three LoRa nodes in the 868 band with their spreading factor and their
// period, a beacon at 433.92 that only carries a carrier —which a monitor has to know how to tell apart from a packet— and a floor of
// noise that moves. **There is no way of transmitting it**: this emulator only listens, like the board (docs/50, docs/85).
#ifndef LUNOK_EMU_LORA_H
#define LUNOK_EMU_LORA_H

#include "hal/hal.h"

namespace emu {

// **The air monitor of this emulator**, with the same interface as the real chip (docs/50, docs/85).
class FakeLora : public hal::ILora {
 public:
  hal::LoraCaps caps() const override;
  bool begin() override;
  bool set_frequency(uint32_t hz) override;
  uint32_t frequency() const override { return config_.hz; }
  bool set_reception(const hal::LoraConfig& config) override;
  hal::LoraConfig reception() const override { return config_; }
  bool listen(uint32_t timeout_ms) override;
  bool sniff() override;
  int32_t rssi_dbm10() override;
  bool poll(hal::LoraPacket& packet) override;
  bool idle() override;
  bool sleep() override;
  const char* last_error() const override { return error_; }

 private:
  hal::LoraConfig config_;
  // **The last packet of every node that has already been delivered**: a window of reception that lasts longer than a turn of the monitor
  // would give the same packet again at every question, and a monitor that counts the ones that arrive has to count them once (docs/85).
  uint32_t last_serial_[4] = {0, 0, 0, 0};
  bool listening_ = false;
  bool sniffing_ = false;
  const char* error_ = "";
};

// The one of this run, or nullptr when the model does not carry the radio (docs/50).
FakeLora* emu_lora();

}  // namespace emu

#endif  // LUNOK_EMU_LORA_H
