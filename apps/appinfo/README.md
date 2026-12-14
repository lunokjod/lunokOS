# Application Info

Every app of `/apps`, read from its own manifest: what it is, what it says it is worth, where it lives and how much of the disk it takes — its folder, its cache, its data and its settings. Tap one to see its whole card, clear the cache it left or uninstall it, which takes its folder, the alarms it left in the queue and its cache, and keeps its data and its settings.

## The page

The controls it makes are the system's:

- `ui.button` — a key, with a word or a mark of the system inside
- `ui.canvas` — a canvas of its own, where the app paints pixel by pixel
- `ui.dialog` — a card over the page with two doors
- `ui.label` — a line of text in a box, clipped with `...`
- `ui.list` — rows in pages, with the system pager and a swipe that turns them
- `ui.list_entry` — a row that the app builds with a child inside
- `ui.panel` — a column or a row that gives each child its frame

## The state session

The shape of the view a person left is kept in `sys.session('state', 1024)` under `kLayout = 'v1'`: what control had the ring, the page, the chosen tab. It is the shape and nothing else — a decision of the person goes to the file of the app (docs/30, docs/45).

## Time

It uses the system alarms (`alarm`, docs/60) to wake the board for what it has promised.

## Files

- `appinfo.lua`
- `res/`: `icon-source.png`, `icon.png`, `shots`, `splash.png`

## Boards

It is installed on `m5stack-atom`, `m5stack-atom-matrix`, `m5stack-paper`, `lilygo-t5s3-epaper-pro`, `ttgo-t-koala`, `esp32dev`.
It asks for `display`.
