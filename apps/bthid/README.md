# btHID Mouse

This board as the mouse of another device: the empty page is the pointer, a finger that walks moves it and a tap clicks. Turn the radio on, pair with the name on the page, and the pad is live.

This board is a keyboard and a mouse at once: the keys are the app beside this one, and switching between them does not ask the other device to pair again.

## The page

**The page is painted by hand** with `ui.frame`, `ui.text` and one `ui.present` when it is whole: the box of every piece and every word is the app's, and the system puts no control there.

The controls it makes are the system's:

- `ui.button` — a key, with a word or a mark of the system inside

## The state session

The shape of the view a person left is kept in `sys.session('state', 1024)` under `kLayout = 'v3'`: what control had the ring, the page, the chosen tab. It is the shape and nothing else — a decision of the person goes to the file of the app (docs/30, docs/45).

## Files

- `bthid.lua`
- `res/`: `icon-source.png`, `icon.png`

## Boards

It is installed on `m5stack-paper`, `lilygo-t5s3-epaper-pro`.
It asks for `bluetooth`, `display`.
