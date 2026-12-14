# Broken App Test

Seven ways of breaking on purpose: a nil that is indexed, a global that is not a function, an error with a message of the app's own, one thrown as a table, two tables compared, a recursion with no end and a string that does not fit in the memory. Each button is a different why, and what the system paints is the page of the error —the message, the traceback and the way on—, which is what this app exists to show.

## The page

The controls it makes are the system's:

- `ui.button` — a key, with a word or a mark of the system inside
- `ui.label` — a line of text in a box, clipped with `...`

## Files

- `brokenapp.lua`
- `res/`: `icon-source.png`, `icon.png`

## Boards

It is installed on `m5stack-atom`, `m5stack-atom-matrix`, `m5stack-paper`, `lilygo-t5s3-epaper-pro`, `ttgo-t-koala`, `esp32dev`.
It asks for `display`.
