# 46 · EPUB: the paper engine and the port to this system

This document is the **plan** for porting the EPUB reader of `OLD/PaperOS` to this system, and the
reference for each piece while it is done. It is not a summary: it is the list of features, one by one,
with the order in which they have to be done and with what this system is missing for each one.

It is read like this: **§2** says what the paper has (file by file and with which calls); **§3** is
the numbered list —`A1`, `B3`, `C7`…— and it is the one that rules; **§4** compares the two hardware and
the two Lua machines; **§5** is the order of the phases, one commit per phase.

**The paper is not the only origin of the reader**: several features come from **KOReader**
(<https://github.com/koreader/koreader>), the e-ink reader under the AGPL-3.0 like this project. It
is the source of the **configurable foot** (C18), the **refresh counter** (C19), the **overlap of
the page** (C20), the **settings of each book** (C21), the **footnotes as a popup** (C22) and the
**CSS tweaks** (C23), and its **2 125 entities** are the reference for the 250 that the tokeniser
knows (A2). The row that takes an idea from KOReader names the module it looks at.

## 1 · The two halves

The paper's EPUB **lays out nothing**: it asks the system for the page already composed and draws it. The
split, which is the owner's decision of 23/10 (*"I see that implementing the epub reader in lua gives
problems... let's do it like with the images, a render to a canvas"*), is:

| Half | What it does | Where it lives |
|---|---|---|
| **The engine** | opens the ZIP, reads the XHTML, measures the words, decides where each line goes and composes the page in a canvas | the system's C++ (`src/core/`, `src/system/`) |
| **The product** | the shelf, the index, the menus, the foot, the position of every book | the Lua app (`pos_launch.lua`, 3 959 lines) |

The contract between the two halves, which is what this port has to respect:

```
paperos.epub.open(unit, path) → book
book:chapter(href) → bytes              inflates ONE chapter into PSRAM
book:measure(from, w, h, opts) → next   counts a page without drawing it
book:page(from, w, h, opts) → surface, next, hasPicture, used, levels
book:close()
surface:draw(x, y) / width() / height() / free() / save(path)
```

**And a page says where each thing comes from** (1.1.48): every `Item` of the plan carries the byte of the chapter it came from (`at`) and
the box of it —`w` and `h`, which a word did not have until now—, so what is painted can be asked about again: which
word is under a finger (`epub.word`), which span of the book an underline is, and which lines are those of the previous page. **And the
tokeniser gives the names of the places** (`id` of any tag and `name` of an `<a>`), with the byte of its `<`: it is what makes
an index fall where it has to fall and a footnote have somewhere to go (`epub.anchor`), which did not exist until now and that is why the reader
dropped the `#fragment` of the index.

**The reading position is a byte inside the chapter.** It is not a page number: a page is
`page(from, …)` and returns `next`, and what is saved per book is `(chapter, byte)`. That is why the
tokeniser gives the offset of each word and why `measure()` exists.

## 2 · What the paper has, file by file

| File | Lines | What it does |
|---|---|---|
| `src/core/zip_archive.{h,cpp}` | 130 + 508 | The **ZIP container**: walk from the end (EOCD), central directory, local header per entry, stored (0) and deflate (8), `find` by name, `extract` with a block of the caller. It refuses by name: ZIP64, encryption, methods other than 0 or 8, names longer than 127 B, entries larger than 2 GB, and a deflate larger than its content (bomb). |
| `src/system/storage_zip_source.h` | 84 | The adapter between the ZIP and the system's memory (`readChunk` in chunks of 512 + 1). |
| `src/core/epub_html.{h,cpp}` | 242 + 773 | The **XHTML of a chapter, word by word**: the byte of each word, the block that opens it, the entities (Latin-1 included), `script`/`style`/`head`/comments wholly out, `<br>`/`<hr>` as tokens, the images with the side they float on, `b`/`i`/`sup`/`sub` with a depth counter, `<pre>` and the table markers (`<td>`, `</td>`, `</tr>`, `</table>`). |
| `src/core/epub_layout.{h,cpp}` | 105 + 836 | **One page composed inside a canvas**: the leading in pixels, the face of each block, the air before each block, the quote and figure indent, the centred figure caption, the floating images with bands so the words wrap around them, `<hr>`, the **tables as a grid** (columns counted with a probe on the same chapter), and the end of page that never splits an image or a row. Also the **measure mode**: the same arithmetic without touching a pixel or decoding an image. |
| `src/system/epub_book.{h,cpp}` | 155 + 486 | **The open book**: one chapter inflated into the big memory (ceiling 1 MB), one image in cache (ceiling 2 MB), the resolution of the `href` relative to the chapter, and the grey count of the composed page (`levels`). |
| `src/system/lua_api.cpp` (EPUB/ZIP) | ~300 | The **Lua door**: `epub.open`, `book:chapter/page/measure/close`, `zip.entries/open/extract`, and the object of an entry (`size/name/read/close`). |
| `test/native/tests_zip.cpp` | 442 | The ZIP with a toy file made by hand and blocks that the real zlib has compressed. |
| `test/native/tests_epub.cpp` + `_styles.cpp` | 718 + 184 | The layout, the blocks, the tables, the floating images and the styles. |
| `data/app/EPUB/pos_launch.lua` | **3 959** | The app: the shelf, the book, the menus, the foot, the list of readings. |
| `data/app/EPUB/EPUB.md` + `PENDENT.md` | 494 + 258 | The design and the fourteen known holes of the reader. |

## 3 · The list of features

Each row is **one thing that can be done and tested on its own**. "Today here" says what the lunokOS
has **verified in the code**, not in the roadmap.

### A · The engine (C++, inside the system)

| # | Feature | In the paper | Today here | What is needed |
|---|---|---|---|---|
| **A1** | **The ZIP container** — **done** (and the row went unre-pointed until 8/11): read the end of the file, the central directory and the local headers; a `stored` entry and a `deflate` one; search by name; take an entry out to a block of the caller; refuse ZIP64, encryption, strange methods, long names and bombs, **each one with its own word** | `zip_archive.cpp` 508 + `storage_zip_source.h` 84 | **It is there**: `lib/zip` —`Source`/`Entry`/`Archive`, **293 + 109 lines** and **7 cases** in `test/test_zip`— on a `zip::Source` that the kernel makes on `hal::IStorage` | Done, and **as its contract says**: deflate is `lib/inflate` (`stored` decompresses nothing), **nothing allocates** (the table of entries and the chapter block are the caller's, and the only memory of its own is the window of the final record, static and not on the stack), and what is refused has its code: `kNotAZip`, `kSplit`, `kZip64`, `kDirectory`, `kNoRoom`, `kBadData`, `kEncrypted`, `kMethod` and `kCrc` |
| **A2** | **The XHTML tokeniser** — **done on 7/11 (0.128.0)**, **extended on 14/12 (1.1.82)**: `lib/epub` (**451 + 2 210 lines**) and **19 cases** in `test/test_epub` | `epub_html.cpp` 773 | **There was nothing**: here there is only `lib/json`, and no XML or HTML reader | Done: words with the byte, blocks, entities, `script`/`style`/`head`/comments wholly out, `br`/`hr`, images with a side, `b`/`i`/`sup`/`sub` with a counter, `<pre>` and the four table markers. **The output is one byte per code** (Latin-1), which is what the book's face and `ttf::glyph_of` want. **And since 1.1.82**: **250 entities** instead of 118, the `href` of an `<a>` as a door (`kLink`), the **class of the block** that travels with the word, the **width and height** that an `<img>` declares, the chapter's `<style>` read as six properties (C23) and the signal `not_utf8()` when a chapter could not be read as UTF-8 |
| **A3** | **The paginator** — **done on 7/11 (0.130.0)**: `lib/epub` part 2 (`page.h` **138 lines**, `page.cpp` **646**) and **12 cases** in `test/test_layout` | `epub_layout.cpp` 836 | **It was not there**. The canvas and the metrics are: `ui::canvas_text`, `font_text_width`, `font_line_height` | Done, and **rewritten**: here there is no `IFont`/`ICanvas` with glyphs and bitmaps. A page comes out as a **plan** (words with their place, rules and photo boxes) and the kernel draws it |
| **A4** | **The signals inside a line** — **done on 7/11 (0.129.0)**: `font::Ink` (bold, italic and jump) in `lib/kernel/src/font.cpp`, `ui::canvas_text_styled` in `lib/kernel/src/ui.cpp` | `epub_layout.cpp` (`drawGlyph`, `drawRun`) | **It was not there**: `canvas_text` drew a whole string with one face and nothing else | Done: **bold is one pixel more to the right** (the glyph drawn twice, which is what a single-weight face does), **italic is a skew row by row** (a fifth of the glyph's height, from the bottom row to the top one) and **`sup`/`sub` is a third of a line up and a fifth down**, without making the line grow |
| **A5** | **The open book** — **done on 7/11 (0.131.0 and 0.133.0)**, photo included: `kernel/book.h` (**88 lines**) and `lib/kernel/src/book.cpp` (**390**), 4 cases in `test/test_book` | `epub_book.cpp` 486 | **It was not there** | Done: `open` with the adapter on `hal::IStorage`, the table of entries in the extra memory (**128** as a ceiling), `chapter(name)`/`chapter_at(i)` that inflate a chapter up to **512 KB** in the same block, `first_chapter()` (the name that looks like a chapter, C2) and `page(from, w, h, style, fonts)` with the metrics of the three faces. And since **0.133.0** the **photos**: the `href` is resolved against the chapter (`img/x.png`, `../img/x.png`), `img::read_info` says the size, `img::decode` fills a block of the page with `img::scratch_bytes` on the compressed stream block, and **a single photo in cache**. `ui::canvas_bitmap` copies it to the canvas (D4) |
| **A6** | **The grey count of a composed page** (`levels`): it walks the pixels and counts how many levels there are, which is what decides whether the page can be turned with `du` or needs a pass that erases | `levelsOf()` in `epub_book.cpp` | The concept is there (`hal::UpdateMode`, docs/50) but **no app can ask it about a page** | It will come by itself if the page is composed inside an app's canvas: the kernel already knows how to count the levels (`ui::levels_shown`) |

**The zip table is the size of the book and not of a fixed number** (8/11, 0.151.15): `zip::Archive::entries_in` reads the
record that closes the zip and says how many entries it has, and the kernel asks for exactly that table. Before they were **128
fixed** and an omnibus of one hundred works inside a single `.epub` (`100-mejores-obras.epub`, 231 MB) was refused while the books
of forty files paid the same 128. With the previous count, a book of 8 entries asks for **1,2 KB** and
the omnibus of **648** asks for **98 KB**, and the ceiling (`zip::kMaxEntries`, 4 096) only says how far this reader is willing to
walk. Measured on the board on 8/11: both open, `epub.entries()` says 8 and 648.

**And the shelf no longer leaves books out in silence** (8/11, 0.151.16): they were **24 books of 63 characters** of path
—`char names[24][64]`, one thousand five hundred bytes in the BSS— and now they are **64 books of 200 characters**, in a block of **12 800 B
of the extra memory** that is asked for **the first time** someone opens the shelf and stays for the whole session (the paths that
have been given to an app have to live longer than the call that made them). With 200 bytes there fit `/littlefs/epub/` (fifteen) and
a name of one hundred and eighty-five, more than either of the two file systems accepts. On the board: `epub.books()` gives the
**7** whole paths and `mem` says `extra memory 3053 of 4095 KB usable` with the block already taken.
| **A7** | **The discipline of limits and of the stack**: declared ceilings (chapter 1 MB, image 2 MB, name 127 B), deflate in a block of the caller (not 32 KB of its own window), decompressor tables off the stack (`loopTask` does 8 KB and the paper restarted the board twice for that) | the whole `core/` | Here `lib/inflate` already works on a block of the caller and without allocating | The rule is kept: **no function of the engine allocates**, and the big blocks go to `extra_memory` |

### A2 · What the tokeniser says, and the three tables that are a decision

`epub::Tokens` walks the chapter from the byte it is given and returns one `epub::Token` per call: **a
word** (with the `block` that opens it —only the first of the block, which is the one that pays the air and the face—, its
`class`, the byte `at` and, if it is inside a door, the `href` of the `<a>` that has it), **an image** (with
the `href` inside the zip, `at`, `after`, the side it floats on —read from `style`, `align` or `class`— and
the width and height that the book declares), **a jump** (`<br>` or `<hr>`), **a door** (`kLink`, which
opens and closes, and which is what makes some words be a link even if the `<a>` has
`<em>` inside) or **a table mark** (opens cell, closes cell, closes row, closes table, in a queue
of four: `</td><td>` are two marks in a row and with a single signal one per row would be lost).

Three tables of the file are a **decision** and not a translation of the paper:

1. **The entities**: the five of XML, the **60 of Latin-1** (`&eacute;` is `0xE9`, and that was one
day a page with `caf&eacute;` on the screen), those of punctuation and, since 1.1.82, **the 250 that a
western book really uses** —`&frac12;`, `&micro;`, `&sup2;`, `&iexcl;`, `&thorn;`,
`&percnt;`, the accents that are not Latin-1 and the Greek letters—: KOReader carries 2 125 and the
difference that is noticed in a book is these, not the two thousand. A name that is not real stays **as
it was written**, which is what whoever reads an old book wants to see.
2. **The punctuation substitutes**: the book's face is Latin-1 and the pipeline is one byte per
character, so the long dash is `-`, the quotes `“ ”` are `"`, the ellipsis is `.`, the
bullet is the middle dot `·`, the soft hyphen (`&shy;`) paints nothing and the hard space is a space. A
long line painted as `?` would be worse than a short one.
3. **The C1 range is Windows-1252 and not Latin-1**: `&#146;` is an apostrophe and `&#150;` a dash, which is what it
means in a book from the nineties; the five bytes that cp1252 does not use are `?`.

**The chapter's style sheet, in six properties** (1.1.82, C23): `read_css` reads the chapter's `<style>` and takes from them a table of rules
—tag selector, class selector or both— with
`text-align` (and its value `justify`), `text-indent`, `margin`/`margin-top`/`margin-bottom`, `font-style` and `font-weight`;
the name of the property is compared without looking at capitals. **And a full line is justified with both margins** when the
book says so: the air that is left over is shared out through the gaps **between** the words —not inside a word, and not on the line that
closes the block, where what is left over is a space and not a measurement—. An image inside the line leaves it as it was, because what
stretches there are gaps and not drawings. **The unit is what makes a measurement a measurement** (found in
the emulator): `em`, `%` or nothing is a part of the body of the letter, `px` is a pixel and `mm`/`cm` are the paper —9.2 px per
millimetre, docs/93 §2—, and before 1.1.82 any of the five was read as a pixel, so an
indent of `6mm` was painted as six pixels and nine pixels were painted as nine hundred. `rule_for` resolves the **cascade like a browser**:
a class is worth ten and a tag one, and on a tie the one that arrives later rules. A rule that says nothing about
these six takes no room, because a book has two hundred of them.

And what it does **not** do, said here so that nobody looks for it: it does no columns and no right-to-left, it does not understand
`@media` or inheritance (the rule of a `div` does not reach its `p`), and **a byte that is not UTF-8 is
treated as Latin-1** (there are books labelled one way and written another, and a single `é`
must not be a `?`) — and since 1.1.82 **the chapter says it**: `Tokens::not_utf8()` is true when it has been
necessary to fall back to Latin-1, and `epub::looks_like_junk` (what the reader asks with `epub.garbled()`) separates what is a
book from the nineties —Latin-1 and the Windows-1252 quotes are read fine and say nothing— from what is a page of signs,
which is a chapter with more than 1 % of bytes that neither of the two encodings uses as a letter: a UTF-16, a chunk of
binary. The reader says it with a line of the warning, once per chapter (`apps/reader/reader.lua`).

### A3 · A page is a plan and not a drawing (7/11, 0.130.0)

The paper composed the page **by painting** inside a canvas while it laid it out, because its canvas was one
bit and a glyph was a bitmap that it stuck there. Here the text is painted with `font::runs` and `ttf`, which are the
kernel's and know about faces, scales and ink, so the paginator computes **where** and the kernel does **what**:
`epub::layout()` fills a `Sheet` (a list of `Item`s and a **deposit of words**) and says the result.

From that three things come out, and the three are the reason:

- **measuring a page costs nothing**: it is the same list and nobody walks it (B4);
- **a page can be tested without a screen**: with a face ruler that says that every letter is six pixels and
  every line ten, the arithmetic of a line and that of a table are tested with a pencil (`test/test_layout`, 12 cases);
- and **the memory is the caller's**, as in the whole system: the list and the words, because a word of a
  chapter is a span of a buffer that does not end in zero (A7).

An `Item` is a **word** (`x`, `y`, face, scale and ink), a **rule** (the `<hr>` or the underline of a
heading) or the **box of a photo** with the `href` in the deposit. What the paginator does with them is the paper's
and with its figures: the line breaks where the word does not fit, the air of a block is a fraction of the
body's line (title 2/3, `li` 1/4, `dt` 1/2, `dd` 1/6), the floated photo has a band of 45 % of the width,
a photo that does not fit **opens a page**, and a table counts the columns with a probe before placing the
first cell.

**And a page that starts in the middle of a paragraph starts like the body of the book** (0.200.17): the tokeniser is made
at the byte where the page starts, so the `<p>` that opened the words is left behind and the first word carries no
block. The sheet cannot stay with no face or no step because of that —a step of zero is a line of zero pixels, all
the lines of the sheet painted over the first, and a box that is never filled—, and what it does is start with the body
of the book, which is what is seen from the second sheet of a chapter onwards. And **the `<hr>` of a page that ends there is not
lost**: `Token::at` of a jump is the byte of its `<` and not the one after the tag, so the next page
finds it again (`test_layout`, two cases).

And **one thing the paper did not know how to do**: the indent of a quote. There it came from the block that opened the word, and
inside a quote the block is `p` like any other, so `<blockquote><p>…</p></blockquote>` —as
books write it— never indented. Here the tokeniser **counts** the quotes, the figures and the
definitions and the `Token` carries `inset` (0.130.0).

### B · The Lua door

| # | Feature | In the paper | Today here | What is needed |
|---|---|---|---|---|
| **B1** | `epub.open(unit, path)` → book object, with the reason when it is not a book — **done on 7/11 (0.132.0)**, and **as a module and not as an object**: there is **a single open book** in the system (the chapter is half a megabyte of extra memory) | `lEpubOpen` | **It was not there** | `epub.open(path)`, `close()`, `entries()`, `name(i)`, `first_chapter()` (docs/30) |
| **B2** | `book:chapter(href)` → bytes of the chapter, and `close()` — **done on 7/11 (0.132.0)**: `epub.chapter(name)` inflates the chapter and says **how many bytes** (the app does not have to hold it in hand to read it) | `lEpubChapter` | **It was not there** | the same |
| **B3** | `book:page(from, w, h, opts)` → the composed page — **done on 7/11 (0.132.0)**: `epub.page(canvas, from, opts)` **paints inside the app's canvas** and returns `next, ended, used, has_picture` | `lEpubPage` | **It was not there** | Solved with decision **D2**: no new surface |
| **B4** | `book:measure(from, w, h, opts)` → where the page ends, without painting — **done on 7/11 (0.134.0)**: `epub.page(canvas, from, {measure = true})`, which lays out and does not paint (that is how the app goes back) | `lEpubMeasure` | **It was not there** | the same, without a canvas |
| **B5** | The options of a page: `face`, `title_face`, `small_face`, `dark` | `epubStyleFrom` | The faces are given by **number** (`ui.load_font`) and not by name | `{face = <number>, title_face = …, dark = true}`, and `paper`/`ink` according to `dark` |
| **B6** | `zip.entries(unit, path)` → the list of entries | `lZipEntries` | **It is not there** | it comes out of A1; the app reads the `container.xml` and the OPF from it |
| **B7** | `zip.open(unit, path, name)` → entry with `size()/name()/read(from,len)/close()` | `lZipOpen` + the object | **It is not there, and it will be done** (the owner's decision, 8/11): the reader does not ask for it —`epub.read` already carries the `container.xml` and the OPF— but **another app does**, and the example he gave is a **file browser**: opening a `.zip` and showing its contents is not a function of the reader. It comes out of `zip::Archive`, which is there whole | `lZipOpen` + the object on the same `Entry` |
| **B8** | `zip.extract(unit, path, name, destUnit, dest)` → one entry to a file | `lZipExtract` | **It is not there, and it will be done** (8/11, for the same reason as B7): taking a file out of a zip to a disk is what a file browser does when you "decompress"; the reader does not need it because `img::decode` reads **from memory** | `extract` is already in `zip::Archive`; the door and the passing block are missing |
| **B9** | `surface:save(path)` (the `.ics` thumbnail) | `ImageSurface::save` | **It is not there** (`ui.image_save` does not exist) | **Solved on 8/11 (0.146.0) by the short path**: the cache is made by the system (`epub.thumbnail`, C11) with a format of `lib/img` and **no surface has to be saved** |
| **B10** | `opens: "epub"` and `app.args.path`, and **the open book remembered in a `status` block** (0.200.45): a boot with no file opens what was open —on the page where it was— and the shelf is what is there when there is none | `paperos.opened_file` | **Yes** (0.120.0) | nothing |
### C · The app (Lua)

| # | Feature | In the paper | What is needed here |
|---|---|---|---|
| **C1** | **The shelf** — **done on 7/11 (0.134.0)**: `epub.books()` in the system (the `.epub` of `/epub` of the flash and of the card) and a `ui.icon_grid` in the app. **And the foot since 8/11 (0.147.0)**: the **84-row band** of a page —the paper, the line at the top and a row of words— with **the books it has on the left** and **what the centre does on the right**, and the grid with 8 rows of air above; the **strip of dots of the paper's shelf is not there on purpose**: the grid already says which page it is on (`2 / 3`) at the foot of its box and the system decided that the foot of a grid replaces the strip of dots, and two counters of the same number on one screen are one too many | the app's `shelf*` | **The app cannot list the flash** (it is in a box), and the shelf is the system's: the `epub` door gives the paths |
| **C2** | **Opening a book** — **done on 8/11 (0.142.0)**: `META-INF/container.xml` → OPF → **`dc:title`** and **`manifest`/`spine`**, read in the app with `epub.read` (B6); the `href` are resolved against the OPF's folder (`../img/x.png` → `img/x.png`) and **a file of the `spine` that the book does not carry is discarded** —and since 1.1.82 also **an `itemref` that is not text**, by its `media-type` (`application/xhtml+xml`, `text/html` or nothing), because a book that puts an image or a PDF in the `spine` is not read as a page of signs (docs/46, C23)—; if the OPF is not read or does not name a chapter that is there, the `.xhtml`/`.html`/`.htm` entries outside `META-INF/` by name order, which is what the reader did | `openBook()` | **Done**: `book::read` (its own 64 KB block, the door copies to Lua) and the OPF reader in the app; the title goes to the bar and the foot's counter (`Chapter i/n`) counts the `spine` |
| **C3** | **Turning the page** — **done on 7/11 (0.135.0)**: **with no button at all**, as the owner asks. The finger: `drag` to the left = next page, to the right = previous, upwards = **start of the chapter** (`touch.gesture`, 60 px). The keys: 1 backwards and 0 and 2 forwards, which is the same order as the fingers. ~~And since 0.140.0 the tap~~: **the tap turns nothing since 0.200.21** (the owner: *"the tap on the left or right to turn the page is a mistake... remove it, otherwise it is impossible to enter full screen or leave it with the 3 taps"*). A page that turns with a tap turns while somebody is touching for something else, and **the three taps that close the app are taps too**: what turns is the swipe (and the keys, when the page is entered), and a tap has only one job —at the foot, which opens the menu—. **And since 0.200.24 the three taps do not close the reader** (the owner: *"disable the 3 taps to close the reader epub app"*): the page asks for them with `touch.triple_tap_close(false)` and does what the system did with them minus the last step —taking away the menu or the index that is on top and bringing the bar back when the book has the whole screen—, so the book stays open and the ways out are the pinch, the three taps of the middle key and the system menu. **And since 0.141.0 the keys belong to the page only when the centre "enters" it** (the `ui.slider` door, asked for by the owner): before, the arrows are the dial's traversal —and on this page there is no widget to traverse—; the centre enters and leaves, the foot says `keys` while it lasts, and a menu or a notice take the dial and the mode | `nextPage/prevPage`, `on_tap` | Forwards is the byte the page said; **backwards** is walking the chapter with `measure` (B4). The page **has no focusable widget**, and that is why the dial is the app's and reaches `on_button` (docs/30) |
| **C4** | **The menus** `Book` (Shelf, Contents) and `View` (Full screen, Dark page / Light page) — **done on 7/11 (0.137.0)**: **and since 0.200.20 they also open with a tap at the foot**, which is the only strip of the page that does nothing with a finger and that says `menu` when it has nothing else to say: the long press of one second without moving more than twenty pixels —and which only arrives when the finger lifts— was a door only found by whoever already knew it (the owner: *"I still can't see the context menu… WHERE IS IT?"*).  `ui.menu_bar` **only while the menu is open** (a fixed widget keeps the dial and the keys stop turning pages), opened with a **long tap** and closed with another long tap, a tap outside the row or a swipe; the `Book` carries the Shelf and the `View` the two checkboxes, which are the state of the page. The **Contents** are there since 0.143.0 (C14). **And the title that drops down is the person's** (0.200.40): the `Book` first —which is where the Shelf, the Contents and the Page are— and then the one chosen the last time, because a reader that changes the dark page or the full screen twice in a row must not unfold the `View` by hand every time; from the keys it asks for the `Book` (0.145.0) | `paperos.ui.menubar` | `ui.menu_bar` is there |
| **C5** | **The foot** — **done on 7/11 (0.138.0, and remade just like the paper's on 0.138.1)**: **the 84 rows of the paper's reader** —a line at the top, `Chapter i/n - p%` on the left with the end of the chapter on the right, and **below, the strip of dots**—; `i/n` are the chapters that are seen (`.xhtml`, `.html` and `.htm` outside `META-INF`) and `p%` is of the **book**; the pages of the chapter are walked with `measure` **in the background, four per turn**, and the table of the byte where each page starts gives the number, the page where you are and **turning back without walking**; the strip is **the system's paginator**, a `ui.dots` (0.176.0): dots of 25 and 19, a stem of 3, air of 7 and the three marks of 16, 12 and 8, exactly what the foot of a list and the foot of a grid carry. The paper's `·` is a dash because the system's face is ASCII (D3) | `foot*`, `strip` | **Done in the app until 0.175.0 and in the system since 0.176.0**: the app drew its own strip of dots of 12 pixels with 6 of air and a window of 14, and it was **the second paginator** of this tree —another size and another drawing for the same widget, which is what the owner did not want—. Now it is a `ui.dots` with `pages`, `current`, `level` and `background`, and the widget makes the window of fourteen dots |
| **C6** | **The list of readings** — **done on 7/11 (0.134.0)**: one line per book `path TAB chapter TAB byte`, in **the app's data folder** (an app does not write beside the book) | `readingList*` | `fs.read`/`fs.write` on `fs.data()` |
| **C7** | **The cover as a state** — **done on 8/11 (0.144.0)**: the cover is **a photo of the book** (the item that the OPF's metadata bath names: `<meta name="cover">`, `properties="cover-image"` or an id/name with `cover`), it is drawn **centred** with `epub.picture` and **keeps its paper** (it is not inverted on the dark page); **and it is drawn as big as the page lets, also when the book's picture is smaller than the box** (the owner: *«the cover images are too small in the book»*): the cache of the shelf decodes a cover at sixty-four pixels and `load_picture_named` answered every later box with those same pixels, so the page drew the thumbnail; now a decoded picture answers only a box that comes out at the same size, and the box of a cover enlarges the picture (a copy of its rows and columns, not a mean —a plate of the text is still only made smaller, A5); **it sits before the first page of the first chapter and only there**, it is reached backwards (the swipe to the right or key 1, which is what there has been since 0.200.21) and it is left forwards. Since the first page starts at byte zero, "I am on the cover" **is saved with the position** (fourth field of `reading.txt`) and the book opens where it was left. The foot says `Cover - right to read` and the strip of dots is not there | `book.cover` | Done: `book::picture_into` + `epub.picture` in the system and the state in the app |
| **C8** | **The loading screen** — **done on 8/11 (0.140.0)**: "Opening the book..." and the name of the book in a canvas the size of the page, presented **in this turn**, and the book opens **in the next turn** (the panel only travels when the callback has finished); the path that opens the book is the same whether it comes from the shelf or from `run` | `openOnNextTurn` | Nothing from the system: the app's loop (`pending` and the first line of the turn) |
| **C9** | **The dark paper and the light one** — **done on 7/11 (0.137.0)**: `epub.page(..., {dark = true})` (the ink goes to 15 and the plates are inverted while copying them) and the app that clears the canvas to 0 and puts the foot in white; **only for the book's page**, neither the shelf nor the cover, and **it is not saved**, and the `View` menu's checkbox turns it | `dark` | Done in `book.cpp` (`page_into`), `ui::canvas_bitmap` and the app; two tests in `test_ui` |
| **C10** | **The page pass** — **done on 8/11 (0.140.0)** and **amended on 3/12 (0.200.39)**: `gl16` when the page that leaves and the one that arrives are **two-tone** —a `du` left the page below at a third of its ink and the words of the sheet that left were seen over the one that arrived (the owner: *"I can't turn the page anywhere because it does strange things"*), and `gl16` clears the sixteen levels with a single blink and the same 450 ms—, and the pass that erases (`gc16`) when not. Here there is no need to count the levels of a page: the engine paints **words, rules and plates** and nothing else, so a page with no plate is ink and paper and `epub.page` already says it with `has_picture`; the reader's flag is that of the page that is on the screen and the turn decides with the two | `turnPage()` | Done in the app: `present_page` (`ui.present('gl16')` / `ui.present('gc16')`) |
| **C11** | **The thumbnail cache** — **done on 8/11 (0.146.0)**: the cover scaled to 64 pixels and written **beside the book, hidden and with the name of the file inside**: `.<book file>.cache.ics` —with the `.epub` included, that is `/epub/.la-vaca-cega.epub.cache.ics`—, an `ICS1` of four bits per pixel, so **the same kind of file as a photo** and not a reader's trick: the cache an app writes is an image for the next one. **The system writes it** (`book::thumbnail`) because an app does not write beside the book (C6), and it is asked for with `epub.thumbnail(name[, max])` once per open book and **inside a `pcall`**. The other two rules of the paper are kept: **a cache that is already there and is whole is not written** (it is a write to the flash and the book has not changed; what the measurement says is whether the file does what the two words of its header say, and one that was left half-done by a current that went away is written again, and a write that fails **deletes** what it has left) and **the space is asked for before scaling** (below 8 KB free it is not written). **And the scaling is the average of the box and not the corner** (0.200.41): sampling the angle ate the frame and the thin lines of a drawing cover —a cover of three hundred pixels in seventy-two left the drawing as a small mark on the screen—, and **an odd width is written one column wider**, because the cache's reader refuses an odd header and the cover of `The Time Machine` could not be read | `saveThumb()` | Done: the format in `lib/img` (`ics_bytes`/`ics_header`/`ics_row`, and `ICS1` read by `img::decode`), the path and the three rules in `book::thumbnail`, the door in `epub.thumbnail`; **B9 is not needed**. **And since 0.192.38 the system makes the same cache for any photo** (`kernel::thumb` behind `fs.thumbnail`): the cover of a book and the face of a photo are the same file, in the same place, with the same three rules, and the app only says which file it draws (docs/30, docs/45) |
| **C12** | **An error is a notice** — **done on 8/11 (0.140.0)**: the book that does not open, the chapter that has no words this reader knows how to read and the page that is not composed are a **notice band** (`ui.notification_bar`) over the shelf or over the page, and the notice's card opens a **card** (`ui.dialog`) with the whole sentence; the log keeps saying it for whoever reads the console | `oops()/showError()` | Done in the app (`put_a_notice` and `show_error`); `ui.notification_bar` + `ui.dialog` were there |
| **C13** | **Two faces of the book** — **done on 8/11 (0.140.0)**: `/fonts/dejavuserif-latin1.ttf` for the body and `/fonts/dejavusans-latin1.ttf` for the titles, both from the disk and both with the Latin-1 letters (**21 360 B, 232 glyphs, 77 points and 5 contours in the largest**, made with `tools/ttf_latin1.py` from DejaVu Sans), and the system's face if they are not there; `epub.page` already took `title_face` | `bookFace` | Done in the app; the engine does not change |
| **C14** | **The book's index** — **done on 8/11 (0.143.0)**: the `nav` of EPUB 3 or the `toc.ncx` of EPUB 2 —a label and an `href`, with the `#fragment` out, and the `href` turned into a chapter of the `spine`—; two entries in the same file leave only the first, and a book that declares none **gets one made** (`Chapter k`) if it has more than one chapter. The screen: `Book → Contents`, a `ui.list` that pages itself and **rows that are widgets** (the dial walks them and the centre opens one), the row of the open chapter marked, the list opened at its page, and **the swipe turns the page of the list** —since 0.200.43 the reader does not touch any gesture while the list is on the screen: before it closed the index on every swipe, so turning the page in the list was going back to the book's page (the owner: *"When changing view, the gestures must be taken away and their own put in"*)—, and the ways out are the three taps and a long tap, **and since 1.1.50 the system's `back` key in the page's header** (docs/93 §5: a door that is not seen is not a door) | **It is not in the paper** (`PENDENT.md` step 1) | Done in the app with `epub.read`; the engine does not change |
| **C15** | **Going to a page by number** — **done on 8/11 (0.145.0)**: `Book → Page` opens **the list of the chapter's pages** (one row `Page k` for each page that the counting of C5 knows), opened at the page that is on the screen and with that row marked; the dial walks them, the centre or the finger opens one, and the reader jumps to **the byte where** that page starts with a Wash (a jump of ten pages is not a turn). **The number is walked and not written**: a field that takes a number brings the keyboard band, 581 rows of this screen, and it is slower than a list (docs/30). And since 0.145.0 **the menu opens from the keys** (a long tap of the centre, with the `Book` unfolded) so the dial can traverse it | **It is not in the paper** (step 14) | Done in the app; the engine does not change |
| **C17** | **The annotations** — **done on 11/12 (1.1.48)**: **a long press on the text opens a span and the second one closes it** —not a swipe, which is already turning the page—, and then the card of the paper reader's three doors comes out: **`Highlight`**, **`Note`** —the span with a text box and the keyboard band— or **`Cancel`**. `Book → Marks` lists what the book has marked, and the chosen row can be opened again (`Go to it`) or removed (`Delete it`). **An annotation is a span of bytes and not a box of pixels** (`from..to` of the chapter), so it survives a change of font size and another device, and the file is the app's —`/data/reader/notes/<path>`— because a book can be read-only (docs/70). The drawing is `epub.mark`: two pixels under **each word** of the span, with its gaps, and the foot says `hold the end` while it is being chosen | The paper's reader has had underlines, notes and bookmarks forever, and they are what makes a book one of study | **Nothing from the system**: the page's items already carry their byte and their box (A3), `epub.mark` and `epub.text_of` are the kernel's, and the app's module is `apps/reader/marks.lua` —the page, the card and the list— with `apps/reader/notes.lua` for the file's format. `reader.lua` reached the 98 304 B ceiling of an app file (D6) and what has been split is what can be said in one sentence |
| **C18** | **The configurable foot** — **done on 11/12 (1.1.48)**: the words of the KOReader foot that this system can say —`page`, `chapter`, `progress`, `book`, `time`— chosen with a system list with its checkbox, in the order of the table and not in the one they were chosen, and saved in `/data/reader/foot.txt` because they are the app's and not the book's. A word that has nothing to say at that moment does not come out, and the foot answers at once because a sentence is asked of `look.foot_text` (docs/46, docs/70) | The paper's reader has a configurable foot and it is the screen that is looked at always | **Nothing from the system**: `ui.list`, `ui.list_entry` and a file of the app. The module is `apps/reader/look.lua` |
| **C19** | **The refresh counter** — **done on 11/12 (1.1.48)**: a whole pass of the screen (`gc16`) every ten sheets turned, even if the page is two-tone, which is what takes away the ghost of a text after twenty pages of `gl16`. The counter counts **sheets turned and not paintings**: a card that opens and folds is not a page that has been read (docs/46, docs/50) | KOReader does it every N pages and it is what the owner asked for | Nothing: it is a number and a decision of the mode inside `present_page` |
| **C20** | **The overlap of the page** — **done on 11/12 (1.1.48)**: the new page starts **two lines before** the end of the one being read, so the thread of a paragraph is not lost because the sheet has turned. The engine is the one that says it: `epub.page(..., overlap = n)` returns a **fifth number**, the byte of the first word of the last `n` lines (`-1` when none has been asked for), and the reader only takes it if it moves the page for real —beyond `from` and before `next`— (docs/46, docs/70) | It is KOReader's `page_overlap` | `epub::Style::overlap` and `epub::Result::overlap` in the paginator: the lines are recognised by the `y` of the items, so no copy of the text is needed |
| **C21** | **The settings of a book** — **done on 11/12 (1.1.48)**: the **margin** and the **two font steps** (the body and the titles) of a book, with three choices each, in `/data/reader/books/<path>` —the same key as the annotations— and those of all in `/data/reader/layout.txt`, which is what a book that does not have its own reads. `For every book` copies the three numbers to those of all and `This book only` deletes the book's file. **And the screen is not a list of titles** (1.1.50, the owner: *"and the Layout view? why aren't they UI widgets??"*): the three numbers are **`ui.selector`** —the name on the left and the value with the arrow on the right— which open the system card (`ui.picker`), and the two destinations are **`ui.button`**, with a row and a key of 84 px (9 mm). **And they are the system's field and not a variant**: the name goes in the `dim` tone and smaller and the answer in ink, which is how `selector_draw` paints it and how all the fields of Settings look (1.1.50, docs/90; before it put `dim = 0` there and they looked like a separate widget). **And the choosing card covers the whole widgets, not halfway** (1.1.50, the owner: *"why do the dropdowns overlap?"*): it went to `(20, 160)` with 300 px of height and its border cut the first field in half; now it starts where the first field starts and reaches the foot of the page, with the same width, and it goes **inside the page's canvas as the last child** (at the root the system painted it and the page's children were left in front of it). It is what the system's settings card does. **And the card of the number is the system's `ui.picker` and not a menu** (11/12, found on the screen): a `ui.menu` marks the row where the dial is and only while the circle is on the screen, so the card of a margin showed three numbers and **did not say which one the book has**; the `picker` says the field's name at the top, marks the chosen one with a band of ink always, and it is the same widget the settings use for their hour. And the `ui.rect(..., 'gc16')` that was there to wash the paper below is no longer there: **the cards wash their own paper** since 11/12 (docs/93 §4.1). It is KOReader's `configurable.lua`, which is sixty-eight lines (docs/46, docs/70) | KOReader has the settings per book with those of all below, and it is what makes a book of poems and a manual not be read the same way | `epub.page` already takes the steps and the margin is the canvas's box: **nothing from the system is needed**. The module is the same `look.lua` |
| **C22** | **The footnotes as a popup** — **done on 14/12 (1.1.82)**: the tokeniser says the `href` of an `<a>` as a **door** (`kLink`, with a depth counter so that an `<a>` with `<em>` inside is not closed early) and the word carries it (`epub.word(x, y).link`, `Word::link`, `Item::link`). The reader's module is `apps/reader/links.lua` and it does **a single thing**: a tap on a word of a door opens what there is on the other side. **Inside the same chapter the note is read in a card** and the sheet does not move, which is what a paper book does. **And the card is not a `ui.dialog`** (found on the screen): the text of a system card stays in **six lines** —it is thought for a sentence— and a footnote spends ten of them, so the note is drawn with the usual widgets: a `ui.button` as paper with its frame and its background, a `ui.label` measured with `ui.wrap_height` and `lines = 0` so that it fits whole, and a `Close` key of 84 px (9 mm, docs/93 §5) which is where the dial goes; **a door to another chapter is a jump**, with `epub.anchor` to find the byte of the `#fragment` and the `href` resolved by the file's name when the `spine` path and the link's path do not match. `epub.anchor` **does not inflate again the chapter that is already open** (the comment said so since 1.1.48 and it did not do it): reading it again left the page pointing to a block that had just been filled | KOReader's `readerlink`, which also has a return stack | **Nothing from the system**: the `kLink` token, `epub.word().link`, `epub.anchor` and `epub.text_of` are already there; the module is `apps/reader/links.lua` and `reader.lua` only tells it which is the open chapter and how another one is opened, because the sheet is already at the 98 304 B ceiling (D6) |
| **C23** | **The CSS tweaks per book** — **the book's sheet, done on 14/12 (1.1.82)**: the chapter's `<style>` is read with `read_css` and the paginator applies it with `rule_for` (**six properties**: `text-align`, `text-indent`, `margin-top`, `margin-bottom`, `font-style` and `font-weight`; tag, class and both selectors, and the cascade by the weight of the class). **What is missing is what is a decision of the owner**: the app's table of tweaks —the air between paragraphs, the indent of all the books, the font— which KOReader has with one hundred `{id, title, css}` entries and which here would be three or four more choices on the `Layout` page (C21) | KOReader does it with crengine and 368 KB of style sheet | Done: `epub::Rule`, `epub::Css`, `read_css` and `rule_for` in `lib/epub`; the block's rule in `lib/epub/src/page.cpp`; the chapter's 24 rules and `read_the_stylesheet` in `lib/kernel/src/book.cpp` |
| **C16** | **The thumbnail in the shelf's cell** — **pending** (8/11, and it is the last thing the shelf is missing): a book's cell has to show **its cover read from the cache** —`.la-vaca-cega.epub.cache.ics`, which has been written there since 0.146.0 (C11)— and not today's `01` number. It is what the **Files** app does with the preview of a file: the icon of an item is the image of that item. **Nothing from the system is needed**: the cache **is a photo** (`ICS1`, and `ui.image` reads a file), and a cell of a `ui.icon_grid` can be an app's widget since 0.105.0 (`cells_of_the_kernel = false`, `icon_grid_cell` says where it goes) | The paper's shelf had no cells: there was the name and the unit of a book, and the thumbnail was for `Files` | The cache and its reading as a photo are already there (C11 and `lib/img`), and the system makes the face of any file (`fs.thumbnail`, 0.192.38); **the reader's shelf cell is left** and what it does if the cache is not there (today's mark, `01`). `Files` does draw the face of a photo since 0.192.38 (docs/30, docs/45) | **And the module's doors are connected before the first page of the shelf** (1.1.50): `show_shelf` calls `cells.queue_the_covers` and a boot that shows the shelf —a board with no book started— crashed with `cells.lua:43: attempt to index a nil value (upvalue 'ctx')`; in the emulator it was not seen because there was always a book remembered there. 

**A cover that does not come out says why** (8/11, 0.151.20): `book::picture_why()` is the reason why
`load_picture_named` has refused a photo, and there are seven —there is no open book, the book does not carry any
entry with that name, the entry is a folder, **the entry is N B and the block is 262 144**, the stream does not
come out of its compression, the file is not a photo this system reads, NxM is bigger than a
page of the screen, or there is no room for the file or for its pixels—. It arrives in three places: the line
`[W][BOOK]`, the refusal of `epub.picture` (which the reader writes to the console with the name) and that of `epub.thumbnail`.
Before it said `the picture … cannot be read` and nothing else, which is half an answer; the case that made it write is the
cover of `Don quijote`, which the name already says whole (`OEBPS/Images/don quijote- cervantes.png`) and which
therefore had to be one of the numbers and not a riddle.

And it was, three times in a row: the cover is **1 046 256 B** and the block was **262 144** (0.152.1); then
it was the stream's brush, which was half a megabyte and did not grow (0.152.2); and the third is the one that stays
open and is something else entirely: the data comes out whole and what refuses it is the header reader of
`lib/img` (`89504e47 0d0a1a0a` is a **PNG**, so the file is good). With the book open and nothing else there
are **2 566 863 B** of PSRAM and the photo wants some **2,1 MB** —the file and the stream—, so it fits; inside
the app it does not fit yet, because the canvas, the two faces and the book already have a part of it. The two jobs that
are left are, then, **that `lib/img` says which span of the PNG it does not understand** (and understands it) and **that a photo of a
megabyte is decompressed in spans** instead of asking for a block of its size.

**And what is no longer a riddle**: `the block of a thing is the size of the thing` (0.152.1 and 0.152.2) —the
file of a photo, its pixels and the open chapter— and the brush of a stream grows with the entry, with the new block
before the old one leaves.

**The icon and the splash, brought from the paper with the recipe that made them** (8/11, 0.151.17): the paper's
app carried `icon.icn` (the M5 format, 4 418 B) and `splash.png` (6 924 B, 420×520), and what has been
brought is **the source drawing** and **the recipe**, not the two files as they were:

| File here | What it is | Size |
|---|---|---|
| `apps/reader/res/icon-source.png` | the drawing a person edits: `OLD/PaperOS/tools/icons/EPUB.png`, greyscale | 448×448, **2 818 B** |
| `apps/reader/res/icon.png` | the icon the manifest names, made with `tools/make_icon.py` | 94×94, **1 760 B** |
| `apps/reader/res/splash.png` | the composition of `splashgen.py`: the icon at 232 px, a line, `EPUB`, `loading...` and the foot | **223 × 451, 6 217 B** (420×520 and 6 876 B until 0.179.39, which cuts it to the drawing) |

The `icon.icn` **has not been brought**: this system does not read that format and the manifest points to the PNG
(docs/40). The recipe travels as `tools/app_splash.py` —the paper's `splashgen.py` with the header from here— and it is made again with one command; **the only difference with the original is the foot**, which said
`PaperOS` and here says `lunokOS` (`--foot PaperOS` makes it the same again).

And the system **shows the drawing before loading anything** (0.151.17): the boot was split in two
halves and the image goes between them, because before the `splash` came out **after** reading the app's
file —98 304 B of mount and a read— and building the Lua machine, and meanwhile the screen said
nothing. The detail of the order is in docs/40; the app's page does not change, and the reader knows nothing about it.

**The shelf carries the covers, and the finger chooses there** (0.200.18, and with that C16 stops being a hole). Three things were
behind the same symptom —"I don't see the covers and I can't choose the book":

- **A grid of kernel cells could not be touched.** `ui.icon_grid` with `items` paints the cells itself, so
  there is no widget under the finger: the contact falls on the grid's box and the branch that asked which cell it was
  (`icon_grid_hit`) was **dead code**, because the container returns before it is reached (0.188.4). The dial did choose —the
  arrows move the `index`— and the finger did not. Now the contact asks for the cell, puts the circle on it and releasing it calls `on_pick`,
  with the same pair of moments that the dial has, and there is a case that tests it (`test_apps`).
- **And the shelf was exactly that**: a grid of `items` with the number and the title. Now the cells are the app's
  (`ui.grid_entry` with a canvas per cover and a label with the title), like the launcher's: the cache that `epub.thumbnail`
  writes since 0.146.0 is painted with `canvas:image` —an `ICS1` is a photo of this system— and a book that does not have it yet
  gets one per turn while the shelf is on the screen (open, ask the OPF for the cover, `epub.thumbnail`, close), so
  a shelf of books that nobody has opened ends up filling itself.
- **And a chapter ended and there was no door.** The foot said `chapter end` since 0.138.0 and the finger forwards did nothing:
  a book read sheet by sheet stopped at the end of every chapter and the only way to go on was to open the index. Now the sheet
  that ends opens the next chapter of the spine, and the first sheet of a chapter backwards is the last of the chapter in front.
  And the text has **twenty-four pixels of margin** on each side: the page's canvas was the whole view and the letters
  touched the border of the screen (the foot and the strip keep the whole width, which are the system's row).

**And an alarm window does not close the book** (0.200.45, the owner: *"the EPUB closes the current book when an alarm goes off"*).
A background alarm —the `battery` sample or the `meteo` one, every ten minutes— **sets the foreground page aside** and brings it back to
start when the window has closed (docs/60), and what the person has to find is the page where they were. The book's path travels
with the set-aside one and there are **two doors** that return it, and both are there on purpose:

- **The kernel gives it the file it had**: `deliver_alarms` saves `luabind::app_path()` with the set-aside one and passes it on the way back
  as `AStart::path`, which is what `power::save_session` already did for the deep sleep. It is the door that works for any app
  that opens with a file —the `editor` with its document—, and **the manifest's switches do not travel on a return**:
  `opensArgs` is the door's and not the file's, or the `editor` would come back read-only (docs/40).
- **And the reader remembers it by itself**: the open book lives in a `status` block of 256 B (`remember_the_book`), which is the session that
  the kernel saves to the card —the `state` is no good, because it is erased at every real boot and the document's name is not in it
  (docs/30)—. **Any boot with no book opens what was open, on the page where it was**, and the shelf is what is there
  when there is none: the first time, or after having gone there, which is the only door that empties the block (B10). The book is
  looked for in the list the system already gives (`epub.books`) and not on the disk: an app does not walk the flash (docs/70).

**Where it was inside the book is not saved twice**: the chapter and the byte are already in the positions file (C6), and the `status` only
says which book. The test is `test_a_window_of_an_alarm_does_not_close_the_book`, and it has been checked that it passes with **either of
the two doors alone**.

**And the book comes back without the screen knowing about it** (0.200.54, the owner: *"the EPUB puts "Opening book" every few minutes because of
the apps called by alarms … the epub should not show anything and the user would not notice anything"*). Returning to the book was not enough:
the page **was repainted whole** —the wash of `ui::attach()` and the loading page of C8— every time the `battery` said
the hour, and what the person saw was the book flickering every ten minutes. An alarm window does not paint the screen, so
**what is there is exactly the page that was set aside** and there is nothing to put in it:

- **The kernel says it**: it counts the paints of the page before and after the window (`kernel::ui::page_paints()`), it hooks the view back
  **without washing** when the number has not moved and says it with `app.args.quiet` (docs/30, docs/60). The band is not
  touched: the book's name was there and it is there. **And the counter does not rule alone** (0.200.59): a screen that had fallen asleep has nobody's
  drawing —the window has not touched it, but what is there is the last thing painted before falling asleep and `run_app` will wake it
  with a `splash::hide()` that washes the whole panel—, so the return is painted as always and the log does not say
  that the screen is still its own. Without that what was left was a screen showing nothing but paper until the person touched it.
- **And the file does half of what is its job**: with `quiet`, `open_book` **composes the whole page and does not present it** —the buffer has to
  say the truth, or the first touch would compose a hole— and when it finishes it throws away the damage with `ui.forget_damage()`, which is what makes
  the loop's `ui.present()` (every 50 ms) not pay any pass. It skips the loading page (`pending` direct, docs/46 C8) and
  the foot and the strip do not say again what they already say: the chapter's count starts from zero and would have painted a `0%` on top of
  the `21%` that is on the screen. **The silence ends with the first gesture or the first key**, and then the foot says the right number.
- **If the shelf is what comes back** (a book that does not open, or none remembered) the same happens: `show_shelf(why, silent)`
  builds the grid so the finger has something to press and **does not present it either** —and when it finishes the damage is thrown away the same—, so
  a person browsing the shelf does not see it flicker every ten minutes.

The test of all this is the same `test_a_window_of_an_alarm_does_not_close_the_book`, which since 0.200.54 also checks that
the counter of paints **does not move** during the whole window and the return.

### D · What the system still does not have and the EPUB asks for

| # | What | Why the EPUB needs it | Size |
|---|---|---|---|
| **D1** | **The full screen** — **done on 7/11 (0.136.0)**: `ui.full_screen(true/false)` in the system (the bar leaves, the view goes to 540 × 960 from row 0, and the app receives `on_resize`); **the three taps are the system's** and it takes them from the queue before the app reads them; and an app that ends gives the screen back by itself (the right way or through an error) | The paper's reader has `paperos.fullscreen` and without it loses 48 rows and the two-tap gesture | Done: `make_view` in `lib/kernel/src/ui.cpp` (a single function makes the full view and the one below the bar), `bar::show`, `touch::take_gesture_of` and the four app endings of `shell.cpp` (the close, the death between turns, the death on the first turn and the window of an alarm) |
| **D2** | **How the page comes back** — **decided on 7/11 (0.132.0)**: **inside an app's canvas** (`epub.page(canvas, from, opts)`) | It is the decision with less code: here the view is already a canvas and `free()` or a new type would not be needed | 0 new types: `ui::canvas_book_page` walks the plan and paints it |
| **D3** | **Faces with accents** — **solved on 7/11 (0.127.0)**: the drawing of a text asked the face only for the codes below `0x7F` and now it asks it for **any byte**; the book's face is `/fonts/dejavuserif-latin1.ttf` (**23 856 B, 232 glyphs**) | A book in Catalan is full of `à è í ò ú ç · " " — …`; the whole text pipeline is **one byte per character** (`ttf::glyph_of(face, uint8_t code)`) | Done with `tools/ttf_latin1.py`, which trims the DejaVu Serif and **flattens the glyphs made of pieces** (the reader refuses a glyph assembled from spans: 55 composed glyphs, the largest of 85 points and 5 contours). The tokeniser converting UTF-8 → one byte is left (phase 2); the **three system faces are still ASCII** |
| **D4** | **Painting a block of pixels in a canvas** — **done on 7/11 (0.133.0)**: `ui::canvas_bitmap(slot, x, y, w, h, bits, stride, mode)`, four bits per pixel, which is what `img::decode` and the canvas speak | The book's images come out of the ZIP to memory and `canvas_image` reads a **file** | Done: a photo is a **copy** and not a conversion |
| **D5** | **The text with emphasis** (A4) — **done on 7/11 (0.129.0)**: `font::Ink` in both text pipelines (outlines and bits) and `canvas_text_styled` | Bold and italic are on the paper's list of features | Done in `lib/kernel/src/font.cpp` and `lib/kernel/src/ui.cpp`; four cases in `test/test_font` count the rectangles |
| **D6** | **The size of the app** — **solved on 8/11 (0.148.0 and 0.149.0) from both sides**: **`require`** (0.148.0, an app in more than one file, each with its own chunk and its own ceiling, with the policy of the name in the kernel) **and the ceiling of a file at 98 304 B** (0.149.0, it was 65 536); **the reader is four files** —`reader.lua` **49 215 B** and **101 locals**, `chapters.lua` 8 722, `notice.lua` 3 609 and `library.lua` 2 865, so **64 411 B** in total and the largest with **49 089 B** of margin— | The app does not fit and cannot be split into modules | Done: `require(name)` + `package.loaded` in `lib/luabind`, the policy in `fs_ops.cpp`, and `kSourceCap` at 98 304. **And the module catches up with the entry** (1.2.11): `kModuleCap` was 65 536 B and `tile_anchors.lua` of `dungeon_o_clock` (65 641 B) did not fit and died saying the path did not fit; now a module has the same ceiling —98 304 B— and `require` asks `module_size` first and takes the block of the text, as `read_source` does. **And the tiles of `dungeon_o_clock` took the other road** (1.2.12, the owner: *«els tile anchors van dins del paquet de tilesets»*): the box `w, h, ax, ay` of every sprite is the directory entry of its `TPK2` version 2 pack, `ui.sprite_box(path)` answers it, and `tile_anchors.lua` is 3 412 B of names and caches instead of 65 641 B of tables (docs/30, docs/75). **What has not been split** (and why) is in docs/75: the page, the counting, the foot, the lists and the menu share the app's state and splitting them means a state table that touches every line —a job of its own turn, with the tests running, if it is ever needed— **and a module that is not there does not kill the app** (1.1.50, the owner: *"now check the reader epub. it does not start"*): the eight `require` at the top of `reader.lua` are asked **one by one with their answer** (`pcall`), and what is missing is said on the screen and in the console (`reader: missing module(s), this page cannot read: look notes …`) and the app ends: before, a disk with the entry changed and the modules not —what an update that has only copied one file leaves— died inside the first `require`, before the first line that draws anything, with the splash on the screen forever and no word of why. The case `test_a_reader_without_its_modules_says_which_ones_and_ends` measures it |
| **D7** | **The settings of an app** (`prefs`) | The paper saves the last book and the unit there | A file in the app's `/cfg`: nothing from the system. **Accepted by the owner on 8/11** |

## 4 · The two hardware, and the two Lua machines

| Thing | Paper | Here | What it means for the port |
|---|---|---|---|
| Screen | 540 × 960 | 540 × 960 (D1, done: the bar leaves when the app asks for it) | no difference while the reader has the full screen |
| The paper's text box | 508 × 801 | 500 × ~800 | the layout adapts by itself: everything comes from arguments |
| Faces | **six, one bit, all in bold**, from 16 to 70 px | **TTF of outlines** with advance per glyph; the system's still printed ASCII, and the book's with Latin-1 | A4 (emphasis); D3 is already there for the book's face |
| Faces per app | — | **3** (`kMaxFaces`) | body + title + (nothing else): the paper's app uses two |
| Big memory | PSRAM, chapter 1 MB, image 2 MB | `pal::extra_memory()`, **4 MB on the Paper** | A5 |
| Lua machine | 128 KB, 400 000 instructions per callback | **4 MB on the Paper** (its ceiling says so), 128 KB on the ATOM | the background page counting may not be needed; it is measured |
| Deflate | `core/deflate.h` | `lib/inflate` (raw, zlib, crc32) | A1 is **less** work than in the paper |
| Images | from a file (it has to be extracted) | **`img::decode` from memory** | B8 is not needed for the covers: they are decoded from the block |

## 5 · The phases, and what each one has to prove

| Phase | What is done | What is left proven |
|---|---|---|
| **1** | **`lib/zip`** (A1) and its adapter | A toy zip made by hand, a `stored`, a real `deflate`, a long name, an encrypted entry and a ZIP64 one refused with its sentence |
| **2** | **`lib/epub`, the tokeniser** (A2) — **done on 7/11 (0.128.0)** | Words with the byte, blocks, entities (including `&eacute;` and the C1 range), `script`/`style`/`head` out, `br`/`hr` (two in a row), images with the three sides, `b`/`i`/`sup`/`sub` nested, `<pre>` and the four table marks: **12 cases** |
| **3** | **The faces with Latin-1 (D3, done on 7/11) and the text with emphasis (D5, done on 7/11)** | `à` is painted (done: 54 px against 75 px on a test line, and the ink of the accent above the letter); a bold is one pixel wider and the line does not get longer; an italic skews from the top row to the bottom one; a `sup` goes up a third of a line |
| **4** | **The paginator** (A3) — **done on 7/11 (0.130.0)** | The lines with the advance of each word (a ruler face in the test), the air of each block and its face, the quote indent, the centred foot, the floated image with a band, the one that does not fit which opens a page, the grid of a two-column table and the underlined heading, the end of page that says the byte and a page that continues **from that byte**: 12 cases |
| **5** | **The book** (A5) — **done on 7/11 (0.131.0)**, and the photo's cache since 0.146.0 (C11) —, the image in a canvas (D4) and the greys (A6) | A toy `.epub` **written to the test's disk** and opened by the real path (file → zip → chapter → tokeniser → paginator with the book's face), a chapter inflated of 512 KB, a page from a byte and the one that starts at that byte: **4 cases** || **6** | **The Lua door** (B1–B8) | The same tests, but from a script: `run epub-probe` |
| **7** | **The full screen** (D1) — **done on 7/11 (0.136.0)** | The view goes to 540 × 960 from row 0, the bar is not painted, three taps give it back (the system hears them and not the app, except for the reader, which asks for them since 0.200.24 and gives them back itself) and an app that ends gives the screen back |
| **8** | **The whole app** (C1–C13) | The shelf, an open book, a page turned, the position saved and resumed |

Each phase is a commit with its version, the tests written and, if they can be run, the numbers
measured. Phases 1 to 6 do not touch the app; 8 is the one with the size problem (D6).

## 6 · The decisions that are the owner's

1. **The size of the apps** (D6): **solved on 8/11** — `require` (0.148.0) and the ceiling of a file at **98 304 B**
   (0.149.0), and the reader split into **four files** (`reader.lua` 49 215 B, `chapters.lua`, `notice.lua` and
   `library.lua`). What is left is, if it were needed, the shared state in a table (docs/75).
2. **How the page comes back** (D2): a surface object or composing inside an app's canvas.
3. **The full screen** (D1): **done on 7/11 (0.136.0)** — the app asks for it with `ui.full_screen(true)`, three taps undo it and the system hears them (the reader asks for them since 0.200.24: it reads them, and what they do is bring the bar back and not close the book). **The reader does not ask for it when opening** (corrected on 8/11, 0.151.11): it is the `Full screen` entry of the book's menu (C4), like in the paper's reader, and the boot lives under the bar like any other app. Asking for it at boot made the system remake the canvas and wash the whole page before the app had drawn anything, and the reader's start was **two paintings of the whole screen in a row** — the second left the panel mute (measured on 8/11, docs/50).
4. **The accents** (D3): **decided on 7/11 (0.127.0)**: the book's face is Latin and the three of the system
   have not been touched, because changing them changes what everybody sees and it is not needed for the reader. If the owner wants them
   Latin, it is one tool command per file (`tools/ttf_latin1.py`).
5. **The thumbnail cache** (C11): **solved on 8/11 (0.146.0) without `ui.image_save`** — the system writes it
   (`book::thumbnail`) and the format lives in `lib/img`, because an app does not write beside the book and a function to
   save surfaces was not asked for by anything else.
6. **The order of all that is left, said by the owner on 8/11** (and it is what rules now):
   1. **the embedded fonts** of the EPUB, TTF and WOFF (it was one of the "not carried" of §7);
   2. **the fixed-layout EPUB** (`fixed-layout`);
   3. **SVG** as an image;
   4. **the fourteen layout holes**, and of these **we will talk at the very end** ("we'll talk when all this
      is finished", literally).
   And separately: **B7 and B8** (the `zip` doors) **will be done** even if the reader does not ask for them, because
   another app wants them —a **file browser** opening a `.zip`—; **D7** (`prefs` of the app) stays accepted; and the
   **verification on the screen and the running of the tests** are not asked for now: they are asked again **at the end of
   the development of the EPUB app**.

## 7 · What stays out, and what the owner has asked to be added

- **DRM** (Adobe, LCP): it is not compression, it is another problem. It is refused by name, like in the paper.
- **ZIP64**: a book that needs it does not fit on this board.
- **The embedded fonts of the EPUB** — **done on 8/11 (0.150.0)**: the book that carries its font is read
  with its font. The whole path: `lib/ttf` opens the **WOFF** (the 44-byte cape, the directory of twenty per table and
  the **zlib** tables that are recomposed into an sfnt, with `totalSfntSize` as a ceiling), `kernel::book::font` takes
  the zip entry out and says **why** it cannot when it cannot (a `WOFF2` is Brotli and there is none here, a face of more than
  128 KB, a table that does not come out of its compression), `ui::font_load_bytes` makes it a face of the app's three, and the
  door is `epub.font(name)`. In the app, `chapters.lua` takes from the manifest the `item` of type font and the first is the
  **body**; the disk's font comes back when the book is closed. **What is said and not done**: a book that declares two
  only uses the first, because the three face places of an app are three and the disk wants two (docs/30, docs/75).
- **The fixed-layout EPUB** (`fixed-layout`): **it is done** (8/11), after the fonts. The page of a book
  like that is an image with a size and not a text that is shared out, so it changes the engine of the page and not the reader.
- **SVG** as an image: **it is done** (8/11), after the fixed layout. Neither of the two systems reads it and it is a
  vector drawing, not a bitmap: `lib/img` has to learn from it the paths and the shapes that a book uses.
- The fourteen holes that the paper already has listed in its `PENDENT.md` (CSS, justification, hyphenation,
  vertical text…) **are not regressions**: they are carried as they are, and **the owner wants them closed at the very end**
  (8/11: "we'll talk when all this is finished"), with their own list.
