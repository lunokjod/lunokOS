# About

Who is behind this, and what this system is made of: the libraries of `lib/`, each one with its version, its folder, its licence and the sentence it says about itself. The list pages itself with a row of dots and a slide, so a library is never behind a sentence: tap one to see its own page, and Back —or a pinch, or three presses, or three taps— to come home.

## The page

The controls it makes are the system's:

- `ui.button` — a key, with a word or a mark of the system inside
- `ui.label` — a line of text in a box, clipped with `...`
- `ui.list` — rows in pages, with the system pager and a swipe that turns them
- `ui.list_entry` — a row that the app builds with a child inside
- `ui.panel` — a column or a row that gives each child its frame

## The state session

The shape of the view a person left is kept in `sys.session('state', 1024)` under `kLayout = 'v1'`: what control had the ring, the page, the chosen tab. It is the shape and nothing else — a decision of the person goes to the file of the app (docs/30, docs/45).

## Files

- `about.lua`
- `res/`: `icon-source.png`, `icon.png`, `libs.txt`, `shots`

## Boards

It is installed on `m5stack-atom`, `m5stack-atom-matrix`, `m5stack-paper`, `lilygo-t5s3-epaper-pro`, `ttgo-t-koala`, `esp32dev`.
It asks for `display`.
