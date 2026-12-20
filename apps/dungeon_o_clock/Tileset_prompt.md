You are a senior 1-bit isometric pixel artist and game asset designer. Create a complete, production-ready tileset for a medieval dark-fantasy e-ink dungeon crawler called "Dungeon o'Clock", and return both the PNG sprite sheets and one JSON metadata manifest named "tileset.json".

STYLE
- Pure 1-bit ink-on-paper art: only solid black ink (#000000) and opaque paper white (#FFFFFF), with transparent background everywhere else.
- No grayscale, no colors, no gradients, no soft shadows, no glow, no anti-aliasing, no blur and no semi-transparent pixels.
- Crisp pixel art with strong silhouettes, readable at small size on a 4.7-inch e-ink display. Use clean 1-bit dithering or hatching only when it improves texture.
- Medieval woodcut / old engraving / storybook fantasy style, slightly ruined and atmospheric, never cartoonish or modern.
- Consistent top-left lighting and consistent line weight across every sprite.
- Isometric 2:1 projection with visible NE/NW back walls and SE/SW front walls. No 1:1 isometric, no top-down view, no perspective vanishing point, no 3D render look.

TECHNICAL SCALE AND GRID
- Source scale 1x: floor tile is a 2:1 isometric diamond of 64 x 32 pixels.
- Virtual cell: 128 x 128 pixels; ground anchor/pivot at (64, 96).
- Standard wall height: 48 pixels. Standard clear doorway height: 42 pixels.
- Adult character reference height: 38 pixels.
- Keep every sprite at exactly the same scale across the whole set.
- Large props, trees and buildings may be larger than one cell, but must stay intact, uncropped and anchored to the same 2:1 isometric ground grid.
- Arrange sprites on clean sheets with generous transparent padding, no overlapping sprites, no cell borders and no background scenery.
- Output transparent PNG sprite sheets. If true transparency is unavailable, use a flat chroma-green (#00FF00) background only outside the sprites and never inside them.

SHEET CONTENT
Produce separate coherent sheets or clearly separated groups for:

1. SHARED FLOORS, PATHS AND MASKS
- Isometric floor diamonds: stone slabs, flagstones, cobblestone, wooden planks, mosaic, checker, inlay, cracked and rough floors, dirt, gravel, sand, grass in several variants, leaf litter, roots, wildflowers, ploughed farmland, crop fields.
- Complete modular dirt-path and river edge sets: isolated, straight, corners, T-junctions, crossings and mixed masks for all four isometric edges.
- Rugs: striped runners, medallion hall rugs, fleur-de-lis rugs, heraldic rugs, geometric rugs, checker runners, round rugs, vine rugs, straw rugs.

2. WALLS, DOORS AND STAIRS
- Isometric wall edges for NE, NW, SE and SW, straight pieces and matching corners.
- Plain stone, cracked, reinforced, ruined and low walls.
- Castle carved wall variants: royal ashlar, carved arches, royal relief, wainscot, gothic tracery, fresco, pilasters, niche and stained glass.
- Door frames: wooden door, iron door, barred prison door, open arch, wooden fence gate, stone arch.
- Staircases: up staircase with visible steps and recessed down staircase.
- Wall-mounted pieces: torches, sconces, lanterns, banners, heraldic shields, crossed halberds, skull trophies, chains, hanging cages, paintings, tapestries, curtains, mirrors and wall fireplaces.

3. FOREST, DEEP FOREST AND GARDEN
- Outdoor ground: grass, dirt, wildflowers, leaf litter, roots, ploughed earth, crops and mossy stone.
- Trees: oak, pine, birch, fruit tree and dead tree in several variants.
- Stumps, bushes, clipped bushes, herb bushes, boulders, rubble, fallen logs, skulls and bones.
- Forest signpost, hay bales, well open and roofed, trough, handcart, baskets, pots, sacks, benches, urns and lantern posts.
- Walled castle gatehouse pieces: cobblestone floor, perimeter walls, corner pieces, open arch gate, torches, lanterns and banners.
- Stone arch opening into the catacombs.

4. VILLAGE AND FARM
- Cobblestone square and dirt lanes.
- Buildings: barn, farmhouse, cottage, tavern, smithy and chapel, each at the same 2:1 scale.
- Market stalls, carts, troughs, hay bales, woodpiles, lantern posts, signposts and a tree belt.

5. CASTLE, THRONE HALL AND CASTLE WING
- Gothic throne, royal dais, heraldic runner, round and fluted columns, floor braziers, candelabra and royal statues.
- Long banquet tables, round tables, high-back chairs, carved chairs and stools.
- Roast, bread, cheese, fruit, goblets, plates, candelabra and tablecloths.
- Fireplaces, sideboards, shelves, store barrels, crates and boxes.
- Four-poster beds with curtains, wardrobes, armoires, linen cupboards, chests of drawers and bedside tables with perfume, flowers, letters and books.
- Weapon racks, armour stands, training dummies, targets, map tables with maps, dice, coins and tankards.
- Altars, kneelers, lecterns, open books, scrolls, inkwells, hourglasses and stained-glass details.
- Treasure: open and closed chests, crowns, jewel boxes, coins, ingots, silver, display cabinets, lion statues and braziers.
- Carved bookcases, reading tables, small desks, open books, scrolls, candles and chess sets.
- Royal and heraldic wall decoration: tapestries, banners, paintings, shields, crossed halberds, sconces and torches.

6. INTERIOR GARDENS
- Castle parterre garden: stone ambulatory, cobble cross paths, lawn and flower parterre blocks, open well, diagonal columns, king/queen/lion statues, clipped bushes, benches, floor urns and oak trees.
- Abbey cloister garden: stone ambulatory, cobble cross paths, ploughed and crop herb beds, roofed well, corner columns, saint statues, fruit trees, herb bushes, benches, handcart, trough, pot, basket and sack.

7. CATACOMBS, CRYPTS AND RUINS
- Cracked, reinforced and ruined wall mixes; cracked, rough and flagstone floors.
- Coffins, sarcophagi, stone cages, iron cages, hanging cages, iron maiden, pillory and torture rack.
- Manacles, chains, skull trophies, skulls, bones, rubble and broken columns.
- Braziers, unlit wood torches and unlit iron torches.
- Ruined and low walls, broken arches and collapsed masonry.

8. THEMED CATACOMB ROOMS
- Corridor: striped runner, alternating round and fluted columns, braziers, wall lights, banners, skull trophies, passable skulls, bones and rubble.
- Dining hall: long wooden tables, benches, high-back chairs, tableware, barrels and sideboards.
- Kitchen: workbench, kitchenware, shelves, cupboards, barrels, crates, boxes, trough, grindstone, handcart, spinning wheel, pots, sacks, baskets, mortar and straw rugs.
- Bedroom: beds, bedside tables, wardrobes, armoires, chests of drawers, linen cupboards, curtains and round rug.
- Barracks: bunks, map table, stools, weapon racks, armour stands, dummies, targets, crates, barrels, chests, banners and crossed halberds.
- Prison: barred cell fronts and bars, cage, iron maiden, pillory, torture rack, guard table with keys, scrolls and skull, manacles and chains.
- Chapel: candle altar, book, goblet, urn, candelabra, checker runner, columns, kneelers, lectern, brazier and saint statues.
- Library and study: carved bookcases, reading tables, chairs, desks with maps, scrolls, ink, hourglass, chess and illuminated books, sideboards, bust, fireplace and rugs.
- Armoury: racks, armour stands, dummies, display cabinets, worktable with coins, dice, ingots and jewel box, chests, crates and barrels.
- Forge: stone forge, bellows, trough, anvil, pot, workbench with ingots, scales, mortar and candles, barrels, crates, handcart, grindstone, boxes, straw rug and iron torches.
- Alchemist: workbench and large table covered with potions, bottles, mortars, scales, books and scrolls, shelves, bookcases, cabinets, brazier, chest and wall chains.
- Workshop: loom, spinning wheel, workbench with sacks and baskets, stocked shelves, barrels, crates, boxes and straw rug.
- Tavern: long tables with chairs, stools, tankards, goblets, bread, cheese, roast, barrels, shelves, fireplace, hanging banners and bordered rug.
- Traps: gridded central grate, raised spike traps, floor levers, reward chest, racks and storage.
- Shrine: small outdoor chapel, cobbled central aisle, stone fence segments, coffins, sarcophagi and dead trees.
- Tower: raised central platform, stone railings, stairs at top and bottom, stone side bridges, columns, braziers and castle banners.
- River: modular winding water tiles, sand banks, boulders, bushes and trees.
- Mountain: mountain peaks, gravel and grass floors, cliff plateaus, boulders, rubble and sparse bushes.

QUALITY RULES
- Every sprite is isolated and reusable as a game tile or prop.
- All wall pieces must connect cleanly with their matching corner pieces.
- No baked-in room layouts, no backgrounds, no characters, no monsters, no UI, no text, no letters, no numbers, no labels, no grid lines, no borders and no watermarks.
- Keep the same visual language, ink density, scale, anchor and line weight in every sheet.
- Prefer clear, iconic shapes over tiny noisy detail.

JSON MANIFEST OUTPUT
Generate one separate valid JSON file named "tileset.json". Do not draw the JSON, letters, numbers or labels inside any PNG.

The JSON must be valid RFC 8259: no comments, no trailing commas, integer pixel coordinates, top-left origin, no duplicated frame names, and exact dimensions matching the PNG sheets. The example values below are illustrative; replace them with the real coordinates of the sheets you generate.

{
  "format": "dungeon_o_clock_tileset 1",
  "style": "1-bit-isometric-2to1-medieval-v3",
  "source_scale": 1,
  "projection": {
    "type": "isometric_2_1",
    "tile_w": 64,
    "tile_h": 32,
    "wall_height_px": 48,
    "door_clear_height_px": 42,
    "character_reference_height_px": 38,
    "virtual_cell_w": 128,
    "virtual_cell_h": 128,
    "virtual_cell_anchor_px": { "x": 64, "y": 96 }
  },
  "sheets": [
    {
      "name": "forest",
      "image": "forest_tiles_1x.png",
      "w": 1024,
      "h": 1024
    }
  ],
  "frames": {
    "floor_slabs_01": {
      "name": "floor_slabs_01",
      "image": "castle_tiles_1x.png",
      "category": "floor",
      "render_layer": "floor",
      "frame": { "x": 0, "y": 0, "w": 64, "h": 32 },
      "cell_pivot_px": { "x": 32, "y": 16 },
      "virtual_cell_anchor_px": { "x": 64, "y": 96 },
      "footprint": [1, 1],
      "walkable": true,
      "blocks_movement": false,
      "edges": [],
      "tags": ["stone", "slab", "castle"]
    },
    "wall_straight_edge_ne": {
      "name": "wall_straight_edge_ne",
      "image": "castle_tiles_1x.png",
      "category": "wall",
      "render_layer": "architecture",
      "frame": { "x": 80, "y": 0, "w": 64, "h": 66 },
      "cell_pivot_px": { "x": 32, "y": 64 },
      "virtual_cell_anchor_px": { "x": 64, "y": 96 },
      "footprint": [1, 1],
      "walkable": false,
      "blocks_movement": true,
      "edges": ["ne"],
      "wall_height_px": 48,
      "tags": ["stone", "castle"]
    },
    "tree_oak_01": {
      "name": "tree_oak_01",
      "image": "forest_tiles_1x.png",
      "category": "prop",
      "render_layer": "object",
      "frame": { "x": 0, "y": 0, "w": 90, "h": 112 },
      "cell_pivot_px": { "x": 45, "y": 106 },
      "virtual_cell_anchor_px": { "x": 64, "y": 96 },
      "footprint": [1, 1],
      "walkable": false,
      "blocks_movement": true,
      "edges": [],
      "tags": ["tree", "oak", "outdoor"]
    }
  }
}

REQUIRED JSON FIELD RULES
- "sheets" lists every PNG exactly once with its real pixel width and height.
- Every entry in "frames" is one complete reusable sprite, with a unique name.
- "image" inside a frame must match a sheet filename in "sheets".
- "frame" is the tight bounding rectangle of the sprite inside that PNG, not the virtual cell.
- "cell_pivot_px" is the exact pixel inside "frame" that must land on the projected cell ground anchor. For a floor diamond this is its center. For walls and upright props it is the ground contact point at the bottom center of the cell footprint.
- "virtual_cell_anchor_px" is always { "x": 64, "y": 96 }.
- "footprint" is the number of cells occupied: [width_cells, height_cells].
- "walkable" says whether the knight can stand on the cell.
- "blocks_movement" says whether the cell is blocked for walking.
- Passable clutter such as skulls, bones, coins, plates, scrolls and small rubble must have "walkable": true and "blocks_movement": false.
- Solid props, trees, walls, columns, furniture, coffins, sarcophagi, chests and statues must have "walkable": false and "blocks_movement": true.
- "category" must be one of: floor, path, water, rug, wall, wall_prop, door, arch, fence, stair, prop, furniture, surface_prop, clutter, building, outdoor_prop.
- "render_layer" must be one of: floor, rug, architecture, object, wall_prop, surface_prop, character.
- "edges" lists the isometric wall or path edges used: any subset of ["ne", "nw", "se", "sw"].
- Path and river masks must use the exact game naming pattern: "path_dirt_edges_<edges>" and "river_edges_<edges>", for example path_dirt_edges_ne_se or river_edges_ne_sw_nw.
- Wall pieces must use the exact game naming pattern: "wall_<style>_edge_<edge>", "wall_corner_edges_<edges>", "castle_wall_<style>_edge_<edge>", "wall_door_open_edge_<edge>", "wall_arch_open_edge_<edge>", "wall_door_barred_edge_<edge>", "fence_wood_gate_open_edge_<edge>".
- Stairs must use "stairs_up_ne_rise_48" and "stairs_down_ne_recessed".
- Floors use "floor_<material>_NN" or "ground_<material>_NN".
- Props use descriptive snake_case names, adding "_ne_sw" or "_nw_se" when their orientation matters.
- Multi-cell props and buildings stay as one complete frame, with their true footprint and pivot; do not crop them and do not split them unless they cannot fit on the sheet.
- Every frame rectangle must stay inside its sheet and must not overlap any other frame rectangle.
- The JSON must describe the exact sheets you produce: no invented frames, no missing files, no placeholder coordinates.