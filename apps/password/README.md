# Password

Passwords in one encrypted file.

A master password and five fields per entry: title, user, password, web and a note. The file lives on the memory card, and without the card there is no vault.

## The page

The controls it makes are the system's:

- `ui.button` — a key, with a word or a mark of the system inside
- `ui.dialog` — a card over the page with two doors
- `ui.label` — a line of text in a box, clipped with `...`
- `ui.list` — rows in pages, with the system pager and a swipe that turns them
- `ui.list_entry` — a row that the app builds with a child inside
- `ui.panel` — a column or a row that gives each child its frame
- `ui.textbox` — a line where you type, with the system keyboard

## Files

- `password.lua`
- `vault.lua`
- `res/`: `icon-source.png`, `icon.png`

## Boards

It is installed on `m5stack-atom`, `m5stack-atom-matrix`, `m5stack-paper`, `lilygo-t5s3-epaper-pro`, `ttgo-t-koala`, `esp32dev`.
It asks for `display`.
