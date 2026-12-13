// **The SX1262 of this board, and only to listen** (0.192.49).
//
// Manufacturer pins (`docs/pinmap.md` of the board's repository, branch `H752-01`, and its
// `examples/lora_recv/main/utilities.h`):
//
//   CS 46 · IRQ (DIO1) 10 · RST 1 · BUSY 47 · rail `LORA_EN` on the PCA9535 expander `IO0_0`
//
// **And the bus is the card's**: SCK 14, MOSI 13 and MISO 21, so SPI2, the same one as the SD slot. Its example says so
// —*«LORA、SD use the same spi, in order to avoid mutual influence; before powering on, all CS signals should be pulled high
// and in an unselected state»*— and that is why this driver **adds a device** to a bus that may already be up instead
// of initialising it its own way (docs/50, docs/70).
//
// **What this file does not have**: no `SetTx`. Neither `SetTx`, nor `SetPaConfig`, nor `SetTxParams`, nor a `SetPacketType` that
// leaves the chip ready to talk. A monitor listens, and a radio that cannot talk is a radio that cannot damage
// what is in the air (docs/30, docs/50).
#ifndef LUNOK_T5S3_LORA_SX1262_H
#define LUNOK_T5S3_LORA_SX1262_H

#include <stdint.h>

#include "esp32/i2c.h"
#include "hal/hal.h"
#include "t5s3/expander.h"

namespace hal {

// **The pins, said by the manufacturer** (docs/pinmap.md of the board): the CS of the module, its interrupt, its reset and the
// line it says it is busy with. They are the same ones the HAL already holds when the board goes down, and the comment is here
// so that whoever reads the driver does not have to go looking for them (docs/50).
inline constexpr int kLoraCsPin = 46;
inline constexpr int kLoraIrqPin = 10;
inline constexpr int kLoraResetPin = 1;
inline constexpr int kLoraBusyPin = 47;

class Sx1262 : public ILora {
 public:
  // **The rail is the expander's** and that is why the driver receives it instead of touching the pins: turning `LORA_EN` on turns the
  // LoRa and the GPS on at once, which is what the manufacturer says in its `io_extend_lora_gps_power_on` (docs/50).
  explicit Sx1262(Pca9535* rail);
  ~Sx1262() override;

  LoraCaps caps() const override;
  bool begin() override;
  bool set_frequency(uint32_t hz) override;
  uint32_t frequency() const override { return config_.hz; }
  bool set_reception(const LoraConfig& config) override;
  LoraConfig reception() const override { return config_; }
  bool listen(uint32_t timeout_ms) override;
  bool sniff() override;
  int32_t rssi_dbm10() override;
  bool poll(LoraPacket& packet) override;
  bool idle() override;
  bool sleep() override;
  const char* last_error() const override { return error_; }

 private:
  // **A command and an answer**, in a single transaction: the first byte is the opcode and the others the data, and the chip
  // answers on the same MISO. What comes back is what is after the opcode, so a `Get` reads what is
  // in `out` and a command with no answer reads nothing (docs/50).
  bool command(uint8_t opcode, const uint8_t* params, size_t count);
  bool query(uint8_t opcode, uint8_t* out, size_t count);
  bool write_register(uint16_t address, const uint8_t* bytes, size_t count);
  // The BUSY line of the chip: high while it thinks. **Every command of the SX1262 has to wait for it to go down**, and one that does not
  // arrives at a chip that has not finished the previous one yet and is lost (docs/50).
  bool wait_busy(uint32_t timeout_ms);
  bool reset_the_chip();
  // The calibration of the image, which the manufacturer gives for five bands and which only has to be repeated when one of them is changed (docs/50).
  bool calibrate_the_image(uint32_t hz);
  // The rest mode of the chip (`STDBY_RC`), which is where it has to be before receiving anything (docs/50).
  bool standby();
  bool add_the_device();
  void say(const char* text);
  void fail(const char* text);

  Pca9535* rail_;
  // **The place of the chip on the bus**, opaque here because this header must not carry the chip's SPI driver inside (docs/50).
  void* device_ = nullptr;
  LoraConfig config_;
  const char* error_ = "";
  bool began_ = false;
  bool bus_ready_ = false;
};

// **The SX1262 of this board**, built the first time somebody asks for it. `nullptr` if the bus or the rail is not there:
// a board that cannot talk to the chip must not pretend to be listening to it (docs/50).
Sx1262* t5s3_lora(Pca9535* rail);

}  // namespace hal

#endif  // LUNOK_T5S3_LORA_SX1262_H
