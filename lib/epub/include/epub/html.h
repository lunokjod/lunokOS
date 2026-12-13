// **The XHTML of a chapter, word by word and with the byte of each word** (docs/46, A2).
//
// A book is read a page at a time and a page has to start **exactly** where the one before it ended, because
// the position of a reader is a byte inside a chapter and not a page number. So the writer of the pages walks
// the chapter and this file hands it one token at a time, each one with the byte it starts at.
//
// **What a token is**: a word (with the block that opens it, and the ink it is in), a picture (with the entry
// inside the zip and the side it floats to), a line end or a rule (`<br>`, `<hr>`), or one of the four marks
// of the grid of a table. And what is not a token at all: a `<script>`, a `<style>`, a `<head>` and a comment
// are skipped whole, because a book carries a page of JavaScript in front of every chapter and none of it is a
// paragraph.
//
// **The text comes out as ONE BYTE PER CODE**, which is the one decision of this file that the paper project
// did differently. There, a word kept the UTF-8 the book was written in and the layout turned it into a glyph
// when it painted. Here the face of this system carries **Latin-1** —`tools/ttf_latin1.py` cuts it that way—
// and the whole pipeline of text is one byte per character (`ttf::glyph_of(face, uint8_t code)`), so the
// turning happens once, here, where the chapter is already being walked byte by byte:
//
//   - `&eacute;`, `&#233;` and a raw `é` of the file all become the byte `0xE9`;
//   - the punctuation Latin-1 does not have becomes the letter that stands for it —`—` is `-`, `“` is `"`,
//     `…` is `.`, `•` is `·`—, because a dash painted as a question mark is worse than a short dash;
//   - a code the face cannot carry at all is `?`, and that is said once instead of silently.
//
// **Nothing here allocates and nothing here reads a file.** The bytes of the chapter are the caller's —the
// system inflated the entry into the memory it chose— and the buffers of the reader are in the object, which
// is what makes this a piece of C++11 with no board and no filesystem in it, provable on the computer
// (docs/46, A7). `text`, `href` and `block` point inside this object and are valid **until the next call to
// `next()`**: whoever keeps one copies it.
#ifndef LUNOK_EPUB_HTML_H
#define LUNOK_EPUB_HTML_H

#include <stdint.h>

namespace epub {

// **What came out of the chapter**, and the four marks a table is made of.
struct Token {
  enum Kind : uint8_t {
    kWord = 0,  // a word: `text`, `block`, `bold`, `italic`, `rise`
    kPicture,   // an image: `href`, `floats`, `right_side`
    kBreak,     // `<br>` (a line ends) or `<hr>` (`rule`)
    kCell,      // one of the four marks of a table
    kAnchor,    // a name a link, an index entry or a note points at (`id`, or `name` of an `<a>`)
    kLink,      // `<a href>`: the words between it and its `</a>` are the door
  };

  // **The grid of a table** (24/10): a word knows the block it lives in (`td`), and that is not enough —two
  // cells one after the other are the same block, so a page cannot tell where one ends and the next begins—.
  // These four marks are where a cell and a row begin and end.
  enum Cell : uint8_t {
    kCellOpen = 0,  // `<td>` or `<th>`: a cell starts here
    kCellClose,     // `</td>` or `</th>`: its words are over
    kRowClose,      // `</tr>`: the row is full
    kTableClose,    // `</table>`: the grid is over
  };

  Kind kind = kWord;

  const char* text = nullptr;   // word: the bytes, one per code
  int32_t text_len = 0;
  const char* href = nullptr;   // picture: the entry inside the zip
  int32_t href_len = 0;
  const char* block = nullptr;  // word: the block that opens it, or nullptr
  int32_t block_len = 0;
  // **La classe del bloc** (1.1.82): the `class` of the block that opens the word, which is the half of a selector that the
  // small stylesheet of a book needs (`p.para { text-indent: 1.2em }`). Nullptr when there is none, and twenty-four bytes
  // because a class of this system is a name and not a sentence (docs/46, A2).
  const char* klass = nullptr;
  int32_t klass_len = 0;

  int32_t at = 0;     // word, anchor: its first byte. Picture, break: its `<`
  int32_t after = 0;  // picture: the byte after its tag

  bool floats = false;      // picture: the book wants it beside the words
  bool right_side = false;  // picture: it floats to the right
  // **The size the book asks for** (1.1.82): `width` and `height` of an `<img>`, in pixels, or zero when the book does not
  // say. A chapter mark that the book writes as a hundred and twenty pixels is that and not half a page, and what does not say it
  // measure it from the file as always (docs/46, A3).
  int16_t want_w = 0;
  int16_t want_h = 0;
  bool closing = false;     // link: it is the `</a>` and not the `<a>`
  bool rule = false;        // break: it is an `<hr>` and not a `<br>`
  Cell cell = kCellOpen;    // cell: which mark it is
  bool header = false;      // cell: it is a `<th>` and not a `<td>`

  // **The ink inside a line** (24/10): what the book says, and nothing else. What a page does with a bold or
  // an italic is the page's business —the faces of this system have no bold and no italic of their own, so
  // the page thickens and slants them itself— and `rise` is `sup` (-1) and `sub` (+1).
  bool bold = false;
  bool italic = false;
  int8_t rise = 0;

  // **The word is inside a quotation, a figure or a definition** (0.130.0): a page insets those and not the
  // paragraphs they hold, and the block that opened the word cannot say it —the paragraph inside a quotation
  // opens a `p` like any other—.
  bool inset = false;
};

// **An anchor** (1.1.48, docs/46 C14): the name a book hangs on a `<p id="cap3">` or an `<a name="nota7">`, given as a token
// of its own with the byte of its `<`. It is the piece that a table of contents, a note at the foot of a page and an internal
// link need: without it an index can only say «the first sheet of this file» and a note has nowhere to go (docs/46, docs/70).

// **The reader of one chapter.** It starts at the byte `from` —which is what a page saves— and walks forward;
// every call to `next()` gives one token and advances, and at the end of the chapter it says false and keeps
// saying false.
class Tokens {
 public:
  // A longer word is **cut and not lost**: a word of two hundred bytes in a book with no spaces is a book
  // that was written badly, and a page that disappears because of it is worse.
  static const int32_t kMaxWord = 128;
  // The entry of a picture, which is a path inside the zip and not a URL: a hundred and sixty bytes is a name
  // of a folder and a file, and the ones longer than that are refused by name by the zip reader too.
  static const int32_t kMaxHref = 160;
  // **The name of an anchor**: the `id` of a heading or the `name` of an `<a>`, which in a book of the nineties is `cap03` and
  // in one of today `epub:type-index-2`. Sixty-four bytes is what a name of this system can be inside a page.
  static const int32_t kMaxAnchor = 64;

  Tokens(const char* data, int32_t size, int32_t from = 0);

  // The next token. False when the chapter ends.
  bool next(Token& out);

  // **The byte the reader is at**: the offset a page saves, and the one the next page starts at.
  int32_t position() const { return pos_; }

  // **If the chapter is not UTF-8** (1.1.82): a byte that is not the start of a well-formed sequence is taken as Latin-1, which
  // is what a book of the nineties is, and the reader has to be able to say it instead of drawing rubbish in silence (docs/46, A2).
  bool not_utf8() const { return not_utf8_; }

  // **The chapter itself**, so that a second reader can walk it from anywhere. A table needs to know how many
  // columns it has **before** the first cell is painted —the width of a cell is the width of the page divided
  // by the columns— and the row is already arriving; a probe over the same bytes, from here, is the cheapest
  // way to ask.
  const char* data() const { return data_; }
  int32_t size() const { return size_; }

 private:
  // One `<td>`/`</td>`/`</tr>`/`</table>` waiting to be handed on.
  struct Mark {
    Token::Cell kind;
    bool header;
    int32_t at;
  };

  char peek() const;
  void handle_tag();
  bool take_word(Token& out);
  void start_word(int32_t at);
  void append_byte(char c);
  void append_code(uint32_t code);
  void entity();
  void picture_from_tag(const char* raw, int32_t raw_len);
  void push_mark(Token::Cell kind, bool header, int32_t at);
  void push_anchor(const char* name, int32_t at);
  void push_link(const char* href, int32_t at, bool closing);

  const char* data_;
  int32_t size_;
  int32_t pos_;

  int32_t tag_at_;  // where the tag being read opened
  bool in_tag_;
  char tag_[256];
  int32_t tag_len_;
  const char* skip_;  // "script", "style", "head" or "comment", or nullptr
  char tail_[16];
  int32_t tail_len_;

  char word_[kMaxWord];
  int32_t word_len_;
  int32_t word_at_;
  char word_block_[16];
  int32_t word_block_len_;
  char word_klass_[24];
  int32_t word_klass_len_;
  bool word_bold_;
  bool word_italic_;
  int8_t word_rise_;
  bool word_inset_;

  // **How deep the reader is inside `b`, `i`, `sup` and `sub`**. A count and not a flag: a book nests them
  // (`<b>saying <i>this</i></b>`) and a flag that one closing tag clears leaves the rest of the paragraph in
  // the wrong ink.
  int32_t bold_;
  int32_t italic_;
  int32_t sup_;
  int32_t sub_;

  // **How deep the word is inside a quotation, a figure or a definition** (0.130.0), counted the same way and
  // for the same reason: a `<blockquote>` holds paragraphs, and the paragraph inside one is a `p` like any
  // other. Without this count an inset quote would never be inset, which is how the paper project read every
  // book that writes `<blockquote><p>…</p></blockquote>`.
  int32_t inset_;

  char block_[16];
  int32_t block_len_;
  bool have_block_;

  char klass_[24];
  int32_t klass_len_;
  bool have_klass_;

  // **The link that waits** (1.1.82): one at a time, because an `<a>` inside another is not HTML any book writes, and the
  // thing the page must know is where the piece begins and where it ends. `link_at_` is the byte of the `<` (docs/46, C22).
  char link_href_[kMaxHref];
  int32_t link_href_len_;
  int32_t link_at_;
  bool link_pending_;
  bool link_closing_;
  // **How many doors are open** (1.1.82): an `<a name="cap3"></a>` is a name and not a door, so the `</a>` has
  // nothing to close and cannot tell the page that the piece has ended (docs/46, C22).
  int32_t links_open_;
  bool pre_;  // inside `<pre>`: a newline is a line end

  char href_[kMaxHref];
  int32_t href_len_;
  int32_t pic_at_;
  int32_t pic_after_;
  bool pic_floats_;
  bool pic_right_;
  bool pic_waiting_;

  bool not_utf8_;
  int16_t want_w_;  // the size an `<img>` asked for, or zero
  int16_t want_h_;
  bool break_waiting_;
  bool break_rule_;
  int32_t break_at_;  // the byte of the `<` of the `<br>`/`<hr>`, or the newline of a `<pre>`

  // **The marks of a table that are waiting, in order.** A queue and not a flag because `</td><td>` is two
  // marks in a row: with one flag the second would overwrite the first and a cell of every row would go
  // missing. Four slots are enough —a cell opens, a cell closes, a row closes and a table closes are never all
  // pending at once— and a push that finds it full drops the mark instead of corrupting the queue.
  static const int32_t kMarkSlots = 4;
  Mark mark_[kMarkSlots];
  int32_t mark_head_;
  int32_t mark_count_;

  // **The anchors that wait**, with their name: a queue of its own and not the marks', because a name takes sixty-four bytes and
  // the marks of the table take four per slot. Two tags in a row with a name —`<div id="cap"><h1 id="t">`— are two
  // anchors with no word in between, so the queue is four and the one that does not fit is lost, like the marks (docs/46).
  struct AnchorName {
    char name[kMaxAnchor];
    int32_t at;
  };
  static const int32_t kAnchorSlots = 4;
  AnchorName anchor_[kAnchorSlots];
  int32_t anchor_head_;
  int32_t anchor_count_;
};

// Whether the token opens the block `name`, compared as a C string.
bool block_is(const Token& token, const char* name);

// ------------------------------------------------------------------ the book's stylesheet

// **Sis propietats i no un motor de CSS** (1.1.82, docs/46 A2 and C23): the book puts the indent of its paragraphs, the air
// between them, the middle of its titles and the italic of its classes in a `<style>` of the top of the chapter, so
// a reader that does not read it shows all the paragraphs the same and no italics. What this sheet understands is what a book writes
// for real —`text-align`, `text-indent`, `margin-top`, `margin-bottom`, `font-style` and `font-weight`— with a tag selector,
// a class one or both, and a text of the book that does not fit in these twenty-four rules stays as it was (docs/46, C23).

// **A length, in the two ways the page can honour**: `kLines` is a hundredth of a line of the body —`1.2em` is
// 120— which is the only length that survives every size of the letter, and `kPixels` is what the book says in pixels.
struct Length {
  int16_t value = 0;
  uint8_t unit = 0;  // 0: none, 1: hundredths of a line, 2: pixels, 3: hundredths of a millimetre
};

// **A rule**: a selector and the six properties. Twenty-four bytes of selector and not sixty, because what a book
// selects is a name (`para`, `title1`, `calibre3`) and not a phrase.
struct Rule {
  char selector[24] = {};
  Length indent;
  Length before;  // the air above the block
  Length after;   // the air below it
  uint8_t align = 0;  // 0: as it comes, 1: left, 2: centre, 3: right
  uint8_t ink = 0;    // 0: as it comes, or the bits of `Token::bold` / `Token::italic`
};

struct Css {
  Rule* rules = nullptr;
  uint8_t cap = 0;
  uint8_t count = 0;
};

// **Reads the `<style>` of a chapter**: answers how many rules went in, and a stylesheet with more than `cap` is cut and not
// refused. It walks the bytes once and does not allocate, like everything else here (docs/46, A7).
uint8_t read_css(const char* data, int32_t size, Rule* rules, uint8_t cap);

// **The rule that rules in a block**: the last one that matches, which is what a cascade does with the same specificity, or
// nullptr when no rule of the book speaks of it.
const Rule* rule_for(const Css& css, const char* tag, int32_t tag_len, const char* klass, int32_t klass_len);

// **A chapter that is not text** (1.1.82, docs/46 C23): the words of a chapter are read as UTF-8 and, if they are not, as
// Latin-1 —which is what a book from the nineties does and what this engine does— and what falls outside these two is a page of
// rubbish. The sign is not «it is not UTF-8» (an old book is not and it reads fine) but the bytes that **neither of the two** makes
// serve as a letter: the controls, the `0x7F` and the five that cp1252 has undefined. A real text does not carry a single one, and a
// UTF-16 file or a piece of binary are full of them (docs/46, C23).
bool looks_like_junk(const char* data, int32_t size);

}  // namespace epub

#endif  // LUNOK_EPUB_HTML_H
