# **Cada app declara les taules del sistema que fa servir** (0.200.81): the machine of
# an app is built with the permissions its manifest lists and no others, so a manifest
# that forgets one is an app that dies on the first line where it is missing —and
# that is a nil, which in Lua is also a value somebody may be comparing— and a
# manifest that lists one too many is memory the board pays for nothing (docs/40).
#
# This reads every app of `apps/`, strips the comments and the strings of its Lua
# —a folder called `time` in a comment is not a call to `time`— and refuses the app
# whose manifest does not say exactly the permissions its code touches.
#
# Run on its own:
#     python tools/check_permissions.py            # refuse the apps that disagree
#     python tools/check_permissions.py --write    # write the answer into the manifests
#
# And wired into the build as a `pre:` script, where it refuses a disk that would
# carry an app nobody can run:
#     Import("env")  ->  check(env.subst("$PROJECT_DIR"))

import json
import os
import re
import sys

# **The tables a manifest may ask for**: the ones `lib/luabind` builds, in the
# order they are built. `admin` is here too and is the one the manifest asks for
# with `"admin": true`, which is the same answer said twice.
PERMISSIONS = [
    "Promise", "admin", "alarm", "app", "apps", "a2dp", "bt", "button", "cfg",
    "console", "crypto", "env", "epub", "fs", "gps", "hand", "http", "imu",
    "json", "led", "lora", "net", "power", "qr", "rle", "sensors", "serial",
    "sys", "term", "tick", "time", "touch", "ui",
]

NAME = re.compile(r"(?<![\w.:])([A-Za-z_]\w*)\b")


def strip_lua(text):
    """The code of a Lua source, with every comment and every string cut out."""
    out = []
    i = 0
    n = len(text)
    while i < n:
        c = text[i]
        # --[[ long comment ]] and --[==[ ... ]==]
        if c == "-" and text.startswith("--", i):
            j = i + 2
            eq = 0
            if j < n and text[j] == "[":
                k = j + 1
                while k < n and text[k] == "=":
                    eq += 1
                    k += 1
                if k < n and text[k] == "[":
                    close = "]" + "=" * eq + "]"
                    end = text.find(close, k + 1)
                    i = n if end < 0 else end + len(close)
                    continue
            end = text.find("\n", j)
            i = n if end < 0 else end
            continue
        # [[ long string ]]
        if c == "[":
            k = i + 1
            eq = 0
            while k < n and text[k] == "=":
                eq += 1
                k += 1
            if k < n and text[k] == "[":
                close = "]" + "=" * eq + "]"
                end = text.find(close, k + 1)
                i = n if end < 0 else end + len(close)
                continue
        # 'short string'
        if c in "\"'":
            quote = c
            j = i + 1
            while j < n:
                if text[j] == "\\":
                    j += 2
                    continue
                if text[j] == quote:
                    j += 1
                    break
                if text[j] == "\n":
                    break
                j += 1
            i = j
            continue
        out.append(c)
        i += 1
    return "".join(out)


def used_permissions(code):
    """Which of the system's tables a piece of stripped code touches.

    **A `local` is not a global, and only that occurrence is not one**: `files.lua` has a `local button = ui.button(...)`
    inside a function and a `button.subscribe(...)` at the top of the page —the same word, two different things—, and the
    first version of this file threw the whole name away as soon as a `local` named it and left `files` without its `button`
    table. What is thrown away is the occurrence that a `local` names, and not the name (docs/40).
    """
    found = set()
    for match in NAME.finditer(code):
        name = match.group(1)
        if name in found or name not in PERMISSIONS:
            continue
        before = code[max(0, match.start() - 8):match.start()]
        if re.search(r"\blocal\s+$", before):
            continue
        found.add(name)
    return found


def read_app(folder):
    """The manifest of an app and the permissions its Lua files touch."""
    manifest_path = os.path.join(folder, "manifest.json")
    with open(manifest_path, "r", encoding="utf-8") as handle:
        manifest = json.load(handle)
    entry = manifest.get("entry", "")
    wanted = set()
    for base, _dirs, files in os.walk(folder):
        for name in files:
            if not name.endswith(".lua"):
                continue
            # **The entry is the app; the rest are modules it `require`s** (docs/46), and
            # a module is read by the same machine, so its permissions count too.
            with open(os.path.join(base, name), "r", encoding="utf-8") as handle:
                wanted |= used_permissions(strip_lua(handle.read()))
    if manifest.get("admin"):
        wanted.add("admin")
    del entry
    return manifest, manifest_path, wanted


def ordered(names):
    return [name for name in PERMISSIONS if name in names]


def complain(apps_root):
    """Every app whose manifest does not say what its code uses, and the other way."""
    problems = []
    for name in sorted(os.listdir(apps_root)):
        folder = os.path.join(apps_root, name)
        if not os.path.isfile(os.path.join(folder, "manifest.json")):
            continue
        manifest, _path, wanted = read_app(folder)
        if "permissions" not in manifest:
            problems.append((name, "does not declare its permissions"))
            continue
        said = set(manifest["permissions"])
        unknown = sorted(said - set(PERMISSIONS))
        if unknown:
            problems.append((name, "asks for permissions this system does not have: " + ", ".join(unknown)))
        missing = sorted(wanted - said)
        if missing:
            problems.append((name, "uses and does not declare: " + ", ".join(ordered(missing))))
            continue
        spare = sorted(said - wanted - {"admin"})
        if spare:
            problems.append((name, "declares and does not use: " + ", ".join(ordered(spare))))
    return problems


def write(apps_root):
    """Puts the answer every manifest should carry, and says which ones changed."""
    changed = []
    for name in sorted(os.listdir(apps_root)):
        folder = os.path.join(apps_root, name)
        manifest_path = os.path.join(folder, "manifest.json")
        if not os.path.isfile(manifest_path):
            continue
        manifest, _path, wanted = read_app(folder)
        names = ordered(wanted)
        if manifest.get("permissions") == names:
            continue
        with open(manifest_path, "r", encoding="utf-8") as handle:
            text = handle.read()
        line = '  "permissions": [' + ", ".join('"%s"' % one for one in names) + "],\n"
        pattern = re.compile(r'^  "permissions": \[[^\n]*\],\n', re.MULTILINE)
        if pattern.search(text):
            text = pattern.sub(line, text, count=1)
        else:
            # After the boards, which every manifest carries before anything else it
            # asks for (docs/40).
            anchor = re.compile(r'^  "boards": \[[^\]]*\],\n', re.MULTILINE)
            match = anchor.search(text)
            if match is None:
                raise SystemExit("%s has no boards to put the permissions after" % manifest_path)
            text = text[: match.end()] + line + text[match.end():]
        with open(manifest_path, "w", encoding="utf-8") as handle:
            handle.write(text)
        changed.append((name, names))
    return changed


def check(project_dir):
    """Reports every app that disagrees, and answers whether the disk is sound."""
    problems = complain(os.path.join(project_dir, "apps"))
    for app, what in problems:
        print("check_permissions: %s %s" % (app, what))
    return not problems


def main(argv):
    root = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
    apps_root = os.path.join(root, "apps")
    if "--write" in argv:
        for app, names in write(apps_root):
            print("%s: %s" % (app, " ".join(names)))
        return 0
    problems = complain(apps_root)
    for app, what in problems:
        print("%s: %s" % (app, what))
    if not problems:
        print("check_permissions: %d apps agree with their manifests" % count_apps(apps_root))
    return 1 if problems else 0


def count_apps(apps_root):
    return sum(
        1
        for name in os.listdir(apps_root)
        if os.path.isfile(os.path.join(apps_root, name, "manifest.json"))
    )


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
else:
    # **I al build, com el `check_fs_names`** (0.200.81): `pre:tools/check_permissions.py` in every environment, where it refuses
    # the disk that would carry an app nobody can run. The environment is SCons' and not this file's, which is why the two
    # lines are guarded (docs/80).
    try:
        Import("env")  # noqa: F821 - SCons puts it here
    except NameError:
        pass
    else:
        if not check(env.subst("$PROJECT_DIR")):  # noqa: F821
            print("check_permissions: the apps and their manifests do not agree")
            env.Exit(1)  # noqa: F821

