# Card Kingdom

A king swipes the cards left or right: four bars —church, people, army, treasury— and a realm that ends when one of them reaches the edge. The cards are text files beside the app.

## The rules

- The four bars run from **0 to 100** and begin at **50**. A bar that reaches **0** or **100** ends the
  reign: the king dies and the card that explains why is shown.
- A card has two options, **left** and **right**. A choice applies its effects, the bars move and the
  card says what happened; a tap on the card —or a swipe either way— goes on to the next card.
- **Event cards** carry an `effect` that falls as the card comes out, before anything is chosen.
- A card that has been drawn is not drawn again while another one is waiting; when everything that can
  come out has been seen, the deck comes round again.
- The score is the number of **kings** (how many have ruled) and the **turns** of the one who is dead:
  `King 3, 12 turns. Best: 9.`
- **The cards already seen are kept across kings**: a new king starts the four bars again at 50, the
  friends and wars of the dead king go, and the deck goes on from where it was.

## The card files

Everything the game says is in two text files of `res/`: **`cards.txt`** (the cards and their options)
and **`endings.txt`** (why a king dies). Plain text, one thing per line, `keyword rest of the line`; a
`#` starts a comment that goes to the end of the line and blank lines are ignored. An app reads them at
`/res/cards.txt` and `/res/endings.txt`, so a deck can be edited with the editor of the system and no
line of Lua is touched.

```
card bishop_tithe character church
    img   CARD: THE BISHOP
    text  The bishop asks for a tenth of every harvest.
    left  Pay the tithe | church+12, people-8 | The bishop blesses the crown.
    right Refuse | church-12, people+6 | He calls you a miser in church.
end
```

| Line | What it says |
|---|---|
| `card <id> <kind> [<who>]` | A card. `<kind>` is `normal`, `character` or `event`; `<who>` is the recurring character of a character card: `church`, `people`, `army` or `treasury` |
| `img <words>` | The name of the card in words of capitals: the title of its picture when there is one (`res/cards/<id>.png`, res/image-prompt.md) and the words of the placeholder face when there is not. Without it: `CARD: <ID>` |
| `text <words>` | The words of the card. Repeated, each line is another paragraph |
| `need <condition>` | Optional. The card only comes out while the condition holds |
| `effect <effects>` | Optional. Applied as the card comes out (`event` cards, and any other) |
| `left <option> \| <effects> \| <what happens>` | The option of the left; the three parts go between bars and a word never has one |
| `right …` | The option of the right |
| `end` | Closes the card |

A card whose `left`, `right` or `text` is missing is not in the deck, and an unknown keyword is ignored.

**The words of a card are written in the panel of its face**, four lines at scale 4 with the system face:
about fifty letters. A long text goes down one step of size until it fits, so a deck can say more, and a
person reads it worse. The `text` of a card is the words of the choosing card, the third part of the option
is the reply of the outcome and the `text` of an ending is the card that says why the king died.

```
ending church_low church low
    img  CARD: THE EMPTY ALTAR
    text The bishop has left the court. Without a blessing the nobles take the crown. The king is dead.
    need -bishop_friend
end
```

An **ending** is `ending <id> <bar> <low|high>` with `img`, `text` and an optional `need`. It is the card
of the death: the king dies when `<bar>` reaches `low` (0) or `high` (100). The first ending of the file
whose bar, edge and condition hold is the one shown, so a deck wants one for every bar and every edge.

### Conditions and effects

A **condition** is a list of tests joined by ` and `, and all of them have to hold:

| Test | Holds when |
|---|---|
| `army<30` | the bar is below the number (also `church>70`) |
| `+crusade` | the flag is set |
| `-crusade` | the flag is not set |

An **effect list** is a list of things joined by `,`:

| Effect | What it does |
|---|---|
| `church+10` | adds to a bar; `people-6` takes away. A bar never leaves 0..100 |
| `set:crusade` | sets a flag; `clear:crusade` takes it away (it is how a card unlocks another) |
| `if army<30 { church+10 } else { people-4 }` | what happens depends on the board; the two halves are effect lists of their own, and the `else` is optional |

The flags of progress and the cards already seen are kept in the game file, so a card that unlocks
another one keeps it unlocked across a close of the app.

## The page

The card is the page: no header, no title, no key —a card of a board game in the middle of the glass, the
four bars as marks in the top right corner, and the words of the moment under the card.

- **The card** (`ui.view3d`, 444 × 636 px on the 540 × 892 view: ratio 0.70, 48.3 × 69.1 mm). Its face is
  `res/cards/<id>.png` —the title, the illustration and a blank panel— and the app writes the words of the
  card in that panel (`draw_the_words`). An app without that file draws the placeholder face: the same border,
  the name of the card at the top and the box of the picture (`draw_the_card`).
- **The panel is the app's** (`draw_the_panel`): whatever the picture leaves below 68% of its height —the box it
  drew there, or the bottom of its illustration— a white box with the double frame covers it, and the words go
  inside. A picture that leaves the bottom third empty, as `res/image-prompt.md` asks, is covered by nothing.
- **The face is a texture and the view is what turns it** (0.3.0): the card is drawn on a canvas of its own, the
  capture is written as the `ICS1` of the system beside a `V3D1` model of one quad (`/data/card_kingdom/face.ics`
  and `face.mesh`), and the view samples it, so the picture and the words turn together. Nothing is repainted
  by the page while the finger moves: the pose of a frame is one call of the kernel (`pose`). An app whose album
  cannot be written falls back to a canvas and the card slides without turning.
- **The four bars** (`ui.canvas` of a row in the top right): a mark and the number at scale 4 — a cross for
  the church, a head and shoulders for the people, a shield for the army and a coin for the treasure.
- **The words under the card** (`ui.label`, two lines at scale 4, ink 0 on paper 15): the option that the
  finger is holding while the card is dragged, the effect of the choice and `Tap or swipe to go on` after it,
  and `King N, T turns. Best: B.` with `Tap for a new king` when the king is dead.

**The gesture is `touch.gesture()`**: a finger that lands on the card drags it. The card **turns** into the
gesture —up to 4° about its middle, the corners sweeping the paper it was given— and walks 10 px with the
finger. Past 4 mm the option of that side is said under the card (`Release to choose`); at 10 mm (90 px) the
finger leaves and the card takes that option; with less it goes back where it was, clean. **The card of a
result and the card of a death go on either way**: they are read and not chosen, so a swipe of 10 mm to any
side does what a tap does (`Release to go on`, `Release for a new king`). A **tap** anywhere does the same.
**There is no back key**: the way out is the three taps of the glass, which are the system's
(`touch.triple_tap_close` is not touched).

The page is painted once per turn —`gl16`, the sixteen levels without the blink— and the frames of the turn
are painted in `du`, the fast pass of the panel, only while the finger walks.

## The state session

The shape of the view is kept in `sys.session('state', 1024)` under `kLayout = 'v2'`: the layout and
nothing else, because the page has no widget that takes the ring of the dial. The game in progress —the
bars, the flags, the card on the table and the ending— is **data of the app**, not shape, and lives in its
own file (docs/30, docs/45). The capture of the stage for the lean lives in `sys.session('card', …)`, a
session of its own that the app throws away with `sys.session_destroy('card')` when it ends: a block that
lives would be written to the card at every pause (docs/75).

## Its data

The app keeps its own ground in `/data/card_kingdom/` (docs/70):

- `game.txt` — the reign in progress: the number of the king, the turns, the four bars, the card, the
  option that was taken, the flags and the cards seen. A file that is not of the format `card_kingdom 1` is
  thrown away and the game begins again.
- `face.ics`, `face.mesh` — the face of the card on the glass and its model: the picture the view turns, made
  again at every page and thrown away with the app (its size is the card, about a hundred and forty kilobytes).

## Files

- `card_kingdom.lua`
- `res/cards.txt` — the deck
- `res/endings.txt` — the death cards
- `res/image-prompt.md` — the prompt of the pictures of the cards
- `res/prompt/<id>.txt` — the prompt of that card with its title and its words filled in, one file per card and
  nothing else in it: `tools/card_kingdom_faces.py --prompt-files` writes them again when the deck changes, and
  leaves alone the ones that are named `DONE_<id>.txt` (a prompt that has been answered)
- `prompts.md` — the same prompts in one file, in the order of the deck: `tools/card_kingdom_faces.py --prompts`
- `tools/card_kingdom_faces.py` — from the generated picture to the face the app reads
- `res/cards/` — the faces: `<id>.png`, nine hundred and thirty-eight by one thousand three hundred and forty and
  **one bit a pixel** (ink and paper, about fifty kilobytes). An app that has none still plays: the placeholder
  face is drawn in its place
- `res/source/` — the pictures an image generator gave, one per card and named by its id (`bishop_tithe.png`):
  three megabytes each, kept by the repository and never carried to a disk. `tools/card_kingdom_faces.py` turns
  them into the faces of `res/cards/` (`--check` says which cards have none)
- `res/icon-source.png`, `res/icon.png`

## Boards

It is installed on `m5stack-atom`, `m5stack-atom-matrix`, `m5stack-paper`, `lilygo-t5s3-epaper-pro`, `ttgo-t-koala`, `esp32dev`.
It asks for `display`.
