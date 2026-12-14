# Shell

The system's own shell in the glass, one tab a session: the menu bar on top opens a session and names it, the tab in front is the one a person writes on, and the page is black with white letters because it is a terminal and not a document.

## The page

The controls it makes are the system's:

- `ui.button` — a key, with a word or a mark of the system inside
- `ui.keyboard()` — the band of the system keyboard
- `ui.label` — a line of text in a box, clipped with `...`
- `ui.menu` — the context menu of the system
- `ui.menu_bar` — the bar of menus at the top
- `ui.panel` — a column or a row that gives each child its frame
- `ui.tabs` — a strip of tabs
- `ui.textbox` — a line where you type, with the system keyboard
- `ui.textbox_multiline` — a field of several lines

## The state session

The shape of the view a person left is kept in `sys.session('state', 1024)` under `kLayout = 'v1'`: what control had the ring, the page, the chosen tab. It is the shape and nothing else — a decision of the person goes to the file of the app (docs/30, docs/45).

## Files

- `shell.lua`
- `res/`: `icon-source.png`, `icon.png`

## Boards

It is installed on `m5stack-atom`, `m5stack-atom-matrix`, `m5stack-paper`, `lilygo-t5s3-epaper-pro`, `ttgo-t-koala`, `esp32dev`.
It asks for `display`.
