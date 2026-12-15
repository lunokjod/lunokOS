# Card Kingdom

Choose a deck and a king drags the cards left or right and taps to choose: four bars —church, people, army,
treasury— and a realm that ends when one of them reaches the edge. Every deck is a folder on the card in
`/sd/decks/`; the repository keeps the authoring copies under `res/decks/`, and the app also accepts them there.

## The rules

- **At startup the app shows the decks**: a grid with the decks and their names, a big card with the cover
  of the selected deck and its title beside it, its theme, description, year, cards, endings, version and
  size, and `Play`. A tap on a deck of the grid selects it and the cover, its title and its words change;
  `Play` starts its game. The deck in play
  has a `back` key at the top left that returns to the grid (the title on the system bar is the deck's name).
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
  (`start_year` in its `deck.json`, `1000` for **Medieval Times**) and goes up by one with every decision;
  the count of elapsed years is shown with it (`Year 1000 · 0 years`) and saved in the deck's game file.
- **The cards already seen are kept across kings**: a new king starts the four bars again at 50, the
  friends and wars of the dead king go, the year goes on, and the deck goes on from where it was.

## The deck folder

**Every deck is a folder in `/sd/decks/<id>/` on the SD card**; the repository keeps two authoring copies in
`res/decks/` —**Medieval Times** (`medieval_times/`) and **StarTravel** (`star_travel/`)— and the app also
accepts `/res/decks/<id>/`. **The decks are not uploaded to littlefs**: copy the deck folders to `decks/` at the
root of the card (`/sd/decks/`). An emulator build (`pio run -e emulator`) copies the repository decks to
`emulator/sd/decks/` without their local `source/` and `prompt/`. A folder on the SD card with the same id replaces
one in `res/decks/`; every
deck, wherever it lives, keeps its game in `/data/card_kingdom/<id>.txt`. It holds:

- `deck.json` — the deck's name, theme, description, version, starting year, number of cards and endings,
  size in bytes and the four values of the game in its `values` object (`church`, `people`, `army`,
  `treasury`, the names shown for each bar);
- `README.md` — the authoring guide of the deck: world, tone, formats, current content, picture style and
  the checklist to extend it (the guide of Medieval Times is also the guide for an LLM);
- `cards.txt` and `endings.txt` — the cards and the endings, described below;
- `cover.png` — the big picture of the grid: a full illustration of 938 × 1340 one-bit pixels, with no
  printed text and no empty panel (the app draws the deck's name beside the card; a deck without it gets
  the placeholder frame);
- `cards/` — the face of every card and ending (`<id>.png`);
- `icons/` — the four value icons as 256 × 256 one-bit PNGs: `<label>.png` from the deck's
  `values` label in lowercase (`science.png`, `crew.png`, …) or `<key>.png` (`church.png`, …); a
  deck without them keeps the app's vector marks.

The generated pictures (`source/`), the prompt files (`prompt/<id>.txt`) and `prompts.md` are local working
files: they are ignored by git and never uploaded. They are generated and consumed by
`tools/card_kingdom_faces.py --deck <id>`; the picture style is the fenced block of the deck's `README.md`.
`source/` does not travel to a disk either (docs/70).

`deck.json` is read with `json.get_string`/`json.get_int`, so its keys are flat inside `values` and the
description fits a sentence. The four keys of `values` are the engine's (`church`, `people`, `army`,
`treasury`) and never change; the strings are the labels shown on the glass. Medieval Times names them
Church, People, Army and Treasury; StarTravel names them Science, Crew, Security and Energy, while its
`cards.txt`, `endings.txt`, conditions and effects keep the engine keys.

```json
{
  "name": "Medieval Times",
  "theme": "Medieval kingdom",
  "description": "Four bars decide how long the king rules.",
  "version": "1.0.0",
  "start_year": 1000,
  "cards": 40,
  "endings": 9,
  "size": 2796276,
  "values": {
    "church": "Church",
    "people": "People",
    "army": "Army",
    "treasury": "Treasury"
  }
}
```

A folder in `/sd/decks/` or `res/decks/` without a readable `deck.json` with a `name` is not a deck of the
grid. Every deck is its own game: its cards, endings, values, year and flags, and its own save file in
`/data/card_kingdom/`.

## The card files

Everything the game says is in text files of the deck folder: **`cards.txt`** (the cards and their
options) and **`endings.txt`** (why a king dies), beside its **`deck.json`**. Plain text, one thing per
line, `keyword rest of the line`; a `#` starts a comment that goes to the end of the line and blank lines
are ignored. The app reads them at `/sd/decks/<id>/cards.txt` and `/sd/decks/<id>/endings.txt` (or under
`res/decks/<id>/` for a deck in the app's folder), so a deck can be edited on the card and no line of Lua is
touched.

The complete authoring guides — the world, the tone, the current characters, flags and endings, the picture
style block and a checklist to add cards, stories and endings with an LLM — are
`res/decks/medieval_times/README.md` and `res/decks/star_travel/README.md`.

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
| `card <id> <kind> [<who>]` | A card. `<kind>` is `normal`, `character` or `event`; `<who>` is the recurring character of a character card, in the deck's own names (`church`, `people`, `army` or `treasury` in Medieval Times; `science`, `crew`, `security` or `energy` in StarTravel) |
| `img <words>` | The name of the card in words of capitals: the title of its picture when there is one (`cards/<id>.png`, the deck's `README.md`) and the words of the placeholder face when there is not. Without it: `CARD: <ID>` |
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

The game page is the card: a card of a board game in the middle of the glass, the years and the four bars as
marks in the top right corner, the words of the moment under the card and the `back` key of 84 × 84 px at
the top left —the system mark, `icon = 'back'`— which returns to the grid of decks. The deck's name is the
title of the system bar (`ui.title`).

- **The grid of decks** (`ui.icon_grid` of `grid_entry` cells, 2 columns of 84 px = 9 mm high): every deck has
  its name at scale 4, wrapped and never cut, and the selected one is marked and inverted. A tap on a cell
  selects that deck and builds the page again with its cover and its words.
- **The big card** (`ui.canvas`: 326 × 466 px on the 540 × 892 view, ratio 0.70, 35 × 51 mm): the cover of
  the selected deck (`cover.png`, nine hundred and thirty-eight by one thousand three hundred and forty and
  one bit a pixel), drawn whole with no panel or text over it. A deck without a cover gets a double frame
  placeholder.
- **The deck's name** is a label beside the card, at scale 4 (down to 3 when the longest word does not fit),
  wrapped and never cut, in ink on paper.
- **The deck's words** under the cover, at scale 3 in ink on paper: the theme, the description, the starting
  year, the number of cards and endings, the version and the size in MB, all from `deck.json`. The `Play`
  key is 220 × 84 px at the bottom (9 mm high), its word at scale 4.
- **The card** (`ui.canvas` of the stage, 380 × 542 px on the 540 × 892 view: ratio 0.70, 41.3 × 58.9 mm).
  Its face is `cards/<card>.png` in the deck's folder (`/sd/decks/<id>/` on the card) —the title, the
  illustration and a blank panel— and the app
  writes the words of the card in that panel (`draw_the_words`). The card does not turn: a drag moves it in
  **one step** to the edge it points to, leaving the opposite side band of 160 px free; the stage keeps the
  still page in `sys.session('card', …)`, so the step is one blit of the capture, not a picture read or a
  texture turned. The capture stays while the app is open: when the next face is the same card —the result
  of a choice is painted on the same face— the stage is blitted back from it and only the panel changes,
  without reading the picture again. A deck without a face still plays: it draws the placeholder face, the
  same border, the name of the card at the top and the box of the picture (`draw_the_card`).
- **The panel is the app's** (`draw_the_panel`): whatever the picture leaves below 68% of its height —the box it
  drew there, or the bottom of its illustration— a white box with the double frame covers it, and the words go
  inside. A picture that leaves the bottom third empty, as the deck's `README.md` asks, is covered by nothing.
- **The arrow over the card** (`draw_the_arrow`): on a choosing card, when it takes its step, a white disc
  with a thick rim and a big black arrow appears over the card pointing to the side of the slide; the card
  is aligned to that edge of the screen and stays there when the finger leaves until a tap takes the option
  or another drag moves it to the other side. On that tap the circle fills with ink and the arrow turns to
  paper as its pressed state before the page of the result arrives. An informative card does not move: it is
  passed with a tap.
- **The years and the four bars** (`ui.canvas` of the top right corner): above the counters, a clock mark and
  `Year 1000 · 0 years` in the secondary size —the clock is the `time` glyph of FontAwesome (U+F017), cut
  into `res/clock.ttf` by `tools/make_keys.py`; below it, a mark and the number at scale 4 — a cross for the
  church, a head and shoulders for the people, a shield for the army and a coin for the treasure. When the
  deck has pictures in `icons/`, the marks of the bars and the side band are those pictures instead; the
  vector mark is the fallback. They stay plain during the drag and after the choice.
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
does nothing. **The back key of the game returns to the grid of decks**; the way out of the app is the
three taps of the glass, which are the system's (`touch.triple_tap_close` is not touched). A tap that
selected a deck on the grid does not choose a card: the first half second of the game is not a tap for it.

The page is painted once per turn —`gl16`, the sixteen levels without the blink— and the step of the card
is painted in `du`, the fast pass of the panel, once for each side change. The grid of decks is painted
with `gc16`, the wash that cleans the whole page when the selection changes the cover.

## The state session

The shape of the view is kept in `sys.session('state', 1024)` under `kLayout = 'v3'`: `screen` (`decks` or
`game`), `focus` (the id of the deck selected in the grid, so the page and the marked cell come back
where they were) and `side` (`left` or `right`) while the card waits at an edge for the tap. The deck whose
game is open is remembered in its own session, `sys.session('status', 128)`,
with its id: the state is erased on every real boot, and the open game is app data and not shape (docs/30,
docs/45). The game in progress —the bars, the flags, the card on the table, the ending, the starting year
and the year— lives in the deck's own file (docs/30, docs/45). The capture of the stage lives in
`sys.session('card', …)` while the app is open, so the card can be blitted at the slide offset and a same
face is reused without reading the picture again; it is destroyed with the app (docs/75).

**Another app's alarm window does not lose the game** (docs/30, docs/60): the system steps the page aside with
`on_pause`, `on_save` and `on_close` —the game and the shape are saved— and brings it back with
`app.args.restore`, the same `state`, `status` and deck file. When the window painted nothing,
`app.args.quiet` is true: the page is composed as usual and `ui.forget_damage()` drops the damage instead of
presenting it, so the glass stays the one the person left without a wash or a blink. If the card was waiting
at an edge, `side` puts it back there with its preview, ready for the tap.

## Its data

The app keeps its own ground in `/data/card_kingdom/` (docs/70). **Every deck has its own game file**:

- `<id>.txt` — the reign in progress of that deck: the number of the king, the turns, the starting year and
  the current year, the four bars, the card, the option that was taken, the flags and the cards seen. A file
  that is not of the format `card_kingdom 1` is thrown away and the game begins again; a file of the old
  shape without the year reads the deck's starting year and the year as `start_year + turns`. The first
  time `medieval_times` is opened, an old `game.txt` is read as its save if it has no file of its own.

## Files

The two decks under `res/decks/` are the repository authoring copies: **they are not uploaded to littlefs**
nor downloaded by an installation. Copy their folders to `/sd/decks/` on the card to play them.

- `card_kingdom.lua`
- `res/decks/medieval_times/` — the authoring copy of the deck of **Medieval Times**:
  - `deck.json` — its name, theme, description, version, starting year, cards, endings, size and the four values
  - `cards.txt` — the cards
  - `endings.txt` — the death cards
  - `cover.png` — the full cover of the big card of the grid, with no text or empty panel
  - `cards/` — the faces: `<id>.png`, nine hundred and thirty-eight by one thousand three hundred and forty
    and **one bit a pixel** (ink and paper, about fifty kilobytes). A deck without a face still plays: the
    placeholder face is drawn in its place
  - `icons/` — the four value icons (`church.png`, `people.png`, `army.png`, `treasury.png`, 256 × 256,
    one bit)
  - `README.md` — the authoring guide of the deck: the world, the tone, the formats, the current arcs and
    endings, the picture style block and the checklist for adding cards or endings (prepared so an LLM can
    extend the deck)
  - `prompt/<id>.txt` — local only and ignored by git: the prompt of that card with its title and its words
    filled in, one file per card and nothing else in it: `tools/card_kingdom_faces.py --prompt-files` writes
    them again when the deck changes, and leaves alone the ones that are named `DONE_<id>.txt` (a prompt
    that has been answered)
  - `prompts.md` — local only and ignored by git: the same prompts in one file, in the order of the deck:
    `tools/card_kingdom_faces.py --prompts`
  - `source/` — local only and ignored by git: the pictures an image generator gave, one per card and named
    by its id (`bishop_tithe.png`): three megabytes each, never uploaded and never carried to a disk.
    `tools/card_kingdom_faces.py` turns them into the faces of `cards/` (`--check` says which cards have
    none)
- `res/decks/star_travel/` — the authoring copy of the deck of **StarTravel**, an original 1960s-style space
  adventure:
  - `deck.json` — its name, theme, description, version, starting year, cards, endings, size and the four
    values (Science, Crew, Security, Energy on the engine keys `church`, `people`, `army`, `treasury`)
  - `cards.txt` — the cards
  - `endings.txt` — the endings
  - `README.md` — its authoring guide: the crew, the key mapping, the current arcs and endings, the picture
    style, the value icon and cover prompts and the checklist to extend it
  - `cards/` — the faces added as the generated images arrive; `cover.png` is the full cover of the chooser
    when it exists. The app draws the placeholder for every card, ending or cover that is not there yet
  - `icons/` — the four value icons (`science.png`, `crew.png`, `security.png`, `energy.png`, 256 × 256,
    one bit), named after the labels of `values`
- `res/clock.ttf` — the clock mark, one glyph (`time`, U+F017) taken out of FontAwesome with
  `tools/make_keys.py --marks time=0x01`; icons CC BY 4.0 and font SIL OFL 1.1 (https://fontawesome.com)
- `res/icon-source.png`, `res/icon.png`
- `res/splash.png` — the splash the system shows while the app loads, composed from `res/icon-source.png` with
  `python3 tools/app_splash.py --icon apps/card_kingdom/res/icon-source.png --title "Card Kingdom" --foot lunokOS --out apps/card_kingdom/res/splash.png`
- `tools/card_kingdom_faces.py` — from the generated picture to the face the app reads (`--deck <id>` for
  another deck under `res/decks/`)

## Boards

It is installed on `m5stack-atom`, `m5stack-atom-matrix`, `m5stack-paper`, `lilygo-t5s3-epaper-pro`, `ttgo-t-koala`, `esp32dev`.
It asks for `display`.
