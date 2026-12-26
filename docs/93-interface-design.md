# 93 · Interface design: in millimetres, never in pixels

This sheet is the size and contrast rule for everything that is drawn in this project, be it a kernel
widget, a system card or a page of an app. It was born from a reproach of the owner that had already been
repeated too many times:

> *"Make the Lua error modals with bigger text; in general you always make everything with very
> small text because you look at the screen resolution and do not take the size into account;
> you always make buttons that are too short, texts that are too small, and you have the nerve
> to put small light-grey text... Please create the necessary rules about a suitable interface
> design for this project and this kind of screens, **always take the physical size of the screen
> as the reference, never the resolution**."*

## 1. The rule, in one sentence

**Everything a person looks at or touches is measured in millimetres; pixels are the unit of the
implementation, not of the design.** A text that "fits" is not a text that can be read, and a button that "can
be seen" is not a button a thumb can find.

## 2. The conversion for these screens

The screens of the project are **540 × 960 pixels and 4.7 inches of diagonal** (T5S3 and M5Paper), that is:

| | |
|---|---|
| diagonal | √(540² + 960²) = **1 101 px** |
| density | 1 101 / 4.7 = **234 ppi** (dpi) |
| **pixels per millimetre** | **9.2** |
| one pixel | **0.108 mm** |

When a new board is not this one, **this table is calculated again** (diagonal and inches from the datasheet,
docs/50) before choosing any number. What is never done is inheriting the pixels of another board.

**The phone is not a new ruler, it is a bigger sheet** (docs/85): the Android board gives itself a page of
the screen of the phone measured with **the same 9.2 px/mm** and the window zooms it to the screen, so a
1080×2400 px phone holds a page of 640×1422 and the millimetres of the tables above stay the millimetres
of the tables above. **A number in pixels belongs to the page it was written for**: an app takes its
width and its height from the glass it is drawing on and never from the 540×960 of the T5S3.

## 3. The minimum sizes (at 9.2 px/mm)

| What | Minimum | Recommended | In pixels (minimum) |
|---|---|---|---|
| **Something that is touched** (key, row, cell) | **7 mm** high | **9 mm** | **65 px** (minimum) · **83 px** (recommended) |
| Width of a word button | 20 mm | 24 mm | 184 px · 221 px |
| **Text that is read** (cap height) | **2.5 mm** | 3 mm | **23 px** → the 5×7 font at **scale 4** makes 28 |
| Title of a page or of a card | 3.5 mm | 4 mm | 32 px → **scale 5** makes 35 |
| Margin from the screen to something that is read | 3 mm | 4 mm | 28 px · 37 px |
| Air between two texts | 2 mm | 3 mm | 18 px · 28 px |
| Thickness of a decorative line | — | 1–2 px | (the only thing that is indeed counted in pixels) |

**Scale 2 of the system (14 px = 1.5 mm) is not text: it is a blot.** It is not used for any word a person
has to read, not in an error card, not in a foot, not in a list. Scale 3 (21 px = 2.3 mm) is only worth it for
a secondary line that goes with a big one; never for the main message.

The scales are those of `font::Face::height` with the 5×7 font: **cap height ≈ 7 × scale pixels**. With a font
from the disk (T5S3) the relation is that of `font_line_height`, and what rules is the same measurement in
millimetres.

## 4. Contrast: light grey is not for words

This panel has **sixteen levels and no colour**. What is read is **ink 0 on paper 15** (or 15 on 0 on the dark
page); the rest of the levels are for lines, backgrounds and borders.

- **No word at an in-between level.** A grey text on paper, at this size and with the dithering of a `gc16`, is a
  texture and not a letter: the owner said it in so many words —*"you have the nerve to put small light-grey text"*.
- A text that is not the main one is made **one step smaller or shorter**, not lighter.
- A border, a separating line or a background can be grey (levels 4–11), and it is the only thing that can be
  there.
- **The exception is the question of a `ui.selector`**, and it is not an exception but the design of the widget:
  the system draws it **in the `dim` tone and smaller** and the answer in ink, "two faces and not a third colour"
  (docs/90). **An app does not make its own variant**: if that tone has to be changed, it is changed in the widget
  and every app sees it at once. I did it wrong in the Layout of the reader (I set `dim = 0` on the fields) and the
  owner found it straight away: *"why are they not the same as the UI drop-downs that already exist?"*.

### 4.1 Cards: the paper is cleaned by the widget

A **card** (`ui.picker`, `ui.menu`, the dialog of the kernel) is drawn on top of what was there, and a quick pass
leaves almost a third of what it covered: the body of the card came out **grey** and the words underneath could be
read through it. Seen on the screen on 11 December in three apps at once (the clock, the agenda and the life
dashboard) and with the menu text in the `dim` tone (the grey-letter trap, once again).

- **The card is drawn with the pass that leaves every level where it belongs** (`gl16`: one flash, and the exact
  ink) and **says that its ink is its own**, that is, the quality of the page underneath cannot lower it
  (`mark_box` with `named`).
- **No app has to wash the paper before putting a card on it**: the reader did it with a `ui.rect(..., 'gc16')`
  and it is no longer needed; an app that does it is an app doing the work of the widget.
- **And a word of a card is never cut with ellipses**: it goes down one font step until it fits in its cell (the
  `picker` already did it; since 11/12 the `menu` does too). The command list of the `shell` came out `cat h… C…`.

## 5. Doors: there is always a way back

**Every page that opens from another one carries the back key at the top left**, with the system `back` icon
inside a 9 mm key and the title next to it: it is the shape the Agenda and Handwrite have and the one a person
looks for when they have got into a place. A long gesture, a swipe or a hand-drawn icon are not a door: they
cannot be seen.

> *"and why isn't there a standard "back" button ¿?"* — the owner, finding himself inside a list of the reader with no
> way back other than a gesture that only the person who wrote it knew.

What this means for a page:

- **The header is 9 mm**: the key is a `ui.button` of 84 × 84 with `icon = 'back'`, and the title a `ui.label` at
  scale 4 placed next to it (`open_a_head` of [apps/reader/lists.lua] is the shape that is copied).
- **The hook only leaves a note of what has been asked for** and the work is done in the turn of the app
  (docs/30, docs/90): going back is closing the page and building the one underneath again, and that is not done
  inside an `on_click`.
- **The key touches neither the edge of the screen nor the system bar**: 16 px of margin on the left and 12 px of
  air below the bar, like the header of the Agenda. A key stuck to the edge looks cut off, and one that touches the
  bar makes a finger aimed at the arrow enter the bar and the page rebuild itself under the widgets.
- **The content starts after the header**, not under it: 12 + 84 + 8 = 104 px (11 mm) is what is discounted.
- **And if the page closes, what was underneath is built again whole**: `ui.rect` and some words are ink on the
  screen and not widgets, so what was there stays. A page that does not cover the whole surface has to wash it
  (`ui.clear`).

## 5 bis. Files are opened from `Files`, and a card is a finger wide

- **No app has an `Open` entry** (1.1.67, the owner: *"No application must have "Open"; it is always done through "Files""*).
  The file manager is the one with the list, the double tap and the permission to walk the tree, and an app that
  opens a file on its own is a second door in the same place. The editor had `File → Open` opening the same path
  card as `Save as`, and it is gone: **`New`, `Save`, `Save as` and `Close`** (docs/40).
- **A card that asks for a path cannot be a blot text or a six-millimetre key**: the one in the editor had the title
  at **scale 2** —what this sheet says is a blot— and two buttons of **56 px**, and the owner found it *"small,
  horrible and badly drawn"*. What is done now is counting the four things of the table of this sheet: **title at
  scale 5** (35 px), **field of nine millimetres** (81), **buttons of nine** (81) and **margin of four** (24), with
  **two pixels** of frame and the usual pair of tones (ink outside, paper inside).
- **And the card has steps, because the screen does not always have the room**: with the hand band keyboard on the
  T5S3 the view of an app goes down to **136 px**, and a card of fixed height was half outside. The steps are, in
  this order, the buttons at the minimum of **seven millimetres**, **no title**, and the margins of eight and two
  pixels: each step says what it takes away, and the minimum of seven is never lowered.
- **`Save` shows nothing**: it saves where the document already is and the bottom line says so. Only the page that
  has no name asks where it goes, because there is no place to write it (the owner: *"Save shows nothing, it saves and that's it"*).

## 6. How it is checked (and this is what was missing)

1. **The capture is at 1:1.** The emulator with `--gui-scale 1` gives the pixel of the screen; a capture of the
   window is what the panel sees, unscaled. Looking at it reduced is misleading: **a size is not judged from a
   reduced image**.
2. **It is looked at at the size of the paper.** A crop 540 px wide printed or shown at 5.8 cm is what the person
   will have in their hands; if it cannot be read at that size, it cannot on the screen either.
3. **The finger, not the pixel.** A button is accepted when a finger finds it without looking: 9 mm. If the
   emulator has to click it with the cursor at the exact coordinate, the button is too small.
4. **The suite case looks at the ink and not at the look.** Where there is a case, let it measure the height of the
   text and of the button in pixels with the table of this sheet, not whether it "is there".

## 7. What is already wrong and has to be corrected little by little

- **The Lua error card** (`kernel::app_error`, done in 1.1.50): it was at scale 2 (14 px) with a button of 52 px.
  Now the body is at **scale 4** and the title at **5**, with the title wrapped by the width, and the **Dismiss of
  9 mm** (81 px). It is the reference of what this sheet asks for.
- **The foot of a page, the lists and the system cards**: they are reviewed with this table when they are touched;
  none of them must stay below the minimum.
- **The apps**: `apps/brokenapp` and the ones that have buttons of their own are the place where it is seen at once
  whether a page is too small, because all their buttons are the same size.
- **The GPS** (0.1.12, the owner: *"make the font of the GPS app bigger, the buttons are ridiculously small and there is grey and
  SMALL text"*): the page had a margin of 1.5 mm, the subtitle and the foot at **scale 2 in grey**, the numbers at scale 3
  in grey and a switch of **4.8 mm**. Now it is the reference of how it is done: **28 px of margin**, every word at
  **scale 4 in ink** (0 on 15), the switch of **84 px (9 mm)** with the word at scale 4, and the numbers spread over
  three short lines because at scale 4 the screen only has twenty letters. **The satellite numbers of the sky map have
  been removed**: at the size it is read, ten on top of a circle of nineteen millimetres were one blot on another, and
  what that drawing has to say —where the sky is empty— is said by the disc (full and with a ring what counts for the
  position, small what does not) and by the tone of the signal.

### 7.1 What was found on 11 December (and is still there)

- **Life: the page repaints on top of the card.** With the speed menu open, the three help lines of the dashboard are
  painted again **over** the paper of the card; the cause is that a card has no buffer of its own and a sibling that is
  repainted afterwards erases its ink. It is from the compositor (`compose_tree`, `damage_add`), not from the app, and
  it has to be fixed carefully: what is asked is that what a card covers is not painted again while it is on top.
- **`mastermind` and the agenda**: the title of the Mastermind settings page goes in the `dim` tone (ink 8) and the two
  help lines too —this is exactly the grey text this sheet forbids—, and **neither the agenda form nor the Mastermind
  settings have the top-left `back` key**: they have a back button at the bottom (Mastermind) or only `Cancel`.

## 8. Where it is written in the code

- `lib/kernel/src/app_error.cpp`: `kPxPerMm = 9` and all the sizes derived from it (`kMargin`, `kButtonW`, `kButtonH`),
  with the comment that says why.
- The rest of the kernel: `ui.cpp` (`kMaxGridItems`, the buttons of the page), `bar.cpp` (the 48 rows at the top), and
  the sheets `docs/92` (what was learned from the old project) and `docs/30` (the widgets of the Lua API).
