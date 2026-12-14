# Clock

The clock of the paper project: the dial, the alarms, the timer and the stopwatch, in four tabs.

The dial is a printed corona with a paper centre that only the hands repaint every minute, the hour and the date outside the circle; the alarms are armed with the system's promise and the countdown wakes the board.

## The page

The controls it makes are the system's:

- `ui.button` — a key, with a word or a mark of the system inside
- `ui.label` — a line of text in a box, clipped with `...`
- `ui.list` — rows in pages, with the system pager and a swipe that turns them
- `ui.list_entry` — a row that the app builds with a child inside
- `ui.picker` — the card of the values of a field
- `ui.selector` — a field that is chosen, with the card of values behind it
- `ui.tabs` — a strip of tabs
- `ui.textbox` — a line where you type, with the system keyboard

And it paints with `ui.disc`, `ui.rect`, `ui.text`, which is ink on the view and not a control.

## The state session

The shape of the view a person left is kept in `sys.session('state', 1024)` under `kLayout = 'v1'`: what control had the ring, the page, the chosen tab. It is the shape and nothing else — a decision of the person goes to the file of the app (docs/30, docs/45).

## Its data

The app keeps its own ground in `/data/clock/` (docs/70):

- `alarms.txt`
- `run.txt`

## Time

It uses the system alarms (`alarm`, docs/60) to wake the board for what it has promised.

## Files

- `clock.lua`
- `res/`: `icon-original.png`, `icon-source.png`, `icon.png`, `shots`

## Boards

It is installed on `m5stack-atom`, `m5stack-atom-matrix`, `m5stack-paper`, `lilygo-t5s3-epaper-pro`, `ttgo-t-koala`, `esp32dev`.
