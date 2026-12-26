// **The fake sky of the emulator** (0.192.63).
//
// The model of the T5S3 says it carries a GNSS receiver, and an emulator with no sky would make a GPS page that cannot be tried: an
// empty screen does not tell apart «there is no position yet» from «the driver reads nothing». What there is here is **an invented
// and declared receiver**: a module that answers that it is an `MIA-M10Q`, that takes some seconds to have a position —like the real one, which
// has to hear the sky— and that then walks around a place that exists, with the satellites of its horizon and the time of the sky. **What
// is imitated is the contract and not the cable**: there is no NMEA and no UART, because what an app sees is `hal::IGps` and not a
// serial port (docs/50, docs/85).
#ifndef LUNOK_EMU_GPS_H
#define LUNOK_EMU_GPS_H

#include "hal/hal.h"
#include "hal/nmea.h"

namespace emu {

// **The sky of this emulator**, with the same interface as the real module (docs/50, docs/85).
class FakeGps : public hal::IGps {
 public:
  hal::GpsCaps caps() const override;
  bool on() override;
  bool off() override;
  bool poll(hal::GpsFix& out) override;
  const hal::GpsSatellite* satellites(uint8_t& count) const override;
  const char* last_error() const override { return error_; }

 private:
  // **What the receiver has learned**: the time switched on (which is what makes the position arrive late), the path it carries and the sky
  // of this moment. Everything comes from `pal::system().millis()`, so two runs of the same session give the same numbers
  // (docs/85).
  void wake_up_if_needed();
  void walk_to(uint32_t ms);

  bool powered_ = false;
  uint32_t on_ms_ = 0;
  uint32_t spoken_ = 0;  // the questions that have been answered, which is what counts as a sentence read
  hal::GpsFix fix_;
  hal::GpsSatellite sky_[12];
  uint8_t sky_count_ = 0;
  const char* error_ = "";
  // **The receiver of the phone** (26/12/2026): the sentences of its GNSS are understood by the same
  // parser that reads the cable of the MIA-M10Q, so this is where its fix and its sky live (docs/85).
  hal::nmea::State nmea_;
};

// The one of this run, or nullptr when the model does not carry the receiver (docs/50).
FakeGps* emu_gps();

}  // namespace emu

#endif  // LUNOK_EMU_GPS_H
