// **The hour and the zone of the machine this emulator runs on** (`--host-time`, docs/85): a board that a person has just
// switched on has the hour of a board nobody set —the one it kept, or none at all— and a zone of UTC, and the emulator
// starts as this PC: the hour is the clock's (hal_emulator.cpp) and the zone is written into the board's own store, the
// same key the page of the time zone saves (docs/60).
#ifndef LUNOK_EMU_HOSTTIME_H
#define LUNOK_EMU_HOSTTIME_H

#include <stdint.h>

#include "hal/hal.h"

namespace emu {

// The offset of this PC's clock against UTC at this moment, in minutes: the zone a person reads on their own clock,
// with its summer time, and not what a law says (docs/60).
int32_t host_tz_minutes();

// **The zone of this PC, in the store of the board**: the key and the text the page of the time zone saves
// (`cfg/tz` = `+01:00`), with the hour of summer off because the offset of the machine already carries it. Answers
// whether the store took it (docs/60, docs/85).
bool remember_host_zone(hal::IKeyValue* store);

}  // namespace emu

#endif  // LUNOK_EMU_HOSTTIME_H
