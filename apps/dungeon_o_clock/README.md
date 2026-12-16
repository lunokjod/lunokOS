# Dungeon o'clock

An endless open isometric castle where every map is a single room. Every dungeon starts with the same three elements:
a forest exterior on one side of a large walled castle and on the other side the ruined catacombs, with a forest walk
joining the castle gate to the catacombs entrance. The 5 x 3 base plan has fifteen rooms — castle, forest, garden,
deep forest, ten catacomb rooms (corridor, dining, kitchen, bedroom, barracks, torture prison, chapel, library,
armory and forge) and the deepest catacombs — plus six corridor levels in the catacomb links, for twenty-one room
levels in all. The plan is a single route: castle, forest start, garden, deep forest, the catacombs entry, the ten
catacomb rooms in a snake and the deepest catacombs at the far end; every room is reachable and the exit always has a
route from the entrance. Each room and corridor is generated and played as its own level. Crossing a door or stair
opens the linked level; visited levels are saved in `/data/dungeon_o_clock/levels.txt` so walking back returns to the
earlier rooms with their enemy and heart state. Fence gates in the exterior only connect forest and garden zones; the
castle is entered through its walled gate, the castle carries the real up staircase and the catacombs the real down
staircase. A tap resolves the shortest path to a tile, or to a skeleton to attack it when adjacent, and the knight
walks smoothly with the walk animation. Hearts lie on the floor of every area and restore one lost life when the
knight walks over them. The tiles are drawn at the normal display size; when a room is wider than the paper the view
advances by trams, whole viewport jumps with a two-cell overlap. The deepest catacombs hold the down staircase; it
completes the dungeon, shows the counters of cleared dungeons and killed monsters, and generates the next dungeon.

## The game

- **Tap any reachable tile** and the app resolves the shortest path from the knight to it (breadth-first search over
  the room cells and portals, never through props, doors or stairs). The knight walks the path cell by cell,
  interpolating between cell centres with the two walk poses from the atlas. A tap on a tile with no path (a blocked
  prop, a wall or outside the map) does nothing; taps while the knight is walking are ignored.
- **One room is one map.** The map window shows only the current single-room level: the room floor, its back walls,
  wall props, furniture and surface props, and the threshold cells of the doors in front. If the room fits the map
  window it is centred. If it is wider or taller, the view moves by trams: whole viewport positions with a two-cell
  overlap, chosen so the knight stays inside the margins, not a continuous drag; the current tram is kept while it is
  still valid, so a step inside it does not move the view. Changing a tram or loading another room shows a centered
  `Loading...` panel on the map canvas first, then redraws the whole map window; a step inside the current tram only
  repaints the knight's old and new rectangles.
- **Every door is a functional portal to another room level.** Horizontal doors connect left and right rooms, vertical
  doors connect the top and bottom rooms. Every door has an extra threshold tile on the far side of its wall: the door
  frame is on the room wall or on the neighbouring threshold tile, the walkable foot is inside the room, and tapping
  the threshold tile resolves a path to the foot and crosses to the linked room. The door in the destination room back
  to the room just left is the return portal; the knight appears at its foot. Every room level created is recorded,
  so crossing the same door back returns to the saved room with its layout, theme, door links, enemy state and hearts.
  The entrance cell in the forest is only the marker where the knight starts.
- **Forest, castle and catacombs.** The forest start room is an outdoor area with grass, dirt, flowers, trees and
  ruins. It joins the castle on one side through a walled cobblestone gatehouse and the catacombs on the other side
  through the garden and deep-forest walk: dirt paths cross the trees and connect the castle gate, the fence gates and
  the stone arch that opens into the ruined catacombs. The castle is a larger 14..16 by 12..14 room, decorated with
  columns, banners, fireplaces, tapestries, armour, thrones, tables and feasts, and it holds the real up staircase.
  The catacombs are a ruined, mixed-decoration zone of ten themed interior rooms and corridor levels ending in the
  deepest catacombs with the real down staircase. The down staircase completes the dungeon: the cleared-dungeon
  counter goes up once per dungeon, the depth goes up by one, the steps restart at zero, a new seed builds a new
  dungeon plan, and the knight arrives at the forest entrance of its forest start room. The castle up staircase goes
  back to the previous dungeon using the inverse seed step, the cleared-dungeon counter does not change, the steps
  restart at zero, and the knight arrives at the down staircase's foot of its deepest catacombs room. Dungeons extend
  upward and downward without a last one; the total killed-monster counter is kept across dungeons and across a death.
- **Skeleton enemies and combat.** The catacombs hold the most dangerous skeletons: one per room from the three
  baked variants — `skeleton_unarmed` (2 HP, 1 damage), `skeleton_sword` (3 HP, 1 damage) and `skeleton_axe` (4 HP,
  1 damage) — chosen by the seed; the castle holds zero or one, the corridors zero or one and the outdoor zones hold
  none. A skeleton in the knight's room wakes when the knight comes within six cells: on the enemy turn after each
  knight action it steps one walk-animated cell towards the knight, or attacks with its attack animation when adjacent.
  When a live skeleton is one square away from the knight (and the step between them can be crossed), the knight
  attacks it automatically at the start of his turn; tapping an adjacent skeleton attacks it at once, and tapping a
  farther skeleton walks to the nearest free cell beside it and attacks on arrival. Each knight hit takes one HP from
  the skeleton, plays its hit animation and removes it (as a death-frame corpse) at zero. The knight has 6 HP shown by
  the six hearts at the top; a hit plays the knight's hit animation and reaching zero plays the death animation and
  restarts the current dungeon at its forest start room with full health, clearing the saved rooms of that dungeon.
  Hearts on the map restore one lost HP when the knight steps on them and stay untouched when he is at full health.
  Enemies act only after the knight finishes a walk or an attack, so a whole resolved path finishes before the
  skeletons move.
- **No top bar; circular war map.** The page has no title and no back button. The first line shows the current
  dungeon number and, on the right, one heart per remaining hit —a full heart for each HP left and an empty outline
  for each lost hit— and the second line shows the counters `Cleared N  Kills M` (dungeons completed and monsters
  killed in the run). The three taps stay given to the page (the map reads taps). A circular war map sits in the
  bottom-right corner of the page outside the map canvas, so it covers no tile: a 168 px canvas with a thick 4 px
  ink ring showing a local view of the known dungeon plan centred on the knight (he is always the filled mark at the
  centre) in two colours, ink on paper. The visited base rooms sit next to each other on the 5 x 3 grid with their own
  width/height proportions (long rooms look long and narrow rooms look narrow, with corridor levels as narrow connector
  boxes), zoomed to show roughly two rooms across; each door opening has a thick outward arrow, the castle carries an
  up stair mark, the catacombs carry a down stair mark, there is no floor fill, the living skeletons of the current
  room are crossed marks, and the drawing is clipped inside the ring. The hint wraps in the
  lower-left area beside the minimap, so the map keeps its full width and most of its height. The step count is
  kept in the saved game and in the probe.
- **New game with confirmation.** An 84 x 84 px frameless button sits in the lower-left corner above the hint and
  shows only the reload mark of `res/reload.ttf` (no word, no border, no shadow). Pressing it opens the system
  `ui.dialog` card `Are you sure?` with `Keep` as the default door and `New game` as the other. Only `New game`
  resets the run: a fresh seed, depth 1, full health, zero steps, cleared dungeons and kills, empty saved room levels,
  the forest start and a clean view cache; cancelling leaves the game untouched.

## The generator

Every dungeon plan is generated from a seed with a small deterministic linear congruential generator (`next_seed` /
`rnd` in `dungeon_o_clock.lua`). The previous dungeon seed is the modular inverse step (`prev_seed`), so going up and
returning down restores exactly the same dungeon. Every plan uses the same five design stages for a room: choose the
room type (room, corridor, catacomb or forest), choose its size, place the floor, place the walls and portals, and place
the decoration. The plan is fixed around the forest walk between castle and catacombs; the seed chooses room sizes and
shapes, which six catacomb links become corridors, the ten catacomb themes' placement and the room seeds; only the
current room or corridor is built.

1. **A 5 x 3 room plan with forest zones, castle, catacombs and corridor levels.** The plan is fixed around the three
   starting elements: `castle` (14..16 by 12..14) at the bottom-left, `forest` (13..15 by 11..13) beside it as the
   start room, `garden` and `forest_deep` continuing the forest walk to the right, ten catacomb slots for one each of
   `corridor`, `dining`, `kitchen`, `bedroom`, `barracks`, `prison`, `chapel`, `library`, `armory` and `forge` filling
   the rest of the grid, and `catacombs` (10..12 by 9..11) at the top-right as the exit with the down staircase. The
   plan is a single route: castle, forest gate, garden, deep forest, the catacombs entry, the ten themed rooms in row
   two and row one and the deepest catacombs; the forest's left side connects to the castle through its walled gate and
   its right side to the catacombs through the garden, deep forest and a stone arch. Six of the catacomb links become
   an extra corridor level (6..9 by 3..4 horizontal or 3..4 by 6..9 vertical) with a door at each end. Every room is
   reachable from the start (room 12) and the exit (room 5) has a route from it. Each room has its own deterministic
   room seed derived from the dungeon seed and its id.
2. **Doors become room portals.** Every link has a door on an interior row or column that fits both connected rooms,
   including the narrow corridor ends. Every door has an extra threshold tile on the far side of its wall: the top room
   gets a threshold row below its bottom wall, the bottom room gets a threshold row above its top wall, the left room
   gets a threshold column past its right wall and the right room gets a threshold column before its left wall. The
   portal cell is that extra threshold tile and its protected foot is the boundary cell inside the room; the door
   frame (`wall_arch_open_edge_*` or `wall_door_open_edge_*`) is on the cell that owns the wall.
3. **A room map is one room.** The interior room is the generated width by height floor; the map adds one extra
   threshold row for a top or bottom door and one extra threshold column for a left or right door, holding only those
   portal cells. A door is entered only from its protected foot cell; a path never crosses a portal cell in the middle.
   The entrance cell, every portal cell and every portal foot are protected from props and skeletons. Each theme has its
   own floor tile, floor-prop palette, wall-prop palettes for the NE and NW walls, rugs, featured piece (long table,
   bed-side table, workbench, altar, torture rack area...) and surface props. The forest start room uses the outdoor
   atlas: mixed grass, leaf litter, roots, dirt and wildflower ground with dense trees, stumps, bushes, boulders, rubble
   and fallen logs in place of furniture, and it has open boundaries with wooden fence gates on the doors. A dirt path
   crosses the trees from the top entrance to a walled castle gatehouse in the bottom-left of the room and branches to
   the garden fence: the gatehouse uses cobblestone ground, `wall_straight_edge_ne/nw` walls, a
   `wall_corner_edges_ne_nw` corner, torches, banners and a `wall_arch_open_edge_ne` gate; that gate is the portal to
   the castle level and the gatehouse walls are solid collision (the player cannot walk through them). The garden and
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
   chairs, tables, rugs, columns and banners among skulls, bones, coffins, sarcophagi, cages and rubble; their down
   staircase stands in a clear interior cell with its foot one cell inside. The corridor uses mixed slab and cracked
   floors with braziers, lamps, statues and wall torches;
   the dining room a long table and checker floor; the kitchen brick floor, workbench and stores; the bedroom beds and
   chests; the barracks bunks, weapon racks and a map table; the prison straw, cages, pillories and blocked cells; the
   deepest catacombs use cracked and rough floors with coffins, sarcophagi, cages and bones. The new castle decorations
   are shared where they belong, from the dining room's high-back chairs and sideboard to the chapel's statues and
   round rugs, the library's carved bookcases and the corridor's statues, lamps and vessels.
4. **Prison cells.** Inside the prison room two or three interior cells become blocked cells with a barred door edge
   and wall, a cage, iron maiden or pillory and a grate or cracked floor; each cell is kept only if the route between
   every portal foot and the entrance still exists.
5. **Walls and corners on the room backs.** A cell in the top row gets an NE wall; a cell in the left column gets an
   NW wall; the top-left corner gets `wall_corner_edges_ne_nw`. Door frames and the entrance or stair arches replace the
   wall variant on the matching edge. The castle's NE and NW walls draw one of the nine carved `castle_wall_*` styles
   (royal ashlar, carved arches, royal relief, wainscot, gothic tracery, fresco, pilasters, niche and stained glass);
   wall props mount on any of those castle wall variants. The forest start room is open, has no rugs, and its door
   edges carry the outdoor wooden fence gate instead of a wall frame; garden and deep forest keep fence gates between
   the exterior zones, while the deep forest opens into the catacombs through a stone arch.
   The gatehouse adds its own walls and gate inside the forest at the bottom-left, lit with torches, lanterns and
   banners; the forest walk opens into the catacombs through a stone arch. Ruined rooms use a cracked/reinforced wall
   mix, while the castle and catacombs carry dense wall decoration (paintings, tapestries, curtains, banners, torches,
   sconces, mirrors, shields, halberds, skulls, chains and cages).
6. **Entrance, castle and stairs are never missing.** The forest start room gets its entrance cell on the top row;
   it is only the marker where the knight starts. Its castle gatehouse is a 5..7 by 5..6 area in the bottom-left with
   a blocked wall perimeter and only the protected arch gate open, and a breadth-first path from the entrance to the
   gate and to the garden fence is painted with `path_dirt_edges_*` tiles and protected from props; garden and deep
   forest paint their own paths between the exterior doors. The castle's up staircase (`stairs_up_ne_rise_48`) and the
   deepest catacombs' recessed down staircase (`stairs_down_ne_recessed`) are placed in interior room cells with the
   walkable foot one cell inside, so the knight reaches the staircase and the `Loading` transition without stepping
   through a wall. A dungeon always has its entrance, its castle staircase and its exit; the exit room is always
   reachable from the start room.
7. **Props without blocking the way.** Each room gets its featured piece first; the castle also places one chair, one
   storage piece, one statue and one light from its sets, then the room's random palette props capped by its floor
   area (`width * height / 7`, so small rooms are never crammed and large rooms stay detailed). Extra columns are one
   or two in ordinary rooms and four to six in the castle, only in rooms larger than 3 x 3 and at least 28 cells;
   wall props are two to four in ordinary rooms and five to eight in the castle and the deepest catacombs. Every
   blocking prop is added only if a breadth-first search from the entrance or first portal foot still reaches every
   portal foot. A final check after all the furniture repeats that walk; if it ever fails, the blocking props are
   removed and a prison cell's barred wall and floor are restored so every portal stays reachable. A rug is drawn under
   one of the room cells (always in the castle). Wall props are mounted on straight, cracked, reinforced or carved
   castle walls (never on protected cells, corners or openings). Surface props sit on the featured table, altar or
   workbench; all fifty new castle table items are spread across the ten room features so every one can appear.
8. **Skeletons, hearts and saved rooms.** Catacomb rooms get one skeleton, the castle and corridors zero or one,
   and the outdoor zones none. When a room level is created for the first time, its enemies are placed on free
   room cells away from entrance, stairs, portal cells and feet; each candidate is kept only if the walk to every
   portal foot still exists. One heart lies in each outdoor area, three in the castle and the deepest catacombs, one or
   two in the themed rooms and zero or one in a corridor; hearts do not block movement and are collected only when the
   knight is not at full health. The room state (theme, size, room seed, the variant, cell, HP and alive flag of every
   skeleton and the remaining heart cells) is written to `levels.txt`; when the knight returns through a door, the room
   is rebuilt from the same descriptor and the saved skeletons and hearts are restored exactly. A saved enemy is only
   restored on a valid free cell and only if the path to every portal foot remains open; the final connectivity check
   covers the room with its enemies in place.
9. **The game and the levels are stored separately.** `game.txt` holds the current dungeon seed, signed depth, current
   room id, size, steps, player cell, HP, cleared dungeons, cleared-dungeon seeds and killed monsters. `levels.txt`
   holds one record per room or corridor level ever created, keyed by dungeon seed and room id. The map and the view camera are
   derived deterministically from the room descriptor and the player's cell. The probe's `connected=1` reports the
   final BFS check to every portal foot, and its `dungeon start=... exit=... reachable=1` line reports that the exit
   room is another room reachable from the start.

## The drawing and the tileset

The app reads its transparent sprites from one 2-bit RLE pack, `res/tiles/tiles.tpk` (393 895 bytes instead of 691
PNG files, which did not fit the flash because each file costs a filesystem block), cut by
`tools/make_dungeon_o_clock_tiles.py` from `res/source/dungeon_base_eink_v3.png/.json`,
`res/source/dungeon_props_eink_v3.png/.json`, `res/source/outdoor_eink_v3_detailed.png/.json`,
`res/source/castle_decor_eink_v3.png/.json`, `res/source/knight_eink_v3.png/.json` and
`res/source/skeleton_eink_v3.png/.json`. All sprites are two-colour (black ink on white paper, transparent
elsewhere) and each frame is an `RLE2` image: two bits per pixel (0 transparent, 1 ink, 2 paper) with row runs, a
transparent-row token and a repeated-row token. The pack is `TPK2`: a small FNV-1a hash table and a fixed directory
of names, offsets and sizes. A path `/res/tiles/tiles.tpk#name` selects a sprite; the kernel decodes that `RLE2`
frame and keeps decoded `/apps/` pictures in a bounded LRU (`canvas_image`, 32 entries, 384 KB), so within one app
run each sprite is read and decoded once and later draws use the cached rows.

- **All 279 castle decor frames** are extracted. Each frame uses its `frame` and `cell_pivot_px`; it is scaled 2x like
  the v3 tiles when it fits the 128 x 160 box. The four-poster beds and the long hall/runner and round rugs, which
  would exceed the box at 2x, are kept native at 1x so nothing is clipped. The carved wall replacements and wall props
  use 2x and match the old wall geometry exactly; the four edge orientations are extracted, with the NE and NW edges
  selected for the back walls and the SE/SW edges kept for future front-face use.

- **Normal box and anchor.** Every v3 frame is cropped by its `frame` rectangle and placed using `cell_pivot_px` at
  the normal display scale 2 into a 128 x 160 transparent PNG whose cell anchor is `(64, 128)`. The frame geometry is
  kept exact at that size: the floor diamond is 128 x 64, the cell-centre step is `(64, 32)`, walls rise up to 128 px
  above the cell centre, and wall props and surface props carry the mount/elevation already baked by `cell_pivot_px`.
- **The knight and the skeletons** come from `knight_eink_v3` and `skeleton_eink_v3`: the knight's body and held
  equipment layers (heater shield in the left hand, longsword in the right hand) are composited in the animation's
  `equipment_draw_order`, and the three skeleton variants are used as the atlas bakes them. Both use the four grid
  directions (`se`, `sw`, `ne`, `nw`) and their idle, walk, attack, hit and death frames. Character sprites use a
  240 x 180 box with the cell anchor at `(120, 128)` because attack swings and death poses do not fit the tighter
  128 x 160 tile box; the tile sprites keep that 128 x 160 box and anchor `(64, 128)`.
- **Only the current section is drawn.** Floors of the current room and its doorway threshold cells are drawn first,
  then a depth-ordered pass (`row + col`) draws rugs, the NE and NW walls, the wall prop, the floor prop and surface
  props over it. Characters are not baked into the cached base: the knight and the skeletons are merged with the
  static layers in a single isometric order `(world y, world x, layer)`. The layer puts a wall behind the prop of
  its own cell and a character in front of the walls and props of its own cell, and every static item that comes
  after the rearmost character is redrawn over the characters so a wall, column or table in front of a character
  occludes it while one behind does not. Dead skeletons stay in the same order as corpses. Cells outside the current
  section are never handed to `cv:image`, and a doorway threshold only draws its door frame. Sprite boxes are culled
  against the map window.
- **Cached tile layer of the view.** Each room tram view is drawn from the tile sprites once, captured into a
  session block named `t<room>_<camera x>_<camera y>` with a 16-byte header and one bit per pixel (the base only uses
  ink 0 and paper 15; about 40 KB on a 524 x 600 map window), at most six views. A later visit of the same room, a
  tram change back or a new open of the app reuses that block with one `canvas:blit` of the dirty rectangle and
  decodes no tile at all. The session block key is registered in the small `cache` session with a signature of the
  tile version, dungeon seed, current room id, theme, room size and view size; entering another room level, a new
  dungeon or a resize destroys the registered blocks and writes a new signature. Blocks use `alive()` and are
  re-requested when the allocator gives them back; without room for a block the app still draws the view directly, and
  if a cached `canvas:blit` fails for want of memory the dirty rectangle is redrawn from the tile sprites directly so
  it is never left stale. A cache hit skips the `Loading...` panel and goes straight to the single `gld16` present.
- **Minimal canvas and glass changes.** Inside the current view a move only invalidates the union of the old and new
  knight rectangles, and `draw_map` blits only that rectangle from the cached base. The circular war map changes with
  the player cell and the enemies, so that rectangle is joined with the minimap box when it changes and the clean
  `gld16` pass covers both. Crossing a door, a stair or a tram blits the cached view once and invalidates the map
  canvas. The tile colours are only ink 0 and paper 15, so the app uses the
  two refresh qualities for that drawing: `gld16` for whole section redraws and for the final clean of the walked
  rectangle together with the status, counter, heart and hint changes (it lands exactly on both levels without
  flashing), and `du` for the cheap intermediate frames of the walk and for the transient `Loading...` panel while the
  paper is restored from the cached base behind the sprite; the new view is then presented with `gld16`. Combat
  animations run as a non-blocking state machine, use fewer frames per action, and the widget texts and hearts are
  updated together with the one `gld16` clean at the end of the whole turn, so no `du` frame carries a pending text
  update. The first touch after building the page flushes the pending page damage in its own present before moving
  only when there is damage to flush.

The tool also writes the 448 x 448 launcher icon master (`res/icon-source.png`); `tools/make_icon.py` turns it into
`res/icon.png`.

## The state session and the game data

The page has the status, counter and hint labels, the hearts canvas, the map canvas, the minimap canvas and the
New game button, so `sys.session('state', 1024)` keeps just the layout version `v8`. The current game lives in `/data/dungeon_o_clock/game.txt` (format
`dungeon_o_clock 11`):

```
dungeon_o_clock 11
depth=1
steps=0
seed=7
room=12
player=4,6
size=6x6
hp=6
cleared=0
kills=0
cleared_seeds=
```

`room` is the local room level id inside the current dungeon plan; `size` is the width x height of the single room
map window, including a doorway threshold row or column when present. The loader rebuilds the room from the plan and
its saved level record, checks the saved size and player cell, and falls back to a new game when they do not match.
`hp` is restored from the save. `cleared_seeds` lists the seeds of dungeons already cleared so going up and down the
same staircase does not count the same dungeon twice.

The created room and corridor levels live in `/data/dungeon_o_clock/levels.txt` (format `dungeon_o_clock_levels 7`);
each line is one room level:

```
dungeon_o_clock_levels 7
7|12|forest|13|11|1025555898||5,7
7|2|corridor|6|6|123456789|skeleton_unarmed,2,3,2,1;skeleton_sword,4,4,3,0|3,5
```

The fields are dungeon seed, room id, theme, interior width, interior height, room seed, a semicolon-separated list of
enemy snapshots (`variant,row,col,hp,alive`) and a semicolon-separated list of the remaining hearts (`row,col`). A
room record is created the first time the room is entered and is updated whenever the game is saved, so a later visit
through the same door restores the same layout and the saved enemy positions, health and hearts.

The camera is not saved: it is computed from the player's current room and tram when the app opens or the room
changes. The path itself is not saved either: the game file is written when a walk ends, when a room door or a
staircase is used, on death and on pause or close, so closing the app in the middle of a walk keeps the last arrived
cell. A quiet return composes the page and uses `ui.forget_damage()` instead of presenting it again. The tile cache
lives in the `cache` and `t...` session blocks and is left on the card when the app closes; another room, a new
dungeon or a resize empties it.

## The probe

`run dungeon_o_clock "probe seed=7"` prints the view geometry, the current single-room level, the grid (`.`
walkable floor, `o` blocked floor, `E` entrance, `D` door portal, `U` up staircase, `X` down staircase, `_` no cell),
every portal with its foot and destination, the cache counters, combat and the state with the camera, HP, counters and
current room:

```
[dungeon_o_clock] view x=8 y=168 w=524 h=600 cam=... step=64,32 anchor=64,128
[dungeon_o_clock] plan rooms=21 corridors=6 start_size=14x12 exit_size=11x10
[dungeon_o_clock] forest path=... castle=...
[dungeon_o_clock] level depth=1 seed=7 room=12 theme=forest cols=15 rows=12 floor=... visible=... connected=1
[dungeon_o_clock] grid ...
[dungeon_o_clock] portal door 1,3 foot=2,3 to=13
[dungeon_o_clock] portal door 4,5 foot=4,4 to=11
[dungeon_o_clock] cache hit=0 miss=1
[dungeon_o_clock] combat hp=6 enemies=... hearts=1
[dungeon_o_clock] state depth=1 steps=0 player=... seed=7 cam=... hp=6 cleared=0 kills=0 room=12
```

A view change that shows the loading panel (a cache miss) prints `[dungeon_o_clock] loading`. The state line is printed
again when a walk finishes and after changing room or dungeon.

## Files

- `dungeon_o_clock.lua`: the generator, section camera, section-only drawing, finger handling and persistence.
- `roles.lua`: the theme palettes, prop lists and wall-name selector, loaded with `require('roles')` so the entry file
  stays under the source ceiling; its name-group lists carry all 279 castle decor frames (36 carved wall edges, 82 wall
  props, 84 floor props, 27 rugs and 50 table items).
- `minimap.lua`: the two-colour circular minimap, loaded with `require('minimap')`; draws the visited rooms with their
  actual width/height proportions, door arrows and stair marks, clipped inside the ring.
- `manifest.json`: the page and the two boards with a glass and touch (`m5stack-paper`, `lilygo-t5s3-epaper-pro`).
- `res/tiles/tiles.tpk`: the single `TPK2` pack with all 691 sprites as `RLE2` frames: the v3 base, props, outdoor
  and castle decor atlases including the cobblestone, farmland crops and ploughed fields, leaf litter and roots, hay
  bales, well, 16 `path_dirt_edges_*` path masks, the 279 castle decor sprites, the recessed down staircase
  (128 x 160), two hearts (36 x 36, full and empty), 44 knight sprites (240 x 180) from `knight_eink_v3` and 132
  skeleton sprites (240 x 180) from `skeleton_eink_v3`.
- `res/source/`: `dungeon_base_eink_v3.png/.json`, `dungeon_props_eink_v3.png/.json`,
  `outdoor_eink_v3_detailed.png/.json`, `castle_decor_eink_v3.png/.json`, `knight_eink_v3.png/.json`,
  `skeleton_eink_v3.png/.json` and `disfunctional/` with the older atlases (including the previous
  `outdoor_eink_v3_clean.png/.json`); kept in git and left off the disk by `tools/make_disk.py`.
- `res/reload.ttf`: the one-glyph reload mark (Font Awesome `sync`, U+F021, code 1) used by the frameless New
  game button; made by `tools/make_keys.py --marks sync=0x01 --drop 67 --family "lunokOS marks"` from Font Awesome
  Free 5.15.4.
- `res/icon.png`, `res/icon-source.png`: the launcher icon and its master.
- `tools/make_dungeon_o_clock_tiles.py`: cuts the dungeon, outdoor and castle decor sprites (all 279 castle source
  frames, with the 1x fallback for the frames too large for the 128 x 160 box), draws the full and empty hearts and
  the recessed down staircase, packs all sprites into `res/tiles/tiles.tpk` as `RLE2` frames and writes the icon
  master.
- `/data/dungeon_o_clock/game.txt` (format 11), `/data/dungeon_o_clock/levels.txt` (format 7), the `cache` session
  (version 12) and the `t...` view blocks: run data, not in the repository.
