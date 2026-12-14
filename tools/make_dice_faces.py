#!/usr/bin/env python3
# =============================================================================
#  lunokOS :: tools/make_dice_faces.py
# =============================================================================
#  The dice of apps/dungeon_dice: the cube with its pips and the tetrahedron,
#  the octahedron and the dodecahedron with a number on every face.
#
#  Every face is two inks and nothing else: clean paper and the mark of its
#  value, because at the size the page samples a texture a speck of a pixel
#  reads as dirt on the die and not as a material. The app reads the four-bit
#  `ICS1` files; the PNG next to each one is the master a person edits, the same
#  way an icon has its `icon-source.png`. Only levels 0 and 15 are written: this
#  die is drawn with the two inks of the glass.
#
#  The cube keeps the pips of a board-game die; the others carry the number,
#  drawn with the five by seven table of the system's face (docs/92), which is
#  what makes a twelve read like a twelve of this screen and not like a font of
#  the machine the files were made on.
#
#  The model and the faces come out of one place: the normal of a face, the two
#  axes its mark is upright on and the texture it carries are the same fact, and
#  the app's table of faces is printed here so that pasting it cannot disagree.
#
#  Usage:
#     tools/make_dice_faces.py                      # the app's own res/
#     tools/make_dice_faces.py --out /tmp/faces
#     tools/make_dice_faces.py --lua                # and the tables for the app
#
#  Needs Pillow, like the other drawing tools of this repository.
# =============================================================================

import argparse
import math
import os

try:
    from PIL import Image, ImageDraw
except ImportError:
    raise SystemExit("Pillow is needed:  pip install Pillow")

SIZE = 96          # the texture is read pixel by pixel
WORK = SIZE * 4    # drawn large and reduced, so the mark has a soft edge

# The pips of a die, in the face's own coordinates (0,0 is the top left).
LAYOUTS = {
    1: [(0.50, 0.50)],
    2: [(0.27, 0.27), (0.73, 0.73)],
    3: [(0.27, 0.27), (0.50, 0.50), (0.73, 0.73)],
    4: [(0.27, 0.27), (0.73, 0.27), (0.27, 0.73), (0.73, 0.73)],
    5: [(0.27, 0.27), (0.73, 0.27), (0.50, 0.50), (0.27, 0.73), (0.73, 0.73)],
    6: [(0.27, 0.27), (0.27, 0.50), (0.27, 0.73), (0.73, 0.27), (0.73, 0.50), (0.73, 0.73)],
}

# The five by seven digits of the system's face (docs/92), one string a row and
# a one where the pixel is ink.
DIGITS = {
    "0": ["01110", "10001", "10011", "10101", "11001", "10001", "01110"],
    "1": ["00100", "01100", "00100", "00100", "00100", "00100", "01110"],
    "2": ["01110", "10001", "00001", "00010", "00100", "01000", "11111"],
    "3": ["11111", "00010", "00100", "00010", "00001", "10001", "01110"],
    "4": ["00010", "00110", "01010", "10010", "11111", "00010", "00010"],
    "5": ["11111", "10000", "11110", "00001", "00001", "10001", "01110"],
    "6": ["00110", "01000", "10000", "11110", "10001", "10001", "01110"],
    "7": ["11111", "00001", "00010", "00100", "01000", "01000", "01000"],
    "8": ["01110", "10001", "10001", "01110", "10001", "10001", "01110"],
    "9": ["01110", "10001", "10001", "01111", "00001", "00010", "01100"],
}


def the_pips(value):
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


def the_centroid(poly):
    """The middle of a face, which is where its mark goes."""
    cx, cy, twice = 0.0, 0.0, 0.0
    for i in range(len(poly)):
        x0, y0 = poly[i]
        x1, y1 = poly[(i + 1) % len(poly)]
        cross = x0 * y1 - x1 * y0
        twice += cross
        cx += (x0 + x1) * cross
        cy += (y0 + y1) * cross
    if abs(twice) < 1e-9:
        return sum(p[0] for p in poly) / len(poly), sum(p[1] for p in poly) / len(poly)
    return cx / (3.0 * twice), cy / (3.0 * twice)


def the_scale(poly, value):
    """The biggest the number of a value may be and still be inside `poly`.

    A face of a solid is a regular polygon seen in its own texture, and a
    triangle has no room where a pentagon has plenty, so the size is measured
    and not written: the same one is then used for every face of the same die,
    because a twelve of one face and a twelve of the other three of a tenth of
    the size read as two different dice.
    """
    text = str(value)
    columns = len(text) * 6 - 1
    cx, cy = the_centroid(poly)
    for candidate in range(48, 1, -1):
        half_w = columns * candidate * 0.5 / WORK
        half_h = 7 * candidate * 0.5 / WORK
        box = [(cx - half_w, cy - half_h), (cx + half_w, cy - half_h),
               (cx + half_w, cy + half_h), (cx - half_w, cy + half_h)]
        if all(inside(poly, corner) for corner in box):
            return candidate
    return 2


def the_number(value, poly, scale):
    """The clean paper and the number of the value, set as the system's face does.

    `poly` is the face in its own texture, in (u, v) with v going down as the
    control reads it, and the number goes on the middle of that shape. The
    texture is read corner by corner from the model, so the polygon may lie
    turned in it and the number is still upright on the glass (docs/30).
    """
    cx, cy = the_centroid(poly)
    text = str(value)
    columns = len(text) * 6 - 1
    image = Image.new("L", (WORK, WORK), 255)
    draw = ImageDraw.Draw(image)
    left = cx * WORK - columns * scale * 0.5
    top = cy * WORK - 7 * scale * 0.5
    for index, glyph in enumerate(text):
        for row, bits in enumerate(DIGITS[glyph]):
            for column, bit in enumerate(bits):
                if bit != "1":
                    continue
                x = left + (index * 6 + column) * scale
                y = top + row * scale
                draw.rectangle([x, y, x + scale - 1, y + scale - 1], fill=0)
    image = image.resize((SIZE, SIZE), Image.LANCZOS)
    return image.point(lambda tone: 255 if tone >= 128 else 0)


def inside(poly, point):
    """Whether a point of the texture is inside the face (ray casting)."""
    x, y = point
    found = False
    j = len(poly) - 1
    for i in range(len(poly)):
        xi, yi = poly[i]
        xj, yj = poly[j]
        if (yi > y) != (yj > y):
            if x < (xj - xi) * (y - yi) / (yj - yi) + xi:
                found = not found
        j = i
    return found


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
#  The cube, as it has always been
# -----------------------------------------------------------------------------
#
#  The die is a model of the control `ui.view3d` (`kernel/view3d.cpp`), and the
#  model is written here so that the faces and the cube they cover come out of
#  one place: a corner of the cube and the texture of a face are the same fact.
#
#  `V3D1` is the format of the control (docs/30): a vertex a line, a texture
#  coordinate a line, and a face with its texture and three or four corners. The
#  corners are the face's own top left, top right, bottom right and bottom left,
#  which is the order the texture is read in (docs/30, docs/93).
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

# The six faces of the cube: the value, and the four vertices from the face's top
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

# The texture's own corners: top left, top right, bottom right and bottom left, with `v` going down as the control reads a texture
# —`texel` is `y = v * h`—, which is the same convention the other three solids are written with.
TEXCOORDS = [(0, 0), (1, 0), (1, 1), (0, 1)]


def write_cube(out_dir):
    """The `V3D1` model of the cube, with its six faces beside it."""
    lines = ["V3D1", "# the die of dungeon_dice: the faces are the .ics written beside it"]
    for x, y, z in VERTICES:
        lines.append("v %d %d %d" % (x, y, z))
    for u, v in TEXCOORDS:
        lines.append("t %d %d" % (u, v))
    for value, corners in FACES:
        sides = " ".join("%d/%d" % (corner, i + 1) for i, corner in enumerate(corners))
        lines.append("f face%d.ics %s" % (value, sides))
    path = os.path.join(out_dir, "die.mesh")
    with open(path, "w") as handle:
        handle.write("\n".join(lines) + "\n")
    print("wrote", path)


# -----------------------------------------------------------------------------
#  The other three: a face of the format is a triangle or a quad, so the
#  pentagons of the dodecahedron go in as three triangles that share the one
#  texture — the seams do not show because the fill under them is the same paper
#  and the mark is in the middle — and every face of every solid is cut from the
#  same code, so its normal, its two axes and its texture cannot disagree.
# -----------------------------------------------------------------------------

PHI = (1 + 5 ** 0.5) / 2

SOLIDS = {
    # The tetrahedron.
    "d4": [(1, 1, 1), (1, -1, -1), (-1, 1, -1), (-1, -1, 1)],
    # The octahedron.
    "d8": [(1, 0, 0), (-1, 0, 0), (0, 1, 0), (0, -1, 0), (0, 0, 1), (0, 0, -1)],
    # The dodecahedron: three golden rectangles turned, and the eight corners of
    # a cube. The planes are found from the corners and not written by hand, so
    # a number here cannot land on a plane the solid does not have.
    "d12": [(x, y, z) for x in (1, -1) for y in (1, -1) for z in (1, -1)]
    + [(0, s / PHI, t * PHI) for s in (1, -1) for t in (1, -1)]
    + [(s / PHI, t * PHI, 0) for s in (1, -1) for t in (1, -1)]
    + [(s * PHI, 0, t / PHI) for s in (1, -1) for t in (1, -1)],
}


def unit(v):
    n = math.sqrt(v[0] * v[0] + v[1] * v[1] + v[2] * v[2])
    return (v[0] / n, v[1] / n, v[2] / n)


def dot(a, b):
    return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]


def cross(a, b):
    return (a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0])


def the_planes(vertices):
    """The faces of the solid's hull: a plane per three corners that leaves every
    other corner under it, and the corners that lie on it.

    A solid of the page is convex and holds the middle, so a plane whose three
    corners are not in a line and that has every other corner on its inner side
    is a face, and its outward normal is that side's. Two planes that point the
    same way are one face, and the corners on it are its polygon.
    """
    eps = 1e-6
    planes = []
    count = len(vertices)
    for i in range(count):
        for j in range(i + 1, count):
            for k in range(j + 1, count):
                a, b, c = vertices[i], vertices[j], vertices[k]
                normal = cross((b[0] - a[0], b[1] - a[1], b[2] - a[2]),
                               (c[0] - a[0], c[1] - a[1], c[2] - a[2]))
                if dot(normal, normal) < eps:
                    continue
                normal = unit(normal)
                reach = dot(normal, a)
                if reach < 0:
                    normal, reach = (-normal[0], -normal[1], -normal[2]), -reach
                if any(dot(normal, v) > reach + eps for v in vertices):
                    continue
                seen = False
                for other, _ in planes:
                    if dot(normal, other) > 1 - 1e-4:
                        seen = True
                        break
                if seen:
                    continue
                planes.append((normal, reach))
    faces = []
    for normal, reach in planes:
        corners = [index for index, v in enumerate(vertices) if abs(dot(normal, v) - reach) < 1e-4]
        faces.append((normal, corners))
    return faces


def the_values(normals):
    """A value a face, and opposite faces summing one more than the faces there are."""
    order = sorted(range(len(normals)), key=lambda i: (-round(unit(normals[i])[1], 4),
                                                       -round(unit(normals[i])[2], 4),
                                                       -round(unit(normals[i])[0], 4)))
    values = [0] * len(normals)
    low, high = 1, len(normals)
    for i in order:
        if values[i] != 0:
            continue
        values[i] = low
        low += 1
        for j in order:
            if values[j] == 0 and dot(unit(normals[i]), unit(normals[j])) < -0.999:
                values[j] = high
                high -= 1
                break
    return values


def the_face(vertices, normal, poly_corners):
    """A face of a solid: the corners in the order its texture is read, the two
    axes of the face, the polygon it covers in that texture and its normal.

    The axes are the face's own: `ay` is the up of the die as near as the face
    allows and `ax` its right, so a number is upright when the face is square to
    the glass, and the normal is `ax × ay` — the three are what the app's table
    of the die says and what the nine numbers of the control turn with.
    """
    n = unit(normal)
    here = poly_corners
    centre = tuple(sum(vertices[index][axis] for index in here) / len(here) for axis in range(3))
    up = (0, 1, 0) if abs(n[1]) < 0.999 else (0, 0, 1)
    drop = dot(up, n)
    ay = unit((up[0] - drop * n[0], up[1] - drop * n[1], up[2] - drop * n[2]))
    ax = cross(ay, n)
    flat = []
    for index in here:
        d = (vertices[index][0] - centre[0], vertices[index][1] - centre[1], vertices[index][2] - centre[2])
        flat.append((dot(d, ax), dot(d, ay)))
    # Clockwise around the face, which is the reading order of a texture and
    # never a mirrored one: a corner keeps the texture point it was measured at.
    order = sorted(range(len(here)), key=lambda k: -math.atan2(flat[k][1], flat[k][0]))
    x0 = min(p[0] for p in flat)
    x1 = max(p[0] for p in flat)
    y0 = min(p[1] for p in flat)
    y1 = max(p[1] for p in flat)
    # **`v` goes down and not up** (0.193.5): the control reads a texture with the row the value says —`texel` is `y = v * h`—, so the
    # top of the face is `v` zero and the mark is drawn in the image the way the image is read. It was written the other way and the
    # numbers came out upside down, and on the twelve, whose pentagons are three triangles, upside down was also broken.
    poly = [((flat[k][0] - x0) / (x1 - x0), (y1 - flat[k][1]) / (y1 - y0)) for k in order]
    corners = [here[k] for k in order]
    return corners, poly, ax, ay, n


def write_solid(die, out_dir, lua):
    """The model of a solid, its textures and, if it is asked, the app's table."""
    vertices = SOLIDS[die]
    faces = the_planes(vertices)
    normals = [normal for normal, _ in faces]
    values = the_values(normals)
    lines = ["V3D1", "# the %s of dungeon_dice: the faces are the .ics written beside it" % die]
    for x, y, z in vertices:
        lines.append("v %.6f %.6f %.6f" % (x, y, z))
    next_coordinate = 1
    table = []
    measured = [the_face(vertices, normal, poly_corners) for normal, poly_corners in faces]
    scale = min(the_scale(poly, values[i]) for i, (_, poly, _, _, _) in enumerate(measured))
    for i, (corners, poly, ax, ay, n) in enumerate(measured):
        value = values[i]
        rows = levels_of(the_number(value, poly, scale))
        write_png(rows, os.path.join(out_dir, "%s_%d.png" % (die, value)))
        write_ics(rows, os.path.join(out_dir, "%s_%d.ics" % (die, value)))
        start = next_coordinate
        for u, v in poly:
            lines.append("t %.6f %.6f" % (u, v))
            next_coordinate += 1
        sides = [(corner + 1, start + k) for k, corner in enumerate(corners)]
        if len(sides) == 3:
            lines.append("f %s_%d.ics %d/%d %d/%d %d/%d" % (die, value, sides[0][0], sides[0][1], sides[1][0],
                                                            sides[1][1], sides[2][0], sides[2][1]))
        else:
            # The pentagon as three triangles that share its one texture.
            for a, b, c in ((0, 1, 2), (0, 2, 3), (0, 3, 4)):
                lines.append("f %s_%d.ics %d/%d %d/%d %d/%d" % (die, value, sides[a][0], sides[a][1], sides[b][0],
                                                                sides[b][1], sides[c][0], sides[c][1]))
        table.append((value, n, ax, ay))
    path = os.path.join(out_dir, "die%d.mesh" % len(normals))
    with open(path, "w") as handle:
        handle.write("\n".join(lines) + "\n")
    print("wrote", path)
    if not lua:
        return
    print("  -- the %s" % die)
    print("  faces = {")
    for value, n, ax, ay in sorted(table):
        print("    { value = %d, n = { %.6f, %.6f, %.6f }, ax = { %.6f, %.6f, %.6f }, ay = { %.6f, %.6f, %.6f } }," %
              (value, n[0], n[1], n[2], ax[0], ax[1], ax[2], ay[0], ay[1], ay[2]))
    print("  },")
    print("  symmetry = 1,")


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--out", default="apps/dungeon_dice/res")
    parser.add_argument("--lua", action="store_true", help="and print the tables of the app")
    args = parser.parse_args()
    os.makedirs(args.out, exist_ok=True)
    for value in range(1, 7):
        rows = levels_of(the_pips(value))
        write_png(rows, os.path.join(args.out, "face%d.png" % value))
        write_ics(rows, os.path.join(args.out, "face%d.ics" % value))
    write_cube(args.out)
    for die in ("d4", "d8", "d12"):
        write_solid(die, args.out, args.lua)


if __name__ == "__main__":
    main()
