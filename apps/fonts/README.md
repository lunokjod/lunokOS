# Fonts

Every face the board can read, in one page: /fonts gathers the flash, the card and the fonts an app carries, and the page opens one of each format the system knows and draws it with its own letters. A face given to it —from Files or `open ttf <path>`— opens straight on its own page, and the extensions it claims are the ones the loader really reads: ttf, bdf, pcf and lfont. A `.otf` of CFF outlines is not one of them and the loader says so instead of drawing a blank.

## The page

The controls it makes are the system's:

- `ui.canvas` — a canvas of its own, where the app paints pixel by pixel
- `ui.label` — a line of text in a box, clipped with `...`
- `ui.list` — rows in pages, with the system pager and a swipe that turns them
- `ui.list_entry` — a row that the app builds with a child inside
- `ui.panel` — a column or a row that gives each child its frame
- `ui.progress` — a bar
- `ui.textbox_multiline` — a field of several lines

## The state session

The shape of the view a person left is kept in `sys.session('state', 1024)` under `kLayout = 'v1'`: what control had the ring, the page, the chosen tab. It is the shape and nothing else — a decision of the person goes to the file of the app (docs/30, docs/45).

## Files

- `fonts.lua`
- `res/`: `icon-source.png`, `icon.png`, `shots`, `splash.png`

## Boards

It is installed on `m5stack-atom`, `m5stack-atom-matrix`, `m5stack-paper`, `lilygo-t5s3-epaper-pro`, `ttgo-t-koala`, `esp32dev`.
It asks for `display`.
