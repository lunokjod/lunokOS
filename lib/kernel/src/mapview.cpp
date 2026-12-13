// **The map, a control of the system** (1.1.30). This is the part that draws: the tiles of the card, the street that
// a search has found, the drop, the destination, the person, the scale, the corner boxes, the search capsule and the credit
// —the same drawing the page did from Lua, pixel by pixel, and now in a single C++ call (docs/30, docs/40, docs/90)—.
//
// **The cache belongs to the system and not to a page**: thirty decoded tiles in the memory that is not the heap, shared by all
// the maps of all the apps, and the card is only read for what is not there (the owner: *«ALL the MapUI controls share the
// SD cache»*) (docs/70, docs/75).
#include "board/identity.h"

// **This part lives beside the glass and not everywhere** (1.1.30): the drawing is a canvas, and a board with no page has no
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
// **The world of a map goes no further than eighty-five degrees**: the Mercator projection has no poles, and what is left stays
// at the edge (docs/40).
const double kMostLat = 85.05112878;

// ---- the shape of what belongs to the control and not to the map ----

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

// **Where the corner boxes, the capsule and the list are**: they are computed from the size of the control, which is what changes with the
// board and with the keyboard band (docs/30).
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
  // **The cache and the layers are two more boxes, on the corner of the map that has nothing** (1.1.31): the gear at the bottom left
  // —the place the hand finds without looking— and the layers on the right, under the «minus», which is where a person looks for what changes the
  // drawing. They belong to the control so that the page does not measure their frames again (the owner: *«a button with a gear that leads to
  // a new view… and another with the layers button… a textual context menu with the list of available layers»*) (docs/30).
  const int32_t tall = static_cast<int32_t>(room_h);
  out.gear = Box{kMargin, (tall > 0 ? tall : 0) - kMargin - kBoxSide, kBoxSide, kBoxSide};
  out.layers = Box{out.minus.x, out.minus.y + kBoxSide + 8, kBoxSide, kBoxSide};
  return out;
}

// ---- the cache of the tiles ----

struct Slot {
  char path[80] = {0};
  uint32_t used = 0;
};

// **A tile the view asks for and the queue still owes** (12/12): the zoom, the tile and the view in which it was queued, which is what
// says whether it is still of now or of a view that has gone (docs/30).
// **No default values**: these two live in the block and are never built with a constructor —the whole `Queue` is cleared with a
// `memset` and every `Pending` gets its four fields where it is made—, and a type with member initialisers is not an aggregate in
// `gnu++11` and cannot be cleared with `memset` (`-Wclass-memaccess`, measured in the emulator build) (docs/75).
struct Pending {
  uint32_t x;
  uint32_t y;
  uint32_t view;
  uint8_t z;
};

// **The ceiling of the queue**: the view of this glass is twelve tiles and its ring thirty, so sixty-four is the view,
// the crown and what remains of a view that has left; anything more is memory for nothing (docs/30, docs/75).
const uint16_t kQueueMost = 64;
const uint8_t kFailedMost = 24;   // what the server said no to, and which is not asked again in this power-on
const uint8_t kFailedCap = 16;    // "x/y@z" and that is it, which is what fits in a tile name
const uint16_t kSaidCap = 160;    // what the strip says
// **One ring and no more** (12/12, the owner: *«better take it down to 1 band»*): it is the *short-range look-ahead* that the service policy
// allows, and the number does not go up on its own (docs/40).
const uint8_t kLookAhead = 1;
const uint32_t kDownloadMs = 12000;
const uint32_t kWaitMs = 30000;   // the server that says «enough» is believed
const uint32_t kBusyMs = 3000;
const uint32_t kSpaceMs = 5000;   // free space is asked every five seconds and not on every turn: walking a FAT is expensive
const uint64_t kFreeFloor = 512u * 1024u;
const uint32_t kWarmMs = 500;

// **The server layers** (11/12, the owner: *«I asked you to put the server layers in»*): three styles **that need no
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

// **The layer of a name**: the server's style when the name is one of them, and otherwise the ordinary map —a name the control does not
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

// **What the queue remembers between turns**: the view it saw the last time —to know whether the person has moved enough to
// throw away what was there—, the wait the server asked for, the space the disk reported a moment ago, the tile it has in flight
// and the answer that arrived. It lives in the block and not in `.bss`, like the tiles (docs/30, docs/75).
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
  Pending current;   // the tile in flight, or the last one spoken about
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

// **The books of the cache live with the tiles and not in `.bss`** (1.1.33): the DRAM of the Paper is full to sixteen bytes
// (docs/75) and the map of this control is the biggest thing the interpreter and the page brought in one go —the thirty
// `Slot`s, the list of what is missing and the two rows of pixels of a street are five kilobytes of the scarcest memory of
// the board—, so they are in the same PSRAM block as the tiles, requested once together with the rest (docs/75, docs/85).
uint8_t* g_block = nullptr;
uint8_t* g_cache = nullptr;  // the tiles, at the head of the block
Slot* g_slots = nullptr;
Miss* g_miss = nullptr;
int32_t* g_px = nullptr;
int32_t* g_py = nullptr;
Pending* g_queue = nullptr;   // the tiles the view owes, in the block
Queue* g_queue_state = nullptr;
char* g_failed = nullptr;     // what the server said no to, in the block
char* g_said = nullptr;       // what the strip has to say, in the block
uint8_t g_taken = 0;
uint32_t g_tick = 0;
// **What the last draw found missing**, and which canvas it was from: the app asks right after drawing and does not
// two pages drawing at the same time (docs/30, docs/75).
uint8_t g_miss_slot = 0;
bool g_miss_there = false;
uint16_t g_miss_count = 0;

// **A free slot first and the oldest afterwards**: the first thirty tiles of a power-on evict none of the ones already
// there, and when the cache is full what leaves is what has not been painted for the longest (docs/30).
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

// **The tile of the card, decoded into the cache**: the file is the format header plus the pixels that the glass already takes
// (`ICS1`, eight bytes), so what is copied into the cache is what comes after it (docs/46, docs/70).
// **If the tile is already in the cache**, without reading it: it is the question of the outer strip, which does not want to pay a read to know it.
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
  // **What does not have the size of a tile is not a tile**: a download that stopped halfway is reported and not painted, and the page
  // erases it when it knows (docs/46, docs/70).
  if (info.size != static_cast<uint64_t>(kHeaderBytes) + kTileBytes) return nullptr;
  const int16_t at = a_free_slot();
  if (at < 0) return nullptr;
  uint8_t* room = g_cache + static_cast<uint32_t>(at) * kTileBytes;
  // The header is read and thrown away: what remains in the cache is the pixels and nothing more.
  uint8_t header[kHeaderBytes];
  size_t got = 0;
  if (!vfs::read_file(path, reinterpret_cast<char*>(header), sizeof(header), got) || got != sizeof(header)) {
    return nullptr;
  }
  if (memcmp(header, "ICS1", 4) != 0) return nullptr;
  // **From top to bottom and all at once**: the file is the whole tile and the cache is that same tile (docs/70).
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

// ---- the shape of the drawing ----

// **A thick line, made of lines**: a canvas line is one pixel, and it is thickened with a disc of offsets (docs/30).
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

// **A round corner and not a tube**: a rectangle and the four discs of its corners, which is what a radius is (docs/92).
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

// **The box of a button**: paper, black border and the sign in the middle —on a map of greys a black box is confused with a
// building and a grey one with a road— (docs/30, docs/90).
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

// **The graphical scale**: the sizes of a person —ten metres, a hundred, one kilometre— and the bar that says how many pixels they are
// of the side (docs/30).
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
  // **The scale moves up when the gear is at the bottom left** (1.1.31): the gear is the owner's button «at the bottom left» and
  // the scale was already there, so the drawing gives way and the number stays on top of the box (docs/30, docs/92).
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

// **The credit belongs to the licence and not to the page** (OpenStreetMap is ODbL and its tiles ask for the name of who made
// them): a box of paper in the corner of the drawing, which is where a person reads it (docs/40).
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

// ---- the drawing of what goes on top of the tiles ----

// **The street the search found**: with a halo of paper under it and the ink on top, and the tiles that are not seen are not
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

// **The drop of the map**: a disc, a triangle of rows and a ring of paper between them (docs/30, docs/92).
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

// **The dotted line and the circle of the destination**: what makes the map say where you are going and not only where you are (docs/30, docs/90).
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
    // **The line is dotted and not solid**: a real line would be confused with a street (docs/30, docs/90).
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

// **The person**: a black dot with a ring of paper, and a line that points to the destination or to where they are walking (docs/30).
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

// **The gear of the cache**: eight round teeth around a disc with the hole of paper in the middle. **`canvas_line` has no thickness** —the
// number passed to it is the level of the grey—, so the teeth are made with discs and not with radii: a one-pixel line at twenty
// pixels from the centre is not seen (docs/30, docs/92).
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

// **The layers**: three diamonds one on top of the other, the top one **filled** and the ones below only the border, which is the icon of a stack of maps
// that Font Awesome has (docs/30, docs/92). The fill is done by rows because a line has no thickness and a diamond three pixels wide
// drawn with lines would be a thread.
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
  // **The bottom one and the middle one, only the border**: a two-pixel diamond is the width of a line on this glass (docs/92).
  for (int32_t i = 2; i >= 1; --i) {
    const int32_t y = my - 10 + i * 10;
    a_rhombus(slot, mx, y, half_wide, half_tall, 0);
    a_rhombus(slot, mx, y, half_wide - 3, half_tall - 2, 15);
  }
  a_rhombus(slot, mx, my - 10, half_wide, half_tall, 0);
}

// **The corner boxes**: the larger zoom, the smaller one, the target that says whether the map goes with the person, the gear of the
// cache at the bottom left and the layers under the «minus» (docs/30).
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

// **The capsule of the search**: the magnifier and the box are a single shape —the ink around and the paper sunk two pixels— and
// a magnifier drawn on top of a map is not seen (docs/30, docs/92).
void paint_capsule(int16_t slot, const Box& box) {
  round_rect(slot, box, kCapsuleRadius, 0);
  const int32_t thick = 2;
  Box paper{box.x + thick, box.y + thick, box.w - 2 * thick, box.h - 2 * thick};
  round_rect(slot, paper, kCapsuleRadius - thick, 15);
}

// **The magnifier**: the double circle and the handle of three offset strokes, because a one-pixel line is not seen from afar (docs/90).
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

// **The paper of the list**: the answers are controls and a control does not paint the paper under it, and this list falls on
// a map that is a drawing (docs/30, docs/90).
void paint_found(int16_t slot, const Box& box) {
  if (box.h <= 0) return;
  ui::canvas_fill_rect(slot, static_cast<uint16_t>(box.x - 2), static_cast<uint16_t>(box.y - 2),
                       static_cast<uint16_t>(box.w + 4), static_cast<uint16_t>(box.h + 4), 15, nullptr);
  ui::canvas_frame(slot, static_cast<uint16_t>(box.x - 2), static_cast<uint16_t>(box.y - 2),
                   static_cast<uint16_t>(box.w + 4), static_cast<uint16_t>(box.h + 4), 0, nullptr);
}

// **The folder of the tiles**: the one the app names or the one of its floor, which is where an app can write what it downloads (docs/70).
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

// ------------------------------------------------------------------ the queue of the tiles
//
// **The queue belongs to the control and not to the page** (12/12, the owner: *«the control has to do this, not lua, lua only shows a map and the
// bottom bar. The rest is all the controlUI map (the data of the bottom bar comes from the control)»*). What the page does is
// say which view it looks at —once per turn— and read the numbers the band says; the order, the ceiling, the eviction of the worst, the
// look-ahead ring, the card, the network and the service policy live here, so that every map of every app is
// comporten igual (docs/30, docs/40, docs/70).

namespace {

// The view the queue looks at in this turn: the projected centre and the zoom, which is what orders the spiral.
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

// **The key of a tile**: what is compared so as not to queue it twice and to remember what the server said no to (docs/30).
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

// **A «no» that will not change**: the server refused the tile or the card refused the file, and asking again in this run would be the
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

// **Where a tile is in the spiral**: the ring that surrounds it and the distance inside it —the middle first, then its side and the
// corner of the same ring at the end—, with a tile of another zoom at the very back and one of the previous view behind the
// current ones but in front of those of another zoom (docs/30).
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
    // **A full queue evicts the worst if the new one is better** (the owner: *«if the queue is full the least priority ones are taken out»*).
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

// **The tile that is due now**: the best of the queue, which is the one the finger is about to show. -1 when there is nothing to do.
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

// **The rectangle of tiles the glass paints**, with what the draw found missing: what the queue has to owe is what the
// glass asks for and not what an arithmetic would say (docs/30, docs/70).
void seed_the_view(int16_t slot) {
  if (!g_miss_there || g_miss_slot != static_cast<uint8_t>(slot)) return;
  for (uint16_t i = 0; i < g_miss_count; ++i) queue_put(g_miss[i].z, g_miss[i].x, g_miss[i].y);
}

// **The look-ahead ring**: the tiles around the view, once per view and only when the view itself is served, which is what makes
// a short drag find the map already done and the *short-range look-ahead* that the service policy leaves (docs/40).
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

// **If the tile that has arrived is inside what is seen** (12/12, the owner: *«I have the feeling that it refreshes too much, especially when it goes down
// tiles outside the view»*): the ring around the view and the tiles of a view that has gone are fetched and packed like any other,
// and what is on the glass does not change a single pixel when they arrive. A page that repaints with every one of them pays a half
// second flash for something that is not seen, so the turn only says that one has arrived when the view was asking for it (docs/30, docs/85).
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
  // **The tile can be on the other side of the antimeridian**: the column is tried in the three wraps that can fall inside what is
  // looked at, which is the same as the draw does with `tx % side` (docs/30).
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

// **A tile that has arrived, and whether the glass has to paint it** (12/12): the tile of the ring and of a view that has gone is fetched in
// silence and the glass owes nothing for it, so what counts is only what is seen (docs/30, docs/85).
void note_the_tile(int16_t slot, const View& view, const Pending& one, Progress& out) {
  const ui::Canvas* canvas = ui::at(slot);
  if (canvas == nullptr) return;
  if (!in_the_view(view, canvas->width, canvas->height, one)) return;
  // **The tile is painted when it arrives, and the glass only owes its box** (1.1.64): the composition paints that tile and the layers
  // over it —the street, the drop and the mark—, so the damage left is the rectangle of the tile and that of those layers, and the
  // eleven tiles that were already there are not touched (docs/30, docs/50, docs/85).
  uint16_t have = 0;
  uint16_t needed = 0;
  if (!draw(slot, view, have, needed, true, one.x, one.y)) return;
  (void)have;
  (void)needed;
  out.arrived = true;
}


// **The paths of a tile** and the folders that lead there: the card is the place and the app's ground is the door (docs/30, docs/70).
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

// **A file the control has written and no longer wants**: the PNG of a tile is the original of the format the glass reads, and what has
// to stay on the card is what is read to paint (docs/46, docs/70).
void take_the_file(const char* path) {
  hal::IStorage* storage = nullptr;
  char rel[128];
  if (vfs::resolve(path, storage, rel, sizeof(rel)) && storage != nullptr) (void)storage->remove(rel);
}

// **The answer of the network, written by the radio task and read by the following turn**: the file is already on the card when
// this is called, so a download does not stop anybody's drawing (docs/30, docs/70).
void an_answer(bool ok, const char* code, uint32_t count) {
  (void)count;
  if (g_queue_state == nullptr) return;
  g_queue_state->answered = true;
  g_queue_state->status = static_cast<int16_t>(net::http_status());
  g_queue_state->ok = ok && g_queue_state->status == 200;
  snprintf(g_queue_state->code, sizeof(g_queue_state->code), "%s", (code != nullptr) ? code : "");
}

// **Starts a tile**: the disk first —what is already on the card is not asked twice, which is the policy of the service and plain
// without—, the room on the card, the folders, and then **one** page of the network (docs/40, docs/70). True means the tile is already
// on the card: nothing has been requested and the map can paint it right now, which is what makes a view that is looked at again
// fill up in a second instead of staying with holes (docs/30, docs/70).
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
  // **What is already on the card is never asked for again**: one stat and the tile is done, and so the look-ahead ring does not
  // download again what is already there (docs/40, docs/70).
  hal::Stat there;
  if (vfs::stat(ics, there) && there.type == hal::NodeType::kFile) {
    say("");
    return true;
  }
  // **Free space is asked every five seconds and not on every turn**: walking a FAT costs more than drawing the tile being decided
  // if it fits (docs/70).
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
  // **The tile that is requested is announced**: the band shows it while it arrives, which is what keeps a long download from looking dead.
  char words[kSaidCap];
  snprintf(words, sizeof(words), "getting %u/%u", static_cast<unsigned>(one.x), static_cast<unsigned>(one.y));
  say(words);
  // **The waiter is this queue's and nobody else's**: the answer of a page belongs to whoever asked, and this one goes back to
  // the queue in the turn of the radio (docs/30).
  net::set_done(an_answer);
  const luabind::NetRefuse started = net::http_download(address, png, kDownloadMs);
  if (started != luabind::NetRefuse::kOk) {
    // **A «later» is not a «no»**: the radio is busy, the tile comes back in a moment; the one that never will be asked again is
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

// ------------------------------------------------------------------ the world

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

// ------------------------------------------------------------------ the cache

bool cache_ready() {
  if (g_block != nullptr) return true;
  // **One block and not five**: the tiles, their thirty books, the list of what is missing and the two rows of pixels of a
  // street, all asked in one go and counted as a single thing (docs/75).
  const size_t tiles = static_cast<size_t>(kSlots) * kTileBytes;
  const size_t slots = static_cast<size_t>(kSlots) * sizeof(Slot);
  const size_t miss = static_cast<size_t>(kMostMissing) * sizeof(Miss);
  const size_t rows = 2u * static_cast<size_t>(kMostWay) * sizeof(int32_t);
  // **And the queue, with what the server said no to and what the band says** (12/12): the queue, the refused tiles and the words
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
  // **This first time happens inside the draw that asks for the first tile**, so what is written there cannot touch
  // anything the draw has already counted: the list of what is missing and its mark belong to `draw` and not here (1.1.33, and the
  // tile case found it: `missing()` returned zero with eight holes on the glass).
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
  // **What is being requested also leaves**: a page that has changed what it looks at does not want the tiles of the view before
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

// ------------------------------------------------------------------ the drawing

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
  // **The paper is not washed when what changes is a tile** (1.1.64, the owner: *«I keep seeing strange redraws on the control UI
  // Map»*): a whole clear is a whole map owed, and what has changed is one box. With `only` the canvas keeps what it already had, the
  // tile that has arrived is painted again together with the layers over it —which is what keeps the street line from staying dotted—, and what
  // the glass owes is only its box (docs/30, docs/50, docs/85).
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
      // **The tile goes where the arithmetic says and nowhere else** (1.1.41): the tile was snapped to an even pixel because a picture that
      // lands on one is copied a row at a time (`image_row`, docs/30, docs/75) — but this tile does not go that way (it goes through
      // `canvas_bitmap`, which is pixel by pixel), and what caused the slip was **rounding towards zero**: `-101 % 2` is `-1` and
      // `155 % 2` is `1`, so the tile on the left moved one pixel to the right and the one on the right one to the left, and two
      // neighbours overlapped by two pixels. On the glass it showed as what the owner said: *«the map comes out with cuts, as if badly aligned»* —
      // a notch at every seam and the letter of a street written twice (docs/30, docs/90).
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
        // **A tile that is coming looks like a tile that is coming** and not like a hole: a light box and that is it (docs/30). **The tiles of the edge
        // start outside the canvas** (negative px), and a box that is squeezed at the edge is painted whole or not painted at all: what cannot
        // be done is to give the primitive a negative turned into a sixteen-bit number, which is a box on the other side of the
        // world (measured by the tile test, docs/90).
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
  // **The closest to the middle first**, which is the order they have to be downloaded in (docs/30).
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
  // **The layer gives the credit**: each style of tiles is somebody's drawing with its own licence, so the text comes from the app
  // and the one of the current map is what remains when none says anything (docs/30, docs/40).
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
  // **The finger pushes the paper**: dragging to the right shows what is on the left (docs/30).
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
  // **The outer strip, and the closest to the middle first**: the tile the finger is about to show is the one worth the read.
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
  // **The centre point stays in the centre**: the zoom is a magnifier over what the person is looking at (docs/30).
  lat = view.lat;
  lon = view.lon;
  (void)the_metres;
}


// ------------------------------------------------------------------ the turn of the queue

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

  // **A view that has changed stops asking for what is no longer looked at** (docs/40): on the layers, on the zoom or on a move of more than one
  // screen, the queue empties and starts again from the present middle — what remains of a view that has left is never downloaded.
  bool another = !q.watched;
  // **The layer is compared by what the queue has stored**: a name longer than the copy is the same layer while its head is, and not a layer
  // new on every turn, which would empty the queue every time (docs/30).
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

  // **The answer of the turn before**: the page of the radio arrives with the file already on the card, and what is left is to convert it
  // to the format of the glass, say it, and put back in the queue what has to be put back (docs/30, docs/46, docs/70).
  if (q.answered) {
    q.answered = false;
    q.asking = false;
    char words[kSaidCap];
    bool later = false;
    if (q.ok) {
      // **The system converts it and the page does not touch it** (`pack_the_picture`, 1.0.10): the picture leaves the card as the drawing that
      // the glass already takes, and the PNG goes away, because what has to stay on the disk is what is read to paint (docs/46, docs/70).
      char note[96];
      const char* why = nullptr;
      const bool packed = thumb::pack_the_picture(q.png, static_cast<int32_t>(kTileSide), q.ics, q.gamma, note,
                                                  sizeof(note), why);
      take_the_file(q.png);
      if (packed) {
        // **And it only counts if the tile belonged to the view** (12/12): the ones of the ring and of a view that has gone are fetched in
        // silence, and a page that repaints with them spends the panel on something that is not seen. **And its box is what the
        // glass owes**: the draw is composed whole and what is painted is the tile that has changed (docs/30, docs/85).
        note_the_tile(slot, view, q.current, out);
        say("");
      } else {
        note_refused(q.current.z, q.current.x, q.current.y);
        snprintf(words, sizeof(words), "tile %u/%u did not convert: %s", static_cast<unsigned>(q.current.x),
                 static_cast<unsigned>(q.current.y), (why != nullptr) ? why : "the picture is not one");
        say(words);
      }
    } else if (q.status == 403 || q.status == 429) {
      // **The server that says «enough» is believed**: whoever uses the tiles of the OpenStreetMap has a deal, and the one that breaks it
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
      // **A «later» is not a «no»** (docs/30): the radio can come up while the page is open, a busy radio is busy for a moment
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

  // **What the draw has found missing**, and the ring when the view is already served (docs/30, docs/40): this is done **before**
  // looking at the radio, so that tiles that are awaited are announced on the band even if the network is busy or the tile of the turn does not come out.
  seed_the_view(slot);
  if (g_miss_there && g_miss_slot == static_cast<uint8_t>(slot) && g_miss_count == 0) seed_the_ring(slot, view);
  out.pending = q.count;
  out.x = q.current.x;
  out.y = q.current.y;
  out.z = q.current.z;
  out.said = (g_said[0] != '\0') ? g_said : nullptr;
  if (q.asking) {
    if (now - q.asked_ms > kDownloadMs + 2000) {
      // **What has not answered goes back to the queue**: a response that does not arrive —the page has closed and the radio has let go of the
      // work— cannot leave the queue stopped forever (docs/30, docs/70).
      q.asking = false;
      queue_put(q.current.z, q.current.x, q.current.y);
    } else {
      return true;
    }
  }
  // **One connection at a time**: the radio of this board carries one page, and the map waits its turn like everybody else (docs/30, docs/40).
  if (net::busy()) return true;
  if (now < q.wait_ms) return true;
  const int16_t best = the_best(aim);
  if (best >= 0) {
    const Pending one = g_queue[best];
    g_queue[best] = g_queue[q.count - 1];
    --q.count;
    out.pending = q.count;
    const bool already = start_one(view, one, look);
    // **A tile that is already on the card has arrived**: there has been no download and the map can paint it now, which is what makes
    // a view looked at before fill up without holes and without waiting for the network (docs/30, docs/70).
    if (already) note_the_tile(slot, view, one, out);
    out.x = one.x;
    out.y = one.y;
    out.z = one.z;
    out.said = (g_said[0] != '\0') ? g_said : nullptr;
    return true;
  }
  // **What is already on the card is taken into memory little by little**: a tile every half second, which is a read of the card in a moment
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

// **The whole draw**: what a page asks for with `map:draw()`, which is what it has to do when the view changes or when what
// is painted over the map moves (docs/30).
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
  // **The tile that was in flight belongs to nobody any more**: the answer of the radio that arrives later finds a queue that has moved on, and the
  // next pump starts its own request (docs/30, docs/70).
  g_queue_state->asking = false;
  ++g_queue_state->generation;
  if (g_said != nullptr) g_said[0] = '\0';
}

}  // namespace mapview
}  // namespace kernel

#endif  // LUNOK_GLASS
