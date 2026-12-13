// **The GNSS of the board: what a receiver says of the world** (0.192.63, the owner: *«Make a GPS app … Show all the info that this
// MIA-M10Q GNSS can give us … Create the part of the system, the lua legs and finally the app.»*).
//
// A GNSS receiver is not a sensor of two numbers: it is a device that **speaks** —a list of text sentences, NMEA 0183, over a
// serial cable— and that takes whatever the sky takes to give it four satellites. That is why this interface has two halves: **what
// is known now** (`GpsFix`, which is what a page shows) and **how it is asked** (`poll()`, which is what someone has to call every
// so often, because this board **does not have the module's interrupt line connected** and there is no way to know that a
// sentence has arrived other than reading (docs/50)).
//
// **There is nothing of the policy here**: whether the GPS starts right away or when a page asks for it, whether the time of the sky is believed or not,
// and which time zone comes out of it, is of the kernel and of the app (docs/30, docs/50).
#ifndef LUNOK_HAL_GPS_H
#define LUNOK_HAL_GPS_H

#include <stdint.h>

namespace hal {

// **The date and the time of the sky, in UTC and with the precision the receiver gives** (NMEA 0183 §RMC/§ZDA): the hundredths are only there
// when the sentence carries them. `valid` means that the receiver has said that the date and the time are real —a time without a date
// (GGA alone) is the time of a clock that is not known to be right— (docs/50).
struct GpsTime {
  bool valid = false;
  uint16_t year = 0;
  uint8_t month = 0;
  uint8_t day = 0;
  uint8_t hour = 0;
  uint8_t minute = 0;
  uint8_t second = 0;
  uint8_t hundredths = 0;
};

// **A satellite of the sky, as the receiver sees it** (NMEA §GSV): the number it has, where it comes out (elevation and azimuth, in
// whole degrees) and with how much force it arrives (SNR in dB, `0` means the receiver has not measured it). It is what is drawn on a
// sky map, which is the way a person understands why the receiver does not have a position yet (docs/30).
struct GpsSatellite {
  uint8_t id = 0;        // the number of the satellite (the PRN)
  uint8_t elevation = 0; // 0–90 degrees above the horizon
  uint16_t azimuth = 0;  // 0–359 degrees from the north
  uint8_t snr = 0;       // dB; 0 is «the receiver has not measured it»
  bool used = false;     // if this receiver counts it for the position
};

// **What is known of the world in a moment** (docs/30): the position and the quality, the time of the sky, the movement and the age of what has been
// read. The coordinates go in **degrees per ten million** (an `int32_t`, which is what the receiver gives without losing decimals) and
// the distances in centimetres, so that an app does not have to do floating point arithmetic to paint a number (docs/50).
struct GpsFix {
  // **If there is a position and of which kind**: `quality` is the one of the receiver (0 none, 1 GPS, 2 differential GPS, 4 RTK fixed, 5 RTK float,
  // 6 estimated) and `valid` means that the position of this moment serves (docs/50).
  bool valid = false;
  uint8_t quality = 0;
  uint8_t satellites_used = 0;
  uint8_t satellites_seen = 0;
  GpsTime time;
  int32_t lat_e7 = 0;       // latitude, degrees × 1e7 (negative to the south)
  int32_t lon_e7 = 0;       // longitude, degrees × 1e7 (negative to the west)
  int32_t altitude_cm = 0;  // above sea level (GGA: the orthometric altitude)
  int32_t geoid_cm = 0;     // the geoid separation, which the receiver gives with the altitude
  int32_t speed_cm_s = 0;   // speed over the ground (RMC/VTG)
  int32_t course_deg10 = 0; // course in tenths of a degree
  uint16_t hdop_x10 = 0;    // the dilution of precision, in tenths (9999 = does not know it)
  uint16_t vdop_x10 = 0;
  uint16_t pdop_x10 = 0;
  // **And the health of the cable**, which is what distinguishes «there is no sky» from «the module does not answer»: how many sentences have been read,
  // how many have arrived with the seal wrong and how many in a row without a position (docs/30, docs/50).
  uint32_t sentences = 0;
  uint32_t bad_sentences = 0;
  uint32_t ms_since_a_fix = 0;
};

// **What the board has and what the module is.** The name matters: the T5S3 carries two of the possible ones —the `MIA-M10Q` and the `L76K`— with
// the same footprint and different bauds, and the only thing that tells them apart is asking (docs/pinmap.md of the board, docs/50).
struct GpsCaps {
  bool present = false;
  // **The name of the module, when it is known**: `"MIA-M10Q"`, `"L76K"` or `"unknown"` while it has not answered anything.
  const char* chip = "unknown";
  uint32_t baud = 0;     // at how many bauds it has ended up opening
  bool powered = false;  // if the rail of the module is on
};

class IGps {
 public:
  virtual ~IGps() {}
  virtual GpsCaps caps() const = 0;
  // **Turning the module on and off** (0.192.63): the 3.3 V rail that it shares with the LoRa and the serial cable. It can be called twice
  // and the second one does nothing; `off()` leaves the rail off, which is what makes the GPS spend nothing when the board runs on
  // battery (docs/50).
  virtual bool on() = 0;
  virtual bool off() = 0;
  // **Reading whatever there is and answering what is known**: it waits for nobody —it reads what the UART has and returns—, and it is what
  // has to be called often because this board **does not have the interrupt of the module** (docs/50).
  virtual bool poll(GpsFix& out) = 0;
  // **And the sky**: the satellites of the last GSV. The pointer is of the driver and lives until the next `poll()` (docs/30).
  virtual const GpsSatellite* satellites(uint8_t& count) const = 0;
  virtual const char* last_error() const = 0;
};

}  // namespace hal

#endif  // LUNOK_HAL_GPS_H
