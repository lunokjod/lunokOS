# Files

The disk as one tree: walk it, open a file with the app that claims it, make a folder, rename, delete, copy a folder with the modal of three bars, and read the details of what is chosen —the size and what a folder holds inside—. Every door is in a menu bar. A row of a picture draws the picture itself: the face the system keeps beside the file.

## The page

The controls it makes are the system's:

- `ui.button` — a key, with a word or a mark of the system inside
- `ui.canvas` — a canvas of its own, where the app paints pixel by pixel
- `ui.dialog` — a card over the page with two doors
- `ui.dots` — the pager of the system
- `ui.label` — a line of text in a box, clipped with `...`
- `ui.list` — rows in pages, with the system pager and a swipe that turns them
- `ui.list_entry` — a row that the app builds with a child inside
- `ui.menu` — the context menu of the system
- `ui.menu_bar` — the bar of menus at the top
- `ui.panel` — a column or a row that gives each child its frame
- `ui.progress` — a bar
- `ui.selector` — a field that is chosen, with the card of values behind it
- `ui.textbox` — a line where you type, with the system keyboard

## The state session

The shape of the view a person left is kept in `sys.session('state', 1024)` under `kLayout = 'v1'`: what control had the ring, the page, the chosen tab. It is the shape and nothing else — a decision of the person goes to the file of the app (docs/30, docs/45).

**The block is asked for again when the allocator has taken it** (27/12/2026, found on the phone: exploring `/sd` a row asked for the face of a screenshot and the memory relief gave back the blocks of the sessions, this app's own `state` among them; the save that came next raised `the session memory was given back` and the page was gone). `the_state()` asks `alive()` before using the block, which is the one line the rule of the state session asks for (docs/30, docs/75).

## Files

- `files.lua`
- `res/`: `icon-source.png`, `icon.png`, `shots`

## Boards

It is installed on `m5stack-atom`, `m5stack-atom-matrix`, `m5stack-paper`, `lilygo-t5s3-epaper-pro`, `ttgo-t-koala`, `esp32dev`.
It asks for `display`.
