# Medieval Times — deck guide

This is the authoring guide for the **Medieval Times** deck of **Card Kingdom**. It explains the files of the
deck, the rules of the card language, the current content, the tone and the picture style, and the exact steps
for an author (human or LLM) to add cards, characters, stories and endings without breaking the game.

## What is in the folder and what is local

The deck folder is `apps/card_kingdom/res/decks/medieval_times/`.

**Files kept in the repository:**

| Path | What it is |
|---|---|
| `README.md` | This guide |
| `deck.json` | The metadata of the deck (name, values, year, counts, version, size) |
| `cards.txt` | The cards and their two options |
| `endings.txt` | The cards that explain why a king died |
| `cover.png` | The full cover of the big card in the deck chooser, with no text or empty panel (938 × 1340, one bit) |
| `cards/<id>.png` | The face of every card and ending (938 × 1340, one bit) |
| `icons/<key>.png` | The four value icons: `church.png`, `people.png`, `army.png`, `treasury.png` (256 × 256, one bit) |
| `source/` | The pictures the image generator gave (large, colour or grey PNGs), kept in the repository; they do not travel to littlefs or the SD card |

**Files kept only on the author's machine and never uploaded:**

| Path | What it is |
|---|---|
| `prompt/<id>.txt` | One generated prompt per card, ready to paste into an image generator |
| `prompts.md` | All the generated prompts in one file |

`prompt/` and `prompts.md` are in `.gitignore`: they are working files, not part of the repository. The
`source/` pictures are kept in the repository as the source of the faces, but neither they nor the prompts
travel to littlefs or the SD card. The style template lives in this guide so new faces can be made.

The tool that makes the faces is `tools/card_kingdom_faces.py`; it reads this deck by default and accepts
`--deck medieval_times` for any deck under `res/decks/`.

## The world of Medieval Times

The deck is a small medieval kingdom around the year **1000**. The king rules by balancing four powers:

| Bar | Name shown | What it represents |
|---|---|---|
| `church` | Church | The bishop, the faith, the priests and the people's fear of heaven |
| `people` | People | The peasants, the town, the harvest and the crowd |
| `army` | Army | The general, the soldiers, the walls and the pride of the court |
| `treasury` | Treasury | The treasurer, the taxes, trade, gold and the merchants |

- Every bar begins at **50** and runs from **0 to 100**.
- A bar that reaches **0** or **100** ends the reign immediately: the king dies and an ending card explains
  why.
- If several bars reach an edge at once, the game checks them in the fixed order `church`, `people`, `army`,
  `treasury`; the first one at 0 gives the `low` edge, at 100 the `high` edge.
- The year starts at `start_year` (`1000` in `deck.json`) and rises by one with every decision.
- Cards already seen are remembered while the deck is not exhausting its available pool; a new king restores
  the four bars to 50 and clears the flags, but keeps the year and the cards seen. When every eligible card
  has been seen, the pool starts again.
- A card with a `need` condition comes into the pool only while the condition holds. Cards without `need` are
  always available.

### The value icons

The four icons of the values are in `icons/`: `church.png`, `people.png`, `army.png` and
`treasury.png`. They are 256 × 256 one-bit black ink on white paper, with a 12% clear margin and a
bold mark readable at 28 px. A deck can also name them after the label in `values`
(`icons/<label>.png`, lowercase); the app looks for the label first, then the engine key, and draws
its built-in vector mark when neither exists. When a deck is extended or its values are renamed, keep
the four icons beside `cards/`, in the same deck folder.

### Tone and style of the writing

- Short, dry, concrete sentences in the present tense, third person. One sentence for the situation, one
  short sentence for the reply.
- Every card is a **dilemma with a cost**: an option that feeds one pillar usually takes from another. Avoid a
  free option with no downside unless it is a deliberate small event.
- Medieval and grounded, with a touch of political cruelty and folk belief (bishop, tithes, relics, witches,
  comets, plague, crusades, hungry villages, ambitious nobles, paid soldiers). No high fantasy, no magic
  systems, no modern vocabulary.
- Recurring characters are introduced by a title, not a proper name: **the bishop**, **the general**,
  **the treasurer**, **the miller**, **the queen**, **the jester**, **the doctor**, **the merchant**, **the
  princess**, **the noble**, **the admiral**. A character card may return later with the same face and a
  different situation.
- Options are short imperative actions (`Pay the tithe`, `March north`, `Refuse`). The reply is what happens
  next (`The bishop blesses the crown.`, `The soldiers grumble.`).
- Endings are one sharp sentence that says how the reign ended and what it cost.

### Sizes that fit the screen

The card panel is four lines at scale 4 on the 540 × 892 view. The app shrinks a long text one step at a time,
down to scale 2, so a text that is too long becomes hard to read. Keep the text in these ranges:

| Field | Target | Observed maximum in this deck |
|---|---|---|
| `text` of a card or an ending | 35–55 letters, one or two short sentences | 53 letters |
| option part of `left`/`right` | 2–4 words | 17 letters |
| third part (`say`) of `left`/`right` | one short sentence | 33 letters |
| `img` title (`CARD: ...`) | 2–5 words | 23 letters |
| effect deltas | usually ±4 to ±14 per bar; two or three effects per option | 68 letters in a conditional list |

## Files and formats

### `deck.json`

```json
{
  "name": "Medieval Times",
  "theme": "Medieval kingdom",
  "description": "Four bars decide how long the king rules.",
  "version": "1.0.0",
  "start_year": 1000,
  "cards": 40,
  "endings": 9,
  "size": 2796537,
  "values": {
    "church": "Church",
    "people": "People",
    "army": "Army",
    "treasury": "Treasury"
  }
}
```

- `name` is required: a folder without a readable `deck.json` with `name` is not shown in the chooser.
- `values` has exactly the four keys `church`, `people`, `army`, `treasury`; each value is the word the app
  prints in the bars and previews. Keep those keys unchanged in this deck.
- `start_year` is the year of the first turn. `cards` and `endings` are the counts shown in the chooser; keep
  them equal to the real numbers in `cards.txt` and `endings.txt`.
- `size` is the byte size of the deck the app carries: `README.md`, `deck.json`, `cards.txt`,
  `endings.txt`, `cover.png`, every file in `cards/` and every file in `icons/` (not `source/`, `prompt/` or
  `prompts.md`). Recompute it
  after any change that adds or edits files:

  ```sh
  python3 - <<'PY'
  import json, os
  base = "apps/card_kingdom/res/decks/medieval_times"
  skip_dirs = {"source", "prompt"}
  skip_files = {"prompts.md", "image-prompt.md"}
  json_path = os.path.join(base, "deck.json")
  data = json.load(open(json_path, encoding="utf-8"))
  for _ in range(4):
      open(json_path, "w", encoding="utf-8").write(json.dumps(data, indent=2, ensure_ascii=False) + "\n")
      total = 0
      for at, dirs, files in os.walk(base):
          dirs[:] = [d for d in dirs if d not in skip_dirs]
          for name in files:
              if name in skip_files:
                  continue
              total += os.path.getsize(os.path.join(at, name))
      if total == data["size"]:
          break
      data["size"] = total
  print("size", data["size"])
  PY
  ```

  The loop exists because writing a `size` with more digits changes the byte size of `deck.json` itself; it
  stops when the number and the bytes agree.

### `cards.txt`

Plain text, one thing per line in the form `keyword rest of the line`. A `#` starts a comment to the end of
the line and blank lines are ignored. A card is closed by `end`.

```text
card bishop_tithe character church
    img   CARD: THE BISHOP
    text  The bishop asks for a tenth of every harvest.
    left  Pay the tithe | church+12, people-8 | The bishop blesses the crown.
    right Refuse | church-12, people+6 | He calls you a miser in church.
end
```

| Line | Meaning |
|---|---|
| `card <id> <kind> [<who>]` | Opens a card. `<id>` is lowercase snake_case and unique across cards and endings. `<kind>` is `normal`, `character` or `event`. `<who>` is optional metadata for a recurring character: `church`, `people`, `army` or `treasury` |
| `img <words>` | Title of the card face (`CARD: THE BISHOP` in the files; the leading `CARD:` is stripped by the tools). It is the placeholder title and the title printed on the face; keep it consistent with the generated image |
| `text <words>` | The words of the choosing card. Repeating `text` adds another paragraph (the app joins them with a space) |
| `need <condition>` | Optional. The card enters the draw pool only while the condition holds |
| `effect <effects>` | Optional. Applied when the card is drawn, before the choice (this is what `event` cards use, but any card may have one) |
| `left <option> \| <effects> \| <say>` | The left option. Three parts separated by `|`: the option shown in the side band, the effects, and the reply shown on the outcome card. A word never contains `|` |
| `right <option> \| <effects> \| <say>` | The right option, same shape |
| `end` | Closes the card |

A card without `left`, `right` or `text` is ignored by the parser. Unknown keywords are ignored. Keep the
indentation and `end` on their own line for readability, but the parser depends only on the keywords.

`<kind>` and `<who>` are authoring metadata: the game does not change its rules by kind; `kind` appears in
the probe log and `who` groups the recurring characters. `event` means "a card with an automatic `effect`";
`character` means "one of the recurring figures"; `normal` is everything else.

### `endings.txt`

The same line syntax with `ending <id> <bar> <low|high>`, `img`, `text`, an optional `need`, and `end`:

```text
ending church_low church low
    img  CARD: THE EMPTY ALTAR
    text The bishop has left the court. Without a blessing the nobles take the crown.
end
```

- `<bar>` is `church`, `people`, `army` or `treasury`; `<low|high>` is the edge (`0` or `100`).
- The app picks **the first ending in this file** whose bar, edge and `need` hold. Keep a conditional ending
  before the generic one for the same bar and edge (as `people_low_heir` is before `people_low`).
- Every bar and every edge must have at least one ending. The current deck has exactly nine: one for each of
  the four bars and two edges, plus the conditional `people_low_heir` that replaces the generic `people_low`
  while the `heir` flag is set.
- Ending `text` is the card of the death: 35–55 letters, why the king died.

### Conditions

A condition is tests joined by ` and `; all must hold. A missing `need` means true; a malformed condition
never holds (it fails closed).

| Test | Holds when |
|---|---|
| `army<30` | the named bar is below the number (`<` or `>` with an integer; bars are `church`, `people`, `army`, `treasury`) |
| `church>70` | the named bar is above the number |
| `+crusade` | the flag is set |
| `-crusade` | the flag is not set |

Flags are `[A-Za-z0-9_]+`. Use a flag to connect a story: a card sets it and a later card requires it.

### Effects

An effect list is a comma-separated list of effects; the parser also accepts effects separated only by
spaces, but commas make it readable:

| Effect | What it does |
|---|---|
| `church+10` / `people-6` | adds to or takes from a bar; bars are clamped at 0 and 100 |
| `set:crusade` / `clear:crusade` | sets or clears a flag |
| `if army<30 { church+10 } else { people-4 }` | conditional effect list; the `else` is optional |

Effects are applied in order. If an effect takes any bar to 0 or 100, the reign ends at that moment; an
`effect` on a drawn card can kill the king before the player chooses.

### `cover.png` and `cards/<id>.png`

- Both are **938 × 1340 pixels**, portrait, ratio 0.70, **one bit per pixel** (two tones: ink and paper).
- `cards/<id>.png` is the face of a card or ending with that `<id>`. A missing face is not fatal: the app
  draws the placeholder face, with the title and a blank picture box. A complete deck supplies a face for
  every card and ending in `cards/`. The bottom third of a card face stays empty for the words of the game.
- `cover.png` is the **full illustration** of the big card of the chooser: no printed text, no title and no
  empty panel, because the app draws the deck's name beside the card. The illustration fills the whole card
  inside its double border.
- The faces are made from the generated pictures in `source/` by
  `python3 tools/card_kingdom_faces.py --deck medieval_times`.

### The cover prompt

Use this prompt for `cover.png` (portrait, 938 × 1340, one bit, no text and no reserved panel):

```text
A black-ink antique wood engraving printed on white paper, portrait, 938 x 1340 pixels, ratio 0.70:1 — a book cover with no lettering.

A medieval kingdom around the year 1000: a crowned king sits on a carved stone throne in the centre, holding a sword across his knees, wary and resolute. Behind him rise a hilltop castle and a church tower; around the throne stand a bishop with a crozier, a scarred general with a banner, a peasant holding a sheaf of wheat, and a treasurer with a strongbox and scales. One centred and frontal composition with air around the figures, thick clean black lines and fine hatching for the shadows, flat white paper, strong contrast.

Style: antique wood engraving like a plate of a medieval bestiary — bold black ink on flat white paper, thick clean lines, hatching, no colour, no grey washes, no gradients, no photograph, no modern elements.

A double printed border 33 px inside the edge with a small ornament in each corner. The illustration fills the whole card from border to border: no text, no letters, no title, no caption, no numerals, no writing on banners or scrolls, and no empty panel or reserved space for text anywhere. Pure black ink on white paper.
```

## Current content of the deck

The deck has **40 cards** and **9 endings**: 16 `character`, 17 `normal` and 7 `event`. The flags and the
stories already present are:

| Flag | Set by | Used by | Cleared by |
|---|---|---|---|
| `bishop_friend` | `bishop_roof` (left) | unlocks `bishop_crown` | — |
| `north_war` | `general_war` (left) | unlocks `north_loot` | `general_pay` (left) |
| `heir` | `heir` (left) | unlocks `heir_grown`; selects `people_low_heir` | — |
| `jester_friend` | `jester_mock` (left) | unlocks `jester_crown` | — |
| `merchant_friend` | `merchant_loan` (left) | unlocks `merchant_vault` | — |
| `alliance` | `princess_visit` (left) | unlocks `princess_war` | — |
| `holy_war` | `crusade` (left) | unlocks `crusade_home` | — |

The cards already in the deck, grouped by the section comments of `cards.txt`:

| Section | Cards |
|---|---|
| Church | `bishop_tithe`, `bishop_roof`, `bishop_crown` (`+bishop_friend`), `witch`, `monks`, `crusade`, `crusade_home` (`+holy_war`) |
| Army | `general_war`, `north_loot` (`+north_war`), `general_pay`, `champion`, `walls`, `admiral_fleet` |
| People | `miller_tax`, `peasant_bread`, `fair`, `old_soldier`, `heir`, `heir_grown` (`+heir`), `jester_mock`, `jester_crown` (`+jester_friend`), `doctor_bleed` |
| Treasury | `treasurer_tax`, `treasurer_feast`, `road`, `merchant_loan`, `merchant_vault` (`+merchant_friend`), `princess_visit`, `princess_war` (`+alliance`), `noble_title` |
| Events | `plague` (`effect if treasury<30 { people-6 } else { church+4 }`), `storm` (`people-4`), `bandits`, `comet` (`church+4`), `flood` (`people-4, if people<40 { people-6 }`), `spy`, `famine` (`people-6 if people<50 { people-4 }`) |
| Other normal cards | `harvest_tax`, `duel`, `spring` |

The endings already in the file, in selection order:

| Ending | Bar and edge | `need` | Text |
|---|---|---|---|
| `church_low` | church low | — | The bishop left the court. The nobles took the crown. |
| `church_high` | church high | — | The church rules now. The king sings hymns in a cell. |
| `people_low_heir` | people low | `+heir` | Your own son rides at the head of the hungry. |
| `people_low` | people low | — | The hungry are at the gates with torches. |
| `people_high` | people high | — | They love the king so much they crown a statue. |
| `army_low` | army low | — | The soldiers opened the gates at night. |
| `army_high` | army high | — | The general has an army loyal to him alone. |
| `treasury_low` | treasury low | — | No gold for the guards: the castle is cold. |
| `treasury_high` | treasury high | — | The vaults are full and the poor are forgotten. |

## The picture style and prompt

Every card and ending face follows one style. The block below is the template: `{{TITLE}}` is replaced by
the `img` title in Title Case (for example `The Bishop`) and `{{TEXT}}` by the `text` of the card or ending.

```text
A black-ink woodcut printed on white paper, portrait, 938 x 1340 pixels, ratio 0.70:1 — the face of a card.

Style: antique wood engraving, like a plate of a medieval bestiary — thick clean black lines with hatching for
the shadows, flat white paper, strong contrast, one centred and frontal subject with air around it. Black and
white only: no colour, no grey washes, no gradients, no photograph.

The card is three bands, top to bottom:
1. a double printed border 33 px inside the edge, with a small ornament in each corner;
2. the top two thirds: the title at the very top, centred, in bold serif capitals, its letters 70 px high:
   {{TITLE}}
   and under it the illustration, which ends by itself at two thirds of the height: {{TEXT}}
3. the bottom third, from 68% to 96% of the height and from 6% to 94% of the width: a framed rectangle, a
   third of the whole card, completely empty inside — nothing written, nothing drawn, no ornament in it.
```

Rules for the pictures:

- Generate a portrait picture of ratio 0.70 (the tool resizes to 938 × 1340 and turns it to one-bit ink
  with a threshold of 150; the prompt asks the generator for 938 × 1340 already).
- The **bottom third must be completely empty**: the app covers it with its white panel and writes the card
  words there. A picture that fills that third loses its art under the panel.
- The title printed on the picture must match the `img` line without `CARD:` (for example `CARD: THE BISHOP`
  is `The Bishop`).
- One centred, frontal subject, strong black-and-white contrast, no grey tones, no colour, no photograph.
- The picture is for the card id, not the title: if two cards share a title but tell different scenes, give
  each its own file `<id>.png` and its own prompt.

### Generating a card face

1. Add the card or ending to `cards.txt` or `endings.txt` (with a unique id and its `img` and `text`).
2. Generate the prompt files (local only; they are ignored by git):

   ```sh
   python3 tools/card_kingdom_faces.py --deck medieval_times --prompts
   python3 tools/card_kingdom_faces.py --deck medieval_times --prompt-files
   ```

   `--prompts` rewrites `prompts.md`; `--prompt-files` writes `prompt/<id>.txt` and leaves a file named
   `DONE_<id>.txt` alone.
3. Paste the prompt into an image generator and save the answer as `source/<id>.png` (or a `.png` named by the
   title when that title belongs to exactly one card). The source pictures are kept in the repository but do
   not travel to littlefs or the SD card.
4. Convert the source pictures into the faces the app reads:

   ```sh
   python3 tools/card_kingdom_faces.py --deck medieval_times
   python3 tools/card_kingdom_faces.py --deck medieval_times --check
   ```

   The first writes `cards/<id>.png` as 938 × 1340 one-bit PNGs; `--check` says which cards have no face,
   which faces have the wrong size or tones, and whether `cover.png` is missing.
5. Recompute `cards`, `endings` and `size` in `deck.json` (see above). The counts and the size are shown in
   the chooser.

## Extending the deck: checklist for an LLM

Use this checklist when asked to add content to Medieval Times:

1. **Read first**: this guide, `deck.json`, `cards.txt` and `endings.txt`. Do not duplicate an existing id or
   an existing flag; do not rename existing ids (the save files remember card and ending ids).
2. **Choose the scope**: a new recurring character, a new arc on an existing flag, a batch of normal
   decisions, new events, or new endings. Keep the four pillars balanced.
3. **Write the cards**:
   - Use lowercase snake_case ids (for example `bishop_relic`, `general_siege`). Prefix the id with the
     character or theme when it belongs to an arc.
   - Use `character` + `who` for a recurring titled figure, `event` for a card that changes the bars as it is
     drawn (`effect`), `normal` for every other dilemma.
   - Put the situation in `text` (35–55 letters), a short imperative in each option, the effects in the
     middle, and a short consequence in the last part (`say`).
   - Make each option a trade-off; use `set:<flag>` and `need +<flag>` for a follow-up card; use
     `clear:<flag>` only when the story really ends the flag. Use `if <condition> { ... } else { ... }` when
     the result depends on the board.
   - Do not write a malformed `need` or effect: conditions are `bar<number`, `bar>number`, `+flag`, `-flag`
     joined by ` and `; effects are `bar+n`, `bar-n`, `set:flag`, `clear:flag` and `if ... { ... } else { ... }`.
   - Keep at least a few always-available cards; a pool with no eligible card ends the reign.
4. **Write new endings only when needed**:
   - Keep one generic ending for every bar and edge; if a new ending is conditional (`need`), put it
     **before** the generic ending of the same bar and edge, because the first match wins.
   - The ending `text` says why the king died; the ending `img` is its picture title.
5. **Update the metadata**: add the new `cards` count, the new `endings` count, bump `version` when the deck
   changes (for example `1.1.0` for new cards), and recompute `size` with the exact calculation above.
6. **Make the pictures** following the picture style and the five steps above. Use one `<id>.png` per new
   card or ending. If a new card wants the same art as an existing card, the face file can be copied to the
   new id, but the title and the scene must still make sense for the new card.
7. **Check**:
   - Every card has `text`, `left` and `right` with three `|` parts.
   - Every `need`/`effect` is valid and every flag set has a card that uses it (or explains the story).
   - Every card and ending id has a face in `cards/` (or accept the placeholder while the art is pending).
   - `python3 tools/card_kingdom_faces.py --deck medieval_times --check` passes.
   - `deck.json` counts and `size` match; `source/` is kept in the repository while `prompt/` and `prompts.md` stay ignored by git.

### Minimal templates

```text
card new_face normal
    img   CARD: THE NEW FACE
    text  The new face asks for land and a title.
    left  Grant it | church+8, people-6 | The court approves.
    right Refuse  | church-6, people+6 | The street remembers.
end

card new_followup normal
    img   CARD: THE NEW FACE
    text  The new face returns with a larger demand.
    need  +new_arc
    left  Pay again | treasury-10, church+6 | The bells ring for a day.
    right End it    | church-6, people+4 | The matter is closed.
end
```

```text
ending people_low_new people low
    img  CARD: THE NEW ENDING
    text One short sentence that tells how this king fell.
    need +new_arc
end
```
