// **El glif, la quadrícula i el model** (docs/30, docs/90): the three pieces of a handwriting keyboard that learns the hand it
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
    // **El primer punt d'un traç l'obre**: a stroke that begins where there is no room for its first point is a stroke that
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

// ------------------------------------------------------------------ la quadrícula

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

// **El lloc dins del camp, en vuitens** (0.195.0): eighths and not quarters, perquè és el pas que separa una `-` del mig d'una `_`
// del peu (tres vuitens, mesurats) i alhora un pèl de traç no mou el número més d'un; el pes de la distància és el que decideix quant
// compta, i qui dibuixa el mateix traç una mica més amunt té el seu exemple a prop (docs/30, docs/90).
uint8_t eighth_of(int32_t at, int32_t field) {
  if (field <= 0) return kWhereUnknown;
  int32_t eighth = (at * 8) / field;
  if (eighth < 0) eighth = 0;
  if (eighth > 8) eighth = 8;
  return static_cast<uint8_t>(eighth);
}

// **El terç del requadre on cau una cel·la de la quadrícula**: the seven cells cut in three —0..2, 3..5, 6— i el sis va al terç de
// la dreta, que és el que fa que una `l` comenci a dalt i no a la meitat (docs/30, docs/90).
// **Quant gira el camí** (1.1.78, l'amo: *«el numero de traços, la direcció el tempo i els girs… ajudarien a cribar abans de
// provar»*): every segment of the path is compared with the one before it and the turn is added **without its sign** —una `o` feta
// cap a la dreta i la mateixa feta cap a l'esquerra són la mateixa lletra—, so a stroke that closes a lap adds up to eight octants
// and one that goes and comes back adds nothing (docs/30, docs/90).
// **Els passos curts no compten**: a finger of twenty frames a second draws a segment of four pixels and the tremor of a hand is
// smaller than that, o sigui que el que es mira és el vector entre punts separats per `kStep` píxels i no cada mostra.
const int32_t kStep = 6;

// **Quant gira un vector respecte d'un altre, en centèsimes d'octant** (1.1.78): zero is straight on and four hundred is half a
// lap. No angle is measured —only the signs of the two products and one division— i la tangent es corregeix amb el polinomi
// d'arctangent de sempre, que dona el mig grau: sense eixa correcció un cercle de setze punts suma quaranta-u per pas en lloc de
// cinquanta i el dibuix que tanca la volta no ho diu (docs/30, docs/90).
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
  // **El mig grau del polinomi** (atan(x)/(pi/4) ≈ x + x(1-x)(0.3116 + 0.0844x)), en mil·lèsimes i amb enters: 346 is the mean of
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
      // **El vector següent, i prou llarg per a dir una direcció**: a step shorter than `kStep` is a finger that has not moved.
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
      // forty-eight points turns seven degrees and a half per step, o sigui que sumar-lo sencer és el que fa que la volta isca
      // sencera— i el que va i torna, com la tremolor d'una mà, es resta tot sol (docs/30, docs/90).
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
  // **Un toc és un punt i no una negativa** (0.195.0): every point in the same place is a finger that pressed, i un `.` és això
  // mateix; abans es refusava i el punt no es podia escriure. El que el separa d'una ratlla és la `size`, i per això aquesta porta
  // vol el camp (docs/30, docs/90).
  const int32_t longest = (width > height) ? width : height;
  const int32_t centre_x2 = static_cast<int32_t>(x0) + x1;
  const int32_t centre_y2 = static_cast<int32_t>(y0) + y1;

  for (uint8_t s = 0; s < g.strokes; ++s) {
    const uint16_t from = g.start[s];
    const uint16_t to = (s + 1 < g.strokes) ? g.start[s + 1] : g.count;
    if (from >= to) continue;
    int32_t last = -1;
    // **I d'on a on va el traç** (1.1.47): the cell of its first point and the one of its last, in the order the finger made them,
    // que és el que la tinta no diu i el que separa una `n` d'una `u` (docs/30, docs/90).
    const int32_t from_cx = clamped(on_the_grid(g.point[from].x, centre_x2, longest) / 8, 0, kSide - 1);
    const int32_t from_cy = clamped(on_the_grid(g.point[from].y, centre_y2, longest) / 8, 0, kSide - 1);
    const int32_t to_cx = clamped(on_the_grid(g.point[to - 1].x, centre_x2, longest) / 8, 0, kSide - 1);
    const int32_t to_cy = clamped(on_the_grid(g.point[to - 1].y, centre_y2, longest) / 8, 0, kSide - 1);
    out.way.from[s] = third_of(from_cx, from_cy);
    out.way.to[s] = third_of(to_cx, to_cy);
    if (to - from == 1) {
      // **Un traç d'un sol punt és el punt d'una `i`**: it still inks its cell, and it is what tells `i` from `l`.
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
  // **La proporció del requadre, en vuitens**: 8 is square or wider, 1 is a hair. Un `-` i un `|` són la mateixa tinta i no són
  // la mateixa lletra.
  int32_t aspect = (width * 8 + longest / 2) / longest;
  if (aspect < 1) aspect = 1;
  if (aspect > 8) aspect = 8;
  out.aspect = static_cast<uint8_t>(aspect);
  // **On i quant, si el camp es diu**: the centre of the ink in quarters of the field, and the longest side of the ink over the
  // longest side of the field. A `-` in the middle and a `_` at the bottom differ here and nowhere else, i un `.` és `size` zero
  // mentre una ratlla que travessa el paper és tres (docs/30, docs/90).
  if (where.known()) {
    // **El centre de la tinta, en coordenades del camp**: the points come in the coordinates of the page and the field is a box
    // inside it, o sigui que primer es treu l'origen i després es mira on cau (docs/30, docs/90).
    const int32_t centre_x = (static_cast<int32_t>(x0) + x1) / 2 - where.x;
    const int32_t centre_y = (static_cast<int32_t>(y0) + y1) / 2 - where.y;
    // **La mida es mesura en vuitens de l'ALÇADA del camp i no del seu costat més llarg** (12/12, i és el que fa que el model servisca
    // de debò): the band has two zones of different shape —the letters panel is three hundred and thirty wide and the numbers one two
    // hundred—, o sigui que la mateixa ratlla dibuixada igual en tenia dues `size` distintes, i el paper del trainer encara una altra.
    // L'alçada és la mateixa a tot arreu (la de la superfície de la banda), i és la línia d'escriptura que aquests números miren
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
  // **Els altres termes es doblen amb la quadrícula** (12/12): the cells of a twelve grid are twice the ones of a seven, o siga que
  // el que compta per cel·la pesa el doble que abans i la resta es queda amb el mateix pes relatiu si també es dobla; els llindars
  // (`kNear`, `kFar`, `kMargin`) van amb ells (docs/30, docs/90).
  total = static_cast<uint16_t>(total + static_cast<uint16_t>(absolute(a.aspect - b.aspect) * 6));
  // **Els traços pesen més que una cel·la**: `l` i `i` són la mateixa línia i una té un punt, o sigui que comptar-los és el que
  // les separa quan la quadrícula ja no pot (docs/90).
  total = static_cast<uint16_t>(total + static_cast<uint16_t>(absolute(a.strokes - b.strokes) * 18));
  // **I la direcció dels traços** (1.1.47, l'amo: *«ha de guardar també la direcció del traç»*): for every stroke the two have, the
  // distance between where it began and where it ended —Manhattan over the thirds, so a start a third off costs one and the opposite
  // corner four: el mateix dibuix fet al revés són dos passos per traç— multiplicada per 4. Un `6` i un `9`, o una `n` i una `u`, són
  // la mateixa tinta, la mateixa proporció i el mateix nombre de traços, i **aquests setze punts per traç són l'única cosa que les
  // separa**; i setze punts no són res al costat dels vint-i-cinc que separen dues lletres diferents (mesurat al cas de `test_ink`,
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
  // **I el lloc i la mida, quan les dues en saben** (0.195.0): a `-` and a `_` are the same cells and the same aspect, o sigui que
  // aquests tres números són l'única cosa que les separa; la mida pesa més perquè un `.` i una `-` també són la mateixa tinta. Una
  // quadrícula sense camp no compta en cap dels tres, que és el que fa que un dibuix sense camp es pugui comparar amb un model vell
  // (docs/30, docs/90).
  // **Quant compta cada un, i per què no pesen igual**: `at_y` és la línia d'escriptura —el mig i el peu de la pàgina són dues coses—
  // i pesa **12** per vuitè, que és el que fa que un `-` del mig i un `_` del peu (dos vuitens) estiguin a 24 i no a 16, és a dir per
  // sobre de `kNear` i no només per sobre de `kMargin` (mesurat: vegeu el cas de `test_ink`); `size` és el que separa un punt d'una
  // ratlla i pesa 10; i `at_x` pesa **2** i no més perquè el paper d'entrenament és ample i **on, d'ample, dibuixa una persona és
  // soroll**: el mateix `-` al mig del paper i a l'esquerra no han de ser dues ratlles (docs/30, docs/90).
  // **I la mida del dibuix dins del camp no compta** (1.1.68, l'amo: *«si l'app Handwrite i el teclat tenen tamany i posició
  // diferent els traços no coincidiran»*): `size` deia quant del camp ocupa el dibuix, i una mateixa `c` dibuixada menuda al teclat
  // i gran a l'app són dos vuitens de diferència —quaranta punts—, que és tot el marge de `kNear`. El que la lletra és ho diu la
  // quadrícula, que ja s'escala per la caixa del dibuix: amb quina mida l'ha feta un dit no és la lletra (docs/30, docs/90).
  // **El que queda és on, i no quant**: `at_y` segueix pesant 24 perquè és el que separa un `-` del mig d'un `_` del peu —dos
  // vuitens, quaranta-vuit punts, per sobre de `kNear`— i les dues bandes del sistema fan la mateixa alçada de camp (`kZoneH`), o
  // sigui que el vuitè d'una i el de l'altra són el mateix (docs/30).
  if (a.at_x != kWhereUnknown && b.at_x != kWhereUnknown) {
    total = static_cast<uint16_t>(total + static_cast<uint16_t>(absolute(a.at_x - b.at_x) * 4));
    total = static_cast<uint16_t>(total + static_cast<uint16_t>(absolute(a.at_y - b.at_y) * 24));
  }
  // **I la volta del camí** (1.1.78): una `o` i una `c` són la mateixa tinta cel·la a cel·la, la mateixa proporció i la mateixa
  // direcció, i el que les separa és que una tanca la volta i l'altra no —set octants i sis, mesurat—; una `s` i una `l` són totes
  // dues una ratlla amb les mateixes cel·les, i el que les separa és que la `s` en fa tres. Pesa **6** per octant i no més: una `c`
  // ha de continuar essent un candidat d'una `o` dibuixada torta —és el que fa que la banda pregunte en lloc de callar— i una `l`
  // contra una `o` ja estan a 42, que és prou perquè no es confonguen (docs/30, docs/90).
  if (a.winding != kWhereUnknown && b.winding != kWhereUnknown) {
    total = static_cast<uint16_t>(total + static_cast<uint16_t>(absolute(a.winding - b.winding) * 6));
  }
  return total;
}

namespace {

// **El que no pot ser, sense mirar les cent quaranta-quatre cel·les** (1.1.78, l'amo: *«descartar molt ràpid candidats que no
// s'ajusten per reduir el conjunt de caràcters a provar»*): the number of strokes is already asked at the door; the shape of the box
// (a `-` and a `|` are the same ink in two proportions) and whether the path closes a lap are two comparisons and a subtraction, i
// el que cau ací no paga la distància. **Els marges són amples a posta**: el que es lleva és el que una mà no pot dibuixar de la
// mateixa lletra, i el que no es lleva es compara com sempre (docs/30, docs/90).
bool could_be(const Grid& drawn, const Grid& one) {
  if (absolute(drawn.aspect - one.aspect) > 2) return false;
  if (drawn.winding != kWhereUnknown && one.winding != kWhereUnknown) {
    // **Una lletra que no fa cap volta i una que en fa una no són la mateixa**: `l` and `o`, `i` and `e`... i el contrari. El que
    // compta com a "cap volta" és fins a un octant, perquè una `l` amb cua o un `t` amb el travesser fet d'un traç giren una mica i
    // no per això deixen de ser el que són (docs/30, docs/90).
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

// **Quan es pot escriure sense preguntar**: the first has to be near and it has to be ahead of the second. A tie between two letters
// is exactly the case the three candidates are for, i el toc d'un d'ells és un exemple nou (docs/90).
void judge(Answer& out) {
  out.any = out.count > 0;
  out.confident = out.any && out.top[0].distance <= kNear &&
                  (out.count == 1 || (out.top[1].distance - out.top[0].distance) >= kMargin);
}

}  // namespace

Answer Model::guess(const Grid& grid) const {
  Answer out;
  if (!usable() || grid.inked() == 0) return out;
  // **Els traços estrenyen la llista abans de comparar** (1.1.61, l'amo: *«la lletra a es un sol traç… la i te dos… la k en te 3;
  // amb això pots limitar la llista a comparar i ser més ràpid»*): a `k` of three strokes is not going to be the `a` of one, i una
  // mostra que no té els mateixos traços no paga les cent quaranta-quatre cel·les de la distància. La primera passada és només dels
  // exemples que tenen **tants traços com el dibuix o menys**; si amb eixos no n'hi ha prou per escriure sense preguntar, es mira una
  // vegada més la resta cap avall, perquè una mà dibuixa la mateixa `a` amb un traç o amb dos i el que no pot passar és que el
  // candidat bo no arribe a la llista. **I cap amunt**: vegeu la segona passada (docs/30, docs/90).
  for (uint16_t i = 0; i < count; ++i) {
    // **Una lletra de més traços que el dibuix és impossible i no es compara** (1.1.68): a glyph of one stroke cannot
    // be a letter that this person draws with two, i eixa és la regla que fa que una `c` d'un traç no isca mai com una `f`
    // (docs/30, docs/90).
    if (examples[i].grid.strokes > grid.strokes) continue;
    // **I el que ni tan sols pot ser, fora abans de mesurar**: the cells cost a hundred and forty-four comparisons and this costs one.
    if (!could_be(grid, examples[i].grid)) continue;
    const uint16_t d = distance(grid, examples[i].grid);
    if (d > kFar) continue;
    note(out, examples[i].text, d);
  }
  judge(out);
  if (out.confident) return out;
  // **La segona passada és el model cap avall i no el de més traços** (1.1.62 i 1.1.68): with the filter alone, a drawing whose
  // strokes the finger counted as five —every time it lifts there is a stroke, and a hand on a band leaves short ones— found no
  // example at one stroke apart and the band said it read nothing, o sigui que el filtre s'ha de poder deixar córrer. El que **no**
  // es deixa córrer és cap amunt: una lletra que esta persona escriu amb dos traços no és un dibuix d'un, i eixa comparació és la
  // que va fer que una `c` isquera com una `f` (l'amo: *«IMPOSSIBLE, TÉ DOS TRAÇOS!»*, docs/30, docs/90).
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

// ------------------------------------------------------------------ el fitxer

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
    // **I els dotze bytes de la direcció** (1.1.47): on comença i on s'acaba cada un dels sis traços, en terços, amb `kGone` al lloc
    // d'un traç que la mostra no té.
    memcpy(after + 6, model.examples[i].grid.way.from, kMaxStrokes);
    memcpy(after + 6 + kMaxStrokes, model.examples[i].grid.way.to, kMaxStrokes);
    // **I la volta, un byte al final** (1.1.78): at the end and not in the middle, o sigui que el fitxer d'abans es llig com sempre
    // i només el que s'aprenga des d'ara la porta (docs/30, docs/70).
    after[6 + 2 * kMaxStrokes] = model.examples[i].grid.winding;
    at += kExampleBytes;
  }
  return need;
}

bool load(Model& model, const uint8_t* in, size_t len) {
  if (!model.usable()) return false;
  model.count = 0;
  if (in == nullptr || len < kHeaderBytes) return false;
  // **La marca de la versió d'abans no es llig** (12/12): a model of the seven grid read as one of twelve is fifty cells of a
  // hundred and forty-four, o sigui que es refusa i la pàgina diu que no en sap cap —la persona torna a ensenyar les lletres— en lloc
  // de llegir un dibuix que no és (docs/30, docs/70).
  // **El model d'abans es llig** (1.1.78): un `INK4` és el mateix exemple amb dos bytes menys al final, o sigui que es queda el
  // que la persona havia après i les seues mostres no saben els girs —`kWhereUnknown`, que no compta— (docs/30, docs/70).
  const bool before = (memcmp(in, kMagicBefore, sizeof(kMagicBefore)) == 0);
  if (!before && memcmp(in, kMagic, sizeof(kMagic)) != 0) return false;
  // **Una altra quadrícula és un altre model**: the cells of a 5x5 read as a 7x7 are a picture of nothing, so the blob is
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
