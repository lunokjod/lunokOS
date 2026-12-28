# App Drawer

The apps of the phone in a grid of pictures and names: one cell for every app that has a launcher entry in Android, and a
finger on a cell starts it.

It is **an app of the phone and of nothing else** (`boards: ["android-device"]`): the table `launcher` —the apps of the
phone, the picture of each one and the door to start it— does not exist on any other board, and the manifest asks for it
with `"launcher"` in `permissions` and `"launcher"` in `needs`.

## What the page does

- **The list is Android's** (`launcher.apps()`): the package and the name the phone calls it. This app sorts them by that
  name, because the order `PackageManager` gives is nobody's order and a drawer is looked for by the name of what is being
  opened.
- **The pictures are the phone's** (`launcher.icon(id)`): Android rasterises the drawable of the launcher entry —an
  adaptive icon of Android 8 and up is two layers and a mask, and the mask is applied there— into a PNG of 96 pixels, which
  crosses to the kernel as the bytes of the picture.
- **And they are packed once** in `/data/appdrawer/icons/<id>.ics`: `fs.write` puts the PNG in the ground of the app,
  `fs.pack` turns it into the four-bit `ICS1` the grid draws without decoding anything, and the PNG is thrown away. The
  second time the page opens costs a `stat` per app and no call to Java at all.
- **An app without a picture** draws its first letter, in the box the picture would take, and says it once on the
  console. That is what the launcher of the glass does with an app whose icon the disk has not.
- **A finger on a cell** asks the phone to start that app (`launcher.run`). The page stays behind it.

## The pages are the app's (26/12/2026)

The owner: *«perquè no surten totes les apps?»*. The phone has **two hundred** launcher entries and the drawer showed
twelve:

- **Android 11 and up gives an app only the packages it asks for.** The manifest of the emulator declares
  `<queries>` with the `MAIN`/`LAUNCHER` intent —the same question `HostLauncher.apps` asks— and that is the whole list.
- **A grid of the system holds sixty-four cells**, and a page of widgets of this app is a canvas and a label per cell:
  two hundred apps do not fit in one grid. The drawer therefore builds **one page of cells at a time** —the rows that fit
  the box— and turns the page with its own swipe, the distance and the sides of the viewer of pictures. The header says
  which page it is (`3 / 10`).

## The sizes

They are chosen in millimetres and made into pixels on the page of the phone, which keeps the 9.2 pixels a millimetre of
the system (docs/93): a margin of 20 px (2.2 mm), **three columns** (four broke the names) —a finger with room to spare—, a
picture of 108 px (11.7 mm), the name at **scale 3** with two lines, which is the size the launcher of the glass gives a
name on this phone. The cell is a `ui.grid_entry` with a `ui.canvas` and a `ui.label` inside, and the picture turns over
with the cell when the dial is on it.

## The state session

The shape of the view is kept in `sys.session('state', 256)` under `kLayout = 'v1'`: the id of the app the ring was on,
which is the cell that comes back and the page the grid turns to.

## Files

- `appdrawer.lua`
- `res/`: `icon-source.png`, `icon.png`

## Boards

It is installed on `android-device` and asks for `display`, `launcher`.
