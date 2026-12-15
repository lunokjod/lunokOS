#!/usr/bin/env python3
# =============================================================================
#  lunokOS :: tools/make_rubik_icon.py
# =============================================================================
#  The master of the Rubik app's icon: an isometric cube with three faces of
#  nine scrambled stickers. The master is 448 x 448; tools/make_icon.py turns
#  it into the 94 x 94 PNG the launcher reads.
#
#  Usage:
#     tools/make_rubik_icon.py
#     tools/make_icon.py --png apps/rubik/res/icon-source.png \
#                        --out apps/rubik/res/icon.png
#
#  Needs Pillow.
# =============================================================================

import argparse
import os

try:
    from PIL import Image, ImageDraw
except ImportError:
    raise SystemExit("Pillow is needed:  pip install Pillow")

SIZE = 448
SUPERSAMPLE = 4
PAPER = 255
INK = 20

# The three visible faces of the cube: top, left and right, in screen order.
TOP = ((224, 54), (382, 142), (224, 230), (66, 142))
LEFT = ((66, 142), (224, 230), (224, 406), (66, 318))
RIGHT = ((382, 142), (382, 318), (224, 406), (224, 230))

# A scrambled face, one tone of grey per sticker. The top is the lightest and
# the right the darkest, so the three faces read as a solid and not as a flat
# drawing.
FACES = (
    (TOP, (255, 235, 200, 165, 125), (0, 2, 4, 3, 1, 2, 4, 0, 1)),
    (LEFT, (225, 190, 155, 120, 90), (2, 4, 1, 0, 3, 2, 1, 4, 0)),
    (RIGHT, (170, 140, 110, 80, 50), (4, 1, 3, 2, 4, 0, 3, 1, 2)),
)

GAP = 0.055


def face_point(face, u, v):
    p00, p10, p11, p01 = face
    top = (p00[0] + (p10[0] - p00[0]) * u, p00[1] + (p10[1] - p00[1]) * u)
    bottom = (p01[0] + (p11[0] - p01[0]) * u, p01[1] + (p11[1] - p01[1]) * u)
    return top[0] + (bottom[0] - top[0]) * v, top[1] + (bottom[1] - top[1]) * v


def draw(size):
    unit = size * SUPERSAMPLE
    scale = unit / 448.0
    image = Image.new("L", (unit, unit), PAPER)
    pen = ImageDraw.Draw(image)

    def at(point):
        return point[0] * scale, point[1] * scale

    silhouette = ((224, 54), (382, 142), (382, 318), (224, 406), (66, 318), (66, 142))
    pen.polygon([at(p) for p in silhouette], fill=INK)

    for face, tones, order in FACES:
        for row in range(3):
            for col in range(3):
                u0 = (col + GAP) / 3.0
                u1 = (col + 1 - GAP) / 3.0
                v0 = (row + GAP) / 3.0
                v1 = (row + 1 - GAP) / 3.0
                corners = [
                    at(face_point(face, u0, v0)),
                    at(face_point(face, u1, v0)),
                    at(face_point(face, u1, v1)),
                    at(face_point(face, u0, v1)),
                ]
                pen.polygon(corners, fill=tones[order[row * 3 + col]])

    return image.resize((size, size), Image.LANCZOS)


def main():
    parser = argparse.ArgumentParser(description="The icon master of the Rubik app")
    parser.add_argument("--out", default="apps/rubik/res/icon-source.png")
    args = parser.parse_args()
    os.makedirs(os.path.dirname(args.out), exist_ok=True)
    icon = draw(SIZE)
    icon.save(args.out)
    print("%s: %d x %d, %d bytes" % (args.out, icon.width, icon.height, os.path.getsize(args.out)))


if __name__ == "__main__":
    main()
