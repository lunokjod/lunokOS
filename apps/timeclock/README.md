# Timeclock

A time clock: start, pause and end, as three marks of the app's own face.

Work, rests, a note on each mark and the week's chart.

## The page

The controls it makes are the system's:

- `ui.button` — a key, with a word or a mark of the system inside
- `ui.canvas` — a canvas of its own, where the app paints pixel by pixel
- `ui.label` — a line of text in a box, clipped with `...`
- `ui.list` — rows in pages, with the system pager and a swipe that turns them
- `ui.list_entry` — a row that the app builds with a child inside
- `ui.textbox` — a line where you type, with the system keyboard

## The keys and their state

A key that has nothing to do is `disabled` —the field the system reads, docs/30, docs/94— and not a word of the app's
own: the play key of a day that has already begun, the pause and the stop of a day that has not, and all three when
the clock does not know the date. The box of the note is disabled while no row of the day is marked.

## The state session

The shape of the view a person left is kept in `sys.session('state', 1024)` under `kLayout = 'v1'`: what control had the ring, the page, the chosen tab. It is the shape and nothing else — a decision of the person goes to the file of the app (docs/30, docs/45).

## Files

- `timeclock.lua`
- `res/`: `icon-source.png`, `icon.png`, `keys.ttf`

## Boards

It is installed on `m5stack-atom`, `m5stack-atom-matrix`, `m5stack-paper`, `lilygo-t5s3-epaper-pro`, `ttgo-t-koala`, `esp32dev`.
It asks for `display`.
