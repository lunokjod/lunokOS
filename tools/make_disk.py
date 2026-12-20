# **One disk per build**, assembled here: the system's own content from `data/`
# and the apps this environment carries, whose folders are **links to `apps/`**
# at the root of the project.
#
# **Why per build.** `PROJECT_DATA_DIR` is one value for the whole project, and a
# single `build/disk` meant that building the ATOM after the Paper changed the
# disk the Paper was built from —and the one the emulator reads— behind its back. Now
# every environment has `build/disk/<env>` and this script points
# `PROJECT_DATA_DIR` at it, so two builds cannot write over each other and a build
# that carries no apps leaves the others alone (docs/80).
#
# **Why links and not copies.** `mklittlefs` **follows a symbolic link to a
# directory** —measured on 3/11 with 1.203.210628: the image comes out with
# `/apps/hello/hello.lua` inside— and so does the emulator, which uses `stat()` and
# `S_ISDIR()` (`emu_storage.cpp`). One source, and no copy to go stale. **The tests
# are the exception and say so**: a test creates and deletes apps in the disk it
# mounts, and writing through a link would write into the repository, so the `test`
# environment asks for copies (`custom_apps_copied = yes`).
#
# **What a build carries**, in order of precedence:
#   - `custom_apps = id1,id2`     those of the list, and **only the ones that name
#                                 this board**: the filter below is the same for
#                                 both options, because carrying an app the kernel
#                                 would refuse at `run` is an image that lies;
#   - `custom_apps_in_disk = yes` **the apps that name this board**: the ones whose
#                                 `manifest.json` lists the board's id or its chip
#                                 family ("esp32"), which is the same rule the
#                                 kernel uses to refuse an app at `run` (docs/40).
#                                 The emulator and the tests have no board, so they
#                                 carry every app of `apps/`;
#   - `custom_apps_exclude = id`  removes those names from the result, whichever
#                                 of the two rules above chose them;
#   - `custom_apps_without = id:path,id:path`
#                                 leaves those paths out of the app on the disk
#                                 while the app itself still travels;
#   - neither                     none, and the disk is the system alone, which is
#                                 what every board does since 0.118.3 (docs/70).
# A name that is asked for and does not end up in the disk says why, once a line:
# an option obeyed in silence is an image short of an app nobody notices.
import glob
import json
import os
import re
import shutil
import subprocess
import sys

try:
    # **What this run is building**: a short disk is a problem of the image and not of the firmware, and a
    # plain `pio run -e m5-atom-lite-idf` must still compile (docs/80).
    from SCons.Script import COMMAND_LINE_TARGETS

    TARGETS = set(COMMAND_LINE_TARGETS)
except ImportError:
    TARGETS = set()  # outside SCons (a probe of the script), so nothing is being built

Import("env")

PROJECT = env.subst("$PROJECT_DIR")
SYSTEM_DIR = os.path.join(PROJECT, "data")
APPS_DIR = os.path.join(PROJECT, "apps")
ENV_NAME = env.subst("$PIOENV")
DISK_DIR = os.path.join(PROJECT, "build", "disk", ENV_NAME)
COPY_APPS = env.GetProjectOption("custom_apps_copied", "no").lower() in ("yes", "true", "on", "1")
# **What of an app never reaches a disk**: the portraits of the shop, the pictures a generator gave and the decks of
# Card Kingdom, which live on the SD card in `/sd/decks` (docs/41, docs/70). The copies ignore them and the links
# are walked around them, because `shutil.ignore_patterns` does not help a link.
LEAVINGS = ("shots", "shoots", "source", "sources", "decks")
# **The decks of Card Kingdom live on the SD card**: the emulator's card is `emulator/sd` and the build copies the
# repository's deck folders there without the local `source/` and `prompt/` directories.
DECK_SOURCE = os.path.join(APPS_DIR, "card_kingdom", "res", "decks")
EMULATOR_DECKS = os.path.join(PROJECT, "emulator", "sd", "decks")
DECK_LEAVINGS = shutil.ignore_patterns("source", "prompt", "prompts.md", "image-prompt.md")


def has_what_the_disk_leaves(folder, base=None, extras=()):
    """Whether a folder of an app holds one of the folders or paths that do not travel, at any depth."""
    if base is None:
        base = folder
    for at, folders, files in os.walk(folder):
        for name in folders + files:
            if name in LEAVINGS:
                return True
            if extras:
                rel = os.path.relpath(os.path.join(at, name), base).replace(os.sep, "/")
                if rel in extras:
                    return True
    return False


def link_around_the_leavings(source, target, base=None, extras=()):
    """The app on the disk: a link to every folder and every file, and the folders and paths that are left out not there."""
    if base is None:
        base = source
    os.makedirs(target)
    for name in sorted(os.listdir(source)):
        if name in LEAVINGS:
            continue
        src = os.path.join(source, name)
        rel = os.path.relpath(src, base).replace(os.sep, "/")
        if rel in extras:
            continue
        dst = os.path.join(target, name)
        if os.path.isdir(src) and has_what_the_disk_leaves(src, base, extras):
            link_around_the_leavings(src, dst, base, extras)
        else:
            os.symlink(os.path.abspath(src), dst)


def ignore_for_app(source, extras):
    """The ignore function of a copied app: the usual folders plus the paths asked for this app."""
    usual = shutil.ignore_patterns(*LEAVINGS)

    def ignore(directory, names):
        ignored = set(usual(directory, names))
        if extras:
            for name in names:
                rel = os.path.relpath(os.path.join(directory, name), source).replace(os.sep, "/")
                if rel in extras:
                    ignored.add(name)
        return ignored

    return ignore


def apps_without():
    """The `custom_apps_without` option as an app id to a set of paths relative to the app."""
    out = {}
    for item in option("custom_apps_without").split(","):
        item = item.strip()
        if not item or ":" not in item:
            continue
        app, path = item.split(":", 1)
        app = app.strip()
        path = path.strip().strip("/").replace("\\", "/")
        if app and path:
            out.setdefault(app, set()).add(path)
    return out


def copy_the_decks_to_the_emulator():
    """The emulator's card gets the repository decks on every emulator build (docs/70, docs/85)."""
    if ENV_NAME != "emulator" or not os.path.isdir(DECK_SOURCE):
        return 0
    os.makedirs(EMULATOR_DECKS, exist_ok=True)
    copied = 0
    for name in sorted(os.listdir(DECK_SOURCE)):
        source = os.path.join(DECK_SOURCE, name)
        if not os.path.isdir(source):
            continue
        target = os.path.join(EMULATOR_DECKS, name)
        if os.path.islink(target) or os.path.isfile(target):
            os.remove(target)
        elif os.path.isdir(target):
            shutil.rmtree(target)
        shutil.copytree(source, target, ignore=DECK_LEAVINGS)
        copied += 1
    print("make_disk: %d deck(s) copied to %s" % (copied, os.path.relpath(EMULATOR_DECKS, PROJECT)))
    return copied


def option(name, fallback=""):
    """**An option of the environment as text**: `build_flags` comes as a list and the rest as a string, and a
    filter that reads only one of the two silently takes everything (found by building, 4/11)."""
    value = env.GetProjectOption(name, fallback)
    if isinstance(value, (list, tuple)):
        return " ".join(str(item) for item in value)
    return value.strip() if isinstance(value, str) else fallback


def board_identity():
    """The id and the family this environment builds for, read from its own header."""
    # **The board is the one its `-Ilib/board_<id>/include` selects**, and not the `board =` option: the ATOM
    # Matrix shares the PlatformIO board of the Lite (`board = m5stack-atom`) and is another board by its
    # header, which is the whole point of that design (docs/50). The emulator and the tests have no such flag, so
    # they have no board and carry every app. The header is read here and not asked to the platform because a
    # pre-script runs before it is loaded —in PlatformIO's `builder/main.py` the extra scripts come at line
    # 167 and the platform's own script at 173— and `BoardConfig` has nothing in it yet.
    flags = option("build_flags")
    found = re.search(r"-I\s*(\S*lib/board_[^/\s]+/include)", flags)
    if not found:
        return "", ""
    header = os.path.join(PROJECT, found.group(1), "board", "identity.h")
    if not os.path.isfile(header):
        print("make_disk: %s is not there, so this build takes no app" % found.group(1))
        return "", None
    with open(header) as handle:
        text = handle.read()
    found_id = re.search(r'id\(\)\s*\{\s*return\s*"([^"]+)"', text)
    found_family = re.search(r'family\(\)\s*\{\s*return\s*"([^"]+)"', text)
    if not found_id or not found_family:
        print("make_disk: %s has no id or no family this script can read, so it takes no app" % header)
        return "", None
    return found_id.group(1), found_family.group(1)


def apps_of_board(boards, board_id, family):
    return board_id in boards or (family is not None and family != "" and family in boards)


def pack_the_splash(folder):
    """The `.bmp` of a splash folder into the plane of the glass, and the BMP out of the image.

    **The arithmetic of a level is the decoder's and it lives in one place**: this script asks `tools/e4pack.py` and
    keeps no second copy of the dither, because two of them would be two pictures that drift apart in silence. A
    picture the tool refuses —a PNG, a compressed BMP— **stays as it is**, and the system decodes it the way it always
    did: a folder of somebody's drawings is never left without a picture (docs/50).
    """
    tool = os.path.join(PROJECT, "tools", "e4pack.py")
    if not os.path.isfile(tool):
        print("make_disk: %s is not there, so the splash is carried as it was drawn" % tool)
        return 0, 0
    packed = 0
    before = 0
    after = 0
    for name in sorted(os.listdir(folder)):
        if not name.lower().endswith(".bmp"):
            continue
        source = os.path.join(folder, name)
        target = os.path.join(folder, name[:-4] + ".e4")
        # **The glass**, which is the one board of this project that has one: the plane is the whole surface —540 by
        # 960, the bar of the system included and painted over it after— and its size is what `splash.cpp` checks
        # before it paints (docs/50).
        result = subprocess.run([sys.executable, tool, "--page", "540x960", source, target],
                                capture_output=True, text=True)
        if result.returncode != 0 or not os.path.isfile(target):
            why = (result.stderr or result.stdout).strip().splitlines()
            print("make_disk: %s stays as it is: %s" % (name, why[-1] if why else "the tool said nothing"))
            continue
        before += os.path.getsize(source)
        after += os.path.getsize(target)
        os.remove(source)
        packed += 1
    return packed, before - after


def glass_of_board():
    """Whether the board of this environment carries a glass, read from its own header.

    **What a board with no panel can never read is not carried to it**: the pictures of the boot and the faces of the
    text are opened by `splash.cpp` and `font.cpp`, both inside `#if LUNOK_GLASS`, and on the five boards without a
    screen (the two ATOMs, the DevKit, the T-Koala and the TimerCamera) they are **1 558 434 B of `res/splash` and
    315 805 B of `res/fonts`** — more than the 1 441 792 B of the whole LittleFS partition of a 4 MB board. The tool
    then says `No more free space`, leaves files out and PlatformIO still prints SUCCESS (found on the ATOM the 11/11,
    docs/70, docs/85).
    """
    flags = option("build_flags")
    found = re.search(r"-I\s*(\S*lib/board_[^/\s]+/include)", flags)
    if not found:
        return True  # the emulator and the tests have a glass
    header = os.path.join(PROJECT, found.group(1), "board", "identity.h")
    if not os.path.isfile(header):
        return True
    with open(header) as handle:
        text = handle.read()
    found_glass = re.search(r"#define\s+LUNOK_GLASS\s+([01])", text)
    if not found_glass:
        return True
    return found_glass.group(1) == "1"


def home_app_of_build():
    """The app the environment comes up with, read from its build flags.

    `-DLUNOK_HOME_APP=\\"home_eink\\"` is the whole of the boot's wish, and it is the one thing a disk has to agree
    with: a board whose image carries no such app comes up with a prompt and a warning in the log, which is what
    happened to the Paper when its `custom_apps` was emptied by mistake (0.178.7, found on the board the 11/11).
    """
    flags = env.GetProjectOption("build_flags", [])
    if isinstance(flags, str):
        flags = [flags]
    for flag in flags:
        text = str(flag)
        marker = "LUNOK_HOME_APP="
        if marker not in text:
            continue
        name = text.split(marker, 1)[1].strip().replace("\\", "")
        return name.strip('"')
    return ""


def wanted_apps():
    listed = option("custom_apps")
    # **A name that was asked for and is not carried says why**: `custom_apps` obeyed in silence is an image short of
    # an app that nobody notices until the board says `no such app` (0.118.3, docs/70).
    asked = bool(listed)
    if listed:
        ids = [item.strip() for item in listed.split(",") if item.strip()]
    elif option("custom_apps_in_disk", "no").lower() in ("yes", "true", "on", "1"):
        ids = sorted(os.listdir(APPS_DIR))
    else:
        return []
    excluded = set(item.strip() for item in option("custom_apps_exclude").split(",") if item.strip())
    board_id, family = board_identity()
    keep = []
    for app in ids:
        if app in excluded:
            continue
        folder = os.path.join(APPS_DIR, app)
        if not os.path.isdir(folder):
            if asked:
                print("make_disk: there is no app called %s, so it stays out" % app)
            continue
        if not board_id:
            keep.append(app)  # no board: the emulator and the tests carry them all
            continue
        try:
            with open(os.path.join(folder, "manifest.json")) as handle:
                boards = json.load(handle).get("boards", [])
        except (OSError, ValueError):
            print("make_disk: %s has no manifest this script can read, so it stays out" % app)
            continue
        if apps_of_board(boards, board_id, family):
            keep.append(app)
        elif asked:
            print("make_disk: %s names %s and not this board (%s), so it stays out"
                  % (app, ", ".join(boards) if boards else "no board", board_id))
    return keep


def rebuild():
    if os.path.abspath(DISK_DIR) == os.path.abspath(SYSTEM_DIR):
        print("make_disk: data_dir is data/ itself, nothing to assemble")
        return
    os.makedirs(DISK_DIR, exist_ok=True)
    # **The system's own content is replaced, the state is not.** What comes from
    # `data/` is code and a build must not run on an old copy of it; `data/` inside
    # the disk (`/littlefs/data/<app>/`) is what an app wrote while the emulator ran,
    # and wiping it on every `pio run` would throw away the run of the person who is
    # testing (docs/85).
    for name in sorted(os.listdir(SYSTEM_DIR)):
        if name in ("apps", "data"):
            continue  # `apps` would be a copy that goes stale; `data` is the state
        source = os.path.join(SYSTEM_DIR, name)
        target = os.path.join(DISK_DIR, name)
        if os.path.islink(target) or os.path.isfile(target):
            os.remove(target)  # a link first: `isdir` would follow it and delete what it points at
        elif os.path.isdir(target):
            shutil.rmtree(target)
        if os.path.isdir(source):
            shutil.copytree(source, target)
        else:
            shutil.copy2(source, target)
    os.makedirs(os.path.join(DISK_DIR, "data"), exist_ok=True)
    # **A board with no glass is not given what only a glass reads** (11/11): the pictures of the boot, the faces of the
    # text and the sample book are the three things nothing of that build can open —`splash.cpp`, `font.cpp` and
    # `book.cpp`, all of them inside `#if LUNOK_GLASS`—, and the first two are more than the whole LittleFS of a 4 MB
    # board —1 558 434 B and 315 805 B against 1 441 792 B—, so an image that carries them is not a tight one: it is an
    # image the tool writes with files left out and a SUCCESS printed over them (docs/70, docs/85). **A book on a board
    # with no screen is a file nobody can read**: it is 4 845 B and it goes with the other two, because a rule that
    # leaves two of the three out is a rule nobody can explain.
    left_out = 0
    if not glass_of_board():
        # **And the marks of the card of the bar are the same rule** (0.185.1): the arrows, the cross, the wheel, the circle and
        # the switch are read by `panel.cpp` and by nothing of a board with no glass.
        for name in ("res/splash", "res/fonts", "res/icons", "epub"):
            path = os.path.join(DISK_DIR, name)
            if os.path.isdir(path):
                left_out += sum(len(names) for _, _, names in os.walk(path))
                shutil.rmtree(path)
    # **And the pictures of a board with a glass go to the disk as the plane of the glass** (0.179.15): the system reads
    # a `.e4` with one copy of a row per row and no arithmetic at all —half the bytes of the BMP of the same picture—,
    # and the drawing it was made from stays in the repository and not in the image (docs/50).
    planes = 0
    saved = 0
    if glass_of_board():
        splash_dir = os.path.join(DISK_DIR, "res", "splash")
        if os.path.isdir(splash_dir):
            planes, saved = pack_the_splash(splash_dir)
    # **The folder of apps is made again every time**: an app removed from `apps/`, or one a build stops
    # carrying, has to leave the disk, or the two drift apart in silence.
    apps_dir = os.path.join(DISK_DIR, "apps")
    if os.path.islink(apps_dir) or os.path.isfile(apps_dir):
        os.remove(apps_dir)
    elif os.path.isdir(apps_dir):
        shutil.rmtree(apps_dir)
    # **A disk that carries no app has no `apps/` folder at all** (0.88.2): the folder is the door `/apps`, and a
    # door that opens on nothing is what `apps` and `ls /` were showing on the emulator. The log says `cannot list`
    # the day something asks, which is the truth of that disk (docs/70, docs/85).
    apps = wanted_apps()
    if apps:
        os.makedirs(apps_dir)
    without = apps_without()
    for app in apps:
        source = os.path.join(APPS_DIR, app)
        target = os.path.join(apps_dir, app)
        extras = without.get(app, set())
        if COPY_APPS:
            # **The screenshots do not travel to the board** (0.200.5, the owner: *«The upload of apps has to ignore the folder
            # res/shoots»*): `res/shots/` is a folder of portraits for whoever looks at the shop —nine megabytes in twenty apps, half
            # of LittleFS— and what the board has to have is the code and its icons. What is not there cannot be seen in the gallery
            # of the shop from the board, which is exactly what the shop asks of the repository when somebody opens a gallery
            # (docs/30, docs/41, docs/70). **And the decks of Card Kingdom neither**: `res/decks/` is the authoring copy; the
            # decks live on the card in `/sd/decks/` and the owner copies them there. `res/source/` is not copied either: the
            # picture an image generator gave is kept in the repository, and the app reads the two-toned face that
            # `tools/card_kingdom_faces.py` makes of it (docs/41, docs/70).
            shutil.copytree(source, target, ignore=ignore_for_app(source, extras))
        elif has_what_the_disk_leaves(source, source, extras):
            # **An app that carries screenshots, or the sources of its pictures, is linked folder by folder and without them**
            # (0.200.5): the disk links the apps to the repository so there is one source and no stale copy, and **a link is
            # followed by the image tool**—the pictures would be packed anyway—. The folder that holds what does not travel is
            # walked (the `res` of a `res/source/`), and every other folder is one link: a face written in the repository is on
            # the disk at once, without building anything (docs/30, docs/41, docs/70).
            link_around_the_leavings(source, target, source, extras)
        else:
            # Absolute on purpose: the disk is generated and never moved, and a relative target would point
            # nowhere if the disk ever gained a level —and a link that points nowhere leaves the app out of
            # the image without a word.
            os.symlink(source, target)
    # **The decks of Card Kingdom are copied to the emulator's card**: they are not in littlefs, and the emulator runs
    # them from `/sd/decks/` like a board (docs/70, docs/85).
    copy_the_decks_to_the_emulator()
    # **The file of the person that the weather app needs, at `/data` and not inside the app** (0.197.5, the owner: *«Make the
    # script that builds the image of the T5S3 and of the M5Paper have a copy of the file at /data/weather/openweather.txt and the
    # .gitignore just in case»*): `apps/weather/res/openweather.txt` is what a person writes and what the repository does not
    # keep, and the image carries it **copied** to `data/weather/`, which is `/data/weather/` on the board when there is no card
    # (when there is one, `/data` is the card and the file is the business of whoever has it in their hand).
    #
    # **It is copied and not linked**: an image with a link to the repository is not an image, and what has to come out of the build is
    # a file with the bytes inside. And **it only goes to the disk that carries the app**: the key does not travel to a board where there is nothing
    # to read it.
    carried = 0
    if "weather" in apps:
        source_file = os.path.join(APPS_DIR, "weather", "res", "openweather.txt")
        if os.path.isfile(source_file):
            weather_dir = os.path.join(DISK_DIR, "data", "weather")
            os.makedirs(weather_dir, exist_ok=True)
            shutil.copy2(source_file, os.path.join(weather_dir, "openweather.txt"))
            carried = 1
    # **The builders read `$PROJECT_DATA_DIR`, and this is what points it at this build's disk**: the project
    # has one value for every environment and the image of an environment is its own (docs/80).
    env.Replace(PROJECT_DATA_DIR=DISK_DIR)
    # The price of the disk, measured and not guessed: a person who is about to flash it wants to know how
    # many bytes, how many files and what it carries.
    files = 0
    payload = 0
    for root, dirs, names in os.walk(DISK_DIR, followlinks=True):
        for name in names:
            files += 1
            payload += os.path.getsize(os.path.join(root, name))
    if not apps:
        # **A disk of the system alone is the normal one since 0.118.3**: no board carries apps in its image, and the
        # line says which of the two empty disks it is —a board that carries none by rule, or the emulator, which has no
        # board and receives its apps with `repo install` or a card (docs/70, docs/85).
        how = "no apps: the system alone"
    elif COPY_APPS:
        how = "%d apps, copied" % len(apps)
    else:
        how = "%d apps, linked to apps/" % len(apps)
    # **The files a board with no glass was not given are said too**: a disk that is smaller than the sum of its
    # folders is a disk a person has to be able to explain, and the one who explains it is the line of the build.
    if left_out:
        how += ", %d files of the boot, of the faces and of the sample book left out (no glass)" % left_out
    if planes:
        how += ", %d splash pictures as the plane of the glass (%d B smaller)" % (planes, saved)
    # **And the key of the weather, said without saying it**: the line says the file traveled and never what is inside it.
    if carried:
        how += ", the weather config at data/weather/openweather.txt"
    print("make_disk: %s is %d B in %d files, %s" % (os.path.relpath(DISK_DIR, PROJECT), payload, files, how))
    # **A boot that names an app the disk does not carry is said here and not discovered on the board** (found on the
    # Paper the 11/11: `no such app: home_eink` at the prompt and a warning in the log, because `custom_apps` of that
    # environment had been emptied by mistake a day before). The line is a warning and not a refusal: a board with a
    # prompt is a board that works, and it is the boot of the image that has to agree with it (docs/85).
    home = home_app_of_build()
    if home and home not in apps and home != "none":
        print("make_disk: **%s comes up with '%s' and this disk carries it not**: the build is a board with a prompt "
              "and a boot nobody can obey (platformio.ini `custom_apps`, docs/85)" % (ENV_NAME, home))
    check_it_fits(files, apps)
    # **The card is not this script's** (11/11, the owner: *«take the apps off the SD for now»*): the apps of the
    # emulator are the disk's, and what the slot of a board carries is the person's. The emulator's card directory is
    # left as it is except for its `decks/`, where the repository decks are copied during the emulator build (docs/85).


def partition_bytes():
    """The size of the LittleFS partition of this environment, from its partition table."""
    table = env.GetProjectOption("board_build.partitions", "")
    path = os.path.join(PROJECT, table) if table else ""
    if not path or not os.path.isfile(path):
        return 0
    with open(path) as handle:
        for line in handle:
            line = line.split("#")[0].strip()
            if not line or line.startswith("#"):
                continue
            fields = [item.strip() for item in line.split(",")]
            if len(fields) < 5:
                continue
            name, kind, subtype, _offset, size = fields[0], fields[1], fields[2], fields[3], fields[4]
            if kind == "data" and (name == "littlefs" or subtype == "spiffs"):
                try:
                    return int(size, 16)
                except ValueError:
                    return 0
    return 0


def littlefs_tool():
    """The image builder PlatformIO installed, which is the only thing that knows whether a disk fits."""
    try:
        package = env.PioPlatform().get_package_dir("tool-mklittlefs")
    except Exception:  # the platform has no such package, or it is not installed yet
        return ""
    # **`get_package_dir` answers `None` when the package is not installed**, and it does not raise:
    # `os.path.join(None, "mklittlefs")` was a `TypeError` that stopped the build of every board on a
    # machine without the tool, after the line that says the size is not checked (found the 4/11 building
    # `atom` on a fresh machine, 4/11). The disk is still assembled; only the check is skipped.
    if not package:
        return ""
    for name in ("mklittlefs", "mklittlefs.exe"):
        path = os.path.join(package, name)
        if os.path.isfile(path):
            return path
    return ""


def check_it_fits(files, apps):
    """**A disk that does not fit is a disk the image builder empties in silence.** mklittlefs prints
    `No more free space` and `error adding file!`, leaves the file out and PlatformIO still says SUCCESS, so
    the board comes up without the app and nobody looks for the reason in the build (docs/70).

    **Measured and not guessed**: the script runs the same tool with the same numbers the platform uses —the
    size of the partition from the table, a page of `0x100` and a block of `0x1000`— into a throw-away image
    in `build/`, and reads what it says. A model of the cost of a file in LittleFS would be a guess: the
    blocks a file takes are its data rounded up plus the metadata of its commits, and that is the tool's
    arithmetic and nobody else's."""
    partition = partition_bytes()
    if partition <= 0:
        return
    tool = littlefs_tool()
    if not tool:
        print("make_disk: the image tool is not installed, so the size of this disk is not checked")
        return
    probe = os.path.join(PROJECT, "build", "disk_probe.bin")
    if os.path.exists(probe):
        os.remove(probe)
    try:
        result = subprocess.run([tool, "-c", DISK_DIR, "-s", str(partition), "-p", "256", "-b", "4096", probe],
                                capture_output=True, text=True)
        output = result.stdout + result.stderr
    except OSError as why:
        print("make_disk: the image tool could not be run (%s), so the size is not checked" % why)
        return
    finally:
        if os.path.exists(probe):
            os.remove(probe)
    dropped = output.count("error adding file!")
    if dropped == 0:
        print("make_disk: the tool takes every one of the %d files in %d B of partition, so it fits"
              % (files, partition))
        return
    print("make_disk: **this disk does not fit**: the tool leaves %d of the %d files out of %d B, so the "
          "image would be short and PlatformIO would say SUCCESS." % (dropped, files, partition))
    for line in output.splitlines():
        if "unable to open" in line or "No more free space" in line:
            print("make_disk:   %s" % line)
            break
    if "buildfs" in " ".join(TARGETS) or "uploadfs" in " ".join(TARGETS):
        if apps:
            print("make_disk: an image is being built, so this stops here: carry fewer apps with "
                  "`custom_apps = id1,id2` in %s, or give the board a bigger littlefs partition (docs/70)."
                  % ENV_NAME)
        else:
            # **A disk with no app that does not fit is the system's own content**: telling this person to carry fewer
            # apps is telling them to do the one thing they already did, which is what the ATOM's build said the 11/11
            # while its `res/splash` alone was more than its whole partition (docs/70).
            print("make_disk: an image is being built, %s carries no app, so what does not fit is the system's own "
                  "content: give the board a bigger littlefs partition or take files out of `data/` (docs/70)."
                  % ENV_NAME)
        env.Exit(1)
    print("make_disk: a firmware build does not need the disk, so this one goes on")


rebuild()
