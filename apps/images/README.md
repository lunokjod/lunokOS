# Images

A picture on the whole glass, at the biggest size that keeps its shape, with the ones beside it a tap away: the sides of the page pass to the next and the previous picture of the same folder and the middle hides the line of the numbers.

The formats are the system's own and not a list of this app's —PNG, JPEG, BMP, GIF, ICO, the netpbm family and the ICS1 cache—, and what it cannot read it says with the reason instead of showing a blank page. It opens with a file, from Files or with run images <path>: the tree is Files' and this app is only the glass a picture deserves.

## The page

**The page is painted by hand** with `ui.image`, `ui.text` and one `ui.present` when it is whole: the box of every piece and every word is the app's, and the system puts no control there.

## The state session

The shape of the view a person left is kept in `sys.session('state', 1024)` under `kLayout = 'v1'`: what control had the ring, the page, the chosen tab. It is the shape and nothing else — a decision of the person goes to the file of the app (docs/30, docs/45).

## Files

- `images.lua`
- `res/`: `icon-source.png`, `icon.png`

## Boards

It is installed on `m5stack-atom`, `m5stack-atom-matrix`, `m5stack-paper`, `lilygo-t5s3-epaper-pro`, `ttgo-t-koala`, `esp32dev`.
It asks for `display`.
