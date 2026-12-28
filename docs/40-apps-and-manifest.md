# 40 · Apps and manifest

## What an app is

A directory with a `manifest.json` and the Lua code. Nothing else. There are no packages, no
compilation, no binaries: if the directory is in place, the app exists.

```
apps/
  clock/
    manifest.json
    clock.lua
```

**An app is a single Lua file.** There is no `require` and there are no modules: the `package`
library is not opened in the interpreter (docs/20), so an app that wants shared code has to keep it
in the same file.

The app's **identifier** is the directory name, and the system stores it in **32 B**: a longer name
is cut and the rest of the system no longer reaches it. The convention is `[a-z0-9_-]` (what all
the ones in the repository use), and it is not validated at scan time: a directory with a strange
name is an app with a strange name.

## Where apps are looked for

Since 0.88.20 apps are looked for **in a single place: the `/apps` door**, which is the two disks in
a single virtual folder —`littlefs/apps` from the flash and `sd/apps` from the card together—. There
is no other path: the listing, `run` and an app's own files (`/res/`) all go through it, and never
through a unit's real directory. The order is flash first and card after.

**A name that both disks have is presented twice.** `<id>` is the flash copy and **`*<id>`** the card
one —**the asterisk is the mark of a redirected app**—, so both can be read and run separately:
`run editor` runs the app from the flash and `run *editor` the one from the card, and each one's `res/`
comes from its own disk. That is what makes installing an app that already ships in the firmware an
update that can be compared with the original instead of a blind replacement, and what makes pulling
the card erase the marked name and leave the flash one. An id that exists on only one of the two
disks is found just the same, without a mark.

**The mark and the unit are two things and each one lives in its place** (0.164.0): **the asterisk
goes before the id** —`*editor`— and **the unit word goes at the end of the name** —`Editor-SD`, or
`Editor-Littlefs` if the copy were the flash one—. The two are used for different things: **the id is
a path** —`/apps/*editor/res/icon.png` has to exist, or the launcher cannot draw that cell's
picture— and the name is what **a person reads** in the launcher grid and in the system bar. Before
this the suffix went on the id (`editor-SD`) and the picture's path was that of a folder no disk has:
the launcher said `editor-SD has no picture` and the cell came out with the placeholder letter (found
in the emulator on 8/11). The system resolves the mark with the same question the listing asks —which
copy is the one that is **not** the plain one—, so the name and the path can never contradict each
other.

**The card is only walked if it is there** (0.87.1): the question is at the mount of `/sd` and not at
a folder, so a board without a card —or with one the system could not mount— pays no round trip for
the void and the listing cannot show a disk that is not there. **And the listing says which disk each
app from the card comes from** (`[card]` next to the title): the same id can be on both, and whoever
tries a version has to be able to read which of the two is being shown. An app that is not found
says **where it was looked for**, which is the door:

```
lunok> run edit
no such app: edit
  apps are in /apps, and there is no card in the slot
```

**What the door presents is decided by the system.** The virtual folder does not know what an app
is, and the kernel gives it a presenter at boot (`vfs::set_apps_presenter`, with `apps::is_an_app`):
what it refuses **does not reach the listing**, and since the door is the only entry point, it does
not reach a `run` or an opener's search either. Today the rule is **"the folder carries a
`manifest.json`"**: a folder that does not carry one is not an app and is not seen anywhere, and one
that carries it but names another board **does** show up, with the `[needs …]` that says what it
needs —hiding it would leave a person with an app on the disk and no trace of it—. The policy is
here and not on the disk: an app the system does not want to show must not be listable by any other
path.

An app's path is what **`apps::root_of()`** says, and it is **always the door**: `/apps/<id>`,
whether the app is from the flash (`/apps/squares`) or from the card (`/apps/*squares`). What answers
behind it is resolved by the VFS, and the disk that answered is said with `Entry::on_card` —the
`[card]` of the listing— and not with a path, because the whole `/littlefs` is the system disk and
does not belong to an app (docs/70). The whole **disks**, `/littlefs/apps` and `/sd/apps`, only
appear in the `repo install` message, which says where it left the files.

**`repo install <app> [owner/repo]`** downloads the app's whole directory —the manifest, the code and
whatever it carries in `res/`, folders included— to the disk the person chose with `cfg`: the card
with `auto` when it is there, the flash when it is not. Every file is a download from the radio queue
and the listing of GitHub's contents API is what says which files each folder has and where to
download them from (docs/30, docs/70, docs/75).

**`apps remove <id>` erases the app** (0.89.0, and since 0.189.157 it also takes away what the app
left armed), and the name is the one that appears in the listing: `editor` for the flash copy and
`*editor` for the card one, so one of the two copies goes and the other stays —and when the flash one
is gone, the card one loses the suffix—. **Three things** go: the app's folder, **the alarms it may
have left in the system queue** and **its session cache** (the memory blocks and the files of
`/session/<id>`). The first belongs to the app; the second is an alarm that would wake the board for a
page that is no longer there; and the third is a copy of what the app already knew how to do again
(docs/30, docs/60, docs/70). **What stays** is what it left in `/data/<id>` and in `/cfg/<id>`: that
is a person's past and not the app's, and whoever wants to erase it has to name that path. A folder
in `/apps` that does not carry a `manifest.json` **is not an app** and cannot be erased by writing its
name, and the order says the disk and everything it has returned:

```
lunok> apps remove squares
apps: squares removed from /littlefs/apps/squares, 2 files, 1 folder, 4028 bytes, 1 alarm(s), 0 session block(s)
```

**The same erase, from a page** (0.189.157): `admin.uninstall(id)` is the door that does exactly this
from Lua, and it returns the four numbers to the app that calls it —files, bytes, alarms and session
blocks—, which is what the apps page shows before and after asking about it (docs/30). An app **can
not erase itself** while it runs, and the door refuses it.

**And the manifest is what makes an installation an app** (0.200.9): `repo install` downloads the
repository's folder whole —minus `res/shots`, which is a portrait and not code, and `res/decks` of Card Kingdom, whose decks live on the SD card (docs/41)—, puts it in a working
folder, and **only takes the app's name if there is a `manifest.json`**, if no file has failed and if
the rename passes; if the last step falls, the previous folder comes back from the `.old`. The store
has no chain of its own: `admin.install(id)` is the same one (docs/30, docs/41, docs/70).

**`apps info <id>` reads the manifest of an app that is already there** (0.120.0), key by key, with
the same sheet that `repo info` produces for one from the repository:

```
lunok> apps info editor
app: Editor (/apps/editor)
  title       Editor
  version     0.1.0
  author      @lunokjod
  entry       editor.lua
  opens       txt md lua json csv ini cfg log
  opensArgs   -ro
  boards      esp32
  icon        --
  description A graphical text editor on the glass, with the menu bar of the
              system: File opens, saves, saves as and closes a page, and View
              turns it read-only and turns word wrap on and off, the two of them
              with a tick in the menu. A long file carries a scroll bar on the
              right of the box, and the gesture that moves it is the app's to
              register.
```

What the manifest does not say comes out with a long dash and is not hidden, and a name the door does
not have is `no such app: <id>` and not an empty sheet.

## The manifest

```json
{
  "title": "Clock",
  "author": "@lunokjod",
  "version": "0.1.11",
  "entry": "clock.lua",
  "boards": ["m5stack-atom", "m5stack-atom-matrix", "m5stack-paper", "lilygo-t5s3-epaper-pro", "ttgo-t-koala", "esp32dev"],
  "permissions": ["alarm", "app", "console", "fs", "hand", "sys", "tick", "time", "touch", "ui"],
  "icon": "res/icon.png",
  "description": "The hour, kept by an alarm."
}
```

What the code reads today, with the size that fits:

| Field | Type | Required | Size | What it is |
|---|---|---|---|---|
| `title` | string | **Yes** | 47 B | Name shown |
| `entry` | string | **Yes** | 47 B | Lua entry file, relative to the app's directory |
| `boards` | table of strings | **Yes** | 8 names of 23 B | The boards where the app runs, **by name only** (`m5stack-paper`, `m5-timer-camera-f`…): the `esp32` family is no longer a value (1.0.5) |
| `permissions` | table of strings | **Yes** (1.0.0) | 192 B, names of 23 B | **What the app may touch** (`sys`, `ui`, `fs`, `a2dp`…, and `admin`): the Lua machine is built with these tables and no others, and one that is not there is not a table that refuses a call, it is `nil`. An app that declares none has none. A manifest that asks for a table this board cannot make **is not an app from here**: it does not appear in the list and `run` says which one it lacks (see the section below) |
| `version` | string | No | 15 B | The app's version, as `x.y.z` **and it goes up every time the app changes** (0.186.0): the same X/Y/Z rule of the system inside the app, and the commit that touches one of its files raises the number. `tools/check_version.py` refuses it if that is not the case (docs/45, docs/80) |
| `author` | string | No | 31 B | Who wrote it (0.120.0) |
| `description` | string | No | 159 B | What the app is; two lines with `\n` if needed (0.120.0) |
| `opens` | string | No | 8 extensions of 11 B | The extensions this app knows how to open, separated by spaces (0.120.0) |
| `opensArgs` | string | No | 31 B | The switches the app wants when it is given a file; it starts with `-` (0.120.0) |
| `icon` | string | **Yes** (0.170.1) | 47 B | The app's picture for a listing, relative to the app's directory (0.120.0). **Since 0.153.0 it is drawn**: the `home_eink` launcher puts it on its grid with `apps.list()` and `canvas:image` (docs/30). **Every app of this project carries one** —see the rule below— |
| `splash` | string | No | 47 B | The picture the system draws before starting the app, relative to the app's directory |
| `admin` | — | — | — | **The app is an administrator one, and since 1.0.0 it is not a field of its own**: `admin` is **one more name in `permissions`**. The `"admin": true` key of earlier versions is ignored as unknown, and an app that carries it without the name in the list **does not have the table**. The table is the pack of calls that change the system and not the page (docs/30), and the ones that ask for it today are `device_lock` (the lock, which with `admin.LockScreen(true)` takes the system bar away), `appinfo`, `files`, `moonlight`, `settings`, `wifi`, `bluetooth`, `gps`, `cameras` and `camera_on_demand` —the ones that open a firewall or touch another app— (docs/30, docs/40 § permissions, docs/45) |
| `launcher` | boolean | No | — | **The app is a launcher** (0.153.0): `true` means another launcher's grid does not list it. It is still an app —`apps` shows it, `run` starts it and it opens what it knows how to open—, and the system does not guess it from the title or the id: the app says it. A value that is neither `true` nor `false` is left out with a log line and is not guessed. **Since 0.163.0 it is also the page a pinch does not close**: the closing gesture belongs to the system and it asks here, because a board left with no page would have to be fetched with a cable (docs/30) |

`mem_kb` **still does not exist** and is ignored like any unknown field: the memory ceiling is the board's
(docs/75). **`permissions` does exist since 1.0.0** and it is the list the Lua machine is made with (see the
section below): what began as a lone signal —`admin`, in 0.189.99— is now **one more name in that list**, and
the boolean key of earlier versions remains as text nobody reads. What it is **not**: a way to ask the system
whether one may —there is no call that says "I am an administrator"—, and it cannot be changed at runtime: the
tables are made or not made before the app runs a single line (docs/30, docs/45).

**The five fields of 0.120.0 come from the PaperOS apps** (`data/app/*/manifest.json` of the sibling
project, twenty-four apps): all of them write `author` and `description`, twenty-three write `icon`,
four write `opens` with a **list** of extensions and one writes `opensArgs`. This system read one and a
half of them —an `opens` with a single name— and the rest was text on the disk that reached nowhere. Now
all five are read, and the ones the app may see it receives at `app.info()` and at `app.args` (docs/30).

Validation rules, all with a clear error and the field name:

- If a required field is missing, or is empty, the app **does not load** and the reason comes out by the console.
- `entry` has to exist and cannot leave the app's directory (no `..` and no absolute paths). It is
  checked at scan time, not at `run`: an app that cannot be opened **does not appear in `apps`**, and the log
  says `[W][APPS] <id> has no entry file (<path>)`. An app listed that then does not start would be a lie.
- **Every name in `boards` is a board and nothing else** (1.0.5, the owner: *""esp32" is too generic"*): `m5stack-atom`,
  `m5stack-atom-matrix`, `m5stack-paper`, `lilygo-t5s3-epaper-pro`, `ttgo-t-koala`, `esp32dev`, since 1.0.20
  **`m5-timer-camera-f`** (the TimerCamera-F, the first board with a camera: no screen, no keys and a single light, docs/50)
  and, since 26/12/2026, **`android-device`** (the phone: the seventh model of the emulator, the only board that is a
  launcher and that reads the notifications of a phone, docs/85; the two apps that are only of a phone name it). Up to 1.0.4 a
  manifest could name the family (`esp32`) and it meant any board of the chip, and what that did was make an app that
  only makes sense on a screen and one that wants an LED say the same thing. An app that runs on every board of the chip
  names the seven, and the detail of what it **needs** is said by `permissions` and `needs` (see further down). The **build** does not
  accept the family: `tools/check_permissions.py` refuses the manifest that names it and says which names are valid
  (1.0.5). The kernel's reader and `make_disk.py`, however, still answer it, so an app **installed from outside** the
  build that says `esp32` keeps running on the boards of the chip instead of being left dead. The app runs if
  the current board appears there by its name. If it does not appear, **the app does not disappear**: `apps` lists it
  with what it needs (`[needs m5stack-atom-matrix]`), `run` refuses it **before making any VM** and says both
  things in one line (`elsewhere runs on m5stack-core2 and this board is m5stack-atom`), and it cannot be
  the handler of any extension (a handler that cannot start opens nothing). An empty list, or one that is
  missing, is another thing: **it is not an app** on any board.
- **A list of more than eight names is refused whole, and it says why** (0.88.11): the system keeps
  eight (the `boards` row of the table), and a list with one name left out would say that the app
  runs where it does not run. What **does not** happen is the line saying what it is not: when the manifest
  names nine, the log says `apps: <id> names 9 boards and this system carries 8` — and not "does not
  say which boards it runs on", which would be a lie about a file that does say it. The `repo info` sheet
  says the same in one line
  (`boards      9 in the manifest, more than this system carries`) instead of a dash.
- **The hardware the app needs, and the firmware flavour, are `needs`** (1.0.5): a list of the board's
  capabilities —`display`, `led`, `touch`, `battery`, `imu`, `env`, `net_wifi`, `lora`, `gps`— and of services that are not a table
  —`bluetooth` and **`a2dp`**, which is the flavour—. **And since 1.0.19 the three questions of the verdict are at the door of `run`**
  (the owner: *"since the manifest gives the list of capabilities, the apps do not need to ask whether there is a screen or not"*): a page that
  asks for the screen on a board of lights is refused **before making any VM** with the sentence of the missing piece
  (`tetris needs display and this board has not got it`), and the same holds for an emulator app started with `--run`. What
  the `needs` guarantee **is not asked inside the app**: forty pages carried an `if not sys.caps().display then … return`
  that said what the manifest already said, and it has been removed. The system checks them against the HAL, and **what is missing is said with
  its own word**: an A2DP app on a band without the sound source does not start with
  `needs the a2dp table and this build has none`, but with
  `needs the A2DP source, which only the m5-atom-lite-bluedroid-idf band carries` — which is the only
  thing that tells a person what to flash on the board. A `needs` that is not a capability of this system is
  treated as what it is: `asks for hardware this system does not know`. **The list is not inherited from anything**: the
  manifest sets it, and only for what makes the app useless —an app that asks for the `touch` table also goes with the keys, and `settings`
  and `shell` have to run on the ATOM— (docs/30, docs/50).
- **And the three of the camera** (1.1.0, docs/47): `camera` is a capability of the HAL table like the GPS —a board with a sensor—, and
  `net_web` and `net_mdns` are **what the build knows how to do with the network** (listen and announce itself). They are not hardware and they are not a
  `kCap*`: what answers them is the Lua table behind them (`web`, `mdns`), so an app that asks for `web` on a
  band that does not compile it does not start, with `needs the web server, which this band does not carry (LUNOK_WEB)`. The permissions
  `camera`, `web` and `mdns` are those of these three tables (`TABLE_NEEDS` ties them: `camera→camera`, `web→net_web`,
  `mdns→net_mdns`). **`sensors` is not there, and that is a correction** (1.1.35, the owner: *"what has the energy app to do with the env
  sensors?"*): the table is **all** the measurement points of the board —the volts and amps of the cell, those of the charger, those of
  the air— and asking for it is a question and not a promise, so an app that reads the electrical ones runs on a board that
  only has those. The `env` capability is the thermistor and the barometer and it is asked for by whoever wants the number (`env.read`, like `meteo`), and
  the rule of the other side —a requested hardware has to have its table— is the one that ties it. Up to 1.1.34 this line
  said `sensors → env`, and what it did was make `energy` ask for a sensor it does not use and end up refused on five of the six
  boards, the T5S3 included.
- **And what it uses if it is there is not called `needs` but `optional`** (1.0.10): a list of the same kind that **decides nothing about
  the board**: `runs_here` does not look at it, `needs_here` does not count it and the sheet says it apart from what the page asks for,
  because what a person has to know is that the app goes the same without it. The first that carries it is `map`, which uses the receiver
  if the board has one and, if not, opens at Plaça de Catalunya and lets itself be moved with the finger (the owner: *"The app can use
  GPS, but it is optional"*). **And it does decide the verdict of the table** (27/12/2026): a table whose hardware is in `optional` is not a
  reason to refuse the page —the table is simply not built, the app asks `sys.caps()` and takes the other path—, which is what lets
  `weather` name `gps` in `permissions` and still run on the five boards without a receiver. A name that is not of this system, or one
  that is already in `needs`, is refused: saying the same thing twice in two ways is a sheet that cannot be read (docs/40, docs/50).
- **`esp32dev` is a bare board and not a wildcard.** It carries no button, so an app
  that **needs** keys has to name them by name (`m5stack-atom`, `m5stack-paper`) and cannot
  say `esp32`: the manifest says where the app **runs**, and the whole family would include a board with
  nothing to press. An app that asks for the keys names the five boards that have them, one by one
  (`m5stack-atom`, `m5stack-atom-matrix`, `m5stack-paper`, `ttgo-t-koala` and `lilygo-t5s3-epaper-pro`;
  the TimerCamera has none that the system can read, docs/50).
- **The emulator is not a board and is not named, but it says which one it is.** `sys.board` on the emulator says the
  **model it has been told to be** —`--board m5stack-paper`, which is mandatory—, and
  `sys.emulator` remains true (docs/85). Since it answers **one** name and not three, `boards` is compared on the
  PC exactly as on the board: an app of the model runs and one of another model is refused, saying the
  boards it wants and which one this is. No manifest has to say `emulator`, which is not a board; if somebody
  puts it there, it is found nowhere and the test that reviews the repository watches it.
- **The repository publishes `apps/index.txt`, and a tool generates it** (1.0.6): one line per app —`id`, title, version, `boards`, `needs`,
  `permissions`, with a tab between them— so that a shop can say which of forty apps run on a board with **one** download and without
  forty manifests. It is `tools/gen_index.py`, it is written from the manifests themselves, and the build checks it like the permissions:
  an index that is not the one the manifests make is a shop that lies about every app it lists (docs/41, docs/80).
- **`apps` lists every app, and the ones that do not run there say so** (1.0.5, the owner: *"The apps command has to show all the
  apps, but marking the unsupported ones and the count of number of executions like now"*): up to 1.0.4 an app that asked for
  a table or a hardware this build does not make **did not appear** —and left an app on a person's disk with no trace—;
  now it is there, with its `[needs ...]` in amber and the usage count when `cfg sort` asks for it. The long reason, in one sentence, is
  given by `apps info` and the shop's sheet, and it comes from the same function (`apps::why_not`) so that the three doors cannot
  give three answers (docs/30, docs/41).
- `opens` **is a list of extensions in one string** (0.120.0): `"txt"` and `"txt md lua json"` are the
  same field with one name or with eight, separated by spaces. Every name is accepted with a dot or without (`"epub"` and
  `".epub"` are the same) and it is compared **case-insensitively**. A word that is not an extension
  is dropped with a line that names it (`apps: <id> declares an opens that is not an extension (nope/xx)`),
  and a list of more than **eight** names keeps the first eight and says both numbers
  (`apps: <id> names 9 extensions and this system carries 8`): unlike `boards`, a list
  of extensions that does not fit **is not refused whole**, because an app that opens eight extensions out of fifteen
  is more useful than an app that opens none, and what does not happen is the log going silent. **A name of more
  than eleven bytes is not cut**: it is dropped with both numbers
  (`apps: <id> names an extension of 14 bytes and this system carries 11`), because an extension with
  its last letter lost would be a handler for a file nobody has.
- **`opensArgs` are the app's switches, and the system does not read them** (0.120.0): the value has to
  start with `-` (`"-ro"`), and it reaches the app exactly as written in `app.args.flags`, where only the app knows
  what it means. A value that does not start with `-` is dropped with a line
  (`apps: <id> has an opensArgs that is not a switch (ro)`), because giving an app any word
  as if it were a switch of its own is worse than giving it none. In the repository only
  `editor` uses it, and it opens the page read-only when the system gives it a file. **And only when the
  file is given by a door** (0.200.45): a page that **comes back** —from a park by an alarm window
  or from a sleep— carries the path it had but it is not the system opening a file for somebody, so
  it does not receive the manifest's switches; if it did, `editor` would come back read-only and the person
  would find the document he was writing closed to his pen (docs/30, docs/60).
- **`icon` is the app's picture for a listing, and it is checked like the `splash`** (0.120.0): the name has
  to stay inside the app's directory —an absolute path or one with `..` is dropped with a line— and nothing draws
  it yet, because the page that would list the apps on the screen does not exist; `apps info <id>` is where
  it is seen. When that page arrives, the picture is there and the manifest does not have to be touched (docs/90).
- `author` and `description` are decoration (0.120.0): nothing is refused if they are missing, and a text longer than
  its size is cut —31 B and 159 B—, which is what the table promises. `description` keeps the `\n`,
  because the descriptions of the PaperOS apps are two lines long and `apps info` shows them as they are.
- **`apps info <id>`** (0.120.0) is the sheet of an app that is already on the disk: the same one `repo info`
  shows for one from the repository, with one line per key and a long dash for what the manifest does not say.
- **`splash` is a picture from inside the app and nothing else** (0.114.0): the name has to stay inside the
  app's directory —an absolute path or one with `..` is dropped with a log line— because a
  manifest that points outside what it carries is a manifest that lies. A name that is there but is not
  a picture **is not refused here**: the app starts all the same and the log says why it has not been
  drawn, because the drawing is decoration and an app that does not start because of a picture is worse than an
  app without a picture. The picture is drawn with `splash` —the same call as the system's moments,
  a clean of the whole panel and in the middle— **just before the interpreter starts and after the page
  of the app is ready** (0.118.1: the view's `attach` cleans the screen when the previous page had drawn
  on it, and drawing before meant a picture nobody got to see), and
  the first page the app presents takes it away (docs/30, docs/50, docs/92 §33).
- **And since 0.151.17 the picture comes out before loading the app and before the Lua machine**, and not
  only before the interpreter: the start is done in two spans. The first is `find_app`, which only
  looks at the listing and reads the manifest —two copies of strings and nothing else—, and it is what says how the
  picture is called; the second is `read_source`, which is the one that costs (a 98 304 B block of the heap and the
  file read) and goes **after** `ui::attach()`, the `splash::show` and the bar's title.
  That way the screen shows the drawing while the app is read and while the machine is built, which is
  what is seen when an app takes a while. The order inside the first span is the usual one —`attach`, picture,
  title— because the `attach` cleans the screen (0.118.1); what has changed is that the bar's title
  no longer waits for the interpreter. If reading the app fails, the view and the bar are given back
  (`ui::give_back_the_glass()` and `bar::title("")`), because they already belonged to the app that does not arrive. An
  alarm window (`run_window`) does **not** draw any picture: it is not a start and it has no page of its own,
  and it uses `load_source`, which is the two spans together.
- **And whoever starts says whether it wants it** (0.179.33): `shell::start_app(id, splash)` has two ways and the card
  **is not guessed from the manifest**. The **boot of the house app does not draw it** —the screen already has the
  system's boot picture, and a second one is a clean and a card for something the person has just
  seen— and **the return to a launcher does**: when a Lua app ends, the page it came from arrives with its
  card, which is the moment it was drawn for (the owner: *"in launcher it should not show the splash
  after boot, we have the system splash. The home splash should be shown when closing a lua app and returning
  to home"*). The other starts —`run <id>`, an app that asks for another one, an alarm that raises it—
  draw it as always.
- **The launcher card is the project's recipe** (0.179.30, trimmed at 0.179.39): `home_eink` carries
  `res/splash.png`, **189 × 425 and 5 115 B**, composed with `tools/app_splash.py` from the icon's **master**
  —`--icon apps/home_eink/res/icon-source.png --title Home --foot lunokOS`—, which is 448 × 448 and
  goes down to 232 instead of enlarging the 94 one: the card comes out finer **and weighs less** than composed from the
  small one (11 824 B). It is **a card and not a page**: the system centres it over the paper, so
  **93 005 pixels** to decode and not the 518 400 of a whole-screen picture, and **5.5 KB** of disk and not
  the **246 240 B** of a screen plane (`res/splash.e4`), which would be the only thing faster to draw and the
  slowest to read. A launcher that is the whole disk cannot pay for the plane: the card is the one that is
  read at once, and it is also the only one of the two that survives a turn of the page.
  **And since 0.179.39 the tool writes the drawing and nothing else**: the composition is trimmed to what is drawn —**2
  pixels** of margin since 1.0.14, which used to be twelve—, so the card went from 420 × 520 and 6 906 B to
  209 × 445 and 5 585 B (**−57 % of pixels**), the reader's from 420 × 520 and 6 876 B to **203 × 431 and 6 132 B**, and with the
  margin of two the launcher's goes back down to **189 × 425 and 5 115 B**.
- **And the one of the faces exists since 0.179.51**: `fonts` reads the whole directory of `/fonts` and opens one face of
  each format, so **a start of it is disk files** and the card is what is on the screen while
  they go by —`--icon apps/fonts/res/icon-source.png --title Fonts --foot lunokOS`, **189 × 427 and 5 184 B**, the same
  recipe of the 448 master and not of the 94 icon— (docs/50).
- **A splash picture is the drawing and nothing else** (0.179.39): the system takes **the page background from its margin**
  (if more than half of the outer ring is dark, the page is ink; if not, paper) and **discards the uniform air** that
  surrounds the drawing, which is what stays in the middle of the screen. So a picture does not have to have white edges nor be
  the size of the display: the smaller it is, the fewer bytes are uploaded, the fewer pixels are decoded and the less surface the
  panel moves. `tools/app_splash.py` trims the card to what is drawn with **2 pixels** of margin (docs/50).
  **And the margin was twelve until 1.0.14** (the owner: *"the image has to be as small as possible and without edges. splash already
  centres the image and picks the background colour automatically. Do not waste space on white background"*): with the system
  trimming the uniform air and drawing the page in the colour of the edge, the ten extra pixels on each side were only
  bytes to upload and to decode, so **the eleven cards** were redone with two —from 209 × 445 to 189 × 425 the
  launcher's, from 256 × 471 to 234 × 450 those of picross and sudoku, and 18 107 B to 7 562 B the sudoku's—. The margin is not
  zero because the edge ring is what `background_of` reads to pick the page's colour.
## The permissions: what an app may touch (1.0.0)

Up to 0.200.80 the Lua machine was made whole for everybody: **thirty-three tables** —`sys`, `ui`, `fs`,
`bt`, `json`, `http`…— built before the app's first line, whether the page used one of them or
not. Measured on the emulator: **27 206 B** of system tables on top of the **14 461 B** of the Lua library.
On a board with 181 KB of heap where an app and the A2DP source do not fit together, that is the difference between a
page and a `not enough memory` (docs/75).

Since this version **the app says what it reaches**:

```json
"permissions": ["console", "fs", "sys", "ui"]
```

And the machine is made with those and nothing else. Three things this means, and they are not the same:

- **A permission that is not declared does not exist.** It is not a table that answers `E_UNSUPPORTED`: it is `nil`, and a
  page can ask `if a2dp ~= nil then`.
- **An app that declares nothing has no table.** It is not an oversight the system patches up: it is an app that only
  writes Lua, and there are some —a calculator that only makes calls of the library needs nothing more—. The
  `tools/check_permissions.py` is what says whether the manifest has forgotten a permission the code uses.
- **A permission this band cannot make is an app that does not run here.** `a2dp` is only there where the chip has a
  sound source, `lora` where there is a radio, `hand` and `gps` where the service is; and a name this system does not know
  is not invented either. That app **does not appear in the list** —neither in `apps` nor in the launcher grid— and `run`
  refuses it with the reason (`elise needs the a2dp table and this build has none`). **Unless the hardware of that table is
  in `optional`** (27/12/2026): then the table is not built and the app runs all the same, which is what `weather` does
  with `gps`. It is not the same case as an app
  from another board, which is listed with its warning: there there is something a person can do the day they
  flash that band, and here there is nothing to do.

**`admin` is not a yes-or-no key and it has no path of its own**: it is one more permission in the list. What it does is what
any other does —the `admin` table is there or it is not, before the app runs a line, and it cannot be asked at
runtime—, and what it gives are the calls that change **the system** and not the page: the lock and the system card,
erasing an app's cache or a whole app, and installing one (docs/30, docs/45). Up to 0.200.80
it was asked for with `"admin": true`; the manifests of this repository no longer carry it and the unknown field is ignored.

**And since 1.0.18 it is also what turns the killswitches** (the owner: *"the buttons of the Wifi, Bluetooth and GPS
drop-down panel are killswitch. Admin apps can also turn the killswitch on and off. Apps without admin
can only query whether they have permission and whether the system lets any request through according to the killswitch state"*):
`cfg.bt(on)`, `cfg.wifi(on)`, `cfg.gps(on)`, `gps.on()` and `gps.off()` answer `E_PERM` to a page that does not carry
`admin`, and reading their state is the usual permission (`cfg`, `gps`). The ones that carry it for this reason are
`bluetooth`, `wifi`, `gps` and `settings` —the three pages of the service and the system panel—, and `btkbd` and `bthid`,
which used to turn Bluetooth on by themselves so they could type, today only ask for the service and say which key is missing
(docs/30, docs/50).

The names that can be asked for are those of the tables the prologue builds:

`Promise`, `admin`, `alarm`, `app`, `apps`, `a2dp`, `bt`, `button`, `cfg`, `console`, `crypto`, `env`, `epub`,
`fs`, `gps`, `hand`, `http`, `imu`, `json`, `led`, `lora`, `net`, `power`, `qr`, `rle`, `sensors`, `serial`,
`sys`, `term`, `tick`, `time`, `touch`, `ui`.

A note that saves a while of diagnosis:

- **`sys` carries the session memory** (`sys.session`): the block it returns is a *userdata* and its metatable is
  made with `sys`, not with `fs`. It was born inside the `fs` block —it is from the same day— and an app that asked for `sys` and not
  `fs` found a userdata without `read` or `size`. The launcher was one of them, and the suite found it.

Who checks it:

| Tool | What it does |
|---|---|
| `tools/check_permissions.py` | Reads all the `.lua` of each app —without comments or strings—, extracts the permissions the code touches and refuses the manifest that does not say them, or that says one it does not touch. `--write` writes the answer to the manifests |
| `luabind::offers(name)` | The question without a machine: whether this band can make that table. It is the same one the prologue asks, and it is the one `apps` and `run` ask before any VM exists |
| `apps::runs_here(entry)` | Both things at once: that the app names this board and that all the tables it asks for are there |

- Unknown fields are ignored (so that more can be added in the future without breaking anything).
- If there is an `id` field, **it is ignored**: an app's identifier is always the name of its directory,
  and an `id` that says something else is neither checked nor used.

## The scan

There is no stored app registry and **there is no app limit**: when somebody asks for the list
(`apps`, `ls`, `run <id>`), `/sd/apps` and `/littlefs/apps` are read again, one directory at a
time. A new app is seen by the next request, without a reboot.

- The manifest is read with a **ceiling** (1 KB) and only the keys the system
  needs are extracted from it. No JSON tree is built: `75 · Memory budget` forbids it.
- A manifest that is missing, that is not JSON or that lacks `title`, `entry` or `boards` **discards that app and only
  that one**; the others are seen all the same, and the reason stays in the log.
- What `apps`, `ls`, `cat` and `run <id>` answer is what is on the disk at that moment.
- It is done when asked and not at boot: the boot time does not depend on how many apps there are.

## An app has to know where it runs

An app can end up running on a board it has never seen. What tells it so is `sys.board`, with **the
name the board has in `platformio.ini`** (`board = m5stack-atom`) or the board's own name in the
family when it changes what can be touched (`m5stack-atom-matrix`). On the PC, the name is the one of the board the
emulator has been given with `--board`, and `sys.emulator` is what says that the hardware underneath is fake. An app
that touches hardware looks at this before anything else and decides the path; it never assumes it is on the board where it was
written. The detail and the rules are in [`30 · Lua API`](30-lua-api.md#saber-on-sexecuta).

**And there are five boards that do not even have the tools to draw** (0.179.9, and the fifth since 1.0.20): on the two
ATOMs, on the DevKit ESP32, on the T-Koala and on the TimerCamera the build does not carry the page, the reader or the faces, and `ui`,
`canvas`, `keyboard`, `font` and `epub` do not exist next to the app (docs/30, docs/50). **What says so is the manifest and
not an `if` in the page** (1.0.19): an app that draws carries `needs: display` (and `touch` if it wants to touch it), and `run`
refuses it **before making any machine** with the line that says what it lacks
(`tetris needs display and this board has not got it`). Up to 1.0.18 forty apps carried an
`if not sys.caps().display then … return end` on the first line, which is what has been removed;
`sys.caps().display` still exists for an app that draws **conditionally** (docs/30).

**And `boards` is not only for `run`**: it is what decides **what each board's disk carries**. An environment's disk
is mounted by `tools/make_disk.py` with the apps whose manifest names **that board**, and
every folder on the disk is a link to `apps/` at the root. The repository's apps name the seven boards
(the six of the chip and the TimerCamera) or the ones that make sense for them, and one that names only one
does not reach the other boards' disk. The emulator and the tests are not a board and carry all of them (docs/70, docs/80).

## Extension handlers

A manifest can declare `opens`: the extensions the app knows how to open, written in a single string and
separated by spaces (0.120.0). `"epub"`, `".epub"` and `"EPUB"` are the same thing (the system
normalises it to lowercase and without a dot); a word that is not an extension is rejected at the log and the others
of the same list stay. The app opens a file when its extension is **any** of the names in the
list, and with which name it opened it, it knows at `app.args.ext`.

```
open <path>          → the file's extension picks the app
open <app> <path>    → the app is the one the order names
```

- The file has to exist and not be a directory: if not, the order says what happens and starts nothing.
- **The path is never cut silently.** The ceiling is **128 B**, the same as the file
  system, and a longer path does not even reach the check: the file system refuses it and
  the order says `no such file: <path>`. The selector keeps 128 B and, if some day another path
  asks it to open a path that does not fit, it says so with the bytes it has and the maximum it accepts instead of
  cutting it (from `open` this cannot be seen, because the refusal arrives earlier). A cut path
  would start the app with a file nobody asked for.
- A file without an extension is not opened: **there is no default handler**, and guessing it would be worse
  than saying so.
- If no app declares the extension: `no app opens .txt`.
- If **more than one** declares it, the system **asks**: it prints the numbered list and waits for a number.

  ```
  more than one app opens .txt:
    1) txt
    2) txt2
  which one? (1-2)
  ```

  - The number picks the app. **It is always asked**: no choice is remembered, because a saved
    answer hides the other app and there would be no way to reach it from the selector. Whoever wants a
    specific app names it, and so nothing is asked.
  - Anything else that is not a valid number cancels (`cancelled`) and starts nothing.
  - `open <app> <path>` always rules: it never asks.
  - The number is **the position in the list just seen**, not a stable identifier. The
    list comes out in **directory order**, not alphabetical: if an app is added, the numbers can
    change. That is why what always rules is `open <app> <path>`, which does not depend on any order.
- The app receives the file at `app.args` (`path`, `ext`, `source`) and knows who it is with `app.id`. If the manifest
declares `opensArgs`, the line of those switches reaches `app.args.flags`, and the system does not read it
(0.120.0, docs/30).
- The scan is not done at boot but when asked, and that is why a new app with its `opens` already
  works without a reboot.

When a file is to be opened (from the prompt with `open <path>`, or because another app asks for it):

| Handlers for the extension | What happens |
|---|---|
| None | Error: "no app knows how to open `.xyz`" |
| One | It opens directly |
| More than one | **It asks**: a numbered list on the console, every time it is asked |

The question is always asked and it is stored nowhere: a remembered choice would make the other app
unreachable from the selector. `open <app> <path>` is the way to go straight to an app.

The app that opens receives `app.args = { path = "/sd/llibres/un.txt", ext = "txt", source = "open" }`,
with the path **as written** (the one in the example is one the app can read: the card or a place
of its own). `source` is `"open"` when the prompt or another app opens it, and `"sleep"` when it comes back from a
sleep of somebody who was about to lose the work. The path is not translated for the app: `/res` means the `res/` **of
the app**, so `open res/x.txt` finds the app by the extension and then the app cannot read the
file, because the `/res` it sees is its own (docs/70).

## Lifecycle

All the functions are optional. If they exist, they are called in this order:

| Function | When |
|---|---|
| `on_load()` | After loading the entry and before opening anything |
| `on_open(args)` | When the app comes to hold the port (or receives a file) |
| `on_event(ev)` | When the system has something to tell it. **Today a single one** (0.189.23): `{kind = "apps", what = "install"|"remove", generation = n}`, the app list has changed under the page (further down, and docs/30) |
| `on_alarm(id, payload, meta)` | When one of its alarms is due |
| `on_button(kind, held_ms, key)` | When a key is pressed (docs/30) |
| `on_light()` | When a system moment ends and the light is the app's again, so that it draws it again if during the interruption it has changed its mind (docs/30) |
| `on_resize(width, height)` | When the app's view is another one: a rotation (`ui.rotation`), a `ui.resize`, **the whole screen or the return** (`ui.full_screen`, and the three touches that undo it, which the system does, 0.136.0) or a system change. The canvas is **new and blank** and the system does not know what goes there: drawing again is the app's job (docs/30, docs/46 D1, docs/50) |
| `on_pause()` | Before closing to make way for another app |
| `on_save()` | Just after `on_pause`; a good moment to write the state to the disk (`fs.data`) |
| `on_close()` | Last, before destroying the VM |

If an app does not declare `on_open`, the body of the entry is executed and nothing else: it is the short way to write
an app.

**What is called today (14/11)**: `on_alarm`, `on_event` (a single kind: the app list), `on_button`, `on_light`,
`on_resize`, `on_pause`, `on_save` and `on_close`. The three farewell ones are
called before closing an app, whether a `raise` closes it or the person takes it out with ESC or
`!!exit`. `on_load` and `on_open` do not exist yet. No hook may wait: they are called
between two turns of the kernel, with the app's coroutine suspended.

`on_event`, `console.on_data` and the direct reads (`console.read_line()`) are **mutually exclusive inside the
same app**: either the app is event-driven, or it receives the spans with `on_data`, or it reads by
itself. Doing everything at once makes it impossible to know who keeps the line.

## The apps brought over from the paper project (0.121.0)

The apps that come from the sibling project —`calculator` (0.121.0), `about` (0.122.0, with the list of
libraries at 0.124.0) and `timeclock` (0.125.0) until today— are brought over with **the whole screen and behaviour**
and with the original's numbers, and the whole procedure —what is read, how the icons and
the splash are brought over, the equivalence table and the traps— is in
[`45 · Porting an app from the paper`](45-porting-an-app-from-the-paper.md). The three things that have cost the most, and
that are worth having at hand here:

- **Font sizes are asked for in line pixels, not in steps.** The paper uses four
  sizes of its typeface —`small` **33 px**, `body` **43**, `title` **57** and `big` **82** of
  line, at `lib/gfx/fonts/fonts.h` over there— and here one step of the face is worth **eleven** line pixels with
  the disk's bold and **seven** with the flash table. Writing the step directly leaves the page at
  half size on the board (the calculator's case, 0.121.1): what is done is
  `scale_for(px)` → `math.floor(px / ui.line_height(1) + 0.5)`, and so the page is the same physical size
  on both bands (docs/30).
- **There is no `visible`: a screen is built and given back, not hidden.** An app with two screens
  —a cover and a detail— gives the control of the one leaving with `release()` and builds the other; the
  children go with the parent and `release()` does not compose what leaves, so no ghost is left
  underneath (docs/30, docs/90).
- **A `ui.label` does not wrap lines**: a text that does not fit ends up as `...`. An app that comes
  with paragraphs wraps them itself with `ui.text_width`, which is the same measurement the
  label draws with. **And the page belongs to the whole app**: the widgets draw inside their frame, so
  the air around it keeps whatever was on the screen —the boot drawing— if the app does not
  do a `ui.clear(15)` before building the page.

## The first game written here: Mines (0.190.76)

The owner: *"let's change subject: make a "Minesweeper" game"*. `apps/minesweeper` is a nine by nine field with ten mines, and the
whole game fits in seven hundred lines of Lua: a touch opens a cell, a long press puts a flag there (or the
band's switch, for whoever does not want to wait a second), and **touching a number that is already open opens what it is
missing** when the flags around are exactly the number —the *chord* of all minesweepers—. Whoever opens
all the cells that are not a mine wins, and the mines are all marked by themselves at that moment: a flag on a wrong
cell does **not** prevent winning, because a game that cannot be finished because a flag is in the wrong place is a
game a person stops playing.

**The first touch of a game is safe** (0.190.76): the mines are not on the field until a finger opens the first cell,
and then they are dealt outside that cell and the eight around it. It is the only way the first move does not
lose on a field where the person has not seen a single number yet; the price is that the field does not exist until the first touch, and
that is why the `save` also stores `placed` —a game saved before the first touch has no mines and must not have any—.

**The field is data and the switch is shape** (docs/45): the three tables of 81 characters —the mine, the open and the
flag—, plus `placed`, `over` and `won`, are in `fs.data('game.txt')`, which a game has to survive a power-off; the
`state` block of the 1024 bytes only keeps `flag=0|1`, which is what a touch means on this page. The file starts
with `9` and `10` —the field's size and the mines— and a file from another field is a new game and not a page with the wrong
numbers.

**It is drawn cell by cell and with a single `present`** (docs/30, docs/92): the board does not travel, so a touch
draws the cells that have changed (`dirty`, which is what `openCell` and `chord` return) in the quality that cleans and nothing more;
the whole page is drawn again when the shape changes (a new screen size, a "New"). The flag is five
rectangles and no drawing —the pole, the cloth in three steps and the foot—, and the numbers go with the face's grey ink,
which on paper is read the same as the black and leaves the black for the flag and the mines.

**Two things the Paper page taught and the code did not** (0.190.76, looking at the `--dump`):

- **A widget's child is placed inside the widget, and a child's `place` counts from its frame.** The word "Flag"
  was placed with the page's x and came out of the switch, where the widget trimmed it: on the page the
  dial was seen with its capsule and **without the word**, and the code was correct except for this number. It is what
  [docs/30](30-lua-api.md) says and what the page said.
- **The foot line is the page's whole width and not the board's**: a `ui.label` that does not fit ends with an
  ellipsis, and this game's foot is the only thing that explains what a touch does and what a long press does. With the board's
  width it was left as "Tap to open, hold a second to f…", which says nothing; with the page's width it fits whole.

**A game also has to be lookable without playing it** (docs/45): `run minesweeper keys` says the geometry that came out
of the `measure` —the cell, the board, the button and the switch— and `run minesweeper full` raises a freshly played field
—one mine every seven cells and everything that is not a mine open, which is the victory— to see the numbers, the flags and the
foot of a won game in a screenshot, which is how the cut foot was found.

**The icon is a drawn mine** (0.190.76): `res/icon-source.png` is the 448 × 448 drawing —the ball with the eight
points, the light and the ground— and `res/icon.png` comes out of it with `tools/make_icon.py` at 94 × 94, like the rest of the disk's
(1 289 B).

## The map: the OpenStreetMap tiles on the card (1.0.10)

The owner: *"Make an app that fetches the tiles from OpenStreetMap, I want a complete GPS app. The tiles are stored on the SD and if needed,
convert them to the most suitable format to load fast from the SD"*, and later he made it precise: *"when I said "I want a complete
GPS app" I meant navigation. The app can use GPS, but it is optional, by default, put the position at Plaça de Catalunya"*. `apps/map` is the
page of the world **for navigating**: a piece of map, the scale on the side, the person's mark with the heading, and up to four numbers
below —where you are, how you go, where you go and what is on the card—. **It is not the sky page**: that is `apps/gps`, which says the quality of the
position and the sky map (docs/30).

**Navigating is a double touch** (1.0.10): the point touched twice stays as the destination, the mark turns that way and the foot
says the distance in a straight line and the heading (`> 1.2 km NE`), and under twenty-five metres it says `you are there`. Another double touch
on the same destination takes it away. The distance is the great-circle one and the heading the loxodrome one —the usual ones, and not a
straight line in degrees that at home's latitude falls short—, and the map's line goes in dots because a whole line would be confused with a
street. **There are no road routes**: this is a heading and a distance, not a navigator that tells you where to turn, and the reason is that
routes are asked of a server and this page only asks for drawings (docs/30, docs/40).

**The receiver is optional, and the manifest says so** (1.0.10): `needs` is `display` and `optional` is `gps`. Without a receiver —or without a fix
yet— the page opens at the **Plaça de Catalunya in Barcelona** (41.387 °N, 2.170 °E, the place where the emulator walks), the foot says the
name of the place instead of the coordinates, and the heading and the distance are counted from the middle of the map, which is what the finger has left.

**The tile cache belongs to the system** (1.1.30, the owner: *"Turn the map into a UI widget, and the Map app uses it. That way
redrawing can be done in C++ faster"* and *"ALL MapUI widgets share the SD cache"*): the map is `ui.map`
(docs/30 § the map) and the drawing —the tiles and everything on top of them— is a C++ call (`kernel/mapview.cpp`). The tiles that
have been drawn stay **decoded** in a cache of thirty slots in memory that is not the heap, and the cache is **of all the maps of
all the apps**: what one page has read once, another does not read again. The card is only read for what is not there and
**what has been downloaded is never erased**. **The page puts neither a tile nor a session block in memory**: what is left to it is
asking `map:missing()` and downloading it.

**The map does not follow the finger, and the reason is the bus** (the owner: *"the drag is a mistake I had not thought that the eink panel and the touch panel
share a bus... put it disabled by default"*): the widget can move the paper on every frame and draw it with the fast pass (`du`),
and it was measured on the emulator —four passes of 267-349 ms in a 1.3 s drag—, but the **GT911 and the ink panel hang from the same
bus**: drawing while the finger walks is writing to the screen and asking the touch panel at the same time. So on the board the finger walks without anything being drawn
and **the map moves when the finger leaves**, with a single clean pass, as before the widget. It is a constant of the page
(`kFollowTheFinger = false`, docs/30 § the map): another board with two buses can turn it around.

**The cog wheel leads to the cache, and there it can be emptied** (1.1.31, the owner: *"a button with a cog wheel that leads to a new view with the option of
purging the whole map cache"*): the box at the bottom left opens a **view** of the page —a page on top, `app.view_push`, with
the row that erases it and the one that goes back— which says how many tiles are on the card and how many in the memory cache, and the row **purges both**:
it walks `tiles/<layer>/<z>/<x>/` erasing the `.ics` files and empties the memory cache through the widget. It is the only door that erases tiles, and it is
explicit: the rule is always that what has been downloaded stays (docs/30, docs/70). The pinch belongs to the system again while the view is
open —there is nothing there to enlarge— and the view is left with the row, with the pinch or with the three touches.

**And the layers button is a menu of what is on the card** (1.1.31, the owner: *"another button on the right, over the map, under the
"+" and "-" buttons with the layers button… and with that button a contextual text menu comes out with the list of available layers"*): the box with the three
rhombi opens a text list with the **folders of `tiles/`** —this page's layer is the folder—, the one being looked at is marked
with `*`, and picking one is changing folder and saving it with the rest of the view. A folder that is not a name (`15`, which is a zoom of the
card's old form) does not appear in the menu (docs/30, docs/45).

**And the layers are the server's, not only what is on the card** (1.1.52, the owner: *"I asked you to put the server's
layers in"*): the menu is **the page's table and the folders that are there**, so a layer that has never been downloaded is there all the same and
its folder is made when it is picked. The three that can be asked for **without any key** are `ink` —the current OpenStreetMap, `tile.openstreetmap.org`,
`gamma` 3—, `hot` —the humanitarian one, `a.tile.openstreetmap.fr/hot`, the same tone— and `topo` —the OpenTopoMap, `a.tile.opentopomap.org`, which already comes out
dark and is converted with `gamma` 0.7—; the ones that want an API key (the Stamen Toner, the CARTO ones) **are not there**: a map that asks for an
account does not open on the board. **Every layer carries its credit** (the OpenStreetMap one is ODbL and the topographic one is CC-BY-SA) and **the layer
table belongs to the widget** (12/12): the app asks for them with `map:layers()` to make the menu and the credit is put there by the map itself with the one of the
layer being looked at, or with the `credit_text` field when the page wants another one (docs/30, docs/40).

**And what has been downloaded is never erased** (the owner: *"never erase from the SD what has been downloaded... as long as the tile has been downloaded and
stored without incidents"*): there is no ceiling and no eviction from the disk, and what the cache releases is **memory** and not files. The only
file this page erases is one that **does not have the size of a tile** —a download that was left half done— or one that has been asked for and
has not arrived; and a tile the decoder cannot draw is drawn directly from the file and stays on the card.

**Tiles are only asked for when they are seen, and that is a rule and not an optimisation** (docs/30 § `http`): the OpenStreetMap
server gives its tiles without a key and asks in exchange that the client says who it is and that it does not take them all. That is why
the queue is **the one of what is being looked at** —the tile nearest the middle first—, **one per turn** is downloaded and there is none beforehand
that follows the finger. A `403` or a `429` stop the queue for half a minute and it is said in the foot; an `E_NONET` too, because the radio can be turned on
with the page open and coming back to it costs nothing.

**And the missing ones go through a queue that belongs to the widget and not to the page** (12/12, the owner: *"the widget has to do this, not lua, lua
only shows a map and the bar below. The rest is all the map UI widget (the data of the bar below is taken from the widget)"*):
`kernel/mapview.cpp` has the queue, the order, the network and the disk, and a page only states its view and calls `map:pump()` **once per
turn**. The priority is computed **at every question** with the view's middle: **the crown of the middle first and the crowns outwards**, and inside
a crown the distance (a spiral over the grid, not a reading order); what belongs to another view goes behind today's and the
one of another zoom behind everything. **The queue has a ceiling (64)** and, when it is full, **the worst one leaves** to make room for a better one that
arrives later. A "later" (the radio off, the card full) returns the tile to the queue; a final "no" is not insisted on within the
same power-on, and the band —which reads the numbers `pump()` returns— says how many are left (`0 of 12 tiles on the card (3 pending)`).

**And the look-ahead is one crown** (12/12): when the view is already served, the queue receives the tiles of the crown that surrounds what is seen
(`kLookAhead = 1`), **once per view**, which is what makes a short finger find the map already done. The crown **always goes behind what is
being looked at**, and it is not entered again within the same view. A tile that is already on the card **is never asked for again** (the queue asks
`vfs::stat` before downloading anything). **One crown and nothing else**: it is the *short-range look-ahead* the service's policy allows, and the number is
a constant (two more crowns were tried and the owner said *"take it down to 1 crown, better"*), so it does not grow on its own.

**And a crown tile does not make the page redraw** (12/12, the owner: *"I have the feeling that it refreshes too much, especially when it downloads tiles
outside the view"*): the look-ahead and the tiles of a view that has gone are fetched and packed like any other —the page does not see it—,
so `map:pump()` only says `arrived` when the tile was **inside what is being looked at**; before, each one of the eighteen tiles of the
crown was a redraw of the whole page at `gl16`, half a second of flashing for something that is not seen (docs/30, docs/85).

**And what nobody looks at is thrown away** (1.1.52, and this is the service's policy and not a taste): `tile.openstreetmap.org` **does not allow**
asking for tiles the person is not looking at —*"pre-emptive fetching of tiles other than those a user is actively viewing"*—, and what
it does allow is a browser's short look-ahead. That is why a pending tile of a view that has gone **is only kept if the change is
of one screen or less** —a finger that moves within the map's size—; a longer swipe, the zoom or the layer **empty the queue**, because nobody
is looking at it any more. With the policy in hand, what this widget complies with: **the exact address**, a **User-Agent** that says who it is
(`hal::kWhoAsks`, with the project's link), **the attribution** at the corner of the drawing (and each layer's in its turn), **a card cache that
does not ask for anything again**, no `no-cache` header, a single connection and one tile per turn, and **back-off** when the server says 403 or 429
(30 s) (docs/30, docs/40, docs/70).

**The tile that arrives is converted once and the PNG goes away** (1.0.10): the download leaves `…/tiles/ink/<z>/<x>/<y>.png`, the system passes it
to four-bit `ICS1` with `fs.pack` —`…/tiles/ink/<z>/<x>/<y>.ics`, thirty-two kilobytes— and the PNG is erased. What is read
after the card is **what the screen takes**, so drawing the map is a copy and not an inflate for every tile and for every
draw. The door belongs to the system because decoding, scaling and packing is not a Lua file's job, and what the app decides is
**where** the drawing goes and of what size (docs/30 § `fs.pack`, docs/46).

**And with which tone, which is what makes the map readable** (1.0.12, the owner: *"The Maps app shows the tiles very light and poorly defined...
can the tile server be asked to show other colours?"*). **The server has no colour to ask for**: `tile.openstreetmap.org`
serves a single raster style and without any palette parameter, and the same tile of Plaça de Catalunya asked of the others that could be
used says it all —the humanitarian one comes out **just as pale** in sixteen levels, the OpenTopoMap comes out **almost black** because its forest and
its ground are dark, and the Stamen Toner and the CARTO ones **want an API key**—. What is in our hands is **the curve**:
OpenStreetMap's paper is **242 of 255** and a building **213**, that is levels fourteen and thirteen of sixteen, and that is why the map is
a wash. `fs.pack` accepts a **gamma** and the map passes **3**: the building goes down to seven or eight, the water to eight, and the paper and the ink
stay where they were. **The look is a folder** (`tiles/ink/`) and not a number in the file: what is already on the card stays as it
arrived —what has been downloaded is never erased— and the two drawings do not mix (docs/30, docs/70).

**Where it lives**: in `/data/map/tiles/…`, and `/data` follows the preferred disk, so with a card the tiles are on the card and
without a card they are on the flash (docs/70). The foot always says where they are, because a card that is not there and a small flash do not look alike. **The
disk is the condition of the download**: to start one a free megabyte is needed and to continue half of one, and whoever does not fit reads it instead
of finding the card full.

**The finger and the zoom**: a drag moves the map and turns the following off, **two fingers make it bigger or smaller** —and that is why the
page asks for the pinch for itself (`touch.pinch_close(false)`, 1.1.28): the gesture belonged to the system and meant "close", so it
moved away with the boxes and closed with the fingers; now every forty pixels that open or close are one zoom step and the
page says the step in the log (`map: pinch +1, zoom 17`)—, the two boxes at the
corner are the `+` and the `−`, the target box puts the person back in the middle (and says, full or empty, whether the map follows them), a touch
anywhere else also goes back there, and a **double touch** sets the destination. The map is only redrawn when the person moves it or when the position has gone more than
twenty-eight pixels away, and the strip below only when its three lines change: paper is ink and what says the same thing is not
drawn again (docs/30, docs/85). **And the strip that changes must not flash** (1.1.22, the owner: *"on the emulator it is a disaster!"*):
it is redrawn every **five seconds** —not two— and with **`gld16`**, which cleans, lands at the level and does not blink at all (47 ms per pass,
measured on the emulator, and the same mode as the keyboard band). The position is said with **five decimals and not seven**: the seventh is a number
that moves while the receiver is still, so a strip redrawn every two seconds for a digit nobody can read.
**And the strip draws itself and nothing else** (12/12, the owner: *"fix it"*, with the log in hand): writing a field of a widget
**invalidates it**, and `sync_the_map()` writes the person's mark, which moves every second; since it was called on every turn, the widget
was always dirty and the first draw that arrived afterwards —the strip's, every five seconds— took the whole page with it:
`paint 0,0 540x892 mode 5 gld16`, almost a second of panel and half the map rewritten for a line of text. Now the synchronisation
goes where it has to go, inside the map's draw, and the log says `paint 0,788 540x104 mode 5 gld16`: the strip and nothing more (docs/30, docs/50).

**And to go there by name, which is what was missing** (1.1.22, the owner: *"Does the OpenStreetMap API allow searches by street name? we could
implement a search box at the top..."*): **yes**, and the service is **Nominatim** —the project's search engine, not the tile
server—, which gives a list of places with the coordinates and with each one's town. The box is in the header, between the target box and
the `+`/`−`, inside **a capsule with rounded edges** with the magnifier on the left (the owner: *"The magnifier button is to do the
search. It cannot be seen because it has no background, make a capsule with rounded edges around the search box and the magnifier"*, and then
*"the capsule has to be longer than the text box, it looks overlapped. can you make the edges less round?"*). The capsule is drawn on the
map —**first the ink of the whole shape** (two rectangles and four discs, which is how a rectangle with rounded corners is made with
a canvas's primitives) and then the paper sunk two pixels, the same trick as a text box's round frame— with the radius at
**a third of the height** and not at half: that way the corners are corners and not a tube. And the box inside goes **without a border of its own**
(`framed = false`) and **with ten pixels of air on the right**: a border inside another border are two boxes, and what has to be seen is a
single shape with the capsule longer than the box. The magnifier is there because an empty box tells nobody what goes in it.
**The keyboard's 13 asks for the search, and the magnifier too** —when a name is already written—, and what comes out of it is a **drop-down** of up to
five rows: the name in large type and, below, **the town and the country** where it is
(`Barcelona, España`), because a street name alone does not say where it is and two squares of two towns can be called the same. A touch on a row
opens the map there at **z16** and folds the list; a touch outside it folds it and does nothing else —the finger that closes a drop-down does not press what
was underneath—; and the chosen name stays in the box.

**And the place that is found is marked on the map** (1.1.27, the owner: *"can it signal the street with a line that runs along it when one is searched, or
mark the exact position when a specific address is asked for? … can OpenStreetMaps do us that service?"*): **yes it can**, and they are two
things.

- **The drop**, at the exact place: a disc with the point below and **a ring of paper** between the edge and the ink, which is what makes it
  visible over a dark street or over a building. It is drawn with the canvas's primitives (a disc, a triangle of rows and a hole of
  paper in the middle) and not with a picture, so it costs nothing in the manifest.
- **The street's line**, when what has been found is a street: a second question to Nominatim with **`polygon_geojson=1`** returns the
  shape of every `way` that carries that name —a `LineString` with its points— and the map draws them **over the tiles**, with a
  pass of paper nine pixels below and the ink four on top, which is what makes the line readable over the map and not
  confused with a street. Tiles that touch each other **are glued** (thirty metres) and the zoom is what makes the street fit
  whole.

**What the service gives and what it does not — and why the street came out cut**: an OpenStreetMap street **is not a single path** but many
`way`s with the same name, one per block of houses, and Nominatim **does not give them all**: asking for forty results, "carrer de balmes" returns
**twenty spans and ninety-one points**, and the missing ones are in the middle. So the line stopped at every hole and the street was seen in
pieces (the owner: *"the lines do not run along the whole street... why?"*). What is done is **gluing two spans when the tip of one is close
to the other's and the hole goes in the same direction as both** —two hundred and fifty metres and forty-five degrees, which is a block of
houses in a grid city—, and what is drawn in the hole is the street that is underneath and not a straight line between two any streets: the
twenty spans are left as **eight lines** and the street is read in one go from Vallcarca to the Eixample. **Overpass —the service that gives all the
paths of a name— is not used here**: its public endpoint answers **502 "at capacity"** to whoever calls it from an app, and what the project
asks is not to abuse anything. And what **does not fit** in the sixteen kilobytes of a response (a whole city, which is a `MultiPolygon` of
three hundred and twenty-six kilobytes) **is not drawn**: the drop remains, which is the answer to the question that was asked.

- **The request is made by the loop and not by the box's hook** (the same path as the tile download): the hook only says which name
  has been asked for and the loop asks for it, waits for the response and rebuilds the list. **The service's clock is respected**: Nominatim's
  recipe asks for an agent that says who you are —the board already sends it on every request—, **one request per second at most** and nothing massive,
  and the page waits what is missing (`kSearchWaitMs`, 1.2 s) before asking.
- **Responses are read without any JSON tree** (`json.get_string`, docs/30): with `addressdetails=1` every response carries its
  address inside, and the objects are walked with `%b{}`, which takes a whole object with what it has inside. The town is the
  `city` (or `town`, `village`, `municipality`, `county`) of the address, with the `country` after it; when the address has none —a coast,
  a country— it is seen behind the name in `display_name`.
- **A widget on top of a canvas is only drawn when its box is dirty**, and the map is redrawn whole when a tile arrives: the
  map's redraw **asks for the box and the list in the same `present`** (`a_new_map`), and without that the drawing covered the header (it
  was seen on the emulator).
- **The written name is shape of the view** and goes to the `state` (the shape goes up to `v3`, docs/30 § the `state` session): a search half written
  is not lost when changing zoom or coming back from a sleep.
- **A page's hooks go BEFORE its loop and not after** (1.1.22, and it is the defect that left the strip under the
  keyboard): in Lua an app is a piece of code that runs, and a `function on_resize` written **after** a `while true do` **never gets
  defined**, because the piece does not pass through it. The keyboard band is drawn by the system **outside the view**, so a page that does not
  answer the resize stays with the screen's height and its bottom rows —the map's strip— go under the keys
  (the owner: *"the keyboard is outside the app's view. It cannot stay overlapped!!"*). Now the page says its size in the log
  (`map: the page is 540x892`, and `540x636` with the band of two hundred and fifty-six rows) and `gps` had the same hole.
- **The keyboard's 13 is a key AND a touch on the page** (1.1.22, and it is what made the list never be seen): the band is **outside**
  the view but the gesture reaches the page all the same, and the page read it as a finger on the map —it closed the list that had just
  arrived, right after having been asked for— (the owner: *"pressing enter on the keyboard or tapping the magnifier does not show results"*). Now what has been
  touched while the page was waiting for the answer, or while a row was being picked, **is not a touch of the map** and the gesture queue is emptied.
- **And a search that finds nothing says so where the answers would go** (1.1.22): the list is one row with the sentence
  —`no place is called "qqqq"`, or `the search did not answer: …`— and not only the strip's small line, because the person
  looks at the capsule and not at the foot
  (the owner: *"if there are no results it has to say so"*). This row has no finger: a sentence is not a place.
- **With the keyboard on top the page waits** (1.1.22, the owner: *"The bottom bar of the map app refreshes too often and it BOTHERS while
  the keyboard is used, while the keyboard is active the app is PAUSED"*): the keyboard band **does not stop the app** —the system only stops the
  app's turn under a card of its own, and a page that is being typed on has to answer every key—, so the page stops itself: with the
  band on top **the strip is not refreshed every two seconds and the map is not redrawn**, and the only thing that moves is the box where one writes (the
  system composes it in a small present of its own). What has been asked for meanwhile is not lost: `view.dirty` stays written and the first turn
  after the band does **a single** whole pass. Measured on the emulator: ten seconds with the band on top are three draws of the
  box (`114,14 346x40`) and **none** of the strip (`0,532 540x104`); on leaving, a whole page of 892 and nothing else.
- **And the search found a number that did not exist**: the line that says that a tile file does not have the size of a tile used
  `kTileBytes`, which had never been defined, and raised with a `nil` instead of saying so. A tile of the card is **32 776 B** —the
  32 768 pixels of four bits and the **eight bytes of header** of the `ICS1`—, and now the number is next to the others (docs/46, docs/70).

**The mark and the credit are the licence's**: the mark is a black dot with a white ring and a stroke towards where it goes; the credit
`(c) OpenStreetMap contributors` goes at the corner of the drawing, which is where the map is, and the foot repeats it when there is no position yet.
OpenStreetMap is ODbL and its tiles ask for the name of whoever made them.

**A picture of the same size is a copy of rows** (1.0.10, and the map page is what made it visible): the picture painter
walked the sixty-five thousand pixels of a 256×256 tile with a division and a branch on each one —twenty-five of the thirty milliseconds
a tile cost, measured— when the tile **already is** the packed form the screen takes. Now, when the columns are the picture's and the
drawing falls on an even pixel, the row goes whole with a `memcpy`; the rest of the cases take the usual path (docs/30, docs/75). The app
places the tiles on an even pixel on purpose.

**The icon is clipart and not a drawing of this file** (1.0.10): the `map` glyph of Font Awesome 5.15.4 with the `map-marker-alt` on top
—the folded map and the drop upside down—, with the outline in the screen's black, the body in light grey, the marker in dark grey and the
paper between the two, which is the same trick the weather icon does between the sun and the cloud. The first version was a drawing of the
house and the owner refused it with these words: *"the icon is not at all aligned with the rest of the icons. It does not have the personality of the
others"*. It is made with `tools/make_map_icon.py` (the 448 master at `res/icon-source.png`) and `tools/make_icon.py` (the 94 that the
launcher reads), like the five marks of the panel and the clock's letters (docs/45, docs/92).

## An app without a page: the Matrix rainbow (0.179.18)

The owner: *"make a demo app for the M5Atom Matrix: multicolour LEDs like the rainbow and with soft tone changes and with
movement"*. It is `apps/rainbow`, and it is **the first app of this tree that draws nothing**: the two boards that can
run it have no screen, and its face is the light —twenty-five WS2812s in a five by five on the Matrix, one on the Lite
(docs/50)—. Such an app has no `ui`, no `canvas`, no `font`: it has them at `nil`, because the board does not carry them (0.179.9), and
what it does is draw the strip and wait for the next turn.

- **The panel's shape comes from the board's number and not from a constant**: `led.caps().count` is twenty-five and
  `side = floor(sqrt(count) + 0.5)` is five, so the same file over the Lite's single light is a tone that
  breathes (`rainbow: 1 light(s) in 1 by 1`) and no line of the code says "Matrix" anywhere (docs/30).
- **Four fields —`bands`, `iris`, `spiral` and `rain`— and the field is changed by the button and only by the button**: no clock makes them
  return (the owner: *"the effect change is done only with the button, not by time"*). What there is is a **blend** that starts on
  the press and lasts **one and two tenths of a second** **in tone and in level** between the field being looked at and the one arriving; the tone
  goes **by the wheel's shortcut** —the difference is folded to ±half a turn—, and so the two colours seen in between are
  neighbours on the wheel and not a muddy average in RGB. **Every field is a function of the app's clock** and the number that
  multiplies `t` is its speed, which **is not reset** when the field changes: since 0.179.32 `kFrameMs` is **20 ms**
  —fifty frames per second instead of twenty-five— and each field's `t` goes **at double**: a band crosses the
  panel in a little over a second and the rain's crest goes down it every half second.
- **The level is the board's ceiling**: `led.caps().max` is **twenty** on the Matrix —twenty-five 2020 LEDs in a closed
  box heat up above that— and a ramp written against 255 would be a ramp the system cuts without saying anything. A
  frame is at most `(20, 20, 20)`, and that is what the panel really shows.
- **A frame is a turn, and the turn ends by waiting**: `sys.delay(20):await()` returns the coroutine to the kernel, which is who
  latches the strip at the end of the turn, and the twenty-five lights with two fields and a blend on top cost about three thousand
  instructions out of the twenty thousand a turn has. No panel is sent half drawn (docs/20, docs/75).
- **The only button is the only thing that changes field**, and the blend towards the next starts with the press: what leaves is
  the field being looked at and what arrives is seen whole when the blend ends. It is read with `on_button`, which is the
  second of the three ways docs/30 gives, and two presses between two frames are two fields.
- **And what the log says is what the suite's case reads**:
  `rainbow: 25 light(s) in 5 by 5, 4 fields, the button changes it` at boot and
  `[rainbow] field 2 of 4: iris` when one changes.
- **It travels in the Matrix image and no other board's** (0.179.19, the owner: *"add this app to the littlefs of only the
  Atom Matrix and the atom matrix emulator"*): the `m5-atom-matrix` environment asks for it with `custom_apps = rainbow`, and the Lite —which
  does not name it— stays with the system alone. They are **28 490 B in four files** and the measured image is
  `7 files, 1 apps … it fits` (docs/70). On the PC it is already on the disk the emulator opens, with all the others, and the way to look at it is the
  window of 0.179.17:

  ```
  .pio/build/emulator/program --board m5stack-atom-matrix --gui --run rainbow
  .pio/build/emulator/program --board m5stack-atom --gui --run rainbow
  ```

- **The `boards` are the two ATOMs**, and the Paper lists it and refuses it with the reason, like any app of another board
  (docs/40, docs/85). **And it carries an icon of its own** —the panel of twenty-five dots with the wheel turned in greys— because it is
  an app a person runs and not a test one with the lunokhod.

## The app that comes up by itself at boot (the "house" app, 0.119.0)

A board can boot **inside an app** instead of leaving the prompt: it is what a launcher, a
clock or the page a person wants to see when turning the board on does. The name comes out of three places, in
this order:

1. **The board's store**, which is what writes `cfg home <id>` (and `cfg home none` to go back to the
   prompt). It is the one that rules.
2. **The build**, `-D LUNOK_HOME_APP="<id>"` in `platformio.ini`: each board's default value.
   Empty in all the environments of this tree, so a board with nothing said boots at the prompt.
3. Nothing: the prompt.

The check is **where the name is written**: `cfg home` passes the name through the apps door, and a name
that is not presented —or that is from another board— is refused with the reason. At boot, if the disk has
lost the app (a card that is not there, an app erased), the log says `no app '<id>' on this disk`
with `[W][HOME]` and the board stays at the prompt: **there is no boot loop**.

**It does not step on the session registry**: a board that went to sleep inside an app comes back to
*that* app, and the house app only starts when nothing has come back (docs/30, docs/60, docs/90). And no
`app.args.restore` arrives: it does not come from a sleep, it comes from a boot.

## The order of the apps in the launcher (0.189.13)

A home page lists them in the order **the apps door gives it** (the flash first and then the
card, and the launcher sorts them by name), because an order that depends on nothing is an order a
person learns. **But the person can ask for another one**: `cfg sort on` —and `cfg sort off` to go back to
the door's order— makes the launcher draw the apps **from the most used to the least**, with the name as
a tie-breaker, and `cfg sort` says so; `sys.settings().sort_by_usage` is how an app reads it (docs/30).

- **Whoever counts is the launcher and the data is its own**: `home_eink` keeps `id<TAB>count` per app in a
  **session of its own** (`sys.session('usage', …)`, 1 024 B, which goes down to 512 or 256 if the system does not have
  that many), not in `/cfg` and not in the `state` session. A count is **what the page has learned**, not the
  view's shape, and the rule of what goes where is the one in docs/30 § "The `state` session"; the block is
  the same mechanism as the icons' cache, so it survives turning the board off and the allocator's relay may take it away when
  memory is short (docs/75).
- **It is counted on the touch and not on the closing**: a launch that fails is also a launch the
  person made, and the app that starts may keep the screen for a long time.
- **The order is decided when the page is built**, not on every touch. A grid that reorders under the finger
  is exactly what 0.154.0 took out of the launcher, and the page that is seen is the one the person has
  chosen to look at. With the cache warm the count is read **before** the first draw, so the
  page comes out already sorted and the door does not build it again.
- **A hunt for ids that are no longer there** is not done: the count of an erased app stays in the block and costs
  one line, because the day the app comes back the number comes back with it.

**And the prompt says the same order, with the same numbers** (0.189.14): `apps` reads the `usage` session of the page
that counts —`session::copy`, the memory if it is there and the file if not— and lists from most used to least, with the name as a
tie-breaker, and **writes the number on each line** (`[3 uses]`); the apps nobody has opened come after, in the
door's order, because a freshly installed app also has to show up in the list. The `usage` key is what the system knows: the
prompt looks for it **by the key's name and not by the app's**, so a home page called something else is
read the same (docs/30, docs/75).

**And the launcher's cache carries the version number** (0.189.22): every record of the `apps` block keeps `id`, title, the icon's
path, the drawing's number, whether the drawing is there and **the manifest's `version`**, and on coming back the launcher asks the
disk **one app per turn** (`apps.info`, one manifest read per app, the same pace as a cold cache's queue) whether the
number is still that one. If it is not, the cell is drawn again with the real icon and the new title, the drawing is stored **at
the same number** and the block is left with today's version; the log says
`home: alpha is 0.2.0 (was 0.1.0), the picture is read again`. An app that changes version is the case the block could not
see: the door's list is the same —the name has not
changed— and the icon being seen was the previous one. The check **does not redraw the page** (a changed cell is a
box, not the whole screen) and a manifest that cannot be read today does not erase the record.

**And the system warns the page when the list changes** (0.189.23, the owner: *"when an app is installed ("repo install <id>") or
removed ("apps remove <id>") the system has to warn the launcher registered in the cfg home variable so it refreshes its
app list"*): the two commands leave the change at the apps door —the list's number goes up and a line
says so, `the list changed (install squares), generation 3`— and the **kernel's loop** carries it to the app `cfg home` names,
**between two turns**, with `on_event({kind = "apps", what = …, generation = n})`. **The app's name does not go there**: they are forty
bytes of DRAM the board does not have, the log says it at the moment of the change and the page does not need it —it asks for the whole
list— (docs/30, docs/75). It is not a notification on the screen:
the system has no way of drawing inside an app, and `ui.notification_bar` is a widget the page draws and not a
channel. The hook **does not draw and cannot wait**: the page is marked, and the next turn asks the list again at the
door (`reconcile`), adds or removes the cells that have changed and stores the block with the new list. If the app on the
screen is not the one in `cfg home`, the change is dropped and nothing is lost: the next start of the page sees the whole list.
**Why it is there, if the two commands are typed at the prompt**: because the prompt is not the only thing that installs —an app can
ask for `sys.shell('repo install …')`— and because the day the page is on the screen again with the previous list, the path
that has to fix it is already there and is tested (docs/30).

## The launcher's loading line (0.189.15)

While the queue of manifests and icons is arriving —one app per turn—, `home_eink` draws **a six-pixel line
stuck to the system bar** (`bar:place(0, 0)`, which is the screen just below the system strip, because an
app's view starts there) and **as wide as the screen**. It is what a browser does when it loads a resource, and it is what the
owner asked for: *"the progress bar ... is too tall, put it at the top, under the system bar (stuck), nice
and thin"*.

- **The widget is the system's** (`ui.progress(w, 6)`), not an app drawing: if tomorrow the system changes how a
  bar is drawn, this one changes with it.
- **The fill is the ink and the track is the paper** (`fill = 0`, `track = border = background = 15`): the factory tone
  of `ui.progress` is the palette's light one, which is fine in a twenty-eight pixel box and **is not visible in a six-pixel
  line**; a dark line that grows is what a person reads as "it is still coming", and it is a few thousand pixels and not
  the hundred thousand of a black box (docs/50).
- **It takes up nothing of the grid**: it starts at zero and the grid starts at `kTop` (eight), and when the queue ends the widget is given
  back (`bar:release()`) and the hole becomes paper —**no cell is redrawn**, because there was no cell underneath—. The
  pager's dots belong to the grid's foot and not to this line.
- **The usual `ui.progress` is used and not a new widget**: what has changed is the box (six pixels and the whole
  width), the place (`0, 0`) and the two colours of the fill.

## A minimal app

```lua
-- apps/<id>/<id>.lua: the shortest app that makes sense
console.print("Hello. Type 'quit' and Enter.")
while true do
  local line = console.read_line()
  if line == nil or line == "quit" then break end
  console.print("You wrote: " .. line)
end
```

Manifest:

```json
{
  "title": "Hello",
  "author": "@lunokjod",
  "version": "0.1.0",
  "entry": "hello.lua",
  "boards": ["m5stack-atom", "m5stack-atom-matrix", "m5stack-paper", "lilygo-t5s3-epaper-pro", "ttgo-t-koala", "esp32dev"],
  "permissions": ["console"],
  "icon": "res/icon.png",
  "description": "One line out, and that is the whole app."
}
```

## Assets

| Field | Format | Who draws it |
|---|---|---|
| `splash` | What `img` reads: today **PNG**, BMP, GIF, ICO and PNM | The system, before starting the app (0.114.0) |
| `icon` | The same as `splash` | The `home_eink` launcher on its grid (0.153.0) and, since 0.189.157, **`appinfo` on each app's sheet**. The name is read, it is checked that it stays inside the app and `apps info <id>` says it (0.120.0) |

M5's `.icn` format —the one the PaperOS apps carry, `icon.icn`— **is not documented** until
there is a sample file and, therefore, it is not read: a manifest that names it is left with an `icon`
that draws nothing, and nothing else happens, because the drawing is decoration (docs/30).

**The source picture rules, and the splash is composed from it** (0.151.17): an app that wants a picture carries the
drawing a person edits at `res/icon-source.png` and takes out of it what the manifest names with
`tools/make_icon.py` —94×94, the same size as the other apps on the disk—, and composes the splash with
`tools/app_splash.py`, which is the `splashgen.py` of PaperOS brought over here. Neither of the two is
drawn by hand: they are made again with a command, and the same recipe always gives the same picture.

```
python3 tools/make_icon.py --png apps/reader/res/icon-source.png \
    --out apps/reader/res/icon.png
python3 tools/app_splash.py --icon apps/reader/res/icon-source.png --title EPUB \
    --foot lunokOS --out apps/reader/res/splash.png
```

The splash's size and look are those of the paper project —420×520, the icon at 232 px, a
line, the title, the `loading...` and a foot— because the artwork is the same; the foot is the name of the
system it runs on, and `--foot PaperOS` gives back the PaperOS original.

**The first app with an icon and a splash is `reader`** (0.151.17): `res/icon-source.png` is the source
drawing of PaperOS's EPUB (`OLD/PaperOS/tools/icons/EPUB.png`, 448×448, greyscale, 2 818 B),
`res/icon.png` is its 94×94 icon (1 760 B) and `res/splash.png` the composition (**223 × 451, 6 217 B** since
0.179.39, which trims it to the drawing).
That app's `icon.icn` **has not been brought over**: the manifest names the PNG, which is what this
system knows how to read.

**`device_lock` is the lock page and the one that starts the house** (0.189.159): the board boots into it when `cfg lockon` is on, and
when the three taps open it, **it is the app that asks for `cfg home`** (`app.run`, without `app.exit()` after it —the exit ends
the turn before the kernel reads the wish—), because a home started by the boot would be a page behind the lock that nobody sees
and a board left at the prompt when the lock opens (docs/30, docs/60).

**And the long finger on a launcher cell opens that app's sheet** (0.189.161, the owner: *"on a long press on Home
on an app: start the App Info app with the app as parameter so it shows the details window directly run <id_app_info> -d
<id_app>"*): `home_eink` hangs `on_long` on every cell and does `app.run('appinfo', '-d <id>')`, and `appinfo` opens that sheet
straight away instead of the list.
**And since 0.190.271 the long finger opens a card with four doors** (the owner: *"Instead of info we will open a modal with four
buttons: App info, Hide, Show hidden, Back"*): `App info` does the usual thing, `Hide` takes the app out of the grid, `Show hidden` brings
them all back and `Back` (or a touch outside the card) closes it. **The hidden ones live in the app's
`hidden` session** —one line per id— and not on the disk: it is not a preference but a way of taking something out of the way for a while,
and an app that does not look right cannot be lost for ever. A hidden app **is not an app that is not there**: the disk has it, `apps` lists it and `run <id>`
starts it; what is not there is its cell (docs/30, docs/40, docs/75). The switch travels like any other (`app.args.flags`, like a manifest's
`opensArgs`) and the prompt knows how to write it the same: `run appinfo -d battery`, where a second word that starts with `-` is a switch and not a path and **the
rest of the line is its own**, without being counted as words (0.189.163: with the usual split, three words were "too many words" and
the command started nothing) (docs/30, docs/40).

**And the load says what it has cost and what is there** (0.189.168, the owner: *"Application info says nothing in the log when it loads...
I would like more information"*): the log of this page is the numbers of the card, so that a strange figure on the screen can be
checked without reading the page:

```
[I][LUA] appinfo: 19 apps read in 240 ms, 8.2 MB free of 11.4 MB (lunokOS 0.189.168 on m5stack-paper)
[I][LUA] appinfo: nope: the manifest cannot be read
[I][LUA] appinfo: no shape of a page, it starts from the beginning
[I][LUA] appinfo: the details of battery were asked for (loaded in 12 ms)
[I][LUA] appinfo: battery: 3 file(s) 4.0 kB, cache 1 block(s) 1.0 kB, data 2 file(s) 100 B, cfg 1 file(s) 4 B, 1 alarm(s)
```

The duration is measured with `sys.time_ms()` —the run, not the world's time—, which is what makes a page that took a second on a card
visible in the log, and the line of a manifest this system cannot read is said **once per app** and not only drawn (docs/30,
docs/70).

**And the list carries no title and goes in the small font** (0.189.177, the owner: *"the "Applications Info" app does not need a huge
title that says "Applications" don't you think? you can make better use of the space. Use a smaller font for the list
of applications"*): the system bar already says *Application Info*, and a seventy-six pixel title over a list of names was
a fifth of the screen saying what was already visible —the first line is the app count and the space left, in an even smaller
step—. The rows go **one step below the body**: the 33 and 43 pixels of the paper project are three and four steps
of this face, and the list was at four —as big as a sentence—; the two of 0.189.177 was half a page of names that could not
be read (the owner: *"You have gone too far, now the list's font is too small!"*), and with three **sixteen apps per page
instead of nine**. **And the sheet's buttons have their own height and not the row's** (0.189.178): with the thirty-eight row,
a button's label —which is of the body— does not fit and the three buttons below are drawn one over the other (docs/30, docs/45, docs/90).

**And the shop carries one too** (1.0.14, the owner: *"Add a splash to Moonlight, so that it is clear it is a package manager"*):
`apps/moonlight/res/splash.png`, **291 × 452**, composed with `tools/app_splash.py` from its icon's master with the name,
**`package manager`** below it (the tool's new `--subtitle` line) and `loading...`. And the icon was redone with the
thick outline because at 94 pixels the seven of the 0.200.0 drawing were one pixel and a half (the owner: *"you can hardly see it for being thin
lines"*): `tools/make_moonlight_icon.py` keeps its `9-gruixut` step.

**And a boot card for a page that reads manifests** (0.189.178, the owner: *"Application info has to have a splash, it is very slow loading"*):
`res/splash.png`, made with `tools/app_splash.py` from its icon —the icon, the name and the system's foot, like those of
`home_eink`, `fonts` and the `reader`—. The system draws it while the page reads the manifests, and also when it is opened with `-d`:
what the switch saves is the disk, not the card.

**And the list reads what a row needs and nothing else** (0.189.179): a row is a name and a version, and that is `apps.info`
—the manifest the apps door already reads—. Up to here `read_all` called `read_app` for every app, which reads the
manifest **a second time** for the author, the entry and the sentence, walks the app's folder, asks the system about its
three grounds and walks the alarm queue: about nine flash operations per app, that is about two hundred to draw twenty-three
names on a board. **The folder, the grounds and the alarms are asked when the sheet is opened**, which is what shows them, and with `-d`
the app that arrives is already the one that is read (docs/30, docs/70, docs/75).

**And with `-d` the page reads that app and nothing else** (0.189.166, the owner: *"the details view has to be shown directly (without
scanning anything but that app) and the "Back" button has to close the application"*): the switch is read **before** anything
else, the manifest and the folder of that one app are what is read —the file walk, the three grounds the system counts and the
queue of alarms, for one app— and the list of the disk is never built. **The sheet's `Back` button closes the app** and the pinch from
big to small does the same, because there is no cover underneath to go back to; an erase from this sheet also ends up closing the
page, which is what is left when the app being explained is no longer there. A name this board does not have (or that is from another board)
opens no sheet: it falls back to the list and says so in the log, which is the usual path (docs/30, docs/40).

**`agenda`** —*Agenda*— (0.189.171) is the paper's perpetual calendar: **the month with a dot under every day that has something**,
the day with its events and the form that writes them, joined by an alarm that opens the page. Its two files are
`agenda.lua` (the page) and `events.lua` (the data, which travels with the app and the manifest does not have to name anywhere), and the
events live in **`/data/agenda/agenda.txt`**, one line per event in the paper's format
—`YYYY-MM-DD|HH:MM[-HH:MM]|R|title|note`— so that the file can be read and edited with any tool. The calendar's dot
is **`ui.month.marks`**, which was born for this page (docs/30); the form's date is picked **with the same calendar**
—the month acts as a picker and goes back to the form when the finger picks a day—, and the form is laid out for the view **with the keyboard
band on the screen**, which is what makes the nine rows fit (docs/45). The reminder is a system alarm with
`raise` and `persist` that is armed again on every save, and the one that rings opens the event's day (docs/30, docs/60).

**`moon`** —*Moon calendar*— (0.1.0) is a lunar calendar: the month drawn by the app and not with
`ui.month`, because every cell carries the phase of its noon and the system calendar only knows dots.
The selected day's phase, lit part and age are under the grid, with the next new moon, quarter or full
moon at its local hour. The phase is the Moon's elongation from the low-precision series of Meeus and
the terminator is the ellipse of the day/night line; the next principal phase is found by walking the
days and interpolating the crossing. The page has no keys: a finger that falls still selects the day,
a sideways swipe turns the month and an up or down swipe moves the year, as in the agenda, and the
dial does the same. The why and the arithmetic are in `apps/moon/README.md`.

**`meteo`** —*Meteo*— (0.189.169) is the house's weather: the thermometer and the humidity bars **drawn by hand** —this
system has no instrument and no bar widget, and an instrument is looked at and not touched—, the temperature of the last hours in a
**`ui.chart`** and the paper's three windows (**one day, seven days and three months**, 0.189.174) as buttons. The sensor is read by
**an alarm that repeats every ten minutes** —and **one sample out of every two readings** stays in the log, that is one every half an
hour: the reading is cheap and the screen is looked at, the sample is history and ninety days have a size— and the samples are kept in
`/data/meteo/` in **two strings** —four bytes per sample and one of humidity, with
`255` for "this line did not have one"— instead of a table of thousands of numbers; the window picked is a preference
(`fs.data`) and the dial's circle is the view's shape (`state`). And the thermometer's `°` asks for **a font that carries it**:
`dejavusans-bold-latin1.ttf` is the system's same family with the Latin-1 set inside, and the page asks for it for itself
(docs/30, docs/45, docs/75).

**`weather`** —*Weather*— (0.197.1, the owner: *"So let's make a new app, it is weather forecast, it will need an icon.
The app connects to OpenWeatherMap"*) is **the sky that is coming**, which is the opposite of `meteo`: that one reads a sensor of the house and
this one asks for the forecast. Three pages —**Now** with the big number, the drawing of the condition, what it feels like, today's minimum and
maximum, the wind and where it blows from, the humidity, the pressure, the clouds, the visibility, the UV and the two hours of the sun; **Days**
with the ten days, one per row, the minimum and the maximum **on the same bar** so that a week is read by looking at it; and
**Hours** with the twenty hours in a curve and the probability of rain in bars below— and the three come out of **three calls of
the One Call API 4.0**: `current`, `timeline/1day` (ten days in a single response) and `timeline/1h` (twenty hours in another). The
minute by minute and the quarter of an hour are for a phone always on; the alerts only arrive as identifiers and reading their
text costs a call per alert.

**The key's plan rules which path is asked for** (0.197.4): One Call 4.0 is a separate subscription and a key that does not have it
answers `401` to the three calls; the same key, however, has been working for years with the **two free calls** —`data/2.5/weather`
with the moment, the sunrise and the sunset in `sys` and the day's minimum and maximum in `main`, and `data/2.5/forecast` with **forty spans
of three hours** (five days) in `list`—, so the app **falls back to the free plan** and says so once in the log. The page does not change
shape: the days change (five instead of ten), the hours (the first thirty-six, in spans of three) and the fact that the days
have to be counted, because 2.5 gives spans of a day and not days; what the key does not pay for is not written as a line with two dashes
below (`dew --`), but the line is not there, and the place's name comes out of the response's `city.name` when the person's file does not
say any.

The key and the place are the person's and live in **`/data/weather/openweather.txt`** (`appid`, `lat`, `lon` and, if wanted, `name`,
`units` and `lang`): the file is created empty by the app the first time, it can be left in **two places** —the app's corner, which is what
survives reinstalling it, or its `res/`, which is what travels with it— and the first that is there rules. `openweather.txt` is
in the **`.gitignore`** and the repository only carries the sample of **`data/openweather.sample.txt`**. **`units=metric` is the default** —and `imperial` or `standard` are picked in the
file—, and `lang=ca` gives the description in Catalan. **No certificate and no key are written in the code**: the request goes through the
system's client with the IDF's bundle of authorities (docs/50).

The last response **goes to the disk and is worth eight hours** (0.197.2, the owner: *"the app has to store the result on the disk so that it can be
consulted during the next 8h (the app checks the ctime of the downloaded file, if more than 8h have passed it asks for it again)"*): what
the service has answered is stored in **`/data/weather/forecast.txt`** and the page reads it without asking for anything while the file
is less than eight hours old, which is what makes three calls cost nine a day instead of a hundred and forty-four. The age that
counts is **the file's** (`fs.stat`), not the one the file says of itself; a page that stays open looks at the clock
every five minutes and refreshes itself when the deadline expires, and the line below the title says how old the sky being looked at is.
**The refresh key sits next to the gear on every page** (1.9.7): a `ui.button` with the system's circular-arrow mark
(`reboot`) and no word asks for both answers again at once, even before the three hours have passed or while the retry wait
after a failed attempt is still running. What the service says when it says no is read and translated —`Invalid API key (401)`,
`too many calls today (429)`— because a number alone does not tell a person what is wrong. And the drawings of the conditions are
**shapes of the system** —the sun with eight rays, the moon with the bite, the cloud with three teeth and what falls from below—, not
pictures: thirty-two icons of the API are thirty-two pictures the board would have to store and scale (docs/30, docs/45, docs/75).

**And the key and the place are written on the page** (0.199.4, the owner: *"When the app fails it does not let you get into the app's Settings"*):
the **system cog** at the top right opens a page of three boxes —`appid`, `lat` and `lon`— and a `Save` that stores
**`/data/weather/openweather.txt`, the same file the app reads**. The file is still the source of truth —a key
that travels with the card or one that is copied with the cable is not lost—, but a board without credentials **does not need a text
editor**: what the service cannot do is said, and what the person can fix is fixed right there. The page
below says the reason for the failure and nothing else —`E_HTTP`, the number the service has given—, and the settings one is the only one that can say more.

**The view's shape goes to `state`** (0.199.4): the page the person was on, the widget that had the circle and **what is in
the three boxes** —also the text written and not yet saved, because the keyboard band changes the view's height and the page is
made again, and what has been written has to come from the app and not from the widget that has gone— (docs/30 § "The `state` session", and the
rule of `.github/instructions/apps-state-session.instructions.md`).

**Two inks and a list widget** (0.199.6, the owner: *"1- DO NOT USE LIGHT GREY. 2- If you make a list, let it be with a
list UI widget"*):

- **The hierarchy is made by size and not by tone**: `INK` (0) and `PAPER` (15) and nothing else, like `meteo` and `agenda`. The level 8 that was there at
  the age line, at the data of now and at the legends of the settings page was a light grey, and on this screen a light grey
  is not a softer tone —it is a letter that reads worse— (docs/30).
- **What is a list is a system list**: the `Now` has one (the thirteen data), with `row_height`, `separator` and the
  pager's foot that comes with the widget, and `dim` on the ink so that the detail on the side is not a light grey. The finger turns the
  page and the dial's arrows too, and the app does not count rows nor cut the last one by the pixel (docs/30 § `ui.list`). The list is
  given back with the rest of the widgets on every `paint` (docs/45).

**Three pages and everything the service says** (0.199.7, the owner: *"forecast.json has several days of information, I do not believe that only the days
and the temperature are said. Use all the information and show me a more complete interface with ALL the data"*):

- **`Now`, `Days` and `Hours` with the system strip** and the gear and refresh keys on the right, with Jellyfin's sizes. `Now` is the answer
  of now with **the name of every number** (thirteen rows: what it feels like, the minimum and the maximum, the sky, the humidity, the pressure with the
  sea level and the ground level, the wind with the direction and the gusts, the clouds, the visibility, the rain and the snow of the hour and of
  the three hours, the coordinates, the country and the time of the response). **The sun is not there as a row** (1.9.2): what was
  `Sun 07:14 / 17:52` has to be read, and now it is seen.
- **The sun is a drawing in the header** (1.9.2, the owner: *"put the "sun rise" and the "sun set" information in a more
  graphic way: next to where the location is in large text together with the weather icon and the temperature… on the right there is space for
  the sunrise and sunset icon. Put the sunrise time over the sunrise icon and the sunset time under the sunset icon"*): on
  the right of the big degree and before the cog, **the two icons side by side** (1.9.3, *"the two icons side by side"*)
  with **the sunrise time over the first one and the sunset time under the second one**, so what is read is the
  sun's path: it goes up on the left and down on the right.
  **The drawing is Font Awesome's `sun` glyph, cut by the horizon, and an arrow** (1.9.4, the owner: *"the sun has to be cut by
  the horizon, the horizon has to be a thicker line and the arrows too"*): in the `icons.json` of the **free** 5.15.4 family there is
  no `sunrise` or `sunset` —they are from the paid version— and what there is is `sun` (f185), `moon` and `cloud-sun`, so what is done is
  what the paid family does: the house's sun —the `01d` of `tools/make_weather_icons.py`—, **the horizon that cuts it** (everything
  below the line is turned to paper, at two thirds of the height) and **the arrow that says which of the two things it is** (up the
  one that rises, down the one that sets). The line is **four pixels and with round tips** (1.9.5, *"the edges of the horizon
  rounded"*: the top and bottom rows go in two pixels and the middle ones do not, which is how a tip is rounded when the screen has
  no strokes with caps) and the arrow is **a four-pixel pole with a filled triangular head** (1.9.5, *"and make the arrow properly. thicker"*),
  which at this size is what reads; before it was three thin lines and what was seen was a needle. The arrow lives
  **in the sky**: it starts at the top and ends above the horizon, so it has no leg stuck in the ground. The sky's sentence that was
  next to the degree counts the space the block takes and, if it does not fit, it goes below the number as always (docs/30, docs/45).
- **`Days` adds up every day from its pieces** —the minimum and the maximum of the pieces, the rain and the snow added up, the humidity, the
  pressure, the clouds and the visibility averaged, the strongest gust and the sky most often said— and **invents nothing**: an average of
  words means nothing, and that is why the day's sky is the one that has most come out.
- **`Days` and `Hours` are graphs and not lists** (0.200.37, the owner: *"Show "Days" with graphs, not as a list"* and *"The
  "Hours" tab is horrible, a simple log, show it graphically"*): **three graphs per page** —the temperature, the humidity and
  the pressure—, the top one with **two lines, the minimum and the maximum**, and the days on the horizontal axis. In `Hours` the same drawing
  over the forty pieces, with every day marked by a line and its name on the axis below and the hour written where it fits. The curve
  is drawn by the app (`a_graph`, with `ui.rect`, `ui.text` and each series' points) and not a system widget: the step of the names,
  the numbers that are written and the air of each thing are counted with the real font, which is what makes forty points and five
  days not step on each other.
- **A clean pass only when the page changes** (`gc16`): the same page that only changes data goes with `gld16`, and so
  a download that arrives does not cost a pass of three hundred milliseconds.

**The responses are asked for every three hours** (0.200.46, the owner: *"change to 3h instead of 24h"*): `now.json` and `forecast.json`
are downloaded again when **the file's time** says they are more than three hours old —or when they are not there—, and if not, the radio is not
touched. **And a response from another place does not count as new** (0.200.52): the age says when it was asked and not what it answers, so
what is compared is the `coord` the response carries with the coordinates the key's file says now —two
thousandths of a degree, two hundred metres, which is the service's rounding margin—. Changing the place on the screen, besides, **erases
the two responses** when the key is saved: they were the answer to another question, and what there was until today was the weather of
the other place in the title until the deadline expired (the owner: *"it does not seem to take the data correctly"*).

**And the coordinates go with the file's whole precision** (0.200.52): the address was built with four decimals and the file
keeps seven, so the service answered for a point ten metres from the one the person had asked for —and the title's name is what
the service says of that point, which with forty metres of difference can be another neighbourhood—. Six decimals are eleven
centimetres and the same characters. Three hours is the step of `forecast` itself —one piece every three hours and none new within a piece, so asking for it
more often is asking for the same— and eight pieces of a day: a file from a day ago has already lost eight of the forty. What rules
is still the `mtime` and not a counter, and **a board without a clock always downloads** (docs/30, docs/70).

**And what the sky said before is not thrown away** (0.200.53, the owner: *"it has to keep the previous files before downloading the new ones
to make history"*): before asking for a new pair, `now.json` and `forecast.json` **are moved whole** to
`/data/weather/history/` with the moment the response carries in the name —`now-20261203-2035.json`, the response's `dt` and not the disk's
time—, so the alphabetical order of the names is the order of time. The shelf has **eight slots of each kind** —a whole day
of responses of three hours— and the one that leaves is the oldest. **A move and not a copy** (`fs.rename`): sixteen kilobytes
of the forecast copied inside a Lua string would be sixteen kilobytes of the app's budget for a job the disk knows how
to do on its own. **And if the download fails, the pair goes back to its place**: the old one is stepped aside to make room for it, and a question that
gets no answer cannot cost the one that was already there. Changing the place on the screen still erases the two responses —they are the answer to
another question— but **does not touch the history**: what is on the shelf is what the sky said at that moment, with
its coordinates inside (docs/30, docs/70).

**The sky's codes and the eighteen icons** (0.199.8, the owner: *"Keep the list of codes... I am going to look for icons for you"* and *"download
all the icons … and leave them in res/"*):

- **`apps/weather/conditions.lua`** carries the table the service publishes
  ([weather-conditions](https://openweathermap.org/api/weather-conditions#Weather-Condition-Codes-2)): forty-seven codes with the
  group, the service's words and the icon, the eighteen drawings with their name, and `of()`, `icon_of()` and `file()`. A code the
  table does not carry is answered by its group (`8xx` is cloud) and one that is not a number is `nil`.
- **The eighteen icons are in the app's `res/`** —`01d.png` … `50n.png`, one hundred per cent and with alpha, from `openweathermap.org`— because
  an app carries its `res/` with it; **the `@2x` ones do not exist** (the server answers `404`) and the normal ones have been asked for.
  `file()` gives the path, and the page builds it the same with the response's `icon` field (0.199.9).
- **And the sky is drawn there** (0.199.9, the owner: *"so integrate them"*): the response's icon is drawn **next to the big degree of
  `Now`** —`ui.image` with `mask`, which leaves the paper at the transparent corners— **on top of a plate of ink** (0.200.37): the
  service's drawing is a white cloud with a grey shadow and on the paper it could not be seen, so what was left was the shadow and
  it looked like an area that was not refreshing. `Days` and `Hours` carry none: there what is read are the curves.
- And the key's file, `res/openweather.txt`, is still the one the repository does not keep: its `res/.gitignore` has it, and
  `tools/make_disk.py` copies it to `data/weather/` when it mounts the image (docs/70).

**`brokenapp`** —*Broken App Test*— (0.189.162) is an app that exists to **break itself**: seven buttons, seven ways of crashing (a
`nil` indexed, a global that is not a function, an `error` with a message, an `error` with a table, two tables compared, a recursion without
end and a string that does not fit in memory). It is the way to see the system's error page without having to break a real
app, and every button leaves its name in the log before crashing (docs/30).

**And the seventh button was a lie** (0.190.2, the owner: *"Why does the test app not crash?"*): it was "an endless loop", and in this system an
endless loop **is not a way of crashing** —the turn's budget is a cut and not a death (docs/20: an app that does not yield the
turn keeps running and the system takes its turn back between two slices)—, so the button left the app alive and hung and the
error page never arrived. Now it compares two tables, which is indeed an error, and **a suite case presses the seven buttons**
(`test_every_button_of_the_broken_app_ends_with_the_page_of_the_error`) so that a sample app that stops crashing does not go
unnoticed again (docs/30, docs/80).

The other apps —`about`, **`agenda` (0.189.171)**, **`appinfo` (0.189.157)**, `battery`, `calculator`, `clock`, `device_lock`, `editor`, `fonts`,
**`gradient` (0.190.86)**, `home_eink`, `life`, **`meteo` (0.189.169)**, **`minesweeper` (0.190.76)**, **`moonlight`
(0.200.0, [docs/41](41-moonlight-installer.md))**, **`moon` (0.1.0)**, `reader`, `settings`, `shell`, `splash`, `timeclock`, `tz`,
**`weather` (0.197.1)**, `wipe`, `2048` and
`rainbow` and **`stats`**, with **`brokenapp`**— follow the
same convention,
with their `res/icon-source.png` and their `res/icon.png`, and since 0.153.0
**every app on the disk declares `icon`**: the field was born so that the manifest could say it the day the
apps page was drawn, and that day is the launcher, which puts them on its grid (docs/30, docs/85).

**The test apps carry the lunokhod** (0.169.4, the owner: *"a lunokhod icon would be very cool"*): an
app that exists to measure or to test the system —today `luaperf` and **`gradient`**, which is the test sheet of the sixteen
levels of the screen (0.190.86)— does not draw an icon of its own, but
shares a single drawing, the one of the rover that gives the system its name. The master is **outside the app**, at
`tools/icons/Lunokhod.png` (448×448, 2 888 B), because it is the same for all of them, and what the manifest names
comes out of it with the usual recipe:

```
python3 tools/make_icon.py --png tools/icons/Lunokhod.png --out apps/luaperf/res/icon.png
```

The `res/icon.png` is indeed the app's —the manifest cannot name anything outside its folder, and the kernel
empties the field if it tries— but the drawing is not copied there: a copy per app would be an old lunokhod the day
the drawing changes.

**And the lunokhod belongs to the test apps, not to the ones a person uses** (9/11, the owner): an app that exists
to measure or to test the system carries it so that it is seen at a glance what kind of app it is; a real app
—the editor, the reader, the calculator, the time zone one (`tz`), the eraser (`wipe`, which draws a bin with
its three ribs) and the faces one (`fonts`, a sheet with an `Aa` over a rule)— draws its own,
with its `res/icon-source.png` and the recipe above —`battery` too, and its icon comes out of the original's
`icon.icn`, converted with `tools/make_icon.py` (docs/45)—. What cannot happen is a test app
hiding behind an icon that looks like a normal app's.

### The rule: **every app carries an icon** (0.170.1)

The owner: *"make a rule, every app has to have an icon"*. An app of this project **declares `icon` and the file is
there**: the manifest names it, the drawing is in `res/` and it is a **PNG** with something inside. It is not advice and it is not
decoration: the launcher draws every cell's picture, and an app without an icon is a cell with the first letter
of the name in a box —the launcher says so, `home: <id> has no picture`—, that is an app that looks unfinished next
to the others.

- **Who checks it**: the test `test_every_app_of_the_repository_carries_an_icon` (`test/test_apps`), which walks
  `apps/` with the PC's disk and, for every `manifest.json`, demands the field, that the path stays inside the app's
  folder and that the file exists with a PNG's signature and more than two hundred bytes. A new app without an icon puts the
  suite in red the same day it is created, which is when it is cheap to fix it.
- **The icon is a picture and not a drawing by hand**: `tools/make_icon.py` takes the master down (`res/icon-source.png`, or the
  shared lunokhod of the test apps) to a 94 × 94 PNG, which is the size the launcher gives it.
- **The kernel does not refuse a manifest without `icon`**: the field is optional for the system —an app from outside may not carry one and
  its cell shows the letter— and the rule belongs to the project. The day an app from outside wants to come in here, what
  it lacks is the drawing, not the permission (docs/30, docs/85).
- **And whoever touches an app looks at the icon** (9/11, the owner: *"if you generate an app or modify it, check whether the icon is missing
  to put one in (with the style of the others)"*): creating an app, bringing one over or changing its page means looking whether
  the manifest declares one and whether the PNG is there; if it is not there, it goes in **with the style of the others** —the drawing at
  `res/icon-source.png`, 448 × 448, the paper project's four greys, and the recipe of `tools/make_icon.py`— and not
  a new shape. It is what makes the launcher's grid look like a grid and not a list of homework.

## The house's cameras: `cameras` (1.1.7)

The owner: *"now make an app for the T5S3 Pro that turns the wifi on, listens on mdns to get the cameras and lets you see shots
of them"*. It is `apps/cameras`, and it is **the first app that uses another board's camera**: the whole contract is in
docs/47 and nothing is invented here.

- **The list comes out of mDNS**: `mdns.find('_lunokcam', '_tcp', 2000)` and one row per camera with its name and what the camera
  says of itself (the photo's size and the certificate's fingerprint, short). A camera that does not arrive can be **given by hand**:
  `run cameras 192.168.1.41` (and `http://` in front for one that does not encrypt).
- **The key is given by the person once and nothing else** (1.2.0, the owner: *"keep the mdns name and the key, so that the next time we see the
  camera a key is not needed"*): the camera prints it on its console when it boots, the text box receives it, and what is stored is
  `/data/cameras/<name>.key`. There is no default key and none is generated.
- **The notebook stores where the camera is and not what it is called** (0.3.4): in `/data/cameras/known.txt`, the address column had the
  **name** of the mDNS, and a name only resolves while the mDNS answers — and the day the notebook is useful is exactly the day it does not
  answer. The result was `E_HTTP: could not open the page` with the URL `https://lunokos-5346:443/…` and the camera perfectly alive
  on the network. Now **the address that has come with the response** (`address` of the mDNS) is written there when there is one, and an old notebook
  with the bare name is asked as **`<name>.local`**, which is what the resolver knows how to look up.
- **And the camera is written down in a notebook**, `/data/cameras/known.txt`, with `name`, `address`, `port` and whether it encrypts. It serves for
  two things: **the camera appears in the list even if the mDNS does not answer** at that moment, and **the name and the address are the same
  camera** — whoever has written the key for `192.168.1.41` does not write it again when the same camera presents itself as
  `lunokos-5346`, because the key is looked up by name **and by address**. The notebook's name is not rewritten: if the camera was
  known by mDNS, that is its name and the address is only where it is today.
- **The connection goes encrypted and the certificate is not validated, and it is a decision** (1.2.5): the camera makes its own certificate on
  the first boot and no authority backs it, so **no client can check its origin**. It is done with `http.download` with
  **`insecure = true`** —the key and the photo do not travel in the clear— and what cannot be asserted is that the server is who it says it is.
  Pinning it would ask for having the PEM before talking to it, and the two ways of having it (a plaintext door on the camera, or accepting it
  blindly) are worse than encryption alone. The fingerprint the camera announces by mDNS is still **shown** in the row, so that a
  person can compare it with the one on the camera's console (docs/30, docs/47). **And `insecure` belongs to the request, not to the system**
  (1.2.6): it travels inside the job and dies with it, so the camera's photo is the only thing downloaded without checking the
  certificate and the next page demands a real one again.
- **The key is read from the box at the moment of pressing**, not from the copy `on_change` leaves: a box does not notify on every key, and
  with the copy empty and forty-three characters written inside, the key was never stored. When it is stored, the console says so with the
  path (`cameras: the key is kept at /data/cameras/lunokos-5346.key`).
- **Touching a row opens the camera's page, and not the photo** (1.2.4): with the key stored, the row went straight to the photo and the
  camera's page was never reached — so **`Forget the key` was unreachable**. One more touch and everything is where it is seen:
  the name, whether the key is there (and how many letters it has, never the text), `Take a picture`, **`Forget the key`** (erases the name's file
  **and the address's**, otherwise the key would come back by the other name; the certificate and the photo stay) and `Back to the cameras`.
  With the keyboard up the buttons are thinner, otherwise three do not fit. When there is no key, the page asks for the text with a
  box and the legend says **`The key of this camera`** and nothing else (0.3.1): the whole sentence —"(it is on its console)"— was cut
  mid word, and half a sentence says nothing (docs/30).
- **No characters the font does not have** (1.2.3): the heavy dots `•` and the middle dot `…` are not in the system's face and on the
  page they came out as scribbles — "the key comes out mangled". What is said is `the key is kept (43 characters)`, and the messages are
  ASCII. **And when the certificate does not arrive, the message carries the address that has been tried**: trying the mDNS's A and the SRV's name are
  two things and now both are done (eight seconds each), because on the board there have been moments when one was there and the other was not.
- **And the page fits with the keyboard up**: the keyboard band takes half the screen, and a page made for the whole screen
  left the take-a-photo button **under the band** — it could only be pressed with Back. When the height is short the page leaves the title
  and the line of what has happened and stays with the box and the two buttons, and the band is asked for with its `target` and the page
  is made again on every size change (`on_resize`), like the wifi does (docs/30, docs/90).
- **The photo does not go through Lua**: `http.download` leaves it at `/data/cameras/<name>.jpg` and what draws it is `ui.image`, like in the
  image viewer. The photo's page is **drawn on the view and not a canvas** —a canvas the size of the screen would be another
  block of pixels for a picture that already has its own— and the touch asks for another photo while the title goes back to the list.
- **The URL that is asked for is the camera's and nothing else** (0.3.2): `https://<address>:<port><path>?key=<key>`. The size **is not
  asked for**: `size=` makes the server close the sensor and open it again, so the client was changing its size on every photo and
  the camera could be left without a sensor halfway (`500 E_CAMERA`) — and on the emulator this was not seen because the fake camera
  swallows the query without reading it. The size is the camera's and the client shows the one it announces in the TXT (`shot=svga`).
- **The `state` session is only which name was open** (`v1`): the list is of the network and the order is nobody's (docs/30, docs/45
  § 5 bis). The photo that comes back after a sleep is the one on the disk, if it is still there.
- **Permissions**: `admin` (it opens the panel's wifi key, like the camera does, which has to be able to reach the network on its own),
  `app`, `button`, `cfg`, `console`, `fs`, `http`, `mdns`, `net`, `sys`, `touch` and `ui`. The hardware ones are `display`,
  `net_mdns` and `net_wifi`.

## Installation

| Way | Status |
|---|---|
| `pio run -e m5-atom-lite-idf -t uploadfs` (image of `data/`) | It is the v1's way |
| Copying the directory to `/sd/apps/` | Yes: the Paper mounts the card at `/sd` (docs/50) and `apps` and `run` look there before the flash (0.86.0) |
| Downloading it over Wi-Fi from the prompt | Outside v1 |

Uninstalling is erasing the directory. The persistent alarms of an app that is no longer there are
discarded at boot, with a line in the log.

