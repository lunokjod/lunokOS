# Stats

What the machine costs and where the time went: the bars of the meters the kernel keeps, ordered by what they cost, the pie of the four families with its legend, a Load tab that samples the load of the system and the RAM the heap has taken every ten seconds and draws them over half an hour of history, a window that rolls and never starts again from zero, kept in a session that comes back when the page does and fed by a minute tick of the system while the board is awake, a Memory tab with a column that paints the occupied bytes of the board RAM and leaves the free ones white, and what this board is. The look of the LogApp of the paper project (dark bars, a pie, ordered numbers) on the controls this system already has.

## The page

The controls it makes are the system's:

- `ui.canvas` — a canvas of its own, where the app paints pixel by pixel
- `ui.chart` — a series in time, with its axis
- `ui.label` — a line of text in a box, clipped with `...`
- `ui.list` — rows in pages, with the system pager and a swipe that turns them
- `ui.list_entry` — a row that the app builds with a child inside
- `ui.pie` — a pie of four slices at most
- `ui.progress` — a bar
- `ui.tabs` — a strip of tabs

## The state session

The shape of the view a person left is kept in `sys.session('state', 1024)` under `kLayout = 'v4'`: what control had the ring, the page, the chosen tab. It is the shape and nothing else — a decision of the person goes to the file of the app (docs/30, docs/45).

## Files

- `stats.lua`
- `res/`: `icon-source.png`, `icon.png`, `shots`

## Boards

It is installed on `m5stack-atom`, `m5stack-atom-matrix`, `m5stack-paper`, `lilygo-t5s3-epaper-pro`, `ttgo-t-koala`, `esp32dev`.
It asks for `display`.
