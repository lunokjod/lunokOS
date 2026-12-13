// **The glyph, the grid and the model** (docs/30, docs/90): the three pieces of a handwriting keyboard that learns the hand it
// is given, with no allocation and no floating point —the whole thing has to run in a turn of this loop, and a division per
// point is already the most expensive thing here—.
#include "ink/ink.h"

#include <string.h>

namespace ink {

namespace {

int32_t absolute(int32_t v) { return (v < 0) ? -v : v; }

int32_t clamped(int32_t v, int32_t low, int32_t high) { return (v < low) ? low : ((v > high) ? high : v); }

}  // namespace

// ------------------------------------------------------------------ el glif

void Glyph::clear() {
  count = 0;
  strokes = 0;
  drawing = false;
  for (uint8_t i = 0; i < kMaxStrokes; ++i) start[i] = 0;
}

bool Glyph::add(int16_t x, int16_t y) {
  if (!drawing) {
    // **The first point of a stroke opens it**: a stroke that begins where there is no room for its first point is a stroke that
    // does not exist, and the glyph is what it was.
    if (strokes >= kMaxStrokes || count >= kMaxPoints) return false;
    start[strokes] = count;
    ++strokes;
    drawing = true;
  }
  if (count >= kMaxPoints) return false;
  point[count].x = x;
  point[count].y = y;
  ++count;
  return true;
}

bool Glyph::lift() {
  if (!drawing) return false;
  drawing = false;
  return true;
}

// ------------------------------------------------------------------ the grid

uint8_t Grid::inked() const {
  uint8_t n = 0;
  for (uint8_t i = 0; i < kCells; ++i) {
    if (cell[i] != kQuiet) ++n;
  }
  return n;
}

namespace {

// Where a point of the page lands on the grid, in eighths of a cell. The glyph is scaled by **its longest side** and centred,
// which is what keeps `-` a line and `1` a stick instead of stretching both into a square (docs/90).
int32_t on_the_grid(int32_t at, int32_t centre_twice, int32_t longest) {
  return (kSide * 8) / 2 + ((at * 2 - centre_twice) * kSide * 8) / (2 * longest);
}

// Walks one segment in eighths of a cell and counts how many times the path enters each cell. `last` is the cell of the
// previous step and it is carried across the segments of one stroke, so a straight line is one pass and not one per sample.
void walk(int32_t ax, int32_t ay, int32_t bx, int32_t by, uint8_t* cell, int32_t& last) {
  const int32_t dx = bx - ax;
  const int32_t dy = by - ay;
  int32_t steps = (absolute(dx) > absolute(dy)) ? absolute(dx) : absolute(dy);
  if (steps <= 0) steps = 1;
  for (int32_t i = 0; i <= steps; ++i) {
    const int32_t px = ax + (dx * i) / steps;
    const int32_t py = ay + (dy * i) / steps;
    const int32_t cx = clamped(px / 8, 0, kSide - 1);
    const int32_t cy = clamped(py / 8, 0, kSide - 1);
    const int32_t idx = cy * kSide + cx;
    if (idx == last) continue;
    last = idx;
    if (cell[idx] < kTwice) ++cell[idx];
  }
}

}  // namespace

namespace {

// **The place inside the field, in eighths** (0.195.0): eighths and not quarters, because it is the step that separates a `-` in the middle from a `_`
// at the bottom (three eighths, measured) and at the same time a hair of stroke does not move the number more than one; the weight of the distance is what decides how much
// it counts, and whoever draws the same stroke a little higher has their example close by (docs/30, docs/90).
uint8_t eighth_of(int32_t at, int32_t field) {
  if (field <= 0) return kWhereUnknown;
  int32_t eighth = (at * 8) / field;
  if (eighth < 0) eighth = 0;
  if (eighth > 8) eighth = 8;
  return static_cast<uint8_t>(eighth);
}

// **The third of the box where a grid cell falls**: the seven cells cut in three —0..2, 3..5, 6— and the six goes to the third on
// the right, which is what makes an `l` start at the top and not in the middle (docs/30, docs/90).
// **How much the path turns** (1.1.78, the owner: *«the number of strokes, the direction the tempo and the turns… would help to sift before
// provar»*): every segment of the path is compared with the one before it and the turn is added **without its sign** —an `o` made
// to the right and the same one made to the left are the same letter—, so a stroke that closes a lap adds up to eight octants
// and one that goes and comes back adds nothing (docs/30, docs/90).
// **Short steps do not count**: a finger of twenty frames a second draws a segment of four pixels and the tremor of a hand is
// smaller than that, so what is looked at is the vector between points separated by `kStep` pixels and not every sample.
const int32_t kStep = 6;

// **How much a vector turns with respect to another, in hundredths of an octant** (1.1.78): zero is straight on and four hundred is half a
// lap. No angle is measured —only the signs of the two products and one division— and the tangent is corrected with the polynomial
// of the usual arctangent, which gives half a degree: without that correction a circle of sixteen points adds forty-one per step instead of
// fifty and the drawing that closes the lap does not say it (docs/30, docs/90).
int32_t an_angle(int32_t across, int32_t along) {
  if (along == 0) return 200;
  int32_t f = 0;
  int32_t base = 0;
  if (across <= along) {
    f = (across * 1000) / along;
  } else {
    f = (along * 1000) / across;
    base = 200;
  }
  // **The half degree of the polynomial** (atan(x)/(pi/4) ≈ x + x(1-x)(0.3116 + 0.0844x)), in thousandths and with integers: 346 is the mean of
  // the two constants and it is enough for a count of octants (docs/30).
  const int32_t bent = (f * (1000 - f) * 346) / 1000000;
  const int32_t angle = (f + bent) / 10;  // thousandths of the tangent to hundredths of an octant
  return base + ((base == 0) ? angle : -angle);
}

int32_t a_turn_of(int32_t cross, int32_t dot) {
  const int32_t across = absolute(cross);
  const int32_t along = absolute(dot);
  const int32_t quarter = an_angle(across, along);
  return (dot >= 0) ? quarter : (400 - quarter);
}

uint8_t the_winding_of(const Glyph& g) {
  int32_t eighths = 0;
  for (uint8_t s = 0; s < g.strokes; ++s) {
    const uint16_t from = g.start[s];
    const uint16_t to = (s + 1 < g.strokes) ? g.start[s + 1] : g.count;
    int32_t ux = 0;
    int32_t uy = 0;
    bool have = false;
    uint16_t at = from;
    while (at + 1 < to) {
      // **The next vector, and long enough to say a direction**: a step shorter than `kStep` is a finger that has not moved.
      int32_t vx = 0;
      int32_t vy = 0;
      uint16_t next = at;
      while (next + 1 < to) {
        vx = static_cast<int32_t>(g.point[next + 1].x) - g.point[at].x;
        vy = static_cast<int32_t>(g.point[next + 1].y) - g.point[at].y;
        if (absolute(vx) + absolute(vy) >= kStep) break;
        ++next;
      }
      if (absolute(vx) + absolute(vy) < kStep) break;
      if (!have) {
        ux = vx;
        uy = vy;
        have = true;
        at = static_cast<uint16_t>(next + 1);
        continue;
      }
      // **El gir incremental i el seu signe** (1.1.78): the turn between two steps of the path is added as it comes —a circle of
      // forty-eight points turns seven degrees and a half per step, so adding it whole is what makes the lap come out
      // whole— and what goes and comes back, like the tremor of a hand, subtracts itself (docs/30, docs/90).
      const int32_t cross = ux * vy - uy * vx;
      const int32_t dot = ux * vx + uy * vy;
      const int32_t turn = a_turn_of(cross, dot);
      if (turn >= 5) eighths += (cross >= 0) ? turn : -turn;
      ux = vx;
      uy = vy;
      at = static_cast<uint16_t>(next + 1);
    }
  }
  if (eighths < 0) eighths = -eighths;
  eighths = (eighths + 50) / 100;
  return static_cast<uint8_t>((eighths > 15) ? 15 : eighths);
}

uint8_t third_of(int32_t cell_x, int32_t cell_y) {
  int32_t across = (cell_x * kWays) / kSide;
  int32_t down = (cell_y * kWays) / kSide;
  if (across > kWays - 1) across = kWays - 1;
  if (down > kWays - 1) down = kWays - 1;
  return static_cast<uint8_t>(down * kWays + across);
}

}  // namespace

bool raster(const Glyph& g, Grid& out) { return raster(g, Field(), out); }

bool raster(const Glyph& g, const Field& where, Grid& out) {
  out = Grid();
  if (g.count == 0 || g.strokes == 0) return false;
  int16_t x0 = g.point[0].x;
  int16_t x1 = x0;
  int16_t y0 = g.point[0].y;
  int16_t y1 = y0;
  for (uint16_t i = 1; i < g.count; ++i) {
    if (g.point[i].x < x0) x0 = g.point[i].x;
    if (g.point[i].x > x1) x1 = g.point[i].x;
    if (g.point[i].y < y0) y0 = g.point[i].y;
    if (g.point[i].y > y1) y1 = g.point[i].y;
  }
  const int32_t width = static_cast<int32_t>(x1) - x0 + 1;
  const int32_t height = static_cast<int32_t>(y1) - y0 + 1;
  // **A tap is a dot and not a refusal** (0.195.0): every point in the same place is a finger that pressed, and a `.` is that
  // very thing; before it was refused and the dot could not be written. What separates it from a line is the `size`, and that is why this one carries
  // vol el camp (docs/30, docs/90).
  const int32_t longest = (width > height) ? width : height;
  const int32_t centre_x2 = static_cast<int32_t>(x0) + x1;
  const int32_t centre_y2 = static_cast<int32_t>(y0) + y1;

  for (uint8_t s = 0; s < g.strokes; ++s) {
    const uint16_t from = g.start[s];
    const uint16_t to = (s + 1 < g.strokes) ? g.start[s + 1] : g.count;
    if (from >= to) continue;
    int32_t last = -1;
    // **And from where to where the stroke goes** (1.1.47): the cell of its first point and the one of its last, in the order the finger made them,
    // which is what the ink does not say and what separates an `n` from a `u` (docs/30, docs/90).
    const int32_t from_cx = clamped(on_the_grid(g.point[from].x, centre_x2, longest) / 8, 0, kSide - 1);
    const int32_t from_cy = clamped(on_the_grid(g.point[from].y, centre_y2, longest) / 8, 0, kSide - 1);
    const int32_t to_cx = clamped(on_the_grid(g.point[to - 1].x, centre_x2, longest) / 8, 0, kSide - 1);
    const int32_t to_cy = clamped(on_the_grid(g.point[to - 1].y, centre_y2, longest) / 8, 0, kSide - 1);
    out.way.from[s] = third_of(from_cx, from_cy);
    out.way.to[s] = third_of(to_cx, to_cy);
    if (to - from == 1) {
      // **A stroke of a single point is the dot of an `i`**: it still inks its cell, and it is what tells `i` from `l`.
      const int32_t idx = from_cy * kSide + from_cx;
      if (out.cell[idx] < kTwice) ++out.cell[idx];
      continue;
    }
    for (uint16_t i = from; i + 1 < to; ++i) {
      walk(on_the_grid(g.point[i].x, centre_x2, longest), on_the_grid(g.point[i].y, centre_y2, longest),
           on_the_grid(g.point[i + 1].x, centre_x2, longest), on_the_grid(g.point[i + 1].y, centre_y2, longest),
           out.cell, last);
    }
  }
  out.strokes = g.strokes;
  out.winding = the_winding_of(g);
  // **The proportion of the box, in eighths**: 8 is square or wider, 1 is a hair. A `-` and a `|` are the same ink and are not
  // la mateixa lletra.
  int32_t aspect = (width * 8 + longest / 2) / longest;
  if (aspect < 1) aspect = 1;
  if (aspect > 8) aspect = 8;
  out.aspect = static_cast<uint8_t>(aspect);
  // **On i quant, si el camp es diu**: the centre of the ink in quarters of the field, and the longest side of the ink over the
  // longest side of the field. A `-` in the middle and a `_` at the bottom differ here and nowhere else, and a `.` is `size` zero
  // while a line that crosses the paper is three (docs/30, docs/90).
  if (where.known()) {
    // **The centre of the ink, in the field's coordinates**: the points come in the coordinates of the page and the field is a box
    // inside it, so first the origin is removed and then where it falls is looked at (docs/30, docs/90).
    const int32_t centre_x = (static_cast<int32_t>(x0) + x1) / 2 - where.x;
    const int32_t centre_y = (static_cast<int32_t>(y0) + y1) / 2 - where.y;
    // **The size is measured in eighths of the HEIGHT of the field and not of its longest side** (12/12, and it is what makes the model work
    // for real): the band has two zones of different shape —the letters panel is three hundred and thirty wide and the numbers one two
    // hundred—, so the same line drawn the same way had two different `size`s, and the trainer's paper yet another one.
    // The height is the same everywhere (the one of the band's surface), and it is the writing line these numbers look at
    // (docs/30, docs/90).
    out.at_x = eighth_of(centre_x, where.w);
    out.at_y = eighth_of(centre_y, where.h);
    out.size = eighth_of(longest, where.h);
  }
  return true;
}

bool raster(const Point* points, uint16_t count, Grid& out) { return raster(points, count, Field(), out); }

bool raster(const Point* points, uint16_t count, const Field& where, Grid& out) {
  Glyph g;
  if (points == nullptr || count == 0) return false;
  for (uint16_t i = 0; i < count; ++i) {
    if (!g.add(points[i].x, points[i].y)) break;
  }
  g.lift();
  return raster(g, where, out);
}

// ------------------------------------------------------------------ el model

uint16_t distance(const Grid& a, const Grid& b) {
  uint16_t total = 0;
  for (uint8_t i = 0; i < kCells; ++i) {
    total = static_cast<uint16_t>(total + static_cast<uint16_t>(absolute(a.cell[i] - b.cell[i]) * 3));
  }
  // **The other terms double with the grid** (12/12): the cells of a twelve grid are twice the ones of a seven, so
  // what counts per cell weighs twice as much as before and the rest keeps the same relative weight if it also doubles; the thresholds
  // (`kNear`, `kFar`, `kMargin`) go with them (docs/30, docs/90).
  total = static_cast<uint16_t>(total + static_cast<uint16_t>(absolute(a.aspect - b.aspect) * 6));
  // **Strokes weigh more than a cell**: `l` and `i` are the same line and one has a dot, so counting them is what
  // separates them when the grid no longer can (docs/90).
  total = static_cast<uint16_t>(total + static_cast<uint16_t>(absolute(a.strokes - b.strokes) * 18));
  // **And the direction of the strokes** (1.1.47, the owner: *«it must also keep the direction of the stroke»*): for every stroke the two have, the
  // distance between where it began and where it ended —Manhattan over the thirds, so a start a third off costs one and the opposite
  // corner four: the same drawing made backwards is two steps per stroke— multiplied by 4. A `6` and a `9`, or an `n` and a `u`, are
  // the same ink, the same proportion and the same number of strokes, and **these sixteen points per stroke are the only thing that
  // separates them**; and sixteen points are nothing next to the twenty-five that separate two different letters (measured in the `test_ink` case,
  // docs/30, docs/90).
  const uint8_t both = (a.strokes < b.strokes) ? a.strokes : b.strokes;
  for (uint8_t i = 0; i < both && i < kMaxStrokes; ++i) {
    const uint8_t fa = a.way.from[i];
    const uint8_t fb = b.way.from[i];
    const uint8_t ta = a.way.to[i];
    const uint8_t tb = b.way.to[i];
    if (fa == kGone || fb == kGone || ta == kGone || tb == kGone) continue;
    const int32_t from_steps = absolute((fa % kWays) - (fb % kWays)) + absolute((fa / kWays) - (fb / kWays));
    const int32_t to_steps = absolute((ta % kWays) - (tb % kWays)) + absolute((ta / kWays) - (tb / kWays));
    total = static_cast<uint16_t>(total + static_cast<uint16_t>((from_steps + to_steps) * 8));
  }
  // **And the place and the size, when both know them** (0.195.0): a `-` and a `_` are the same cells and the same aspect, so
  // these three numbers are the only thing that separates them; the size weighs more because a `.` and a `-` are also the same ink. A
  // grid without a field does not count in any of the three, which is what makes a drawing without a field comparable with an old model
  // (docs/30, docs/90).
  // **How much each one counts, and why they do not weigh the same**: `at_y` is the writing line —the middle and the foot of the page are two things—
  // and it weighs **12** per eighth, which is what makes a `-` in the middle and a `_` at the foot (two eighths) be at 24 and not at 16, that is, by
  // over `kNear` and not only over `kMargin` (measured: see the `test_ink` case); `size` is what separates a dot from a
  // line and it weighs 10; and `at_x` weighs **2** and no more because the training paper is wide and **where, across, a person draws is
  // noise**: the same `-` in the middle of the paper and on the left must not be two different lines (docs/30, docs/90).
  // **And the size of the drawing inside the field does not count** (1.1.68, the owner: *«if the Handwrite app and the keyboard have different size and position
  // the strokes will not match»*): `size` said how much of the field the drawing takes, and the same `c` drawn small on the keyboard
  // and big in the app are two eighths of difference —forty points—, which is the whole margin of `kNear`. What the letter is, the
  // grid says, which is already scaled by the box of the drawing: with what size a finger made it is not the letter (docs/30, docs/90).
  // **What is left is where, and not how much**: `at_y` still weighs 24 because it is what separates a `-` in the middle from a `_` at the foot —two
  // eighths, forty-eight points, over `kNear`— and the two bands of the system make the same field height (`kZoneH`), so
  // the eighth of one and the one of the other are the same (docs/30).
  if (a.at_x != kWhereUnknown && b.at_x != kWhereUnknown) {
    total = static_cast<uint16_t>(total + static_cast<uint16_t>(absolute(a.at_x - b.at_x) * 4));
    total = static_cast<uint16_t>(total + static_cast<uint16_t>(absolute(a.at_y - b.at_y) * 24));
  }
  // **And the lap of the path** (1.1.78): an `o` and a `c` are the same ink cell by cell, the same proportion and the same
  // direction, and what separates them is that one closes the lap and the other does not —seven octants and six, measured—; an `s` and an `l` are both
  // a line with the same cells, and what separates them is that the `s` makes three. It weighs **6** per octant and no more: a `c`
  // must keep being a candidate of an `o` drawn crooked —it is what makes the band ask instead of keeping quiet— and an `l`
  // against an `o` are already at 42, which is enough for them not to be confused (docs/30, docs/90).
  if (a.winding != kWhereUnknown && b.winding != kWhereUnknown) {
    total = static_cast<uint16_t>(total + static_cast<uint16_t>(absolute(a.winding - b.winding) * 6));
  }
  return total;
}

namespace {

// **What cannot be, without looking at the one hundred and forty-four cells** (1.1.78, the owner: *«to discard very quickly candidates that do not
// fit, to reduce the set of characters to try»*): the number of strokes is already asked at the door; the shape of the box
// (a `-` and a `|` are the same ink in two proportions) and whether the path closes a lap are two comparisons and a subtraction, i
// what falls here does not pay the distance. **The margins are wide on purpose**: what is taken out is what a hand cannot draw of the
// same letter, and what is not taken out is compared as always (docs/30, docs/90).
bool could_be(const Grid& drawn, const Grid& one) {
  if (absolute(drawn.aspect - one.aspect) > 2) return false;
  if (drawn.winding != kWhereUnknown && one.winding != kWhereUnknown) {
    // **A letter that makes no lap and one that makes a lap are not the same**: `l` and `o`, `i` and `e`... and the other way round. What
    // counts as "no lap" is up to one octant, because an `l` with a tail or a `t` with the crossbar done in one stroke turn a little and
    // that does not stop them being what they are (docs/30, docs/90).
    const bool drawn_round = drawn.winding > 1;
    const bool one_round = one.winding > 1;
    if (drawn_round != one_round) return false;
    if (absolute(drawn.winding - one.winding) > 4) return false;
  }
  return true;
}

}  // namespace

bool Model::add(const Grid& grid, char text) {
  if (!usable() || text == '\0') return false;
  if (grid.inked() == 0) return false;
  for (uint16_t i = 0; i < count; ++i) {
    if (examples[i].text != text) continue;
    if (distance(examples[i].grid, grid) != 0) continue;
    return false;  // the same drawing of the same letter is one example and not two
  }
  if (count >= capacity) return false;
  examples[count].grid = grid;
  examples[count].text = text;
  ++count;
  return true;
}

namespace {

// Keeps the three best of what has been seen, one per character and not one per example: the band shows three candidates and
// three times the same letter would be a strip with a hole in it (docs/90).
void note(Answer& out, char text, uint16_t d) {
  for (uint8_t i = 0; i < out.count; ++i) {
    if (out.top[i].text != text) continue;
    if (d < out.top[i].distance) out.top[i].distance = d;
    for (uint8_t k = i; k > 0 && out.top[k].distance < out.top[k - 1].distance; --k) {
      const Guess swap = out.top[k];
      out.top[k] = out.top[k - 1];
      out.top[k - 1] = swap;
    }
    return;
  }
  uint8_t slot = out.count;
  if (slot >= kCandidates) {
    if (d >= out.top[kCandidates - 1].distance) return;
    slot = kCandidates - 1;
  } else {
    ++out.count;
  }
  out.top[slot].text = text;
  out.top[slot].distance = d;
  for (uint8_t k = slot; k > 0 && out.top[k].distance < out.top[k - 1].distance; --k) {
    const Guess swap = out.top[k];
    out.top[k] = out.top[k - 1];
    out.top[k - 1] = swap;
  }
}

// **When it can be typed without asking**: the first has to be near and it has to be ahead of the second. A tie between two letters
// is exactly the case the three candidates are for, and the tap on one of them is a new example (docs/90).
void judge(Answer& out) {
  out.any = out.count > 0;
  out.confident = out.any && out.top[0].distance <= kNear &&
                  (out.count == 1 || (out.top[1].distance - out.top[0].distance) >= kMargin);
}

}  // namespace

Answer Model::guess(const Grid& grid) const {
  Answer out;
  if (!usable() || grid.inked() == 0) return out;
  // **The strokes narrow the list before comparing** (1.1.61, the owner: *«the letter a is a single stroke… the i has two… the k has 3;
  // with that you can limit the list to compare and be faster»*): a `k` of three strokes is not going to be the `a` of one, and a
  // sample that does not have the same strokes does not pay the one hundred and forty-four cells of the distance. The first pass is only over the
  // examples that have **as many strokes as the drawing or fewer**; if with those there are not enough to type without asking, one
  // more time the rest downwards is looked at, because a hand draws the same `a` with one stroke or with two and what cannot happen is that the
  // right candidate does not reach the list. **And not upwards**: see the second pass (docs/30, docs/90).
  for (uint16_t i = 0; i < count; ++i) {
    // **A letter with more strokes than the drawing is impossible and is not compared** (1.1.68): a glyph of one stroke cannot
    // be a letter that this person draws with two, and that is the rule that makes a one-stroke `c` never come out as an `f`
    // (docs/30, docs/90).
    if (examples[i].grid.strokes > grid.strokes) continue;
    // **And what cannot even be, out before measuring**: the cells cost a hundred and forty-four comparisons and this costs one.
    if (!could_be(grid, examples[i].grid)) continue;
    const uint16_t d = distance(grid, examples[i].grid);
    if (d > kFar) continue;
    note(out, examples[i].text, d);
  }
  judge(out);
  if (out.confident) return out;
  // **The second pass is the model downwards and not the one of more strokes** (1.1.62 and 1.1.68): with the filter alone, a drawing whose
  // strokes the finger counted as five —every time it lifts there is a stroke, and a hand on a band leaves short ones— found no
  // example at one stroke apart and the band said it read nothing, so the filter must be able to be let go. What is **not**
  // let go is upwards: a letter this person writes with two strokes is not a drawing of one, and that comparison is the one
  // that made a `c` come out as an `f` (the owner: *«IMPOSSIBLE, IT HAS TWO STROKES!»*, docs/30, docs/90).
  for (uint16_t i = 0; i < count; ++i) {
    if (examples[i].grid.strokes >= grid.strokes) continue;
    const uint16_t d = distance(grid, examples[i].grid);
    if (d > kFar) continue;
    note(out, examples[i].text, d);
  }
  judge(out);
  return out;
}

uint16_t Model::remove_of(char text) {
  uint16_t removed = 0;
  uint16_t at = 0;
  for (uint16_t i = 0; i < count; ++i) {
    if (examples[i].text == text) {
      ++removed;
      continue;
    }
    if (at != i) examples[at] = examples[i];
    ++at;
  }
  count = at;
  return removed;
}

uint16_t Model::examples_of(char text) const {
  uint16_t n = 0;
  for (uint16_t i = 0; i < count; ++i) {
    if (examples[i].text == text) ++n;
  }
  return n;
}

// ------------------------------------------------------------------ the file

size_t blob_bytes(const Model& model) { return kHeaderBytes + static_cast<size_t>(model.count) * kExampleBytes; }

namespace {

// Four cells in a byte, two bits each: thirty-six bytes for a 12x12 grid, the last one full. The place and the size of the example
// come after the label, the strokes and the aspect, and they are the three bytes this file grew by in the 0.195.0.
void pack(const Grid& grid, uint8_t* out) {
  memset(out, 0, kCellBytes);
  for (uint8_t i = 0; i < kCells; ++i) {
    const uint8_t level = (grid.cell[i] > kTwice) ? kTwice : grid.cell[i];
    out[i / 4] = static_cast<uint8_t>(out[i / 4] | static_cast<uint8_t>(level << ((i % 4) * 2)));
  }
}

Grid unpack(const uint8_t* in) {
  Grid grid;
  for (uint8_t i = 0; i < kCells; ++i) {
    grid.cell[i] = static_cast<uint8_t>((in[i / 4] >> ((i % 4) * 2)) & 3);
  }
  return grid;
}

}  // namespace

size_t save(const Model& model, uint8_t* out, size_t cap) {
  if (out == nullptr) return 0;
  const size_t need = blob_bytes(model);
  if (need > cap) return 0;
  memcpy(out, kMagic, sizeof(kMagic));
  out[4] = kSide;
  out[5] = kLevels;
  out[6] = static_cast<uint8_t>(model.count & 0xFF);
  out[7] = static_cast<uint8_t>((model.count >> 8) & 0xFF);
  uint8_t* at = out + kHeaderBytes;
  for (uint16_t i = 0; i < model.count; ++i) {
    pack(model.examples[i].grid, at);
    uint8_t* after = at + kCellBytes;
    after[0] = static_cast<uint8_t>(model.examples[i].text);
    after[1] = model.examples[i].grid.strokes;
    after[2] = model.examples[i].grid.aspect;
    after[3] = model.examples[i].grid.at_x;
    after[4] = model.examples[i].grid.at_y;
    after[5] = model.examples[i].grid.size;
    // **And the twelve bytes of the direction** (1.1.47): where each of the six strokes begins and ends, in thirds, with `kGone` in the place
    // of a stroke the sample does not have.
    memcpy(after + 6, model.examples[i].grid.way.from, kMaxStrokes);
    memcpy(after + 6 + kMaxStrokes, model.examples[i].grid.way.to, kMaxStrokes);
    // **And the lap, one byte at the end** (1.1.78): at the end and not in the middle, so the earlier file is read as always
    // and only what is learned from now on carries it (docs/30, docs/70).
    after[6 + 2 * kMaxStrokes] = model.examples[i].grid.winding;
    at += kExampleBytes;
  }
  return need;
}

bool load(Model& model, const uint8_t* in, size_t len) {
  if (!model.usable()) return false;
  model.count = 0;
  if (in == nullptr || len < kHeaderBytes) return false;
  // **The mark of the earlier version is not read** (12/12): a model of the seven grid read as one of twelve is fifty cells of a
  // hundred and forty-four, so it is refused and the page says it knows none —the person teaches the letters again— instead
  // of reading a drawing that it is not (docs/30, docs/70).
  // **The earlier model is read** (1.1.78): an `INK4` is the same example with two bytes less at the end, so what
  // the person had learned stays and its samples do not know the turns —`kWhereUnknown`, which does not count— (docs/30, docs/70).
  const bool before = (memcmp(in, kMagicBefore, sizeof(kMagicBefore)) == 0);
  if (!before && memcmp(in, kMagic, sizeof(kMagic)) != 0) return false;
  // **Another grid is another model**: the cells of a 5x5 read as a 7x7 are a picture of nothing, so the blob is
  // refused with its own two numbers instead of being loaded as rubbish (docs/70).
  if (in[4] != kSide || in[5] != kLevels) return false;
  const size_t each = before ? (kExampleBytes - 1) : kExampleBytes;
  size_t n = static_cast<size_t>(in[6]) | (static_cast<size_t>(in[7]) << 8);
  const size_t there = (len - kHeaderBytes) / each;
  if (n > there) n = there;
  if (n > model.capacity) n = model.capacity;
  const uint8_t* at = in + kHeaderBytes;
  for (size_t i = 0; i < n; ++i) {
    Example one;
    one.grid = unpack(at);
    const uint8_t* after = at + kCellBytes;
    one.text = static_cast<char>(after[0]);
    one.grid.strokes = after[1];
    one.grid.aspect = after[2];
    one.grid.at_x = after[3];
    one.grid.at_y = after[4];
    one.grid.size = after[5];
    memcpy(one.grid.way.from, after + 6, kMaxStrokes);
    memcpy(one.grid.way.to, after + 6 + kMaxStrokes, kMaxStrokes);
    if (!before) one.grid.winding = after[6 + 2 * kMaxStrokes];
    if (one.text != '\0') model.examples[model.count++] = one;
    at += each;
  }
  return true;
}

}  // namespace ink
