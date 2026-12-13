// **The screen that covers itself** (0.189.150): the lock app of the system, when it runs and who counts the minutes.
//
// The page itself is an app of the disk —`device_lock` of series— and this module only decides **when** it comes to the
// front: at the start of the board, when it comes back from a sleep, and after a while with nobody touching it. It is a
// module of its own and not a corner of `power` because what it measures is the hand of a person (a key, a finger, a byte
// on the console) and what it does is start an app, which is the shell's business (docs/30, docs/40, docs/60).
#ifndef LUNOK_KERNEL_LOCK_H
#define LUNOK_KERNEL_LOCK_H

#include <stdint.h>

#include "kernel/power.h"

namespace kernel {
namespace lock {

// **The start of the board** (0.189.159): the counter is set to nothing-has-happened-yet and **the page of the lock is the
// page of the boot**, if the switch of `cfg::lock_on` says so and the app it names is on the disk. It answers the app it put
// in front —`nullptr` when the glass is not covered, which is the answer that lets the kernel start the home app—, and the
// kernel calls it **before** the home app: the lock is the first thing a board shows and the page of the start comes after
// it, started by the lock itself (`device_lock` asks `cfg home` when it opens), because a home that starts behind the
// lock is a home that is not there when the lock opens (docs/30, docs/40, docs/90).
const char* boot();

// **A hand on the board**: a key that goes down, a finger on the glass, a byte on the console. Every one of them starts the
// counter of `lock after` again, which is the whole rule the owner asked for: *«This counter starts again when
// the user stops interacting with the board, does not touch physical buttons or the screen during this time»* (docs/30, docs/60).
// **And it says which hand it is** (0.190.77): the counter is `power`'s and the line that says why the board does not go to sleep needs the name
// of the thing that moved it (docs/60).
void note_activity();
void note_activity(power::Hand hand);

// **A sleep has come back**: the page goes up at the next turn. It is a flag and not a call because a light sleep returns
// inside `power::sleep`, with the kernel in the middle of a turn, and starting an app there would close the one in front
// from inside its own pause (docs/30, docs/60).
void note_a_wake();

// The turn: the flag of the wake and the counter of the idle minutes, one comparison each while the lock is off.
void poll();

// Whether the page of the lock is the one in front, which is what keeps the counter from asking for it twice.
bool locked();

// The page this module runs, or an empty text when `cfg` names none.
const char* app();

}  // namespace lock
}  // namespace kernel

#endif  // LUNOK_KERNEL_LOCK_H
