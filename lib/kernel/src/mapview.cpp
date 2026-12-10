// **El mapa, un control del sistema** (1.1.30). Aquesta és la part que dibuixa: els trossos de la targeta, el carrer que
// una cerca ha trobat, la gota, la destinació, la persona, l'escala, els quadres del cantó, la càpsula de la cerca i el crèdit
// —el mateix dibuix que la pàgina feia des de Lua, píxel per píxel, i ara en una sola crida de C++ (docs/30, docs/40, docs/90)—.
//
// **El cau és del sistema i no d'una pàgina**: trenta trossos descodificats a la memòria que no és el heap, compartits per tots
// els mapes de totes les apps, i la targeta només es llegeix pel que no hi és (l'amo: *«TOTS els controls MapUI comparteixen el
// caché de l'SD»*) (docs/70, docs/75).
#include "board/identity.h"

// **Aquesta part viu al costat del vidre i no a tot arreu** (1.1.30): the drawing is a canvas, and a board with no page has no
// canvas to draw on —the same rule the header of `no_glass.cpp` says for `ui.cpp`, `font.cpp` and the rest—. Without this the
// file would still link, but only because nobody on a glassless board asks for it, and a file that is kept out of the build
// by luck is a file nobody notices is there (docs/30, docs/50).
#if LUNOK_GLASS

#include "kernel/mapview.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

#include "kernel/log.h"
#include "kernel/meter.h"
#include "kernel/shell.h"
#include "kernel/ui.h"
#include "kernel/vfs.h"
#include "pal/pal.h"

namespace kernel {
namespace mapview {
namespace {

const double kPi = 3.14159265358979323846;
// **El món d'un mapa no passa dels vuitanta-cinc graus**: la projecció de Mercator no té ni pols, i el que en queda es queda
// a la vora (docs/40).
const double kMostLat = 85.05112878;

// ---- la forma del que és del control i no del mapa ----

const int32_t kMargin = 6;
const int32_t kBoxSide = 56;
const int32_t kLensSide = 44;
const int32_t kCapsuleRadius = 12;
const int32_t kCapsuleAir = 8;
const int32_t kCapsuleSide = 10;
const int32_t kResultGap = 6;
const int32_t kPinRadius = 15;
const int32_t kPinRing = 5;

struct Box {
  Box() : x(0), y(0), w(0), h(0) {}
  Box(int32_t at_x, int32_t at_y, int32_t wide, int32_t tall) : x(at_x), y(at_y), w(wide), h(tall) {}
  int32_t x;
  int32_t y;
  int32_t w;
  int32_t h;
};

struct Boxes {
  Box follow;
  Box plus;
  Box minus;
  Box capsule;
  Box lens;
  Box search;
  Box results;
  Box gear;
  Box layers;
};

bool inside(const Box& box, int32_t x, int32_t y) {
  return x >= box.x && x < box.x + box.w && y >= box.y && y < box.y + box.h;
}

// **On són els quadres del cantó, la càpsula i la llista**: es calculen de la mida del control, que és el que canvia amb la
// placa i amb la banda del teclat (docs/30).
Boxes boxes_of(uint16_t room_w, uint16_t room_h, uint16_t results_h) {
  Boxes out;
  const int32_t left = kMargin + kBoxSide + 8;
  int32_t wide = static_cast<int32_t>(room_w) - kMargin - kBoxSide - 8 - left;
  if (wide < 80) wide = 80;
  out.follow = Box{kMargin, kMargin, kBoxSide, kBoxSide};
  out.plus = Box{static_cast<int32_t>(room_w) - kMargin - kBoxSide, kMargin, kBoxSide, kBoxSide};
  out.minus = Box{static_cast<int32_t>(room_w) - kMargin - kBoxSide, kMargin + kBoxSide + 8, kBoxSide, kBoxSide};
  out.capsule = Box{left, kMargin, wide, kBoxSide};
  out.lens = Box{left, kMargin, kLensSide, kBoxSide};
  out.search = Box{left + kLensSide, kMargin + kCapsuleAir, wide - kLensSide - kCapsuleSide, kBoxSide - 2 * kCapsuleAir};
  out.results = Box{left, kMargin + kBoxSide + kResultGap, wide, static_cast<int32_t>(results_h)};
  // **El cau i les capes són dos quadres més, i al cantó del mapa que no té res** (1.1.31): la roda dentada a baix a l'esquerra
  // —el lloc que la mà troba sense mirar— i les capes a la dreta, sota el «menys», que és on una persona busca el que canvia el
  // dibuix. Són del control perquè la pàgina no torni a mesurar els seus requadres (l'amo: *«un botó amb roda dentada que porta a
  // una nova vista… i un altre amb el botó layers… un menú contextual de text amb la llista de layers disponibles»*) (docs/30).
  const int32_t tall = static_cast<int32_t>(room_h);
  out.gear = Box{kMargin, (tall > 0 ? tall : 0) - kMargin - kBoxSide, kBoxSide, kBoxSide};
  out.layers = Box{out.minus.x, out.minus.y + kBoxSide + 8, kBoxSide, kBoxSide};
  return out;
}

// ---- el cau dels trossos ----

struct Slot {
  char path[80] = {0};
  uint32_t used = 0;
};

// **Els llibres del cau viuen amb els trossos i no a `.bss`** (1.1.33): the DRAM of the Paper is full to sixteen bytes
// (docs/75) and the map of this control is the biggest thing the interpreter and the page brought in one go —the thirty
// `Slot`s, the list of what is missing and the two rows of pixels of a street are five kilobytes of the scarcest memory of
// the board—, o sigui que són al mateix bloc de la PSRAM que els trossos, demanats una vegada i amb la resta (docs/75, docs/85).
uint8_t* g_block = nullptr;
uint8_t* g_cache = nullptr;  // the tiles, at the head of the block
Slot* g_slots = nullptr;
Miss* g_miss = nullptr;
int32_t* g_px = nullptr;
int32_t* g_py = nullptr;
uint8_t g_taken = 0;
uint32_t g_tick = 0;
// **El que el darrer dibuix ha trobat a faltar**, i de quin canvas era: l'app ho pregunta tot just després de dibuixar i no hi
// ha dues pàgines dibuixant al mateix temps (docs/30, docs/75).
uint8_t g_miss_slot = 0;
bool g_miss_there = false;
uint16_t g_miss_count = 0;

// **Una cel·la lliure primer i la més vella després**: els primers trenta trossos d'una encesa no fan fora cap dels que ja hi
// són, i quan el cau és ple el que marxa és el que fa més estona que no es pinta (docs/30).
int16_t a_free_slot() {
  for (uint8_t i = 0; i < kSlots; ++i) {
    if (g_slots[i].path[0] == '\0') return static_cast<int16_t>(i);
  }
  int16_t oldest = 0;
  uint32_t when = g_slots[0].used;
  for (uint8_t i = 1; i < kSlots; ++i) {
    if (g_slots[i].used < when) {
      when = g_slots[i].used;
      oldest = static_cast<int16_t>(i);
    }
  }
  return oldest;
}

// **El tros de la targeta, descodificat al cau**: el fitxer és la capçalera del format i els píxels que el vidre ja pren
// (`ICS1`, vuit bytes), o sigui que el que es copia al cau és el que hi ha després d'ella (docs/46, docs/70).
// **Si el tros ja és al cau**, sense llegir-lo: és la pregunta de la tira de fora, que no vol pagar una lectura per saber-ho.
bool in_cache(const char* folder, const char* look, uint8_t zoom, uint32_t x, uint32_t y) {
  if (g_slots == nullptr) return false;
  char path[80];
  const int written = snprintf(path, sizeof(path), "%s/%s/%u/%u/%u.ics", folder,
                               (look != nullptr && look[0] != '\0') ? look : "ink", static_cast<unsigned>(zoom),
                               static_cast<unsigned>(x), static_cast<unsigned>(y));
  if (written <= 0 || static_cast<size_t>(written) >= sizeof(path)) return false;
  for (uint8_t i = 0; i < kSlots; ++i) {
    if (g_slots[i].path[0] != '\0' && strcmp(g_slots[i].path, path) == 0) return true;
  }
  return false;
}

const uint8_t* tile_bits(const char* folder, const char* look, uint8_t zoom, uint32_t x, uint32_t y) {
  if (!cache_ready()) return nullptr;
  char path[80];
  const int written = snprintf(path, sizeof(path), "%s/%s/%u/%u/%u.ics", folder,
                               (look != nullptr && look[0] != '\0') ? look : "ink", static_cast<unsigned>(zoom),
                               static_cast<unsigned>(x), static_cast<unsigned>(y));
  if (written <= 0 || static_cast<size_t>(written) >= sizeof(path)) return nullptr;
  for (uint8_t i = 0; i < kSlots; ++i) {
    if (g_slots[i].path[0] != '\0' && strcmp(g_slots[i].path, path) == 0) {
      g_slots[i].used = ++g_tick;
      return g_cache + static_cast<uint32_t>(i) * kTileBytes;
    }
  }
  hal::Stat info;
  if (!vfs::stat(path, info) || info.type != hal::NodeType::kFile) return nullptr;
  // **El que no té la mida d'un tros no és un tros**: una baixada que es va quedar a mitges es diu i no es pinta, i la pàgina
  // l'esborra quan ho sap (docs/46, docs/70).
  if (info.size != static_cast<uint64_t>(kHeaderBytes) + kTileBytes) return nullptr;
  const int16_t at = a_free_slot();
  if (at < 0) return nullptr;
  uint8_t* room = g_cache + static_cast<uint32_t>(at) * kTileBytes;
  // La capçalera es llegeix i es llença: el que queda al cau són els píxels i res més.
  uint8_t header[kHeaderBytes];
  size_t got = 0;
  if (!vfs::read_file(path, reinterpret_cast<char*>(header), sizeof(header), got) || got != sizeof(header)) {
    return nullptr;
  }
  if (memcmp(header, "ICS1", 4) != 0) return nullptr;
  char whole[64];
  (void)whole;
  // **De dalt a baix i de cop**: el fitxer és el tros sencer i el cau és el mateix tros (docs/70).
  {
    // The read is of the whole file: the eight bytes of the header first, then the pixels where they belong. The VFS reads
    // from the start, so the pixels are read into a scratch of their own and copied — one tile on its way in, not per paint.
    static uint8_t* scratch = nullptr;
    if (scratch == nullptr) {
      meter::Scope scope(meter::kExtraAlloc);
      scratch = static_cast<uint8_t*>(pal::extra_memory().allocate(kTileBytes + kHeaderBytes, true));
      if (scratch == nullptr) return nullptr;
    }
    size_t pixels = 0;
    if (!vfs::read_file(path, reinterpret_cast<char*>(scratch), kTileBytes + kHeaderBytes, pixels) ||
        pixels != static_cast<size_t>(kTileBytes + kHeaderBytes)) {
      return nullptr;
    }
    memcpy(room, scratch + kHeaderBytes, kTileBytes);
  }
  snprintf(g_slots[at].path, sizeof(g_slots[at].path), "%s", path);
  g_slots[at].used = ++g_tick;
  ++g_taken;
  return room;
}

// ---- la forma del dibuix ----

// **Una línia gruixuda, feta de línies**: una línia del canvas fa un píxel, i s'engreixa amb un disc de desplaçaments (docs/30).
void thick_line(int16_t slot, int32_t x0, int32_t y0, int32_t x1, int32_t y1, int32_t thick, uint8_t level) {
  const int32_t half = thick / 2;
  for (int32_t dx = -half; dx <= half; ++dx) {
    for (int32_t dy = -half; dy <= half; ++dy) {
      if (dx * dx + dy * dy <= half * half + 1) {
        ui::canvas_line(slot, static_cast<int16_t>(x0 + dx), static_cast<int16_t>(y0 + dy),
                        static_cast<int16_t>(x1 + dx), static_cast<int16_t>(y1 + dy), level, nullptr);
      }
    }
  }
}

void filled_triangle(int16_t slot, int32_t cx, int32_t top, int32_t bottom, int32_t half, uint8_t level) {
  const int32_t tall = bottom - top;
  if (tall <= 0) return;
  for (int32_t i = 0; i <= tall; ++i) {
    const int32_t w = half - (half * i) / tall;
    ui::canvas_fill_rect(slot, static_cast<uint16_t>(cx - w), static_cast<uint16_t>(top + i),
                         static_cast<uint16_t>(w * 2 + 1), 1, level, nullptr);
  }
}

// **Una cantonada rodona i no un tub**: a rectangle and the four discs of its corners, which is what a radius is (docs/92).
void round_rect(int16_t slot, const Box& box, int32_t radius, uint8_t level) {
  if (radius * 2 > box.h) radius = box.h / 2;
  if (radius * 2 > box.w) radius = box.w / 2;
  if (radius < 1) radius = 1;
  ui::canvas_fill_rect(slot, static_cast<uint16_t>(box.x + radius), static_cast<uint16_t>(box.y),
                       static_cast<uint16_t>(box.w - 2 * radius), static_cast<uint16_t>(box.h), level, nullptr);
  ui::canvas_fill_rect(slot, static_cast<uint16_t>(box.x), static_cast<uint16_t>(box.y + radius),
                       static_cast<uint16_t>(box.w), static_cast<uint16_t>(box.h - 2 * radius), level, nullptr);
  ui::canvas_disc(slot, static_cast<int16_t>(box.x + radius), static_cast<int16_t>(box.y + radius),
                  static_cast<int16_t>(radius), level, nullptr);
  ui::canvas_disc(slot, static_cast<int16_t>(box.x + box.w - radius), static_cast<int16_t>(box.y + radius),
                  static_cast<int16_t>(radius), level, nullptr);
  ui::canvas_disc(slot, static_cast<int16_t>(box.x + radius), static_cast<int16_t>(box.y + box.h - radius),
                  static_cast<int16_t>(radius), level, nullptr);
  ui::canvas_disc(slot, static_cast<int16_t>(box.x + box.w - radius), static_cast<int16_t>(box.y + box.h - radius),
                  static_cast<int16_t>(radius), level, nullptr);
}

// **El quadre d'un botó**: paper, vora negra i el signe al mig —sobre un mapa de grisos un quadre negre es confon amb un
// edifici i un de gris amb una carretera— (docs/30, docs/90).
void a_button(int16_t slot, const Box& box, uint8_t level, const char* glyph) {
  ui::canvas_fill_rect(slot, static_cast<uint16_t>(box.x), static_cast<uint16_t>(box.y),
                       static_cast<uint16_t>(box.w), static_cast<uint16_t>(box.h), level, nullptr);
  ui::canvas_frame(slot, static_cast<uint16_t>(box.x), static_cast<uint16_t>(box.y),
                   static_cast<uint16_t>(box.w), static_cast<uint16_t>(box.h), 0, nullptr);
  const uint8_t scale = 4;
  const uint16_t wide = ui::font_text_width(-1, glyph, scale);
  const uint16_t tall = ui::font_line_height(-1, scale);
  ui::canvas_text(slot, static_cast<int16_t>(box.x + (box.w - static_cast<int32_t>(wide)) / 2),
                  static_cast<int16_t>(box.y + (box.h - static_cast<int32_t>(tall)) / 2), glyph, scale, 0, nullptr);
}

// **L'escala gràfica**: les mides d'una persona —deu metres, cent, un quilòmetre— i la barra que diu quants en són els píxels
// del costat (docs/30).
void paint_scale(int16_t slot, const Box& box, double lat, uint8_t zoom, bool buttons) {
  static const int32_t kBars[] = {5, 10, 20, 50, 100, 200, 500, 1000, 2000, 5000, 10000, 20000, 50000, 100000, 200000};
  const int kBarCount = static_cast<int>(sizeof(kBars) / sizeof(kBars[0]));
  const double mpp = metres_per_pixel(lat, zoom);
  int32_t metres = kBars[0];
  int32_t pixels = 1;
  for (int i = 0; i < kBarCount; ++i) {
    const int32_t px = static_cast<int32_t>(floor(kBars[i] / mpp + 0.5));
    if (px > box.w / 3) break;
    metres = kBars[i];
    pixels = px;
  }
  if (pixels < 2) pixels = 2;
  char words[24];
  if (metres >= 1000) {
    snprintf(words, sizeof(words), "%d km", static_cast<int>(metres / 1000));
  } else {
    snprintf(words, sizeof(words), "%d m", static_cast<int>(metres));
  }
  const uint16_t line = ui::font_line_height(-1, 2);
  // **L'escala puja quan hi ha la roda dentada a baix a l'esquerra** (1.1.31): the gear is the owner's button «a baix a l'esquerra» and
  // the scale was already there, o sigui que el dibuix cedeix i el número es queda a sobre del quadre (docs/30, docs/92).
  const int32_t y = buttons ? (box.h - kMargin - kBoxSide - 14 - static_cast<int32_t>(line)) : (box.h - 20);
  const int32_t x = 10;
  ui::canvas_fill_rect(slot, static_cast<uint16_t>(x - 3), static_cast<uint16_t>(y - static_cast<int32_t>(line) - 4),
                       static_cast<uint16_t>(ui::font_text_width(-1, words, 2) + 8),
                       static_cast<uint16_t>(line + 18), 15, nullptr);
  ui::canvas_text(slot, static_cast<int16_t>(x), static_cast<int16_t>(y - static_cast<int32_t>(line) - 2), words, 2, 0,
                  nullptr);
  ui::canvas_fill_rect(slot, static_cast<uint16_t>(x), static_cast<uint16_t>(y), static_cast<uint16_t>(pixels), 2, 0,
                       nullptr);
  ui::canvas_fill_rect(slot, static_cast<uint16_t>(x), static_cast<uint16_t>(y - 4), 2, 6, 0, nullptr);
  ui::canvas_fill_rect(slot, static_cast<uint16_t>(x + pixels - 2), static_cast<uint16_t>(y - 4), 2, 6, 0, nullptr);
}

// **El crèdit és de la llicència i no de la pàgina** (l'OpenStreetMap és ODbL i els seus trossos demanen el nom de qui els ha
// fets): un requadre de paper al cantó del dibuix, que és on el llegeix una persona (docs/40).
void paint_credit(int16_t slot, const Box& box, const char* words) {
  if (words == nullptr || words[0] == '\0') return;
  uint8_t scale = 2;
  while (scale > 1 && ui::font_text_width(-1, words, scale) > static_cast<uint16_t>(box.w - 16)) --scale;
  const uint16_t wide = ui::font_text_width(-1, words, scale);
  const uint16_t tall = ui::font_line_height(-1, scale);
  const int32_t x = box.w - static_cast<int32_t>(wide) - 6;
  const int32_t y = box.h - static_cast<int32_t>(tall) - 4;
  ui::canvas_fill_rect(slot, static_cast<uint16_t>(x - 3), static_cast<uint16_t>(y - 2),
                       static_cast<uint16_t>(wide + 6), static_cast<uint16_t>(tall + 4), 15, nullptr);
  ui::canvas_text(slot, static_cast<int16_t>(x), static_cast<int16_t>(y), words, scale, 4, nullptr);
}

// ---- navegar ----

double the_metres(double lat1, double lon1, double lat2, double lon2) {
  const double earth = 6371000.0;
  const double dlat = (lat2 - lat1) * kPi / 180.0;
  const double dlon = (lon2 - lon1) * kPi / 180.0;
  double a = sin(dlat / 2) * sin(dlat / 2) +
             cos(lat1 * kPi / 180.0) * cos(lat2 * kPi / 180.0) * sin(dlon / 2) * sin(dlon / 2);
  if (a < 0) a = 0;
  if (a > 1) a = 1;
  return 2 * earth * atan2(sqrt(a), sqrt(1 - a));
}

double the_bearing(double lat1, double lon1, double lat2, double lon2) {
  const double p1 = lat1 * kPi / 180.0;
  const double p2 = lat2 * kPi / 180.0;
  const double dl = (lon2 - lon1) * kPi / 180.0;
  const double y = sin(dl) * cos(p2);
  const double x = cos(p1) * sin(p2) - sin(p1) * cos(p2) * cos(dl);
  double degrees = atan2(y, x) * 180.0 / kPi;
  degrees = degrees + 360.0;
  while (degrees >= 360.0) degrees -= 360.0;
  return degrees;
}

// ---- el dibuix del que va damunt dels trossos ----

// **El carrer que la cerca ha trobat**: with a halo of paper under it and the ink on top, i els trossos que no es veuen no es
// pinten (docs/40, docs/90).
void paint_way(int16_t slot, const Box& box, double left, double top, uint8_t zoom, const View& view) {
  if (view.way == nullptr || view.way_count < 2) return;
  if (!cache_ready()) return;  // the rows of the street are the map's block and not `.bss` (docs/75)
  int32_t* px = g_px;
  int32_t* py = g_py;
  uint16_t count = view.way_count;
  if (count > kMostWay) count = kMostWay;
  bool live = false;
  for (uint16_t i = 0; i < count; ++i) {
    double x = 0;
    double y = 0;
    project(view.way[i].lat, view.way[i].lon, zoom, x, y);
    px[i] = static_cast<int32_t>(floor((x - left) * kTileSide + 0.5));
    py[i] = static_cast<int32_t>(floor((y - top) * kTileSide + 0.5));
    if (px[i] > -40 && px[i] < box.w + 40 && py[i] > -40 && py[i] < box.h + 40) live = true;
  }
  if (!live) return;
  for (int pass = 1; pass <= 2; ++pass) {
    const uint8_t level = (pass == 1) ? 15 : 0;
    const int32_t thick = (pass == 1) ? 9 : 4;
    for (uint16_t i = 1; i < count; ++i) {
      const int32_t x0 = px[i - 1];
      const int32_t y0 = py[i - 1];
      const int32_t x1 = px[i];
      const int32_t y1 = py[i];
      const bool out = (x0 < -60 && x1 < -60) || (x0 > box.w + 60 && x1 > box.w + 60) ||
                       (y0 < -60 && y1 < -60) || (y0 > box.h + 60 && y1 > box.h + 60);
      if (!out) thick_line(slot, x0, y0, x1, y1, thick, level);
    }
  }
}

// **La gota del mapa**: a disc, a triangle of rows and a ring of paper between them (docs/30, docs/92).
void paint_pin(int16_t slot, const Box& box, double left, double top, uint8_t zoom, const View& view) {
  if (!view.has_pin) return;
  double x = 0;
  double y = 0;
  project(view.pin_lat, view.pin_lon, zoom, x, y);
  const int32_t cx = static_cast<int32_t>(floor((x - left) * kTileSide + 0.5));
  const int32_t cy = static_cast<int32_t>(floor((y - top) * kTileSide + 0.5));
  if (cx < -60 || cx > box.w + 60 || cy < -60 || cy > box.h + 60) return;
  const int32_t outer = kPinRadius;
  const int32_t inner = outer - kPinRing;
  const int32_t head = cy - outer - inner;
  filled_triangle(slot, cx, head + inner, cy, outer, 15);
  ui::canvas_disc(slot, static_cast<int16_t>(cx), static_cast<int16_t>(head), static_cast<int16_t>(outer), 15, nullptr);
  filled_triangle(slot, cx, head + inner, cy - kPinRing, inner, 0);
  ui::canvas_disc(slot, static_cast<int16_t>(cx), static_cast<int16_t>(head), static_cast<int16_t>(inner), 0, nullptr);
  ui::canvas_disc(slot, static_cast<int16_t>(cx), static_cast<int16_t>(head), static_cast<int16_t>(inner - 5), 15,
                  nullptr);
}

// **La línia de punts i el cercle de la destinació**: el que fa que el mapa digui on vas i no només on ets (docs/30, docs/90).
void paint_goal(int16_t slot, const Box& box, double left, double top, uint8_t zoom, const View& view) {
  if (!view.has_goal) return;
  double gx = 0;
  double gy = 0;
  project(view.goal_lat, view.goal_lon, zoom, gx, gy);
  const int32_t x = static_cast<int32_t>(floor((gx - left) * kTileSide + 0.5));
  const int32_t y = static_cast<int32_t>(floor((gy - top) * kTileSide + 0.5));
  if (x < -40 || x > box.w + 40 || y < -40 || y > box.h + 40) return;
  int32_t from_x = box.w / 2;
  int32_t from_y = box.h / 2;
  if (view.has_mark && !view.follow) {
    double fx = 0;
    double fy = 0;
    project(view.mark_lat, view.mark_lon, zoom, fx, fy);
    from_x = static_cast<int32_t>(floor((fx - left) * kTileSide + 0.5));
    from_y = static_cast<int32_t>(floor((fy - top) * kTileSide + 0.5));
  }
  const double dx = x - from_x;
  const double dy = y - from_y;
  const double long_side = sqrt(dx * dx + dy * dy);
  if (long_side > 0) {
    // **La ratlla va a punts i no sencera**: una línia de debò es confondria amb un carrer (docs/30, docs/90).
    const double dash = 7;
    const double gap = 7;
    double at = 0;
    while (at < long_side) {
      const double a = at / long_side;
      double b = (at + dash) / long_side;
      if (b > 1) b = 1;
      ui::canvas_line(slot, static_cast<int16_t>(floor(from_x + dx * a)), static_cast<int16_t>(floor(from_y + dy * a)),
                      static_cast<int16_t>(floor(from_x + dx * b)), static_cast<int16_t>(floor(from_y + dy * b)), 4,
                      nullptr);
      at += dash + gap;
    }
  }
  ui::canvas_circle(slot, static_cast<int16_t>(x), static_cast<int16_t>(y), 11, 15, nullptr);
  ui::canvas_circle(slot, static_cast<int16_t>(x), static_cast<int16_t>(y), 10, 0, nullptr);
  ui::canvas_disc(slot, static_cast<int16_t>(x), static_cast<int16_t>(y), 3, 0, nullptr);
}

// **La persona**: un punt negre amb un anell de paper, i una ratlla que assenyala la destinació o cap a on camina (docs/30).
void paint_mark(int16_t slot, const Box& box, double left, double top, uint8_t zoom, const View& view) {
  if (!view.has_mark) return;
  int32_t mx = 0;
  int32_t my = 0;
  if (view.follow) {
    mx = box.w / 2;
    my = box.h / 2;
  } else {
    double x = 0;
    double y = 0;
    project(view.mark_lat, view.mark_lon, zoom, x, y);
    mx = static_cast<int32_t>(floor((x - left) * kTileSide + 0.5));
    my = static_cast<int32_t>(floor((y - top) * kTileSide + 0.5));
  }
  if (mx < -20 || mx > box.w + 20 || my < -20 || my > box.h + 20) return;
  ui::canvas_circle(slot, static_cast<int16_t>(mx), static_cast<int16_t>(my), 9, 15, nullptr);
  ui::canvas_disc(slot, static_cast<int16_t>(mx), static_cast<int16_t>(my), 6, 0, nullptr);
  bool line = false;
  double angle = 0;
  if (view.has_goal) {
    angle = the_bearing(view.mark_lat, view.mark_lon, view.goal_lat, view.goal_lon) - 90.0;
    line = true;
  } else if (view.mark_moves) {
    angle = view.mark_course - 90.0;
    line = true;
  }
  if (line) {
    const double long_side = 24;
    const double radians = angle * kPi / 180.0;
    ui::canvas_line(slot, static_cast<int16_t>(mx), static_cast<int16_t>(my),
                    static_cast<int16_t>(mx + static_cast<int32_t>(floor(cos(radians) * long_side))),
                    static_cast<int16_t>(my + static_cast<int32_t>(floor(sin(radians) * long_side))), 0, nullptr);
  }
}

// **La roda dentada del cau**: vuit dents rodones al voltant d'un disc amb el forat de paper al mig. **`canvas_line` no té gruix** —el
// número que se li passa és el nivell del gris—, o sigui que les dents es fan amb discs i no amb radis: una línia d'un píxel a vint
// píxels del centre no es veu (docs/30, docs/92).
void paint_gear(int16_t slot, const Box& box) {
  if (!box.w) return;
  const int32_t mx = box.x + box.w / 2;
  const int32_t my = box.y + box.h / 2;
  for (int32_t i = 0; i < 8; ++i) {
    const double radians = (static_cast<double>(i) * 45.0) * kPi / 180.0;
    const int32_t x = mx + static_cast<int32_t>(floor(cos(radians) * 13.0));
    const int32_t y = my + static_cast<int32_t>(floor(sin(radians) * 13.0));
    ui::canvas_disc(slot, static_cast<int16_t>(x), static_cast<int16_t>(y), 4, 0, nullptr);
  }
  ui::canvas_disc(slot, static_cast<int16_t>(mx), static_cast<int16_t>(my), 11, 0, nullptr);
  ui::canvas_disc(slot, static_cast<int16_t>(mx), static_cast<int16_t>(my), 5, 15, nullptr);
}

// **Les capes**: tres rombes l'un sobre l'altre, el de dalt **ple** i els de sota només la vora, que és la icona d'una pila de mapes
// que té Font Awesome (docs/30, docs/92). El ple es fa per files perquè una línia no té gruix i un roma de tres píxels d'ample
// dibuixat amb línies seria un fil.
void a_rhombus(int16_t slot, int32_t mx, int32_t y, int32_t half_wide, int32_t half_tall, uint8_t level) {
  for (int32_t d = -half_tall; d <= half_tall; ++d) {
    const int32_t wide = half_wide - (half_wide * (d < 0 ? -d : d)) / half_tall;
    if (wide <= 0) continue;
    ui::canvas_fill_rect(slot, static_cast<uint16_t>(mx - wide), static_cast<uint16_t>(y + d),
                         static_cast<uint16_t>(wide * 2), 1, level, nullptr);
  }
}

void paint_layers(int16_t slot, const Box& box) {
  if (!box.w) return;
  const int32_t mx = box.x + box.w / 2;
  const int32_t my = box.y + box.h / 2;
  const int32_t half_wide = 16;
  const int32_t half_tall = 6;
  // **El de baix i el de mig, només la vora**: un roma de dos píxels és l'ample d'una ratlla d'aquest vidre (docs/92).
  for (int32_t i = 2; i >= 1; --i) {
    const int32_t y = my - 10 + i * 10;
    a_rhombus(slot, mx, y, half_wide, half_tall, 0);
    a_rhombus(slot, mx, y, half_wide - 3, half_tall - 2, 15);
  }
  a_rhombus(slot, mx, my - 10, half_wide, half_tall, 0);
}

// **Els quadres del cantó**: el zoom més gran, el més petit, la diana que diu si el mapa va amb la persona, la roda dentada del
// cau a baix a l'esquerra i les capes sota el «menys» (docs/30).
void paint_boxes(int16_t slot, const Boxes& boxes, const View& view) {
  if (!view.buttons) return;
  a_button(slot, boxes.plus, 15, "+");
  a_button(slot, boxes.minus, 15, "-");
  a_button(slot, boxes.follow, view.follow ? 0 : 15, "");
  const int32_t mx = boxes.follow.x + boxes.follow.w / 2;
  const int32_t my = boxes.follow.y + boxes.follow.h / 2;
  ui::canvas_circle(slot, static_cast<int16_t>(mx), static_cast<int16_t>(my), 13, view.follow ? 15 : 0, nullptr);
  ui::canvas_disc(slot, static_cast<int16_t>(mx), static_cast<int16_t>(my), 4, view.follow ? 15 : 0, nullptr);
  a_button(slot, boxes.gear, 15, "");
  paint_gear(slot, boxes.gear);
  a_button(slot, boxes.layers, 15, "");
  paint_layers(slot, boxes.layers);
}

// **La càpsula de la cerca**: la lupa i la caixa són una sola forma —la tinta del voltant i el paper endinsat dos píxels— i
// una lupa dibuixada damunt d'un mapa no es veu (docs/30, docs/92).
void paint_capsule(int16_t slot, const Box& box) {
  round_rect(slot, box, kCapsuleRadius, 0);
  const int32_t thick = 2;
  Box paper{box.x + thick, box.y + thick, box.w - 2 * thick, box.h - 2 * thick};
  round_rect(slot, paper, kCapsuleRadius - thick, 15);
}

// **La lupa**: el cercle doble i el mànec de tres ratlles desplaçades, que una línia d'un píxel no es veu de lluny (docs/90).
void paint_lens(int16_t slot, const Box& box) {
  if (!box.w) return;
  const int32_t mx = box.x + box.w / 2 - 2;
  const int32_t my = box.y + box.h / 2 - 2;
  ui::canvas_circle(slot, static_cast<int16_t>(mx), static_cast<int16_t>(my), 10, 0, nullptr);
  ui::canvas_circle(slot, static_cast<int16_t>(mx), static_cast<int16_t>(my), 9, 0, nullptr);
  const int32_t x0 = mx + 7;
  const int32_t y0 = my + 7;
  for (int32_t i = 0; i <= 2; ++i) {
    ui::canvas_line(slot, static_cast<int16_t>(x0 + i), static_cast<int16_t>(y0), static_cast<int16_t>(x0 + 9 + i),
                    static_cast<int16_t>(y0 + 9), 0, nullptr);
  }
}

// **El paper de la llista**: les respostes són controls i un control no pinta el paper de sota seu, i aquesta llista cau sobre
// un mapa que és un dibuix (docs/30, docs/90).
void paint_found(int16_t slot, const Box& box) {
  if (box.h <= 0) return;
  ui::canvas_fill_rect(slot, static_cast<uint16_t>(box.x - 2), static_cast<uint16_t>(box.y - 2),
                       static_cast<uint16_t>(box.w + 4), static_cast<uint16_t>(box.h + 4), 15, nullptr);
  ui::canvas_frame(slot, static_cast<uint16_t>(box.x - 2), static_cast<uint16_t>(box.y - 2),
                   static_cast<uint16_t>(box.w + 4), static_cast<uint16_t>(box.h + 4), 0, nullptr);
}

// **La carpeta dels trossos**: la que diu l'app o la del seu sòl, que és on una app pot escriure el que baixa (docs/70).
void tile_folder(const View& view, char* out, size_t cap) {
  if (view.tiles != nullptr && view.tiles[0] != '\0') {
    snprintf(out, cap, "%s", view.tiles);
    return;
  }
  const char* app = shell::app_id();
  if (app == nullptr || app[0] == '\0') {
    snprintf(out, cap, "/data/tiles");
    return;
  }
  snprintf(out, cap, "/data/%s/tiles", app);
}

}  // namespace

// ------------------------------------------------------------------ el món

void project(double lat, double lon, uint8_t zoom, double& x, double& y) {
  double safe = lat;
  if (safe > kMostLat) safe = kMostLat;
  if (safe < -kMostLat) safe = -kMostLat;
  const double n = static_cast<double>(1ul << zoom);
  x = (lon + 180.0) / 360.0 * n;
  const double s = sin(safe * kPi / 180.0);
  y = (0.5 - log((1 + s) / (1 - s)) / (4 * kPi)) * n;
}

void unproject(double x, double y, uint8_t zoom, double& lat, double& lon) {
  const double n = static_cast<double>(1ul << zoom);
  lon = x / n * 360.0 - 180.0;
  const double e = exp(kPi * (1 - 2 * y / n));
  lat = atan((e - 1 / e) / 2) * 180.0 / kPi;
}

double metres_per_pixel(double lat, uint8_t zoom) {
  double safe = lat;
  if (safe > 85) safe = 85;
  if (safe < -85) safe = -85;
  return 156543.033928041 * cos(safe * kPi / 180.0) / static_cast<double>(1ul << zoom);
}

// ------------------------------------------------------------------ el cau

bool cache_ready() {
  if (g_block != nullptr) return true;
  // **Un bloc i no cinc**: els trossos, els seus trenta llibres, la llista del que falta i les dues files de píxels d'un
  // carrer, tot demanat d'una tirada i comptat com una sola cosa (docs/75).
  const size_t tiles = static_cast<size_t>(kSlots) * kTileBytes;
  const size_t slots = static_cast<size_t>(kSlots) * sizeof(Slot);
  const size_t miss = static_cast<size_t>(kMostMissing) * sizeof(Miss);
  const size_t rows = 2u * static_cast<size_t>(kMostWay) * sizeof(int32_t);
  const size_t wanted = tiles + slots + miss + rows;
  meter::Scope scope(meter::kExtraAlloc);
  uint8_t* block = static_cast<uint8_t*>(pal::extra_memory().allocate(wanted, true));
  if (block == nullptr) {
    log_printf(pal::kLogWarn, "MAP", "no room for the cache of tiles (%u B): the map reads the card each time",
               static_cast<unsigned>(wanted));
    return false;
  }
  g_block = block;
  g_cache = block;
  // **Aquesta primera vegada passa dins del dibuix que demana el primer tros**, o sigui que el que s'hi escriu no pot tocar
  // res del que el dibuix ja porta comptat: la llista del que falta i la seva marca són de `draw` i no d'aquí (1.1.33, i ho va
  // trobar el cas dels trossos: `missing()` tornava zero amb vuit forats al vidre).
  g_slots = reinterpret_cast<Slot*>(block + tiles);
  g_miss = reinterpret_cast<Miss*>(block + tiles + slots);
  g_px = reinterpret_cast<int32_t*>(block + tiles + slots + miss);
  g_py = g_px + kMostWay;
  for (uint8_t i = 0; i < kSlots; ++i) {
    g_slots[i].path[0] = '\0';
    g_slots[i].used = 0;
  }
  g_taken = 0;
  g_tick = 0;
  log_printf(pal::kLogInfo, "MAP", "the map's block is %u B: %u tiles of %u B and its books", static_cast<unsigned>(wanted),
             static_cast<unsigned>(kSlots), static_cast<unsigned>(kTileBytes));
  return true;
}

uint8_t cache_tiles() { return g_taken; }

void cache_forget() {
  if (g_slots == nullptr) return;
  for (uint8_t i = 0; i < kSlots; ++i) {
    g_slots[i].path[0] = '\0';
    g_slots[i].used = 0;
  }
  g_taken = 0;
  g_tick = 0;
}

// ------------------------------------------------------------------ el dibuix

bool draw(int16_t slot, const View& view, uint16_t& have, uint16_t& needed) {
  const ui::Canvas* canvas = ui::at(slot);
  if (canvas == nullptr || !canvas->in_use) return false;
  const uint16_t w = canvas->width;
  const uint16_t h = canvas->height;
  if (w == 0 || h == 0) return false;
  have = 0;
  needed = 0;
  g_miss_slot = static_cast<uint8_t>(slot);
  g_miss_there = true;
  g_miss_count = 0;
  ui::canvas_clear(slot, 15, nullptr);

  char folder[64];
  tile_folder(view, folder, sizeof(folder));
  double cx = 0;
  double cy = 0;
  project(view.lat, view.lon, view.zoom, cx, cy);
  const double n = static_cast<double>(1ul << view.zoom);
  const double left = cx - (static_cast<double>(w) / 2.0) / kTileSide;
  const double top = cy - (static_cast<double>(h) / 2.0) / kTileSide;
  const int32_t first_x = static_cast<int32_t>(floor(left));
  const int32_t last_x = static_cast<int32_t>(floor(left + static_cast<double>(w) / kTileSide));
  const int32_t first_y = static_cast<int32_t>(floor(top));
  const int32_t last_y = static_cast<int32_t>(floor(top + static_cast<double>(h) / kTileSide));
  const int32_t side = static_cast<int32_t>(n);
  for (int32_t ty = first_y; ty <= last_y; ++ty) {
    if (ty < 0 || ty >= side) continue;
    for (int32_t tx = first_x; tx <= last_x; ++tx) {
      int32_t col = tx % side;
      if (col < 0) col += side;
      // **El tros va on l'aritmètica diu i enlloc més** (1.1.41): the tile was snapped to an even pixel because a picture that
      // lands on one is copied a row at a time (`image_row`, docs/30, docs/75) — però aquest tros no va per aquell camí (va per
      // `canvas_bitmap`, que és píxel a píxel), i el que feia la relliscada era **arrodonir cap a zero**: `-101 % 2` és `-1` i
      // `155 % 2` és `1`, o sigui que el tros de l'esquerra es movia un píxel a la dreta i el de la dreta un a l'esquerra, i dos
      // veïns es trepitjaven dos píxels. Al vidre es veia com el que l'amo va dir: *«el mapa surt amb talls, com mal alineat»* —
      // una osca a cada costura i la lletra d'un carrer escrita dues vegades (docs/30, docs/90).
      const int32_t px = static_cast<int32_t>(floor((tx - left) * kTileSide + 0.5));
      const int32_t py = static_cast<int32_t>(floor((ty - top) * kTileSide + 0.5));
      ++needed;
      const uint8_t* bits = tile_bits(folder, view.look, view.zoom, static_cast<uint32_t>(col), static_cast<uint32_t>(ty));
      if (bits != nullptr &&
          ui::canvas_bitmap(slot, static_cast<int16_t>(px), static_cast<int16_t>(py), kTileSide, kTileSide, bits,
                            kTileStride, nullptr, false)) {
        ++have;
      } else {
        // **Un tros que ve es veu com un tros que ve** i no com un forat: un requadre clar i prou (docs/30). **Els trossos de la vora
        // comencen fora del canvas** (px negatiu), i una caixa que s'escanya a la vora es pinta sencera o no es pinta gens: el que no
        // es pot fer és donar-li a la primitiva un negatiu convertit en un número de setze bits, que és una caixa a l'altre cantó del
        // món (mesurat per la prova dels trossos, docs/90).
        int32_t rx = px + 1;
        int32_t ry = py + 1;
        int32_t rw = kTileSide - 2;
        int32_t rh = kTileSide - 2;
        if (rx < 0) {
          rw += rx;
          rx = 0;
        }
        if (ry < 0) {
          rh += ry;
          ry = 0;
        }
        if (rx + rw > static_cast<int32_t>(w)) rw = static_cast<int32_t>(w) - rx;
        if (ry + rh > static_cast<int32_t>(h)) rh = static_cast<int32_t>(h) - ry;
        if (rw > 0 && rh > 0) {
          ui::canvas_fill_rect(slot, static_cast<uint16_t>(rx), static_cast<uint16_t>(ry), static_cast<uint16_t>(rw),
                               static_cast<uint16_t>(rh), 13, nullptr);
        }
        if (g_miss != nullptr && g_miss_count < kMostMissing) {
          Miss& miss = g_miss[g_miss_count++];
          miss.z = view.zoom;
          miss.x = static_cast<uint32_t>(col);
          miss.y = static_cast<uint32_t>(ty);
          const double dx = tx + 0.5 - cx;
          const double dy = ty + 0.5 - cy;
          miss.d = static_cast<int32_t>((dx * dx + dy * dy) * 1000.0);
        }
      }
    }
  }
  // **El més a prop del mig primer**, que és l'ordre en què s'han de baixar (docs/30).
  for (uint16_t i = 1; i < g_miss_count; ++i) {
    Miss one = g_miss[i];
    int32_t j = static_cast<int32_t>(i) - 1;
    while (j >= 0 && g_miss[j].d > one.d) {
      g_miss[j + 1] = g_miss[j];
      --j;
    }
    g_miss[j + 1] = one;
  }

  const Boxes boxes = boxes_of(w, h, view.results_h);
  const Box room{0, 0, static_cast<int32_t>(w), static_cast<int32_t>(h)};
  paint_way(slot, room, left, top, view.zoom, view);
  paint_pin(slot, room, left, top, view.zoom, view);
  paint_goal(slot, room, left, top, view.zoom, view);
  paint_mark(slot, room, left, top, view.zoom, view);
  if (view.scale) paint_scale(slot, room, view.lat, view.zoom, view.buttons);
  paint_boxes(slot, boxes, view);
  if (view.search) {
    paint_capsule(slot, boxes.capsule);
    paint_lens(slot, boxes.lens);
    paint_found(slot, boxes.results);
  }
  if (view.credit) paint_credit(slot, room, view.credit ? "(c) OpenStreetMap contributors" : nullptr);
  return true;
}

uint16_t missing(int16_t slot, Miss* out, uint16_t capacity) {
  if (g_miss == nullptr || !g_miss_there || g_miss_slot != static_cast<uint8_t>(slot) || out == nullptr) return 0;
  uint16_t count = g_miss_count;
  if (count > capacity) count = capacity;
  for (uint16_t i = 0; i < count; ++i) out[i] = g_miss[i];
  return count;
}

// ------------------------------------------------------------------ el dit

uint8_t tap(int16_t slot, const View& view, int16_t x, int16_t y, double& lat, double& lon) {
  const ui::Canvas* canvas = ui::at(slot);
  if (canvas == nullptr) return luabind::kMapTapNone;
  const Boxes boxes = boxes_of(canvas->width, canvas->height, view.results_h);
  if (view.buttons && inside(boxes.plus, x, y)) return luabind::kMapTapPlus;
  if (view.buttons && inside(boxes.minus, x, y)) return luabind::kMapTapMinus;
  if (view.buttons && inside(boxes.follow, x, y)) return luabind::kMapTapFollow;
  if (view.buttons && inside(boxes.gear, x, y)) return luabind::kMapTapGear;
  if (view.buttons && inside(boxes.layers, x, y)) return luabind::kMapTapLayers;
  if (view.search) {
    if (inside(boxes.lens, x, y)) return luabind::kMapTapLens;
    if (inside(boxes.capsule, x, y)) return luabind::kMapTapSearch;
    if (boxes.results.h > 0 && inside(boxes.results, x, y)) return luabind::kMapTapResults;
  }
  double cx = 0;
  double cy = 0;
  project(view.lat, view.lon, view.zoom, cx, cy);
  const double left = cx - (static_cast<double>(canvas->width) / 2.0) / kTileSide;
  const double top = cy - (static_cast<double>(canvas->height) / 2.0) / kTileSide;
  const double n = static_cast<double>(1ul << view.zoom);
  const double tile_x = left + static_cast<double>(x) / kTileSide;
  const double tile_y = top + static_cast<double>(y) / kTileSide;
  double wrapped = tile_x;
  while (wrapped < 0) wrapped += n;
  while (wrapped >= n) wrapped -= n;
  unproject(wrapped, tile_y, view.zoom, lat, lon);
  return luabind::kMapTapMap;
}

void pan(int16_t slot, const View& view, int16_t dx, int16_t dy, double& lat, double& lon) {
  (void)slot;
  double x = 0;
  double y = 0;
  project(view.lat, view.lon, view.zoom, x, y);
  const double n = static_cast<double>(1ul << view.zoom);
  // **El dit empeny el paper**: arrossegar cap a la dreta ensenya el que hi ha a l'esquerra (docs/30).
  double nx = x - static_cast<double>(dx) / kTileSide;
  double ny = y - static_cast<double>(dy) / kTileSide;
  if (ny < 0) ny = 0;
  if (ny > n) ny = n;
  while (nx < 0) nx += n;
  while (nx >= n) nx -= n;
  unproject(nx, ny, view.zoom, lat, lon);
}

bool warm(int16_t slot, const View& view) {
  const ui::Canvas* canvas = ui::at(slot);
  if (canvas == nullptr || !canvas->in_use) return false;
  if (!cache_ready()) return false;
  const uint16_t w = canvas->width;
  const uint16_t h = canvas->height;
  if (w == 0 || h == 0) return false;
  char folder[64];
  tile_folder(view, folder, sizeof(folder));
  double cx = 0;
  double cy = 0;
  project(view.lat, view.lon, view.zoom, cx, cy);
  const double left = cx - (static_cast<double>(w) / 2.0) / kTileSide;
  const double top = cy - (static_cast<double>(h) / 2.0) / kTileSide;
  const int32_t first_x = static_cast<int32_t>(floor(left));
  const int32_t last_x = static_cast<int32_t>(floor(left + static_cast<double>(w) / kTileSide));
  const int32_t first_y = static_cast<int32_t>(floor(top));
  const int32_t last_y = static_cast<int32_t>(floor(top + static_cast<double>(h) / kTileSide));
  const int32_t side = static_cast<int32_t>(1ul << view.zoom);
  // **La tira de fora, i el més a prop del mig primer**: the tile the finger is about to show is the one worth the read.
  double best_d = 0;
  int32_t best_x = 0;
  int32_t best_y = 0;
  bool found = false;
  for (int32_t ty = first_y - 1; ty <= last_y + 1; ++ty) {
    for (int32_t tx = first_x - 1; tx <= last_x + 1; ++tx) {
      const bool edge = tx < first_x || tx > last_x || ty < first_y || ty > last_y;
      if (!edge || ty < 0 || ty >= side) continue;
      int32_t col = tx % side;
      if (col < 0) col += side;
      if (in_cache(folder, view.look, view.zoom, static_cast<uint32_t>(col), static_cast<uint32_t>(ty))) continue;
      const double dx = tx + 0.5 - cx;
      const double dy = ty + 0.5 - cy;
      const double d = dx * dx + dy * dy;
      if (!found || d < best_d) {
        found = true;
        best_d = d;
        best_x = col;
        best_y = ty;
      }
    }
  }
  if (!found) return false;
  return tile_bits(folder, view.look, view.zoom, static_cast<uint32_t>(best_x), static_cast<uint32_t>(best_y)) != nullptr;
}

void zoom(int16_t slot, const View& view, int8_t steps, double& lat, double& lon, uint8_t& zoom_out) {
  (void)slot;
  int32_t wanted = static_cast<int32_t>(view.zoom) + steps;
  if (wanted < kMinZoom) wanted = kMinZoom;
  if (wanted > kMaxZoom) wanted = kMaxZoom;
  zoom_out = static_cast<uint8_t>(wanted);
  // **El punt del mig es queda al mig**: el zoom és una lupa sobre el que la persona mira (docs/30).
  lat = view.lat;
  lon = view.lon;
  (void)the_metres;
}

}  // namespace mapview
}  // namespace kernel

#endif  // LUNOK_GLASS
