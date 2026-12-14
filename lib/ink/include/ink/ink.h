// **The letter a finger draws, put on a grid, and the model that learns how this person writes** (docs/30,
// docs/90): the glyph as the finger drew it, the 7x7 grid the model looks at, and a k-nearest-neighbours classifier over the
// examples the person has drawn —the one that learns in one example and not in a thousand epochs.
//
// **Why not a perceptron** (0.192.71, the conversation with the owner: *«Are perceptrons the best option? (the user will customize
// their strokes, we need something that learns)»*): a linear classifier over 49 cells is a plane per letter, and `c` and `e`
// are not separated by a plane that survives tomorrow's stroke. With three or five examples per character —what a person
// actually draws in a sitting— comparing against the examples themselves wins, learns at the instant and needs no training
// pass; the perceptron's day comes with hundreds of examples. What this library keeps of the idea is the shape of the answer:
// **one score per character**, a **reject threshold**, and the **three best candidates** instead of one guess.
//
// **The grid is 7x7 and two bits** (the owner: *«maybe I am falling short and a bigger matrix is needed, 7x7?»*): with 25 bits a
// hand-written glyph cannot tell `o` from `0` or `c` from `e` —not because the classifier is weak but because the picture has
// lost the information—, and 49 cells is the smallest grid that keeps a letter a letter. Each cell is 0 (nothing), 1 (the path
// crosses it once) or 2 (it crosses twice, or turns inside it, or two strokes meet there), and a thick stroke and a thin one that
// say the same letter **must not** look like two different letters: the level counts passes and not ink.
//
// **Nothing here reserves memory**: the caller hands the glyph, the grid and —for the model— the block of examples it owns. It is the
// same rule that `lib/rle` and `lib/zip` give, and here it counts even more: the model of a keyboard lives in the kernel and the one of an app
// of training lives in the app, and both want the same code (docs/30, docs/75).
#ifndef LUNOK_INK_INK_H
#define LUNOK_INK_INK_H

#include <stddef.h>
#include <stdint.h>

namespace ink {

// ------------------------------------------------------------------ el glif

// **What a finger draws**: the points of one glyph, in the page's pixels, grouped by stroke. A letter of a second and a
// half at the glass's twenty frames a second is some thirty points per stroke; a crossed `t` or a `ç` is three strokes. The
// ceilings are the caller's memory and not a measurement: a glyph that fills them is a glyph nobody drew.
const uint16_t kMaxPoints = 768;
const uint8_t kMaxStrokes = 6;

struct Point {
  int16_t x;
  int16_t y;
};

struct Glyph {
  Point point[kMaxPoints];
  uint16_t count = 0;
  // Where each stroke starts, in `point`. The first one is always zero.
  uint16_t start[kMaxStrokes] = {0};
  uint8_t strokes = 0;
  bool drawing = false;

  void clear();
  // **One more point of the stroke being drawn**: the first one of a stroke opens it, and the finger going up (`lift`) closes
  // it. Answers false when there is no room, which is a glyph nobody drew and not an error to shout about.
  bool add(int16_t x, int16_t y);
  bool lift();
  bool empty() const { return count == 0; }
};

// ------------------------------------------------------------------ the grid

// **Twelve and not seven** (12/12, the owner: *«it does not get a single one right... we will have to widen the data kept about the strokes, the size of
// the grid and the algorithm»*): with the 7x7 grid a cell is fifteen per cent of the letter, so an `e` and a `c` fall in
// the same forty-nine cells and there is no classifier that separates them again. With twelve, the cell is eight per cent and the
// shape of the letter fits in it: one hundred and forty-four cells, thirty-six bytes (docs/30, docs/90).
const uint8_t kSide = 12;
const uint8_t kCells = kSide * kSide;
// A level is two bits, four cells to a byte: thirty-six bytes for the cells of one example.
const uint8_t kCellBytes = (kCells + 3) / 4;

// The three levels of a cell: nothing, crossed once, crossed again (or turned in).
const uint8_t kLevels = 3;
const uint8_t kQuiet = 0;
const uint8_t kThrough = 1;
const uint8_t kTwice = 2;

// **Where the drawing sits inside the field is not there, and it is half a letter** (0.195.0, the owner: *«it does not detect the symbols well… I WANT it to
// understand me»*). The box is found in the glyph itself, so a `-` and a `_` are **literally the same grid**
// —distance 0, measured— and a `.` from a finger that shakes two pixels becomes a line of seven cells. `at_x`, `at_y` and
// `size` are what the centred box throws: where the drawing falls inside the field where it was made, and how much it takes. They are kept in **coarse
// bands** and not in precision, because the same stroke drawn a hair higher or a little bigger must still be the same
// (docs/30, docs/90).
const uint8_t kWhereUnknown = 0xFF;  // a grid made without a field: no place and no size to count

// **The field it was drawn in**: the rectangle the page gave the finger —the paper of the trainer, or the zone of the band— in the
// same coordinates as the points of the glyph. An unknown field (a width or a height of zero) is the old behaviour: the grid is made
// and nothing about the place or the size travels with it (docs/30, docs/90).
struct Field {
  int32_t x = 0;
  int32_t y = 0;
  uint16_t w = 0;
  uint16_t h = 0;
  bool known() const { return w > 0 && h > 0; }
};

// **Where each stroke begins and ends, in thirds of the box** (1.1.47, the owner: *«the Handrwrite must also keep the direction of the
// stroke, that way it will be easier to detect the right character»*): the ink says **where** a stroke is and not **where it goes**, and half a dozen
// characters are the same drawing made backwards —an `n` and a `u`, a `6` and a `9`, a `b` and a `d`—, so what is kept
// with the cells is the third where the finger started and where it lifted, for every stroke and in the order they were made. **Three thirds and not
// seven cells**: the same letter drawn a little lower, or started a hair further on, must still be the same
// (docs/30, docs/90).
const uint8_t kWays = 3;
const uint8_t kGone = 0xFF;  // a stroke that this example does not have

struct Way {
  uint8_t from[kMaxStrokes] = {kGone, kGone, kGone, kGone, kGone, kGone};
  uint8_t to[kMaxStrokes] = {kGone, kGone, kGone, kGone, kGone, kGone};
};

struct Grid {
  uint8_t cell[kCells] = {0};
  // **What the grid cannot say and yet is the letter**: the number of strokes (`l` and `i` are one line and one line
  // and a dot) and the shape of the box (`-`, `|` and `o` are the same ink in three proportions). They travel with the cells
  // and the distance counts them, because an `l` and an `i` cannot be separated with forty-nine cells.
  uint8_t strokes = 0;
  uint8_t aspect = 0;  // the width over the longest side, in eighths: 8 is square or wider, 1 is a hair
  // Where the ink sits in the field it was drawn in, in eighths of it (0 is the left or the top edge, 8 the right or the
  // bottom), and how much of the field it takes (0 is a jot, 8 fills it). `kWhereUnknown` when the caller has no field.
  uint8_t at_x = kWhereUnknown;
  uint8_t at_y = kWhereUnknown;
  uint8_t size = kWhereUnknown;
  // **The lap the path makes** (1.1.78, the owner: *«the number of strokes, the direction the tempo and the turns? it is information we have…
  // they would help to sift before trying»*): `winding` is how much the finger has turned, in eighths of a lap and **unsigned** —an `o`
  // made to the right and the same one made to the left are the same letter—. It is what the ink cannot say: an `o` (seven or
  // eight octants) and a `c` (six) are the same cell to the same cell, and an `s` (three) and an `l` (none) are also one
  // line to the other (measured in `test_ink`, docs/30, docs/90).
  // **Reversals were tried and are not there**: counting them gave eight in a small circle and none in the same
  // circle drawn big, because the sign of a fifteen-degree turn is decided by rounding, so the number was noise with
  // forma de dada.
  // **`kWhereUnknown` means this grid does not know it** —one made by hand, or a sample of an older model— and then it does not
  // count in the distance, which is what makes what a person had learned keep working (docs/30).
  uint8_t winding = kWhereUnknown;
  // **The direction of every stroke** (1.1.47): what the ink cannot say and what separates two characters that make the same drawing.
  Way way;
  uint8_t inked() const;
};

// **The drawing, put on the grid** (docs/90): the box of the glyph is found, the stroke is scaled by **its longest side**
// —so a `-` stays thin and a `1` stays tall instead of both being stretched into squares— and every segment is walked in half
// a cell's steps, counting how many times the path enters each cell. Speed does not count: the steps are geometric and not the
// samples of the finger, so the same stroke drawn quickly and slowly gives the same grid.
//
// Answers false when there is nothing to put on the grid.
bool raster(const Glyph& g, Grid& out);

// **With the field it was drawn in** (0.195.0): the same, and the three numbers of where and how big are filled from the box of the
// field. It is what separates a `-` from a `_` and a `.` from a `-`, and the field is the box where the person draws —the paper of the
// keyboard, or the area of the band— and not the whole page (docs/30, docs/90).
bool raster(const Glyph& g, const Field& where, Grid& out);

// The same, from an array of points of one stroke: what a page that has its own path (the trainer) hands over.
bool raster(const Point* points, uint16_t count, Grid& out);
bool raster(const Point* points, uint16_t count, const Field& where, Grid& out);

// **A tap is a dot** (0.195.0): a glyph made of a single press is a `.` and not a refusal —before it was refused and the dot could not be
// written—; what separates it from a line is its `size`, which with a field is zero bands (docs/30).

// ------------------------------------------------------------------ el model

// **What the answer of a letter is**: the three best characters, each with the distance of its nearest example, and
// whether the first one is far enough from the second to be typed without asking. Learn from the answer: a tap on one of the
// three candidates is an example with a label, and the model improves with use (the owner: *«the user will customize their strokes»*).
const uint8_t kCandidates = 3;
// **The three numbers of the decision, and where they come from** (0.192.71): measured on the scale `distance` gives, where the same circle
// drawn at two radii is 0 and two different letters are 25 to 110 apart. A glyph whose nearest example is beyond `kFar` is no
// character of this model —the band says "no" instead of typing a letter nobody drew—, one nearer than `kNear` with a margin of
// `kMargin` over the second is typed without asking, and the rest are the strip of candidates (docs/90).
// **The three numbers, measured with the grid of twelve** (12/12, and the measurement is on the sheet of 1.1.54): over a hundred
// synthetic glyphs —the same letter drawn with scale, place and tremor, and the letters between them— the within-letter distance of
// a twelve grid has its median at 63 and its ninety-fifth at 113 (it was 45 and 93 with the seven grid, so the distance
// doubles with the cells), and the one of two different letters has its one per cent at 72. So `kFar` lets in what a person
// can draw of the same letter, `kNear` is the hit that is typed without asking, and `kMargin` the lead it must have over the second
// (docs/30, docs/90).
const uint16_t kFar = 140;
const uint16_t kMargin = 20;
const uint16_t kNear = 40;

struct Example {
  Grid grid;
  char text;
};

struct Guess {
  char text;
  uint16_t distance;
};

// **What the last drawing has left** (1.1.69): the glyph a finger made —its strokes, its points and the time it took— and what
// the model has said of it, with the twelve-by-twelve grid that the classifier compares. A page that teaches the band, or one
// that wants to keep the drawing an app did not understand, reads this and has everything (docs/30, docs/70). It lives here and
// not in `kernel/ui.h` because the bridge of the interpreter cannot include the kernel's UI, so what the two sides
// have to say the same has to live next to the model.
struct Reading {
  bool any = false;
  char text = '\0';
  uint8_t strokes = 0;
  uint8_t side = 0;   // the grid is `side` x `side` and `cells` carries the levels of the first `side * side`
  uint16_t points = 0;
  uint32_t ms = 0;
  uint16_t distance = 0;
  uint32_t seq = 0;   // how many glyphs the band has closed: a page that is not written into reads the new ones by this
  uint8_t cells[kCells] = {};
};

struct Answer {
  bool any = false;
  bool confident = false;
  uint8_t count = 0;
  Guess top[kCandidates];
};

// **The distance of two grids**: the cells first —a level of difference is a level of ink— and then the things the
// cells cannot say: the number of strokes, which weighs the most because it is structure, the shape of the box, the **direction of
// every stroke** —where it begins and ends—, and the place and the size inside the field when both grids have them (one that does not have them does not
// count in these three, so an old model and a drawing without a field are compared as always) (docs/30, docs/90).
uint16_t distance(const Grid& a, const Grid& b);

// **The examples of a person, and that is it**. The model is a view of a block the caller owns (`examples`, `capacity`) and the
// number in it: no allocation, no file, no training epochs. `add` keeps one copy of each —the same grid with the same label
// twice is one example and not two— and answers false when the block is full or the glyph is empty.
struct Model {
  Example* examples = nullptr;
  uint16_t capacity = 0;
  uint16_t count = 0;

  bool usable() const { return examples != nullptr && capacity > 0; }
  bool add(const Grid& grid, char text);
  Answer guess(const Grid& grid) const;
  // How many examples each character has; the trainer counts with this and the band says which letters it knows.
  uint16_t examples_of(char text) const;
  // **Erasing the ones of a character** (0.192.86): a wrong example is the one thing a person cannot take back any other way, and the
  // model has no identifiers —the samples of a letter are all the ones that carry its label and that is it—, so what
  // is done is to take them all out and write the others over again. It returns how many went (docs/30, docs/90).
  uint16_t remove_of(char text);
  void clear() { count = 0; }
};

// ------------------------------------------------------------------ the file

// **The model as it lives on the volume** (docs/70): a header of eight bytes and sixteen per example, that is four kilobytes for
// dues-centes cinquanta-sis mostres. The magic says it is a model of this system, the side and the levels say which grid it
// was drawn on —a model of another grid is refused and not read as rubbish— and the count says how much to read.
//
//   `I` `N` `K` `5` · side · levels · count (little endian, two bytes)
//
// and then, per example, thirteen bytes of two-bit cells (four to a byte, the last one with three spare), the label, the
// strokes and the aspect, three more of the place and the size in the field, twelve of the way —where each of the six strokes
// began and ended, a byte each— and **one of the winding** (1.1.78).
//
// **`INK2` and not `INK1`** (0.195.0): a file of sixteen bytes per example read as nineteen is rubbish with a shape, so the
// name changes and the old models are refused with the same message as always —«is not a model of this grid»— instead of being used
// with numbers that are not there (docs/70).
// **And `INK3` since 1.1.47**: the way of the strokes is twelve more bytes per example, and a file of nineteen read as thirty-one
// is the same kind of rubbish, so the mark changes again. **But this time the old one is read**: the nineteen bytes of
// an `INK2` are the first nineteen of an `INK3`, so what a person had learned with the earlier version stays and what
// is added afterwards already carries the direction —the old samples do not have it and do not count in this part of the distance, which is what
// what `kGone` does— (docs/30, docs/70).
const uint8_t kMagic[4] = {'I', 'N', 'K', '5'};
// **And `INK5` since 1.1.78**: the lap byte goes **at the end** of each example, so an `INK4` is read as always
// —its samples do not know the lap and do not count in this part of the distance— and only what is learned from now on carries it. The earlier mark is the one read with one byte less per sample and the one before that (forty-nine cells read
// as one hundred and forty-four) is refused with the message as always (docs/30, docs/70).
const uint8_t kMagicBefore[4] = {'I', 'N', 'K', '4'};
const uint8_t kHeaderBytes = 8;
// The cells, the label, the strokes, the proportion, the place and the size —**six numbers and not five**—, and the twelve bytes of the
// direction. **The count was one byte short** (1.1.61): `save` wrote the six and advanced five, so each example left the
// next one a byte further than the header said, the save was read shifted —the model came back as rubbish and there was no
// way to keep the learning— and the last byte went outside the block the save had asked for: the board's heap
// caught it as «Bad tail … Expected 0xbaad5678 got 0xbaad56ff» and rebooted. The file goes from fifty-three to fifty-four
// bytes per sample, and the ones there have been until now (which were already misaligned) are refused and taught again (docs/30, docs/70).
const size_t kExampleBytes = kCellBytes + 7 + 2 * kMaxStrokes;

// What `save` needs, and what a caller budgets before it writes: the header and the examples that are there.
size_t blob_bytes(const Model& model);

// **Writes and reads the model**, with the caller's buffer and its capacity. `save` answers the bytes written or 0 when there is
// no room; `load` fills the model up to its capacity and answers **whether the blob is a model of this grid at all** —a file of
// another version or another grid is refused and the model is left empty—, and how many samples have gone in is said by
// `model.count`.
size_t save(const Model& model, uint8_t* out, size_t cap);
bool load(Model& model, const uint8_t* in, size_t len);

}  // namespace ink

#endif  // LUNOK_INK_INK_H
