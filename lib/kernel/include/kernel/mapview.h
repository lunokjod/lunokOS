// **The map, a control of the system** (1.1.30, the owner: *«Turn the map into a UI control, and the Map app uses it. That way the
// redraw can be done in C++ faster»*). A page that draws tiles was drawing them from Lua: twelve tiles of
// thirty-two kilobytes, the overlays of the street, the drop, the person and the scale, and every one of those was a call
// through the bridge with a table walked before it —and a drag paid all of it for each frame of a finger—. Here the same
// drawing is one call of C++ and the pixels never leave the kernel (docs/30, docs/40, docs/90).
//
// **The tiles are stored decoded in memory that is not the heap** and the cache is **of the system and not of a page**:
// every map of every app reads the same thirty slots, so a map that was looked at once is a map that opens at once, and the
// card is read only for what is not there (the owner: *«ALL the MapUI controls share the SD cache»*) (docs/70, docs/75).
//
// **The queue of the tiles is the control's and not the page's** (12/12, the owner: *«this has to be done by the control, not lua, lua only shows
// a map and the bottom bar. The rest is the whole map controlUI (the data of the bottom bar is obtained from the control)»*): the queue,
// the spiral priority, the ring of look-ahead, the disk and the network —with the policy of the service in one place: a name in the
// agent, one request at a time, the disk first and a «later» that is not a «no»— are all here, and a page says its view and reads
// the numbers it prints (docs/40, docs/70).
#ifndef LUNOK_KERNEL_MAPVIEW_H
#define LUNOK_KERNEL_MAPVIEW_H

#include <stdint.h>

// **The map's types are the bridge's** (1.1.30): the kernel is the one that implements the operations the interpreter asks
// for, so the view a page hands in is the one the drawing reads —one struct and no copy between the two layers— (docs/30).
#include "luabind/luabind.h"

namespace kernel {
namespace mapview {

// **The tile is the server's** (256 by 256, four bits per pixel) and the zoom is that of the world of maps: twenty-one levels at
// most, and this page's has sixteen between what can be read and what the server gives (docs/40).
const uint16_t kTileSide = 256;
const uint16_t kTileStride = 128;                        // half a byte per pixel, that is 128 bytes per row
const uint32_t kTilePixels = kTileStride * kTileSide;    // 32 768
const uint32_t kTileBytes = kTilePixels;                 // the whole tile, which is half a byte per pixel
const uint32_t kHeaderBytes = 8;                         // `ICS1` and the two words of the size
const uint8_t kMinZoom = 3;
const uint8_t kMaxZoom = 18;

// **Thirty holes**: the twelve of the glass and the strip that surrounds them (docs/30).
const uint8_t kSlots = 30;
// **The tiles missing from a view**: twelve and the edge, and the number is only the list's ceiling (docs/75).
const uint8_t kMostMissing = luabind::kMapMostMissing;
// **The points of a street's line**: a real street tile has twelve and a border many more (docs/40).
const uint16_t kMostWay = 256;

// **What a page says about its map** and what the finger finds in it are the types of the bridge (see `luabind.h`).
using Point = luabind::UIMapPoint;
using View = luabind::UIMapView;
using Miss = luabind::UIMapMiss;

// ------------------------------------------------------------------ the world

void project(double lat, double lon, uint8_t zoom, double& x, double& y);
void unproject(double x, double y, uint8_t zoom, double& lat, double& lon);
double metres_per_pixel(double lat, uint8_t zoom);

// ------------------------------------------------------------------ the tiles' hideout

// **The memory of the tiles, asked once and for all the maps**: false means that the board has none and that the map
// has to be read from the card on every paint, which is slower and is still a map (docs/30, docs/75).
bool cache_ready();
// The tiles that are there and the holes that remain, for the log line and for the tests.
uint8_t cache_tiles();
// **The cache is thrown away whole**: an app that has changed the layer or that has erased the card wants to read it again (docs/30).
void cache_forget();

// ------------------------------------------------------------------ the drawing and the finger

// **The whole map in one call.** It returns how many tiles of the view could be painted and how many were needed, and leaves the list
// of the missing ones for `missing` (docs/30).
// **`one_tile` is the tile that has changed**: the canvas keeps what it had, only that tile and the layers over it are painted, and the
// damage that the page owes is that tile's box —so a tile that arrives does not repaint the eleven that were already there (docs/30, docs/50).
bool draw(int16_t slot, const View& view, uint16_t& have, uint16_t& needed, bool one_tile, uint32_t one_x, uint32_t one_y);
// **The whole map, which is what a page asks for with `map:draw()`**: the view has changed or there is something new on top of the
// tiles, and then what the glass owes is the map and not a tile (docs/30).
bool draw_all(int16_t slot, const View& view, uint16_t& have, uint16_t& needed);
// The tiles that the last draw of this canvas has found missing, the one closest to the middle first (docs/30, docs/70).
uint16_t missing(int16_t slot, Miss* out, uint16_t capacity);

// **The finger**: what it has touched and, when it is the map, the place of the world that is under it (docs/30). The number is a
// `luabind::UIMapTap`.
uint8_t tap(int16_t slot, const View& view, int16_t x, int16_t y, double& lat, double& lon);
// **The map moved by the finger**: the middle goes to the opposite side, which is what makes the paper follow the finger (docs/30).
void pan(int16_t slot, const View& view, int16_t dx, int16_t dy, double& lat, double& lon);
// **The zoom over what is looked at**: the middle stays in the middle and the number goes up or down (docs/30).
void zoom(int16_t slot, const View& view, int8_t steps, double& lat, double& lon, uint8_t& zoom_out);
// **A tile of the strip that surrounds the view, in memory before the finger gets there** (1.1.30): the card is the slow thing, and
// reading one tile in a moment nobody is waiting for is what makes a drag a copy of the cache and not twelve reads of the disk.
// One tile a call, and true when it loaded one (docs/30, docs/70, docs/75).
bool warm(int16_t slot, const View& view);

// ------------------------------------------------------------------ the queue of the tiles

// **What the queue has done in a turn**: the tiles that are missing, whether one has arrived, and what the strip has to say (docs/30, docs/40).
using Progress = luabind::UIMapProgress;
using Layer = luabind::UIMapLayer;

// **A turn of the queue and the whole job of the map** (12/12): what the view finds missing, the look-ahead crown when the view
// is already served, **one tile from the network at most** and, when there is nothing to download, one read of the card into memory. The
// page calls it once per turn and reads `out` for the strip; the rest of the path —the order, the ceiling, the eviction of the worst, the
// «later» that is not a «no», the server's back-off and the floor of space— is from here (docs/30, docs/40, docs/70).
bool pump(int16_t slot, const View& view, Progress& out);

// **The server's layers**: how many the control knows and which one is the one of a name. A layer the control does not know is a folder that
// somebody has left on the card, and the page reads it with the tone and the credit of the current layer (docs/30, docs/40).
uint8_t layers(Layer* out, uint8_t capacity);
bool layer(const char* name, Layer& out);

// **The queue is emptied**: a page that has changed layer or zoom does not want what was there (docs/30).
void queue_forget();

}  // namespace mapview
}  // namespace kernel

#endif  // LUNOK_KERNEL_MAPVIEW_H
