// **The glyph, the grid and the model that learns a hand** (docs/30, docs/90): the three pieces of the handwriting keyboard that
// this system has to get right without a board under it —a glyph drawn with a finger becomes a 7x7 grid that says something, two
// different letters are far apart and two drawings of the same letter are near, a letter nobody taught is refused instead of
// guessed, and a model goes to a file and comes back the same.
//
// **The strokes here are made with arithmetic and not with a finger**: a circle, a `c` that is the same circle with a gap, a
// line, a stick and a stick with a dot. It is enough to say that the pipeline separates what a hand separates; the rest is the
// trainer's accuracy, which is measured on the glass and not here.
#include <math.h>
#include <stddef.h>
#include <string.h>

#include <unity.h>

#include "ink/ink.h"

void setUp(void) {}

void tearDown(void) {}

namespace {

// **A stroke from a curve**: `from` and `to` in degrees, so a circle and a `c` are the same code with a different gap.
void an_arc(ink::Glyph& g, double cx, double cy, double r, double from, double to, int steps) {
  for (int i = 0; i <= steps; ++i) {
    const double at = from + (to - from) * i / steps;
    g.add(static_cast<int16_t>(cx + r * cos(at * M_PI / 180.0)),
          static_cast<int16_t>(cy + r * sin(at * M_PI / 180.0)));
  }
  g.lift();
}

// A straight line, drawn in twenty-one points like a finger would.
void a_line(ink::Glyph& g, int16_t x0, int16_t y0, int16_t x1, int16_t y1) {
  for (int i = 0; i <= 20; ++i) {
    g.add(static_cast<int16_t>(x0 + (x1 - x0) * i / 20), static_cast<int16_t>(y0 + (y1 - y0) * i / 20));
  }
  g.lift();
}

void a_circle(double r, ink::Grid& out) {
  ink::Glyph g;
  an_arc(g, 150, 150, r, 0, 360, 48);
  TEST_ASSERT_TRUE(ink::raster(g, out));
}

void a_cee(ink::Grid& out) {
  ink::Glyph g;
  an_arc(g, 150, 150, 40, 45, 315, 40);
  TEST_ASSERT_TRUE(ink::raster(g, out));
}

void a_bar(ink::Grid& out) {
  ink::Glyph g;
  a_line(g, 110, 150, 190, 150);
  TEST_ASSERT_TRUE(ink::raster(g, out));
}

void a_stick(ink::Grid& out) {
  ink::Glyph g;
  a_line(g, 150, 110, 150, 190);
  TEST_ASSERT_TRUE(ink::raster(g, out));
}

// **La `i`: la barra i el punt**, which is the pair a 7x7 cannot tell apart from an `l` by its cells alone.
void an_eye(ink::Grid& out) {
  ink::Glyph g;
  a_line(g, 150, 120, 150, 190);
  g.add(150, 105);
  g.lift();
  TEST_ASSERT_TRUE(ink::raster(g, out));
}

// **An `s`**: two curves that turn in opposite directions, which is what tells it apart from an `l` when the cells are the same —a
// line that turns and comes back (docs/30, docs/90). Two Bezier curves and not two arcs, because two arcs of the same circle turn in
// el mateix sentit i sumen la volta sencera.
void an_ess(ink::Glyph& g) {
  for (int i = 0; i <= 20; ++i) {
    const double t = static_cast<double>(i) / 20;
    const double u = 1 - t;
    g.add(static_cast<int16_t>(u * u * u * 190 + 3 * u * u * t * 130 + 3 * u * t * t * 130 + t * t * t * 190),
          static_cast<int16_t>(u * u * u * 120 + 3 * u * u * t * 120 + 3 * u * t * t * 180 + t * t * t * 180));
  }
  for (int i = 0; i <= 20; ++i) {
    const double t = static_cast<double>(i) / 20;
    const double u = 1 - t;
    g.add(static_cast<int16_t>(u * u * u * 190 + 3 * u * u * t * 130 + 3 * u * t * t * 130 + t * t * t * 190),
          static_cast<int16_t>(u * u * u * 180 + 3 * u * u * t * 180 + 3 * u * t * t * 120 + t * t * t * 120));
  }
  g.lift();
}

void a_zigzag(ink::Grid& out) {
  ink::Glyph g;
  a_line(g, 110, 120, 190, 130);
  a_line(g, 190, 130, 110, 180);
  a_line(g, 110, 180, 190, 190);
  TEST_ASSERT_TRUE(ink::raster(g, out));
}

// **The paper it is drawn on**: four hundred by three hundred pixels, which is what a page gives a finger (docs/30).
ink::Field a_paper() {
  ink::Field paper;
  paper.w = 400;
  paper.h = 300;
  return paper;
}

// A block the model looks at, like the one the kernel owns.
ink::Example g_block[64];
ink::Model a_model() {
  ink::Model model;
  model.examples = g_block;
  model.capacity = 64;
  return model;
}

}  // namespace

// **Where the ink falls inside the paper is half a letter** (0.195.0, the owner: *«it does not detect the symbols well… I WANT it to understand me»*): a `-` in the
// middle of the paper and a `_` at the foot are the same drawing —the same cells, the same proportion, one stroke— so the only thing that
// can tell them apart is where they have fallen. With no field both distances are zero, which is what there was and what this change fixes
// (docs/30, docs/90).
void test_a_dash_and_an_underline_are_two_drawings_when_the_field_is_known(void) {
  const ink::Field paper = a_paper();
  ink::Glyph dash;
  a_line(dash, 110, 150, 190, 150);
  ink::Glyph under;
  a_line(under, 110, 260, 190, 260);
  ink::Grid on_the_middle;
  ink::Grid at_the_bottom;
  TEST_ASSERT_TRUE(ink::raster(dash, paper, on_the_middle));
  TEST_ASSERT_TRUE(ink::raster(under, paper, at_the_bottom));
  // **The drawing is the same**: the difference is not the shape, and that is the whole point.
  for (uint8_t i = 0; i < ink::kCells; ++i) {
    TEST_ASSERT_EQUAL_UINT8(on_the_middle.cell[i], at_the_bottom.cell[i]);
  }
  TEST_ASSERT_EQUAL_UINT8(8, on_the_middle.aspect);
  TEST_ASSERT_EQUAL_UINT8(8, at_the_bottom.aspect);
  // **And the place, no**: low in the paper against the middle of it, and far enough that no model confuses them.
  TEST_ASSERT_TRUE(on_the_middle.at_y < at_the_bottom.at_y);
  TEST_ASSERT_GREATER_THAN(ink::kNear, ink::distance(on_the_middle, at_the_bottom));
  // **With no field there is nothing to say**, which is the behaviour of always and what a caller that does not pass it still sees.
  ink::Grid plain_one;
  ink::Grid plain_two;
  TEST_ASSERT_TRUE(ink::raster(dash, plain_one));
  TEST_ASSERT_TRUE(ink::raster(under, plain_two));
  TEST_ASSERT_EQUAL_UINT16(0, ink::distance(plain_one, plain_two));
  TEST_ASSERT_EQUAL_UINT8(ink::kWhereUnknown, plain_one.at_y);
}

// **A touch is a dot and not a refusal** (0.195.0): a finger that pressed and nothing else used to be refused —«a press is not a
// letter»— and the `.` could not be written. Now it is a glyph of one cell, and what separates it from a line is how much of the paper it takes
// (docs/30, docs/90).
void test_a_tap_is_a_dot_and_not_a_dash(void) {
  const ink::Field paper = a_paper();
  ink::Glyph tap;
  TEST_ASSERT_TRUE(tap.add(150, 150));
  TEST_ASSERT_TRUE(tap.lift());
  ink::Grid dot;
  TEST_ASSERT_TRUE_MESSAGE(ink::raster(tap, paper, dot), "a tap is a dot");
  TEST_ASSERT_EQUAL_UINT8(1, dot.inked());
  ink::Glyph dash;
  a_line(dash, 110, 150, 190, 150);
  ink::Grid line;
  TEST_ASSERT_TRUE(ink::raster(dash, paper, line));
  TEST_ASSERT_TRUE(dot.size < line.size);
  TEST_ASSERT_GREATER_THAN(ink::kNear, ink::distance(dot, line));
}

// **And the same stroke a little higher is the same stroke**: the place has to separate a `-` from a `_` and not a stroke from itself
// drawn a little higher, or the model would ask a second time for every stroke the person draws (docs/90).
void test_a_stroke_drawn_a_little_higher_is_the_same_stroke(void) {
  const ink::Field paper = a_paper();
  ink::Glyph here;
  a_line(here, 110, 150, 190, 150);
  ink::Glyph a_bit_higher;
  a_line(a_bit_higher, 110, 162, 190, 162);  // twelve pixels of three hundred: less than an eighth of the paper
  ink::Grid one;
  ink::Grid two;
  TEST_ASSERT_TRUE(ink::raster(here, paper, one));
  TEST_ASSERT_TRUE(ink::raster(a_bit_higher, paper, two));
  TEST_ASSERT_EQUAL_UINT8(one.at_y, two.at_y);
  TEST_ASSERT_EQUAL_UINT16(0, ink::distance(one, two));
}

// **And the model reads them apart** (0.195.0): the two lines of the first case, taught as two characters and read with the
// paper they have, which is what the band and the app really do (docs/30, docs/90).
void test_the_model_reads_a_dash_and_an_underline_apart(void) {
  ink::Model model = a_model();
  const ink::Field paper = a_paper();
  ink::Glyph dash;
  a_line(dash, 110, 150, 190, 150);
  ink::Glyph under;
  a_line(under, 110, 260, 190, 260);
  ink::Grid on_the_middle;
  ink::Grid at_the_bottom;
  TEST_ASSERT_TRUE(ink::raster(dash, paper, on_the_middle));
  TEST_ASSERT_TRUE(ink::raster(under, paper, at_the_bottom));
  TEST_ASSERT_TRUE(model.add(on_the_middle, '-'));
  TEST_ASSERT_TRUE(model.add(at_the_bottom, '_'));
  const ink::Answer read_a_dash = model.guess(on_the_middle);
  TEST_ASSERT_TRUE(read_a_dash.any);
  TEST_ASSERT_EQUAL_CHAR('-', read_a_dash.top[0].text);
  TEST_ASSERT_TRUE(read_a_dash.confident);
  const ink::Answer read_an_underline = model.guess(at_the_bottom);
  TEST_ASSERT_TRUE(read_an_underline.any);
  TEST_ASSERT_EQUAL_CHAR('_', read_an_underline.top[0].text);
  TEST_ASSERT_TRUE(read_an_underline.confident);
}

// **The same drawing made backwards is another character** (1.1.47, the owner: *«the Handrwrite has to save the direction of the stroke too,
// that way it will be easier to detect the correct character»*): a `c` and the same `c` drawn from the other end are the same ink —the same
// cells, the same proportion, one stroke— and what separates them is **where the finger begins and where it ends**. With the direction, two letters that
// make the same drawing (an `n` and a `u`, a `6` and a `9`) can be learned and read apart; without it, the distance is zero, the
// model takes them for the same one and always answers the first one that was taught to it (docs/30, docs/90).
void test_the_same_ink_drawn_the_other_way_is_another_character(void) {
  const ink::Field paper = a_paper();
  ink::Glyph left_to_right;
  a_line(left_to_right, 110, 150, 190, 150);
  // **The same path started from the other end, and the same points**: a stroke computed backwards is not the same list of pixels
  // (the arithmetic rounds the other way), and what this case wants to prove is the direction and not the drawing, so what is done is
  // to give it the path from before backwards (docs/30, docs/90).
  ink::Glyph right_to_left;
  for (uint16_t i = left_to_right.count; i > 0; --i) {
    TEST_ASSERT_TRUE(right_to_left.add(left_to_right.point[i - 1].x, left_to_right.point[i - 1].y));
  }
  TEST_ASSERT_TRUE(right_to_left.lift());
  ink::Grid one;
  ink::Grid two;
  TEST_ASSERT_TRUE(ink::raster(left_to_right, paper, one));
  TEST_ASSERT_TRUE(ink::raster(right_to_left, paper, two));
  // **The cells, the proportion and the strokes do not see it**: the two drawings are the same picture of the same ink, down to the cell.
  for (uint8_t i = 0; i < ink::kCells; ++i) TEST_ASSERT_EQUAL_UINT8(one.cell[i], two.cell[i]);
  TEST_ASSERT_EQUAL_UINT8(one.aspect, two.aspect);
  TEST_ASSERT_EQUAL_UINT8(one.strokes, two.strokes);
  TEST_ASSERT_EQUAL_UINT8(one.at_x, two.at_x);
  TEST_ASSERT_EQUAL_UINT8(one.at_y, two.at_y);
  TEST_ASSERT_EQUAL_UINT8(one.size, two.size);
  // **And the path, yes**: the beginning of one is the end of the other, and the distance counts it.
  TEST_ASSERT_EQUAL_UINT8(two.way.from[0], one.way.to[0]);
  TEST_ASSERT_EQUAL_UINT8(two.way.to[0], one.way.from[0]);
  TEST_ASSERT_TRUE(one.way.from[0] != one.way.to[0]);
  TEST_ASSERT_GREATER_THAN_UINT16(0, ink::distance(one, two));
  // **And the model reads each one with its own name**, which is what it could not do when the direction was not there: with both distances at
  // zero it always answered the first one that was taught to it.
  ink::Model model = a_model();
  TEST_ASSERT_TRUE(model.add(one, 'c'));
  TEST_ASSERT_TRUE(model.add(two, 'e'));
  const ink::Answer read_one = model.guess(one);
  TEST_ASSERT_TRUE(read_one.any);
  TEST_ASSERT_EQUAL_CHAR('c', read_one.top[0].text);
  TEST_ASSERT_TRUE(read_one.confident);
  const ink::Answer read_two = model.guess(two);
  TEST_ASSERT_TRUE(read_two.any);
  TEST_ASSERT_EQUAL_CHAR('e', read_two.top[0].text);
  TEST_ASSERT_TRUE(read_two.confident);
  // **And the file takes it with it too**: the direction is twelve bytes per example and a model read back is the same model.
  static uint8_t blob[512];
  // **The mark of the file** (1.1.78): the format says which one it is, so what is written says so and what reads an earlier
  // version —the one of the direction and the one of the turn— stays with what it knows (docs/70).
  TEST_ASSERT_EQUAL_CHAR('5', static_cast<char>(ink::kMagic[3]));
  const size_t written = ink::save(model, blob, sizeof(blob));
  TEST_ASSERT_EQUAL_UINT32(static_cast<uint32_t>(ink::kHeaderBytes + 2 * ink::kExampleBytes),
                           static_cast<uint32_t>(written));
  ink::Example other_block[8];
  ink::Model back;
  back.examples = other_block;
  back.capacity = 8;
  TEST_ASSERT_TRUE(ink::load(back, blob, written));
  TEST_ASSERT_EQUAL_UINT16(2, back.count);
  TEST_ASSERT_EQUAL_UINT8(one.way.from[0], back.examples[0].grid.way.from[0]);
  TEST_ASSERT_EQUAL_UINT8(one.way.to[0], back.examples[0].grid.way.to[0]);
  TEST_ASSERT_EQUAL_UINT8(two.way.from[0], back.examples[1].grid.way.from[0]);
  const ink::Answer read_back = back.guess(two);
  TEST_ASSERT_TRUE(read_back.any);
  TEST_ASSERT_EQUAL_CHAR('e', read_back.top[0].text);
}

// **The grid says where the ink is**: a circle inks a ring and the middle stays quiet, so what the model looks at is the
// drawing and not a step of greys.
void test_a_circle_inks_a_ring_and_keeps_the_middle_quiet(void) {
  ink::Grid circle;
  a_circle(40, circle);
  TEST_ASSERT_TRUE(circle.inked() > 8);
  // **The middle cell is the middle of the grid** (12/12): with the seven grid the middle was `3,3` and with twelve it is `6,6`,
  // so the question is asked with the number of the grid and not with one written there by hand (docs/30, docs/90).
  TEST_ASSERT_EQUAL_UINT8(ink::kQuiet, circle.cell[(ink::kSide / 2) * ink::kSide + ink::kSide / 2]);
  // **And the box is square**: 8 eighths, which is what a `-` does not have.
  TEST_ASSERT_EQUAL_UINT8(8, circle.aspect);
  TEST_ASSERT_EQUAL_UINT8(1, circle.strokes);
}

// **The model of the earlier grid is refused** (12/12): a file of the seven grid read as one of twelve is fifty cells of a hundred
// and forty-four —a picture of nothing—, so what a person had learned with the earlier version is read as what it is, a
// file of another grid, and the page that asks for it receives a clean «no» instead of answers from a drawing that does not exist (docs/30,
// docs/70).
void test_a_model_of_the_grid_before_is_refused(void) {
  static uint8_t old_one[64];
  memset(old_one, 0, sizeof(old_one));
  old_one[0] = 'I';
  old_one[1] = 'N';
  old_one[2] = 'K';
  old_one[3] = '3';
  old_one[4] = 7;   // the earlier grid
  old_one[5] = ink::kLevels;
  old_one[6] = 1;
  old_one[7] = 0;
  old_one[ink::kHeaderBytes + 13] = 'a';
  old_one[ink::kHeaderBytes + 14] = 1;
  old_one[ink::kHeaderBytes + 15] = 8;
  ink::Example block[4];
  ink::Model model;
  model.examples = block;
  model.capacity = 4;
  TEST_ASSERT_FALSE(ink::load(model, old_one, ink::kHeaderBytes + 19));
  TEST_ASSERT_EQUAL_UINT16(0, model.count);
  // **I una marca d'abans tampoc**, encara que el número de la quadrícula diga el d'ara: the magic is what says which fields the
  // bytes carry, and a file that says `INK3` is a file of the old sizes (docs/70).
  old_one[3] = '3';
  old_one[4] = ink::kSide;
  TEST_ASSERT_FALSE(ink::load(model, old_one, ink::kHeaderBytes + ink::kExampleBytes));
}

// **The turn the path makes** (1.1.78, the owner: *«the number of strokes, the direction, the tempo and the turns? it is information we have…
// it would help to sift before trying»*): the cells say where the ink is and not which way the finger went round, so an
// `o` and a `c` —the same ink with a hole of forty-five degrees— and an `s` and an `l` keep the same cells and nothing
// to separate them. What the grid keeps now is how far the path has turned, in octants of a turn and without sign, and this case looks at whether
// the number comes out of the drawing: a line makes none, a circle almost all of them and an ess half of them (docs/30, docs/90).
void test_the_winding_of_a_path_is_the_one_the_finger_makes(void) {
  ink::Grid circle;
  a_circle(40, circle);
  ink::Grid stick;
  a_stick(stick);
  ink::Glyph ess_glyph;
  an_ess(ess_glyph);
  ink::Grid ess;
  TEST_ASSERT_TRUE(ink::raster(ess_glyph, ess));
  // **A line does not turn**, which is what makes an `l` be a line and not an `o`.
  TEST_ASSERT_EQUAL_UINT8(0, stick.winding);
  // **A circle closes the turn**: eight octants would be the whole lap and the last step is not counted, so what is
  // asked is that it makes most of it.
  TEST_ASSERT_GREATER_OR_EQUAL_UINT8(6, circle.winding);
  // **And an ess turns, but does not close the turn**: the same ink as a stick and a number of its own, which is what tells it apart from an `l`
  // (docs/30, docs/90).
  TEST_ASSERT_GREATER_THAN_UINT8(0, ess.winding);
  TEST_ASSERT_TRUE(ess.winding != stick.winding);
  // **The distance counts it** when the two grids know it, and counts nothing when they do not: the same two drawings without
  // the winding are the same drawing, which is what keeps a model of before still working (docs/30, docs/70).
  ink::Grid circle_without = circle;
  ink::Grid stick_without = stick;
  circle_without.winding = ink::kWhereUnknown;
  stick_without.winding = ink::kWhereUnknown;
  // **The term the turn adds is exactly what it says**: the distance with the two numbers is the distance without them plus six
  // points per octant, so a model of before and a drawing with no field are compared as always (docs/30, docs/90).
  const uint16_t with_the_winding = ink::distance(circle, stick);
  const uint16_t without_it = ink::distance(circle_without, stick_without);
  TEST_ASSERT_GREATER_OR_EQUAL_UINT16(without_it, with_the_winding);
  TEST_ASSERT_EQUAL_UINT16(static_cast<uint16_t>((circle.winding - stick.winding) * 6),
                           static_cast<uint16_t>(with_the_winding - without_it));
  // **And the model does not confuse the line with the circle**: the cells of an `l` and the cells of an `o` are far apart, and what this
  // piece watches is that the sifting of the turn does not take the good one away.
  ink::Model model = a_model();
  TEST_ASSERT_TRUE(model.add(stick, 'l'));
  TEST_ASSERT_TRUE(model.add(circle, 'o'));
  const ink::Answer read_stick = model.guess(stick);
  TEST_ASSERT_TRUE(read_stick.any);
  TEST_ASSERT_EQUAL_CHAR('l', read_stick.top[0].text);
  const ink::Answer read_circle = model.guess(circle);
  TEST_ASSERT_TRUE(read_circle.any);
  TEST_ASSERT_EQUAL_CHAR('o', read_circle.top[0].text);
  // **And the number goes to the file and comes back**: one byte per example, so the model that is saved and read is the same.
  static uint8_t blob[512];
  const size_t written = ink::save(model, blob, sizeof(blob));
  TEST_ASSERT_EQUAL_UINT32(static_cast<uint32_t>(ink::kHeaderBytes + 2 * ink::kExampleBytes), static_cast<uint32_t>(written));
  ink::Example other[8];
  ink::Model back;
  back.examples = other;
  back.capacity = 8;
  TEST_ASSERT_TRUE(ink::load(back, blob, written));
  TEST_ASSERT_EQUAL_UINT16(2, back.count);
  TEST_ASSERT_EQUAL_UINT8(circle.winding, back.examples[1].grid.winding);
}

// **A model of the version before the turn is read** (1.1.78): a file of `INK4` is the same example with two bytes less at the end,
// so what a person had learned stays and its samples do not know the turn —and do not count in this part of the
// distance— instead of telling them to teach the letters again (docs/30, docs/70).
void test_a_model_of_before_the_winding_still_reads(void) {
  ink::Grid stick;
  a_stick(stick);
  ink::Grid circle;
  a_circle(40, circle);
  static uint8_t old_one[256];
  memset(old_one, 0, sizeof(old_one));
  old_one[0] = 'I';
  old_one[1] = 'N';
  old_one[2] = 'K';
  old_one[3] = '4';
  old_one[4] = ink::kSide;
  old_one[5] = ink::kLevels;
  old_one[6] = 1;
  old_one[7] = 0;
  // the one example is the stick, with the fields the `INK4` had: the cells, the label, the strokes, the aspect, the place and the
  // size, and the twelve bytes of the way
  uint8_t* at = old_one + ink::kHeaderBytes;
  memset(at, 0, 40);
  at[ink::kCellBytes] = 'l';
  at[ink::kCellBytes + 1] = stick.strokes;
  at[ink::kCellBytes + 2] = stick.aspect;
  at[ink::kCellBytes + 3] = stick.at_x;
  at[ink::kCellBytes + 4] = stick.at_y;
  at[ink::kCellBytes + 5] = stick.size;
  ink::Example block[4];
  ink::Model model;
  model.examples = block;
  model.capacity = 4;
  TEST_ASSERT_TRUE(ink::load(model, old_one, ink::kHeaderBytes + (ink::kExampleBytes - 1)));
  TEST_ASSERT_EQUAL_UINT16(1, model.count);
  TEST_ASSERT_EQUAL_CHAR('l', model.examples[0].text);
  TEST_ASSERT_EQUAL_UINT8(ink::kWhereUnknown, model.examples[0].grid.winding);
}

// **A thin glyph does not stretch**: a `-` and a `1` are the same ink in two proportions, and the grid has to keep the proportion or
// the two letters end up on top of each other (docs/90).
void test_a_thin_glyph_keeps_its_proportion(void) {
  ink::Grid bar;
  ink::Grid stick;
  a_bar(bar);
  a_stick(stick);
  TEST_ASSERT_EQUAL_UINT8(8, bar.aspect);
  TEST_ASSERT_EQUAL_UINT8(1, stick.aspect);
  // The bar is one row of cells and the stick is one column: the middle row is inked and the ones above and below are not.
  uint8_t inked_middle = 0;
  const uint8_t middle = ink::kSide / 2;
  for (uint8_t x = 0; x < ink::kSide; ++x) {
    if (bar.cell[middle * ink::kSide + x] != ink::kQuiet) ++inked_middle;
  }
  TEST_ASSERT_TRUE(inked_middle >= ink::kSide - 2);
  TEST_ASSERT_EQUAL_UINT8(ink::kQuiet, bar.cell[1 * ink::kSide + middle]);
  TEST_ASSERT_EQUAL_UINT8(ink::kQuiet, bar.cell[(middle + 2) * ink::kSide + middle]);
  // **And they look like nothing alike**: only the cell of the middle crosses, so the distance is the one of two letters that do not
  // share ink plus the one of the box.
  TEST_ASSERT_TRUE(ink::distance(bar, stick) >= 40);
  // And a model that has seen both of them never confuses them, which is what matters.
  ink::Model model = a_model();
  TEST_ASSERT_TRUE(model.add(bar, '-'));
  TEST_ASSERT_TRUE(model.add(stick, '1'));
  const ink::Answer on_the_bar = model.guess(bar);
  const ink::Answer on_the_stick = model.guess(stick);
  TEST_ASSERT_TRUE(on_the_bar.confident);
  TEST_ASSERT_EQUAL_CHAR('-', on_the_bar.top[0].text);
  TEST_ASSERT_TRUE(on_the_stick.confident);
  TEST_ASSERT_EQUAL_CHAR('1', on_the_stick.top[0].text);
}

// **Two drawings of the same letter are close, and two different letters are not**: the circle and the `c` are the same curve with a
// gap, and that difference is what the model has to see.
void test_two_drawings_of_one_letter_are_near_and_two_letters_are_far(void) {
  ink::Grid one;
  ink::Grid the_same;
  ink::Grid other;
  a_circle(40, one);
  a_circle(34, the_same);
  a_cee(other);
  // **The same circle drawn twice is close and not always the same**: with the seven grid the two radii fell on the same
  // forty-nine cells and the distance was zero; with twelve, half a step of radius moves one cell of the outline and it is worth twelve —which is less
  // than a third of what a different letter is worth and much less than `kNear` (docs/30, docs/90).
  TEST_ASSERT_LESS_THAN_UINT16(ink::kNear / 2, ink::distance(one, the_same));
  TEST_ASSERT_TRUE(ink::distance(one, other) < ink::kFar);
  TEST_ASSERT_TRUE(ink::distance(one, other) > 20);
}

// **The model writes what it has been taught** (docs/90): two examples, a circle and a `c`, and each drawing has to come back
// with its own letter, sure and without asking.
void test_the_model_answers_the_letter_it_was_taught(void) {
  ink::Model model = a_model();
  ink::Grid circle;
  ink::Grid another_circle;
  ink::Grid cee;
  a_circle(40, circle);
  a_circle(37, another_circle);
  a_cee(cee);
  TEST_ASSERT_TRUE(model.add(circle, 'o'));
  TEST_ASSERT_TRUE(model.add(cee, 'c'));

  const ink::Answer on_a_circle = model.guess(another_circle);
  TEST_ASSERT_TRUE(on_a_circle.any);
  TEST_ASSERT_TRUE(on_a_circle.confident);
  TEST_ASSERT_EQUAL_CHAR('o', on_a_circle.top[0].text);

  const ink::Answer on_a_cee = model.guess(cee);
  TEST_ASSERT_TRUE(on_a_cee.any);
  TEST_ASSERT_EQUAL_CHAR('c', on_a_cee.top[0].text);
}

// **A letter nobody has taught is not written**: the model has to be able to say no, or the band would write a letter that the
// persona no ha dibuixat (docs/90).
void test_a_glyph_nobody_taught_has_no_candidate(void) {
  ink::Model model = a_model();
  ink::Grid circle;
  ink::Grid stick;
  ink::Grid zigzag;
  a_circle(40, circle);
  a_stick(stick);
  a_zigzag(zigzag);
  TEST_ASSERT_TRUE(model.add(circle, 'o'));
  TEST_ASSERT_TRUE(model.add(stick, 'l'));
  const ink::Answer answer = model.guess(zigzag);
  TEST_ASSERT_FALSE(answer.any);
  TEST_ASSERT_FALSE(answer.confident);
}

// **The `i` and the `l` are the same line and the dot separates them**: the cells alone cannot say it, so the model counts the
// strokes and the distance weighs them (docs/90).
void test_the_dot_is_what_tells_an_i_from_an_l(void) {
  ink::Grid stick;
  ink::Grid with_a_dot;
  a_stick(stick);
  an_eye(with_a_dot);
  TEST_ASSERT_EQUAL_UINT8(1, stick.strokes);
  TEST_ASSERT_EQUAL_UINT8(2, with_a_dot.strokes);
  TEST_ASSERT_TRUE(ink::distance(stick, with_a_dot) >= 9);
}

// **The model goes to the file and comes back** (docs/70): the header, the two-bit cells and the label, and what has been saved is what is
// read.
void test_the_model_saves_and_comes_back(void) {
  ink::Model model = a_model();
  ink::Grid circle;
  ink::Grid cee;
  ink::Grid eye;
  a_circle(40, circle);
  a_cee(cee);
  an_eye(eye);
  TEST_ASSERT_TRUE(model.add(circle, 'o'));
  TEST_ASSERT_TRUE(model.add(cee, 'c'));
  TEST_ASSERT_TRUE(model.add(eye, 'i'));
  TEST_ASSERT_EQUAL_UINT16(3, model.count);

  uint8_t blob[512];
  const size_t wrote = ink::save(model, blob, sizeof(blob));
  TEST_ASSERT_EQUAL_UINT32(static_cast<uint32_t>(ink::blob_bytes(model)), static_cast<uint32_t>(wrote));
  TEST_ASSERT_EQUAL_UINT32(static_cast<uint32_t>(ink::kHeaderBytes + 3 * ink::kExampleBytes),
                           static_cast<uint32_t>(wrote));

  ink::Example block[64];
  ink::Model back;
  back.examples = block;
  back.capacity = 64;
  TEST_ASSERT_TRUE(ink::load(back, blob, wrote));
  TEST_ASSERT_EQUAL_UINT16(3, back.count);
  ink::Grid a_bit_other;
  a_circle(38, a_bit_other);
  TEST_ASSERT_EQUAL_CHAR('c', back.guess(cee).top[0].text);
  TEST_ASSERT_EQUAL_CHAR('o', back.guess(a_bit_other).top[0].text);
  TEST_ASSERT_EQUAL_UINT16(1, back.examples_of('i'));
  // **What comes back is what was saved, cell by cell** (1.1.61): the file's example was fifty-three bytes and the six numbers it
  // writes are fifty-four, so every sample left the next one a byte further on —four cells— and the saving came back
  // shifted. The three letters were recognised all the same and the case passed; what did not pass was the model coming back **whole**, and that
  // is what these lines look at: the hundred and forty-four cells of every example, and the numbers and the direction of the strokes.
  const ink::Grid* was[3] = {&circle, &cee, &eye};
  for (uint16_t i = 0; i < 3; ++i) {
    const ink::Grid& there = back.examples[i].grid;
    for (uint16_t cell = 0; cell < ink::kCells; ++cell) {
      TEST_ASSERT_EQUAL_UINT8_MESSAGE(was[i]->cell[cell], there.cell[cell], "a cell did not come back as it was saved");
    }
    TEST_ASSERT_EQUAL_UINT8(was[i]->strokes, there.strokes);
    TEST_ASSERT_EQUAL_UINT8(was[i]->aspect, there.aspect);
    TEST_ASSERT_EQUAL_UINT8(was[i]->at_x, there.at_x);
    TEST_ASSERT_EQUAL_UINT8(was[i]->at_y, there.at_y);
    TEST_ASSERT_EQUAL_UINT8(was[i]->size, there.size);
    for (uint8_t stroke = 0; stroke < ink::kMaxStrokes; ++stroke) {
      TEST_ASSERT_EQUAL_UINT8(was[i]->way.from[stroke], there.way.from[stroke]);
      TEST_ASSERT_EQUAL_UINT8(was[i]->way.to[stroke], there.way.to[stroke]);
    }
  }
}

// **A file of another grid is refused**: read as a 7x7 it would be a picture of nothing, and the model has to stay empty and
// not with two invented letters (docs/70).
void test_a_blob_of_another_grid_is_refused(void) {
  ink::Model model = a_model();
  ink::Grid circle;
  a_circle(40, circle);
  TEST_ASSERT_TRUE(model.add(circle, 'o'));
  uint8_t blob[512];
  const size_t wrote = ink::save(model, blob, sizeof(blob));
  blob[4] = 5;  // a 5x5 model, read here
  ink::Example block[64];
  ink::Model other;
  other.examples = block;
  other.capacity = 64;
  TEST_ASSERT_FALSE(ink::load(other, blob, wrote));
  TEST_ASSERT_EQUAL_UINT16(0, other.count);
}

// **The same drawing twice is one sample**: a person who draws the same circle twice has not taught the model anything
// new, and two copies would weigh twice in the count (docs/90).
void test_the_same_drawing_twice_is_one_example(void) {
  ink::Model model = a_model();
  ink::Grid circle;
  ink::Grid the_same;
  a_circle(40, circle);
  a_circle(40, the_same);
  TEST_ASSERT_TRUE(model.add(circle, 'o'));
  TEST_ASSERT_FALSE(model.add(the_same, 'o'));
  TEST_ASSERT_EQUAL_UINT16(1, model.count);
  // **And the same drawing with another letter is another sample**: it is what learning by correction does.
  TEST_ASSERT_TRUE(model.add(the_same, 'O'));
  TEST_ASSERT_EQUAL_UINT16(2, model.count);
}

// **The block belongs to whoever leaves it**: a model with a full block says no, and an empty glyph is no sample either.
void test_a_full_block_and_an_empty_glyph_are_refused(void) {
  ink::Example small_block[1];
  ink::Model model;
  model.examples = small_block;
  model.capacity = 1;
  ink::Grid circle;
  ink::Grid cee;
  a_circle(40, circle);
  a_cee(cee);
  TEST_ASSERT_TRUE(model.add(circle, 'o'));
  TEST_ASSERT_FALSE(model.add(cee, 'c'));
  ink::Grid empty;
  TEST_ASSERT_FALSE(model.add(empty, 'x'));
}

// **A LETTER THIS HAND WRITES WITH TWO STROKES IS NOT A ONE-STROKE DRAWING** (1.1.68, the owner: *«I write a "c" that has a single stroke
// i el teclat reconeix "f" (IMPOSSIBLE, TÉ DOS TRAÇOS!)»*): the model that only knows a two-stroke `f` used to answer `f` for a
// one-stroke `c`, because the second pass also looked at the letters with more strokes. Now what has more strokes than the drawing is not
// compared —that letter the hand has not written— and what is left is what it may have written (docs/30, docs/90).
void test_a_letter_of_more_strokes_is_never_the_answer(void) {
  ink::Model model = a_model();
  ink::Grid eff;
  ink::Glyph g;
  a_line(g, 150, 110, 150, 190);  // the stem
  a_line(g, 120, 140, 180, 140);  // the bar
  TEST_ASSERT_TRUE(ink::raster(g, eff));
  TEST_ASSERT_EQUAL_INT(2, eff.strokes);
  TEST_ASSERT_TRUE(model.add(eff, 'f'));

  ink::Grid cee;
  a_cee(cee);
  TEST_ASSERT_EQUAL_INT(1, cee.strokes);
  const ink::Answer answer = model.guess(cee);
  for (uint8_t i = 0; i < answer.count; ++i) {
    TEST_ASSERT_NOT_EQUAL_MESSAGE('f', answer.top[i].text, "a one-stroke c was answered as a two-stroke f");
  }
  // **And with no candidate because the model knows no one-stroke letter**: what it has to say is that it knows none, not a
  // letter the person has not drawn (docs/30, docs/90).
  TEST_ASSERT_FALSE_MESSAGE(answer.any, "a one-stroke c found a candidate in a model of one two-stroke f");
}

int main(int argc, char** argv) {
  (void)argc;
  (void)argv;
  UNITY_BEGIN();
  RUN_TEST(test_a_circle_inks_a_ring_and_keeps_the_middle_quiet);
  RUN_TEST(test_a_thin_glyph_keeps_its_proportion);
  RUN_TEST(test_two_drawings_of_one_letter_are_near_and_two_letters_are_far);
  RUN_TEST(test_a_letter_of_more_strokes_is_never_the_answer);
  RUN_TEST(test_the_model_answers_the_letter_it_was_taught);
  RUN_TEST(test_a_glyph_nobody_taught_has_no_candidate);
  RUN_TEST(test_the_dot_is_what_tells_an_i_from_an_l);
  RUN_TEST(test_a_dash_and_an_underline_are_two_drawings_when_the_field_is_known);
  RUN_TEST(test_the_same_ink_drawn_the_other_way_is_another_character);
  RUN_TEST(test_a_model_of_the_grid_before_is_refused);
  RUN_TEST(test_the_winding_of_a_path_is_the_one_the_finger_makes);
  RUN_TEST(test_a_model_of_before_the_winding_still_reads);
  RUN_TEST(test_a_tap_is_a_dot_and_not_a_dash);
  RUN_TEST(test_a_stroke_drawn_a_little_higher_is_the_same_stroke);
  RUN_TEST(test_the_model_reads_a_dash_and_an_underline_apart);
  RUN_TEST(test_the_model_saves_and_comes_back);
  RUN_TEST(test_a_blob_of_another_grid_is_refused);
  RUN_TEST(test_the_same_drawing_twice_is_one_example);
  RUN_TEST(test_a_full_block_and_an_empty_glyph_are_refused);
  return UNITY_END();
}
