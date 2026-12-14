# btHID Keyboard

This board as the keyboard of another device: the box under the bar is what you type in and every letter goes to the other device as a key press. Turn the radio on, pair with the name on the page, and the box is live.

This board is a keyboard and a mouse at once: the pointer is the app beside this one, and switching between them does not ask the other device to pair again.

## The page

**The page is painted by hand** with `ui.text` and one `ui.present` when it is whole: the box of every piece and every word is the app's, and the system puts no control there.

The controls it makes are the system's:

- `ui.keyboard()` — the band of the system keyboard
- `ui.textbox` — a line where you type, with the system keyboard

## The state session

The shape of the view a person left is kept in `sys.session('state', 1024)` under `kLayout = 'v1'`: what control had the ring, the page, the chosen tab. It is the shape and nothing else — a decision of the person goes to the file of the app (docs/30, docs/45).

## Files

- `btkbd.lua`
- `res/`: `icon-source.png`, `icon.png`

## Boards

It is installed on `m5stack-paper`, `lilygo-t5s3-epaper-pro`.
It asks for `bluetooth`, `display`.
