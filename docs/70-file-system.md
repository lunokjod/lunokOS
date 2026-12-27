# 70 · File system

## Everything is born at `/`

`/` **is not a partition**. It is a static mount table. Nothing can be written to it directly.

## `/littlefs` is mandatory

Every board must have **at least one file system**, and the system one is `/littlefs`: that is where
the apps live. Without it there is nothing to run, so it is not an optional capability like the
screen or the battery.

- The kernel mounts it **before doing anything else**, right after the banner.
- The partition is called **`littlefs`** in `partitions.csv`, and the backend looks for it **by that
  label**: if you do not give it the name, the core looks for a default name that is not ours and
  fails with "partition could not be found". Passing the name explicitly is what makes it mount.
- Right after that it **scans `/apps`** when someone asks for the list: the virtual folder puts the
  flash (`littlefs/apps`) and the card (`sd/apps`) in a single directory —the card only if it is
  there— and lets through only the names the presenter accepts, which is what the commands answer
  (`apps`, `ls`, `cat` and `run`) (0.88.20).

In the 4 MB partition table, `/littlefs` has **1 408 KB**: it starts at `0x290000` and is `0x160000`
bytes (1 441 792 B), and the application keeps `0x280000` bytes at `0x10000`. The 64 KB at the end
(`0x3F0000`) are the **`coredump`** partition, which is not ours: the ESP32 kernel needs it to leave
a dump when the firmware crashes. Without it, every boot starts with two errors from
`esp_core_dump_flash` and a panic leaves nothing behind.
- **The firmware never formats the disk.** The disk is made by `tools/make_disk.py` and the board
  gets it with `-t uploadfs`; here it is only mounted. The trap is that the core's escape route
  (`LittleFS.begin(true)`) does not work: it formats a superblock with `name_max` **255** and right
  after that its own mount refuses it (`Unsupported name_max (255 > 32)`, `EINVAL`), that is, it
  turns "there is no disk" into "a disk that never mounts" and, on top, it tramples whatever was
  there. A board without an image says there is no disk and waits (4/11, measured on the ATOM; the
  card reader had always done the same).
- If the mount fails, the system **boots anyway**: it leaves the error in the log, opens the prompt
  and says there are no apps. A board that cannot say anything is worse than a board without apps,
  and the prompt is the only diagnostic route there is.
- An app with an unreadable manifest is discarded with one line in the log and **does not stop** the
  registration of the others.

| Mount | Backend | What is there |
|---|---|---|
| `/littlefs` | flash data partition | `apps/`, `res/`, `fonts/`, `cfg/` and `data/` (**this one only when the aliases do not point to the card**: 0.190.8) |
| `/nvs` | key-value storage | keys exposed as files |
| `/rtc` | **a single file** over the chip's RTC memory (`hal/memory_file.h`) | **7 168 B** (7 KB): the part of the chip's 8 KB that the application can have, because the ROM and the IDF keep the rest. It is the only memory that **survives a deep sleep and dies with the current**, that is, the few bytes a board must remember between two boots without touching the flash go there. The space is **its size and all of it free, always** (`free 7168 of 7168 B`), because nothing is allocated there: it is raw memory and the app does the sharing. `cat /rtc` reads it as text and `hexdump /rtc` shows it in hex and in visible form, which is what is needed for a binary. It is written with a handle (`fs.open`) or with `fs.write` since 0.65.1: an atomic write needs a rename that a memory does not have, and what it does is write in place —the bytes at the beginning and the rest at zero—. **The band also keeps sixteen bytes of its own there** (0.178.8): the last word of the random generator, in an `RTC_NOINIT_ATTR` variable that is not in the file and that no app can read or write (docs/50). **And the kernel, four** (0.189.180): `LUNK` at the beginning, which is what lets the boot know whether it comes from a restart or from a board that has just been plugged in —this memory survives a restart and dies with the current, and it is the only thing in the system that can say so— (docs/60) |
| `/data` | **alias, and it follows the preferred disk** (0.190.8; since 0.190.236 `data/history.txt` also lives there, the history of the cable terminal) | writable per app: `/data/<id>/`. **`/data` was always the flash** until 0.190.8, and that meant that `pio run -e m5-paper -t uploadfs` —which rewrites the whole littlefs partition— took the battery log, the clock's marks, the diary's events and the weather samples with every firmware. Now the row **follows the same choice as `/cfg`** —`cfg auto\|sd\|littlefs`, the *Preferred disk* row of the Disk tab— where `auto` is **the card when there is one** (`sd/data`) and the flash when there is not (`littlefs/data`), which is what a flash does not touch. **It is not a new preference**: it is the one that was already there and that only `/cfg` decided, because two answers to the same question can say different things (and the Paper has no DRAM for two: 18/11, `dram0_0_seg` overflowed by 24 bytes). The folder is created at mount time, like the `/apps` one, `mounts` says which unit was left and `cfg` without arguments says it in words. **What is already on the flash does not move**: switching to the card starts the apps empty and a copy is a person's job (the owner's decision of 18/11) |
| `/session` | **the card first and the flash when there is none** (0.189.8) | **`sd/session`** when there is a card and **`littlefs/session`** when not, with the folder created at mount time. It is where the kernel saves the memory of a session (`sys.session`) when the app that asked for it ends or when the allocator takes it away for lack of memory: **one file per block**, `/session/<id>/<key>`, compressed with LZ4 since 1.2.16 —a header with the magic `LZ4S`, the plain size and the chunk, then the block in chunks of 4 KB— and read back decompressed; a file of the versions before has no header and is still read as it was (docs/75). The key's name is cleaned (anything that is not a letter, digit, dot, dash or underscore becomes `_`, and `.` and `..` are refused): an app key with a slash inside would be a folder and would write over what it should not. A single path and not two: two rows of the same prefix are a table nobody can read. `sessions` at the prompt says what is in the memory (id, key, bytes and whether the file is there). **And a folder's listing grows with it** (0.189.36): the names are copied onto the stack while they fit —eight— and past that number to the home memory, because a folder with twenty-one sessions is read whole and a `sessions destroy` cannot say "8 file(s)" on a folder of twenty-one files |
| `/fram` | **a single file** over the board's **FM24C02** (`esp32/fm24c02.h`, I2C 0x50) | **256 B** (2 Kbit) and **it is not an EEPROM**: it is an **FRAM**, that is, a write is in the memory when the transaction returns (there are no 5 ms write cycles as in the 24C02) and it holds 10¹² cycles. It does not need current, and that is why the few bytes that must survive battery removal go there. It only exists on boards that have the chip: `mounts` does not add its row if it does not answer. The space is its size and all of it free, as at `/rtc`. It is written with a handle (`fs.open`) or with `fs.write` since 0.65.1, which goes in place: the bytes at the beginning and the rest of the memory at zero. `hexdump /fram` shows it |
| `/apps` | **virtual directory: both disks in one, and the only entry point for the apps** (0.88.19, 0.88.20) | **`littlefs/apps` and `sd/apps` together**, with the flash first and the card after. A name that both the flash **and** the card have is presented **twice**: `<id>` is the flash copy and **`*<id>` the card one** —the asterisk is the mark of a redirected app, and the copy's name says the unit at the end (`Editor-SD`, `Editor-Littlefs`)—, and each name reads and runs its own —`run editor` is the flash app and `run editor-SD` the card one—, instead of one disappearing behind the other. The folder **is created if it is not there** (on the flash and on the card): the emulator carries no app and `repo install` puts the first one there, and a door that only opened when the folder was already there at boot left the installed app **listed by `apps` and not opened by `run`** (`cannot read: /apps/<id>/<entry>`, found in the emulator on 4/11). **It is the only path through which the system looks at an app**: the listing, `run` and an app's files (`/res/`) go through it, and never through a unit's real directory, that is, **the system decides what the door presents** (`vfs::set_apps_presenter`, installed at boot with `apps::is_an_app`): a folder that does not carry `manifest.json` **is not listed, is not run and is read by nobody** looking for an opener; one that carries it and names another board **is** there, and the listing says what it needs |
| `/res` | alias, and a door for an app | `/littlefs/res` for a person; for an app, **`apps/<id>/res/`** of the disk it runs on (see below) |
| `/fonts` | **virtual directory: the faces of three places in one** (0.174.1) | **`littlefs/res/fonts`** —the disk's faces, which is where `ui::boot` looks for the system one—, **`sd/fonts`** —the card's, and the folder is created if it is not there, like the apps one— and, **when it is an app that reads, its `apps/<id>/fonts`**. The order is this: the app's first, because what an app carries is its own, and the flash before the card. A name that two places have is presented **twice**, with the `/apps` asterisk on the card copy (`*dejavusans.ttf`), and each name reads its own. The disk's faces are **a single copy for all the apps** (3/11, 0.68.0), and the reason is a number: the four DejaVu faces are 37 476 B and, when each app carried its own, the disk paid for them twice, and on 17/11 the whole folder is **twenty-two files and 364 046 B** (on 11/11 it was nineteen and 315 805 B, and the difference is the `Ubuntu Mono` of 0.189.50 and the DejaVu Sans Bold with Latin-1 of 0.189.170), with the library of eight families under the OFL that docs/30 explains. Read-only from an app, like `/apps`: a face belongs not to an app but to the board (docs/30). **And a flash file name is thirty-two characters at most** (`check_fs_names` in `tools/make_disk.py` stops the build with the full name and the size): `ubuntumono-lunokos-latin1.ttf` fits and `ubuntumono-derivative-lunokos-latin1.ttf` does not, that is, a face that the licence forces to be named with a long name carries the full name **inside the file** (`--family` of `tools/ttf_latin1.py`) and the short one on the disk |
| `/cfg` | **door** (it is not a disk) | `<unit>/cfg/`: the card if there is one, the flash if not, or the one the person has chosen |
| `/sd` | SD card over SPI (FATFS) | **The Paper**, when there is a card in the slot: its `IStorage` mounts it and the mount only exists if the mounting has gone well (docs/50, docs/90). On the PC, a directory set with `--sd <dir>`, and without the option there is no `/sd` (docs/85) |

**`ls` of the root is the mount table, and it says what each row is**: `/rtc` and `/fram` come out as
`file` with their size, not as `<dir>`, because they are a single-file memory and not a directory
(`MemoryFile::list` has nothing to list).

**A card and a partition are not the same.** FATFS mounts **one** FAT partition of the card (the one
it finds), and the numbers of `fs.space` are of that partition, not of the card. With a 16 GB card
that carries a 2.8 GiB partition, `fs.space` says 2.8 GiB and does right: what is not mounted does
not exist for the system (31/10, measured on the board).

**What an app can do there**: **read** yes —reading is free, except another app's corner—, and
**write no** through the disk path: writing is only done inside `/data/<id>/` (docs/30). **And since
0.190.8 this `/data` can be on the card** (it follows the preferred disk, see the `/data` row): the
rule is not "the card is not written" but **"an app only writes to its own corner"**. The `/sd`
mount is still read-only and what an app calls `/data/<its-id>/` is its own, wherever it lives. With
the card chosen —or with `auto`, which is the card when there is one— it is where the apps read from
**and where they keep their log**, which is what makes a `pio run -t uploadfs` not take the battery
one or the clock one with it.

The **aliases are not copies**: they are one more entry in the mount table that points to a path
inside another mount. They take one row and one prefix comparison, nothing more. The only one that
does not mean the same for everybody is **`/res`**: for a person it is the disk's `res/` —the example
files—, and for an app it is **its** `apps/<id>/res/` (see it below).

**Bytes for the file systems, entries for the NVS.** `mounts` gives `free N of M B` where there are
bytes to count and `entries N of M` for the NVS, which has none: the store has a fixed number of
entries and that is the number that says whether the next save will fit. On the ESP32 it comes from
`nvs_get_stats` (used of total); on the PC and in the emulator there is no ceiling —a key is a
file— and it says only how many there are (`total` is 0 and it is not printed). `fs.space("/nvs")`
still answers `E_UNSUPPORTED`: there are no bytes to give.

## The store must be switched on: `nvs_flash_init` (0.190.117)

**The hole that was under all the others**: `nvs_flash_init()` is what reads the store's partition, rebuilds it if it needs to and leaves the
`nvs_open` running. The Arduino core calls it at boot and that is why everything worked with `framework = arduino`; **in the ESP-IDF build nobody
called it**, that is, every `nvs_open` returned `ESP_ERR_NVS_NOT_INITIALIZED` and **nothing has ever been written there**. Three faces of the same hole, in
the order in which we saw them:

1. `[W][ALARM] cannot write the queue to nvs` (the first line the owner showed);
2. `[I][NVS] the store was read at the boot: 0 setting(s) in 'cfg'`;
3. `[W][NVS] 1 of the 1 change(s) did not reach the flash: session/wake_at`.

Now `ensure_the_store()` is called at **every door** of the store (read, write, erase, walk, count and `commit`), it is done once and that is
enough, and if the IDF says that the partition has no free pages or that it is from a version that is not the one of this build **it is erased and made
again** —saying so—, which is what its documentation commands: what is inside are settings and they can be written again (docs/50, docs/70).

**And a write that fails says why**: `nvs_open` that does not open and `nvs_set_blob` that does not take now have their line with `esp_err_to_name`.
Before, both were the same silence (docs/70, docs/95).

## The store's writes wait for the shutdown (0.190.109)

**The key store lives on the flash and the flash has a counter**: each `nvs_set_blob` writes an entry and, when the page that is being used
fills up, a whole one —**four kilobytes for one byte**, and the page wears out all the same—, that is, a counter that changes every minute
is a page every few weeks and the key disk is not for that (the owner: *"the flash has a very limited number of writes... You have
to try to make it last as long as possible"*).

Now `set` and `erase` **queue in the RAM what must change** (a table of twelve rows, each value copied from the buffer of whoever asks for it) and what
writes it is **`commit()`**, which the kernel already called at `settle_before_leaving` —the shutdown, the power-off and the restart—. A `get` reads
first what is waiting and then the flash, that is, `cfg keyboard x` and right after that `cfg keyboard` give the same as always; and a pending
`erase` is a key that is no longer there. **A full table loses nothing**: it writes what it has and starts again.

**And when an app closes, the store is written** (0.190.116): the owner saw `[I][NVS] the store was read at the boot: 0 setting(s)` on a
board where things had been changed, and the reason was this —what is kept in the RAM does not reach the flash if the restart does not go through the shutdown—. Closing
an app is the moment when a person has finished what they were doing with that page, that is, `shell::close_app()` and `leave_lua()` do `commit()`:
**one write per settings session and not one per touch**, and nothing lost to a restart. The shutdown still writes what is left (the sessions,
the sleep policy), which is what changes on its own and has no "done" moment.

**What it costs**: a restart that does not go through the shutdown —a crash, the reset button— takes with it what was waiting. It is the price of not wearing out the flash,
and that is why what is pending is **a setting and not a piece of data**: the books, the sessions and the apps are on the disk (docs/70, docs/75).

**And the store has six pages and not four** (0.190.109): in `partitions_16mb.csv` and in `partitions.csv` the `nvs` partition goes from 16 KB to 24 KB
without moving any other partition (it starts at `0x9000` and `phy_init` continues at `0xf000`). The reason is what made it say `[W][ALARM] cannot write the
queue to nvs`: an NVS of four pages **has nowhere to compact** when the one it uses fills up —three can be full and the fourth is the one that
is written—, and a write that arrives at a bad moment returns `ESP_ERR_NVS_NOT_ENOUGH_SPACE` with room to spare inside the disk. With six pages
there are two free to compact. **And when the flash says no, the log says why**: `esp_err_to_name` on the `NVS` line, which
before said only "cannot write the queue" (docs/70, docs/95).

## Every setting, with its key, in the log (0.190.111)

The owner: *"When something is selected or changes value in settings, I want to see it in the log, with the nvs key that is meant to be used"*. There is
**a single door** that saves a setting —`keep()` in `lib/kernel/src/cfg.cpp`— and **no other call to the store** in the whole file, that is, the
line cannot be forgotten in one setting and remembered in another (which is exactly how a key is lost):

```
[I][CFG] cfg/backlight = on
[I][CFG] cfg/backlightlevel = 42
[I][CFG] cfg/touchscan = off
[I][CFG] cfg/swbutton = off
```

The full name is `space/key` —what is seen with `nvs` and with `mem`—, and the store answers: if the call returns `false`, the line says so.

**And these lines are not filtered by the log level** (0.190.114, the owner: *"Why do I not see NVS messages in the log, especially in
settings?"*). The level is a choice about **traces**; it is not a choice about the answer to something a person has just done. A line
`[I][NVS] cfg/sort = on` always passes —`log_markf`, the same idea as the `log_say` sentences but with the shape of the traces so that the key
can be searched for—, and the same holds for the confirmation of the shutdown:

```
[I][NVS] the store is written
```
 **And the store, when it writes them all at once at the shutdown, also says them** (0.190.111):

```
[I][NVS] 4 change(s) to the flash: cfg/backlight cfg/backlightlevel cfg/touchscan cfg/swbutton
[W][NVS] 1 of the 4 change(s) did not reach the flash: cfg/... (ESP_ERR_NVS_NOT_ENOUGH_SPACE)
```

**And the shutdown leaves there what the cell carries** (0.192.0): `power/before` is a row of text —`kind hour mv percent mAh mA`— written
before `settle_before_leaving`, which is the one that commits the store, and the boot that comes reads it once and spends it (docs/50).

**And what was not there is not a lost write** (0.191.11, found in the owner's log: *"[W][NVS] 1 of the 4 change(s) did not reach the
flash: alarms/queue session/app session/path session/detached"*). `nvs_erase_key` returns `ESP_ERR_NVS_NOT_FOUND` for a key that does not
exist —and a shutdown erases things that that run had never written, like `session/detached`—, that is, the erase door counted it
as a failure despite its own comment: *"erasing what is not there is not an error"*. Now the "was not there" is success and the count of
the shutdown tells the truth; a perfectly saved board no longer ends up with a warning.

**And the log level is saved before applying the filter** (0.190.111): the line of the level change is the last one seen with the old
level, that is, `cfg loglevel warn` leaves written the line that says the log now only wants warnings.

## And a setting that did not come back (0.190.111)

The four settings of 0.190.106 and 0.190.107 —`backlight`, `backlightlevel`, `swbutton` and `touchscan`— were read **inside the block that
only opens if the `loglevel` key is in the store**, that is, a switch that a person had turned on came back off at every boot
unless they had touched the log level before. The boot line showed it at once when it was tried in the emulator, and now
each setting has its own block and comes out on a line of its own:

```
[I][CFG] the glass: backlight on at 42, button under it off, adaptive scan off, wake on touch off
```

## `/nvs` as files
The key-value storage has namespaces and keys. It is exposed as a two-level tree:

```
/nvs/lunoknet/ssid          → the network the system has saved
/nvs/wifidrv/pass           → the password, which on the board is inside the driver's blob
/nvs/session/app            → the app that was in the foreground when it went to sleep
/nvs/alarms/queue           → the queue of persistent alarms, one epoch per line
```

**In the emulator these keys are files of `<state>/nvs` and they survive between runs**, which is
what the board's flash does: `wifi` after booting again says the same name and `wifi forget`
erases the name (docs/85).

| File operation | What it does on the NVS |
|---|---|
| Read | `get` |
| List a namespace's directory | iterate the keys |
| Write | **Not there yet**: the mount is read-only (docs/90). The kernel writes to the NVS through `IKeyValue`, not through this mount |

Limits that are inherited and must be named:

- Keys of **15 characters** at most.
- Values of finite size per entry (NVS blob); a bigger value gives `E_TOOBIG`.
- **You cannot append at the end**: opening in mode `"a"` gives `E_UNSUPPORTED`.
- There are no directories deeper than two levels.

### What there is today (30/10)

The HAL's `IKeyValue` call **is already implemented on both bands**, and both prove
`sys.caps().nvs`:

| Band | How |
|---|---|
| Emulator | One file per key: `<state_dir>/nvs/<space>/<key>` with the raw value inside, and the namespace is a directory. It can be looked at with `ls` and with an editor. |
| ATOM | `Preferences` to read, write and erase, and the IDF iterator (`nvs_entry_find`/`nvs_entry_next`) to walk a namespace; `Preferences` has none. |

Names with `/`, `\` or `.` are refused: they are an NVS namespace and key, not a path (and `..` is the
classic way of writing outside the place). What uses it today is the alarm queue: namespace `alarms`, key
`queue`, with one line of text per alarm and one epoch on each line (docs/60).

There is still **no** `/nvs` mount as files for the apps: that is what is missing from M4, and
`IKeyValue` is the piece it will be built on.

## The `/nvs` mount (30/10)

`/nvs` is already in the mount table, **read-only** until the other half of M4 arrives
(writing, `mkdir`, `remove` and `rename`). What can already be done:

```
lunok> ls /nvs
  <dir>   alarms
  <dir>   unit
lunok> ls /nvs/alarms
  file     queue  (768 bytes)
lunok> cat /nvs/alarms/queue
```

Rules that follow from it and that are easy to break if they are not stated:

- **Two levels and nothing more**: `<space>/<key>`. `/nvs/a/b/c` is not a file and gives an error, because the
  key-value has no more depth.
- **One file open at a time.** The value is read whole into a fixed buffer of **1 024 B** and the
  mount refuses a second one: opening a file **cannot reserve memory** (docs/75), and the values
  of the key-value are small by definition. A value of 1 024 B or more is refused, not cut.
- **A file's size is read to know it**: the key-value only gives it by reading the value. If
  there is already an open file, asking for the size of another is refused instead of guessing.
- **Only a blob is a value.** The ESP32's NVS also stores integers and strings, and the IDF has its
  own (`phy`, `nvs.net80211`, which come out in `ls /nvs`). A key of another type **is listed with
  size 0 and cannot be read**: reading it would ask `Preferences` for the length of a blob that it is
  not, and that leaves an error in the log for nothing. It happened on 30/10 with `phy/cal_version`.
- What is **not** ours is not touched: `/nvs` erases and writes nothing for now, and when it does it will be
  only in the namespace it is asked for.
## Wiping the NVS, the card and the flash (0.171.0, and the flash since 0.171.1)

**The door is `fs.format(path)` and it is the only one in the system that reaches outside an app's ground**, and it is
like that on purpose: wiping a volume is not done with `remove` from an app, it is done here, with a door and an
answer (docs/30). **And since 26/12/2026 it is the administrator's**: a page whose manifest does not carry `admin`
reads `E_PERM` and nothing is erased —the prompt is not a page and goes on emptying any volume—, which is what `wipe`
was given that permission for (docs/40).

- **The path must be a volume and not a folder**, and it is looked for in the mount table and not on the disk:
  `/sd/notes` is not a volume and answers `E_INVAL`, and a path that belongs to no mount too. **And a
  row that is a folder of another mount is not valid either** (0.171.1): `/data`, `/apps`, `/res` and
  `/fonts` are the same flash as `/littlefs`, and since `IStorage::format` receives no path, wiping
  `/data` would have wiped the whole disk under the name of a folder. A volume is the row whose prefix
  inside the backend is empty, and the rest answer `E_INVAL`.
- **`/nvs` is wiped key by key**: the kernel walks the names (`next_namespace`, up to 8) and the keys of
  each one (in batches of 48, and it walks again while the batch is full) and erases them with
  `IKeyValue::erase`. The mount is still read-only for an app —that does not change—, and what
  it returns is how many keys have gone.
- **`/sd` is wiped file by file and folder by folder** and **the card keeps its FAT**: what is
  erased is the content, not the file system, that is, after the format a card is an
  empty card and not a card the board has to mount again. On the ESP32 the path is POSIX
  (`opendir`/`unlink`/`rmdir`, the FATFS mounted on the VFS) and in the emulator it is the same walk
  over the directory that acts as a card; **`f_mkfs` is not called**: rebuilding the FAT asks to unmount and
  mount again, and there is no board to test it on (docs/90).
- **And the price of a format is the price of its pieces, not of a single block** (0.171.2): the emulator charges one
  block write **for each thing that goes in** —the same as a `remove` charges— and one read of the
  directory to start, that is, wiping sixty files is noticed and wiping two is not. The model said
  that in the comment and charged one block for the whole volume. Measured on 9/11 in the emulator: **3 entries in
  77 ms and 61 in 181 ms** (docs/85).
- **A card that is not there is not an empty volume**: with no card in the slot, `/sd` is not in the table and the
  path answers `E_INVAL` —and the `wipe` page does not even open the door, because it looks at `fs.mounts`
  before drawing the button (docs/40)—.
- **`/littlefs` is a volume like the card, and since 0.171.1 it is wiped the same way** (the owner: *"also add
  the format button for littlefs to the wipe app"*): file by file and folder by folder and **with the
  superblock intact**, that is, what is erased is the content and not the file system —the
  same pact as the card's FAT—. It is the door that leaves the board **with the prompt and nothing more**:
  the system's apps, their images and the faces of `/fonts` live there, and that is why the warning card of
  `wipe` says it in those words. **`lfs_format` is not called**: this kernel's littlefs
  writes a superblock with a `name_max` that the kernel itself then refuses to mount —the trap
  that the flash boot documents in `storage.cpp`—, and a board without a disk until the next
  update is worse than a board with an empty disk (docs/50, docs/90).
- **And a backend that does not know how to wipe a volume says so**: `IStorage::format` has a false default
  answer and the kernel translates it to `E_UNSUPPORTED`, which is the difference between "there is nothing to erase"
  and "this cannot be done here".
- **And the restart the page suggests is `sys.reboot([reason])`** (docs/30): the same `reboot` as at the
  prompt, with the image of the moment on the screen and the expected ink. What the store had is read at
  boot, and that is why an empty store is a truth of the next boot and not of this one.

The three doors have their test on the emulator's disk and on the `wipe` page: the `test_disk` case
wipes a volume for real and checks that the volume is there afterwards, `test_luabind` the door's answer and
`test_apps` the whole page with a card and without (docs/85).

- **And the emulator's walk does not follow links** (0.171.1): this emulator's disk is mounted
  with `apps/` as a **link** to the repository directory (`tools/make_disk.py`), and the walk with
  `stat` came to wipe the folder of a real app on this machine —it stopped at the first
  `rmdir` of a link, and that is why only one—. Now it is `lstat` and a link is erased without touching what it
  points to, which is what `rm -rf` does. On the board the walk is the same and it does not need it: neither the FAT nor the
  kernel's littlefs have links (docs/85).

## Path resolution

1. The path is absolute. One that does not start with `/` is not refused: a `/` is put in front of it, because from
   the prompt one must be able to write `ls apps`.
2. `..` is forbidden (error `E_INVAL`). This is also the barrier that prevents an app from leaving
   its directory. A lone `.` is not treated in any special way.
3. At most **128 bytes**. There is no level counter: what limits is the length of the path.
4. In the mount table, the **longest prefix** that matches is looked for (a table of up to **ten**
   entries, linear scan, byte comparison).
5. The rest of the path is passed to the backend, which never sees the prefix.

Paths are case-sensitive, and accents are not normalised: `Fitxer.epub` and
`fitxer.epub` are two files.

## Open files

A **static pool of 8 entries**. Opening does not reserve memory: it takes a pool entry. If there is
no free one, `E_NO_HANDLES` (and the app must close the ones it does not use, not wait for the
collector to do it).

Each entry has **a single window** of reading.

## Reading through a window

A whole file is never loaded. An open file has a fixed span of RAM —the window— and knows which span
of the file it has inside.

```
file:    [................................................]
window:                    [####]
                            ^ start aligned to a multiple of the size
```

Rules:

- **If the read falls inside the window**, it is copied from the RAM. No disk access.
- **If it does not fall inside**, the window is moved: `seek` on the backend and reload. The start is
  **aligned downwards to a multiple of the window size**, so that a sequential read does **one reload per
  window** and not one per read.
- Short jumps backwards that fall inside the window are free; a distant jump costs one
  reload.
- The window is **512 B and fixed**: `fs.open` does not let it be chosen (`kFsWindow` in `lib/luabind`), and
  there is no `opts` anywhere either. Making it configurable would be a new call and nobody has asked for it;
  if it is ever needed, the number lives in a constant and the change is one line.

### Ceilings

| Call | Ceiling |
|---|---|
| `f:read(n)` | `n` bytes; there is no limit of its own beyond the app's memory |
| `f:read("*l")` | a **whole** line: the window that carries the line break gives back what is left over |
| `f:read("*a")` | up to the end of the file; the limit is the interpreter's memory |
| `fs.read(path[, max])` | the whole file, or at most `max` bytes if the app sets it |
| `http.get(url, max_bytes)` | `max_bytes`; if the page is longer, `E_TOOBIG` and nothing arrives cut (docs/30) |
| `http.download(url, path)` | **none**: the page goes whole to the file, and it is the disk that says whether it fits (docs/30) |

**The read ceilings belong to the app, not to the system.** Until 31/10 there was a hard 4 096 B that
answered `E_TOOBIG` without reading anything (and `*l` cut lines at 256 B silently): it was the internal
window leaking into the API. Now a file of any size is read, and what limits is the interpreter's
memory: a file that does not fit is read in spans with `fs.open`, which is what a book reader
does all its life.

## Random access

`fs.read_at(path, offset, len)` opens, reads and closes in one call, with the window aligned to
`offset`. It is what a ZIP/EPUB reader uses to go to the central index without opening anything.

## Writing

- **With an intermediate buffer**: it is written when the buffer fills, on closing or on `flush()`.
- **Atomic for whole files** (`fs.write(path, data)` and the manifests): it is written to
  `path.tmp`, it is flushed, and it is renamed. A power cut in the middle of writing leaves the old file, not a
  half-written file.
- Cost: an atomic write touches the flash twice (the temporary and the rename). On the flash
  that counts for wear, and that is why the log **never** goes to a file.

## Erasing a folder: a single walk (1.0.12)

- **The recursion belongs to the kernel and there is only one**: `vfs::drop_tree` walks the folder and erases what it finds, and it is
  what the prompt (`rm -r`), the uninstaller and, since 1.0.12, an app with `fs.remove_all` use. A second
  recursion written in Lua (or inside Files) would be the same walk with its own mistakes, and the project does not want
  two (docs/30).
- **And the count before asking is the same walk without the erasing**: `vfs::measure`, which is what already counted
  what an app occupies in its sheet, gives the files, the folders and the bytes that will go. It is what makes the
  Files question say "34 files, 5 folders, 12 MB" and not "Only an empty folder can be deleted".
- **A file is not a folder**: `fs.remove_all` answers `E_INVAL` for a file —a file's door is `fs.remove`—
  and `fs.remove` still erases only an empty folder, which is what the backend does. Erasing what is not there is
  `E_NOENT` and not a success.
- **The walk stops at six levels** of `drop_tree` and `measure`, like the rest of this system's: a folder made
  by an app is no deeper, and a tree that never ends is an erasing that never ends.

## Where an app can go

An app lives in six places and nowhere else (docs/30). What is not there is not hidden: it
answers `E_INVAL`, because the app must know that it has asked for something that is not its own.

| Path | Read | Write |
|---|---|---|
| `/data/<id>/` | yes | **yes**, and the limit is the disk. **It is where the keyboard models for handwritten letters live** (0.192.71): `/data/handwrite/letters` and `/data/handwrite/symbols`, which the training app writes —its own corner— and the kernel band reads as the system, with the `lib/ink` format at the head of everything (`INK5` since 1.1.78 —fifty-five bytes per sample, the last one the turn the path makes in octants—, `INK4` and `INK3` since 1.1.47 —thirty-one bytes per sample, the last twelve the direction of each stroke— and `INK2` since 0.195.0, with the size of the grid and of each sample. **An `INK4` is still read** —its fifty-four bytes are the first fifty-four of an `INK5`—, that is, what a person had learned is not lost: the old samples do not know the turn and do not count in that part of the distance, and the ones added afterwards do carry it. `INK3` and `INK2` are refused, because an older sample read with today's bytes is a drawing of nothing) |
| `/cfg/` | yes, its `cfg/<id>/` | **yes**, its `cfg/<id>/` |
| `/rtc` | yes | **yes**: it is raw memory and **whoever writes there decides the format** |
| `/fram` | yes | **yes**, for the same reason: raw memory and the app decides the format |
| `/res/` | yes, its `apps/<id>/res/` | no: what an app carries is static |
| `/apps/` | yes | no |
| `/fonts/` | yes: the disk's faces (`res/fonts/`), the card's (`fonts/`) and the app's (`apps/<id>/fonts/`) | no: a face belongs to the board and not to an app |
| `/sd/` | yes | no |
| `/littlefs/`, `/nvs/` — the system's units | **no** | no |
| `/data/<other>/` | no | no |
| **the path the prompt has named for it** (0.65.0) | **yes** | **yes** |
| **the whole disk, for an administrator app** (0.190.257) | **yes**, every mount | **yes**, where the mount is writable |

**And the reader keeps the books' annotations there** (1.1.48, docs/46 C17): `/data/reader/notes/<book path>`, one file per
book with one line per annotation —`v1`, the chapter, the two bytes, the type, the second in which it was made, the selected text and the note,
separated by tabs and with the tab and the line break escaped—. **The name is the book's path with whatever a file system
does not want turned into a `_`** (`littlefs_epub_la-vaca-cega.epub`), that is, two books with the same name in two folders are
two files. **They belong to the app and not to the book on purpose**: a book can be on the card and can be read-only, and what a
person has underlined is theirs and must survive taking the card out and putting it back.

**And the reader keeps how it wants to read there** (1.1.48, docs/46 C18 and C21): `/data/reader/foot.txt` is what is read under the sheet
—one line of words: `chapter,progress`— and `/data/reader/layout.txt` the settings of all the books, `margin`, `body` and `title`
in a line of `name=value`; a book that has its own keeps them at `/data/reader/books/<path>`, with the same key as the
annotations. **The foot belongs to the app and the margin to the book**: what is read under the sheet does not change because one changes book
and what a book needs does, and what a book does not say is what the file of all of them says.

**The image carries the weather app's file to `/data`** (0.197.5, the owner: *"Make the script that mounts the T5S3 and
the M5Paper image have a copy of the file at /data/weather/openweather.txt and the .gitignore just in case"*):
`tools/make_disk.py` copies `apps/weather/res/openweather.txt` —what a person writes and the repository does not keep— to
`data/weather/openweather.txt` of the disk it mounts, that is, on the board it is **`/data/weather/openweather.txt`** when `/data` is
the flash. **It is copied and not linked** (an image with a link to the repository is not an image) and **it only goes to the disk that carries
the app** (a key does not travel to a board where there is nothing to read it). The build line says it without saying its content:
`the weather config at data/weather/openweather.txt`. With a card, `/data` is the card and the file is a matter for whoever has it in
hand; and the file also travels inside the app, at `/apps/weather/res/openweather.txt`, which is the second place where the app looks for it
(docs/30, docs/40, docs/80).

**And what an old response is worth is moved inside the same mount** (0.200.53): the weather app's history
(`/data/weather/history/`, docs/40) is made with `fs.rename` and not with a copy, and that is only the same disk because the folder and
the file are **on the same mount** —an `fs.rename` that changes disk answers `E_INVAL` and copies nothing (0.65.0)—. That is,
a shelf is a folder inside the app's ground and not another mount, even if it is the card that changes when
`/data` follows `cfg`.

**Moving files around from the prompt** (0.197.3, the owner: *"implement "mv" and "cp" in the shell to be able to move files around"* and right after
*"and the mkdir"*): until today the prompt read —`cat`, `hexdump`, `ls`— and moved nothing, that is, changing a file's folder
asked for an app or the cable. Now there is **`mkdir <path>`** (and the folders of the path, as a write does), **`cp [-r] <source>
<target>`** and **`mv <source> <target>`**, and the permissions are exactly those of the table above and no others: it is read from where it can
be read —another app's corner is not— and it is written only where `vfs::is_writable` says yes, that is, `/apps`, `/res` and `/fonts`
can be copied **outwards** and cannot be written into. A target that is a folder means "inside, with the name it
had", a folder asks for **`-r`** and the refusal says the word that would do it, and **what cannot be erased is not moved**: an
`mv` from a read-only disk is refused and says that what can be done is `cp`, because a copy that leaves two equal things
on two disks is worse than a refusal. Inside the same disk a move is **a rename** —and the card's target
is erased first, which is what POSIX does on its own and FatFs does not (0.190.25)—, and between two units it is a copy with the source erased at
the end. A copy goes in windows of 512 B and **leaves no half copy**: the target is erased if the read or the write fail
(docs/30, docs/75).

**And `/data/<id>/` is what makes it possible to save a secret without any new door** (0.190.258): the row follows the preferred
disk, that is, **an app's ground is on the card when there is one** and on the flash when not, and an app that must live in a
specific place can ask it instead of guessing —`fs.mounts()` says `sd` or `littlefs` in the `/data` row, and what the
`password` app does is write nothing there if the answer is not the card, because a password vault that lives in one place or
another depending on the day is a vault someone leaves behind (docs/45)—. **Removing an app does not take its ground with it**:
`/data/<id>` stays (`apps.cpp`), and that is what makes reinstalling an app not lose what was inside.

**And the bottom row is the door of the disk browser** (0.190.257, the owner: *"reuse "admin": true, the administrator
package"*): the manifest's `admin` permission gives the page the `admin` table of docs/30 **and** the authority of the
prompt over the tree —`fs.list`, `fs.stat`, `fs.read`, `fs.write`, `fs.mkdir`, `fs.remove`, `fs.rename`, `fs.space` and
`fs.open` on any mount—, which is what the app `files` needs to be a file manager at all. It is one door and not a model
change: `/nvs` is read-only in the mount table and stays read-only, an app that is not an administrator keeps the six places
above, and the path the prompt named is still a grant for the app that was given it (docs/30, docs/40). **`/cfg` and `/res`
are the tree's for an administrator**: the two aliases that every app has are its own room, and a page that walks the disk has
to see the disk —`/cfg/files/settings.txt` is where the app of the files keeps its own answer, and it says its name because it
is its own folder and not the room the alias gives it—.

**`/rtc` is not a system unit like `/littlefs` or `/nvs`**, and that is why an app can enter it: it is
memory without a map or keys, and the format is set by the app that writes there (docs/50). It is read with
`cat /rtc` from the prompt and with `fs.read`/`fs.open` from an app, and to write to it there is the handle
(`fs.open` + `write`) or `fs.write` **since 0.65.1**.

**An app's modules are in the app's folder** (8/11, 0.148.0): `require('shelf')` reads
`shelf.lua` from the same folder where the app was installed —the flash, or the card if there is one— and it
is not a path the app writes, because **the app does not know where it is** and the kernel does (`apps::root_of`, the
same function that gives `/res/`). The name is checked by the kernel and not by the interpreter: **it can carry `/`
for a folder inside the app** (`require('pages/chapter')` is `pages/chapter.lua`), **it cannot
go up** (`..`), **it cannot start with `/`** and **it carries no dots** —a dot would be the name of a file
with a dot in one reading of Lua and a folder in another, and a single written rule is worth more than two
guessed ones—. A module is not a new door to the disk: **the name does not leave that app's folder**,
that is, another app's files cannot be reached (docs/20, docs/46 D6).

**`fs.write` over a raw memory goes in place and not to a temporary** (0.65.1): `/rtc` and `/fram` are *one*
file each and there is no `/fram/x.tmp` to write to and then rename, that is, the middle path
gave `E_NOENT` —the `no such file or directory` that was seen when saving to `/fram` with an app (4/11). What it does now
is write the bytes at the beginning and **set the rest of the memory to zero**, because what has been written is
what must be able to be read again; and a write that does not fit whole is `E_NOSPC` and leaves the memory
as it was, because half a changed memory cannot be undone. To look at it, `cat /rtc` if it is text and `hexdump /rtc` if it is
binary: it shows the offset, sixteen bytes in hex and the same sixteen between bars, with a dot wherever the
character cannot be printed.

**There is no quota.** Whatever the disk gives. The 64 KB quota that was there until 31/10 is gone: the Paper
has 11.9 MB of disk and an app that saves a book did not fit in it, and a quota is an arbitrary number
while free space is not. When the disk says no, the write answers `E_NOSPC` and the old
file stays whole.

**And the mounts' flags are not the guarantee of this.** `mounts` shows `ro` on `/apps` and `/res`
because that is what **a person** sees; an app never reaches those paths with the flag, it
reaches them with `fs.*` and the table above. `/littlefs` is `rw` because it is the person's disk, and `/cfg`
too, because it is the door to what the app must be able to save.
## Where an app's resources go

`/res` belongs to the app, and not to the disk: `fs.read('/res/salutacio.txt')` reads
**`apps/<id>/res/salutacio.txt`**, next to the app and on the disk it comes from. The disk's `res/`
(`/littlefs/res/...`) is what a person has left there —example files, the long path test— and an app
**cannot read it**: it is the system's disk and it answers `E_INVAL`, like any
other path that is not its own.

Three things this buys:

- **The resources travel with the app**: `res/` lives inside the app's directory (`apps/<id>/res/`) and goes
  with it. A `res/` shared on the disk cannot go with anybody, and the app reads it **from the
  disk it comes from** through the door: `/res/x` is `/apps/<id>/res/x`, and the path's name already says the disk
  —`/apps/reader/res/x` is the flash and `/apps/*reader/res/x` the card— (0.86.0, 0.88.20, 0.164.0, docs/40).
- **Two apps can have the same file name** without treading on each other, because each one has its own.
- **The path the app writes does not carry its id inside**, which is what makes it possible to copy an app
  from one disk to another without changing its code.

And what it **cannot** do: **write there**. What an app carries is what it is; what changes is saved to
`/cfg/` or to `/data/<id>/`, and `fs.write('/res/x', …)` answers `E_INVAL`. **A download is a write and
follows this same table**: `http.download(url, '/data/<id>/x')` writes there and `http.download(url,
'/sd/x')` answers `E_INVAL`, because a card belongs to the person and not to the app (docs/30). The disk the app reads from is
read-only for it (`/apps` is `ro`), and the rewrite does not change that: it only adds the id.

**The path the person names** (0.65.0). `run editor /littlefs/notes.txt` is an app and a file, and that
file belongs to the person: the app can **read and write it while it lives**, and nothing else of the person's disk. It is not
an open door —`fs.write('/littlefs/altre.txt')` from the same app still says `E_INVAL`— but
the prompt's authority over what the person has written in the command. It is what makes an editor save where it has been
told, and what makes an app that opens a file from another place unable to change it without the prompt
having given it (docs/30). The prompt's word lives in a stack that disappears when the command ends, that
is, the kernel keeps a **copy** of it (`luabind::app_path`).

**An app's images live here and are read with `ui.image`** (0.63.0, docs/30): the path is the
app's (`/res/plan.png`), the system opens it with the same policy as `fs.read` and decodes it row by row
inside the canvas. The reader carries **one image of each family the system reads** in
`data/res`, and each one shows what that format knows how to do: `photo.jpg` (a photograph),
`poster.bmp` (flat ink in 24 bits), `logo8.bmp` (eight inks in a palette of 8), `cartoon.gif` (a
palette and a transparent corner), `icon.ico` (an icon with alpha), `lines.png` (thin lines, which it does not
smear), `shades.pgm` and `colours.ppm` (two gradients) and `checks.pbm` (one bit). The **same plan in six formats**
—what proves that the six decoders give the same pixels— lives with the tests, at
`test/test_img/data/plan.*`, because a test wants them to be equal and a page wants them to be different. An
image is a file of up to **2 MB** and what the decoder needs on top of that —what inflates from a
PNG, the band of a JPEG— goes and comes back with the drawing: nothing stays in the heap (docs/75).

And this has a consequence for `open`: **a file passed to an app must be one the app
can read** —the card (`/sd/…`) or a place of its own—. The disk's example files
(`/littlefs/res/…`, those of `data/res/`) are for `cat`; `open res/hola.txt` finds the app by
the extension and then the app cannot read it, because the `/res` it sees is its own.

## Where an app's cfg is saved

`/cfg` is a **virtual directory**: it is not a disk, it is a door. Behind it there is `cfg/<id>/` on a
unit, and the system chooses which unit, not the app:

| | |
|---|---|
| What the app sees | `/cfg/` → it is its `cfg/<id>/`, and nothing more |
| Where it really is, by default | the **card** if there is one in the slot; if not, the flash |
| How the person knows | `cfg` on the console, or `fs.cfg()` from Lua: `{unit="sd"\|"littlefs", dir="/sd/cfg/<id>"}` |
| How it is changed | `cfg sd` / `cfg littlefs` / `cfg auto`, or `fs.cfg("sd")` |
| Where the choice is saved | in the NVS, `cfg/unit`, so it survives a boot |
| What else goes there | **the apps that are installed** (0.86.0): `repo install <app>` downloads them to `apps/` of the chosen unit, and `cfg` says it (`apps install into: /sd/apps`) |

**The keyboard is another system setting and lives at the same door** (0.93.0): `cfg keyboard` says which
one there is and which ones there are, and `cfg keyboard qwerty`, `cfg keyboard azerty` or `cfg keyboard serial` chooses one. The choice goes to the NVS
(`cfg/keyboard`) and the boot reads it; a name this build does not have is refused with the list and does not change
what was there. It is not an app's cfg: it is the whole system's, like the unit, and that is why the console's
`cfg` shows it with the rest of the settings (docs/30, docs/90).

**And the boot drawing's word is the system's third setting** (0.115.0): `cfg boot` gives its
list with the image the disk has for the word and marks the one that comes out now, and `cfg boot boot` saves it. **Since
0.178.5 there is a single word** —`boot`— because the drawing that comes out is chosen by itself among the ones the disk carries
(`boot-2.bmp`, `boot-3.bmp`, `boot-5.bmp`, docs/50), and `cfg boot` shows **which one would come out now**; `boot-alt` and
its image are in the project's history and a `cfg boot boot-alt` is refused like any word this build
does not have. It goes to the NVS (`cfg/boot`) and the boot reads it **before drawing anything**, which is the reason for being of this
setting: the boot drawing is the first thing seen. It is a **word** and not a path —what is saved is a word
of the splash world, and a path would let a setting open any file at the board's first breath—, and a
word this build does not have is refused where it is written, with the list, without touching what was there (docs/30,
docs/50).

**And the app that comes up by itself at boot is the system's fourth setting** (0.119.0): `cfg home` says which one it is (and which is
the board's default value), `cfg home <id>` chooses one and `cfg home none` leaves the prompt again. The key
is `cfg/home` in the NVS and the default value **comes from the build**, not from the store: `platformio.ini` gives each board its
own with `-D LUNOK_HOME_APP="<id>"` (empty in all the environments of this tree, so nothing changes for whoever does not
ask for it). A name that the apps door does not present is refused where it is written, and a name the disk has lost
—a card that is not there, an app that has been erased— is a line in the log and the prompt: the board does not stay there starting an
app that is not there (docs/30, docs/40, docs/90).

**And the calendar has one more setting, which is the system's and not an app's** (0.170.0): `cfg week monday|sunday` —or
`time.week` from Lua— with the key `cfg/week` in the NVS, written with the word a person reads
(`monday`/`sunday`) and read **before the first page**, because `ui.month` and an app's calendar must count the
same. The rule and what the setting moves are in docs/60, and the calls in docs/30. **The leap day is not there** (0.192.57): a
leap year is counted from the date, that is, there is no `cfg/leap` key to read —and `cfg::boot` erases the one an
earlier build left, which is the only thing this system still does with that name (docs/60).

**And the fifth setting is the strangest of all, because it is not a preference but a latency** (0.174.7): `cfg turn
<n>` says how many Lua instructions a turn of the app is worth before the kernel takes it back for the screen, the keys and the
radio. It lives in `cfg/turn` as the **decimal text** a person reads (`20000`) and the number is used by
`luabind`, which is the module that counts it; the door only keeps the choice and puts it there at boot (as `cfg tz` does
with the clock). The stock value is **20 000** —ten blocks of two thousand— and what is saved is what stays in force, which
is the whole block above: asking for 20 001 leaves 22 000 and `cfg turn` says the real number. Why that number and
why its ceiling are in docs/20 and docs/75.

**And the sixth setting is the cursor's rhythm** (0.189.34, the owner: *"Create a new cfg option called "cursor delay"
Stretch the cursor blink to 850 millis. This value is common to all the cursors of the system"*): `cfg cursor delay
[<ms>]` is the time the ink block lasts before it turns over, and it is **a single number for all the cursors** —the box
of one line, the one of several, the shell's terminal and the note of the punch clock— because two cursors on the same screen cannot
turn over at two speeds. It lives in `cfg/cursor` as the decimal text a person reads (`850`) and the number is used by
`luabind`, which is the module that has the cursor's clock: the door only keeps the choice and puts it there at
boot, exactly like `cfg turn`. The stock value is **850 ms** (it was 700) and the range goes from 100 to 5 000: below that,
a page drawn for nobody; above it, a cursor that looks dead (docs/30, docs/50).

**The two temporary files of an installation** (0.88.9): while it downloads, `repo install` leaves inside the
working directory the listing of the folder it is reading (`.listing.json`) and the plan of the folders
that are missing (`.folders`, one line per folder with the path it has inside the app). Both disappear
when the install ends, and also when it fails halfway.
**And the app has no name until it is whole** (0.88.14): everything that downloads goes to `apps/.<id>.install` and only
at the end is the whole directory renamed to `apps/<id>`; if the chain dies on the fifth file of nine, the
working directory is erased whole and the app that was there —if there was one— stays intact, because
before that it is moved to `apps/<id>.old` and put back if the last move fails. It is what makes `apps`
never count half an app: the name is what says the app is there and not a file inside.

Three things this buys that were not there before:

- **The card is a person's disk**: it can be taken out, put in another device and brought back. An app
  that saves its configuration to the card takes it with it. That is why the card goes first.
- **Fallback said out loud**: `cfg` with the `sd` preference and without a card leaves a `cfg: no card;
  the settings go to the flash` in the log and goes to the flash. What it never does is save it in one place and
  say another.
- **A unit that is not there is refused**: `fs.cfg("sd")` without a card returns `nil` and `E_UNAVAIL`;
  `cfg sd` without a card says `cfg: there is no card`. An accepted and ignored preference would leave
  the person trusting a card that is not there.

**The door is not a crack.** `/cfg` is repointed to a row of the mount table, and the path
is rewritten to `/cfg/<id>/` **before** resolving it: an app cannot reach `/cfg/<other>/` because
there is no name with which to ask for it, and a `..` is refused as in the rest of the system (test
`test_the_settings_of_an_app_go_behind_the_door_of_cfg`). **The console does see the whole `/cfg`**:
whoever writes in the shell is not an app and has no id, so `ls cfg` is everybody's `cfg/`, and that is how
one must be able to look at what each one has saved.

What it does **not** do yet: split itself between two units (all of an app's cfg lives in a single one) or
change unit with the files inside — changing unit does not move the files that are already there, and that
is what makes `cfg auto` with a new card start with an empty `cfg/<id>/`.

## Seeing the mounts and the space (30/10)

The console's `mounts` command says, for each mount, the type, whether it is writable and **how much space
is left**. Today's rows, in the order they come out:

| Row | Writable | What it says about the space |
|---|---|---|
| `/littlefs` | **yes** | bytes: the person's disk |
| `/apps` | no | the same bytes, it is the same disk |
| `/res` | no | the same bytes |
| `/data` | **yes** | the bytes of the unit where the door is open —the card or the flash—, and the type says which one it is (0.190.8) |
| `/sd` | **yes** | bytes of the card: on the Paper with a card in the slot, in the emulator with `--sd` and a model with a slot |
| `/rtc` | **yes** | bytes: **a single file** of 7 168 B, the chip's RTC memory (docs/50). It has no entries |
| `/fram` | **yes** | bytes: **a single file** of 256 B, the Paper's FM24C02; it is only there if the chip answers (docs/50) |
| `/nvs` | no | **entries** (`entries N of M`), because the store has no bytes |
| `/cfg` | **yes** | the bytes of the unit where the door is open, and the type says which one it is |

Two of the numbers M4 asks for come out of here (free space after `uploadfs`), and the third
(the time of an atomic write) is given by an app that counts the milliseconds of its `fs.write` with
`sys.time_ms()`.

## What the backend says when the file is not there (30/10)

Measured on the board: `cat` of a file that does not exist brought out a line from the IDF before the
kernel's message:

```
[  5349][E][vfs_api.cpp:105] open(): /littlefs/apps/nope/app.lua does not exist, no permits for creation
cannot read: /apps/nope/app.lua
```

**It is the Arduino core, not ours**: the core's `VFSImpl::open` (arduino-esp32 2.0.x) writes this
error for **any** file that is not there, even if it is opened in mode `"r"` — the code looks at whether the
file is on disk, and if it is not, it falls to the log line without looking at the mode. The answer is not
silencing the log: it is **not opening what is not there**.

- `vfs::read_file` asks first (`stat`) and does not call the backend. **The question is not an error.**
- `fs.open` of a path that is not there answers `E_NOENT` **without opening**, and that is why `E_NOENT` and
  `E_NO_HANDLES` can never be confused.
- `cat` looks first and says what happens: `no such file: …`, `that is not a file: …` or `cannot read: …`,
  and **returns false** when it has not been able to read, which is what makes a failed command come out with code 1.
- **And `serial send` uses all three** (0.192.61): `serial send <path>` looks first, says `no such file: …` with the
  hint above, `that is not a file: …` for a folder and `cannot read: …` when the backend says no, and **opens the file
  before taking the serial port** —a lock wrapped around a file that cannot be read is a silence for nothing—. What
  comes out goes **byte by byte** over the cable and without the code filter: a file is not a page (docs/30, docs/50).
- **`ls` asks the same question** (0.86.1): `no such directory: <path>` when it is not there, and **the hint of
  where there is something** —`/sd has: apps` when `/sd/app/…` has been written—, which is what makes one find
  the missing letter. `ls` of a file lists it with the name and the size, and a real read error
  —not a path that is not there— is what still says `cannot list: …`. The hint is what there is and not a
  guess: eight names and that is it, and the rest counted.

The only thing about this change that cannot be seen in a native test is the **noise**, because the log belongs
to the board: it is checked with the serial port trace. **Checked on the board on 30/10**: `cat` of a
file that is there (an app of the disk) and of one that is not (`no-hi-es.txt` → `no such file: no-hi-es.txt`)
come out **without any `[E]` line from the IDF**.

## A file's time (0.199.0)

`fs.stat` and `fs.list` carry `mtime` from the first day, and until 0.199.0 the binding put a fixed zero there —*"mtime: no
backend gives one yet"*— and the flash backend too: no app could know whether a response it had on the disk was from yesterday.
Now the time given is the disk's, and that is it:

- **The flash saves it**: the component that mounts it (`joltwallet/littlefs`) carries `LITTLEFS_USE_MTIME` on and the VFS gives it back
  as `st_mtime`, that is, `lib/hal_esp32/src/storage.cpp` passes it as it arrives; the card already gave it and its FAT
  too.
- **What has none says zero**, and a zero means "nobody knows" and not "very old": the RTC RAM and `/nvs` have no file
  clock, and an app that decides with the age must read the zero as the case of knowing nothing (docs/30).
- **The time is the board's clock's when it was written**: a board without synchronised time writes the file with
  the time it has, and what makes a daily refresh come back is that this time is the right one (docs/60).
- **It costs no new operation**: it is what the disk's `stat` already answered and what was being thrown away.

## `fs.mounts` and `fs.space` (30/10)

The app can see what is mounted, but **space is a question apart**:

- `fs.mounts()` returns `{path, type, writable}` of each mount, without touching any backend. `/apps` and
  `/res` are the **same partition** as `/littlefs` and say so: two names, one disk. **`/data` is too
  when there is no card** (0.190.8): with a card in the slot it is `sd/data`, and the row says `sd`. `/cfg`
  and `/data` follow the preferred disk, and the row's `type` says where they have ended up (`cfg` without arguments says it
  in words, and `mounts` is the VFS's answer).
- `fs.space(path)` asks for the space and **walks the file system**: it is the one that costs (the measurement
  that brought the write down from 247 to 83 ms was taking it out of the happy path). It reports nothing
  when the backend does not know: `nil` and `E_UNSUPPORTED`, which is not the same as "there is no space left".
- **To see it by hand**: `mounts` lists the mounts and asks for the space of each one, so it shows
  the cost: four names of the same partition are four walks.
- In the **emulator** the disk is not the PC's either: the flash is worth what the board's partition table says
  (0x0E0000 = 917 504 B on the Atom, 0xBE0000 = 12 451 840 B on the Paper) and the used part is what the
  files add up to, with whatever is left on the PC as a ceiling; the card is worth 16 GB and the free part is the PC's, and
  what is missing up to 16 GB comes out as used. They are the same figures as on the board (31/10,
  measured in the emulator and in `docs/85`).
- **And what it costs to read there is the device's and not one number for everything** (1/11): in the emulator, the flash
  pays blocks of 4 KB and the 45 ms of erasing the sector of a write, the card sectors of 512 B and the
  FRAM **90 µs per byte**, with the table in `emu/disk.h` (docs/85). The NVS is a partition of the flash and
  pays the same, and the RTC RAM pays nothing because it is RAM.
- `fs.mounts` and `fs.space` are not a single call because an app that only wants the list must not
  pay for the walk.

## Paths with spaces go in quotes (30/10)

`cat`, `ls` and `open` split the argument with **a single tokeniser** (`split_words` in `shell.cpp`), and
inside double quotes spaces split nothing:

```
lunok> cat "res/el meu fitxer.txt"
lunok> open "res/el meu fitxer.txt"
lunok> open txt "res/el meu fitxer.txt"
```

- **There are no escapes**: a quote is a quote. A path with quotes in the name cannot be written, and it is
  said like that instead of inventing a syntax.
- **A badly written line is refused with words, not halfway**: an open quote, or more words than
  the command accepts, gives `bad line: …` and `a path with spaces goes in quotes`, and **nothing is
  asked** (the trace of an `open` without quotes is the witness: no `which one?`).
- **`run` does not need it**: an app identifier carries no spaces or quotes.
- **Change of behaviour, said**: before, `open <app> <path>` took **the rest of the line** as the
  path, so a path with spaces went in without quotes and without anybody having decided it; and
  `open <path with spaces>` split the path into app and path. Now the three commands split the same way and the
  path with spaces goes in quotes, also when the app is named. One rule instead of two.
- **The long path and the path with spaces are the same problem** and have the same answer: what
  arrives whole to the app is the text between quotes, not a copy in a small buffer.

## Eight open files and that is it (30/10)

`fs.open` gives an object with a **handle**; the kernel carries eight, which is the same number as the
HAL's pool. The ninth gives **`E_NO_HANDLES`**.

- **The pool is shared**: `fs.read` and `fs.write` also open and close a file inside. With eight
  files open by the app, a whole read does not fit until one is closed. It is a consequence
  of the design (a single pool, no hidden reservation) and it must be said.
- **The size is asked when opening** and carried apart: the backend does not say the size of an open file, and
  the writes update it. `f:seek("end")` uses that number.
- **To see it by hand**: `lua` and `fs.open` with one write, three reads, a `seek` backwards and the
  ninth handle refused. A test does it and checks it.
- **An opening error does not lie**: if the file is there and does not open, it is `E_NO_HANDLES`, not
  `E_NOENT`. It was seen with a break made with nine slots in the kernel pool: the ninth reached the
  HAL's pool and the error said "no such file".
## Reading a file: the window (31/10)

The Lua API (`docs/30`) reads like this:

- `fs.read`, `fs.read_at` and `file:read` ask for the content **in spans of 512 B** and put it into
  a Lua string. The file is never whole in a C buffer, and the window lives on the stack: **it adds
  no static RAM**.
- **There is no size ceiling.** A file of 15 000 B is read in one go, and the string grows on the
  interpreter's heap; the limit is the memory the app has (docs/75). What does not fit is read in
  spans with `fs.open`.
- Measured with a fake file system: 5 000 B are read in **10 calls** and the biggest asks for
  **512 B** (`test_fs_read_uses_a_window_of_512_bytes`). Breaking that is changing the window to 4 096:
  the test falls with "Expected 10 Was 2".
- `file:read("*l")` uses the same window and, when the span that carries the line break also carries
  the beginning of the next one, **gives back** what is left over with `file_seek`. Before, it read
  byte by byte (one disk call per byte) and cut the line at 256 B without saying so.

Whoever connects the two sides: the kernel knows the VFS and the interpreter does not, so at boot it
passes it four operations (`read_at`, `size`, `is_dir`, `list`). Without them, `fs.*` answers
`E_UNSUPPORTED`; it is what makes it possible to test the module with a fake file system and count windows.

## Writing: atomic, with ground and without quota (31/10)

- **Atomic**: `fs.write` writes `<path>.tmp` next to it, closes it and **renames** it to the good place. If
  the write dies halfway, the temporary is erased and the old file has not been touched. Both backends already
  knew `rename` and `space` since M0, so there is nothing new underneath.
- **App ground**: an app writes only inside `/data/<id>/`, and nothing else (the table above). A path to
  `/data/<other>` gives **`E_INVAL`** (not `E_NOENT`: it is not about asking what is inside).
- **No quota: the limit is the disk.** Until 31/10 there were 64 KB per app counting its
  files, and it was taken out because the number was arbitrary and left out precisely the case this board
  wants (an app that saves a book). `E_NOSPC` comes out when the disk says no, with the old
  file whole.

**Cost of an atomic write, measured on the ATOM on 30/10** with an app that wrote 20 bytes there, in
steady state: **83 ms**, and the breakdown the system gave at that moment was:

| Part | Cost | What it is |
|---|---|---|
| quota | **15 ms** | Listing the app's ground to add up its use — **this step is no longer there** |
| prep | **5 ms** | The `stat` of the target and the temporary's name |
| disk | **62 ms** | Creating the file, writing, closing and renaming: it is LittleFS and it is not ours |

With the quota out, this same write should go down about **15 ms**, and **still to be measured again**
on the board: the log line now is `fs: write N B in M ms` and it only gives the total.

**The first version did 247**, and it was our fault: the device's free space was queried on
every write, and on the ESP32 that means walking the whole file system (**176 ms**). Now
the space is only asked **when a write fails**, which is when `E_NOSPC` must be told apart from another
error. A write that fits does not need to know.
- **The path creates itself**: writing inside the ground creates the missing directories, and `fs.mkdir`
  of a directory that is already there is not an error.

Consequence that must be said: since the VM's ceiling is **64 KB**, a single Lua string cannot
be bigger than that. A big file is written **in spans** with `fs.open` and `file:write`, which goes
writing what it is given and does not need the whole file anywhere (docs/30).

**Asking whether a path is there must not make noise.** On the ATOM, `LittleFS.exists()` opens the file for
reading, and the IDF lets out `[E][vfs_api.cpp] open(): … does not exist, no permits for creation` for
a path that simply is not there yet — which is the system's normal question. The `stat` of the ATOM port
uses POSIX's `stat()`, which goes through the same VFS and opens nothing. It was seen with
an app that wrote its first file on 30/10: two error lines.

**And the two worlds do not speak the same path.** `LittleFS.open()` receives paths **relative to the mount
point** (`/apps/editor/editor.lua`), while the POSIX calls go through the system VFS and want
the **whole** path (`/littlefs/apps/editor/editor.lua`). On 30/10 the new `stat` left out the prefix and
the board said `apps: 0 found` with all the directories listing themselves: the files were there and the `stat`
was looking for them in the wrong place. The port has `kMountPoint` and puts it in front; any new POSIX call
that appears there must use it.

## Deflate, read backwards (1/11, 0.38.0)

A **zip is the format an epub travels in**, and what it carries inside is compressed with **deflate** (RFC 1951).
`lib/inflate` is the decompressor, and it has nothing more: on a board that reads, compressing is of no use.

| Call | What it does |
|---|---|
| `inflate::raw(in, in_len, out, cap, written)` | **Bare** deflate, which is what is inside a zip entry |
| `inflate::zlib(in, in_len, out, cap, written)` | The **zlib wrapper** (RFC 1950) with the two header bytes and the Adler-32 — it is what a `.woff` carries |
| `inflate::adler32(data, len, seed)` | The zlib checksum, which can be done in spans |
| `inflate::crc32(data, len, seed)` | The zip one, for the name and for the bytes of an entry |
| Result | `kOk`, `kTruncated`, `kBadData`, `kNoRoom`, `kAdler` |

**The format, in four things one must know**

1. **The bits go from least significant to most significant**, but the Huffman codes are read backwards
   inside those bits. It is the number one trap of the format and that is why the reader has a single `take()` and a single
   table path.
2. **Three kinds of block**, and all three are in the same loop: `stored` (the bytes as they are, with the length and
   its complement), **fixed table** (the lengths the format fixes: 8, 9, 7 and 8 bits for the literals and 5 for the
   distances) and **dynamic table** (the lengths come in the stream, compressed themselves with a third
   table and the code 16/17/18 for the repetitions).
3. **The tables are canonical**: they are built by counting codes per length and putting the symbols in order.
   An **over-subscribed** table cannot be decoded and is refused; an incomplete one too, because it means
   that the stream is missing codes.
4. **The 258 and the 285**: the lengths from 3 to 258 are told with 29 codes (257 to 285) and the last four carry
   extra bits; the distances, with 30 codes and up to 13 extra bits.

**The three decisions of this implementation, and why**

- **No reservation of its own, and the window is the output buffer.** A deflate distance only looks backwards
  to what has already been written, that is, the block being written *is* the 32 KB window, and a second one is not needed.
  The caller gives the block and says its size (a zip entry says it in its header).
- **A distance beyond the beginning of what has been written is a broken stream** and it is refused with
  `kBadData`, memory from before the block is not read.
- **The tables are static and not on the stack**: a table is 608 bytes and a block uses three, and the `loopTask`'s stack
  is 8 KB (docs/50). A stream is read at once, like all the other readers here.
- **The two checksums can be done in spans** (`seed`), which is what a zip needs to check an
  entry while it decompresses it.

**How it is tested**: `test/test_inflate/` with **bytes the real zlib has compressed** and not invented ones —the same
sentence in a dynamic block, in a fixed block and in a `stored` block, the wrapper with the right Adler and with one bit changed, a
truncated stream, a fourth type of block that does not exist, a `stored` that lies with the length, an output
too small— and the two checksums with the usual values (`adler32("Wikipedia") = 0x11E60398`,
`crc32("123456789") = 0xCBF43926`).

## LZ4 for the compressed atlases

The sprites of the tile packs are packed in RLE2 atlases, and an atlas is stored compressed with **LZ4** (the
block format, not the frame) when that makes it smaller: the `LZ4A` container of docs/30. `lib/lz4` is the
decompressor and it has nothing more: on a board that reads, compressing is of no use, and the compressor is
`tools/lz4_block.py` on the host.

| Call | What it does |
|---|---|
| `lz4::block(in, in_len, out, cap, written)` | A raw LZ4 block into the caller's output: the window is what has been written there |
| Result | `kOk`, `kTruncated`, `kBadData`, `kNoRoom` |

A block has no header and no checksum: the caller knows how many bytes it unpacks to (the `LZ4A` header of the
atlas says it) and the output is a block of its own, so nothing here allocates and there is no table or window
on the stack. **How an atlas is unpacked**: `img::decode_rle2_crop` and `img::decode` see the `LZ4A` magic, unpack
at the start of the scratch and read the RLE2 picture in the piece after it (docs/30, docs/75). **How it is
tested**: `test/test_lz4/` with blocks that `tools/lz4_block.py` wrote — literals, matches, an overlapping match
and the 255-valued lengths — and the refused ones: a block cut short, a zero offset, an offset before the start,
an output too small and no input at all.

## The zip container (7/11, 0.126.0)

A zip has three parts and the reader walks **both ends** of it: a local header and a stream for each
entry, a **central directory** at the end with one record per entry (the name, the method, the two sizes, the
checksum and where the local header is), and a **record that closes it** with how many there are and where the
directory starts. A book of ten megabytes opens in three reads.

| Call | What it does |
|---|---|
| `zip::Archive::open(source, table, cap, count)` | Reads the final record and the directory, and fills the caller's table of entries |
| `archive.find(name)` | The index of the entry with that name, or -1 |
| `archive.at(i)` | The entry: `name`, `size`, `packed`, `local`, `crc`, `method`, `flags`, `dir` |
| `archive.extract(i, out, cap, written, packed, packed_cap)` | One whole entry, into a block of the caller |
| Result | `kOk`, `kNotAZip`, `kSplit`, `kZip64`, `kDirectory`, `kNoRoom`, `kBadData`, `kEncrypted`, `kMethod`, `kCrc` |

**The five rules the format costs to learn**

1. **The final record is looked for from the end**, not from the beginning: behind it there can be up to
   65 535 bytes of comment, and the copy that counts is **the last one**.
2. **The length of the comment must end exactly at the end of the file.** Four bytes inside a
   comment are also the signature; what tells a record from a coincidence is the count.
3. **The central directory is the only truth.** A local header can lie —there are writers that put
   zeros there and a data descriptor after the stream—, that is, the sizes come from the directory and the
   local header only serves to find where the stream starts.
4. **A `stored` entry with the two sizes different is broken**: stored means the bytes are the
   bytes.
5. **The deflate window is the output block**, and that is why `inflate::raw` is one pass: the compressed bytes
   are copied to a block of the caller and the result goes to the other one.

**And what allocates nothing**: the table of entries and the stream's block are the caller's, because this runs under
an app's interpreter and under the `loopTask`'s 8 KB stack (docs/46, A7). The only thing of its own is the window of
the search for the final record, **static** and of one kilobyte, and that is why there is one zip open at a time in this
system.

**What is refused, and why**: a zip split into volumes, **ZIP64** (a 64-bit offset in a file that
fits on this board is a file someone has cut), an **encrypted** entry (DRM is another problem), a
method that is not `stored` or `deflate`, a name of more than 127 bytes, an entry of more than two gigabytes, a
stream that inflates to something other than what its header promises, and a **checksum that does not match** (a
card with a bad block gives exactly that).

**How it is tested**: `test/test_zip/` with a zip **built byte by byte inside the test** —a folder, a
`mimetype` stored and a chapter deflated with a stream the real zlib has made—, a comment with a signature
inside, and each refusal with its patched file where the number lives.

**The epub layer is already there** (0.120.0 and beyond): `lib/epub` is the zip, the OPF, the XHTML and the paginator, and the
open book is what the reader reads every day —the plan and what is left of each phase are in
[docs/46](46-epub-engine-and-port.md)—.

## Typical errors

| Code | When |
|---|---|
| `E_NOENT` | The path is not there, or the volume is not mounted |
| `E_NO_HANDLES` | The pool of 8 is full |
| `E_TOOBIG` | A path or a name that does not fit (reads no longer have a ceiling, docs/70) |
| `E_UNSUPPORTED` | Operation the backend does not know how to do (appending to `/nvs`, for example) |
| `E_INVAL` | Badly formed path, with `..` or too long |
| `E_IO` | The backend has failed (card out, bad sector) |

**Renaming on a card does not replace** (0.190.25): `fs.write` writes next to it and renames to its place, which is what makes
a broken write not leave half a file. In POSIX that is `rename()` and it replaces the target; in **FatFs** `f_rename` answers
`FR_EXIST` when the name is already there —it registers a new object and the folder says no—, that is, **the first write of a
file went well and all the following ones failed** (the Clock's `run.txt`, the 2048 board, the Battery's log). The
symptom was an `E_IO` with no disk line behind it, because neither the opening nor the writing failed: what failed was
the third pass. Now the rename is tried, and if the disk refuses it the target is removed and it is tried again —with the window of a
rename, which is the price of saving for real—. **Since 0.190.154 this happens inside the disk itself**: `SdCard::rename` makes the
second attempt when FatFs answers `EEXIST` and **says nothing if the second attempt goes well**, because a line on every save of a board
that works is a line nobody reads (the owner, with the Battery app: *"cannot rename /sd/data/battery/samples.txt.tmp to
/sd/data/battery/samples.txt: errno 17"*). The kernel still has the same remedy as a net for a disk that behaves like
FatFs; what it no longer does is announce something the disk has solved by itself. The three passes of the card say their `errno`
when they fail for real.

**`E_IO` and not `E_UNSUPPORTED`** (0.190.24): a write that fails with room on the volume is the disk failing, and for a long
time this box said `E_UNSUPPORTED` —"the file system does not do that"— for a card that had refused
the opening. What says why is the disk's layer: `[W][SD] cannot open /sd/data/clock/run.txt.tmp for w: errno 28 …` in the
log, with the card's errno and the number of files this mount allows at a time (five, which is what FATFS
accepts). Without that line, an app that cannot save says `E_IO` and the board says nothing more (docs/30, docs/50).

## Flash wear

- LittleFS spreads the writes; even so, writing a lot and in a loop is noticed.
- That is why the log lives in the RAM and the state writes (`fs.write` to `fs.data`) must be done when
  something changes, not on every turn of the loop.
- An app that saves its state inside a loop is wearing out the flash: what must be saved is
  saved when it changes.
- **A log of samples is not a loop** (0.189.145, `Battery`): the app saves its whole log (144 samples,
  about 700 B) **once every ten minutes**, and a sample that is not new is not written there (the minute is what says it, and
  two reads of the same minute are the same sample). They are about 144 writes a day of one block —what LittleFS
  spreads— and it is the price of having the history; what is never done is writing on every turn of the page's loop, which
  with a page that waits 150 ms would be twenty-four thousand writes an hour (docs/45).

## How it is tested

- In the emulator, each mount is a directory of the disk. It can be looked at with `ls` and edited with any
  editor.
- The native tests use RAM memory volumes to check path resolution, the pool,
  the window and the ceilings, without touching any disk.

## The flash image: names of 32 characters at most

The `/littlefs` image is made by `tool-mklittlefs` **1.203.210628** (the one PlatformIO installs for
the ESP32). **The apps are not in `data/`** and, **since 0.118.3, a board's image is the system alone** and a board
that wants apps asks for them in `platformio.ini` (today two ask for them: the Paper, all of the ones that name it, and the Matrix, the
demo of its panel; it is said in "How to add apps to the disk image"): they live in `apps/`, at
the project root, one folder per id, and each environment's disk is mounted by `tools/make_disk.py` in
**`build/disk/<environment>`** and is used by that environment's image: `PROJECT_DATA_DIR` is a single value for the whole
project, and with a single `build/disk` the ATOM build changed the Paper's disk and the emulator's without anybody having
asked for it. **Each build has its own**, and **an image without apps is the system alone**: `res/`, `http/` and `data/`,
**16 files and 130 217 B** (measured on 8/11, see "How to add apps to the disk image"). **The
tests are the exception and they say so**: they create and erase apps on the disk they mount, and writing through a link would write
to the repository, so the `test` environment carries them all and **copied** (`custom_apps_copied = yes`); the emulator
also carries them all (8/11, `custom_apps_in_disk = yes`), **linked**, because it has no board and the filter lets
them all through (docs/85).

**And no build puts apps on the card** (11/11, the owner: *"take the apps out of the SD for now"*): the emulator carries them on the
flash disk and that is it. The directory that is the card (`emulator/sd`, the default value of `--sd`) stays like
a real board's for everything except the Card Kingdom decks, which the emulator build copies to
`emulator/sd/decks/` from `apps/card_kingdom/res/decks/` without their `source/` and `prompt/` (the decks
do not go in littlefs). Between 10/11 and 11/11 the script left **one link per app** there
(`custom_card_apps = emulator/sd`), and the result was that the `apps` door showed each app twice, one per
volume, the card one with the `*` and the word `[card]`, and the launcher had twenty-one cells on two pages
(docs/85). The second copy was taken out; the door knows how to do it if someone puts apps there by hand again.

**Why a board does not carry them by default**: because it is the owner's decision (0.118.3, *"no board must contain apps
in the littlefs when flashing"*) and because an image that carries apps is an image that grows old the day an app is touched,
which is every day. **The exception is asked for by the owner and said in the environment**: the Paper carries all the apps that
name it (`custom_apps_in_disk = yes`, 0.179.16) and the Matrix carries the demo of its panel (`custom_apps = rainbow`,
0.179.19), and neither of the two is a fault of the filter —it is what that build has asked for (docs/40, docs/85)—. Here
there was a size reason with some numbers that **are not from this tree** —*148
files and 418 720 B for `apps/`, with the image leaving two files out*— and they have been withdrawn. **What there is today**:
`apps/` is the **eleven** apps —`about`, `calculator`, `editor`, `home_eink`, `luaperf`, `reader`, `shell`,
`timeclock`, `tz`, `wipe` and `fonts`— and **51 files and 398 951 B** (on 11/11; on 12/11 `rainbow` was added, the
twelfth), and the system's `data/` **29 files and 1 892 888 B** —what the
repository carries: `data/data/` is an app's state and is not in git; the nine files more than on 11/11 are the eight
faces of the OFL and its licence, 217 083 B, docs/30—, of which **1 558 434 B are the three
splash bitmaps** (`data/res/splash/boot-2.bmp`, `boot-3.bmp` and `boot-5.bmp`, 519 478 B each; the whole folder
makes 1 595 456). **The disk's size is not the sum of these two numbers, and whoever says it is `make_disk`**: measured on 9/11, it
wrote *`build/disk/emulator is 2098449 B in 73 files, 11 apps, linked to apps/`* and *`build/disk/m5-paper is
2098449 B in 73 files, 11 apps, linked to apps/`*. **And on the five 4 MB boards these numbers do not fit**: the partition of
`partitions.csv` is **1 441 792 B** and `build/disk/m5-atom` makes **1 892 888 B in 29 files without any app** (measured
on 11/11 with the library of faces inside), that is,
`pio run -e m5-atom -t buildfs` **stops with `this disk does not fit`** as long as the three splash bitmaps are in
`data/` (measured on 9/11; the firmware, without the image, links all the same). **Whether it fits or not is said by
the tool and not by this document**: `make_disk` builds the image with `mklittlefs` —the table's partition, page of
`0x100` and block of `0x1000`— and writes one of two lines on every build, `the tool takes every one of the N files in P
B of partition, so it fits` or **`this disk does not fit`** with how many files it leaves out (`check_it_fits`,
docs/80). The guard is still necessary because the tool leaves the file out and PlatformIO still says SUCCESS.

**The link and not a copy** (measured the same day): `mklittlefs` **follows** a symbolic link to a
directory and the image ends up with the app's file inside (the measurement was made with an app that was there at the time,
`apps/hello/hello.lua`), and the emulator too (`emu_storage` does `stat()` and `S_ISDIR()`, which go behind the link). Thus
there is a single place where an app is edited and there is no copy that grows old (docs/85 has been bitten twice
by this).
## How to add apps to the disk image

**A board's image does not carry apps unless it asks for them** (0.118.3): whoever mounts it puts the system in, and **five build
environments of this tree ask for them** —and the emulator and the tests, which are not a board—, each one for its reason: the Paper and the
**T5S3**, all the ones that name them (0.179.16, and 0.190.80 with the owner: *"put in the T5S3 image the same
programs as the m5paper"*), because the screen already draws there and a board with a page and a card wants the launcher and the apps
inside; the Matrix, the demo of its panel (0.179.19, the owner: *"add this app to the littlefs of only the Atom Matrix
and the atom matrix emulator"*); the ATOM with Bluedroid, the three tones its radio is tested with (`speaker`, `tones` and
`elise`); and the **TimerCamera**, the ones that name it, which are its home app and the photo one (1.0.20, docs/47)—. A build
that must carry apps asks for them, and nothing is done by itself, because an image with the apps inside is an image that
grows old the day an app is touched. Some folders of an app never travel to the disk —`res/shots/`, `res/shoots/`, `res/source/`, `res/sources/` and `res/decks/`— because they are pictures of the shop, the sources an image generator gave or the authoring copy of a deck that lives on the card (docs/41, docs/70):

| In the environment's `platformio.ini` | What goes in |
|---|---|
| (nothing, or `custom_apps_in_disk = no`) | **The system alone**: **29 files and 1 892 888 B** (measured on 11/11 in `data/`). It is what the Lite, the devkit and the T-Koala do — and with the three splash bitmaps in `data/` **it does not fit**: the partition is 1 441 792 B |
| `custom_apps = calculator,reader` | **Those**, and only the ones that name the board: the filter below applies to both options, because carrying an app the kernel would refuse at `run` is an image that lies. A name that stays out **says so** (e.g. `make_disk: there is no app called light, so it stays out`) |
| `custom_apps_in_disk = yes` | **The ones that name the board** by id or by family (`esp32`), which is the same rule the kernel uses to refuse an app at `run` (docs/40). In the emulator and in the tests, which have no board, they are all of `apps/` |
| `custom_apps_exclude = tamagotchi` | **Removes those names** from what either rule above chose, even when the app exists and names the board |
| `custom_apps_without = tamagotchi:res/tiles` | **Leaves those paths out** of the app on the disk while the app itself still travels. The T5S3 environment carries Tamagotchi without its tile packs this way: they live on the card at `/sd/data/tamagotchi/`, and the app asks its own `res/tiles/` first and the card after it. `tools/tamagotchi_card.py` copies the seven `TPK2` packs from `apps/tamagotchi/res/tiles/` to `emulator/sd/data/tamagotchi/` (or the folder given with `--out`), and the card of the board is filled from there. **Dungeon o'clock follows the same rule** (26/12/2026): its nineteen packs are in `apps/dungeon_o_clock/res/tiles/` and out of the T5S3's disk, and they live on the card at `/sd/data/dungeon_o_clock/`. The phone is the exception: its bundle carries the tiles in the disk (`tools/android/make_assets.py`, docs/85) |

```ini
[env:m5-paper-idf]
; a board that stays without a card and must carry every app that names it
custom_apps_in_disk = yes

[env:lilygo-t5s3-idf]
; the same image as the Paper: every app that names the esp32 family (0.190.80), and the page launcher
custom_apps_in_disk = yes
; build_flags:
-DLUNOK_HOME_APP=\"home_eink\"
```

```ini
[env:m5-atom-matrix-idf]
; the demo of the panel, and only that one: the Lite does not carry it (docs/40)
custom_apps = rainbow
```

```sh
pio run -e m5-atom-matrix-idf -t buildfs     # makes the image with this app inside
pio run -e m5-atom-matrix-idf -t uploadfs    # and uploads it
```

**Measured on 12/11**: `make_disk: build/disk/m5-atom-matrix is 29421 B in 7 files, 1 apps, linked to apps/, 26 files of
the boot, of the faces and of the sample book left out (no glass)` and `the tool takes every one of the 7 files in
1441792 B of partition, so it fits`. The 29 421 B are the 28 490 of `rainbow` —8 355 of Lua, the 4 206 icon, its
15 419 master and the manifest— plus the three files of `res/` that `data/` carries.

- **What goes in are links and not copies**: each app of the disk is a link to `apps/<id>` of the repository, that is,
  `-t buildfs` must be done again **after touching an app**; what is uploaded is what was there when the
  image was made. The exception is the `test` environment, which wants them **copied** (`custom_apps_copied = yes`) because it writes to the
  disk it mounts.
- **What there is today, measured on 11/11**: the system alone is **29 files and 1 892 888 B**; the whole `apps/` is
  **51 files and 398 951 B**; the **eleven** apps —`editor`, `calculator`, `about`, `timeclock`, `reader`,
  `home_eink`, `shell`, `luaperf`, `tz`, `wipe` and `fonts`— were all that there was (on 12/11 a twelfth arrived,
  `rainbow`, 28 490 B in four files), that is, the Paper, which carries them all, makes **80 files and
  2 294 790 B** of image, the same as the emulator, which carries them all and adds
  the state of its runs in the same directory. The tests' disk carries the same folders of `apps/`
  **copied**. The disk's two numbers are the ones `make_disk` printed on 11/11, and what makes the
  system grow are the three splash bitmaps (`data/res/splash`): **1 558 434 B** of the 1 892 888, and the whole folder
  1 595 456.
- **How many fit**: the partition of the five 4 MB boards (`partitions.csv`, `0x160000`) is **1 441 792 B**
  and the Paper's (`partitions_16mb.csv`, `0xBE0000`) **12 451 840 B**; the two numbers are from the table and not from a
  measurement. **Whether a load fits is said by the build** and not by this document, with the `check_it_fits` line (below).
- **If it does not fit, the build stops and says so**: `make_disk: **this disk does not fit**: the tool leaves N of the M files
  out of X B, so the image would be short and PlatformIO would say SUCCESS`. The two exits are carrying fewer
  (`custom_apps`) or a bigger `littlefs` partition.
- **A board that carries none does not stay without apps**: `repo install <id>` downloads them to `/apps` of the disk and a
  card in the `slot` is read from `/sd/apps` (docs/40). That is, the clean image is the starting point and not a
  limitation: the app is put on the board when one wants, not when the system is compiled.

**Measured on 30/10** trying the tool directly on test directories in `/tmp`:

| Name length (with extension) | Result |
|---|---|
| 32 characters | it enters the image |
| **33 characters** | `unable to open '<path>.` · `error adding file!` and **the file stays out** |

Each **component** of the path counts separately (each directory and the file), not the whole path: a
long path can be made with nested directories of 32 characters or fewer, which is how the extension
selector is tested with a path of 100 B (`data/res/this-is-the-first-long-part-here/…`).

**The trap**: `pio run -e m5-atom -t buildfs` (and `uploadfs`) **ends with `SUCCESS` even if you have
left files out**. The tool's exit code is 1 and its message comes out on the console, but
PlatformIO does not turn it into an error. That is why the `atom` environment carries `extra_scripts =
pre:tools/check_fs_names.py`, which looks at `data/` before building the image and **makes the command fail**
if any name goes over 32 characters, with the name and the characters it has. Without this check, the
file simply never reached the board.

Checked on 30/10 on the same machine: a `data/res/aaa…a.txt` of **44 characters** brings out
`[FAILED]` with code 1 and the whole name (`44 chars  data/res/…`); the file erased, the same command
comes out `SUCCESS` again with code 0 and without any line from the check.

At run time the limit is another one: the file system refuses paths of 128 B or more
(`path_len >= kMaxPathBytes`), and the name of each component depends on the mount (`CONFIG_LITTLEFS_OBJ_NAME_LEN`
of the ESP32, 64 characters). What really limits when the files are prepared is the **32** of the
image tool.

## The key-value and the capacity trap (31/10)

`IKeyValue::get` asked for the capacity **inside** the output parameter: the caller had to put
the buffer's size in `len` before the call. The network name's reader wrote
`size_t len = 0;` and received a silent "no" on every read: the board **saved** the name and right after
said `network: none` with `state: up` (measured on the board, 31/10). Now the signature is
`get(ns, key, buf, cap, len)` — two numbers, the capacity and what has been read — and the compiler does not
let them be confused. The test `test_the_key_value_store_keeps_bytes` also checks that a buffer
with no room says no.

## The names' accents, on the card (1.1.71)

> *"There are encoding problems in the names of the files… accents misinterpreted, I see it happens with the SD."* — the owner.

The pages of this system write **Latin-1**: a letter with an accent is **one byte** (à 0xE0, é 0xE9, í 0xED, ó 0xF3, ú 0xFA,
ç 0xE7, è 0xE8, ò 0xF2). The card does not: it is read through the IDF's VFS, and that layer's API was in **ANSI/OEM with code page 437**
(`CONFIG_FATFS_API_ENCODING_ANSI_OEM=y` and `CONFIG_FATFS_CODEPAGE_437`), that is, every byte of the system was converted to the character
of another table: the `à` (0xE0) reached the card as **α**, the `é` (0xE9) as **Θ**, the `í` (0xED) as **φ**, the `ó`
(0xF3) as **≤**, the `ç` (0xE7) as **τ**; and a name written on the computer came back as the 437 byte that belonged to it.

What has been done:

- **The disk's API is UTF-8** (`CONFIG_FATFS_API_ENCODING_UTF_8=y`, in `sdkconfig.defaults` and in each board's
  `sdkconfig.defaults.<env>`): it is what makes the name a computer writes to the card arrive right. **And it is a `choice` that a
  `sdkconfig.<env>` wins over**: the files that were on a machine before this line kept `ANSI_OEM`, so the conversion of the backend
  became a **double encoding** —`cançó` reached the card as `canÃ§Ã³`— and the app still showed it right, because `to_latin` undid it
  on the way back. That is why the build has a gate for it: `tools/check_sdkconfig.py` sets that line of the environment it is building,
  requires it in every shared defaults file, and refuses a defaults file with a line the generator would ignore with a warning (docs/80). Verified on 14/12 with the IDF's own
  `kconfgen`: with the repaired `sdkconfig.<env>` the header carries `CONFIG_FATFS_API_ENCODING_UTF_8 1`.
- **And the SD backend converts the name in both directions** ([lib/hal/include/hal/encoding.h], `hal::to_utf8` and `hal::to_latin`):
  the path a page gives is said in UTF-8 to the card, and the name the card gives back is said again in the home bytes.
  **A single point** through which all the SD names pass (`SdCard::full_path`, and the name of each entry of the listing).
- **`/littlefs` does not change**: littlefs saves the names byte by byte, that is, what the system writes and what the system reads
  were already the same.
- **What does not fit in a byte is a `?`**, and not a broken name: a four-byte character (an emoji) is a single character and it is eaten
  whole. And a name that does not fit in the buffer is not opened —the function says zero— instead of being opened with half a name.

The test is `test_a_name_of_the_page_survives_the_card` (in `test_disk`): a name with all the Catalan accents makes the whole trip
and comes back byte by byte, the `à` is two bytes on the card, a name that is too long does not pass, and the emoji is a `?` and not four.
