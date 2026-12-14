# Gradient

The sixteen levels of this glass, drawn as a test card: sixteen labelled steps, a smooth ramp across the width and down the height, five big patches and two halves. A page at a time, with the ink it is painted in named on the bar — `gc16`, `gl16` and `du` — so the same picture can be compared in the three waveforms a panel can have.

It is the page a person opens when the greys do not look right: counting the steps that can be told apart is the measurement, and the number of the level is written inside its own bar.

## The page

**The page is painted by hand** with `ui.rect`, `ui.text` and one `ui.present` when it is whole: the box of every piece and every word is the app's, and the system puts no control there.

The controls it makes are the system's:

- `ui.button` — a key, with a word or a mark of the system inside

## The state session

The shape of the view a person left is kept in `sys.session('state', 1024)` under `kLayout = 'v1'`: what control had the ring, the page, the chosen tab. It is the shape and nothing else — a decision of the person goes to the file of the app (docs/30, docs/45).

## Files

- `gradient.lua`
- `res/`: `icon.png`

## Boards

It is installed on `m5stack-atom`, `m5stack-atom-matrix`, `m5stack-paper`, `lilygo-t5s3-epaper-pro`, `ttgo-t-koala`, `esp32dev`.
It asks for `display`.
