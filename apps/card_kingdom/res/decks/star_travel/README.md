# StarTravel — deck guide

This is the authoring guide for the **StarTravel** deck of **Card Kingdom**. It is an original retro
space-adventure deck: a survey ship, a crew, a galaxy full of difficult choices and four bars that decide how
long the voyage lasts. Nothing here uses characters, ships, emblems or situations from an existing
franchise; the 1960s space serials are a mood, not a source.

The folder is `apps/card_kingdom/res/decks/star_travel/`.

## The world of StarTravel

The **ISV Wayfarer** is a survey ship of the Deep Survey League, far out on the rim in the year **2196**.
Its job is to chart lanes, answer distress calls, meet new peoples and keep the crew alive on a ship that is
always one repair short of trouble. The galaxy is old, strange and not especially interested in the mission.

### The four values

The game engine has four fixed bar keys. This deck gives them StarTravel names in `deck.json`, and the app
shows those names on the glass:

| Engine key | StarTravel value | What it represents |
|---|---|---|
| `church` | **Science** | Curiosity, research, truth and the cost of knowing |
| `people` | **Crew** | Morale, trust, sleep, food and the people who fly the ship |
| `army` | **Security** | Shields, orders, drills, boarding and the defence of the ship |
| `treasury` | **Energy** | Fuel, reactors, coils, power reserves and supplies |

**Important for writers and LLMs:** `cards.txt`, `endings.txt`, conditions and effects always use the
**engine keys** (`church`, `people`, `army`, `treasury`). `deck.json` only changes the label the app prints.
For example, `church+10` means **Science +10** and `treasury-8` means **Energy -8**. An ending for Science
uses `ending <id> church <low|high>`.

- Every bar begins at **50** and runs from **0 to 100**.
- A bar that reaches **0** or **100** ends the voyage immediately: the captain is finished and an ending
  card explains why.
- If several bars reach an edge at once, the app checks them in the fixed order `church`, `people`, `army`,
  `treasury`; the first one at 0 gives the `low` edge, at 100 the `high` edge.
- The year begins at `start_year` (`2196` in `deck.json`) and rises by one with every decision.
- Cards already seen are kept while the pool has another eligible card; a new captain restores the four bars
  to 50 and clears the flags, but keeps the year and the cards seen. When the pool runs out, it starts again.
- A card with `need` enters the pool only while the condition holds; a card without `need` is always
  available.

### The crew

The recurring figures are original and are introduced by role, not by a famous name:

| Figure | Role | `who` in cards | Temperament |
|---|---|---|---|
| Captain Mara Venn | Commanding officer | `crew` | Practical, stubborn, protects the crew |
| First Officer Talia Reed | Second in command, landings | `crew` | Calm, ambitious, earns trust |
| Dr. Orin Sable | Science officer | `science` | Curious to the point of danger |
| Chief Engineer Bram Kito | Engines and power | `energy` | Practical, proud of the ship, allergic to waste |
| Dr. June Halley | Ship's doctor | `crew` | Dry, humane, argues for the crew's rest |
| Chief Tam Okoro | Security | `security` | Suspicious, disciplined, keeps the doors shut |

### Tone and style of the writing

- Short, clean sentences in the present tense, third person. One situation, two choices, one consequence.
- **Every choice is a trade-off**: feeding Science costs Energy or Crew; protecting Security costs Crew or
  Energy; saving the crew usually costs Science or Security. Do not write a free option unless it is a small
  event with an automatic cost.
- Optimistic about space, unsentimental about command. The danger is human, political, technical or
  genuinely alien; no magic, no modern slang, no grimdark.
- Recurring people return with the same face and a new problem: Sable wants to scan or keep something; Kito
  wants power or a repair; Halley wants the crew rested; Okoro wants the doors locked; Reed wants trust;
  Venn has to carry the bill.
- Options are short imperative phrases (`Scan it`, `Tell the truth`, `Board them`). The reply is a short
  consequence (`The nebula answers with light.`, `The crew exhales.`).
- Endings are one sharp sentence that says how the voyage (or the captain) ended.

### Sizes that fit the screen

The card panel is four lines at scale 4 on the 540 × 892 view; the app shrinks long text down to scale 2.
Keep to these ranges:

| Field | Target | Observed in this deck |
|---|---|---|
| `text` of a card or an ending | 35–55 letters, one or two sentences | up to about 55 |
| option part of `left`/`right` | 2–4 words | up to about 17 letters |
| third part (`say`) of `left`/`right` | one short sentence | up to about 38 letters |
| `img` title (`CARD: ...`) | 2–5 words | up to about 24 letters |
| effect deltas | usually ±4 to ±12 per bar, two or three effects per option | — |

## Files and formats

### What is in the folder

Kept in the repository:

- `deck.json` — metadata of the deck;
- `README.md` — this guide;
- `cards.txt` — the cards;
- `endings.txt` — the endings;
- `cover.png` — the full cover of the chooser when it exists, with no text or empty panel (placeholder otherwise);
- `cards/<id>.png` — the face of every card and ending when it exists (placeholder otherwise);
- `icons/science.png`, `icons/crew.png`, `icons/security.png`, `icons/energy.png` — the four value
  icons, 256 × 256 one-bit PNGs;
- `source/` — the generated pictures (large, colour or grey PNGs), kept in the repository; they do not travel
  to littlefs or the SD card.

Local only, ignored by git and never uploaded:

- `prompt/<id>.txt` and `prompts.md` — generated prompts for the image generator.

### `deck.json`

```json
{
  "name": "StarTravel",
  "theme": "1960s space adventure",
  "description": "A survey ship, four resources and a galaxy that answers back.",
  "version": "1.0.0",
  "start_year": 2196,
  "cards": 40,
  "endings": 9,
  "size": 2067937,
  "values": {
    "church": "Science",
    "people": "Crew",
    "army": "Security",
    "treasury": "Energy"
  }
}
```

- `name` is required; a folder without a readable `deck.json` with `name` is not shown in the chooser.
- `values` must keep the four engine keys; the strings are the labels the app prints.
- `start_year` is the year of the first turn; `cards` and `endings` are the counts shown in the chooser;
  `version` is bumped when the deck changes.
- `size` is the byte size of the deck the app carries (`README.md`, `deck.json`, `cards.txt`,
  `endings.txt`, `cover.png`, every file in `cards/` and every file in `icons/`), excluding `source/`,
  `prompt/` and `prompts.md`.
  Recompute it after changes that add or edit files; the loop below is needed because the digits of `size`
  also change the size of `deck.json`:

  ```sh
  python3 - <<'PY'
  import json, os
  base = "apps/card_kingdom/res/decks/star_travel"
  skip_dirs = {"source", "prompt"}
  skip_files = {"prompts.md"}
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

### `cards.txt`

Plain text, one thing per line in the form `keyword rest of the line`. A `#` starts a comment to the end of
the line and blank lines are ignored. A card is closed by `end`.

```text
card sable_signal character science
    img   CARD: THE DEAD STAR
    text  Dr. Sable hears a voice from a dead star.
    left  Answer it | church+10, army-6, set:first_contact | A voice says your name.
    right Stay silent | church-8, army+4 | The signal repeats alone.
end
```

| Line | Meaning |
|---|---|
| `card <id> <kind> [<who>]` | Opens a card. `<id>` is lowercase snake_case and unique across cards and endings. `<kind>` is `normal`, `character` or `event`. `<who>` is optional authoring metadata: `science`, `crew`, `security` or `energy` |
| `img <words>` | Title of the card face (`CARD: ...`; the tools strip the prefix). It is the placeholder title and must match the title printed on the generated face |
| `text <words>` | The words of the choosing card; repeating `text` adds a paragraph (the app joins with a space) |
| `need <condition>` | Optional. The card enters the draw pool only while the condition holds |
| `effect <effects>` | Optional. Applied when the card is drawn, before the choice (events use this, but any card may) |
| `left <option> \| <effects> \| <say>` | Left option: option text shown in the side band, effects, reply shown on the outcome card. Never put `|` inside a part |
| `right <option> \| <effects> \| <say>` | Right option, same shape |
| `end` | Closes the card |

A card without `left`, `right` or `text` is ignored. Unknown keywords are ignored. `kind` and `who` are
authoring metadata; the game rules come from `need`, `effect`, `left` and `right`.

### `endings.txt`

The same syntax with `ending <id> <bar> <low|high>`, `img`, `text`, optional `need` and `end`. The `<bar>`
field is an engine key: `church` (Science), `people` (Crew), `army` (Security) or `treasury` (Energy).

```text
ending science_high_first church high
    img  CARD: THE DEAD STAR
    text The voice from the dead star now gives the orders.
    need +first_contact
end
```

The app picks **the first ending in the file** whose bar, edge and `need` hold. Put a conditional ending
before the generic ending for the same bar and edge. There is one generic ending for each of the four bars
and two edges, plus the conditional `science_high_first`.

### Conditions and effects

A condition is tests joined by ` and `; a missing `need` is true, a malformed condition never holds.

| Test | Holds when |
|---|---|
| `church<30` | Science is below 30 (`church>70`, `people<...`, `army>...`, `treasury...` work the same with the engine keys) |
| `+first_contact` | the flag is set |
| `-treaty` | the flag is not set |

Effects are comma-separated (spaces alone also work, commas are clearer):

| Effect | What it does |
|---|---|
| `church+10`, `people-6` | moves a bar (engine key + integer); bars stay inside 0..100 |
| `set:first_contact`, `clear:treaty` | sets or clears a flag (`[A-Za-z0-9_]+`) |
| `if treasury<30 { people-6 } else { church+4 }` | conditional effect list; `else` is optional |

Effects apply in order. If any bar reaches 0 or 100, the voyage ends immediately; a card's `effect` can end
it before the choice.

## Current content of the deck

StarTravel has **40 cards** and **9 endings**: 14 `character`, 17 `normal` and 9 `event`. The story flags
already present are:

| Flag | Set by | Used by |
|---|---|---|
| `nebula_data` | `sable_anomaly` (left) | unlocks `rift_chart` |
| `specimen` | `sable_specimen` (left) | unlocks `hive_wakes` |
| `first_contact` | `sable_signal` (left) | unlocks `first_envoy` and selects `science_high_first` |
| `treaty` | `first_envoy` (left) | unlocks `treaty_fleet` |
| `stowaway` | `doctor_stowaway` (left) | unlocks `stowaway_help` |
| `reed_trust` | `first_officer_watch` (left) | unlocks `reed_command` |
| `contraband` | `okoro_boarding` (left) | unlocks `arms_deal` |
| `overhaul` | `engineer_overhaul` (left) | unlocks `new_coil` |

The cards already in the deck:

| Section | Cards |
|---|---|
| Science (`church`) | `sable_anomaly`, `sable_specimen`, `sable_signal`, `rift_chart` (`+nebula_data`), `first_envoy` (`+first_contact`), `treaty_fleet` (`+treaty`), `hive_wakes` (`+specimen`) |
| Crew (`people`) | `doctor_ward`, `doctor_stowaway`, `stowaway_help` (`+stowaway`), `captain_council`, `first_officer_watch`, `reed_command` (`+reed_trust`), `old_crewman`, `galley_riot` |
| Security (`army`) | `security_drill`, `okoro_boarding`, `arms_deal` (`+contraband`), `captain_standoff`, `shield_test`, `sentry_shift`, `mutiny_trial` |
| Energy (`treasury`) | `engineer_flux`, `engineer_overhaul`, `new_coil` (`+overhaul`), `kito_reactor`, `fuel_barge`, `reactor_spike`, `cargo_manifest`, `solar_sail` |
| Events | `hive_wakes`, `galley_riot`, `reactor_spike`, `cosmic_storm`, `rogue_probe`, `cosmic_fever`, `leviathan`, `solar_flare`, `derelict_liner` |
| Other normal / crew | `diplomat_visit`, `asteroid_miners`, `captain_fatigue`, `science_archive` |

The endings in selection order:

| Ending | Bar key and edge | `need` | Text |
|---|---|---|---|
| `science_low` | `church` low | — | The lab is dark. The crew steers by rumour alone. |
| `science_high_first` | `church` high | `+first_contact` | The voice from the dead star now gives the orders. |
| `science_high` | `church` high | — | The sensors see everything. The crew sees only screens. |
| `crew_low` | `people` low | — | The crew stops answering the captain's call. |
| `crew_high` | `people` high | — | The crew loves the captain too much to leave port. |
| `security_low` | `army` low | — | The shields are down and the doors are open. |
| `security_high` | `army` high | — | Security seals the bridge and calls it safety. |
| `energy_low` | `treasury` low | — | The engines die a day short of home. |
| `energy_high` | `treasury` high | — | The reactors roar for a crew that no longer matters. |

## The picture style and prompt

Every card, ending and cover face uses this style. The block below is the template: `{{TITLE}}` is the `img`
title in Title Case and `{{TEXT}}` is the `text` of the card or ending; the tools read this block from this
file.

```text
A black-ink retro science-fiction woodcut printed on white paper, portrait, 938 x 1340 pixels, ratio 0.70:1 — the face of a card.

Style: 1960s space-adventure illustration in bold black ink on paper — clean mid-century engraving, thick
woodcut lines and hatching, flat white paper, strong contrast, one centred and frontal scene with air around
it. Retro-futurist hardware: sleek rockets, round dials, glowing consoles, bubble helmets, ringed planets and
stark starfields. Black and white only: no colour, no grey washes, no gradients, no photograph, no modern
glossy CGI, no recognized franchise emblems or characters.

The card is three bands, top to bottom:
1. a double printed border 33 px inside the edge, with a small ornament in each corner;
2. the top two thirds: the title at the very top, centred, in bold serif capitals, its letters 70 px high:
   {{TITLE}}
   and under it the illustration, which ends by itself at two thirds of the height: {{TEXT}}
3. the bottom third, from 68% to 96% of the height and from 6% to 94% of the width: a framed rectangle, a
   third of the whole card, completely empty inside — nothing written, nothing drawn, no ornament in it.
```

Rules for the pictures:

- Portrait, ratio 0.70. The tool resizes to 938 × 1340 and turns it to one-bit ink with threshold 150; ask
  the generator for 938 × 1340 already.
- The **bottom third is completely empty**: the app covers it with its white panel and writes the card words
  there. Nothing important may go into that third.
- The title printed on the picture must match the `img` line without `CARD:` (for example
  `CARD: THE DEAD STAR` is `The Dead Star`).
- One centred subject, frontal, strong black-and-white contrast, no grey, no colour, no photo, no existing
  franchise ship, emblem, uniform or alien race.
- One picture per card id, even when two cards share a title or a face: `cards/<id>.png`.

### The value icons

The four icons travel with the deck: `icons/science.png`, `icons/crew.png`, `icons/security.png` and
`icons/energy.png`. They are 256 × 256 pixels, one-bit black ink on white paper, centred with 12% clear
margin, a bold mark that stays readable at 28 px. The app also accepts `icons/<key>.png`
(`church.png`, `people.png`, `army.png`, `treasury.png`) as a fallback name, and falls back to its own
vector mark when neither picture exists. Replace them by generating new 256 × 256 one-bit PNGs with the
prompts below; the same prompts are local in `prompt/icons_and_cover.md`.

```text
Science (church) — an atom with three thick orbital rings and a single star at the centre, a bold black-ink
woodcut icon on flat white paper. Square 256 x 256, pure black and white, no colour, no grey, no gradient, no
text, no letters, centred with 12% clear margin, strong silhouette readable at 28 px.
```

```text
Crew (people) — three simple crew silhouettes, one in front and two behind, drawn as a bold black-ink
woodcut mark on flat white paper. Square 256 x 256, pure black and white, no colour, no grey, no gradient, no
text, no letters, centred with 12% clear margin, strong silhouette readable at 28 px.
```

```text
Security (army) — a thick hexagonal shield with a single chevron across it, drawn as a bold black-ink
woodcut mark on flat white paper. Square 256 x 256, pure black and white, no colour, no grey, no gradient, no
text, no letters, centred with 12% clear margin, strong silhouette readable at 28 px.
```

```text
Energy (treasury) — a thick lightning bolt inside a broken ring, drawn as a bold black-ink woodcut mark on
flat white paper. Square 256 x 256, pure black and white, no colour, no grey, no gradient, no text, no
letters, centred with 12% clear margin, strong silhouette readable at 28 px.
```

### The cover

The cover is a **full illustration** of 938 × 1340 pixels, one bit: the whole card is the scene, with no
printed text, no title and no empty panel, because the app draws the deck's name beside the card. The prompt
is local in `prompt/icons_and_cover.md` and `prompt/cover.txt`:

```text
A black-ink retro science-fiction woodcut printed on white paper, portrait, 938 x 1340 pixels, ratio 0.70:1 — a book cover with no lettering.

The survey ship ISV Wayfarer, a sleek 1960s retrorocket with a round bridge and antenna dishes, crosses in front of a huge ringed planet; a small bright comet and a stark starfield behind it. In the lower foreground, three crew members in simple uniforms stand at the round bridge window with their backs to the viewer, looking toward the planet, one pointing at it. One centred composition with air around the ship, thick woodcut lines and hatching, flat white paper, strong contrast.

Style: 1960s space-adventure illustration in bold black ink on paper — clean mid-century engraving, thick woodcut lines and hatching, flat white paper, strong contrast, black and white only: no colour, no grey washes, no gradients, no photograph, no modern glossy CGI, no recognized franchise ship, emblem, uniform or character.

A double printed border 33 px inside the edge with a small ornament in each corner. The illustration fills the whole card from border to border: no text, no letters, no title, no caption, no numerals, no signs or screens with writing, and no empty panel or reserved space for text anywhere. Pure black ink on white paper.
```

### Generating prompts and faces

1. Add cards/endings to `cards.txt`/`endings.txt` with unique ids.
2. Generate the local prompt files (ignored by git):

   ```sh
   python3 tools/card_kingdom_faces.py --deck star_travel --prompts
   python3 tools/card_kingdom_faces.py --deck star_travel --prompt-files
   ```

   `--prompts` rewrites `prompts.md`; `--prompt-files` writes `prompt/<id>.txt` and leaves `DONE_<id>.txt`
   alone.
3. Paste each prompt into the image generator and save the result in `source/<id>.png` (or a PNG named by a
   title that belongs to exactly one card). The source pictures are kept in the repository but do not travel
   to littlefs or the SD card.
4. Convert the pictures into the faces the app reads:

   ```sh
   python3 tools/card_kingdom_faces.py --deck star_travel
   python3 tools/card_kingdom_faces.py --deck star_travel --check
   ```

   This writes `cards/<id>.png` at 938 × 1340 one bit; `--check` reports missing faces, wrong size/tones and
   a missing `cover.png`.
5. Recompute `cards`, `endings` and `size` in `deck.json`.

## Extending StarTravel: checklist for an LLM

1. Read `README.md`, `deck.json`, `cards.txt` and `endings.txt`. Do not reuse existing ids or flags; do not
   rename existing ids.
2. Keep the engine-key mapping in mind: `church` = Science, `people` = Crew, `army` = Security,
   `treasury` = Energy.
3. Write a new card with `card <id> <kind> [<who>]`:
   - snake_case id, prefixed by the character or theme when it belongs to an arc;
   - `character` + `who` for a recurring figure (`science`, `crew`, `security`, `energy`), `event` for a
     card with an automatic `effect`, `normal` for any other dilemma;
   - `text` 35–55 letters, present tense; `left` and `right` with three `|` parts (imperative option, effects,
     short consequence);
   - make every option a trade-off; use `set:<flag>` and `need +<flag>` to connect stories; use
     `if <condition> { ... } else { ... }` for board-dependent results;
   - never write a malformed `need` or effect; valid conditions are `key<number`, `key>number`, `+flag`,
     `-flag` joined by ` and `; valid bars are only `church`, `people`, `army`, `treasury`.
4. Add endings only when needed:
   - keep one generic ending for each bar and edge;
   - a conditional ending (`need`) must come **before** the generic ending of the same bar and edge;
   - the ending `<bar>` field uses the engine keys, not the displayed names.
5. Update `deck.json`: counts, `version` and `size` (using the loop in this guide).
6. Generate the picture and face (steps above), keeping `prompt/` and `prompts.md` local; the source pictures are kept in the repository.
7. Check: every card has text and two valid options; every flag is set and used; every id has a face when
   the art is ready; `tools/card_kingdom_faces.py --deck star_travel --check` passes.

### Minimal templates

```text
card new_face normal
    img   CARD: THE NEW FACE
    text  The new face asks for a place on the bridge.
    left  Welcome them | people+8, army-6 | The crew makes room.
    right Keep them out | people-6, army+6 | The door stays shut.
end

card new_followup normal
    img   CARD: THE NEW FACE
    text  The new face returns with a stranger's warning.
    need  +new_arc
    left  Listen | church+8, people-6 | The warning names a star.
    right Ignore it | church-6, people+4 | The warning fades.
end
```

```text
ending science_low_new church low
    img  CARD: THE NEW ENDING
    text One short sentence that tells how this voyage ended.
    need +new_arc
end
```
