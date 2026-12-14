# Editor

A graphical text editor on the glass, with the menu bar of the system: File makes a new page, saves it, saves it as and closes it —a file is opened from Files—, and View turns it read-only and turns word wrap on and off, the two of them with a tick in the menu. A long file carries a scroll bar on the right of the box, and the gesture that moves it is the app’s to register. The page a person left comes back —saved or not— because every document is copied into the ground of the app while it is open, and a page with no buffer starts clean and nameless.

## The page

The controls it makes are the system's:

- `ui.button` — a key, with a word or a mark of the system inside
- `ui.canvas` — a canvas of its own, where the app paints pixel by pixel
- `ui.keyboard()` — the band of the system keyboard
- `ui.label` — a line of text in a box, clipped with `...`
- `ui.menu_bar` — the bar of menus at the top
- `ui.textbox` — a line where you type, with the system keyboard
- `ui.textbox_multiline` — a field of several lines

## The state session

The shape of the view a person left is kept in `sys.session('state', 1024)` under `kLayout = 'v1'`: what control had the ring, the page, the chosen tab. It is the shape and nothing else — a decision of the person goes to the file of the app (docs/30, docs/45).

## Files

- `editor.lua`
- `res/`: `icon-source.png`, `icon.png`, `notes.txt`, `shots`

## Boards

It is installed on `m5stack-atom`, `m5stack-atom-matrix`, `m5stack-paper`, `lilygo-t5s3-epaper-pro`, `ttgo-t-koala`, `esp32dev`.
It asks for `display`.
