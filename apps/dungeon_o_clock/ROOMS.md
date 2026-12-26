# Dungeon o'clock: the possible rooms

Every room has a type and a generator of its own in a file `room_<type>.lua` (43 modules, see
`room_plan.lua`). The game generator makes the plan of the 6 x 5 base grid in four zones and every zone
generator asks the room generator of each of its rooms for the size:

- **Fixed rooms** — the 22 specific and secondary rooms of the four zones, picked by their `design`. The cells
  of a zone stand together, joined side to side: the four zones are four pieces of the 6 x 5 plan (the forest,
  the castle, the abbey and the catacombs), and `zone_gen.check_plan` refuses a plan where one of them is split.
- **Fill rooms** — the free cells of the grid (seven slots of the catacombs zone and one of the abbey zone),
  which take a theme from
  the shuffled pool of twenty-two themes minus the four whose role a fixed room holds (18 free themes); each
  theme has its own generator and its own layout.
- **Corridor levels** — 2 to 4 of the eleven internal catacomb links become a corridor room between the two
  rooms it joins (`zone_gen.lua`, `add_corridor`: 6..9 by 5..6 horizontal or 5..6 by 6..9 vertical, never
  square).
- **Underground floor rooms** — the 3 x 3 floors of the catacombs labyrinth take `prison`, `catacombs`,
  `ruins` and `traps`, plus their corridors.

The sizes below are before the difficulty delta (`room_delta`: -2 in Debug to +2 in Insane, never under
4) and are drawn from the room's own seed. The pack is the one the theme draws from when the card carries
it (`script.pack`); without that pack the room falls back to the pack of its area. The **`forest` pack carries no
furniture**: only the ground, the paths, the door frames and the things of the wood that the clearing and the deep
wood draw (`FOREST_SLOTS` of `tools/dungeon_new_tiles.py`), while every other zone pack carries the whole sheet.
What no room draws is out of every zone pack and out of `arches.tpk` (`DROPPED_SLOTS` of the same tool): twenty-one
names are gone from the game — the ten that drew another object in each sheet and the ten whose drawing repeated
another name of the pack — plus the iron gate of the garden, which read as a door that is not one. **No tile is parked**: every tile a sheet draws is asked for by a room, and the 44 rooms
ask for the 393 tiles the packs carry (`tools/dungeon_unused_tiles.py` says 0 unused).

## Fixed rooms

| Room | Zone | Cell (gc, gr) | Tier | Role | Design (generator) | Size | Layout | Pack | Cast |
|---|---|---|---|---|---|---|---|---|---|
| Forest clearing (start, room 15) | forest | (3, 3) | specific | `forest` | `clearing` | 13..15 x 11..13 | `layout_forest` | forest | farmer, dog |
| Tavern (room 9) | forest | (3, 2) | secondary | `tavern` | `tavern` | 10..12 x 8..10 | `layout_tavern` | feast | tavern_keeper, merchant, blacksmith |
| Walled garden (room 16) | forest | (4, 3) | secondary | `garden` | `walled_garden` | 19..21 x 12..13, or 12..13 x 19..21 when the clearing is above or below (the long side follows the way in) | `layout_walled_garden` | courtyard | town_guard x 2 per door, gardener, castle_knight, monk, dog |
| Deep wood (room 7) | forest | (1, 2) | secondary | `forest_deep` | `deep_wood` | 20..22 x 14..16 (the largest room; its ways fork, a stand of every tree kind, the wood fills every patch the trees shut in) | `layout_forest` (deep), `grid.paint_fork` | forest | farmer, dog |
| Farm stable (room 8) | forest | (2, 2) | secondary | `forest_stable` | `stable` | 10..12 x 8..10 | `layout_stable` | stable | farmer, farmwoman, horse, sheep, dog, cat |
| Great library (room 13) | castle | (1, 3) | specific | `library` | `great_library` | 19..21 x 13..15 | `layout_library` | alchemy | — |
| King's hall (room 17) | castle | (5, 3) | specific | `castle` | `kings_hall` | 14..16 x 12..14 | `layout_kings_hall` | throne | castle_knight x 2 per door (backs to the door), merchant, castle_knight x 6 in formation |
| Dining hall (room 19) | castle | (1, 4) | specific | `castle_feast` | `dining_hall` | 11..13 x 8..10 | `layout_dining_hall` | feast | nobleman, castle_knight, tavern_keeper |
| Castle parterre (room 14) | castle | (2, 3) | secondary | `castle_garden` | `parterre` | 11..14 x 10..12 | `layout_garden` | courtyard | gardener, nobleman, cat |
| Castle stable (room 20) | castle | (2, 4) | secondary | `castle_stable` | `stable` | 10..12 x 8..10 | `layout_stable` | stable | horse, dog, cat |
| Guardroom (room 21) | castle | (3, 4) | secondary | `castle_guard` | `guardroom` | 8..10 x 6..8 | `layout_barracks` | barracks | — |
| Royal chapel (room 22) | castle | (4, 4) | secondary | `castle_chapel` | `royal_chapel` | 9..11 x 8..10 | `layout_royal_chapel` | throne | monk, nobleman |
| Royal chamber (room 23) | castle | (5, 4) | secondary | `castle_chamber` | `chamber` | 9..11 x 8..10 | `layout_royal_chamber` | dorm | nobleman, town_guard |
| Abbey dormitory (room 24) | abbey | (6, 4) | secondary | `abbey_dorm` | `abbey_dorm` | 10..12 x 8..10 | `layout_abbey_dorm` | abbey | monk, monk_old, monk |
| Scriptorium (room 26) | abbey | (2, 5) | specific | `abbey_scriptorium` | `scriptorium` | 11..13 x 8..10 | `layout_abbey_scriptorium` | abbey | monk x 3 |
| Cloister (room 27) | abbey | (3, 5) | specific | `abbey_garden` | `cloister` | 10..13 x 9..11 | `layout_cloister` | abbey | monk, gardener, sheep |
| Refectory (room 28) | abbey | (4, 5) | specific | `abbey_refectory` | `refectory` | 11..13 x 8..10 | `layout_abbey_refectory` | abbey | monk, monk_fat, monk |
| Abbey kitchen (room 29) | abbey | (5, 5) | specific | `abbey_kitchen` | `abbey_kitchen` | 9..11 x 8..10 | `layout_abbey_kitchen` | abbey | monk, monk_fat, monk |
| Abbey church (room 30) | abbey | (6, 5) | specific | `abbey_church` | `abbey_church` | 10..13 x 9..11 | `layout_abbey_church` | abbey | monk, monk_old, monk |
| Crypt armory (room 11) | catacombs | (5, 2) | secondary | `armory` | `crypt_hall` | 8..10 x 6..8 | `layout_crypt_hall` | barracks | — |
| Torture prison (room 12) | catacombs | (6, 2) | secondary | `prison` | `cellblock` | 9..11 x 6..8 | `layout_cellblock` | catacombs | prisoners (barred cells) |
| Deep catacombs (exit, room 6) | catacombs | (6, 1) | specific | `catacombs` | `deep_catacomb` | 10..12 x 9..11 | `layout_catacombs` | catacombs | — |

## Fill rooms

The eight free cells — the seven of the catacombs zone (rooms 1, 2, 3, 4, 5, 10 and 18) and the west end of
the abbey row (room 25) — each take one theme of the shuffled
pool of twenty-two, in room id order, skipping the four themes whose role a fixed room already holds
(`prison`, `library`, `armory` and `tavern`). The eighteen free themes and their generators are:

| Theme (role) | Generator | Size | Layout | Pack | Cast |
|---|---|---|---|---|---|
| `corridor` (corridor strip) | `corridor` | 8..12 x 5..6 or 5..6 x 8..12 | `layout_corridor` | area | — |
| `dining` | `dining` | 10..12 x 8..10 | `layout_dining` | feast | — |
| `kitchen` | `kitchen` | 9..11 x 7..9 | `layout_kitchen` | kitchen | — |
| `bedroom` | `bedroom` | 8..10 x 7..9 | `layout_bedroom` | dorm | — |
| `barracks` | `barracks` | 9..11 x 7..9 | `layout_barracks` | barracks | — |
| `chapel` | `chapel` | 9..11 x 8..10 | `layout_chapel` | throne | — |
| `forge` | `forge` | 8..10 x 7..9 | `layout_forge` | kitchen | — |
| `village` | `village` | 10..12 x 8..10 | `layout_village` | courtyard | farmer, farmwoman, merchant, blacksmith, carpenter, tavern_keeper, town_guard, dog, cat |
| `farm` | `farm` | 9..11 x 8..10 | `layout_farm` | courtyard | farmer, farmwoman, horse, sheep, dog, cat |
| `river` | `river` | 8..11 x 6..8 | `layout_river` | courtyard | — |
| `mountain` | `mountain` | 8..11 x 7..9 | `layout_mountain` | courtyard | — |
| `shrine` | `shrine` | 7..9 x 7..9 | `layout_shrine` | throne | — |
| `ruins` | `ruins` | 8..11 x 6..9 | `layout_ruins` | area | — |
| `traps` | `traps` | 8..10 x 6..8 | `layout_traps` | area | — |
| `alchemist` | `alchemist` | 8..10 x 7..9 | `layout_alchemist` | alchemy | — |
| `workshop` | `workshop` | 9..11 x 7..9 | `layout_workshop` | barracks | — |
| `study` | `study` | 8..10 x 7..9 | `layout_study` | alchemy | — |
| `tower` | `tower` | 6..8 x 8..11 | `layout_tower` | barracks | — |

## Underground catacomb floor rooms

Each of the three catacomb floors is a 3 x 3 grid whose first and last rooms are `catacombs` (entry and
exit, with the up and down staircases); the seven middle rooms draw from the shuffled pool of
`prison, prison, catacombs, catacombs, catacombs, ruins, traps`.

| Theme (role) | Generator | Size | Layout | Pack | Cast |
|---|---|---|---|---|---|
| `prison` | `prison` | 9..11 x 6..8 | `layout_cellblock` | catacombs | prisoners (barred cells) |
| `catacombs` | `catacombs` | 10..12 x 9..11 | `layout_catacombs` | catacombs | — |
| `ruins` | `ruins` | 8..11 x 6..9 | `layout_ruins` | catacombs | — |
| `traps` | `traps` | 8..10 x 6..8 | `layout_traps` | catacombs | — |

Every adjacent pair of the 3 x 3 grid is linked: a spanning tree of doors and the rest of the edges, of
which 2 to 4 become corridors.

## The 43 generator modules

| Generator file | Used by | Size |
|---|---|---|
| `room_abbey_church.lua` | design `abbey_church` | 10..13 x 9..11 |
| `room_abbey_dorm.lua` | design `abbey_dorm` | 10..12 x 8..10 |
| `room_abbey_kitchen.lua` | design `abbey_kitchen` | 9..11 x 8..10 |
| `room_alchemist.lua` | fill theme `alchemist` | 8..10 x 7..9 |
| `room_barracks.lua` | fill theme `barracks` | 9..11 x 7..9 |
| `room_bedroom.lua` | fill theme `bedroom` | 8..10 x 7..9 |
| `room_catacombs.lua` | underground role `catacombs` | 10..12 x 9..11 |
| `room_cellblock.lua` | design `cellblock` | 9..11 x 6..8 |
| `room_chamber.lua` | design `chamber` | 9..11 x 8..10 |
| `room_chapel.lua` | design `chapel` and fill theme `chapel` | 9..11 x 8..10 |
| `room_clearing.lua` | design `clearing` | 13..15 x 11..13 |
| `room_cloister.lua` | design `cloister` | 10..13 x 9..11 |
| `room_corridor.lua` | fill theme `corridor` | 8..12 x 5..6 or 5..6 x 8..12 |
| `room_crypt_hall.lua` | design `crypt_hall` | 8..10 x 6..8 |
| `room_deep_catacomb.lua` | design `deep_catacomb` | 10..12 x 9..11 |
| `room_deep_wood.lua` | design `deep_wood` | 20..22 x 14..16 |
| `room_dining.lua` | fill theme `dining` | 10..12 x 8..10 |
| `room_dining_hall.lua` | design `dining_hall` | 11..13 x 8..10 |
| `room_farm.lua` | fill theme `farm` | 9..11 x 8..10 |
| `room_forge.lua` | fill theme `forge` | 8..10 x 7..9 |
| `room_great_library.lua` | design `great_library` | 19..21 x 13..15 |
| `room_guardroom.lua` | design `guardroom` | 8..10 x 6..8 |
| `room_kings_hall.lua` | design `kings_hall` | 14..16 x 12..14, always after the royal garden |
| `room_kitchen.lua` | fill theme `kitchen` | 9..11 x 7..9 |
| `room_mountain.lua` | fill theme `mountain` | 8..11 x 7..9 |
| `room_old_library.lua` | design `old_library` (the underground library) | 13..15 x 10..11 |
| `room_parterre.lua` | design `parterre` | 11..14 x 10..12 |
| `room_prison.lua` | underground role `prison` | 9..11 x 6..8 |
| `room_refectory.lua` | design `refectory` | 11..13 x 8..10 |
| `room_river.lua` | fill theme `river` | 8..11 x 6..8 |
| `room_royal_chapel.lua` | design `royal_chapel` | 9..11 x 8..10 |
| `room_ruins.lua` | fill theme `ruins` and underground role `ruins` | 8..11 x 6..9 |
| `room_scriptorium.lua` | design `scriptorium` | 11..13 x 8..10 |
| `room_shrine.lua` | fill theme `shrine` | 7..9 x 7..9 |
| `room_stable.lua` | design `stable` | 10..12 x 8..10 |
| `room_study.lua` | fill theme `study` | 8..10 x 7..9 |
| `room_tavern.lua` | design `tavern` | 10..12 x 8..10 |
| `room_tower.lua` | fill theme `tower` | 6..8 x 8..11 |
| `room_traps.lua` | fill theme `traps` and underground role `traps` | 8..10 x 6..8 |
| `room_treasury.lua` | design `treasury` | 8..10 x 6..8 |
| `room_village.lua` | fill theme `village` | 10..12 x 8..10 |
| `room_walled_garden.lua` | design `walled_garden` | 19..21 x 12..13, turned by the side the clearing is on |
| `room_workshop.lua` | fill theme `workshop` | 9..11 x 7..9 |

`treasury` is the design no plan of today places (the treasury room is not laid out); its generator is kept
for a layout that asks for it. A theme without a generator of its own falls back to the general fill shape in
`room_plan.lua`.
