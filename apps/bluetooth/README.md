# Bluetooth

What this board offers and what it listens to: the keyboard and the mouse, the battery level and the system console over BLE, and the host side that starts looking for a keyboard of the others.

The switch at the top is the same lock as the Bluetooth key of the drop-down panel of the bar.

## The page

The controls it makes are the system's:

- `ui.button` — a key, with a word or a mark of the system inside
- `ui.checkbox` — a switch with its words
- `ui.label` — a line of text in a box, clipped with `...`
- `ui.list` — rows in pages, with the system pager and a swipe that turns them
- `ui.list_entry` — a row that the app builds with a child inside
- `ui.panel` — a column or a row that gives each child its frame

## The state session

The shape of the view a person left is kept in `sys.session('state', 1024)` under `kLayout = 'v1'`: what control had the ring, the page, the chosen tab. It is the shape and nothing else — a decision of the person goes to the file of the app (docs/30, docs/45).

## Files

- `bluetooth.lua`
- `res/`: `icon-source.png`, `icon.png`, `splash.png`

## Boards

It is installed on `m5stack-atom`, `m5stack-atom-matrix`, `m5stack-paper`, `lilygo-t5s3-epaper-pro`, `ttgo-t-koala`, `esp32dev`.
It asks for `bluetooth`, `display`.
