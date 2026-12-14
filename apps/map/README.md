# Map

The world on the ink, to navigate with: a piece of OpenStreetMap with the scale, the course of the person and a destination that a double tap fixes, with the distance and the bearing left under it. It opens at Placa de Catalunya when the board has no receiver or the sky has not answered yet, and the receiver is optional. Every tile that arrives is converted once to the four-bit packing the glass takes and the PNG is thrown away, so the card carries copies and not decompressions, and they live on the card when there is one. A tile that is already on the disk is not asked of the network. A box on the header searches a street or a place by name at the Nominatim of OpenStreetMap and a list grows under it with the town of every answer as the small line of the row, and a tap on one of them opens the map there at sixteen. The service takes one request per second at the most and the page keeps that clock. The tile server has no palette to ask for —its raster style is one, and the other styles are either as pale in sixteen levels or want an API key— so the drawing is fixed in the tone of the conversion: `fs.pack` takes a gamma of 3 and the paper at 242 of 255 and a building at 213 stop being levels fourteen and thirteen of sixteen, which is what made the map read as a wash.

## The page

The controls it makes are the system's:

- `ui.canvas` — a canvas of its own, where the app paints pixel by pixel
- `ui.keyboard()` — the band of the system keyboard
- `ui.label` — a line of text in a box, clipped with `...`
- `ui.list` — rows in pages, with the system pager and a swipe that turns them
- `ui.list_entry` — a row that the app builds with a child inside
- `ui.map` — the map of the system
- `ui.textbox` — a line where you type, with the system keyboard

## The state session

The shape of the view a person left is kept in `sys.session('state', 1024)` under `kLayout = 'v4'`: what control had the ring, the page, the chosen tab. It is the shape and nothing else — a decision of the person goes to the file of the app (docs/30, docs/45).

## Its data

The app keeps its own ground in `/data/map/` (docs/70):

- `tiles`

## Files

- `map.lua`
- `res/`: `icon-source.png`, `icon.png`

## Boards

It is installed on `lilygo-t5s3-epaper-pro`.
It asks for `display`.
