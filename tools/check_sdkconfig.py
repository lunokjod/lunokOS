# **The build configuration the code assumes** (1.1.84): the pages of this system speak Latin-1, the disk of the IDF speaks UTF-8,
# and `lib/hal/include/hal/encoding.h` converts every name both ways — which is only right when the API of FatFs is
# `CONFIG_FATFS_API_ENCODING_UTF_8`. Three ways of losing that are silent, and all were found on 14/12:
#
#  * **A `sdkconfig.<env>` wins over `sdkconfig.defaults`**: an environment whose file was generated before the line existed keeps
#    `ANSI_OEM` for ever, and the card saves `cançó` as `canÃ§Ã³` while the app still shows it right —`to_latin` undoes the
#    conversion on the way back— so nothing looks broken until the card is read on a computer. The build sets it here, because it is a
#    value the code needs and not a taste of the machine (docs/70, docs/80).
#  * **A malformed line of `sdkconfig.defaults` is ignored by the generator with one warning**: a line that is neither blank nor a
#    comment nor `CONFIG_` is a setting that never lands, and the warning goes by in a configure of two hundred lines. What left
#    one was a sentence broken in two, with a line beginning with a backtick, and the long names of the card were the setting that
#    nearly went with it. This refuses it (docs/80).
#  * **A shared file without the UTF-8 choice** falls back to the IDF default, which is `ANSI_OEM`, in a fresh environment; every
#    `sdkconfig.defaults` and `sdkconfig.defaults.<env>` must carry `CONFIG_FATFS_API_ENCODING_UTF_8=y`. And a file that is not
#    UTF-8 text is refused with its name and not with a Python traceback.
#
# Run on its own:
#     python3 tools/check_sdkconfig.py            # say what is wrong, and repair every sdkconfig.<env> of the tree
#     python3 tools/check_sdkconfig.py --check    # say it and touch nothing; exit 1 when something is wrong
#
# And wired into the build as a `pre:` script, where a malformed shared file stops it and a stale `sdkconfig.<env>` is brought to the
# encoding the code needs (docs/80).

import os
import sys

KEPT_CHOICE = "CONFIG_FATFS_API_ENCODING_UTF_8=y"
OLD_CHOICE = "CONFIG_FATFS_API_ENCODING_ANSI_OEM=y"
OLD_OFF = "# CONFIG_FATFS_API_ENCODING_UTF_8 is not set"
KEPT_OFF = "# CONFIG_FATFS_API_ENCODING_ANSI_OEM is not set"


def the_shared_files(root):
    """`sdkconfig.defaults` and the ones of each board: the files a person edits, and the ones the generator reads."""
    return sorted(
        name
        for name in os.listdir(root)
        if name == "sdkconfig.defaults" or name.startswith("sdkconfig.defaults.")
    )


def the_live_files(root):
    """`sdkconfig.<env>`: the file the generator writes and then reads, and the one that wins over the defaults."""
    return sorted(
        name
        for name in os.listdir(root)
        if name.startswith("sdkconfig.") and not name.startswith("sdkconfig.defaults")
    )


def the_live_name(target):
    """The file of one environment: the build names the environment and not the file (`$PIOENV` is `lilygo-t5s3-idf`)."""
    if target is None:
        return None
    return target if target.startswith("sdkconfig.") else "sdkconfig." + target


def read_utf8(path):
    """The text of the file, or None when its bytes are not UTF-8."""
    try:
        with open(path, encoding="utf-8") as handle:
            return handle.read()
    except UnicodeDecodeError:
        return None


def malformed(text):
    """The lines of a defaults file that are not blank, not a comment and not a setting: what the generator drops."""
    found = []
    for number, line in enumerate(text.splitlines(), 1):
        stripped = line.strip()
        if not stripped or stripped.startswith("#") or stripped.startswith("CONFIG_"):
            continue
        found.append((number, stripped))
    return found


def utf8_chosen(text):
    """Whether the last choice of the FatFs API in the file is UTF-8."""
    chosen = False
    for line in text.splitlines():
        stripped = line.strip()
        if stripped == KEPT_CHOICE:
            chosen = True
        elif stripped == OLD_CHOICE or stripped == OLD_OFF:
            chosen = False
    return chosen


def with_the_utf8_choice(text):
    """The same config with the API of FatFs in UTF-8: the one line of the choice and the one of the member that goes."""
    out = []
    chosen = False
    for line in text.splitlines(True):
        stripped = line.strip()
        if stripped == OLD_CHOICE:
            out.append(line.replace(OLD_CHOICE, KEPT_CHOICE))
            chosen = True
        elif stripped == OLD_OFF:
            out.append(line.replace(OLD_OFF, KEPT_OFF))
        else:
            if stripped == KEPT_CHOICE:
                chosen = True
            out.append(line)
    if not chosen:
        if out and not out[-1].endswith(("\n", "\r")):
            out[-1] += "\n"
        out.append(KEPT_CHOICE + "\n")
    return "".join(out)


def main(argv, root, target, tell):
    """Bring the live files to UTF-8 and check the shared ones. Returns the number of lines a person has to fix."""
    check_only = "--check" in argv
    wrong = 0

    # **A board of its own, or all of them**: at the build only the environment that is being built is touched, because a
    # configure of the Paper must not rewrite the file of the T5S3 behind a build that is not running (docs/80).
    names = [the_live_name(target)] if target else the_live_files(root)
    for name in names:
        if not name.startswith("sdkconfig.") or name.startswith("sdkconfig.defaults"):
            continue
        path = os.path.join(root, name)
        if not os.path.isfile(path):
            continue

        text = read_utf8(path)
        if text is None:
            tell("%s: it is not UTF-8 text" % name)
            wrong += 1
            continue
        if KEPT_CHOICE in text and OLD_CHOICE not in text and OLD_OFF not in text:
            continue

        if check_only:
            tell("%s: the API of FatFs is not UTF-8, and hal/encoding.h converts the names as UTF-8" % name)
            wrong += 1
            continue

        # **The bytes of the file are rewritten and not regenerated**: the rest of a `sdkconfig.<env>` is what the person chose in
        # `menuconfig` and this script has no business in it (docs/80).
        with open(path, "w", encoding="utf-8") as handle:
            handle.write(with_the_utf8_choice(text))
        tell("%s: the API of FatFs is now UTF-8 (the names of the card are converted, docs/70)" % name)

    # **And the shared files, which are what a person writes by hand**: a line that is not a setting is a setting that never
    # lands, and the generator says it once in a configure of two hundred lines (docs/80).
    for name in the_shared_files(root):
        text = read_utf8(os.path.join(root, name))
        if text is None:
            tell("%s: it is not UTF-8 text" % name)
            wrong += 1
            continue
        for number, line in malformed(text):
            tell("%s: line %d is not a setting, so the generator ignores it: %s" % (name, number, line))
            wrong += 1
        if not utf8_chosen(text):
            tell("%s: it does not set %s (the IDF default is ANSI/OEM)" % (name, KEPT_CHOICE))
            wrong += 1

    if wrong == 0:
        tell("check_sdkconfig: the shared files are settings, set the UTF-8 FatFs API and are UTF-8 text")
    return wrong


if __name__ == "__main__":
    root = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
    sys.exit(1 if main(sys.argv[1:], root, None, print) else 0)
else:
    # **And at the build, like the validator of the manifests** (1.1.84): where a malformed shared file is a configure that
    # lies and a stale `sdkconfig.<env>` is a card that mangles its names. The environment is SCons' and not this file's,
    # which is why the two lines are guarded (docs/80).
    try:
        Import("env")  # noqa: F821 - SCons puts it here
    except NameError:
        pass
    else:
        # **Only the environment that is being built**: a configure of the Paper must not rewrite the file of the T5S3 behind
        # a build that is not running (docs/80).
        if main([], env.subst("$PROJECT_DIR"), env.subst("$PIOENV"), print):  # noqa: F821
            print("check_sdkconfig: fix the lines above before this build")
            env.Exit(1)  # noqa: F821
