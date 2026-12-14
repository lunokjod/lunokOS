# Contacts

The people of the board, one JSON file per person in the data folder of the app: a name, the phones with the kind of each one (Work, Home, Mobile, Other), the email, the street, the town and the tags. A tag is a folder of the list and a person with two tags is in both; a person with none is at the root. The page says it is reading while it opens the files.

## The page

The controls it makes are the system's:

- `ui.button` — a key, with a word or a mark of the system inside
- `ui.dialog` — a card over the page with two doors
- `ui.label` — a line of text in a box, clipped with `...`
- `ui.list` — rows in pages, with the system pager and a swipe that turns them
- `ui.list_entry` — a row that the app builds with a child inside
- `ui.panel` — a column or a row that gives each child its frame
- `ui.picker` — the card of the values of a field
- `ui.progress` — a bar
- `ui.selector` — a field that is chosen, with the card of values behind it
- `ui.textbox` — a line where you type, with the system keyboard

## The state session

The shape of the view a person left is kept in `sys.session('state', 1024)` under `kLayout = 'contacts v1'`: what control had the ring, the page, the chosen tab. It is the shape and nothing else — a decision of the person goes to the file of the app (docs/30, docs/45).

## Files

- `contacts.lua`
- `json.lua`
- `res/`: `icon-source.png`, `icon.png`

## Boards

It is installed on `m5stack-atom`, `m5stack-atom-matrix`, `m5stack-paper`, `lilygo-t5s3-epaper-pro`, `ttgo-t-koala`, `esp32dev`.
It asks for `display`.
