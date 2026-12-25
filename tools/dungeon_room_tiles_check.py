#!/usr/bin/env python3
# =============================================================================
#  lunokOS :: tools/dungeon_room_tiles_check.py
# =============================================================================
#  Every room generator against the tile packs its room can see.
#
#  A room is drawn out of what its zone pack carries (`forest`, `castle`, `abbey`, ...) plus the packs
#  shared by every zone: `creatures`, `items`, `trees`, `seasons`, `bushes`, `arches` and `benches` (the same lookup
#  `tile_anchors.locate` makes at run time). A layout that asks for a name its packs do not carry is
#  a room that draws a hole or a page that logs a missing box.
#
#  For each role of `roles.lua` the tool reads the palette of the role (floor, floors, rugs, wall_ne,
#  wall_nw and the lists of its `walls` table), the layout the role runs — through the `layouts` table
#  of `room_gen.lua`, the `extra_layouts` of `layouts_extra.lua` / `layouts_castle.lua` /
#  `layouts_abbey.lua`, the aliases
#  and the calls a layout makes to another one — and every quoted name of the layout, and compares
#  them with the packs.
#
#  Usage:
#     tools/dungeon_room_tiles_check.py            # the report, exit 1 when a room lacks a tile
#     tools/dungeon_room_tiles_check.py --table    # also the table of the 42 roles
#
#  Needs the packs on the emulator card (`tools/make_dungeon_o_clock_tiles.py`).
# =============================================================================

import argparse
import os
import re
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import make_dungeon_o_clock_tiles as tiles

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
APP = os.path.join(ROOT, "apps", "dungeon_o_clock")
PACKS = os.path.join(ROOT, "emulator", "sd", "data", "dungeon_o_clock")
ZONES = ["forest", "castle", "abbey", "catacombs", "throne", "feast", "kitchen", "barracks",
         "stable", "alchemy", "dorm", "courtyard"]
SHARED = ["creatures", "items", "trees", "seasons", "bushes", "arches", "benches"]
LAYOUT_FILES = ("layouts_extra.lua", "layouts_castle.lua", "layouts_abbey.lua", "room_gen.lua")


def read(name):
    with open(os.path.join(APP, name)) as handle:
        return handle.read()


def pack_names():
    """The packs the card carries: the name of a tile to the packs that have it. The four oaks of the seasons pack
    are asked by their bare name — `tile_anchors.locate` puts the season of the run on it —, so the bare name is
    handed to the pack that carries the four seasons of it."""
    have = {}
    for pack in ZONES + SHARED:
        path = os.path.join(PACKS, pack + ".tpk")
        if not os.path.exists(path):
            raise SystemExit("no pack on the card: %s" % path)
        _data, entries, _boxes = tiles.read_pack(path)
        for name in entries:
            have.setdefault(name, set()).add(pack)
            if pack == "seasons":
                have.setdefault(name.rsplit("_", 1)[0], set()).add(pack)
    return have


def zone_of_theme(script):
    """The zone pack of every theme, from the `packs` table of `script.lua`."""
    block = script[script.index("local packs = {"):]
    block = block[:block.index("}")]
    return dict(re.findall(r"(\w+) = '(\w+)'", block))


def role_palettes(roles):
    """The sprites a role asks for by itself: its floors, its rugs and its walls."""
    lists = {}
    for name, content in re.findall(r"local (\w+) = split\('([^']*)'\)", roles):
        lists[name] = content.split()
    out = {}
    # `kRole.plants` is the catalogue of the vegetation, `kRole.themes` the pool of the fill rooms: the two are not
    # roles and have no palette of their own.
    for role in re.findall(r"^kRole\.(\w+) = \{", roles, re.M):
        if role in ("plants", "themes"):
            continue
        start = roles.index("kRole.%s = {" % role)
        depth, i = 0, roles.index("{", start)
        while i < len(roles):
            if roles[i] == "{":
                depth += 1
            elif roles[i] == "}":
                depth -= 1
                if depth == 0:
                    break
            i += 1
        body = roles[start:i]
        names = []
        for field in re.finditer(r"(?:floor|floors|wall_ne|wall_nw|rugs)\s*=\s*\{([^}]*)\}", body):
            names += re.findall(r"'(\w+)'", field.group(1))
        for field in re.finditer(r"floor\s*=\s*'(\w+)'", body):
            names.append(field.group(1))
        for field in re.finditer(r"walls\s*=\s*\{([^}]*)\}", body):
            for listed in re.findall(r"=\s*(\w+)", field.group(1)):
                names += lists.get(listed, [])
        out[role] = names
    return out


def layout_functions(room_gen, extras):
    """The function a role draws with: the `layouts` table, the aliases and the exports of the extras."""
    fn_of = {}
    block = room_gen[room_gen.index("local layouts = {"):]
    block = block[:block.index("\n}")]
    for role, fn in re.findall(r"^\s*(\w+) = (\w+),", block, re.M):
        fn_of[role] = fn
    for role, fn in re.findall(r"^layouts\.(\w+) = (\w+)$", room_gen, re.M):
        fn_of[role] = fn
    exported = {}
    for src in extras:
        for name, fn in re.findall(r"^M\.(\w+) = (\w+)$", src, re.M):
            exported[name] = fn
            fn_of.setdefault(name, fn)
        # `M.forest = function(E) layout_forest(E, false) end`: the room is handed to a layout with its argument.
        for name, fn in re.findall(r"^M\.(\w+) = function\(E\) (\w+)\(", src, re.M):
            exported[name] = fn
            fn_of.setdefault(name, fn)
    return fn_of, exported


def bodies_of(sources):
    out = {}
    for src in sources:
        marks = [(m.start(), m.group(1)) for m in re.finditer(r"^local function (\w+)", src, re.M)]
        for i, (pos, name) in enumerate(marks):
            end = marks[i + 1][0] if i + 1 < len(marks) else len(src)
            out[name] = src[pos:end]
    return out


def plant_names(roles):
    """The catalogue of the vegetation (`kRole.plants`): every name it hands a layout must be in a shared pack, for
    the layouts of any zone draw it (`trees.tpk`, `bushes.tpk`)."""
    at = roles.index("kRole.plants = {")
    depth, i = 0, roles.index("{", at)
    while i < len(roles):
        if roles[i] == "{":
            depth += 1
        elif roles[i] == "}":
            depth -= 1
            if depth == 0:
                break
        i += 1
    return set(re.findall(r"'([a-z0-9_]+)'", roles[at:i]))


def not_tiles(script, vocab):
    """The words of the layouts that are not tile names: the NPC variants of `M.zones`, the cell fields of
    the wall arrays and the prefixes a name is built from (`wall_`, `wall_alt_`, `path_`)."""
    block = script[script.index("M.zones = {"):]
    block = block[:block.index("\n}")]
    words = set(re.findall(r"'([a-z_]+)'", block))
    words |= {"cell_wall_ne", "cell_wall_nw", "cell_wall_se", "cell_wall_sw"}
    return words


def is_prefix(name, vocab):
    return name.endswith("_") or any(v.startswith(name + "_") for v in vocab)


def looks_like_tile(name, vocab, heads):
    """A name shaped like a tile: `bed_abbey_haed_ne` is a typo to shout about, `top`, `ne`, `manacle` or
    `library` are words the layouts use for other things (a side, an edge, a key of `wall_list`, a role)."""
    return "_" in name and name.split("_", 1)[0] in heads


def names_in(text):
    out = set()
    for m in re.finditer(r"'([a-zA-Z0-9_ ]+)'", text):
        out.update(m.group(1).split())
    return out


def layout_names(fn, bodies, exported):
    """Every name the layout asks for, following the layouts it calls and the extras it hands the room to."""
    asked, seen, pending = set(), set(), [fn]
    while pending:
        name = pending.pop()
        if name in seen or name not in bodies:
            continue
        seen.add(name)
        text = bodies[name]
        asked |= names_in(text)
        pending += [exported.get(a, a) for a in re.findall(r"extra_layouts\.(\w+)", text)]
        pending += re.findall(r"\b(layout_\w+)\(", text)
    return asked


# **What the engine itself draws, beside the layouts**: the sixteen path masks of `grid.paint_path` and
# `grid.paint_fork` (`path_isolated` and `path_<sides>`), the frames of a door of `build_room` (`arch_`, `wood_gate_`
# in an open room, `door_open_`, `door_barred_` in a closed one), the walls of `kRole.wall` (its `wall_cracked_` and
# `wall_reinforced_` fallback on the four edges, and the `wall_corner` of the corner cell), the two stairways of
# `place_stairs`, the four sprites of the interface, the `chest` of a mission (`missions.lua`) and the `coins` of a
# floor pickup and of the purse (`items.lua`).
ENGINE_NAMES = {
    "path_isolated", "path_ne", "path_nw", "path_se", "path_sw",
    "path_ne_nw", "path_ne_se", "path_ne_sw", "path_nw_se", "path_se_nw", "path_se_sw", "path_sw_nw",
    "path_ne_se_nw", "path_ne_se_sw", "path_ne_se_sw_nw", "path_ne_sw_nw", "path_se_sw_nw",
    "arch_ne", "arch_nw", "wood_gate_ne", "wood_gate_nw", "door_open_ne", "door_open_nw",
    "door_barred_ne", "door_barred_nw",
    "wall_ne", "wall_nw", "wall_se", "wall_sw",
    "wall_cracked_ne", "wall_cracked_nw", "wall_cracked_se", "wall_cracked_sw",
    "wall_reinforced_ne", "wall_reinforced_nw", "wall_reinforced_se", "wall_reinforced_sw",
    "wall_corner", "stairs_up", "stairs_down",
    "heart_full", "heart_empty", "npc_talk", "minimap_frame",
    "chest", "coins",
}


def gather():
    """Everything the two tools share: the packs, the palettes and the layouts of the 42 rooms."""
    have = pack_names()
    vocab = set(have)
    script, roles = read("script.lua"), read("roles.lua")
    room_gen = read("room_gen.lua")
    extras = [read("layouts_extra.lua"), read("layouts_castle.lua"), read("layouts_abbey.lua")]
    return {
        "have": have, "vocab": vocab, "script": script, "roles": roles, "zone_of": zone_of_theme(script),
        "palettes": role_palettes(roles), "functions": layout_functions(room_gen, extras),
        "bodies": bodies_of([room_gen] + extras),
    }


def used_names(E):
    """Every tile name the game draws, and the room that asks for each: the palettes and the layouts of the 42
    rooms, the catalogue of the plants and the names the engine writes itself."""
    fn_of, exported, bodies, vocab = E["functions"][0], E["functions"][1], E["bodies"], E["vocab"]
    out = {}
    for role in sorted(E["palettes"]):
        fn = fn_of.get(role)
        asked = set(E["palettes"][role]) | (layout_names(fn, bodies, exported) if fn is not None else set())
        for name in asked:
            if name in vocab:
                out.setdefault(name, set()).add(role)
    for name in plant_names(E["roles"]):
        if name in vocab:
            out.setdefault(name, set()).add("*plants")
    for name in ENGINE_NAMES:
        if name in vocab:
            out.setdefault(name, set()).add("*engine")
    return out


def main():
    parser = argparse.ArgumentParser(description="Every room generator against the packs its room can see")
    parser.add_argument("--table", action="store_true", help="also print the table of the roles")
    args = parser.parse_args()

    E = gather()
    have, vocab, script, roles = E["have"], E["vocab"], E["script"], E["roles"]
    zone_of, palettes, bodies = E["zone_of"], E["palettes"], E["bodies"]
    fn_of, exported = E["functions"]

    words = not_tiles(script, vocab)
    # **The plants of the catalogue are tiles of the shared packs**: a name the card has not is a fault of the room
    # that draws it, in any zone.
    plants = plant_names(roles)
    lost = sorted(n for n in plants if not (have.get(n, set()) & {"trees", "seasons", "bushes"}))
    words |= plants
    heads = {n.split("_", 1)[0] for n in vocab}
    problems = []
    rows = []
    for role in sorted(palettes):
        zone = zone_of.get(role, "catacombs")
        fn = fn_of.get(role)
        asked = set(palettes[role]) | (layout_names(fn, bodies, exported) if fn is not None else set())
        seen_by_room = set(SHARED) | {zone}
        known = {n for n in asked if n in vocab}
        missing = [n for n in known if not (have[n] & seen_by_room)]
        # A name no pack carries at all is a typo or a piece of art never packed, and it is a fault as loud as
        # a name the zone lacks; the words that are not tiles are left out.
        missing += [n for n in asked
                    if n not in vocab and n not in words and not is_prefix(n, vocab)
                    and looks_like_tile(n, vocab, heads)]
        missing.sort()
        rows.append((role, zone, fn or "-", len(known), missing))
        if missing:
            problems.append((role, zone, fn or "-", missing))

    if args.table:
        print("%-22s %-10s %-28s %5s %s" % ("role", "zone", "layout", "names", "missing"))
        for role, zone, fn, count, missing in rows:
            print("%-22s %-10s %-28s %5d %s" % (role, zone, fn, count, ",".join(missing) if missing else "ok"))
        print()

    if lost:
        print("the catalogue of the plants (`kRole.plants`) names a tile no shared pack carries:")
        for name in lost:
            print("  %s" % name)
        return 1
    if problems:
        print("rooms whose packs do not carry a tile they ask for:")
        for role, zone, fn, missing in problems:
            print("  %-20s zone=%-9s %-26s %s" % (role, zone, fn, ", ".join(missing)))
        return 1
    print("%d rooms: every tile they ask for is in their zone pack or a shared one" % len(rows))
    print("the catalogue of the plants: %d names, every one in `trees.tpk`, `seasons.tpk` or `bushes.tpk`" % len(plants))
    return 0



if __name__ == "__main__":
    sys.exit(main())
