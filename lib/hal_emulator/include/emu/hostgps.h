// **The GNSS of the phone** (26/12/2026, docs/85).
//
// The `android-device` model carries a receiver like the T5S3 does, and the one that is really there is the
// phone's: Android delivers its NMEA 0183 sentences —the same five the MIA-M10Q says— through
// `LocationManager.addNmeaListener`, and this band hands them to the parser the kernel already has
// (`hal::nmea`), so the fix, the satellites and the time of the sky come out of the same code that
// reads the cable of the board.
#ifndef LUNOK_EMU_HOSTGPS_H
#define LUNOK_EMU_HOSTGPS_H

#include <stddef.h>

namespace emu {

// **Turning the receiver on and off**: it is the `gps on` and `gps off` of the kernel, and here it is
// asking the phone for the sentences (or letting it go). False when the phone cannot give them: the app
// has no location permission, or the phone's location switch is off (docs/85).
bool gps_start();

void gps_stop();

// **The sentences that have arrived and have not been read yet**: they are copied into `out` and
// taken out of the band's buffer. A piece of a sentence is a piece of the stream —the parser is a
// byte stream and closes the line on the line feed— so a short buffer loses nothing (docs/85).
size_t gps_take(char* out, size_t cap);

}  // namespace emu

#endif  // LUNOK_EMU_HOSTGPS_H
