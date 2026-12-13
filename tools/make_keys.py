#!/usr/bin/env python3
"""The marks an app draws as a face this system can load, taken out of FontAwesome.

The app of PaperOS carried `keys.pof`, a face of its own folder with the marks of the **FontAwesome family** —the same
family as the icons of that system—: play (U+F04B), pause (U+F04C), stop (U+F04D), the eye that opens the week (U+F06E)
and the arrow back (U+F060). The
`pof` was not drawn by hand: `tools/fontgen.py` of that project rasterised those characters of
`FontAwesome.otf` into a one bit a pixel table (README, 27/10, second part).

This system reads a lunok face, a BDF, a PCF or a TrueType, so the port of the app drew **words** where the original
drew marks. The path taken here is therefore the original's: the **same characters of the same font**, whose outlines
are taken out of `FontAwesome.otf` and written into a TrueType of five glyphs and nothing else. Nothing is drawn by
this file —it carries no shape of its own—, so the day the marks want another weight it is another font file and not
a table of coordinates to fix.

    python3 tools/make_keys.py --out apps/timeclock/res/keys.ttf

**And any other face of marks, with `--marks`** (0.189.46): the game of life draws the mark of a new game and not the
word, and it is the same road —the glyph of the clipart, rasterised by the face and not drawn by this file— with one
mark instead of five:

    python3 tools/make_keys.py --marks repeat=0x01 --family "lunokOS marks" --out apps/life/res/marks.ttf

**And `--drop` when the mark has to sit in the middle of a button** (0.190.160): the line that a page centres a text against
is `face.height * scale`, which for these faces is eleven pixels a step, while the glyphs are drawn at nine
(`font::kOutlineBody`) — so every mark of these comes out two pixels per step of the body **above** the middle of its
box. A shift of the drawing downwards, in units of the font, puts it back in the middle without touching the reader or the kernel:

    python3 tools/make_keys.py --marks refresh=0x01 --drop 350 --out apps/energy/res/keys.ttf

The number depends on the body with which the app draws the mark (here a body of four), and that is why it is written in the command and not
hidden in the file.
"""

import argparse
import os

from fontTools.fontBuilder import FontBuilder
from fontTools.pens.cu2quPen import Cu2QuPen
from fontTools.pens.ttGlyphPen import TTGlyphPen
from fontTools.ttLib.tables._g_l_y_f import GlyphCoordinates
from fontTools.ttLib import TTFont

# **Where the marks live, and why not where the original had them**: a text of this system is one byte a character, so a
# codepoint of the private use area (U+F04B, which is what `keys.pof` of PaperOS used) cannot be written in a Lua string.
# The five marks are mapped to the first control codes —`\1`, `\2`, `\3`, `\4`— which no page ever types and which a
# face can carry: the app writes `string.char(1)` and the face draws the triangle (docs/30).
#
# Each one names the glyph of FontAwesome it is, the code the face answers to, and the codepoint of the original (kept
# so the correspondence with `keys.pof` can be read and checked).
GLYPHS = [
    ("play", "play", 0x01, 0xF04B),
    ("pause", "pause", 0x02, 0xF04C),
    ("stop", "stop", 0x03, 0xF04D),
    ("eye", "eye_open", 0x04, 0xF06E),
    ("back", "arrow_left", 0x05, 0xF060),
]

DEFAULT_SOURCE = "/usr/share/fonts-font-awesome/fonts/FontAwesome.otf"
DEFAULT_FAMILY = "lunokOS keys"
MAX_ERROR = 1.0    # font units; the shapes are read at some 40 px and this is under a tenth of a pixel there


def build(source, out_path, marks=GLYPHS, family=DEFAULT_FAMILY, drop=0):
    if not os.path.exists(source):
        raise SystemExit("%s is not here: apt install fonts-font-awesome" % source)
    src = TTFont(source)
    upem = src["head"].unitsPerEm
    glyph_set = src.getGlyphSet()
    hmtx = src["hmtx"]

    order = [".notdef"] + [name for name, _, _, _ in marks]
    glyphs = {}
    metrics = {}
    cmap = {}

    # A face of five marks needs a `.notdef` because every font has one; it draws nothing and takes half an em.
    glyphs[".notdef"] = TTGlyphPen(None).glyph()
    metrics[".notdef"] = (upem // 2, 0)

    for name, source_name, code, _codepoint in marks:
        if source_name not in glyph_set:
            raise SystemExit("%s has no glyph %s" % (source, source_name))
        # The outlines of the original are cubic (a CFF), and a TrueType of this system reads quadratic curves: the pen
        # in the middle turns one into the other with an error under a tenth of a pixel at the size the app draws them.
        pen = TTGlyphPen(glyph_set)
        glyph_set[source_name].draw(Cu2QuPen(pen, MAX_ERROR, reverse_direction=True))
        glyph = pen.glyph()
        if drop:
            # **The drawing goes down and its box with it**: the box is what the reader puts the ink against, so
            # moving the points and leaving the old box would be moving the ink and saying it has not moved (docs/30).
            glyph.coordinates = GlyphCoordinates([(x, y - drop) for x, y in glyph.coordinates])
            xs = [x for x, _y in glyph.coordinates]
            ys = [y for _x, y in glyph.coordinates]
            glyph.xMin, glyph.yMin, glyph.xMax, glyph.yMax = min(xs), min(ys), max(xs), max(ys)
        glyphs[name] = glyph
        metrics[name] = hmtx[source_name]
        cmap[code] = name

    builder = FontBuilder(upem, isTTF=True)
    builder.setupGlyphOrder(order)
    builder.setupCharacterMap(cmap)
    builder.setupGlyf(glyphs)
    builder.setupHorizontalMetrics(metrics)
    builder.setupHorizontalHeader(ascent=src["hhea"].ascent, descent=src["hhea"].descent)
    builder.setupNameTable({
        "familyName": family,
        "styleName": "Regular",
        "uniqueFontIdentifier": "%s Regular 1.0" % family,
        "fullName": "%s Regular" % family,
        "psName": "%s-Regular" % family.replace(" ", ""),
    })
    builder.setupOS2(sTypoAscender=src["hhea"].ascent, sTypoDescender=src["hhea"].descent)
    builder.setupPost()
    builder.setupMaxp()
    builder.save(out_path)
    # **The file is read back, because what this tool promises is the file and not the object it built**: a code with
    # no glyph, or a glyph with no width, is a key that draws nothing on the glass, and both are mistakes the writer
    # above can make without saying a word about them.
    check(out_path, marks)
    return out_path


def check(path, marks=GLYPHS):
    made = TTFont(path)
    cmap = made.getBestCmap()
    for name, _source, code, codepoint in marks:
        glyph = cmap.get(code)
        if glyph is None:
            raise SystemExit("%s: the code %d has no glyph (the U+%04X of the original)" % (path, code, codepoint))
        advance, _left = made["hmtx"][glyph]
        contours = getattr(made["glyf"][glyph], "numberOfContours", 0)
        if advance <= 0 or contours <= 0:
            raise SystemExit("%s: %s is empty or has no width" % (path, name))
        print("  %d %-5s glyph %-10s %4d units wide, %d contour(s), from U+%04X"
              % (code, name, glyph, advance, contours, codepoint))


def parse_marks(text):
    """`glyph=code` pairs, the code in hex or in decimal, in the order they are written."""
    marks = []
    for piece in text.split(","):
        piece = piece.strip()
        if not piece:
            continue
        name, _, code = piece.partition("=")
        if not name or not code:
            raise SystemExit("a mark is glyph=code, and %r is not" % piece)
        code = int(code, 0)
        if code < 1 or code > 0x1F:
            raise SystemExit("%s: %d is not one of the codes below space (docs/30)" % (name, code))
        marks.append((name, name, code, code))
    if not marks:
        raise SystemExit("--marks was written and it names no mark")
    return marks


def main():
    parser = argparse.ArgumentParser(description="The marks of an app, taken from FontAwesome.")
    parser.add_argument("--source", default=DEFAULT_SOURCE, help="the font the marks of the original come from")
    parser.add_argument("--out", default="apps/timeclock/res/keys.ttf")
    parser.add_argument("--family", default=DEFAULT_FAMILY, help="the name of the face the file carries")
    parser.add_argument("--drop", type=int, default=0,
                        help="how far down the outlines go, in font units, to put the mark in the middle of a line")
    parser.add_argument("--marks", default=None,
                        help="glyph=code pairs of this face (`repeat=0x01`); without it, the five of the time clock")
    args = parser.parse_args()
    marks = GLYPHS if args.marks is None else parse_marks(args.marks)
    made = build(args.source, args.out, marks, args.family, args.drop)
    print("%s: %d glyphs, %d bytes" % (made, len(marks) + 1, os.path.getsize(made)))


if __name__ == "__main__":
    main()
