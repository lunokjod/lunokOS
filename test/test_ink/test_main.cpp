// **El glif, la quadrícula i el model que aprèn una mà** (docs/30, docs/90): the three pieces of the handwriting keyboard that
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

// **Un traç a partir d'una corba**: `from` and `to` in degrees, so a circle and a `c` are the same code with a different gap.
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

// **Una `s`**: dues corbes que giren en sentits contraris, que és el que la separa d'una `l` quan les cel·les són les mateixes —una
// ratlla que va girant i torna (docs/30, docs/90). Dues corbes de Bezier i no dos arcs, perquè dos arcs del mateix cercle giren en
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

// **El paper on es dibuixa**: four hundred by three hundred pixels, que és el que una pàgina li dona a un dit (docs/30).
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

// **On cau la tinta dins del paper és mitja lletra** (0.195.0, l'amo: *«no detecta bé els símbols… VUll que m'entengui»*): un `-` al
// mig del paper i un `_` al peu són el mateix dibuix —les mateixes cel·les, la mateixa proporció, un traç— o sigui que l'única cosa que
// els pot separar és on han caigut. Sense camp les dues distàncies són zero, que és el que hi havia i el que aquest canvi arregla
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
  // **El dibuix és el mateix**: the difference is not the shape, and that is the whole point.
  for (uint8_t i = 0; i < ink::kCells; ++i) {
    TEST_ASSERT_EQUAL_UINT8(on_the_middle.cell[i], at_the_bottom.cell[i]);
  }
  TEST_ASSERT_EQUAL_UINT8(8, on_the_middle.aspect);
  TEST_ASSERT_EQUAL_UINT8(8, at_the_bottom.aspect);
  // **I el lloc, no**: low in the paper against the middle of it, and far enough that no model confuses them.
  TEST_ASSERT_TRUE(on_the_middle.at_y < at_the_bottom.at_y);
  TEST_ASSERT_GREATER_THAN(ink::kNear, ink::distance(on_the_middle, at_the_bottom));
  // **Sense camp no hi ha res a dir**, que és el comportament de sempre i el que un caller que no el passa encara veu.
  ink::Grid plain_one;
  ink::Grid plain_two;
  TEST_ASSERT_TRUE(ink::raster(dash, plain_one));
  TEST_ASSERT_TRUE(ink::raster(under, plain_two));
  TEST_ASSERT_EQUAL_UINT16(0, ink::distance(plain_one, plain_two));
  TEST_ASSERT_EQUAL_UINT8(ink::kWhereUnknown, plain_one.at_y);
}

// **Un toc és un punt i no una negativa** (0.195.0): a finger that pressed and nothing else used to be refused —«a press is not a
// letter»— i el `.` no es podia escriure. Ara és un glif d'una cel·la, i el que el separa d'una ratlla és quant n'ocupa del paper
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

// **I el mateix traç una mica més amunt és el mateix traç**: the place has to separate a `-` from a `_` and not a stroke from itself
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

// **I el model les llegeix per separat** (0.195.0): les dues ratlles del primer cas, ensenyades com dos caràcters i llegides amb el
// paper que tenen, que és el que la banda i l'app fan de debò (docs/30, docs/90).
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

// **El mateix dibuix fet al revés és un altre caràcter** (1.1.47, l'amo: *«el Handrwrite ha de guardar també la direcció del traç,
// així serà més fàcil detectar el caràcter correcte»*): a `c` and the same `c` drawn from the other end are the same ink —the same
// cells, the same proportion, one stroke— i el que les separa és **on comença i on acaba el dit**. Amb la direcció, dues lletres que
// fan el mateix dibuix (una `n` i una `u`, un `6` i un `9`) es poden aprendre i llegir per separat; sense, la distància és zero, el
// model les té per la mateixa i sempre respon la primera que s'hi va ensenyar (docs/30, docs/90).
void test_the_same_ink_drawn_the_other_way_is_another_character(void) {
  const ink::Field paper = a_paper();
  ink::Glyph left_to_right;
  a_line(left_to_right, 110, 150, 190, 150);
  // **El mateix camí començat per l'altre cap, i els mateixos punts**: a stroke computed backwards is not the same list of pixels
  // (the arithmetic rounds the other way), i el que aquest cas vol provar és la direcció i no el dibuix, o sigui que el que es fa és
  // donar-li el camí de davant del revés (docs/30, docs/90).
  ink::Glyph right_to_left;
  for (uint16_t i = left_to_right.count; i > 0; --i) {
    TEST_ASSERT_TRUE(right_to_left.add(left_to_right.point[i - 1].x, left_to_right.point[i - 1].y));
  }
  TEST_ASSERT_TRUE(right_to_left.lift());
  ink::Grid one;
  ink::Grid two;
  TEST_ASSERT_TRUE(ink::raster(left_to_right, paper, one));
  TEST_ASSERT_TRUE(ink::raster(right_to_left, paper, two));
  // **Les cel·les, la proporció i els traços no ho veuen**: the two drawings are the same picture of the same ink, down to the cell.
  for (uint8_t i = 0; i < ink::kCells; ++i) TEST_ASSERT_EQUAL_UINT8(one.cell[i], two.cell[i]);
  TEST_ASSERT_EQUAL_UINT8(one.aspect, two.aspect);
  TEST_ASSERT_EQUAL_UINT8(one.strokes, two.strokes);
  TEST_ASSERT_EQUAL_UINT8(one.at_x, two.at_x);
  TEST_ASSERT_EQUAL_UINT8(one.at_y, two.at_y);
  TEST_ASSERT_EQUAL_UINT8(one.size, two.size);
  // **I el camí, sí**: el començament d'un és el final de l'altre, i la distància ho compta.
  TEST_ASSERT_EQUAL_UINT8(two.way.from[0], one.way.to[0]);
  TEST_ASSERT_EQUAL_UINT8(two.way.to[0], one.way.from[0]);
  TEST_ASSERT_TRUE(one.way.from[0] != one.way.to[0]);
  TEST_ASSERT_GREATER_THAN_UINT16(0, ink::distance(one, two));
  // **I el model llegeix cada un amb el seu nom**, que és el que no podia fer quan la direcció no hi era: amb les dues distàncies a
  // zero responia sempre la primera que s'hi va ensenyar.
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
  // **I el fitxer també se l'emporta**: the direction is twelve bytes per example and a model read back is the same model.
  static uint8_t blob[512];
  // **La marca del fitxer** (1.1.78): the format says which one it is, o sigui que el que s'escriu ho diu i el que llig una versió
  // d'abans —la de la direcció i la de la volta— es queda amb el que sap (docs/70).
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

// **La quadrícula diu on és la tinta**: a circle inks a ring and the middle stays quiet, o sigui que el que el model mira és el
// dibuix i no un graó de grisos.
void test_a_circle_inks_a_ring_and_keeps_the_middle_quiet(void) {
  ink::Grid circle;
  a_circle(40, circle);
  TEST_ASSERT_TRUE(circle.inked() > 8);
  // **La cel·la del mig és el mig de la quadrícula** (12/12): with the seven grid the middle was `3,3` and with twelve it is `6,6`,
  // o sigui que la pregunta es fa amb el número de la quadrícula i no amb un que hi era escrit a mà (docs/30, docs/90).
  TEST_ASSERT_EQUAL_UINT8(ink::kQuiet, circle.cell[(ink::kSide / 2) * ink::kSide + ink::kSide / 2]);
  // **I el requadre és quadrat**: 8 vuitens, que és el que una `-` no té.
  TEST_ASSERT_EQUAL_UINT8(8, circle.aspect);
  TEST_ASSERT_EQUAL_UINT8(1, circle.strokes);
}

// **El model de la quadrícula d'abans es refusa** (12/12): a file of the seven grid read as one of twelve is fifty cells of a hundred
// and forty-four —a picture of nothing—, o sigui que el que una persona havia après amb la versió d'abans es llig com el que és, un
// fitxer d'una altra quadrícula, i la pàgina que el demana rep un «no» net en lloc de respostes d'un dibuix que no existeix (docs/30,
// docs/70).
void test_a_model_of_the_grid_before_is_refused(void) {
  static uint8_t old_one[64];
  memset(old_one, 0, sizeof(old_one));
  old_one[0] = 'I';
  old_one[1] = 'N';
  old_one[2] = 'K';
  old_one[3] = '3';
  old_one[4] = 7;   // la quadrícula d'abans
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

// **La volta que fa el camí** (1.1.78, l'amo: *«el numero de traços, la direcció el tempo i els girs? es informació que tenim…
// ajudarien a cribar abans de provar»*): the cells say where the ink is and not which way the finger went round, o sigui que una
// `o` i una `c` —la mateixa tinta amb un forat de quaranta-cinc graus— i una `s` i una `l` es queden amb les mateixes cel·les i res
// que les separe. El que la quadrícula guarda ara és quant ha girat el camí, en octants de volta i sense signe, i aquest cas mira que
// el número isca del dibuix: una ratlla no en fa cap, un cercle quasi tots i una essa la meitat (docs/30, docs/90).
void test_the_winding_of_a_path_is_the_one_the_finger_makes(void) {
  ink::Grid circle;
  a_circle(40, circle);
  ink::Grid stick;
  a_stick(stick);
  ink::Glyph ess_glyph;
  an_ess(ess_glyph);
  ink::Grid ess;
  TEST_ASSERT_TRUE(ink::raster(ess_glyph, ess));
  // **Una línia no gira**, que és el que fa que una `l` siga una ratlla i no una `o`.
  TEST_ASSERT_EQUAL_UINT8(0, stick.winding);
  // **Un cercle tanca la volta**: eight octants would be the whole lap and the last step is not counted, o sigui que el que es
  // demana és que en faça la major part.
  TEST_ASSERT_GREATER_OR_EQUAL_UINT8(6, circle.winding);
  // **I una essa gira, però no tanca la volta**: the same ink as a stick and a number of its own, que és el que la separa d'una `l`
  // (docs/30, docs/90).
  TEST_ASSERT_GREATER_THAN_UINT8(0, ess.winding);
  TEST_ASSERT_TRUE(ess.winding != stick.winding);
  // **La distància ho compta** quan les dues quadrícules ho saben, i no compta res quan no ho saben: the same two drawings without
  // the winding are the same drawing, que és el que fa que un model d'abans seguisca servint (docs/30, docs/70).
  ink::Grid circle_without = circle;
  ink::Grid stick_without = stick;
  circle_without.winding = ink::kWhereUnknown;
  stick_without.winding = ink::kWhereUnknown;
  // **El terme que afig la volta és exactament el que diu**: the distance with the two numbers is the distance without them plus six
  // points per octant, o sigui que un model d'abans i un dibuix sense camp es comparen com sempre (docs/30, docs/90).
  const uint16_t with_the_winding = ink::distance(circle, stick);
  const uint16_t without_it = ink::distance(circle_without, stick_without);
  TEST_ASSERT_GREATER_OR_EQUAL_UINT16(without_it, with_the_winding);
  TEST_ASSERT_EQUAL_UINT16(static_cast<uint16_t>((circle.winding - stick.winding) * 6),
                           static_cast<uint16_t>(with_the_winding - without_it));
  // **I el model no confon la ratlla amb el cercle**: the cells of a `l` and the cells of an `o` are far apart, i el que aquest
  // tros vigila és que el cribratge de la volta no lleve el bo.
  ink::Model model = a_model();
  TEST_ASSERT_TRUE(model.add(stick, 'l'));
  TEST_ASSERT_TRUE(model.add(circle, 'o'));
  const ink::Answer read_stick = model.guess(stick);
  TEST_ASSERT_TRUE(read_stick.any);
  TEST_ASSERT_EQUAL_CHAR('l', read_stick.top[0].text);
  const ink::Answer read_circle = model.guess(circle);
  TEST_ASSERT_TRUE(read_circle.any);
  TEST_ASSERT_EQUAL_CHAR('o', read_circle.top[0].text);
  // **I el número va al fitxer i torna**: one byte per example, o sigui que el model que es desa i es llig és el mateix.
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

// **Un model de la versió d'abans de la volta es llig** (1.1.78): a file of `INK4` is the same example with two bytes less at the end,
// o sigui que el que una persona havia après es queda i les seues mostres no saben la volta —i no compten en aquesta part de la
// distància— en lloc de dir-li que torne a ensenyar les lletres (docs/30, docs/70).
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

// **Un glif prim no s'estira**: a `-` and a `1` are the same ink in two proportions, and the grid has to keep the proportion or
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
  // **I no s'assemblen en res**: only the cell of the middle crosses, o sigui que la distància és la de dues lletres que no
  // comparteixen tinta més la del requadre.
  TEST_ASSERT_TRUE(ink::distance(bar, stick) >= 40);
  // I un model que les ha vist totes dues no les confon mai, que és el que importa.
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

// **Dos dibuixos de la mateixa lletra són a prop, i dues lletres diferents no**: el cercle i la `c` són la mateixa corba amb un
// forat, i aquesta diferència és el que el model ha de veure.
void test_two_drawings_of_one_letter_are_near_and_two_letters_are_far(void) {
  ink::Grid one;
  ink::Grid the_same;
  ink::Grid other;
  a_circle(40, one);
  a_circle(34, the_same);
  a_cee(other);
  // **El mateix cercle dibuixat dues vegades és a prop i no sempre el mateix**: with the seven grid the two radii fell on the same
  // forty-nine cells and the distance was zero; amb dotze, mig graó de radi mou una cel·la del contorn i en val dotze —que és menys
  // d'un terç del que val una lletra diferent i molt menys de `kNear` (docs/30, docs/90).
  TEST_ASSERT_LESS_THAN_UINT16(ink::kNear / 2, ink::distance(one, the_same));
  TEST_ASSERT_TRUE(ink::distance(one, other) < ink::kFar);
  TEST_ASSERT_TRUE(ink::distance(one, other) > 20);
}

// **El model escriu el que se li ha ensenyat** (docs/90): two examples, a circle and a `c`, and each drawing has to come back
// with its own letter, segur i sense preguntar.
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

// **Una lletra que ningú ha ensenyat no s'escriu**: el model ha de poder dir que no, o la banda escriuria una lletra que la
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

// **La `i` i la `l` són la mateixa línia i el punt les separa**: the cells alone cannot say it, o sigui que el model compta els
// traços i la distància els pesa (docs/90).
void test_the_dot_is_what_tells_an_i_from_an_l(void) {
  ink::Grid stick;
  ink::Grid with_a_dot;
  a_stick(stick);
  an_eye(with_a_dot);
  TEST_ASSERT_EQUAL_UINT8(1, stick.strokes);
  TEST_ASSERT_EQUAL_UINT8(2, with_a_dot.strokes);
  TEST_ASSERT_TRUE(ink::distance(stick, with_a_dot) >= 9);
}

// **El model va i torna del fitxer** (docs/70): the header, the two-bit cells and the label, i el que s'ha desat és el que es
// llegeix.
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
  // **El que torna és el que es va desar, cel·la a cel·la** (1.1.61): the file's example was fifty-three bytes and the six numbers it
  // writes are fifty-four, o sigui que cada mostra deixava la següent un byte més enllà —quatre cel·les— i el desament es tornava
  // desplaçat. Les tres lletres es reconeixien igual i el cas passava; el que no passava era que el model tornara **sencer**, i això
  // és el que aquestes línies miren: les cent quaranta-quatre cel·les de cada exemple, i els números i la direcció dels traços.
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

// **Un fitxer d'una altra quadrícula es refusa**: read as a 7x7 it would be a picture of nothing, i el model ha de quedar buit i
// no amb dues lletres inventades (docs/70).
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

// **El mateix dibuix dues vegades és una mostra**: a person who draws the same circle twice has not taught the model anything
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
  // **I el mateix dibuix amb una altra lletra sí que és una altra mostra**: és el que fa l'aprenentatge per correcció.
  TEST_ASSERT_TRUE(model.add(the_same, 'O'));
  TEST_ASSERT_EQUAL_UINT16(2, model.count);
}

// **El bloc és del qui el deixa**: a model with a full block says no, i un glif buit tampoc no és una mostra.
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

// **UNA LLETRA QUE AQUESTA MÀ ESCRIU AMB DOS TRAÇOS NO ÉS UN DIBUIX D'UN** (1.1.68, l'amo: *«escric una "c" que té un sol traç
// i el teclat reconeix "f" (IMPOSSIBLE, TÉ DOS TRAÇOS!)»*): the model that only knows a two-stroke `f` used to answer `f` for a
// one-stroke `c`, perquè la segona passada mirava també les lletres de més traços. Ara el que té més traços que el dibuix no es
// compara —eixa lletra la mà no l'ha escrita— i el que queda és el que pot haver escrit (docs/30, docs/90).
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
  // **I sense cap candidat perquè el model no coneix cap lletra d'un traç**: el que ha de dir és que no en sap cap, no una
  // lletra que la persona no ha dibuixat (docs/30, docs/90).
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
