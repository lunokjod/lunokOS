// Apps are not kept in a list. /apps is walked when someone asks, and one
// manifest is in memory at a time, so there is no limit on how many apps there
// may be. See docs/40.
#ifndef LUNOK_KERNEL_APPS_H
#define LUNOK_KERNEL_APPS_H

#include <stddef.h>
#include <stdint.h>

#include "kernel/vfs.h"

namespace kernel {
namespace apps {

struct Entry {
  // **The id is the name the door presents** (0.88.20): `squares` for the app of the flash and **`*squares`** for the
  // copy of the card (0.164.0), which is the mark of a redirect, so it has room for the mark on top of the longest
  // folder the disks carry.
  char id[40];
  // **The name a person reads, and for a redirect the word of its unit at the end**: `Editor-SD` is the card's copy
  // and `Editor-Littlefs` the flash's, which is the unit the redirect resolves to (0.164.0, docs/40, docs/70).
  char title[48];
  char version[16];
  char entry_file[48];
  // **The extensions this app handles** (0.120.0): one name or several, lowercase and without the dot. The
  // manifests of the apps of PaperOS wrote a list from the first day —`"opens": "txt md lua json"`, fifteen of
  // them in its Editor— and this system read a single one; now a manifest may say a list and every one of them
  // goes to the same handler (docs/40). An app that handles none is the same as before: it opens nothing.
  static const uint32_t kMaxOpens = 8;
  char opens[kMaxOpens][12];
  uint32_t opens_count;
  // **The switches the app wants when it is handed a file** (0.120.0): `opensArgs`, which PaperOS's Editor
  // writes as `-ro`. The system does not read them: it hands them to the app in `app.args.flags`, because only
  // the app knows what its own switches mean (docs/30, docs/40).
  char opens_arg[32];
  // **The picture the app wants on the glass before it starts** (0.114.0): a file inside the app, written in
  // the manifest as `"splash": "res/logo.png"`, which the system paints washed whole and in the middle with
  // the same call the moments use and takes away with the first page the app presents. It is decoration and
  // not a requirement: an app without one, or with a name that is not a picture, runs all the same (docs/40).
  char splash[48];
  // **The badge of the app** (0.120.0): `icon`, the picture a listing would paint next to the name —the app
  // folders of PaperOS carry an `icon.icn`—. There is no launcher on the glass yet, so this system reads it,
  // checks it as it checks the splash and says it in `apps info`; it paints nothing with it (docs/40).
  char icon[48];
  // **Who wrote the app and what it is** (0.120.0): forty-eight and forty-nine of the sixty-one apps of
  // `apps/` write these two and the system read neither. They are decoration —a manifest without them is still
  // an app— and `apps info` is where they are said (docs/40).
  char author[32];
  char description[160];

  // **The boards it runs on, with their name and not the chip's name** (1.0.5): `m5stack-atom`, `m5stack-atom-matrix`,
  // `m5stack-paper`, `lilygo-t5s3-epaper-pro`, `ttgo-t-koala` and `esp32dev`. Until 1.0.4 a manifest could say `esp32` and
  // that meant any board of the chip, and what that did was a card that said nothing: an app that only makes sense on a glass
  // and one that wants an LED said the same (the owner: *«"esp32" is too generic»*, docs/40). An app that declares no board runs
  // nowhere: the list is not optional.
  static const uint32_t kMaxBoards = 8;
  char boards[kMaxBoards][24];
  uint32_t board_count;
  // False when the list above does not name this board nor its family: the app is
  // still an app of the disk —`apps` lists it and says what it needs— but it is not
  // one this board can run (docs/40).
  bool works_here;
  // **What this app may touch** (1.0.0): the `permissions` of its manifest, joined with commas —`sys,ui`— because
  // the machine is going to ask "is this one in it" for every table it builds, and the answer costs a word instead of a table
  // (docs/40, docs/75). **An app that names none gets no table at all**: it is a manifest that only writes Lua, and that is a
  // thing an app may be. **`admin` is a name of this list and not a yes or no key**.
  // **A hundred and ninety-two bytes, which is all this language has of tables**: the thirty-three names a manifest may ask for,
  // with the commas between them, are a hundred and sixty-six; a list of an app is three or four of them, and this is the
  // size that says "the whole system" without refusing the one manifest that would ask for it (docs/40, docs/75).
  static const uint32_t kMaxPermissionsBytes = 192;
  char permissions[kMaxPermissionsBytes];
  uint32_t permissions_count;
  // **Why this board cannot run it, in words a person reads** (1.0.0): empty while `tables_here`, and otherwise the table
  // it asked for and this build does not make (`needs the `a2dp` table and this build has none`). **A board that is not this
  // one has no line here**: that refusal has its own words at the door, with the board the app wants and the one this is, and
  // it is a different fact —an app of another board is still in the listing, and this one is not— (docs/40).
  char why_not[96];
  // **The name of what is missing, in one word** (1.0.5): the table (`a2dp`) or the piece of hardware (`net_wifi`) this build or this
  // board has not got, empty when nothing is missing. The listing has eighty columns and a sentence does not fit in them, so
  // the list says `[needs a2dp]` and `apps info` says the whole sentence that is in `why_not` (docs/40).
  char lacks[24];
  // **Whether this build can make every table it asks for** (1.0.0): false for an app that wants the `a2dp` of a band
  // without a source, the `lora` of a board with no radio, or a name this system does not know at all. Such an app is not
  // listed and `run` refuses it with the reason (docs/40).
  bool tables_here;
  // **The hardware it asks for and the permissions do not say** (1.0.5): `needs` is the list of capabilities of the board the app
  // really needs —`led`, `touch`, `battery`, `imu`, `env`, `net_wifi`, `lora`, `gps`— and, for the services that are not a
  // capability of the table, `bluetooth` and `a2dp`. **It is what makes the card say the flavour**: an app that asks for `a2dp` can only
  // run on the Bluedroid band, and the reason says it with that word instead of talking about a table (docs/40, docs/50).
  static const uint32_t kMaxNeeds = 8;
  char needs[kMaxNeeds][24];  // the width the list reader of this system writes

  uint32_t needs_count;
  // **Whether this board has every one of them** (1.0.5): false for the `a2dp` of a band without a source, the `led` of a board
  // whose light is the glass's, or the `net_wifi` of a board with no radio. The reason is in `why_not`, the same slot the tables
  // use, because a person reads one sentence and not four (docs/40).
  bool needs_here;
  // **What the app takes advantage of if it is there, and does not depend on** (1.0.10): `optional` is the hardware of `needs` that the page uses when the board
  // has it and lives without when it has not —the receiver of the map is the first one: without it the page opens at its own place and
  // the map is moved with a finger—. **It enters no verdict**: `runs_here` does not look at it, `needs_here` does not count it, and
  // the only thing it does is tell a person that the page works either way (docs/40).
  char optional[kMaxNeeds][24];
  uint32_t optional_count;
  // **An app that is a launcher of its own** (0.153.0): the manifest says `"launcher": true` and a launcher's grid does
  // not list it. It is still an app —`apps` shows it, `run` starts it, it opens the files it handles— and the system
  // does not guess it from a title or an id: the app says it (docs/30, docs/40).
  bool launcher;
  // **Which half of the door answered** (0.88.20): the same id may sit on both disks and the door presents them apart, so
  // the listing says which of the two it read (docs/40).
  bool on_card;
};

// True when the app says it runs on this board: because it names the board itself
// or the family the board belongs to. An app with no list runs nowhere. It is a
// function so that the kernel and the tests ask the question the same way (docs/40).
bool compatible(const Entry& entry, const char* board_id, const char* family);

// **Whether this board can run the app at all** (1.0.0, and with the hardware since 1.0.5): it names this board, **and**
// every table it asks for is one this build can make, **and** the board has the hardware it asks for. The three are kept
// apart in the entry —one is a fact about the boards the app was written for, the others about what this build and this board
// are— and this is the question the listing, the `run`, the opener, Moonlight and the `repo` ask, so that every one of them
// answers the same (docs/40).
bool runs_here(const Entry& entry);

// **Who cannot run an app, in a sentence** (1.0.5): empty while `runs_here`, and otherwise the one reason that matters —the
// board it wants, the table this build does not make, or the hardware this board has not got—. It is a function and not a field
// so that the four doors say the same words: the listing, `apps info`, Moonlight and the `repo` (docs/40).
const char* why_not(const Entry& entry);

// **The verdict on a row of the index, with no manifest** (1.0.6): `boards`, `needs` and `permissions` as the index of the repository
// writes them —with the commas in between—, and the answer is the system's: the board is there, every table exists in this build and every piece of
// hardware is on this board. It is what lets the shop and `repo` pick the apps of forty folders with **one** download
// and without forty manifests (docs/40, docs/41). False only when the three texts cannot be read.
bool verdict(const char* boards, const char* needs, const char* permissions_csv, char* why, size_t cap);

// **The verdict on a manifest that is not in `/apps`** (1.0.5): Moonlight reads the manifest of an app of the repository before it
// is installed, so the question is the same one the kernel asks for an app of the disk and the answer has to be the same too —and it
// is, because it goes through the same reader and the same three checks—. `text` is the whole file, already read, and `out` is what
// an app of the disk would be (docs/40, docs/41).
bool judge(const char* text, size_t len, const char* id, Entry& out);

// Return false to stop the walk.
typedef bool (*Visitor)(const Entry& entry, void* context);

// **The one door of the apps** (0.88.20): `/apps` is the virtual directory that puts the flash's `apps/` and the card's
// `apps/` together, and it is the only place the system looks —the listing, the `run` and the files of an app all go
// through it—. A name the flash has and the card also has is presented **once as `name` and once as `*name`** (0.164.0),
// so the two can be read and run apart, and what the door presents is what the system decides to present: a folder that
// is not an app is not in it, and a disk the system did not offer is never read (docs/40, docs/70).
extern const char kAppsDoor[];

// **Whether there is a card in the slot**: the mount says so and not a folder, because a card the system could not
// mount is not a place to look for anything in (docs/50, docs/70).
bool card_here();

// **The id of the door of an app, `name` or `*name`**: `/apps/<id>`, which the filesystem answers from the disk that
// has that app —the mark of a redirect is answered by the disk the plain copy is not on— (0.164.0, docs/40, docs/70).
bool root_of(const char* id, char* out, size_t cap);

// **What the door of the apps presents** (0.88.20): the kernel hands this to the VFS, which asks it for every name of
// `/apps` and lists only the ones it accepts. `disk` is the half of the door the name came from (`/littlefs/apps` or
// `/sd/apps`) and `name` is the folder on that disk: a folder that carries a `manifest.json` is an app there. An app that
// names another board is still presented —the listing says what it needs— because hiding it would leave a person with an
// app on their disk and no trace of it (docs/40, docs/70).
bool is_an_app(const char* disk, const char* name);

// Walks the door of the apps and loads one manifest at a time. When only_id is not null it stops
// after that app. Returns how many apps loaded correctly.
uint32_t for_each(const char* only_id, Visitor visitor, void* context);

// Normalises an extension the way a manifest writes it: "TXT", ".txt" and "txt"
// are the same thing. Writes at most cap bytes and returns false when there is
// nothing usable.
bool normalise_extension(const char* text, char* out, size_t cap);

// True when the app says it opens that extension (already normalised). An app
// that declares none opens nothing, which is not the same as opening everything
// (docs/40).
bool handles(const Entry& entry, const char* ext);

// The whole list of an app, written the way a manifest writes it —`"txt md lua"`—, which is what
// `app.info().opens` answers and what `apps info` shows. 96 B is the most it can be: eight names of
// eleven bytes and the seven spaces between them. Returns how many bytes it wrote.
size_t opens_text(const Entry& entry, char* out, size_t cap);

// The extension of a path, normalised. False when the name has none.
bool extension_of(const char* path, char* out, size_t cap);

// Reads the manifest of one app. False when it is not an app of this build: no
// title, no entry, an entry file that is not there, no `boards` list, or a list
// that does not name this board. A caller that does not need the answer can use
// `for_each`, which walks the directory and skips those (docs/40).
bool read(const char* id, Entry& out);

// **The door as the interpreter sees it** (0.153.0): the list `apps.list()` draws and the wish `app.run` makes. It is
// installed once, at boot, and it lives here because the door is what knows what an app is: the walk merges the two
// disks, skips a folder that is not an app and reads the manifest, and a launcher doing that from Lua would be a second
// reader of the same file (docs/30, docs/40).
void install_apps_ops();

// The first app (in directory order) that declares "opens" for ext. When more
// than one does, matches says how many; the caller decides what to say.
bool find_for_extension(const char* ext, Entry& out, uint32_t& matches);

// **The views of the app in front, on top of its first one** (0.163.0): an app that shows a detail over the page it
// came from says so with `app.view_push()` and gives it back with `app.view_pop()`, and this is the number the system
// reads when a finger asks to go back —zero means the app is on its only page, which is the page a pinch closes—.
// **The counter lives here and not in the app** because a pinch means the same wish everywhere and an app that had to
// keep the number itself is an app that can get it wrong (docs/30, docs/46). It starts at zero with every app and it
// goes back to zero when one leaves (docs/30).
uint8_t views();
uint8_t view_push();
uint8_t view_pop();
void reset_views();

// **An app leaves, and only the app** (0.189.157, the owner: *«Allow uninstalling it (erasing it)»*): the folder of the app on the
// disk it came from goes with everything inside it, and **what the app had left in the system goes with it**: the alarms it
// armed —an alarm of an app that is no longer there would wake the board for nothing— and its session blocks, in the memory and on
// the disk. **Its settings and its data stay** (`/cfg/<id>` and `/data/<id>`): those are what a person wrote and not
// the app, and erasing somebody's notes because they removed an app is a decision that is not taken for them (docs/30, docs/40, docs/70).
// The three numbers say what went, and the disk says where it was. It is the one road: the prompt's `apps remove` and the
// `admin.uninstall` of an app both come here (docs/30).
struct Removing {
  vfs::Dropped gone;         // the files and the folders of the app
  uint32_t alarms = 0;       // the alarms it had armed
  // **The account, with both halves and not the sum** (0.189.164): a session that is in the memory and on the disk is **one**
  // session in two places, and adding them said "6" when there were three —the prompt and an app's card said it that way—. They are
  // the two numbers `session::forget` already gives and the log already wrote (docs/30, docs/75).
  uint32_t session_blocks = 0;  // the blocks of the memory
  uint32_t session_files = 0;   // the files of `/session/<id>`
  uint32_t session_bytes = 0;   // what there was in the memory (the files of the disk are not counted: docs/75)
  char disk[48] = {0};       // where it was, with the disk's name and not the door's
  // **Why it could not be done, when it could not be done**: a folder that is not there and a folder that is there but is not an app are
  // two different errors and the prompt says them with two sentences (docs/40). The Lua door makes only one of them, because a page
  // that asks about a name knows whether the name was its own or not.
  enum class Missing { kNone, kNotThere, kNoManifest, kNotDropped };
  Missing missing = Missing::kNone;
};
bool remove(const char* id, Removing& out);

// **The list of apps has a number, and it goes up when the list changes** (0.189.23): `repo install <id>` and `apps remove <id>` are
// the two moments in which the set of apps changes with the board on, and the one that draws that list is the app `cfg home`
// names. The number is what lets a page know that its view is from a set of before (docs/30, docs/40).
uint32_t generation();

// **A change, waiting for the turn that says it**: both commands run where the app's coroutine may be anywhere, and
// a hook is called **between two turns** and nowhere else —like `on_alarm`, docs/40—, so the change is left here and the kernel's
// loop delivers it. **Only the number and the verb are kept** because whoever receives it does not look at which one: it asks the whole
// list to the door again, and what it wants to know is that there is a new one. The `id` is said by the log at the moment of the change
// (`the list changed (install squares), generation 3`) and is not kept: they are forty bytes of DRAM the board has not got
// (docs/30, docs/75).
//
// Says that the list has changed: the number goes up and the change waits for `take_the_change`.
void note_a_change(const char* what, const char* id);

// The change that is waiting: the number of the list and whether the verb was `install`. `false` when there is none.
bool take_the_change(uint32_t& generation, bool& installed);
}  // namespace apps
}  // namespace kernel

#endif  // LUNOK_KERNEL_APPS_H
