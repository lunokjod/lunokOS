# Agenda

A perpetual calendar with events.

All-day, ranges, quarterly and yearly repeats.

The month on one screen with the days that have something marked, and the day of the month on another: the hour, all day or the span, then the note and whether it comes back. A finger turns the month and moves the year, the next event is promised to the alarm and the events live in a text file of the app, one line each, that a person can read and edit.

## The page

The controls it makes are the system's:

- `ui.button` — a key, with a word or a mark of the system inside
- `ui.checkbox` — a switch with its words
- `ui.label` — a line of text in a box, clipped with `...`
- `ui.list` — rows in pages, with the system pager and a swipe that turns them
- `ui.list_entry` — a row that the app builds with a child inside
- `ui.month` — a calendar month
- `ui.panel` — a column or a row that gives each child its frame
- `ui.picker` — the card of the values of a field
- `ui.selector` — a field that is chosen, with the card of values behind it
- `ui.textbox` — a line where you type, with the system keyboard

## The state session

The shape of the view a person left is kept in `sys.session('state', 1024)` under `kLayout = 'v1'`: what control had the ring, the page, the chosen tab. It is the shape and nothing else — a decision of the person goes to the file of the app (docs/30, docs/45).

## Time

It uses the system alarms (`alarm`, docs/60) to wake the board for what it has promised.

## Files

- `agenda.lua`
- `events.lua`
- `res/`: `icon-source.png`, `icon.png`, `shots`

## Boards

It is installed on `m5stack-atom`, `m5stack-atom-matrix`, `m5stack-paper`, `lilygo-t5s3-epaper-pro`, `ttgo-t-koala`, `esp32dev`.
It asks for `display`.
