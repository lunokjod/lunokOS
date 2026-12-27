# Phone UI

**The structure of the app that the phone has in front**, read with Android's accessibility service, and the events of
its controls sent back to it.

It is **an app of the phone and of nothing else** (`boards: ["android-device"]`): the table `access` does not exist on any
other board, and the manifest asks for it with `"access"` in `permissions` and `"accessibility"` in `needs`.

## What it does

- **The tree of the window in front** (`access.tree()`): one record per control —its identifier, the words it says, the
  description it carries, the name of the class it is, its rectangle on the screen of the phone and what can be told to
  do— and the package of the window in `window`. The list of the page is that tree: **the words of a node** are its
  text, or its description when it has no text, or the short name of its class when it has neither; and **the line
  below** says the class, the name of the resource and the marks of the actions (`click`, `long`, `text`, `scroll`,
  `focus`).
- **A finger on a row sends the event of that control**: `access.act(id, 'click')`. A node that cannot be clicked says so
  on the page instead of sending an event the phone would drop. **A row of the tree read while lunokOS was behind presses
  nothing**: an `id` is the place of the node in the walk of the moment, and the window in front of the phone is this
  board again —a click sent there landed on a node of this very page (seen on the phone, 27/12/2026)— (docs/30, docs/85).
- **The keys of the bottom**, nine millimetres high (docs/93), in two rows of two and a third one of a single key
  because a key of nine millimetres that says `Recents` needs half the page: `Back`, `Home` and `Recents` are
  `access.global()` —the actions of the system—, `Read` asks for the tree again without waiting for the second that the
  loop waits, and **`Agent` makes the whole round of a phone driver by itself** (27/12/2026): it starts Android's settings with
  `launcher.run('com.android.settings')`, waits for that window to be the one in front, reads its tree, presses the
  control whose words carry `kAgentWants` (`Wi-Fi`) with `access.act`, reads the tree again **and says whether the
  screen changed**, and comes back sending the system's `back` until this board is the window in front again. **That
  round is the proof that an event reaches another app**: while lunokOS is in front the window is this board and an `id`
  is the place of a node in the walk of that moment, so an event can only be sent while this board is behind (docs/30,
  docs/50, docs/85).

  **What the phone answered** (27/12/2026): `agent clicked 12 Wi-Fi of com.android.settings -> done`, then
  «the phone shows com.android.settings (23 nodes) and the screen changed» —the settings of the Wi-Fi with half the
  nodes of the main page—, and two `back`s brought lunokOS to the front again.

  **Three things the phone taught, and that cost a round each**: `performAction(CLICK)` on a cell of `com.miui.home`
  answers «done» and that launcher does nothing (it draws its own screen and takes the press itself), which is a limit of
  that app and not of the door; the words of a row of the settings are in a child that is not clickable —the father is the
  control, and the door lends the click to the first ancestor that can take it—; and a page that is behind cannot start
  an activity of its own (`launcher.run` answers «done» and Android aborts the launch), so the way back is `back`.
- **It is asked again every second** and painted only when it says something else: a call crosses to Java, and a tree
  read again on every turn of the kernel would spend the second for nothing (docs/30, docs/50).
- **The page is what a model would read** to decide where to press on the phone: the class, the words and the marks of
  the actions are exactly the three things an agent needs and the rectangle is where it has to press (docs/30, docs/85).

## Without the service

Android answers nothing until the person turns the accessibility service of the app on in Settings → Accessibility
(`access.caps().enabled`). The page says so and its key `Open the settings` is `access.ask()`, which is
`Settings.ACTION_ACCESSIBILITY_SETTINGS`.

**And the switch can say «on» over a service Android has not bound** (`access.caps().bound`, 27/12/2026): the system
keeps the services of the apps it has killed in a list of crashed ones and does not bind them again until the person
turns the switch off and on. That is the state the phone was found in —the page said «the phone gave no tree of its
windows» and the key `Home` answered nothing, because the service was not there to take the action— and it is why the
page now says it and shows `Open the settings`. The loop reads the capabilities again every second, so when the person
turns the service off and on the page finds it by itself and the list comes back.

## What it reads is the phone and not itself

**While lunokOS is in front the window of the phone is lunokOS**: `getRootInActiveWindow()` gives the tree of this very
page, which says nothing of the phone and is the same pointlessness as a picture of the screen that photographs the
board itself (docs/30, docs/86). The page says it —`org.lunokos.emulator (this board)` and *this window is lunokOS:
press Home to read the phone*— and the key **`Home`** of the bottom sends lunokOS behind with
`access.global('home')`: from that moment what is read is the home screen of the phone, and it goes on reading whatever
is in front —an app opened from the phone's shade, a dialog, the settings— while this board is not the one on top
(docs/30, docs/50, docs/85).

**And what was read while away is kept**: coming back to lunokOS puts the list of the last tree of the phone on the
glass —`com.miui.home (last seen)`, 97 nodes of its home screen— instead of the two nodes of this page, which is what
makes the app worth looking at. Those rows are read-only: an `id` is the place of a node in the walk of that moment and
the window in front is this board again (docs/30, docs/85).

## On the phone

The screen of the phone is 1080 × 2400 and the rectangle of a node of the tree is in those pixels; the page of this
board is 540 × 960, so **the rectangle is printed for the agent and not drawn**: this page is the list of controls and the
picture is the job of the Screenshot app (docs/85, docs/86).

## The state session

The shape of the view is kept in `sys.session('state', 256)` under `kLayout = 'v1'`: the page of the list the person was
reading (`page=`). **The tree is not in it**: it is the phone's state and it changes under the person's feet (docs/45).

## Files

- `phoneui.lua`
- `res/`: `icon-source.png`, `icon.png` (drawn by `tools/make_phoneui_icon.py`)

## Boards

It is installed on `android-device` and asks for `display`, `accessibility`.
