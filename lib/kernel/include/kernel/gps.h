// **The sky service in the kernel** (0.192.63, the owner: *«Make a GPS app … Create the system part, the lua legs and finally
// the app. Create a /gps [on|off] command»*).
//
// The module belongs to the HAL and nobody else knows what the sky is; here are the three things that **are not the driver's**: when it is read
// (this board does not have the receiver's interrupt, so somebody has to ask every so often), **who believes the time** —the
// Settings switch, and writing the clock and the RTC is a decision and not a reading— and the counter of what it costs (docs/30,
// docs/50, docs/60).
#ifndef LUNOK_KERNEL_GPS_H
#define LUNOK_KERNEL_GPS_H

#include <stddef.h>
#include <stdint.h>

#include "hal/hal.h"

namespace kernel {
namespace gps {

// Installs what Lua may ask for. False on a board with no receiver, and then `gps.*` answers `E_UNSUPPORTED` instead of making
// up a position (docs/30).
bool boot(hal::IPlatform& platform);

// **Whether this board looks at the sky**, which is the question the Settings page asks to leave the switch disabled (docs/30).
bool available();

// **Reading what the receiver has and, if the person asked for it, believing its time** (0.192.63): the turn of the kernel calls
// this once and it does nothing when the module is off; the fix that comes out is the one every door answers (docs/30, docs/50).
void poll();

// The switches: power the module, or leave it dark. `on` is remembered for the run, not across a reboot.
bool turn_on();
// **Turning it off is a person's job**: `turn_off` says the module is not wanted, and the watchdog does not turn it on again (0.192.90).
bool turn_off();
// **And close the wire without saying so**, which is what the watchdog does when the module goes quiet: the thread is let go and the next attempt
// probes it again, but the module is still wanted (docs/30, docs/50).
bool the_wire_gone();
bool powered();
// **Whether anyone is using it** (1.0.15 and 1.0.16, the owner: *«the GPS icon in the bar only when the GPS is in use»* and *«while lines
// are being received, it is active use»*): the module on, **the panel key open** and a reason to say it is working right now —the NMEA sentences that
// arrive, or a page that asked for the position or the sky map less than five seconds ago—. It is the question the bar icon asks:
// on means the receiver is doing the work for someone who can use it (docs/30, docs/50).
bool in_use();

// **What is known**: the last fix, the sky of satellites and the name of the module (docs/30).
bool fix(hal::GpsFix& out);
const hal::GpsSatellite* satellites(uint8_t& count);
bool caps(hal::GpsCaps& out);
const char* last_error();

// **What has been believed from the sky**, which is what the page shows as «synchronised … ago» (docs/30): **how many milliseconds it is** since the
// clock was set from a good date —an age and not a mark, so the page does not have to know when the board started—,
// or `-1` if it has never been done.
int64_t last_sync_ms();
// **How far the clock moved** in that synchronisation, in milliseconds (it can be negative). It is the number that says whether the
// board's clock was right or whether the sky had to tell it the time (docs/30, docs/60).
int64_t last_shift_ms();

}  // namespace gps
}  // namespace kernel

#endif  // LUNOK_KERNEL_GPS_H
