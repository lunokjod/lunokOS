# **Every app declares the tables of the system it uses** (1.0.0): the machine of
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
    # **The camera, the server and the announcement** (1.1.0, docs/47): three tables that only the boards with the pieces carry, and which
    # an app has to be able to ask for without the build telling it that it does not know them.
    "camera", "web", "mdns",
    # **And the notifications of the phone** (26/12/2026, docs/30, docs/85): a table that only the board that is a
    # phone carries, like the sky receiver and the camera.
    "notif",
    # **And the phone as a launcher** (26/12/2026): the apps of the phone, the door to start one and its home screen.
    "launcher",
    # **And the accessibility service of the phone** (26/12/2026): the picture of its screen, taken with Android's
    # `takeScreenshot` (docs/30, docs/85).
    "access",
    # **And the system log** (26/12/2026): the ring of the kernel read from a page (`syslog.lines`, `syslog.dump`).
    "syslog",
    # **And the microphone of the phone** (27/12/2026): the sound a person speaks, which only the phone records through
    # `mic.caps`, `mic.start`, `mic.pump`, `mic.stop` and `mic.sound` (docs/30, docs/86).
    "mic",
]

# **The six boards that this system can flash, and the name of the chip is no longer any of them** (1.0.5, the owner: *«"esp32" is too
# generic»*): the name of each board is the one of its `board/identity.h` and the one of `esp32dev` the one of the bare DevKit. An app that goes to
# all the ones of the chip names the six; one that wants only one names it and that is it (docs/40).
BOARDS = [
    "m5stack-atom",
    "m5stack-atom-matrix",
    "m5stack-paper",
    "lilygo-t5s3-epaper-pro",
    "ttgo-t-koala",
    "esp32dev",
    # **And the first board with a camera** (1.0.20): the M5Stack TimerCamera-F, a board of the family with no screen and no
    # key, so an app names it like any other one and what decides whether it runs there is its `needs` (docs/40, docs/50).
    "m5-timer-camera-f",
    # **And the phone** (26/12/2026): the seventh model of the emulator, the one the APK carries, and the only board that
    # is a phone —it has the launcher and the notifications of one—. An app that is only of a phone names it and that is
    # it; the six above it runs on answer to the model, which stands in for all of them (docs/40, docs/85).
    "android-device",
]

# **The hardware and the services that a manifest can ask for apart from the tables** (1.0.5): the capabilities of the table of the HAL
# —the same ones `sys.caps()` walks— plus `bluetooth` and `a2dp`, which are not a capability but a service. What is not in
# this list is no hardware of this system and the build refuses it (docs/40, docs/50).
NEEDS = [
    "console", "display", "input", "led", "littlefs", "sd", "nvs", "rtc", "rtc_wake",
    "net_wifi", "net_http", "battery", "sleep_light", "sleep_deep", "net_prov", "imu",
    "env", "touch", "lora", "gps", "bluetooth", "a2dp",
    # **And what a camera really needs** (1.1.0, docs/47): the sensor, a stack of server and an announcement. They are not capabilities
    # of the hardware but services of the build, and that is why they are here and not in `kCap*`.
    "camera", "net_web", "net_mdns",
    # **And the notifications**: not a chip but what the phone the board stands in for has (docs/85).
    "notifications",
    # **And the launcher of the phone**: not a chip but what the phone the board stands in for has (docs/85).
    "launcher",
    # **And its accessibility service**: not a chip either but a switch of Android that the person turns on (docs/85).
    "accessibility",
    # **And the microphone of the phone** (27/12/2026): the sound the person speaks, which Android records through
    # `HostAudio` (docs/85, docs/86).
    "microphone",
]

# **A table that is not on all the bands asks for its hardware** (1.0.5): what the manifest says twice has to say it right
# both times. An app that asks for the `a2dp` table and does not declare `a2dp` in `needs` is a card that does not say the flavour, and one that declares
# `gps` without the table is an app that is refused for a reason that is not its own (docs/40).
# **And only the tables that do not exist on all the bands** (1.0.5): `a2dp`, `lora` and `gps` are tables that a build may not have and the
# hardware that carries them is what makes them possible. **`touch`, `imu` and `bt` are not there**: an app that listens to the finger or the keyboard also goes
# with the keys of the board, and demanding the touch there would leave `settings` and `shell` out of the ATOM (docs/40, docs/50).
#
# **And `sensors` is not the air sensor** (1.1.35, the owner: *«what does the energy app have to do with the env sensors?»*): the table is
# every measurement point the board has —the cell's volts and amperes, the charger's, the air's— and asking it is a **question**, not
# a promise: an app that lists the sensors and reads the ones it knows runs on a board with only the electrical ones. The capability `env`
# is the thermistor and the barometer, and an app that wants to read the number says so (`env.read`, like `meteo` does), and then the rule below
# —the hardware asked for has to have its table— is the one that ties it. Until 1.1.34 this line said `sensors → env` and it made
# `energy` ask for a sensor it does not use and be refused on five of the six boards (docs/40, docs/50).
TABLE_NEEDS = {"a2dp": "a2dp", "lora": "lora", "gps": "gps", "env": "env",
               "camera": "camera", "web": "net_web", "mdns": "net_mdns", "notif": "notifications",
               "launcher": "launcher", "access": "accessibility", "mic": "microphone"}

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
        # **And a key of a table is not the table** (26/12/2026): `{ launcher = false }` is a field of a manifest of an
        # app —the launcher of the glass does not use the table of the phone— and the name that a `=` follows is a key
        # or an assignment and not a read of the global (docs/40).
        after = code[match.end():match.end() + 8]
        if re.match(r"\s*=[^=]", after):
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
        # **The boards, with their name and not with the chip's** (1.0.5): a list that names the family is a card that says nothing —
        # a page that only makes sense on a screen and one that wants an LED would say the same— and the build refuses it with the name that
        # does (docs/40).
        boards = manifest.get("boards")
        if not isinstance(boards, list) or not boards:
            problems.append((name, "does not say which boards it runs on"))
        else:
            bad = [b for b in boards if b not in BOARDS]
            if bad:
                problems.append(
                    (name, "names boards that are not plates of this system: " + ", ".join(bad)
                     + " (the plates are " + ", ".join(BOARDS) + ")")
                )
        # **The hardware** (1.0.5): every name has to be a capability of this system or one of the two services, and the table that
        # carries one has to carry the name.
        needs = manifest.get("needs", [])
        if not isinstance(needs, list):
            problems.append((name, "has a needs that is not a list"))
            needs = []
        unknown_needs = [n for n in needs if n not in NEEDS]
        if unknown_needs:
            problems.append((name, "asks for hardware this system does not know: " + ", ".join(unknown_needs)))
        # **What the app takes advantage of if it is there and what it does not depend on** (1.0.10): `optional` is the hardware a page uses when the board has it and
        # lives without when it has not —the receiver of the map is the first one—. It never refuses an app and it never satisfies a
        # table on its own: a table that needs hardware has to have that hardware in `needs`, because a table that is there and whose
        # hardware is not is a page that dies on a nil (docs/40).
        optional = manifest.get("optional", [])
        if not isinstance(optional, list):
            problems.append((name, "has an optional that is not a list"))
            optional = []
        unknown_optional = [n for n in optional if n not in NEEDS]
        if unknown_optional:
            problems.append((name, "asks optionally for hardware this system does not know: " + ", ".join(unknown_optional)))
        both = [n for n in optional if n in needs]
        if both:
            problems.append((name, "names in optional what it already needs: " + ", ".join(both)))
        # A table that is there asks for its hardware, and hardware that is asked for has to have its table —which may be more than one: the
        # capability `env` is carried by `env` and `sensors` (docs/40).
        for table, need in sorted(TABLE_NEEDS.items()):
            if table in said and need not in needs and need not in optional:
                problems.append((name, "uses the `%s` table and does not declare `needs: [\"%s\"]`" % (table, need)))
        for need in needs:
            tables = [one for one, what in TABLE_NEEDS.items() if what == need]
            if tables and not any(one in said for one in tables):
                problems.append(
                    (name, "declares the hardware `%s` and asks for none of its tables (%s)"
                     % (need, ", ".join(sorted(tables))))
                )
        # And what is optional also has to have its table: hardware the app takes advantage of without being able to ask for it is nothing.
        for need in optional:
            tables = [one for one, what in TABLE_NEEDS.items() if what == need]
            if tables and not any(one in said for one in tables):
                problems.append(
                    (name, "declares the optional hardware `%s` and asks for none of its tables (%s)"
                     % (need, ", ".join(sorted(tables))))
                )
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
    # **I al build, com el `check_fs_names`** (1.0.0): `pre:tools/check_permissions.py` in every environment, where it refuses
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

