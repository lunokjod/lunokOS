# 60 · Time and alarms

## Two kinds of time

| | What for | Can it jump? |
|---|---|---|
| **Monotonic** (`IClock::monotonic_ms`) | Durations, deadlines, waits | No, never backwards |
| **Wall clock** (`IClock::epoch_ms`) | Dates, alarms, "6:00" | **Yes**, when a sync arrives |

Rule: to measure durations, always `sys.time_ms()`. `time.now()` is for telling a person what time it
is.

## Where the wall clock comes from

In order of preference:

1. **RTC chip with a battery** (M5Paper, DS3231 on the Grove…): it is the source of truth when it is
   there. **The Paper has one**: the BM8563 on I2C 0x51 with the coin cell, and that is why
   `time.caps().source` says `"rtc"` there and the time survives pulling the cable (docs/50). The
   ATOMs do not have one, and there the source is 2.
2. **SoC RTC**: it counts while there is power, and also during deep sleep. It is lost if the power
   is removed.
3. **NTP**: when there is a network. **There is no copy of the epoch in the NVS**: a board that has
   run out of power boots with `source` = `"none"` and the epoch at 0, which is the truth and not an
   estimate nobody measured. It corrects the offset and, if the offset is large, it jumps.
   **Since 31/10 it is real**: `net.ntp([server[, ms]])` from Lua and `ntp [server]` from the shell.
   It goes through the **request queue** like everything else (one thing at a time) and **does not
   leave the radio on** when it finishes —it closes it three seconds after the last job, and does not
   touch it at all if the person turned it on with `cfg wifi on` (0.197.0, docs/75)—. **It needs a
   network**: if the board is not on one, it refuses on the spot
   (`ntp: the board is not on a network`) instead of waiting for a deadline nobody can meet. On the
   board the client is lwip's `esp_sntp`, which sets the system clock itself and notifies through a
   notification callback; the kernel only tells the clock what time it is, so that both bands do the
   same (the emulator has a mock server that answers after `--wifi` ms). Test:
   `test_ntp_sets_the_clock`, which checks that `time: 0` no longer shows up.

`time.caps().source` says which one has been used: `"rtc"`, `"soc"` or `"none"`. `time.caps().synced`
is **always false today**: the code sets it to `false` and NTP, which is already there, does not move
it (docs/90).

**With no source and no sync**, the epoch boots at `0` and the system says so:
`time.caps().source` is `"none"`. An app that depends on the time must look at that before doing
anything strange.

## The alarm queue

A single list in RAM, **sorted from the nearest to the furthest**. They live together:

- app alarms (`alarm.at`, `alarm.after`),
- **app ticks** (`tick.every`, 0.192.60: the periodic call that only wants the board awake),
- kernel timers (internal waits, retries),
- and the next sleep wake.

From the list, **only the first one that can wake the board** is the one programmed in the hardware
(`alarms::next_wake_mono_ms()`, 0.192.60), and a tick can never wake it:

```
  now ──────────────────────────────────────────────────────────────▶
   [A: +2 s]  [B: +5 s]  [C: +1 min]  [D: +3 h]
       ▲
       └── this is the only thing asked of IClock::arm_wake()
```

When A happens, B is programmed. **A tick is not in the figure because it is not armed**: only the
turn of the loop looks at its time —which shortens its wait to the nearest tick's— and, if the board
goes to sleep, the tick stays there without doing anything and without counting any missed
repetition. Since 31/10 the clock of both bands **knows how to arm itself**: `alarm.caps().wake` is
`"yes"` or `"no"` (if this board can arm a wake), the ATOM programs the RTC timer and the emulator
moves its own clock. What the system still **does not** do is sleep on its own: the wake is used when
somebody has asked for `power.sleep`, which is what M6 has put there (docs/90).

This ordering is what makes the system have to manage only one alarm timer even when there are dozens
of alarms.

### A promise cannot be put there twice (0.189.172)

The queue holds eight and an app that arms again what it already had wastes it: two ten-minute alarms
with the same payload ring twice, and one that repeats and that the hook arms again **doubles on
every round** —one becomes two, two become four—. That is why `alarm.at` **asks before adding**
(`alarms::find_same`) and answers what is already there:

- the configuration is the **payload, the period and the two signals** (`raise`, `persist`), and in
  a one-shot alarm also **the time, compared to the second**;
- an alarm that repeats **has no time of its own** —it goes back into the queue at its next
  occurrence— and therefore the period and the payload are all its configuration;
- what the call returns is `id, true` and **nothing has been added**; the app decides whether that is
  what it wanted or whether it deletes the old one (`alarm.cancel`) and asks for a new one (docs/30).

And the small print this door uncovered: **`alarm.cancel` deletes only the alarms of whoever calls
it**, that is, an app that empties the queue must do it by looking at the `app` field of
`alarm.list()`. `battery` and `clock` did not look at it and opening them took away the notices of
`agenda` and `meteo`, which armed them again on the next load: what looked like a notice multiplying
was half a dozen apps promising themselves again what another one had deleted.

### And everything that happens to it, in the log (0.189.149)

The owner asked for it in these words: *"The log does not inform about alarms … When an alarm is
programmed I also want to see it and to which device it is sent or which method (whether it is an
internal counter or an RTC…)"*. Until today the queue only wrote when something went wrong, and the
working case —the app in the foreground with its `on_alarm`— was mute. Now there are these lines, all
with the `ALARM` tag:

| When | Line |
|---|---|
| An app puts one (`alarm.at`, `alarm.after`) | `zzalarm adds #2; 2 of 8, the nearest is #2 (zzalarm) in 3 s`, and below **one line per alarm** |
| An app removes one (`alarm.cancel`) | `zzalarm cancels #3; 2 of 8, the nearest is ...` |
| A removal that cannot be done | `zzalarm cannot cancel #3: it is not one of its alarms` |
| The kernel arms it in the hardware | `#2 armed on the clock chip for 19:13:30 on 2026-11-16 (3 s from now)` |
| A board that cannot wake itself | `#2 is kept by the turn of the loop: this board cannot wake itself, so it fires only while it is on` |
| It rings | `#2 fired for zzalarm, 0 ms late, 1 left in the queue`, and then how it was delivered |
| It boots with saved alarms | `1 restored from nvs`, and the whole queue |

**`armed on` is the answer to "which method"**: `the clock chip` is the Paper's BM8563 —its alarm
reaches the power circuit and its quartz counts, that is, it is the only one that brings a board back
with the power cut—, `the RTC timer of the SoC` is the chip's counter when there is no clock with a
battery, and **`the turn of the loop`** is the case that was not written and that matters the most:
on a board with no possible wake an alarm only rings with the board awake.

The text of each alarm is made by **the library** (`alarms::describe`) and not by the caller: the
fields are its own, and a second reader of the same `struct` is what disagrees the day a field
arrives. And the **`alarm`** command of the prompt says the same queue when a person wants to look at
it, with a line that only the prompt can give because it belongs to the clock and not to the queue:
`wake: the clock chip`, `wake: the RTC timer of the SoC` or `wake: nothing armed` (docs/30, docs/50).

## What an alarm is

```json
{ "id": 7, "app": "epub", "on": 1767225600, "repeat": "daily",
  "raise": false, "persist": true, "payload": "page 12", "missed": 0 }
```

It is saved to NVS (space `alarms`) when `persist` is true. Alarms **carry no code**: no functions,
no function names. When an alarm of app X expires, the system loads X and calls
`on_alarm(id, payload, meta)`. **The `payload` is not optional**: it is what the app receives from
what has rung, and an alarm with none is one that wakes the board without saying anything (0.190.7,
docs/30). This is what allows an alarm to survive a reboot and the death of the VM.

Limit: `alarm.caps().max` live alarms at once (a value to be fixed when the NVS space is measured).

## What happens when it expires

| Situation | What the kernel does |
|---|---|
| The owning app is in the foreground and has a task waiting | It delivers an **event**; the task sees it in `console`/`on_event` |
| The owning app is in the foreground but is computing | It waits for the next scheduling point (end of turn) |
| The owning app is not loaded | **Alarm window** |
| The owning app does not exist (uninstalled) | It is discarded, with a line in the log |

**And the alarms of an uninstalled app should not reach here** (0.189.157): `apps remove <id>` and
`admin.uninstall(id)` delete the folder **and the alarms of that app**, because an alarm that can only
serve to wake the board for a page that is not there is a wasted battery and a log that says `no
window (app gone or no on_alarm)` every day. The row above stays as a net: a card that lost the folder
from outside —an `rm` from the computer— has no path where to throw the deletion, and the system has
to digest it when it expires. **The alarms of an app that has only changed version are not touched**:
the queue belongs to the one who filled it and not to the one who reads it (docs/30, docs/40).

### The alarm window

1. It is checked that the free heap reaches the app's ceiling (`IPlatform::heap_limit_kb()`; if not,
   it is discarded with `E_NOMEM`).
2. The VM is created, the entry is loaded, `on_alarm(id, payload, meta)` is called.
3. A **shorter** budget than a foreground app's: it is a window, not a session.
4. The VM is destroyed. The foreground continues exactly where it was.

**And the page in front steps aside for the window and comes back when it has finished** (0.189.175,
the owner: *"the point of alarms is to notify the apps when it is time"*). With a single interpreter a
window cannot run on top of a live app, and this system's board has one whenever `cfg home` names an
app —the launcher—; until today the system refused it and the alarm of a background app was lost
entirely (`no window (app gone or no on_alarm)` every ten minutes, with the app well present on disk:
the owner's log of 18/11). What it does now:

- the page is closed **the way a `raise` closes it** —`on_pause`, `on_save`, `on_close` and its
  session on disk— and the prompt line is not said, because it has not gone away;
- the alarms that expire in the same turn share **a single stepping aside**, and the window does not
  touch the screen: the view is the one behind a picture (`ui.attach_under_a_picture`), because the
  page that has stepped aside is still there;
- the page comes back with `restore_app`, that is, with the `state` it saved a moment ago and not from
  zero — **and with the file it was opened with** (0.200.45, the owner: *"when an app is called by an
  alarm the epub reader goes back to the shelf"*): the page's path travels with the stepping aside,
  that is, the reader goes back to its book and the editor to its document, and without it a page went
  back to its first view —the shelf, in the reader— (docs/30). A `raise` that falls in between keeps
  the screen and the page that stepped aside does not come back;
- **and it comes back without drawing anything** (0.200.54, the owner: *"the EPUB puts 'Opening book'
  every few minutes because of the apps called by alarms … the epub should not show anything and the
  user would not notice anything"*). A window does not draw the screen, that is, the most normal thing
  is that what is there is **exactly the page that stepped aside**: the kernel counts the page's
  passes (`kernel::ui::page_paints()`, which does not count the band's) before and after the window,
  and if the number has not moved the view is attached again **without a wash**
  (`ui::attach_under_a_picture`) and the app receives `app.args.quiet` so that it composes the page
  and **does not present it** (`ui.forget_damage`, docs/30). The reader does not say `Opening book`
  again nor compose the screen: the person sees the same sheet where it was. **The log says it**:
  `the page of reader is back on … , and the glass is still its own`. If the window has drawn —a hook
  that draws should not do it, but the system does not trust it— the number has moved and the page is
  repainted as always.

**And the band does not lose the page's name** (0.200.71, the owner: *"the title bar loses the title
of the running app at some point"*): the stepping aside goes through `close_app`, which is the door of
an app that has ended and which empties the bar's title; since the window does not touch the band and
the return is silent, the name never came back and the screen stayed without a title until something
else repainted it. Now that door says that **the page comes back**
(`close_app(say, the_page_comes_back)`) and the name stays, and a silent return **does write the name
in the bar** —what `quiet` saves is the ink pass, not the name: the next paint of the band, the
minute's, puts the name there if the ink did not have it and pays nothing if it was already there—,
which is what made a return from a sleep leave the band with nobody's name in hand and the name in the
ink, and the first minute clean it (docs/30, docs/50).

The price is **a `state` save (1 kB) per window** and, since 0.200.54, **no repaint** when the window
has not drawn the screen (before, one was paid: the view came back with `ui::attach()`, which washes
the whole page, and the person saw the reader blink every ten minutes); a launcher's `apps` is not
written again because it has not changed (`does not park: the bytes on the disk are the ones it
has`). And **the band is not touched either**: the window's name in the bar was a whole ink pass
twice —the alarm's name and, on return, the page's— to leave the same thing. An app that is not a
launcher also steps aside —`agenda` goes back to the month with its shape—, because "when it is time"
is when it is time for all of them.

**And the price that remains per window is the VM's save and boot, not the screen** (0.200.54): the
two background alarms of this tree repeat every ten minutes each —`battery` and `meteo`, 600 s
both— and they are not aligned, that is, a page that is not the alarm's owner is closed and opened
again **about twelve times an hour** while the person is using it (reading, for example). Since
0.200.54 that is a kilobyte of `state` and one VM, and **no ink pass**: what the owner saw was the
repaint, and the repaint is what has been removed. With the board asleep nothing is paid: the wake
delivers the queue with an empty screen and does not move anybody aside. If one day the closing and
opening gets in the way, what must be moved is the pace of these background alarms or the act of
moving aside a page somebody is looking at; what must not be done is removing the stepping aside,
which is what made the samples exist.

**And a missed batch opens no window** (0.190.62, the owner: *"I see that when leaving sleep manually
both apps go through as if they had late alarms"*). `take_due` puts a repeating alarm back at its next
place when the board has eaten **whole periods**, and the delivery opened its window anyway: with
`battery` and `meteo` at ten minutes, a board that has been silent for an hour ran both apps in a row
—moving the page aside, loading the app, reading the sensor and opening it again— for a sample worth
the same in ten minutes. Now such an alarm, which also **does not ask for the foreground** (`raise`
false), is re-armed **in silence**: the log says `#N for meteo was missed K time(s) while the board
was down: it is re-armed and no page is opened`, and the app takes the sample the next time it is
opened —both do it when the page boots—. A person's alarm, which carries `raise`, is still shown even
if the board has been stopped for days. **That an alarm is missed is another question**, and the
wake's log answers it: `power: woke on the timer` or `… on the clock chip` means the board did get up
on time; a board that got up by the key when the queue had a time is the one to look at.

Inside the window: `console.is_foreground()` is `false` and writing to the console does nothing (it
stays in the log). **No call gives `E_NOTFOREGROUND`**: the code does not produce it anywhere and the
error table of `docs/30` has it marked as reserved.

Cost to be measured: every window pays the app's boot (creating the VM and loading the entry). That is
why an app that wants to be cheap in the background must make `on_alarm` not load half an app and
must keep its state on disk (`fs.data`).

**And what has rung is done inside the hook, not in the page's loop** (0.189.145, the owner: *"but do
the notices reach the app to do the collection of information?"*): a window calls `on_alarm` and
**destroys the VM right away**, that is, a hook that only leaves a flag so that the page's loop does
the work —what the first port of `Battery` did— leaves the work undone when the app is not in front,
which is the case of the whole night. The hook cannot wait, but a sample waits for nothing: it reads
the board, adds it to the list and writes the file. The second half is the one that is easy to forget:
**a window has read nothing**. The entry's top block has only run up to the guard
`if not console.is_foreground() then return end`, and therefore the hook must read the day's log
before adding the line to it, or it would save over it with a single one (docs/30, docs/45,
`apps/battery`).

What the hook **cannot** do is draw: the window has no page and what is on the screen belongs to the
foreground app. The loop only repaints what the hook has written, and the hook is not there to paint.

### Raising to the foreground

If the alarm carries `raise = true`, then, instead of a window that closes:

1. The foreground app closes cleanly: `on_pause()`, `on_save()`, `on_close()`, and its session on
   disk.
2. The alarm's app boots **like a real page** (`raise_app` → `run_app`), that is, with its `state`
   —the one of a page coming from a sleep, because the block is on disk— and with no relation to the
   VM of any window: **the window does not take part**.
3. And **it is told what has rung**: after the page's first turn, `on_alarm(id, payload, meta)` is
   called with the same entry and the same `meta.late_ms` it would have received in a window
   (0.190.7).

**Point 3 is what was missing, and the text that was here said something the code has never done**
(the paper project had written it: *"with the VM that was being used in the window"*, and the window
destroys its VM right away). Without this thread, an alarm with `raise` is an alarm that **says
nothing to the app**: the hook did not run, the page booted from zero and `armed`/`reminded_`/`fired`
—what the hook would have written— was not there. The log says it now with a line:

```
[I][ALARM] 4 raises zzraise
[I][ALARM] 4 told to zzraise in the page it raised (1 ms late)
```

And that is why **the payload is mandatory** (0.190.7, the owner: *"every alarm carries a payload that
is given to the app when it receives the alarm"*): in a window and in a `raise` the app has no state
of its own that remembers what was happening, and the payload is the only thing that reaches it. An
`alarm.at` without `payload` is refused with `E_INVAL` (docs/30).

## Missed alarms

If the system was off when it was time:

- On boot, all the expired alarms are replayed **in order**, with `meta.late_ms` saying how much they
  have been delayed and `meta.missed` how many repetitions have been lost. **And they are replayed
  before any page comes back** (0.189.175): the kernel delivers the queue between the prompt and the
  `power::boot` that brings the sleep's app back, that is, a board that wakes for a sample takes it
  with an empty screen —without moving anything aside and without repainting it— and the app where
  the person was is there afterwards.
- A `"daily"` repetition that has been missed for three days arrives **once**, not three times.
- The alarms that are replayed are treated like a normal alarm window, one after another — **unless
  they have lost whole periods and do not ask for the foreground** (0.190.62): then they are re-armed
  **in silence** and open no page, because a battery or weather sample is worth the same in ten
  minutes and taking the person's page through it is not what anybody asked for (docs/30, docs/45).

## Repetition

- `repeat = <seconds>` or `"daily"` (every day at the same local time).
- After firing, it is rescheduled to the next occurrence **even if the app has failed**.
- If `app.raise()` raises the app, the repetition stays programmed.
## How the board boots

**Before touching the screen, the system knows where it comes from** (0.189.180, the owner: *"Before touching the screen. you
have to know whether you come from a deepsleep, a new boot or a restart. Depending on where you come from the boot is done in
one way or another"*). There are three and not two —four since 0.200.70—, and the chip cannot tell them all:
`esp_sleep_get_wakeup_cause()` answers the same —"I have not slept"— to a board that is plugged in and to one that has
restarted. What distinguishes them is **the memory only the power takes away**: the RTC RAM, where the kernel leaves four
bytes at the beginning (`LUNK`, docs/70).

| Where it comes from | How it knows | What the boot does |
|---|---|---|
| **A new boot** (`new`) | the RTC RAM is empty: the battery has gone | the pages start from zero, the moments card and home |
| **A restart** (`restart`) | the RTC RAM has the mark: the power has not gone away (the button, a panic, `reboot`, a code upload) | the same as a new boot: it is a run that starts |
| **Back from a deep sleep** (`sleep`) | the note the sleep left in the store (`power/slept`), which is consumed with this boot | **the pages' `state` stays** (§ the `state` session of docs/30), **the start card is not repainted** —the screen has the sleep's image and what comes is the person's page— and `restore_session` brings the app back where it was |
| **A restart the system has asked for** (`silent`, 0.200.70) | the `power/silent` mark, which rules over the `/rtc` one because a restart leaves it too | like a sleep, and with one more thing: **nothing is painted** —the screen has the previous turn's `Please wait` sign and the page that comes back removes it— and the radio that did not fit is tried again before restoring the page (docs/75) |

The log says it with its own word before any paint:

```
[I][BOOT] a new run: the power came back
[I][BOOT] the chip restarted and the power never went away: a restart of the system
[I][BOOT] back from a deep sleep, woken by the timer of the chip: an alarm, nobody in front, the glass is not touched
```

**And a silent restart is the fourth case** (0.200.70) and the only one that does not come from outside: the kernel asks for it
when a radio does not fit in the memory, and what the next run must be able to do is say it and try the radio once more
without anybody noticing that the board has booted (docs/75).

**And a low battery is the exception of the card**: a board that comes back from a sleep with the battery below the mark does
show the drawing, because it is something the person must know and not a courtesy card (docs/30, docs/50). The emulator's
cycle and `--persist` are these three fake boots in a real run (docs/85).

### And the chip knows it too: the reset reason (0.190.68)

The owner: *"remember that the esp32 has states at boot, so the firmware will know whether it has woken normally or from a
deep sleep"*. The RTC RAM mark is **a hint of the system** —what the power-down left written—, and there is a second one
that is **the hardware's**: `esp_reset_reason()`, which the chip answers at every boot and which does not depend on any write
that could have failed. The kernel reads it as `hal::ResetCause` (`kPowerOn`, `kDeepSleep`, `kSoftware`, `kPanic`,
`kBrownout`, `kExternal`) through `IPlatform::reset_cause()`, and the two hints are crossed instead of choosing one:

| The chip says | The `power/slept` mark | What this boot is |
|---|---|---|
| `kDeepSleep` | it is there | **a return**, and it is the clean case: the board has not cut the power (the ATOM, the T-Koala, the T5, the emulator) |
| `kDeepSleep` | **it is not** there | **a return anyway**, and it is said in the log: the power-down's write did not arrive and the hardware has saved the run |
| `kPowerOn` | it is there | **a return**: it is the normal case of the Paper, which sleeps **cutting the power** and comes back as if it were plugged in (docs/50) |
| `kPowerOn` | it is not there | the power has come back; if the RTC RAM has the `LUNK` mark, a restart without a sleep |
| `kPanic`, `kBrownout`, `kSoftware`, `kExternal` | whatever | the restart line carries the reason: `the chip restarted and the power never went away: a panic` |

So **the mark rules when it is there and the chip rules when the mark has been lost**, which is exactly the hole a single
mark left open: an NVS that did not take the write is not a new boot, because what is on the screen and on disk is the
person's run. When the two hints do not say the same thing, the one that saves the run is the chip's and the log says it:

```
[W][BOOT] the chip came back from a deep sleep and the mark of the sleep is not in the store: this boot is a return anyway
```

The reset reason **does not replace** the mark, though, and this is what makes both things necessary: on the Paper deep sleep
is a power cut (its quartz clock starts the board again), and there `esp_reset_reason()` answers `power on` to a return as
good as any other.

**And waking up for an alarm is not waking up for a person** (0.189.182). The board that comes back from a sleep because the
chip has called it —`last_wake` answers `clock` or `timer`— finds the screen with nobody in front: the page that was there
waits. For this boot the system, in this order:

1. delivers the alarm queue (§"Missed alarms"), with the screen empty and without moving any page aside, which is what makes a
   sample be taken without having to repaint anything;
2. **does not bring the page back**: `restore_session` does not run and the session's registry stays in the NVS, unconsumed;
3. **does not ask about the lock nor boot home**: the `device_lock` card and the launcher are for a person, and what the board
   has come to do is not attend to one;
4. and at the first turn, when the hook has already run, **goes back down without painting anything**: neither the sleep image,
   nor the **paper wash** the T5S3 does at every boot —which since 0.192.37 is only paid when somebody is there or when a page
   comes to the front, and which otherwise left the panel **white** until the board was switched on (docs/50)—. The screen
   stays exactly with the image the sleep left on it, which is what a person will find when they come;
5. and **the touch controllers, as they were**: the *Wake on touch* switch is a preference and not a policy, that is,
   `power::boot` sets it on the board at every boot —this one too— and `arm_the_doors` reads it at every power-down: with the
   switch on the controller stays in the lowest-consumption mode and its line is a door of the sleep; with the switch off it
   sleeps (`writeCommand(0x05)`) and the board only comes back by the clock and by BOOT (docs/30, docs/50).

The page comes back with the next boot that is somebody's: the button's, a `reboot`'s, the cable's. It is the same sleep note
that makes the `state` not be erased (0.189.176), that is, the two things are one: *a board that goes down with home open and
comes back for an alarm has not lost home, it has only left it waiting*.

## Sleep

| Mode | Who decides it | What is saved |
|---|---|---|
| `light` | The app (`power.sleep`) | Nothing: the RAM is kept |
| `deep` | The app (`power.sleep`) or **the kernel** (the idle policy, §"Who arms the wake") | The session note (which app is in the foreground, with which file and at what time it must wake) in the NVS, the persistent alarms, **the sleep's mark** (`power/slept`) and **the apps' `state`, which this boot does not erase** (0.189.176) |

Before sleeping, the kernel goes through the open app's `on_pause()` and `on_save()`, and then programmes the alarm timer with
the queue's first alarm. When it wakes, it looks at the reason (`last_wake`) and continues from the normal boot: **the VM does
not survive a deep sleep**, it is rebuilt —and **the page's shape does**: the mark the sleep has left in the store makes the
boot not erase the apps' `state` (0.189.176, the owner: *"On returning from a deep sleep you must not erase the sessions
state"*), which is what makes `restore_session` bring the page back as it was and not from zero. The mark is consumed with this
boot: the next one, if it does not come from a sleep, starts the pages again (docs/30, docs/75).

**A light sleep can be cut by a button or by the next alarm.** The button was already there; the alarm is new: since the alarm
belongs to the system and must not queue behind an app that is sleeping, `kernel::power` lowers the sleep's deadline to the
nearest alarm. The promise closes the same way (`true`), and the app that needs the whole rest must ask for it again.

**And home is nobody working** (0.189.182, the owner: *"Why has the board not woken up? it was in deep sleep and it should have
done it"*). The idle policy refused to sleep while there was **any** app in the foreground, and this system's board has one
whenever `cfg home` names an app: that is, a board with a launcher never slept, its alarm found no sleep to wait for and the
ten-minute sample was not taken. Now the home page —and **only** the home one, the one that answers `cfg home`— is like the
prompt: it closes with its goodbyes and its session, like any other page, and the board goes. An app that is not home still
stops the policy, which is what "somebody is there" means.

**A deep sleep is not cut by anything.** If an app asks for a longer one than the next alarm, the board sleeps until its
deadline and the alarm is delivered late (`late_ms` says it): the sleep an app has asked for is a decision the board respects,
and not a promise the system can break on its own. What the system does do since 0.189.182 is its own path —going down alone
to the next alarm and coming back only for the window—, which is what happens when there is nobody on the board.

**The board says whether it does sleep, and not all of them do** (0.200.75, the owner: *"the m5-atom models (all) do not have
sleep, neither light nor deep, enabled, the shell calls are mockups and the lua calls return false. The system and the cfg
settings must agree with the esp32's lack of sleep"*): each board's identity answers `board::sleeps()` and from it come
`power.caps().sleep_light`, `power.caps().sleep_deep` and `power.caps().wake`. **On both ATOMs the three are false or empty**
(`wake: none`), that is, the prompt's `sleep` says this board does not sleep, `power` writes `sleep: none`, both Lua calls
return false, the idle policy does not go down there, the IDF's automatic sleep lock stays closed and the Battery tab of
Settings does not show any of the four sleep rows. On the rest of the bands both depths are there and `wake` says what it can
wake from (`"timer, clock, button"` on the Paper —the chip's time and the PWR key of the dial—, `"timer, clock, key and
glass"` on the T5S3). And the system **does** sleep on its own on the Paper, when there is an alarm pending and nobody is
using the board (§"Who arms the wake"); on boards without a clock chip it does not, because a character that arrives while it
sleeps is lost and there is no screen to say it.

**And the Paper's sleep has both doors** (0.190.11, the owner: *"set the deep sleep with alarm… Very well, but you have
removed the int of the physical buttons!!! I want both options"*): the deep sleep with a time armed the chip's clock and
**not** the key, because this board built its power object without any wake pin (`Esp32Power(-1)` since 0.7.0). Now it arms
both things —`ext0` on GPIO38, which is the dial's PWR key, and the BM8563's alarm—, that is, the board comes back at the time
it was asked **and** at a person's key. On battery the power goes away earlier and the PWR key is the power chip's, which is
how this board has always been switched on (docs/50).

## The speed of the processor: 160 at rest and two windows (0.179.38)

**The CPU is the same decision as the sleep** —energy— and it is taken in the kernel and not inside an app: the board says
which steps it has (80, 160 and 240) and another number is refused instead of being rounded.

**Since 0.190.175 the clock is moved by the chip's `esp_pm`** (the owner: *"the cpu can scale itself in esp_idf... enable the
option and adapt what we have done manually of scaling"*). What this system says is not a step but **when it wants the
ceiling**, and the chip goes from the floor to the ceiling by its own load between two locks:

| Moment | Speed | Who says it |
|---|---|---|
| Boot and the start of an app | **the ceiling of the range** (240 by default) | `power::hold_cpu(kBusyMhz, …)` → the `ESP_PM_CPU_FREQ_MAX` lock |
| An image, a font, an epub | **the ceiling**, while the work lasts | `power::work_cpu(…)`, the same lock |
| Sending to the panel, waiting for the ink, writing to the card | **the floor of the range** (80 by default) | `power::wait_cpu(…)`, the lock released |
| The rest | **whatever the chip chooses** between the floor and the ceiling | `esp_pm`, by the tasks' load |
| With scaling off | **`Speed:` and nothing else** | `esp_pm_configure({min = max = Speed})` |

**The floor and the ceiling are what the person allows**: `Allow 80 MHz` and `Allow 240 MHz` in Settings→CPU (the middle one
left in 0.190.175: the chip decides the in-between frequencies, and one that cannot be allowed or forbidden is not a setting).

- **Two doors and not one: work and waiting** (0.190.26, the owner: *"If Automatic scaling is enabled: when loading an image,
  go up to 240; when loading an epub, 240; when loading a font, 240; when sending data to the eink use 80"*).
  `power::work_cpu` is what the chip has **to compute** —decoding an image, converting a font, the `layout` of an epub page
  and the glyphs of each line, which is what loading a real book does— and `power::wait_cpu` is what the chip has **to wait**
  for: the panel bus, the ink, the card. The difference is not of degree but of nature, and that is why they are two functions
  and not a number every call guesses. **Both only rule with automatic scaling on**: whoever has fixed a step by hand wants it
  fixed, and that is the promise of `power cpu`.
- **And sending to the panel goes down to 80 even if the `gather` is work**: the rows read from the image cost about three
  times more at 80 (99 ms against ~300 on a page), but the panel takes 783 ms to ink anyway and the current of the top step is
  paid by nobody. The real number is in `docs/95` (D-5).

- **The window is a chip counter and not a kernel clock** (0.190.175): `hold_cpu(mhz, ms, why)` takes or releases the
  `ESP_PM_CPU_FREQ_MAX` lock, and the chip counts those that hold it. **The `ms` no longer does anything**: a window that had
  to expire in a kernel turn was a number that had to be big enough not to go down in the middle of a decode and small enough
  not to stay up for nothing, and what closes it now is the `rest_cpu` or the `wait_cpu` that comes after (docs/50).
- **What somebody asks for rules over the rest**: `power cpu <mhz>` on the console and `power.cpu(mhz)` from Lua fix **the
  floor and the ceiling at once** (a range of a single value) and turn automatic scaling off. So a person who lowers the board
  to 80 to measure does not find that the next app takes it up again.
- **And there are boards where there is nothing to choose** (0.190.227, the owner: *"Disable Dynamic Frequency Scaling for the
  M5 Atom Lite and the M5 Atom Matrix. Only for these two models. May they always run at 240Mhz"*): the Lite and the Matrix say
  `board::scales_the_clock() == false` and the kernel leaves them the range in a single number, 240, with **the light sleep
  intact** —the chip sleeps between turns all the same and what it does not do is run at half power—. `power cpu 160` and
  `power auto on` answer there that this board does not scale and change nothing; whatever is stored of speed and of policy
  **is not read and is not erased** (docs/50).
- **The changes are seen in the log**, every single one, with the number there was before and the reason:
  `[I][POWER] cpu 240 MHz from 160 (an app is starting)`, and the closing of the window
  `[I][POWER] cpu 160 MHz from 240 (the load is over)`. A speed the chip does not accept comes out as a warning and says which
  one it is running at. **The boot line is there even if the chip already boots at 240**: the policy belongs to the system and
  is not a coincidence of the default value.
- **Why 160 and not 80**: below 80 the APB goes down with the CPU and no peripheral of the core is reconfigured (docs/30),
  that is, the serial port would come out with the wrong baud. 160 is this board's real rest, and the two windows are the
  moments when the work is, in advance, heavy: mounting the system and compiling and starting a Lua interpreter.
- **`load`: the load in three words** (0.189.93, the owner: *"make a command that gives the value low, normal or high and we
  will use this value to adjust the 3 CPU speeds 80, 160, 240"*). It is **what the kernel works minus what it waits** inside a
  250 ms window —`kernel.loop` minus `queue.wait`—, because a board that spends its life in `queue.wait` is stopped with the
  counter running and its load is zero even if it does thousands of turns (the first draft of the line said ninety-one per
  cent on a page that did nothing). It answers `low` below 20 %, `normal` between 20 and 60 and `high` above 60, **with five
  points of band at each threshold** because a clock that moves at every turn costs more than it saves, and the percentage
  goes next to the word (`low (2.7 %)`) because a word without a number cannot be tuned. `power::load_of()` is the decision
  alone and pure, and the shell's suite holds it without a board. **And a page can read it** (0.192.48): `power.load()` is the
  same window said in tenths of a point and with the word behind it, and calling it is what makes it move forward —what an app
  must show when it samples is not the number of the last time the policy asked, but what has happened since its previous
  sample—, which is what the `Load` tab of the `Stats` app does every ten seconds (docs/30, docs/45).
- **And the minute's trend is what moves the CPU, alone** (0.189.95, the owner: *"do not change the frequency so often...
  Save samples, for a minute: if the trend is up, raise the CPU; if it is down, lower it; if it is similar, stay as you
  are"*). **`low` is 80 MHz, `normal` 160 and `high` 240**, and the clock does not move for one reading but for a **trend**:
  one sample every two seconds —thirty, thirty bytes— and the average of the **last fifteen against the fifteen before**.
  If the average has gone up ten points or more, **one step up** (80→160, 160→240); if it has gone down ten points, **one
  step down**; if not, **nothing**. Never two steps in the same turn: the following minute is what says whether the first was
  worth it.
  - **One decision per sample and not per turn** (0.189.96): the clock can move at most once every two seconds however many
    turns the board takes in between, and **the closing of a window moves nothing**: a window is a loan of the top step while
    the work lasts and the governor is what decides after it. Before, every paint did `240→160` when the window closed and
    `160→240` on the next paint, and the log of a page that repaints was a list of comings and goings (the owner, with the log
    in front: *"it is too fast"*). **And a step that is already the one there is not said**: half the log was `cpu 240 MHz
    from 240 (a paint)`.
  - **If the trend is flat, the half-minute average level rules**: below ten per cent the board is stopped and goes down to
    the lower step in a single movement, above fifty it is working and goes up to the upper one; in between, it is not
    touched. The trend always rules over the level.
  - A window rules as before (boot, start of an app, paint), and `power auto on` starts a new minute.
  - `load` still answers the **reading** of the 250 ms window (and its percentage), which is what is looked at to adjust the
    thresholds; the governor looks at the series.
  - **A window rules over the governor**: boot, the start of an app and **a paint** ask for 240 in advance (`hold_cpu`), and
    lowering the speed in the middle of one of these things is making them slower to save what was not being spent. When the
    window closes, the governor is the one that says the step back.
  - **`power cpu <mhz>` stops the policy** and says so in the log line (*"asked, the automatic scaling is off"*): whoever
    fixes a step does it to measure something, and a governor that undid it two hundred and fifty milliseconds later could
    never be measured. **`power auto`** says whether it is on and **`power auto on|off`** turns it on again, and turns it on
    again by setting the board to the step the load says in the same line.
  - **Going down is what is saved**: the board that does nothing goes down to 80 instead of staying at 160, which is where the
    two-window policy left it (docs/95).

## The cable console rules over the sleep (0.190.184)

The owner: *"The lunokOS shell has an inactivity timer. If you have not typed anything for 5 minutes or something is received
the session closes […] At this moment the lock or whatever is released so that idf can keep doing lightsleeps"*, and *"the
lightsleep could be stopped simply with a mutex or something like that right?"*. Yes, and it is the `ESP_PM_NO_LIGHT_SLEEP`
lock of power management: `IPower::hold_no_light_sleep`, with a counter, taken while the cable console has an open session and
released when it closes.

- **Why it was needed**: a light sleep stops the clocks and waking up through the UART is slow, that is, **the characters that
  arrive while the chip is coming back are lost** and a key "does not arrive". And on top of that the log fills with
  `5085 light sleep(s), 195673 ms in all`.
- **The trap, and how it is solved**: an open session means a chip that never sleeps, and the prompt has existed since the
  boot. That is why **the cable boots with the session closed** —`the session is closed: press Enter to open one`— and the chip
  takes naps straight away; whoever wants the prompt presses Enter, and the lock is taken again.
- **The timer is five minutes** (`kConsoleSessionIdleMs`) and the turn looks at it (`shell::poll_idle`). An app in the
  foreground does not count as inactivity. After the five minutes the session closes with the usual line and the lock is
  released.
- **Only on the cable**: `IConsole::virtual_terminal()` is true in the emulator and on the screen console, which keep the
  bytes in a queue and lose none of them. So the lock is never taken there, and no test has to start by pressing Enter.
- **And the ten-second gate stays** (`console_gate_ms`): it is another thing —the **turn's** lock, which decides whether a
  given wait is spent sleeping— and the lock is the whole session's.
- **The log no longer comes out through the cable** (0.190.185, the owner: *"make the log not be sent to the serial. that is
  what the log command is for"*): the log's mirror opens alone only where the console is not the cable, and on the port the
  lines are asked for with `log` (the circle) or with `log follow` (live, until Control+C or a single Escape). It is the same
  decision as the lock, taken with the same predicate, and the reason is the usual one: **the cable belongs to a person** and a
  trace in the middle of what they are writing is what makes them lose what they were saying. An `[E]` line does reach there
  always; a board that does not get to paint the prompt has no `log` to ask.
## Waits are spent asleep (0.190.63)

The owner: *"[X] Light sleep instead of wait. Apply lightSleep wherever you can"*. The system spends half its life waiting, and
waiting with the processor awake is the current easiest to save on this board. With the **Light sleep instead of wait** switch
of the Battery tab on —`cfg.nap on|off`, `cfg.nap()`, and it comes by default—, the **kernel turn's** wait (`kernel::poll`,
whatever arrives in the queue up to one second when there is no app) is a **light sleep**, and what undoes it is a key, the
finger, the console or the timer.

**And since 0.190.178 the chip sleeps on its own** (the owner: *"let's enable idf's automatic lightsleep"*): the nap is not asked
for by the kernel but by the chip's power management, which stops the processor when the scheduler runs out of work. **What is
still this system's is the question**: `esp_pm_register_skip_light_sleep_callback` calls the lock before every automatic sleep
—`the_doors_are_shut()` on the board—, and the lock is only open when `power::open_the_sleep` has asked all the usual questions
and has armed the board's doors. So the quiet is still decided by `kernel::power` and what changes is who does the nap: the IDF,
which looks at the next timer and **compensates the tick** the sleep has eaten (an `esp_light_sleep_start` called by hand leaves
it behind).

**And the lock protects for free what before had to be protected by hand**: the ink of a paint, a console that has not fallen
silent yet and a port lent to an app wait **outside the turn**, where the lock is shut, that is, none of them has to know that
the sleep exists.

**And it only sleeps in the turn** (0.190.69): the ink of the glass (`splash::settle`) and the card's margin
(`power::settle_before_leaving`) are awake waits, and now they are because the lock is shut and not because nobody sleeps there.
Those are the last seconds before the current goes and a wait with a frame or a write in flight, and the night of the 20/11 the
Paper hung on its way down with exactly one of them behind it. The kernel turn is where the board spends its time, where there is
no transaction halfway and where a nap that goes wrong costs a turn (docs/50, docs/75).

- **The sleep is light and not a reset**: the RAM, the interpreter, the page and the `state` are there on return, that is,
  nothing has to be saved nor any app opened again; what stops are the clocks.
- **And the nap's scale is no longer there** (0.190.181, the owner seeing the ATOM's log: *"Had we not agreed that this was a
  thing of the past? […] That now esp_idf managed the lightSleep?"*). 0.190.63 was born with a scale —forty milliseconds and
  doubling up to a second— because back then it was the kernel that asked for the nap and had to choose its length. Since
  0.190.178 the nap is done by power management inside the `pop`, and the length is given by **the turn's `wait`** and the next
  timer the IDF looks at: the scale decided nothing —`min(wait, scale)` always gave the `wait`— and it kept going up. The
  owner's log showed it in two consecutive lines: `163 light sleep(s), 5026 ms in all` (thirty milliseconds each) and, below,
  `the nap is at its ceiling: 1000 ms a turn`. **The second was a lie** and the ceiling line has left with the scale.
- **The hand rules over the nap, and the ten-millisecond cap stays** (0.190.71). 0.190.70 removed it taking for granted that
  the key and the finger would wake the light sleep; **on the Paper they did not** and the board was left at one second per turn
  with the touch read once per second. A board that cannot answer a finger cannot sleep.
- **The touch was not dying of latency: it was dying because the nap turned its line around** (0.190.74). `gpio_wakeup_enable()`
  writes the pin's **`int_type`** —it arms it by level— and `gpio_wakeup_disable()` does not put it back, that is, the GT911's
  falling edge was left turned into a level interrupt. It was the same at one second (0.190.70) as at forty milliseconds
  (0.190.72): it was not the wait, it was the line. Now every armed line is saved with its type and is put back on leaving, and
  after a nap the panel is armed again (`ITouch::rearm`). The turn waits **forty milliseconds** sleeping, which is what a finger
  does not notice.
- **And the rearming is a single door, for the three light sleeps** (0.200.55, the owner: *"review all the sleep-off paths (there
  should be a single path!)"*). Until this version the call lived in the kernel's loop and was **tied to "Wake on touch"**, that
  is, a nap —which arms the glass's line always— was only fully undone if the person had turned that switch on; and the light
  sleep an app asks for never undid it. Now the question is one (`power::the_glass_has_woken_up`) and the three exits ask it: the
  nap's `close_the_sleep`, the fallback path when the chip does not take the lock, and `request_sleep` for the explicit
  `sleep light`. The table of the five sleep paths is in docs/50.
- **And that is why there is `power nap [ms]`**: it asks for a one-second light sleep and says what has woken it (`a nap of 987
  ms ended by a key or the glass`, or that the chip has not taken it). It is the instrument that says whether this board's glass
  is a door of the light sleep, which is what decides whether the turn can wait for it. And a batch of naps **says itself every
  ten seconds of sleep** (`250 nap(s), 41000 ms asleep, and nothing has happened`), because the line that only came out when a
  hand closed it was never seen by a quiet board (docs/50, docs/95).
- **The doors are the board's** and `IPower::can_nap()` decides them: on the Paper, the dial's key, **the GT911's line** and the
  console; on the ATOMs and the T-Koala, the key and the console; on the T5 E-Paper S3 Pro **no**, because its console is the
  chip's USB and a light sleep would stop it; on the emulator neither, because the PC does not sleep (docs/50).
- **The console is the door that cannot be lost**: if the chip cannot take it (`esp_sleep_enable_uart_wakeup`), it does not
  sleep. A nap that eats what a person is writing is worse than saving nothing.
- **And with a person at the console it does not sleep** (0.190.75, the owner: *"The serial port is unusable if it does
  LightSleeps… If the serial port is in use do not use lightSleep"*). The first byte wakes the chip, but those that arrive while
  it is getting up are lost and a line written by hand comes out cut: the nap is only asked for with **ten seconds of silence**
  on the line and with the port not lent to any app (`serial::claimed()`).
- **And with a finger on the glass it does not sleep, whatever happens** (0.190.87, the owner: *"while the finger touches the
  screen you must also temporarily disable the LightSleep to avoid having problems with the readings until the finger lifts"*).
  An armed door only says that the chip will wake: the touch frame arrives all the same when the chip wakes, and a reading that
  falls inside the sleep is lost —and a lost reading on top of a finger is a touch that does not arrive or that arrives twice—.
  `touch::poll` tells `power` that there is a contact (`power::note_a_finger`) and the nap stays silent until the glass has been
  a whole scan with nobody (`note_a_finger(false)`), which is the same signal that lifts the contact. It works with the Light
  sleep on and with the DeepSleep pressed by an app: what rules is the finger (docs/30, docs/50).
- **And the finger also rules over the speed** (0.190.87): while it is there, the governor has nothing to say and the board works
  at the top —a still finger on a panel that only warns of changes looks like a board without work, and lowering its speed is
  making it wait for the page just when it is waiting for it—. With scaling off nothing moves: the step the person has chosen
  rules (docs/50).
- **And only a door that is shut now is armed** (0.190.69, the owner's log of 20/11: *"the chip did not take the nap (259) … And
  it hangs"*). The 259 was `ESP_ERR_SLEEP_REJECT`: a level door that is already low makes the chip **refuse** the whole nap, and
  the GT911's line is low while there is a contact —that is, the nap was refused again and again without ever sleeping—. Now the
  level is looked at before arming (`gpio_get_level`), the result is said by `esp_sleep_get_wakeup_cause()` and the time lived
  —the number `esp_light_sleep_start()` returns **is not** an `ESP_OK`, it is the wake's reason—, and a board that has said no
  three times stops asking by saying it once: `no more light sleeps in this run: the waits are spent awake` (docs/50, docs/95).
- **And no arming survives the nap**: on leaving, all the doors and the timer's count are undone, because the deep sleep arms
  what it wants and must not inherit anything (docs/50).
- **And in the log it is seen, and since 0.190.74 it is seen by itself**: the boot line says whether the board naps, `a nap of
  987 ms ended by a key or the glass` says how long it has lasted and what has cut it, and every **five seconds of sleep** `250
  nap(s), 10000 ms asleep, and nothing has happened` comes out — what before was only said when a hand closed the batch, and a
  quiet board never closed it (the owner: *"I WANT TO KNOW WHEN THERE IS LIGHTSLEEP IN THE SYSTEM AND THE REASON"*). Three lines
  and none of them per turn, because a nap per second would fill the system's log:

  ```
  [I][POWER] light sleep instead of wait: the waits are spent asleep, and a key, the glass or the console wakes the chip
  [D][POWER] a nap of 37 ms ended by the console
  [D][POWER] 12 nap(s) in a row, 4200 ms asleep, and now something has happened
  ```

  the first is **one per boot** and says whether the board naps (or that the switch is on and the board takes none); the second
  comes out **only when a nap ends before its time** —a key, the finger or the console— and says which door it was and how many
  milliseconds it lasted, which is what explains a touch that seems slow; and the third **closes a batch** when a hand moves the
  board, with how many naps in a row and how many milliseconds asleep (below a second it is not said). When the scale reaches the
  ceiling a single line comes out: `the nap is at its ceiling: 1000 ms a turn while nothing happens`.

## Precision

| What | Value |
|---|---|
| Granularity of the queue | 1 ms in RAM |
| Precision of the delivery | **Measured on the board on 31/10**: an alarm at 2 s received with the system awake comes out **`late 0 ms`** on the Paper. In sleep it is **pending**: with the cable attached the sleep is the chip's and the number still carries the cost of booting. In the emulator, `late 3 ms` (30/10) |
| Alarms with the system awake but busy | At most, one kernel turn |

No precision number is promised until it is measured on the board, and when it is measured it must be said
with what it has been measured.
## Who arms the wake-up: the most exact clock there is

**Sleeping is the only way to save battery**, and everything that lengthens the awake time is a
cost. That is why there is a rule, and it is not a matter of taste:

> **The wake-up is armed by the most exact clock the board has.** If there is a real clock with its
> alarm (the BM8563 of the Paper), it must arm it; the chip's RTC timer is what is there when there
> is none, not what is preferred.

Why, with the numbers at hand and the ones missing:

- The ESP32 sleep timer counts with the **internal RC oscillator** of this build
  (`CONFIG_ESP32_RTC_CLK_SRC_INT_RC=y`, and no board of the project has the 32 kHz one), so it
  **drifts**. The clock while the system is awake does not drift (it runs on the APB crystal): what
  drifts is **how long the sleep lasted**.
- A drifting wake-up forces the board to **wake earlier** to make sure it gets there on time, and
  every extra minute awake is battery that has not been saved. The BM8563 runs on a **quartz
  crystal**, and its alarm **can be used**, but not to wake the chip: its `INT` does not reach any
  GPIO, it goes to the power circuit, so what it does is **switch the board fully off and switch it
  back on** at the requested hour (docs/50, "Switching off for real"). With the chip's clock arming
  the wake-up, margin is needed; with the BM8563, the margin can be removed —when it is measured.
- **How much it drifts is not measured**, and that is why it is a pending job with its own criterion
  (docs/90): a ten-minute deep sleep and comparing the requested hour with the one on return, which
  the clock that does not drift gives. **The number measures itself and is stored**: the kernel
  compares the hour at which the sleep was due back with the one the clock gives on waking, says it
  on the console and leaves it in the NVS, and `power last` shows it again once the line has gone.
  What is missing is the ten-minute sleep on this board, not the mechanism.
- **`power last` says the last measurement, not the best one**: `+1234 ms (timer)` means the sleep
  ended a second and a quarter after the requested hour, and the parenthesis says what woke it.
  `(clock)` is the best case: the board was **off** and the quartz clock's alarm switched it back on
  (docs/50).
- **A sleep that does not reach its hour is not a measurement, and it is said so**
  (`(timer, cut short)`, 31/10). If what brings the board back is neither the timer nor the chip's
  alarm —a finger on the button, a cable that has been plugged in, a power supply that blinked—, the
  sleep has not arrived anywhere and the number is only **how much earlier** it was cut: the console
  says `the sleep was cut short by …` and the parenthesis carries `cut short`, because a precision
  measured on a sleep that never happened would be a lie about the clock. It came out on the screen
  on 31/10: a 300 s sleep came back at 56 s with the cause unowned and the kernel presented it as a
  drift of `−243 530 ms`, which is what a broken board looks like and was a board that had not got
  to prove anything.
  **And a person coming back is not a cut** (0.190.67): a key or a finger on the screen is the door
  the board has for a person and not a fault, so `kOther` and `kTouch` say
  `a button/glass woke the board, N ms before its hour, and nothing is measured` and **write
  nothing to `power last`**, because the clock had nothing to prove. The emulator log of 20/11 with
  the chip really asleep is what showed it: `the sleep was cut short by the glass, 69347 ms before
  the hour it was given` for a board that had done exactly what it had been asked.
- **The boot is not part of the clock's error** (`hal::wake_error_ms`, 31/10). A board that resets
  does not report at the moment of waking: before that there is the bootloader, the banner, the
  flash, the card and the settings, and that is **about a second of firmware**. On the Paper, a
  20 s sleep came out `+1 191 ms` and `+1 236 ms` in two rounds, which is **6 %** and is not: it is
  the firmware counting itself. The kernel now **subtracts the time since boot** (`monotonic_ms`)
  when the wake-up comes from a real sleep, and leaves the number clean. What remains inside is the
  bootloader, which is measured separately (`docs/95`, E-3).
- **A negative number is not an error: it is the chip's RC** (19/11). The wake-up of a sleep that
  does not cut the power is counted by the **SoC timer**, and its slow clock is the board's RC
  oscillator —not a quartz crystal—, which is half a per cent. In the log of 19/11:
  `woke on the timer, -2182 ms` in a 493 s sleep is a **−0.44 %**, and what looks like a
  contradiction with the `#1 fired … 1689 ms late` is not: **−2 182 + 3 871 of boot = +1 689**. So
  the board woke 2.2 s early (the RC) and the alarm was delivered 1.7 s late because the boot costs
  almost four seconds. The quartz crystal is in the clock chip, and with the battery it is the one
  that counts (`(clock)` in `power last`); with the cable, the power does not go away and what counts
  is the RC (docs/50, docs/95).

What this **does not** change: the queue is still software (`lib/alarms`), because an alarm here is
an object —owner, payload, repetition, `late_ms`, persistence— and a register inside a clock chip
knows nothing about that. The hardware has a single job: **wake the chip at the exact moment**. And
the queue already arms **a single** alarm, which is exactly what the clock chip can do.

How it stands today:

1. **The `INT` is not a GPIO, but it is wired**: it goes to the power circuit, so it does not serve
   to wake the chip but to **switch the board back on**. When the Paper has to sleep, it arms the
   alarm (`Bm8563::arm_at`) and lowers GPIO2: the board really switches off (`deep_powers_off()` is
   true on this board, docs/50).
2. **It is the system that decides it, not an app.** The kernel, on every turn, checks whether there
   is a pending alarm and, if nobody is using it, **switches off until that alarm**
   (`kernel::power`). So an app's alarm on a board with a clock is no longer woken by a software
   timer: the quartz crystal counts it. The chip has two ways of giving notice and the most exact
   one that arrives is used (docs/50): the chip's countdown goes **to the second** up to
   4 h 15 min, the clock alarm goes to the minute beyond that, and a wait of more than a day is
   armed **in rounds** —the board wakes early, finds nothing and arms again—, so the quartz crystal
   counts **all** the waits. The numbers of the policy, which are decisions and not measurements:
   **the quiet that the person chooses** in *Sleep after* —five, ten or fifteen minutes since
   0.190.13—, a minimum wait of **twenty seconds** (it was ten until 0.190.20: going down alone
   costs more) and no app or `keep_awake` in between. `power idle off` disables it while a person
   works at the prompt.

   **And the question was the wrong one** (0.190.272, the owner: *"the M5Paper works great and
   switches off/deep sleeps, this version does not seem to do it well. Neither do the timers to
   switch off the backlight and enter deep sleep when there is inactivity"*). `idle_sleep` started
   by looking at `deep_powers_off()`, which says **how** the board goes down —a real power off, with
   the chip's clock switching it back on, which is the Paper—, and the T5 E-Paper S3 Pro answered no
   because its deep sleep is an ESP32 sleep: **its policy never slept**, and neither *Sleep after*
   nor the light's breathing had anything to do there. Now the question is `can_sleep_on_idle()`
   —"does this board save if it goes down?"—, which by default is worth the same as before and which
   the T5 answers yes to; what decides afterwards is what was already there: the door to come back.
   **And the T5's answer stayed written and not put in place** (0.190.293, the owner: *"the T5S3
   board still does not go to sleep when the timeout says so"*): that same sentence said that the T5
   answers yes and the `T5Power` class did not have the `can_sleep_on_idle` `override`, so the stock
   answer —the one of `deep_powers_off`, false on this board— was the one that arrived and the timer
   triggered nothing. Now it is there, and it is `true`: going down saves (light at zero, TPS65185
   rails down, screen at rest and chip stopped) and the doors back are three (the BOOT, the chip's
   clock and the finger). **And the light had the same error**: `Dim when idle` asked that the cable
   not be charging, so on the T5 —which can say so through the BQ25896— the screen never switched
   off with the cable plugged in; on the M5Paper it was not seen because its `battery()` cannot say
   whether it is charging. Now the quiet counter rules over the breathing, and the breathing stops
   with the black (docs/50).

   **And "nobody is using it" was only the console** (0.190.5, the owner: *"it seems to fall asleep
   almost immediately... why?"*). The silence counter was moved by the terminal keys and nothing
   else: a finger on the screen —the system card, a launcher page, the keyboard band— and a key of
   the dial did not count, so the board switched off under the hand that was using it. Now **a frame
   with a finger on it and a key going down are the board in use** (`power::note_activity`, the same
   notice the lock already received, 0.189.150), and **the system card wakes the board while it is
   out**: while it is open the app does not even run (`kernel.cpp`), so there the board belongs to
   the system and a person is reading it; switching off there takes the card away and draws the
   sleep image on top of what the person had just opened (docs/30, docs/50, docs/90).

   **And it can be switched off from Settings** (0.190.5): *Sleep when idle*, in the **Battery** tab
   of the settings panel (`cfg.sleep`, or `cfg sleep on|off` at the prompt). It is a setting and not
   a law because there are afternoons when a person wants the board awake —a demo, a measurement
   session, an app writing a log—, the answer is stored and the boot reads it again; `power idle
   off` is still the switch of the run. **And the quiet counter starts at zero on every boot** and
   it is moved by the three things that are a hand on the board: a console byte, a frame with a
   finger on it and a dial key going down (docs/30, docs/90).

   **And the counter is ONE** (0.190.9, the owner: *"the idle counter is the same as the one that
   makes the device lock fire… Do not waste time and memory on several counters"*): the deep sleep
   and the screen lock asked the same thing with two different numbers, and now there is
   `power::quiet_ms()`, which is what both read —and what an app reads with `sys.idle_ms()`—. The
   three rules are the owner's and are in the same place: **a boot restarts the counter**, **a
   physical key restarts it** and **a finger on the screen restarts it**, and **the board only
   switches off when the quiet reaches the time chosen in the dropdown**: with five minutes, five
   minutes, and not the ten seconds there used to be. **The three times are 5, 10 and 15 minutes**
   (0.190.13, the owner: *"Rectify the DeepSleep times, put 5,10,15 minutes"*), the same as the lock,
   so a person can choose that the lock arrives before the sleep —5 for the lock and 15 for the
   sleep—, which is the order that makes sense. The only thing that does not wait for the counter is
   a resumption for an alarm, which has done its job and goes back down at once (0.189.182).

   **And when the policy decides not to sleep, it says so** (0.190.12, the owner: *"I cannot manage
   to get them to fire. Review the code that does the activation and how time is added to
   user_idle"*): one line, once per reason and at most once a minute, with the number of quiet there
   is and what the policy asks for —`idle: 300 s of quiet (the policy asks 300) and the board stays
   awake: an app is in front…`—. The reasons are the five of the list above, with their name: an app
   in front or one that has asked to stay awake, the system card out, the light with a frame to draw,
   the board without an hour and the alarm too near for a boot to be worth it. Without this line, a
   counter that grows and a condition that fails look exactly the same (docs/30, docs/95).

   **And the conditions that cannot change count for nothing** (0.190.88, the owner: *"if the option
   is not enabled, why bother with irrelevant messages?"*). The switch off and a screen on which a
   deep sleep is not a way down are facts of the run and not conditions that can be met later: in
   these two cases the line drops the countdown, **goes down to `debug`** and says the fact once
   —`idle: this board is not put down by the policy: this board's deep sleep is not a power off`—.
   What cannot happen is not news: it is the answer to whoever asks, and the normal log does not see
   it again. The countdown is kept for the five reasons that do change, which is where the number
   means something; and the sentence repeated every minute on a board that cannot be put down was
   exactly the noise the owner pointed out (docs/30, docs/95).

   **And without any alarm the door is the key** (0.190.12): the policy did nothing when the queue
   was empty —a `return` with no line—, so a board without an alarm never fell asleep and the Battery
   switch did nothing. Now it goes down **to the key**: the session is stored, the sleep image is
   drawn and the board comes back where it was when someone presses the dial. **With an alarm, both
   doors**: the chip's hour and the key (docs/50, docs/90).

   **And this path is the system's and not the chip's** (0.190.14): the policy goes through
   `shell::deep_sleep` —the same as the moon button of the panel and the `deepsleep` of the prompt—,
   which is the one that **ends the run** when what goes down is an emulator (`kernel::shutdown`).
   With the direct call to the chip the emulator was left with the sleep image on the screen, the app
   closed and the process alive, and the fake power even said *"the emulator ends"* while it did not
   end.

   **And there is one way down and no more** (0.190.15, the owner: *"the deep sleep power-off code
   has to be the same everywhere, whether it fires by inactivity timeout or the user activates it
   manually… I see that if I start sleep manually the alarms are not set?"*). Three things are
   unique and not three:

   - **the preparation** (`power::sleep`): the session of the app that is in front, the sleep mark,
     the disc with the sessions parked and the card at rest, the image of the way down, the flushing
     of the line and the list of clocks;
   - **the hour** (`the_hour_of_a_sleep`): **the nearest** between the one requested and the next
     alarm, and **the next alarm when none has been requested** (zero, which is what the moon button,
     `deepsleep` and `sys.deepsleep` ask for). Zero is not an hour: it is the key;
   - **the HAL call** (`IPower::sleep`): `sleep_with_the_keys` disappears because it was **another
     way down** —on the Paper it disarmed the clock chip, so a sleep requested by a person took the
     alarms with it—, and now a board with a key sleeps with `sleep(kDeep, 0)`. Where both doors
     exist **both** are armed: the chip's timer and the dial key, and the clock chip when it is the
     power that has to come back. The log line is the same on every way down (`say_the_way_down`,
     docs/50).

   So a person who puts the board to sleep with an alarm armed **comes back at the hour said and
   with the finger**, and the policy that puts it to sleep with the empty queue comes back with the
   finger. The case `test_a_manual_deep_sleep_arms_the_nearest_alarm` holds it: with the path of the
   keys of before the alarm stayed in the queue.

   **And the doors of a deep sleep are three** (0.190.16, the owner: *"from the DeepSleep there must
   always be a way back apart from the alarms, also the physical buttons and optionally the touch
   panel (default false) so there is no need to keep the panel awake"*):

   - **the hour**, if there is one: the chip's timer, and the clock chip when the power really goes
     away;
   - **the dial key (GPIO38)**, always: `ext0` on the pin, which is in the RTC domain and which the
     board already uses to start itself;
   - **the finger**, and only if a person has asked for it (`cfg.touchwake on`, the *Wake on touch*
     row of the Battery tab, `cfg.touch_wake()` from Lua). **Off by default**: feeling a finger means
     leaving the panel rail and the touch controller on all through the sleep, and that is the power
     the sleep exists to save. With the switch on, the way down **does not cut the panel rail** (the
     GT911 lives there), leaves the screen at rest, and arms `ext1` on **GPIO36** with the condition
     "this pin low" —the GT911 pulls the line down when a scan has a frame—; `ext1` of an ESP32 only
     knows "all low" or "any high", and with a single pin "all low" is exactly "this low"
     (docs/50, docs/95). **And the line is not armed until it has been released** (M5Unified #91,
     19/11): the GT911 has it low while there is a frame nobody has read —and pulls it again while
     the host does not read—, so a sleep armed with the line already low wakes at once and again on
     every attempt; the way down reads the state, writes it to zero and waits for the pin to be high
     before arming, and if it is not high after a second the finger is not a door of that sleep. With
     the finger as a door the power is not cut, so whoever brings the board back at the hour is the
     chip's timer. **On a board without touch the parameter is ignored** (0.190.17, the owner: *"on
     koala, atom and matri[x] the parameter is simply ignored"*): the switch is stored as on any
     other board and what the board answers is `can_wake_on_touch()`, which is false there, so there
     is nothing to arm and the row of the page is not there (`caps.touch`).

   **And a resumption does not wait for the counter, and looks before touching anything** (0.190.18).
   A return for an alarm and a **round** of a long wait (the clock has woken the board early and all
   that is needed is to rearm) cannot wait for the five, ten or fifteen minutes of quiet: what they
   had to do is already done and every second awake is a second of the wait thrown away. The board
   goes down **on the first turn**, and only while **nobody has touched it since it booted** —a hand
   on the screen, a key or a console byte make the counter rule, which is what prevents it switching
   off under the finger—. It is looked at with two flags that `note_the_boot` sets to zero and that
   only a real hand moves (`power::note_activity`), and not with the counter, which a boot also
   moves.

   **And the screen is not touched** (0.190.19, the owner: *"On waking from DeepSleep, if it is an
   alarm you must not touch the screen for anything … the process is done and we go back to deep
   sleep without bothering or spending screen"*). A wake-up for an alarm switches the chip on, does
   the work and goes back down **without sending a single pixel to the panel**: everything drawn
   during that run —the boot bar, the page of an alarm window, whatever— stays in memory and the
   screen keeps exactly the image the sleep had left on it (`display::set_the_glass_asleep`, which
   the `splash` cover and all the `flush`es look at). The way down of that run **does not lower the
   panel rail** (`IPower::sleep(…, keep_the_panel)`: the controller keeps its state and its image),
   so the next wake-up must not reinitialise or redraw anything. **And 0.190.22 enforces it**:
   `It8951::begin` asks the BUSY line and, if the controller is alive, arms it without `power_on()`;
   the ramp second is only paid by a cold screen (docs/50).

   **And the screen only lights up if the called app asks for the foreground** (0.190.19): a
   `battery` or a `meteo` collecting a sample show nothing and the board goes back to sleep; a timer
   or a notice from the `Clock` that does `raise` puts its page in front, the screen wakes for it and
   **the board does not go back down**, because an app in front is a person who has to see. And if
   what has woken the board is a person —the dial key or the screen—, the path is the usual one.

   **And the paper is cleaned whole BEFORE the page starts** (0.192.9, the owner: *"when starting
   from DeepSleep you have to do a splash hide (which does a full clean of the paper) before
   continuing and starting the app"*). The sleep drawing has not gone through any page, so what is
   on the screen is ink that belongs to nobody and the first page would leave it in the holes and in
   the two bands of the system. The wash is **a `splash hide`** —the `gc16` of the whole screen— and
   it has two places, and neither is inside the app's boot: the screen block of `kernel::boot`, when
   the return is a person's (before the alarms, the shell and the page that comes back), and
   `deliver_alarms`, when it is an alarm that raises a page (`the alarm brings a page: splash hide,
   the whole paper, before it starts`). An alarm wake-up **with nobody in front draws not a single
   pixel**, which is what the paragraph above says.

   **And an hour that the way down swallows is not slept** (19/11). The policy's guard was ten
   seconds, and the way down alone already costs more: two seconds of margin for the card and up to
   six waiting for the sleep image —the board log of 19/11 measured 2.0 s and 3.6 s—, and there is
   still the boot. With an alarm ten or fifteen seconds away, what the board called sleep was a nap
   of a few seconds or, with the hour already past, a one-millisecond timer that booted the board
   again for nothing; on battery, the chip did not even arm (`at > now` fails) and the board could go
   down with no door. The guard is **twenty seconds**, it looks at **the hour that `sleep()` will
   really arm** (the nearest between the requested one and the queue's), and `power::sleep` refuses
   an hour that has already passed before closing anything or drawing anything; the ones that are
   too near are refused by the policy and can be requested by an app, which knows what it wants
   (docs/50, docs/60).

   **And the reason for the wake-up, said clearly** (0.190.19): `note_the_boot` writes a line with
   the door that has opened and what it means —`back from a deep sleep, woken by the clock chip: an
   alarm, nobody in front, the glass is not touched` or `… woken by the key of the dial: a person,
   the page comes back`—, and the chip distinguishes the finger from the button
   (`WakeCause::kTouch` is `ext1`, the touch line, and `ext0` is the dial key).

   **And the screen must say the sleep, not whatever someone has drawn** (0.190.18). A return for an
   alarm keeps the sleep image —the screen already has it and drawing it again would be two blinks
   for nothing—, but an alarm that runs in an **alarm window** draws the app's page... and that app
   is no longer there when the board goes down, so what a person would find when pressing the dial
   is the page of something that has ended. The window says that it has drawn
   (`power::note_a_page_on_the_glass`) and the way down puts the image back (docs/30, docs/50).

   **And the key's path does not depend on how the board booted** (0.190.14): the door was tied to
   `g_for_an_alarm`, which is true for **the whole** run of a wake-up for an alarm, so when that
   alarm was used up and the queue was empty the code fell into the alarm's path with the date at
   zero: it said `-1767225 s to the next alarm`, the sleep was refused —a deep sleep without an hour
   does not exist— and the counter started again, every five minutes, for ever. **The rule "a
   wake-up for an alarm does not go back down at once" **no longer exists** (0.190.19): when the
   screen said the sleep, a wake-up for an alarm had drawn nothing, so staying awake showed no page
   —only the sleep image and the board spending power—. What remains of that rule is the first turn:
   `straight_back_down` is only true if nobody has touched the board. **And an alarm that has to be
   seen is not a case of the policy**: if it asks for the foreground (`raise`), `for_an_alarm` of the
   boot is already false because there is an app in front, and while it is there the policy does not
   sleep. With no alarm in the queue, the board goes down to the key —with the counter exhausted or
   because the resumption must not stay awake for anything— and what is on the screen is the sleep
   image.

   **And how many seconds "quiet" is is also chosen** (0.190.9, the owner: *"add a time selector for
   the idle in settings->battery (to do the DeepSleep)"*): the **Sleep after** row of the same
   Battery tab is a system dropdown with **three times** —**5 minutes** (the default), **10 minutes**
   and **15 minutes**—, which is `cfg.idle` from Lua (in seconds) and `cfg idle 5|10|15` at the
   prompt (0.190.186, which also accepts the usual seconds, `300`, `600` and `900`: they are what the
   app writes, not what a person writes). The number is stored, so the boot reads it again, and the
   policy reads it from there instead of from the constant. **The twenty-second floor does not
   move** (it was ten until 0.190.20): it is another question —whether a switch-off cycle is worth
   it when the alarm is near— and mixing them would mean that choosing five minutes changed when
   the board stops waking for a nearby alarm (docs/30, docs/50).
3. **Rearming it on every wake-up**: the chip fires once. On boot the `AF` bit is read —to know
   whether it was the alarm or the `PWR` button— and it is disarmed (`RtcClock::adopt`).
4. **A single alarm, and the chip has it.** The queue is sorted and only its nearest entry is armed,
   as was done with the SoC timer: the difference is that now the one that has it armed is the chip.
   When the nearest one changes, `RtcClock::arm_wake` writes the hour to the chip, arms it and
   **lowers the SoC timer**, because two arms for the same date are two truths and one of them would
   be false. The SoC one is only armed when the chip cannot say anything (it does not answer, it has
   no hour, or the date escapes it), and then the chip is disarmed.
   **And which of the two has taken it is said by the log** (0.189.149): `#1 armed on the clock chip ...` or `#1 armed on the RTC
   timer of the SoC ...`, with the person's hour and how many seconds are missing. It is the answer to the *"which method"* that the owner
   asked to see, and it comes from the clock itself (`IClock::wake_keeper`) and not from a deduction of who calls.
5. **When it rings, the next one is armed.** The chip fires once: on boot it is disarmed, the queue
   is loaded again from the NVS, the alarm that was due is delivered and `arm_nearest_alarm()` puts
   the next one there. It is the same dance the simulated timer did, with the quartz crystal in the
   middle.
6. **A round is not the wake-up.** If the clock has woken the board before the requested hour (a
   wait of more than a day, armed in rounds), the kernel **does not consider the app woken nor opens
   it again**: it stores the hour remaining, says how much is left and switches off again, without
   waiting the ten console seconds in silence. When the date really arrives, then it is measured and
   the app comes back with `restore` (docs/30).
7. **The hour comes back from the chip.** After every sleep that returns, the kernel asks for
   `IClock::resync()`: on the Paper it reads the BM8563 again and corrects the SoC counter, because
   the sleep is exactly when the counter drifts and the quartz crystal does not.
## The screen lock (0.189.150)

The owner asked for a lock that was **an app and not a bar that hides itself**: *"The Toggle of the
'Privacy' tab enables the app chosen as lock to be launched at system start and on waking from a
sleep. Add also a time selector to the Privacy panel 'Lock after:' 5, 10, 15 minutes, by default 10
minutes. This counter restarts when the user stops interacting with the board, does not touch
physical buttons or the screen during this time, then the lock app fires"*. The kernel does not draw
a single line of what appears there: it opens the page that `cfg lock` names and that is it
(`lib/kernel/src/lock.cpp`).

| Moment | What happens |
|---|---|
| **Booting the board** | `lock::boot()` opens the page if the switch is true and **the home does not start behind it**: the lock asks for it when it opens (`device_lock` reads `cfg home`), because a home that starts behind the curtain is not there when the curtain goes up (0.189.159) |
| **Coming back from a light sleep** | `power.cpp` gives notice with `lock::note_a_wake()`; the first turn that comes after opens the page |
| **The minutes without hands** | Every key, every finger and every console byte restart the counter; when it ends, the page comes to the front |
| **The switch off** | None of the three: the board stays where it was |

- **The lock page is the first one and the home comes behind it** (0.189.159, the owner: *"On boot
  do: is the lock enabled? does lock exist? → Start lock → When finished start Home (if it exists)"*):
  `lock::boot()` starts the lock **before** the kernel looks at `cfg home` and answers the name of
  the page it has put in front; the kernel only starts the home if the answer is empty, and whoever
  asks for it, when the lock opens, is the lock app itself. An app that comes back from a session is
  not trodden on: the lock goes on top with `raise_app` and the page comes back when it opens
  (docs/30, docs/40).
- **The counter is a duration and not an hour**: it comes from `pal::system().millis()`, the
  monotonic one, and not from the `epoch`, because putting the hour forwards must not lock the board
  and putting it backwards must not leave it never locking. It is the same clock the alarms count.
- **What counts as a hand**: the rising edge of a button (`button.cpp`), every frame with a contact
  on the screen (`touch.cpp`) and every byte that arrives at the console (`kernel.cpp`). A sleep does
  not count as a hand: it is what makes the lock fire.
- **The minutes are five, ten or fifteen and nothing else** (`cfg lockafter`): the list is the one of
  the page and a number that the row does not know how to show would be a setting a person cannot
  undo. The default is ten.
- **The page is not asked for again if it is already in front** (`lock::locked()`): asking for it
  every turn would be closing and opening the app every turn, and the counter restarts when the page
  has come up, or the next turn would ask for it again.
- **A board without a screen covers nothing**: in the four environments without `LUNOK_GLASS` the
  lock does nothing and says nothing, because the console is all they have (docs/50).
- **And if the switch is true with no page chosen, it says so once** —`the screen is set to lock and
  no lock app is chosen`— and that is it: one line per turn is a log that cannot be read.
- **And the padlock of the system card opens it too** (0.189.151, the owner: *"The 'Lock' app also has
  to come out"*, and then *"Put the lock with the poweroff, sleep and reboot ones: Power off, Sleep,
  Reboot, Lock"*): it is the fourth of the four keys above, the ones that stop the board, and it
  opens the same page of `cfg lock` —the key does not look at the switch, because the switch decides
  the three automatic moments and the key is the person asking for it now—; with `cfg lock none` the
  key is not drawn, like the home and the wheel when they have no app (docs/30, docs/45).

**What the lock does not do**: there is no PIN (the screen lock is the one of `device_lock`, which
is an app), it does not count the minutes during a deep sleep —on return, the monotonic clock has
not run and the wake-up locks anyway— and it does not prevent an alarm with `raise` from coming to
the front of a locked screen: the one that decides this is the alarm's app, and an alarm that could
not give notice would be worse than a covered screen (docs/30).

## What there is today

| Piece | State |
|---|---|
| Clock with epoch | The one that counts is always **the chip's**: `gettimeofday` for the epoch and `esp_timer_get_time` for the monotonic one, with the mark in the RTC memory so that a deep sleep does not lose it. While nobody has set it, `source` is `"none"` and the epoch is worth 0 (the `gettimeofday` of the ESP32 counts from boot and passing it off as an epoch would be lying). **On the Paper there is the BM8563 with a coin cell on top** (`RtcClock`): it is read on boot and **after every sleep that returns**, it is written on every `set_epoch` and on every arming of the wake-up, and while it is the one that remembers `source` says `"rtc"` and the hour survives unplugging the cable. The emulator: `--now` sets the epoch, and since 0.59.0 the hour the chip remembers **survives between executions** —`<state>/clock.bin`, with the time the board has been unplugged counted— on the Paper (`"rtc"`) and on the ATOMs only with `--persist` (`"soc"`, which is a reset and not an unplugged board); without either of the two, it is worth 0 and says `"none"` |
| `time.*` | `now`, `now_ms`, `utc`, `date`, `tz`, `leap`, `week` and `caps`. Formats, zone names and `set` are not there (docs/30) |
| Calendar | The leap rule lives once in `hal::is_leap_year` and the day of the week in `lib/kernel/src/calendar.cpp`; **the first day of the week is a setting** since 0.170.0 (`cfg week`, `time.week`) and `ui.month` turns with it, while **the leap day is counted from the date** since 0.192.57 (`time.leap()` only asks) (docs/30, docs/50) |
| Single sorted queue | `lib/alarms`, 8 entries of 112 B (896 B). Only the first one **that can wake** is armed (`next_wake_mono_ms`), and `arm_wake` is called when the nearest one changes |
| `tick.every`/`cancel`/`list`/`caps` | They are there (0.192.60): the periodic call of an app **while the board is awake**. It shares the queue with the alarms and shares none of its three promises —it does not arm the wake-up, it is not stored in the NVS and it does not count the missed rounds—, and **by default it does not open a window**: if the app is not in front, the round is dropped with a line in the log (`[I][TICK] … is dropped: the app is not in front`). **One tick per app** (0.192.63): asking for another one with a different configuration erases the app's own before adding the new one —eight seats for the whole system—, and the same configuration returns the same id without touching anything. **And it lives with the session** (0.192.69): it is not cancelled when the page closes, it is not written anywhere and it does not arm the chip, so it lasts until the switch-off or the reset; and **with the page closed the call is made anyway, in a window** —the page in front steps aside and comes back, as with a background alarm, and what the hook writes to the session goes down to the disc when the window closes (0.192.70)— (docs/30) |
| `alarm.at`/`after`/`cancel`/`list`/`caps` | They are there. An app only cancels its own, and the payload is a string or a number until there is a JSON encoder |
| Delivery | `on_alarm(id, payload, {late_ms, missed})` between two turns, with the coroutine suspended |
| Window | Its own VM, one turn, the call and the VM gone. `console.is_foreground()` is `false` there and **the entry runs there anyway**: an app that arms alarms in its chunk has to look at the flag, or the system calls itself for ever. What has to do the work is the hook, not the loop, and the hook reads what it will store before writing it (0.189.145) |
| `raise` | The app in front closes with its goodbyes (`on_pause`, `on_save`, `on_close`) and the alarm's stays in front |
| Repetitions | A daily one missed for three days arrives **once**, with `missed = 2` |
| `persist` | The queue is stored in the NVS with an **epoch per line**, and the expired ones fire on boot with their `late_ms`. Without an epoch nothing is written |
| Wake-up | `can_wake()` is true on both boards, and on the ATOM the wake-up is the RTC timer and the button. An alarm cannot be prevented from being lost: if there is no power, it is replayed on boot |
| Screen lock | **An app and not a bar**: `cfg lock` (the page), `cfg lockon` (the switch) and `cfg lockafter` (5, 10 or 15 minutes) open the page on boot, on waking from a light sleep and when the minutes pass with no hand (0.189.150, docs/60) |

## The person's hour: an offset and not a zone (0.125.0)

The chip counts **UTC** —it is what the BM8563 and the RTC of the SoC keep, and what arrives from the
NTP— and a person reads their hour. The only number that joins them is **how many minutes the local
one is ahead of UTC**, and it lives in `kernel::cfg` like any other setting: `cfg tz +01:00` from the
console, `time.tz('+01:00')` from Lua, the same NVS key (`tz`, written as the text that was typed so
that a person can read it with `nvs`) and the same parser.

- **`time.utc([t])` is what the chip counts; `time.date([t])` is what the person reads**: the second
  one is the first one with the offset added, and with zero (the default value) the two say the same.
- **The offset goes from -14:00 to +14:00** and nothing beyond: an hour sixteen hours ahead is a typo
  and not a place. A stored value that cannot be read —an earlier build, a broken text— goes back to
  UTC and says so in the log, because a clock twelve hours off in silence is worse than one that has
  never moved.
- **There is no zone table and none is invented**: the map of the world is a megabyte and this is two
  bytes. A board where the hour changes twice a year has to be told the new number twice a year, and
  `cfg tz` does it in a second.
- **`wday` is still 1 for Monday to 7 for Sunday** and the leap rule still lives once:
  `time.utc`/`time.date` ask `kernel::calendar` for the day of the week and `hal::days_from_civil`
  for the day of the year, and `hal::is_leap_year` is the only line that says whether a year has the
  twenty-ninth of February (docs/30, docs/50).

### A single hour everywhere (0.189.130)

Daylight saving time was separated from the offset in 0.182.0 —`cfg dst` is a switch of its own, and
the map's number stays as the map's number— and that left three ways of reaching the person's hour
written by hand in three places: the strip of the bar divided the epoch and showed **UTC**, the time
zone page added the summer time on its own account and the settings one did not add it and composed
the civil arithmetic. With a zone that was not zero that is **two hours on the same screen** and a
clock set from one page that stays an hour off from what the other says.

The rule is one and the kernel has it all:

| Call or door | What it is |
|---|---|
| `cfg::offset_minutes()` (kernel) | the **effective** offset: the map's plus sixty minutes if the summer time is on |
| `time.offset()` (Lua) | the same number, in minutes. To **show it** |
| `time.date([t])` (Lua) | the person's hour: `time.utc(t)` plus the effective offset |
| `time.epoch(y, m, d, h, min)` (Lua) | the inverse of `time.date()`: the epoch of a wall clock hour. To **write one**. A day that does not exist returns `nil, E_INVAL` (0.189.142): the thirty-first of February is not the second of March |
| `time.tz([minutes])` (Lua) | the map's number and that is it: it is **the setting** that the time zone page edits, not anybody's hour |
| `time.dst([on])` (Lua) | the daylight saving time switch, a setting of its own since 0.182.0 |

**And a row that shows one number and stores another has to say both** (0.189.141): the **Time zone**
row of the settings panel shows the screen's hour (`time.offset()`) and stores the map's (`time.tz()`),
which with the summer time marked are an hour apart. The first version stored the number it showed, so
accepting the value that was already on the screen moved the board's clock an hour further; now what
is stored is what is shown minus the hour of the box, and the page says it in the log with both
numbers.

Nothing else can compose the hour: **no page, no app and no part of the kernel adds the offset by
hand**. The strip of the bar is one (`bar.cpp`, `read_status`), and that is why it showed UTC until
0.189.130; the two apps that touch the hour —`apps/tz` and `apps/settings`— use `time.offset()` to
show and `time.epoch()` to write, and the settings one let go of its civil arithmetic when these
doors arrived.

**And the zone page does not touch what it has not moved** (0.189.142): the map picks whole hours and
the board can be at a half —`cfg tz 90` is an hour and a half and `time.tz` does not argue—, so the
farewell compares with **what the map showed when it opened** and not with `time.tz()`: a page that
closes without moving the map writes nothing, and one that moves it stores what the map says. The
list of the settings panel is hour by hour (the owner: *"I have never seen it be +X.5, always hours
+1, -3, +3…"*) and a board set by hand at a half hour shows the row empty instead of a number that
the dropdown could not write again.

**What is stored and where**: the zone, the summer time and the first day of the week are preferences
of the board and go to the key memory (`kernel::cfg`, the NVS, with the word the person typed). **The
RTC only receives the epoch** —`clock->set_epoch_ms`, and neither `cfg tz` nor `cfg dst` ever write
there—, because a chip with the local hour would force it to be rewritten every time the zone is
changed and two apps could leave the clock off.

The tests are `test_the_timeclock_of_the_paper_project_keeps_the_day` (the app that reads the hour, in
`test_apps`), the clock case of `test_calendar`, which already turns the epoch around,
`test_the_time_zone_app_picks_a_zone_and_saves_it_on_the_close` and
`test_the_panel_of_settings_writes_through_the_doors_of_the_system`, which is the one that writes an
hour from a page and compares it with the clock's epoch with the zone there is at that moment.

### Which door has opened, said by the board (0.191.5)

A wake-up from a deep sleep is a reset, and the chip only says its reason with the word **`ext1`**:
one of the RTC lines that were armed. On a board with three lines at once —the BOOT, the alarm of the
PCF8563 and the touch of the T5S3— that is the same as saying nothing, and the boot line said
*"woken by a finger on the glass"* whether it had been a finger or a button.

Now **the board answers** (`IPower::the_door_that_opened()`, and on the T5S3 the one that knows is
`esp_sleep_get_ext1_wakeup_status()`, which gives the pin map of the `ext1`), and the kernel uses it
instead of the chip's translation. A board that does not know says `nullptr` and everything stays as
it was. The note of the last sleep says the third thing —**why it has come back**— on the same line
where it already said which doors had been armed and which were open before going down.

### The line of the sleep, in words (0.190.269)

The owner, with a line of the log in his hand —`[I][POWER] deep sleep until 1794347273309`—: *"It
would be good to put it in human language, don't you think?"*. And yes: an epoch in milliseconds is
what a machine needs, and it was **the only** thing that line said.

Now it says three things, and the third one only when needed:

```
[I][POWER] deep sleep until 07:18 UTC (in 14 min)
[I][POWER] deep sleep until 04:13 UTC on 25/6 (in 1 d)
```

- **When it comes back** —the board's hour—, **how much is missing** and, if it crosses midnight,
  **which day**. The words of the how much are a person's: seconds below the minute, minutes below
  the hour, hours below the day and days from there on, with the unit below only while it is worth
  reading (`7 h 58 min` yes, `12 min 4 s` no).
- **The hour is UTC and it says so, because it is**: the band that sleeps does not know the person's
  offset —the kernel knows it, in `cfg`— and an invented local hour would be worse than a certain one
  with the name beside it. The "how much is missing" never deceives, because it is the same in any
  time zone.
- **The format is a single one for the two boards**: it lives in `hal/civil.h` (`human_wait` and
  `human_other_day`, next to the calendar conversion that was already there) and the emulator uses it
  in its two sleep lines, so a script and the board can be compared line by line, which is what
  docs/85 asks for.

## The calendar: the leap year rule, once and only once (0.75.0)

The epoch is a number and a calendar needs two more: **how many days a month has** and **which day
of the week a date falls on**. Both live in `lib/kernel/src/calendar.cpp` (`kernel/calendar.h`) and
nowhere else:

- `days_in_month(year, month)` — the whole rule is four lines: **every four years, except the
  centuries, except every four hundred**. 2000 was a leap year and 1900 was not; 2100 will not be.
- `weekday_of(year, month, day)` — Sakamoto's method, integer arithmetic and twelve bytes of table.
  **1 is Monday and 7 is Sunday**, because this system's week starts on Monday.

Why it is in the kernel and not in each app: the old one had the same rule in `system/wall_clock`
precisely because **two copies of the leap rule give different answers** and a calendar that
disagrees with itself does it twice a year. `ui.month` and the calendar dial ask these same functions
(docs/30, docs/90). The tests are in `test/test_calendar`: February of 2024, 1900, 2000 and 2100, and
six dates that a calendar has already printed.

**And the thing that is an option** (0.170.0): the first day of the week is **a system setting**, and
not a table of each app, because `ui.month`, `time.utc`/`date` and any page that counts the days of a
month have to say the same (the time zone app moves it with `time.week`, and the Clock tab of the
settings panel too) (docs/30):

- **`cfg week monday|sunday`** (or `time.week`): `weekday_of` keeps returning 1 = Monday and
  7 = Sunday —the count does not change— and what turns is **the column**: `ui.month` puts the first
  day of the month where it belongs according to this setting (`cells_of`, in
  `lib/kernel/src/ui.cpp`) and turns the seven names of the week with it. Monday is the value this
  system was born with and Sunday is the other one; a week that starts on Wednesday is not accepted.
- **It is stored at once and survives a reset**, like the hour offset: it is the `week` key of the
  cfg, written with the word a person reads with `nvs` (`monday`/`sunday`).

**And the leap day is not an option, and never really has been** (0.192.57, the owner: *"Remove the
Leap year toggle from the Settings->Clock app, we know how to calculate whether it is a leap year or
not… no manual toggle is needed. Remove every reference to this option from the system"*). A leap
year is a fact of the Gregorian calendar and no board can switch it off; what there was until now
was a key of the cfg (`leap`), a prompt command (`cfg leap on|off`), a field of `time.leap`, a
checkbox in the Clock tab of the settings panel and a corner of the time zone page that set it by
itself when the hour came from a server. **All of that has been removed**, and what remains is a
single rule in `hal::is_leap_year` that `days_in_month`, `time.epoch` and `time.leap()` ask for:

- **`days_in_month` says what the calendar says**: twenty-nine in the February of a leap year and
  twenty-eight in any other, with no setting in between. 2000 was a leap year and 2100 will not be.
- **`time.leap()` only asks**: it says whether **the clock's year** has the twenty-ninth of February,
  it is counted from the date, and `time.leap(true)` is `E_INVAL` because there is nothing to write.
- **A board that comes from an earlier build lets go of the key**: `cfg::boot` erases `cfg/leap`
  from the store if it is there, and says so in the log, because a key that nobody reads is a key
  that a person sees with `nvs` and cannot explain. And a `cfg leap` written at the prompt answers
  that the day is counted from the date instead of falling into the door of the disc unit.
