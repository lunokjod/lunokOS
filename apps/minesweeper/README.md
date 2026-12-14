# Mines

The field of mines: tap a cell to open it and long-press to put a flag on it.

The first tap is always safe, the numbers say how many mines are around, and the game is kept when the app is closed.

## The page

**The page is painted by hand** with `ui.frame`, `ui.rect`, `ui.text` and one `ui.present` when it is whole: the box of every piece and every word is the app's, and the system puts no control there.

The controls it makes are the system's:

- `ui.button` — a key, with a word or a mark of the system inside
- `ui.checkbox` — a switch with its words
- `ui.label` — a line of text in a box, clipped with `...`

## The state session

The shape of the view a person left is kept in `sys.session('state', 1024)` under `kLayout = 'v1'`: what control had the ring, the page, the chosen tab. It is the shape and nothing else — a decision of the person goes to the file of the app (docs/30, docs/45).

## Its data

The app keeps its own ground in `/data/minesweeper/` (docs/70):

- `game.txt`

## Files

- `mines.lua`
- `res/`: `icon-source.png`, `icon.png`

## Boards

It is installed on `m5stack-atom`, `m5stack-atom-matrix`, `m5stack-paper`, `lilygo-t5s3-epaper-pro`, `ttgo-t-koala`, `esp32dev`.
It asks for `display`.
