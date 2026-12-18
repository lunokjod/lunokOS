# Dungeon o'clock

An endless open isometric castle where every map is a single room. Every dungeon starts with the same three elements:
a forest exterior on one side of a large walled castle and on the other side the ruined catacombs, with a forest walk
joining the castle gate to the catacombs entrance. The 5 x 5 base plan has twenty-five rooms — the castle throne
hall, its five specific castle rooms (Great Hall, Guardroom, Royal Chapel, Royal Chamber and Treasury), forest, garden,
deep forest, ten themed catacomb rooms drawn from a shuffled pool of twenty-two (corridor, dining, kitchen, bedroom,
barracks, torture prison, chapel, library, armory, forge, village, farm, river, mountain, shrine, ruins, traps,
alchemist, workshop, tavern, study and tower), the deepest catacombs, and a lower chain of five interior gardens
(three castle parterre gardens and two abbey cloister gardens) — plus six corridor levels in the catacomb links, for
thirty-one room levels in all. The main
route runs forest start, garden, deep forest, the catacombs entry, the ten themed rooms in a looped snake and the
deepest catacombs at the far end; the forest gate opens the castle throne hall and its five-room private wing, and
the wing opens down into the interior garden chain. Every room is reachable and the exit always has a route from the
entrance. Each room and corridor is generated and played as its own level. Crossing a door or stair opens the linked
level; visited levels are saved in `/data/dungeon_o_clock/levels.txt` so walking back returns to the earlier rooms
with their enemy, neutral townsperson and heart state. Fence gates in the exterior only connect forest and garden zones; the throne hall is
entered through the forest walled gate, with a guarded postern from the forest to the Guardroom, a crypt door from the
throne hall into the catacombs, a garden arch to the Royal Chapel and a catacombs passage to the Treasury. Many base
rooms have more than two doors (twenty of the twenty-five): extra loops connect both catacomb rows, the castle wing,
the lower interior gardens and their cross passages. The throne hall carries the real up staircase and the catacombs
the real down staircase. A tap resolves the shortest path to a tile, or to a skeleton to attack it when adjacent, and
neutral townsfolk are never attacked; the knight walks smoothly with the walk animation. Hearts lie on the floor of every area and restore one lost life when the
knight walks over them. The tiles are drawn at the normal display size; when a room is wider than the paper the view
advances by trams, whole viewport jumps with a two-cell overlap. The deepest catacombs hold the down staircase; it
completes the dungeon, shows the counters of cleared dungeons, discovered rooms and killed monsters, and generates the next dungeon.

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
  `Loading...` panel on the map canvas first; while that ink is moving the room is built and the map window is drawn,
  and the map window is presented once the panel finishes; a step inside the current tram only repaints the knight's
  old and new rectangles.
- **Every door is a functional portal to another room level.** Horizontal doors connect left and right rooms, vertical
  doors connect the top and bottom rooms. Every door has an extra threshold tile on the far side of its wall: the door
  frame is on the room wall or on the neighbouring threshold tile, the walkable foot is inside the room, and tapping
  either the threshold tile or its foot resolves a path to the threshold and crosses to the linked room. The door
  keeps its single protruding tile; the active area is the two cells formed by that tile and its interior foot. The
  same two-cell target applies to stair portals. The door in the destination room back
  to the room just left is the return portal; the knight appears at its foot, drawn in front of the door frame. Every room level created is recorded,
  so crossing the same door back returns to the saved room with its layout, theme, door links, enemy state and hearts.
  The entrance cell in the forest is only the marker where the knight starts.
- **Forest, castle and catacombs.** The forest start room is an outdoor area with grass, dirt, flowers, trees and
  ruins. It joins the castle on one side through a walled cobblestone gatehouse and the catacombs on the other side
  through the garden and deep-forest walk: dirt paths cross the trees and connect the castle gate, the fence gates and
  the stone arch that opens into the ruined catacombs. The castle throne hall is a larger 14..16 by 12..14 room,
  laid out around the Gothic throne, paired columns, braziers, royal statues, banners, fireplaces and tapestries, and
  it holds the real up staircase. A door at its front opens the five-room castle wing, each room with its own
  aesthetic: the Great Hall (heraldic banquet tables, high-back chairs and a fleur-de-lis runner), the Guardroom
  (heraldic weapon racks, armour stands, dummies, shields and a map table), the Royal Chapel (stained-glass and fresco
  walls, mosaic floor, columned nave, kneelers and candle altar), the Royal Chamber (wood floor, twin four-poster beds,
  royal rug, fireplace, wardrobes and perfumed side tables) and the Treasury (inlay floor, guarded treasure table,
  open and closed chests, cabinets, lion statues, braziers and heraldic shields). The catacombs are a ruined,
  mixed-decoration zone of ten themed rooms drawn from the pool of twenty-two and six corridor levels ending in the
  deepest catacombs with the real down staircase. The down staircase completes the dungeon: the cleared-dungeon
  counter goes up once per dungeon, the depth goes up by one, the steps restart at zero, a new seed builds a new
  dungeon plan, and the knight arrives at the forest entrance of its forest start room. The castle up staircase goes
  back to the previous dungeon using the inverse seed step, the cleared-dungeon counter does not change, the steps
  restart at zero, and the knight arrives at the down staircase's foot of its deepest catacombs room. Dungeons extend
  upward and downward without a last one; the knight keeps his health across the stairs, and the total
  killed-monster counter is kept across dungeons and across a death.
- **Skeleton enemies and combat.** The catacombs hold the most dangerous skeletons from the three
  baked variants — `skeleton_unarmed` (1 HP, 1 damage), `skeleton_sword` (2 HP, 1 damage) and `skeleton_axe` (3 HP,
  1 damage) — chosen by the seed. Every hostile interior room and castle-wing room holds two or three, corridors hold
  one or two, and the throne hall and the deepest catacombs add one more up to three; the outdoor zones, the village,
  the farm, the interior gardens and the Royal Chapel, Royal Chamber and Treasury hold none. The outdoor-looking
  catacombs fill rooms (`river`, `mountain` and `shrine`) are not peaceful zones and hold skeletons too. Skeletons in
  corridors and large rooms (fifty-six cells or more)
  patrol a deterministic closed route of two to five free cells of the room: on each enemy turn before they are alerted
  they step one walk-animated cell along the shortest path towards the current waypoint, and the path always stays
  inside the room. Skeletons in smaller rooms wait in place. A skeleton in the knight's room sees him when the straight line between them is clear of solid props and carved walls; once alerted, by sight or by a hit, it abandons the patrol and chases him on the enemy turn after each
  knight action, stepping one walk-animated cell along the shortest path even if the line of sight is broken, or attacking with its attack animation when adjacent.
  When a live skeleton is one square away from the knight (and the step between them can be crossed), the knight
  attacks it automatically at the start of his turn; tapping an adjacent skeleton attacks it at once, and tapping a
  farther skeleton walks to the nearest free cell beside it and attacks on arrival. Each knight hit takes one HP from
  the skeleton, plays its hit animation and removes it (as a death-frame corpse) at zero. The knight has 6 HP shown by
  the six hearts at the top; each skeleton hit deals one damage point and the knight loses one heart every two points, so two hits are needed to lose a heart. A hit plays the knight's hit animation and reaching zero plays the death animation and
  restarts the current dungeon at its forest start room with full health, clearing the saved rooms of that dungeon.
  Hearts on the map restore one lost HP and clear any partial damage when the knight steps on them, and stay
  untouched when he is at full health.
  Enemies act only after the knight finishes a walk or an attack, so a whole resolved path finishes before the
  skeletons move.
- **Neutral townsfolk in the peaceful zones.** The peaceful rooms — forest, deep forest, garden, the castle and abbey
  interior gardens, village, farm, and the Royal Chapel, Royal Chamber and Treasury — hold two to four neutral
  townsfolk from a curated cast cut from `peaceful_npcs_eink_v3_redrawn` (`farmer`, `farmwoman`, `town_guard`, `gardener`,
  `horse`, `sheep`, `dog`, `cat`, `merchant`, `blacksmith`, `monk`, `castle_knight`, `nobleman`), chosen by the seed.
  The knight never attacks them and they never attack or alert: taps on them are not attack targets, auto-attack and
  combat damage skip them, and the minimap draws them as a small solid dot next to the crossed mark of the hostile
  monsters. The mobile townsfolk — farmer, town guard, gardener,
  horse, sheep and dog — have walk frames and a deterministic patrol route of free room cells, stepping one animated
  cell on each enemy turn; the still ones stay in place with their idle pose. They keep their neutral status across
  save and restore, and their placement never covers a heart, portal, protected cell or blocking prop.
- **No top bar; circular war map.** The page has no title and no back button. The first line shows the current
  dungeon number and, on the right, one heart per remaining hit —a full heart for each HP left and an empty outline
  for each lost hit— and the counters wrap over up to three lines: `Cleared N Kills M/T` (dungeons completed and
  monsters killed in the run against the total monsters of the current dungeon plan) and `Rooms X/Y` (discovered
  rooms against the total rooms of the current dungeon plan), followed by the current room role (for example
  `Rooms 4/31 Kitchen`). The
  three taps stay given to the page (the map reads taps). A circular war map sits in the
  bottom-right corner of the page outside the map canvas, so it covers no tile: a 168 px canvas with a thick 4 px
  ink ring showing a local view of the known dungeon plan centred on the knight (he is always the filled mark at the
  centre) in two colours, ink on paper. The visited rooms form one contiguous proportional floorplan: every grid row
  is a strip whose rooms keep their actual relative widths and whose height follows the rooms, so adjacent rooms share
  their walls with no gaps and the whole 5 x 5 plan reads as a single building while long rooms still look long and
  narrow ones narrow; row offsets and slight row-width factors keep every vertical link aligned. Every door is an
  opening in the wall at the real row or column of the room, with an outward arrow only while the room beyond is still
  unknown; each visited room is drawn from its own carved cell mask saved in the level record, so an irregular
  footprint keeps its missing corners and stepped outline instead of looking like a full rectangle (one hexadecimal
  digit per four cells in every row), and every solid wall inside the footprint (the gatehouse, the barred prison
  cells) is drawn too. Visited corridor levels are narrow connector boxes bridging the shared wall
  between their two rooms. The
  castle carries a clear up staircase mark and the catacombs a down staircase mark, there is no floor fill, the living
  hostile monsters of the current room are crossed marks and neutral townsfolk are small solid dots, and the drawing is clipped inside the ring. The hint wraps in the
  lower-left area beside the minimap, so the map keeps its full width and most of its height. The step count is
  kept in the saved game and in the probe.
- **New game with confirmation.** An 84 x 84 px frameless button sits in the lower-left corner above the hint and
  shows only the reload mark of `res/reload.ttf` (no word, no border, no shadow). Pressing it opens the system
  `ui.dialog` card `Are you sure?` with `Keep` as the default door and `New game` as the other. Only `New game`
  resets the run: a fresh seed, depth 1, full health, zero steps, cleared dungeons and kills, empty saved room levels,
  the forest start and a clean view cache; cancelling leaves the game untouched.
- **Full map view.** An 84 x 84 px frameless button beside New game carries the map mark of `res/map.ttf`. Pressing
  it opens a new full-page view of the whole 5 x 5 plan below a header band: the same visited room footprints,
  internal walls, door openings, staircase marks and current-room enemies as the circular minimap, scaled to fit the
  page and clipped to the map area. The knight is drawn at his actual cell inside the current room as a large target
  mark (paper halo, double ink ring, centre disc and four clipped arms), so his position is unmistakable. A
  frameless 84 x 84 px button with the system `close` X sits at the top right of the view. Opening releases the game
  page, clears the whole page and presents the map clean; the game is paused and taps outside the X are ignored while
  the map is open. The X releases the map page, rebuilds the game page, restores the base and minimap from the view
  cache, and clears and presents the whole page clean again. Resizing while the map view is open redraws it at the
  new size.

## The generator

Every dungeon plan is generated from a seed with a small deterministic linear congruential generator (`next_seed` /
`rnd` in `architect.lua` and the per-room generator). The previous dungeon seed is the modular inverse step
(`prev_seed`), so going up and returning down restores exactly the same dungeon. Every plan uses the same five design
stages for a room: choose the room type (room, corridor, catacomb or forest), choose its size, place the floor, place
the walls and portals, cut the irregular footprint, and place the decoration. The plan is fixed around the forest walk
between castle and catacombs; the seed chooses room sizes and footprints, which six of the fourteen catacomb links
become corridors and the room seeds; only the current room or corridor is built.

### The architect

`architect.lua` designs the 5 x 5 base plan in three phases before any room is built. The first phase lays four named
zones and places their specific rooms with a shape rule and a dimension range:

- **Forest:** the `forest_clearing` specific room (`forest`, 13..15 by 11..13) and its two secondary rooms
  `walled_garden` (`garden`) and `deep_wood` (`forest_deep`, both 9..11 by 8..10).
- **Castle:** the `kings_hall` (`castle`, 14..16 by 12..14), the `dining_hall` (`castle_feast`, 11..13 by 8..10),
  the `great_library` (`library`, 11..13 by 8..10, the room above the throne hall), the three `parterre` castle
  gardens (11..14 by 10..12), and the secondary `guardroom` (`castle_guard`), `royal_chapel` (`castle_chapel`),
  `royal_chamber` (`castle_chamber`) and `royal_treasury` (`castle_treasury`).
- **Abbey:** the two `cloister` rooms `abbey_garden` (10..13 by 9..11), one in each cloister court of row five.
- **Catacombs:** the `deep_catacomb` (`catacombs`, 10..12 by 9..11) exit with its down staircase, and the secondary
  `crypt_armory` (`armory`) and `torture_prison` (`prison`) rooms.

The second phase fills every remaining base slot from the shuffled pool of twenty-two themes (`corridor`, `dining`,
`kitchen`, `bedroom`, `barracks`, `prison`, `chapel`, `library`, `armory`, `forge`, `village`, `farm`, `river`,
`mountain`, `shrine`, `ruins`, `traps`, `alchemist`, `workshop`, `tavern`, `study` and `tower`), skipping the roles
already reserved by the architect. These fill rooms take the general shape rules (or the corridor strip), and the
zones, tiers, designs and dimensions are printed by the probe as `architect` and `arch room` lines. The tests
`test_the_dungeon_o_clock_architect_designs_zones_and_shapes` and
`test_the_dungeon_o_clock_architect_fills_remaining_rooms` check the zone layout, the specific and secondary rooms,
their shapes and the fill-only slots.

1. **A 5 x 5 room plan with forest zones, castle wing, interior gardens, catacombs and corridor levels.** The plan is
   fixed around the starting elements: `castle` (14..16 by 12..14) at the bottom-left of row three, `forest` (13..15
   by 11..13) beside it as the start room, `garden` and `forest_deep` continuing the forest walk to the right,
   `library` (11..13 by 8..10) above the throne hall as the great library, seven fill slots in rows one and two and
   the rightmost cell of row three, and `catacombs`
   (10..12 by 9..11) at the top-right as the exit with the down staircase. Row four is the five-room castle wing:
   `castle_feast` (11..13 by 8..10), `castle_guard` (8..10 by 6..8), `castle_chapel` (9..11 by 8..10),
   `castle_chamber` (9..11 by 8..10) and `castle_treasury` (8..10 by 6..8), linked vertically from the throne hall and
   in a chain to the right. Row five is a chain of five interior gardens alternating `castle_garden` (11..14 by
   10..12) and `abbey_garden` (10..13 by 9..11), each one linked up to its row-four room. Both catacomb rows form a
   full 2 x 5 loop grid and join the rightmost third-row room; extra direct passages connect the castle crypt to the
   catacomb room above it, a forest postern to the Guardroom, the garden arch to the Royal Chapel and the rightmost
   catacombs room to the Treasury. Fourteen catacomb links are available and six of them become an extra corridor
   level (6..9 by 3..4 horizontal or 3..4 by 6..9 vertical) with a door at each end. The resulting 31-level plan carries
   84 doorway entries, and twenty of the twenty-five base rooms have three or four doors instead of two. The main route
   runs forest start, garden, deep forest, the catacombs entry, the seven fill rooms through both looped rows and the
   deepest catacombs; the forest's left side opens the throne hall through its walled gate, the throne hall opens the
   castle wing, and the wing opens down into the interior gardens. Every room is reachable from the start (room 12) and
   the exit (room 5) has a route from it. Each room has its own deterministic room seed derived from the dungeon seed
   and its id.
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
   around doors, stairs, paths and entrance. The open rooms (`forest`, `forest_deep`, `garden`, `village`, `farm`,
   `river`, `mountain` and `shrine`) cut up to 34 % with three to five side bays plus a jagged outer border, and the
   three forest zones grow their tree belt along the actual carved boundary instead of the bounding rectangle.
   Walls are then rebuilt on every exposed edge: NE/NW variants and inner
   `wall_corner_edges_ne_nw` corners on the back edges, and SE/SW front variants on every edge that is not the last
   row or column of the map grid, including the room's own bottom or right border when a door threshold extends the
   map, while preserving door and arch frames. The map adds one extra
   threshold row for a top or bottom door and one extra threshold column for a left or right door, holding only those
   portal cells. A door is entered only from its protected foot cell; a path never crosses a portal cell in the
   middle.
   The entrance cell, every portal cell and every portal foot are protected from props and skeletons. Each theme has its
   own floor tile, floor-prop palette, wall-prop palettes for the NE and NW walls, rugs, featured piece and surface
   props; `rooms.lua` arranges them as described in item 7. The forest start room uses the outdoor
   atlas: mixed grass, leaf litter, roots, dirt and wildflower ground with dense trees, stumps, bushes, boulders, rubble
   and fallen logs in place of furniture, and it has open boundaries with wooden fence gates on the doors. A dirt path
   crosses the trees from the top entrance to a walled castle gatehouse in the bottom-left of the room, one row above
   its bottom border, and branches to the garden fence: the gatehouse uses cobblestone ground,
   `wall_straight_edge_ne/nw/se/sw` walls, a `wall_corner_edges_ne_nw` corner, torches, banners and a
   `wall_arch_open_edge_ne` gate; that gate is the portal to the castle level and the full four-sided gatehouse
   perimeter is solid collision (the player cannot walk through them). The garden and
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
   king/queen/lion statues, clipped bushes, benches, urns and oak trees; `abbey_garden` lays a stone cloister
   ambulatory and cobble cross around ploughed/crop herb beds with a central roofed well, four corner columns, fruit
   trees, saint statues, benches, herb bushes, a handcart, trough, pot, basket and sack. Every interior theme has its
   own coherent layout, described under item 7.
4. **Prison cells.** Inside the prison room two or three interior cells become blocked cells with a barred door edge
   and wall, a cage, iron maiden or pillory and a grate or cracked floor; each cell is kept only if the route between
   every portal foot and the entrance still exists.
5. **Walls and corners on the room edges.** A cell in the top row gets an NE wall; a cell in the left column gets an
   NW wall; the top-left corner gets `wall_corner_edges_ne_nw`. Door frames and the entrance or stair arches replace the
   wall variant on the matching edge. Every exposed SE or SW edge gets its front wall unless it is the last row or
   column of the map grid: an outer room border with no door beyond is the map end and stays unwalled in front, while
   a border row or column extended by a door threshold gets its front walls except at the doorway cell itself. The
   castle's four wall edges draw one of the nine
   carved `castle_wall_*` styles (royal ashlar, carved arches, royal relief, wainscot, gothic tracery, fresco,
   pilasters, niche and stained glass); wall props mount on the NE and NW castle variants. The forest start room is
   open, has no rugs, and its door edges carry the outdoor wooden fence gate instead of a wall frame; garden and deep
   forest keep fence gates between the exterior zones, while the deep forest opens into the catacombs through a stone
   arch.
   The gatehouse adds its own walls and gate inside the forest at the bottom-left, lit with torches, lanterns and
   banners; the forest walk opens into the catacombs through a stone arch. Ruined rooms use a cracked/reinforced wall
   mix, while the castle and catacombs carry dense wall decoration (paintings, tapestries, curtains, banners, torches,
   sconces, mirrors, shields, halberds, skulls, chains and cages).
6. **Entrance, castle and stairs are never missing.** The forest start room gets its entrance cell on the top row;
   it is only the marker where the knight starts. Its castle gatehouse is a 5..7 by 5..6 area in the bottom-left, one
   row above the bottom border, with a blocked four-sided wall perimeter (NE/NW back walls and SE/SW front walls) and
   only the protected arch gate open, and a breadth-first path from the entrance to the
   gate and to the garden fence is painted with `path_dirt_edges_*` tiles and protected from props; garden and deep
   forest paint their own paths between the exterior doors. The castle's up staircase (`stairs_up_ne_rise_48`) and the
   deepest catacombs' recessed down staircase (`stairs_down_ne_recessed`) are placed in interior room cells with the
   walkable foot one cell inside, so the knight reaches the staircase and the `Loading` transition without stepping
   through a wall. A dungeon always has its entrance, its castle staircase and its exit; the exit room is always
   reachable from the start room.
7. **Coherent themed layouts without blocking the way.** Decoration lives in `rooms.lua`, called once per room with
   the build state. Every theme has a fixed architectural grammar instead of random props: pieces stand against the
   NE and NW walls or in planned rows, door approaches keep a three-cell clear landing, and every solid placement is
   still accepted only if the breadth-first search reaches every walkable cell for the knight and, in an enclosed
   room, every unprotected cell for the skeleton graph.
   - **Castle (throne hall):** the Gothic throne sits centred on the top wall, a heraldic runner traces the central
     aisle, paired round/fluted columns and floor braziers or candelabra run in two rows flanking it, statues stand
     near the throne and at the front, and fireplaces, tapestries, banners, paintings, shields and torches dress the
     walls.
   - **Corridors:** a striped runner follows the door lane, columns alternate round and fluted along both edges every
     two cells, braziers and wall lights mark the route, banners and skull trophies hang on the walls, and only
     passable skulls, bones and rubble lie between columns.
   - **Dining hall:** rows of long wooden tables stand centred across the hall with high-back castle chairs on both
     sides, roast, bread, cheese, fruit and candelabra on the tabletops, sideboards and shelves against the walls,
     fireplaces and tapestries behind, and store barrels and crates in the corners.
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
   - **Library:** carved and filled bookcases line the top and left walls, carved bookcases line the bottom and right,
     long and small reading tables with chairs hold illuminated books, inkwells, hourglasses, open books and scrolls,
     loose books and scrolls lie nearby, and a medallion hall rug sits under the reading area; this is the one room
     where furniture is allowed in the middle.
   - **Castle wing:** the Great Hall places two banks of long heraldic banquet tables around a fleur-de-lis runner
     with high-back chairs, roast, bread, cheese, fruit, goblets and candelabra, sideboards, fireplaces and banners;
     the Guardroom lines castle weapon racks, armour stands, training dummies, targets, crates, barrels and chests
     around a map table with stools under heraldic banners, shields, crossed halberds and torches; the Royal Chapel
     uses mosaic floor, stained-glass/fresco castle walls, a columned nave, rows of kneelers, candle altar, lectern,
     braziers and saint statues; the Royal Chamber has twin four-poster beds with curtains, royal round and vine
     rugs, a central fireplace, gothic wardrobes, armoires, linen cupboards, bedside tables with perfume, flowers,
     letters and books, mirrors and portraits; the Treasury has an inlay floor, a guarded table with crowns, jewel
     boxes, coins, ingots and silver, open and closed chests and display cabinets along the walls, lion statues,
     braziers, heraldic shields and a geometric hall rug.
   - **Castle parterre gardens:** the floor is repainted as a stone ambulatory following the irregular edge, cobble
     cross paths and a 3 x 3 central landing around an open well; the quadrants alternate lawn and wildflower
     parterre blocks with flower borders along the paths. Round and fluted columns mark the bed corners, with
     king/queen/lion statues, clipped bushes, benches, floor urns and oak trees; paintings, tapestries, banners,
     sconces and lanterns dress the castle walls.
   - **Abbey cloister gardens:** a stone ambulatory and cobble cross paths frame 2 x 2 crop and ploughed herb beds
     around a central 3 x 3 landing with a roofed well. Four cloister corner columns, saint statues, fruit trees,
     herb bushes, benches, a handcart, trough, pot, basket and sack furnish the garth; cross tapestries, sconces and
     lanterns hang on the castle walls.
   - **Deepest catacombs:** two rows of columns flank the aisle with braziers between them, sarcophagi and coffins
     line the top and left walls, cages, iron maidens, pillories and torture racks occupy the corners, and passable
     skulls, bones and rubble cover the floor below skull trophies, chains, hanging cages and unlit iron/wood torches.
   - **Outdoor zones (forest, deep forest, garden):** the outer ring holds a dense but connected belt of trees, pines,
     dead trees, stumps and bushes (garden instead uses hay bales and bushes), the inner ring scatters lighter bushes,
     boulders, logs, rubble and bones, and the feature (forest signpost, dead tree or garden well) stands near the
     centre; the entrance path, gatehouse courtyard and garden/deep-forest paths stay clear.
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
   - **Tavern:** rows of long tables with chairs, stools, tankards, goblets, bread, cheese and roast, barrels and
     shelves, a fireplace and hanging banners, over a bordered rug.
   - **Study:** carved bookcases along the top and left, a central desk with maps, scrolls, ink, hourglass, chess
     and illuminated books, carved chairs, sideboards, chests of drawers, a bust, fireplace and castle rugs.
   - **Tower:** raised central platform, stone railings, stairs at the top and bottom, stone bridges at the sides,
     columns, braziers and castle banners.
   The furniture helpers work on the real footprint, not on the bounding rectangle: beds, shelves, cupboards, beds
   and racks follow every exposed NE/NW edge, front-edge storage follows bottom/right cuts, and wall props mount on
   every valid wall segment. Each carved footprint is checked with the same breadth-first connectivity test and is
   reverted as a rectangle if any floor cell, portal foot or enemy route would be cut off.
   Small flat floor items — skulls, bones, plates, coins, scrolls, loose rubble and the other tabletop props the source
   atlas marks `blocks_movement = false` — are walkable clutter: the knight and the skeletons walk over them.
   Furniture, trees, columns, coffins, sarcophagi, statues, wardrobes, chests and every other solid prop block the
   cell; a solid prop is added only if the breadth-first search still reaches every walkable cell for the knight and,
   in a room with skeletons, every unprotected cell for them. Wall props mount only on straight, cracked, reinforced,
   ruined or low walls, or carved castle walls, never on protected cells, corners or openings. Surface props sit on
   tables, altars and workbenches, and prisons keep their barred walls and floor if a cell is rolled back.
8. **Skeletons, hearts and saved rooms.** Every non-peaceful room holds two or three skeletons, corridors hold one or
   two, and the castle and the deepest catacombs add one more up to three; the peaceful rooms — forest, deep forest,
   garden, the interior gardens, village, farm and the Royal Chapel, Royal Chamber and Treasury — hold none. When a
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
   room id, size, steps, player cell, HP, cleared dungeons, cleared-dungeon seeds and killed monsters. `levels.txt`
   holds one record per room or corridor level ever created, keyed by dungeon seed and room id. The map and the view camera are
   derived deterministically from the room descriptor and the player's cell. The probe's `connected=1` reports the
   final BFS check to every portal foot, and its `dungeon start=... exit=... reachable=1` line reports that the exit
   room is another room reachable from the start.

10. **Final start-to-exit route verification.** After the footprint and all decoration are built, a last BFS checks
    the route from the entrance (or the first portal foot) to the entrance and every door and stair foot. If a solid
    prop leaves a target unreachable, a second BFS ignores solid floor props, follows the chain to the target and
    removes only the props that block it (restoring a prison cell's barred wall and floor when needed); if any
    unreachability remains, the remaining solid props are cleared and `path_exists()` is checked again. The same
    pass keeps the enemy graph connected, so the level is completable and every portal remains reachable.

## The drawing and the tileset

The app reads its transparent sprites from one 2-bit RLE pack, `res/tiles/tiles.tpk` (513 285 bytes instead of 861
PNG files, which did not fit the flash because each file costs a filesystem block), cut by
`tools/make_dungeon_o_clock_tiles.py` from the `*_scale_checked` atlases under `res/source/`:
`dungeon_base_eink_v3_scale_checked.png/.json`, `dungeon_props_eink_v3_scale_checked.png/.json`,
`outdoor_eink_v3_detailed_scale_checked.png/.json`, `castle_decor_eink_v3_scale_checked.png/.json`,
`knight_eink_v3_scale_checked.png/.json`, `skeleton_eink_v3_scale_checked.png/.json` and
`peaceful_npcs_eink_v3_redrawn_scale_checked.png/.json`. All sprites are two-colour (black ink on white paper,
transparent elsewhere) and each frame is an `RLE2` image: two bits per pixel (0 transparent, 1 ink, 2 paper) with
row runs, a transparent-row token and a repeated-row token. The pack is `TPK2`: a small FNV-1a hash table and a
fixed directory of names, offsets and sizes. A path `/res/tiles/tiles.tpk#name` selects a sprite; the kernel
caches decoded `/apps/` pictures in a bounded LRU (`canvas_image`, 64 entries, 1 MB, at most 64 KB an entry),
keeping `RLE2` frames at two bits a pixel, and reads the whole pack once into memory when there is room (the
513 285 bytes stay 11 003 bytes under the 512 KiB preload ceiling and the generator refuses a pack over it). The
four largest frames (the chapel, the tavern and the two highest mountain peaks) exceed the 64 KB cache entry and
are decoded from the preloaded pack on each draw without touching flash; every other sprite is decoded once per
app run and later draws use the cached rows.

- **All 279 castle decor frames** are extracted at the same 2x display scale as every other tile, each one its own
  frame rectangle with `cell_pivot_px * 2` as its cell anchor; nothing is shrunk or kept at 1x, so the four-poster
  beds (148 x 160), the long hall/runner rugs and the round rugs (up to 204 x 104) show at their true size. The four
  edge orientations are extracted, with the NE and NW edges used for the back walls and the SE and SW edges for the
  front walls around interior cuts.

- **Tight frames and per-sprite anchors.** Every tile sprite is its `frame` rectangle at the normal display scale 2
  (the atlases' consistent 1x scale standard: a 64 x 32 floor diamond, an adult about 38 px tall, walls 48 px, a
  tile side about 1.516 m), with no padding and no 128 x 160 box: buildings, mountains, trees and rugs are
  multi-tile at that scale (the tavern is 560 x 484, the biggest mountain peak 594 x 576, an oak 242 x 242). The
  generator writes each frame's width, height and cell anchor (`cell_pivot_px * 2`) into `tile_anchors.lua` as one
  packed integer and the app draws the sprite native at `(cell anchor - sprite anchor)`, so the pivot stays exactly
  on the cell centre. The floor diamond is 128 x 64, the cell-centre step is `(64, 32)`, walls still fit the cell box
  `(64, 128, 64, 32)` used by the camera, the visibility bubble and the occlusion box (63 other frames — 5 props, 27
  outdoor and 31 castle decor — now extend past that box and are drawn whole), and wall props and surface props
  carry the mount/elevation baked by `cell_pivot_px`. A multi-tile sprite is still placed by its ground anchor on
  one cell: collision blocks that cell and depth sorting uses its world position, so the new buildings, mountains
  and tree canopies overlap their neighbours and do not use the footprints suggested by the atlases.
- **The knight, the skeletons and the townsfolk** come from `knight_eink_v3`, `skeleton_eink_v3` and
  `peaceful_npcs_eink_v3_redrawn`: the knight's body and held equipment layers (heater shield in the left hand, longsword in
  the right hand) are composited in the animation's `equipment_draw_order`, and the three skeleton variants are used
  as the atlas bakes them. The six mobile townsfolk carry their idle pose and two walk frames in the four grid
  directions (`npc_<name>_idle_<dir>_0`, `npc_<name>_walk_<dir>_0/1`); the seven still townsfolk carry only their
  south-east idle pose (`npc_<name>_idle_se_0`), the heading they keep. All characters use the four grid directions
  (`se`, `sw`, `ne`, `nw`), and the knight and skeletons also carry their attack, hit and death frames. Character
  sprites use a
  240 x 180 box with the cell anchor at `(120, 128)` because attack swings and death poses do not fit a tile frame.
- **Only the current section is drawn.** Floors and rugs of the current room and the doorway threshold cells are
  cached as the ground. Static layers and characters are merged on every draw in isometric order `(world y, world x,
  layer)`: all walls, wall props, floor props and surface props are drawn in a first depth pass, then pickups, then
  the characters with the non-portal static layers in a second depth pass so a wall, column or table in front of a
  character occludes it while one behind does not; front walls have a rank above the characters so they also occlude a
  character standing behind an interior cut. Portal cells keep the door frame or staircase in the first pass under
  every character, so a doorway never hides a character standing on its foot or crossing it, including arrival from a
  bottom or right door. Dead skeletons stay in the same order as corpses. Cells outside the current section are never
  handed to `cv:image`, and a doorway threshold only draws its door frame. Sprite bounds are the tight frame and
  its anchor, culled against the map window and, on a partial redraw, against the dirty rectangle.
- **Visibility bubble around the knight (posterior wall sheets only).** A 92 px screen-space circle centred on the
  knight's cell anchor hides only the posterior/front wall sheets (SE/SW) that sort after the knight (the cell
  immediately below him and the two side cells in front, plus the SE/SW sheets of his own cell). The top/back NE/NW
  walls are never hidden, including those drawn behind the knight and the NE/NW walls of cells in the front bubble;
  wall props, furniture, trees, columns, stairs, portals and surface props are not hidden in this version. The floor
  and rug remain visible in the wall hole. This is visual only: collision, paths, portals and blocked cells are
  untouched, and the hidden wall sheets come back as the knight moves away from them.
- **Cached ground layer of the view.** Each room tram view caches the ground (floors, rugs and the doorway threshold
  walls outside the current room) in a session block named `t<room>_<camera x hex>_<camera y hex>` (cameras offset
  by 4096 to fit the 15-character session key limit) with a 16-byte header and one bit per pixel (the base only uses
  ink 0 and paper 15; about 40 KB on a 524 x 600 map window), at most six views. Static layers and characters are
  composed over that ground on every draw, so the visibility bubble can remove a static without rebuilding the cached
  ground. A later visit of the same room, a tram change back or a new open of the app reuses the ground block with
  one `canvas:blit` of the dirty rectangle. The session block key carries the room id and the camera, and is
  registered in the small `cache` session with a signature of the tile version (19), dungeon seed and view size; a
  new dungeon or a resize destroys the registered blocks and writes a new signature, while entering another room
  keeps the blocks of the same dungeon up to the six-view LRU. Blocks use
  `alive()` and are re-requested when the allocator gives them back; without room for a block the app still draws the
  view directly, and if a cached `canvas:blit` fails for want of memory the whole ground is redrawn from the floor and
  rug sprites directly so it is never left stale. A tram cache hit skips the `Loading...` panel and goes straight to
  the single `gld16` present; a room transition still builds the room and shows the panel.
- **Minimal canvas and glass changes.** Inside the current view a move only invalidates the union of the old and new
  knight rectangles, expanded by the sprite rectangles of the walls hidden by the visibility bubble at the old and new
  positions, and `draw_map` blits only that rectangle from the cached ground and redraws only the static sprites
  intersecting it (with the same depth order and wall-only bubble filter). The circular war map changes with the player
  cell and the enemies, so that rectangle is joined with the minimap box when it changes and the clean `gld16` pass
  covers both. Crossing a door, a stair or a tram blits the cached ground once and invalidates the map canvas. The
  tile colours are only ink 0 and paper 15, so the app uses the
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
New game and Map buttons, so `sys.session('state', 1024)` keeps just the layout version `v11`. The current game lives in `/data/dungeon_o_clock/game.txt` (format
`dungeon_o_clock 14`):

```
dungeon_o_clock 14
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

`room` is the local room level id inside the current dungeon plan; `size` is the width x height of the single room
map window, including a doorway threshold row or column when present. The loader rebuilds the room from the plan and
its saved level record, checks that the saved level record matches the plan's room (width, height, theme and room
seed), checks the saved size and player cell, and falls back to a new game when they do not match.
`hp` and the partial damage `hurt` are restored from the save. `cleared_seeds` lists the seeds of dungeons already
cleared so going up and down the same staircase does not count the same dungeon twice.

The created room and corridor levels live in `/data/dungeon_o_clock/levels.txt` (format `dungeon_o_clock_levels 11`);
each line is one room level:

```
dungeon_o_clock_levels 11
7|12|forest|13|11|1025555898||5,7|cff1cff1fff1fff1fff1fff1fff1fff1fff1ff70ff70
7|2|corridor|6|6|123456789|skeleton_unarmed,2,3,2,1;skeleton_sword,4,4,3,0|3,5|f3f3f3f3f3f3
```

The fields are dungeon seed, room id, theme, interior width, interior height, room seed, a semicolon-separated list of
enemy snapshots (`variant,row,col,hp,alive`), a semicolon-separated list of the remaining hearts (`row,col`) and the
room shape mask of one hexadecimal digit per four floor cells per row (bit 0 of each nibble is the leftmost column
of that group); an optional semicolon-separated suffix lists the solid walls inside the room as `row,col,nibble`
(1 NE, 2 NW, 4 SE, 8 SW), and a final `;s<kind>,<u>,<v>` token in the shape field records the staircase position
inside the room (kind `up` or `down`, and its horizontal and vertical fractions) so the minimap keeps the staircase
mark after reopening the app. A
room record is created the first time the room is entered and is updated whenever the game is saved, so a later visit
through the same door restores the same layout and the saved enemy positions, health and hearts.

The camera is not saved: it is computed from the player's current room and tram when the app opens or the room
changes. The path itself is not saved either: after a walk ends the game file is written once at most 1.2 s later,
and immediately when a room door or a staircase is used, on death and on pause or close, so closing the app in the
middle of a walk keeps the last arrived cell. The cache index is written on pause or close rather than on every new
view. A quiet return composes the page and uses `ui.forget_damage()` instead of presenting it again. The tile cache
lives in the `cache` and `t...` session blocks and is left on the card when the app closes; a new dungeon or a
resize empties it.

## The probe

`run dungeon_o_clock "probe seed=7"` prints the view geometry, the current single-room level, the plan's door and
interior-garden counts (`network doors=... rich=... gardens=...`), the number of cells cut from the rectangular
footprint, the grid (`.` walkable floor, `o` blocked floor, `E` entrance, `D` door portal, `U` up staircase, `X` down
staircase, `_` no cell), every portal with its foot and destination, the cache counters, combat and the state with the
camera, HP, counters and current room:

```
[dungeon_o_clock] view x=8 y=168 w=524 h=600 cam=... step=64,32 anchor=64,128
[dungeon_o_clock] plan rooms=31 corridors=6 start_size=15x12 exit_size=10x11
[dungeon_o_clock] network doors=84 rich=20 gardens=5
[dungeon_o_clock] forest path=... castle=...
[dungeon_o_clock] level depth=1 seed=7 room=12 theme=forest cols=15 rows=12 floor=... visible=... connected=1
[dungeon_o_clock] shape carved=...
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

- `dungeon_o_clock.lua`: the section camera, section-only drawing, finger handling, room building and persistence.
- `architect.lua`: the plan architect — four named zones, the specific and secondary room placements with their
  shape rules, the fill slots from the theme pool, and the door and corridor network — loaded with
  `require('architect')` so the entry file stays under the source ceiling.
- `rooms.lua`: the per-theme coherent room layouts and the shared placement, wall-dressing, rug and prison-cell
  helpers, loaded with `require('rooms')` so the entry file stays under the source ceiling.
- `layouts_extra.lua`: the layouts of the village, farm, river, mountain, shrine, ruins, traps, alchemist, workshop,
  tavern, study and tower themes, merged into the layout table by `rooms.lua`.
- `grid.lua`: the shared grid helpers — path painting and the knight's visibility bubble/occlusion dirty box —
  loaded with `require('grid')` so both the entry file and `rooms.lua` stay under their source ceilings.
- `enemy.lua`: the enemy helpers and room population — deterministic patrol routes, line-of-sight checks, the
  breadth-first step towards the knight, restoring or spawning hostile skeletons and neutral townsfolk, and the
  neutral townsfolk step — loaded with `require('enemy')` so the entry file stays under the source ceiling.
- `npcs.lua`: the neutral townsfolk configuration — the peaceful room roles, the curated cast and its zones, the
  deterministic placement that avoids hearts, portals and protected cells, and the patrol step of the mobile
  characters — loaded with `require('npcs')`.
- `roles.lua`: the theme palettes, wall and rug lists and wall-name selector, loaded with `require('roles')` so the
  entry file stays under the source ceiling; its name-group lists carry the castle wall edges, wall props and
  rugs used by the per-theme layouts.
- `tile_anchors.lua`: generated by `tools/make_dungeon_o_clock_tiles.py`; the 604 tile anchors (the 603 tile
  sprites and the recessed down staircase) packed as one integer a name, decoded by the app into width, height and
  anchor, loaded with `require('tile_anchors')`.
- `minimap.lua`: the two-colour circular minimap and the full-page map view, loaded with `require('minimap')`; builds
  the contiguous proportional floorplan from the 5 x 5 room grid, draws the visited rooms from their saved irregular
  cell shapes, corridor connectors, door openings, stair marks, current-room hostile monsters and neutral townsfolk,
  clips the minimap inside its
  ring and the full view inside the page area with the prominent knight target mark, and builds the frameless New
  game and Map buttons and the map-view close X.
- `manifest.json`: the page and the two boards with a glass and touch (`m5stack-paper`, `lilygo-t5s3-epaper-pro`).
- `res/tiles/tiles.tpk`: the single `TPK2` pack with all 861 sprites as `RLE2` frames: 603 tile sprites from
  `dungeon_base_eink_v3`, `dungeon_props_eink_v3`, `outdoor_eink_v3_detailed` and `castle_decor_eink_v3` (the base
  and its NE/NW/SE/SW wall variants, props, cobblestone, farmland, leaf litter, hay bales, wells, 16
  `path_dirt_edges_*` path masks, the 279 castle decor frames, village buildings, river, mountain, trap and
  workshop sprites), each at the 2x display scale cropped to its own frame (up to 594 x 576) with its anchor in
  `tile_anchors.lua`; the recessed down staircase (128 x 160), two hearts (36 x 36, full and empty), 44 knight
  sprites (240 x 180) from `knight_eink_v3`, 132 skeleton sprites (240 x 180) from `skeleton_eink_v3` and 79
  neutral townsperson sprites (240 x 180) from `peaceful_npcs_eink_v3_redrawn` (72 mobile frames and 7 south-east
  idle frames).
- `res/source/`: `dungeon_base_eink_v3_scale_checked.png/.json`,
  `dungeon_props_eink_v3_scale_checked.png/.json`, `outdoor_eink_v3_detailed_scale_checked.png/.json`,
  `castle_decor_eink_v3_scale_checked.png/.json`, `knight_eink_v3_scale_checked.png/.json`,
  `skeleton_eink_v3_scale_checked.png/.json` and `peaceful_npcs_eink_v3_redrawn_scale_checked.png/.json`; kept in
  git and left off the disk by `tools/make_disk.py`.
- `res/reload.ttf`: the one-glyph reload mark (Font Awesome Free 5.15.4 `sync`, U+F021, code 1) used by the
  frameless New game button; made by `tools/make_keys.py --marks sync=0x01 --drop 67 --family "lunokOS marks"`
  from the Font Awesome Free 5.15.4 solid face.
- `res/map.ttf`: the one-glyph map mark (Font Awesome Free 5.15.4 `map`, U+F279, code 1) used by the frameless Map
  button; made by `tools/make_keys.py --marks map=0x01 --drop 67 --family "lunokOS marks"` from the Font Awesome
  Free 5.15.4 solid face.
- `res/icon.png`, `res/icon-source.png`: the launcher icon and its master.
- `tools/make_dungeon_o_clock_tiles.py`: cuts the scale-checked dungeon, outdoor, castle decor, knight, skeleton
  and curated neutral townsperson atlases into tight 2x frames with per-sprite anchors, writes `tile_anchors.lua`,
  draws the full and empty hearts and the recessed down staircase, packs all 861 sprites into `res/tiles/tiles.tpk`
  as `RLE2` frames (refusing a pack over the 512 KiB preload ceiling) and writes the icon master.
- `/data/dungeon_o_clock/game.txt` (format 14), `/data/dungeon_o_clock/levels.txt` (format 11), the `cache` session
  (version 19) and the `t...` view blocks: run data, not in the repository.
