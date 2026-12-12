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
#include "kernel/net.h"
#include "kernel/shell.h"
#include "kernel/thumb.h"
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

// **Un tros que la vista demana i que la cua encara deu** (12/12): el zoom, el tros i la vista en què es va encuar, que és el que
// diu si encara és d'ara o d'una vista que ha marxat (docs/30).
// **Sense valors de sèrie**: these two live in the block and are never built with a constructor —the whole `Queue` is cleared with a
// `memset` and every `Pending` gets its four fields where it is made—, i un tipus amb inicialitzadors de membre no és agregat en
// `gnu++11` ni es pot netejar amb `memset` (`-Wclass-memaccess`, mesurat al build de l'emulador) (docs/75).
struct Pending {
  uint32_t x;
  uint32_t y;
  uint32_t view;
  uint8_t z;
};

// **El sostre de la cua**: la vista d'aquest vidre són dotze trossos i la seua corona trenta, o siga que seixanta-quatre és la vista,
// la corona i el que queda d'una vista que ha marxat; més és memòria per a res (docs/30, docs/75).
const uint16_t kQueueMost = 64;
const uint8_t kFailedMost = 24;   // el que el servidor ha dit que no, i que no es torna a demanar en aquesta encesa
const uint8_t kFailedCap = 16;    // "x/y@z" i prou, que és el que cap en un nom de tros
const uint16_t kSaidCap = 160;    // el que la franja diu
// **Una corona i prou** (12/12, l'amo: *«baixa-ho a 1 franja millor»*): és el *short-range look-ahead* que la política del servei
// deixa, i el número no puja tot sol (docs/40).
const uint8_t kLookAhead = 1;
const uint32_t kDownloadMs = 12000;
const uint32_t kWaitMs = 30000;   // el servidor que diu «prou» es creu
const uint32_t kBusyMs = 3000;
const uint32_t kSpaceMs = 5000;   // l'espai es pregunta cada cinc segons i no a cada torn: passejar per un FAT costa
const uint64_t kFreeFloor = 512u * 1024u;
const uint32_t kWarmMs = 500;

// **Les capes del servidor** (11/12, l'amo: *«et vaig demanar que posessis les capes del servidor»*): three styles **that need no
// key**, with their tone (`gamma` 3 darkens the ordinary map until it is readable on this glass; the topographic one is already dark
// and asks 0.7) and their credit, which is what the licence obliges to say. A style that wants an account is not here: a map that
// asks for a key does not open on the board (docs/30, docs/40).
const Layer kKnownLayers[] = {
    {"ink", "https://tile.openstreetmap.org/%d/%d/%d.png", 3.0f, "(c) OpenStreetMap contributors"},
    {"hot", "https://a.tile.openstreetmap.fr/hot/%d/%d/%d.png", 3.0f, "(c) OpenStreetMap contributors, HOT"},
    {"topo", "https://a.tile.opentopomap.org/%d/%d/%d.png", 0.7f,
     "(c) OpenTopoMap (CC-BY-SA), (c) OpenStreetMap contributors"},
};
const uint8_t kKnownCount = static_cast<uint8_t>(sizeof(kKnownLayers) / sizeof(kKnownLayers[0]));

// **La capa d'un nom**: the server's style when the name is one of them, and otherwise the ordinary map —a name the control does not
// know is a folder somebody left on the card, and it is read with the tone and the credit of the plain map, which is what it was made
// with (docs/30, docs/70).
const Layer* a_layer(const char* name) {
  if (name != nullptr && name[0] != '\0') {
    for (uint8_t i = 0; i < kKnownCount; ++i) {
      if (strcmp(kKnownLayers[i].name, name) == 0) return &kKnownLayers[i];
    }
  }
  return &kKnownLayers[0];
}

// **El que la cua recorda entre torns**: la vista que va veure l'última vegada —per a saber si la persona s'ha mogut prou com per
// a llençar el que hi havia—, l'espera que ha demanat el servidor, l'espai que el disc va dir fa un moment, el tros que té a l'aire
// i la resposta que ha arribat. Viu al bloc i no a `.bss`, com els trossos (docs/30, docs/75).
struct Queue {
  uint16_t count;
  uint16_t failed_count;
  uint32_t generation;
  uint32_t ring_generation;
  uint32_t wait_ms;
  uint32_t space_ms;
  uint32_t warm_ms;
  uint32_t asked_ms;
  uint64_t space_free;
  double lat;
  double lon;
  uint8_t zoom;
  Pending current;   // el tros que és a l'aire, o l'últim de què s'ha parlat
  bool watched;
  bool space_known;
  bool asking;
  bool answered;
  bool ok;
  int16_t status;
  float gamma;
  char look[16];
  char code[16];
  char png[112];
  char ics[112];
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
Pending* g_queue = nullptr;   // els trossos que la vista deu, al bloc
Queue* g_queue_state = nullptr;
char* g_failed = nullptr;     // el que el servidor ha dit que no, al bloc
char* g_said = nullptr;       // el que la franja ha de dir, al bloc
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

// ------------------------------------------------------------------ la cua dels trossos
//
// **La cua és del control i no de la pàgina** (12/12, l'amo: *«això ho ha de fer el control, no lua, lua només mostra un mapa i la
// barra d'abaix. La resta es tot el controlUI map (les dades de la barra d'abaix s'obtenen del control)»*). El que la pàgina fa és
// dir quina vista mira —una vegada per torn— i llegir els números que la franja diu; l'ordre, el sostre, l'expulsió del pitjor, la
// corona del look-ahead, la targeta, la xarxa i la política del servei viuen ací, o siga que tots els mapes de totes les apps es
// comporten igual (docs/30, docs/40, docs/70).

namespace {

// La vista que la cua mira en aquest torn: el centre projectat i el zoom, que és el que ordena l'espiral.
struct Aim {
  uint8_t zoom = 0;
  double cx = 0;
  double cy = 0;
};

uint32_t now_ms() { return static_cast<uint32_t>(pal::system().millis()); }

void say(const char* words) {
  if (g_said == nullptr) return;
  snprintf(g_said, kSaidCap, "%s", (words != nullptr) ? words : "");
}

// **La clau d'un tros**: el que es compara per a no encuar-lo dos cops i per a recordar el que el servidor ha dit que no (docs/30).
void key_of(uint8_t z, uint32_t x, uint32_t y, char* out, size_t cap) {
  snprintf(out, cap, "%u/%u@%u", static_cast<unsigned>(x), static_cast<unsigned>(y), static_cast<unsigned>(z));
}

bool is_refused(uint8_t z, uint32_t x, uint32_t y) {
  if (g_failed == nullptr) return false;
  char key[kFailedCap];
  key_of(z, x, y, key, sizeof(key));
  for (uint16_t i = 0; i < g_queue_state->failed_count; ++i) {
    if (strcmp(g_failed + static_cast<size_t>(i) * kFailedCap, key) == 0) return true;
  }
  return false;
}

// **Un «no» que no canviarà**: the server refused the tile or the card refused the file, and asking again in this run would be the
// same answer. The oldest goes when the list is full, so a page that wanders the world does not fill the memory with names (docs/70).
void note_refused(uint8_t z, uint32_t x, uint32_t y) {
  if (g_failed == nullptr) return;
  if (g_queue_state->failed_count >= kFailedMost) {
    memmove(g_failed, g_failed + kFailedCap, static_cast<size_t>(kFailedMost - 1) * kFailedCap);
    --g_queue_state->failed_count;
  }
  char key[kFailedCap];
  key_of(z, x, y, key, sizeof(key));
  snprintf(g_failed + static_cast<size_t>(g_queue_state->failed_count) * kFailedCap, kFailedCap, "%s", key);
  ++g_queue_state->failed_count;
}

// **On és un tros en l'espiral**: la corona que l'envolta i la distància dins d'ella —el mig primer, el seu costat després i la
// cantonada de la mateixa corona al final—, amb un tros d'un altre zoom al darrere de tot i un de la vista d'abans al darrere dels
// d'ara però davant dels d'un altre zoom (docs/30).
double rank_of(const Pending& one, const Aim& aim) {
  const double dx = static_cast<double>(one.x) + 0.5 - aim.cx;
  const double dy = static_cast<double>(one.y) + 0.5 - aim.cy;
  const double ring = fmax(fabs(dx), fabs(dy));
  const double zoom_now = (one.z == aim.zoom) ? 0.0 : 1e9;
  const double view_now = (one.view == g_queue_state->generation) ? 0.0 : 1e6;
  return zoom_now + view_now + ring * 1000.0 + dx * dx + dy * dy;
}

void queue_put(uint8_t z, uint32_t x, uint32_t y) {
  if (g_queue == nullptr || g_queue_state == nullptr) return;
  if (is_refused(z, x, y)) return;
  Pending one;
  one.x = x;
  one.y = y;
  one.z = z;
  one.view = g_queue_state->generation;
  for (uint16_t i = 0; i < g_queue_state->count; ++i) {
    if (g_queue[i].x == x && g_queue[i].y == y && g_queue[i].z == z) {
      g_queue[i].view = one.view;
      return;
    }
  }
  Aim aim;
  aim.zoom = g_queue_state->zoom;
  project(g_queue_state->lat, g_queue_state->lon, g_queue_state->zoom, aim.cx, aim.cy);
  if (g_queue_state->count >= kQueueMost) {
    // **La cua plena treu el pitjor si el nou és millor** (l'amo: *«si la cua està plena es treuen les menys prioritàries»*).
    uint16_t worst = 0;
    double worst_rank = rank_of(g_queue[0], aim);
    for (uint16_t i = 1; i < g_queue_state->count; ++i) {
      const double rank = rank_of(g_queue[i], aim);
      if (rank > worst_rank) {
        worst = i;
        worst_rank = rank;
      }
    }
    if (rank_of(one, aim) >= worst_rank) return;
    g_queue[worst] = g_queue[g_queue_state->count - 1];
    --g_queue_state->count;
  }
  g_queue[g_queue_state->count] = one;
  ++g_queue_state->count;
}

// **El tros que toca ara**: the best of the queue, which is the one the finger is about to show. -1 when there is nothing to do.
int16_t the_best(const Aim& aim) {
  int16_t best = -1;
  double best_rank = 0;
  for (uint16_t i = 0; i < g_queue_state->count; ++i) {
    const double rank = rank_of(g_queue[i], aim);
    if (best < 0 || rank < best_rank) {
      best = static_cast<int16_t>(i);
      best_rank = rank;
    }
  }
  return best;
}

// **El rectangle de trossos que el vidre pinta**, amb el que el dibuix ha trobat a faltar: el que la cua ha de deure és el que el
// vidre demana i no el que una aritmètica diria (docs/30, docs/70).
void seed_the_view(int16_t slot) {
  if (!g_miss_there || g_miss_slot != static_cast<uint8_t>(slot)) return;
  for (uint16_t i = 0; i < g_miss_count; ++i) queue_put(g_miss[i].z, g_miss[i].x, g_miss[i].y);
}

// **La corona del look-ahead**: the tiles around the view, once per view and only when the view itself is served, que és el que fa
// que un dit curt trobe el mapa ja fet i el *short-range look-ahead* que la política del servei deixa (docs/40).
void seed_the_ring(int16_t slot, const View& view) {
  const ui::Canvas* canvas = ui::at(slot);
  if (canvas == nullptr || canvas->width == 0 || canvas->height == 0) return;
  if (g_queue_state->ring_generation == g_queue_state->generation) return;
  g_queue_state->ring_generation = g_queue_state->generation;
  const double wide = static_cast<double>(canvas->width) / kTileSide;
  const double tall = static_cast<double>(canvas->height) / kTileSide;
  double cx = 0;
  double cy = 0;
  project(view.lat, view.lon, view.zoom, cx, cy);
  const int32_t side = static_cast<int32_t>(1ul << view.zoom);
  const int32_t vx0 = static_cast<int32_t>(floor(cx - wide / 2.0));
  const int32_t vx1 = static_cast<int32_t>(floor(cx + wide / 2.0));
  const int32_t vy0 = static_cast<int32_t>(floor(cy - tall / 2.0));
  const int32_t vy1 = static_cast<int32_t>(floor(cy + tall / 2.0));
  for (int32_t ty = vy0 - kLookAhead; ty <= vy1 + kLookAhead; ++ty) {
    if (ty < 0 || ty >= side) continue;
    for (int32_t tx = vx0 - kLookAhead; tx <= vx1 + kLookAhead; ++tx) {
      if (tx >= vx0 && tx <= vx1 && ty >= vy0 && ty <= vy1) continue;
      int32_t col = tx % side;
      if (col < 0) col += side;
      queue_put(view.zoom, static_cast<uint32_t>(col), static_cast<uint32_t>(ty));
    }
  }
}

// **Si el tros que ha arribat és dins del que es veu** (12/12, l'amo: *«tinc la sensació que refresca massa, sobretot quan baixa
// tiles fora de la vista»*): the ring around the view and the tiles of a view that has gone are fetched and packed like any other,
// i el que hi ha al vidre no canvia ni un píxel quan arriben. Una pàgina que es repinta amb cada un d'ells paga un flaix de mig
// segon per una cosa que no es veu, o siga que el torn només diu que n'ha arribat un quan la vista el demanava (docs/30, docs/85).
bool in_the_view(const View& view, uint16_t w, uint16_t h, const Pending& one) {
  if (one.z != view.zoom || w == 0 || h == 0) return false;
  double cx = 0;
  double cy = 0;
  project(view.lat, view.lon, view.zoom, cx, cy);
  const double wide = static_cast<double>(w) / kTileSide;
  const double tall = static_cast<double>(h) / kTileSide;
  const double left = cx - wide / 2.0;
  const double top = cy - tall / 2.0;
  const double right = left + wide;
  const double bottom = top + tall;
  // **El tros pot estar a l'altra banda de l'antimeridià**: la columna es prova en les tres voltes que pot caure dins del que es
  // mira, que és el mateix que fa el dibuix amb `tx % side` (docs/30).
  const int32_t side = static_cast<int32_t>(1ul << view.zoom);
  int32_t col = static_cast<int32_t>(one.x) % side;
  if (col < 0) col += side;
  const double y0 = static_cast<double>(one.y);
  if (y0 + 1.0 <= top || y0 >= bottom) return false;
  for (int32_t turn = -1; turn <= 1; ++turn) {
    const double x0 = static_cast<double>(col + turn * side);
    if (x0 < right && x0 + 1.0 > left) return true;
  }
  return false;
}

// **Un tros que ha arribat, i si el vidre l'ha de pintar** (12/12): the tile of the ring and of a view that has gone is fetched in
// silence and the glass owes nothing for it, o sigui que el que compta és només el que es veu (docs/30, docs/85).
void note_the_tile(int16_t slot, const View& view, const Pending& one, Progress& out) {
  const ui::Canvas* canvas = ui::at(slot);
  if (canvas == nullptr) return;
  if (!in_the_view(view, canvas->width, canvas->height, one)) return;
  // **El tros es pinta quan arriba, i el vidre només deu la seua caixa** (1.1.64): the composition paints that tile and the layers
  // over it —the street, the drop and the mark—, o sigui que el dany que queda és el rectangle del tros i el d'aquelles capes, i els
  // onze trossos que ja hi eren no es toquen (docs/30, docs/50, docs/85).
  uint16_t have = 0;
  uint16_t needed = 0;
  if (!draw(slot, view, have, needed, true, one.x, one.y)) return;
  (void)have;
  (void)needed;
  out.arrived = true;
}


// **Els camins d'un tros** i les carpetes que hi porten: the card is the place and the app's ground is the door (docs/30, docs/70).
void tile_paths(const View& view, const Pending& one, const char* look, char* dir, size_t dir_cap, char* png,
                size_t png_cap, char* ics, size_t ics_cap) {
  char folder[64];
  tile_folder(view, folder, sizeof(folder));
  snprintf(dir, dir_cap, "%s/%s/%u/%u", folder, look, static_cast<unsigned>(one.z), static_cast<unsigned>(one.x));
  snprintf(png, png_cap, "%s/%u.png", dir, static_cast<unsigned>(one.y));
  snprintf(ics, ics_cap, "%s/%u.ics", dir, static_cast<unsigned>(one.y));
}

// One folder and the ones above it, made on the way, which is what `fs.mkdir` does for a page (docs/70).
void make_folders(const char* path) {
  hal::IStorage* storage = nullptr;
  char rel[128];
  if (!vfs::resolve(path, storage, rel, sizeof(rel)) || storage == nullptr) return;
  for (char* p = rel; *p != '\0'; ++p) {
    if (*p != '/') continue;
    *p = '\0';
    if (rel[0] != '\0') {
      hal::Stat there;
      if (!storage->stat(rel, there)) (void)storage->mkdir(rel);
    }
    *p = '/';
  }
  hal::Stat there;
  if (!storage->stat(rel, there)) (void)storage->mkdir(rel);
}

// **Un fitxer que el control ha escrit i ja no vol**: the PNG of a tile is the original of the format the glass reads, i el que s'ha
// de quedar a la targeta és el que es llegeix per pintar (docs/46, docs/70).
void take_the_file(const char* path) {
  hal::IStorage* storage = nullptr;
  char rel[128];
  if (vfs::resolve(path, storage, rel, sizeof(rel)) && storage != nullptr) (void)storage->remove(rel);
}

// **La resposta de la xarxa, escrita per la tasca de la ràdio i llegida pel torn de després**: the file is already on the card when
// this is called, o siga que una baixada no atura el dibuix de ningú (docs/30, docs/70).
void an_answer(bool ok, const char* code, uint32_t count) {
  (void)count;
  if (g_queue_state == nullptr) return;
  g_queue_state->answered = true;
  g_queue_state->status = static_cast<int16_t>(net::http_status());
  g_queue_state->ok = ok && g_queue_state->status == 200;
  snprintf(g_queue_state->code, sizeof(g_queue_state->code), "%s", (code != nullptr) ? code : "");
}

// **Arranca un tros**: the disk first —what is already on the card is not asked twice, which is the policy of the service and plain
// sense—, the room on the card, the folders, and then **one** page of the network (docs/40, docs/70). True vol dir que el tros ja
// era a la targeta: no s'ha demanat res i el mapa el pot pintar ara mateix, que és el que fa que una vista que es torna a mirar
// s'òmpliga en un segon en comptes de quedar-se amb forats (docs/30, docs/70).
bool start_one(const View& view, const Pending& one, const char* look) {
  char dir[96];
  char png[112];
  char ics[112];
  tile_paths(view, one, look, dir, sizeof(dir), png, sizeof(png), ics, sizeof(ics));
  const uint32_t now = now_ms();
  Queue& q = *g_queue_state;
  q.current = one;
  q.asked_ms = now;
  snprintf(q.png, sizeof(q.png), "%s", png);
  snprintf(q.ics, sizeof(q.ics), "%s", ics);
  // **El que ja és a la targeta no es demana mai més**: one stat and the tile is done, i així la corona del look-ahead no torna a
  // baixar el que ja hi és (docs/40, docs/70).
  hal::Stat there;
  if (vfs::stat(ics, there) && there.type == hal::NodeType::kFile) {
    say("");
    return true;
  }
  // **L'espai es pregunta cada cinc segons i no a cada torn**: passejar per un FAT costa més que dibuixar el tros que s'està decidint
  // si hi cap (docs/70).
  if (now - q.space_ms >= kSpaceMs || !q.space_known) {
    q.space_ms = now;
    uint64_t total = 0;
    if (vfs::space(dir, total, q.space_free)) q.space_known = true;
  }
  if (q.space_known && q.space_free < kFreeFloor) {
    char words[kSaidCap];
    snprintf(words, sizeof(words), "the disk is full: %u KB free, the tiles stop coming",
             static_cast<unsigned>(q.space_free / 1024u));
    say(words);
    return false;
  }
  make_folders(dir);
  take_the_file(png);
  const Layer* style = a_layer(look);
  q.gamma = style->gamma;
  char url[128];
  snprintf(url, sizeof(url), "%s", (style->url != nullptr) ? style->url : kKnownLayers[0].url);
  char address[192];
  snprintf(address, sizeof(address), url, static_cast<int>(one.z), static_cast<int>(one.x), static_cast<int>(one.y));
  // **El tros que es demana es diu**: la franja ho ensenya mentre arriba, que és el que fa que una baixada llarga no semble morta.
  char words[kSaidCap];
  snprintf(words, sizeof(words), "getting %u/%u", static_cast<unsigned>(one.x), static_cast<unsigned>(one.y));
  say(words);
  // **El waiter és el d'aquesta cua i no el de ningú més**: the answer of a page belongs to whoever asked, and this one goes back to
  // the queue in the turn of the radio (docs/30).
  net::set_done(an_answer);
  const luabind::NetRefuse started = net::http_download(address, png, kDownloadMs);
  if (started != luabind::NetRefuse::kOk) {
    // **Un «més tard» no és un «no»**: the radio is busy, the tile comes back in a moment; the one that never will be asked again is
    // the one the card refused (docs/30).
    if (started == luabind::NetRefuse::kBusy) {
      q.wait_ms = now + kBusyMs;
      say("the radio is busy: the tile comes back in a moment");
      queue_put(one.z, one.x, one.y);
    } else if (started == luabind::NetRefuse::kNoRadio) {
      q.wait_ms = now + kWaitMs;
      say("the Wi-Fi key of the panel is off: the map is the one on the disk");
      queue_put(one.z, one.x, one.y);
    } else {
      note_refused(one.z, one.x, one.y);
      snprintf(words, sizeof(words), "tile %u/%u: %s", static_cast<unsigned>(one.x), static_cast<unsigned>(one.y),
               (started == luabind::NetRefuse::kTooBig) ? "the address does not fit" : "this board cannot ask for it");
      say(words);
    }
    return false;
  }
  q.asking = true;
  return false;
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
  // **I la cua, amb el que el servidor ha dit que no i el que la franja diu** (12/12): the queue, the refused tiles and the words
  // are the same scarce thing and go in the same block (docs/30, docs/75).
  const size_t queue = static_cast<size_t>(kQueueMost) * sizeof(Pending);
  const size_t state = sizeof(Queue);
  const size_t refused = static_cast<size_t>(kFailedMost) * kFailedCap;
  const size_t said = kSaidCap;
  const size_t wanted = tiles + slots + miss + rows + queue + state + refused + said;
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
  uint8_t* after = block + tiles + slots + miss + rows;
  g_queue = reinterpret_cast<Pending*>(after);
  g_queue_state = reinterpret_cast<Queue*>(after + queue);
  g_failed = reinterpret_cast<char*>(after + queue + state);
  g_said = g_failed + refused;
  memset(g_queue_state, 0, sizeof(Queue));
  g_said[0] = '\0';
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
  // **El que s'està demanant també marxa**: a page that has changed what it looks at does not want the tiles of the view before
  // (docs/30, docs/40).
  queue_forget();
  if (g_slots == nullptr) return;
  for (uint8_t i = 0; i < kSlots; ++i) {
    g_slots[i].path[0] = '\0';
    g_slots[i].used = 0;
  }
  g_taken = 0;
  g_tick = 0;
}

// ------------------------------------------------------------------ el dibuix

bool draw(int16_t slot, const View& view, uint16_t& have, uint16_t& needed, bool one_tile, uint32_t one_x,
          uint32_t one_y) {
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
  // **El paper no es renta quan el que canvia és un tros** (1.1.64, l'amo: *«continuo veient redibuixats estranys al control UI
  // Map»*): a whole clear is a whole map owed, i el que ha canviat és una caixa. Amb `only` el canvas es queda el que ja tenia, es
  // torna a pintar el tros que ha arribat i les capes de sobre —que és el que fa que la línia del carrer no quede a punts—, i el que
  // el vidre deu és només la seua caixa (docs/30, docs/50, docs/85).
  if (!one_tile) ui::canvas_clear(slot, 15, nullptr);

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
      const bool paint = !one_tile || (static_cast<uint32_t>(col) == one_x && static_cast<uint32_t>(ty) == one_y);
      if (bits != nullptr &&
          (paint ? ui::canvas_bitmap(slot, static_cast<int16_t>(px), static_cast<int16_t>(py), kTileSide, kTileSide, bits,
                                     kTileStride, nullptr, false)
                 : true)) {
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
        if (rw > 0 && rh > 0 && paint) {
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
  // **El crèdit el diu la capa**: each style of tiles is somebody's drawing with its own licence, o sigui que el text ve de l'app
  // i el del mapa corrent és el que queda quan no en diu cap (docs/30, docs/40).
  const char* made_by = (view.credit_text != nullptr && view.credit_text[0] != '\0')
                           ? view.credit_text
                           : a_layer(view.look)->credit;
  if (view.credit) paint_credit(slot, room, made_by);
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


// ------------------------------------------------------------------ el torn de la cua

bool pump(int16_t slot, const View& view, Progress& out) {
  out = Progress();
  if (!cache_ready() || g_queue == nullptr || g_queue_state == nullptr) return false;
  const ui::Canvas* canvas = ui::at(slot);
  if (canvas == nullptr || !canvas->in_use || canvas->width == 0 || canvas->height == 0) return false;
  Queue& q = *g_queue_state;
  const char* look = (view.look != nullptr && view.look[0] != '\0') ? view.look : "ink";
  Aim aim;
  aim.zoom = view.zoom;
  project(view.lat, view.lon, view.zoom, aim.cx, aim.cy);
  const uint32_t now = now_ms();

  // **Una vista que ha canviat deixa de demanar el que ja no es mira** (docs/40): a les capes, al zoom o a un moviment de més d'una
  // pantalla, la cua es buida i torna a començar pel mig d'ara — el que queda d'una vista que ha marxat no es baixa mai.
  bool another = !q.watched;
  // **La capa es compara pel que la cua té desat**: a name longer than the copy is the same layer while its head is, i no pas una capa
  // nova a cada torn, que buidaria la cua cada vegada (docs/30).
  if (!another && (q.zoom != view.zoom || strncmp(q.look, look, sizeof(q.look) - 1) != 0)) another = true;
  if (!another) {
    double was_x = 0;
    double was_y = 0;
    project(q.lat, q.lon, view.zoom, was_x, was_y);
    const double wide = static_cast<double>(canvas->width) / kTileSide;
    const double tall = static_cast<double>(canvas->height) / kTileSide;
    another = (fabs(aim.cx - was_x) > wide) || (fabs(aim.cy - was_y) > tall);
  }
  if (another) {
    q.count = 0;
    q.ring_generation = 0;
    ++q.generation;
    q.watched = true;
    q.lat = view.lat;
    q.lon = view.lon;
    q.zoom = view.zoom;
    snprintf(q.look, sizeof(q.look), "%s", look);
  }

  // **La resposta del torn d'abans**: the page of the radio arrives with the file already on the card, i el que queda és convertir-lo
  // al format del vidre, dir-ho, i tornar a la cua el que s'ha de tornar (docs/30, docs/46, docs/70).
  if (q.answered) {
    q.answered = false;
    q.asking = false;
    char words[kSaidCap];
    bool later = false;
    if (q.ok) {
      // **El sistema el converteix i la pàgina no el toca** (`pack_the_picture`, 1.0.10): la foto surt de la targeta com el dibuix que
      // el vidre ja pren, i el PNG se'n va, perquè el que s'ha de quedar al disc és el que es llegeix per pintar (docs/46, docs/70).
      char note[96];
      const char* why = nullptr;
      const bool packed = thumb::pack_the_picture(q.png, static_cast<int32_t>(kTileSide), q.ics, q.gamma, note,
                                                  sizeof(note), why);
      take_the_file(q.png);
      if (packed) {
        // **I només conta si el tros era de la vista** (12/12): the ones of the ring and of a view that has gone are fetched in
        // silence, i una pàgina que es repinta amb ells gasta el panell en una cosa que no es veu. **I la seua caixa és el que el
        // vidre deu**: el dibuix es compon sencer i el que es pinta és el tros que ha canviat (docs/30, docs/85).
        note_the_tile(slot, view, q.current, out);
        say("");
      } else {
        note_refused(q.current.z, q.current.x, q.current.y);
        snprintf(words, sizeof(words), "tile %u/%u did not convert: %s", static_cast<unsigned>(q.current.x),
                 static_cast<unsigned>(q.current.y), (why != nullptr) ? why : "the picture is not one");
        say(words);
      }
    } else if (q.status == 403 || q.status == 429) {
      // **El servidor que diu «prou» es creu**: whoever uses the tiles of the OpenStreetMap has a deal, and the one that breaks it
      // leaves everybody without a map (docs/40).
      q.wait_ms = now + kWaitMs;
      snprintf(words, sizeof(words), "the tile server said %d: waiting before asking again", static_cast<int>(q.status));
      say(words);
      later = true;
      take_the_file(q.png);
    } else if (q.status != 0) {
      note_refused(q.current.z, q.current.x, q.current.y);
      snprintf(words, sizeof(words), "tile %u/%u: the server said %d", static_cast<unsigned>(q.current.x),
               static_cast<unsigned>(q.current.y), static_cast<int>(q.status));
      say(words);
      take_the_file(q.png);
    } else {
      // **Un «més tard» no és un «no»** (docs/30): the radio can come up while the page is open, a busy radio is busy for a moment
      // and a full card can be emptied — none of the three is a tile that will never arrive.
      const char* code = q.code;
      take_the_file(q.png);
      if (strcmp(code, "E_BUSY") == 0) {
        q.wait_ms = now + kBusyMs;
        say("the radio is busy: the tile comes back in a moment");
        later = true;
      } else if (strcmp(code, "E_NOSPC") == 0) {
        q.wait_ms = now + kWaitMs;
        say("there is no room for the tile: the disk is full");
        later = true;
      } else if (strcmp(code, "E_NORADIO") == 0) {
        q.wait_ms = now + kWaitMs;
        say("the Wi-Fi key of the panel is off: the map is the one on the disk");
        later = true;
      } else if (strcmp(code, "E_NONET") == 0 || strcmp(code, "E_TIMEOUT") == 0 || strcmp(code, "E_TLS") == 0) {
        q.wait_ms = now + kWaitMs;
        snprintf(words, sizeof(words), "no network (%s): the map is the one on the disk", code);
        say(words);
        later = true;
      } else {
        note_refused(q.current.z, q.current.x, q.current.y);
        snprintf(words, sizeof(words), "tile %u/%u: %s", static_cast<unsigned>(q.current.x),
                 static_cast<unsigned>(q.current.y), (code[0] != '\0') ? code : "the page did not come");
        say(words);
      }
    }
    if (later) queue_put(q.current.z, q.current.x, q.current.y);
  }

  // **El que el dibuix ha trobat a faltar**, i la corona quan la vista ja està servida (docs/30, docs/40): això es fa **abans** de
  // mirar la ràdio, perquè uns trossos que s'esperen es diguen a la franja encara que la xarxa estiga ocupada o el tros de torn no isca.
  seed_the_view(slot);
  if (g_miss_there && g_miss_slot == static_cast<uint8_t>(slot) && g_miss_count == 0) seed_the_ring(slot, view);
  out.pending = q.count;
  out.x = q.current.x;
  out.y = q.current.y;
  out.z = q.current.z;
  out.said = (g_said[0] != '\0') ? g_said : nullptr;
  if (q.asking) {
    if (now - q.asked_ms > kDownloadMs + 2000) {
      // **El que no ha contestat torna a la cua**: una resposta que no arriba —la pàgina s'ha tancat i la ràdio ha deixat anar la
      // feina— no pot deixar la cua parada per sempre (docs/30, docs/70).
      q.asking = false;
      queue_put(q.current.z, q.current.x, q.current.y);
    } else {
      return true;
    }
  }
  // **Una connexió a la vegada**: the radio of this board carries one page, i el mapa espera el seu torn com tothom (docs/30, docs/40).
  if (net::busy()) return true;
  if (now < q.wait_ms) return true;
  const int16_t best = the_best(aim);
  if (best >= 0) {
    const Pending one = g_queue[best];
    g_queue[best] = g_queue[q.count - 1];
    --q.count;
    out.pending = q.count;
    const bool already = start_one(view, one, look);
    // **Un tros que ja és a la targeta ha arribat**: no hi ha hagut cap descàrrega i el mapa el pot pintar ara, que és el que fa que
    // una vista mirada abans s'òmpliga sense forats i sense esperar la xarxa (docs/30, docs/70).
    if (already) note_the_tile(slot, view, one, out);
    out.x = one.x;
    out.y = one.y;
    out.z = one.z;
    out.said = (g_said[0] != '\0') ? g_said : nullptr;
    return true;
  }
  // **El que ja és a la targeta s'endú a la memòria de poc a poc**: a tile every half second, which is a read of the card in a moment
  // nobody is waiting and what makes a pan a copy of the PSRAM instead of twelve reads (docs/30, docs/75).
  if (now - q.warm_ms >= kWarmMs) {
    q.warm_ms = now;
    out.warmed = warm(slot, view);
  }
  return true;
}

uint8_t layers(Layer* out, uint8_t capacity) {
  if (out == nullptr) return kKnownCount;
  uint8_t count = 0;
  for (uint8_t i = 0; i < kKnownCount && count < capacity; ++i) out[count++] = kKnownLayers[i];
  return count;
}

bool layer(const char* name, Layer& out) {
  if (name == nullptr || name[0] == '\0') return false;
  for (uint8_t i = 0; i < kKnownCount; ++i) {
    if (strcmp(kKnownLayers[i].name, name) == 0) {
      out = kKnownLayers[i];
      return true;
    }
  }
  return false;
}

// **El dibuix sencer**: what a page asks for with `map:draw()`, que és el que ha de fer quan la vista canvia o quan es mou allò que
// es pinta a sobre del mapa (docs/30).
bool draw_all(int16_t slot, const View& view, uint16_t& have, uint16_t& needed) {
  return draw(slot, view, have, needed, false, 0, 0);
}

void queue_forget() {
  if (g_queue_state == nullptr) return;
  g_queue_state->count = 0;
  g_queue_state->failed_count = 0;
  g_queue_state->ring_generation = 0;
  g_queue_state->wait_ms = 0;
  g_queue_state->watched = false;
  // **El tros que era a l'aire ja no és de ningú**: the answer of the radio that arrives later finds a queue that has moved on, and the
  // next pump starts its own request (docs/30, docs/70).
  g_queue_state->asking = false;
  ++g_queue_state->generation;
  if (g_said != nullptr) g_said[0] = '\0';
}

}  // namespace mapview
}  // namespace kernel

#endif  // LUNOK_GLASS
