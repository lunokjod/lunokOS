# Moonlight

The shop of apps of lunokOS, the same work the `repo` command does on the glass. It reads the list of apps of github.com/lunokjod/lunokOS, then the `manifest.json` of each one and the icon that manifest names, one app per turn of the loop, and it keeps them at /data/moonlight/repo/ so the shop opens with the list it had the last time. The list is a `ui.list` of the system with the icon of every app beside its name and the two versions it has to know: the one this board has and the one the repository offers. Above the list is a text box with a magnifier of its own, drawn with the canvas' primitives, and typing in it cuts the list down to the apps whose name or id matches (capital letters do not count) without the box being taken away: the page rebuilds the rows and not the keyboard's box. Tapping an app opens its card: the big icon, the name, the id and the author, the version here and the version in the repository, the boards it runs on and the whole description, and one button that is the one that has to be there: `Install` when the app is not on this board, `Upgrade` when the repository's is newer, `Uninstall` when it is here. An app whose version here is more advanced than the repository's is marked with another background, a grey one, because that is the only way this glass has to say it with no other word. An install downloads every file of the app into /apps/.moonlight/<id>/ and only then gives it the app's name, so a chain that dies halfway leaves the app of before untouched and throws the folder of the work away; the version is compared number by number, not as text, so 1.10.0 is newer than 1.9.0. `Refresh` asks the repository again.

## The page

The controls it makes are the system's:

- `ui.button` — a key, with a word or a mark of the system inside
- `ui.canvas` — a canvas of its own, where the app paints pixel by pixel
- `ui.dialog` — a card over the page with two doors
- `ui.label` — a line of text in a box, clipped with `...`
- `ui.list_entry` — a row that the app builds with a child inside
- `ui.panel` — a column or a row that gives each child its frame
- `ui.progress` — a bar
- `ui.textbox` — a line where you type, with the system keyboard
- `ui.textbox_multiline` — a field of several lines

And it paints with `ui.frame`, `ui.image`, `ui.rect`, `ui.text`, which is ink on the view and not a control.

## The state session

The shape of the view a person left is kept in `sys.session('state', 1024)` under `kLayout = 'v3'`: what control had the ring, the page, the chosen tab. It is the shape and nothing else — a decision of the person goes to the file of the app (docs/30, docs/45).

## Its data

The app keeps its own ground in `/data/moonlight/` (docs/70):

- `repo`
- `repo/ask.json`
- `repo/i`
- `repo/index.txt`
- `repo/listing.json`
- `repo/m`
- `shots`

## Files

- `json.lua`
- `moonlight.lua`
- `store.lua`
- `res/`: `icon`, `icon-source.png`, `icon.png`, `marks.ttf`, `splash.png`

## Boards

It is installed on `m5stack-atom`, `m5stack-atom-matrix`, `m5stack-paper`, `lilygo-t5s3-epaper-pro`, `ttgo-t-koala`, `esp32dev`.
It asks for `display`.
