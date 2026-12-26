# Tamagotchi

A virtual pet that lives on electronic ink: an egg hatches, its needs move every minute
while the board is awake or off, and it grows from baby to child to adult with care. Every new
egg picks one of the creatures, Brotet, Bruc, Gota, Mussoli, Pip, Rinxol or Taca, at random.

## The simulation

- The stats are Food, Water, Power (energy), Clean (hygiene), Joy, Life (health), Poo (toilet
  need) and Skill (training), all from 0 to 100. Attention and fear are kept in the data too.
- Every minute awake: Food -1, Water -1.2, Power -0.8, Clean -0.6, Joy -0.7, Poo +1.5 and
  Attention +1.2. Asleep: Food -0.4, Water -0.5, Clean -0.2, Joy -0.2, Poo +0.5, Attention +0.3
  and Power +4. The DNA genes scale each of these rates.
- A mess on the floor adds Clean -0.5 and Joy -0.2 every minute. At Poo 100 the pet makes an
  accident: Poo resets, Clean -25, Joy -10 and a mess appears until Clean cleans it.
- Life falls while Food, Water, Joy or Clean is at 15 or below; it recovers when the needs are met
  and there is no mess. At 0 the pet dies, shows `dead` and after one minute `memorial`.
- Sleep ends by itself when Power reaches 100. Trying to play, train or game while asleep wakes
  the pet: a shy one is scared (`scared_startle`, `scared_hide`), a bold one wakes grumpy
  (`wake_stretch`, `wake_awake`). Pet calms a scare (`surprised`, `surprised_happy`).
- Growth base (short for debugging): egg 1 min, baby 2 min, child 5 min, adult afterwards,
  elder after 10 min. Except the egg, the thresholds are scaled by `longevity`.
- The real clock (`time.now()`) counts the time the board is off. A clock that has not been
  set counts nothing; only the monotonic time while the app runs is used then.
- The time speed of Settings scales the game clock from 25% to 400%, both while the app runs
  and in the real-clock catch-up, and is saved in `/cfg/tamagotchi.txt`.

## The DNA

Every new egg rolls twelve genes in the range 0.10–0.90, fixed for the whole life of that pet
and saved in `pet.txt`. Every gene has a neutral value of 0.50, so a pet with all of them in the
middle plays like the original simulation:

- `longevity` — scales the baby, child and elder thresholds (0.75–1.25 of the base).
- `appetite` — scales Food decay, the Feed gain (20–40) and the full threshold (92–98).
- `thirst` — scales Water decay, the Drink gain (24–46) and the thirst threshold (92–98).
- `tiredness` — scales awake Power drain and the Power cost of Play, Train and Game.
- `sleep` — scales Power recovery while asleep.
- `odor` — scales Clean decay, the mess penalties and the mood cost of a bath.
- `sociability` — scales Attention growth, Joy decay, the gain and attention relief of Pet and
  the attention relief of Play, Train and Game.
- `digestion` — scales Poo growth and the Poo cost of Play.
- `immunity` — scales Life loss under stress, Life recovery and the Meds gain.
- `talent` — scales Train Skill gain, the Skill won in Game and the Game win chance.
- `playfulness` — scales the Joy gained or lost in Play and Game.
- `boldness` — scales the chance of being scared when woken by Play, Train or Game.

## Actions

The eleven action keys are `Feed`, `Drink`, `Play`, `Pet`, `Bath`, `Clean`, `Potty`, `Meds`,
`Train`, `Game` and `Sleep`/`Wake` (the last one changes its mark with the state).

- Feed eats (`eat_hold`, `eat_chew`, `eat_satisfied`); when full or very sick it refuses
  (`food_refuse`, `food_push_away`).
- Drink drinks (`drink_hold`, `drink_sip`, `drink_satisfied`).
- Play throws the ball (`play_hold`, `play_throw`, `play_catch`).
- Pet caresses it (`pet_approach`, `pet_touch`, `pet_happy`) or calms a scare with surprise.
- Bath washes it (`dirty`, `bath`, `clean`).
- Clean removes the mess (`poop_cleaning`, `poop_cleaned`).
- Potty takes it to the toilet (`toilet_urge`, `toilet`, `toilet_done`) and raises Skill a little.
- Meds heals it (`medicine_take`, `medicine_swallow`, `recovered`); when not sick it refuses
  (`medicine_refuse`, `medicine_push_away`).
- Train raises Skill (`train_listen`, `train_perform`, `train_praise`).
- Game wins or loses by chance improved by Skill and Joy (`game_win_trophy`, `game_win_jump`,
  `game_win_rest` or `game_lose`, `game_retry`).
- Sleep sleeps (`sleep`, `sleep_breathe`); Wake stretches and wakes (`wake_stretch`, `wake_awake`).

## Settings

The gear button at the top right opens the Settings page:

- The system `back` key at the top left returns to the pet.
- The DNA of the current creature is listed with its twelve genes and values.
- The `Time speed` slider goes from 25% to 400% in steps of 25%, and changes the game clock.
- The `New egg` button starts a new random egg with a new variant and DNA, even if the current
  pet is alive.

## The page

**The page is painted by hand** with `ui.frame`, `ui.rect`, `ui.image`, `ui.text` and one
`ui.present` when it is whole: the pet, the eight bars in two columns, the header and the foot
are the app's.

The controls it makes are the system's:

- `ui.button` — the eleven actions, the two New egg keys, the Settings gear and the Back key are
  focusable system buttons; the system handles the finger, the dial and the focus ring. The
  action keys carry a mark of the app (`res/icons.ttf`: apple, drop, ball, heart, bath, broom,
  toilet, pills, cap, gamepad, moon, sun and egg) instead of a word; the gear and the back use
  the system `settings` and `back` marks. Without the face the egg buttons fall back to words.
  **The eleven action keys have no frame** (`framed = false`, 26/12/2026): the paper of the page
  is their face and only the mark is seen, and the box goes to the ink with the finger or the
  focus on it, which is how a key without edges sinks. The New egg keys keep their frame.
- `ui.slider` — the `Time speed` slider of the Settings page.

The pet is drawn from `res/tiles/<variant>.tpk`, a `TPK2` pack with the 73 `RLE4` frames of
that creature, the sixteen levels of the glass and transparency. When the app does not carry the
pack, it looks for it on the card at `/sd/data/tamagotchi/<variant>.tpk`. `new_pet` chooses one of
`brotet`, `bruc`, `gota`, `mussoli`, `pip`, `rinxol` or `taca` at random when the egg is made,
never the previous creature, and the variant travels in the pet data so the same creature comes
back after a power-off. `paint_pet` selects the frame:

- Egg: `egg_intact`/`egg_rock_left`/`egg_rock_right`, then `egg_cracked`, `hatching` and `hatched`.
- Age: `baby`, `adult` for the child, `idle`/`idle_breathe`/`idle_blink` for the adult and
  `elder` after 10 minutes.
- Sleep: `sleep` and `sleep_breathe` alternating each minute.
- Needs and illness: `hungry`, `thirsty`, `dirty`, `tired`, `toilet_urge`, `sad`, `bored`,
  `lonely`, `angry`, `fever`, `sick`, `very_sick` and `dying` as the stats fall.
- Attention and fear: `attention_call`/`attention_wave` and `scared_startle`/`scared_hide`.
- Happiness: `happy`/`happy_arms_up`/`happy_jump`, and the whole action animations listed above.
- Death: `dying`, `dead` and `memorial`.

The frames in `res/source/` are the original atlases and their JSON. `tools/make_tamagotchi_tiles.py`
finds every JSON and its atlas, cuts every frame to 264 x 264, composites them over paper, keeps
the sixteen levels and the transparency, and packs each creature as `RLE4` frames in a `TPK2`
pack. All 73 frames of all seven creatures are used by the simulation.

```sh
python3 tools/make_tamagotchi_tiles.py
python3 tools/make_icon.py --png apps/tamagotchi/res/icon-source.png \
                           --out apps/tamagotchi/res/icon.png
```

## The state session

The shape of the view a person left is kept in `sys.session('state', 1024)` under `kLayout = 'v4'`:
the page (`main` or `settings`) and the name of the focused control. On the main page the focus
is `feed`, `drink`, `play`, `pet`, `bath`, `clean`, `toilet`, `medicine`, `train`, `game`,
`sleep`, `new` or `settings`; on the Settings page it is `back`, `new` or `speed`. It is
restored with `ui.focus`. It is the shape and nothing else — the pet itself is data and goes to
the file of the app (docs/30, docs/45).

## Its data

The app keeps its own ground in `/data/tamagotchi/` (docs/70):

- `pet.txt` — format v4 with the creature variant, the twelve `dna_` genes, the stage, age, the
  eight stats, attention, fear, the mess, sleep, the minutes dead and the last real-clock time.
  A v2 file without a variant is read as `brotet`; a v2 or v3 file without DNA receives a fresh
  random genome and is saved as v4.
- `/cfg/tamagotchi.txt` — the `speed` setting of the time slider, in percent (25 to 400,
  default 100).

## Files

- `tamagotchi.lua`
- `res/tiles/brotet.tpk`, `res/tiles/bruc.tpk`, `res/tiles/gota.tpk`,
  `res/tiles/mussoli.tpk`, `res/tiles/pip.tpk`, `res/tiles/rinxol.tpk` and
  `res/tiles/taca.tpk`: one `TPK2` pack of 73 `RLE4` frames per creature, cut from the atlases
  by `tools/make_tamagotchi_tiles.py`
- `res/source/`: `brotet_tileset_definitiu_73.png`, `bruc_tileset_73.png`, `gota_tileset_73.png`,
  `mussoli_tileset_73.png`, `pip_tileset_73.png`, `rinxol_tileset_73.png` and
  `taca_tileset_73.png` with their JSON. It stays in the repository and never travels to the
  littlefs image
- `res/icons.ttf`: the thirteen button marks, made from Font Awesome Free 5.15.4 Solid by
  `tools/make_tamagotchi_marks.py`
- `res/`: `icon-source.png`, `icon.png`

```sh
python3 tools/make_tamagotchi_marks.py
```

## Boards

It is installed on `m5stack-atom`, `m5stack-atom-matrix`, `m5stack-paper`, `lilygo-t5s3-epaper-pro`, `ttgo-t-koala`, `esp32dev`.
It asks for `display`. The `lilygo-t5s3-idf` image carries Tamagotchi without its tile packs
through `custom_apps_without = tamagotchi:res/tiles`: the seven `TPK2` packs live on the card at
`/sd/data/tamagotchi/`. `tools/tamagotchi_card.py` copies them from `apps/tamagotchi/res/tiles/`
to `emulator/sd/data/tamagotchi/` (or the folder given with `--out`), and the card of the board is
filled from there:

```sh
python3 tools/tamagotchi_card.py
```
