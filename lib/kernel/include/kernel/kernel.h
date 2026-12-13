#ifndef LUNOK_KERNEL_KERNEL_H
#define LUNOK_KERNEL_KERNEL_H

#include "hal/hal.h"
#include "pal/pal.h"

namespace kernel {

// Brings the system up on top of a board. Call after pal::init().
void boot(hal::IPlatform& platform);

// One turn of the main loop: wait for an event, dispatch it, drain the console.
void poll();

// **Whether the last sleep was a chip start, and it is asked once per turn** (0.190.68): on the board a deep sleep does not come back
// —the chip restarts and whoever comes next is a `boot`—, and the emulator's model cannot restart the process, so `poll` gives up the
// turn when this is true and **whoever carries the executable does the `boot` the chip would do on its own** (`main_host`; the flag is cleared by `boot` itself).
// What this fixes is the hole the owner pointed out: an emulator that carried on with the run from before a deep sleep did not read
// the sleep mark again, nor the clock, nor the saved session, and the person's page never came back (docs/50, docs/60, docs/85).
bool the_chip_restarted();

// **What woke the turn** (0.189.85): the two counts `stats` prints beside `kernel.loop`. A board that woke up twenty
// times was doing something; one that woke up five thousand was asking five thousand times whether anything had happened
// (docs/95).
void turns(uint32_t& with_event, uint32_t& on_timeout);

bool running();
void shutdown();

// The board the kernel is running on. Valid after boot().
hal::IPlatform& platform();

// **El pany del torn** (0.190.244): the glass, the interpreter and the app belong to the turn, and since the shell is a task of its own a line
// can arrive in the middle of a turn. This lock makes the two take turns instead of touching the same panel: the turn holds it for the whole
// turn and the shell holds it around the line it executes, so what was true when the shell lived inside the turn is still true
// (docs/30, docs/50). On the PC there is no task and the lock is the null one the host PAL makes.
pal::Lock the_turn();
void take_the_turn();
void give_the_turn();

// Runs one command line as if it had been typed. Used by the emulator's batch
// mode and by the tests. Returns false when the command failed or was unknown.
bool execute(const char* line);

// True while an app started from the shell is alive (it may be waiting for a
// promise between turns). Whoever drives the loop by hand has to keep calling
// poll() until this says false.
bool app_running();

// Reads the persistent alarms from the NVS and puts them back in the queue. It
// runs at boot, and the ones whose time has passed are fired by the next turns
// with their late_ms (docs/60). Exposed so a test can do a "reboot" without one.
void alarms_restore();

}  // namespace kernel

#endif  // LUNOK_KERNEL_KERNEL_H
