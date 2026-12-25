#!/usr/bin/env python3
# =============================================================================
#  lunokOS :: tools/dungeon_room_shot.py
# =============================================================================
#  Whole rooms of Dungeon o'Clock as PNG pictures, at real size.
#
#  The emulator runs the app in probe mode with `shot`: the app builds the room as it does when the knight
#  enters it — floor, rugs, walls, props, objects, the people and the hearts — and prints the list of sprites
#  in the order the page paints them, with the world point of each anchor. This tool paints that list with
#  the tiles of the packs (emulator/sd/data/dungeon_o_clock) on a white sheet, one pixel to one pixel, so the
#  picture is the room the game draws even when the room is wider than the glass. The shared trees pack wins
#  over the zone pack for a tree, as it does in `tile_anchors.lua`.
#
#  Usage:
#     tools/dungeon_room_shot.py --list
#     tools/dungeon_room_shot.py --room clearing
#     tools/dungeon_room_shot.py --room kings_hall --seed 7
#     tools/dungeon_room_shot.py --room farm --variations 4
#     tools/dungeon_room_shot.py --room old_library --seed 7 --under 0
#     tools/dungeon_room_shot.py --all --seed 7
#
#  Needs Pillow, the emulator built (`pio run -e emulator`) and the packs on the emulator card.
#
#  A room of a seed takes two passes of the emulator — one for the plan that says which number the room has, one
#  for the room — and three seconds in all; `--all` takes one pass per room. Each pass ends when the app does:
#  `shot end` or a `lua:` line that says it died, because the emulator never leaves the prompt on its own after an
#  error under `--no-delay`.
# =============================================================================

import argparse
import os
import re
import shutil
import signal
import subprocess
import sys
import tempfile
import threading
import time

from PIL import Image, ImageDraw

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import dungeon_new_tiles as fresh
import make_dungeon_o_clock_tiles as tiles

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
APP = os.path.join(ROOT, "apps", "dungeon_o_clock")
PROGRAM = os.path.join(ROOT, ".pio", "build", "emulator", "program")
DISK = os.path.join(ROOT, "build", "disk", "emulator")
CARD = os.path.join(ROOT, "emulator", "sd")
PACKS = os.path.join(CARD, "data", "dungeon_o_clock")
OUT = os.path.join(ROOT, "build", "rooms")
# One pass of the emulator is some seconds: the minute and more is only for a run that is truly stuck.
TIMEOUT = 120
GOODBYE = 3
# Terce, the daytime hour the probe starts in when the clock is fixed.
NOW_EPOCH = 1767229920
MARGIN = 12


def unpack_box(v):
    h = v % 1024
    v //= 1024
    w = v % 1024
    v //= 1024
    ay = v % 1024 - 512
    v //= 1024
    return w, h, v - 512, ay


class Anchors:
    """The boxes and the pack of every sprite, read from the packs as the app reads them: the box of a sprite is
    the entry of its `TPK2` version 2 pack."""

    def __init__(self, season="aestas"):
        self.season = season
        self.packs = {zone: zone + ".tpk" for zone in fresh.ZONE_ORDER + (fresh.ARCH_PACK, fresh.BENCH_PACK)}
        self.creatures = tiles.read_pack(os.path.join(PACKS, "creatures.tpk"))[2]
        self.items = tiles.read_pack(os.path.join(PACKS, "items.tpk"))[2]
        self.trees = {}
        trees_path = os.path.join(PACKS, "trees.tpk")
        if os.path.exists(trees_path):
            self.trees = tiles.read_pack(trees_path)[2]
        # **The four oaks of the seasons pack**: a room asks the oak by its bare name and the app puts the season
        # of the run on it (`tile_anchors.locate`), so the picture takes the row of the season asked here.
        self.seasons = {}
        seasons_path = os.path.join(PACKS, fresh.SEASON_PACK + ".tpk")
        if os.path.exists(seasons_path):
            self.seasons = tiles.read_pack(seasons_path)[2]
        self.arches = {}
        arches_path = os.path.join(PACKS, fresh.ARCH_PACK + ".tpk")
        if os.path.exists(arches_path):
            self.arches = tiles.read_pack(arches_path)[2]
        self.benches = {}
        benches_path = os.path.join(PACKS, fresh.BENCH_PACK + ".tpk")
        if os.path.exists(benches_path):
            self.benches = tiles.read_pack(benches_path)[2]
        self.bushes = {}
        bushes_path = os.path.join(PACKS, fresh.BUSH_PACK + ".tpk")
        if os.path.exists(bushes_path):
            self.bushes = tiles.read_pack(bushes_path)[2]
        self.zone_boxes = {}
        for zone, pack in self.packs.items():
            self.zone_boxes[zone] = tiles.read_pack(os.path.join(PACKS, pack))[2]

    def locate(self, zone, name):
        """The pack, the box and the name of the sprite a room asks for."""
        if name in self.creatures:
            return "creatures.tpk", self.creatures[name], name
        if name in self.items:
            return "items.tpk", self.items[name], name
        season_name = "%s_%s" % (name, self.season)
        if season_name in self.seasons:
            return fresh.SEASON_PACK + ".tpk", self.seasons[season_name], season_name
        if name in self.trees:
            return "trees.tpk", self.trees[name], name
        if name in self.bushes:
            return fresh.BUSH_PACK + ".tpk", self.bushes[name], name
        if name in self.benches and name not in self.zone_boxes.get(zone, {}):
            return fresh.BENCH_PACK + ".tpk", self.benches[name], name
        if name in self.arches and name not in self.zone_boxes.get(zone, {}):
            return fresh.ARCH_PACK + ".tpk", self.arches[name], name
        if name not in self.zone_boxes.get(zone, {}):
            raise SystemExit("no box for %s in the zone %s" % (name, zone))
        return self.packs.get(zone, zone + ".tpk"), self.zone_boxes[zone][name], name


def load_pack(pack):
    return tiles.read_pack(os.path.join(PACKS, pack))


def render(ops, zone, out_path, season="aestas"):
    anchors = Anchors(season)
    packs, sprites = {}, {}

    def sprite(pack, name, with_box=True):
        if pack not in packs:
            packs[pack] = load_pack(pack)
        data, entries, _boxes = packs[pack]
        if name not in entries:
            raise SystemExit("the pack %s has no %s" % (pack, name))
        key = (pack, name)
        if key not in sprites:
            frame = tiles.sprite_image(data, entries, name)
            sprites[key] = (frame.convert("L"), frame.getchannel("A"))
        return sprites[key]

    placed = []
    for op in ops:
        if op[0] == "pic":
            _, ax, ay, name = op
            pack, box, sprite_name = anchors.locate(zone, name)
            lum, mask = sprite(pack, sprite_name)
            placed.append(("pic", ax - box[2], ay - box[3], lum, mask))
        else:
            _, px, py = op
            placed.append(("heart", px, py))
    if not placed:
        raise SystemExit("the room has no sprites to paint")
    left = min(it[1] if it[0] == "pic" else it[1] - 22 for it in placed)
    top = min(it[2] if it[0] == "pic" else it[2] - 22 for it in placed)
    right = max((it[1] + it[3].width) if it[0] == "pic" else it[1] + 22 for it in placed)
    bottom = max((it[2] + it[3].height) if it[0] == "pic" else it[2] + 22 for it in placed)
    page = Image.new("L", (right - left + 2 * MARGIN, bottom - top + 2 * MARGIN), 255)
    draw = ImageDraw.Draw(page)
    heart_pack = anchors.packs.get(zone, zone + ".tpk")
    heart = None
    for it in placed:
        if it[0] == "pic":
            _, x, y, lum, mask = it
            page.paste(lum, (x - left + MARGIN, y - top + MARGIN), mask)
        else:
            _, px, py = it
            cx, cy = px - left + MARGIN, py - top + MARGIN
            draw.ellipse([cx - 22, cy - 22, cx + 22, cy + 22], fill=255, outline=0, width=2)
            if heart is None:
                heart = sprite(heart_pack, "heart_full")
            page.paste(heart[0], (cx - 16, cy - 16), heart[1])
    page.save(out_path)
    return page.size


def mirror_app(src, dst):
    """The app's folder as a tree of links to the repository, like the disk of a build carries it."""
    os.makedirs(dst, exist_ok=True)
    for name in os.listdir(src):
        s, d = os.path.join(src, name), os.path.join(dst, name)
        if os.path.isdir(s):
            mirror_app(s, d)
        else:
            os.symlink(s, d)


def mirror_tree(src, dst, skip=()):
    os.makedirs(dst, exist_ok=True)
    for name in sorted(os.listdir(src)):
        if name in skip:
            continue
        s, d = os.path.join(src, name), os.path.join(dst, name)
        if os.path.isdir(s) and not os.path.islink(s):
            mirror_tree(s, d)
        else:
            os.symlink(s, d)


def prepare_card(work):
    """The card of the build as links, with a place of its own for what a run writes: the session, the logs, the
    configuration and the saves of the app, so nothing of the real card is touched."""
    card = os.path.join(work, "card")
    os.makedirs(os.path.join(card, "session"))
    os.makedirs(os.path.join(card, "logs"))
    shutil.copytree(os.path.join(CARD, "cfg"), os.path.join(card, "cfg"))
    mirror_tree(CARD, card, skip={"session", "logs", "cfg", "data"})
    data = os.path.join(card, "data")
    mirror_tree(os.path.join(CARD, "data"), data, skip={"dungeon_o_clock"})
    packs = os.path.join(data, "dungeon_o_clock")
    os.makedirs(packs)
    for name in os.listdir(PACKS):
        if name.endswith(".tpk"):
            os.symlink(os.path.join(PACKS, name), os.path.join(packs, name))
    return card


def prepare(work):
    flash = os.path.join(work, "flash")
    shutil.copytree(DISK, flash, symlinks=True)
    app = os.path.join(flash, "apps", "dungeon_o_clock")
    if os.path.isdir(app) and not os.path.islink(app):
        shutil.rmtree(app)
    elif os.path.lexists(app):
        os.remove(app)
    mirror_app(APP, app)
    shutil.rmtree(os.path.join(flash, "data", "dungeon_o_clock"), ignore_errors=True)
    session = os.path.join(flash, "session")
    shutil.rmtree(session, ignore_errors=True)
    os.makedirs(session)
    prepare_card(work)
    return flash


def fresh_run(work):
    """A run starts from nothing: a save left by the probe before is a room that would not change."""
    for path in (os.path.join(work, "state"), os.path.join(work, "flash", "session"),
                 os.path.join(work, "card", "session")):
        shutil.rmtree(path, ignore_errors=True)
        os.makedirs(path)
    saves = os.path.join(work, "card", "data", "dungeon_o_clock")
    for name in os.listdir(saves):
        if not name.endswith(".tpk"):
            os.remove(os.path.join(saves, name))


def run_pass(cmd):
    """One run of the emulator, and it ends when the app does.

    The app says `shot end` just before it leaves; a line that begins with `lua:` is the app dead and the shell
    sitting at its prompt, which never returns under `--no-delay` because the virtual clock does not advance:
    that is what the tool used to wait three minutes for. The whole group is killed at the end, because
    `xvfb-run` takes its Xvfb with it and a server left on :99 refuses the next run."""
    proc = subprocess.Popen(cmd, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True,
                            errors="replace", start_new_session=True)
    lines = []
    done = threading.Event()  # the output is over: the emulator has left
    over = threading.Event()  # the app has said its last word

    def read():
        for line in proc.stdout:
            lines.append(line)
            if line.startswith("lua:") or line.strip().endswith("[dungeon_o_clock] shot end"):
                over.set()
        done.set()

    threading.Thread(target=read, daemon=True).start()
    deadline = time.monotonic() + TIMEOUT
    while not done.is_set() and not over.is_set() and time.monotonic() < deadline:
        done.wait(0.25)
    if not done.is_set() and over.is_set():
        done.wait(GOODBYE)  # the app is gone on its own: let the emulator go with it
    if not done.is_set():
        try:
            os.killpg(proc.pid, signal.SIGKILL)
        except ProcessLookupError:
            pass
        done.wait(5)
    proc.wait()
    if proc.stdout is not None:
        proc.stdout.close()
    return "".join(lines)


def probe(work, seed, room, under=None):
    fresh_run(work)
    arg = "probe shot seed=%d" % seed
    if room is not None:
        arg += " room=%d" % room
    if under is not None:
        arg += " under=%d" % under
    # The boot asks the home page to the queue and the first turn starts it, closing the page in front: one command
    # first lets those turns happen so the app is the last page of the run.
    script = os.path.join(work, "script.txt")
    with open(script, "w") as handle:
        handle.write('cfg\nrun dungeon_o_clock "%s"\n' % arg)
    cmd = ["xvfb-run", "--server-num=99", "-s", "-screen 0 1600x1200x24", PROGRAM,
           "--board", "m5stack-paper", "--no-gui", "--no-delay", "--baud", "0",
           "--flash", os.path.join(work, "flash"), "--state", os.path.join(work, "state"),
           "--sd", os.path.join(work, "card"), "--now", str(NOW_EPOCH), "--script", script]
    text = run_pass(cmd)
    with open(os.path.join(work, "probe.log"), "w") as handle:
        handle.write(text)
    return text


def keep_log(work, out):
    shutil.copyfile(os.path.join(work, "probe.log"), os.path.join(out, "probe.log"))


def parse(text):
    rooms, ops, header = {}, [], None
    for raw in text.splitlines():
        line = raw.strip()
        at = line.find("[dungeon_o_clock] ")
        if at < 0:
            continue
        line = line[at + len("[dungeon_o_clock] "):]
        if line.startswith("arch room="):
            m = re.match(r"arch room=(\d+) zone=(\S+) tier=(\S+) role=(\S+) design=(\S+) gc=(\d+) gr=(\d+) w=(\d+) h=(\d+)", line)
            if m:
                rooms[int(m.group(1))] = {"zone": m.group(2), "tier": m.group(3), "role": m.group(4),
                                          "design": m.group(5), "gc": int(m.group(6)), "gr": int(m.group(7)),
                                          "w": int(m.group(8)), "h": int(m.group(9))}
        elif line.startswith("shot begin "):
            fields = dict(pair.split("=", 1) for pair in line[len("shot begin "):].split() if "=" in pair)
            header = {"room": int(fields["room"]), "seed": int(fields["seed"]), "theme": fields["theme"],
                      "zone": fields["zone"], "cols": int(fields["cols"]), "rows": int(fields["rows"])}
        elif line.startswith("shot pic "):
            _, _, ax, ay, name = line.split()
            ops.append(("pic", int(ax), int(ay), name))
        elif line.startswith("shot heart "):
            _, _, px, py = line.split()
            ops.append(("heart", int(px), int(py)))
        elif line.startswith("shot end"):
            break
    return rooms, header, ops


def why(text):
    """The lines of a run that say something about the app, when the shot did not come out."""
    keys = ("[E]", "[W]", "[APPS]", "APPS]", "dungeon_o_clock", "lua", "error", "exit")
    picked = [line for line in text.splitlines() if any(k in line for k in keys)]
    return "\n".join(picked[-60:])[-6000:]


def find_room(rooms, wanted):
    for room_id in sorted(rooms):
        r = rooms[room_id]
        if wanted in (r["role"], r["design"]):
            return room_id
    return None


def room_types():
    return sorted(name[len("room_"):-len(".lua")] for name in os.listdir(APP)
                  if name.startswith("room_") and name.endswith(".lua") and name not in ("room_gen.lua", "room_plan.lua"))


def main():
    parser = argparse.ArgumentParser(description="Whole rooms of Dungeon o'Clock as PNG pictures")
    parser.add_argument("--room", help="room type (a design or a role) or 'all'")
    parser.add_argument("--all", action="store_true", help="every room of the plan of the seed")
    parser.add_argument("--seed", type=int, default=7, help="dungeon seed (7)")
    parser.add_argument("--variations", type=int, default=0,
                        help="render the room in this many seeds, one picture each")
    parser.add_argument("--out", default=OUT, help="folder of the pictures")
    parser.add_argument("--season", default="aestas",
                        help="the season of the four oaks of the seasons pack (aestas)")
    parser.add_argument("--under", type=int, default=None,
                        help="floor of the under layer (0 the old library, 1..3 the catacombs)")
    parser.add_argument("--list", action="store_true", help="say the room types and leave")
    args = parser.parse_args()
    if args.list:
        print(" ".join(room_types()))
        return 0
    if not args.all and not args.room:
        parser.error("--room <type>, --all or --list is needed")
    if not os.path.isfile(PROGRAM):
        raise SystemExit("no emulator binary: build it with `pio run -e emulator`")
    if not os.path.isdir(DISK):
        raise SystemExit("no disk of the emulator: build it with `pio run -e emulator`")
    if not args.all and args.room not in room_types():
        raise SystemExit("unknown room type: %s (--list says the good ones)" % args.room)
    os.makedirs(args.out, exist_ok=True)
    work = tempfile.mkdtemp(prefix="lunok_room_")
    try:
        prepare(work)
        seed, found = args.seed, 0
        while True:
            text = probe(work, seed, None, args.under)
            keep_log(work, args.out)
            rooms, header, ops = parse(text)
            if not rooms or header is None or not ops:
                raise SystemExit("the probe did not lay out the room of the seed %d (log: %s)\n%s" %
                                 (seed, os.path.join(args.out, "probe.log"), why(text)))
            if args.all:
                start_room = header["room"]
                for room_id in sorted(rooms):
                    if room_id == start_room:
                        r_ops, r_header = ops, header
                    else:
                        r_rooms, r_header, r_ops = parse(probe(work, seed, room_id, args.under))
                        keep_log(work, args.out)
                        rooms = r_rooms
                    path = os.path.join(args.out, "room%d_%s_seed%d.png" % (room_id, rooms[room_id]["role"], seed))
                    size = render(r_ops, r_header["zone"], path, args.season)
                    print("%s: %dx%d (%s %s)" % (os.path.relpath(path, ROOT), size[0], size[1],
                                                  rooms[room_id]["role"], rooms[room_id]["design"]))
                return 0
            id_wanted = find_room(rooms, args.room)
            if id_wanted is not None:
                if id_wanted == header["room"]:
                    r_ops, r_header = ops, header
                else:
                    _, r_header, r_ops = parse(probe(work, seed, id_wanted, args.under))
                    keep_log(work, args.out)
                path = os.path.join(args.out, "%s_room%d_seed%d.png" % (args.room, id_wanted, seed))
                size = render(r_ops, r_header["zone"], path, args.season)
                print("%s: %dx%d (%s %s, seed %d)" % (os.path.relpath(path, ROOT), size[0], size[1],
                                                     rooms[id_wanted]["role"], rooms[id_wanted]["design"], seed))
                found += 1
            if args.variations <= 0 or found >= args.variations:
                if found == 0:
                    raise SystemExit("no room of type %s in the seed %d" % (args.room, args.seed))
                return 0
            seed += 1
    finally:
        shutil.rmtree(work, ignore_errors=True)


if __name__ == "__main__":
    raise SystemExit(main())
