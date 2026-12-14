# Wipe

The two places this board keeps and never shows, emptied on request: the store of keys and the card. Both ask first, both show how far they are, and both end by offering the restart that makes it true.

## The page

The controls it makes are the system's:

- `ui.button` — a key, with a word or a mark of the system inside
- `ui.dialog` — a card over the page with two doors
- `ui.label` — a line of text in a box, clipped with `...`
- `ui.progress` — a bar

## The state session

The shape of the view a person left is kept in `sys.session('state', 1024)` under `kLayout = 'v1'`: what control had the ring, the page, the chosen tab. It is the shape and nothing else — a decision of the person goes to the file of the app (docs/30, docs/45).

## Files

- `wipe.lua`
- `res/`: `icon-source.png`, `icon.png`

## Boards

It is installed on `m5stack-atom`, `m5stack-atom-matrix`, `m5stack-paper`, `lilygo-t5s3-epaper-pro`, `ttgo-t-koala`, `esp32dev`.
It asks for `display`.
