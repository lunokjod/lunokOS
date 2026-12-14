# Life

The game of life. A grid, two speeds and a new world.

A finger paints the cells and the centre pauses; a new map is one tap.

## The page

The controls it makes are the system's:

- `ui.button` — a key, with a word or a mark of the system inside
- `ui.checkbox` — a switch with its words
- `ui.label` — a line of text in a box, clipped with `...`
- `ui.menu` — the context menu of the system
- `ui.selector` — a field that is chosen, with the card of values behind it

And it paints with `ui.rect`, `ui.text`, which is ink on the view and not a control.

## The state session

The shape of the view a person left is kept in `sys.session('state', 1024)` under `kLayout = 'v1'`: what control had the ring, the page, the chosen tab. It is the shape and nothing else — a decision of the person goes to the file of the app (docs/30, docs/45).

## Files

- `life.lua`
- `res/`: `icon-source.png`, `icon.png`, `marks.ttf`, `shots`

## Boards

It is installed on `m5stack-atom`, `m5stack-atom-matrix`, `m5stack-paper`, `lilygo-t5s3-epaper-pro`, `ttgo-t-koala`, `esp32dev`.
It asks for `display`.
