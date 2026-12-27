# 45 · Porting a Lua app from the paper project

This document is the **procedure** for taking an app from `~/code/PaperOS/data/app/` and making it
live here, with the same face. It is not a line-by-line translation: the two boards have different
interface models and what is ported is **the whole screen and behaviour**, with the original's
numbers.

The ones done this way are `calculator` (0.121.0), `about` (0.122.0, with the library list at
0.124.0) and `timeclock` (0.125.0), and everything here comes from having done them.

## 1 · What is read from the original, before writing anything

| Where | What there is |
|---|---|
| `data/app/<App>/manifest.json` | Title, version, `icon`, `opens`, `opensArgs`, `splash` and the two-line description |
| `data/app/<App>/pos_launch.lua` | The whole app: the layout, the numbers and the rules |
| `data/app/<App>/res/` | The resources the app carries (images, fonts, data) |
| `data/app/<App>/icon.icn` | The icon already converted, in the format of **its** screen (94 × 94, four bits) |
| `tools/icons/<App>.png` | **The original image of the icon**: 448 × 448, grey, the one a person edits |
| `src/gfx/fonts/fonts.h` | The four sizes of the typography, in **line pixels** |
| `src/ui/button.cpp`, `label.cpp` | The default properties of the widgets (alignment, paddings, height) |

None of this is invented: if a number is not found in the original, it is not put in.

## 2 · The resources: icons, splash and data

- **How an icon is drawn, which is what makes them come out right**: the paper project had no model drawing it, it had
  `tools/iconart.py` —**the drawing is code**— for the app icons, and **it took the interface marks from a
  clipart**: the **Font Awesome** family, which its `tools/fontgen.py` rasterised. This repository carries the sample at
  `tools/make_keys.py` (the five letters of the clock, from the same `fa-solid-900.ttf`).
  - **For an app's icons** the paper's rule is the one that sets the tone: it is drawn at 448 units and reduced **in a single
    pass with LANCZOS** (the edges carry the panel's greys instead of a staircase of pixels), the border is the drawing —15
    units, 2,1 px at 64; with 8 the reduction eats it—, and the palette has a name: body from 8 to 13, border at 4, paper at 15.
  - **And for the system marks nothing is drawn**: `tools/iconart.py` rasterises the glyphs of **Font Awesome Free
    5.15.4** (`angle-left`, `times`, `cog`, `redo`, `power-off`, `moon`, `house`, **`lock`** and, since 0.190.219, **`bluetooth-b`
    and `wifi`**, and since 0.192.26 **`pause` and `play`** —the two of the game buttons—, **the four of the chat** and **the two of the list of chats** on
    26/12/2026 (`arrow-right`, `microphone`, `user`, `mobile-alt`, `pencil-alt` and `angle-down` —the chevron is the
    sister of the `angle-left` of the way back—); `--only <name>` redoes a single
    one, which is how the house was added on 16/11, the padlock on 17/11, the two radio ones on 22/11 and the two game ones on 25/11
    without touching the ones already there —and **`crosshairs`** on 7/12, when the radio's third key became the GPS and the mesh
    left the system: `location-crosshairs`, which would be the good sister, is from the paid family and Free does not have the glyph—, fits them to 80 % of
    the box and saves the master to `tools/icons/system/` and the 64 icon to `data/res/icons/`, which is what the disc carries and
    what `ui::picture_of_a_mark` reads (docs/30, docs/92). **And a mark can say its family** (0.190.219, and the **regular** one since 27/12/2026): Font Awesome has the
    commercial marks in `fa-brands-400.ttf` and not in `fa-solid-900.ttf`, so the Bluetooth —which is the rubble of a company— is looked up
    there, and the `MARKS` table of `tools/iconart.py` carries the family of each entry. **The regular family is the same clipart drawn
    as its contour**, and it is what the owner asked for the sheet of a new conversation (*«La fulla negra que representa una nova
    conversa es massa fosca, pots fer-la blanca amb vores negres?»*) and for the gear (*«L'icona de settings es massa fosc»*): the sheet
    is `file` of `fa-regular-400.ttf`, and the cog —which Free has only solid— is the same glyph of the solid family hollowed by the
    tool, a band of seventeen pixels of the glyph around its silhouette and around the hole of its centre, which is what `"outline"`
    in an entry of `MARKS` says. The send key stopped being an arrow the same day (*«La fletxa d'enviar es massa bàsica, jo preferiria
    un avió de paper»*): `paper-plane` (`U+F1D8`) in its solid weight, beside the solid microphone of the same row. **Licences**: the glyphs are SIL OFL 1.1 and the
    icons CC BY 4.0, with the credit in the `README`.
  - **And the eighteen of the sky of the Weather app are clipart and alpha** (1.0.12, the owner: *"The weather images to the left of the
    temperature come out colour-inverted? can you make the icons yourself? use fontawesome for the base of the icons"*): `tools/make_weather_icons.py`
    rasterises `sun`, `moon`, `cloud`, `cloud-sun`, `cloud-moon`, `cloud-showers-heavy`, `cloud-sun-rain`, `cloud-moon-rain`, `bolt`,
    `snowflake` and `smog` from **Font Awesome Free 5.15.4 (Solid)**, composes the two that the family does not have whole —**one cloud behind
    another** for 04 and **a bolt in front of a cloud** for 11, with the same gap of paper between the parts as the map icon— and saves them
    **alpha**: ink where the glyph is and a hole where it is not. That is what makes the drawing on the page's paper be ink on paper and not
    a black plate, and what drove out the PNGs of the service, which were a **white** cloud and could not be seen (docs/30, docs/40).
- **The icon is carried with its master.** `tools/icons/<App>.png` is copied to
  `apps/<id>/res/icon-source.png` —the file that can be edited again— and converted with
  `tools/make_icon.py` to `apps/<id>/res/icon.png`, which is what the manifest names with
  `"icon": "res/icon.png"`. The master travels with the app so that the day the drawing is to be
  changed there is no need to go back to the paper repository.
  - The `.icn` **is not carried**: it is the four-bit format of the other screen and here nobody reads it. What is drawn here is a PNG, and `ui.image` reads it and scales it.
  - The size is **94 × 94**, the paper's number (the box its menu gives to an icon).
  - **The icon is drawn with the house palette, and that is it** (0.190.268). The first attempt at *btHID Mouse* and *btHID Keyboard* was to take
    the drawing from [Lucide](https://lucide.dev) (ISC, equivalent to the MIT here) as it came —thin line, white— and the owner turned it down:
    *"Remember that you have to follow the aesthetic of the icons that are already there... put some work into it"*. The lesson, learned the hard way: **the catalogue serves
    the shape, not the drawing**.
  - **What the house aesthetic is, measured** (0.190.268): counting the pixels of the twenty-eight in `tools/icons/`, five tones and one
    ink come out —paper 255, **body 221**, shadow 187, detail 170 and **ink 68**—, with sixteen-pixel outlines and forty-four corners
    in a 448 drawing. And something that is not a number: **the body is solid and in two tones**, and every icon has **one ink element** that
    makes it read at a glance (the Enter key of the keyboard, the wheel of the mouse, the number of the Calculator, the cross of the Files).
  - **`tools/icons/` has twenty-nine drawings and not twenty-nine apps** (measured on 8/11 and 25/11): those of the apps that have
    one —`2048`, `About`, `Agenda`, `Banner`, `Battery`, `Calculator`, `Clock`, `EPUB`, `Editor`, `FRAM`, `Files`,
    `ImageViewer`, `Jellyfin`, `Life`, `Meteo`, `News`, `Pacman`, `Password`, `SerialFUSE`, `Snake`, `Tamagotchi`, `Tetris`
    and `Timeclock`— plus `Splash.png` and a few that are not from an app of this disc (`Home`, `BrokenApp`, `Lunokhod`…), and
    `Example.png`, which is **the drawing to start one**. **`Paint` is not there because the original does not have one either**: its
    `manifest.json` has no `icon` and the folder has no `res/`, so its icon, if one is ever wanted, has to be
    drawn and must not be searched for.
  - **And an icon that the owner orders changed is drawn with a project tool** (0.192.27): `tools/make_splash_icon.py` makes
    the print of the `Splash` —the frame of the viewer with the power-on symbol inside—, because the frame with the mountains and the sun is what
    `apps/images` now carries and two apps with the same drawing are two apps that a person does not tell apart (the owner: *"Use in
    this new app the icon of the Splash app and make a new one for the Splash app (remember that it is to see the images of system
    events) so as not to confuse the user"*).
- **The `splash` is not copied: it is composed again** (0.151.17, and before it was copied as it was). Of the
  twenty-four apps of the paper, only the EPUB had one, and the file was the one `tools/splashgen.py` had made
  **from the drawing of the icon**: here the recipe is `tools/app_splash.py` and the splash is made with one command from
  the master, nobody drags a PNG that no one knows how to remake.
  - `"splash": "res/splash.png"` in the manifest, and the file in `res/`.
  - `python3 tools/app_splash.py --icon apps/<id>/res/icon-source.png --title <title> --foot lunokOS
    --out apps/<id>/res/splash.png` — 420×520, the icon at 232 px, one line, the title, `loading...` and
    the foot.
  - **And what an app that is not named by its name is, with `--subtitle`** (1.0.14, the owner: *"Add a splash to Moonlight, so
    it is clear that it is a package manager"*): a spaced line between the title and the `loading…`, in the ink of the name, which is
    how the card of Moonlight says **`package manager`** before anything else. `--icon` accepts the master with alpha: it is composed onto
    the paper before being turned to greys.
  - **The foot is the name of the system**, and it is the only freedom: the one of PaperOS said `PaperOS` and here it says
    `lunokOS` (`--foot PaperOS` gives the original back). The size is not touched: the artwork is the same
    and the look the owner chose there is what has to be seen here.
  - The splash **comes out before loading the app and before the Lua machine** (0.151.17: the boot has
    two halves and the image goes in between, docs/40), so a 7 KB PNG is seen long before a
    reader of 50 KB has started.
- **The rest of `res/`** is copied whole when the app uses it: images (`ui.image` reads the same
  formats), data and text files.
- **A resource that is code does not travel as code** (0.124.0): `libs.lua`, there, is a file that the paper's build
generates by reading the code tree, and here it cannot be executed —**`dofile`, `loadfile` and `load`
are `nil` in an app's state** (docs/20)—. What is carried is **the generator**, and what the app
reads is **data**: `tools/gen_about.py` reads the `library.json` of each folder of `lib/` and writes
`apps/about/res/libs.txt`, one library per line and a tab between fields, which is what the page
splits. `--check` says whether the file is old, and a folder of `lib/` without `library.json` stops the tool
with its name.

## 3 · The sizes and the widgets: the same place, the same properties

**The font sizes are asked for in line pixels, and never in steps.**

| Paper name | Line pixels | Face over there | Here |
|---|---|---|---|
| `small` | 33 | `ui28b` (28 of body) | `scale_for(33)` → 3 steps with the disc's bold |
| `body` | 43 | `ui36b` (36) | `scale_for(43)` → 4 |
| `title` | 57 | `ui48b` (48) | `scale_for(57)` → 5 |
| `big` | 82 | `ui70b` (70) | `scale_for(82)` → 7 |

```lua
-- One step of the face is eleven line pixels with the disc's bold and seven with the flash's table: what
-- is asked for is the size, not the step, and so the page has the same physical size on both sides.
local function scale_for(line_px)
  local step = ui.line_height(1)
  if step <= 0 then step = 1 end
  return math.max(1, math.min(16, math.floor(line_px / step + 0.5)))
end
```

Of the rest of the properties, what has to be copied as it is:

- **The paddings and the gaps of the panels**: `set_padding(20)` and `set_gap(12)` of the list, `20` and
  `14` of the detail, are numbers of the app and are kept.
- **The height of a button** is the arithmetic of the other side: `lineHeight() + 2 * padY`, with
  `padY = 10`. With the body size that is 63 px there and 64 here.
- **The default alignment of a button is the centre** (the property and the value), and a label whose
  `valign` is the middle.
- **The greys**: a background of 12 or a text of level 8 mean the same on both boards (sixteen
  levels), so the numbers are copied.

## 4 · The equivalence table

| On the paper | Here | Note |
|---|---|---|
| `paperos.draw.clear/rect/frame/line/text` | `ui.clear/rect/frame/line/text` | The same primitives; `mode` is the quality of the ink |
| `paperos.draw.text_width` / `text_height` | `ui.text_width` / **`ui.line_height`** | `ui.text` puts the top of the line at `y` |
| `paperos.damage` + `paperos.paint` | `ui.present` + `ui.idle` | The damage is what has been drawn since the last `present` |
| `paperos.redraw` | `ui.invalidate` / `ui.clear` | A widget marks itself when the text changes |
| `paperos.display.width/height` | `ui.caps().width/height` | The view starts below the system bar |
| `paperos.tick` | `sys.delay(ms):await()` | The kernel does not block |
| `paperos.millis` | `sys.time_ms()` | Monotonic |
| `paperos.storage.*` | `fs.*` | `list`, `stat`, `read`, `write`, `mkdir`, `remove`, `rename`, `size`, `free`, `units` |
| `paperos.files.load/read` | `fs.read` **and nothing else** | `load` is `nil` here: a resource that is code has to be carried as data (see trap 8) |
| `paperos.storage.preferred/locate` | `fs.cfg()` / `fs.data()` | The ground of the app is `/data/<id>` |
| `paperos.prefs.get/set` | `fs.cfg()` writing a file | There is no `store` yet (docs/90) |
| `paperos.ui.*` | `ui.*` | The widgets have the same names; what changes is `set_x` → field `x` |
| `paperos.keys.left/right/center` | `on_key` / `on_button` / the system dial | The focusable widgets already receive it |
| `paperos.alarm.*` | `alarm.*` | `at`, `after`, `cancel`, `list`, `caps` |
| `paperos.time.*` | `time.*` | `now`, `now_ms`, `utc`, `local`, `format`, `caps` |
| `paperos.notify` | `ui.notification_bar` | |
| `Selector` + **`OptionPicker`** | `ui.selector` + **`ui.picker`** (0.189.102) | The field is the door and the card is the system's: the title, the rows of a page, the columns that the longest text asks for and **the two arrows of the foot** |
| `paperos.info` | `ui.dialog` | |
| `paperos.image.load` | `ui.image` / `ui.image_info` | |
| `paperos.font.load` | `ui.load_font` | `.lfont`, `.bdf`, `.pcf` or `.ttf` |
| `paperos.net.*` | `net.*` and `http.get` | |
| `paperos.system.version` | `sys.version` | |
| `paperos.args` | `app.args.path` | `run <id> keys` is the equivalent of `-keys` |
| `paperos.opened_file`/`opener` | `app.args` and `open` | `opens`/`opensArgs` of the manifest |
| `paperos.session.get/set` | `app.save`/`app.restore` ⏳ | They are not there yet |
| `paperos.launch` | — | **There is no** way to launch an app from an app |
| `paperos.serial.*`, `paperos.zip.*`, `paperos.epub.*` | — | They are not there: they are system work |
| `paperos.fram.*` | `fs` on `/fram` | |

## 5 · The traps, which are all of this system

1. **There is no `visible`.** A two-screen page is built and given with `release()`; the
   children go with the parent and the widget that leaves **is not composed**, so no
   ghost of the previous page is left. There is no way to hide a widget.
2. **A `ui.label` does not split the lines**: what does not fit ends with `...`. An app that carries
   paragraphs splits them itself with `ui.text_width`.
3. **The face of the system only draws printable ASCII.** `←`, `±`, `×` and `÷` cannot be drawn:
   the calculator uses `<`, `+/-`, `*` and `/` until a face carries these glyphs.
4. **The finger is not a `tap` if the app needs haste.** The system says `tap` 350 ms after the
   finger has left and **merges two touches** inside that window into a `double`: a calculator reads
   `touch.read()` and presses on the first frame of a contact. The gestures that are not used have to be
   consumed all the same, or the queue grows.
5. **The page is the whole app's**: the widgets draw inside their frame, and the air around it
   stays with what was on the screen if the app does not do a `ui.clear(15)` before building.
6. **Focusing is not the same as pressing**: the first focusable widget of a page is born with
   the ring, and the centre of the dial is the click. That is what makes it possible for a test to test a page
   without any finger.
7. **The hooks are the ones there are**: `on_open`, `on_resize`, `on_alarm`, `on_button`, `on_light`,
   `on_pause`, `on_save`, `on_close`. An `on_back`, an `on_event` or a global `on_draw` from there do not
   exist here (docs/40).
8. **An app cannot execute a file**: `dofile`, `loadfile` and `load` are `nil` (docs/20). If
   the original reads a module of data with `files.load`, here what is carried is the **format**: the
   generator writes data and the app splits it (`about` and its `libs.txt`, 0.124.0).
## 5 bis · The view is remembered: the `state` session (0.189.12)

**Every app with a page carries a session called `state`, and it is what makes the page come back as the person left
it**: the widget with the circle, the page of the list, the tab, the checkboxes and what is written in the boxes.
The whole contract, with the format and the code that is copied, is in **docs/30 § "The `state` session"**; here there is only the
list of what has to be mapped when porting an app:

| What the original has | What goes to `state` |
|---|---|
| the focused widget | `focus=<name>` — by the app's name, never by the widget's number |
| the page of a list or of a grid | `page=<n>`, and `marked=<n>` if the selection is part of the view |
| the chosen tab | `tab=<n>` |
| a checkbox | `check:<name>=0|1` |
| a text box | `text:<name>=<text>`, and `scroll=<n>` if it is multi-line |
| **the theme, the unit, the language, the order chosen by the person** | **it does not go there**: it is a preference, and it lives in `/cfg` or in `fs.data` |
| **the open document, the game, the notes** | **it does not go there**: it is app data, and it has its own file |

And it is stated as a rule: **every time an app's code is touched this session is gone over** —that it saves where it should,
that it reads with the value clamped, and that `kLayout` goes up if a widget has changed name—. **And the block is one shot**: the kernel
erases the `state` of every app on each real boot (0.189.167), so an app that comes back to its shape does so
within the same power-on and never across a reboot; **the exception is the return from a deep sleep** (0.189.176), where the page
has to be the one the person left and the `state` is what makes it so (docs/30 § the `state` session, docs/60).

**Which sheet has to map what, and which ones must not map anything** (full review, 0.189.52, and the calculator since
0.189.165): today **almost all the apps** of the disc have the `state` session —`minesweeper` received it in the twenty-fourth
(0.190.76, docs/40) and `stats` in its own, which is a page of three numbers and that is it (0.192.36)—, and the ones that do not have it are a decision
said in the file and not an oversight.

| App | What goes to `state` |
|---|---|
| `home_eink` | `focus` = the **app's id** of the cell with the circle (and with it the page of the grid) |
| `about` | `page` of the listing, `focus` = the **library name** with the circle and `marked` = the library with the detail open |
| `fonts` | `page`, `focus` (the file with the circle) and `marked` (the specimen open) |
| `shell` | `tabs`, `tab` and `text:t<n>`/`text:l<n>` (the title and the last lines of each tab) |
| `timeclock` | `page` (the day or the week) and `marked` (the mark with the note open) |
| `splash` | `page` of the listing and `focus` = the **name of the moment** with the circle |
| `tz` | `focus` = which of the three system widgets had the circle (the values are preferences and live in `/cfg`) |
| `life` | `page` (the board or the settings) and `focus` (the widget with the circle); the two preferences are in `fs.data` |
| `editor` | `scroll` (the first visible row) and `focus`; **the document is not there**, since it is data with its own file: the open page —the path, whether it has changes and the whole text— lives in `/data/editor/buffer` and is what makes an alarm or a close without saving not take the work away (1.1.66) |
| `reader` | `focus` = the **path of the book** with the circle on the shelf; the position inside the book is already in its own file |
| `wipe` | `focus` = the door with the circle; **never the card of a question** |
| `settings` | `tab` (the tab it was on) and `focus` (the name of the widget with the circle); **no setting goes there**, since they belong to `/cfg` |
| `wifi` | `mode` (which of the two lists was on the screen, the board's or the air's), `focus` = the **name of the network** with the circle and `page` of the list (0.200.58). **The networks are not there** —they are the board's, and a page that remembered them would have a second truth— and **neither is the key that is being typed**: a secret does not go into a block that the kernel writes to the card |
| `bluetooth` | `host` = which of the two sides was on the screen (the device or the host). **The devices of the scan are not there**: they are the radio's, and a scan is not a shape that a person leaves behind |
| `calculator` | `entry`/`acc` (the number being typed or the accumulator), `pending` (the operation waiting for the second operand), `fresh` and `failed` —what the screen says, with the line above— and **an `h=` line per operation of the history** (0.189.165, the owner: *"the calculator must also have session state, for the number on the screen and the history of operations"*). 0.189.52 had said that it did not go there and what made it change is that a calculator that opens again with a zero and without the last sum is not the one the person left; **the history is not a document** —a document has to survive `sessions destroy` and goes to `fs.data`— and the last twelve are kept |
| `agenda` | **the whole page and what is being done on it** (0.189.171): `page` (the month, the day or the form), `day`/`y`/`mo` (the open day and the month the calendar was showing), `marked` (the event with the circle), `editing` (the number of the event that the form writes, or 0 for a new one), and the choices of the form —`hour`, `min`, `len`, `rep` and `formy`/`formmo`/`formd`— with **`text:title` and `text:note`** and `check:all_day`, which is what the person had written and what must not be lost when the page is resumed. **The events are not there**: they are app data and have their own file in `fs.data` |
| `banner` | `focus` (which of the three widgets has the circle) and `playing` (**whether the sign was on the screen**). **The name and the pace are not there**: they are the badge and live in `fs.data('banner.txt')`, which is the same line that separates a shape from a datum (0.192.29) |
| `appinfo`, `battery`, `clock`, `meteo` | **what their page is**: `appinfo` the tab and the open detail (`page`, `focus`, `marked`), `battery` the circle and that is it —**the window of the graph is a preference and it lives in `fs.data`**, which is the line that separates the shape from the taste—, `clock` the tab of the four sheets, the circle and the chosen row (`tab`, `focus`, `marked`), and `meteo` the focus of the three buttons of the window —**the chosen window and the record of samples are in `fs.data`**, and the record is not shape but history— |
| `minesweeper` | `flag` = the switch of the strip, which is what a touch means on this page; **the field is not there**, since a game is data and lives in `fs.data('game.txt')` (0.190.76) |
| `stats` | `tab` (which of the five views was on the screen) and `page` (the one of the list, when the view has one). **The counters are not there**: they are what the kernel has measured, not something the person left, and the page is read again when the tab opens (0.192.36). **And the window of the Load tab does have to be found again** (0.192.60, the owner: *"Use session state to keep the history between leaving and coming back to the app"*): it lives in a **session of its own** (`sys.session('load', 4096)`, one line `ms pct mem` per sample, one hundred and eighty-one samples = half an hour) and not in `state` —a history is a cache and not the shape of the view—, with a `tick` of one minute that takes one while the board is awake and the tab is not on the screen |
| `files` | `path` (the folder it was in, with the name of the mount point inside) and `page` (the page of that folder); **the selection is not there** —a selection is something a person is doing and the row it was on may not exist when the page comes back— and **the hidden files neither**: they are a decision about looking and they live in `/cfg/files/settings.txt` (0.190.257). **The card of `File → Details` is not there either**: it is a question that is read and closed, and not a shape of the screen (0.3.7) |
| `password` | **nothing**: it always opens closed and the view behind the padlock is not a view that can be returned to —the key lives in a `local` and dies with the machine, and a block with the path of an open entry would be a block that says what whoever had the vault open was looking at—. **And the vault is not shape or data of this app either**: it is a file of the card with its own name (0.190.258) |
| `gps` | **nothing**: the page is an instrument and it shows what the sky says right now, so there is no shape that a person leaves behind. The switch of the hour is not its own —it lives in Settings→Clock and in `/cfg`— and the receiver only turns off on closing if the system does not need it (0.192.63) |
| `bthid` | `page`: which of the two mouse pages was on the screen |
| `btkbd` | `page` and **the text of the box** (`typed`), which is what the person had written and must not be lost (0.2.5) |
| `cameras` | `open` = the **name of the camera** with the photo on the screen; the list is the network's and is not saved, and the name and not the index because the order of the network is nobody's (0.3.5) |
| `energy` | `focus` = the widget with the circle, `page` (the curves or the numbers) and `tab` (the tab) |
| `gradient` | `focus`, `page` and `ink` (the ink chosen) |
| `handwrite` | **practically nothing**: the block carries the header and that is it —the character being shown is work and lives in its own `/data/handwrite/`— (0.192.78) |
| `images` | `folder` and `picture`: the folder and the file of the open photo |
| `kakuro` | `board` (the board) and `sel` (the cell with the circle) |
| `lora` | `tab` (the tab) and `band` (the radio band chosen) |
| `map` | `zoom`, `follow`, `lat`/`lon` (where the map was), `goal` (the destination, if there was one) and `search` (what was written in the search box). **The tiles are not there**: they are a cache on the disc (0.2.0) |
| `mastermind` | `slot` (the cell of the cushion), `page` (the game or the settings) and `ring` (where the circle was) |
| `meteo` | `focus` (the widget with the circle) and `check:<name>`/`text:<name>` of what the person had chosen or written; **the window and the record of samples are in `fs.data`** |
| `moonlight` | `page`, `first` (the first row), `chosen`, `shot` and `query` |
| `paint` | `tool`, `size` and `level` (the brush, the thickness and the tone); **the drawing is not there**, since it is a document with its own file |
| `picross` | `picture` (the drawing) and `sel` (the cell with the circle) |
| `snake` | `paused` and, when the game is the CPU demo, `cells`, `food`, `dir`, `score`, `cpu`, `over` and `why` (the reason for an end, cut at the first line) (0.1.7) |
| `sudoku` | `sel` (the cell) and `pencil` (whether the notes are on) |
| `tetris` | `paused` and, when the game is the demo, `game` (points, lines, level and the piece that comes) and `well` (the well) (0.1.9; the saving of the demo could not see the well until 0.1.11, docs/30). **And the piece that comes is again the one in the box** (0.1.12): the `state` says which one it is, so `lastPiece` has to say the same when it is restored or the first birth can take out again the piece that the box shows (the owner: *"next piece does not change? they do not match"*). **And a restored game is reproducible** (0.1.13): the seed of `seed=N` is planted **before** reading the block and making the demo come back, because the first drawing of a game that returns already throws a piece from the box and a seed that arrived later did not fix that first throw |
| `contacts` | `folder` (the open label, empty at the root), `page` of the list and `focus` = the **name** of the row with the circle; **the contacts are not there** —they are a file of the app's `data/` and the disc is the only truth— (0.1.0). **And the two corners at the top are the system's** (0.1.1): the arrow that leaves a folder is the `back` mark and the key that makes a new card is the `plus`, both with the circle in the list and not in the header (docs/30) |
| `weather` | `page`, `focus`, `appid` and `lat`/`lon` (the place); **the responses and the history are in `fs.data`** |
| `luaperf` | **`key`**, the key of the page that had the focus (0.2.0); the numbers are not there, since they are of the boot and a new boot measures again |
| `notifications` | **`page`** of the list and **`open`**, the notification whose page is on the glass (0.2.0), named by its package, its title and the moment it was posted: the shade moves its rows every second and a page that kept the number of a row would open onto another one |
| `appdrawer` | **`page`** of the grid of the phone's apps (0.1.0); the pictures of the apps are in `fs.data` and not in the block |
| `2048`, `brokenapp`, `camera_on_demand`, `device_lock`, `elise`, `rainbow`, `speaker`, `tones` | **nothing**: eight apps that have no widget with a circle and no page to return to (the sixteen cells of 2048 are the game, `rainbow` does not even have `ui`, `brokenapp` is a sheet of seven buttons that remembers nothing, the padlock is a page that closes itself, `elise` plays a melody and that is it, `speaker` and `tones` have no page —the key of the camera, in `camera_on_demand`, lives in `fs.data` because it has to survive a reboot—). An empty block would be a kilobyte to say nothing |

**And what made it possible for all of these to come back for real** (0.189.52): the block was read with the trailing zeros
—`read(0, 1024)` returns the thousand and twenty-four bytes and what is written in it is shorter—, so the last line was
worth nothing: `tonumber` gets `nil` out of it and a name stops being the name. The span that cuts the text at the first
zero mark is now part of the code that is copied (docs/30), and that is why `fonts` and `shell` also come back where they should.

**The first one to premiere it is the font gallery** (0.189.27): `fonts` saves `page` (the page of the
shelf), `focus` (the row with the circle, **by the file name**) and `marked` (the row **with its specimen open**, which
the list draws with its own mark), reads the block **before placing anything** and clamps what it finds —a page
that no longer exists, a name that is no longer at the door—, saves on every change of shape (turning the page, opening a specimen,
coming back from it) and in `on_pause`, `on_save` and `on_close`, and **opens the specimen that the person had on the screen** when it
returns. It is the reference for the rest, and the launcher draws the same with the cell of the circle since 0.189.52.

**And the system terminal follows it** (0.189.29): `apps/shell` saves `tabs`, `tab` and a `text:t<n>`/`text:l<n>` per
tab —the title and **the last lines** of the terminal—, so a page that is text puts text in it and not only
numbers. **The session does not fit in it and is not faked**: a pipe of an app that has gone is nobody's pipe, so the second
one opens opens new sessions and what returns is the memory of what was read there (docs/30).

**And the clock too** (0.189.51): `apps/timeclock` saves `page` —the day or the sheet of the week— and `marked` —the mark
with the note open—, reads them before building anything, clamps them with `tonumber` and saves them on the change of sheet, when choosing
a row, when putting a mark and at the three doors of the farewell. **There is no preference inside**: the marks are app data and
live in `/data/timeclock/marks.txt`, and the hour and the battery are not there. It is an app that closes from the sheet of the
week and comes back to the sheet of the week, which is exactly what the rule asks of a two-faced page.

**And the launcher, which is the page that comes back the most** (0.189.52): `home_eink` saves `focus` = the app's id of the cell with the
circle, and with that the grid also comes back to the sheet the person was looking at —the page of a grid is the one of its `index`—.
The circle is moved by the system (0.179.4), so the launcher has no `on_focus` per cell: **the turn of the loop is
the only place that knows where the dial is**, and it compares `grid.index` with what it has already saved before copying it to the block. An id that the
disc no longer has is the first cell, which is what a page without memory does.
## 5 ter · What runs: the stopwatch and the countdown (0.189.103)

**A number that runs is not the shape of the view and does not go to `state`**: it goes to the app's data, with its own
file. And what goes there is not the number, but **the moment of the world at which it started** —`time.now_ms()`, the
gunpowder epoch of the board— plus what it was already counting, because that is the only pair that can be read again
after a reboot.

```
chrono	run|hold	<what it was already counting>	<the epoch it started at>
timer	run|hold	<what was left>	<the epoch it started at>
pick	<minutes>	<seconds>
```

- **The throw is measured with `sys.time_ms()`**, which is monotonic and does not jump when an NTP synchronisation arrives;
  `time.now_ms()` only serves to cross the hole of a reboot, and when the board has no time **it is said** instead of
  inventing a while.
- **`alarm.at` of the countdown carries `persist`**, like the daily alarm (`repeat`): a promise that does not survive an
  unplugging is a promise that does not sound, and the promise is put back **after** erasing the old ones.
  **And the daily alarm carries it too** (0.190.19, the owner: *"Does the Clock app set alarms? And does it raise … ?"*): the
  queue that comes back from the disc only carries the alarms that said so, and a deep sleep of this board is a reset —
  without `persist` the daily one armed itself, the system went down to wait for it and on returning the queue had lost it.
  It is the defect of the `Clock` that the test list of the board found, and not one of the queue: `raise` and `repeat` were
  both there, and the third field was not.
- **Every change of the running goes to the disc before drawing** (starting, stopping, setting to zero), and on returning
  the app writes again what it has read, with the new anchor: the value and the anchor move together or the next start
  counts it twice.
- **What the person had chosen** (the minutes and the seconds of a countdown) is also in the same file: it is not a
  preference, but it is not the shape of a widget that can come back on its own either. **And a field without a choice is a
  zero** (0.189.104): a duration does not ask for both fields, it only does not admit that it is of nothing.

**Where it is, in the apps of the disc**: `apps/clock` (the stopwatch and the countdown) and `apps/timeclock` (the marks,
which were already there since the port and are read with `time.now()`, and that is why a while that crosses a reboot is
still the one it was).

## 5 quater · The settings panel: one page per topic (0.189.106)

**The settings panel of the system does not come from any app of the paper: it is the page the owner asked for for the
settings of this system** —*"Lua app of system Settings … We will make a classic configuration panel, with tabs grouping
widgets by topic, buttons, textbox, togglebox, drop-downs…"*— and it is `apps/settings`, which is for administrator (`admin`
in the `permissions`) because privacy touches the lock of the screen. What it does is all of the system: **no widget drawn
by hand**.

- **The tabs are a system strip of more than one row** (0.189.106): seven tabs in 156 pixels are three rows of three cells
  of 172, and the finger that falls on the second row chooses a tab of the second row. **The tab the person was on goes to
  the `state`** (`tab=`), and with it the widget with the circle (`focus=`), never the number of a widget.
- **Every row is a widget of the system**: a `ui.checkbox` with the word inside (the words **are placed at
  `cb:box() + 10`** and their width is what is left, which is what makes the text not eat the capsule), a `ui.selector`
  that opens a `ui.picker`, a `ui.button` for the actions and a `ui.row` for what is only read (`title` and `detail`).
- **The questions are a card**: `ui.dialog` with the title, the text that adjusts itself and the two doors. **The card never
  reaches the bottom of the page**: while it is on top the finger and the dial are its own, and the only way out without
  choosing is a piece of paper on the side —a card that ends at the bottom border leaves no paper to touch—, so the panel
  leaves it forty pixels of paper below (plus the height of the help line).
- **What a row shows is read again from the system**: the field of a choice keeps the `index` that the app gave it, and a
  write made inside a card would leave it saying the old value. Every time a row is placed, the app asks the door for the
  value (`cfg.*`, `time.*`, `power.cpu()`) and puts it in: **what is seen is what the system has accepted**, also when it
  has refused what the app was asking it for.
- **A change of size makes the whole page again** (and this is the ceiling of this kind of page): a `ui.full_screen` or the
  lock of the screen make **a new view**, and a new view gives every canvas of the page what it had —the widgets die—. So
  every write that can move the screen goes through a `settle()` that compares `ui.caps()` with the size the page has: if it
  is the same, it places and draws; if not, it builds it all again and puts the circle back on the widget where it was. A
  page that only does `layout()` after a change of size crashes with `attempt to perform arithmetic on a nil value` at the
  first `cb:box()` —the panel's test found it, not the person— (docs/30, docs/90).
- **The tab of the processor is a measurement and not an opinion** (0.189.107 and 0.189.108, the owner: *"Number of
  instructions per cycle … Measurements have to be made with Lua per turn, give slow, normal, fast speed"* and *"the number
  is instructions of the virtual LUA machine it can execute per turn … if possible take the timings of the lua apps from the
  statistics, so the magic number can be valued"*). The switch is `power.cpu_auto()`, the three checkboxes are
  `cfg.freq(<mhz>, on)` —the steps between which the governor can move—, the drop-down of the speed fixes a step
  (`power.cpu`) and the one of the turn gives **four speeds with a name** (Slow 5 000, Normal 20 000, Fast 50 000 and Ultra-fast 100 000, under the
  ceiling of 200 000 of the door) and not a number alone, because the number is **the instructions of the Lua machine that a turn is worth before the system
  takes it back for the screen and the keys**.
- **And the figures come out from two sides, both measured on this board**: a round of `k = k + 1` is three instructions
  and the time of eight thousand rounds (the cheapest of three) says what one instruction costs with the turn of the kernel
  inside, so `sys.turn() / 3 × µs_per_volta` is the row "a turn of 20 000 = 2 ms"; and **`sys.stats()`** gives the real
  counters, which are three rows:
  - **"A whole turn"** is the average of `kernel.loop`: **what a turn of the whole system takes**, with the app, the
    devices, the clock and the wait inside (0.189.148). It is the number that the row above only *forecasts*: there it comes
    out of the price of one instruction and of the slice chosen, and here it comes out of the clock;
  - **"Of that, waiting"** is `queue.wait` between turns: the piece of that same turn that the board spent **stopped at the
    queue of events**. Without this row the number deceives —on a quiet board almost a whole turn of ten milliseconds is
    waiting, and it reads as a saturated CPU—, and the piece of work is what is left;
  - **"Of that, Lua"** is `lua.run` between turns: what there is of the app inside.

  The three rows are the same currency on the board and the parts fit inside the turn. **In the emulator they do not**:
  `kernel.loop` is measured with the clock of the PC, and the line of the record says so ("the clock of this PC, not the
  board's") so that a person does not look for an incoherence that belongs to the fake hardware (docs/85). With the three,
  a person chooses the number: a turn of forty milliseconds is a finger that waits forty, and what is gained is what the row
  of Lua says will be there longer (docs/30, docs/75, docs/95; `apps/luaperf` is the whole recipe of the measurement).
- **The pager of a drop-down is turned with the finger**: the card of a choice is a list of values by pages and the side
  gesture is the same —the system spends it and lifting the finger chooses nothing—, so an app does not have to do anything
  for it to work (docs/30).
- **The three apps that the system opens for a person are in the System tab** (0.189.109, the third at 0.189.150, the
  owner: *"Add an app selector to manage the settings … in the "System" tab where it says "App at start" well the same"*):
  the one of the start —the row **Home**, which is `cfg.home` and the one that comes out with the board—, **the one of the
  settings button of the panel** —the row **Settings**, `cfg.settings`— and **the one that covers the screen** —the row
  **Lock**, `cfg.lock`, which is `device_lock` as standard—, all three with the list of apps of the disc and `none` in
  front. **The settings app is not offered as the start app** —a page that opens the settings is not the page with which a
  board boots— and it is in the list of the button and in the one of the lock, which is its place (docs/30, docs/40). **The
  names are the ones the owner asked for** (`Home`, `Settings` and `Lock`): a row that says `Home` says what the setting is
  and not what a variable is called.
- **And the finger as a door to sleep** (0.190.16): the row **Wake on touch** is `cfg.touch_wake` and comes **off**, because
  a panel woken up by feeling a finger is current during the whole sleep. The row is only there **where the board can feel
  it** (`caps.touch`), and on a board without touch the parameter **is ignored**: it is saved and does nothing, which is
  what the owner asked for on 19/11 (docs/30, docs/50, docs/60).
- **And the row "Light sleep instead of wait"** (0.190.63, the owner: *"[X] Light sleep instead of wait. Apply lightSleep
  wherever you can"*): it is `cfg.nap`, it comes **on** and it is the first switch of the Battery tab: the waits of the
  system —the turn when there is nothing, the ink of the screen, the margin of the card— are spent with a light sleep instead
  of awake, and the page says what the system does and not what it has asked for. A board that does not know how waits as
  always and the switch is not a broken promise (docs/30, docs/50, docs/60).
- **And the Battery tab has the sleep of the board** (0.190.5, the owner: *"Where is the option in Settings to deactivate
  it?"*): the switch **Sleep when idle** is `cfg.sleep` and what it does is the policy of law 9 —the board turns off until
  the next alarm when nobody has touched it for the time of *Sleep after*—, which is a setting and not a law because there
  are afternoons when a person wants the board awake. What the row shows is what the policy has, and the answer is saved so
  that the next boot does not undo it (docs/30, docs/60). **And the time of quiet is a drop-down** (0.190.9, the owner: *"a
  drop-down selector … to select when it goes into DeepSleep"*): the row **Sleep after** opens the choice card of the system
  with three times —5, 10 and 15 minutes—, which is `cfg.idle`, the same path as the row *Lock after* of Privacy (the
  drop-down and not a checkbox, because they are three values and not two).
- **The Privacy tab is the lock** (0.189.150): the switch **Lock the screen** writes `cfg.lockon` —the bar does not
  disappear, because what covers the screen is an app and not a bar that hides itself— and the row **Lock after** chooses
  **5, 10 or 15 minutes** with ten as standard, which is `cfg.lockafter`. With the switch on and no page chosen, the line
  below the rows says it ("No lock app: choose one in System") and the record puts the command there, instead of starting a
  page that does not exist (docs/30, docs/60).
- **The Disk tab says where the data of the apps live** (0.190.8, the owner: *"why are the historic data of Battery and
  TimeClock lost when uploading a new firmware? … and I have an SD"*): `/data/<id>/` was always the flash and `-t uploadfs`
  rewrites the whole partition, and now **it follows the preferred disc** —the row **Preferred disk** right above, which is
  `fs.cfg` since always—, so there is no new setting and no new door: the row **Apps data** only reads and takes the answer
  from `fs.mounts()` (the `type` of the `/data` row), because what a person wants to know before flashing is **where it has
  really ended up**. A second preference for the same question would be two rows that can say different things and twenty
  bytes of DRAM that the Paper does not have (18/11: `dram0_0_seg` overflowed by 24 bytes) (docs/70, docs/80).
- **What the page writes is `cfg`'s and what the person left half done is `state`'s**: the hours and the date are saved
  with `time.set`, the zone with `time.tz`, the calendar with `time.week`/`time.dst` (and `time.leap()` is only asked), the
  disc with `fs.cfg`, the processor with `power.cpu`, and the keyboard, the boot, the start, the order, the turn, the cursor
  and the floor of the data with `cfg.*` (docs/30 § "`cfg`"). **The tab and the circle are the page's.**

**The local hour of a person is converted by the system** (0.189.130): `time.set` counts in UTC and
**`time.epoch(y, m, d, h, min)`** is its inverse —it carries the effective offset, the one of the map plus daylight saving
time—, so the page has no arithmetic of its own. The one that was here —`days_from_civil` and `time.tz()`, Hinnant's— left
with the call: it was the third way of reaching the person's hour and **it ignored `time.dst()`**, and that is why a clock
set from this panel stayed an hour off from what the page of the time zone said (docs/30, docs/60).

```lua
local function epoch_of(day, month, hour, minute)
  local today = time.date()
  if today == nil then return nil end
  return time.epoch(today.year, month, day, hour, minute)
end
```

**And the button of the hour waits and tells the truth** (0.189.143): `net.ntp` is a promise of the kernel like any other
request of the radio and the button called it **without `await`** —`pcall` answered `true` with the promise in hand, so the
page said "The hour comes from the network" on a board without any saved network—; now the call goes inside a `pcall` with a
term of eight seconds and the refusal arrives with a sentence of a person (the same one the page of the time zone uses).
**And the line below the rows is drawn**: the action of a button runs in the loop of the page and nobody asked for the page
afterwards, so what the button said was written and was not seen until something else repainted the page (docs/30, docs/60).

**The zones of the drop-down are whole hours** (0.189.142, the owner: *"Remove the +30 selection from the time zones, I have
never seen that it was +X.5, always hours +1, -3, +3…"*): from -12:00 to +14:00, one hour per row. The system accepts any
minute (`cfg tz 90` is an hour and a half) and a board set that way shows the empty row, which is what the page can truly
say.

**And a row that shows the hour of the screen and saves another one has to say so** (0.189.141): the row **Time zone** shows
`time.offset()` —the number that the strip of the bar and the page of the time zone show— and saves `time.tz()`, which is the
number of the map. With the box of daylight saving ticked the two numbers are an hour apart, and the first version of this
row showed +04:00 and saved +04:00: **opening the drop-down and accepting the value that was already there moved the clock of
the board one hour more**. What is saved is what is shown minus the hour of the box, and the page says it in a line of the
record (`settings: zone +03:00, and the board shows +04:00`) so that the case can see both numbers at once (docs/30, docs/60).

**What is still not there, and why** (and it is the honest answer to half a list of the owner): the panel has seven tabs and
only the ones that have a door behind them. **They are already there**: the three speeds of the processor with its white list
and the speed of the turn with a name (0.189.107 and 0.189.108, with the figures measured on the board) and **the app of the
settings button** (0.189.109, which is in the System tab with the same selector as the start app) and **the lock of the
screen** (0.189.150: the row `Lock`, the switch and the minutes of the Privacy tab). **Missing** are the policy of
thumbnails, the sessions on the disc, the NTP at boot, the painted paper of the background, the splash of its own with the
file browser and the PIN: **none of these is a setting of the kernel yet**, and a row that writes nothing is worse than a row
that is not there. The times of light and deep sleep are not a row either: the energy policy decides them (docs/60), and
what can be chosen there is the lock that comes after. Each one is a job of a subsystem with its door, its test and its
document.

**And what is tested, is tested with the finger and with the dial** (`test_apps`,
`test_the_panel_of_settings_writes_through_the_doors_of_the_system`): a tab of the second row is chosen with a finger, the
arrow of a `ui.selector` opens the `ui.picker` and **the dial chooses the value** (the three keys of the Paper are centre,
up and down: key 0, 1 and 2), a finger chooses the hour in the quadrant of the card, the button writes the hour to the
board, the switch of privacy turns `cfg.lockon` on and off —the bar stays where it is, which is the change of 0.189.150—,
and an erasure asks before.

## 6 · The tests, and the version of the app

- **Every port carries a test that starts the app for real** (`test_apps`, docs/80): the app is copied from the
  repository to the disc of the test, it is run with `run <id>`, the keys are pressed or the screen of the emulator
  is touched, and what the app says on the console is read. An app that has never been started is not
  ported.
- **The app raises its own version** (`version` of the manifest) every time it changes, like the system
  raises its own: the calculator was born at 0.1.0 and is at 0.2.0, and `about` goes from 0.1.0 to 0.3.0. An app
  that changes and keeps the same number is lying about what it carries.
- **And each library its own** (0.186.0, literal: *"the apps and libraries also go up in version with the
  changes… everything has to go up in version if it is modified"*): the commit that touches
  `lib/<name>/` raises the `version` of the `library.json`, with the same word X/Y/Z. **It is not decorative**:
  `apps/about/res/libs.txt` is generated from these numbers (`tools/gen_about.py`, and `--check` says whether the
  file has fallen behind), so a library that has moved without saying so is a page of the About that
  lies. `tools/check_version.py` refuses the commit that does it wrong, and the task
  `lunokOS: check versions` asks before making the commit (docs/40, docs/80).
- **And the version of the system** also goes up in the same commit (law 10 of the README).
## 6 bis · The big port: `timeclock` (0.125.0)

`Timeclock` is the first ported app that **does not fit in one file** of the original: there it was `pos_launch.lua` (1 187
lines), `day.lua` (660) and `week.lua` (163), with the two modules loaded by `files.load()`. Five things that this
port taught and that are worth for the next one:

- **A module does not travel as a module.** `dofile`, `loadfile` and `load` are `nil` in an app's state (docs/20), so
  `day.lua` and `week.lua` **cannot be loaded**: the three parts are a single file of 1 250 lines, with the usual order
  —data, drawing, page— and the header of each part saying which file of the original it comes from.
- **The price of the source is said at the worst moment and not on the page.** The app makes **44 545 B** and the ceiling
  of source of the shell was 32 768 B (`too big to run`): the ceiling is **49 152 B** since this version (and **65 536 B**
  since 0.143.0, docs/75), and it costs no RAM while
  the app runs because the block is returned once the chunk is already compiled (docs/75). The chunk that is left is **21 578 B**
  without debug names.
- **Drawing a graph is a `ui.canvas`.** The original drew it in `on_draw()`, which does not exist here; a canvas with its
  own `on_draw` does the same job and on top has its buffer and its damage (docs/30). The four inks
  (paper 15, grid 11, rest 8, work 0) fit there in the same table of sixteen greys.
- **An icon of the private area of Unicode can be carried, and the path is the one of the original** (9/11, 0.173.0). The
  three keys of the original were glyphs U+F04B, U+F04C and U+F04D of a `keys.pof` that **was not a drawing at all**: it was
  `tools/fontgen.py` run over **`FontAwesome.otf`**, and the code of the private area only said where the figure lived
  (README of the original, 27/10). Here the text is **one byte per character**, and the equivalent chamber is the one of the
  codes below space (docs/30): the five figures —play, pause, stop, the eye that opens the week and the arrow back— are
  the codes `1` to `5` of `apps/timeclock/res/keys.ttf`, which `tools/make_keys.py` makes **with the glyphs of the same
  `FontAwesome.otf`**, and the `title` of each button draws them with `botó:font(cara)` —what the original did with
  `set_text()` on a key that was already a widget of the system—. And if the face is not there, the keys
  say `Start`, `Pause`/`Resume`, `End` and `Week`/`Day`, which is what the original itself did when it lacked the face.
- **A person's hour is not the hour of the chip**, and that was a new call of the system: `time.utc()`, `time.date()`
  and `time.tz()` with `cfg tz +01:00`, and the calendar has its setting in `cfg week` (docs/30, docs/60) —the leap day is not
  a setting: the date's `time.leap()` counts it. An app that says "from 7 to 19" has to say it in the hour of whoever
  reads it, and the offset is something the system has to know, not every app.

**And what could be copied whole**: the format of the file of entries (`2026-11-01|09:00:00|S`, it only grows,
the day is read like the tail of the file), the one of the notes (a separate file because a note is edited and an edit is
a rewrite), the work window from 07:00 to 19:00 that cuts every interval before adding it, the day that is drawn (the last one
with entries and not today) and the average of the days that have entries. The sizes are again the ones of the original
in line pixels: `small` 33, `body` 43 and `title` 57, and the row of a key is 84 px —and the figure of a key is 39
px, which is the 41 of the original, measured on the outlines of the file (0.173.0)—.

**And two touch-ups of the owner on the sheet of the week** (0.189.51). The first, that **a week that starts again says
nothing**: the letter said *"when the week passes it starts again, I want a line of the average of the other
samples to come out (same day of the week)"*, and every column of the graph now carries a **line of two pixels** at the height of what
that day of the week has been worth **the four weeks behind** (`kMeanDays = 28`, that is the tail of the file that is already
read). It is the **work** and not the total —the number that the row of the sheet already says "avg"— and it only counts the days with
marks: a Monday nobody worked is not a zero. **The scale includes the means**, because a line higher
than the highest day of this week would be drawn outside the sheet, and the log says the number of each day
(`timeclock: mean Mon 4h 30m in 2, …`), with `--` and not a zero when there is no other sample. The second, that **the legend
stepped on itself**: *"the legend of [ ] Work and [ ] Rest are overlapping"*, and it was true because the positions were by eye
(`rect(92)` and `text(114)`) and were valid with the five by seven table of the flash and not with the eleven line pixels of the face
of the disc. Now it is measured with `ui.text_width` and each thing starts where the previous one ends plus eighteen pixels, and there are **three**
things: `Work`, `Rest` and the line of the mean, which is the one that explains the graph.

## 7 · The list, in order

1. Read the manifest, the entry and the `res/` of the original (and the icon of the master).
2. Copy the resources: `icon-source.png`, the icon made with `tools/make_icon.py`, the `splash`
   **composed** with `tools/app_splash.py` if there was one, and the rest of `res/`.
3. Write the app with the **layout** of the original: panels with the same `padding`/`gap`, widgets
   with the same properties, sizes in line pixels.
4. Write the manifest: `title`, `author`, `version` (**0.1.0 the first time**), `entry`,
   `boards`, `permissions`, `icon`, `splash` if there is one, `description`. **`permissions` is not optional in fact** (1.0.0):
   the machine of the app is made with the tables of this list and no others, so a ported app without
   `permissions` starts with all the tables at `nil` and crashes on the first line. `tools/check_permissions.py --write`
   writes them all looking at the code, and the build refuses the one that is not there (docs/40).
5. Run it in the emulator: `--flash build/disk/emulator --sd` the tree, and look at the log and the drawings.
6. Write the test in `test_apps` and compile it (running it wants permission, docs/80).
7. Put it in the list of the board if it has to travel (`custom_apps`, docs/70).
8. Raise the version of the system and write the commit with the measured numbers.
## 8 · The set of apps, and what there is ported (8/11)

**The apps of this repository are the ones of the paper project, ported one by one.** The set is the one of
`OLD/PaperOS/data/app`, which has **24** folders, and no other one is invented: an app that is not there is not an app
of this system. The 60 folders that `apps/` had before 8/11 were deleted because they did not come from there, and
the deletion is in the commit of 0.152.6 with the number in front.

**The exception is the launcher** (0.153.0): `home_eink` does not come from the paper project because there the start menu is
**of the system** —a screen in C++ of the kernel, not a Lua app— and here it is an app, with its calls
(`apps.list()` and `app.run`, docs/30). It is the only app of this tree that is not a port, and the day PaperOS
has one in Lua it is compared with this one.

Ported and travelling today, **nineteen** (`home_eink` goes apart, below):

| Original | Id here | Version |
|---|---|---|
| `About` | `about` | 0.5.173 |
| `Banner` | `banner` | 0.1.0 |
| `Calculator` | `calculator` | 0.2.2 |
| `Clock` | `clock` | 0.1.9 |
| `Device Lock` (from `src/apps/lock_app.cpp`) | `device_lock` | 0.1.3 |
| `Editor` | `editor` | 0.1.1 |
| `EPUB` | `reader` | 0.1.1 |
| `Timeclock` | `timeclock` | 0.2.2 |
| `2048` | `2048` | 0.2.4 |
| `Life` | `life` | 0.1.6 |
| `Battery` | `battery` | 0.1.5 |
| `Energy` | `energy` | 0.1.5 |
| `Meteo` | `meteo` | 0.1.1 |
| `Agenda` | `agenda` | 0.1.8 |
| `Snake` | `snake` | 0.1.2 |
| `Tetris` | `tetris` | 0.1.13 |
| `Files` | `files` | 0.3.7 |
| `Contacts` | `contacts` | 0.1.1 |
| `Jellyfin` | `jellyfin` | 0.1.0 |
| `Password` | `password` | 0.1.0 |
| `System info` (from `src/apps/info_app.cpp`, internal screen) | `stats` | 0.1.0 |

**The "Version" column is the one of today's `manifest.json` and not the one of the day it was ported** (0.190.7): a commit that touches an app
raises the number and **touches this row in the same commit**, or the table ends up saying what is no longer (docs/40, docs/80).

And apart, **the ones that are not ports**:

- **`home_eink`** (`title` *Home*, 0.2.0), the launcher: the grid of the apps of the disc with the icon and the name of
  each one, and a finger or the centre on a cell starts that app. It does not list the launchers —not even itself—,
  and it is the page where the person returns when the app they have opened ends (0.153.0). Its manifest says
  `"launcher": true` and its icon is the ninth drawing of `tools/icons/` that has been made for it (`Home.png`).
  **The pages are its own** (0.154.1): the grid is a piece of the names —the cells of the other pages do not reach
  the widget, because a grid of the system hides the ones that do not fit and the page does not follow them when the circle is
  on the cells— and the band of the foot has two arrows and the number of the page (`1 / 1` when everything fits, with the two
  arrows off). The page is turned in two ways: the finger on an arrow, or the dial up to the arrow and the
  centre; the turn is made by the loop of the app and not by the click, because the widget that has taken it cannot give it to itself
  while it runs.
- **`bthid` and `btkbd`** (*btHID Mouse* 0.4.0 and *btHID Keyboard* 0.2.0), the two apps that make this board the mouse and the keyboard
  of another device. They do not come from the paper project: there the Bluetooth was not there and the panel did not act as HID. What is house
  is their look —the waiting page with a single switch, the status line and the log of each step— and what uses them,
  which is the HAL of 0.190.204 (docs/30, docs/50). **Since 0.191.0 the two share the link**: the board publishes the keyboard and
  the mouse always, so when going from one app to the other the other device does not have to be paired again.
- **`probe`**, which **is not a screen**: it is a temporary instrument of the emulator that repeats the boot of the reader
  by stations and says which one has not survived (0.151.12). It leaves when it is no longer needed, and its id comes out of the list
  of the test in the same commit.

The **seven** that are missing, and which are the queue of this job: `FRAM`, `Jellyfin`, `News`, `Pacman`, `Paint`, `SerialFUSE`
and `Tamagotchi`.

**What `Stats` taught** (0.192.36, the port of a screen that **was not a Lua app** but a C++ page of the kernel,
hidden and opened by name —`info_app.cpp`, the one that was opened from `tools`):

- **A diagnostic screen can be made in Lua if the kernel already measures**: what the original read from the system (`SystemStatus`) here is
  `sys.stats()`, `sys.heap()`, `sys.board` and `power.battery`, and no new door has had to be made for the memory or for the board.
- **`sys.stats` was missing three of the seven columns of the prompt's table** (the shortest, the longest and when it was the last one): now
  it returns them **behind** the two of always, so `local calls, us = sys.stats(w)` is still true and a page can say what
  a counter costs **when it goes wrong** and not only on average.
- **The listing of sessions is not an app's** and the page does not open it: `fs_ops::allowed` lets you read your own ground, `/cfg`, `/apps`,
  `/fonts`, `/sd` and the raw memory, and `/session` is not there —it is the prompt's—. The third tab is what `info_app` showed and not a
  forced door (docs/30, docs/70).
- **The widgets of the system do the work**: a `ui.tabs` for the three sheets and a `ui.list` with `title`/`detail`/`subtitle` for the
  rows, with the pager of the system at the foot. The original had a vertical `Panel`, a title and a list of rows: the shape is the
  same and what changes is who draws the rows.
- **And the size is asked before making the widgets** (`build` asked `ui.caps()` to `layout`, which runs later): a widget born with
  zero pixels is a blank page, and it was seen twice more in the emulator —`shape` declared after the function that reads it, and
  `ui.invalidate` when the method is the widget's (`self:invalidate()`)—.

**What `Banner` taught** (0.192.29, the simplest port that was left and the first one that draws **dots** instead of
letters):

- **The shapes travel inside the app**, as on the paper: no face of the system draws a matrix of dots and a 5 x 7 is a
  table of seven numbers per character. The only primitive it uses is `ui.rect`, because a lit dot is a filled square.
- **The cell is measured from the short side** (0.92 of it between seven rows) and the drawing turns itself: the columns of the sign go
  by the long border and the rows of a letter by the short one, so the sign comes out **without ever asking the system to turn
  the panel**.
- **The step of a frame is `du` and not the `du4` of the original**: here the `du4` is measured as a mode that **does not draw** (it says
  yes and the screen does not change, docs/30), and the sign is ink and paper, which is what `du` does with two tones and 120 ms.
- **The page of the widgets is made once and is moved** (`build_page` / `place_page`): the keyboard makes the view shorter and
  the app knows it by the size, and a page that made the text box again in that turn would close the keyboard that the person
  is using. It is the same lesson of the `Clock`, and here it was seen straight away.
- **The wish of `Play` is made in the next turn** (`want_play`): a full screen asked for inside the hook of the button undid itself
  —and the view went back to the 892 rows with the bar hidden—, which is the `wanted` of the Clock once again.
- **And the sign starts with the name already on the screen** (`scroll = gridCols - 2`): the original made it come in from outside and a badge
  that shows nothing for six seconds after pressing `Play` is a badge that looks broken. The following turns do
  come in from the tip, like the sign of a shop.

**And the `ImageViewer` has not been ported: another one has been made** (0.192.27). The one of the paper was **a selector of memories and folders
with a viewer inside**, and the owner cut it off outright the day it was being discussed —*"Do not make a browser inside the image viewer app!
we already have "Files" for that"*—: the tree is `Files`', and `apps/images` is **only the screen that an image deserves**.
It opens with a file (a row of `Files`, `open png /sd/foto.png`, `run images <path>`), shows it whole at the largest size that
keeps its shape, and the sides of the screen go to the image of the side **of the same folder**, which is what the old one did
when it was given a path. The middle hides the foot and the way out is the system's. **And the thumbnail is no longer made by it**: the
`.cache.ics` faces are written by the system when a file is drawn as an icon (`fs.thumbnail`, 0.192.38) and the viewer only draws the whole
photo —what the owner asked: *"the apps must not be the ones that make the thumbnails, but the system … The apps do not have to do anything"*—.

**What `Tetris` taught** (0.190.253, and the three things the owner asked for before starting: *"Tetris, as with
the snake, a lot of care when making the port. Notice that the board draws as little as possible and everything is black and white. Do not make the gamePad.
We will use the fingers to turn the piece (pressing on it) or move it left, right or down"*):

- **A game of two inks is not a game without colours: it is a game that can be drawn without going through the slow mode.** The old one carried
  four tones so that the panel chose `du4`; here there is **ink and paper and that is it**, so the mode is **`du`** —two tones and
  120 ms, the fastest this screen has— and the game never pays a pass of quality. And the drawing is **a single one** for the
  piece that falls, the stack and the box of the `Next`: a square of ink with a pixel of paper at the side, which is what makes two
  cells side by side read as two.
- **And from there comes the consequence that the old one had to pay for**: if the cell of the game and the cell of the stack are the same
  drawing, **a piece that lands costs nothing to draw**. The old one had to repaint the cells that settled —its piece
  was an outline and its stack was solid, and what was seen were cells half drawn (12/10)—; here what is drawn is the
  one that moves, and it is **at most eight boxes in a single present**.
- **The fingers are not a game controller with fewer buttons: they are another way of saying the same four things.** A touch
  **on the piece** (the box it occupies, holes included) turns it; a touch on one side moves it one column; a touch below drops it
  one row, and the floor is the landing (the `soft drop` of the original). **And a touch on top also turns it**, because upwards is not a
  path that makes a piece —of the four directions of the cross, the finger has three and a turn—.
- **And the slide plays, because a gesture that does nothing is a lost move** (0.192.58, the owner: *"The gestures swallow the
  events that belong to them and sometimes while playing it is difficult to make a tap and a drop or swipe is made, losing valuable time of game.
  Let it be detection both ways (tap and drop) so the user will get the movement they are looking for"*): **the left and the right
  move the piece one column per each width that the finger has walked**, **down lets it fall to the floor in one go** (what a
  swipe down means, and not a row like the touch below) and **up turns it**. The touch and its place command as always, and a
  slide shorter than half a quadrant is a touch that has trembled: the two detections live together and the finger gets the movement it was
  looking for by either of the two paths.
- **And the law of the turn is respected**: the rotation system of the original has no *wall kick* and no *lock delay*, so a turn
  that does not fit **does not happen** and the finger gets nothing. It is the same that `Snake` taught: the rule is translated, not adapted.
- **And the end of a game is seen, with its numbers** (0.192.58, the owner: *"on the Snake you see "Game over" and the points it has
  made and how the game was. But on the Tetris the same does not happen? I want the same to be done"*): the band says `GAME OVER` with **the
  points, the lines and the level** below, and the bottom line says the end. The hole was that the real end —a piece that cannot
  be born after a landed one that makes no line— left without painting it.
- **What could be tested without a board, and it is what makes the port able to be called finished**: the Lua harness of the port gave it
  **93 lines and 5 020 points in twenty minutes of CPU game** (the classic evaluator of the old one, with the filling of holes and the
  unevenness of the stack) without ever filling the well, and the four states of the 1989 scoring are there exact: **40, 100, 300 and
  1 200** points for one, two, three and four lines, multiplied by the level plus one, with the level going up when the points of the level
  are there (500 × (level + 1), the rule that the old one wrote so that the bar and the number cannot contradict each other).
- **And two more things that are only seen playing, and the old one already had them written** (0.190.256, the owner: *"The pieces lose their shape when
  they turn!!! check the original code well"*): **a mark that nobody draws is drawn in the next move** —`lock` left the well, called
  `spawn` and went away without drawing, and the four marks of the birth came out behind the ones of paper of the first move, so
  the piece came back to the cell it had left (what is born is drawn by whoever makes it, and `spawn` marks nothing)—, and **`du` draws but does not
  clean**, so a repainted cell leaves a shadow on the screen (2,0 of ghost per row, measured on the old one) and the game has to have
  **the clean of the trail**: the rectangle the piece has gone through is repainted whole and is pushed up in one pass of `gld16`, every twelve
  moves. It is the price of playing in `du` and the old one paid it all the same (docs/50).
**What `Files` taught** (0.190.257, the owner: *"So let's port "Files", it is a complex and big app, We will make a
change... in this app there are tabs to go to the SD or to the littlefs, with the vfs we no longer need it, everything hangs from a single
unit. Analyse the code well, review all the features it has, I want an exact copy"*):

- **A tab per memory was the model of the old one and here it is a folder.** Its two tabs (`sd`, `littlefs`) were what its
  storage answered —a list of units—; this system has **one tree** (docs/70), so the strip of tabs and the `Disk` menu are
  gone, the screen opens at `/` —what `ls /` says, mount by mount— and **everything else is the old app**: the four menus,
  the detail of a row, the finger of three things (a tap opens, a swipe up goes up, a hold selects), the three cards, the
  clipboard with a queue and the modal of three bars.
- **And what the port had to ask the kernel for are three doors and a half**: the administrator's authority over the disk
  (`admin` in the permissions, the way the owner chose), `apps.opener(name)` —the extension is a question for the manifests and not a
  table the browser keeps (the old screen had three `if`s and every new app meant touching it)—, `app.run(id, back, flags,
  path)` —the second half, because a browser that knows who opens a file has to give it the file— and nothing else. **The
  half door is the `page_at` of the pager** (0.190.257): the strip of balls of this system is a state and not a door, so
  **a touch on a ball does not jump pages** and the pages are turned with the finger and with the keys; the old one
  allowed it because its pager was its own.
- **The cards are made when they are asked for and given back when they are answered.** The paper project built its three cards once and
  hid them, because the pools of widgets were fixed and a card built per use asked for a second set of widgets every time;
  here a widget is given back with `release()` and the page under it is painted again, so **the card of the name
  (`ui.selector` + `ui.textbox` + two buttons), the one of the rename and the one of the question** exist while the question lasts.
  And the question of killing is a `ui.dialog` of the system, which already carries its "a finger outside is the cancel" (docs/30, docs/90).
- **The copy is the same two-pass one and the same queue, but the modal is no longer drawn by hand.** The old screen painted the
  card of the copy by hand —white, rounded, a rule, three rows of label, value and bar— and paid for it with the three passes
  of the clean of a modal and a budget it had to ask for four seconds at a time; here it is **a panel with three
  `ui.progress` and a few labels**, and the ink is the system's to mark. Two passes cut in turns, the tree walked with an
  explicit stack, a few blocks per turn and one repaint when the modal has something new to say: **a copy of a folder across
  the two disks is one job and the board keeps answering** (measured in the harness of the port: three files of a folder
  copied to the card, in turns, with the count first).
- **And a drop that stayed in the tree** (0.190.257, and it was the most expensive defect of the port): a released widget stayed in its
  father's `children` table until that father was drawn again, and a widget that **counts** its children —a `ui.list`, which
  says how many pages it has and where the row of each page goes— counted the dead ones: ten rows given and ten new ones made two
  pages, the new ones went outside the frame (the page did not change on entering a folder) and the foot of the widget came out on top
  of the app's. **It is the kernel's and it has been fixed there**: `release()` takes the widget out of the tree that the app sees, asking the father
  before the number of the child goes away. The lesson for an app: **a row that has been given cannot count anywhere**, and the
  number of live children of a widget can be said in the record (`[FILES] … 10 rows`) so that next time it is seen in one line.
- **And two things that are only seen with the finger on them** (0.190.257, the owner, with the Files in hand: *"Two pagers of
  balls appear.... one over the other! and the page does not pass. It does not let you browse subdirectories"*): **a row has to be a stop of the
  dial or the finger never finds it** —`focusable` is not only the traversal of the keys, it is the box that the touch asks, and the
  old one could make the list unfocusable because its browser and its finger were two different machines—, and **the foot of a
  `ui.list` has to be reserved always** if the app has its own pager: the widget draws one when it has more than one page of rows and
  a `per_page` that fills the box to the last pixel asks for two (docs/30, docs/90).
- **The drawing of a row is of the primitives and not of a font** (the old app took `f114` and `f016` from its icon font at 64
  px): a folder and a page of lines, which costs no file, is sharp at any size and —the reason it matters— **turns with the
  row** when the row is the chosen one, which a PNG does not do. **And a row of a photo draws the photo** (0.192.38, the owner: *"let
  the Files app use them as the icon for that file"*): it asks for the face of the file with `fs.thumbnail` —the cache that the system finds
  or writes at the side, `.<name>.cache.ics`— and it draws it in the square of the icon, without enlarging it; if the system cannot make one
  (a text, a folder, a volume that cannot be written to) the row is the drawing of its kind, as before.
- **And the view that is remembered is the path and the page** (the `state` session): not the selection, which is something a person is
  doing and the row it was on may not exist when the page comes back, and not the hidden files, which are a decision about looking and
  live in `/cfg/files/settings.txt` —the folder of the app inside the settings, which with the wide door of the administrator has to be
  said with its name (docs/30, docs/70)—.

**What `Password` taught** (0.190.258, the owner: *"We will make the password one;"* with the two pages of the IDF of
cryptography in hand, and *"Review the original code in depth and make it the same"*):

- **Cryptography is a door of the system and not app code, and here the door is the kernel's.** PBKDF2 is by construction the
  part that costs, and written in Lua it would give a few iterations —and a few iterations is a password that falls in an
  afternoon—, so `crypto.random/key/seal/open` are four calls and the arithmetic lives in `lib/kernel/src/crypto.cpp`
  (docs/30). **And it comes from the paper project whole**, not rewritten: the block is the same (`nonce(12) | ciphertext | tag(16)`)
  and therefore **a vault written there opens here and the other way round**, which is what "an exact copy" means when what is copied
  is a file.
- **And it is not mbedTLS, and it is a decision that can be said in one line**: the suite of this system is the one of a PC that does not have ESP-IDF
  inside —a door that cannot be tested on the host is a door that nobody tests— and the ChaCha20-Poly1305 of mbedTLS is a
  different tag over another layout, so it would have changed the file. What has been taken from the hardware is
  **the randomness**: `pal::random_bytes()` asks the band for entropy every time —`esp_fill_random()` with the radio on and the
  window of `bootloader_random_enable()` when it is not, closed before anything touches the ADC, which is what the documentation of
  IDF 5.2.1 says— and the shuffler of always (`pal::random()`) stays for the seeds and the simulations.
- **The vault lives on the card and no new door is needed.** Here the card is not a unit that an app chooses: it is `/data`, **the
  ground of the app, which follows the preferred disc** (docs/70), so the vault is `/data/password/passwords.pwdb` and the app
  asks `fs.mounts()` which memory `/data` is before writing a byte to it. A vault that is not on the card opens and
  is read, read-only, and the three doors that would write say the reason — and **the question is asked to the file at every door**
  (`vault.editable(state)`) and not to the number that was read on opening, because a card that leaves the reader halfway has
  to be seen on the next copy and not after the entry has left the memory.
- **The safe save is no longer the app's**: `fs.write` is the whole file or the old one, never half (docs/70), so the
  `passwords.tmp`, the erase and the rename of the paper project are three lines that do not exist here and a recovery
  that the kernel gives to everyone.
- **Four screens made and given back, and not four hidden screens.** The old one built its four pages once
  and hid them because the pool of widgets was fixed; here the page is built when it arrives and is given with
  `release()` —which takes the whole tree, child and grandchild— and what stays between two screens is **the cursor of a box that
  is written over itself**: the form changes the text of the box and the words of its two buttons instead of being made
  again, which is one pass of paint for a word.
- **And what the page had to learn from the screen**: `ui.caps()` says that the view of an app **starts at row 48**, so
  the canvas is already below the bar and reserving `kBarHeight` in it is forty-seven pixels of air that nobody asked for (the
  `files` reserves them and its path starts forty-seven pixels lower than it seems); and **the reason of a refusal is a
  widget of the page**, so a page that is written over itself has to be made again when it has to say that an empty
  entry is not saved, or the sentence comes out nowhere.
- **And something that the old one could not do and here is free**: the vault can be opened **from `Files`** (`"opens": "pwdb"` and
  `app.args.path`), and that path is writable even if the ground of the app is not on the card, because the authority of the
  prompt is over that file and that is it (docs/70). It is the first port that takes advantage of the fourth argument of `app.run` that
  `files` gave birth to.

**What `Snake` taught** (0.190.241, the first port that **changes the controller** because the owner asked for it:
*"Make the port of the snake, but do not put the game controller. We will use the screen to guide the worm. Taps."*):

- **A controller of the system that is removed is not translated, it is thought again.** The old one carried a cross, a dial and two capsules
  (`paperos.ui.pad.only{}`); here the field is the controller and **a touch says where the head has to go**: the axis with more
  travel decides, and a touch that points backwards is read as the lateral half it wanted —a finger that wants to turn and
  pushes backwards is not a finger asking for a wall—. And the turn that would flip the worm **does not happen**, which is the rule that
  the old Tetris had already written.
- **The redraw to the millimetre is a policy and not a drawing**: one step paints the cells that have changed (two to four
  boxes in **one** present of `du4`, which is what the old one measured: 120 ms and no flicker), the scoreboard is a box
  of its own in `gld16` and only when the number moves, and the whole page is painted once —on opening, on changing the size and on
  starting a game—. What the old one had and this one does not: its `canvas` and the trail of seven greys, because here the kernel joins the
  boxes of one present and the threshold of the ghost is the system's (docs/50).
- **And the CPU is there** (0.190.242, the owner: *"did you also port the cpu-player?"* — and it was not, and it was ported): the two
  rules of the old one (it wants the food and cannot close itself in), the flood filling with **one generation per filling** —the one the old one
  had to learn the hard way: with a single one per step, the second path found the neighbours already marked and answered "one cell", and the
  CPU went in circles; measured there, **two pieces in four hundred steps**—, its own level that goes up by eating, and **a touch on the field
  that takes it**, which is what the old one did with any key. The door is a third button of the strip, `Demo`, because this
  page has no card of the system to ask it. Measured with the bench: **34 pieces in 489 steps**.
- **The beat is a date and not the wait of the turn**: the step expires at `nextStep` and the loop looks at the finger every sixteen
  milliseconds, so a touch falls while the worm goes between two cells; and what the screen takes to paint **is not
  discounted from the beat** (the step counts from the previous one), with a limit when the paint lasts longer than a step, because the
  panel cannot go faster than a present and it is worth more to say it than to discover it losing a game that could not be seen.
- **What was not touched of the old one**: the grid of twenty by twenty, the list of the level (220 ms minus fifteen per level with
  the floor of seventy), the points per level (five per `level + 1`), the food smaller than a cell and the pixel of paper
  between two segments of the worm.

**What `Battery` taught** (0.189.144, and the widget that came out of it): the graph of the paper project was **a
drawing of the app** (`graph.lua`, with `paperos.draw`) and here it is **a widget of the system** (`ui.chart`), because what it asks for
—the frame, three guides with their number, the line, the square of the last sample and the two hours of the axis— is the same drawing
that `Meteo` will ask for, which in the paper project was **the same file copied twice** because an app could only
load the modules of its folder. The other three things that this port taught:

- **A new window is not drawn on top of the old one**: the canvas of the widget is washed with the colour of the paper, but the
  cheap pass of the panel (`du`) leaves the ghost of the previous line and the screen shows two curves. The page that changes
  window asks for the wash of sixteen levels (`gc16`) —once, when the person chooses it— and the one that only takes a sample
  stays with the cheap one (docs/50, docs/90).
- **A preference is not a shape**: the chosen window (an hour, six, a day) goes to the file of the app (`fs.data`); the circle
  of the dial goes to the `state` session. It is the same line that 0.189.12 wrote for all the apps (docs/30, §5 bis).
- **`fs.write` returns the bytes and not a boolean**: a `pcall(fs.write, ...)` that only looks at whether it has crashed says yes when the door
  has answered `nil, error` and the page shows a record that does not exist. The response has to be looked at (docs/30).
- **The sample is taken inside the hook of the alarm and not in the loop of the page** (0.189.145, the owner: *"but do the notices reach
  the app to make the collection of information?"*): an alarm that expires with the app closed opens a **window**, and a window
  calls `on_alarm` and right afterwards closes the app — so a hook that only leaves a flag for the loop to do the work
  leaves the sample untaken, which is exactly what the alarm had to do. The hook cannot wait, and noting a sample
  waits for nothing. The second half: **the window has read nothing**, and therefore it reads the record of the day before adding
  the line to it, or it would save over it with a single one. The `on_alarm` of `Clock` already did it this way (it saves what has sounded and returns), and
  this port had to do the same (docs/30, docs/60).

**What `Meteo` taught** (0.189.169, the port that had to be **identical** to the original):
- **The owner's order was literal** —*"The interface has to be the SAME, EXACTLY THE SAME, the only difference has to be the
  UI widgets, which you have to use the system's"*— and what changed is **who draws each thing**: the thermometer and the
  humidity bars are painted by hand (this system has no instrument and no bar widget, and an instrument is looked at and not
  touched), the graph is `ui.chart` and the labels and the three buttons are the system's. The sizes of the original (33, 43, 57
  and 82 line pixels) are asked for with `ui.line_height(1)`, because the two faces of the system do not make the same line.
- **The graph grew because the page asked it for things it did not know how to say** (0.189.169): `decimals` (a thermometer gives
  hundredths and the band has to write `22.5`), `left`/`right` (a window of one day says an hour and the one of a quarter a
  date, and a widget that only receives minutes cannot know that) and `gap = 0` (a series that the app has already thinned has no
  holes to cut). None of them is a preference of one app: they are the three things that any page of measurements asks for.
- **Two graphs in one page share the left margin and the time axis, and that is counted and not guessed**: the
  band is the widest number plus the piece of guide that comes out of the frame, so the page measures its own with
  `ui.text_width` and the **same number from above** as the widget (`125.0`, the physical ceiling of the SHT30) and the same face; a
  band placed by eye makes the bars and the curve start in two different columns.
- **The text of the paper project fit its faces and not this system's** (0.189.170, and it was the degree that
  showed it): the bitmaps of PaperOS carried ASCII + Latin-1 + accents, so `%.1f °C` came out whole; the face
  of the disc here is printable ASCII plus the signs of one key, and the degree stayed in a hole. The face that remedies it
  is **the same family with Latin-1** (`dejavusans-bold-latin1.ttf`, `ui.load_font`) and the page asks for it, not the system.
  **And a legend that does not fit goes down a face before losing any word**: "40 min: 2 samples" does not enter the column with
  the 33 px face, and what the window says is what is read first (docs/30).
- **The vertical distribution of the right column is not copied, it is recalculated** (and this is what 0.189.169 had
  to learn looking at the numbers): the paper project spends 82 + 33 + 140 + 33 + 20 = 308 pixels of the row and leaves
  twenty-seven for the curve, because **its Meteo is 540 × 960** (the 9:10 crop of the column gives twelve pixels in a
  width of five hundred, which is how it is known). In this system the screen is **960 × 540** and the same stack of things does not fit:
  so the bars keep **27 %** of what is left over —as in the original, 140 of 519— with the minimum they need to draw themselves
  (half a sheet of letters for the top guide, thirty pixels of paper and the air of the zero) and the curve the rest, and if even so it does not
  fit **the humidity number goes down to the face of the title**, which is the law that the original's `gauges.lua` already wrote.
  What is never touched is the order and what there is in each place (docs/30, docs/45).
- **The scale of the graph is the one of the window and the one of the thermometer is fixed**: `chart_draw` takes the two ends of the paper
  from the samples it is given and only clamps them to the `min`/`max`, so two degrees of a calm week are a curve, and
  the instrument stays at −10…50 because an instrument does not change scale because the week is warm.
- **The record is two strings and not a table** (docs/75): four bytes per sample (nineteen of minute and twelve of temperature in
  steps of 0,05 °C) and one byte of humidity, with the **255** for "this line did not have one", because four thousand four hundred
  numbers in a Lua table are a rehash of sixty-four kilobytes. The strings are made of pieces of two hundred and
  fifty-six bytes on reading, the normal save is **one line added**, and the sweep is **a single rewrite**
  (`fs.write`, which is atomic) every two days and not every half hour.
- **And the save of the record is not a `pcall` of one write**: `fs.write` and `f:write` return the bytes, and a write that
  has answered `nil, error` with a `pcall` that only looks at whether it has crashed is a record that the page says is there and is not (the
  same lesson of `Battery`).
- **The screen is repainted only if some datum has changed, and the pass is the one of sixteen levels**: the alarm reads, the hook
  notes the sample, and the loop compares what the screen would show —the temperature, the humidity, the error lines, the number
  of samples and the window— with what is painted. The hour and the number of readings do not enter, because they change on every
  reading. The pass is `gld16` and not `du`: the mercury moves and the curve is made whole, and a cheap pass leaves the
  ghost of the previous value (docs/50).
- **A page of widgets that also paints by hand is built again when the screen changes size**: the system makes a new view
  and **every canvas of the page dies**, so a `resize` is not enough —the path is `build()` and reading the `state` again
  that the app has just saved, as `Battery` does— (docs/30).

**What `Agenda` taught** (0.189.171, the port that had to be *"all EXACTLY THE SAME, but with our
UI widgets and our calls to the system"*):

- **The calendar of the paper marked the days that have something, and the calendar here knew nothing about it**: `ui.month`
  gains **`marks`**, the list of the days that carry a dot, and the drawing turns it into a dot under the number (in the tone
  of the paper when the cell is the chosen one, which otherwise would disappear under the ink). The widget **knows nothing about what
  "something" is**: that is the app's. It is the same law of the `ui.chart` of `Meteo` —a thing that the calendar
  of one app and the one of another will ask for is not written inside the app.
- **And the mark of today too, and this is a lesson of another kind** (0.190.274): the paper marked today with a
  ring **inside** the cell (`c.inset(kCellPad)`) and the port put it **at the border**, one pixel. The signal was there and the
  code was correct; what was wrong was the place —two neighbouring cells left two frames two pixels from each other and what
  was seen was a line of the grid—. **A shape that exists is not a shape that reads**, and that is the same that happened
  to the dot of the appointments two versions before: what is copied from an original app is not only *what* is drawn, but **where and
  with how much thickness**, because the screen and the cell are the ones here.
- **And the dot had been lost on the way** (0.190.270, the owner: *"Go over the Agenda app, it does not mark the days with
  appointments with a filled black circle under the numbers as the previous one did"*): the mark was there, but of three pixels stuck to the foot of the
  cell, which on this screen is a crumb that is not seen. The paper made a square of eight; here it is **a disc of nine
  pixels centred under the number**, with the number and the dot moved as a single block. The lesson is the usual one in this
  project: **a thing that is there is not a thing that reads**, and whoever had to read it was a person a metre away.
- **A month is not a page: it is turned**. The widget has no `on_month` and no side buttons, and the original did not have them either:
  the month and the year are turned with the same gesture of the paper —a `drag` of the finger, with forty pixels of threshold— that the page reads
  from `touch.gesture()` after the widgets have kept theirs (docs/30).
- **The band of the keyboard is not on the screen until it is there, and `kb:height()` returns zero while it is not**: the form of
  the Agenda has nine rows and two lines of foot, and if it is laid out with the nine hundred and twelve pixels of always the band eats
  two hundred and fifty-six of them and the last row disappears. The page **is laid out for the view it will have with the band**
  (`kBandHeight`, measured when the view shrinks) and the rows share what is left: `(hei − band − foot) // 9`.
  **And the view is not made again**: an open keyboard writes to the box it already has, and making the page again leaves the keyboard writing
  in a box that is no longer on the screen. The change of size is passed to the page with **`screen:resize(w, h)`**, which is the same
  path that a panel without pixels of its own uses.
- **The row where the circle is cannot be moved by the kernel** (the lesson of `ui.list_entry`): a list of the system has no
  `children` and no `remove` in Lua, so the app that has to move the mark keeps **a table of its rows** and
  turns the `marked` of each one off and on. It is what the Agenda does with the events of the day.
- **The next day of a repetition is counted in months and not walking days**: the `events.lua` module of the paper had already learned
  it and the port keeps it —walking day by day sixty-two days looked for a repetition in thousands of calls and the write
  ran out of budget with half a screen painted—. The candidate months come out of the month of the event jumping by the step of the
  repetition, and the months that do not have that day are skipped without asking any date.
- **`require('events')` reads the file of the folder of the app** (docs/30): the data module travels with the app like
  one more file and the manifest does not have to name it anywhere.
- **The notice is an alarm of the system and only its own are cancelled**: `alarm.list()` is the whole queue —`Meteo` and
  `battery` are there too— and the `app` field of each entry is who asked for it. An app cancels its own and puts a
  new one, and `alarm.caps().max` is **the number of alarms that fit**, not a distance of time (docs/30).
- **A card does not open inside the hook that asks for it, and that is seen as a row of the form stamped over the
  card**: the system puts `choosing` in the field and writes it **after** calling `on_open`, so the card created there
  stays with the row of the field painted in the middle. The field leaves the wish (`wanted_ = function() pick_from(...) end`) and the loop
  opens it one turn later with `sys.delay(300)`, which is the same recipe as the `Clock` (docs/30, docs/45).
- **What changes from top to bottom asks for the wash of sixteen levels**: turning the month is new ink over the one of thirty-one old numbers,
  and with the cheap pass December reads with November underneath. `ui.present('gl16')` on the turn and on opening and
  closing the card; the rest of the page stays with what the system chooses (docs/50, docs/90).
- **A notice with `raise` opens the page from zero, and what has sounded is not a variable of the app** (0.190.7): the hook of an
  alarm with `raise` arrives with the page just built, so `armed_` is *the next* event and not the one that has sounded.
  What survives is **the payload**, and that is why `agenda` puts the day of the occurrence in it (`2026-11-20`) and not the word `remind`:
  the hook reads it, and the day that opens is the one of the occurrence and not the one of the first time the event happens. `Clock` does
  the same with the text of the row, and that is why an alarm that sounds with the clock closed shows "It's time" and not
  the dial (docs/30, docs/60).

**What `Device Lock` taught** (0.189.97, and the permission that came out of it at 0.189.99):

- **A lock screen is not one if the system lets you open it**: `ui.full_screen(true)` takes the bar away, but the system brings it
  back with **three touches anywhere** —the way out of a page that covers everything— and the bar carries the gesture that opens the
  card with the cross that closes the app. The answer is **an administrator app** (`admin` in the `permissions` of the manifest) and
  `admin.LockScreen(true)`: the same whole screen with the lock on, where the three touches are not there (and they are not taken from
  the queue, so the page counts them) and `ui.full_screen(false)` is refused with `E_PERM` (docs/30, docs/40).
- **And the lock cannot survive the app**: the end of an app —its `app.exit`, three presses of the key, an error— brings
  back the screen and the bar, because a board left without a strip and without a page cannot be used by anyone (docs/50).
- **A touch gesture can be more than one touch**: three touches in a row inside the window of the touch come out as **a single** gesture
  `triple`, and two as a `double`. The page that counted only `tap` counted two touches of a person who had made three and never
  opened —only with the touches separated more than the window—, and now it counts the three names (0.189.99, docs/30).
- **And the three touches that close an app are a door that has to be able to be closed** (0.189.101): the system takes the gesture from the
  queue before the page reads it —it is the way out of every app—, and a lock screen that counted them to open
  found that **the third touch closed the app**. `admin.triple_tap_close(false)` leaves the gesture in the queue and the page reads it
  (docs/30).
- **The count is carried by the padlock, and the padlock is a widget** (0.189.101, the owner: *"The app must register the triple tap on the
  button without borders with the drawing of the padlock"*): a canvas with `focusable = true` and `on_click` is the button without borders that
  this page wants —the finger falls on it, the dial can take it and **three touches are three clicks**—, and the drawing goes in a canvas of its own
  inside because a `ui.button` with `framed = false` paints its face on every press and a box of 184 × 255 pixels of
  paint leaves **the grey ghost of the box** over the padlock (measured in the emulator). **And the drawing is only made when it has
  changed**: the system asks for the drawing of a widget when it is touched, and painting the whole padlock again with ink on every touch
  is the same ghost by another path —what a touch has to move is the three circles, and that is it— (docs/30, docs/50).
- **And `app.exit()` cannot be called from an `on_click`**: the hook of the widget runs inside a protected call of the system,
  and what `app.exit()` does is **throw the error that ends the app**: the hook eats it, the console says `on_click: app.exit` and
  the page stays with the lock open and the app alive. The door is asked for with a flag and is crossed in the turn of the page, which
  is the path that the widgets of all the apps take (measured in the emulator, 15/11; docs/30, docs/90).
- **And a button without borders of a page has no buffer** (0.189.101): `ui.button` is made without a canvas of its own and paints the face on
  the canvas of the father, and the `draw_clear` that its drawing used for the corners **erased the whole page** —the two
  sentences and the circles of `Device Lock` went white on the first touch of the padlock—; now the face is the box of the button and
  not the canvas (measured in the emulator, docs/30, docs/50).

**What `Clock` taught** (0.189.98, the first ported app that **draws by hand** and that **carries alarms**):

- **The dial is the same drawing and the same numbers** as `dial.lua`: the ring is a **ring** and not a band
  —every row is filled from the outer border inwards, so the thickness is a distance to the circle and comes out the same at
  twelve as at three—, the sixty ticks hang from the border **inside** the ring, the twelve marks are thicker
  than the ticks and the one of the hour it points to is sought even thicker, and the hands carry a tail and a cap in the middle. The tone of the
  face is **10** and not another: it is one of the four levels that the pass of four levels can draw.
- **And since 0.1.9 the dial is of two layers, thin, with the hour and the date outside the circle** (the owner: *"Raise the hour outside
  the dial / Lower the date outside the dial / Make the dial richer, with more detail and colour. If the minute hand is made a
  little shorter (just enough not to touch the dial) the dial will not have to be redrawn on every change"*, then *"Would it not be more
  intelligent for the centre of the clock to be white to make the fast repaint easier and THE REST with 16 colours?"* and still
  *"this dial is horrible... so thick... can you make it thinner, with numbers and details and so the minute hand and the hour
  can be longer and thicker"*): the **crown** —a frame of six pixels, the sixty ticks with the track of the minutes, the
  twelve figures and the one of the hour where it is in ink with its thicker tick— is a layer that only changes with the hour, and the
  hands turn inside a **centre of paper** that is the only thing repainted every minute. A white is the only level that a
  cheap pass restores exact; a grey is a screen and leaves the ghost of the previous hand. The crown is **a fifth
  of the radius**, so the minute hand reaches 74 % and the hour 53 %, and both are tapered in two pieces because
  `brush_line` makes a stroke of constant thickness. The disc that erases has 193 of radius and the tip of the minute hand stays three
  pixels inside it, so the pass of a minute is **a box of 386 × 386** and the one of the whole hour. **And every ten
  minutes the pass is clean** (`gc16`): in `gld16` the paper that covers the previous hand does not stay fully white and after a
  while it is seen double (seen in the emulator).
- **`ui.line` has no thickness** in this canvas, and what a pencil does is pass a disc the size of the thickness along
  the path: that is `brush_line`, three lines.
- **The font of the note and of the rows is the small one** (33 line pixels, step 3 of this face) and not the one of the body: the
  capture of the original says so, and with the body the sentence of the stopwatch is split into two lines that on PaperOS are not there.
- **The quality of the pass is a decision of each moment**: on **changing tab** a `gc16` is paid —the grey of
  the dial does not go away with a pass of two levels and a stain stays on the next tab—, and the number that runs goes with
  `gld16`, which is clean and does not make the flash that a clock cannot allow itself every second. `du` is the cheapest and leaves five
  sixteenths of the previous figure: the number ends up reading double.
- **The countdown is a promise like the alarm** (`alarm.at` with `raise`), and when it expires the system opens the app and calls
  `on_alarm` as for an hour: the big screen is the same and it is PaperOS's ("Time is up", "The countdown has
  finished."). An app that armed alarms from the main chunk in a window would arm one on every call, and that is why there
  is the door `console.is_foreground()` before doing anything.
- **An alarm that the queue cannot arm does not kill the app**: `alarm.at` can say no (`E_NOMEM`) when the queue is full, and what
  has to happen is a line on the console (measured in the emulator, with six old promises of the same app in the queue).
  **And the old promises are given for finished at the start** (`alarm.list` and `alarm.cancel`): the queue survives the
  reboots and an app that arrives with six of its own cannot arm any more.
- **The wish of a widget is made in the next turn** (`wanted`): a button that has been released paints itself again
  **after** the hook, and a page repainted inside the same gesture stays with the word of the old button stamped where it no
  longer is (the "Delete" of a page that no longer has it). It is the same rule that `tz` already followed with the button of the clock.
- **The card of a list of sixty does not fit in a `ui.menu`** —the menu draws the options that have a box and that is it—,
  so the field of a day, of an hour or of a minute opens a **paged list** with one row per value, and what there
  was underneath is taken out of the page while the card is on top (a widget that receives its touch afterwards paints on top).
**What `2048` taught** (the first ported app that is a game and not a page of data):

- **The rub gesture does not exist here, and the game is not to blame.** The paper gave `swipe_left`,
  `swipe_right`, `swipe_up` and `swipe_down`; this system gives **a `drag` with `dx` and `dy`** and the
  direction is the app's. The game reads it with a threshold of **30 px** —a touch moves at most twenty— and
  the axis that has walked more commands, which is the same rule that makes a crooked finger move nothing (docs/30).
- **The quality is not asked for, it is painted.** `paperos.damage(x, y, w, h, "gld16")` is here an argument of the
  drawing (`ui.rect(..., "gld16")`), so the design of the owner's refresh —a tile that changes
  travels alone and in sixteen greys, the digits in two inks, the foot only when its message is an
  other— is written the same and with one call less. **And the quality is NAMED** (0.186.0), which is what makes
  each box its own paint: a `ui.present()` without quality goes by the path of the page, where four
  boxes are one page and the whole screen flickers; a present that names it paints box by box.
  **Since 0.189.5 a move refreshes three things and each one with the pass that its ink asks for**
  (docs/30, docs/50):
  - **the start page is `gl16` and ONE pass**: a `ui.clear` of a page that the system has already given
    white does not add any box (0.168.0), and the sixteen cells, the three labels and the button were **seven
    disjoint boxes and seven passes** (measured: `12,197 516x385`, four of `124x123`, `12,8 516x73` and
    `12,727 504x30`). Now the whole view is marked with a `ui.rect` of the mode of the page and all that is
    drawn afterwards falls inside it: **one pass of `0,0 540x912 gl16`**;
  - **the strip (score, maximum and button) is one box and one pass of `gld16`** (450 ms, sixteen levels,
    **no flicker**): the frame of the score ends where the button begins, so the three boxes
    join by themselves, and the button is marked on every move so that the frame of a press does not stay there. `du`
    —what there was in 0.189.4— **does not serve here**: it leaves five sixteenths of what it finds and the previous digits
    are seen;
  - **and the board is `gl16` in ONE box**: it is the pass that **cleans**, and a cell that empties has to
    stay paper and not the shadow of the tile that was there. The paper of the frame is marked first and the sixteen
    cells fall inside it, so a move of two tiles pays a wave of 516 px and not
    four of 123. **And the air in the middle does not travel**: there is no box that encloses the strip and the board —it was one
    in 0.189.5 in passing, `540x716` for two tiles and a number—. Measured: `paint 12,6 516x65 mode 5 gld16`
    and `paint 12,206 516x516 mode 3 gl16`.
- **Its saved game goes to `/data/2048/game.txt`** (`fs.data`) and has **four lines** since
  0.189.4: the sixteen exponents, the score, **the maximum and the day it was made** (`AAAA-MM-DD` of
  `time.date`, which is the person's clock with their time zone). A save of two lines —the previous one—
  opens the same and only loses the maximum. **And what makes it a save is that the run after finds it**:
  `test_a_save_is_there_for_the_run_after_it` starts an app twice over the same disc
  —"no save E_NOENT" and then what is written— and checks that the file is in `data/<id>/` and nowhere
  else (docs/30, docs/70).
- **And a page that is made again is asked again whole** (0.186.0): `ui.clear` fills the view with
  paper, and the system now asks each widget that was there to draw itself (it is the rule of a hole in the
  page). Before, the view that changed height left the New button and the scoreboard outside the screen for ever,
  because they had not moved: *"the new button disappears"* (docs/30, docs/90).
- **And the New button does not ask anything** (0.189.4): a touch starts the game. The "Sure?" asked for two
  decisions for one wish —and two paints of the word, which is what made it disappear— and the save
  of the previous game is what comes back if the touch was a mistake; the maximum, on the other hand, is not touched.

**What `Life` taught** (the second ported game, and the first one that is watched like a clock):

- **The page is one pass and the generation is the cheap pass over the boxes that have changed.** Measured in
  the emulator: the first page is `paint 0,0 540x912 mode 5 gld16` —a pass of sixteen levels and no
  flicker— and a generation is `paint 8,80 524x824 mode 1 du` and `paint 0,0 448x40 mode 1 du`: the game and the
  line of the counters, in the cheapest mode of the panel (120 ms, two levels, no flash). **`ui.present(mode)`
  is what gives the control**: the boxes that are touched join and that is it, no whole page in between.
- **The board is smaller than the view, and it is not a taste**: with the strip of paper all around, the box of the
  game and the one of the counters never touch and neither of the two is the screen — and the kernel turns into a wash
  (`gc16`, 450 ms and two flashes) any pass of two levels over seven eighths of the screen (docs/50). The
  paper did the opposite (the grid to the last row) because there what decided was *counting rows*, and
  here what commands is the box.
- **`du` draws and does not clean** (docs/95 E-7), so every six generations the page is washed with `gld16`
  (450 ms, no flash): it is the policy of the paper, which carried the debt of ghosting per row and washed when it was due.
- **The numbers**: a broth costs **1 415 ms per generation** —1 080 of which are the 824 rows of the box— where
  before it cost **1 770** with a `gc16` of the whole screen and two flashes; a world that moves in one place (a
  glider) costs **some 500 ms**. **And what is left is not the app's**: `It8951::flush` makes one SPI transaction
  per row —1 100 µs measured per row— and the paper project sent the region in bursts with the CS held
  (docs/50).
- **And two mode names are swapped** with respect to the E Ink sheet: what here is called `du4` is the authentic `A2`
  (120 ms, no flash, the mode of the black and white animation) and what is called `a2` is the `DU4`
  (290 ms). Nothing has been renamed (docs/50 leaves it written).
- **The finger paints a cell, and the surroundings are painted with it**: the touch is read with `touch.read()`
  —the first frame that sees the finger, §5 trap 4— and the `gesture` of that same turn is emptied and thrown away. The
  line of paper that separates two live cells is drawn INSIDE the cell above and the one on the left, so
  whoever touches a cell has to repaint the eight of the side or leaves a line that does not belong.
- **The keys are the app's and the centre is still the way out of the system**: `on_button` reads the `spot` of
  `button.list()` (centre = pause, sides = the refresh time), waits for nothing and paints nothing on it —the loop paints
  the two lines of the strip when its text is another—; the three touches of the centre in a second and a half close
  the app, and that is not something a hook can take (docs/30).
- **And a page of settings, which is the other thing that a page of this app can be** (15/11, the owner: *"make a
  settings view and put a checkbox with this option … and a drop-down with the refresh time"*): the cog
  of the strip opens it, the arrow that takes its place goes back, and the world stays **stopped underneath** while
  it is chosen. It offers the two things that are a decision and not a game: **whether the page is washed every six generations** and
  **with which of the two refresh times it runs** (1200 or 700, and the side keys only change between these
  two).
- **The page of settings is of widgets and that is it** (15/11, the owner: *"I remind you that you have to use the widgets of the
  system"*, and then *"the button does not look connected"*): `ui.checkbox` with a `ui.label` inside, a `ui.selector`
  that opens a `ui.menu` and a `ui.button` with the `back` mark of the kernel; the kernel draws them, the circle of the focus
  reaches them and the finger is theirs, and the app only paints the paper, the title, two lines and four lines of help
  (docs/30, docs/92). **The two buttons of the strip are `ui.button` too**: the cog carries the mark
  `settings` of the kernel and the world the face of the app, with level four, which is the ink of the marks of the
  system (docs/40).
- **And the change of page is the only thing that flickers**: `gl16` —sixteen levels and **one** flash— and not `gld16`, because
  a page of paper over a board of black cells leaves two sixteenths and what is taken away is a wave
  that carries the screen to black and white and back (the owner: *"when changing to settings you will have to use something that
  cleans very well, now it stays dirty"*, docs/50). The touches of the page are `gld16`: paper that does not move and nobody
  looks at its clock.
- **And what is remembered is a preference, not a shape of the view** (§5 bis): the world and the pause die with the app,
  as on the paper, and the two settings live in the file of the app (`/data/life/settings.txt`, `fs.data`) and come back
  the next boot — which is what docs/30 says of preferences and why they do **not** go to the `state` session.
- **`run life blank` starts the world empty AND STOPPED**, because a generation of an empty world is a new map —the rule
  of the boredom of `step`— and the hand would not get to paint the first cell. It is the door that makes it possible for the test
  to count cells: paper, one cell turned by the finger, the one beside it intact, the button of new world that fills the
  world with the twenty-eight per cent and the centre that stops the clock —a stopped game does not ask for any paint—.
- **The button is a button with an icon inside, and not a word** (15/11, the owner: *"a button with an icon inside, and it is not a
  new game, it is generating a new world"*): `res/marks.ttf` is the face of the app made with `tools/make_keys.py --marks`
  —the `random` of the clipart, U+F074, the two crossed arrows— and the button is a `ui.button` with `title` = the code
  of the mark, `font(marks)` and `scale`; when the face is not there the button says `World` and, if it does not fit, the kernel cuts it
  with `...`, which is what it does with any title. **And `ui.text_width` does not measure an own icon** —it answers with the face
  of the system and gives zero—: when the mark was painted by hand `marks:text_width` was needed, and with the button of the kernel the problem
  disappears because the title is placed by it (docs/30).
- **A `local function` that is declared below the hook that calls it is an empty global** (found by the owner, 15/11:
  *"the button does not look connected"*): `gear.on_click = function() openSettings() end` with `local function openSettings()`
  forty lines below gives no loading error and no warning —the hook closes over the **global** `openSettings`,
  which is `nil`— and pressing the button is calling `nil`, which the system says and nobody reads. The functions that a hook
  will call **are announced above** (`local openSettings, closeSettings, …`) and are given below (`openSettings = function()`), and
  the same is worth for `saveSettings`, which the checkbox called and left the file unwritten.
- **A card does not open inside the touch that asks for it**: the click of a widget arrives with the finger still on it and the
  card born there takes **the same click** as a choice of the row where the dial was —the list closed itself and saved
  nothing—. The field leaves the wish and the loop opens the card when the screen is free (`wantedMenu` and `not held`), which
  is the rule that this project already has for a button that asks for something slow (docs/30, docs/90). **And the card has to
  have room for the rows it carries**: a `ui.menu` of one hundred and twenty-eight pixels is **one** row —sixteen of paper above
  and below and a row never under fifty-two— and the options go side by side, with the finger falling in the slot between the two
  columns; two rows of the small face ask for one hundred and sixty-eight (docs/90).
The test `test_every_app_of_the_repository_declares_its_boards` carries **the list of the ids that have to be in
`apps/`** and checks that all of them have been audited: when you port one, the id is added in the same commit. If an app
that the board carries (the `custom_apps` of `platformio.ini`) disappears, the case turns red and says which id is missing.

**And every app that is ported carries an icon** (0.170.1, the rule of docs/40): the manifest declares `icon`, the PNG comes out of
its `icon-source.png` with `tools/make_icon.py` and the test `test_every_app_of_the_repository_carries_an_icon` does not let
a folder in without the drawing. An app ported halfway is seen straight away: its cell is a letter.

**A consequence that closes itself**: this document, `docs/40`, `docs/50` and `docs/90` name apps of the
previous list (for example `clock`, `battery` or `checkbox`) as examples. Every name becomes true again when its
app is ported; what is not done is inventing the app so that the text reads well.
