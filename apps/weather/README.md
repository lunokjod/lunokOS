# Weather

The weather of the place a person names, from the two answers OpenWeatherMap leaves at /data/weather/, in three pages. Now: the place and how old the answer is, the temperature big, and every number the service sends as a list of the system —feels like, low and high, the sky, humidity, pressure with the sea and ground levels, wind with its direction and its gusts, clouds, visibility, rain and snow, the sun, the coordinates, the country and the time of the answer. Days: three charts —the temperature with two lines, the low and the high, then the humidity and the pressure— with the days on the horizontal axis, each day summed up from its three-hour pieces so that no number is invented. Hours: the same three charts over the forty pieces of the forecast, each day marked by a rule and its name and the hour written where it fits, instead of a log of numbers. The three pages are the strip of tabs of the system, the dial turns them and a finger opens them, and the app is written in two inks, ink and paper, with the size doing the rest of the hierarchy. The sky is drawn and not only said: the icon the answer carries is painted next to the big temperature of Now, in ink on the paper like the words of the page —the eighteen icons are in the app's res/ (96 x 96 with alpha, clipped from Font Awesome 5.15.4 by tools/make_weather_icons.py) and the file name is the icon field of the answer, so no table is needed to draw one. conditions.lua keeps the 47 weather codes the service publishes with the eighteen icons they belong to, for naming the sky with words when the answer does not. The credentials are read from /data/weather/openweather.txt (appid, lat, lon) and the gear at the top right opens a page where the key and the place are typed on the glass and saved to that same file, so a board with no credentials —or with a key the service refuses— can be fixed without a text editor. Next to the gear, a key with the circular-arrow icon (`reboot`) and no text asks for both answers again at once, even inside the three hours or during the retry wait. The answers of before are not thrown away: before a new pair is asked for, now.json and forecast.json are moved whole to /data/weather/history/ with the moment the answer carries in the name (now-20261203-2035.json), the shelf keeps the eight last of each kind and the oldest goes, and a download that fails puts the pair back where it was so that a failed question never costs the answer that was already there. now.json and forecast.json are downloaded again only when the hour the disk keeps for them says they are older than three hours —or when they are not there at all—, and also when the coordinates the answer carries are not the ones the file of the key says, which is what a place changed on the glass or in the file needs; younger than that, and for this same place, the radio is not used. A memory shortage while downloading is said in the log in capitals and not mistaken for the service saying no.

## The page

The controls it makes are the system's:

- `ui.button` — a key, with a word or a mark of the system inside
- `ui.label` — a line of text in a box, clipped with `...`
- `ui.list` — rows in pages, with the system pager and a swipe that turns them
- `ui.tabs` — a strip of tabs
- `ui.textbox` — a line where you type, with the system keyboard
- `ui.checkbox` — the switch of the receiver of the sky, of nine millimetres, on the page of the settings

And it paints with `ui.image`, `ui.rect`, `ui.text`, which is ink on the view and not a control.

## The coordinates: the file or the sky

**The switch of the settings** (27/12/2026, the owner: *«L'app Weather usa coordenades GPS per obtenir la previsió
meteorològica. Afegeix una opció perqué usi les coordenades del GPS en un toggle a Settings de l'app Weather»*): the page
of the gear has, under the three boxes, a switch of nine millimetres —`Use the GPS of the board`— that is only there on a
board that looks at the sky (`sys.caps().gps`; on the others the table `gps` of Lua does not even exist). With it on, the
app takes the latitude and the longitude from `gps.info()` at every work —the last position of the receiver— and the two
boxes of the place are not checked nor used: they stay in the file for the day the switch goes back. **It is a decision of
the person and it is in the file**, `gps=on|off` of `/data/weather/openweather.txt`, written by `Save` with the other
three. **When the sky has no position yet** —or with the key of the panel closed, which is the same to the app— the page
says `No position` and the reason, and it downloads nothing: a forecast of a place nobody knows is not a forecast. The
answer of the service still carries the coordinates it was asked for, so the app knows the two files are of this place
with the same check as always.

## The state session

The shape of the view a person left is kept in `sys.session('state', 1024)` under `kLayout = 'v4'`: what control had the ring, the page, the chosen tab and the switch of the receiver while it has not been saved. It is the shape and nothing else — a decision of the person goes to the file of the app (docs/30, docs/45).

## Its data

The app keeps its own ground in `/data/weather/` (docs/70):

- `forecast.json`
- `kept.txt`
- `now.json`
- `openweather.txt`

## Files

- `conditions.lua`
- `weather.lua`
- `res/`: `01d.png`, `01n.png`, `02d.png`, `02n.png`, `03d.png`, `03n.png`, `04d.png`, `04n.png` … and 13 more

## Boards

It is installed on `m5stack-atom`, `m5stack-atom-matrix`, `m5stack-paper`, `lilygo-t5s3-epaper-pro`, `ttgo-t-koala`, `esp32dev`.
It asks for `display`, and `gps` for the table of the sky —which is absent on the boards that carry no receiver, and the
switch of the settings with it—.
