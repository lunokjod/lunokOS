# Meteo

The room, with its memory.

A thermometer with the temperature now, the humidity as a number with the bars of its history under it, and the chart of the temperature of the last twenty-four hours, of the last week or of the last three months, with the minimum, the middle and the maximum of the window written in the band. The SHT30 is read by the app's alarm and a sample every thirty minutes is kept in a file, so the history of both magnitudes survives the app being closed and the board being off. The glass is repainted only when one of the numbers has changed.

## The page

**The page is painted by hand** with `ui.frame`, `ui.rect`, `ui.text` and one `ui.present` when it is whole: the box of every piece and every word is the app's, and the system puts no control there.

The controls it makes are the system's:

- `ui.button` — a key, with a word or a mark of the system inside
- `ui.chart` — a series in time, with its axis
- `ui.label` — a line of text in a box, clipped with `...`

## The state session

The shape of the view a person left is kept in `sys.session('state', 1024)` under `kLayout = 'v1'`: what control had the ring, the page, the chosen tab. It is the shape and nothing else — a decision of the person goes to the file of the app (docs/30, docs/45).

## Its data

The app keeps its own ground in `/data/meteo/` (docs/70):

- `meteo.log`
- `settings.txt`

## Time

It uses the system alarms (`alarm`, docs/60) to wake the board for what it has promised.

## Files

- `meteo.lua`
- `res/`: `icon-source.png`, `icon.png`

## Boards

It is installed on `m5stack-atom`, `m5stack-atom-matrix`, `m5stack-paper`, `lilygo-t5s3-epaper-pro`, `ttgo-t-koala`, `esp32dev`.
It asks for `display`, `env`.
