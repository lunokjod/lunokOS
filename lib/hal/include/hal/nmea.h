// **What a GNSS receiver says over the cable, read and understood** (0.192.90).
//
// A GNSS receiver is not a register: it is a device that **speaks** —a list of text sentences, NMEA 0183, over a UART— and that
// vomits the same cycle every second without anyone asking it anything. The part that reads the cable belongs to the driver of each board
// (`lib/hal_t5s3/src/gps_m10q.cpp`), and **what understands the sentences is this**, which knows nothing of any UART and can be checked on the PC with
// real sentences (docs/50, docs/85).
//
// The sentences it reads are the five that an M10Q gives from the factory (§RMC, §GGA, §GSA, §GSV, §VTG of NMEA 0183 v4), with the **XOR
// seal checked**: a sentence that does not add up is not read, because a character lost in a long cable gives a number that looks like a
// latitude (docs/50).
#ifndef LUNOK_HAL_NMEA_H
#define LUNOK_HAL_NMEA_H

#include <stddef.h>
#include <stdint.h>

#include "hal/gps.h"

namespace hal {
namespace nmea {

// **What is learned from the cable**: what is known of the world (`GpsFix`), the sky of satellites, the sentence being read and the
// health counters. It is all that is needed and there is nothing of this board inside (docs/50).
struct State {
  GpsFix fix;
  // **The sky of the last GSV**, per satellite: the number, where it is and with how much force. A receiver can see up to thirty-two.
  GpsSatellite sky[32];
  uint8_t sky_count = 0;
  // **The ones this position uses, according to the GSA**: the GSA and the GSV are different sentences and arrive at different moments of the
  // cycle, that is, the mark is kept by number and the GSV puts it back (docs/50).
  uint8_t used_ids[32];
  uint8_t used_count = 0;
  // **The sentence being read**, which has to fit the longest of the NMEA ones (82 characters per the standard and the u-blox ones are
  // 80; one hundred and twelve is the margin of a line that arrives with garbage (docs/50).
  char line[112];
  size_t used = 0;
  uint8_t filling = 0;  // which point of the sky is being filled inside the GSV
  // **The health of the cable**: how many sentences have arrived with `$`, how many have passed the seal and how many have not (docs/30, docs/50).
  uint32_t sentences = 0;
  uint32_t good = 0;
  uint32_t bad = 0;
};

// **A state that knows nothing**, for a cable that has just been opened or that has been opened again at another rate (docs/50).
void reset(State& state);

// **A byte of the cable**: it returns `true` when the line has ended and has been looked at (well or badly), which is the moment when what is known
// may have changed. A line feed or a carriage return close the sentence (docs/50).
bool feed(State& state, char byte);

// **If the cable has said something that adds up**: a sentence with the seal right. It is the sign of «this is the good rate» when the driver
// tries two bauds —a wrong rate gives bytes, but gives none of them whole (docs/50).
bool heard_a_sentence(const State& state);

// **A whole sentence, looked at**: the half of `feed` that the driver can check without a cable. It is used in the tests and by whoever
// reads a sentence in another way (docs/85).
bool take(State& state, const char* sentence, size_t length);

}  // namespace nmea
}  // namespace hal

#endif  // LUNOK_HAL_NMEA_H
