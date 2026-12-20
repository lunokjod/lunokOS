// **The pictures a page can carry**, read the way this project reads everything (docs/30): the file is the
// caller's bytes, the rows come out four bits a pixel in the packing the glass takes, and there is no
// allocation of its own —a decoder that needs memory is given a block by the caller and says so when it
// does not fit—.
//
// What is here is what a board can use: a **BMP** of the kinds every paint program writes, a **PNG** with
// its filters and its palette, a **GIF** —the first frame, which is what an e-ink page shows—, a **JPEG** of
// the baseline kind that a camera and a phone write, an **ICO** (which is a BMP or a PNG inside a
// directory), and the **netpbm** family (`PBM`, `PGM`, `PPM`) that is what a script writes without a
// library. The list of formats a page thinks of as pictures is in docs/30; what is **not** read is refused
// with a reason and never guessed.
//
// The output is **one byte per two pixels, the left one in the high nibble**, which is the glass, the
// canvas of an app and the blob of a font's glyphs: a picture drawn on a page is a copy and not a
// conversion (docs/50, docs/75). Colour becomes grey with the luminance of the sRGB primaries and an
// ordered dither, because a photograph in sixteen levels without a dither is a poster and a photograph
// with one is a photograph (docs/30, docs/85).
#ifndef LUNOK_IMG_IMG_H
#define LUNOK_IMG_IMG_H

#include <stdint.h>

namespace img {

// What came out of it, and the reason when nothing did. A plain enum like the HAL's: the answer is asked
// for on nearly every line of a decoder and `Status::kBadData` three hundred times hides the tables it
// sits between.
enum Status : uint8_t {
  kOk = 0,
  kUnknown,      // the first bytes are not a signature this reader knows
  kBadData,      // a number that does not fit, a table that points nowhere
  kUnsupported,  // a picture of this family that this reader does not read yet (an interlaced PNG, a
                 // progressive JPEG, a JPEG in CMYK), said instead of drawn wrong
  kTruncated,    // the file ended in the middle of the picture
  kNoRoom,       // the scratch the caller gave is smaller than this picture needs
};

// What the header says, without decoding a pixel. `format` is a word of four letters and it lives in the
// decoder, not in the caller's memory.
struct Info {
  const char* format = "";
  uint16_t width = 0;
  uint16_t height = 0;
  uint8_t depth = 0;  // bits per pixel of the file, which is not the eight of a grey scale
};

// **A picture comes out a row at a time**, in order and from the top, and the caller decides what to do
// with each one: a page copies it, a test reads it, a thumbnail shrinks it as it goes. The bytes are
// `(width + 1) / 2` and the last nibble of an odd row is zero, so a row is a whole number of bytes and a
// caller may copy it entire (docs/30, docs/50).
typedef void (*RowFn)(void* ctx, uint16_t y, const uint8_t* packed);

struct RowSink {
  RowSink(RowFn row_writer, void* context) : write(row_writer), ctx(context) {}
  RowFn write;
  void* ctx;
};

// **What the decoder needs besides the file**, in bytes: a PNG has to be inflated into something, a JPEG
// keeps a band of samples for each component, and every family builds the row it hands to the sink. **The
// state of a decoder lives in this block and not on the stack** (0.118.0): the table of a GIF is twelve
// kilobytes, the header of a JPEG three and a half, and the task that runs an app has six or seven —the
// board answered a page of pictures with a stack overflow in `loopTask`—. It is asked before the file is
// read, so the caller allocates once and knows the price of the picture it is about to load; a block
// smaller than this number is refused with `kNoRoom` and never written past (docs/75, docs/85).
uint32_t scratch_bytes(const uint8_t* data, uint32_t len);

// Reads the header only: the size, the depth and the family, for an app that wants to lay a picture out
// before decoding it (docs/30).
Status read_info(const uint8_t* data, uint32_t len, Info& out);

// **The tone of a conversion** (1.0.12): the curve with which the grey of a pixel becomes a level of the screen, and it is **a gamma**: 1.0 is the
// line of always (the grey as it is) and a bigger number darkens the mid tones and leaves the paper and the ink where they were. It is what
// makes an OpenStreetMap map readable in sixteen levels —its paper is 242 and its building 213, so fourteen and thirteen out of
// sixteen, and without the curve the drawing is a wash—, and what it must **not** touch is the face of a book: the gamma belongs to what the
// drawing asks for and goes back to 1.0 when it is done (docs/30, docs/46).
//
// It is saved in a table of 256 entries and not computed at every pixel: a photo of these is sixty-five thousand pixels and a `powf`
// per pixel would be half a second per piece (docs/75).
void set_tone(float gamma);
float tone();

// Decodes the whole picture. `scratch` is the block `scratch_bytes` asked for; a decoder that needs more
// than it has says `kNoRoom` and not a wrong picture. The sink is called once per row from zero to
// `height - 1`, and a picture whose rows are all read is `kOk` (docs/30).
// **The transparency of a picture, when the caller wants it** (0.169.0): `mask` is asked for a row of `(width + 1) / 2`
// bytes **before** the colours of that row, one nibble a pixel, `15` where the picture has a pixel and `0` where it leaves
// whatever is under it. Only the families that carry a transparency give it —a PNG of any of its kinds and its palette—;
// a picture of a family without one is drawn as if everything were there, and a caller that does not ask gives `nullptr`
// and pays not one byte for a feature it does not use (docs/30, docs/75). The row the sink is given belongs to the caller
// and is only good until the next row.
Status decode(const uint8_t* data, uint32_t len, const RowSink& sink, uint8_t* scratch, uint32_t cap,
              const RowSink* mask = nullptr);

// **A sprite cut out of an RLE2 atlas** (docs/30): the pack (`CRP2`) stores the trimmed sprites of a sheet packed
// together in one RLE2 picture, and a sprite is its rectangle `x, y, w, h` inside that picture. The sink is called
// once per row of the crop, from zero to `h - 1`, with the `w` pixels of the crop as `decode` would give them for
// a picture of that size; the scratch block is the one `scratch_bytes` asks for the atlas. `erase` is a list of
// `erase_count` rectangles, four `uint16_t` each (`x, y, w, h`, in the atlas's own pixels), of other sprites that
// lie inside the crop and are cleared from it before the row is handed over — a sprite packed in the transparent
// part of another leaves its ink there (docs/30).
Status decode_rle2_crop(const uint8_t* data, uint32_t len, uint16_t x, uint16_t y, uint16_t w, uint16_t h,
                        const uint16_t* erase, uint8_t erase_count, const RowSink& sink, uint8_t* scratch,
                        uint32_t cap, const RowSink* mask = nullptr);

// **The cache of this system, written** (0.146.0, docs/46 C11): `ICS1`, the width and the height as two little-endian
// words and the rows of a picture two pixels a byte, the left one in the high nibble — the same bytes `decode` reads
// back, which is the whole point of a cache: one app writes the face of a book and the next one draws it (docs/30).
//
// A **width that is not even** is written one column wider and the last pixel of every row is paper, because two pixels
// share a byte and a reader that trusted an odd header would read every row after the first a nibble off. The three
// calls are the header, one row and the size of the whole file, so a writer that has the picture a row at a time —a
// decoder of this same library, a thumbnail being scaled— never holds the file in memory (docs/75).
uint32_t ics_bytes(uint16_t width, uint16_t height);
void ics_header(uint16_t width, uint16_t height, uint8_t out[8]);
uint32_t ics_row(uint16_t width, const uint8_t* row, uint8_t* out, uint32_t cap);

// **A picture goes out as well as it comes in** (0.192.51, the owner: *«If exporting the image to png is too heavy for the lua app, may it
// faci el sistema (li passes el canvas i ell guarda)»*): the caller hands the picture the way the glass already has it —two pixels a
// byte, the left one in the high nibble— and a sink, and this writes a **PNG** of eight bits of grey with the level times seventeen,
// which is what the panel taught the eye. **No allocation, no deflate**: the stream is stored with its three bytes of the zlib header
// and its blocks of raw rows, so what it costs is the thread and not the compression, and the result is read by any program
// (docs/30, docs/50).
//
// **And `ICS1` is the other half**: `ics_bytes`/`ics_header`/`ics_row` from up there write the format of this system, and what reads
// it is this same `decode` —a photo that one page writes is painted by the next, which is what makes the cache of a book
// be a picture (docs/46, C11)—.
//
// What writes is the app or the kernel, and the sink is what decides where it goes: a file of the card, another sink, a test. The output
// buffer is the module's and it goes through it one piece at a time, so a photo of half a megabyte does not ask for half a megabyte (docs/75).
class PngSink {
 public:
  virtual ~PngSink() {}
  virtual bool write(const uint8_t* data, uint32_t len) = 0;
};

uint32_t png_bytes(uint16_t width, uint16_t height);
bool png_write(uint16_t width, uint16_t height, const uint8_t* packed, uint32_t stride, PngSink& sink);

// **The image of a font that gives one row at a time** (0.192.59): the `png_write` of above wants the whole photo in one block, and a
// screenshot has it on the screen: asking for two hundred and sixty kilobytes to copy it is a block this board may not have and
// a copy that is of no use. With this the file is written **while it is read**, row by row, with the same bytes (docs/75).
class RowSource {
 public:
  virtual ~RowSource() {}
  // The row `y` —two pixels a byte, the left one in the high nibble— and the bytes between two of them. False when the picture
  // has no more rows, which is a file that ends before its header says.
  virtual bool row(uint16_t y, const uint8_t*& packed, uint32_t& stride) = 0;
};

bool png_write_rows(uint16_t width, uint16_t height, RowSource& source, PngSink& sink);

}  // namespace img

#endif  // LUNOK_IMG_IMG_H
