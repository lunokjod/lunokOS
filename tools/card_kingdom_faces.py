#!/usr/bin/env python3
# =============================================================================
#  lunokOS :: tools/card_kingdom_faces.py
# =============================================================================
#  The faces of the cards of apps/card_kingdom: from the picture an image
#  generator gives (a PNG of three megabytes, in colour, with grey edges) to
#  the file the app reads.
#
#  What the app reads is two inks and nothing else
#  (`res/decks/<deck>/cards/<id>.png`): nine hundred and thirty-eight by one
#  thousand three hundred and forty pixels and **one bit a pixel**, which is
#  what a drawing of ink and paper is and what the system's decoder reads in a
#  block of a hundred and sixty kilobytes. A picture with greys comes out as a
#  dither of the panel and not as a line of ink (docs/93, docs/70).
#
#  **The picture of a card is called by the id of the card** —`bishop_tithe.png`—
#  and not by its title: `The Bishop` is the `img` line of two cards whose words
#  are not the same, and a picture of one is not the picture of the other. A
#  title that is the `img` of one card only is taken as that card.
#
#  **Every deck is a folder in `res/decks/`** in the repository: `cards.txt`,
#  `endings.txt`, `deck.json`, `README.md`, `cover.png` and the faces in
#  `cards/`; on the board a deck lives on the SD card in `/sd/decks/<id>/`. The
#  generated pictures live in `source/` and are kept in git; the prompts of the
#  cards are `prompt/<id>.txt`, one file each, and are local working files ignored
#  by git. Neither travels to a disk (`tools/make_disk.py` skips `source/` and the
#  decks themselves; docs/41, docs/70). The style template is the fenced block
#  with `{{TITLE}}` and `{{TEXT}}` in the deck's `README.md`.
#
#  Usage:
#     tools/card_kingdom_faces.py                 # every picture of the deck's source/
#     tools/card_kingdom_faces.py --deck <id>     # another deck under res/decks/
#     tools/card_kingdom_faces.py --from <dir>    # another folder of pictures
#     tools/card_kingdom_faces.py --check         # what is missing and what is wrong
#     tools/card_kingdom_faces.py --level 128     # another threshold (150 by default)
#     tools/card_kingdom_faces.py --prompts       # prompts.md: the prompt of every card, filled in
#     tools/card_kingdom_faces.py --prompt-files  # and one text file per card in prompt/
#
#  Needs Pillow, like the other drawing tools of this repository.
# =============================================================================

import argparse
import os
import sys

try:
    from PIL import Image
except ImportError:
    raise SystemExit("Pillow is needed:  pip install Pillow")

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
APP = os.path.join(ROOT, "apps", "card_kingdom")
DECKS = os.path.join(APP, "res", "decks")
DECK = "medieval_times"
RES = os.path.join(DECKS, DECK)
CARDS = os.path.join(RES, "cards")
SOURCE = os.path.join(RES, "source")

WIDTH, HEIGHT = 938, 1340


def set_deck(name):
    """A deck is a folder of res/decks/: its texts, its json, its prompts and its faces."""
    global DECK, RES, CARDS, SOURCE
    DECK = name
    RES = os.path.join(DECKS, name)
    CARDS = os.path.join(RES, "cards")
    SOURCE = os.path.join(RES, "source")
    if not os.path.isdir(RES):
        raise SystemExit("card_kingdom: there is no deck %s in %s" % (name, os.path.relpath(DECKS, ROOT)))


def title_of(words):
    """The `img` line of the deck as the card prints it: `CARD: THE BISHOP` is `The Bishop`."""
    words = words.strip()
    if words.upper().startswith("CARD:"):
        words = words[5:].strip()
    return " ".join(word[:1].upper() + word[1:].lower() for word in words.split())


def titles_of_the_deck():
    """{title: [the ids that carry it]} and the ids in the order of the deck."""
    table = {}
    ids = []
    for name in ("cards.txt", "endings.txt"):
        path = os.path.join(RES, name)
        if not os.path.isfile(path):
            continue
        key = None
        title = None
        for line in open(path, encoding="utf-8"):
            line = line.split("#", 1)[0].strip()
            if not line:
                continue
            word = line.split(None, 1)[0]
            rest = line[len(word):].strip()
            if word in ("card", "ending"):
                if key is not None:
                    ids.append(key)
                    if title is not None:
                        table.setdefault(title, []).append(key)
                key = rest.split()[0] if rest else None
                title = None
            elif word == "img" and key is not None:
                title = title_of(rest)
        if key is not None:
            ids.append(key)
            if title is not None:
                table.setdefault(title, []).append(key)
    return table, ids


def key_of(name):
    return "".join(name.split()).lower()


def prepare(source, level):
    """The picture as the app reads it: grey, the size of the card, two inks."""
    image = Image.open(source).convert("L")
    image = image.resize((WIDTH, HEIGHT), Image.LANCZOS)
    return image.point(lambda value: 0 if value < level else 255, mode="1")


def write_a_card(image, card_id):
    os.makedirs(CARDS, exist_ok=True)
    target = os.path.join(CARDS, card_id + ".png")
    image.save(target, optimize=True)
    return target, os.path.getsize(target)


def the_deck():
    """[(id, title, text)] in the order of the deck: the cards and then the endings."""
    deck = []
    for name in ("cards.txt", "endings.txt"):
        path = os.path.join(RES, name)
        if not os.path.isfile(path):
            continue
        entry = None
        for line in open(path, encoding="utf-8"):
            line = line.split("#", 1)[0].strip()
            if not line:
                continue
            word = line.split(None, 1)[0]
            rest = line[len(word):].strip()
            if word in ("card", "ending"):
                entry = {"id": rest.split()[0] if rest else "", "title": "", "text": []}
                deck.append(entry)
            elif entry is None:
                continue
            elif word == "img":
                entry["title"] = title_of(rest)
            elif word == "text":
                entry["text"].append(rest)
    for entry in deck:
        entry["text"] = " ".join(entry["text"])
    return deck


def the_template():
    """The picture style of the deck README: the fenced block with `{{TITLE}}` and `{{TEXT}}`."""
    path = os.path.join(RES, "README.md")
    body = open(path, encoding="utf-8").read()
    at = 0
    while at < len(body):
        start = body.find("```", at)
        if start < 0:
            break
        end = body.find("```", start + 3)
        if end < 0:
            break
        block = body[start + 3:end]
        first, _, rest = block.partition("\n")
        if first.strip() and first.strip().isalnum():
            block = rest
        block = block.strip("\n")
        if "{{TITLE}}" in block and "{{TEXT}}" in block:
            return block
        at = end + 3
    raise SystemExit("README.md has no prompt block with {{TITLE}} and {{TEXT}}")


def write_the_prompts():
    template = the_template()
    lines = [
        "# The prompts of the deck",
        "",
        "The picture style of `README.md` with the title and the words of every card filled in, in the order of",
        "`cards.txt` and `endings.txt`. The picture goes in `source/` under the id of the card, and",
        "`tools/card_kingdom_faces.py` turns it into the face the app reads.",
        "",
    ]
    for entry in the_deck():
        prompt = template.replace("{{TITLE}}", entry["title"]).replace("{{TEXT}}", entry["text"])
        lines += ["## `%s` — %s" % (entry["id"], entry["title"]), "", "```", prompt, "```", ""]
    path = os.path.join(RES, "prompts.md")
    open(path, "w", encoding="utf-8").write("\n".join(lines))
    print("card_kingdom: %s, %d prompts" % (os.path.relpath(path, ROOT), len(the_deck())))
    return 0


def write_the_prompt_files():
    """One text file per card in prompt/: a prompt to copy and nothing to edit."""
    template = the_template()
    folder = os.path.join(RES, "prompt")
    os.makedirs(folder, exist_ok=True)
    count = 0
    for entry in the_deck():
        # **A prompt that has been used is named `DONE_<id>.txt`** and it is not written again: the file left there is the
        # one that was answered, and the list of what is still to do is the ones without the mark.
        if os.path.isfile(os.path.join(folder, "DONE_" + entry["id"] + ".txt")):
            continue
        prompt = template.replace("{{TITLE}}", entry["title"]).replace("{{TEXT}}", entry["text"])
        open(os.path.join(folder, entry["id"] + ".txt"), "w", encoding="utf-8").write(prompt + "\n")
        count += 1
    print("card_kingdom: %s, %d prompt file(s)" % (os.path.relpath(folder, ROOT), count))
    return 0


def the_pictures(folders):
    """Every PNG of the folders that is not the icon of the app."""
    found = []
    for folder in folders:
        if not os.path.isdir(folder):
            continue
        for name in sorted(os.listdir(folder)):
            if not name.lower().endswith(".png") or not os.path.isfile(os.path.join(folder, name)):
                continue
            if name.lower().startswith("icon"):
                continue
            found.append(os.path.join(folder, name))
    return found


def run(arguments):
    table, ids = titles_of_the_deck()
    by_key = {key_of(title): cards for title, cards in table.items()}
    folders = [arguments.source] if arguments.source else [SOURCE]
    pictures = the_pictures(folders)

    if arguments.check:
        missing = sorted(card for card in ids if not os.path.isfile(os.path.join(CARDS, card + ".png")))
        print("card_kingdom: %d cards and endings, %d with a picture, %d without" %
              (len(ids), len(ids) - len(missing), len(missing)))
        if missing:
            print("card_kingdom: no picture for: %s" % ", ".join(missing))
        wrong = 0
        if os.path.isdir(CARDS):
            for name in sorted(os.listdir(CARDS)):
                path = os.path.join(CARDS, name)
                if not name.lower().endswith(".png"):
                    continue
                image = Image.open(path)
                tones = image.convert("L").getcolors(256)
                one_bit = image.mode == "1" or (image.mode == "L" and len(tones or []) <= 2)
                if image.size != (WIDTH, HEIGHT) or not one_bit:
                    print("card_kingdom: %s is %dx%d %s and %d tone(s): it must be %dx%d and two" %
                          (name, image.size[0], image.size[1], image.mode, len(tones or []), WIDTH, HEIGHT))
                    wrong += 1
        loose = [path for path in the_pictures([RES]) if os.path.basename(path).lower() != "cover.png"]
        if loose:
            print("card_kingdom: %d picture(s) in the deck folder and not in source/: %s" %
                  (len(loose), ", ".join(os.path.basename(path) for path in loose)))
        cover = os.path.join(RES, "cover.png")
        if not os.path.isfile(cover):
            print("card_kingdom: no cover.png in %s" % os.path.relpath(RES, ROOT))
            wrong += 1
        return 0 if wrong == 0 and not missing else 1

    made = 0
    for path in pictures:
        stem = os.path.splitext(os.path.basename(path))[0]
        card_id = None
        if stem.lower() in ids:
            card_id = stem.lower()
        else:
            cards = by_key.get(key_of(stem))
            if cards is not None and len(cards) == 1:
                card_id = cards[0]
            elif cards:
                print("card_kingdom: %s is the title of %d cards (%s): name the picture by the id of the card" %
                      (os.path.basename(path), len(cards), ", ".join(cards)))
                continue
        if card_id is None:
            print("card_kingdom: %s is not the id of any card" % os.path.basename(path))
            continue
        target, size = write_a_card(prepare(path, arguments.level), card_id)
        print("card_kingdom: %s -> %s (%d B)" % (os.path.basename(path), os.path.relpath(target, ROOT), size))
        made += 1
    print("card_kingdom: %d face(s) written to %s" % (made, os.path.relpath(CARDS, ROOT)))
    return 0 if made else 1


def main():
    parser = argparse.ArgumentParser(description="The faces of the cards of card_kingdom.")
    parser.add_argument("--deck", default=DECK, help="the deck under res/decks/ (medieval_times by default)")
    parser.add_argument("--from", dest="source", help="folder of the generated pictures")
    parser.add_argument("--level", type=int, default=150, help="the threshold of ink, 150 by default")
    parser.add_argument("--check", action="store_true", help="what is missing and what is wrong")
    parser.add_argument("--prompts", action="store_true", help="write prompts.md: the prompt of every card")
    parser.add_argument("--prompt-files", action="store_true", help="write one prompt file per card in prompt/")
    arguments = parser.parse_args()
    set_deck(arguments.deck)
    if arguments.prompts:
        sys.exit(write_the_prompts())
    if arguments.prompt_files:
        sys.exit(write_the_prompt_files())
    sys.exit(run(arguments))


if __name__ == "__main__":
    main()
