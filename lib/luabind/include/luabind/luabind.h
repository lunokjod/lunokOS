// The interpreter, as seen from the kernel.
//
// One state is created when an app starts and destroyed when it ends: nothing is
// shared between apps, and the ceiling is enforced by the allocator (docs/20 and
// docs/75). This layer knows nothing about files or the VFS on purpose: whoever
// has the source hands it in.
#ifndef LUNOK_LUABIND_LUABIND_H
#define LUNOK_LUABIND_LUABIND_H

#include <stddef.h>
#include <stdint.h>

#include "alarms/alarms.h"
#include "hal/hal.h"
#include "ink/ink.h"

namespace luabind {

// What the interpreter needs from a file system, filled in by whoever has one.
// The dependency goes this way on purpose: the kernel knows the VFS and the
// interpreter does not (docs/70), and a test can hand in its own ops.
class DirVisitor {
 public:
  virtual ~DirVisitor() {}
  // kFile, kDir as in hal::NodeType; size and mtime as the backend gives them.
  virtual void visit(const char* name, int type, uint32_t size, int64_t mtime) = 0;
};

// Why a file operation failed, in the words an app can test (docs/30).
enum class FsError : uint8_t {
  kOk = 0,
  kNoEnt,       // there is no such file or directory
  kInval,       // the path is not one this app may use
  kNoSpc,       // the room this app has is not enough
  kTooBig,      // a path or a name that does not fit
  kNoHandles,   // every file this system can have open at once is taken
  // **The disk said no** (0.190.24): the backend knows how and failed —a card that refuses the open, a sector that
  // does not take the bytes, a folder that cannot be made—, which is not the same as a backend that does not know how
  // and is the difference an app (and the person reading its line) needs (docs/30, docs/70).
  kIo,
  // **The door is an administrator's** (26/12/2026): emptying a volume is a decision of the system, and a page that is
  // not one reads this code and says so (docs/30, docs/70).
  kPerm,
  kUnsupported,  // the backend does not know how
  kUnavail      // what was asked for is not on this board right now
};

// A mount as the interpreter sees it: the name, the kind, and whether it takes
// writes. The room is not here on purpose: asking a backend for it walks the
// file system, and a list of mounts must not cost that (docs/70). fs.space(path)
// is the call that asks.
struct MountInfo {
  char path[16];
  char kind[12];
  bool writable;
};

struct FileOps {
  // Reads at most len bytes at offset into buf. Returns what it read, or -1.
  int32_t (*read_at)(const char* path, int64_t offset, char* buf, uint32_t len, FsError& err);
  // The size of a regular file, or -1 when it is not one.
  int64_t (*size)(const char* path, FsError& err);
  // True when the path is a directory.
  bool (*is_dir)(const char* path, FsError& err);
  // **The time of the file** (0.199.0): seconds since the epoch as the backend keeps them —the modification time
  // littlefs saves and the card's own—, or 0 when it does not know. It is what lets an app ask the age of a file
  // it downloaded instead of writing a mark of its own beside it (docs/30, docs/70).
  int64_t (*mtime)(const char* path, FsError& err);
  // Lists a directory, handing every entry to the visitor. False when it cannot.
  bool (*list)(const char* path, DirVisitor& visitor, FsError& err);
  // Writes a whole file: either the new contents are there or the old ones are
  // untouched, never half of each (docs/70).
  int64_t (*write_atomic)(const char* path, const char* data, size_t len, FsError& err);
  bool (*mkdir)(const char* path, FsError& err);
  bool (*remove)(const char* path, FsError& err);
  // **What is inside a folder, without touching it** (1.0.12, `fs.measure`): the walk an `rm -r` makes with the removal
  // taken out —how many files, how many folders and how many bytes—, so a page that is about to say what a delete takes
  // says a number and not "everything inside" (docs/30, docs/70).
  bool (*measure)(const char* path, uint32_t& files, uint32_t& folders, uint64_t& bytes, FsError& err);
  // **A folder and everything inside it, gone** (1.0.12, `fs.remove_all`): the recursion the prompt's `rm -r` and the
  // uninstall already had in the kernel, said to an app, answering what went. `fs.remove` is still the door of one file
  // and of a folder that is empty (docs/30, docs/70).
  bool (*remove_all)(const char* path, uint32_t& files, uint32_t& folders, uint64_t& bytes, FsError& err);
  bool (*rename)(const char* from, const char* to, FsError& err);
  // **Empty a volume** (0.171.0, docs/70): every file and folder of the mount a path lives on, and how many went. The
  // key-value store is a volume of this call too —`fs.format('/nvs')` erases every key, which is what formatting it
  // means— and a mount that cannot be emptied answers `E_UNSUPPORTED` and not a silent true (docs/30).
  bool (*format)(const char* path, uint32_t& removed, FsError& err);

  // An open file. The interpreter keeps the handle in a userdata and the kernel
  // keeps the file; the pool is what makes the ninth open fail with E_NO_HANDLES
  // instead of taking memory nobody accounted for (docs/70).
  int32_t (*open)(const char* path, const char* mode, FsError& err);
  int32_t (*file_read)(int32_t handle, char* buf, uint32_t len, FsError& err);
  int64_t (*file_write)(int32_t handle, const char* data, size_t len, FsError& err);
  int64_t (*file_position)(int32_t handle, FsError& err);
  bool (*file_seek)(int32_t handle, int64_t position, FsError& err);
  int64_t (*file_size)(int32_t handle, FsError& err);
  bool (*file_close)(int32_t handle, FsError& err);

  // The mounts, in the order the kernel keeps them. Returns how many were
  // written, which is at most max.
  uint32_t (*mounts)(MountInfo* out, uint32_t max);
  // Room on the mount a path lives on, in bytes. False when the backend cannot
  // say it, and that is not the same as there being none (docs/70).
  bool (*space)(const char* path, uint64_t& total, uint64_t& free_bytes, FsError& err);

  // **The face of a file, made by the system** (0.192.38, the owner: *«apps must not be the ones that make the thumbnails, the
  // system must»*): the thumbnail of a picture, written beside it as `.<name>.cache.ics` if it is not there yet, answered as the
  // path of that cache —or of the picture itself when it is already as small as a face—. The kernel scales, encodes and
  // writes it; the app only says which file it is drawing (docs/30, docs/46).
  bool (*thumbnail)(const char* path, int32_t max, char* out, size_t cap, const char*& why);

  // **A picture converted to the glass's format, where the app says** (1.0.10, `fs.pack`): the app names a picture and a path and the
  // system decodes it, fits it into a box of `side` pixels a side and writes it as the packing the glass takes. It is the step a page
  // cannot do itself and it is not a thumbnail: the packed picture goes where it is told, whatever size it already has (docs/30,
  // docs/46, docs/70).
  // **`gamma` is the tone of the conversion** (1.0.12): 1,0 is the grey as it is and bigger darkens the middle tones, which is what
  // a pale colour map needs on a glass of sixteen levels (docs/30, docs/46).
  bool (*pack)(const char* path, const char* to, int32_t side, float gamma, const char*& why);

  // Where the settings go: the unit behind /cfg, which is "sd" or "littlefs". An app
  // does not need to know it —it writes /cfg/... and the kernel decides— but the person
  // has to be able to ask and to change it, and that is what these three are for
  // (docs/30, docs/70).
  const char* (*cfg_unit)();
  bool (*cfg_set_unit)(const char* unit, FsError& err);
  // The real directory this app's settings land in, for showing: "/sd/cfg/<id>".
  int32_t (*cfg_dir)(char* out, size_t cap, FsError& err);

  // **The source of a module of the app that is running** (0.148.0, docs/46 D6): the text of `<name>.lua`, read from
  // the folder the app was installed in —the flash, or the card when it was installed there, and the app never learns
  // which— and from nowhere else. `name` is the one `require` was given: relative, with `/` for a folder inside the
  // app, and it may not climb (`..`), start at a unit or carry a dot — a module is a file of the app and its name is
  // the name of that file (docs/30, docs/70). **`module_size` is asked first** so that the block is the text's own
  // size and not the ceiling (docs/75), as `read_source` does with the entry of an app. `module_source` answers how
  // many bytes it wrote into `buf`, or -1 with `err` saying why — and `kTooBig` when the text does not fit, because
  // half a module is not a module.
  int32_t (*module_size)(const char* name, FsError& err);
  int32_t (*module_source)(const char* name, char* buf, uint32_t cap, FsError& err);
};

// Installs the file operations. Without them fs.* answers E_UNSUPPORTED.
void set_file_ops(const FileOps& ops);

// **The door of the apps, as an app asks for it** (0.153.0): a launcher has to know what is on the disk, and the
// system is the one that knows it —`/apps` is the door of `kernel::apps`, with the two disks together, the board filter
// and the manifest already read—. Walking `/apps` from Lua and reading a manifest per folder would be a second reader
// of the same file, and the second one is the one that goes wrong (docs/30, docs/40).
struct AppInfo {
  char id[40];
  char title[48];
  // **The version of the manifest** (0.189.22): the number the app says it is, which is what a launcher needs to know that the cell
  // it has cached —its title and its picture— is of an older app and has to be read again (docs/30, docs/40).
  char version[16];
  // **The picture, ready for `canvas:image`**: the path the disk answers for the icon of the app
  // (`/apps/<id>/res/icon.png`), or empty when its manifest names none (docs/40).
  char icon[96];
  bool launcher;    // the app says `"launcher": true`: a launcher's grid does not list it
  bool on_card;     // which half of the door answered
  // **Whether this board can run it** (1.0.0, and with the hardware since 1.0.5): the app names this board, this build makes
  // every table it asks for and the board has the hardware it wants. **`why` is the sentence when not**: empty when yes (docs/40).
  bool works_here;
  char why[96];
  // **What the file asks for** (1.0.5): the three lists as the manifest writes them, with the commas in between, so that a page
  // that wants to tell them does not have to read the manifest again —and cannot say something the system has not said— (docs/30, docs/40).
  char boards[96];
  char needs[96];
  // **What the app uses if it is there** (1.0.10): the hardware it declares as `optional`, which is not a reason to refuse it anywhere and
  // is the sentence that tells a person the page works either way (docs/30, docs/40).
  char optional[96];
  char permissions[192];
  // **And the rest of the manifest that a detail page shows** (1.0.5): the author, the entry file and the sentence were read from
  // the file by the App info page with a parser of its own —a second reader of the same file, which is exactly what this door exists to
  // avoid—, so now they travel with the answer and the page opens no manifest (docs/30, docs/40).
  char author[32];
  char entry[48];
  char description[160];
};

// Return false to stop the walk.
typedef bool (*AppVisitor)(const AppInfo& info, void* context);

struct AppsOps {
  // **The ids of the door and nothing else** (0.154.0): a walk of `/apps` that opens no manifest, because a launcher
  // draws the ids and a placeholder first and asks for the rest one app at a time —a page that waits for every
  // manifest and every picture before it shows anything is a page that arrives late and, if one app is slow, never—
  // (docs/30, docs/40).
  bool (*ids)(AppVisitor visitor, void* context);
  // **The manifest of one app**, read when the app that asked wants it. False with a reason when the door does not
  // know that id or its manifest is not one this system reads.
  bool (*info)(const char* id, AppInfo& out, char* why, size_t why_cap);
  // **Who opens a file, asked to the manifests** (0.190.257): the id of the app that claims the extension of `name` and
  // the switches it asked for when a browser hands it one (`opensArgs`), or false with the sentence that names the
  // extension nobody claims. It is the question the old browser asked the catalogue (`paperos.opener`) and it lives in
  // the system for the same reason `apps.info` does: the manifests are the door's to read, and a second reader of them is
  // the one that goes wrong (docs/30, docs/40, docs/45).
  bool (*opener)(const char* name, char* id, size_t id_cap, char* flags, size_t flags_cap, char* why,
                 size_t why_cap);
  // **Whether a manifest that is not on the disk runs here** (1.0.5): Moonlight downloads the manifest of an app from the repository before installing it,
  // and the question it has to ask is the same one the kernel asks for an app on the disk, with the same answer and the same
  // words. False only when the text is not a manifest that this system reads (docs/40, docs/41).
  bool (*judge)(const char* text, size_t len, const char* id, bool& runs, char* why, size_t why_cap);
  // **I el veredicte d'una fila de l'index** (1.0.6): the three lists as the index of the repository writes them —the boards, the
  // hardware and the tables, with the commas of a manifest—, so that the shop can say which of forty apps run here with one download
  // and without forty manifests. The answer is the system's and not the shop's (docs/40, docs/41).
  bool (*judge_fields)(const char* boards, const char* needs, const char* permissions, bool& runs, char* why,
                       size_t why_cap);
};

void set_apps_ops(const AppsOps& ops);

// **The memory of a session, kept by the kernel under a key of the app** (0.179.0): a cache an app builds once and finds
// again until the board is switched off or the memory runs short, which is the one that goes first when a block does not
// fit (docs/30, docs/75). The key belongs to **the app that asks** —the kernel is the one that knows its id— so `"apps"`
// is one block for a launcher and another for the app after it. `acquire` answers the bytes it really has in `got`, and
// nullptr when there is no room, which is an app without a cache and not a fault.
struct SessionOps {
  bool (*acquire)(const char* key, size_t bytes, size_t& got);
  bool (*release)(const char* key);
  // **The session can also be discarded from the app** (0.189.16): `sys.session_destroy(key)` takes the block of that key out
  // of the memory **and** its file out of `/session/<id>/<key>`, which is what `release` (keeps the file) and `clear`
  // (zeroes the bytes and the next run reads the file back anyway) do not do. The three numbers come back to the app so a
  // page can say what it threw away, and the id of the running app is the kernel's to know (docs/30, docs/75).
  bool (*destroy)(const char* key, uint32_t& blocks, uint32_t& files, size_t& bytes);
  // **A number that only goes up when a block is given back**: the relief takes every session memory when a block does
  // not fit, and an object of the app that still points at one has to be refused instead of writing into freed memory
  // (docs/75).
  uint32_t (*generation)();
  // **The bytes of a block, by offset** (0.190.174): a session of 32 KB or more can live in the memory behind the chip's
  // bank switcher, where there is no pointer to hold —only a window is mapped at a time—, so the interpreter asks for the
  // piece it needs instead of reading through `bytes`. `block:read`, `block:write` and `block:clear` go through these three
  // and a system without them (no kernel behind) says `E_UNSUPPORTED` (docs/30, docs/50, docs/75).
  uint32_t (*read)(const char* key, uint32_t offset, char* out, uint32_t cap);
  uint32_t (*write)(const char* key, uint32_t offset, const char* in, uint32_t bytes);
  bool (*clear)(const char* key);
  // **The block when it is linearly addressable** (1.1.93): nullptr for a banked block, which only
  // exists through a window, and for a block that is not there.
  const uint8_t* (*direct)(const char* key, size_t& size);
};

void set_session_ops(const SessionOps& ops);

// **The serial port, lent to an app** (0.189.20): the wire of a board is the way in —the prompt, the log— and a channel an
// app may need whole, and these three calls are the switch: `serial.claim()` takes it (the id of the running app is the
// kernel's to put), `serial.release()` gives it back, and `serial.claimed()` says who has it so a page can draw the truth.
// While it is ceded **the system writes nothing to it**: no prompt, no log echo, no table of `stats`; the app's own words
// still go there, because the app is who has the port (docs/30, docs/50). An app that ends gives it back by itself —the
// kernel does it when the app closes, like the light— so a wire never stays ceded to nobody.
struct SerialOps {
  bool (*claim)(const char* by);
  bool (*release)(const char* by);
  bool (*claimed)();
};

void set_serial_ops(const SerialOps& ops);

// **The door of a secret** (0.190.258): four calls and not one more, because a file of passwords needs exactly four things
// —entropy, a key, a seal and an open— and everything else (the format of the file, the screens, what is written around the
// block) is the app's. It is `paperos.crypto` of the old project with the same four names, and the block it makes is the
// same bytes, so a vault of the Paper opens here (docs/30, docs/45).
//
// The arithmetic is the kernel's (`kernel/crypto.cpp`, walked by `test/test_crypto`) and **the sizes are the standard's and
// not the app's**: a key is 64 bytes, a nonce 12, a tag 16, and a block carries 16 KB at most, which is one whole vault
// (docs/70). Every refusal is an `E_*` with a sentence: a band with no entropy, a key that is not the one `key()` makes, a
// text too big for one block, a blob too short to be one, or a tag that does not match.
struct CryptoOps {
  // Fills `len` bytes with the band's own entropy. False when this band has no source at all, and then `crypto.random` says
  // so instead of handing back a salt that everybody knows (docs/30, docs/50).
  bool (*random_bytes)(uint8_t* out, uint32_t len);
  // PBKDF2-HMAC-SHA256 (RFC 8018) of a password and a salt, `out_len` bytes out —64 in this house: the first 32 for the
  // cipher and the last 32 for the MAC—. The kernel is the one that says what a derivation cost, in its log and in its
  // meter, because the price of a key is a number to measure on the board and not a guess in a comment (docs/95).
  bool (*key)(const char* password, size_t password_len, const char* salt, size_t salt_len, uint32_t iterations,
              uint8_t* out, size_t out_len);
  // `nonce(12) | ciphertext | tag(16)` into `out`, which the caller has sized. False when there is no entropy, because a
  // nonce that repeats with the same key repeats the stream and that hands the plain text away.
  bool (*seal)(const uint8_t* key, size_t key_len, const char* text, size_t text_len, uint8_t* out, size_t out_len);
  // The plain text of a block, or -1 when the tag does not match —which is the same answer for a wrong key and for a file
  // somebody changed, on purpose: telling them apart would tell whoever has the file whether the password was close.
  int32_t (*open)(const uint8_t* key, size_t key_len, const uint8_t* blob, size_t blob_len, uint8_t* out, uint32_t cap);
};

void set_crypto_ops(const CryptoOps& ops);

// **The settings of the system, for an app** (0.189.13): until now a setting was a thing only the prompt could read, and
// an app that had to obey one —the launcher and `sort apps by usage`— had no door at all: `/cfg` is the mount of the
// *app's own* folder and the system's keys are not in it (docs/30, docs/70). This is that door, and it is **one struct of
// plain values filled by the kernel** and not nine function pointers, because what an app wants is a snapshot of the
// settings and not a conversation: `sys.settings()` turns it into a Lua table with the same words `cfg` prints.
struct Settings {
  // The words, as the prompt writes them: `sd`, `qwerty`, `home_eink`, `monday`, `+01:00`.
  const char* unit = "";
  const char* keyboard = "";
  const char* boot = "";
  const char* home = "";
  const char* week = "monday";
  const char* tz = "+00:00";
  // The two switches and the one number, with the types a page wants to compare. **The leap day is not there** (0.192.57):
  // a leap year is counted from the date, so there is no setting to hand a page (docs/30, docs/60).
  bool dst = false;
  bool sort_by_usage = false;
  uint32_t turn = 0;
  // **El parpalleig del cursor** (0.189.106): the milliseconds of a block of ink, which is a setting of the whole system.
  int32_t cursor_delay = 0;
  // **The app that opens the gear button of the panel** (0.189.109): the name, or the empty string when the gear does nothing. It is
  // here because this table is «the same thing `cfg` prints at the prompt» and that line prints it too (docs/30, docs/40).
  const char* settings_app = "";
};

struct SettingsOps {
  // Fills `into` with what the system has now. False when this build keeps no settings at all.
  bool (*read)(Settings& into);
};

void set_settings_ops(const SettingsOps& ops);

// **The counters of the system, for a page** (0.189.108, the owner: *«if possible take from the statistics the timings of
// the lua apps, so one can judge what the magic number is»*): the numbers `stats` prints, as two numbers a page can divide
// instead of a table of text it would have to parse. `count` is how many meters this build has, `name` is the word of one of
// them —`kernel.loop`, `lua.run`, `lua.own`, `lua.call`…— and `read` answers the calls and the microseconds of one of them,
// false when the word is not a meter of this build. **A page says the mean and not the total**: what a turn of the
// interpreter costs is the number that decides a slice, and it is `us / calls` (docs/30, docs/75, docs/95).
struct StatsOps {
  uint8_t (*count)();
  const char* (*name)(uint8_t id);
  bool (*read)(uint8_t id, uint32_t* calls, uint64_t* us);
  // **And the three columns that the prompt's table has always had** (0.192.36): the shortest call, the longest one and the moment of
  // the last one —counted from the last `stats reset`—, which is what a page of statistics needs to say what a meter costs *when it
  // goes wrong* and not only on average. `sys.stats(word)` answers them **behind** the two it already answered, so a caller that takes
  // two numbers keeps working (docs/30, docs/75).
  bool (*read_full)(uint8_t id, uint32_t* calls, uint64_t* us, uint32_t* min_us, uint32_t* max_us, uint32_t* last_ms);
};

void set_stats_ops(const StatsOps& ops);

// **The write door of the settings** (0.189.106, the owner: *«Lua app of system Settings … Analyse all the options of the
// cfg command»*): the panel of Settings is the person's own hand, and what `cfg` writes at the prompt a page has to be able
// to write too —`time.tz` and `fs.cfg` have been doing exactly that since they were born—. **Each pair is one setting**: the
// value in force is answered by the getter (`cfg.turn()`) and the setter answers false when the value is not one the system
// takes, so a page never has to guess what happened (docs/30, docs/70).
//
// The doors are the ones of `cfg` and not a second copy of its rules: the keyboard is asked to the UI (which is the one that
// knows which ids exist) and the home app to the door of the apps (which is the one that knows which ids run on this board).
struct CfgOps {
  const char* (*keyboard)();
  bool (*set_keyboard)(const char* id);
  const char* (*boot)();
  bool (*set_boot)(const char* word);
  const char* (*home)();
  bool (*set_home)(const char* id);
  bool (*sort_by_usage)();
  // **The switch of Settings→Clock** (0.192.63): whether the clock trusts the sky. It is a preference of the person and it lives in `/cfg`
  // like the others, so the page saves it through the same door as the rest (docs/30, docs/60).
  bool (*gps_sync)();
  bool (*set_gps_sync)(bool on);
  bool (*set_sort_by_usage)(bool on);
  uint32_t (*turn)();
  bool (*set_turn)(uint32_t instructions);
  // **The memory ceiling of the interpreter** (0.192.94): zero means `auto`, which is half of what the board gives, and a number is
  // kilobytes. It is the same preference as the `cfg mem` command and it lives in `/cfg` (docs/20, docs/30).
  uint32_t (*memory)();
  bool (*set_memory)(uint32_t kb);
  int32_t (*cursor_delay)();
  bool (*set_cursor_delay)(int32_t ms);
  // **The lists a page needs for a drop-down**: the ids of the keyboards this build carries and the words
  // of the boot pictures the disk has, copied into the caller's arrays. The count is answered when `out` is null.
  uint8_t (*keyboards)(const char** out, uint8_t capacity);
  uint8_t (*boots)(const char** out, uint8_t capacity);
  // **The processor speeds that the policy can use** (0.189.107): the mask of the three steps —80, 160 and
  // 240— and the door that turns one on or off. The mask is the setting and the page shows it as three switches, which is
  // the same bit the governor reads (docs/50, docs/60).
  uint8_t (*freq_mask)();
  bool (*set_freq_allowed)(uint32_t mhz, bool on);
  // **The app that opens the gear button of the panel** (0.189.109): a name like the app of the start, and an empty one for a gear
  // that does nothing. The page of the settings shows it as a field of the system and a person picks another app of the disk
  // (docs/30, docs/40).
  const char* (*settings_app)();
  bool (*set_settings_app)(const char* id);
  // **The lock of the screen** (0.189.150): the page that covers the glass, the switch that runs it at the start and after
  // a sleep, and the minutes without a hand on the board. The three are settings of the system and the page of Privacy writes
  // them with these doors, so the app and the prompt cannot disagree about what a lock is (docs/30, docs/40, docs/60).
  const char* (*lock_app)();
  bool (*set_lock_app)(const char* id);
  bool (*lock_on)();
  bool (*set_lock_on)(bool on);
  uint8_t (*lock_after_minutes)();
  bool (*set_lock_after_minutes)(uint8_t minutes);
  // **Whether the board sleeps on its own** (0.190.5): the idle policy of the board until its next alarm, which is a switch of the System tab and
  // a setting a person keeps. Off, the board stays awake whatever the clock says (docs/30, docs/60).
  bool (*sleep_on)();
  bool (*set_sleep_on)(bool on);
  // **How much stillness before sleep** (0.190.9): the seconds of the three the page offers —ten, sixty and three hundred—, which is
  // the number the policy reads before it powers the board off (docs/30, docs/60).
  uint16_t (*idle_seconds)();
  bool (*set_idle_seconds)(uint16_t seconds);
  // **Whether the glass wakes the deep sleep** (0.190.16): the third door of a deep sleep, off by default and a setting of the Battery tab.
  // The answer is the system's and not the page's, like the others (docs/30, docs/60).
  bool (*wake_on_touch)();
  bool (*set_wake_on_touch)(bool on);
  // **The console as a door of the nap** (0.190.147): the switch of the Battery tab, a door of the board like the glass's.
  bool (*uart_wake)();
  bool (*set_uart_wake)(bool on);
  // **Whether the waits are spent sleeping** (0.190.63): the light sleep the system takes instead of waiting, on by default and a switch of
  // the Battery tab. A board that cannot nap keeps the setting and does nothing with it, which is what `can_nap` answers (docs/30, docs/50).
  bool (*nap_on)();
  bool (*set_nap_on)(bool on);
  // **The Bluetooth keyboard** (0.190.180): the switch of the page, which really opens and closes the radio —while it is on the board does not
  // nap— and it is saved like all the others (docs/30, docs/50).
  bool (*bt_on)();
  bool (*set_bt_on)(bool on);
  // **The lock of the wifi radio** (0.200.56): **the same as the key of the drop-down panel of the bar** (the owner: *«this padlock is the
  // same as the one of the top drop-down panel»*), that is `cfg::wifi_on`/`cfg::set_wifi_on`, which is what `cfg wifi on|off` also does.
  // Turning it on raises the radio for real and, if it does not start, the lock **does not stay on** and the log says so; turning it off releases what there
  // was. It is not «connected»: it is «the radio can work» (docs/30, docs/50).
  bool (*wifi_on)();
  bool (*set_wifi_on)(bool on);
  // **And the receiver of the sky** (1.0.12, the owner: *«Make the GPS able to keep working in the background … a button like the bluetooth and
  // wifi one is the way»*): `cfg::gps_on`/`cfg::set_gps_on`, the same as `cfg gps on|off`, and what makes the icon of the bar and the
  // log of the card live with no app open (docs/30, docs/50).
  bool (*gps_on)();
  bool (*set_gps_on)(bool on);
  // **What this board is to another device is no longer chosen** (0.191.0): `bt_mode`/`set_bt_mode` lived here because the mode was saved in
  // the shop, and the board always publishes the keyboard and the mouse; the switch is `bt_on`/`set_bt_on` and that is all (docs/30, docs/50).
  // **The level of the log** (0.190.89): the row of the System tab, a word of four —`debug`, `info`, `warn`, `error`— read by the ring
  // and by nobody else. The page shows what the system obeys and not what it asked for (docs/30, docs/50).
  const char* (*log_level)();
  bool (*set_log_level)(const char* word);
  // **The light of the glass** (0.190.106): the switch *Use backlight* and the level of the drop-down of the System tab. The page reads what
  // stands and writes what it wants, and the kernel applies the level to the board's light when it changes (docs/30, docs/50).
  // **The regime of the touch** (0.190.107): the switch *Adaptative touch scan* of the Input tab. True is the glass that lowers the scans when
  // there is nobody; sleep commands its regime to each mode (docs/30, docs/50).
  bool (*software_button)();
  bool (*set_software_button)(bool on);
  bool (*touch_adaptive)();
  bool (*set_touch_adaptive)(bool on);
  bool (*backlight)();
  bool (*set_backlight)(bool on);
  uint8_t (*backlight_level)();
  bool (*set_backlight_level)(uint8_t level);
  // **The light that goes off when nobody watches** (0.190.118): the switch *Dim when idle* of the System tab. The minute is the system's and what
  // the page saves is whether the light of the glass can go down on its own; who turns it off and on is `led` (docs/30, docs/50).
  bool (*dim_when_idle)();
  bool (*set_dim_when_idle)(bool on);
  // **The glass that breathes with the cable plugged in** (0.190.162): the switch of the Battery tab.
  bool (*breathe_while_charging)();
  bool (*set_breathe_while_charging)(bool on);
  // **The notice of the charge** (0.190.165): the switch of the System tab.
  bool (*announce_charge)();
  bool (*set_announce_charge)(bool on);
};

void set_cfg_ops(const CfgOps& ops);

// **The Bluetooth keyboard, which is a door and not a network** (0.190.180): what an app can do with the radio of the board —say whether
// there is one, whether somebody is connected, and write characters into it—. It has no page and no session and nothing comes back, o
// so there is no `read` here: what comes out are characters (docs/30, docs/50).
struct BtOps {
  bool (*available)();
  bool (*connected)();
  // **How many characters went out** of the ones asked for: a keyboard with nobody at the other end sends nothing and that is not an error, it is a
  // resposta (docs/30).
  size_t (*type)(const char* text);
  // **And what a page needs to be a mouse and a keyboard at once** (0.190.204): its own name to pair with, and the two calls of
  // the pointer —a movement and a click—. **The mode is no longer there** (0.191.0): the board always publishes both things and what an app
  // does with it changes nothing of what has been announced (docs/30, docs/50).
  const char* (*name)();
  bool (*move)(int dx, int dy);
  bool (*click)(const char* button);
  // **Connected and listened are not the same** (0.190.208): the other end writes the CCCD of the report it wants to receive a moment after
  // connecting, and until it does what is sent arrives nowhere. A page that knows this says it instead of leaving a person
  // typing into the void (docs/30, docs/50). **And since 0.191.0 one of the two can be asked for** —`'keyboard'` or `'mouse'`, and neither of the
  // two means «any»—, because the board publishes two and the other end can turn one on and not the other (docs/30).
  bool (*ready)(const char* which);
  // **The two services that the device side can offer besides the keyboard** (0.200.57): the battery level (Battery Service) and the
  // system console (Nordic UART Service). Each one can be turned on and off, and what comes back is what remains (docs/30, docs/50).
  bool (*battery_on)();
  bool (*set_battery_on)(bool on);
  bool (*console_on)();
  bool (*set_console_on)(bool on);
  // **And the reason, when the driver has one** (0.200.63): `bt.battery(true)` answers `nil` and an error table when the radio did
  // not come up, and the table carries `code` and `message`; that is what makes the message the sentence of the hardware —the NimBLE
  // stack with the bytes it had— and not four letters (docs/30, docs/50).
  const char* (*last_error)();
  // **The keyboard and the mouse, one by one** (0.200.58): the report map of this board carries both and does not change, so these two say
  // **whether the board writes through one of them** (docs/30, docs/50).
  bool (*keyboard_on)();
  bool (*set_keyboard_on)(bool on);
  bool (*mouse_on)();
  bool (*set_mouse_on)(bool on);
  // ---- the host (0.200.57) ----
  //
  // **The other direction**: the board is the host and somebody else's keyboard writes into the system. The bluetooth page is the one
  // that asks for it, and the calls are the same as the prompt's (`bt host …`) (docs/30, docs/50).
  bool (*can_host)();
  bool (*host_on)();
  bool (*host_is_up)();
  bool (*set_host_on)(bool on);
  bool (*host_connected)();
  bool (*host_remembers)();
  bool (*host_reconnect)();
  void (*host_forget)();
  // **A device of the scan**, as the radio heard it: this library knows nothing of `bt::Peer`, so the fields that
  // a page needs travel here and not the struct of the kernel (docs/20, docs/30).
  struct Peer {
    char name[25];
    int8_t rssi;
    bool hid;
  };
  // **Scan and wait**: it fills `out` and answers how many there are; it is the call that blocks the one that asks for it, and the page says so first.
  uint8_t (*host_scan)(uint32_t ms, Peer* out, uint8_t cap);
  bool (*host_pair)(uint8_t index);
};
void set_bt_ops(const BtOps& ops);

// **A session of the shell for an app** (0.159.0): the shell is the system's and not the wire's, so an app can ask
// for one and talk to it through three pipes —the lines in, the answers out and the complaints out— with no console
// in the middle, no prompt and no echo. It is a table of function pointers and not a dependency: `luabind` never
// includes the kernel (docs/20, docs/30).
//
// `open` answers a handle, one based, or zero with the reason in `why`. `read` and `read_error` answer the bytes they
// took and never more than they were given; `dropped` is the bytes that did not fit the pipes, because an app that
// stops reading must not stop the shell (docs/30, docs/75).
struct ShellOps {
  uint8_t (*open)(char* why, size_t why_cap);
  void (*close)(uint8_t id);
  bool (*write)(uint8_t id, const char* data, size_t len);
  size_t (*read)(uint8_t id, char* out, size_t cap);
  size_t (*read_error)(uint8_t id, char* out, size_t cap);
  uint32_t (*dropped)(uint8_t id);
  // **The words of the commands of the prompt** (0.189.9): the names of everything the shell answers —`help`, `mem`, `apps`,
  // …— so the app of the shell can offer them as a list a person picks from instead of typing one (docs/30). It fills `names`
  // with pointers the kernel owns and answers how many there are, which is what an app asks for with `sys.commands()`.
  uint8_t (*commands)(const char** names, uint8_t cap);
};

void set_shell_ops(const ShellOps& ops);

// **Where an app's console words go** (0.160.0): `run x &` starts an app with its stdin, stdout and stderr **detached
// from the session that started it**, so its `print` cannot land on a prompt somebody is typing at. The kernel says
// which of the two it is —the terminal, or the sink it installs, which is the log— and there is no thread anywhere:
// the app is polled by the same turn of the kernel as always (docs/30, docs/50).
void set_console_attached(bool attached);
void set_console_away(void (*write)(const char* text, size_t len));

// **Starting another app from an app** (0.153.0): what a launcher does when a finger presses a picture. It is a wish
// and not a switch —the app that asks is the one the interpreter belongs to, so closing it inside the call would
// destroy the state the call is running in—. The kernel takes the wish after the turn: the app in front goes away with
// its goodbye hooks and the one asked for comes up in its place. Until then `app.run` has answered `true` and nothing
// has happened yet, which is what the docs promise (docs/30, docs/90).
struct AppOps {
  // False with a reason when there is no such app, when it names another board, or when it is the app that asks.
  // **`back` is the page the person comes back to**: true means the app that asked is started again when the one it
  // opened ends, which is what a launcher wants and the only way back on a board with three keys (docs/30, docs/90).
  // **And its switches** (0.189.161): a string the app that is started reads as `app.args.flags`, which is how the
  // launcher opens the page of an app's details (`app.run('appinfo', true, '-d battery')`). Null is no switches.
  // **And the file it is given** (0.190.257): `path` is a file the app is asked to open, handed to it as
  // `app.args.path` the way the prompt's `run <id> <path>` does it; null is an app that starts with no file. It is what a
  // browser needs to hand a file to whoever opens it, and it is the second half of `paperos.opener` (docs/30, docs/45).
  bool (*run)(const char* id, bool back, const char* flags, const char* path, char* why, size_t why_cap);
  // **The views of the app in front** (0.163.0): how many pages it has on top of its first one, and the two calls that
  // move that number. They are the kernel's counter and not the app's, because a pinch means the same wish in every
  // app and an app that had to keep the number itself is an app that can get it wrong (docs/30, docs/46).
  uint8_t (*views)();
  uint8_t (*push_view)();
  uint8_t (*pop_view)();
  // **A restart asked for by an app** (0.171.0): the page of the eraser finishes by offering one, and an app that wipes
  // the store it is running on cannot be trusted to keep running. **The reason is written and it is the app's**: the
  // kernel puts the picture of the moment on the glass, says in the log who asked and why, and restarts — what the
  // prompt's `reboot` does, with a name in front of it (docs/30, docs/50).
  bool (*reboot)(const char* reason);
};

void set_app_ops(const AppOps& ops);

// **The system went back one view** (0.163.0): `on_back(depth)` is called between turns, like `on_resize` and the
// other hooks, with **the number of views the app has left** —zero is «the only page the app has», which is where a
// pinch does not come back to but closes the app—. False when the app has no such hook, and an app that pushes views
// and does not listen is an app whose glass stays on the page it left (docs/30).
bool call_back(uint8_t depth);

// **The hour of the person, which is a setting of the system** (0.125.0): the chip counts UTC and every clock a person
// reads is local, so the kernel keeps one number —the minutes the local hour is ahead of UTC— and this is how the
// interpreter asks for it and changes it. It is a hook and not a table of zones because a zone table is a megabyte and
// an offset is two bytes, and because `cfg tz +01:00` from the prompt writes exactly the same value (docs/30, docs/60).
struct TimeOps {
  // The minutes east of UTC, as the settings have them.
  int32_t (*tz_minutes)();
  // Writes it. False when the number is not a zone the clock could have, or when the store refused.
  bool (*set_tz_minutes)(int32_t minutes);
  // **Reads the two ways a person writes an offset** —`+01:00`, `-0330`, `60`— and refuses what is neither. It is the
  // kernel's own parser and not a second one written here: the prompt and an app have to accept the same words
  // (docs/30, docs/60).
  bool (*parse_tz)(const char* text, int32_t& minutes);
  // **Which weekday a date falls on, 1 for Monday and 7 for Sunday**: the rule of the leap years and the count of
  // Sakamoto live once in this system (`kernel/calendar.h`), and a second copy written here would be a second answer
  // that disagrees twice a year (docs/60, docs/90).
  uint8_t (*weekday_of)(uint16_t year, uint8_t month, uint8_t day);
  // **El primer dia de la setmana** (0.170.0): which weekday a week begins on. It is the kernel's —`kernel/calendar.h`— and
  // the call is only the door, the same way `set_tz_minutes` is the door of the offset (docs/30, docs/60). **The leap
  // day has no door** (0.192.57): `time.leap()` answers what the Gregorian calendar says about the year of the clock, and
  // the rule lives only once in `hal::is_leap_year` (docs/50, docs/60).
  // **L'hora d'estiu** (0.182.0): whether the hour a person reads is the offset of the map plus sixty minutes, and the offset
  // that counts —the map's plus that hour—. It is a setting of the system because the RTC counts seconds and has no summer and
  // the chip's library would want a zone name per country (docs/30, docs/60).
  bool (*dst)();
  bool (*set_dst)(bool on);
  int32_t (*offset_minutes)();
  uint8_t (*week_start)();
  bool (*set_week_start)(uint8_t first);
};

void set_time_ops(const TimeOps& ops);

// What net.caps() may say. A bit is only promised when the board really has it
// (docs/30, docs/50).
enum NetFeature : uint32_t {
  kNetWifi = 1u << 0,
  kNetHttp = 1u << 1,
  kNetTls = 1u << 2,
  kNetProv = 1u << 3,
  // **The server and the announcement** (1.1.0): what this board can **listen to** and what it can **say about itself** on the network. They are
  // bits of the stack and not capabilities of the hardware, which is why they are here and not in `sys.caps()` (docs/30, docs/47).
  kNetWeb = 1u << 4,
  kNetMdns = 1u << 5
};

// Why a download did not go into the queue. The interpreter tells one from the
// other because they are not the same mistake: an address that does not fit is
// the app's, and a busy radio is not (docs/30).
enum class NetRefuse : uint8_t {
  kOk = 0,
  kNoRadio,  // this board has no network at all
  kBusy,     // the radio is doing something else, or the queue is full
  kTooBig,   // the address is longer than the queue carries
  kInval,    // nothing to ask for
  kNoVolume  // the place the page was to be written to is not on this board
};

// The network as the interpreter uses it: **start it and let go**. There is no
// blocking call here, and no timeout either: the kernel keeps the deadline and
// answers with net_progress when it is done (docs/30).
struct NetOps {
  bool (*connect)(const char* ssid, const char* pass, uint32_t timeout_ms);
  // Connects with the network the board has stored, so an app does not need to
  // know the password after provisioning (docs/50).
  bool (*connect_stored)(uint32_t timeout_ms);
  // Hands the network to the board from outside and waits for the station to be
  // up. False when there is no radio, one thing is already running, or the
  // board cannot start (docs/50).
  bool (*provision)(const char* pop, const char* service_name, uint32_t timeout_ms);
  bool (*provisioned)();
  // Puts a network in the board's store and starts the association with it. False
  // when there is no radio, or when the store refuses (docs/50).
  bool (*add_network)(const char* ssid, const char* pass, uint32_t timeout_ms);
  // Starts a scan of the networks around. False when there is no radio or the
  // radio is busy; the count arrives with net_progress (docs/50).
  bool (*scan_start)(uint32_t timeout_ms);
  // Writes the network the board has stored into out. False when there is none.
  bool (*stored_ssid)(char* out, size_t cap);
  // One entry of the last finished scan, for an app that wants to show a list.
  bool (*scan_record)(uint32_t index, char* ssid, size_t cap, int32_t& rssi);
  bool (*forget)();
  // **The list of networks the board knows** (0.200.56): the wifi app shows them and forgets them one by one, and what a person has
  // saved must not be visible only through the prompt. `known_count` and `known_at` are the list (with the key, which is what `wifi` already shows),
  // `known_last` is the pointer of the one that worked last and `forget_named` takes one out of the list and out of the driver's copy (docs/30,
  // docs/50).
  uint8_t (*known_count)();
  bool (*known_at)(uint8_t index, char* ssid, size_t cap, char* pass, size_t pass_cap);
  int8_t (*known_last)();
  bool (*forget_named)(const char* ssid);
  // Sets the clock from a time server; the answer is `true` when the clock is set
  // (docs/30, docs/60).
  bool (*ntp_start)(const char* server, uint32_t timeout_ms);
  // Downloads a page. It needs the network like the time server does, and the
  // answer is a status and a body, not a yes (docs/30).
  // **`cert_pem` is the certificate to speak with, or `nullptr`** (1.1.7, docs/47): a self-signed server like the camera
  // of this system is under no authority, and what is done is not to skip the check but to say which certificate is expected.
  NetRefuse (*http_get)(const char* url, uint32_t max_bytes, uint32_t timeout_ms, const char* cert_pem, bool insecure);
  // **Una ordre** (0.199.3): a POST with no body, which is what a media server's commands are (`PlayPause`, `Seek`,
  // `ToggleMute`). The answer is the status and a short body, so the app reads a number and not a page (docs/30).
  NetRefuse (*http_post)(const char* url, uint32_t timeout_ms);
  // **A POST with a body and its headers** (26/12/2026): the door a chat with a language model asks for (docs/30).
  NetRefuse (*http_send)(const char* url, const char* body, uint32_t body_len, const char* const* header_names,
                         const char* const* header_values, uint8_t header_count, uint32_t max_bytes,
                         uint32_t timeout_ms);
  // Downloads a page **into a file**: the whole page goes to the volume the path names, however long
  // it is, and the answer says how many bytes did and where they are (docs/30).
  NetRefuse (*download)(const char* url, const char* path, uint32_t timeout_ms, const char* cert_pem, bool insecure);
  void (*cancel)();  // the app that asked is gone
  bool (*disconnect)();
  // 0 off, 1 connecting, 2 up, 3 failed: hal::NetState as a number, so that this
  // library keeps knowing nothing about the HAL.
  uint8_t (*state)();
  uint32_t (*features)();
  // **Where the board is** (1.1.0): the address DHCP has given it and the signal of the network, which is what a camera has to be able to
  // publish when somebody looks for it and mDNS does not arrive (docs/30, docs/47).
  bool (*ip)(char* out, size_t cap);
  int32_t (*rssi)();
};

void set_net_ops(const NetOps& ops);

// The power of the board, as the interpreter uses it. The sleep mode is a number
// (0 light, 1 deep) so that this library keeps knowing nothing about the HAL, the
// same way `state` is (docs/30).
struct PowerOps {
  bool (*can_sleep)(uint8_t mode);
  // Blocks until the board is back and **never returns from a deep sleep**: the
  // board restarts and the app comes back from the session record (docs/90).
  bool (*sleep)(uint8_t mode, int64_t at_epoch_ms);
  // False when the board has no gauge, which is not the same as empty (docs/75).
  bool (*battery)(int& mv, int& pct, bool& charging);
  // **What a charge gauge knows and a divider on an ADC does not** (0.190.155): the current that is going in or out of the cell
  // and the capacity that is left. Absent —null— on a board whose battery is two resistors and an ADC, and the numbers the part
  // does not say arrive as `hal::IPower::kUnknown` and never as a zero that would be read as a measurement (docs/30, docs/50).
  bool (*battery_detail)(hal::IPower::BatteryDetail& out);
  // **El carregador** (0.190.156): the cable, what it is and what is going into the cell, which is the other half of the same
  // question and the one that a board with only a gauge cannot answer. Null on a board without one (docs/30, docs/50).
  bool (*charger_detail)(hal::IPower::ChargerDetail& out);
  bool (*keep_awake)(bool on);
  bool (*keeping_awake)();
  const char* (*wakes)();
  // **Sleep with the keys alive** (0.189.25): the board keeps its supply and the chip sleeps until a key is pressed, so the
  // page stays on the glass and the app comes back at the next boot —a deep sleep is a reset and not a resume—. The reason
  // is the app's and goes to the log with the name of who asked; **when it works it does not return**, and false is a board
  // whose keys cannot wake it, said before anything is painted (docs/30, docs/50, docs/90).
  bool (*sleep_with_the_keys)(const char* reason);
  // The processor speed: what it is, and the change to a step the board has. A
  // step it does not have is refused, never rounded (docs/30).
  uint32_t (*cpu_mhz)();
  bool (*set_cpu_mhz)(uint32_t mhz);
  // **The automatic policy of the speed** (0.189.107): whether the load decides the step. `power.cpu(<mhz>)` fixes one and
  // stops it; these two are how a page reads the switch and turns it back on, which is the same pair the prompt has
  // (`power auto on|off`, docs/30, docs/50).
  bool (*cpu_auto)();
  void (*set_cpu_auto)(bool on);
  // **The idle counter of the person** (0.190.9, the owner: *«the system exposes this value to the lua apps that want to
  // know it. it is the idle counter of the user»*): the milliseconds since a hand was last on the board —a byte of console, a finger
  // on the glass, a key of the dial—, which is the **one** counter the deep sleep and the lock read. An app that dims a page, that
  // stops a game or that says "you have been reading for an hour" asks here, and no app keeps a copy (docs/30, docs/60).
  int64_t (*idle_ms)();
  // **The load of the system** (0.192.48): one reading of the window —a quarter of a second, or the time since somebody last asked
  // if that is longer— that answers, in tenths of a point, the share of it that the kernel spent working and not waiting, and in
  // `word` the name of the speed policy that goes with it.
  // **One call and not two**, because the number and the word cannot come from two different windows; and it is the same pair that
  // the `load` of the prompt prints, so a page cannot say something the board does not think (docs/30, docs/50, docs/60).
  uint32_t (*load)(const char** word);
};

void set_power_ops(const PowerOps& ops);

// One effect of the light, as an app asks for it. Plain numbers and not the kernel's
// struct, so the interpreter and the policy do not have to share a header for one
// message: the numbers are the ones in `kernel/led.h` and the names are the same on both
// sides (docs/30).
struct LedEffectSpec {
  uint8_t kind;  // 0 none, 1 breathe, 2 blink, 3 sos, 4 bounce
  uint8_t red;
  uint8_t green;
  uint8_t blue;
  // The other end of the ramp the effect runs along its cycle (docs/30).
  uint8_t red2;
  uint8_t green2;
  uint8_t blue2;
  uint32_t period_ms;
  uint32_t cycles;  // 0 = until it is stopped
  int32_t pixel;    // -1 = the whole light
  uint8_t level;    // the brightest this effect may get
};

// The light of the board, as the interpreter uses it. An app takes a colour or plays an
// effect while it is in front and gives it back when it goes; the system's four effects
// are the app's to redefine and not the kernel's to keep (docs/30).
struct LedOps {
  uint32_t (*count)();
  // The highest a channel may be driven at on this board (docs/30).
  uint32_t (*max_value)();
  bool (*set_colour)(uint8_t r, uint8_t g, uint8_t b);
  // One light of a strip, for a board with more than one (docs/30).
  bool (*set_pixel)(uint32_t index, uint8_t r, uint8_t g, uint8_t b);
  void (*clear_colour)();
  bool (*has_colour)();
  // An effect that runs on the turn clock and never blocks (docs/30).
  bool (*play)(const LedEffectSpec& effect);
  // Give it back: now, or fading to black over the milliseconds asked for (docs/30).
  void (*stop)(uint32_t fade_ms);
  // The effect the app is playing, if any, and how long it has been playing (docs/30).
  bool (*effect)(LedEffectSpec& out, uint32_t& elapsed_ms);
  // The system's four effects: read one, change it, put the maker's back (docs/30).
  bool (*system_effect)(uint8_t trigger, LedEffectSpec& out);
  bool (*set_system_effect)(uint8_t trigger, const LedEffectSpec& effect);
  void (*restore_system_effect)(uint8_t trigger);
  // The names of both, so the interpreter does not keep a second list of them that can
  // disagree with the kernel's (docs/30).
  const char* (*effect_name)(uint8_t kind);
  bool (*effect_from_name)(const char* name, uint8_t& kind);
  const char* (*trigger_name)(uint8_t trigger);
  bool (*trigger_from_name)(const char* name, uint8_t& trigger);
  // **What this light is** (0.190.106): `light` or `backlight`, said by the board, so that an app —and the settings page— knows whether
  // this board has a light that illuminates the glass (docs/30, docs/50).
  const char* (*role)();
};

void set_led_ops(const LedOps& ops);

// The ambient sensor, as the interpreter uses it. A board without one leaves the operation absent
// and env.read() answers E_UNSUPPORTED (docs/30, docs/50).
struct EnvOps {
  bool (*read)(float& celsius, float& humidity);
};

void set_env_ops(const EnvOps& ops);

// The inertial sensor, as the interpreter uses it. A board without one leaves the
// operation absent and imu.read() answers E_UNSUPPORTED (docs/30, docs/50).
struct ImuOps {
  bool (*read)(float& ax, float& ay, float& az, float& gx, float& gy, float& gz,
               float& celsius);
};

void set_imu_ops(const ImuOps& ops);

// **The LoRa radio, which only listens** (0.192.49). **Every one of the eleven doors is absent on a board without the
// chip**, and then `lora.*` is not a table and an app can ask before drawing a spectrum. **There is no door to transmit**,
// and there will not be: what this interface exposes is what the chip can do without speaking
// (docs/30, docs/50).
struct LoraOps {
  bool (*caps)(hal::LoraCaps& out);
  bool (*begin)();
  bool (*frequency_set)(uint32_t hz);
  uint32_t (*frequency_get)();
  bool (*reception_set)(const hal::LoraConfig& config);
  bool (*listen)(uint32_t timeout_ms);
  bool (*sniff)();
  int32_t (*rssi)();
  bool (*poll)(hal::LoraPacket& packet);
  bool (*idle)();
  bool (*sleep)();
  const char* (*last_error)();
};

void set_lora_ops(const LoraOps& ops);

// **The radio that sends sound, as an app asks for it** (0.200.75): the source of A2DP —find a speaker, link to it, and play a tone—.
// It is the only thing of this system that needs Bluedroid, and that is why the table `a2dp` is only there when the kernel has found a
// device that carries it: on the rest of the bands `a2dp` does not exist and an app can ask with `a2dp == nil` before anything
// (docs/30, docs/50, docs/80).
struct A2dpOps {
  bool (*available)();
  bool (*start)(const char* name);
  void (*stop)();
  bool (*is_on)();
  // **Search and list**: `discover` starts it and comes back at once (Classic takes seconds), and `peers` reads what is there.
  bool (*discover)(uint32_t ms);
  uint8_t (*peer_count)();
  bool (*peer)(uint8_t index, hal::A2dpPeer& out);
  bool (*connect)(uint8_t index);
  bool (*connect_to)(const char* name_or_address);
  void (*disconnect)();
  bool (*connected)();
  const char* (*peer_name)();
  const char* (*peer_address)();
  const char* (*state)();
  // **The tone**, which the stack composes and not the interpreter: `tone(hz, ms)` and `silence()`.
  bool (*tone)(uint32_t hz, uint32_t ms);
  void (*silence)();
  bool (*tone_playing)();
  // **The volume, in percent** (0.200.80): what the tone and the melody sound at, stored in the store of the system.
  uint8_t (*volume)();
  bool (*set_volume)(uint8_t percent);
  const char* (*last_error)();
};

void set_a2dp_ops(const A2dpOps& ops);

// **The receiver of the sky, as an app reads it** (0.192.63): the fix, the satellites of the sky and the two switches —power it,
// leave it dark—. The kernel fills this and the interpreter turns it into `gps.*`; a board without a receiver leaves the table
// absent and then `gps.on()` does not exist instead of answering a lie (docs/30, docs/50).
struct GpsOps {
  bool (*available)();
  bool (*on)();
  bool (*off)();
  bool (*powered)();
  bool (*fix)(hal::GpsFix& out);
  const hal::GpsSatellite* (*satellites)(uint8_t& count);
  bool (*caps)(hal::GpsCaps& out);
  int64_t (*last_sync)();
  int64_t (*last_shift)();
  const char* (*last_error)();
};

void set_gps_ops(const GpsOps& ops);

// **The notifications of the phone, as an app reads them** (26/12/2026): a stream of records that were posted and
// removed, in the order they came. The table `notif` exists only on a board that has them —the `android-device`
// model— and on the rest of the boards it is not there, which is what an app checks with `sys.caps().notifications`
// (docs/30, docs/50, docs/85).
struct NotificationsOps {
  bool (*available)();
  bool (*caps)(hal::NotificationCaps& out);
  bool (*next)(hal::Notification& out);
  int (*list)(hal::Notification* out, int cap);
  void (*forget)();
  bool (*ask)();
  const char* (*last_error)();
};

void set_notifications_ops(const NotificationsOps& ops);

// **The phone as a launcher, as an app reads it** (26/12/2026): the apps of the phone, the door to start one and its
// home screen. The table `launcher` exists only on the board that is a phone, which is what an app checks with
// `sys.caps().launcher` (docs/30, docs/50, docs/85).
struct LauncherOps {
  bool (*available)();
  bool (*caps)(hal::LauncherCaps& out);
  int (*list)(hal::LauncherApp* out, int cap);
  int (*icon)(const char* id, uint8_t* out, int cap);
  bool (*launch)(const char* id);
  bool (*home)();
  bool (*ask_home)();
  const char* (*last_error)();
};

void set_launcher_ops(const LauncherOps& ops);

// **The accessibility service of the phone, as an app reads it** (26/12/2026): the picture of the screen of the phone,
// taken with Android's `takeScreenshot`, which is the only door to the screen of the whole device. The table `access`
// exists only on a board that is a phone, which is what an app checks with `sys.caps().accessibility` (docs/30, docs/50,
// docs/85). **The picture goes into a file** and does not come back as a string: a screen of a phone is a megabyte or two
// and this board has a hundred and sixty kilobytes free.
struct AccessOps {
  bool (*available)();
  bool (*caps)(hal::AccessibilityCaps& out);
  bool (*screenshot)(const char* path, char* written, size_t cap, uint32_t& bytes, const char*& code,
                     const char*& reason);
  bool (*ask)();
  const char* (*last_error)();
  // **The tree of the window in front of the phone** (27/12/2026): the text of `hal/accessibility.h` and how many bytes,
  // which this file turns into a table of nodes (docs/30, docs/50).
  bool (*tree)(const char*& text, uint32_t& bytes, const char*& code, const char*& reason);
  // **An action on one of those nodes** —`click`, `long_click`, `set_text`, `scroll_forward`, `scroll_backward` and
  // `focus`— and one of the system: the name is the one Lua said (docs/30, docs/85).
  bool (*act)(uint32_t id, const char* what, const char* text, const char*& code, const char*& reason);
  bool (*global)(const char* what, const char*& code, const char*& reason);
};

void set_access_ops(const AccessOps& ops);

// **The clipboard of the phone** (26/12/2026, the owner: *«La placa android disposa del portapers d'android … Una
// polsació llarga a una caixa de text enganxa el portapers a la posició del cursor. Aixó només ha d'estar actiu a la
// compilació d'android»*). **There is no table in Lua for it**: the clipboard is the door of the UI —a long press on a
// box of text pastes it at the caret— and not something an app reads (docs/30, docs/90). A board with no clipboard
// leaves the pointer null and a long press stays the gesture it was (docs/50, docs/85).
struct ClipOps {
  // Writes the words of the clipboard into `out`, as a C string, and answers how many bytes; zero when it has nothing.
  uint32_t (*text)(char* out, uint32_t cap);
};

void set_clip_ops(const ClipOps& ops);

// **The microphone of the phone** (27/12/2026, the owner: *«Capturar audio amb el botó del micròfon. Un cop tinguis
// l'audio (mono) l'envíes a deepseek»*): the `mic` table of an app —`mic.caps()`, `mic.start([ms])`, `mic.pump()`,
// `mic.stop()` and `mic.sound()`—. The buffer and the WAV header —or the Ogg Opus file— are the kernel's; what the app gets is the file in one
// string, which is what it posts to the speech service. A board with no microphone leaves every pointer null and `mic`
// answers that it is not there (docs/30, docs/50, docs/86).
struct MicOps {
  // Whether this board records sound at all, and whether the platform lets this app do it (`RECORD_AUDIO`).
  bool (*present)();
  bool (*allowed)();
  // **Open the recorder for at most `max_ms` of sound**: false when the board cannot, with a reason in `why`.
  bool (*start)(uint32_t max_ms, const char*& why);
  // **What has been said since the last call**: the milliseconds recorded so far. It never waits.
  uint32_t (*pump)();
  // Stop and answer the milliseconds recorded.
  uint32_t (*stop)();
  // **The sound as it was recorded**: the samples —sixteen bits, one channel— or the whole file of Ogg Opus of the
  // platform, and how many bytes there are. The table keeps them until the next `start`.
  const void* (*samples)(uint32_t& bytes);
  // The rate the recorder was opened at.
  uint32_t (*hz)();
  // **Whether what `samples` gives is a file of Ogg Opus** and not samples (`"ogg"` against `"wav"`).
  const char* (*format)();
};

void set_mic_ops(const MicOps& ops);

// **The system log, as an app reads it** (26/12/2026): the ring the kernel keeps in RAM —the same the `log` command
// prints— walked line by line. It is the contract of docs/30 that was a promise until now: `log.lines([n])`,
// `log.dump([n])`, `log.bytes()` and the word of the level that rules.
struct LogOps {
  void (*rewind)();
  bool (*next)(char* out, size_t cap);
  size_t (*bytes)();
  const char* (*level)();
};

void set_log_ops(const LogOps& ops);

// **The camera, the web service and mDNS** (1.1.0): three tables that only the boards that have the pieces carry —a camera, a
// server stack, an announcement on the network— and that the kernel fills with what it knows how to do. Like the rest, what is not there is not an
// empty table but a table that does not exist: an app asks with `sys.caps()` and with `net.caps()` before mounting anything
// (docs/30, docs/47).
struct CameraOps {
  bool (*available)();
  const char* (*sensor)();
  // Open the sensor with a size and a quality: nullptr means «the one it already has» (docs/47).
  bool (*begin)(const char* size, int32_t quality);
  bool (*ready)();
  bool (*is_open)();
  bool (*set)(const char* knob, int32_t value);
  bool (*get)(const char* knob, int32_t& value);
  bool (*flash)(bool on);
  void (*sleep)();
  struct Status {
    bool camera = false;
    bool ready = false;
    bool open = false;
    bool asleep = false;
    const char* size = "";
    int32_t quality = 0;
    uint32_t pictures = 0;
    uint32_t idle_ms = 0;
  };
  bool (*status)(Status& out);
  uint32_t (*pictures)();
};

void set_camera_ops(const CameraOps& ops);

// **The web service**: what the board listens on and what it answers. `take`/`answer` are the pump: the request the server has
// left parked waiting for the app's turn, and what the app answers. The inner routes (the picture, the state, the commands)
// **do not go through here**: the kernel serves them inside the server task, and that is why a hundred-kilobyte JPEG is not a
// Lua string (docs/30, docs/47, docs/75).
struct WebAsk {
  char method[8] = {0};
  char path[96] = {0};
  char query[320] = {0};
  char client[16] = {0};
};

struct WebSay {
  int32_t status = 200;
  const char* type = "text/plain";
  const char* body = "";
  size_t len = 0;
};

struct WebStatus {
  bool on = false;
  bool secure = false;
  uint16_t port = 0;
  char fingerprint[96] = {0};
  uint32_t requests = 0;
  uint32_t pictures = 0;
  uint32_t refused = 0;
  uint32_t timeouts = 0;
  uint32_t bytes_out = 0;
};

struct WebOps {
  bool (*available)();
  bool (*secure)();
  // **`path` is where the key will be stored the day it is rotated** (`/rotate_key/`), or nullptr to store it nowhere (docs/47).
  bool (*start)(uint16_t port, const char* key, const char* path);
  bool (*stop)();
  bool (*status)(WebStatus& out);
  bool (*key)(char* out, size_t cap);
  bool (*rotate_key)(char* out, size_t cap);
  // Tell the kernel that this path belongs to the app, so when it arrives it is parked instead of answered (docs/47).
  bool (*route)(const char* method, const char* path);
  bool (*take)(WebAsk& ask);
  bool (*answer)(const WebSay& say);
};

void set_web_ops(const WebOps& ops);

// **mDNS**: the name of this board on the local network and the services it announces. The name is not invented: it is `sys.name()`, the
// same one the Bluetooth keyboard uses (docs/30, docs/47).
struct MdnsFound {
  char name[48] = {0};
  char host[64] = {0};
  char address[16] = {0};
  uint16_t port = 0;
  char txt[320] = {0};
};

struct MdnsOps {
  bool (*available)();
  bool (*start)(const char* host);
  bool (*stop)();
  bool (*is_on)();
  const char* (*host)();
  // A service with up to four TXT pairs, which is what fits in one house's announcement (docs/47).
  bool (*service)(const char* type, const char* proto, uint16_t port, const char* const* keys,
                  const char* const* values, uint32_t count);
  bool (*find)(const char* type, const char* proto, uint32_t timeout_ms, int32_t& count);
  bool (*found)(uint32_t index, MdnsFound& out);
};

void set_mdns_ops(const MdnsOps& ops);

// **The letter written by hand** (0.192.71, the owner: *«A keyboard... the user draws a letter... and we use perceptrons to identify the
// pattern»*). The two models live in the kernel —the band writes over the page and is the kernel's, and a training app has to be
// able to fill them with the same code—, and the interpreter sees them through these doors (docs/30, docs/90).
//
// **`glyph`** is the one glyph in the system: the app fills it with the points it has drawn (or the band, which draws them itself)
// and the rest of the doors read it. It is the system's and not the interpreter's because the block is three kilobytes and the
// turn's stack has eight (docs/75).
struct HandOps {
  bool (*available)();
  ink::Glyph* (*glyph)();
  // The names of the zones are one list and not two: `letters` and `symbols` cross the door, the band and the file with the same
  // words, and what translates them is the service (docs/30).
  bool (*zone)(const char* name, uint8_t& out);
  const char* (*zone_name)(uint8_t zone);
  uint8_t (*zones)();
  // **The field it was drawn in** (0.195.0): where the ink fell in the paper and how much of it it takes, that is what makes a `-`
  // and a `_` stop being the same drawing. An unknown field (zero width or height) is the behaviour of always (docs/30, docs/90).
  bool (*add)(uint8_t zone, char text, const ink::Field& where);
  ink::Answer (*guess)(uint8_t zone, const ink::Field& where);
  bool (*save)(uint8_t zone);
  bool (*load)(uint8_t zone);
  uint16_t (*examples)(uint8_t zone);
  uint16_t (*examples_of)(uint8_t zone, char text);
  void (*forget)(uint8_t zone);
  // **The samples of a character and how many fit** (0.192.86): the page that trains a hand takes a wrong sample back with the
  // first, and the second is what lets it say the model is full (docs/30).
  uint16_t (*forget_of)(uint8_t zone, char text);
  uint16_t (*capacity)();
  // **The height of the zone where the band is drawn** (12/12): the model counts the place and the size of a drawing in eighths of the
  // field's height, which means the trainer's paper has to do the same or the fractions of two pages cannot be compared —and the
  // letter that has been taught to it is never recognised on the band— (docs/30, docs/90).
  uint16_t (*zone_height)();
};

void set_hand_ops(const HandOps& ops);

// The button, as the interpreter uses it: an app asks for the next press as a
// promise (docs/30).
// What a key is and where it is, said in words: the interpreter does not need the
// enumerations of the HAL, and an app is not going to compare numbers (docs/30).
struct KeyInfo {
  uint32_t key;
  const char* face;    // "front", "back", "left", "right", "top", "bottom"
  const char* spot;    // "centre", "up", "down", "left", "right"
  const char* kind;    // "simple" or "compound"
  uint32_t group;      // keys of the same physical component share it
};

struct ButtonOps {
  bool (*wait)(uint32_t timeout_ms);
  void (*cancel)();
  bool (*available)();
  // Several keys: the board says how many, where each one is and what it is doing
  // now, so a person can see the key before blaming the app and an app can give a
  // function to a position (docs/30, docs/50).
  uint32_t (*count)();
  bool (*down)(uint32_t key);
  int64_t (*held)(uint32_t key);
  bool (*info)(uint32_t key, KeyInfo& out);
  // **Whether the box has a button under the glass** (0.190.110): true means the system makes a key of it when the *Use software
  // button* is on, and it is what a page asks before showing its row (docs/30, docs/50).
  bool (*software_button)();
  // **The queue of subscribers** (0.180.0): a listener, the owner it gets back and the mode —0 cascade, 1 exclusive—.
  // Answers a handle above zero, or zero when the queue is full. The same two calls serve an app and a control of the
  // page, and the owner is what tells them apart when one of them goes (docs/30, docs/90).
  uint16_t (*subscribe)(void (*listener)(const char* kind, uint32_t key, int64_t held_ms, void* owner), void* owner,
                        uint8_t mode);
  void (*unsubscribe)(uint16_t handle);
  // **A key nobody has pressed** (0.200.5): `button.press(key)` puts a press through the same road the board's edge
  // takes —the dial, the promise and `on_button`—, which means a page that only listens to keys can be moved off the cable
  // (docs/30, docs/50).
  void (*emit)(const char* kind, uint32_t key, int64_t held_ms);
};

void set_button_ops(const ButtonOps& ops);

// The glass, as the interpreter uses it: how big it is, the fingers that are down and the last
// gesture (docs/30, docs/50). Plain numbers: the interpreter does not need the HAL and an app is not
// going to compare enumerations. **There is no promise**, and it is on purpose: a finger is a state
// read in a loop, not a thing an app waits for, and an app that waits for a touch is an app that does
// nothing else.
struct TouchPointInfo {
  uint8_t id;
  uint16_t x;
  uint16_t y;
  uint16_t size;
};

struct TouchInfo {
  uint8_t max_points;
  uint16_t width;
  uint16_t height;
};

// **A point of a captured line** (0.192.88): where the finger was and which line of the drawing it belongs to. `line` rises
// from one within one arming, which means two contacts are two lines and not one stroke with a jump (docs/30, docs/50).
struct CapturedPointInfo {
  uint16_t x;
  uint16_t y;
  uint16_t line;
};

struct TouchOps {
  bool (*caps)(TouchInfo& out);
  // The frame of the last turn of the kernel: the chip gives a frame once and it has already been
  // taken, so this is not a second read of the glass (docs/30).
  uint8_t (*points)(TouchPointInfo* out, uint8_t capacity);
  // The last gesture, taken once. False when there is none.
  bool (*gesture)(const char** kind, uint16_t& x, uint16_t& y, int16_t& dx, int16_t& dy,
                  int16_t& spread, int32_t& held_ms, uint8_t& fingers);
  // **The capture of a frame, turned into lines of fingers** (0.192.88, the owner: *«Capture all the gestures on the training panel
  // and turn it into a line»*): a page that draws a letter is given the path of the finger frame by frame and
  // not a photograph of it read once per turn, because a frame the kernel has seen and nobody has taken is a piece of line that
  // does not come back, and an accent is two or three frames. The four calls are the four of `kernel::touch` (docs/30, docs/50).
  bool (*capture)(uint16_t x, uint16_t y, uint16_t w, uint16_t h);
  void (*uncapture)();
  bool (*capturing)();
  uint16_t (*take_captured)(CapturedPointInfo* out, uint16_t capacity, uint16_t& lines_ended, bool& finger,
                            uint32_t& lost);
  // **A gesture that enters the glass's queue** (0.200.5): `touch.feed(kind, x, y, dx, dy)` —the same queue the chip's fingers
  // end in— so a page that only reads `touch.gesture()` can be moved from a wire (docs/30, docs/50).
  void (*inject)(const char* kind, uint16_t x, uint16_t y, int16_t dx, int16_t dy, int32_t held_ms);
};

void set_touch_ops(const TouchOps& ops);

// **The pictures of the moments of the system from Lua** (0.183.0): the pictures this system paints outside a page —the boot,
// the way down, the battery that is over, the error— are the system's and not the page's, and a page that offers them
// asks here instead of copying them. It is the same list the prompt's `splash` reads, so an app and the console cannot
// disagree about which moments exist (docs/30, docs/50).
struct SplashOps {
  // The moments of this build, in the order of the system: how many and the i-th word.
  uint8_t (*count)();
  const char* (*word)(uint8_t index);
  // A moment by its word, or any picture by its path. False when the moment has no picture or the file is not one, and
  // then `last_error` says why.
  bool (*show)(const char* moment_or_path);
  // Paper, washed whole, and no picture of any moment.
  bool (*hide)();
  const char* (*last_error)();
};

void set_splash_ops(const SplashOps& ops);

// **The bundle of an administrator** (0.189.99): the calls that change the system and not the page, and the only ones this
// library keeps in a table of their own. They are not in `ui` on purpose —a table that is there for everybody and refuses
// half of its calls is a promise the board does not keep— and the table `admin` exists only in the machine of an app whose
// manifest lists `admin` in its `permissions` (docs/30, docs/40).
// **What a deletion has let go**, for the page that asked for it: the files and the bytes of the app, the alarms it
// had armed and the session blocks that have gone with it (0.189.157, docs/30).
struct AdminGone {
  uint32_t files = 0;
  uint32_t bytes = 0;
  uint32_t alarms = 0;
  // **The cache in its two halves** (0.189.164): a session that is in the memory and on the disk is one session in two
  // places, which means a single number said «6» when there were three. They are the same accounts that `forget_cache` returns with
  // the names `blocks` and `files`, and what the page shows stops contradicting the button that erases it (docs/30, docs/75).
  uint32_t cache_blocks = 0;
  uint32_t cache_files = 0;
};

// **What an app occupies, outside its folder** (0.189.160): the grounds of an app that a page cannot walk for itself —its data
// in `/data/<id>`, its settings in `/cfg/<id>` and its cache in `/session/<id>`, which are the three things the ground of
// files lets nobody else read (docs/70)—. `blocks` is the memory part of a cache and is zero for the other two.
struct AdminSpace {
  uint32_t files = 0;
  uint32_t folders = 0;
  uint32_t bytes = 0;
  uint32_t blocks = 0;
};

struct AdminOps {
  // **The bar of the system and the card that hangs from it, outside** (0.189.99): with the screen locked the strip of the system is
  // not on the glass and the view of the app is the whole panel, which is what makes the card of the system —the one with
  // the cross that closes the app— unreachable: it opens with a drag down **from the bar**, and there is no bar. **And it is
  // a lock and not a wish**: the three taps that give the whole glass back to any other app do nothing while it is on, and
  // `ui.full_screen(false)` is refused, so the only way back to the bar is this call with `false` —or the app ending, which
  // is the kernel's own hand and not a page's—. False when the glass cannot be made the size of the panel, and then nothing
  // changed (docs/30, docs/46 D1, docs/50).
  bool (*lock_screen)(bool on);
  bool (*is_locked)();
  // **The three taps of the glass, which may belong to the page** (0.189.101): three taps close the app in front and the system takes
  // the gesture out of the queue before the page reads it, so a page that counts taps —a lock screen— never sees one. With
  // `set_three_taps_close(false)` the gesture stays in the queue and the page's `touch.gesture()` gives it a `triple`; the
  // three presses of the key are another road and are not touched by this one. `is` says whether the system still closes
  // with them, so a page can ask without changing anything (docs/30, docs/46 D1).
  bool (*three_taps_close)();
  bool (*set_three_taps_close)(bool on);
  // **And the pinch that closes, which may also belong to the page** (1.1.28): the same deal as the three taps, and the map is who
  // asks for it: a pinch from big to small was «close the app» and the page that zooms never saw it (the owner: *«you can add two
  // gestures to the map? pinch in and out»*). `touch.pinch_close(false)` leaves it in the queue (docs/30, docs/50).
  bool (*pinch_closes)();
  bool (*set_pinch_close)(bool on);
  // **An app that leaves, and what it had left in the system** (0.189.157, the owner: *«Allow uninstalling it (erasing it)»* and *«and what
  // happens with the alarms the app has left in the system if it is uninstalled?»*): the folder of the app on its disk goes, and so do
  // **the alarms it had armed** —an alarm of an app that is no longer there would wake the board for nothing— and its session blocks.
  // The settings and the data of the person stay. False is "there is no such app", which is the one thing the caller needs to
  // tell apart (docs/30, docs/40).
  bool (*uninstall)(const char* id, AdminGone& out);
  // **The cache of an app, erased** (0.189.157): the session blocks of that app, **in the memory and on the disk** —a file
  // that stays is the very cache a person asked to forget— and nothing else of it. A block of zero and no file is not an
  // error: there was nothing to forget (docs/30, docs/75).
  bool (*forget_cache)(const char* id, AdminGone& out);
  // **And what an app occupies in its three grounds** (0.189.160, the owner: *«In the Aplication Info app the size of the
  // cache never shows, it always says 0B 0 files»*): `ground` is `"data"`, `"cfg"` or `"cache"` —the folder of the app itself is `/apps/<id>`,
  // which every app can read— and the answer is the files, the folders, the bytes and the blocks of the memory that a cache
  // holds. False is a ground this system does not have, which is the caller's mistake and not an empty disk (docs/30, docs/70).
  bool (*space_of)(const char* id, const char* ground, AdminSpace& out);
  // **Installing from the repository, with the code of the system** (0.200.9, the owner: *«are the download and install steps common?»*):
  // the chain is the kernel's —the listing of the API, the folders, the shot that is not a part of an app, the folder of work, the
  // name taken in one step and the manifest that says it is an app— and the page only waits for it, exactly as a page waits for a
  // download. **There is no second chain in the shop**: two chains are two rules that can contradict each other (docs/30, docs/41).
  // False is "it did not start", and `why` is the sentence the page shows (docs/30).
  bool (*install)(const char* id, char* why, size_t cap);
};



void set_admin_ops(const AdminOps& ops);

// **The last error the interpreter has said, with its trace** (0.189.162): the message of a hook or of a task that died, in the
// words the console got, plus the traceback of where —which is what a page of the system puts on the glass when an app stops—.
// It is a copy: the machine that said it is gone by the time the kernel asks (docs/30, docs/50).
const char* last_error_text();

// **What a call into the system costs.** Every call the app makes to the API —`fs.read`, `ui.rect`,
// `sys.delay`, all of them— is counted and timed by the interpreter's own hook, and the total is handed
// here so the kernel can keep it in its meters: this library does not know the kernel and must not
// (docs/30, docs/75).
struct MeterOps {
  uint32_t (*now_us)();
  // The time one call into the system took, added to the app's total.
  void (*add_call)(uint32_t us);
  // **The time the interpreter spent running** —the app's own code and the calls into the system
  // together— so `stats` can say which of the two the app is paying (docs/30).
  void (*add_run)(uint32_t us);
  // **A block of the extra memory**, taken or given back: the PSRAM of this board is a device like any
  // other (docs/75).
  void (*add_extra)(uint32_t us, bool allocated);
  // **The part of a turn that was the app's own code**: what is left of the turn when the calls into the
  // system are taken away. It needs the running total of those calls, which is why it is asked for.
  uint64_t (*call_us)();
  void (*add_own)(uint32_t us);
  // **What one instruction of this interpreter costs on the board being imitated**, in nanoseconds: zero
  // on a board, where the time of an instruction is the time it takes, and a number on an emulator that is
  // paying for it (docs/85).
  uint32_t (*instruction_ns)();
  // **Where the time of those instructions is spent**: the band's own wait, which on the PC is a sleep
  // and on the board is never asked for (docs/85).
  void (*spend_us)(uint32_t us);
};

void set_meter_ops(const MeterOps& ops);

// The view of the app, as the interpreter uses it: the canvas it draws on and the moment it asks the
// system to put it on the glass. **The system never draws**: every call here comes from an app, and
// the panel's own buffer is not reachable from Lua (docs/30, docs/50).
struct UIInfo {
  uint16_t width;
  uint16_t height;
  uint8_t levels;
  // Where the view sits on the glass. A canvas is not the panel: it can be smaller and somewhere else,
  // and an app that wants to place something relative to the glass needs to know (docs/30).
  uint16_t x;
  uint16_t y;
};

// **A point of the world** (1.1.30), in degrees: it is what a page says of a destination, of a place the search has found or of where
// the person is, and what the map returns when a finger falls on it (docs/30, docs/40).
struct UIMapPoint {
  double lat = 0;
  double lon = 0;
};

// What the finger has found in a map: the three squares of the corner, the lens, the capsule of the search, the paper of the list, the
// square of the gear of the cache, the one of the layers, or the map itself —which is the only answer that carries coordinates—
// (docs/30, docs/90).
enum UIMapTap : uint8_t {
  kMapTapNone = 0,
  kMapTapMap,
  kMapTapPlus,
  kMapTapMinus,
  kMapTapFollow,
  kMapTapLens,
  kMapTapSearch,
  kMapTapResults,
  kMapTapGear,
  kMapTapLayers,
};

// **What a page says of its map to paint it** (1.1.30): everything the drawing needs and nothing the drawing has to
// remember, which means the control has no state of its own and the map on the glass is always what the fields of the app say
// (docs/30, docs/90).
struct UIMapView {
  double lat = 0;
  double lon = 0;
  uint8_t zoom = 15;
  // The folder of the tiles and the layer; a `nullptr` is the ground of the app that runs and the look `ink` (docs/70).
  const char* tiles = nullptr;
  const char* look = "ink";
  bool buttons = true;    // the three squares of the corner: the zoom and the follow one
  bool scale = true;      // the bar of the metres
  bool credit = true;     // the credit of the licence, which belongs to the drawing
  // **The name of who has made the drawing** (11/12): every style of tiles has its licence and its author —OpenStreetMap is
  // ODbL and the topographic one is CC-BY-SA—, which means the text is said by the app and the control only paints it (docs/30, docs/40).
  const char* credit_text = nullptr;
  bool search = true;     // the capsule and the lens
  bool follow = false;    // the full or empty target
  uint16_t results_h = 0; // the paper of the list of answers, when there is one
  bool has_pin = false;   // the drop of the place the search has found
  double pin_lat = 0;
  double pin_lon = 0;
  bool has_goal = false;  // the destination, with its line of dots
  double goal_lat = 0;
  double goal_lon = 0;
  bool has_mark = false;  // the person
  double mark_lat = 0;
  double mark_lon = 0;
  double mark_course = 0;   // cap a on camina, en graus des del nord
  bool mark_moves = false;  // whether it walks, which is when the line says the heading and not the way
  const UIMapPoint* way = nullptr;  // the street the search has found, if there is one
  uint16_t way_count = 0;
};

// **What a page says of its 3D view** (1.1.84, the owner: *«make the 3D control a UI control and the die a model loaded with its
// textures … this control has to serve every kind of 3D view»*): the model, where the camera is, how the model is turned and the two
// inks. It is all the drawing needs and nothing the drawing has to remember, so the control keeps no pose of its own — what
// happens in the view is the page's business, which is what lets a game roll a die and a viewer stand still (docs/30, docs/90).
struct UIView3D {
  // The model: a `V3D1` file of the disk, or `nullptr` for a view that paints nothing (docs/30).
  const char* model = nullptr;
  // **The turn**, row by row: the three rows are where the model's own axes point in the view's frame, which is the same matrix a
  // page multiplies its normals by —and the one that decides which face is in front— (docs/30).
  double rotation[9] = {1, 0, 0, 0, 1, 0, 0, 0, 1};
  // **The fit**: 1 fills the canvas, 0.72 is a die that has fallen to the floor and 1.4 a detail (docs/30).
  double zoom = 1.0;
  // The camera's distance in radii of the model; 0 is no perspective at all (docs/30).
  double camera = 3.5;
  // Where the middle of the model sits in the canvas, in pixels: the floor a die falls to and the lift it comes back with (docs/30).
  int16_t shift_x = 0;
  int16_t shift_y = 0;
  // The paper and the ink of the view: a two-ink texture is drawn as the ink of the face over its paper (docs/30, docs/93).
  uint8_t paper = 15;
  uint8_t ink = 0;
  // The size of a sample of a texture, in pixels: the pose that stays is worth a finer one than the frames of a roll (docs/30).
  uint16_t block = 3;
  bool edges = true;  // the line of every face
};

// What a model is, once loaded: the counts a page may want to print and, when it did not load, the reason (docs/30).
struct UIView3DInfo {
  uint16_t vertices = 0;
  uint16_t faces = 0;
  uint16_t textures = 0;
  const char* error = nullptr;
};

// **The tiles a view is missing** (1.1.30): twelve and the edge, and the number is the ceiling of the list the bridge returns.
const uint8_t kMapMostMissing = 48;

// A tile the drawing asked for and was not there (1.1.30), with what it holds of the view in the middle: it is the order in which they have to be downloaded.
struct UIMapMiss {
  uint8_t z = 0;
  uint32_t x = 0;
  uint32_t y = 0;
  int32_t d = 0;
};

// **What the queue of the map has done in a turn** (12/12, the owner: *«this has to be done by the control, not lua, lua only shows a map and
// the bar below. The rest is all the controlUI map (the data of the bar below is obtained from the control)»*): the page asks once
// per turn and the control answers how many tiles are left waiting, whether one has arrived and what has happened —with the words, which
// are of the policy and not of the page— (docs/30, docs/40, docs/70).
struct UIMapProgress {
  uint16_t pending = 0;        // the tiles the view asks for and the queue still has
  // **The tiles the view was asking for, and only those** (12/12, the owner: *«it refreshes too much, especially when it downloads tiles outside the
  // view»*): the ring of look-ahead and the tiles of a view that has gone are fetched like any other, and the page must not
  // be repainted for them because nothing changes on the glass (docs/30, docs/85).
  bool arrived = false;
  bool warmed = false;         // one has gone up to the cache of the memory (what the turn does when there is nothing to download)
  uint32_t x = 0;              // the tile `said` speaks about
  uint32_t y = 0;
  uint8_t z = 0;
  const char* said = nullptr;  // what the band has to say, or `nullptr` when there is nothing to say
};

// **A layer of tiles, which belongs to the control** (12/12): the name, the address (with three `%d`: z, x and y), the tone and the credit that the
// licence forces to show. The page does not have to know where the tiles are asked for nor with which tone they are stored (docs/30, docs/40).
// **No default values**: this build is `gnu++11` and a struct with member initializers is not an aggregate, which means a table
// of layers written with braces would not compile (measured on the emulator build).
struct UIMapLayer {
  const char* name;
  const char* url;
  float gamma;
  const char* credit;
};

struct UIOps {
  bool (*caps)(UIInfo& out);
  // **How many controls the table of this board holds** (0.102.0): the list of stops the walk builds for a key press
  // is that long and not a number in this library, because the memory is the only ceiling there is (docs/75).
  uint16_t (*slots)();
  // The last argument is the quality the app asked for, or nullptr for the default. False when the name
  // is not one of this glass, which is reported and not rounded to another one (docs/30).
  bool (*clear)(uint8_t level, const char* mode);
  bool (*rect)(uint16_t x, uint16_t y, uint16_t w, uint16_t h, uint8_t level, const char* mode);
  bool (*pixel)(uint16_t x, uint16_t y, uint8_t level, const char* mode);
  // nullptr is "each region with the quality it was drawn with" (docs/30).
  bool (*present)(const char* mode);
  // **The pending regions with one quality and each in its own box** (0.168.1): what the system asks for when it has
  // changed two controls of the page —a ring that comes and a ring that goes— because merging them would also paint the
  // air between them (docs/30, docs/50). The quality is the byte of `hal::UpdateMode`, which this library does not name
  // (it includes no HAL) and the kernel turns back into its own.
  bool (*present_each)(uint8_t mode);
  // **What the app has drawn owes the glass nothing** (0.200.54): a page that comes back to a glass which still has its drawing
  // says this after composing it, so the `present` of its loop pays no pass for a page that is already there. It is what makes
  // the window of an alarm invisible (docs/30, docs/60).
  void (*forget_the_damage)();
  // **The boxes of the page and the debt of the page still to be paid** (0.189.38): the present of an app that is starting
  // over the picture its manifest names —the bar of a progress grows on the splash and the page arrives whole when the app
  // is ready—. False when there is no page behind it, the same answer `present` gives (docs/30, docs/50).
  bool (*present_over)();
  // **The glass keeps what it has while the app finishes a page** (0.189.42): while it is held a present composes the page
  // and does not reach the glass, and the release paints the page **whole and clean** in one pass. It is the door of a card of
  // the system over the page —and of the picture of a start, which is the same thing: something of the system is on the glass
  // and the app is finishing what comes after it— (docs/30, docs/50).
  bool (*hold_page)(bool on);
  bool (*idle)();
  // Another size for the view. The system answers by making a new canvas and calling `on_resize`, and
  // an app that asks for one it cannot have is told no (docs/30).
  bool (*resize)(uint16_t width, uint16_t height);
  // How many regions are waiting for a present (docs/30).
  uint8_t (*damage)();
  // Why the last paint was refused, for the message an app reads (docs/50).
  const char* (*last_error)();
  // The title this app shows in the bar of the system, which is not the app's (docs/30).
  bool (*title)(const char* text);
  // The turn of the page: 0, 90, 180 or 270. Reading it and setting it are the same value (docs/50).
  uint16_t (*rotation)();
  bool (*set_rotation)(uint16_t degrees);
  // **The whole glass for an app that asks for it** (0.136.0, docs/46 D1): the bar of the system goes away and the view
  // is the panel; false when there is no memory for it, and then nothing changed. The second one answers whether the app
  // has the whole glass, which is what `ui.full_screen()` with no argument says (docs/30).
  bool (*full_screen)(bool on);
  bool (*is_full_screen)();
  // **A canvas of the app's own**, the control layer's basic thing (docs/90): a buffer, its place
  // inside the parent, and a number that says whether the object an app is holding still means the
  // canvas that is there —a view made again hands the slot to somebody else, and a stale object has to
  // be refused instead of drawing into it—.
  bool (*canvas_create)(uint16_t width, uint16_t height, bool with_view, int16_t& slot,
                        uint16_t& generation);
  bool (*canvas_alive)(int16_t slot, uint16_t generation);
  // **Whether a control is on its way out** (0.172.1): it was given back and its pixels are still on the glass until the paint
  // that covers them. A card that is closing is a card that is not a card any more for the focus (docs/30).
  bool (*canvas_pending)(int16_t slot);
  // **This control is a card** (0.173.2): it paints a rounded box over the page, so the hole it leaves when it goes is filled
  // with the same shape instead of a rectangle that would erase the four corners of the page the card never touched. Said by
  // `ui.dialog` and by nobody else (docs/30, docs/90).
  bool (*canvas_card)(int16_t slot);
  // **This canvas paints itself** (0.173.3): the app gave it an `on_draw`. A card released over a page that paints itself is
  // left to the app —the draw is called cut at the hole— and one over a page that does not is filled with paper by the system
  // (docs/30, docs/90).
  bool (*canvas_paints_itself)(int16_t slot, bool on);
  bool (*canvas_release)(int16_t slot);
  bool (*canvas_place)(int16_t slot, uint16_t x, uint16_t y);
  bool (*canvas_clear)(int16_t slot, uint8_t level, const char* mode);
  bool (*canvas_rect)(int16_t slot, uint16_t x, uint16_t y, uint16_t w, uint16_t h, uint8_t level,
                      const char* mode);
  bool (*canvas_pixel)(int16_t slot, uint16_t x, uint16_t y, uint8_t level, const char* mode);
  // **The pixels of a canvas out, and a block of pixels in** (0.179.0): the pair an app needs to keep a picture it has
  // already decoded and paint it again without the file and without the decoder, which is what a launcher does with the
  // icons of its cells. Four bits a pixel with the left one in the high nibble and the stride of the canvas; the capture
  // says how many bytes it wrote and refuses a block that is too small (docs/30, docs/75).
  bool (*canvas_capture)(int16_t slot, uint8_t* out, size_t capacity, size_t& wrote);
  bool (*canvas_bitmap)(int16_t slot, int16_t x, int16_t y, uint16_t w, uint16_t h, const uint8_t* bits,
                        uint16_t stride, const char* mode, bool dark);
  bool (*canvas_bitmap_1bit)(int16_t slot, int16_t x, int16_t y, uint16_t w, uint16_t h, const uint8_t* bits,
                             uint16_t stride, const char* mode, bool dark);
  // **The pixels of a canvas without copying them** (1.1.93): the four bits a pixel it holds now.
  const uint8_t* (*canvas_pixels)(int16_t slot, uint16_t& width, uint16_t& height, uint32_t& stride);
  uint8_t (*canvas_damage)(int16_t slot);
  bool (*canvas_caps)(int16_t slot, uint16_t& width, uint16_t& height, uint16_t& x, uint16_t& y);
  // **The primitives of a canvas**, and the text with the font of the system. `slot` 0 is the view of the
  // app, so `ui.line` and `cv:line` are the same call with a different canvas. `level` is the colour —0
  // black, 15 white— and `mode` the quality, or nullptr for `du` (docs/30, docs/90).
  bool (*canvas_frame)(int16_t slot, uint16_t x, uint16_t y, uint16_t w, uint16_t h, uint8_t level,
                       const char* mode);
  bool (*canvas_line)(int16_t slot, int16_t x0, int16_t y0, int16_t x1, int16_t y1, uint8_t level,
                      const char* mode);
  bool (*canvas_circle)(int16_t slot, int16_t center_x, int16_t center_y, int16_t radius,
                        uint8_t level, const char* mode);
  bool (*canvas_disc)(int16_t slot, int16_t center_x, int16_t center_y, int16_t radius,
                      uint8_t level, const char* mode);
  bool (*canvas_text)(int16_t slot, int16_t x, int16_t y, const char* text, uint8_t scale,
                      uint8_t level, const char* mode);
  // **A canvas inside another one** (docs/90): one father, and the children in the order they were added,
  // which is the order of the layers.
  bool (*canvas_reparent)(int16_t slot, int16_t parent);
  // The canvas that holds this one, or -1 for the view of the app (docs/90).
  int16_t (*canvas_parent)(int16_t slot);
  // **Redrawing, only when it is needed** (docs/90): whether a control has anything to redraw, that it has
  // been drawn, that something changed and it and its fathers must draw again, and the number of the
  // canvas a slot holds —so the object of an app can tell whether it is still the one it made—.
  bool (*canvas_needs_draw)(int16_t slot);
  bool (*canvas_drawn)(int16_t slot);
  bool (*canvas_invalidate)(int16_t slot);
  uint16_t (*canvas_generation)(int16_t slot);
  // The box a control owes, and the window in which its drawing is cut at it: a control that redraws itself
  // paints the smallest part of the glass, not the page (docs/30, docs/90).
  bool (*canvas_invalidate_rect)(int16_t slot, uint16_t x, uint16_t y, uint16_t w, uint16_t h);
  bool (*canvas_begin_draw)(int16_t slot);
  bool (*canvas_end_draw)(int16_t slot);
  // **And what it has painted, to its parent, at this very moment** (0.189.9): a control with a buffer of its own is composed
  // into the canvas that holds it **right after its `on_draw`**, and not at the end of the turn, because the layers are the
  // order of the children and a control without a buffer —the bar of a menu— paints straight into the page: composed at the
  // end, the page of the box arrived after the card of the menu and covered it (the `File` of the editor and of the shell,
  // both of them dead on the emulator; docs/30, docs/90).
  bool (*canvas_compose)(int16_t slot);
  // **The faces of a text** (docs/30): one loaded from a portable font file, the one a canvas draws with,
  // and the one the app's own view uses. `handle` -1 is the font of the system, and a handle that was given
  // back is refused instead of read.
  int8_t (*font_load)(const char* path, const char*& reason);
  // **A face from bytes** (0.150.0, docs/46 D6): the same table of faces filled from a block the caller has, which is
  // what a face a book carries inside itself is. The block is copied, so the caller may give it back at once.
  int8_t (*font_load_bytes)(const uint8_t* data, uint32_t length, const char*& reason);
  bool (*font_release)(int8_t handle);
  bool (*font_info)(int8_t handle, uint8_t& width, uint8_t& height, uint8_t& gap, uint16_t& glyphs);
  bool (*canvas_set_font)(int16_t slot, int8_t handle);
  bool (*app_set_font)(int8_t handle);
  // How wide a text is with that face and that scale, in pixels (docs/30).
  uint16_t (*font_text_width)(int8_t handle, const char* text, uint8_t scale);
  // **How tall a text is when it breaks at the spaces that fit a box** (0.200.67): what an app asks before it makes a
  // control as tall as its own words, and the same break the label draws with. `max_lines` is the ceiling, zero for the
  // whole text (docs/30).
  uint16_t (*font_wrapped_height)(int8_t handle, const char* text, uint16_t width, uint8_t scale, uint8_t max_lines);
  // **How tall a line is with that face and that scale** (0.121.0): `ui.line_height` and the vertical
  // centre of a text an app paints itself. A line is one height whatever it says, so no text is asked
  // for (docs/30).
  uint16_t (*font_line_height)(int8_t handle, uint8_t scale);
  // **The text of a label** (docs/30, docs/90): the background of its frame and the line, aligned and
  // shortened with "..." when it does not fit. The face is the one the control was given, so the app only
  // says the words, the colour, the alignment and the size.
  bool (*label_draw)(int16_t slot, const char* text, uint8_t color, uint8_t background, uint8_t align,
                     uint8_t valign, uint8_t scale, uint8_t lines);
  // **The frame of a button** (docs/30, docs/90): background, border, a second inner border while it is
  // pressed and another one two pixels in while it has the focus. The child of the button is drawn by the
  // tree after this control, not here. **`framed` false is a key with no frame and no shadow** —the mark or the word is all
  // of it and it sinks by turning over— and **`icon` is a mark of the system** drawn instead of the word (0.185.0, docs/30).
  // **`mark_side` is where the mark goes when the button also carries a word** (0.185.3): on top of it, at its left or at its
  // right, and 0 —the top— is what a button with no word wants because then the mark is centred and the value is not read.
  // **`ring` is the circle around the mark** (0.192.46): empty or full according to the state of the thing the key lights, which is
  // what the panel of the system does with the three radios; the `ui.button` of Lua leaves it flat and does not see it (docs/30, docs/92).
  bool (*button_draw)(int16_t slot, uint8_t background, uint8_t border, bool pressed, bool focused,
                      bool primary, const char* title, const char* tag, uint8_t color, uint8_t scale,
                      bool framed, const char* icon, uint8_t mark_side, uint8_t ring);
  // **A checkbox** (docs/30, docs/90): the side of the square it draws —which is where the child that names
  // the setting goes— and the row itself: background, border, the tick's level, whether it is checked, held
  // and focused.
  int16_t (*checkbox_width)(int16_t slot);
  bool (*checkbox_draw)(int16_t slot, uint8_t background, uint8_t border, uint8_t mark, bool checked,
                        bool pressed, bool focused);
  // **A progress bar, a slider and a row of a list** (docs/30, docs/90): the three controls of a page that
  // are not a frame with words in it. The bar says how much of something is done and takes no focus; the
  // slider is a number the arrows move and the control draws; the row is one line and the two columns of a
  // list, inverted when it is the chosen one.
  bool (*progress_draw)(int16_t slot, uint8_t background, uint8_t border, uint8_t track, uint8_t fill,
                        int16_t value);
  bool (*slider_draw)(int16_t slot, uint8_t background, uint8_t border, uint8_t track, uint8_t fill,
                      uint8_t text, int16_t value, int16_t minimum, int16_t maximum,
                      const char* suffix, uint8_t scale, bool pressed, bool focused);
  bool (*row_draw)(int16_t slot, const char* title, const char* detail, const char* subtitle,
                   uint8_t text, uint8_t dim, uint8_t background, uint8_t scale, bool marked,
                   bool separator);
  // **A row of a list that the app builds** (0.104.0): the paper of the row —or its ink when it is the marked one or
  // the one with the ring— and the line of the separator. **The words are not here**: they are the control the app adds
  // inside the entry, which is what makes a list of things that are not a title and a detail.
  bool (*entry_draw)(int16_t slot, uint8_t background, uint8_t border, bool separator, bool marked,
                     bool focused);
  // **A panel arranges the controls it holds** (docs/30, docs/90): one child is a slot and the weight of its
  // share of the free room, and the flow is 0 for a column, 1 for a row and 2 for everything on top of
  // everything. The bridge says the weights it read from the app's fields and the kernel does the arithmetic,
  // so a page is a declaration and not a list of places.
  struct UIPanelChild {
    int16_t slot;
    uint8_t weight;
    // **A percentage of the inside of the box** (0.103.0): 50 is half of it, and 0 is "lay me out by the weight".
    // The app writes it as `cell.share = 50` on the child.
    uint8_t share;
  };
  uint16_t (*panel_layout)(int16_t slot, uint8_t flow, uint16_t padding, uint16_t gap,
                           const UIPanelChild* children, uint16_t count);
  // A new frame for a control without a buffer: what a panel gives a child that takes a share of the room
  // (docs/90).
  bool (*canvas_resize)(int16_t slot, uint16_t width, uint16_t height);
  // **A strip of tabs and the dots of a page** (docs/30, docs/90): the words in equal columns with the line
  // missing under the chosen one, and the strip that says where this page is among the others. **`lit` is the
  // tab the dial is on**, 0 when the ring is elsewhere: the strip is one control with one stop per tab and the
  // tab that will answer is drawn inverted, as the paper project does (`TabStrip::draw()`, 0.99.0, docs/92).
  bool (*tabs_draw)(int16_t slot, const char* const* labels, uint8_t count, uint8_t index, uint8_t lit,
                    uint8_t text, uint8_t background, uint8_t scale);
  // **The same strip with a cross on every tab** (0.161.0): a tab that can be closed, and the two hits that say which
  // tab a finger landed on and which cross it pressed. The geometry is the system's, so an app does not work out the
  // columns and a finger lands where the glass painted (docs/30, docs/90).
  bool (*tabs_draw_closeable)(int16_t slot, const char* const* labels, uint8_t count, uint8_t index, uint8_t lit,
                              uint8_t text, uint8_t background, uint8_t scale);
  uint8_t (*tabs_close_at)(int16_t slot, uint8_t count, uint16_t x, uint16_t y);
  uint8_t (*tabs_tab_at)(int16_t slot, uint8_t count, uint16_t x, uint16_t y);
  // **In how many rows and columns the tabs fall** (0.189.106): a strip taller than one row spreads its tabs over
  // rows, and the stops of the dial and the box of a finger are the cells of that grid —the same one the paint uses, or
  // a finger would choose a tab the glass did not draw it on— (docs/30, docs/90).
  bool (*tabs_grid)(int16_t slot, uint8_t count, uint8_t* rows, uint8_t* columns);
  bool (*dots_draw)(int16_t slot, uint16_t pages, uint16_t current, uint8_t level, uint8_t background);
  // **A list** (docs/30, docs/90): how many rows fit in a frame of that height and how many pages the items make
  // —one arithmetic, asked by the app and by the drawing— and the rows of one page with the footer of the
  // paging. The words come one page at a time, so a list of a thousand rows costs what one page costs.
  uint8_t (*list_page_of)(uint16_t height, uint16_t row_height, uint16_t items, uint8_t& rows);
  // **`rows` is how many rows the page holds**, which is not `count`: the list paints `count` rows of data and **zero
  // when its rows are the entries the app built**, and the foot of the pages has to sit under the last of them either way
  // (0.174.2, docs/90).
  bool (*list_draw)(int16_t slot, uint8_t count, uint8_t rows, uint8_t page, uint8_t pages, uint8_t marked,
                    const char* const* titles, const char* const* details, const char* const* subtitles,
                    uint16_t row_height, uint8_t text, uint8_t dim, uint8_t background, uint8_t scale,
                    bool separator, bool focused);
  // **A dialog** (docs/30, docs/90): a card with a title, a message that wraps, a note and two doors, and which
  // door a point of it is on —one geometry for the paint and for the finger.
  bool (*dialog_draw)(int16_t slot, const char* title, const char* text, const char* note, const char* accept,
                      const char* cancel, uint8_t emphasis, uint8_t choice, uint8_t text_level, uint8_t dim,
                      uint8_t background, uint8_t scale, bool focused);
  uint8_t (*dialog_hit)(int16_t slot, uint16_t x, uint16_t y);
  // **A sparkline and a pie** (docs/30, docs/90): the shape of a window of samples with the scale of its own peak,
  // and four slices whose tones the app can work out for its legend.
  bool (*sparkline_draw)(int16_t slot, const uint16_t* samples, const uint16_t* top, uint8_t count,
                         uint8_t color, uint8_t background);
  // **And the chart of a series in time** (0.189.144): the line, the frame, the three guides with their numbers and the
  // two hours of the window. The values and the minutes are given by the app, which is the one that knows which window it shows.
  // **And `span`**, the window that does not move (0.192.50): zero is the one of the samples and a number is the one that stays still while
  // the curve walks on it (docs/30, docs/90).
  bool (*chart_draw)(int16_t slot, const int16_t* values, const int32_t* times, uint8_t count, uint8_t ink,
                     uint8_t background, uint8_t scale, const char* suffix, int32_t low, int32_t high,
                     uint8_t decimals, const char* axis_left, const char* axis_right, uint8_t gap_minutes,
                     int32_t span);
  bool (*pie_draw)(int16_t slot, const uint16_t* slices, uint8_t count, uint8_t color, uint8_t background);
  // **A calendar month** (docs/30, docs/90): seven columns and six weeks, the names of the days from the app —a
  // language is not the kernel's— and which day a point of the grid is on, for the finger.
  // **And the days that have something, one bit each** (0.189.171): the calendar of an agenda says which days are
  // not empty, and that is a fact the app has and the control did not know how to draw (docs/30, docs/45).
  bool (*month_draw)(int16_t slot, uint16_t year, uint8_t month, uint8_t selected, uint8_t today,
                     const char* const* weekdays, uint32_t marks, uint8_t text, uint8_t dim, uint8_t background,
                     uint8_t scale, bool focused);
  uint8_t (*month_hit)(int16_t slot, uint16_t year, uint8_t month, uint16_t x, uint16_t y);
  // **The days of a month**, from the one copy of the leap year rule in the system: the dial of a calendar stops at
  // the end of a month and not at the thirty-first of every one (docs/60, docs/90).
  uint8_t (*month_days)(uint16_t year, uint8_t month);
  // **A text box** (docs/30, docs/90): the window of the text that keeps the caret on the glass, the caret as a
  // block with the letter under it in paper, and how wide the inside of the frame is for an app that places a
  // hint of its own.
  bool (*textbox_draw)(int16_t slot, const char* text, uint16_t cursor, bool caret, bool mask, uint8_t color,
                       uint8_t background, uint8_t border, uint8_t scale, bool clear, uint8_t clear_color);
  uint16_t (*textbox_inside)(int16_t slot, uint8_t scale);
  // **The box of the button that empties the field** (0.184.0): the square the cross is drawn in, in the control's own pixels, so
  // the finger that lands on it clears the box with the same geometry the paint used (docs/30, docs/90).
  bool (*textbox_clear_box)(int16_t slot, uint8_t scale, uint16_t& x, uint16_t& y, uint16_t& w, uint16_t& h);
  // **The keyboard is the system's and not a control** (docs/90): the app shows it, asks the band it takes and
  // hands over the box it types into; every key comes back as one number.
  bool (*keyboard_show)(uint8_t kind);
  bool (*keyboard_hide)();
  bool (*keyboard_visible)();
  uint16_t (*keyboard_height)();
  void (*keyboard_typed)(int code);
  // **The options of the keyboard and the last drawing** (1.1.69): a page that teaches the band turns `learning` on and says which letter
  // it is teaching, and one that wants to store or show what the finger has done asks `last_ink` (docs/30, docs/70).
  bool (*keyboard_learning)();
  void (*keyboard_set_learning)(bool on);
  void (*keyboard_teach)(char text);
  void (*keyboard_set_write)(bool on);
  bool (*keyboard_last_ink)(ink::Reading& out);
  // **Throwing the drawing away** (1.1.75): the page that is looking at the band says the drawing was not the letter, which means the
  // box of the ink is emptied, the line of the band says nothing about it and the reading a page was waiting for stops being waited
  // (docs/30).
  void (*keyboard_clear_ink)();
  // **A page that lives with the band** (1.1.75): a page whose whole job happens on the band of the hand says `keep`, and a
  // finger on any of its own controls stops taking the band down (docs/30).
  bool (*keyboard_kept)();
  void (*keyboard_set_kept)(bool on);
  // **A picture on a canvas** (0.153.0): the file, where it lands, the size it is drawn at —zero is the size of the
  // file— and the quality. `slot` is the canvas it goes into, and `0` is the page: a launcher draws the icon of an app
  // inside the cell of a grid, which is a canvas of its own, and `ui.image` is the same call with the page as its
  // canvas (docs/30). `reason` says why when it is false, because "it did not draw" is not an answer a person can use.
  // **`mask` is the picture's own transparency** (0.169.0): false draws the white of a PNG's alpha over the canvas, true
  // leaves those pixels as they are, which is what an app that puts a picture over something other than paper wants
  // (docs/30). A caller that does not ask pays nothing for it —the decoder skips the work and no row is made—.
  bool (*image)(int16_t slot, int16_t x, int16_t y, uint16_t w, uint16_t h, const char* path, const char* mode, bool mask,
                uint8_t silhouette, uint8_t silhouette_level, const char*& code, const char*& reason);
  // The family, the size and the depth of a picture, without drawing it (docs/30).
  bool (*image_info)(const char* path, char* format, size_t format_cap, uint16_t& width, uint16_t& height,
                     const char*& code, const char*& reason);
  // **The box of a sprite of a tile pack** (1.2.11, docs/30, docs/75): `pack.tpk#name` answers the width, the
  // height and the anchor the pack carries in the entry of the sprite, so the anchor travels in the pack.
  bool (*sprite_box)(const char* path, uint16_t& width, uint16_t& height, int16_t& anchor_x, int16_t& anchor_y,
                     const char*& code, const char*& reason);
  // **A menu** (docs/30, docs/90): a card of options over the page. One option is a label, a tag —a short word in
  // front of it, or empty— and two bits: `hidden`, which takes it off the card and off the walk of the dial, and
  // `primary`, the option of the moment. **An option the app cannot do now is hidden and not shown dead**, because a
  // row that looks like it does something and does nothing is worse than no row at all, and this glass has no third
  // tone to draw a disabled row with. Which option a point of the card is on is the same geometry the paint uses.
  struct UIMenuOption {
    const char* label;
    const char* tag;
    bool hidden;
    bool primary;
  };
  bool (*menu_draw)(int16_t slot, const char* title, const UIMenuOption* items, uint8_t count, uint8_t index,
                    uint8_t color, uint8_t dim, uint8_t background, uint8_t scale, bool focused);
  uint8_t (*menu_hit)(int16_t slot, const char* title, const UIMenuOption* items, uint8_t count, uint8_t scale,
                      uint16_t x, uint16_t y);
  // **A bar of menus** (docs/30, docs/90): the titles of the row and the entries of the one whose menu is unfolded. An
  // entry is a word, a line between two words, or a word with a tick in front of it; **an entry that cannot be used now
  // is the dim tone and does not fire**, and a separator is neither painted as a row nor walked by the dial. Which title
  // and which entry a point of the frame is on is the same geometry the paint uses.
  struct UIMenuBarEntry {
    const char* label;
    bool separator;
    bool checked;
    bool checkable;
    bool enabled;
  };
  struct UIMenuBarTitle {
    const char* label;
    const UIMenuBarEntry* entries;
    uint8_t count;
  };
  bool (*menu_bar_draw)(int16_t slot, const UIMenuBarTitle* titles, uint8_t count, uint8_t open, uint8_t index,
                        uint16_t bar_height, uint8_t color, uint8_t dim, uint8_t background, uint8_t scale,
                        bool focused);
  uint8_t (*menu_bar_title_at)(int16_t slot, const UIMenuBarTitle* titles, uint8_t count, uint16_t bar_height,
                               uint8_t scale, uint16_t x, uint16_t y);
  uint8_t (*menu_bar_entry_at)(int16_t slot, const UIMenuBarTitle* titles, uint8_t count, uint8_t open,
                               uint16_t bar_height, uint8_t scale, uint16_t x, uint16_t y);
  // **The hole of the drop-down of a bar** (0.192.39): the bar paints its card straight into the page and has no buffer, so the
  // rectangle it left has to be turned back to paper and the controls under it asked to paint themselves again — which is what the
  // hole of a card that goes away does. The box is the one the bar remembers from its last paint (docs/30, docs/90).
  bool (*menu_bar_hole)(int16_t slot);
  // **A box of several lines** (docs/30, docs/90): the window that keeps the caret on the glass, the caret as a block
  // with the letter under it in paper, where a point of the box puts the caret, and how many rows the box shows.
  bool (*textbox_multiline_draw)(int16_t slot, const char* text, uint16_t cursor, bool caret, bool wrap,
                                 uint8_t color, uint8_t background, uint8_t border, uint8_t scale, int16_t top);
  uint16_t (*textbox_multiline_hit)(int16_t slot, const char* text, uint16_t cursor, bool wrap, uint8_t scale,
                                    uint16_t x, uint16_t y, int16_t top);
  uint8_t (*textbox_multiline_rows)(int16_t slot, uint8_t scale);
  // **The scroll bar** (0.88.0): how many rows the whole text has, how many pixels one row is and where the window is
  // left when the finger moves it by `rows` rows, which is what the gesture of an `on_swipe` needs and what an app wants
  // to say "row 12 of 40" (docs/30, docs/90).
  uint16_t (*textbox_multiline_total)(int16_t slot, const char* text, bool wrap, uint8_t scale);
  uint8_t (*textbox_multiline_line)(int16_t slot, uint8_t scale);
  uint16_t (*textbox_multiline_scroll)(int16_t slot, const char* text, uint16_t cursor, bool wrap, uint8_t scale,
                                       int16_t top, int16_t rows);
  // **The box of the block the last draw put down** (0.168.2), in the control's own pixels: the caret blinks twice a
  // second and a blink is that block and nothing else, so the system that turns it asks for this rectangle instead of
  // dirtying the whole box of the text (docs/30, docs/90).
  bool (*textbox_caret_box)(int16_t slot, uint16_t& x, uint16_t& y, uint16_t& w, uint16_t& h);
  // **The keys of the board inside a box of text** (0.116.0): the caret one letter back or forward in a box of one
  // line, and one row up or down in a box of several —the rows of the glass, wrapped or not— (docs/30, docs/90).
  uint16_t (*textbox_caret)(int16_t slot, const char* text, uint16_t cursor, int16_t steps);
  uint16_t (*textbox_multiline_row)(int16_t slot, const char* text, uint16_t cursor, bool wrap, uint8_t scale,
                                    int16_t top, int16_t rows);
  // **A selector** (docs/30, docs/90): a field with the question in the dim tone and the answer in the ink, and the
  // column of the triangle on its right, which is the door. **The value is a word the app resolves** —the chosen option
  // or the one it says "nothing" with— so a field that shows "Hora  09:30" costs one string and not a list, and the only
  // thing that changes while the list is open is that column, because a field that goes dark from end to end reads as the
  // page going dark. This control draws a field and holds no list: the list is a `ui.menu` the app opens.
  bool (*selector_draw)(int16_t slot, const char* label, const char* value, bool choosing, uint8_t color,
                        uint8_t dim, uint8_t background, uint8_t border, uint8_t scale, bool focused);
  // **A band of notifications** (docs/30, docs/90): the cards from edge to edge, **the newest at the bottom** —the one nearest
  // the finger and the one that goes away first—, a title, a text and a cross each, and a `+N` when some of them do not fit
  // and are waiting. Which card a point is on and whether it is on the cross are the same geometry the paint uses.
  struct UINotification {
    const char* title;
    const char* text;
  };
  bool (*notification_bar_draw)(int16_t slot, const UINotification* items, uint8_t shown, uint16_t total,
                                uint8_t color, uint8_t dim, uint8_t background, uint8_t border, uint8_t scale,
                                bool focused);
  uint8_t (*notification_bar_card_at)(int16_t slot, uint8_t shown, uint16_t total, uint8_t scale, uint16_t x,
                                      uint16_t y);
  bool (*notification_bar_close_at)(int16_t slot, uint8_t shown, uint16_t total, uint8_t scale, uint16_t x,
                                    uint16_t y);
  // **A grid of cells** (docs/30, docs/90): an icon with its name under it, on pages, and **the page follows the cursor** so a
  // grid never sits on a page where the cell a person is on is not. The icon is a box with a short mark in it —this kernel has
  // no bitmap of its own— and the cell that is chosen is inverted while the cell the dial is on wears the ring.
  struct UIGridItem {
    const char* label;
    const char* mark;
  };
  // **`cells_of_the_kernel` false is a grid of entries** (0.105.0): the control paints its paper and its footer and the
  // cells are controls the app built, placed by `icon_grid_cell`.
  // **`lines` is the ceiling of a name and zero is the whole text** (0.200.67), and a cell the app built says its own
  // height in `Canvas::fit_h`, which is what makes a row as tall as the tallest cell in it.
  bool (*icon_grid_draw)(int16_t slot, const UIGridItem* items, uint8_t count, uint8_t index, uint8_t marked,
                         uint8_t columns, uint8_t color, uint8_t dim, uint8_t background, uint8_t scale,
                         bool focused, bool cells_of_the_kernel, uint8_t lines);
  uint8_t (*icon_grid_hit)(int16_t slot, const UIGridItem* items, uint8_t count, uint8_t index, uint8_t columns,
                           uint8_t scale, uint16_t x, uint16_t y, uint8_t lines);
  bool (*icon_grid_cell)(int16_t slot, uint8_t count, uint8_t index, uint8_t columns, uint8_t scale,
                         uint16_t which, uint16_t& x, uint16_t& y, uint16_t& w, uint16_t& h, uint8_t lines,
                         const UIGridItem* items);
  // **The cell that opens the page `delta` pages away** (0.175.0): the one thing the bridge needs to turn a page without
  // knowing the arithmetic of the grid —how many columns, how many rows, which page the cursor put it on—, and it is the same
  // `icon_grid_cells` the paint and the finger use. The answer is the cell counted from 1, like `index`, or 0 when there is
  // no such page —the first one back and the last one forward—, which is how a swipe knows to do nothing instead of
  // wrapping (docs/30, docs/90).
  uint8_t (*icon_grid_page_cell)(int16_t slot, uint8_t count, uint8_t index, uint8_t columns, uint8_t scale,
                                 int8_t delta, uint8_t lines, const UIGridItem* items);
  // **What a move of the ring of a grid costs** (0.177.3): `from` and `to` are the cell that wore the ring and the cell
  // that wears it now, from 1 and 0 for no ring, so the step of the dial, the focus coming and the focus going say the
  // same thing with two numbers. **`cursor_moved` says which of the two it is**: a cursor that walked, where the pages are
  // compared because a cursor that changes page lays the cells out again, or a ring that comes and goes on a cell the
  // cursor does not leave —the same cell twice—. True when the control owes nothing more than what the kernel damaged
  // —the two cells and the air between them, in the cells of the kernel, nothing at all in a grid of entries— and false
  // when the caller has to repaint it whole (docs/30, docs/90).
  bool (*icon_grid_ring)(int16_t slot, uint8_t count, uint8_t from, uint8_t to, bool cursor_moved, uint8_t columns,
                         uint8_t scale, bool cells_of_the_kernel, uint8_t lines, const UIGridItem* items);
  // **A box turned over** (0.178.0), ink to paper and paper to ink: the drawing that says «this is the one that will
  // answer» on this glass, and the reason the selected cell of the old project looked as if its icons were transparent —
  // what is turned over is what is already there, so the paper of a picture becomes the black of the cell (docs/30). The
  // second one is the same on a canvas of the app, which is where a launcher turns its icon over.
  bool (*invert)(uint16_t x, uint16_t y, uint16_t w, uint16_t h, const char* mode);
  bool (*canvas_invert)(int16_t slot, uint16_t x, uint16_t y, uint16_t w, uint16_t h, const char* mode);
  // **The bucket of a canvas** (0.192.47): it fills the region of the tone at `x, y` with `level`, and it is a primitive of the kernel because
  // the page of a drawing does not fit in the interpreter (docs/30, docs/50).
  bool (*canvas_fill)(int16_t slot, uint16_t x, uint16_t y, uint8_t level, const char* mode);
  // **Where a finger falls inside a box of one line** (0.179.77): the column the finger asked for, as an offset in the text. A box of
  // one line has no rows to work out —only a column— and this is what puts the caret where a person tapped, the same way the box
  // of several lines does it at the lift (docs/30, docs/90).
  uint16_t (*textbox_column_at)(int16_t slot, const char* text, uint8_t scale, uint16_t x);
  // **A picker: the card of one choice** (0.189.102, docs/30, docs/90), the `OptionPicker` of the paper project.
  // **The drop-down of a field**: a card over the page with the name of the field, the values of one page as the rows of the
  // system —the chosen one a band of ink— and, when there is more than one page, **two keys at the foot** that turn it and
  // the paginator of the system between them. The app gives the words and the chosen one and nothing else: the geometry, the
  // paint, the finger and the pages are the kernel's, and they are one function asked by the three of them (docs/90).
  bool (*picker_draw)(int16_t slot, const char* title, const char* const* labels, uint16_t count, uint16_t index,
                      uint16_t page, uint8_t color, uint8_t dim, uint8_t background, uint8_t scale, bool focused);
  // What a point of the card is: **a value of the page from 1** —a value and not a row, because the card lays its values in
  // as many columns as its widest word allows—, one of the two keys, or 0 for the card itself and the air.
  // **The two keys are the two numbers the kernel's `kernel::ui::kPickerBack` and `kPickerForward` are**: the layers do not
  // share a header —this library does not know the kernel— so the numbers are said in both places and a test holds them
  // together (docs/90).
  static const uint8_t kPickerBack = 0xfe;
  static const uint8_t kPickerForward = 0xff;
  // **The words come along because the widest of them is a fact of the geometry**: how many values sit side by side is what
  // the finger has to know to answer which one it touched (docs/90).
  uint8_t (*picker_hit)(int16_t slot, const char* title, const char* const* labels, uint16_t count, uint16_t page,
                        uint8_t scale, uint16_t x, uint16_t y);
  // The page the card is showing and how many it makes, which is what the bridge needs to turn it with a key of its own.
  struct UIPickerPages {
    uint16_t page;
    uint16_t pages;
    uint16_t rows;  // how many values a page holds: the cells of all its columns
  };
  UIPickerPages (*picker_pages)(int16_t slot, const char* title, const char* const* labels, uint16_t count,
                                uint16_t index, uint16_t page, uint8_t scale);
  // **Where the number of a slider falls when a finger falls on it** (0.192.34, the owner: *«Is the slider of the banner app a UI control? … If I move
  // the slider nothing happens at all»*): the value a finger that lands at `x` —in the frame of the view— asks for, with the geometry
  // the knob is drawn with and snapped to the control's `step`. **A slider was only moved by the dial**, and a board with a glass
  // and one key has no dial: the control belonged to a page nobody could change (docs/30, docs/90).
  int16_t (*slider_value_at)(int16_t slot, uint16_t x, const char* suffix, uint8_t scale, int16_t minimum,
                             int16_t maximum, int16_t step);
  // **Storing what a canvas holds** (0.192.51, the owner: *«If exporting the picture to png is too heavy for the lua app, let the
  // system do it (you pass it the canvas and it stores it)»*): the pixels a canvas already has, written as a **PNG** of eight bits of grey. The
  // app gives the canvas and the path and nothing else —not one byte of pixels, not one row, not one compression—, and a drawing of half
  // a megabyte comes out in one call instead of half a million turns of Lua (docs/30, docs/75).
  bool (*canvas_export)(int16_t slot, const char* path, const char*& code, const char*& reason);
  // ----------------------------------------------------------------------------------------------
  // **The map** (1.1.30, the owner: *«Turn the map into a UI control ... That way the redraw can be done in C++ more
  // quickly»*). A page that draws tiles asked the card for twelve of them for each frame of a finger, and every tile was a
  // call through this bridge: the drawing is the kernel's now, one call a frame, and the pixels never leave it (docs/30, docs/90).
  // **The view is the app's and it is handed in for every call**: the control keeps no state of its own, so the map on the
  // glass is always what the fields of the page say (docs/30).
  bool (*map_draw)(int16_t slot, const UIMapView& view, uint16_t& have, uint16_t& needed);
  // The tiles the last draw of this canvas found missing, the nearest to the middle first: it is what `map_pump` reads to fill the
  // queue, and a page does not need it (docs/40, docs/70).
  uint16_t (*map_missing)(int16_t slot, UIMapMiss* out, uint16_t capacity);
  // What a finger found, and —when it is the map itself— the place under it.
  uint8_t (*map_tap)(int16_t slot, const UIMapView& view, int16_t x, int16_t y, double& lat, double& lon);
  // The map moved and zoomed: the page writes the numbers back into the fields of the control.
  void (*map_pan)(int16_t slot, const UIMapView& view, int16_t dx, int16_t dy, double& lat, double& lon);
  void (*map_zoom)(int16_t slot, const UIMapView& view, int8_t steps, double& lat, double& lon, uint8_t& zoom_out);
  // **A tile of the outer strip, in the memory before the finger reaches it** (1.1.30): one tile a call, so a page that is waiting
  // for nothing pays a read of the card nobody is waiting for (docs/70, docs/75).
  bool (*map_warm)(int16_t slot, const UIMapView& view);
  void (*map_project)(double lat, double lon, uint8_t zoom, double& x, double& y);
  void (*map_unproject)(double x, double y, uint8_t zoom, double& lat, double& lon);
  double (*map_metres_per_pixel)(double lat, uint8_t zoom);
  // **The cache of the tiles, which belongs to all the maps of the system**: the decoded tiles live in the memory that is not the heap and
  // every page that shows a map reads the same slots (docs/75).
  bool (*map_cache_ready)();
  uint8_t (*map_cache_tiles)();
  void (*map_cache_forget)();
  // **The queue of the tiles, which also belongs to the control** (12/12): one call per turn does the whole job —what the view finds
  // missing, the crown of look-ahead, one tile of the network, one read of the card in a moment nobody is waiting for— and the page
  // only says which view it looks at and reads the numbers of the band. The policy of the service lives in one place and not in every app (docs/40).
  bool (*map_pump)(int16_t slot, const UIMapView& view, UIMapProgress& out);
  // **The layers of the server**: how many the control knows and which one belongs to a name (docs/30, docs/40).
  uint8_t (*map_layers)(UIMapLayer* out, uint8_t capacity);
  bool (*map_layer)(const char* name, UIMapLayer& out);
  // **The queue is emptied**: a page that has changed layer or zoom, or that has lost the card, does not want what was there (docs/30).
  void (*map_queue_forget)();
  // **The 3D view** (1.1.84): the model of the disk, projected with the turn, the camera and the fit of the page, painted in the
  // control's canvas with its two inks. The drawing is the kernel's and the pose is the page's, so a game and a viewer share one
  // control (docs/30, docs/90). At the end for the same reason as the map: the fields of this table keep the order of the struct
  // and what is added goes last.
  bool (*view3d_draw)(int16_t slot, const UIView3D& view, const char* mode);
  // **The model is loaded without drawing it**, which is what a page that wants to know whether its file is there asks (docs/30).
  bool (*view3d_load)(int16_t slot, const char* path, UIView3DInfo& out);
  // The model is let go: a page that changes model or that leaves the page gives the block back (docs/75).
  void (*view3d_forget)(int16_t slot);
  // **Whether one more letter at the caret slides the window of a box of one line** (27/12/2026): the damage of a key
  // is the cells around the caret until the line is full, and from there the whole line moves —the front of the text
  // goes away— so the whole box is marked. The kernel's own draw is the only one that knows the room the text has, the
  // frame and the cross that empties it included (docs/30, docs/90). At the end for the same reason as the fields above.
  bool (*textbox_window_is_full)(int16_t slot);
};

void set_ui_ops(const UIOps& ops);

// **The book of the disk** (0.132.0, docs/46 A5): what `epub.*` asks the system, in one table and for the same
// reason the canvases are one — the interpreter does not know what a mount, a zip or a face is, and the kernel does
// (docs/20, docs/46).
//
// `open` answers nullptr when the book opened and the reason when it did not; `name` answers nullptr past the end;
// `first_chapter` answers -1 for a book with no chapter; and `chapter` says how many bytes it has, or -1. `page`
// composes a page of the chapter that is open and paints it in the canvas, and says where the next one starts.
//
// **A page is composed into a canvas the app already has** (docs/46, D2): it costs no surface and no `free()`.
struct BookStyle {
  int8_t body = -1;   // the handle of `ui.load_font`, or -1 for the face of the system
  int8_t title = -1;
  int8_t small = -1;
  uint8_t body_scale = 4;
  uint8_t title_scale = 5;
  uint8_t small_scale = 3;
  int16_t indent = 24;
  // **Measure and do not paint** (0.134.0): the page is laid out and nothing is drawn, which is what counting the
  // pages of a chapter is (docs/46, B4).
  bool measure = false;
  // **The page with its ink and its paper swapped** (0.137.0, docs/46 C9): the same words in the same places, the ink
  // white and the paper black, and the plates of the page inverted as they are painted. It is not saved anywhere: it is
  // how this page is painted now (docs/46, C9).
  bool dark = false;
  // **How many lines of the end repeat on the next page** (1.1.48, docs/46 C20): zero is none. The page does not
  // repeat them: it says their beginning in `overlap`, which is the byte where the one that repeats them has to start (docs/46).
  int16_t overlap_lines = 0;
  // What comes back.
  int32_t next = 0;
  bool ended = false;
  int32_t used = 0;
  bool has_picture = false;
  int16_t count = 0;
  int32_t overlap = -1;
};

// **A word of the page that has been composed** (1.1.48): its first byte, the byte where the reader stops —the next word of the
// page, or the start of the page after the last one—, its box, and its letters inside the block of the book.
struct BookWord {
  int32_t at = -1;
  int32_t after = -1;
  int16_t x = 0;
  int16_t y = 0;
  int16_t w = 0;
  int16_t h = 0;
  const char* text = nullptr;
  int32_t len = 0;
  // **The door the word goes to** (1.1.82): the `href` of the link the word is inside, or nullptr when it is not a door
  // (docs/46, C22).
  const char* link = nullptr;
};

struct BookOps {
  const char* (*open)(const char* path);
  void (*close)();
  int32_t (*entries)();
  const char* (*name)(int32_t index);
  int32_t (*first_chapter)();
  int32_t (*chapter)(const char* name);
  // **A small file of the book** (0.142.0, docs/46 B6): the container, the OPF, the index and a stylesheet, which is
  // what an app needs to know the title of the book and the order of its spine. nullptr is a name the book does not
  // carry; `size` is how many bytes came out.
  const char* (*read)(const char* name, uint32_t& size);
  // The shelf: how many books the machine carries and the path of one of them (docs/46, C1).
  int32_t (*books)();
  const char* (*book_at)(int32_t index);
  bool (*page)(int16_t slot, int32_t from, BookStyle& style);
  // **A picture of the book on a canvas** (0.144.0, docs/46 C7): the cover, by its whole name inside the book, in the
  // middle of the canvas and with its own paper.
  bool (*picture)(int16_t slot, const char* name);
  // **The cache of the book beside the book** (0.146.0, docs/46 C11): the cover scaled and written as an `ICS1`.
  bool (*thumbnail)(const char* name, int32_t max);
  // **The face a book carries inside itself** (0.150.0, docs/46 D6): the bytes of the font entry `name`, as an sfnt
  // (a `.woff` is opened and becomes one). `data` belongs to the book and is valid until the next read of one of its
  // files; `why` is the sentence of a refusal. The bytes are not a face yet: `ui.load_font` is what makes one of them.
  bool (*font)(const char* name, const uint8_t** data, uint32_t& size, const char*& why);
  // **Why the last picture could not be read** (0.151.20, docs/46 A5 and C7): the name of a cover that does not come up
  // is half an answer —the book may not carry it, it may be bigger than the block that holds a picture, or it may be a
  // file this system does not read— so an app that asks for one can say which. Never nullptr.
  const char* (*picture_why)();
  // **Where a name is inside a chapter and which word is under the finger** (1.1.48, docs/46 C14): the two questions a table of
  // contents, a note and a highlight ask —`anchor` answers the byte of an `id`, -1 when it is not there— and `word_at` fills a
  // box of the last page with the word under a point, its two bytes and its box.
  int32_t (*anchor)(const char* chapter, const char* name);
  // **The line of an annotation** (1.1.48): paints two pixels under every word of the last page whose byte is in `[from, to)`, in
  // the canvas the page was composed in, with `level` as the ink (the app says which one on a dark page).
  bool (*mark)(int16_t slot, int32_t from, int32_t to, uint8_t level);
  // **The words of a piece of the open chapter** (1.1.48): the text of a highlight, one byte per letter and with the tags out.
  int32_t (*text_of)(int32_t from, int32_t to, char* out, int32_t cap);
  // **The word under a point**: the shape is here and not `kernel::book::Word` because this header cannot see the kernel —the
  // kernel is what includes this one— and the two tables say the same seven numbers (docs/46).
  bool (*word_at)(int16_t x, int16_t y, BookWord& out);
  // **Whether the open chapter is text** (1.1.82, docs/46 C23): false when its words are neither UTF-8 nor Latin-1, which is what makes
  // a page of rubbish have a sentence instead of no explanation at all (docs/46).
  bool (*garbled)();
};

void set_book_ops(const BookOps& ops);

// The system changed the size of the view under the app: `on_resize(width, height)` if the app has
// one. False when it does not, which is a legal app —it just draws the same thing again— and the
// canvas is white when it happens (docs/30).
bool call_resize(uint16_t width, uint16_t height);

// **The controls and the person**: a press on a focusable control is consumed by the UI layer before
// an app's `on_button` sees it; a touch is handed to the same layer once per turn. Both are asked
// between turns, never from inside Lua (docs/30, docs/90).
bool ui_has_focusable();
bool ui_button_event(const char* kind, uint32_t key);
void ui_touch_progress(uint16_t x, uint16_t y, bool down);
// **El gest, un cop decidit** (0.189.0): the kernel decides what a contact was **before** it tells the page anything, and a
// contact that walked is never a press —the controls hear **nothing** of its frames—: they hear this, once, at the end, with
// the point the finger landed on and how far it went. A page turn, a scroll of a box and a swipe of an app's own are the only
// three things a gesture can mean on a page (the app reads the rest with `touch.gesture()`) (docs/30, docs/90).
// **I si el contacte va durar prou per ser una premuda llarga** (0.189.161): the kernel already tells a long press from a tap and
// from a drag, and a control that carries `on_long` hears it here —the launcher's long press on a cell is what opens the page of
// an app's details— (docs/30, docs/90).
void ui_gesture(uint16_t x, uint16_t y, int16_t dx, int16_t dy, bool long_press = false);

// **One key of the system's keyboard arrives here** (docs/30, docs/90): the letter as its code, or 8 for the
// delete and 13 for the enter, and this layer writes it into the text box that asked for the keyboard —the field
// is already written when the app hears `on_change`, the same rule a checkbox and a slider follow.
void ui_keyboard_typed(int code);

// **Whether a box asked for the keyboard** (0.179.43): `ui_keyboard_typed` answers nothing at all when no object is bound
// —a page that was made again, an app that hid the band and forgot the target—, and a band that types into nothing is the
// one failure of this system that says nothing anywhere. The kernel asks this to write the one line that says it
// (docs/30, docs/90).
bool ui_keyboard_has_target();

// The press the app was waiting for arrived, or it never came. Called between
// turns, never from inside Lua (docs/30).
void button_progress(const char* kind, int64_t held_ms, uint32_t key);
void button_failed(const char* code);

// A press for an app that did not ask for it as a promise: the `on_button` hook, in
// the same shape as on_alarm, so it cannot await (docs/30).
bool call_button(const char* kind, int64_t held_ms, uint32_t key);

// **Whether the app has put itself in the queue of the buttons** (0.181.2): an app that registered a listener chose the queue, so the hook
// `on_button` is not called a second time behind its back —the same press would arrive twice, once with the event and once
// with the hook— (docs/30).
bool has_button_listener();

// The kernel says the board is back from the sleep an app asked for. Called
// between turns, never from inside Lua (docs/30).
void power_progress(bool ok);

// The kernel says how the attempt it started ended. `code` is an error code when
// `up` is false, and nullptr when it worked. Called between turns, never from
// inside Lua. For a scan, `count` carries how many networks were found.
// The answer of the one network job that was waiting. `count` is the number of
// networks a scan found, or -1 for the jobs that answer `true` (connecting,
// provisioning): a scan that finds nothing answers 0 and not `true`, because an
// app loops over that number and `for i = 1, true` is a Lua error (measured on
// the board, 30/10).
void net_progress(bool up, const char* code, int32_t count = -1);

// The same, for a page, which is not a yes or a number: the promise is settled
// with `{status, body, bytes}` when it arrived, and with an error table when it
// did not. `body` may be nullptr and is only read when `ok` is true. **`saved_path`
// is the file a page too big for memory went to**: the promise is then
// `{status, path, bytes}` and the page is read from the volume, not from here
// (docs/30, docs/75).
// **`why` is what the board has said of the page that did not arrive** (0.200.62): `E_IO` means «the volume has
// refused the page» and the driver knows whether it did not fit, whether it could not open it or whether it was left half written; when
// it comes, it is the message of the error table and the person reads the reason and not the bare code (docs/30, docs/75).
void http_progress(bool ok, const char* code, int status, const char* body, uint32_t len,
                   const char* saved_path = nullptr, const char* why = nullptr);

// **La resposta d'una instal·lació del dipòsit a la pàgina que l'espera** (0.200.9): the promise `admin.install(id)` gave back is
// settled with `{files, folders, bytes}` when the app took its name whole and with an error table when it did not, which is the
// same shape a page has for a download. **Who calls it is the kernel** when the last download of the chain has arrived, and not the page:
// the page is suspended at its `await` and it is the chain that knows that it finished (docs/30, docs/41).
void install_progress(bool ok, const char* why, uint32_t files, uint32_t folders, uint32_t bytes);


struct Boot {
  Boot()
      : board("?"),
        version("0.0.0"),
        emulator(false),
        window(false),
        app_id(""),
        app_title(""),
        app_version(""),
        app_opens(""),
        args_path(nullptr),
        args_ext(nullptr),
        args_source(nullptr),
        args_flags(""),
        args_restore(false),
        args_quiet(false),
        permissions(nullptr) {}

  const char* board;       // the board name from platformio.ini, or "emulator"
  const char* version;     // lunokOS version
  bool emulator;
  // True when this state was made for an alarm window: the app is not in front,
  // nobody is reading the keyboard and console.is_foreground() says false.
  bool window;
  const char* app_id;      // the directory name of the app (app.id)
  const char* app_title;   // its title, for app.info()
  const char* app_version; // its version
  const char* app_opens;   // the extensions it handles, as the manifest writes them, or ""
  const char* args_path;   // the file it was asked to open, or null
  const char* args_ext;    // that file's extension, normalised, or null
  const char* args_source; // "open" when it came from a file, else null
  // **The app's own switches** (0.120.0): `opensArgs` of its manifest —`-ro` in PaperOS's Editor—, which the
  // system hands over as `app.args.flags` and never reads itself. Empty when the manifest says none, because
  // a switch nobody wrote is not a switch (docs/30, docs/40).
  const char* args_flags;
  // True when the system is bringing the app back from a sleep, so the app knows
  // to read what it saved before going down (docs/30, docs/90).
  bool args_restore;
  // **And whether the glass still holds the drawing of this page** (0.200.54): a page that was parked for the window of an alarm
  // comes back to a glass nobody painted over, and an app that knows it has nothing to present: what is there is already what has
  // to stay (docs/30, docs/60). It is the difference between coming back from a sleep —the glass has the picture of the sleep and
  // it has to be painted— and coming back from a window, which has none.
  bool args_quiet;
  // **What this app is allowed to reach** (1.0.0): the `permissions` of its manifest, names separated by commas
  // —`"sys,console,ui"`—, and the machine is built with those and no others. A table that is not in the list is **not there
  // at all**, so `a2dp ~= nil` is a question a page can ask and a nil is the whole answer (docs/30, docs/40).
  //
  // **A list and not a handful of flags**: `admin` is not a yes-or-no key but one more name of the same list, and what
  // it does is what any other permission does —the table is there or it is not, before the app runs a line, and with no
  // way of asking it while it runs—. **It is not a run-time permission**: a page without `admin` does not find a table that
  // refuses, it finds a `nil`, which is the difference between «you cannot» and «it is not there» (docs/30, docs/40).
  //
  // **Null is not the same as a word**: null is a machine made by something that had no manifest to read —a test, the state
  // `compiles` opens for a tool— and it gets every table this build offers; a word, even an empty one, is an app's answer and
  // it is obeyed to the letter, which is why an app that lists nothing gets nothing (docs/40, docs/85).
  const char* permissions;
};

// Creates the state and opens the libraries an app may see.
// limit_bytes is a hard ceiling for everything the interpreter asks for.
bool start(const Boot& boot, size_t limit_bytes);

// **Whether this build can put that table in a machine** (1.0.0): asked without a machine, because the listing of the apps
// and the `run` of one have to say "this board cannot" before a page exists. Four of them exist only where the board carries
// the radio or the part —`lora`, `a2dp`, `hand`, `gps`— and a name this system does not know at all is not offered either,
// which is what makes a manifest that asks for one an app nobody can run here (docs/30, docs/40).
bool offers(const char* name);

void stop();

// True while a state exists, which is from start() to stop().
bool running();

// Compiles a chunk and gives it a task of its own. Nothing of the chunk runs
// here: the first turn of the app is the first call to poll().
// Returns false if the source does not compile; the message is already out.
bool run_source(const char* name, const char* source, size_t len);

// **Compiles a chunk and forgets it** (0.200.53): the question the kernel asks
// before it starts an app —does this source parse at all— asked by something
// that has no app to start, like a test that reads every Lua file of the
// repository or an editor that wants to know before it saves over the only copy
// of a page. **Nothing of the chunk runs.** With a state open it is loaded there
// and popped at once, so it pays that state's ceiling like anything else of the
// app; without one, a state of its own is made for the length of the call and
// closed, which is what a tool or a test wants and what no app ever does. `name`
// is what the line of a mistake says, and `why` takes that line (left empty when
// the source is good).
bool compiles(const char* name, const char* source, size_t len, char* why, size_t cap);

// One turn of the app: settles the promises whose time has come and resumes the
// task if it can go on. True while the app is alive; false when it finished or
// died, which is when stop() is due.
bool poll();

// **The block of the caret blinks between turns** (0.92.0): the kernel calls this every turn, and it toggles the
// `caret` of the box the keyboard types into every six hundred milliseconds and presents the box. It does not resume
// the app, so an app that waits for a promise still has a cursor (docs/30, docs/90).
void caret_poll();

// Runs one line at a prompt, in the state that is already open, and prints what it
// answers. A line that is not a statement is tried as an expression, so `1 + 1`
// answers 2; a mistake comes out as one line and the state stays usable. There is
// no coroutine under this, so a promise cannot be awaited here (docs/30).
bool eval(const char* source, size_t len);

// How the last app ended. Meaningful once poll() has said it is over: true when
// it died with an error, which has already been printed.
bool failed();

// The code the app gave to app.exit(). 0 when it just ended.
int exit_code();

// Milliseconds until the app has to be looked at again, or -1 when nothing it
// waits for has a deadline. 0 means "as soon as possible".
int32_t until_next_ms();

// Console bytes typed while an app is alive. The app owns the keyboard: the
// shell does not see them, echo and line editing are done here, and a line ends
// with Enter (docs/30).
void feed_console(const char* data, size_t len);

// **Whether the app of the wire wants the line** (1.1.20): true while it reads the console —a `read` waiting or the raw mode— and false for an
// app that never speaks there (a camera, a clock, a game with no terminal). The shell asks it before routing a line there: an
// app that does not read must not keep it, because what the person writes then is for the system (docs/30, docs/50).
bool console_takes_lines();

// **The emergency exit of an app that does not read the console** (1.1.23): the three ESC of docs/30 are the way out of an app
// that stopped listening, and an app that never asks for a line is exactly the one that stopped listening —a loop of five
// million steps never reads—. The shell hands the ESC bytes here **before** it decides that the line is the person's, and
// what comes back is whether the app has had its three (docs/30, docs/50).
bool count_the_escapes(const char* data, size_t len);

// The id of the app this state belongs to, or "" when it is not an app.
const char* app_id();
// **Whether the app in front is an administrator** (0.190.257): the `admin` of its `permissions`, which is read with
// the app and before its machine exists. It is asked by the door of the filesystem, because an administrator walks the
// disk the way the prompt does —a file manager that cannot see the files is not a file manager— and by nothing else: the
// table `admin` of the Lua machine is still the only pack of calls it opens (docs/30, docs/40, docs/70).
bool app_is_admin();

// The file the app was asked to open, or nullptr. It is what a sleep has to write
// down along with the app, or the app would come back without it (docs/90). **And the same thing the putting away of an
// alarm window has to say** (0.200.45): the page comes back with the file it had, which means a book is the same book again.
const char* app_path();

// Calls a global function of the app with no arguments, when the app declares it
// (on_pause, on_save, on_close: docs/40). False when it is not there or when the
// call failed. Like on_alarm, a hook runs in the main thread and cannot await.
bool call_hook(const char* name);

// Calls on_alarm(id, payload, {late_ms, missed}) in the running state. False
// when the app has no such function, or when the call itself failed. on_alarm
// runs in the main thread: it cannot await, which is what makes it safe to call
// between two turns of the app (docs/60).
bool call_alarm(const alarms::Entry& entry, int64_t late_ms);

// **The one thing the system tells an app that is not a key** (0.189.23): calls `on_event(ev)` with
// `ev = {kind = 'apps', what = 'install'|'remove', generation = n}`, because the list of apps changed under the page. False
// when the app has no `on_event` or when the call failed. Like every hook it runs between two turns, with the app's
// coroutine suspended, so it cannot await: it is a knock on the door and the page does the work in its own turn (docs/30,
// docs/40).
bool call_apps_event(const char* what, uint32_t generation);

// True when those bytes asked to leave the app: three ESC in a row, or a line
// that says !!exit while the app is not reading one. Whoever drives the loop is
// the one that closes the app.
bool exit_requested();

// **The wish is taken and the app stays** (0.163.1): a way out that found a view on top of the page is a way out that
// went back one page, and the wish is spent on it —without this the next turn would close the app anyway— (docs/30).
void clear_exit_request();

size_t used_bytes();
size_t peak_bytes();
size_t limit_bytes();

// **The arena of the interpreter** (1.2.15, docs/20, docs/75): the PAL gives the interpreter a few big blocks —segments— and every
// Lua value lives inside them, so the books of the memory see one block per segment and not the thousands of small blocks a machine
// has open. `used_bytes` is what the interpreter has asked for and is alive; `arena` is what the PAL has given for all of it, and in
// which house. `mem lua` says the two apart (docs/20, docs/75).
struct ArenaStats {
  size_t reserved_bytes = 0;      // the bytes the PAL has given in segments
  size_t reserved_in_ram = 0;     // of those, in the RAM of the chip
  size_t reserved_in_extra = 0;   // of those, in the extra memory (the PSRAM)
  uint32_t segments = 0;
  uint32_t segments_in_ram = 0;
  uint32_t segments_in_extra = 0;
};
ArenaStats arena();

// **The turn budget: how much of the app's own code a turn is worth before the kernel takes it back** (0.90.0, a
// setting since 0.174.7). The count hook of the interpreter counts in blocks of two thousand instructions and, when a
// turn reaches the budget, the app yields to the kernel —it is **a slice and not a kill**— so the console, the
// alarms, the button, the glass and the radio get their turn between slices (docs/20, docs/75).
//
// **Why it can be changed at all**: the budget is the latency of the system. A turn of the app that runs to its end
// is a turn in which a finger on the glass and a key of the board are not read, and the number that decides it is a
// decision about this board and not about the code —a person at the prompt changes it with `cfg turn <n>`—. It is
// **counted in blocks of `kHookInstructions`** (two thousand), so a value between two blocks is the upper one: the
// hook only looks at its counter every block.
uint32_t turn_budget();
// What this build ships with, so `cfg turn` can tell both numbers apart.
uint32_t turn_budget_default();
// False when the number is outside what a slice may be —one block at the least, or nothing would ever be cut, and
// `turn_budget_max()` at the most, or the loop would be the app's and not the kernel's— and then nothing changes.
uint32_t turn_budget_min();
uint32_t turn_budget_max();
bool set_turn_budget(uint32_t instructions);

// **The blink of the cursor, which belongs to the person and not to this file** (0.189.34, the owner: *«Create a new cfg option
// called "cursor delay" Lengthen the blink of the cursor to 850milis. This value is common to all the cursors of the
// system»*): every caret of this system —the box of one line, the box of several taken by the finger or by the dial, the
// terminal of the shell while the band is down and the note of the time clock— blinks with **this** number of
// milliseconds, and it is one number so that two cursors on one glass cannot turn at two speeds (docs/30, docs/90).
//
// It is set by the boot from what `cfg cursor delay` wrote and not by an app: a page that changed it would change the
// cursor of every other page. Eight hundred and fifty is what the system ships with, and it is slower than the seven
// hundred it had because a pass of the block on this glass costs a hundred and twenty milliseconds and a cursor that turns
// before a person has read where it is, is ink spent by nobody (docs/50, docs/92).
int64_t caret_blink_ms();
int64_t caret_blink_default_ms();
// False when the number is outside what a blink may be, and then nothing changes.
int64_t caret_blink_min_ms();
int64_t caret_blink_max_ms();
bool set_caret_blink_ms(int64_t ms);

}  // namespace luabind

#endif  // LUNOK_LUABIND_LUABIND_H
