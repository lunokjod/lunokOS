// Where an app keeps its settings.
//
// `/cfg` is not a disk: it is a door to one. Behind it there is `cfg/<id>/` on a unit, and
// which unit is the person's to choose — the card, because a card can be taken out and put
// in another board, or the flash, because a card can also be lost. The preference lives in
// the key-value store so it survives a reboot, and an app never learns which unit answered:
// it writes `/cfg/settings.json` and that is all (docs/70).
#ifndef LUNOK_KERNEL_CFG_H
#define LUNOK_KERNEL_CFG_H

#include <stddef.h>

#include "hal/hal.h"

namespace kernel {
namespace cfg {

// Reads the preference, decides the unit (the card first, unless the person said the
// flash), and points `/cfg` at it. A preference the board cannot honour falls back and
// says so in the log: a person who asked for the card has to know where the settings went.
void boot(hal::IPlatform& platform);
// **And the radio, when the glass is already there** (0.191.1): the panel's table is **a single 64 KiB block of internal memory** and NimBLE
// keeps thirty of it in a handful of pieces, so opening the radio before the panel is asking the allocator for a block that no longer
// fits. The kernel calls this right after `display::boot` (docs/50, docs/75).
void start_the_radio();

// The unit behind `/cfg`: "sd", "littlefs", or "" when neither is there.
const char* unit();

// What the person asked for: "auto", "sd" or "littlefs".
const char* preference();

// **The keyboard chosen in the settings** (0.93.0): the id of a child of `ui`, `"qwerty"` by default. The UI says
// which ids exist; this door only keeps the name alive across a reboot (docs/30, docs/70).
const char* keyboard();
bool set_keyboard(const char* id);

// **The word of the picture the system shows when it comes up** (0.115.0): one of the moments of the splash the boot
// accepts —`boot`, and only `boot` since the boot draws the drawings of the disk and picks one, 0.178.5—, chosen with
// `cfg boot <word>` and kept across a reboot like the unit and the keyboard. It is **a word and not a path**: the boot
// paints before anything else of this system exists, and a path in the settings would be a way to make the board open
// any file at its first breath (docs/30, docs/50, docs/70).
const char* boot_splash();
bool set_boot_splash(const char* word);
// Whether the word is one of the drawings of the logo this build carries, which is the question both the command
// and the boot ask and neither answers on its own (docs/30, docs/50).
bool is_a_boot_word(const char* word);

// **The app the board starts by itself when it comes up** (0.119.0): the "home" app —a launcher, a clock, the
// page a person wants to see when the board has just been switched on—. The empty name means **no home app**, and
// that is what every board did until now: the board comes up at the prompt and the person says what to run.
//
// The name **comes from the build**: `platformio.ini` gives each board its own with `-D LUNOK_HOME_APP="<id>"`,
// and `cfg home <id>` overrides it on that board's own store, the same way the keyboard and the picture of the boot
// are overridden. It is a name and not a path for the same reason the picture is a word: a path in the settings is a
// way to make a board open any file at its first breath (docs/30, docs/40, docs/70).
const char* home_app();
// What this build says, so `cfg home` can tell the person what the default of their board is.
const char* home_default();
// Keeps the name (`nullptr` or "none" clears it) and saves it. False when it could not be written.
bool set_home_app(const char* id);
// **Whether the name comes from the build and memory has nothing to say** (1.1.22): `-DLUNOK_HOME_FIXED=1` on a board that is born to do one
// single thing —the camera—, where the board has to start its app even if memory says another name or `none`. The `cfg home`
// asks it to tell the truth when it is asked for a change that will not happen (docs/30, docs/40, docs/47).
bool home_app_is_the_builds();

// **The page put on top when the board locks up** (0.189.150): the app the system runs when the screen has to be
// covered —the one of the Privacy tab, `device_lock` of series—, the switch that says whether it is used at the start and
// when the board comes back from a sleep, and **how long a person may leave it alone before it happens**. The three are
// settings of the system and live here for the reason `cfg home` does: a page that chooses them is a page, and a board that
// boots without one still has to know what to do with its glass (docs/30, docs/40, docs/60).
//
// `device_lock` is the default because it is the page the system already carries for this; an empty name is **no lock at
// all**, which is what a board with no such page wants and what a person gets when they choose `none`.
const char* lock_app();
const char* lock_default();
// Keeps the name (`nullptr` or "none" clears it) and saves it. False when it is too long to be an id of this system.
bool set_lock_app(const char* id);

// **The switch of the Privacy tab**: on, the lock app is run at the start of the board and when it comes back from a sleep,
// and the idle counter of `lock after` is armed. Off, none of it happens and the page under the finger stays where it is.
bool lock_on();
// **Whether the clock believes the sky** (0.192.63): the Settings→Clock switch and what `gps::poll` reads when it has a good date
// (docs/30, docs/60).
bool gps_sync();
bool set_gps_sync(bool on);
// **And whether the receiver has to be on** (1.0.12, the owner: *«Make the GPS able to keep working in the background … a button like the one for
// bluetooth and wifi is the way»*): the saved word (`cfg/gps`) and the real module, like `wifi_on`. Turning it on means the system
// reads the sky and writes the position to the card even if no app asks for it, and turning it off is what makes the `gps` watchdog stop
// de provar-ho (docs/30, docs/50).
bool gps_on();
// Answers whether the word has stayed as asked; a receiver that does not answer now is tried again by the watchdog.
bool set_gps_on(bool on);
bool gps_on();
bool set_gps_on(bool on);
bool set_lock_on(bool on);

// **The minutes without touching anything** before the lock page comes up: five, ten or fifteen and nothing else, because it is a
// choice from a list and not a number an app can invent. Ten by default (docs/30, docs/60).
uint8_t lock_after_minutes();
bool set_lock_after_minutes(uint8_t minutes);

// **How much stillness before deep sleep** (0.190.9, the owner: *«add a time selector for the idle of settings->battery (to make
// el DeepSleep)»*): the minutes of the lock were the first question of "how long without a hand" and this is the second —ten
// seconds, a minute or five, and nothing else—, and the policy of `power` reads it instead of its own constant (docs/30, docs/60).
uint16_t idle_seconds();
uint16_t idle_default();
int64_t idle_quiet_ms();
bool set_idle_seconds(uint16_t seconds);

// **When the camera sensor sleeps** (1.1.1, docs/47): zero is never and the rest are seconds of stillness before turning the sensor off
// (0, 30, 60, 120 or 300). It is a preference of the board and not of the app: what pays for it is the cell, and a camera that takes photos every
// half an hour must not keep the sensor on in between (docs/30, docs/75).
uint16_t camera_idle_seconds();
bool set_camera_idle_seconds(uint16_t seconds);

// **Whether the board sleeps on its own** (0.190.5, the owner: *«Where is the option in Settings to disable it?»*): the idle policy of law 9 —the board
// powers itself off until its next alarm when nobody has touched it for ten seconds— is a setting and not a law of physics, because
// there are afternoons when a person wants the board awake (a demo, a measuring session, an app that logs). It is on by default, which
// is the board's own rule; off, `power::idle_sleep` does nothing at all and the board stays up until somebody says otherwise.
// **The state is the policy's** (`power::set_idle_sleep_allowed`) and this door is only what remembers it, so the switch of the page
// and the prompt of a person cannot disagree about what the board is doing (docs/30, docs/60).
bool sleep_on();
bool set_sleep_on(bool on);

// **Whether the glass is a door back from deep sleep** (0.190.16, the owner: *«from DeepSleep you must always be able to come back … also the
// physical buttons and optionally the touch panel (false by default) so the panel does not have to be kept awake»*). Off by default: hearing a
// finger means keeping the panel's rail and its touch controller awake for the whole sleep, which is the current a deep sleep exists to
// stop. The key and the alarm are not this switch —a deep sleep always arms them—, and what this turns on is **a third door** (docs/50,
// docs/60).
// **The nap instead of waiting** (0.190.63): the switch of the Battery tab, on by default, kept here and pushed to the policy so that
// moving it changes the board's next wait and not the next boot (docs/30, docs/60).
bool nap_on();
bool set_nap_on(bool on);
// **The Bluetooth keyboard** (0.190.180, the owner: *«add bluetooth to the project»*): the switch that offers this board as a keyboard to
// another device, kept in the store like every other one and read at the boot. **Off by default**, and not because of what it costs —29 544 B of
// heap, measured on the board on 21/11 (docs/75)— but because while it is on the chip **does not nap** (`wants_the_chip_awake` closes the
// turn lock): a board that stays on the shelf must not pay the price of a keyboard nobody uses (docs/30, docs/50,
// docs/60).
bool bt_on();
bool set_bt_on(bool on);
// **The volume of the tones this board sends** (0.200.80): so many per cent, stored in the store like the switch, because it is a decision
// of the person and not a number of the driver (docs/30, docs/50).
uint8_t bt_volume();
bool set_bt_volume(uint8_t percent);
// **And what this board is is no longer chosen** (0.191.0): `bt_mode`/`set_bt_mode` stored `keyboard`, `mouse` or `both` in the store, and the board
// always publishes the keyboard and the mouse —a map that does not change is not a bond to erase— (docs/30, docs/50).

// **The wifi radio, on and off** (0.190.221, the owner: *«for now these buttons are to turn radios off and on»*). It is the same
// pair as `bt_on`: a word stored in the store (`cfg/wifi`) and the real radio. **On means the driver up**, not
// connected —this system uses the network and lets it go when the work is done— and that is why the card's key does not say «connected» but
// «the radio can work». Turning it on when it already was is not an error, and if the radio does not start the switch goes back and says so
// (docs/30, docs/50).
bool wifi_on();

// **Colour and cursor, on or off** (0.190.226): what is stored, and nothing more. What does something with it is the console
// filter —`shell::filter_ansi`—, which strips the codes from everything that goes to the cable when this says no (docs/30, docs/50).
bool ansi_on();
// **Whether a person has chosen the colour or the terminal has to decide** (0.200.14): false means that `cfg/ansi` is not there and that the one in charge is the
// terminal probe, which is what makes a new board not send codes to a monitor that does not understand them (docs/30, docs/50).
bool ansi_chosen();
bool set_ansi(bool on);
// Answers whether the radio has stayed as asked; what the store has made of it is in the log (`NVS`, docs/70).
bool set_wifi_on(bool on);

// **The console as a door of the nap** (0.190.147, the owner: *«Put a toggle in Settings->Battery that gives the option for "Wake from
// UART"»*): on by default —the prompt is the only way to talk to a board without a keyboard— and off for whoever wants the waits
// to be undone only by a finger (docs/30, docs/50, docs/60).
// **The last sleep, stored in the store** (0.190.152, the owner: *«the power button does a reset and everything goes to shit»*): the board knows how
// it armed the last deep sleep and the RTC RAM does not survive the power button, so the line is written here and read back when a person
// asks —`power last`— with the cable already back on (docs/50, docs/70).
bool keep_the_last_sleep(const char* text);
const char* the_last_sleep();
bool uart_wake();
bool set_uart_wake(bool on);

// **The log level** (0.190.89, the owner: *«Add "Log level" in Settings->System With the log levels, Debug by default»*):
// `debug`, `info`, `warn` or `error`, stored like the switch next to it and applied at the same moment. The default is `debug`, which is what
// the system has always done; a word that is none of the four is refused and the log stays as it was (docs/30, docs/50).
// **The light that goes off when nobody is looking** (0.190.118, the owner: *«another Toggle "Dim when idle" … in 1 minute without touching the screen the
// backlight turns off and comes back on when they touch the panel»*): true means the light of the glass dims a minute after the last finger,
// key or console byte, and that the first touch turns it back on without clicking anything (docs/30, docs/50).
bool dim_when_idle();
bool set_dim_when_idle(bool on);

// **The glass that breathes while the cable charges** (0.190.162, the owner: *«If the T5S3 is charging the battery I want the "breathe" effect on the backlight
// until it stops charging»*): true means the light of the glass does the house breath while the charger says there is current going to the
// cell, and that it stops when the cable goes or the cell is full. It is a setting of this board and not of the page: whoever has no backlight
// saves it and does nothing with it (docs/30, docs/50).
bool breathe_while_charging();
bool set_breathe_while_charging(bool on);

// **The charge announcement** (0.190.165, the owner: *«a toggle in Settings->System "Announce charge" ... that will show the "charging" splash when it
// detects that it is plugged in»*): true means the system shows the cable image when the charger starts giving current to the cell, and
// **once per cable**: until it is unplugged it does not come up again (docs/30, docs/50).
bool announce_charge();
bool set_announce_charge(bool on);

// **The button under the glass** (0.190.110, the owner: *«Add to Settings->Input a Toggle to enable or disable it "Use software
// button"»*): true means the system uses the touch area under the screen as one more key —the board's second button, which
// is really a piece of glass— and false means it leaves it to the page (docs/30, docs/50).
bool software_button();
bool set_software_button(bool on);

// **The touch mode** (0.190.107, the owner: *«add to Settings->Input a toggle that says "Adaptative touch scan"»*): true means the
// glass lowers the scans when nobody is there and raises them when there is a finger; false, it stays at maximum while the board is awake. The
// sleep, on the other hand, rules its own regime on each mode (docs/30, docs/50).
bool touch_adaptive();
bool set_touch_adaptive(bool on);

// **The light of the glass** (0.190.106, the owner: *«Add to Settings->System a toggle with "Use backlight" and a drop-down selector with all the
// valors possibles del backlight»*): whether the board lights its glass and with how much light. They are two keys because they are two
// decisions: turning it off does not forget the level somebody chose (docs/30, docs/50).
bool backlight();
bool set_backlight(bool on);
uint8_t backlight_level();
bool set_backlight_level(uint8_t level);

// **The rotation of the glass** (0.190.281, the owner: *«Add command»*, and the keyboard app that wants the page landscape while it is open):
// the turn a person chose with `rotate 90`, kept like every other preference of the glass so a board comes back the way it was
// left. `270` is the one the system has always used —the portrait page of 540 × 960 over the landscape glass— and anything that
// is not one of the four is not a turn and is refused with a word (docs/30, docs/50).
uint16_t rotation();
bool set_rotation(uint16_t degrees);

const char* log_level();
bool set_log_level(const char* word);


bool wake_on_touch();
bool set_wake_on_touch(bool on);

// Asks for a unit and persists it. `auto` prefers the card and falls back to the flash.
// False when the name is not one of the three, or when that unit is not mounted.
bool set_unit(const char* name);

// **And the storage of the settings is also the floor of the apps** (0.190.8, the owner: *«why are the history data of Battery
// and TimeClock lost when uploading a new firmware? … and I have an SD»*): `/data/<id>/` was always the flash and `-t uploadfs` rewrites the whole
// partition, and now it follows that same choice —`auto` is the card when there is one, which is what an upload does not touch (docs/30,
// docs/70). There is no new preference: the question is the same and the Paper has no DRAM for two answers.
//
// **And what is already in the flash does not move**: switching to the card starts the apps empty (the owner's decision of 18/11), so
// that the new row inherits nothing and a copy is a person's job (docs/70).
// **The clock of the chip is UTC and a person reads their own hour** (0.125.0): the system keeps the one number that
// joins them —how many minutes the local hour is ahead of UTC— and `time.local()` applies it, so an app that says
// "07:00 to 19:00" is saying it in the hour the person is living in and not in the one the quartz counts (docs/30,
// docs/60). It is a setting of the system and not of an app: `cfg tz +01:00` writes it, `time.tz()` does the same
// from Lua, and the two read the same value.
//
// **It is an offset and not a zone**: this system has no table of the world's zones and does not pretend to, so a
// board that lives where the hour changes twice a year has to be told the new offset —one command, twice a year—.
int16_t tz_minutes();
// Minutes east of UTC, from -14:00 to +14:00. False when the number is not a zone this clock could have.
bool set_tz_minutes(int32_t minutes);
// "+01:00", "-03:30" or "+00:00": the way the setting is written in the store and on the glass (seven characters and
// the null, so `cap` has to be eight).
bool tz_text(char* out, size_t cap, int32_t minutes);
// **Reads the two ways a person writes an offset**: `+01:00`, `-0330`, `+1`, `01:00` or a number of minutes on its
// own (`60`, `-90`). True when `text` is one of them, and then `minutes` holds it.
bool parse_tz(const char* text, int32_t& minutes);

// **El calendari de la persona** (0.170.0, docs/60, docs/90): which weekday a week begins on. It is a setting of the
// system and not of an app —`ui.month`, `time.utc`/`date` and any page that draws a month ask the same rule— and it
// survives a reboot like the offset of the hour does. The rule itself is `kernel/calendar.h`; this door keeps the choice,
// puts it in the calendar at boot, and answers the same value the calendar is using. **The leap day is not there**
// (0.192.57): a leap year is counted from the date and never kept (docs/50, docs/60).

// **Summer time** (0.182.0): the box of the Time zone page that the owner ticked and that was kept nowhere. It is a setting of
// the system and not a shift of a page, because the hour a person reads is the system's: the offset of the map plus, when this is
// on, **sixty minutes**. The RTC cannot do it —the BM8563 of the Paper counts seconds and has a century bit, not a rule of summer—
// and the chip's library would want a name of zone per country, which is a table this system does not carry (docs/30, docs/60).
bool dst();
bool set_dst(bool on);
// **The offset that counts**: the one the map says plus the hour of summer. `tz_minutes()` is still the map's, which is what an app
// shows and what `time.tz()` answers; this is the one that makes an hour of a person (docs/30, docs/60).
int16_t offset_minutes();
// **1 is Monday and 7 is Sunday**: Monday is the default of this system since its first calendar, and Sunday is the
// week a person may ask for with `cfg week sunday` or `time.week(7)` (docs/60).
uint8_t week_start();
bool set_week_start(uint8_t first);

// **The slice of a turn of Lua, which is the latency of the whole board** (0.174.7, docs/20, docs/75): how many
// instructions an app runs before the kernel takes the turn back for the glass, the keys and the radio. It is a setting
// and not a constant because it is a trade between the app's throughput and how long a finger waits, and that trade is
// this board's to make: `cfg turn 20000` writes it, `sys.turn()` reads it from Lua, and the boot puts it in the module
// that counts it. The number in force is the block ceiling of what was asked (the hook counts in blocks of 2000), which
// is why the door answers a number and not the text it was given.
uint32_t turn_instructions();
// What this build ships with, so `cfg turn` can say which of the two a person is looking at.
uint32_t turn_default();
// A slice is a count of digits: true when `text` is one of the numbers a slice may be. `instructions` holds it then.
bool parse_turn(const char* text, uint32_t& instructions);

// **The interpreter's memory ceiling** (0.192.94, the owner: *«from now on all memory Lua asks for has to be PSRAM exclusively»* and
// later, choosing how the number is decided: *«a `cfg mem <kb>` setting with half by default»*). With the interpreter living entirely in the
// extra memory, that ceiling stops being a decorative number: **it is what separates an app that grows from the system that has to keep
// painting**, because the page canvases, the thumbnails, the photos and the session memories are in the same house (docs/20, docs/75).
//
// **Zero means automatic**, which is half of what the board gives: the big house is shared by the system and the app, and what an app can
// prendre sol no pot ser tota (docs/30, docs/75).
uint32_t interpreter_mem_kb();
// Half of what the board gives, which is what rules when nobody has said anything.
uint32_t interpreter_mem_default_kb(uint32_t board_kb);
// `auto` (or `0`) is the default value and a number is kilobytes; nothing beyond what the board gives is a ceiling.
bool parse_interpreter_mem(const char* text, uint32_t& kb, uint32_t board_kb);
bool set_interpreter_mem(uint32_t kb);
// Applies the number now —the next turn of the app uses it— and saves it. False when the number is not a slice or when
// there is nowhere to keep it.
bool set_turn_instructions(uint32_t instructions);

// **The settings app, the one the panel button opens** (0.189.109, the owner: *«Link the Settings button of the drop-down panel
// of the system to the app <id: settings> If the app is not there nothing happens»*). The gear of the card was the console in the glass because
// there was no page of settings on the disk; now there is, and **which app it is is a choice of the person** like the app of the
// start: `cfg settings <id>` keeps the name, `none` says the gear does nothing, and the panel asks this door before it asks the
// shell to run anything (docs/30, docs/40).
const char* settings_app();
// What this build says when nobody has chosen, so the command can tell a person what the default of their board is.
const char* settings_default();
// Keeps the name (`nullptr`, "" or "none" clears it) and saves it. False when it could not be written.
bool set_settings_app(const char* id);

// **The speeds the CPU can use** (0.189.107, the owner: *«[X] Frequency scaling allowed: [X] 80Mhz [X] 160Mhz
// [X] 240Mhz»*): the board has three steps and the person chooses which of them the policy may move between. It is a
// setting of the system and not of an app, because the governor is the system's and a step it is not allowed to take is a
// step it must not take even for a paint: `cfg freq 240 off` keeps the ceiling at 160 and the board runs slower and lasts
// longer (docs/50, docs/60).
//
// **The mask is the setting and the words are what a person reads**: `80`, `160` and `240` are the three bits, and the
// store keeps the list as text —`80,160,240`— so `nvs` shows the truth without a table (docs/70).
const uint8_t kFreqAll = 0x07;  // the three steps: 80 is bit 0, 160 bit 1 and 240 bit 2
uint32_t freq_step_of(uint8_t bit);   // the step a bit of the mask names
uint8_t freq_mask();                  // what the governor may use, never zero
bool freq_allowed(uint32_t mhz);
// Turns a step on or off. **The last one cannot go**: a board with no allowed step is a board with no speed, so the
// refusal is a number and not a promise, and the caller gets the mask it still has.
bool set_freq_allowed(uint32_t mhz, bool on);
// The list as a person reads it: "80,160,240". False when the mask has no bit at all.
bool freq_text(char* out, size_t cap, uint8_t mask);
// `all`, `80,160` or `80 160 240` — the three steps a person may write, in any order and with a comma or a space between
// them. False when a step is not one of the three or when the list is empty.
bool parse_freq(const char* text, uint8_t& mask);

// The real path of one app's settings, for a person to read: "/sd/cfg/<id>".
bool dir_for_app(char* out, size_t cap, const char* app);

// **Whether the launcher sorts the apps by usage** (0.189.13): the switch is off by default, because the door of the apps has
// an order of its own —the flash's folder and then the card's— and a launcher that shuffles a person's page without being
// asked is a page nobody can find anything on. With it on, `home_eink` shows the apps from the most used to the least, and
// the count is the launcher's own business in a session of its own (docs/30, docs/40).
//
// It is a **preference of the system and not a shape of a page**, so it lives here and not in the session `state` of the
// app: what it says is how a person wants the launcher to behave, and the person asked for it with `cfg sort on`.
bool sort_by_usage();
// Saved as the two words a person reads in the store, `on` and `off`, like the calendar and the hour of summer.
bool set_sort_by_usage(bool on);
// **The six words a switch takes** (0.189.13): `on`, `true` and `yes` are one and the same, and `off`, `false` and `no`
// are the other. A person writes the word their head reaches for, and the store still keeps only `on` or `off`.
bool parse_switch(const char* text, bool& on);

// **The cursor blink, which belongs to everyone and not to one page** (0.189.34, the owner: *«Create a new cfg option called
// "cursor delay" Lengthen the cursor blink to 850 millis. This value is common to all the cursors of the system»*): the
// milliseconds a block of ink lasts before it turns, which is the box of one line, the box of several, the terminal of the
// shell and the note of the time clock at once. It is kept as the decimal text a person reads with `nvs` —`850`— and the
// boot puts it in `luabind`, which is the module that owns the clock of the caret: this door keeps the choice, like the
// slice of a turn (docs/30, docs/75).
int32_t cursor_delay();
int32_t cursor_delay_default();
// `delay` holds the number of milliseconds when the text is one a blink may be, and false when it is not.
bool parse_cursor_delay(const char* text, int32_t& delay);
// Applies it now —the next blink already uses it— and saves it. False when the number is not a blink or when there is
// nowhere to keep it.
bool set_cursor_delay(int32_t delay);

}  // namespace cfg
}  // namespace kernel

#endif  // LUNOK_KERNEL_CFG_H
