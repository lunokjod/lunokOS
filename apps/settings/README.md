# Settings

The panel of the system's settings, a tab per subject: the hour and the calendar, the speeds the processor may use and the swings of a turn with the milliseconds each one costs on this board, the disk, the keyboard and the caret, the three apps the system opens for a person (the one of the board, the one the panel's gear opens and the one that covers the glass when the screen locks), the battery and the lock of the screen, which is a switch and the minutes without hands that fire it.

Every row is a control of the system and every write goes through the doors of cfg, and what a row shows is what the system accepted.

## The page

The controls it makes are the system's:

- `ui.button` — a key, with a word or a mark of the system inside
- `ui.checkbox` — a switch with its words
- `ui.dialog` — a card over the page with two doors
- `ui.label` — a line of text in a box, clipped with `...`
- `ui.picker` — the card of the values of a field
- `ui.row` — a row drawn by the system outside a list
- `ui.selector` — a field that is chosen, with the card of values behind it
- `ui.tabs` — a strip of tabs

## The state session

The shape of the view a person left is kept in `sys.session('state', 1024)` under `kLayout = 'v4'`: what control had the ring, the page, the chosen tab. It is the shape and nothing else — a decision of the person goes to the file of the app (docs/30, docs/45).

## Files

- `settings.lua`
- `res/`: `icon-source.png`, `icon.png`, `shots`

## Boards

It is installed on `m5stack-atom`, `m5stack-atom-matrix`, `m5stack-paper`, `lilygo-t5s3-epaper-pro`, `ttgo-t-koala`, `esp32dev`.
It asks for `display`.
