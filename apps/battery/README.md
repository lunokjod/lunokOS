# Battery

The battery of the last hours, in a chart.

One sample every ten minutes, taken by an alarm so it is written whether the page is in front or not: the percentage now, the volts and the cable, the line of what the cell did, the hours of the window and how fast it is going up or down. Three windows —one hour, six and a day— and nothing predicted. Under the volts, the current that goes in or out of the cell and the capacity it has left, taken from the board's coulomb counter. The foot of the page names the clock chip that keeps the samples, and says so when its cell is gone and the samples only arrive while the board is awake.

## The page

The controls it makes are the system's:

- `ui.button` — a key, with a word or a mark of the system inside
- `ui.chart` — a series in time, with its axis
- `ui.label` — a line of text in a box, clipped with `...`

## The state session

The shape of the view a person left is kept in `sys.session('state', 1024)` under `kLayout = 'v1'`: what control had the ring, the page, the chosen tab. It is the shape and nothing else — a decision of the person goes to the file of the app (docs/30, docs/45).

## Time

It uses the system alarms (`alarm`, docs/60) to wake the board for what it has promised.

## Files

- `battery.lua`
- `res/`: `icon-source.png`, `icon.png`, `shots`

## Boards

It is installed on `m5stack-atom`, `m5stack-atom-matrix`, `m5stack-paper`, `lilygo-t5s3-epaper-pro`, `ttgo-t-koala`, `esp32dev`.
It asks for `display`.
