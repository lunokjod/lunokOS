# Cameras

The cameras of this house and what they see: it finds them over mDNS, says their name and the size of the picture, and a touch downloads one and puts it whole on the glass.

The key of each camera is asked once —it is the one the camera prints on the console when it starts— and the self-signed certificate of the camera is pinned the first time, comparing the fingerprint it announces over mDNS with the one it gives: this is not about going without encryption.

## The page

The controls it makes are the system's:

- `ui.button` — a key, with a word or a mark of the system inside
- `ui.label` — a line of text in a box, clipped with `...`
- `ui.list` — rows in pages, with the system pager and a swipe that turns them
- `ui.list_entry` — a row that the app builds with a child inside
- `ui.panel` — a column or a row that gives each child its frame
- `ui.textbox` — a line where you type, with the system keyboard

And it paints with `ui.image`, `ui.text`, which is ink on the view and not a control.

## The state session

The shape of the view a person left is kept in `sys.session('state', 1024)` under `kLayout = 'v1'`: what control had the ring, the page, the chosen tab. It is the shape and nothing else — a decision of the person goes to the file of the app (docs/30, docs/45).

## Its data

The app keeps its own ground in `/data/cameras/` (docs/70):

- `known.txt`

## Files

- `cameras.lua`
- `res/`: `icon-source.png`, `icon.png`

## Boards

It is installed on `m5stack-paper`, `lilygo-t5s3-epaper-pro`, `ttgo-t-koala`.
It asks for `display`, `net_mdns`, `net_wifi`.
