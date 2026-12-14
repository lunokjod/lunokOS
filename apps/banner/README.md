# Banner

The badge you wear: a name of dots walking across a panel of LEDs, on the whole screen.

No face draws a dot matrix, so the five by seven shapes travel in the app; the pace is a slider and the name is kept in the app's own file.

## The page

The controls it makes are the system's:

- `ui.button` — a key, with a word or a mark of the system inside
- `ui.label` — a line of text in a box, clipped with `...`
- `ui.slider` — a tube with a knob the dial and the finger move
- `ui.textbox` — a line where you type, with the system keyboard

And it paints with `ui.rect`, which is ink on the view and not a control.

## The state session

The shape of the view a person left is kept in `sys.session('state', 1024)` under `kLayout = 'v1'`: what control had the ring, the page, the chosen tab. It is the shape and nothing else — a decision of the person goes to the file of the app (docs/30, docs/45).

## Its data

The app keeps its own ground in `/data/banner/` (docs/70):

- `banner.txt`

## Files

- `banner.lua`
- `res/`: `icon-source.png`, `icon.png`

## Boards

It is installed on `m5stack-atom`, `m5stack-atom-matrix`, `m5stack-paper`, `lilygo-t5s3-epaper-pro`, `ttgo-t-koala`, `esp32dev`.
It asks for `display`, `touch`.
