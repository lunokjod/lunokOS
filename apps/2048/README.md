# 2048

The tiles: swipe to move, and equal tiles merge into one of double the value.

2048 is the goal and no move left is the end. The game is kept when the app is closed.

## The page

**The page is painted by hand** with `ui.frame`, `ui.rect`, `ui.text` and one `ui.present` when it is whole: the box of every piece and every word is the app's, and the system puts no control there.

The controls it makes are the system's:

- `ui.button` — a key, with a word or a mark of the system inside
- `ui.label` — a line of text in a box, clipped with `...`

## Files

- `game.lua`
- `res/`: `icon-source.png`, `icon.png`, `shots`

## Boards

It is installed on `m5stack-atom`, `m5stack-atom-matrix`, `m5stack-paper`, `lilygo-t5s3-epaper-pro`, `ttgo-t-koala`, `esp32dev`.
It asks for `display`.
