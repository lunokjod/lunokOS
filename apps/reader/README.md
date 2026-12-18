# EPUB reader

A book of the disk, read a page at a time: the shelf of every `.epub` of the flash and the card, the page composed by the system with the serif of the words and the sans of the titles, the foot with the chapter and how far in you are, and the position of each book kept as the chapter and the byte. The whole glass, a drag to turn the page and another upwards for the beginning of the chapter, a tap on the foot or a long press for the menu of the book, a tap on a word that is a link opens the note it points at, and a dark page for reading at night.

Several things it does are inspired by **KOReader** (<https://github.com/koreader/koreader>): the
configurable foot, the refresh every ten pages, the overlap of the page, the settings of each book,
the footnotes as a popup and the CSS tweaks (docs/46).

## The page

The controls it makes are the system's:

- `ui.button` — a key, with a word or a mark of the system inside
- `ui.canvas` — a canvas of its own, where the app paints pixel by pixel
- `ui.checkbox` — a switch with its words
- `ui.dialog` — a card over the page with two doors
- `ui.dots` — the pager of the system
- `ui.grid_entry` — a cell that the app builds
- `ui.icon_grid` — a grid of cells in pages
- `ui.keyboard()` — the band of the system keyboard
- `ui.label` — a line of text in a box, clipped with `...`
- `ui.list` — rows in pages, with the system pager and a swipe that turns them
- `ui.list_entry` — a row that the app builds with a child inside
- `ui.menu` — the context menu of the system
- `ui.menu_bar` — the bar of menus at the top
- `ui.notification_bar` — the band of notices
- `ui.panel` — a column or a row that gives each child its frame
- `ui.picker` — the card of the values of a field
- `ui.selector` — a field that is chosen, with the card of values behind it
- `ui.textbox` — a line where you type, with the system keyboard

And it paints with `ui.rect`, which is ink on the view and not a control.

## The state session

The shape of the view a person left is kept in `sys.session('state', 1024)` under `kLayout = 'v1'`: what control had the ring, the page, the chosen tab. It is the shape and nothing else — a decision of the person goes to the file of the app (docs/30, docs/45).

## The other sessions

- `sys.session('status')`

## Files

- `cells.lua`
- `chapters.lua`
- `library.lua`
- `links.lua`
- `lists.lua`
- `look.lua`
- `marks.lua`
- `notes.lua`
- `notice.lua`
- `reader.lua`
- `res/`: `icon-source.png`, `icon.png`, `splash.png`

## Boards

It is installed on `m5stack-atom`, `m5stack-atom-matrix`, `m5stack-paper`, `lilygo-t5s3-epaper-pro`, `ttgo-t-koala`, `esp32dev`.
