#!/usr/bin/env python3
# =============================================================================
#  lunokOS :: tools/make_tamagotchi_marks.py
# =============================================================================
#  The six marks of the action buttons of apps/tamagotchi, taken from Font
#  Awesome Free 5.15.4 Solid and written into a small TrueType face. The app
#  loads it on the buttons, the way Life does with its own mark, so the four
#  actions and the two sleep/egg keys are the same face and not words.
#
#  Usage:
#     python3 tools/make_tamagotchi_marks.py
#
#  Needs fontTools and Pillow (the same as tools/make_keys.py).
# =============================================================================

import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
sys.path.insert(0, HERE)

import make_keys

OUT = os.path.join(ROOT, "apps", "tamagotchi", "res", "icons.ttf")
FAMILY = "lunokOS tamagotchi"
# The outline reader draws a glyph into a 64 px box; at body five the widest mark is
# 57 px and fits, while the line of a button is still eleven pixels per step. The
# drop puts the art in the middle of the button, as the refresh mark of Energy does.
DROP = 60

SOURCES = (
    os.path.join(HERE, "fontawesome", "fa-solid-900.ttf"),
    "/usr/share/fonts/truetype/fontawesome/fa-solid-900.ttf",
    "/home/sharek/mnt/node0_bak/node0/public/external/fontawesome-free-5.15.4-web/webfonts/fa-solid-900.ttf",
    "/home/jrubio/code/TebimaDevices/asset/fontawesome-free-7.2.0-desktop/otfs/Font Awesome 7 Free-Solid-900.otf",
)

MARKS = [
    ("apple-alt", "apple-alt", 0x01, 0xF5D1),
    ("tint", "tint", 0x02, 0xF043),
    ("baseball-ball", "baseball-ball", 0x03, 0xF433),
    ("hand-holding-heart", "hand-holding-heart", 0x04, 0xF4BE),
    ("bath", "bath", 0x05, 0xF2CD),
    ("broom", "broom", 0x06, 0xF51A),
    ("toilet", "toilet", 0x07, 0xF7E8),
    ("pills", "pills", 0x08, 0xF484),
    ("graduation-cap", "graduation-cap", 0x09, 0xF19D),
    ("gamepad", "gamepad", 0x0B, 0xF11B),
    ("moon", "moon", 0x0C, 0xF186),
    ("sun", "sun", 0x0E, 0xF185),
    ("egg", "egg", 0x0F, 0xF7FB),
]


def find_source():
    for path in SOURCES:
        if os.path.exists(path):
            return path
    raise SystemExit("Font Awesome Free 5 is not here: install fonts-font-awesome or put fa-solid-900.ttf in tools/fontawesome")


def main():
    source = find_source()
    make_keys.build(source, OUT, MARKS, FAMILY, DROP)
    print("%s: %d glyphs, %d bytes" % (os.path.relpath(OUT, ROOT), len(MARKS) + 1, os.path.getsize(OUT)))


if __name__ == "__main__":
    main()
