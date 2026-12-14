# Home

The apps of the disk in a grid of pictures and names: a tap starts the one the finger presses, and the launcher is the page the person comes back to when that app ends.

A launcher does not list itself, and no launcher lists another.

The pages are the launcher's own and the band under the grid turns them: two arrows and the page it is.

## The page

The controls it makes are the system's:

- `ui.canvas` — a canvas of its own, where the app paints pixel by pixel
- `ui.grid_entry` — a cell that the app builds
- `ui.icon_grid` — a grid of cells in pages
- `ui.label` — a line of text in a box, clipped with `...`
- `ui.picker` — the card of the values of a field
- `ui.progress` — a bar

## The state session

The shape of the view a person left is kept in `sys.session('state', 1024)` under `kLayout = 'v1'`: what control had the ring, the page, the chosen tab. It is the shape and nothing else — a decision of the person goes to the file of the app (docs/30, docs/45).

## The other sessions

- `sys.session('apps')`

## Files

- `home_eink.lua`
- `res/`: `icon-source.png`, `icon.png`, `shots`, `splash.png`

## Boards

It is installed on `m5stack-atom`, `m5stack-atom-matrix`, `m5stack-paper`, `lilygo-t5s3-epaper-pro`, `ttgo-t-koala`, `esp32dev`.
It asks for `display`.
