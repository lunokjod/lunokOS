# LoRa

A monitor and sniffer of the air: sweeps a band of 868, 433 or 915 MHz and draws the energy it finds in every channel with the instantaneous RSSI of the SX1262, then listens on the loudest one and turns through the six spreading factors until a packet arrives, with its hour, its power, its SNR and its bytes. It never transmits: the radio this system exposes has no way to speak.

## The page

The controls it makes are the system's:

- `ui.canvas` — a canvas of its own, where the app paints pixel by pixel
- `ui.label` — a line of text in a box, clipped with `...`
- `ui.list` — rows in pages, with the system pager and a swipe that turns them
- `ui.menu_bar` — the bar of menus at the top
- `ui.tabs` — a strip of tabs

## The state session

The shape of the view a person left is kept in `sys.session('state', 1024)` under `kLayout = 'v1'`: what control had the ring, the page, the chosen tab. It is the shape and nothing else — a decision of the person goes to the file of the app (docs/30, docs/45).

## Files

- `lora.lua`
- `res/`: `icon-source.png`, `icon.png`

## Boards

It is installed on `m5stack-atom`, `m5stack-atom-matrix`, `m5stack-paper`, `lilygo-t5s3-epaper-pro`, `ttgo-t-koala`, `esp32dev`.
It asks for `display`, `lora`.
