# 41 · Moonlight Installer: the store (0.200.0)

The owner: *"We'll make the lunokOS download store. We'll call it 'Moonlight Installer'. Look at the 'repo' command, we
have to do the same functions... You download the file list, you download the manifest.json and you keep downloading the
icons. You'll show a list of apps with their icon in a list, above the list a search text box, with its magnifying
glass... If you touch an app in the list you go to a detail view where you have all the app's info. And the "Install"
button if the app is not in the system, "Uninstall" if it is and "Upgrade" if the version is greater. If you have an app
with a more advanced version than the repository's you'll have to mark it with a different background"*.

| File | What is in it |
|---|---|
| `apps/moonlight/moonlight.lua` | the two pages: the list with the search and the sheet with the button |
| `apps/moonlight/store.lua` | the github.com side: the listing, the manifests, the icons, installing and removing, and `plain()` |
| `apps/moonlight/json.lua` | the JSON reader that Jellyfin already carries |
| `apps/moonlight/res/` | `icon.png` (94) and `icon-source.png` (the 448 master); `res/icon/` has **every version of the drawing** and `passos.txt` |

**It is an administrator app** (`admin` in the manifest's `permissions`) and not a command: the `repo` command does that
work from the prompt with the kernel in hand, and here a page with the doors an app has does it —`http`, `fs` and the
`admin` table—. That is what makes installing and uninstalling possible from the screen (docs/30, docs/70).

## What an app needs, and the store that says it (1.0.5)

An app's manifest says `boards` (the seven boards by name), `permissions` (the tables) and `needs` (the hardware and the
flavour) —docs/40—, and the store and the `repo` command **decide nothing on their own**: the manifest that arrives from
the repository goes through `apps.judge(text)`, which is the same reader and the same three checks the kernel does for
an app on disk.

- **The sheet of an app** shows `boards`, `needs` and, when it does not run here, a `not here:` line with the system's
  reason (which for A2DP names the build environment, `m5-atom-lite-bluedroid-idf`). **An app that does not run here does
  not offer the install key.**
- **`repo info <app>`** says the same, with the manifest card.
- **`repo install`** installs what is asked of it and, if what landed on disk does not run on this board, says so when it
  finishes with the reason —the app stays on disk, `apps` marks it and `run` refuses it—. **The installation is not
  refused before it starts** because that would mean downloading the manifest twice, and what does not happen is the
  person not knowing.
- **The list hides them, and says how many it left out** (1.0.6): the store now downloads **one manifest per turn** to
  fill the list, so the judgement is free and is done with `apps.judge` on the manifest that has just arrived. What does
  not run on this board does not enter the list, and the line below says
  `N app(s) in, M not for this board` — a store that hides twenty apps and does not say so is an empty store with no
  explanation (docs/30, docs/40).
- **`repo apps`** is the same sifting at the prompt: it downloads `apps/index.txt` —the index the repository publishes
  with `tools/gen_index.py`, one line per app with the boards, the hardware and the tables— and draws only those that run
  here, with their `needs` and the counter `N of M app(s) run here, K not for this board`. **A single download and not
  forty manifests**, and each line goes through `apps::verdict`, which are the kernel's three questions (docs/40).

## What it downloads and where it leaves it

- **The listing** is `https://api.github.com/repos/lunokjod/lunokOS/contents/apps?ref=main`, thirty-one kilobytes for
  forty-one folders. `store.list_ids` downloads it **to a file** (`http.download`, docs/75) and reads it **in two-kilobyte
  chunks** looking for `"path": "apps/<id>"`, with forty-eight bytes of overlap for a folder that falls on the boundary
  of two chunks. A folder with a dot in its name is a file and not an app. **The whole page does not go through the
  heap**, which is what makes it possible to look at a thirty-one-kilobyte response on a board with eleven kilobytes in
  one chunk.
- **The manifest of each app** is `https://raw.githubusercontent.com/lunokjod/lunokOS/main/apps/<id>/manifest.json`, two
  and a half kilobytes, and **the icon is the one the manifest names** (`res/icon.png`, with the path hanging from the
  same raw root).
- **Everything stays in `/data/moonlight/repo/`**: `listing.json` (the last API page), `m/<id>.json` (the whole manifest,
  the one the sheet wants), `i/<id>.png` (the icon) and `index.txt`, **one line per app** with `id`, `version`, `icon` and
  `title` and a tab in between. The index is what makes the store **open with the list it had the last time**, without
  touching the radio, and `Refresh` makes it again.

## Two versions are compared number by number

`store.compare("1.10.0", "1.9.0")` is **positive**: a comparison of texts would say the opposite and an app that has to
be updated would be the one not to touch. What is not a number counts as a zero, `1.2` and `1.2.0` are the same version
and what is left over rules if everything before it is equal. It is this number that decides what the sheet's button
says.

## The list

- **It is the system's `ui.list`** with the rows made by the app: a `ui.canvas` with the icon and two lines of text —the
  name in `kBody` and, below, the version and the state (docs/30 § `ui.list`).
- **One row one way and the next the other way round** (the owner: *"Can you make each row go the opposite way to the
  previous one?"*): the odd ones carry the icon on the left and the words on the right, and the even ones are the same row
  turned around —the icon on the right, the title on the left—, with the version and the state swapped with it:

  ```
       [icon] [title]                     [title] [icon]
       [version] [state]                    [state] [version]
  ```

  The title goes **stuck to the icon** and not to the row's border (the owner: *"the odd app's title should be stuck to
  the icon on the right side, like they already are on the left"*): the box of the words is the same in both rows and what
  flips is which border they touch.

  The second line is **one group and not two columns** (see below): the version at the border on the icon's side and the
  state stuck to it.
- **The row is almost a sheet: one hundred and fifty-six pixels and three floors** (the owner: *"The icons get cut off in
  the list! You have to make the rows taller, almost sheets"*): the icon takes the top floor and is **ninety-six pixels,
  the size of the drawing an app carries** —not a ninety-four image squeezed into sixty, which is what made it look cut
  off—, the title sits beside it and the second line goes **below the icon** with the row's whole width. Four rows fit
  per page, and with seventy-six the second line crossed the icon.
- **The version and its state are a single group** (the owner: *"the 'up to date' next to the version (and in small
  text)"*): the version touches the border on the icon's side and the state sticks to it, one size lower (`kTiny`,
  twenty-two pixels of line), that is `0.2.4  up to date` and, in the turned row, `up to date  0.5.301`. The two boxes are
  placed again when the text changes, because the width of a number is not always the same.
- **The background of a row is grey (`kNewer = 13`) when this board has a more advanced version than the repository's.**
  It is the only way this screen has of saying it without one more word, and it is what the owner asked for. The rest of
  the rows go with the paper.
- **The state of each app is one of five words**: `not here`, `here only` (the repository does not have it), `upgrade to
  X.Y.Z`, `newer here` and `up to date`.
- **The pages are made by the system's list, and the finger turns them** (the owner: *"Buttons "next" and "back" are the
  fucking worst. Leave the page count and the total app count. Add a "Slide for more!" (and register the gestures on the
  list)"*): all the filtered rows are children of the `ui.list`, which counts those that fit (`list_page_of`), draws the
  strip of dots at the foot, turns them with the finger and with the dial's arrows and tells the app through `on_page`.
  **The two buttons are not there** and in their place is the counter on the left —`2 / 11 - 42 app(s)`— and **`Slide for
  more!`** on the right, which only appears when there is more than one page. The page where the person was is saved in
  `state` and asked for again with `list.page`.
- **And the number of pages is counted by the app with the same arithmetic as the kernel** (`pages_of_the_list`, which
  copies `list_page_of`): the strip at the foot eats forty-one pixels —thirty-seven of the dots' drawing and four of the
  hairline—, and with a row of one hundred and fifty-six that band cost a whole row: three per page instead of four. With
  one hundred and forty-eight four fit again.
- **An app that is already there is read in a lighter tone** (the owner: *"Installed apps must have a different colour
  (text a bit lighter)"*): the title, the version and the state of an app this board has go to level five and those that
  are not there go in ink. The row with the grey background (*newer here*) keeps the ink, because grey on grey nobody
  reads.
- **And the refresh button is a circular arrow, and it is off** (the owner: *"The refresh button is too retro, a circular
  arrow and disabled for now (it does refresh on start, and the ideal would be to wait 2h to enable the refresh)"*): the
  system mark `reboot` —a circle starting over— with no frame, in ink when it can be asked and in a mid grey (`kDim = 5`)
  when not, and with no `on_click` in that case: a door that does nothing is worse than a door that is not there.
- **The deadline is two hours and the clock is the disk's**: `may_refresh()` looks at the index's `mtime` (the system has
  given it since 0.199.0) and a zero —which means "nobody knows", not "too old"— or a board with no hour answer *ask*. On
  boot it asks by itself if the cache is older than two hours, and with a warm cache the store opens without touching the
  radio. While the page is on the screen it is checked every twenty seconds, and the arrow lights up by itself when the
  deadline expires. When the refresh ends the arrow goes off again and the line below says the age of the cache (`asked
  just now`, `asked 40 min ago`).
- **And the width of a button is measured when drawing the page**: on the screen `R...`, `B...` and `N...` were seen —a
  key of one hundred and four pixels does not carry seven letters— and, after measuring it with `ui.text_width`, still
  `Refre...`, because the measurement had been taken **when loading the app**, when the system's face was not yet the one
  that draws the page, and because a button's key keeps sixteen pixels of margin on each side and there were twenty-eight
  added up.
- **The icon is drawn at the moment of painting and not when making the row**: `on_draw` asks every time which path
  there is —the cache's first and that of the installed app if not—, so an icon that has not arrived yet is seen when it
  arrives and not before.

### Each row says what the app is in two lines (0.200.4)

The owner: *"There is a zone that stays empty, you can put text between the title and the "newer here" sign, there is a
lot of card left. You can put a bit of the beginning of the app's description or, if there are screenshots in
/res/shots/, some crops"*. The sheet has three floors and the middle one was paper: **the title now goes at the top** of
the column of words and under it fit **two lines of the beginning of the description**, in `kTiny`, with the ellipsis
only on the last one (`two_lines`) and aligned like the title —on the left, and on the right in the turned rows, where
the words are stuck to the icon.

- **What an app says is asked for once**: the manifest is already in the cache after a Refresh, and `blurb_of` reads it
  the first time that app comes out on a page and does not read it again in this boot (a file and a decoder for each four
  rows would be what the list does not do).
- **The screenshots are not there yet**: no app in the repository carries `res/shots/`, and the crop with `ui.canvas` was
  not even done in a row that already has the icon. The day an app carries them, the place is this band and the drawing
  is a `cv:image` with the crop centred (the owner: *"we'll do screenshots later"*).

### The list walks up and down, and has no pages (0.200.2)

The owner: *"Change the swipe from the sides to up/down inside the repository app list control. Without the pager it is
more natural"*. The system's list turns **one page** with one finger on the side and draws the strip of dots at the foot,
and what a store of forty-three apps wants is to walk the rows. That is why the rows are no longer children of a
`ui.list`:

- the app keeps **the first visible row** (`first_`, which is what the session saves) and builds **only those that fit**,
  as children of the page —no row can be seen cut off because none is made outside the box—;
- the finger going **up or down** moves it the rows it has walked (`|dy| / kRow`, with a threshold of sixty pixels), and
  the gesture is read from `touch.gesture()` in the loop because **a gesture never reaches the widget tree** (docs/30,
  docs/90);
- the foot says the window and the total —`1-4 / 43 app(s)`— and `Slide for more!` appears only when there is one left
  below. **The pager's dots are not there** because there are no pages.

**And two things were learned looking at the screen**:

- **a row that is not released stays painted**: the rows live on the page and not inside a list, so nobody in the system
  releases them; now they are made with `keep` and `build_rows` frees the previous ones. The first version of this change
  showed **the whole list below the sheet**;
- **a label paints its paper**, and the state's frame —the width of the whole row and drawn afterwards— **erased the
  version number of all the turned rows** (the ones with the words stuck to the icon on the right). The owner saw it at
  once: *"Clearly it is the text that has a white background and covers, why is it so long?"*. Now each label is measured
  with `ui.text_width` and is measured again with `cv:resize` when the text changes, and the paper of one never reaches
  that of the other.

### The screenshots live in the repository and not on the board (0.200.5)

`res/shots/` is the portrait of an app for whoever looks at it in the repository —**nine megabytes in twenty apps**, half
a LittleFS— and not a part of the program: it does not travel to the board's image (`make_disk` copies the apps that
carry it without it), `repo install` does not download it, a store installation does not download it and **it does not
count in an app's `size`**. Without that the board's disk left nineteen files out and `mklittlefs` said SUCCESS anyway.

**And the same for `res/source/`** (0.3.1), which in `card_kingdom` is `res/decks/<id>/source/`: it is what an image generator gave for a picture of the app —three
megabytes a card in `card_kingdom`—, and what the app reads is the face that
`tools/card_kingdom_faces.py` makes of it beside it (`cards/`, one bit a pixel and fifty kilobytes), on the SD card with the deck. **The disk
skips the folder the way it skips the screenshots**; the repository keeps the source pictures, while
`prompt/` and `prompts.md` remain local working files ignored by git, and the deck's `README.md` keeps the
picture style so new faces can be made.

**And the decks of Card Kingdom are not in littlefs at all**: `apps/card_kingdom/res/decks/` is the authoring
copy of the repository, not part of the installed app. `make_disk` leaves the `decks` folder out of every
disk, `repo install` and the store's fallback chain leave `res/decks` out too, and the owner copies the deck
folders to `decks/` at the root of the SD card (`/sd/decks/<id>/`), which the app reads together with the
development copy under `res/decks/`. The emulator build copies those repository decks to `emulator/sd/decks/`
(without `source/` and `prompt/`), so the emulator sees them on its card too.

The gallery, then, asks the repository for the list (`res/shots` of the API) and **downloads only the photo being looked
at**, into this app's corner (`fs.data('shots/<id>/…')`), once: the loop is what waits for the download and the page says
`fetching it from the repository...` while it happens. An app that carries its photos on disk —one that has been copied by
hand— is read from there first.

### The installation is the system's, and not a second one (0.200.9)

The owner: *"Is the repo command up to date and does it work like the Moonlight app? (are the download and installation
steps common?)"*. Now yes: `store.install(id)` calls **`admin.install(id)`** and waits for the promise, and the chain —the
API listing, the folders all the way down, `res/shots` which does not travel, the work folder, the name taken once, the
`.old` that brings the previous app back if the last pass fails and the `manifest.json` that says that is an app— is
`repo install`'s and nothing else.

Two chains were two rules that could disagree, and they did: the prompt's **did not ask for the manifest** (a name from
the repository that was a folder of files took an app's name and left a folder that the door does not present and that
`apps remove` will not delete) and the store's **did not have the `.old`** (an update that died on the last pass left the
board without the old app and without the new one). And only the prompt's told the launcher that the list had changed.

- **What is lost**: the state line no longer says each file that arrives. The page is suspended at the `await` and cannot
  draw while the chain walks; it says `installing <id>…` and then the numbers of what has arrived (`files`, `folders`,
  `bytes`).
- **The path below stays** for a board with a kernel older than this app (a store can be installed from the repository
  and boot on an earlier system): it is the Lua route, and it also has the `.old` since this version.

### The work bar, and the dead keys while it lasts (0.200.2)

The owner: *"You have a progress bar for the installation/uninstall/update right??? And while we wait: buttons disabled
(install/uninstall/update) until the process ends"*. While a job is in progress the page has a ten-pixel
**`ui.progress`**: at the list's foot (with the state line climbing the fourteen it occupies) and on the sheet, just
above the key, which leaves fourteen pixels to the description.

- **The number is what is known and nothing more**: the repository's queue knows how many apps are missing (`done /
  total`), and a download of one app does not know how many files it has left until the folder lists arrive —there the
  bar goes with **−1**, which in this system means "I don't know yet"—. A bar that invents a percentage is worse than a
  bar that says it does not know (docs/30).
- **The keys cannot be pressed while it lasts**: a widget of this system has no `disabled`, so what leaves is the ink and
  the click (`color = kDim` and no `on_click`, and out of the dial's traversal), the same pair the refresh arrow already
  carried.
- **The bar is there before the job starts**: the turn that installs stays inside the call, and a bar that appears when
  it is already over is not a bar; that is why the page is drawn again with `progress_` set and then the job is done.

## The search: a text box with its magnifying glass

**The magnifying glass is the FontAwesome glyph** (the owner: *"it can't be seen, it's too thin, look for a good
magnifying glass icon in the awesome font we have"*): `res/marks.ttf` is **a single glyph** —the magnifying glass,
U+F002— written with `tools/make_keys.py` in the byte `\1`, which is what an app can write in a text of this system (a
codepoint from the private use zone does not fit in a one-byte string) and drawn by `ui.label` with `:font(marks_face)`.
A two-pixel ring drawn by hand with `circle` and `line` was a scribble on this screen; the glyph has the family's
thickness and scales by itself. The box is a system `ui.textbox` beside it.

    python3 tools/make_keys.py --marks search=0x01 --family "lunokOS marks" --out apps/moonlight/res/marks.ttf

Writing in it **reduces the list** by name or by id and **without counting capitals** —whoever types `jelly` wants to
find `Jellyfin`—, and there are two things that are not done:

1. **The page is not made again while typing.** The box has the keyboard focus and the cursor, and releasing it on every
   letter would be losing them and asking for the keyboard again. What is remade is **the list** and nothing else
   (`refilter`), and the box stays where it is.
2. **A response that arrives does not remake the rows that are already there.** `update_rows` **touches the labels** —the
   name, the version, the background— and only makes the list again if what has arrived did not fit, and even then not on
   every arrival: every four and always the last one. A row is an icon and an icon is a PNG decoding; forty-one apps asked
   for one by one would have been three hundred and sixty-nine decodings to show the same list (docs/75).

## The sheet

The big icon, the name, the id and the author, the three data (`here`, `in the repository`, `boards`), **the whole
description split into lines by the app** —a manifest carries line breaks and a one-line `ui.text` does not know how to
carry them— and **a single button**:

Five data and not three (0.200.3, the owner: *"the size of the whole program is missing (Mb/Kb/b) and the publication
date (ctime of the manifest.json file)"*): `here`, `in the repository`, `boards`, **`size`** and **`published`**. The size
is the app's folder **for real** —`store.footprint` walks it and adds up what the disk spends, which is not what a
manifest promises— and the date comes from the `mtime` of its `manifest.json`. An app that is not there has neither size
nor date and both lines say `-`, and a board with no clock does not have it either: a zero means "I don't know" and not
the first of January (docs/30, docs/70).

**And the folder is looked for where it is and not where it installs** (it was seen in the emulator: the sheet said
`size: -`): `apps_root()` answers the volume where a **new** app goes —the card first and the flash afterwards—, and on a
board with a card that is not where the apps are. A question that only reads has to ask the disk the app came from,
trying both and keeping the one that answers the name.

| What there is | The button |
|---|---|
| the app is not there | `Install` |
| it is there and the repository's is newer | `Upgrade` |
| it is there and it is the same, or **the one here is newer** | `Uninstall` |
| it is the store itself | none: an app does not remove itself while it runs |

The button leaves what it has to do to `asked` and **the loop does it**, which is the only side where a download can be
waited for (docs/30, docs/85). While it downloads, the line below says each file.

**`Upgrade` means going up and not down** (and it was seen on the screen): the sheet of an app that is *newer here*
offered `Upgrade` towards the repository's old version. The button is only `Upgrade` when the state is `upgrade to
X.Y.Z`; when the one here is newer what there is to do is remove it, and it says `Uninstall`.

**The remove key carries the bin inside** (0.200.0, the owner: *"To the "Uninstall" button in the detail view add a bin
icon to the button (inside, with the label) and the title title inside the button"*): `button.icon = 'trash'` with
`icon_side = 'left'`, which is the system mark that the card and the sheet share —nineteen glyphs in `tools/iconart.py`
since this version, and the bin is `U+F1F8`—, and the kernel leaves it a square of the face's height on the side and
centres the word on the rest (docs/30, docs/45). A button with the mark drawn by the app would also have to turn the
mark's ink when the dial falls on it, and only the kernel knows how to do that.

**And the sheet's three keys are three tones and three marks** (0.200.1, the owner: *"On the Uninstall button put the
button's colour in a darker tone, not the same colour as the others. The install button should be lighter and with a
thumbs-up icon"* and *"The Update button, with an update icon (I don't know, arrows up?)"*): `Install` keeps the paper
(15) and the thumb (`thumb`, `U+F164`), `Upgrade` goes down one step (13) and carries two stacked chevrons (`upgrade`,
`U+F102`, the same weight as the back chevron), and `Uninstall` goes down to the middle (9) with the bin —the tone the
finger finds without looking for it and which the dial should not be the first to offer—. **The key is tall** (82 px and
not 64): a key's mark is a square of the **face**'s height and the drawing keeps a fifth of the square free, so with a
face of sixty the drawing touched the button's border and what was seen was the icon's frame; with seventy-eight of face
there are eight pixels of air at the top and at the bottom and the icon reads by itself (docs/30, docs/45).

**And the description is a read-only box** (0.200.1, the owner: *"The detail view, we'll have to put the description
inside a read-only text box"*): `ui.textbox_multiline` with `readonly` and `wrap`, no borders (`framed = false`) and with
the system's face at `kSmall`; **it takes the place the data and the button leave**, so the sheet of a three-line
description and that of a twenty-line one make the same drawing, and when the text does not fit **the right side is the
scroll bar** and the finger moves it (the gesture is done by the system and it is enough to register `on_swipe`). Before
it was a stack of `ui.label` split by the app with `ui.text_width`, which ate the half line below and could not be moved
(docs/30, docs/90).

**And removing an app is asked first** (0.200.0, the owner: *"I hope this button has an "Are you sure?" modal with wide
buttons"*): the key does not do `asked = 'remove'`, it opens a **system card** (`ui.dialog`, the page's width and five
hundred of height) with the app's name, what leaves —the folder, the cache and the alarms it left in the queue— and what
stays —`/data/<id>` and `/cfg/<id>`—, the note `it can be installed again` in a faint tone and **two doors of
seventy-one pixels** that share the width. The dial starts at `Keep it` and not at `Uninstall`: the edge of three
(`emphasis = 1`) and the ring (`choice = 1`) say the same, because removing an app is not the easy path. What the card
accepts is not executed inside the hook: it leaves `asked = 'remove'` and the loop closes the card drawing the sheet and
then removes the app (docs/30, docs/90).

**And the manifest's text goes through `store.plain`**: a manifest is UTF-8 and the system's face is Latin-1, and the
`about` description came out on the screen as `Back â€”or a pinchâ€”`. What can be turned back to Latin-1 is turned
(`C2`/`C3` plus a byte is one Latin-1 byte: `·` is `C2 B7` in UTF-8 and `B7` on the screen), the punctuation a manifest
really uses is converted to ASCII (the long dash to `--`, the typographic quotes to `"`, the ellipsis to `...`) and the
rest is removed instead of drawing three boxes (docs/30, docs/45).
## An app arrives whole or it does not arrive

The same rule as `repo install`:

1. the files go to **`<disk>/apps/.moonlight/<id>/`**, where `<disk>` is the volume where the apps live
   (`sys.settings().unit`: `/sd/apps` or `/littlefs/apps`) —a folder that the launcher sees as a folder with no manifest
   and therefore as nothing—;
2. when the last file is there, **the manifest is the last door**: a folder of files with no `manifest.json` is not an app
   and takes no name;
3. the old folder leaves and the work one is renamed to `/apps/<id>`.

**And this took a while to find** (0.200.0, with the board's log saying `a file of the app did not come: banner.lua
(E_UNAVAIL)`): `/apps` **is not a folder, it is a door** —`vfs::resolve` answers one of its names with the disk that
already has that name—, and a folder that does not exist yet is answered by nobody. Writing there with `http.download`
ends with `E_UNAVAIL` ("the place the page was to go is not on this board"), and it is not a permissions problem: the
prompt's `repo install` command does not write there either, it writes to **`/sd/apps/.<id>.install`**. The store does
the same, and that is why the work is done on the volume and the name is taken with an `fs.rename`. The same log, before,
said only `a file of the app did not come` without saying why: now each failure carries the code (`HTTP 404`, `the file
came empty`, `E_UNAVAIL`), and a file that was there is removed before downloading it (the owner: *"In case of
installing or updating you have permission to delete pre-existing files"*).

**And what is emptied is a short list of paths** (0.200.0): `store.drop` is the only function of the store that deletes
files, and a path made with an empty name —`<disk>/apps/` **is the door** and not a folder— would have walked every app on
the board and emptied them one by one. Now `drop` only accepts `<disk>/apps/<id>` and `<disk>/apps/.moonlight/<id>`, and
refuses the rest of the paths with a `false` without touching anything.

A chain that dies halfway leaves **the previous app intact** and throws away the work folder. Removing an app is
**`admin.uninstall`** —the folder, the alarms in the queue, the session cache and the list of apps' generation—, and what
is not touched is `/data/<id>` and `/cfg/<id>`, which are the person's (docs/30, docs/70).

## The queue: one app per turn

A download is a wait and a wait inside a hook cannot be done: `Refresh` **asks for the listing, fills the queue and
returns**, and each turn of the loop downloads **one** app (the manifest and its icon) and says what is left on the line
below (`40 left · 2048`). Forty-one apps are forty-one one-second turns and the page can be touched while that happens.
**The first time it opens, if nothing is known about the repository, the store asks by itself**: an empty page waiting for
a button is a page that does not say what to do.

## The icon: the moon and its steps

**`tools/make_moonlight_icon.py` draws it**, which writes each version to `res/icon/` and the master to
`res/icon-source.png`; `tools/make_icon.py` downloads it to the 94 icon that the manifest names. The master and the
versions live in `res/` because the owner asked for it (*"Keep the master and if possible the steps you have done and all
the versions we have made in res/"*) and because an icon without the recipe is an image that nobody can make again: the
folder says the greys, the rotation, what was tried and why it was discarded (the detail is in `res/icon/passos.txt`, and
the summary is here).

- **The four tones come from the project's drawings**, measured on their masters: 68 the ink, 170 the shadow, 221 the
  light grey of the fills and 255 the paper. With these four a drawing has volume without any gradient (docs/45).
- **Nothing pierced**: the craters are greys with their own shadow and not white holes —the owner: *"I meant using grey
  colour and shadows.... Not that you pierced the drawing xD"*.
- **The moon is turned 30 degrees and upwards**: with the turn downwards the lit side looks at the ground and the figure
  seems to be falling (*"that way it seems to fall"*); upwards it seems to be rising.
- **The clouds go in front**: six lobes, flat base, ink outline and two bands of shadow, covering the moon's belly. The
  cloud the owner brought (`0-nuvol.png`) is in the folder as a piece of one of the tried versions, not as the final
  drawing.
- **The steps that travel with the app go at 224 and in `LA`**: they are a record and not the drawing that is edited, and
  the whole folder is one hundred and forty kilobytes instead of three hundred.

## What it still does not do

- **It does not look at the dependencies or the boards**: it installs what the repository has and nothing else, and an app
  that this board cannot run is seen in the list and is installed anyway —the filter of `works_here` is the door's, not
  the manifest's.
- **It cannot update itself**: an app that is renamed while it runs is a page that disappears halfway through a drawing,
  and that is why `install` and `uninstall` of `moonlight` are refused. The day the store changes, it is copied from the
  prompt.
- **It signs nothing**: what arrives is what is on the `main` branch of this repository and the trust is github's.
