# Dungeon o'Clock — splash screen prompt: the cover of the game

Create ONE picture: the cover that the device shows on its whole screen while the game **Dungeon o'Clock**
loads. It is a page of an e-ink panel: 540 × 960 pixels, sixteen levels of grey, no colour, no animation.
Read every rule before drawing; the picture is shown 1:1 and a machine, not a printer, turns it into ink.

## 1. What you are given, and what to do with it

- **The logo** (`Dungeon'o'clock title.png`): the wordmark *Dungeon O'Clock* in blackletter, its capital D an
  illuminated letter with a dragon inside, a vine ornament running under the word. **Use it exactly as it is**:
  do not redraw it, do not re-letter it, do not change its shape or its silhouette, do not stretch it, do not
  add an outline, a shadow or a glow of your own. Scale it uniformly and place it. It is the title of the
  picture and the first thing a person reads.
- **The tiles of the game**: sheets of sprites drawn in black ink on white paper — floors, walls, doors, arches,
  stairs, columns, trees and grass, furniture, wells, the knight and the other characters, the monsters, the
  items. They are the world and the line of this picture: **build the scene out of them** — rearranged and
  composed into the picture, never pasted as a sheet — keep their **2:1 isometric projection** and their
  woodcut line, and do not invent another style beside them.
- **The cover the game has today** (`res/splash.png`), if you are given it, says only where the game is now:
  that same logo over a collage of rooms. Make a better composed picture, not a copy of it.

The files worth attaching, if you pick them: the logo; the knight (`prompt_player_knight.png`); the rooms of the
clearing, the hall, the abbey and the catacombs (`prompt_zone_forest.png`, `prompt_zone_throne.png`,
`prompt_zone_abbey.png`, `prompt_zone_abbey_cloister.png`, `prompt_zone_catacombs.png`); the shared props and
the trees (`prompt_shared.png`, `prompt_trees.png`); the cast you want in the scene (`prompt_npc_farmer.png`,
`prompt_npc_dog.png`, `prompt_npc_monk.png`, `prompt_enemy_skeleton_sword.png`, `prompt_enemy_wolf.png`); and
the drawer with the hourglass (`prompt_items_player.png`).

## 2. The file (hard)

- **Exactly 540 × 960 px**, portrait, the ratio 9:16. If your tool only draws a multiple, draw 1080 × 1920 with
  the same composition and say so: it will be reduced exactly by two.
- **ONE PNG, opaque, 8-bit greyscale.** No alpha, no transparency, no colour: a colour is turned into grey and
  its hue is lost, so paint in grey from the start.
- **Under 500 kB.**
- No frame, no border, no mock-up, no device, no paper texture, no vignette, no signature, no watermark.

## 3. How the device shows it (hard: do not fight these)

- The screen is **4.7 inches, 234 ppi**: one pixel is **0.108 mm**, the whole page is **5.8 × 10.4 cm**. The
  picture is looked at as a sheet of paper that size, in the hand, at arm's length. If a detail is not readable
  at that size it is not there at all.
- It is shown **1:1, never scaled**, on the whole panel, in one wash of sixteen levels.
- **The top 48 px (5 mm) and the bottom 20 px (2 mm) are painted over** by the two strips of the system: paper,
  each with a 2 px ink line on the side that faces the picture (the top one carries the name of the app, the hour
  and the battery). Keep both bands **plain paper, empty**, with nothing to read in them and no drawing cut by
  them: the picture lives between y 48 and y 940.
- **The bottom-right corner is stamped** with the name of the firmware in ink (about 180 × 16 px, 16 px from the
  right edge and 16 px from the bottom). Keep that corner **quiet and light**: flat paper, nothing drawn there.
- **The device dithers.** It turns the picture into the sixteen levels of grey with a fixed 4 × 4 ordered
  dither, and it takes the page colour — ink or paper — from the outer ring of pixels:
  - Paint in **flat areas of a few tones**: paper white, one light grey, one mid grey, one dark grey and ink
    black (0 = ink, 15 = paper). Broad, quiet gradients only: a smooth gradient dithers into a 4 × 4 pattern,
    and a feature thinner than 2 px or two tones apart turns into speckle.
  - Keep the **outer edge of the picture light** (paper). The page is then paper, which is the tone the stamp
    is written in.
  - **No wide uniform margin**: the device cuts the uniform air around the drawing and centres what is left, so
    a margin of more than a few pixels is thrown away and the composition moves a little. The art reaches the
    left and the right edge; the two reserved bands are paper and may be trimmed.

## 4. The picture: one hour in the dungeon

The game is a knight in an isometric world — the clearing of a wood, a castle, an abbey and the catacombs
under them — that keeps the **eight hours of the office**: Matins, Lauds, Prime, Terce, Sext, None, Vespers,
Compline. The bell of each hour rings through the rooms, and from Matins until Lauds the whole game is drawn
inverted — night is paper on ink. So the cover is **the world cut open, from the daylight on top to the dark
below, with the ring of the hours behind it**, in this order on the page:

1. **The bands of the frame (y 0–48 and y 940–960)** — plain paper; the system writes its own strips there.
2. **The title (y 56–226)** — the logo, centred, **496 px wide** (its own proportions: 496 × 170), in ink on
   paper. Behind it a quiet paper sky: no texture, at most one light grey.
3. **The ring of the hours (y 200–700, behind everything)** — a great thin ring about 460 px across, centred
   on the page around (270, 450): paper and ink, **eight ticks** and one hand from the centre to a tick. Its
   upper arc is ink on paper — the day sky; its lower arc is paper on ink — the night under the ground. A small
   sun disc on the top of the ring and a crescent moon on the bottom say which half is which. Do not letter
   the ring: the hours are its ticks, not words.
4. **The hill, cut open (y 210–700)** — an isometric island in the middle, a section of the ground, its rooms
   stacked one under another and **cut at the front**, the way a book plate of a castle shows its floors:
   - **the clearing on top** (5 × 4 cells at the game's own size): the cobbled plaza with the well or the
     great stone in its middle, the four dirt arms leaving it, the trees on its shoulders, the fence gates at
     the edge, a farmer and a dog. This is the room the game starts in, and the knight stands in its middle.
   - **the rock under the grass** — a bold band of strata, 30–60 px, with woodcut cross-hatching, going down at
     the sides as the cut of the hill.
   - **the keep of the castle, cut open** — a room of the great hall in the rock: stone floor in 2:1 diamonds,
     two columns, the throne or the long table, banners on the wall, a guard; the room is dark and its lights
     (torch, brazier, candles) are the only white in it.
   - **the catacombs at the bottom** — the vault in solid ink with the stone stair going down into it, a
     skeleton with a sword and a raised bone hand coming out of the black. This is the darkest mass of the
     picture.
   Every room keeps the tiles' own scale: **an isometric cell is 64 × 32 px**, a wall about 72 × 132, a
   standing figure 70–90 px tall. Never shrink a tile below that: its lines are 1–2 px and they would turn to
   a grey smear.
5. **The knight and the door (y 690–920)** — the biggest figure of the page, about **220 px tall**, in the
   lower left, three quarters towards the viewer: full plate armour, the closed helmet, the heater shield with
   the cross on the left arm, the longsword in the right hand. Behind him the **arched doorway of the dungeon**,
   black inside, its pointed arch in stonework cut from the tiles; at his feet the ink floor and, half of a
   cell's size away, the hourglass of the game (an item of the drawer: the clock that is in the name).
6. **The right of the foot (from x 340, y 920 down)** — flat paper, empty: the device stamps the firmware there.

**What makes it good**: one light, one dark, and a straight road down the page — title, ring and hill, knight
and door. Big masses of ink in the bottom third and a clean paper top; the eye has one place to start (the
logo) and one place to fall (the black doorway under the knight). The grey washes do the rock and the sky, and
nothing else.

## 5. Line, value and tone (hard)

- **Style: medieval woodcut / pen-and-ink engraving**, the same hand as the tiles: bold clean outlines, solid
  black shadow sides, woodcut hatch lines drawn as black strokes, no grey wash inside a tile, no cartoon
  outline, no pixel art, no photorealism, no 3D render, no glow, no soft-focus, no lens effects.
- The game's sprites are two colours ink-on-paper; **this picture may use up to six tones** so that the rock,
  the sky and the depth of the section can breathe — paper, two light greys, one mid grey, one dark grey, ink —
  and they must be **flat**: a tone change is a shape, not a shading.
- **Contrast is what reads at 5.8 cm.** Ink on paper is the text; a dark grey on a mid grey is nothing. Keep at
  least three levels between anything that has to be told apart.
- **No word in grey**: only the logo is lettered, and it is in ink on paper.
- Depth is said by **overlap and by size**, not by blur or by shadow.
- Leave **air**: nothing within 16 px of the left or the right edge, and nothing under the knight's feet but
  the floor.

## 6. Not in the picture

- No text other than the logo: no tagline, no subtitle, no "loading", no credits, no year, no title bar, no
  button, no arrow, no interface of any kind.
- No frame, no border, no cartouche around the logo, no corner ornaments that touch the edges.
- No colour, no sepia, no parchment photo texture, no stains, no drop shadows, no neon, no glow behind the logo.
- No invented cast: the knight, the monsters and the townsfolk are the ones of the tiles; do not add a dragon,
  a wizard, a princess or a chest with eyes. (The dragon of the capital D is already drawn in the logo.)
- No modern thing: no helmet of a car, no lamp post of glass, no printed page of a book with modern type.
- No signature, no watermark, no URL, no grid lines, no sheet of sprites.

## 7. Before returning, check

- 540 × 960 px, opaque, greyscale, under 500 kB, one PNG and nothing else.
- The top 48 px are plain paper. The bottom-right corner is light and empty. The outer edge is light.
- The logo is whole, uncropped, unstretched, in its own proportions, in ink on paper, and it is the widest
  thing on the page.
- The right way up: the rooms are 2:1 isometric (a floor diamond twice as wide as it is tall), the verticals
  are vertical, and no room is drawn flat or in frontal elevation.
- Squint at it (or look at it 5.8 cm wide): the title, the ring, the hill, the knight and the black door are
  still there, in that order. If any of the five has gone, the picture is not finished.
