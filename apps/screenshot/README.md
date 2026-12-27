# Screenshot

**A picture of the screen of the phone**, taken with Android's accessibility service and written into the ground of the app
as a PNG.

It is **an app of the phone and of nothing else** (`boards: ["android-device"]`): the table `access` does not exist on any
other board, and the manifest asks for it with `"access"` in `permissions` and `"accessibility"` in `needs`.

## What it does

- **`Take the picture`**, a key of nine millimetres: `access.screenshot('/data/screenshot/shot')` asks Android's
  `takeScreenshot` for the screen of the whole device —not this board's page, whatever the phone is showing— and the
  kernel writes the PNG at `/data/screenshot/shot.png`. The page says the file and how many bytes it has.
- **`Delay`**, the field above the key (27/12/2026, the owner: *«l'app Screenshoot ha de tenir una opció de delay per fer
  la captura de pantalla. Posa un desplegable de segons. 5, 10 o 15 segons.»*): a `ui.selector` that opens the system's
  `ui.picker` with four choices —**No delay**, 5 s, 10 s and 15 s—, kept in the state session. With a delay the key does
  not take the picture: the page writes the seconds that are left, the key turns into **Cancel**, and the picture is taken
  when the board's clock reaches the moment. That is what a capture of another app of the phone needs: the seconds to
  leave this one. A finger outside the card closes it without choosing.
- **Why a file and not the page**: a screen of a phone is a megabyte or two of PNG and the free memory of this board is a
  hundred and sixty kilobytes, so the bytes are written as they arrive and the page only says where they went (docs/50,
  docs/75).
- **Why not the root of the card**: the first version wrote `/sd/shot.png`. **A page writes in its ground and nowhere
  else**, and the door of the screenshot obeys the same rule as `fs.write`, so the picture is `/data/screenshot/shot.png`
  (26/12/2026) (docs/30, docs/70). With a card in the slot and the preferred disk at `auto` that ground *is* on the card
  (`/sd/data/screenshot`), which is a folder of the app and not the card; when it is the flash it is the flash's `data/`.

## Without the service

Android answers nothing until the person turns the accessibility service of the app on in Settings → Accessibility, and
a page that said «the picture did not come» without saying why would be a page that lies. This one says it and carries
**`Open the settings`**, which is `access.ask()` — that is, `Settings.ACTION_ACCESSIBILITY_SETTINGS`.

## On the phone

The ground of the app is inside the bag of the app on the phone (`/data/screenshot/shot.png` of the disk the APK
carries), and it can be taken with `adb` from there.

## The state session

The shape of the view is kept in `sys.session('state', 128)` under `kLayout = 'v2'`: the key that had the focus
(`key=take`, `key=cancel`, `key=delay` or `key=settings`) and **the seconds the field of the delay is showing**
(`delay=1` for no delay, `2` for 5 s, `3` for 10 s and `4` for 15 s). **The path of the last picture is not in it**: it
is said by the page while the app is on the glass, and a file of the card is a document and not a shape (docs/45).

## Files

- `screenshot.lua`
- `res/`: `icon-source.png`, `icon.png`

## Boards

It is installed on `android-device` and asks for `display`, `accessibility`.
