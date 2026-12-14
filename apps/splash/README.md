# Splash

Every picture the system paints on the glass outside a page: the boot, the way down, the restart, the cable, the deep sleep, the battery that is over and the error.

The list is the system's own —a page that copied it would lie the day a moment is added— and choosing one puts it on the glass the way the system does it: the whole panel washed and the drawing in the middle at its own size, on the paper its own border asks for. A tap gives the page back.

## The page

The controls it makes are the system's:

- `ui.label` — a line of text in a box, clipped with `...`
- `ui.list` — rows in pages, with the system pager and a swipe that turns them
- `ui.list_entry` — a row that the app builds with a child inside
- `ui.panel` — a column or a row that gives each child its frame

## The state session

The shape of the view a person left is kept in `sys.session('state', 1024)` under `kLayout = 'v1'`: what control had the ring, the page, the chosen tab. It is the shape and nothing else — a decision of the person goes to the file of the app (docs/30, docs/45).

## Files

- `splash.lua`
- `res/`: `icon-source.png`, `icon.png`

## Boards

It is installed on `m5stack-atom`, `m5stack-atom-matrix`, `m5stack-paper`, `lilygo-t5s3-epaper-pro`, `ttgo-t-koala`, `esp32dev`.
It asks for `display`.
