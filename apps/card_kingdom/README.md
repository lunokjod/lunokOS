# Card Kingdom

A king drags the cards left or right and taps to choose: four bars —church, people, army, treasury— and a realm that ends when one of them reaches the edge. The cards are text files beside the app.

## The rules

- The four bars run from **0 to 100** and begin at **50**. A bar that reaches **0** or **100** ends the
  reign: the king dies and the card that explains why is shown.
- A card has two options, **left** and **right**. A drag moves the card to one edge and a tap takes that
  option; the choice applies its effects, the bars move and the card says what happened; a tap goes on to
  the next card.
- **Event cards** carry an `effect` that falls as the card comes out, before anything is chosen.
- A card that has been drawn is not drawn again while another one is waiting; when everything that can
  come out has been seen, the deck comes round again.
- The score is the number of **kings** (how many have ruled) and the **turns** of the one who is dead:
  `King 3, 12 turns. Best: 9.`
- **The years pass**: the game keeps a **year** that begins at the starting year of the deck
  (`start_year` in `res/deck.txt`, `1000` for **Medieval Times**) and goes up by one with every decision;
  the count of elapsed years is shown with it (`Year 1000 · 0 years`) and saved in `game.txt`.
- **The cards already seen are kept across kings**: a new king starts the four bars again at 50, the
  friends and wars of the dead king go, the year goes on, and the deck goes on from where it was.

## The card files

Everything the game says is in text files of `res/`: **`cards.txt`** (the cards and their options),
**`endings.txt`** (why a king dies) and **`deck.txt`** (the deck's name, starting year and the name each
of the four values is shown with). Plain text, one thing per line, `keyword rest of the line`; a `#`
starts a comment that goes to the end of the line and blank lines are ignored. An app reads them at
`/res/cards.txt`, `/res/endings.txt` and `/res/deck.txt`, so a deck can be edited with the editor of the
system and no line of Lua is touched.

```
name Medieval Times
start_year 1000

value church Church
value people People
value army Army
value treasury Treasury
```

The keys `church`, `people`, `army` and `treasury` are the ones `cards.txt` uses in conditions and
effects; the `value` lines only change the name shown for each one.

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

A condition that is not one of these tests never holds: a card with a malformed `need` never comes out,
and an `if` with a malformed condition takes its `else` (or does nothing when it has no `else`).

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
years and the four bars as marks in the top right corner, and the words of the moment under the card.

- **The card** (`ui.canvas` of the stage, 380 × 542 px on the 540 × 892 view: ratio 0.70, 41.3 × 58.9 mm).
  Its face is `res/cards/<id>.png` —the title, the illustration and a blank panel— and the app writes the
  words of the card in that panel (`draw_the_words`). The card does not turn: a drag moves it in **one step**
  to the edge it points to, leaving the opposite side band of 160 px free; the stage keeps the still page in
  `sys.session('card', …)`, so the step is one blit of the capture, not a picture read or a texture turned.
  The capture stays while the app is open: when the next face is the same card —the result of a choice is
  painted on the same face— the stage is blitted back from it and only the panel changes, without reading
  the picture again.
  An app without that file draws the placeholder face: the same border, the name of the card at the top and
  the box of the picture (`draw_the_card`).
- **The panel is the app's** (`draw_the_panel`): whatever the picture leaves below 68% of its height —the box it
  drew there, or the bottom of its illustration— a white box with the double frame covers it, and the words go
  inside. A picture that leaves the bottom third empty, as `res/image-prompt.md` asks, is covered by nothing.
- **The arrow over the card** (`draw_the_arrow`): on a choosing card, when it takes its step, a white disc
  with a thick rim and a big black arrow appears over the card pointing to the side of the slide; the card
  is aligned to that edge of the screen and stays there when the finger leaves until a tap takes the option
  or another drag moves it to the other side. On that tap the circle fills with ink and the arrow turns to
  paper as its pressed state before the page of the result arrives. An informative card does not move: it is
  passed with a tap.
- **The years and the four bars** (`ui.canvas` of the top right corner): above the counters, a clock mark and
  `Year 1000 · 0 years` in the secondary size —the clock is the `time` glyph of FontAwesome (U+F017), cut
  into `res/clock.ttf` by `tools/make_keys.py`; below it, a mark and the number at scale 4 — a cross for the
  church, a head and shoulders for the people, a shield for the army and a coin for the treasure. They stay
  plain during the drag and after the choice.
- **The side band** (`draw_the_side_panel`, 160 px on the opposite side of the card when it is aligned to an
  edge): while the card is positioned in the choosing phase it shows the text of the option of that side and
  the marks of the bars it would move, and stays there after the finger leaves. Each mark has **one fixed
  size** and its signed number beside it at scale 4 (`+12`, `-8`), with the condition of an `if` read
  against the board of this turn and the edge clamped. An option that moves no bar says `No values change.`.
- **The words under the card** (`ui.canvas`, ink 0 on paper 15): the words of the moment (two lines at scale
  4), the effect of the choice and the hint (`Drag left or right, then tap`, `Tap to go on`) in the secondary
  size below, and `King N, T turns. Best: B.` with `Tap for a new king` when the king is dead. The band
  stays as it is while the card takes its step: the consequences of the option are in the side band
  opposite the card.

**The gesture is `touch.gesture()`**: a finger that lands on the card takes it in **one step** to the left or
right edge, with the arrow over it and the text and signed marks of that option in the opposite side
band; moving the finger within the same side paints nothing new. **When the finger leaves the card stays
there**, and the option in the side band stays visible: a **tap** validates that position and takes the
option of that side. Dragging to the other side moves the card there instead. A tap with the card in the
middle chooses nothing. **The informative cards —the result of a choice and the death— do not move and
are passed with a tap**: they are read and not chosen (`Tap to go on`, `Tap for a new king`), and a swipe
does nothing. **There is no back key**: the way out is the three taps of the glass, which are the
system's (`touch.triple_tap_close` is not touched).

The page is painted once per turn —`gl16`, the sixteen levels without the blink— and the step of the card
is painted in `du`, the fast pass of the panel, once for each side change.

## The state session

The shape of the view is kept in `sys.session('state', 1024)` under `kLayout = 'v2'`: the layout and
nothing else, because the page has no widget that takes the ring of the dial. The game in progress —the
bars, the flags, the card on the table, the ending, the starting year and the year— is **data of the app**,
not shape, and lives in its own file (docs/30, docs/45). The capture of the stage lives in
`sys.session('card', …)` while the app is open, so the card can be blitted at the slide offset and a same
face is reused without reading the picture again; it is destroyed with the app (docs/75).

## Its data

The app keeps its own ground in `/data/card_kingdom/` (docs/70):

- `game.txt` — the reign in progress: the number of the king, the turns, the starting year and the current
  year, the four bars, the card, the option that was taken, the flags and the cards seen. A file that is not
  of the format `card_kingdom 1` is thrown away and the game begins again; a file of the old shape without
  the year reads the deck's starting year and the year as `start_year + turns`.

## Files

- `card_kingdom.lua`
- `res/cards.txt` — the deck
- `res/endings.txt` — the death cards
- `res/deck.txt` — the deck's name (`Medieval Times`), starting year (`1000`) and displayed names of the values
- `res/clock.ttf` — the clock mark, one glyph (`time`, U+F017) taken out of FontAwesome with
  `tools/make_keys.py --marks time=0x01`; icons CC BY 4.0 and font SIL OFL 1.1 (https://fontawesome.com)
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
