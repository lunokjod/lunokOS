#!/usr/bin/env python3
"""The five marks of the card of the bar, **from clipart** and not by hand.

The owner said it in so many words: *«use clipart, clearly you are not
 dibuixant com ho feies l'altre dia a PaperOS»*. I tenia raó sobre d'on venien
those icons: the paper project **did not draw them by hand**, it took them from
the **Font Awesome** family —`tools/fontgen.py` rasterised its characters—
and this repository already carries a sample in `tools/make_keys.py`, which makes the
five letters of the clock with the same `fa-solid-900.ttf`.

This file does the same for the five buttons of the panel of the system:

  · **the drawing is a glyph of the clipart** —`arrow-left`, `times`, `cog`,
    `redo` and `power-off`— and the file draws none of its own;
  · **it is rasterised big and reduced in a single pass** (LANCZOS): 400 px of
    ink that fit in 80 % of the box of 448, and from there to the side of the
    key (64 px). That is what makes the edges carry the greys of the panel in
    place of a stair of pixels;
  · **the ink is one of the sixteen tones**, number 4 (68 of 255), and the paper is 15: the
    mark is a silhouette and asks for no colour of its own.

Licences: the clipart is **Font Awesome Free 5.15.4**, with its glyphs
under **SIL OFL 1.1** and the icons under **CC BY 4.0** —the credit is in the `README`
del projecte i a docs/45—.

Ús:
    python3 tools/iconart.py                  # the masters and the icons of the disk
    python3 tools/iconart.py --preview        # the contact sheet, to look at them
"""

from __future__ import annotations

import argparse
import os
import sys

try:
    from PIL import Image, ImageChops, ImageDraw, ImageFilter, ImageFont
except ImportError:  # pragma: no cover
    sys.exit("Pillow is needed:  pip install Pillow")

HERE = os.path.dirname(os.path.abspath(__file__))
# **The masters** (448 × 448) are what a person edits and what the
# repository keeps, like the drawings of the apps in `tools/icons/` (docs/45).
MASTERS = os.path.join(HERE, "icons", "system")
# **And what the system reads** is the icon beside the key of the panel.
ICONS = os.path.join(HERE, "..", "data", "res", "icons")

SIZE = 448   # the box of the master: it is rasterised big and reduced once
KEY = 64     # the side of a key of the card (panel.cpp, `kKeySide`)

# **The sixteen greys of the panel with a name**: the mark is a silhouette and asks
# for a single one for the ink and the paper.
PAPER = 15
INK = 4


def grey(level: int) -> int:
    """Un to del panell (0..15) com el byte d'un PNG de vuit bits."""
    return level * 17


# **Where the clipart lives**: Font Awesome 5 Free, the family the paper project
# took its marks from and from which this repository already takes five in
# `tools/make_keys.py`. The known paths are tried and the first one that is there is
# the one used; **if there is none the file stops**: some icons that
# change their drawing in silence the day a font is missing are worse than an error.
FONTS = (
    os.path.join(HERE, "fontawesome", "fa-solid-900.ttf"),
    "/home/sharek/mnt/node0_bak/node0/public/external/fontawesome-free-5.15.4-web/webfonts/fa-solid-900.ttf",
    "/usr/share/fonts/truetype/fontawesome/fa-solid-900.ttf",
    # **And the seventh, which is the one on this machine** (0.189.139): the codes of the house and of the other five marks are
    # the same ones in the seventh family, so a checkout that only carries this one draws the same card (docs/45).
    "/home/jrubio/code/TebimaDevices/asset/fontawesome-free-7.2.0-desktop/otfs/Font Awesome 7 Free-Solid-900.otf",
)

# **Every mark is a glyph of the clipart and a sentence that says what it means.** The code
# is the one of Font Awesome 5 and the name is the one of the family; the comment of every line
# is what is seen when the drawing is opened in an editor (docs/45).
MARKS = {
    # **The chevron and not the arrow** (0.189.33, the owner: *«the icon is horrible, look for a better one»*): the `arrow-left` of the
    # set is a shaft of two thin strokes, and a thin diagonal is the first thing an e-ink panel with four levels turns into a
    # staircase. The solid chevron is one shape of a single weight, it is read at forty pixels as well as at a hundred and
    # sixty, and it says «back» without a tail to lose (docs/45, docs/92).
    "back": (0xF104, "angle-left: the way back"),
    "close": (0xF00D, "times: the way out"),
    # **The cog of contour** (27/12/2026, the owner: *«L'icona de settings es massa fosc»*): Font Awesome has the gear in the
    # solid family only, and beside the outline sheet of a new conversation the filled cog was a dark blot on the paper of
    # the key. It is the same glyph of the same family drawn hollow —a band around its silhouette and around the hole of its
    # centre— so the seven apps that call the mark and the card keep the same drawing of lines (docs/45, docs/92).
    "settings": (0xF013, "cog: the things of the system", "solid", "outline"),
    "reboot": (0xF01E, "redo: a circle that starts again"),
    "poweroff": (0xF011, "power-off: the switch"),
    # **La lluna** (0.189.25): the board is still on, drawing current, and asleep until a key is pressed —which is neither the
    # switch of the power off nor the circle of the restart— (docs/45, docs/50).
    "deepsleep": (0xF186, "moon: the board sleeps with its keys awake"),
    # **La casa** (0.189.139, l'amo: *«un icona d'una casa per arrencar HOME APP»*): the way to the page of the start, which is
    # the one the board comes back to when the app in front goes and nothing asked for another one. `U+F015` has been the house
    # of this family since the fifth version and it is still the same address in the seventh, so the mark of the card does not
    # move the day the font does (docs/45, docs/50).
    "home": (0xF015, "house: the page of the start"),
    # **The padlock** (0.189.150, the owner: *«The "Lock" app also has to come out, in the line of icons of Home, Settings, Back and Close»*):
    # the key of the card that covers the glass, and the same address in the fifth family and in the seventh. The app
    # `device_lock` draws its own padlock with the primitives of a page (`tools/make_lock_icon.py`), which is the picture of an
    # icon of the launcher; a key of the card carries a mark of the clipart like the other seven (docs/45, docs/50).
    "lock": (0xF023, "lock: the screen is covered"),
    # **The three of the radio** (0.190.219, the owner: *«I do not know where you have taken these new buttons from but they have nothing in
    # common. Look in fontawesome»*): the Bluetooth, the wifi and the mesh are glyphs of the same clipart as the other eight, so the nine marks
    # of the card come from the same family and are recognised as a set. **The Bluetooth one is in the `brands` family and not in `solid`**
    # —Font Awesome keeps the commercial marks apart— and that is why an entry can say its family; the other two are `solid` and that is it
    # (docs/45, docs/92).
    # **The rune alone and not the badge** (0.190.219): `U+F293` is the Bluetooth inside a rounded square —the mark of the company— and on the card
    # it was left as a dark blot with a white rune inside, which has nothing to do with the rest. `U+F294` is **the rune and that is it**, so the
    # same silhouette as the cog, the house and the padlock (docs/45, docs/92).
    "bluetooth": (0xF294, "bluetooth-b: the rune of the radio", "brands"),
    "wifi": (0xF1EB, "wifi: the fan of the network"),
    # **The sight of the receiver** (1.0.13, the owner: *«Take the "Mesh" functionality out, take the Mesh icon out of the drop-down panel and put the
    # GPS one»*): `U+F05B` is `crosshairs` of the **Free** family —the ring, the four marks and the centre point—, which is exactly the shape
    # that `bar_icons::kGps` draws in the strip and `ui::draw_icon` when the board does not have the disk, so the key, the bar and the page
    # say the same (docs/45, docs/92). `location-crosshairs` (`U+F601`) would be the good sister, and it is paid: the clipart of this
    # project is the Free one and what is not there is not drawn (seen here: *«the font has no glyph for 0xf601»*).
    "gps": (0xF05B, "crosshairs: the sight of the receiver"),
    # **The two of the game** (0.192.26, the owner: *«Replace the New and Pause buttons with the corresponding icons»*): the pause and the
    # play of the three games of this system —Tetris, Snake and Mines—, which until now said a word and ate half of the
    # strip of the scoreboard. `U+F04C` is the two bars and `U+F04B` the triangle, which is the pair the whole world reads; the resumption
    # is the triangle and not another drawing, because what the button does when the game is stopped is precisely go back to it (docs/45).
    "pause": (0xF04C, "pause: the game stops where it is"),
    "play": (0xF04B, "play: the game goes on"),
    # **The square of the stop** (29/12/2026, the owner: *«afegeix un botó d'stop per parar l' LLM»*): `U+F04D` is `stop`,
    # the filled square of the clipart —the mark the whole world reads as «this stops here»—, the pair of the `pause` and
    # the `play` of the games and the key of the chat while the model is answering (docs/45, docs/92).
    "stop": (0xF04D, "stop: the square that stops what is running"),
    # **The chart of the page of the statistics** (0.192.36, the owner: *«Check the native "Stats" app of the old PaperOS … copy its
    # aesthetics»*): `chart-line` is the line that goes up inside some axes, which is what the page does —the cost of every counter— and what the
    # icon of an app of numbers has to say in a square of ninety-four. The old system had it hidden and it was opened by name, so
    # it had no drawing at all; this one is new (docs/45, docs/92).
    "stats": (0xF201, "chart-line: what every meter has cost"),
    # **The two of the drawing app** (0.192.47, the owner: *«Make a paint bucket and a big brush as an icon, using the predominant
    # aesthetics of the icons, put details on it»*): the bucket is `fill-drip` —a bucket that pours the paint and the drop that falls, which is
    # the drawing everybody reads as «fill this»— and the brush is `paint-brush`, the painter's brush with the handle and the tip, which
    # is the stroke and not the writing pen. They are marks of the system and not drawings of the app: the bar of the app calls them by name like the
    # other thirteen, so the whole set of the card and the tools of an app are the same seventeen glyphs (docs/45, docs/92).
    "bucket": (0xF576, "fill-drip: the bucket pours, and the drip says fill"),
    "brush": (0xF1FC, "paint-brush: the thick stroke of a painter"),
    # **The bin** (0.200.0, the owner: *«To the "Uninstall" button of the details view add a bin icon (inside, with the
    # label) and the title inside the button»*): the first mark of the set that says «this goes out» instead of «this goes somewhere»,
    # and he wanted it **inside the key** and not beside it. `U+F1F8` is the bin with a lid, the same single-weight silhouette as the cog, the
    # house and the padlock —a lid, a body and two handles—, which is what makes a key with the mark and the word read as the
    # same set as the others. What it takes out is not rubbish but an app, and that is why the key says `Uninstall` and the mark says
    # where it ends (docs/41, docs/45).
    "trash": (0xF1F8, "trash: what goes out goes out for good"),
    # **The thumb and the two arrows** (0.200.1, the owner: *«Make the install button clearer and with a thumbs up icon»* and
    # *«The Update button, with an update icon (I do not know, arrows up?)»*): the three keys of the card of an app of the shop
    # are the same key with three meanings, and each one carries its mark instead of three drawings of an app. `U+F164` is the thumb
    # up of all time —the gesture of «this one yes»— and `U+F102` are **two stacked chevrons**, which is the same weight as the chevron of
    # going back and is read as a rise without the thinness of the single arrow (docs/41, docs/45, docs/92).
    "forward": (0xF105, "angle-right: the way on, the chevron of `back` turned round"),
    "thumb": (0xF164, "thumbs-up: this one is wanted"),
    "upgrade": (0xF102, "angle-double-up: the app goes up a version"),
    # **The plus** (1.1.46, the owner: *«The New button also has to be an icon like the one we have used in other apps»*): the mark the agenda
    # was missing. `U+F067` is the plus of the whole world —two strokes of one weight that cross— and it is not a chevron: the New of the
    # games is the circle that starts again because there a game returns, and here it adds an event, which is what this
    # drawing says (docs/45, docs/92).
    "plus": (0xF067, "plus: one more of these"),
    # **The book of the diary** (26/12/2026, the owner: *«usa una icona de fontawesome, o l'icona de l'app reader EPUB
    # reduida»*): the key of the diary of the game is the open book of the clipart —two pages and the gutter of the
    # spine, `U+F518`—, the same family and the same weight as the cog of the settings that stands beside it. The first
    # drawing of the book was a set of lines of `ui.cpp` and at forty pixels it read as a box; the book of the reader
    # app is a drawing with a clasp, a bookmark and four tones that the ink of a key of the page cannot carry (docs/45, docs/92).
    "book": (0xF518, "book-open: the diary of the run"),
    # **The four of the chat** (26/12/2026, the owner: *«Enlloc d' un botó amb la paraula "Send" usa una icona d'una fletxa
    # cap a la dreta · Afegeix un botó icona d'un micrófon a la part esquerra · enlloc de "you:" has d'utlitzar una
    # silueta de persona en pla de foto carnet (prova amb fontawesome), Quan sigui l' LLM qui respón has de mostrar una
    # icona d'un telefon móbil»*): the arrow that sends, the microphone, the head and the shoulders of the person who
    # wrote and the phone that answered — four glyphs of the same clipart and the same weight as the marks of the card,
    # so a message reads who said it with a shape and not with a word (docs/45, docs/92).
    # **The paper plane** (27/12/2026, the owner: *«La fletxa d'enviar es massa bàsica, jo preferiria un avió de paper»*):
    # `U+F1D8` is `paper-plane`, the drawing the whole world presses to send and the one a chat asks for; the arrow of the
    # whole world said «next» and not «this goes out» (docs/45, docs/92).
    "send": (0xF1D8, "paper-plane: the message goes out"),
    "mic": (0xF130, "microphone: the voice of the person"),
    "person": (0xF007, "user: the head and the shoulders of the person who wrote"),
    # **The solid phone and not the outlined one** (26/12/2026, seen on the phone): `mobile-alt` (`U+F3CD`) is an
    # outline of two thin strokes and at 28 px beside the bold words of a bubble it read as a grey rectangle; `mobile`
    # (`U+F10B`) is the same silhouette in solid, which is the weight of the `user` of the person who wrote (docs/45, docs/92).
    "phone": (0xF10B, "mobile: the phone that answered"),
    # **The two of the list of chats** (26/12/2026, the owner: *«afegeix un botó al desplegable per esborrar i unaltre per
    # reanomenar»*): the pencil that renames (`U+F303`, `pencil-alt`) and the chevron that unfolds
    # (`U+F107`, `angle-down`). **The chevron is the sister of `angle-left`, which is already the mark of the way back** —
    # the same family, the same weight, the same drawing turned—, which is what the sketch `[+][______\/][s]` asks for
    # (docs/45, docs/92).
    "pencil": (0xF303, "pencil-alt: the name is written again"),
    "down": (0xF107, "angle-down: the list unfolds"),
    # **The robot of the answers** (27/12/2026, the owner: *«Canvia l'icona de l'LLM (un movil negre) per un de mes simpàtic»*):
    # the mobile said «a phone answered», which is the board a person is holding and not the machine on the other side;
    # `U+F544` is `robot` —the head, the two eyes and the aerial—, which is the one drawing everybody reads as «the model»
    # and is the friendlier silhouette of the set (docs/45, docs/92).
    "robot": (0xF544, "robot: the machine that answers"),
    # **The blank sheet of a new conversation** (27/12/2026, the owner: *«Canvia l'icona del "+" per una icona d'una fulla
    # en blanc, fes una ullada a fontawesome»*): `U+F15B` is `file`, the page with the corner folded and nothing written
    # on it, which is what the key of the chat does —a clean conversation, and a cross says «close» to a person who has
    # just read the three of the bar— (docs/45, docs/92).
    # **The sheet with its contour** (27/12/2026, the owner: *«La fulla negra que representa una nova conversa es massa fosca,
    # pots fer-la blanca amb vores negres?»*): the same `file` of the fifth family in its **regular** weight, which is the
    # page drawn as its edge —paper inside and a black contour— instead of a filled blot (docs/45, docs/92).
    "sheet": (0xF15B, "file: the blank sheet of a new conversation", "regular"),
}


# **The second family** (0.190.219): Font Awesome has the commercial marks in a font of their own, so the Bluetooth is not in
# `fa-solid-900.ttf` and looking for it there is a glyph that is not there. Every path is tried with its name and the mark says which family it is from.
FONTS_BRANDS = (
    os.path.join(HERE, "fontawesome", "fa-brands-400.ttf"),
    "/home/sharek/mnt/node0_bak/node0/public/external/fontawesome-free-5.15.4-web/webfonts/fa-brands-400.ttf",
    "/usr/share/fonts/truetype/fontawesome/fa-brands-400.ttf",
)

# **And the family of the outline** (27/12/2026, the owner: *«La fulla negra que representa una nova conversa es massa fosca,
# pots fer-la blanca amb vores negres?»*): the **regular** set is the same clipart drawn with a contour instead of a silhouette
# —the sheet of a new conversation is the same `file` with the paper inside—, and it is the third family of the tool. It
# carries a hundred and fifty marks and not the three thousand of the solid one: a mark that asks for the regular family and
# has no glyph there fails as loudly as one of the brands (docs/45, docs/92).
FONTS_REGULAR = (
    os.path.join(HERE, "fontawesome", "fa-regular-400.ttf"),
    "/home/sharek/mnt/node0_bak/node0/public/external/fontawesome-free-5.15.4-web/webfonts/fa-regular-400.ttf",
    "/usr/share/fonts/truetype/fontawesome/fa-regular-400.ttf",
)

# **The width of the contour of a mark of lines** (27/12/2026): pixels of the glyph of 400, which at the sixty-four of the key
# are two or three —the same weight as the outline of `fa-regular-400.ttf`— (docs/45, docs/92).
OUTLINE = 17


def the_font(family: str = "solid") -> str:
    known = {"brands": FONTS_BRANDS, "regular": FONTS_REGULAR, "solid": FONTS}
    for path in known.get(family, FONTS):
        if os.path.isfile(path):
            return path
    name = {"brands": "fa-brands-400.ttf", "regular": "fa-regular-400.ttf"}.get(family, "fa-solid-900.ttf")
    sys.exit(f"the clipart of the {family} family is not here: put {name} in tools/fontawesome/ "
             "(Font Awesome Free 5.15.4, SIL OFL 1.1)")


def glyph(code: int, px: int, family: str = "solid") -> Image.Image:
    """**The ink of the glyph and that is it**, cropped to its box. A symbol of a
    clipart family is not centred in the box of its font, and two marks put side
    by side with their boxes centred come out at two optical sizes (docs/45)."""
    face = ImageFont.truetype(the_font(family), px)
    probe = Image.new("L", (px * 2, px * 2), 0)
    ImageDraw.Draw(probe).text((px, px), chr(code), font=face, fill=255, anchor="mm")
    box = probe.getbbox()
    if box is None:
        sys.exit(f"the font has no glyph for {code:#x}")
    return probe.crop(box)


def contour(art: Image.Image) -> Image.Image:
    """**The same glyph hollow**, a band of `OUTLINE` pixels around its silhouette: the difference between the glyph
    grown and the glyph shrunk, which leaves the outline of the shape and of its holes (docs/45, docs/92)."""
    pad = OUTLINE
    big = Image.new("L", (art.width + 2 * pad, art.height + 2 * pad), 0)
    big.paste(art, (pad, pad))
    ring = ImageChops.subtract(big.filter(ImageFilter.MaxFilter(OUTLINE)), big.filter(ImageFilter.MinFilter(OUTLINE)))
    box = ring.getbbox()
    return ring.crop(box) if box is not None else ring


def draw(name: str) -> Image.Image:
    """**El mestre de 448**: the ink of the glyph, fitted to eighty per cent of
    the box and centred on paper, in one tone. The twenty per cent that is left
    is the air a key of the card needs —a mark that fills its key is a key with a
    frame of ink— and the two ends of the fourteen levels are the paper of the
    card and its ink (docs/45, docs/92)."""
    code, _, *rest = MARKS[name]
    family = "solid"
    for one in rest:
        if one in ("solid", "brands", "regular"):
            family = one
    art = glyph(code, 400, family)
    if "outline" in rest:
        art = contour(art)
    room = int(SIZE * 0.80)
    scale = min(room / art.width, room / art.height)
    art = art.resize((max(1, int(art.width * scale)), max(1, int(art.height * scale))), Image.LANCZOS)
    page = Image.new("L", (SIZE, SIZE), grey(PAPER))
    page.paste(grey(INK), ((SIZE - art.width) // 2, (SIZE - art.height) // 2), art)
    return page


def save(page: Image.Image, path: str, size: int) -> str:
    """**A single reduction** to the side that is asked for: the 448 of the clipart and
    the 64 of the key come from one LANCZOS pass, which is what gives the edges
    their greys (docs/45)."""
    os.makedirs(os.path.dirname(path), exist_ok=True)
    page.resize((size, size), Image.LANCZOS).save(path, "PNG", optimize=True)
    return path


def contact_sheet(path: str) -> str:
    """**El full de contacte**: the five marks at the size of the glass, side by
    side, so a person can see what the card of the bar will carry without a
    board in front of them (docs/85)."""
    names = list(MARKS)
    cell = KEY
    sheet = Image.new("L", (cell * len(names) + 16 * (len(names) + 1), cell + 32), grey(PAPER))
    for index, name in enumerate(names):
        icon = draw(name).resize((KEY, KEY), Image.LANCZOS)
        sheet.paste(icon, (16 + index * (cell + 16), 16))
    sheet.save(path, "PNG", optimize=True)
    return path


def main(argv: list[str]) -> int:
    parser = argparse.ArgumentParser(description="The five marks of the card of the bar.")
    parser.add_argument("--masters", default=MASTERS, help="where the 448 drawings go")
    parser.add_argument("--out", default=ICONS, help="where the icons of the disk go")
    parser.add_argument("--size", type=int, default=KEY, help="the side of an icon of the disk")
    parser.add_argument("--preview", action="store_true", help="also write a contact sheet")
    # **`--only <name>` makes a single mark again** (0.189.139): a new mark is added without regenerating the six that are
    # already on the disk and looked at by the owner —a font of another version would change their drawing without anybody
    # asking— (docs/45).
    parser.add_argument("--only", default=None, help="one mark of the set, and only it")
    args = parser.parse_args(argv)
    if args.only is not None and args.only not in MARKS:
        sys.exit(f"{args.only} is not a mark of the card: {', '.join(MARKS)}")

    for name in ([args.only] if args.only is not None else list(MARKS)):
        master = save(draw(name), os.path.join(args.masters, name + ".png"), SIZE)
        icon = save(draw(name), os.path.join(args.out, name + ".png"), args.size)
        print(f"{master}\n{icon}")
    if args.preview:
        print(contact_sheet("/tmp/iconart-sheet.png"))
    return 0


if __name__ == "__main__":
    raise SystemExit(main(sys.argv[1:]))
