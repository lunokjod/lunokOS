# Jellyfin

Control a Jellyfin server on the LAN: sessions, play/pause and a refresh.

Four tabs are the whole way around it —Server, Sessions, Continue and Control— and the gear at the top right keeps the address and the API key. The Server page asks the server's public name and what its library holds; Sessions lists who is connected and what each one is doing; Continue is a card for every film that is half watched, with its poster, how much of it is seen and how much is left, and a card plays the title on the session that is chosen; Control is one session —the poster, the title, the identity line, a bar with the time gone, the total and what is left, and the seven keys of a remote—. The settings are not a tab: the gear opens them from any page and takes a person back there. The orders of a Jellyfin remote are POST on the server and this system only speaks GET, so a real server answers 405 to them and the line of state says so.

## The page

The controls it makes are the system's:

- `ui.button` — a key, with a word or a mark of the system inside
- `ui.canvas` — a canvas of its own, where the app paints pixel by pixel
- `ui.label` — a line of text in a box, clipped with `...`
- `ui.list` — rows in pages, with the system pager and a swipe that turns them
- `ui.list_entry` — a row that the app builds with a child inside
- `ui.progress` — a bar
- `ui.slider` — a tube with a knob the dial and the finger move
- `ui.tabs` — a strip of tabs
- `ui.textbox` — a line where you type, with the system keyboard

## The state session

The shape of the view a person left is kept in `sys.session('state', 1024)` under `kLayout = 'v1'`: what control had the ring, the page, the chosen tab. It is the shape and nothing else — a decision of the person goes to the file of the app (docs/30, docs/45).

## Its data

The app keeps its own ground in `/data/jellyfin/` (docs/70):

- `poster.png`
- `resume.json`
- `sessions.json`
- `settings.txt`

## Files

- `api.lua`
- `jellyfin.lua`
- `json.lua`
- `res/`: `icon-source.png`, `icon.png`

## Boards

It is installed on `m5stack-atom`, `m5stack-atom-matrix`, `m5stack-paper`, `lilygo-t5s3-epaper-pro`, `ttgo-t-koala`, `esp32dev`.
