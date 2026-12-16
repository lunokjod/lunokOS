# Dungeon o'clock

An endless open isometric castle where every map is a single room. A dungeon plan is still a 4 x 3 layout of twelve
themed rooms — forest, corridor, royal hall, dining room, kitchen, bedroom, military barracks, prison with cells, chapel,
library, armory and forge — but each room is generated and played as its own level. Crossing a door opens the linked
room level; visited levels are saved in `/data/dungeon_o_clock/levels.txt` so walking back through the doors returns to
the earlier rooms with their enemy state. A tap resolves the shortest path to a tile, or to a skeleton to attack it
when adjacent, and the knight walks smoothly with the walk animation. The tiles are drawn at the normal display size;
when a room is wider than the paper the view advances by trams, whole viewport jumps with a two-cell overlap. The forest
start room has the up staircase, the royal hall has the down staircase; the down staircase completes the dungeon, shows the
counters of cleared dungeons and killed monsters, and generates the next dungeon.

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
  so crossing the same door back returns to the saved room with its layout, theme, door links and enemy state. The
  entrance cell in the forest is only the marker where the knight starts.
- **The stairs join dungeons.** Both the outdoor up steps in the forest start room and the recessed down staircase in the royal
  hall room are entered only from their foot. Tapping one resolves a path to its foot and travels on arrival. The down
  staircase completes the dungeon: the cleared-dungeon counter goes up once per dungeon, the depth goes up by one, the
  steps restart at zero, a new seed builds a new dungeon plan, and the knight arrives at the up staircase's foot of its
  forest start room. The up staircase goes back to the previous dungeon using the inverse seed step, the cleared-dungeon
  counter does not change, the steps restart at zero, and the knight arrives at the down staircase's foot of its royal
  hall room. Dungeons extend upward and downward without a last one; the total killed-monster counter is kept across
  dungeons and across a death.
- **Skeleton enemies and combat.** Each room after the forest holds one or two skeletons from the three baked variants:
  `skeleton_unarmed` (2 HP, 1 damage), `skeleton_sword` (3 HP, 1 damage) and `skeleton_axe` (4 HP, 2 damage), chosen by
  the seed. A skeleton in the knight's room wakes when the knight comes within six cells: on the enemy turn after each
  knight action it steps one walk-animated cell towards the knight, or attacks with its attack animation when adjacent.
  When a live skeleton is one square away from the knight (and the step between them can be crossed), the knight
  attacks it automatically at the start of his turn; tapping an adjacent skeleton attacks it at once, and tapping a
  farther skeleton walks to the nearest free cell beside it and attacks on arrival. Each knight hit takes one HP from
  the skeleton, plays its hit animation and removes it (as a death-frame corpse) at zero. The knight has 6 HP shown by
  the six hearts at the top; a hit plays the knight's hit animation and reaching zero plays the death animation and
  restarts the current dungeon at its forest start room with full health, clearing the saved rooms of that dungeon. Enemies
  act only after the knight finishes a walk or an attack, so a whole resolved path finishes before the skeletons move.
- **No top bar.** The page has no title or back button: the first line shows the current dungeon number and, on the
  right, one heart per remaining hit —a full heart for each HP left and an empty outline for each lost hit— and the
  second line shows the counters `Cleared N  Kills M` (dungeons completed and monsters killed in the run). The three
  taps stay given to the page (the map reads taps), so the way out is the system's closing pinch or the board's key.
  The step count is kept in the saved game and in the probe.

## The generator

Every dungeon plan is generated from a seed with a small deterministic linear congruential generator (`next_seed` /
`rnd` in `dungeon_o_clock.lua`). The previous dungeon seed is the modular inverse step (`prev_seed`), so going up and
returning down restores exactly the same dungeon. The seed also chooses the conceptual 4 x 3 room grid and the size of
each single room: every room is 5..7 cells wide and 5..7 cells high, and only the current room is built into the map.

1. **A 4 x 3 room plan, one room per level.** The columns and rows are split into balanced lengths of at least five
   cells each with the seed's random numbers; the twelve leaves are room descriptors. The entrance outer room is
   always the `forest` and the farthest room by room-centre Manhattan distance is always the `royal_hall`; the other ten
   receive one each of `corridor`, `dining`, `kitchen`, `bedroom`, `barracks`, `prison`, `chapel`, `library`, `armory`
   and `forge` in seed order. Each room has its own deterministic room seed derived from the dungeon seed and its id.
2. **Doors become room portals.** Every horizontal room pair has a door on an interior row (nine horizontal doors),
   and every boundary between two room rows has one or two vertical doors on an interior column. Every door has an
   extra threshold tile on the far side of its wall: the top room gets a threshold row below its bottom wall, the bottom
   room gets a threshold row above its top wall, the left room gets a threshold column past its right wall and the
   right room gets a threshold column before its left wall. The portal cell is that extra threshold tile and its
   protected foot is the boundary cell inside the room; the door frame (`wall_arch_open_edge_*` or
   `wall_door_open_edge_*`) is on the cell that owns the wall.
3. **A room map is one room.** The interior room is the 5..7 by 5..7 floor; the map adds one extra threshold row for
   a top or bottom door and one extra threshold column for a left or right door, holding only those portal cells.
   A door is entered only from its protected foot cell; a path never crosses a portal cell in the middle. The entrance
   cell, every portal cell and every portal foot are protected from props and skeletons. Each theme has its own floor
   tile, floor-prop palette, wall-prop palettes for the NE and NW walls, rugs, featured piece (long table, bed-side
   table, workbench, altar, torture rack area...) and surface props. The forest start room uses the outdoor atlas:
   mixed grass, dirt and wildflower ground with trees, stumps, bushes, boulders, rubble and fallen logs in place of
   furniture, and it has open boundaries with wooden fence gates on the doors. The royal hall gets a `floor_inlay`
   centre tile; the corridor uses slab floor and braziers; the dining room a long table and checker floor; the kitchen
   brick floor, workbench and stores; the bedroom beds and chests; the barracks bunks, weapon racks and a map table;
   the prison straw, cages, pillories and blocked cells.
4. **Prison cells.** Inside the prison room two or three interior cells become blocked cells with a barred door edge
   and wall, a cage, iron maiden or pillory and a grate or cracked floor; each cell is kept only if the route between
   every portal foot and the entrance still exists.
5. **Walls and corners on the room backs.** A cell in the top row gets an NE wall; a cell in the left column gets an
   NW wall; the top-left corner gets `wall_corner_edges_ne_nw`. Door frames and the entrance or stair arches replace the
   wall variant on the matching edge. The forest start room is open: it has no walls, no wall props and no rugs, and
   its door edges carry the outdoor wooden fence gate instead of a wall frame.
6. **Entrance and stairs.** The forest start room gets its entrance cell on a top or left boundary cell; it is only
   the marker where the knight starts. It also gets the outdoor `cliff_steps_up_ne_rise_48` on its top row and its
   walkable foot one cell down-left. The royal hall gets the recessed `stairs_down_ne_recessed` on its top row and its
   walkable foot one cell down-left, under a normal wall.
7. **Props without blocking the way.** Each room gets its featured piece first, then two to four random palette props;
   every blocking prop is added only if a breadth-first search from the entrance or first portal foot still reaches
   every portal foot. A final check after all the furniture repeats that walk; if it ever fails, the blocking props are
   removed and a prison cell's barred wall and floor are restored so every portal stays reachable. A rug is drawn
   under one of the room cells. One or two wall props are mounted on straight, cracked or reinforced walls (never on
   protected cells, corners or openings). Surface props sit on the featured table, altar or workbench.
8. **Skeletons and saved rooms.** Every room except the forest gets one or two skeletons from the three variants. When a
   room level is created for the first time, its enemies are placed on free room cells away from entrance, stairs,
   portal cells and feet; each candidate is kept only if the walk to every portal foot still exists. The room state
   (theme, size, room seed and the variant, cell, HP and alive flag of every skeleton) is written to `levels.txt`; when
   the knight returns through a door, the room is rebuilt from the same descriptor and the saved skeletons are restored
   with exactly their HP and death state.
9. **The game and the levels are stored separately.** `game.txt` holds the current dungeon seed, signed depth, current
   room id, size, steps, player cell, HP, cleared dungeons, cleared-dungeon seeds and killed monsters. `levels.txt`
   holds one record per room level ever created, keyed by dungeon seed and room id. The map and the view camera are
   derived deterministically from the room descriptor and the player's cell. The probe's `connected=1` reports the
   final BFS check to every portal foot.

## The drawing and the tileset

The app reads separate transparent sprites from `res/tiles/`, cut by `tools/make_dungeon_o_clock_tiles.py` from
`res/source/dungeon_base_eink_v3.png/.json`, `res/source/dungeon_props_eink_v3.png/.json`,
`res/source/outdoor_eink_v3_clean.png/.json` and `res/source/knight_eink_v3.png/.json`. All sprites are two-colour (black ink on white paper, transparent elsewhere) and
are stored as two-bit palette PNGs with a transparent `tRNS` index, so the decoder inflates a 128 x 160 row in 33 bytes
instead of 513. The kernel keeps decoded `/apps/` pictures in a bounded LRU (`canvas_image`, 32 entries, 384 KB),
so within one app run each sprite is read and decoded once and later draws use the cached rows.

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
  re-requested when the allocator gives them back; without room for a block the app still draws the view directly. A
  cache hit skips the `Loading...` panel and goes straight to the single `gld16` present.
- **Minimal canvas and glass changes.** Inside the current view a move only invalidates the union of the old and new
  knight rectangles, and `draw_map` blits only that rectangle from the cached base. Crossing a door, a stair or a tram
  blits the cached view once and invalidates the map canvas. The tile colours are only ink 0 and paper 15, so the app uses the
  two refresh qualities for that drawing: `gld16` for whole section redraws and for the final clean of the walked
  rectangle (it lands exactly on both levels without flashing), and `du` for the cheap intermediate frames of the walk
  and for the transient `Loading...` panel while the paper is restored from the cached base behind the sprite; the new
  view is then presented with `gld16`. Combat animations run as a non-blocking state machine, use fewer frames per
  action, and issue one `gld16` clean at the end of the whole turn. The first touch after building the page flushes the
  pending page damage in its own present before moving only when there is damage to flush.

The tool also writes the 448 x 448 launcher icon master (`res/icon-source.png`); `tools/make_icon.py` turns it into
`res/icon.png`.

## The state session and the game data

The page has only the status and counter labels, the hearts canvas and the map canvas, so `sys.session('state', 1024)`
keeps just the layout version `v4`. The current game lives in `/data/dungeon_o_clock/game.txt` (format
`dungeon_o_clock 7`):

```
dungeon_o_clock 7
depth=1
steps=0
seed=7
room=1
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

The created room levels live in `/data/dungeon_o_clock/levels.txt` (format `dungeon_o_clock_levels 3`); each line is
one room level:

```
dungeon_o_clock_levels 3
7|1|forest|6|6|1025555898|
7|2|corridor|6|6|123456789|skeleton_unarmed,2,3,2,1;skeleton_sword,4,4,3,0
```

The fields are dungeon seed, room id, theme, interior width, interior height, room seed and a semicolon-separated
list of enemy snapshots (`variant,row,col,hp,alive`). A room record is created the first time the room is entered and
is updated whenever the game is saved, so a later visit through the same door restores the same layout and the saved
enemy positions and health.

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
[dungeon_o_clock] level depth=1 seed=7 room=1 theme=forest cols=6 rows=6 floor=36 visible=36 connected=1
[dungeon_o_clock] grid ...
[dungeon_o_clock] portal door 1,3 foot=2,3 to=2
[dungeon_o_clock] portal up 1,5 foot=2,5 to=0
[dungeon_o_clock] cache hit=0 miss=1
[dungeon_o_clock] combat hp=6 enemies=...
[dungeon_o_clock] enemy skeleton_sword 4,7 hp=3 alive=1
[dungeon_o_clock] state depth=1 steps=0 player=... seed=7 cam=... hp=6 cleared=0 kills=0 room=1
```

A view change that shows the loading panel (a cache miss) prints `[dungeon_o_clock] loading`. The state line is printed
again when a walk finishes and after changing room or dungeon.

## Files

- `dungeon_o_clock.lua`: the generator, section camera, section-only drawing, finger handling and persistence.
- `manifest.json`: the page and the two boards with a glass and touch (`m5stack-paper`, `lilygo-t5s3-epaper-pro`).
- `res/tiles/`: the 371 transparent sprites the app reads: 192 tile sprites (128 x 160) from the v3 base, props and
  outdoor atlases, the recessed down staircase (128 x 160), two hearts (36 x 36, full and empty), 44 knight sprites
  (240 x 180) from `knight_eink_v3` and 132 skeleton sprites (240 x 180) from `skeleton_eink_v3`.
- `res/source/`: `dungeon_base_eink_v3.png/.json`, `dungeon_props_eink_v3.png/.json`,
  `outdoor_eink_v3_clean.png/.json`, `knight_eink_v3.png/.json`, `skeleton_eink_v3.png/.json` and `disfunctional/`
  with the older atlases; kept in git and left off the disk by `tools/make_disk.py`.
- `res/icon.png`, `res/icon-source.png`: the launcher icon and its master.
- `tools/make_dungeon_o_clock_tiles.py`: cuts the dungeon and outdoor sprites, draws the full and empty hearts and
  the recessed down staircase and writes the icon master.
- `/data/dungeon_o_clock/game.txt`, `/data/dungeon_o_clock/levels.txt`, the `cache` session and the `t...` view blocks:
  run data, not in the repository.
