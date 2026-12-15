# Dungeon o'clock

An endless isometric castle shown one room section at a time: every dungeon is generated from a seed as six adjacent
rooms with skeleton enemies in the rooms after the gate. A tap resolves the shortest path to a tile, or to a skeleton
to attack it when adjacent, and the knight walks smoothly with the walk animation. The tiles are drawn at the normal
display size; when a room is wider than the paper the view advances by trams, whole viewport jumps with a two-cell
overlap. Crossing a door or a tram replaces the room on the glass and redraws the new section, and climbing the stairs
in the far room generates a new dungeon.

## The game

- **Tap any reachable tile** and the app resolves the shortest path from the knight to it (breadth-first search over
  rooms and doors, never through props or the stairs). The knight walks the path cell by cell, interpolating between
  cell centres with the two walk poses from the atlas. A tap on a tile with no path (a blocked prop, a wall or outside
  the map) does nothing; taps while the knight is walking are ignored.
- **One room section is shown at a time.** The map window shows the current room and the doorway cells around it; the
  previous room is not drawn. If the section fits the map window it is centred. If it is wider or taller, the view
  moves by trams: whole viewport positions with a two-cell overlap, chosen so the knight stays inside the margins, not
  a continuous drag. Crossing a door or changing tram shows a centered `Loading...` panel on the map canvas first, then
  redraws the whole map window; a step inside the current tram only repaints the knight's old and new rectangles.
- **The doors** are the openings in the shared walls between rooms: horizontal doors connect left and right rooms,
  vertical doors connect the top and bottom rooms. The opposite doorway cell across a door is drawn as a threshold so
  the opening is visible and can be tapped from either room. A door can only be crossed from one of its two threshold
  cells.
- **The stairs are entered only from their foot**: the staircase climbs toward the upper-right (NE), so the path search
  allows the stairs cell only from the floor cell down-left of it. Tapping the stairs resolves a path to the foot and
  climbs on arrival. Reaching the stairs generates the next dungeon immediately: the depth goes up by one, the steps
  restart at zero, a new seed builds a new castle and the view is centred on the new entrance. There is no last
  dungeon.
- **Skeleton enemies and combat.** Each room after the gate holds one or two skeletons from the three baked variants:
  `skeleton_unarmed` (2 HP, 1 damage), `skeleton_sword` (3 HP, 1 damage) and `skeleton_axe` (4 HP, 2 damage), chosen by
  the seed. A skeleton in the knight's room wakes when the knight comes within six cells: on the enemy turn after each
  knight action it steps one walk-animated cell towards the knight, or attacks with its attack animation when adjacent.
  Tapping an adjacent skeleton attacks it with the knight's attack animation; tapping a farther skeleton walks to the
  nearest free cell beside it and attacks on arrival. Each knight hit takes one HP from the skeleton, plays its hit
  animation and removes it (as a death-frame corpse) at zero. The knight has 6 HP shown on the status line; a hit plays
  the knight's hit animation and reaching zero plays the death animation and restarts the same dungeon at the entrance
  with full health. Enemies act only after the knight finishes a walk or an attack, so a whole resolved path finishes
  before the skeletons move.
- **`back` at the top left** closes the app. The status line shows the current dungeon number and the knight's HP; the
  step count is kept in the saved game and in the probe.

## The generator

Every dungeon is generated from a seed with a small deterministic linear congruential generator (`next_seed` / `rnd`
in `dungeon_o_clock.lua`), so a saved game always regenerates the same map. The seed also chooses the map size:
`16..19` columns by `11..14` rows.

1. **Six adjacent rooms in a 3 x 2 room grid.** The columns and rows are split into balanced lengths of at least five
   cells each with the seed's random numbers; the six leaves fill the whole map with no corridors or empty ground.
   Every room is therefore 5..7 cells wide and 5..7 cells high.
2. **Doors.** All four horizontal room pairs get a door on an interior row; one or two of the three vertical pairs get a
   door on an interior column. Each door marks one cell in the forward room with a door frame (`wall_arch_open_edge_*`
   or `wall_door_open_edge_*`) and its opposite cell in the previous room as a threshold. Both cells are protected.
3. **Six different roles.** The six rooms receive one role each (`gate`, `hall`, `chapel`, `library`, `armory`,
   `forge`); the entrance room is always the gate. Each role has its own floor tile, floor-prop palette, wall-prop
   palettes for the NE and NW walls, rugs, a featured piece (table, altar, workbench...) and surface props placed on it.
   The great hall gets a `floor_inlay` centre tile.
4. **Walls and corners on the room backs.** A cell whose `row - 1` neighbour belongs to another room (or is outside)
   gets an NE wall; a cell whose `col - 1` neighbour belongs to another room (or is outside) gets an NW wall. A cell with
   both missing gets `wall_corner_edges_ne_nw`. Doors, the entrance arch and the exit arch replace the wall variant on
   the matching edge.
5. **Entrance and exit.** The gate room gets the entrance arch on an outer top or left boundary cell and the knight
   starts on it. The farthest room by room-centre Manhattan distance gets the exit arch on its top row plus
   `stairs_up_ne_rise_48`, with the walkable foot one cell down-left.
6. **Props without blocking the way.** Each room gets its featured piece first, then two to four random palette props;
   every blocking prop is added only if a breadth-first search from the entrance to the stairs cell (climbing from its
   foot) still finds a path through the rooms and their doors. A final check after all the furniture repeats that walk
   from A to B; if it ever fails, the blocking props are removed so the rooms and doors alone are always solvable.
   A rug is drawn under one of the room cells. One or two wall props are mounted on straight, cracked or reinforced
   walls (never on corners or openings). Surface props sit on the featured table, altar or workbench.
8. **Skeletons keep the route open.** After the furniture, every room except the gate gets one or two skeletons on free
   room cells away from the entrance, exit, stairs foot and doors. Each candidate is kept only if the A-to-B walk
   still exists with the skeletons treated as blocked cells, so the start-to-exit route is always playable.
7. **The map is stored compactly.** The seed, size, depth, steps and player position are saved; the map and the view
   camera are derived deterministically from the seed and the player's room. The probe's `connected=1` reports the
   final BFS check across doors.

## The drawing and the tileset

The app reads separate transparent sprites from `res/tiles/`, cut by `tools/make_dungeon_o_clock_tiles.py` from
`res/source/dungeon_base_eink_v3.png/.json`, `res/source/dungeon_props_eink_v3.png/.json` and
`res/source/knight_eink_v3.png/.json`. All sprites are two-colour (black ink on white paper, transparent elsewhere).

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
  props over it, and finally the knight and the skeletons sorted by their world depth. Cells outside the current
  section are never handed to `cv:image`, and a doorway threshold only draws its door frame. Sprite boxes are culled
  against the map window.
- **Cached tile layer of the view.** Each room and tram view is drawn from the tile sprites once, captured into a
  session block named `t<room>_<camera x>_<camera y>` with an 8-byte header and the packed pixels (about 157 KB on a
  524 x 600 map window). A later visit, a door back, a tram change back or a new open of the app reuses that block with
  one `canvas:blit` and decodes no tile at all. The session block key is registered in the small `cache` session with a
  signature of the tile version, seed, map size and view size; a new dungeon or a resize destroys the registered blocks
  and writes a new signature. Blocks use `alive()` and are re-requested when the allocator gives them back; without
  room for a block the app still draws the view directly.
- **Minimal canvas and glass changes.** Inside the current view a move only invalidates the union of the old and new
  knight rectangles; crossing a door or a tram blits the cached view once and invalidates the map canvas. The tile
  colours are only ink 0 and paper 15, so the app uses the two refresh qualities for that drawing: `gld16` for whole
  section redraws and for the final clean of the walked rectangle (it lands exactly on both levels without flashing),
  and `du` for the cheap intermediate frames of the walk and for the transient `Loading...` panel while the paper is
  restored from the cached base behind the sprite; the new view is then presented with `gld16`. The first touch after
  building the page flushes the pending page damage in its own present before moving, as the other games do.

The tool also writes the 448 x 448 launcher icon master (`res/icon-source.png`); `tools/make_icon.py` turns it into
`res/icon.png`.

## The state session and the game data

The page has only the `back` button and the map canvas, so `sys.session('state', 1024)` keeps just the layout version
`v1`. The game data lives in `/data/dungeon_o_clock/game.txt` (format `dungeon_o_clock 3`):

```
dungeon_o_clock 3
depth=1
steps=0
seed=7
player=7,16
size=17x11
```

The map is regenerated from `seed`; the loader checks the saved size and player cell and falls back to a new game when
they do not match. The camera is not saved: it is computed from the player's current room and tram when the app opens
or the room changes. The path itself is not saved either: the file is written when each cell is reached, so closing the
app in the middle of a walk keeps the last arrived cell. A quiet return composes the page and uses `ui.forget_damage()`
instead of presenting it again. The tile cache lives in the `cache` and `t...` session blocks and is left on the card
when the app closes; a new dungeon or a resize empties it.

## The probe

`run dungeon_o_clock "probe seed=7"` prints the view geometry, map statistics, the grid (`.` walkable floor, `o`
blocked floor, `E` entrance, `F` stairs foot, `X` stairs), the room id of every cell, every door cell, the back key and
the state with the camera:

```
[dungeon_o_clock] view x=8 y=190 w=524 h=600 cam=... step=64,32 anchor=64,128
[dungeon_o_clock] map cols=17 rows=11 entrance=... foot=... exit=... floor=187 visible=31 connected=1
[dungeon_o_clock] cache hit=0 miss=1
[dungeon_o_clock] grid ...
[dungeon_o_clock] rooms ...
[dungeon_o_clock] door_ne ...
[dungeon_o_clock] door_nw ...
[dungeon_o_clock] back x=16 y=12 w=84 h=84
[dungeon_o_clock] combat hp=6 enemies=6
[dungeon_o_clock] enemy skeleton_sword 4,7 hp=3 alive=1
[dungeon_o_clock] state depth=1 steps=0 player=... seed=7 cam=... hp=6
```

A view change that shows the loading panel prints `[dungeon_o_clock] loading`. The state line is printed again
when a walk finishes and after a new dungeon.

## Files

- `dungeon_o_clock.lua`: the generator, section camera, section-only drawing, finger handling and persistence.
- `manifest.json`: the page and the two boards with a glass and touch (`m5stack-paper`, `lilygo-t5s3-epaper-pro`).
- `res/tiles/`: the 278 transparent sprites the app reads: 102 tile sprites (128 x 160) from the v3 base and props
  atlases, 44 knight sprites (240 x 180) from `knight_eink_v3` and 132 skeleton sprites (240 x 180) from
  `skeleton_eink_v3`.
- `res/source/`: `dungeon_base_eink_v3.png/.json`, `dungeon_props_eink_v3.png/.json`, `knight_eink_v3.png/.json`,
  `skeleton_eink_v3.png/.json` and `disfunctional/` with the older atlases; kept in git and left off the disk by
  `tools/make_disk.py`.
- `res/icon.png`, `res/icon-source.png`: the launcher icon and its master.
- `tools/make_dungeon_o_clock_tiles.py`: cuts the sprites and writes the icon master.
- `/data/dungeon_o_clock/game.txt` and the `map` session block: run data, not in the repository.
