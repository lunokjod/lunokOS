# GPS

The sky as the receiver sees it: the position in degrees and metres with the quality of the fix, the height, the speed and the
course, the separation of the geoid, the dilutions, **the count of the lines of the cable** —the sentences that arrived and the
ones whose seal did not add up—, the name of the module with the bauds it answered at, the hour of the sky and a map of the sky
with every satellite of the last GSV placed by its azimuth and its elevation, sized by whether the receiver counts it and toned
by its signal.

## The face of the page (26/12/2026)

- **The position**, big, and under it what the sentences carry, one fact per line: `alt` and the speed, `crs`, `geoid` with the
  quality and the satellites that count, `385 lines - 0 bad` (the counter of the sentences received) and the module
  (`MIA-M10Q at 38400 bauds`). The dilutions sit in the corner of the title and the hour of the sky in the subtitle.
- **The sky map**: the circle of the sky with the satellites of the last GSV.

**What went away** (the owner: *«Treu el botó "Receiver: XX" i el "clock not yet, sync xXXXX"»* and, later: *«treu el log de
NEMEA, no serveix de res, però sí vull un comptador de línies rebudes»*): the switch of the receiver —the key of the panel and
`cfg gps on|off` are the fence—, the line of the clock of the sky, which is the switch of Settings->Clock in any case, and the box
of the raw NMEA sentences; what is left of it is **the counter** of the lines that the receiver has said.

## The page

The controls it makes are the system's:

- `ui.canvas` — a canvas of its own, where the app paints pixel by pixel
- `ui.label` — a line of text in a box, clipped with `...`

## The state session

The shape of the view a person left is kept in `sys.session('state', 256)` under `kLayout = 'v3'`: the shape of the page and nothing else (docs/30, docs/45).

## Files

- `gps.lua`
- `res/`: `icon-source.png`, `icon.png`

## Boards

It is installed on `m5stack-atom`, `m5stack-atom-matrix`, `m5stack-paper`, `lilygo-t5s3-epaper-pro`, `ttgo-t-koala`, `esp32dev`.
It asks for `display`, `gps`.
