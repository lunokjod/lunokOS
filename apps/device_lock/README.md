# Device Lock

The screen that hides what is on the glass: a padlock, two sentences and three dots that count the taps.

Three taps in three seconds unlock it, and a count that goes cold empties itself.

## The page

The controls it makes are the system's:

- `ui.canvas` — a canvas of its own, where the app paints pixel by pixel

And it paints with `ui.disc`, `ui.rect`, `ui.text`, which is ink on the view and not a control.

## Files

- `device_lock.lua`
- `res/`: `icon-original.png`, `icon-source.png`, `icon.png`

## Boards

It is installed on `m5stack-atom`, `m5stack-atom-matrix`, `m5stack-paper`, `lilygo-t5s3-epaper-pro`, `ttgo-t-koala`, `esp32dev`.
