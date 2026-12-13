# 92 · The UI of the old project (a review of `OLD/PaperOS`)

`OLD/PaperOS` is the previous project, archived and out of git. Nothing is compiled or run here:
what has been read is the **code and the headers**, which is where the rules that cost months are
written. This document says **what is there**, **what the new system already has**, **what must not
be carried over** and **what is worth it**, so that the decision is not taken twice.

## 1. What has been looked at

| Place | What it is | Size |
|---|---|---|
| `OLD/PaperOS/src/ui/` | the widgets and the containers | **65 files, 23,037 lines** (14,623 `.cpp` + 8,414 `.h`) |
| `OLD/PaperOS/src/gfx/` | text (UTF-8, clipping, line break), shapes, 4-bit canvas | `text.cpp` 358, `shapes.cpp` 235, `canvas4.cpp` 187 |
| `OLD/PaperOS/src/system/lua_ui.cpp` | the bridge from the UI to Lua | **4,115 lines**, 16 constructors, ~40 methods |
| `OLD/PaperOS/src/input/` | the events: finger, gesture, key | `TouchEvent`/`GestureEvent`/`KeyEvent` |
| `OLD/PaperOS/src/apps/` | the system pages that use them | 13 apps |

The old one has **thirty-one widgets** and, on top, **seven different ways of making a list**
(`paged_list`, `icon_grid` which is its child, `list_box` which draws its own rows, `list_row` which
is a row, `menu` which is a column of buttons, `menu_bar` which is a bar with drop-downs,
`tab_strip` which is a row of buttons, and `option_picker`/`selector` which are the same field seen
in two ways). This duplication is the clearest signal of what must **not** be repeated.

## 2. Widget by widget, and what the new system has

The new one has **five** widgets: `ui.canvas` (a view of its own), `ui.control` (a frame with
children, with no pixels of its own), `ui.label`, `ui.button` and `ui.checkbox`, with focus,
`pressed` and touch carried by the system (`docs/30`). The rest are not there.

| Old widget | Lines | In the new system |
|---|---|---|
| `widget` (the base of all of them) | 598 | **halfway**: the `Canvas` and the `focused`/`pressed`/`focusable` fields of the Lua bridge do half the contract |
| `theme` (colours, spaces, faces) | 199 | **not there**: every call carries its own colours and every canvas its own face |
| `panel` (vertical, horizontal, overlaid; weights and margins) | 806 | **not there** |
| `label` | 282 | `UILabel` ✓ |
| `button` | 650 | `UIButton` ✓ |
| `checkbox` | 369 | `UICheckbox` ✓ (3/11) |
| `progress` | 183 | no |
| `slider` | 567 | no |
| `sparkline` | 300 | no |
| `pie_chart` | 605 | no |
| `month_grid` (calendar) | 837 | no |
| `modal` + `dialog` | 725 | no |
| `option_picker` | 416 | no |
| `file_dialog` | 856 | no |
| `menu` | 631 | no |
| `menu_bar` (bar with drop-downs) | 1,294 | no |
| `tab_strip` (tabs) | 516 | no |
| `list_row` (a row of two columns) | 1,199 | no |
| `list_box` (list that keeps no text) | 603 | no |
| `paged_list` (pages, never scroll) | 1,298 | no |
| `icon_grid` (grid of icons) | 1,733 | no |
| `selector` (a field that is chosen) | 519 | no |
| `page_dots` (the page dots) | 528 | no |
| `title_bar` | 1,876 | **partial**: the new one already draws the 48 rows at the top (hour, title, load), and it belongs to no app |
| `notification_bar` | 396 | no |
| `power_screen` (off, boot) | 1,106 | **partial**: the new one has the boot and the states inside the kernel |
| `text_box` | 795 | no |
| `text_box_multiline` | 1,188 | no |
| `keyboard` | 957 | no |
| `game_pad` | 720 | no |
| `format` ("12 KB", a date) | 190 | no |
| `bar_doors` (the three zones of the bar) | 95 | no |

## 3. The e-ink rules the old one learned

These nine are the ones that cost months and cannot be deduced by looking at the new code:

1. **Nothing that flickers reaches the screen.** `gc16` and `init` are forbidden in the widgets and
   `withoutFlicker()` is the only door that converts them back (`src/core/update_mode.h:185`).
2. **Clearing is `gld16`, not `gc16`**: sixteen greys, 450 ms, no flash, and the price is written
   down (0.6 of ghosting per row instead of 0) (`src/core/update_mode.h:118`).
3. **The waveform family is remembered per row and is one-way**: `clampFamily()` never serves a
   pattern to a flat row, `recordFamily()` only writes it from an image and `splitOnFamily()` cuts a
   band of damage so that one pass is not made of two families
   (`src/system/display_manager.cpp:1258`, `:1335`, `:1382`). **This is what cured the "IT FLICKERS
   EVERY OTHER TIME" and not any drawing mode.**
4. **Everything that can be touched is binary** (black and white, no greys), and the selected
   element is **inverted**, not greyed: a grey forces the expensive waveform (`src/ui/theme.h:19-52`).
5. **Every widget declares the quality it wants** (`paintKind`, `paintMode`, `paintLatency`), and the
   system may exceed it but not lower it. The two cases that show it are the grid of icons (icons of
   sixteen greys → `TextContent`, `icon_grid.h:280`) and the page dots (they ask for `du` by name
   because they want the clean erase, `page_dots.h:190`).
6. **Damage is declared, not repainted**: only the caret's cell blinks (`text_box.cpp:308`), a
   calendar selection touches **two cells** (`month_grid.cpp:390`), the top bar sends **one** of the
   three ink bands (`title_bar.cpp:757`), and a child that has moved is a rectangle that the
   container accumulates (`panel.cpp:221`).
7. **A widget that is not drawn has no pixels and cannot mark damage**, and hiding is a screen
   change that only the thing that hides can declare (`widget.cpp:45`).
8. **Latency is a second axis**: a press and a typed key are `Immediate`, a page change may be
   `Relaxed` (`button.cpp:172`, `text_box.cpp:343`).
9. **Ink does not scroll** (pages are made) and **the finger is not followed**: 260 ms cannot go
   behind a finger, and that is why the gesture is a page change (`paged_list.h:1-40`).

## 4. Twelve traps that are already paid for

They are all real bugs, with the line where they were solved:

| # | The trap | Where |
|---|---|---|
| 1 | **The geometry is computed once and serves for drawing, for the finger and for knowing what is decoration**; two computations are an invisible button | `title_bar.h:150-200`, `keyboard.cpp:389` |
| 2 | **The `Up` only counts if the finger is still inside and has not moved beyond the threshold**, or a page-turn gesture presses what is underneath | `button.cpp:325` |
| 3 | **Three signals that must not be mixed**: focus (inverted), finger (`pressed`), long press (undo) | `button.cpp:378` |
| 4 | **Rows per page accumulating real heights**, not `height / row_height`: the division leaves the focus on a row that is not drawn | `paged_list.cpp:282`, `:795` |
| 5 | **The text that does not fit is clipped with dots and at a whole code point**, not at a byte: a span of UTF-8 is an invented letter | `gfx/text.cpp:315` |
| 6 | **A text field is a window that drops the first characters**, and the caret is measured with **the same** function that draws it | `text_box.cpp:248`, `:272` |
| 7 | **A copied text, not a pointer**: the `snprintf` next to it reused the address and the label was never invalidated ("it only shows up after a clean") | `label.cpp:48` |
| 8 | **Heights that depend on the width** (`heightForWidth`), and the container that hands out space must know what is rigid and what is elastic or the rows overlap | `list_row.cpp:481`, `panel.cpp:248` |
| 9 | **The live focus is validated at every key**: a hidden or disabled widget lets go of the focus, or `centre` activates the invisible one | `panel.cpp:587` |
| 10 | **The order is read the action → close → execute**: that way an action can restart the board with no dialogue on top | `modal.h:44` |
| 11 | **`setIndex` cannot call the `on_change`**: the code that moves a value is not a finger, and that is why there are two doors | `tab_strip.h:44` |
| 12 | **What a widget draws and what the finger finds must come from the same table of rows** (keyboards of weighted rows) | `keyboard.cpp:389`, `:419` |

## 5. What must **not** be carried over

- **The memory model.** The old one sizes by hand: `Panel::MaxChildren = 24`, `ListBox::MaxItems = 8`,
  `PieChart::MaxSlices = 4`, `Menu::MaxItems = 6`, and a `LuaWidgets` with a ceiling measured in the
  header (`lua_ui.h:320`: "14,880 B out of 14,900"). It is a solution for a firmware that is the only
  thing that draws. In the new one, an app is Lua and the widget that has no view costs **0 pixels**:
  the ceiling must be the app's budget (`docs/75`), not a table of capacities.
- **The 4,115 lines of `lua_ui.cpp` and the 16 constructors.** The new bridge is a table of methods
  per object and that is it; a registry of "widget types" with a numeric index is what the old one
  had to do in order not to pay for pointers.
- **The seven lists.** If one is carried over, **one** is carried over: pages with accumulated
  heights, rows drawn by a single function, and the concept of "grid" as a case of the same thing.
- **The comments in Catalan** inside the code: the code of this repository is in English (law of the
  `README`). The old one is full of them; whatever is reused must be translated at the moment of
  copying it.

## 6. What is worth it, in order

Ordered by what it would cost to find it again: the first is the one that is most expensive to
discover alone.

| # | What | Where it is | Why |
|---|---|---|---|
| 1 | **A container with layout and focus** (flow, weights, margins, dirty layout upwards, validated focus, `revealFocused`) | `panel.cpp:221`, `:433`, `:587` | it is the difference between "the order of the calls matters" and "a page is a declaration"; today the new one has none |
| 2 | **The damage of those that disappear** | `widget.cpp:45` | the new one has `pending_release` for the exit of an app, not for hiding a widget |
| 3 | **The waveform family memory per row** | `display_manager.cpp:1258`, `:1335` | invisible in the tests, only measurable on the board, and it is the defect that was reported most often |
| 4 | **Pages with accumulated heights and `revealFocused`** | `paged_list.cpp:282`, `:795` | the bug of one is a focus on a row that nobody draws |
| 5 | **A single painter of rows with clipping in dots** | `list_row.cpp:531`, `gfx/text.cpp:315` | two painters of the same list always diverge |
| 6 | **The three signals of the button and the finger threshold** | `button.cpp:325`, `:172` | every naive implementation makes a gesture press what is underneath |
| 7 | **"Binary in all states" as a drawing contract** | `theme.h:19-52`, `checkbox.h:1-20` | it is what allows the return to be the cheap waveform |
| 8 | **The window of the text field and the caret measured the same way** | `text_box.cpp:248`, `:272`, `:308` | a caret that does not match the letter is a broken app |
| 9 | **The minimal damage of a step-by-step selection** | `month_grid.cpp:390` | the clearest example of "two cells, not the screen" |
| 10 | **The keyboard that finds the keys by calling the function that draws them** | `keyboard.cpp:389` | weighted grids are exactly where a division leaves a dead key |

## 7. The decision this asks for

The new one **has no `require`** (docs/20): an app is a single file, and two apps that want the same
code duplicate it. Therefore **a shared set of widgets cannot live in Lua**: either it is in the
kernel (C++, like the old one) or it does not exist. And the kernel has a flash and RAM budget for
all the boards (`docs/75`), not per app.

From that comes the rule that is proposed, and that must be decided:

- **in the kernel** goes what **everybody** needs and cannot be duplicated well: the container with
  layout and focus (§6.1), the painter of rows with clipping (§6.5), and the damage and waveform
  rules (§6.2, §6.3). They are the pieces an app cannot write for itself correctly.
- **in the app** goes what is its own drawing: a calendar, a chart, a game pad, a dialogue. With
  `ui.control` and `ui.canvas`, an app can already do it, and the old one proves that it is done
  (the `Agenda` was a script on top of `month_grid`).
- **nothing is put in** as a collection of widgets "because they were there": every widget of the
  kernel is paid for on every board and in every build, and the old one took months to empty out the
  ones that did nothing.

## 8. The fonts, and why they cannot be copied

The old faces are **bitmap, 1 bit per pixel, proportional** (a `GlyphInfo` per code with its
advance) and carry **216 glyphs** —ASCII, Latin-1 and the accents that are missing—, generated with
`OLD/PaperOS/tools/fontgen.py` from DejaVu:

| face | file | size | line height | bits |
|---|---|---|---|---|
| `ui16` | `DejaVuSans.ttf` | 15 px | 18 px | — |
| `ui24b` | `DejaVuSans-Bold.ttf` | 24 px | 29 px | — |
| `ui28b` | `DejaVuSans-Bold.ttf` | 28 px | 33 px | — |
| `ui36b` | `DejaVuSans-Bold.ttf` | 36 px | 43 px | **15,878 B** |
| `ui48b` | `DejaVuSans-Bold.ttf` | 48 px | 57 px | — |
| `ui70b` | `DejaVuSans-Bold.ttf` | 70 px | 82 px | — |

**They cannot be copied as they are**, and the numbers are the reason:

- An `.lfont` of this system is **fixed-pitch**, with a cell of at most **16 × 16** and **96 codes**
  (`0x20`–`0x7F`, `lib/kernel/include/kernel/font.h:44-52`). A face of 36 px asks for a cell of about
  25 × 43 and carries 216 codes: it does not fit by a long way, and the reader would refuse it.
- An `.lfont` is **text** (`#` and `.`): at 36 px that would be about 184,000 letters on disk,
  against the **15,878 B** that the same size takes in a binary table inside the firmware.

**The path that does exist is the `.ttf`**, and it is the same typeface: the kernel's outline reader
is **proportional like the old faces** (advance per glyph, not a fixed cell), it draws at any size
(`scale` is the size in eighths: **3 = 24 px, 4 = 32, 5 = 40, 6 = 48, 9 = 72**), and DejaVu Sans Bold
clipped to printable ASCII was **8,548 B** —today **9,416 B**, which bring the signs of a key and the
arrows (§34)—, half of the 15,878 B of a single old size, and it serves for all of them—. That is why
the integration has been to bring the DejaVu faces to `/fonts` as a single copy for all the apps, and
not to translate `font_*.h` (3/11, 0.68.0; docs/30, docs/70).

What **is** worth inheriting from the old one is the rule of size, not the number: the face of the main
text is chosen with the calculation of "how many characters fit" and not by taste. In the old one it was
**20 characters inside the 516 usable px** and the result was 43 px of line height
(`OLD/PaperOS/src/gfx/fonts/fonts.h:23-53`). Here the same calculation is done with `font:text_width`
on the face of `/fonts` at whatever size is to be tried, and there is no size fixed in the kernel: **the
app chooses**. `tools/ttf_to_lfont.py` is still the tool for a bitmap face of 16 px or less that an app
wants to carry inside.

## 9. What is not measured

- The old one **is not built** here: there is no build or test of it, and everything this document
  says comes from reading code and headers, with the line numbers cited.
- Of the new one, nothing has been run to do this review: neither `pio run`, nor the tests.

## 10. How to adapt the widgets

**The rule was fixed by the owner on 3/11 and it governs all of the following**: *"every widget is
drawn by the system; Lua apps have either the UI widgets or the canvas with primitives. No UI widget
is drawn in Lua."* That is, an app has **two tools and that is it**: the kernel's widgets (which the
kernel draws) and its canvas with primitives, for what is its own **content** —a game, a drawing, an
image, a chart made to measure—. What is a widget —a row, a menu, a dialogue, a calendar— goes in the
kernel.

From that come three rules for deciding what is carried over and in what order:

1. **In the kernel goes every widget**, and inside the kernel first what models input (a finger
   threshold, a key that enters and leaves a submode, a focus that must be validated) and what
   decides **which damage** is declared. The error of these two things is not seen when it happens: a
   ghost is seen three screens further on (docs/92 §3, §4).
2. **In the app goes its content, and with primitives**: a game, a drawing, an image, a chart made to
   measure on `ui.canvas`. What an app **never does** is draw a widget: if it wants one, it asks the
   kernel for it (docs/30).
3. **Nothing is put in "because it was there"**: every widget of the kernel is paid for on every board
   and in every build, and the old one took months to empty out the ones that did nothing.

Translation, widget by widget, with what really changes:

| From the old one | To the new one | What changes |
|---|---|---|
| `Panel` (flow, weights, margins, focus, `revealFocused`) | **`ui.panel(w, h, 'vertical'\|'horizontal'\|'overlay')`** in the kernel, with `add`, `padding`, `gap`, `weight` and the focus traversing the children in order | the panel computes the place and not the app; `revealFocused` only makes sense once there are pages |
| `Button`, `Checkbox`, `Label` | **they are already there** (`ui.button`, `ui.checkbox`, `ui.label`) | the old `paintKind`/`paintLatency` is here the `mode` of each drawing; `focused`/`pressed` are carried by the system and not by the widget |
| `Slider` | **done** (0.69.0, `ui.slider`): the arrows move the number while it has the focus and at the end of the traversal the key returns to the dial | the old one had to add the submode because a page with a slider was a dead end (`slider.h:28`); here the number belongs to the widget and the system moves it |
| `PagedList` + `ListRow` (`paintListRow`) | **the row is already there** (0.69.0, `ui.row`: title, detail on the right, subtitle, separator and an inverted mark); **the list is missing**: pages with accumulated heights and arrows | the old one had seven lists; here there must be one |
| `TextBox`, `TextBoxMultiline`, `Keyboard` | **in the kernel**: the field, the caret and the keyboard are widgets and they are drawn by the system, like all the others | the old one had them in the kernel because the pointer of a field did not fit in the budget; `edit` and `hexedit` are apps that read the console keyboard in the meantime |
| `Menu`, `MenuBar`, `TabStrip`, `PageDots` | **in the kernel**, as widgets: they are drawing and focus order, and both things belong to the system | none of them is something an app has to draw |
| `Dialog`, `OptionPicker`, `FileDialog` | **in the kernel**, with the old rule: read the action → close → execute (`modal.h:44`) | they are windows on top of the page and the page belongs to the system |
| `Progress` | **done** (0.69.0, `ui.progress`): track and the part done, with −1 = "I don't know yet" | `Sparkline`, `PieChart` and `MonthGrid` follow the same path, in the kernel |
| `TitleBar`, `NotificationBar`, `PowerScreen` | **in the kernel, and half of it is already there**: the 48-row bar belongs to the system | what is missing is what the old one learned there: `bandOf` (only the band that changes) and the touch zones computed once |
| waveform rules (§3) | **in the kernel**: the family memory per row and the minimal damage | it is what cannot be done from an app |

**The order, and why.** First the `panel`, because without it every app places children by hand and
whatever is learned later has to be redone; then the row painter and the list, which is what repeats
the most; then the `slider`; and at the end the caret of the text. The damage and waveform rules (§3)
go **before any of this**, because they are what say whether a new widget can declare its damage or
has to ask for it.

**The three decisions to take before writing code**, and the one I would take:

1. **Who owns the layout**: the kernel's `panel` (proposed) or a collection of rules in each app. → In
   the kernel, because of rule 1 above.
2. **Whether the system focus has to go down inside a panel** or whether a panel is one more stop of
   the traversal. → That it goes down: the old one had it that way (`collectFocusable`) and a page
   with two columns without that is a traversal that skips rows.
3. **Who says the drawing quality**: the drawing call (as today) or the widget. → The call, and the
   widget only chooses it in a single place; the old one had to declare it per widget because the
   system decided the order of the passes, and here `present` already groups what is of the same
   quality.

### What is already there, with the owner's rule

| Done | Version | Test that measures the consequence |
|---|---|---|
| `ui.label`, `ui.button`, `ui.checkbox` | 0.5x–0.67 | `test_ui`, `test_apps` |
| **`ui.progress`** — track and the part done, −1 = "I don't know yet" | **0.69.0** | `test_a_progress_bar_fills_a_prefix_of_its_track` |
| **`ui.slider`** — the number that the arrows move, with `on_change` | **0.69.0** | `test_a_slider_puts_the_knob_where_the_value_says`, `test_the_dial_moves_the_value_of_a_slider` |
| **`ui.row`** — title, detail on the right, subtitle, separator, inverted mark | **0.69.0** | `test_a_row_puts_its_detail_on_the_right_and_inverts_when_it_is_marked` |
| **`ui.panel`** — column, row or overlaid, with `padding`, `gap` and `weight` per child | **0.70.0** | `test_a_panel_stacks_its_children_in_a_column`, `test_a_row_panel_splits_the_width_and_stretches_the_height`, `test_a_panel_arranges_the_page_and_the_dial_changes_the_tab` |
| **`ui.tabs`** — equal columns and the chosen one with no line underneath | **0.70.0** | `test_a_strip_of_tabs_has_no_line_under_the_chosen_one` |
| **`ui.dots`** — the page you are on, and nothing if there is only one | **0.70.0** | `test_the_dots_of_a_page_draw_nothing_when_there_is_one_page` |
| **`ui.list`** — rows in pages, the foot `2 / 4` and `on_page` with the dial | **0.71.0** | `test_a_list_measures_its_pages_with_one_arithmetic`, `test_a_list_draws_one_page_and_says_which_one_it_is`, `test_a_list_turns_its_page_with_the_dial`, `test_a_dial_step_past_the_last_row_of_a_page_turns_it`, `test_a_finger_that_walks_sideways_over_a_list_turns_the_page` |
| **`ui.textbox`** — the window of the text and the caret, which is the cell of the letter turned round (inverted) and blinks on its own | **0.72.0, 0.179.37** | `test_a_textbox_keeps_the_caret_on_the_glass` |
| **the system keyboard** — a band of its own, a dial that walks the keys, and the field written before `on_change` | **0.72.0** | `test_the_keyboard_types_into_the_box_it_was_given` |
| **the keyboard, drawn** (0.83.0) — a staggered QWERTY of lower case with upper case, space bar, icons (← ↵ ⇧) instead of words, no button, four rows in both sets and the band clean with `gl16` | **0.83.0** | `test_the_keyboard_is_a_qwerty_the_finger_and_the_glass_agree_on` |
| **the keyboard that does not flicker** (0.83.1) — it is drawn on the canvas at every present and only what has changed goes to the screen: two cells when the dial walks, the band when the set changes, nothing when a letter is typed | **0.83.1** | the same, with the counter of screen drawings |
| **the view the keyboard does not step on** (0.84.0) — `ui.caps().height` drops to 656 with the band (736 up to 0.106.0, with keys of 44) and returns to 912 when it leaves, the app receives `on_resize`, and `cv:resize` lets a panel take the new size | **0.84.0** | `test_the_keyboard_takes_its_band_out_of_the_view_the_app_is_given` |
| **the text box, clean** (0.84.1) — the text of the window accumulated between drawings (a static buffer that was not cleared), the caret at zero was drawn at the end of the row, and the apps present the change with `gl16` | **0.84.1** | `test_a_box_paints_its_text_and_not_the_one_before_it`, `test_the_caret_of_a_box_of_lines_is_at_the_cursor_and_not_at_the_end_of_the_row` |
| **the keyboard, drawn for real** (0.85.0, and two levels since 0.179.36) — DejaVu Sans Bold from `/fonts` at double size, the letter decided by four samples and painted in **black and white**, `MAY` as caps lock, and the band that is repainted only when it itself changes or when the page steps on it | **0.85.0** | `test_the_keyboard_is_a_qwerty_the_finger_and_the_glass_agree_on` |
| **the dial of the window, drawn** (0.85.1) — arrow up, filled circle and arrow down as one-pixel runs (`gui_key_icon`) instead of the words, buttons of 40 × 40 with 6 of gap, and a one-key board that keeps the word | **0.85.1** | `test_the_keys_of_the_window_are_the_dial_of_the_board` |
| **the caret where the finger touches** (0.85.2) — the row by the `y` and the letter by the `x`, an empty row is a row, a row that is not there is the end of the text, and the system presents with `gld16` the caret it has moved | **0.85.2** | `test_a_box_of_lines_keeps_the_caret_on_the_glass` |
| **the bar, in three boxes** (0.85.2, and with no `gc16` since 0.179.40) — the hour, the title and the load, each one clean and drawn on its own with `gld16`, and the whole strip —boot, return from a page, image that rinses the screen— also at `gld16`: the drawing is two-level and the rinse lands on the level | **0.85.2** | `test_a_new_title_repaints_the_bar`, `test_a_new_minute_repaints_the_hour_and_not_the_strip`, `test_the_strip_of_the_bar_is_two_tones` |
| **`ui.dialog`** — card, message that wraps, two doors and the finger that picks the right one | **0.73.0** | `test_a_dialog_wraps_its_message_and_has_two_doors`, `test_a_dialog_answers_with_the_door_the_dial_is_on` |
| **`ui.sparkline`** — one bar per sample, scale from the peak of the window and the second series empty | **0.74.0** | `test_a_sparkline_scales_to_the_peak_of_its_window` |
| **`ui.pie`** — four slices, angles from a table of directions and shades that the widget walks | **0.74.0** | `test_a_pie_is_two_halves_when_the_slices_are_equal` |
| **`ui.month`** — seven columns, six weeks always, and the rule of leap years a single time in the kernel | **0.75.0** | `test_a_calendar_puts_the_first_day_where_the_weekday_says`, `test/test_calendar` |
| **`ui.menu`** — one option per box, none under 52 px, the hidden one takes no room and the dial skips it | **0.76.0** | `test_a_menu_hides_the_options_the_app_cannot_do`, `test_a_menu_skips_the_option_the_app_hid` |
| **`ui.menu_bar`** — a row of words and the menu that hangs from the opened one; the line is not a row and the entry in the `dim` tone does not respond | **0.77.0** | `test_a_bar_of_menus_hangs_the_menu_under_its_word`, `test_a_menu_bar_answers_with_the_title_and_the_entry` |
| **`ui.textbox_multiline`** — the window that follows the caret, `wrap` as a way of drawing, and the return key that writes a break | **0.78.0** | `test_a_box_of_lines_keeps_the_caret_on_the_glass`, `test_a_box_of_lines_types_and_the_enter_writes_a_break` |
| **`ui.selector`** — the question in the `dim` tone and the answer in ink, the door is the column of the arrow and the app puts up the list | **0.79.0** | `test_a_selector_is_a_field_with_a_door_on_its_right`, `test_a_selector_opens_the_list_the_app_puts_up` |
| **`ui.notification_bar`** — cards from one end to the other, the newest at the bottom, the `+N` of those waiting and the cross that dismisses | **0.80.0** | `test_a_band_of_notifications_puts_the_newest_at_the_bottom`, `test_the_cross_of_a_notice_dismisses_the_newest` |
| **`ui.icon_grid`** — an icon with the name below, the page follows the cursor and the name is not inverted with the cell | **0.81.0** | `test_a_grid_puts_the_page_where_the_cursor_is`, `test_a_grid_walks_its_cells_and_pages_itself`, `test_a_ring_of_a_grid_damages_the_cells_it_crosses`, `test_the_cursor_of_a_grid_follows_the_ring_without_the_app`, `test_a_finger_that_walks_sideways_over_a_grid_turns_the_page` |
| example pages with them | **0.69.0–0.74.0** | the ones that were there (widgets, typing, dialogue, trend) **are no longer on disk**; today each widget is tested with a case of `test_ui` and the apps of the repository use them |

**The widgets of the old one are all carried over.** The last one left is `icon_grid` (0.81.0). What
will **not** be a widget is `format`: it is a table of texts and numbers for the console and the app
already has `string.format` in Lua. And the old `option_picker` —the card that showed many options in
columns— is a job that **`ui.menu`** (twelve options in up to four columns) and **`ui.list`**
(paginated rows with no limit) already do, and no new one is needed. They remain halfway, and they do
not belong to this thread: `title_bar` (touch zones and `bandOf`), `power_screen` (the switch-off
page) and `paged_list` (a container with pages for children that are not rows of data; the
pagination of data is already inside `ui.list`).
### The **drawing**, widget by widget

**Having the widget is not having its drawing**, and that is what made the owner stop it on 5/11 with the board in
his hand: *"no widget looks alike, not even close… I WANT AN EXACT COPY OF THE BUTTONS, THE KEYBOARD, THE CONTEXT
MENU WITH THE SAME FONT AND EVERYTHING THE SAME, I WANT YOU NOT TO INVENT, LOOK AT THE CODE OF THE ORIGINAL WIDGETS
ONE BY ONE AND ADAPT THEM ONE BY ONE"*. The table below is that work, and every row is a reading of the old code and
its adapted drawing.

| Widget | State | Numbers that have been carried over |
|---|---|---|
| **`ui.button`** | **carried over** (0.97.0) | box of the colour of the shadow + face raised **4 px** from the background (never more than a third of the height), what is left visible below is the shadow; radius **14** (the theme's 10 plus 4) with the ceiling of a third of the small side; **no bevel**; the chosen one goes **inverted** (face in ink, word in paper) because focus and finger are the same signal; the border goes **on the face and not on the box**, of 1 px and of **3** on the primary, and only when the button is not chosen; `padX` **16**, label with radius 4, `padX` 6, `padY` 2, gap 8 and the word centred in what is left to the right |
| **the keyboard** | **carried over** (0.97.0) | the margins of the grid: **12 px** on the left, on the right and at the bottom; a key that is not the chosen one is **one pixel of ink on its left border** and not a box; the chosen one is **the whole cell in ink**; the rows, separated by a line as wide as the keys; **2 px** of ink at the top of the band; the space bar says its word |
| **`ui.menu`** | **carried over** (0.97.0, the row redone in 0.177.0) | the old card: paper with **three rings** of 1 px, **15** of inner margin and **10** between the title and the options. **The row is a line of words and not a key** (0.177.0, the context menu of `MenuBar::draw()`): the word on the paper, the dial one **a band of ink from end to end with the word turned round**, the label on the right in the loose ink, and the primary one with a 1 px rule |
| **`ui.menu_bar`** | **carried over** (0.97.0) | the opened one is the same card of three rings and the dial entry goes inverted (whole row in ink, word in paper) |
| **`ui.row`** | pending | |
| **`ui.list`** | pending | |
| **`ui.tabs`** | **carried over** (0.97.0) | the tab you are on is a **bookmark**: 2 px on the left, on top and on the right and **not at the bottom**, and the others carry the line below; no underline at all |
| **`ui.checkbox`** | **carried over** (0.97.0), **simplified** (0.102.1) and **turned into a switch** (0.189.90) | **the clipart capsule**: `U+F204 TOGGLE OFF` —full of white with the ink button on the left— and `U+F205 TOGGLE ON` —all in ink with the button punched on the right—, rasterised by `tools/make_toggle_mark.py`; the focus is **the outer ring**. The path: the paper project had one of radius 5 and a V tick, the owner wanted it schematic —*"a square and an X inside if it is on, or nothing if it is not"*— and later said it was **too basic** and that he wanted it as a capsule —*"instead of a classic checkbox I want one in the shape of a capsule, one band empty and the other black"*— |
| **`ui.slider`** | **carried over** (0.97.0) | the tube is paper with a 1 px border, the part done is **ink**, and the knob is a **circle of the widget's height** (ink with a dot of paper when it has the focus); no frame around it |
| **`ui.progress`** | **carried over** (0.97.0) | the part done carries a **ring of ink** on top of the light tone, which is what says how far the bar has got |
| **`ui.textbox`**, **`ui.textbox_multiline`** | pending | |
| **`ui.dialog`** | **carried over** (0.97.0) | the card of three rings and **the two doors are buttons** (the dial one inverted, the emphasis with the border of three) |
| **`ui.selector`** | pending | |
| **`ui.notification_bar`** | pending | |
| **`ui.icon_grid`** | pending | |
| **`ui.month`**, **`ui.sparkline`**, **`ui.pie`** | pending | |
| **the font sizes** | **carried over** (0.97.2) | a step of `scale` is **9 px of body** and **11 px of line** (`kOutlineBody`/`kOutlineLine`): `scale` 4 = **36 px of body and 44 of line**, which is the old `ui36b` (36/43); `scale` 3 = 27, its dense text is 24; `scale` 5 = 45, its title is 48. And the **bar** at three steps: line of **33 px**, its `fontSmall` |
| **the theme** (radius 10, paddings 6/12/18, gap 10) | pending | |
| **the bar** | pending | the line is 33 px in the old one; here it is 32 inside 48 rows |

**And two things that are not a widget and go with this**: the **font** is already the old one's since 0.96.0
(`/fonts/dejavusans-bold.ttf`), and what is missing is the **size**: the step of an outline face is 8 px of body and
the old one writes with a line of 43 px, which is 32 px of body. Until the theme of the numbers is there, a widget
carried over has the exact shape and the font smaller than the original.

## 11. The default appearance, and the apps that depart from it with a reason

**The owner's rule (7/11):** *"I want the whole system to use the same typeface and the same aesthetics for the
widgets. The apps must all follow the system's aesthetics, and that is achieved with the default values of font,
size and colours. If an app decides to change it, it must have a reason."* So **the Lua bridge is where the
appearance lives**: a widget that an app does not configure must come out like all the rest of the screen.

**The default values, widget by widget** (`lib/luabind/src/luabind.cpp`, 0.97.3):

| Widget | default `scale` | Why |
|---|---|---|
| `label`, `button`, `slider`, `row`, `list`, `month`, `dialog`, `menu`, `textbox`, `textbox_multiline`, `selector`, `notification_bar`, `icon_grid` | **4** | a body of **36 px** and a line of 44, which is the text of the paper project (its `ui36b`) |
| `tabs`, `menu_bar` | **3** | a strip of words, which is the dense size of the paper project (its `fontSmall`, line of 33) |

And the colours, the ones of the theme: `background` **15**, `border`/`color`/`text`/`mark` **0**, `dim` **8** and
`fill`/`track` from what the drawing of each widget says (the light tone **10** in the part done of a bar and paper in
the track of the slider).

**What has been removed from the apps (12 files, 27 lines):** all the lines that only repeated the default —
`.scale = 2` (twenty-one), `.scale = 3` (five), `.scale = 1` (one) and the colours equal to the theme— from
`checkbox`, `controls`, `dialog`, `editor`, `form`, `grid`, `images`, `menu`, `menubar`, `notes`, `trend` and
`typing`. And the heights of their labels, which were made for a text of half the size: they go to **46** (one line
of the system), the list row of `controls` to **68** (44 of line and 12 of air) and the status and the note of the
editor to **46** each.

**The three apps that do say a size, and why:**

| App | What it says | Reason |
|---|---|---|
| `showcase` | `body_scale = 4`, `small_scale = 3`, `title_scale = 5` | **it is the catalogue of the three sizes**: its job is to show them |
| `buttons` | `spec.scale` per button | **it is the page of the buttons of each size**, and the title of a big button goes at 3 |
| `label` | `spec.scale or 1` | **it is the page of the labels of each size** |

And the tone `8` of a secondary word (`answer.color = 8` in `dialog`, `menu`, `form`, `grid`, `menubar`, `typing`)
**is not an exception**: it is the theme's `dim`, which is the only tone a text colour can say when the word is not the
one that counts.

**How it is checked that it still holds**: `run` of each app in the emulator and an image with `--dump` (docs/85)
looked at beside the old screenshots. The twelve apps above have been run that way, and the ones that had a button or
a list with the old size have been fixed by looking at them: the button of the dialogue, which said "Delete e…", and
the rows of `controls`, which stepped on each other.

## 12. The system draws the ring and the press (0.98.0)

**The turn of the dial belongs to the system and its drawing too.** `ui_button_event` keeps the key before the app
knows anything about it: it moves the ring from one widget to another, or lowers the button it is on, and it does so
in the tree of widgets, which is something the screen does not see until somebody asks for a `ui.present`. An app
that waits inside a `sys.delay` asks for none, and the result with the board in his hand is *"the Showcase app does
not respond to the user"*.

**What had been measured before touching anything** (emulator, `use_board("m5stack-paper")`, a demonstration page and
six keys in a row): the turn **was there** —`count 3` on the page, the ring went from the strip to the button and to
the tick box, and the centre reached `ui_activate`— and **not a pixel was drawn**, because the present of the page had
happened a while before. Three attempts before getting it right, and all three are the same lesson: `present` alone
does not draw the widgets that owe a drawing (the `draw` of the tree does that, which is what `ui.present` calls
before), and the guard I invented with `damage()` was empty because the damage is counted inside the present and not
before.

**What is done now**, on the same path as the app:

| Moment | What is drawn |
|---|---|
| the dial moves (`ui_button_event`, the turn) | the widget that leaves the ring and the one that takes it |
| `ui.focus(control)` | the ring, without waiting for the present of the page |
| the centre presses (`ui_activate`) | the button lowered, and the button raised when the callback returns |

**And what is not the system's**: what the press *does*. A widget with no `on_click` is pressed and says nothing, and
that is a mute app. The sample app gives an `on_click` to every widget it puts on the dial and writes on the bottom
line what has been pressed; the two new tests measure it (the screen moves when the dial moves, and the centre reaches
the `on_click`), and both go red when the line they test is removed.

## 13. One stop per tab (0.99.0)

**The strip of tabs was a single stop of the dial**, and that made it a trap: the arrows reached it and it consumed
them by changing the tab, the page below was built again, and the turn started again at the strip. On 7/11, with the
board in his hand, the owner said it like this: *"I can't press anything, and the physical buttons only move me
through the tabs"*.

**The paper project does not do it that way.** `tab_strip.h` says it in the header: *"The tabs ARE `Button`s and the
strip hands them to the navigator as focusable: the arrows walk into the strip and from one tab to the next, and the
centre key chooses the one that has the focus. The strip itself never takes a key."* And `TabStrip::draw()` paints the
tab that will respond **inverted** (`lit = enabled() && (focused() || isPressed())`), with the face in ink, the word in
paper and the border and the line turned round.

**What has been done, one by one:**

| Piece | What it does now |
|---|---|
| the traversal (`ui_walk_targets`) | a strip of `n` tabs gives **`n` stops**, one per column, with the same widget and an `item` that says which one it is |
| the focus (`ui_apply_focus`) | it writes `focus_index` in the widget and `g_ui_focus_item` in the turn; a widget that takes the dial on its own sets the item to zero |
| the arrows (`ui_step_value`) | the strip **is no longer there**: it swallows no key and the turn continues inwards or outwards |
| the centre (`ui_activate`) | it puts `index` in the tab of the ring and the app hears it in `on_change(self, index)` |
| the drawing (`tabs_draw`) | the tab with `lit` goes inverted; the rest, as always |
| the finger | the touch also stores which tab it has touched, or a touch on the strip would have chosen the first one |

**The catalogue app no longer calls `ui.focus`**: the dial stays on the strip, which is where the person left it, and
the page is built below. The call still exists for the pages that are rebuilt for another reason.

**Measured**: 148 native cases green, with two new tests —`test_each_tab_of_a_strip_is_a_stop_of_the_dial` (one arrow
moves the ring inside the strip and chooses nothing, three arrows take it out of the strip and it falls on the button
below, the centre presses the button, and going back leaves it on the last tab) and the reading of the inversion
**pixel by pixel** of the surface (`level_at(24, 88)` and `level_at(124, 88)`)—. Breaking `ui_tabs_items` so that it
returns zero (the strip of a single stop) turns two tests red; breaking the `lit` of the painter, the one of the
inversion.

## 14. The states of a widget: selected and disabled (0.100.0)

**Up to 0.99.0 a widget could not be disabled.** The only thing that resembled it was `focusable = false`, which took
it out of the dial and the finger but **changed not a pixel**: the widget still looked like a widget that responds.
And the sentence that justified it —*"this screen has two tones and there is no way of drawing a disabled row that can
be told apart from an active one"*— came from the old project: this screen has **sixteen levels** and uses the `dim`
tone (8) for the secondary words of half a dozen widgets since 0.97.3. What already existed was in the **menu bar**,
where an entry with `enabled = false` is drawn with `dim` and the turn skips it (`ui.cpp:4522` and `luabind.cpp:9083`).

**What has been done**, and why each piece is where it is:

| Piece | What it does |
|---|---|
| `disabled` (a field of all the widgets) | the state; `false` by default, without having to declare it |
| the tone (`ui_disabled_ink` / `ink_or_dim`) | the ink of the widget falls to its `dim`; **the paper and the track of a slider are not touched**, and the ring is not drawn |
| `ui_target_is_focusable` | it refuses it, and it is the question that the dial, the finger and the keyboard ask: a single place for the three paths |
| `__newindex` | writing `disabled` **repaints** and, if the widget had the dial, **gives it back** |
| `ui_set_disabled_below` | the state **goes down to the children** (a button switches off the label it carries inside) |
| the 21 painters | each one passes its ink through `ink_or_dim` and the focus through `&& !off.on` |

**The twenty-one painters and not a wrapper** is a decision: every painter already receives the explicit tones —it is
what made it possible to carry the paper project over without inventing a theme— and this change only says **which of
those tones are ink**. A generic wrapper would have had to guess it per widget.

**What has not been touched**: the options of a **card menu** keep using `hidden`, and the comment that justifies it
has been rewritten —the reason is not the screen, it is that a card is the list of what can be done **now**—. The menu
bar still has its `enabled` per entry.

**Measured**: **438 native cases green** (437 before, and one new); a new test
(`test_a_disabled_control_is_drawn_lighter_and_answers_nothing`) that looks at the screen —a row marked on is a block
of level **0** and the same row switched off a block of level **8**—, that an arrow **skips** the middle widget, that
the centre presses the third and **never** the second, and that the **finger** does not touch it either (the emulator
needs `opts.touch` and `kernel::touch::boot`, which is what was missing for the touch to do nothing). Three breaks on
purpose: making the dial fall on it turns the test red, not lightening the tones too, and not taking the state down to
the children too.

## 15. What can contain what, and the inverted face (0.101.0)

**Nesting was already there and it was too permissive.** All the widgets are a canvas with a `children[32]` and
`attach_to()` does not look at which widget is the parent: `button:add(label)` works from the first day, and
`label:add(button)` too. The problem was not the mechanics but **the drawing**: the parent draws its content and the
child is composed on top.

**The measured defect** (test app in the emulator, a button with a label inside and the ring on it): the focused
button draws the face in ink and the label, which has its own paper `background`, **covers it**. In the dump the
button came out as a black bar under a white rectangle. It is what the comment of `button_draw` said: *"a child… is
not inverted"*.

**What has been done:**

| Piece | What it does |
|---|---|
| `l_canvas_draw` | the inversion **travels as an argument** (`draw(self, depth, inverted)`) and the parent passes it to the children; a button or the box of a checkbox with `focused` or `pressed` say "below me everything goes on ink" |
| `label`, `row`, `checkbox`, `sparkline`, `pie` | they swap their two tones when (2) is true; the `dim` is not touched |
| `l_canvas_add` | `label` and `dots` refuse children with `E_INVAL`, which is what the owner said: they have no children |

**Why an argument and not a system flag**: `lua_pcall` does a `longjmp` and a flag switched on before an error would
stay switched on; the whole page would come out turned round. An argument has no state to clean up.

**What has **not** been done and why**: the widgets of elements (`tabs`, `list`, `menu`, `menu_bar`, `month`,
`icon_grid`, `notification_bar`, `selector`, `dialog`) still have no child per element. It would take **every element
to be a canvas of its own** —created and freed when changing page—, the painter to stop drawing the word when the
element has a child, and a geometry query (`menu_hit`, `month_hit` and `icon_grid_hit` are already half of it). And it
runs into **`kMaxControls = 32`** canvases for the whole system: eight rows with a checkbox and a label use seventeen
of them. Raising the table to 96 is about 7 KB, and on the Paper 28.5 KB of internal are left, so the table would have
to go to PSRAM like the view.

**Measured**: **440 native cases green** (438 before; two new). The one of the button reads the screen: the paper of
the label is **level 0** and the word is **level 15** inside the face of ink; the one of the refusal checks that
`label:add` and `dots:add` return `nil, E_INVAL` while `panel:add` returns `true`. Breaking the passing of the
argument to the painter, the button test goes red ("Expected 0 Was 15").

## 16. How many widgets fit (0.102.0)

**`kMaxControls = 32` was a static table and, worse, it was three ceilings in one**: how many widgets fitted on a
page, how many children each widget could have (the list was an `int8_t children[kMaxControls]` **inside** each
canvas, that is 32 bytes per canvas and a ceiling of children equal to the one of widgets) and, in the bridge, how
many stops the dial could traverse (`kMaxFocusTargets = 32`, a matrix on the stack of the event). On top of that, the
slot was an `int8_t`, which stops working from 127.

**The owner said it plainly**: *"why is there a kMaxControls? I said that the psram is the limit"*.

**What has been done:**

| Piece | Before | Now |
|---|---|---|
| the table | `Canvas g_canvases[32]` in `.bss` | half a megabyte of the extra memory, **3,276 slots** measured, and it is split in two if the block does not fit |
| the slot | `int8_t` (127) | `int16_t` (32,767), and `kNoSlot = -1` **signed** |
| the children | `int8_t children[32]` inside each canvas | linked list: `first_child` and `next_sibling`, with no ceiling |
| the list of stops of the dial | `FocusTarget[32]` on the stack | a block of the extra memory, one per event, as long as the board has slots |
| the panel | 16 children (the bridge's stack) | as many as fit: 16 on the stack and a block for the bigger panels |

`sizeof(Canvas)` drops from **192 to 160 bytes** measured (taking out the vector of 32 children and putting in two
`int16_t`), and the table stops living in the internal RAM.

**A trap that came out on the way**: the first `kNoSlot` was `uint16_t`, and `index != kNoSlot` with an `int16_t`
compares **65535 with -1**; the compiler said so (`-Winfinite-recursion`) and the composition loop would have been
infinite.

**Measured**: **442 native cases green**, two new: `test_the_table_of_canvases_is_what_the_memory_holds` (the table
has more than 32 slots, **150 widgets** are made and all of them hang from the view) and
`test_the_dial_walks_more_stops_than_the_old_list_held` (forty buttons on the screen and the dial reaches the
**thirty-sixth**, when before it stopped at thirty-two). Turning the table back to 32 on purpose, both go red.

## 17. A schematic checkbox (0.102.1)

The owner asked for it like this: *"make the UI Checkbox widget more schematic, a square and an X inside if it is on
or nothing if it is not"*, recalling that it can also be disabled and that then it is drawn in a lighter tone.

**What it was**: the checkbox carried over from the paper project in 0.97.0 —`Checkbox::paintBox()` and
`drawCheckMark()`—, that is **radius 5** at the corners and a **V tick** of two strokes of 1/8 of the box.

**What it is now**: **four border strokes of 2 px** with straight corners, paper inside, and when `checked` **two
diagonals of 2 px** from an inner corner to the one opposite with a pixel of gap; if the box is less than ten pixels,
it stays alone. What has **not** changed: the size of the box (`cb:box()`, the same), the colour of the X (`mark`, a
field of its own), the focus that **inverts** the square, and the disabled state that goes through the `dim` tone like
all the widgets (0.100.0).

**Measured**: the kernel test `test_a_checkbox_is_a_square_with_a_cross` reads the screen point by point —the corner
`(10, 14)` is border and not a curve, the middle `(16, 20)` is the body when it is not marked and is ink when it is,
and the two diagonals `(14, 18)` and `(18, 18)` are there—; **442 native cases green**, and in the dump the three
states are seen: off, on with the X, and on and disabled **in grey** (the border, the X and the word of the child).

**And the square lasted until 0.189.90**: the owner found it *"too basic"* —next to a button that sinks four pixels,
the smallest widget on the page was the only one that did not respond to the finger— and he wanted it **as a
capsule**, with the clipart character and not a new drawing: *"I am very sure that on fontawesome you will find what
you are looking for"*. Now they are the two images of `U+F204` and `U+F205`, the focus is the outer ring (a capsule
turned round would say the opposite of what it says) and the finger lowers it one pixel. The test is called
`test_a_checkbox_is_the_switch_of_the_clipart` and reads the bit table of the mark (docs/30, docs/90).

## 18. A VBox and an HBox, and the cell that wants a percentage (0.103.0)

**Both were already there, with a single widget**: `ui.panel(w, h, 'vertical' | 'horizontal' | 'overlay')`. A panel
has no buffer and draws no pixel: it gives each child its frame, and all it does is arithmetic. The distribution
happens **when the panel is drawn**, and that is why a page turned round or of another size places itself.

**What was there**: `padding`, `gap`, and `child.weight` as a part of the **room that is left over** (the children of
weight 0 keep the size they were made with, and the remainder is taken by the last one with weight). That is, a
`50/50` only came out if both cells had weight and none of them was fixed.

**What has been added**: **`child.share`**, a percentage (1 to 100) **of the inside of the box** and not of what is
left, that is a cell that says `50` is half the panel whatever happens with the siblings. The three ways can be mixed
in the same panel: `share` first, `weight` on what is left, and the size of its own for whoever says nothing.

**And one thing that was broken since 0.102.0**: the bridge stopped cutting the panel at sixteen children, but
`panel_layout` **of the kernel** still did `if (count > 16) return 0` and had the list filtered into a matrix of
sixteen on the stack — that is, a panel of forty rows **was not placed at all** (all at 0,0) and the test I wrote then
did not see it because it only looked at the dial. Now the long list goes in a block, as in the bridge.

**Measured**: **444 native cases green**, two new: `test_a_cell_can_claim_a_percentage_of_the_box` (50/50 of a box of
100 → 50 and 50; a `share` of 25 with a weight behind → 25 and 75; and **twenty children** in a panel all placed, the
twentieth at y=190) and `test_a_cell_of_a_box_claims_a_share_of_it` (from Lua: `share = 30` and `70` in a box of 100
give 30 and 70, and in an HBox of 300 `share = 25` and `75` give 75 and 225). Ignoring the `share` in the measurement,
the kernel test goes red.
## 19. A list of widgets and not of data (0.104.0)

**The owner said it like this**: *"The List widget has a dynamic list of ListEntry widgets with a child UIControl
each entry (the simple list has a label, for more advanced things a Box widget to put more widgets in)"*.

**What was there**: `items`, a table of tables with `title`, `detail` and `subtitle`, and the kernel drawing the rows.
A row could not be anything more than three words.

**What there is now**: `ui.list_entry(w, h)`, a widget that draws the paper of the row —or the ink when it is the
`marked` one or the one with the ring— and the separator line, **with no word inside**: the content is what the app
puts in it (a label, a horizontal `panel` of two cells, a box with an image and a name). The list places the entries of
the **page it is on** at a distance of `row_height`, reserves the foot, and puts the ones of the other pages **outside
the frame** (`frame_h + row_height`), where the clipping does not compose them and the traversal of the dial does not
reach them.

**Three decisions**, stated because they are mine: (1) `items` **stays** and a list with children and a list with data
live together, because migrating twelve apps is not what has been asked for; (2) the number of rows of a list of
entries is the one of **children** when `items` is empty, and it is what the arrows build up and take down; (3) every
entry is **a stop of the dial** by the fact of being a child —the traversal already goes down the tree— and the list is
still the stop that turns the pages.

**Measured**: **444 + 1 native cases green**; the new test `test_a_list_of_entries_places_a_page_of_controls` builds a
list of 400 × 180 with six entries of 56 px: the foot takes twenty, 160 are left, **two** rows fit and the third is
placed at **236** (the frame plus one row), and the arrows take it from page 1 to 2 with `on_page`. If all the entries
are placed inside the frame (the break), the test goes red.

**What was missing** then: the **grid** (`icon_grid`), which still had cells of data. It got the same treatment in the
following turn (§20).

## 20. A grid of widgets and not of data (0.105.0)

**What was there**: the grid had a cell made of two words (`mark` inside the box of the icon and `label` below), and
that was it. A launcher that wants an image with its name, or a cell of two halves, does not fit.

**What there is now**: `ui.grid_entry(w, h)`, which is **the same widget as `ui.list_entry` born with the separator
switched off** —a single function in the bridge, two names— and the content is a child. The grid, when it has
children, draws no cell: it draws **the paper of its page and the foot** and puts each child where the kernel says its
cell is.

**Two new pieces in the kernel's contract**, so that the geometry is never copied:

- `icon_grid_draw(…, bool cells_of_the_kernel)`: with `false` it does not enter the loop of the cells (it starts at
  `first + per_page`, which is outside the ceiling of the loop) and only does the background and the foot.
- `icon_grid_cell(slot, count, index, columns, scale, which, x, y, w, h)`: the box of a cell **in the coordinates of
  the frame**, or `false` if that cell is of another page. It is the same arithmetic as the painting
  (`icon_grid_cells` and `icon_grid_box`), that is the finger, the brush and the app's widget cannot diverge.

**Three decisions**, stated because they are mine: (1) **`items` stays**, as in the list, and a grid with children and
a grid with data live together; (2) **the number of cells is counted by the kernel** in its own tree of children when
the grid is one of entries, so that the app does not have to say twice how many cells it has (the pages of the foot
and the cursor come out of this number); (3) a cell outside the page is placed at `frame_h + 40`, **outside the
frame**, which is the same trap the list uses: the clipping does not compose it and the traversal of the dial does not
reach it.

**Measured this turn**: `sizeof(Canvas)` is still **160 B** and the table of canvases **3,276 slots** —read at the
boot of the emulator, `the table of canvases: 2978 slots of 176 bytes`; the cell is not a field of the canvas, the
geometry is computed and not stored—. The dump of the emulator with a grid of 500 × 400, four columns and eight cells
of 100 px gives **four cells per row and two rows**, each one with its child placed inside (looked at with `--dump`).

**Pending measurement**: the suite has not been run this turn (the owner said so). What the new test
`test_a_grid_of_entries_places_cells_of_controls` has to say, when it is run, is: a grid of 400 × 200 with four
columns, the first cell at **`0 0`** and **100** wide, the second at **`100 0`** —one column to the right—, the fifth
of six at **`240`** (the frame of 200 plus forty, that is outside), and when the arrows take the cursor to the fifth,
this one at **`0 0`**. The kernel test has to give a cell of **100** wide and **102** high in a grid of 300 with three
columns. The break is to place all the cells inside the frame, which must turn both tests red.

**What is missing**: nothing of the list or the grid. What is left of the UI of the old project is what
`docs/90-roadmap.md` says.

## 21. Who has the focus when a widget carries another one inside (0.106.0)

**The owner's question** was exact: *"How is focus solved with nested widgets? I see the UIControl with focus (the
inverted colour), but the child widgets are normal (not focused).... Shouldn't it propagate somehow? Only one UIControl
has focus, but that makes the matter of who has the focus in a button with a child label confusing, right?"*. And the
answer he asked for: *"let the widget be able to declare itself focusable or not (and on the way the physical buttons
will be able to know who to give focus to or not). If a UIControl is disabled, its children too and a disabled widget
cannot receive focus."*

**The short answer, which is now in `docs/30`**: the focus is **one** widget's and it is not shared out; what
propagates is **the face** it is drawn on. A button with a label inside is a stop of the dial —the button— and the
label is not one, but since the face of the button has turned to ink, what it carries inside must be drawn **on ink**.
The question "who has the focus here" is undone by asking **who is in the traversal**, and that is what `focusable`
says.

**What was wrong, and it was three things:**

1. **The inverted face only reached the children of two widgets.** The drawing had a list of names inside —`__button`
   and `__checkbox`— and that was it. A `ui.list_entry` or a `ui.grid_entry` (0.104.0 and 0.105.0) draw their paper in
   ink when they are the marked row or the one with the ring, **and said nothing to the children**: a label inside a
   marked entry was drawn with its usual paper, that is **a white patch on top of the ink of the row**. Now it is a
   property of the widget (`__inverts`, which `button`, `checkbox`, `row` and the two entries carry) and the drawing
   only reads it.
2. **A child that arrived later did not learn that the parent was switched off.** `ui_set_disabled_below` walks the
   children that exist **at the moment** of writing `disabled`, that is `panel.disabled = true` and then
   `panel:add(button)` left the button switched on and the dial went into it. Now **a child of a switched-off parent
   is born switched off**.
3. **The parent switched back on what the app had switched off.** Switching off and switching back on a panel wrote
   `disabled` in all the children, and the app's decision about a child disappeared. Now the system keeps who each
   `disabled` comes from (`__off_father`) and switching the parent back on returns **the children it switched off** and
   leaves the ones the app switched off as they were.

**And a fourth, which came out looking at the focus closely**: `g_ui_focus_slot` was an **`int8_t`**. Since 0.102.0
the table of canvases is as long as the memory (3,276 slots), so from widget **128** on a page the slot of the dial was
stored in a signed byte, the comparison with the widget's slot never matched and **the ring was invisible**. Now it is
an `int16_t`, like the canvas slot.

**`focusable`, said in full**: it is a field of **all** the widgets (before, only the buttons validated it), it is
worth **`true` or `false` and nothing else** —a `3` is an error, because it is the only field that decides whether a
person can reach a widget—, and a **disabled widget is not focusable even if it says `true`**. The physical buttons ask
the same as the turn and the finger (`ui_target_is_focusable`), that is a widget that says no does not get it in any of
the three ways.

**Measured this turn**: the build of the kernel, of the bridge and of the test suite comes out **with no warning**; the
dump of the emulator with a marked row and a button with the ring, both with a label inside, gives **two blocks of ink
with the word in paper** (`--dump`, looked at). **The suite has not been run** (the owner said so in the previous
turn): the four new tests are written and compile —
`test_an_entry_that_is_marked_inverts_what_it_holds`, `test_a_child_of_a_disabled_control_is_born_disabled`,
`test_a_control_declares_whether_it_takes_the_dial` and
`test_the_ring_reaches_a_control_past_the_hundred_and_twenty_seventh`— and the breaks that must turn them red are:
taking `__inverts` out of the entry, not inheriting the `disabled` in `l_canvas_add`, and turning `g_ui_focus_slot` back
to `int8_t`.

## 22. A keyboard a finger can press (0.107.0)

**The owner, with the board in his hand**: *"The keyboard has to be taller and with bigger keys and letters, they can
hardly be pressed. I also miss a key: 'Backspace' (as an icon, like the <enter>)"*.

**The keys were 44 pixels and the letter two steps of body.** In a band of 176 pixels (four rows), the letter was
eighteen pixels high: it is read at a span from the face and not at the distance at which a board is held in the hand.
The figure that decides is this one: the Paper's panel has six pixels per millimetre, and a thumb presses without
looking from one centimetre on, that is **sixty pixels**. Now the key is **64** and the band **256** (four rows), so
the app has **656** pixels of page where before it had 736 —the price of being able to write—, and the band never goes
past two fifths of the view, so on a small screen it shrinks itself (minimum 32).

**The letter now takes the height of the key**: the size comes out of the cell and not of a constant
(`(h - 8) / body`), with the ceiling at **five steps**, and the word of a key (`123`, `MAY`, `space`) goes **two steps
below** its letter so that it fits in a cell of five or six characters. The ceiling of five is not arbitrary: the glyph
is drawn antialiased at **double size**, that is five steps are ninety pixels and the block of the curve was
sixty-four —**the biggest letter fell into the block text**, precisely the one that cannot be read—. The block is now
**96 × 96** (1,152 bytes instead of 512, next to the code and not in the extra memory: the glyph of a key, one at a
time).

**The backspace was an arrow**, the same one a "go back" gesture would use, and the owner missed it as a key because he
did not read it as one. Now it is **the backspace symbol**: the pentagon of the box that erases —two arms towards a
point on the left and three straight sides— with a **cross inside**. The enter is still the arrow that turns (`↵`), and
the space bar says `space`. The two icons share the drawing of strokes (`ink_line`) and not the one of a character of
the typeface, which at twenty-five pixels would be a blot.

**Measured this turn**: `kb:height()` says **256** and `ui.caps().height` **656** with the band on the screen (read
from the emulator, not assumed), and the dump of the band with the QWERTY gives four rows of big keys with legible
letters, the **pentagon with the cross** to the right of the `m` and the `↵` to the right of the full stop. **The suite
has not been run** (the owner has not asked for it): the two tests of the band have been retargeted from 176/736 to
256/656 and that is what should be run —`test_the_keyboard_takes_its_band_out_of_the_view_the_app_is_given` and
`test_the_keyboard_follows_the_box_that_takes_the_focus`—, and the break that must turn them red is to return the key
to 44.

## 23. The caret at the end of a document, and the editor brought up to date (0.108.0)

**The owner saw it on the board**: *"I have observed a glitch when pressing <enter> on the keyboard, if it is the end
of the document, the caret does not go down and text is left overlapped, when typing the new text is seen on the
following row. Everything seems to work, but the caret is not going where it should (the document grows with a carriage
return at the end, so the caret can reach it by the rules we talked about for how the caret behaves in text input
fields)"*. The diagnosis was exact: **the caret was there and the drawing did not know where**.

**What was happening**: the traversal that counts the rows of a box of several lines stopped when the pointer reached
the `\0`, and a text that ends in `\n` has an empty row **after** the last break. With `"one\ntwo\n"` the traversal
counted **two** of them and the caret at the end (byte 8) did not belong to either of the two: `cursor_row` stayed at
the initial value, which is zero, and the block of ink was drawn **on the first row**, over the words of the document —
while the text, which did grow, put the new line on the third—. The result was exactly what is seen on the screen:
overlapped text at the top and new letters going down.

**The fix**: the traversal continues one more row when the last byte consumed is a line break, and stops when the row
measures zero bytes (which is the empty row of the end, counted once). `box:lines()` says **3** for `"one\ntwo\n"`, and
the row of the caret is the third with the caret at zero. Nothing else changes: the painter, the finger and the gesture
ask for the same measurement, so the fix is worth for the three at once.

**The editor, brought up to date** (it was the reason of the turn, and the three things the owner asked for):

- **The foot was too big**: two lines of forty-six pixels with the system's body. Now they are **28 and 24** with **two
  steps** of body (fourteen pixels of text), the foot in ink and the note in the `dim` tone (8). The foot says **the
  row of the caret and the total** (`row 1/67`), which comes out of `box:lines()` and of the counting of the breaks
  before the caret: it is information that the widget already gave and the app did not show.
- **The box takes the screen**: from below the bar to the foot and **from end to end**, without the twelve pixels of
  margin on each side that the app kept (they were two hundred and forty pixels of a line of code lost). The only
  margin is the frame of the box, which is the widget. And the text goes at **three steps** because the screen carries
  a document and not a book: twenty-seven pixels per row are twenty-nine rows where the system's body gave twenty-two.
- **A sample page, `notes.txt`**: it lives in `apps/editor/res/notes.txt`, which is the app's **own** `/res` (the
  kernel's rule: `/res` are the static files of the app, `apps/<id>/res/`), and the first boot copies it to the app's
  plot of land (`/data/editor/notes.txt`, with `fs.mkdir` of the plot before, which an app that has never written does
  not have) so that **Save writes there without asking for any path**. It is **1,417 bytes**, it has long lines to try
  the wrap, more rows than the screen to try the bar, and a list of what can be tried.

**Measured this turn**: `box:lines()` gives **3** for `"one\ntwo\n"` and the dump of the box with the caret at the end
puts the block **on the third row** (`--dump`, looked at); the editor opens the sample page (`the sample page is
/data/editor/notes.txt, 1417 bytes`), the foot says `/data/editor/notes.txt  1417 B  row 1/67` with the text at two
steps, and the box reaches the two edges of the screen. **The suite has not been run** (the owner has not asked for
it): the new test `test_a_text_that_ends_in_a_break_has_a_row_for_the_caret` is written and compiles, and the break
that must turn it red is to return the traversal to stop at the `\0` without counting the row of the break.

## 24. The two icons of the keyboard, drawn again (0.109.0)

**The owner pointed them out one by one**: *"On the keyboard there are two buttons 'wrong' the <backspace> button has
the 'X' shifted to the right. The <enter> has the arrow made of two segments. Draw these two buttons again and do them
well."*

**They were two errors of drawing and not of design**, and both were seen at the real size of the symbol (twenty-five
pixels):

1. **The stroke of a line was drawn with the corner of the block on the point of the line.** `ink_line` put a block of
   `t × t` at every step starting from its top-left vertex, that is every diagonal came out **half a stroke to the
   right and half downwards**. In a cross, two diagonals that shift the same shift together: the X stayed centred at
   `head + (w - head) / 2` (which counted the point of the pentagon as if the cross could go there) **and also half a
   stroke to the right**, and with arms of a fifth of the height it came to touch the right side of the pentagon and
   was read as a blot. Now the stroke goes **centred on its line** (the block is put half a stroke back and half up)
   and the cross is measured from the **body** of the pentagon, with a third of what fits inside.
2. **The bar of the enter ended before the stroke that goes down.** It was given `2 * arm - head` of width and the
   stroke that goes down is at `cx + arm - t`: a hole of pixels at the corner, and the key was seen as **two
   segments** —a bar and a point— instead of the arrow that turns. Now the bar **reaches the stroke** (it is drawn up
   to `right + t`), the corner is a single piece, and the head is a triangle whose columns carry the thickness of the
   bar.

**And the symbol is bigger**: `side` goes from two fifths of the key to **three fifths** (38 pixels in a key of 64). At
twenty-five the pentagon with a stroke of three pixels has a body of fourteen and a cross that touches it; at
thirty-eight the body is twenty-three and the cross seventeen, with air at the sides.

**Measured this turn**, reading the pixels of the dump of the band with the QWERTY: on the middle row of the body of
the backspace the cross takes **five centred columns** (491..495) and the right side is at **504..506**, that is
**eight columns of paper** in between —before the cross reached the side—; and on the enter key the bar and the stroke
that goes down make **a run of thirty-seven columns** (470..506) in a single piece, without the hole that was at the
corner. The new test `test_the_two_symbols_of_the_band_are_one_piece_each` measures both things: ink at the crossing,
**paper** at `icon_x + 3·side/4` (which is the pixel that the break puts in ink) and the longest run of ink of the
enter key, which must pass two thirds of the width of the symbol. **The suite has not been run** (the owner has not
asked for it).

## 25. The whole suite, and the terminal that was left raw (0.110.0)

**The owner gave permission to run the tests** —*"run the tests and leave everything ready so that the firmware and
the littlefs go up to the paper"*— and later said what had happened to him: *"for some reason the tests make the
terminal lose the echo, only a 'reset' command restores the terminal after the test"*.

**The first pass of the suite since 0.104.0** (452 cases) found three that no reading had found:

1. **A page of more than a hundred and twenty-seven widgets killed the process.** The two traversals of `open_draw`
   carried the slot in an **`int8_t`**: from 128 on the chain was a negative number, the table was read before the
   first slot and the emulator died with a **SIGSEGV in `button_draw`**. It is exactly the same fault that the dial
   slot had up to 0.106.0, and the new test of the page of a hundred and forty buttons found it (which is the case the
   owner asked for: *"why is there a kMaxControls?"*). Now it is an `int16_t` and the page passes.
2. **A cell that is not in the list had a slot.** `icon_grid_cell` answered for any cell of the page: asking for the
   ninth of a grid of eight gave a box that nobody draws.
3. **A child that the app had switched off, the parent switched back on.** `ui_set_disabled_below` wrote its mark on
   top of a `disabled` that the app had set, that is `panel.disabled = true` and then `false` ate the app's decision.
   Now only the child that the parent switches off belongs to the parent.

**And the terminal was left raw because `atexit` does not arrive when the process dies of a signal**: the suite died
with that SIGSEGV, the restore never ran, and the person found the terminal without echo until a `reset`. Now
`pal_host` installs handlers for `SIGSEGV`, `SIGBUS`, `SIGABRT`, `SIGTERM`, `SIGINT`, `SIGHUP` and `SIGQUIT` that put
the terminal as it was —with `ioctl(TCSETS)`, which is one of the few calls a handler can make— and let the signal kill
the process as it would have done.

**Measured this turn**: **452 native cases, 452 green** in 1 min 28 s (test_ui 94, test_apps 159); the Paper firmware
builds **with no warning** (2,308,304 B) and its disk is **372,437 B in 141 files, 58 apps**, and it fits in the
partition of 12,451,840 B. The breaks, all of them tried: taking out the row of the final break of the traversal turns
`test_a_text_that_ends_in_a_break_has_a_row_for_the_caret` red (3 rows against 2); fixing the stroke at the corner
turns `test_the_two_symbols_of_the_band_are_one_piece_each` red (the cross touches the side); a short bar turns it red
the other way round (the pixel that must be ink is paper); and **without the signal handlers the terminal is left
raw**, measured with a pty: `IT_WAS_RAW` and `TERMINAL_LEFT_RAW` against `TERMINAL_BACK`.

**What is left ready to upload**: `pio run -e m5-paper-idf -t upload` (firmware) and
`pio run -e m5-paper-idf -t uploadfs` (the littlefs), which is what the owner does and not the assistant.
## 26. A picture at the moments of the system: the splash (0.111.0)

**What the owner asked for**: *"Create a native C++ system app that does a splash screen, it is passed an image that
the app shows in the centre of the screen after having done a complete cleaning of the panel. This app will run at
different moments during the execution of the system (boot, shutdown, charging...)"*.

**It is a kernel module and not an app**, and the why is the one of the moments: a board that comes up has no app in
front and one that goes down has just closed its own, and the only thing there is in both cases is the system. That
is, `kernel/splash.h` is a sibling of `kernel/display.h` and not of `apps/`: it draws **the surface**
(`hal::ISurface`) and not the canvas of a page.

**Two things and one rule.** The cleaning is **of the whole panel** (`clear(15)` and a `flush(gc16)`, the mode that
carries the ghost away) and the image goes **in the middle, at its own size and without scaling** —bigger than the
screen, it is cut at the centre; if it fits, it is left as it is—. The system's `img` gives the rows at four bits and
every row is copied to a block of the extra memory the size of what fits; the whole file and the decoding block also
go to the extra memory and are given back when the image is on the screen.

**The moments are words and the word is the name of the file**: `/res/splash/<moment>.png` (or `.bmp`, `.jpg`) and
`/res/splash.png` for all of them. In 0.111.0 there were **four** —`boot`, `shutdown`, `charging` and `sleep`— and
the emulator carried **three images of 460 × 200** made with the system's typeface (`boot.png`, `shutdown.png`,
`charging.png`); `sleep` had none, and that is what the test uses to see that a moment without an image **draws nothing
and says why**. 0.114.0 took them to **six** and changed `boot.png` for the logo: see §29.

**Where it is switched on**: in `kernel::boot`, just after `display::boot` (the panel has just started and there is
nothing else on the screen); and in `power::sleep`, before the chip has its clocks stopped, **only in a deep sleep** —a
light sleep is a nap: the board has what it had and comes back at once—. The switching on of `charging` **is left to
be wired** into the energy policy: the moment and its image exist and `splash charging` draws it, but the system does
not yet have a moment that is "on the cable, waiting".

**And a command to try it without rebooting**: `splash` (the list), `splash <moment>`, `splash /path/image.png` and
`splash hide`.

**Measured this turn**: **453 native cases, 453 green** (one new,
`test_the_splash_paints_a_picture_in_the_middle_of_the_glass`, in `test_apps` because that is where the disk and the
screen are); the dump of the emulator shows `[I][SPLASH] /res/splash/boot.png, 460x200 at 40,380` and the image in the
middle of the 540 × 960 screen with the bar on top. The breaks, tried: **taking out the cleaning** leaves the blot of
ink of the corner in the test (Expected 15 Was 0) and **drawing the image in the corner** leaves the middle empty
(Expected 0 Was 15).

## 27. The page dots, the copy of the paper project (0.112.0)

**The owner said it like this**: *"Review the original Dots widget in PaperOS and compare it with the one you have
implemented in LunokOS.... I told you I wanted an exact copy of the look of the PaperOS widgets in LunokOS"*. And he
was right: the strip of dots of lunokOS was **another strip**.

**What the original says** (`OLD/PaperOS/src/ui/page_dots.h` and `.cpp`, with its owner's comments inside):

| Thing | PaperOS |
|---|---|
| ball of the pages that are not being read | **19** px, a ring of **2** px of ink and paper inside |
| ball of the page that is being read | **25** px, **solid**, and it is the width of **all** the cells |
| air between two balls | **7** px |
| the rod that threads them | **3** px, drawn **before** the balls |
| box of the design | **37** px: 25 of ball and **12** of air below; the strip is drawn **at the top** of its box |
| pages that do not fit | up to **16**, and the strip stays nailed at sixteen |

**What there was in lunokOS up to 0.111.0** was a strip derived from the height of the box: small ball `height/3`
(clamped to 3..12), big ball `small + 4` (16 at most), ring 2 or 1 depending on the size, rod 2 or 3, air 8 or 5, the
strip **centred in the box** and the slot of each ball the one of the big one (16 at most) — and the two apps on the
disk gave it a box of **10 px wide and 22 or 26 high**, that is the balls came out of **7 and 11 pixels**: less than
half of the ones of the original, and the counter could not even be seen properly.

**Now** the seven figures are the ones of the original, fixed and not a third of the height: **19, 25, 2, 3, 7 and
12**, with the box of 37 and the strip at the top of its box. A box **lower** than 37 shrinks the whole strip with the
same factor —because an app that gives it twenty pixels cannot receive a ball of twenty-five— and a higher one leaves
it the air below; with the box of the design, the strip is the one of the original **pixel by pixel**, because the
drawing is the same: a disc of ink and, for the ones that are not being read, the paper two pixels inside; the rod
before the balls.

**Two differences that stay and that are stated**: (1) the **window** of 0.94.1 when the pages do not fit —the original
stayed at sixteen and the strip came out of the screen, and a strip that comes out of the screen is not a counter—; and
(2) the **scale** when the box is small. Neither of the two is seen with the box of the design.

**And the apps have been fixed**: `showcase` and `controls` gave the strip ten pixels of width; now they give it
`view.width - 2 * 12` and **37** of height, which is what the paper project asked for with `preferredSize()`.

**And on 10/11 the box of the design is the one that commands all the widgets that carry the strip** (0.176.0, the
owner: *"why is the pager so grey? is it not a UIControl? why is every one you use different? … the pager has to be the
same everywhere, otherwise it is not understood that it is a pager widget"*). Until today the rule was true and **was
not applied**: the foot of a list gave the strip a band of a third of the row, with a floor of 24 and a ceiling of 37,
that is **with a row of 56 the ball came out of 20**; the foot of a grid gave it 24, and `ui.dots` 25. **Three sizes
of one thing.** Now the foot of a list and the one of a grid ask for the box of the design —37, ball of 25, air of 12
below— and the ink is the one of the widget (`color`/`text`, black) and not the `dim` of a secondary word, which is
what made the pager of a grid come out **grey** while the one of a list was black. And the strip of the EPUB reader,
which was **a second pager drawn by the app with balls of 12**, is a `ui.dots` like the others (docs/30, docs/46).

**Measured this turn**: the strip of five balls of `showcase`, read pixel by pixel from the dump, gives a **solid ball
of 25 pixels** (from row 863 to 887), **rings of 19 with two pixels of ink** (the left border at 58 and 59 and the
paper at 60), a **rod of three rows** (11, 12 and 13) and **the whole strip of 149 pixels**, which is 12 + 4 · 32 + 9;
and the dump of `controls` shows two rings of 19 and a solid ball of 25 with the rod of 3 in the middle. The tests of
the dots have been retargeted with the numbers of the original (box of 200 × 37: centres at 67, 99 and 131, row of the
centres the 12, the air below up to 36) and the whole suite is green.

## 28. The editor's document and the finger (0.113.0)

**The owner's complaint**: *"I can't manage to scroll the Editor's document"*. And the box of several lines had a
gesture since 0.88.0: what was missing was not the gesture but the conditions that make it safe.

**What there was up to 0.112.0.** The system looked for the widget the finger touched on going down, gave it the
focus, noted the `slot` and the `generation` and drew. At every movement it looked for the widget again by that pair
and, if it found it, moved the window. **It asked nothing else**: neither whether the widget still had the focus, nor
whether the finger was inside the rectangle of the box, nor whether the app had given the widget back along the way.
And `box:release()` and the collector left the gesture alive: the finger could keep moving a `slot` that already
belonged to another widget.

**What it does now.**

1. **The focus and the rectangle, at every movement.** If the widget has lost the dial (`focused` false) or the finger
   has left the drawing rectangle of the box, the gesture stops and the rows it had travelled are lost.
2. **A box that is let go is left without a gesture.** `release()` and the `__gc` call the same forgetter, which
   cleans the contact, the gesture and the caret that was waiting. And the contact is left marked as **orphan**
   (`g_ui_touch_orphan`) until the finger lifts: the box that the app builds in the same place does **not** receive the
   swipe of a contact that began on the one that has gone.
3. **The keyboard too.** If the box that is let go is the one the keyboard was writing into, the keyboard is left
   without a target: a reference to a `slot` that is recycled is a number that soon means another widget.
4. **The `wrap` was already counting and now a test says so.** `multiline_layout` and `textbox_multiline_scroll`
   receive the `wrap` of the box since 0.88.0, and `ui_swipe_by` reads it from the field; what was missing was a test
   that measured it. With ten lines of forty letters in a box of 200 × 100 at scale 2: **11 rows** without `wrap` (the
   ten lines and the empty row of the final break, 0.108.0), **more rows with `wrap`**, **6 rows that are seen**, the
   **thumb shorter** with `wrap` than without, and the **last window** at `total − 6` in both cases, which is where the
   finger has to stop.

**It has also been found, and fixed afterwards** (0.116.0): at that time `ui.focus(box)` **did nothing**, because
`ui.focus` walks the widgets of the dial and a text box was not a stop (`ui_target_is_focusable` let it through only
with the finger on it). 0.116.0 makes the box a stop of the dial and `ui.focus(box)` works; the test of this turn uses a
button because at that moment there was no other way.

**The new tests**: `test_the_document_of_the_editor_scrolls_with_a_finger` (it starts the editor from the disk, which
copies its sample from `/res`, and makes it scroll with the finger), `test_a_swipe_only_moves_the_box_that_has_the_dial`,
`test_a_swipe_that_leaves_the_box_stops_where_it_left_it`,
`test_a_box_that_is_given_back_leaves_no_swipe_to_the_one_that_follows` and
`test_the_bar_and_the_window_of_a_box_of_lines_count_the_rows_of_the_glass` in the kernel.

**Measured this turn**: with the keyboard open the page of the editor is **540 × 656** and the band of the keyboard
**256** px (the app's console says so: `editor: view 540x656 band 256`), and the finger that walks the box makes the app
say `editor: row N of M`. **The whole suite is pending to pass** at the moment of writing this: they are **458** cases
(453 and five new) and the breaks to try are to remove the guard of the focus (the test of the dial must go red) and to
remove the marking of the orphan contact (the test of the release must see the `fresh`).

## 29. The logo, the six moments and an app's splash (0.114.0)

**What the owner asked for**: *"The lunokOS logo has to be a realistic full moon with the word 'lunok' inside the moon
and 'OS' sticking out to the right of the moon with the colour inverted (on the moon black text with white borders)
outside the moon white text with black borders. Make an alternative version with the moon in clipart style. We will try
both."* And, in the following turn, the clarification that changed the drawing: *"as for the realistic moon, I meant a
photo with a white background"*.

**The logo is two inks and one word.** "lunok" goes **inside** the moon: ink with a paper border, because the disc is a
light grey and the white border is what makes the letter keep being a letter there where there is a dark crater. "OS"
goes **outside**: paper with a border of ink, because a white letter on paper is nothing without the border. The
joining of the word is the border of the disc, that is it is the moon that separates the two halves, and the thickness
of the border is **three pixels**: with four the border swallows the letter and "OS" comes out all in ink (measured:
the stem of a letter here is nine or ten pixels).

**The "realistic" version is a photograph.** It is NASA image **`as11-44-6667`** —the full moon photographed from
Apollo 11—, which is a work of the United States government and, therefore, in the public domain: the black sky is
taken out (cutting the disc, which is what the belt of brightness says where it is) and the system's paper goes behind
it. It has nothing to do with the first version I made, which was a sphere painted by me: the owner said he wanted a
photo, and a photo is what there is. The second version is the same logo with the moon **in clipart**: flat disc, thick
outline, craters that are circles and four stars of four points; the craters do not fall inside the band where the
word goes because a blot under a letter is read as part of the letter.

**Both images are drawn by `tools/make_splash_images.py`**, which also writes `reboot.png` in the flat style of
`poweroff.png` and `charging.png` (the word, a line, the line below). The photograph is downloaded **once** and left in
`~/.cache/lunokOS/`: the repository keeps what comes out of it —`boot.png` of **18.8 KB**— and not the 160 KB of
somebody's photo.

**The moments go from four to six**, and they are the words a person writes: `boot`, `boot-alt` (the logo in clipart,
which is a moment of its own and not a switch of the drawing, because an image is a file and a file is a word),
`poweroff` (it was `shutdown`), `reboot`, `charging` and `sleep`. `poweroff` and `reboot` are switched on **for real**:
the console's `poweroff`, before cutting the power, and the `reboot`, before restarting; and the deep sleep, which
already did it, now draws `poweroff`. `sleep` still has no image, and it is the case the test uses.

**And an app can have its own**: `"splash": "res/logo.png"` in `manifest.json`. The system, when it starts a Lua app,
draws the image with the same call of the moments —cleaning of the whole panel and in the middle, without scaling— and
then starts the interpreter; the first page the app presents takes it away. It is the system and not the app that draws
it because an app cannot draw before existing. A name that comes out of the app's directory (`/`, `..`) is discarded
with a line in the log, and a name that is there but is not an image prevents nothing: **the drawing is decoration and
the app starts just the same**.

**The tests written**: `test_the_splash_paints_a_picture_in_the_middle_of_the_glass` goes over the words of the splash
(they were **six** here, with `count()` at 6 and `kind_of("boot-alt")` different from `boot`; since 0.178.5 they are
**five** and `boot-alt` is `kNone`, docs/50) and
`test_an_app_that_names_a_picture_has_it_painted_before_it_starts` starts an app of the emulator with `"splash"` and
looks at the screen: the two pixels of the image in the middle of the panel and the paper at the edge, the ink of a
corner erased by the cleaning, and an app without the field that leaves the corner with the ink as it was.

**Pending**: passing the suite (the tests of this turn and the ones of 0.113.0, which have not run yet) and looking at
the two images on the real screen, which is what the owner wants to try.

## 30. The logo at boot, as early as possible and chosen by the person (0.115.0)

**What the owner asked for**: *"The logo has to be seen when the system starts in case the device has some kind of
screen. Use the splash boot command to show this boot splash. The cfg command must have an option to show 'boot' or
'boot-alt' when starting the system. The boot splash has to start as early as possible on devices with a screen."*

**The logo was already there, but it was not the first thing that happened.** Up to 0.114.0 `display::boot` and the
splash were **in the middle** of the boot: after the alarms, the radio, the light, the button, the sensor, the air and
the touch. That is the board switched the panel on when it had already done half the work, and the person looked at a
white screen while all that happened. Now **the panel and the logo are the first thing the system does after having the
tools to do it**: the mounts (the drawing is a file) and the settings (the drawing is what the person has chosen) go in
front, and the rest of the hardware —the alarms that have survived the cut, the radio, the light, the button, the
sensor, the air, the touch, the bar— is done **while the screen already says lunokOS**. It is literally the same call
that the `splash boot` command makes (`splash::show(kind_of(cfg::boot_splash()))`), which is what the owner asked for:
one way of drawing it and not two. A board without a screen answers `no glass` and the line stays in the debug log,
because there is no other place to say it.

**The choice is a system setting, like the one of the unit and the one of the keyboard.** `cfg boot` lists the two
drawings with the word, the path of the image the disk has for each one and a star on the one that comes out now:

```
lunok> cfg boot
cfg: boot pictures are
  * boot  /res/splash/boot.png
    boot-alt  /res/splash/boot-alt.png
lunok> cfg boot boot-alt
settings: boot boot-alt
```

It goes to the NVS (`cfg/boot`) and survives a restart; a word that this build does not have is **refused where it is
written** (with the list), and what was there stays. **It is a word and not a path**, and that is a decision and not a
convenience: what is stored is one of the words of the splash, and a path in the setting would be a way of making the
first breath of the board open any file on the disk. The word is asked from the same list of moments of the splash
(`is_a_boot_word`), and not from a second list that could diverge: when there is a third drawing, it will only have to
be a moment of the boot.

**Measured in the emulator**, with the card and the NVS in `emulator/`:

```
[I][CFG] /cfg on sd (asked for sd), keyboard qwerty, boot boot-alt
[I][SPLASH] /res/splash/boot-alt.png, 460x200 at 40,380
[I][BOOT] board=m5stack-paper caps=16/19
```

That is the splash comes out **before** the line that says what the board has, which until now was one of the first;
the dump of the screen shows the clipart in the middle of the panel and the paper at the edges; and `cfg boot boot`
takes it back to the photograph. The emulator test (`test_the_boot_paints_the_drawing_the_settings_chose`) writes two
BMP of two by two —the same drawing upside down— with the two names, chooses the word, starts the system and reads
**the pixel in the middle of the screen**: white on black with `boot-alt` and black on white with `boot`, and in
addition the refusal of `charging` (a moment that is not a drawing of the logo) and that the choice survives a
`cfg::boot`.

**And 0.178.5 changed it** (the owner, 11/11: *"boot-alt.png and boot.png must not be in the boot list"*): `boot-alt`
and its file are not there, the word of the boot is a single one, and the drawing that comes out is chosen **at
random** among the ones the disk carries (`boot-2.bmp`, `boot-3.bmp`, `boot-5.bmp`). The conversation above is the
measurement of 0.115.0 and stays as such; what there is today is what docs/50 and docs/30 say.

## 31. Entering a box, the caret without a band and the border that is not there (0.116.0)

**What the owner asked for**: *"If a multiline widget is in read only mode the keyboard must not be shown when the
multiline Text receives the focus. The caret does have to be there in any case. The Multiline widget has a border by
default, in this app I do not want it to be there, make the widget have an option to show the border or not. Also the
'read only' has to be a property of the Multiline widget, which will not raise the keyboard in case of receiving focus.
The single line text widget the same. When the single line text widget receives the focus, like the Slider widget, the
centre button has to be pressed to 'enter' the widget and be able to use the physical buttons to advance the caret or
go back. The multiline widget the same, but with lines, each touch of the physical buttons goes up or down a line.
Review the Editor lua app in case the changes affect it."*

**The caret was the keyboard's and now it is the focus's.** Up to 0.115.0 the block of a box lived off the band:
`caret_poll` did nothing if the keyboard was not on the screen and `kb:hide()` switched the caret off. With a read-only
field that is exactly the opposite of what must happen —the page is being read and the caret is where the person is—,
so the rule is now the one of the focus: **a box that has the focus has the caret**, with band or without, and the
block switches off when the focus goes (or when the app forgets it). `kb:hide()` hides the letters and not the place.

**`readonly` is a property of the box**, and the system asks it before putting up any band: `ui_box_keyboard` answers
that the box **does not want keys** when the field is true, and the path of the caret lets it through all the same. It
is worth for the two boxes, the one of a single line and the one of several. Before, the editor said
`box.keyboard = false` and took the block away with the keyboard.

**The dial stops on a text box** (and that changes a rule of 0.85.2: *a text box is a target of the finger and not of
the dial*). The reason is what the owner asks for: to enter it with the centre, it first has to be reachable, and a
board with keys and no touch did not reach it in any way. The dial falls on it with the caret and **without a band**;
the band is what the centre buys. `ui.focus(box)` also works from this version (it was the limitation that 0.113.0 left
written in docs/30).

**The centre enters and leaves the box** (`editing`), and inside it **the two keys of the dial are the caret**:

- one line → a **letter** per key, and a letter is a code point and not a byte (`textbox_caret` in the kernel, and the
  accent of "my file" is not split);
- several lines → a **row** per key (`textbox_multiline_row` in the kernel), and the row is the one the screen shows:
  with `wrap` a long line is more rows. The column stays as close as the row allows and at the ends the caret stays
  still;
- `top` goes back to `-1` when the caret moves with a key, and **the app hears it in `box.on_move(self, cursor)`**
  before the system draws, so that its words below the page come out in the same pass.

The arithmetic is in the kernel and not in the app for the same reason as the value of a slider: a row depends on the
typeface and on the window, and an app that had a copy of it would draw the block where the painting is not.

**And `framed = false` takes the border away.** The widget draws the border in `border` and the inside in `background`,
that is a frame of the colour of the inside is no frame: luabind gives the second as the first when the flag is false,
and the paper reaches to the edge. It is a flag and not a fourth colour because what an app wants to say is "no
border".

**The editor, gone over**: `box.framed = false` (the document is the whole page), `box.readonly = doc.readonly` instead
of `box.keyboard = ...`, and an `on_move` that updates the row of the line below without presenting (the system draws).
The page of the editor, looked at on the emulator's screen, no longer has any frame and the text reaches the left edge.

**The tests written**: `test_the_dial_stops_on_a_text_box_and_the_centre_enters_it` (the new rule, with the band
switched off on arriving and on on entering, and the button still reachable),
`test_a_read_only_box_has_a_caret_and_never_a_band` (the two boxes),
`test_the_keys_walk_the_rows_of_a_box_the_centre_entered` (rows 4 and 8 of a text of three lines, and before the centre
the caret does not move), `test_the_keys_walk_the_letters_of_a_line` and
`test_a_box_without_a_frame_leaves_its_edge_in_paper` (the border of the widget in ink and the one of the one without a
frame in paper).

**Pending**: passing the whole suite —the five tests of this turn and the ones of 0.113.0, 0.114.0 and 0.115.0, which
have not run yet— and touching it with the finger and with the dial on the board, which is what the owner wants to see.
## 32. A slider is touched after entering it (0.117.0)

**What the owner asked for**: *"When a slider receives the focus, going up and down with the physical buttons means
continuing with the normal behaviour of the focus. Certain widgets have to be activated (centre button) to be able to
use them: to go up or down the value of the slider, losing the buttons to change the focus. For widgets that have a
behaviour similar to the slider. On receiving the focus, the buttons will continue as always (changing focus) the
centre button has to be pressed to 'enter' the slider and then choose the value with the same two buttons (up/down).
The centre button returns the physical buttons to the system and serves again to move the focus."*

**Up to 0.116.0 the slider took the arrows by the mere fact of having the focus** (`ui_step_value`), and the rule was
the one of the paper project: a widget that has a value lets itself be moved and, when it cannot go further, gives the
key back to the walk. The result, on a page with a slider in the middle, is that **the walking keys were not there**:
the arrows moved the number when the person wanted to go to the widget below.

**Now the focus is the focus and the centre is the door**, which is the same shape that 0.116.0 gave to the text boxes:

- with the slider focused, up and down **keep walking the dial**;
- **the centre enters it** (`editing` is true inside), and the two keys are the number, from `step` to `step`, with
  `on_change(self, value)` at every movement —the rest of the path of the value does not change: `min`, `max`, `top`,
  the ends that give the key back... none of that has been touched, only when it arrives;
- **the centre leaves it** and the keys return to the system. The app hears both presses through `on_click(self)`,
  that is a slider with a callback loses nothing and in addition can read `self.editing` to know why it arrives;
- **`editing` switches itself off** when the dial goes to another widget: whoever comes back has to say "enter" again.

**The rule is a function and not a case** (`ui_enters_to_move`): what a widget has to meet in order to be entered is
**not having any action of its own on the centre button**. Today it is the slider and that is it. A **menu**, a
**card**, a **calendar**, a **grid** and a **list** choose something with the centre: entering them would take away
from this button the meaning it already has, and that is another change and not this one. It is said here so that the
list of "widgets similar to the slider" is a decision and not a guessing game.

**The test written**: `test_a_slider_takes_the_keys_only_after_the_centre` —with the slider focused, down prints no
`value`; the centre prints `click slider true`; down twice gives `value 6` and `value 7`; the centre prints
`click slider false`; and down no longer moves the number. Compiled, not run: the whole suite is still pending the
owner's permission.

## 33. The stack the board found and the pictures page brought up to date (0.118.0)

The owner brought the board's log, and it was not a UI request but a restart:

```
lunok> run images
***ERROR*** A stack overflow in task loopTask has been detected
```

(`images` was the pictures app of that day and it is no longer on the disk: pictures are seen with the reader, and what
this section explains is of the decoder, not of the app.)

…after three photos. And with the log, two questions: **"does the image loader use PSRAM?"** and **"take the chance to
modernise the pictures page with the new UI widgets and their mechanics"**.

**The answer to the first is yes and no, and the "no" was what blew up.** The file and the working block did come from
the extra memory (`pal::extra_memory()`, docs/75); what was not there was **the state of the decoders**, which lived in
local variables, that is on the stack of the app's task. The GIF was the worst: the LZW table (12,288 B), the chain
(4,096 B) and a copy row (2,048 B) against the **7,320 B free** that the same task says on starting. Each family now
has two functions —`*_state_at` and `*_state_bytes`—, its state goes in the caller's block behind the one the image
already asked for, and the row that is given to the `RowSink` goes there too. Measured with `-fstack-usage` (docs/75
has the table): **GIF 16,656 → 256 B, JPEG 6,432 → 912 B, PNG 2,320 → 256 B, BMP/ICO/PNM ~2,280 → ~220 B**. And
`tools/check_stack.py` watches over it, because this kind of number is seen by neither the compiler nor the emulator
until the board restarts.

**The pictures app was becoming one of the old ones**: nine buttons of nothing, a text in the middle and three buttons
of `back`/`quit`/`next` that walked the menu one by one. Now it is a page of real widgets:

- **a grid of nine cells** (`ui.icon_grid`) with the mark of one or two letters and the extension of the file below:
  the dial **walks the cells**, the chosen cell is inverted, the one of the dial carries the ring and **the centre
  chooses** with `on_pick`. The nine formats are not traversed one by one with button presses but as what they are, a
  menu of nine.
- **the box below the image is read-only and without a border** (`readonly` and `framed = false`, 0.116.0): it
  carries the figures of the format and the sentence that says what it is for. **The centre enters it and the arrows
  walk its rows**, and the keyboard never comes up; the caret is there, which is what says that this is a place where
  a person is.
- **a strip of dots** (`ui.dots`, 0.112.0) says where you are out of the nine, where before there was a `1 / 9` drawn
  with `ui.text`.
- **a single button**, `quit`; the `back` and the `next` are not there because the grid is already the way.

And a detail found with the page in the emulator's hand: at `scale` 3 the name of the cell `bmp8` was clipped to
`bm...`. A grid of five columns gives **103 px of cell** and the name goes at `scale` 2, the dense text of the paper: a
format name clipped with three dots is not the name of a format.

**The tests written and compiled, without running**: `test_a_block_that_is_smaller_than_the_picture_needs_is_refused`
(each family asks for a block, one byte less is `kNoRoom`, and the number it asks for is exactly what it needs) and
`test_the_page_of_pictures_walks_its_nine_families` (the app of the disk, started for real: `9 pictures, 1 drawn, 0
failed`, three dial presses up to the grid and the centre that changes the image to the second family). The whole
suite is still pending the owner's permission.

**And the suite, for the first time** (0.118.1, with the owner's permission: *"run all the tests and breaks"*): **467
cases, 467 green in 1 min 30 s**. On the first attempt, five red in `test_apps`, and they were not the test's fault:

- **one was a system bug** (and a test written the previous turn that had never been run found it): the image of the
  manifest was drawn **before** `ui::attach()`, and the attach cleans the whole screen when the previous page had drawn
  something on it (`g_levels`). That is an app's splash could be erased before the app began. Measured: with the image
  before the attach the middle of the screen reads **15** (paper) and with the image after it reads **0** and **0**,
  the two pixels of the drawing. The image goes **after the attach** and before the title of the bar;
- **two were the pictures app's**, and the test that runs it found them: `grid.on_pick` called a `draw` that was a
  `local function` **further down**, that is the closure had an empty global and choosing a cell drew nothing; and the
  page left the focus on the paragraph (the first focusable widget that is made) instead of the grid, so that the first
  arrow walked the rows of the text. Now `draw` is declared before and the page asks for `ui.focus(grid)` after placing
  the three widgets, and the test presses a key, chooses the second family and reads `2 of 9` and `BMP`;
- **two more could never have passed** and they were the tests' too: two read pixels of a panel that was switched off
  (the emulator is born with everything off and a test that reads the screen has to switch it on with
  `emu::Options.display`), and the one of the text box of 0.116.0 expected the centre to **leave** a box with the band
  up, where the three keys are the keyboard's: now it writes a letter, the app takes the band down, the centre leaves
  the field and the up arrow walks to the button.

**The breaks, one by one and each with its red**: the focus guard of the swipe (2 red), the mark of the orphan contact
(1), a read-only box asking for the band (3), the door of the slider (2), the block a decoder receives (1 red and the
batch dying of the write outside the block), the choosing of the pictures grid (1) and the image before the attach (1).

**And the board said no** (0.118.2): with the firmware uploaded, `splash boot-alt` from the prompt answered

```
splash: the panel did not take the picture
```

It was not the image: it was **the paint before it**. The driver's `flush` waits three seconds for the ink of the
previous paint to be finished (`wait_paint`, docs/50) and the whole cleaning of the boot moves more of it; a `splash`
two seconds after the boot arrives halfway through that ink and gets a no. Three things, then:

- **the splash waits for the ink** (`settle`: `idle()` every 20 ms, up to 6 s) before asking for its paint —nobody is
  waiting for a page while a logo comes up, and losing the drawing for two seconds does cost—;
- **the message carries the HAL's reason** (`the panel did not take the picture: the previous paint did not
  finish`), because a no without a reason is an afternoon spent looking for which of the five cases it was;
- **the emulator also says no** (`--ink-refuse` in the emulator): while the ink is moving, `flush` answers false with
  the driver's reason. Without that the emulator always waits and a test cannot tell the code that waits from the one
  that gets lucky. The test is `test_the_splash_waits_for_the_ink_of_the_page_before`: the first drawing leaves the
  whole page moving ink, the emulator refuses a paint, and the second drawing **arrives all the same** because the
  splash has waited; taking `settle` out, the call answers false and the screen stays with the first drawing.

**And the second half was worse** (0.118.2, the same turn, with the board in his hand): the owner said *"the splash
seems to block the e-ink? the apps run but show nothing on screen"*, and he was half right — the splash blocks nothing,
but **the page the panel refused was thrown away**. `paint_root` emptied the list of what was waiting for a paint
whatever happened: a refused `flush` was a page lost for ever, and since the cleaning of the boot moves ink for longer
than the three seconds the driver waits, the first page of every app fell into it. An app that presents **once and
waits** —the pictures page, half a dozen on the disk— was left with the logo of the boot on the screen: it runs and is
not seen.

Now **what has not gone up stays owed**:

- `paint_root` returns the refused regions to the list (`kept`, a copy in the same order) and raises a flag;
- **the kernel's turn** asks `ui::owes_paint()` —and only then pays a `ui::idle()`—, which is where it is asked for
  again without the app having to do anything;
- **`ui.idle()`** of the app does it too, that is an app that already waits for the ink (`while not ui.idle() do`)
  sees its page arrive without knowing anything of all this;
- and the paint is only asked for again **when the panel says the ink has finished**, which is what stops every turn
  from spending three seconds waiting inside `wait_paint`.

The test is `test_a_page_the_panel_refused_is_painted_when_it_can`: the emulator's screen says no (`--ink-refuse`) while
the image of the boot moves the ink, an app makes **a single `present`** and stays there, the console says
`present nil the previous paint did not finish`, the screen is still paper where the square has to be… and after a few
turns **the square is there**, without the app presenting again. Breaking it (emptying the list again) the test is left
without the square for ever.

**And the third was the right one, and it was neither the splash nor the canvas** (0.118.4). The owner, with the
firmware on the board:

```
lunok> run editor
[I][APPS] editor, stack 6960 B free
editor: File opens, saves and closes; View is read only and wrapping
(nothing is seen on the screen)
lunok> run images
images: 9 pictures, 1 drawn, 0 failed
(nothing is seen on the screen either)
```

(`images` is the pictures app of that day; what follows is of the driver and not of any app.)

"the splash does not leave the e-ink", he said, and he was entirely right: what was happening is that **after the logo
the screen never painted again**. The driver has a LUT engine per paint and a flag (`LUTAFSR`, 0x1224) that says
whether it is still moving ink; the manufacturer's code **waits for it and clears it** (a write of 1), and we **only
read it**. A flag that stayed up left `idle()` saying "not yet" for ever, `wait_paint` refusing every paint after three
seconds, and the system with a screen that could no longer be painted: **the first paint of a boot (the splash) goes
up, and no other**. Neither the canvas nor the splash was hijacking anything — the panel had been left with the flag
up.

Now the engine has **6 seconds** (`kStuckMs`, more than the longest paint of this panel lasts) and, once past, the flag
is cleared and the log says so:

```
[W][PANEL] the ink engine kept its flag up for 6120 ms; cleared (LUTAFSR)
```

And since a page that does not go up is the difference between an app that works and an app that runs with a dead
screen, **the UI says it too**:

```
[W][UI] the glass refused a page (0,48 540x912, gc16): the previous paint did not finish
[I][UI] the page the glass refused is up
```

The two lines are the measurement that was missing: if the first comes out and the second too, the screen has healed
itself and the page is there; if the first comes out and the second does not, the panel never says again that it is
free and the problem is the driver's and not the system's.

**The fourth was settled by the log** (0.118.5). With 0.118.4 on the board, the pictures app answered this:

```
[W][PANEL] the ink engine kept its flag up for 9560 ms; cleared (LUTAFSR)
[W][UI] the glass refused a page (12,486 516x120, du): the previous paint did not finish
[W][PANEL] the ink engine kept its flag up for 6001 ms; cleared (LUTAFSR)
[W][UI] the glass refused a page (12,876 516x72, du): the previous paint did notfinish
images: JPEG 96x72 (1988 bytes) at 492x369, 1 of 9
[W][PANEL] the ink engine kept its flag up for 6003 ms; cleared (LUTAFSR)
[I][UI] the page the glass refused is up
images: 9 pictures, 1 drawn, 0 failed
```

Three things and one it does not say: **the screen paints again** (the page goes up, that is the system of 0.118.2 was
correct and the culprit was the driver), **the flag is up again after every paint** (it is a latch that the hardware
does not lower), and **with the patch of 0.118.4 every page costs six seconds of waiting**, which is no way to use a
board. What the manufacturer's code does is **answer the flag** (a write of 1) **before** painting, and not read it
afterwards: that is what the driver does now, and what it waits for are the two things that do not lie —the **BUSY
line** of the panel and **the ink time of the mode** from the manufacturer's table (120/290/350/450 ms, docs/95)—. The
line `the ink engine kept its flag up` disappears with the patch that needed it.

**And the fifth was the log's** (0.118.7). With 0.118.6 on the board, every paint said what it sent, and the pattern
was exact: **it started at column 0 of the screen and it went up; it started at any other column and nothing went up**,
with the numbers inside the rectangle correct and the driver accepting the command.

| Paint | Native corner | On the screen |
|---|---|---|
| the splash | `0,0 960x540` | yes |
| the bar at boot | `0,0 48x540` | yes |
| the page of `images` | `48,0 912x540` | **nothing** |
| the four widgets of `images` | `56,12`, `484,12`, `616,12`, `876,12` | **nothing** |
| the clock of the bar | `4,104`, `4,440` | **nothing** |

A rectangle with `x ≠ 0` does not cover the whole row of the driver's image, and the driver does not walk it: it loads
an image that is not the one it shows and the screen gets the previous page back —the splash, and that is why "the
splash does not leave the e-ink"—. The driver **loads and paints from column 0** and, if the paint cleans (`gc16` and
family) and it already covered half a panel or more, it cleans **the whole screen**, which is what a new page needs
and what the splash did from the first day without knowing it.

## 34. How the paper calculator draws a key (0.158.0)

The owner asked how the backspace button, the one to change the sign, the one to divide and the one to multiply are
made in the old project's calculator, and that the one of lunokOS does the same. The code is
`OLD/PaperOS/data/app/Calculator/pos_launch.lua` and the screenshot of the result is
`OLD/PaperOS/captures/Calculator - the keypad.png`.

**The drawing of a key is four lines, and they are the ones the port already has:**

```lua
if isOperator(k.action) or k.action == "=" then
    draw.rect(k.x, k.y, k.w, k.h, 12)          -- the fourth column goes over grey 12
end
draw.frame(k.x, k.y, k.w, k.h)                  -- the border of one pixel, square
local lw = draw.text_width(k.label, "title")
local lh = draw.text_height(k.label, 100000, "title")
draw.text(math.floor(k.x + (k.w - lw) / 2),
          math.floor(k.y + (k.h - lh) / 2), k.label, "title")
```

That is the key **is not a widget**: it is a rectangle with grey, a square border of one pixel and a label centred on
the `title` face, and its own header says why —"the controls of an app are a FIXED POOL and a script has exactly
**EIGHT** buttons (`MaxButtons`, in `src/system/lua_ui.h`). A pocket calculator asks for **NINETEEN**"—.
`lDrawRect`/`lDrawFrame` of `src/system/lua_api.cpp` are `fillRect` and `drawRect` of the canvas and there is no
radius: the API has `draw.round_rect`/`draw.round_frame` (`Paint` and `Files` use them), but **the calculator uses
none of them**, and the screenshot shows it: straight edges. The port already draws the same (`ui.rect` grey 12,
`ui.frame`, `ui.text` centred with `kTitle`), and the only thing it adds —a white `ui.rect` inside the display's box—
**is needed here** because this app repaints only the box of the number at every key and the canvas is not cleared
again (docs/50).

**What is different is the label, and it has two reasons that go together:**

1. **The sign is not a word, it is a glyph.** `Rows` of the original is `{"←", "back"}, {"±", "neg"}, {"÷", "/"}` and
   `{"×", "*"}`, and its comment says where they come from: "the glyphs are the ones the bitmap font carries
   (`tools/fontgen.py`): the arrows, the plus-minus, the multiplication and the division signs are all there". That
   tool copied **216 codes**, and the list includes `0x2190`–`0x2193` (the arrows), `0x00B1`, `0x00D7` and `0x00F7`.
2. **Why there one could write `"←"` and here not.** The paper's text is **UTF-8** and its faces are indexed **by code
   point** (`src/gfx/text.cpp`, `utf8Decode` walks the string before looking for the glyph), that is a three-byte
   `"←"` of the script is a glyph of `U+2190`. The text here **is one byte per character** (Latin-1, and the range
   `0x80`–`0x9F` with the characters of 1252, docs/30): a `U+2190` does not fit. Of the four signs, three are Latin-1
   (`÷` `0xF7`, `×` `0xD7`, `±` `0xB1`) and the arrow lives at **`0x81`**, one of the five codes that 1252 leaves
   empty.

**What has been done, then**, is what the owner asked for: the same table of keys, with the same four signs, and the
system's face taught to carry them (`tools/ttf_latin1.py --set signs`: **104 glyphs, 9,416 B**, +868 B of disk and of
RAM). The line of the display is also the one of the original again, `Symbols = {["*"] = "×", ["/"] = "÷"}`.

**And three keys have a grey of their own** (0.158.0, asked for the same day): `C`, the arrow and `=` are drawn with
**grey 8** and a **white font** (level 15), and the four operations keep the **grey 12** of the original, that is the
page says "these three change the state and those four are the arithmetic" —the `±` stays in paper, as in the old
one—. The two numbers are `kOperatorGrey` and `kActionGrey` of `apps/calculator/calculator.lua`, one place each
(`key_grey`), and the white font comes out of the same test.

**What is still not quite the same, and it is a real limitation**: the **size**. The old one had four bitmap faces
made at 33, 43, 57 and 82 px of line height; here the face is one of outlines and its step is 11 px, so the four sizes
come out **33, 44, 55 and 77** — the one of the big number, five pixels short— (docs/30). Apart from that, the two
calculators are the same image: same grid, same margins (16 px of margin, 10 of separation), same box of the display,
same grey and same border.
## 35. The editor, the caret that drew too much and the swipe that did not scroll (0.179.35)

**The owner's complaint**: *"Review the Editor app in depth, review the original code of the PaperOS app to compare. The
caret seems to refresh too much drawing don't you think? everything goes very slowly, the swipe (up and down) does not
work to scroll through the file"*. Three things and three causes, and none of the three is the app's alone.

**What the PaperOS original does** (`~/code/PaperOS/data/app/Editor/pos_launch.lua`, 1,370 lines): it is not a window
that scrolls, it is an **editor of pages**. It has `turnPage` and `loadPage`, the document is split into pages of
**twenty-two lines** and what the finger does is turn the page —a whole page at once, with a `paperos.redraw()`—. That
editor did not have to invent any continuous scrolling because it never had it: when the text does not fit, a page
flies off and that is it. The editor here is a **window** over the whole text (`top` and `box:rows()`), which is better
for reading a long file and much more expensive to draw, because every movement is a page of text and not a sheet.

**1. The caret drew every six hundred milliseconds for ever.** The blinking is the system's (`caret_poll`): every turn
it put `caret` in the box and asked for **a `du` of the whole page**, and a page of this screen is a hundred and twenty
milliseconds of panel and five sixteenths of what was there stay on it. With the document in the text box, that is ink
nobody asked for and a mark that grows. Now the block blinks **six times** after the last thing that moved it —a focus,
a key— and stays **on** until the next one (`kCaretMostBliks`, `luabind.cpp`).

**2. Every row of a swipe cost a `gld16`.** `ui_swipe_by` presented the page with the clean pass for **every row the
finger travelled**: four hundred and fifty milliseconds per step, that is **four and a half seconds** for a swipe of ten
rows —and the panel, meanwhile, has a queue, which is what the owner saw as a page that does not move—. Now the path
puts the rows with `du` (a hundred and twenty) and the clean one is paid **once, on lifting the finger**
(`g_ui_swipe_clean`), and two `du` are not asked for with less than **sixty milliseconds** between them
(`kSwipePaintMs`): a fast finger crosses several rows between two paints of the screen and one paint per row is a queue
that outlives the gesture.

**3. The swipe opened the band and killed itself.** Since 0.91.0 the keyboard follows the finger: on **going down** on
a text box, the box takes the focus and the band comes up. And the band **changes the height of the page** (`on_resize`,
the box is measured again): the widgets of the page are made again, the `slot` the gesture had noted down no longer
belongs to anybody and the rest of the movement moves nothing. The test of 0.113.0 did not see it because the editor
already has the band open on starting —`resume()` asks for it— and then the system does not call `keyboard_show` again.
Now the band arrives **on lifting the finger**, when the contact is already known to be a tap and not a gesture
(`ui_touch_progress`, the `!down` branch), and a finger that walks does not bring it.

**And in the app, two more things** (`apps/editor/editor.lua`): every key asked for a `gld16` of the page —four hundred
and fifty milliseconds for one letter— and now it asks for a `du` and the clean one every **four** keys (`kWashEvery`),
that is **a hundred and sixty on average** instead of four hundred and fifty; and `doc.keys` counts the keys since the
last rinse.

**What has NOT been changed, and it is said**: writing still costs one paint per key (a cheaper one now), the document
is still a window and not pages like the ones of the old one, and the `gld16` of the lift is the price of leaving the
text clean after the gesture. The numbers of the test are the ones of the code: `kCaretBlinkMs = 600`,
`kCaretMostBliks = 6`, `kSwipePaintMs = 60`, `kWashEvery = 4`; **the measurement on the board's screen is pending** at
the moment of writing this.

**The tests written this turn**: `test_a_swipe_on_a_box_of_lines_moves_the_window_and_ends_with_its_page` and
`test_the_document_of_the_editor_scrolls_with_a_finger` must stay green with the change of the band, and the one of the
box has to see `top` move with a finger that walks **without** the box asking for the keyboard.
