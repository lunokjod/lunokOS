# **The index of the repository** (1.0.6): the listing of the contents API of GitHub gives the **names** of the folders of
# `apps/` and nothing else, so a shop that wants to say «this app does not run on this board» would have to download
# forty manifests. This file is what makes it possible in **one** download: a line per app with what the judgement
# needs —the boards, the hardware and the tables— and that is it, which can be read in pieces from the board
# (`apps/index.txt`, docs/40, docs/41).
#
# The format is a TSV and not a JSON of two kilobytes because the reader of the board reads the index with `fs.read_at` and one
# line at a time, like it does with the listing of the repository:
#
#     id<TAB>title<TAB>version<TAB>boards (comes)<TAB>needs (comes)<TAB>permissions (comes)
#
# Run on its own:
#     python tools/gen_index.py            # refuse an index that is not the one the disk would make
#     python tools/gen_index.py --write    # write apps/index.txt
#
# And wired into the build as a `pre:` script, where it refuses a disk whose index disagrees with its manifests —un index
# that says the one of an app that is no longer like that is a shop that lies— (docs/80).

import json
import os
import sys

INDEX_NAME = "index.txt"


def row_of(folder, name):
    """One line of the index for an app, from its manifest."""
    with open(os.path.join(folder, "manifest.json"), encoding="utf-8") as handle:
        manifest = json.load(handle)
    cells = [
        name,
        str(manifest.get("title", name)),
        str(manifest.get("version", "")),
        ", ".join(manifest.get("boards", [])),
        ", ".join(manifest.get("needs", [])),
        ", ".join(manifest.get("permissions", [])),
    ]
    # **A tab inside a title would break the line**: the cells are what the reader splits on, so what there
    # is inside cannot be one of them (docs/40).
    return "\t".join(cell.replace("\t", " ").replace("\n", " ") for cell in cells)


def rows(apps_root):
    found = []
    for name in sorted(os.listdir(apps_root)):
        folder = os.path.join(apps_root, name)
        if os.path.isfile(os.path.join(folder, "manifest.json")):
            found.append(row_of(folder, name))
    return found


def written(apps_root):
    """The index the disk would make, as one text."""
    return "".join(row + "\n" for row in rows(apps_root))


def check(project_dir):
    """Refuses an index that is not the one the manifests of the disk make."""
    apps_root = os.path.join(project_dir, "apps")
    path = os.path.join(apps_root, INDEX_NAME)
    wanted = written(apps_root)
    try:
        with open(path, encoding="utf-8") as handle:
            have = handle.read()
    except FileNotFoundError:
        print("gen_index: apps/%s is not there (run tools/gen_index.py --write)" % INDEX_NAME)
        return False
    if have == wanted:
        return True
    want_lines = wanted.splitlines()
    have_lines = have.splitlines()
    for i, (a, b) in enumerate(zip(want_lines, have_lines)):
        if a != b:
            print("gen_index: line %d of apps/%s is not the manifest's: %s" % (i + 1, INDEX_NAME, a))
            break
    else:
        print("gen_index: apps/%s has %d line(s) and the disk makes %d" % (INDEX_NAME, len(have_lines), len(want_lines)))
    return False


def main(argv):
    root = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
    apps_root = os.path.join(root, "apps")
    path = os.path.join(apps_root, INDEX_NAME)
    if "--write" in argv:
        text = written(apps_root)
        with open(path, "w", encoding="utf-8") as handle:
            handle.write(text)
        print("gen_index: %d app(s) in apps/%s, %d bytes" % (len(text.splitlines()), INDEX_NAME, len(text)))
        return 0
    if check(root):
        print("gen_index: apps/%s agrees with the manifests" % INDEX_NAME)
        return 0
    return 1


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
else:
    # **And at the build, like the validator of the manifests**: `pre:tools/gen_index.py` in every environment, where a disk whose
    # index disagrees with its manifests is a shop that lies about every app it lists (docs/41, docs/80).
    try:
        Import("env")  # noqa: F821 - SCons puts it here
    except NameError:
        pass
    else:
        if not check(env.subst("$PROJECT_DIR")):  # noqa: F821
            print("gen_index: the index and the manifests of the apps disagree")
            env.Exit(1)  # noqa: F821
