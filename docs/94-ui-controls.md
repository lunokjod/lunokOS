# 94 · The UI controls: what the system has and how a page is built

This sheet is the map of the controls. It answers three questions and does not replace the reference:
**what exists**, **what each one is for**, and **what it does with a finger, with the dial and on the glass**.
The exhaustive list of fields and the history of each control is in **`docs/30-lua-api.md` § `ui`**; the
size and contrast rule, in **`docs/93-interface-design.md`**. Where this sheet and the reference disagree,
the reference is the truth and this sheet has to be corrected.

## 1. The page and its pieces

An app draws on a **view**: a canvas of `ui.caps().width` × `ui.caps().height` pixels — **540 × 960** on the
two boards with a screen, which at 9.2 px/mm is a sheet of **58.7 × 104.3 mm** — and it starts at
`ui.caps().y`, which is row **48** while the system bar is on top. The bar (the time, the app's title and
the charge) is **not the app's** and no widget can be placed there: a finger that falls on those rows is the
system's, and the two cards hang from them (docs/50, "The system panel").

`ui.full_screen(true)` gives the app the whole screen —540 × 960 from row 0, the bar hidden— and the app
receives `on_resize`. **The way back is the system's and not the app's**: three taps in a row bring the bar
back and the app never hears them. `ui.rotation(0|90|180|270)` turns the whole page, and it is not saved.

There are two kinds of control:

| | |
|---|---|
| **a widget** (the normal case) | A control with a **box**, a **table of fields** and a **drawing that the kernel does**. `ui.label`, `ui.button`, `ui.list`… An app says the fields and places it; **no widget is drawn in Lua** (docs/30, docs/90). |
| **a canvas** (`ui.canvas`, `ui.control`) | `ui.canvas` has **its own buffer**: what the app composes with `clear`, `rect`, `text`, `image`, `capture`, `export` and `blit`, and the system composes it with the rest at `ui.present`. `ui.control` is a frame **with children and no pixel**: it holds others, cuts them to its box, and with `focusable = true` it is one more stop of the dial with `on_activate` as a click. |

Every widget is **inside the view's tree** from the moment it is born (`ui.tree()` returns it: `n`, `kind`,
`slot`, `x`, `y`, `w`, `h`, `text`, `title`, `focused`, `focusable`, `parent`), and `*:parent()` says where it
hangs. A widget takes memory from the extra memory (docs/75) and a page has a ceiling of how many fit:
`ui.canvas` returns `nil, E_NOMEM` when there is no room, and **an app must check it** — a `nil` control is a
control that is not there, not a crash.

## 2. A widget is a box with a table of fields

### 2.1 The box

| | |
|---|---|
| `ui.<control>(w, h)` | The **size it is born with**, in pixels. `w` or `h` zero, negative or over 4096 is `E_INVAL`. |
| `w:place(x, y)` | Where it goes **in its parent** — the view, normally. |
| `w:resize(w, h)` | Another box; the control measures itself again. |
| `w:add(child)` | Hangs a child inside it (a `label` inside a `button`, a cell inside a `list_entry`). It is cut to the box. |
| `w:invalidate()` | Says the drawing is stale and the system has to ask again. **Most field writes already do it**; it is for what the app changed behind the widget's back (a table it holds). |
| `w:release()` | Takes the control out of the tree and gives its memory back. **A control that is not released before leaving the page is memory that stays until the app ends.** |

### 2.2 The methods

Every canvas has the painters of `lib/kernel/src/ui.cpp` — `clear`, `rect`, `fill`, `pixel`, `invert`,
`frame`, `line`, `circle`, `disc`, `text`, `image`, `capture`, `export`, `blit`, `font` — the same verbs that
`ui.rect`, `ui.text`… give on the view, with the box of the control as the page. `w:draw()` forces its
painting and is the same thing as the system calling its `on_draw` (a card that goes away asks the control
under it to paint the hole it left). `w:caps()` says its size and place, `w:damage()` what it still owes.

**What a widget draws is the kernel's**: an app that wants other pixels makes a `ui.canvas` and paints in it.
The painters on the view —`ui.rect`, `ui.text`, `ui.image`…— are ink **behind** the widgets, and a page that
writes them has to wash and draw again when a widget changes (`ui.clear` does that since 0.186.0).

### 2.3 The fields

Each control takes **its own fields and no others**: a write is checked and a name it cannot use comes back
as `a list's scale is not a value it can use`. There are three families:

- **the box and the ink** — `color` (the ink), `background` (the paper), `dim` (the secondary tone, the same
  level a secondary word uses), `scale` (the size of the text, 1 to 8);
- **the state** — `focused`, `focusable`, `disabled` (with `dim`, 8 by default: what is off is drawn in the
  lighter tone, never wears the ring and is not a stop of the walk), `pressed`;
- **the content** — what the control is about: `text`, `items`, `index`, `value`, `page`, `marked`…

**A field beats a method of the same name**: `map.zoom` is a number and `map:zoom_by(n)` is the method
(0.221.30). An app that wants to change something and finds a number where it expected a function has walked
into this.

### 2.4 The hooks

The system calls the app and the app only leaves a note; **the work is done in the turn of the loop**, not
inside the hook (docs/30, docs/90). The hooks in use are:

| hook | who calls it |
|---|---|
| `on_click(self)` | a finger or the centre on a button, a checkbox, a control with `on_activate` |
| `on_long(self)` | a long press on a widget that asks for it (`on_long` set) |
| `on_focus(self, on)` | the ring arrives or leaves |
| `on_change(self, value)` | a checkbox that was turned, a slider that moved |
| `on_pick(self, index)` | a row, a cell, an option of a card, a day of the month |
| `on_page(self, page)` | a list or a grid that turned its page |
| `on_open(self)` | the `ui.selector` that wants its list: the app puts a `ui.picker` there |
| `on_accept(self)` / `on_cancel(self)` | the two doors of a `ui.dialog` |
| `on_close(self, item)` | the cross of a notice in the `ui.notification_bar` |
| `on_draw(self, canvas, x, y, w, h)` | the system asking a control to paint itself (a `ui.canvas`, a `list_entry`) |
| `on_swipe(self, dx, dy)` | a box of several lines that scrolls its window |

## 3. The ink: sixteen levels and nothing else

### 3.1 The two readable levels

The panel has **sixteen levels, 0 (black) to 15 (white)**, and no colour.

- **What is read is ink 0 on paper 15** (or 15 on 0 on a dark page). **No word at an in-between level**: at
  this size and with a dither, a grey word is a texture and not a letter (docs/93 § 4).
- The levels in between are for **lines, frames, tracks and backgrounds**, and for nothing that has to be
  read. A text that is not the main one is made **one step smaller**, not lighter.
- **The one exception is the question of a `ui.selector`**: the system draws the label in the `dim` tone and
  smaller and the answer in ink. An app does not make its own variant —if that tone has to change, it changes
  in the widget (docs/93 § 4).
- **What is chosen is inverted, not greyed**: a marked row, the option of a card with the dial, the cell of a
  grid have ink and paper swapped. `ui.invert(x, y, w, h)` turns a box round for the same reason.

### 3.2 The qualities of a pass

The modes are the chip's own and **the app chooses the price**: `du` (text and menus — 120 ms and it leaves a
trace), `gc16` (quality images and clearing the ghost — 450 ms and it paints clean), `gl16` (sixteen levels
and no flash), `glr16`, `gld16`, `a2`, `du4` and `init`. A name that is not in the table is refused, it is
not rounded to another. Measured on 1/11 (docs/95, E-7): **`du` paints but leaves a trace and `gc16` paints
and clears**; `du4` and `a2` did not paint at all on that unit. Until that is solved, **painting with `du`
and erasing with `gc16` over the same region** is what leaves the paper clean.

**A quality a drawing names is the app's and the system does not argue it.** What carries none —everything a
widget draws— is `du`, which is the cheap pass and not a promise about the panel. `ui.present()` gives the
rest the page's quality (`gl16`, or `gc16` when the panel has already taken many passes and ghosting is
left), and `ui.present('gc16')` presents everything pending with that one.

### 3.3 Who paints and when

- **`ui.present()` is the only door to the glass.** What the app has drawn is noted as damage and composes
  into the screen's buffer; the panel paints it once. `ui.idle()` says whether the previous pass has ended.
- **If the panel says no** (it is still moving the ink of the pass before) the page is not lost: it stays
  pending and the system asks for it again. A `nil` from `present` does not mean the page will never be seen.
- **A page is a single painting**: what has changed covering half the screen or more, or four boxes or more,
  goes in one pass. Two boxes are two, and two regions that do not touch are never joined across the air in
  the middle (docs/30).
- **A widget is painted by the kernel** when the system composes the page; an app that writes `ui.rect` or
  `ui.text` is painting **behind** the widgets, and `ui.clear(level)` draws them again (0.186.0).

## 4. The focus: the ring

The dial (the arrows and the centre) walks a **ring** of the controls that are `focusable`. The ring is what
says which control will answer the centre:

- **A control is focusable or it is not, and the system decides per kind**: a `button`, a `checkbox`, a
  `slider`, a `textbox`, a `list` with entries, an `icon_grid`, a `tabs` strip and a `ui.control` with
  `focusable = true` are; a `label`, a `progress`, a `row`, a `sparkline`, a `chart`, a `pie`, a `dots` and a
  `view3d` are **not** —they are read, not answered.
- **`ui.focus(widget)`** puts the ring there, and it is what a page calls after it is built again: the ring
  is the system's state and a rebuilt page has to be told where it was (`ui.focus` in `on_resize` and after
  a card closes). Which control had it is **shape** and goes in the `state` session (docs/30, § the state
  session).
- **A disabled control is not a stop**: it is drawn in its `dim` tone, it never wears the ring, and the walk
  skips it.
- **The page is a ring and what is not seen is not a stop**: a widget outside the visible box is not walked.
- **A slot that enters the ring and does not leave it is a dead end**: a slider that has the ring keeps the
  arrows to itself until it leaves, and the system is the one that gives the dial back.
- **`ui.selector`** is the control that says "this wants the keys": it draws its arrow's column inverted while
  the ring is on it (`choosing` says whether the list is on top), which is how a person sees that the keys
  are his.

## 5. The finger

- **A tap is a click**: the deepest widget of that point that has `on_click` (or `on_pick`, `on_open`…)
  answers. **A contact that walks is a gesture and not a tap**: it clicks nothing, ever, and the widget under
  it is let go (0.183.3).
- **A sideways walk over a `ui.list` or a `ui.icon_grid` turns its page**: right is the page before and left
  the page after; the whole box of the list is the place, dots included; the gesture belongs to the list where
  the finger **landed**, even if it leaves it. Up and down are not a page.
- **A box of several lines that registered `on_swipe`** scrolls its window with the finger.
- **A long press on a box of text is the clipboard of the phone** (26/12/2026, the owner: *«Una polsació llarga a una
  caixa de text enganxa el portapers a la posició del cursor. Aixó només ha d'estar actiu a la compilació
  d'android»*): a finger that stays a second on a `ui.textbox` or a `ui.textbox_multiline` pastes the words a person
  copied in the phone **at the caret of the box**, the app hears `on_change` with what the box holds now, and the
  contact ends there —no click, no page turn, no ring—. A box of one line takes one line (a return becomes a space), a
  box that is `readonly` takes nothing, and a board that is not a phone has **no clipboard at all**
  (`sys.caps().clipboard` is false there and the long press is the gesture it always was). A widget that carries
  `on_long` of its own keeps it: the paste only answers where the contact was nobody else's (docs/30, docs/50,
  docs/85).
- **A card is on top and takes the page**: while a `ui.dialog`, a `ui.menu` or a `ui.picker` is up the page
  behind receives no finger, and a tap outside closes it through `on_cancel` (docs/30).
- **A keyboard band follows the focus**: a tap on a text box that takes keys opens the band and the box
  becomes the target; a tap outside closes it. The batch makes the view smaller and the app receives
  `on_resize` (656 px of height with the band on a 960 screen).
- **What the page reads itself** is `touch.gesture()`: the tap, the drag and the pinch that did not become a
  page turn or a click (docs/30, `touch`).

## 6. The measurements, in millimetres

Everything a person looks at or touches is measured in **millimetres** and then converted: **9.2 pixels per
millimetre** on these screens (`docs/93`). The table is the whole rule:

| What | Minimum | In pixels |
|---|---|---|
| **something that is touched** (key, row, cell) | **7 mm** high, **9 mm** recommended | 65 px · 83 px |
| a button with a word | 20 mm wide | 184 px |
| **a text that is read** (cap height 2.5 mm) | **scale 4** of the 5×7 font | 28 px |
| the title of a page or of a card | **scale 5** | 35 px |
| margin from the edge to something read | 3 mm | 28 px |
| air between two texts | 2 mm | 18 px |
| the line of a frame or of a separator | — | 1–2 px |

**Scale 2 (14 px) is not text**: it is a blot, and it is used for no word a person reads. **Scale 3** is worth
it only for a secondary line that goes with a big one.

**The row of a card has a floor of 52 px** (5.6 mm): a `ui.picker`, a `ui.menu` and a `ui.tabs` never draw a
row lower than that, and a card that has room grows its rows. **The header of a page is 9 mm**: an 84 × 84
`ui.button` with `icon = 'back'` at (16, 12) and the title beside it at scale 5, and the content starts at
**104 px** (12 + 84 + 8), never under it (docs/93 § 5).

## 7. The catalogue

### 7.1 What says something

| control | what it is | fields | notes |
|---|---|---|---|
| `ui.label(w, h)` | **a line of text** in a box | `text`, `color`, `background`, `align`, `valign`, `scale`, `lines` | It clips with `...` at its edge; `ui.text_width` and `ui.wrap_height` are how an app measures before making the box. `ui.line_height(scale)` is the height of a line: a text centred in a box is `y + (h − line)/2`. **Not focusable.** |
| `ui.progress(w, h)` | **a bar** | `value` (**0 to 100**, or **−1 = "I do not know yet"**), `background`, `border`, `track`, `fill` | One per cent of a wide bar is a round tip and not nothing. A negative value leaves the track alone. **Not focusable**: a bar is not pressed. |
| `ui.sparkline(w, h)` | the shape of the last samples | `samples`, `top`, `color` | One bar per sample against the peak. **Not focusable.** |
| `ui.chart(w, h)` | a series in time, with axes | `values`, `times` (minutes of the day, **negative when the board has no clock**), `suffix`, `scale`, `min`, `max`, `decimals`, `left`, `right`, `gap`, `span`, `face`, `color`, `background` | **192 samples at most**; the line is cut where the log has a hole; the numbers' font is `ui.load_font`'s. **Not focusable.** |
| `ui.pie(w, h)` | **a pie of four slices at most** | `slices`, `color` | The angles come out of the sum; the other three tones are four steps apart. **Not focusable.** |
| `ui.month(w, h)` | **a calendar month** | `year`, `month`, `selected`, `today`, `weekdays` (**Monday to Sunday**), `marks`, `color`, `dim`, `scale` | **Focusable**: the arrows walk the days and the centre chooses with `on_pick(self, day)`. Seven columns and **six weeks always**; the chosen day is inverted while the keys are used, today carries a ring. Turns with `time.week`. |
| `ui.dots(w, h)` | **where you are in the pages** | `pages`, `current`, `level`, `background` | It is the same drawing as the foot of a list and of a grid (a ball of 25, rings of 19, a rod): **one drawing, one control**. |
| `ui.view3d(w, h)` | **a model in 3D** | `model`, `rotation` (nine numbers), `zoom`, `camera`, `shift_x`, `shift_y`, `paper`, `ink`, `block`, `edges` | § 7.5. **Not focusable.** |

### 7.2 What is touched

| control | what it is | fields | what it does |
|---|---|---|---|
| `ui.button(w, h)` | **a key** with a word or a mark inside | `background`, `border`, `pressed`, `focused`, `focusable`, `primary`, `title`, `tag`, `color`, `scale`, `framed`, `icon` | A child is put inside with `button:add`. **`framed = false`** leaves it without border or shadow (the page's paper is its face) and **`icon`** puts **a mark of the system** instead of the word: `back`, `close`, `settings`, `reboot`, `poweroff`, `deepsleep`, `home`, `lock`, `bluetooth`, `wifi`, `gps`, `pause`, `play`, `bucket`, `brush`, `trash`, `thumb`, `upgrade`, `plus`, `send`, `mic`, `person`, `phone`, `pencil`, `down`… the whole set is `tools/iconart.py` (docs/30). **Focusable and clickable** (`on_click`). |
| `ui.checkbox(w, h)` | **a switch and its words** | `checked`, `mark` | The capsule is drawn by the system on the left (off: white with the knob on the left; on: black with the knob hollowed on the right) and the words are a child. **A click turns the state** and warns with `on_change`. Focusable. |
| `ui.slider(w, h)` | **a tube with a knob** | `value`, `min`, `max`, `step`, `suffix`, `background`, `border`, `track`, `fill`, `text`, `scale`, `editing` | Focusable: **once entered with the centre the arrows move the number** by `step` and `on_change(self, value)` says so, and at the end the dial comes back. **A finger on the tube puts the number where it has fallen** (0.192.34) — without this a board with one key has no way of moving it. |
| `ui.tabs(w, h)` | **a strip of tabs** | `items` (**eight at most**), `index` (1..n, **0 = none**), `text`, `background`, `scale`, `closeable`, `focus_index` | A tall strip has **several rows**, with a floor of **52 px** per row and the tabs spread in columns. The drawing, the dial stop and the box a tap takes come out of the same grid. `tabs:tap(index)`. |
| `ui.textbox(w, h)` | **one line where you type** | `text`, `cursor` (bytes before the cursor), `caret`, `mask`, `color`, `scale`, `keyboard` (`'alpha'` or `'numeric'`), `readonly`, `framed`, `clear` | Focusable. The block cursor is born off and the system turns it on when the box takes the focus. A tap opens the **keyboard band**; `readonly` reads and never calls it; `clear = true` (the default) draws the cross that empties it. **Since 1.1.81 a finger that drags over the box moves the cursor**, one character every twelve pixels of travel: that is how a sentence longer than the box is read on a board with no keys. **The window of the text is the whole inside the box has** —the frame, the air and the cross take theirs— and the letters go away from the front as the end is typed; **the key paints the cells around the caret until the line is full, and the whole box from the letter that takes the front away**, because from there the whole line slides and a damage of one letter would leave the letters it dropped on the glass (27/12/2026, docs/30, docs/90). |
| `ui.textbox_multiline(w, h)` | **a field of several lines** | `text`, `cursor`, `caret`, `wrap`, `top`, `color`, `scale`, `readonly`, `framed`, `editing` | `box:rows()` says how many rows are seen and `box:lines()` how many the text has. If it does not fit, the right side is a scroll bar that the finger moves **if the app registered the gesture with `on_swipe`**. Return writes a line break; the finger puts the cursor where it touches. |
| `ui.list(w, h)` | **rows in pages, never a scroll** | `items` (strings, or tables with `title`, `detail`, `subtitle`), `row_height` (**56 by default**), `page`, `marked`, `text`, `dim`, `scale`, `separator` | Focusable. **The foot is the system's pager** (37 px + 4 of the rule) and it goes at the bottom of the box, as low as it can be. **A sideways walk over the whole box turns the page** (right = before, left = after) and the dial's arrows do the same with `on_page(self, page)`. An empty list draws its background and nothing else. |
| `ui.list_entry(w, h)` | **a row that the app builds** | `background`, `color`, `marked`, `separator`, `pressed`, `focused` | The row is a frame and the content is a **child**: it is what a list of things that are not a title and a detail wants. Inside a `ui.list`, the rows of the page are the entries and the app places them. |
| `ui.icon_grid(w, h)` | **a grid of cells with pages** | `items` (a word, or `{label, mark}`), `index`, `marked`, `columns` (**0 = the widget decides by the width**), `color`, `dim`, `scale`, `lines` (**1 by default, 0 = the whole text**) | Focusable. **The page follows the cursor**, the arrows walk the cells, the centre and the finger choose with `on_pick(self, index)`. The foot is the system's pager and a sideways walk turns the page. The cursor is written by the system. |
| `ui.grid_entry(w, h)` | **a cell that the app builds** | as `ui.list_entry` without the separator | An icon with its name, a box of two cells, an image… |
| `ui.notification_bar(w, h)` | **the band of the notices** | `items` (a word, or `{title, text}`, **the newest at the end**), `color`, `dim`, `background`, `border`, `scale` | The cards stack upwards with the newest at the bottom, **three at most**; what does not fit is counted with a `+N` and not lost. The cross is `on_close(self, item)`, the card is `on_pick(self, item)`. |
| `ui.selector(w, h)` | **a field that is chosen, not typed** | `label` (the question, in the `dim` tone and small), `items`, `index` (1..n, **0 = none**), `empty` (how "none" is said), `choosing` | Focusable. **The list is not in the widget**: the finger or the centre fire `on_open(self)` and **the app puts a `ui.picker` there**; while it is up `choosing` inverts the arrow's column. |

### 7.3 What picks: the cards of the system

A card is drawn **over the page**: the page behind receives no finger and a tap outside closes it through
`on_cancel`. The card's paper is cleaned by the widget (the pass that leaves every level where it belongs),
no app has to wash the paper first, and **a word of a card is never cut with ellipses**: it goes down one
font step until it fits (docs/93 § 4.1).

| card | what it is | fields | notes |
|---|---|---|---|
| `ui.dialog(w, h)` | **a card and two doors** | `title`, `text` (which **wraps** into lines and is not cut), `note`, `accept`, `cancel`, `emphasis` (**0 none, 1 the cancel, 2 the accept**), `choice` (the door where the dial is), `color`, `dim`, `scale` | The finger chooses the door it touches; the centre presses `on_accept`/`on_cancel`. |
| `ui.menu(w, h)` | **the context menu** | `items` (**twelve at most**: a word, or `{label, tag, hidden, primary}`), `index`, `title`, `color`, `dim`, `scale` | An option the app cannot do now is **hidden** and not shown dead; the `primary` one carries a hairline and the dial's one is a band of ink from end to end. The arrows skip the hidden. `on_pick(self, index)`, `on_cancel`. |
| `ui.menu_bar(w, h)` | **a bar of menus** | `items` (up to five titles, each `{title, items}`), `open` (the unfolded title, or 0), `index`, `bar_height`, `color`, `dim`, `scale` | An entry is a word, `{label, checked, enabled}` or `'-'` for a line. `on_pick(self, title, entry)` and the system folds the menu. |
| `ui.picker(w, h)` | **the drop-down of a field** | `title`, `items`, `index` (1..n, 0 = none), `page` (1..n, 0 = the page of the chosen), `color`, `dim`, `background`, `scale` | The system card of a choice: **the rows of a page with the columns the longest text asks for**, and two keys at the foot that turn the page **only when there is more than one**. A card with few choices puts them in **one column** (a drop-down is a list and not a grid). A row chooses (`on_pick`), a key turns and does not choose. |

### 7.4 What holds others

- **`ui.panel(w, h, flow)`** — **a place and not a drawing**: `'vertical'` (a column), `'horizontal'` (a row) or
  `'overlay'` (all at the same point, the last one in front). `padding` is inside the panel and `gap` is
  between two children. A child is as big as it asked for and, across the flow, as big as the panel. Three
  ways of giving it room: `child.share` (**1 to 100, a percentage of the inside of the box** — what says a VBox
  of two halves or a 25/75 without counting the others), `child.weight` (**0 to 15, what splits the place that
  is left**, the last one taking the remainder) or neither. **The layout is done when the panel is drawn**,
  which is why a turned page or a view of another size places the children again with no line of the app.
- **`ui.row(w, h)`** — a row drawn by the system outside a list: `title`, `detail`, `subtitle`, `text`,
  `dim`, `background`, `scale`, `marked`, `separator`. The detail goes to the right and the name and the size
  never step on each other. **Not focusable** (it is the drawing of a list).
- **`ui.control(w, h)`** — a frame with children and no pixel: a grid, a box, a spacer. It cuts the children
  to its box and, with `focusable = true`, it is a stop of the dial with `on_activate` as a click.

### 7.5 The two widgets that are a whole thing

- **`ui.view3d(w, h)`** — **a model of the disk in 3D**: the page says `model` (a `V3D1` text), `rotation` (the
  nine numbers; the **rows are the images of the model's axes**), `zoom`, `camera`, `shift_x`, `shift_y`,
  `paper`, `ink`, `block` (the sample of the textures, 3 px when still and 6 while it moves), `edges`. The
  kernel projects and samples; **the view keeps nothing of the drawing**: what is on the glass is what its
  fields say. `view:load()` reads the model and keeps it in the memory that is not the heap, `view:forget()`
  lets it go, and `view:draw()` is the same thing as the system asking its `on_draw`. **A face of the format
  is a triangle or a quad** (`kMostCorners` 4): a pentagon goes in as triangles that share one texture. **The
  texture is `ICS1` (two inks) and its `v` goes down** —`texel` is `y = v * h`—, so `v = 0` is the top row:
  written the other way round, a square of pips still reads and a number comes out on its head.
- **`ui.map(w, h)`** — **the map of the system** (1.1.30): the tiles, the zoom, the middle and what is on top
  of them are drawn by `kernel/mapview.cpp`, and the widget keeps nothing of the drawing either. Its fields
  are `lat`, `lon`, `zoom`, `tiles`, `look`, `buttons`, `scale`, `credit`, `credit_text`, `search`, `follow`,
  `results_h`, the two pins and the marks, `way`, `have`, `needed`, and the tiles' queue is its own
  (`map:pump()`). It is a subject of its own: docs/30, § the map.

### 7.6 The keyboard

**`ui.keyboard()` is not a widget**: the band of the software keyboard is the system's and the page only says
where it writes. `kb.target = box` is the text box; `kb:show('alpha'|'numeric')`, `kb:hide()`,
`kb:visible()`, `kb.height()` (the band it takes); `kb.write = false` reads the drawing of the hand and
writes nothing; `kb.learning` and `kb.teach` are the band's training mode; `kb:clear()` throws the stroke
away; `kb.keep` says the band is the page's paper (the focus that goes to a button neither closes it nor
forgets the box) and **since 1.1.80 the page is not paused either while the band is on top**. The keyboard
**draws the system, not the app**.

## 8. The shape of a page

1. **The header is 9 mm**: a `ui.button(84, 84)` with `icon = 'back'` at (16, 12), `ui.focus(back)` and the
   title a `ui.label` at **scale 5** beside it (16 + 84 + 12). The content starts at **104 px**: 12 + 84 + 8
   (docs/93 § 5).
2. **The content is placed in millimetres**: margins of 16 px, a field of **84 px** (9 mm: a `ui.selector`),
   the body is what is left between the content's top and the foot.
3. **The foot says what can be done**: a `ui.label` at scale 4 in ink, 16 px from the bottom —
   `Swipe to roll the die`, `Result: 5. Swipe again`— and never in grey.
4. **A choice among few things is a `ui.selector` and a `ui.picker`**, not four keys in a row (docs/30): the
   dialog is bigger than the screen and the four keys are four doors of 9 mm where one field would do.
5. **A list of things is a `ui.list`** (data rows) or a list of entries (rows that are widgets); **a grid of
   icons is a `ui.icon_grid`**. Both page themselves and both are turned by the finger.
6. **The state is a session** (`sys.session('state', 1024)`) with the shape of the view and nothing else;
   **`kLayout` goes up when a control arrives, is renamed or goes away**, and an old shape is thrown away,
   never migrated (docs/30, § the state session). What is a decision of the person —the die he rolls, the
   theme, a document— goes to `/cfg` or `fs.data`, not to the state.
7. **Every control that is made is released** before the page is built again, or the memory of the page
   stays until the app ends.

## 9. Three tables to decide at a glance

**What to reach for**

| the page wants… | the control |
|---|---|
| to say something | `ui.label` |
| a choice among three or four things | `ui.selector` + `ui.picker` |
| a door that answers | `ui.button` (a word or an `icon`) |
| something on or off | `ui.checkbox` |
| a number within a range | `ui.slider` |
| a text, one line | `ui.textbox` |
| a text, several lines | `ui.textbox_multiline` |
| a list of things to read and press | `ui.list` (data) or `ui.list_entry` (built rows) |
| a grid of icons | `ui.icon_grid` |
| to say yes or no, or ask a question | `ui.dialog` |
| a list of commands | `ui.menu` (a card) or `ui.menu_bar` (a bar) |
| a calendar | `ui.month` |
| some numbers in time | `ui.chart`, `ui.sparkline`, `ui.pie` |
| where you are in the pages | `ui.dots` or the foot of a list |
| a 3D model | `ui.view3d` |
| a map | `ui.map` |

**What is focusable** —the flag is `focusable` of each control, and the default is what its constructor
gives it (`l_ui_*` in `lib/luabind/src/luabind.cpp`):

| it is a stop of the walk | it is not |
|---|---|
| `button`, `checkbox`, `slider`, `tabs`, `textbox`, `textbox_multiline`, `list`, `list_entry`, `grid_entry`, `icon_grid`, `month`, `selector`, `notification_bar`, a card while it is up (`dialog`, `menu`, `picker`, `menu_bar`), and a `ui.control` that says `focusable = true` | `label`, `progress`, `row`, `dots`, `sparkline`, `chart`, `pie`, `view3d`, `map`, `panel`, a `ui.canvas` |

**A control that is `disabled` is not a stop** whatever the table says: it is drawn in its `dim` tone and the
walk, the finger and the keyboard all skip it.

**The traps that have cost the most**

- **A grey word is not a word** (docs/93 § 4). The only grey that is read is the question of a `selector`.
- **A control under 7 mm is not a control**, and one under 5.6 mm (52 px) is not a row of a card.
- **A contact that walks never clicks**, so a gesture over a key does nothing: the page's own gestures are
  read with `touch.gesture()`.
- **A card has to be closed and its page painted again**: the page behind it was not drawn while it was up.
- **`ui.focus` after every rebuild**, and the focus in the `state` session.
- **A `ui.present` says nothing about the panel being free**: a page is shown when `ui.idle()` says so, and a
  refused pass is not lost.
- **A widget that is not released is memory that stays.**

## 10. Where it is written in the code

- `lib/kernel/src/ui.cpp` — every drawing of every widget, the list's pager, the quality of a card, the
  zones of damage, the painters of a canvas.
- `lib/luabind/src/luabind.cpp` — the fields each control accepts (`is_*_field`), the hooks, the focus, the
  touch and the keys; `ui.list` is `l_ui_list` and its fields `is_list_field`.
- `docs/30-lua-api.md` § `ui` — the reference: every control, every field, every version in which it
  changed.
- `docs/93-interface-design.md` — the sizes and the contrast, and the list of what is still wrong.
- `docs/92-ui-of-the-old-project.md` — what was learned from the paper project about the same controls.
