# Paint

A page to draw with a finger, and the ink waits for the hand to go: the glass is sampled while the finger moves and nothing is painted until it has been still for two and a half seconds —an e-ink panel is not a canvas that follows a finger—. The tools are a brush with its thickness and a bucket, and the palette is the sixteen tones the panel has. A drawing is saved as ICS1, the cheapest picture of this system (four bits a pixel, the same file a thumbnail is made of), and Export writes an eight-bit PGM that any other page here can open. The extension it claims is .ics, and a drawing opened from Files comes back to this page.

## The page

The controls it makes are the system's:

- `ui.button` — a key, with a word or a mark of the system inside
- `ui.canvas` — a canvas of its own, where the app paints pixel by pixel
- `ui.keyboard()` — the band of the system keyboard
- `ui.label` — a line of text in a box, clipped with `...`
- `ui.menu_bar` — the bar of menus at the top
- `ui.slider` — a tube with a knob the dial and the finger move
- `ui.textbox` — a line where you type, with the system keyboard

And it paints with `ui.frame`, which is ink on the view and not a control.

## The state session

The shape of the view a person left is kept in `sys.session('state', 1024)` under `kLayout = 'v2'`: what control had the ring, the page, the chosen tab. It is the shape and nothing else — a decision of the person goes to the file of the app (docs/30, docs/45).

## The other sessions

- `sys.session('pixels')`
- `sys.session('status')`

## Files

- `paint.lua`
- `res/`: `icon-source.png`, `icon.png`

## Boards

It is installed on `m5stack-atom`, `m5stack-atom-matrix`, `m5stack-paper`, `lilygo-t5s3-epaper-pro`, `ttgo-t-koala`, `esp32dev`.
It asks for `display`.
