# 00 · Vision

## What it is

lunokOS is a system for the ESP32 that runs **one app written in Lua at a time**. The app does not
see hardware: it sees capabilities. If the board it runs on has a screen, the app can draw on it;
if it does not, the same app must be able to do the job through the serial port or say that it
cannot.

The goal is not to compete with a real operating system. It is to have a small, predictable and
**repairable** system, where changing your mind means editing a `.lua`, and where the specific
hardware of each board stays enclosed in one folder.

## The ten principles

1. **One app at a time.** It is not a technical limitation but a decision: a single live VM means
   that the memory ceiling can be reasoned about, that there are no leaks between apps and that an
   error never belongs to another app. Background work is done with alarms, not with a second
   interpreter.

2. **Hardware is a capability, not an obligation.** Each board declares what it has. A call to
   something that is not there returns `E_UNSUPPORTED` instead of crashing, and `sys.caps()` says
   so before you try it.

3. **Nothing hangs the system.** Everything that can take time goes through a promise: no C call
   made from Lua blocks the kernel. And the instruction counter **has been there since 0.90.0**:
   every turn has 20 000 instructions (`cfg turn`, since 0.174.7; it used to be 100 000) and, when
   they run out, the task does `lua_yield` and the kernel takes the turn back; an app that does not
   yield does not hang the board, it runs in pieces (docs/20, docs/75).

4. **Memory is the scarce good.** The only thing that allocates dynamically is Lua, and with a
   ceiling. The rest are fixed tables and buffers. No file is loaded whole.

5. **Everything that waits, waits with a promise.** There is no second way to wait. This makes an
   app's code equally readable whether it reads a file or downloads a web page.

6. **What can be tested on the PC, is tested on the PC.** The same code compiles for the emulator.
   What can only be measured on the board —consumption, real time, flash wear— is measured on the
   board and it is said that it was measured there.

7. **The system can always be recovered.** If an app breaks, the `lunok>` prompt comes back. If an
   app eats the memory, it is closed. If an app never yields, the counter cuts its turn and the
   kernel takes the command back between pieces —**it is not killed**: the three ESC or `!!exit`
   close it, and `docs/20` says why the system cannot tell a hung app from a game—. The way back
   does not depend on Lua.

8. **A single time queue, ordered, and only the nearest one is scheduled.** The hardware only has
   to manage one alarm; the rest is an ordered list in RAM.

9. **Nothing hidden.** What an app cannot do is said with an error, not with a silent exception.
   What the system has not been able to measure is said to be pending.

10. **Code and documentation in English.** Identifiers, interface strings, comments and every
    document —this one included— are written in English; the conversation with the owner is in
    Catalan (Barcelona standard).

## Non-goals

- **There is no real memory isolation.** There is no MMU, and the manifest's permission model does
  not exist yet (docs/30): when it is there it will be a barrier against mistakes, not a security
  boundary.
- **There is no preemptive multitasking.** Coroutines yield when they want and the counter stops
  them if they do not.
- **It is not a hardware simulator.** The emulator runs the real system and pays for its times —the
  flash blocks, the card sectors, the bus and the panel's ink, the touch transactions, the kernel
  turn (docs/85)—, but **it does not model consumption, flash wear or the physics of the refresh**
  of an e-ink screen: it models the milliseconds of each mode, not the ink.
- **It is not a multiuser system** and it has no accounts, no per-person permissions, no network of
  trust.
- **It does not run binaries from other systems** nor any app that is not a directory with a
  manifest.
- **The firmware does not claim to be portable to architectures** other than the ESP32. The PC
  emulator does want to be portable: the window is already SDL2 with X11 as a fallback, and the
  console and the disk will be ported there in phases (docs/85). Since 26/12/2026 the emulator also
  has its Android band in `android/`, the same emulator HAL in an APK (docs/85).

## Glossary

| Term | What it is |
|---|---|
| **App** | A directory `apps/<id>/` with a `manifest.json` and an entry in Lua |
| **Manifest** | The file that describes the app: title, entry, version, the boards it runs on and, if it opens files, the extension |
| **Foreground** | The app that has the serial port and the user's attention. There is only one |
| **Alarm window** | The moment when the kernel loads an app to run its `on_alarm` and closes it again |
| **Alarm** | A persistent time job, with no Lua function inside: only an identifier and a payload |
| **Capability** | A thing that a board may or may not have (screen, network, battery…). It is checked before being used |
| **Board** | An implementation of `IPlatform`: the one that talks to the hardware |
| **PAL** | *Platform Abstraction Layer*: what the kernel asks of the system underneath (queue, timer, console, log) |
| **HAL** | *Hardware Abstraction Layer*: the device interfaces (screen, input, network, power) |
| **Mount** | A root path (`/littlefs`, `/nvs`) that ties a virtual path to a backend |
| **Read window** | The fixed span of RAM that an open file has loaded; it moves when needed |
| **Promise** | The object that every operation that can take time returns; it can be chained or awaited with `await` |
| **Task** | A coroutine of the app that the kernel can resume. It is not a system thread |
| **Budget** | The maximum memory or instructions that an app can spend before the kernel cuts it |
| **Handler** | The app that declares that it can open a file extension (`opens`) |
