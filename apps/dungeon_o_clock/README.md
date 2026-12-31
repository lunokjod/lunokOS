# Dungeon o'clock

An endless open isometric castle where every map is a single room. Every dungeon starts with the same three elements:
a forest exterior on one side of a large walled castle and on the other side the ruined catacombs, with a forest walk
joining the castle gate to the catacombs entrance. The 6 x 5 base plan has thirty rooms — the castle throne
hall, its six-room castle wing (Great Hall, Castle Parterre, Castle Stable, Guardroom, Royal Chapel and Royal
Chamber), the great library, the six-room abbey quarter
(Scriptorium, Cloister, Refectory, Kitchen, Church and Dormitory), forest, garden, deep forest, the farm stable,
the tavern beside
the clearing, ten catacomb rooms — the armory, the torture prison, the deepest catacombs and seven fill rooms drawn
from the remaining themes of the shuffled pool of twenty-two (corridor, dining, kitchen, bedroom, barracks, chapel,
forge, village, farm, river, mountain, shrine, ruins, traps, alchemist, workshop, tavern, study and tower) — and
one fill room at the west end of the abbey row, plus
two to four corridor levels in the catacomb links, for thirty-two to thirty-four room levels in all. The tavern is
a fixed secondary room directly above the forest clearing with a door from the start, and holds the tavern keeper,
the merchant and the blacksmith. The main route runs forest start, walled garden, the catacombs beside it, the
nine themed rooms and the deepest catacombs at the far end; the garden is the way into the king's hall, which
stands at the far end of its long side and opens the castle wing, and the wing opens down into the abbey
quarter. Every room is reachable and the exit always
has a route from the entrance. Each room and corridor is generated and played as its own level. Crossing a door or
stair opens the linked level; visited levels are saved in `/data/dungeon_o_clock/levels.txt` so walking back returns
to the earlier rooms with their enemy, neutral townsperson and heart state. Every adjacent pair of the 6 x 5 grid is
linked: the zone generator joins the rooms inside its zone and the game generator joins the rooms across the zone
boundaries, so the king's hall opens the walled garden, the castle wing and the catacombs above and below it, the
forest walk opens the catacombs, and the abbey quarter opens the castle wing. Most base rooms have more than two doors (twenty-six of the
thirty): extra loops connect both catacomb rows, the castle wing, the abbey quarter and their cross passages. The throne hall carries the real up staircase and the catacombs
the real down staircase. A tap resolves the shortest path to a tile, or to any living character to attack it when
adjacent; an attacked unarmed NPC flees and an armed one or a monster answers; the knight walks smoothly with the walk animation. Hearts lie on the floor of every area and restore one lost life when the
knight walks over them. The tiles are drawn at the normal display size; when a room is wider than the paper the knight
stays in the middle of the glass and the room scrolls around him, and the view never leaves the room's own extent. The deepest catacombs hold the down staircase:
it opens a separate underground labyrinth of three catacombs floors, each a 3 x 3 grid of rooms and corridors with its
own monsters and neutral prisoner NPCs, chained by stairs; the down staircase of the last floor completes the dungeon,
shows the counters of cleared dungeons, discovered rooms, killed monsters and missions, and generates the next dungeon.

## The game

- **The stage takes the room the page has.** The room is drawn into a canvas of the whole width of the page
  (the two margins of 8 px aside) and of all the height left between the header and the sign of the hour and
  the hint —`avail_h` of `measure()`, with a ceiling of 1 200 px (`kMini.max_map_h`) so a very tall screen does
  not ask for a canvas nobody has memory for—. The cap was 600 px, which is what a 540×960 page gives and never
  bound on the board, and on the phone's 640×1422 page it left the middle of the glass as paper while the room
  scrolled inside a smaller window (26/12/2026). What grows is the stage and nothing else: the header, the gear,
  the minimap, the sign of the hour and the hint keep their size, and the tiles keep theirs —a cell step of
  64×32 px— so what a person sees is **more of the room**, not a bigger room. The signature of the room
  cache carries `map_w`×`map_h`, so a page of another size draws its rooms again.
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
  level. **A tap on the drawing of a character is that character**, for the same reason: the sprite stands over the
  tiles behind it (the dog of the clearing is 42 px tall with its anchor 36 px up, so half its body lies over the
  tile behind its cell), and the tile maths of the floor alone sent the knight to walk there and strike nothing. The
  box of every character drawn in the room is tested before the cell the tap mapped to, the one furthest forward
  wins when two overlap, and the art of a portal behind it no longer takes the tap. A tap that lands on a blocked prop, a
  wall, a tile of another room or a cell with no path sends the knight to the reachable cell nearest to the tapped
  point instead: the search finishes the same breadth-first walk over the room and keeps the cell whose centre is
  nearest to the tapped point in the scene's plane, that is, the smallest squared pixel distance to it; ties go to
  the cell the knight reaches in the fewest steps, because the breadth-first queue visits the shallowest cells
  first. **A tap outside the map canvas** extends the same point on the plane and follows the same rule: it walks
  to the nearest free cell in that direction. The header, the hour sign, the war map and the hint never take a tap
  of the map: a tap on the war map opens the full map, the settings key is its own, **the bag's drawer grid walks
  nobody** (an empty cell is not a door to the map under it; a full cell takes the tap itself), and the rest of those
  bands is ignored. A tap on the knight's own cell, or on any point whose nearest free cell is his own, does nothing.
- **A tap while the knight walks stops him** (28/12/2026): the path is cut to the cell he is crossing, so he halts at
  the end of that step —a cell is the unit of the walk, the position is never between two cells— and the tap does
  nothing else: the pending talk or strike the first tap asked for is dropped, and the turn still ends with the enemy
  turn of the step he took. A tap while a fight or a talk is running is still nothing.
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
  apart. **And the rule is the same for every way a character paints**: the list of the paint (`combat.draw`) holds
  only the characters whose box touches the window, so one out of sight is not sorted, not merged and picks no
  prop to redraw; the lunge and the strike of the turn (`battle.lua`) ask for no paint when the box is out of the
  window; the speech bubbles (`enemy_ai.draw_talk`, `view_marks`, `bubble_box`) are neither drawn nor marked when
  their box does not touch it; and the respect tick redraws the ground only for what changed on the ground itself
  (`spots` of `script.respect_tick`: a pickup taken, a chest opened), so a bubble that comes or goes out of sight
  paints nothing at all.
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
  and branches to the castle gate, the garden fence and the Guardroom; the garden and deep-forest walk continue
  through fence gates and the stone arch
  into the ruined catacombs. The dungeon entrance carries only ruins around the down staircase. The castle throne hall is a larger 14..16 by 12..14 room,
  laid out around the Gothic throne, paired columns, braziers, royal statues, banners, fireplaces and tapestries, with
  its friendly court of the merchant before the throne and the king's knights, and it holds the real up staircase.
  A door at its front opens the six-room castle wing, each room with its own
  aesthetic: the Great Hall (heraldic banquet tables, high-back chairs and a fleur-de-lis runner), the Castle
  Parterre (a walled interior garden of stone ambulatory and cobble cross paths around a lawn and flower parterre),
  the Castle Stable (a timber barn of stalls, straw beds, hay, cart and water pump, with a horse, a dog and a cat),
  the Guardroom (heraldic weapon racks, armour stands, dummies, shields and a map table), the Royal Chapel
  (stained-glass and fresco
  walls, mosaic floor, columned nave, kneelers and candle altar) and the Royal Chamber (wood floor, twin four-poster
  beds, royal rug, fireplace, wardrobes and perfumed side tables). The forest holds the farm stable in the west
  column, between the deep wood and the tavern, with the farmer, the farmwoman and the animals. The abbey quarter
  fills the bottom row and the
  cell above its right end: the Scriptorium, Cloister, Refectory, Kitchen, Church and Dormitory, each staffed by
  monks, with one fill room at the west end of the row. The catacombs are a ruined,
  mixed-decoration zone of ten rooms — the armory, the prison, the deepest catacombs and seven fill rooms drawn
  from the remaining themes of the pool of twenty-two — and two to four corridor levels ending in the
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
  killed-monster counter belongs to the current dungeon and starts at zero when changing dungeon; the run that
  ends with the knight's death keeps its counters on the death card, and the new run starts them at zero.
- **Zone monster NPCs and combat.** Each pack has its own generated 240 x 180 1-bit monster frames, cut from one
  sheet and scaled once with the height of the sheet's idle frame, so a pose keeps its own proportions and the
  corpse of a fallen monster is the size of the live one. Every monster is an NPC with `monster = true` in
  `script.npcs`, so its runtime variant carries the `npc_` prefix (`npc_wolf`, `npc_skeleton_sword`, ...) and the
  sprite frames keep the short name (`wolf`, `skeleton_sword`, ...) through `script.sprite_base`; a saved record
  with the old short name is read through `script.canonical_variant`. The pools are the forest `npc_wolf`,
  `npc_boar` and `npc_giant_spider`; the castle `npc_living_armor`, `npc_gargoyle` and `npc_giant_rat`; the abbey
  `npc_wraith`, `npc_fallen_monk` and `npc_cultist`; the catacombs `npc_skeleton_unarmed`, `npc_skeleton_sword`,
  `npc_skeleton_axe`, `npc_zombie`, `npc_ghoul` and `npc_giant_bat`; the throne pack `npc_living_armor`,
  `npc_gargoyle` and `npc_cultist`; the feast hall `npc_giant_rat`, `npc_ghoul` and `npc_cultist`; the kitchen
  `npc_giant_rat`, `npc_ghoul` and `npc_giant_bat`; the barracks `npc_living_armor`, `npc_giant_rat` and
  `npc_cultist`; the stable `npc_giant_rat`, `npc_giant_spider` and `npc_boar`; the laboratory `npc_cultist`,
  `npc_wraith` and `npc_ghoul`; the dormitories `npc_ghoul`, `npc_zombie` and `npc_giant_bat`; the courtyard
  `npc_giant_spider`, `npc_giant_rat` and `npc_boar`. The pool of a pack is `ZONE_MONSTERS` in
  `tools/dungeon_new_tiles.py` (the sprite short names) and the pool of the app is the same list in `script.lua`
  (the `npc_` variants). The skeleton NPCs keep their old hit points (1, 2 and 3), the other monster NPCs have 1 to
  3 hearts and every hit deals one damage point; every monster NPC's `hp` and `attack` live in the same
  `script.npcs` record as the townsfolk's. Every hostile interior room and
  castle-wing room holds two or three monsters, corridors hold one or two, and the deepest catacombs adds one more
  up to three; the outdoor zones, the forest stable, the village, the farm, the castle stable, the abbey quarter,
  the throne hall and the Royal Chapel
  and Royal Chamber hold none. Monsters in corridors and large rooms (fifty-six cells or more)
  patrol a deterministic closed route of two to five free cells of the room: on each enemy turn before they are
  alerted they step one walk-animated cell along the shortest path towards the current waypoint, and the path always
  stays inside the room. Monsters in smaller rooms wait in place. **A monster sees the knight anywhere in the same
  room**, with the straight line between them clear of solid props and carved walls; a wall or a prop on that line
  hides him, and a knight in another room is out of its eyes.
  The sight is asked again on every enemy turn: a monster that sees the knight abandons the patrol and chases him,
  stepping one walk-animated cell along the shortest path, or attacking with its attack animation when adjacent,
  and one that loses him goes back to its route — the alert does not stick. When a live monster is one square away from the knight (and the step between them can be crossed), the
  knight attacks it automatically at the start of his turn; tapping an adjacent monster attacks it at once, and
  tapping a farther monster walks to the nearest free cell beside it and attacks on arrival. **The knight crosses
  the characters**: `blocked` is the furniture and the walls, and the people of the room are held in `combat.at`,
  which the walk of the others reads and the knight's path does not (`grid.find_path`), so a doorway with its two
  sentries is a doorway and a crowd of monks is walked through; another character still never steps onto a cell
  that `at` holds. Walking over a person leaves the two on one cell: the knight is painted over it (rank 101 over
  100) and a tap on that person attacks it as before. **A strike is one
  lunge and one answer** (`battle.lua`): the attacker's attack frame and the defender's hit or death frame share
  one paint, and a second paint settles both (the loser's death frame held at zero); the old sequence of a
  wind-up frame, a lunge, an idle and then the answer's two frames is four paints cheaper per strike. Each knight
  hit takes one HP from the monster, plays its hit animation and removes it (as a death-frame corpse) at zero. The knight has
  6 HP shown by the six hearts at the top; each monster hit deals one damage point and the knight loses one heart
  every two points, so two hits are needed to lose a heart. A hit plays the knight's hit animation, and reaching zero
  plays the death animation and **ends the run** (26/12/2026): the knight stays where he fell with no heart left
  and the saved run keeps `hp=0`, so a run that comes back is still fallen; a card over the page says what happened
  —the day, the monsters slain and the rooms walked of the run— with one door across its width, `New game`, which
  starts a new dungeon with all the hearts and nothing of the fallen one. While that card is up the game is paused,
  like any dialog of the page. **The generators place no hearts**: the food the knight picks up (the `heal` items of
  the drawer) already restores health, so the rooms are left without them; a heart lying on the floor is only read
  back from a saved room that carried one, absorbed as soon as the knight ends a step within two grid steps of it
  (Manhattan distance, the nearest heart first, one per step), restoring one lost HP and clearing any partial
  damage, and left untouched while he is at full health. Enemies also act after the knight finishes a walk or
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
  of the knight is the box of his own sprite: in the open as well as behind a wall. **And over the tall trees that
  hide him** (30/12/2026, the owner: *«el cavaller actualment es veu sobre les parets si una paret el tapa oi? fes
  que passi el mateix amb els arbres, hi han de molt alts i es impossible saber on es el cavaller»*): the trees of
  the floor (`tree_*`, rank 40 of the static list) bite the knight with the same rule as the front wall —in front of
  him and over his box— and the mask of the draw says it (`combat.mask`). Hearts on the floor are
  painted after the fight disc and stay visible.
- **Neutral townsfolk in the peaceful zones.** The peaceful rooms hold two to four neutral townsfolk from the
  generated 2x cast adapted from the `prompt_npc_*.png` sheets — `farmer`, `farmwoman`, `blacksmith`, `merchant`,
  `carpenter`, `tavern_keeper`, `monk`, `nobleman`, `gardener`, `town_guard`, `castle_knight`, `horse`, `sheep`,
  `dog`, `cat` and the `prisoner` of the prison cells and the underground floors — chosen by the seed. The cast
  shares the 88 px human height; the fat monk is 80 px and the town guard 100 px so his body matches the other
  humans under the taller spear.
  Forest and deep forest take the farmer with a dog; the castle garden takes the gardener, a nobleman and a cat, the
  abbey cloister a monk, a gardener and a sheep, and the palace walled garden of the forest its own crowd of seven
  (`script.crowd`): the gardener, two town guards and a castle knight, a monk, a dog, the farmwoman and a cat, the
  first six of them fixed in `script.core`; the village takes
  the full village cast; the tavern beside the start is the lively room of the dungeon: it keeps a crowd of eight
  (the size gives two to four, `script.crowd` overrides it), the three shopkeepers first (`script.core`: the tavern
  keeper, the merchant and the blacksmith) and then the rest of its list — a second merchant, the farmer, the
  farmwoman, the carpenter, the town guard, a monk, a nobleman, a dog and a cat; the
  farm takes the farmer, farmwoman and animals; the castle chapel and chamber take the
  monk, nobleman and town guard; the throne hall is the court: a crowd of seven (`script.crowd`) — the merchant
  before the throne and six knights of the formation behind him, in the posts the layout marks
  (`script.core.castle` and `script.zones.castle` fill in only for a post that cannot be taken) — over the pair
  of knights the layout posts beside every door; the abbey churches, scriptorium, refectory, kitchen and dormitory take two to four
  monks; the cloister takes a monk, gardener and sheep; the library takes four monks of the three kinds (`monk`,
  `monk_fat` and `monk_old`), so a big library holds a priory's worth of them. The four animal kinds (`horse`, `sheep`, `dog` and `cat`)
  never speak: they carry no bubble and have no dialogue. **Every NPC has hearts and attack strength in
  `script.npcs`** (the townsfolk 2 HP, `npc_town_guard` and `npc_castle_knight` 3, `attack = 1`; the monster NPCs
  keep their 1 to 3 HP and `attack = 1`; `kind`, `mobile`, `armed`, `animal` and `monster` are fields of that same record).
  Tapping the body of a neutral NPC walks the knight beside it and attacks it; auto-attack only picks
  characters the knight is enemy to, so an unalerted townsperson is not attacked by walking past. **An attacked
  unarmed NPC flees**: it runs for the nearest door of its own room (`script.step`, `exit_cell`), and reaching the
  foot of that door it is gone from the room — hidden, holding no cell, and out for **two canonical hours**
  (`script.flee_hours`, the eight-hour ring of `minimap.lua`), after which the hour bell brings it back to the
  nearest free cell of the door it left by (`script.hour`, `free_near`). A room without a door the eyes can read — a
  stair room — keeps the old run: one free cell away from the attacker every turn until it is six or more cells
  away. **An armed one or a monster NPC answers**: the `armed` field of
  `script.npcs` is true for `npc_town_guard` and `npc_castle_knight`; on a hit that does not kill it, the armed NPC or the monster adds the attacker
  to its `enemies` (`'player'` for the knight, the attacker's variant for another character), so on its next turn it
  targets him with `enemy_ai.target` and attacks or gives chase. **A soldier struck by the knight raises the room**
  (`script.propagate_alarm`, called at the head of `combat.start_enemy_turn`): every armed people of that room — the
  guards and the knights, not the monsters and not the townsfolk — takes the knight for an enemy, so all of them come
  for him, and an armed one that has him for an enemy walks to him even without a line of sight (`script.step`). Monsters also attack the neutral prisoners of the
  underground rooms, who flee the same way. **A neutral NPC stops while the knight is within four tiles with a clear
  line of sight** (`script.respect_tiles`, `script.pauses_for_respect`), as a sign of respect; when the knight leaves
  the range it resumes its task. **A guard that sees a monster goes for it**: the pause of respect only holds him
  back from the knight himself, never from the monster in front of him (`enemy_ai.target`). A neutral NPC that is
  fleeing or has the knight as an enemy keeps running or defending; monsters are not affected: they keep their hunt.
  **A friendly walker takes one step and then rests** (`kWalk.rest_ms` of `dungeon_o_clock.lua`, handed to the scripts
  as `ctx.friendly_pause`; `script.step` keeps the pause in `e.rest_ms`): the ink of the walk and the reading of the
  finger share the one SPI bus — eink and touch: either it draws or it reads the finger, never both. The minimap draws a neutral NPC as an empty ring (11 px across, ring 2 px
  wide) and a hostile monster as a solid black disc of 11 px; a monster the knight kills leaves an **x** at its cell
  and keeps it — the record carries the `slain` flag — so the kill stays on the war map after the fight and after the
  room is rebuilt. **The x is painted after the knight's own mark and with a paper halo under it** (26/12/2026): a
  kill is always next to him, and in ink over his disc the cross was covered and never read. It is 11 px across —
  as wide as a monster disc — and 3 px wide, and the halo is one pixel wider on each side, so the x reads over the
  knight's disc as well as over the plan. **The townsfolk walk**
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
  the hour has something to say again. **A person who is walking carries no bubble** (26/12/2026, the owner: *«els
  NPC que estiguin caminant no han de tenir la bombolla de text activada»*): the sign waits for him to be still and
  with nothing left to walk — `action = idle`, no `goal`, no `wander` (a `round`, a `patrol` or the wander of a task
  without a place) and not fleeing —, so the pause that the pace of a friendly walker leaves between two steps is
  not a moment to talk either, and a person that only wanders never wears one. The mourning of a corpse (`:-(') is
  the one sign that stays over a person with the task of the hour pending, because it is what stops him where he
  stands. The animal kinds never show a bubble. The frozen probe never takes a turn, so `probe` puts a person with a
  goal on the cell of that goal before it reports and before it draws (`probe.settle`), which is the room a walk of
  the hour leaves behind; `script.task` clears a goal that is the person's own cell for the same reason.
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
- **The surnames of the houses** (26/12/2026, the owner: *«Afegeix cognom als NPCs amb nom del joc Dungeon o'clock.
  Assegura't de tenir molts cognoms medievals per no repetir cognom (a menys que siguin família)»*): `names.lua` carries
  **a hundred and fifty surnames** of the twelfth century —the trades `Fletcher`, `Hayward`, `Tailyour`… the places
  `Ashdown`, `Thornbury`, `Westbrook`… and the nicknames `Longshanks`, `Strongbow`, `White`— and `names.surname` draws one
  by the same hash of the room and the seat that names the person, skipping the ones the room already has. Who has one is
  decided in `kin.lua` (`name_the_houses`, at the end of the draw of the bonds): **every person with a name**, no animal,
  and **the brothers and sisters of a room share it** while two houses of a room never repeat one. It is written on the
  person (`e.surname`) and in the **twelfth field of the record** (`enemy.pack`/`unpack`, `enemy.record`), so a room read
  again has the same houses; the label over the head (`enemy.paint_name`), the card of the social panel (`social.name`)
  and the probe (`surname=`) say the whole name, and a bond keeps the first name —«my brother Osric»— which is what a
  sibling is called at home.
- **The names and the bonds of the people** (26/12/2026, the owner: *«Els NPC han de tenir noms propis. Quan es crea la
  partida has de generar els noms per alguns NPC. Usa noms medievals»* and *«relacions entre els NPC que puguin
  resultar útils (familiars, enemics, amics, coneguts, "el meu gos")»*). **`names.lua`** carries the pools of the
  twelfth century —`Aldric`, `Godric`, `Osric`; `Hawise`, `Petronilla`, `Edith`; the dog `Bran`, the cat `Malkin`—
  and `names.for_npc` draws one by a hash of the room seed, the room and the seat: `script.named` says who of the
  room has one (**the giver of the mission of the room, the keepers of the shops and half of the townsfolk by a
  draw that does not move**; a monster has none, and of the animals only the **dog and the cat**, which are the
  pets a bond speaks of —«Bran is my dog.»—; a horse and a sheep have none), and the name is **written on the
  person (`e.name`) and saved in the eleventh field of the record** (`enemy.pack`/`unpack`, `enemy.record`), so a
  room read again has the same people with the same names. The two pools are apart and the kind decides which one
  is drawn (`names.men`: the farmer that is not the farmwoman, the nobleman, the monks, the guards and the knights;
  `names.women`: the farmwoman; the trades read either way take one by the draw), so **a name says the sex of a
  person** and `names.is_female_name` answers it. **`kin.lua`** draws the bonds of the room on **every load**:
  a named person takes the dog or the cat of the room (`dog`/`cat`), the rest of the named people are paired two by
  two (`brother`, `sister`, `friend`, `enemy`, `acquaintance`) by the seed of the room, and the word of a sibling
  follows the names —two women are sisters and two men are brothers, and a pair the names do not tell takes the
  draw—. It has to be every load and not only the first: a record of `levels.txt` keeps the names and the
  relations by `uid` and not the words of a bond, so the brother of the first visit would be nobody after leaving
  the room; the draw is the same one, the `kin` of before is dropped and a relation already in the lists is not
  named twice (`script.is_friend`/`is_enemy` match the `@uid`). A bond is three things at
  once: `e.kin` on both people (what the dialogue says: «Osric is my brother.»), a `@uid` in the lists of relations
  (friends, or enemies for an enemy), and the variables of the texts. **The texts carry variables**
  (`kin.fill`): `{name}`, `{kind}`, `{bond}`, `{kin}`, `{kinname}` and, in a mission, `{room}` and `{giver}` — the key
  message is `The key opens the chest in the {room}.` and the mission texts are filled with them, the dialogue's text
  grows the sentence of the bond, and the diary writes `You spoke with Aldric the farmer.`. The seat of a person
  (`e.uid = r<room>i<seat>`) is what the bonds name each other by, and it is rebuilt from the record on load.
  **A person with a name always wants to talk** (26/12/2026, the owner: *«no he trobat a ningú que volgués parlar. Fes
  que els NPC amb nom vulguin parlar amb el jugador»*): `script.hour` and `talk_available` say yes to a person that
  carries a name whatever the hour and the trade say, so he wears his bubble as soon as he is still; the hour of the
  office still chooses what he says, and a named person without an entry of the hour opens the conversation with the
  `say` of his kind or a plain `A good day to you, sir knight.` and a `Farewell`.
  **The name is learned by talking** (26/12/2026, the owner: *«Al començar el joc, el jugador no coneix els noms dels
  personatges. Al parlar amb ells es presenten. A partir de llavors, quan t'acostis a un personatge que ja coneixes
  apareixerà el nom sobre el seu cap (entre el cap del personatge i la bombolla de text)»*): the first time the
  knight speaks with a named person, the dialogue opens with `I am Aldric, the farmer.`, the diary writes `You met
  Aldric the farmer.` and the seat goes in the book (`diary.learn`, `diary.knows`, the `known=r16i9,…` line of
  `game.txt`, read back by `diary.load_save`). From then on, **when the knight is two steps away** (`enemy_ai.draw_talk`)
  the name is painted over the head as a strip of paper at scale 3 —33 px, the secondary line of the interface,
  docs/93— between the head and the bubble, which stands 90 px over the ground; a name never heard is not written.
  **And each person speaks with a voice of his own** (26/12/2026, the owner: *«the phrases of the NPCs of the Dungeon
  o'Clock are very repetitive, everybody speaks the same way, everybody speaks of his dog or his family ... does the
  other NPC know who his family is? both of the NPCs must know this ... more phrases, especially of presentation,
  which seems to be only one ... I want unique conversations and many patterns so as not to fall into repetition»*):
  - **The number of a person** (`dialogue.voice(name, uid)`) is a hash of his name and his seat. It is not the dice
    of the machine: the same person says the same words every time he is spoken to, and two people of the same trade
    in two rooms do not say the same thing.
  - **The texts of `res/dialogues.txt` are many per block**: a `say` of a speaker and the `text` of an entry may be
    written several times, and the number of the person chooses one. **The first of each is the text the file always
    had**, which is what a call without a number gets (`dialogue.root(kind, ctx)`), so a probe or a story that asks
    for the words of a trade hears the plain one.
  - **The presentation is a pool** of twelve patterns (`dialogue.present`, «I am Aldric, the farmer.» to «{name} they
    call me. A {kind}, as you see.») and the plain good day of a person with no line of the hour is another pool of
    twelve (`dialogue.hello`).
  - **The sentence of a bond is a pool per bond** (`kin.kSay`): four ways for a brother, a sister, a friend, an
    enemy, an acquaintance, a dog and a cat, and the plain «Osric is my brother.» is the first of each.
  - **A bond is written on the two of them or on neither**: `kKin.apply` gives the pet to a named person that has
    none (**the dog is `kin[1]`, which is what `{bond}` and the probe read**) and then pairs the people two by two —
    the one with the dog included, so the master of the dog has a family as well. A room of an odd number does not
    leave the third without anyone: he is a friend, an enemy or a face known to the first of the pair. The word of a
    mixed pair follows the sex of the two names: she is his sister and he is her brother. A room read again writes
    the same web and adds no second bond.
  - **Not every conversation is about his people**: `social.open` speaks of the bond in two of three hours (drawn by
    the person's number and the hour), and of the two bonds he may carry it takes one by the same number.
- **The days go by with the game closed.** The eight hours are a day of three hours of the wall clock by default
  (`day_hours=` in the settings, three, six or nine), so the day of
  the run is one turn of the same cycle the hour is read from (`minimap.day`): the save carries the clock of the
  first Matins of the run (`day_at=`) and both the number and the hour are counted from there, so a run left at
  Compline comes back on the day the clock is in without anything ticking while the app is closed. **A new game
  opens at Lauds, the first daylight hour**: the run's first Matins is placed one hour before the new game starts,
  so day 1 begins with the new run and the bell turns from that clock. A save written before the field has none and
  reads the wall clock, counting from the Matins of the clock it opens at; the day turns at Matins, which is the
  bell that repaints the counters anyway.
- **The hours of the office rule the townsfolk and the night.** The clock's eight hours — Matins, Lauds, Prime,
  Terce, Sext, None, Vespers, Compline, one every twenty-two and a half minutes of wall time — each give every
  person the task of his own schedule (`routines.lua`, `script.schedules`, one row of eight per kind): `sleep` is
  out of sight, `stand` keeps its cell, actions with an area walk to the first place the room marks and work there,
  `patrol` walks the route of the room and `wander` goes from cell to cell. **Every trade has its own day**:
  the farmer works the field from Prime to None, goes home at Vespers and mends at Lauds; the farmwoman feeds the
  animals at Lauds and Sext, works the field the rest of the day and goes home at Vespers; the gardener prunes at
  Vespers and works the beds from Prime to None; the blacksmith forges at Prime and Sext and tidies at Vespers; the
  merchant trades at Lauds, Terce and None and counts the takings at Vespers; the carpenter crafts at Prime, None
  and Vespers; the tavern keeper cooks at Prime, serves at Terce and None and brews at Vespers; the nobleman walks
  the court at Prime and Sext and inspects the hall at Vespers; all of them sleep at Matins and Compline.
  **The monk reads the room he is in** (`script.monk_hours`): the church keeps the office with pray, sing, kneel and
  walk around the altar and aisle, the scriptorium reads, copies and shelves books at its tables, the refectory lays
  and serves the tables, eats and washes, the kitchen cooks, bakes, chops, washes and cleans, the dormitory rests,
  makes the beds and sweeps, the cloister prays and works the beds, and the library reads, copies and shelves books,
  prays at the lecterns and walks the aisle; the monks of a room share the acts of the hour by their roll in the room
  (`routines.act`, the index of the person in the room), where a room has two or three acts, and a monk keeps his
  pray, sit or sleep pose only at the place of the task. **A task with an area is a visible piece of work**
  (`routines.activities`): a working person walks to the first area the room marks — a fallback list follows it — and
  once there walks a circuit of free cells of that same area, step by step, so the room is alive; a still task
  (prayer, reading, eating, rest) stays on the cell and takes the monk's pose. **When the room has no marked area,
  the task falls back to another area and finally to `wander`: someone who crossed a door keeps moving and doing in
  a room that is not his own**. **The soldiers keep their cell and only leave it for a threat**: the town guard and
  the castle knight have `stand` at every hour, and the sentries — a guard the layout posts at a door in
  `E.areas.guards` or in the court of the hall in `E.areas.court` (`script.spawn` marks both `sentry`, a flag the
  record and the pack keep and `travel.can_go`/`travel.incoming` respect) — take no route, stand at every hour, do
  not walk to a body and never leave the room; **the guardians of the cast make one round of the whole room at every
  hour that turns** (`script.hour(ctx, hour, true)`): the waypoints of the room's route and then their own cell,
  walked once, so they end where they were and stand there until the next hour (a page built again in the same hour
  is not a turn, and a waypoint they cannot reach is skipped). **The horse** stays at the yard at Matins, grazes from
  Lauds to None and goes home at Vespers and Compline; **the sheep live in the pen**: they leave it at Lauds, graze
  the `field` from Lauds to None and walk back to the pen at Vespers, to stand there through Compline and Matins;
  the cloister has no pen, so its flock grazes the herb beds of the `field` in the same hours. **The dog follows
  the nearest person of the room** (`companion`), and **the cat prowls the hearth and the home** by day
  (`prowl`) and sleeps at Matins and Compline. Every sheep searches for its way from another corner of the four
  sides it can walk (`enemy_ai.step_toward`), so two of them taking the same length go by lines that are not the
  same line. **The areas** are marked by the generator: the crop beds of the farm (`layout_farm`), the forest
  clearing's vegetable garden (`layouts_extra.layout_forest`), the walled garden's parterre (`layout_walled_garden`),
  the castle parterre (`room_gen.layout_garden`), the herb beds of the abbey cloister (`layouts_extra.cloister`) as
  the `field`, the barn corner of the farm as the `home`, the pen of the sheep as the `pen`, the altar, aisle,
  tables, shelves, hearth, wash tubs and beds of the abbey rooms (`altar`, `aisle`, `table`, `shelf`, `hearth`,
  `wash`, `bed`) and the forge (`hearth`, `table`) and the workshop (`table`) as the places of the task of the hour;
  an optional fifth field of an area is the set of substrings of the tile name that belong to it — `floor_crops`
  `floor_plowed`, `floor_flower` — so a farmer works a planted cell and never the dirt path. **The pen is a ring of
  fence round a court of four free cells with one cell open for the gate** (`layouts_extra.pen`), in the front left
  of the room when it fits: the farm places it on a clear four-by-four block, the court stays reserved from later
  props, and a cell the layout cannot take (a path, a door, another prop) only opens the ring further. The cloister
  places no pen, because a ring of fence in the garth would cut the cross and the hedge. The bell of the hour applies
  the whole schedule at once (`enemy_ai.hour`, also run when a room is built and when the page is rebuilt). The
  giant bat is out only at Matins and the wolf only at Vespers (dusk). **From Matins until Lauds the whole view is drawn inverted** — every present
  paints ink on paper and paper on ink over the map canvas only, with the labels, the minimap and the hour sign
  left positive (`canvas:invert` at the end of the map draw, which the kernel clips to the rectangle it is
  repainting, so a night step costs no more than a day one), and the bell repaints the whole view so the colours
  turn and turn back in one paint. **A board that does not know the hour does not open at night**: an uptime is not
  an hour of the day, so the first read is the anchor (`mini.office_at`) and the office starts at Lauds, the first
  daylight hour, as a new run does (`minimap.hour_tick`); the night only ever comes from a real hour. And while the
  board has no hour the day is 1 and `day_at` is not written: it is an epoch, and an uptime in it would lose the day
  of the save the moment the board is told one.
- **No top bar; circular war map.** The page has no title and no back button. The head is three things and no more:
  the **role of the room** at the top left (`Forest`, `GreatHall`, `Kitchen`) at scale 4, vertically centred on the
  line of the hearts — one heart per remaining hit, a full heart for each HP left and an empty outline for each lost
  hit, at the top right —, and under it **two rows of counters at scale 3** (33 px, the secondary line of docs/93)
  with a mark of `res/marks.ttf` and the number instead of a word: `dungeon` for the dungeon the knight is in, `sun`
  for the day of the run, `flag-checkered` for the dungeons cleared; `skull` for the monsters killed against the
  total monsters of the dungeon plan, `map-marked-alt` for the discovered rooms against the total rooms of the plan
  and `scroll` for the completed missions against the possible missions of the dungeon seed (`missions.counts`).
  That is 44 px of name, 66 px of counters and the gear of 7 mm (65 px) that hangs from the hearts, and the map
  canvas starts at 125 px (13.6 mm) instead of 296: the head takes the height of its content and not a block of a
  fixed size. The marks are Font
  Awesome Free 5.15.4 (`tools/make_keys.py --drop 57`), the same clipart as the keys of the system, and **without
  `res/marks.ttf` the page says the counters in words**, as it did (`Day D Cleared N`, `Kills M/T`, `Rooms X/Y` with
  the role at the end, `Missions A/P`, `Coins C`), with the five lines of scale 4 and the map starting under them.
  The three taps stay given to the page (the map reads taps). A circular war map sits in the
  bottom-right corner of the page outside the map canvas, so it covers no tile: a 224 px canvas (24 mm) showing a
  local view of the known dungeon plan centred on the knight (he is always the filled mark at the
  centre) in two colours, ink on paper, inside the hole of the Celtic medallion frame. The frame is the `minimap_frame`
  sprite (one of the packs, 224 x 224 px, two colours): the generated ornament of
  `res/source/Ornate Grayscale Celtic Medallion Frame.png` cut to its ink and reduced, and its inner circle is the
  clip of the plan (radius 64 of the 112), so the drawing of the map is what the medallion lets through. The visited rooms form one contiguous proportional floorplan: every grid row
  is a strip whose rooms keep their actual relative widths and whose height follows the rooms, so adjacent rooms share
  their walls with no gaps and the whole 6 x 5 plan reads as a single building while long rooms still look long and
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
- **The canonical hours over the war map.** A sign of 224 x 60 px — the width of the minimap, over the medallion
  and just above it (the map canvas stops four pixels short of the sign, so it covers no tile) — shows the
  hour of the office in force: `Matins`, `Lauds`, `Prime`, `Terce`, `Sext`, `None`, `Vespers` and `Compline`, in that
  order, ink on paper, and **under it the season of the run**, so the two words of the sign are one line each. It is
  drawn on its own canvas: a two-pixel rule over the band and one under it, a small ink cross at each end and the
  two words centred between them at scale 3. The band is the two lines of scale 3 — the hour and the season — plus
  18 px of air and the rules (`minimap.hour_tall()`), and each word is centred by the line **of its own scale**
  (`ui.line_height(3)`: 21 px with the five by seven face and 33 px with the disk's DejaVu Sans Bold, which is the
  face a board with `/fonts` on its disk draws with), so both clear the rules whichever face is in use. The season
  is at scale 3 and not at 2 because scale 2 is a blot (docs/93); the widest name of the sign, `Compline` and
  `autumnus`, fills seven eighths of the band and scale 4 does not fit inside the ring. The whole cycle of the eight
  takes one day, which is three hours of the wall clock unless the settings say six or nine (`day_hours`), so an hour
  lasts twenty-two minutes and a half by default; the phase counts from the saved first Matins
  when the run has one (`day_at=`), so a restart does not jump, and an old save without it falls back to the
  wall-clock phase (`time.now_ms()`, or `sys.time_ms()` when the board has no hour). A new run sets its first Matins
  one hour back and opens at Lauds. When the hour turns the bell rings in the hint line (`The bell rings Terce.`);
  the first look after the page is built paints the sign and rings nothing.
- **The seasons of the year, in Latin.** Every five days of the run the wood turns: `autumnus`, `hiems`, `ver` and
  `aestas`, the names of the office's own year, and the run opens in the autumn. The season is read from the day
  (`minimap.season`), so it turns with the game closed and at Matins, which is the same turn the day and the hour
  take, so the bell that repaints the counters repaints the sign; the probe prints it as `season <name>` after the
  hour, with the sprite the wood asks for that day (`tree <pack>#<name>`).
  **The four oaks of the wood carry the season on the sprite**: `tile_anchors.season` is set from `minimap.season`
  (`update_texts`), and `tile_anchors.locate` asks `seasons.tpk` for `tree_oak_young`, `_mature`, `_great` and
  `_ancient` with `_ver`, `_aestas`, `_autumnus` or `_hiems` on the name, so the same oak is the autumn tree on day
  1 and the winter tree on day 6 without the room being rebuilt. When the season turns, the base is drawn again:
  `cache.season` against the season drawn drops the view and the base carries the season byte in its head, so a
  block saved under another season is a miss, as `cache.night` does for Compline; the day that turns it is the
  Matins the counters are repainted at anyway. A board without `seasons.tpk` draws `tree_oak`.
- **Settings button and settings view.** A gear of 65 x 65 px (7 mm, the least a finger finds, docs/93) sits at the
  top right, directly below the hearts; it carries only the system `settings` gear icon, with no word, and **it has
  no frame**: no box and no shadow, the ink of the mark on the paper of the page, and on a press the face turns over
  (a framed key of 84 px, 9 mm, was a black square that took the eye off the game). A 2 x 2 grid of four square item slots sits at the bottom left, above the hint and to the left
  of the war map: each cell is 9 mm (83 px, docs/93) when the space allows and never under 7 mm (65 px), drawn as a
  two-pixel ink frame on paper with the item sprite of the drawer slot fitted inside and empty cells left empty. Each
  slot is its own focusable `ui.canvas` segment that invalidates itself when `items.lua` reports a change. A tap on a
  slot is consumed and never walks the knight standing under it; it opens a `ui.menu` card over the paused game with
  a vertical list of `Use` when the item has an effect and `Drop` (260 x 240 px, two full-width rows of 82 px), and
  the action is applied in the game loop. The gear pauses the game, releases the game page and opens a full-page
  settings view with the system `back` key and the title `Settings` in its header, washed to paper with `ui.clear`.
  The settings view holds six options. **New game** is a full-width framed button with the `reboot` icon at the left and its word; pressing it
  opens the system `ui.dialog` card `Are you sure?` with `Keep` as the default door and `New game` as the other.
  Only `New game` resets the run: a fresh seed, depth 1, full health, zero steps, cleared dungeons and kills, empty
  saved room levels, the forest start, the run's clock opening at Lauds and a clean view cache; cancelling leaves the game and the
  settings view untouched. **Entity silhouette** is a `ui.slider` from 0 (disabled) to 5 (thickest) under its label; its value is stored
  as `silhouette=N` in `/cfg/dungeon_o_clock.txt`. **Difficulty** is a `ui.selector` with the system `ui.picker`
  card, offering `Debug`, `Easy`, `Normal`, `Hard` and `Insane`; its value is stored as `difficulty=<name>` in the
  same file and defaults to `Normal`. **Day length** is a `ui.selector` with `3 h`, `6 h` and `9 h` and
  **Season length** another with `5 days`, `10 days` and `20 days`: they write `day_hours=` and `season_days=` in the
  same file and `minimap` reads them at every tick (`M.day_hours`, `M.season_days`), so the pace changes the moment
  the list is picked. **A longer or shorter day keeps the day the run is in**: `minimap.set_day_hours` moves the
  clock the day count starts from (`day_at`) so the day number and the hour of the day on the glass stay the ones
  they were and only the pace from there on changes; a longer or shorter season reads the year of the day the run is
  in with the new length. **Always daylight** is a `ui.checkbox` row of 84 px (9 mm, docs/93) with its word inside;
  it writes `always_daylight=1` in the same file and `minimap.night` answers false at Matins, so the hour still turns
  and the bell still rings but the paper is not inverted (`minimap.always_daylight`, read by the map in
  `dungeon_o_clock.lua`). The back key releases the settings view, rebuilds the game page,
  restores the base and minimap from the view cache and presents the page clean again.
- **The diary button and the book.** **A key with the system `book` icon of 65 x 65 px (7 mm) sits to the left of the
  gear** —the mark is the `book-open` of the clipart (`tools/iconart.py`, `data/res/icons/book.png`), the same weight
  as the cog beside it (26/12/2026, the owner: *«usa una icona de fontawesome, o l'icona de l'app reader EPUB
  reduida»*). **The counters stop where the book begins**: `hud.page` leaves the two keys of the corner out of the
  canvas of the numbers, because a canvas that reached under the book painted its paper over it every time the hour
  or a number of the run was rewritten. The key is unframed like the gear, and it opens the diary of the run
  (`diary.lua`): one page for every day of the game, the index of the days that have something written, a calendar
  of their real dates and the missions of the run. **A swipe turns the
  page** (left is what comes next, right what came before, like the pages of a list of the system): **first the pages
  of the day that is open and then the day itself** —a day whose sentences do not fit in the paper goes on in the next
  page, `diary.pages_of` measures them with the same breaking a `label` draws and the paginator of the system
  (`ui.dots`, the box of 37 px, docs/92 §27) stands at the foot of the day showing how many there are and which one is
  on the glass; with one page it draws no ball at all— and the three bookmarks
  under the header go to the index —a `ui.list` of the days, each row a `ui.list_entry` of 9 mm—, to the calendar,
  a `ui.month` of the real month with a dot under every day that has a page, and to the missions of the run. The
  index and the calendar share the first row; the missions have the second one whole, because a word of eight
  letters does not fit in a third of the paper at the scale a person reads (docs/93). Tapping a date of either of
  the first two opens the page of that day, and swiping in the calendar turns the month. **The missions** (30/12/2026,
  the owner: *«Crea sección nueva al diario, la lista de misiones (marcadas como completadas o no), el pas actual i
  els passos que queden para completarla»*) are a page of their own: the heading `Missions` at scale 5 and, for
  every mission the run carries (`missions.list`, oldest seed first), one sentence with the mark of done or not
  (`The Rope of the Sign is done.` / `… is not done.`), the step it is on (`Now: Find the chest in the cellar.`) and
  the steps left to do (`- Open the chest with the Iron key.`), all of them from `missions.steps` —the good the giver
  asks for, the key out of his hand, the chest of its room and its lock—, wrapped and paged as the entries of a day
  are (`diary.mission_pages`, the paginator of the system at the foot and the swipe turning the pages of the
  missions); a mission with nothing left says `Nothing is left to do.`, one known only by its saved state says
  `Walk into its room to see what is asked.` unless it is already done, and a run with no mission yet says so. The
  back key goes back from any of the three to the page, and from the page to the game. **The game writes the book as the run goes**: the room a knight walks into
  for the first time (`diary.place`, once per room and once per run), the first room of a new run as the opening line
  («The journey begins in the …»), the mission giver and the shopkeepers spoken with (`script.social.open`, once a
  day), the mission key received (`missions.give`) and the mission chest opened with what it held (`missions.tick`).
  Every entry is one sentence of at most 96 characters on the page of the day it happened, and the entries are kept in
  the order they were written; the page is a `ui.label` per entry with `lines = 0` at scale 4 (2.5 mm, docs/93). **Every
  line says the canonical hour it happened in** (`minimap.hours`, the office that was ringing on the board when the
  game wrote it), in front of the sentence and in the words of the clock of the game —`Terce: You discovered the
  guardroom.`—; an entry of a board with no clock has no hour and shows the sentence alone. **The head of the page is `Day N` at scale 5** with the date in words under it at scale 4 (one
  line of each: the two in one label cut the year off with `...` on this width). **The entries are the run's**: they travel in `game.txt` as `diary=day|hour|text;…`, a new game
  starts with an empty book, and the oldest entries go past two hundred so the file has a ceiling. A row written
  before the hour was said is `day|text` and is still read whole, with no hour to show. The real date of a
  day is counted from `day_at` (the first Matins of the run) with `minimap.day_hours`, the two in milliseconds as the
  clock of the run counts them and in seconds for `time.date` (a date asked in milliseconds lands some fifty thousand
  years ahead), so it follows the length of the day the settings have; a board without an hour has no dates and the
  calendar stays on the month of the day it is.
  The view is in the `state` session as `page=diary` (layout `v16`) and the shape of the book —tab (day, index,
  calendar or missions), day, page, year and month— in the `diary=` line of the same block, so it comes back as it
  was left.
- **The manuscripts do things and the books are read** (30/12/2026, the owner: *«Els pergamins poden fer coses.
  Transportar al jugador, fer-lo tenir una visió. Matar tots els enemics de la sala. Omplir de vida... Cada manuscrit
  te un "use" i un "read" que explica que fa»*): every scroll of the catalogue carries its `use` —the fire that burns
  every enemy of the room the knight stands in (`items.lua`, `burn_room`, and the burnt count as slain of the run
  through `combat.count_slain`), the ward that mends him to his full health, the storm that carries him to the
  nearest door or stair of the room (`battle.lua`, `combat.carry`, which starts the walk of a tap, turns the knight
  to the way of the ride on the first step and takes the clock of the step back when he arrives), the frost that
  freezes the room
  and the vision— and a `read` that says in one sentence what it does when it is read. **Every manuscript of the
  catalogue has its `read` and every scroll its `use` (the healing one mends through the `heal` of a consumable),
  and the scrolls of fire, frost, storm, ward,
  wayfinding and the sealed one lie in the rooms** (`kOrder` in `items.lua`), not only the three of the draw of
  before, so the effects are found in a run. **The menu of a drawer slot
  carries a `Read` first** when the item has something written on it (`items.readable`) —three replies are three
  rows of 86 px (9.3 mm) in a card of 320 px (docs/93)—, and a book of the
  catalogue —`book_chronicle`, `book_bestiary`, `book_grimoire`, `book_journal`, `book_open`, `book_prayer`,
  `books_stack`— is not spent by the reading: it opens as a **book of pages** in the view of the diary (`books.lua`
  writes its passages out of pools of places, people, things and hours of the office, drawn by the id of the book
  and the seed of the run, so the same book is the same twice in a run and two books and two runs tell other
  things). **The leaf is the leaf of a book** and not a page of the diary: `diary.open_book` is the mode `book` of
  the page, with the double rule of the cover, the spine at the left edge, the title in the head at scale 5 (a long
  one takes two lines instead of being cut), the passage of the leaf, and at the foot `Page 2 of 5` at scale 3
  over the paginator of the system; the swipe turns the leaf, the back key closes the book and no bookmark of the
  diary lies over it. **The seven books lie in the rooms too** (30/12/2026): they are in the draw of the floor
  (`kOrder` in `items.lua`), so every book of the catalogue is read in a run and not only the three the missions
  hand out —the reward of two stories and the object of another—.
- **The ring around the knight is picked up** (30/12/2026, the owner: *«Els objectes de la vora (1 quadrat) es
  recullen automàticament, no cal passar just per sobre»*): `items.collect` takes his own cell first and then the
  four cells at a square of distance, one per call, only the ones that are floor and in his own room, and a dropped
  item stays until he steps away.
- **The knight swings at no one of the house** (30/12/2026, the owner: *«No pots atacar a NPC amigables ni
  neutres»*): `script.is_attackable` refuses every neutral or friendly character, so no tap, no auto attack and no
  cycle of targets of the fight points at the townsfolk, the guards or the animals.
- **The gaol of the run** (30/12/2026, the owner: *«Que els presoners es puguin alliberar i marxin corrents per
  fugir de la sala a la porta mes propera. Cada presoner alliberat es trobarà als jardins del castell»*): the
  conversation with a prisoner of the cells carries the reply **Break his chains** (`gaol.lua`, `gaol.option` and
  `gaol.free`), the man is given the name he keeps from then on, and the road of the freed runs **room by room and
  in real time** (`31/12/2026`, the owner: *«els Presoners alliberats van del lloc on estàn al jardí del castell.
  Poden atravessar sales, i ho fan a temps real mentre el joc avança, si el jugador es queda quiet podrà tenir la
  visió de com arriben a destí. Si durant una visió es toca la pantalla la visió desapareix.»*): `gaol.free`
  draws a route of doors from the room of the chains to the castle garden (`gaol.route_to`), `gaol.tick` moves
  the man every `gaol.room_ms` (12 s) from one room of the route to the next —in the room the knight stands in he
  is a live prisoner who walks out by the door through `script.step` and `travel.move_to_room`, and in a room the
  knight is not in his record moves to the record of the next room (`levels`) or is put on a landing cell of the
  door—, and `gaol.entered` keeps the step of the road when he crosses a door of the knight's room. The hour does
  not bring him back (`script.hour` keeps a freed man out of his cell for good) and the record of the room read
  again (`gaol.mark`) keeps him out of it while showing him where his road is now. **The garden of the castle
  holds him** (`script.spawn` with `gaol.at_garden`): the freed men whose road has arrived walk there with their
  names, the story of the garden (`free_garden` in `res/dialogues.txt`) is his, and the gaol keeps the names in
  the `freed=` line of the save with the hour, the place of the freeing and, for a man on the road, his seed,
  step, route, arrival and whether the arrival vision was already shown. **He tells what happened to him**
  (30/12/2026, the owner: *«que no tingui rutines ok, però si que vull que expliqui el que li ha passat»*): the
  conversation of a man already set free carries **What happened to you?** (`gaol.story`), three replies of a
  chain —the place the chains were in (`gaol.where_of`, the theme of the room he was freed in), the hour the
  knight broke them (`minimap.hours`) and the run to the door and the garden—, drawn by his name so two freed men
  do not tell it the same way.
- **The visions** (30/12/2026, the owner: *«Que son les visions? escenes animátiques a les localitzacions del joc
  on el jugador no es present. Suceeixen dialegs, personatges movent-se entre sales. Lluites...»*, *«També sales
  d'altres nivells o de les catacumbes»*, *«de diferents tipus, normalment un event rellevant a l'historia de la
  partida»*, *«bombolles»*, *«Les sales de les visions son reals i els personatges que hi surten també»*): the
  knight still in the same cell for a minute (`visions.still_ms`) or the bell of the hour (`mini.hour` changed)
  covers the page with **a room the run has found, where the knight is not**. The room is `make_room` over a
  record of `levels` —its theme, its size, its seed— with the doors the world gives that room, built and
  decorated with the game's own `room_gen.decorate`, in tables of its own and never the room the knight stands in
  (`places_of`). **The drawing of every room is not kept in memory**: a copy was 7 KB a room and the arena of the
  app is of two megabytes (a level of twenty rooms filled it), so the room is made again when the vision comes and
  thrown away when it closes. A room of another level has no doors in the world and comes without them. **The
  figures are the ones the record of that room holds alive** (`people_of`, `monsters_of`): the people with the
  name the run gave them and the beasts of the place, the very same cells and variants the room has. **The scene**
  is one of
  three (`make_plan`): a **talk** (`plan_talk`) of two of its people, with the bubbles of their `dialogues.txt`
  entries (`kDialogue.root`) and the news of the day (`kNews.node`); a **crossing** (`plan_cross`) of one of them
  who goes out by a door, and the room of the other side —also a room of the run— comes behind him; or a
  **fight** (`plan_fight`) of two of its beasts, that strike and take the blow in turns. **An arrival of a freed
  man** (`plan_arrival`, `garden_place`) is the first scene when one has just reached the castle garden: the man
  walks in by the garden door of the room he came from to the middle of the garden, saying `I came out by the
  door and walked here.`, and `gaol.told` marks the arrival shown. **A vision of the bell is
  a change of routine** (`plan_routine`): a person of a room the knight is not in who takes the task of the hour
  and leaves the one of before (`script.act` between the two hours) —out to the fields, home, to pray, to
  sleep— and walks for it inside the room or towards its door, with the words in the bubble (`kRoutineWord`).
  **The most of the time the scene of the still knight is a story of the run** (two in three): the freed man of
  the gaol in the garden of the castle telling what happened to him (`gaol.story`), or the giver of the mission
  in hand in his room, with his hour and the step the mission is on (`missions.steps`). The camera walks after
  the first figure and stays inside the room; the bubble of a talk is a box of paper ruled in ink at the foot of
  the panel, the words at scale 4 (`ui.text_width` breaks the lines) under the name of the speaker, and the place
  has its name written at the head. It lasts twelve seconds (`visions.duration_ms`), **a tap on the screen during
  the vision closes it** (`mini.swallow` is false in that frame, `visions.tick` calls `close` and the room comes
  back) (`31/12/2026`), comes no closer than forty seconds of the last one (`visions.rest_ms`) and comes not at all
  with a monster within five cells, from a view of the map, the settings or the diary, with the knight dead or a
  fight running. **The scene is a panel and not the whole glass**: a `du` of seven eighths of the page goes up as
  a `gc16` (docs/50), so the control of 508 x 720 px keeps a third of the page clear and the frames of the vision
  are partial updates of the ink, with the frame of the panel and the bar of its time drawn by the control
  itself. When its time is out the control is released, the room comes back as it was and the run goes on.
- **Difficulty and the generators.** The chosen difficulty reaches the generators: `dungeon_gen.make_world` and
  `make_catacombs` scale the room plan by `room_delta` (Debug −2, Easy −1, Normal 0, Hard +1, Insane +2),
  `room_gen.decorate` scales the carved shape of the room by `shape`, `script.enemy_wanted` shifts the monster
  count by `enemy_delta` with its own floor and cap (Debug 0; Easy −1 cap 2; Normal unchanged; Hard +1 cap 4;
  Insane +2 cap 6; peaceful rooms stay empty). `Normal` is the old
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
- **Coins, drawer and shops.** The purse is drawn **over the bag box**, at scale 3: the `coins` mark and the
  number, in the air the page leaves between its ground and the 2 x 2 grid of slots, so it takes no line from the
  head (`hud.lua`). `items.lua`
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
  goods too. **The goods of the stories** (28/12/2026) are the rest of the sheet of `items.tpk`: some eighty goods
  —`amulet`, `apple`, `barley_sack`, `bellows_patch`, `bone`, `book_bestiary`, `book_grimoire`, `book_journal`,
  `book_open`, `book_prayer`, `books_stack`, `bottle_perfume`, `bucket`, `candle_tallow`, `censer`, `chalice`,
  `charm_bag`, `charter`, `chisel`, `coffer`, `coin_pouch`, `coin_stack`, `compass`, `contract`, `crystal`,
  `deed`, `flour_sack`, `gold_ingot`, `gold_ring`, `hammer`, `herb_pouch`, `idol`, `inkwell_quill`, `lantern`,
  `leather_roll`, `ledger`, `letter_folded`, `letter_sealed`, `lockpick_set`, `map_fragment`, `map_rolled`,
  `medallion`, `oak_plank`, `onion_bunch`, `orb`, `orb_royal`, `parchment_folded`, `powder_pouch`, `relic_bone`,
  `reliquary`, `retort_small`, `ring_royal`, `saint_medal`, `saw`, `scepter`, `scroll_blank`, `scroll_case`,
  `scroll_sealed`, `seal_impression`, `seal_royal`, `seal_wax`, `sigil_stone`, `smelling_salts`, `spyglass`,
  `staff`, `stew_bowl`, `strongbox`, `sword`, `talisman`, `timber_beam`, `tinderbox`, `token_abbey`,
  `token_guard`, `token_merchant`, `vial_poison`, `wand`, `wax_stick` and `writ`— stand in `kCatalog` and **not
  in `kOrder`**, which is the draw of the floor: what a room's pickups offer does not change, and these goods
  come from the missions —the giver's room and the chests— and from nothing else. `Use` consumes an item and applies its effect; `Drop` leaves it on the knight's floor cell,
  where it stays until collected after stepping away and coming back and survives the save (a save loaded with the
  knight standing on it does not pick it up until he steps away). A mission key
  (`missionkey<seed>1`) is a `quest` item registered by `missions.lua` with the chest-key sprite of its story
  (`item_key_chest` by default, `item_key_room`, `item_key_gold`, `item_key_iron`, `item_key_rusty` or
  `item_skeleton_key`): it cannot be dropped or selected in a trade (`items.droppable` is false and
  `trade_quote` refuses it with `That is needed for a task.`), its `Use` only says where the chest is
  (`Chest key: the chest of the <room>.`), and it is consumed when its mission chest opens.
  **A new run starts with provisions and the floor feeds more than it trinkets** (26/12/2026, the owner: *«Posa
  més menjar quan generis una nova partida perquè el jugador pugui recuperar vida»*): `items.new_run` fills the
  first two places of the drawer with `bread` and `ale` (`kProvisions`), and the draw of the second pickup of a
  room repeats the three foods of the catalogue (`kFood` —`bread`, `ale`, `cheese`— three times over the thirty of
  `kOrder`), so a room hands out a loaf more often than a goblet: a food is one point of health on a knight of six,
  and with the plain draw one pickup in ten was food. In the wood the pack carries no tableware and the draw walks
  to the next `drawable` item, so the food of the floor is of the rooms with plates. The game page shows the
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
  (`missions.lua`, described under *The mission generator*). An existing NPC in a reachable room is the giver,
  and when the room holds several people of that kind the one on the first cell is the keeper of the mission —
  the only one with the `?` and the option — while the others only talk; while the mission is offered or given and that NPC is awake, its talk bubble stays visible even outside its
  usual dialogue window, and the dialogue gains an `Ask for the chest key` (or `Ask about the task` / `Ask for
  the key again`) option before `Farewell` and, on a shopkeeper, before `Buy` and `Sell`. Choosing it hands over
  the mission key if the drawer has room; a story with a `needs_item` first asks the player to bring that item
  (`Bring me <item> first.`) and consumes it when the key changes hands — a full drawer with the good in it still makes the exchange, because the good leaves its slot. The story text of the mission (its title, ask, give, remind and open lines) rides in
  those replies, shown whole by the social sheet sized to the reply node, so the mission tells a small tale about the giver's room and the item it wants. The target room
  holds a `chest` cell object placed on a free floor cell, drawn dynamically so the cached ground
  never keeps it. **The key is read in the drawer**: it is a quest item, so it can be neither dropped nor sold,
  and it carries `use = 'quest'` and the name of its chest's room — tapping its cell opens the menu with `Use`,
  which answers `Chest key: the chest of the <room>.`. The save keeps only the seed of the mission, so a run
  loaded in the catacombs asks the surface world for the mission again (`missions.restore_key`) and registers
  the key with its room before the drawings of the room are made. Walking onto the chest without the key says it
  is locked; with the key it consumes the key, opens the chest, grants its reward (coins or a catalogue item,
  depending on the story) and marks the mission done; the chest open line adds the story's `open` sentence. The
  key leaves the drawer before the reward enters it, so an item reward always finds its slot. Mission state and chest
  cell are saved in `game.txt` as the optional
  `missions=seed:state,r,c;...` line; old saves without it generate a fresh mission when their room is built.
- **The people who cross the doors** (31/12/2026, the owner: *«Els NPC amigables poden canviar d'habitació durant el
  joc»*): a friendly (neutral, non-monster, walking) character of the room can take a *travel goal* to a
  neighbouring room the run already knows (`levels` keeps its record). He walks to the door that opens onto that
  room and, at the portal cell, leaves the room: `travel.move_to_room` puts his record (`enemy.record`) into the
  target room record at a free landing cell of its door (the band the room decorator reserves, not the portal or
  its foot) and marks him `moved_to`; `script.step` hides him at the door and the entry file takes the crossed
  ones out of the room list with `script.take_crossed`. The trip is saved with the run (`levels.txt`), so the room
  of the other side holds the person when the knight walks in. **Who travels**: at a turn of the hour
  (`script.hour(..., true)` → `travel.plan`), in a peaceful room up to two armed soldiers (`town_guard`,
  `castle_knight`) march to a neighbouring room whose record has a living monster; a room in conflict
  (`travel.incoming`, called by `script.populate`) calls the armed neighbours of its doors (up to two) into its own
  landing cells; and at some turns one other person of a peaceful room (not a sentry, not a shopkeeper, not the
  giver of a mission still offered, which `travel.pinned` keeps at his post) takes an errand to a safe neighbour,
  preferring a theme of his trade, or visits any safe neighbour. There is no other event: a person already
  travelling, fleeing, hiding (`gone_hour`), sleeping (`visible` false) or an enemy of the knight is not sent, and
  a room already in conflict keeps its people there.
- **The card of the person** (26/12/2026, the owner: *«s'ha de mostrar una imatge del interlocutor... a l'esquerra a
  dalt, al costat el nom i a la linia seguent la professió»*): the dialogue opens with a **card** at the head of the
  sheet — the **portrait** of the kind of person (`/res/npc_<kind>.png`, a picture of 16 greys of `96 x 128 px`,
  10.4 x 13.9 mm, `monk_fat` and `monk_old` being a monk) at the left, the **name** at scale 4 beside it when the
  knight has heard it (the trade while he has none) and the **trade** under the name at scale 3, the secondary line
  of the interface (docs/93). A kind without a picture keeps the empty frame of the card with the same measure, and
  the text and the buttons of the conversation follow under the card. **The mockup** is the file of the test picture
  (`res/npc_monk.png`) and the prompts of the fourteen people who can talk are `res/source/prompt_npc_<kind>_portrait.md`
  —farmer, farmwoman, blacksmith, merchant, carpenter, tavern_keeper, nobleman, gardener, town_guard, castle_knight,
  prisoner and the three monks—, each one with the exact size (96 x 128), the sixteen greys and the clothes the sprite
  sheet of that kind draws (`prompt_npc_<kind>.png`). The panel looks for `/res/npc_<kind>.png` first and falls back
  to `npc_monk.png` for `monk_fat` and `monk_old`. **The game is paused while the sheet is open**: the loop of the page
  (`dungeon_o_clock.lua`) runs `respect_tick`, `combat.update`, `update_walk`, `auto_attack` and the bell of the hour
  only when `social.is_open()` is false, so the knight, the people of the room and the office stand still until the
  conversation ends.
- **The social panel.** **Tapping a person's bubble opens a dialogue with a menu of answers**: a full-width bottom sheet with the card of the person, the NPC's line wrapped to the lines the screen holds for the node in front —its keys and its whole text, never taller than the screen— and one `ui.button` of 83 px (9 mm, docs/93) per reply from the dialogue files of `res/dialogues.txt`
  (`dialogue.lua`). A reply with a next node replaces the line and its keys with the NPC's answer and resizes the sheet to that node, and a reply
  without a next node closes the dialogue (the `Farewell` key). The entries of a speaker are chosen by hour, room
  theme and generated story place; a speaker with no matching entry has nothing to say in that hour, and when a
  room holds several people of the same kind only one of them carries the bubble at a time. A quiet (idle, settled)
  awake shopkeeper always carries a `$` bubble even when the hour has no dialogue entry, so the trade is known without
  opening him: the root falls back to his `say` line with `Buy`, `Sell` and `Farewell`. **A mission giver wears a
  `?`** while its mission is only offered (26/12/2026, the owner: *«una altra bombolla de text per indicar els NPC que
  tenen una missió que oferir al jugador»*): `script.hour` marks the keeper of the room with `mission_offer` through
  `missions.offers_at` and `enemy.bubble_symbol` answers `?`, which is the sign the bubble paints in white over the
  sprite; once the knight takes the key the state is `given`, the mark goes back to the ordinary bubble, and closing
  the panel hides it like any other. Its root gains the mission option described under *Missions and the map*; the
  mission reply is followed by `Farewell`, and a shopkeeper keeps `Buy` and `Sell` beside it. Ordinary talkers keep
  the `!` of the bubble sprite and respect shows `:-(` (the `:-(` of a mourning is painted over the mission mark);
  a walking or sleeping person shows no bubble. The panel and its keys are released and the page repainted when the
  interaction ends, on the next tap outside the interaction and when the page is released; **closing the panel hides
  the bubble it was opened from**: an ordinary NPC's `want_talk` is cleared (and its `bubble_text` with it), while a
  shopkeeper keeps `want_talk` true so his `$` trade bubble remains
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
  a new full-page view of the whole 6 x 5 plan below a header band: the same visited room footprints,
  internal walls, door openings, staircase marks and current-room enemies as the circular minimap, scaled to fit the
  page and clipped to the map area. The knight is drawn at his actual cell inside the current room as a large target
  mark (paper halo, double ink ring, centre disc and four clipped arms), so his position is unmistakable. The
  header band carries the system `back` key with the title `Map` at the top left. Opening releases the game page,
  clears the whole page and presents the map clean; the game is paused and taps outside the back key are ignored
  while the map is open. The back key releases the map page, rebuilds the game page, restores the base and minimap
  from the view cache, and clears and presents the whole page clean again. Resizing while the map view is open redraws it at the new size.

## The generator

Every dungeon plan is generated from a seed with a small deterministic linear congruential generator (`next_seed` /
`make_rng` in `zone_gen.lua`), taking the high 16 bits of each step for the result. The previous dungeon seed is the
modular inverse step (`prev_seed`), so going up and returning down restores exactly the same dungeon. Every plan
uses the same five design stages for a room: choose the room type (room, corridor, catacomb or forest), choose its
size, place the floor, place the walls and portals, cut the irregular footprint, and place the decoration. The plan
is fixed around the forest walk between castle and catacombs; the seed chooses the theme pool, the room sizes and
footprints, which two to four of the ten catacomb links become corridors and the room seeds; only the current room
or corridor is built.

### The dungeon generator

**The generators run in cascade**: the game generator makes the list of requirements of the run, asks every zone
generator for its zone with the params that concern it, and the zone generator calls the generator of every room.
Three files, one per step:

- `game_gen.lua` (**the game generator**): `requirements(seed)` builds the list of what the run needs — the story
  of a giver kind that some fixed room spawns, the giver character, the giver and chest locations and the objects of
  the story (the item the giver asks for, the key and its reward). It shuffles the theme pool, calls
  `zone_gen.generate(zone_id, params)` for the forest, castle, abbey and catacombs zones telling each one the fill
  themes it owns and the requirements addressed to it, joins the zones with direct doors at their shared boundaries
  and checks the plan: every room reachable from the start (room 15), two independent ways to the exit (room 6),
  the king's hall always opened from the royal garden (`garden_before_hall` in `zone_gen.lua`) and the cells of
  every zone joined side to side (`zones_contiguous`).
- `zone_gen.lua` (**the zone generators**): one generator per zone — `forest`, `castle`, `abbey`, `catacombs` and the
  underground `catacombs_floor`. A zone generator owns the cells of its zone and the fixed rooms laid out in advance
  (the specific and secondary rooms below), takes the fill slots from the theme pool in room id order and calls
  `room_gen.plan(room, params)` for every room; then it joins its own rooms with doors and, in the catacombs, with
  two to four corridor levels between them. The catacomb floor generator makes a 3 x 3 labyrinth of prison,
  catacombs, ruins and traps rooms joined by a spanning tree of doors and the rest of the edges.
- `room_gen.lua` (**the room generators**): one plan generator for every room type — every design of the
  specific and secondary rooms and every role of the fill themes (`corridor`, the village, farm, river, mountain,
  shrine, ruins, traps, alchemist, workshop, study, tower and the rest), plus the floor roles `prison`, `ruins`,
  `traps` and `catacombs` — which sizes the room; `room_gen.accept` answers the requirements the zone generator
  offers it (the giver goes to a room whose role spawns its kind, the chest to a different room of at least 30
  cells).

The fixed rooms of the four zones, with a shape rule and a dimension range:

- **Forest:** the `forest_clearing` specific room (`forest`, 13..15 by 11..13) and its four secondary rooms:
  the `tavern` (10..12 by 8..10) directly above the clearing, `walled_garden` (`garden`, 19..21 by 12..13, the long
  garden of the forest, turned to 12..13 by 19..21 when the clearing lies above or below it), `deep_wood`
  (`forest_deep`, 20..22 by 14..16 — the deepest room of the dungeon) and the farm stable (`forest_stable`, the
  `stable` design, 10..12 by 8..10, between the deep wood and the tavern).
- **Castle:** the `kings_hall` (`castle`, 14..16 by 12..14), the `dining_hall` (`castle_feast`, 11..13 by 8..10),
  the `great_library` (`library`, 19..21 by 13..15, the great hall above the dining hall), and the secondary
  `castle_garden` (`parterre`, 11..14 by 10..12), `castle_stable` (the `stable` design, 10..12 by 8..10),
  `guardroom` (`castle_guard`), `royal_chapel` (`castle_chapel`, a design of its own, 9..11 by 8..10) and
  `royal_chamber` (`castle_chamber`).
- **Abbey:** the six abbey rooms: the `scriptorium` (11..13 by 8..10), the `cloister` (`abbey_garden`, 10..13 by
  9..11), the `refectory` (11..13 by 8..10), the `abbey_kitchen` (9..11 by 8..10), the `abbey_church` (10..13 by
  9..11), and the secondary `abbey_dorm` (10..12 by 8..10) in the cell above the row-five chain.
- **Catacombs:** the `deep_catacomb` (`catacombs`, 10..12 by 9..11) exit with its down staircase, and the secondary
  `crypt_armory` (`armory`) and `torture_prison` (`prison`) rooms.

The second phase fills every remaining base slot from the shuffled pool of twenty-two themes (`corridor`, `dining`,
`kitchen`, `bedroom`, `barracks`, `prison`, `chapel`, `library`, `armory`, `forge`, `village`, `farm`, `river`,
`mountain`, `shrine`, `ruins`, `traps`, `alchemist`, `workshop`, `tavern`, `study` and `tower`), skipping the roles
already reserved by the architect (including the fixed tavern). Every fill theme has its own room generator and size
range (the corridor strip is 8..12 by 5..6), and the zones, tiers, designs and dimensions are printed by the probe
as `architect` and `arch room` lines. The tests
`test_the_dungeon_o_clock_architect_designs_zones_and_shapes` and
`test_the_dungeon_o_clock_architect_fills_remaining_rooms` check the zone layout, the specific and secondary rooms,
their shapes and the fill-only slots.

1. **A 6 x 5 room plan with forest zones, castle wing, abbey quarter, catacombs and corridor levels.** The plan is
   fixed around the starting elements: `forest` (13..15 by 11..13) at the left of row three as the start room, the
   `tavern` (10..12 by 8..10) directly above the clearing with a door from the start, the long `walled_garden`
   (19..21 by 12..13) to its right and `forest_deep` (20..22 by 14..16) left of the tavern, the `kings_hall`
   (14..16 by 12..14) on the far end of the garden's long side with `library` (19..21 by 13..15) above the dining
   hall as the great library, six fill slots in row one and (4, 2) in row two plus the rightmost cell of row three,
   and `catacombs` (10..12 by 9..11) at the top-right as the exit with the down staircase. The second column holds
   the two stables — the farm stable (`forest_stable`, 10..12 by 8..10) between the deep wood and the tavern, and
   the castle stable (`castle_stable`, 10..12 by 8..10) between the dining hall and the guardroom — and the castle
   parterre (`castle_garden`, `parterre`, 11..14 by 10..12) between the great library and the clearing.
   **The cells of a zone stand
   together**: the four zones are four pieces of the plan joined side to side — the forest left of the middle, the
   castle above the abbey and beside the wood, the abbey along row five and the catacombs the top row and the
   right end — and no room of one zone sits between the rooms of another (`zones_contiguous` in `zone_gen.lua`,
   asked by `check_plan`). Row four holds the castle wing
   `castle_feast` (11..13 by 8..10), `castle_stable` (10..12 by 8..10), `castle_guard` (8..10 by 6..8),
   `castle_chapel` (9..11 by 8..10) and
   `castle_chamber` (9..11 by 8..10), chained to the right with the chamber under the king's hall, and the abbey
   dormitory `abbey_dorm` (10..12 by 8..10) in its rightmost cell. Row five is the abbey quarter, from the fill
   slot at its west end: `abbey_scriptorium` (11..13 by 8..10), `abbey_garden` (10..13 by 9..11),
   `abbey_refectory` (11..13 by 8..10), `abbey_kitchen` (9..11 by 8..10) and `abbey_church` (10..13 by 9..11), each
   linked up to the row-four room above
   it. The catacombs own the first row, the three mid cells under its right end and the rightmost cell of the third
   row; the adjacent pairs across the zone boundaries join the forest, the castle, the abbey and the catacombs —
   the clearing to the castle parterre and the guardroom, the garden to the royal chapel, the guardroom to the
   cloister and the chamber to the abbey dormitory and the kitchen. Eleven catacomb links join its rooms inside the zone and two to four of
   them become an extra corridor level (6..9 by 5..6 horizontal or 5..6 by 6..9 vertical — never square, so the long
   axis always says how the corridor runs, with a carpet lane and a colonnade on each side) with a door at each end
   on the same lane, in the catacombs zone. **Every door sits on the axis of the room it opens from**: `door_h` and
   `door_v` of `zone_gen.lua` put it on the middle lane of that room (the row `(h + 1) // 2` for a door on the left
   or right side, the column `(w + 1) // 2` for one on the top or bottom), so the way from the middle of the room to
   the door runs straight and the design is composed round its doors. A side can hold more than one door:
   `side_lane` steps the second one two cells aside (and the third two the other way), always one cell clear of the
   corners, so no two doors share a cell and each one keeps its own passage in. Every adjacent pair of the grid is linked: the
   zone generator opens the rooms inside its zone and the game generator opens the rooms across the zone
   boundaries. The plan has 32 to 34 levels
   (the 30 base rooms plus 2 to 4 corridor levels) and about 104 doorway entries, and 26 of the 30 base rooms have
   three or four doors. The main route runs forest start, walled garden, the catacombs entry beside it, the fill
   rooms and the deepest catacombs; the tavern opens directly above the clearing, the deep wood above the
   tavern, the clearing opens the castle parterre and the guardroom, the garden opens the king's hall at the far end
   of its long side and the royal chapel,
   the king's hall opens the castle wing in a chain to the right, and the wing opens down into the abbey quarter.
   **The garden is always the long garden and the king's hall always follows it**: `room_walled_garden.lua` reads
   the sides of its cell from the zone generator (`E.sides`), and the side the clearing lies on decides which way
   the long axis runs, so the way in from the clearing is the long way through the garden and the king's hall
   closes the other end of it; the layout counts its rows and bays from that way (`longs`), so the garden reads the
   same in either orientation. The plan check refuses a plan whose hall has no door to the garden. Every room is
   reachable from the start (room 15) and the exit (room 6) has a route from it. Each room
   has its own deterministic room seed derived from the dungeon seed and its id.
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
   and fallen logs in place of furniture, and it has open boundaries with wooden fence gates on the doors. The
   clearing is a via crucis: four straight dirt arms come from the middle of the four sides and meet at the
   crossroads; the four doors of the clearing stand in the middle of the sides, at the end of each arm and on the
   edge of the room and the entrance is the middle of the north side. **The clearing carries no signpost**: the five
   posts with their information bubbles were removed on 26/12/2026, and the arms, the plaza and the trough of the
   garden are all that stand beside the ways. The path mask of every tile includes
   every neighboring path tile, so the arms meet at the
   crossroads; the crossroads is a cobbled plaza
   five cells square with a piece of its own in the middle drawn per room (a stone basin, an open or a roofed well, a
   column, a brazier or one of the nine castle statues). **There is no gatehouse or other masonry on the forest
   surface**: the castle is reached through its
   path gate and the dungeons only through the stone arch into the ruined catacombs, where broken columns, rubble and
   bones frame the down staircase. The garden and
   the deep forest continue the dirt path between their fence gates and the stone arch into the catacombs; the deep
   forest also carries broken ground, fallen logs, dead trees, skulls and bones near the arch. The garden uses ploughed
   fields, crops, hay bales and a well; the deep forest uses leaf litter, roots and dead trees. The castle uses slab
   floors with columns, feast tables, thrones, banners, fireplaces and armour, and wears the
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
   there to every door is painted with `path_dirt_edges_*` tiles and protected from props; garden and deep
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
   or next to another cabinet, never in a wall corner or against a front wall that would hide them; nothing
   hangs on the wall behind a cabinet, a bookcase or a shelf, and door
   approaches keep a three-cell clear landing, and **a bay of columns or a window is architecture**: the blind
   arcade, the lancet, the oculus and the niche of the lavatorium keep their floor cell empty and their bay bare, in
   every room and for every prop — the furniture of a layout as much as the stores of the scatter — and nothing
   hangs on them either (the owner: «els murs que tenen columnes o finestres no poden tenir res posat davant, cap
   sala ho pot fer»): `free_cell` and `wall_ok` of `room_gen.lua` refuse them, so no generator has to remember the
   rule. **A statue stands against a solid bay**: the figures of the sheets (eleven sprites: the nine
   `castle_statue_*` of saint, knight, king, queen, lion and bust, plus `statue` and `garden_statue`) are drawn
   planted on the floor, so in the middle of a room they hang in
   the air (the owner, on the two saints of the abbey church: «que fa això penjat del no res? aquests objectes han
   d'anar a paret sólida»): `place` refuses a statue on a cell whose wall is not plain ashlar — the bay a fireplace
   asks for — and in front of a bay of columns or windows, so the layouts ask for the plain bays of the wall
   (`wall_piece`), and the open rooms (a court, a plaza, the garden) keep their statues in the middle of the place,
   where a figure belongs. The chancel of the abbey church puts its two saints that way: on the plain bays of the
   north-east and north-west walls, never on the floor of the nave. And every solid placement is
   still accepted only if the breadth-first search reaches every walkable cell for the knight and every
   skeleton-reachable cell for the skeleton graph; in open rooms the protected path cells belong to that graph,
   while portal cells do not. Closed rooms cut away any free corner pocket that protected door or stair cells would
   isolate, so the skeleton graph stays one region, and floor paints leave protected cells untouched.
   - **Castle (throne hall)** — `layout_kings_hall`, the room's own generator in `layouts_castle.lua`, the audience
     room of the castle and not a dining hall: the Gothic throne sits on the top wall over a carpeted dais three
     cells deep, and **the colonnade runs from the dais to the front wall**: a column on each side of the aisle every
     two cells with a candelabra or a brazier between them, a king statue at the head of the left line and a queen
     statue at the head of the right, a lion statue on each side of the dais and a candelabra at its corner, and a
     heraldic runner tracing the aisle from the front of the room to the dais. **The throne's wall** carries the
     great tapestry behind the throne and a `curtain_ne` hung on each side of it. **A door is the only arch of the
     hall**: an `arch_ne`/`arch_nw` hung on a bay without a portal read as a way out that did not exist (the
     owner: «cap porta al final de la sala sense sortida!»), so the walls carry no arch of their own and the only
     ones are the doors the plan opens.
     **The side bays**: a lion of the palace, a royal coffin (`coffin_closed_ne_sw`), a chest, a `cliff` and the
     crates of the court stand down the middle of every bay wide enough for them with a crates pair at its head; a
     saint and a bust stand against a wall whose bay leaves room to walk beside them and the two knight statues of
     the household guard the front corners, and every bay of both walls still free carries a banner, a tapestry or a
     shield with a torch, a sconce or a lantern between them, a fireplace on the back wall and two on the side wall.
     **A knight of the king stands on each side of every door**, with his back to the door and looking into the
     hall: the layout marks the cell beside the foot of each door in `E.areas.guards` with its facing `dir` (the
     cell after it when blocking that one would shut a way round, the test done with `path_exists`) and
     `script.spawn` places a `castle_knight` on each one, so the knight walks into the hall between them; a guard
     posted that way is a sentry and holds the cell at every hour.
     **The audience:** a merchant stands on the dais before the throne and a dense block of six of the king's
     knights — three across, two deep — stands in formation on the aisle behind him, all of them looking at the
     throne; the layout marks those posts in `E.areas.court` and `script.spawn` places them as sentries too, so the
     formation holds its cells at every hour, counting them as
     part of the crowd of the room.
   - **Corridors:** the corridor strip is five or six cells wide, so a carpet runner follows the door lane (both
     end doors share it) and a colonnade stands on both sides every two cells, one cell in from the walls, with the
     row in front of the lane left clear to walk; braziers mark the route on the outer rows, banners, tapestries,
     torches and lanterns hang on the walls, and only passable skulls, bones and rubble lie between the columns.
   - **Dining hall:** `layout_dining_hall` in `layouts_castle.lua` gives the feast hall of the castle its own generator, the same
     way the king's hall has one: **the lord's high table** stands on the top wall over a band of carpet with the
     great fireplace behind it — a chair on every seat along its front and a goblet, a candelabra or a silver plate
     on every cell, the roast in the middle — and a candelabra (a brazier when that cell is taken) beyond each end;
     **the heraldic runner** of the aisle leads from the front wall up to it; **the long trestles** of the
     household stand in rows every four rows either side of the runner, set with roast, bread, cheese, fruit and
     candelabra and a `bench` on each side of every seat; sideboards, display cabinets and shelves serve along the
     top and left wall, the wine tun, the barrels, the crates and the firewood stand on the right and at the foot,
     a floor urn marks each front corner, and tapestries, banners, shields, curtains, weapon racks, torches, sconces
     and lanterns dress both walls. The floor is `floor_wood` — the checker of the old feast role is gone, as it is
     in the king's hall — and the aisle and the box of the tables are marked in `E.areas`.
   - **Royal chapel:** `layout_royal_chapel` in `layouts_castle.lua` is the chapel of the castle's wing (role
     `castle_chapel`, design `royal_chapel`; the fill theme `chapel` and the abbey church keep `layout_chapel`):
     **the sanctuary** stands on the top wall — the `altar_candles_nw_se` on a carpeted dais with the book, the
     goblet and the candelabra on it, under a `curtain_ne` hung as its dossal and one hung on each side of it — with
     a saint on either hand, the lectern of the office beside it and a candelabra beyond each corner; **the nave**
     is the colonnade one cell in from each wall, a column every two cells with a candelabra or a brazier between
     them, and the kneelers of the household (`kneeler_chapel_se`/`_sw`) in two blocks either side of the heraldic
     runner, one row in two so the nave is walked all over, the cell of the wall left open; the entrance has the
     basin of the chapel beside the runner and a knight of the household at each front corner, the founder's tomb
     (`sarcophagus_effigy_ne_sw`) lies in a side bay and a floor urn marks a front corner. The floor is the
     castle pavement (`floor_slab_c`/`_b`/`_a`): the crown mosaic and the checker of the old role are gone, because
     the mosaic drowned the furniture of a room this small, and the dais is the plain bordered carpet with the
     heraldic runner down the nave. The `altar` and `aisle` areas are marked in `E.areas` for the office of the
     monks (pray, sing, kneel, walk).
   - **Kitchen:** a workbench with kitchenware leads against the top wall, stocked and empty shelves and cupboards
     line the top and left walls, barrels, crates, boxes, a trough, grindstone, handcart, spinning wheel and pots hold
     the bottom and right walls, and sacks, baskets, mortar and straw rugs sit near the work area.
   - **Bedroom:** four-poster beds stand against the top and left walls with bedside tables, wardrobes, armoires,
     chests of drawers and linen cupboards along the walls, curtains above the beds and a round castle rug in the
     middle.
   - **Barracks:** bunks line the top and left walls, a map table with stools, maps, dice, coins and tankards anchors
     the room, weapon racks, armour stands, dummies, targets, crates, barrels and chests fill the walls, with banners,
     shields and crossed halberds above.
   - **Crypt armory:** the armory role is the vault of the dead of the house, kept as its armoury, and it has a
     layout of its own (`layout_crypt_hall` in `layouts_extra.lua`, which replaced the shared `layout_armory`): the
     closed stone tombs of the brothers down the north-west wall one cell in two with a heap of bones beside each,
     the founder's effigy on the wall row at the head of the room, three suits of armour and the dummy of practice in
     the right quadrant, the bench of the armourer with his anvil and the millstone in the left one, the chests and
     the barrels of gear along the north-east wall, and the racks of weapons, the shields, the banners, the skulls and
     the torches of the walls (`E.dress_wall` with `shield_ne`/`shield_nw` as the centre). Two things the room
     taught: the tombs go down **before** the effigy, because the corner cell of a carved room opens through exactly
     the two cells a tomb and the effigy would take and `place` refuses a solid prop that shuts a cell in (the first
     run of the crypt had no tomb at all and the reason took a diagnostic render to find); and the four door landings
     of the crypt eat the middle of every side, so the pieces stand in the four corners the crossing leaves and not
     in the crossing itself. The floor is the plain slab of the pack (`floor_slab_a`): the rough planks of the role
     read as a barn and not as a vault.
   - **Forge:** the stone forge stands on the top wall with bellows, trough, anvil and pot beside it, the workbench
     carries ingots, scales, mortar and candles, and storage barrels, crates, handcart, grindstone and boxes line the
     other walls over a straw rug and iron torches.
   - **Cellblock (the torture prison):** the prison role has a layout of its own (`layout_cellblock` in
     `layouts_extra.lua`, which replaced the shared `layout_prison`): three or four barred cells cut into the left
     wall and then the top wall, each with its own barred door (`E.jail_cell`, kept only if connectivity holds) and
     the list handed to the script as `areas.prison_cells`, the prisoners standing inside; the straw of the corridor
     before every barred door and the bones of what the cells keep; the post of the jailer with his table (keys of
     the block, the roll and a skull), the stool and the chest of his gear; the chamber of the question at the far
     end of the room — the rack, the iron maiden, the pillory, the brazier of the irons and the trough of water —; and
     the hanging cage, the chains, the manacles, the skulls and the torches on the walls (`E.dress_wall` with `cage`
     and `chains_nw` as the centres). The floor is the cracked stone of the pack (`floor_cracked`), with the grate
     that `jail_cell` paints inside the cells, so the floor is painted before the cells are cut.
   - **Chapel:** the candle altar stands centred on the top wall with book, goblet, urn and candelabra, a checker
     runner walks the aisle, columns flank the nave in wider rooms, parallel rows of kneelers face the aisle, and a
     lectern, brazier and saint statues stand near the altar under tapestries, paintings and curtains.
   - **Abbey quarter:** the scriptorium has its own layout (`layout_abbey_scriptorium`) — two ranks of the sloped
     writing desks of the Cistercian sheet (`scriptorium_desk_nw_se`, which draws its own parchment, inkwell and
     quill) facing the aisle, a run of desks from wall to aisle on each side, the runner of the aisle up the
     middle and a bookcase and the lectern of the exemplar on the plain bays the walls leave free. The scribe
     sits on the near side of his desk, his back to the viewer (`npc_monk_sit_ne_0` and its old and fat
     brothers, the pose that faces the slope of the desk): the first drawing had him on the far side, facing the
     viewer, and the owner read it as sitting in front of the desk («els monjos a l'altra banda de les taules»).
     One desk in two keeps its scribe and the other keeps the seat free for the monk of the hour
     (`areas.seats`): without that list the hour of the reading sent its monks to sit on the floor of the aisle.
     No stack row of bookcases stands in the middle of the room as in the library: the book cupboards of the wall
     (`wall_armarium`) keep the books. The **refectory** has its own layout (`layout_abbey_refectory`) — the long
     trestle tables of the Cistercian sheet (`abbey_table_nw_se`) in two rows facing the aisle, a `bench_nw_se` of
     the shared `benches.tpk` on each side of every table (the plain `bench` of the sheets ran NE-SW, across the
     table: the owner: «els bancs estan girats»), the bread, the cheese and the water of the meal as surface items, the runner of the
     aisle and, on the plain bays of the wall, the lectern of the reader, the tuns and the baskets of the kitchen
     and the basin of the washing (`areas.wash`). The dining rows of the castle's hall could not be reused: in a
     room of eight rows the top door landing ate the first row of tables and the one table that did stand fell
     behind the front wall. The **kitchen** has its own layout (`layout_abbey_kitchen`) — the fire of the hearth
     on the plain bay of the north-west wall nearest the middle of the room (the plain bays of the north-east wall
     are the approach of the north door, so no `fireplace_ne` fits there and a brazier carries the fire when a
     seed gives no plain bay at all), the workbench of the cooks beside it over the earth worn rough
     (`floor_rough`, a two-cell patch in the corner of the fire), the millstone in the corner of the front wall,
     the trough of the washing against the far end of the right-hand wall with the water jar beside it, the
     trestle table of the brothers across the room in two runs astride the aisle with a stool on the aisle side
     of each and the bread, the cheese, the salt jar and the mortar on the boards, the stores of the house (the
     tun, the crates, the barrel) along the north-east wall from its far end, the floor of plain slabs
     (`floor_slab_c` and `floor_slab_worn`: the brick of the role drowned the tables in ink) and the straw of the
     aisle (`areas.hearth`, `areas.wash`, `areas.aisle`). Two orders matter in this room: the stores go down
     before the trough and the tables, because the wall row has only the corner cells free beside the door
     landing (the trough took the two the stores needed and six of the eight stores were left without a place),
     and the trough goes above the front row, because at row `y1 - 2` the wall of the front hides it. The abbey
     church has its own layout (`layout_abbey_church`) — the altar of the house with its own candles and the book
     and the chalice of the mass on the mensa, on the free bay of the top wall nearest the middle of the room (a
     door of the plan, a bay of columns or windows and the landing of a portal all refuse it) with the aisle
     following the altar; the choir of the office with the stalls of the monks in two ranks facing each other
     across the aisle, the second rank taking the cells of the first where a door landing leaves a hole; the lectern
     of the reading at the rood; the saints and the lamp of the house on the solid bays of the wall, never on the
     floor of the nave — a seed whose walls leave only one plain bay keeps one of them, and the lamp needs a wall
     like the statues do, because the `candelabra` of the abbey sheet is a lantern on a bracket and not a lamp of
     the floor (the owner: «aquest llum necessita una paret sólida, no pot estar en mig del no res»); the kneelers of
     the lay brothers down the nave on both sides of the runner, one row in two; the piers of
     the arcade; the plain slabs with the paved inlay of the sanctuary and the choir under the stalls, and the
     runner of the aisle from the foot of the room to the choir. The office walks the `altar` and `aisle` areas.
     The dormitory has its own layout
     (`layout_abbey_dorm`) — the row of the brothers' plain beds along the north-east wall and the left one, the
     low screen wall of the cubicles across the right bay (`wall_low_nw`, the cells behind it shut) with a bed in
     front of each of its ends, and a chest at the foot of every bed with a straw mat beside it. No bed hugs
     another one: the head of the first bed of the left wall used to cross the foot of the first of the top wall,
     so a placed bed keeps the eight cells around it free. The roofed lavatorium sits at the foot of the room with
     the basins of the wall over the beds, and the aisle down the middle with a runner, the lectern of the rule
     and the brazier. All five draw
     the `abbey` pack and mark their `altar`, `aisle`, `table`, `shelf`, `hearth`, `wash` and `bed` areas so the
     monks walk to the place of their hour. The cloister is the abbey garden described below.
   - **Library:** the great library is a large open hall cut into three sections: the **book store** on the
     left, the **reading hall** in the middle and the **alchemy room** on the right. The store is a stack hall:
     a bookcase wall against the west wall and a stack column every two columns, with a clear aisle between them
     and crossings at the main aisle and at one row on each side of it, so the two aisles of the store are
     joined and every stack is reached from a walkway. The shelf wall between the store and the reading hall
     opens on the main aisle row, and the alchemy room is closed by a wall column lined with bookcases and
     cabinets on its visible face whose body (the cell behind it) takes no step; the column is tried on the
     main aisle row first and leaves a gap there, so no walkway is sealed off. The gap is a gap and nothing
     more: the stone `arch_nw` that used to hang in it read as a way out that the wall closed (the owner: «si hi
     ha sortida, ha de tenir sortida»). The
     reading hall keeps no shelf or wall in the middle: two rows of plain oak reading tables (`abbey_table_nw_se`,
     joined end to end in runs of two or three with three-cell crossing gaps, two rows away from the main aisle),
     a candelabra on every table top with a book, inkwell, scroll, hourglass, illuminated book or flower vase,
     chairs on every clear side facing their table (the directional `chair_abbey_facing_*` sprites turn each
     chair to the table beside it, and no chair stands without a table), one seat in three a stool (`stool_wood`
     or `stool`, passable: the library marks its stools in `areas.seats` and a monk that reads or copies sits on
     one of them, the stool drawn under the seated reader, who is painted over it), and on the side that faces
     south-west a few places take the tall gothic `chair` or the `throne` of the alchemy sheet, which look that
     way by themselves. A checker rug lies under every table, a few plain oak desks with a candelabra and a book
     or an illuminated book and a scroll sit with their chair in the bands above and below the reading rows
     (never on the aisle nor beside it), a round rug under each desk, tables without chairs stand against the
     top and bottom walls, lecterns at the corners, jars, pots, a bust and a kneeler along the walls (no tree or
     bush grows indoors), loose books and scrolls (flat, walkable) beside the tables, and a runner down the main
     aisle. **The floor of each section is its own**: flagstones in the book store and in the alchemy room, the
     stone pavers of the reading hall, a paver path down the aisle from door to door, a star medallion where the
     aisle crosses the hall and a runner carpet over the aisle of the hall; the floor carries no `rug_bordered`
     and no `rug_carpet`, whose art is a black blot that reads as a hole in the floor. **Every prop of the
     layout is placed under `path_exists`** and blocking props refuse cells next to a protected one (door feet,
     stairs), so no doorway is sealed, the main aisle stays clear from door to door and every free cell stays
     walkable from every door. The alchemy room keeps the still room on top (a stocked shelf and a workbench), a
     potion table or workbench on each side of the aisle (potions, bottle rack, mortar and pestle, the alchemy
     flask, balance scale, scrolls), a brazier at the foot and a few jars, the stone pot, the basin, a barrel and
     a crate on the floor, so the alchemy bench (`table`) stands only in the alchemy room and the library tables
     and desks are plain oak. The library is a peaceful room of monks (`script.zones.library`: `monk`,
     `monk_fat` and `monk_old`): the stools of the reading tables are the seats of the readers
     (`script.seat_cell`, each monk takes a stool none other has taken), the reading band of the first table row
     is the table area for the monks that find no stool free, the shelf area is the book store for the monks that
     shelve, and the altar area is the ring of floor around the first lectern, where a monk kneels to pray. Every
     room seed lays out its own library: the main aisle wanders one row off the centre, and the joined table
     runs, the desks, the shelf mix, the potions and the rugs are drawn by the seed, so every game opens a
     different library. The smaller library (the scriptorium) keeps one reading hall: bookcases along its walls,
     stack rows facing the aisle, joined plain oak tables with their candelabras, chairs and stools down each
     clear band of floor, and tables without chairs against a wall when there is room, with its shelves rotated
     by the seed; its floor is flagstone under the stack rows, pavers in the reading bands, the star medallion at
     the crossing and the runner down the aisle; its corners carry jars, pots and a bust (never a bush), and it
     keeps its aisles like the great library.
     Only wall lights hang on the walls, and nothing hangs behind a
     shelf.
   - **The hidden passage and the old library:** the great library keeps a stairway nobody marks at the end of the
     first aisle of the book store — the `stairs_down` cell against the north wall, protected so no book nor
     table ever lands on it or beside it; the stack leaves the two rows in front of it clear, so the well shows
     from the aisle, and a wall bay closes the niche behind it when the carved corner of the room cuts the north
     row away. Its portal is a `down` stair the layout adds itself (`portals`, `portal_at`), and the app knows
     the room by its role `library`, so stepping on it goes to the **old library**: floor 0 of the under layer (`ufloor = 0`), one hall made by its own generator
     (`room_old_library.lua`, `zone_gen.build_old_library`, `architect.make_old_library`) with the two stairways
     it gives in `stair_kinds` — the arrival flight back to the great library and the flight down to the
     catacombs (`ufloor = 1`). **No flight climbs inside the old library**: it lies under the great library, so
     `stairs_down = true` on the room draws both stairways with the `stairs_down` bay and only the portal kind
     says which way the step goes. The save keeps `layer = under` and `ufloor = 0`, and `catacombs_up` walks the
     floors back one at a time until the library room of the surface world. The old library is **hostile** (not in
     `script.peaceful`, no townsfolk in `script.zones`): it draws the `abbey` pack, so `monsters.abbey` spawns
     wraiths, fallen monks and cultists, it keeps no mission (missions only live on the surface), and its layout
     (M.old_library) puts the stacks in rows every three rows with a walkway between them, the middle column a
     cross aisle, the tracks of the old stalls and scriptorium desks, a tomb, a lectern, braziers, rubble and
     bones, on the worn slabs of `kRole.old_library` with the cracked bays on the walls.
     `tools/dungeon_room_shot.py --room old_library --seed 7 --under 0` renders it.
   - **Castle wing:** the Great Hall is the `layout_dining_hall` above, served by a nobleman, a castle knight and a
     tavern keeper;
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
     `arcade_ne`/`arcade_nw` or `arcade_plain_ne`/`arcade_plain_nw` bays stands on all four edges of the garth,
     with one open bay at the middle of each side where the cross path enters and the matching corner bay at the
     north corner; the bays are arches of the shared `arches.tpk`, so a room of any zone can raise the same
     arcade. The outer walls are plain Cistercian panels
     (plain ashlar, stone benches, blind arcades, book cupboards, lancets, oculi and aumbries) where the doors open
     onto the walk; no tapestries or paintings hang. The garth always keeps its cobble cross paths and **a ring of
     clipped low hedge one cell inside the arcade**: the `hedge_low_ne` runs settle the north and south sides and
     the `hedge_low_nw` runs the east and west sides, each one block centred in its own cell and one cell thick, the
     run of the row side owning the corner cell so the two meet there at a right angle, with the cross path of
     every side open through it; the layout
     varies from room to room: the roofed lavatorium and the stone cross take the centre of the garth or the centre
     of one of its four inner quadrants, one each, so they are interchangeable; the crop beds vary between four, two
     opposite or none; the arcade uses arched or plain bays; the yew sits at an inner corner, 1..4 herb planters
     stand on the garth border strip and the flowers move; and one or two stone benches stand on the outer walk
     against the walls, never across a passage. **No prop of the garth stands on the landing of a door**: the hedge
     ring, the planters, the tree and the basin go past the rule of `place` (a solid prop beside a door is refused
     there) and write the cell directly, and that used to put six hedges and a planter on the three landings of
     the cloister (`landing blocked=7`, the doors could not be crossed); with `E.reserved` checked in `put` the
     count is 0 and the ring keeps only the runs the door landings leave. There is no sheep pen (the flock grazes
     the `field`), and the
     `altar`, `field` and `aisle` areas follow the chosen features so monks and the gardener walk to different
     places and activities.
   - **Deepest catacombs:** two rows of columns flank the aisle with braziers between them, sarcophagi and coffins
     line the top and left walls, cages, iron maidens, pillories and torture racks occupy the corners, and passable
     skulls, bones and rubble cover the floor below skull trophies, chains, hanging cages and unlit iron/wood torches.
   - **Forest and deep wood:** the wood grows in groves along the paths (`layout_forest` in `layouts_extra.lua`). The
     distance of every floor cell from the path pages is measured in breadth-first order, and the cells one step off
     the path seed clusters of two or three oaks and pines that grow one band further out, with the third band and the
     rest of the clearing seeding fewer clumps of the same size, so the
     wood stands beside the path and the floor is seen through it; a tree whose sprite would cover a path tile is not
     planted, so trees stay on the far side of the path and never hide its floor; bushes, boulders, rubble, bones and
     lone trees fill the open ground, and the feature (the dead tree in the deep wood) stands near the centre.
     **The deep wood is the great wood** (`forest_deep`, 20..22 by 14..16): its ways fork instead of crossing —
     `grid.paint_fork` joins the two farthest doors with a trunk way bent through the corner nearer the middle of the
     room and runs every other door into the nearest way already cut, and `grid.paint_path` takes a filter (`allow`)
     so the ways keep off the border of the room and cross the wood instead of hugging its edge — and the wood carries
     **every tree of `trees.tpk`** (`kRole.plants.any` and the dead tree: sixteen kinds, the nine of the wood, the
     seven of the garden and `tree_dead`, plus **the four oaks of `seasons.tpk`**, which change their crown with the
     season of the run): **one tree of each kind is planted first**, on a cell of its own away from
     the ways, and the bands grow groves of mixed trees around them because the pick is made per cell — a clump of
     one kind read as the same tree over and over —, the bands keep trees at every distance from the ways instead
     of thinning out, the undergrowth is the bushes, the stumps, the fallen logs and the young birches, boulders and
     rubble stand in the open ground, a boulder, rubble or a stump frames every door, and the dead tree of the
     feature stands away from the ways rather than at their crossing. There is no plaza and no hub in the deep wood:
     the ways branch and each branch ends at a door of the room. **The wood closes on itself**: the last step of the
     deep layout marks every free cell that is part of a clearing two cells wide (`wide`), floods the ways from the
     protected cells and fills with trees every free cell the flood does not hold, so a patch the trees have shut in
     is wood instead of bare floor nobody can walk into, and no person or monster of the spawn ever stands behind
     the wood — the spawn only sees free cells, and every free cell left belongs to the clearing of the ways. Each
     tree of the closing is planted with `E.place`, so it stops at the landing of a door instead of writing the cell
     straight and covering the way in. The
     clearing paves a 5 x 5 cobble plaza round the crossroads with its centre piece —basin, well, statue, column or
     brazier— and marks the paving as taken, so no grove, bush or bone lands on it. One of the four quadrants the
     arms leave, drawn per room, is a vegetable garden: pairs of crop columns and ploughed beds in the pack's own
     crop and ploughed tiles, a trough and a hay bale at hand, the beds marked as taken like the paving, and the
     box handed to the room as `areas.field` so the farmer works it by day. The four arms of the via crucis,
     the entrance and the crossroads are protected and stay clear, and every tree passes the connectivity test, so
     a grove never closes the way out of a free cell.
   - **Walled garden**, the royal garden before the castle: the long open garden east of the clearing, never
     carved (`shape_room` leaves the whole rectangle, so no cell is a hole), drawn with its own 68 tiles
     (`prompt_garden.md`, packed into `courtyard.tpk`). It is composed in rows that follow the ways, and since
     every door is on the middle lane of its room (`zone_gen.lua`) the ways cross in the middle of the room. The
     layout finds the crossing (the way cell with a way on all four sides) and the axis (the way that runs the
     longer of the two), and counts every cell in `along` and `across`, so the garden reads the same with the ways
     either way round. The ground is `marble_checker` on the court, `mosaic_floor` on its four corners, a ring of
     `gravel_fine`/`gravel_coarse`, `flower_border` beside every way, then three cells of bay and one alley of lawn from the third cell out: the
     first bay of each quarter is a pool (`kerb` round `water_lily`/`water_still`) and the others are parterre beds
     (`kerb` on the frame, `parterre_box`/`parterre_flower` inside), the frame counted by the rows and columns of
     the bay so a bay the room cuts short keeps its planting. A `column_round` stands on the flower border at the
     middle of every bay on both sides of the way and a `tree_cypress` on the middle of the band at every alley.
     On the four corners of the
     court stand the great `fountain`, `fountain_small` and `fountain_small_nw` (the mirror of the wall fountain,
     face to face with the way it stands beside) and a `garden_statue`. The rim is a `balustrade_ne`/`balustrade_sw` on every cell of
     the two long sides, a `low_wall_nw`/`low_wall_se` on every cell of the two ends (the mirror of the sheet's
     `low_wall_ne`, so the low wall runs parallel to the wall it lies on), a `hedge_ne` on the two back corners and
     a `hedge_sw` on the two front ones (the same clipped block on the face of the line it closes). The four
     corners go first: a rim piece blocks its cell, and with the corner still open the test of connectivity
     refuses the first low wall of the column — the corner is then a pocket that only opens through it. The door
     cells are left open — the foot of every door is protected, so no piece of the rim is placed
     there and each door keeps its passage whatever side it is on. **A soldier stands on each side of every door**:
     the layout marks the two rim cells beside the foot in `E.areas.guards` with the direction of the way, the rim
     leaves them free, and `script.spawn` places a `town_guard` on each one looking at the way (the throne hall
     posts its `castle_knight` through `script.guard_kind`), so the player walks
     into the garden between them; being posted in `E.areas.guards` they are sentries and never walk off the cell —
     the palace garden's own core cast is the gardener, a `castle_knight`, a monk and
     a dog, over the five of its crowd. The first bed bay of the north side is `areas.field`, so the gardener and
     the farmwoman work it. **The garden hangs no arch**: the stone arches of the pack stood as a backdrop on the
     two back walls and a rose arch (`arch_flowered`) stood over a way, where it blocked the way it spanned; both
     are gone, because an arch reads as a way out (the owner: «si hi ha sortida, ha de tenir sortida»).
   - **Village:** a cobblestone square with cottage, farmhouse, tavern, smithy, barn and chapel buildings,
     market stalls, carts, troughs, hay bales, woodpiles, lantern posts, signposts and a belt of trees.
   - **Farm:** mixed crop and ploughed fields crossed by dirt lanes, a barn and farmhouse, hay bales, troughs,
     carts, a roofed well, woodpiles and trees along the edge.
   - **Stable:** the castle stable and the farm stable are the same room of the `stable` pack: a cobbled aisle
     marked with a hay mat down the middle and the straw beds of the stalls on both sides, the stall boxes of the
     back wall with their troughs and hay bales, the cart and the water pump on the far side, barrels, crates and
     sacks along the left wall, and the bridles, the forks, the banner, the shield, the torches and the lanterns on
     the timber wall. The cattle sleep on the straw (`areas.home`).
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
   - **Tavern:** a bar counter of two workbenches with tankards, goblets, plates and bread, a stocked shelf and a
     bottle rack behind it, barrels at its ends and stools on a straw rug in front; the fireplace in the NE wall
     with the cook pot and a candelabra beside it, a bench and a round rug facing it; per band of the room, a
     trestle table of two cells on one half or the other with chairs behind, a bench in front, a stool at each end,
     a rug of its own chosen per room (bordered, carpet, striped or checker) and the roast, cheese, bread, fruit,
     tankards, goblets, silver plate, dice, chessboard, candelabra, flowers, spice jar and urn on top; the stores
     round the walls and corners (barrels, crates, crates on end, sacks, baskets, a chest, stocked and empty
     shelves), three wine tuns on their stands in a corner, a stack of firewood beside the hearth, and banners,
     tapestries, paintings, shields, mirrors and curtains with sconces, lanterns and torches on the walls.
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
   two, and the deepest catacombs add one more up to three; the peaceful rooms — forest, deep forest, garden, the
   forest stable, the abbey quarter, village, farm, the castle stable, the library, the throne hall and the Royal
   Chapel and Royal Chamber — hold none.
   When a
   room level is created for the first time, its enemies are placed on free
   room cells away from entrance, stairs, portal cells, feet and floor props; each candidate is kept only if the
   whole room stays reachable for the knight and the skeleton movement graph. No hearts are placed: the food of the
   drawer restores health; a room rebuilt from a saved record keeps the hearts the record carries, and those do not
   block movement and are collected only when the knight is not at full health. The room state (theme, size, room seed, the variant, cell, HP and alive flag of every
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

**The game generator asks for the mission before any room exists**: `game_gen.requirements(seed)` builds the list
of requirements of the run (the story, the giver character, the giver and chest locations and the objects of the
story), the zone generator places them while it makes its rooms (`room_gen.accept`) and `missions.generate` reads
the placed rooms back from `world.requirements` when `build_room` calls `missions.enter_world`; the catacombs
floors get no mission yet (`layer = 'under'` leaves `missions.current` nil). A world without requirements (a
floor, a hand-made test world) falls back to the selection over the plan described below.

- **Giver.** The candidate rooms are the fixed rooms of the four zones whose role has an existing first walkable
  kind in `script.zones` (`farmer`, `gardener`, `monk`, `tavern_keeper`, `nobleman`, `merchant`); a deterministic
  hash (`seed` with salt 11) chooses one zone and room, so the giver is an existing NPC kind the room's spawn
  already guarantees and the abbey, the castle chapel, the castle chamber and the tavern all come into play. The
  zone generator offers the giver requirement to the room of that role first and then to its other rooms, skipping
  the start clearing while another room can take it. In the fallback selection the candidates are ordered by BFS
  distance from `world.start` and room id. When the room spawns several people of that kind (the monks of the
  abbey rooms), the first of them by seat (`uid`, the cell when there is no seat) is the keeper of the mission:
  the only one with the `?` bubble and the key option.
- **Story.** Each giver kind has its own list in `kStories` (`missions.lua`), and there are **eighteen or nineteen
  stories per kind** (29/12/2026, the owner: *«implementa més missions i molts més diàlegs. Fes històries»*):
  **one hundred and ten in all** — the seventy-four of 28/12/2026 and six new ones for every kind: the farmer's
  fence post, mill powder, trough lid, faint shepherd, harvest takings and the cow deal; the gardener's tied vine,
  cut roses, garden apron, small retort, fire of leaves and pea stakes; the monk's bell rope, copy for the bishop,
  book of beasts, pilgrim staff, guest goblet and hourglass of the vigil; the tavern keeper's barley for the brew,
  clean water, herbs for the pot, empty bottle, rope of the sign and fainting guest; the merchant's merchant
  token, hourglass of the fair, bill of lading, wax of the pact, strongbox of the stall and silver to weigh; and
  the nobleman's ring that is not mine, sword the captain swore on, gem of the collar, coins for the fine, staff of
  the steward and letter to the north. The stories before them are the ones of 28/12/2026: the bell, the seed,
  the scarecrow and the rest of the farmer's; the herbs, the water and the clipped hedge of the gardener; the
  chronicle, the chapel bell and the cellarer ledger of the monk; the ale at dusk, the bread for supper and the
  onions for the pot of the tavern keeper; the caravan, the salt and the papers of trade of the merchant; and the
  vault lamp, the house deed and the map of the valley of the nobleman. All but two stories (`hooded_guest` and
  `locked_room`, of the tavern keeper, which hand over the key at once) take a needed good from the
  catalogue (the new ones: `timber_beam`, `powder_pouch`, `smelling_salts`, `strongbox`, `parchment_folded`,
  `rope_coil`, `bottle_empty`, `leather_roll`, `retort_small`, `tinderbox`, `staff`, `goblet`, `hourglass`,
  `barley_sack`, `token_merchant`, `seal_wax`, `silver_ingot`, `signet_ring`, `sword`, `gem`, `coin_stack`,
  `letter_folded`), and the mission record also keeps `giver_name`, the room of the giver, so the news of the
  valley can say where the work is.
  A deterministic hash (`seed` with salt 17) picks one. A story carries `needs_item` (consume-on-give; the item
  is one of the catalogue goods: `bell_hand`, `seed_pouch`, `herb_bundle`, `water_flask`,
  `candle_blessed`, `prayer_beads`, `incense_bundle`, `lamp_oil`, `salt_pouch`, `signet_ring`, `bucket`,
  `barley_sack`, `tinderbox`, `lantern`, `vial_poison`, `hammer`, `chisel`, `oak_plank`, `bottle_perfume`, `saw`,
  `inkwell_quill`, `censer`, `chalice`, `relic_bone`, `seal_wax`, `book_grimoire`, `candle_tallow`, `holy_water`,
  `token_abbey`, `ledger`, `stew_bowl`, `flour_sack`, `coin_pouch`, `wax_stick`, `onion_bunch`, `compass`,
  `contract`, `spyglass`, `scroll_case`, `gold_ring`, `writ`, `deed`, `charter`, `seal_royal`,
  `seal_impression`, `ring_royal`, `orb_royal`, `scepter` or `map_rolled`), the key's label and an
  **`item_key_*` sprite out of the seven key sprites of the sheet** (`item_key_iron`, `item_key_chest`,
  `item_key_rusty`, `item_key_gold`, `item_key_room`, `item_key_broken`, `item_key_gate`) — never the sprite of
  another good — and the reward: a fixed catalogue item (`wheat_sheaf`,
  `salve`, `elixir`, `tonic`, `book_chronicle`, `holy_water`, `spell_scroll_light`, `silver_ingot`, `gem`,
  `crown`, `goblet`, `herb_pouch`, `candle_tallow`, `flour_sack`, `onion_bunch`, `saint_medal`, `charm_bag`,
  `leather_roll`, `book_prayer`, `medallion`, `letter_sealed`, `scroll_sealed`, `coin_pouch`, `token_merchant`,
  `map_rolled`, `map_fragment`, `scroll_blank`, `amulet`, `gold_ring`, `letter_folded`, `orb`, `gold_ingot`,
  `sigil_stone`, `jewel`, `spyglass`) or a coin range. The mission record keeps `story`, `title`, `needs_item`, `key_label` and
  `key_sprite`, so the probe, the drawer and the saves see the same story every time. For a story with a needed
  item, `missions.item_for_room(giver_room)` hands the item to `items.populate` so the second floor pickup of the
  giver's room is that item: the good waits where the giver stands and never hides across the dungeon. **The room
  lies one only while the story is `offered`**: once the good changes hands (`given`) the pickup is not handed out
  again, or the giver would be giving a second one for nothing.
- **Target.** A different, reachable non-corridor room of at least 30 cells is chosen from the same zone: the zone
  generator offers the chest requirement to its largest other room first and falls back to the rest; the fallback
  selection tries the remaining reachable rooms. The chest cannot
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

The app reads its transparent sprites from sixteen 2-bit RLE packs, built from the generated 2x sheets. Each
pack is looked for first in the app's own `res/tiles/` and, if it is not there, in `/sd/data/dungeon_o_clock/` on
the SD card: a **`creatures.tpk` shared by every zone** with the knight, the townsfolk and every monster of the
game (768 sprites, 604 622 bytes), an **`items.tpk` shared by every zone** with the 128 `item_*` objects of the
drawer and the missions (24 282 bytes), a **`trees.tpk` shared by every zone** with the sixteen mature trees of
`prompt_trees.png` and the ground of the wood — the fallen log and the stump of the forest sheet — (103 315
bytes), a **`seasons.tpk` shared by every zone** with the four oaks of `prompt_trees_seasons.png`, each one in the
four seasons of the year (104 084 bytes), a **`bushes.tpk` shared by every zone** with the three shrubs — the bush of the forest sheet and the lilac
and the rose of the garden sheet —, an **`arches.tpk` shared by every zone** with the 13 arch tiles (16 228
bytes) — the bays of the cloister arcade (`arcade_*`) and the stone and rose arches of the garden
(`arch_round_*`, `arch_double_*`, `arch_flowered`), so any room that asks for an arch gets the same one and no
zone pack carries them twice (the abbey and the feast packs did) — a **`benches.tpk` shared by every zone** with
the two benches of the abbey sheet (900 bytes): the plain oak `bench` and `bench_nw_se`, its horizontal mirror,
because the sheets draw the bench only along NE-SW and the trestle table of the Cistercian sheet runs NW-SE (the
bench is symmetric, so the mirror is the whole drawing of the other diagonal; the zone packs drop their own bench
when they are rebuilt) — and a zone pack of tiles each: `forest.tpk`
(34 906 bytes, 43 sprites, the only one that carries no furniture: see below), `castle.tpk` (192 032),
`abbey.tpk` (217 932), `catacombs.tpk` (189 309), `throne.tpk` (196 036), `feast.tpk` (223 898), `kitchen.tpk`
(169 713), `barracks.tpk` (181 110), `stable.tpk` (178 714), `alchemy.tpk` (187 346), `dorm.tpk` (176 597) and
`courtyard.tpk` (211 161) — 2,1 MB of packs together against a
12,4 MB littlefs that already holds 5,9 MB of apps, so the repository carries none of them (`tools/make_dungeon_o_clock_tiles.py` writes them to
`emulator/sd/data/dungeon_o_clock/`, the card of the emulator, and the card of the board is filled from there).
Every pack also gets a `<pack>.png` contact sheet — every sprite the pack carries, trimmed, named and drawn black
on white as the board shows it, so the tiles can be looked at without the emulator. **The sheets are debug output
and are written to `build/rooms/tiles/sheets/`, never to the card**: `emulator/sd/data/dungeon_o_clock/` carries the
`.tpk` files and nothing else, so nothing the board does not read is copied with them.
`tools/make_dungeon_o_clock_tiles.py --sheets-only` redraws the sheets from the packs already built, and
`--atlas-png` writes the `RLE2` atlases themselves as `<pack>-atlas.png` (ink black, paper white, the empty
part of an atlas grey, the atlases separated in red) to the same folder, to debug how the sprites are packed and
why a crop is what it is.
`tile_anchors.has(zone)` asks the app's `res/tiles/` and the card whether they carry a zone pack, and a room whose
theme wants a pack neither has falls back to the pack of its area, so an app or a card with only the four areas
still plays the whole dungeon.
**The tiles have their own
names**: 179 generated categories (`wall_ne`, `wall_alt_ne`, `floor_brick`, `path_ne_se`, `rug_runner`…) and the 87
furnishing props, which are their own art and appear in every zone — 266 shared tile names, plus the Cistercian
abbey additions in `abbey.tpk`, the royal-garden tiles in `courtyard.tpk` and the 13 arches of the shared
`arches.tpk`, each one a real picture in its pack, plus
`heart_full`, `heart_empty`, the `npc_talk` sign and the `minimap_frame` medallion (257 sprites a zone pack, 302
in `abbey.tpk` and `feast.tpk`, 313 in `courtyard.tpk`, 43 in `forest.tpk` and the 13 of `arches.tpk`).
**What no room draws leaves the packs** (`DROPPED_SLOTS` of `tools/dungeon_new_tiles.py`), taken out of every zone
pack and out of `arches.tpk` by the build, so the packs a room draws with carry only the tiles the rooms use.
**Twenty-one names are gone from the game altogether**: the ten names of the palette that drew another
object in every sheet — `altar` was a table in the castle, the table altar of the abbey, an alchemist's table in
the catacombs and a fountain in the garden; `cabinet` was a chest, a sack, a chest and a planter; `forge` a
fireplace, a torch, a forge and a flower pot; `statue` and `training_dummy` were the saint of the abbey sheet
(`saint_se` and `saint_sw`) at two sizes, which the pack already has as `armor_stand`, `throne` and `iron_maiden` —
the drawing was always the same one, scaled to `CAT_BOX[nombre]`, and the name said nothing; and the ten names
whose drawing was pixel for pixel the one of another name of the same pack (`cloister_pier` and `column`,
`door_round_ne/nw` and the plain doors of the abbey, `floor_checker_abbey`, `floor_mosaic_abbey`,
`hedge_low_se/sw`, `wall_plain_c_ne/nw/corner`, and the iron gate of the garden sheet (`gate_iron_ne`), which on
the rim of the walled garden read as a way out that is not one). **The forty drawings the ten alias names made in the four zones
were read one by one**, and one of them was nowhere else in the game — the Cistercian altar of white cloth, plain
cross and two candles that the cloister sheet draws at 84×106 —, so it came back to `abbey.tpk` and `feast.tpk` as
`altar_cross_nw_se`; the other thirty-nine were the same art under another name or at another size (the
`fireplace_ne`/`mirror_ne` of the garden draw its small fountain, `crate` draws the `box` of four of the sprites).
**No tile is parked any more**: `PARKED_PACKS` is empty and `unused.tpk` is gone from the card. The forty-nine
tiles kept out of the packs while no layout placed them are drawn, each by the room it belongs to — the arcade bays
of the cloister (`arcade_parapet_ne/nw`, `arch_round_ne/nw`, `arch_double_ne/nw`, `arch_flowered`, so `arches.tpk`
carries the thirteen bays of the sheets), the tomb slabs of the walk, the bench corner and the two walls of the
abbey (`wall_bench_b_ne/nw`, `wall_lavatorium_ne/nw`, `wall_bench_corner`), the beds of the other two walls of the
dormitory (`bed_abbey_head_se/sw`), the second altar of the church (`altar_cross_nw_se`), and in the walled garden
the ground the sheets draw beyond the marble, the gravel and the lawn — the flagstone and the round cobble of the
alleys, the ringed gravel, the rill with its pool steps, the herb bed, the four old `path_straight`/`_corner`/
`_t`/`_cross` of the mask set which pave the court when the way runs the diagonal of their art —, the twelve pieces
of the quarters (`basin_low`, `birdbath`, `sundial`, `obelisk`, `topiary_ball`, `topiary_cone`, `trellis`,
`wheelbarrow`, `bench_wood`, `planter_stone`, `pot_flowers`, `urn`) and the three rims of the garden (the
balustrade, the clipped hedge of `hedge_low`/`hedge_nw`, and the stone wall with `wall_stone_ne/nw`, `low_wall_ne`,
`gate_pillar` and `garden_wall_corner`).
**The forest pack is only the forest** (`FOREST_SLOTS` and `ZONE_SLOTS` of `tools/dungeon_new_tiles.py`): the
clearing and the deep wood draw grass, leaf litter, roots, dirt and the wildflower, the cobbled plaza round the
crossroads, the crops and the ploughed beds of the garden quadrant, the sixteen `path_*` of the via crucis and of
the fork, `arch_ne`/`arch_nw` and `wood_gate_ne`/`wood_gate_nw` on the doors, and what the wood puts down —
`boulder`, `rubble`, `signpost`, `trough`, `hay_bale`, `well_open`, `well_roofed` — plus the `chest` of a mission
and the `coins` of a floor pickup and of the purse, which any room draws, and the four of the interface. The other
zone packs keep the whole sheet: the furniture of the castle and of the monastery, the statues, the thrones, the
altars, the racks, the torches and the bones are not of a forest, and the forest sheet draws a tree, a clump of
grass or a heap of rubble in their slot — a `column` that was an oak, a `throne` that was a boulder, a `firewood`
that was grass, a `chest` that was rubble. The forest pools of `layout_forest` ask for nothing else: the piece of
the plaza is a well or the great stone of the clearing, the marks round a door of the deep wood are a boulder, rubble
and a stump, and the forest palette has no wall to hang a torch on. **No zone pack carries a
`tree_` name, a bush, a log or a stump**: the sixteen trees of the wood and the fallen log and stump of its ground live
once in `trees.tpk`, and the three shrubs (`bush`, `bush_lilac`, `bush_rose`) once in `bushes.tpk`, and any room asks
for the one it wants — the cloister of the abbey, the orchard of the courtyard and the forest all draw them from there.
Each zone sheet drew its own slot of the bush with something else (the catacombs sheet puts a heap of bones there, the
throne and the feast a whole tree), so the packs keep the forest's bush and the two flowering ones of the garden and
the zone packs carry none.
There is no alias table: the room generators ask for those names directly, and a name that has no box is
logged. **Every sprite is cut to its ink**: the extractor trims each frame to the bounding box of its drawn
pixels and moves the box's anchor with the cut, so a trimmed sprite is drawn at the exact place its padded frame
was; the characters live once in `creatures.tpk` and the item objects once in `items.tpk`, and their boxes travel in
those packs too (1.2.12). The trimmed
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
under the 1.25 MiB preload budget the kernel gives a board with PSRAM (eight packs share it). The room builder sets
`tile_anchors.zone` from `script.pack(theme, area, tile_anchors.has)`, and `tile_anchors.lua` (7 161 bytes) says
which pack a name is in — `seasons.tpk` first for the four oaks (the season of the run goes on the name),
then `trees.tpk` for a `tree_` name, a log or a stump, then `bushes.tpk` for a bush the card carries, then its own zone's pack, then
`arches.tpk` (a room of any zone draws the arcade with the arches of the shared pack), `benches.tpk` (the two
orientations of the plain bench), `creatures.tpk` and `items.tpk` — and remembers the boxes of the zone on screen. **The box of every sprite (w, h, anchor x, anchor y) is written in the directory entry of
its pack** (`TPK2` version 2, 64 bytes the entry, four more than version 1) and `ui.sprite_box(path)` answers it, so
the anchor travels in the same file as the picture; the table of 401 tile names with a row of indices per zone, the
768 character names and the 128 item names that `tile_anchors.lua` carried (65 641 bytes, over the 64 KB a module
used to carry) is gone. The four interface sprites (`heart_full`, `heart_empty`, `npc_talk`, `minimap_frame`) are
drawn with an explicit size and carry the middle of their picture as anchor. All sprites are two-colour (black ink on white paper,
transparent elsewhere) and each atlas is an `RLE2` image: two bits per pixel (0 transparent, 1 ink, 2 paper) with
row runs, a transparent-row token and a repeated-row token. The pack is `TPK2`: a small FNV-1a hash table and a fixed
directory of names, offsets and sizes (and, in version 2, of the box). A path `/res/tiles/<pack>.tpk#name` or
`/sd/data/dungeon_o_clock/<pack>.tpk#name` selects a sprite; the kernel
caches decoded `/apps/` pictures in a bounded LRU (`canvas_image`, 64 entries, 1 MB, at most 64 KB an entry),
keeping `RLE2` frames at two bits a pixel, and reads the whole pack once into memory when there is room.

- **Generated tiles and zone aliases.** `tools/make_dungeon_o_clock_tiles.py` now reads the `prompt_zone_*.png`,
  `prompt_items_player.png`, `prompt_items_quest.png`, `prompt_player_knight.png`, `prompt_npc_*.png`,
  `prompt_enemy_*.png` and `prompt_trees.png` sheets under `res/source/`, extracts every
  tile/prop/character/item/tree frame to 1-bit ink and paper and writes the creatures, items, trees and twelve
  zone packs with the box of every sprite in its entry.
  Every tile is normalized to the scale-checked box of the grid (`CAT_BOX` in
  `tools/dungeon_new_tiles.py`): floors, ground and paths are 128 x 64 diamonds, rugs 100 x 52, wall panels,
  arches, doors and barred doors 72 x 132 with the standard NE/NW/SE/SW anchors, the corner 128 x 132, fences
  72 x 70, gates 90 x 76 and railings 72 x 84, while props keep their sheet scale (never enlarged) and shrink to
  fit their old canonical box, so nothing is stretched or bloated any more. **The clipped low hedge of the cloister
  garth has no sheet of its own and no corner piece**: `hedge_low_ne` and `hedge_low_nw` come from the cloister
  sheet, re-projected from its edge to an 88 px tall isometric block one cell long and one block thick
  (`HEDGE_H`, `HEDGE_SKIRT`, `hedge_perspective`), and `hedge_low_se`/`hedge_low_sw` copy the two runs. The ring
  turns at its corners with the straight runs themselves, the run of the row side owning the corner cell.
  It normalizes wall, door, arch, fence,
  gate and railing edge sprites to the game's slope convention (NE/SW positive, NW/SE negative) — the wall
  materials of the eight new sheets (`plaster`, `timber`, `stone`, `cloth`, `hedge`, `balustrade`) included, since
  the signer that decides when an edge sprite is mirrored only knew the wall names of the first four sheets and maps the 16
  `path_dirt_edges_*` masks to oriented path shapes (`path_straight`, `path_t`, `path_corner`, `path_cross`,
  mirrored when needed); castle, abbey and catacombs use their full cobble diamond for every path mask. Wall-hung
  props (paintings, tapestries, banners, curtains, mirrors, shields, sconces, torches, lanterns, fireplaces, weapon
  racks, chains, manacles, skulls and cages) keep their mount side (`_ne` or `_nw`), are scaled to the wall height
  and are horizontally mirrored for the northeast wall so they sit on the wall face instead of on the floor. The
  generated arches, doors and barred doors that came drawn frontally are sheared to the wall's isometric slope and
  resized to the wall box, so an opening follows the northeast diagonal instead of standing across the wall.
  **Every wall variant of a row stands in the same bay** (`CAT_BOX`): the reinforced wall (`wall_reinforced_*`)
  carried an 80 x 136 box, so it came out taller and wider than the plain wall beside it; it takes the plain
  wall box (72 x 132) with the cracked, ruined and alt walls, so whichever art a zone gives it, it is cut to the
  same wall as the tiles of its row. A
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
  under it). **A person sitting on a seat is painted over it**: the seat is a prop of the same cell and its
  footprint (`h - ay`, 8 to 14 px on a stool or a chair) runs deeper than the feet line, so the sitter takes the
  depth of the seat (`g[2] - g[4] + 1`) and is drawn after it, or the stool would cover its lap. The cottage
  (`building`) takes the 2:1 footprint of its own width (`w // 4`) and not the 128 px depth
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
manifest names `res/splash.png` as the picture of the start. **The brief of a new cover is a file of its own**,
`res/source/prompt_splash.md`: the prompt handed to a picture model together with the logo and the sheets of
tiles, with what the device does to the picture (540 x 960 at 1:1, the two strips of the system over its top and
its foot, the version stamped in the bottom right corner, the sixteen levels and the 4 x 4 dither, the page tone
read from the outer ring) and the composition it asks for.

**A bar of progress grows over the splash while the app loads** (26/12/2026): the picture of the manifest and the page
the system owes stay on the glass while the script reads the save and the rooms, builds the dungeon and its first room
—four steps, each one a `ui.present_over()` of the bar's box over the picture and the debt left whole (docs/30,
docs/50)—, and the bar is at its end while the page and the base of the room are built. **It is let go before
`build_page`**: the boxes of what the app has drawn go up with `ui.present_over()`, so a bar that lived past the page
being built painted the page over the splash (seen in a run of the emulator). The bar is 320 x 9 px centred in the clear
band under the drawing (glass row 930, the rows of the screen and not of the view, `ui.caps().y`), the thinnest this
system draws; the name of the stage goes to the log, `[dungeon_o_clock] loading <stage>`, and not to the page. It lives
in `bootbar.lua` because the entry file is at the edge of the 96 KB a source may have. A New game from the settings
clears no splash and draws no bar. **A quiet return from an alarm draws no bar either**: the page comes back composed and
not presented and the system paints no picture for it, so a bar there stays on the glass — with no splash there is no
progress bar.

## The state session and the game data

The page has the status, counter and hint labels, the hearts canvas, the map canvas, the minimap canvas, the
drawer item grid, the hour sign, and the Settings button, so `sys.session('state', 1024)` keeps the layout
version `v16` and the page (`game`, `map`, `settings` or `diary`), which brings the view back
after a deep sleep. The current game lives in `/data/dungeon_o_clock/game.txt` (format `dungeon_o_clock 16`; the
format follows the world plan, and format 16 marks the 6 x 5 plan with its two stables):

```
dungeon_o_clock 16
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
  is added. There are **twenty-one places**: the thirteen the file held (field, clearing, market, forge, hearth,
  altar, hall, workshop, gate, cell, well, shelf, yard) and eight more (28/12/2026) that give a story place to the
  rooms that had none — `barn` (farm, forest stable, castle stable), `store` (kitchen, abbey kitchen, tavern),
  `tower` (tower, castle guard, castle chamber), `crypt` (catacombs, prison, ruins, old library), `desk` (library,
  study, abbey scriptorium), `dorm` (abbey dormitory, bedroom, barracks), `bridge` (river, mountain) and `shrine`
  (shrine, ruins, mountain, deep wood). None of them lists `village`, so the eight places of that theme are the
  ones they always were.
- **`speaker <kind>`**: one of the twelve speaking neutral kinds (`farmer`, `farmwoman`, `blacksmith`, `merchant`,
  `carpenter`, `tavern_keeper`, `monk`, `nobleman`, `gardener`, `town_guard`, `castle_knight`, `prisoner`). Every
  one of them has **six or seven openings** (29/12/2026): the four or five of 28/12/2026 and two more per trade,
  each with its four ways of saying it and its own reply tree three levels deep — seventy-four entries and two
  hundred and thirteen nodes in all, and eight `say` lines per speaker instead of four. The
  four animals (`horse`, `sheep`, `dog` and `cat`) are silent and are not speakers. `title` is the name of the
  dialogue panel and `say` the fallback line when no entry holds; the number of the person picks one of the
  `say` lines and one of the `text` lines of his entry (`M.voice`).
- **`entry <id>`**: one opening of the conversation, picked in declaration order on the first `hours`, `theme` and
  `place` that match the current hour, room and generated story place. An entry without `hours` is open at every
  hour; an entry with `place` is open only when the map generator produced that place in the room. A speaker whose
  entries all fail is silent in that hour: no bubble and no dialogue. `text` is the line of the speaker and each
  `option <label> -> <node|end>` is one of its keys; `end` closes the dialogue with the `Farewell` name of the key.
- **`node <id>`**: a reply tree of the speaker, with its `text` and its own options, reachable from an entry or
  from another node; a node can have several options and follow-ups (`tracks` -> `prints` -> `wood`), and a node
  without options gets a `Farewell` key. The panel measures the whole tree when opening to lay out one
  83 px key per option of the widest node, and sizes the sheet to the node in front: its keys and its whole text
  up to the height of the screen.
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
- **The news option** (29/12/2026, the owner: *«que la gent expliqui quines notícies hi ha»*): every conversation
  carries an `Ask the news` key before the trailing `Farewell`, placed by `dialogue.root` (or where the text file
  marks it with `option Ask the news -> news`, as the merchant's stall does) and built when the person is spoken
  to by `news.lua`: a first line of the day and the hour — the day and the season of `minimap`, the office of the
  hour —, `Ask of the work` (the state of the active mission: who wants a word and in which room, whose chest
  waits for its key, or the chest that is open) and `Ask of the road` (the talk of the valley). Each trade has
  three pieces of news of its own, chosen by `M.voice`, so a smith and a gardener do not say the same thing. A
  person with no entry of the hour gets the key in his fallback `say` node as well. The branch is three keys
  deep at most and its texts stay within three lines, so the sheet grows by one 83 px key and no more.

## The arena

The interpreter of this app gets two megabytes of arena (`cfg mem` on the card; the half of the PSRAM on the board).
A room leaves about 1.3 MB of live data — every module, the plan of the world and the room in front — so the room
builder spends some 700 KB of garbage on the columns, the people and the props. Lua's collector is born with a pause
of 200 %, which only starts a cycle when the total reaches twice the live set: that is past the ceiling, so the room
filled the arena and the emergency collection that followed died with `not enough memory` in `levels_text`. The app
asks for `collectgarbage('incremental', 110, 300)` in its first lines, so the cycle comes round with room to spare.

**The table a file was read into is let go once its tree is built** (30/12/2026): `dialogue.lua` kept the raw `entry`
and `node` tables of `res/dialogues.txt` beside the nodes it had built from them, and with the longer text file of
that day the Paper's arena filled up on the first open of the diary (`lua: not enough memory`, 2 096 148 of 2 097 152
bytes). The parser drops the options, the text and the `texts` of each entry —the built node keeps the ones it
needs— and the two raw lists of the speaker, which leaves the module at **453 KB** instead of **655 KB** (measured
with the file on the host).

## The probe

`run dungeon_o_clock "probe seed=7"` prints the view geometry, the current single-room level, the plan's door and
interior-garden counts (`network doors=... rich=... gardens=...`), the plan validation
(`plan check all=1 two_ways=1 attempts=...`: every level reachable, at least two independent routes from the start
room to the exit, and the attempt that produced the plan), the number of cells cut from the rectangular footprint,
the grid (`.` walkable floor, `o` blocked floor, `E` entrance, `D` door portal, `U` up staircase, `X` down staircase,
`_` no cell), every portal with its foot and destination, the portal-landing check (`landing blocked=0`: no solid
prop stands in front of a door or staircase and no wall prop beside one, and when it is not zero the line names every
cell and the prop on it, `at 11,9:signpost 3,9:signpost ...`), the names of the props the layout put on
the floor (`props`) and on the walls (`hangs`), once each, the cache counters, combat and the state with the
camera, HP, counters and current room:

```
[dungeon_o_clock] view x=8 y=168 w=524 h=600 cam=... step=64,32 anchor=64,128
[dungeon_o_clock] dungeon start=12 exit=5 reachable=1
[dungeon_o_clock] plan check all=1 two_ways=1 attempts=1
[dungeon_o_clock] plan rooms=31 corridors=6 start_size=15x12 exit_size=10x11
[dungeon_o_clock] network doors=84 rich=20 gardens=5
[dungeon_o_clock] forest path=... castle=...
[dungeon_o_clock] level depth=1 seed=7 room=12 theme=forest cols=15 rows=12 floor=... visible=... connected=1
[dungeon_o_clock] shape carved=...
[dungeon_o_clock] props altar_candles_nw_se column kneeler_chapel_se ...
[dungeon_o_clock] hangs banner_ne curtain_ne sconce_ne ...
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
  the room builder selects the current zone pack. In probe it logs `save refused <check>` when the loader will not
  take the save it was given — `room`, `record`, `stale`, `nosize`, `size`, `outside` or `cell` — so a red case
  says which check it did not pass.
- **The generators, in cascade.** A room is made in three steps, and each one is a file:
  - `dungeon_gen.lua` — **the architect facade**: `make_world(seed)` and `make_catacombs(seed, difficulty)` with
    its derived floor seeds `under_seed(seed, floor)` and `catacomb_floors = 3`, both taking the difficulty
    profile to scale the room sizes; it hands the work to `game_gen.lua`.
  - `game_gen.lua` — **the game generator**: `requirements(seed)` builds the list of the run's requirements
    (story, giver character, giver and chest locations, objects), shuffles the theme pool and calls every zone
    generator with the params that concern it; joins the zones with direct doors at their shared boundaries and
    checks the plan (`all_reachable`, `exit_reachable`, `exit_two_ways`, and the door of the royal garden into the
    king's hall).
  - `zone_gen.lua` — **the zone generators**: one generator per zone (`forest`, `castle`, `abbey`, `catacombs`)
    with the cells and the fixed rooms of its zone and the underground `catacombs_floor`; calls
    `room_gen.plan` for every room and `room_gen.accept` for its requirements, places the rooms, and joins them
    with doors and (in the catacombs) corridors; `check_plan` and the door helpers live here too.
  - `room_<type>.lua` — **one room plan generator per room type**, forty-three modules: the designs of the
    specific and secondary rooms and the roles of the fill themes and the underground floors. Each one
    sizes its room from the room's own random stream (the clearing 13..15 by 11..13, the king's hall 14..16 by
    12..14, the corridor 8..12 by 5..6, ...); `room_plan.lua` requires them all and keeps `plan` (which picks
    the module by the room's design or role, applies the difficulty delta and falls back to the general fill
    shape for a theme without a module) and `accept`, which answers the requirements the zone generator offers.
  - `room_gen.lua` — **the room generator**: the per-theme coherent room layouts and the shared placement,
    wall-dressing, rug and prison-cell helpers, and the decoration of the room (`decorate`, re-exporting
    `plan` and `accept` of `room_plan.lua`), with its parts
    `roles.lua` (the palettes: floors, walls, rugs and wall props of every theme, all named with the real tiles, and
    the catalogue of the vegetation `kRole.plants` — below),
    `layouts_extra.lua` (the abbey cloister, library, village, farm, river, mountain, shrine, ruins, traps,
    alchemist, workshop, tavern, study, tower, forge, crypt armory and cellblock layouts), `layouts_castle.lua` (the four rooms of the
    castle: the treasury, the king's hall, the dining hall and the royal chapel, in a module of their own so neither
    file passes the 98 304 B of a module), `layouts_abbey.lua` (the five rooms of the abbey: the scriptorium, the
    refectory, the kitchen, the church and the dormitory, in a module of their own for the same reason, re-exported
    by `layouts_extra.lua` under the names of the roles) and `grid.lua` (the dirt path of a door link, the
    forking ways of the deep wood `paint_fork`, the knight's shortest-path search, the room connectivity check
    `connected` and the camera of a cell `cam_for`).
  - **The plants, by kind (`kRole.plants`, handed to a layout as `E.plants`)**: every tree, shrub and piece of the
    ground of the wood comes from the two shared packs — `trees.tpk` (the sixteen trees, the `log` and the `stump`)
    and `bushes.tpk` (the `bush` and the two flowering shrubs) — so a room of any zone draws them. The catalogue
    names them once and says what each group is: `wood` (the nine tall trees of the forest, the park and the road),
    `garden` (fruit, blossom, lime, willow, cypress, poplar and yew: what a gardener plants, the cypress of the
    alleys, the willow at the water, the yew of a garth), `dead` (`tree_dead`, the one the wood lets die), `bushes`
    (the three shrubs), `flowers` (the two in bloom) and `ground` (`log`, `stump`), with `any` the wood and the
    garden trees together. The layouts take their pools from there instead of writing a list of names of their own,
    so a room draws a varied scene and two rooms of the same theme do not grow the same oak and the same bush:
    `layout_open` (the wild border and the ring inside it), `layout_garden` (the garden trees and the flowering
    shrubs), `layout_forest` (the groves and the undergrowth of the wood and of the deep wood), the village, the
    farm, the river, the mountain and the shrine (`border_trees`, and `border_shrubs` for the second pass of
    bushes), the garth of the cloister and the alleys of the walled garden. **`tools/dungeon_room_tiles_check.py`
    reads every one of
    the 44 roles** — its palette of `roles.lua` and every tile name of the layout it runs, following the layouts
    that call another layout and the `extra_layouts` — against the packs the room can see (its zone pack plus the
    shared `creatures`, `items`, `trees`, `bushes`, `arches` and `benches`), and exits 1 on a room that asks for a tile its
    packs do not carry or for a name shaped like a tile that no pack has (a typo): `--table` prints the 44 rows. It also reads the catalogue of the vegetation (`kRole.plants`) and fails when one of
    its 21 names is in neither `trees.tpk` nor `bushes.tpk`, and it follows the layouts handed on by a function
    (`M.forest = function(E) layout_forest(E, false) end`), which used to leave the two wood rooms with no layout
    checked.
    It found the last dead branch of `layouts.bedroom` (it asked for `bed_abbey_head_ne/nw`, art of the abbey and
    the feast packs, behind `E.role == kRole.abbey_dorm`, which stopped being reachable when `abbey_dorm` got a
    layout of its own).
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
    something to say, and the step of each task; and **the social panel** (`script.social`): the title and text of
    the twelve speaking neutral townsperson kinds (the prisoner included; the four animals never speak), the
    wrapped bordered panel
    drawn at the bottom left beside the minimap, and its open and close transitions (the next tap ends the interaction).
  - `missions.lua` — **the mission generator and state**: the deterministic surface mission read back from
    the run's requirements (giver room and kind, story id and title, `needs_item`, target chest room, key id, key
    label and `item_key_*` sprite, coins or item reward), with the story and reward helpers the game generator
    uses (`giver_kind`, `choose_story`, `choose_reward`) and a fallback selection over the plan when a world
    carries no requirements; the quest key registration in
    `items.lua`, the chest placement on a free cell of the target room, the dialogue option and `give` (with
    the story lines and the item handed over), the chest-opening `tick`, the completed/possible mission count
    for the HUD, the list of the missions of the run and their steps (`list`, `steps`) that the missions page of
    the diary draws, and the optional `missions=` save line; loaded with `require('missions')` by the script, room
    and entry modules.
- `enemy.lua`: **the room's AI**: the line-of-sight checks, the breadth-first step towards the knight, the record of
  a character (pack, unpack, the visible and want_talk flags, and the friends and enemies lists), and the speech
  bubbles over the people who want to talk, with the `$` symbol of an idle shopkeeper and `:-(` of respect.
- `dialogue.lua`: **the dialogue file and the story places**: the parser of `res/dialogues.txt` (`place`, `speaker`,
  `entry` and `node` blocks, comments), the `title`, `say`, `talks_at` and `root` lookups that pick an entry by hour,
  room theme and generated place, the `news_option` key put before the `Farewell` of every conversation, and
  `place_room` that turns the theme's places into free floor cells of the room and records them in
  `room_areas.places`.
- `news.lua`: **the news of the valley** — the lead of the day and the hour, the work in hand and the talk of the
  road, with three pieces of news for each of the twelve trades; `news.label` is the name of the key and
  `news.node(kind, ctx, pick)` builds the branch for the person and the hour, with `Farewell` closing it.
- `res/dialogues.txt`: the text of every speaker, the talk hours, the story branches and the story place definitions;
  editable on the card or in the repository without touching a line of Lua.
- `ROOMS.md`: the list of the possible rooms — the 22 fixed rooms of the four zones, the 18 fill themes and the
  floor roles of the underground catacombs, with cell, size, layout, pack and cast of each one, and the index
  of the 43 `room_<type>.lua` generator modules.
- `probe.lua`: the probe log of a level — the lines the tests read about the world, the view, the room, the
  portals, the cache and the grid — and the `perf` line of the probe mode (counts and milliseconds of the base
  draw, the blits, `combat.draw`, the minimap, the saves, the loading and map presents, the presents and waits,
  the `canvas:image` calls, the walk steps and the turns, plus `mapbytes`, blocks and session bytes) and the
  `mission` line of the active surface mission — loaded with `require('probe')` so the entry file keeps a margin
  under `kSourceCap` (the entry file is 98 282 bytes, a 22-byte margin under the 98 304-byte ceiling), and
  `page.lua` (1,423 bytes) is the cover of the hole the social panel leaves.
- `page.lua`: the cover of a hole an overlay leaves on the page — paints paper over the old box of the social
  panel and invalidates every widget that overlaps it (the map canvas through `mark_partial`), all in `du`.
- `levels.lua`: the file of the rooms the dungeon has found (`levels.txt`, format 12), read by `levels.load` into
  the table the entry keeps in memory and written by `levels.text` — the record of a room (seed, theme, size,
  shape, stair, packed enemies and hearts) lives here, loaded with `require('levels')` so the entry file keeps its
  margin under `kSourceCap`.
- `roomdraw.lua`: **the record of a room** — `roomdraw.entry` gives the record of a room of the plan (`levels`,
  made again when the one of the file no longer matches), `roomdraw.matches` asks whether a record still is the
  plan of the world, `roomdraw.key` is the name of a record, and `roomdraw.level` writes into it the people and
  the things on the floor of the room the knight is in (the save); it lives in a module of its own so the entry
  keeps its margin under `kSourceCap`.
- `travel.lua`: **the friendly people who change room** — `travel.plan` at the turn of the hour, `travel.incoming`
  for the armed neighbours of a room in conflict, `travel.move_to_room` across the door and
  `travel.take_crossed` at the end of the turn; it reads `levels` and the world plan from the context, so it needs
  no globals of its own.
- `routines.lua`: **the routines of every character** — `routines.schedules` (one row of eight hours per kind),
  `routines.monk_hours` (the abbey, the chapel and the library), `routines.activities` (the area list and the work
  or still mode of every action) and `routines.act`, `routines.task`, `routines.pose`, `routines.area_cell`,
  `routines.seat_cell` and `routines.wander_cell`; a task with an area walks its work circuit, a monk keeps his
  pose only at his place and a missing area falls back to another place or to `wander`, so a person who crossed a
  door keeps the room alive.
- `hud.lua`: the head of the page — the role of the room, the two rows of counters with the marks of
  `res/marks.ttf` and the purse over the bag box — loaded with `require('hud')`; `hud.height` says how tall it is,
  `hud.page` builds its widgets, `hud.update` sets the numbers and `hud.words` says the counters in words when the
  face is not there. It holds the face (`hud.face`), so the app asks the module and not the disk.
- `battle.lua`: the combat queue of the turn — the group walk of the enemies in `kWalk.paints` paints, the
  two-paint strike of `combat.strike`, the clean of the turn and the queue runner — installed on the `combat`
  table once at boot with the state and helpers it needs (`require('battle').install`).
- `roles.lua`: the theme palettes, wall and rug lists and wall-name selector, loaded with `require('roles')` so the
  entry file stays under the source ceiling; its name-group lists carry the castle wall edges, wall props and
  rugs used by the per-theme layouts.
- `tile_anchors.lua`: hand-written (3 412 bytes) since 1.2.12; says which pack a logical name is in — the
  zone's pack, `creatures.tpk` or `items.tpk` — builds the sprite path and asks the box with `ui.sprite_box`,
  remembering the boxes of the zone on screen — loaded with `require('tile_anchors')`; the room builder sets its
  `zone`.
- `sprites.lua`: the hand-written entity registry (`sprites.entity`), the silhouette-aware `sprites.draw` wrapper,
  the picture-box helper (`sprites.sprite_box`, `sprites.pad_box`) and the clip checker
  (`sprites.clip_touches`) used by characters, important objects, partial repaints and static culling.
- `minimap.lua`: the two-colour circular minimap, the hour sign and the full-page map view, loaded with
  `require('minimap')`; builds
  the contiguous proportional floorplan from the 6 x 5 room grid, draws the visited rooms from their saved irregular
  cell shapes, corridor connectors, door openings, stair marks, current-room hostile monsters (solid discs), neutral
  townsfolk (empty rings) and the **x** of every monster the knight has killed,
  clips the minimap inside its
  ring and the full view inside the page area with the prominent knight target mark, and builds the map-view system
  back key and the full map page.
- `settings.lua`: the gear key, the four slot canvases of the game-page drawer and their `Use`/`Drop` menu (a
  quest item with neither action opens no menu), the full-page settings view with its back
  key and title, the New game button and its confirmation card, the card of the death (`death_card`, one door that
  starts a new run), the entity-silhouette slider, the difficulty
  selector with its system picker, and the Drawer trade page with the two coin entries, the two icon grids, the
  balancing status line, the Trade key and the back key — the thickness and difficulty live in
  `/cfg/dungeon_o_clock.txt`; loaded with `require('settings')` so the entry file keeps its margin under
  `kSourceCap`.
- `difficulty.lua`: the five difficulty profiles (`debug`, `easy`, `normal`, `hard`, `insane`), the current and
  plan difficulty values, and the helpers used by the generators and the hearts of a room.
- `items.lua`: the coin purse, the four-slot drawer, the typed item catalogue with prices, effects (`use` and
  `drop`) and readings (`read`, `readable`: the sentence of a manuscript and the book a book opens as), the
  ring of the cells around the knight the floor pickup takes (`collect`) and the burn of a room of the scroll of
  fire (`burn_room`), the dynamic registered items (`register`, `give`, `take`, `count`, `add_coins`, `space` and
  `droppable` for the quest keys), the deterministic floor pickups and persisted dropped items, the floor pickup
  that only takes an item the pack of the room can draw (`tile_anchors.box`, because the pack of the wood carries
  none of the tableware), the persisted `coins=`, `bag=`, `collected=`, `shops=` and `dropped=` lines, the change hook and sprite accessor, the
  `trade_quote` and `trade` two-sided exchanges with the shopkeeper purses, and the legacy Buy/Sell menu helpers of
  the three shopkeeper kinds (`merchant`, `blacksmith`, `tavern_keeper`); loaded with `require('items')` by the
  room, script, missions, settings and entry modules.
- `books.lua`: **the passages of the books** — the title of every book of the catalogue and the pools of places,
  people, things and hours of the office its sentences are made of, with `books.pages(id, seed)` drawing four or
  five pages of two sentences each by the id of the book and the seed of the run, so the same book of a run is the
  same twice and two books or two runs tell other things; loaded with `require('books')` by the settings view and
  drawn as pages by the `book` mode of `diary.lua`.
- `gaol.lua`: **the gaol of the run** — the `Break his chains` reply of a prisoner and the **What happened to you?**
  of a man already free (`gaol.option`, `gaol.story`: the three replies of where the chains were, the hour and the
  run to the door), the freeing that gives him his name and sends him running (`gaol.free`, with the hour and the
  place of `gaol.where_of`), the mark of the freed in a room read again (`gaol.mark`), the list of the men set free
  (`gaol.freed`, `gaol.count`), the `freed=` line of the save with `name|surname|hour|place` (`gaol.save_line`,
  `gaol.load_save`) and `gaol.new_run`; loaded with `require('gaol')` by `script.lua`, which spawns the freed men in
  the garden of the castle and keeps them out of the cells, and the entry calls it for the save of the run.
- `visions.lua`: **the visions of the dungeon** — the rooms of the run (`places_of` takes a record of `levels` and
  its doors, `make_room` builds and decorates it, and `path_between` walks its free cells by breadth-first), the
  people and the beasts of a room (`people_of`, `monsters_of` over the alive ones of its record), the three
  scenes (`plan_talk` with the bubbles of `dialogues.txt`, `plan_cross` through the
  door to the room of the other side, `plan_fight` with two of its beasts), the change of routine of the bell
  (`plan_routine`: the `script.act` of a person in the two hours) and the stories of the run (`kGaol.freed`,
  `kMissions.current`), the camera that follows the first figure, the bubble at the foot of the panel
  (`paint_bubble`), the paint of the room as the game paints it (`paint`: floor and rug, then the walls, the
  props and the figures by their depth) and the control over the page that paints it with `on_draw`;
  `visions.play` (the kind of scene: `idle`, `hour` or `scroll`), `visions.active`, `visions.scene` (the place,
  its room and the camera, for the tests and the probe) and the `visions.tick` that opens and closes them from the
  turn of the clock and the still knight, with the measures of the time it needs (`still_ms`, `rest_ms`,
  `duration_ms`, `step_ms`, `frame_ms`, `line_ms`); loaded with `require('visions')` by `settings.tick`, which is
  the turn the entry runs of every loop, and by the use of a manuscript of a vision.
- `manifest.json`: the page and the boards with a glass and touch (`lilygo-t5s3-epaper-pro`, `android-device`). **The
  Paper is out** (30/12/2026, the owner: *«treu el m5stack-paper de la llista compatible amb aquesta app»*): with the
  arena of two megabytes it is the board the app filled and where five cases of `test_apps` failed on a memory it did
  not have; the T5S3 gives it double and the phone has its own page.
- **No `res/tiles/` in the repository**: the fifteen `TPK2` packs are looked for first in the app's own
  `res/tiles/` and then in `/sd/data/dungeon_o_clock/`: `creatures` (768 `CRP2` sprites cut in their `RLE2`
  atlases), `items` (128 `CRP2` sprites of the two item sheets), `trees` (16 `CRP2` sprites of the trees sheet)
  and the zone packs (`forest`, `castle`, `abbey`, `catacombs`, `throne`, `feast`, `kitchen`, `barracks`,
  `stable`, `alchemy`, `dorm`, `courtyard` — 275 sprites each, 276 in `forest` and 343 in `abbey`, `feast` and
  `courtyard`), built by `tools/make_dungeon_o_clock_tiles.py`. `creatures` holds 36 generated knight frames under the old `knight_*`
  names (the idle and the three walk poses of the four sides), 252 NPC frames (idle and two walk poses in the
  four sides of the eighteen names, plus the six-row monk sheets with pray, sit and sleep) and 480 monster
  frames (the 32 frames of each of the twelve monsters and the three skeletons). Every zone pack holds 266 tile
  names (the 179 generated categories of the zone and the 87 furnishing props), `abbey` holds 73 more (its
  Cistercian additions, the replacement arcade bays and the empty beds and chairs) plus `heart_full`,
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
  tiles (four bed head directions and four chair facings) without any monk. The royal-garden prompt,
  `res/source/prompt_garden.md`/`.png` (`GARDEN_SLOTS`, `extract_garden`), lists 64 tiles for the walled garden (67 with the mirrored fountain and the low walls) —
  lawns, gravel, cobbles, flagstones and marble, the gravel path in four pieces, parterres, flower and herb beds,
  water, a stone rill, hedges, stone walls, a low wall and balustrades, round and twin arches, a rose arch, a trellis,
  an iron gate and a gate pillar, the great fountain and a wall fountain, a low basin, a sundial, a statue, an
  obelisk, an urn, a column, two benches, two topiaries, a pot, a planter, a birdbath, a low hedge, four palace
  trees, two bushes, a pool stair and a wheelbarrow — and they are packed into `courtyard.tpk`, the one the garden
  draws with (`statue` and `wall_corner` are `garden_statue` and `garden_wall_corner`, the names they would have
  taken being already in the packs). The extraction also derives some of them: `hedge_nw` is `hedge_ne` flipped,
  because the sheet draws that slot as a dark slab that does not read as a hedge; `fountain_small_nw` is the
  wall fountain flipped to look south, so the garden can set a pair of fountains each facing the way it stands
  beside; `low_wall_nw`/`low_wall_se` are the low wall read on the west and the east face, and `hedge_sw` is the
  hedge on the face of the front edge — 68 tiles of the garden in the pack. The pool stair is packed but no room places it: the three steps
  came drawn as a free-standing block of slabs, and on a lawn it reads as a staircase to nowhere. The monk prompts
  (`prompt_npc_monk.md`, `prompt_npc_monk_fat.md`, `prompt_npc_monk_old.md`) ask for six rows — idle, two
  walk poses, pray, sit and sleep — with the sit and sleep cells carrying only the monk so they can be drawn
  over those furniture tiles. All fifteen packs are built today.
- `res/source/prompt_shared.md`/`.png`: **the shared props sheet** — the 64 pieces every zone sheet would
  otherwise draw again (doors, arches, gates, stairs, platform, railings, fences, columns, lights, trees, wells,
  fountain, and the barrel, crate, chest, sack, basket, bucket, urn and rubble of every room). Where its PNG exists
  its art **wins in every pack**: `build()` of `tools/dungeon_new_tiles.py` replaces the zone's own drawing of the
  same slot (and the forest's differently-named trees and stones through `SHARED_ALIAS`). The scale-checked v3 atlases kept in git are left off the
  disk by `tools/make_disk.py` and are no longer read by the game. Two props only the feast sheet draws — the
  wine tun on its stand (`tun`, 86 x 96 px) and the firewood stack (`firewood`, 65 x 44 px), both slots of
  `prompt_zone_feast.png` that no other sheet has — are carried by every pack through `SHARED_EXTRA_SLOTS`.
  **The yew** (`tree_yew`, 120 x 132 px) is drawn by this sheet alone and no zone sheet has a slot for it, so it
  enters `forest.tpk` through `FOREST_SHARED_TREES` with the box of the wood's own trees (the anchor 12 px over
  its foot line, as `tree_oak` and `tree_dead`): the deep wood is the room that shows every tree a wood pack
  carries.
- `res/source/prompt_trees_seasons.md`: **the prompt of the oak of the deep wood through the four seasons** — one
  sheet, 4 x 4 slots, **the columns are the trees and the rows are the seasons**: four individual oaks (a young one,
  a full-grown one, a great one and an old gnarled one) and, down each column, the same tree in spring, summer,
  autumn and winter. Every slot is an oak — one species, four individuals and four moments —, the four columns differ
  in height (230, 300, 350 and 380 px), trunk and fork, no column is another enlarged, and the trunk, the fork and
  the foot are the same pixels in the four rows. Spring is a light lace of new leaf with catkins, summer the dense
  crown of the size table with a few acorns, autumn half the clumps with leaves falling inside the tree's own box,
  winter the bare boughs with a white cap of snow. The PNG (`prompt_trees_seasons.png`, 1254 x 1254, the same
  resolution as `prompt_trees.png`) is wired in `tools/dungeon_new_tiles.py` (`SEASON_OAKS`, `SEASON_ROWS`,
  `extract_seasons`): **one scale for the four seasons of a column** — the smallest of the two axes of its summer
  box — so the trunk and the foot come out the same in every row, and the sixteen go to a pack of their own,
  `seasons.tpk` (104 084 bytes, 10 `RLE2` atlases), with the season on the name: `tree_oak_young`,
  `tree_oak_mature`, `tree_oak_great` and `tree_oak_ancient` (`tree_oak_old` is a tree of the trees sheet already)
  with `_ver`, `_aestas`, `_autumnus` and `_hiems`. **The four oaks join the wood** (`kRole.plants.wood`, and so
  `any`), and the season of the run is what picks the row: `tile_anchors.locate` puts `M.season` — the Latin word
  the sign of the hour shows — on the bare name the layout asked for, so the same oak is the autumn tree on day 1
  and the winter tree on day 6, and a board without the pack draws `tree_oak` of the trees pack.
- `res/source/prompt_trees.md`/`.png`: **the trees sheet**, wired in `tools/dungeon_new_tiles.py` (`TREE_SLOTS`,
  `extract_trees`): sixteen mature trees (oak, old oak, beech, chestnut, pine, fir, cypress, poplar, birch, lime,
  willow, elm, fruit, blossom, yew and dead) at realistic size beside the 88 px knight (220 to 380 px tall) that
  replace the 130-160 px trees of `prompt_shared.md` and `prompt_garden.md`. Each tree is normalized to its
  prompt box (340 x 330 for the oak, 130 x 380 for the cypress and so on) with the anchor 12 px above its foot,
  and all sixteen live once in the shared `trees.tpk` (102 168 bytes, 10 `RLE2` atlases), together with the bush, the
  fallen log and the stump of the forest sheet (`TREE_EXTRA_SLOTS`): the two are the ground of every room that has a
  tree — the cloister, the orchard and the forest — and each zone sheet drew its own slot with something else, so the
  pack keeps the forest's two and the zone packs carry neither. The **shrubs** are a pack of their own
  (`bushes.tpk`, `BUSH_SLOTS` = `bush`, `bush_lilac`, `bush_rose`): the bush of the forest sheet and the lilac and the
  rose of the garden sheet, out of every zone pack — the zone sheets drew bones or a whole tree in the slot of the
  bush — so a room of any zone draws the same three. `tile_anchors.lua` asks `trees.tpk` first for any `tree_` name,
  a `log` or a `stump` (`is_tree`) and `bushes.tpk` for a `bush`, a `bush_lilac` or a `bush_rose`, and both packs are
  written whole or not at all: a build of one zone that does not carry the sheets they come from leaves the pack on
  the card as it is.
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
  `chair_abbey_facing_*` sprites come from the furnishing sheet, which draws the chair four times at four sizes
  (the back-facing pair is a third shorter). The front tile is kept as the one chair of
  the room: `abbey_chairs` leaves the sheet's SW drawing on the room's 2:1 camera (48 x 68, box `48, 68, 24, 57`)
  and renders the back view (`abbey_chair_back`) from a 3D model of the chair's parts (the seat slab, the four
  posts, the backrest board and the four stretchers) turned half a turn in the same camera and textured with the
  wood of the front tile. The seat is the same 48 x 24 diamond 23 px over the anchor in all four sprites, the
  chair has one volume, and each pair is an exact mirror; the back sprites are 48 x 59 (box `48, 59, 24, 47`),
  8 px shorter only because the backrest is at the near side of the 2:1 footprint. They are packed into every
  zone pack so the Great Hall, dining-hall and library chairs on both sides face the tables, together with the
  plain oak `abbey_table_nw_se` (84 x 84) that the library tables and desks use in every zone; the alchemy bench
  (`table`, the slot `alchemy_bench` of the alchemy sheet) was drawn with its tabletop on axes of +0.535 and
  -0.343, so
  `iso_alchemy_table` (`CATEGORY_ISO`) measures those slopes at the two corners of the rim and applies an affine
  matrix that turns them to the room's +-0.50, keeping the legs vertical and the height of the table (73 x 84 with
  its box `73, 84, 36, 66`, the laboratory on top intact). The plain oak `abbey_table_nw_se` of
  `prompt_zone_abbey_cloister.png` is drawn from a higher camera than the room (its top edges slope +0.600 and
  -0.670); `iso_abbey_table` recovers that camera from the two rim slopes of its silhouette, measures the
  tabletop's real sides and the table's height in it, and reprojects the sprite into the room's 2:1 camera by the
  3D change of projection (the top face by the camera matrix and the apron and legs by the planes of the two front
  faces), so it keeps its size and real proportions (84 x 79 with its box `84, 79, 41, 62`). The castle cabinet
  row (`FURNISH_WARDROBES`:
  the carved bookcases, display cabinets,
  armoires, wardrobes, gothic wardrobe, chests of drawers, linen cupboards and sideboards) came out at a shallow
  ~3:1 projection with uneven top and base slopes. `furnish_perspective` measures each sprite's boundary slopes
  with a small Hough-like search, then applies a per-sprite affine scale and shear that puts its horizontal edges
  back on the 2:1 room axes while preserving its height and vertical sides; if a slope is outside the safe range
  it falls back to a 0.72 horizontal squeeze. Each anchor box follows the transformed width and height. Some of
  those sprites came drawn with the front on the opposite face, so `FURNISH_FLIP` mirrors the wardrobe, gothic
  wardrobe, chest of drawers, sideboard and four carved bookcases to the face their `_facing_*` name asks for
  after the perspective transform. The bar `workbench_nw_se` came skewed (its top edges at -0.70 and +0.29) and
  goes through `iso_workbench`: a vertical shear and a 1% vertical scale that bring both edges to the 2:1 axes
  without touching the width, so the counter stays 92 x 96 (`tile_perspective` squeezed it to 72).
  **The shelves and cabinets of the room-furniture sheet** (`FURNISH_BOX_ISO`: `shelf_stocked_nw_se`,
  `shelf_empty_nw_se`, `cabinet_nw_se`, `cabinet_ne_sw`) are boxes drawn with their vertical edges leaning inwards
  towards the base and their base rim on other slopes than their lid (+0.36 and -0.70 against the lid's +0.50 and
  -0.69), where the room's boxes stand on vertical edges and +-0.50 rims. `iso_shelf` reads the lid's top quad
  from the silhouette and the body's three vertical edges from the long dark runs of the drawing, recovers the
  source camera from the lid's rims, measures the lid's and the body's real size and height in it, and reprojects
  the drawing into the room's 2:1 camera with one projective map (homography) per plane — the lid's top face and
  the two vertical faces of the body — so the body keeps its vertical edges and the same width from top to bottom
  and the lid keeps the overhang it was drawn with (`shelf_stocked_nw_se` 60 x 100, box `60, 100, 29, 86`;
  `cabinet_nw_se` 60 x 92, box `60, 92, 31, 79`). `tools/dungeon_table_check.py --table shelf` (or `cabinet`)
  draws the 2:1 lattice over the slot and over the packed sprite. **The bust** (`castle_statue_bust_facing_sw`)
  came out of the furnishing sheet squashed into its prompt box (88 x 96 for 88 x 131 of ink) and with its base
  rims at +0.37 and -0.52. `iso_bust` reads the two floor axes on the base rim of the silhouette (`bust_axes`) and
  sends the object's 3D frame to the room's with one linear map (`_axis_map`: the two floor axes solved exactly,
  the upright edge following it), resamples the whole drawing through that map and scales it down — the bust was
  nearly as wide as a full statue at 88 px and is 43 x 72, box `43, 72, 22, 61`, now, its base rims at +0.49 and
  -0.47. `tools/dungeon_table_check.py --table bust` draws the lattice over the slot and over the packed sprite.

  **Six props of the room-furniture sheet were drawn with their own floor axes and go through a 3D model of
  their boxes** (`_reproject`): the model is a set of boxes — and of the vault or the candles that stand on them
  — and every pixel of the room's projection is answered with the surface point it sees and sampled where the
  sheet's own projection drew that point. The model, not an affine map, is what keeps the uprights at their own
  height: a map of the two floor axes cannot do it, because sending (1, kx) and (1, ky) to (1, +-0.50) forces
  either a vertical scale (the height changes) or a horizontal one (the width changes). `iso_kneeler`
  (`kneeler_chapel_se`/`_sw`, base rims +0.67 and -0.73, 40 x 62 and 40 x 60), `iso_altar` (`altar_candles_nw_se`,
  +0.30 and -0.64, the block and its two candles, 82 x 114), `iso_chest` (the `chest` of the castle wing, whose
  depth is drawn short at -0.375: the body and the vault of its lid, 89 x 87; the other sheets draw their own
  chest at other sizes and are left alone) and `iso_sarcophagus` (`sarcophagus_effigy_ne_sw`, +0.46 and -0.27).
  The sarcophagus also walks the model the other way round (`_column_reproject`): `x` is the same in both
  projections, so the boxes give the vertical map of every column and the drawing above or below them travels
  with the box it touches. The cornice of the lid and the effigy rise over the modelled boxes, and sampling only
  what the boxes cover cut the lid's two long bands off; now 160 x 137 with its rims at +0.505 and -0.506, box
  `160, 137, 80, 97`.
  **The eight statues of the castle sheet** (`CASTLE_STATUES`: king, queen, the two knights, the two lions and the
  two saints) stand on plinths drawn on floor axes of +0.30..+0.37 and -0.35..-0.42, so their bases were rotated
  off the floor of every room they were placed in. `statue_base` reads each plinth off its own drawing — the two
  axes fitted on the bottom rim of the silhouette, the three corners of that rim and the plinth's height up to the
  widest band of the outline — and `iso_statue` sends the plinth through that box with the column walk, which
  carries the figure over it instead of stretching it: the rims are +-0.50 on all eight (`castle_statue_knight_facing_se`
  88 x 133, the king 88 x 144, the queen 88 x 143, the saint 88 x 139, the lion 88 x 111) and no ink of the
  drawing is left out. An affine map of the axes was not an option here: it would have made every statue half as
  tall again, since the vertical scale it needs is 1 / (0.325 + 0.350).

  **The four-poster bed of the castle wing** (`castle_bed_four_poster_facing_sw`/`_se`) is drawn in perspective
  and not the parallel way the room is: the sheet lays its base on +0.332/+0.462 but its canopy on +0.332/+0.315,
  so the roof of the bed came out flat against the floor. `iso_bed` models the body (155.8..211.8 x 80.8..155.8,
  height 0..88.5) and the slab of the canopy (158..209.6 x 81.35..155.25, 88.5..93.5) and walks the two boxes
  with `_column_reproject` (`x` = X - Y never changes, so the drawing itself fixes the roof at 51.6 wide x 73.9
  deep: a shorter one tore it in two halves). Before the walk the four corners of the canopy go through the
  homography of that plane (`_quad_rectify`) with the band of the valance 12 rows under the two near edges.
  `BED_CORNER_DROP` can take the four corners down, but a corner taken down turns the roof's own edges to 0.39
  against the +-0.50 of the walls and the floor: it reads as a twisted roof, so the four of them stay at 0. The
  finial of every corner is copied back on after the walk (`stamp`, `_ball`: the ball of the drawing itself,
  cut round, one per corner, because the map of the plane stretches it). 132 x 163, box `132, 163, 66, 130`,
  the base and the roof at +-0.50 and the posts at the height they were drawn with. The `_se` drawing is the same piece the other way round, so it goes
  through the model flipped.

  **The perspective of the garden sheet** is measured, not guessed: `panel_slope` runs the same Hough search
  over the top rail and over the base of a panel and says which slope holds `tools/dungeon_tile_audit.py`'s
  2:1 grid. `panel_perspective` then gives a wall panel a vertical shear that brings that slope to 0.5 (never
  touching the width, the anchor column kept) when the line holds at least 25 columns and is off by more than
  0.06: the balustrades came at 0.61 and 0.62 and `low_wall_ne` at 0.69, and all of them are 0.5 now
  (`balustrade_ne` 72 x 78, `low_wall_ne` 72 x 74). **A free-standing arch has no rail to read**: its crown is
  a curve, so the Hough locks onto a diagonal of the voussoirs (0.72 on `arch_round_ne`) and a shear on that
  line left the feet at 0.28, the right foot 9 px above the floor line. `stand_arch` reads the line of the two
  feet instead and shears on it, the anchor column kept, so both feet stand on the face of the cell
  (`arch_round_ne` 72 x 128, `arch_double_ne` 72 x 126); the sheet drew the cornice of an arcade 0.15 off its
  own feet, and the feet win. **The clipped hedge is a panel too**: `hedge_perspective` warps it on the 2:1
  grid and stands it 28 px over its anchor column, so `garden_slot_box` gives it the anchor of a wall (`ax` 8 on
  the north-east face, 64 on the north-west, `ay` 76) and not the free hedge of the abbey, which left the block
  32 px to the left and 16 px down in the middle of the lawn; `hedge_sw` is the same block anchored for the
  south-west face (`ax` 64, its base 30 px under the anchor) and closes the two front corners.
  **The curtain of the room is the dorm sheet's**: the throne and the feast sheets draw their curtain square to
  the page —a level rod with a swag tied back at the right— while the dorm sheet draws it on the wall already
  (rod on the slope of the 2:1 lattice, folds upright, hem on the base of the cell). Hung as it came, a frontal
  curtain read as a cloth floating in front of the stone, and `decor_sign` —which reads the edge of a drawing to
  choose its side— found no slope on it at all, so `curtain_ne` and `curtain_nw` were the same drawing and the
  west one hung off its anchor. Shearing the swag onto the plane of the wall with `_homography` fixed the
  slope but squeezed the folds into a dark rag (the owner: «es horrible»), so `curtain_panel` —one long row of
  ink near the top says a frontal curtain, a slope says one on the wall— is kept as the reading, and `build`
  gives every pack whose sheet drew the curtain as an elevation the dorm drawing
  (`curtain_ne` 64 x 108, box `64, 108, 8, 114`; `curtain_nw` its mirror, box `64, 108, 56, 114`).
  A wall corner has both faces, so `corner_perspective` applies an affine that puts one on +0.5 and
  the other on -0.5 (`garden_wall_corner` 128 x 96). `iso_edges` does the same for a block whose own two axes
  came off the grid: it measures the steepest slope up and the steepest down and maps them to +0.5 and -0.5
  with the width kept, so the garden `pool_steps` (whose steps were drawn at -0.70 and +0.67) is 128 x 97
  instead of 128 x 130. `prop_axes` does the same for a box prop whose two faces came off the grid: the garden
  `planter_stone` came at +0.39 and -0.34 and is 72 x 65 now, its two axes at +0.48 and -0.50. The furnishing
  sheet draws the sarcophagus along NW-SE, so the extractor mirrors
  `sarcophagus_effigy_ne_sw` to the NE-SW diagonal its name and the tomb rows expect. The 87 categories the layouts place and their boxes live with the other tiles in
  the zone packs. **A slot no room places is a `None` in `FURNISH_SLOTS`** (`tools/dungeon_new_tiles.py`): it keeps
  its place in the eight by eight grid of the sheet, it is not cut and not packed, and its name is gone from the
  anchors, the packs and the passable list of `roles.lua` (41 of the 128 slots are that today).
- `res/source/prompt_items_player.md`/`.png` and `res/source/prompt_items_quest.md`/`.png`: the two item sheets,
  each an 8 x 8 grid of 64 small `item_*` objects, wired in `tools/dungeon_new_tiles.py` (`ITEMS_SLOTS`): they pack
  into the shared `items.tpk` (128 sprites) and their boxes live in its entries. The player sheet holds the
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
- `res/marks.ttf`: the seven marks of the counters, Font Awesome Free 5.15.4 solid, drawn by `tools/make_keys.py
  --source <fa-solid-900.ttf> --family "lunokOS marks" --drop 57 --marks
  "dungeon=0x01,sun=0x02,flag-checkered=0x03,skull=0x04,map-marked-alt=0x05,scroll=0x06,coins=0x07"`, 2 508 bytes;
  the `drop` centres the ink in the line of 11 px a step of the outline face (the same trick as the reload mark).
- `res/reload.ttf`: the one-glyph reload mark (Font Awesome Free 5.15.4 `sync`, U+F021, code 1) of the old
  frameless New game button, kept from that key; made by `tools/make_keys.py --marks sync=0x01 --drop 67
  --family "lunokOS marks"` from the Font Awesome Free 5.15.4 solid face.
- `res/icon.png`, `res/icon-source.png`, `res/splash.png`: the launcher icon, its master and the splash of the
  start. The icon master is the drawing `res/source/icon.png` fitted to its square by
  `tools/make_dungeon_o_clock_art.py`, and `tools/make_icon.py` makes the 94 x 94 icon from it; the splash is the
  town that script composes from the zone packs of the emulator disk and the title drawing
  `res/source/Dungeon'o'clock title.png`.
- `tools/make_dungeon_o_clock_tiles.py`: reads the generated sheets, trims every sprite to its ink and packs the
  `creatures`, `items` and twelve zone packs from the atlases with the box in every entry;
  `tools/dungeon_new_tiles.py` holds the zone slots, category palettes, tile extractor and pack builder; each
  pack is refused over the 1.25 MiB preload budget the kernel gives a board with PSRAM (512 KiB without it,
  `pack_preload` in `ui.cpp`), identical drawings share an atlas rectangle, and identical `CRP2` descriptors share
  their payload offset. The atlases are compressed with LZ4 (`LZ4A`, `tools/lz4_block.py`): the `creatures` pack
  is 604 622 bytes for 768 sprites, the `items` pack 24 282 bytes for 128 sprites and the zone packs are 169 713
  (`kitchen.tpk`) to 239 170 bytes (`courtyard.tpk`), 257 sprites each, 302 in `abbey.tpk` (231 498) and `feast.tpk`
  (237 253), 313 in `courtyard.tpk` and 43 in `forest.tpk` (34 906, see above: the forest pack carries no
  furniture); `arches.tpk` is 16 228 bytes for its 13 bays.
- `tools/dungeon_unused_tiles.py`: **the tiles the game carries and never draws**. It reads the same list the
  fault check does — the palette and the layout of the 44 rooms, the catalogue of the plants (`kRole.plants`) and
  the names the engine writes itself (`ENGINE_NAMES`: the sixteen `path_*` masks of `grid.paint_path` and
  `grid.paint_fork`, the door frames `arch_`/`wood_gate_`/`door_open_`/`door_barred_`, the walls of `kRole.wall`,
  the two stairs, the four sprites of the interface, the `chest` of a mission and the `coins`) — against the tiles
  the card carries (the twelve zone packs and the five shared tile packs; `creatures.tpk` and `items.tpk` are the
  characters and the item objects and are counted apart; the sixteen oaks of `seasons.tpk` count as drawn when the
  oak they belong to is, because the layout asks the bare name and the season goes on it). **409 tiles carried, 409
  drawn, 0 unused** (25/12/2026):
  the 70 that nobody drew were read one by one: twenty of them were aliases or duplicated drawings and left the
  game, one (the abbey's cross altar, `altar_cross_nw_se`) was a drawing the game did not have anywhere else and
  came back to its pack, and the other 49 were placed by the layouts of the abbey and of the walled garden (see the
  packs above), so every tile a sheet draws is drawn by a room. The tool prints the count and, when it is not zero,
  writes `build/rooms/tiles/unused.png` with the tiles **at 1:1**, their name and the pack that keeps them.
- `tools/dungeon_tile_audit.py`: **the tiles of a pack over the 2:1 grid**, in a row, to see a wrong
  perspective. It draws every tile at its anchor box on the cell grid (red diagonals running down to the right,
  blue ones down to the left) and chains a panel and every `path_*` tile three times along its own direction, so a
  row of them either lines up or shows the break; the green crosses mark the cell anchor of each copy. It prints the slope of the
  top and of the base of every tile and flags the panels off the 2:1 axes. `--fresh` reads the garden tiles
  from `res/source/prompt_garden.png` instead of the pack, so a fix is seen before the packs are rebuilt.
- `tools/dungeon_wall_rows.py`: **the continuity of the wall families, in a row and in both directions**. Every
  family of a zone pack (`wall`, `wall_alt`, `wall_cracked`, `wall_reinforced`, `wall_ruined`, `wall_low` and the
  abbey's plain and furnished ones) is laid in an L — four copies of its `_ne` frame along the north-east wall and
  four of its `_nw` frame along the north-west wall, at the engine's own offsets — with the 2:1 lattice over the
  floor and over the top rail of the family itself, so a joint that steps is read at a glance. It fits the foot of
  a run of four copies (the composed silhouette, not one tile) and prints its slope, the step left at each joint
  (`(slope - 0.5) * 64` px per tile) and the worst distance of the foot from that line. The castle walls, the five
  plain families of the courtyard, the thirteen of the abbey and the six of the throne sit at +0.50 with a worst
  distance of 3.4 to 4.5 px (the moulded foot of the piers); the abbey's `wall_bench`, `wall_bench_b` and
  `wall_lavatorium` read the bench and the trough in front, not the foot, and the abbey's `wall_reinforced` keeps
  its rail at +0.42.
  **The walls of the throne pack** (the pack the chapel and the keep of the castle are drawn with) came out with
  their foot at +0.43 and their rail at +0.50, so every joint of a run stepped. The rectifying is
  `wall_rectify` inside `iso_walls` (`WALL_RECTIFY_ZONES`, the throne only): it measures the foot and the rail of
  the face itself — `_wall_face_lines`, the median of the pairwise slopes over the columns that hold a full face —
  and puts both on the lattice with the height of the face made constant, column by column, the anchor column
  keeping its foot where it was. An affine was not an option: a shear that takes the foot home leaves the rail at
  +0.58 and a vertical scale moves the rail as far as the foot. The 24 frames are at foot and rail +-0.500,
  `wall_ne` 130 px tall, `wall_nw` 131, `wall_se` 121, and the corner is built from the two plain walls so it
  follows. The other sheets measure the same in places and wait for their word (the courtyard's `wall_stone` and
  the abbey's `wall_reinforced`).
- `/data/dungeon_o_clock/game.txt` (format 16), `/data/dungeon_o_clock/levels.txt` (format 12), the `cache` session
  (version 24) and the `t...` view blocks: run data, not in the repository.
