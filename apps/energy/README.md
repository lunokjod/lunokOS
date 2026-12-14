# Energy

What the board spends, in watts: the cell's voltage times the current its coulomb counter sees, with the sign that says which way it goes. Under it, what the two battery chips can say —charge, health, cycles, temperature, and the cable's own voltage and current— and the parts the board carries. The current is the whole board's: there is no shunt per part, and the page says so instead of inventing a number for each one.

## The page

The controls it makes are the system's:

- `ui.button` — a key, with a word or a mark of the system inside
- `ui.label` — a line of text in a box, clipped with `...`

## The state session

The shape of the view a person left is kept in `sys.session('state', 1024)` under `kLayout = 'v3'`: what control had the ring, the page, the chosen tab. It is the shape and nothing else — a decision of the person goes to the file of the app (docs/30, docs/45).

## Files

- `energy.lua`
- `res/`: `icon.png`, `keys.ttf`, `shots`

## Boards

It is installed on `m5stack-atom`, `m5stack-atom-matrix`, `m5stack-paper`, `lilygo-t5s3-epaper-pro`, `ttgo-t-koala`, `esp32dev`.
It asks for `display`.
