# Dungeon o'clock

An endless open isometric castle where every map is a single room. Every dungeon starts with the same three elements:
a forest exterior on one side of a large walled castle and on the other side the ruined catacombs, with a forest walk
joining the castle gate to the catacombs entrance. The 5 x 5 base plan has twenty-five rooms — the castle throne
hall, its four-room castle wing (Great Hall, Guardroom, Royal Chapel and Royal Chamber), the six-room abbey quarter
(Scriptorium, Cloister, Refectory, Kitchen, Church and Dormitory), forest, garden, deep forest, the tavern beside
the clearing, nine catacomb rooms — the armory, the torture prison, the deepest catacombs and six fill rooms drawn
from the remaining themes of the shuffled pool of twenty-two (corridor, dining, kitchen, bedroom, barracks, chapel,
forge, village, farm, river, mountain, shrine, ruins, traps, alchemist, workshop, tavern, study and tower) — plus
six corridor levels in the catacomb links, for thirty-one room levels in all. The tavern is a fixed secondary room
directly above the forest clearing with a door from the start, and holds the tavern keeper, the merchant and the
blacksmith. The main
route runs forest start, garden, deep forest, the catacombs entry, the nine themed rooms in a looped snake and the
deepest catacombs at the far end; the forest path opens the castle throne hall and its four-room private wing, and
the wing opens down into the abbey quarter. Every room is reachable and the exit always has a route from the
entrance. Each room and corridor is generated and played as its own level. Crossing a door or stair opens the linked
level; visited levels are saved in `/data/dungeon_o_clock/levels.txt` so walking back returns to the earlier rooms
with their enemy, neutral townsperson and heart state. Fence gates in the exterior only connect forest and garden zones; the throne hall is
entered through the forest path gate, with a guarded postern from the forest to the Guardroom, a crypt door from the
throne hall into the catacombs, a garden arch to the Royal Chapel and a catacombs passage to the abbey dormitory.
Many base rooms have more than two doors (most of the twenty-five): extra loops connect both catacomb rows, the
castle wing, the abbey quarter and their cross passages. The throne hall carries the real up staircase and the catacombs
the real down staircase. A tap resolves the shortest path to a tile, or to any living character to attack it when
adjacent; an attacked unarmed NPC flees and an armed one or a monster answers; the knight walks smoothly with the walk animation. Hearts lie on the floor of every area and restore one lost life when the
knight walks over them. The tiles are drawn at the normal display size; when a room is wider than the paper the knight
stays in the middle of the glass and the room scrolls around him, and the view never leaves the room's own extent. The deepest catacombs hold the down staircase:
it opens a separate underground labyrinth of three catacombs floors, each a 3 x 3 grid of rooms and corridors with its
own monsters and neutral prisoner NPCs, chained by stairs; the down staircase of the last floor completes the dungeon,
shows the counters of cleared dungeons, discovered rooms, killed monsters and missions, and generates the next dungeon.

## The game

- **Normal dungeon game.** Opening the app or pressing **New game** in the settings view generates the full dungeon with the plan
  architect, the room layouts, the doors and the staircases; the old sandbox preview is gone. Every room belongs to
  one of the four areas (forest, castle, abbey or catacombs) and is drawn from one of the twelve generated 2x tile
  packs: the pack of the room's theme when a pack has that room's furniture, and the area's pack otherwise
  (`script.pack`). The pack also chooses the monster pool and the room theme chooses the peaceful townsfolk cast. The
  map generator runs in both interactive and `probe` builds.
- **Tap any reachable tile** and the app resolves the shortest path from the knight to it (breadth-first search over
  the room cells and portals, never through props, doors or stairs). The knight walks the path cell by cell,
  interpolating between cell centres: **a tile is crossed over `kWalk.step_ms` (375 ms) in `kWalk.paints` (3) paints**,
  one at each third and the last one already on the cell, and each of them wears the next pose of the cycle: **the
  cycle is three poses**, the two strides of the sheet and the feet together of the idle between them
  (`knight_walk_<dir>_0/1/2`). With two open-legged poses one after the other the step reads as a leap and not as a
  walk, and a tile painted once at its middle was a jump of half a cell. **A tap on a door, an arch gate or a
  staircase is that portal**: the sheet of a portal rises well above the cell it is drawn on, so most of its pixels
  fall on other cells; the app tests the rectangle of the sheet drawn on the portal cell (its door frame on the NE or
  NW wall, or its staircase) and then the frame of its foot cell before the cell the tap mapped to, and the knight
  walks the shortest path to the foot and steps onto the portal, which opens the linked room or goes up or down a
  level. A tap that lands on a blocked prop, a
  wall, a tile of another room or a cell with no path sends the knight to the reachable cell nearest to the tapped
  point instead: the search finishes the same breadth-first walk over the room and keeps the cell whose centre is
  nearest to the tapped point in the scene's plane, that is, the smallest squared pixel distance to it; ties go to
  the cell the knight reaches in the fewest steps, because the breadth-first queue visits the shallowest cells
  first. **A tap outside the map canvas** extends the same point on the plane and follows the same rule: it walks
  to the nearest free cell in that direction. The header, the hour sign, the war map and the hint never take a tap
  of the map: a tap on the war map opens the full map, the settings key is its own, and the rest of those bands is
  ignored. A tap on the knight's own cell, or on any point whose nearest free cell is his own, does nothing, and
  taps while the knight is walking are ignored.
- **One room is one map.** The map window shows only the current single-room level: the room floor, its back walls,
  wall props, furniture and surface props, and the threshold cells of the doors in front. If the room fits the map
  window it is centred. If it is wider or taller **the camera holds while the knight is not near a corner of the
  glass**, and it turns the moment he approaches one: the edge is **two cells to the side (128 px) and two steps
  of the y axis above and below (64 px)**, so the map moves while his art is still 71 px from the left or right
  border and 11 px from the top or bottom one (the widest of his poses reaches 57 px each side of the cell anchor
  and 53 above the middle of the frame, 47 below, and the middle is 38 px above the anchor under his feet; the
  240 x 180 frame he is drawn in is transparent there). When it moves it takes him **one cell in from the far
  margin** (192 px to the side, 96 px above or below), so a step back does not turn the page straight back, and
  in the 524 px view he then walks 204 px — three cells — before the next turn to the side, 286 px vertically.
  **One page, one paint**: when one axis turns and the other is already half-way out of its band, the other turns
  in the same move, so a diagonal walk does not pay two moves two cells apart; a page the room's own extent stops
  is not a turn and pulls nothing with it (that was the camera of before: it put the knight exactly on the
  margin, and turning around bounced it back and forth over the same two points). Near a wall the room's own
  extent is the only limit (no jump away from the wall). **A room that fits the view, or that cannot scroll a
  whole cell, has no camera to move at all**: the glass stays on the middle of the room's drawing. On this glass
  a present costs the ink of the mode whatever the box (docs/95), so the fewer the page turns the better the walk
  keeps to its 375 ms a cell in three paints. The limits are the room's own extent, the
  box of everything its cells draw (the tiles of any pack hang up to 80 px to each side of the cell anchor,
  140 above it and 130 below): the view never leaves the terrain, and the farthest block of the room is as far as
  it goes.
  **A camera move is not a view change**: it composes the ground again without the `Loading...` panel, which is for
  another room only. **Each room and camera has its own cached ground block** (`t<room>_<camx>_<camy>`, the
  camera in four hex digits, LRU of 12): returning to a camera already seen is a cache hit instead of a redraw, and
  the old block of the room is kept for the camera the knight left. In the same
  spirit **a door back to a room whose ground is already cached is painted once**: `cache.view_cached` looks for
  any camera of the room in the cache index before `enter_room` builds the room and the `Loading...` panel —a
  second whole-view paint— is only shown when the ground really has to be drawn (a new room, a staircase, whose
  seed changes and empties the cache). A step that does
  not move the glass only repaints the knight's old and new rectangles; **a step that moves it paints once**, with the
  map frame at its end (the knight already on the new cell), and does not wait for that ink: the 375 ms of the step
  pay for it, and `ui.idle()` is the gate of the next paint. The frames of the sprite's box are what the step
  skips, because on this glass a present costs the ink of the mode whatever the box (docs/95): two of them would be
  two more inks of 128 ms to show the same step the map frame is going to show anyway. **A character that stops wears
  the idle frame**: a step is `kWalk.paints` paints —one at each third of the step, each in the next pose of the walk
  cycle, and the idle pose of the facing on arrival of the last one—, and the 125 ms between paints are the ink of
  a `du` (120 ms), so the step runs at the ink of the glass. **The arrival does not wait on `ui.idle()` either**:
  the panel already serializes its paints (the emulator and the IT8951 wait for the running ink before sending the
  next, the T5S3 blocks for the whole ink), so the last paint of a cell and the first of the next leave one after
  the other; the loop polls at 5 ms while the knight walks or the combat queue has work and at 20 ms only when the
  page is still, so a paint leaves when its time arrives and not up to 20 ms late; the end
  of an action —the knight's attack and hit, the enemy's attack, hit and death— repaints its box in the idle frame
  instead of leaving the last frame of the action on the glass.
  **The steps of one turn are three paints for the whole crowd**: the enemy turn moves every character in the state
  first —the cell each one walks into is taken from that moment, so nobody else can claim it, and an entity that
  cannot walk the way falls back on the jump— and then **walks them** over `kWalk.step_ms` (375 ms a cell, the same
  pace as the knight): a paint at a third and at two thirds of the step, with every character sliding between its
  two cells, and one on the arrival in the idle frame of the side it walked to. Three paints for the turn whatever
  the crowd, where every character used to cost a walk frame and an idle one, and before that a jump from cell to
  cell with no step in between. **The walk cycle turns one frame at each paint** (`kWalk.paints` 3, `pose_group`), so
  a tile shows two walk poses where the tile before showed one; the last paint leaves the character idle, never in a
  walk frame. A
  character whose box is out of the window of the map is not in that paint at all —only its mark on the war map
  changes—, so a turn of people all out of sight paints nothing; the war map, which does change, goes up in the
  same present as the turn. The union box of the turn is painted whole in `du`: that is the ink of the present
  (docs/95), and it is why one run of paints for the whole turn beats a run per character even when they are far
  apart.
  **The corner war map is marked when its drawing changes and not on every step**: a step of the knight inside a
  room moves no room, no wall and no dot of the map —the knight is the fixed disc in its middle—, so the map is
  only invalidated by a room, an hour, a death or a character that moves. **The ground of the war map is kept in
  a 1-bit session block** (`mini`, 16-byte header `DNG1M001` plus a hash of the level, the room, the seen rooms
  and the player cell, 28 × 224 bytes): the player cell is the centring of the plan, so a redraw after a step
  re-centres the ground and repeated redraws at the same cell hit the block; rooms, doors and stairs are drawn
  once and blitted before the enemy discs, the knight
  mark and the kills, and the medallion frame goes last; a paint that only moves a mark pays a 6 KB blit and no
  line of the plan. The widget is invalidated whole and rides in the same present as the frame that changed it;
  narrowing the damage to the mark box would put a small corner region beside the map's own box, and the kernel
  refuses to join a union wider than eight times the changed area —with the whole 224 x 224 widget the minimap
  alone (50,176 px) keeps the join accepted for any map box of the window and the turn stays one `du` paint, while
  a second region would pay a second `du` ink on the T5S3.
- **Every door is a functional portal to another room level.** Horizontal doors connect left and right rooms, vertical
  doors connect the top and bottom rooms. Every door has an extra threshold tile on the far side of its wall: the door
  frame is on the room wall or on the neighbouring threshold tile, the walkable foot is inside the room, and tapping
  either the threshold tile or its foot resolves a path to the threshold and crosses to the linked room. The door
  keeps its single protruding tile; the active area is the two cells formed by that tile and its interior foot. The
  same two-cell target applies to stair portals. The door in the destination room back
  to the room just left is the return portal; the knight appears at its foot, drawn in front of the door frame and facing into the room (the direction of the last step into the doorway, which is the direction from the portal cell to its foot; the foot of a staircase uses the direction from its cell to the foot). Every room level created is recorded,
  so crossing the same door back returns to the saved room with its layout, theme, door links, enemy state and hearts.
  The entrance cell in the forest is only the marker where the knight starts.
- **Forest, castle and catacombs.** The forest start room is an outdoor area with grass, dirt, flowers, trees and
  ruins. **The surface has no castle gatehouse**: a dirt path crosses the trees from the top entrance to a crossroads
  with five signposts (`Village`, `Abbey`, `Castle`, `Dungeons`, `Forest`) and branches to the castle gate, the
  garden fence and the Guardroom; the garden and deep-forest walk continue through fence gates and the stone arch
  into the ruined catacombs. The dungeon entrance carries only ruins around the down staircase. The castle throne hall is a larger 14..16 by 12..14 room,
  laid out around the Gothic throne, paired columns, braziers, royal statues, banners, fireplaces and tapestries, and
  it holds the real up staircase. A door at its front opens the four-room castle wing, each room with its own
  aesthetic: the Great Hall (heraldic banquet tables, high-back chairs and a fleur-de-lis runner), the Guardroom
  (heraldic weapon racks, armour stands, dummies, shields and a map table), the Royal Chapel (stained-glass and fresco
  walls, mosaic floor, columned nave, kneelers and candle altar) and the Royal Chamber (wood floor, twin four-poster
  beds, royal rug, fireplace, wardrobes and perfumed side tables). The abbey quarter fills the bottom row and the
  cell above its right end: the Scriptorium, Cloister, Refectory, Kitchen, Church and Dormitory, each staffed by
  monks. The catacombs are a ruined,
  mixed-decoration zone of nine rooms — the armory, the prison, the deepest catacombs and six fill rooms drawn
  from the remaining themes of the pool of twenty-two — and six corridor levels ending in the
  deepest catacombs with the real down staircase. **The down staircase of the deepest catacombs is the door into the
  underground labyrinth**: it does not clear the dungeon. Three floors of catacombs are generated apart from the
  surface plan as 3 x 3 grids of rooms and corridors (`dungeon_gen.make_catacombs`, 3 = `M.catacomb_floors`), each
  floor with its own entry room holding the up staircase and its exit room holding the down staircase. The first
  floor is entered at its up staircase; every floor's down staircase descends to the next floor and its up staircase
  climbs back, the first floor's up staircase returns to the surface down staircase of the same dungeon, and the
  last floor's down staircase completes the dungeon: the cleared-dungeon counter goes up once per dungeon, the depth
  goes up by one, the steps and kills restart at zero, a new seed builds a new surface dungeon plan, and the knight
  arrives at the forest entrance of its forest start room. The underground floors draw the `catacombs` pack whatever
  the room theme, each room holds its monsters and one prisoner, while a prison room holds a standing prisoner in
  each of its two or three barred cells (on the surface as well as underground), and the prisoners stand where they
  are placed. The castle up staircase goes
  back to the previous dungeon using the inverse seed step, the cleared-dungeon counter does not change, the steps
  restart at zero, and the knight arrives at the down staircase's foot of its deepest catacombs room. Dungeons extend
  upward and downward without a last one; the knight keeps his health across the stairs, and the
  killed-monster counter belongs to the current dungeon, starts at zero when changing dungeon, and is kept across a
  death (including a death on a catacombs floor, which drops that dungeon's surface and underground room records).
- **Zone monster NPCs and combat.** Each pack has its own generated 240 x 180 1-bit monster frames, cut from one
  sheet and scaled once with the height of the sheet's idle frame, so a pose keeps its own proportions and the
  corpse of a fallen monster is the size of the live one. Every monster is an NPC with `monster = true` in
  `script.npcs`, so its runtime variant carries the `npc_` prefix (`npc_wolf`, `npc_skeleton_sword`, ...) and the
  sprite frames keep the short name (`wolf`, `skeleton_sword`, ...) through `script.sprite_base`; a saved record
  with the old short name is read through `script.canonical_variant`. The pools are the forest `npc_wolf`,
  `npc_boar` and `npc_giant_spider`; the castle `npc_living_armor`, `npc_gargoyle` and `npc_giant_rat`; the abbey
  `npc_wraith`, `npc_fallen_monk` and `npc_cultist`; the catacombs `npc_skeleton_unarmed`, `npc_skeleton_sword`,
  `npc_skeleton_axe`, `npc_zombie`, `npc_ghoul` and `npc_giant_bat`; the throne hall `npc_living_armor`,
  `npc_gargoyle` and `npc_cultist`; the feast hall `npc_giant_rat`, `npc_ghoul` and `npc_cultist`; the kitchen
  `npc_giant_rat`, `npc_ghoul` and `npc_giant_bat`; the barracks `npc_living_armor`, `npc_giant_rat` and
  `npc_cultist`; the stable `npc_giant_rat`, `npc_giant_spider` and `npc_boar`; the laboratory `npc_cultist`,
  `npc_wraith` and `npc_ghoul`; the dormitories `npc_ghoul`, `npc_zombie` and `npc_giant_bat`; the courtyard
  `npc_giant_spider`, `npc_giant_rat` and `npc_boar`. The pool of a pack is `ZONE_MONSTERS` in
  `tools/dungeon_new_tiles.py` (the sprite short names) and the pool of the app is the same list in `script.lua`
  (the `npc_` variants). The skeleton NPCs keep their old hit points (1, 2 and 3), the other monster NPCs have 1 to
  3 hearts and every hit deals one damage point; every monster NPC's `hp` and `attack` live in the same
  `script.npcs` record as the townsfolk's. Every hostile interior room and
  castle-wing room holds two or three monsters, corridors hold one or two, and the throne hall and the deepest
  catacombs add one more up to three; the outdoor zones, the village, the farm, the abbey quarter and the Royal
  Chapel and Royal Chamber hold none. Monsters in corridors and large rooms (fifty-six cells or more)
  patrol a deterministic closed route of two to five free cells of the room: on each enemy turn before they are
  alerted they step one walk-animated cell along the shortest path towards the current waypoint, and the path always
  stays inside the room. Monsters in smaller rooms wait in place. **A monster sees the knight anywhere in the same
  room**, with the straight line between them clear of solid props and carved walls; a wall or a prop on that line
  hides him, and a knight in another room is out of its eyes.
  The sight is asked again on every enemy turn: a monster that sees the knight abandons the patrol and chases him,
  stepping one walk-animated cell along the shortest path, or attacking with its attack animation when adjacent,
  and one that loses him goes back to its route — the alert does not stick. When a live monster is one square away from the knight (and the step between them can be crossed), the
  knight attacks it automatically at the start of his turn; tapping an adjacent monster attacks it at once, and
  tapping a farther monster walks to the nearest free cell beside it and attacks on arrival. **A strike is one
  lunge and one answer** (`battle.lua`): the attacker's attack frame and the defender's hit or death frame share
  one paint, and a second paint settles both (the loser's death frame held at zero); the old sequence of a
  wind-up frame, a lunge, an idle and then the answer's two frames is four paints cheaper per strike. Each knight
  hit takes one HP from the monster, plays its hit animation and removes it (as a death-frame corpse) at zero. The knight has
  6 HP shown by the six hearts at the top; each monster hit deals one damage point and the knight loses one heart
  every two points, so two hits are needed to lose a heart. A hit plays the knight's hit animation and reaching zero
  plays the death animation and restarts the current dungeon at its forest start room with full health, clearing the
  saved rooms of that dungeon. Hearts on the map are absorbed as soon as the knight ends a step within two grid
  steps of one (Manhattan distance, the nearest heart first, one heart per step), restoring one lost HP and clearing
  any partial damage; while he is at full health they stay untouched where they are. Enemies also act after the knight finishes a walk or
  an attack, so a whole resolved path finishes before the monsters move, and **the room keeps its own pace while the knight stands
  still**: an idle turn falls every 900 ms (`kIdleTurnMs` in `enemy.lua`) when no walk, attack or social panel is open, so a monster
  that sees him closes in and the tasks of the hour advance without a tap; a walk or a turn resets the clock. The probe keeps the
  pace tied to the knight's actions so the tests stay deterministic.
- **The fight clears the ground.** While a live, visible, non-neutral monster stands on a cell next to the knight, a
  paper disc of radius 88 centred between the two — thirty pixels above their feet — is painted over the cached
  scene, and every **floor prop** within 88 pixels of its centre (its own radius) is cleared whole: the ground of
  its sprite box (floor and rugs) is drawn back first, then the disc and the statics that stand over it, so the
  floor and the props of the circle disappear and the two fighters are read on clean paper. **The walls inside the
  disc stay** — they are its backdrop and they are behind the pair, so
  they do not hide them — and so does **every door, arch, gate and staircase**: an opening is never covered,
  neither by the disc nor by a prop of the generator. A static whose name is an opening (`open`) is never left out
  of the drawing and the disc is painted under it, so a doorway the fight reaches stays whole; hanging a prop beside
  a door is the generator's rule (number 11 below). A dead or hidden monster draws no disc. **The disc is damaged
  only when it appears, moves or goes away**, and its damage is the whole 177 × 177 box of the circle (`2 × 88 + 1`,
  its rim included) plus the sprite boxes of the floor props it leaves out at the old and the new centre, so a tall
  prop leaves the page whole instead of keeping its top cut at the edge of the box: repainting it on every paint of
  every step was the white circle erased and drawn again three times a tile, and in `du` the ghost of the props and
  the floor it had cleared stayed on the glass as a faint circle around the knight. A whole-map draw records the
  disc it has just painted, so the next partial step does not pay its box again unless the disc really changed.
  **The knight is painted over the front walls that would hide him** and no wall is erased, so the only damage
  of the knight is the box of his own sprite: in the open as well as behind a wall. Hearts on the floor are
  painted after the fight disc and stay visible.
- **Neutral townsfolk in the peaceful zones.** The peaceful rooms hold two to four neutral townsfolk from the
  generated 2x cast adapted from the `prompt_npc_*.png` sheets — `farmer`, `farmwoman`, `blacksmith`, `merchant`,
  `carpenter`, `tavern_keeper`, `monk`, `nobleman`, `gardener`, `town_guard`, `castle_knight`, `horse`, `sheep`,
  `dog`, `cat` and the `prisoner` of the prison cells and the underground floors — chosen by the seed. The cast
  shares the 88 px human height; the fat monk is 80 px and the town guard 100 px so his body matches the other
  humans under the taller spear.
  Forest and deep forest take the farmer with a dog; the gardens take the gardener, cat or sheep; the village takes
  the full village cast; the tavern beside the start takes the tavern keeper, the merchant and the blacksmith; the
  farm takes the farmer, farmwoman and animals; the castle chapel and chamber take the
  monk, nobleman and town guard; the abbey churches, scriptorium, refectory, kitchen and dormitory take two to four
  monks; the cloister takes a monk, gardener and sheep. The four animal kinds (`horse`, `sheep`, `dog` and `cat`)
  never speak: they carry no bubble and have no dialogue. **Every NPC has hearts and attack strength in
  `script.npcs`** (the townsfolk 2 HP, `npc_town_guard` and `npc_castle_knight` 3, `attack = 1`; the monster NPCs
  keep their 1 to 3 HP and `attack = 1`; `kind`, `mobile`, `armed`, `animal` and `monster` are fields of that same record).
  Tapping the body of a neutral NPC walks the knight beside it and attacks it; auto-attack only picks
  characters the knight is enemy to, so an unalerted townsperson is not attacked by walking past. **An attacked
  unarmed NPC flees**: it steps one free cell away from its attacker every turn until it is six or more cells away
  (`script.attacked`, `script.step`). **An armed one or a monster NPC answers**: the `armed` field of
  `script.npcs` is true for `npc_town_guard` and `npc_castle_knight`; on a hit that does not kill it, the armed NPC or the monster adds the attacker
  to its `enemies` (`'player'` for the knight, the attacker's variant for another character), so on its next turn it
  targets him with `enemy_ai.target` and attacks or gives chase. Monsters also attack the neutral prisoners of the
  underground rooms, who flee the same way. **A neutral NPC stops while the knight is within four tiles with a clear
  line of sight** (`script.respect_tiles`, `script.pauses_for_respect`), as a sign of respect; when the knight leaves
  the range it resumes its task. A neutral NPC that is fleeing or has the knight as an enemy keeps running or
  defending; monsters are not affected: they keep their hunt. The minimap draws a neutral NPC as an empty ring (11 px across, ring 2 px
  wide) and a hostile monster as a solid black disc of 11 px; a monster the knight kills leaves an **x** at its cell
  and keeps it — the record carries the `slain` flag — so the kill stays on the war map after the fight and after the
  room is rebuilt. **The x is painted after the knight's own mark**, over the paper halo of his target: a kill is
  always next to him, and drawn under it the cross was covered by his disc and never read. It is 11 px across — as
  wide as a monster disc — and 3 px wide, so it reads over the knight's disc. **The townsfolk walk**
  (the pack carries the idle and the two walk poses of the four sides of all sixteen names) while **the prisoners
  stand** until hit: they are neutral NPCs placed on the underground floors, they carry the same mindless `stand`
  schedule, they have a sign at every hour and the social panel names them `Prisoner`. **Where a neutral NPC walks**
  (`enemy_ai.step_toward`): every NPC path is a weighted Dijkstra search over the room, not a plain breadth-first
  one. A dirt path cell (`path_*`, the protected paths included) costs 1 lit and 2 dark, an off-path cell costs 3
  lit or 5 dark by day (`script.is_day`, hours 2..6) and 4 lit or 8 dark by night, and any cell within two tiles of
  a visible monster (`danger_map`) adds 20. A lamp, lantern, sconce, fireplace, brazier or candelabra marks the
  cells within two tiles of it as lit (`lit_map`). So a townsperson prefers a lit path or a daylight route, can
  still cross the open field by night when there is no other way, and goes round a monster's neighbourhood when a
  detour exists. The packs carry all sixteen NPC cast
  sheets, and a whole turn steps one animated cell. They keep their neutral status and their `alive` flag across
  save and restore (a fallen prisoner stays a corpse), and their placement never covers a heart, portal, protected
  cell or blocking prop. Every enemy carries a **`visible` flag** (true by
  default): one that is not visible is not in the room at all — it is not drawn on the page or on either map, holds
  no cell (the knight walks through and no path counts it), takes no turn and cannot be auto-attacked, and
  `enemy_ai.set_visible(ctx, e, shown)` moves it out of and into `combat.at` and `blocked` with it. **A character is
  born in that state**: every one of them is created with `visible = true` and `want_talk = false`, and the game
  changes those two afterwards —the hour of the office is what hides a sleeper or puts the bubble over a head—,
  never at the creation. The level
  record carries the flag as a sixth field (`variant,r,c,hp,alive,visible`); a record written before it, with five,
  reads as visible.
  **A person can also have something to say** (`want_talk`, `enemy_ai.want_talk`/`set_want_talk`): the hour of the
  office turns it on and off with the schedule (`script.talks`: today the farmer at Terce and None and the town guard
  at Vespers), the record carries that flag as a seventh field even while the character is walking, and a record
  written before it reads as no. With the flag on,
  a speech bubble with an exclamation mark (the `npc_talk` sprite, 84 px — 9 mm of the paper, the smallest thing a
  finger may touch) stands 90 px over the head of the person, drawn over the whole view so that no wall hides it,
  and its box is both the sprite and the finger's target: tapping it walks the knight to that person as a tap on any
  tile would, and stops there if he is already beside them, then opens the social panel; closing the panel hides
  the bubble (`want_talk` is cleared and `bubble_text` is wiped) and invalidates only the box of that bubble on the
  map canvas, so the page repaints that zone at `du` and not the whole view, and the next hour bell brings it back if
  the hour has something to say again. A person who
  is walking (`action = 'walk'`) carries no bubble; when the turn sets them back to idle the bubble returns if the
  hour still has something to say. The same hiding applies to a respecting NPC's `:-(` bubble while the moment
  lasts; the animal kinds never show a bubble.
- **Friends and enemies of every NPC.** Every character carries two relation lists, `friends` and `enemies`
  (`script.set_relations`, `script.apply_relations`, `script.ensure_relations`, `script.is_friend` and
  `script.is_enemy`). An entry can be any NPC type — the character's `variant`, for example `npc_monk` or
  `skeleton_sword` — the player (`'player'`), or a concrete character instance (a live character table or its
  `'@id'` text when saved). **The default enemies**: `npc_dog` has `npc_cat`; every armed NPC (the `armed` field of
  `script.npcs`, today `npc_town_guard` and `npc_castle_knight`) has every monster NPC; the player
  (`script.player_enemies`, consulted by `enemy_ai.auto_target`) has every monster NPC; every monster NPC
  (`monster = true`) has the player and every non-monster NPC in `enemies` and empty friends, and its routine
  (`script.schedules`: patrol at every hour); the other neutral NPCs carry empty lists. An armed one or a monster adds the attacker as
  `script.attacked` explains, and the lists travel in the
  eighth and ninth fields of a character record when non-empty (`enemy_ai.pack`/`unpack`/`record`), old records
  read with the neutral or hostile defaults, and the probe prints them as `friends=` and `enemies=` after the
  character line.
- **The days go by with the game closed.** The eight hours are a day of three hours of the wall clock, so the day of
  the run is one turn of the same cycle the hour is read from (`minimap.day`): the save carries the clock of the
  first Matins of the run (`day_at=`) and both the number and the hour are counted from there, so a run left at
  Compline comes back on the day the clock is in without anything ticking while the app is closed. **A new game
  opens at Lauds, the first daylight hour**: the run's first Matins is placed one hour before the new game starts,
  so day 1 begins with the new run and the bell turns from that clock. A save written before the field has none and
  reads the wall clock, counting from the Matins of the clock it opens at; the day turns at Matins, which is the
  bell that repaints the counters anyway.
- **The hours of the office rule the townsfolk and the night.** The clock's eight hours — Matins, Lauds, Prime,
  Terce, Sext, None, Vespers, Compline, one every twenty-two and a half minutes of wall time — each give every
  person of the room the task of its own schedule (`script.schedules`, one row of eight per kind): `sleep` is out of
  sight, `stand` keeps its cell, `field` walks to the field the room marked, `home` walks to the yard, `patrol`
  walks the route of the room and `wander` goes from cell to cell all over it. The farmer and the farmwoman sleep
  at Matins and Compline, are at the field from Prime to None and go home at Vespers; the gardener works the beds;
  the smith, the merchant, the carpenter, the tavern keeper and the nobleman stand at their place and sleep at
  Compline; **the monk reads the room he is in** (`script.monk_hours`): the church keeps the office with pray, sing,
  kneel and walk around the altar and aisle, the scriptorium reads, copies and shelves books at its tables, the
  refectory lays and serves the tables, eats and washes, the kitchen cooks, bakes, chops, washes and cleans, the
  dormitory rests, makes the beds and sweeps, and the cloister prays and works the beds; two monks of the same room
  take the two acts of the hour; the town guard and the castle knight stand still all day and patrol at Matins,
  Lauds, Vespers and Compline; the horse grazes and wanders by day and goes back to the yard at Compline; **the sheep live in the
  pen**: they leave it at Lauds, wander the whole room from Lauds to None and walk back to it at Vespers, to stand
  there through Compline and Matins; the dog and
  the cat wander at every hour. The cloister has no pen: its flock grazes the herb beds of the `field`. Every sheep searches for its way from another corner of the four sides it can walk
  (`enemy_ai.step_toward`), so two of them taking the same length go by lines that are not the same line. A person that walks to a point stays there until the next hour turns, and the
  **areas** it walks to are marked by the generator: the crop beds of the farm (`layout_farm`) and the herb beds
  of the abbey cloister (`layouts_extra.cloister`) as the `field`, the barn corner of the farm as the `home`, the pen
  of the sheep as the `pen`, and the altar, aisle, tables, shelves, hearth, wash tubs and beds of the abbey rooms
  (`altar`, `aisle`, `table`, `shelf`, `hearth`, `wash`, `bed`) as the places of the task of the hour
  (`script.task_areas`); an optional fifth field of an area is the set of substrings of the tile name that
  belong to it — `floor_crops` `floor_plowed` — so a farmer works a planted cell and never the dirt path.
  **The pen is a ring of fence round a court of four free cells with one cell open for the gate**
  (`layouts_extra.pen`), in the front left of the room when it fits: the farm places it on a clear four-by-four
  block, the court stays reserved from later props, and a cell the layout cannot take (a path, a door, another
  prop) only opens the ring further. The cloister places no pen, because a ring of fence in the garth would cut the cross and the hedge. The bell of the hour applies the
  whole schedule at once (`enemy_ai.hour`, also run when a room is built and when the page is rebuilt), and a
  room with no marked area leaves the person standing. The
  giant bat is out only at Matins and the wolf only at Vespers (dusk). **From Matins until Lauds the whole view is drawn inverted** — every present
  paints ink on paper and paper on ink over the map canvas only, with the labels, the minimap and the hour sign
  left positive (`canvas:invert` at the end of the map draw, which the kernel clips to the rectangle it is
  repainting, so a night step costs no more than a day one), and the bell repaints the whole view so the colours
  turn and turn back in one paint.
- **No top bar; circular war map.** The page has no title and no back button. The first line shows the current
  dungeon number and, on the right, one heart per remaining hit —a full heart for each HP left and an empty outline
  for each lost hit— and the counters take five lines: `Day D Cleared N` (the day of the run and dungeons
  completed), `Kills M/T` (monsters killed in the current dungeon against the total monsters of the current dungeon
  plan), `Rooms X/Y` (discovered rooms against the total rooms of the current dungeon plan), followed by the
  current room role (for example `Rooms 4/31 Kitchen`), `Missions A/P` (completed missions against the possible
  missions of the current dungeon seed, from `missions.counts`) and `Coins C` (the purse). The counter label
  reserves the right column for the Settings key; the map canvas starts below that header block. The
  three taps stay given to the page (the map reads taps). A circular war map sits in the
  bottom-right corner of the page outside the map canvas, so it covers no tile: a 224 px canvas (24 mm) showing a
  local view of the known dungeon plan centred on the knight (he is always the filled mark at the
  centre) in two colours, ink on paper, inside the hole of the Celtic medallion frame. The frame is the `minimap_frame`
  sprite (one of the packs, 224 x 224 px, two colours): the generated ornament of
  `res/source/Ornate Grayscale Celtic Medallion Frame.png` cut to its ink and reduced, and its inner circle is the
  clip of the plan (radius 64 of the 112), so the drawing of the map is what the medallion lets through. The visited rooms form one contiguous proportional floorplan: every grid row
  is a strip whose rooms keep their actual relative widths and whose height follows the rooms, so adjacent rooms share
  their walls with no gaps and the whole 5 x 5 plan reads as a single building while long rooms still look long and
  narrow ones narrow; row offsets and slight row-width factors keep every vertical link aligned. Every door is an
  opening in the wall at the real row or column of the room, with an outward arrow only while the room beyond is still
  unknown; each visited room is drawn from its own carved cell mask saved in the level record, so an irregular
  footprint keeps its missing corners and stepped outline instead of looking like a full rectangle (one hexadecimal
  digit per four cells in every row), and every solid wall inside the footprint (the barred prison cells) is drawn
  too. Visited corridor levels are narrow connector boxes bridging the shared wall
  between their two rooms. The
  castle carries a clear up staircase mark and the catacombs a down staircase mark, there is no floor fill, the living
  hostile monsters of the current room are solid black discs, neutral townsfolk are small empty rings, the monsters
  the knight has killed are **x** marks, and the drawing is clipped inside the ring. The hint wraps in the
  lower-left area beside the minimap, so the map keeps its full width and most of its height. The step count is
  kept in the saved game and in the probe, and restarts at zero when the knight enters another room or takes a staircase.
- **The canonical hours over the war map.** A sign of 224 x 38 px — the width of the minimap, over the medallion
  and just above it (the map canvas stops four pixels short of the sign, so it covers no tile) — shows the
  hour of the office in force: `Matins`, `Lauds`, `Prime`, `Terce`, `Sext`, `None`, `Vespers` and `Compline`, in that
  order, ink on paper. It is drawn on its own canvas: a two-pixel rule over the band and one under it, a small ink
  cross at each end and the word centred between them at scale 3. The band is one line of the page plus ten pixels, and the word is centred by the
  line **of its own scale** (`ui.line_height(3)`: 21 px with the five by seven face and 33 px with the disk's DejaVu
  Sans Bold, which is the face a board with `/fonts` on its disk draws with), so it clears both rules whichever face
  is in use. A line alone left the glyphs touching the rules, and a band centred on a fixed 21 px left them low
  under a face of eleven pixels a step. The whole cycle of the eight takes three hours, so each hour lasts twenty-two
  minutes and a half; the phase counts from the saved first Matins when the run has one (`day_at=`), so a restart
  does not jump, and an old save without it falls back to the wall-clock phase (`time.now_ms()`, or `sys.time_ms()`
  when the board has no hour). A new run sets its first Matins one hour back and opens at Lauds. When the hour turns
  the bell rings in the hint line (`The bell rings Terce.`); the first look after the page is built paints the sign
  and rings nothing.
- **Settings button and settings view.** A framed 84 x 84 px (9 mm, docs/93) button sits at the top right, directly
  below the hearts and right-aligned after the `Day D Cleared N` line; it carries only the system `settings` gear
  icon, with no word. A 2 x 2 grid of four square item slots sits at the bottom left, above the hint and to the left
  of the war map: each cell is 9 mm (83 px, docs/93) when the space allows and never under 7 mm (65 px), drawn as a
  two-pixel ink frame on paper with the item sprite of the drawer slot fitted inside and empty cells left empty. Each
  slot is its own focusable `ui.canvas` segment that invalidates itself when `items.lua` reports a change. A tap on a
  slot is consumed and never walks the knight standing under it; it opens a `ui.menu` card over the paused game with
  a vertical list of `Use` when the item has an effect and `Drop` (260 x 240 px, two full-width rows of 82 px), and
  the action is applied in the game loop. The gear pauses the game, releases the game page and opens a full-page
  settings view with the system `back` key and the title `Settings` in its header, washed to paper with `ui.clear`.
  The settings view holds three options. **New game** is a full-width framed button with the `reboot` icon at the left and its word; pressing it
  opens the system `ui.dialog` card `Are you sure?` with `Keep` as the default door and `New game` as the other.
  Only `New game` resets the run: a fresh seed, depth 1, full health, zero steps, cleared dungeons and kills, empty
  saved room levels, the forest start, the run's clock opening at Lauds and a clean view cache; cancelling leaves the game and the
  settings view untouched. **Entity silhouette** is a `ui.slider` from 0 (disabled) to 5 (thickest) under its label; its value is stored
  as `silhouette=N` in `/cfg/dungeon_o_clock.txt`. **Difficulty** is a `ui.selector` with the system `ui.picker`
  card, offering `Debug`, `Easy`, `Normal`, `Hard` and `Insane`; its value is stored as `difficulty=<name>` in the
  same file and defaults to `Normal`. The back key releases the settings view, rebuilds the game page,
  restores the base and minimap from the view cache and presents the page clean again.
- **Difficulty and the generators.** The chosen difficulty reaches the generators: `dungeon_gen.make_world` and
  `make_catacombs` scale the room plan by `room_delta` (Debug −2, Easy −1, Normal 0, Hard +1, Insane +2),
  `room_gen.decorate` scales the carved shape of the room by `shape`, `script.enemy_wanted` shifts the monster
  count by `enemy_delta` with its own floor and cap (Debug 0; Easy −1 cap 2; Normal unchanged; Hard +1 cap 4;
  Insane +2 cap 6; peaceful rooms stay empty), and the heart count shifts by `hearts_delta`. `Normal` is the old
  behaviour exactly. The current difficulty applies to newly built rooms and their enemies; the dungeon plan keeps
  its own `plan_difficulty` (saved in `game.txt`, `Normal` for old saves) until **New game** takes the current one.
- **Entity silhouette.** When the slider is above zero, characters and important objects — chests, weapon racks,
  armour stands, unrolled maps, potions, rolled scrolls, key rings, coins, mortars and the `item_*` objects of
  `items.tpk`; **every floor pickup (`combat.item_at`) is an entity whatever its sprite name** — draw through the kernel
  `canvas:image(..., true, thickness, 15)` primitive, which streams the sprite's opacity rows through a bounded row
  window, dilates them and paints the outer ring in paper after the sprite, skipping the sprite's own opaque pixels.
  It reuses the same tilepack sprites, so no extra tileset weight is added; the app passes the thickness and a level
  of 15, and the kernel does the row-window dilation and painting in C with a small no-relief scratch block (about
  714 bytes for a 240 x 180 sprite at radius 5; if the block cannot be allocated, a cached sprite falls back to the
  direct ring scan). Character and object damage boxes grow by the same thickness (the picture box of the sprite
  at the feet of the character), so a moving sprite never clips its ring, and the night inversion is applied after
  the map so the ring follows the paper/ink of the hour.
- **Coins, drawer and shops.** The fifth line of the counters label shows the coin purse (`Coins N`), after the
  `Missions A/P` counter of the current dungeon (`0/1` before the chest is opened, `1/1` after). `items.lua`
  keeps the coins and the four-slot drawer, places one coin pile and one object on deterministic free floor cells
  of each built room (the first room of the run leaves the knight with seed money), and collects a pickup when the
  knight enters its cell; collected cells are remembered for the run and saved in `game.txt` as `coins=`, `bag=`,
  `collected=`, `shops=` and, when an item is lying on a floor, `dropped=`. A full drawer leaves a floor object in
  place. Every item has a type and a function in the catalogue: `consumable` items (`potion` restores 2 health;
  `bread`, `cheese` and `ale` restore 1; `tonic`, `elixir`, `salve` and `spell_scroll_heal` restore more),
  `tool` items (`scroll` opens the full map, `hourglass` freezes enemies for 15 seconds, `key` opens a hidden
  strongbox for 12 coins, and `spell_scroll_time` and `spell_scroll_way` repeat the hourglass and the map),
  and `valuable` items (`goblet`, `jewel`, `gem`, `crown`, `silver_ingot`, the story goods and the other spell
  scrolls) that are only worth selling. The existing items draw from the shared `items.tpk` with their own
  `item_*` sprites (`item_potion_round`, `item_scroll_rolled`, `item_key_iron`, `item_goblet`, `item_hourglass`,
  `item_jewel_box`), and the catalogue adds the mission goods (`water_flask`, `seed_pouch`, `herb_bundle`,
  `lamp_oil`, `salt_pouch`, `rope_coil`, `bell_hand`, `wheat_sheaf`, `candle_blessed`, `prayer_beads`,
  `holy_water`, `incense_bundle`, `signet_ring`, `book_chronicle`): the floor pickups `kOrder` can hand out the new
  goods too. `Use` consumes an item and applies its effect; `Drop` leaves it on the knight's floor cell,
  where it stays until collected after stepping away and coming back and survives the save (a save loaded with the
  knight standing on it does not pick it up until he steps away). A mission key
  (`missionkey<seed>1`) is a `quest` item registered by `missions.lua` with the chest-key sprite of its story
  (`item_key_chest` by default, `item_key_room`, `item_key_gold`, `item_key_iron`, `item_key_rusty` or
  `item_skeleton_key`): it has no `Use` or `Drop` action, cannot be dropped or selected in a trade
  (`items.droppable` is false and `trade_quote` refuses it with `That is needed for a task.`), and is consumed
  when its mission chest opens. The game page shows the
  drawer as the 2 x 2 icon grid in the bottom-left corner. The `merchant`, `blacksmith` and `tavern_keeper` kinds are
  shopkeepers: their dialogue adds `Buy` and `Sell` choices (the other kinds keep only their talk and `Farewell`),
  and both close the dialogue and open the Drawer trade page over the paused game with the system `back` key and
  the title `Drawer`. The page is split in two columns, `You` on the left and the shopkeeper on the right: each
  column has a coin entry with the coin sprite and its amount (`17c`) above a 2 x 2 grid of 9 mm (83 px) item
  cells that draw the sprites of the four drawer slots and of the shopkeeper's stock. Tapping an item cell toggles
  it in the offer with a four-pixel ink border; empty cells are not targets. The status line shows the balancing
  coins of the selection: the player pays the difference between the shopkeeper's `buy` values and the player's
  `sell` values, or the shopkeeper pays the opposite difference, and the `Trade` key performs the exchange only if
  the player has the coins, the drawer has room for the items received and the shopkeeper's purse has the coins to
  pay. A sale to the shopkeeper is an empty NPC side and the player's item on the left; a purchase is an empty
  player side and the NPC item on the right; a barter puts items on both sides and balances the rest with coins.
  The shopkeeper's purse starts at 60 coins for the merchant, 40 for the blacksmith and 35 for the tavern keeper,
  grows when the player buys and shrinks when it pays for what it buys. Old saves without the item fields start
  with zero coins, an empty drawer and the three default purses; **New game** clears the purse, drawer, collected
  pickups and resets the purses.
- **Missions and the map.** Each surface dungeon generates one deterministic mission from its plan and seed
  (`missions.lua`, described under *The mission generator*). An existing NPC in a reachable room is the giver;
  while the mission is offered or given and that NPC is awake, its talk bubble stays visible even outside its
  usual dialogue window, and the dialogue gains an `Ask for the chest key` (or `Ask about the task` / `Ask for
  the key again`) option before `Farewell` and, on a shopkeeper, before `Buy` and `Sell`. Choosing it hands over
  the mission key if the drawer has room; a story with a `needs_item` first asks the player to bring that item
  (`Bring me <item> first.`) and consumes it when the key changes hands; a full drawer leaves the mission offered
  and says so in the reply. The story text of the mission (its title, ask, give, remind and open lines) rides in
  those replies, so the mission tells a small tale about the giver's room and the item it wants. The target room
  holds a `chest` cell object placed on a free floor cell, drawn dynamically so the cached ground
  never keeps it. Walking onto the chest without the key says it is locked; with the key it consumes the key,
  opens the chest, grants its reward (coins or a catalogue item, depending on the story) and marks the mission
  done; the chest open line adds the story's `open` sentence. A chest whose item reward cannot fit in the drawer
  stays closed until space is free. Mission state and chest cell are saved in `game.txt` as the optional
  `missions=seed:state,r,c;...` line; old saves without it generate a fresh mission when their room is built.
- **The social panel and the signposts.** Each signpost of the forest crossroads carries the same 84 px speech
  bubble as a person who wants to talk, but with an information `i`. Tapping a signpost opens the social panel in
  the lower-left area, to the left of the minimap and the hour sign: a 6-line bordered canvas with the title and the
  wrapped text of the sign (`social.open` recovers the text from `social.look`). **Tapping a person's bubble opens a
  dialogue with a menu of answers**: a full-width bottom sheet with the title, the NPC's line wrapped in up to three
  lines and one `ui.button` of 83 px (9 mm, docs/93) per reply from the dialogue files of `res/dialogues.txt`
  (`dialogue.lua`). A reply with a next node replaces the line and its keys with the NPC's answer, and a reply
  without a next node closes the dialogue (the `Farewell` key). The entries of a speaker are chosen by hour, room
  theme and generated story place; a speaker with no matching entry has nothing to say in that hour, and when a
  room holds several people of the same kind only one of them carries the bubble at a time. A quiet (idle) awake
  shopkeeper always carries a `$` bubble even when the hour has no dialogue entry, so the trade is known without
  opening him: the root falls back to his `say` line with `Buy`, `Sell` and `Farewell`. A mission giver carries
  the ordinary talk bubble while its mission is active and awake, and its root gains the mission option described
  under *Missions and the map*; the mission reply is followed by `Farewell`, and a shopkeeper keeps `Buy` and
  `Sell` beside it. Ordinary talkers keep the
  `!` of the bubble sprite, signposts show `i` and respect shows `:-(`; a walking or sleeping shopkeeper shows no
  bubble. The panel and its keys are released and the page repainted when the
  interaction ends, on the next tap outside the interaction and when the page is released; **closing the panel hides
  the bubble it was opened from**: an ordinary NPC's `want_talk` is cleared (and its `bubble_text` with it) and a
  signpost's `want_talk` is set false, while a shopkeeper keeps `want_talk` true so his `$` trade bubble remains
  until the hour or the room changes; only the box of that bubble is invalidated to clear the old bubble pixels or
  repaint the new symbol (`social.bubble_box` and `social.repaint` are the app's hooks into `enemy_ai.bubble_box`
  and `enemy_ai.repaint_bubble`). The panel is a `ui.control` kept while the page lives and hidden off the view
  instead of released; closing it covers its old box in `du` from `page.lua` (paper and the repaint of every
  widget under it), so no release wash of `gl16` is left on the page. `social.release` releases the panel and its
  buttons with the rest of the page, so a page rebuilt after the full map, Settings or a resize creates them again
  on top of the new widgets. When the hour bell or the end of a respect
  turns a bubble on or off, the app
  snapshots the boxes with `enemy_ai.view_marks` before the change and invalidates only the union of the boxes that
  changed (`enemy_ai.box_between`); only the turn between Matins and the daylight, which inverts the whole view,
  invalidates the whole map canvas. **While the social panel is open the game is paused**: no walk,
  combat turn, auto attack or hour tick runs until the panel closes.
- **Full map view.** A tap on the circular war map of the corner opens it — there is no map key and no map face, and
  a tap on the war map never walks the knight either: the whole 224 px square of the canvas takes it. The tap opens
  a new full-page view of the whole 5 x 5 plan below a header band: the same visited room footprints,
  internal walls, door openings, staircase marks and current-room enemies as the circular minimap, scaled to fit the
  page and clipped to the map area. The knight is drawn at his actual cell inside the current room as a large target
  mark (paper halo, double ink ring, centre disc and four clipped arms), so his position is unmistakable. The
  header band carries the system `back` key with the title `Map` at the top left. Opening releases the game page,
  clears the whole page and presents the map clean; the game is paused and taps outside the back key are ignored
  while the map is open. The back key releases the map page, rebuilds the game page, restores the base and minimap
  from the view cache, and clears and presents the whole page clean again. Resizing while the map view is open redraws it at the new size.

## The generator

Every dungeon plan is generated from a seed with a small deterministic linear congruential generator (`next_seed` /
`rnd` in `dungeon_gen.lua` and the per-room generator), taking the high 16 bits of each step for the result. The previous dungeon seed is the modular inverse step
(`prev_seed`), so going up and returning down restores exactly the same dungeon. Every plan uses the same five design
stages for a room: choose the room type (room, corridor, catacomb or forest), choose its size, place the floor, place
the walls and portals, cut the irregular footprint, and place the decoration. The plan is fixed around the forest walk
between castle and catacombs; the seed chooses room sizes and footprints, which six of the fourteen catacomb links
become corridors and the room seeds; only the current room or corridor is built.

### The dungeon generator

`dungeon_gen.lua` designs the 5 x 5 base plan in three phases before any room is built. The first phase lays four named
zones and places their specific rooms with a shape rule and a dimension range:

- **Forest:** the `forest_clearing` specific room (`forest`, 13..15 by 11..13) and its three secondary rooms:
  the `tavern` (10..12 by 8..10) directly above the clearing, `walled_garden` (`garden`) and `deep_wood`
  (`forest_deep`, both 9..11 by 8..10).
- **Castle:** the `kings_hall` (`castle`, 14..16 by 12..14), the `dining_hall` (`castle_feast`, 11..13 by 8..10),
  the `great_library` (`library`, 11..13 by 8..10, the room above the throne hall), and the secondary
  `guardroom` (`castle_guard`), `royal_chapel` (`castle_chapel`) and `royal_chamber` (`castle_chamber`).
- **Abbey:** the six abbey rooms: the `scriptorium` (11..13 by 8..10), the `cloister` (`abbey_garden`, 10..13 by
  9..11), the `refectory` (11..13 by 8..10), the `abbey_kitchen` (9..11 by 8..10), the `abbey_church` (10..13 by
  9..11), and the secondary `abbey_dorm` (10..12 by 8..10) in the cell above the row-five chain.
- **Catacombs:** the `deep_catacomb` (`catacombs`, 10..12 by 9..11) exit with its down staircase, and the secondary
  `crypt_armory` (`armory`) and `torture_prison` (`prison`) rooms.

The second phase fills every remaining base slot from the shuffled pool of twenty-two themes (`corridor`, `dining`,
`kitchen`, `bedroom`, `barracks`, `prison`, `chapel`, `library`, `armory`, `forge`, `village`, `farm`, `river`,
`mountain`, `shrine`, `ruins`, `traps`, `alchemist`, `workshop`, `tavern`, `study` and `tower`), skipping the roles
already reserved by the architect (including the fixed tavern). These fill rooms take the general shape rules (or the corridor strip of 8..12
by 5..6), and the
zones, tiers, designs and dimensions are printed by the probe as `architect` and `arch room` lines. The tests
`test_the_dungeon_o_clock_architect_designs_zones_and_shapes` and
`test_the_dungeon_o_clock_architect_fills_remaining_rooms` check the zone layout, the specific and secondary rooms,
their shapes and the fill-only slots.

1. **A 5 x 5 room plan with forest zones, castle wing, abbey quarter, catacombs and corridor levels.** The plan is
   fixed around the starting elements: `castle` (14..16 by 12..14) at the bottom-left of row three, `forest` (13..15
   by 11..13) beside it as the start room, the `tavern` (10..12 by 8..10) directly above the clearing with a door
   from the start, `garden` and `forest_deep` continuing the forest walk to the right,
   `library` (11..13 by 8..10) above the throne hall as the great library, six fill slots in rows one and two and
   the rightmost cell of row three, and `catacombs`
   (10..12 by 9..11) at the top-right as the exit with the down staircase. Row four holds the four-room castle wing
   `castle_feast` (11..13 by 8..10), `castle_guard` (8..10 by 6..8), `castle_chapel` (9..11 by 8..10) and
   `castle_chamber` (9..11 by 8..10), linked vertically from the throne hall and in a chain to the right, and the
   abbey dormitory `abbey_dorm` (10..12 by 8..10) in its rightmost cell. Row five is the abbey quarter:
   `abbey_scriptorium` (11..13 by 8..10), `abbey_garden` (10..13 by 9..11), `abbey_refectory` (11..13 by 8..10),
   `abbey_kitchen` (9..11 by 8..10) and `abbey_church` (10..13 by 9..11), each linked up to the row-four room above
   it. Both catacomb rows form a
   full 2 x 5 loop grid and join the rightmost third-row room; extra direct passages connect the castle crypt to the
   catacomb room above it, a forest postern to the Guardroom, the garden arch to the Royal Chapel and the rightmost
   catacombs room to the abbey dormitory. Fourteen catacomb links are available and six of them become an extra corridor
   level (6..9 by 5..6 horizontal or 5..6 by 6..9 vertical — never square, so the long axis always says how the
   corridor runs, with a carpet lane and a colonnade on each side) with a door at each end on the same lane and the
   zone of its link, so the corridor draws the pack of its area. The resulting 31-level plan carries
   86 doorway entries, and most of the twenty-five base rooms have three or four doors instead of two. The main route
   runs forest start, garden, deep forest, the catacombs entry, the six fill rooms through both looped rows and the
   deepest catacombs; the tavern opens directly above the clearing, the forest's left side opens the throne hall
   through its path gate, the throne hall opens the castle wing, and the wing opens down into the abbey quarter.
   Every room is reachable from the start (room 12) and the exit (room 5) has a route from it. Each room has its own
   deterministic room seed derived from the dungeon seed and its id.
2. **Doors become room portals.** Every link has a door on an interior row or column that fits both connected rooms,
   including the narrow corridor ends. Every door has an extra threshold tile on the far side of its wall: the top room
   gets a threshold row below its bottom wall, the bottom room gets a threshold row above its top wall, the left room
   gets a threshold column past its right wall and the right room gets a threshold column before its left wall. The
   portal cell is that extra threshold tile and its protected foot is the boundary cell inside the room; tapping
   either cell activates the portal, so the transition area is two cells deep while the drawn door keeps its one
   protruding tile. The door frame (`wall_arch_open_edge_*` or `wall_door_open_edge_*`) is on the cell that owns the wall.
3. **A room map is one room.** The interior room lies inside the generated width by height bounding box, but its
   footprint can be irregular: after portals and paths are placed, the layout cuts up to 30 % of the cells with
   chamfered corners (one large corner and up to two smaller ones), a recess from the bottom or right edge in larger
   rooms, and small notches along the side of corridors, always keeping every protected cell and a one-cell halo
   around doors, stairs, paths and entrance. The open rooms (`garden`, `village`, `farm`, `river`, `mountain` and
   `shrine`) cut up to 34 % with three to five side bays plus a jagged outer border; `forest` and `forest_deep` keep
   only the chamfered corners, so the wood is a plain clearing whose floor is not cut into thin strips, and the three
   forest zones grow their tree belt along the actual carved boundary instead of the bounding rectangle. The abbey
   cloister (`abbey_garden`) keeps its full rectangle so its four walkways and the central garden stay whole.
   Walls are then rebuilt on every exposed edge: NE/NW variants and inner
   `wall_corner_edges_ne_nw` corners on the back edges, and SE/SW front variants on every exposed edge of the room —
   the last row and column of the map grid included, so a room with no door below or to its right is still walled
   on that side — while preserving door and arch frames. The map adds one extra
   threshold row for a top or bottom door and one extra threshold column for a left or right door, holding only those
   portal cells. A door is entered only from its protected foot cell; a path never crosses a portal cell in the
   middle.
   The entrance cell, every portal cell and every portal foot are protected from props and skeleton spawns; skeletons in
   open rooms can walk over protected path cells, but never over a portal cell. Each theme has its
   own floor tile, floor-prop palette, wall-prop palettes for the NE and NW walls, rugs, featured piece and surface
   props; `room_gen.lua` and `layouts_extra.lua` arrange them as described in item 7. The forest start room uses the outdoor
   atlas: mixed grass, leaf litter, roots, dirt and wildflower ground with dense trees, stumps, bushes, boulders, rubble
   and fallen logs in place of furniture, and it has open boundaries with wooden fence gates on the doors. A dirt path
   crosses the trees from the top entrance to the crossroads at the centre and from there to every door (castle gate,
   garden fence and Guardroom postern); the path mask of every tile includes every neighboring path tile, so the
   branches meet at the crossroads and every path leads to a gate or the entrance; five signposts stand around it
   (`Village`, `Abbey`, `Castle`, `Dungeons`, `Forest`). **There is no gatehouse or other masonry on the forest
   surface**: the castle is reached through its
   path gate and the dungeons only through the stone arch into the ruined catacombs, where broken columns, rubble and
   bones frame the down staircase. The garden and
   the deep forest continue the dirt path between their fence gates and the stone arch into the catacombs; the deep
   forest also carries broken ground, fallen logs, dead trees, skulls and bones near the arch. The garden uses ploughed
   fields, crops, hay bales and a well; the deep forest uses leaf litter, roots and dead trees. The castle uses slabs,
   mosaic, inlay and checker floors with columns, feast tables, thrones, banners, fireplaces and armour, and wears the
   `castle_decor_eink_v3` set: carved wall masonry (`castle_wall_*_edge_ne/nw`), paintings, tapestries, curtains,
   mirrors, shields, halberds, wood/iron/basket torches and sconces, four-poster beds, carved bookcases, wardrobes,
   armoires, linen cupboards, sideboards, display cabinets, chests of drawers, high-back and carved chairs, statues of
   kings, queens, knights, saints, lions and busts, floor lamps, braziers, amphorae, ewers, jars, urns, vases, basin,
   medallion/fleur-de-lis/heraldic/geometric/vine/checker hall and runner rugs, round rugs, and a full royal table
   service; its up staircase stands in a clear interior cell with the walkable foot one cell further inside. The
   catacombs are a ruined zone with mixed old and castle decoration: cracked and reinforced walls, mixed floors,
   coffins, sarcophagi, cages and rubble; their down staircase stands in a clear interior cell with its foot one cell
   inside. The two walled interior-garden themes reuse the castle masonry and walls: `castle_garden` lays a stone
   ambulatory and cobble cross paths around a lawn and flower parterre with a central open well, diagonal columns,
   king/queen/lion statues, clipped bushes, benches, urns and oak trees; `abbey_garden` is a rectangular cloister:
   a stone walk on all four sides of a central garden, an arcade (open or plain bays) on every garden edge, plain
   outer walls where the doors open onto the walk, a cobble cross, crop beds, lawn and flower patches, a yew, a ring
   of clipped low hedge one cell inside the arcade and centred in its cells, herb planters and benches on the outer
   walk against the walls; no wall hangings, and the lavatorium, cross, beds, planters, arcade bays and task areas
   move a little from room to room while the cross paths stay open. Every interior theme has its own coherent layout,
   described under item 7.
4. **Prison cells.** Inside the prison room two or three cells are cut along the left wall and then the top wall:
   each cell is a blocked floor cell with a grate or cracked floor, a barred door edge and wall, and its own standing
   `npc_prisoner` spawned inside it; each cell is kept only if the route between every portal foot and the entrance
   still exists, and the script receives the cell list to fill every cell instead of placing prisoners at random.
5. **Walls and corners on the room edges.** A cell in the top row gets an NE wall; a cell in the left column gets an
   NW wall; the top-left corner gets `wall_corner_edges_ne_nw`. Door frames and the entrance or stair arches replace the
   wall variant on the matching edge. Every exposed SE or SW edge gets its front wall — the last row and column of
   the map grid too, an outer room border included — except the cell of a doorway, which stays open; the knight is
   painted over the front walls that would come between him and the glass, so a room walled all around hides
   nothing. The castle's four wall edges draw one of the nine
   carved `castle_wall_*` styles (royal ashlar, carved arches, royal relief, wainscot, gothic tracery, fresco,
   pilasters, niche and stained glass); wall props mount on the NE and NW castle variants. The forest start room is
   open, has no rugs, and its door edges carry the outdoor wooden fence gate instead of a wall frame; garden and deep
   forest keep fence gates between the exterior zones, while the deep forest opens into the catacombs through a stone
   arch. Ruined rooms use a cracked/reinforced wall
   mix, while the castle and catacombs carry dense wall decoration (paintings, tapestries, curtains, banners, torches,
   sconces, mirrors, shields, halberds, skulls, chains and cages).
6. **Entrance, castle and stairs are never missing.** The forest start room gets its entrance cell on the top row;
   it is only the marker where the knight starts. A breadth-first path from the entrance to the crossroads and from
   there to every door is painted with `path_dirt_edges_*` tiles and protected from props and signposts; garden and deep
   forest paint their own paths between the exterior doors. The castle's up staircase (`stairs_up_ne_rise_48`) and the
   deepest catacombs' recessed down staircase (`stairs_down_ne_recessed`) are placed in interior room cells with the
   walkable foot one cell inside, so the knight reaches the staircase and the `Loading` transition without stepping
   through a wall; the catacombs down staircase is framed by ruins (`layout_catacombs`). A dungeon always has its
   entrance, its castle staircase and its exit; the exit room is always reachable from the start room.
7. **Coherent themed layouts without blocking the way.** Decoration lives in `room_gen.lua`, with the extra layouts
   in `layouts_extra.lua`, called once per room with the build state. Every theme has a fixed architectural
   grammar instead of random props: pieces stand against the
   NE and NW walls or in planned rows, and the tall cabinets (wardrobes, armoires, cupboards, display cabinets,
   sideboards, chests of drawers and carved bookcases) are accepted only with the plain wall behind their facing
   or next to another cabinet, never in a wall corner or against a front wall that would hide them; door
   approaches keep a three-cell clear landing, and every solid placement is
   still accepted only if the breadth-first search reaches every walkable cell for the knight and every
   skeleton-reachable cell for the skeleton graph; in open rooms the protected path cells belong to that graph,
   while portal cells do not. Closed rooms cut away any free corner pocket that protected door or stair cells would
   isolate, so the skeleton graph stays one region, and floor paints leave protected cells untouched.
   - **Castle (throne hall):** the Gothic throne sits centred on the top wall over a carpeted dais three cells deep,
     and **the colonnade runs from the entrance to three cells before the throne**: paired columns flank the aisle
     every two cells with braziers and candelabras between them, a heraldic runner traces the aisle from the front
     of the room to the dais, statues stand near the throne and at the front, and fireplaces, tapestries, banners,
     paintings, shields and torches dress the walls.
   - **Corridors:** the corridor strip is five or six cells wide, so a carpet runner follows the door lane (both
     end doors share it) and a colonnade stands on both sides every two cells, one cell in from the walls, with the
     row in front of the lane left clear to walk; braziers mark the route on the outer rows, banners, tapestries,
     torches and lanterns hang on the walls, and only passable skulls, bones and rubble lie between the columns.
   - **Dining hall:** rows of long wooden tables stand centred across the hall with high-back castle chairs on both
     sides of every row, roast, goblets, bread, cheese, fruit baskets, silver plates and candelabras on the tabletops,
     sideboards, display cabinets and shelves against the walls, fireplaces and tapestries behind, and store barrels
     and crates in the corners.
   - **Kitchen:** a workbench with kitchenware leads against the top wall, stocked and empty shelves and cupboards
     line the top and left walls, barrels, crates, boxes, a trough, grindstone, handcart, spinning wheel and pots hold
     the bottom and right walls, and sacks, baskets, mortar and straw rugs sit near the work area.
   - **Bedroom:** four-poster beds stand against the top and left walls with bedside tables, wardrobes, armoires,
     chests of drawers and linen cupboards along the walls, curtains above the beds and a round castle rug in the
     middle.
   - **Barracks:** bunks line the top and left walls, a map table with stools, maps, dice, coins and tankards anchors
     the room, weapon racks, armour stands, dummies, targets, crates, barrels and chests fill the walls, with banners,
     shields and crossed halberds above.
   - **Armoury:** racks, armour stands, training dummies and display cabinets line the walls, a large worktable holds
     coins, dice, ingots and a jewel box, chests, crates, boxes and barrels sit in the corners, and loose ingots and
     coins lie near the table.
   - **Forge:** the stone forge stands on the top wall with bellows, trough, anvil and pot beside it, the workbench
     carries ingots, scales, mortar and candles, and storage barrels, crates, handcart, grindstone and boxes line the
     other walls over a straw rug and iron torches.
   - **Prison:** two or three barred cells are cut consecutively into the left wall and then the top wall, each with a
     cage, iron maiden or pillory, barred door edge, grate or cracked floor, and kept only if connectivity holds; a
     guard table with keys, scrolls and a skull, a torture rack, cages, an iron maiden and a pillory furnish the rest,
     with manacles, chains, hanging cages and skull trophies on the walls.
   - **Chapel:** the candle altar stands centred on the top wall with book, goblet, urn and candelabra, a checker
     runner walks the aisle, columns flank the nave in wider rooms, parallel rows of kneelers face the aisle, and a
     lectern, brazier and saint statues stand near the altar under tapestries, paintings and curtains.
   - **Abbey quarter:** the scriptorium reuses the library layout, the refectory the dining rows, the kitchen the
     workbench and stores, the dormitory the four-poster beds and the abbey church the chapel altar and kneelers;
     all five draw the `abbey` pack and mark their `altar`, `aisle`, `table`, `shelf`, `hearth`, `wash` and `bed`
     areas so the monks walk to the place of their hour. The cloister is the abbey garden described below.
   - **Library:** carved, filled and stocked bookcases stand at every second cell of the top, left, bottom and right
     walls; a central stack row (two rows, facing south-west and north-east, in rooms nine cells high or more) keeps
     its free ends clear of the walls and leaves the central aisle open. Three or four reading tables stand in the
     open bands, at least four cells apart and with three clear sides so no table is wedged against a shelf, each
     with two chairs, standing candelabra, two tabletop pieces, loose books and scrolls nearby, lecterns at both
     ends, planters and urns in the corners, a carpet down the central aisle and a checker rug under every table;
     this is the one room where furniture is allowed in the middle.
   - **Castle wing:** the Great Hall places two banks of four plain trestle tables around a fleur-de-lis runner
     with aligned rows of chairs facing the tables on both sides, at most two dishes per table, served by a
     nobleman, a castle knight and a tavern keeper, with roast, bread, cheese, fruit, goblets and candelabra,
     sideboards, fireplaces and banners;
     the Guardroom lines castle weapon racks, armour stands, training dummies, targets, crates, barrels and chests
     around a map table with stools under heraldic banners, shields, crossed halberds and torches; the Royal Chapel
     uses mosaic floor, stained-glass/fresco castle walls, a columned nave, rows of kneelers, candle altar, lectern,
     braziers and saint statues; the Royal Chamber has twin four-poster beds with curtains, royal round and vine
     rugs, a central fireplace, gothic wardrobes, armoires, linen cupboards, bedside tables with perfume, flowers,
     letters and books, mirrors and portraits.
   - **Castle parterre gardens:** the floor is repainted as a stone ambulatory following the irregular edge, cobble
     cross paths and a 3 x 3 central landing around an open well; the quadrants alternate lawn and wildflower
     parterre blocks with flower borders along the paths. Round and fluted columns mark the bed corners, with
     king/queen/lion statues, clipped bushes, benches, floor urns and oak trees; paintings, tapestries, banners,
     sconces and lanterns dress the castle walls. The layout remains for any fill room given the theme.
   - **Abbey cloister:** `layouts_extra.cloister` keeps the room's full rectangle and builds a stone ambulatory
     one cell wide round a central garden. A tall open arcade of seamless
     `arcade_ne`/`arcade_nw` or `arcade_plain_ne`/`arcade_plain_nw` bays (72 x 132 px, wide enough for a monk to
     walk through) stands on all four edges of the garth, with one open bay at the middle of each side where the
     cross path enters and the matching corner bay at the north corner. The outer walls are plain Cistercian panels
     (plain ashlar, stone benches, blind arcades, book cupboards, lancets, oculi and aumbries) where the doors open
     onto the walk; no tapestries or paintings hang. The garth always keeps its cobble cross paths and **a ring of
     clipped low hedge one cell inside the arcade**: each `hedge_low_ne`/`hedge_low_nw` run and each `hedge_corner`
     bend is centred in its own cell, one cell thick, with the cross path of every side open through it; the layout
     varies from room to room: the roofed lavatorium and the stone cross take the centre of the garth or the centre
     of one of its four inner quadrants, one each, so they are interchangeable; the crop beds vary between four, two
     opposite or none; the arcade uses arched or plain bays; the yew sits at an inner corner, 1..4 herb planters
     stand on the garth border strip and the flowers move; and one or two stone benches stand on the outer walk
     against the walls, never across a passage. There is no sheep pen (the flock grazes the `field`), and the
     `altar`, `field` and `aisle` areas follow the chosen features so monks and the gardener walk to different
     places and activities.
   - **Deepest catacombs:** two rows of columns flank the aisle with braziers between them, sarcophagi and coffins
     line the top and left walls, cages, iron maidens, pillories and torture racks occupy the corners, and passable
     skulls, bones and rubble cover the floor below skull trophies, chains, hanging cages and unlit iron/wood torches.
   - **Forest and deep wood:** the wood grows in groves along the paths (`layout_forest` in `layouts_extra.lua`). The
     distance of every floor cell from the path pages is measured in breadth-first order, and the cells one step off
     the path seed clusters of two or three oaks and pines (dead trees and stumps in the deep wood) that grow one
     band further out, with the third band and the rest of the clearing seeding fewer clumps of the same size, so the
     wood stands beside the path and the floor is seen through it; a tree whose sprite would cover a path tile is not
     planted, so trees stay on the far side of the path and never hide its floor; bushes, boulders, rubble, bones and
     lone trees fill the open ground, and the feature (the dead tree in the deep wood) stands near the centre. The
     path pages, the entrance, the crossroads and its five signposts are protected and stay clear, and every tree
     passes the connectivity test, so a grove never closes the way out of a free cell.
   - **Walled garden:** the outer ring holds a dense but connected belt of oaks, pines, bushes and hay bales, the
     inner ring scatters boulders, rubble and bushes, and the roofed well stands near the centre.
   - **Village:** a cobblestone square with cottage, farmhouse, tavern, smithy, barn and chapel buildings,
     market stalls, carts, troughs, hay bales, woodpiles, lantern posts, signposts and a belt of trees.
   - **Farm:** mixed crop and ploughed fields crossed by dirt lanes, a barn and farmhouse, hay bales, troughs,
     carts, a roofed well, woodpiles and trees along the edge.
   - **River:** a winding river of `river_edges_*` tiles with sand banks, boulders, bushes and trees; the water is
     painted around protected paths and doors.
   - **Mountain:** mountain peaks along the boundary, a gravel and grass floor, cliff plateaus, boulders, rubble and
     sparse bushes.
   - **Shrine:** an outdoor chapel building with a cobbled central aisle, stone fence segments, coffins, sarcophagi
     and dead trees.
   - **Ruins:** ruined and low walls, cracked and rough floors, broken columns in rows, sarcophagi, coffins, rubble
     piles, chests, hanging chains and skulls.
   - **Traps:** a gridded central grate with raised spike traps, floor levers on the top wall, a reward chest,
     racks and storage along the sides.
   - **Alchemist:** a workbench and large table covered with potions, bottles, mortars, scales, books and scrolls,
     shelves, bookcases and cabinets along the walls, a brazier, chest and wall chains.
   - **Workshop:** a loom on one side, a spinning wheel on the other, a workbench with sacks and baskets, stocked
     shelves, barrels, crates and boxes, over a straw rug.
   - **Tavern:** a bar counter with a tankard, a goblet and bread, stools in front and barrels beside it; rows of
     long tables with chairs and stools, tankards, goblets, bread, cheese, roast, fruit, dice and chessboards over
     checkered rugs; barrels, crates, crates on end, stock shelves, empty shelves and cabinets along the walls and
     corners, sacks and baskets near the bar, a fireplace and hanging banners, over a bordered rug.
   - **Study:** carved bookcases along the top and left, a central desk with maps, scrolls, ink, hourglass, chess
     and illuminated books, carved chairs, sideboards, chests of drawers, a bust, fireplace and castle rugs.
   - **Tower:** raised central platform, stone railings, stairs at the top and bottom, stone bridges at the sides,
     columns, braziers and castle banners.
   The furniture helpers work on the real footprint, not on the bounding rectangle: beds, shelves, cupboards, beds
   and racks follow every exposed NE/NW edge, front-edge storage is skipped because a front wall would cross it,
   and wall props mount on every valid wall segment. No floor prop, pickup or mission chest is placed on a cell
   with a front wall (`wall_se`/`wall_sw`), so chests, coins and clutter stay clear of the front walls. A solid wall piece never stands in the cell next to another solid prop or to a piece of
   an adjacent wall, so sideboards, wardrobes, shelves and racks stay spread instead of piling at the corners. Each carved footprint is checked with the same breadth-first connectivity test and is
   reverted as a rectangle if any floor cell, portal foot or enemy route would be cut off.
   Small flat floor items — skulls, bones, plates, coins, scrolls, loose rubble and the other tabletop props the source
   atlas marks `blocks_movement = false` — are walkable clutter: the knight and the skeletons walk over them.
   Furniture, trees, columns, coffins, sarcophagi, statues, wardrobes, chests and every other solid prop block the
   cell; a solid prop is added only if the breadth-first search still reaches every walkable cell for the knight and,
   in a room with skeletons, every unprotected cell for them. In open rooms a skeleton can also cross protected path
   cells, while portal cells stay closed. Wall props mount only on straight, cracked, reinforced,
   ruined or low walls, or carved castle walls, never on protected cells, corners or openings. A fireplace needs a
   plain wall — base, plain, cracked or reinforced — and moves to the nearest plain wall slot when the requested
   cell is decorated. Surface props sit on
   tables, altars and workbenches, and prisons keep their barred walls and floor if a cell is rolled back.
8. **Skeletons, hearts and saved rooms.** Every non-peaceful room holds two or three skeletons, corridors hold one or
   two, and the castle and the deepest catacombs add one more up to three; the peaceful rooms — forest, deep forest,
   garden, the abbey quarter, village, farm and the Royal Chapel and Royal Chamber — hold none. When a
   room level is created for the first time, its enemies are placed on free
   room cells away from entrance, stairs, portal cells, feet and floor props; each candidate is kept only if the
   whole room stays reachable for the knight and the skeleton movement graph. Two or three hearts lie in each outdoor
   area and ordinary room, four or five in the throne hall and the deepest catacombs, and one or two in a corridor;
   hearts do not block movement and are collected only when the
   knight is not at full health. The room state (theme, size, room seed, the variant, cell, HP and alive flag of every
   skeleton and the remaining heart cells) is written to `levels.txt`; when the knight returns through a door, the room
   is rebuilt from the same descriptor and the saved skeletons and hearts are restored exactly. A saved enemy is only
   restored on a valid free cell and only if the final connectivity check still holds with it in place.
9. **The game and the levels are stored separately.** `game.txt` holds the current dungeon seed, signed depth, current
   room id, size, steps, player cell, HP, cleared dungeons, cleared-dungeon seeds, killed monsters, and the optional
   `layer=under` and `ufloor=1..3` fields of the underground catacombs floors. `levels.txt`
   holds one record per room or corridor level ever created, keyed by dungeon seed and room id (the underground floors
   use their own derived floor seed, so a floor room never collides with a surface room id). The map and the view camera are
   derived deterministically from the room descriptor and the player's cell. The probe's `connected=1` reports the
   final BFS check to every portal foot, and its `dungeon start=... exit=... reachable=1` line reports that the exit
   room is another room reachable from the start.

10. **Final start-to-exit route verification.** After the footprint and all decoration are built, a last BFS checks
    the route from the entrance (or the first portal foot) to the entrance and every door and stair foot. If a solid
    prop leaves a target unreachable, a second BFS ignores solid floor props, follows the chain to the target and
    removes only the props that block it (restoring a prison cell's barred wall and floor when needed); if any
    unreachability remains, the remaining solid props are cleared and `path_exists()` is checked again. The same
    pass keeps the enemy graph connected, so the level is completable and every portal remains reachable.
11. **Two ways to the exit and clear portal landings.** The plan is validated before it is accepted: every room and
    corridor must be reachable from the start room and the exit room must keep at least two independent routes from
    the start (no single intermediate room and no single doorway separates them); otherwise the generator takes the
    next seed and regenerates the whole map, up to 32 attempts. Each room level reserves the three cells of approach
    in front of every door and staircase as its landing: no blocking prop is placed there, no monster or townsperson
    is spawned on it, a staircase cannot land on another door's landing, and prison cells are kept out of it too.
    **A door is never covered**: no wall prop hangs on the wall of a landing cell either, so nothing stands on either
    side of a doorway or a staircase.
### The mission generator

`missions.lua` derives one mission per surface dungeon seed when `build_room` calls `missions.enter_world`; the
catacombs floors get no mission yet (`layer = 'under'` leaves `missions.current` nil). The generator runs on the
already validated `world` plan, so every room is reachable from the start:

- **Giver.** The candidate rooms are those whose role has an existing first walkable kind in `script.zones`
  (`farmer`, `gardener`, `monk`, `tavern_keeper`, `nobleman`, `merchant`) and whose room is distinct from the
  start clearing when possible. Candidates are ordered by BFS distance from `world.start` and room id; a
  deterministic hash chooses among all of them, so the giver is an existing NPC kind the room's spawn already
  guarantees and the abbey, the castle chamber and the tavern all come into play.
- **Story.** Each giver kind has its own list in `kStories` (`missions.lua`): the farmer's bell, seed and
  scarecrow, the gardener's herbs and water, the monk's chronicle, chapel bell and last page, the tavern keeper's
  hooded guest and locked room, the nobleman's vault lamp and signet ring, and the merchant's caravan and salt.
  A deterministic hash (`seed` with salt 17) picks one. A story carries `needs_item` (consume-on-give; the item
  is one of the new catalogue goods, for example `bell_hand`, `seed_pouch`, `herb_bundle`, `water_flask`,
  `candle_blessed`, `prayer_beads`, `incense_bundle`, `lamp_oil`, `salt_pouch` or `signet_ring`), the key's
  label and `item_key_*` sprite and the reward: a fixed catalogue item from the new sprites (`wheat_sheaf`,
  `salve`, `elixir`, `tonic`, `book_chronicle`, `holy_water`, `spell_scroll_light`, `silver_ingot`, `gem`,
  `crown`, `goblet`) or a coin range. The mission record keeps `story`, `title`, `needs_item`, `key_label` and
  `key_sprite`, so the probe, the drawer and the saves see the same story every time. For a story with a needed
  item, `missions.item_for_room(giver_room)` hands the item to `items.populate` so the second floor pickup of the
  giver's room is that item: the good waits where the giver stands and never hides across the dungeon.
- **Target.** A different, reachable non-corridor room of at least 30 cells is chosen from the same plan with
  another deterministic hash; if no such room exists the remaining reachable rooms are tried. The chest cannot
  block a path because it is placed as a non-blocking cell object, not a solid prop, and the key is handed out
  by the giver before any lock is involved. `target_kind` is `chest` in this slice; the field leaves room for
  the locked door target later.
- **Reward.** The story's reward is fixed (an item) or a deterministic coin range; a story without a reward
  falls back to the old hash over coins (12 to 24) and `potion`, `scroll`, `hourglass` and `jewel`. The
  `needs_item` of the story is checked in the dialogue and consumed when the key is handed over, and the mission
  record still accepts an override for a later generator step that chains one mission's reward into another.
- **Map application and saving.** `script.spawn_npcs` calls `missions.place_chest` after `items.populate`, on the
  target room only. It picks a free floor cell away from blocked or protected cells, portals, landings, existing
  props, enemies, hearts and pickups, writes `chest` in `cell_obj` and marks it in `combat.item_at` so it is
  drawn as a dynamic object and never baked into a cached ground. When the knight stands on it, `respect_tick`
  calls `missions.tick`: without the key it says the chest is locked; with the key it consumes the quest item,
  clears the object, grants the reward and marks the mission done. `missions.counts(seed)` feeds the HUD
  `Missions A/P` counter (`0/1` while offered or given, `1/1` when done, `0/0` on a floor without a mission such
  as the catacombs). `missions=` stores the state and chest cell
  per seed; a save without the line generates a fresh mission deterministically on load.

12. **Creature placement follows the terrain (design decision, still to apply to the generator).**
    - The forests hold bats and boars: the denser the trees, the more creatures the forest has.
    - Wolves belong to zones with low vegetation and few trees: the plains and the crop plots (the vegetable
      gardens).

## The drawing and the tileset

The app reads its transparent sprites from fourteen 2-bit RLE packs, built from the generated 2x sheets. Each
pack is looked for first in the app's own `res/tiles/` and, if it is not there, in `/sd/data/dungeon_o_clock/` on
the SD card: a **`creatures.tpk` shared by every zone** with the knight, the townsfolk and every monster of the
game (768 sprites, 598 478 bytes), an **`items.tpk` shared by every zone** with the 128 `item_*` objects of the
drawer and the missions (23 258 bytes), and a zone pack of tiles each: `forest.tpk` (191 400 bytes), `castle.tpk`
(194 924), `abbey.tpk` (254 017), `catacombs.tpk` (185 561), `throne.tpk` (194 800), `feast.tpk` (191 340),
`kitchen.tpk` (165 444), `barracks.tpk` (186 904), `stable.tpk` (181 775), `alchemy.tpk` (190 930), `dorm.tpk`
(182 652) and `courtyard.tpk` (191 516) — 2,9 MB of packs together against a 12,4 MB littlefs that already holds
5,9 MB of apps, so the repository carries none of them (`tools/make_dungeon_o_clock_tiles.py` writes them to
`emulator/sd/data/dungeon_o_clock/`, the card of the emulator, and the card of the board is filled from there).
Every pack is written next to a `<pack>.png` contact sheet — every sprite the pack carries, trimmed, named and drawn
black on white as the board shows it, so the tiles can be looked at without the emulator;
`tools/make_dungeon_o_clock_tiles.py --sheets-only` redraws the sheets from the packs already built, and
`--atlas-png` writes the `RLE2` atlases themselves as `<pack>-atlas.png` (ink black, paper white, the empty
part of an atlas grey, the atlases separated in red) to debug how the sprites are packed and why a crop is what
it is.
`tile_anchors.has(zone)` asks the app's `res/tiles/` and the card whether they carry a zone pack, and a room whose
theme wants a pack neither has falls back to the pack of its area, so an app or a card with only the four areas
still plays the whole dungeon.
**The tiles have their own
names**: 177 generated categories (`wall_ne`, `wall_alt_ne`, `floor_brick`, `path_ne_se`, `rug_runner`…) and the 87
furnishing props, which are their own art and appear in every zone — 264 shared tile names, plus the 77
Cistercian abbey additions in `abbey.tpk` (341 tile names there), each one a real picture in the zone pack, plus
`heart_full`, `heart_empty`, the `npc_talk` sign and the `minimap_frame` medallion (268 sprites in the eleven
other zone packs, 345 in `abbey.tpk`). There is no alias table: the room generators ask for those names directly, and a name that has no box is
logged. **Every sprite is cut to its ink**: the extractor trims each frame to the bounding box of its drawn
pixels and moves the box's anchor with the cut, so a trimmed sprite is drawn at the exact place its padded frame
was; the characters live once in `creatures.tpk` and the item objects once in `items.tpk`, and their boxes are in
`tile_anchors.lua` too. The trimmed
sprites of a pack are packed side by side in `RLE2` atlases (`build_atlases`: shelves 1 024 px wide, **an atlas
stays under 16 KiB** of RLE2 payload so the kernel walks a short sheet when it cuts a sprite out, and two names of
the same drawing share one rectangle). Each sprite's directory payload is a 24-byte `CRP2` descriptor —atlas
offset and size, the sprite's rectangle `x, y, w, h`, and up to four rectangles of sprites packed inside it to
clear— and the kernel cuts the rectangle out of the atlas at draw time (`decode_rle2_crop`); identical
descriptors share their bytes, so two names of the same drawing still share a payload offset. **An atlas is
stored compressed with LZ4** (`LZ4A`: the magic, the plain size, the width and height and an LZ4 block of the RLE2
bytes, `tools/lz4_block.py`; a compressed atlas cuts a zone pack by about a fifth and `creatures.tpk` by a tenth):
the pack keeps the compressed atlas on the card and in the preloaded memory, and the kernel unpacks it into the
scratch when a sprite is cut from it (`lib/lz4`, `decode_rle2_crop`). Each pack stays
under the 1 MiB preload ceiling the kernel gives a board with PSRAM. The room builder sets
`tile_anchors.zone` from `script.pack(theme, area, tile_anchors.has)`, and `tile_anchors.lua` (61,998 bytes)
resolves each tile name to its zone's pack path and packed width/height/anchor box, each character name to
`creatures.tpk` and its own box, and each item name to `items.tpk` and its own box. The anchors carry one list of
the 341 tile names with a row of indices per zone, one list of the 768 character names with their boxes and one
list of the 128 item names with their boxes: written out as `["name"]=number` pairs the twelve zones
took 117 855 bytes, over the 64 KB a module may carry. All sprites are two-colour (black ink on white paper,
transparent elsewhere) and each atlas is an `RLE2` image: two bits per pixel (0 transparent, 1 ink, 2 paper) with
row runs, a transparent-row token and a repeated-row token. The pack is `TPK2`: a small FNV-1a hash table and a fixed
directory of names, offsets and sizes. A path `/res/tiles/<pack>.tpk#name` or
`/sd/data/dungeon_o_clock/<pack>.tpk#name` selects a sprite; the kernel
caches decoded `/apps/` pictures in a bounded LRU (`canvas_image`, 64 entries, 1 MB, at most 64 KB an entry),
keeping `RLE2` frames at two bits a pixel, and reads the whole pack once into memory when there is room.

- **Generated tiles and zone aliases.** `tools/make_dungeon_o_clock_tiles.py` now reads the `prompt_zone_*.png`,
  `prompt_items_player.png`, `prompt_items_quest.png`, `prompt_player_knight.png`, `prompt_npc_*.png` and
  `prompt_enemy_*.png` sheets under `res/source/`, extracts every tile/prop/character/item frame to 1-bit ink and
  paper, writes the creatures, items and twelve zone packs and
  regenerates `tile_anchors.lua`. Every tile is normalized to the scale-checked box of the grid (`CAT_BOX` in
  `tools/dungeon_new_tiles.py`): floors, ground and paths are 128 x 64 diamonds, rugs 100 x 52, wall panels,
  arches, doors and barred doors 72 x 132 with the standard NE/NW/SE/SW anchors, the corner 128 x 132, fences
  72 x 70, gates 90 x 76 and railings 72 x 84, while props keep their sheet scale (never enlarged) and shrink to
  fit their old canonical box, so nothing is stretched or bloated any more. The clipped hedge pieces (`hedge_low_*`, `hedge_corner*`) are
  re-projected from their sheet edge to an isometric run 88 px tall with its base at the front of the cell
  (`HEDGE_H`, `HEDGE_SKIRT`, `hedge_perspective`) and **each piece is anchored at the middle of its run (or the bend
  of its corner), so the hedge sits centred in its tile**; `hedge_low_se`/`hedge_low_sw` follow the hedge sheet
  (SE edge and SW edge respectively). It normalizes wall, door, arch, fence,
  gate and railing edge sprites to the game's slope convention (NE/SW positive, NW/SE negative) — the wall
  materials of the eight new sheets (`plaster`, `timber`, `stone`, `cloth`, `hedge`, `balustrade`) included, since
  the signer that decides when an edge sprite is mirrored only knew the wall names of the first four sheets and maps the 16
  `path_dirt_edges_*` masks to oriented path shapes (`path_straight`, `path_t`, `path_corner`, `path_cross`,
  mirrored when needed); castle, abbey and catacombs use their full cobble diamond for every path mask. Wall-hung
  props (paintings, tapestries, banners, curtains, mirrors, shields, sconces, torches, lanterns, fireplaces, weapon
  racks, chains, manacles, skulls and cages) keep their mount side (`_ne` or `_nw`), are scaled to the wall height
  and are horizontally mirrored for the northeast wall so they sit on the wall face instead of on the floor. The
  generated arches, doors and barred doors that came drawn frontally are sheared to the wall's isometric slope and
  resized to the wall box, so an opening follows the northeast diagonal instead of standing across the wall. A
  stray fragment of the row above that bleeds into a slot is dropped when it touches the top edge of the cell
  (`clean_cell`), so a tile never carries a speck from its neighbour. The old scale-checked v3 atlases are no
  longer used by the running game.
- **The knight, the monsters and the townsfolk** come from the generated 1-bit sheets: the player knight from
  `prompt_player_knight.png`, the zone monsters from `prompt_enemy_*.png`, and the neutral cast from
  `prompt_npc_*.png`. Every one of the sixteen names carries its idle pose and two walk frames in the four grid
  directions (`npc_<name>_idle_<dir>_0`, `npc_<name>_walk_<dir>_0/1`), because the routines of the hours walk
  them. All monsters and the knight carry the four grid directions (`se`, `sw`, `ne`,
  `nw`) and their attack, hit and death frames. Character sprites use a 240 x 180 box with the cell anchor at
  `(120, 128)`.
- **Only the current section is drawn.** Floors and rugs of the current room and the doorway threshold cells are
  cached as the ground. Static layers and characters are merged on every draw in isometric order `(depth, world x descending,
  layer)` — the scene is painted from top to bottom and, inside a row, from right to left—, where **the depth of a sprite is the front of its footprint and not the origin of its cell**: the cell rows
  step 32 px in screen y, so every sprite adds `h - ay` of its own box (its bottom), a wall sheet and the prop hung on
  it take the middle of the cell side they lie along (16 px above the cell origin on a back edge, 16 px below on a
  front one), a prop lying on another takes the footprint of that one and a character takes its feet line
  (6 px: the ink of every frame ends at row 134, and the 46 rows below it are empty, so the bottom of the 180-row
  box would put a character 1.4 cells ahead of where it stands and the props of the front cell would be painted
  under it). The cottage (`building`) takes the 2:1 footprint of its own width (`w // 4`) and not the 128 px depth
  of the old 552-wide box. Sorted by the cell alone a sarcophagus (160 px wide, 1.25 cells) or a four-poster bed
  was cut by the NE wall of the next cell, which is behind it; with the footprint in the key the wide prop is
  painted after that wall. All walls, wall props, floor props and surface props are drawn in a first depth pass, then pickups, then
  the characters with the non-portal static layers in a second depth pass so a wall, column or table in front of a
  character occludes it while one behind does not; front walls have a rank above the characters so they also occlude a
  character standing behind an interior cut. Portal cells keep the door frame or staircase in the first pass under
  every character, so a doorway never hides a character standing on its foot or crossing it, including arrival from a
  bottom or right door. **A corpse lies on the floor**: every dead character is painted in a first merge pass of
  its own, before pickups and before every living character, and each pass keeps the depth order against the
  statics (a prop or wall in front of the corpse still covers it). A monster that fell in front of the knight
  therefore never covers him, and a living monster in front of him still does. Cells outside the current section are never
  handed to `cv:image`, and a doorway threshold only draws its door frame. Sprite bounds are the tight frame and
  its anchor, culled against the map window and, on a partial redraw, against the dirty rectangle.
- **The knight drawn over the front walls.** The cached scene already holds the floors, rugs and statics of the
  room in depth order, front walls included. The depth merge paints each character at its place and then redraws
  over it the statics that sort after that character and overlap its own picture box, so a front wall occludes a
  character behind it; when one static is redrawn, every later static that overlaps it is redrawn too, so a table
  in front of a character never comes back over a wall that covered it in the cached scene. For the knight that
  merge skips the **SE/SW front walls that would hide him** (`bites`): he counts as behind
  a front wall when the wall touches his 104 px box and **the key of the drawing puts it after him** (the same
  `wy + dy`, `wx`, rank the sort uses, against his `wy + 6` at the position he is painted). Those walls stay in
  the cached scene under him and he is painted over them; no disc, no wall bite and no floor redraw is painted,
  so nothing outside his own sprite box is touched and a wall is never left eaten when he walks away. The cell
  order is not that key: with it the wall of the cell the knight is walking to counted as in front of him in the
  middle of his step. **A door, an arch, a gate and a staircase mark are never skipped** (`open` names and the
  statics of a portal cell are not `wall`), and a static of a portal cell is drawn under every character because
  it is never merged. This is visual only: collision, paths, portals and blocked cells are untouched. **The dirty
  box of a sprite is the real picture box of its sprite in the pack** (`tile_anchors.box`, anchored at its feet
  and grown by the silhouette thickness), united with the box of the pose it had before: the union of the old
  and the new walk poses of a step, the two fighters' old and new poses of a strike, the walk frames and idle
  pose of an enemy's turn and the 84 x 84 talk bubble of a speaking NPC; a collected heart adds its 45 x 45 box.
- **Cached scene of the view.** Each room and camera caches its **whole still scene** —floors, rugs and the
  statics (walls, wall props, props, doors, thresholds and staircases) in depth order— in a session block named
  `t<room>_<camx>_<camy>` (camera in four biased hex digits) with a 16-byte header — the magic and the camera the
  block was taken at, packed as two 32-bit numbers — and one bit per pixel (ink 0 and paper 15 only; 66 × 402 =
  26 532 B on the 524 × 402 window), at most twelve views (about 318 KB). The floor pickups are not in the block:
  `combat.draw` paints them over it in depth order, so collecting one never leaves a ghost in a cached scene. A later look at the same room and camera —the map page
  closing, combat starting, a camera turned back— reuses the scene with one `canvas:blit` of the dirty rectangle.
  Over the blitted scene `combat.draw` paints only the moving things: the characters, the pickups, the fight disc
  and the statics in front of a character that overlap it. The view is registered in the
  small `cache` session with a signature of the tile version (24), dungeon seed, view size and silhouette
  thickness (`thick=%d`); a new dungeon, a resize or a silhouette change destroys the registered blocks and
  writes a new signature, while entering another room keeps the blocks of the same dungeon up to the twelve-view LRU.
  Blocks use `alive()` and are re-requested when the allocator gives them back; without room for a block the app
  still draws the view directly, and if a cached `canvas:blit` fails for want of memory the whole scene is redrawn
  from the sprites directly so it is never left stale. A cache hit skips the `Loading...` panel and goes
  straight to the single `du` present; a camera move never shows the panel, and the first look at another room
  builds it and shows the panel while the scene is composed.
- **Minimal canvas and glass changes.** Inside the current view a move only invalidates the union of the old and new
  sprite picture boxes of the characters, expanded when the fight disc appears, moves or goes away by its box and the
  sprite boxes of the floor props it hides, and
  `draw_map` blits only that rectangle from the cached scene and redraws only the characters, pickups, the fight
  disc and the statics that go over a character (with the same depth order and the same front-wall filter for the
  knight). The
  circular war map changes with the player cell and the enemies, so its box is painted with the same `du` present
  as the knight's when it changes. Crossing a door, a stair or a camera move blits the cached scene once and
  invalidates the map canvas. **The
  view is two inks and the app asks for one refresh quality and one only: `du`**, the two-level fast pass — the
  intermediate frames of the walk, the frames a camera moves in, a room change, a new dungeon, the transient
  `Loading...` panel, the status, counter, heart, hint and minimap updates at the end of a turn and the dialog
  card's own present. There is no `gld16`, `gc16`, `gl16` or `a2` anywhere in the app and no clean pass over the
  walked rectangle: when the turn ends the tiles the knight crossed are already on the glass from the frame that
  drew them (`paint_partial` blits the cached scene and redraws the characters and the statics that go over them),
  so a second pass over the union of the steps was paying twice for a rectangle that had not changed. Combat
  animations run as a non-blocking state machine and use fewer frames per action; the texts and the minimap are
  flushed by the `du` present of the turn's end (`combat.start_clean`) and only when one of them really changed.
  The game view (524 x 500 of a 540 x 960 glass, 50 %) never reaches the seven eighths at which the kernel turns
  a `du` into a `gc16` (`washed_by_size`, docs/50), so every paint of the view during play goes up in the fast
  two-level mode. The only whole-page passes are the page's own (the boot, a resize, closing the full map view)
  and the system's wash of the slot the New game card leaves, which covers the card's box and not the view
  (`request_release`). The first touch after building the page flushes the pending page damage in its own present
  before moving only when there is damage to flush.

**The launcher icon is a drawing of its own**: `res/source/icon.png` (1254 x 1254, the great helm and the mace in a
bevelled frame), which `tools/make_dungeon_o_clock_art.py` cuts to the frame —the black cloth around it is not the
icon, so the four corners come out as paper— and reduces to the 448 x 448 master `res/icon-source.png`, and
`tools/make_icon.py` turns that master into the 94 x 94 `res/icon.png` the manifest names.

**The splash fills the glass**: `res/splash.png` is 540 x 960, the whole panel, and it is the town of the game drawn
with its own tiles and its own people: the castle of the castle pack —the curtain wall, the gate with its portcullis,
the banners, the torches and the court with the armour rack, the armour stand and the training dummy—,
the soldiers in formation in the court, the square with its fountain and its market, the tavern and its keeper, the open dining hall
of the feast pack with its long tables and benches, the meadow with the flock and the two horses, and the knight in
the middle with the folk of the village around him. The name is the drawing `res/source/Dungeon'o'clock title.png`
over the wood —its own white rim is what makes it read there—, and the picture is painted in the sixteen greys of
the panel: the ground is a light wash, the things on it are ink, the ink is black, the shadows are a soft grey, and
the foot of the picture clears into the paper where the system writes its version. Everything that has a size of its
own against a person is scaled to it —the cottage is 1.6 times the sprite of the pack, whose door is forty pixels,
and the horse 1.3— and every figure carries a white silhouette of one pixel so it reads over the cobbles. The
manifest names `res/splash.png` as the picture of the start.

## The state session and the game data

The page has the status, counter and hint labels, the hearts canvas, the map canvas, the minimap canvas, the
drawer item grid, the hour sign, and the Settings button, so `sys.session('state', 1024)` keeps the layout
version `v14` and the page (`game`, `map` or `settings`), which brings the full-map view or the settings view back
after a deep sleep. The current game lives in `/data/dungeon_o_clock/game.txt` (format `dungeon_o_clock 15`; the
format follows the world plan, and format 15 marks the fixed tavern and its door on the clearing):

```
dungeon_o_clock 15
depth=1
steps=0
seed=7
room=12
player=4,6
size=6x6
hp=6
hurt=0
cleared=0
kills=0
cleared_seeds=
```

The item lines are `difficulty=...`, `coins=`, `bag=`, `collected=`, `shops=`, optional `dropped=`, and the
optional mission line `missions=<seed>:<offered|given|done>:<r>,<c>;...`. The `<r>,<c>` pair is the placed chest
cell in the target room, or `0,0` before placement or after it is opened. The line carries every mission the run
knows, both the ones already entered and the ones loaded and still waiting to be entered, so saving under the
catacombs keeps the surface missions; it is absent only from old saves, and the loader then generates the surface
mission when the room is built. A mission key in `bag=` is a registered dynamic item id such as `missionkey71` and is loaded
after `missions.enter_world` registers it.

`room` is the local room level id inside the current dungeon plan; `size` is the width x height of the single room
map window, including a doorway threshold row or column when present. The loader rebuilds the room from the plan and
its saved level record, checks that the saved level record exists and matches the plan's room (width, height, theme
and room seed), checks the saved size and player cell, and falls back to a new game when they do not match.
`hp` and the partial damage `hurt` are restored from the save. `cleared_seeds` lists the seeds of dungeons already
cleared so going up and down the same staircase does not count the same dungeon twice.

The created room and corridor levels live in `/data/dungeon_o_clock/levels.txt` (format `dungeon_o_clock_levels 12`);
each line is one room level:

```
dungeon_o_clock_levels 12
7|12|forest|13|11|1025555898||5,7|cff1cff1fff1fff1fff1fff1fff1fff1fff1ff70ff70
7|2|corridor|6|6|123456789|npc_skeleton_unarmed,2,3,2,1;npc_skeleton_sword,4,4,3,0|3,5|f3f3f3f3f3f3
```

The fields are dungeon seed, room id, theme, interior width, interior height, room seed, a semicolon-separated list of
enemy snapshots (`variant,row,col,hp,alive,visible,want_talk,friends,enemies,slain` — the last four optional, a
record written before them reads as visible, no talk, default relations and not slain), a semicolon-separated list
of the remaining hearts (`row,col`) and the
room shape mask of one hexadecimal digit per four floor cells per row (bit 0 of each nibble is the leftmost column
of that group); an optional semicolon-separated suffix lists the solid walls inside the room as `row,col,nibble`
(1 NE, 2 NW, 4 SE, 8 SW), and a final `;s<kind>,<u>,<v>` token in the shape field records the staircase position
inside the room (kind `up` or `down`, and its horizontal and vertical fractions) so the minimap keeps the staircase
mark after reopening the app. A
room record is created the first time the room is entered and is updated whenever the game is saved, so a later visit
through the same door restores the same layout and the saved enemy positions, health and hearts. Visited seeds and
their room records, together with `cleared_seeds`, are kept for the whole run and are cleared only when New game starts.
The pair is committed as one transaction: the new files are staged as `levels.txt.next` and `game.txt.next`, a
`save.commit` marker is written, and the staged files are renamed into place; on boot a present marker finishes the
pending renames and, if a rename cannot finish, the marker and the staged files are dropped so the previous save is
kept and a later save cannot replay them, while a missing marker discards stale staged files. This also covers the
SD card, whose rename replaces a target by removing it first.

The camera is not saved: it is computed from the player's current room and cell when the app opens, when the room
changes and on every step. The path itself is not saved either, and **the disk is not written after every walk**: a save is three
writes (`levels.txt.next`, `game.txt.next`, the `save.commit` marker) and two renames, and doing it after each tap
was a handful of filesystem operations over the game —the `[D][FS] write 505 B / 127 B / 2 B` of the log— for a
state that the next tap overwrites. The game is saved when a door or a staircase is used (the `Loading...` of the
next room, the moment it is already drawing), on death, when New game starts, when the fresh dungeon is built and
on pause, save or close, which is where a walk in progress is caught. The cache index is written on pause or close rather than on every new
view, and the block it lives in is asked for again whenever the memory has given it back. The view block is asked again after
the ground is drawn when a relief took it mid-capture, so the captured view is not lost, and a view block that the index does
not list has its old session file destroyed before it is asked, so a stale ground of another dungeon is never restored; a
restored hit is registered in the index. A new game captures the ground of the fresh dungeon before it invalidates the map canvas,
which is the order `show_map` also uses. A quiet return composes the page and uses `ui.forget_damage()` instead of presenting it again: the kernel draws the page before it drops the damage, so the buffer holds the hour sign and the keys the next box composes against, and what is already on the glass stays. The tile cache
lives in the `cache` session and the `t<room>_<camx>_<camy>` view blocks and is left on the card when the app closes; a
new dungeon, a resize or a silhouette change empties it, destroying every view block and not only the ones the index
lists.

## The dialogues and the story places

Every word the people say lives in plain text in `apps/dungeon_o_clock/res/dialogues.txt`, beside the app's
resources (it is also looked for in `/sd/data/dungeon_o_clock/dialogues.txt` on the card). The format is the one of
the Card Kingdom text cards: one thing per line, `keyword rest of the line`, a `#` starts a comment and blank lines
are ignored; blocks end with `end`.

```
place field
    label  The field
    themes forest forest_deep garden farm abbey_garden castle_garden
    find   hay_bale stump floor_crops floor_plowed well_roofed
end

speaker farmer
    title Farmer
    say   The market opens at Terce.
    entry furrows
        hours 2 5
        theme farm garden abbey_garden castle_garden
        place field
        text  The furrows were disturbed before dawn.
        option Follow tracks -> tracks
        option Ask the seed -> seed
        option Farewell -> end
    end
    node tracks
        text  Small prints circle the old scarecrow post.
        option Ask the prints -> prints
        option Farewell -> end
    end
end
```

- **`place <id>`**: a story location the room generator puts in every room whose theme is listed. `find` lists the
  name pieces of props or floors the layout already raises; the generator picks a free floor cell next to the first
  landmark it finds, or the free cell nearest the room centre when the theme has none, and records it in
  `room_areas.places` (the probe prints `story <id> <r>,<c>`). `area <key>` is an optional fallback to an area the
  layout marked (`pen`, `field`, `table`, etc.); `label` is the authoring name of the place. No new tileset weight
  is added.
- **`speaker <kind>`**: one of the twelve speaking neutral kinds (`farmer`, `farmwoman`, `blacksmith`, `merchant`,
  `carpenter`, `tavern_keeper`, `monk`, `nobleman`, `gardener`, `town_guard`, `castle_knight`, `prisoner`). The
  four animals (`horse`, `sheep`, `dog` and `cat`) are silent and are not speakers. `title` is the name of the
  dialogue panel and `say` the fallback line when no entry holds.
- **`entry <id>`**: one opening of the conversation, picked in declaration order on the first `hours`, `theme` and
  `place` that match the current hour, room and generated story place. An entry without `hours` is open at every
  hour; an entry with `place` is open only when the map generator produced that place in the room. A speaker whose
  entries all fail is silent in that hour: no bubble and no dialogue. `text` is the line of the speaker and each
  `option <label> -> <node|end>` is one of its keys; `end` closes the dialogue with the `Farewell` name of the key.
- **`node <id>`**: a reply tree of the speaker, with its `text` and its own options, reachable from an entry or
  from another node; a node can have several options and follow-ups (`tracks` -> `prints` -> `wood`), and a node
  without options gets a `Farewell` key. The panel measures the whole tree once when opening and lays out one
  83 px key per option of the widest node.
- **The routines and the talk windows.** The hours of the entries are staggered across kinds (the farmer has the
  market at Terce and None, the guard keeps Vespers, the smith moves between the forge and the village, and the
  animals never speak), and the schedules of the smith, merchant, carpenter, tavern keeper and
  nobleman alternate `stand` and `wander` so not every townsperson is at the same place at the same hour. When
  several people of the same kind share a room (for example the monks of the abbey), `script.hour` keeps a single
  bubble for the whole kind in that hour, choosing the one whose cell falls on the hour; the others stay silent
  until their turn.
- **The shopkeepers.** `merchant`, `blacksmith` and `tavern_keeper` are still the three kinds of `items.lua`; an
  idle awake shopkeeper wears the `$` trade bubble even at hours without a dialogue entry, and the social panel
  appends the `Buy` and `Sell` keys to their root tree before the last `Farewell` key, so a shopkeeper root keeps
  two talk options and `Farewell` and becomes five keys with the shop, or the fallback `say` line with `Buy`,
  `Sell` and `Farewell` when the hour has no entry. Both shop keys close the dialogue and open the Drawer trade
  page for that shopkeeper; closing that panel leaves the `$` bubble in place while the shopkeeper stays idle and
  awake. Their extra story entries use the same two-plus-`Farewell` shape.
- **The mission option.** When the active mission belongs to the speaker's room and kind, `script.social.open`
  inserts the mission option returned by `missions.option` before the trailing `Farewell` and before the shop
  keys, measures its reply node with the rest of the tree, and `script.social.tick` calls `missions.give` when
  the option carries `mission_give`. The dialogue stays open on the reply; `Farewell` closes it. The option is
  not written in `res/dialogues.txt`: it is derived from the current mission so the file stays static and the
  old spoken entries keep their hours, branches and places.

## The probe

`run dungeon_o_clock "probe seed=7"` prints the view geometry, the current single-room level, the plan's door and
interior-garden counts (`network doors=... rich=... gardens=...`), the plan validation
(`plan check all=1 two_ways=1 attempts=...`: every level reachable, at least two independent routes from the start
room to the exit, and the attempt that produced the plan), the number of cells cut from the rectangular footprint,
the grid (`.` walkable floor, `o` blocked floor, `E` entrance, `D` door portal, `U` up staircase, `X` down staircase,
`_` no cell), every portal with its foot and destination, the portal-landing check (`landing blocked=0`: no solid
prop stands in front of a door or staircase and no wall prop beside one), the cache counters, combat and the state
with the camera, HP, counters and current room:

```
[dungeon_o_clock] view x=8 y=168 w=524 h=600 cam=... step=64,32 anchor=64,128
[dungeon_o_clock] dungeon start=12 exit=5 reachable=1
[dungeon_o_clock] plan check all=1 two_ways=1 attempts=1
[dungeon_o_clock] plan rooms=31 corridors=6 start_size=15x12 exit_size=10x11
[dungeon_o_clock] network doors=84 rich=20 gardens=5
[dungeon_o_clock] forest path=... castle=...
[dungeon_o_clock] level depth=1 seed=7 room=12 theme=forest cols=15 rows=12 floor=... visible=... connected=1
[dungeon_o_clock] shape carved=...
[dungeon_o_clock] grid ...
[dungeon_o_clock] portal door 1,3 foot=2,3 to=13
[dungeon_o_clock] portal door 4,5 foot=4,4 to=11
[dungeon_o_clock] landing blocked=0
[dungeon_o_clock] cache hit=0 miss=1
[dungeon_o_clock] combat hp=6 enemies=... hearts=1 mask=0
[dungeon_o_clock] state depth=1 steps=0 player=... seed=7 cam=... hp=6 cleared=0 kills=0 room=12 days=1 layer=surface ufloor=0 dir=se
```

A view change that shows the loading panel (a cache miss) prints `[dungeon_o_clock] loading`. The state line is printed
again when a walk finishes and after changing room or dungeon; `dir=` is the facing of the knight. The `mask=` field
of the combat line says whether the last draw painted the visibility mask of the knight (1) or not (0). On a surface
level with an active mission the probe also prints `[dungeon_o_clock] mission seed=<seed> giver=<room>/<kind>
target=<room>/<kind> state=<offered|given|done> chest=<r>,<c> reward=<kind>:<id-or-amount>`; the chest cell is
`0,0` until the target room is built or after the chest has been opened.

## Files

- `dungeon_o_clock.lua`: the section camera, section-only drawing, finger handling, room building and persistence;
  the room builder selects the current zone pack.
- **The three generators.** A room is made in three steps, and each one is a file:
  - `dungeon_gen.lua` — **the dungeon generator**: the four named zones of the 5 x 5 plan, the specific and
    secondary room placements with their shape rules, the fill slots from the theme pool, and the door and
    corridor network — `make_world(seed)` — and the underground catacombs labyrinth generator
    `make_catacombs(seed, difficulty)` with its derived floor seeds `under_seed(seed, floor)` and
    `catacomb_floors = 3`; both take the difficulty profile to scale the room sizes.
  - `room_gen.lua` — **the room generator**: the per-theme coherent room layouts and the shared placement,
    wall-dressing, rug and prison-cell helpers, and the decoration of the room (`decorate`), with its parts
    `roles.lua` (the palettes: floors, walls, rugs and wall props of every theme, all named with the real tiles),
    `layouts_extra.lua` (the abbey cloister, library, village, farm, river, mountain, shrine, ruins, traps,
    alchemist, workshop, tavern, study, tower, forge and castle-treasury layouts) and `grid.lua` (the dirt path of a door link, the
    knight's shortest-path search, the room connectivity check `connected` and the camera of a cell `cam_for`).
  - `script.lua` — **the gionista**: who is in the room and what each one does. The zone monster pools and their
    stats, how many monsters a room wants (`enemy_wanted`, scaled by the difficulty), the deterministic patrol routes, the placement of the
    hostile monsters and of the neutral townsfolk and underground prisoners (`populate`, `spawn_npcs`, which also
    calls `missions.place_chest`), the friends and enemies lists of every
    character (`set_relations`, `apply_relations`, `is_friend`, `is_enemy`), the attack reaction (`is_armed`,
    `is_attackable`, `attacked`: the unarmed flee and the armed or monsters answer), the peaceful roles and the cast
    of every theme, the mission talker check in `talks_at`, the chest opening tick in `respect_tick`, the mission
    option in the social panel, and **the script of the eight hours of the office** — the schedule of every kind, the theme-aware
    monk hours (`monk_hours`), the task it gives (walk to the field, yard, altar, table, shelf, hearth, wash or
    bed, patrol, wander, sleep), the cell of a marked area it picks for each person, the sign of the one who has
    something to say, and the step of each task; and **the social panel and the signposts** (`script.social`): the
    five crossroads signs and their positions, the title and text of every sign and of the twelve speaking
    neutral townsperson kinds (the prisoner included; the four animals never speak), the wrapped bordered panel
    drawn at the bottom left beside the minimap, and its open and close transitions (the next tap ends the interaction).
  - `missions.lua` — **the mission generator and state**: the deterministic surface mission and its story
    derived from the current world plan (giver room and kind, story id and title, `needs_item`, target chest
    room, key id, key label and `item_key_*` sprite, coins or item reward), the quest key registration in
    `items.lua`, the chest placement on a free cell of the target room, the dialogue option and `give` (with
    the story lines and the item handed over), the chest-opening `tick`, the completed/possible mission count
    for the HUD, and the optional `missions=` save line; loaded with `require('missions')` by the script, room
    and entry modules.
- `enemy.lua`: **the room's AI**: the line-of-sight checks, the breadth-first step towards the knight, the record of
  a character (pack, unpack, the visible and want_talk flags, and the friends and enemies lists), and the speech
  bubbles over the people who want to talk and over the signposts of the crossroads, including the `$` symbol of an
  idle shopkeeper, `i` of a signpost and `:-(` of respect.
- `dialogue.lua`: **the dialogue file and the story places**: the parser of `res/dialogues.txt` (`place`, `speaker`,
  `entry` and `node` blocks, comments), the `title`, `say`, `talks_at` and `root` lookups that pick an entry by hour,
  room theme and generated place, and `place_room` that turns the theme's places into free floor cells of the room
  and records them in `room_areas.places`.
- `res/dialogues.txt`: the text of every speaker, the talk hours, the story branches and the story place definitions;
  editable on the card or in the repository without touching a line of Lua.
- `probe.lua`: the probe log of a level — the lines the tests read about the world, the view, the room, the
  portals, the cache and the grid — and the `perf` line of the probe mode (counts and milliseconds of the base
  draw, the blits, `combat.draw`, the minimap, the saves, the loading and map presents, the presents and waits,
  the `canvas:image` calls, the walk steps and the turns, plus `mapbytes`, blocks and session bytes) and the
  `mission` line of the active surface mission — loaded with `require('probe')` so the entry file keeps a margin
  under `kSourceCap` (7,378 bytes here; the entry file is 97,739 bytes, a 563-byte margin under the
  98,302-byte ceiling), and `page.lua` (1,423 bytes) is the cover of the hole the social panel leaves.
- `page.lua`: the cover of a hole an overlay leaves on the page — paints paper over the old box of the social
  panel and invalidates every widget that overlaps it (the map canvas through `mark_partial`), all in `du`.
- `battle.lua`: the combat queue of the turn — the group walk of the enemies in `kWalk.paints` paints, the
  two-paint strike of `combat.strike`, the clean of the turn and the queue runner — installed on the `combat`
  table once at boot with the state and helpers it needs (`require('battle').install`).
- `roles.lua`: the theme palettes, wall and rug lists and wall-name selector, loaded with `require('roles')` so the
  entry file stays under the source ceiling; its name-group lists carry the castle wall edges, wall props and
  rugs used by the per-theme layouts.
- `tile_anchors.lua`: generated by `tools/make_dungeon_o_clock_tiles.py`; maps each logical tile name to the
  current zone's generated anchor box and pack path, each character name to the shared `creatures.tpk` and its
  own anchor box, and each item name to the shared `items.tpk` and its own anchor box — loaded with
  `require('tile_anchors')`; the room builder sets its `zone`.
- `sprites.lua`: the hand-written entity registry (`sprites.entity`), the silhouette-aware `sprites.draw` wrapper,
  the picture-box helper (`sprites.sprite_box`, `sprites.pad_box`) and the clip checker
  (`sprites.clip_touches`) used by characters, important objects, partial repaints and static culling.
- `minimap.lua`: the two-colour circular minimap, the hour sign and the full-page map view, loaded with
  `require('minimap')`; builds
  the contiguous proportional floorplan from the 5 x 5 room grid, draws the visited rooms from their saved irregular
  cell shapes, corridor connectors, door openings, stair marks, current-room hostile monsters (solid discs), neutral
  townsfolk (empty rings) and the **x** of every monster the knight has killed,
  clips the minimap inside its
  ring and the full view inside the page area with the prominent knight target mark, and builds the map-view system
  back key and the full map page.
- `settings.lua`: the gear key, the four slot canvases of the game-page drawer and their `Use`/`Drop` menu (a
  quest item with neither action opens no menu), the full-page settings view with its back
  key and title, the New game button and its confirmation card, the entity-silhouette slider, the difficulty
  selector with its system picker, and the Drawer trade page with the two coin entries, the two icon grids, the
  balancing status line, the Trade key and the back key — the thickness and difficulty live in
  `/cfg/dungeon_o_clock.txt`; loaded with `require('settings')` so the entry file keeps its margin under
  `kSourceCap`.
- `difficulty.lua`: the five difficulty profiles (`debug`, `easy`, `normal`, `hard`, `insane`), the current and
  plan difficulty values, and the helpers used by the generators and the hearts of a room.
- `items.lua`: the coin purse, the four-slot drawer, the typed item catalogue with prices and effects (`use` and
  `drop`), the dynamic registered items (`register`, `give`, `take`, `count`, `add_coins`, `space` and
  `droppable` for the quest keys), the deterministic floor pickups and persisted dropped items,
  the persisted `coins=`, `bag=`, `collected=`, `shops=` and `dropped=` lines, the change hook and sprite accessor, the
  `trade_quote` and `trade` two-sided exchanges with the shopkeeper purses, and the legacy Buy/Sell menu helpers of
  the three shopkeeper kinds (`merchant`, `blacksmith`, `tavern_keeper`); loaded with `require('items')` by the
  room, script, missions, settings and entry modules.
- `manifest.json`: the page and the two boards with a glass and touch (`m5stack-paper`, `lilygo-t5s3-epaper-pro`).
- **No `res/tiles/` in the repository**: the fourteen `TPK2` packs are looked for first in the app's own
  `res/tiles/` and then in `/sd/data/dungeon_o_clock/`: `creatures` (768 `CRP2` sprites cut in their `RLE2`
  atlases), `items` (128 `CRP2` sprites of the two item sheets) and the zone packs (`forest`, `castle`, `abbey`, `catacombs`, `throne`, `feast`, `kitchen`, `barracks`,
  `stable`, `alchemy`, `dorm`, `courtyard` — 268 each, and 345 in `abbey`), built by `tools/make_dungeon_o_clock_tiles.py`. `creatures` holds 36 generated knight frames under the old `knight_*`
  names (the idle and the three walk poses of the four sides), 252 NPC frames (idle and two walk poses in the
  four sides of the eighteen names, plus the six-row monk sheets with pray, sit and sleep) and 480 monster
  frames (the 32 frames of each of the twelve monsters and the three skeletons). Every zone pack holds 264 tile
  names (the 177 generated categories of the zone and the 87 furnishing props), `abbey` holds 72 more (the 64
  Cistercian additions, the eight replacement arcade bays and the eight empty beds and chairs, one slot shared with a category) plus `heart_full`,
  `heart_empty`, the `npc_talk` sign and the `minimap_frame` medallion.
- `res/source/`: the prompts and generated PNG sheets of the player (`prompt_player_knight.md`/`.png`), the 15
  NPCs (`prompt_npc_*.md`/`.png`, including the underground `prompt_npc_prisoner.md`/`.png`), the 12 monsters plus
  the 3 skeletons (`prompt_enemy_*.md`/`.png`) and the twelve
  zones (`prompt_zone_forest.md`/`.png`, `castle`, `abbey`, `catacombs` and the eight new ones: `throne` (royal
  throne hall), `feast` (great dining hall), `kitchen` (kitchen and bakehouse), `barracks` (barracks and guard
  room), `stable` (stable and paddock), `alchemy` (alchemist laboratory), `dorm` (dormitory and bedchamber) and
  `courtyard` (interior courtyard with a fountain)); each prompt asks for one transparent PNG sheet and gives the
  exact cell or slot position of every tile. The 64 slot names of every zone are in
  `tools/dungeon_new_tiles.py` (`SLOT_ROWS`) and its palette (`PAL`) tells which slot answers a category the sheet
  has none of its own for (`throne` hangs a `banner` where the game asks for `chains`, `courtyard` puts a `trellis`
  where it asks for a `shelf`). A supplementary prompt, `res/source/prompt_zone_abbey_cloister.md`, lists 64
  additional plain Cistercian abbey and cloister tiles (full-height open arcade bays, plain/bench/lancet/armarium/lavatorium
  walls, cloister floors and tomb slabs, garth props and church furnishings) for richer abbey scenes. Its
  small companion prompt, `res/source/prompt_arcade_abbey.md`, lists eight replacement seamless full-height
  arcade bays of 72 x 132 px (and two 128 x 132 px corners) with wide openings and no visible panel edges; the
  layout uses those bays around the garth and leaves an open bay at the middle of each side. Its
  companion prompt, `res/source/prompt_furnish_abbey.md`, lists eight empty Cistercian abbey bed and chair
  tiles (four bed head directions and four chair facings) without any monk. The monk prompts
  (`prompt_npc_monk.md`, `prompt_npc_monk_fat.md`, `prompt_npc_monk_old.md`) ask for six rows — idle, two
  walk poses, pray, sit and sleep — with the sit and sleep cells carrying only the monk so they can be drawn
  over those furniture tiles. All fourteen packs are built today.
- `res/source/prompt_shared.md`/`.png`: **the shared props sheet** — the 64 pieces every zone sheet would
  otherwise draw again (doors, arches, gates, stairs, platform, railings, fences, columns, lights, trees, wells,
  fountain, and the barrel, crate, chest, sack, basket, bucket, urn and rubble of every room). Where its PNG exists
  its art **wins in every pack**: `build()` of `tools/dungeon_new_tiles.py` replaces the zone's own drawing of the
  same slot (and the forest's differently-named trees and stones through `SHARED_ALIAS`). The scale-checked v3 atlases kept in git are left off the
  disk by `tools/make_disk.py` and are no longer read by the game.
- `res/source/prompt_furnish_table.md`/`.png` and `res/source/prompt_furnish_room.md`/`.png`: the two furnishing
  sheets, wired in `tools/dungeon_new_tiles.py` (`FURNISH_SLOTS`). The table sheet holds the 64 table-top and study
  props (the `castle_table_*` food, plates, cutlery, goblets, candle sticks, vases, jugs, basins and boxes, plus
  `book_open_ne_sw`, `books_stack`, `scroll_rolled`, `inkwell_quill`, `hourglass_wood`, `dice_pair`,
  `map_unrolled_nw_se`, `tankard_wood`, `keys_ring`, `chessboard`, `goblet_ornate` and `castle_floor_basin`); the
  room sheet holds the 64 pieces of furniture the zone sheets had no slot for (bookcases, shelves, cupboards,
  wardrobes, sideboards, beds, the altar, the lectern and the kneelers of the chapel, the sarcophagus, the statues
  on their plinths, the anvil, the bellows, the forge, the workbench, the grindstone, the training dummy and the
  urns, potions and scales of the store rooms). Both sheets are shared by the twelve zones, so every one of those
  names is its own category with its own art and its own box, and its anchor is the centre of a 2:1 footprint as
  wide as the sprite (`furnish_box`): `ay = h - w / 4`. The sheet draws every prop at about the same cell size,
  so the extractor cuts the ink and scales it to the width and height its prompt asked for (a goblet 14 x 22, the
  four-poster bed 132 x 140). The dorm `table` category uses its own 56 x 56 small-table box (`CAT_BOX_BY_ZONE`)
  instead of the shared 84 x 84 long-table box; the bedside tables carry one centered surface item at the
  small-table lift. The feast `chair` (`CATEGORY_PERSPECTIVE`) was also drawn off the 2:1 axes, so
  `tile_perspective` warps it before trimming and the anchor box follows its narrower width. The feast `table`
  takes the plain `trestle` slot at 84 x 91 (`CAT_BOX_BY_ZONE`) instead of the table art that came with a roast
  and a jug baked in; `CATEGORY_FLIP` mirrors it to run along the room's bank rows and `CATEGORY_WARP` warps its
  shallow top edges to the 2:1 axes. It sits at 84 x 88 with its surface lift at 49 px. The directional
  `chair_abbey_facing_*` sprites are warped to the 2:1 axes and scaled to the 48 px chair footprint (48 x 68
  front-facing after ink trim, 48 x 70 box, and 48 x 46 back-facing, since the near backrest hides the footprint
  depth) and packed into `feast`
  so the Great Hall and dining-hall chairs on both sides face the tables. The castle cabinet row (`FURNISH_WARDROBES`:
  the carved bookcases, display cabinets,
  armoires, wardrobes, gothic wardrobe, chests of drawers, linen cupboards and sideboards) came out at a shallow
  ~3:1 projection with uneven top and base slopes. `furnish_perspective` measures each sprite's boundary slopes
  with a small Hough-like search, then applies a per-sprite affine scale and shear that puts its horizontal edges
  back on the 2:1 room axes while preserving its height and vertical sides; if a slope is outside the safe range
  it falls back to a 0.72 horizontal squeeze. Each anchor box follows the transformed width and height. Some of
  those sprites came drawn with the front on the opposite face, so `FURNISH_FLIP` mirrors the wardrobe, gothic
  wardrobe, chest of drawers, sideboard and four carved bookcases to the face their `_facing_*` name asks for
  after the perspective transform. The furnishing sheet draws the sarcophagus along NW-SE, so the extractor mirrors
  `sarcophagus_effigy_ne_sw` to the NE-SW diagonal its name and the tomb rows expect. The 87 categories the layouts place and their boxes live with the other tiles in
  `tile_anchors.lua`. **A slot no room places is a `None` in `FURNISH_SLOTS`** (`tools/dungeon_new_tiles.py`): it keeps
  its place in the eight by eight grid of the sheet, it is not cut and not packed, and its name is gone from the
  anchors, the packs and the passable list of `roles.lua` (41 of the 128 slots are that today).
- `res/source/prompt_items_player.md`/`.png` and `res/source/prompt_items_quest.md`/`.png`: the two item sheets,
  each an 8 x 8 grid of 64 small `item_*` objects, wired in `tools/dungeon_new_tiles.py` (`ITEMS_SLOTS`): they pack
  into the shared `items.tpk` (128 sprites) and their boxes live in `tile_anchors.lua`. The player sheet holds the
  knight's carry items: potions and vials, flasks and alchemy supplies, scrolls and spell scrolls, books and
  spellbooks, enchantment pieces, tools and valuables. The quest sheet holds the mission and story objects: keys,
  seals, signets and tokens, letters, writs and maps, abbey and chapel pieces, the supplies the townsfolk ask for,
  workshop pieces, royal treasure and market goods. Both follow the furnishing-sheet geometry.
- `res/source/prompt_stairs_down.md` and its `prompt_stairs_down.png`: the correction sheet of the three down
  stairwells (the castle, the abbey and the catacombs), one per slot in a single row. The zone sheets drew the
  three as a block standing on the floor, like the stairs that go up, and the old atlas drew the down one as a
  flat opening 65 x 53 px against the 65 x 81 px of the rise. The sheet draws the well **inside** the floor
  diamond with the steps going down away from the viewer, as asked — but its diamond is 640 x 407, 1.57:1, and
  the floor of the game is 2:1 (an iso cell is 64 x 32 px, so a tile is 128 x 64), so the extractor squashes
  the ink into the cell footprint and the box is `STAIRS_DOWN_BOX` (128 x 64, anchor 64,32 — the same box
  `floor_*` and `path_*` carry, `extract_stairs_down`), which puts the opening over the cell it belongs to.
- `res/reload.ttf`: the one-glyph reload mark (Font Awesome Free 5.15.4 `sync`, U+F021, code 1) of the old
  frameless New game button, kept from that key; made by `tools/make_keys.py --marks sync=0x01 --drop 67
  --family "lunokOS marks"` from the Font Awesome Free 5.15.4 solid face.
- `res/icon.png`, `res/icon-source.png`, `res/splash.png`: the launcher icon, its master and the splash of the
  start. The icon master is the drawing `res/source/icon.png` fitted to its square by
  `tools/make_dungeon_o_clock_art.py`, and `tools/make_icon.py` makes the 94 x 94 icon from it; the splash is the
  town that script composes from the zone packs of the emulator disk and the title drawing
  `res/source/Dungeon'o'clock title.png`.
- `tools/make_dungeon_o_clock_tiles.py`: reads the generated sheets, trims every sprite to its ink, packs the
  `creatures`, `items` and twelve zone packs from the atlases and regenerates `tile_anchors.lua`;
  `tools/dungeon_new_tiles.py` holds the zone slots, category palettes, tile extractor and pack builder; each
  pack is refused over the 1 MiB preload ceiling the kernel gives a board with PSRAM (512 KiB without it,
  `pack_preload` in `ui.cpp`), identical drawings share an atlas rectangle, and identical `CRP2` descriptors share
  their payload offset. The atlases are compressed with LZ4 (`LZ4A`, `tools/lz4_block.py`): the `creatures` pack
  is 598 478 bytes for 768 sprites, the `items` pack 23 258 bytes for 128 sprites and the zone packs are 165 444 to
  254 017 bytes for 268 sprites each (345 in `abbey.tpk`).
- `/data/dungeon_o_clock/game.txt` (format 15), `/data/dungeon_o_clock/levels.txt` (format 12), the `cache` session
  (version 24) and the `t...` view blocks: run data, not in the repository.
