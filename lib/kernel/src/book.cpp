// **A book open** (docs/46, A5) — the file, the table of its entries, the chapter in memory and the page.
#include "kernel/book.h"
#include "kernel/shell.h"

#include <stdio.h>
#include <string.h>

#include "hal/hal.h"
#include "img/img.h"
#include "kernel/font.h"
#include "kernel/log.h"
#include "kernel/power.h"
#include "kernel/ui.h"
#include "luabind/luabind.h"
#include "pal/pal.h"
#include "ttf/ttf.h"

// **Nothing of this file exists on a board without a glass** (0.179.9): this is the reader —a book of the disk,
// its chapters and the pages of them— and a board with no screen can never run a line of it. The question is asked
// of the board and not of a name in this file: `LUNOK_GLASS` is one line of its `board/identity.h`, and it is what
// decides which translation units exist at all. The five boards of the project without a panel —the two ATOMs, the
// bare ESP32, the T-Koala and the TimerCamera— carry neither this code nor the libraries it pulls (docs/50, docs/75).
#include "board/identity.h"

#if LUNOK_GLASS

namespace kernel {
namespace book {

namespace {

// **How many rules of a book's style sheet are kept** (1.1.82): a book has two hundred and the ones that talk about what this
// page knows how to do are a dozen; twenty-four is twice that and it is eight hundred and sixty bytes of the kernel's memory, which
// is neither the chapter's block nor the words' (docs/46, C23).
const uint8_t kCssRules = 24;

// **The state of the one book**, and it is a static and not an object because there is one reader: the blocks are
// half a megabyte each and they belong to the board, not to whoever asked (docs/46, A7).
struct State {
  bool open = false;
  hal::IStorage* storage = nullptr;
  hal::FileSlot file;
  zip::Source source;
  zip::Archive archive;
  zip::Entry* table = nullptr;
  uint8_t* packed = nullptr;
  uint8_t* chapter = nullptr;
  // **The small files of the book** (0.142.0, docs/46 B6): the container, the OPF, the index and a stylesheet. It is
  // asked for the first time an app reads one, like the blocks of a picture, and it is not the block of the chapter:
  // a page is laid out from the chapter and reading the OPF must not take it away (docs/46, A5).
  uint8_t* meta = nullptr;
  epub::Item* items = nullptr;
  char* words = nullptr;
  uint32_t bytes = 0;  // the size of the file, which is what the zip asks for first
  int32_t chapter_bytes = 0;
  char mount[16];
  char rel[224];   // a path of the shelf is `/littlefs/epub/…` and the shelf holds 200 characters (0.151.16)

  // **The chapter that is open** and the one picture in a cache (docs/46, A5): the name of the chapter, because a
  // picture of a book is named relative to it, and the two blocks of a picture —the file as it comes out of the zip
  // and the pixels as the decoder hands them out— which are asked for the first time a book has one.
  char chapter_name[160];
  char picture_name[160];
  uint8_t* picture_file = nullptr;
  uint32_t picture_file_bytes = 0;
  // **The compressed block is as big as the biggest entry this book has needed so far** (0.152.1): a chapter of half a
  // megabyte is what it was made for, and the cover of `Don quijote` —a megabyte in one entry— did not come out of it.
  uint32_t packed_bytes = 0;
  // **The chapter block is the size of the chapter that is open** (0.152.2) and this is how many bytes it has.
  uint32_t chapter_alloc = 0;
  uint8_t* picture_pixels = nullptr;
  uint32_t picture_pixels_bytes = 0;
  int32_t picture_width = 0;
  int32_t picture_height = 0;
  // **The size of the file the pixels came from** (docs/46, C7 and C11): the box of a picture decides the size it is drawn at, so a
  // cached picture answers only a box that asks for the same size — the cover of a book was decoded for its cache at
  // sixty-four pixels and the page after it drew that same sixty-four (docs/46, C7 and C11).
  int32_t picture_source_w = 0;
  int32_t picture_source_h = 0;
  bool picture_ready = false;

  // **The face a book carries** (0.150.0, docs/46 D6): the file as it comes out of the zip and, when that file is a
  // `.woff`, the sfnt the box has become. The second only exists when a book needs it, and both go back with the book.
  uint8_t* font_file = nullptr;
  uint32_t font_file_bytes = 0;
  uint8_t* font_sfnt = nullptr;
  uint32_t font_sfnt_bytes = 0;

  // **The page that is in the block** (1.1.48): how many items the last page composed has and the byte the page after it starts
  // at, which is what a finger on a word needs to say «this word, and up to here» (docs/46).
  int16_t last_count = 0;
  int32_t last_next = 0;

  // **The page the glass has, and the one the counter keeps treading on** (1.1.48): the walk of a chapter lays out every page of
  // it in the same block of items as the page on the glass —that is what a `measure` page is—, so a finger that arrives
  // while the counter walks would ask about the words of a page that is nowhere. What is saved is what is needed to
  // **redo** the glass page when somebody asks for it —the byte, the box, the step of the typeface and the three faces— and not
  // a copy of the items, which would be five kilobytes of extra memory for something that happens once per chapter (docs/46, docs/75).
  // **The style sheet of the open chapter** (1.1.82): the six properties of the book that this reader can honour, read once per
  // chapter and kept while it is the one that is open. A page asks by the block of the word and does not read the `<style>`
  // again, so turning the page costs nothing (docs/46, C23).
  epub::Rule rules[kCssRules];
  epub::Css css;
  // **And whether the chapter is text** (1.1.82): a chapter that is neither UTF-8 nor Latin-1 is a page of rubbish, and the reader has
  // of being able to say it instead of drawing it (docs/46, C23).
  bool garbled = false;

  int32_t glass_from = -1;
  int16_t glass_w = 0;
  int16_t glass_h = 0;
  epub::Style glass_style;
  uint8_t glass_faces[3] = {0, 0, 0};
  bool glass_is_here = true;  // the items in the block are still the ones the glass has
};

State g;

// **How many rules of a book's style sheet are kept** (1.1.82): a book has two hundred and the ones that talk about what this
// page knows how to do are a dozen; twenty-four is twice that and it is eight hundred and sixty bytes of the kernel's memory, which
// is neither the chapter's block nor the words' (docs/46, C23).
// **The style sheet of the chapter that is open** (1.1.82): read when a chapter comes out of the zip and kept while it is the one
// that is open, so turning the page does not walk the `<style>` at the top of the chapter again (docs/46, C23).
void read_the_stylesheet() {
  g.css.rules = g.rules;
  g.css.cap = kCssRules;
  g.css.count = 0;

  if (g.chapter == nullptr || g.chapter_bytes <= 0) return;

  g.css.count = epub::read_css(reinterpret_cast<const char*>(g.chapter), g.chapter_bytes, g.rules, kCssRules);
}

// **The file behind the zip**: the zip asks for its size and for bytes at an offset, and a file of a mount asks
// to be seeked and read (docs/46, A1). A short read is a file that is not what its header said, and the zip reader
// is told so with a -1 instead of being given bytes that are not the ones it asked for.
int64_t file_size(void* ctx) { return static_cast<int64_t>(static_cast<State*>(ctx)->bytes); }

int32_t file_read_at(void* ctx, uint32_t offset, uint8_t* dst, uint32_t len) {
  State* state = static_cast<State*>(ctx);
  if (!state->storage->seek(state->file, offset)) return -1;
  const int32_t got = state->storage->read(state->file, dst, len);
  if (got < 0 || static_cast<uint32_t>(got) != len) return -1;

  return got;
}

// **The face of a role**: the one the caller gave, or the system's, which is why a book with no face of its own
// still reads (docs/46, C13).
const font::Face& face_in(const Fonts& fonts, uint8_t face) {
  if (face == epub::kFaceTitle && fonts.title != nullptr) return *fonts.title;
  if (face == epub::kFaceSmall && fonts.small != nullptr) return *fonts.small;
  if (fonts.body != nullptr) return *fonts.body;

  return font::system_face();
}

// The two numbers a page asks of a face: how wide a word is and how tall a line of it is, which is the height of
// the face times the step (docs/30).
int32_t width_of(void* ctx, uint8_t face, uint8_t scale, const char* text) {
  return font::width(face_in(*static_cast<const Fonts*>(ctx), face), text, scale);
}

int32_t line_of(void* ctx, uint8_t face, uint8_t scale) {
  const font::Face& chosen = face_in(*static_cast<const Fonts*>(ctx), face);
  const uint8_t step = (chosen.height != 0) ? chosen.height : font::kGlyphHeight;

  return static_cast<int32_t>(step) * scale;
}

// **The words of a refusal**, which are the zip's and are said as they are: a book that is not a book, a made-up
// zip64, an entry with a password, a compression this reader does not know and a checksum that does not match are
// five different things and a person has to be told which one it is (docs/46, A1).
const char* reason_of(zip::Status status) {
  switch (status) {
    case zip::kOk: return nullptr;
    case zip::kNotAZip: return "the file is not a book";
    case zip::kSplit: return "the book is a zip of several volumes";
    case zip::kZip64: return "the book needs zip64, which this reader does not read";
    case zip::kDirectory: return "the contents of the book are damaged";
    case zip::kNoRoom: return "the book has more files than this reader holds";
    case zip::kBadData: return "a piece of the book is cut";
    case zip::kEncrypted: return "the book is locked with a password";
    case zip::kMethod: return "the book is compressed in a way this reader does not know";
    case zip::kCrc: return "a piece of the book does not match its checksum";
  }

  return "the book cannot be opened";
}

// **The names that are a chapter of a book**, which is the fallback of docs/46 C2: an `.xhtml`, an `.html` or an
// `.htm` that is not the `META-INF` of the container.
bool looks_like_chapter(const char* name) {
  if (strncmp(name, "META-INF", 8) == 0) return false;

  const char* dot = strrchr(name, '.');
  if (dot == nullptr) return false;

  return strcmp(dot, ".xhtml") == 0 || strcmp(dot, ".html") == 0 || strcmp(dot, ".htm") == 0;
}

// Everything the book took, given back. It is what a failed `open` does too, so a book that is not a book leaves
// the extra memory as it found it.
void release_blocks() {
  if (g.font_sfnt != nullptr) pal::extra_memory().release(g.font_sfnt);
  if (g.font_file != nullptr) pal::extra_memory().release(g.font_file);
  if (g.picture_pixels != nullptr) pal::extra_memory().release(g.picture_pixels);
  if (g.picture_file != nullptr) pal::extra_memory().release(g.picture_file);
  if (g.words != nullptr) pal::extra_memory().release(g.words);
  if (g.items != nullptr) pal::extra_memory().release(g.items);
  if (g.meta != nullptr) pal::extra_memory().release(g.meta);
  if (g.chapter != nullptr) pal::extra_memory().release(g.chapter);
  if (g.packed != nullptr) pal::extra_memory().release(g.packed);
  if (g.table != nullptr) pal::extra_memory().release(g.table);

  g.meta = nullptr;
  g.words = nullptr;
  g.items = nullptr;
  g.chapter = nullptr;
  g.packed = nullptr;
  g.table = nullptr;
  g.picture_pixels = nullptr;
  g.picture_pixels_bytes = 0;
  g.chapter_alloc = 0;
  g.picture_file = nullptr;
  g.picture_file_bytes = 0;
  g.font_file = nullptr;
  g.font_file_bytes = 0;
  g.font_sfnt = nullptr;
  g.font_sfnt_bytes = 0;
  g.picture_width = 0;
  g.picture_height = 0;
  g.picture_ready = false;
  g.picture_name[0] = 0;
  g.chapter_name[0] = 0;
}

// **The entry of a picture, which is a name relative to the chapter it lives in** (docs/46, A5): `img/x.png` is
// `OEBPS/img/x.png` when the chapter is `OEBPS/ch01.xhtml`, and `../img/x.png` goes one folder up. A name is
// resolved and never guessed: what does not resolve is a picture that is not drawn and nothing else.
bool resolve_href(const char* href, char* out, int32_t cap) {
  if (href == nullptr || g.chapter_name[0] == 0) return false;

  char path[160];
  int32_t at = 0;
  const char* slash = strrchr(g.chapter_name, '/');
  if (slash != nullptr) {
    at = static_cast<int32_t>(slash - g.chapter_name) + 1;
    if (at >= static_cast<int32_t>(sizeof(path))) return false;
    memcpy(path, g.chapter_name, static_cast<size_t>(at));
  }
  path[at] = 0;

  const char* step = href;
  while (*step != 0) {
    const char* end = strchr(step, '/');
    const int32_t len = (end != nullptr) ? static_cast<int32_t>(end - step) : static_cast<int32_t>(strlen(step));

    if (len == 0 || (len == 1 && step[0] == '.')) {
      // this folder: nothing to do
    } else if (len == 2 && step[0] == '.' && step[1] == '.') {
      while (at > 0 && path[at - 1] != '/') --at;
      if (at > 0) --at;
      path[at] = 0;
    } else {
      if (at + len + 2 >= static_cast<int32_t>(sizeof(path))) return false;
      memcpy(path + at, step, static_cast<size_t>(len));
      at += len;
      path[at] = 0;
      if (end != nullptr) {
        path[at++] = '/';
        path[at] = 0;
      }
    }

    if (end == nullptr) break;
    step = end + 1;
  }

  if (at == 0 || at >= cap) return false;
  memcpy(out, path, static_cast<size_t>(at) + 1);

  return true;
}

// **The picture being decoded, and the box it is being put in**: the decoder hands the rows of the file and the page wants
// rows of the box, so the sink takes **the average of the box** and not the pixel of its corner.
//
// **A corner sample eats the drawing** (0.200.41): the sample was the top-left pixel of each box, so a
// cover of three hundred pixels placed in seventy-two showed neither the frame nor the thin lines —they stayed between two
// samples and nobody asked for them— and the shelf showed a small mark instead of the book's cover (the owner:
// *«the covers of the shelf come out as a small mark»*). Averaging keeps a line of one pixel as a line of grey, which
// is what a thumbnail of line art is; a photograph wins too, because a box of fifteen pixels down to one is one level and
// not the level of a corner (docs/46, A5 and C16).
struct Fit {
  uint8_t* target;
  int32_t stride;
  int32_t width;
  int32_t height;
  int32_t source_width;
  int32_t source_height;
  int32_t last_row;
  // The ink of the box being built, one entry a column of the picture, and how many rows of the file fell in it. A block
  // of the extra memory and not of the stack: a plate of the whole glass is five hundred and forty columns of four bytes.
  uint32_t* sums;
  int32_t rows_in;
  // **A picture that is made bigger instead of smaller** (docs/46, C7): no box of sums and no averaging, because a box of
  // the file that becomes two of the picture is a copy and not a mean (docs/46, C7).
  bool enlarge;
};

// **The box of a picture, keeping its sides** (docs/46, C7): the biggest it can be inside the box the page leaves, and with
// `enlarge` a picture smaller than that box is made as big as it goes. A cover of three hundred pixels in a page of four
// hundred and ninety-two was drawn at three hundred in the middle of the paper (the owner: *«the cover images are too
// small in the book»*), and the page is the sheet a reader fills (docs/46, C7).
void fit_size(int32_t source_w, int32_t source_h, int32_t max_w, int32_t max_h, bool enlarge, int32_t& width,
              int32_t& height) {
  width = source_w;
  height = source_h;
  if (source_w <= 0 || source_h <= 0) return;

  if (enlarge && max_w > 0 && max_h > 0) {
    // The smaller of the two scales that fill the box: the one that leaves no side outside it.
    if (static_cast<int64_t>(max_w) * source_h <= static_cast<int64_t>(max_h) * source_w) {
      height = static_cast<int32_t>(static_cast<int64_t>(source_h) * max_w / source_w);
      width = max_w;
    } else {
      width = static_cast<int32_t>(static_cast<int64_t>(source_w) * max_h / source_h);
      height = max_h;
    }
    return;
  }

  if (max_w > 0 && width > max_w) {
    height = height * max_w / width;
    width = max_w;
  }
  if (max_h > 0 && height > max_h) {
    width = width * max_h / height;
    height = max_h;
  }
}

// **The row of the picture, averaged and written**: a column of the source that no longer exists —a picture of forty-eight
// columns from one of three hundred— is the mean of the ones that became it, and the rows are counted so the mean is the one
// of the whole box (docs/46, A5).
void fit_flush(Fit* fit) {
  if (fit->sums == nullptr || fit->rows_in <= 0 || fit->last_row < 0 || fit->last_row >= fit->height) return;
  uint8_t* line = fit->target + fit->last_row * fit->stride;
  for (int32_t column = 0; column < fit->width; ++column) {
    // **The columns that became this one are the ones the sink put here**, which is the ceiling of the half-open box and not
    // its floor: a count of five against six columns of ink makes a level of eighteen, and a nibble of eighteen wraps and
    // paints the neighbour (found here, 0.200.41). The rounding of a division and not a fifth of a level either.
    const int32_t from = (column * fit->source_width + fit->width - 1) / fit->width;
    const int32_t to = ((column + 1) * fit->source_width + fit->width - 1) / fit->width;
    const uint32_t columns = static_cast<uint32_t>((to > from) ? (to - from) : 1);
    const uint32_t pixels = static_cast<uint32_t>(fit->rows_in) * columns;
    uint32_t level = (fit->sums[column] + pixels / 2) / pixels;
    if (level > 15) level = 15;
    uint8_t& target = line[column / 2];
    if ((column & 1) == 0) {
      target = static_cast<uint8_t>((target & 0x0F) | (level << 4));
    } else {
      target = static_cast<uint8_t>((target & 0xF0) | level);
    }
    fit->sums[column] = 0;
  }
  fit->rows_in = 0;
}

// **A row of a picture that is being made bigger**: one row of the file falls in one or more rows of the box —the ranges
// of the rows tile the box whole— and each column of the box is the column of the file it covers. It is a copy and not a
// mean, and the mean of a box that has a tenth of a pixel of the file is a picture nobody can write (docs/46, C7).
void fit_row_enlarged(Fit* fit, uint16_t y, const uint8_t* packed) {
  const int32_t first = static_cast<int32_t>(y) * fit->height / fit->source_height;
  int32_t last = (static_cast<int32_t>(y) + 1) * fit->height / fit->source_height;
  if (last <= first) last = first + 1;

  for (int32_t row = first; row < last && row < fit->height; ++row) {
    uint8_t* line = fit->target + row * fit->stride;
    for (int32_t column = 0; column < fit->width; ++column) {
      const int32_t x = static_cast<int32_t>(static_cast<int64_t>(column) * fit->source_width / fit->width);
      const uint8_t byte = packed[x / 2];
      const uint8_t level = static_cast<uint8_t>(((x & 1) == 0) ? (byte >> 4) : (byte & 0x0F));
      uint8_t& target = line[column / 2];
      if ((column & 1) == 0) {
        target = static_cast<uint8_t>((target & 0x0F) | (level << 4));
      } else {
        target = static_cast<uint8_t>((target & 0xF0) | level);
      }
    }
  }
}

void fit_row(void* ctx, uint16_t y, const uint8_t* packed) {
  Fit* fit = static_cast<Fit*>(ctx);
  if (fit->enlarge) {
    fit_row_enlarged(fit, y, packed);
    return;
  }
  const int32_t row = static_cast<int32_t>(y) * fit->height / fit->source_height;
  if (row < 0 || row >= fit->height) return;
  if (row != fit->last_row) {
    fit_flush(fit);
    fit->last_row = row;
  }
  for (int32_t x = 0; x < fit->source_width; ++x) {
    const uint8_t byte = packed[x / 2];
    const uint8_t level = static_cast<uint8_t>(((x & 1) == 0) ? (byte >> 4) : (byte & 0x0F));
    fit->sums[x * fit->width / fit->source_width] += level;
  }
  ++fit->rows_in;
}

// **And the last row of the picture is written when the decoder has given the last of the file**: the sink only knows that a
// row is finished when the next one arrives, and the last one never does (docs/46, A5).
void fit_finish(Fit* fit) {
  if (fit->enlarge) return;
  fit_flush(fit);
}

// **One picture, in the cache** (0.144.0): the entry is already resolved —against the OPF for the cover of a book,
// against the chapter that is open for a plate of a page— and this is the half the two callers share. The bytes of the
// entry, its size from the header, and the pixels in the box the page will leave for it: a page asks for a picture once
// and looks at it twice —to reserve the room and to paint it— and the second time it is here, which is what the cache is
// for (docs/46, A5).
//
// **And when it cannot be read it says which of the seven reasons it was** (0.151.20): a book whose cover did not come up
// said only `the picture … cannot be read`, and the name, the size in the zip and the block it wanted are three numbers
// that send a person to three different places (docs/46, A5 and C7).
char g_picture_why[96] = "no picture was asked for";

// **Room for a compressed entry** (0.152.1): the block `g.packed` is grown to what the entry needs and kept, because a
// book that carries one plate of a megabyte would otherwise pay for it at every picture. It never shrinks: the block is
// the biggest entry this book has asked for, and `kPictureFileMax` is the most this reader will hold.
// **The word for a zip that said no** (0.152.1): `the stream of the entry did not come out` was true of six different
// refusals, and two of them want opposite things done to the book (docs/46, A1).
const char* zip_status_word(zip::Status status) {
  switch (status) {
    case zip::kOk:
      return "ok";
    case zip::kNotAZip:
      return "not a zip";
    case zip::kSplit:
      return "a zip in volumes";
    case zip::kZip64:
      return "zip64";
    case zip::kDirectory:
      return "the directory is damaged";
    case zip::kNoRoom:
      return "the block is too small";
    case zip::kBadData:
      return "the data is damaged";
    case zip::kEncrypted:
      return "it is encrypted";
    case zip::kMethod:
      return "a compression this reader does not have";
    case zip::kCrc:
      return "the checksum does not match";
  }
  return "unknown";
}

// **Room for a chapter** (0.152.2), the same way the picture file gets its own: the block grows to what the chapter needs
// and is kept for the next one, and `kChapterBytes` is the most this reader will hold for a chapter.
bool chapter_room(uint32_t bytes) {
  // **Who asks, for the books in memory**: the mark names the module and the app in front (0.190.0, docs/75).
  pal::MemoryTag who_asks(pal::kMemoryBook, shell::app_id());
  if (g.chapter != nullptr && g.chapter_alloc >= bytes) return true;
  if (bytes > kChapterBytes) return false;
  const uint32_t want = (bytes + 1023u) & ~1023u;
  uint8_t* fresh = static_cast<uint8_t*>(pal::extra_memory().allocate(want, true));
  if (fresh == nullptr) return false;
  if (g.chapter != nullptr) pal::extra_memory().release(g.chapter);
  g.chapter = fresh;
  g.chapter_alloc = want;
  return true;
}

bool packed_room(uint32_t bytes) {
  pal::MemoryTag who_asks(pal::kMemoryBook, shell::app_id());
  if (g.packed != nullptr && g.packed_bytes >= bytes) return true;
  if (bytes > kPictureFileMax) return false;
  const uint32_t want = (bytes + 1023u) & ~1023u;
  // **The new block comes before the old one goes** (0.152.1): releasing first left the book with no scratch at all when
  // the bigger one did not fit —two megabytes free and the next chapter would then have answered `kNoRoom`—, which is a
  // failure that costs more than the picture it was asked for.
  uint8_t* fresh = static_cast<uint8_t*>(pal::extra_memory().allocate(want, true));
  if (fresh == nullptr) return false;
  if (g.packed != nullptr) pal::extra_memory().release(g.packed);
  g.packed = fresh;
  g.packed_bytes = want;
  return true;
}

// **The room of a picture is the page of this glass and not a number of one board** (26/12/2026): the 259 200 B of a 540 x 960 page
// are the Paper's, and the phone's view is 640 x 1354 —433 280 B at four bits a pixel—, so a cover that filled it was refused
// with `is bigger than a page of the glass` and the page of the cover of every book came out paper. It is asked of the view that
// is on the glass, and the number of the old page stays as the floor for a board whose page is smaller (docs/46, docs/50).
uint32_t picture_room() {
  const ui::Canvas& view = ui::canvas();
  const uint32_t page = static_cast<uint32_t>(view.width / 2 + (view.width & 1)) * static_cast<uint32_t>(view.height);
  return (page > kPicturePixels) ? page : kPicturePixels;
}

void picture_failed(const char* why) {
  size_t i = 0;
  for (; why[i] != '\0' && i + 1 < sizeof(g_picture_why); ++i) g_picture_why[i] = why[i];
  g_picture_why[i] = '\0';
}

bool load_picture_named(const char* name, int32_t max_w, int32_t max_h, bool enlarge, int32_t& out_w, int32_t& out_h) {
  pal::MemoryTag who_asks(pal::kMemoryBook, shell::app_id());
  out_w = 0;
  out_h = 0;
  if (!g.open) {
    picture_failed("there is no book open");
    return false;
  }
  if (name == nullptr || name[0] == 0) {
    picture_failed("no picture was asked for");
    return false;
  }

  // **The cache answers a box that asks for the same picture** (docs/46, C7 and C11): the size a picture comes out at is the box it
  // was asked for, so the cache of the cover made for the shelf —sixty-four pixels— is not the cover of the page. What is
  // looked at is the size and not the box, because a plate asked twice with two different boxes that give the same size is
  // one decode and not two (docs/46, C7 and C11).
  if (g.picture_ready && strcmp(name, g.picture_name) == 0) {
    int32_t want_w = 0;
    int32_t want_h = 0;
    fit_size(g.picture_source_w, g.picture_source_h, max_w, max_h, enlarge, want_w, want_h);
    if ((want_w & 1) != 0) ++want_w;
    if (want_w == g.picture_width && want_h == g.picture_height) {
      out_w = g.picture_width;
      out_h = g.picture_height;
      return true;
    }
  }
  g.picture_ready = false;

  const int32_t index = g.archive.find(name);
  if (index < 0) {
    picture_failed("the book carries no entry with that name");
    return false;
  }

  const zip::Entry* one = g.archive.at(static_cast<uint16_t>(index));
  if (one == nullptr || one->dir) {
    picture_failed("the entry is a folder");
    return false;
  }
  // **The block is the size of the picture and not a fixed two hundred and fifty-six kilobytes** (0.152.1): the same
  // lesson the table of the zip learned in 0.151.15, and the cover of `Don quijote` is what taught it again —it is
  // **1 046 256 B** and it was refused for being bigger than the block, with three megabytes of PSRAM free—. The block
  // grows to what the entry needs the first time that entry is read, and never shrinks back: a book with one plate of a
  // megabyte and thirty pages does not pay it thirty times (docs/46, A5 and C7).
  if (one->size > kPictureFileMax) {
    snprintf(g_picture_why, sizeof(g_picture_why), "the entry is %lu B and a picture may be %lu B",
             static_cast<unsigned long>(one->size), static_cast<unsigned long>(kPictureFileMax));
    return false;
  }

  if (g.picture_file == nullptr || g.picture_file_bytes < one->size) {
    if (g.picture_file != nullptr) pal::extra_memory().release(g.picture_file);
    g.picture_file = nullptr;
    g.picture_file_bytes = 0;
    // A block of a whole number of kilobytes, so a file of a thousand and one bytes does not buy a walk of the heap for
    // the next thousand.
    const uint32_t want = (one->size + 1023u) & ~1023u;
    g.picture_file = static_cast<uint8_t*>(pal::extra_memory().allocate(want, true));
    if (g.picture_file == nullptr) {
      picture_failed("there is no room for the file of the picture");
      return false;
    }
    g.picture_file_bytes = want;
  }

  uint32_t written = 0;
  // **A stored entry is copied straight into the block and needs no scratch** (`zip::Archive::extract` reads it into the
  // caller's block and checks its checksum, docs/46 A1): asking for a megabyte of scratch to copy a megabyte of PNG that
  // is already stored was a megabyte thrown away (0.152.2).
  if (one->method != 0 && !packed_room(one->packed)) {
    picture_failed("there is no room for the compressed stream of the picture");
    return false;
  }
  const zip::Status pulled = g.archive.extract(static_cast<uint16_t>(index), g.picture_file, g.picture_file_bytes,
                                               written, g.packed, g.packed_bytes);
  if (pulled != zip::kOk) {
    snprintf(g_picture_why, sizeof(g_picture_why), "the stream of the entry did not come out (%s)",
             zip_status_word(pulled));
    return false;
  }

  img::Info info;
  if (img::read_info(g.picture_file, written, info) != img::kOk || info.width == 0 || info.height == 0) {
    // **The first eight bytes are the format's own name** (0.152.2): `not a picture this system reads` is true of a PNG
    // with a colour type it does not have, of a `.png` that is a WebP and of a file that is not a picture at all, and the
    // three want different things done. Every format this reader knows starts with a signature, and so does every one it
    // does not (docs/46, A5).
    if (written >= 8) {
      snprintf(g_picture_why, sizeof(g_picture_why), "the entry is not a picture this system reads (%02x%02x%02x%02x %02x%02x%02x%02x)",
               g.picture_file[0], g.picture_file[1], g.picture_file[2], g.picture_file[3], g.picture_file[4],
               g.picture_file[5], g.picture_file[6], g.picture_file[7]);
    } else {
      snprintf(g_picture_why, sizeof(g_picture_why), "the entry is not a picture this system reads (%lu B)",
               static_cast<unsigned long>(written));
    }
    return false;
  }

  int32_t width = 0;
  int32_t height = 0;
  fit_size(info.width, info.height, max_w, max_h, enlarge, width, height);
  // **An odd width is made even and the page gains a column** (0.200.41): two pixels share a byte and a cache says
  // its width in its own header, so a picture of forty-seven columns is written one column wider and the last pixel of every
  // row is paper —which is the rule `img::ics_bytes` already writes down—. A cache whose header said forty-seven was refused
  // by the reader that measured it and the shelf of `The Time Machine` was a letter `T` in its cell, while the file beside it
  // was a whole picture nobody could read (docs/46, C11 and C16).
  if ((width & 1) != 0) ++width;
  if (width <= 0 || height <= 0) {
    picture_failed("the picture came out with no size");
    return false;
  }
  if (static_cast<uint32_t>((width + 1) / 2) * static_cast<uint32_t>(height) > picture_room()) {
    snprintf(g_picture_why, sizeof(g_picture_why), "%ldx%ld is bigger than a page of the glass",
             static_cast<long>(width), static_cast<long>(height));
    return false;
  }

  // **The pixels of the picture are the ones it is going to have** (0.152.2): a cache of sixty-four pixels asked for a
  // block of a whole page —259 200 B for 2 048— and a book that fills this board's PSRAM with a cover does not have them.
  const uint32_t need = static_cast<uint32_t>((width + 1) / 2) * static_cast<uint32_t>(height);
  if (g.picture_pixels == nullptr || g.picture_pixels_bytes < need) {
    if (g.picture_pixels != nullptr) pal::extra_memory().release(g.picture_pixels);
    g.picture_pixels = nullptr;
    g.picture_pixels_bytes = 0;
    const uint32_t want = (need + 1023u) & ~1023u;
    g.picture_pixels = static_cast<uint8_t*>(pal::extra_memory().allocate(want, true));
    if (g.picture_pixels == nullptr) {
      picture_failed("there is no room for the pixels of the picture");
      return false;
    }
    g.picture_pixels_bytes = want;
  }

  // **The scratch of the decoder is the block of the compressed stream**, which is free at this moment: a chapter
  // and a picture of a page are not decoded at once, and the block is the board's either way (docs/46, A7).
  if (img::scratch_bytes(g.picture_file, written) > g.packed_bytes) {
    picture_failed("the picture needs more scratch than the block it came in");
    return false;
  }

  const bool bigger = (width > info.width) || (height > info.height);

  // **The box of the sums is the width of the picture and not of the file** (0.200.41): four bytes a column of what is being
  // made —two kilobytes for a plate of the whole glass— and it goes back as soon as the picture is in the block. **A
  // picture that is made bigger has no box of sums**: it copies the column of the file it covers.
  const uint32_t sums_bytes = static_cast<uint32_t>(width) * static_cast<uint32_t>(sizeof(uint32_t));
  uint32_t* sums = nullptr;
  if (!bigger) {
    sums = static_cast<uint32_t*>(pal::extra_memory().allocate(sums_bytes, true));
    if (sums == nullptr) {
      snprintf(g_picture_why, sizeof(g_picture_why), "there is no room for the %lu B of the box of the picture",
               static_cast<unsigned long>(sums_bytes));
      return false;
    }
    memset(sums, 0, sums_bytes);
  }

  Fit fit;
  fit.target = g.picture_pixels;
  fit.stride = (width + 1) / 2;
  fit.width = width;
  fit.height = height;
  fit.source_width = info.width;
  fit.source_height = info.height;
  fit.last_row = -1;
  fit.sums = sums;
  fit.rows_in = 0;
  fit.enlarge = bigger;

  const img::Status decoded = img::decode(g.picture_file, written, img::RowSink(fit_row, &fit), g.packed, g.packed_bytes);
  if (decoded != img::kOk) {
    if (sums != nullptr) pal::extra_memory().release(sums);
    return false;
  }
  // **And the last row of the picture, which only the end of the file can finish** (docs/46, A5).
  fit_finish(&fit);
  if (sums != nullptr) pal::extra_memory().release(sums);

  const size_t name_len = strlen(name);
  if (name_len >= sizeof(g.picture_name)) return false;
  memcpy(g.picture_name, name, name_len + 1);
  g.picture_width = width;
  g.picture_height = height;
  g.picture_source_w = info.width;
  g.picture_source_h = info.height;
  g.picture_ready = true;

  out_w = width;
  out_h = height;

  return true;
}

// **A picture of a page**, whose name is relative to the chapter that is open (`img/x.png`, `../img/x.png`).
bool load_picture(const char* href, int32_t max_w, int32_t max_h, int32_t& out_w, int32_t& out_h) {
  out_w = 0;
  out_h = 0;
  if (!g.open || href == nullptr) return false;

  char name[160];
  if (!resolve_href(href, name, sizeof(name))) return false;

  // **A plate of the text keeps its size**: the page lays it out in the box the paginator measured from the file, so a
  // small plate is not blown up to the column (docs/46, A5).
  return load_picture_named(name, max_w, max_h, false, out_w, out_h);
}

// **The shelf of the machine**: what a mount carries in its `/epub`, with the names of the books and nothing else.
// A sink of the listing and not a list of files: a folder of a book is a few dozen names and this is the block that
// holds them (docs/46, C1).
struct Shelf : hal::ListSink {
  // **A shelf of sixty-four books and two hundred characters per path** (0.151.16): this board is used with a card that
  // carries more than two dozen books and names of a hundred characters, and a book that did not fit was dropped **in
  // silence** —no line, no error, just a shorter shelf—. Two hundred bytes hold `/littlefs/epub/` (fifteen) and a name of
  // a hundred and eighty-five, which is more than any of the two file systems accepts. The block is made **once** in the
  // extra memory (twelve kilobytes) and kept for the session, so a path that was given to an app stays valid.
  static const int32_t kMax = 64;
  static const int32_t kPathBytes = 200;

  char (*names)[kPathBytes] = nullptr;
  int32_t count = 0;
  char folder[32];

  bool on_entry(const hal::ListEntry& entry) override {
    if (entry.type != hal::NodeType::kFile || entry.name == nullptr) return true;

    const char* dot = strrchr(entry.name, '.');
    if (dot == nullptr || strcmp(dot, ".epub") != 0) return true;
    if (count >= kMax) return false;

    const int32_t written = snprintf(names[count], kPathBytes, "%s/%s", folder, entry.name);
    if (written <= 0 || written >= kPathBytes) return true;
    ++count;

    return true;
  }
};

Shelf g_shelf;
bool g_shelf_filled = false;

// What the paginator asks about a picture: the box it takes inside a box (docs/46, A3).
bool measure_picture(void* ctx, const char* href, int32_t max_w, int32_t max_h, int32_t& w, int32_t& h) {
  (void)ctx;

  return load_picture(href, max_w, max_h, w, h);
}

}  // namespace

int32_t books() {
  pal::MemoryTag who_asks(pal::kMemoryBook, shell::app_id());
  // The two folders of a book, and a mount that is not there says nothing instead of failing the whole shelf: a
  // board with no card still has the flash (docs/46, C1).
  if (!g_shelf_filled) {
    // **The shelf's block is taken the first time it is asked for** and kept: a shelf nobody opens costs nothing, and
    // the paths it hands out have to outlive the call that made them (0.151.16).
    if (g_shelf.names == nullptr) {
      g_shelf.names = static_cast<char (*)[Shelf::kPathBytes]>(
          pal::extra_memory().allocate(sizeof(*g_shelf.names) * Shelf::kMax, true));
      if (g_shelf.names == nullptr) return 0;
    }
    g_shelf_filled = true;
    g_shelf.count = 0;

    static const char* const kFolders[] = {"/littlefs", "/sd"};
    for (int32_t i = 0; i < 2; ++i) {
      hal::IStorage* storage = hal::platform().storage(kFolders[i]);
      if (storage == nullptr) continue;

      const size_t len = strlen(kFolders[i]);
      if (len + 6 >= sizeof(g_shelf.folder)) continue;
      memcpy(g_shelf.folder, kFolders[i], len);
      memcpy(g_shelf.folder + len, "/epub", 6);

      storage->list("/epub", g_shelf);
    }
  }

  return g_shelf.count;
}

const char* book_at(int32_t index) {
  if (index < 0 || index >= books()) return nullptr;

  return g_shelf.names[index];
}

bool is_open() { return g.open; }

void close() {
  if (g.open && g.storage != nullptr) g.storage->close(g.file);

  g.open = false;
  g.storage = nullptr;
  g.archive = zip::Archive();
  g.chapter_bytes = 0;
  g.last_count = 0;
  g.last_next = 0;
  g.glass_from = -1;
  g.glass_is_here = true;
  g.mount[0] = 0;
  g.rel[0] = 0;
  release_blocks();
}

const char* open(const char* path) {
  pal::MemoryTag who_asks(pal::kMemoryBook, shell::app_id());
  // **An epub is opened with the processor** (0.190.26, the owner: *«when loading an epub, 240»*): inflate of the container, the spine,
  // the stylesheet and the cover —the cover is a picture and the picture already asks for its own window— (docs/46, docs/60).
  power::work_cpu("a book");
  close();

  if (path == nullptr || path[0] != '/') return "the path of a book has to be absolute";
  const char* second = strchr(path + 1, '/');
  if (second == nullptr || second[1] == 0) return "the path names no file";

  const int32_t mount_len = static_cast<int32_t>(second - path);
  if (mount_len >= static_cast<int32_t>(sizeof(g.mount))) return "the unit of the book has a name too long";
  memcpy(g.mount, path, static_cast<size_t>(mount_len));
  g.mount[mount_len] = 0;

  // **The relative path loses its leading slash** (0.151.14): every storage of this system builds `<mount>/<rel>`, so the
  // slash that is part of the path became a second one — `/littlefs//epub/la-vaca-cega.epub` — and littlefs answered
  // `fopen failed` for every book of the flash, while FATFS happened to swallow it on the card and only the flash's book
  // was unreadable. `vfs::resolve` skips the slashes exactly like this, which is why `ls /littlefs/epub` always worked and
  // `epub.open` did not (measured on the board, 8/11, docs/70).
  const char* rel = second;
  while (*rel == '/') ++rel;
  const size_t rel_len = strlen(rel);
  if (rel_len >= sizeof(g.rel)) return "the name of the book is too long";
  memcpy(g.rel, rel, rel_len + 1);

  hal::IStorage* storage = hal::platform().storage(g.mount);
  if (storage == nullptr) return "that unit is not mounted";

  hal::Stat info;
  if (!storage->stat(g.rel, info) || info.type != hal::NodeType::kFile) return "there is no such file";
  if (!storage->open(g.rel, hal::OpenMode::kRead, g.file)) return "the book cannot be opened";

  g.storage = storage;
  // **The size of the file is the one the mount said**, and not the one the slot carries: a slot is a handle and
  // its size is the backend's business, while a zip asks for the length of the file before it asks anything else.
  g.bytes = info.size;

  g.source.ctx = &g;
  g.source.size = file_size;
  g.source.read_at = file_read_at;

  // **The table is the size the book says it has** (0.151.15): a fixed one refused an omnibus of a hundred works because
  // another book has forty files, and it spent the same memory on the forty. The book is asked how many entries it
  // carries, and the ceiling is only what this reader is willing to walk (`zip::kMaxEntries`).
  uint16_t wanted = 0;
  const zip::Status about = zip::Archive::entries_in(g.source, wanted);
  if (about != zip::kOk) {
    close();
    return reason_of(about);
  }
  if (wanted == 0) {
    close();
    return "the book has nothing in it";
  }
  if (wanted > zip::kMaxEntries) {
    close();
    return "the book has more files than this reader walks";
  }

  // **The blocks come before the table is read**, and the table is the one that says whether this is a book at
  // all: a file that is not one gives everything back.
  g.table = static_cast<zip::Entry*>(pal::extra_memory().allocate(sizeof(zip::Entry) * wanted, true));
  packed_room(kChapterBytes);
  g.items = static_cast<epub::Item*>(pal::extra_memory().allocate(sizeof(epub::Item) * kItems, true));
  g.words = static_cast<char*>(pal::extra_memory().allocate(kWords, true));

  if (g.table == nullptr || g.packed == nullptr || g.items == nullptr || g.words == nullptr) {
    close();
    return "there is no memory for a book";
  }

  uint16_t count = 0;
  const zip::Status status = g.archive.open(g.source, g.table, wanted, count);
  if (status != zip::kOk) {
    close();
    return reason_of(status);
  }

  g.open = true;
  g.chapter_bytes = 0;

  return nullptr;
}

int32_t entries() { return g.open ? static_cast<int32_t>(g.archive.count()) : 0; }

const zip::Entry* entry(int32_t index) {
  if (!g.open || index < 0 || index >= static_cast<int32_t>(g.archive.count())) return nullptr;

  return g.archive.at(static_cast<uint16_t>(index));
}

int32_t find(const char* name) { return g.open ? g.archive.find(name) : -1; }

int32_t first_chapter() {
  if (!g.open) return -1;

  const int32_t total = static_cast<int32_t>(g.archive.count());
  for (int32_t i = 0; i < total; ++i) {
    const zip::Entry* one = g.archive.at(static_cast<uint16_t>(i));
    if (one == nullptr || one->dir) continue;
    if (looks_like_chapter(one->name)) return i;
  }

  return -1;
}

const char* chapter_at(int32_t index, int32_t& bytes) {
  bytes = 0;
  if (!g.open) return nullptr;

  const zip::Entry* one = entry(index);
  if (one == nullptr || one->dir) return nullptr;

  // **The block of a chapter is the size of the chapter** (0.152.2): half a megabyte for every book was a ceiling that
  // a novel of three-kilobyte chapters paid in full, and the cover of `Don quijote` —two megabytes of file and stream—
  // did not fit next to it. Same rule as the table of the zip and the file of a picture: the block is the thing.
  if (!chapter_room(one->size)) return nullptr;

  uint32_t written = 0;
  if (g.archive.extract(static_cast<uint16_t>(index), g.chapter, g.chapter_alloc, written, g.packed,
                        g.packed_bytes) != zip::kOk) {
    return nullptr;
  }

  if (one != nullptr) {
    const size_t name_len = strlen(one->name);
    if (name_len < sizeof(g.chapter_name)) memcpy(g.chapter_name, one->name, name_len + 1);
  }

  g.chapter_bytes = static_cast<int32_t>(written);
  bytes = g.chapter_bytes;

  // **And the style sheet of what has just been opened** (1.1.82): a chapter is read once and its `<style>` with it, so what
  // the page asks for afterwards is a table of twenty-four rules and not a walk through the chapter (docs/46, C23).
  read_the_stylesheet();
  g.garbled = epub::looks_like_junk(reinterpret_cast<const char*>(g.chapter), g.chapter_bytes);

  return reinterpret_cast<const char*>(g.chapter);
}

const char* chapter(const char* name, int32_t& bytes) {
  bytes = 0;
  if (!g.open || name == nullptr) return nullptr;

  return chapter_at(g.archive.find(name), bytes);
}

// **The glass page, made again if the counter has trodden on it** (1.1.48): a page of a chapter is laid out by
// the walk that counts the chapter and by the paint that puts it on the glass, and the two write the same block of items. El
// that the finger asks for is always the glass one, so if the last one made is not that one, it is made again —a job that
// only happens while the counter walks, and a finger takes a second to get there— (docs/46).
static bool lay_the_page_of_the_glass_again() {
  if (g.glass_is_here || g.glass_from < 0) return true;

  Fonts faces;
  faces.body = &ui::font_face(g.glass_faces[0]);
  faces.title = &ui::font_face(g.glass_faces[1]);
  faces.small = &ui::font_face(g.glass_faces[2]);

  Page again;
  if (!page(g.glass_from, g.glass_w, g.glass_h, g.glass_style, faces, again)) return false;
  g.glass_is_here = true;
  return true;
}

// **The line of an annotation, under the words that are its own** (1.1.48): the boxes of the words are in the block of the last page
// and the canvas is the one the page was painted in, so what this does is the same as what the page's painter does with one
// single thing more: two pixels of ink under each word of the marked piece (docs/46, A3 and C17).
bool mark(int16_t slot, int32_t from, int32_t to, uint8_t level) {
  if (!g.open || g.items == nullptr || to <= from) return false;
  if (!lay_the_page_of_the_glass_again() || g.last_count == 0) return false;

  bool any = false;
  for (int16_t i = 0; i < g.last_count; ++i) {
    const epub::Item& item = g.items[i];
    if (item.kind != epub::Item::kWord) continue;
    if (item.at < from || item.at >= to) continue;

    // **Two pixels and not one**: a one-pixel line on this glass is a line the panel eats (docs/50, docs/92), and the line goes under the
    // bottom edge of the line so that a word with a tail (`p`, `g`) does not cross it.
    const int32_t y = static_cast<int32_t>(item.y) + static_cast<int32_t>(item.h) - 3;
    if (y < 0) continue;
    if (!ui::canvas_fill_rect(slot, static_cast<uint16_t>(item.x), static_cast<uint16_t>(y),
                              static_cast<uint16_t>(item.w), 2, level, "du")) {
      continue;
    }
    any = true;
  }

  return any;
}

// **Whether the open chapter is text** (1.1.82, docs/46 C23): the flag is read when a chapter comes out of the zip, and the reader
// asks when it opens a chapter to say it in one sentence instead of leaving a page of signs (docs/46).
bool garbled() { return g.garbled; }

// **The name of a place, searched in the chapter** (1.1.48): the tokenizer says every anchor with its byte, and what is done here is
// to inflate the chapter —if it is not already open, which is the case of a footnote in the same chapter— and to walk it until the name comes out.
// A book chapter has twenty or thirty anchors and the path is the same as the one of a page, so the answer arrives in one
// turn and no table is needed (docs/46, docs/70).
int32_t anchor(const char* chapter_name, const char* name) {
  if (!g.open || chapter_name == nullptr || name == nullptr || name[0] == '\0') return -1;

  // **The chapter that is already open is not inflated again** (1.1.82): `chapter()` overwrites the one buffer, i tornar-lo a
  // reading for a note of the same sheet left the page's pointer aiming at a block that had just been filled again.
  int32_t bytes = 0;
  const char* data = nullptr;
  if (g.chapter != nullptr && g.chapter_name[0] != '\0' && strcmp(g.chapter_name, chapter_name) == 0) {
    data = reinterpret_cast<const char*>(g.chapter);
    bytes = g.chapter_bytes;
  } else {
    data = chapter(chapter_name, bytes);
  }
  if (data == nullptr || bytes == 0) return -1;

  epub::Tokens tokens(data, bytes);
  epub::Token token;
  while (tokens.next(token)) {
    if (token.kind != epub::Token::kAnchor || token.text == nullptr) continue;
    if (token.text_len != static_cast<int32_t>(strlen(name))) continue;
    if (memcmp(token.text, name, static_cast<size_t>(token.text_len)) == 0) return token.at;
  }

  return -1;
}

// **The text of a piece of the chapter, with a person's eyes** (1.1.48): the tokenizer gives words and nothing else —no tags, no
// entities, one byte per letter— and what an annotation wants to show in the list is exactly this: the words of the piece, with a
// space in between. It stops at byte `to` or when the buffer fills, which is what keeps a note of a whole page from eating
// the card's memory (docs/46, docs/70).
int32_t text_of(int32_t from, int32_t to, char* out, int32_t cap) {
  if (out == nullptr || cap <= 1) return 0;
  out[0] = '\0';
  if (!g.open || g.chapter == nullptr || g.chapter_bytes == 0 || to <= from) return 0;

  epub::Tokens tokens(reinterpret_cast<const char*>(g.chapter), g.chapter_bytes, from);
  epub::Token token;
  int32_t used = 0;
  while (tokens.next(token)) {
    if (token.kind != epub::Token::kWord || token.text == nullptr) continue;
    if (token.at >= to) break;
    const int32_t add = (used > 0 ? 1 : 0) + token.text_len;
    if (used + add >= cap - 1) break;
    if (used > 0) out[used++] = ' ';
    for (int32_t i = 0; i < token.text_len; ++i) out[used++] = token.text[i];
  }
  out[used] = '\0';
  return used;
}

// **The word under the finger** (1.1.48): the items of the last page are in the block of the book, in the order of the book, o
// so it is enough to look for the box that contains the point. `after` is the byte of the next word **of the page** —or the
// byte where the next page starts if this one was the last—, which is what makes the selection of a word an interval of
// bytes and not a box (docs/46).
bool word_at(int16_t x, int16_t y, Word& out) {
  out = Word();
  if (!g.open || g.items == nullptr) return false;
  if (!lay_the_page_of_the_glass_again() || g.last_count == 0) return false;

  for (int16_t i = 0; i < g.last_count; ++i) {
    const epub::Item& item = g.items[i];
    if (item.kind != epub::Item::kWord) continue;
    if (x < item.x || x >= item.x + item.w || y < item.y || y >= item.y + item.h) continue;

    out.at = item.at;
    out.x = item.x;
    out.y = item.y;
    out.w = item.w;
    out.h = item.h;
    out.text = g.words + item.text;
    out.len = static_cast<int32_t>(strlen(out.text));
    // **And the door, if the word is one** (1.1.82): the href lives in the same pool as the words, so the word on the
    // glass already carries it and the finger does not have to ask the chapter again (docs/46, C22).
    out.link = (item.link >= 0) ? (g.words + item.link) : nullptr;
    // **The end is the next word**, which is the byte where the reader will stop painting the underline: the next word of the
    // page, or the byte the next page starts at when this one was the last.
    // **The last word of a chapter ends where the chapter ends** (1.1.48): `next` is the byte the page after this one starts at,
    // and the page after the last one of a chapter starts at nothing —zero—, so the word of that page has to end
    // at the end of the chapter and not at the beginning (docs/46, C17).
    out.after = (g.last_next > 0) ? g.last_next : g.chapter_bytes;
    for (int16_t k = static_cast<int16_t>(i + 1); k < g.last_count; ++k) {
      if (g.items[k].kind != epub::Item::kWord) continue;
      out.after = g.items[k].at;
      break;
    }
    return true;
  }

  return false;
}

// **A small file of the book, out of the zip and into its own block** (0.142.0, docs/46 B6): the compressed bytes go
// into the block of the compressed stream, which is scratch and belongs to nobody between two chapters, and what comes
// out is the `meta` block. The chapter that is open is not touched —that is the whole reason this block exists—.
bool read(const char* name, const char** data, uint32_t& size) {
  pal::MemoryTag who_asks(pal::kMemoryBook, shell::app_id());
  size = 0;
  if (data != nullptr) *data = nullptr;
  if (!g.open || name == nullptr || g.packed == nullptr || data == nullptr) return false;

  const int32_t index = g.archive.find(name);
  if (index < 0) return false;

  if (g.meta == nullptr) {
    g.meta = static_cast<uint8_t*>(pal::extra_memory().allocate(kMetaBytes, true));
    if (g.meta == nullptr) return false;
  }

  uint32_t written = 0;
  if (g.archive.extract(static_cast<uint16_t>(index), g.meta, kMetaBytes, written, g.packed,
                        g.packed_bytes) != zip::kOk) {
    return false;
  }

  size = written;
  *data = reinterpret_cast<const char*>(g.meta);
  return true;
}

// **The room a cache may take on a flash before it is not worth writing**: a thumbnail of 256 × 256 is 32 KB at the
// most and the one of a book is a few kilobytes, so eight is the line under which the flash has other things to do
// (docs/46, C11).
const uint64_t kThumbRoom = 8u * 1024u;

// **The cache of a book, beside the book** (0.146.0, docs/46 C11): the cover scaled to `max` pixels on its longest side
// and written as an `ICS1` in the folder of the book —hidden, with the name of the book inside it— so that whoever lists
// the folder has the face of the book without opening it. Three rules of the paper are kept because they are right: a
// cache that is already there is not written again (it is a write on the flash and the book has not changed), the room
// is asked **before** the picture is scaled, and a flash that cannot say how much room it has is a flash to try anyway.
namespace {

// **A cache that is there and whole is what spares the write**: the size of a row and the size of the file come from
// the same two words of the header, so a file of the right size is one this system finished writing, and one that was
// cut in the middle —a power that went off— is written again (docs/46, C11).
bool cache_is_whole(const char* path, uint32_t size) {
  hal::FileSlot slot;
  if (!g.storage->open(path, hal::OpenMode::kRead, slot)) return false;
  uint8_t head[8];
  const int32_t got = g.storage->read(slot, head, sizeof(head));
  g.storage->close(slot);
  if (got != static_cast<int32_t>(sizeof(head)) || memcmp(head, "ICS1", 4) != 0) return false;

  const uint16_t width = static_cast<uint16_t>(head[4] | (head[5] << 8));
  const uint16_t height = static_cast<uint16_t>(head[6] | (head[7] << 8));
  if (width == 0 || height == 0 || (width & 1u) != 0) return false;
  return static_cast<uint32_t>(img::ics_bytes(width, height)) == size;
}

}  // namespace

const char* picture_why() { return g_picture_why; }

bool thumbnail(const char* name, int32_t max) {
  if (!g.open || g.storage == nullptr || name == nullptr || name[0] == 0) return false;
  if (max <= 0) return false;
  if (max > kThumbMax) max = kThumbMax;

  // **The path of the cache**: the folder of the book and `.` + its name + `.cache.ics`, which is the name this system
  // has always given a cache and what hides it from a shelf (docs/46, C11).
  char path[200];
  const char* slash = strrchr(g.rel, '/');
  if (slash == nullptr) return false;
  const int32_t folder = static_cast<int32_t>(slash - g.rel) + 1;
  const int32_t written =
      snprintf(path, sizeof(path), "%.*s.%s.cache.ics", static_cast<int>(folder), g.rel, slash + 1);
  if (written <= 0 || written >= static_cast<int32_t>(sizeof(path))) return false;

  hal::Stat there;
  if (g.storage->stat(path, there) && there.type == hal::NodeType::kFile && there.size >= 9 &&
      cache_is_whole(path, there.size)) {
    log_printf(pal::kLogInfo, "BOOK", "the cache of the book is already at %s", path);
    return true;
  }

  uint64_t total = 0;
  uint64_t free_bytes = 0;
  if (g.storage->space(total, free_bytes) && free_bytes < kThumbRoom) {
    log_printf(pal::kLogInfo, "BOOK", "no room for the cache of %s (%u B free)", path,
               static_cast<unsigned>(free_bytes));
    return true;
  }

  int32_t width = 0;
  int32_t height = 0;
  // **The cache of a book is the cover made smaller and never bigger**: a thumbnail of a picture of forty pixels is forty
  // pixels, and what a cell of the shelf does with it is the cell's business (docs/46, C11 and C16).
  if (!load_picture_named(name, max, max, false, width, height)) {
    log_printf(pal::kLogWarn, "BOOK", "the picture %s of the book cannot be read (%s)", name, picture_why());
    return false;
  }

  hal::FileSlot slot;
  if (!g.storage->open(path, hal::OpenMode::kWrite, slot)) return false;

  uint8_t header[8];
  img::ics_header(static_cast<uint16_t>(width), static_cast<uint16_t>(height), header);
  bool ok = g.storage->write(slot, header, static_cast<uint32_t>(sizeof(header))) ==
            static_cast<int32_t>(sizeof(header));

  // **A row at a time**: the picture of a cache is in the block of the book and the file does not have to be in memory
  // to be written (docs/46, C11). The line is half a thumbnail at the widest, which is a hundred and twenty-eight bytes.
  uint8_t line[kThumbMax / 2];
  const uint32_t stride = static_cast<uint32_t>((width + 1) / 2);
  for (int32_t y = 0; ok && y < height; ++y) {
    const uint32_t bytes = img::ics_row(static_cast<uint16_t>(width), g.picture_pixels + y * stride, line,
                                        static_cast<uint32_t>(sizeof(line)));
    if (bytes == 0) {
      ok = false;
      break;
    }
    ok = g.storage->write(slot, line, static_cast<int32_t>(bytes)) == static_cast<int32_t>(bytes);
  }
  g.storage->close(slot);

  if (ok) {
    log_printf(pal::kLogInfo, "BOOK", "the cache of the book is written at %s, %dx%d", path,
               static_cast<int>(width), static_cast<int>(height));
  } else {
    // **Half a cache is not a cache**: a flash that filled up in the middle of the write leaves the beginning of a
    // picture there, and it would be read as an `ICS1` that is cut. It goes, and the next open tries again (docs/46, C11).
    g.storage->remove(path);
    log_printf(pal::kLogWarn, "BOOK", "the cache of the book cannot be written at %s", path);
  }

  return ok;
}

// **The face a book carries inside itself** (0.150.0, docs/46 D6): the font entry `name` as an sfnt, whether the file
// of the book already is one or it is a `.woff` that has to be opened table by table first. It is `read` with a bigger
// block and a different question: the app is given the bytes, and making a face out of them is the UI's business.
//
// **Two hundred and fifty-six kilobytes is more than any book's face**, and the sfnt of a woff is the bigger of the
// two: the compressions of a font are between a third and a half. A face that does not fit is refused with its own
// sentence, because an app has to be able to tell that from a book that carries no font at all.
bool font(const char* name, const uint8_t** data, uint32_t& size, const char*& why) {
  pal::MemoryTag who_asks(pal::kMemoryBook, shell::app_id());
  size = 0;
  why = nullptr;
  if (data == nullptr) {
    why = "there is nowhere to put the face of the book";
    return false;
  }
  *data = nullptr;
  if (!g.open || name == nullptr || name[0] == 0) {
    why = "the book is not open";
    return false;
  }

  const int32_t index = g.archive.find(name);
  if (index < 0) {
    why = "the book carries no such file";
    return false;
  }
  const zip::Entry* one = g.archive.at(static_cast<uint16_t>(index));
  if (one == nullptr || one->dir || one->size > kFontFileBytes) {
    why = "the face of the book is bigger than a hundred and twenty-eight kilobytes";
    return false;
  }

  if (g.font_file == nullptr) {
    g.font_file = static_cast<uint8_t*>(pal::extra_memory().allocate(kFontFileBytes, true));
    if (g.font_file == nullptr) {
      why = "there is no room for the face of the book";
      return false;
    }
    g.font_file_bytes = kFontFileBytes;
  }

  uint32_t written = 0;
  if (g.archive.extract(static_cast<uint16_t>(index), g.font_file, g.font_file_bytes, written, g.packed,
                        g.packed_bytes) != zip::kOk) {
    why = "the face of the book cannot be taken out of it";
    return false;
  }

  // **A WOFF2 is not a WOFF**: it is Brotli and a different table model, and this system has no Brotli, so it is said
  // instead of being read wrongly (docs/46, D6).
  if (ttf::is_woff2(g.font_file, written)) {
    why = "the face of the book is a WOFF2, and this reader has no Brotli";
    return false;
  }
  if (!ttf::is_woff(g.font_file, written)) {
    // An sfnt, or bytes that are not a font at all: the UI is the one that says so, and it says it with its reason.
    *data = g.font_file;
    size = written;
    return true;
  }

  const uint32_t need = ttf::woff_sfnt_size(g.font_file, written);
  if (need == 0 || need > kFontSfntBytes) {
    why = "the face of the book is bigger than half a megabyte once it is open";
    return false;
  }
  if (g.font_sfnt == nullptr) {
    g.font_sfnt = static_cast<uint8_t*>(pal::extra_memory().allocate(kFontSfntBytes, true));
    if (g.font_sfnt == nullptr) {
      why = "there is no room for the face of the book";
      return false;
    }
    g.font_sfnt_bytes = kFontSfntBytes;
  }

  uint32_t got = 0;
  if (!ttf::woff_to_sfnt(g.font_file, written, g.font_sfnt, g.font_sfnt_bytes, got)) {
    why = "the face of the book is damaged";
    return false;
  }
  *data = g.font_sfnt;
  size = got;
  return true;
}

bool page(int32_t from, int32_t width, int32_t height, const epub::Style& style, const Fonts& fonts, Page& out) {
  // **And a page is the biggest job this system does** (0.190.26): the tokens of a chapter, the cascade, the line
  // breaking and the glyphs of every word —the drawing of them renews the window, and this is the one that covers the rest—
  // (docs/46, docs/60).
  power::work_cpu("a page of a book");
  out.count = 0;
  out.ended = false;
  out.has_picture = false;
  out.next = 0;
  out.used = 0;
  out.items = g.items;
  out.words = g.words;

  if (!g.open || g.chapter == nullptr || g.chapter_bytes == 0) return false;

  epub::Tokens tokens(reinterpret_cast<const char*>(g.chapter), g.chapter_bytes, from);

  epub::Sheet sheet;
  sheet.items = g.items;
  sheet.items_cap = kItems;
  sheet.words = g.words;
  sheet.words_cap = kWords;

  Fonts given = fonts;
  epub::Metrics metrics;
  metrics.ctx = &given;
  metrics.text_width = width_of;
  metrics.line_height = line_of;

  epub::Pictures pictures;
  pictures.ctx = nullptr;
  pictures.measure = measure_picture;

  epub::Result result;
  if (!epub::layout(tokens, width, height, style, metrics, &pictures, &g.css, sheet, result)) return false;

  out.count = result.count;
  out.ended = result.ended;
  out.has_picture = result.has_picture;
  out.next = result.next;
  out.used = result.used;
  out.overlap = result.overlap;

  // **What the page is, for the finger** (1.1.48): the items stay in the block until the next page, so what is saved
  // here is how many there are and where the next one starts, which is what `word_at` needs to say the end of the last word.
  g.last_count = result.count;
  g.last_next = result.next;

  return true;
}

namespace {

// **The names of an entry, said to the interpreter**: it asks by index and the table of the book answers as long as
// the book is open (docs/46, B6).
const char* name_of(int32_t index) {
  const zip::Entry* one = entry(index);

  return (one != nullptr) ? one->name : nullptr;
}

int32_t chapter_bytes_of(const char* name) {
  int32_t bytes = 0;
  if (chapter(name, bytes) == nullptr) return -1;

  return bytes;
}

// A small file of the book, said to the interpreter: the bytes and their length, or nullptr (docs/46, B6).
const char* read_of(const char* name, uint32_t& size) {
  const char* data = nullptr;
  if (!read(name, &data, size)) return nullptr;

  return data;
}

// **A page laid out and painted in a canvas of an app**: the plan is the paginator's and the pixels are the UI's,
// and they meet here because both halves are the kernel's (docs/46, A5, B3 and D2).
bool page_into(int16_t slot, int32_t from, luabind::BookStyle& style) {
  const ui::Canvas* canvas = ui::at(slot);
  if (canvas == nullptr) return false;

  epub::Style mine;
  mine.body_scale = style.body_scale;
  mine.title_scale = style.title_scale;
  mine.small_scale = style.small_scale;
  mine.indent = style.indent;
  mine.overlap = style.overlap_lines;

  Fonts faces;
  faces.body = &ui::font_face(style.body);
  faces.title = &ui::font_face(style.title);
  faces.small = &ui::font_face(style.small);

  Page laid;
  if (!page(from, canvas->width, canvas->height, mine, faces, laid)) return false;

  if (style.measure) {
    // **The counter has trodden on the glass page** (1.1.48): the items of the block are the ones of the page just laid out,
    // so the glass one will have to be made again when a finger asks for it (docs/46).
    g.glass_is_here = false;
    style.count = laid.count;
    style.next = laid.next;
    style.ended = laid.ended;
    style.used = laid.used;
    style.has_picture = laid.has_picture;
    style.overlap = laid.overlap;
    return true;
  }

  ui::PageFonts paint;
  paint.body = style.body;
  paint.title = style.title;
  paint.small = style.small;
  // **The two tones of the page** (0.137.0, docs/46 C9): a page of a book is ink on paper —level 0 on the white the app
  // cleared its canvas to— and **the dark page is the same page with the two swapped**, the ink white and the paper
  // black. The layout does not change at all: the same words in the same places, which is the whole point of a page of a
  // book in the dark (docs/46, A5).
  const uint8_t ink = style.dark ? 15 : 0;
  // **The pass of the page is chosen by the reader and not by this drawing** (0.200.33, docs/46 C10): the words of a book are
  // two tones and this canvas said `gc16`, so the `du` that `present_page` asks for a turn between two pages of text was
  // promoted to the wash by the strongest region and the two-level pass never happened —the case of the reader saw a
  // whole page of `gc16` where the book asks for `du`—. The text asks for `du` and the reader's `ui.present('gc16')` is the one that
  // raises the pass when the page is not two-tone (docs/30, docs/46 C10, docs/50).
  if (!ui::canvas_book_page(slot, laid.items, laid.words, laid.count, paint, ink, "du")) return false;

  // **And the pictures last**, because a page never puts a word on top of one: a floated picture makes the words
  // go beside it and a plate makes them go under it, so the order of the paint is not the order of the paper
  // (docs/46, A5).
  for (int16_t i = 0; i < laid.count; ++i) {
    const epub::Item& item = laid.items[i];
    if (item.kind != epub::Item::kPicture) continue;

    int32_t w = 0;
    int32_t h = 0;
    if (!load_picture(laid.words + item.text, item.w, item.h, w, h)) continue;
    // **A plate on a dark page is inverted as it is copied** (0.137.0, docs/46 C9): what the cache holds is the picture
    // as the file says it, with its paper white, and a white paper on a black page is a hole in the page.
    ui::canvas_bitmap(slot, item.x, item.y, static_cast<uint16_t>(w), static_cast<uint16_t>(h), g.picture_pixels,
                      static_cast<uint16_t>((w + 1) / 2), "gc16", style.dark);
  }

  // **And this is the page the glass has** (1.1.48): what a finger asks for from now on is this one, and what is saved is
  // how to make it again if the counter treads on it before the finger arrives (docs/46).
  g.glass_from = from;
  g.glass_w = canvas->width;
  g.glass_h = canvas->height;
  g.glass_style = mine;
  g.glass_faces[0] = style.body;
  g.glass_faces[1] = style.title;
  g.glass_faces[2] = style.small;
  g.glass_is_here = true;

  style.count = laid.count;
  style.next = laid.next;
  style.ended = laid.ended;
  style.used = laid.used;
  style.has_picture = laid.has_picture;
  style.overlap = laid.overlap;

  return true;
}

// **A picture of the book on a canvas of an app, by its whole name** (0.144.0, docs/46 C7): the cover of a book is an
// entry of the zip whose name is already resolved against the OPF, and it goes in the middle of the canvas with the
// paper of the book around it. **A picture keeps its paper**: it is not inverted on a dark page, because a negative
// cover is not a cover (docs/46, C9).
bool picture_into(int16_t slot, const char* name) {
  const ui::Canvas* canvas = ui::at(slot);
  if (canvas == nullptr) return false;

  int32_t width = 0;
  int32_t height = 0;
  // **The page is the sheet the cover fills** (docs/46, C7): the picture is made as big as the canvas lets, and a book whose
  // cover is smaller than the page is drawn at the page's size instead of at its own (docs/46, C7).
  if (!load_picture_named(name, canvas->width, canvas->height, true, width, height)) return false;

  const int32_t x = (static_cast<int32_t>(canvas->width) - width) / 2;
  const int32_t y = (static_cast<int32_t>(canvas->height) - height) / 2;

  return ui::canvas_bitmap(slot, static_cast<int16_t>(x), static_cast<int16_t>(y), static_cast<uint16_t>(width),
                           static_cast<uint16_t>(height), g.picture_pixels,
                           static_cast<uint16_t>((width + 1) / 2), "gl16");
}

}  // namespace

// **The same word, said at the door** (1.1.48): the kernel has its `Word` and the interpreter its `BookWord` —the two tables
// cannot see each other— and what is done here is to pour one into the other, field by field and in a single place.
bool word_at_of(int16_t x, int16_t y, luabind::BookWord& out) {
  Word one;
  out = luabind::BookWord();
  if (!word_at(x, y, one)) return false;

  out.at = one.at;
  out.after = one.after;
  out.x = one.x;
  out.y = one.y;
  out.w = one.w;
  out.h = one.h;
  out.text = one.text;
  out.len = one.len;
  out.link = one.link;
  return true;
}

void bind() {
  luabind::BookOps ops;
  ops.open = open;
  ops.close = close;
  ops.entries = entries;
  ops.name = name_of;
  ops.first_chapter = first_chapter;
  ops.chapter = chapter_bytes_of;
  ops.read = read_of;
  ops.books = books;
  ops.book_at = book_at;
  ops.page = page_into;
  ops.picture = picture_into;
  ops.thumbnail = thumbnail;
  ops.picture_why = picture_why;
  ops.font = font;
  ops.anchor = anchor;
  ops.mark = mark;
  ops.text_of = text_of;
  ops.word_at = word_at_of;
  ops.garbled = garbled;

  luabind::set_book_ops(ops);
}

}  // namespace book
}  // namespace kernel

#endif  // LUNOK_GLASS
