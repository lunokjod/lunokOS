#!/usr/bin/env python3
"""Assembles what the Android APK ships as assets: the disk (littlefs) and the card (SD).

It is the same rule as `tools/make_disk.py`, because the app mounts these two trees as its disk
and its card: the contents of `data/` at the root of the disk —`res/` with the splash packed into
the `.e4` planes of the glass, `epub/`—, an empty `data/` for the apps to write, every app of
`apps/` without the leavings that never reach a disk (`shots`, `shoots`, `source`, `sources`,
`decks`), and the Card Kingdom decks on the card — without their own `source/` and prompts.

The APK has no symbolic links and its assets are read-only, so here everything is a copy: the
first run of the app copies these two trees into its own storage (docs/85).
"""
import os
import shutil
import subprocess
import sys

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))
OUT = os.path.join(ROOT, "build", "android", "assets")
SYSTEM = os.path.join(ROOT, "data")

LEAVINGS = ("shots", "shoots", "source", "sources", "decks")
DECK_LEAVINGS = ("source", "prompt", "prompts.md", "image-prompt.md")
DECKS = os.path.join(ROOT, "apps", "card_kingdom", "res", "decks")
E4PACK = os.path.join(ROOT, "tools", "e4pack.py")


def ignore_leavings(_folder, names):
    return {name for name in names if name in LEAVINGS}


def copy_apps(target):
    apps = os.path.join(ROOT, "apps")
    for app in sorted(os.listdir(apps)):
        source = os.path.join(apps, app)
        if not os.path.isdir(source) or app.startswith("."):
            continue
        shutil.copytree(source, os.path.join(target, app), ignore=ignore_leavings)


def copy_decks(target):
    if not os.path.isdir(DECKS):
        return
    for deck in sorted(os.listdir(DECKS)):
        source = os.path.join(DECKS, deck)
        if not os.path.isdir(source):
            continue
        shutil.copytree(source, os.path.join(target, deck),
                        ignore=shutil.ignore_patterns(*DECK_LEAVINGS))


def pack_the_splash(folder):
    """The `.bmp` of the splash into the plane of the glass, as `make_disk.py` does: the system
    reads a `.e4` with no arithmetic and the drawing stays out of the bundle."""
    if not os.path.isdir(folder):
        return
    for name in sorted(os.listdir(folder)):
        if not name.lower().endswith(".bmp"):
            continue
        source = os.path.join(folder, name)
        target = os.path.join(folder, name[:-4] + ".e4")
        result = subprocess.run([sys.executable, E4PACK, "--page", "540x960", source, target],
                                capture_output=True, text=True)
        if result.returncode != 0 or not os.path.isfile(target):
            why = (result.stderr or result.stdout).strip().splitlines()
            print("android assets: %s stays as it is: %s" % (name, why[-1] if why else "the tool said nothing"))
            continue
        os.remove(source)


def main():
    if os.path.isdir(OUT):
        shutil.rmtree(OUT)
    disk = os.path.join(OUT, "disk")
    os.makedirs(disk)
    # **The contents of `data/` go to the root of the disk**, as `make_disk.py` puts them: `res/`,
    # `epub/`... The `data/` of the repository is the state the runs wrote, and the disk gets an
    # empty one for the apps (docs/70, docs/85).
    for name in sorted(os.listdir(SYSTEM)):
        if name in ("apps", "data"):
            continue
        source = os.path.join(SYSTEM, name)
        target = os.path.join(disk, name)
        if os.path.isdir(source):
            shutil.copytree(source, target)
        else:
            shutil.copy2(source, target)
    os.makedirs(os.path.join(disk, "data"))
    pack_the_splash(os.path.join(disk, "res", "splash"))
    copy_apps(os.path.join(disk, "apps"))
    copy_decks(os.path.join(OUT, "card", "decks"))
    total = 0
    files = 0
    for folder, _dirs, names in os.walk(OUT):
        for name in names:
            files += 1
            total += os.path.getsize(os.path.join(folder, name))
    print("android assets: %d files, %d KiB" % (files, total // 1024))


if __name__ == "__main__":
    main()
