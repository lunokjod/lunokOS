#!/usr/bin/env python3
# =============================================================================
#  lunokOS :: tools/make_dice_faces.py
# =============================================================================
#  The six textured faces of apps/dungeon_dice.
#
#  Each face is two inks and nothing else: clean paper, a framed edge and the
#  pips of its value with a light catch on the rim — no grain and no flecks,
#  because at the size the page samples a texture a speck of a pixel reads as
#  dirt on the die and not as a material. The app reads the four-bit `ICS1`
#  files; the PNG next to each one is the master a person edits, the same way
#  an icon has its `icon-source.png`. Only levels 0 and 15 are written: this
#  die is drawn with the two inks of the glass.
#
#  Usage:
#     tools/make_dice_faces.py                      # the app's own res/
#     tools/make_dice_faces.py --out /tmp/faces
#
#  Needs Pillow, like the other drawing tools of this repository.
# =============================================================================

import argparse
import os

try:
    from PIL import Image, ImageDraw
except ImportError:
    raise SystemExit("Pillow is needed:  pip install Pillow")

SIZE = 96          # the texture is read pixel by pixel by the Lua mapper
WORK = SIZE * 4    # drawn large and reduced, so the pips have a soft edge

# The pips of a die, in the face's own coordinates (0,0 is the top left).
LAYOUTS = {
    1: [(0.50, 0.50)],
    2: [(0.27, 0.27), (0.73, 0.73)],
    3: [(0.27, 0.27), (0.50, 0.50), (0.73, 0.73)],
    4: [(0.27, 0.27), (0.73, 0.27), (0.27, 0.73), (0.73, 0.73)],
    5: [(0.27, 0.27), (0.73, 0.27), (0.50, 0.50), (0.27, 0.73), (0.73, 0.73)],
    6: [(0.27, 0.27), (0.27, 0.50), (0.27, 0.73), (0.73, 0.27), (0.73, 0.50), (0.73, 0.73)],
}


def the_face(value):
    """The clean paper, its frame and the pips of the value."""
    image = Image.new("L", (WORK, WORK), 255)
    draw = ImageDraw.Draw(image)
    # A black frame with a paper line inside it: the edge of a die face.
    draw.rectangle([0, 0, WORK - 1, WORK - 1], outline=0, width=16)
    draw.rectangle([16, 16, WORK - 17, WORK - 17], outline=255, width=6)

    radius = int(WORK * 0.105)
    for fx, fy in LAYOUTS[value]:
        cx = int(fx * WORK)
        cy = int(fy * WORK)
        draw.ellipse([cx - radius, cy - radius, cx + radius, cy + radius], fill=0)
        # The catch of light on the upper-left rim is what makes the pip look
        # sunk into the material rather than printed on it.
        draw.arc([cx - radius + 4, cy - radius + 4, cx + radius - 4, cy + radius - 4],
                 start=180, end=270, fill=255, width=6)
    image = image.resize((SIZE, SIZE), Image.LANCZOS)
    return image.point(lambda tone: 255 if tone >= 128 else 0)


def levels_of(image):
    """The two levels of every pixel: paper (15) or ink (0)."""
    pixels = image.convert("L").load()
    rows = []
    for y in range(SIZE):
        row = []
        for x in range(SIZE):
            row.append(15 if pixels[x, y] >= 128 else 0)
        rows.append(row)
    return rows


def write_png(rows, path):
    image = Image.new("L", (SIZE, SIZE))
    pixels = image.load()
    for y in range(SIZE):
        for x in range(SIZE):
            pixels[x, y] = rows[y][x] * 17
    image.save(path)


def write_ics(rows, path):
    """ICS1: 'ICS1', the width and the height as two little-endian words, and
    the rows, two pixels a byte, the left one in the high nibble."""
    with open(path, "wb") as handle:
        handle.write(b"ICS1")
        handle.write(bytes([SIZE & 0xFF, SIZE >> 8, SIZE & 0xFF, SIZE >> 8]))
        for row in rows:
            line = bytearray()
            for x in range(0, SIZE, 2):
                line.append((row[x] << 4) | row[x + 1])
            handle.write(line)


# -----------------------------------------------------------------------------
#  The model
# -----------------------------------------------------------------------------
#
#  The die is a model of the control `ui.view3d` (`kernel/view3d.cpp`), and the
#  model is written here so that the faces and the cube they cover come out of
#  one place: a corner of the cube and the texture of a face are the same fact.
#
#  `V3D1` is the format of the control (docs/30): a vertex a line, a texture
#  coordinate a line, and a face with its texture and three or four corners.
#  The corners are the face's own top left, top right, bottom right and bottom
#  left, which is the order the texture is read in (docs/30, docs/93).
VERTICES = [
    (1, -1, 1),    # 1
    (1, -1, -1),   # 2
    (1, 1, -1),    # 3
    (1, 1, 1),     # 4
    (-1, -1, -1),  # 5
    (-1, -1, 1),   # 6
    (-1, 1, 1),    # 7
    (-1, 1, -1),   # 8
]

# The six faces of the die: the value, and the four vertices from the face's top
# left, clockwise. Opposite faces sum seven, and the corner 1, 2, 3 is the one the
# page opens with.
FACES = [
    (3, (1, 2, 3, 4)),
    (4, (5, 6, 7, 8)),
    (1, (7, 4, 3, 8)),
    (6, (5, 2, 1, 6)),
    (2, (6, 1, 4, 7)),
    (5, (2, 5, 8, 3)),
]

# The texture's own corners: top left, top right, bottom right, bottom left.
TEXCOORDS = [(0, 1), (1, 1), (1, 0), (0, 0)]


def write_model(path):
    """The `V3D1` model of the die, with the six faces beside it."""
    lines = ["V3D1", "# the die of dungeon_dice: the faces are the .ics written beside it"]
    for x, y, z in VERTICES:
        lines.append("v %d %d %d" % (x, y, z))
    for u, v in TEXCOORDS:
        lines.append("t %d %d" % (u, v))
    for value, corners in FACES:
        sides = " ".join("%d/%d" % (corner, i + 1) for i, corner in enumerate(corners))
        lines.append("f face%d.ics %s" % (value, sides))
    with open(path, "w") as handle:
        handle.write("\n".join(lines) + "\n")


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--out", default="apps/dungeon_dice/res")
    args = parser.parse_args()
    os.makedirs(args.out, exist_ok=True)
    for value in range(1, 7):
        rows = levels_of(the_face(value))
        png = os.path.join(args.out, "face%d.png" % value)
        ics = os.path.join(args.out, "face%d.ics" % value)
        write_png(rows, png)
        write_ics(rows, ics)
        print("wrote", png, "and", ics)
    model = os.path.join(args.out, "die.mesh")
    write_model(model)
    print("wrote", model)


if __name__ == "__main__":
    main()
