# GPS

The sky as the receiver sees it: the position in degrees and metres with the quality of the fix, the speed and the course, and a map of the sky with every satellite of the last GSV placed by its azimuth and its elevation, sized by whether the receiver counts it and toned by its signal. It also says what the sky's clock says and whether the board's clock has believed it, which is the switch of Settings->Clock.

## The page

The controls it makes are the system's:

- `ui.button` — a key, with a word or a mark of the system inside
- `ui.canvas` — a canvas of its own, where the app paints pixel by pixel
- `ui.label` — a line of text in a box, clipped with `...`

## The state session

The shape of the view a person left is kept in `sys.session('state', 1024)` under `kLayout = 'v2'`: what control had the ring, the page, the chosen tab. It is the shape and nothing else — a decision of the person goes to the file of the app (docs/30, docs/45).

## Files

- `gps.lua`
- `res/`: `icon-source.png`, `icon.png`

## Boards

It is installed on `m5stack-atom`, `m5stack-atom-matrix`, `m5stack-paper`, `lilygo-t5s3-epaper-pro`, `ttgo-t-koala`, `esp32dev`.
It asks for `display`, `gps`.
