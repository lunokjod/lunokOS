# Time zone

The hour of the person, chosen on a map of the world: a tap on a zone says what it is, the hour of summer and the first day of the week are in the same page, and the offset is saved when the app closes rather than while it is used.

## The page

The controls it makes are the system's:

- `ui.button` — a key, with a word or a mark of the system inside
- `ui.checkbox` — a switch with its words
- `ui.label` — a line of text in a box, clipped with `...`
- `ui.menu` — the context menu of the system
- `ui.selector` — a field that is chosen, with the card of values behind it

And it paints with `ui.image`, `ui.line`, `ui.rect`, `ui.text`, which is ink on the view and not a control.

## The state session

The shape of the view a person left is kept in `sys.session('state', 1024)` under `kLayout = 'v1'`: what control had the ring, the page, the chosen tab. It is the shape and nothing else — a decision of the person goes to the file of the app (docs/30, docs/45).

## Files

- `tz.lua`
- `res/`: `icon-source.png`, `icon.png`, `shots`, `world.png`

## Boards

It is installed on `m5stack-atom`, `m5stack-atom-matrix`, `m5stack-paper`, `lilygo-t5s3-epaper-pro`, `ttgo-t-koala`, `esp32dev`.
It asks for `display`, `touch`.
