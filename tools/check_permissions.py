# **Cada app declara les taules del sistema que fa servir** (1.0.0): the machine of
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
    # **La càmera, el servidor i l'anunci** (1.1.0, docs/47): three tables that only the boards with the pieces carry, i que
    # una app ha de poder demanar sense que el build li digui que no les coneix.
    "camera", "web", "mdns",
]

# **Les sis plaques que aquest sistema pot gravar, i el nom del xip ja no és cap d'elles** (1.0.5, l'amo: *«"esp32" es massa
# generic»*): el nom de cada placa és el del seu `board/identity.h` i el d'`esp32dev` el del DevKit pelat. Una app que va a
# totes les del xip les nomena les sis; una que en vol una de sola la nomena i prou (docs/40).
BOARDS = [
    "m5stack-atom",
    "m5stack-atom-matrix",
    "m5stack-paper",
    "lilygo-t5s3-epaper-pro",
    "ttgo-t-koala",
    "esp32dev",
    # **I la primera placa amb càmera** (1.0.20): the M5Stack TimerCamera-F, a board of the family with no glass and no
    # key, o sigui que una app la nomena com qualsevol altra i el que decideix si hi corre és el seu `needs` (docs/40, docs/50).
    "m5-timer-camera-f",
]

# **El maquinari i els serveis que un manifest pot demanar a part de les taules** (1.0.5): les capacitats de la taula del HAL
# —les mateixes que `sys.caps()` recorre— més `bluetooth` i `a2dp`, que no són una capacitat sinó un servei. El que no és en
# aquesta llista no és maquinari d'aquest sistema i el build el refusa (docs/40, docs/50).
NEEDS = [
    "console", "display", "input", "led", "littlefs", "sd", "nvs", "rtc", "rtc_wake",
    "net_wifi", "net_http", "battery", "sleep_light", "sleep_deep", "net_prov", "imu",
    "env", "touch", "lora", "gps", "bluetooth", "a2dp",
    # **I el que una càmera necessita de debò** (1.1.0, docs/47): el sensor, una pila de servidor i un anunci. No són capacitats
    # del maquinari sinó serveis del build, i per això són aquí i no a `kCap*`.
    "camera", "net_web", "net_mdns",
]

# **Una taula que no és a totes les bandes demana el seu maquinari** (1.0.5): el que el manifest diu dues vegades ha de dir-ho bé
# les dues. Una app que demana la taula `a2dp` i no declara `a2dp` a `needs` és una fitxa que no diu el sabor, i una que declara
# `gps` sense la taula és una app que es refusa per un motiu que no és el seu (docs/40).
# **I només les taules que no existeixen a totes les bandes** (1.0.5): `a2dp`, `lora` i `gps` són taules que un build pot no tenir i el
# maquinari que les porta és el que les fa possibles. **`touch`, `imu` i `bt` no hi són**: una app que escolta el dit o el teclat també va
# amb les tecles de la placa, i exigir-hi el tàctil deixaria `settings` i `shell` fora de l'ATOM (docs/40, docs/50).
#
# **I `sensors` no és el sensor de l'aire** (1.1.35, l'amo: *«que te a veure l'app d'energia amb els sensors d'env?»*): the table is
# every measurement point the board has —the cell's volts and amperes, the charger's, the air's— and asking it is a **question**, not
# a promise: an app that lists the sensors and reads the ones it knows runs on a board with only the electrical ones. La capacitat `env`
# és el termistor i el baròmetre, i una app que en vol llegir el número ho diu (`env.read`, com fa `meteo`), i aleshores la regla de sota
# —el maquinari demanat ha de tenir la seva taula— és la que ho lliga. Fins a la 1.1.34 aquesta línia deia `sensors → env` i va fer
# que `energy` demanés un sensor que no fa servir i quedés refusada a cinc de les sis plaques (docs/40, docs/50).
TABLE_NEEDS = {"a2dp": "a2dp", "lora": "lora", "gps": "gps", "env": "env",
               "camera": "camera", "web": "net_web", "mdns": "net_mdns"}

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
        # **Les plaques, amb el seu nom i no amb el del xip** (1.0.5): a list that names the family is a fitxa that says nothing —
        # a page that only makes sense on a glass and one that wants an LED would say the same— i el build la refusa amb el nom que
        # sí que val (docs/40).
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
        # **El maquinari** (1.0.5): every name has to be a capability of this system or one of the two services, i la taula que en
        # porta una n'ha de portar el nom.
        needs = manifest.get("needs", [])
        if not isinstance(needs, list):
            problems.append((name, "has a needs that is not a list"))
            needs = []
        unknown_needs = [n for n in needs if n not in NEEDS]
        if unknown_needs:
            problems.append((name, "asks for hardware this system does not know: " + ", ".join(unknown_needs)))
        # **El que l'app aprofita si hi és i de què no depèn** (1.0.10): `optional` is the hardware a page uses when the board has it and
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
        # Una taula que hi és demana el seu maquinari, i un maquinari demanat ha de tenir la seva taula —que pot ser més d'una: la
        # capacitat `env` la porten `env` i `sensors` (docs/40).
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
        # I el que és opcional també ha de tenir la seva taula: un maquinari que l'app aprofita sense poder-lo preguntar no és res.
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

