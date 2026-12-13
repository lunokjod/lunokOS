#!/usr/bin/env python3
"""The icon of the Paint app: the paint can with the silhouette in ink and the face in light grey.

The owner asked for it after a pile of tries he did not like (*«the icon is horrible»*, *«what you draw is a rake
for cat shit»*, *«the paint stains look like lumpy shit»*). When I showed him five cliparts of Font Awesome —the
same marks that the card of the system carries— he chose the opposite of a clipart, and he said it in so many words:
**«none of these: the can I have drawn, but polished»**, and the finish he wants is the one of those cliparts: **dark silhouette and light face**,
so a thick ink outline and the drawing in the light grey inside.

That is why this can has neither half tones nor shines: **the outline is the silhouette** —thick, like the one of a mark of the card—, the
face of the can is the light grey, and **what is paint is pure ink**: the rim, three drips hanging outside, the paint inside and
the stain on the floor. The drawing is the one of a real can, which I looked at in three cliparts and in a photo: elliptical rim, a cylinder body in
perspective that narrows towards the bottom, the rib of the bottom, **the label in the middle** (*«a label in the middle of the can....»*), the wire
handle with its two ears, and **the stains on the floor stuck together and oval by the perspective** (*«the stains more exaggerated and
touching each other forming shapes»*).

    python3 tools/make_paint_icon.py            # el mestre de 448 a `apps/paint/res/icon-source.png`
    python3 tools/make_icon.py --png apps/paint/res/icon-source.png \\
                               --out apps/paint/res/icon.png

Needs Pillow, like every tool of the icons here.
"""

import argparse
import math

from PIL import Image, ImageDraw

INK = 31
DARK = 59
MID = 87
LIGHT = 156
PAPER = 255

SUPERSAMPLE = 4

# **The outline is the silhouette** and that is why it is thick: four per cent of the frame, which is what the marks of the card have
# (and not the two and a half of the line icons) — he asked for it like that: *«dark silhouette and light face»*.
EDGE = 40

# **The can, in hundredths of the frame.**
CAN_TOP = 30
CAN_BOTTOM = 83
CAN_HW = 27
CAN_FOOT_HW = 24
RIM_RY = 8.0
BAIL_HW = 28
BAIL_RY = 24       # how high it goes above the ears

# **The drips** (offset, length, width): five drops of very different lengths hanging from the rim —the two longest
# go down to the label and cover it, which is what makes it look as if the paint has really run (the owner: *«more drops of paint and
# longer, some covering the label»*).
DRIPS = ((-16.0, 34.0, 5.4), (-6.0, 22.0, 6.2), (4.0, 41.0, 7.4), (13.0, 30.0, 6.0), (19.0, 16.0, 5.0))

# **The stains on the floor, oval and stuck together** (the owner: *«the stains more exaggerated and that they touch forming shapes»*, and then
# *«not so exaggerated... and the paint goes ON THE FLOOR, UNDER THE CAN»*): a floor seen at an angle turns every stain into an ellipse —wide and
# flat—, and the ellipses touch and melt into a single stain. They are drawn **twice**: first all of them with the radius grown in
# ink and on top the real ones in the dark tone, so the ink edge only comes out outside the whole (0.192.54). **And they go
# behind the can**: the paint is on the floor and the can sits on it, not a heap of paint in front of the bottom.
# (dx, dy, rx, ry) in hundredths of the frame, counted from the centre of the bottom of the can.
STAINS = ((-27.0, 1.5, 11.0, 4.2), (4.0, 3.0, 12.0, 4.4), (23.0, 1.0, 9.0, 3.6))


def draw(size):
    unit = size * SUPERSAMPLE
    image = Image.new("L", (unit, unit), PAPER)
    pen = ImageDraw.Draw(image)

    edge = max(3, unit * EDGE // 1000)
    scale = unit / 100.0
    cx = unit / 2.0

    def R(v):
        return v * scale

    top, bottom = R(CAN_TOP), R(CAN_BOTTOM)
    hw, foot, rim = R(CAN_HW), R(CAN_FOOT_HW), R(RIM_RY)

    # **The stain on the floor, under the can**: the ellipses overlap and their union gets one ink edge, and it is drawn **before the body** because
    # the can sits on it and the paint comes out of its sides — not in front of the bottom, which is what looked like a pile of mud
    # (the owner: *«the paint goes ON THE FLOOR, UNDER THE CAN»*, 0.192.54).
    for grow in (edge, 0):
        for where, down, rx, ry in STAINS:
            x, y = cx + R(where), bottom + R(down)
            pen.ellipse([x - R(rx) - grow, y - R(ry) - grow, x + R(rx) + grow, y + R(ry) + grow],
                        fill=INK if grow else DARK)

    # **The wire handle**, behind the can and **high** (the owner: *«the bigger and taller handle, it sticks out very little»*): a thick arc like
    # all the rest of the ink, because in this finish there are no thin lines — everything seen is silhouette.
    pen.arc([cx - R(BAIL_HW), top - R(BAIL_RY), cx + R(BAIL_HW), top + R(BAIL_RY)], 180, 360, fill=INK,
            width=int(R(5.2)))

    # **El cos**: a cylinder in perspective —narrower at the foot, which is what a 3/4 view does— closed in one path so the outline
    # is one line and not four that meet in the corners. The face is the light grey of the cliparts and there is no shading: in this
    # style the volume is the thick outline (the owner: *«dark silhouette and light face»*).
    body = [(cx - hw, top), (cx + hw, top), (cx + foot, bottom)]
    for step in range(1, 13):
        a = math.radians(180 * step / 12)
        body.append((cx + foot * math.cos(a), bottom + R(4.5) * math.sin(a)))
    silhouette = Image.new("L", (unit, unit), 0)
    ImageDraw.Draw(silhouette).polygon(body, fill=255)
    image.paste(LIGHT, (0, 0), silhouette)
    # **And the path is closed**: without the last point back to the start the left side of the can had no ink at all and the pot
    # looked cut open on that side (vist a la icona de 448, 0.192.54).
    pen.line(body + [body[0]], fill=INK, width=edge, joint="curve")
    # the rib near the foot, which is what a paint can has and a plain bucket does not
    pen.arc([cx - foot - R(1), bottom - R(11), cx + foot + R(1), bottom - R(2)], 25, 155, fill=INK,
            width=max(3, unit // 180))

    # **L'etiqueta del pot** (l'amo: *«una etiqueta al mig el pot....»*): a paper band across the body with an ink outline, and its
    # top and bottom edges are arcs because the body is a cylinder —a straight rectangle would be a sticker on a flat thing—. It is what
    # makes the can read as a paint can from a shop and not as any old bucket.
    label_top, label_bottom, label_hw = R(52.0), R(71.0), R(19.0)
    # **The two edges are the same curve and downwards** (the same radius as the bottom of the can, or the label is not of the same cylinder): the body is a cylinder seen a little from above, so the top edge of a band
    # around it bows **down** in the middle exactly like the bottom one does —the first version arched the top the other way and the
    # label came out like a barrel (l'amo: *«l'etiqueta te malament la perspectiva»*, 0.192.54)—.
    lid = []
    for step in range(0, 7):
        a = math.pi * step / 6
        lid.append((cx - label_hw + 2 * label_hw * step / 6, label_top + R(3.6) * math.sin(a)))
    for step in range(6, -1, -1):
        a = math.pi * step / 6
        edge = -R(0.8) if step in (0, 6) else 0.0   # the can narrows downwards, and the label follows it
        lid.append((cx - label_hw + 2 * label_hw * step / 6 + (edge if step == 0 else -edge), label_bottom + R(3.6) * math.sin(a)))
    pen.polygon(lid, fill=PAPER, outline=INK, width=max(3, unit // 150))

    # **The rim**: the livery in ink, the inner wall in the light grey and **the paint in ink in the middle**, with the thickness of each
    # ring chosen so that the three things are read at ninety-four pixels: the lip, the wall and the liquid.
    pen.ellipse([cx - hw, top - rim, cx + hw, top + rim], fill=INK)
    pen.ellipse([cx - hw + R(4.4), top - rim + R(4.2), cx + hw - R(4.4), top + rim - R(4.2)], fill=DARK)
    # and a thin shine on the paint, which is what makes it liquid
    pen.arc([cx - R(14), top - R(6.4), cx + R(2), top + R(1.6)], 200, 330, fill=LIGHT,
            width=max(3, unit // 260))

    # **The drips**: they come out of the front lip and go down the body, with the round head. They begin where the paint inside ends, so
    # they are read as the same paint that has come out, and not as two pieces stuck on the rim (0.192.54).
    lip = top + R(RIM_RY) * 0.78
    for where, length, wide in DRIPS:
        x = cx + R(where)
        pen.rounded_rectangle([x - R(wide) / 2, lip - R(2), x + R(wide) / 2, top + R(length)], radius=R(wide) / 2,
                              fill=INK)

    # **The two ears of the handle**, where the wire goes into the can, drawn after the handle so that they cover it.
    for x in (cx - hw + R(1.0), cx + hw - R(1.0)):
        pen.ellipse([x - R(3.4), top - R(2.6), x + R(3.4), top + R(2.6)], fill=INK)

    # **It is cropped and centred again**: the drawing is cropped to its own ink and put in the middle of the box with the same air
    # on every side, which is what makes it sit like the icons of the other apps (docs/45, docs/92).
    box = Image.eval(image, lambda v: 255 - v).getbbox()
    if box is None:
        return image.resize((size, size), Image.LANCZOS)
    art = image.crop(box)
    room = size * 92 // 100
    fit = room / max(art.size[0], art.size[1], 1)
    art = art.resize((max(1, int(art.size[0] * fit)), max(1, int(art.size[1] * fit))), Image.LANCZOS)
    out = Image.new("L", (size, size), PAPER)
    out.paste(art, ((size - art.size[0]) // 2, (size - art.size[1]) // 2))
    return out


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--size", type=int, default=448, help="el costat del mestre, en píxels")
    ap.add_argument("--out", default="apps/paint/res/icon-source.png")
    args = ap.parse_args()
    draw(args.size).save(args.out)
    print("%s: %d x %d" % (args.out, args.size, args.size))


if __name__ == "__main__":
    main()
