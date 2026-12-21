#!/usr/bin/env python3
# =============================================================================
#  lunokOS :: tools/tamagotchi_card.py
# =============================================================================
#  Copies the seven Tamagotchi tile packs to the card, where the app looks for
#  them when the image does not carry `res/tiles` (the T5S3 image does not,
#  `custom_apps_without = tamagotchi:res/tiles`, docs/70): they live at
#  `/sd/data/tamagotchi/<variant>.tpk`.
#
#  `tools/make_tamagotchi_tiles.py` cuts the packs into
#  `apps/tamagotchi/res/tiles/`; this tool only copies them, so it needs
#  neither Pillow nor the source atlases. The default destination is the
#  emulator's card (`emulator/sd/data/tamagotchi/`), and the card of the board
#  is filled from there, like the Dungeon o'clock packs
#  (`tools/dungeon_new_tiles.py`).
#
#  Usage:
#     python3 tools/tamagotchi_card.py
#     python3 tools/tamagotchi_card.py --out /media/card/data/tamagotchi
# =============================================================================

import argparse
import os
import shutil
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SOURCE = os.path.join(ROOT, "apps", "tamagotchi", "res", "tiles")
OUT = os.path.join(ROOT, "emulator", "sd", "data", "tamagotchi")


def shown(path):
    """The path relative to the repository when it is inside it, the path itself otherwise."""
    return os.path.relpath(path, ROOT) if os.path.abspath(path).startswith(ROOT + os.sep) else path


def main():
    parser = argparse.ArgumentParser(description="Copy the Tamagotchi tile packs to the card")
    parser.add_argument("--from", dest="source", default=SOURCE,
                        help="folder with the seven .tpk packs")
    parser.add_argument("--out", dest="out", default=OUT,
                        help="folder of the card, /sd/data/tamagotchi")
    args = parser.parse_args()

    if not os.path.isdir(args.source):
        sys.exit("there is no %s: run tools/make_tamagotchi_tiles.py first" % shown(args.source))
    packs = sorted(name for name in os.listdir(args.source) if name.endswith(".tpk"))
    if not packs:
        sys.exit("there is no .tpk in %s: run tools/make_tamagotchi_tiles.py first" % shown(args.source))
    os.makedirs(args.out, exist_ok=True)
    total = 0
    for name in packs:
        target = os.path.join(args.out, name)
        shutil.copy2(os.path.join(args.source, name), target)
        size = os.path.getsize(target)
        total += size
        print("%s: %d bytes" % (shown(target), size))
    print("%d packs in %s, %d bytes" % (len(packs), shown(args.out), total))


if __name__ == "__main__":
    main()
