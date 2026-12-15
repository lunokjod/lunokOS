// **One page of a book, composed** (docs/46, A3) — the arithmetic of a page: the pen, the line, the air of a
// block, the band of a floated picture and the grid of a table. What it does not do is paint: it says where
// every word, every picture and every rule goes, and the kernel paints them (see `epub/page.h`).
#include "epub/page.h"

#include <string.h>

namespace epub {

namespace {

// **The bands a page can have at once.** A figure and a picture beside it are two, and a page with eight
// pictures floating in it does not exist in a book of this house; a band that does not fit is not paid and the
// words go under the picture.
const int32_t kMaxBands = 8;

bool heading(const Token& token) {
  return block_is(token, "h1") || block_is(token, "h2") || block_is(token, "h3");
}

// **The ink of a word**, which the tokenizer found inside the line: the bold, the italic and the step of a
// `sup`/`sub` (docs/46, A4).
uint8_t ink_of(const Token& token) {
  uint8_t ink = 0;
  if (token.bold) ink |= kInkBold;
  if (token.italic) ink |= kInkItalic;
  if (token.rise < 0) ink |= kInkRiseUp;
  if (token.rise > 0) ink |= kInkRiseDown;
  return ink;
}

// **A page that is being composed.**
//
// The pen is a `y` in pixels and not a count of lines: a title is taller than a word of the body and a picture
// takes the room it has, so the only number that means anything is how much paper is left.
class Page {
 public:
  Page(Tokens& tokens, int32_t width, int32_t height, const Style& style, const Metrics& metrics,
       const Pictures* pictures, const Css* css, const Sheet& sheet)
      : tokens_(tokens),
        width_(width),
        height_(height),
        style_(style),
        metrics_(metrics),
        pictures_(pictures),
        css_(css),
        sheet_(sheet) {}

  bool run(Result& out);

 private:
  int32_t the_overlap_of_the_last_lines() const;

  // The rows a floated picture covers and the box it leaves for the words beside it.
  struct Band {
    int32_t y0;
    int32_t y1;
    int32_t x0;
    int32_t x1;
    bool left;
  };

  int32_t put_text(const char* text, int32_t len);
  Item* add_item(Item::Kind kind);
  bool finish_at(int32_t at);

  uint8_t face_of(const Token& token) const;
  uint8_t scale_of(uint8_t face) const;
  int32_t line_of(uint8_t face, uint8_t scale) const;
  int32_t body_line() const { return line_of(kFaceBody, style_.body_scale); }

  void box_at(int32_t top, int32_t h, int32_t& x0, int32_t& x1) const;
  bool open_line(int32_t at);
  // **`full` is what says whether the line closes because nothing else fits** or because the book closes it (the block, a break, a
  // table): only the first is justified to both margins (docs/46, C23).
  void flush_line(bool full = false);
  int32_t gap_for(const Token& token) const;
  bool add_word(Token& token);

  bool place_picture(const Token& token);
  bool place_rule(const Token& token);
  bool place_underline(int32_t x, int32_t y, int32_t w);

  void start_table();
  bool place_cell(const Token& token);

  Tokens& tokens_;
  int32_t width_;
  int32_t height_;
  const Style& style_;
  const Metrics& metrics_;
  const Pictures* pictures_;
  const Css* css_;
  const Sheet& sheet_;

  int32_t words_len_ = 0;
  int16_t count_ = 0;

  int32_t y_ = 0;
  int32_t x0_ = 0;
  int32_t x1_ = 0;
  int32_t line_x_ = 0;
  int32_t line_w_ = 0;
  int16_t line_first_ = 0;
  int16_t line_words_ = 0;
  bool line_open_ = false;
  bool line_is_first_of_block_ = true;
  uint8_t face_ = kFaceBody;
  uint8_t scale_ = 0;
  int16_t indent_ = 0;
  bool centre_ = false;
  // **What the book's stylesheet says** (1.1.82): the air above and below the block it just opened, the alignment of its
  // lines, the ink its class asks for and the indent of its first line, which is the one that makes a paragraph a paragraph
  // (docs/46, C23).
  int16_t first_indent_ = 0;
  int16_t after_ = 0;
  int16_t before_ = 0;
  uint8_t align_ = 0;
  uint8_t block_ink_ = 0;
  int16_t owed_after_ = 0;

  // **The door of the links** (1.1.82): the offset in the pool of the href that is open, or -1. A word inside it carries it.
  int16_t link_at_ = -1;

  // **A number of the stylesheet to pixels**: a line of the body for the `em` and the number as it is for the px.
  int32_t in_pixels(const Length& length) const;
  bool in_a_link() const { return link_at_ >= 0; }

  int32_t nbands_ = 0;
  Band bands_[kMaxBands];

  bool has_picture_ = false;
  int32_t next_ = 0;
  bool ended_ = false;

  // **The state of a table being laid out.** A table is the only block whose geometry a page cannot know one
  // word at a time: the columns come from how many cells the row has, and a row ends where its tallest cell ends.
  bool in_table_ = false;
  int32_t table_cols_ = 1;
  int32_t table_x_ = 0;
  int32_t table_w_ = 0;
  int32_t col_w_ = 0;
  int32_t cell_index_ = 0;
  int32_t row_top_ = 0;
  int32_t row_h_ = 0;
  int32_t row_at_ = 0;
  bool row_header_ = false;
};

// **The words of a page are the page's own copy**, and that is not a detail: a word of a chapter is a slice of a
// buffer that is not ended by a zero, and both measuring it and painting it are done with a string. The copy is
// a few bytes and it is the caller's block (docs/46, A7).
int32_t Page::put_text(const char* text, int32_t len) {
  if (text == nullptr || len < 0) return -1;
  if (words_len_ + len + 1 > sheet_.words_cap) return -1;

  const int32_t at = words_len_;
  memcpy(sheet_.words + at, text, static_cast<size_t>(len));
  sheet_.words[at + len] = 0;
  words_len_ = at + len + 1;

  return at;
}

Item* Page::add_item(Item::Kind kind) {
  if (count_ >= sheet_.items_cap) return nullptr;

  Item& item = sheet_.items[count_++];
  item = Item();
  item.kind = kind;

  return &item;
}

// **The page ends here**, and this is the byte the next one starts at: the word that did not fit, or the picture
// that would have been cut in half.
bool Page::finish_at(int32_t at) {
  next_ = at;
  ended_ = false;
  return false;
}

uint8_t Page::face_of(const Token& token) const {
  if (heading(token)) return kFaceTitle;
  if (block_is(token, "figcaption")) return kFaceSmall;

  return kFaceBody;
}

uint8_t Page::scale_of(uint8_t face) const {
  if (face == kFaceTitle) return style_.title_scale;
  if (face == kFaceSmall) return style_.small_scale;

  return style_.body_scale;
}

int32_t Page::line_of(uint8_t face, uint8_t scale) const {
  if (metrics_.line_height == nullptr) return 0;

  return metrics_.line_height(metrics_.ctx, face, scale);
}

// **The box the words of a line have**, which is the page and whatever a floated picture takes from it.
// **A length of the book, in pixels of this page**: `em` is a line of the body, which is the em of a book of this system,
// and pixels are pixels. Zero when the rule says nothing, which is what makes the page fall back to what it knows as always.
int32_t Page::in_pixels(const Length& length) const {
  if (length.unit == 0 || length.value == 0) return 0;
  // **A pixel also comes in hundredths**: `9px` is stored as 900 and what reaches the page is the whole pixel (docs/46, C23).
  if (length.unit == 2) return static_cast<int32_t>(length.value) / 100;
  if (length.unit == 3) {
    // **The millimetres of this glass** (docs/93 §2): 540 px in 4.7 inches are 9.2 pixels per millimetre, and the value comes
    // in hundredths of a millimetre —a six-millimetre indent is fifty-five pixels and not six (docs/46, C23).
    return (static_cast<int32_t>(length.value) * 92) / 1000;
  }

  // A `%`, an `em` or a measure without a unit are a part of the body of the letter, which is the relative of a book.
  return (body_line() * static_cast<int32_t>(length.value)) / 100;
}

void Page::box_at(int32_t top, int32_t h, int32_t& x0, int32_t& x1) const {
  int32_t left = indent_;
  int32_t right = width_;

  for (int32_t i = 0; i < nbands_; ++i) {
    const Band& band = bands_[i];

    if (top < band.y1 && top + h > band.y0) {
      if (band.left) {
        if (band.x1 > left) left = band.x1;
      } else if (band.x0 < right) {
        right = band.x0;
      }
    }
  }

  // A band leaves at least twenty pixels of words, or the page would be a picture with a column of letters down
  // one side.
  if (right < left + 20) right = (left + 20 > width_) ? width_ : left + 20;

  x0 = left;
  x1 = right;
}

// **A line opens where the pen is**, and if it does not fit the page is over and the byte is the one of the word
// that opens it.
//
// The one exception is the first line of a page: a box shorter than a line would end every page without a word
// on it and the reader would never move, so the first line is placed whatever the box says.
bool Page::open_line(int32_t at) {
  const int32_t line = line_of(face_, scale_);

  if (count_ > 0 && y_ + line > height_) return finish_at(at);

  if (!in_table_) box_at(y_, line, x0_, x1_);

  // **The indent of the first line** (1.1.82): `text-indent` is paid once per block and not on every line, which is the
  // difference between a paragraph and a list of lines; a page that starts in the middle of a paragraph pays nothing, because
  // the block of this paragraph already went by on another page (docs/46, C23).
  line_x_ = x0_ + ((line_is_first_of_block_ && !in_table_) ? first_indent_ : 0);
  line_is_first_of_block_ = false;
  line_w_ = 0;
  line_words_ = 0;
  line_first_ = count_;
  line_open_ = true;

  return true;
}

// **A line is closed and the pen goes down one line.** A caption is the only block that goes in the middle: it
// belongs to a picture and a picture is centred too, and the items of the line are the ones that move.
void Page::flush_line(bool full) {
  if (!line_open_) return;

  // **Where the line ends is said by the book** (1.1.82): a title in the middle and a caption are `text-align: center`, and a line
  // against the right margin is `right`. The shift moves the items of the line and nothing else, so a line does not touch
  // la de davall (docs/46, C23).
  if (line_words_ > 0 && (centre_ || align_ == 3) && line_w_ < x1_ - line_x_) {
    int32_t shift = 0;
    if (centre_ || align_ == 2) {
      const int32_t centred = indent_ + (width_ - indent_ - line_w_) / 2;
      shift = (centred > line_x_) ? (centred - line_x_) : 0;
    } else {
      shift = x1_ - (line_x_ + line_w_);
    }

    for (int16_t i = line_first_; i < count_; ++i) {
      sheet_.items[i].x = static_cast<int16_t>(sheet_.items[i].x + shift);
    }
  } else if (align_ == 4 && full && line_words_ > 1 && !in_table_) {
    // **And a full line is justified to both margins** (1.1.82, docs/46 C23): `text-align: justify` is the air that is left
    // spread over the gaps between the words —not inside them—, and what is not touched is the line the block closes, because what
    // is left over is a space and not a measure (docs/46, C23).
    const int32_t free = x1_ - (line_x_ + line_w_);
    if (free > 0) {
      const int32_t gaps = line_words_ - 1;
      int16_t word = 0;
      for (int16_t i = line_first_; i < count_; ++i) {
        // A picture in the line is not a word and is not stretched: the line is left alone instead.
        if (sheet_.items[i].kind != Item::kWord) {
          word = -1;
          break;
        }
        if (word > 0) sheet_.items[i].x = static_cast<int16_t>(sheet_.items[i].x + (free * word) / gaps);
        ++word;
      }
    }
  }

  if (line_words_ > 0) y_ += line_of(face_, scale_);

  line_open_ = false;
  line_words_ = 0;
  line_w_ = 0;
}

// **The air before a block**, which is a fraction of the line of the body and the paper's own typography: a title
// opens with two thirds, a list item with a quarter, the term of a definition with a half and what it means with
// a sixth (which is what makes a `dl` read as a list and not as a paragraph with a gap in it).
int32_t Page::gap_for(const Token& token) const {
  const int32_t line = body_line();

  if (heading(token)) return (line * 2) / 3;
  if (block_is(token, "li")) return line / 4;
  if (block_is(token, "figcaption")) return line / 4;
  if (block_is(token, "dt")) return line / 2;
  if (block_is(token, "dd")) return line / 6;

  return line / 2;
}

bool Page::add_word(Token& token) {
  // **The word is copied before it is measured**, because a text is measured and painted as a string and a word
  // of a chapter is a slice with no zero after it.
  //
  // The dot of a list item is glued to its word: it has to wrap with it and be measured with it, which is what a
  // bullet of a list means.
  int32_t at_text = -1;

  if (block_is(token, "li") && !in_table_) {
    if (words_len_ + token.text_len + 4 > sheet_.words_cap) return finish_at(token.at);

    at_text = words_len_;
    sheet_.words[at_text] = static_cast<char>(0xB7);  // the middle dot, which the face of a book carries
    sheet_.words[at_text + 1] = ' ';
    sheet_.words[at_text + 2] = ' ';
    memcpy(sheet_.words + at_text + 3, token.text, static_cast<size_t>(token.text_len));
    sheet_.words[at_text + 3 + token.text_len] = 0;
    words_len_ = at_text + 3 + token.text_len + 1;
  } else {
    at_text = put_text(token.text, token.text_len);
    if (at_text < 0) return finish_at(token.at);
  }

  const char* word = sheet_.words + at_text;
  const uint8_t face = face_;
  const uint8_t scale = scale_;
  const int32_t w = metrics_.text_width(metrics_.ctx, face, scale, word);
  const int32_t space = metrics_.text_width(metrics_.ctx, face, scale, " ");

  if (!line_open_) {
    if (!open_line(token.at)) return false;
  } else if (line_words_ > 0 && line_x_ + line_w_ + space + w > x1_) {
    // **The line that closes because nothing else fits is the one that is justified** (docs/46, C23).
    flush_line(true);
    if (!open_line(token.at)) return false;
  }

  const int32_t between = (line_words_ > 0) ? space : 0;
  const int32_t x = line_x_ + line_w_ + between;

  Item* item = add_item(Item::kWord);
  if (item == nullptr) return finish_at(token.at);

  item->at = token.at;

  // **The step off the baseline** is the ink's and the line's: a `sup` goes up a third of the line and a `sub`
  // down a fifth, and the line does not grow for it (docs/46, A4).
  const int32_t line = line_of(face, scale);
  int32_t off = 0;
  // **What the stylesheet says rules over what the tag says** (1.1.82): a book that writes `.title { font-weight: bold }`
  // is saying the same thing a `<b>` says, and what says nothing stays with the ink of the token (docs/46, C23).
  if ((item->ink = static_cast<uint8_t>(ink_of(token) | block_ink_)) != 0) {
    if ((item->ink & kInkRiseMask) == kInkRiseUp) {
      off = -(line / 3);
    } else if ((item->ink & kInkRiseMask) == kInkRiseDown) {
      off = line / 5;
    }
  }
  // A header of a table is ink like the rest of the row and heavier: `th` is what a book uses to say that this
  // line names the columns.
  if (in_table_ && row_header_) item->ink |= kInkBold;

  item->text = at_text;
  item->x = static_cast<int16_t>(x);
  item->y = static_cast<int16_t>(y_ + off);
  // **And the width, which was not there either**: the page needed the width to break the line and threw it away, so a word
  // of the plan said neither where it ends nor how much it takes. It is what an underline and a finger that chooses lack (docs/46, docs/70).
  item->w = static_cast<int16_t>(w);
  // **The height of the line, which is what makes a word a box** (1.1.48): a word had no height —the painter only
  // needed the face— and what the question «which word is under this finger» and the underline of an annotation need is the
  // whole box, not its top edge (docs/46, docs/70).
  item->h = static_cast<int16_t>(line);
  item->face = face;
  item->scale = scale;
  // **And the door** (1.1.82): a word inside an `<a href>` carries the href of the pool, which is what the finger must be able to press
  // afterwards (docs/46, C22).
  item->link = in_a_link() ? link_at_ : static_cast<int16_t>(-1);

  line_w_ += between + w;
  ++line_words_;

  return true;
}

// **A picture closes the line it interrupts and then takes its place.** A float shares the line with the words,
// so it is never wider than a part of the text; a picture across the whole page has no words beside it and is a
// block of its own.
bool Page::place_picture(const Token& token) {
  flush_line();

  // **The box the picture has to fit in** (1.1.82): the width of the page, or the share of it a floated picture may take, i
  // what the book says at the tag rules while it fits —a chapter ornament the book writes as one hundred and twenty pixels must not
  // take half a page— (docs/46, A3).
  int32_t box_w = token.floats ? (width_ * kFloatShare) / 100 : width_;
  int32_t box_h = token.floats ? (height_ / 2) : (height_ - 2 * body_line());

  if (token.want_w > 0 && token.want_w < box_w) box_w = token.want_w;
  if (token.want_h > 0 && token.want_h < box_h) box_h = token.want_h;

  if (box_h < 32) box_h = 32;
  if (box_w < 8) return true;  // no room for a picture: nothing to place

  if (pictures_ == nullptr || pictures_->measure == nullptr) return true;

  const int32_t at_href = put_text(token.href, token.href_len);
  if (at_href < 0) return true;  // the pool is full: this picture is not placed and the page goes on

  int32_t w = 0;
  int32_t h = 0;
  if (!pictures_->measure(pictures_->ctx, sheet_.words + at_href, box_w, box_h, w, h) || w <= 0 || h <= 0) {
    // A picture that cannot be read is not placed and the page goes on: the rest of the book is not the fault of
    // one entry.
    return true;
  }

  // **A picture is not cut in half**: it opens the next page, which is what a page of paper does with a plate.
  // **And on a page with nothing on it the picture is placed anyway** (0.200.17): a plate that the box does not
  // hold —a `measure` that answers more than it was asked for— would otherwise end an empty page at its own byte
  // for ever, and the reader would never move off that one word (the first line of a page has the same rule).
  if (count_ > 0 && y_ + h > height_) return finish_at(token.at);

  Item* item = add_item(Item::kPicture);
  if (item == nullptr) return finish_at(token.at);

  item->at = token.at;

  item->text = at_href;
  item->w = static_cast<int16_t>(w);
  item->h = static_cast<int16_t>(h);
  item->y = static_cast<int16_t>(y_);
  item->link = in_a_link() ? link_at_ : static_cast<int16_t>(-1);

  if (token.floats) {
    const int32_t left = token.right_side ? (width_ - w) : 0;
    item->x = static_cast<int16_t>(left);

    if (nbands_ < kMaxBands) {
      Band& band = bands_[nbands_++];
      band.left = !token.right_side;
      band.y0 = y_;
      band.y1 = y_ + h + kPictureGap;
      band.x0 = token.right_side ? (left - kPictureGap) : 0;
      band.x1 = token.right_side ? width_ : (w + kPictureGap);
    }

    // The pen does not move: the words go beside the picture.
  } else {
    item->x = static_cast<int16_t>((width_ - w) / 2);
    y_ += h + kPictureGap;
  }

  has_picture_ = true;

  return true;
}

bool Page::place_rule(const Token& token) {
  flush_line();

  const int32_t line = body_line();

  // **A rule that does not fit opens the next page** (0.200.17): the byte it ends the page at is its own `<`, so the
  // page after this one finds the rule again —`Token::at` of a break used to be the byte *after* the tag, and the
  // rule of a page that ended exactly there was lost from the book—. On an empty page the rule is placed, or the
  // reader would sit on it for ever (docs/46, A3).
  if (count_ > 0 && y_ + line > height_) return finish_at(token.at);

  Item* item = add_item(Item::kRule);
  if (item == nullptr) return finish_at(token.at);

  item->at = token.at;
  item->x = 0;
  item->y = static_cast<int16_t>(y_ + line / 2);
  item->w = static_cast<int16_t>(width_);
  item->h = 1;

  y_ += line;

  return true;
}

// **The underline of a header of a table**, which is the only rule of the grid: a table of a book has no frames,
// the columns are the frame.
bool Page::place_underline(int32_t x, int32_t y, int32_t w) {
  Item* item = add_item(Item::kRule);
  if (item == nullptr) return false;

  item->x = static_cast<int16_t>(x);
  item->y = static_cast<int16_t>(y);
  item->w = static_cast<int16_t>(w);
  item->h = 1;

  return true;
}

// **A table is a grid and not a list of paragraphs.**
//
// The width of a cell is the width of the page divided by the columns, and the row is already arriving when the
// first cell has to be placed: that is why the columns are COUNTED FIRST, with a probe over the same bytes of
// the chapter (`Tokens::data()/size()`). The probe also says how many cells the widest row has, so a row that is
// wider than the first one still gets its columns.
void Page::start_table() {
  in_table_ = true;
  table_x_ = 0;
  table_w_ = width_;

  int32_t columns = 1;
  // **The probe starts inside the first cell**, which is the one that is being placed: the cells it counts from
  // here are the second, the third and so on, and a row of two cells has two columns and not one.
  int32_t cells = 1;

  Tokens probe(tokens_.data(), tokens_.size(), tokens_.position());
  Token looking;

  for (int32_t i = 0; i < kProbeTokens; ++i) {
    if (!probe.next(looking)) break;
    if (looking.kind != Token::kCell) continue;

    if (looking.cell == Token::kCellOpen) {
      ++cells;
      if (cells > columns) columns = cells;
      if (columns >= kMaxColumns) break;
    } else if (looking.cell == Token::kRowClose) {
      cells = 0;
    } else if (looking.cell == Token::kTableClose) {
      break;
    }
  }

  if (columns < 1) columns = 1;
  if (columns > kMaxColumns) columns = kMaxColumns;

  table_cols_ = columns;
  col_w_ = table_w_ / columns;

  cell_index_ = 0;
  row_top_ = y_;
  row_h_ = 0;
}

// **One mark of the grid, one line of the table.** The pen of the page is the pen of the CELL: a cell is laid out
// by the same `add_word()`/`flush_line()` as any other line of the book, and what changes is only the box it
// wraps in and where the row starts.
bool Page::place_cell(const Token& token) {
  const int32_t line = body_line();

  switch (token.cell) {
    case Token::kCellOpen: {
      flush_line();

      if (!in_table_) start_table();

      if (cell_index_ == 0) {
        row_top_ = y_;
        row_at_ = token.at;
        row_h_ = 0;
        row_header_ = token.header;
      }

      ++cell_index_;

      // A row wider than the columns that fit: the extra cells go on in the last column, where they are seen,
      // instead of being thrown away.
      if (cell_index_ > table_cols_) cell_index_ = table_cols_;

      const int32_t left = table_x_ + (cell_index_ - 1) * col_w_;
      const int32_t right =
          (cell_index_ == table_cols_) ? (table_x_ + table_w_) : (left + col_w_);

      y_ = row_top_;
      x0_ = left;
      x1_ = right;
      line_x_ = left;
      line_w_ = 0;
      line_words_ = 0;
      line_open_ = false;
      indent_ = 0;
      face_ = kFaceBody;
      scale_ = style_.body_scale;
      centre_ = false;

      return true;
    }

    case Token::kCellClose:
      // The words of the cell are over: what is left is the height it took, which the row keeps if it is the
      // tallest one so far.
      flush_line();

      if (y_ - row_top_ > row_h_) row_h_ = y_ - row_top_;

      return true;

    case Token::kRowClose:
      flush_line();

      if (y_ - row_top_ > row_h_) row_h_ = y_ - row_top_;

      if (row_header_ && row_h_ > 0) {
        const int32_t under = row_top_ + row_h_ - 1;
        if (under >= 0 && under < height_ && !place_underline(table_x_, under, table_w_)) {
          return finish_at(token.at);
        }
      }

      y_ = row_top_ + row_h_;
      cell_index_ = 0;
      line_open_ = false;

      // **And a row that did not fit is the first one of the next page.** The page ends where the row began,
      // which is what the pictures do: half a table on the glass and half on the next page is a table the reader
      // cannot read.
      if (y_ + line > height_ && row_top_ > 0) return finish_at(row_at_);

      return true;

    case Token::kTableClose:
      flush_line();

      in_table_ = false;
      cell_index_ = 0;
      row_header_ = false;
      x0_ = 0;
      x1_ = width_;
      indent_ = 0;
      face_ = kFaceBody;
      scale_ = style_.body_scale;

      // The air after a table is the air of a block, and it is not paid at the bottom of the page.
      if (y_ > 0 && y_ + line / 2 <= height_) y_ += line / 2;

      return true;
  }

  return true;
}

bool Page::run(Result& out) {
  // **A page that starts in the middle of a paragraph has no block in front of it** (0.200.17): the tokenizer is
  // made at the byte the page starts at and the `<p>` is behind it, so the first word of the page carries no block
  // and the face and the step were never set —a step of zero is a line of zero pixels, which is every line of the
  // page painted on the first one, and a box that is never full, so the page ended only when the pool did—. A page
  // begins as the body of the book, which is what a reader sees from the second page of a chapter on (docs/46, A3).
  face_ = kFaceBody;
  scale_ = style_.body_scale;
  indent_ = 0;
  centre_ = false;

  for (;;) {
    Token token;

    if (!tokens_.next(token)) {
      flush_line();
      ended_ = true;
      break;
    }

    if (token.kind == Token::kPicture) {
      if (!place_picture(token)) break;
      continue;
    }

    if (token.kind == Token::kBreak) {
      if (token.rule) {
        if (!place_rule(token)) break;
      } else {
        flush_line();
      }
      continue;
    }

    if (token.kind == Token::kCell) {
      if (!place_cell(token)) break;
      continue;
    }

    // **An anchor is nothing that is painted** (1.1.48): it is a name and a byte, and the page only says whether it is there
    // —the index, the note and the link ask the book, not the page—. Without this the name would fall on the word path and a
    // `cap3` of four letters would be a word of the page (docs/46, docs/70).
    if (token.kind == Token::kAnchor) continue;

    // **A door** (1.1.82, docs/46 C22): the href is copied into the pool —a word of the page is a slice of a buffer and a
    // link is a text of the chapter that the token does not keep— and what stays open is where the piece begins. A `</a>`
    // closes it, and what has not opened anything does not close it (docs/46, C22).
    if (token.kind == Token::kLink) {
      if (token.closing) {
        link_at_ = -1;
      } else if (token.href != nullptr && token.href_len > 0) {
        link_at_ = static_cast<int16_t>(put_text(token.href, token.href_len));
      }
      continue;
    }

    // **A new block brings its face, its air and —for a quotation, a figure or a definition— its inset.** A
    // caption keeps the inset of its figure and goes to the middle.
    //
    // Inside a table there is no block air: every cell changes the block (`td`, `th`, `td`) and a gap before each
    // one would turn the grid into a column of paragraphs.
    if (token.block != nullptr && !in_table_) {
      flush_line();

      face_ = face_of(token);
      scale_ = scale_of(face_);

      // **The inset is the token's** (0.130.0): a quotation, a figure and a definition inset the words inside
      // them, and the paragraph that holds those words is a `p` like any other, so it cannot say it.
      indent_ = token.inset ? style_.indent : 0;

      centre_ = block_is(token, "figcaption");
      // **And the book's rule, if it has one** (1.1.82): the book's stylesheet speaks of the indent of its paragraphs, the air
      // around them, the middle of its titles and the ink of its classes, so what the rule says rules over what
      // this page knows as always and what says nothing stays as it was (docs/46, C23).
      first_indent_ = 0;
      before_ = 0;
      after_ = 0;
      align_ = 0;
      block_ink_ = 0;
      line_is_first_of_block_ = true;
      if (css_ != nullptr && css_->count > 0) {
        const Rule* rule = rule_for(*css_, token.block, token.block_len, token.klass, token.klass_len);
        if (rule != nullptr) {
          first_indent_ = static_cast<int16_t>(in_pixels(rule->indent));
          before_ = static_cast<int16_t>(in_pixels(rule->before));
          after_ = static_cast<int16_t>(in_pixels(rule->after));
          align_ = rule->align;
          block_ink_ = rule->ink;
          if (align_ == 1) align_ = 0;
        }
      }
      if (align_ == 2) centre_ = true;

      // The air before a block is never paid at the top of a page: there the block starts at the edge.
      //
      // **And the air the previous block left below** (1.1.82): `margin-bottom` is paid when the next block opens and not when
      // the one before closes, because what is below a paragraph is not known until it arrives —and a page that ends on
      // this paragraph must not pay it on the next sheet— (docs/46, C23).
      if (y_ > 0) {
        const int32_t gap = ((before_ > 0) ? before_ : gap_for(token)) + owed_after_;
        if (y_ + gap + line_of(face_, scale_) <= height_) y_ += gap;
      }
      owed_after_ = after_;
    }

    if (!add_word(token)) break;
  }

  out.count = count_;
  out.ended = ended_;
  out.has_picture = has_picture_;
  out.next = ended_ ? 0 : next_;
  out.used = y_;
  out.overlap = the_overlap_of_the_last_lines();

  return true;
}

// **The byte of the first word of the last lines** (1.1.48, docs/46 C20): the page says where a page that repeats the
// tail of this one has to start, and what counts is the lines and not the words: a word carries the `y` of its line, so
// what is walked is the list of items backwards and what is stored is the byte of the first word of the line wanted. If the
// page has fewer lines than the ones asked for, what comes back is the beginning of the first that is there, which is the one of the page: the
// page that uses it checks that the number moves it and never stays in the same place (docs/46).
int32_t Page::the_overlap_of_the_last_lines() const {
  if (style_.overlap <= 0) return -1;

  int16_t line = 0;
  int16_t above = -1;
  int32_t chosen = -1;
  for (int16_t i = static_cast<int16_t>(count_ - 1); i >= 0; --i) {
    const Item& item = sheet_.items[i];
    if (item.kind != Item::kWord) continue;
    if (item.y != above) {
      if (line == style_.overlap) break;
      ++line;
      above = item.y;
    }
    chosen = item.at;
  }

  return chosen;
}

}  // namespace

bool layout(Tokens& tokens, int32_t width, int32_t height, const Style& style, const Metrics& metrics,
            const Pictures* pictures, const Css* css, const Sheet& sheet, Result& result) {
  if (width < 16 || height < 16) return false;
  if (metrics.text_width == nullptr || metrics.line_height == nullptr) return false;
  if (sheet.items == nullptr || sheet.items_cap <= 0) return false;
  if (sheet.words == nullptr || sheet.words_cap <= 0) return false;

  Page page(tokens, width, height, style, metrics, pictures, css, sheet);

  return page.run(result);
}

}  // namespace epub
