# Notifications

**The notifications the phone has right now**, in a list of pages, and **each one of them whole on a page of its own**.

It is **an app of the phone and of nothing else** (`boards: ["android-device"]`): the table `notif` does not exist on any
other board, and the manifest asks for it with `"notif"` in `permissions` and `"notifications"` in `needs`.

## What the list is

**The shade** (`notif.list()`), which is a state and not a stream: the notifications the phone has this moment, the newest
first. A page that read the stream of what arrives would open empty on a phone that has been quiet for an hour, which is
the lie that this app exists to avoid.

- On Android the shade is `NotificationListenerService.getActiveNotifications()`, which is the same list the system draws;
  a **group summary** is left out, because Android posts one to hold the conversation together and it has no text of its
  own. The order is not promised by the system, so it is sorted by the moment each one was posted.
- **The name of the app** is the label of its package (`PackageManager.getApplicationLabel`), asked once and kept, so the
  list says «Telegram» and not `org.telegram.messenger`.
- **The hour** is the moment the phone says (`postTime`) brought to the clock of the board. A notification of another day
  says its day and not its hour: `18:32` for one of today and `23/12` for an old one.

The list is asked again **every second** and the page is painted only when the signature of what the rows say has moved,
so a second that changed nothing costs no ink.

## A row

- **Scale 3**: the name of the app on the left and the hour on the right (the secondary line).
- **Scale 4**: the title of the notification.
- **Scale 3 and two lines**: the text, broken at the spaces; the returns that the phone wrote are turned into spaces.

The rows are `ui.list_entry` widgets inside a `ui.list`, so the pager is the system's and a finger that walks sideways
turns the page. **A finger or the middle key on a row opens the notification whole.**

## The page of one notification (0.2.0)

**Everything the phone gives of it**, which is what the owner asked for: *«Amplia l'app de Notifications, vull tota
l'informació que té la notificació»*.

- The message: the app and the moment, the title, the **short line**, the **whole body** of a big text when it is another
  thing, the **lines of an inbox**, and the subtext.
- What the phone says about it, one line each: the package (`app`), the **channel** and its **importance**, the
  **category**, the **buttons** the notification offers, the **group**, the **badge**, the bar of **progress**, the
  **colour**, the **flags** (ongoing, foreground, silent, clearable) and the moment it was posted.
- Empty pieces are not written at all: a notification without a channel is a page with three lines less.

The page is a **sheet of text that a finger scrolls** (`ui.textbox_multiline` with `readonly`, no cursor block, no frame,
wrapped, at scale 4) and it carries the system's **back key** at the top left, nine millimetres high with the name of the
app next to it (docs/93 §5). A pinch that comes from big to small is the same door: the app hears `on_back` and the list is
built again.

**The page stays on the notification it opened**: the shade moves its rows every second, so what the state keeps is the
**name** of the notification —its package, its title and the moment it was posted— and not its place in the list. A
notification that the phone takes away closes its page and leaves the list.

## Without the access

Android answers nothing until the person grants the app the access to its notifications, and a page that would show
«nothing» in that case would be a page that lies. This one says so and carries **a key of nine millimetres** that opens
the switch of the system (`notif.ask()`), which is `Settings.ACTION_NOTIFICATION_LISTENER_SETTINGS`. When the person comes
back with the access granted, the list is there on the next second.

## The state session

The shape of the view is kept in `sys.session('state', 384)` under `kLayout = 'v2'`: the page of the list the person was
reading and the notification whose page is open —`open=` with the package, the title and the moment it was posted,
separated by the byte `\1` so that a title with an `=` in it is still one field—. The widget clamps the page to the pages
there are now, and a notification that is no longer on the shade is dropped as the page opens.

## Files

- `notifications.lua`
- `res/`: `icon-source.png`, `icon.png`

## Boards

It is installed on `android-device` and asks for `display`, `notifications`.
