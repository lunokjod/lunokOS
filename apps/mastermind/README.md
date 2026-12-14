# Mastermind

Guess the code of four figures: each row tells you how many are in place and how many are there out of place, with the word written.

Tap a cell and then a token. The cog turns the face of the tokens: numbers, runes, symbols or tones.

## The page

The controls it makes are the system's:

- `ui.button` — a key, with a word or a mark of the system inside
- `ui.label` — a line of text in a box, clipped with `...`
- `ui.picker` — the card of the values of a field
- `ui.selector` — a field that is chosen, with the card of values behind it

And it paints with `ui.frame`, `ui.rect`, `ui.text`, which is ink on the view and not a control.

## The state session

The shape of the view a person left is kept in `sys.session('state', 1024)` under `kLayout = 'v2'`: what control had the ring, the page, the chosen tab. It is the shape and nothing else — a decision of the person goes to the file of the app (docs/30, docs/45).

## Its data

The app keeps its own ground in `/data/mastermind/` (docs/70):

- `game.txt`
- `settings.txt`

## Files

- `mastermind.lua`
- `res/`: `icon-source.png`, `icon.png`, `shots`, `splash.png`

## Boards

It is installed on `m5stack-atom`, `m5stack-atom-matrix`, `m5stack-paper`, `lilygo-t5s3-epaper-pro`, `ttgo-t-koala`, `esp32dev`.
It asks for `display`.
