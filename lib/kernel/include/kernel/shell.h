// The serial shell. At M0 it is the only user interface there is, because the
// board has no screen (docs/10 and docs/50).
#ifndef LUNOK_KERNEL_SHELL_H
#define LUNOK_KERNEL_SHELL_H

#include <stddef.h>
#include <stdint.h>

#include "alarms/alarms.h"
#include "kernel/power.h"

namespace kernel {
namespace shell {

void start();

// **The board's shell is a task of its own** (0.190.244, the owner: *«The serial terminal must be multitasking. The terminal must be initialised and
// stay waiting. It will go to a system task so it can keep serving the user even when the screen is stealing a lot of time
// the turns»*). `serve` is what that task runs: it waits for a line —or for bytes when the console has no editor—, echoes it and **leaves it
// to the turn**, which is the one that runs it (0.190.245). On the PC there is no such task and the turn calls `serve_once(0)`, which is the same code
// without the wait (docs/30, docs/50, docs/85).
void serve();
void serve_once(int32_t wait_ms);
// **And the task where it lives**, which the boot asks for: it answers whether this side has one (docs/50).
bool start_the_task();
// **The commands the shell has read, done by the turn** (0.190.245): the shell only reads and echoes, so every finished line waits
// in `kernel/orders` and this is the door through which the turn runs them —the glass, the interpreter and the app are its own—, at the beginning of every
// round and with the same `take_a_line` as a terminal line (docs/30, docs/50).
void carry_out_the_orders();

// **The home page is asked for by the shell, not by the boot** (0.190.247, the owner: *«Look how easy you make it!, shell does "run home_eink &" right
// on entry and that's it!»*): it writes `run <LUNOK_HOME_APP> &` to the command queue and answers whether it got in. The turn runs it on the
// first turn, so the system's page arrives **after** the boot and with the wire already alive (docs/30, docs/50).
bool ask_for_the_home_app();

// **The name this board really opens when the house starts** (1.1.19): the one of `cfg home` if it is there, and if not the build's default —a
// board that has changed jobs, or a card out of its place, leaves the saved name pointing at nothing—. The kernel asks it to tell the
// log **which** name went into the queue, and the page asks it again to open it; it is the same answer on both sides.
const char* the_home_that_opens();

void prompt();
// **The wire session closes by itself after five minutes** (0.190.184): the turn looks at it every round, and if the person has touched nothing it closes and the
// chip can nap again (docs/30, docs/60).
void poll_idle();

// **The session history that survives a reset** (0.190.236, the owner: *«but using the disk preferred by the user, if there is an SD installed,
// it is the SD to avoid damaging the flash»*). The path is not a new preference: it is the **preferred disk** that `/cfg` and `/data` already decide
// (`cfg auto|sd|littlefs`), so with a card the file lives there and the flash is not written for a command. `load_the_history` is
// called when the terminal lights up and `keep_the_history` when the session closes; a console with no line editor answers no to both
// and no file is touched (docs/30, docs/50, docs/70).
void load_the_history();
void keep_the_history();

// **The six inks of an answer** (0.190.238): the prompt's light cyan for titles, the glass's middle grey for what is not what a
// person has come to read —units, dashes, warnings—, and the green and the red the log already uses for a yes and a no. `stats`
// needs them because its table does not go through the shell: `meter.cpp` writes it straight to the console (docs/30, docs/50).
extern const char* const kStyleTitle;
extern const char* const kStyleHead;
extern const char* const kStyleKey;
extern const char* const kStyleQuiet;
extern const char* const kStyleYes;
extern const char* const kStyleNo;
extern const char* const kStyleWarn;
extern const char* const kStyleOn;

// Bytes as they arrive from the console. Handles echo, backspace and newline.
void feed(const char* data, size_t len);

// **A whole line the terminal has edited** (0.190.222, the owner: *«I want a complete migration of the shell to this serial terminal»*):
// the cursor, the arrows, the history and the tab are carried by the editor, and what comes out when Enter is pressed is this line. **It is not
// written to the screen again** —the editor has already done that— and what is done with it is the same as the byte path does with a line: it
// shell mana (docs/30, docs/50).
void take_a_line(const char* text);

// **The colour filter, and the measure of a sequence** (0.190.226): the code always carries the escape codes and whoever decides whether they reach
// the line is `cfg::ansi_on()` —the switch of `ansi on|off`, which the boot sets to `off` when the terminal on the other end does not answer—.
// `filter_ansi` leaves the text as it is with colour on and takes out each whole sequence when it is off; `skip_the_escape` says where
// the one starting at a position ends, and it is what makes the filter and the path that writes in pieces count the same (docs/30, docs/50, docs/85).
size_t filter_ansi(const char* text, size_t len, char* out, size_t cap);
size_t skip_the_escape(const char* text, size_t len, size_t at);

// **Whether this session speaks codes** (0.190.229): it is what the filter consults and what the log asks before painting the level of a
// line. `ansi on|off` moves it and the boot leaves it as the terminal on the other end asks (docs/30, docs/50).
bool ansi_on();

// **The command names**, so the terminal knows what the tab completes. The table is this file's and is not copied anywhere
// (docs/30, docs/45).
const char* const* command_names(uint8_t& count);
// Runs one command line (already null-terminated). Returns false on error.
bool execute(char* line);

// **The restart, asked for by the prompt or by an app** (0.171.0): the picture of the moment goes on the glass, the ink
// is waited on and the board restarts, which is what `reboot` does — it is one function because a restart is a moment a
// person sees and three copies of it would be three moments (docs/30, docs/50). `reason` is written in the log with the
// app's name in front when an app asked; the prompt passes nothing, because a person at the prompt is the reason.
bool reboot(const char* reason);

// **A restart the system makes for itself, without touching the glass** (0.200.70): a radio did not fit in the memory, the beacons are the
// sign of the wait, and what comes back on the other side is the page of the person with its `state` —the one thing a `reboot` does not do—.
// The two radios are the only things it is asked for (docs/30, docs/50, docs/75).
bool reboot_silently(power::Radio which);

// ---- a session of the shell that is not the console (0.159.0, docs/30) ----
//
// **The shell is the system's and not the wire's**: `open_session` gives a handle and the caller talks to a shell
// through three pipes —`session_write` is the lines in, `session_read` the answers and `session_read_error` the
// complaints— with no console in the middle, no prompt and no echo. The handle is one based, and `open_session`
// answers 0 with the reason in `why` when it cannot give one.
// **What a session costs**: 1 024 B of answers and 256 B of complaints asked of the heap, given back by
// `close_session`; a byte that does not fit the ring is dropped and counted (`session_dropped`), because an app that
// stops reading must not stop the shell. One session at a time, which is the number `kMaxSessions` says
// (docs/30, docs/75).
uint8_t open_session(char* why, size_t why_cap);
void close_session(uint8_t id);
bool session_open(uint8_t id);
bool session_write(uint8_t id, const char* data, size_t len);
size_t session_read(uint8_t id, char* out, size_t cap);
size_t session_read_error(uint8_t id, char* out, size_t cap);
uint32_t session_dropped(uint8_t id);

// **The six calls, into the interpreter** (0.159.0): `luabind` never includes the kernel, so the boot hands it the
// table and `sys.shell()` is the Lua side of the same session (docs/20, docs/30).
void install_shell_ops();

// True while an app has been started and has not finished. An app may be waiting
// for a promise between turns of the kernel (docs/30).
bool app_running();

// **`repo install`, asked for by a page** (0.200.9): the chain is the prompt's —the listing of the API, the folders, the shot
// that is not part of an app, the folder of work, the name taken in one step and the manifest that says it is an app— and the only
// difference is who reads the answer: `admin.install(id)` waits for it in a promise and paints it, and this is the kernel's half.
// A refusal that a page can show is written in `why` (docs/30, docs/41).
bool install_from_the_repository(const char* id, char* why, size_t cap);

// True while a command that waits for the radio is running: the shell shows no
// prompt while it is, because its answer is not in yet (docs/30).
bool native_running();

// One turn for the app. Returns true while it is alive; when it finishes, the
// prompt comes back and the interpreter is stopped.
bool poll_app();

// Milliseconds until the app needs attention, or -1 when there is no app or the
// app waits for something without a deadline.
int32_t app_wait_ms();

// The id of the app that is alive, or "" when there is none.
const char* app_id();

// Closes the app that is alive, if there is one. What `raise` does to whatever
// was in front before the alarm takes over.
//
// **`say` is the prompt's line** (0.189.175): `app closed` is the answer to a page that is gone for good, and a page that
// steps aside for an alarm window and comes back has not been closed by anybody —the caller that parks it says its own line
// and leaves this one out— (docs/30, docs/60).
// **`the_page_comes_back` is the alarm's path** (0.200.71): a page that steps aside for the window of an alarm is not gone —the
// window does not touch the strip and the page returns on top of the drawing it left (0.200.54)—, so its name cannot be
// erase here: the strip was left with no title until something else repainted it (docs/30, docs/60).
void close_app(bool say = true, bool the_page_comes_back = false);

// **What a board's `EN` pin takes away** (0.192.8, the owner: *«I want the hardware behaviour exactly emulated in the emulator»*): a
// reset of the chip is not a way down. There is no `on_close`, no session is parked, the store is not committed and **not one pixel is
// painted** —the glass keeps the ink it had until the boot of the new run washes it—, and what was in the memory is gone. This is that
// letting go, and only that: the emulator's process is what has to release the page, its interpreter and its claims, because the RAM
// that the pin takes on a board is an object this process cannot drop (docs/30, docs/50, docs/85).
void lose_the_page_to_the_pin();
// **And the reset a radio asks for** (0.200.70): the same giving up of the page for the host that keeps the process when `reboot()`
// returns —the board never needs it, because the chip is gone before the next instruction— (docs/30, docs/85).
void lose_the_page_to_the_restart();
// **El cartell del mig del vidre** (0.200.70): a box of paper with a frame and one line, painted over what is on the glass and flushed with
// its own `gc16`, which is the only thing a person sees of a restart that is not one. False on a board with no glass or with the glass
// asleep, and whoever calls it says so (docs/30, docs/50).
bool say_in_the_middle(const char* text);

// **Going back one view, which is what every way out asks for first** (0.163.1): the app gives the page on top back
// and hears `on_back(depth)`; true means the app is still in front and the caller does not close it. It is here and
// not in the three places that ask for it —the pinch from big to small, the three taps of the middle key and the
// three taps on the glass— because «go back» has one meaning and a page that stops listening is what the ways out
// exist for (docs/30).
bool go_back_one_view();

// **Whether the page in front is one that may be left** (0.179.25): the panel of the system asks it to know whether its cross is a
// button at all —a launcher is the one page that is not left, and no page at all is nothing to leave— and the answer is the one
// `leave_one_page` gives, asked before the fact instead of after it (docs/30, docs/45).
bool the_page_in_front_can_be_left();

// **What going out of a page ended in** (0.167.0), so the three gestures can say it in their own words and a caller does
// not have to ask the same questions twice (docs/30).
enum class LeaveOutcome {
  kNothing,     // no app is in front
  kLauncher,    // a launcher is the one page that is not left
  kBack,        // a page was given back and the app is still in front
  kClosed,      // the only page went and the prompt is what there is
  kClosedHome,  // the only page went and the page that asked for it took the glass back
};

// **The one road out of a page, which every way out asks for** (0.167.0): a page with another one on top gives the top
// one back and stays —the app hears `on_back` and the page below it is refreshed by the system—, and a page that is the
// only one goes with the app, **and the page it was started from takes the glass back**, which is the launcher when a
// launcher asked for it. The pinch, the three presses of the middle key and the three taps on the glass all come here,
// because «leave this page» is one meaning and three gestures that mean it differently are three behaviours (docs/30).
LeaveOutcome leave_one_page();

// **Really closing the app, and shutting down** (0.185.0, the card of the panel asks for both). `leave_one_page` gives **one page** back
// and leaves the app in front, which is what a pinch means; the cross of the card says «close» and closes **the app**, whatever
// pages it has on top, and the page that asked for it takes the glass back —the same return the last page has when it goes by
// itself— (the owner: *«"Close" must close the app, not go back, that is what "Back" is for»*). A launcher is refused, and
// `power_off` is the sequence the `poweroff` line of the prompt does: the picture of the moment, its wait, and the supply
// (docs/30, docs/50).
LeaveOutcome close_the_app();
bool power_off(const char* reason);

// **The sleep that leaves the board on and a key to come back** (0.189.25): the command `deepsleep` and the key of the card of the
// bar ask for the same sequence, so it is one function and not two —the picture, the line out, the disk and the store, and the
// chip asleep with the supply still held—. `reason` is what goes in the log (docs/30, docs/50).
bool deep_sleep(const char* reason);

// **And what made it come up is told to it when an alarm makes it come up** (0.190.7, the owner: *«the apps' alarms multiply»*
// exposed that a `raise` said nothing to the app): the entry the alarm carried reaches the app's `on_alarm` through `AStart::alarm`, exactly as it
// does in a window, because the hook is the only door an alarm has (docs/30, docs/60).
// **An app asks for another one** (0.153.0): what `app.run` does from Lua, and the switch happens after the turn —the app
// in front goes away with its goodbye hooks and the one asked for comes up in its place—, because the app that asked is
// the one the interpreter belongs to and closing it inside the call would destroy the state the call is running in.
// False with a reason when there is nothing to ask right now; the name is taken at most once per turn (docs/30, docs/90).
// `back` is what a launcher wants: the app that asked is started again when the one it opened ends, which is the only
// way back to a page on a board whose only way out of an app is a key (docs/30, docs/90).
// **`flags` are the switches the wish carries** (0.189.161): `app.run(id, back, '-d battery')` and `run appinfo -d battery` both
// leave a string here that the next start gives to the app as `app.args.flags`, which is the door the manifest's `opensArgs`
// already uses. Null or empty is no switches, and the manifest's own are what the app gets then (docs/30, docs/40).
bool ask_run(const char* id, bool back, const char* flags, const char* path, char* why,
              size_t why_cap);

// **Whose the console is when this page starts** (0.190.278, the owner: *«I want the apps to inherit the terminal's state. If I close or
// go home or do back… If I have started with an app in the foreground of the terminal, everything in the foreground. If I do it with a detached app, its
// children must be too. The home app starts as detached the first time»*). Three answers and no more, and the default one is the one that
// makes a chain of pages a single session:
//
//   - `kOfThePageBefore` — **the console travels with the chain**: the page that arrives keeps the wire the one that leaves had, whatever
//     it is. It is what makes the boot's launcher belong to the background and what makes a `run x` over the wire never undo itself on its own.
//   - `kAttached` — **the terminal is the one that asked**: `run`, `open` and the answer to «which app?», which can only be written
//     from a live prompt.
//   - `kDetached` — **the page goes behind the prompt**: the start of the house (the `home` command) and the `&`.
enum class Wire : uint8_t { kOfThePageBefore, kAttached, kDetached };

// **The single door of a page that starts, with each thing called by its name** (0.190.251, the owner: *«reorganise that chaos of functions that call
// functions that check they call functions»*). Until today there was `run_app(id, path, restore, splash, alarm, late_ms)` —six positional
// arguments— and three wrappers (`start_app`, `restore_app`, `raise_app`) that were remembered combinations of those six. Every new door
// had to get them all right and, if it forgot one, the fault was not in the door but in the page that was seen: my `home` command
// showed the card that the boot had been taking from it since 0.179.33. With named fields this cannot happen again without saying so.
struct AStart {
  const char* id = nullptr;              // which app; empty is refused
  const char* path = nullptr;            // a file it opens with, when the page opens with a file (docs/30, docs/45)
  bool card = true;                      // the card of its manifest, when the glass is somebody else's picture
  bool come_back = false;                // it comes back from a sleep: reads its `state` and does not wash the page (docs/90)
  // **And the glass is washed before the page of what returns** (0.190.294, the owner: *«the screen is left dirty with the sleep drawing and it stays when
  // going back home… add a bool parameter to clean before returning to the app (false by default)»*). Off by default, because a page
  // that returns to a glass that was already its own must not pay for any wash; what sets it is the sleep path, where what is on the glass is the picture
  // of the sleep and the page would pay with the app's mode —a `du` over an ink that is not its own— (docs/30, docs/50, docs/90).
  bool wash = false;
  // **The glass is still this page** (0.200.54, the owner: *«the epub should not show anything and the user would notice nothing»*): a page
  // that stepped aside for the window of an alarm **comes back to a glass that still has its drawing** —the window paints
  // nothing there— and has nothing to paint, because what is on the glass is already what has to stay. With this field the view
  // is attached without a wash (like the one of a picture of its own) and the app knows, through `app.args.quiet`, that it must
  // not present anything (docs/30, docs/60).
  bool quiet = false;
  const alarms::Entry* alarm = nullptr;  // it is a `raise`: the payload the window would have given it (docs/60)
  int64_t late_ms = 0;
  Wire wire = Wire::kOfThePageBefore;    // who has the console after this start (docs/30)
};

// **And the why of `card`** (0.179.33): a start that shows the picture of the manifest and one that does not are two different moments of the
// same app, and which one it is belongs to the caller. **The boot does not** —the board has already painted the picture of its own boot and a
// second one is a wash of the glass for something the person has just seen—; **the return to a page does**, because the person has to see
// which page arrives (docs/30, docs/40).
bool start_a_page(const AStart& start);

// **And whether the page in front is in the background** (0.190.278): the parking of a session across a deep sleep writes down whether the app had the wire,
// so an app that was sleeping detached comes back detached and the prompt that was behind answers again (docs/30, docs/60, docs/90).
bool app_detached();

// The window of an alarm: the app is loaded, turned once and its on_alarm is
// called, and then the VM goes away. Never runs on top of another app.
//
// **And whoever asks for it steps the front page aside** (0.189.175): `deliver_alarms` closes the page that is in front (silently,
// with its goodbye hooks and its session) and brings it back with `restore_app` when the windows are done, because with a single
// interpreter there is no other way to warn an app when the time comes. When it refuses, it says why in the log (docs/30, docs/60).
bool run_window(const char* id, const alarms::Entry& entry, int64_t late_ms);

}  // namespace shell
}  // namespace kernel

#endif  // LUNOK_KERNEL_SHELL_H
