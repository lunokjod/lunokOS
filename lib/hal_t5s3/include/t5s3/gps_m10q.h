// **The sky receiver of this board** (0.192.63).
//
// Manufacturer pins (`docs/pinmap.md` of the board's repository, §GPS, and its `docs/pin_define.md`):
//
//   ESP32 TX (GPIO43, `U0TXD`) -> GPS_RX · ESP32 RX (GPIO44, `U0RXD`) <- GPS_TX · rail `LORA_EN` on the PCA9535 expander `IO0_0`
//
// **And there is no interrupt line**: the manufacturer's pinmap only carries the UART there, so the module does not warn when it has a
// sentence and somebody has to read it (the owner: *«you will see that we have no interrupts for the GPS, so we will have to read it manually»*).
// That is what `poll()` does: read whatever is on the UART and come back, without waiting for anybody (docs/50).
//
// **Two possible modules and the same footprint** (docs/pinmap.md): the `MIA-M10Q` and the `L76K`, and the only thing that tells them apart is asking,
// because they talk at different bauds —38 400 the u-blox and 9 600 the Quectel—. The driver tries the u-blox first and, if there is not a single
// sentence, changes the rate: a board fitted with the other module does not stay mute (docs/50).
//
// **What this file does not do**: it does not configure the receiver. An M10Q comes from the factory with the NMEA sentences that this driver reads
// (RMC, GGA, GSA, GSV, VTG), so no binary configuration message —UBX— is needed and none is sent to it: writing to the module
// with a frame that could not be tried on the board is the kind of thing that leaves a receiver in a state nobody knows how to undo
// (docs/50, docs/95). **What the manufacturer does** (`examples/GPS/main/main.ino` of the board's repository) is talk to it: to the
// L76K it sends `$PCAS03`/`$PCAS04`/`$PCAS11` and to the M10Q recovery UBX frames. So the communication **is two
// way** and a receiver from the factory does not need it (docs/50).
//
// **And the one that understands the sentences is not here**: `hal::nmea` reads them, and this file only carries the cable (docs/50, docs/85).
#ifndef LUNOK_T5S3_GPS_M10Q_H
#define LUNOK_T5S3_GPS_M10Q_H

#include <stdint.h>

#include "hal/hal.h"
#include "hal/nmea.h"
#include "t5s3/expander.h"

namespace hal {

// **The pins, said by the manufacturer** (docs/pinmap.md of the board): the two of the module's UART, which are the ones of the chip's UART0 and which
// this board can use because its console is the native USB and not the UART (docs/50).
inline constexpr int kGpsTxPin = 43;
inline constexpr int kGpsRxPin = 44;

class GpsM10Q : public IGps {
 public:
  // **The rail is the expander's and it is shared with the LoRa** (docs/pinmap.md: `LORA_EN` turns both on): the driver receives it instead of
  // touching the pin, and **it never turns it off**, because turning it off would also silence the radio (docs/50).
  explicit GpsM10Q(Pca9535* rail);
  ~GpsM10Q() override;

  GpsCaps caps() const override;
  bool on() override;
  bool off() override;
  bool poll(GpsFix& out) override;
  const GpsSatellite* satellites(uint8_t& count) const override;
  const char* last_error() const override { return error_; }

 private:
  bool open_the_wire(uint32_t baud);
  void close_the_wire();
  // **A whole sentence from the cable, and whoever looks at it is `hal::nmea`** (0.192.90): the driver reads bytes and hands them over; the
  // sentences, the checksum and the fix are in a file that knows nothing about a UART and can be tested on the PC (docs/50, docs/85).
  bool hear_a_sentence(uint32_t ms);

  Pca9535* rail_;
  nmea::State nmea_;
  uint32_t baud_ = 0;
  bool open_ = false;
  const char* error_ = "";
};

// **The receiver of this board, once** (0.192.63): the rail is the same object that opens the panel, and a board without it has
// no receiver either. Nothing is opened here —asking a board what it has must not touch a pin—, so the UART and the probing
// arrive with the first `on()` (docs/50).
GpsM10Q* t5s3_gps(Pca9535* rail);

}  // namespace hal

#endif  // LUNOK_T5S3_GPS_M10Q_H
