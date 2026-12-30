// The canvas of the app, the damage it leaves on it and the copy that puts it on the glass
// (docs/30): see `ui.h` for what the separation is for.
//
// **The sections of this file, in order**:
//   - the canvases and what they owe: the state, attach, compose and present;
//   - the primitives: pixel, box, frame, bevel, line, circle, disc and text;
//   - where a control's pixels go, and drawing into a canvas that is not the root;
//   - the interpreter's side: every `ui.*` call;
//   - the controls: progress, slider, a row of a list, panel, tabs, list, text box, box of several
//     lines, month, sparkline and pie, dialog, menu, grid, band of notifications, selector and menu bar;
//   - the keyboard, the face of its keys and the three icons that are not letters;
//   - the faces a text can be drawn with.
// The `// ----` banners are the same index in place (docs/10, docs/90).
#include "kernel/log.h"
#include "kernel/power.h"
#include "kernel/meter.h"
#include "kernel/ui.h"

#include <stdio.h>
#include <string.h>

#include "img/img.h"

#include "kernel/apps.h"
#include "kernel/bar.h"
#include "kernel/canvas_export.h"
#include "kernel/calendar.h"
#include "kernel/display.h"
#include "kernel/font.h"
#include "kernel/fs_ops.h"
#include "kernel/hand.h"
#include "kernel/mapview.h"
#include "kernel/serial.h"
#include "kernel/session.h"
#include "kernel/shell.h"
#include "kernel/splash.h"
#include "kernel/touch.h"
#include "kernel/vfs.h"
#include "kernel/view3d.h"
#include "toggle_mark_art.h"
#include "luabind/luabind.h"
#include "pal/pal.h"

#include <new>  // placement new: the table of canvases is raw memory from the extra memory
#include "ttf/ttf.h"

// **Nothing of this file exists on a board without a glass** (0.179.9): this is the page of an app —the canvases
// and the controls, the damage they leave and the moment it goes to the glass— and a board with no screen can
// never run a line of it. The question is asked of the board and not of a name in this file: `LUNOK_GLASS` is one
// line of its `board/identity.h`, and it is what decides which translation units exist at all. The five boards of the
// project without a panel —the two ATOMs, the bare ESP32, the T-Koala and the TimerCamera— carry neither this code
// nor the libraries it pulls (docs/50, docs/75).
#include "board/identity.h"

#if LUNOK_GLASS

namespace kernel {
namespace ui {

// **The two admin doors that erase** (0.189.157): the definitions live with the rest of the admin calls, at the bottom of the file, and the table is installed near the top, so the two are said here first (docs/30, docs/40).
bool uninstall_a_page(const char* id, luabind::AdminGone& out);
bool forget_the_cache_of_a_page(const char* id, luabind::AdminGone& out);
bool space_of_an_app(const char* id, const char* ground, luabind::AdminSpace& out);
bool install_an_app(const char* id, char* why, size_t cap);

namespace {

// **The canvases the system holds**, slot 0 is the view of the app and the rest are the controls an app makes
// inside it. **The table is the extra memory's and the memory is the ceiling**, and it is the ceiling **without paying for the empty
// slots** (0.193.0, the owner: *«ControlsUI ? I don't want a limit, let everything be dynamic»*). Until 0.192.99 it asked for half a megabyte in one go at the
// first paint and never gave it back —2 849 slots of 184 bytes for a page that makes two hundred and fifty-six, which is 1 in every
// 11—, and now it is born with `kFirstSlots` and doubles when a page fills it, and comes back down when the page goes away. The number of slots is
// asked with `canvas_count()` and is not written here (docs/75, docs/90).
//
// **Why two hundred and fifty-six and not sixty-four**: that is the biggest page measured so far —the home, 256 controls—, that is to
// say a current page does not pay a single `resize`, and from there on everything is memory. Below that, every start of an app would do two or three
// size changes at the first paint, which is exactly the latency this system does not want to pay for anything (docs/75).
const uint16_t kFirstSlots = 256;
// **The real ceiling is memory**, and the only number left is the one of the slot: an `int16_t` does not count beyond 32 767, and 32 767
// slots of 184 bytes are six megabytes of PSRAM (docs/75, docs/90).
const uint16_t kSlotsMost = 32767;
// **The floor when the first table does not fit**: a board with almost no extra memory gets fewer slots instead of no display, and the
// halving stops here, at a page of thirty-one controls (docs/75).
const uint16_t kMinSlots = 32;
Canvas* g_canvases = nullptr;
uint16_t g_canvas_count = 0;

// **Whether the strip of the system owes its place** (0.183.0): a picture of a moment washes the whole panel, the bar with it,
// and the page that comes back is what puts it there again (`present_for_lua`). It is up here because the present of a page and
// the splash of a moment are two ends of the file and this is the one word between them (docs/30, docs/50).
bool g_splash_took_the_strip = false;

// **The table of canvases, from the extra memory** and cut to what it will take: the block asked for is halved
// until the allocator says yes, so a board with little extra memory gets fewer slots instead of no display, and a
// board without extra memory at all still gets `kMinSlots` from the heap (docs/75).
bool boot_table() {
  // **Who asks, for the books of memory**: the mark names the module and the app in front, and `mem blocks` is what reads it
  // (0.190.0, docs/75).
  pal::MemoryTag who_asks(pal::kMemoryUi, shell::app_id());
  if (g_canvases != nullptr) return true;
  size_t count = kFirstSlots;
  while (count >= kMinSlots) {
    void* block = pal::extra_memory().allocate(count * sizeof(Canvas), true);
    if (block != nullptr) {
      Canvas* table = static_cast<Canvas*>(block);
      for (size_t i = 0; i < count; ++i) new (&table[i]) Canvas();
      g_canvases = table;
      g_canvas_count = static_cast<uint16_t>(count);
      // **The number is said once in the log**, because it is the board's memory talking and not a constant of the
      // code: it is the answer to "how many controls does this page hold" (0.102.0, docs/75).
      log_printf(pal::kLogInfo, "UI", "the table of canvases: %u slots of %u bytes",
                 static_cast<unsigned>(g_canvas_count), static_cast<unsigned>(sizeof(Canvas)));
      return true;
    }
    count /= 2;
  }
  return false;
}


bool g_attached = false;
// **Whether the app in front has the whole glass** (0.136.0): the view is then the panel and the bar of the system is
// away. It is the system's state and not a wish of the app's —an app that ends leaves it false— (docs/30, docs/46 D1).
bool g_full_screen = false;
// **The screen locked by an admin app** (0.189.99): the strip of the system is away because the app asked
// for it **and the ways back are closed**: the three taps of the system do nothing and `full_screen(false)` is refused. It
// lives with the glass and not with the app —`give_back_the_glass` clears it, which is the hand that runs when an app ends
// or dies— because a board left without a bar and without an app is a board nobody can use (docs/30, docs/50).
bool g_screen_locked = false;
// **And whether the three taps close the app in front** (0.189.101): the gesture is the system's way out of any page, and an app of an
// administrator can ask for it —the lock screen counts the taps that open it, and the system was taking the third one and
// closing the app before the page could say anything—. It lives with the glass, like the lock, and it comes back with it
// (docs/30, docs/46 D1, docs/50).
bool g_three_taps_close = true;
// **And whether the closing pinch is the system's** (1.1.28): the map zooms with a pinch and it never saw one, because the system
// keeps it for itself first (docs/30, docs/50).
bool g_pinch_close = true;
// **Whose the whole glass is** (0.192.30, the owner: *«The system panels do not unfold, neither the top one nor the bottom one»*): the
// whole glass is an app's and it goes with that app. The name of the app that asked is kept here, and a turn that finds the glass
// taken while another page is in front gives it back —the bar, the two strips and the two cards hang from that view, and a board
// left with the glass taken is a board whose panels are dead and whose bar is old ink— (docs/30, docs/46 D1, docs/50).
char g_glass_owner[24] = {0};
// **And a bar that could not come back is owed**: `make_view(false)` can say no for want of memory —the page of the app that asked
// is still whole in the bank—, and the board that stays without a bar has no way to it. It is asked again on the next turn, when
// the app that asked is gone and its block is free (docs/50, docs/75).
bool g_the_bar_is_owed = false;
// **Whether the canvas still holds the band of the keyboard**: it is a picture drawn into the page, so it is there
// until something wipes it —the app's `clear`, a rectangle or a pixel over it, a new canvas— and a letter typed does
// not. The flag is the band's, and `clear` asks it through this door (docs/50, docs/90).
void keyboard_page_cleared();
// The number the next canvas takes, so an object of an app that points at a slot that was given back
// never matches the one that took its place (docs/90).
uint16_t g_generation = 0;

// The faces an app loaded are given back when the app ends; the table is at the bottom of this file, with
// the rest of the font work (docs/30).
void release_faces();
// **The band of the keyboard is painted into the page** (docs/90), so whatever paints over it leaves a hole where it
// was: this says whether a rectangle the app drew touches the band, and the band is drawn again at the next present.
void the_band_may_be_gone(uint16_t x, uint16_t y, uint16_t w, uint16_t h);
// The face a handle means, which is the font of the system when the handle is -1 or was given back.
const font::Face& face_of(int8_t handle);

// **The face the whole glass is drawn with** (0.96.0): the bold face of the disk —the same subset the paper project
// settled on— at `/fonts`, which is the alias of the disk's `res/fonts` and the only copy the board carries. A board
// without it keeps the five by seven of the flash and says so once in the log (docs/30, docs/70).
// **The system face carries the Latin-1 set** (0.192.83, the owner: *«and the accents?»*): `dejavusans-bold.ttf` is the same family
// cut to printable ASCII and its map answers **zero** for the codes 0xE0 to 0xFC —checked reading the `cmap` of the sixteen
// files on the disk—, that is to say an accented letter an app wrote was a hole in the glass, in the text box, in
// the training and in the line of the band. `dejavusans-bold-latin1.ttf` is **the same family and the same weight** with two hundred
// and one entries (twenty kilobytes instead of eight and a half) and it is on the disk of every board; if it is not there the one from before stays, and if there is
// none, the table of the flash (docs/30, docs/70).
const char kSystemFace[] = "/fonts/dejavusans-bold-latin1.ttf";
const char kSystemFaceBare[] = "/fonts/dejavusans-bold.ttf";
void load_system_face();

// **What the page has shown since it was last cleaned**: which of the sixteen levels were painted, and how
// many boxes of pixels were put down. It is what the system reads to choose the cleaner between two apps: a
// page of text does not need the cleaner a photograph needs, and a page that has taken many quick paints
// needs a full one even if it is only text (docs/50, docs/90).
uint16_t g_levels = 0;
uint16_t g_paints = 0;
// **And the passes of ink the glass has been asked for since the page was last washed whole** (0.179.5): a pass is what
// leaves a ghost on an e-ink panel, so this is the budget the quality of a present counts, and it goes back to nothing
// every time the page goes up whole (docs/50).
uint16_t g_updates = 0;

// **Who has asked for this paint** (0.190.142): the six doors that end at `paint_root` —the app's `present`, the whole page, the boxes over a
// picture, the wash between views, the attach, and the blink of the caret— all look the same in the log, and a person counting paints to find out
// why a lock screen costs five of them cannot tell the app's box from the system's wash. It is the door's name and it goes on every `paint` line
// of the turn (docs/30, docs/50).
const char* g_door = "turn";

// **The number of quick paints after which what is left is ghost**, which is what a panel shows after a few
// dozen partial updates: past this a page of text needs the full wash too, and the number is one constant to
// change after somebody counts it on the board (docs/50).
const uint16_t kManyPaints = 32;

void note_level(uint8_t level) {
  if (level > 15) return;
  g_levels = static_cast<uint16_t>(g_levels | (1u << level));
  ++g_paints;
}

Canvas& root() { return g_canvases[0]; }

// A slot is a control when it is in use, **with a buffer or without one**: a grid or a box is a control
// that paints nothing and still has a frame, children and a draw (docs/90).
bool live(int16_t slot) { return slot >= 0 && slot < g_canvas_count && g_canvases[slot].in_use; }

// The first canvas that holds this control: the nearest father —or the control itself— that has a buffer.
// It is where the pixels of a control without a view go (docs/90).
int16_t painting_holder(int16_t slot) {
  for (int16_t walk = slot; walk >= 0; walk = g_canvases[walk].parent) {
    if (g_canvases[walk].bits != nullptr) return walk;
  }
  return kNoSlot;
}

Canvas* find(int16_t slot) { return live(slot) ? &g_canvases[slot] : nullptr; }

// Two regions of the same quality this close become one paint: a frame drawn side by side, a line of
// text one letter at a time. Merging them costs a few pixels of ink and saves a whole update, and an
// update is what an e-ink panel is slow at (docs/50).
// **And the merge is only worth it when it does not paint the air between them** (0.177.4): the union of two rectangles
// that do not touch is a rectangle that also covers what nobody changed, and that is ink in the wrong place on a panel
// that flashes when it is written. Measured on the launcher: the cell the dial left and the cell it entered, one on the
// row above the other, came out as a single `500x246` —both rows of the grid— for two cells of `250x123` (docs/90).
const uint16_t kMergeGap = 2;
// The air a merge may add and still be worth one update less: a quarter of the smaller of the two, which keeps the small
// joins —a letter of a text, the two halves of a frame— and refuses the bands.
const int32_t kMergeWaste = 4;

uint8_t clamped(uint8_t level) { return (level > 15) ? 15 : level; }

// **The modes that clean the ghost** and the ones that pass over it without cleaning it (docs/50): the difference is what makes
// joining two regions with the mode of one of them correct —the clean one paints the final result of the quick one and more— or a mere saving.
bool cleans_glass(hal::UpdateMode mode) {
  return mode == hal::UpdateMode::kGc16 || mode == hal::UpdateMode::kGl16 || mode == hal::UpdateMode::kGlr16 ||
         mode == hal::UpdateMode::kGld16;
}

// **A `du` never covers the glass** (0.151.2, docs/50). The two-level waveform is a *partial* one, and this controller stops
// answering on the bus when it is asked for the whole page in it: from that moment every word it hands back is `ffff`, every
// paint is accepted by nobody, and the glass keeps the page it had for ever — that is the frozen board of the reader and of the
// splash, *«it paints nothing at all on the eink and then nobody can touch the screen until the reboot»* (measured on the board, 8/11,
// docs/92 §33). And it is ghosting as well: a page that big is a wash, and a wash is `gc16`. The threshold is generous on
// purpose —seven eighths of the glass— so a block of text that covers most of the view is still a `du` and the clock of the bar
// is still a `du`. It is a question about a size and not about a paint, because whoever wants to know it before painting —the joining of
// regions of the turn— has to be able to ask it without painting anything.
bool washed_by_size(hal::UpdateMode mode, int32_t w, int32_t h) {
  if (mode != hal::UpdateMode::kDu && mode != hal::UpdateMode::kDu4 && mode != hal::UpdateMode::kA2) return false;
  const hal::ISurface* surface = display::surface();
  if (surface == nullptr) return false;
  const uint32_t glass_area = static_cast<uint32_t>(surface->width()) * static_cast<uint32_t>(surface->height());
  return (glass_area != 0) && (static_cast<uint32_t>(w) * static_cast<uint32_t>(h) >= (glass_area / 8u) * 7u);
}

// A quality name from an app, or `du` when it named none. False only when the name is not one of the
// eight of this glass, which the caller is told instead of being rounded to another (docs/30).
bool mode_or_default(const char* name, hal::UpdateMode& out) {
  if (name == nullptr) {
    out = hal::UpdateMode::kDu;
    return true;
  }
  return display::mode_from_name(name, out);
}

// **Two boxes that do not touch are not one box** (0.179.57): the union of two rectangles that only share air is a
// rectangle that also covers what nobody changed, and on e-ink that air is ink moved for nothing. A page whose box of text
// takes a key and whose line under it changes is two boxes eight hundred rows apart, and merging them into their bounding
// box painted the whole page area between them —measured on the emulator, 13/11: `paint 6,54 534x602` for a letter and a
// caption—. What is joined here is what touches within `kMergeGap`, the same slack `damage_add` gives two pieces of one
// drawing (docs/30, docs/50).
bool boxes_touch(const Damage& a, const Damage& b) {
  const int32_t ax1 = static_cast<int32_t>(a.x) + a.w + kMergeGap;
  const int32_t ay1 = static_cast<int32_t>(a.y) + a.h + kMergeGap;
  const int32_t bx1 = static_cast<int32_t>(b.x) + b.w + kMergeGap;
  const int32_t by1 = static_cast<int32_t>(b.y) + b.h + kMergeGap;
  return static_cast<int32_t>(a.x) <= bx1 && static_cast<int32_t>(b.x) <= ax1 &&
         static_cast<int32_t>(a.y) <= by1 && static_cast<int32_t>(b.y) <= ay1;
}

// **The quality that reaches the glass when two pieces of damage become one**, which is defined with the rest of the map
// below and is asked here first (docs/50).
hal::UpdateMode stronger_mode(hal::UpdateMode kept, hal::UpdateMode other);

// **One region when the caller says so, and the groups that touch otherwise** (0.179.57): a page that owes the whole glass
// is one paint —the wash of `gc16` is one region and not forty— and a present of a page with two separate changes is two.
// **And the quality of the present is a floor and not a ceiling** (0.184.0): a region goes up with the quality the present
// asked for **or with the one a control asked for when it is stronger**. The text box that hides the cross of its button asks
// for one clean pass of itself —hiding ink on this panel is erasing it— and the present of the app, which knows nothing about
// that cross, downgraded it to `du` and left the cross as a ghost on the glass: a command a person sees and cannot
// press. It is the rule the full list of damage already followed when it becomes one region (docs/30, docs/50).
void merge_all(Canvas& canvas, hal::UpdateMode mode, bool one_region = false) {
  if (canvas.damage_count == 0) return;
  if (!one_region && canvas.damage_count > 1) {
    bool joined = true;
    while (joined) {
      joined = false;
      for (uint8_t i = 0; i < canvas.damage_count && !joined; ++i) {
        for (uint8_t j = static_cast<uint8_t>(i + 1); j < canvas.damage_count; ++j) {
          if (!boxes_touch(canvas.damage[i], canvas.damage[j])) continue;
          Damage& keep = canvas.damage[i];
          const Damage& gone = canvas.damage[j];
          const uint16_t x0 = (gone.x < keep.x) ? gone.x : keep.x;
          const uint16_t y0 = (gone.y < keep.y) ? gone.y : keep.y;
          const int32_t x1 = (static_cast<int32_t>(gone.x) + gone.w > static_cast<int32_t>(keep.x) + keep.w)
                                 ? static_cast<int32_t>(gone.x) + gone.w
                                 : static_cast<int32_t>(keep.x) + keep.w;
          const int32_t y1 = (static_cast<int32_t>(gone.y) + gone.h > static_cast<int32_t>(keep.y) + keep.h)
                                 ? static_cast<int32_t>(gone.y) + gone.h
                                 : static_cast<int32_t>(keep.y) + keep.h;
          keep.x = x0;
          keep.y = y0;
          keep.w = static_cast<uint16_t>(x1 - x0);
          keep.h = static_cast<uint16_t>(y1 - y0);
          keep.named = keep.named || gone.named;
          // The present's own quality is written over every region at the end of this function, so the mode carried here
          // only has to be one of the two.
          keep.mode = gone.mode;
          for (uint8_t k = j; k + 1 < canvas.damage_count; ++k) canvas.damage[k] = canvas.damage[k + 1];
          --canvas.damage_count;
          joined = true;
          break;
        }
      }
    }
    for (uint8_t i = 0; i < canvas.damage_count; ++i) canvas.damage[i].mode = stronger_mode(canvas.damage[i].mode, mode);
    return;
  }
  uint16_t x0 = canvas.damage[0].x;
  uint16_t y0 = canvas.damage[0].y;
  uint16_t x1 = static_cast<uint16_t>(canvas.damage[0].x + canvas.damage[0].w);
  uint16_t y1 = static_cast<uint16_t>(canvas.damage[0].y + canvas.damage[0].h);
  for (uint8_t i = 1; i < canvas.damage_count; ++i) {
    const Damage& region = canvas.damage[i];
    if (region.x < x0) x0 = region.x;
    if (region.y < y0) y0 = region.y;
    if (region.x + region.w > x1) x1 = static_cast<uint16_t>(region.x + region.w);
    if (region.y + region.h > y1) y1 = static_cast<uint16_t>(region.y + region.h);
  }
  canvas.damage[0].x = x0;
  canvas.damage[0].y = y0;
  canvas.damage[0].w = static_cast<uint16_t>(x1 - x0);
  canvas.damage[0].h = static_cast<uint16_t>(y1 - y0);
  canvas.damage[0].mode = stronger_mode(canvas.damage[0].mode, mode);
  canvas.damage_count = 1;
}

// **The quality that reaches the glass when two pieces become one** (0.177.4): the one that cannot look wrong of the two,
// because a region is painted once and the ink of the lesser quality would lose what the other asked for. The order is
// this panel's and not the order of the enum: `gc16` is the clean page, `gl16` its greys and `du` the fast bilevel
// (docs/50).
uint8_t quality_rank(hal::UpdateMode mode) {
  switch (mode) {
    case hal::UpdateMode::kGc16:
      return 4;
    case hal::UpdateMode::kGl16:
    case hal::UpdateMode::kGlr16:
    case hal::UpdateMode::kGld16:
      return 3;
    case hal::UpdateMode::kDu4:
    case hal::UpdateMode::kA2:
      return 2;
    case hal::UpdateMode::kDu:
      return 1;
    default:
      return 0;
  }
}

hal::UpdateMode stronger_mode(hal::UpdateMode kept, hal::UpdateMode other) {
  return (quality_rank(other) > quality_rank(kept)) ? other : kept;
}

// **One piece leaves the map and the ones after it take a step back** (0.177.4): the list is what the glass owes, and a
// piece that another one already covers is a piece that would be painted twice.
void drop_region(Canvas& canvas, uint8_t at) {
  for (uint8_t i = static_cast<uint8_t>(at + 1); i < canvas.damage_count; ++i) {
    canvas.damage[i - 1] = canvas.damage[i];
  }
  if (canvas.damage_count > 0) --canvas.damage_count;
}

// Records one region. Same quality and close by: one paint. The whole list full: one paint, because an app that draws more
// pieces than the list holds is an app that is redrawing a page and a page is one pass of ink —with the quality the page is
// given when the present comes, not one this line guesses— (0.179.5, docs/30, docs/50).
void damage_add(Canvas& canvas, uint16_t x, uint16_t y, uint16_t w, uint16_t h,
                hal::UpdateMode mode, bool named = false) {
  if (canvas.bits == nullptr || w == 0 || h == 0) return;
  if (x >= canvas.width || y >= canvas.height) return;
  if (x + w > canvas.width) w = static_cast<uint16_t>(canvas.width - x);
  if (y + h > canvas.height) h = static_cast<uint16_t>(canvas.height - y);
  // **The region is kept in whole nibbles.** Two pixels share a byte, so a region that starts at an odd
  // x carries its left neighbour: the copy is then byte for byte instead of pixel by pixel, and the
  // neighbour is the canvas' own pixel, which is the truth of the view anyway (docs/50).
  const uint16_t snap_first = static_cast<uint16_t>(x & ~1u);
  uint16_t snap_last = static_cast<uint16_t>((x + w + 1) & ~1u);
  if (snap_last > canvas.width) snap_last = canvas.width;
  x = snap_first;
  w = static_cast<uint16_t>(snap_last - snap_first);
  const uint16_t x1 = static_cast<uint16_t>(x + w);
  const uint16_t y1 = static_cast<uint16_t>(y + h);
  // **A piece the map already owes is not added again** (0.177.4): the same pixels twice are two updates of one
  // rectangle, and the map is the answer to "what does the glass owe". It is what a child's own ink asked for one quality
  // and the box of the control that holds it asked for another —the picture of a cell inside the cell— and the record of
  // both was a paint of the picture after the paint of the cell that already had it (docs/30, docs/90).
  for (uint8_t i = 0; i < canvas.damage_count; ++i) {
    Damage& region = canvas.damage[i];
    if (region.x <= x && region.y <= y && region.x + region.w >= x1 && region.y + region.h >= y1) {
      region.mode = stronger_mode(region.mode, mode);
      region.named = region.named || named;
      return;
    }
  }
  // **And a piece that covers others takes them out of the map** (0.177.4), with the quality of the strongest of them.
  for (uint8_t i = 0; i < canvas.damage_count;) {
    const Damage& region = canvas.damage[i];
    if (region.x >= x && region.y >= y && region.x + region.w <= x1 && region.y + region.h <= y1) {
      mode = stronger_mode(mode, region.mode);
      named = named || region.named;
      drop_region(canvas, i);
      continue;
    }
    ++i;
  }
  // **Two pieces of one quality this close are one paint, as long as it does not paint the air between them** (0.177.4):
  // an update is what an e-ink panel is slow at, and a merged band that covers what nobody changed is ink in the wrong
  // place. The waste of the union may be a quarter of the smaller piece —the two halves of a frame, the letters of a line
  // of text— and no more; a cell and the cell of the row below were `500x246` for `2 x 250x123`, half of it air.
  const int32_t area = static_cast<int32_t>(w) * static_cast<int32_t>(h);
  for (uint8_t i = 0; i < canvas.damage_count; ++i) {
    Damage& region = canvas.damage[i];
    if (region.mode != mode) continue;
    const bool near = (x <= region.x + region.w + kMergeGap) &&
                      (region.x <= x1 + kMergeGap) && (y <= region.y + region.h + kMergeGap) &&
                      (region.y <= y1 + kMergeGap);
    if (!near) continue;
    const uint16_t merged_x0 = (x < region.x) ? x : region.x;
    const uint16_t merged_y0 = (y < region.y) ? y : region.y;
    const uint16_t merged_x1 = (x1 > region.x + region.w) ? x1
                                                          : static_cast<uint16_t>(region.x + region.w);
    const uint16_t merged_y1 = (y1 > region.y + region.h) ? y1
                                                          : static_cast<uint16_t>(region.y + region.h);
    const int32_t union_area = static_cast<int32_t>(merged_x1 - merged_x0) *
                               static_cast<int32_t>(merged_y1 - merged_y0);
    const int32_t region_area = static_cast<int32_t>(region.w) * static_cast<int32_t>(region.h);
    const int32_t waste = union_area - area - region_area;
    const int32_t smaller = (area < region_area) ? area : region_area;
    if (waste > smaller / kMergeWaste) continue;
    // **And what the joined box now covers leaves the map** (0.179.11): a piece inside the box the two of them became would
    // be presented a second time, which is what this map exists to avoid. It is reachable across qualities —a piece of
    // `du` in the two pixels between two of `gl16` is not joined with them, and the union of the two swallows it— and the
    // quality of the joined box is the strongest of what it holds (docs/30, docs/90).
    hal::UpdateMode joined_mode = stronger_mode(region.mode, mode);
    bool joined_named = region.named || named;
    for (uint8_t other = 0; other < canvas.damage_count;) {
      if (other == i) {
        ++other;
        continue;
      }
      const Damage& piece = canvas.damage[other];
      const bool inside = piece.x >= merged_x0 && piece.y >= merged_y0 && piece.x + piece.w <= merged_x1 &&
                          piece.y + piece.h <= merged_y1;
      if (!inside) {
        ++other;
        continue;
      }
      joined_mode = stronger_mode(joined_mode, piece.mode);
      joined_named = joined_named || piece.named;
      drop_region(canvas, other);
      // The joined box is at `i`, and a piece taken from before it moves it down one.
      if (other < i) --i;
    }
    Damage& joined = canvas.damage[i];
    joined.x = merged_x0;
    joined.y = merged_y0;
    joined.w = static_cast<uint16_t>(merged_x1 - merged_x0);
    joined.h = static_cast<uint16_t>(merged_y1 - merged_y0);
    joined.mode = joined_mode;
    joined.named = joined_named;
    return;
  }
  if (canvas.damage_count == kMaxDamage) {
    // **The list is full and the page is one region** (0.179.5): the quality of that one region is the strongest of what it
    // holds —and whether one of them named it—, because a present with no quality of its own is the one that decides what a
    // page goes up with, and a page of nine boxes is a page and not a photograph (docs/30, docs/50).
    hal::UpdateMode all_mode = mode;
    bool all_named = named;
    for (uint8_t i = 0; i < canvas.damage_count; ++i) {
      all_mode = stronger_mode(all_mode, canvas.damage[i].mode);
      all_named = all_named || canvas.damage[i].named;
    }
    merge_all(canvas, all_mode, /*one_region=*/true);
    canvas.damage[0].named = all_named;
    // **A full list becomes one region that also covers this piece.** Assuming that the last piece falls
    // inside what was already pending was only true for a page drawn in one corner: an app that keeps
    // drawing somewhere else had the newest of its regions thrown away and left unpainted (found by the
    // native suite, 1/11: eight pieces at the top and one at the bottom came out as a region of 430 rows
    // instead of 510).
    Damage& all = canvas.damage[0];
    const uint16_t last_x1 = static_cast<uint16_t>(all.x + all.w);
    const uint16_t last_y1 = static_cast<uint16_t>(all.y + all.h);
    if (x < all.x) all.x = x;
    if (y < all.y) all.y = y;
    if (x1 > last_x1) {
      all.w = static_cast<uint16_t>(x1 - all.x);
    } else {
      all.w = static_cast<uint16_t>(last_x1 - all.x);
    }
    if (y1 > last_y1) {
      all.h = static_cast<uint16_t>(y1 - all.y);
    } else {
      all.h = static_cast<uint16_t>(last_y1 - all.y);
    }
    return;
  }
  Damage& region = canvas.damage[canvas.damage_count++];
  region.x = x;
  region.y = y;
  region.w = w;
  region.h = h;
  region.mode = mode;
  region.named = named;
}

// Takes a canvas out of the list of children of its father, if it has one and it is there.
void unlink_from_parent(int16_t slot) {
  const int16_t father = g_canvases[slot].parent;
  if (father < 0) return;
  Canvas& parent = g_canvases[father];
  if (parent.first_child == slot) {
    parent.first_child = g_canvases[slot].next_sibling;
  } else {
    for (int16_t walk = parent.first_child; walk != kNoSlot; walk = g_canvases[walk].next_sibling) {
      if (g_canvases[walk].next_sibling == slot) {
        g_canvases[walk].next_sibling = g_canvases[slot].next_sibling;
        break;
      }
    }
  }
  g_canvases[slot].next_sibling = kNoSlot;
  g_canvases[slot].parent = kNoSlot;
}

// **Asks for a control to go away, and does not free it yet.** The rectangle it occupies is owed to the
// first control that paints —so the hole is painted over on the next draw— and every child goes with it.
// The buffer is wiped and the slot given back at the end of the next present, when the page is already
// clean (docs/90).
// The fills and the paper are written further down with the drawing, and the hole a release leaves needs them here.
bool draw_fill_rect(Canvas& canvas, uint16_t x, uint16_t y, uint16_t w, uint16_t h, uint8_t level,
                    hal::UpdateMode mode, bool named = false);
void draw_round_fill(Canvas& canvas, int32_t x, int32_t y, int32_t w, int32_t h, int32_t radius, uint8_t level,
                     hal::UpdateMode mode, bool named = false);
extern uint8_t g_paper_level;


// **A control that painted over the page and goes away owes the page** (0.173.2): a card has no buffer of its own, so its
// ink went into the pixels of the canvas that holds it, and those pixels are the only place it exists —the buffer of the
// card is nobody's—. When it is released, the region must be painted again, and **the children that have a buffer are the
// ones that can paint it**: the page of a reader is a canvas, its buffer is whole, and the card never wrote in it. This
// asks every buffered control of the subtree that overlaps the hole to compose itself again, which is what the rule of
// `invalidate` does for a father without a buffer, here said in the coordinates of the painter (docs/30, docs/90).
// **And what the app painted with its own primitives is not here**: a primitive is not a control, so the system cannot draw
// it again —a page with an `on_draw` is asked for it by `request_release`, and a page without one is a page whose
// primitives are lost with the card, which is the sentence docs/30 has (0.173.2, 0.173.3).
void invalidate_covered(int16_t under, int32_t x, int32_t y, uint16_t w, uint16_t h, int32_t origin_x,
                        int32_t origin_y, hal::UpdateMode wash = hal::UpdateMode::kGl16) {
  for (int16_t index = g_canvases[under].first_child; index != kNoSlot; index = g_canvases[index].next_sibling) {
    if (!live(index) || g_canvases[index].pending_release) continue;
    Canvas& child = g_canvases[index];
    const int32_t at_x = origin_x + child.x;
    const int32_t at_y = origin_y + child.y;
    if (at_x + child.width > x && at_y + child.height > y && at_x < x + static_cast<int32_t>(w) &&
        at_y < y + static_cast<int32_t>(h)) {
      // **Every control, with a buffer or without one** (0.173.2): one with a buffer composes its whole box into the
      // page, and one without paints itself into the page when it is asked to draw —a label fills its own paper, a
      // button paints its frame—, which is what the page of `wipe` is made of. What is left is the app's own
      // primitives, and that is the sentence docs/30 has: a page painted with `ui.text` is painted again by the app.
      //
      // **And only the piece the hole really covers** (0.200.76): a control bigger than the card that went away was
      // owing its whole box in sixteen levels for a card that took a corner of it, and the view of the game —a
      // canvas of 524 x 668 under a card of 500 x 320— was painted whole for a hole that was not whole (docs/30,
      // docs/50).
      const int32_t ox0 = (at_x > x) ? at_x : x;
      const int32_t oy0 = (at_y > y) ? at_y : y;
      const int32_t ox1 = (at_x + child.width < x + static_cast<int32_t>(w)) ? at_x + child.width
                                                                            : x + static_cast<int32_t>(w);
      const int32_t oy1 = (at_y + child.height < y + static_cast<int32_t>(h)) ? at_y + child.height
                                                                             : y + static_cast<int32_t>(h);
      if (ox1 > ox0 && oy1 > oy0) {
        const uint16_t cx = static_cast<uint16_t>(ox0 - at_x);
        const uint16_t cy = static_cast<uint16_t>(oy0 - at_y);
        const uint16_t cw = static_cast<uint16_t>(ox1 - ox0);
        const uint16_t ch = static_cast<uint16_t>(oy1 - oy0);
        if (child.bits != nullptr) {
          // **The quality the cover was painted with** (0.200.76): a page that clears itself in `du` asked for `du`
          // and got sixteen levels out of its children, and the hole of a card keeps the wash it always had (docs/30,
          // docs/50).
          damage_add(child, cx, cy, cw, ch, wash);
          invalidate_rect(index, cx, cy, cw, ch);
        } else {
          // **A control without a buffer needs nothing more than being asked**: a label is opaque and fills its own
          // box, and a button paints the box, the face and the border, so their own draw is the clean (docs/92).
          invalidate(index);
        }
      }
      invalidate_covered(index, x, y, w, h, at_x, at_y, wash);
    }
  }
}

void request_release(int16_t slot, bool top) {
  if (!live(slot)) return;
  Canvas& control = g_canvases[slot];
  if (control.pending_release) return;
  control.pending_release = true;
  // **The children go with it, marked first** (0.173.2): what has to paint the hole is the page that stays, so the subtree
  // that is leaving is marked before the hole is filled —a child inside the hole that is going away is not a control that
  // owes a draw, and asking it would fill the list of damage with pieces of a hole that is already paper—. **The next one of
  // the list is read before the children are told**, because a child that goes away changes the list it is in.
  int16_t child = control.first_child;
  while (child != kNoSlot) {
    const int16_t next = g_canvases[child].next_sibling;
    request_release(child, false);
    child = next;
  }
  if (!top) return;
  // **Only the top of the subtree is owed to the painter.** A father that goes away is a rectangle that
  // has to be painted over once, and everything inside it goes with it: making each child say its own
  // rectangle would fill the list of eight with pieces of the same hole and end up in one `gc16` of the
  // whole union, which is the opposite of cheap (docs/90).
  {
    const int16_t painter = painting_holder(control.parent);
    if (painter >= 0) {
      int32_t offset_x = 0;
      int32_t offset_y = 0;
      for (int16_t walk = slot; walk != painter && walk >= 0; walk = g_canvases[walk].parent) {
        offset_x += g_canvases[walk].x;
        offset_y += g_canvases[walk].y;
      }
      // **The hole is paper before it is anything else** (0.173.2): the card painted its ink into the page's own pixels, so
      // the only way to take it away is to paint the paper over it —nobody keeps a copy of what was underneath, and the
      // system's answer to «what was there» is the app's controls, which paint themselves when they are asked—. Filled here,
      // cut at the painter's box, and added to its damage in `gl16`: a wash, because a `du` over a frame of ink keeps its
      // ghost (docs/30, docs/50).
      const int32_t page_w = static_cast<int32_t>(g_canvases[painter].width);
      const int32_t page_h = static_cast<int32_t>(g_canvases[painter].height);
      const int32_t hole_w = (offset_x + static_cast<int32_t>(control.width) <= page_w)
                                 ? static_cast<int32_t>(control.width)
                                 : (page_w - offset_x);
      const int32_t hole_h = (offset_y + static_cast<int32_t>(control.height) <= page_h)
                                 ? static_cast<int32_t>(control.height)
                                 : (page_h - offset_y);
      if (hole_w > 0 && hole_h > 0) {
        // **A page that paints itself is asked to paint the hole, and the system does not guess** (0.173.3): an app whose view
        // has an `on_draw` is called with its draw cut at this box —the same `begin_draw`/`end_draw` a control gets— and what
        // it paints there is the page as it wants it, primitives included. That is the exact answer and it costs the hole.
        // A page without one cannot paint itself, and then the hole is paper: the paper of the page and the controls that
        // were inside it, which is the 0.173.2 rule kept for the apps that do not want a draw of their own (docs/30, docs/90).
        if (!g_canvases[painter].paints_itself) {
          // **The shape the control drew with** (0.173.2): a card is a rounded box of radius twelve —cut at a third of its
          // shorter side, which is the arithmetic of `dialog_draw`— and its corners are the page's, so a plain rectangle would
          // erase four pieces of the page that the card never touched. Anything else is a square and gets a square.
          int32_t radius = 0;
          if (control.card) {
            radius = ((hole_w < hole_h) ? hole_w : hole_h) / 3;
            if (radius > 12) radius = 12;
          }
          // **And the hole names its quality** (0.192.39): the hole is a wash asked for by the system at the moment a
          // card goes away, and the present that pays it is the one of the touch —`a2`—, which writes its own quality over
          // every region that named nothing. What was left on the emulator was the grey of the menu with the page under it
          // sanded at `a2`: the hole was right in the buffer and wrong on the glass (docs/30, docs/50).
          draw_round_fill(g_canvases[painter], offset_x, offset_y, hole_w, hole_h, radius, g_paper_level,
                          hal::UpdateMode::kGl16, /*named=*/true);
        }
        // **And what was under it comes back**: the controls that were inside the hole paint themselves again in the same
        // turn, with a buffer of their own or without one (0.173.2, docs/30).
        invalidate_covered(painter, offset_x, offset_y, static_cast<uint16_t>(hole_w), static_cast<uint16_t>(hole_h), 0, 0);
      }
      invalidate_rect(painter, static_cast<uint16_t>(offset_x), static_cast<uint16_t>(offset_y),
                      control.width, control.height);
    }
  }
}

// Gives one canvas back, and everything that was inside it: a child whose parent is gone could never be
// composed and would keep its buffer for nothing (docs/90). **The buffer is wiped white first**, so that
// nothing of this control can be composed out of a block somebody else is about to get.
void release_slot(int16_t slot) {
  if (!live(slot)) return;
  // **The next of the list is read before the child is released**, because releasing a child changes the list it
  // came from (docs/90).
  int16_t child = g_canvases[slot].first_child;
  while (child != kNoSlot) {
    const int16_t next = g_canvases[child].next_sibling;
    release_slot(child);
    child = next;
  }
  unlink_from_parent(slot);
  if (g_canvases[slot].bits != nullptr) {
    memset(g_canvases[slot].bits, 0xFF, g_canvases[slot].bytes);
    {
      meter::Scope scope(meter::kExtraRelease);
      pal::extra_memory().release(g_canvases[slot].bits);
    }
  }
  g_canvases[slot] = Canvas{};
}

// A canvas becomes the **last** child of another one: the layers are the order of the list, and the last
// one added is the one in front (docs/90).
bool attach_to(int16_t slot, int16_t parent) {
  if (!live(slot) || slot == 0 || !live(parent) || slot == parent) return false;
  // A control cannot end up inside itself: the walk would never end.
  for (int16_t walk = parent; walk != kNoSlot; walk = g_canvases[walk].parent) {
    if (walk == slot) return false;
  }
  unlink_from_parent(slot);
  Canvas& father = g_canvases[parent];
  // **The last one added is the one in front**: the list is walked to its end and the new child goes there, and
  // there is no number of children that cannot be reached (docs/90).
  g_canvases[slot].next_sibling = kNoSlot;
  if (father.first_child == kNoSlot) {
    father.first_child = slot;
  } else {
    int16_t last = father.first_child;
    while (g_canvases[last].next_sibling != kNoSlot) last = g_canvases[last].next_sibling;
    g_canvases[last].next_sibling = slot;
  }
  g_canvases[slot].parent = parent;
  return true;
}

// The view of the app: a fresh, white canvas at the place the system gives it, and **no canvases inside
// it**, because the app that had them is gone (docs/30, docs/90).
bool make_root(uint16_t width, uint16_t height) {
  pal::MemoryTag who_asks(pal::kMemoryUi, shell::app_id());
  // An odd width would leave a byte holding the last pixel of one line and the first of the next,
  // which no present can copy in one go: a canvas is a whole number of bytes wide (docs/50).
  width = static_cast<uint16_t>(width & ~1u);
  if (width == 0 || height == 0) return false;
  const uint16_t stride = static_cast<uint16_t>(width / 2);
  const uint32_t bytes = static_cast<uint32_t>(stride) * height;
  // The canvas goes to the extra memory (the PSRAM on the Paper): 251 640 B is not something the
  // internal heap of this chip can hold next to the interpreter (docs/75).
  //
  // **The new view is taken before the old one is given back**: if there is no memory for it, the system
  // keeps the view it has and the caller can put the glass back where it was —a brand new size with no
  // view is the one state `set_rotation` says must never happen (docs/50, docs/90).
  void* block = pal::extra_memory().allocate(bytes, true);
  if (block == nullptr) return false;
  for (uint16_t i = 1; i < g_canvas_count; ++i) release_slot(static_cast<int16_t>(i));
  const uint16_t at_x = root().x;
  const uint16_t at_y = root().y;
  release_slot(0);
  Canvas& view = root();
  // **The view is a control like the others and it is marked as one**: without this line `live(0)` is false
  // and everything that hangs off the view —every canvas, every place, every redraw— answers no.
  view.in_use = true;
  view.width = width;
  view.height = height;
  view.stride = stride;
  view.bits = static_cast<uint8_t*>(block);
  view.bytes = bytes;
  view.x = at_x;
  view.y = at_y;
  view.parent = -1;
  view.generation = ++g_generation;
  memset(view.bits, 0xFF, bytes);  // white: level 15 in both nibbles (docs/50)
  return true;
}

// **The size and the place of the view, made again** (0.136.0): the one place where the system decides how much glass an
// app has. `full` is the whole panel with no bar of the system; otherwise the panel under the bar, which is the view
// every app is given. False when there is no memory for the new view, and then **nothing has changed at all** — not the
// glass, not the bar, not the app (docs/30, docs/50, docs/46 D1).
bool make_view(bool full) {
  hal::ISurface* surface = display::surface();
  if (surface == nullptr) return false;
  const uint16_t top = full ? 0 : bar::height();
  // **The two strips are the system's** (0.190.287): with the whole glass there is none, and with the bar the view loses the top one
  // and the bottom one (docs/30, docs/46 D1). **And the bottom one is the one the bar will put there and not the one there is now** (0.192.28): coming
  // back from the whole glass is done with the bar still hidden —`bar::show` is four lines below— and `bottom_height` answered zero,
  // that is to say the page kept the twenty rows of the strip and the strip painted over them (found by the touch suite).
  const uint16_t bottom = full ? 0 : bar::strip_rows();
  if (surface->height() <= top + bottom) return false;
  if (!make_root(surface->width(), static_cast<uint16_t>(surface->height() - top - bottom))) return false;
  // The view of an app starts at the left corner of the page whether the bar is there or not: the bar is above it or
  // it is not, and never a margin on the side (docs/30).
  root().x = 0;
  root().y = top;
  g_full_screen = full;
  g_the_bar_is_owed = false;
  // **And who has it, said and kept** (0.192.30): the whole glass is an app's and it goes with it. The name is kept so that a turn
  // that finds another page in front can give the glass back instead of leaving the board with no bar and no cards.
  if (full) {
    const char* who = shell::app_id();
    snprintf(g_glass_owner, sizeof(g_glass_owner), "%s", (who != nullptr) ? who : "");
  } else {
    g_glass_owner[0] = '\0';
  }
  bar::show(!full);
  // **And the strip comes back whole whatever the bar believed it had** (0.164.3): `show(true)` already owes a whole
  // paint, and this is the same wish said again for the case the app painted over the top rows while it had them —
  // leaving full screen is the moment the glass under the strip stops being the app's (docs/30, docs/50).
  if (!full) bar::refresh();
  return true;
}

// Composes one region and asks for its paint. **The translation happens here and only here**: the
// damage is in the canvas' coordinates and the glass wants panel ones, and a view that sits in a corner
// with a strip of the system next to it is the normal case (docs/30).
bool paint(const Damage& region) {
  hal::ISurface* surface = display::surface();
  if (surface == nullptr) return false;
  // **The region goes to the driver with its name** (0.118.6): a page-sized one at info and a blink at debug, and the two
  // lines together —this one and the `paint` of the panel— say whether what the page asked for is what the glass was
  // told (docs/50).
  const bool big = static_cast<uint32_t>(region.w) * region.h >= 10000u;
  log_printf(big ? pal::kLogInfo : pal::kLogDebug, "UI", "paint %u,%u %ux%u mode %u %s (%s)",
             static_cast<unsigned>(region.x), static_cast<unsigned>(region.y), static_cast<unsigned>(region.w),
             static_cast<unsigned>(region.h), static_cast<unsigned>(region.mode),
             hal::mode_name(region.mode), g_door);
  const Canvas& view = root();
  int32_t x = static_cast<int32_t>(view.x) + region.x;
  int32_t y = static_cast<int32_t>(view.y) + region.y;
  int32_t w = region.w;
  int32_t h = region.h;
  // What hangs off the glass is not painted. The origin is never negative, so the source pointer only
  // ever moves forward and the copy stays a copy (docs/50).
  const int32_t panel_w = static_cast<int32_t>(surface->width());
  const int32_t panel_h = static_cast<int32_t>(surface->height());
  if (x + w > panel_w) w = panel_w - x;
  if (y + h > panel_h) h = panel_h - y;
  if (w <= 0 || h <= 0) {
    // **A region that falls outside the panel is dropped, and it says so** (0.118.6): a page nobody sees is a page that
    // has to say which rectangle it was, or the driver looks innocent while the rectangle was never sent (docs/50).
    log_printf(pal::kLogWarn, "UI", "a region is off the glass: %u,%u %ux%u in a view of %u,%u %ux%u",
               static_cast<unsigned>(x), static_cast<unsigned>(y), static_cast<unsigned>(region.w),
               static_cast<unsigned>(region.h), static_cast<unsigned>(view.x), static_cast<unsigned>(view.y),
               static_cast<unsigned>(surface->width()), static_cast<unsigned>(surface->height()));
    return true;
  }
  // **A `du` never covers the glass** (0.151.2, docs/50). The two-level waveform is a *partial* one, and this
  // controller stops answering on the bus when it is asked for the whole page in it: from that moment every word it
  // hands back is `ffff`, every paint is accepted by nobody, and the glass keeps the page it had for ever — that is the
  // frozen board of the reader and of the splash, *«it paints nothing at all on the eink and then nobody can touch the screen
  // until the reboot»* (measured on the board, 8/11, docs/92 §33). And it is ghosting as well: a page that big is a
  // wash, and a wash is `gc16`. The threshold is generous on purpose —seven eighths of the glass— so a block of text
  // that covers most of the view is still a `du` and the clock of the bar is still a `du`.
  hal::UpdateMode mode = region.mode;
  if (washed_by_size(mode, w, h)) {
    log_printf(pal::kLogDebug, "UI", "a %s of %u,%u %ux%u is the whole glass, and it goes up as a gc16",
               (mode == hal::UpdateMode::kA2) ? "a2" : "du", static_cast<unsigned>(x), static_cast<unsigned>(y),
               static_cast<unsigned>(w), static_cast<unsigned>(h));
    mode = hal::UpdateMode::kGc16;
  }
  surface->blit(static_cast<uint16_t>(x), static_cast<uint16_t>(y), static_cast<uint16_t>(w),
                static_cast<uint16_t>(h),
                view.bits + static_cast<uint32_t>(region.y) * view.stride + region.x / 2,
                view.stride);
  return display::present(mode);
}

// **One canvas onto the one that holds it.** A region the child painted is copied at the child's place,
// **cut at the border of the parent**, and the parent takes it as its own damage with the quality the
// child asked for: the quality belongs to the ink and not to the canvas it travels through, so what
// reaches the glass is what the control said (docs/30, docs/90).
void compose_region(Canvas& parent, const Canvas& child, int32_t origin_x, int32_t origin_y,
                    const Damage& region) {
  if (parent.bits == nullptr || child.bits == nullptr || region.w == 0 || region.h == 0) return;
  if (origin_x < 0 || origin_y < 0) return;
  const uint16_t at_x = static_cast<uint16_t>(origin_x + region.x);
  const uint16_t at_y = static_cast<uint16_t>(origin_y + region.y);
  if (at_x >= parent.width || at_y >= parent.height) return;
  uint16_t w = region.w;
  uint16_t h = region.h;
  if (at_x + w > parent.width) w = static_cast<uint16_t>(parent.width - at_x);
  if (at_y + h > parent.height) h = static_cast<uint16_t>(parent.height - at_y);
  if (w == 0 || h == 0) return;
  const uint8_t* src = child.bits + static_cast<uint32_t>(region.y) * child.stride + region.x / 2;
  if ((at_x & 1) != 0) {
    // An odd column on the parent puts the two pixels of a source byte in two different bytes there, so
    // this goes pixel by pixel and the source is read by its own column (docs/50).
    for (uint16_t row = 0; row < h; ++row) {
      const uint8_t* line = src + static_cast<uint32_t>(row) * child.stride;
      uint8_t* to = parent.bits + static_cast<uint32_t>(at_y + row) * parent.stride;
      for (uint16_t column = 0; column < w; ++column) {
        const uint8_t byte = line[column / 2];
        const uint8_t level = ((column & 1) == 0) ? (byte >> 4) : (byte & 0x0F);
        const uint16_t x = static_cast<uint16_t>(at_x + column);
        if ((x & 1) == 0) {
          to[x / 2] = static_cast<uint8_t>((to[x / 2] & 0x0F) | (level << 4));
        } else {
          to[x / 2] = static_cast<uint8_t>((to[x / 2] & 0xF0) | level);
        }
      }
    }
  } else {
    // Byte for byte: the packing of a canvas is the packing of the one that holds it.
    const uint16_t bytes = static_cast<uint16_t>(w / 2);
    for (uint16_t row = 0; row < h; ++row) {
      memcpy(parent.bits + static_cast<uint32_t>(at_y + row) * parent.stride + at_x / 2,
             src + static_cast<uint32_t>(row) * child.stride, bytes);
    }
  }
  damage_add(parent, at_x, at_y, w, h, region.mode, region.named);
}

// **The page is the white one the system handed over and nothing has been painted since** (0.168.0): `attach()` washes the
// view in one pass and this flag says so, which is what makes a `ui.clear(15, …)` of an app that has not drawn anything yet
// cost nothing at all —the paper is already clean— instead of a second whole-page clean on a glass that flashes every time
// it is cleaned (docs/30, docs/50). It is declared here and not with the other flags because the first place that reads it
// is the tree and the one that composes it.
bool g_page_owes_nothing = false;

// **The level the page's paper has** (0.173.2): the last level an app cleared its view with, white by default, because a hole
// left by a control that painted over the page has to be filled with something and paper is what a page is made of. An app
// that paints its page in ink says so with `ui.clear(0, …)` and gets ink; a page nobody cleared is the white one the system
// hands over (docs/30, docs/50).
uint8_t g_paper_level = 15;

// **And the ink that reached the view from a control's own canvas** (0.169.2): `g_levels` is what the page's primitives
// drew, and a control's pixels are composed into the view without passing through one of them —so a page that painted
// only in canvases read as white paper and was not washed between two apps, and the next one started on the ghost of
// it—. This flag is set by the composition and cleared by the wash that pays for it (docs/50, docs/90).
bool g_ink_on_the_view = false;

// **The tree, and the controls without a view are not a hole in it.** Depth first, in the order the
// controls were added —the one added later is in front—, and each view is composed into the first canvas
// that holds it: the offset is what every control between the two adds with its place, so a label inside a
// box inside a panel lands where the three of them say (docs/90).
void compose_tree(int16_t slot, int16_t destination, int32_t origin_x, int32_t origin_y) {
  Canvas& control = g_canvases[slot];
  // **The page is not the white one the system handed over any more** (0.168.0): the moment a control is composed into it
  // there is ink on the paper, and a `ui.clear` that came after it has something to erase again (docs/30, docs/50).
  if (slot == 0) {
    g_page_owes_nothing = false;
    g_ink_on_the_view = true;
  }
  // **The children first.** A father's buffer has to be complete before it travels up: composing him into
  // his own father and *then* composing his children into him was a father that reached the glass without
  // what his children had just put in him (found by this suite, 1/11).
  const int16_t theirs = (control.bits != nullptr) ? slot : destination;
  const int32_t base_x = (control.bits != nullptr) ? 0 : origin_x;
  const int32_t base_y = (control.bits != nullptr) ? 0 : origin_y;
  for (int16_t index = control.first_child; index != kNoSlot; index = g_canvases[index].next_sibling) {
    // A control on its way out is **not composed**: its pixels are what the painter has just painted
    // over, and composing them again would put the ghost back on the page (docs/90).
    if (!live(index) || g_canvases[index].pending_release) continue;
    compose_tree(index, theirs, base_x + g_canvases[index].x, base_y + g_canvases[index].y);
  }
  // And then this control's own pixels, which now already have his children in them.
  if (control.bits != nullptr && destination >= 0) {
    Canvas& into = g_canvases[destination];
    for (uint8_t d = 0; d < control.damage_count; ++d) {
      compose_region(into, control, origin_x, origin_y, control.damage[d]);
    }
    control.damage_count = 0;
  }
}

// **What has been painted is paid.** The box of a control exists to cut one draw, and once the page has
// been painted there is nothing left to cut: a box that outlived its paint would be unioned into the next
// reason and the view would be painted again over a part that is already clean (found by this suite,
// 1/11 — the rectangle a `place` left behind came back inside the rectangle of a `release`).
void settle_root() {
  // A present from inside `on_draw` does not end the draw: the rest of the callback is still cut.
  if (root().in_draw) return;
  root().needs_draw = false;
  root().redraw_x = 0;
  root().redraw_y = 0;
  root().redraw_w = 0;
  root().redraw_h = 0;
}

// What is waiting in the view, painted with the quality each region was drawn with.
//
// **A paint the panel refused is still owed** (0.118.2): the glass of the Paper says no to a page that arrives while
// another one is moving its ink (`wait_paint`, three seconds) and the splash of the boot moves it for longer than that.
// The region used to be forgotten with the rest —the list was emptied whatever happened—, so an app that presents once
// and then waits ran with the screen of the boot still on it: the owner saw exactly that on the board, *«the apps
// run but they show nothing on the screen»*. What did not go up goes back to the list, and the next `present` —or the
// turn of the kernel, through `idle()`— asks again (docs/50, docs/92 §33).
bool g_owed_paint = false;

// **A page the system owes whole** (0.167.0): giving a view back to the system changes the page the glass is showing and
// the page below was drawn before it, so the next present is the whole view with a mode that cleans instead of the
// damage of the page the app has just built (docs/30, docs/50).
bool g_owe_all = false;

// **How many times the page has reached the glass** (0.200.54): a number that only goes up, one per pass of the app's page
// and **not per pass of the bar**, which is what lets the kernel ask whether a window has left the glass the way it
// found it. It is what allows a page put aside by an alarm to come back **without painting anything on it**, which is what the owner
// asked for when the reader showed `Opening book` every ten minutes (docs/30, docs/50, docs/60).
uint32_t g_page_paints = 0;

// **The page is under a card of the system** (0.179.22): the panel that hangs from the bar is over the view, so the frames the
// app composes are kept in its canvas and none of them goes to the glass. The whole page is owed for the moment the card
// goes, because what the app drew while it was out never arrived (docs/30, docs/50).
bool g_page_held = false;

// **And a paint is never asked for from inside a paint** (0.118.2): the wait for the ink turns the kernel on the emulator
// —`wait_and_pump`, docs/85— and the turn asks whether something is owed, so without this flag a refused page would be
// asked for again in the middle of the paint that is asking for it.
bool g_painting = false;

// **The first slot that can be used** (0.193.0): the scan `create` did inline, and it is a function now because a table that is
// full is a table that is asked twice —once before it grows and once after— (docs/75, docs/90).
int16_t a_free_slot() {
  for (uint16_t i = 1; i < g_canvas_count; ++i) {
    if (!g_canvases[i].in_use) return static_cast<int16_t>(i);
  }
  return kNoSlot;
}

// **And if there is none, the table grows** (0.193.0): doubles, in the extra memory and never anywhere else —a table of six megabytes that
// landed in the board's own RAM would be the whole heap of the chip—, and the block from before is not touched if the new one does not fit, that is to say a
// page that cannot grow keeps what it had and loses nothing.
//
// **Nobody can hold a reference to a slot while this happens**: the table may move, and that is why with `g_painting` the answer is that
// no —whoever is painting has a `Canvas&` in their hand and cannot know it has changed home—; the control asked for at that moment stays
// undone, which is what already happened with a full table (docs/75, docs/90).
bool make_room() {
  if (g_painting || g_canvases == nullptr) return false;
  size_t count = static_cast<size_t>(g_canvas_count) * 2;
  if (count > kSlotsMost) count = kSlotsMost;
  if (count <= g_canvas_count) return false;
  pal::MemoryTag who_asks(pal::kMemoryUi, shell::app_id());
  const size_t bytes = count * sizeof(Canvas);
  void* block = pal::extra_memory().in_the_extra(g_canvases)
                    ? pal::extra_memory().resize_in_the_extra(g_canvases, bytes)
                    : pal::extra_memory().resize(g_canvases, bytes, false);
  if (block == nullptr) return false;
  Canvas* table = static_cast<Canvas*>(block);
  for (size_t i = g_canvas_count; i < count; ++i) new (&table[i]) Canvas();
  g_canvases = table;
  g_canvas_count = static_cast<uint16_t>(count);
  log_printf(pal::kLogInfo, "UI", "the table of canvases grows: %u slots of %u bytes",
             static_cast<unsigned>(g_canvas_count), static_cast<unsigned>(sizeof(Canvas)));
  return true;
}

// **And it comes back down when the page goes away** (0.193.0): a page that asked for two thousand controls is not a reason for the next one to
// keep two thousand slots for ever. It only goes down when nothing but the view is left —which is what `attach` has just done— and a
// `resize` that cannot is not an error: the table stays as it was (docs/75, docs/90).
void shrink_the_table() {
  if (g_painting || g_canvases == nullptr || g_canvas_count <= kFirstSlots) return;
  for (uint16_t i = 1; i < g_canvas_count; ++i) {
    if (g_canvases[i].in_use) return;  // the page in front still has controls: this is not the moment
  }
  pal::MemoryTag who_asks(pal::kMemoryUi, shell::app_id());
  void* block = pal::extra_memory().in_the_extra(g_canvases)
                    ? pal::extra_memory().resize_in_the_extra(g_canvases, static_cast<size_t>(kFirstSlots) * sizeof(Canvas))
                    : pal::extra_memory().resize(g_canvases, static_cast<size_t>(kFirstSlots) * sizeof(Canvas), false);
  if (block == nullptr) return;
  g_canvases = static_cast<Canvas*>(block);
  g_canvas_count = kFirstSlots;
  log_printf(pal::kLogInfo, "UI", "the table of canvases is back to %u slots", static_cast<unsigned>(g_canvas_count));
}

// **The sentence of a refused page is said once while it does not change** (0.151.5): a glass that is gone refuses every
// paint, and one warning per turn is a console nobody can read —the board of 8/11 filled a screen with the same line
// while the panel was being asked the same question three seconds at a time—. The reason is part of the sentence, so a
// reason that changes is said again.
char g_last_refusal[96] = {0};

// **One paint per turn, and not one per region** (0.190.141, the owner: *«device_lock paints them one by one? I don't get why... other apps do the same,
// they paint them one by one»*). The area is not what costs: the price of a paint is **the ink of the mode** —a wait of 120 ms to 450 ms that is paid
// whole even if the box is three pixels—, and a glass like epdiy's does not even look at the area, because it sends the 540 rows always
// (docs/95). That is to say six regions of the damage are not six sixths of a paint: they are **six paints**. Measured on the emulator with the lock of
// `device_lock`, a single `ui.present('gl16')` made six —the two sentences, the three dots and the padlock—, and now it makes one.
//
// The union is painted with the **cleanest** quality of the regions that go into it, because the clean one paints the final result of the quick one and more: if
// there is a single `gc16` among six boxes, the union costs what that one cost and saves the other five. Two things are not joined:
//
// - **when the union would make a quick one climb to `gc16`** and there are few regions for it to be worth it: three `du` of 128 ms are fewer than one
//   `gc16` of 414 (docs/95), and that is why the threshold of seven eighths is asked **before** joining;
// - **an `a2`**, which is the mode of the video engine and another way of writing the glass (docs/50).

// **How many regions make joining with a clean one worth it** when the union would make a quick one climb (docs/95): three quick paints are
// cheaper than the wash that would cover them on every panel this project runs on, and four are not.
const uint8_t kJoinFrom = 4;

void join_the_regions_of_one_paint() {
  Canvas& view = root();
  const uint8_t count = view.damage_count;
  if (count < 2) return;
  int32_t x0 = view.damage[0].x;
  int32_t y0 = view.damage[0].y;
  int32_t x1 = x0 + view.damage[0].w;
  int32_t y1 = y0 + view.damage[0].h;
  bool any_cleans = cleans_glass(view.damage[0].mode);
  bool any_named = view.damage[0].named;
  hal::UpdateMode strongest = view.damage[0].mode;
  // **The mode of the union is the strongest of the ones that clean, and not the one with the highest rank in the table** (0.190.142): `a2` has a rank of its own and it is
  // not a wash, so a strip that asked for `gld16` and a tile that asked for `a2` have to go up as the one that leaves the glass as the page is,
  // or the strip of the system ends up with the quality of whatever was painted next to it (found by `test_bar`, 21/11) (docs/50).
  hal::UpdateMode cleanest = cleans_glass(strongest) ? strongest : hal::UpdateMode::kInit;
  for (uint8_t i = 0; i < count; ++i) {
    const Damage& d = view.damage[i];
    if (d.mode == hal::UpdateMode::kA2 || d.mode == hal::UpdateMode::kInit) return;
    const int32_t dx1 = static_cast<int32_t>(d.x) + d.w;
    const int32_t dy1 = static_cast<int32_t>(d.y) + d.h;
    if (d.x < x0) x0 = d.x;
    if (d.y < y0) y0 = d.y;
    if (dx1 > x1) x1 = dx1;
    if (dy1 > y1) y1 = dy1;
    if (cleans_glass(d.mode)) {
      any_cleans = true;
      cleanest = cleans_glass(cleanest) ? stronger_mode(cleanest, d.mode) : d.mode;
    }
    if (d.named) any_named = true;
    strongest = stronger_mode(strongest, d.mode);
  }
  const int32_t w = x1 - x0;
  const int32_t h = y1 - y0;
  const hal::UpdateMode mode = any_cleans ? cleanest : strongest;
  // **The strongest mode of all, and not the most expensive in the table**: six `gl16` are painted with `gl16`, because what the union has to do is
  // come out as clean as the cleanest of its parts and no more —a `gc16` where a `gl16` was enough costs 642 ms against 483
  // on the emulator (docs/95)— (docs/50).
  // **I el preu el diu el vidre** (0.190.142): joining is worth it when the one paint of the union costs less than the paints it replaces,
  // and that is a question for the panel —an emulator that charges the wire of every pixel says no where epdiy, that sends the whole frame
  // whatever the box, says yes (docs/50, docs/95). A glass that cannot answer keeps the conservative rule of the seven eighths.
  // **A union that adds half a page of air is not one turn: it is painting the world for one finger** (0.190.142). The cost alone does not see it —a
  // paint of `du` of the whole glass still comes out cheaper than two small ones— and what is paid is not the time but the ghost of a
  // quick pass over half a page: `test_the_cells_of_life_are_painted_by_the_hand_and_the_clock_stops` says it with the name of the
  // cell the finger has not touched. Eight times the area of what has changed lets a turn of six scattered boxes through and stops the
  // one of a cell and the counter at the other end (docs/50, docs/95).
  uint32_t changed_area = 0;
  for (uint8_t i = 0; i < count; ++i) {
    changed_area += static_cast<uint32_t>(view.damage[i].w) * static_cast<uint32_t>(view.damage[i].h);
  }
  if (changed_area != 0 && static_cast<uint32_t>(w) * static_cast<uint32_t>(h) > changed_area * 8u) return;
  hal::UpdateMode priced = mode;
  if (washed_by_size(mode, w, h)) priced = hal::UpdateMode::kGc16;
  const uint32_t joined_ms = display::paint_cost(w, h, priced);
  uint32_t apart_ms = 0;
  for (uint8_t i = 0; i < count; ++i) {
    const Damage& d = view.damage[i];
    apart_ms += display::paint_cost(d.w, d.h, washed_by_size(d.mode, d.w, d.h) ? hal::UpdateMode::kGc16 : d.mode);
  }
  if (joined_ms != 0 && apart_ms != 0) {
    if (joined_ms >= apart_ms) return;
  } else if (!any_cleans && washed_by_size(mode, w, h) && count < kJoinFrom) {
    return;
  }
  log_printf(pal::kLogDebug, "UI", "the %u regions of the turn are one paint of %d,%d %dx%d mode %s",
             static_cast<unsigned>(count), static_cast<int>(x0), static_cast<int>(y0), static_cast<int>(w),
             static_cast<int>(h), hal::mode_name(mode));
  view.damage[0].x = static_cast<uint16_t>(x0);
  view.damage[0].y = static_cast<uint16_t>(y0);
  view.damage[0].w = static_cast<uint16_t>(w);
  view.damage[0].h = static_cast<uint16_t>(h);
  view.damage[0].mode = mode;
  view.damage[0].named = any_named;
  view.damage_count = 1;
}

bool paint_root() {
  if (g_painting) return false;
  g_painting = true;
  bool ok = true;
  // **One paint per turn** (0.190.141, the owner: *«Let's do a better refresh of the applications in general... device_lock paints them one by
  // one? I don't get why»*): the regions are joined before the loop, so the loop, the retry and the counters are exactly the ones that
  // were here (docs/50, docs/95).
  join_the_regions_of_one_paint();
  // Each region with its own quality, in the order the app drew them: the first paint of a page and the
  // last one after it are not the same kind of thing (docs/30).
  const uint8_t count = root().damage_count;
  uint8_t kept = 0;
  for (uint8_t i = 0; i < count; ++i) {
    const Damage region = root().damage[i];
    if (paint(region)) {
      if (g_updates < 0xFFFF) ++g_updates;
      continue;
    }
    ok = false;
    // **And it is said out loud** (0.118.4): a page that does not go up is the difference between an app that works and
    // an app that runs with a dead glass, and the sentence of the panel is the only thing that tells the four reasons
    // apart. One line per paint, not per turn, because the retry would otherwise fill the console (docs/50, docs/92).
    const char* why = display::last_error();
    if (why == nullptr) why = "";
    if (g_last_refusal[0] == '\0' || strcmp(g_last_refusal, why) != 0) {
      snprintf(g_last_refusal, sizeof(g_last_refusal), "%s", why);
      log_printf(pal::kLogWarn, "UI", "the glass refused a page (%u,%u %ux%u, %s): %s",
                 static_cast<unsigned>(root().x + region.x), static_cast<unsigned>(root().y + region.y),
                 static_cast<unsigned>(region.w), static_cast<unsigned>(region.h),
                 hal::mode_name(region.mode), why);
    }
    // The refused one stays, and it stays in its own order: `kept` never passes `i`, so this is a copy in place.
    root().damage[kept++] = region;
  }
  root().damage_count = kept;
  // **And the page that has arrived is counted** (0.200.54): one pass of the page and not one of the bar, that is to say what counts
  // is `paint_root` and not the `flush` of the glass (docs/30, docs/50, docs/60).
  if (kept < count) ++g_page_paints;
  if (kept == 0 && g_owed_paint) {
    log_printf(pal::kLogInfo, "UI", "the page the glass refused is up");
  }
  g_owed_paint = (kept > 0);
  settle_root();
  g_painting = false;
  return ok;
}

// **The glass under a view that has just been made again is washed before the app draws in it** (0.136.0): what is
// there is the strip of the bar or the page of an app that had the whole glass, and a page drawn over it with `du`
// would keep the ghost of the hour. It is the same wash `attach` asks for between two apps, with the cleaner the page
// that was here deserves, and the counters go back to nothing because the glass is white paper again (docs/50, docs/90).
//
// **`over_the_bar` is the view that has just grown over the strip of the system**: the hour and the line under it are
// ink the bar put there and not the app, and the levels of the app say nothing about them, so they are added here or a
// `du` wash —which is what an app that has drawn nothing deserves— leaves them on the glass as a ghost (docs/50).
void clean_the_glass(bool over_the_bar) {
  uint16_t levels = g_levels;
  if (over_the_bar) levels = static_cast<uint16_t>(levels | (1u << 0) | (1u << 15));
  const hal::UpdateMode mode = cleaner_for(levels, g_updates);
  damage_add(root(), 0, 0, root().width, root().height, mode);
  g_door = "wash";
  paint_root();
  g_levels = 0;
  g_paints = 0;
  g_updates = 0;
}

// ---- the primitives ----
//
// **A shape is drawn pixel by pixel and marked once.** Every put below writes into the canvas and says
// nothing about damage; the primitive adds one region at the end, the box the shape covers. Marking each
// pixel would be two hundred regions and, past the eight the list holds, one `gc16` paint of the whole
// canvas —which is the opposite of what drawing a line should cost (docs/30, docs/50).

// **While a control draws itself because something changed, it may only paint what changed.** The box is
// what it owes, and a primitive that falls outside is cut there: the smallest part of the glass, in the
// shortest time, which is the whole point of the damage and of its quality (docs/30, docs/90).
bool clip_to_redraw(Canvas& canvas, int32_t& x, int32_t& y, int32_t& w, int32_t& h) {
  // **The frame of the control that is drawing**, when it is a control with no view of its own.
  if (canvas.clipped) {
    if (x < canvas.clip_x) {
      w -= canvas.clip_x - x;
      x = canvas.clip_x;
    }
    if (y < canvas.clip_y) {
      h -= canvas.clip_y - y;
      y = canvas.clip_y;
    }
    if (x + w > canvas.clip_x1) w = canvas.clip_x1 - x;
    if (y + h > canvas.clip_y1) h = canvas.clip_y1 - y;
    if (w <= 0 || h <= 0) return false;
  }
  if (!canvas.in_draw) return true;
  const int32_t right = canvas.redraw_x + canvas.redraw_w;
  const int32_t bottom = canvas.redraw_y + canvas.redraw_h;
  if (x < canvas.redraw_x) {
    w -= canvas.redraw_x - x;
    x = canvas.redraw_x;
  }
  if (y < canvas.redraw_y) {
    h -= canvas.redraw_y - y;
    y = canvas.redraw_y;
  }
  if (x + w > right) w = right - x;
  if (y + h > bottom) h = bottom - y;
  return w > 0 && h > 0;
}

// One pixel, clipped at the border of the canvas and at what it owes.
void put_pixel(Canvas& canvas, int32_t x, int32_t y, uint8_t level) {
  int32_t w = 1;
  int32_t h = 1;
  if (!clip_to_redraw(canvas, x, y, w, h)) return;
  if (x < 0 || y < 0 || x >= canvas.width || y >= canvas.height) return;
  note_level(level);
  uint8_t& byte = canvas.bits[static_cast<uint32_t>(y) * canvas.stride + static_cast<uint32_t>(x) / 2];
  if ((x & 1) == 0) {
    byte = static_cast<uint8_t>((byte & 0x0F) | (level << 4));
  } else {
    byte = static_cast<uint8_t>((byte & 0xF0) | level);
  }
}

// A box of one colour, **the two ends a nibble at a time**, clipped at the border of the canvas.
void put_rect(Canvas& canvas, int32_t x, int32_t y, int32_t w, int32_t h, uint8_t level) {
  if (w <= 0 || h <= 0 || level > 15) return;
  if (!clip_to_redraw(canvas, x, y, w, h)) return;
  if (x < 0) {
    w += x;
    x = 0;
  }
  if (y < 0) {
    h += y;
    y = 0;
  }
  if (x + w > canvas.width) w = canvas.width - x;
  if (y + h > canvas.height) h = canvas.height - y;
  if (w <= 0 || h <= 0) return;
  note_level(level);
  const uint8_t packed = static_cast<uint8_t>((level << 4) | level);
  const int32_t end = x + w;
  for (int32_t row = 0; row < h; ++row) {
    uint8_t* line = canvas.bits + static_cast<uint32_t>(y + row) * canvas.stride;
    int32_t at = x;
    if ((at & 1) != 0) {
      line[at / 2] = static_cast<uint8_t>((line[at / 2] & 0xF0) | level);
      ++at;
    }
    const int32_t whole = (end - at) / 2;
    if (whole > 0) memset(line + at / 2, packed, static_cast<size_t>(whole));
    at += whole * 2;
    if (at < end) line[at / 2] = static_cast<uint8_t>((line[at / 2] & 0x0F) | (level << 4));
  }
}

// **A block of pixels into a canvas** (0.133.0, docs/46 D4): the same nibble-per-pixel the decoder of `lib/img`
// hands out, copied row by row and cut at the canvas and at what the control owes. A picture drawn on a page is a
// **copy** and not a conversion, which is the whole reason this is thirty lines and not a second reader.
//
// **And what is cut on the left advances the column of the drawing** (1.1.42): the cut against the canvas and against what the control
// owes is a cut of the picture's own first columns, so the source has to go with it or the picture is read from its first column and
// lands somewhere else —the leftmost tile of a map, which begins outside the canvas, was drawn from its column zero and its streets did
// not meet their neighbours—. The owner: *«the map comes out with cuts, like badly aligned»* (docs/30, docs/90).
void put_bitmap(Canvas& canvas, int32_t x, int32_t y, int32_t w, int32_t h, const uint8_t* bits,
                int32_t stride, bool dark) {
  if (bits == nullptr || w <= 0 || h <= 0) return;

  int32_t from_x = 0;
  int32_t from_y = 0;
  int32_t width = w;
  int32_t height = h;
  if (x < 0) {
    from_x = -x;
    width += x;
    x = 0;
  }
  if (y < 0) {
    from_y = -y;
    height += y;
    y = 0;
  }
  if (x + width > canvas.width) width = canvas.width - x;
  if (y + height > canvas.height) height = canvas.height - y;
  // **El marc del control** (docs/90): the same cut, and the same walk of the source.
  if (canvas.clipped) {
    if (x < canvas.clip_x) {
      from_x += canvas.clip_x - x;
      width -= canvas.clip_x - x;
      x = canvas.clip_x;
    }
    if (y < canvas.clip_y) {
      from_y += canvas.clip_y - y;
      height -= canvas.clip_y - y;
      y = canvas.clip_y;
    }
    if (x + width > canvas.clip_x1) width = canvas.clip_x1 - x;
    if (y + height > canvas.clip_y1) height = canvas.clip_y1 - y;
    if (width <= 0 || height <= 0) return;
  }
  // **And what the control owes**: what is outside the redraw box was not asked for, but the pixels inside are the picture's own
  // columns and not the first ones of it.
  if (canvas.in_draw) {
    const int32_t right = canvas.redraw_x + canvas.redraw_w;
    const int32_t bottom = canvas.redraw_y + canvas.redraw_h;
    if (x < canvas.redraw_x) {
      from_x += canvas.redraw_x - x;
      width -= canvas.redraw_x - x;
      x = canvas.redraw_x;
    }
    if (y < canvas.redraw_y) {
      from_y += canvas.redraw_y - y;
      height -= canvas.redraw_y - y;
      y = canvas.redraw_y;
    }
    if (x + width > right) width = right - x;
    if (y + height > bottom) height = bottom - y;
  }
  if (width <= 0 || height <= 0) return;

  for (int32_t row = 0; row < height; ++row) {
    const uint8_t* source = bits + static_cast<int32_t>(from_y + row) * stride;
    uint8_t* line = canvas.bits + static_cast<uint32_t>(y + row) * canvas.stride;
    for (int32_t column = 0; column < width; ++column) {
      const int32_t at = from_x + column;
      const uint8_t byte = source[at / 2];
      const uint8_t read = static_cast<uint8_t>(((at & 1) == 0) ? (byte >> 4) : (byte & 0x0F));
      // **A page with its ink and its paper swapped takes the picture the other way round** (0.137.0, docs/46 C9): the
      // level of the file is the level of a page that is white, and on a page that is black the paper of a plate has to
      // be black too or the plate is a hole in the page.
      const uint8_t level = dark ? static_cast<uint8_t>(15 - read) : read;
      note_level(level);
      uint8_t& target = line[static_cast<uint32_t>(x + column) / 2];
      if (((x + column) & 1) == 0) {
        target = static_cast<uint8_t>((target & 0x0F) | (level << 4));
      } else {
        target = static_cast<uint8_t>((target & 0xF0) | level);
      }
    }
  }
}

// **One bit per pixel, the paper as 1 and the ink as 0** (1.1.93): the base of a two-level view is a
// bitmap and not four bits, and a cache of it is four times smaller.
void put_bitmap_1bit(Canvas& canvas, int32_t x, int32_t y, int32_t w, int32_t h, const uint8_t* bits,
                     int32_t stride, bool dark) {
  if (bits == nullptr || w <= 0 || h <= 0) return;

  int32_t from_x = 0;
  int32_t from_y = 0;
  int32_t width = w;
  int32_t height = h;
  if (x < 0) {
    from_x = -x;
    width += x;
    x = 0;
  }
  if (y < 0) {
    from_y = -y;
    height += y;
    y = 0;
  }
  if (x + width > canvas.width) width = canvas.width - x;
  if (y + height > canvas.height) height = canvas.height - y;
  if (canvas.clipped) {
    if (x < canvas.clip_x) {
      from_x += canvas.clip_x - x;
      width -= canvas.clip_x - x;
      x = canvas.clip_x;
    }
    if (y < canvas.clip_y) {
      from_y += canvas.clip_y - y;
      height -= canvas.clip_y - y;
      y = canvas.clip_y;
    }
    if (x + width > canvas.clip_x1) width = canvas.clip_x1 - x;
    if (y + height > canvas.clip_y1) height = canvas.clip_y1 - y;
    if (width <= 0 || height <= 0) return;
  }
  if (canvas.in_draw) {
    const int32_t right = canvas.redraw_x + canvas.redraw_w;
    const int32_t bottom = canvas.redraw_y + canvas.redraw_h;
    if (x < canvas.redraw_x) {
      from_x += canvas.redraw_x - x;
      width -= canvas.redraw_x - x;
      x = canvas.redraw_x;
    }
    if (y < canvas.redraw_y) {
      from_y += canvas.redraw_y - y;
      height -= canvas.redraw_y - y;
      y = canvas.redraw_y;
    }
    if (x + width > right) width = right - x;
    if (y + height > bottom) height = bottom - y;
  }
  if (width <= 0 || height <= 0) return;

  for (int32_t row = 0; row < height; ++row) {
    const uint8_t* source = bits + static_cast<int32_t>(from_y + row) * stride;
    uint8_t* line = canvas.bits + static_cast<uint32_t>(y + row) * canvas.stride;
    for (int32_t column = 0; column < width; ++column) {
      const int32_t at = from_x + column;
      const uint8_t bit = static_cast<uint8_t>((source[at / 8] >> (7 - (at & 7))) & 1u);
      const uint8_t read = bit ? 15 : 0;
      const uint8_t level = dark ? static_cast<uint8_t>(15 - read) : read;
      note_level(level);
      uint8_t& target = line[static_cast<uint32_t>(x + column) / 2];
      if (((x + column) & 1) == 0) {
        target = static_cast<uint8_t>((target & 0x0F) | (level << 4));
      } else {
        target = static_cast<uint8_t>((target & 0xF0) | level);
      }
    }
  }
}

// The box a shape covers, cut to the canvas, marked as one region.
void mark_box(Canvas& canvas, int32_t x, int32_t y, int32_t w, int32_t h, hal::UpdateMode mode,
              bool named = false) {
  if (w <= 0 || h <= 0) return;
  if (!clip_to_redraw(canvas, x, y, w, h)) return;
  if (x < 0) {
    w += x;
    x = 0;
  }
  if (y < 0) {
    h += y;
    y = 0;
  }
  if (x >= canvas.width || y >= canvas.height) return;
  if (x + w > canvas.width) w = canvas.width - x;
  if (y + h > canvas.height) h = canvas.height - y;
  if (w <= 0 || h <= 0) return;
  damage_add(canvas, static_cast<uint16_t>(x), static_cast<uint16_t>(y), static_cast<uint16_t>(w),
             static_cast<uint16_t>(h), mode, named);
}

void draw_frame(Canvas& canvas, int32_t x, int32_t y, int32_t w, int32_t h, uint8_t level,
                hal::UpdateMode mode, bool named = false) {
  if (w <= 0 || h <= 0) return;
  put_rect(canvas, x, y, w, 1, level);              // the top
  put_rect(canvas, x, y + h - 1, w, 1, level);      // the bottom
  put_rect(canvas, x, y, 1, h, level);              // the left
  put_rect(canvas, x + w - 1, y, 1, h, level);      // the right
  mark_box(canvas, x, y, w, h, mode, named);
}

// **A frame of more than one pixel**, which is what the row of the focus of a bar and the frame of a selector wear: one
// pixel of ink on this glass is a line a finger does not see (docs/90).
void draw_frame_thick(Canvas& canvas, int32_t x, int32_t y, int32_t w, int32_t h, int32_t thickness,
                      uint8_t level, hal::UpdateMode mode, bool named = false) {
  if (w <= 0 || h <= 0 || thickness <= 0) return;
  for (int32_t i = 0; i < thickness; ++i) {
    if (w - 2 * i <= 0 || h - 2 * i <= 0) break;
    put_rect(canvas, x + i, y + i, w - 2 * i, 1, level);
    put_rect(canvas, x + i, y + h - 1 - i, w - 2 * i, 1, level);
    put_rect(canvas, x + i, y + i, 1, h - 2 * i, level);
    put_rect(canvas, x + w - 1 - i, y + i, 1, h - 2 * i, level);
  }
  mark_box(canvas, x, y, w, h, mode, named);
}

// **How far a corner pushes the ink in on a row**, which is a quarter of a circle and therefore a square root
// of integers: no floating point, and a table of radii would be more code than this loop (docs/90).
int32_t corner_inset(int32_t radius, int32_t down) {
  if (radius <= 0 || down >= radius) return 0;
  const int32_t left = radius * radius - down * down;
  int32_t root = 0;
  while ((root + 1) * (root + 1) <= left) ++root;
  return radius - root;
}

// **A box with the corners rounded off**, row by row: a control with volume needs a shape, and a rounded one
// is what a button of this panel looks like (docs/90).
void draw_round_fill(Canvas& canvas, int32_t x, int32_t y, int32_t w, int32_t h, int32_t radius,
                     uint8_t level, hal::UpdateMode mode, bool named) {
  if (w <= 0 || h <= 0) return;
  const int32_t most = ((w < h) ? w : h) / 2;
  if (radius > most) radius = most;
  if (radius < 0) radius = 0;
  for (int32_t row = 0; row < h; ++row) {
    int32_t down = radius;
    if (row < radius) {
      down = radius - row - 1;
    } else if (row >= h - radius) {
      down = row - (h - radius);
    }
    const int32_t inset = corner_inset(radius, down);
    put_rect(canvas, x + inset, y + row, w - 2 * inset, 1, level);
  }
  mark_box(canvas, x, y, w, h, mode, named);
}

// **The edge of a rounded box, one pixel of it, split into a light half and a dark one**: that is what makes
// a button look like it comes out of the page, and swapping the two makes it look pressed in (docs/90).
void draw_round_bevel(Canvas& canvas, int32_t x, int32_t y, int32_t w, int32_t h, int32_t radius,
                      uint8_t top_left_level, uint8_t bottom_right_level, hal::UpdateMode mode) {
  if (w <= 2 || h <= 2) return;
  if (radius > (w < h ? w : h) / 2) radius = (w < h ? w : h) / 2;
  if (radius < 0) radius = 0;
  for (int32_t row = 0; row < h; ++row) {
    int32_t down = radius;
    if (row < radius) {
      down = radius - row - 1;
    } else if (row >= h - radius) {
      down = row - (h - radius);
    }
    const int32_t inset = corner_inset(radius, down);
    const int32_t left = x + inset;
    const int32_t right = x + w - 1 - inset;
    if (left >= right) continue;
    const bool on_top = (row == 0);
    const bool on_bottom = (row == h - 1);
    if (on_top) {
      put_rect(canvas, left, y, right - left + 1, 1, top_left_level);
      continue;
    }
    if (on_bottom) {
      put_rect(canvas, left, y + h - 1, right - left + 1, 1, bottom_right_level);
      continue;
    }
    put_pixel(canvas, left, y + row, top_left_level);
    put_pixel(canvas, right, y + row, bottom_right_level);
  }
  mark_box(canvas, x, y, w, h, mode);
}

// A line that is straight up, down, left or right is a rectangle, and a rectangle is exact; the rest
// is Bresenham, which is the same line the panel would draw and no floating point (docs/50).
void draw_line(Canvas& canvas, int32_t x0, int32_t y0, int32_t x1, int32_t y1, uint8_t level,
               hal::UpdateMode mode, bool named = false) {
  const int32_t left = (x0 < x1) ? x0 : x1;
  const int32_t top = (y0 < y1) ? y0 : y1;
  const int32_t box_w = ((x0 < x1) ? x1 - x0 : x0 - x1) + 1;
  const int32_t box_h = ((y0 < y1) ? y1 - y0 : y0 - y1) + 1;
  if (x0 == x1 || y0 == y1) {
    put_rect(canvas, left, top, box_w, box_h, level);
    mark_box(canvas, left, top, box_w, box_h, mode, named);
    return;
  }
  int32_t dx = (x1 > x0) ? x1 - x0 : x0 - x1;
  int32_t dy = (y1 > y0) ? y0 - y1 : y1 - y0;
  int32_t sx = (x0 < x1) ? 1 : -1;
  int32_t sy = (y0 < y1) ? 1 : -1;
  int32_t err = dx + dy;
  for (;;) {
    put_pixel(canvas, x0, y0, level);
    if (x0 == x1 && y0 == y1) break;
    const int32_t twice = 2 * err;
    if (twice >= dy) {
      err += dy;
      x0 += sx;
    }
    if (twice <= dx) {
      err += dx;
      y0 += sy;
    }
  }
  mark_box(canvas, left, top, box_w, box_h, mode, named);
}

// The midpoint circle, eight points at a time: no floating point and no table (docs/50).
void draw_circle(Canvas& canvas, int32_t cx, int32_t cy, int32_t radius, uint8_t level,
                 hal::UpdateMode mode, bool named = false) {
  if (radius <= 0) {
    put_pixel(canvas, cx, cy, level);
    mark_box(canvas, cx, cy, 1, 1, mode, named);
    return;
  }
  int32_t x = radius;
  int32_t y = 0;
  int32_t err = 1 - radius;
  while (x >= y) {
    put_pixel(canvas, cx + x, cy + y, level);
    put_pixel(canvas, cx + y, cy + x, level);
    put_pixel(canvas, cx - y, cy + x, level);
    put_pixel(canvas, cx - x, cy + y, level);
    put_pixel(canvas, cx - x, cy - y, level);
    put_pixel(canvas, cx - y, cy - x, level);
    put_pixel(canvas, cx + y, cy - x, level);
    put_pixel(canvas, cx + x, cy - y, level);
    ++y;
    if (err < 0) {
      err += 2 * y + 1;
    } else {
      --x;
      err += 2 * (y - x) + 1;
    }
  }
  mark_box(canvas, cx - radius, cy - radius, 2 * radius + 1, 2 * radius + 1, mode, named);
}

// The same circle with its inside: each step of the same walk is a row of the disc (docs/50).
void draw_disc(Canvas& canvas, int32_t cx, int32_t cy, int32_t radius, uint8_t level,
               hal::UpdateMode mode, bool named = false) {
  if (radius < 0) return;
  int32_t x = radius;
  int32_t y = 0;
  int32_t err = 1 - radius;
  while (x >= y) {
    put_rect(canvas, cx - x, cy + y, 2 * x + 1, 1, level);
    put_rect(canvas, cx - x, cy - y, 2 * x + 1, 1, level);
    put_rect(canvas, cx - y, cy + x, 2 * y + 1, 1, level);
    put_rect(canvas, cx - y, cy - x, 2 * y + 1, 1, level);
    ++y;
    if (err < 0) {
      err += 2 * y + 1;
    } else {
      --x;
      err += 2 * (y - x) + 1;
    }
  }
  mark_box(canvas, cx - radius, cy - radius, 2 * radius + 1, 2 * radius + 1, mode, named);
}

// The sink of a canvas: a run of glyph is one rectangle in its buffer, and the whole text is one region
// of damage (docs/30).
struct CanvasSink {
  Canvas* canvas;
  uint8_t level;
};

void canvas_run(void* user, int32_t x, int32_t y, int32_t w, int32_t h) {
  CanvasSink* sink = static_cast<CanvasSink*>(user);
  put_rect(*sink->canvas, x, y, w, h, sink->level);
}

void draw_text(Canvas& canvas, const font::Face& face, int32_t x, int32_t y, const char* text,
               uint8_t scale, uint8_t level, hal::UpdateMode mode, const font::Ink& ink = font::Ink(),
               bool named = false) {
  if (text == nullptr || scale == 0) return;
  font::Clip box;
  box.x0 = 0;
  box.y0 = 0;
  box.x1 = canvas.width;
  box.y1 = canvas.height;
  if (canvas.in_draw) {
    // A text is cut by its canvas and by what the control owes: a letter half outside the box loses the
    // part that is outside, exactly like a rectangle (docs/30).
    if (canvas.redraw_x > box.x0) box.x0 = canvas.redraw_x;
    if (canvas.redraw_y > box.y0) box.y0 = canvas.redraw_y;
    if (canvas.redraw_x + canvas.redraw_w < box.x1) box.x1 = canvas.redraw_x + canvas.redraw_w;
    if (canvas.redraw_y + canvas.redraw_h < box.y1) box.y1 = canvas.redraw_y + canvas.redraw_h;
  }
  CanvasSink sink = {&canvas, level};
  font::runs(face, text, x, y, scale, box, canvas_run, &sink, ink);
  // What a text covers is its box, cut at the canvas: the runs are many and the damage is one. **The box
  // is measured with the face that was drawn**, which is not the system's when the canvas loaded one
  // (docs/30, docs/90).
  const int32_t text_w = font::width(face, text, scale);
  const int32_t line_h = static_cast<int32_t>((face.height != 0) ? face.height : font::kGlyphHeight);
  // **The damage of a text that is off the baseline covers the step too** (0.129.0): a `sup` paints above the
  // box of its line, and a box that stopped at the line would leave the mark of the note on the glass for ever
  // (docs/30, docs/46 A4).
  int32_t mark_at = y;
  int32_t mark_height = line_h * scale;
  if (ink.rise != 0) {
    const int32_t step = line_h * scale / 3;
    const int32_t down = line_h * scale / 5;
    mark_at -= step;
    mark_height += step + down;
  }
  mark_box(canvas, x, mark_at, text_w, mark_height, mode, named);
}

// ---- where a control's pixels go (docs/90) ----

// **A control with a buffer draws on it; a control without one draws on the first canvas that holds it**,
// with its own origin translated and with the clip at its frame. This is the whole difference between a
// `UICanvas` and a grid: the pixels, not the behaviour.
struct DrawTarget {
  Canvas* canvas = nullptr;
  int32_t x = 0;
  int32_t y = 0;
};

DrawTarget open_draw(int16_t slot) {
  DrawTarget out;
  if (!live(slot)) return out;
  const int16_t holder = painting_holder(slot);
  if (holder < 0) return out;
  Canvas& canvas = g_canvases[holder];
  out.canvas = &canvas;
  // The clip: the frame of the control, and of every control between it and the canvas that holds it,
  // **each one in the canvas' own pixels** —which is why the origin of each is the sum of all the places
  // above it, and not added one at a time (found by this suite, 1/11).
  // **The walk is a slot of the table and the table is as long as the memory** (0.110.0): this was an `int8_t`, so a
  // control past the hundred and twenty-seventh of a page walked its chain as a negative number, read the table before
  // its first slot and **took the process down** —the whole emulator stopped at the test of a page of a hundred and forty
  // buttons, and it is the same fault the slot of the dial had until 0.106.0— (docs/90, docs/92).
  int32_t offset_x = 0;
  int32_t offset_y = 0;
  for (int16_t walk = slot; walk != holder && walk >= 0; walk = g_canvases[walk].parent) {
    offset_x += g_canvases[walk].x;
    offset_y += g_canvases[walk].y;
  }
  out.x = offset_x;
  out.y = offset_y;
  int32_t x0 = 0;
  int32_t y0 = 0;
  int32_t x1 = canvas.width;
  int32_t y1 = canvas.height;
  int32_t at_x = offset_x;
  int32_t at_y = offset_y;
  for (int16_t walk = slot; walk != holder && walk >= 0; walk = g_canvases[walk].parent) {
    const Canvas& control = g_canvases[walk];
    if (at_x > x0) x0 = at_x;
    if (at_y > y0) y0 = at_y;
    if (at_x + control.width < x1) x1 = at_x + control.width;
    if (at_y + control.height < y1) y1 = at_y + control.height;
    at_x -= control.x;
    at_y -= control.y;
  }
  if (holder != slot) {
    // **And what the control owes, brought into the canvas that draws it** (0.168.2): a control without a view of its own
    // paints straight into the nearest canvas that has one, so the rectangle of its redraw —two letters of a text box, one
    // ring of a button— has to be cut here as well, in the pixels of that canvas. Without this the redraw box lived on the
    // control and nothing applied it, which is why a blink of the caret went on painting the whole box (found on the emulator,
    // 8/11: `paint 20,40 420x64` for a caret of `9x33`) (docs/30, docs/90).
    const Canvas& control = g_canvases[slot];
    if (control.redraw_w > 0 && control.redraw_h > 0) {
      int32_t ox = 0;
      int32_t oy = 0;
      for (int16_t walk = slot; walk != holder && walk >= 0; walk = g_canvases[walk].parent) {
        ox += g_canvases[walk].x;
        oy += g_canvases[walk].y;
      }
      const int32_t rx0 = ox + control.redraw_x;
      const int32_t ry0 = oy + control.redraw_y;
      const int32_t rx1 = rx0 + control.redraw_w;
      const int32_t ry1 = ry0 + control.redraw_h;
      if (rx0 > x0) x0 = rx0;
      if (ry0 > y0) y0 = ry0;
      if (rx1 < x1) x1 = rx1;
      if (ry1 < y1) y1 = ry1;
    }
    canvas.clipped = true;
    canvas.clip_x = x0;
    canvas.clip_y = y0;
    canvas.clip_x1 = x1;
    canvas.clip_y1 = y1;
  }
  return out;
}

void close_draw(const DrawTarget& target) {
  if (target.canvas != nullptr) target.canvas->clipped = false;
}

// ---- drawing into a canvas, whoever it belongs to ----

bool draw_clear(Canvas& canvas, uint8_t level, hal::UpdateMode mode, bool named = false) {
  if (canvas.bits == nullptr) return false;
  const uint8_t level_value = clamped(level);
  memset(canvas.bits, static_cast<uint8_t>((level_value << 4) | level_value), canvas.bytes);
  // **A page that was emptied in one level is a page that showed that level** (0.136.0): it is written with a `memset`
  // and not a box at a time, so it was the one primitive that told the counters nothing, and the wash that the system
  // chooses between two pages —and after an app that had the whole glass— read a black page as a page of nothing
  // (docs/50, docs/90).
  note_level(level_value);
  damage_add(canvas, 0, 0, canvas.width, canvas.height, mode, named);
  return true;
}

bool draw_fill_rect(Canvas& canvas, uint16_t x, uint16_t y, uint16_t w, uint16_t h, uint8_t level,
                    hal::UpdateMode mode, bool named) {
  if (canvas.bits == nullptr || w == 0 || h == 0) return false;
  int32_t cx = x;
  int32_t cy = y;
  int32_t cw = w;
  int32_t ch = h;
  if (!clip_to_redraw(canvas, cx, cy, cw, ch)) return true;
  x = static_cast<uint16_t>(cx);
  y = static_cast<uint16_t>(cy);
  w = static_cast<uint16_t>(cw);
  h = static_cast<uint16_t>(ch);
  if (x >= canvas.width || y >= canvas.height) return false;
  if (x + w > canvas.width) w = static_cast<uint16_t>(canvas.width - x);
  if (y + h > canvas.height) h = static_cast<uint16_t>(canvas.height - y);
  const uint8_t level_value = clamped(level);
  const uint8_t packed = static_cast<uint8_t>((level_value << 4) | level_value);
  // **And the level it has put down is ink of the page** (0.189.43): `put_rect` and `draw_clear` told the counters and
  // this one did not, so a page drawn with `ui.fill_rect` read as a page of nothing and every present of it went up with
  // the cheap `du` —the ghost of the ink under it kept, which is what the e-ink panel shows (docs/50, docs/90).
  note_level(level_value);
  // **The two ends are written a nibble at a time.** Two pixels share a byte, so a rectangle that
  // starts or ends at an odd pixel splits one, and painting the whole byte would paint the pixel next
  // to it, which belongs to whatever was drawn there before. The middle is whole bytes and goes out in
  // one `memset` (docs/50).
  const uint16_t end = static_cast<uint16_t>(x + w);
  for (uint16_t row = 0; row < h; ++row) {
    uint8_t* line = canvas.bits + static_cast<uint32_t>(y + row) * canvas.stride;
    uint16_t at = x;
    if ((at & 1) != 0) {
      line[at / 2] = static_cast<uint8_t>((line[at / 2] & 0xF0) | level_value);
      ++at;
    }
    const uint16_t whole = static_cast<uint16_t>((end - at) / 2);
    if (whole > 0) memset(line + at / 2, packed, whole);
    at = static_cast<uint16_t>(at + whole * 2);
    if (at < end) line[at / 2] = static_cast<uint8_t>((line[at / 2] & 0x0F) | (level_value << 4));
  }
  damage_add(canvas, x, y, w, h, mode, named);
  return true;
}

bool draw_pixel(Canvas& canvas, uint16_t x, uint16_t y, uint8_t level, hal::UpdateMode mode,
                bool named = false) {
  if (canvas.bits == nullptr) return false;
  if (x >= canvas.width || y >= canvas.height) return false;
  const uint8_t level_value = clamped(level);
  uint8_t& byte = canvas.bits[static_cast<uint32_t>(y) * canvas.stride + x / 2];
  if ((x & 1) == 0) {
    byte = static_cast<uint8_t>((byte & 0x0F) | (level_value << 4));
  } else {
    byte = static_cast<uint8_t>((byte & 0xF0) | level_value);
  }
  damage_add(canvas, x, y, 1, 1, mode, named);
  return true;
}

// **A box turned over: ink to paper and paper to ink, every level swapped with its opposite** (0.178.0). It is the one
// drawing that says "this is the thing that will answer" on this glass —a selected cell is a black block, not a grey one—
// and it is a primitive of the canvas and not a mode of the paint, because what has to be turned over is **what is
// already there**: a picture with its greys, a letter, the paper between them. The old project did exactly this with the
// rectangle of its selected cell (`invertRoundRect`), and that is why its icons seemed to float on the block: the icon's
// own white paper became the black of the block instead of a white box on top of it (docs/30, docs/90, docs/92).
bool draw_invert(Canvas& canvas, uint16_t x, uint16_t y, uint16_t w, uint16_t h,
                 hal::UpdateMode mode, bool named = false) {
  if (canvas.bits == nullptr || w == 0 || h == 0) return false;
  int32_t cx = x;
  int32_t cy = y;
  int32_t cw = w;
  int32_t ch = h;
  if (!clip_to_redraw(canvas, cx, cy, cw, ch)) return true;
  if (cx >= canvas.width || cy >= canvas.height) return false;
  if (cx + cw > canvas.width) cw = canvas.width - cx;
  if (cy + ch > canvas.height) ch = canvas.height - cy;
  if (cw <= 0 || ch <= 0) return true;
  for (int32_t row = 0; row < ch; ++row) {
    uint8_t* line = canvas.bits + static_cast<uint32_t>(cy + row) * canvas.stride;
    for (int32_t column = 0; column < cw; ++column) {
      const int32_t at = cx + column;
      // The two pixels of a byte are two nibbles and each one is its own opposite: no nibble is shared, so a byte at a
      // time is a byte that can be turned over whole.
      uint8_t& byte = line[at / 2];
      if ((at & 1) == 0) {
        byte = static_cast<uint8_t>((byte & 0x0F) | ((15 - (byte >> 4)) << 4));
      } else {
        byte = static_cast<uint8_t>((byte & 0xF0) | (15 - (byte & 0x0F)));
      }
    }
  }
  // **The ink of the box is what it was, one level swapped for another**, so nothing is noted in the book of the levels:
  // that book answers "is this page one ink" for a wash, and a turn-over is every level of the palette at once.
  damage_add(canvas, static_cast<uint16_t>(cx), static_cast<uint16_t>(cy), static_cast<uint16_t>(cw),
             static_cast<uint16_t>(ch), mode, named);
  return true;
}

// **A picture on a canvas**: the rows of the file land where the app put them, scaled as it asked, cut to the
// canvas and to what the control owes. It is the same copy a glyph gets and the same packing, which is why a
// picture costs no conversion at all (docs/30, docs/50).
struct ImageSilhouette;

struct ImagePlace {
  Canvas* canvas = nullptr;
  // The rectangle the picture occupies on the canvas, before any cut (docs/30).
  int32_t x = 0;
  int32_t y = 0;
  int32_t w = 0;
  int32_t h = 0;
  // What of it may be written: the canvas, the frame of the control and what it owes (docs/90).
  int32_t clip_x0 = 0;
  int32_t clip_y0 = 0;
  int32_t clip_x1 = 0;
  int32_t clip_y1 = 0;
  uint32_t source_w = 0;
  uint32_t source_h = 0;
  bool wrote = false;
  // **The mask of the row that is being written** (0.169.0), one nibble a pixel and `nullptr` when the app did not ask for one:
  // `15` is a pixel of the picture and `0` is a place the picture leaves alone, which is kept as the canvas had it.
  // **The cache of decoded images stores the same mask in one bit a pixel** (1.1.94), MSB first, so a cached
  // sprite costs a quarter of the memory of the nibble row and `image_row` can read both.
  const uint8_t* alpha = nullptr;
  bool alpha_bits = false;
  bool alpha_skips = true;
  // **The entity silhouette stream** (1.1.98): rows of opacity flow into a bounded window while the picture is
  // drawn, so the ring is painted without a full-image mask or dilated copy.
  ImageSilhouette* sil = nullptr;
};

const uint8_t kSilhouetteMaxRadius = 5;

inline void silhouette_set(uint8_t* row, int32_t x) {
  row[x >> 3] = static_cast<uint8_t>(row[x >> 3] | (1u << (x & 7)));
}

inline bool silhouette_test(const uint8_t* row, int32_t x) {
  return ((row[x >> 3] >> (x & 7)) & 1u) != 0;
}

// **A row-window silhouette** (1.1.98): the opacity rows and their horizontal dilation live in a ring of
// `2 * radius + 1` rows, independent of the height of the picture. The scratch is a small no-relief block;
// when it cannot be had, a cached picture falls back to the direct ring scan.
struct ImageSilhouette {
  Canvas* canvas = nullptr;
  int32_t x = 0;
  int32_t y = 0;
  int32_t w = 0;
  int32_t h = 0;
  int32_t clip_x0 = 0;
  int32_t clip_y0 = 0;
  int32_t clip_x1 = 0;
  int32_t clip_y1 = 0;
  uint8_t radius = 0;
  uint8_t level = 0;
  uint16_t window = 0;
  uint16_t orig_stride = 0;
  uint16_t hdil_stride = 0;
  uint8_t* block = nullptr;
  uint8_t* orig = nullptr;
  uint8_t* hdil = nullptr;
  uint8_t* out = nullptr;
  int32_t pending_y = -1;
  int32_t fed = 0;
  bool painted = false;
  bool active = false;
};

bool silhouette_start(ImageSilhouette& s, Canvas& canvas, int32_t x, int32_t y, int32_t w, int32_t h,
                      int32_t clip_x0, int32_t clip_y0, int32_t clip_x1, int32_t clip_y1, uint8_t radius,
                      uint8_t level) {
  s = ImageSilhouette{};
  if (radius == 0 || w <= 0 || h <= 0 || radius > kSilhouetteMaxRadius) return false;
  s.canvas = &canvas;
  s.x = x;
  s.y = y;
  s.w = w;
  s.h = h;
  s.clip_x0 = clip_x0;
  s.clip_y0 = clip_y0;
  s.clip_x1 = clip_x1;
  s.clip_y1 = clip_y1;
  s.radius = radius;
  s.level = level;
  s.window = static_cast<uint16_t>(2 * radius + 1);
  const size_t mask_stride = (static_cast<size_t>(w) + 7u) / 8u;
  const size_t out_stride = (static_cast<size_t>(w) + 2u * radius + 7u) / 8u;
  const size_t total = static_cast<size_t>(s.window) * (mask_stride + out_stride) + out_stride;
  if (total > 64u * 1024u) return false;
  {
    meter::Scope scope(meter::kExtraAlloc);
    s.block = static_cast<uint8_t*>(pal::extra_memory().try_allocate(total, true));
  }
  if (s.block == nullptr) return false;
  memset(s.block, 0, total);
  s.orig_stride = static_cast<uint16_t>(mask_stride);
  s.hdil_stride = static_cast<uint16_t>(out_stride);
  s.orig = s.block;
  s.hdil = s.orig + static_cast<size_t>(s.window) * mask_stride;
  s.out = s.hdil + static_cast<size_t>(s.window) * out_stride;
  s.active = true;
  return true;
}

void silhouette_free(ImageSilhouette& s) {
  if (s.block != nullptr) {
    {
      meter::Scope scope(meter::kExtraRelease);
      pal::extra_memory().release(s.block);
    }
  }
  const bool painted = s.painted;
  s = ImageSilhouette{};
  s.painted = painted;
}

// One output row of the ring: the vertical OR of the window's horizontal dilations, painted after skipping
// the opaque pixels of the center row itself.
void silhouette_emit(ImageSilhouette& s, int32_t center_y) {
  const int32_t cy = s.y + center_y;
  if (cy < s.clip_y0 || cy >= s.clip_y1) return;
  const int32_t mw = s.w + 2 * static_cast<int32_t>(s.radius);
  const uint16_t out_stride = s.hdil_stride;
  memset(s.out, 0, out_stride);
  for (uint16_t i = 0; i < s.window; ++i) {
    const uint8_t* row = s.hdil + static_cast<size_t>(i) * out_stride;
    for (int32_t b = 0; b < out_stride; ++b) s.out[b] = static_cast<uint8_t>(s.out[b] | row[b]);
  }
  if (mw & 7) s.out[out_stride - 1] = static_cast<uint8_t>(s.out[out_stride - 1] & ((1u << (mw & 7)) - 1u));
  const uint8_t* center =
      (center_y >= 0 && center_y < s.h)
          ? s.orig + static_cast<size_t>(center_y % s.window) * s.orig_stride
          : nullptr;
  Canvas& canvas = *s.canvas;
  uint8_t* bits = canvas.bits + static_cast<uint32_t>(cy) * canvas.stride;
  for (int32_t ox = 0; ox < mw; ++ox) {
    if (!silhouette_test(s.out, ox)) continue;
    const int32_t ix = ox - static_cast<int32_t>(s.radius);
    if (center != nullptr && ix >= 0 && ix < s.w && silhouette_test(center, ix)) continue;
    const int32_t cx = s.x - static_cast<int32_t>(s.radius) + ox;
    if (cx < s.clip_x0 || cx >= s.clip_x1) continue;
    uint8_t& byte = bits[cx >> 1];
    if ((cx & 1) == 0) {
      byte = static_cast<uint8_t>((byte & 0x0F) | (s.level << 4));
    } else {
      byte = static_cast<uint8_t>((byte & 0xF0) | s.level);
    }
    if (!s.painted) {
      s.painted = true;
      note_level(s.level);
    }
  }
}

void silhouette_feed_slot(ImageSilhouette& s, int32_t source_y) {
  const uint16_t idx = static_cast<uint16_t>(source_y % s.window);
  const uint8_t* src = s.orig + static_cast<size_t>(idx) * s.orig_stride;
  uint8_t* dst = s.hdil + static_cast<size_t>(idx) * s.hdil_stride;
  memset(dst, 0, s.hdil_stride);
  const int32_t r = s.radius;
  for (int32_t b = 0; b < s.orig_stride; ++b) {
    const uint8_t v = src[b];
    if (v == 0) continue;
    for (int32_t dx = -r; dx <= r; ++dx) {
      const int32_t shift = r + dx;
      const int32_t ob = b + (shift >> 3);
      const int32_t bits = shift & 7;
      if (ob < s.hdil_stride) dst[ob] = static_cast<uint8_t>(dst[ob] | (v << bits));
      if (bits != 0 && ob + 1 < s.hdil_stride) {
        dst[ob + 1] = static_cast<uint8_t>(dst[ob + 1] | (v >> (8 - bits)));
      }
    }
  }
  ++s.fed;
  silhouette_emit(s, source_y - r);
}

void silhouette_commit_pending(ImageSilhouette& s) {
  if (s.pending_y < 0) return;
  const int32_t y = s.pending_y;
  s.pending_y = -1;
  silhouette_feed_slot(s, y);
}

void silhouette_feed_zero(ImageSilhouette& s) {
  const uint16_t idx = static_cast<uint16_t>(s.fed % s.window);
  memset(s.orig + static_cast<size_t>(idx) * s.orig_stride, 0, s.orig_stride);
  silhouette_feed_slot(s, s.fed);
}

// The caller writes the opacity bits of `target_y` into the returned row. A repeated target row (scaling)
// replaces the pending row before it is committed; rows are committed in increasing target order.
uint8_t* silhouette_row_begin(ImageSilhouette& s, int32_t target_y) {
  if (!s.active || target_y < 0 || target_y >= s.h) return nullptr;
  if (s.pending_y >= 0 && target_y != s.pending_y) silhouette_commit_pending(s);
  while (s.fed < target_y) silhouette_feed_zero(s);
  s.pending_y = target_y;
  uint8_t* row = s.orig + static_cast<size_t>(target_y % s.window) * s.orig_stride;
  memset(row, 0, s.orig_stride);
  return row;
}

void silhouette_finish(ImageSilhouette& s) {
  if (!s.active) return;
  silhouette_commit_pending(s);
  while (s.fed < s.h) silhouette_feed_zero(s);
  const int32_t flush = 2 * s.radius;
  for (int32_t i = 0; i < flush; ++i) silhouette_feed_zero(s);
  s.active = false;
}

// **The row of the mask, before the colours of it** (0.169.0): it is the picture's own transparency, and a row that has no
// mask is a row that asked for none —the pointer stays where it was and nothing is read— (docs/30).
void image_mask_row(void* context, uint16_t source_y, const uint8_t* packed) {
  (void)source_y;
  static_cast<ImagePlace*>(context)->alpha = packed;
}

void image_row(void* context, uint16_t source_y, const uint8_t* packed) {
  ImagePlace& place = *static_cast<ImagePlace*>(context);
  Canvas& canvas = *place.canvas;
  const bool want_sil = place.sil != nullptr && place.sil->active;
  // **A picture drawn at its own size is a copy of rows and not a loop of pixels** (1.0.10, measured with the `map` app): the loop below
  // is sixty-five thousand divisions and branches for every tile of 256×256 —about twenty-five of the thirty milliseconds that a tile
  // took to arrive at the glass—, and a tile is already the packing the glass takes. When the columns are the source's own, the rows
  // are one to one and the row lands on an even pixel with the whole width inside the clip, the row goes whole (docs/30, docs/75).
  if (place.alpha == nullptr && place.w == static_cast<int32_t>(place.source_w) &&
      place.h == static_cast<int32_t>(place.source_h) && (place.x & 1) == 0 && place.clip_x0 <= place.x &&
      place.x + place.w <= place.clip_x1) {
    const int32_t canvas_y = place.y + static_cast<int32_t>(source_y);
    if (want_sil) {
      uint8_t* row = silhouette_row_begin(*place.sil, static_cast<int32_t>(source_y));
      if (row != nullptr) {
        memset(row, 0xFF, place.sil->orig_stride);
        if (place.w & 7) {
          row[place.sil->orig_stride - 1] = static_cast<uint8_t>(row[place.sil->orig_stride - 1] &
                                                                  ((1u << (place.w & 7)) - 1u));
        }
      }
    }
    if (canvas_y >= place.clip_y0 && canvas_y < place.clip_y1) {
      uint8_t* line = canvas.bits + static_cast<uint32_t>(canvas_y) * canvas.stride;
      memcpy(line + place.x / 2, packed, static_cast<size_t>(place.w) / 2);
      place.wrote = true;
    }
    return;
  }
  // **The nearest neighbour**: every row of the file covers the rows of the page it lands on, and every
  // pixel does the same. A page of sixteen levels has nothing better to offer, and a better filter is a
  // change of this one loop (docs/30).
  const int32_t first = static_cast<int32_t>((static_cast<int64_t>(source_y) * place.h) / place.source_h);
  int32_t last = static_cast<int32_t>((static_cast<int64_t>(source_y + 1) * place.h) / place.source_h);
  if (last <= first) last = first + 1;
  for (int32_t target = first; target < last; ++target) {
    const int32_t canvas_y = place.y + target;
    const bool inside_y = canvas_y >= place.clip_y0 && canvas_y < place.clip_y1;
    if (!inside_y && !want_sil) continue;
    uint8_t* sil_row = want_sil ? silhouette_row_begin(*place.sil, target) : nullptr;
    uint8_t* line = inside_y ? canvas.bits + static_cast<uint32_t>(canvas_y) * canvas.stride : nullptr;
    for (int32_t column = 0; column < place.w; ++column) {
      const int32_t canvas_x = place.x + column;
      const bool inside_x = inside_y && canvas_x >= place.clip_x0 && canvas_x < place.clip_x1;
      if (!inside_x && !want_sil) continue;
      const uint32_t source_x =
          static_cast<uint32_t>((static_cast<int64_t>(column) * place.source_w) / place.w);
      const uint32_t at = (source_x < place.source_w) ? source_x : place.source_w - 1;
      const uint8_t byte = packed[at / 2];
      const uint8_t level = ((at & 1) == 0) ? static_cast<uint8_t>(byte >> 4)
                                            : static_cast<uint8_t>(byte & 0x0F);
      // **A transparent pixel is not a white one** (0.169.0): it is no pixel at all, and the canvas keeps what it had there.
      // The test is the middle of the sixteen levels, because the mask is a byte of the file squeezed into a nibble;
      // the decoded-image cache keeps the same threshold in one bit a pixel.
      bool opaque = true;
      if (place.alpha != nullptr) {
        if (place.alpha_bits) {
          opaque = ((place.alpha[at / 8] >> (7 - (at & 7))) & 1u) != 0;
        } else {
          const uint8_t alpha_byte = place.alpha[at / 2];
          const uint8_t alpha = ((at & 1) == 0) ? static_cast<uint8_t>(alpha_byte >> 4)
                                                : static_cast<uint8_t>(alpha_byte & 0x0F);
          opaque = alpha >= 8;
        }
      }
      if (sil_row != nullptr && opaque) silhouette_set(sil_row, column);
      if (place.alpha != nullptr && place.alpha_skips && !opaque) continue;
      if (!inside_x) continue;
      uint8_t& target_byte = line[canvas_x / 2];
      if ((canvas_x & 1) == 0) {
        target_byte = static_cast<uint8_t>((target_byte & 0x0F) | (level << 4));
      } else {
        target_byte = static_cast<uint8_t>((target_byte & 0xF0) | level);
      }
      place.wrote = true;
    }
  }
}

// The biggest file a picture may be and the room its decoder may take: a page of a photograph is a few
// hundred kilobytes, the PSRAM of the Paper is four megabytes, and a file that is not a picture of a page is
// not a file this board reads (docs/30, docs/75).
const uint32_t kImageFileBytes = 2u << 20;
const uint32_t kImageScratchBytes = 3u << 20;

// **Decoded app pictures stay in a small LRU** (1.1.94): a sprite is a file of the app's read-only room and
// `canvas_image` decodes it on every draw; the decoded rows are four bits a pixel plus one bit of mask a pixel.
// RLE2 frames only have three states and are kept two bits a pixel, so a room of sprites fits in the same
// budget and the repeated floors no longer evict the walls that follow them (docs/30, docs/75).
const uint16_t kImageCacheEntries = 64;
const uint32_t kImageCacheBytes = 1u << 20;
const uint32_t kImageCacheEntryBytes = 64u << 10;
const uint32_t kImageCacheReserve = 192u << 10;
// **The tile packs are read whole once per app** (1.2.1): RLE2 frames cost less in the extra memory than
// the open, seek and read of the card that every cache miss paid. Several packs share one budget: 8 slots
// and 1.25 MiB with PSRAM (a room may draw from eight packs: creatures, its zone, trees, seasons, items,
// arches, bushes and benches) and 512 KiB without it (docs/75).
const uint8_t kPackCacheSlots = 8;
const uint32_t kPackPreloadBytes = 512u << 10;
const uint32_t kPackPreloadPsramBytes = 1280u << 10;

struct CachedImage {
  void* block;
  char* path;
  uint8_t* pixels;
  uint8_t* mask;
  uint32_t bytes;
  uint32_t file_size;
  int64_t file_mtime;
  uint32_t last_used;
  uint16_t width;
  uint16_t height;
  uint16_t stride;
  uint16_t mask_stride;
  uint32_t pack_generation;
  bool compact;
};

struct CachedPack {
  void* block;
  uint32_t bytes;
  uint32_t arena_at;   // the offset of the pack inside the arena, when it was carved out of it
  bool in_arena;
  uint32_t last_used;
  uint64_t path_hash;
  uint32_t generation;
  int64_t mtime;
};

CachedPack g_cached_packs[kPackCacheSlots] = {};

uint32_t g_cached_pack_bytes = 0;
uint32_t g_cached_pack_tick = 0;
uint32_t g_pack_generation = 0;
uint64_t g_pack_in_use = 0;

// **The arena of the packs** (25/12/2026, docs/75): a long run fragments the extra memory —the Lua machine asks
// every one of its blocks there, however small— and a pack of six hundred kilobytes no longer finds one piece
// of its size with megabytes free. The whole budget is asked once, when the first pack is preloaded, and the
// slots are carved out of it: a pack of the biggest size fits while the arena is there, and the relief gives
// the arena back whole when it is not in use.
const uint32_t kNotInArena = 0xFFFFFFFFu;
const uint32_t kArenaAlign = 16;
struct PackArena {
  uint8_t* base = nullptr;
  uint32_t bytes = 0;
};
PackArena g_pack_arena;

// The extra memory on a board that has it, the ordinary door on the one that does not: a board whose own RAM
// cannot hold half a megabyte has no arena at all, and asks pack by pack as it did.
bool pack_arena_open(uint32_t budget, bool extra) {
  if (g_pack_arena.base != nullptr) return true;
  void* block = nullptr;
  {
    meter::Scope scope(meter::kExtraAlloc);
    block = extra ? pal::extra_memory().allocate_in_the_extra(budget)
                  : pal::extra_memory().allocate(budget, true);
  }
  if (block == nullptr) return false;
  g_pack_arena.base = static_cast<uint8_t*>(block);
  g_pack_arena.bytes = budget;
  return true;
}

// **Only when no pack lives in it**: a draw that is reading a pack holds a slot with its bytes inside the arena,
// so an arena with any slot taken is not given back.
void pack_arena_close() {
  if (g_pack_arena.base == nullptr) return;
  for (uint8_t i = 0; i < kPackCacheSlots; ++i) {
    if (g_cached_packs[i].block != nullptr) return;
  }
  {
    meter::Scope scope(meter::kExtraRelease);
    pal::extra_memory().release(g_pack_arena.base);
  }
  g_pack_arena = PackArena{};
}

uint32_t pack_arena_round(uint32_t bytes) { return (bytes + kArenaAlign - 1u) & ~(kArenaAlign - 1u); }

// **The first hole of the arena that holds the pack**: the pieces of the live slots, sorted by their offset (at
// most eight), and the air between them.
uint32_t pack_arena_room(uint32_t bytes) {
  const uint32_t size = pack_arena_round(bytes);
  uint32_t starts[kPackCacheSlots] = {};
  uint32_t ends[kPackCacheSlots] = {};
  uint8_t pieces = 0;
  for (uint8_t i = 0; i < kPackCacheSlots; ++i) {
    const CachedPack& slot = g_cached_packs[i];
    if (slot.block == nullptr || !slot.in_arena) continue;
    starts[pieces] = slot.arena_at;
    ends[pieces] = slot.arena_at + pack_arena_round(slot.bytes);
    ++pieces;
  }
  for (uint8_t i = 1; i < pieces; ++i) {
    const uint32_t start = starts[i], end = ends[i];
    int8_t at = static_cast<int8_t>(i) - 1;
    while (at >= 0 && starts[at] > start) {
      starts[at + 1] = starts[at];
      ends[at + 1] = ends[at];
      --at;
    }
    starts[at + 1] = start;
    ends[at + 1] = end;
  }
  uint32_t from = 0;
  for (uint8_t i = 0; i < pieces; ++i) {
    if (starts[i] >= from + size) break;
    if (ends[i] > from) from = ends[i];
  }
  if (from + size < from || from + size > g_pack_arena.bytes) return kNotInArena;
  return from;
}
// **A decoded sprite of a pack belongs to the life of the slot that holds it** (docs/30, docs/75).
void image_cache_drop_pack(uint32_t generation);
// **A failed pack is remembered in its own short list** (docs/75): it never takes a pack slot, so a
// failure is still remembered when all four slots hold packs, and a failure never evicts a cached pack.
const uint8_t kPackFailureSlots = 4;
uint64_t g_pack_failures[kPackFailureSlots] = {};
uint8_t g_pack_failure_next = 0;

uint64_t pack_path_hash(const char* path) {
  uint64_t value = 14695981039346656037ULL;
  for (const unsigned char* at = reinterpret_cast<const unsigned char*>(path); *at != '\0'; ++at) {
    value ^= *at;
    value *= 1099511628211ULL;
  }
  return (value == 0) ? 1u : value;
}

bool pack_cache_failed(uint64_t hash) {
  for (uint8_t i = 0; i < kPackFailureSlots; ++i) {
    if (g_pack_failures[i] == hash) return true;
  }
  return false;
}

// **The pack whose bytes a draw is reading must survive the relief** (docs/75).
struct PackInUse {
  uint64_t previous = 0;
  explicit PackInUse(const char* full) : previous(g_pack_in_use) {
    if (full != nullptr) g_pack_in_use = pack_path_hash(full);
  }
  ~PackInUse() { g_pack_in_use = previous; }
};

void pack_slot_release(CachedPack& slot) {
  const uint32_t generation = slot.generation;
  if (slot.block != nullptr) {
    if (!slot.in_arena) {
      meter::Scope scope(meter::kExtraRelease);
      pal::extra_memory().release(slot.block);
    }
    if (g_cached_pack_bytes >= slot.bytes) {
      g_cached_pack_bytes -= slot.bytes;
    } else {
      g_cached_pack_bytes = 0;
    }
  }
  slot = CachedPack{};
  if (generation != 0) image_cache_drop_pack(generation);
}

// **The slot of a pack that is already in memory, without reading the card**: a sprite of that pack
// asks neither the card's stat nor a read (docs/30).
CachedPack* pack_cached_slot(const char* full) {
  if (full == nullptr) return nullptr;
  const uint64_t hash = pack_path_hash(full);
  for (uint8_t i = 0; i < kPackCacheSlots; ++i) {
    CachedPack& slot = g_cached_packs[i];
    if (slot.block == nullptr || slot.path_hash != hash) continue;
    slot.last_used = ++g_cached_pack_tick;
    return &slot;
  }
  return nullptr;
}

uint8_t pack_cache_free_slot() {
  uint8_t oldest = kPackCacheSlots;
  for (uint8_t i = 0; i < kPackCacheSlots; ++i) {
    const CachedPack& slot = g_cached_packs[i];
    if (slot.block != nullptr) continue;
    if (slot.path_hash == 0) return i;
    if (oldest == kPackCacheSlots || slot.last_used < g_cached_packs[oldest].last_used) oldest = i;
  }
  return oldest;
}

uint8_t pack_cache_lru_slot() {
  uint8_t victim = kPackCacheSlots;
  for (uint8_t i = 0; i < kPackCacheSlots; ++i) {
    const CachedPack& slot = g_cached_packs[i];
    if (slot.block == nullptr) continue;
    if (victim == kPackCacheSlots || slot.last_used < g_cached_packs[victim].last_used) victim = i;
  }
  return victim;
}

bool pack_cache_evict_one() {
  const uint8_t victim = pack_cache_lru_slot();
  if (victim == kPackCacheSlots) return false;
  pack_slot_release(g_cached_packs[victim]);
  return true;
}

void pack_cache_record_failure(uint64_t hash) {
  // **A failure is remembered only where no pack lives**: the list above is separate from the pack
  // slots, so a cached pack that works is never lost to the negative entry of one that does not.
  for (uint8_t i = 0; i < kPackFailureSlots; ++i) {
    if (g_pack_failures[i] == hash) return;
  }
  g_pack_failures[g_pack_failure_next] = hash;
  g_pack_failure_next = static_cast<uint8_t>((g_pack_failure_next + 1) % kPackFailureSlots);
}

bool pack_cache_have_room(size_t real) {
  const pal::MemoryLeft left = pal::memory_left(true, false);
  if (!left.counted) return true;
  return left.free_bytes >= real + kImageCacheReserve;
}

// `real` is what the ask takes from the board's memory: zero for a pack carved out of the arena, which is
// already held by the cache and so does not ask the free bytes of anything.
void pack_cache_make_room(size_t size, size_t budget, size_t real) {
  while (g_cached_pack_bytes + size > budget || (real > 0 && !pack_cache_have_room(real))) {
    if (!pack_cache_evict_one()) return;
  }
}

void pack_release() {
  for (uint8_t i = 0; i < kPackCacheSlots; ++i) pack_slot_release(g_cached_packs[i]);
  for (uint8_t i = 0; i < kPackFailureSlots; ++i) g_pack_failures[i] = 0;
  g_pack_failure_next = 0;
  g_cached_pack_bytes = 0;
  g_cached_pack_tick = 0;
  pack_arena_close();
}

CachedImage g_cached_images[kImageCacheEntries] = {};
uint32_t g_cached_image_bytes = 0;
uint32_t g_cached_image_tick = 0;
uint16_t g_cached_image_last = kImageCacheEntries;

void image_cache_release(CachedImage& image) {
  if (image.block != nullptr) {
    {
      meter::Scope scope(meter::kExtraRelease);
      pal::extra_memory().release(image.block);
    }
    if (g_cached_image_bytes >= image.bytes) {
      g_cached_image_bytes -= image.bytes;
    } else {
      g_cached_image_bytes = 0;
    }
  }
  image = CachedImage{};
}

void image_cache_drop_pack(uint32_t generation) {
  if (generation == 0) return;
  for (uint16_t i = 0; i < kImageCacheEntries; ++i) {
    CachedImage& image = g_cached_images[i];
    if (image.block != nullptr && image.pack_generation == generation) image_cache_release(image);
  }
  g_cached_image_last = kImageCacheEntries;
}

void release_images() {
  for (uint16_t i = 0; i < kImageCacheEntries; ++i) image_cache_release(g_cached_images[i]);
  g_cached_image_tick = 0;
  g_cached_image_last = kImageCacheEntries;
  pack_release();
}

CachedImage* image_cache_lru() {
  CachedImage* victim = nullptr;
  for (uint16_t i = 0; i < kImageCacheEntries; ++i) {
    CachedImage& image = g_cached_images[i];
    if (image.block == nullptr) continue;
    if (victim == nullptr || image.last_used < victim->last_used) victim = &image;
  }
  return victim;
}

bool image_cache_evict_one() {
  CachedImage* victim = image_cache_lru();
  if (victim == nullptr) return false;
  image_cache_release(*victim);
  return true;
}

CachedImage* image_cache_take(size_t bytes) {
  if (bytes == 0 || bytes > kImageCacheBytes || bytes > kImageCacheEntryBytes) return nullptr;
  while (g_cached_image_bytes + bytes > kImageCacheBytes) {
    if (!image_cache_evict_one()) return nullptr;
  }
  for (;;) {
    bool free_slot = false;
    for (uint16_t i = 0; i < kImageCacheEntries; ++i) {
      if (g_cached_images[i].block == nullptr) {
        free_slot = true;
        break;
      }
    }
    if (free_slot) break;
    if (!image_cache_evict_one()) return nullptr;
  }
  // **A decoded picture never evicts a preloaded pack**: the bytes being decoded may live in that pack, and a
  // whole pack is worth more than one cached picture. When old pictures cannot make the room, the picture is
  // decoded and drawn without being kept.
  for (;;) {
    const pal::MemoryLeft left = pal::memory_left(true, false);
    if (!left.counted || left.free_bytes >= bytes + kImageCacheReserve) break;
    if (!image_cache_evict_one()) return nullptr;
  }
  for (uint16_t i = 0; i < kImageCacheEntries; ++i) {
    if (g_cached_images[i].block == nullptr) return &g_cached_images[i];
  }
  return nullptr;
}

bool image_cache_path(const char* full) {
  return full != nullptr && strncmp(full, "/apps/", 6) == 0;
}

// **A picture of a pack is checked against its slot; one of the app room against its file**: a pack
// sprite with the slot gone falls back to the size and time of the pack file that the stat gave.
CachedImage* image_cache_lookup(const char* full, const hal::Stat* info, uint32_t pack_generation = 0) {
  const auto matches = [&](CachedImage& image) -> bool {
    if (pack_generation != 0) return image.pack_generation == pack_generation;
    return info == nullptr || (image.file_size == info->size && image.file_mtime == info->mtime);
  };
  if (g_cached_image_last < kImageCacheEntries) {
    CachedImage& image = g_cached_images[g_cached_image_last];
    if (image.block != nullptr && strcmp(image.path, full) == 0) {
      if (!matches(image)) {
        image_cache_release(image);
        return nullptr;
      }
      image.last_used = ++g_cached_image_tick;
      return &image;
    }
  }
  for (uint16_t i = 0; i < kImageCacheEntries; ++i) {
    CachedImage& image = g_cached_images[i];
    if (image.block == nullptr || strcmp(image.path, full) != 0) continue;
    if (!matches(image)) {
      image_cache_release(image);
      return nullptr;
    }
    g_cached_image_last = i;
    image.last_used = ++g_cached_image_tick;
    return &image;
  }
  return nullptr;
}

uint8_t compact_code(const uint8_t* row, uint32_t x) {
  return static_cast<uint8_t>((row[x >> 2] >> (6u - 2u * (x & 3u))) & 3u);
}

// **Two pixels of a compact row at a time**: the high nibble of a source byte is the pair on the
// left and the low nibble the pair on the right; the tables give the canvas nibble masks for each
// of the sixteen pairs (code 0 transparent, 1 ink, 2 paper).
const uint8_t kCompactMask[16] = {0x00, 0x0F, 0x0F, 0x0F, 0xF0, 0xFF, 0xFF, 0xFF,
                                  0xF0, 0xFF, 0xFF, 0xFF, 0xF0, 0xFF, 0xFF, 0xFF};
const uint8_t kCompactSet[16] = {0x00, 0x00, 0x0F, 0x0F, 0x00, 0x00, 0x0F, 0x0F,
                                 0xF0, 0xF0, 0xFF, 0xFF, 0xF0, 0xF0, 0xFF, 0xFF};
const uint8_t kCompactPaper[16] = {0xFF, 0xF0, 0xFF, 0xFF, 0x0F, 0x00, 0x0F, 0x0F,
                                   0xFF, 0xF0, 0xFF, 0xFF, 0xFF, 0xF0, 0xFF, 0xFF};

void image_cache_draw_compact(CachedImage& image, ImagePlace& place, bool mask) {
  if (place.canvas == nullptr || image.width == 0 || image.height == 0) return;
  Canvas& canvas = *place.canvas;
  const bool same_size = place.w == static_cast<int32_t>(image.width) &&
                         place.h == static_cast<int32_t>(image.height);
  const bool whole_rows = same_size && (place.x & 1) == 0 && place.clip_x0 <= place.x &&
                          place.x + place.w <= place.clip_x1;
  if (whole_rows && (place.w & 3) == 0) {
    for (uint16_t y = 0; y < image.height; ++y) {
      const int32_t canvas_y = place.y + static_cast<int32_t>(y);
      if (canvas_y < place.clip_y0 || canvas_y >= place.clip_y1) continue;
      const uint8_t* source = image.pixels + static_cast<size_t>(y) * image.stride;
      uint8_t* line = canvas.bits + static_cast<uint32_t>(canvas_y) * canvas.stride + place.x / 2;
      for (int32_t x = 0; x < place.w; x += 4) {
        const uint8_t source_byte = source[x >> 2];
        const uint8_t left = static_cast<uint8_t>(source_byte >> 4);
        const uint8_t right = static_cast<uint8_t>(source_byte & 0x0F);
        if (mask) {
          const uint8_t left_mask = kCompactMask[left];
          const uint8_t right_mask = kCompactMask[right];
          if (left_mask != 0) {
            line[x >> 1] = static_cast<uint8_t>((line[x >> 1] & ~left_mask) | kCompactSet[left]);
            place.wrote = true;
          }
          if (right_mask != 0) {
            line[(x >> 1) + 1] =
                static_cast<uint8_t>((line[(x >> 1) + 1] & ~right_mask) | kCompactSet[right]);
            place.wrote = true;
          }
        } else {
          line[x >> 1] = kCompactPaper[left];
          line[(x >> 1) + 1] = kCompactPaper[right];
          place.wrote = true;
        }
      }
    }
    return;
  }
  if (whole_rows) {
    for (uint16_t y = 0; y < image.height; ++y) {
      const int32_t canvas_y = place.y + static_cast<int32_t>(y);
      if (canvas_y < place.clip_y0 || canvas_y >= place.clip_y1) continue;
      const uint8_t* source = image.pixels + static_cast<size_t>(y) * image.stride;
      uint8_t* line = canvas.bits + static_cast<uint32_t>(canvas_y) * canvas.stride;
      const int32_t start = place.x / 2;
      for (int32_t x = 0; x < place.w; x += 2) {
        const uint8_t first_code = compact_code(source, static_cast<uint32_t>(x));
        uint8_t& byte = line[start + (x >> 1)];
        if (!mask || first_code != 0) {
          const uint8_t level = (first_code == 1) ? 0 : 15;
          byte = static_cast<uint8_t>((byte & 0x0F) | (level << 4));
          place.wrote = true;
        }
        if (x + 1 < place.w) {
          const uint8_t second_code = compact_code(source, static_cast<uint32_t>(x + 1));
          if (!mask || second_code != 0) {
            const uint8_t level = (second_code == 1) ? 0 : 15;
            byte = static_cast<uint8_t>((byte & 0xF0) | level);
            place.wrote = true;
          }
        }
      }
    }
    return;
  }
  for (uint16_t source_y = 0; source_y < image.height; ++source_y) {
    const uint8_t* source = image.pixels + static_cast<size_t>(source_y) * image.stride;
    const int32_t first = static_cast<int32_t>((static_cast<int64_t>(source_y) * place.h) / place.source_h);
    int32_t last = static_cast<int32_t>((static_cast<int64_t>(source_y + 1) * place.h) / place.source_h);
    if (last <= first) last = first + 1;
    for (int32_t target = first; target < last; ++target) {
      const int32_t canvas_y = place.y + target;
      if (canvas_y < place.clip_y0 || canvas_y >= place.clip_y1) continue;
      uint8_t* line = canvas.bits + static_cast<uint32_t>(canvas_y) * canvas.stride;
      for (int32_t column = 0; column < place.w; ++column) {
        const int32_t canvas_x = place.x + column;
        if (canvas_x < place.clip_x0 || canvas_x >= place.clip_x1) continue;
        uint32_t at = static_cast<uint32_t>(column);
        if (!same_size) at = static_cast<uint32_t>((static_cast<int64_t>(column) * place.source_w) / place.w);
        if (at >= place.source_w) at = place.source_w - 1;
        const uint8_t code = compact_code(source, at);
        if (mask && code == 0) continue;
        const uint8_t level = (code == 1) ? 0 : 15;
        uint8_t& target_byte = line[canvas_x / 2];
        if ((canvas_x & 1) == 0) {
          target_byte = static_cast<uint8_t>((target_byte & 0x0F) | (level << 4));
        } else {
          target_byte = static_cast<uint8_t>((target_byte & 0xF0) | level);
        }
        place.wrote = true;
      }
    }
  }
}

// **The opacity of a cached picture in target coordinates** (1.1.98): compact RLE2 codes are opaque
// when they are not transparent, and the other cached formats carry their one-bit mask (MSB first).
uint32_t cached_source_x(const CachedImage& image, const ImagePlace& place, int32_t tx) {
  uint32_t sx = static_cast<uint32_t>((static_cast<int64_t>(tx) * image.width) / place.w);
  return (sx < image.width) ? sx : image.width - 1;
}

uint32_t cached_source_y(const CachedImage& image, const ImagePlace& place, int32_t ty) {
  const int64_t scaled = (static_cast<int64_t>(ty) + 1) * image.height - 1;
  uint32_t sy = static_cast<uint32_t>(scaled / place.h);
  return (sy < image.height) ? sy : image.height - 1;
}

bool cached_opacity(const CachedImage& image, const ImagePlace& place, int32_t tx, int32_t ty) {
  if (tx < 0 || tx >= place.w || ty < 0 || ty >= place.h || image.width == 0 || image.height == 0) return false;
  const uint32_t sx = cached_source_x(image, place, tx);
  const uint32_t sy = cached_source_y(image, place, ty);
  if (image.compact) {
    return compact_code(image.pixels + static_cast<size_t>(sy) * image.stride, sx) != 0;
  }
  const uint8_t byte = image.mask[static_cast<size_t>(sy) * image.mask_stride + (sx >> 3)];
  return ((byte >> (7 - (sx & 7))) & 1u) != 0;
}

// **The silhouette rows of a compact cached picture**: the mask is read from the cache without copying it.
void image_cache_silhouette_compact(const CachedImage& image, const ImagePlace& place, ImageSilhouette& sil) {
  if (!sil.active || image.width == 0 || image.height == 0) return;
  for (int32_t ty = 0; ty < place.h; ++ty) {
    uint8_t* row = silhouette_row_begin(sil, ty);
    if (row == nullptr) continue;
    const uint32_t sy = cached_source_y(image, place, ty);
    const uint8_t* source = image.pixels + static_cast<size_t>(sy) * image.stride;
    for (int32_t tx = 0; tx < place.w; ++tx) {
      const uint32_t sx = cached_source_x(image, place, tx);
      if (compact_code(source, sx) != 0) silhouette_set(row, tx);
    }
  }
}

// **The fallback without a row window** (1.1.98): if the small scratch cannot be allocated, a cached
// picture still gets its ring by scanning the cache directly. It is slower and only used when needed.
bool silhouette_paint_cached_direct(const CachedImage& image, ImagePlace& place, uint8_t radius, uint8_t level) {
  if (place.canvas == nullptr || radius == 0 || image.width == 0 || image.height == 0) return false;
  const int32_t w = place.w;
  const int32_t h = place.h;
  if (w <= 0 || h <= 0) return false;
  const int32_t r = radius;
  Canvas& canvas = *place.canvas;
  bool painted = false;
  for (int32_t iy = -r; iy < h + r; ++iy) {
    const int32_t cy = place.y + iy;
    if (cy < place.clip_y0 || cy >= place.clip_y1) continue;
    uint8_t* bits = canvas.bits + static_cast<uint32_t>(cy) * canvas.stride;
    const int32_t y0 = (iy - r < 0) ? 0 : iy - r;
    const int32_t y1 = (iy + r >= h) ? h - 1 : iy + r;
    for (int32_t ox = 0; ox < w + 2 * r; ++ox) {
      const int32_t ix = ox - r;
      const int32_t cx = place.x - r + ox;
      if (cx < place.clip_x0 || cx >= place.clip_x1) continue;
      if (iy >= 0 && iy < h && ix >= 0 && ix < w && cached_opacity(image, place, ix, iy)) continue;
      const int32_t x0 = (ix - r < 0) ? 0 : ix - r;
      const int32_t x1 = (ix + r >= w) ? w - 1 : ix + r;
      bool near = false;
      for (int32_t yy = y0; yy <= y1 && !near; ++yy) {
        for (int32_t xx = x0; xx <= x1; ++xx) {
          if (cached_opacity(image, place, xx, yy)) {
            near = true;
            break;
          }
        }
      }
      if (!near) continue;
      uint8_t& byte = bits[cx >> 1];
      if ((cx & 1) == 0) {
        byte = static_cast<uint8_t>((byte & 0x0F) | (level << 4));
      } else {
        byte = static_cast<uint8_t>((byte & 0xF0) | level);
      }
      painted = true;
    }
  }
  if (painted) note_level(level);
  return painted;
}

void image_cache_draw(CachedImage& image, ImagePlace& place, bool mask) {
  if (image.compact) {
    image_cache_draw_compact(image, place, mask);
    if (place.sil != nullptr && place.sil->active) image_cache_silhouette_compact(image, place, *place.sil);
    return;
  }
  for (uint16_t y = 0; y < image.height; ++y) {
    const bool want_mask = mask || (place.sil != nullptr && place.sil->active);
    place.alpha = want_mask ? image.mask + static_cast<size_t>(y) * image.mask_stride : nullptr;
    place.alpha_bits = want_mask;
    image_row(&place, y, image.pixels + static_cast<size_t>(y) * image.stride);
  }
}

struct ImageCacheFill {
  uint8_t* pixels;
  uint8_t* mask;
  uint16_t width;
  uint16_t height;
  uint16_t stride;
  uint16_t mask_stride;
  ImagePlace* place;
  bool wants_mask;
  bool compact;
  const uint8_t* alpha_row;
};

void image_cache_mask_row(void* context, uint16_t y, const uint8_t* packed) {
  ImageCacheFill& fill = *static_cast<ImageCacheFill*>(context);
  fill.alpha_row = packed;
  if (fill.wants_mask && fill.place != nullptr) fill.place->alpha = packed;
  if (fill.mask == nullptr || y >= fill.height) return;
  uint8_t* row = fill.mask + static_cast<size_t>(y) * fill.mask_stride;
  for (uint16_t x = 0; x < fill.width; ++x) {
    const uint8_t byte = packed[x / 2];
    const uint8_t alpha = ((x & 1) == 0) ? static_cast<uint8_t>(byte >> 4)
                                         : static_cast<uint8_t>(byte & 0x0F);
    const uint8_t bit = static_cast<uint8_t>(1u << (7 - (x & 7)));
    if (alpha >= 8) {
      row[x / 8] = static_cast<uint8_t>(row[x / 8] | bit);
    } else {
      row[x / 8] = static_cast<uint8_t>(row[x / 8] & ~bit);
    }
  }
}

void image_cache_fill_row(void* context, uint16_t y, const uint8_t* packed) {
  ImageCacheFill& fill = *static_cast<ImageCacheFill*>(context);
  if (y < fill.height) {
    uint8_t* row = fill.pixels + static_cast<size_t>(y) * fill.stride;
    if (fill.compact) {
      memset(row, 0, fill.stride);
      for (uint16_t x = 0; x < fill.width; ++x) {
        if (fill.alpha_row != nullptr) {
          const uint8_t mask_byte = fill.alpha_row[x / 2];
          const uint8_t alpha = ((x & 1) == 0) ? static_cast<uint8_t>(mask_byte >> 4)
                                               : static_cast<uint8_t>(mask_byte & 0x0F);
          if (alpha < 8) continue;
        }
        const uint8_t colour_byte = packed[x / 2];
        const uint8_t level = ((x & 1) == 0) ? static_cast<uint8_t>(colour_byte >> 4)
                                             : static_cast<uint8_t>(colour_byte & 0x0F);
        const uint8_t code = (level < 8) ? 1 : 2;
        row[x >> 2] = static_cast<uint8_t>(row[x >> 2] | (code << (6u - 2u * (x & 3u))));
      }
    } else {
      memcpy(row, packed, fill.stride);
    }
  }
  if (fill.place != nullptr) image_row(fill.place, y, packed);
  fill.alpha_row = nullptr;
}

// **The mark of a key, drawn outside and brought in as a picture** (0.185.1): the five marks of the card of the bar —the
// arrow, the cross, the wheel, the circle that starts again and the switch— are **drawings** and not a table of lines in this
// file: `tools/iconart.py` makes them the way the paper project made its icons, in a box of 448 reduced in one pass, and the
// kernel reads `/res/icons/<name>.png` and writes it in the face of the key. **The levels of the file are mapped to the face
// of the key**: the paper of the drawing is the paper of the key and its ink is the ink —or the two the other way round, which
// is a key with the finger on it—, so a mark stays readable when the key turns over and the artwork can carry the greys of the
// panel without knowing which state it is drawn in (docs/30, docs/45, docs/92).
struct IconPlace {
  Canvas* canvas = nullptr;
  int32_t x = 0;
  int32_t y = 0;
  int32_t w = 0;
  int32_t h = 0;
  uint32_t source_w = 0;
  uint32_t source_h = 0;
  uint8_t paper = 15;
  uint8_t ink = 0;
};

void icon_row(void* context, uint16_t source_y, const uint8_t* packed) {
  IconPlace& place = *static_cast<IconPlace*>(context);
  if (place.canvas == nullptr || place.source_h == 0 || place.source_w == 0) return;
  const int32_t first =
      static_cast<int32_t>((static_cast<int64_t>(source_y) * place.h) / place.source_h);
  int32_t last = static_cast<int32_t>((static_cast<int64_t>(source_y + 1) * place.h) / place.source_h);
  if (last <= first) last = first + 1;
  for (int32_t target = first; target < last; ++target) {
    for (int32_t column = 0; column < place.w; ++column) {
      const uint32_t source_x =
          static_cast<uint32_t>((static_cast<int64_t>(column) * place.source_w) / place.w);
      const uint32_t at = (source_x < place.source_w) ? source_x : place.source_w - 1;
      const uint8_t byte = packed[at / 2];
      const uint8_t level = ((at & 1) == 0) ? static_cast<uint8_t>(byte >> 4)
                                            : static_cast<uint8_t>(byte & 0x0F);
      // **The paper of the drawing is the face of the key** (15 in the file is the face, 0 is the mark): the two ends are the
      // face's own and everything between them keeps the drawing's greys (docs/30).
      const int32_t mapped = static_cast<int32_t>(place.paper) +
                             static_cast<int32_t>(15 - level) *
                                 (static_cast<int32_t>(place.ink) - static_cast<int32_t>(place.paper)) / 15;
      put_pixel(*place.canvas, place.x + column, place.y + target,
                static_cast<uint8_t>((mapped < 0) ? 0 : ((mapped > 15) ? 15 : mapped)));
    }
  }
}

// **The picture of a mark on a canvas, or false when there is no such file**: the folder of the drawings of the system is
// `/res/icons`, it is read with the decoder every picture of this board is read with, and a board that does not carry it keeps
// the mark the kernel draws with its own primitives (`draw_icon`) —a key with no picture is a key with the drawing this system
// had, and not a key with a hole in it— (docs/30, docs/45).
bool picture_of_a_mark(Canvas& view, const char* name, int32_t x, int32_t y, int32_t w, int32_t h, uint8_t paper,
                       uint8_t ink, hal::UpdateMode mode) {
  pal::MemoryTag who_asks(pal::kMemoryUi, shell::app_id());
  if (name == nullptr || name[0] == '\0' || w <= 0 || h <= 0) return false;
  // **The mark is square and does not stretch** (0.185.3): the five pictures are a square of 64 and the box they are given is not
  // always one —the top of a key with a word under it is as wide as the key—, so what is drawn is the **biggest square that
  // fits**, centred. A mark stretched to the width of a key is a gear that is an oval, which is a drawing nobody made.
  const int32_t side = (w < h) ? w : h;
  x += (w - side) / 2;
  y += (h - side) / 2;
  w = side;
  h = side;
  char path[64];
  snprintf(path, sizeof(path), "/res/icons/%s.png", name);
  hal::Stat info;
  if (!vfs::stat(path, info) || info.type != hal::NodeType::kFile || info.size == 0 ||
      info.size > kImageFileBytes) {
    return false;
  }
  void* block = nullptr;
  {
    meter::Scope scope(meter::kExtraAlloc);
    block = pal::extra_memory().allocate(static_cast<size_t>(info.size) + 1, true);
  }
  if (block == nullptr) return false;
  size_t read = 0;
  const uint8_t* data = static_cast<const uint8_t*>(block);
  if (!vfs::read_file(path, static_cast<char*>(block), static_cast<size_t>(info.size), read) ||
      read != static_cast<size_t>(info.size)) {
    pal::extra_memory().release(block);
    return false;
  }
  img::Info picture;
  bool ok = img::read_info(data, static_cast<uint32_t>(read), picture) == img::kOk && picture.width > 0 &&
            picture.height > 0;
  void* scratch = nullptr;
  if (ok) {
    const uint32_t scratch_bytes = img::scratch_bytes(data, static_cast<uint32_t>(read));
    if (scratch_bytes > 0) {
      meter::Scope scope(meter::kExtraAlloc);
      scratch = pal::extra_memory().allocate(scratch_bytes, true);
      if (scratch == nullptr) ok = false;
    }
    if (ok) {
      IconPlace place;
      place.canvas = &view;
      place.x = x;
      place.y = y;
      place.w = w;
      place.h = h;
      place.source_w = picture.width;
      place.source_h = picture.height;
      place.paper = paper;
      place.ink = ink;
      power::work_cpu("a picture");
      ok = img::decode(data, static_cast<uint32_t>(read), img::RowSink(icon_row, &place),
                       static_cast<uint8_t*>(scratch), scratch_bytes) == img::kOk;
      if (ok) mark_box(view, x, y, w, h, mode);
    }
  }
  if (scratch != nullptr) pal::extra_memory().release(scratch);
  pal::extra_memory().release(block);
  return ok;
}

// Why a picture could not be read, in the words a person reads, and the code an app branches on (docs/30).
const char* image_why(img::Status status, const char*& code) {
  switch (status) {
    case img::kOk:
      return nullptr;
    case img::kUnknown:
      code = "E_INVAL";  // not a picture of a family this board knows
      return "that is not a picture this board knows";
    case img::kBadData:
      code = "E_IO";  // a file that says it is a picture and is not one
      return "the picture is broken";
    case img::kUnsupported:
      code = "E_UNSUPPORTED";
      return "this board does not read that kind of picture";
    case img::kTruncated:
      code = "E_IO";
      return "the picture ends in the middle";
    case img::kNoRoom:
      code = "E_NOSPC";
      return "there is no memory for this picture";
  }
  code = "E_IO";
  return "the picture could not be read";
}

// ---- the interpreter's side ----

bool caps_for_lua(luabind::UIInfo& out) {
  const Canvas& view = root();
  if (!g_attached || view.bits == nullptr) return false;
  out.width = view.width;
  // **The height is the page and not the canvas** (0.84.0): the band of the keyboard is the system's.
  out.height = height();
  out.levels = 16;
  out.x = view.x;
  out.y = view.y;
  return true;
}

// **The door of the export for Lua** (0.192.51): the pixels of a canvas written as a PNG by the kernel, that is to say the app gives the
// slot and the path and not a byte goes through it (docs/30, docs/75).
bool export_for_lua(int16_t slot, const char* path, const char*& code, const char*& reason) {
  return export_a_png(slot, path, code, reason);
}

bool clear_for_lua(uint8_t level, const char* mode) {
  return clear(level, mode);
}

bool rect_for_lua(uint16_t x, uint16_t y, uint16_t w, uint16_t h, uint8_t level, const char* mode) {
  return fill_rect(x, y, w, h, level, mode);
}

bool pixel_for_lua(uint16_t x, uint16_t y, uint8_t level, const char* mode) {
  return pixel(x, y, level, mode);
}

bool invert_for_lua(uint16_t x, uint16_t y, uint16_t w, uint16_t h, const char* mode) {
  return invert(x, y, w, h, mode);
}

bool canvas_invert_for_lua(int16_t slot, uint16_t x, uint16_t y, uint16_t w, uint16_t h, const char* mode) {
  return canvas_invert(slot, x, y, w, h, mode);
}

bool canvas_fill_for_lua(int16_t slot, uint16_t x, uint16_t y, uint8_t level, const char* mode) {
  return canvas_flood(slot, x, y, level, mode);
}

bool present_for_lua(const char* mode) {
  // **A page that comes back after a picture brings the bar back** (0.183.0): a splash washes the whole panel —the strip of the
  // system with it— and its own place is not painted again by anybody: the clock and the charge are the bar's, and the bar
  // only paints when it has something new. An app that puts a moment on the glass and comes back is the moment the strip is
  // owed, and it is asked for here and not at the splash itself, because a bar painted while the picture is up is a strip
  // of the system over somebody's drawing (docs/30, docs/50).
  if (g_splash_took_the_strip) {
    g_splash_took_the_strip = false;
    bar::refresh();
  }
  if (mode == nullptr) return present();
  hal::UpdateMode chosen = hal::UpdateMode::kDu;
  if (!display::mode_from_name(mode, chosen)) return false;
  return present_all(chosen);
}

// **The boxes of the page over the picture the app asked for in its manifest** (0.189.38, the owner: *«this way the splash
// stays with the progress bar that grows while the app loads completely»*): the door an app opens while it starts,
// where the boxes of what it has drawn go up over the picture and **the page stays owed** for the present that will take it
// away. The strip of the system is asked for here for the same reason `present()` asks for it: a picture washes the whole
// panel and the bar paints itself only when something of it changes (0.183.0, docs/30, docs/50).
bool present_over_for_lua() {
  if (g_splash_took_the_strip) {
    g_splash_took_the_strip = false;
    bar::refresh();
  }
  return present_over();
}

// **And holding the page** (0.189.42): the same door the card of the system uses, said by an app that is finishing its page
// while the picture of its own start is still on the glass (docs/30, docs/50).
bool hold_page_for_lua(bool on) { return hold_the_page(on); }

bool idle_for_lua() { return idle(); }

bool resize_for_lua(uint16_t width, uint16_t height) { return resize(width, height); }

uint16_t canvas_count_for_lua() { return canvas_count(); }

uint8_t damage_for_lua() { return damage_count(); }

uint16_t rotation_for_lua() { return rotation(); }

bool set_rotation_for_lua(uint16_t degrees) { return set_rotation(degrees); }

// **The whole glass, asked by the app** (0.136.0, docs/46 D1): the same two answers `ui.rotation` gives —set it, or ask
// it and get a boolean— and the system's own way out is `poll_full_screen`, which no app can call (docs/30).
bool full_screen_for_lua(bool on) { return full_screen(on); }
bool is_full_screen_for_lua() { return is_full_screen(); }

bool title_for_lua(const char* text) { return title(text); }

const char* last_error_for_lua() { return display::last_error(); }

bool canvas_create_for_lua(uint16_t width, uint16_t height, bool with_view, int16_t& slot,
                           uint16_t& generation) {
  generation = 0;
  if (!g_attached) return false;
  if (!create(width, height, 0, with_view, slot)) return false;
  generation = g_canvases[slot].generation;
  return true;
}

bool canvas_alive_for_lua(int16_t slot, uint16_t generation) {
  const Canvas* target = find(slot);
  return target != nullptr && target->generation == generation;
}

// **A control on its way out** (0.172.1): given back by the app and still on the glass until the paint that covers it, which is
// the question the focus asks about a card that is closing (docs/30, docs/90).
bool canvas_pending_for_lua(int16_t slot) {
  const Canvas* target = find(slot);
  return target != nullptr && target->pending_release;
}

// Two wrappers and not the public names: `place` is also the move of the view, and a pointer taken from an
// overloaded name is a thing the next reader has to work out (docs/30).
bool canvas_place_for_lua(int16_t slot, uint16_t x, uint16_t y) { return place(slot, x, y); }

bool canvas_release_for_lua(int16_t slot) { return release(slot); }

bool canvas_caps_for_lua(int16_t slot, uint16_t& width, uint16_t& height, uint16_t& x, uint16_t& y) {
  const Canvas* target = find(slot);
  if (target == nullptr) return false;
  width = target->width;
  height = target->height;
  x = target->x;
  y = target->y;
  return true;
}

// **The bridge does not know what a panel flow is**: it says a number and this is the one place that turns it
// into the enum, so `luabind` keeps no knowledge of the layout of the kernel (docs/10, docs/90).
uint16_t panel_layout_for_lua(int16_t slot, uint8_t flow, uint16_t padding, uint16_t gap,
                              const luabind::UIOps::UIPanelChild* children, uint16_t count) {
  pal::MemoryTag who_asks(pal::kMemoryUi, shell::app_id());
  if (children == nullptr || count == 0) return 0;
  // **The list of a panel is copied into a block of its own and not into sixteen places on the stack** (0.102.0):
  // a panel of forty rows is a page, and the sixteen was the stack talking (docs/75, docs/90).
  PanelChild on_stack[16];
  PanelChild* mine = on_stack;
  void* block = nullptr;
  if (count > 16) {
    block = pal::extra_memory().allocate(sizeof(PanelChild) * count, true);
    if (block != nullptr) mine = static_cast<PanelChild*>(block);
  }
  const uint16_t used = (block != nullptr || count <= 16) ? count : 16;
  for (uint16_t i = 0; i < used; ++i) {
    mine[i].slot = children[i].slot;
    mine[i].weight = children[i].weight;
    mine[i].share = children[i].share;
  }
  const uint16_t moved =
      panel_layout(slot, static_cast<PanelFlow>(flow), padding, gap, mine, used);
  if (block != nullptr) pal::extra_memory().release(block);
  return moved;
}

// **One arithmetic and two callers**: the app asks how many rows and pages a list of that size makes and the
// drawing asks the same function, so a list cannot say "2 / 3" over the rows of page four (docs/90).
uint8_t list_page_of_for_lua(uint16_t height, uint16_t row_height, uint16_t items, uint8_t& rows) {
  const ListPage page = list_page_of(height, row_height, items);
  rows = page.rows;
  return page.pages;
}

// **The drop-down a bar has painted on the paper** (0.192.39): the bar has no buffer —its card goes into the page's own pixels—
// that is to say the rectangle has to be remembered here to be able to bring it back to paper when the menu folds. One is enough: a page
// has one bar and one open drop-down at a time (docs/30, docs/90).
struct BarCard {
  int16_t slot = kNoSlot;
  uint16_t x = 0;
  uint16_t y = 0;
  uint16_t w = 0;
  uint16_t h = 0;
};
BarCard g_bar_card;

// **What was under the card comes back from its own buffer** (0.192.39): the rectangle a card of a bar painted into the page's
// pixels is owed to the page, and the controls that stay are the ones that know what was there —but they are asked for **the
// hole and not their whole box**, because a menu of two hundred pixels is not a reason to paint a terminal of eight hundred
// lines. A control with a buffer is **composed and not drawn again**: its buffer is still the truth of what it holds —the
// children inside it are already in it—, and drawing it again with its box open paints what the page never showed: the line of
// the page of `Files` that came out at the bottom of the glass was a label of a panel that the app keeps cut (docs/30, docs/90).
static void compose_the_hole(int16_t under, int32_t x, int32_t y, uint16_t w, uint16_t h) {
  for (int16_t index = g_canvases[under].first_child; index != kNoSlot; index = g_canvases[index].next_sibling) {
    if (!live(index) || g_canvases[index].pending_release) continue;
    Canvas& child = g_canvases[index];
    const int32_t at_x = child.x;
    const int32_t at_y = child.y;
    if (at_x + child.width <= x || at_y + child.height <= y || at_x >= x + static_cast<int32_t>(w) ||
        at_y >= y + static_cast<int32_t>(h)) {
      continue;
    }
    if (child.bits != nullptr) {
      const int32_t rx0 = (x > at_x) ? (x - at_x) : 0;
      const int32_t ry0 = (y > at_y) ? (y - at_y) : 0;
      const int32_t rx1 = ((x + static_cast<int32_t>(w)) < (at_x + child.width)) ? (x + w - at_x) : child.width;
      const int32_t ry1 = ((y + static_cast<int32_t>(h)) < (at_y + child.height)) ? (y + h - at_y) : child.height;
      if (rx1 > rx0 && ry1 > ry0) {
        damage_add(child, static_cast<uint16_t>(rx0), static_cast<uint16_t>(ry0),
                   static_cast<uint16_t>(rx1 - rx0), static_cast<uint16_t>(ry1 - ry0), hal::UpdateMode::kGl16);
        compose_self(index);
      }
      // **The children of a control with a buffer are already inside it**, so there is nothing under it to ask (docs/90).
      continue;
    }
    // **A control without a buffer paints into the same pixels**, so it has to paint itself again and its children with it.
    invalidate(index);
    compose_the_hole(index, x - at_x, y - at_y, w, h);
  }
}

// **The hole of the drop-down** (0.192.39, the owner: *«The context menu of Files does not react too well and passes the event to the view … The
// context menu behaves like a modal, always over the rest of the view and it has to be closed to send events to the
// view again»*): when the menu of a bar is folded the rectangle it painted has to go back to paper and **the controls that were under it
// have to come back**, which is the rule of the hole of a card that goes away (`request_release`): nobody keeps a copy of what was
// underneath, and the system's answer to «what was there» is the app's own controls (docs/30, docs/90).
bool menu_bar_hole(int16_t slot) {
  const Canvas* bar = find(slot);
  if (bar == nullptr || g_bar_card.slot != slot || g_bar_card.w == 0 || g_bar_card.h == 0) return false;
  const int16_t painter = painting_holder(bar->parent);
  if (painter < 0) return false;
  // **The rectangle of the drop-down is already in the pixels of the bar's parent** (0.192.44): `menu_bar_draw` keeps `target.x + menu_x`,
  // and `target.x` is already the bar's own place in the canvas it paints into —summing `bar->x` here painted the hole of a
  // bar placed at (12,12) twelve pixels to the right and down, so the card of the menu before stayed on the glass and the paper
  // landed where nobody had painted anything (found on the emulator with the `shell`, whose bar sits at the margin of the page
  // and whose terminal is black: the hole came out as a white rectangle) (docs/30, docs/90).
  int32_t offset_x = static_cast<int32_t>(g_bar_card.x);
  int32_t offset_y = static_cast<int32_t>(g_bar_card.y);
  for (int16_t walk = bar->parent; walk != painter && walk >= 0; walk = g_canvases[walk].parent) {
    offset_x += g_canvases[walk].x;
    offset_y += g_canvases[walk].y;
  }
  const int32_t page_w = static_cast<int32_t>(g_canvases[painter].width);
  const int32_t page_h = static_cast<int32_t>(g_canvases[painter].height);
  if (offset_x < 0) offset_x = 0;
  if (offset_y < 0) offset_y = 0;
  const int32_t hole_w = (offset_x + static_cast<int32_t>(g_bar_card.w) <= page_w)
                             ? static_cast<int32_t>(g_bar_card.w)
                             : (page_w - offset_x);
  const int32_t hole_h = (offset_y + static_cast<int32_t>(g_bar_card.h) <= page_h)
                             ? static_cast<int32_t>(g_bar_card.h)
                             : (page_h - offset_y);
  g_bar_card.slot = kNoSlot;
  if (hole_w <= 0 || hole_h <= 0) return false;
  // **The drop-down is a card and its corner is the page's**: twelve pixels of corner, the same arithmetic
  // `menu_bar_draw` uses, so the paper does not eat four pieces of the page the card never touched (docs/92).
  int32_t radius = ((hole_w < hole_h) ? hole_w : hole_h) / 3;
  if (radius > 12) radius = 12;
  draw_round_fill(g_canvases[painter], offset_x, offset_y, hole_w, hole_h, radius, g_paper_level,
                  hal::UpdateMode::kGl16, /*named=*/true);
  // **And what was under the drop-down comes back alone, and only inside the hole** (0.192.39): a control with a buffer is composed
  // from it —its buffer is still the truth of what it holds— and one without a buffer is asked to draw itself again. Asking the
  // whole subtree to draw painted the terminal of the `shell` from end to end, and the ink the menu had never touched came back a
  // shade greyer (measured on the emulator: 54 against 26 of the black), and it painted a line of the page of `Files` that the app
  // never shows (docs/30, docs/90).
  compose_the_hole(painter, offset_x, offset_y, static_cast<uint16_t>(hole_w), static_cast<uint16_t>(hole_h));
  // **The painter is not left cut by a draw of before** (0.192.44): a `clipped` that outlives the draw that set it is a page
  // that only paints inside a rectangle nobody can see —the tabs of the `shell` were drawn inside the clip of the menu's card
  // and the paper of the hole stayed on the glass—. Every `open_draw` that cuts sets it and every `close_draw` clears it, so
  // this is only a belt after a control that forgot (docs/30, docs/90).
  g_canvases[painter].clipped = false;
  // **And the bar itself**, which has to take away the word that was inverted.
  invalidate(slot);
  return true;
}

// **The options of a menu, said in the kernel's words**: the bridge reads them from the app's table and the drawing
// takes the system's array, because the two sides of a control do not share a struct (docs/90).
bool menu_draw_for_lua(int16_t slot, const char* title, const luabind::UIOps::UIMenuOption* items, uint8_t count,
                       uint8_t index, uint8_t color, uint8_t dim, uint8_t background, uint8_t scale,
                       bool focused) {
  if (items == nullptr || count > kMaxMenuOptions) return false;
  MenuOption mine[kMaxMenuOptions];
  for (uint8_t i = 0; i < count; ++i) {
    mine[i].label = items[i].label;
    mine[i].tag = items[i].tag;
    mine[i].hidden = items[i].hidden;
    mine[i].primary = items[i].primary;
  }
  return menu_draw(slot, title, mine, count, index, color, dim, background, scale, focused);
}

uint8_t menu_hit_for_lua(int16_t slot, const char* title, const luabind::UIOps::UIMenuOption* items, uint8_t count,
                         uint8_t scale, uint16_t x, uint16_t y) {
  if (items == nullptr || count > kMaxMenuOptions) return 0;
  MenuOption mine[kMaxMenuOptions];
  for (uint8_t i = 0; i < count; ++i) {
    mine[i].label = items[i].label;
    mine[i].tag = items[i].tag;
    mine[i].hidden = items[i].hidden;
    mine[i].primary = items[i].primary;
  }
  return menu_hit(slot, title, mine, count, scale, x, y);
}

// **The two numbers of the pages, in the bridge's struct and not the kernel's**: the two sides of a control do not share a
// struct, the same rule the options of a menu follow (docs/90).
luabind::UIOps::UIPickerPages picker_pages_for_lua(int16_t slot, const char* title, const char* const* labels,
                                                   uint16_t count, uint16_t index, uint16_t page, uint8_t scale) {
  const PickerPages mine = picker_pages(slot, title, labels, count, index, page, scale);
  luabind::UIOps::UIPickerPages answer;
  answer.page = mine.page;
  answer.pages = mine.pages;
  answer.rows = mine.rows;
  return answer;
}

// **The bar of menus, said in the kernel's words**: the titles point into one block of entries, so a bar of five titles
// and sixteen entries is two arrays and no allocation (docs/90).
bool menu_bar_build(const luabind::UIOps::UIMenuBarTitle* titles, uint8_t count, MenuBarTitle* mine,
                    MenuBarEntry* entries) {
  if (titles == nullptr || count > kMaxMenuBarTitles) return false;
  uint8_t used = 0;
  for (uint8_t i = 0; i < count; ++i) {
    mine[i].label = titles[i].label;
    mine[i].entries = &entries[used];
    mine[i].count = titles[i].count;
    for (uint8_t j = 0; j < titles[i].count && used < kMaxMenuBarEntries; ++j) {
      entries[used].label = titles[i].entries[j].label;
      entries[used].separator = titles[i].entries[j].separator;
      entries[used].checked = titles[i].entries[j].checked;
      entries[used].checkable = titles[i].entries[j].checkable;
      entries[used].enabled = titles[i].entries[j].enabled;
      ++used;
    }
  }
  return true;
}

bool menu_bar_draw_for_lua(int16_t slot, const luabind::UIOps::UIMenuBarTitle* titles, uint8_t count, uint8_t open,
                           uint8_t index, uint16_t bar_height, uint8_t color, uint8_t dim, uint8_t background,
                           uint8_t scale, bool focused) {
  MenuBarTitle mine[kMaxMenuBarTitles];
  MenuBarEntry entries[kMaxMenuBarEntries];
  if (!menu_bar_build(titles, count, mine, entries)) return false;
  return menu_bar_draw(slot, mine, count, open, index, bar_height, color, dim, background, scale, focused);
}

uint8_t menu_bar_title_at_for_lua(int16_t slot, const luabind::UIOps::UIMenuBarTitle* titles, uint8_t count,
                                  uint16_t bar_height, uint8_t scale, uint16_t x, uint16_t y) {
  MenuBarTitle mine[kMaxMenuBarTitles];
  MenuBarEntry entries[kMaxMenuBarEntries];
  if (!menu_bar_build(titles, count, mine, entries)) return 0;
  return menu_bar_title_at(slot, mine, count, bar_height, scale, x, y);
}

uint8_t menu_bar_entry_at_for_lua(int16_t slot, const luabind::UIOps::UIMenuBarTitle* titles, uint8_t count,
                                  uint8_t open, uint16_t bar_height, uint8_t scale, uint16_t x, uint16_t y) {
  MenuBarTitle mine[kMaxMenuBarTitles];
  MenuBarEntry entries[kMaxMenuBarEntries];
  if (!menu_bar_build(titles, count, mine, entries)) return 0;
  return menu_bar_entry_at(slot, mine, count, open, bar_height, scale, x, y);
}

// **The cards of a band, said in the kernel's words**: three of them at most on the glass, and the rest are counted by the
// control (docs/90).
bool notification_bar_draw_for_lua(int16_t slot, const luabind::UIOps::UINotification* items, uint8_t shown,
                                   uint16_t total, uint8_t color, uint8_t dim, uint8_t background, uint8_t border,
                                   uint8_t scale, bool focused) {
  if (items == nullptr || shown > kMaxNotifications) return false;
  Notification mine[kMaxNotifications];
  for (uint8_t i = 0; i < shown; ++i) {
    mine[i].title = items[i].title;
    mine[i].text = items[i].text;
  }
  return notification_bar_draw(slot, mine, shown, total, color, dim, background, border, scale, focused);
}

// **The cells of a grid, said in the kernel's words** (docs/90).
bool icon_grid_build(const luabind::UIOps::UIGridItem* items, uint8_t count, GridItem* mine) {
  if (items == nullptr || count > kMaxGridItems) return false;
  for (uint8_t i = 0; i < count; ++i) {
    mine[i].label = items[i].label;
    mine[i].mark = items[i].mark;
  }
  return true;
}

bool icon_grid_draw_for_lua(int16_t slot, const luabind::UIOps::UIGridItem* items, uint8_t count, uint8_t index,
                            uint8_t marked, uint8_t columns, uint8_t color, uint8_t dim, uint8_t background,
                            uint8_t scale, bool focused, bool cells_of_the_kernel, uint8_t lines) {
  GridItem mine[kMaxGridItems];
  if (!icon_grid_build(items, count, mine)) return false;
  return icon_grid_draw(slot, mine, count, index, marked, columns, color, dim, background, scale, focused,
                        cells_of_the_kernel, lines);
}

bool icon_grid_cell_for_lua(int16_t slot, uint8_t count, uint8_t index, uint8_t columns, uint8_t scale,
                            uint16_t which, uint16_t& x, uint16_t& y, uint16_t& w, uint16_t& h, uint8_t lines,
                            const luabind::UIOps::UIGridItem* items) {
  GridItem mine[kMaxGridItems];
  const GridItem* names = nullptr;
  if (items != nullptr) {
    if (!icon_grid_build(items, count, mine)) return false;
    names = mine;
  }
  return icon_grid_cell(slot, count, index, columns, scale, which, x, y, w, h, lines, names);
}

uint8_t icon_grid_hit_for_lua(int16_t slot, const luabind::UIOps::UIGridItem* items, uint8_t count, uint8_t index,
                              uint8_t columns, uint8_t scale, uint16_t x, uint16_t y, uint8_t lines) {
  GridItem mine[kMaxGridItems];
  if (!icon_grid_build(items, count, mine)) return 0;
  return icon_grid_hit(slot, mine, count, index, columns, scale, x, y, lines);
}

bool icon_grid_ring_for_lua(int16_t slot, uint8_t count, uint8_t from, uint8_t to, bool cursor_moved,
                            uint8_t columns, uint8_t scale, bool cells_of_the_kernel, uint8_t lines,
                            const luabind::UIOps::UIGridItem* items) {
  GridItem mine[kMaxGridItems];
  const GridItem* names = nullptr;
  if (items != nullptr) {
    if (!icon_grid_build(items, count, mine)) return false;
    names = mine;
  }
  return icon_grid_ring(slot, count, from, to, cursor_moved, columns, scale, cells_of_the_kernel, lines, names);
}

uint8_t icon_grid_page_cell_for_lua(int16_t slot, uint8_t count, uint8_t index, uint8_t columns, uint8_t scale,
                                    int8_t delta, uint8_t lines,
                                    const luabind::UIOps::UIGridItem* items) {
  GridItem mine[kMaxGridItems];
  const GridItem* names = nullptr;
  if (items != nullptr) {
    if (!icon_grid_build(items, count, mine)) return 0;
    names = mine;
  }
  return icon_grid_page_cell(slot, count, index, columns, scale, delta, lines, names);
}

// **The pictures of the moments, for a page** (0.183.0): the list and the picture are the kernel's and the interpreter
// only carries them, so a page that offers the moments of the system is a page that reads them. A word this build does not
// know is a path —that is the prompt's rule and it is the same call— and a moment that has no picture says why through
// `last_error` (docs/30, docs/50).
uint8_t splash_count_for_lua() { return splash::count(); }
const char* splash_word_for_lua(uint8_t index) { return splash::word(splash::at(index)); }

bool splash_show_for_lua(const char* moment_or_path) {
  if (moment_or_path == nullptr || moment_or_path[0] == '\0') return false;
  const splash::Kind moment = splash::kind_of(moment_or_path);
  const bool done = (moment != splash::kNone) ? splash::show(moment) : splash::show(moment_or_path);
  // **The bar of the system is left owed** (0.183.0): the wash of a picture takes the strip with it and nothing paints it again
  // until the page that comes back asks for it (`present_for_lua`) (docs/50).
  if (done) g_splash_took_the_strip = true;
  return done;
}

bool splash_hide_for_lua() { return splash::hide(); }

const char* splash_error_for_lua() { return splash::last_error(); }

}  // namespace

// **The present that keeps the boxes apart** (0.168.1), declared here because the table of the ops is filled a few lines
// below and its body lives with the other presents of the page, after `paint_root` (docs/30).
bool present_each(hal::UpdateMode mode);
// **What the app has drawn owes nothing to the glass** (0.200.54): declared here because the door that publishes it is above the body.
void forget_the_damage();

// **The strip of dots of the old project, measured once** (0.112.0): the numbers are the ones its owner settled on
// with the board in his hand —*«I want the circles to be a bit bigger, with a black edge and the balls
// joined by a rod»*, and then *«the current one darker than the others»* and *«the circle that represents the current page
// has to be bigger than the others»*— and they are **fixed**, and not a third of the height of the box: a strip of
// this build has to look the same in every app that shows it, and a counter whose balls change size with the box they
// were given is not the same counter (docs/30, docs/92 §27).
const int32_t kDotSmall = 19;  // the diameter of the balls of the pages that are not open, drawn as a ring of ink
const int32_t kDotBig = 25;    // the page that is read: a solid disc, and the room of every ball, or the strip moves
const int32_t kDotRing = 2;    // the ink of a ring: two pixels, and the paper inside is what cuts the rod into beads
const int32_t kDotRod = 3;     // the rod the balls are threaded on, seen only in the air between two of them
const int32_t kDotGap = 7;     // the air between two balls, so that two of them are two and not one
const int32_t kDotAir = 12;    // the air the strip leaves under itself, so it does not hug the edge of the glass
const int32_t kDotDesignH = kDotBig + kDotAir;  // the box the design asks for: thirty-seven pixels
// **The rows a foot needs before the strip's box**: the line that closes the rows and three of air, so the ball of a list
// sits where the ball of the other two controls sits (0.176.0, docs/30, docs/92).
const int32_t kFootRule = 4;

// **The paginator of the system, painted in a box** (0.174.2): the foot of a list and the `ui.dots` control are the same
// drawing —the balls of the paper project, a rod through them, the page that is read bigger and a line of marks that
// closes a window that does not fit— and this is the one place that draws it. False when the box cannot say it, and then
// the caller decides what to put there (docs/30, docs/90).
bool paint_dots(Canvas& canvas, int32_t x, int32_t y, int32_t width, int32_t ball, uint16_t pages,
                uint16_t current, uint8_t level, uint8_t background, hal::UpdateMode mode);

// **The band of the footer is the box the paginator is designed in, and not a third of a row** (0.176.0): the owner,
// *«the paginator has to be the same everywhere, otherwise it is not understood what a paginator control is»*. It was a third of the row
// clamped between twenty-four and thirty-seven, so **the same control came out at twenty pixels in a list of short rows,
// at twenty-four under a grid and at twenty-five in a `ui.dots`** —three sizes of one thing, and a size is what tells a
// person that two drawings are the same control—. Now the strip is always the design: a ball of twenty-five, twelve of
// air under it, thirty-seven of band. A tall row gives it nothing extra and a short one gives it what it needs (docs/30,
// docs/92).
uint16_t list_footer(uint16_t row_height) {
  (void)row_height;
  // **The four rows before the box are the rule and its air** (0.176.0): the line that closes the rows is drawn where a
  // separator would be, and the strip's box —thirty-seven, the ball and the twelve of air under it— begins four rows
  // under it, which is exactly where it begins under a grid and inside a `ui.dots` (docs/30, docs/92).
  return static_cast<uint16_t>(kDotDesignH + kFootRule);
}

// **And the same strip under a grid** (0.186.3): the band of the dots, and nothing at all in a grid too short to have one
// —which is the rule its own paint follows—. It is one function because the finger and the paint have to agree about
// where a page is asked from (docs/30, docs/90).
int32_t grid_footer(int32_t height) { return (height > 160) ? kDotDesignH : 0; }

// One arithmetic for the paint and for the finger: the band of a list and the band of a grid, which is what the dots are
// drawn in and what the list counts its rows with. **A finger no longer asks where the dots are** (0.187.0): the whole box of
// a list or of a grid is the place a swipe turns its page, because a contact that has walked is a gesture and not a tap
// (0.186.1, docs/30, docs/90).
bool boot(hal::IPlatform& platform, uint16_t top_rows) {
  (void)platform;
  // **A boot is a glass nobody has locked** (0.189.99): the lock is a state of the glass of an app and not a
  // setting, so a boot starts with the bar where it belongs (docs/30, docs/50).
  g_screen_locked = false;
  // **And the three taps are the system's again**: a boot is a glass nobody has asked anything of (0.189.101, docs/30).
  g_three_taps_close = true;
  g_pinch_close = true;
  // **The face of the whole glass, before anything is drawn and whether or not there is a glass**: the typeface is the
  // system's and not the panel's, and a board whose model has no screen still asks for the same text —a run with no
  // display writes to the console and the pages of a window on the emulator are drawn with it too— (docs/30, docs/92).
  load_system_face();
  // **The table of canvases first**: it is the extra memory's and its size is the number of controls this board can
  // hold, so everything after it —the view, the buffers— is taken knowing that this much is spoken for (0.102.0,
  // docs/75, docs/90).
  if (!boot_table()) return false;
  // **The band of the paginator, declared here** (0.186.3): the table below is a list by position and the arithmetic of
  // the strip lives with the paint that draws the dots, further down this file (docs/30, docs/90).
  if (!display::available()) return false;
  // **The view of an app is the glass **under the bar of the system**, and never the bar: a page that goes
  // wrong cannot take the hour with it (docs/30).
  // **And the bottom strip** (0.190.287): the rows the system keeps under the page of the app go with the bar, that is to say a
  // boot without a bar —the one of the suites, which pass zero— has none of it either (docs/30, docs/50).
  const uint16_t bottom_rows = (top_rows == 0) ? 0 : bar::bottom_height();
  if (display::height() <= top_rows + bottom_rows) return false;
  const uint16_t usable = static_cast<uint16_t>(display::height() - top_rows - bottom_rows);
  if (!make_root(display::width(), usable)) return false;
  root().y = top_rows;
  luabind::set_ui_ops(luabind::UIOps{caps_for_lua,
                                     canvas_count_for_lua,
                                     clear_for_lua,
                                     rect_for_lua,
                                     pixel_for_lua,
                                     present_for_lua,
                                     [](uint8_t mode) { return present_each(static_cast<hal::UpdateMode>(mode)); },
                                     forget_the_damage,
                                     present_over_for_lua,
                                     hold_page_for_lua,
                                     idle_for_lua,
                                     resize_for_lua,
                                     damage_for_lua,
                                     last_error_for_lua,
                                     title_for_lua,
                                     rotation_for_lua,
                                     set_rotation_for_lua,
                                     full_screen_for_lua,
                                     is_full_screen_for_lua,
                                     canvas_create_for_lua,
                                     canvas_alive_for_lua,
                                     canvas_pending_for_lua,
                                     mark_card,
                                     mark_paints_itself,
                                     canvas_release_for_lua,
                                     canvas_place_for_lua,
                                     canvas_clear,
                                     canvas_fill_rect,
                                     canvas_pixel,
                                     canvas_capture,
                                     canvas_bitmap,
                                     canvas_bitmap_1bit,
                                     canvas_pixels,
                                     canvas_damage,
                                     canvas_caps_for_lua,
                                     canvas_frame,
                                     canvas_line,
                                     canvas_circle,
                                     canvas_disc,
                                     canvas_text,
                                     reparent,
                                     parent_of,
                                     needs_draw,
                                     mark_drawn,
                                     invalidate,
                                     generation_of,
                                     invalidate_rect,
                                     begin_draw,
                                     end_draw,
                                     compose_self,
                                     font_load,
                                     font_load_bytes,
                                     font_release,
                                     font_info,
                                     canvas_set_font,
                                     app_set_font,
                                     font_text_width,
                                     font_wrapped_height,
                                     font_line_height,
                                     label_draw,
                                     button_draw,
                                     checkbox_width,
                                     checkbox_draw,
                                     progress_draw,
                                     slider_draw,
                                     row_draw,
                                     entry_draw,
                                     panel_layout_for_lua,
                                     canvas_resize,
                                     tabs_draw,
                                     tabs_draw_closeable,
                                     tabs_close_at,
                                     tabs_tab_at,
                                     tabs_grid,
                                     dots_draw,
                                     list_page_of_for_lua,
                                     list_draw,
                                     dialog_draw,
                                     dialog_hit,
                                     sparkline_draw,
                                     chart_draw,
                                     pie_draw,
                                     month_draw,
                                     month_hit,
                                     calendar::days_in_month,
                                     textbox_draw,
                                     textbox_inside,
                                     textbox_clear_box,
                                     keyboard_show,
                                     keyboard_hide,
                                     keyboard_visible,
                                     keyboard_height,
                                     luabind::ui_keyboard_typed,
                                     keyboard_learning,
                                     keyboard_set_learning,
                                     keyboard_teach,
                                     keyboard_set_write,
                                     keyboard_last_ink,
                                     keyboard_clear_ink,
                                     keyboard_kept,
                                     keyboard_set_kept,
                                     image_on_canvas,
                                     image_info,
                                     sprite_box,
                                     menu_draw_for_lua,
                                     menu_hit_for_lua,
                                     menu_bar_draw_for_lua,
                                     menu_bar_title_at_for_lua,
                                     menu_bar_entry_at_for_lua,
                                     menu_bar_hole,
                                     textbox_multiline_draw,
                                     textbox_multiline_hit,
                                     textbox_multiline_rows,
                                     textbox_multiline_total,
                                     textbox_multiline_line,
                                     textbox_multiline_scroll,
                                     textbox_caret_box,
                                     textbox_caret,
                                     textbox_multiline_row,
                                     selector_draw,
                                     notification_bar_draw_for_lua,
                                     notification_bar_card_at,
                                     notification_bar_close_at,
                                     icon_grid_draw_for_lua,
                                     icon_grid_hit_for_lua,
                                     icon_grid_cell_for_lua,
                                     icon_grid_page_cell_for_lua,
                                     icon_grid_ring_for_lua,
                                     invert_for_lua,
                                     canvas_invert_for_lua,
                                     canvas_fill_for_lua,
                                     textbox_column_at,
                                     picker_draw,
                                     picker_hit,
                                     picker_pages_for_lua,
                                     // **Where the number of a slider falls when a finger falls on it** (0.192.34): the fields of this table keep
                                     // the order of the struct, that is to say what is added goes at the end and the ones above do not move
                                     // (docs/30, docs/90).
                                     slider_value_at,
                                     // **And saving a canvas as a PNG** (0.192.51): the last one, for the same reason.
                                     export_for_lua,
                                     // **And the map** (1.1.30): the drawing of the tiles, the finger and the cache that all
                                     // the maps of the system share, at the end for the same reason (docs/30, docs/90).
                                     mapview::draw_all,
                                     mapview::missing,
                                     mapview::tap,
                                     mapview::pan,
                                     mapview::zoom,
                                     mapview::warm,
                                     mapview::project,
                                     mapview::unproject,
                                     mapview::metres_per_pixel,
                                     mapview::cache_ready,
                                     mapview::cache_tiles,
                                     mapview::cache_forget,
                                     mapview::pump,
                                     mapview::layers,
                                     mapview::layer,
                                     mapview::queue_forget,
                                     // **And the 3D view** (1.1.83): the model of the disk painted in the canvas of a control with
                                     // the turn, the camera and the two inks the page says, at the end for the same reason (docs/30, docs/90).
                                     view3d::draw,
                                     view3d::load,
                                     view3d::forget,
                                     // **And the window of a box of one line** (27/12/2026): whether one more letter at the
                                     // caret takes the front of the text away, at the end for the same reason (docs/30, docs/90).
                                     textbox_window_is_full});
  // **And the pictures of the moments of the system** (0.183.0): one call of a page can put the picture of the boot, of the way
  // down, of the battery or of the error on the glass, which is what a page that offers them needs and what it cannot do
  // by drawing: the wash of a moment is the whole panel and the picture is a file of the disk (docs/30, docs/50).
  luabind::set_splash_ops(luabind::SplashOps{splash_count_for_lua, splash_word_for_lua, splash_show_for_lua,
                                             splash_hide_for_lua, splash_error_for_lua});
  // **The package of an administrator** (0.189.99): the two calls the `admin` table of an administrator's machine answers. The
  // table is built by the interpreter only for an app whose manifest says so, and this is the system's half of it (docs/30).
  luabind::set_admin_ops(luabind::AdminOps{lock_the_screen, screen_locked, three_taps_close, set_three_taps_close,
                                           pinch_closes, set_pinch_close,
                                           uninstall_a_page, forget_the_cache_of_a_page, space_of_an_app,
                                           install_an_app});
  // **Said once, like the panel's own line**: the canvas the system made, because an app that reports a
  // view of another size than the glass is a system that sized it wrong, and this line is where that is
  // visible without a scope (docs/30).
  log_printf(pal::kLogInfo, "UI", "view %ux%u at %u,%u, %u bytes of canvas", root().width,
             root().height, root().x, root().y, static_cast<unsigned>(root().bytes));
  return true;
}

bool available() { return root().bits != nullptr; }
const Canvas& canvas() { return root(); }
uint16_t width() { return root().width; }
// **The page an app has is what is left over the keyboard** (0.84.0): the band is the system's and it is painted over
// the bottom of the glass, so a view an app lays itself out in ends where the band begins. `ui.height()` and
// `ui.caps().height` say that number —736 and not 912 on the Paper— and the app hears `on_resize` when it changes, the
// same way a turn or a resize tells it (docs/30, docs/90).
uint16_t height() {
  const uint16_t band = keyboard_height();
  return (band < root().height) ? static_cast<uint16_t>(root().height - band) : 0;
}
uint8_t levels() { return 16; }

// **How many controls this board can hold** (0.102.0): the slots of the table, which the extra memory sized at boot.
// A page asks it when it wants to know how much it can build, and the tests ask it to prove that the number is the
// memory's and not a constant of this file (docs/75, docs/90).
uint16_t canvas_count() { return g_canvas_count; }

namespace {

// **The view of the app that comes, with or without the clean page between the two** (0.189.39): `attach()` is the door of
// every start and it washes the glass with the cleaner the page before deserves; `attach_under_a_picture()` is the same and
// **asks nothing of the glass**, because the picture a manifest names is about to wash the whole panel anyway. The two are
// one body so that the view, the counters and the paper can never be reset by one and not the other (docs/30, docs/50).
void attach_the_view(bool wash) {
  if (root().bits == nullptr) return;
  // **A picture that kept the fingers of the page before is not this page's** (26/12/2026): the splash of an app that closed
  // without presenting —or the moment of a charge whose app is gone— is not on the glass any more than it is on this view, and a
  // glass that eats the fingers of a page nobody painted is a page nobody can touch (docs/30, docs/50).
  splash::forget_the_picture();
  // **The view of the app that starts is the view of every app** (0.136.0): an app that took the whole glass and ended
  // —by its own will, by an error, or by another app taking the front— does not pass it on to the next one, and the bar
  // of the system comes back with the view (docs/30, docs/46 D1). It is done before the wash below, because the wash is
  // of the view the app is about to draw in.
  give_back_the_glass();
  // **And a card that was over the page goes with it** (0.179.22): the page below is not the page the card was pulled over, so
  // the hold is dropped without a paint —the wash below is the paint— and the panel of the system finds itself closed on its
  // next turn (docs/30).
  forget_the_page_hold();
  // **The keyboard is the system's and does not outlive the page that opened it**: a band left on the glass
  // after the app that asked for it would be a keyboard typing into nothing (docs/90). It goes **with the page out of
  // the books**, because the app that leaves is not told that its view grew and the one that comes has not asked for a
  // keyboard yet (0.84.0).
  g_attached = false;
  keyboard_hide();
  g_attached = true;
  // A white view, nothing drawn and nothing pending, and **no controls inside it**: the app that had
  // them is gone (docs/30, docs/90). The glass is not touched until the app presents.
  for (uint16_t i = 1; i < g_canvas_count; ++i) release_slot(static_cast<int16_t>(i));
  // **And the faces it loaded go back too**: the block of an app is the app's, and an app that ends with a
  // font loaded would leave a kilobyte of the extra memory spoken for by nobody (docs/30, docs/75).
  release_faces();
  release_images();
  // **And the table, if it had grown for this page, comes back down before the next one begins** (0.193.0): nothing but the view is
  // left, which is the only moment the shrinking is safe and the only moment it is owed (docs/75, docs/90).
  shrink_the_table();
  memset(root().bits, 0xFF, root().bytes);
  root().damage_count = 0;
  // **And the paper of the page is white again** (0.173.2): what an app cleared its view with is the app's, and a hole that a
  // control leaves on the page of the one that comes next is filled with the paper of the system, not with the ink of the
  // app that has just gone (docs/30, docs/50).
  g_paper_level = 15;
  // **And the glass is left clean, with the cleaner the last page deserves** (0.37.0): the app that was
  // here painted something and the next one starts on white paper, and what that wash costs is the
  // system's to choose —`a2` for a page of text, `gl16` for a few grays, `gc16` for a photograph— and not
  // the app's, because no app knows what the one before it left (docs/50, docs/90). The paint is asked for
  // and not waited on: the next app's own paint queues behind it.
  //
  // **And what says whether there is anything to clean is the page and not only its counters** (0.169.2): `g_levels` is
  // what the page's own primitives drew, and the pixels of a control arrive through its canvas, composed into the view
  // without passing through one of them —so a page that painted only in canvases read as white paper and was not washed
  // between two apps, and the next one started on the ghost of it—. `g_page_owes_nothing` is false the moment anything
  // reaches the view, composed or drawn, and when it says there is ink that nobody counted the wash is the sixteen-level
  // one, which cleans without the flash of the full one (found by this suite, 9/11).
  // **And a whole debt is already the wash** (0.190.27, the log of the wake-up by an alarm of 19/11): the app's first present
  // paints the whole view with a mode that cleans when the system owes it (`present()` → `present_all(kGc16)`), that is to say
  // washing the white page here is paying twice for the same glass —**799 ms of a `gld16` of white and 782 ms of the `gc16` of
  // the app, 1.58 s of the 3.87 s of a boot by an alarm**—. It is the same argument a boot with a picture of its own already
  // uses (`attach_under_a_picture`): when something owes the page, the pass that pays it is the one that cleans. **And the
  // `g_page_owes_nothing` that comes out of it is false**, because what is on the glass is not the white page but what the one
  // that had it left there (docs/30, docs/50, docs/95).
  const bool ink_on_the_glass = wash && !g_owe_all && (g_levels != 0 || g_ink_on_the_view);
  if (ink_on_the_glass) {
    // **The budget of quick paints is the passes and not the boxes the page was drawn with** (0.179.5): a page of forty words
    // is one page and not forty updates, and counting the boxes made every page of text owe the full wash (docs/50).
    hal::UpdateMode mode = cleaner_for(g_levels, g_updates);
    // **Ink that nobody counted is at least a wash of sixteen levels**: `cleaner_for` answers `du` for nothing painted, and
    // a `du` over a page that has pixels in it keeps the ghost of them (docs/50).
    if (g_levels == 0) mode = hal::UpdateMode::kGl16;
    damage_add(root(), 0, 0, root().width, root().height, mode);
    g_door = "attach";
    paint_root();
  }
  g_levels = 0;
  g_paints = 0;
  g_updates = 0;
  g_ink_on_the_view = false;
  // **The page is the system's white one until the app draws in it** (0.168.0): the wash above is the one pass the owner
  // asked for —the view and the screen erased before it is handed over— and this is what says so, so the app's first
  // `ui.clear(15, …)` does not pay for it a second time (docs/30, docs/50).
  // **A page that was not washed is not white** (0.169.2): at the boot of a run there is nothing in the counters to wash —the
  // picture of the splash is on the glass and it never passed through a primitive of the page— and the app's own
  // `ui.clear(15, …)` is then the pass that paints the page whole, which is what it is for (docs/30, docs/50).
  //
  // **And a view that has not been washed with a picture behind it is white all the same** (0.189.39): the app that starts under its
  // own picture gets a view the system handed white and a `ui.clear(15)` of paper is paper —what is on the glass is the
  // picture, and the page of the app is owed whole and clean by `owe_the_page()`, which is the pass that takes it away—.
  g_page_owes_nothing = wash ? ink_on_the_glass : true;
  // **A view that has never been drawn owes a draw**, like a canvas that has just been made: the app that
  // is starting is the one that has to fill it (docs/90).
  root().needs_draw = true;
  root().redraw_w = 0;
  root().redraw_h = 0;
}

}  // namespace

void attach() { attach_the_view(/*wash=*/true); }

// **And the view of a boot with a picture, without the wash** (0.189.39): the picture washes the whole panel a moment later,
// so the clean page between two apps would be paid twice (docs/30, docs/50).
void attach_under_a_picture() { attach_the_view(/*wash=*/false); }

// **The decoded pictures and the preloaded packs are caches of the system**: the relief gives them back
// before any session memory, except the pack a draw is reading (docs/75).
void release_memory_caches() {
  for (uint8_t i = 0; i < kPackCacheSlots; ++i) {
    CachedPack& slot = g_cached_packs[i];
    if (slot.block == nullptr) continue;
    if (g_pack_in_use != 0 && slot.path_hash == g_pack_in_use) continue;
    pack_slot_release(slot);
  }
  for (uint16_t i = 0; i < kImageCacheEntries; ++i) image_cache_release(g_cached_images[i]);
  g_cached_image_last = kImageCacheEntries;
  // **After the relief a pack that failed deserves a new ask**: the memory it lacked is gone now.
  for (uint8_t i = 0; i < kPackFailureSlots; ++i) g_pack_failures[i] = 0;
  g_pack_failure_next = 0;
  pack_arena_close();
}

bool clear(uint8_t level, const char* mode) {
  hal::UpdateMode chosen = hal::UpdateMode::kDu;
  if (!mode_or_default(mode, chosen)) return false;
  if (!g_attached) return true;
  // **A page the system has just handed over white is already washed** (0.168.0): `attach()` fills the view with white and
  // asks the glass for it in one pass before an app draws a single control, so an app that starts its page with
  // `ui.clear(15, …)` —which six apps of this tree do, eleven times between them— was paying a second whole-page clean for
  // paper that is already clean, and on e-ink that clean is a flash of the glass. The owner's rule is the other way round:
  // *«if the system asks an app for a redraw of the view, the app will do it at the quality it needs…
  // the system will always hand you a clean view»*. Nothing has been painted since, so there is nothing to erase
  // (docs/30, docs/50).
  if (g_page_owes_nothing && level == 15) {
    log_printf(pal::kLogDebug, "UI", "a clear of a page the system handed white: nothing to wash");
    return true;
  }
  draw_clear(root(), level, chosen, mode != nullptr);
  g_page_owes_nothing = false;
  g_paper_level = level;
  // **And the controls stand on that paper again** (0.186.0): a control is composed into the page only where it has
  // damage of its own, so filling the view takes the pixels of every one of them and nothing asked them for it —the
  // page came back **without the control that had not moved**, and no present put it there again. The New button of
  // the 2048 sits at `y` eight and its `x` is measured from the width alone: a view that grew downwards left it
  // exactly where it was, and the word came off the glass for ever — *«the new button disappears»* (the paper's owner,
  // 14/11)—. It is the rule a hole in the page already follows, which is why the helper is the one that fills a hole
  // (docs/30, docs/90).
  invalidate_covered(0, 0, 0, root().width, root().height, 0, 0, chosen);
  // **The page is white again, so the band is not there any more**: it is a picture drawn into the page, and the next
  // present has to put it back (docs/50, docs/90).
  keyboard_page_cleared();
  return true;
}

bool fill_rect(uint16_t x, uint16_t y, uint16_t w, uint16_t h, uint8_t level, const char* mode) {
  hal::UpdateMode chosen = hal::UpdateMode::kDu;
  if (!mode_or_default(mode, chosen)) return false;
  if (!g_attached) return true;
  draw_fill_rect(root(), x, y, w, h, level, chosen, mode != nullptr);
  the_band_may_be_gone(x, y, w, h);
  return true;
}

// **The picture of the app's own view**, which is what `ui.image` draws on: the same call a control gets,
// with the root as the canvas (docs/30).
bool image(int16_t x, int16_t y, uint16_t w, uint16_t h, const char* path, const char* mode, bool mask,
           uint8_t silhouette, uint8_t silhouette_level, const char*& code, const char*& reason) {
  return canvas_image(0, x, y, w, h, path, mode, mask, silhouette, silhouette_level, code, reason);
}

// **And the same picture in a canvas that is not the page** (0.153.0): what `canvas:image` asks for, and the reason a
// launcher needs it —the icon of an app drawn inside the cell of a grid, which is a canvas of the app's own—. One
// primitive and two doors, so a picture cannot be drawn one way on the page and another in a control (docs/30).
bool image_on_canvas(int16_t slot, int16_t x, int16_t y, uint16_t w, uint16_t h, const char* path, const char* mode,
                     bool mask, uint8_t silhouette, uint8_t silhouette_level, const char*& code,
                     const char*& reason) {
  return canvas_image(slot, x, y, w, h, path, mode, mask, silhouette, silhouette_level, code, reason);
}

bool pixel(uint16_t x, uint16_t y, uint8_t level, const char* mode) {
  hal::UpdateMode chosen = hal::UpdateMode::kDu;
  if (!mode_or_default(mode, chosen)) return false;
  if (!g_attached) return true;
  draw_pixel(root(), x, y, level, chosen, mode != nullptr);
  the_band_may_be_gone(x, y, 1, 1);
  return true;
}

// **A box of the view turned over** (0.178.0): the same primitive a canvas has, on the page, for a part of the page that
// says "this is the one" without a grey (docs/30).
bool invert(uint16_t x, uint16_t y, uint16_t w, uint16_t h, const char* mode) {
  hal::UpdateMode chosen = hal::UpdateMode::kDu;
  if (!mode_or_default(mode, chosen)) return false;
  if (!g_attached) return true;
  draw_invert(root(), x, y, w, h, chosen, mode != nullptr);
  the_band_may_be_gone(x, y, w, h);
  return true;
}

uint8_t damage_count() { return root().damage_count; }

const Damage& damage(uint8_t index) {
  static const Damage kNone;
  if (index >= root().damage_count) return kNone;
  return root().damage[index];
}

const Canvas* at(int16_t slot) { return find(slot); }

bool create(uint16_t width, uint16_t height, int16_t parent, bool with_view, int16_t& slot) {
  pal::MemoryTag who_asks(pal::kMemoryUi, shell::app_id());
  slot = kNoSlot;
  const int16_t holder = (parent < 0) ? 0 : parent;
  // **A control with no room in its father is not made**: it would hold a frame that no composition would
  // ever reach (docs/90).
  if (!live(holder)) return false;
  // The same rule as the view: a canvas is a whole number of bytes wide, or a byte would hold the last
  // pixel of one line and the first of the next (docs/50).
  width = static_cast<uint16_t>(width & ~1u);
  if (width == 0 || height == 0) return false;
  // **The first free slot of the table, and a table with none grows** (0.193.0): a page that fills it is a page with more controls than
  // the memory holds, and the refusal is the memory's and not a number of this file (docs/75, docs/90).
  int16_t free_slot = a_free_slot();
  if (free_slot < 0 && make_room()) free_slot = a_free_slot();
  if (free_slot < 0) return false;
  Canvas& made = g_canvases[free_slot];
  made = Canvas{};
  made.in_use = true;
  made.width = width;
  made.height = height;
  // **The height the app asked for is kept** (0.200.67): a control inside a grid is resized by the grid, and the number
  // the app wrote is the only thing that says how tall its cell has to be (docs/30, docs/90).
  made.fit_h = height;
  made.stride = static_cast<uint16_t>(width / 2);
  if (with_view) {
    made.bytes = static_cast<uint32_t>(made.stride) * height;
    void* block = [&]() {
      // **The PSRAM is a device of this board**: a block taken from it is a call like any other (docs/75).
      meter::Scope scope(meter::kExtraAlloc);
      return pal::extra_memory().allocate(made.bytes, true);
    }();
    if (block == nullptr) {
      made = Canvas{};
      return false;
    }
    made.bits = static_cast<uint8_t*>(block);
    memset(made.bits, 0xFF, made.bytes);
  }
  made.generation = ++g_generation;
  // **Into its father, at the end**: the father is set by `attach_to`, which is also the only place that knows the
  // order of the layers, so a canvas made here goes through the same door as one that changes father (docs/90).
  if (!attach_to(free_slot, holder)) {
    g_canvases[free_slot] = Canvas{};
    return false;
  }
  slot = free_slot;
  return true;
}

bool release(int16_t slot) {
  // The view of the app is the system's: an app gives back what it made and nothing else (docs/90).
  if (slot == 0 || !live(slot)) return false;
  // **It is asked for, not done**: the pixels are still on the page and the buffer is still in use until
  // the next present has painted over them (docs/90).
  request_release(slot, true);
  return true;
}

// What has been asked to go away is given back **after the page is clean**, and the buffer is wiped on the
// way out. Anything that still points at one of these slots answers `E_INVAL`, because the object of the
// app was told at the moment it asked (docs/90).
static void sweep_released() {
  for (uint16_t i = 1; i < g_canvas_count; ++i) {
    if (g_canvases[i].in_use && g_canvases[i].pending_release) {
      release_slot(static_cast<int16_t>(i));
    }
  }
}

bool reparent(int16_t slot, int16_t parent) {
  const int16_t holder = (parent < 0) ? 0 : parent;
  const int16_t was = parent_of(slot);
  const Canvas* canvas = find(slot);
  if (canvas == nullptr || !attach_to(slot, holder)) return false;
  // The father it leaves owes exactly the rectangle it was occupying; the new father owes nothing (the
  // child is composed over it) and the child paints itself again because its place is now read in another
  // frame (docs/90).
  if (was >= 0) invalidate_rect(was, canvas->x, canvas->y, canvas->width, canvas->height);
  invalidate(slot);
  return true;
}

bool mark_paints_itself(int16_t slot, bool on) {
  Canvas* canvas = find(slot);
  if (canvas == nullptr) return false;
  canvas->paints_itself = on;
  return true;
}

bool mark_card(int16_t slot) {
  Canvas* canvas = find(slot);
  if (canvas == nullptr) return false;
  canvas->card = true;
  return true;
}

int16_t parent_of(int16_t slot) {
  const Canvas* target = find(slot);
  return (target != nullptr) ? target->parent : kNoSlot;
}

// **Marks this canvas and every canvas that holds it** as needing a redraw: a child that moved left its
// pixels inside its father's buffer, and the father is the one that has to paint them over —which it
// does when its own `on_draw` paints its canvas from scratch— (docs/90).
bool invalidate_rect(int16_t slot, uint16_t x, uint16_t y, uint16_t w, uint16_t h) {
  Canvas* canvas = find(slot);
  if (canvas == nullptr) return false;
  canvas->needs_draw = true;
  if (canvas->redraw_w <= 0 || canvas->redraw_h <= 0) {
    canvas->redraw_x = x;
    canvas->redraw_y = y;
    canvas->redraw_w = w;
    canvas->redraw_h = h;
    return true;
  }
  // Two reasons to repaint the same control become one box: the union of the two.
  const int32_t x1 = static_cast<int32_t>(x + w);
  const int32_t y1 = static_cast<int32_t>(y + h);
  int32_t keep_x1 = canvas->redraw_x + canvas->redraw_w;
  int32_t keep_y1 = canvas->redraw_y + canvas->redraw_h;
  if (x < canvas->redraw_x) canvas->redraw_x = x;
  if (y < canvas->redraw_y) canvas->redraw_y = y;
  if (x1 > keep_x1) keep_x1 = x1;
  if (y1 > keep_y1) keep_y1 = y1;
  canvas->redraw_w = keep_x1 - canvas->redraw_x;
  canvas->redraw_h = keep_y1 - canvas->redraw_y;
  return true;
}

// **It does not go up to the fathers, and that is on purpose.** A control that changed its own pixels is a
// control whose layer is composed over its father again at the next present: the father has nothing of its
// own to paint. What the father owes is what a child **leaves behind** —a move, a canvas going away— and
// those reasons say so explicitly, with the rectangle, where they happen (docs/90).
bool invalidate(int16_t slot) {
  Canvas* canvas = find(slot);
  if (canvas == nullptr) return false;
  // **A control that repaints itself whole has no block to remember** (0.168.2): the app changed the text, the cursor or the
  // size, and the box of the caret of the draw before is a rectangle that may not be where the new one is.
  canvas->caret_box = false;
  // **And a father that paints itself whole owes what its children had there** (0.168.4): the paper of a grid covers the
  // canvases of its cells, and a child with nothing changed of its own is never composed again —so the picture stayed under
  // the paper and the name, which has no canvas at all, was gone from the glass for good—. That is what the owner sees as
  // *«the effect of losing the content is when I use the focus»*: the ring of a cell invalidates the grid, the grid paints its
  // whole box and the cells it holds are not asked for their buffers. Asking them is exactly the rule of the composition,
  // the father asks every child, and it is done here so that no control has to remember it (docs/30, docs/90).
  //
  // **The rectangle of a child goes back to the damage list here and not in `invalidate_rect`** (0.169.2): that call is
  // also how a father is told which hole a child left behind —a move, a canvas going away—, and its rectangle is in the
  // father's pixels and not in the child's, so damaging it there painted the page at the wrong place *and* twice: the case
  // the suite found was two paints of a whole page where one control had moved (docs/30, docs/90). The quality is `gl16`
  // because the paper that covered the child was painted with a wash and a `du` on top of it keeps the ghost.
  //
  // **And only a father that paints into the canvas that holds it can cover them**: a control with a buffer of its own
  // composes its children into it, so its own drawing never takes their pixels away; one without a buffer paints straight
  // into the canvas of the glass, which is the paper of the grid over the cells of the launcher (docs/30, docs/90).
  for (int16_t index = canvas->first_child; index != kNoSlot; index = g_canvases[index].next_sibling) {
    if (!live(index) || g_canvases[index].pending_release) continue;
    Canvas& child = g_canvases[index];
    if (canvas->bits == nullptr && child.bits != nullptr) {
      damage_add(child, 0, 0, child.width, child.height, hal::UpdateMode::kGl16);
    }
    invalidate(index);
  }
  return invalidate_rect(slot, 0, 0, canvas->width, canvas->height);
}

bool begin_draw(int16_t slot) {
  Canvas* canvas = find(slot);
  if (canvas == nullptr) return false;
  if (canvas->redraw_w <= 0 || canvas->redraw_h <= 0) {
    canvas->redraw_x = 0;
    canvas->redraw_y = 0;
    canvas->redraw_w = canvas->width;
    canvas->redraw_h = canvas->height;
  }
  canvas->in_draw = true;
  return true;
}

bool end_draw(int16_t slot) {
  Canvas* canvas = find(slot);
  if (canvas == nullptr) return false;
  canvas->in_draw = false;
  canvas->needs_draw = false;
  canvas->redraw_x = 0;
  canvas->redraw_y = 0;
  canvas->redraw_w = 0;
  canvas->redraw_h = 0;
  return true;
}

// **The pixels of a control reach the canvas that holds it now and not at the end of the turn** (0.189.9): the layers of a
// page are the order of its children, and the two halves of a present —every `on_draw` first, every composition after— put
// a control without a buffer under the buffers of its brothers whatever their order is. The bar of a menu paints its row
// **and the card of the open menu** straight into the page, and the box of the terminal, composed afterwards, took the card
// away: `File` unfolded in the kernel and the glass never saw it (the editor and the shell, both of them, found on the
// emulator; docs/30, docs/90).
//
// The offsets are the ones `compose_tree` uses: the origin of the control is the sum of every place between it and the first
// canvas that paints, which is the canvas its damage lands on.
bool compose_self(int16_t slot) {
  const Canvas* control = find(slot);
  if (control == nullptr || control->bits == nullptr || control->parent < 0) return false;
  const int16_t holder = painting_holder(control->parent);
  if (holder < 0 || g_canvases[holder].bits == nullptr) return false;
  if (control->damage_count == 0) return true;
  int32_t offset_x = 0;
  int32_t offset_y = 0;
  for (int16_t walk = slot; walk != holder && walk >= 0; walk = g_canvases[walk].parent) {
    offset_x += g_canvases[walk].x;
    offset_y += g_canvases[walk].y;
  }
  Canvas& into = g_canvases[holder];
  for (uint8_t d = 0; d < control->damage_count; ++d) {
    compose_region(into, g_canvases[slot], offset_x, offset_y, g_canvases[slot].damage[d]);
  }
  g_canvases[slot].damage_count = 0;
  // **And the page is not the white one the system handed over any more**: the same two things `compose_tree` says when a
  // control's pixels reach the view, because a page that composed its ink here and said nothing would have a `ui.clear(15)`
  // for free and keep the ghost of the control that had just painted on it (docs/30, docs/50).
  if (holder == 0) {
    g_page_owes_nothing = false;
    g_ink_on_the_view = true;
  }
  return true;
}

bool needs_draw(int16_t slot) {
  const Canvas* target = find(slot);
  return (target != nullptr) && target->needs_draw;
}

bool mark_drawn(int16_t slot) {
  Canvas* target = find(slot);
  if (target == nullptr) return false;
  target->needs_draw = false;
  return true;
}

uint16_t generation_of(int16_t slot) {
  const Canvas* target = find(slot);
  return (target != nullptr) ? target->generation : 0;
}

bool place(int16_t slot, uint16_t x, uint16_t y) {
  Canvas* target = find(slot);
  if (target == nullptr) return false;
  if (target->x != x || target->y != y) {
    // **The place the child leaves is owed to the first control that paints**, which may be a grandfather:
    // a box inside a panel holds children but paints nothing, so it is the panel that has to paint over
    // the hole, in the panel's own pixels (docs/90).
    const int16_t painter = painting_holder(target->parent);
    if (painter >= 0) {
      int32_t offset_x = 0;
      int32_t offset_y = 0;
      for (int16_t walk = slot; walk != painter && walk >= 0; walk = g_canvases[walk].parent) {
        offset_x += g_canvases[walk].x;
        offset_y += g_canvases[walk].y;
      }
      invalidate_rect(painter, static_cast<uint16_t>(offset_x), static_cast<uint16_t>(offset_y),
                      target->width, target->height);
    }
    invalidate(slot);
  }
  target->x = x;
  target->y = y;
  return true;
}

bool canvas_clear(int16_t slot, uint8_t level, const char* mode) {
  hal::UpdateMode chosen = hal::UpdateMode::kDu;
  if (!mode_or_default(mode, chosen)) return false;
  const Canvas* control = find(slot);
  if (control == nullptr || !g_attached) return true;
  // The frame of the control, in the pixels of the canvas that holds it: a control clears its own box and
  // nothing else, and if it has a view of its own that box is the whole view (docs/90).
  const uint16_t width = control->width;
  const uint16_t height = control->height;
  const DrawTarget target = open_draw(slot);
  if (target.canvas == nullptr) return true;
  draw_fill_rect(*target.canvas, static_cast<uint16_t>(target.x), static_cast<uint16_t>(target.y),
                 width, height, level, chosen, mode != nullptr);
  close_draw(target);
  // **A box of paper takes the ink of every control inside it, and nothing asked them for it** (0.186.0): a control is
  // composed into its father only where it has damage of its own, and `place` and `resize` mark only the day they change
  // something —so a page that clears itself and paints its primitives again came back **without the control that had not
  // moved**, and no present put it back. The New button of the 2048 sits at `y` eight and its `x` is measured from the
  // width alone: a view that grew downwards left it exactly where it was, unmarked, and the word came off the glass for
  // ever — *«the new button disappears»* (the paper's owner, 14/11, and the emulator showed the same: the page of a height
  // that changed kept the score and the button off it)—. It is the rule a hole in the page already follows, which is why
  // the helper is the one that fills one (docs/30, docs/90).
  invalidate_covered(slot, 0, 0, width, height, 0, 0, chosen);
  return true;
}

bool canvas_fill_rect(int16_t slot, uint16_t x, uint16_t y, uint16_t w, uint16_t h, uint8_t level,
                      const char* mode) {
  hal::UpdateMode chosen = hal::UpdateMode::kDu;
  if (!mode_or_default(mode, chosen)) return false;
  if (!g_attached) return true;
  const DrawTarget target = open_draw(slot);
  if (target.canvas == nullptr) return true;
  draw_fill_rect(*target.canvas, static_cast<uint16_t>(target.x + x),
                 static_cast<uint16_t>(target.y + y), w, h, level, chosen, mode != nullptr);
  close_draw(target);
  return true;
}

// **A picture, from a file of the volume to the pixels of the canvas** (docs/30): the size the app asks for
// —or the size of the picture— scaled as it is read, cut to the canvas and to what the control owes, and the
// damage left where it landed. The file is read into the app's extra memory and the decoder's block with it,
// and both go back before this returns: a picture is on the page, not in the heap (docs/75).
// **The bucket: a region of one tone that turns into another tone** (0.192.47, the owner: *«Make a paint bucket»*). It is a primitive of the
// canvas and not a loop of Lua: the page of a drawing is hundreds of kilobytes of four bits, and bringing it to the interpreter to bring it back
// painted would be the memory of an app paid for by a tool. The walk is the classic scanline one —a run of the same level is filled and
// every contiguous run of the rows above and below it is a seed— with the stack of spans in the extra memory, and what is left with no
// room in the stack is said: the region is not finished and what is painted is the real thing (docs/30, docs/50).
uint8_t level_at(const Canvas& canvas, int32_t x, int32_t y) {
  const uint8_t byte = canvas.bits[static_cast<uint32_t>(y) * canvas.stride + static_cast<uint32_t>(x) / 2];
  return ((x & 1) == 0) ? static_cast<uint8_t>((byte >> 4) & 0x0F) : static_cast<uint8_t>(byte & 0x0F);
}

bool canvas_flood(int16_t slot, uint16_t x, uint16_t y, uint8_t level, const char* mode) {
  hal::UpdateMode chosen = hal::UpdateMode::kDu;
  if (!mode_or_default(mode, chosen)) return false;
  if (!g_attached || level > 15) return true;
  Canvas* canvas = find(slot);
  if (canvas == nullptr || canvas->bits == nullptr) return false;
  if (x >= canvas->width || y >= canvas->height) return false;
  const uint8_t was = level_at(*canvas, x, y);
  if (was == level) return true;
  struct Span {
    int32_t x;
    int32_t y;
  };
  const int32_t kSpans = 512;
  void* block = pal::extra_memory().allocate(static_cast<size_t>(kSpans) * sizeof(Span), true);
  if (block == nullptr) return false;
  Span* stack = static_cast<Span*>(block);
  int32_t count = 0;
  stack[count].x = x;
  stack[count].y = y;
  ++count;
  int32_t left = canvas->width;
  int32_t top = canvas->height;
  int32_t right = -1;
  int32_t bottom = -1;
  while (count > 0) {
    const Span seed = stack[--count];
    if (level_at(*canvas, seed.x, seed.y) != was) continue;
    int32_t from = seed.x;
    int32_t to = seed.x;
    while (from > 0 && level_at(*canvas, from - 1, seed.y) == was) --from;
    while (to + 1 < canvas->width && level_at(*canvas, to + 1, seed.y) == was) ++to;
    for (int32_t at = from; at <= to; ++at) put_pixel(*canvas, at, seed.y, level);
    if (from < left) left = from;
    if (to > right) right = to;
    if (seed.y < top) top = seed.y;
    if (seed.y > bottom) bottom = seed.y;
    for (int32_t dy = -1; dy <= 1; dy += 2) {
      const int32_t near = seed.y + dy;
      if (near < 0 || near >= canvas->height) continue;
      int32_t at = from;
      while (at <= to) {
        if (level_at(*canvas, at, near) != was) {
          ++at;
          continue;
        }
        if (count < kSpans) {
          stack[count].x = at;
          stack[count].y = near;
          ++count;
        }
        while (at <= to && level_at(*canvas, at, near) == was) ++at;
      }
    }
  }
  pal::extra_memory().release(block);
  if (right < left || bottom < top) return true;
  note_level(level);
  damage_add(*canvas, static_cast<uint16_t>(left), static_cast<uint16_t>(top),
             static_cast<uint16_t>(right - left + 1), static_cast<uint16_t>(bottom - top + 1), chosen,
             mode != nullptr);
  return true;
}

namespace {

// **A sprite of a TPK2 pack** (docs/30): a path `pack#name` selects one RLE2 frame inside the pack, so the
// tiles live in one file instead of hundreds of PNGs that each cost a flash block. The header has a small
// FNV-1a hash table and a fixed 56-byte directory entry per sprite.
const uint32_t kPackHeader = 16;
const uint32_t kPackName = 48;
// **Version 1 is 56 bytes an entry** (name, offset, size) and **version 2 is 64**: the last eight are the box of
// the sprite —its width and height and the anchor where it stands in the room— so the anchor travels in the pack
// with the picture and there is no table of boxes beside it (docs/30, docs/75).
const uint32_t kPackEntry = 56;
const uint32_t kPackEntryBox = 64;
const uint32_t kPackBoxAt = 56;
const uint16_t kPackVersionBox = 2;

uint16_t pack_u16(const uint8_t* bytes) {
  return static_cast<uint16_t>(bytes[0] | (bytes[1] << 8));
}

uint32_t pack_u32(const uint8_t* bytes) {
  return static_cast<uint32_t>(bytes[0]) | (static_cast<uint32_t>(bytes[1]) << 8) |
         (static_cast<uint32_t>(bytes[2]) << 16) | (static_cast<uint32_t>(bytes[3]) << 24);
}

uint32_t pack_hash(const char* name) {
  uint32_t value = 2166136261u;
  for (const unsigned char* at = reinterpret_cast<const unsigned char*>(name); *at != '\0'; ++at) {
    value ^= *at;
    value *= 16777619u;
  }
  return value;
}

bool pack_version_ok(uint16_t version) {
  return version == 1 || version == kPackVersionBox;
}

uint32_t pack_entry_bytes(uint16_t version) {
  return (version == kPackVersionBox) ? kPackEntryBox : kPackEntry;
}

// **The box of a sprite, in the entry of a version 2 pack**: `w` and `h` are its picture and `ax`, `ay` the
// point of it that stands on the cell of the room (docs/30, docs/75).
struct PackBox {
  uint16_t w = 0;
  uint16_t h = 0;
  int16_t ax = 0;
  int16_t ay = 0;
  bool there = false;
};

void pack_box_parse(const uint8_t* entry, uint16_t version, PackBox& box) {
  box = PackBox{};
  if (version != kPackVersionBox) return;
  box.w = pack_u16(entry + kPackBoxAt);
  box.h = pack_u16(entry + kPackBoxAt + 2);
  box.ax = static_cast<int16_t>(pack_u16(entry + kPackBoxAt + 4));
  box.ay = static_cast<int16_t>(pack_u16(entry + kPackBoxAt + 6));
  box.there = true;
}

// **A sprite cut out of an RLE2 atlas** (docs/30): when the sprites of a pack share a sheet, the directory payload
// of a sprite is a `CRP2` descriptor —the atlas offset and size, the rectangle of the sprite and the rectangles of
// the sprites packed inside it that the draw must clear— and the kernel cuts the rectangle out of the atlas.
const uint32_t kPackCropHeader = 24;
const uint8_t kPackCropErase = 4;

struct PackCrop {
  bool crop = false;
  uint16_t x = 0;
  uint16_t y = 0;
  uint16_t w = 0;
  uint16_t h = 0;
  uint8_t erase_count = 0;
  uint16_t erase[kPackCropErase][4] = {};
};

bool pack_crop_parse(const uint8_t* payload, uint32_t size, PackCrop& crop, uint32_t& atlas_at,
                     uint32_t& atlas_size) {
  if (size < kPackCropHeader || memcmp(payload, "CRP2", 4) != 0) return false;
  atlas_at = pack_u32(payload + 4);
  atlas_size = pack_u32(payload + 8);
  crop.x = pack_u16(payload + 12);
  crop.y = pack_u16(payload + 14);
  crop.w = pack_u16(payload + 16);
  crop.h = pack_u16(payload + 18);
  const uint16_t count = pack_u16(payload + 20);
  if (count > kPackCropErase || kPackCropHeader + static_cast<uint32_t>(count) * 8u > size) return false;
  crop.erase_count = static_cast<uint8_t>(count);
  for (uint16_t i = 0; i < count; ++i) {
    const uint8_t* at = payload + kPackCropHeader + static_cast<uint32_t>(i) * 8u;
    crop.erase[i][0] = pack_u16(at + 0);
    crop.erase[i][1] = pack_u16(at + 2);
    crop.erase[i][2] = pack_u16(at + 4);
    crop.erase[i][3] = pack_u16(at + 6);
  }
  crop.crop = true;
  return true;
}

const uint8_t* pack_preload(const char* full, uint32_t& bytes, const hal::Stat* known = nullptr) {
  bytes = 0;
  const uint64_t hash = pack_path_hash(full);
  for (uint8_t i = 0; i < kPackCacheSlots; ++i) {
    CachedPack& slot = g_cached_packs[i];
    if (slot.path_hash == 0 || slot.path_hash != hash) continue;
    if (slot.block == nullptr) return nullptr;
    slot.last_used = ++g_cached_pack_tick;
    bytes = slot.bytes;
    return static_cast<const uint8_t*>(slot.block);
  }
  if (pack_cache_failed(hash)) return nullptr;
  hal::Stat info;
  if (known != nullptr) info = *known;
  else if (!vfs::stat(full, info)) info.type = hal::NodeType::kNone;
  if (info.type != hal::NodeType::kFile || info.size < kPackHeader) {
    pack_cache_record_failure(hash);
    log_printf(pal::kLogWarn, "UI", "pack %s: not a pack on the card, its sprites are read one by one", full);
    return nullptr;
  }
  // **A board with no PSRAM keeps the half megabyte budget**: `has_the_extra` is the board's
  // answer and the total is shared by all slots (docs/75).
  const bool has_extra = pal::extra_memory().has_the_extra();
  const size_t budget = has_extra ? kPackPreloadPsramBytes : kPackPreloadBytes;
  if (info.size > budget) {
    pack_cache_record_failure(hash);
    log_printf(pal::kLogWarn, "UI", "pack %s: %u B over the %u B budget, its sprites are read from the card", full,
               static_cast<unsigned>(info.size), static_cast<unsigned>(budget));
    return nullptr;
  }
  // **The arena first**: the whole budget is asked once and every pack is carved out of it, so a fragmented
  // extra memory cannot leave the biggest packs out (docs/75).
  const bool arena = pack_arena_open(budget, has_extra);
  const size_t real = arena ? 0 : pal::extra_memory().allocation_bytes(info.size);
  // **Evicting by budget and by the reserve is what the caches decide**: when even that leaves no room,
  // the ask goes to the door that relieves the caches and the session memories once (docs/75).
  pack_cache_make_room(info.size, budget, real);
  uint8_t slot_index = pack_cache_free_slot();
  if (slot_index == kPackCacheSlots) {
    if (!pack_cache_evict_one()) {
      pack_cache_record_failure(hash);
      return nullptr;
    }
    slot_index = pack_cache_free_slot();
    if (slot_index == kPackCacheSlots) {
      pack_cache_record_failure(hash);
      return nullptr;
    }
  }
  void* block = nullptr;
  uint32_t arena_at = kNotInArena;
  if (arena) {
    arena_at = pack_arena_room(info.size);
    while (arena_at == kNotInArena && pack_cache_evict_one()) {
      slot_index = pack_cache_free_slot();
      arena_at = pack_arena_room(info.size);
    }
    if (arena_at != kNotInArena) block = g_pack_arena.base + arena_at;
  } else {
    meter::Scope scope(meter::kExtraAlloc);
    block = has_extra ? pal::extra_memory().allocate_in_the_extra(info.size)
                      : pal::extra_memory().allocate(info.size, true);
  }
  if (block == nullptr) {
    pack_cache_record_failure(hash);
    const pal::MemoryLeft left = pal::memory_left(true, false);
    log_printf(pal::kLogWarn, "UI",
               "pack %s: no contiguous %u B of the extra memory (%u B free), its sprites are read from the card",
               full, static_cast<unsigned>(info.size), static_cast<unsigned>(left.free_bytes));
    return nullptr;
  }
  const bool carved = arena_at != kNotInArena;
  size_t got = 0;
  if (!vfs::read_file(full, static_cast<char*>(block), info.size, got) || got != info.size) {
    if (!carved) {
      meter::Scope scope(meter::kExtraRelease);
      pal::extra_memory().release(block);
    }
    pack_cache_record_failure(hash);
    pack_arena_close();
    return nullptr;
  }
  const uint8_t* data = static_cast<const uint8_t*>(block);
  if (memcmp(data, "TPK2", 4) != 0 || !pack_version_ok(pack_u16(data + 4))) {
    if (!carved) {
      meter::Scope scope(meter::kExtraRelease);
      pal::extra_memory().release(block);
    }
    pack_cache_record_failure(hash);
    pack_arena_close();
    log_printf(pal::kLogWarn, "UI", "pack %s: not a TPK2 pack, its sprites are read from the card", full);
    return nullptr;
  }
  CachedPack& slot = g_cached_packs[slot_index];
  slot.block = block;
  slot.in_arena = carved;
  slot.arena_at = carved ? arena_at : 0;
  slot.bytes = static_cast<uint32_t>(info.size);
  slot.last_used = ++g_cached_pack_tick;
  slot.path_hash = hash;
  slot.generation = ++g_pack_generation;
  if (slot.generation == 0) slot.generation = ++g_pack_generation;
  slot.mtime = info.mtime;
  g_cached_pack_bytes += slot.bytes;
  bytes = slot.bytes;
  return data;
}

bool pack_find(const uint8_t* data, uint32_t len, const char* sprite, uint32_t& offset,
               uint32_t& size, PackBox& box) {
  offset = 0;
  size = 0;
  box = PackBox{};
  if (len < kPackHeader || memcmp(data, "TPK2", 4) != 0) return false;
  const uint16_t version = pack_u16(data + 4);
  if (!pack_version_ok(version)) return false;
  const uint16_t count = pack_u16(data + 6);
  const uint16_t buckets = pack_u16(data + 8);
  const uint32_t directory_offset = pack_u32(data + 12);
  if (count == 0 || buckets == 0) return false;
  if (directory_offset > len) return false;
  if (static_cast<uint64_t>(kPackHeader) + static_cast<uint64_t>(buckets) * 2u > len) return false;
  const uint32_t entry_bytes = pack_entry_bytes(version);
  uint32_t bucket = pack_hash(sprite) % buckets;
  for (uint32_t probe = 0; probe < buckets; ++probe) {
    const uint8_t* slot = data + kPackHeader + bucket * 2u;
    const uint16_t index = pack_u16(slot);
    if (index == 0 || index > count) return false;
    const uint64_t entry_at =
        static_cast<uint64_t>(directory_offset) + static_cast<uint64_t>(index - 1u) * entry_bytes;
    if (entry_at + entry_bytes > len) return false;
    const uint8_t* entry = data + static_cast<uint32_t>(entry_at);
    if (strncmp(reinterpret_cast<const char*>(entry), sprite, kPackName) == 0) {
      const uint32_t at = pack_u32(entry + kPackName);
      const uint32_t frames_bytes = pack_u32(entry + kPackName + 4);
      if (frames_bytes < 8 || at < kPackHeader ||
          static_cast<uint64_t>(at) + frames_bytes > len) {
        return false;
      }
      offset = at;
      size = frames_bytes;
      pack_box_parse(entry, version, box);
      return true;
    }
    bucket = (bucket + 1u) % buckets;
  }
  return false;
}

bool pack_find_on_storage(hal::IStorage* storage, hal::FileSlot& slot, uint32_t pack_bytes, const char* sprite,
                          uint32_t& offset, uint32_t& size, PackBox& box) {
  offset = 0;
  size = 0;
  box = PackBox{};
  uint8_t head[kPackHeader];
  if (storage->read(slot, head, kPackHeader) != static_cast<int32_t>(kPackHeader) ||
      memcmp(head, "TPK2", 4) != 0 || !pack_version_ok(pack_u16(head + 4))) {
    return false;
  }
  const uint16_t version = pack_u16(head + 4);
  const uint16_t count = pack_u16(head + 6);
  const uint16_t buckets = pack_u16(head + 8);
  const uint32_t directory_offset = pack_u32(head + 12);
  const uint32_t entry_bytes = pack_entry_bytes(version);
  if (count == 0 || buckets == 0) return false;
  uint32_t bucket = pack_hash(sprite) % buckets;
  for (uint32_t probe = 0; probe < buckets; ++probe) {
    uint8_t raw[2];
    if (!storage->seek(slot, kPackHeader + bucket * 2u)) return false;
    if (storage->read(slot, raw, 2) != 2) return false;
    const uint16_t index = pack_u16(raw);
    if (index == 0 || index > count) return false;
    uint8_t entry[kPackEntryBox];
    if (!storage->seek(slot, directory_offset + static_cast<uint32_t>(index - 1u) * entry_bytes)) return false;
    if (storage->read(slot, entry, entry_bytes) != static_cast<int32_t>(entry_bytes)) return false;
    if (strncmp(reinterpret_cast<const char*>(entry), sprite, kPackName) == 0) {
      offset = pack_u32(entry + kPackName);
      size = pack_u32(entry + kPackName + 4);
      if (size < 8 || offset < kPackHeader || static_cast<uint64_t>(offset) + size > pack_bytes) return false;
      pack_box_parse(entry, version, box);
      return true;
    }
    bucket = (bucket + 1u) % buckets;
  }
  return false;
}

bool pack_read_sprite(const char* full, const char* sprite, void*& block, size_t& bytes,
                      const uint8_t*& frame, PackCrop& crop, const char*& why,
                      const hal::Stat* known = nullptr) {
  block = nullptr;
  bytes = 0;
  frame = nullptr;
  why = nullptr;
  crop = PackCrop{};
  if (sprite == nullptr || strlen(sprite) >= kPackName) {
    why = "there is no such picture";
    return false;
  }
  uint32_t preloaded_bytes = 0;
  if (const uint8_t* preloaded = pack_preload(full, preloaded_bytes, known)) {
    uint32_t offset = 0;
    uint32_t size = 0;
    PackBox box;
    if (!pack_find(preloaded, preloaded_bytes, sprite, offset, size, box)) {
      why = "there is no such picture";
      return false;
    }
    const uint8_t* payload = preloaded + offset;
    if (size >= 4 && memcmp(payload, "CRP2", 4) == 0) {
      uint32_t atlas_at = 0;
      uint32_t atlas_size = 0;
      if (!pack_crop_parse(payload, size, crop, atlas_at, atlas_size) || atlas_at < kPackHeader ||
          atlas_size < 8 || static_cast<uint64_t>(atlas_at) + atlas_size > preloaded_bytes) {
        why = "the sprite is not in its atlas";
        return false;
      }
      if (atlas_size > kImageFileBytes) {
        why = "a picture is up to two megabytes";
        return false;
      }
      bytes = atlas_size;
      frame = preloaded + atlas_at;
      return true;
    }
    if (size > kImageFileBytes) {
      why = "a picture is up to two megabytes";
      return false;
    }
    bytes = size;
    frame = payload;
    return true;
  }
  hal::IStorage* storage = nullptr;
  char rel[128];
  if (!vfs::resolve(full, storage, rel, sizeof(rel))) {
    why = "there is no such picture";
    return false;
  }
  hal::Stat pack_stat;
  if (known != nullptr) pack_stat = *known;
  else if (!vfs::stat(full, pack_stat) || pack_stat.type != hal::NodeType::kFile) {
    why = "there is no such picture";
    return false;
  }
  hal::FileSlot slot;
  if (!storage->open(rel, hal::OpenMode::kRead, slot)) {
    why = "there is no such picture";
    return false;
  }
  uint32_t offset = 0;
  uint32_t size = 0;
  PackBox box;
  if (!pack_find_on_storage(storage, slot, pack_stat.size, sprite, offset, size, box)) {
    storage->close(slot);
    why = "there is no such picture";
    return false;
  }
  if (size > kImageFileBytes) {
    storage->close(slot);
    why = "a picture is up to two megabytes";
    return false;
  }
  {
    meter::Scope scope(meter::kExtraAlloc);
    block = pal::extra_memory().allocate(static_cast<size_t>(size) + 1, true);
  }
  if (block == nullptr) {
    storage->close(slot);
    why = "there is no memory for the file";
    return false;
  }
  bool ok = storage->seek(slot, offset) &&
            storage->read(slot, block, size) == static_cast<int32_t>(size);
  if (!ok) {
    pal::extra_memory().release(block);
    block = nullptr;
    storage->close(slot);
    why = "the picture could not be read";
    return false;
  }
  if (memcmp(block, "CRP2", 4) == 0) {
    uint32_t atlas_at = 0;
    uint32_t atlas_size = 0;
    PackCrop parsed;
    ok = pack_crop_parse(static_cast<const uint8_t*>(block), size, parsed, atlas_at, atlas_size) &&
         atlas_at >= kPackHeader && atlas_size >= 8 && atlas_size <= kImageFileBytes &&
         static_cast<uint64_t>(atlas_at) + atlas_size <= pack_stat.size;
    pal::extra_memory().release(block);
    block = nullptr;
    if (!ok) {
      storage->close(slot);
      why = "the sprite is not in its atlas";
      return false;
    }
    {
      meter::Scope scope(meter::kExtraAlloc);
      block = pal::extra_memory().allocate(static_cast<size_t>(atlas_size) + 1, true);
    }
    if (block == nullptr) {
      storage->close(slot);
      why = "there is no memory for the file";
      return false;
    }
    ok = storage->seek(slot, atlas_at) &&
         storage->read(slot, block, atlas_size) == static_cast<int32_t>(atlas_size);
    storage->close(slot);
    if (!ok) {
      pal::extra_memory().release(block);
      block = nullptr;
      why = "the picture could not be read";
      return false;
    }
    crop = parsed;
    bytes = atlas_size;
    frame = static_cast<const uint8_t*>(block);
    return true;
  }
  storage->close(slot);
  bytes = size;
  frame = static_cast<const uint8_t*>(block);
  return true;
}

}  // namespace

bool canvas_image(int16_t slot, int16_t x, int16_t y, uint16_t w, uint16_t h, const char* path, const char* mode,
                  bool mask, uint8_t silhouette, uint8_t silhouette_level, const char*& code,
                  const char*& reason) {
  pal::MemoryTag who_asks(pal::kMemoryUi, shell::app_id());
  code = "E_INVAL";
  reason = nullptr;
  hal::UpdateMode chosen = hal::UpdateMode::kDu;
  if (!mode_or_default(mode, chosen)) {
    reason = "not a quality of this display";
    return false;
  }
  if (silhouette > kSilhouetteMaxRadius || silhouette_level > 15) {
    reason = "the silhouette is 0 to 5 pixels and a level of 0 to 15";
    return false;
  }
  if (!g_attached) return true;
  const DrawTarget target = open_draw(slot);
  if (target.canvas == nullptr) return true;
  Canvas& canvas = *target.canvas;

  // **A sprite outside what the control owes is not even read** (1.1.93): when the size is given,
  // the destination rectangle is known before the file, so the clipping decides here.
  if (w > 0 && h > 0) {
    int32_t cx = target.x + x - silhouette;
    int32_t cy = target.y + y - silhouette;
    int32_t cw = static_cast<int32_t>(w) + 2 * silhouette;
    int32_t ch = static_cast<int32_t>(h) + 2 * silhouette;
    if (!clip_to_redraw(canvas, cx, cy, cw, ch)) {
      close_draw(target);
      code = nullptr;
      return true;
    }
  }

  char full[128];
  char cache_key[160];
  const char* sprite = nullptr;
  const char* hash = (path != nullptr) ? strchr(path, '#') : nullptr;
  if (hash != nullptr) {
    const size_t base_len = static_cast<size_t>(hash - path);
    if (base_len == 0 || base_len >= sizeof(full) || hash[1] == '\0' ||
        strlen(hash + 1) >= kPackName) {
      close_draw(target);
      reason = "that is not a path an app may name";
      return false;
    }
    char base[128];
    memcpy(base, path, base_len);
    base[base_len] = '\0';
    if (!app_path(base, full, sizeof(full))) {
      close_draw(target);
      reason = "that is not a path an app may name";
      return false;
    }
    sprite = hash + 1;
    const size_t flen = strlen(full);
    const size_t slen = strlen(sprite);
    if (flen + 1u + slen + 1u > sizeof(cache_key)) {
      close_draw(target);
      reason = "that is not a path an app may name";
      return false;
    }
    memcpy(cache_key, full, flen);
    cache_key[flen] = '#';
    memcpy(cache_key + flen + 1u, sprite, slen + 1u);
  } else {
    if (!app_path(path, full, sizeof(full))) {
      close_draw(target);
      reason = "that is not a path an app may name";
      return false;
    }
    snprintf(cache_key, sizeof(cache_key), "%s", full);
  }
  const char* cache_name = (sprite != nullptr) ? cache_key : full;
  const bool app_picture = image_cache_path(cache_name);
  // **A sprite of a pack already in memory asks no card** (docs/30, docs/75): the slot says the bytes are
  // the ones it loaded, and the decoded crop is kept as long as that slot lives.
  CachedPack* pack_slot = (!app_picture && sprite != nullptr) ? pack_cached_slot(full) : nullptr;
  CachedImage* cached = app_picture ? image_cache_lookup(cache_name, nullptr)
                                    : (pack_slot != nullptr
                                           ? image_cache_lookup(cache_name, nullptr, pack_slot->generation)
                                           : nullptr);
  // **A picture is decoded with the processor and not with the bus** (0.190.26, the owner: *«when loading a picture, raises to 240»*):
  // the read and the decoder both happen here, and a page-sized picture is the heaviest thing an app asks for in one call. The
  // paint of it afterwards is not: that goes down by itself when the panel sends (docs/50, docs/60).
  hal::Stat info;
  if (cached == nullptr) {
    // **A hit of the app's read-only room does not ask the flash** (1.2.0): the path and the picture are the
    // same for the life of the app, and `release_images()` clears the table when another app comes.
    power::work_cpu("a picture");
    if (pack_slot != nullptr) {
      info.type = hal::NodeType::kFile;
      info.size = pack_slot->bytes;
      info.mtime = pack_slot->mtime;
    } else {
      if (!vfs::stat(full, info) || info.type != hal::NodeType::kFile) {
        close_draw(target);
        reason = "there is no such picture";
        return false;
      }
      if (info.size == 0 || info.size > kImageFileBytes) {
        close_draw(target);
        reason = "a picture is up to two megabytes";
        return false;
      }
      if (!app_picture) cached = image_cache_lookup(cache_name, &info);
    }
  }
  if (cached != nullptr) {
    const uint32_t asked_w = (w == 0) ? cached->width : w;
    const uint32_t asked_h = (h == 0) ? cached->height : h;
    if (asked_w == 0 || asked_h == 0 || asked_w > 4096 || asked_h > 4096) {
      img::Status bad = img::kBadData;
      close_draw(target);
      reason = image_why(bad, code);
      return false;
    }
    ImageSilhouette sil;
    const uint8_t grow = silhouette;
    ImagePlace place;
    place.canvas = &canvas;
    place.source_w = cached->width;
    place.source_h = cached->height;
    place.x = target.x + x;
    place.y = target.y + y;
    place.w = static_cast<int32_t>(asked_w);
    place.h = static_cast<int32_t>(asked_h);
    place.alpha_skips = mask;
    int32_t cx = place.x - grow;
    int32_t cy = place.y - grow;
    int32_t cw = place.w + 2 * grow;
    int32_t ch = place.h + 2 * grow;
    if (clip_to_redraw(canvas, cx, cy, cw, ch)) {
      place.clip_x0 = (cx > 0) ? cx : 0;
      place.clip_y0 = (cy > 0) ? cy : 0;
      place.clip_x1 = (cx + cw < canvas.width) ? cx + cw : canvas.width;
      place.clip_y1 = (cy + ch < canvas.height) ? cy + ch : canvas.height;
      if (silhouette > 0 &&
          silhouette_start(sil, canvas, place.x, place.y, place.w, place.h, place.clip_x0, place.clip_y0,
                           place.clip_x1, place.clip_y1, silhouette, silhouette_level)) {
        place.sil = &sil;
      }
      image_cache_draw(*cached, place, mask);
      bool painted = false;
      if (sil.active) {
        silhouette_finish(sil);
        painted = sil.painted;
      } else if (silhouette > 0) {
        painted = silhouette_paint_cached_direct(*cached, place, silhouette, silhouette_level);
      }
      if (place.wrote || painted) {
        const uint16_t damage_x = static_cast<uint16_t>(place.clip_x0);
        const uint16_t damage_y = static_cast<uint16_t>(place.clip_y0);
        const uint16_t damage_w = static_cast<uint16_t>(place.clip_x1 - place.clip_x0);
        const uint16_t damage_h = static_cast<uint16_t>(place.clip_y1 - place.clip_y0);
        damage_add(canvas, damage_x, damage_y, damage_w, damage_h, chosen, mode != nullptr);
      }
    }
    silhouette_free(sil);
    close_draw(target);
    code = nullptr;
    return true;
  }
  PackInUse held_pack(sprite != nullptr ? full : nullptr);
  void* file = nullptr;
  const uint8_t* frame = nullptr;
  size_t read = 0;
  PackCrop crop;
  if (sprite != nullptr) {
    const char* why = nullptr;
    if (!pack_read_sprite(full, sprite, file, read, frame, crop, why, &info)) {
      close_draw(target);
      reason = (why != nullptr) ? why : "there is no such picture";
      return false;
    }
    if (pack_slot == nullptr && !app_picture) pack_slot = pack_cached_slot(full);
    if (pack_slot != nullptr) {
      info.size = pack_slot->bytes;
      info.mtime = pack_slot->mtime;
    }
  } else {
    {
      meter::Scope scope(meter::kExtraAlloc);
      file = pal::extra_memory().allocate(static_cast<size_t>(info.size) + 1, true);
    }
    if (file == nullptr) {
      close_draw(target);
      reason = "there is no memory for the file";
      return false;
    }
    char* bytes = static_cast<char*>(file);
    if (!vfs::read_file(full, bytes, static_cast<size_t>(info.size), read)) {
      pal::extra_memory().release(file);
      close_draw(target);
      reason = "the picture could not be read";
      return false;
    }
    frame = static_cast<const uint8_t*>(file);
  }
  const uint8_t* data = frame;
  const bool pack_picture = (sprite != nullptr && !app_picture && pack_slot != nullptr);
  // **A sprite of a pack that could not be preloaded is cached too**: the stat already has its size
  // and time, so the fallback reads and decodes the card once and not on every paint (docs/75).
  const bool pack_sprite = (sprite != nullptr && !app_picture);
  img::Info picture;
  img::Status status = img::kUnknown;
  if (crop.crop) {
    // **A sprite of an atlas is cut at draw time** (docs/30): the atlas says the format and the bounds, and the
    // crop rectangle says the size of the picture that is drawn and cached.
    img::Info atlas;
    status = img::read_info(data, static_cast<uint32_t>(read), atlas);
    if (status == img::kOk) {
      if (atlas.format == nullptr || strcmp(atlas.format, "RLE2") != 0) {
        status = img::kUnsupported;
      } else if (crop.w == 0 || crop.h == 0 ||
                 static_cast<uint32_t>(crop.x) + crop.w > atlas.width ||
                 static_cast<uint32_t>(crop.y) + crop.h > atlas.height) {
        status = img::kBadData;
      } else {
        picture.format = atlas.format;
        picture.width = crop.w;
        picture.height = crop.h;
        picture.depth = atlas.depth;
      }
    }
  } else {
    status = img::read_info(data, static_cast<uint32_t>(read), picture);
  }
  if (status == img::kOk) {
    // **The size it is drawn at**: what the app asked for, or the size of the picture when it asked for
    // nothing (docs/30).
    const uint32_t asked_w = (w == 0) ? picture.width : w;
    const uint32_t asked_h = (h == 0) ? picture.height : h;
    ImagePlace place;
    place.canvas = &canvas;
    place.source_w = picture.width;
    place.source_h = picture.height;
    place.x = target.x + x;
    place.y = target.y + y;
    place.w = static_cast<int32_t>(asked_w);
    place.h = static_cast<int32_t>(asked_h);
    ImageSilhouette sil;
    CachedImage* silhouette_cache = nullptr;
    if (asked_w == 0 || asked_h == 0 || asked_w > 4096 || asked_h > 4096) {
      status = img::kBadData;
    } else {
      const uint8_t grow = silhouette;
      place.alpha_skips = mask;
      int32_t cx = place.x - grow;
      int32_t cy = place.y - grow;
      int32_t cw = place.w + 2 * grow;
      int32_t ch = place.h + 2 * grow;
      if (clip_to_redraw(canvas, cx, cy, cw, ch)) {
        place.clip_x0 = (cx > 0) ? cx : 0;
        place.clip_y0 = (cy > 0) ? cy : 0;
        place.clip_x1 = (cx + cw < canvas.width) ? cx + cw : canvas.width;
        place.clip_y1 = (cy + ch < canvas.height) ? cy + ch : canvas.height;
        if (silhouette > 0 &&
            silhouette_start(sil, canvas, place.x, place.y, place.w, place.h, place.clip_x0, place.clip_y0,
                             place.clip_x1, place.clip_y1, silhouette, silhouette_level)) {
          place.sil = &sil;
        }
        const uint32_t scratch_bytes = img::scratch_bytes(data, static_cast<uint32_t>(read));
        void* scratch = nullptr;
        if (scratch_bytes > 0) {
          if (scratch_bytes > kImageScratchBytes) {
            status = img::kNoRoom;
          } else {
            meter::Scope scope(meter::kExtraAlloc);
            scratch = pal::extra_memory().allocate(scratch_bytes, true);
            if (scratch == nullptr) status = img::kNoRoom;
          }
        }
        void* cache_block = nullptr;
        CachedImage* cache_slot = nullptr;
        ImageCacheFill cache_fill = {};
        uint8_t* cache_path = nullptr;
        uint8_t* cache_pixels = nullptr;
        uint8_t* cache_mask = nullptr;
        size_t cache_total = 0;
        uint32_t cache_stride = 0;
        uint32_t cache_mask_stride = 0;
        const bool compact_cache =
            picture.format != nullptr && strcmp(picture.format, "RLE2") == 0;
        if (status == img::kOk && (image_cache_path(cache_name) || pack_sprite) && picture.width > 0 &&
            picture.height > 0) {
          if (compact_cache) {
            cache_stride = (static_cast<uint32_t>(picture.width) + 3u) / 4u;
            cache_mask_stride = 0;
          } else {
            cache_stride = (static_cast<uint32_t>(picture.width) + 1u) / 2u;
            cache_mask_stride = (static_cast<uint32_t>(picture.width) + 7u) / 8u;
          }
          const size_t pixel_bytes = static_cast<size_t>(cache_stride) * picture.height;
          const size_t mask_bytes = static_cast<size_t>(cache_mask_stride) * picture.height;
          const size_t path_bytes = strlen(cache_name) + 1u;
          const size_t pixels_at = (path_bytes + 3u) & ~static_cast<size_t>(3u);
          cache_total = pixels_at + pixel_bytes + mask_bytes;
          if (cache_total <= kImageCacheEntryBytes && cache_total <= kImageCacheBytes) {
            cache_slot = image_cache_take(cache_total);
            if (cache_slot != nullptr) {
              {
                meter::Scope scope(meter::kExtraAlloc);
                cache_block = pal::extra_memory().has_the_extra()
                                  ? pal::extra_memory().try_allocate_in_the_extra(cache_total)
                                  : pal::extra_memory().try_allocate(cache_total, true);
              }
              if (cache_block != nullptr) {
                cache_path = static_cast<uint8_t*>(cache_block);
                cache_pixels = cache_path + pixels_at;
                cache_mask = compact_cache ? nullptr : cache_pixels + pixel_bytes;
                memcpy(cache_path, cache_name, path_bytes);
                if (cache_mask != nullptr) memset(cache_mask, 0xFF, mask_bytes);
                cache_fill.pixels = cache_pixels;
                cache_fill.mask = cache_mask;
                cache_fill.width = picture.width;
                cache_fill.height = picture.height;
                cache_fill.stride = static_cast<uint16_t>(cache_stride);
                cache_fill.mask_stride = static_cast<uint16_t>(cache_mask_stride);
                cache_fill.place = &place;
                cache_fill.wants_mask = mask || (place.sil != nullptr && place.sil->active);
                cache_fill.compact = compact_cache;
              } else {
                cache_slot = nullptr;
              }
            }
          }
        }
        if (status == img::kOk) {
          // **A mask is one row of the picture and it is the only thing an app pays for one** (0.169.0): the decoder owns it
          // —`kMaxSide / 2 + 1` bytes, 271 for the widest picture of this glass— and hands it to `image_mask_row` a row at a
          // time; the canvas, the file and the scratch are the same whether the app wants transparency or not (docs/75).
          img::RowSink sink(image_row, &place);
          img::RowSink mask_sink(image_mask_row, &place);
          if (cache_block != nullptr) {
            img::RowSink cache_sink(image_cache_fill_row, &cache_fill);
            img::RowSink cache_mask_sink(image_cache_mask_row, &cache_fill);
            if (crop.crop) {
              status = img::decode_rle2_crop(data, static_cast<uint32_t>(read), crop.x, crop.y, crop.w, crop.h,
                                             &crop.erase[0][0], crop.erase_count, cache_sink,
                                             static_cast<uint8_t*>(scratch), scratch_bytes, &cache_mask_sink);
            } else {
              status = img::decode(data, static_cast<uint32_t>(read), cache_sink,
                                   static_cast<uint8_t*>(scratch), scratch_bytes, &cache_mask_sink);
            }
            if (status == img::kOk) {
              CachedImage& entry = *cache_slot;
              entry.block = cache_block;
              entry.path = reinterpret_cast<char*>(cache_path);
              entry.pixels = cache_pixels;
              entry.mask = cache_mask;
              entry.bytes = static_cast<uint32_t>(cache_total);
              entry.file_size = info.size;
              entry.file_mtime = info.mtime;
              entry.last_used = ++g_cached_image_tick;
              entry.width = picture.width;
              entry.height = picture.height;
              entry.stride = static_cast<uint16_t>(cache_stride);
              entry.mask_stride = static_cast<uint16_t>(cache_mask_stride);
              entry.pack_generation = pack_picture ? pack_slot->generation : 0;
              entry.compact = compact_cache;
              g_cached_image_bytes += static_cast<uint32_t>(cache_total);
              silhouette_cache = cache_slot;
              cache_block = nullptr;
            }
          } else {
            const img::RowSink* wanted_mask = nullptr;
            if (mask || (place.sil != nullptr && place.sil->active)) wanted_mask = &mask_sink;
            if (crop.crop) {
              status = img::decode_rle2_crop(data, static_cast<uint32_t>(read), crop.x, crop.y, crop.w, crop.h,
                                             &crop.erase[0][0], crop.erase_count, sink,
                                             static_cast<uint8_t*>(scratch), scratch_bytes, wanted_mask);
            } else {
              status = img::decode(data, static_cast<uint32_t>(read), sink,
                                   static_cast<uint8_t*>(scratch), scratch_bytes, wanted_mask);
            }
          }
          if (status == img::kOk) {
            bool painted = false;
            if (sil.active) {
              silhouette_finish(sil);
              painted = sil.painted;
            } else if (silhouette > 0 && silhouette_cache != nullptr) {
              painted = silhouette_paint_cached_direct(*silhouette_cache, place, silhouette, silhouette_level);
            }
            if (place.wrote || painted) {
              const uint16_t damage_x = static_cast<uint16_t>(place.clip_x0);
              const uint16_t damage_y = static_cast<uint16_t>(place.clip_y0);
              const uint16_t damage_w = static_cast<uint16_t>(place.clip_x1 - place.clip_x0);
              const uint16_t damage_h = static_cast<uint16_t>(place.clip_y1 - place.clip_y0);
              damage_add(canvas, damage_x, damage_y, damage_w, damage_h, chosen, mode != nullptr);
            }
          }
        }
        if (cache_block != nullptr) {
          {
            meter::Scope scope(meter::kExtraRelease);
            pal::extra_memory().release(cache_block);
          }
        }
        if (scratch != nullptr) pal::extra_memory().release(scratch);
      }
      silhouette_free(sil);
    }
  }
  if (file != nullptr) pal::extra_memory().release(file);
  close_draw(target);
  if (status != img::kOk) {
    reason = image_why(status, code);
    return false;
  }
  code = nullptr;
  return true;
}

// **What a picture is, without drawing it**: the family, the size and the depth of the file, for an app that
// lays a page out before it paints it (docs/30).
bool image_info(const char* path, char* format, size_t format_cap, uint16_t& width, uint16_t& height,
                const char*& code, const char*& reason) {
  pal::MemoryTag who_asks(pal::kMemoryUi, shell::app_id());
  code = "E_INVAL";
  reason = nullptr;
  char full[128];
  if (!app_path(path, full, sizeof(full))) {
    reason = "that is not a path an app may name";
    return false;
  }
  hal::Stat info;
  if (!vfs::stat(full, info) || info.type != hal::NodeType::kFile) {
    reason = "there is no such picture";
    return false;
  }
  if (info.size == 0 || info.size > kImageFileBytes) {
    reason = "a picture is up to two megabytes";
    return false;
  }
  void* file = nullptr;
  {
    meter::Scope scope(meter::kExtraAlloc);
    file = pal::extra_memory().allocate(static_cast<size_t>(info.size) + 1, true);
  }
  if (file == nullptr) {
    reason = "there is no memory for the file";
    return false;
  }
  size_t read = 0;
  char* bytes = static_cast<char*>(file);
  const bool ok = vfs::read_file(full, bytes, static_cast<size_t>(info.size), read);
  img::Info picture;
  const img::Status status =
      ok ? img::read_info(reinterpret_cast<const uint8_t*>(bytes), static_cast<uint32_t>(read), picture)
         : img::kTruncated;
  pal::extra_memory().release(file);
  if (!ok) {
    reason = "the picture could not be read";
    return false;
  }
  if (status != img::kOk) {
    reason = image_why(status, code);
    return false;
  }
  code = nullptr;
  snprintf(format, format_cap, "%s", picture.format);
  width = picture.width;
  height = picture.height;
  return true;
}

// **The box of a sprite of a tile pack** (1.2.11, docs/30, docs/75): the path is `pack.tpk#name`, the one
// `ui.image` and `canvas:image` take, and the answer is the width and height of the picture and the anchor its
// pack carries in the directory entry (TPK2 version 2). The table of boxes the app had beside the packs is gone:
// the anchor lives in the pack, with the picture (docs/46 D6). A pack of version 1 has no box and says so.
bool sprite_box(const char* path, uint16_t& width, uint16_t& height, int16_t& anchor_x, int16_t& anchor_y,
                const char*& code, const char*& reason) {
  code = "E_INVAL";
  reason = nullptr;
  const char* hash = (path != nullptr) ? strchr(path, '#') : nullptr;
  if (hash == nullptr) {
    reason = "a box is asked of a sprite of a pack";
    return false;
  }
  const size_t base_len = static_cast<size_t>(hash - path);
  if (base_len == 0 || base_len >= 128 || hash[1] == '\0' || strlen(hash + 1) >= kPackName) {
    reason = "that is not a path an app may name";
    return false;
  }
  const char* sprite = hash + 1;
  char base[128];
  memcpy(base, path, base_len);
  base[base_len] = '\0';
  char full[128];
  if (!app_path(base, full, sizeof(full))) {
    reason = "that is not a path an app may name";
    return false;
  }
  PackBox box;
  uint32_t offset = 0;
  uint32_t size = 0;
  bool found = false;
  uint32_t preloaded_bytes = 0;
  if (const uint8_t* preloaded = pack_preload(full, preloaded_bytes)) {
    found = pack_find(preloaded, preloaded_bytes, sprite, offset, size, box);
  } else {
    hal::IStorage* storage = nullptr;
    char rel[128];
    hal::Stat pack_stat;
    hal::FileSlot slot;
    if (vfs::resolve(full, storage, rel, sizeof(rel)) && vfs::stat(full, pack_stat) &&
        pack_stat.type == hal::NodeType::kFile && storage->open(rel, hal::OpenMode::kRead, slot)) {
      found = pack_find_on_storage(storage, slot, pack_stat.size, sprite, offset, size, box);
      storage->close(slot);
    }
  }
  if (!found) {
    code = "E_NOENT";
    reason = "there is no such picture";
    return false;
  }
  if (!box.there) {
    reason = "the pack carries no box for this sprite";
    return false;
  }
  width = box.w;
  height = box.h;
  anchor_x = box.ax;
  anchor_y = box.ay;
  code = nullptr;
  return true;
}

bool canvas_pixel(int16_t slot, uint16_t x, uint16_t y, uint8_t level, const char* mode) {
  hal::UpdateMode chosen = hal::UpdateMode::kDu;
  if (!mode_or_default(mode, chosen)) return false;
  if (!g_attached) return true;
  const DrawTarget target = open_draw(slot);
  if (target.canvas == nullptr) return true;
  draw_pixel(*target.canvas, static_cast<uint16_t>(target.x + x),
             static_cast<uint16_t>(target.y + y), level, chosen, mode != nullptr);
  close_draw(target);
  return true;
}

uint8_t canvas_damage(int16_t slot) {
  const Canvas* target = find(slot);
  return (target != nullptr) ? target->damage_count : 0;
}

bool canvas_frame(int16_t slot, uint16_t x, uint16_t y, uint16_t w, uint16_t h, uint8_t level,
                  const char* mode) {
  hal::UpdateMode chosen = hal::UpdateMode::kDu;
  if (!mode_or_default(mode, chosen)) return false;
  if (!g_attached) return true;
  const DrawTarget target = open_draw(slot);
  if (target.canvas == nullptr) return true;
  draw_frame(*target.canvas, target.x + x, target.y + y, w, h, clamped(level), chosen, mode != nullptr);
  close_draw(target);
  return true;
}

// **A box of a canvas turned over** (0.178.0): what a cell of a launcher asks for when the dial lands on it, so that the
// picture it holds goes into the black block with its own greys and without the box of its paper (docs/30, docs/92).
bool canvas_invert(int16_t slot, uint16_t x, uint16_t y, uint16_t w, uint16_t h, const char* mode) {
  hal::UpdateMode chosen = hal::UpdateMode::kDu;
  if (!mode_or_default(mode, chosen)) return false;
  if (!g_attached) return true;
  const DrawTarget target = open_draw(slot);
  if (target.canvas == nullptr) return true;
  draw_invert(*target.canvas, static_cast<uint16_t>(target.x + x), static_cast<uint16_t>(target.y + y), w, h,
              chosen, mode != nullptr);
  close_draw(target);
  return true;
}

bool canvas_line(int16_t slot, int16_t x0, int16_t y0, int16_t x1, int16_t y1, uint8_t level,
                 const char* mode) {
  hal::UpdateMode chosen = hal::UpdateMode::kDu;
  if (!mode_or_default(mode, chosen)) return false;
  if (!g_attached) return true;
  const DrawTarget target = open_draw(slot);
  if (target.canvas == nullptr) return true;
  draw_line(*target.canvas, target.x + x0, target.y + y0, target.x + x1, target.y + y1,
            clamped(level), chosen, mode != nullptr);
  close_draw(target);
  return true;
}

bool canvas_circle(int16_t slot, int16_t center_x, int16_t center_y, int16_t radius, uint8_t level,
                   const char* mode) {
  hal::UpdateMode chosen = hal::UpdateMode::kDu;
  if (!mode_or_default(mode, chosen)) return false;
  if (!g_attached || radius < 0) return true;
  const DrawTarget target = open_draw(slot);
  if (target.canvas == nullptr) return true;
  draw_circle(*target.canvas, target.x + center_x, target.y + center_y, radius, clamped(level),
              chosen, mode != nullptr);
  close_draw(target);
  return true;
}

bool canvas_disc(int16_t slot, int16_t center_x, int16_t center_y, int16_t radius, uint8_t level,
                 const char* mode) {
  hal::UpdateMode chosen = hal::UpdateMode::kDu;
  if (!mode_or_default(mode, chosen)) return false;
  if (!g_attached || radius < 0) return true;
  const DrawTarget target = open_draw(slot);
  if (target.canvas == nullptr) return true;
  draw_disc(*target.canvas, target.x + center_x, target.y + center_y, radius, clamped(level),
            chosen, mode != nullptr);
  close_draw(target);
  return true;
}

bool canvas_text(int16_t slot, int16_t x, int16_t y, const char* text, uint8_t scale, uint8_t level,
                 const char* mode) {
  hal::UpdateMode chosen = hal::UpdateMode::kDu;
  if (!mode_or_default(mode, chosen)) return false;
  if (!g_attached || text == nullptr || scale == 0) return true;
  const DrawTarget target = open_draw(slot);
  if (target.canvas == nullptr) return true;
  draw_text(*target.canvas, face_of(target.canvas->face), target.x + x, target.y + y, text, scale,
            clamped(level), chosen, font::Ink(), mode != nullptr);
  close_draw(target);
  return true;
}

// **The same text with the ink a line of a book has** (0.129.0): the bold, the italic and the step off the
// baseline of a `sup`/`sub`, which the faces of this system cannot give and the rectangles of a glyph can
// (docs/46 A4). And **with the face it is asked for** (0.132.0): `-1` is the face the canvas draws with.
bool canvas_text_styled(int16_t slot, int8_t font, int16_t x, int16_t y, const char* text, uint8_t scale,
                        uint8_t level, const char* mode, const font::Ink& ink) {
  hal::UpdateMode chosen = hal::UpdateMode::kDu;
  if (!mode_or_default(mode, chosen)) return false;
  if (!g_attached || text == nullptr || scale == 0) return true;
  const DrawTarget target = open_draw(slot);
  if (target.canvas == nullptr) return true;
  const font::Face& face = (font >= 0) ? face_of(font) : face_of(target.canvas->face);
  draw_text(*target.canvas, face, target.x + x, target.y + y, text, scale, clamped(level), chosen, ink,
            mode != nullptr);
  close_draw(target);
  return true;
}

// **The pixels of a canvas, out** (0.179.0): the other half of `canvas_bitmap`, and what an app needs to keep a picture it
// has already decoded. The block is four bits a pixel with the left one in the high nibble and the stride of the canvas,
// which is what `canvas_bitmap` takes back —so a capture and a blit of the same box are the same pixels— (docs/30,
// docs/75). False when the box is bigger than what the caller brought, and then nothing is written.
bool canvas_capture(int16_t slot, uint8_t* out, size_t capacity, size_t& wrote) {
  wrote = 0;
  if (!live(slot) || out == nullptr) return false;
  const Canvas& canvas = g_canvases[slot];
  if (canvas.bits == nullptr || canvas.width == 0 || canvas.height == 0) return false;
  const size_t bytes = static_cast<size_t>(canvas.stride) * canvas.height;
  if (capacity < bytes) return false;
  memcpy(out, canvas.bits, bytes);
  wrote = bytes;
  return true;
}

const uint8_t* canvas_pixels(int16_t slot, uint16_t& width, uint16_t& height, uint32_t& stride) {
  width = 0;
  height = 0;
  stride = 0;
  if (!live(slot)) return nullptr;
  const Canvas& canvas = g_canvases[slot];
  if (canvas.bits == nullptr || canvas.width == 0 || canvas.height == 0) return nullptr;
  width = canvas.width;
  height = canvas.height;
  stride = canvas.stride;
  return canvas.bits;
}

// **A block of pixels into a canvas** (0.133.0, docs/46 D4): what a page of a book needs for the pictures of the
// book, and what any app that decodes one already has in its hand.
bool canvas_bitmap(int16_t slot, int16_t x, int16_t y, uint16_t w, uint16_t h, const uint8_t* bits,
                   uint16_t stride, const char* mode, bool dark) {
  hal::UpdateMode chosen = hal::UpdateMode::kDu;
  if (!mode_or_default(mode, chosen)) return false;
  if (!g_attached || bits == nullptr || w == 0 || h == 0) return true;
  const DrawTarget target = open_draw(slot);
  if (target.canvas == nullptr) return true;

  put_bitmap(*target.canvas, target.x + x, target.y + y, w, h, bits, stride, dark);
  mark_box(*target.canvas, target.x + x, target.y + y, w, h, chosen, mode != nullptr);
  close_draw(target);

  return true;
}

bool canvas_bitmap_1bit(int16_t slot, int16_t x, int16_t y, uint16_t w, uint16_t h, const uint8_t* bits,
                        uint16_t stride, const char* mode, bool dark) {
  hal::UpdateMode chosen = hal::UpdateMode::kDu;
  if (!mode_or_default(mode, chosen)) return false;
  if (!g_attached || bits == nullptr || w == 0 || h == 0) return true;
  const DrawTarget target = open_draw(slot);
  if (target.canvas == nullptr) return true;

  put_bitmap_1bit(*target.canvas, target.x + x, target.y + y, w, h, bits, stride, dark);
  mark_box(*target.canvas, target.x + x, target.y + y, w, h, chosen, mode != nullptr);
  close_draw(target);

  return true;
}

// **A page of a book, painted** (0.132.0): the plan of the paginator turned into pixels, in the canvas the app
// gave. A word is a text with its ink and its face, a rule is one row of ink, and a picture is not painted yet —
// the reader does not decode one (docs/46, A5 and D2).
bool canvas_book_page(int16_t slot, const epub::Item* items, const char* words, int16_t count,
                      const PageFonts& fonts, uint8_t level, const char* mode) {
  hal::UpdateMode chosen = hal::UpdateMode::kDu;
  if (!mode_or_default(mode, chosen)) return false;
  if (!g_attached || items == nullptr || words == nullptr) return true;
  const DrawTarget target = open_draw(slot);
  if (target.canvas == nullptr) return true;

  for (int16_t i = 0; i < count; ++i) {
    const epub::Item& item = items[i];
    if (item.kind == epub::Item::kWord) {
      font::Ink ink = font::Ink();
      ink.bold = (item.ink & epub::kInkBold) != 0;
      ink.italic = (item.ink & epub::kInkItalic) != 0;
      if ((item.ink & epub::kInkRiseMask) == epub::kInkRiseUp) ink.rise = -1;
      if ((item.ink & epub::kInkRiseMask) == epub::kInkRiseDown) ink.rise = 1;

      int8_t handle = fonts.body;
      if (item.face == epub::kFaceTitle) handle = fonts.title;
      if (item.face == epub::kFaceSmall) handle = fonts.small;

      const font::Face& face = (handle >= 0) ? face_of(handle) : face_of(target.canvas->face);
      draw_text(*target.canvas, face, target.x + item.x, target.y + item.y, words + item.text, item.scale,
                clamped(level), chosen, ink, mode != nullptr);
    } else if (item.kind == epub::Item::kRule) {
      const uint16_t w = (item.w > 0) ? static_cast<uint16_t>(item.w) : 1;
      draw_fill_rect(*target.canvas, static_cast<uint16_t>(target.x + item.x),
                     static_cast<uint16_t>(target.y + item.y), w, 1, clamped(level), chosen);
    }
    // A picture is a box the page reserved and nothing is decoded for it yet (docs/46, A5).
  }

  close_draw(target);
  return true;
}

uint16_t label_text(int8_t face, const char* text, uint16_t width, uint8_t scale, char* out,
                    size_t cap) {
  if (out == nullptr || cap == 0) return 0;
  out[0] = '\0';
  if (text == nullptr || text[0] == '\0' || scale == 0) return 0;
  const font::Face& current = face_of(face);
  const uint16_t whole = font::width(current, text, scale);
  const size_t length = strlen(text);
  // **A text that fits but does not fit the block also ends with three dots** (0.189.164, and it was the hole the
  // 0.189.150 left): the block a label draws from is 256 B —it was 1 024 until the lock needed the bytes of a build whose `.bss`
  // was exactly full—, and a text that fit the box and not the block used to be copied up to the last byte: a label that
  // ended in the middle of its own sentence, with no sign of having been cut, which is worse than a page that says it does not
  // fit. A text is one byte per character (docs/30), so cutting the block does not split any glyph; it is cut like all the
  // others and with the same sign (docs/30, docs/75, docs/90).
  if (whole <= width && length <= cap - 1) {
    memcpy(out, text, length + 1);
    return whole;
  }
  // **The cut is a prefix and three dots**, and it is the prefix that fits and not three dots that are
  // then cut by the frame: the frame is the last resort, not the way a label ends (docs/30, docs/90).
  static const char kDots[] = "...";
  if (cap < sizeof(kDots)) return 0;
  const uint16_t dots = font::width(current, kDots, scale);
  if (dots > width) {
    memcpy(out, kDots, sizeof(kDots));
    return dots;
  }
  size_t keep = length;
  if (keep > cap - sizeof(kDots)) keep = cap - sizeof(kDots);
  for (;;) {
    memcpy(out, text, keep);
    memcpy(out + keep, kDots, sizeof(kDots));
    const uint16_t shown = font::width(current, out, scale);
    if (shown <= width || keep == 0) return shown;
    --keep;
  }
}

namespace {

// **The rows of a text in a box** (0.200.67): it is defined under the text helpers of this file, further down, and declared
// here because a label —the first control that draws words— is one of the two things that need it (docs/30, docs/90).
int32_t wrap_rows(const font::Face& face, const char* text, int32_t room, uint8_t scale, int32_t max_lines,
                  char* out, size_t cap, bool dots);

}  // namespace

bool label_draw(int16_t slot, const char* text, uint8_t color, uint8_t background, uint8_t align,
                uint8_t valign, uint8_t scale, uint8_t lines) {
  if (!live(slot) || color > 15 || background > 15 ||
      align > static_cast<uint8_t>(LabelAlign::kRight) ||
      valign > static_cast<uint8_t>(LabelVAlign::kBottom) || scale == 0 || scale > 16) {
    return false;
  }
  const Canvas& label = g_canvases[slot];
  const uint16_t width = label.width;
  const uint16_t height = label.height;
  if (width == 0 || height == 0) return true;
  const DrawTarget target = open_draw(slot);
  if (target.canvas == nullptr) return false;
  // **The frame is the label's, and the background is paid before the text**: a control without a buffer
  // writes into the canvas that holds it, and what it owed is the hole the text leaves when it changes
  // (docs/30, docs/90).
  //
  // **`du` and not `gc16`**: a label that changes is a press or a number, and `gc16` is the wash that flashes
  // the whole box — two of them, one when the finger goes down and one when it comes up, is what a button did
  // until 0.54.0 (measured on the Board, 2/11). A page that has to come out clean says so once, with
  // `ui.present('gc16')`, and the rest of the presses are quick (docs/50, docs/90).
  draw_fill_rect(*target.canvas, static_cast<uint16_t>(target.x), static_cast<uint16_t>(target.y),
                 width, height, background, hal::UpdateMode::kDu);
  if (text != nullptr && text[0] != '\0') {
    const font::Face& face = face_of(label.face);
    // **The line a label shows lives in a static block and not on the stack**: a kilobyte of the eight the
    // loop task has is not something a control that is drawn may borrow, and labels are drawn one at a time
    // (docs/75).
    // **And the block is what the glass can show and no more** (0.189.150): the widest glass of this system is 540 pixels
    // across and the densest face draws four pixels per glyph at scale one, that is to say no line the glass shows
    // reaches a hundred and thirty-five glyphs —and what is not seen does not need copying, because what is left outside is already cut by the
    // box—. Two hundred and fifty-six is that with room to spare, and it gave back the three quarters of a kilobyte
    // that the lock of the screen needed in a build whose `dram0.bss` was exactly full (docs/60, docs/75).
    static char shown[256];
    const uint16_t line_h =
        static_cast<uint16_t>((face.height != 0) ? face.height * scale : font::kGlyphHeight * scale);
    // **One line is a label that cuts, and more than one is a label that breaks** (0.200.67): with `lines` at one —the
    // default, and what every label of this system drew until now— the text is a prefix and three dots; with two or more it
    // breaks at the last space that fits, and with zero it takes every row the text needs and the app has measured the box
    // with `ui.wrap_height`. The block of rows is placed by `valign` and each row by `align` (docs/30, docs/90).
    const int32_t rows = (lines == 1) ? 0
                                      : wrap_rows(face, text, static_cast<int32_t>(width), scale, lines, shown,
                                                  sizeof(shown), true);
    if (rows <= 0) {
      const uint16_t shown_w = label_text(label.face, text, width, scale, shown, sizeof(shown));
      int32_t x = 0;
      if (align == static_cast<uint8_t>(LabelAlign::kCentre)) {
        x = (static_cast<int32_t>(width) - static_cast<int32_t>(shown_w)) / 2;
      } else if (align == static_cast<uint8_t>(LabelAlign::kRight)) {
        x = static_cast<int32_t>(width) - static_cast<int32_t>(shown_w);
      }
      int32_t y = 0;
      if (valign == static_cast<uint8_t>(LabelVAlign::kMiddle)) {
        y = (static_cast<int32_t>(height) - static_cast<int32_t>(line_h)) / 2;
      } else if (valign == static_cast<uint8_t>(LabelVAlign::kBottom)) {
        y = static_cast<int32_t>(height) - static_cast<int32_t>(line_h);
      }
      draw_text(*target.canvas, face, target.x + x, target.y + y, shown, scale, color,
                hal::UpdateMode::kDu);
    } else {
      const int32_t block_h = rows * static_cast<int32_t>(line_h);
      int32_t y = 0;
      if (valign == static_cast<uint8_t>(LabelVAlign::kMiddle)) {
        y = (static_cast<int32_t>(height) - block_h) / 2;
      } else if (valign == static_cast<uint8_t>(LabelVAlign::kBottom)) {
        y = static_cast<int32_t>(height) - block_h;
      }
      const char* row = shown;
      for (int32_t line = 0; line < rows && row[0] != '\0'; ++line) {
        const int32_t row_w = static_cast<int32_t>(font::width(face, row, scale));
        int32_t x = 0;
        if (align == static_cast<uint8_t>(LabelAlign::kCentre)) {
          x = (static_cast<int32_t>(width) - row_w) / 2;
        } else if (align == static_cast<uint8_t>(LabelAlign::kRight)) {
          x = static_cast<int32_t>(width) - row_w;
        }
        draw_text(*target.canvas, face, target.x + x, target.y + y + line * static_cast<int32_t>(line_h), row,
                  scale, color, hal::UpdateMode::kDu);
        row += strlen(row) + 1;
      }
    }
  }
  close_draw(target);
  return true;
}

// ---- the marks of the system (0.185.0) ----
//
// **A key without edges is its drawing** (the owner: *«I want them to be UIButton, but without edges and with a picture/icon as
// content»*): a key of the card of the bar has no frame and no shadow, so what a person sees is the mark and nothing else,
// and the mark has to say what the key does at the size of it —thirty-two pixels on this glass—. They are drawn here, in two
// levels and with the primitives of this file, and not loaded from a picture: a mark of the system that lived on the disk
// would be a splash of the whole glass when the disk is not there, and one drawing serves the card, an app's button and the
// case that counts their ink (docs/30, docs/92).
namespace {

struct Icon {
  const char* name;
};

// **The eleven marks of the system** (0.189.157, and the three of the radio since 0.190.219): the moon of the key that puts the
// board to sleep was drawn by `draw_icon` and its name was not in this set, so a board with no `/res/icons` showed that key empty
// —the set is what `an_icon_named` asks, and a mark that is not in it is not painted at all— and the padlock of 0.189.151 is in it since
// then, and **the three of the radio** (docs/30, docs/45). **And the two of the game** (0.192.26): the pause and the play of the three games,
// which are the mark of a key of an app like the others and not a key of the card (docs/45).
// **And the two of the drawing app** (0.192.47, the owner: *«Make a paint bucket and a big brush as an icon, using the aesthetic
// predominant in the icons, put details on it»*): the bucket and the brush are marks of the same set as the other fifteen —the card
// of the bar and the tools of an app are drawn by one function and named by one table— (docs/30, docs/45, docs/92).
// **And the plus** (1.1.46, the owner: *«The New button also has to be an icon like the one we have used in other apps»*): the key that adds
// an event to the agenda, which is not the circle of starting again of the games —there the New gives back a game and here it adds one
// new, and the drawing says it— (docs/30, docs/45).
// **And the two of the chat** (27/12/2026, the owner: *«Canvia l'icona de l'LLM (un movil negre) per un de mes simpàtic»*
// and *«Canvia l'icona del "+" per una icona d'una fulla en blanc»*): the robot that answers and the blank sheet of a new
// conversation, which are glyphs of `tools/iconart.py` like the rest and are drawn here for a board with no disk
// (docs/30, docs/45, docs/92). **And the square of the stop** (29/12/2026): the key of the chat that stops the model.
const Icon kIcons[] = {
    {"back"}, {"close"}, {"settings"}, {"reboot"}, {"poweroff"}, {"home"}, {"lock"}, {"deepsleep"},
    {"bluetooth"}, {"wifi"}, {"gps"}, {"pause"}, {"play"}, {"stop"}, {"bucket"}, {"brush"}, {"plus"},
    {"book"}, {"robot"}, {"sheet"},
};
const uint8_t kIconCount = static_cast<uint8_t>(sizeof(kIcons) / sizeof(kIcons[0]));

// **A line of a mark, which is two or three pixels thick**: a one-pixel line is a line an e-ink panel eats, and the same
// thickness for every mark is what makes five drawings one set (docs/30, docs/50).
void icon_line(Canvas& view, int32_t x0, int32_t y0, int32_t x1, int32_t y1, int32_t thickness, uint8_t level,
               hal::UpdateMode mode) {
  for (int32_t i = 0; i < thickness; ++i) {
    const int32_t shift = i - thickness / 2;
    draw_line(view, x0 + shift, y0 + shift, x1 + shift, y1 + shift, level, mode);
  }
}

// **The filled tip of an arrow** (0.185.0): a mark of thirty-eight pixels has no room for a head of two lines —it read as a
// comma on the glass— so the head of the restart is a triangle walked row by row, which is the same arithmetic `fillTriangle`
// does in the paper project and not a second shape of this file (docs/30, docs/92).
void icon_triangle(Canvas& view, int32_t ax, int32_t ay, int32_t bx, int32_t by, int32_t cx, int32_t cy, uint8_t level,
                   hal::UpdateMode mode) {
  const int32_t top = (ay < by) ? ((ay < cy) ? ay : cy) : ((by < cy) ? by : cy);
  const int32_t bottom = (ay > by) ? ((ay > cy) ? ay : cy) : ((by > cy) ? by : cy);
  if (bottom <= top) return;
  // For every row, the two edges that cross it give the run of ink: the triangle is filled and not outlined, and a mark of
  // this size is a shape and not a drawing.
  for (int32_t row = top; row <= bottom; ++row) {
    int32_t left = 0;
    int32_t right = 0;
    bool any = false;
    const int32_t xs[3] = {ax, bx, cx};
    const int32_t ys[3] = {ay, by, cy};
    for (uint8_t i = 0; i < 3; ++i) {
      const uint8_t j = static_cast<uint8_t>((i + 1) % 3);
      const int32_t y0 = ys[i];
      const int32_t y1 = ys[j];
      if (y0 == y1) {
        if (row != y0) continue;
        const int32_t a = (xs[i] < xs[j]) ? xs[i] : xs[j];
        const int32_t b = (xs[i] < xs[j]) ? xs[j] : xs[i];
        if (!any) {
          left = a;
          right = b;
          any = true;
        } else {
          if (a < left) left = a;
          if (b > right) right = b;
        }
        continue;
      }
      if (row < ((y0 < y1) ? y0 : y1) || row > ((y0 < y1) ? y1 : y0)) continue;
      const int32_t x = xs[i] + ((xs[j] - xs[i]) * (row - y0)) / (y1 - y0);
      if (!any) {
        left = x;
        right = x;
        any = true;
      } else {
        if (x < left) left = x;
        if (x > right) right = x;
      }
    }
    if (!any || right < left) continue;
    put_rect(view, left, row, right - left + 1, 1, level);
  }
  mark_box(view, (ax < bx ? (ax < cx ? ax : cx) : (bx < cx ? bx : cx)), top,
           (ax > bx ? (ax > cx ? ax : cx) : (bx > cx ? bx : cx)) -
                   (ax < bx ? (ax < cx ? ax : cx) : (bx < cx ? bx : cx)) + 1,
           bottom - top + 1, mode);
}

// **A ring of that radius, with a piece of it missing** (the `reboot` and the `poweroff` marks): the midpoint circle of this file,
// walked as eight symmetric points and dropping the ones a predicate refuses. **The gap is a test on the way the point is from the
// middle** —a quadrant and a share of the radius— and not an angle in radians, because there is no cosine in this file and an
// eighth of a circle is two comparisons (docs/30, docs/92).
// **And the fan** (0.190.219): the wifi is three arcs that open upwards from a dot, that is to say what is drawn is the top part of
// each circle —from 26 to 154 degrees, which is what makes a fan and not a half circumference— and the rest is not there (docs/92).
enum class RingGap { kWhole, kTopRight, kTop, kFan };

void icon_ring(Canvas& view, int32_t cx, int32_t cy, int32_t radius, RingGap gap, uint8_t level,
               hal::UpdateMode mode) {
  if (radius <= 0) return;
  const int32_t third = radius / 3;
  auto refused = [gap, radius, third](int32_t dx, int32_t dy) {
    if (gap == RingGap::kTopRight) return dx > third && dy < -third;  // the quarter of the top-right
    if (gap == RingGap::kTop) return dy < 0 && dx > -radius / 2 && dx < radius / 2;
    if (gap == RingGap::kFan) return dy > 0 || dx < -radius * 9 / 10 || dx > radius * 9 / 10;
    return false;
  };
  int32_t dx = radius;
  int32_t dy = 0;
  int32_t err = 1 - radius;
  while (dx >= dy) {
    const int32_t points[8][2] = {{dx, dy}, {dy, dx}, {-dy, dx}, {-dx, dy},
                                  {-dx, -dy}, {-dy, -dx}, {dy, -dx}, {dx, -dy}};
    for (uint8_t i = 0; i < 8; ++i) {
      if (refused(points[i][0], points[i][1])) continue;
      put_pixel(view, cx + points[i][0], cy + points[i][1], level);
    }
    ++dy;
    if (err < 0) {
      err += 2 * dy + 1;
    } else {
      --dx;
      err += 2 * (dy - dx) + 1;
    }
  }
  mark_box(view, cx - radius, cy - radius, 2 * radius + 1, 2 * radius + 1, mode);
}

}  // namespace

bool an_icon_named(const char* name) {
  if (name == nullptr) return false;
  for (uint8_t i = 0; i < kIconCount; ++i) {
    if (strcmp(kIcons[i].name, name) == 0) return true;
  }
  return false;
}

const char* icon_at(uint8_t index) { return (index < kIconCount) ? kIcons[index].name : ""; }

uint8_t icon_count() { return kIconCount; }

// **The six marks, one function** (0.185.0, and the house since 0.189.139): every mark is drawn in the box it is given, centred, with a reach of thirty per
// cent of the shorter side, so a key of sixty-four and a button of a hundred carry the same drawing at two sizes.
bool draw_icon(Canvas& view, const char* name, int32_t x, int32_t y, int32_t width, int32_t height, uint8_t level,
               hal::UpdateMode mode) {
  if (name == nullptr || width <= 0 || height <= 0 || !an_icon_named(name)) return false;
  const int32_t side = (width < height) ? width : height;
  const int32_t cx = x + width / 2;
  const int32_t cy = y + height / 2;
  const int32_t reach = (side * 34) / 100;
  const int32_t stroke = (side >= 32) ? 3 : 2;
  if (reach < 5) return false;
  if (strcmp(name, "back") == 0) {
    // **An arrow to the left**: the shaft and a head of two arms, which is the way back in every hand of this glass.
    icon_line(view, cx - reach, cy, cx + reach, cy, stroke, level, mode);
    icon_line(view, cx - reach, cy, cx - reach / 2, cy - reach / 2, stroke, level, mode);
    icon_line(view, cx - reach, cy, cx - reach / 2, cy + reach / 2, stroke, level, mode);
  } else if (strcmp(name, "close") == 0) {
    // **A cross**: the two diagonals of the command, the same mark the box of a text box empties itself with.
    icon_line(view, cx - reach, cy - reach, cx + reach, cy + reach, stroke, level, mode);
    icon_line(view, cx + reach, cy - reach, cx - reach, cy + reach, stroke, level, mode);
  } else if (strcmp(name, "settings") == 0) {
    // **A gear**: the ring, the hub and eight teeth, which is the one mark that says «the things of the system»
    // without a word. The teeth are the eight directions of a table and not a cosine, and they are short: a tooth as long as
    // the ring is a sun, which is the mark of a brightness and not of a setting (measured on the emulator, docs/30, docs/92).
    const int32_t ring = (reach * 60) / 100;
    icon_ring(view, cx, cy, ring, RingGap::kWhole, level, mode);
    icon_ring(view, cx, cy, ring - 3, RingGap::kWhole, level, mode);
    draw_disc(view, cx, cy, reach / 5, level, mode);
    const int32_t tooth[8][2] = {{1000, 0}, {707, 707}, {0, 1000}, {-707, 707}, {-1000, 0}, {-707, -707}, {0, -1000}, {707, -707}};
    for (uint8_t i = 0; i < 8; ++i) {
      const int32_t ax = cx + (tooth[i][0] * (ring - 3)) / 1000;
      const int32_t ay = cy + (tooth[i][1] * (ring - 3)) / 1000;
      const int32_t bx = cx + (tooth[i][0] * reach) / 1000;
      const int32_t by = cy + (tooth[i][1] * reach) / 1000;
      icon_line(view, ax, ay, bx, by, stroke + 1, level, mode);
    }
  } else if (strcmp(name, "reboot") == 0) {
    // **A circular arrow**: a ring with its top-right quarter missing and **a filled head** on the end of the arc that is left,
    // pointing the way the arc goes, which is the mark of a thing that starts again (docs/30, docs/92).
    icon_ring(view, cx, cy, reach, RingGap::kTopRight, level, mode);
    const int32_t tip_x = cx + (reach * 60) / 100;
    const int32_t tip_y = cy - (reach * 78) / 100;
    icon_triangle(view, tip_x, tip_y, tip_x - reach / 2, tip_y - reach / 4, tip_x - reach / 4, tip_y + reach / 2, level,
                  mode);
  } else if (strcmp(name, "home") == 0) {
    // **A house** (0.189.139): the two slopes of the roof and the three walls, which is the shape everybody reads at sixty
    // pixels and the one the key of the page of the start carries when the disk has no `/res/icons` (docs/30, docs/45).
    const int32_t eave = (reach * 62) / 100;
    const int32_t ridge = cy - (reach * 55) / 100;
    const int32_t shoulder = cy - (reach * 5) / 100;
    const int32_t ground = cy + reach;
    icon_line(view, cx - eave, shoulder, cx, ridge, stroke, level, mode);
    icon_line(view, cx, ridge, cx + eave, shoulder, stroke, level, mode);
    icon_line(view, cx - eave + stroke / 2, shoulder, cx - eave + stroke / 2, ground - stroke / 2, stroke, level, mode);
    icon_line(view, cx + eave - stroke / 2, shoulder, cx + eave - stroke / 2, ground - stroke / 2, stroke, level, mode);
    icon_line(view, cx - eave + stroke, ground - stroke / 2, cx + eave - stroke, ground - stroke / 2, stroke, level, mode);
  } else if (strcmp(name, "lock") == 0) {
    // **A padlock** (0.189.150): the shackle is a ring and the body is drawn over its lower half, so what is left of the
    // ring is the handle of a padlock —the same trick of one shape on another the other marks play— and the key of the
    // screen is read at sixty pixels as the thing that covers the glass (docs/30, docs/45).
    const int32_t body_h = (reach * 72) / 100;
    const int32_t body_w = (reach * 84) / 100;
    const int32_t top = cy + reach - body_h;
    icon_ring(view, cx, top - (reach * 30) / 100, (reach * 42) / 100, RingGap::kWhole, level, mode);
    draw_round_fill(view, cx - body_w / 2, top, static_cast<uint16_t>(body_w), static_cast<uint16_t>(body_h),
                    (reach * 12) / 100, level, mode);
  } else if (strcmp(name, "bluetooth") == 0) {
    // **The Bluetooth rune** (0.190.219): a stem, two steps down its right that close the two loops of a "B", and a
    // chevron from the left that stops at the middle. It is the same drawing as the one of the bar (`bar_icons.cpp`) and not a letter:
    // a rune reads at forty pixels and a `ᛒ` does not (docs/30, docs/50, docs/92).
    const int32_t top = cy - reach;
    const int32_t bot = cy + reach;
    const int32_t step = (bot - top) / 3;
    const int32_t close_x = cx + step / 3;
    const int32_t left = cx - step - 1;
    icon_line(view, cx, top, cx, bot, stroke, level, mode);
    icon_line(view, cx, top, cx + step, top + step, stroke, level, mode);
    icon_line(view, cx + step, top + step, close_x, cy, stroke, level, mode);
    icon_line(view, close_x, cy, cx + step, bot - step, stroke, level, mode);
    icon_line(view, cx + step, bot - step, cx, bot, stroke, level, mode);
    icon_line(view, left, top + step, cx - step / 3, cy, stroke, level, mode);
    icon_line(view, cx - step / 3, cy, left, bot - step, stroke, level, mode);
  } else if (strcmp(name, "wifi") == 0) {
    // **The fan of the wifi** (0.190.219): three half rings of growing radius and a dot at their foot, which is the mark of a
    // radio that is talking to a network. Each arc is the top half of a circle drawn three times so it has the weight of a
    // line of this set —a one-pixel arc is an arc an e-ink panel eats— and the dot is below so that the radii come out of it
    // (docs/30, docs/92).
    const int32_t foot = cy + (reach * 55) / 100;
    for (int32_t ring = 1; ring <= 3; ++ring) {
      const int32_t radius = (reach * 40 * ring) / 100;
      for (int32_t thick = -stroke / 2; thick <= stroke / 2; ++thick) {
        icon_ring(view, cx, foot, radius + thick, RingGap::kFan, level, mode);
      }
    }
    draw_disc(view, cx, foot, stroke / 2 + 1, level, mode);
  } else if (strcmp(name, "gps") == 0) {
    // **The sight of the sky** (1.0.13, the owner: *«Take out the "Mesh" functionality, take out the Mesh icon in the drop-down panel and put the
    // GPS»*): the ring, the four marks outside and the dot in the middle, which is **the same drawing as the mark of the bar**
    // (`bar_icons::kGps`) and as the icon of the app (`apps/gps/res/icon.png`), that is to say the card, the strip and the page say the
    // same with the same shape (docs/30, docs/45, docs/92).
    const int32_t radius = (reach * 58) / 100;
    const int32_t arm = (reach * 26) / 100;
    for (int32_t thick = -stroke / 2; thick <= stroke / 2; ++thick) {
      icon_ring(view, cx, cy, radius + thick, RingGap::kWhole, level, mode);
    }
    icon_line(view, cx, cy - radius - arm, cx, cy - radius, stroke, level, mode);
    icon_line(view, cx, cy + radius, cx, cy + radius + arm, stroke, level, mode);
    icon_line(view, cx - radius - arm, cy, cx - radius, cy, stroke, level, mode);
    icon_line(view, cx + radius, cy, cx + radius + arm, cy, stroke, level, mode);
    draw_disc(view, cx, cy, stroke / 2 + 1, level, mode);
  } else if (strcmp(name, "pause") == 0) {
    // **The two bars of the pause** (0.192.26): two bars as wide as the stroke is thick, tall as the reach, and the gap between
    // them is the width of one —the shape everybody reads at forty pixels, which is the size a button of a game has (docs/30).
    const int32_t bar_w = (reach * 52) / 100;
    const int32_t gap = bar_w / 2;
    const int32_t top = cy - reach;
    const int32_t h = static_cast<int32_t>(2 * reach);
    draw_fill_rect(view, static_cast<uint16_t>(cx - gap / 2 - bar_w), static_cast<uint16_t>(top),
                   static_cast<uint16_t>(bar_w), static_cast<uint16_t>(h), level, mode);
    draw_fill_rect(view, static_cast<uint16_t>(cx + gap / 2), static_cast<uint16_t>(top), static_cast<uint16_t>(bar_w),
                   static_cast<uint16_t>(h), level, mode);
  } else if (strcmp(name, "stop") == 0) {
    // **The square of the stop** (29/12/2026): the filled square of `stop`, the pair of the pause and the play of the games
    // and the key of the chat while the answer is on its way (docs/30, docs/45, docs/92). It fills the reach like the
    // pause and the play, the height of the picture of `data/res/icons/stop.png` when the disk has it.
    const int32_t side_sq = 2 * reach;
    draw_fill_rect(view, static_cast<uint16_t>(cx - side_sq / 2), static_cast<uint16_t>(cy - side_sq / 2),
                   static_cast<uint16_t>(side_sq), static_cast<uint16_t>(side_sq), level, mode);
  } else if (strcmp(name, "bucket") == 0) {
    // **The bucket** (0.192.47): the rim, the two walls that come in towards the bottom, the bottom itself, **the handle over the
    // rim** and **the drip that falls from the right corner**, which is what says «there is paint here» and the detail that separates it from an
    // empty pail. It is the drawing of `fill-drip` of the clipart with the lines of this file (docs/30, docs/45).
    const int32_t rim_y = cy - (reach * 40) / 100;
    const int32_t rim_half = (reach * 72) / 100;
    const int32_t bottom_y = cy + (reach * 78) / 100;
    const int32_t bottom_half = (reach * 42) / 100;
    icon_line(view, cx - rim_half, rim_y, cx + rim_half, rim_y, stroke, level, mode);
    icon_line(view, cx - rim_half, rim_y, cx - bottom_half, bottom_y, stroke, level, mode);
    icon_line(view, cx + rim_half, rim_y, cx + bottom_half, bottom_y, stroke, level, mode);
    icon_line(view, cx - bottom_half, bottom_y, cx + bottom_half, bottom_y, stroke, level, mode);
    // the handle: the two sides of an arc that leaves the rim and comes back to it, over it
    const int32_t handle_top = cy - reach;
    icon_line(view, cx - rim_half, rim_y, cx - (rim_half * 40) / 100, handle_top, stroke, level, mode);
    icon_line(view, cx + rim_half, rim_y, cx + (rim_half * 40) / 100, handle_top, stroke, level, mode);
    icon_line(view, cx - (rim_half * 40) / 100, handle_top, cx + (rim_half * 40) / 100, handle_top, stroke, level, mode);
    // the drip, outside the right wall and under the rim: a drop is a tip and a belly
    const int32_t drip_x = cx + rim_half + (reach * 18) / 100;
    const int32_t drip_top = cy + (reach * 5) / 100;
    const int32_t drop = (reach * 22) / 100 + 1;
    icon_triangle(view, drip_x, drip_top, drip_x - drop / 2, drip_top + drop, drip_x + drop / 2, drip_top + drop, level,
                  mode);
    draw_disc(view, drip_x, drip_top + drop + drop / 3, drop - drop / 3, level, mode);
  } else if (strcmp(name, "brush") == 0) {
    // **The brush** (0.192.47): the handle from the bottom left to the top right, **the collar of two lines** where the wood meets
    // the bristles and **the bristles that open in a tip**, which is the `paint-brush` of the clipart —a thick stroke and not the writing
    // pen— with the detail that makes it recognisable at forty pixels (docs/30, docs/45).
    const int32_t handle_from_x = cx - (reach * 20) / 100;
    const int32_t handle_from_y = cy + (reach * 20) / 100;
    const int32_t handle_to_x = cx + reach;
    const int32_t handle_to_y = cy - reach;
    icon_line(view, handle_from_x, handle_from_y, handle_to_x, handle_to_y, stroke, level, mode);
    // the collar, across the handle at the third of its length
    const int32_t collar_x = cx - (reach * 5) / 100;
    const int32_t collar_y = cy + (reach * 5) / 100;
    icon_line(view, collar_x - stroke, collar_y - stroke * 2, collar_x + stroke * 2, collar_y + (reach * 18) / 100 + stroke,
              stroke, level, mode);
    // the bristles: a filled tip that widens from the collar to the bottom left corner
    const int32_t tip_x = cx - reach;
    const int32_t tip_y = cy + reach;
    icon_triangle(view, tip_x, tip_y, tip_x + (reach * 55) / 100, tip_y - (reach * 12) / 100,
                  tip_x + (reach * 20) / 100, tip_y - (reach * 58) / 100, level, mode);
  } else if (strcmp(name, "plus") == 0) {
    // **A plus** (1.1.46): two strokes of a single weight that cross, which is the drawing `tools/iconart.py` makes with the glyph of the
    // clipart and the one a board without `/res/icons` puts there in its place (docs/30, docs/45).
    icon_line(view, cx - reach, cy, cx + reach, cy, stroke, level, mode);
    icon_line(view, cx, cy - reach, cx, cy + reach, stroke, level, mode);
  } else if (strcmp(name, "book") == 0) {
    // **An open book** (26/12/2026, the owner: *«vull unaltre botó amb un llibre»*): two pages of the whole height and
    // the gutter that dips between them, which is the mark of the diary of the run —the one key of the page of the game
    // that is not a gear—. **The corners are the tallest part of the drawing**: a spine that reached past the pages
    // read as a box on the glass of forty pixels (docs/30, docs/92).
    const int32_t page_h = (reach * 86) / 100;
    const int32_t dip = (reach * 30) / 100;
    const int32_t top = cy - page_h;
    const int32_t bottom = cy + page_h;
    icon_line(view, cx, top + dip, cx, bottom - dip, stroke, level, mode);
    icon_line(view, cx, top + dip, cx - reach, top, stroke, level, mode);
    icon_line(view, cx - reach, top, cx - reach, bottom, stroke, level, mode);
    icon_line(view, cx - reach, bottom, cx, bottom - dip, stroke, level, mode);
    icon_line(view, cx, top + dip, cx + reach, top, stroke, level, mode);
    icon_line(view, cx + reach, top, cx + reach, bottom, stroke, level, mode);
    icon_line(view, cx + reach, bottom, cx, bottom - dip, stroke, level, mode);
  } else if (strcmp(name, "sheet") == 0) {
    // **A blank sheet** (27/12/2026): the page with the corner folded, as the `file` of the clipart —the four sides of the
    // box, the top one cut at the fold and the diagonal that closes it—, which says «a clean conversation» where the
    // cross said «close» (docs/30, docs/45, docs/92).
    const int32_t fold = (reach * 78) / 100;
    const int32_t left = cx - reach;
    const int32_t right = cx + reach;
    const int32_t top = cy - reach;
    const int32_t bottom = cy + reach;
    const int32_t cut = right - fold;
    icon_line(view, left, top, cut, top, stroke, level, mode);
    icon_line(view, left, top, left, bottom, stroke, level, mode);
    icon_line(view, left, bottom, right, bottom, stroke, level, mode);
    icon_line(view, right, bottom, right, cy - reach + fold, stroke, level, mode);
    icon_line(view, cut, top, right, cy - reach + fold, stroke, level, mode);
  } else if (strcmp(name, "robot") == 0) {
    // **The robot that answers** (27/12/2026): the head with two round eyes, the mouth of three teeth and the aerial on
    // top —the `robot` of the clipart—, which is the machine on the other side and not the phone of the person reading
    // (docs/30, docs/45, docs/92).
    const int32_t head_w = (reach * 168) / 100;
    const int32_t head_h = (reach * 150) / 100;
    const int32_t head_x = cx - head_w / 2;
    const int32_t head_y = cy - (reach * 62) / 100;
    const int32_t sides = (reach * 30) / 100;
    icon_line(view, head_x, head_y + (reach * 22) / 100, head_x + sides, head_y + (reach * 22) / 100, stroke, level, mode);
    icon_line(view, head_x + head_w - sides, head_y + (reach * 22) / 100, head_x + head_w,
              head_y + (reach * 22) / 100, stroke, level, mode);
    icon_line(view, head_x + sides, head_y, head_x + head_w - sides, head_y, stroke, level, mode);
    icon_line(view, head_x + sides, head_y, head_x, head_y + (reach * 22) / 100, stroke, level, mode);
    icon_line(view, head_x + head_w - sides, head_y, head_x + head_w, head_y + (reach * 22) / 100, stroke, level, mode);
    icon_line(view, head_x, head_y + (reach * 22) / 100, head_x, head_y + head_h - (reach * 22) / 100, stroke, level,
              mode);
    icon_line(view, head_x + head_w, head_y + (reach * 22) / 100, head_x + head_w,
              head_y + head_h - (reach * 22) / 100, stroke, level, mode);
    icon_line(view, head_x + sides, head_y + head_h, head_x + head_w - sides, head_y + head_h, stroke, level, mode);
    icon_line(view, head_x + sides, head_y + head_h, head_x, head_y + head_h - (reach * 22) / 100, stroke, level, mode);
    icon_line(view, head_x + head_w - sides, head_y + head_h, head_x + head_w,
              head_y + head_h - (reach * 22) / 100, stroke, level, mode);
    icon_line(view, cx, head_y - (reach * 26) / 100, cx, head_y, stroke, level, mode);
    draw_disc(view, cx, head_y - (reach * 30) / 100, (reach * 8) / 100, level, mode);
    const int32_t eye_y = head_y + (reach * 60) / 100;
    const int32_t eye_r = (reach * 16) / 100;
    draw_disc(view, cx - (reach * 36) / 100, eye_y, eye_r, level, mode);
    draw_disc(view, cx + (reach * 36) / 100, eye_y, eye_r, level, mode);
    const int32_t mouth_y = head_y + (reach * 100) / 100;
    for (uint8_t tooth = 0; tooth < 3; ++tooth) {
      const int32_t tooth_x = cx - (reach * 42) / 100 + tooth * (reach * 30) / 100;
      icon_line(view, tooth_x, mouth_y, tooth_x + (reach * 18) / 100, mouth_y, stroke, level, mode);
    }
  } else if (strcmp(name, "play") == 0) {
    // **The triangle of play** (0.192.26): the same filled tip the restart uses for its head, and it is the same triangle function
    // —a game that resumes is a thing that walks again, and the drawing says it with the shape this file already has (docs/30).
    icon_triangle(view, cx - (reach * 70) / 100, cy - reach, cx - (reach * 70) / 100, cy + reach, cx + reach, cy, level,
                  mode);
  } else {
    // **The power-off symbol**: the ring with a gap at the top and the stem through it, which is the one mark the world
    // already agrees on.
    icon_ring(view, cx, cy + reach / 5, reach, RingGap::kTop, level, mode);
    icon_line(view, cx, cy - reach, cx, cy + reach / 5, stroke, level, mode);
  }
  return true;
}

// **The drawing of a button, and it is the one thing that draws a key of this system** (0.97.0, docs/92): the paper
// project's `Button::draw`, number by number. It is a function of its own and not the body of `button_draw` because the
// options of a menu are buttons too, and a second drawing of a button would be a second look for the same control.
//
//   - **fourteen pixels of corner** —the theme's ten plus four— and never more than a third of the smaller side;
//   - **the face is lifted four pixels off the bottom of its box** (a third of the height as the most) and the strip
//     that is left in sight under it is **the shadow**: that is what makes a button a key and not a rectangle. With the
//     finger on it the face slides down to the bottom and what is left in sight is at the top and of paper —the button
//     has sunk—, which is the half of "a button that is pressed" that a bevel does not say;
//   - **there is no bevel**: the volume is the shadow and nothing else. A bevel of two greys is what stopped the paper
//     project from cleaning a press without a flash, and this system does not have one either (docs/50);
//   - **the selected button is inverted** —ink face, paper word—, and the focus and the finger are one signal: a ring
//     round a white button says "look here", an inverted one says "this is the one that will answer";
//   - **the frame goes on the face and not on the box**, or it would stay where it was while the button goes down: one
//     pixel, and **three on a primary button**, which is the only one that wears a frame with weight;
//   - and the word is centred in what the tag leaves, with sixteen pixels of air on each side.
void paint_button(Canvas& view, int8_t face_slot, const font::Face& face, int32_t x, int32_t y, int32_t width,
                  int32_t height, uint8_t background, uint8_t border, bool pressed, bool focused, bool primary,
                  const char* title, const char* tag, uint8_t color, uint8_t scale, hal::UpdateMode mode,
                  bool framed = true, const char* icon = nullptr, uint8_t mark_side = kMarkAbove,
                  uint8_t ring = kMarkPlain) {
  if (width <= 0 || height <= 0 || scale == 0) return;
  int32_t radius = 14;
  const int32_t most = ((width < height) ? width : height) / 3;
  if (radius > most) radius = most;
  if (radius < 1) radius = 1;
  int32_t lift = 4;
  const int32_t lift_cap = height / 3;
  if (lift > lift_cap) lift = lift_cap;
  // **A key without edges has no shadow to sink into** (0.185.0): the shadow is what a key of paper sinks into, and a key
  // whose face is the paper of its page has no paper of its own to give. It sinks the way this drawing already sinks a
  // selected one: **the face goes to the ink and the mark to the paper**, which on a card of the system is the whole of what
  // a person sees move (docs/30, docs/92).
  if (!framed) lift = 0;
  const int32_t drop = pressed ? lift : 0;
  const int32_t face_y = y + drop;
  const int32_t face_h = height - lift;
  const bool selected = (pressed || focused);
  const uint8_t face_level = selected ? border : background;
  const uint8_t text_level = selected ? background : color;
  // **A single buffer for the word** (0.185.3): the two uses of it —the word beside a mark and the word of a button with no
  // mark— are never both in one paint, and half a kilobyte of `.dram0.bss` twice is a chip that does not link (the board's
  // build was 272 bytes over when this was two buffers, docs/75).
  static char shown[512];

  if (!framed) {
    // **The corners of the key are the paper of the card** (0.185.0): the scratch canvas of a button of the panel is a block
    // of the extra memory and it starts black, so a face of paper with a corner of fourteen left four black brackets on the glass
    // —a frame nobody asked for—. The box is paper first and the face is drawn over it (measured on the emulator, docs/30, docs/50).
    //
    // **And a pressed key turns over whole** (0.189.43): the face of a key with no frame is the paper of the page, and a press
    // turns it over —the corners to ink and the mark to paper— which is the whole of what a person sees move on a key with no
    // shadow. Clearing with the face's level and not always with the paper is what makes the corners follow the press; the
    // fill over it keeps the rounded face (docs/30, docs/92).
    //
    // **And the face is the box of the button and not the whole canvas** (0.189.101): the clear was said for the scratch canvas of a key of
    // the panel, which is the size of the key and starts black. **A button without a frame that a page draws has no buffer of
    // its own** —`ui.button` is made without one— and paints into the page, so clearing the canvas emptied the page under it:
    // the two sentences and the three dots of `Device Lock` went white with the first tap of its padlock (found on the
    // emulator, docs/30, docs/50).
    draw_fill_rect(view, static_cast<uint16_t>(x), static_cast<uint16_t>(y), static_cast<uint16_t>(width),
                   static_cast<uint16_t>(height), face_level, mode);
    draw_round_fill(view, x, y, static_cast<uint16_t>(width), static_cast<uint16_t>(height), radius, face_level, mode);
  } else {
    // 1. **The box, in the colour of the shadow**: ink under the face while the button is up, and paper while it is down.
    draw_round_fill(view, x, y, static_cast<uint16_t>(width), static_cast<uint16_t>(height), radius,
                    (pressed || lift == 0) ? background : border, mode);
    // 2. The face, which is where all the ink of the button is.
    draw_round_fill(view, x, face_y, static_cast<uint16_t>(width), static_cast<uint16_t>(face_h), radius, face_level,
                    mode);
    // 3. **The frame goes on the face and not on the box**, or it would stay where it was while the button goes down:
    // one pixel, and **three on a primary button**, which is the only one that wears a frame with weight. And it is drawn
    // only when the button is not selected, because on a black face a black frame is nothing: what has to call for
    // attention is the fill (docs/92).
    //
    // **And the frame is a fill and not a bevel** (0.189.90, the owner: *«the button is a shit of thickness and you can see threads»*): a bevel
    // walks the outline row by row and on a corner of radius fourteen the step between two rows is two pixels, so the four
    // corners came out dotted —white threads in the black of every button of the system, seen on the panel—. A box of ink
    // with the face filled inside it is the same one pixel of frame, in every pixel of the outline (docs/50, docs/92).
    if (!selected) {
      int32_t thickness = primary ? 3 : 1;
      if (thickness * 2 >= width || thickness * 2 >= face_h) thickness = 1;
      draw_round_fill(view, x, face_y, static_cast<uint16_t>(width), static_cast<uint16_t>(face_h), radius, border,
                      mode);
      draw_round_fill(view, x + thickness, face_y + thickness, static_cast<uint16_t>(width - 2 * thickness),
                      static_cast<uint16_t>(face_h - 2 * thickness),
                      (radius > thickness) ? (radius - thickness) : 1, face_level, mode);
    }
  }
  // **The mark of the system in place of the word** (0.185.0): a key that carries a mark of the system draws it centred in the
  // face and has no word —a cross, an arrow and a gear are not words of a language— and it is the same drawing the panel of
  // the bar, an app's button and the case that counts their ink come to (docs/30, docs/92). **La del disc primer** (0.185.1):
  // the five marks are drawings of `tools/iconart.py` and the key reads `/res/icons/<name>.png`; the lines this file draws are
  // what a board without the folder shows, so a card is never five empty keys (docs/30, docs/45).
  //
  // **And with a word, the mark shares the key** (0.185.3): a key of the card of the bar says what it does, and the two
  // things have to fit in it without one eating the other. The mark keeps a **square of the face's height** —a mark is round or
  // square and a stretched one is a mark drawn wrong—, at the side `mark_side` names or on top of the word, and the word is
  // centred in what is left, cut by that width like every word of this drawing (docs/30, docs/92).
  if (icon != nullptr && icon[0] != '\0') {
    const int32_t line_h = static_cast<int32_t>((face.height != 0) ? face.height : font::kGlyphHeight) *
                           static_cast<int32_t>(scale);
    const bool has_word = (title != nullptr && title[0] != '\0' && line_h > 0 && line_h < face_h);
    int32_t mark_x = x;
    int32_t mark_y = face_y;
    int32_t mark_w = width;
    int32_t mark_h = face_h;
    int32_t word_x = x;
    int32_t word_w = width;
    int32_t word_y = face_y + (face_h - line_h) / 2;
    if (has_word) {
      const int32_t air = 8;
      if (mark_side == kMarkLeft || mark_side == kMarkRight) {
        // **The mark at the edge and the word in the rest**: the corners of the card point outwards —the arrow to the left and the
        // cross to the right— and a key that carried its mark always on the same side would be two corners that look the same
        // (docs/30, docs/92).
        mark_h = face_h;
        mark_w = (face_h <= width - 2 * air) ? face_h : (width - 2 * air);
        mark_y = face_y;
        mark_x = (mark_side == kMarkLeft) ? (x + air) : (x + width - air - mark_w);
        const int32_t from = (mark_side == kMarkLeft) ? (mark_x + mark_w + air) : (x + air);
        const int32_t to = (mark_side == kMarkLeft) ? (x + width - air) : (mark_x - air);
        word_x = from;
        word_w = to - from;
        word_y = face_y + (face_h - line_h) / 2;
      } else {
        // **The mark above and the word below**: a key as wide as it is tall reads as a mark with its name under it, which is
        // what the three of the middle of the card are (docs/30, docs/92).
        mark_x = x;
        mark_y = face_y;
        mark_w = width;
        mark_h = face_h - line_h;
        word_x = x;
        word_w = width;
        word_y = face_y + mark_h;
      }
    }
    if (ring != kMarkPlain) {
      // **The mark inside a circle** (0.192.46, the owner: *«The buttons of the top drop-down panel of the system: Bluetooth, Wifi and the other one
      // have to be always visible, black colour and a black circle around it (without black fill) and if it is activated a white icon
      // with a black filled circle»*): a key that says a state has room for a second signal —the circle— that does not spend the ink of the
      // mark or of the word: **the circle is the switch and the mark is the thing it switches**. The circle is a square of the mark and
      // the mark keeps what the band and two pixels of air leave inside it, so a ring never eats the drawing (docs/30, docs/92).
      const int32_t side = (mark_w < mark_h) ? mark_w : mark_h;
      const int32_t radius = (side - 2) / 2;
      const int32_t band = (radius >= 18) ? 3 : 2;
      const int32_t cx = mark_x + mark_w / 2;
      const int32_t cy = mark_y + mark_h / 2;
      if (ring == kMarkRingOn) {
        draw_disc(view, cx, cy, radius, text_level, mode);
      } else {
        for (int32_t step = 0; step < band; ++step) draw_circle(view, cx, cy, radius - step, text_level, mode);
      }
      // **The mark goes the right way of the circle**: on a filled one the drawing is the paper, and on an empty one it is the same ink as the
      // ring, which is the whole of the second signal —one circle, one ink, two states— (docs/30, docs/92). The press turns both of
      // them over with the face, exactly as it turns the word.
      //
      // **And the mark here is the one of the lines and not the one of the file**: `picture_of_a_mark` paints the paper of the drawing over its whole
      // **box** —that is how a PNG of one level is put over a face—, and inside a circle those four corners are a frame
      // that sticks out of the disc and that nobody has asked for (found on the emulator with the Bluetooth and the WiFi of the panel: the picture has a square
      // background and the circle is round). The three radios have their drawing of lines in `draw_icon`, that is to say the circle keeps the
      // drawing and that is all (docs/30, docs/92).
      const uint8_t mark_ink = (ring == kMarkRingOn) ? face_level : text_level;
      const int32_t inner = radius - band - 1;
      if (inner > 0) draw_icon(view, icon, cx - inner, cy - inner, 2 * inner, 2 * inner, mark_ink, mode);
    } else if (!picture_of_a_mark(view, icon, mark_x, mark_y, mark_w, mark_h, face_level, text_level, mode)) {
      draw_icon(view, icon, mark_x, mark_y, mark_w, mark_h, text_level, mode);
    }
    if (!has_word || word_w <= 0) return;
    const uint16_t shown_w = label_text(face_slot, title, static_cast<uint16_t>(word_w), scale, shown,
                                        sizeof(shown));
    draw_text(view, face, word_x + (word_w - static_cast<int32_t>(shown_w)) / 2, word_y, shown, scale,
              text_level, mode);
    return;
  }
  // 4. **The tag and the word, inside the face**: a tag is a small word in an outlined box at the left —the same ink as
  // the word and not a fill— and the word is centred in what is left on its right. Both measurements come out of the
  // same `padX` of sixteen, so a tag cannot cut the word the day it grows (docs/92).
  const int32_t line_h = static_cast<int32_t>(face.height) * static_cast<int32_t>(scale);
  int32_t text_left = x + 16;
  int32_t text_width = width - 32;
  if (tag != nullptr && tag[0] != '\0') {
    const uint16_t tag_text_w = font::width(face, tag, scale);
    const int32_t tag_w = static_cast<int32_t>(tag_text_w) + 12;
    const int32_t tag_h = line_h + 4;
    const int32_t tag_x = x + 8;
    const int32_t tag_y = face_y + (face_h - tag_h) / 2;
    draw_round_bevel(view, tag_x, tag_y, static_cast<uint16_t>(tag_w), static_cast<uint16_t>(tag_h), 4, text_level,
                     text_level, mode);
    static char shown_tag[64];
    label_text(face_slot, tag, static_cast<uint16_t>(tag_w - 12), scale, shown_tag, sizeof(shown_tag));
    draw_text(view, face, tag_x + 6, tag_y + 2, shown_tag, scale, text_level, mode);
    text_left = tag_x + tag_w + 8;
    text_width = width - (text_left - x) - 16;
  }
  if (title != nullptr && title[0] != '\0' && text_width > 0 && line_h > 0) {
    // **The word is cut by the control and not by the frame**: the prefix that fits and three dots, which is what a
    // label does, so a button and a label end the same way (docs/30, docs/90).
    const uint16_t shown_w =
        label_text(face_slot, title, static_cast<uint16_t>(text_width), scale, shown, sizeof(shown));
    const int32_t word_x = text_left + (text_width - static_cast<int32_t>(shown_w)) / 2;
    const int32_t word_y = face_y + (face_h - line_h) / 2;
    draw_text(view, face, word_x, word_y, shown, scale, text_level, mode);
  }
}

bool button_draw(int16_t slot, uint8_t background, uint8_t border, bool pressed, bool focused,
                 bool primary, const char* title, const char* tag, uint8_t color, uint8_t scale,
                 bool framed, const char* icon, uint8_t mark_side, uint8_t ring) {
  if (!live(slot) || background > 15 || border > 15 || color > 15 || scale == 0 || scale > 16) return false;
  const Canvas& button = g_canvases[slot];
  if (button.width == 0 || button.height == 0) return true;
  const DrawTarget target = open_draw(slot);
  if (target.canvas == nullptr) return false;
  paint_button(*target.canvas, button.face, face_of(button.face), target.x, target.y, button.width, button.height,
               background, border, pressed, focused, primary, title, tag, color, scale, hal::UpdateMode::kDu,
               framed, icon, mark_side, ring);
  // **The frame is opaque, and it covers everything inside it**: a child that did not redraw would be erased by the
  // button's own fill, so the child is asked to draw again whenever the frame does. **And a child is not inverted**: it
  // is a control the app paints with the colours the app gave it, and this system does not reach inside another
  // control's fields (docs/30, docs/90).
  for (int16_t child = button.first_child; child != kNoSlot; child = g_canvases[child].next_sibling) {
    invalidate(child);
  }
  close_draw(target);
  return true;
}

// **The drawing of a button, over the glass itself** (0.179.31): the panel of the system paints on the glass while the page
// under it is held, so its controls cannot be children of the view's tree —the composition of the page at the release
// would erase them— and the card's close button had been a square with a cross drawn by hand, a second way of drawing a
// button in a system that has one. This is that one: a scratch canvas of the size of the control, `paint_button` into it,
// and one `blit` to the surface, which is a copy a row and not an arithmetic a pixel (docs/30, docs/90, docs/92).
//
// **The scratch is a block of the extra memory and not a static** (0.179.32): a fixed `uint8_t scratch[128 * 128 / 2]` is
// **8 192 B of `.dram0.bss`**, and the Paper has no such room —it overflowed the region by 7 704 B and the board stopped
// linking (found by the owner's build, 12/11)—. The block is the size of the control (a 64 by 64 key is **2 048 B**), it is
// given back after the `blit`, and a control bigger than the pool is refused instead of painted half.
//
// **The levels the scratch canvas notes are not the page's**: `put_rect` marks every level it puts down in `g_levels`,
// which is what the *page* reads to choose its cleaner between two apps —a card of the system is not the app's page—, so
// the counters are saved and put back around the drawing.
bool paint_a_button(hal::ISurface& surface, uint16_t x, uint16_t y, uint16_t width, uint16_t height,
                    uint8_t background, uint8_t border, bool pressed, bool focused, bool primary,
                    const char* title, uint8_t color, uint8_t scale, bool framed,
                    const char* icon, uint8_t mark_side, uint8_t ring) {
  pal::MemoryTag who_asks(pal::kMemoryUi, shell::app_id());
  // **A nibble a pixel, so a width that is not even is refused**: half a byte is a pixel and an odd width would shift
  // every row of the control.
  if (width == 0 || height == 0 || (width & 1u) != 0 || scale == 0 || scale > 16) return false;
  if (background > 15 || border > 15 || color > 15) return false;
  const uint16_t stride = static_cast<uint16_t>(width / 2);
  const size_t bytes = static_cast<size_t>(stride) * height;
  void* block = pal::extra_memory().allocate(bytes, true);
  if (block == nullptr) return false;
  Canvas view;
  view.width = width;
  view.height = height;
  view.stride = stride;
  view.bytes = static_cast<uint32_t>(bytes);
  view.bits = static_cast<uint8_t*>(block);
  view.x = 0;
  view.y = 0;
  view.in_use = true;
  const uint16_t levels = g_levels;
  const uint16_t paints = g_paints;
  paint_button(view, -1, font::system_face(), 0, 0, width, height, background, border, pressed, focused, primary,
               title, nullptr, color, scale, hal::UpdateMode::kDu, framed, icon, mark_side, ring);
  g_levels = levels;
  g_paints = paints;
  surface.blit(x, y, width, height, static_cast<const uint8_t*>(block), stride);
  pal::extra_memory().release(block);
  return true;
}

// **The two pixels of the ring of the focus on each side of the mark** (0.189.90): the ring of the focus is drawn *outside*
// the picture —two pixels of band and one of pause— and a control draws inside its own box and nowhere else, so the box
// of the checkbox is the mark plus this air and the ring lands on its border (docs/30, docs/90).
const int32_t kCheckboxAir = 2;

// **A bitmap of the clipart, over the canvas, a strip of one row at a time** (0.189.90): the kernel does not draw
// these marks, `tools/make_toggle_mark.py` rasterises them from the character, and what is done here is to put it. A
// piece of ink of one row is a rectangle of one row, which is what `put_rect` cuts at the sweep and counts by levels:
// pixel by pixel would be a thousand calls for one checkbox and twice the code (docs/30, docs/50, docs/90).
void draw_bits(Canvas& canvas, int32_t x, int32_t y, int32_t w, int32_t h, const uint8_t* bits, uint8_t level) {
  if (bits == nullptr || w <= 0 || h <= 0) return;
  for (int32_t row = 0; row < h; ++row) {
    int32_t column = 0;
    while (column < w) {
      const int32_t at = row * w + column;
      if ((bits[at / 8] & (0x80u >> (at % 8))) == 0) {
        ++column;
        continue;
      }
      int32_t run = column;
      while (run < w) {
        const int32_t next = row * w + run;
        if ((bits[next / 8] & (0x80u >> (next % 8))) == 0) break;
        ++run;
      }
      put_rect(canvas, x + column, y + row, run - column, 1, level);
      column = run;
    }
  }
}

int16_t checkbox_width(int16_t slot) {
  if (!live(slot)) return 0;
  const int32_t width = g_canvases[slot].width;
  // **The width of the mark is the width of the clipart of the two states** (0.189.90): a picture of `U+F204` and
  // `U+F205` and not a box the control computes, so what an app asks for to place the words that name the setting is
  // the advance of the character. It is never wider than the row it lives in, or the words would be given a box with
  // nothing in it (docs/30, docs/90).
  const int32_t mark = toggle_mark::art::kToggleW + 2 * kCheckboxAir;
  if (mark <= 2 * kCheckboxAir) return 0;
  return static_cast<int16_t>((mark > width) ? width : mark);
}

bool checkbox_draw(int16_t slot, uint8_t background, uint8_t border, uint8_t mark, bool checked,
                   bool pressed, bool focused) {
  if (!live(slot) || background > 15 || border > 15 || mark > 15) return false;
  const Canvas& control = g_canvases[slot];
  const uint16_t width = control.width;
  const uint16_t height = control.height;
  if (width == 0 || height == 0) return true;
  const DrawTarget target = open_draw(slot);
  if (target.canvas == nullptr) return false;
  const hal::UpdateMode mode = hal::UpdateMode::kDu;
  // **The row is paper and the mark is the control**: what a checkbox owes is the whole of its frame —a control without
  // a buffer paints the pixels it covers—, but only the capsule on the left is the control. What is to the right of it is
  // the room the child that names the setting needs (docs/30, docs/90).
  draw_fill_rect(*target.canvas, static_cast<uint16_t>(target.x), static_cast<uint16_t>(target.y), width,
                 height, background, mode);
  // **The checkbox is a character of the clipart** (0.189.90, the owner: *«I am quite sure that in fontawesome you will find what
  // you are looking for»*, and he was right): `U+F204 TOGGLE OFF` is the band with its knob at the left and `U+F205 TOGGLE ON` is the same
  // band filled with ink and its knob knocked out to the right, which is the whole of what he asked for —*«a band
  // empty and the other black. If "Yes" is set it is all black, if it is "No" it comes out filled with white»*—. The two tables come from
  // `tools/make_toggle_mark.py` and nothing here draws a capsule or a knob: the clipart is the drawing and this control
  // only chooses which of the two pictures the state wants (docs/30, docs/50, docs/90).
  const int32_t w = toggle_mark::art::kToggleW;
  const int32_t h = toggle_mark::art::kToggleH;
  if (w > 0 && h > 0 && static_cast<int32_t>(width) >= w + 2 * kCheckboxAir) {
    // **The finger lowers the mark one pixel**: a key sinks under the finger and this control is a key that turns, so the
    // picture of a press is the same picture one pixel lower. A third drawing of the switch for the finger would say a
    // state, and the state is not the finger (docs/30, docs/90).
    const int32_t x = target.x + kCheckboxAir;
    const int32_t y = target.y + (static_cast<int32_t>(height) - h) / 2 + (pressed ? 1 : 0);
    // **The focus is the ring of the system and not an inversion** (0.189.90): a button answers a focus with its face
    // inverted because the inversion says "this is the one that will answer" and a button has no state of its own; a
    // switch does, and one that inverted itself would be a switch nobody can read —the ink band of "on" would be the
    // paper band of "off" while the ring of the dial is on it—. Two pixels of band and one of pause, outside the mark
    // (docs/30, docs/92). **The ring goes down before the mark** (0.189.140): the inside of the ring is paper —that is
    // the pause— and drawn after the picture it erased the switch it was pointing at, which is the drawing the test
    // found: an empty capsule under the dial.
    if (focused) {
      const int32_t radius = (h + 4) / 2;
      draw_round_fill(*target.canvas, x - 2, y - 2, w + 4, h + 4, radius, border, mode);
      draw_round_fill(*target.canvas, x - 1, y - 1, w + 2, h + 2, radius - 1, background, mode);
    }
    draw_bits(*target.canvas, x, y, w, h, checked ? toggle_mark::art::kOnBits : toggle_mark::art::kOffBits, border);
  }
  // **The row is opaque too**: the child that names the setting was drawn after this control and the row
  // covers it, so a checkbox that redraws asks its children to draw again, as the button does (docs/30,
  // docs/90).
  for (int16_t child = control.first_child; child != kNoSlot; child = g_canvases[child].next_sibling) {
    invalidate(child);
  }
  close_draw(target);
  return true;
}

// ---- a progress bar (docs/90) ----
//
// **The track and the fill are the same rounded box and the fill is a prefix of it**, which is what makes the
// end of a bar a rounded end and not a cut, and it is two calls because a bar is the cheapest thing on the
// page: no border of three pixels, no ring, no bevel. A bar is the answer to "how much of this is done" and
// nothing about it says "press me" (docs/90).
bool progress_draw(int16_t slot, uint8_t background, uint8_t border, uint8_t track, uint8_t fill,
                   int16_t value) {
  if (!live(slot) || background > 15 || border > 15 || track > 15 || fill > 15) return false;
  const Canvas& bar = g_canvases[slot];
  const int32_t width = bar.width;
  const int32_t height = bar.height;
  if (width == 0 || height == 0) return true;
  const DrawTarget target = open_draw(slot);
  if (target.canvas == nullptr) return false;
  const hal::UpdateMode mode = hal::UpdateMode::kDu;
  int32_t radius = height / 2;
  if (radius > 6) radius = 6;
  // **The frame is one pixel and it goes round the outside of the track**: a bar on a white page that has no
  // frame is a grey smear, and a bar with a frame of three pixels is a button that does nothing (docs/90).
  const int32_t thickness = (width > 8 && height > 8 && border != background) ? 1 : 0;
  draw_round_fill(*target.canvas, target.x, target.y, width, height, radius, background, mode);
  if (thickness != 0) {
    draw_round_fill(*target.canvas, target.x, target.y, width, height, radius, border, mode);
    draw_round_fill(*target.canvas, target.x + thickness, target.y + thickness, width - 2 * thickness,
                    height - 2 * thickness, radius - thickness, background, mode);
  }
  const int32_t pad = thickness + ((height > 12) ? 2 : 1);
  const int32_t inner_x = target.x + pad;
  const int32_t inner_y = target.y + pad;
  const int32_t inner_w = width - 2 * pad;
  const int32_t inner_h = height - 2 * pad;
  if (inner_w <= 0 || inner_h <= 0) {
    close_draw(target);
    return true;
  }
  int32_t inner_radius = inner_h / 2;
  if (inner_radius > 4) inner_radius = 4;
  draw_round_fill(*target.canvas, inner_x, inner_y, inner_w, inner_h, inner_radius, track, mode);
  // **A negative value fills nothing**: it is "the system does not know yet", and drawing it as a full bar
  // would be a page that says everything is done (docs/90).
  if (value > 0) {
    int32_t shown = value;
    if (shown > 100) shown = 100;
    int32_t filled = (inner_w * shown + 50) / 100;
    // **A bar that says something always shows something**: one per cent of a narrow bar is less than a
    // pixel, and a progress that says five while drawing nothing is a progress that lies (docs/90).
    const int32_t least = inner_radius * 2;
    if (filled < least && inner_w >= least) filled = least;
    draw_round_fill(*target.canvas, inner_x, inner_y, filled, inner_h, inner_radius, fill, mode);
    // **And the part that is done wears a ring of ink** (the paper project's `ProgressBar::draw`): the fill is the
    // light tone of the theme —level ten, one of the four levels the cheapest wash of this panel reproduces exactly—
    // and it is the ink of the ring that says where the bar has got to, because a light grey on paper has no edge of
    // its own. A black bar would be a hundred thousand pixels of ink to say the same (docs/50, docs/92).
    if (filled > 4 && inner_h > 4 && border != fill) {
      const int32_t r = (inner_radius > 0) ? inner_radius - 1 : 0;
      draw_round_bevel(*target.canvas, inner_x, inner_y, static_cast<uint16_t>(filled),
                       static_cast<uint16_t>(inner_h), r, border, border, mode);
    }
  }
  close_draw(target);
  return true;
}

// ---- a slider (docs/90) ----
//
// **The system moves the number and the control only draws it**: the arrows of the dial change `value` by
// `step` while the slider has the focus (`luabind` does it, in `ui_button_event`), and the app hears about it
// at `on_change`. What is here is the geometry: a track from the middle of where the knob goes at the minimum
// to the middle of where it goes at the maximum —a track that runs to the edge leaves a knob half outside the
// frame—, the knob as a square of the height of the control, and the number in the right column, measured
// with the face the control was given (docs/30, docs/90).
// **The column of the number, and the tube that is left**: one arithmetic for the paint and for the finger (0.192.34). The number is
// right-aligned against the end of the control and the track keeps the width of **the widest number the control can show** —the
// one of `maximum`—, so the tube does not move when the value gains a digit and a finger that lands at the same place asks for
// the same number whatever the value is now. With the number of the current value the track moved eight pixels every time the
// counter went from nine to ten, and the finger and the paint would have said different things (docs/90).
static int32_t slider_column(const font::Face& face, const char* suffix, uint8_t scale, int16_t maximum) {
  char widest[32];
  snprintf(widest, sizeof(widest), "%d%s", static_cast<int>(maximum), (suffix != nullptr) ? suffix : "");
  const int32_t width = font::width(face, widest, scale);
  return (width > 0) ? (width + 12) : 0;
}

static int32_t slider_knob(int32_t height) {
  int32_t knob = height - 6;
  if (knob > 40) knob = 40;
  if (knob < 10) knob = 10;
  if (knob > height) knob = height;
  return knob;
}

bool slider_draw(int16_t slot, uint8_t background, uint8_t border, uint8_t track, uint8_t fill,
                 uint8_t text, int16_t value, int16_t minimum, int16_t maximum, const char* suffix,
                 uint8_t scale, bool pressed, bool focused) {
  if (!live(slot) || background > 15 || border > 15 || track > 15 || fill > 15 || text > 15) return false;
  const Canvas& slider = g_canvases[slot];
  const int32_t width = slider.width;
  const int32_t height = slider.height;
  if (width == 0 || height == 0) return true;
  if (scale == 0) scale = 1;
  if (scale > 16) scale = 16;
  const DrawTarget target = open_draw(slot);
  if (target.canvas == nullptr) return false;
  const hal::UpdateMode mode = hal::UpdateMode::kDu;
  const font::Face& face = face_of(slider.face);
  // **The number and its unit**: `suffix` is the `%` or the ` C`, because a number without it means something
  // else —an app that wants another word beside it adds a label of its own, which is a child control—.
  if (maximum < minimum) {
    const int16_t swap = minimum;
    minimum = maximum;
    maximum = swap;
  }
  int32_t shown_value = value;
  if (shown_value < minimum) shown_value = minimum;
  if (shown_value > maximum) shown_value = maximum;
  char shown[32];
  snprintf(shown, sizeof(shown), "%d%s", static_cast<int>(shown_value),
           (suffix != nullptr) ? suffix : "");
  const int32_t text_w = font::width(face, shown, scale);
  const int32_t line_h =
      static_cast<int32_t>((face.height != 0) ? face.height : font::kGlyphHeight) * scale;
  // **The slider is the paper project's `Slider::draw()`** (0.97.0, docs/92): the track is a **tube** —paper inside and
  // an outline of one pixel— and the part the value has taken is **filled with the ink of the outline**, so "where am I"
  // and "how much is left" are two things a person reads at once. The knob is a **circle of the height of the control**:
  // paper with an outline, and **filled ink with a dot of paper in the middle while it has the focus**, which is the
  // signal an inverted button gives. The number goes in the right column with its unit.
  //
  // **And there is no frame round the control**, which is what this drawing had: a chip round a slider says "press me",
  // and a slider is not a thing a finger presses — it is a thing the dial moves (docs/30, docs/90).
  (void)pressed;
  // **The control paints every pixel of its rectangle and not only the tube**: the canvas of an app is not cleared
  // between frames, so a knob that has moved would leave the knob of the frame before on the glass. It is the same
  // promise a button makes with its box, and the paper project gets it from the panel under the slider (docs/30, docs/90).
  draw_fill_rect(*target.canvas, static_cast<uint16_t>(target.x), static_cast<uint16_t>(target.y),
                 static_cast<uint16_t>(width), static_cast<uint16_t>(height), background, mode);
  const int32_t line = 1;
  const int32_t knob = slider_knob(height);
  const int32_t radius = knob / 2;
  const int32_t column = slider_column(face, suffix, scale, maximum);
  const int32_t left = target.x + radius;
  const int32_t right = target.x + width - column - radius;
  int32_t track_h = height / 4;
  if (track_h < 8) track_h = 8;
  if (track_h > knob) track_h = knob;
  const int32_t middle = target.y + height / 2;
  if (right > left) {
    // The tube, empty: paper and the outline of the ink.
    draw_round_fill(*target.canvas, left, middle - track_h / 2, right - left, track_h, track_h / 2, background, mode);
    draw_round_bevel(*target.canvas, left, middle - track_h / 2, right - left, track_h, track_h / 2, border, border,
                     mode);
    int32_t position = left;
    if (maximum > minimum) {
      position = left + static_cast<int32_t>((static_cast<int64_t>(right - left) * (shown_value - minimum)) /
                                             (maximum - minimum));
    }
    if (position - left > line) {
      draw_round_fill(*target.canvas, left, middle - track_h / 2, position - left, track_h, track_h / 2, fill, mode);
    }
    // **The knob**, a circle of the height of the control, on the value.
    const int32_t kx = position - radius;
    const int32_t ky = middle - radius;
    draw_round_fill(*target.canvas, kx, ky, knob, knob, radius, background, mode);
    if (focused) {
      // **With the focus the knob is ink and leaves a dot of paper in the middle**, which is two colours and can be
      // cleaned with the cheapest wash (docs/50, docs/92).
      draw_round_fill(*target.canvas, kx, ky, knob, knob, radius, border, mode);
      const int32_t dot = radius / 2;
      if (dot >= 4) {
        draw_round_fill(*target.canvas, kx + (knob - dot) / 2, ky + (knob - dot) / 2, dot, dot, dot / 2, background,
                        mode);
      }
    } else {
      draw_round_bevel(*target.canvas, kx, ky, knob, knob, radius, border, border, mode);
    }
    // And the number, in its column.
    if (text_w > 0) {
      draw_text(*target.canvas, face, target.x + width - column + 12, target.y + (height - line_h) / 2, shown, scale,
                text, mode);
    }
  }
  close_draw(target);
  return true;
}

// **Where the number falls when a finger falls on it** (0.192.34): the same tube the knob is drawn on, the same radius and the same column of
// the number, and the value snapped to `step` from `minimum`. The point comes in the frame of the view —which is the frame the
// finger of `touch.cpp` speaks— and the control turns it into its own. A slider that only the dial moves is a control a board
// with no dial cannot use: the Banner and the settings had exactly this hole (docs/30, docs/90).
int16_t slider_value_at(int16_t slot, uint16_t x, const char* suffix, uint8_t scale, int16_t minimum, int16_t maximum,
                        int16_t step) {
  if (!live(slot)) return minimum;
  if (maximum < minimum) {
    const int16_t swap = minimum;
    minimum = maximum;
    maximum = swap;
  }
  if (scale == 0) scale = 1;
  if (scale > 16) scale = 16;
  const Canvas& slider = g_canvases[slot];
  if (slider.width == 0 || slider.height == 0) return minimum;
  const font::Face& face = face_of(slider.face);
  const int32_t radius = slider_knob(slider.height) / 2;
  const int32_t column = slider_column(face, suffix, scale, maximum);
  const int32_t left = static_cast<int32_t>(slider.x) + radius;
  const int32_t right = static_cast<int32_t>(slider.x) + slider.width - column - radius;
  if (right <= left || maximum <= minimum) return (x < static_cast<uint16_t>(left)) ? minimum : maximum;
  int32_t at = static_cast<int32_t>(x);
  if (at < left) at = left;
  if (at > right) at = right;
  const int32_t span = right - left;
  const int32_t range = maximum - minimum;
  // The middle of the finger on the middle of the knob: the number is the one whose knob would be drawn under it.
  int32_t asked = minimum + static_cast<int32_t>((static_cast<int64_t>(at - left) * range + span / 2) / span);
  if (step > 1) {
    const int32_t off = asked - minimum;
    asked = minimum + ((off + step / 2) / step) * step;
  }
  if (asked < minimum) asked = minimum;
  if (asked > maximum) asked = maximum;
  return static_cast<int16_t>(asked);
}

// ---- a row of a list (docs/90) ----
//
// **One line and the two columns of it**: the title on the left and the detail on the right, which is where a
// date or a size goes, and a subtitle under the title in the dim colour. Every line is cut with `"..."` at its
// own column —the ellipsis is the label's, so a row and a label cannot disagree— and a row that is **marked**
// is inverted, because on this glass "this is the one" is ink and paper swapped and not a grey (docs/90).
//
// **The painter is one function and the row and the list share it**: two painters of the same list always drift,
// and a list whose rows look almost like a `ui.row` is a page that looks almost right (docs/90).
void paint_row(Canvas& canvas, int32_t x, int32_t y, int32_t width, int32_t height, int8_t face_handle,
               const char* title, const char* detail, const char* subtitle, uint8_t text, uint8_t dim,
               uint8_t background, uint8_t scale, bool marked, bool separator, hal::UpdateMode mode) {
  if (width <= 0 || height <= 0) return;
  const font::Face& face = face_of(face_handle);
  // **Inverted, not greyed**: a marked row is the row of the page that the person is on, and the only two
  // levels that can say that at once are ink and paper (docs/90).
  const uint8_t paper = marked ? text : background;
  const uint8_t ink = marked ? background : text;
  const uint8_t faint = marked ? background : dim;
  draw_fill_rect(canvas, static_cast<uint16_t>(x), static_cast<uint16_t>(y), static_cast<uint16_t>(width),
                 static_cast<uint16_t>(height), paper, mode);
  // The lines live in a static block and not on the stack, for the reason a label's do: a control that is
  // drawn may not borrow the stack of the loop task (docs/75).
  static char lines[3][256];
  const int32_t pad = (width > 24) ? 8 : 4;
  const int32_t line_h =
      static_cast<int32_t>((face.height != 0) ? face.height : font::kGlyphHeight) * scale;
  const bool has_detail = detail != nullptr && detail[0] != '\0';
  const bool has_subtitle = subtitle != nullptr && subtitle[0] != '\0';
  const int32_t detail_w = has_detail ? font::width(face, detail, scale) : 0;
  const int32_t room = width - 2 * pad - ((detail_w > 0) ? detail_w + 12 : 0);
  if (title != nullptr && title[0] != '\0' && room > 0) {
    label_text(face_handle, title, static_cast<uint16_t>(room), scale, lines[0], sizeof(lines[0]));
    const int32_t lines_used = has_subtitle ? 2 : 1;
    const int32_t block = lines_used * line_h + ((lines_used > 1) ? 2 : 0);
    const int32_t top = y + (height - block) / 2;
    draw_text(canvas, face, x + pad, top, lines[0], scale, ink, mode);
    if (has_subtitle) {
      label_text(face_handle, subtitle, static_cast<uint16_t>(room), scale, lines[1], sizeof(lines[1]));
      draw_text(canvas, face, x + pad, top + line_h + 2, lines[1], scale, faint, mode);
    }
  }
  if (has_detail) {
    // The detail is right-aligned and cut to what is left after the title's column, so the two of them never
    // overlap: a row whose size runs into its name is a row that cannot be read (docs/90).
    label_text(face_handle, detail, static_cast<uint16_t>(detail_w), scale, lines[2], sizeof(lines[2]));
    const int32_t box = has_subtitle ? 2 * line_h + 2 : line_h;
    const int32_t top = y + (height - box) / 2;
    draw_text(canvas, face, x + width - pad - detail_w, top, lines[2], scale, faint, mode);
  }
  if (separator && height > 2) {
    put_rect(canvas, x + pad, y + height - 1, width - 2 * pad, 1, faint);
    mark_box(canvas, x + pad, y + height - 1, width - 2 * pad, 1, mode);
  }
}

bool row_draw(int16_t slot, const char* title, const char* detail, const char* subtitle, uint8_t text,
              uint8_t dim, uint8_t background, uint8_t scale, bool marked, bool separator) {
  if (!live(slot) || text > 15 || dim > 15 || background > 15) return false;
  const Canvas& row = g_canvases[slot];
  if (row.width == 0 || row.height == 0) return true;
  if (scale == 0) scale = 1;
  if (scale > 16) scale = 16;
  const DrawTarget target = open_draw(slot);
  if (target.canvas == nullptr) return false;
  paint_row(*target.canvas, target.x, target.y, row.width, row.height, row.face, title, detail, subtitle,
            text, dim, background, scale, marked, separator, hal::UpdateMode::kDu);
  close_draw(target);
  return true;
}

// **A row of a list that the app builds** (0.104.0): the paper of the row —or its ink when it is the marked one—, the
// line of the separator under it, and the ring of the focus as the inversion every control of this system uses. **The
// words are not here**: they are the control the app adds inside the entry, which is the whole point of an entry that
// is a control and not a line of data (docs/30, docs/90).
bool entry_draw(int16_t slot, uint8_t background, uint8_t border, bool separator, bool marked,
                bool focused) {
  if (!live(slot) || background > 15 || border > 15) return false;
  const Canvas& entry = g_canvases[slot];
  if (entry.width == 0 || entry.height == 0) return true;
  const DrawTarget target = open_draw(slot);
  if (target.canvas == nullptr) return false;
  const hal::UpdateMode mode = hal::UpdateMode::kDu;
  // **Inverted and not greyed**, the same rule the rows of a data list follow: ink and paper are the two levels that
  // can say "this one" at once, and the focus says it with the same signal a button gives (docs/90).
  const bool lit = marked || focused;
  const uint8_t paper = lit ? border : background;
  const uint8_t ink = lit ? background : border;
  draw_fill_rect(*target.canvas, static_cast<uint16_t>(target.x), static_cast<uint16_t>(target.y),
                 entry.width, entry.height, paper, mode);
  if (separator && entry.height > 2) {
    const int32_t pad = (entry.width > 24) ? 8 : 4;
    put_rect(*target.canvas, target.x + pad, target.y + entry.height - 1,
             static_cast<uint16_t>(static_cast<int32_t>(entry.width) - 2 * pad), 1, ink);
    mark_box(*target.canvas, target.x + pad, target.y + entry.height - 1,
             static_cast<uint16_t>(static_cast<int32_t>(entry.width) - 2 * pad), 1, mode);
  }
  // The row is opaque: the child that says what it is was drawn after it and this paint covers it, so an entry
  // that redraws asks its children to draw again, as a button does (docs/30, docs/90).
  for (int16_t child = entry.first_child; child != kNoSlot; child = g_canvases[child].next_sibling) {
    invalidate(child);
  }
  close_draw(target);
  return true;
}

// ---- a panel: the room that arranges what it holds (docs/90) ----

bool canvas_resize(int16_t slot, uint16_t width, uint16_t height) {
  Canvas* target = find(slot);
  if (target == nullptr || width == 0 || height == 0) return false;
  // **A control with a buffer is not resized here**: its pixels are a block of the extra memory handed out
  // with a size, and a size that changes is a release and a new canvas, which is the app's to ask (docs/90).
  if (target->bits != nullptr) return false;
  if (target->width == width && target->height == height) return true;
  target->width = width;
  target->height = height;
  invalidate(slot);
  return true;
}

uint16_t panel_layout(int16_t slot, PanelFlow flow, uint16_t padding, uint16_t gap,
                      const PanelChild* children, uint16_t count) {
  pal::MemoryTag who_asks(pal::kMemoryUi, shell::app_id());
  if (!live(slot) || children == nullptr || count == 0) return 0;
  const Canvas& panel = g_canvases[slot];
  const int32_t inner_w = static_cast<int32_t>(panel.width) - 2 * static_cast<int32_t>(padding);
  const int32_t inner_h = static_cast<int32_t>(panel.height) - 2 * static_cast<int32_t>(padding);
  if (inner_w <= 0 || inner_h <= 0) return 0;

  // **Only the children that are still this panel's** are arranged: a control that moved to another panel is
  // not this one's business, and counting it would put a gap where nobody is (docs/90). **The list is as long as the
  // panel is** (0.103.0): sixteen of them live on the stack and a longer one takes a block, so a page of forty rows in
  // one panel is a page laid out and not a page laid out in half (docs/75, docs/90).
  PanelChild on_stack[16];
  PanelChild* mine = on_stack;
  void* block = nullptr;
  if (count > 16) {
    block = pal::extra_memory().allocate(sizeof(PanelChild) * count, true);
    if (block != nullptr) mine = static_cast<PanelChild*>(block);
  }
  const uint16_t room = (block != nullptr || count <= 16) ? count : 16;
  uint16_t used = 0;
  for (uint16_t i = 0; i < room; ++i) {
    const Canvas* child = find(children[i].slot);
    if (child == nullptr || child->parent != slot) continue;
    mine[used] = children[i];
    ++used;
  }
  if (used == 0) {
    if (block != nullptr) pal::extra_memory().release(block);
    return 0;
  }

  uint8_t moved = 0;
  if (flow == PanelFlow::kOverlay) {
    for (uint16_t i = 0; i < used; ++i) {
      if (place(mine[i].slot, padding, padding)) ++moved;
    }
    if (block != nullptr) pal::extra_memory().release(block);
    return moved;
  }

  const bool vertical = (flow == PanelFlow::kVertical);
  const int32_t span = vertical ? inner_h : inner_w;
  const int32_t across = vertical ? inner_w : inner_h;
  // **Three ways to be laid out, and each cell says which one** (0.103.0): a `share` claims that percentage of the
  // inside of the box and comes out first, a `weight` splits what is left after the shares and the cells that keep
  // their own size, and a cell with neither keeps the size it was made with.
  int32_t fixed = 0;
  int32_t shared = 0;
  int32_t total_weight = 0;
  uint16_t weighted = 0;
  for (uint16_t i = 0; i < used; ++i) {
    const Canvas& child = g_canvases[mine[i].slot];
    const int32_t size = vertical ? child.height : child.width;
    if (mine[i].share > 0) {
      int32_t claimed = (span * static_cast<int32_t>(mine[i].share)) / 100;
      if (claimed > span) claimed = span;
      if (claimed < 0) claimed = 0;
      shared += claimed;
    } else if (mine[i].weight == 0) {
      fixed += size;
    } else {
      total_weight += mine[i].weight;
      ++weighted;
    }
  }
  const int32_t gaps = static_cast<int32_t>(gap) * ((used > 1) ? (used - 1) : 0);
  int32_t free_room = span - fixed - gaps - shared;
  if (free_room < 0) free_room = 0;
  int32_t given = 0;
  int32_t cursor = static_cast<int32_t>(padding);
  for (uint16_t i = 0; i < used; ++i) {
    Canvas& child = g_canvases[mine[i].slot];
    int32_t size = vertical ? child.height : child.width;
    if (mine[i].share > 0) {
      // **The percentage is of the inside of the box** and not of what is left: a cell that says 50 is half the box
      // whether its brothers are fixed, weighted or absent.
      size = (span * static_cast<int32_t>(mine[i].share)) / 100;
      if (size < 0) size = 0;
      if (size > span) size = span;
    } else if (mine[i].weight > 0 && total_weight > 0) {
      // **The last one takes the remainder**, or a hundred pixels of rounding leave a strip of page at the
      // bottom of the panel that nobody asked for (docs/90).
      size = (weighted <= 1) ? (free_room - given) : ((free_room * mine[i].weight) / total_weight);
      if (size < 0) size = 0;
      given += size;
      --weighted;
    }
    // Across the flow a child is as big as the panel —a row of a column is as wide as the column— and along
    // it, the size it was given. A control with a buffer keeps its own size and only moves.
    const uint16_t new_w = static_cast<uint16_t>(vertical ? across : size);
    const uint16_t new_h = static_cast<uint16_t>(vertical ? size : across);
    canvas_resize(mine[i].slot, new_w, new_h);
    const uint16_t x = static_cast<uint16_t>(vertical ? padding : cursor);
    const uint16_t y = static_cast<uint16_t>(vertical ? cursor : padding);
    if (place(mine[i].slot, x, y)) ++moved;
    cursor += size + static_cast<int32_t>(gap);
  }
  if (block != nullptr) pal::extra_memory().release(block);
  return moved;
}

// ---- a strip of tabs (docs/90) ----
//
// **Equal columns and a line that is missing under the chosen one**: on two tones there is no bold and no
// colour, so "you are here" is said by taking the line away instead of by adding anything, and a tab that is
// drawn with a line under it is a tab that is not the one (docs/90).
//
// **The cross of a tab that can be closed is one arithmetic** (0.161.0): `tab_cross_side` says how big it is, the
// paint puts it on the right of the tab and `tab_under` answers with the same box, so what a finger presses is what
// the glass painted (docs/30, docs/90).
int32_t tab_cross_side(int32_t height, int32_t column) {
  int32_t side = height / 3;
  if (side > column / 6) side = column / 6;
  if (side < 8) side = 8;
  if (side > height - 8) side = (height > 8) ? height - 8 : 8;
  return side;
}

// **The rows of a strip of tabs** (0.189.106, the owner: *«The tabs control will have to be able to work with several rows
// of tabs»*): a strip is as many rows as its height holds —**never under fifty-two pixels a row**, the floor of a finger
// of this system— and the tabs are spread over them in columns. A strip that fits in one row is the strip it always was; nine
// tabs of 540 px are three rows of three, and the last row is left as wide as the others so a cell is always in the same place
// (docs/30, docs/90, docs/92).
struct TabGrid {
  int32_t rows = 1;
  int32_t columns = 1;
  int32_t cell_w = 0;
  int32_t cell_h = 0;
};

TabGrid tab_grid(const Canvas& strip, uint8_t count) {
  TabGrid grid;
  if (strip.width == 0 || strip.height == 0 || count == 0) return grid;
  int32_t rows = strip.height / kTabRowFloor;
  if (rows < 1) rows = 1;
  if (rows > count) rows = count;
  if (rows > 4) rows = 4;
  int32_t columns = (count + rows - 1) / rows;
  if (columns < 1) columns = 1;
  grid.rows = rows;
  grid.columns = columns;
  grid.cell_w = strip.width / columns;
  grid.cell_h = strip.height / rows;
  return grid;
}

bool tabs_paint(int16_t slot, const char* const* labels, uint8_t count, uint8_t index, uint8_t lit,
                uint8_t text, uint8_t background, uint8_t scale, bool closeable) {
  if (!live(slot) || text > 15 || background > 15) return false;
  // **A strip that says how many tabs it has and hands no name is not a strip** (0.169.2): `count == 0` is the empty
  // page state that washes itself (0.164.2) and it is a different thing from three tabs with nothing to write in them,
  // which is a control asked for something nobody can see and is refused here (docs/30, docs/90).
  if (count > 0 && labels == nullptr) return false;
  const Canvas& strip = g_canvases[slot];
  const int32_t width = strip.width;
  const int32_t height = strip.height;
  if (width == 0 || height == 0) return true;
  if (scale == 0) scale = 1;
  if (scale > 16) scale = 16;
  const DrawTarget target = open_draw(slot);
  if (target.canvas == nullptr) return false;
  const hal::UpdateMode mode = hal::UpdateMode::kDu;
  const font::Face& face = face_of(strip.face);
  draw_fill_rect(*target.canvas, static_cast<uint16_t>(target.x), static_cast<uint16_t>(target.y),
                 static_cast<uint16_t>(width), static_cast<uint16_t>(height), background, mode);
  // **A strip with no tab is a strip that washes itself** (0.164.2): the empty box is a page state of
  // its own —a terminal whose only tab was closed— and returning before the fill left the words of the
  // tabs that go away on the glass for ever, which is a broken page and not an empty one. The count is
  // checked here and not in the guard because the guard is also what decides whether the paint costs
  // anything at all (docs/30, docs/90).
  if (labels == nullptr || count == 0) {
    close_draw(target);
    return true;
  }
  const TabGrid grid = tab_grid(strip, count);
  // **Two pixels of line**, which is the thickness the paper project gives a tab and the bar of a menu (docs/92).
  int32_t line = 2;
  if (line > grid.cell_h / 4) line = (grid.cell_h / 4 > 0) ? grid.cell_h / 4 : 1;
  const int32_t line_h =
      static_cast<int32_t>((face.height != 0) ? face.height : font::kGlyphHeight) * scale;
  static char shown[128];
  for (uint8_t i = 0; i < count; ++i) {
    // **On cau cada pestanya**: its row of the grid and its column, which is the same sum the finger makes (`tab_under`), so
    // the tab that is drawn is the tab that answers (docs/30, docs/90).
    const int32_t row = static_cast<int32_t>(i) / grid.columns;
    const int32_t col = static_cast<int32_t>(i) % grid.columns;
    const int32_t x0 = target.x + col * grid.cell_w;
    const int32_t x1 = (col + 1 == grid.columns) ? (target.x + width) : (x0 + grid.cell_w);
    const int32_t y0 = target.y + row * grid.cell_h;
    const int32_t height = grid.cell_h;
    const bool chosen = (static_cast<uint8_t>(i + 1) == index);
    // **The tab that will answer is drawn inverted**, which is the one signal this system uses for "here is the
    // dial" and the paper project's rule for its strip (`lit = enabled() && (focused() || isPressed())`): the face
    // takes the ink, the word takes the paper, and the lines of the bookmark and of the bottom go the other way
    // round. On a glass of two and a half tones the inversion is the only thing a person reads as "this one"
    // (0.99.0, docs/92).
    const bool the_one = (lit != 0) && (static_cast<uint8_t>(i + 1) == lit);
    const uint8_t line_level = the_one ? background : text;
    // The word keeps the ink unless the face took it: a lit tab is ink with a paper word, and every other tab is
    // paper with an ink one (the paper project: `lit ? panelBg : text`).
    const uint8_t face_level = the_one ? background : text;
    if (the_one) {
      put_rect(*target.canvas, x0, y0, x1 - x0, height, text);
    }
    // **The tab you are on is a bookmark**: two pixels of line on its left, on its top and on its right, **and not on
    // the bottom**, so the line it sits on is not painted under it and the eye reads that tab as being in front of the
    // page below. On a glass of two and a half tones there is no colour to say which one is in front, and those three
    // lines are the whole signal —it is the paper project's `TabStrip::draw()`, and it is not the underline this
    // control had before (0.97.0, docs/92).
    if (chosen) {
      put_rect(*target.canvas, x0, y0, line, height, line_level);
      put_rect(*target.canvas, x1 - line, y0, line, height, line_level);
      put_rect(*target.canvas, x0, y0, x1 - x0, line, line_level);
    } else {
      put_rect(*target.canvas, x0, y0 + height - line, x1 - x0, line, line_level);
    }
    // The word, in the middle of its column and between the bookmark and the line.
    if (labels[i] != nullptr && labels[i][0] != '\0' && (x1 - x0 - 2 * line) > 8) {
      // **The cross takes its room from the word** (0.161.0): a strip that closes its tabs gives the right of every
      // tab to the cross, so the label is measured against what is left and a long word is cut there instead of being
      // painted under it (docs/30, docs/90).
      const int32_t room = (x1 - x0 - 2 * line) - 8 - (closeable ? tab_cross_side(height, x1 - x0) + 6 : 0);
      if (room > 8) {
        const uint16_t taken = label_text(strip.face, labels[i], static_cast<uint16_t>(room), scale, shown, sizeof(shown));
        const int32_t at_x = x0 + (room - static_cast<int32_t>(taken)) / 2;
        const int32_t at_y = y0 + (height - line_h) / 2;
        draw_text(*target.canvas, face, at_x, at_y, shown, scale, face_level, mode);
      }
    }
    // **The cross of a tab that can be closed** (0.161.0): two diagonals of two pixels on the right of the tab and
    // centred vertically, in the ink of the tab, and drawn where `tabs_close_at` answers —the paint and the finger are
    // the same arithmetic and not two— (docs/30, docs/90).
    if (closeable) {
      const int32_t side = tab_cross_side(height, x1 - x0);
      const int32_t cx = x1 - 6 - side;
      const int32_t cy = y0 + (height - side) / 2;
      for (int32_t step = 0; step < side; ++step) {
        put_rect(*target.canvas, cx + step, cy + step, 2, 2, face_level);
        put_rect(*target.canvas, cx + side - step - 2, cy + step, 2, 2, face_level);
      }
    }
  }
  close_draw(target);
  return true;
}

bool tabs_draw(int16_t slot, const char* const* labels, uint8_t count, uint8_t index, uint8_t lit, uint8_t text,
               uint8_t background, uint8_t scale) {
  return tabs_paint(slot, labels, count, index, lit, text, background, scale, false);
}

bool tabs_draw_closeable(int16_t slot, const char* const* labels, uint8_t count, uint8_t index, uint8_t lit,
                         uint8_t text, uint8_t background, uint8_t scale) {
  return tabs_paint(slot, labels, count, index, lit, text, background, scale, true);
}

// **Which tab of a strip is at a point, and whether the point is on its cross** (0.161.0): one arithmetic for the two
// answers, because a finger has to land on what the glass painted and the paint is `tabs_paint`'s (docs/30).
uint8_t tab_under(int16_t slot, uint8_t count, uint16_t x, uint16_t y, bool on_the_cross) {
  if (!live(slot) || count == 0) return 0;
  const Canvas& strip = g_canvases[slot];
  if (strip.width == 0 || strip.height == 0) return 0;
  const TabGrid grid = tab_grid(strip, count);
  if (grid.cell_w <= 0 || grid.cell_h <= 0) return 0;
  const int32_t px = static_cast<int32_t>(x) - static_cast<int32_t>(strip.x);
  const int32_t py = static_cast<int32_t>(y) - static_cast<int32_t>(strip.y);
  if (py < 0 || py >= strip.height) return 0;
  if (px < 0 || px >= strip.width) return 0;
  // **The cell of the grid**, row first and then the column: a strip of one row is the sum it always was (docs/30, docs/90).
  const int32_t row = py / grid.cell_h;
  const int32_t col = px / grid.cell_w;
  const uint8_t which = static_cast<uint8_t>(row * grid.columns + col + 1);
  if (which == 0 || which > count) return 0;
  const int32_t x0 = col * grid.cell_w;
  const int32_t x1 = (col + 1 == grid.columns) ? strip.width : (x0 + grid.cell_w);
  const int32_t side = tab_cross_side(grid.cell_h, x1 - x0);
  // **The cross a finger presses is at least `kTabCrossHit` on a side** (0.161.0): what is painted is the cross, what
  // is pressed is a box around it, because a finger is not a mouse —and that box is the strip's own and not a number
  // an app guesses— (docs/90).
  const int32_t hit = (side > kTabCrossHit) ? side : kTabCrossHit;
  const int32_t cx = x1 - 6 - side + side / 2;
  const int32_t cy = row * grid.cell_h + grid.cell_h / 2;
  const bool inside = (px >= cx - hit / 2) && (px < cx + hit / 2) && (py >= cy - hit / 2) && (py < cy + hit / 2);
  if (on_the_cross && !inside) return 0;
  return which;
}

uint8_t tabs_close_at(int16_t slot, uint8_t count, uint16_t x, uint16_t y) {
  return tab_under(slot, count, x, y, true);
}

uint8_t tabs_tab_at(int16_t slot, uint8_t count, uint16_t x, uint16_t y) {
  return tab_under(slot, count, x, y, false);
}

bool tabs_grid(int16_t slot, uint8_t count, uint8_t* rows, uint8_t* columns) {
  if (!live(slot) || count == 0) return false;
  const TabGrid grid = tab_grid(g_canvases[slot], count);
  if (grid.cell_w <= 0 || grid.cell_h <= 0) return false;
  if (rows != nullptr) *rows = static_cast<uint8_t>(grid.rows);
  if (columns != nullptr) *columns = static_cast<uint8_t>(grid.columns);
  return true;
}

// ---- a list (docs/90) ----

namespace {

// How many rows of that height fit in that height at all, cut at thirty-two: a page longer than that is a page
// nobody reads (docs/90).
uint8_t rows_fitting(uint16_t height, uint16_t row_height) {
  if (row_height == 0) return 0;
  int32_t rows = static_cast<int32_t>(height) / static_cast<int32_t>(row_height);
  if (rows > 32) rows = 32;
  return static_cast<uint8_t>((rows > 0) ? rows : 0);
}

}  // namespace

ListPage list_page_of(uint16_t height, uint16_t row_height, uint16_t items) {
  ListPage out = {0, 0};
  if (row_height == 0 || items == 0) return out;
  const uint8_t whole = rows_fitting(height, row_height);
  if (whole == 0) return out;
  const uint32_t loose = (static_cast<uint32_t>(items) + whole - 1) / whole;
  if (loose <= 1) {
    // **A list that fits says nothing about pages**: every row is on the one page and no band is taken from it.
    out.rows = whole;
    out.pages = 1;
    return out;
  }
  // The footer takes its band, and the rows are counted again in what is left: the band can cost a row, and a
  // list that counted without it would draw a row under the footer (docs/90).
  const int32_t room = static_cast<int32_t>(height) - static_cast<int32_t>(list_footer(row_height));
  uint8_t rows = (room > 0) ? static_cast<uint8_t>(room / static_cast<int32_t>(row_height)) : 0;
  if (rows == 0) rows = 1;
  uint32_t pages = (static_cast<uint32_t>(items) + rows - 1) / rows;
  if (pages > 255) pages = 255;
  out.rows = rows;
  out.pages = static_cast<uint8_t>(pages);
  return out;
}

bool list_draw(int16_t slot, uint8_t count, uint8_t rows, uint8_t page, uint8_t pages, uint8_t marked,
               const char* const* titles, const char* const* details, const char* const* subtitles,
               uint16_t row_height, uint8_t text, uint8_t dim, uint8_t background, uint8_t scale,
               bool separator, bool focused) {
  // **An empty list still owes its background**: a frame with nothing in it is white paper and not a hole where
  // the page before it shows through, which is the same rule a label follows (docs/90).
  if (!live(slot) || (count > 0 && titles == nullptr) || row_height == 0 || text > 15 || dim > 15 ||
      background > 15) {
    return false;
  }
  const Canvas& list = g_canvases[slot];
  const int32_t width = list.width;
  const int32_t height = list.height;
  if (width == 0 || height == 0) return true;
  if (scale == 0) scale = 1;
  if (scale > 16) scale = 16;
  const DrawTarget target = open_draw(slot);
  if (target.canvas == nullptr) return false;
  const hal::UpdateMode mode = hal::UpdateMode::kDu;
  draw_fill_rect(*target.canvas, static_cast<uint16_t>(target.x), static_cast<uint16_t>(target.y),
                 static_cast<uint16_t>(width), static_cast<uint16_t>(height), background, mode);
  const int32_t footer = (pages > 1) ? static_cast<int32_t>(list_footer(row_height)) : 0;
  // **Counting the rows that fit is not used for painting** (0.183.2): the rows of a page are the kernel's arithmetic
  // and the app was already told how many they are (`list_page_of`), so this call paints the rows it is given and stops
  // where the foot begins. It stays in the signature because it is the number the caller and the paint agreed on, and a
  // paint that ignored it would be a list saying two things about its own page.
  (void)rows;
  const int32_t last_row = height - footer;
  for (uint8_t i = 0; i < count; ++i) {
    const int32_t row_y = static_cast<int32_t>(i) * static_cast<int32_t>(row_height);
    // **A row never goes under the footer**: the page is the rows that fit and the app was told how many, so a
    // row that would not fit is a row of the next page and not a row half drawn (docs/90).
    if (row_y + static_cast<int32_t>(row_height) > last_row) break;
    paint_row(*target.canvas, target.x, target.y + row_y, width, static_cast<int32_t>(row_height), list.face,
              (titles[i] != nullptr) ? titles[i] : "",
              (details != nullptr) ? details[i] : nullptr,
              (subtitles != nullptr) ? subtitles[i] : nullptr, text, dim, background, scale,
              static_cast<uint8_t>(i + 1) == marked, separator && (i + 1 < count), mode);
  }
  if (footer > 0) {
    // **The foot goes to the bottom of the box, the lowest it can be** (0.183.2, the owner: *«a long list usually has the
    // paginator under it, and it has to be as far down in the control as it goes, to leave the most room to the entries of
    // the list»*): the band is the last rows of the box the app gave the list, and the rows above it are the page. It
    // used to sit **under the last row** (0.174.2), which left the leftover paper between the rows and the dots: the
    // paginator is the end of the list and the end of a list is its edge (docs/30, docs/90).
    const int32_t band_y = target.y + height - footer;
    // **The line closes the page when the rows are the list's own** (0.176.0): a list of data paints its rows here and the
    // last of them has no separator —the separator belongs to the row above the next one, and there is none—, so the foot
    // draws it at the top of its band. A list of **entries** (`count` 0: the rows are controls of the app) brings its own
    // separators with every entry, the last of the page included, and a rule here would be a second line one pixel under
    // the first (docs/30, docs/92).
    if (count > 0) {
      put_rect(*target.canvas, target.x, band_y, width, 1, dim);
      mark_box(*target.canvas, target.x, band_y, width, 1, mode);
    }
    // **And the pages are the paginator of the system** (0.174.2): the balls of the paper project threaded on a rod, the
    // page that is read bigger, the marks that close a window too long and the number of the page when the band is too
    // narrow to draw any of it. It used to be four private dots of four pixels —the same idea drawn twice, and the list's
    // copy was the small one— and now `ui.dots` and the foot of a list are one drawing (docs/30, docs/92).
    // **The band of the foot is the design's room for the ball** (0.176.0): the rule and the air of the design go first
    // and the strip keeps its twenty-five, so the paginator of a list and a `ui.dots` come out the same size —a band of
    // twenty-four gave a ball of twenty, and the same control at three sizes is three controls (docs/30, docs/92).
    if (!paint_dots(*target.canvas, target.x, band_y + kFootRule, width, kDotBig, pages, page, text, background, mode)) {
      const font::Face& face = face_of(list.face);
      const int32_t line_h =
          static_cast<int32_t>((face.height != 0) ? face.height : font::kGlyphHeight) * scale;
      char shown[24];
      snprintf(shown, sizeof(shown), "%u / %u", static_cast<unsigned>(page), static_cast<unsigned>(pages));
      const uint16_t taken = font::width(face, shown, scale);
      draw_text(*target.canvas, face, target.x + (width - static_cast<int32_t>(taken)) / 2,
                band_y + (footer - line_h) / 2, shown, scale, text, mode);
    }
  }
  // **The focus is the frame of the list**, and it is drawn last so the rows do not paint over it: a list that
  // has the focus is the one the arrows of the dial turn (docs/90).
  // **And a list of entries has no frame** (0.167.1): its rows are controls the app built, each with its own paper and
  // its own ring, so a border around the whole column is a box the app never asked for and the owner did not want —
  // *«do not put an edge on the list of libraries of About»*—. A list that draws its rows itself keeps it, because there the
  // frame is the only thing that says where the list is (docs/30, docs/90).
  if (focused && count > 0 && width > 8 && height > 8) {
    put_rect(*target.canvas, target.x, target.y, width, 2, text);
    put_rect(*target.canvas, target.x, target.y + height - 2, width, 2, text);
    put_rect(*target.canvas, target.x, target.y, 2, height, text);
    put_rect(*target.canvas, target.x + width - 2, target.y, 2, height, text);
    mark_box(*target.canvas, target.x, target.y, width, height, mode);
  }
  close_draw(target);
  return true;
}

// ---- a text box: the window of the text and the caret (docs/90) ----

namespace {

// **The air between the text and the button** (0.184.0): six pixels, which is the air the frame already puts between the ink and the
// border, so a line of text and the cross are two things with room in between (docs/30, docs/90).
const int32_t kClearGap = 6;

// **The box of the button that empties the box** (0.184.0): a square as tall as a line of the face, inside the frame and its air,
// at the right end of the box. **One function for the paint and for the finger**, because two copies of this arithmetic are a
// button a person sees in one place and presses in another (docs/30, docs/90).
struct ClearSquare {
  int32_t x = 0;
  int32_t y = 0;
  int32_t side = 0;
};

ClearSquare clear_square_of(const Canvas& box, uint8_t scale) {
  ClearSquare square;
  if (scale == 0) scale = 1;
  const font::Face& face = face_of(box.face);
  const int32_t width = box.width;
  const int32_t height = box.height;
  const int32_t thickness = (width > 24 && height > 16) ? 2 : 1;
  const int32_t pad = thickness + 6;
  const int32_t line_h =
      static_cast<int32_t>((face.height != 0) ? face.height : font::kGlyphHeight) * scale;
  int32_t side = line_h;
  const int32_t most = height - 2 * thickness - 4;
  if (side > most) side = most;
  // **A box with no room keeps no button**: a cross of six pixels is a smudge and a box left with no room for its words is a
  // box nobody can read, so the button is not drawn and the text keeps the whole inside (docs/30, docs/90).
  if (side < 10) return square;
  square.side = side;
  square.x = width - pad - side;
  square.y = (height - side) / 2;
  if (square.x < pad) return ClearSquare();
  return square;
}

}  // namespace

// **The caret is a block of the size of a letter** (0.92.0): under a letter it is that letter, and at the end of the
// text —where there is no letter to take the width from— it is an `M`, the widest of the small ones, instead of the
// three-pixel hairline the first boxes drew. A cursor a person has to look for is a cursor that is not there
// (docs/30, docs/90).
static int32_t caret_cell_width(const font::Face& face, const char* under, int32_t under_bytes, uint8_t scale) {
  int32_t width = 0;
  if (under_bytes > 0 && under != nullptr) {
    width = static_cast<int32_t>(font::width(face, under, scale));
  } else {
    width = static_cast<int32_t>(font::width(face, "M", scale));
  }
  if (width < 2) width = 2;
  return width;
}

bool textbox_draw(int16_t slot, const char* text, uint16_t cursor, bool caret, bool mask, uint8_t color,
                  uint8_t background, uint8_t border, uint8_t scale, bool clear, uint8_t clear_color) {
  if (!live(slot) || color > 15 || background > 15 || border > 15) return false;
  const Canvas& box = g_canvases[slot];
  const int32_t width = box.width;
  const int32_t height = box.height;
  if (width == 0 || height == 0) return true;
  if (scale == 0) scale = 1;
  if (scale > 16) scale = 16;
  const DrawTarget target = open_draw(slot);
  if (target.canvas == nullptr) return false;
  const font::Face& face = face_of(box.face);
  // The frame is the one of a chip, the same as a slider: it is a place a person types into and not a button.
  int32_t radius = 8;
  const int32_t most = ((width < height) ? width : height) / 3;
  if (radius > most) radius = most;
  const int32_t thickness = (width > 24 && height > 16) ? 2 : 1;
  // **The button that empties the box, and the text that does not step on it** (0.184.0): the square is as tall as a line of the face and it
  // takes its room from the **inside of the frame**, so the window of the text —the window and the tail both— stops where the
  // cross begins. A text that ran under the button would be a text a person cannot read and a button drawn over a letter
  // (docs/30, docs/90).
  const ClearSquare square = clear_square_of(box, scale);
  const bool with_button = clear && square.side > 0;
  // **The frame where the cross goes is the one that cleans** (0.184.0): a box hides its button while it is written into, and hiding ink
  // on this panel is **erasing** it —`du` paints and does not clean, which the emulator showed as the cross left at five
  // sixteenths: a command a person sees and cannot press—. The pass that cleans is `gc16`, so it is asked once, on the frame
  // where the cross goes away, and the box is quick again from the next one. The flag is the canvas's because it is that
  // box's ink, and it is written here so the paint after it knows whether there is a cross on the glass (docs/30, docs/50).
  hal::UpdateMode mode = hal::UpdateMode::kDu;
  if (!with_button && g_canvases[slot].cross_on_the_glass) mode = hal::UpdateMode::kGc16;
  g_canvases[slot].cross_on_the_glass = with_button;
  draw_round_fill(*target.canvas, target.x, target.y, width, height, radius, border, mode);
  draw_round_fill(*target.canvas, target.x + thickness, target.y + thickness, width - 2 * thickness,
                  height - 2 * thickness, radius - thickness, background, mode);
  const int32_t pad = thickness + 6;
  const int32_t inner_x = target.x + pad;
  const int32_t inner_w = width - 2 * pad - (with_button ? (square.side + kClearGap) : 0);
  const int32_t line_h =
      static_cast<int32_t>((face.height != 0) ? face.height : font::kGlyphHeight) * scale;
  const int32_t top = target.y + (height - line_h) / 2;
  if (with_button) {
    // **The cross of the button** (0.184.0): two diagonals of the middle two thirds of the square, with a stroke of two or three
    // pixels —a line of one pixel is a line an e-ink panel eats— and in the ink of the words, because it is a command of the
    // control and not a picture (docs/30, docs/90). The square has no frame: it is a button of this system, which is a word
    // or a mark and no box around it.
    const int32_t inset = square.side / 6;
    const int32_t from = square.x + inset;
    const int32_t to = square.x + square.side - 1 - inset;
    const int32_t top_y = square.y + inset;
    const int32_t bottom_y = square.y + square.side - 1 - inset;
    const int32_t stroke = (square.side >= 24) ? 3 : 2;
    for (int32_t i = 0; i < stroke; ++i) {
      const int32_t shift = i - stroke / 2;
      const int32_t left = target.x + from + shift;
      const int32_t right = target.x + to + shift;
      // **The two crossed diagonals**: the first one goes down to the right and the second one down to the left, and the two
      // together are the cross of a command —the first version of this drew the same diagonal twice, which is a slash and not a
      // cross— (docs/30, docs/90).
      draw_line(*target.canvas, left, target.y + top_y, right, target.y + bottom_y, clear_color, mode);
      draw_line(*target.canvas, right, target.y + top_y, left, target.y + bottom_y, clear_color, mode);
    }
  }
  close_draw(target);
  if (inner_w <= 0) return true;
  // **A box with no text is an empty box, and the block has to be painted in it** (0.179.66): the draw stopped when the text was
  // `nullptr` —a field whose text the app never wrote, which is every box on its first frame— and with it went the block of
  // the caret: the frame and the paper were there, no letter and **no cursor**, and the caret of a box being typed into was
  // invisible until the first key put a byte in it. An empty text is a text at offset zero, and the block sits on the first
  // cell of the line where a person expects it (docs/30, docs/90).
  if (text == nullptr) text = "";
  const int32_t length = static_cast<int32_t>(strlen(text));
  int32_t at = cursor;
  if (at < 0) at = 0;
  if (at > length) at = length;
  // **A masked box is the same box with dots**: the dots are the letters in their place, so the caret lands where
  // it would with the letters and the width of what is typed does not leak (docs/30).
  static char shown[512];
  const int32_t shown_length = (length < static_cast<int32_t>(sizeof(shown)) - 1)
                                   ? length
                                   : static_cast<int32_t>(sizeof(shown)) - 1;
  for (int32_t i = 0; i < shown_length; ++i) shown[i] = mask ? '.' : text[i];
  shown[shown_length] = '\0';
  // **The width of the caret is the width of the letter under it**, and at the end of the text it is a letter's
  // block: a block that does not fit the letter it sits on is a block that hides the letter after it, and a hairline
  // is a block nobody sees (0.92.0, docs/90).
  char under[8] = {0};
  int32_t under_bytes = 0;
  if (at < shown_length) {
    under_bytes = 1;
    // A UTF-8 sequence is walked whole: half of a letter is a letter that is not there.
    while (at + under_bytes < shown_length && (shown[at + under_bytes] & 0xC0) == 0x80 &&
           under_bytes < 3) {
      ++under_bytes;
    }
    for (int32_t i = 0; i < under_bytes; ++i) under[i] = shown[at + i];
    under[under_bytes] = '\0';
  }
  int32_t caret_w = caret_cell_width(face, under, under_bytes, scale);
  // **The window**: the text is drawn from a byte that keeps the caret on the glass. The search drops one letter
  // at a time from the front, which is what a person sees: the beginning of a long line goes away as the end is
  // typed, and the caret is always where the next letter goes (docs/90).
  const DrawTarget window = open_draw(slot);
  if (window.canvas == nullptr) return true;
  static char head[512];
  int32_t from = 0;
  for (;;) {
    const int32_t taken = (at > from) ? at - from : 0;
    if (taken >= static_cast<int32_t>(sizeof(head))) break;
    memcpy(head, shown + from, static_cast<size_t>(taken));
    head[taken] = '\0';
    const int32_t before = static_cast<int32_t>(font::width(face, head, scale));
    if (before + caret_w <= inner_w || from >= at) break;
    // The next letter of the front goes, and never half of one.
    ++from;
    while (from < at && (shown[from] & 0xC0) == 0x80) ++from;
  }
  const int32_t taken = (at > from) ? at - from : 0;
  memcpy(head, shown + from, static_cast<size_t>((taken < static_cast<int32_t>(sizeof(head)))
                                                    ? taken
                                                    : static_cast<int32_t>(sizeof(head)) - 1));
  head[(taken < static_cast<int32_t>(sizeof(head))) ? taken : static_cast<int32_t>(sizeof(head)) - 1] = '\0';
  const int32_t before = static_cast<int32_t>(font::width(face, head, scale));
  // **The window is at its end when the next letter takes the front away** (27/12/2026, the owner: *«el text va fent
  // scroll cap a l'esquerra (bieeen!) però no ho fa amb tota la caixa de text, només amb les últimes lletres i queda
  // raro»*): from here on a key moves the whole line, so the system marks the whole box and not the cells around the
  // caret —a line that slides under a damage of forty pixels leaves its letters behind— (docs/30, docs/90).
  // It is the canvas that painted the line —the control itself, or the page it draws on when it has no buffer of its
  // own, which is what `painting_holder` answers when the key asks— (docs/30, docs/90).
  window.canvas->window_full = (from > 0) || (before + 2 * caret_w > inner_w);
  // What is on the glass is the window and the caret: the tail is cut at the frame by the same width budget, or a
  // long text would run under the border of the box (docs/90).
  //
  // **The tail starts empty** (0.84.1): it is a buffer kept between paints —a control draws on the stack of the turn,
  // and half a kilobyte of text in it is half a kilobyte the board does not always have— and it was never emptied, so
  // every paint **appended** the text it was given to the text of the one before: `run typing` with five keys showed
  // "h", then "hhe", then "hhehel", and a box that looked like a ghost of every word typed so far (found on the emulator,
  // 4/11, docs/90).
  //
  // **And what comes after the caret** (0.87.0): the rest of the text from the caret on, measured against what is
  // left of the window. It used to be copied **from the start of the window** and the head was never drawn at all, so
  // a box whose text is wider than the window showed its first letters cut in half with the caret alone at the right
  // —`/data/editor/note.txt` came out as `/data/editor/not` with the caret at the end—; a box with little text never
  // showed it, because then the rest was the whole text (found in the graphical editor, 4/11).
  static char rest[512];
  rest[0] = '\0';
  // **The cell of the cursor is always reserved, with the block on or off** (0.179.48): the tail was placed `caret_w` to the right
  // only in the phase with the block, so the letter after the cursor **moved** every six hundred milliseconds and, in the
  // phase without it, was drawn **on top of** the letter under the cursor (`under` and `rest` at the same x) —a box whose
  // text jumped while a person typed over it, and the letter the block exists to show was the one the tail covered—. The
  // cell is the letter's whether the block is drawn or not, so the two phases of the blink are the same page with one
  // rectangle turned over, which is what the case of the caret measures (found by that case, docs/30, docs/90).
  const int32_t after_caret = caret_w;
  const int32_t room = inner_w - before - after_caret;
  const int32_t tail_from = at + under_bytes;
  int32_t fit = 0;
  if (room > 0) {
    // How many bytes of the rest fit: measured a letter at a time, and a letter that does not fit stops the line.
    //
    // **The width of the run is carried and not measured again** (0.88.13): the loop asked `font::width` for the whole
    // accumulated tail after every letter it added —O(n²) in the letters the window shows— and `strlen` for the same
    // buffer. `pen` is how far the pen has moved (a face of bits moves a cell and its gap for every byte it draws, a
    // face of outlines the advance of the glyph) and what the run is worth without the separation after its last
    // letter is `pen` minus that gap, which is exactly the width the whole string would answer. It is the same
    // accumulation `advance_of` does for a row of a box of several lines (docs/90, docs/75).
    const int32_t gap = (face.outline != nullptr) ? 0 : static_cast<int32_t>(face.gap) * scale;
    int32_t pen = 0;
    char probe[8];
    while (tail_from + fit < shown_length) {
      int32_t step = 1;
      while (tail_from + fit + step < shown_length && (shown[tail_from + fit + step] & 0xC0) == 0x80 && step < 3) ++step;
      memcpy(probe, shown + tail_from + fit, static_cast<size_t>(step));
      probe[step] = '\0';
      const int32_t one = static_cast<int32_t>(font::width(face, probe, scale));
      const int32_t run = (pen > 0) ? pen - gap : 0;
      if (run + one > room) break;
      // **`rest` holds `fit` bytes and no others**, so its length is a number the loop already has (docs/90).
      if (static_cast<size_t>(fit) + static_cast<size_t>(step) + 1 >= sizeof(rest)) break;
      memcpy(rest + fit, probe, static_cast<size_t>(step));
      rest[fit + step] = '\0';
      pen += one + gap;
      fit += step;
    }
  }
  // **The head and the rest, each in its own place**: what is before the caret from the left edge, and what is after
  // it right behind the caret, or the two would be drawn on top of each other (docs/90).
  if (head[0] != '\0') {
    draw_text(*window.canvas, face, inner_x, top, head, scale, color, mode);
  }
  // **The letter under the cursor is painted with the text and the block is its cell turned over** (0.179.37): the caret was a
  // rectangle of the colour with the letter under it painted again in paper —two draws a blink and a letter shaped
  // twice— and **half of every blink was a box with a hole in it**, because the head stops at the cursor and the rest
  // starts after it, so the block was the only thing that ever drew that letter. It is the primitive this system already
  // turns its selected cells over with (`draw_invert`): every level of the cell swapped for its opposite, which on a box
  // of two tones is ink and paper and on a box of greys keeps the shape of the letter a person types over (docs/30,
  // docs/90).
  if (under_bytes > 0) {
    draw_text(*window.canvas, face, inner_x + before, top, under, scale, color, mode);
  }
  // **And what comes after the cursor, BEFORE the block** (0.179.43): the rest of the text is drawn here and not after the
  // turn-over, because a letter painted over the block is a column of the block that is not turned over —the caret's own
  // case measured it: a pixel of the cell that was ink with the block on and ink with it off, and a turn-over that the tail
  // of the line can undo is not the promise `draw_invert` makes—. The block goes **last**, over the letters it is between,
  // so nothing of the line can be written on top of it (docs/30, docs/90).
  if (rest[0] != '\0') {
    draw_text(*window.canvas, face, inner_x + before + after_caret, top, rest, scale, color, mode);
  }
  // **The box of the block is kept from the draw that put it down** (0.168.2): the block blinks, and half of the blinks
  // draw the box without it —the off phase—, so forgetting where it was would leave the system painting the whole control
  // on every second blink. It is the same place, and `invalidate` of the whole control is what forgets it (docs/30).
  if (caret) {
    int32_t caret_x = inner_x + before;
    // **The block is the cell and one column of air** (0.179.43): the advance that `font::width` answers is the cell of the
    // letter and the last column of a glyph of an outline face can land **one pixel past it** —measured by the caret's own
    // case: the column of the `b` at 26 of the box was ink with the block on and ink with it off, and that is one pixel
    // `draw_invert` cannot promise, because a rectangle narrower than the letter leaves the edge of the letter as it was—.
    // The extra column is inside the advance of the letter that comes after, so it is the caret's to turn over.
    int32_t cell = caret_w + 1;
    if (caret_x + cell > inner_x + inner_w) cell = inner_x + inner_w - caret_x;
    if (cell > 0) {
      // **The box of the block is what a blink of the system repaints** (0.168.2): one letter, and not the box of the
      // whole text, which is what the system used to mark for a caret that turns twice a second (docs/30, docs/90).
      window.canvas->caret_box = true;
      window.canvas->caret_x = caret_x;
      window.canvas->caret_y = top;
      window.canvas->caret_w = cell;
      window.canvas->caret_h = line_h;
      draw_invert(*window.canvas, static_cast<uint16_t>(caret_x), static_cast<uint16_t>(top),
                  static_cast<uint16_t>(cell), static_cast<uint16_t>(line_h), mode);
    }
  }
  close_draw(window);
  return true;
}

uint16_t textbox_inside(int16_t slot, uint8_t scale) {
  if (!live(slot)) return 0;
  const Canvas& box = g_canvases[slot];
  if (scale == 0) scale = 1;
  const int32_t thickness = (box.width > 24 && box.height > 16) ? 2 : 1;
  const int32_t inside = static_cast<int32_t>(box.width) - 2 * (thickness + 6);
  return static_cast<uint16_t>((inside > 0) ? inside : 0);
}

// **The box of the button that empties the box** (0.184.0), in the control's own pixels, for the finger: it is the same square the
// paint put the cross in (`clear_square_of`), and asking it here instead of measuring it again is what keeps a button that a
// person sees and a button that a person presses the same button (docs/30, docs/90).
bool textbox_clear_box(int16_t slot, uint8_t scale, uint16_t& x, uint16_t& y, uint16_t& w, uint16_t& h) {
  if (!live(slot)) return false;
  if (scale == 0) scale = 1;
  if (scale > 16) scale = 16;
  const ClearSquare square = clear_square_of(g_canvases[slot], scale);
  if (square.side <= 0) return false;
  x = static_cast<uint16_t>(square.x);
  y = static_cast<uint16_t>(square.y);
  w = static_cast<uint16_t>(square.side);
  h = static_cast<uint16_t>(square.side);
  return true;
}

// ---- a box of several lines: the same box, with room to fall (docs/30, docs/90) ----

namespace {

// **How far the pen moves after a letter**: a face of bits moves the same for every one of them —its cell and the gap—
// and a face of outlines has its own advance per glyph, which is the width of two of them minus the width of one
// (docs/90).
int32_t advance_of(const font::Face& face, uint8_t c, uint8_t scale) {
  if (face.outline == nullptr) {
    return static_cast<int32_t>(face.width + face.gap) * scale;
  }
  const char twice[3] = {static_cast<char>(c), static_cast<char>(c), '\0'};
  const char once[2] = {static_cast<char>(c), '\0'};
  return static_cast<int32_t>(font::width(face, twice, scale)) -
         static_cast<int32_t>(font::width(face, once, scale));
}

// **Where a row ends**: at a '\n' —which is the end of the row, and the next row starts after it— and, when the app asked
// for wrapping, at the last space that fits the inside of the box. `taken` is how many bytes of the text the row
// consumes with the break, and `caret_x` is where the caret lands when the cursor is `at_cursor` bytes into this row —
// `caret_here` says whether it is this row's caret at all— (docs/90).
int32_t row_span(const font::Face& face, const char* at, int32_t room, uint8_t scale, bool wrap, int32_t at_cursor,
                 int32_t& taken, int32_t& caret_x, bool& caret_here) {
  taken = 0;
  caret_x = 0;
  caret_here = false;
  int32_t used = 0;
  int32_t last_space = -1;
  int32_t w = 0;
  while (at[used] != '\0' && at[used] != '\n') {
    const int32_t step = advance_of(face, static_cast<uint8_t>(at[used]), scale);
    if (wrap && at[used] == ' ' && w + step <= room) last_space = used;
    // **A row is never empty**: a letter wider than the box is drawn and cut at the border, because a box narrower than
    // a letter that painted nothing at all would be a box nobody can type into (docs/90).
    // **The width only ends a row when the app asked for wrapping**: with it off a row is a line, and a line longer than the
    // box is cut at its border by the paint and not broken by the arithmetic of the window (docs/90).
    if (wrap && used > 0 && w + step > room) {
      if (last_space > 0) {
        used = last_space;
        w = 0;
        for (int32_t i = 0; i < used; ++i) w += advance_of(face, static_cast<uint8_t>(at[i]), scale);
      }
      break;
    }
    w += step;
    ++used;
    if (used == at_cursor) {
      caret_x = w;
      caret_here = true;
    }
  }
  // **The two ends of a row, and neither of them is "anywhere inside it"** (0.84.1): the letters of a row are counted
  // from one, so the loop above sees the cursor of every position but the first, and the fallback that closes the row
  // said `<= used` —which put the cursor of the first letter at the end of the row, and a box with the caret at the
  // start drew its block after the whole first line—. The start is zero and the end is the width of the row; anything
  // else was already counted by the loop (docs/90).
  if (!caret_here && at_cursor == 0) {
    caret_x = 0;
    caret_here = true;
  } else if (!caret_here && at_cursor == used) {
    // The cursor is at the end of the row, which is where it is when it is about to type the letter that did not fit.
    caret_x = w;
    caret_here = true;
  }
  // **The space a wrapped row breaks on is the break itself** and is not drawn, so the next row starts after it (docs/90).
  const bool ends = (at[used] == '\n') || (wrap && at[used] == ' ');
  taken = used + (ends ? 1 : 0);
  return used;
}

// **The rows of a text in a box, packed one after the other** (0.200.67): each one closed by a NUL, which is what a caller
// that draws them needs —the width of a row is measured on the row and not on the whole text—. The break is `row_span`'s,
// so a name breaks where a paragraph of a text box breaks; `max_lines` is a ceiling with **zero for the whole text**, and
// `dots` makes the last row say with three dots that the text goes on under it (docs/30, docs/90).
int32_t wrap_rows(const font::Face& face, const char* text, int32_t room, uint8_t scale, int32_t max_lines,
                  char* out, size_t cap, bool dots) {
  if (text == nullptr || out == nullptr || cap < 2 || room <= 0 || scale == 0) return 0;
  static const char kDots[] = "...";
  int32_t lines = 0;
  size_t written = 0;
  const char* at = text;
  while (at[0] != '\0' && (max_lines <= 0 || lines < max_lines)) {
    int32_t taken = 0;
    int32_t caret_x = 0;
    bool caret_here = false;
    const int32_t used = row_span(face, at, room, scale, true, -1, taken, caret_x, caret_here);
    if (used <= 0) break;
    if (written + static_cast<size_t>(used) + 1 > cap) break;
    memcpy(out + written, at, static_cast<size_t>(used));
    written += static_cast<size_t>(used);
    out[written++] = '\0';
    ++lines;
    const bool more = (at[taken] != '\0');
    at += taken;
    while (at[0] == ' ') ++at;
    if (!more) break;
    if (max_lines > 0 && lines >= max_lines) {
      // **The last row the ceiling allows and the text goes on**: it ends with the three dots, and it is shortened until
      // they fit, which is the rule `label_text` follows for one line —a name that was cut says so— (docs/30).
      if (dots && written + sizeof(kDots) - 1 <= cap) {
        char* row = out + written - 1 - static_cast<size_t>(used);
        int32_t keep = used;
        for (;;) {
          memcpy(row + keep, kDots, sizeof(kDots));
          if (keep == 0 || static_cast<int32_t>(font::width(face, row, scale)) <= room) break;
          --keep;
        }
      }
      break;
    }
  }
  return lines;
}

// **The bytes of a row that fit the inside of the box**, measured a letter at a time: with the wrapping off a row is the
// whole line and a line longer than the box is cut at its border and not under it (docs/90).
int32_t row_fit(const font::Face& face, const char* at, int32_t span, int32_t room, uint8_t scale, char* out,
                size_t cap) {
  int32_t w = 0;
  int32_t used = 0;
  while (used < span && static_cast<size_t>(used) + 2 < cap) {
    const int32_t step = advance_of(face, static_cast<uint8_t>(at[used]), scale);
    if (used > 0 && w + step > room) break;
    w += step;
    out[used] = at[used];
    ++used;
  }
  out[used] = '\0';
  return used;
}

// **The box of several lines, measured once**: the frame, the air, the rows that fit, the window and the bar that says
// where in the text the window is. The paint, the finger and the swipe ask this, or the caret of one and the bar of
// the other disagree (docs/90).
struct MultilineLayout {
  int32_t thickness;
  int32_t pad;
  int32_t room;
  int32_t line_h;
  int32_t fit;
  int32_t total;
  int32_t first;
  int32_t cursor_row;
  int32_t caret_x;
  // **The scroll bar** (0.88.0): it is not there when the text fits in the box —a bar that is always full says
  // nothing— and, when it is, it takes room from the text on the right side. `bar_w` at zero is that there is none
  // (docs/90).
  int32_t bar_w;
  int32_t bar_x;
  int32_t bar_top;
  int32_t bar_h;
  int32_t thumb_y;
  int32_t thumb_h;
};

// Every row of the text, counted with the room the window gives it: **one walk and the same `row_span` the paint
// uses**, so the row the bar says is the row the letters are on (docs/90).
void multiline_measure(const font::Face& face, const char* at, int32_t room, uint8_t scale, bool wrap,
                       int32_t at_byte, MultilineLayout& out) {
  int32_t row = 0;
  int32_t offset = 0;
  do {
    int32_t taken = 0;
    int32_t caret_x = 0;
    bool here = false;
    const int32_t span = row_span(face, at, room, scale, wrap, at_byte - offset, taken, caret_x, here);
    if (here) {
      out.cursor_row = row;
      out.caret_x = caret_x;
    }
    ++row;
    (void)span;
    at += taken;
    offset += taken;
    // **A text that ends in a break has a row after it** (0.108.0): the last byte of the text being a `\n` means the
    // cursor can be at the start of a row that has no letters, which is the state of a document right after the enter
    // that ended its last line. Without that row the caret of the end of such a text belonged to no row of the walk and
    // was drawn in the first one, over the words of the document —the text grew and the block stayed at the top, which
    // is what the owner saw with the board in his hand (docs/90, docs/92).
    if (taken == 0) break;
  } while (at[0] != '\0' || (offset > 0 && at[-1] == '\n'));
  out.total = row;
}

MultilineLayout multiline_layout(const Canvas& box, const char* text, uint16_t cursor, bool wrap, uint8_t scale,
                                 int16_t top) {
  MultilineLayout out = {};
  const font::Face& face = face_of(box.face);
  out.thickness = (box.width > 24 && box.height > 16) ? 2 : 1;
  out.pad = out.thickness + 6;
  const int32_t full = static_cast<int32_t>(box.width) - 2 * out.pad;
  out.room = full;
  out.line_h = static_cast<int32_t>((face.height != 0) ? face.height : font::kGlyphHeight) * scale;
  if (out.line_h <= 0) out.line_h = 1;
  out.fit = (static_cast<int32_t>(box.height) - 2 * out.pad) / out.line_h;
  if (out.fit < 1) out.fit = 1;
  if (out.fit > 255) out.fit = 255;
  const char* at = (text != nullptr) ? text : "";
  const int32_t length = static_cast<int32_t>(strlen(at));
  const int32_t at_byte = (cursor > length) ? length : static_cast<int32_t>(cursor);
  multiline_measure(face, at, out.room, scale, wrap, at_byte, out);
  // **A bar that eats the text is not a bar**: when the text does not fit, the right side is its and the measurement is
  // made a second time —the window is narrower, and the text that fits makes more rows, not fewer— (docs/90).
  const int32_t bar_w = (scale > 1) ? 8 : 5;
  const int32_t gap = (scale > 1) ? 6 : 4;
  if (out.total > out.fit && full - bar_w - gap > 8) {
    out.bar_w = bar_w;
    out.room = full - bar_w - gap;
    multiline_measure(face, at, out.room, scale, wrap, at_byte, out);
    out.bar_x = static_cast<int32_t>(box.width) - out.pad - bar_w;
    out.bar_top = out.pad;
    out.bar_h = out.fit * out.line_h;
    // **The thumb is as long as the part of the text that is seen**, and it walks the rest of the track: two tones
    // and an arithmetic the finger understands without counting pixels (docs/90).
    int32_t thumb = (out.total > 0) ? (out.bar_h * out.fit) / out.total : out.bar_h;
    if (thumb < out.line_h) thumb = out.line_h;
    if (thumb > out.bar_h) thumb = out.bar_h;
    out.thumb_h = thumb;
  }
  // **The window follows the cursor unless the app said where it is**: the caret is always on the glass, and when the
  // text is shorter than the box the window is the first row, so the lines a person wrote stay at the top where they
  // left them. **A `top` of the app rules over the cursor** (0.88.0), which is what keeps a bar moved by the finger from
  // going back to the cursor on the next paint (docs/30, docs/90).
  if (top >= 0) {
    out.first = top;
  } else if (out.cursor_row >= out.fit) {
    out.first = out.cursor_row - out.fit + 1;
  }
  if (out.first > out.total - out.fit) out.first = out.total - out.fit;
  if (out.first < 0) out.first = 0;
  if (out.bar_w > 0) {
    const int32_t span = out.bar_h - out.thumb_h;
    const int32_t most = out.total - out.fit;
    out.thumb_y = out.bar_top + ((most > 0) ? (span * out.first) / most : 0);
  }
  return out;
}

}  // namespace

bool textbox_multiline_draw(int16_t slot, const char* text, uint16_t cursor, bool caret, bool wrap, uint8_t color,
                            uint8_t background, uint8_t border, uint8_t scale, int16_t top) {
  if (!live(slot) || color > 15 || background > 15 || border > 15) return false;
  const Canvas& box = g_canvases[slot];
  const int32_t width = box.width;
  const int32_t height = box.height;
  if (width == 0 || height == 0) return true;
  if (scale == 0) scale = 1;
  if (scale > 16) scale = 16;
  const DrawTarget target = open_draw(slot);
  if (target.canvas == nullptr) return false;
  const hal::UpdateMode mode = hal::UpdateMode::kDu;
  const font::Face& face = face_of(box.face);
  const MultilineLayout layout = multiline_layout(box, text, cursor, wrap, scale, top);
  // The frame is the one of a text box and of a chip: it is a place a person types into and not a button (docs/90).
  int32_t radius = 8;
  const int32_t most = ((width < height) ? width : height) / 3;
  if (radius > most) radius = most;
  draw_round_fill(*target.canvas, target.x, target.y, width, height, radius, border, mode);
  draw_round_fill(*target.canvas, target.x + layout.thickness, target.y + layout.thickness,
                  width - 2 * layout.thickness, height - 2 * layout.thickness, radius - layout.thickness, background,
                  mode);
  if (layout.room <= 0) {
    close_draw(target);
    return true;
  }
  const char* at = (text != nullptr) ? text : "";
  const int32_t length = static_cast<int32_t>(strlen(at));
  int32_t row = 0;
  int32_t offset = 0;
  // Walk to the first row of the window with the same arithmetic that drew them in the layout: a second rule here is a
  // window that starts somewhere else (docs/90).
  while (row < layout.first && at[0] != '\0') {
    int32_t taken = 0;
    int32_t caret_x = 0;
    bool here = false;
    const int32_t span = row_span(face, at, layout.room, scale, wrap, -1, taken, caret_x, here);
    (void)span;
    at += taken;
    offset += taken;
    ++row;
  }
  static char shown[512];
  int32_t y = target.y + layout.pad;
  for (int32_t which = layout.first; which < layout.total && which < layout.first + layout.fit; ++which) {
    int32_t taken = 0;
    int32_t caret_x = 0;
    bool here = false;
    const int32_t span = row_span(face, at, layout.room, scale, wrap, -1, taken, caret_x, here);
    if (span > 0) {
      row_fit(face, at, span, layout.room, scale, shown, sizeof(shown));
      draw_text(*target.canvas, face, target.x + layout.pad, y, shown, scale, color, mode);
    }
    // **And the cursor here is the same block turned over** (0.179.37): the row is drawn whole —the letter under the cursor with
    // it— and the block is its cell turned over (`draw_invert`), so nothing is shaped twice and the shape of a letter in
    // a grey is kept (docs/30, docs/90).
    if (caret && which == layout.cursor_row) {
      char under[8] = {0};
      int32_t under_bytes = 0;
      const int32_t at_cursor = static_cast<int32_t>(cursor) - offset;
      if (at_cursor >= 0 && static_cast<int32_t>(cursor) < length && at_cursor < span) {
        under_bytes = 1;
        while (static_cast<int32_t>(cursor) + under_bytes < length && (at[at_cursor + under_bytes] & 0xC0) == 0x80 &&
               under_bytes < 3) {
          ++under_bytes;
        }
        for (int32_t i = 0; i < under_bytes; ++i) under[i] = at[at_cursor + i];
        under[under_bytes] = '\0';
      }
      int32_t caret_w = caret_cell_width(face, under, under_bytes, scale);
      // **And the column of air the ink may need** (0.179.43): the same rule the box of one line follows —the
      // advance is the cell and a glyph may put its last column one pixel past it—, and without it the rectangle of the
      // turn-over is narrower than the letter it is over (docs/30, docs/90).
      ++caret_w;
      int32_t caret_at = target.x + layout.pad + layout.caret_x;
      if (caret_at + caret_w > target.x + layout.pad + layout.room) {
        caret_w = target.x + layout.pad + layout.room - caret_at;
      }
      if (caret_w > 0) {
        // **The block of this row is the box a blink repaints** (0.168.2), in the pixels of the canvas that holds it.
        target.canvas->caret_box = true;
        target.canvas->caret_x = caret_at;
        target.canvas->caret_y = y;
        target.canvas->caret_w = caret_w;
        target.canvas->caret_h = layout.line_h;
        draw_invert(*target.canvas, static_cast<uint16_t>(caret_at), static_cast<uint16_t>(y),
                    static_cast<uint16_t>(caret_w), static_cast<uint16_t>(layout.line_h), mode);
      }
    }
    at += taken;
    offset += taken;
    y += layout.line_h;
  }
  // **The scroll bar is a frame with a thumb inside**, on the right side of the box and only when the text does not
  // fit: the track is the line and the thumb is the ink, and the part of the text that is seen is the length of the
  // thumb — two tones and no grey, which is what this glass can say about where a person is inside the file
  // (docs/90).
  if (layout.bar_w > 0 && layout.bar_h > 0) {
    draw_frame_thick(*target.canvas, target.x + layout.bar_x, target.y + layout.bar_top, layout.bar_w, layout.bar_h, 1,
                     border, mode);
    const int32_t inner_w = layout.bar_w - 2;
    if (inner_w > 0 && layout.thumb_h > 0) {
      put_rect(*target.canvas, target.x + layout.bar_x + 1, target.y + layout.thumb_y, inner_w, layout.thumb_h, color);
      mark_box(*target.canvas, target.x + layout.bar_x + 1, target.y + layout.thumb_y, inner_w, layout.thumb_h, mode);
    }
  }
  close_draw(target);
  return true;
}

// **The box of the caret the last draw put down** (0.168.2): the block and the letter under it, in the control's own
// pixels. The system turns the block twice a second, and a blink that dirtied the whole box of the text was repainting a
// page for a letter —measured on the emulator, 8/11: fifteen paints in twelve seconds with the keyboard's target and five
// without it—. A box that drew no block answers no, and then the system marks the whole control, which is what it did
// before this existed (docs/30, docs/90).
bool textbox_caret_box(int16_t slot, uint16_t& x, uint16_t& y, uint16_t& w, uint16_t& h) {
  if (!live(slot)) return false;
  // **The block is recorded where it was drawn**, and a control without a view of its own draws into the nearest canvas that
  // has one: on the emulator, 8/11, a box of text put its caret on canvas 0, which is the page, and asking the control for a
  // box it never had is why the blink went on painting the whole control. The rectangle is read from the canvas that drew
  // it and **brought back to the pixels of the control**, which is what `invalidate_rect` takes (docs/30, docs/90).
  const int16_t holder = painting_holder(slot);
  if (holder < 0) return false;
  const Canvas& canvas = g_canvases[holder];
  if (!canvas.caret_box || canvas.caret_w <= 0 || canvas.caret_h <= 0) return false;
  int32_t offset_x = 0;
  int32_t offset_y = 0;
  for (int16_t walk = slot; walk != holder && walk >= 0; walk = g_canvases[walk].parent) {
    offset_x += g_canvases[walk].x;
    offset_y += g_canvases[walk].y;
  }
  const int32_t left = canvas.caret_x - offset_x;
  const int32_t top = canvas.caret_y - offset_y;
  if (left < 0 || top < 0) return false;
  x = static_cast<uint16_t>(left);
  y = static_cast<uint16_t>(top);
  w = static_cast<uint16_t>(canvas.caret_w);
  h = static_cast<uint16_t>(canvas.caret_h);
  return true;
}

// **Whether one more letter at the caret slides the window** (27/12/2026): the flag the last draw left, and false for a
// control that never drew —a box that owes a whole paint anyway— (docs/30, docs/90).
bool textbox_window_is_full(int16_t slot) {
  if (!live(slot)) return false;
  const int16_t holder = painting_holder(slot);
  if (holder < 0) return false;
  return g_canvases[holder].window_full;
}

uint16_t textbox_column_at(int16_t slot, const char* text, uint8_t scale, uint16_t x) {
  if (!live(slot)) return 0;
  if (scale == 0) scale = 1;
  if (scale > 16) scale = 16;
  const Canvas& box = g_canvases[slot];
  const font::Face& face = face_of(box.face);
  const int32_t thickness = (box.width > 24 && box.height > 16) ? 2 : 1;
  const char* at = (text != nullptr) ? text : "";
  const int32_t column = static_cast<int32_t>(x) - (thickness + 6);
  if (column <= 0) return 0;
  int32_t used = 0;
  int32_t pen = 0;
  while (at[used] != '\0') {
    const int32_t step = advance_of(face, static_cast<uint8_t>(at[used]), scale);
    if (pen + step / 2 > column) break;
    pen += step;
    ++used;
  }
  return static_cast<uint16_t>(used);
}

uint16_t textbox_multiline_hit(int16_t slot, const char* text, uint16_t cursor, bool wrap, uint8_t scale,
                               uint16_t x, uint16_t y, int16_t top) {
  if (!live(slot)) return 0;
  if (scale == 0) scale = 1;
  if (scale > 16) scale = 16;
  const Canvas& box = g_canvases[slot];
  const font::Face& face = face_of(box.face);
  const MultilineLayout layout = multiline_layout(box, text, cursor, wrap, scale, top);
  const char* at = (text != nullptr) ? text : "";
  const int32_t length = static_cast<int32_t>(strlen(at));
  int32_t row = layout.first + ((static_cast<int32_t>(y) - layout.pad) / layout.line_h);
  if (static_cast<int32_t>(y) < layout.pad) row = layout.first;
  if (row < 0) return 0;
  // **A finger below the last letter is the end of the text** (0.85.2): the row the finger found has no letter in it,
  // and a caret put in the middle of the last line —which is where the end of the box used to send it— is a caret that
  // is not at the height the person touched. A row that is there and empty is still a row: the caret goes to it
  // (docs/90).
  if (row >= layout.total) return static_cast<uint16_t>(length);
  // **A row and then a letter**: the y is the row of the window and the x is the letter inside it, and which letter it
  // is comes from the width of what is before it, which only the font knows (docs/90).
  int32_t offset = 0;
  for (int32_t which = 0; which < row && at[0] != '\0'; ++which) {
    int32_t taken = 0;
    int32_t caret_x = 0;
    bool here = false;
    const int32_t span = row_span(face, at, layout.room, scale, wrap, -1, taken, caret_x, here);
    (void)span;
    at += taken;
    offset += taken;
  }
  int32_t taken = 0;
  int32_t caret_x = 0;
  bool here = false;
  const int32_t span = row_span(face, at, layout.room, scale, wrap, -1, taken, caret_x, here);
  const int32_t at_x = static_cast<int32_t>(x) - layout.pad;
  int32_t used = 0;
  int32_t w = 0;
  while (used < span) {
    const int32_t step = advance_of(face, static_cast<uint8_t>(at[used]), scale);
    // The middle of the letter and not its start: a finger that lands on the second half of an `m` is after the `m`
    // (docs/90).
    if (w + step / 2 > at_x) break;
    w += step;
    ++used;
  }
  return static_cast<uint16_t>(offset + used);
}

uint8_t textbox_multiline_rows(int16_t slot, uint8_t scale) {
  if (!live(slot)) return 0;
  if (scale == 0) scale = 1;
  if (scale > 16) scale = 16;
  const Canvas& box = g_canvases[slot];
  const font::Face& face = face_of(box.face);
  const int32_t thickness = (box.width > 24 && box.height > 16) ? 2 : 1;
  const int32_t pad = thickness + 6;
  const int32_t line_h = static_cast<int32_t>((face.height != 0) ? face.height : font::kGlyphHeight) * scale;
  if (line_h <= 0) return 1;
  int32_t rows = (static_cast<int32_t>(box.height) - 2 * pad) / line_h;
  if (rows < 1) rows = 1;
  if (rows > 255) rows = 255;
  return static_cast<uint8_t>(rows);
}

// **How many rows the whole text has**, which is what an app wants to say "row 12 of 40" in its status line
// (0.88.0): the same measurement the paint makes, the bar included (docs/30, docs/90).
uint16_t textbox_multiline_total(int16_t slot, const char* text, bool wrap, uint8_t scale) {
  if (!live(slot)) return 0;
  if (scale == 0) scale = 1;
  if (scale > 16) scale = 16;
  const Canvas& box = g_canvases[slot];
  const MultilineLayout layout = multiline_layout(box, text, 0, wrap, scale, -1);
  return static_cast<uint16_t>((layout.total > 65535) ? 65535 : layout.total);
}

// **The height of one row in pixels**, which is what a finger has to travel to move the window one row: the same
// arithmetic of the paint, or the gesture and the text do not speak of the same distance (0.88.0, docs/90).
uint8_t textbox_multiline_line(int16_t slot, uint8_t scale) {
  if (!live(slot)) return 0;
  if (scale == 0) scale = 1;
  if (scale > 16) scale = 16;
  const font::Face& face = face_of(g_canvases[slot].face);
  const int32_t line_h = static_cast<int32_t>((face.height != 0) ? face.height : font::kGlyphHeight) * scale;
  if (line_h < 1) return 1;
  return static_cast<uint8_t>((line_h > 255) ? 255 : line_h);
}

// **The caret one letter back or forward in a box of one line** (0.116.0): the two keys of a board inside a field, which
// are the same as the two arrows of a slider once the box has been entered. **A letter is a code point and not a byte**,
// so a step never lands between the two bytes of an accent, and the two ends are the ends: the answer is always a
// cursor the box can draw (docs/30, docs/90).
uint16_t textbox_caret(int16_t slot, const char* text, uint16_t cursor, int16_t steps) {
  if (!live(slot) || steps == 0) return cursor;
  const char* at = (text != nullptr) ? text : "";
  const int32_t length = static_cast<int32_t>(strlen(at));
  int32_t caret = (cursor > length) ? length : static_cast<int32_t>(cursor);
  while (steps > 0 && caret < length) {
    ++caret;
    while (caret < length && (static_cast<uint8_t>(at[caret]) & 0xC0u) == 0x80u) ++caret;
    --steps;
  }
  while (steps < 0 && caret > 0) {
    --caret;
    while (caret > 0 && (static_cast<uint8_t>(at[caret]) & 0xC0u) == 0x80u) --caret;
    ++steps;
  }
  return static_cast<uint16_t>(caret);
}

// **The caret one row up or down in a box of several lines** (0.116.0): the rows are the ones the glass shows, which is
// why this is here and not in the app —with `wrap` a row and a line are not the same thing— and the column is kept as
// near as the row allows, half a letter at a time, so a caret at the end of a long row stays at the end of a short one.
// At the first and the last row the caret stays where it is (docs/30, docs/90).
uint16_t textbox_multiline_row(int16_t slot, const char* text, uint16_t cursor, bool wrap, uint8_t scale,
                               int16_t top, int16_t rows) {
  if (!live(slot) || rows == 0) return cursor;
  if (scale == 0) scale = 1;
  if (scale > 16) scale = 16;
  const Canvas& box = g_canvases[slot];
  const font::Face& face = face_of(box.face);
  const char* at = (text != nullptr) ? text : "";
  const MultilineLayout layout = multiline_layout(box, at, cursor, wrap, scale, top);
  int32_t target = layout.cursor_row + rows;
  if (target < 0) target = 0;
  if (target > layout.total - 1) target = layout.total - 1;
  if (target == layout.cursor_row) return cursor;
  // **The walk is the one of the measure and of the paint**: a second rule here would put the caret on a row nobody
  // sees, and the row the key lands on is the row a person is looking at (docs/90).
  int32_t offset = 0;
  for (int32_t row = 0; row <= target; ++row) {
    int32_t taken = 0;
    int32_t caret_x = 0;
    bool here = false;
    const int32_t span = row_span(face, at + offset, layout.room, scale, wrap, -1, taken, caret_x, here);
    if (row == target) {
      int32_t used = 0;
      int32_t width = 0;
      while (used < span) {
        const int32_t step = advance_of(face, static_cast<uint8_t>(at[offset + used]), scale);
        // Half a letter: the caret goes to the letter whose middle is nearest the column it came from.
        if (width + step / 2 > layout.caret_x) break;
        width += step;
        ++used;
      }
      return static_cast<uint16_t>(offset + used);
    }
    offset += taken;
    if (taken == 0) break;
  }
  return cursor;
}

// **Where the window is left when a finger moves it** (0.88.0): the rows the finger has travelled, added to the window
// that is seen now —the cursor's if the app has not chosen one— and turned back into a row of the bar's track. The
// result is what the app has to write in `top`, and what the system writes when the gesture is its own
// (docs/30, docs/90).
uint16_t textbox_multiline_scroll(int16_t slot, const char* text, uint16_t cursor, bool wrap, uint8_t scale,
                                  int16_t top, int16_t rows) {
  if (!live(slot)) return 0;
  if (scale == 0) scale = 1;
  if (scale > 16) scale = 16;
  const Canvas& box = g_canvases[slot];
  const MultilineLayout layout = multiline_layout(box, text, cursor, wrap, scale, top);
  int32_t first = layout.first + rows;
  if (first > layout.total - layout.fit) first = layout.total - layout.fit;
  if (first < 0) first = 0;
  if (first > 65535) first = 65535;
  return static_cast<uint16_t>(first);
}

// ---- a month: seven columns and six weeks (docs/90) ----

namespace {

// **The cells of a calendar**: seven equal columns, a row of weekday names on top and six rows of days under it. The
// arithmetic is here once and both the paint and the finger ask it (docs/90).
struct MonthCells {
  int32_t cell_w;
  int32_t row_h;
  int32_t first;  // the column the first of the month goes in: zero for the one a week begins with
  uint8_t days;
  uint8_t start;  // the weekday a week begins with, 1 Monday and 7 Sunday
};

MonthCells cells_of(const Canvas& grid, uint16_t year, uint8_t month) {
  MonthCells cells;
  cells.cell_w = static_cast<int32_t>(grid.width) / 7;
  cells.row_h = static_cast<int32_t>(grid.height) / 7;
  // **The first column is the day a week begins with, and a person chooses that day** (0.170.0): the weekday of the
  // first of the month is a fact of the sky —1 Monday to 7 Sunday— and the column it lands in is the setting turned
  // into an offset, so a week that begins on Sunday puts the first of the month in a different column without the
  // calendar itself moving (docs/30, docs/60).
  cells.start = calendar::week_start();
  const uint8_t weekday = calendar::weekday_of(year, month, 1);
  cells.first = (weekday != 0) ? static_cast<int32_t>((weekday + 7 - cells.start) % 7) + 1 : 1;
  cells.days = calendar::days_in_month(year, month);
  return cells;
}

}  // namespace

bool month_draw(int16_t slot, uint16_t year, uint8_t month, uint8_t selected, uint8_t today,
                const char* const* weekdays, uint32_t marks, uint8_t text, uint8_t dim, uint8_t background,
                uint8_t scale, bool focused) {
  if (!live(slot) || text > 15 || dim > 15 || background > 15) return false;
  const Canvas& grid = g_canvases[slot];
  const int32_t width = grid.width;
  const int32_t height = grid.height;
  if (width == 0 || height == 0) return true;
  if (scale == 0) scale = 1;
  if (scale > 16) scale = 16;
  const DrawTarget target = open_draw(slot);
  if (target.canvas == nullptr) return false;
  const hal::UpdateMode mode = hal::UpdateMode::kDu;
  const font::Face& face = face_of(grid.face);
  const MonthCells cells = cells_of(grid, year, month);
  if (cells.cell_w <= 0 || cells.row_h <= 0 || cells.days == 0) {
    close_draw(target);
    return true;
  }
  draw_fill_rect(*target.canvas, static_cast<uint16_t>(target.x), static_cast<uint16_t>(target.y),
                 static_cast<uint16_t>(width), static_cast<uint16_t>(height), background, mode);
  static char shown[8];
  const int32_t line_h =
      static_cast<int32_t>((face.height != 0) ? face.height : font::kGlyphHeight) * scale;
  // **The dot of the day that has something, and the air kept for it** (0.190.270): the number and its dot are one block that
  // is centred in the cell, and the space is discounted in every cell alike so that all the numbers fall on the same
  // line (docs/30, docs/45, docs/90).
  constexpr int32_t kMarkRadius = 4;  // nine pixels across, the weight of the eight the paper drew
  constexpr int32_t kMarkPad = 6;     // the air between the number and the dot
  const int32_t mark_room = line_h + kMarkPad + 2 * kMarkRadius;
  const bool room_for_mark = cells.row_h >= mark_room + 4;
  // **Today's ring, and why it goes inwards and not to the edge** (0.190.274): the frame of today's day was one pixel from one pixel of
  // the cell, and with cells of seventy-one pixels the frames of two neighbours are two pixels from each other: the eye reads it
  // as a **grid line** and not as "today", which is the same mistake the dot of appointments had when it was three pixels.
  // Four pixels inwards and two thick separate it from the grid and from the edge, and leave one pixel of air above the dot (the block
  // of the number and the dot ends seven pixels before the foot of the cell) (docs/30, docs/45, docs/90).
  constexpr int32_t kTodayInset = 4;
  constexpr int32_t kTodayRing = 2;
  constexpr int32_t kTodayRadius = 8;
  // **And the corners, rounded** (0.190.274, the owner: *«Take the chance and make the ring with rounded corners so it looks
  // prettier»*): eight pixels on a ring of sixty-three is a corner that reads as a curve and not as an angle, and it is
  // the same radius as the card of the system —not a number invented for this control— (docs/50, docs/90).
  // **The names of the days are the app's**: the kernel draws them and does not know what a Tuesday is called. They
  // arrive in the order of a week that begins on Monday —the seven names, Monday first— and the columns turn with the
  // setting, so the app writes one list and the glass says the week the person asked for (0.170.0, docs/30).
  if (weekdays != nullptr) {
    const uint8_t small = static_cast<uint8_t>((scale > 1) ? scale - 1 : 1);
    for (int32_t column = 0; column < 7; ++column) {
      const char* name = weekdays[(column + cells.start - 1) % 7];
      if (name == nullptr) continue;
      const int32_t taken = static_cast<int32_t>(font::width(face, name, small));
      const int32_t small_h = static_cast<int32_t>((face.height != 0) ? face.height : font::kGlyphHeight) * small;
      draw_text(*target.canvas, face,
                target.x + column * cells.cell_w + (cells.cell_w - taken) / 2,
                target.y + (cells.row_h - small_h) / 2, name, small, dim, mode);
    }
  }
  for (int32_t day = 1; day <= cells.days; ++day) {
    const int32_t position = (day - 1) + (cells.first - 1);
    const int32_t row = 1 + position / 7;
    const int32_t column = position % 7;
    // **Six weeks and not five**: a month that starts on a Sunday needs six, and a row that appears in March and
    // disappears in April moves everything under the calendar (docs/90).
    if (row > 6) break;
    const int32_t x = target.x + column * cells.cell_w;
    const int32_t y = target.y + row * cells.row_h;
    const bool chosen = static_cast<uint8_t>(day) == selected;
    const bool is_today = static_cast<uint8_t>(day) == today;
    // **The black is the keyboard cursor, and it is only there when the keys are used** (0.190.275, the owner: *«Use the black frame
    // for the keyboard focus (this T5S3 model does not have one)»*). The inverted cell was the day chosen by everybody, and on a board that
    // only has one finger that meant a black cell that **is no cursor of anything**: the finger does not walk, it chooses. The rule of the system
    // already exists and is the one of the other controls —`g_ui_ring_shown` is false until a real key arrives and it falls again with the
    // first finger (0.179.7)—, and what arrives here as `focused` already carries it applied: which means **the inverted cell is still
    // the day you are on, but only when the dial or the arrows are at hand**. On a T5 E-Paper S3 Pro, which has one button and no
    // arrow, it never shows, and what is left is the signal that does not lie: today's ring (docs/30, docs/90).
    const bool lit = chosen && focused;
    if (lit) {
      draw_fill_rect(*target.canvas, static_cast<uint16_t>(x + 1), static_cast<uint16_t>(y + 1),
                     static_cast<uint16_t>(cells.cell_w - 2), static_cast<uint16_t>(cells.row_h - 2), text,
                     mode);
    }
    // **And everything marked in a cell is of the same tone** (0.190.274): on the ink of the chosen day, the number, the dot
    // and the ring go in the colour of the paper —an ink mark on ink is a mark that is not there—, and keeping it in a single
    // place none of the three can be displaced from the others (docs/30, docs/90).
    const uint8_t tone = lit ? background : text;
    if (is_today) {
      const int32_t left = x + kTodayInset;
      const int32_t top = y + kTodayInset;
      const int32_t wide = cells.cell_w - 2 * kTodayInset;
      const int32_t tall = cells.row_h - 2 * kTodayInset;
      int32_t radius = kTodayRadius;
      if (radius > ((wide < tall ? wide : tall) / 2)) radius = (wide < tall ? wide : tall) / 2;
      if (wide > 2 * kTodayRing && tall > 2 * kTodayRing) {
        // **A rounded ring is a fill and its hole** (0.190.274): the control has no primitive for a rounded edge of two
        // pixels —`draw_round_bevel` makes one of a single pixel and split in two tones, which is the relief of a key—, and the way that does not
        // leave any pixel half done is **paint the fill in the tone of the mark and paint its inside again with the tone of the cell**,
        // which is the ink when the cell is the chosen one and the paper when not (docs/50, docs/90).
        const uint8_t cell_tone = lit ? text : background;
        draw_round_fill(*target.canvas, left, top, wide, tall, radius, tone, mode);
        draw_round_fill(*target.canvas, left + kTodayRing, top + kTodayRing, wide - 2 * kTodayRing,
                        tall - 2 * kTodayRing, (radius > kTodayRing) ? (radius - kTodayRing) : 0, cell_tone, mode);
      }
    }
    snprintf(shown, sizeof(shown), "%d", static_cast<int>(day));
    const int32_t taken = static_cast<int32_t>(font::width(face, shown, scale));
    const int32_t num_y = y + (room_for_mark ? (cells.row_h - mark_room) / 2 : (cells.row_h - line_h) / 2);
    draw_text(*target.canvas, face, x + (cells.cell_w - taken) / 2, num_y, shown, scale, tone, mode);
    // **The dot of the day that has something** (0.189.171, and since 0.190.270 a disc that can be seen): the paper marked the day with
    // a box of eight pixels under the number, and what a person reads there is a dot —this control draws it round and
    // of the same weight—, and **in the colour of the paper when the cell is the chosen one**, because an ink mark on ink is a
    // mark that is not there (docs/30, docs/45).
    // **And day zero is no day**: the cells before the first of the month have no number, and asking for the bit of
    // `day - 1` there was a shift of four thousand million places —undefined behaviour that the board's mask happened to
    // turn into bit 31, which today nobody can turn on and which the day somebody can would be a dot in the empty cell—
    // (0.189.174, docs/30, docs/90).
    if (room_for_mark && day >= 1 && day <= 31 && (marks & (1u << static_cast<uint32_t>(day - 1))) != 0) {
      draw_disc(*target.canvas, x + cells.cell_w / 2, num_y + line_h + kMarkPad + kMarkRadius, kMarkRadius, tone,
                mode);
    }
  }
  // **The calendar as a whole is the control**: its frame says where the dial is, and the cells say the rest.
  if (focused && width > 8 && height > 8) {
    put_rect(*target.canvas, target.x, target.y, width, 2, text);
    put_rect(*target.canvas, target.x, target.y + height - 2, width, 2, text);
    put_rect(*target.canvas, target.x, target.y, 2, height, text);
    put_rect(*target.canvas, target.x + width - 2, target.y, 2, height, text);
  }
  mark_box(*target.canvas, target.x, target.y, width, height, mode);
  close_draw(target);
  return true;
}

uint8_t month_hit(int16_t slot, uint16_t year, uint8_t month, uint16_t x, uint16_t y) {
  if (!live(slot)) return 0;
  const Canvas& grid = g_canvases[slot];
  const MonthCells cells = cells_of(grid, year, month);
  if (cells.cell_w <= 0 || cells.row_h <= 0 || cells.days == 0) return 0;
  const int32_t column = static_cast<int32_t>(x) / cells.cell_w;
  const int32_t row = static_cast<int32_t>(y) / cells.row_h;
  if (column < 0 || column > 6 || row < 1 || row > 6) return 0;
  const int32_t day = (row - 1) * 7 + column - (cells.first - 1) + 1;
  if (day < 1 || day > cells.days) return 0;
  return static_cast<uint8_t>(day);
}

// ---- a sparkline and a pie (docs/90) ----

bool sparkline_draw(int16_t slot, const uint16_t* samples, const uint16_t* top, uint8_t count, uint8_t color,
                    uint8_t background) {
  if (!live(slot) || color > 15 || background > 15) return false;
  const Canvas& chart = g_canvases[slot];
  const int32_t width = chart.width;
  const int32_t height = chart.height;
  if (width == 0 || height == 0) return true;
  const DrawTarget target = open_draw(slot);
  if (target.canvas == nullptr) return false;
  const hal::UpdateMode mode = hal::UpdateMode::kDu;
  draw_fill_rect(*target.canvas, static_cast<uint16_t>(target.x), static_cast<uint16_t>(target.y),
                 static_cast<uint16_t>(width), static_cast<uint16_t>(height), background, mode);
  if (samples == nullptr || count == 0) {
    close_draw(target);
    return true;
  }
  if (count > kMaxSparkSamples) count = kMaxSparkSamples;
  // **The peak of the window and not a fixed scale**: the shape reads the same with ten as with ten thousand, and
  // that is what a sparkline is asked for (docs/90).
  uint32_t peak = 0;
  for (uint8_t i = 0; i < count; ++i) {
    const uint32_t total = static_cast<uint32_t>(samples[i]) + ((top != nullptr) ? top[i] : 0);
    if (total > peak) peak = total;
  }
  if (peak == 0) {
    close_draw(target);
    return true;
  }
  const int32_t bar = width / count;
  if (bar <= 0) {
    close_draw(target);
    return true;
  }
  const int32_t gap = (bar > 3) ? 1 : 0;
  for (uint8_t i = 0; i < count; ++i) {
    const int32_t x = target.x + static_cast<int32_t>(i) * bar;
    const int32_t solid = static_cast<int32_t>(samples[i]);
    const int32_t total = solid + ((top != nullptr) ? static_cast<int32_t>(top[i]) : 0);
    int32_t full = static_cast<int32_t>((static_cast<uint64_t>(static_cast<uint32_t>(total)) * height) / peak);
    int32_t below = static_cast<int32_t>((static_cast<uint64_t>(static_cast<uint32_t>(solid)) * height) / peak);
    if (full > height) full = height;
    if (below > full) below = full;
    // **A sample that is not zero always shows a pixel**: one of a hundred in a chart of forty is less than a
    // pixel, and a bar of nothing reads as a zero (docs/90).
    if (solid > 0 && below == 0) below = 1;
    if (below > 0) {
      put_rect(*target.canvas, x, target.y + height - below, bar - gap, below, color);
    }
    if (top != nullptr && total > solid) {
      // **The part on top is an outline**: the two series are parts of one total and the ink is the only level a
      // chart may use, so the second one is said with a frame and not with a colour (docs/90).
      const int32_t top_y = target.y + height - full;
      const int32_t top_h = full - below;
      if (top_h > 0) {
        put_rect(*target.canvas, x, top_y, bar - gap, 1, color);
        if (top_h > 1) put_rect(*target.canvas, x, top_y + top_h - 1, bar - gap, 1, color);
        if (top_h > 2) {
          put_rect(*target.canvas, x, top_y, 1, top_h, color);
          put_rect(*target.canvas, x + bar - gap - 1, top_y, 1, top_h, color);
        }
      }
    }
  }
  mark_box(*target.canvas, target.x, target.y, width, height, mode);
  close_draw(target);
  return true;
}

// **The three pens of the graph, and none of them marks**: a line is forty segments and a mark per segment is the list of
// eight of a canvas filled with the same box —the chart marks its whole box once, at the end, which is the rule the
// sparkline follows for its bars— (docs/30, docs/75).
void plot_rect(Canvas& canvas, int32_t x, int32_t y, int32_t w, int32_t h, uint8_t level) {
  if (w > 0 && h > 0) put_rect(canvas, x, y, w, h, level);
}

void plot_frame(Canvas& canvas, int32_t x, int32_t y, int32_t w, int32_t h, uint8_t level) {
  if (w <= 0 || h <= 0) return;
  plot_rect(canvas, x, y, w, 1, level);
  plot_rect(canvas, x, y + h - 1, w, 1, level);
  plot_rect(canvas, x, y, 1, h, level);
  plot_rect(canvas, x + w - 1, y, 1, h, level);
}

// **A line of `thickness` pixels is a square of that side on every step**: the panel has one level and no antialiasing,
// so the only way to say "this is the curve and not the guide" is to make it fatter (the paper project's four).
void plot_line(Canvas& canvas, int32_t x0, int32_t y0, int32_t x1, int32_t y1, uint8_t level, int32_t thickness) {
  int32_t dx = (x1 > x0) ? x1 - x0 : x0 - x1;
  int32_t dy = (y1 > y0) ? y0 - y1 : y1 - y0;
  const int32_t step_x = (x0 < x1) ? 1 : -1;
  const int32_t step_y = (y0 < y1) ? 1 : -1;
  int32_t err = dx + dy;
  const int32_t side = (thickness > 1) ? thickness : 1;
  const int32_t offset = side / 2;
  for (;;) {
    plot_rect(canvas, x0 - offset, y0 - offset, side, side, level);
    if (x0 == x1 && y0 == y1) break;
    const int32_t twice = 2 * err;
    if (twice >= dy) {
      err += dy;
      x0 += step_x;
    }
    if (twice <= dx) {
      err += dx;
      y0 += step_y;
    }
  }
}

// **The graph of a series over time** (0.189.144): the sparkline is the shape of the last samples and says nothing
// about the numbers; a page that has to answer *«how much, and when»* needs the two ends of the scale written on the
// left and the hour of the two ends of the window written below, which is what the chart of the paper project drew
// and what the owner asked for when he ported the Battery app (*«it has to have the same look»*).
//
// **The scale is the window's** and not a fixed 0 to 100: a battery that went from 96 % to 92 % in six hours is four
// rows of paper under a fixed scale —a straight line nobody can read— and the highest sample of the window is the top
// of the plot and the lowest the bottom (the rule the paper project wrote on 22/10). One of air over and under keeps
// the curve off the frame, and the physical range is the only thing the air cannot cross, so a battery at 100 % still
// says 100.
//
// **A hole in the log stops the line**: six samples missed is the device off or the alarm not coming, and joining the
// two sides with a straight line would say the level went smoothly from one value to the other, which nobody measured.
bool chart_draw(int16_t slot, const int16_t* values, const int32_t* times, uint8_t count, uint8_t ink,
                uint8_t background, uint8_t scale, const char* suffix, int32_t low, int32_t high,
                uint8_t decimals, const char* axis_left, const char* axis_right, uint8_t gap_minutes,
                int32_t span) {
  if (!live(slot) || ink > 15 || background > 15) return false;
  const Canvas& chart = g_canvases[slot];
  const int32_t width = chart.width;
  const int32_t height = chart.height;
  if (width == 0 || height == 0) return true;
  if (scale == 0) scale = 1;
  if (scale > 8) scale = 8;
  if (count > kMaxChartSamples) count = kMaxChartSamples;
  const DrawTarget target = open_draw(slot);
  if (target.canvas == nullptr) return false;
  const hal::UpdateMode mode = hal::UpdateMode::kDu;
  Canvas& view = *target.canvas;
  const int32_t left_edge = target.x;
  const int32_t top_edge = target.y;
  draw_fill_rect(view, static_cast<uint16_t>(left_edge), static_cast<uint16_t>(top_edge),
                 static_cast<uint16_t>(width), static_cast<uint16_t>(height), background, mode);

  const font::Face& face = face_of(chart.face);
  const int32_t line_h = static_cast<int32_t>((face.height != 0) ? face.height : font::kGlyphHeight) * scale;
  const char* unit = (suffix != nullptr) ? suffix : "";

  // **The band of the numbers is measured and not a number of the file**: what it needs is the widest label of the
  // three ("100%") plus the reach of the guide that leaves the frame to meet it, and a chart of a page with another
  // face would come out with its numbers on the curve (docs/90).
  // **A number with decimals, if the app wants them** (0.189.169): the band and the guides write the same number, and the divisor
  // is the power of ten of the decimals the app has asked for —the value arrives multiplied by it—. Zero decimals is what
  // a battery does (`100%`) and one is what a thermometer does (`22.5 °C`).
  if (decimals > 2) decimals = 2;
  const int32_t divisor = (decimals == 0) ? 1 : ((decimals == 1) ? 10 : 100);
  const auto number = [&](int32_t value, char* out, size_t cap) {
    if (decimals == 0) {
      snprintf(out, cap, "%d%s", static_cast<int>(value), unit);
      return;
    }
    int32_t whole = value / divisor;
    int32_t part = value % divisor;
    if (part < 0) part = -part;
    // **The sign of a number that does not reach the unit** (0.189.174): `-0.5` is not `0.5`, and the whole of an integer
    // division of a value between -1 and 0 is a zero with no sign in it —a guide of a graph that crosses zero
    // wrote the sign the other way round— (docs/30, docs/90).
    const char* minus = (value < 0 && whole == 0) ? "-" : "";
    // **The comma and the decimals with a width written and not requested** (0.189.173): `%0*d` with the width in a variable makes
    // the board's compiler count between 1 and 255 characters and stop with `-Werror=format-truncation`, which means the
    // Paper did not compile (found on 17/11 compiling the six bands). The widths that can be requested are two.
    if (decimals == 1) {
      snprintf(out, cap, "%s%d.%01d%s", minus, static_cast<int>(whole), static_cast<int>(part), unit);
    } else {
      snprintf(out, cap, "%s%d.%02d%s", minus, static_cast<int>(whole), static_cast<int>(part), unit);
    }
  };

  char widest[24];
  number((high > low) ? high : 100, widest, sizeof(widest));
  int32_t band = font::width(face, widest, scale) + 12;
  if (band < 10) band = 10;
  if (band > width / 3) band = width / 3;
  const int32_t x0 = left_edge + band + 4;
  const int32_t x1 = left_edge + width - 6;
  const int32_t y0 = top_edge + line_h + 2;
  const int32_t y1 = top_edge + height - line_h - 6;
  const int32_t plot_w = x1 - x0;
  const int32_t plot_h = y1 - y0;
  // A box too small to hold an axis is not a chart: the card of a page that is being laid out says nothing rather
  // than a drawing of four pixels (docs/90).
  if (plot_w < 40 || plot_h < 24) {
    mark_box(view, left_edge, top_edge, width, height, mode);
    close_draw(target);
    return true;
  }

  // The two ends of the scale, from the samples of the window; and the two of them are one apart when the window is
  // flat, or the arithmetic below divides by zero.
  if (high <= low) high = low + 1;
  int32_t lo = low;
  int32_t hi = high;
  if (count > 0) {
    lo = values[0];
    hi = values[0];
    for (uint8_t i = 1; i < count; ++i) {
      if (values[i] < lo) lo = values[i];
      if (values[i] > hi) hi = values[i];
    }
    lo -= 1;
    hi += 1;
    if (lo < low) lo = low;
    if (hi > high) hi = high;
    if (hi <= lo) hi = lo + 1;
  }
  const auto row_of = [&](int32_t value) {
    if (value < lo) value = lo;
    if (value > hi) value = hi;
    return y1 - static_cast<int32_t>((static_cast<int64_t>(value - lo) * plot_h) / (hi - lo));
  };

  plot_frame(view, x0 - 4, y0 - 2, plot_w + 8, plot_h + 6, ink);

  // **The number follows the line out of the plot**, into the band: the number and the guide that comes out of the
  // frame are one mark, and the two extremes carry a short thick tick so the maximum and the minimum are not two more
  // hairlines (the paper project's drawing).
  char label[24];
  const auto guide = [&](int32_t value, bool extreme) {
    const int32_t row = row_of(value);
    number(value, label, sizeof(label));
    plot_rect(view, x0 - 8, row, plot_w + 9, 1, ink);
    if (extreme) plot_rect(view, x0 - 8, row - 1, 8, 3, ink);
    const int32_t text_w = font::width(face, label, scale);
    draw_text(view, face, x0 - 10 - text_w, row - line_h / 2, label, scale, ink, mode);
  };
  guide(hi, true);
  const int32_t mid = (hi + lo) / 2;
  if (mid > lo && mid < hi) guide(mid, false);
  guide(lo, true);

  if (count == 0) {
    const char* empty = "No samples yet.";
    const int32_t text_w = font::width(face, empty, scale);
    draw_text(view, face, x0 + (plot_w - text_w) / 2, y0 + (plot_h - line_h) / 2, empty, scale, ink, mode);
    mark_box(view, left_edge, top_edge, width, height, mode);
    close_draw(target);
    return true;
  }

  // **When the clock is known the window is the time's**: the first sample sits on the left edge and the last on the
  // right one, and a sample whose minute is not the one the window expects is put on the edge it belongs to and never
  // next to the numbers.
  int32_t t0 = times[0];
  const int32_t t1 = times[count - 1];
  // **A window that does not move** (0.192.50): with a span the left edge is the last sample minus it, and it does not move when a
  // sample arrives —the new one enters on the right and the oldest leaves on the left—. Without a span, the left is the first
  // sample and what the curve does when a new one arrives is scale itself again, which is what a page that only shows does not
  // want: a monitor has to show the curve walking (docs/30, docs/90).
  if (span > 0 && t1 - span > t0) t0 = t1 - span;
  const bool clock = (times[0] >= 0 && t1 > t0);
  const auto column_of = [&](uint8_t i) {
    int32_t px = x0;
    if (clock) {
      px = x0 + static_cast<int32_t>((static_cast<int64_t>(times[i] - t0) * plot_w) / (t1 - t0));
    } else if (count > 1) {
      px = x0 + static_cast<int32_t>((static_cast<int64_t>(i) * plot_w) / (count - 1));
    }
    if (px < x0) px = x0;
    if (px > x1) px = x1;
    return px;
  };

  // **The pen goes from middle to middle** and the sample it left behind is the corner: a series joined corner to
  // corner is a saw of straight pieces, and the paper project's chart rounded it with a curve. A line to the middle
  // and then to the next middle is the same shape with the arithmetic this kernel already has (docs/90).
  const uint8_t stroke = 3;
  int32_t pen_x = 0;
  int32_t pen_y = 0;
  int32_t last_x = 0;
  int32_t last_y = 0;
  bool pen = false;
  const auto add = [&](int32_t px, int32_t py) {
    if (!pen) {
      pen_x = px;
      pen_y = py;
      pen = true;
      last_x = px;
      last_y = py;
      return;
    }
    const int32_t mid_x = (pen_x + px) / 2;
    const int32_t mid_y = (pen_y + py) / 2;
    plot_line(view, pen_x, pen_y, mid_x, mid_y, ink, stroke);
    pen_x = mid_x;
    pen_y = mid_y;
    last_x = px;
    last_y = py;
  };
  const auto close_the_pen = [&]() {
    if (pen) plot_line(view, pen_x, pen_y, last_x, last_y, ink, stroke);
    pen = false;
  };

  // **Six samples missed is a hole**, and a clock that went backwards is another one: the two sides cannot be joined.
  // Only when the clock is trusted, because with no clock at all the samples are placed by their order and there is no
  // step to measure.
  const int32_t kGap = (gap_minutes == 0) ? 0 : static_cast<int32_t>(gap_minutes);
  for (uint8_t i = 0; i < count; ++i) {
    // **What is already outside the window is not drawn** (0.192.50): the pen starts where the window starts, which means the
    // curve enters from the right instead of stretching from a sample that is no longer there.
    if (clock && times[i] < t0) continue;
    if (clock && i > 0) {
      const int32_t step = times[i] - times[i - 1];
      if (step < 0 || (kGap > 0 && step > kGap)) close_the_pen();
    }
    add(column_of(i), row_of(values[i]));
  }
  close_the_pen();

  // **The last sample is marked**: the eye finds where the history arrives, and the square never leaves the plot.
  int32_t mark_x = last_x - 4;
  int32_t mark_y = last_y - 4;
  if (mark_x < x0) mark_x = x0;
  if (mark_x > x1 - 8) mark_x = x1 - 8;
  if (mark_y < y0) mark_y = y0;
  if (mark_y > y1 - 8) mark_y = y1 - 8;
  plot_frame(view, mark_x, mark_y, 9, 9, ink);

  // **And the two ends of the window are the two ends of the axis**: the hour when there is a clock, and the sentence
  // that says there is none when there is not —two samples with an hour do not mean the chip did not answer—.
  // **The axis says "no clock" only when the clock is really missing** and not when the two samples are too close or the
  // chip went backwards: the paper project's rule, and the reason the condition here is the two minutes and not `clock`
  // —the spacing is the plot's business and this line is the truth's (docs/60, docs/90).
  const int32_t axis_y = y1 + 6;
  if (t0 < 0 || t1 < 0) {
    draw_text(view, face, x0, axis_y, "no clock", scale, ink, mode);
  } else {
    // **The two ends of the axis are the app's when it says so** (0.189.169): an hour is not a date, and the one who has chosen the window
    // is the app. With no text, the graph says the time of the minute it has been given, which is what it has always done (docs/30, docs/90).
    char first[16];
    char last[16];
    const bool given_left = (axis_left != nullptr && axis_left[0] != '\0');
    const bool given_right = (axis_right != nullptr && axis_right[0] != '\0');
    if (!given_left) snprintf(first, sizeof(first), "%02d h", static_cast<int>(t0 / 60));
    if (!given_right) snprintf(last, sizeof(last), "%02d h", static_cast<int>(t1 / 60));
    const char* left_text = given_left ? axis_left : first;
    const char* right_text = given_right ? axis_right : last;
    draw_text(view, face, x0, axis_y, left_text, scale, ink, mode);
    if (t1 > t0) {
      draw_text(view, face, x1 - font::width(face, right_text, scale), axis_y, right_text, scale, ink, mode);
    }
  }

  mark_box(view, left_edge, top_edge, width, height, mode);
  close_draw(target);
  return true;
}

namespace {

// **The thirty-two directions of the circle, in a fixed point of four thousand and ninety-six**: the pie needs an
// angle for every pixel and this kernel has no floating point, so the angles are a table and the arithmetic is
// integer. Index zero is the right and the index grows **clockwise**, because that is the way a clock goes and a
// chart is read with a clock (docs/90).
const int16_t kDirections[32][2] = {
    {4096, 0},    {4017, 799},   {3784, 1567},  {3406, 2276},  {2896, 2896},  {2276, 3406},
    {1567, 3784},  {799, 4017},  {0, 4096},     {-799, 4017},  {-1567, 3784}, {-2276, 3406},
    {-2896, 2896}, {-3406, 2276}, {-3784, 1567}, {-4017, 799},  {-4096, 0},   {-4017, -799},
    {-3784, -1567}, {-3406, -2276}, {-2896, -2896}, {-2276, -3406}, {-1567, -3784}, {-799, -4017},
    {0, -4096},    {799, -4017},  {1567, -3784}, {2276, -3406}, {2896, -2896}, {3406, -2276},
    {3784, -1567}, {4017, -799},
};

// **Which of the thirty-two directions a point is**: the octant is decided with two comparisons and then four
// directions are tried, because a disc of sixty pixels is fourteen thousand of these and a scan of thirty-two per
// pixel would be half of a paint (docs/75, docs/90).
uint8_t sector_of(int32_t dx, int32_t dy) {
  const int32_t ax = (dx >= 0) ? dx : -dx;
  const int32_t ay = (dy >= 0) ? dy : -dy;
  uint8_t first = 0;
  if (dx >= 0 && dy >= 0) {
    first = (ax >= ay) ? 0 : 4;
  } else if (dx < 0 && dy >= 0) {
    first = (ay >= ax) ? 8 : 12;
  } else if (dx < 0 && dy < 0) {
    first = (ax >= ay) ? 16 : 20;
  } else {
    first = (ay >= ax) ? 24 : 28;
  }
  for (uint8_t i = 0; i < 5; ++i) {
    const uint8_t at = static_cast<uint8_t>((first + i) % 32);
    const uint8_t next = static_cast<uint8_t>((at + 1) % 32);
    const int64_t cross_a = static_cast<int64_t>(kDirections[at][0]) * dy -
                            static_cast<int64_t>(kDirections[at][1]) * dx;
    const int64_t cross_b = static_cast<int64_t>(kDirections[next][0]) * dy -
                            static_cast<int64_t>(kDirections[next][1]) * dx;
    if (cross_a >= 0 && cross_b <= 0) return at;
  }
  return first;
}

}  // namespace

bool pie_draw(int16_t slot, const uint16_t* slices, uint8_t count, uint8_t color, uint8_t background) {
  if (!live(slot) || color > 15 || background > 15) return false;
  const Canvas& chart = g_canvases[slot];
  const int32_t width = chart.width;
  const int32_t height = chart.height;
  if (width == 0 || height == 0) return true;
  const DrawTarget target = open_draw(slot);
  if (target.canvas == nullptr) return false;
  const hal::UpdateMode mode = hal::UpdateMode::kDu;
  draw_fill_rect(*target.canvas, static_cast<uint16_t>(target.x), static_cast<uint16_t>(target.y),
                 static_cast<uint16_t>(width), static_cast<uint16_t>(height), background, mode);
  if (slices == nullptr || count == 0) {
    close_draw(target);
    return true;
  }
  if (count > kMaxPieSlices) count = kMaxPieSlices;
  uint32_t total = 0;
  for (uint8_t i = 0; i < count; ++i) total += slices[i];
  int32_t radius = ((width < height) ? width : height) / 2 - 2;
  if (radius > 120) radius = 120;
  if (total == 0 || radius < 4) {
    close_draw(target);
    return true;
  }
  const int32_t centre_x = target.x + width / 2;
  const int32_t centre_y = target.y + height / 2;
  // **The four tones walk from the one the app chose**: the app draws the legend with the same arithmetic, so a
  // legend and a pie cannot almost agree (docs/90).
  uint8_t tones[kMaxPieSlices];
  for (uint8_t i = 0; i < count; ++i) {
    int32_t tone = static_cast<int32_t>(color) + 4 * static_cast<int32_t>(i);
    if (tone > 15) tone = 15;
    tones[i] = static_cast<uint8_t>(tone);
  }
  // The slices own a run of directions each, starting at twelve o'clock and going clockwise, and the last one
  // closes the circle: a pie that stops at four fifths is a pie that lost its last slice (docs/90).
  uint8_t start[kMaxPieSlices];
  uint8_t stop[kMaxPieSlices];
  uint8_t at = 24;
  uint32_t running = 0;
  for (uint8_t i = 0; i < count; ++i) {
    running += slices[i];
    start[i] = at;
    at = static_cast<uint8_t>((24 + static_cast<int32_t>((static_cast<uint64_t>(running) * 32 + total / 2) /
                                                          total)) %
                              32);
    if (i + 1 == count) at = 24;
    stop[i] = at;
  }
  const int32_t square = radius * radius;
  for (int32_t dy = -radius; dy <= radius; ++dy) {
    for (int32_t dx = -radius; dx <= radius; ++dx) {
      if (dx * dx + dy * dy > square) continue;
      const uint8_t sector = sector_of(dx, dy);
      uint8_t slice = 0;
      for (uint8_t i = 0; i < count; ++i) {
        bool inside = false;
        for (uint8_t walk = start[i]; walk != stop[i]; walk = static_cast<uint8_t>((walk + 1) % 32)) {
          if (walk == sector) {
            inside = true;
            break;
          }
        }
        if (inside) {
          slice = i;
          break;
        }
      }
      put_pixel(*target.canvas, centre_x + dx, centre_y + dy, tones[slice]);
    }
  }
  mark_box(*target.canvas, centre_x - radius, centre_y - radius, radius * 2 + 1, radius * 2 + 1, mode);
  close_draw(target);
  return true;
}

// ---- a dialog: a card and two doors (docs/90) ----

namespace {

// **The two doors of a card**: where they are is one arithmetic and both the paint and the finger ask it, or the
// box that is drawn is not the box that answers (docs/90).
struct Doors {
  int32_t pad;
  int32_t height;
  int32_t width;
  int32_t y;
  int32_t gap;
};

Doors doors_of(const Canvas& card) {
  Doors doors;
  doors.pad = (card.width > 100) ? 16 : 8;
  // **The buttons of the modal are tall and not a strip** (0.200.1 and 1.0.12, the owner: *«The buttons of the modal of "Are you sure?" …
  // Taller buttons»*, and then *«they are too thin and hard to press»*): the card of a question is three hundred pixels
  // tall, so the seventh of it was forty-two —a strip of two millimetres under a fingertip— when a row of a list of this
  // system is fifty-two and that is the height a finger is given everywhere else (docs/90). **The floor is a row** and the
  // roof is never more than a third of the card, or a small card would have doors and no message (docs/30, docs/90).
  doors.height = static_cast<int32_t>(card.height) / 5;
  if (doors.height < 48) doors.height = 48;
  if (doors.height > 96) doors.height = 96;
  const int32_t most = static_cast<int32_t>(card.height) / 3;
  if (doors.height > most) doors.height = most;
  doors.gap = (card.width > 160) ? 12 : 8;
  const int32_t inner = static_cast<int32_t>(card.width) - 2 * doors.pad;
  // Two doors side by side when the card is wide enough for two words, and one across the whole card when it is
  // not: a door of thirty pixels is a door nobody hits (docs/90).
  doors.width = (inner > 140) ? ((inner - doors.gap) / 2) : inner;
  doors.y = static_cast<int32_t>(card.height) - doors.pad - doors.height;
  return doors;
}

// **A message wraps and is not cut**: a dialog that says half of a question is a dialog nobody can answer. The
// lines break at the last space that fits and a word longer than a line is cut at the line; `out` holds the lines
// one after the other, each one closed by a NUL, and the return is how many there are (docs/90).
int32_t wrap_lines(int8_t face_handle, const char* text, int32_t width, uint8_t scale, char* out, size_t cap,
                   int32_t max_lines) {
  if (text == nullptr || out == nullptr || cap < 2 || max_lines <= 0) return 0;
  const font::Face& face = face_of(face_handle);
  int32_t lines = 0;
  size_t written = 0;
  const char* at = text;
  while (at[0] != '\0' && lines < max_lines) {
    char line[256];
    int32_t used = 0;
    int32_t last_space = -1;
    while (at[used] != '\0') {
      if (used + 1 >= static_cast<int32_t>(sizeof(line))) break;
      line[used] = at[used];
      line[used + 1] = '\0';
      if (at[used] == ' ') last_space = used;
      if (static_cast<int32_t>(font::width(face, line, scale)) > width && used > 0) {
        // The line is one letter too long: it ends at the last space, or here when there was no space.
        if (last_space > 0) {
          used = last_space;
        }
        break;
      }
      ++used;
    }
    if (at[used] == '\0') {
      // Everything left fits.
      if (written + static_cast<size_t>(used) + 2 > cap) break;
      memcpy(out + written, line, static_cast<size_t>(used));
      written += static_cast<size_t>(used);
      out[written++] = '\0';
      ++lines;
      break;
    }
    if (written + static_cast<size_t>(used) + 2 > cap) break;
    memcpy(out + written, line, static_cast<size_t>(used));
    written += static_cast<size_t>(used);
    out[written++] = '\0';
    ++lines;
    at += used;
    while (at[0] == ' ') ++at;
  }
  return lines;
}

}  // namespace

bool dialog_draw(int16_t slot, const char* title, const char* text, const char* note, const char* accept,
                 const char* cancel, uint8_t emphasis, uint8_t choice, uint8_t text_level, uint8_t dim,
                 uint8_t background, uint8_t scale, bool focused) {
  if (!live(slot) || text_level > 15 || dim > 15 || background > 15) return false;
  const Canvas& card = g_canvases[slot];
  const int32_t width = card.width;
  const int32_t height = card.height;
  if (width == 0 || height == 0) return true;
  if (scale == 0) scale = 1;
  if (scale > 16) scale = 16;
  const DrawTarget target = open_draw(slot);
  if (target.canvas == nullptr) return false;
  const hal::UpdateMode mode = hal::UpdateMode::kDu;
  const font::Face& face = face_of(card.face);
  const Doors doors = doors_of(card);
  int32_t radius = 12;
  const int32_t most = ((width < height) ? width : height) / 3;
  if (radius > most) radius = most;
  // **A card is drawn like the paper project's `Modal::drawCard()`** (docs/92): paper inside and **three rings of one
  // pixel**, one inside the other, which is what tells a person that this is on top of the page and not part of it. A
  // single ring on a rounded corner leaves a shard of half a pixel that shows on this glass, and a frame of one solid
  // block of ink is heavier than the drawing of the system.
  // The paper is a wash and the ink over it is cheap, as on the menu of the bar (docs/30, docs/50).
  draw_round_fill(*target.canvas, target.x, target.y, width, height, radius, background, hal::UpdateMode::kGl16,
                  /*named=*/true);
  for (int32_t i = 0; i < 3; ++i) {
    if (width - 2 * i < 2 || height - 2 * i < 2) break;
    const int32_t r = (radius > i) ? (radius - i) : 1;
    draw_round_bevel(*target.canvas, target.x + i, target.y + i, static_cast<uint16_t>(width - 2 * i),
                     static_cast<uint16_t>(height - 2 * i), r, text_level, text_level, mode);
  }
  const int32_t line_h =
      static_cast<int32_t>((face.height != 0) ? face.height : font::kGlyphHeight) * scale;
  static char shown[512];
  int32_t y = target.y + doors.pad + 4;
  // The title, one line and cut if it is long: a title that wraps is a title of three lines and the card is the
  // message's (docs/90).
  if (title != nullptr && title[0] != '\0') {
    const uint16_t taken = label_text(card.face, title, static_cast<uint16_t>(width - 2 * doors.pad),
                                      static_cast<uint8_t>(scale + 1), shown, sizeof(shown));
    draw_text(*target.canvas, face, target.x + (width - static_cast<int32_t>(taken)) / 2, y, shown,
              static_cast<uint8_t>(scale + 1), text_level, mode);
    y += ((face.height != 0) ? face.height : font::kGlyphHeight) * (scale + 1) + 8;
  }
  // **The message wraps** in what is left above the doors, and a note goes under it in the dim colour. **The room is
  // measured inside the card and not on the page** (0.171.0): `y` carries the place of the card in the view and
  // `doors.y` is a row of the card, so a card that is not at the top of the page used to have no room at all and its
  // message was never drawn (found on the emulator with the card of the eraser, 9/11).
  const int32_t room = doors.y - (y - target.y) - (doors.pad / 2);
  const int32_t max_lines = (line_h > 0) ? (room / line_h) : 0;
  if (text != nullptr && text[0] != '\0' && max_lines > 0) {
    static char lines[512];
    const int32_t count = wrap_lines(card.face, text, width - 2 * doors.pad, scale, lines, sizeof(lines),
                                     (max_lines > 6) ? 6 : max_lines);
    const char* one = lines;
    for (int32_t i = 0; i < count; ++i) {
      draw_text(*target.canvas, face, target.x + doors.pad, y, one, scale, text_level, mode);
      y += line_h;
      one += strlen(one) + 1;
    }
  }
  if (note != nullptr && note[0] != '\0' && (y - target.y) + line_h <= doors.y - 2) {
    const uint16_t taken = label_text(card.face, note, static_cast<uint16_t>(width - 2 * doors.pad),
                                      static_cast<uint8_t>((scale > 1) ? scale - 1 : 1), shown,
                                      sizeof(shown));
    draw_text(*target.canvas, face, target.x + (width - static_cast<int32_t>(taken)) / 2, y, shown,
              static_cast<uint8_t>((scale > 1) ? scale - 1 : 1), dim, mode);
  }
  // **The two doors are buttons**, and they are drawn by the one function of this system that draws a key (0.97.0,
  // docs/92): the box, the face lifted four pixels, the frame on the face and the word in the middle. **The door the
  // dial is on is the pressed one**, so it inverts —ink face and paper word—, and **the door the app emphasised wears
  // the frame of three** of a primary button, which is what the paper project's dialog did with `setPrimary(true)`.
  const bool two = (cancel != nullptr && cancel[0] != '\0');
  static char words[2][64];
  const char* labels[2] = {cancel, accept};
  for (int32_t i = 0; i < 2; ++i) {
    const uint8_t which = static_cast<uint8_t>(i + 1);
    if (!two && which == 1) continue;
    const char* word = labels[i];
    if (word == nullptr) word = "";
    const int32_t box_x = target.x + doors.pad + ((two && i == 1) ? (doors.width + doors.gap) : 0);
    const int32_t box_w = two ? doors.width : (width - 2 * doors.pad);
    label_text(card.face, word, static_cast<uint16_t>(box_w - 16), scale, words[i], sizeof(words[i]));
    paint_button(*target.canvas, card.face, face, box_x, target.y + doors.y, box_w, doors.height, background,
                 text_level, false, (focused && choice == which), (emphasis == which), words[i], nullptr, text_level,
                 scale, mode);
  }
  close_draw(target);
  return true;
}

uint8_t dialog_hit(int16_t slot, uint16_t x, uint16_t y) {
  if (!live(slot)) return 0;
  const Canvas& card = g_canvases[slot];
  const Doors doors = doors_of(card);
  if (static_cast<int32_t>(y) < doors.y || static_cast<int32_t>(y) >= doors.y + doors.height) return 0;
  const int32_t at_x = static_cast<int32_t>(x) - doors.pad;
  if (at_x < 0) return 0;
  if (doors.width + doors.gap + doors.width > static_cast<int32_t>(card.width) - 2 * doors.pad) {
    // One door across the card: both halves are the same door, and `luabind` knows whether there is a second.
    return (at_x <= doors.width) ? 2 : 0;
  }
  if (at_x <= doors.width) return 1;
  if (at_x <= doors.width + doors.gap) return 0;
  if (at_x <= doors.width + doors.gap + doors.width) return 2;
  return 0;
}

// ---- a menu: a card of options (docs/30, docs/90) ----

namespace {

// **Where one option of a menu is**: the paint and the finger ask the same box, or the box that is drawn is not the
// box that answers (docs/90).
struct MenuBox {
  int32_t x;
  int32_t y;
  int32_t w;
  int32_t h;
};

// **The arithmetic of the card, once**: the frame, the padding, the room the title takes, and the grid the options are
// put in. The words fill a column before the next one, which is the way a list of words is read (docs/90).
struct MenuGrid {
  int32_t pad;
  int32_t frame;
  int32_t gap;
  int32_t left;
  int32_t top;
  int32_t row_h;
  int32_t col_w;
  uint8_t columns;
  uint8_t rows;
};

int32_t menu_line_h(const Canvas& card, uint8_t scale) {
  const font::Face& face = face_of(card.face);
  return static_cast<int32_t>((face.height != 0) ? face.height : font::kGlyphHeight) * scale;
}

// **The options that are on the card**: a hidden one is not counted, not drawn, not hit and not walked by the dial,
// because it is not on the glass (docs/90).
uint8_t menu_visible(const MenuOption* items, uint8_t count) {
  if (items == nullptr) return 0;
  uint8_t visible = 0;
  for (uint8_t i = 0; i < count; ++i) {
    if (!items[i].hidden) ++visible;
  }
  return visible;
}

// **The place of an option among the ones that are on the card**, or -1 when the app took it out (docs/90).
int32_t menu_rank(const MenuOption* items, uint8_t count, uint8_t number) {
  if (items == nullptr || number < 1 || number > count || items[number - 1].hidden) return -1;
  int32_t rank = 0;
  for (uint8_t i = 0; i + 1 < number; ++i) {
    if (!items[i].hidden) ++rank;
  }
  return rank;
}

MenuGrid menu_grid(const Canvas& card, bool has_title, uint8_t visible, uint8_t scale) {
  MenuGrid grid = {};
  grid.pad = (card.width > 100) ? 16 : 8;
  grid.frame = (card.width > 120) ? 3 : 2;
  grid.gap = (card.width > 160) ? 12 : 8;
  const int32_t line_h = menu_line_h(card, scale);
  // **A row is never under fifty-two pixels**: it is what a fingertip needs and it is what a row of a list is (docs/90).
  int32_t row_h = line_h + 20;
  if (row_h < 52) row_h = 52;
  int32_t top = grid.pad + 4;
  if (has_title) top += line_h + 12;
  const int32_t room = static_cast<int32_t>(card.height) - top - grid.pad;
  int32_t rows = (room > row_h) ? (room / row_h) : 1;
  if (rows < 1) rows = 1;
  int32_t columns = (static_cast<int32_t>(visible) > rows) ? ((static_cast<int32_t>(visible) + rows - 1) / rows) : 1;
  if (columns < 1) columns = 1;
  // Four columns is as many words as a card of this glass can hold; the options that have no box after that are not
  // drawn, which is what a card the app sized too small gets (docs/90).
  if (columns > 4) columns = 4;
  // **The options share the columns evenly**, so a menu of five is three and two and not four and one (docs/90).
  if (visible > 0) rows = (static_cast<int32_t>(visible) + columns - 1) / columns;
  if (rows < 1) rows = 1;
  // **The rows grow into the room that is left**: three options in a tall card are three tall doors, which is exactly
  // what the menu of the system wants (docs/90).
  if (room > 0) {
    const int32_t filled = room / rows;
    if (filled > row_h) row_h = filled;
  }
  if (row_h > 160) row_h = 160;
  grid.row_h = row_h;
  grid.rows = static_cast<uint8_t>(rows);
  grid.columns = static_cast<uint8_t>(columns);
  const int32_t inner = static_cast<int32_t>(card.width) - 2 * grid.pad;
  grid.col_w = (inner - grid.gap * (columns - 1)) / columns;
  if (grid.col_w < 1) grid.col_w = 1;
  grid.left = grid.pad;
  grid.top = top;
  return grid;
}

MenuBox menu_cell(const MenuGrid& grid, int32_t rank) {
  MenuBox box;
  const int32_t column = (grid.rows > 0) ? (rank / grid.rows) : 0;
  const int32_t row = (grid.rows > 0) ? (rank % grid.rows) : 0;
  box.w = grid.col_w;
  box.h = grid.row_h;
  box.x = grid.left + column * (grid.col_w + grid.gap);
  box.y = grid.top + row * grid.row_h;
  return box;
}

}  // namespace

bool menu_draw(int16_t slot, const char* title, const MenuOption* items, uint8_t count, uint8_t index,
               uint8_t color, uint8_t dim, uint8_t background, uint8_t scale, bool focused) {
  if (!live(slot) || color > 15 || dim > 15 || background > 15) return false;
  const Canvas& card = g_canvases[slot];
  const int32_t width = card.width;
  const int32_t height = card.height;
  if (width == 0 || height == 0) return true;
  if (scale == 0) scale = 1;
  if (scale > 16) scale = 16;
  if (count > kMaxMenuOptions) count = kMaxMenuOptions;
  const DrawTarget target = open_draw(slot);
  if (target.canvas == nullptr) return false;
  const hal::UpdateMode mode = hal::UpdateMode::kDu;
  const font::Face& face = face_of(card.face);
  const bool has_title = (title != nullptr && title[0] != '\0');
  const MenuGrid grid = menu_grid(card, has_title, menu_visible(items, count), scale);
  const int32_t fitted = static_cast<int32_t>(grid.rows) * static_cast<int32_t>(grid.columns);
  int32_t radius = 12;
  const int32_t most = ((width < height) ? width : height) / 3;
  if (radius > most) radius = most;
  // **The card is a card and it is drawn like the paper project's `Modal::drawCard()`** (docs/92): paper inside and
  // **three rings of one pixel**, one inside the other. One ring on a rounded corner leaves a shard of half a pixel and
  // it shows; three make the corner read as a corner of ink and not as a rounded blob of paper.
  // The paper is a wash and the ink over it is cheap, as on the menu of the bar (docs/30, docs/50).
  draw_round_fill(*target.canvas, target.x, target.y, width, height, radius, background, hal::UpdateMode::kGl16,
                  /*named=*/true);
  for (int32_t i = 0; i < grid.frame; ++i) {
    if (width - 2 * i < 2 || height - 2 * i < 2) break;
    const int32_t r = (radius > i) ? (radius - i) : 1;
    draw_round_bevel(*target.canvas, target.x + i, target.y + i, static_cast<uint16_t>(width - 2 * i),
                     static_cast<uint16_t>(height - 2 * i), r, color, color, mode);
  }
  // **The title of a card is one size over its options**, which is what `fontTitle` and `fontBody` were in the original,
  // and it is centred: the card is the page of a menu and the title is its name (docs/92). **The block is smaller than the
  // name that fits in it**: the title is a line of a card and `label_text` already cuts it at the card's width —a hundred and
  // twenty-eight bytes hold a hundred and twenty characters at the smallest size— and the `.bss` of a Paper is counted
  // (0.189.107, docs/75).
  static char shown[128];
  if (has_title) {
    const uint16_t taken = label_text(card.face, title, static_cast<uint16_t>(width - 2 * grid.pad),
                                      static_cast<uint8_t>(scale + 1), shown, sizeof(shown));
    draw_text(*target.canvas, face, target.x + (width - static_cast<int32_t>(taken)) / 2, target.y + grid.pad, shown,
              static_cast<uint8_t>(scale + 1), color, mode);
  }
  for (uint8_t n = 1; n <= count; ++n) {
    const int32_t rank = menu_rank(items, count, n);
    if (rank < 0 || rank >= fitted) continue;
    const MenuBox box = menu_cell(grid, rank);
    const MenuOption& option = items[n - 1];
    // **A row of a menu is a line of words and not a key** (0.177.0): the reference of this system is the contextual
    // menu of the paper project, which is the card with its entries written on it —the one the finger or the dial is on
    // is a **band of ink from edge to edge** with the word turned over— and not a stack of raised keys. Drawing an
    // option with the function of a key gave every row a face lifted four pixels over a shadow and a frame of its own,
    // and that is what the owner saw: *«the drop-down has buttons»* (docs/92, and `MenuBar::draw()` of that project).
    const bool lit = (focused && index == n);
    paint_row(*target.canvas, target.x + box.x, target.y + box.y, box.w, box.h, card.face,
              (option.label != nullptr) ? option.label : "", option.tag, nullptr, color, dim, background, scale, lit,
              false, mode);
    // **What is left of the frame of three a key had**: a row the app calls primary wears a hairline, and it is the
    // only mark a menu keeps for it. The row of the dial carries no frame, because its band already says everything
    // (docs/90, docs/92).
    if (option.primary && !lit) {
      draw_round_bevel(*target.canvas, target.x + box.x, target.y + box.y, static_cast<uint16_t>(box.w),
                       static_cast<uint16_t>(box.h), 4, dim, dim, mode);
    }
  }
  close_draw(target);
  return true;
}

// ---- a picker: the card of one choice (0.189.102, docs/30, docs/90) ----

namespace {

// **The line of a letter of a card**, which is the arithmetic `paint_row` does: the face's height by the size, and the
// height of a cell of the table when the face does not say one (docs/92).
int32_t picker_line(int8_t face_handle, uint8_t scale) {
  const font::Face& face = face_of(face_handle);
  return static_cast<int32_t>((face.height != 0) ? face.height : font::kGlyphHeight) * scale;
}

// **The geometry of the card, once** (docs/90): the frame of three rings, the title band, the rows of a page, and the
// foot with the two keys and the paginator. `pages` is asked because a card of one page has no keys and no foot, and that is
// the difference between a list of four values and a list of sixty (docs/30).
struct PickerGrid {
  int32_t pad = 0;
  int32_t frame = 0;
  int32_t radius = 0;
  int32_t title_h = 0;
  int32_t row_h = 0;
  int32_t rows = 0;
  int32_t columns = 1;
  int32_t cell_w = 0;  // the width of one value of a row, gaps aside
  int32_t gap = 0;
  int32_t per = 0;  // the values one page holds: the cells of all its columns
  int32_t foot_h = 0;
  int32_t key = 0;
  int32_t room = 0;  // the width the cells and the title have, inside the frame
};

// **The widest word of the card**, which is what decides how many values sit side by side: a card of "1".."59" fits four
// columns and a card of "January".."December" fits one (docs/30, docs/90).
int32_t picker_widest(int8_t face_handle, const char* const* labels, uint16_t count, uint8_t scale) {
  int32_t widest = 0;
  for (uint16_t i = 0; i < count; ++i) {
    const char* label = (labels != nullptr && labels[i] != nullptr) ? labels[i] : "";
    const int32_t width = static_cast<int32_t>(font::width(face_of(face_handle), label, scale));
    if (width > widest) widest = width;
  }
  return widest;
}

PickerGrid picker_grid(const Canvas& card, bool has_title, uint8_t scale, uint16_t count,
                       const char* const* labels) {
  PickerGrid grid;
  const int32_t width = card.width;
  const int32_t height = card.height;
  const int32_t line = picker_line(card.face, scale);
  const int32_t title_line = picker_line(card.face, static_cast<uint8_t>(scale + 1));
  grid.frame = 3;
  grid.radius = 12;
  const int32_t most = ((width < height) ? width : height) / 3;
  if (grid.radius > most) grid.radius = most;
  grid.pad = (width > 60) ? 12 : 6;
  grid.room = width - 2 * grid.pad - 2 * grid.frame;
  if (grid.room < 8) grid.room = 8;
  grid.title_h = has_title ? (2 * grid.pad + title_line) : grid.pad;
  // **The columns are given by the width of the longest text**: "59" fits four times where "January" fits only once, and a
  // list of sixty values in one column would be six pages of «next» (docs/30, docs/90).
  grid.gap = 8;
  int32_t widest = picker_widest(card.face, labels, count, scale);
  if (widest > grid.room) widest = grid.room;
  int32_t columns = 1;
  if (widest > 0 && grid.room > widest) {
    columns = (grid.room + grid.gap) / (widest + grid.gap);
    if (columns < 1) columns = 1;
    if (columns > kPickerMaxColumns) columns = kPickerMaxColumns;
  }
  grid.columns = columns;
  grid.cell_w = (grid.room - (columns - 1) * grid.gap) / columns;
  if (grid.cell_w < 8) grid.cell_w = 8;
  // **A row is never lower than the floor of a finger** (52 px): the rows of a card are the doors a person presses, and the
  // same number the menu uses. A card with room to spare grows them, so four values in a tall card are four tall doors (docs/30).
  grid.row_h = line + 16;
  if (grid.row_h < 52) grid.row_h = 52;
  // **The keys of the foot are square and the size of the floor of a finger**, and the foot is only there when there is more
  // than one page: a card of one page is rows and nothing else (docs/30).
  grid.key = 52;
  const int32_t foot_band = grid.key + 2 * kFootRule + 4;
  // **Two passes and not one**: whether there is a foot is decided by whether the rows do not fit, and a foot takes rows, so
  // the number of rows of a card with a foot is asked after knowing the card needs one (docs/90).
  int32_t rows = (height - grid.title_h) / grid.row_h;
  if (rows < 1) rows = 1;
  const bool paging = (count > static_cast<uint16_t>(rows * grid.columns));
  grid.foot_h = paging ? foot_band : 0;
  rows = (height - grid.title_h - grid.foot_h) / grid.row_h;
  if (rows < 1) rows = 1;
  grid.rows = rows;
  // **A card with few choices puts them in a column** (1.1.50, the owner: *«the comboboxes are not like that, the way you make them»*): the columns
  // were the width of the longest word and nothing else, which means three short numbers came out in a row of four and a
  // drop-down could not be a list. **What rules is the height**: if all the choices fit one under the other, one column, and
  // that is the difference between a drop-down and a grid (docs/30, docs/93). The two `test_ui` cases that asked for it
  // were red since 1.1.50 because this piece had not been written (12 rows where there should have been 3).
  if (columns > 1 && count <= static_cast<uint16_t>(rows)) {
    grid.columns = 1;
    grid.cell_w = grid.room;
  }
  grid.per = rows * grid.columns;
  return grid;
}

// **How many pages the values make**, which is what the foot says and what the app needs to know (docs/90).
uint16_t picker_pages_of(uint16_t count, int32_t rows) {
  if (rows < 1) rows = 1;
  const uint16_t pages = static_cast<uint16_t>((count + static_cast<uint16_t>(rows) - 1) / static_cast<uint16_t>(rows));
  return (pages < 1) ? 1 : pages;
}

// **The page the card shows**: `page` 0 means "the page the chosen value is on", which is what a card that opens on
// the value it is showing needs, and a page that is out of the card is brought back inside it (docs/90).
uint16_t picker_page_of(uint16_t index, uint16_t page, int32_t rows, uint16_t pages) {
  if (rows < 1) rows = 1;
  uint16_t shown = page;
  if (shown == 0) {
    shown = (index > 0) ? static_cast<uint16_t>((index - 1) / static_cast<uint16_t>(rows) + 1) : 1;
  }
  if (shown > pages) shown = pages;
  if (shown < 1) shown = 1;
  return shown;
}

// **A chevron of two arms**, the drawing `draw_icon`'s «back» mark makes: the two keys of the foot are that mark one to each
// side, and they are drawn by the kernel and not by the app (docs/30, docs/92).
void picker_chevron(Canvas& canvas, int32_t cx, int32_t cy, int32_t reach, bool forward, uint8_t level,
                    hal::UpdateMode mode) {
  const int32_t stroke = (reach >= 16) ? 3 : 2;
  const int32_t tip = forward ? (cx + reach / 2) : (cx - reach / 2);
  const int32_t back = forward ? (cx - reach / 2) : (cx + reach / 2);
  icon_line(canvas, back, cy - reach, tip, cy, stroke, level, mode);
  icon_line(canvas, tip, cy, back, cy + reach, stroke, level, mode);
}

}  // namespace

// **A word that does not fit steps down before being cut** (0.200.66, the owner: *«they all show 20…»* and *«the same happens in
// timezone»*): `label_text` writes ellipsis when the text does not fit, and three dots where there was a year or the name of a field do not
// say anything. What rules is the whole text, so the step the design asks for is tried and **it goes down until it fits**; the
// cut is left only for the smallest step, which is the last thing that can be done (docs/30, docs/90).
static uint8_t a_scale_that_fits(const font::Face& face, const char* text, uint8_t wanted, int32_t room, uint8_t least) {
  if (text == nullptr || room <= 0) return wanted;
  uint8_t scale = wanted;
  while (scale > least && static_cast<int32_t>(font::width(face, text, scale)) > room) --scale;
  return scale;
}

bool picker_draw(int16_t slot, const char* title, const char* const* labels, uint16_t count, uint16_t index,
                 uint16_t page, uint8_t color, uint8_t dim, uint8_t background, uint8_t scale, bool focused) {
  if (!live(slot) || color > 15 || dim > 15 || background > 15) return false;
  if (labels == nullptr && count > 0) return false;
  const Canvas& card = g_canvases[slot];
  const int32_t width = card.width;
  const int32_t height = card.height;
  if (width == 0 || height == 0) return true;
  if (scale == 0) scale = 1;
  if (scale > 16) scale = 16;
  if (count > kMaxPickerItems) count = kMaxPickerItems;
  const DrawTarget target = open_draw(slot);
  if (target.canvas == nullptr) return false;
  const hal::UpdateMode mode = hal::UpdateMode::kDu;
  const font::Face& face = face_of(card.face);
  const bool has_title = (title != nullptr && title[0] != '\0');
  const PickerGrid grid = picker_grid(card, has_title, scale, count, labels);
  const uint16_t per = static_cast<uint16_t>(grid.per);
  const uint16_t pages = picker_pages_of(count, per);
  const uint16_t shown_page = picker_page_of(index, page, per, pages);
  // **The card is a card and it is drawn like the one of the menu** (docs/92): paper inside and **three rings of one pixel**, which is what
  // makes a round corner read as a corner of ink and not as a blot.
  // The paper is a wash and the ink over it is cheap, as on the menu of the bar (docs/30, docs/50).
  draw_round_fill(*target.canvas, target.x, target.y, width, height, grid.radius, background, hal::UpdateMode::kGl16,
                  /*named=*/true);
  // **The circle of the dial is the thickest edge**, which is how this system says «the turn is here» in something that is not a
  // rectangle: a square frame around a card with round corners is a frame whose corner comes off the card (docs/30, docs/90).
  const int32_t rings = focused ? (2 * grid.frame) : grid.frame;
  for (int32_t i = 0; i < rings; ++i) {
    if (width - 2 * i < 2 || height - 2 * i < 2) break;
    const int32_t r = (grid.radius > i) ? (grid.radius - i) : 1;
    draw_round_bevel(*target.canvas, target.x + i, target.y + i, static_cast<uint16_t>(width - 2 * i),
                     static_cast<uint16_t>(height - 2 * i), r, color, color, mode);
  }
  // **The title is the name of the field and it goes one step above the values**, like the one of a menu and the one of the paper: the card is the
  // question and the values are the answers, and it is read from the same left edge as them (docs/92). **The block is small
  // because the board has no room for a bigger one**: it holds a field's name and the «2 / 3» of the foot, and the DRAM of a
  // paper is full to thirty-two bytes (docs/75).
  static char shown[96];
  const int32_t inside = grid.pad + grid.frame;
  if (has_title) {
    // **The name of the field is not cut either** (0.200.66): `Time zone` one step larger than the values does not fit in some
    // card, and what has to happen is that the title steps down and not that it eats the name (docs/30, docs/90).
    const uint8_t title_scale = a_scale_that_fits(face, title, static_cast<uint8_t>(scale + 1), grid.room, 1);
    const int32_t title_line = picker_line(card.face, title_scale);
    label_text(card.face, title, static_cast<uint16_t>(grid.room), title_scale, shown, sizeof(shown));
    draw_text(*target.canvas, face, target.x + inside, target.y + grid.title_h - title_line - grid.pad + 2, shown,
              title_scale, color, mode);
  }
  // **The values of the page**, which are the cells of all its columns: each value is a row of the system
  // (`paint_row`), and the chosen one is the band of ink this system uses to say «this is the one there is» (docs/92).
  //
  // **And if the longest value does not fit in its cell, the font steps down** (0.200.66, the owner: *«the same happens in timezone»*):
  // three columns of a card leave each value a hundred pixels, and `+00:00` at three steps wants a hundred and ten, which means the card
  // of the time zones came out `+00:...`, `+01:...` —the figure a person has come to choose, cut. What has to be done is to read it
  // whole one step smaller (docs/30, docs/90).
  const int32_t cell_pad = (grid.cell_w > 24) ? 8 : 4;
  const int32_t cell_room = grid.cell_w - 2 * cell_pad;
  uint8_t rows_scale = scale;
  for (bool all_fit = false; !all_fit && rows_scale > 1;) {
    all_fit = true;
    for (uint16_t i = 0; i < count; ++i) {
      const char* one = (labels != nullptr && labels[i] != nullptr) ? labels[i] : "";
      if (static_cast<int32_t>(font::width(face, one, rows_scale)) > cell_room) {
        all_fit = false;
        --rows_scale;
        break;
      }
    }
    if (rows_scale == 1) break;
  }
  const uint16_t first = static_cast<uint16_t>((shown_page - 1) * per + 1);
  for (int32_t i = 0; i < grid.rows; ++i) {
    const int32_t row_y = target.y + grid.title_h + i * grid.row_h;
    if (row_y + grid.row_h > target.y + height - grid.foot_h) break;
    for (int32_t c = 0; c < grid.columns; ++c) {
      const uint16_t n = static_cast<uint16_t>(first + static_cast<uint16_t>(i * grid.columns + c));
      if (n > count) break;
      const char* label = (labels[n - 1] != nullptr) ? labels[n - 1] : "";
      paint_row(*target.canvas, target.x + inside + c * (grid.cell_w + grid.gap), row_y, grid.cell_w, grid.row_h,
                card.face, label, nullptr, nullptr, color, dim, background, rows_scale, n == index, false, mode);
    }
  }
  // **The foot: two keys and the paginator of the system between them** (0.189.102): the two keys are the answer to the owner's
  // *«two buttons to go forward and back»*, and they are only drawn when there is a page to turn (docs/30).
  if (grid.foot_h > 0) {
    const int32_t key_y = target.y + height - grid.foot_h + kFootRule + 2;
    const int32_t back_x = target.x + inside;
    const int32_t forward_x = target.x + width - inside - grid.key;
    draw_round_fill(*target.canvas, back_x, key_y, grid.key, grid.key, 10, background, mode);
    draw_round_bevel(*target.canvas, back_x, key_y, static_cast<uint16_t>(grid.key), static_cast<uint16_t>(grid.key), 10,
                     color, color, mode);
    draw_round_fill(*target.canvas, forward_x, key_y, grid.key, grid.key, 10, background, mode);
    draw_round_bevel(*target.canvas, forward_x, key_y, static_cast<uint16_t>(grid.key), static_cast<uint16_t>(grid.key), 10,
                     color, color, mode);
    const int32_t reach = grid.key / 5;
    picker_chevron(*target.canvas, back_x + grid.key / 2, key_y + grid.key / 2, reach, false, color, mode);
    picker_chevron(*target.canvas, forward_x + grid.key / 2, key_y + grid.key / 2, reach, true, color, mode);
    // **And the paginator of the system in the middle**, which is the number of the page being read: the same strip of balls a list has,
    // because it is the same drawing and not a second one (docs/30, docs/92).
    const int32_t strip_x = back_x + grid.key + 6;
    const int32_t strip_w = forward_x - strip_x - 6;
    const int32_t strip_y = key_y + (grid.key - kDotBig) / 2;
    if (strip_w > kDotSmall &&
        !paint_dots(*target.canvas, strip_x, strip_y, strip_w, kDotBig, pages, shown_page, color, background, mode)) {
      const int32_t line_h = picker_line(card.face, scale);
      snprintf(shown, sizeof(shown), "%u / %u", static_cast<unsigned>(shown_page), static_cast<unsigned>(pages));
      const uint16_t taken = font::width(face, shown, scale);
      draw_text(*target.canvas, face, strip_x + (strip_w - static_cast<int32_t>(taken)) / 2,
                strip_y + (kDotBig - line_h) / 2, shown, scale, color, mode);
    }
  }
  mark_box(*target.canvas, target.x, target.y, width, height, mode);
  close_draw(target);
  return true;
}

PickerPages picker_pages(int16_t slot, const char* title, const char* const* labels, uint16_t count, uint16_t index,
                         uint16_t page, uint8_t scale) {
  PickerPages answer = {1, 1, 1};
  if (!live(slot)) return answer;
  if (scale == 0) scale = 1;
  if (scale > 16) scale = 16;
  if (count > kMaxPickerItems) count = kMaxPickerItems;
  const Canvas& card = g_canvases[slot];
  const bool has_title = (title != nullptr && title[0] != '\0');
  const PickerGrid grid = picker_grid(card, has_title, scale, count, labels);
  answer.pages = picker_pages_of(count, static_cast<uint16_t>(grid.per));
  answer.page = picker_page_of(index, page, static_cast<uint16_t>(grid.per), answer.pages);
  answer.rows = static_cast<uint16_t>(grid.per);
  return answer;
}

uint8_t picker_hit(int16_t slot, const char* title, const char* const* labels, uint16_t count, uint16_t page,
                   uint8_t scale, uint16_t x, uint16_t y) {
  if (!live(slot)) return kPickerNothing;
  if (scale == 0) scale = 1;
  if (scale > 16) scale = 16;
  if (count > kMaxPickerItems) count = kMaxPickerItems;
  const Canvas& card = g_canvases[slot];
  const bool has_title = (title != nullptr && title[0] != '\0');
  const PickerGrid grid = picker_grid(card, has_title, scale, count, labels);
  const uint16_t per = static_cast<uint16_t>(grid.per);
  const uint16_t pages = picker_pages_of(count, per);
  const uint16_t shown_page = picker_page_of(0, page, per, pages);
  const int32_t at_x = static_cast<int32_t>(x);
  const int32_t at_y = static_cast<int32_t>(y);
  if (at_x < 0 || at_y < 0 || at_x >= card.width || at_y >= card.height) return kPickerNothing;
  const int32_t inside = grid.pad + grid.frame;
  if (grid.foot_h > 0) {
    const int32_t key_y = card.height - grid.foot_h + kFootRule + 2;
    if (at_y >= key_y && at_y < key_y + grid.key) {
      if (at_x >= inside && at_x < inside + grid.key) return kPickerBack;
      const int32_t forward_x = card.width - inside - grid.key;
      if (at_x >= forward_x && at_x < forward_x + grid.key) return kPickerForward;
      return kPickerNothing;
    }
  }
  if (at_y < grid.title_h) return kPickerNothing;
  const int32_t row = (at_y - grid.title_h) / grid.row_h;
  if (row < 0 || row >= grid.rows) return kPickerNothing;
  const int32_t across = at_x - inside;
  if (across < 0) return kPickerNothing;
  const int32_t cell = across / (grid.cell_w + grid.gap);
  if (cell < 0 || cell >= grid.columns) return kPickerNothing;
  // **The gap between two cells belongs to nobody**: a finger that lands between two values picks none of them (docs/90).
  if (across - cell * (grid.cell_w + grid.gap) >= grid.cell_w) return kPickerNothing;
  const uint16_t on_page = static_cast<uint16_t>(row * grid.columns + cell + 1);
  const uint16_t n = static_cast<uint16_t>((shown_page - 1) * per + on_page);
  if (n > count) return kPickerNothing;
  return static_cast<uint8_t>(on_page);
}

uint8_t menu_hit(int16_t slot, const char* title, const MenuOption* items, uint8_t count, uint8_t scale,
                 uint16_t x, uint16_t y) {
  if (!live(slot)) return 0;
  if (scale == 0) scale = 1;
  if (scale > 16) scale = 16;
  if (count > kMaxMenuOptions) count = kMaxMenuOptions;
  const Canvas& card = g_canvases[slot];
  const bool has_title = (title != nullptr && title[0] != '\0');
  const MenuGrid grid = menu_grid(card, has_title, menu_visible(items, count), scale);
  const int32_t fitted = static_cast<int32_t>(grid.rows) * static_cast<int32_t>(grid.columns);
  const int32_t at_x = static_cast<int32_t>(x);
  const int32_t at_y = static_cast<int32_t>(y);
  for (uint8_t n = 1; n <= count; ++n) {
    const int32_t rank = menu_rank(items, count, n);
    if (rank < 0 || rank >= fitted) continue;
    const MenuBox box = menu_cell(grid, rank);
    if (at_x >= box.x && at_y >= box.y && at_x < box.x + box.w && at_y < box.y + box.h) return n;
  }
  return 0;
}

// ---- a grid of cells: an icon with its name under it, on pages (docs/30, docs/90) ----

namespace {

// **The grid, measured once** (0.200.67): the columns, the room under the foot, the height each cell asks for and the page
// the cursor is on. The paint and the finger ask this, and **the page follows the cursor**: a grid never sits on a page
// where the cell a person is on is not (docs/90).
//
// **A cell is as tall as it needs**, and that is the one thing this control cannot decide alone: a cell the app built says
// its height at `ui.grid_entry` —it measured the name it put inside— and a cell of the kernel takes the lines its name
// needs, with `lines` as the ceiling and zero for the whole text. A row is as tall as the tallest cell in it, so **a page
// is walked and not multiplied**: the rows that fit are the ones that fit, and `pages` is what that walk counted
// (docs/30, docs/90).
struct GridCells {
  int32_t columns;
  int32_t cell_w;
  int32_t icon;
  int32_t pad;
  int32_t footer;
  int32_t room;    // the height the cells have: the grid under its foot
  int32_t page;
  int32_t pages;
  int32_t first;   // the first cell of the page the cursor is on
  int32_t on_page; // how many cells that page holds
  int32_t count;
  uint8_t scale;
  uint8_t lines;   // the ceiling of a name, zero for the whole text
  bool of_the_kernel;
  uint16_t height_of[kMaxGridItems];
};

// **How tall a row is**: the tallest cell of it, and never more than the page it has to fit (docs/30).
int32_t grid_row_h(const GridCells& cells, int32_t first_of_row) {
  int32_t tall = 0;
  for (int32_t k = first_of_row; k < first_of_row + cells.columns && k < cells.count; ++k) {
    if (cells.height_of[k] > tall) tall = cells.height_of[k];
  }
  if (tall > cells.room) tall = cells.room;
  return tall;
}

// **How many rows a name takes in the room it has**, with zero as no ceiling: the break is `row_span`'s, which is the one
// the text boxes use, so a name that goes on under itself breaks where a paragraph would (docs/30, docs/90).
int32_t grid_name_rows(const font::Face& face, const char* text, int32_t room, uint8_t scale, int32_t max_lines) {
  if (text == nullptr || text[0] == '\0' || room <= 0) return 1;
  int32_t rows = 0;
  const char* at = text;
  while (at[0] != '\0' && (max_lines <= 0 || rows < max_lines)) {
    int32_t taken = 0;
    int32_t caret_x = 0;
    bool caret_here = false;
    if (row_span(face, at, room, scale, true, -1, taken, caret_x, caret_here) <= 0) break;
    ++rows;
    at += taken;
    while (at[0] == ' ') ++at;
  }
  return (rows > 0) ? rows : 1;
}

// **The cell `which` of a grid whose cells are the app's** (0.105.0): the children are a list and not an array, so the
// one asked for is walked to. It is the same order the paint places them in (docs/90).
const Canvas* grid_child(const Canvas& grid, int32_t which) {
  int16_t kid = grid.first_child;
  for (int32_t i = 0; i < which && kid != kNoSlot; ++i) kid = g_canvases[kid].next_sibling;
  return (kid == kNoSlot) ? nullptr : &g_canvases[kid];
}

GridCells icon_grid_cells(const Canvas& grid, const GridItem* items, uint8_t count, uint8_t index,
                          uint8_t columns, uint8_t scale, uint8_t lines) {
  // **A grid holds `kMaxGridItems` cells and the list below is that size** (1.1.40): every caller capped the count and this one
  // did not, which means a launcher with forty-nine apps —one more than the ceiling— wrote the ceiling one cell further, on
  // top of `height_of[48]`, and what was found there was the page counter: `on_page` came out zero and **no cell was
  // placed**, which is the blank page the owner saw (docs/30, docs/75, docs/90).
  if (count > kMaxGridItems) count = kMaxGridItems;
  GridCells cells = {};
  const font::Face& face = face_of(grid.face);
  const int32_t width = static_cast<int32_t>(grid.width);
  const int32_t height = static_cast<int32_t>(grid.height);
  const int32_t line_h = static_cast<int32_t>((face.height != 0) ? face.height : font::kGlyphHeight) * scale;
  cells.scale = scale;
  cells.lines = lines;
  cells.pad = (width > 200) ? 10 : 6;
  // **A column is a thing a finger hits**: ninety-six pixels is the narrowest a cell can be and still be one target and not
  // two halves of two (docs/90).
  int32_t columns_now = columns;
  if (columns_now <= 0) {
    columns_now = width / kGridLeastCell;
  }
  if (columns_now < 1) columns_now = 1;
  if (columns_now > 8) columns_now = 8;
  cells.columns = columns_now;
  cells.cell_w = width / columns_now;
  // The box of the mark takes what the cell can hold, and the name goes under it.
  int32_t icon = cells.cell_w - 2 * cells.pad;
  // **Seventy-two pixels is the biggest a mark of a grid is drawn, and it was measured with the owner's own grid**
  // (0.166.1): a hundred and twenty and then ninety-six were tried, and in both the last two of his nine apps came out
  // without a picture while their names were there —the canvases of a page of nine at four bits are a page the heap the
  // emulator builds does not have (docs/75), and a canvas that cannot be made is not drawn and is not said—. The grid
  // got its size from somewhere else: two columns instead of three and a name at thirty-three pixels, so a cell is 250
  // wide with a mark of 72 in the middle of it (docs/30, docs/75, docs/90).
  if (icon > 72) icon = 72;
  if (icon < 24) icon = 24;
  cells.icon = icon;
  // **The band of the foot is the paginator's and not a number of the grid** (0.176.0): thirty-seven is the box the
  // design asks for, so the strip under a grid is the same strip a list has and a `ui.dots` has (docs/30, docs/92).
  // **And the strip is only the ink** (0.187.0): the finger no longer asks where the dots are —the whole box of the grid is
  // the place a swipe turns its page—, so this number is the paint's and of the rows that fit, and nothing else (docs/30).
  cells.footer = grid_footer(height);
  // **The room the cells have is what the foot leaves**, and a grid too short to hold even a mark still gets one row: a
  // control of no rows is a control that says nothing at all (docs/30, docs/90).
  const int32_t under = height - cells.footer;
  cells.room = (under > 0) ? under : (line_h + cells.icon + 16);
  cells.count = count;
  // **The height of every cell, measured once** (0.200.67): the app's cell answers with the height it asked for, and a
  // cell of the kernel with the lines of its own name. The least is the mark and one line, and nothing asks for more than
  // the page it has to fit in —a cell taller than the page would be a page with one cell cut by its own frame—.
  cells.of_the_kernel = (grid.first_child == kNoSlot) && items != nullptr;
  const int32_t name_room = cells.cell_w - 2 * cells.pad;
  const int32_t least = cells.icon + 8 + line_h + 8;
  // **No cell asks for more than the page it has to fit**: the ceiling is the room itself, and a name that would need more
  // rows than that is cut by the frame of the grid —the one place where a name is cut without the three dots, and it is
  // because there is no line left to put them on— (docs/30, docs/90).
  const int32_t most = (cells.room > least) ? cells.room : least;
  for (int32_t i = 0; i < count; ++i) {
    int32_t tall = least;
    if (cells.of_the_kernel) {
      const int32_t rows = grid_name_rows(face, (items[i].label != nullptr) ? items[i].label : "", name_room,
                                          scale, lines);
      tall = cells.icon + 8 + rows * line_h + 8;
    } else if (const Canvas* kid = grid_child(grid, i)) {
      tall = static_cast<int32_t>(kid->fit_h);
      // A cell that says nothing keeps the one line of a name: the app's height wins over this arithmetic and not over
      // the mark inside it, which is the one thing a cell cannot be shorter than (docs/30).
      if (tall < cells.icon + 8) tall = cells.icon + 8;
    }
    if (tall > most) tall = most;
    cells.height_of[i] = static_cast<uint16_t>((tall > 0) ? tall : 0);
  }
  // **The pages, walked row by row**: a row that does not fit opens the next page, and the page the cursor is on is the one
  // whose rows hold it. With cells of different heights a page is not a multiple of a column and a row (0.200.67).
  int32_t wanted = (index > 0) ? (static_cast<int32_t>(index) - 1) : 0;
  bool found = (index == 0);
  int32_t page = 1;
  int32_t pages = 1;
  int32_t used = 0;
  int32_t first_of_page = 0;
  int32_t cursor_page = 1;
  int32_t cursor_first = 0;
  int32_t i = 0;
  while (i < count) {
    const int32_t row_h = grid_row_h(cells, i);
    if (used > 0 && used + row_h > cells.room) {
      ++pages;
      ++page;
      first_of_page = i;
      used = 0;
    }
    if (!found && wanted >= i && wanted < i + cells.columns) {
      cursor_page = page;
      cursor_first = first_of_page;
      found = true;
    }
    used += row_h;
    i += cells.columns;
  }
  if (!found) {
    // A cursor past the last cell sits on the last page, which is the one that is full of nothing.
    cursor_page = pages;
    cursor_first = first_of_page;
  }
  cells.pages = pages;
  cells.page = cursor_page;
  cells.first = cursor_first;
  // **How many cells that page holds**: its rows, until the next one does not fit.
  int32_t holds = 0;
  int32_t taken = 0;
  while (cursor_first + holds < count) {
    const int32_t row_h = grid_row_h(cells, cursor_first + holds);
    if (taken > 0 && taken + row_h > cells.room) break;
    taken += row_h;
    holds += cells.columns;
  }
  if (holds > count - cursor_first) holds = count - cursor_first;
  cells.on_page = (holds > 0) ? holds : 0;
  return cells;
}

// **Where one cell is**, in the frame's own coordinates: the page decides which item it holds and the rows above it decide
// how far down it is —a row is as tall as its tallest cell, so the offset is a walk and not a multiplication (0.200.67).
struct GridBox {
  int32_t x;
  int32_t y;
  int32_t w;
  int32_t h;
};

GridBox icon_grid_box(const GridCells& cells, int32_t which) {
  GridBox box;
  const int32_t row = (cells.columns > 0) ? (which / cells.columns) : 0;
  const int32_t column = (cells.columns > 0) ? (which % cells.columns) : 0;
  box.w = cells.cell_w;
  box.x = column * cells.cell_w;
  int32_t y = 0;
  for (int32_t before = 0; before < row; ++before) {
    y += grid_row_h(cells, cells.first + before * cells.columns);
  }
  box.y = y;
  const int32_t at = cells.first + which;
  box.h = (at >= 0 && at < cells.count) ? static_cast<int32_t>(cells.height_of[at]) : 0;
  return box;
}

}  // namespace

bool icon_grid_draw(int16_t slot, const GridItem* items, uint8_t count, uint8_t index, uint8_t marked,
                    uint8_t columns, uint8_t color, uint8_t dim, uint8_t background, uint8_t scale,
                    bool focused, bool cells_of_the_kernel, uint8_t lines) {
  if (!live(slot) || color > 15 || dim > 15 || background > 15) return false;
  const Canvas& grid = g_canvases[slot];
  const int32_t width = grid.width;
  const int32_t height = grid.height;
  if (width == 0 || height == 0) return true;
  if (scale == 0) scale = 1;
  if (scale > 16) scale = 16;
  // **The cells of a grid of entries are counted in its own tree** (0.105.0): the app wrote no list of names, so the
  // pages the footer says and the cell the dial is on are counted here, and the app does not have to say it twice.
  if (!cells_of_the_kernel) {
    uint8_t kids = 0;
    for (int16_t kid = grid.first_child; kid != kNoSlot && kids < 255; kid = g_canvases[kid].next_sibling) {
      ++kids;
    }
    count = kids;
  }
  if (count > kMaxGridItems) count = kMaxGridItems;
  const DrawTarget target = open_draw(slot);
  if (target.canvas == nullptr) return false;
  const hal::UpdateMode mode = hal::UpdateMode::kDu;
  const font::Face& face = face_of(grid.face);
  const int32_t line_h = static_cast<int32_t>((face.height != 0) ? face.height : font::kGlyphHeight) * scale;
  const GridCells cells = icon_grid_cells(grid, items, count, index, columns, scale, lines);
  // **The cell is paper and the page is paper**: the grid paints its own frame, because a grid is a page and not a band over
  // one (docs/90).
  draw_fill_rect(*target.canvas, static_cast<uint16_t>(target.x), static_cast<uint16_t>(target.y),
                 static_cast<uint16_t>(width), static_cast<uint16_t>(height), background, mode);
  // **The cells of the page are the ones the walk counted** (0.200.67): with cells of different heights a page is not
  // `columns * rows` and the paint, the finger and the swipe have to read the same number.
  const int32_t per_page = cells.on_page;
  // **A name that breaks needs more than one line in the block** (0.200.67): the mark is a glyph and fits in sixty-four
  // bytes, and the name of a cell —two rows, four rows, or the whole name— needs the room a label has (docs/30).
  static char shown[256];
  // **A grid of entries paints no cell**: the cells are controls the app built and they paint themselves; what this
  // control owes is the paper of its page and the footer that says which page it is (0.105.0, docs/90).
  for (int32_t which = cells_of_the_kernel ? cells.first : cells.first + per_page;
       which < cells.first + per_page && which < static_cast<int32_t>(count); ++which) {
    const GridBox box = icon_grid_box(cells, which - cells.first);
    const int32_t x = target.x + box.x;
    const int32_t y = target.y + box.y;
    const int32_t icon_x = x + (box.w - cells.icon) / 2;
    const int32_t icon_y = y + 4;
    const int32_t item = which + 1;
    const bool chosen = (marked == static_cast<uint8_t>(item));
    // **The cell that is chosen is inverted and the cell the dial is on wears the ring**: two signals for two facts, the same
    // rule the calendar follows (docs/90).
    draw_round_fill(*target.canvas, icon_x, icon_y, cells.icon, cells.icon, 10, color, mode);
    draw_round_fill(*target.canvas, icon_x + 2, icon_y + 2, cells.icon - 4, cells.icon - 4, 8,
                    chosen ? color : background, mode);
    const char* mark = (items[which].mark != nullptr) ? items[which].mark : "";
    if (mark[0] != '\0') {
      const uint8_t big = static_cast<uint8_t>((scale + 1 > 16) ? 16 : scale + 1);
      label_text(grid.face, mark, static_cast<uint16_t>(cells.icon - 12), big, shown, sizeof(shown));
      const int32_t taken = static_cast<int32_t>(font::width(face, shown, big));
      const int32_t big_h = static_cast<int32_t>((face.height != 0) ? face.height : font::kGlyphHeight) * big;
      draw_text(*target.canvas, face, icon_x + (cells.icon - taken) / 2, icon_y + (cells.icon - big_h) / 2, shown, big,
                chosen ? background : color, mode);
    }
    // **The name of a cell is one line or as many as the grid says** (0.200.67): with one —the default, and what this
    // control drew until now— the name is a prefix and three dots; with more, it breaks at the last space that fits and goes
    // on under itself, and the last row says with the dots that the name was cut. The block starts where the one line used
    // to start, so a cell with one row of name sits where it always sat (docs/30, docs/90).
    const char* name = (items[which].label != nullptr) ? items[which].label : "";
    const int32_t name_room = box.w - 2 * cells.pad;
    if (cells.lines <= 1) {
      label_text(grid.face, name, static_cast<uint16_t>(name_room), scale, shown, sizeof(shown));
      const int32_t taken = static_cast<int32_t>(font::width(face, shown, scale));
      // **The name is in the ink even when the cell is chosen**: it sits on the paper of the page and not inside the box of the
      // mark, so it does not follow the inversion (docs/90).
      draw_text(*target.canvas, face, x + (box.w - taken) / 2, icon_y + cells.icon + 8, shown, scale, color, mode);
    } else {
      const int32_t rows = wrap_rows(face, name, name_room, scale, cells.lines, shown, sizeof(shown), true);
      const char* row = shown;
      for (int32_t line = 0; line < rows && row[0] != '\0'; ++line) {
        const int32_t taken = static_cast<int32_t>(font::width(face, row, scale));
        draw_text(*target.canvas, face, x + (box.w - taken) / 2, icon_y + cells.icon + 8 + line * line_h, row, scale,
                  color, mode);
        row += strlen(row) + 1;
      }
    }
    if (focused && index == static_cast<uint8_t>(item)) {
      // The ring is the tone of the words, inside the cell and away from its edges, so it does not touch the box above it.
      const int32_t inset = 2;
      draw_frame_thick(*target.canvas, x + inset, y + inset, box.w - 2 * inset, box.h - 2 * inset, 2, color, mode);
    }
  }
  // **The foot of a grid is the paginator of the system** (0.175.0, the owner: *«what is the 1 / 2 there is under the grid? use
  // el paginador Dots … no inventis controls o dibuixs controls falsos»*). It used to be the words `N / M` and two marks
  // drawn to look like arrows —a paginator of its own, the third one in this file— and now it is the same strip the
  // `ui.dots` control and the foot of a list draw: the balls of the paper project threaded on a rod, the page that is read
  // bigger, the lines of marks that close a window too long (docs/30, docs/92). A grid of a thousand cells still says where
  // a person is without a scroll, and it says it with the one drawing of this system that means "page".
  if (cells.footer > 0 && cells.pages > 1) {
    const int32_t band_y = static_cast<int32_t>(height) - cells.footer;
    // **The ball of the band, and a rule of air above it**, the same arithmetic the foot of a list makes (0.174.2): a foot
    // of twenty-eight gives a ball of twenty-four.
    // **The ink of the paginator is the ink of the control's words** (0.176.0, the owner: *«why is it so grey the
    // paginador?»*): it was `dim`, the lighter tone of a secondary word, so the strip under a grid was grey while the same
    // strip under a list was black and the `ui.dots` control was black. One drawing, one tone: `color`, and the `dim` of
    // the control goes on being what it is for (docs/30, docs/92).
    if (!paint_dots(*target.canvas, target.x, target.y + band_y, width, kDotBig, static_cast<uint16_t>(cells.pages),
                    static_cast<uint16_t>(cells.page), color, background, mode)) {
      // **A grid too narrow to draw a strip says the page in words**, which is what a list does and the only honest thing
      // left: a page number is a page number and not a control (docs/30, docs/90).
      char page[16];
      snprintf(page, sizeof(page), "%d / %d", static_cast<int>(cells.page), static_cast<int>(cells.pages));
      const int32_t taken = static_cast<int32_t>(font::width(face, page, scale));
      const int32_t y = band_y + (cells.footer - line_h) / 2;
      draw_text(*target.canvas, face, target.x + (width - taken) / 2, target.y + y, page, scale, color, mode);
    }
  }
  close_draw(target);
  return true;
}

// **Where a cell is**, in the frame of the grid, so a cell can be a control of the app (0.105.0). It is the same
// geometry the paint and the finger use —`icon_grid_cells` and `icon_grid_box`— and zero for a cell that is not on the
// page the grid is on, which is how the bridge knows to put it out of sight (docs/30, docs/90).
bool icon_grid_cell(int16_t slot, uint8_t count, uint8_t index, uint8_t columns, uint8_t scale,
                    uint16_t which, uint16_t& x, uint16_t& y, uint16_t& w, uint16_t& h,
                    uint8_t lines, const GridItem* items) {
  if (!live(slot) || count == 0 || which == 0) return false;
  if (scale == 0) scale = 1;
  if (scale > 16) scale = 16;
  if (count > kMaxGridItems) count = kMaxGridItems;
  // **A cell that is not in the list has no place either** (0.109.1): the page it would be on is not enough, because a
  // grid of eight cells has no ninth and an app that asked for its box would be given one that nobody draws.
  if (which > count) return false;
  const Canvas& grid = g_canvases[slot];
  const GridCells cells = icon_grid_cells(grid, items, count, index, columns, scale, lines);
  if (cells.columns <= 0 || cells.on_page <= 0) return false;
  const int32_t at = static_cast<int32_t>(which) - 1 - cells.first;
  if (at < 0 || at >= cells.on_page) return false;
  const GridBox box = icon_grid_box(cells, at);
  x = static_cast<uint16_t>((box.x > 0) ? box.x : 0);
  y = static_cast<uint16_t>((box.y > 0) ? box.y : 0);
  w = static_cast<uint16_t>((box.w > 0) ? box.w : 0);
  h = static_cast<uint16_t>((box.h > 0) ? box.h : 0);
  return w > 0 && h > 0;
}

// **What a move of the ring costs** (0.177.3): the rectangle of the two cells that wore it and wear it —a paint of a grid
// covers the air between two cells, so the rectangle they span has to be whole cells and this is why the two boxes are
// taken to one— and nothing else. Every move of the dial inside a grid used to ask for the frame of the control, which is
// the page: nine pictures painted again to move a ring from one to the next.
bool icon_grid_ring(int16_t slot, uint8_t count, uint8_t from, uint8_t to, bool cursor_moved, uint8_t columns,
                    uint8_t scale, bool cells_of_the_kernel, uint8_t lines, const GridItem* items) {
  if (!live(slot)) return false;
  if (scale == 0) scale = 1;
  if (scale > 16) scale = 16;
  if (count > kMaxGridItems) count = kMaxGridItems;
  if (count == 0) return false;
  const Canvas& grid = g_canvases[slot];
  if (grid.width == 0 || grid.height == 0) return false;
  // **The page follows the cursor**, so a cursor that walked has to stay on its page: a cell that walked onto another page
  // lays every cell out again and moves the footer, and that is the whole control. **A ring that comes or goes does not
  // move the cursor** —the two numbers are the cell it is on, once with the ring and once without— and asks nothing of the
  // pages; the page it is on is the one in `from` (docs/90).
  const GridCells now = icon_grid_cells(grid, items, count, cursor_moved ? to : from, columns, scale, lines);
  if (cursor_moved) {
    const GridCells was = icon_grid_cells(grid, items, count, from, columns, scale, lines);
    if (was.page != now.page) return false;
  }
  // **A grid of entries paints no cell of its own** (0.105.0): the paper of the page and the footer are what it owes, and
  // neither moves when the ring does —the cells are controls of the app and each one paints its own ring— (docs/30).
  if (!cells_of_the_kernel) return true;
  const int32_t per_page = now.on_page;
  if (per_page <= 0) return false;
  int32_t x0 = grid.width;
  int32_t y0 = grid.height;
  int32_t x1 = 0;
  int32_t y1 = 0;
  const uint8_t pair[2] = {from, to};
  for (uint8_t half = 0; half < 2; ++half) {
    if (pair[half] == 0) continue;
    const int32_t at = static_cast<int32_t>(pair[half]) - 1 - now.first;
    if (at < 0 || at >= per_page) continue;
    const GridBox box = icon_grid_box(now, at);
    if (box.x < x0) x0 = box.x;
    if (box.y < y0) y0 = box.y;
    if (box.x + box.w > x1) x1 = box.x + box.w;
    if (box.y + box.h > y1) y1 = box.y + box.h;
  }
  // Neither cell is on this page: nothing on the glass wore a ring or wears one now.
  if (x1 <= x0 || y1 <= y0) return true;
  return invalidate_rect(slot, static_cast<uint16_t>(x0), static_cast<uint16_t>(y0),
                         static_cast<uint16_t>(x1 - x0), static_cast<uint16_t>(y1 - y0));
}

// **The cell that opens the page `delta` pages away** (0.175.0): what a swipe over a grid turns to. The first cell of the
// page is the one the cursor goes to, because the page of a grid follows the cursor (docs/90) and a page turned with
// nothing on it is a page where the dial has nowhere to stand.
uint8_t icon_grid_page_cell(int16_t slot, uint8_t count, uint8_t index, uint8_t columns, uint8_t scale,
                            int8_t delta, uint8_t lines, const GridItem* items) {
  if (!live(slot) || count == 0 || delta == 0) return 0;
  if (count > kMaxGridItems) count = kMaxGridItems;
  if (scale == 0) scale = 1;
  if (scale > 16) scale = 16;
  const Canvas& grid = g_canvases[slot];
  const GridCells cells = icon_grid_cells(grid, items, count, index, columns, scale, lines);
  const int32_t wanted = cells.page - 1 + delta;
  if (wanted < 0 || wanted >= cells.pages) return 0;
  // **The first cell of that page is walked to** (0.200.67): with cells of different heights a page is not a multiple of a
  // column and a row, so the only honest answer is the one the same walk gives.
  int32_t page = 1;
  int32_t used = 0;
  int32_t first = 0;
  int32_t i = 0;
  while (i < count) {
    const int32_t row_h = grid_row_h(cells, i);
    if (used > 0 && used + row_h > cells.room) {
      ++page;
      first = i;
      used = 0;
    }
    if (page == wanted + 1) break;
    used += row_h;
    i += cells.columns;
  }
  if (page != wanted + 1) return 0;
  return static_cast<uint8_t>(first + 1);
}

uint8_t icon_grid_hit(int16_t slot, const GridItem* items, uint8_t count, uint8_t index, uint8_t columns,
                      uint8_t scale, uint16_t x, uint16_t y, uint8_t lines) {
  if (!live(slot) || count == 0) return 0;
  if (count > kMaxGridItems) count = kMaxGridItems;
  if (scale == 0) scale = 1;
  if (scale > 16) scale = 16;
  const Canvas& grid = g_canvases[slot];
  // **The names are what makes a cell tall** (0.200.67), so the geometry needs them for a grid of names; a grid the app
  // built says its heights in its own tree and does not read them (docs/90).
  const GridCells cells = icon_grid_cells(grid, items, count, index, columns, scale, lines);
  const int32_t at_x = static_cast<int32_t>(x);
  const int32_t at_y = static_cast<int32_t>(y);
  // The footer is no cell: a tap on it is not a tap on the last cell of the page.
  if (cells.footer > 0 && at_y >= static_cast<int32_t>(grid.height) - cells.footer) return 0;
  if (at_x < 0 || at_y < 0) return 0;
  const int32_t column = at_x / cells.cell_w;
  if (column >= cells.columns) return 0;
  // **The row a finger is on is walked** (0.200.67): a cell whose name took one line under a cell whose name took three is a
  // short box on a tall row, and the mark of the row is the row —a finger under the short name is on that cell and not on
  // nothing— (docs/30, docs/90).
  int32_t top = 0;
  int32_t at = 0;
  while (at < cells.on_page) {
    const int32_t row_h = grid_row_h(cells, cells.first + at);
    if (at_y < top + row_h) break;
    top += row_h;
    at += cells.columns;
  }
  if (at >= cells.on_page) return 0;
  const int32_t which = cells.first + at + column;
  if (which < 0 || which >= static_cast<int32_t>(count)) return 0;
  return static_cast<uint8_t>(which + 1);
}

// ---- a band of notifications: the cards and how they are painted (docs/30, docs/90) ----

namespace {

// **The band, measured once**: the height of a card —a title and a text—, how many fit, how many wait and how wide the
// cross is. The paint and the finger ask this, or the cross that is drawn is not the cross that dismisses (docs/90).
struct NotificationBand {
  int32_t card_h;
  int32_t drawn;
  int32_t waiting;
  int32_t close_w;
  int32_t pad;
};

NotificationBand notification_band(const Canvas& band, uint8_t shown, uint16_t total, uint8_t scale) {
  NotificationBand layout = {};
  const font::Face& face = face_of(band.face);
  const int32_t line_h = static_cast<int32_t>((face.height != 0) ? face.height : font::kGlyphHeight) * scale;
  layout.pad = (band.width > 200) ? 12 : 8;
  // **Two lines and the air above and under them**, and never under a finger's height (docs/90).
  layout.card_h = line_h * 2 + 20;
  if (layout.card_h < 56) layout.card_h = 56;
  if (layout.card_h > 200) layout.card_h = 200;
  // The room the `+N` line takes when there is one, which is half a card.
  const int32_t more = (total > shown) ? (line_h + 10) : 0;
  layout.close_w = (band.width > 200) ? 44 : 34;
  int32_t fit = (layout.card_h > 0) ? ((static_cast<int32_t>(band.height) - more) / layout.card_h) : 0;
  if (fit < 1) fit = 1;
  if (fit > static_cast<int32_t>(shown)) fit = shown;
  layout.drawn = fit;
  layout.waiting = static_cast<int32_t>(total) - fit;
  if (layout.waiting < 0) layout.waiting = 0;
  return layout;
}

// **Where a card is**: rank zero is the newest and it sits at the bottom of the frame, because that is the one nearest the
// finger and the one that goes away first (docs/90).
struct NotificationBox {
  int32_t x;
  int32_t y;
  int32_t w;
  int32_t h;
  int32_t close_x;
  int32_t close_w;
};

NotificationBox notification_box(const Canvas& band, const NotificationBand& layout, int32_t rank) {
  NotificationBox box;
  box.w = band.width;
  box.h = layout.card_h;
  box.x = 0;
  box.y = static_cast<int32_t>(band.height) - (rank + 1) * layout.card_h;
  box.close_w = layout.close_w;
  box.close_x = static_cast<int32_t>(band.width) - layout.close_w;
  return box;
}

// **The cross of a card**: two diagonals of the ink tone, and the box it is drawn in is the box that answers the finger.
void notification_cross(Canvas& canvas, int32_t x, int32_t y, int32_t size, uint8_t level, hal::UpdateMode mode) {
  const int32_t inner = size / 3;
  draw_line(canvas, x + inner, y + inner, x + size - inner - 1, y + size - inner - 1, level, mode);
  draw_line(canvas, x + size - inner - 1, y + inner, x + inner, y + size - inner - 1, level, mode);
}

}  // namespace

bool notification_bar_draw(int16_t slot, const Notification* items, uint8_t shown, uint16_t total, uint8_t color,
                           uint8_t dim, uint8_t background, uint8_t border, uint8_t scale, bool focused) {
  if (!live(slot) || color > 15 || dim > 15 || background > 15 || border > 15) return false;
  const Canvas& band = g_canvases[slot];
  const int32_t width = band.width;
  const int32_t height = band.height;
  if (width == 0 || height == 0) return true;
  if (scale == 0) scale = 1;
  if (scale > 16) scale = 16;
  if (items == nullptr || shown == 0 || total == 0) return true;
  if (shown > kMaxNotifications) shown = kMaxNotifications;
  const DrawTarget target = open_draw(slot);
  if (target.canvas == nullptr) return false;
  const hal::UpdateMode mode = hal::UpdateMode::kDu;
  const font::Face& face = face_of(band.face);
  const int32_t line_h = static_cast<int32_t>((face.height != 0) ? face.height : font::kGlyphHeight) * scale;
  const NotificationBand layout = notification_band(band, shown, total, scale);
  static char cut[160];
  // **The `+N` line says how many are waiting**: without it, a notice that did not fit is a notice that has vanished, which
  // is what somebody asked of the old band (docs/90).
  int32_t more_y = 0;
  if (layout.waiting > 0) {
    char more[16];
    snprintf(more, sizeof(more), "+%d", static_cast<int>(layout.waiting));
    more_y = static_cast<int32_t>(band.height) - layout.drawn * layout.card_h - (line_h + 10);
    draw_text(*target.canvas, face, target.x + layout.pad, target.y + more_y + 5, more, scale, dim, mode);
  }
  for (int32_t rank = 0; rank < layout.drawn; ++rank) {
    // The newest is the last of the ones that were given, and the band shows the last ones: a notice that is too old to fit
    // is not on the glass and is counted in the `+N` (docs/90).
    const int32_t which = static_cast<int32_t>(shown) - 1 - rank;
    if (which < 0) break;
    const NotificationBox box = notification_box(band, layout, rank);
    const int32_t y = target.y + box.y;
    const int32_t x = target.x + box.x;
    draw_fill_rect(*target.canvas, static_cast<uint16_t>(x), static_cast<uint16_t>(y), static_cast<uint16_t>(box.w),
                   static_cast<uint16_t>(box.h), background, mode);
    // **The newest card is the one the centre would dismiss**, so it is the one that wears the weight of the focus.
    const bool newest = (rank == 0);
    draw_frame_thick(*target.canvas, x, y, box.w, box.h, (focused && newest) ? 2 : 1,
                     (focused && newest) ? color : border, mode);
    // The line that separates the card from the cross, and the cross itself.
    put_rect(*target.canvas, x + box.close_x, y + 1, 1, box.h - 2, border);
    mark_box(*target.canvas, x + box.close_x, y + 1, 1, box.h - 2, mode);
    notification_cross(*target.canvas, x + box.close_x + (box.close_w - 18) / 2, y + (box.h - 18) / 2, 18, color, mode);
    label_text(band.face, (items[which].title != nullptr) ? items[which].title : "",
               static_cast<uint16_t>(box.close_x - 2 * layout.pad), scale, cut, sizeof(cut));
    const int32_t top = y + 8;
    draw_text(*target.canvas, face, x + layout.pad, top, cut, scale, color, mode);
    const uint8_t small = static_cast<uint8_t>((scale > 1) ? scale - 1 : 1);
    const int32_t small_h = static_cast<int32_t>((face.height != 0) ? face.height : font::kGlyphHeight) * small;
    label_text(band.face, (items[which].text != nullptr) ? items[which].text : "",
               static_cast<uint16_t>(box.close_x - 2 * layout.pad), small, cut, sizeof(cut));
    draw_text(*target.canvas, face, x + layout.pad, top + line_h + 2, cut, small, dim, mode);
    (void)small_h;
  }
  close_draw(target);
  return true;
}

uint8_t notification_bar_card_at(int16_t slot, uint8_t shown, uint16_t total, uint8_t scale, uint16_t x, uint16_t y) {
  if (!live(slot) || shown == 0 || total == 0) return 0;
  if (shown > kMaxNotifications) shown = kMaxNotifications;
  if (scale == 0) scale = 1;
  if (scale > 16) scale = 16;
  const Canvas& band = g_canvases[slot];
  const NotificationBand layout = notification_band(band, shown, total, scale);
  const int32_t at_y = static_cast<int32_t>(y);
  for (int32_t rank = 0; rank < layout.drawn; ++rank) {
    const NotificationBox box = notification_box(band, layout, rank);
    if (at_y >= box.y && at_y < box.y + box.h && static_cast<int32_t>(x) >= box.x &&
        static_cast<int32_t>(x) < box.x + box.w) {
      return static_cast<uint8_t>(rank + 1);
    }
  }
  return 0;
}

bool notification_bar_close_at(int16_t slot, uint8_t shown, uint16_t total, uint8_t scale, uint16_t x, uint16_t y) {
  if (!live(slot) || shown == 0 || total == 0) return false;
  if (shown > kMaxNotifications) shown = kMaxNotifications;
  if (scale == 0) scale = 1;
  if (scale > 16) scale = 16;
  const Canvas& band = g_canvases[slot];
  const NotificationBand layout = notification_band(band, shown, total, scale);
  const int32_t at_y = static_cast<int32_t>(y);
  for (int32_t rank = 0; rank < layout.drawn; ++rank) {
    const NotificationBox box = notification_box(band, layout, rank);
    if (at_y >= box.y && at_y < box.y + box.h && static_cast<int32_t>(x) >= box.close_x &&
        static_cast<int32_t>(x) < box.x + box.w) {
      return true;
    }
  }
  return false;
}

// ---- a selector: a field that is chosen and not typed (docs/30, docs/90) ----

namespace {

// **The column of the triangle**: a fixed wide-enough target on the right of the field, and the triangle is nine rows of
// two pixels less each one. It is the door, and it is the only part of the field that changes when the list is open
// (docs/90).
const int32_t kSelectorMark = 34;
const int32_t kSelectorTriangle = 9;
const int32_t kSelectorPad = 12;

}  // namespace

bool selector_draw(int16_t slot, const char* label, const char* value, bool choosing, uint8_t color, uint8_t dim,
                   uint8_t background, uint8_t border, uint8_t scale, bool focused) {
  if (!live(slot) || color > 15 || dim > 15 || background > 15 || border > 15) return false;
  const Canvas& field = g_canvases[slot];
  const int32_t width = field.width;
  const int32_t height = field.height;
  if (width == 0 || height == 0) return true;
  if (scale == 0) scale = 1;
  if (scale > 16) scale = 16;
  const DrawTarget target = open_draw(slot);
  if (target.canvas == nullptr) return false;
  const hal::UpdateMode mode = hal::UpdateMode::kDu;
  const font::Face& face = face_of(field.face);
  // **The frame is a hairline and the field is paper**: this is a place with a value in it and not a button, and the one
  // thing that would make it look like something to press is weight (docs/90).
  draw_fill_rect(*target.canvas, static_cast<uint16_t>(target.x), static_cast<uint16_t>(target.y),
                 static_cast<uint16_t>(width), static_cast<uint16_t>(height), background, mode);
  const int32_t thick = focused ? 2 : 1;
  draw_frame_thick(*target.canvas, target.x, target.y, width, height, thick, focused ? color : border, mode);
  // The column of the triangle, and its line in the border tone: it says where the field ends and where the door is.
  const int32_t mark_w = (width > kSelectorMark) ? kSelectorMark : width / 3;
  const int32_t mark_x = target.x + width - mark_w;
  put_rect(*target.canvas, mark_x, target.y + thick, 1, height - 2 * thick, border);
  mark_box(*target.canvas, mark_x, target.y + thick, 1, height - 2 * thick, mode);
  if (choosing) {
    // **An open field is paper and only its column goes to ink**: the field that goes dark from end to end reads as the
    // page going dark, which is what the owner said of the old one (docs/90).
    put_rect(*target.canvas, mark_x + 1, target.y + thick, mark_w - thick - 1, height - 2 * thick, color);
    mark_box(*target.canvas, mark_x + 1, target.y + thick, mark_w - thick - 1, height - 2 * thick, mode);
  }
  const int32_t centre_x = mark_x + mark_w / 2;
  const int32_t centre_y = target.y + height / 2;
  for (int32_t i = 0; i < kSelectorTriangle; ++i) {
    const int32_t run = (kSelectorTriangle - i) * 2;
    put_rect(*target.canvas, centre_x - run / 2, centre_y - kSelectorTriangle / 2 + i, run, 1,
             choosing ? background : color);
  }
  mark_box(*target.canvas, centre_x - kSelectorTriangle, centre_y - kSelectorTriangle / 2, kSelectorTriangle * 2,
           kSelectorTriangle, mode);
  // **The question in the dim tone and at the small size, the answer in the ink**: two faces and not a third colour, which
  // is what keeps this a two-tone control that a `Du` pass can serve (docs/90).
  static char shown[192];
  int32_t x = target.x + kSelectorPad + thick;
  int32_t room = (mark_x - 1) - x - kSelectorPad;
  if (room <= 0) {
    close_draw(target);
    return true;
  }
  const uint8_t small = static_cast<uint8_t>((scale > 1) ? scale - 1 : 1);
  // **What a person has come to read is the answer, and the question moves aside** (0.200.66, the owner: *«in Settings→Clock→Year you do not
  // see the year… they all show 20…»*): the label was given **half the field** before the value was measured, and the value —which goes
  // bigger and was the thing being looked at— kept what was left and came out cut with ellipsis: `2026` read as
  // `20...` in a row of half a page. Now the value is measured first and what gets shortened is the name of the field; if even so it does not fit
  // —a long value in a narrow field—, **the value steps down before being cut**, because four figures with ellipsis are not
  // four figures (docs/30, docs/90, docs/92).
  const char* answer = (value != nullptr) ? value : "";
  // **The name of the field and the answer both have to fit, and neither is cut if it can be helped** (0.200.66, the owner: *«they all show
  // 20…»* and *«the same happens in timezone»*): before, the name kept **half the field** before anybody measured the value, and
  // the value —which is what a person has come to look at— came out `20...`; later, reserving the whole place for the value left the
  // name as `Mo...`. What is done now is to try the pairs of steps from big to small until both fit, first with the
  // value at its step and the name at whatever is needed, and only if there is no way is the value stepped down. The ellipsis is left for the
  // last case, which with these words never arrives (docs/30, docs/90, docs/92).
  const bool there_is_a_name = (label != nullptr && label[0] != '\0');
  uint8_t answer_scale = scale;
  uint8_t label_scale = small;
  if (there_is_a_name) {
    bool both_fit = false;
    for (uint8_t a = scale; a >= 1 && !both_fit; --a) {
      const int32_t need = static_cast<int32_t>(font::width(face, answer, a));
      int32_t label_room_now = room - need - ((need > 0) ? kSelectorPad : 0);
      if (label_room_now < 0) label_room_now = 0;
      for (uint8_t l = small; l >= 1; --l) {
        answer_scale = a;
        label_scale = l;
        if (static_cast<int32_t>(font::width(face, label, l)) <= label_room_now) {
          both_fit = true;
          break;
        }
      }
    }
  }
  const int32_t label_w = there_is_a_name ? static_cast<int32_t>(font::width(face, label, label_scale)) : 0;
  const int32_t label_h = static_cast<int32_t>((face.height != 0) ? face.height : font::kGlyphHeight) * label_scale;
  if (there_is_a_name) {
    label_text(field.face, label, static_cast<uint16_t>(room), label_scale, shown, sizeof(shown));
    const int32_t taken = static_cast<int32_t>(font::width(face, shown, label_scale));
    draw_text(*target.canvas, face, x, target.y + (height - label_h) / 2, shown, label_scale, dim, mode);
    (void)label_w;
    x += taken + kSelectorPad;
    room -= taken + kSelectorPad;
  }
  if (room > 0) {
    label_text(field.face, answer, static_cast<uint16_t>(room), answer_scale, shown, sizeof(shown));
    const int32_t answer_h = static_cast<int32_t>((face.height != 0) ? face.height : font::kGlyphHeight) * answer_scale;
    draw_text(*target.canvas, face, x, target.y + (height - answer_h) / 2, shown, answer_scale, color, mode);
  }
  close_draw(target);
  return true;
}

// ---- a bar of menus: the titles and the one that is unfolded (docs/30, docs/90) ----

namespace {

// **The room a tick takes in an entry**: reserved for every row and not only for the ones that have a box, or the
// words of a menu would not line up in a column (docs/90).
const int32_t kMenuBarCheckRoom = 26;
const int32_t kMenuBarBox = 18;
const int32_t kMenuBarSeparatorRoom = 18;
const int32_t kMenuBarLeastRow = 52;

// **The row and the menu of a bar, in one place**: the width of every word, where the unfolded menu hangs and how tall
// its rows come out. The paint and the finger ask this and not two arithmetics (docs/90).
struct MenuBarGrid {
  int32_t bar_h;
  int32_t line;
  int32_t pad;
  int32_t title_x[kMaxMenuBarTitles];
  int32_t title_w[kMaxMenuBarTitles];
  int32_t menu_x;
  int32_t menu_y;
  int32_t menu_w;
  int32_t row_h;
};

int32_t menu_bar_line_h(const Canvas& bar, uint8_t scale) {
  const font::Face& face = face_of(bar.face);
  return static_cast<int32_t>((face.height != 0) ? face.height : font::kGlyphHeight) * scale;
}

MenuBarGrid menu_bar_grid(const Canvas& bar, const MenuBarTitle* titles, uint8_t count, uint8_t open,
                          uint16_t bar_height, uint8_t scale) {
  MenuBarGrid grid = {};
  const font::Face& face = face_of(bar.face);
  const int32_t width = static_cast<int32_t>(bar.width);
  const int32_t line_h = menu_bar_line_h(bar, scale);
  grid.line = 2;
  grid.pad = (width > 200) ? 12 : 8;
  // **A word of the bar is a thing a finger presses**, so the row is never under forty-four pixels and never under the
  // word it says (docs/90).
  int32_t bar_h = bar_height;
  if (bar_h < line_h + 16) bar_h = line_h + 16;
  if (bar_h < 44) bar_h = 44;
  grid.bar_h = bar_h;
  grid.row_h = line_h + 18;
  if (grid.row_h < kMenuBarLeastRow) grid.row_h = kMenuBarLeastRow;
  if (count > kMaxMenuBarTitles) count = kMaxMenuBarTitles;
  // Every word takes its width and the air of its own sides, and when they do not fit they share the row in equal
  // columns: a word with the end cut off is a word nobody reads (docs/90).
  int32_t total = 0;
  for (uint8_t i = 0; i < count; ++i) {
    const char* label = (titles[i].label != nullptr) ? titles[i].label : "";
    grid.title_w[i] = static_cast<int32_t>(font::width(face, label, scale)) + 2 * grid.pad;
    total += grid.title_w[i];
  }
  if (total > width && count > 0) {
    const int32_t even = width / count;
    for (uint8_t i = 0; i < count; ++i) grid.title_w[i] = even;
  }
  int32_t at = 0;
  for (uint8_t i = 0; i < count; ++i) {
    grid.title_x[i] = at;
    at += grid.title_w[i];
  }
  // **The menu hangs from the left of its word**, so the words of the menu and the word above them start in the same
  // column, and it moves back inside the frame when that word is one of the last ones (docs/90).
  if (open >= 1 && open <= count) {
    const MenuBarTitle& title = titles[open - 1];
    int32_t widest = 0;
    for (uint8_t i = 0; i < title.count; ++i) {
      if (title.entries[i].separator) continue;
      const char* label = (title.entries[i].label != nullptr) ? title.entries[i].label : "";
      const int32_t one = static_cast<int32_t>(font::width(face, label, scale)) + 2 * grid.pad + kMenuBarCheckRoom;
      if (one > widest) widest = one;
    }
    int32_t menu_w = (widest > 200) ? widest : 200;
    if (menu_w > width) menu_w = width;
    int32_t menu_x = grid.title_x[open - 1];
    if (menu_x + menu_w > width) menu_x = width - menu_w;
    if (menu_x < 0) menu_x = 0;
    grid.menu_x = menu_x;
    grid.menu_y = grid.bar_h + grid.line;
    grid.menu_w = menu_w;
  }
  return grid;
}

// **How tall the menu of a bar is**: a row for every entry and a short one for every line between two of them, which
// is what the drawing and the finger need to know before either of them walks it (docs/90).
int32_t menu_bar_height_of(const MenuBarTitle& title, int32_t row_h) {
  int32_t total = 0;
  for (uint8_t i = 0; i < title.count; ++i) {
    total += title.entries[i].separator ? kMenuBarSeparatorRoom : row_h;
  }
  return total + 4;
}

}  // namespace

bool menu_bar_draw(int16_t slot, const MenuBarTitle* titles, uint8_t count, uint8_t open, uint8_t index,
                   uint16_t bar_height, uint8_t color, uint8_t dim, uint8_t background, uint8_t scale,
                   bool focused) {
  if (!live(slot) || color > 15 || dim > 15 || background > 15) return false;
  const Canvas& bar = g_canvases[slot];
  const int32_t width = bar.width;
  const int32_t height = bar.height;
  if (width == 0 || height == 0) return true;
  if (scale == 0) scale = 1;
  if (scale > 16) scale = 16;
  if (titles == nullptr || count == 0) return true;
  if (count > kMaxMenuBarTitles) count = kMaxMenuBarTitles;
  const DrawTarget target = open_draw(slot);
  if (target.canvas == nullptr) return false;
  const hal::UpdateMode mode = hal::UpdateMode::kDu;
  const font::Face& face = face_of(bar.face);
  const MenuBarGrid grid = menu_bar_grid(bar, titles, count, open, bar_height, scale);
  const int32_t line_h = menu_bar_line_h(bar, scale);
  static char shown[192];
  // **Only the row and the unfolded menu are painted**: the rest of the frame is the page's, and a bar that filled its
  // whole frame would be a bar that erased what the app drew under it. That is why a bar can be given the height of the
  // page: it uses the room only when a menu is open (docs/90).
  draw_fill_rect(*target.canvas, static_cast<uint16_t>(target.x), static_cast<uint16_t>(target.y),
                 static_cast<uint16_t>(width), static_cast<uint16_t>(grid.bar_h), background, mode);
  put_rect(*target.canvas, target.x, target.y + grid.bar_h, width, grid.line, color);
  mark_box(*target.canvas, target.x, target.y, width, grid.bar_h + grid.line, mode);
  if (focused) {
    // **The row says it has the dial** with a frame of two pixels: the same signal a control with the focus wears, and
    // only while nothing is open, because with a menu open it is the entries that take the arrows (docs/90).
    if (open == 0) {
      draw_frame_thick(*target.canvas, target.x, target.y, width, grid.bar_h, 2, color, mode);
    }
  }
  for (uint8_t i = 0; i < count; ++i) {
    const char* label = (titles[i].label != nullptr) ? titles[i].label : "";
    const bool is_open = (open == static_cast<uint8_t>(i + 1));
    const int32_t x = target.x + grid.title_x[i];
    if (is_open) {
      // **The word whose menu is down is inverted**: on this glass the one thing a person has to know is which menu is
      // the one they are reading (docs/90).
      draw_fill_rect(*target.canvas, static_cast<uint16_t>(x), static_cast<uint16_t>(target.y),
                     static_cast<uint16_t>(grid.title_w[i]), static_cast<uint16_t>(grid.bar_h), color, mode);
    }
    label_text(bar.face, label, static_cast<uint16_t>(grid.title_w[i] - 2 * grid.pad), scale, shown, sizeof(shown));
    const int32_t taken = static_cast<int32_t>(font::width(face, shown, scale));
    draw_text(*target.canvas, face, x + (grid.title_w[i] - taken) / 2,
              target.y + (grid.bar_h - line_h) / 2, shown, scale, is_open ? background : color, mode);
  }
  if (open < 1 || open > count) {
    close_draw(target);
    return true;
  }
  const MenuBarTitle& title = titles[open - 1];
  const int32_t menu_h = menu_bar_height_of(title, grid.row_h);
  const int32_t menu_x = target.x + grid.menu_x;
  const int32_t menu_y = target.y + grid.menu_y;
  // **The rectangle of the drop-down, remembered by whoever has to give it back to paper** (0.192.39): a bar of menus paints its card straight
  // into the page —it has no buffer of its own— which means that when the drop-down folds what was under it does not come back alone. The
  // rectangle is saved here, which is the only place that knows it, and `menu_bar_hole` turns it back to paper when the menu folds (docs/30, docs/90).
  g_bar_card.slot = slot;
  g_bar_card.x = static_cast<uint16_t>((target.x + grid.menu_x > 0) ? (target.x + grid.menu_x) : 0);
  g_bar_card.y = static_cast<uint16_t>((target.y + grid.menu_y > 0) ? (target.y + grid.menu_y) : 0);
  g_bar_card.w = static_cast<uint16_t>(grid.menu_w);
  g_bar_card.h = static_cast<uint16_t>((menu_h > 0) ? menu_h : 0);
  // **The unfolded menu is a card of the system and not a box with a hairline** (docs/92): the paper project's
  // `Modal::drawCard()` —paper inside, **twelve pixels of corner and three rings of one pixel**—, because a dropdown of
  // a bar is the same thing as the card of a modal: a white sheet over the app. One pixel of frame on this panel reads
  // as a grey and ragged line, and the owner of the paper project said it in as many words.
  int32_t radius = 12;
  const int32_t most = ((grid.menu_w < menu_h) ? grid.menu_w : menu_h) / 3;
  if (radius > most) radius = most;
  // **The paper of the card is a wash and the ink over it is cheap** (0.189.9): the card covers whatever the app had
  // under it, and a `du` keeps an eighth of the ink it finds, so a menu over a page of letters came out as a white
  // sheet with the words of the page showing through it —the editor's `File` on the emulator—. The paper goes down with
  // the same quality the hole of a card that goes away uses, and the rings and the words over it with the cheap pass
  // (docs/30, docs/50, docs/90).
  draw_round_fill(*target.canvas, menu_x, menu_y, grid.menu_w, menu_h, radius, background, hal::UpdateMode::kGl16,
                  /*named=*/true);
  for (int32_t i = 0; i < 3; ++i) {
    if (grid.menu_w - 2 * i < 2 || menu_h - 2 * i < 2) break;
    const int32_t r = (radius > i) ? (radius - i) : 1;
    draw_round_bevel(*target.canvas, menu_x + i, menu_y + i, static_cast<uint16_t>(grid.menu_w - 2 * i),
                     static_cast<uint16_t>(menu_h - 2 * i), r, color, color, mode);
  }
  int32_t y = menu_y + 2;
  for (uint8_t i = 0; i < title.count; ++i) {
    const MenuBarEntry& entry = title.entries[i];
    if (entry.separator) {
      // **A line between two entries is not a row a finger presses**: it has its own air and the finger goes past it
      // (docs/90).
      put_rect(*target.canvas, menu_x + grid.pad, y + kMenuBarSeparatorRoom / 2, grid.menu_w - 2 * grid.pad, 2, color);
      mark_box(*target.canvas, menu_x + grid.pad, y + kMenuBarSeparatorRoom / 2, grid.menu_w - 2 * grid.pad, 2, mode);
      y += kMenuBarSeparatorRoom;
      continue;
    }
    const bool hot = focused && index == static_cast<uint8_t>(i + 1);
    // **The entry the dial is on goes inverted —the whole row in ink and the word in paper—**, which is the same signal
    // a chosen button gives and the only one that says "this is the one that will answer" on a glass of two
    // and a half tones (the paper project's `MenuBar::draw`, docs/92). A ring round a white row says much less, and it
    // is what this control had before.
    if (hot) {
      draw_fill_rect(*target.canvas, static_cast<uint16_t>(menu_x + 3), static_cast<uint16_t>(y),
                     static_cast<uint16_t>(grid.menu_w - 6), static_cast<uint16_t>(grid.row_h), color, mode);
    }
    const uint8_t entry_ink = hot ? background : (entry.enabled ? color : dim);
    const uint8_t box_ink = hot ? background : color;
    const int32_t box_x = menu_x + grid.pad;
    const int32_t box_y = y + (grid.row_h - kMenuBarBox) / 2;
    if (entry.checkable) {
      // **A setting keeps its box when it is off**: the empty square is what tells a switch from a command, and the
      // tick in its middle is the one level of ink that says "this one is on" (docs/90). **And on an inverted row the
      // box and the tick are paper**, or they would be ink on ink.
      // **And the cell is also the clipart** (0.189.91, docs/50): `U+F0C8 SQUARE` when the setting is off and `U+F14A
      // CHECK-SQUARE` when it is on, at the eighteen pixels of the box —the two tables come from the same tool as the
      // switch of a page and the kernel only chooses which one it puts—. A menu row has no room for a capsule, and a
      // tick in a square is what a menu of this world has always used for a setting (docs/90).
      const int32_t mark_x = box_x + (kMenuBarBox - static_cast<int32_t>(toggle_mark::art::kMenuW)) / 2;
      draw_bits(*target.canvas, mark_x, box_y, toggle_mark::art::kMenuW, toggle_mark::art::kMenuH,
                entry.checked ? toggle_mark::art::kMenuOnBits : toggle_mark::art::kMenuOffBits, box_ink);
    }
    // **An entry that cannot be used now is the dim tone and not a third colour**: the ink is all the levels a control
    // may spend on "no", and its row is still there so the menu does not change size when it comes back (docs/90).
    label_text(bar.face, (entry.label != nullptr) ? entry.label : "",
               static_cast<uint16_t>(grid.menu_w - 2 * grid.pad - kMenuBarCheckRoom), scale, shown, sizeof(shown));
    draw_text(*target.canvas, face, box_x + kMenuBarCheckRoom, y + (grid.row_h - line_h) / 2, shown, scale, entry_ink,
              mode);
    y += grid.row_h;
  }
  close_draw(target);
  return true;
}

uint8_t menu_bar_title_at(int16_t slot, const MenuBarTitle* titles, uint8_t count, uint16_t bar_height,
                          uint8_t scale, uint16_t x, uint16_t y) {
  if (!live(slot) || titles == nullptr || count == 0) return 0;
  if (count > kMaxMenuBarTitles) count = kMaxMenuBarTitles;
  if (scale == 0) scale = 1;
  if (scale > 16) scale = 16;
  const Canvas& bar = g_canvases[slot];
  const MenuBarGrid grid = menu_bar_grid(bar, titles, count, 0, bar_height, scale);
  if (static_cast<int32_t>(y) >= grid.bar_h) return 0;
  for (uint8_t i = 0; i < count; ++i) {
    if (static_cast<int32_t>(x) >= grid.title_x[i] &&
        static_cast<int32_t>(x) < grid.title_x[i] + grid.title_w[i]) {
      return static_cast<uint8_t>(i + 1);
    }
  }
  return 0;
}

uint8_t menu_bar_entry_at(int16_t slot, const MenuBarTitle* titles, uint8_t count, uint8_t open,
                          uint16_t bar_height, uint8_t scale, uint16_t x, uint16_t y) {
  if (!live(slot) || titles == nullptr || count == 0) return 0;
  if (count > kMaxMenuBarTitles) count = kMaxMenuBarTitles;
  if (open < 1 || open > count) return 0;
  if (scale == 0) scale = 1;
  if (scale > 16) scale = 16;
  const Canvas& bar = g_canvases[slot];
  const MenuBarGrid grid = menu_bar_grid(bar, titles, count, open, bar_height, scale);
  const int32_t at_x = static_cast<int32_t>(x) - grid.menu_x;
  const int32_t at_y = static_cast<int32_t>(y) - grid.menu_y;
  if (at_x < 0 || at_x >= grid.menu_w || at_y < 0) return 0;
  const MenuBarTitle& title = titles[open - 1];
  int32_t row_y = 2;
  for (uint8_t i = 0; i < title.count; ++i) {
    const int32_t row_h = title.entries[i].separator ? kMenuBarSeparatorRoom : grid.row_h;
    if (at_y >= row_y && at_y < row_y + row_h) {
      return title.entries[i].separator ? 0 : static_cast<uint8_t>(i + 1);
    }
    row_y += row_h;
  }
  return 0;
}

// ---- the keyboard: the band of the system at the bottom of the view (docs/90) ----

namespace {

// **What a key does**: a letter, or one of the five that are not a letter. There is no empty cell in a
// layout any more —the old one walked over blanks, and half a keyboard of blanks is a keyboard that looks
// broken— (docs/90).
enum class KeyAction : uint8_t { kChar, kCaps, kBack, kSpace, kEnter, kMode };

// **A key is a label and a share of its row**: `span` counts in twentieths of the width of the view, so a
// letter is two (a tenth, the unit a finger is measured in), the bar of the space is twelve (six tenths),
// and shift and enter are three. A label that is empty is a key drawn with an icon (docs/90).
struct KeyDef {
  const char* label;
  KeyAction action;
  uint8_t span;
};

// **A row is a staggered list of keys**: `indent` is the air before the first one, in the same twentieths,
// which is what makes the row of `a` sit half a key to the right of the row of `q` instead of in a grid
// nobody types in (docs/90).
struct RowDef {
  const KeyDef* keys;
  uint8_t count;
  uint8_t indent;
};

struct LayoutDef {
  const RowDef* rows;
  uint8_t count;
};

const KeyDef kQwertyRow0[] = {
    {"q", KeyAction::kChar, 2}, {"w", KeyAction::kChar, 2}, {"e", KeyAction::kChar, 2},
    {"r", KeyAction::kChar, 2}, {"t", KeyAction::kChar, 2}, {"y", KeyAction::kChar, 2},
    {"u", KeyAction::kChar, 2}, {"i", KeyAction::kChar, 2}, {"o", KeyAction::kChar, 2},
    {"p", KeyAction::kChar, 2},
};
const KeyDef kQwertyRow1[] = {
    {"a", KeyAction::kChar, 2}, {"s", KeyAction::kChar, 2}, {"d", KeyAction::kChar, 2},
    {"f", KeyAction::kChar, 2}, {"g", KeyAction::kChar, 2}, {"h", KeyAction::kChar, 2},
    {"j", KeyAction::kChar, 2}, {"k", KeyAction::kChar, 2}, {"l", KeyAction::kChar, 2},
};
const KeyDef kQwertyRow2[] = {
    {"MAY", KeyAction::kCaps, 3}, {"z", KeyAction::kChar, 2}, {"x", KeyAction::kChar, 2},
    {"c", KeyAction::kChar, 2}, {"v", KeyAction::kChar, 2}, {"b", KeyAction::kChar, 2},
    {"n", KeyAction::kChar, 2}, {"m", KeyAction::kChar, 2}, {"", KeyAction::kBack, 3},
};
const KeyDef kQwertyRow3[] = {
    {"123", KeyAction::kMode, 3}, {" ", KeyAction::kSpace, 12}, {".", KeyAction::kChar, 2},
    {"", KeyAction::kEnter, 3},
};

// **AZERTY is the second keyboard**, and the one the class was built for: the letters are not where a QWERTY
// puts them —the `a` and the `q` are the first of their rows, the `z` and the `w` are the other way round— and the
// capitals key says `MAJ` instead of `MAY`. Everything else, the digits, the space, the enter and the dial, is the
// common behaviour of the parent (0.93.0, docs/30, docs/90).
const KeyDef kAzertyRow0[] = {
    {"a", KeyAction::kChar, 2}, {"z", KeyAction::kChar, 2}, {"e", KeyAction::kChar, 2},
    {"r", KeyAction::kChar, 2}, {"t", KeyAction::kChar, 2}, {"y", KeyAction::kChar, 2},
    {"u", KeyAction::kChar, 2}, {"i", KeyAction::kChar, 2}, {"o", KeyAction::kChar, 2},
    {"p", KeyAction::kChar, 2},
};
const KeyDef kAzertyRow1[] = {
    {"q", KeyAction::kChar, 2}, {"s", KeyAction::kChar, 2}, {"d", KeyAction::kChar, 2},
    {"f", KeyAction::kChar, 2}, {"g", KeyAction::kChar, 2}, {"h", KeyAction::kChar, 2},
    {"j", KeyAction::kChar, 2}, {"k", KeyAction::kChar, 2}, {"l", KeyAction::kChar, 2},
    {"m", KeyAction::kChar, 2},
};
const KeyDef kAzertyRow2[] = {
    {"MAJ", KeyAction::kCaps, 3}, {"w", KeyAction::kChar, 2}, {"x", KeyAction::kChar, 2},
    {"c", KeyAction::kChar, 2}, {"v", KeyAction::kChar, 2}, {"b", KeyAction::kChar, 2},
    {"n", KeyAction::kChar, 2}, {"", KeyAction::kBack, 4},
};

const KeyDef kNumericRow0[] = {
    {"1", KeyAction::kChar, 2}, {"2", KeyAction::kChar, 2}, {"3", KeyAction::kChar, 2},
    {"4", KeyAction::kChar, 2}, {"5", KeyAction::kChar, 2}, {"6", KeyAction::kChar, 2},
    {"7", KeyAction::kChar, 2}, {"8", KeyAction::kChar, 2}, {"9", KeyAction::kChar, 2},
    {"0", KeyAction::kChar, 2},
};
const KeyDef kNumericRow1[] = {
    {"-", KeyAction::kChar, 2}, {"/", KeyAction::kChar, 2}, {":", KeyAction::kChar, 2},
    {";", KeyAction::kChar, 2}, {"(", KeyAction::kChar, 2}, {")", KeyAction::kChar, 2},
    {"@", KeyAction::kChar, 2}, {"\"", KeyAction::kChar, 2}, {"&", KeyAction::kChar, 2},
    {"%", KeyAction::kChar, 2},
};
const KeyDef kNumericRow2[] = {
    {".", KeyAction::kChar, 2}, {",", KeyAction::kChar, 2}, {"+", KeyAction::kChar, 2},
    {"=", KeyAction::kChar, 2}, {"*", KeyAction::kChar, 2}, {"#", KeyAction::kChar, 2},
    {"?", KeyAction::kChar, 2}, {"!", KeyAction::kChar, 2}, {"'", KeyAction::kChar, 2},
    {"~", KeyAction::kChar, 2},
};
const KeyDef kNumericRow3[] = {
    {"ABC", KeyAction::kMode, 3}, {"", KeyAction::kBack, 3}, {" ", KeyAction::kSpace, 11},
    {"", KeyAction::kEnter, 3},
};

const RowDef kQwertyRows[] = {{kQwertyRow0, 10, 0}, {kQwertyRow1, 9, 1}, {kQwertyRow2, 9, 0}, {kQwertyRow3, 4, 0}};
const RowDef kAzertyRows[] = {{kAzertyRow0, 10, 0}, {kAzertyRow1, 10, 0}, {kAzertyRow2, 8, 1}, {kQwertyRow3, 4, 0}};
// **Four rows in both alphabets**: the band of the keyboard is a piece of the page an app lays itself out around, so
// one that changes height when the digits come would move everything above it —and the strip it left behind would be
// the old row nobody painted over— (found on the emulator, 4/11, docs/90).
const RowDef kNumericRows[] = {
    {kNumericRow0, 10, 0}, {kNumericRow1, 10, 0}, {kNumericRow2, 10, 0}, {kNumericRow3, 4, 0}};

const LayoutDef kQwertyLayout = {kQwertyRows, 4};
const LayoutDef kAzertyLayout = {kAzertyRows, 4};
const LayoutDef kNumericLayout = {kNumericRows, 4};

// **The whole of a row is twenty twentieths, which is the width of the page**: a row that adds up to more runs past the
// right edge and is cut there, and one that adds up to less leaves air. The air is what the row of `a` wants —one unit
// at each end, half a key of it, is what makes a staggered keyboard read as one— and a finger that lands on it is the
// keyboard's and presses nothing, which is what `keyboard_touch` answers (0.88.16, docs/90).
const uint8_t kRowUnits = 20;

// **The keys keep the margin of the glass** (12 px, the paper project's `edgeMargin`): the panel of this board reads a
// finger imprecisely near a border, and a key that sits on one is a key of which half the presses land on nothing (the
// owner of the paper project, 30/10: *«as a rule you must not put buttons near the edges»*). **The strip itself does
// not move** and keeps its whole rectangle, because the strip is what the system asks before handing a touch to the
// keyboard, and a margin that answered "not mine" would be a hidden door that closes the keyboard (docs/92).
const int32_t kKeyMargin = 12;

// **The three sizes of a key of the band** (27/12/2026, the owner: *«Fer que el teclat pugui créixer o encongir-se segons
// les necessitats del usuari. Només farem 1 pas més petit i un dit més llarg»*): the sixty-four pixels it has always had
// —seven millimetres— and one step each way, forty-eight and eighty-four, which is nine millimetres and the finger of
// the rule (docs/90, docs/93). The band still never takes more than two fifths of the view: a glass too short for the
// step the person asked for keeps the band it can hold (docs/90).
const int32_t kKeyHeights[] = {48, 64, 84};
const uint8_t kKeySteps = 3;
const uint8_t kTheUsualStep = 1;

// **How far a finger walks on the band and stops being a press** (27/12/2026): four millimetres and a little, which is
// a thumb that slipped on a key and not a swipe —the swipe is a gesture of the whole band and types no letter— (docs/90).
const int32_t kKeySwipePx = 40;

// **Where the keys live**, which is not the whole strip: the margin on the three sides that are a border of the glass
// —the left, the right and the bottom; the top is the page an app has— and the rows sharing the height of what is
// left. One place, so the paint, the finger and the damage read the same rectangle (docs/90, docs/92).
struct KeyArea {
  int32_t left = 0;
  int32_t top = 0;
  int32_t width = 0;
  int32_t height = 0;
  int32_t row_h = 0;
};

// **The parent of every keyboard** (0.93.0): the band, its four rows, the finger, the dial, the block of the chosen
// key and the face are the same for all of them; what changes from one keyboard to another is the **layout** —which
// letter sits in each cell and what the capitals key is called— and that is the one question the parent asks its
// children. The state is a member and not a file-wide variable, so two keyboards cannot share a row by accident and
// changing the selected one is changing the object the free functions talk to (docs/30, docs/90).
class Keyboard {
 public:
  virtual ~Keyboard() {}
  virtual const char* id() const = 0;
  virtual const LayoutDef& layout(uint8_t kind) const = 0;
  // **The keyboard that is not a band** (0.189.21): the `serial` keyboard draws nothing on the glass —the keys come from the
  // wire— and its whole life is a claim on the serial port, so the band, the finger, the height and the paint are not its
  // business. One question and not a second class of keyboard held apart (docs/30, docs/50, docs/90).
  virtual bool is_the_wire() const { return false; }
  // **And the keyboard that draws itself** (0.192.71): the `handwrite` band is not a grid of keys —it is two surfaces a
  // finger draws letters on—, which means what the parent asks of it is not a layout but four things: how tall it is,
  // how it paints, what it does with a finger that crosses it and whether it still owes a turn. Everything that is contact with the text field
  // —`ui_keyboard_typed`— i la neteja de la banda continuen sent del pare (docs/30, docs/90).
  virtual bool paints_itself() const { return false; }
  virtual uint16_t own_height() const { return 0; }
  virtual void paint_own(Canvas& view, int32_t top, hal::UpdateMode mode) {
    (void)view;
    (void)top;
    (void)mode;
  }
  virtual bool own_touch(uint16_t x, uint16_t y, bool down) {
    (void)x;
    (void)y;
    (void)down;
    return false;
  }
  // **The turn the band asks for itself** (0.192.71): the parent's `owes` is asked every turn, and the keyboard of handwriting
  // closes the letter there when the finger has been away for a while (docs/30, docs/60).
  virtual bool own_turn() { return false; }
  // **If the finger is over the band drawing** (1.1.79): the panel of the ink and the panel of the finger talk on the same bus, which
  // means a pass of the glass in the middle of a stroke is points the model never reads. What has to be painted waits until the finger is lifted
  // (docs/30, docs/50).
  virtual bool the_finger_is_drawing() const { return false; }
  // **And the words a page says to the band end with that page** (1.1.83, the owner: *«the handwrite keyboard does not emit
  // keys? the Editor app does not compose texts with this keyboard»*): `kb.learning`, `kb.write` and `kb.teach` are the page's,
  // and a band that kept them learned the drawings of the page that came next and wrote nothing (docs/30, docs/90).
  virtual void forget_the_page() {}

  bool show(uint8_t kind);
  bool hide();
  bool visible() const { return shown_; }
  // **A page can say that it lives with the band** (1.1.75): the band is asked for by a page whose whole job is drawn on it, and
  // a finger on one of the page's own keys is not a reason to take it down. The page still closes it when it leaves, with
  // `kb:hide()` (docs/30).
  bool kept() const { return kept_; }
  void set_kept(bool on) { kept_ = on; }
  // **La passada següent renta la banda sencera** (1.1.75): a child that has just thrown away what it drew asks for the wash
  // that goes all the way to paper, because the quick one keeps the grey of it (docs/30, docs/50).
  void wash() { clean_ = true; }
  uint8_t kind() const { return kind_; }
  uint16_t height() const;
  bool touch(uint16_t x, uint16_t y, bool down);
  // **The finger lifts off the band** (27/12/2026): the key it was pressing is pressed here and not when it landed, so a
  // swipe that begins on a key is not a letter (docs/30, docs/90).
  bool let_go();
  // **And the band forgets the finger without pressing anything**: what a lost lift and a new contact ask for.
  void forget();
  // **One step of the size of the band**, up or down, and the page hears that its view is another one (docs/30, docs/90).
  void step_by(int32_t by);
  // **A swipe that ends over the band is the band's** (27/12/2026): a finger that came down from the page and ended on
  // the keys makes the band one step shorter; the page hears nothing of that contact (docs/30, docs/90).
  bool took_the_swipe(uint16_t y, int32_t dx, int32_t dy);
  bool key(const char* kind, uint32_t key_id);
  void paint();
  void page_cleared() { needs_paint_ = true; }
  void band_may_be_gone(uint16_t x, uint16_t y, uint16_t w, uint16_t h);
  // **What the band owes and is not on the canvas yet** (0.179.36): the case and the alphabet mark the band and nothing of the
  // page, so this is the question the kernel asks every turn before it decides that nobody owes anything
  // (docs/30, docs/50). It is public because the kernel is not the keyboard's friend.
  bool owes() {
    if (shown_ && paints_itself() && own_turn()) needs_paint_ = true;
    return shown_ && (needs_paint_ || (dw_ > 0 && dh_ > 0));
  }

 private:
  const LayoutDef& current_layout() const { return layout(kind_); }
  void measure();
  int32_t band_top() const;
  KeyArea keys() const;
  void note_band(int32_t x, int32_t y, int32_t w, int32_t h);
  void note_the_whole_band();
  const char* label_of(const KeyDef& key, char* buffer, size_t cap) const;
  void press_key(const KeyDef& key);
  bool key_at(uint16_t x, uint16_t y, int8_t& row, int8_t& index) const;

  bool shown_ = false;
  // **The port is only given back if the keyboard took it** (0.189.21): an app that claimed the wire for itself and then opens a box
  // keeps its claim when the box loses the focus —the keyboard gives back what it took and not what was already taken—.
  bool wire_claimed_ = false;
  // **And the name it was taken with is remembered** (0.199.2): `hide()` asked who was in front **at the moment of closing**, and
  // if the box that had the focus was from an app that was no longer there, the name was not the same and the port stayed lent for
  // ever —a wire nobody can get back—. The name of the one that took it is saved, and it is that one that gives it back (docs/30, docs/50).
  char wire_owner_[24] = {};
  uint8_t kind_ = kKeyboardAlpha;
  bool kept_ = false;
  // **The capitals are a lock** (0.84.4): the key turns them on and the key turns it off, and a letter does not put
  // them back (docs/90).
  bool shift_ = false;
  // **And the band has no chosen cell** (0.179.46): the owner: *«I do not want a selector with physical buttons on the keyboard for
  // software, on the software keyboard I only want finger taps»*. The block of the dial (`row_`, `key_`, `note_cell`) was what
  // the arrows walked and the centre pressed, and it is gone: the band is a picture a finger presses, and the dial belongs
  // to the page under it —the caret left and right in a box of one line, a row up and down in a box of several lines, with
  // the column it came from (docs/30, docs/90).
  bool held_ = false;
  // **A warning per contact and not per frame** (0.192.87): the finger of a band of keys stays inside a margin for a hundred frames
  // and each of them would print the same line (docs/50).
  bool noted_a_miss_ = false;
  // **The press is decided when the finger lifts** (27/12/2026): the point it came down on, the last point it was seen
  // at, and the key under the first one, which is what a tap presses and a swipe does not (docs/30, docs/90).
  int8_t down_row_ = -1;
  int8_t down_index_ = -1;
  uint16_t down_x_ = 0;
  uint16_t down_y_ = 0;
  uint16_t last_x_ = 0;
  uint16_t last_y_ = 0;
  bool wandered_ = false;
  // **The size of the band is the person's** (27/12/2026): an index of `kKeyHeights` and not a boolean, and it stays
  // while the board is on —the box of the next app comes up with the keyboard the person chose— (docs/30, docs/90).
  uint8_t step_ = kTheUsualStep;
  uint16_t key_h_ = 0;
  bool needs_paint_ = true;
  // **The first paint of the band cleans and the others do not** (0.179.82): the band comes up **over the page**, and the ink under it is
  // the page's —a hint, the row of keys of the app—, which a `gld16` keeps at two sixteenths and reads as a second screen behind the
  // keyboard (measured on the emulator, 13/11: *«half the keyboard comes out drawn»*). One `gc16` of the band's own rectangle lands on the
  // level; the case and the alphabet change comes after and only touches the band's own ink, which is what `gld16` is for.
  bool clean_ = false;
  int32_t dx_ = 0;
  int32_t dy_ = 0;
  int32_t dw_ = 0;
  int32_t dh_ = 0;
};

// **The one thing a child says**: its name and the rows of its two alphabets. A future keyboard with another set of
// keys is another child and nothing of the parent changes (docs/30, docs/90).
class QwertyKeyboard final : public Keyboard {
 public:
  const char* id() const override { return "qwerty"; }
  const LayoutDef& layout(uint8_t kind) const override {
    return (kind == kKeyboardNumeric) ? kNumericLayout : kQwertyLayout;
  }
};

class AzertyKeyboard final : public Keyboard {
 public:
  const char* id() const override { return "azerty"; }
  const LayoutDef& layout(uint8_t kind) const override {
    return (kind == kKeyboardNumeric) ? kNumericLayout : kAzertyLayout;
  }
};

// **The third keyboard: the wire** (0.189.21, the owner: *«Add an alternative keyboard to the two we already have: "USBSerial", this
// teclat fa us de la crida per obtenir el port serie»*). It has no rows and no face: its alphabet is whatever a person has on
// the other end of the cable, and what it does when it comes up is **claim the serial port** so the log and the prompt stop
// mixing with the keys (docs/30, docs/50).
class SerialKeyboard final : public Keyboard {
 public:
  const char* id() const override { return "serial"; }
  bool is_the_wire() const override { return true; }
  // A layout it never draws: the parent asks for one and this answers the digits, which is the shorter of the two.
  const LayoutDef& layout(uint8_t kind) const override {
    (void)kind;
    return kNumericLayout;
  }
};


// **The fourth keyboard: handwriting** (0.192.71, the owner: *«You have to create a new software keyboard: "Handwrite". The keyboard
// has two panels over its whole surface, one band for numbers and symbols, the other for letters. Put the writing line
// centred. The user makes the stroke letter by letter and the keyboard gives the character»*).
//
// **Two surfaces and one line**, and that is all: the left two thirds of the band are where letters are drawn, the right third is
// where numbers and symbols are (two zones, two models, and the finger itself says which one is being written on), the top of the
// band is the line with the characters this band has typed, and the foot are the candidates and the three keys that are not drawn.
//
// **It is drawn blind and the letter comes out when you stop** (the owner: *«the user draws a letter on the keyboard panel (blind, it is
// drawn when you stop writing, like paint)»*): the stroke is collected and nothing is painted of it; when the finger has been
// away for 1.2 seconds, the letter closes, the model of the kernel says which one it is, and if it is not sure the band shows the three candidates and
// **the tap of one of them is a new sample** (docs/30, docs/90).
// What the hand band uses and what is defined further down, said here: the face of the band and the drawing of the three keys
// that are a shape and not a word (docs/90).
const font::Face& keyboard_face();
void draw_icon(Canvas& view, KeyAction action, int32_t x, int32_t y, int32_t w, int32_t h, uint8_t level);

// **The height of one line of a face**, which is the step of the font times the scale —the one of the disc makes eleven per step and the table five per
// set en fa set— (docs/30, docs/92).
int32_t a_line_of(const font::Face& face, uint8_t scale) {
  const uint8_t step = (face.height != 0) ? face.height : font::kGlyphHeight;
  return static_cast<int32_t>(step) * static_cast<int32_t>(scale);
}

class HandwriteKeyboard final : public Keyboard {
 public:
  const char* id() const override { return "handwrite"; }
  const LayoutDef& layout(uint8_t kind) const override {
    return (kind == kKeyboardNumeric) ? kNumericLayout : kQwertyLayout;
  }
  bool paints_itself() const override { return true; }
  uint16_t own_height() const override { return kBandH; }
  void paint_own(Canvas& view, int32_t top, hal::UpdateMode mode) override;
  bool own_touch(uint16_t x, uint16_t y, bool down) override;
  bool own_turn() override;
  bool the_finger_is_drawing() const override { return letter_open_ || finger_was_there_; }

  // **The options of the band and what it has read**, which is what `kernel/ui.h` brings to the pages and to the interpreter (1.1.69):
  // the band answers these three questions and the free functions of the header are the door (docs/30, docs/70).
  bool learning() const { return learning_; }
  void set_learning(bool on) {
    if (learning_ == on) return;
    learning_ = on;
    candidates_ = 0;
    owes_a_paint_ = true;
  }
  void teach(char text) { teach_ = text; }
  void set_write(bool on) { write_ = on; }
  // **The band takes no word of the page that has gone** (1.1.83): the learning mode, the letter a page teaches and whether
  // the band writes are that page's, and the one that comes next has not said them —the Editor opened after the training page
  // learned the drawing of the person and wrote nothing (docs/30, docs/90). And the drawing half done, the three candidates and
  // the note are of the same page: a stroke of the next one would have been a second line of a letter of the one before.
  void forget_the_page() override {
    learning_ = false;
    write_ = true;
    teach_ = '\0';
    hand::glyph().clear();
    letter_open_ = false;
    line_ = 0;
    finger_was_there_ = false;
    owes_the_rest_ = false;
    forget_the_candidates();
    note_[0] = '\0';
    shown_ = false;
    settings_ = false;
  }
  void last_ink(ink::Reading& out) const;
  void clear_the_ink();

  // **The sizes of the band**, in a single place: the band, the line at the top of it, the two surfaces and the foot with the
  // candidates and the three keys that are not drawn.
  static const uint16_t kBandH = 372;
  static const uint16_t kLineH = 44;
  // **The foot is eighty and the keys seventy-two** (1.1.65, the owner: *«the Space, back and enter are ridiculous, they look taken from a primary school
  // drawing»*): eighty is what the finger asks for and seventy-two are the eight millimetres with which something is touched on this glass
  // (docs/93); what was left of the surface is the paper, and a single round box is enough (docs/30, docs/92).
  static const uint16_t kFootH = 80;
  static const uint16_t kChipSide = 72;
  static const uint16_t kKeySide = 72;
  // The rest that says the letter is finished (the owner: *«Wait 1.2 seconds»*).
  static const uint32_t kRestMs = 1200;

 private:
  void type(char c);
  void close_the_glyph();
  void forget_the_candidates();
  // The boxes of the band, in view coordinates: the whole band at `top`, the line, the two surfaces and the foot.
  void boxes(int32_t top, int32_t& surface_top, int32_t& surface_h, int32_t& split, int32_t& foot_top) const;
  // **The box of the area being drawn** (0.195.0): the field the model needs to know where the ink fell and how much of it
  // it takes, which is what separates a `-` from a `_` and a `.` from a line (docs/30, docs/90).
  ink::Field the_zone_field(int32_t surface_top, int32_t surface_h, int32_t split) const;
  ink::Field the_zone_field_of_the_band() const;

  // **Whether there is a half-done letter**, which is what says if the glyph has to be cleared on a new contact (0.192.83).
  bool letter_open_ = false;
  // **The line of the capture being drawn** (0.192.88): the kernel numbers the lines of the box and a point with another
  // number is another stroke —the second line of a `t` is one more stroke of the same letter and not a new letter— (docs/30).
  uint16_t line_ = 0;
  // **A tap on the foot is one tap** (0.192.89): the foot is buttons, and a finger held on one is not one press per scan (docs/90).
  bool foot_held_ = false;
  // **And the foot that has done what it says is painted** (0.192.89): a candidate that is chosen writes a letter and clears the three, and what
  // has changed is the band —the line and the foot—; without that they stayed on the skin until the next paint of a letter
  // (docs/30, docs/90).
  bool owes_a_paint_ = false;
  // **The last finger the capture said**, to know when it has gone and start counting the pause (docs/30).
  bool finger_was_there_ = false;
  // **The box that was built**, to build it again if the band moves or changes size (docs/30, docs/50).
  int32_t armed_x_ = -1;
  int32_t armed_y_ = -1;
  int32_t armed_w_ = -1;
  int32_t armed_h_ = -1;
  uint8_t zone_ = 0;          // which of the two models the stroke belongs to (0 letters, 1 symbols)
  int64_t last_ms_ = 0;       // when the finger last moved
  bool owes_the_rest_ = false;
  char typed_[28] = {};       // the line: the characters this band has typed
  uint8_t typed_len_ = 0;
  char candidate_[3] = {};
  uint8_t candidates_ = 0;
  // **What the band says when it has not been able to write anything** (0.192.85): a model with no examples —or a drawing nobody knows— used to
  // leave the line exactly as it was, which means the person drew and nothing happened, which is the worst a keyboard can do.
  // The note comes out on the line until the next contact (docs/30, docs/90).
  char note_[48] = {};

  // **The options of the keyboard** (1.1.69, the owner: *«the learning mode could be masked as a generic option of all the keyboards,
  // mode "Settings", so they could choose options of the keyboard»*): one door and one list, and what is in the list is what
  // this keyboard can change —the model it reads and whether it learns what is drawn—. The other keyboards have no options yet, but the
  // door is the same and not one per keyboard (docs/30, docs/93).
  bool settings_ = false;
  bool learning_ = false;
  bool write_ = true;
  char teach_ = '\0';
  // **The matrix that has been read, to show it**: a training page has to see what the classifier saw —the twelve-by-twelve grid of
  // the drawing and not the drawing itself— and that is the difference between "it has not understood me" and "I have not drawn what I thought"
  // (docs/30, docs/90). `shown_` is false between two letters.
  bool shown_ = false;
  ink::Grid shown_grid_;
  char shown_text_ = '\0';
  uint16_t shown_distance_ = 0;
  uint32_t shown_ms_ = 0;
  uint16_t shown_points_ = 0;
  uint32_t shown_seq_ = 0;
  int64_t glyph_ms_ = 0;   // when the first point of this glyph arrived
  uint32_t seq_ = 0;       // how many glyphs this band has closed

  void open_settings();
  void paint_the_settings(Canvas& view, int32_t surface_top, int32_t surface_h, hal::UpdateMode mode);
  void paint_the_grid(Canvas& view, int32_t surface_top, int32_t surface_h, hal::UpdateMode mode);
  bool settings_touch(uint16_t x, uint16_t y, int32_t surface_top, int32_t surface_h);
};

void HandwriteKeyboard::boxes(int32_t top, int32_t& surface_top, int32_t& surface_h, int32_t& split,
                              int32_t& foot_top) const {
  // **The foot does not step on the system's strip** (0.192.89, the owner: *«when it doubts it puts the options under the field where I can draw, but
  // they do not look like buttons that can be pressed»*): the last rows of the glass are the strip of the system —`bar::strip_rows()`—, and a finger
  // what falls there is the gesture of the card below and **it never reaches the band**: the candidates were on the strip and the tap did nothing.
  // The whole foot stays above those rows (docs/30, docs/50, docs/90).
  const int32_t strip = static_cast<int32_t>(bar::strip_rows());
  surface_top = top + kLineH;
  foot_top = top + static_cast<int32_t>(kBandH) - kFootH - strip;
  surface_h = foot_top - surface_top;
  // **One surface and that is it** (1.1.65, the owner: *«I do not want zones, I want buttons "abc" "123"»*): the paper is all of the band and the model
  // is the one the foot has chosen, which means the finger does not change model according to where the stroke started (docs/30, docs/93).
  split = static_cast<int32_t>(root().width);
}

// **What the band has written**, on the top line and centred (the owner: *«Put the writing line centred»*): the characters
// are what this band typed and not what the box has —the app may empty its box, and the line is the keyboard's own memory of the
// last few letters— (docs/30, docs/90).
void HandwriteKeyboard::paint_own(Canvas& view, int32_t top, hal::UpdateMode mode) {
  // **With the face of the system**: it is the one that carries the Latin-1 set, and the line of this band writes the letters the model has
  // llegit, accents inclosos (0.192.83, docs/30).
  const font::Face& face = font::system_face();
  int32_t surface_top = 0;
  int32_t surface_h = 0;
  int32_t split = 0;
  int32_t foot_top = 0;
  boxes(top, surface_top, surface_h, split, foot_top);
  const int32_t width = static_cast<int32_t>(view.width);

  // **The line**: a rule under the characters and the characters over it, centred, with a caret where the next one goes.
  const uint8_t line_scale = 4;
  // **The block is the one of the note and not the one of the line**: the note can be longer than the line window, and a text that does not fit is a
  // nota tallada (docs/30).
  char shown[sizeof(note_) + 2];
  // **The note is a warning and not a writing line**: three steps instead of four, so that a short sentence fits whole in
  // this width (docs/30).
  uint8_t text_scale = line_scale;
  if (note_[0] != '\0') {
    snprintf(shown, sizeof(shown), "%s", note_);
    text_scale = 3;
  } else if (typed_len_ > 0) {
    snprintf(shown, sizeof(shown), "%s|", typed_);
  } else {
    // **A band that does not write has nothing on the line** (1.1.74): with `write_` off the drawing is read and not written, and the stray letter
    // that was left there is not from what the person has written (docs/30).
    shown[0] = '\0';
  }
  const int32_t line_w = static_cast<int32_t>(font::width(face, shown, text_scale));
  const int32_t line_h = static_cast<int32_t>((face.height != 0) ? face.height : font::kGlyphHeight) * line_scale;
  draw_text(view, face, (width - line_w) / 2, top + (static_cast<int32_t>(kLineH) - line_h) / 2, shown, text_scale, 0, mode);
  put_rect(view, 8, static_cast<int32_t>(kLineH) + top - 3, width - 16, 3, 0);

  // **One single paper, with the house's corner and relief** (1.1.65, the owner: *«I do not want zones… and the fucking edges??»*): the band
  // used to be two hard frames with the words `letters` and `numbers` on them, and what the finger needs is a paper to draw on and a
  // button that says which model is read. A rounded box with a bevel is the shape of every button of this glass (docs/30, docs/92, docs/93).
  const int32_t paper_left = 8;
  const int32_t paper_right = width - 8;
  draw_round_fill(view, paper_left, surface_top, paper_right - paper_left, surface_h, 12, 15, mode, true);
  draw_round_bevel(view, paper_left, surface_top, paper_right - paper_left, surface_h, 12, 0, 8, mode);
  // The writing line, at two thirds: where a letter falls on lined paper. **Not when the paper is a grid or a list**:
  // the line is where the finger writes, and a line that crosses what the band has read is an edge that means nothing (docs/30).
  if (!shown_ && !settings_) {
    put_rect(view, paper_left + 12, surface_top + (surface_h * 2) / 3, paper_right - paper_left - 24, 2, 11);
  }

  // **The foot**: three candidates on the left —what the model doubts— and the three keys that are not drawn on the right.
  // **The candidates are buttons** (0.192.89, the owner: *«Make them buttons, and if I tap one it is sent»*): a filled grey square with a dark
  // letter on it was a mark and not a key —nothing said it could be pressed, and the ink of the letter was almost the ink of its
  // box—. What is drawn now is the same button as the rest of the house: the paper inside, the thick frame and the letter on top,
  // with the word that says what it is on its left (docs/30, docs/90, docs/92).
  put_rect(view, 8, foot_top, width - 16, 2, 11);
  const int32_t cell = static_cast<int32_t>(kChipSide);
  const int32_t box_top = foot_top + 4;
  const int32_t box_h = static_cast<int32_t>(kFootH) - 8;
  const auto a_key = [&](int32_t x, int32_t w) {
    draw_round_fill(view, x, box_top, w, box_h, 10, 15, mode, true);
    draw_round_bevel(view, x, box_top, w, box_h, 10, 0, 8, mode);
  };
  // **The icon, at three fifths of the key and centred** (1.1.65): the backspace and the enter were drawn on the whole key, that is to say
  // because the pentagon and the cross touched the edges and looked like a scribble; the rule of the house is a box of three fifths (docs/30, docs/92).
  const auto an_icon = [&](KeyAction action, int32_t x, int32_t w, int32_t h) {
    int32_t side = (h * 3) / 5;
    const int32_t room = w - 8;
    if (side > room) side = room;
    if (side < 5) side = 5;
    draw_icon(view, action, x + (w - side) / 2, box_top + (h - side) / 2, side, side, 0);
  };
  // **The door of the options, where the model used to be changed** (1.1.69): the band used to carry a key of its own for
  // `abc`/`123`; now the cog is the door of `Settings` —one for all the keyboards— and the model is a row inside
  // (docs/30, docs/93). It is drawn as an empty box with the square in the middle: the cog of this glass.
  for (uint8_t i = 0; i < candidates_; ++i) {
    const int32_t x = 8 + static_cast<int32_t>(i) * (cell + 6);
    a_key(x, cell);
    char one[2] = {candidate_[i], 0};
    const uint8_t scale = 5;
    const int32_t taken = static_cast<int32_t>(font::width(face, one, scale));
    draw_text(view, face, x + (cell - taken) / 2, box_top + (box_h - line_h * scale / line_scale) / 2, one, scale, 0, mode);
  }
  const int32_t key = static_cast<int32_t>(kKeySide);
  const int32_t right = width - 8;
  a_key(right - key, key);
  an_icon(KeyAction::kEnter, right - key, key, key);
  a_key(right - 2 * key - 8, key);
  an_icon(KeyAction::kBack, right - 2 * key - 8, key, key);
  const int32_t space_w = key + key / 2;
  const int32_t space_x = right - 3 * key - 16 - space_w;
  a_key(space_x, space_w);
  // The space is a bar with the space line in the middle, not the word in note size.
  put_rect(view, space_x + (space_w - 40) / 2, box_top + box_h / 2 - 2, 40, 4, 0);
  // **The cog of the options, on the left and only when there are no candidates**: a read character takes this place, and what
  // opens `Settings` cannot disappear when there is a letter to choose (docs/30, docs/93).
  if (candidates_ == 0) {
    a_key(8, key);
    int32_t gear = (key * 3) / 5;
    if (gear > key - 8) gear = key - 8;
    draw_icon(view, "settings", 8 + (key - gear) / 2, box_top + (key - gear) / 2, gear, gear, 0, mode);
  }
  // **And if the options or the grid are in sight, they are painted on top of the paper** (1.1.69): the two things this band can say
  // that are not a letter —the list of what it can change, and the twelve-by-twelve grid of what it has read— (docs/30).
  if (settings_) paint_the_settings(view, surface_top, surface_h, mode);
  else if (shown_) paint_the_grid(view, surface_top, surface_h, mode);
}

// **The list of the keyboard options** (1.1.69): two rows of nine millimetres on top of the paper, the one that says the model and the one that
// says whether the band learns what is drawn. A tap on a row changes it; a tap outside folds them (docs/30, docs/93).
void HandwriteKeyboard::paint_the_settings(Canvas& view, int32_t surface_top, int32_t surface_h, hal::UpdateMode mode) {
  (void)surface_h;  // the list is as tall as its two rows, and the paper under it is the band's
  const font::Face& face = keyboard_face();
  const uint8_t line_scale = 4;
  const int32_t line_h = a_line_of(face, line_scale);
  const int32_t left = 8;
  const int32_t w = static_cast<int32_t>(view.width) - 16;
  const int32_t row = static_cast<int32_t>(kChipSide);
  const int32_t gap = 8;
  const int32_t title_h = line_h + gap;
  const int32_t top = surface_top + 4;
  const int32_t h = title_h + row * 2 + gap * 2 + 4;
  draw_fill_rect(view, static_cast<uint16_t>(left), static_cast<uint16_t>(top), static_cast<uint16_t>(w),
                 static_cast<uint16_t>(h), 15, mode);
  put_rect(view, left, top, w, 2, 0);
  put_rect(view, left, top + h - 2, w, 2, 0);
  put_rect(view, left, top, 2, h, 0);
  put_rect(view, left + w - 2, top, 2, h, 0);
  draw_text(view, face, left + 8, top + 4, "Settings", line_scale, 0, mode);
  const int32_t first = top + title_h;
  const char* what[2] = {nullptr, nullptr};
  what[0] = (zone_ == hand::kLetters) ? "Model: letters" : "Model: numbers";
  what[1] = learning_ ? "Learning: on" : "Learning: off";
  for (uint8_t i = 0; i < 2; ++i) {
    const int32_t at = first + static_cast<int32_t>(i) * (row + gap);
    put_rect(view, left + 8, at, w - 16, row, 15);
    put_rect(view, left + 8, at, w - 16, 2, 0);
    put_rect(view, left + 8, at + row - 2, w - 16, 2, 0);
    draw_text(view, face, left + 16, at + (row - line_h) / 2, what[i], line_scale, 0, mode);
  }
}

// **The grid the model has looked at** (1.1.69, the owner: *«when the user finishes drawing on the keyboard you have to show the grid you have
// detected (as it appears in the handwrite app, not the user's stroke)»*): twelve rows of twelve cells in the middle of the paper, the
// square of a cell that has ink and nothing where the ink is not, and the letter that has come out of it below. It is what the classifier
// compares and not the drawing, which means it shows exactly what the band has understood (docs/30, docs/90).
void HandwriteKeyboard::paint_the_grid(Canvas& view, int32_t surface_top, int32_t surface_h, hal::UpdateMode mode) {
  const font::Face& face = keyboard_face();
  // **The letter below is inside the paper** (1.1.75): the grid took the whole height of the band and the letter that
  // says the result fell on the foot, right on the space key —the «___a» that could be seen on the bar— (docs/30, docs/93).
  const uint8_t letter_scale = 5;
  const int32_t letter_h = a_line_of(face, letter_scale) + 4;
  int32_t side = surface_h - 16 - letter_h;
  const int32_t room_w = static_cast<int32_t>(view.width) - 32;
  if (side > room_w) side = room_w;
  if (side > 240) side = 240;
  if (side < 24) return;
  const int32_t cell = side / ink::kSide;
  const int32_t used = cell * ink::kSide;
  const int32_t x0 = (static_cast<int32_t>(view.width) - used) / 2;
  // **La matriu i la lletra juntes, centrades al paper**: the square and the letter under it are one thing, and centring the
  // square alone left the letter touching the foot of the band (docs/30).
  const int32_t y0 = surface_top + (surface_h - (used + letter_h)) / 2 + 2;
  for (uint8_t row = 0; row < ink::kSide; ++row) {
    for (uint8_t col = 0; col < ink::kSide; ++col) {
      const uint8_t level = shown_grid_.cell[row * ink::kSide + col];
      if (level == ink::kQuiet) continue;
      const int32_t px = x0 + static_cast<int32_t>(col) * cell;
      const int32_t py = y0 + static_cast<int32_t>(row) * cell;
      const int32_t in = (level >= ink::kTwice) ? 0 : 1;
      put_rect(view, px + in, py + in, cell - 2 * in, cell - 2 * in, 0);
    }
  }
  if (shown_text_ != '\0') {
    const char one[2] = {shown_text_, 0};
    const int32_t taken = static_cast<int32_t>(font::width(face, one, letter_scale));
    draw_text(view, face, (static_cast<int32_t>(view.width) - taken) / 2, y0 + used + 4, one, letter_scale, 0, mode);
  }
}

// **The finger on the list of options**: two rows of nine millimetres on top of the paper, and a tap outside folds them (docs/30).
bool HandwriteKeyboard::settings_touch(uint16_t x, uint16_t y, int32_t surface_top, int32_t surface_h) {
  const uint8_t line_scale = 4;
  const int32_t line_h = a_line_of(keyboard_face(), line_scale);
  const int32_t left = 8;
  const int32_t w = static_cast<int32_t>(root().width) - 16;
  const int32_t row = static_cast<int32_t>(kChipSide);
  const int32_t gap = 8;
  const int32_t title_h = line_h + gap;
  const int32_t top = surface_top + 4;
  const int32_t h = title_h + row * 2 + gap * 2 + 4;
  if (x < left || x >= left + w || y < top || y >= top + h) {
    settings_ = false;
    owes_a_paint_ = true;
    return true;
  }
  for (uint8_t i = 0; i < 2; ++i) {
    const int32_t at = top + title_h + static_cast<int32_t>(i) * (row + gap);
    if (y < at || y >= at + row) continue;
    if (i == 0) {
      zone_ = (zone_ == hand::kLetters) ? static_cast<uint8_t>(hand::kSymbols) : static_cast<uint8_t>(hand::kLetters);
      forget_the_candidates();
      hand::glyph().clear();
      letter_open_ = false;
      log_printf(pal::kLogInfo, "UI", "the hand band draws the %s now", hand::zone_name(zone_));
    } else {
      learning_ = !learning_;
      log_printf(pal::kLogInfo, "UI", "the hand band %s what it draws", learning_ ? "learns" : "writes");
    }
    owes_a_paint_ = true;
    (void)surface_h;
    return true;
  }
  return true;
}

// **One character to the line and to the field**, by the usual path: the band types with the same door as a key of the grid, which means
// an app does not have to know that what wrote it is a finger and not a key (docs/30, docs/90).
void HandwriteKeyboard::type(char c) {
  note_[0] = '\0';
  if (c == '\0') return;
  if (!luabind::ui_keyboard_has_target()) {
    log_printf(pal::kLogWarn, "UI", "the hand band typed '%c' with no object to type into", c);
  }
  luabind::ui_keyboard_typed(static_cast<int>(c));
  if (static_cast<size_t>(typed_len_) + 1 >= sizeof(typed_)) {
    memmove(typed_, typed_ + 1, sizeof(typed_) - 2);
    typed_len_ = static_cast<uint8_t>(sizeof(typed_) - 2);
  }
  typed_[typed_len_++] = c;
  typed_[typed_len_] = '\0';
  log_printf(pal::kLogInfo, "UI", "the hand band types '%c'", c);
}

// **The box of one of the two zones of the band** (0.195.0): the letters on the left of the split, the symbols on the right, and the
// two start on the row where the band starts and have its height (docs/30, docs/90).
ink::Field HandwriteKeyboard::the_zone_field(int32_t surface_top, int32_t surface_h, int32_t split) const {
  ink::Field where;
  where.y = surface_top;
  where.h = static_cast<uint16_t>(surface_h > 0 ? surface_h : 0);
  // **The field is the whole paper for the two zones** (1.1.65): the surface is one, which means the place and the size of a letter are
  // measured against the same box whether the button says `abc` or says `123` (docs/30, docs/90).
  (void)split;
  where.x = 0;
  where.w = root().width;
  return where;
}

ink::Field HandwriteKeyboard::the_zone_field_of_the_band() const {
  int32_t surface_top = 0;
  int32_t surface_h = 0;
  int32_t split = 0;
  int32_t foot_top = 0;
  boxes(static_cast<int32_t>(root().height) - static_cast<int32_t>(kBandH), surface_top, surface_h, split, foot_top);
  return the_zone_field(surface_top, surface_h, split);
}

void HandwriteKeyboard::forget_the_candidates() {
  candidates_ = 0;
  candidate_[0] = candidate_[1] = candidate_[2] = '\0';
}

// **The letter is finished** (the owner: *«Wait 1.2 seconds to make sure it has finished … Pass it to the perceptron … Save the state of the
// perceptron and the character»*): the glyph goes to the model of its zone; if the first candidate is sure enough it is written, and if it is not
// the band shows the three and waits for a finger (docs/30, docs/90).
void HandwriteKeyboard::close_the_glyph() {
  // **The type has been closed**: the glyph is given back as soon as the band has said what it read, and it is kept only when the three
  // candidates are asked for, because the tap of a candidate is a new sample of this same drawing (docs/30).
  if (hand::glyph().empty()) {
    letter_open_ = false;
    return;
  }
  // **The field of the letter is the zone where it has been drawn and not the whole band** (0.195.0, the owner: *«it does not detect the symbols well… I WA
  // m'entengui»*): the band is two panels side by side and the model has to know **where inside its own panel** the ink fell and how
  // much of it it takes, which means a `-` in the middle of the paper and a `_` at the foot stop being the same drawing (docs/30, docs/90).
  int32_t surface_top = 0;
  int32_t surface_h = 0;
  int32_t split = 0;
  int32_t foot_top = 0;
  boxes(static_cast<int32_t>(root().height) - static_cast<int32_t>(kBandH), surface_top, surface_h, split, foot_top);
  const ink::Field field = the_zone_field(surface_top, surface_h, split);
  const ink::Answer answer = hand::guess(zone_, field);
  // **The matrix the model has looked at is kept for whoever asks for it** (1.1.69): `kb.ink()` i el paper de la banda volen el mateix
  // drawing, which means it is rasterised once and not twice (docs/30, docs/70).
  shown_ = ink::raster(hand::glyph(), field, shown_grid_);
  // **The new grid is painted on clean paper** (1.1.76, the owner: *«the redraw of what is detected is not seen or not captured well»*):
  // the two-tone pass keeps two sixteenths of what was on the paper, which means the grid of the previous drawing stayed like a
  // shadow on top of the new one and what was read was the sum of the two (docs/30, docs/50).
  if (shown_) wash();
  shown_text_ = answer.any ? answer.top[0].text : '\0';
  shown_distance_ = answer.any ? answer.top[0].distance : 0;
  shown_points_ = hand::glyph().count;
  shown_ms_ = (glyph_ms_ > 0 && last_ms_ > glyph_ms_) ? static_cast<uint32_t>(last_ms_ - glyph_ms_) : 0;
  ++seq_;
  shown_seq_ = seq_;
  forget_the_candidates();
  // **In learning mode, what is drawn is not written** (1.1.69, the owner: *«in the case of handwrite it would be learning»*): the app that
  // is teaching says which letter it is (`keyboard_teach`) and the drawing is a sample of that letter; with no label the
  // candidates are shown and the tap of one of them is the sample —and it writes nothing either, because a page that is learning is not writing— (docs/30).
  if (learning_) {
    if (teach_ != '\0') {
      const bool kept = hand::add(zone_, teach_, field);
      // **And it is saved at once, or what is learned is lost on reboot** (1.1.69): the model of the band is the file the training
      // page fills, and a sample learned that lives only in memory is a sample that is not there for the next character (docs/30, docs/70).
      if (kept) (void)hand::save(zone_);
      snprintf(note_, sizeof(note_), kept ? "learned '%c': %u example(s)" : "'%c' was already there or the model is full",
               teach_, static_cast<unsigned>(hand::examples_of(zone_, teach_)));
      log_printf(pal::kLogInfo, "UI", "the hand band learns '%c' from the page%s", teach_, kept ? "" : " (not kept)");
      hand::glyph().clear();
      letter_open_ = false;
      shown_ = true;
      return;
    }
    letter_open_ = false;
    candidates_ = answer.count;
    for (uint8_t i = 0; i < answer.count && i < 3; ++i) candidate_[i] = answer.top[i].text;
    snprintf(note_, sizeof(note_), answer.any ? "which one is it?" : "a new letter: no candidate");
    log_printf(pal::kLogInfo, "UI", "the hand band is learning and asks (%u candidate(s))", static_cast<unsigned>(answer.count));
    return;
  }
  if (!answer.any) {
    // **A drawing the model does not know is a sample the page was asking for** (1.1.73, the owner: *«when no
    // character is detected in the Handwrite app the context has to be used (which letter we were trying) and the user's stroke has to be used to
    // train… that way we also make use of the detector's "misses"»*): the label a page is asking for is still `teach`, which means
    // the stroke nobody has read is learned as that letter instead of being thrown away (docs/30, docs/90).
    if (teach_ != '\0' && !learning_) {
      const bool kept = hand::add(zone_, teach_, field);
      if (kept) (void)hand::save(zone_);
      snprintf(note_, sizeof(note_), "nothing read: kept it as '%c'", teach_);
      log_printf(pal::kLogInfo, "UI", "the hand band drew nothing and kept the drawing as '%c'%s", teach_,
                 kept ? "" : " (not kept)");
      hand::glyph().clear();
      letter_open_ = false;
      // **The page knows that there has been an attempt** (1.1.75): the drawing was read as nothing and kept, which means the reading
      // is there with the letter empty and the new `seq`, which is what a page that judges needs to say that it has not read it
      // (docs/30).
      shown_ = true;
      shown_text_ = '\0';
      shown_distance_ = 0;
      ++seq_;
      shown_seq_ = seq_;
      return;
    }
    // **And it says so** (0.192.85): nobody who draws sees the log, which means the line of the band is where it has to come out why it
    // has written nothing: a model that has no sample yet, or a drawing that does not look like anything it has (docs/30, docs/90).
    if (hand::examples(zone_) == 0) {
      snprintf(note_, sizeof(note_), "no %s yet: run Handwrite", hand::zone_name(zone_));
    } else {
      snprintf(note_, sizeof(note_), "nothing read: try again");
    }
    log_printf(pal::kLogInfo, "UI", "the hand band drew nothing the %s model knows (%s)", hand::zone_name(zone_), note_);
    hand::glyph().clear();
    letter_open_ = false;
    // **And the previous grid goes away with the previous letter**: a drawing nobody read left a grid on the paper until a finger touched it,
    // and now that the first tap paints nothing it is here where it has to be removed, with the same wash as the new note (docs/30, docs/50).
    shown_ = false;
    wash();
    return;
  }
  if (answer.confident || answer.count == 1) {
    // **The log says what it has read and with what distance** (0.192.74): `the hand band types` said the letter and that was it, and the number is
    // what shows whether the model is tight or has room to spare (kNear is 20, docs/90).
    log_printf(pal::kLogInfo, "UI", "the hand band reads '%c' (%u, next '%c' at %u)", answer.top[0].text,
               static_cast<unsigned>(answer.top[0].distance),
               (answer.count > 1) ? answer.top[1].text : '-',
               (answer.count > 1) ? static_cast<unsigned>(answer.top[1].distance) : 0);
    // **A page that is not written into reads the result and will decide** (1.1.74): the glyph is recognised the same and what changes is that it does not
    // go to the box, which means the line of the band does not fill with stray letters (docs/30).
    if (write_) type(answer.top[0].text);
    hand::glyph().clear();
    letter_open_ = false;
    return;
  }
  // **A page that judges wants what the model says, not a question** (1.1.74): with `write_` off the best candidate is the answer
  // even when the band is not sure, which means the game does not wait for a finger that never arrives (docs/30).
  if (!write_) {
    shown_text_ = answer.top[0].text;
    shown_distance_ = answer.top[0].distance;
    ++seq_;
    shown_seq_ = seq_;
    log_printf(pal::kLogInfo, "UI", "the hand band reads '%c' (%u) for the page", answer.top[0].text,
               static_cast<unsigned>(answer.top[0].distance));
    hand::glyph().clear();
    letter_open_ = false;
    return;
  }
  // **A page that is only written into gets the best the band has** (1.1.83, the owner: *«it worked until it did not detect which
  // letter it was, and from then on the keyboard stopped emitting keys»*): the three candidates are a question for a page that is
  // **training** this band —`learning`, or a letter in hand (`teach`) to label the drawing— and a page that is writing cannot wait for
  // a finger that may never come. The letter that goes in is the nearest one and the person fixes it with the erase key, which is
  // what a keyboard does; a drawing that is none of the letters is still refused above (docs/30, docs/90).
  if (teach_ == '\0') {
    shown_text_ = answer.top[0].text;
    shown_distance_ = answer.top[0].distance;
    ++seq_;
    shown_seq_ = seq_;
    log_printf(pal::kLogInfo, "UI", "the hand band types '%c' as its best (%u, next '%c' at %u)",
               answer.top[0].text, static_cast<unsigned>(answer.top[0].distance),
               (answer.count > 1) ? answer.top[1].text : '-',
               (answer.count > 1) ? static_cast<unsigned>(answer.top[1].distance) : 0);
    type(answer.top[0].text);
    hand::glyph().clear();
    letter_open_ = false;
    return;
  }
  // **A question is asked, and the drawing waits for the finger**: it stays in the glyph so the tap can be a new labelled example, and `letter_open_` is
  // closed because a new finger means a new letter (docs/30, docs/90).
  letter_open_ = false;
  candidates_ = answer.count;
  for (uint8_t i = 0; i < answer.count && i < 3; ++i) candidate_[i] = answer.top[i].text;
  log_printf(pal::kLogInfo, "UI", "the hand band is not sure (%c %u, %c %u): it asks", answer.top[0].text,
             static_cast<unsigned>(answer.top[0].distance),
             (answer.count > 1) ? answer.top[1].text : '-',
             (answer.count > 1) ? static_cast<unsigned>(answer.top[1].distance) : 0);
}

// **The turn of the band**: here arrives what the glass has seen since the last turn, and here the pause is counted —it is the question the
// kernel already asks every turn for the band that owes a paint— (docs/30, docs/50, docs/60).
//
// **The fingers come from the capture and not from a photograph** (0.192.88, the owner: *«The keyboard will have to do the same: turn the
// gestures that happen in its area into finger events (so as not to lose lines, for example, without that the accents
// look like a dot on the symbol)»*): the kernel has kept every frame that landed on the two surfaces, in order and with the line
// it belongs to, which means a short letter —the accent of an `à`— is no longer a lone dot: there is no frame lost between two
// torns (docs/30, docs/50, docs/90).
bool HandwriteKeyboard::own_turn() {
  // **What the foot has changed is painted in this turn** (0.192.89): a candidate chosen or a key of the foot pressed is a line and
  // three boxes that are not what they were (docs/30, docs/90).
  bool the_foot_changed = owes_a_paint_;
  owes_a_paint_ = false;
  int32_t surface_top = 0;
  int32_t surface_h = 0;
  int32_t split = 0;
  int32_t foot_top = 0;
  boxes(static_cast<int32_t>(root().height) - static_cast<int32_t>(kBandH), surface_top, surface_h, split, foot_top);
  const int32_t width = static_cast<int32_t>(root().width);
  if (armed_x_ != 0 || armed_y_ != surface_top || armed_w_ != width || armed_h_ != surface_h ||
      !touch::capturing(touch::CaptureOwner::kTheKeyboard)) {
    touch::capture(touch::CaptureOwner::kTheKeyboard, 0, static_cast<uint16_t>(surface_top),
                   static_cast<uint16_t>(width), static_cast<uint16_t>(surface_h));
    armed_x_ = 0;
    armed_y_ = surface_top;
    armed_w_ = width;
    armed_h_ = surface_h;
    line_ = 0;
  }
  touch::CapturedPoint points[32];
  uint16_t ended = 0;
  bool finger = false;
  uint32_t lost = 0;
  uint16_t got = 0;
  while ((got = touch::take_captured(points, 32, ended, finger, lost)) > 0) {
    for (uint16_t i = 0; i < got; ++i) {
      const touch::CapturedPoint& point = points[i];
      if (point.line != line_) {
        line_ = point.line;
        if (letter_open_) {
          // **One more line of the same letter** (0.192.83): the second stroke of a `t` is a stroke of the letter and not
          // another letter, and the glyph keeps them all (docs/30, docs/90).
          hand::glyph().lift();
        } else {
          hand::glyph().clear();
          letter_open_ = true;
          note_[0] = '\0';
          // **The clock of the drawing starts with the first line** (1.1.69): what `kb.ink()` says as the time a finger took is the
          // time between the first point and the rest that closes the glyph (docs/30).
          glyph_ms_ = pal::system().millis();
          // **The zone is given by the button and not by where the finger is** (1.1.65): the model is the one the foot has chosen (docs/30, docs/93).
        }
        forget_the_candidates();
      }
      if (!hand::glyph().add(static_cast<int16_t>(point.x), static_cast<int16_t>(point.y))) {
        // **A stroke that does not fit is a stroke that is over**: the glyph's ceiling is the block's, and a drawing that fills it is a
        // drawing nobody made; it is closed where it is (docs/75).
        hand::glyph().lift();
        letter_open_ = false;
        line_ = 0;
        continue;
      }
    }
  }
  const int64_t now = pal::system().millis();
  if (finger) {
    finger_was_there_ = true;
    owes_the_rest_ = false;
    last_ms_ = now;
  } else if (finger_was_there_) {
    finger_was_there_ = false;
    last_ms_ = now;
    owes_the_rest_ = true;
  }
  if (owes_the_rest_ && (now - last_ms_ >= static_cast<int64_t>(kRestMs))) {
    owes_the_rest_ = false;
    close_the_glyph();
    return true;
  }
  if (the_foot_changed) return true;
  // **The points of the path are not painted and do not make anything paint** (0.192.88): a band that asked for a paint on every frame of a stroke was
  // painting the whole band —three hundred milliseconds each— while the person was drawing, i el mostreig del vidre es quedava en
  // three or four frames per letter: the letter exists when it closes and what has to be painted is what comes out of it (docs/30, docs/50).
  return false;
}

// **The finger on the band** (the owner: *«the user draws a letter on the keyboard panel»*): the two surfaces are the capture's
// and the foot is the keys'. A finger on a surface is only claimed here —so the page under the band never sees it—, because what
// draws is carried by the kernel with all the frames of the path and here none of them must be lost (0.192.88, docs/30, docs/50, docs/90).
bool HandwriteKeyboard::own_touch(uint16_t x, uint16_t y, bool down) {
  int32_t surface_top = 0;
  int32_t surface_h = 0;
  int32_t split = 0;
  int32_t foot_top = 0;
  boxes(static_cast<int32_t>(root().height) - static_cast<int32_t>(kBandH), surface_top, surface_h, split, foot_top);
  if (!down) {
    foot_held_ = false;
    return true;
  }
  // **The foot is keys** (0.192.71): a candidate is written and learned, and the other three are what they are (docs/30, docs/90).
  if (y >= foot_top) {
    // **A tap is one letter and not one per frame** (0.192.89): the glass hands a frame over once per scan while the finger is there, and
    // without this mark a tap of two hundred milliseconds wrote the same letter twenty times (docs/50, docs/90).
    if (foot_held_) return true;
    foot_held_ = true;
    const int32_t width = static_cast<int32_t>(root().width);
    const int32_t cell = kChipSide;
    const int32_t box_top = foot_top + 4;
    const int32_t box_h = static_cast<int32_t>(kFootH) - 8;
    // **The cog opens the keyboard options** (1.1.69): `abc` and `123` are two models and now they are a row inside; what
    // was being drawn is not from either of them and is thrown away, because a letter started with one model and finished with the other is not
    // anything. The door is one for all the keyboards (the owner: *«mode "Settings", so they could choose options of the keyboard»*).
    if (candidates_ == 0 && x >= 8 && x < 8 + static_cast<int32_t>(kKeySide) && y >= box_top && y < box_top + box_h) {
      settings_ = !settings_;
      hand::glyph().clear();
      letter_open_ = false;
      line_ = 0;
      owes_the_rest_ = false;
      forget_the_candidates();
      note_[0] = '\0';
      log_printf(pal::kLogInfo, "UI", "the hand band %s its settings", settings_ ? "opens" : "folds");
      owes_a_paint_ = true;
      return true;
    }
    for (uint8_t i = 0; i < candidates_; ++i) {
      // **The touch falls where the drawing falls** (1.1.65): the boxes are drawn six pixels apart and the touch was looking for them four —a
      // finger on the third chip was sixteen pixels out, that is to say the third word of the foot did not answer (docs/30, docs/90).
      const int32_t at = 8 + static_cast<int32_t>(i) * (cell + 6);
      if (x < at || x >= at + cell) continue;
      if (y < box_top || y >= box_top + box_h) continue;
      // **The tap of a candidate is a new and labelled sample** (0.192.71): the person has just said which letter it was, and the
      // glyph is still in the system's block, which means the model improves with use without any training page (docs/30, docs/90).
      const char chosen = candidate_[i];
      if (hand::add(zone_, chosen, the_zone_field_of_the_band())) {  // the same zone the letter was drawn in
        // **And it is saved, or what the keyboard learns is lost on reboot** (0.192.83): the model of the band is the file the training
        // page fills, and a sample learned here lived only in memory until the next reboot —which is exactly what a
        // user keyboard does— (docs/30, docs/70).
        const bool kept = hand::save(zone_);
        log_printf(pal::kLogInfo, "UI", "the hand band learns '%c' from a choice%s", chosen,
                   kept ? "" : " (and the model would not be saved)");
      }
      // **In learning mode, the tap teaches and does not write** (1.1.69): the page that is teaching is not being written into, and what
      // the person has just said is the label of the sample (docs/30).
      if (!learning_ && write_) type(chosen);
      forget_the_candidates();
      hand::glyph().clear();
      letter_open_ = false;
      line_ = 0;
      owes_a_paint_ = true;
      return true;
    }
    const int32_t key = static_cast<int32_t>(kFootH) - 8;
    const int32_t right = width - 8;
    if (x >= right - key) {
      luabind::ui_keyboard_typed(13);
    } else if (x >= right - 2 * key - 8) {
      luabind::ui_keyboard_typed(8);
      if (typed_len_ > 0) typed_[--typed_len_] = '\0';
    } else if (x >= right - 3 * key - 16 - key - key / 2) {
      type(' ');
    } else {
      return true;
    }
    owes_a_paint_ = true;
    return true;
  }
  // **The two surfaces are the capture's**: a finger here is the band's and not the page's, and what draws is carried by the kernel
  // with all the frames of the path (0.192.88). **And a new contact stops the pause clock**: a finger that comes back before
  // the 1.2 seconds is a letter that is not finished —the second stroke of a `t`— and the counter starts again when it goes
  // (docs/30, docs/50, docs/90).
  if (y < surface_top || y >= surface_top + surface_h) return false;
  // **With the options in sight the paper is the list** (1.1.69): a tap on a row changes it and a tap outside folds it, which means
  // the finger that was going to draw ends up choosing (docs/30, docs/93).
  if (settings_) return settings_touch(x, y, surface_top, surface_h);
  owes_the_rest_ = false;
  note_[0] = '\0';
  // **A new stroke clears nothing now** (1.1.79): the grid on the paper was the answer of the letter that is over, and removing it here
  // was a pass of the glass **in the middle of a stroke** —what was painted when starting to draw ate the first points of the drawing—. What
  // removes it is the new grid, which arrives when the stroke closes and with the paper washed (docs/30, docs/50).
  return true;
}
QwertyKeyboard g_qwerty;
AzertyKeyboard g_azerty;
SerialKeyboard g_serial;
HandwriteKeyboard g_handwrite;
Keyboard* const g_keyboards[] = {&g_qwerty, &g_azerty, &g_serial, &g_handwrite};
const uint8_t kKeyboardCount = static_cast<uint8_t>(sizeof(g_keyboards) / sizeof(g_keyboards[0]));
Keyboard* g_keyboard = &g_qwerty;

// **Throwing the drawing away** (1.1.75): a page that has seen that the stroke was not the letter it was asking for can keep the drawing
// without judging it and start again, and what the band has to do is forget it completely —the box of the ink, the line, the
// candidates and the reading a page was expecting— (docs/30, docs/90).
void HandwriteKeyboard::clear_the_ink() {
  hand::glyph().clear();
  letter_open_ = false;
  line_ = 0;
  note_[0] = '\0';
  shown_ = false;
  shown_text_ = '\0';
  shown_distance_ = 0;
  shown_grid_.strokes = 0;
  shown_points_ = 0;
  shown_ms_ = 0;
  forget_the_candidates();
  // **And the paper is washed whole** (1.1.75): a two-tone pass leaves the grey of what was drawn, and a drawing the person has
  // that has been erased cannot stay there as a shadow (docs/30, docs/50).
  wash();
  owes_a_paint_ = true;
  log_printf(pal::kLogInfo, "UI", "the hand band throws the drawing away");
}

// **What the band has read**, confined to a function of the class that lives outside the anonymous namespace (1.1.69).
void HandwriteKeyboard::last_ink(ink::Reading& out) const {
  out.any = shown_;
  out.text = shown_text_;
  out.strokes = shown_grid_.strokes;
  out.side = ink::kSide;
  out.points = shown_points_;
  out.ms = shown_ms_;
  out.distance = shown_distance_;
  out.seq = shown_seq_;
  for (uint16_t i = 0; i < ink::kCells; ++i) out.cells[i] = shown_grid_.cell[i];
}



void keyboard_page_cleared() { g_keyboard->page_cleared(); }

// **What an app paints can land on the band** (0.84.4): a `ui.rect` over it, a pixel, or the whole page in one level,
// which is the common one —a page that starts again paints its background where the keyboard was—. The band is the top
// layer and it is drawn again at the next present, and this is the one thing that has to be noticed (docs/50, docs/90).
void the_band_may_be_gone(uint16_t x, uint16_t y, uint16_t w, uint16_t h) {
  g_keyboard->band_may_be_gone(x, y, w, h);
}

// **Where a key is, in pixels**: the one function the paint and the finger share, because a key drawn where it cannot
// be pressed is a key that does not exist (docs/90). The width is shared out by the weights of the row (`span`, in
// twentieths) and the two edges of a key come out of the same formula as the edges of its neighbour, so two keys share
// an edge —no gap and no overlap— and the last one reaches the right margin exactly.
void cell_place(const KeyArea& area, const RowDef& row, uint8_t index, int32_t& x, int32_t& w) {
  int32_t before = row.indent;
  for (uint8_t i = 0; i < index; ++i) before += row.keys[i].span;
  const int32_t left = area.left + static_cast<int32_t>((static_cast<int64_t>(before) * area.width) / kRowUnits);
  const int32_t right =
      area.left + static_cast<int32_t>((static_cast<int64_t>(before + row.keys[index].span) * area.width) / kRowUnits);
  x = left;
  w = right - left;
}

// **And where a row is**: the rows share the height of the area and the last one takes what is left over, so the grid
// ends exactly on the bottom margin and not one pixel above it, which is the paper project's `keyRect` (docs/92).
void cell_row(const KeyArea& area, uint8_t rows, uint8_t row, int32_t& y, int32_t& h) {
  y = area.top + row * area.row_h;
  h = ((row + 1) == rows) ? (area.top + area.height - y) : area.row_h;
}

// ---- the face of the band: a typeface and not the table of the bar (docs/30, docs/90) ----

// **The letters of the keys are DejaVu Sans Bold from `/fonts`**, the face every disk of this system carries, and the
// five by seven table of the bar when that file is not there: a table that is right for an hour and a load is not right
// for a letter a person looks at while typing. The file is nine kilobytes of the extra memory and it is kept while the
// band is on the glass, the same trade a page makes when it loads a face (docs/30, docs/75).
// **The one of the keys is still the one of ASCII** (0.192.83): the keys of a QWERTY are twenty-six letters and some symbols, and the
// metric of this face is what makes the height of the rows; the **line** of the handwriting band, on the other hand, writes
// the characters the model has read and it carries accents, which means it is painted with the system face (`font::system_face`), which since
// 0.192.83 has the Latin-1 set (docs/30, docs/90).
const char* const kKeyboardFont = "/fonts/dejavusans-bold.ttf";
const uint32_t kKeyboardFontBytes = 65536;
char* g_kbd_font_file = nullptr;
ttf::Face g_kbd_outline;
font::Face g_kbd_face;
bool g_kbd_face_tried = false;

void release_keyboard_face() {
  if (g_kbd_font_file != nullptr) {
    void* block = g_kbd_font_file;
    g_kbd_font_file = nullptr;
    pal::extra_memory().release(block);
  }
  memset(&g_kbd_outline, 0, sizeof(g_kbd_outline));
  g_kbd_face_tried = false;
}

const font::Face& keyboard_face() {
  pal::MemoryTag who_asks(pal::kMemoryUi, shell::app_id());
  if (!g_kbd_face_tried) {
    g_kbd_face_tried = true;
    hal::Stat info;
    if (vfs::stat(kKeyboardFont, info) && info.size > 0 && info.size <= kKeyboardFontBytes) {
      void* block = pal::extra_memory().allocate(static_cast<size_t>(info.size) + 1, true);
      if (block != nullptr) {
        char* text = static_cast<char*>(block);
        size_t read = 0;
        if (vfs::read_file(kKeyboardFont, text, static_cast<size_t>(info.size), read) && read == info.size) {
          text[read] = '\0';
          if (font::load_ttf(text, static_cast<uint32_t>(read), g_kbd_outline, g_kbd_face) == nullptr) {
            g_kbd_font_file = text;
          }
        }
        if (g_kbd_font_file == nullptr) pal::extra_memory().release(block);
      }
    }
  }
  return (g_kbd_outline.data != nullptr) ? g_kbd_face : font::system_face();
}

// **A letter is drawn at twice its size and every pixel of the key is the four samples of that block** (docs/90). The
// file draws curves, so the four samples of a block decide whether a pixel of the key is ink —a diagonal stays a
// diagonal and not a staircase of pixels— and **what comes out is the ink or the paper and nothing in between**
// (0.179.36): a band of two tones is a band that one `gld16` of the band takes back **to** the level and not close to
// it, which is what makes it the picture the glass can paint and erase quickly (docs/50, docs/90).
// **Ninety-six pixels of block** (0.107.0): the glyph is rendered at twice its size, so a letter of `scale` five is
// ninety pixels of it (`kOutlineBody` nine, twice). With sixty-four the tallest letters did not fit, `ttf::render`
// refused them and the key fell back to the blocky text of the table —which on a key of sixty-four would be precisely
// the letters the owner cannot read— (docs/50, docs/90).
const uint16_t kAaMaxWidth = 96;
const uint16_t kAaMaxHeight = 96;
// **The tallest a letter of a key goes**: it is what the block above holds, and one step more is a letter drawn
// without its four samples (docs/90).
const uint8_t kKeyTextScale = 5;
const uint16_t kAaRowBytes = kAaMaxWidth / 8;
uint8_t g_aa_rows[kAaRowBytes * kAaMaxHeight];

bool aa_lit(uint16_t row, uint16_t column) {
  return (g_aa_rows[row * kAaRowBytes + (column >> 3)] & (0x80u >> (column & 7))) != 0;
}

// **Dos nivells i no quatre** (0.179.36): the block of the glyph is still four samples of ink and the letter is still
// decided by them —which is what keeps a diagonal a diagonal—, but what reaches the glass is the **ink or the paper of
// the key and nothing in between**: a band of two tones is a band that a `gld16` of the band lands **on** the level and
// not close to it, and it is the picture the owner asked for with his reason in the same line —*«el teclat usa blanc i
// basic black so that it can be painted and erased quickly»*—. It costs the same glyph and it writes half the runs
// (docs/50, docs/90).
uint8_t aa_level(uint16_t covered, uint8_t ink, uint8_t paper) {
  return (covered >= 2) ? ink : paper;
}

// One row of the glyph: the four samples of every pixel of the key, in runs of one level.
void aa_row(Canvas& view, int32_t x, int32_t y, uint16_t row, uint16_t width, uint8_t ink, uint8_t paper) {
  const uint16_t columns = static_cast<uint16_t>((width + 1) / 2);
  int32_t run_start = 0;
  uint8_t run_level = aa_level(0, ink, paper);
  for (uint16_t column = 0; column <= columns; ++column) {
    uint8_t level = 255;
    if (column < columns) {
      const uint16_t sx = static_cast<uint16_t>(2 * column);
      const uint16_t sy = static_cast<uint16_t>(2 * row);
      uint16_t covered = 0;
      if (sx < width && sy + 1 < kAaMaxHeight && aa_lit(sy, sx)) ++covered;
      if (sx + 1 < width && sy + 1 < kAaMaxHeight && aa_lit(sy, sx + 1)) ++covered;
      if (sx < width && sy + 2 <= kAaMaxHeight && aa_lit(sy + 1, sx)) ++covered;
      if (sx + 1 < width && sy + 2 <= kAaMaxHeight && aa_lit(sy + 1, sx + 1)) ++covered;
      level = aa_level(covered, ink, paper);
    }
    if (column > 0 && level != run_level) {
      if (run_level != paper && run_start < static_cast<int32_t>(column)) {
        put_rect(view, x + run_start, y + static_cast<int32_t>(row), static_cast<int32_t>(column) - run_start, 1,
                 run_level);
      }
      run_start = column;
      run_level = level;
    }
  }
}

// The text of a key from a face of outlines, with its four steps of ink. False when the glyphs do not fit the block of
// the emulator, and then the caller draws them the plain way.
bool outline_key_text(Canvas& view, const font::Face& face, int32_t x, int32_t y, const char* text, uint8_t scale,
                      uint8_t ink, uint8_t paper) {
  const ttf::Face& font = *face.outline;
  const uint32_t body = (font.units_per_em == 0) ? 1 : font.units_per_em;
  const uint16_t px = static_cast<uint16_t>(font::kOutlineBody * scale * 2);
  const int32_t ascent = static_cast<int32_t>((static_cast<int32_t>(font.ascent) * px) / static_cast<int32_t>(body));
  int32_t pen = x;
  for (const char* at = text; *at != '\0'; ++at) {
    const uint8_t code = static_cast<uint8_t>(*at);
    if (code < 0x20 || code > 0x7F) continue;
    uint16_t glyph = 0;
    if (ttf::glyph_of(font, code, glyph) != ttf::kOk) continue;
    ttf::Bitmap box;
    if (ttf::render(font, glyph, px, g_aa_rows, static_cast<uint8_t>(kAaRowBytes), kAaMaxWidth, kAaMaxHeight, box) !=
        ttf::kOk) {
      return false;
    }
    const int32_t left = pen + box.left / 2;
    const int32_t top = y + ascent / 2 + box.top / 2;
    for (uint16_t row = 0; 2 * row + 1 < box.height; ++row) {
      aa_row(view, left, top, row, box.width, ink, paper);
    }
    pen += static_cast<int32_t>(ttf::advance(font, glyph, px)) / 2;
  }
  return true;
}

// **The text of a key**, whichever face the band has: an outline draws with its four steps, a table of bits draws as it
// always has (docs/30, docs/90).
void draw_key_text(Canvas& view, const font::Face& face, int32_t x, int32_t y, const char* text, uint8_t scale,
                   uint8_t ink, uint8_t paper, hal::UpdateMode mode) {
  if (text == nullptr || text[0] == '\0') return;
  if (face.outline != nullptr && outline_key_text(view, face, x, y, text, scale, ink, paper)) return;
  draw_text(view, face, x, y, text, scale, ink, mode);
}

// ---- the three icons of the keys that are not letters (docs/90) ----

// **A stroke of `t` pixels between two points, centred on the line** (0.109.0): the block of each step goes half a
// stroke back and half up, because a block pinned at its corner leaves the stroke half a stroke to the right and half
// down —and a cross drawn that way is a cross that sits off the middle of its key, which is what the owner saw on the
// glass— (docs/90, docs/92).
void ink_line(Canvas& view, int32_t x0, int32_t y0, int32_t x1, int32_t y1, int32_t t, uint8_t level) {
  const int32_t back = t / 2;
  const int32_t dx = (x1 > x0) ? (x1 - x0) : (x0 - x1);
  const int32_t dy = (y1 > y0) ? (y1 - y0) : (y0 - y1);
  const int32_t steps = (dx > dy) ? dx : dy;
  if (steps <= 0) {
    put_rect(view, x0 - back, y0 - back, t, t, level);
    return;
  }
  for (int32_t i = 0; i <= steps; ++i) {
    const int32_t px = x0 + ((x1 - x0) * i) / steps;
    const int32_t py = y0 + ((y1 - y0) * i) / steps;
    put_rect(view, px - back, py - back, t, t, level);
  }
}

// **The backspace is the shape of a backspace**: the pentagon of the box it deletes —two arms to a point on the left
// and three straight sides— with a cross in the middle, which is the symbol every screen keyboard carries and none of
// the other keys of this band uses (0.107.0, docs/90, docs/92).
//
// **The cross is measured from the body and not from the box** (0.109.0): it was centred on `head + (w - head) / 2`,
// which counts the point of the pentagon as if the cross could go there, and its arms were a fifth of the height, so
// the two strokes reached the right side of the body and read as one blob pushed to the right. Now the body of the
// pentagon is the region between its three straight sides, the cross takes a third of what is inside it, and the
// stroke is centred on its line (docs/90).
void icon_backspace(Canvas& view, int32_t x, int32_t y, int32_t w, int32_t h, uint8_t level) {
  const int32_t t = (h >= 18) ? 3 : 2;
  // The point of the pentagon: a third of the box, and never a corner.
  int32_t head = w / 3;
  if (head < t * 3) head = t * 3;
  const int32_t mid = y + h / 2;
  const int32_t left = x + head;      // where the body of the box starts
  const int32_t right = x + w - t;    // the inside of its right side
  const int32_t top = y + t;          // under its top side
  const int32_t bottom = y + h - t;   // over its bottom side
  // The two arms of the point, and the three sides of the body joined to them.
  ink_line(view, x + t / 2, mid, left, top, t, level);
  ink_line(view, x + t / 2, mid, left, y + h - t / 2, t, level);
  put_rect(view, left - t / 2, y, right - left + t / 2, t, level);
  put_rect(view, left - t / 2, y + h - t, right - left + t / 2, t, level);
  put_rect(view, right, top - t, t, bottom - top + 2 * t, level);
  // **The cross**, in the middle of the body and clear of its sides.
  const int32_t cx = (left + right) / 2;
  const int32_t cy = (top + bottom) / 2;
  const int32_t inner = ((right - left) < (bottom - top)) ? (right - left) : (bottom - top);
  int32_t arm = inner / 3;
  if (arm < t) arm = t;
  ink_line(view, cx - arm, cy - arm, cx + arm, cy + arm, t, level);
  ink_line(view, cx - arm, cy + arm, cx + arm, cy - arm, t, level);
}

// **The enter is the arrow that turns**: down the right side and along the bottom to the left, which is the symbol of
// a key that ends a line and not the word for it (docs/90).
//
// **One drawing and not two segments** (0.109.0): the bar along the bottom stopped `head` pixels short of the stroke
// that comes down —it was given `2 * arm - head` of width and the stroke is at `cx + arm - t`—, so the key showed a
// corner with a gap in it and a small head beside it. The bar now reaches the stroke, the two meet in the corner of the
// right side, and the head is a triangle whose columns carry the stroke of the bar so that the two are one piece
// (docs/90, docs/92).
void icon_enter(Canvas& view, int32_t x, int32_t y, int32_t w, int32_t h, uint8_t level) {
  const int32_t t = (h >= 18) ? 3 : 2;
  // How long the head is along the bar: a quarter of the box, which leaves the stroke that comes down the rest.
  const int32_t head = ((h < w) ? h : w) / 4;
  const int32_t right = x + w - t;
  // The centre line of the bar, with the room its head needs under it: the head grows a pixel on each side per column.
  const int32_t bar_mid = y + h - head - t / 2;
  put_rect(view, right, y + t / 2, t, bar_mid - (y + t / 2) + t / 2, level);
  put_rect(view, x + head, bar_mid - t / 2, (right + t) - (x + head), t, level);
  for (int32_t i = 0; i < head; ++i) {
    const int32_t tall = t + 2 * i;
    put_rect(view, x + i, bar_mid - tall / 2, 1, tall, level);
  }
}

void draw_icon(Canvas& view, KeyAction action, int32_t x, int32_t y, int32_t w, int32_t h, uint8_t level) {
  switch (action) {
    case KeyAction::kBack:
      icon_backspace(view, x, y, w, h, level);
      break;
    case KeyAction::kEnter:
      icon_enter(view, x, y, w, h, level);
      break;
    case KeyAction::kSpace:
    case KeyAction::kChar:
    case KeyAction::kMode:
    case KeyAction::kCaps:
      break;
  }
}

// **What is pending on the glass before the band touches it, kept aside and given back**: the band is painted on the
// canvas at every present —it is the top layer and has to be there— and none of that paint is a reason to refresh the
// glass. Only the union of what truly changed goes out, and it is `note_band`'s (docs/50, docs/90).
struct DamageKeep {
  uint8_t count = 0;
  Damage region[kMaxDamage];

  void take(Canvas& canvas) {
    count = canvas.damage_count;
    if (count > kMaxDamage) count = kMaxDamage;
    for (uint8_t i = 0; i < count; ++i) region[i] = canvas.damage[i];
  }

  void give_back(Canvas& canvas) {
    canvas.damage_count = count;
    for (uint8_t i = 0; i < count; ++i) canvas.damage[i] = region[i];
  }
};

// **What of the band changed, and nothing else** (0.83.1): a letter typed does not change a pixel of the band.
void Keyboard::note_band(int32_t x, int32_t y, int32_t w, int32_t h) {
  if (w <= 0 || h <= 0) return;
  needs_paint_ = true;
  if (dw_ <= 0 || dh_ <= 0) {
    dx_ = x;
    dy_ = y;
    dw_ = w;
    dh_ = h;
    return;
  }
  const int32_t x1 = ((x + w) > (dx_ + dw_)) ? (x + w) : (dx_ + dw_);
  const int32_t y1 = ((y + h) > (dy_ + dh_)) ? (y + h) : (dy_ + dh_);
  if (x < dx_) dx_ = x;
  if (y < dy_) dy_ = y;
  dw_ = x1 - dx_;
  dh_ = y1 - dy_;
}

void Keyboard::note_the_whole_band() {
  const int32_t top = band_top();
  if (top < 0) return;
  note_band(0, top, static_cast<int32_t>(root().width), static_cast<int32_t>(root().height) - top);
}

void Keyboard::band_may_be_gone(uint16_t x, uint16_t y, uint16_t w, uint16_t h) {
  if (!shown_ || key_h_ == 0) return;
  const int32_t top = band_top();
  if (top < 0) return;
  if (static_cast<int32_t>(y) + static_cast<int32_t>(h) <= top) return;
  if (static_cast<int32_t>(y) >= static_cast<int32_t>(root().height)) return;
  if (w == 0 || static_cast<int32_t>(x) >= static_cast<int32_t>(root().width)) return;
  needs_paint_ = true;
}

// **An app is told when the band takes part of its page and when it gives it back** (0.84.0): `on_resize` is the hook
// that already means "the view is another one, draw it again", and the height it carries is the one `ui.height()` says.
// It is not called from the `attach` of a new page —the band went before that— and an emulator with no interpreter answers
// nothing, which is what `luabind::call_resize` does with no state (docs/30, docs/90).
void tell_the_app(uint16_t before) {
  if (!g_attached) return;
  const uint16_t after = height();
  if (after == before) return;
  luabind::call_resize(width(), after);
}

void Keyboard::measure() {
  const Canvas& view = root();
  if (view.width == 0 || view.height == 0) return;
  const int32_t rows = current_layout().count;
  if (rows <= 0) {
    key_h_ = 0;
    return;
  }
  // **A key is a finger and not a line of text** (0.107.0): forty-four pixels is a row of a table, and the owner said
  // what it does on the glass —*«the keyboard has to be taller and with bigger keys and letters, they can almost not be
  // polsar»*—. This panel reads a finger at about six pixels a millimetre, so a key of sixty-four is a little over a
  // centimetre, which is the smallest a thumb presses without looking (docs/90). The band still never takes more than
  // two fifths of the view, so a small glass shrinks it instead of eating the page.
  int32_t key_h = kKeyHeights[step_];
  const int32_t room = (static_cast<int32_t>(view.height) * 2) / 5;
  if (key_h * rows > room) key_h = room / rows;
  if (key_h < 32) key_h = 32;
  key_h_ = static_cast<uint16_t>(key_h);
}

int32_t Keyboard::band_top() const {
  if (!shown_) return 0;
  if (paints_itself()) return static_cast<int32_t>(root().height) - static_cast<int32_t>(own_height());
  if (key_h_ == 0) return 0;
  return static_cast<int32_t>(root().height) - current_layout().count * static_cast<int32_t>(key_h_);
}

// **The rectangle of the keys of the band that is on the glass now**, the margin of the glass taken off three sides. A
// strip too narrow to keep a margin keeps none —a keyboard with no keys is worse than a key on the border— and then the
// keys are the whole strip, which is what the band was before (docs/92).
KeyArea Keyboard::keys() const {
  KeyArea area;
  const int32_t top = band_top();
  if (top < 0 || key_h_ == 0) return area;
  const uint8_t rows = current_layout().count;
  if (rows == 0) return area;
  area.left = 0;
  area.top = top;
  area.width = static_cast<int32_t>(root().width);
  area.height = static_cast<int32_t>(rows) * static_cast<int32_t>(key_h_);
  area.row_h = static_cast<int32_t>(key_h_);
  const int32_t inner_w = area.width - 2 * kKeyMargin;
  const int32_t inner_h = area.height - kKeyMargin;
  if (inner_w <= kKeyMargin || inner_h <= 0) return area;
  area.left = kKeyMargin;
  area.width = inner_w;
  area.height = inner_h;
  area.row_h = inner_h / static_cast<int32_t>(rows);
  if (area.row_h <= 0) return KeyArea();
  return area;
}

// **What a key says**: a letter, and the letter is in the case the keyboard is in; the two of the mode say
// what they would switch to and not what is on (docs/90).
const char* Keyboard::label_of(const KeyDef& key, char* buffer, size_t cap) const {
  if (key.action == KeyAction::kMode) {
    snprintf(buffer, cap, "%s", (kind_ == kKeyboardNumeric) ? "ABC" : "123");
    return buffer;
  }
  if (key.action == KeyAction::kCaps) {
    snprintf(buffer, cap, "%s", (key.label != nullptr) ? key.label : "");
    return buffer;
  }
  // **And the space says its word** and not a bar of pixels: it is the widest key of the band and the one a finger
  // looks for without reading, so the word fits where a shape would have to be guessed (the paper project's
  // `labelOf`, docs/92).
  if (key.action == KeyAction::kSpace) {
    snprintf(buffer, cap, "%s", "space");
    return buffer;
  }
  char letter = (key.label != nullptr) ? key.label[0] : '\0';
  if (shift_ && letter >= 'a' && letter <= 'z') letter = static_cast<char>(letter - 'a' + 'A');
  buffer[0] = letter;
  buffer[1] = '\0';
  return buffer;
}

// **What a key does**: a letter goes to the box as one number —in the case the keyboard is in— and the
// three that are not letters are the numbers a box understands. The shift is one capital and it lets go,
// and the mode redraws the band with the other alphabet (docs/90).
void Keyboard::press_key(const KeyDef& key) {
  switch (key.action) {
    case KeyAction::kChar: {
      char letter = (key.label != nullptr) ? key.label[0] : '\0';
      if (shift_ && letter >= 'a' && letter <= 'z') letter = static_cast<char>(letter - 'a' + 'A');
      // **A band that types into nothing says so** (0.179.43): `ui_keyboard_typed` answers nothing at all when no object is
      // bound to the band, which is the one failure of this system that is silent everywhere —the letter goes nowhere, the
      // page does not change and no line says why—. The owner asked with the band on the glass and the fingers doing
      // nothing: *«the focus of the keys reaches the keyboard, but it does not let you type with the fingers»* (docs/30, docs/90).
      if (!luabind::ui_keyboard_has_target()) {
        log_printf(pal::kLogWarn, "UI", "the band typed '%c' with no object to type into",
                   (letter != '\0') ? letter : '?');
      }
      luabind::ui_keyboard_typed(static_cast<int>(letter));
      break;
    }
    case KeyAction::kCaps:
      // **A lock and not a shift**: the key turns the alphabet to capitals and leaves it there, and the next press of
      // it takes them back. A shift of one letter is a keyboard of a phone; a page typed into with a dial wants the
      // mode to stay where a person put it (docs/90).
      shift_ = !shift_;
      break;
    case KeyAction::kBack:
      luabind::ui_keyboard_typed(8);
      break;
    case KeyAction::kSpace:
      luabind::ui_keyboard_typed(32);
      break;
    case KeyAction::kEnter:
      luabind::ui_keyboard_typed(13);
      break;
    case KeyAction::kMode: {
      kind_ = (kind_ == kKeyboardNumeric) ? kKeyboardAlpha : kKeyboardNumeric;
      shift_ = false;
      // **The alphabet changes the height of the band and nothing else has to be walked** (0.179.46): the cell of the dial
      // went with the walk, so what is re-measured is the band and what is painted again is the whole of it (docs/30).
      measure();
      break;
    }
  }
  // **A letter, a space, a backspace or the enter do not change the picture of the band**: the app hears the key and
  // the box changes, and the band is the same band. The two that change it are the case and the alphabet (docs/90).
  if (key.action == KeyAction::kCaps || key.action == KeyAction::kMode) note_the_whole_band();
}

// **The key under a point of the view**, which is the cell the paint used: the finger and the glass see the
// same twenty lines (docs/90).
bool Keyboard::key_at(uint16_t x, uint16_t y, int8_t& row, int8_t& index) const {
  if (!shown_ || key_h_ == 0) return false;
  const int32_t top = band_top();
  if (top < 0 || static_cast<int32_t>(y) < top) return false;
  const LayoutDef& current = current_layout();
  // **The margin of the glass is not the keyboard's to press**: a finger on it is a touch of the band that presses
  // nothing, which is what `keyboard_touch` answers, and the page under the band never hears it (docs/90, docs/92).
  const KeyArea area = keys();
  if (area.row_h <= 0 || area.width <= 0) return false;
  if (static_cast<int32_t>(x) < area.left || static_cast<int32_t>(x) >= area.left + area.width) return false;
  if (static_cast<int32_t>(y) < area.top || static_cast<int32_t>(y) >= area.top + area.height) return false;
  const int32_t at_row = (static_cast<int32_t>(y) - area.top) / area.row_h;
  if (at_row < 0 || at_row >= static_cast<int32_t>(current.count)) return false;
  const RowDef& def = current.rows[at_row];
  for (uint8_t i = 0; i < def.count; ++i) {
    int32_t cell_x = 0;
    int32_t cell_w = 0;
    cell_place(area, def, i, cell_x, cell_w);
    if (static_cast<int32_t>(x) >= cell_x && static_cast<int32_t>(x) < cell_x + cell_w) {
      row = static_cast<int8_t>(at_row);
      index = static_cast<int8_t>(i);
      return true;
    }
  }
  return false;
}

// **Who asks for the port when the wired keyboard wakes up** (0.189.21): the app that is on the glass, or the prompt when there is
// none —a box with the focus is always a page's, but the name has to be said anyway, and this is the same one the kernel puts
// on `serial.claim()` from Lua (docs/30, docs/50).
const char* the_one_in_front() {
  const char* id = luabind::app_id();
  return (id != nullptr && id[0] != '\0') ? id : "the prompt";
}

bool Keyboard::show(uint8_t kind) {
  // **The wire keyboard needs neither glass nor font: only the port** (0.189.21). It comes up when a box that takes keys
  // takes the focus —the same moment the band would— and what it does is take the wire: the system stops writing there and
  // what a person types goes to the box. No `g_attached` and no face, because nothing is drawn (docs/30, docs/50, docs/90).
  if (is_the_wire()) {
    kind_ = (kind == kKeyboardNumeric) ? kKeyboardNumeric : kKeyboardAlpha;
    if (shown_) return true;
    shown_ = true;
    held_ = false;
    needs_paint_ = false;
    clean_ = false;
    dx_ = dy_ = dw_ = dh_ = 0;
    const bool was_taken = serial::claimed();
    const char* mine = the_one_in_front();
    if (!serial::claim(mine, "the serial keyboard is up")) {
      // **A port that is already someone else's is not taken**: the box stays focused and the wire stays where it is; the log says who
      // has it, and the person typing gets nothing because a wire with two owners is not a wire (docs/30).
      shown_ = false;
      return false;
    }
    wire_claimed_ = !was_taken;
    // **The name it has been taken with, saved here** (0.199.2): it is this one that gives it back, and not whoever is in front when the box
    // closes (docs/30, docs/50).
    size_t at = 0;
    for (; mine != nullptr && mine[at] != '\0' && at + 1 < sizeof(wire_owner_); ++at) wire_owner_[at] = mine[at];
    wire_owner_[at] = '\0';
    return true;
  }
  if (!g_attached || root().bits == nullptr) return false;
  const uint16_t before = height();
  kind_ = (kind == kKeyboardNumeric) ? kKeyboardNumeric : kKeyboardAlpha;
  shift_ = false;
  measure();
  if (key_h_ == 0) return false;
  shown_ = true;
  held_ = false;
  down_row_ = -1;
  down_index_ = -1;
  wandered_ = false;
  // **The band arrives on top of a page and what is under it is not its own** (0.179.82): its first paint is the one that has to land on
  // the level, so it takes the clean of the band's own rectangle and not the reduced pass (docs/50, docs/90).
  clean_ = true;
  // **The face of the band is read once per time it comes up**: the file is nine kilobytes and it is kept while the
  // keyboard is on the glass (docs/30, docs/75).
  keyboard_face();
  note_the_whole_band();
  invalidate(0);
  tell_the_app(before);
  return true;
}

bool Keyboard::hide() {
  // **And when the box loses the focus, the port goes back to the system** (0.189.21): the same moment the band would go down, the claim
  // goes with it —and only the claim of the name that took it, so a port an app asked for itself is not given back by a
  // keyboard that never had it— (docs/30, docs/50).
  if (is_the_wire()) {
    const bool was_the_wire = shown_;
    shown_ = false;
    held_ = false;
    if (was_the_wire && wire_claimed_) (void)serial::release_owner(wire_owner_, "the box let the wire go");
    wire_claimed_ = false;
    wire_owner_[0] = '\0';
    return true;
  }
  const uint16_t before = height();
  const bool was = shown_;
  shown_ = false;
  held_ = false;
  down_row_ = -1;
  down_index_ = -1;
  wandered_ = false;
  // **The promise of a page ends with the band** (1.1.82): `kb.keep` is the page saying that the band is its paper, and a page
  // that goes away cannot leave it said for the one that comes next —the pause of an app with the band on top belongs to the system and not to an object that
  // outlives the page that asked for it— (docs/30, docs/90).
  kept_ = false;
  // **And what the page said of the band goes with the same promise** (1.1.83): the learning mode, the letter a page is
  // teaching and whether the band writes are the page's, and the one that comes next has not said them.
  forget_the_page();
  // **And the capture of the band goes away with the band** (0.192.88): a box that nobody drains is a ring that fills up with the points
  // of a page that is not drawing, and the drawing of the page that comes next has to start on a clean buffer (docs/30, docs/50).
  if (paints_itself()) touch::uncapture(touch::CaptureOwner::kTheKeyboard);
  release_keyboard_face();
  if (was) {
    needs_paint_ = true;
    invalidate(0);
    tell_the_app(before);
  }
  return true;
}

uint16_t Keyboard::height() const {
  // **The wire takes no rows of the glass**: an app that lays its page above `keyboard_height()` gets the whole view, which is
  // the point of a keyboard that is not on the glass (docs/30, docs/90).
  if (is_the_wire()) return 0;
  if (!shown_) return 0;
  // **And the band that draws itself knows how tall it is** (0.192.71): two surfaces and a line are not four rows of keys.
  if (paints_itself()) return own_height();
  return static_cast<uint16_t>(current_layout().count * static_cast<int32_t>(key_h_));
}

// **The keyboard is painted over the page and not in it**: the tree is composed first, and the band goes on
// the glass after it, so a control of the page under the band is covered and does not have to know that the
// keyboard is there (docs/90).
void Keyboard::paint() {
  // **The wire keyboard is not painted, because it is not there** (0.189.21).
  if (is_the_wire()) return;
  if (!shown_) return;
  if (!paints_itself() && key_h_ == 0) return;
  Canvas& view = root();
  if (view.bits == nullptr || view.width == 0) return;
  // **A band is a picture that changes when it changes and not on every present** (0.84.4): a letter typed does not
  // touch it —the box is the one that changes—, and redrawing forty glyphs of a face of outlines on the turn of a
  // blinking caret is the page paying for the keyboard. It is drawn when it comes up, when the case or the alphabet
  // changes, and when the page under it is wiped, which is what `needs_paint_` says (docs/50, docs/90).
  if (!needs_paint_) return;
  const int32_t top = band_top();
  if (top < 0) return;
  // **And nothing while the finger draws** (1.1.79, the owner: *«you must not draw anything while the user is making the drawing. It is the same bus and you lose
  // precision in reading the finger»*): a band that painted here lost the points of the stroke it was in the middle of, and what is
  // painted waits for the turn in which the finger has already been lifted (docs/30, docs/50).
  if (the_finger_is_drawing()) return;
  needs_paint_ = false;
  // **The band is painted with the wash of the levels and not with the quick one**: a key that changes the number
  // or the case of the letters puts new ink where the old letters were, and a `du` leaves the old ones showing
  // through —two keyboards on one band, which is what the emulator showed when the mode was switched— (docs/50,
  // docs/90). It costs the nine or ten thousand pixels of the band and not the page.
  // **And the wash is `gld16` and not `gl16`** (0.85.4): both clean the sixteen levels the letters are drawn in, and
  // `gl16` does it with two blinks of the whole band —which is what a person sees on every MAY and every `123`— and
  // `gld16` does it without one. It is the rule of this project: nothing that flickers reaches the glass (docs/92).
  // **AND IT IS THE QUICK MODE FOR REAL** (0.179.36): a `du` costs a hundred and twenty milliseconds and **keeps two sixteenths
  // of what it finds** —a white key over a letter of before lands at level thirteen and not at fifteen—, so the quick mode
  // cannot erase a band; `gld16` keeps one sixteenth, lands on the level and has no flash, and it is the quickest of the
  // three that erase (docs/50). What the two tones of the band buy is that this one pass is enough: with its four shades,
  // a letter of before left a grey that read as a second keyboard (docs/50, docs/90).
  const hal::UpdateMode mode = clean_ ? hal::UpdateMode::kGc16 : hal::UpdateMode::kGld16;
  clean_ = false;
  // **What draws itself paints its band and that is it** (0.192.71): the wash, the two rows of ink that say where the page
  // ends and the paper are the parent's —a band is a band—, and the content is the child's (docs/90).
  if (paints_itself()) {
    DamageKeep keep;
    keep.take(view);
    draw_fill_rect(view, 0, static_cast<uint16_t>(top), view.width, own_height(), 15, mode);
    put_rect(view, 0, top, view.width, 2, 0);
    paint_own(view, top, mode);
    keep.give_back(view);
    // **And the box of the band is what goes to the glass** (0.192.71, and whole since 0.192.85): the wash of the page is the
    // page's damage and this is the band's own, which means a band that paints itself and is not marked **never reaches the panel**. The
    // mark was the one of the `dw_`/`dh_` that somebody else had noted down, and a band that repaints itself —`own_turn`, which is what
    // closes the letter when the finger stops, and what writes the line with the character it has read— notes none down: what had been
    // painted on the canvas did not reach the glass and the line stayed with the previous character. A band that paints itself whole is marked
    // whole, which is exactly what has been drawn (docs/50, docs/90).
    mark_box(view, 0, top, view.width, own_height(), mode);
    dw_ = 0;
    dh_ = 0;
    return;
  }
  const font::Face& face = keyboard_face();
  const LayoutDef& current = current_layout();
  const int32_t key_h = static_cast<int32_t>(key_h_);
  DamageKeep keep;
  keep.take(view);
  const int32_t band = current.count * key_h;
  draw_fill_rect(view, 0, static_cast<uint16_t>(top), view.width, static_cast<uint16_t>(band), 15, mode);
  // **Two pixels of ink over the band**: the page ends here, and the keyboard has to have a beginning that does not
  // depend on what an app painted above it (the paper project: `bounds_.top()` and two rows, docs/92).
  put_rect(view, 0, top, view.width, 2, 0);
  const int32_t body = static_cast<int32_t>((face.height != 0) ? face.height : font::kGlyphHeight);
  const KeyArea area = keys();
  if (area.width <= 0 || area.row_h <= 0) {
    keep.give_back(view);
    return;
  }
  for (uint8_t row = 0; row < current.count; ++row) {
    const RowDef& def = current.rows[row];
    int32_t y = 0;
    int32_t h = 0;
    cell_row(area, current.count, row, y, h);
    for (uint8_t i = 0; i < def.count; ++i) {
      int32_t x = 0;
      int32_t w = 0;
      cell_place(area, def, i, x, w);
      if (w <= 2 || h <= 2) continue;
      const KeyDef& key = def.keys[i];
      // **The keys are a grid and not forty-five little boxes** (the paper project, docs/92): a key that is not lit
      // draws **one pixel of ink on its left edge** —the line that separates it from the key beside it— and nothing else.
      // A frame round every key is ten thousand pixels of edge to paint a band that has to be seen and is not the one
      // that matters, and the grid costs a third of that and reads as well or better. The rule of this house is the
      // form and not the ink.
      //
      // **And the key the dial is on is the whole cell in ink with its letter in paper**: on this glass there is
      // nothing else to say "this is the one", and the same block says the capitals are on (docs/90).
      // **And the band does not say where the dial is because the dial is not there** (0.179.46): the block that marked the chosen key is
      // gone with the walk —the band is pressed with a finger— and the only block left is the one of the capitals, which is
      // a lock the person turned on and a state of the band they have to be able to read (docs/30, docs/90).
      const bool lit = (key.action == KeyAction::kCaps && shift_);
      if (lit) {
        draw_fill_rect(view, static_cast<uint16_t>(x), static_cast<uint16_t>(y), static_cast<uint16_t>(w),
                       static_cast<uint16_t>(h), 0, mode);
      } else {
        put_rect(view, x, y, 1, h, 0);
      }
      const uint8_t ink = lit ? 15 : 0;
      const uint8_t paper = lit ? 0 : 15;
      char label[8];
      const char* shown = label_of(key, label, sizeof(label));
      if (shown[0] != '\0') {
        // **A word of a key is smaller than its letter**: `123`, `MAY` and `space` are three cells and more, and a
        // letter is one, and the body that fits one of them is not the body that fits five (docs/90).
        // **A letter takes the height of its key and a word takes two steps less** (0.107.0): a letter was capped at
        // two steps of a key of forty-four, which is eighteen pixels tall on a band of a hundred and seventy-six —the
        // letters of a keyboard nobody can read from arm's length—. Now the height of the cell decides, and the word
        // of a key (`123`, `MAY`, `space`) is two steps under its letter so that it fits a cell of five or six
        // characters wide (docs/90, docs/92).
        const bool word = shown[1] != '\0';
        const int32_t room_text = w - 8;
        uint8_t scale = static_cast<uint8_t>((h - 8) / body);
        if (word && scale > 2) scale = static_cast<uint8_t>(scale - 2);
        if (scale < 2) scale = 2;
        if (scale > kKeyTextScale) scale = kKeyTextScale;
        int32_t taken = static_cast<int32_t>(font::width(face, shown, scale));
        while (scale > 1 && taken > room_text) {
          --scale;
          taken = static_cast<int32_t>(font::width(face, shown, scale));
        }
        const int32_t line_h = body * scale;
        const int32_t at_x = x + (w - taken) / 2;
        // **The letters sit on the line and the line sits in the key**: a face of outlines is measured from the top
        // of its body, and the ink of a capital starts a fifth of it below that —a fixed share of the line, so the
        // same rule holds at every size— (docs/90).
        int32_t at_y = y + (h - line_h) / 2;
        if (face.outline != nullptr) at_y -= (line_h * 6) / 100;
        if (at_y < area.top) continue;
        draw_key_text(view, face, at_x, at_y, shown, scale, ink, paper, mode);
      } else {
        // **A key with no word is a shape**: a square of two fifths of the height of the key, centred, and never wider
        // than the key less its air —which is what the three drawn keys are: the back, the enter and the space— (the
        // paper project's `iconBox`, docs/92).
        // **Three fifths of the key and not two** (0.109.0): a symbol of twenty-five pixels in a key of sixty-four is a
        // pentagon and a cross that touch each other, and the two strokes of the cross need the room to be two strokes
        // (docs/90).
        int32_t side = (h * 3) / 5;
        const int32_t room_icon = w - 8;
        if (side > room_icon) side = room_icon;
        if (side < 5) side = 5;
        draw_icon(view, key.action, x + (w - side) / 2, y + (h - side) / 2, side, side, ink);
      }
    }
    // **And the line that separates this row from the one under it**, as wide as the keys and not as the band: a line
    // that ran the whole strip would cross the margin the keys do not use, which is what the paper project found on
    // its own keyboard (docs/92).
    if ((row + 1) < current.count) put_rect(view, area.left, y + h, area.width, 1, 0);
  }
  keep.give_back(view);
  // **Only what changed of it goes to the glass**, and with the levels' wash: the band is a picture of nine thousand
  // pixels and the three keys a finger moves are a tenth of it (docs/50, docs/90).
  if (dw_ > 0 && dh_ > 0) {
    mark_box(view, dx_, dy_, dw_, dh_, mode);
    dw_ = 0;
    dh_ = 0;
  }
}

// **The finger lifts**: what it was pressing is pressed now, and a finger that walked is a swipe of the band and no
// letter at all (27/12/2026, the owner: *«Swipe amunt començant sobre el teclat => ampliar teclat»*) (docs/30, docs/90).
bool Keyboard::let_go() {
  const bool was = held_;
  held_ = false;
  noted_a_miss_ = false;
  if (!was) return false;
  const int8_t row = down_row_;
  const int8_t index = down_index_;
  down_row_ = -1;
  down_index_ = -1;
  if (!wandered_) {
    const LayoutDef& current = current_layout();
    if (row >= 0 && index >= 0 && row < static_cast<int8_t>(current.count) &&
        index < static_cast<int8_t>(current.rows[row].count)) {
      press_key(current.rows[row].keys[index]);
    }
    return true;
  }
  // **El dit ha caminat**: the band is the bottom of the glass, so the way a swipe goes is up and that is what makes the
  // keys one step taller (docs/30, docs/90).
  const int32_t walked = static_cast<int32_t>(last_y_) - static_cast<int32_t>(down_y_);
  if (walked <= -kKeySwipePx) step_by(1);
  return true;
}

void Keyboard::forget() {
  // **The band that draws itself has its own finger** (0.192.71): a stroke of the hand band ends where the glass says the
  // finger is gone, and that is what the kernel does with the band of keys (docs/30, docs/90).
  if (paints_itself()) {
    (void)own_touch(0, 0, false);
    return;
  }
  held_ = false;
  noted_a_miss_ = false;
  wandered_ = false;
  down_row_ = -1;
  down_index_ = -1;
}

// **One step of the size of the band** (27/12/2026): the key is measured again, the band is painted whole and the page is
// told, because the rows the band takes are rows the page does not have (docs/30, docs/90).
void Keyboard::step_by(int32_t by) {
  const int32_t next = static_cast<int32_t>(step_) + by;
  if (next < 0 || next >= static_cast<int32_t>(kKeySteps)) return;
  if (static_cast<uint8_t>(next) == step_) return;
  const uint16_t before = height();
  step_ = static_cast<uint8_t>(next);
  if (shown_) measure();
  if (shown_ && key_h_ == 0) return;
  clean_ = true;
  note_the_whole_band();
  invalidate(0);
  tell_the_app(before);
}

// **A swipe down that ends over the band** (27/12/2026, the owner: *«Swipe avall que acaba sobre el teclat => encongir
// teclat»*): the contact began on the page and is the band's from the moment it ends on the keys, and the page under it
// hears neither the drag nor a tap. **At the smallest step the band keeps nothing**: the contact is the page's again.
bool Keyboard::took_the_swipe(uint16_t y, int32_t dx, int32_t dy) {
  if (!shown_ || is_the_wire() || paints_itself()) return false;
  if (dy < kKeySwipePx || dx > kKeySwipePx || dx < -kKeySwipePx) return false;
  const int32_t top = band_top();
  if (top < 0 || static_cast<int32_t>(y) < top) return false;
  if (step_ == 0) return false;
  step_by(-1);
  return true;
}

bool Keyboard::touch(uint16_t x, uint16_t y, bool down) {
  // **No hi ha res a tocar**: the band of the wire is the other end of a cable (0.189.21).
  if (is_the_wire()) return false;
  // **Nothing is written to the log here for every frame** (0.192.87, the owner, log in hand: *«Please do not slow down the readings of the
  // touch panel by dirtying the log and the serial with a stupidity. The most important thing at that moment is to read as accurately as possible
  // and the greatest number of samples possible»*). There was a diagnostic line per contact that said where the finger had fallen, and with a
  // band that paints itself —which returns before marking itself as pressed— it came out **on every frame**, which means a hundred times per second
  // of writing to the serial port in the middle of the touch path. What rules at that moment is the sample (docs/30, docs/50, docs/90).
  if (!shown_) return false;
  // **A band that draws itself receives the whole finger, frames and all** (0.192.71): a strip of keys is asked once, where the
  // finger landed, because one press is one key; a surface a letter is drawn on needs **every frame of the path**, and the band
  // that draws knows where its surfaces are (docs/30, docs/90).
  if (paints_itself()) return own_touch(x, y, down);
  if (!down) return let_go();
  // **One press is one key**: the glass hands a frame over once per scan while the finger is there, and a
  // keyboard that typed on every one of them would type a letter per scan of a held finger (docs/50,
  // docs/90). The finger of the emulator is the same: a click is a frame and a held button is a run of them.
  // **And the frames are the path of the finger** (27/12/2026): a finger that walks more than the slop is a swipe of the
  // band —the keys grow and a key pressed on the way is no letter—, which is why the press waits for the lift (docs/90).
  if (held_) {
    last_x_ = x;
    last_y_ = y;
    const int32_t moved_x = static_cast<int32_t>(x) - static_cast<int32_t>(down_x_);
    const int32_t moved_y = static_cast<int32_t>(y) - static_cast<int32_t>(down_y_);
    if (moved_x > kKeySwipePx || moved_x < -kKeySwipePx || moved_y > kKeySwipePx || moved_y < -kKeySwipePx) {
      wandered_ = true;
    }
    return true;
  }
  down_x_ = x;
  down_y_ = y;
  last_x_ = x;
  last_y_ = y;
  wandered_ = false;
  down_row_ = -1;
  down_index_ = -1;
  int8_t row = 0;
  int8_t index = 0;
  if (!key_at(x, y, row, index)) {
    // **A finger on the band that is not on a key is still the keyboard's**: the page under the band must
    // not be pressed through it (docs/90).
    const int32_t top = band_top();
    const bool inside = (top >= 0) && (static_cast<int32_t>(y) >= top);
    // **And a finger inside the band that lands on no key says where it landed** (0.179.43): this call answers false for a
    // point above the band —which is the page's, and the band must not take it— and for a point **inside** its rows that
    // falls in its margins or between two cells. The two look the same on the glass and they are not the same thing: the
    // first is a page that works, and the second is a band that eats a finger and types nothing. It was asked with the
    // band up and the fingers doing nothing —*«it does not let you type with the fingers»*— and one line here says which of the two
    // it is (docs/50, docs/90).
    // **And neither when a finger falls on a margin**, which is also one frame after another while the finger is there: what is said, is said once
    // vegada per contacte i no per marc (docs/50, docs/90).
    if (inside && !noted_a_miss_) {
      noted_a_miss_ = true;
      log_printf(pal::kLogDebug, "UI", "a finger at %u,%u is inside the band and on no key (band from %d, %u rows of %d)",
                 static_cast<unsigned>(x), static_cast<unsigned>(y), static_cast<int>(top),
                 static_cast<unsigned>(current_layout().count), static_cast<int>(key_h_));
    }
    return inside;
  }
  held_ = true;
  down_row_ = row;
  down_index_ = index;
  // **THE FINGER WRITES AND MOVES NOTHING OF THE BAND** (0.179.36): the chosen cell of the band is the pointer of the dial, and a
  // finger is its own pointer. Moving it on the key a finger pressed repainted **two cells of the band for every letter
  // written** —a `gld16` of four hundred and fifty milliseconds on the one thing on this glass that is written with—,
  // and the letter arriving in the box is the answer a finger needs. What a finger may still change is the case or the
  // alphabet, which is a band painted again and what the owner asked to keep (docs/50, docs/90).
  // **And the key is pressed when the finger lifts** (27/12/2026): what is kept here is which one it is (docs/30, docs/90).
  return true;
}

// **The dial does not write on the software keyboard** (0.179.46): the owner took the block and the walk away —*«I do not want a selector
// with physical buttons on the software keyboard, on the software keyboard I only want finger taps»*—, so the keys of the board do
// not reach the band at all: they walk the controls of the page, and a box a person has entered takes them as the caret
// (`ui_step_caret`: left and right in a box of one line, a row up and down in a box of several lines keeping the column it
// came from). What is left of the band's own state is the case and the alphabet, which a finger turns (docs/30, docs/90).

}  // namespace

bool keyboard_show(uint8_t kind) { return g_keyboard->show(kind); }

bool keyboard_hide() { return g_keyboard->hide(); }

bool keyboard_visible() { return g_keyboard->visible(); }

uint16_t keyboard_height() { return g_keyboard->height(); }

// **The options of the hand keyboard and its last drawing** (1.1.69): the door the interpreter and the pages use, and behind it
// the same object the system paints —the band of `handwrite` and not a copy— (docs/30, docs/70).
bool keyboard_learning() { return g_handwrite.learning(); }

void keyboard_set_learning(bool on) {
  g_handwrite.set_learning(on);
  log_printf(pal::kLogInfo, "UI", "the hand band %s what it draws", on ? "learns" : "writes");
}

void keyboard_teach(char text) { g_handwrite.teach(text); }

void keyboard_set_write(bool on) { g_handwrite.set_write(on); }

bool keyboard_last_ink(ink::Reading& out) {
  g_handwrite.last_ink(out);
  return out.any;
}

// **The drawing that it was not** (1.1.75): a page that sees a wrong letter can throw the drawing away before it is judged, and what
// cannot be left is a half-done reading waiting for a page that no longer wants it (docs/30).
void keyboard_clear_ink() { g_handwrite.clear_the_ink(); }

// **A page that lives with the band** (1.1.75): the page asked for the band and keeps it, which means the focus that goes to
// a button of the page is not a reason to close it nor to forget the box it writes into (docs/30, docs/90).
bool keyboard_kept() { return g_keyboard->kept(); }
void keyboard_set_kept(bool on) { g_keyboard->set_kept(on); }

void keyboard_paint() { g_keyboard->paint(); }

bool keyboard_owes_paint() { return g_keyboard->owes(); }

bool keyboard_touch(uint16_t x, uint16_t y, bool down) { return g_keyboard->touch(x, y, down); }

// **The finger of the band, when it is a reset and when it is a swipe** (27/12/2026): the band presses its key when the
// finger lifts, so the two calls of the router that only say «there is no finger here any more» must not press the key
// of the contact before (docs/30, docs/90).
void keyboard_forget() { g_keyboard->forget(); }

bool keyboard_took_the_swipe(uint16_t y, int32_t dx, int32_t dy) {
  return g_keyboard->took_the_swipe(y, dx, dy);
}

uint8_t keyboard_count() { return kKeyboardCount; }

const char* keyboard_at(uint8_t index) {
  return (index < kKeyboardCount) ? g_keyboards[index]->id() : nullptr;
}

const char* keyboard_current() { return g_keyboard->id(); }

// **El teclat del cable, preguntat i alimentat** (0.189.21): while the `serial` keyboard is the one chosen and a box took the
// focus, the bytes that arrive on the port are the box's and nothing else —no prompt, no console of the app— and this is the
// pair the shell's feed asks (docs/30, docs/50).
bool keyboard_is_the_wire() { return g_keyboard->is_the_wire() && g_keyboard->visible(); }

// **A byte of the port is a key of the focused box**: the same door the band uses (`luabind::ui_keyboard_typed`), so
// the box is edited by one layer and not by two. `\r` and `\n` are the enter, the delete arrives as eight or as one hundred
// and twenty-seven, and **anything that is not ascii is dropped**: the door of the key takes one letter below one hundred and
// twenty-seven and half of a UTF-8 letter in a box is worse than nothing (docs/30, docs/90).
bool keyboard_type_the_wire(const char* data, size_t len) {
  if (data == nullptr || !keyboard_is_the_wire()) return false;
  for (size_t i = 0; i < len; ++i) {
    const int byte = static_cast<uint8_t>(data[i]);
    if (byte == '\r' || byte == '\n') {
      luabind::ui_keyboard_typed(13);
      // **And the chunk ends where the edition ends** (1.1.43): an enter that ends the edition takes the target and the band with it
      // —unless the box said it keeps them (`on_enter` returning true)—, which means the bytes that come after in the same
      // chunk are from no box: they stay here and it is said, because a paste of two lines that loses one is a port that
      // menteix (docs/30, docs/50, docs/90).
      if (!keyboard_is_the_wire()) {
        if (i + 1 < len) {
          log_printf(pal::kLogInfo, "UI", "the box ended its edition at the enter: %u byte(s) of the same line go nowhere",
                     static_cast<unsigned>(len - i - 1));
        }
        return true;
      }
    } else if (byte == 8 || byte == 127) {
      luabind::ui_keyboard_typed(8);
    } else if (byte >= 32 && byte < 127) {
      luabind::ui_keyboard_typed(byte);
    }
  }
  return true;
}

// **Selecting a keyboard is selecting the object the band talks to** (0.93.0): the state of the one that goes is its
// own and does not leak into the next, and a band that is on the glass is taken down and put up again with the same
// alphabet so the page above it does not lose its height for a frame. The list is the children themselves, so a new
// keyboard is one more row and no other code learns its name (docs/30, docs/90).
bool keyboard_select(const char* id) {
  if (id == nullptr) return false;
  for (uint8_t i = 0; i < kKeyboardCount; ++i) {
    if (strcmp(g_keyboards[i]->id(), id) != 0) continue;
    if (g_keyboards[i] == g_keyboard) return true;
    const bool was = g_keyboard->visible();
    const uint8_t kind = g_keyboard->kind();
    if (was) g_keyboard->hide();
    g_keyboard = g_keyboards[i];
    if (was) g_keyboard->show(kind);
    return true;
  }
  return false;
}

//
// **A strip of dots with the one you are on bigger**, and nothing at all when there is one page: a single dot
// says nothing and it costs a paint of the panel to say it (docs/90).
namespace {

// **A disc of ink, row by row**: the kernel has no floating point and a circle of eight pixels is a square with the
// corners taken off (docs/90). The strip needs it twice for every ball —the edge and the paper inside it— and it **marks
// no region**: the strip owes one rectangle and the caller says it (docs/30, docs/90).
void put_disc(Canvas& canvas, int32_t cx, int32_t cy, int32_t radius, uint8_t level) {
  if (radius <= 0) {
    put_rect(canvas, cx, cy, 1, 1, level);
    return;
  }
  for (int32_t row = -radius; row <= radius; ++row) {
    const int32_t wide = radius * radius - row * row;
    int32_t half = 0;
    while ((half + 1) * (half + 1) <= wide) ++half;
    put_rect(canvas, cx - half, cy + row, half * 2 + 1, 1, level);
  }
}

}  // namespace

// **The paginator of the system** (0.174.2): the balls of the paper project threaded on a rod, the page that is read
// bigger and solid, the lines of marks that close a window of pages too long to show, and the air under the balls. It
// was the body of `dots_draw` and it is now a function of a box, so **the foot of a list and the `ui.dots` control are
// one drawing** and not two that can drift (docs/30, docs/92).
bool paint_dots(Canvas& canvas, int32_t x, int32_t y, int32_t width, int32_t ball, uint16_t pages,
                uint16_t current, uint8_t level, uint8_t background, hal::UpdateMode mode) {
  if (pages <= 1 || width <= 0 || ball <= 0) return false;

  // **What it is asked for is the ball of the page that is read, and every other number is a fraction of it** (0.174.2):
  // the design settled the sizes against each other —the ball of the open page of 25, the others of 19, a ring of 2, a rod
  // of 3 and an air of 7— and a strip asked for a smaller ball keeps the shape instead of losing the numbers that make it
  // one paginator. The foot of a list asks for the ball its band holds and the `ui.dots` control for the one its box is
  // designed around (docs/30, docs/92 §27).
  const auto of = [ball](int32_t value) {
    return (value * ball) / kDotBig;
  };
  int32_t small = of(kDotSmall);
  int32_t big = ball;
  int32_t ring = of(kDotRing);
  int32_t rod = of(kDotRod);
  int32_t gap = of(kDotGap);
  if (small < 3) small = 3;
  if (big < small + 2) big = small + 2;
  if (ring < 1) ring = 1;
  if (rod < 1) rod = 1;
  if (gap < 2) gap = 2;
  // **What the strip can say, and a window when there is more** (0.94.1): with the pages that do not fit the strip
  // used to run off both edges of its box, and a counter that leaves the glass is not a counter. It shows as many
  // balls as fit —never fewer than one— and, when there are more pages than that, the window of them that holds the
  // open page, so the strip is always inside its box and the page a person is on is always one of the balls
  // (docs/30, docs/90).
  const int32_t step = big + gap;
  int32_t fits = (width + gap) / step;
  if (fits < 1) fits = 1;
  // **And the pages that do not fit say so with a line that closes** (0.139.0): the strip of the paper project ends
  // the window it cannot fill with **three balls that get smaller**, and those marks are what tells a person "there
  // are more pages than balls" —the owner, 7/11: *«when there are too many pages, the original paginator makes a line with
  // level marks»*—. The foot of the reader of the paper writes them beside a ball of 12 as **8, 6 and 4**
  // (`FOOT_TRAIL`), with **4** of air between two and **8** from the strip, and that is 2/3, 1/2 and 1/3 of the ball,
  // an air of a third and a separation of two thirds: at the ball of 25 of this strip they are **16, 12 and 8**, with
  // **8** of air and **16** of separation, and the drawing closes with the same look (docs/30, docs/46).
  const int32_t trail[3] = {(big * 2) / 3, big / 2, big / 3};
  const int32_t trailAir = big / 3;
  const int32_t trailSpace = (big * 2) / 3;
  const int32_t trailW = trailSpace + trail[0] + trail[1] + trail[2] + trailAir * 2;
  // **The window shrinks so the marks fit at both ends**, which is the widest case: a strip that asked for the marks
  // on one side only would change its width while the page turns, and a strip that moves is worse than a small ball.
  // A box too narrow for the three marks keeps the plain window of 0.94.1 —it says "many" with the page that is read
  // and nothing else— (docs/30, docs/90).
  int32_t shown = fits;
  const int32_t with_trails = (width - 2 * trailW + gap) / step;
  const bool many = (static_cast<int32_t>(pages) > fits) && (with_trails >= 3);
  if (many) shown = with_trails;
  if (shown > static_cast<int32_t>(pages)) shown = static_cast<int32_t>(pages);
  int32_t first = 0;
  if (shown < static_cast<int32_t>(pages)) {
    first = static_cast<int32_t>(current) - 1 - shown / 2;
    if (first < 0) first = 0;
    const int32_t most = static_cast<int32_t>(pages) - shown;
    if (first > most) first = most;
  }
  const int32_t total = shown * step - gap;
  // **The strip is centred in its box**, and the box's own place is the one this drawing was given (0.174.2): a list
  // hands it the band of its foot and the `ui.dots` control hands it the whole control, and neither of them knows how
  // wide what it says will be (docs/30).
  int32_t at = x + (width - total) / 2 + big / 2;
  // **And the strip is at the top of its box** (the owner, 11/11: *«Let the dots (circles) that mark pages be a
  // little higher up, they are stuck to the bottom part»*): what is left over of the height is the air **under** it and
  // not around it, so the strip keeps that air whichever box it is given (docs/90, docs/92).
  const int32_t middle = y + big / 2;
  const int32_t from = at;
  // **The rod goes first and the balls on top of it**: it is drawn before them, so what is seen of it is the air
  // between two balls and nothing else —the edge of every ball is what threads them onto it—, and a rod drawn after
  // would cross the middle of each one (docs/90).
  const int32_t to = at + (shown - 1) * step;
  for (int32_t t = 0; t < rod; ++t) {
    put_rect(canvas, from, middle - rod / 2 + t, to - from + 1, 1, level);
  }
  for (int32_t i = 0; i < shown; ++i) {
    const bool here = (first + i + 1 == static_cast<int32_t>(current));
    const int32_t radius = (here ? big : small) / 2;
    // The ring first, as a disc of ink: the body is the same disc two pixels smaller and what is left of the first one
    // is the ring. The page that is read has no paper inside it, and that is what says which one it is.
    put_disc(canvas, at, middle, radius, level);
    if (!here && radius > ring) put_disc(canvas, at, middle, radius - ring, background);
    at += step;
  }
  // **The marks of "there are more"**, at the ends the window does not reach: they are drawn in the air the window
  // reserved for them, after the strip, and they are the same ball only smaller, so the drawing of the strip is one
  // drawing and not two (docs/30).
  int32_t markFrom = from - big / 2;
  int32_t markTo = to + big / 2;
  if (many && first > 0) {
    int32_t tx = markFrom - trailSpace;
    for (int32_t k = 0; k < 3; ++k) {
      tx -= trail[k];
      put_disc(canvas, tx + trail[k] / 2, middle, trail[k] / 2, level);
      if (k < 2) tx -= trailAir;
      markFrom = tx;
    }
  }
  if (many && first + shown < static_cast<int32_t>(pages)) {
    int32_t tx = markTo + trailSpace;
    for (int32_t k = 0; k < 3; ++k) {
      put_disc(canvas, tx + trail[k] / 2, middle, trail[k] / 2, level);
      tx += trail[k];
      if (k < 2) tx += trailAir;
    }
    markTo = tx;
  }
  // **One region for the strip and not one per ball** (0.94.1): with a ball made of two discs, a rod and up to six
  // marks the regions would pass the eight the canvas holds, and past them the whole page becomes one paint of the
  // quality that cannot look wrong —a wash of the panel for a page turn—. The strip is one control and it owes one
  // rectangle: the box of the balls and their marks, not the air under them (docs/30, docs/90).
  mark_box(canvas, markFrom, middle - big / 2, markTo - markFrom + 1, big, mode);
  return true;
}

// **The strip of a page** (0.112.0): the control fills its box with its paper and asks the system for the paginator,
// which is the same drawing the foot of a list makes (0.174.2, docs/30, docs/90).
bool dots_draw(int16_t slot, uint16_t pages, uint16_t current, uint8_t level, uint8_t background) {
  if (!live(slot) || level > 15 || background > 15) return false;
  const Canvas& strip = g_canvases[slot];
  const int32_t width = strip.width;
  const int32_t height = strip.height;
  if (width == 0 || height == 0) return true;
  const DrawTarget target = open_draw(slot);
  if (target.canvas == nullptr) return false;
  const hal::UpdateMode mode = hal::UpdateMode::kDu;
  // **A strip with one page still owes its paper** (0.176.0): it is a control and its box is covered like the box of a list
  // with no rows —the reader of a book whose chapter is one page long found the balls of the chapter before on the
  // glass, because a control that paints nothing paints nothing over what it had— (docs/30, docs/90).
  draw_fill_rect(*target.canvas, static_cast<uint16_t>(target.x), static_cast<uint16_t>(target.y),
                 static_cast<uint16_t>(width), static_cast<uint16_t>(height), background, mode);
  if (pages <= 1) {
    close_draw(target);
    return true;
  }
  // **A box of the size the design asks for is the design** (0.112.0): thirty-seven pixels, the ball of the page that is
  // read and the air under it. A smaller box shrinks the whole strip by the same amount —every number, so the aspect
  // stays— and a taller one keeps the size and gives the air the room, which is what an app gets by handing it the whole
  // height it has (docs/30, docs/92).
  const int32_t ball = (height >= kDotDesignH) ? kDotBig : (kDotBig * height) / kDotDesignH;
  paint_dots(*target.canvas, target.x, target.y, width, ball, pages, current, level, background, mode);
  close_draw(target);
  return true;
}

// **The quality a present asks for when the app does not name one**: the lowest one that cleans, and the fast modes
// first. The panel is the one thing in this system that is slow and that blinks, so the quality is not the app's taste and
// this layer has no business keeping a second table of its own: `cleaner_for` is the table, it is asked with the levels the
// page has put down and the passes it has taken since the last wash, and it answers `du` for nothing, **`a2` (290 ms) for
// text**, `gld16` (450 ms, sixteen levels, **no blink**) for a page with a few grays and `gc16` only for a page that has
// taken so many quick passes that the ghost is the page (docs/30, docs/50).
//
// **And the ink rules also for the box of a control** (0.189.2, the owner: *«it is a fucking black and white text list, the list
// will not decide at what quality to paint itself, the elements of the list will do it one by one»*). The turn of a list used to name
// `gl16` itself and a page of letters paid 450 ms and a blink per swipe; the answer is the one `cleaner_for` already had —
// text is two levels — and the only thing kept of the old rule is the **hazard this board measured**: a pass of `a2` over
// the **whole view** left the engine with no image (`blit 0,48 540x912` and `LUTAFSR` not read in 3006 ms, 0.179.64), so a
// damage that is the whole view still pays `gl16`. A box of a control is not the view, and it goes with its ink (docs/50).
hal::UpdateMode quality_of_the_page(bool the_whole_view) {
  const hal::UpdateMode ink = cleaner_for(g_levels, g_updates);
  // **A page of one bit never pays the four blinks** (0.179.15, restored at 0.189.137): `gc16` is the wash that takes the
  // ghost of the greys away, and a page whose ink is 0 and 15 has none of it —the text of the system is rasterised one bit a
  // pixel— so past the budget of quick passes the most it owes is **one blink** and not four. The rule was written at
  // 0.179.15 and it went away at the 0.179.60 rewrite that made this function ask `cleaner_for`: `cleaner_for` looks at the
  // passes **before** it looks at the levels, because the wash between two apps has to take away whatever the app before
  // left, and this page is not that page —it is the one that has just painted itself and it knows what it painted (docs/30,
  // docs/50, docs/90).
  const uint16_t text_only = static_cast<uint16_t>((1u << 0) | (1u << 15));
  const bool one_bit = g_levels != 0 && (g_levels & static_cast<uint16_t>(~text_only)) == 0;
  if (one_bit && quality_rank(ink) > quality_rank(hal::UpdateMode::kGl16)) {
    return hal::UpdateMode::kGl16;
  }
  if (the_whole_view && quality_rank(ink) < quality_rank(hal::UpdateMode::kGl16)) {
    return hal::UpdateMode::kGl16;
  }
  return ink;
}

// **When the damage is the page and not a part of it** (0.179.5): a page built again, a turn, the first paint of an app,
// a ring that moves. Four boxes are four passes of ink for one page —the panel paints one box at a time and each pass
// waits for the ink— so from four on the page goes up whole, and so does a change that covers half of it. **Two boxes are
// two**: a ring that leaves a control and arrives at another is two boxes that do not touch, and one band between them
// would paint the air that nobody changed (0.177.4, docs/30, docs/50).
const uint8_t kManyBoxes = 4;

bool the_damage_is_the_page() {
  if (root().damage_count == 0) return false;
  if (root().damage_count >= kManyBoxes) return true;
  uint16_t x0 = 0xFFFF;
  uint16_t y0 = 0xFFFF;
  uint16_t x1 = 0;
  uint16_t y1 = 0;
  for (uint8_t i = 0; i < root().damage_count; ++i) {
    const Damage& region = root().damage[i];
    if (region.x < x0) x0 = region.x;
    if (region.y < y0) y0 = region.y;
    if (region.x + region.w > x1) x1 = static_cast<uint16_t>(region.x + region.w);
    if (region.y + region.h > y1) y1 = static_cast<uint16_t>(region.y + region.h);
  }
  const uint32_t page = static_cast<uint32_t>(root().width) * static_cast<uint32_t>(root().height);
  const uint32_t covered = static_cast<uint32_t>(x1 - x0) * static_cast<uint32_t>(y1 - y0);
  return page != 0 && covered >= page / 2u;
}

// **When the damage is the whole view** (0.189.2): the one shape this panel does not take in a two-level pass, measured on
// the board at 0.179.64 (`blit 0,48 540x912`, the engine never started). It is the view and not "most of it": the box of a
// list is half of the glass and it is a box of a control (docs/50).
bool the_damage_is_the_whole_view() {
  if (root().damage_count == 0) return false;
  uint16_t x0 = 0xFFFF;
  uint16_t y0 = 0xFFFF;
  uint16_t x1 = 0;
  uint16_t y1 = 0;
  for (uint8_t i = 0; i < root().damage_count; ++i) {
    const Damage& region = root().damage[i];
    if (region.x < x0) x0 = region.x;
    if (region.y < y0) y0 = region.y;
    if (region.x + region.w > x1) x1 = static_cast<uint16_t>(region.x + region.w);
    if (region.y + region.h > y1) y1 = static_cast<uint16_t>(region.y + region.h);
  }
  return x0 == 0 && y0 == 0 && x1 >= root().width && y1 >= root().height;
}

// **What the regions that named their own quality say about the whole paint** (0.179.5): a quality the app wrote —a plate
// with `gc16`, a `du4` of its own— is the one thing this layer does not know better, so the page goes up with the strongest
// of them and not with the one the system would have guessed; when nobody named one, the page gets what the ink of the glass
// deserves (docs/30, docs/50).
hal::UpdateMode quality_of_the_damage() {
  bool any = false;
  hal::UpdateMode named = hal::UpdateMode::kDu;
  for (uint8_t i = 0; i < root().damage_count; ++i) {
    const Damage& region = root().damage[i];
    if (!region.named) continue;
    named = any ? stronger_mode(named, region.mode) : region.mode;
    any = true;
  }
  // **The quality the app named is the app's**, and the page's own is what it gets when it named none: what comes out of
  // here is one paint of the page, and the ink of a page that asked for the wash cannot be the one of a page that did not
  // (docs/30, docs/50). A `du` of the whole page is caught after this, by the rule the panel's own hazard asks for.
  return any ? named : quality_of_the_page(the_damage_is_the_whole_view());
}

// **The ink with which a box will go to the glass** (0.190.61): the quality the app named when it named one, and the quality of the page
// for the inks that are the system's to choose —a control draws with `du` because it is the cheap one and not because it is making a
// promise about the panel— (0.179.5, docs/30, docs/50). A single definition, because the question «are they all the same ink?» and the
// loop that writes them have to say the same.
hal::UpdateMode the_ink_of(const Damage& region, hal::UpdateMode page_mode) {
  if (region.named) return region.mode;
  if (region.mode == hal::UpdateMode::kDu || region.mode == hal::UpdateMode::kDu4 ||
      region.mode == hal::UpdateMode::kA2) {
    return page_mode;
  }
  return region.mode;
}

bool present() {
  if (!g_attached || root().bits == nullptr) {
    // **A present with no page behind it** (0.118.6): the app drew into a canvas the system has already given back, and
    // the paint is not asked for at all — which on the glass is the same as a paint nobody accepted (docs/30).
    log_printf(pal::kLogWarn, "UI", "a present arrived with no page attached");
    return false;
  }
  // **A page the system owes whole is painted whole** (0.167.0): giving a view back is a change of page the system made,
  // so the app's next present is the whole view with a mode that cleans and not the damage of the page it built. It is
  // asked here and not in `present_all`, because an app that presents by itself is exactly the one that has to be given
  // the right page (docs/30, docs/50). **The debt is paid by that pass**, and not here: `present_all` is where the view
  // becomes a region when there is none, which is the hole 0.179.53 closed.
  if (g_owe_all) return present_all(hal::UpdateMode::kGc16);
  // **A page under a card is composed and not sent** (0.179.22): the canvas keeps what the app drew —so the page is not lost
  // and the next frame of the app builds on it— and the glass keeps the card. The damage is dropped because the whole page is
  // owed anyway, and a page that presented forty times under the card would otherwise carry forty boxes to merge (docs/30).
  if (g_page_held) {
    compose_tree(0, -1, 0, 0);
    root().damage_count = 0;
    g_owe_all = true;
    return true;
  }
  compose_tree(0, -1, 0, 0);
  // **The keyboard goes over the page and not in it**: the tree is composed first and the band last, so a
  // control of the page under it is covered and does not have to know that the keyboard is there (docs/90).
  keyboard_paint();
  if (root().damage_count > 0) {
    const bool whole = the_damage_is_the_page();
    // **The first page goes to the glass in one pass** (0.190.28, the owner's question: *«Why does the device_lock app draw item
    // by item on the screen? I have also seen it in "Broken App Test"»*). A page that has just been given to an app is built from
    // white paper: every control puts its own box and **no box touches another**, that is to say `paint_root` sent one pass
    // of ink per control —the page of the Broken App Test was **eight `gc16` of 470 ms**, 3.7 s for a page that comes out at once;
    // the one of the lock, five— (measured on the emulator, 19/11). **`g_updates` is what says that this is the first one**: it counts the
    // passes of ink since the page was given, and it goes back to zero every time a whole wash goes up (docs/30, docs/50).
    // The rest of the life of the page goes on with its boxes, which is what an animation wants.
    const bool first_pass = (g_updates == 0);
    const hal::UpdateMode mode = quality_of_the_damage();
    // **And only if all the holes are the same ink** (0.190.61, found by the suite on 20/11): the first pass of a page
    // was joined into a single region with the strongest quality of those there were, and **two qualities are two paints** —the photo that
    // asks for `du4` and the text line that asks for `gc16` are not the same ink, and joining them raises the photo with the mode of the text
    // (docs/30)—. The page that is born still goes in one pass when its controls ask for nothing, which is the case the owner
    // veure (el Broken App Test i el pany).
    bool one_ink = true;
    for (uint8_t i = 1; i < root().damage_count && one_ink; ++i) {
      if (the_ink_of(root().damage[i], mode) != the_ink_of(root().damage[0], mode)) one_ink = false;
    }
    if (whole || (first_pass && one_ink)) {
      merge_all(root(), mode, /*one_region=*/true);
      // **And the page is clean again**: a wash is the whole page and it is what the inks of the page owed, so the budget
      // of quick paints and the levels the wash between two apps reads start again from here (docs/50).
      g_levels = 0;
      g_paints = 0;
      g_updates = 0;
    } else {
      // **The boxes that never named a quality are the system's to paint** (0.179.5): a control asks for `du` because it is
      // the cheap one and it is not making a promise about the panel, so a present with no quality of its own gives it the
      // one the page deserves; **a quality the app named is the app's** and stays —a `du4` of its own is a wish and the
      // system has no business overruling it— (docs/30, docs/50).
      for (uint8_t i = 0; i < root().damage_count; ++i) {
        root().damage[i].mode = the_ink_of(root().damage[i], mode);
      }
    }
  }
  g_door = "present";
  const bool ok = paint_root();
  // **And now the ones that asked to go**: the page has been composed and the paint asked for, so the
  // buffers can be wiped and the slots given back without a ghost and without anything stale (docs/90).
  sweep_released();
  return ok;
}

// **What the app has drawn owes the glass nothing** (0.200.54): the damage of the page and of the whole tree of controls goes,
// because every control keeps its own and composes it on the next present —so wiping the page and not the children would be one
// pass for each control drawn before—. And a control born in this page is marked `needs_draw`, so the first present would draw
// it and mark its box: **a pass for a foot or a ball that is already on the glass**; the buffer it holds is what composed the
// page, and that is the truth (docs/30, docs/90).
void forget_the_damage() {
  if (root().bits == nullptr) return;
  for (uint16_t i = 0; i < g_canvas_count; ++i) {
    if (!live(static_cast<int16_t>(i))) continue;
    g_canvases[i].damage_count = 0;
    g_canvases[i].needs_draw = false;
    g_canvases[i].redraw_w = 0;
    g_canvases[i].redraw_h = 0;
  }
  g_owe_all = false;
  g_owed_paint = false;
  // **And the page owes nothing because what is on the glass is itself**: the paper is the app's and the ink on the view is the ink the
  // glass already has, which means a wash between two apps does not have to happen there (docs/50, docs/90).
  g_page_owes_nothing = true;
}

bool present_all(hal::UpdateMode mode) {  if (!g_attached || root().bits == nullptr) return false;
  // **A whole page under a card waits too** (0.179.22): an app that asks for a wash while the panel is out would wash the
  // card away, so the canvas is composed, the damage is dropped and the page is owed for when the card goes (docs/30).
  if (g_page_held) {
    compose_tree(0, -1, 0, 0);
    root().damage_count = 0;
    g_owe_all = true;
    return true;
  }
  compose_tree(0, -1, 0, 0);
  // **A page the system owes goes up whole, whatever is marked** (0.179.53): the debt is the view and not the boxes of the
  // page, and `merge_all` merges only what is there —so an app whose page the system handed over white, where its
  // `ui.clear(15)` is free (0.168.0), asked for a whole page with nothing pending and got no paint at all, and the glass kept
  // the card of the panel over it—. Found by the suite the day the arrow was added: the case is green alone, where the clear
  // has ink to wash, and red in the suite, where the page was handed white.
  if (g_owe_all) {
    root().damage_count = 0;
    damage_add(root(), 0, 0, root().width, root().height, mode);
    g_owe_all = false;
  }
  merge_all(root(), mode);
  keyboard_paint();
  g_door = "page";
  const bool ok = paint_root();
  // **The page is what the glass says again** (26/12/2026): a picture the splash put there is covered by this pass, so the
  // fingers of the glass are the page's and not the picture's (docs/30, docs/50).
  if (ok) splash::forget_the_picture();
  // **A whole page is a wash**: whatever the page owed is paid by the pass that covered it, so the budget of quick paints
  // and the levels the wash between two apps reads start again from here (0.179.5, docs/50).
  g_levels = 0;
  g_paints = 0;
  g_updates = 0;
  sweep_released();
  return ok;
}

// **The boxes of the page on top of an image that is on the glass, with the whole debt still to be paid** (0.189.38,
// the owner: *«Make it so that when the app starts it does not refresh its view (not communicating damage to the panel?) on the eink screen, that way it
// keeps the splash with the progress bar growing while the app loads completely … Once finished, we hide the bar of
// progress and we refresh the whole view»*): the app names a picture in its manifest, the system washes the glass with it and
// owes the whole page, and the present that pays that debt is the one that takes the picture away. This is the other door:
// what the app has drawn since goes up **in its own box**, over the picture, and **the debt stays** —so the bar of a start
// grows over the splash and the page arrives whole when the app is ready— (docs/30, docs/50).
//
// **It is `present()` in every other way**: the composition is the same, an app whose page is not owed gets the same pain,
// and a page under a card keeps the rule of the card (nothing reaches the glass and the page is owed), because washing the
// glass under a card washes the card (0.179.22).
bool present_over() {
  if (!g_attached || root().bits == nullptr) {
    log_printf(pal::kLogWarn, "UI", "a present arrived with no page attached");
    return false;
  }
  if (g_page_held) {
    compose_tree(0, -1, 0, 0);
    root().damage_count = 0;
    g_owe_all = true;
    return true;
  }
  compose_tree(0, -1, 0, 0);
  keyboard_paint();
  // **And the quality is the one of the drawing and not the one of the page** (0.189.42, the owner: *«the progress bar flickers a lot»*):
  // `present()` promotes a `du` nobody named to the quality of the page —a sheet of text deserves sixteen levels—, and
  // here that is the opposite of what is needed: the box that goes up on the image is a bar of nine pixels, and a pass of two
  // levels makes it **flicker eight times** (one per pass) on a piece of blank paper. What the app has drawn goes
  // with the ink it asked for, and the wash of the page arrives anyway with the present that pays the debt (docs/30, docs/50).
  g_door = "over";
  const bool ok = paint_root();
  sweep_released();
  // **And the debt is not paid here**: `g_owe_all` stays as it was, which is the whole difference with `present()`.
  return ok;
}

// **The same quality for everything pending, and every box where it is** (0.168.1): a focus that moves dirties **two**
// controls —the one that loses the ring and the one that takes it— and both have to be cleaned, because a ring that goes
// away is ink that goes away. Merging the two boxes would clean the air between them too —measured on the emulator, 8/11:
// two rows of `300x64` became one region of `300x344`, which is 103 200 pixels of ink where 38 400 are owed— so the mode
// is written into each region that is already there and the boxes stay apart. An app that wants a uniform page calls
// `present_all` and gets the merge it asked for (docs/30, docs/50).
bool present_each(hal::UpdateMode mode) {
  if (!g_attached || root().bits == nullptr) return false;
  // **A page the system owes whole is not a present of boxes** (0.179.5): the ring that moves asks for a paint of the damage,
  // and a page that has just replaced a picture —the splash of the boot, an app's own picture— has to go up whole and clean
  // before anything else. The wish of the page comes first, and the boxes of the ring are part of it (docs/30, docs/50).
  if (g_owe_all) return present();
  // **And a page of boxes is behind the card too** (0.179.22): the boxes are composed into the canvas and none of them goes
  // up while the panel is out, because the card is over them (docs/30).
  if (g_page_held) {
    compose_tree(0, -1, 0, 0);
    root().damage_count = 0;
    g_owe_all = true;
    return true;
  }
  compose_tree(0, -1, 0, 0);
  Canvas& page = root();
  // **A quality the app named is the app's, here too** (0.179.41): this present is the system's —the ring that moves, a
  // control that let go, a value that was stepped— and the mode it asks for is a guess about ink it did not draw. A
  // region the app painted with a quality of its own says what that ink is: `du` for a text box that changed a letter,
  // `gc16` for a plate. Writing `mode` over every region made a touch of the editor's page paint its whole document box
  // at `gl16` —four hundred and fifty milliseconds and a blink of the page for one letter— over the `du` of a hundred
  // and twenty the app had asked for, and the owner saw it on the board: *«Why does the editor do so many refreshes and at
  // this quality???»* (docs/30, docs/50).
  if (the_damage_is_the_page()) {
    bool named = false;
    hal::UpdateMode whole = mode;
    for (uint8_t i = 0; i < page.damage_count; ++i) {
      if (!page.damage[i].named) continue;
      whole = named ? stronger_mode(whole, page.damage[i].mode) : page.damage[i].mode;
      named = true;
    }
    merge_all(page, whole, /*one_region=*/true);
    // **The page that has just been merged keeps whose wish it is**: the loop below paints the regions that named
    // nothing with the mode of this present, and the one merged region is the app's when any of the boxes it came from
    // was (docs/30, docs/50).
    page.damage[0].named = named;
    g_levels = 0;
    g_paints = 0;
    g_updates = 0;
  }
  for (uint8_t i = 0; i < page.damage_count; ++i) {
    if (!page.damage[i].named) page.damage[i].mode = mode;
  }
  keyboard_paint();
  g_door = "turn";
  const bool ok = paint_root();
  sweep_released();
  return ok;
}

bool idle() {
  // **And a page the panel refused is asked for again here** (0.118.2): `idle()` is the question "is the ink over?"
  // that an app in a loop already asks, so it is where the system paints what it owes without anybody inventing another
  // call. The paint is only asked for when the panel says its ink is over, which is what keeps this from blocking on
  // `wait_paint` every turn (docs/30, docs/50).
  // **And a page that is under a card is not painted here either** (0.179.22): a refused paint is owed to the glass, and the
  // card is over the page it belongs to, so it waits for the card to go the way every other frame does (docs/30, docs/50).
  if (g_owed_paint && !g_painting && !g_page_held && !root().in_draw && display::idle()) { g_door = "due"; paint_root(); }
  return display::idle();
}

// **Whether the glass is owed a page** (0.118.2): the kernel asks it every turn and only then pays for `idle()`, so a
// turn that owes nothing costs nothing (docs/30, docs/50).
bool owes_paint() { return g_owed_paint; }

// **How many times the page has reached the glass** (0.200.54): the kernel reads it before and after a window of an alarm, and if
// the number has not moved the glass is still the page that was put aside (docs/30, docs/60).
uint32_t page_paints() { return g_page_paints; }

void owe_the_page() { g_owe_all = true; }

bool hold_the_page(bool on) {
  if (on == g_page_held) return true;
  g_page_held = on;
  // **Giving the page back is one wash of the view**: the card's ink and the frames the app drew under it are both covered by
  // the whole page, and the wash is the one a page that has been through a change of ink deserves (docs/50, docs/92).
  if (on) return true;
  g_owe_all = false;
  if (!g_attached || root().bits == nullptr) return false;
  // **The region of the release is the page and not what happened to be pending** (0.179.22): the frames the app drew under
  // the card had their damage dropped on purpose, and the card's own ink is not in this canvas at all, so the one box this
  // paint owes is the whole view (docs/30, docs/50).
  damage_add(root(), 0, 0, root().width, root().height, hal::UpdateMode::kGc16);
  return present_all(hal::UpdateMode::kGc16);
}

bool page_held() { return g_page_held; }

void forget_the_page_hold() { g_page_held = false; }

bool title(const char* text) {
  bar::title(text);
  return true;
}

bool place(uint16_t x, uint16_t y) {
  if (root().bits == nullptr) return false;
  root().x = x;
  root().y = y;
  return true;
}

bool resize(uint16_t width, uint16_t height) {
  if (!g_attached) return false;
  // **A page of another size is another page** (0.179.22): a card over the one before is a card over nothing, and the app is
  // told to draw again anyway, so the hold goes with the view (docs/30).
  forget_the_page_hold();
  // The place survives a resize and the view keeps it; **the canvases inside it do not**, because they
  // are the app's and the app is told to draw again (docs/30, docs/90).
  if (!make_root(width, height)) return false;
  // **The new view is white paper and the glass still shows the page of the size before** (0.169.2): a page that is 420 wide
  // over a glass that held 540 leaves the old one around it, so the page is not the system's white one any more and the
  // app's `ui.clear(15, …)` —the one its `on_resize` does before drawing— has the old page to erase. **Nothing is marked
  // here**: a view that has just been made owes nothing, and a paint asked for in the middle of the keyboard coming up is a
  // flash of the glass at every key and holds the finger behind it (found by these suites, 9/11) (docs/30, docs/50, docs/90).
  g_page_owes_nothing = false;
  luabind::call_resize(root().width, root().height);
  return true;
}

bool set_rotation(uint16_t degrees) {
  const uint16_t was = display::rotation();
  // **A glass that turns takes the card of the system with it** (0.179.22): the page is made again and washed, and a card
  // drawn for the page of before would stay where it was (docs/30).
  forget_the_page_hold();
  // The glass decides: its driver keeps the image in the frame of the page and turns what it sends.
  if (!display::set_rotation(degrees)) return false;
  // **A page that has the whole glass turns with it** (0.136.0): the strip of the bar is not there, so the view of the
  // app is the whole page and no rows are given away (docs/30, docs/46 D1).
  const uint16_t top = g_full_screen ? 0 : bar::height();
  const uint16_t bottom = g_full_screen ? 0 : bar::bottom_height();
  if (display::height() <= top + bottom) {
    display::set_rotation(was);
    return false;
  }
  // **The page is made again**, because its two sides have swapped, and the bar is painted again at the
  // top of the new page. The app is the one that draws it: `on_resize` is how it knows (docs/30, docs/50).
  // If there is no memory for it the glass is put back where it was: a panel turned one way and a view
  // of the other size is the one state this system must never be in (docs/50).
  if (!make_root(display::width(), static_cast<uint16_t>(display::height() - top - bottom))) {
    display::set_rotation(was);
    return false;
  }
  root().y = top;
  root().x = 0;
  bar::refresh();
  if (g_attached) luabind::call_resize(root().width, root().height);
  return true;
}

uint16_t rotation() { return display::rotation(); }

// ---- the whole glass for an app that asks for it (0.136.0, docs/46 D1) ----

bool full_screen(bool on) {
  if (!g_attached || root().bits == nullptr) return false;
  // **A locked screen does not give the bar back to anybody who is not the lock** (0.189.99): an app's `ui.full_screen(false)`
  // —or the system's own hand, if the lock is on— is refused while the lock is on, and the answer is no and not a lie: the
  // view is not given back, so the caller that asks `is_full_screen()` after it hears the truth (docs/30, docs/46 D1).
  if (!on && g_screen_locked) {
    log_printf(pal::kLogWarn, "UI", "the screen is locked: the bar does not come back for ui.full_screen(false)");
    return false;
  }
  // **The whole glass is not the glass of the card** (0.179.22): a panel pulled over a page under the bar has no place over a
  // page that took the bar's rows, and the wash below is what erases it (docs/30, docs/46 D1).
  forget_the_page_hold();
  // **Asking for what it has is free**: no view is made, no memory is paid and no repaint is owed, and an app that asks
  // on every turn —or on every page— is not asking the system to do anything (docs/30).
  if (on == g_full_screen) return true;
  if (!make_view(on)) {
    log_printf(pal::kLogWarn, "UI", "no memory for the %s view", on ? "whole glass" : "view under the bar");
    return false;
  }
  // **The glass is washed before the app draws in it**: the strip of the bar went away taking its hour with it, and a
  // page drawn over the rows it used with `du` keeps the ghost of it (docs/50, docs/90).
  clean_the_glass(on);
  // And the app is told the size it has now, which is the hook a turn already gives it: it is the one that knows what
  // belongs on a page of a size and the system does not (docs/30).
  luabind::call_resize(root().width, root().height);
  log_printf(pal::kLogInfo, "UI", "%s glass: the view is %ux%u at %u,%u", on ? "whole" : "under the bar",
             static_cast<unsigned>(root().width), static_cast<unsigned>(root().height),
             static_cast<unsigned>(root().x), static_cast<unsigned>(root().y));
  return true;
}

bool is_full_screen() { return g_full_screen; }

bool lock_the_screen(bool on) {
  if (!on) {
    // **Opening it is giving the bar back**: the same call as any app's, and it is allowed because it is the one that holds the
    // key. Nothing is done if the lock was not on, which is what makes asking for what one has free (docs/30).
    if (!g_screen_locked) return true;
    g_screen_locked = false;
    const bool back = full_screen(false);
    log_printf(pal::kLogInfo, "UI", "the screen is unlocked: the bar %s", back ? "is back" : "could not come back");
    return true;
  }
  // **Closing it is asking for the whole glass and throwing the key away**: the view is made the panel *before* the lock is set, so a
  // board without memory for it says no and nothing has changed (docs/30, docs/46 D1).
  if (!full_screen(true)) return false;
  g_screen_locked = true;
  log_printf(pal::kLogInfo, "UI", "the screen is locked: no bar, and three taps give nothing back");
  return true;
}

bool screen_locked() { return g_screen_locked; }

// **An app that goes away, and what it had left in the system** (0.189.157, the owner: *«Allow uninstalling it (erasing it)»* and *«and what
// happens with the alarms the app has left in the system if it is uninstalled?»*): the folder of the app on its disk and, with it,
// **the alarms it had armed and the sessions it had written** —an alarm of an app that is no longer there is a board that
// wakes up for nothing, and a session block that is left is a cache nobody will read again—. **Its settings and the person's
// data stay**, which is what a person has not asked to remove (docs/30, docs/40, docs/70).
bool uninstall_a_page(const char* id, luabind::AdminGone& out) {
  // **An app does not erase itself while it runs**: the page that asks is in front and its own files would go under its
  // feet, which means what is asked for is a name and not the one of the page that asks for it (docs/30, docs/40).
  if (id == nullptr || id[0] == '\0' || (shell::app_running() && strcmp(shell::app_id(), id) == 0)) return false;
  apps::Removing gone;
  if (!apps::remove(id, gone)) return false;
  out.files = gone.gone.files;
  out.bytes = gone.gone.bytes;
  out.alarms = gone.alarms;
  out.cache_blocks = gone.session_blocks;
  out.cache_files = gone.session_files;
  return true;
}

// **And the cache of an app, which is another thing** (0.189.157): the session blocks of that app, **in the memory and on the
// disk**, and nothing else of it —the app stays, its data stays and the person keeps reading it—. It is the same door that
// `sessions destroy <id>` al prompt (docs/30, docs/75).
bool forget_the_cache_of_a_page(const char* id, luabind::AdminGone& out) {
  if (id == nullptr || id[0] == '\0') return false;
  const session::Forgotten forgotten = session::forget(id);
  out.cache_blocks = forgotten.blocks;
  out.files = forgotten.files;
  out.bytes = static_cast<uint32_t>(forgotten.bytes);
  return true;
}

// **What an app takes up in its other grounds** (0.189.160, the owner: *«In the Aplication Info app the cache size never appears,
// it always says 0B 0 files»*). The folder of the app is read by any app (`/apps/<id>` is public, docs/70), but `/data/<id>`,
// `/cfg/<id>` and `/session/<id>` belong to the app and to nobody else: a page that wants to count them asks here instead of walking
// a path the file grounds refuse it. **The counts are the same ones the erase gives** (`session::each` for the
// cache, `vfs::measure` for the data and the settings), which means what the page shows and what the door takes away do not
// cannot contradict each other (docs/30, docs/40, docs/70).
namespace {

struct CacheCount {
  const char* app = nullptr;
  luabind::AdminSpace* out = nullptr;
};

bool count_a_row_of_the_cache(const session::Entry& row, void* user) {
  CacheCount& count = *static_cast<CacheCount*>(user);
  if (count.app == nullptr || strcmp(row.app, count.app) != 0) return true;
  if (row.on_disk) ++count.out->files;
  if (row.in_memory) ++count.out->blocks;
  count.out->bytes += static_cast<uint32_t>(row.size);
  return true;
}

}  // namespace

// **Installing from the repository from a page** (0.200.9): the chain is the one of `repo install` and there is no other, which means what
// a store does with the install button is the same as the command with the same name —the screenshots do not travel, the manifest
// decides if that is an app and the `.old` brings back the previous one if the last pass fails— (docs/30, docs/41).
bool install_an_app(const char* id, char* why, size_t cap) {
  return shell::install_from_the_repository(id, why, cap);
}

bool space_of_an_app(const char* id, const char* ground, luabind::AdminSpace& out) {
  out = luabind::AdminSpace();
  if (id == nullptr || id[0] == '\0' || ground == nullptr || ground[0] == '\0') return false;
  // **The cache belongs to the memory and the disk at once**: a block that is in the memory and its file are one session, and a page that
  // counted both as two would say twice what an app has (docs/30, docs/75).
  if (strcmp(ground, "cache") == 0 || strcmp(ground, "session") == 0) {
    CacheCount count;
    count.app = id;
    count.out = &out;
    session::each(count_a_row_of_the_cache, &count);
    return true;
  }
  const char* root = nullptr;
  if (strcmp(ground, "data") == 0) {
    root = "/data";
  } else if (strcmp(ground, "cfg") == 0) {
    root = "/cfg";
  }
  if (root == nullptr) return false;
  char path[64];
  const int made = snprintf(path, sizeof(path), "%s/%s", root, id);
  if (made <= 0 || static_cast<size_t>(made) >= sizeof(path)) return false;
  vfs::Dropped size;
  if (!vfs::measure(path, size)) return false;
  out.files = size.files;
  out.folders = size.folders;
  out.bytes = size.bytes;
  return true;
}

// **The three taps, granted or not** (0.189.101): asking for what one has is free and says the truth, and a page that ends gives
// them back through `give_back_the_glass` —the same hand the lock goes with— so the next app opens with the way out the
// system gives everybody (docs/30, docs/50).
bool three_taps_close() { return g_three_taps_close; }

// **The closing pinch, lent or not** (1.1.28): the same rule as the three taps, and the same place where it lives —the glass— because the
// gesture belongs to the system and not to a page (docs/30, docs/50).
bool pinch_closes() { return g_pinch_close; }

bool set_pinch_close(bool on) {
  if (g_pinch_close == on) return true;
  g_pinch_close = on;
  if (on) {
    log_printf(pal::kLogInfo, "UI", "a pinch from big to small closes the app again");
  } else {
    log_printf(pal::kLogInfo, "UI", "the pinch of the glass is the app's: the system does not close it");
  }
  return true;
}

bool set_three_taps_close(bool on) {
  if (g_three_taps_close == on) return true;
  g_three_taps_close = on;
  if (on) {
    log_printf(pal::kLogInfo, "UI", "three taps on the glass close the app again");
  } else {
    log_printf(pal::kLogInfo, "UI", "the three taps of the glass are the app's: the system does not close it");
  }
  return true;
}

void give_back_the_glass() {
  // **The lock goes away with the app that closed it** (0.189.99): this is the hand of an app that ended —its own `app.exit`, three
  // presses of the key, an error— and it is the last thing that runs for it. A board left with no bar and no page is a board
  // nobody can use, so the lock goes first and the view of every app comes back after it (docs/30, docs/50).
  g_screen_locked = false;
  // **And an app that goes away leaves its three taps to the system** (0.189.101): the way out of a page is everybody's, and a page
  // that does not come back to ask for it again would leave the next app with no three taps and nobody knowing why (docs/30).
  g_three_taps_close = true;
  g_pinch_close = true;
  if (!g_full_screen) return;
  // The app that asked is gone or is going: there is nobody to tell, and the view of every app and the bar of
  // system are what the next page needs (docs/30, docs/46 D1). A view that cannot be made is said and not hidden —and **it is
  // asked again on the next turn** (`g_the_bar_is_owed`): the block of the page that asked is still whole in the bank when this
  // runs, and a board that stays without a bar has no way to it (0.192.30, docs/50, docs/75).
  if (!make_view(false)) {
    g_the_bar_is_owed = true;
    log_printf(pal::kLogWarn, "UI", "no memory for the view under the bar: the bar is owed to the next turn");
  }
}

// **The whole glass belongs to the app that asked for it, and it goes away with it** (0.192.30, the owner: *«The system panels do not unfold,
// neither the top one nor the bottom one. Won't they have a lock flag?»*). The state he found was a board with the bar of the system
// painted as old ink and every finger on the top rows given to the page —`ui::canvas().y` was 0—, which means a page had
// quedat el vidre: the app that asked went away by a road that does not call `give_back_the_glass` (an error, a page the kernel
// replaced, a close that only the shell knows) and the next page inherited the whole glass. The bar, the two strips and the two
// cards all hang from that view, so the panels of the system were dead and nothing on the glass said why.
//
// **The rule belongs to the system and not to each door**: a turn that finds the glass taken while the page in front is not the one that
// asked gives it back. It is the same hand as an app that ends, said for every road at once (docs/30, docs/46 D1, docs/50).
bool give_back_a_stray_glass() {
  if (g_the_bar_is_owed) {
    g_the_bar_is_owed = false;
    if (make_view(false)) {
      log_printf(pal::kLogInfo, "UI", "the bar comes back: there is room for the view under it");
    } else {
      g_the_bar_is_owed = true;
    }
  }
  if (!g_full_screen || g_screen_locked) return false;
  const char* here = shell::app_id();
  if (g_glass_owner[0] == '\0' || (here != nullptr && strcmp(g_glass_owner, here) == 0)) return false;
  log_printf(pal::kLogWarn, "UI", "the glass was taken by '%s' and '%s' is in front: the bar comes back", g_glass_owner,
             (here != nullptr) ? here : "");
  give_back_the_glass();
  return true;
}

bool poll_full_screen() {
  if (!g_full_screen) return false;
  // **Three taps are not the exit door of a locked screen** (0.189.99): the gesture is **not even taken** out of
  // the queue —it is the app's, and the app of a lock screen counts the taps to open it— and nothing is given back. A lock
  // screen whose door is three taps anywhere is a door with the key taped to it (docs/30, docs/46 D1).
  if (g_screen_locked) return false;
  // **And the same when the app has asked for them for itself** (0.189.101): the gesture is not taken out of the queue —the page reads
  // it— and the bar does not come back, which is the whole of what the call says. The road that is left is the app's own, or
  // the three presses of the key (docs/30, docs/46 D1).
  if (!g_three_taps_close) return false;
  // **Three taps on the glass are the system's and not the app's** (0.136.0): the gesture is taken out of the queue
  // before the app reads it, so a page of a book that covers everything cannot take away the way back to the bar.
  // What the app does hear is `on_resize`, which is how it knows its view is another size (docs/30).
  touch::Gesture gesture;
  // **And with the band on the screen it is not an exit either** (0.181.4): three taps of a finger on the keyboard are three letters,
  // and this is the other road of the same gesture —a page that has the whole glass takes its bar back with it—; the gesture is
  // taken out of the queue and nothing is done with it while a person is typing (docs/30, docs/46).
  if (!touch::take_gesture_of("triple", gesture)) return false;
  if (keyboard_visible()) return false;
  log_printf(pal::kLogInfo, "UI", "three taps at %u,%u: the glass goes back",
             static_cast<unsigned>(gesture.x), static_cast<unsigned>(gesture.y));
  return full_screen(false);
}

// ---- the faces a text can be drawn with (docs/30) ----

namespace {

// **The faces an app has loaded**, each with its own block of glyphs. Three is what fits a bar, a title and
// a page of an app that wants three sizes, and a fourth is a face nobody needs (docs/30).
struct LoadedFace {
  bool in_use = false;
  font::Face face;
  uint8_t* bits = nullptr;
  // **A face of outlines keeps its file**: its glyphs are contours inside the bytes, so the file cannot be
  // given back when it has been read — it *is* the face, and the block of bits is never allocated (docs/30).
  ttf::Face outline;
  char* file = nullptr;
};

LoadedFace g_faces[kMaxFaces];
// The face of the view and of the shorthand calls, or -1 for the font of the system.
int8_t g_app_face = -1;
// **The face the whole system draws with** (0.96.0): the slot of the bold face the boot loads from the disk, or -1 when
// there is none and the five by seven of the flash is what there is. It is not a face an app can release, and it is what
// `font::system_face()` answers from the moment the boot has it (docs/30, docs/92).
int8_t g_system_face_slot = -1;

void release_faces() {
  for (uint8_t i = 0; i < kMaxFaces; ++i) {
    if (g_faces[i].in_use) font_release(static_cast<int8_t>(i));
  }
  g_app_face = -1;
}

const font::Face& face_of(int8_t handle) {
  if (handle < 0 || handle >= static_cast<int8_t>(kMaxFaces)) return font::system_face();
  const LoadedFace& loaded = g_faces[handle];
  if (!loaded.in_use) return font::system_face();
  if (loaded.bits == nullptr && loaded.outline.data == nullptr) return font::system_face();
  return loaded.face;
}

// **The biggest font file this system reads**: a face of ninety-six glyphs of eight rows is about four
// kilobytes of text, and a TrueType font of a page is a few tens of kilobytes —a whole family of them is
// past this and is not a face a page needs— (docs/30, docs/75).
const uint32_t kFontFileBytes = 131072;

}  // namespace

// **A face out of text, which is where both doors end** (0.150.0, docs/46 D6): the file of an app and the face a book
// carries differ in where the bytes came from and in nothing else. `text` is a block of `length + 1` bytes with its
// terminator, and the face keeps it when it is a face of outlines —its glyphs are contours inside those bytes, so the
// block *is* the face (docs/30)— and gives it back when it is a table of bits.
int8_t face_from_text(char* text, uint32_t length, const char*& reason) {
  pal::MemoryTag who_asks(pal::kMemoryUi, shell::app_id());
  reason = nullptr;
  // A free slot first: a face that cannot be kept is not worth reading the text for.
  int16_t slot = -1;
  for (uint8_t i = 0; i < kMaxFaces; ++i) {
    if (!g_faces[i].in_use) {
      slot = static_cast<int8_t>(i);
      break;
    }
  }
  if (slot < 0) {
    pal::extra_memory().release(text);
    reason = "there is no room for another face";
    return -1;
  }

  LoadedFace& made = g_faces[slot];
  if (font::looks_like_ttf(text, length)) {
    const char* outline_why = font::load_ttf(text, length, made.outline, made.face);
    if (outline_why == nullptr) {
      made.file = text;
      made.bits = nullptr;
      made.in_use = true;
      return slot;
    }
    pal::extra_memory().release(text);
    reason = outline_why;
    return -1;
  }
  uint8_t* bits = static_cast<uint8_t*>(pal::extra_memory().allocate(font::kFaceBytes, true));
  if (bits == nullptr) {
    pal::extra_memory().release(text);
    reason = "there is no memory for the glyphs";
    return -1;
  }
  const char* why = font::load_any(text, length, bits, made.face);
  pal::extra_memory().release(text);
  if (why != nullptr) {
    pal::extra_memory().release(bits);
    reason = why;
    return -1;
  }
  made.bits = bits;
  made.in_use = true;
  return slot;
}

int8_t font_load(const char* path, const char*& reason) {
  pal::MemoryTag who_asks(pal::kMemoryUi, shell::app_id());
  reason = nullptr;
  if (path == nullptr) {
    reason = "no path";
    return -1;
  }
  // **The path is the app's, not the kernel's**: `/res/x` from an app is `apps/<id>/res/x`, which is where
  // the files an app ships with live, so the same rule that the `fs.*` calls obey is applied here (docs/70).
  char full[128];
  if (!app_path(path, full, sizeof(full))) {
    reason = "that is not a path an app may name";
    return -1;
  }
  hal::Stat info;
  if (!vfs::stat(full, info)) {
    reason = "there is no such file";
    return -1;
  }
  if (info.size == 0 || info.size > kFontFileBytes) {
    reason = "a font file is up to a hundred and twenty-eight kilobytes";
    return -1;
  }
  // **The text of the file and the glyphs are two blocks of the app's memory**, and the text is given back
  // as soon as it has been read: what a face keeps is the glyphs (docs/30, docs/75).
  void* text = nullptr;
  {
    meter::Scope scope(meter::kExtraAlloc);
    text = pal::extra_memory().allocate(static_cast<size_t>(info.size) + 1, true);
  }
  if (text == nullptr) {
    reason = "there is no memory for the file";
    return -1;
  }
  size_t read = 0;
  char* as_text = static_cast<char*>(text);
  const bool ok = vfs::read_file(full, as_text, static_cast<size_t>(info.size), read);
  as_text[read] = '\0';
  if (!ok) {
    pal::extra_memory().release(text);
    reason = "the file could not be read";
    return -1;
  }
  return face_from_text(as_text, static_cast<uint32_t>(read), reason);
}

// **And a face from bytes** (0.150.0, docs/46 D6): a book carries its own face inside itself and the kernel has already
// taken it out of the zip, so what is left is a copy —the block of the book is given to the next file it reads— and the
// same door as the file. **Half a megabyte is the ceiling of a face of a book**: the fonts of a book are between fifty
// and three hundred kilobytes, and a whole family is past this and is not a face a page needs (docs/75).
const uint32_t kFaceFromBytes = 512u * 1024u;

int8_t font_load_bytes(const uint8_t* data, uint32_t length, const char*& reason) {
  pal::MemoryTag who_asks(pal::kMemoryUi, shell::app_id());
  reason = nullptr;
  if (data == nullptr || length == 0) {
    reason = "there is no face to read";
    return -1;
  }
  if (length > kFaceFromBytes) {
    reason = "a face of a book is up to half a megabyte";
    return -1;
  }
  void* text = nullptr;
  {
    meter::Scope scope(meter::kExtraAlloc);
    text = pal::extra_memory().allocate(static_cast<size_t>(length) + 1, true);
  }
  if (text == nullptr) {
    reason = "there is no memory for the face";
    return -1;
  }
  char* as_text = static_cast<char*>(text);
  memcpy(as_text, data, length);
  as_text[length] = '\0';
  return face_from_text(as_text, length, reason);
}

bool font_release(int8_t handle) {
  if (handle < 0 || handle >= static_cast<int8_t>(kMaxFaces)) return false;
  // **The face of the system is the system's** (0.96.0): an app may load its own and give it back, and the one every
  // control is drawn with is not a face an app can take away —it would hand the whole glass back to the five by seven
  // of the flash in the middle of a page— (docs/30, docs/90).
  if (handle == g_system_face_slot) return false;
  LoadedFace& loaded = g_faces[handle];
  if (!loaded.in_use) return false;
  // **The block goes back and the slot is free**, and every canvas that was drawing with it falls back to
  // the font of the system: a face is data, and data that an app gave back cannot be drawn from (docs/30).
  pal::extra_memory().release(loaded.bits);
  if (loaded.file != nullptr) pal::extra_memory().release(loaded.file);
  loaded = LoadedFace{};
  if (g_app_face == handle) g_app_face = -1;
  return true;
}

namespace {

void load_system_face() {
  const char* reason = nullptr;
  // **And if the Latin-1 set is not there, the previous one**: a board whose disk is an older one keeps the face it had instead of the table of
  // the flash (docs/30, docs/70).
  int16_t handle = font_load(kSystemFace, reason);
  if (handle < 0) handle = font_load(kSystemFaceBare, reason);
  if (handle < 0) {
    // **A glass with no face on its disk is a glass with the table of the flash**, and the log says which of the two it
    // is: a page of five by seven that nobody expected is a font that was not read (docs/30, docs/70).
    log_printf(pal::kLogWarn, "UI", "no face at %s (%s), the five by seven stays", kSystemFace,
               (reason != nullptr) ? reason : "?");
    return;
  }
  g_system_face_slot = handle;
  font::set_system_face(&g_faces[handle].face);
  log_printf(pal::kLogInfo, "UI", "face %s, %u px of body at scale 1", kSystemFace,
             static_cast<unsigned>(g_faces[handle].face.height));
}

}  // namespace

bool font_info(int8_t handle, uint8_t& width, uint8_t& height, uint8_t& gap, uint16_t& glyphs) {
  if (handle < 0) {
    const font::Face& face = font::system_face();
    width = face.width;
    height = face.height;
    gap = face.gap;
    glyphs = face.count;
    return true;
  }
  if (handle >= static_cast<int8_t>(kMaxFaces) || !g_faces[handle].in_use) return false;
  const font::Face& face = g_faces[handle].face;
  width = face.width;
  height = face.height;
  gap = face.gap;
  // **A face of outlines has no cell and its count is the font's, not a table's**: `face.count` is zero for it
  // and a page that says "zero glyphs" about DejaVu is a number that is not true (docs/30).
  glyphs = (face.outline != nullptr) ? face.outline->glyphs : face.count;
  return true;
}

bool canvas_set_font(int16_t slot, int8_t handle) {
  if (!live(slot)) return false;
  if (handle >= static_cast<int8_t>(kMaxFaces)) return false;
  if (handle >= 0 && !g_faces[handle].in_use) return false;
  g_canvases[slot].face = handle;
  return true;
}

bool app_set_font(int8_t handle) {
  if (handle >= static_cast<int8_t>(kMaxFaces)) return false;
  if (handle >= 0 && !g_faces[handle].in_use) return false;
  g_app_face = handle;
  // The view is the canvas the app draws on with the shorthand calls, so it wears the face too.
  g_canvases[0].face = handle;
  return true;
}

uint16_t font_text_width(int8_t handle, const char* text, uint8_t scale) {
  return font::width(face_of(handle), text, scale);
}

// **How tall a text is when it breaks at the spaces that fit** (0.200.67): the app that has to make a control as tall as a
// name asks this before it makes it —a cell of a grid is as tall as the name inside— and gives the answer to the control.
// It measures and draws nothing, it counts the rows with the same break a label uses, and `max_lines` is the ceiling that
// label will have, zero for the whole text (docs/30, docs/90).
uint16_t font_wrapped_height(int8_t handle, const char* text, uint16_t width, uint8_t scale, uint8_t max_lines) {
  if (text == nullptr || text[0] == '\0' || width == 0 || scale == 0) return 0;
  const font::Face& face = face_of(handle);
  // The same static block the labels draw from and not a kilobyte of the turn's stack (docs/75).
  static char rows[256];
  const int32_t count = wrap_rows(face, text, static_cast<int32_t>(width), scale, max_lines, rows, sizeof(rows),
                                  false);
  if (count <= 0) return 0;
  const uint8_t step = (face.height != 0) ? face.height : font::kGlyphHeight;
  const int32_t tall = count * step * static_cast<int32_t>(scale);
  return static_cast<uint16_t>((tall > 65535) ? 65535 : tall);
}

// **The height of a line**, which is the number `draw_text` puts down as damage and the number an app
// needs to centre a glyph in a box (0.121.0): a face of outlines says eleven pixels of line per step
// (`kOutlineBody` is eight of body) and the five by seven of the flash says seven, so the app asks and
// never guesses — the two faces differ and a guessed eleven is a text two pixels low on a board with
// the table (docs/30, docs/92).
uint16_t font_line_height(int8_t handle, uint8_t scale) {
  const font::Face& face = face_of(handle);
  const uint8_t step = (face.height != 0) ? face.height : font::kGlyphHeight;
  return static_cast<uint16_t>(step * scale);
}

hal::UpdateMode cleaner_for(uint16_t levels, uint16_t paints) {
  // Nothing was painted: there is nothing to clean and the cheapest answer is the one that does nothing.
  if (levels == 0) return hal::UpdateMode::kDu;
  // **A page that has taken many quick paints owes a full wash whatever it showed** (docs/50).
  if (paints >= kManyPaints) return hal::UpdateMode::kGc16;
  // **Text**: black and white and nothing between them is a page the two-level wash takes away.
  const uint16_t text_only = static_cast<uint16_t>((1u << 0) | (1u << 15));
  if ((levels & static_cast<uint16_t>(~text_only)) == 0) return hal::UpdateMode::kA2;
  // A few grays: the sixteen-level wash, which is the same time as the full one but does not flash black.
  uint8_t grays = 0;
  for (uint8_t level = 0; level < 16; ++level) {
    if ((levels & (1u << level)) != 0) ++grays;
  }
  // **`gld16` i no `gl16`** (0.189.43): a few grays take the sixteen-level wash **without the blink**, which is the mode
  // the name of this rule has said since 0.189.5 and the one this panel has for it; `gl16` flashes the page black on every
  // present of a list (docs/50, docs/90).
  if (grays <= 4) return hal::UpdateMode::kGld16;
  // **A photograph**: all sixteen, or most of them, and only the full wash leaves the paper clean.
  return hal::UpdateMode::kGc16;
}

uint16_t levels_shown() { return g_levels; }
uint16_t paints_since_clean() { return g_paints; }

// **The face behind a handle**, which is the table `font_load` filled (docs/30, docs/46 C13).
const font::Face& font_face(int8_t handle) { return face_of(handle); }

}  // namespace ui
}  // namespace kernel

#endif  // LUNOK_GLASS
