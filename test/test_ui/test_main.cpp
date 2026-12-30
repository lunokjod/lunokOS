// The view of an app: the canvas it draws on, the damage it leaves with the quality of each region, the
// translation to where the view sits on the glass, and what happens when the system changes its size
// (docs/30, docs/50, docs/85).
//
// It is checked against the **emulator's own panel** (`emu::MemorySurface`), which speaks the same
// `hal::ISurface` contract as the Paper's controller and remembers each paint it was asked for: a
// canvas that copies itself with the wrong region or the wrong quality is a failed assertion here,
// instead of a page nobody can read on the board.
#include <stddef.h>
#include <stdio.h>
#include <string.h>

#include <unity.h>

#include "emu/model.h"
#include "emu/options.h"
#include "emu/surface.h"
#include "emu/gui.h"
#include "emu/ink.h"
#include "hal/hal.h"
#include "kernel/display.h"
#include "kernel/font.h"
#include "kernel/hand.h"
#include "kernel/meter.h"
#include "kernel/ui.h"
#include "pal/pal.h"

// One name for the policy, so the tests read like the document (docs/30).
namespace ui = kernel::ui;

void setUp(void) {}

void tearDown(void) {}

namespace {

bool g_booted = false;

// An emulator **with a glass**: the glass is the model's (`Model::glass`, the Paper) and it is on unless the
// run says no, which is what the binary does by itself. Only the two pieces this suite is about are
// booted —the board's surface and the app's canvas— because a full boot drags the disk and the radio in
// for nothing.
void boot_with_a_panel() {
  if (g_booted) return;
  emu::Options opts = emu::options();
  // **The board that has the panel**: the default model of the emulator is the ATOM, which has no screen to
  // try anything against (docs/50, docs/85).
  opts.board = "m5stack-paper";
  opts.display = true;
  // **The times of the hardware are paid in this suite**: it measures the ink and the bus of the glass,
  // and a paint that costs nothing is a paint no panel has (docs/85).
  opts.delays = true;
  emu::set_options(opts);
  kernel::display::boot(hal::platform());
  // **In the glass' own frame**, which is 960x540: this suite is about the damage and the copy, and the
  // turn has its own proof (test_orientation) and its own check in test_bar.
  kernel::display::set_rotation(0);
  ui::boot(hal::platform(), 0);  // no bar in this suite: the view is the whole glass
  g_booted = true;
}

emu::MemorySurface& glass() { return *emu::memory_surface(); }

// The level of one pixel of the view of the app, which is where a control without a buffer paints.
uint8_t view_level(uint16_t x, uint16_t y) {
  const ui::Canvas& view = ui::canvas();
  if (view.bits == nullptr || x >= view.width || y >= view.height) return 0;
  const uint8_t byte = view.bits[static_cast<uint32_t>(y) * view.stride + x / 2];
  return ((x & 1) == 0) ? static_cast<uint8_t>(byte >> 4) : static_cast<uint8_t>(byte & 0x0F);
}

// **A level of a control's own canvas** (0.184.0): a box paints into its own buffer —its own pixels, from 0,0— and the view
// only gets them when a present composes them, so a case about what a control draws reads the control and not the view.
// **The ink of a control that paints into the page**: a canvas with no view of its own has no buffer to read, so what
// it drew is read on the page at the place it was put (docs/90).
uint8_t placed_level(int16_t slot, uint16_t x, uint16_t y) {
  const ui::Canvas* canvas = ui::at(slot);
  if (canvas == nullptr) return 0;
  return view_level(static_cast<uint16_t>(canvas->x + x), static_cast<uint16_t>(canvas->y + y));
}

uint8_t box_level(int16_t slot, uint16_t x, uint16_t y) {
  const ui::Canvas* canvas = ui::at(slot);
  if (canvas == nullptr || canvas->bits == nullptr || x >= canvas->width || y >= canvas->height) return 0;
  const uint8_t byte = canvas->bits[static_cast<uint32_t>(y) * canvas->stride + x / 2];
  return ((x & 1) == 0) ? static_cast<uint8_t>(byte >> 4) : static_cast<uint8_t>(byte & 0x0F);
}

// Every test starts from the same place: an app attached, the view at the corner, nothing pending and
// **a white glass**. The glass is wiped through the app's own path —a clear and a present— because the
// emulator keeps what the last test painted, and a pixel *outside* the region of a test then answers
// about the test before it (it did: the `nothing beyond the region` assertion failed with 0).
void fresh_view() {
  boot_with_a_panel();
  ui::place(0, 0);
  ui::attach();
  ui::clear(15, nullptr);
  ui::present();
}

// **Waiting for ink is waiting on this machine**: the emulator's clock is the PC's, so the only way to see a
// paint end is to let time pass, which is what the kernel's own queue does when it has nothing to do
// (docs/85).
void wait_ms(int32_t ms) {
  pal::Event event;
  pal::system().queue()->pop(event, ms);
  // **Time passing is what moves the ink**: the panel is asked the way the window asks it when it
  // redraws, so a test that waits for a paint sees the paint arrive (docs/85).
  emu::memory_surface()->step_ink();
}

}  // namespace

// Before an app is attached there is no view: drawing does nothing and a present is refused, because
// the system does not hand a canvas to nobody (docs/30).
static void test_without_an_app_there_is_no_view() {
  boot_with_a_panel();
  TEST_ASSERT_FALSE(ui::present());
  TEST_ASSERT_EQUAL_UINT8(0, ui::damage_count());
  ui::fill_rect(0, 0, 4, 4, 0, nullptr);
  TEST_ASSERT_EQUAL_UINT8(15, ui::canvas().bits[0] >> 4);
  TEST_ASSERT_EQUAL_UINT8(15, ui::canvas().bits[0] & 0x0F);
}

// The canvas is the size of the glass, and it is white before anybody draws on it.
static void test_the_canvas_is_the_glass_and_starts_white() {
  fresh_view();
  TEST_ASSERT_TRUE(ui::available());
  TEST_ASSERT_EQUAL_UINT16(960, ui::width());
  TEST_ASSERT_EQUAL_UINT16(540, ui::height());
  TEST_ASSERT_EQUAL_UINT8(16, ui::levels());
  // Two pixels per byte, so a line of 960 is 480 bytes (docs/50).
  TEST_ASSERT_EQUAL_UINT16(480, ui::canvas().stride);
  TEST_ASSERT_EQUAL_UINT32(480u * 540u, ui::canvas().bytes);
  TEST_ASSERT_EQUAL_UINT8(15, ui::canvas().bits[0] >> 4);
  TEST_ASSERT_EQUAL_UINT8(15, ui::canvas().bits[0] & 0x0F);
}

// Drawing does not reach the glass: it stays on the canvas, and it is recorded as damage.
static void test_drawing_stays_on_the_canvas_and_leaves_damage() {
  fresh_view();
  const uint32_t blits = glass().blits();
  TEST_ASSERT_TRUE(ui::fill_rect(0, 0, 4, 2, 0, nullptr));
  TEST_ASSERT_EQUAL_UINT32(blits, glass().blits());
  TEST_ASSERT_EQUAL_UINT8(0, ui::canvas().bits[0]);        // two black pixels in the first byte
  TEST_ASSERT_EQUAL_UINT8(15, ui::canvas().bits[3] >> 4);  // and the rest is still white
  TEST_ASSERT_EQUAL_UINT8(1, ui::damage_count());
  TEST_ASSERT_EQUAL_UINT16(0, ui::damage(0).x);
  TEST_ASSERT_EQUAL_UINT16(4, ui::damage(0).w);
  TEST_ASSERT_EQUAL_UINT16(2, ui::damage(0).h);
  TEST_ASSERT_EQUAL(hal::UpdateMode::kDu, ui::damage(0).mode);  // the default quality
}

// A present copies **only the damage**, and asks for it with the quality it was drawn with.
static void test_present_sends_the_damage_with_its_quality() {
  fresh_view();
  const uint32_t before = glass().paint_count();
  TEST_ASSERT_TRUE(ui::fill_rect(8, 4, 4, 2, 0, "gc16"));
  TEST_ASSERT_TRUE(ui::present());
  TEST_ASSERT_EQUAL_UINT32(before + 1, glass().paint_count());
  const emu::MemorySurface::Paint* paint = glass().paint_at(before);
  TEST_ASSERT_NOT_NULL(paint);
  TEST_ASSERT_EQUAL(hal::UpdateMode::kGc16, paint->mode);
  TEST_ASSERT_EQUAL_UINT16(8, paint->x);
  TEST_ASSERT_EQUAL_UINT16(4, paint->y);
  TEST_ASSERT_EQUAL_UINT16(4, paint->w);
  TEST_ASSERT_EQUAL_UINT16(2, paint->h);
  TEST_ASSERT_EQUAL_UINT8(0, glass().level_at(8, 4));
  TEST_ASSERT_EQUAL_UINT8(0, glass().level_at(11, 5));
  TEST_ASSERT_EQUAL_UINT8(15, glass().level_at(12, 5));  // the edge of the rectangle
  TEST_ASSERT_EQUAL_UINT8(0, ui::damage_count());        // and nothing is pending now
}

// **The bar of a start over the picture of the app** (0.189.38, the owner: *«Make it so that on starting the app it does not refresh its
// view (not communicating damage to the panel?) on the eink screen, so the splash stays with the progress bar that grows
// while the app loads completely … Once it is finished, let us hide the progress bar and refresh the whole view»*): the
// picture an app names in its manifest washes the glass and the system **owes the whole page**, and that debt is what takes
// the picture away —so the present that pays it is the page of the app and not the bar of its start—. What this case
// measures is the door of a start: `present_over()` sends **the box** of what the app has drawn and leaves the debt, and the
// `present()` that comes after is the whole view with the cleaner. Two paints, and the first one is not the page.
static void test_the_boxes_of_a_start_go_up_over_the_picture_and_the_page_after(void) {
  fresh_view();
  ui::owe_the_page();
  const uint32_t before = glass().paint_count();
  TEST_ASSERT_TRUE(ui::fill_rect(100, 50, 40, 20, 0, nullptr));
  TEST_ASSERT_TRUE(ui::present_over());
  // **One paint and it is the box of what the app has drawn**, not the page: the splash of the manifest is still on the screen
  // under it (docs/30, docs/50).
  TEST_ASSERT_EQUAL_UINT32(before + 1, glass().paint_count());
  const emu::MemorySurface::Paint* bar = glass().paint_at(before);
  TEST_ASSERT_NOT_NULL(bar);
  TEST_ASSERT_EQUAL_UINT16(100, bar->x);
  TEST_ASSERT_EQUAL_UINT16(50, bar->y);
  TEST_ASSERT_EQUAL_UINT16(40, bar->w);
  TEST_ASSERT_EQUAL_UINT16(20, bar->h);
  TEST_ASSERT_EQUAL_UINT8(0, glass().level_at(100, 50));

  // **And the debt is still whole**: the present an app makes when it is ready is the whole view with the cleaner, which is
  // the one that washes the picture away (docs/30, docs/50). The app has cleared its page by then —the box of a start is
  // ink over the picture and not part of the page it presents—, which is what the last assertion reads.
  TEST_ASSERT_TRUE(ui::clear(15, nullptr));
  TEST_ASSERT_TRUE(ui::present());
  TEST_ASSERT_EQUAL_UINT32(before + 2, glass().paint_count());
  const emu::MemorySurface::Paint* page = glass().paint_at(before + 1);
  TEST_ASSERT_NOT_NULL(page);
  TEST_ASSERT_EQUAL_UINT16(0, page->x);
  TEST_ASSERT_EQUAL_UINT16(0, page->y);
  TEST_ASSERT_EQUAL_UINT16(ui::width(), page->w);
  TEST_ASSERT_EQUAL_UINT16(ui::height(), page->h);
  TEST_ASSERT_EQUAL(hal::UpdateMode::kGc16, page->mode);
  // **And the image is no longer there**, which is what the whole page does: the rectangle of the start is paper in the buffer the
  // whole view was painted from, because the app cleared its page before it presented (docs/30).
  TEST_ASSERT_EQUAL_UINT8(15, glass().level_at(100, 50));
}

// **A start with a picture does not pay the wash between two apps** (0.189.39, the owner: *«Check and see how many refreshes are made
// since the app that has called you closes, the splash and then our app»*): the app that comes with a picture in its
// manifest is about to wash the whole panel with it, so the clean page between two apps was a whole `gc16` painting a page
// nobody sees. What this case measures is the two things at once: **`attach_under_a_picture()` asks the glass for nothing**,
// and the page of the app that comes is still owed **whole and clean**, which is the pass that takes the picture away.
static void test_a_start_under_a_picture_does_not_clean_the_glass_first(void) {
  fresh_view();
  TEST_ASSERT_TRUE(ui::fill_rect(10, 10, 40, 20, 0, nullptr));
  TEST_ASSERT_TRUE(ui::present());
  const uint32_t before = glass().paint_count();

  ui::attach_under_a_picture();
  TEST_ASSERT_EQUAL_UINT32_MESSAGE(before, glass().paint_count(), "the clean page between two apps was asked for");

  // **And the page of the app arrives whole and clean**, which is the pass that takes the image and the ghost of before away.
  ui::owe_the_page();
  TEST_ASSERT_TRUE(ui::present());
  TEST_ASSERT_EQUAL_UINT32(before + 1, glass().paint_count());
  const emu::MemorySurface::Paint* page = glass().paint_at(before);
  TEST_ASSERT_NOT_NULL(page);
  TEST_ASSERT_EQUAL_UINT16(0, page->x);
  TEST_ASSERT_EQUAL_UINT16(0, page->y);
  TEST_ASSERT_EQUAL_UINT16(ui::width(), page->w);
  TEST_ASSERT_EQUAL_UINT16(ui::height(), page->h);
  TEST_ASSERT_EQUAL(hal::UpdateMode::kGc16, page->mode);
}

// **Two qualities of one turn are one paint when the glass says it is cheaper** (0.190.142): a photo and the line of text under it are
// not the same kind of ink, and the two boxes used to go up as two paints of their own. The wash of the second one is paid whatever the
// rectangle —120 ms of `du4` and 450 of `gc16`, and the ink is per paint—, so one `gc16` of the union costs less than the two apart, and
// the cleaner one paints the result of the quicker one as well. What this case measures is that the quality that arrives is the
// **stronger** of the two and that the paper between them is not painted with a poor one (docs/30, docs/50, docs/95).
static void test_two_qualities_are_one_paint_when_the_glass_says_so() {
  fresh_view();
  const uint32_t before = glass().paint_count();
  TEST_ASSERT_TRUE(ui::fill_rect(0, 0, 40, 20, 0, "du4"));
  TEST_ASSERT_TRUE(ui::fill_rect(0, 200, 40, 20, 3, "gc16"));
  TEST_ASSERT_EQUAL_UINT8(2, ui::damage_count());
  TEST_ASSERT_TRUE(ui::present());
  TEST_ASSERT_EQUAL_UINT32(before + 1, glass().paint_count());
  const emu::MemorySurface::Paint* paint = glass().paint_at(before);
  TEST_ASSERT_NOT_NULL(paint);
  TEST_ASSERT_EQUAL(hal::UpdateMode::kGc16, paint->mode);
  TEST_ASSERT_EQUAL_UINT16(0, paint->y);
  TEST_ASSERT_EQUAL_UINT16(220, paint->h);
}

// Two pieces of the same quality close together are one paint: an update is what an e-ink panel is slow
// at, and two of them for a frame drawn in two halves is a waste (docs/50).
static void test_damage_of_the_same_quality_merges() {
  fresh_view();
  const uint32_t before = glass().paint_count();
  TEST_ASSERT_TRUE(ui::fill_rect(0, 0, 40, 20, 0, "du"));
  TEST_ASSERT_TRUE(ui::fill_rect(40, 0, 40, 20, 0, "du"));
  TEST_ASSERT_EQUAL_UINT8(1, ui::damage_count());
  TEST_ASSERT_EQUAL_UINT16(80, ui::damage(0).w);
  TEST_ASSERT_TRUE(ui::present());
  TEST_ASSERT_EQUAL_UINT32(before + 1, glass().paint_count());
  TEST_ASSERT_EQUAL_UINT16(80, glass().paint_at(before)->w);
}

// A present with one quality paints everything pending with it: what a page that must look uniform
// asks for (docs/30).
//
// **Each box is painted on its own and not in the union of all of them** (0.179.57): a present with `mode` said the
// quality of the whole page and, on the way, made **one** region of everything pending —the union of two boxes that only
// share air is a box that also covers what nobody changed—. On the editor's keyboard that was `paint 6,54 534x602` for
// one letter. This case said `220` rows and what it says now is what it has to say: two paints of twenty rows each, both
// with the quality the app asked for, and the eight hundred pixels of paper in the middle untouched (docs/30, docs/50).
static void test_present_with_a_quality_overrides_the_damage() {
  fresh_view();
  const uint32_t before = glass().paint_count();
  TEST_ASSERT_TRUE(ui::fill_rect(0, 0, 40, 20, 0, "du4"));
  TEST_ASSERT_TRUE(ui::fill_rect(0, 200, 40, 20, 3, "du4"));
  TEST_ASSERT_TRUE(ui::present_all(hal::UpdateMode::kGc16));
  TEST_ASSERT_EQUAL_UINT32(before + 1, glass().paint_count());
  const emu::MemorySurface::Paint* paint = glass().paint_at(before);
  TEST_ASSERT_NOT_NULL(paint);
  // The quality is the one of the present and not the one of the boxes, which is what this case measures.
  TEST_ASSERT_EQUAL(hal::UpdateMode::kGc16, paint->mode);
  TEST_ASSERT_EQUAL_UINT16(0, paint->y);
  TEST_ASSERT_EQUAL_UINT16(220, paint->h);
  // And the paper between the two goes with the quality of the present, which is what one paint costs instead of two.
  TEST_ASSERT_EQUAL_UINT32(before + 1, glass().paint_count());
}

// **The damage is in the canvas' coordinates and the glass wants panel ones.** A view that sits in a
// corner is the normal case the day there are two of them (docs/30).
static void test_the_damage_is_translated_to_where_the_view_sits() {
  fresh_view();
  TEST_ASSERT_TRUE(ui::place(100, 50));
  TEST_ASSERT_EQUAL_UINT16(100, ui::canvas().x);
  TEST_ASSERT_EQUAL_UINT16(50, ui::canvas().y);
  const uint32_t before = glass().paint_count();
  TEST_ASSERT_TRUE(ui::fill_rect(0, 0, 4, 2, 0, "du"));
  TEST_ASSERT_TRUE(ui::present());
  const emu::MemorySurface::Paint* paint = glass().paint_at(before);
  TEST_ASSERT_NOT_NULL(paint);
  TEST_ASSERT_EQUAL_UINT16(100, paint->x);
  TEST_ASSERT_EQUAL_UINT16(50, paint->y);
  TEST_ASSERT_EQUAL_UINT16(4, paint->w);
  TEST_ASSERT_EQUAL_UINT16(2, paint->h);
  TEST_ASSERT_EQUAL_UINT8(0, glass().level_at(100, 50));
}

// A view that hangs off the glass paints only the part that is on it.
static void test_the_damage_is_cut_at_the_edge_of_the_glass() {
  fresh_view();
  TEST_ASSERT_TRUE(ui::place(940, 0));
  const uint32_t before = glass().paint_count();
  TEST_ASSERT_TRUE(ui::fill_rect(0, 0, 40, 2, 0, "du"));
  TEST_ASSERT_TRUE(ui::present());
  const emu::MemorySurface::Paint* paint = glass().paint_at(before);
  TEST_ASSERT_NOT_NULL(paint);
  TEST_ASSERT_EQUAL_UINT16(940, paint->x);
  TEST_ASSERT_EQUAL_UINT16(20, paint->w);  // twenty pixels are on the glass, twenty are not
  // And a region that is entirely off the glass is not a paint at all.
  const uint32_t after = glass().paint_count();
  TEST_ASSERT_TRUE(ui::place(1000, 0));
  TEST_ASSERT_TRUE(ui::fill_rect(0, 0, 4, 2, 0, "du"));
  TEST_ASSERT_TRUE(ui::present());
  TEST_ASSERT_EQUAL_UINT32(after, glass().paint_count());
}

// A clear marks the whole view: it is the app saying "this page is mine from corner to corner".
static void test_a_clear_is_the_whole_view() {
  fresh_view();
  const uint32_t before = glass().paint_count();
  TEST_ASSERT_TRUE(ui::clear(0, "init"));
  TEST_ASSERT_TRUE(ui::present());
  const emu::MemorySurface::Paint* paint = glass().paint_at(before);
  TEST_ASSERT_NOT_NULL(paint);
  TEST_ASSERT_EQUAL(hal::UpdateMode::kInit, paint->mode);
  TEST_ASSERT_EQUAL_UINT16(0, paint->x);
  TEST_ASSERT_EQUAL_UINT16(0, paint->y);
  TEST_ASSERT_EQUAL_UINT16(960, paint->w);
  TEST_ASSERT_EQUAL_UINT16(540, paint->h);
  TEST_ASSERT_EQUAL_UINT8(0, glass().level_at(500, 300));
}

// A pixel is one nibble: the even x is the high one, which is the packing the glass takes.
static void test_a_pixel_is_one_nibble() {
  fresh_view();
  TEST_ASSERT_TRUE(ui::pixel(0, 10, 3, nullptr));
  TEST_ASSERT_EQUAL_UINT8(3, ui::canvas().bits[10 * 480] >> 4);
  TEST_ASSERT_EQUAL_UINT8(15, ui::canvas().bits[10 * 480] & 0x0F);
  TEST_ASSERT_TRUE(ui::pixel(1, 10, 5, nullptr));
  TEST_ASSERT_EQUAL_UINT8(5, ui::canvas().bits[10 * 480] & 0x0F);
}

// Nothing is drawn outside the view, and a rectangle that hangs over the edge is cut: the canvas is the
// only thing an app can reach.
static void test_drawing_outside_the_view_is_dropped() {
  fresh_view();
  TEST_ASSERT_TRUE(ui::fill_rect(958, 538, 40, 40, 0, nullptr));
  TEST_ASSERT_EQUAL_UINT8(1, ui::damage_count());
  TEST_ASSERT_EQUAL_UINT16(2, ui::damage(0).w);
  TEST_ASSERT_EQUAL_UINT16(2, ui::damage(0).h);
  TEST_ASSERT_TRUE(ui::present());
  TEST_ASSERT_TRUE(ui::fill_rect(960, 0, 10, 10, 0, nullptr));  // entirely outside
  TEST_ASSERT_EQUAL_UINT8(0, ui::damage_count());
}

// A quality that is not one of the eight of this glass is refused, not rounded to another one.
static void test_an_unknown_quality_is_refused() {
  fresh_view();
  TEST_ASSERT_FALSE(ui::fill_rect(0, 0, 4, 4, 0, "gc17"));
  TEST_ASSERT_EQUAL_UINT8(0, ui::damage_count());
  TEST_ASSERT_FALSE(ui::clear(15, "fast"));
  TEST_ASSERT_FALSE(ui::pixel(0, 0, 0, "du2"));
}

// **Past the room of the list everything pending becomes one region** (0.179.5): the quality of that one region is the
// strongest of what it holds —and whether one of them named it—, because the present is the one that decides what a page
// goes up with and a page of nine boxes is a page and not a photograph. It used to be `gc16` here, which is the pass that
// flashes, and it made every page with more than eight controls a page that blinked (docs/30, docs/50).
static void test_a_flood_of_regions_becomes_one_paint() {
  fresh_view();
  for (uint16_t i = 0; i < ui::kMaxDamage; ++i) {
    TEST_ASSERT_TRUE(ui::fill_rect(0, static_cast<uint16_t>(i * 60), 10, 10, 0, "du"));
  }
  TEST_ASSERT_EQUAL_UINT8(ui::kMaxDamage, ui::damage_count());
  // One more and the list is full: everything becomes one region.
  TEST_ASSERT_TRUE(ui::fill_rect(0, 500, 10, 10, 0, "du"));
  TEST_ASSERT_EQUAL_UINT8(1, ui::damage_count());
  // The eight pieces were `du` and they said so: the one region keeps the strongest of them, and the present with no quality
  // of its own is what gives the page what it deserves.
  TEST_ASSERT_EQUAL(hal::UpdateMode::kDu, ui::damage(0).mode);
  TEST_ASSERT_TRUE(ui::damage(0).named);
  TEST_ASSERT_EQUAL_UINT16(510, ui::damage(0).h);
}

// Another size is another canvas, white, with nothing pending, and the app is told to draw it again —
// the system does not know what belongs on a view it did not draw (docs/30).
static void test_a_resize_makes_a_white_canvas_of_another_size() {
  fresh_view();
  TEST_ASSERT_TRUE(ui::place(20, 30));
  TEST_ASSERT_TRUE(ui::fill_rect(0, 0, 8, 8, 0, nullptr));
  TEST_ASSERT_EQUAL_UINT8(1, ui::damage_count());
  TEST_ASSERT_TRUE(ui::resize(320, 240));
  TEST_ASSERT_EQUAL_UINT16(320, ui::width());
  TEST_ASSERT_EQUAL_UINT16(240, ui::height());
  TEST_ASSERT_EQUAL_UINT16(160, ui::canvas().stride);
  TEST_ASSERT_EQUAL_UINT8(0, ui::damage_count());
  // The place of the view is the system's and it survives a resize.
  TEST_ASSERT_EQUAL_UINT16(20, ui::canvas().x);
  TEST_ASSERT_EQUAL_UINT16(30, ui::canvas().y);
  TEST_ASSERT_EQUAL_UINT8(15, ui::canvas().bits[0] >> 4);
  TEST_ASSERT_TRUE(ui::resize(960, 540));  // back, for the tests that come next
  TEST_ASSERT_TRUE(ui::place(0, 0));
}

// A view of nothing is refused instead of being made into a canvas that cannot be copied.
static void test_a_view_of_nothing_is_refused() {
  fresh_view();
  TEST_ASSERT_FALSE(ui::resize(0, 100));
  TEST_ASSERT_FALSE(ui::resize(100, 0));
  TEST_ASSERT_EQUAL_UINT16(960, ui::width());
}

// A region that starts at an odd pixel: the two pixels of a nibble go to two different bytes of the
// glass, and reading the source with the panel's column instead of the region's put somebody else's
// pixels there (found while reviewing the path, 1/11).
static void test_a_region_at_an_odd_x_lands_where_it_says() {
  fresh_view();
  const uint32_t before = glass().paint_count();
  TEST_ASSERT_TRUE(ui::fill_rect(101, 10, 2, 2, 0, "du"));
  // The damage is kept in whole nibbles: the region starts at 100 and carries one extra pixel.
  TEST_ASSERT_EQUAL_UINT16(100, ui::damage(0).x);
  TEST_ASSERT_EQUAL_UINT16(4, ui::damage(0).w);
  TEST_ASSERT_TRUE(ui::present());
  const emu::MemorySurface::Paint* paint = glass().paint_at(before);
  TEST_ASSERT_NOT_NULL(paint);
  TEST_ASSERT_EQUAL_UINT16(100, paint->x);
  TEST_ASSERT_EQUAL_UINT8(15, glass().level_at(100, 10));  // the neighbour, from the canvas
  TEST_ASSERT_EQUAL_UINT8(0, glass().level_at(101, 10));
  TEST_ASSERT_EQUAL_UINT8(0, glass().level_at(102, 11));
  TEST_ASSERT_EQUAL_UINT8(15, glass().level_at(103, 10));
  TEST_ASSERT_EQUAL_UINT8(15, glass().level_at(104, 10));  // and nothing beyond the region
}

// **A canvas of the app's own lands where it is placed, and only there.** It is a buffer the app fills
// and the system composes into the view at the place it was given: the ink of a control costs nothing
// until it moves (docs/90).
static void test_a_child_canvas_lands_where_it_is_placed() {
  fresh_view();
  int16_t slot = -1;
  TEST_ASSERT_TRUE(ui::create(20, 10, -1, true, slot));
  TEST_ASSERT_TRUE(ui::canvas_fill_rect(slot, 0, 0, 20, 10, 0, "du"));
  TEST_ASSERT_TRUE(ui::place(slot, 100, 50));
  TEST_ASSERT_TRUE(ui::present());
  TEST_ASSERT_EQUAL_UINT8(0, glass().level_at(100, 50));
  TEST_ASSERT_EQUAL_UINT8(0, glass().level_at(119, 59));
  // Outside it, the page is the page's.
  TEST_ASSERT_EQUAL_UINT8(15, glass().level_at(99, 50));
  TEST_ASSERT_EQUAL_UINT8(15, glass().level_at(120, 59));
  TEST_ASSERT_EQUAL_UINT8(15, glass().level_at(100, 60));
}

// A canvas has a border and nothing gets out of it: a rectangle bigger than the canvas is cut at the
// border, and one that starts outside paints nothing at all (docs/90).
static void test_a_canvas_is_cut_at_its_border() {
  fresh_view();
  int16_t slot = -1;
  TEST_ASSERT_TRUE(ui::create(20, 10, -1, true, slot));
  TEST_ASSERT_TRUE(ui::canvas_fill_rect(slot, 0, 0, 200, 200, 0, "du"));
  TEST_ASSERT_TRUE(ui::canvas_fill_rect(slot, 40, 40, 10, 10, 0, "du"));  // outside: nothing
  TEST_ASSERT_TRUE(ui::place(slot, 0, 0));
  TEST_ASSERT_TRUE(ui::present());
  TEST_ASSERT_EQUAL_UINT8(0, glass().level_at(19, 9));
  TEST_ASSERT_EQUAL_UINT8(15, glass().level_at(20, 0));
  TEST_ASSERT_EQUAL_UINT8(15, glass().level_at(0, 10));
  TEST_ASSERT_EQUAL_UINT8(15, glass().level_at(45, 45));
}

// **A page that clears itself asks its controls to draw again** (0.186.0): the paper of a `clear` takes the ink of
// every control inside the box, and a control is composed into its father **only where it has damage of its own** —so
// the page came back without the control that had not moved, and no present put it there again—. That is the 2048 with
// no New button: «the new button disappears» (the paper's owner, 14/11). The rule is the one a hole in the page already
// follows, and this is the case that holds it (docs/30, docs/90).
static void test_a_page_that_clears_itself_asks_its_controls_to_draw_again() {
  fresh_view();
  int16_t slot = -1;
  TEST_ASSERT_TRUE(ui::create(40, 20, -1, true, slot));
  TEST_ASSERT_TRUE(ui::canvas_fill_rect(slot, 0, 0, 40, 20, 0, "du"));
  TEST_ASSERT_TRUE(ui::place(slot, 100, 50));
  TEST_ASSERT_TRUE(ui::present());
  TEST_ASSERT_EQUAL_UINT8(0, glass().level_at(110, 55));

  // The app's own hand: paper over the whole page, and the control has not moved, so nothing of it is marked.
  TEST_ASSERT_TRUE(ui::clear(15, nullptr));
  TEST_ASSERT_TRUE(ui::present());
  TEST_ASSERT_EQUAL_UINT8(0, glass().level_at(110, 55));   // the control is on the page again
  TEST_ASSERT_EQUAL_UINT8(0, glass().level_at(100, 50));   // and its whole box is
  TEST_ASSERT_EQUAL_UINT8(15, glass().level_at(140, 55));  // outside it the page is paper
  TEST_ASSERT_EQUAL_UINT8(15, glass().level_at(110, 70));
}

// **A canvas that paints nothing is composed as nothing**: a present with nothing painted anywhere does
// not touch the glass, and a painted control is one paint of its own rectangle (docs/30, docs/90).
static void test_a_canvas_that_paints_nothing_composes_nothing() {
  fresh_view();
  const uint32_t before = glass().paint_count();
  int16_t slot = -1;
  TEST_ASSERT_TRUE(ui::create(20, 10, -1, true, slot));
  TEST_ASSERT_TRUE(ui::place(slot, 30, 30));
  TEST_ASSERT_TRUE(ui::present());
  TEST_ASSERT_EQUAL_UINT32(before, glass().paint_count());

  TEST_ASSERT_TRUE(ui::canvas_fill_rect(slot, 0, 0, 20, 10, 0, "du"));
  TEST_ASSERT_TRUE(ui::present());
  TEST_ASSERT_EQUAL_UINT32(before + 1, glass().paint_count());
  const emu::MemorySurface::Paint* paint = glass().paint_at(before);
  TEST_ASSERT_NOT_NULL(paint);
  TEST_ASSERT_EQUAL_UINT16(30, paint->x);
  TEST_ASSERT_EQUAL_UINT16(30, paint->y);
  TEST_ASSERT_EQUAL_UINT16(20, paint->w);
  TEST_ASSERT_EQUAL_UINT16(10, paint->h);
}

// **A view is the memory's to give and not a number of the header** (0.174.5): a page may have as many controls with
// a buffer as the extra memory holds —the launcher of eleven apps has eleven pictures— and a buffer that does not fit
// is refused by the allocator. **A canvas given back is a canvas to take**, and the view of the app is the system's
// (docs/90).
static void test_the_views_are_as_many_as_the_memory_gives_and_are_given_back() {
  fresh_view();
  // **Eleven pictures of a grid**, which is what the launcher asks for and what the eight of the header were not
  // enough for: the eighth `ui.canvas` came back `nil` and four cells of the home page had no icon (10/11).
  const uint8_t kPictures = 11;
  int16_t slots[kPictures] = {};
  for (uint8_t i = 0; i < kPictures; ++i) {
    TEST_ASSERT_TRUE(ui::create(72, 72, -1, true, slots[i]));
    TEST_ASSERT_TRUE(ui::at(slots[i]) != nullptr);
    TEST_ASSERT_NOT_NULL(ui::at(slots[i])->bits);
  }
  // **And past the memory there is no view**: the refusal is the allocator's —`ui.canvas` in Lua turns it into
  // `nil, E_NOMEM`— and not a comparison with a constant of this header (docs/75).
  TEST_ASSERT_TRUE(ui::release(slots[0]));
  // **Given back does not mean free yet**: the buffer lives until the next present has painted over it, and
  // then the slot is one to take (docs/90).
  TEST_ASSERT_NOT_NULL(ui::at(slots[0]));
  TEST_ASSERT_TRUE(ui::present());
  TEST_ASSERT_NULL(ui::at(slots[0]));
  int16_t again = -1;
  TEST_ASSERT_TRUE(ui::create(8, 8, -1, true, again));
  TEST_ASSERT_FALSE(ui::release(0));
}

// A view made again —a resize, a turn— **takes the canvases inside it with it**: the slots are free and
// the objects an app was holding point at nothing, which is what the generation check is for (docs/90).
static void test_a_view_made_again_takes_the_canvases_with_it() {
  fresh_view();
  int16_t slot = -1;
  TEST_ASSERT_TRUE(ui::create(20, 10, -1, true, slot));
  TEST_ASSERT_TRUE(ui::resize(320, 240));
  TEST_ASSERT_NULL(ui::at(slot));
  TEST_ASSERT_TRUE(ui::resize(960, 540));
}

// **A line is a line, and it costs one region.** A diagonal drawn pixel by pixel must not look like two
// hundred separate draws: the damage of a shape is the box it covers, or the list of eight fills and the
// whole canvas becomes one `gc16` (docs/30, docs/50).
static void test_a_line_is_a_line_and_costs_one_region() {
  fresh_view();
  int16_t slot = -1;
  TEST_ASSERT_TRUE(ui::create(40, 40, -1, true, slot));
  TEST_ASSERT_TRUE(ui::canvas_line(slot, 0, 0, 39, 39, 0, "du"));
  TEST_ASSERT_EQUAL_UINT8(1, ui::canvas_damage(slot));
  TEST_ASSERT_TRUE(ui::place(slot, 10, 10));
  TEST_ASSERT_TRUE(ui::present());
  // The diagonal is ink, its neighbours are not.
  TEST_ASSERT_EQUAL_UINT8(0, glass().level_at(10, 10));
  TEST_ASSERT_EQUAL_UINT8(0, glass().level_at(30, 30));
  TEST_ASSERT_EQUAL_UINT8(15, glass().level_at(11, 10));
  TEST_ASSERT_EQUAL_UINT8(15, glass().level_at(10, 11));
  // A straight line is a rectangle, and it lands on its own row.
  int16_t flat = -1;
  TEST_ASSERT_TRUE(ui::create(20, 6, -1, true, flat));
  TEST_ASSERT_TRUE(ui::canvas_line(flat, 0, 3, 19, 3, 0, "du"));
  TEST_ASSERT_TRUE(ui::place(flat, 0, 60));
  TEST_ASSERT_TRUE(ui::present());
  TEST_ASSERT_EQUAL_UINT8(0, glass().level_at(0, 63));
  TEST_ASSERT_EQUAL_UINT8(0, glass().level_at(19, 63));
  TEST_ASSERT_EQUAL_UINT8(15, glass().level_at(0, 62));
}

// A frame is the outside of the box and the inside is left alone; a disc is all of it and a circle is the
// line round (docs/30).
static void test_a_frame_an_empty_inside_and_a_disc_a_full_one() {
  fresh_view();
  int16_t slot = -1;
  TEST_ASSERT_TRUE(ui::create(40, 40, -1, true, slot));
  TEST_ASSERT_TRUE(ui::canvas_frame(slot, 4, 4, 20, 20, 0, "du"));
  TEST_ASSERT_TRUE(ui::canvas_disc(slot, 30, 10, 6, 0, "du"));
  TEST_ASSERT_TRUE(ui::canvas_circle(slot, 30, 30, 6, 0, "du"));
  TEST_ASSERT_TRUE(ui::place(slot, 0, 0));
  TEST_ASSERT_TRUE(ui::present());
  // The frame: border ink, inside the canvas' own white.
  TEST_ASSERT_EQUAL_UINT8(0, glass().level_at(4, 4));
  TEST_ASSERT_EQUAL_UINT8(0, glass().level_at(23, 23));
  TEST_ASSERT_EQUAL_UINT8(15, glass().level_at(10, 10));
  // The disc: its middle is ink. The circle: its middle is not, and its edge is.
  TEST_ASSERT_EQUAL_UINT8(0, glass().level_at(30, 10));
  TEST_ASSERT_EQUAL_UINT8(15, glass().level_at(30, 30));
  TEST_ASSERT_EQUAL_UINT8(0, glass().level_at(30 + 6, 30));
}

// **A text is cut at the border of the canvas**, which is what a label is made of: a canvas has a border
// and nothing gets out of it, so a text that is too big loses what does not fit and nothing else
// (docs/30, docs/90).
static void test_a_text_is_cut_at_the_canvas_border() {
  fresh_view();
  int16_t slot = -1;
  TEST_ASSERT_TRUE(ui::create(20, 10, -1, true, slot));
  // "II" at twice the size is 22 pixels wide and 14 tall: wider and taller than the canvas.
  TEST_ASSERT_TRUE(ui::canvas_text(slot, 0, 0, "II", 2, 0, "du"));
  TEST_ASSERT_TRUE(ui::place(slot, 100, 100));
  TEST_ASSERT_TRUE(ui::present());
  // The stem of the first letter —the middle column of the glyph, at twice the size— is ink.
  TEST_ASSERT_EQUAL_UINT8(0, glass().level_at(104, 102));
  // The second letter starts at twelve and its right column lands at eighteen: **the text reaches the
  // border**, which is what cutting means; a text that did not fit was dropped whole before this.
  TEST_ASSERT_EQUAL_UINT8(0, glass().level_at(118, 100));
  // And nothing at all past the canvas, on either side: it is twenty by ten and the text is 22 by 14.
  TEST_ASSERT_EQUAL_UINT8(15, glass().level_at(120, 100));
  TEST_ASSERT_EQUAL_UINT8(15, glass().level_at(100, 110));
  TEST_ASSERT_EQUAL_UINT8(15, glass().level_at(121, 105));
}

// The same five calls exist on the view of the app, which is the canvas the system gave it (docs/30).
static void test_the_primitives_are_on_the_view_too() {
  fresh_view();
  TEST_ASSERT_TRUE(ui::canvas_line(0, 0, 0, 30, 30, 0, "du"));
  TEST_ASSERT_TRUE(ui::canvas_frame(0, 40, 40, 10, 10, 0, "du"));
  TEST_ASSERT_TRUE(ui::canvas_disc(0, 60, 60, 3, 0, "du"));
  TEST_ASSERT_TRUE(ui::canvas_circle(0, 70, 70, 3, 0, "du"));
  TEST_ASSERT_TRUE(ui::canvas_text(0, 0, 200, "HI", 1, 0, "du"));
  TEST_ASSERT_TRUE(ui::present());
  TEST_ASSERT_EQUAL_UINT8(0, glass().level_at(0, 0));
  TEST_ASSERT_EQUAL_UINT8(0, glass().level_at(45, 40));
  TEST_ASSERT_EQUAL_UINT8(0, glass().level_at(60, 60));
}

// **A canvas can hold another one, and the inside lands inside it**: the place of a child is read in the
// pixels of its father, so nesting is nesting and not arithmetic at every draw (docs/90).
static void test_a_canvas_can_hold_another_one_and_lands_inside_it() {
  fresh_view();
  int16_t outer = -1;
  int16_t inner = -1;
  TEST_ASSERT_TRUE(ui::create(40, 40, -1, true, outer));
  TEST_ASSERT_TRUE(ui::create(20, 20, outer, true, inner));
  TEST_ASSERT_EQUAL_INT8(outer, ui::parent_of(inner));
  TEST_ASSERT_TRUE(ui::canvas_fill_rect(inner, 0, 0, 20, 20, 0, "du"));
  TEST_ASSERT_TRUE(ui::place(outer, 10, 10));
  TEST_ASSERT_TRUE(ui::place(inner, 5, 5));
  TEST_ASSERT_TRUE(ui::present());
  TEST_ASSERT_EQUAL_UINT8(0, glass().level_at(15, 15));
  TEST_ASSERT_EQUAL_UINT8(0, glass().level_at(34, 34));
  TEST_ASSERT_EQUAL_UINT8(15, glass().level_at(35, 35));
  TEST_ASSERT_EQUAL_UINT8(15, glass().level_at(14, 14));
}

// **The order of the children is the order of the layers**: the one added later is composed later and it
// is in front where the two overlap (docs/90).
static void test_children_are_layers_in_the_order_they_were_added() {
  fresh_view();
  int16_t first = -1;
  int16_t second = -1;
  TEST_ASSERT_TRUE(ui::create(30, 30, -1, true, first));
  TEST_ASSERT_TRUE(ui::create(30, 30, -1, true, second));
  TEST_ASSERT_TRUE(ui::canvas_fill_rect(first, 0, 0, 30, 30, 0, "du"));
  TEST_ASSERT_TRUE(ui::canvas_fill_rect(second, 0, 0, 30, 30, 15, "du"));
  TEST_ASSERT_TRUE(ui::place(first, 0, 0));
  TEST_ASSERT_TRUE(ui::place(second, 10, 10));
  TEST_ASSERT_TRUE(ui::present());
  TEST_ASSERT_EQUAL_UINT8(15, glass().level_at(20, 20));  // the later one wins
  TEST_ASSERT_EQUAL_UINT8(0, glass().level_at(5, 5));     // where only the first one is
}

// **One father**: a canvas moved into another leaves the one it was in, and a canvas cannot end up inside
// itself. The view of the app is nobody's child (docs/90).
static void test_a_canvas_has_one_father_and_cannot_hold_itself() {
  fresh_view();
  int16_t outer = -1;
  int16_t inner = -1;
  int16_t other = -1;
  TEST_ASSERT_TRUE(ui::create(20, 20, -1, true, outer));
  TEST_ASSERT_TRUE(ui::create(10, 10, outer, true, inner));
  TEST_ASSERT_FALSE(ui::reparent(outer, inner));
  TEST_ASSERT_FALSE(ui::reparent(0, inner));
  TEST_ASSERT_TRUE(ui::create(40, 40, -1, true, other));
  TEST_ASSERT_TRUE(ui::reparent(inner, other));
  TEST_ASSERT_EQUAL_INT8(other, ui::parent_of(inner));
  // Its place is now read in the new father's pixels.
  TEST_ASSERT_TRUE(ui::place(inner, 1, 1));
  TEST_ASSERT_TRUE(ui::canvas_fill_rect(inner, 0, 0, 10, 10, 0, "du"));
  TEST_ASSERT_TRUE(ui::place(other, 100, 100));
  TEST_ASSERT_TRUE(ui::present());
  TEST_ASSERT_EQUAL_UINT8(0, glass().level_at(101, 101));
  TEST_ASSERT_EQUAL_UINT8(0, glass().level_at(110, 110));  // the last pixel of a 10 by 10 canvas
  TEST_ASSERT_EQUAL_UINT8(15, glass().level_at(111, 111));
}

// **A control with nothing changed is not drawn.** The flag is set when the canvas is made, it is cleared
// when it has been drawn, and **moving a canvas sets it again, and on its fathers too**: a child that
// moved left its pixels inside its father's buffer and the father is the one that paints them over
// (docs/90).
static void test_a_canvas_is_only_drawn_when_something_changed() {
  fresh_view();
  int16_t father = -1;
  int16_t child = -1;
  TEST_ASSERT_TRUE(ui::create(40, 40, -1, true, father));
  TEST_ASSERT_TRUE(ui::create(20, 20, father, true, child));
  // New canvases owe a draw, and the view inside them does too.
  TEST_ASSERT_TRUE(ui::needs_draw(father));
  TEST_ASSERT_TRUE(ui::needs_draw(child));
  TEST_ASSERT_TRUE(ui::mark_drawn(father));
  TEST_ASSERT_TRUE(ui::mark_drawn(child));
  TEST_ASSERT_FALSE(ui::needs_draw(father));
  TEST_ASSERT_FALSE(ui::needs_draw(child));
  // Moving the child is a reason, and it goes up to the father.
  TEST_ASSERT_TRUE(ui::place(child, 5, 5));
  TEST_ASSERT_TRUE(ui::needs_draw(child));
  TEST_ASSERT_TRUE(ui::needs_draw(father));
  // Asking for the place it already has is not a change.
  TEST_ASSERT_TRUE(ui::mark_drawn(father));
  TEST_ASSERT_TRUE(ui::mark_drawn(child));
  TEST_ASSERT_TRUE(ui::place(child, 5, 5));
  TEST_ASSERT_FALSE(ui::needs_draw(child));
  // And what the app says is a change, is one — **but only for that canvas**: a control that changed its
  // own pixels is composed over its father again, so the father has nothing of its own to paint (docs/90).
  TEST_ASSERT_TRUE(ui::invalidate(child));
  TEST_ASSERT_TRUE(ui::needs_draw(child));
  TEST_ASSERT_FALSE(ui::needs_draw(father));
}

// **A control that redraws itself paints only what it owes.** The box opens before `on_draw` and every
// primitive is cut at it, so a control asked to repaint a strip does not repaint its page; the region that
// reaches the glass is that strip, at the quality the drawing asked for (docs/30, docs/90).
static void test_a_redraw_is_cut_to_the_box_the_control_owes() {
  fresh_view();
  int16_t slot = -1;
  TEST_ASSERT_TRUE(ui::create(40, 40, -1, true, slot));
  TEST_ASSERT_TRUE(ui::place(slot, 0, 0));
  TEST_ASSERT_TRUE(ui::mark_drawn(slot));
  // One reason, and it has a box: this is what changed.
  TEST_ASSERT_TRUE(ui::invalidate_rect(slot, 5, 5, 10, 10));
  TEST_ASSERT_TRUE(ui::begin_draw(slot));
  // The control's paint asks for the whole canvas and gets its box.
  TEST_ASSERT_TRUE(ui::canvas_fill_rect(slot, 0, 0, 40, 40, 0, "du"));
  TEST_ASSERT_TRUE(ui::canvas_text(slot, 0, 0, "WWWW", 2, 0, "du"));
  TEST_ASSERT_TRUE(ui::end_draw(slot));
  TEST_ASSERT_EQUAL_UINT8(1, ui::canvas_damage(slot));
  // The region is kept in whole nibbles, so the box that starts at 5 is copied from 4 and is 12 wide.
  TEST_ASSERT_EQUAL_UINT16(4, ui::at(slot)->damage[0].x);
  TEST_ASSERT_EQUAL_UINT16(12, ui::at(slot)->damage[0].w);
  TEST_ASSERT_TRUE(ui::present());
  // Inside the box there is ink, and outside it the page is untouched.
  TEST_ASSERT_EQUAL_UINT8(0, glass().level_at(5, 5));
  TEST_ASSERT_EQUAL_UINT8(0, glass().level_at(14, 14));
  TEST_ASSERT_EQUAL_UINT8(15, glass().level_at(4, 5));
  TEST_ASSERT_EQUAL_UINT8(15, glass().level_at(15, 5));
  TEST_ASSERT_EQUAL_UINT8(15, glass().level_at(5, 4));
  TEST_ASSERT_EQUAL_UINT8(15, glass().level_at(5, 15));
  // And the box is closed: the next draw of this canvas paints where it wants again.
  TEST_ASSERT_TRUE(ui::mark_drawn(slot));
  TEST_ASSERT_TRUE(ui::begin_draw(slot));
  TEST_ASSERT_TRUE(ui::end_draw(slot));
}

// **A control can have no view at all**, and it is not a hole in the tree: a grid, a box or a spacer is a
// frame with children, it costs no pixels, and its children land where the chain of places says. Twenty
// of them fit where one canvas would not (docs/90).
static void test_a_control_without_a_view_is_a_frame_in_the_tree() {
  fresh_view();
  int16_t box = -1;
  int16_t inside = -1;
  TEST_ASSERT_TRUE(ui::create(40, 40, -1, false, box));
  TEST_ASSERT_NULL(ui::at(box)->bits);
  TEST_ASSERT_EQUAL_UINT32(0, ui::at(box)->bytes);
  TEST_ASSERT_TRUE(ui::create(10, 10, box, true, inside));
  TEST_ASSERT_TRUE(ui::canvas_fill_rect(inside, 0, 0, 10, 10, 0, "du"));
  TEST_ASSERT_TRUE(ui::place(box, 20, 20));
  TEST_ASSERT_TRUE(ui::place(inside, 5, 5));
  TEST_ASSERT_TRUE(ui::present());
  // The child of a control with no view lands on the view, through the box's place.
  TEST_ASSERT_EQUAL_UINT8(0, glass().level_at(25, 25));
  TEST_ASSERT_EQUAL_UINT8(0, glass().level_at(34, 34));
  TEST_ASSERT_EQUAL_UINT8(15, glass().level_at(35, 35));
  TEST_ASSERT_EQUAL_UINT8(15, glass().level_at(24, 24));
}

// And a control with no view draws **on the canvas that holds it, cut at its own frame**: a label inside a
// grid inside the view paints on the view and cannot paint outside the cell it was given (docs/90).
static void test_a_control_without_a_view_paints_on_the_one_that_holds_it() {
  fresh_view();
  int16_t grid = -1;
  int16_t cell = -1;
  TEST_ASSERT_TRUE(ui::create(60, 40, -1, false, grid));
  TEST_ASSERT_TRUE(ui::place(grid, 10, 10));
  TEST_ASSERT_TRUE(ui::create(20, 10, grid, false, cell));
  TEST_ASSERT_TRUE(ui::place(cell, 5, 5));
  // The cell asks for more than its frame: the frame is what it gets.
  TEST_ASSERT_TRUE(ui::canvas_fill_rect(cell, 0, 0, 100, 100, 0, "du"));
  TEST_ASSERT_TRUE(ui::present());
  // Inside the cell —the grid's place plus its own— there is ink.
  TEST_ASSERT_EQUAL_UINT8(0, glass().level_at(15, 15));
  TEST_ASSERT_EQUAL_UINT8(0, glass().level_at(34, 24));
  // And nothing outside it, neither on the grid nor on the page.
  TEST_ASSERT_EQUAL_UINT8(15, glass().level_at(35, 15));
  TEST_ASSERT_EQUAL_UINT8(15, glass().level_at(15, 25));
  TEST_ASSERT_EQUAL_UINT8(15, glass().level_at(40, 30));
  // The damage is on the view, because the cell has no buffer of its own.
  TEST_ASSERT_EQUAL_UINT8(0, ui::canvas_damage(cell));
}

// **A control that goes away is cleaned before it is freed.** Its pixels are on the page and its buffer is
// still in use until the next present has painted over them: it is marked, the control that paints is told
// the rectangle it leaves, and the slot is given back **after** the clean paint. No ghost on the paper and
// nothing stale in a buffer somebody else will get (docs/90).
static void test_a_canvas_that_goes_away_is_clean_before_it_is_freed() {
  fresh_view();
  int16_t slot = -1;
  TEST_ASSERT_TRUE(ui::create(20, 10, -1, true, slot));
  TEST_ASSERT_TRUE(ui::canvas_fill_rect(slot, 0, 0, 20, 10, 0, "du"));
  TEST_ASSERT_TRUE(ui::place(slot, 10, 10));
  TEST_ASSERT_TRUE(ui::present());
  TEST_ASSERT_EQUAL_UINT8(0, glass().level_at(10, 10));

  TEST_ASSERT_TRUE(ui::release(slot));
  // **Still here**: the slot and the buffer live until the page is clean.
  TEST_ASSERT_NOT_NULL(ui::at(slot));
  TEST_ASSERT_TRUE(ui::at(slot)->pending_release);
  // And what paints has been told the rectangle it leaves behind.
  TEST_ASSERT_TRUE(ui::needs_draw(0));

  // The painter paints over that box, and the present lets go of the control.
  TEST_ASSERT_TRUE(ui::fill_rect(10, 10, 20, 10, 15, "du"));
  TEST_ASSERT_TRUE(ui::present());
  TEST_ASSERT_NULL(ui::at(slot));
  TEST_ASSERT_EQUAL_UINT8(15, glass().level_at(10, 10));
  TEST_ASSERT_EQUAL_UINT8(15, glass().level_at(29, 19));
}

// And the children go with the father: a father that goes away takes everything inside it, and all of it
// is freed after the same clean paint (docs/90).
static void test_a_canvas_takes_its_children_with_it_when_it_goes() {
  fresh_view();
  int16_t father = -1;
  int16_t child = -1;
  TEST_ASSERT_TRUE(ui::create(40, 40, -1, true, father));
  TEST_ASSERT_TRUE(ui::create(10, 10, father, true, child));
  TEST_ASSERT_TRUE(ui::canvas_fill_rect(child, 0, 0, 10, 10, 0, "du"));
  TEST_ASSERT_TRUE(ui::place(father, 10, 10));
  TEST_ASSERT_TRUE(ui::present());
  TEST_ASSERT_EQUAL_UINT8(0, glass().level_at(10, 10));

  TEST_ASSERT_TRUE(ui::release(father));
  TEST_ASSERT_TRUE(ui::at(father)->pending_release);
  TEST_ASSERT_TRUE(ui::at(child)->pending_release);
  TEST_ASSERT_TRUE(ui::fill_rect(10, 10, 40, 40, 15, "du"));
  TEST_ASSERT_TRUE(ui::present());
  TEST_ASSERT_NULL(ui::at(father));
  TEST_ASSERT_NULL(ui::at(child));
  TEST_ASSERT_EQUAL_UINT8(15, glass().level_at(10, 10));
  TEST_ASSERT_EQUAL_UINT8(15, glass().level_at(49, 49));
}

// **A father that goes away owes one rectangle, not one per child.** Deleting a subtree must not fill the
// list of damage with pieces of the same hole: the control that paints owes the father's box and nothing
// else, whatever hangs inside it (docs/90).
//
// **And since 0.173.2 the hole is paper already when it is asked for**: a control that painted its ink into the page left it
// there, so the release fills the box with the paper of the page and says so —one region, of the father's box, and the
// children that are going away inside it are not asked to paint themselves—. The app still owes its own draw, and the same
// one region comes out of it (docs/30, docs/90).
static void test_a_father_that_goes_away_owes_one_rectangle_not_one_per_child() {
  fresh_view();
  int16_t father = -1;
  TEST_ASSERT_TRUE(ui::create(60, 60, -1, true, father));
  for (uint8_t i = 0; i < 3; ++i) {
    int16_t kid = -1;
    TEST_ASSERT_TRUE(ui::create(10, 10, father, true, kid));
    TEST_ASSERT_TRUE(ui::place(kid, static_cast<uint16_t>(i * 15), 0));
  }
  TEST_ASSERT_TRUE(ui::place(father, 10, 10));
  TEST_ASSERT_TRUE(ui::present());
  TEST_ASSERT_EQUAL_UINT8(0, ui::damage_count());

  TEST_ASSERT_TRUE(ui::release(father));
  // **One region and not four**: the painter owes the father's box with the paper of the page on it, and it owes a draw.
  TEST_ASSERT_TRUE(ui::needs_draw(0));
  TEST_ASSERT_EQUAL_UINT8(1, ui::damage_count());
  TEST_ASSERT_EQUAL_UINT16(10, ui::damage(0).x);
  TEST_ASSERT_EQUAL_UINT16(10, ui::damage(0).y);
  TEST_ASSERT_EQUAL_UINT16(60, ui::damage(0).w);
  TEST_ASSERT_EQUAL_UINT16(60, ui::damage(0).h);
  TEST_ASSERT_EQUAL_UINT8(15, glass().level_at(10, 10));
  // The painter paints its whole page, as an `on_draw` would, and gets cut at the box it owes: **two regions of the same
  // box and not one**, because the wash of the hole is `gl16` and the app's paint is a `du` —two qualities of one rectangle
  // do not merge, and a page that paints itself over a hole that is already paper pays one more pass of that rectangle—. The
  // union of the two is the father's box, which is what says the box was not lost.
  TEST_ASSERT_TRUE(ui::begin_draw(0));
  TEST_ASSERT_TRUE(ui::fill_rect(0, 0, 960, 540, 15, "du"));
  TEST_ASSERT_TRUE(ui::end_draw(0));
  TEST_ASSERT_GREATER_OR_EQUAL_UINT8(1, ui::damage_count());
  int32_t x0 = 32767, y0 = 32767, x1 = -1, y1 = -1;
  for (uint8_t i = 0; i < ui::damage_count(); ++i) {
    const ui::Damage& one = ui::damage(i);
    TEST_ASSERT_GREATER_OR_EQUAL_UINT16(10, one.x);
    TEST_ASSERT_GREATER_OR_EQUAL_UINT16(10, one.y);
    TEST_ASSERT_LESS_OR_EQUAL_UINT16(70, static_cast<uint16_t>(one.x + one.w));
    TEST_ASSERT_LESS_OR_EQUAL_UINT16(70, static_cast<uint16_t>(one.y + one.h));
    if (one.x < x0) x0 = one.x;
    if (one.y < y0) y0 = one.y;
    if (static_cast<int32_t>(one.x + one.w) > x1) x1 = one.x + one.w;
    if (static_cast<int32_t>(one.y + one.h) > y1) y1 = one.y + one.h;
  }
  TEST_ASSERT_EQUAL_INT32(10, x0);
  TEST_ASSERT_EQUAL_INT32(10, y0);
  TEST_ASSERT_EQUAL_INT32(70, x1);
  TEST_ASSERT_EQUAL_INT32(70, y1);
}


// **A page that paints itself keeps the hole for the app** (0.173.3, the owner: *«the app should repaint its damaged
// area, no?»*). The case above is the page the system cannot draw again: the release fills the box with the paper of the
// page, which is the best it can do. A view with an `on_draw` is the other way round —the system marks the box, `ui.present`
// calls that draw cut at it, and what the app paints is the page as it wants it—, so the wash is not painted at all: no
// region of `gl16`, no pixel of the page touched behind the app's back, and one region of the app's own quality for the box
// (docs/30, docs/90).
static void test_a_page_that_paints_itself_keeps_the_hole_for_the_app() {
  fresh_view();
  // **A control without a buffer paints into the page** —a card is one—, so its ink is the ink of the glass.
  int16_t card = -1;
  TEST_ASSERT_TRUE(ui::create(60, 60, -1, false, card));
  TEST_ASSERT_TRUE(ui::place(card, 10, 10));
  // **And the page has ink under it**, which is what the app painted with its own primitive: the hole cannot come back from
  // any buffer, because there is no copy of it anywhere.
  TEST_ASSERT_TRUE(ui::fill_rect(10, 10, 60, 60, 0, "du"));
  TEST_ASSERT_TRUE(ui::present());
  TEST_ASSERT_EQUAL_UINT8(0, glass().level_at(10, 10));

  // **The page is marked as one that paints itself**, which is what the bridge does when the app gives the view an
  // `on_draw` (0.173.3).
  TEST_ASSERT_TRUE(ui::mark_paints_itself(0, true));
  TEST_ASSERT_TRUE(ui::release(card));
  TEST_ASSERT_TRUE(ui::at(card)->pending_release);
  // **The box is owed and not washed**: the painter has to be drawn and the list of regions is empty, because the paper would
  // be a guess over a page the app is about to paint.
  TEST_ASSERT_TRUE(ui::needs_draw(0));
  TEST_ASSERT_EQUAL_UINT8(0, ui::damage_count());
  TEST_ASSERT_EQUAL_UINT8(0, glass().level_at(10, 10));
  TEST_ASSERT_EQUAL_UINT8(0, glass().level_at(69, 69));

  // **The draw of the app is what puts the page back**: it runs cut at the box it owes, paints the same square, and the box
  // is one region of one quality —the wash of the paper is not there to be a second one—.
  TEST_ASSERT_TRUE(ui::begin_draw(0));
  TEST_ASSERT_TRUE(ui::fill_rect(10, 10, 60, 60, 0, "du"));
  TEST_ASSERT_TRUE(ui::end_draw(0));
  TEST_ASSERT_EQUAL_UINT8(1, ui::damage_count());
  TEST_ASSERT_EQUAL_UINT16(10, ui::damage(0).x);
  TEST_ASSERT_EQUAL_UINT16(10, ui::damage(0).y);
  TEST_ASSERT_EQUAL_UINT16(60, ui::damage(0).w);
  TEST_ASSERT_EQUAL_UINT16(60, ui::damage(0).h);

  // **And the glass gets the page and not paper**, which is the whole point of the flag.
  TEST_ASSERT_TRUE(ui::present());
  TEST_ASSERT_NULL(ui::at(card));
  TEST_ASSERT_EQUAL_UINT8(0, glass().level_at(10, 10));
  TEST_ASSERT_EQUAL_UINT8(0, glass().level_at(69, 69));

  // **The same page without the flag is washed with paper**, and this is the fallback the case above pins: the difference
  // between the two is the one flag.
  fresh_view();
  int16_t other = -1;
  TEST_ASSERT_TRUE(ui::create(60, 60, -1, false, other));
  TEST_ASSERT_TRUE(ui::place(other, 10, 10));
  TEST_ASSERT_TRUE(ui::fill_rect(10, 10, 60, 60, 0, "du"));
  TEST_ASSERT_TRUE(ui::present());
  TEST_ASSERT_EQUAL_UINT8(0, glass().level_at(10, 10));
  TEST_ASSERT_TRUE(ui::mark_paints_itself(0, false));
  TEST_ASSERT_TRUE(ui::release(other));
  TEST_ASSERT_TRUE(ui::present());
  TEST_ASSERT_EQUAL_UINT8(15, glass().level_at(10, 10));
  TEST_ASSERT_EQUAL_UINT8(15, glass().level_at(69, 69));
}


// **The window shows the glass in the colours of the panel**, and the part of that which can be proved
// without a screen is the translation: four bits per pixel with the left one in the high nibble become
// one pixel each, black at 0 and white at 15 (docs/50, docs/85).
static void test_the_window_shows_the_glass_in_the_colours_of_the_panel() {
  // **The two ends are the ink and the paper of a real panel**, which is not black and white: the paper is
  // warm and the darkest level is a very dark grey (docs/85).
  TEST_ASSERT_EQUAL_HEX32(0x001A1B18u, emu::gui_level_colour(0));
  TEST_ASSERT_EQUAL_HEX32(0x00EFEADCu, emu::gui_level_colour(15));
  // A level of the middle is between the two, and it is warm too: the red is above the blue.
  const uint32_t middle = emu::gui_level_colour(8);
  const uint32_t middle_r = (middle >> 16) & 0xFF;
  const uint32_t middle_b = middle & 0xFF;
  TEST_ASSERT_TRUE(middle_r > middle_b);
  TEST_ASSERT_TRUE(middle_r > 0x1Au && middle_r < 0xEFu);

  // A byte is two pixels, the left one first: 0x3C is the level 3 and then the level 12.
  const uint8_t packed[2] = {0x3Cu, 0xFFu};
  uint32_t out[4] = {0, 0, 0, 0};
  emu::gui_expand(packed, 4, 1, out, 1);
  TEST_ASSERT_EQUAL_HEX32(emu::gui_level_colour(3), out[0]);
  TEST_ASSERT_EQUAL_HEX32(emu::gui_level_colour(12), out[1]);
  TEST_ASSERT_EQUAL_HEX32(emu::gui_level_colour(15), out[2]);
  TEST_ASSERT_EQUAL_HEX32(emu::gui_level_colour(15), out[3]);

  // A glass of an odd width ends on a nibble nobody wrote, and it is white like the panel's own memory.
  uint32_t odd[3] = {0, 0, 0};
  emu::gui_expand(packed, 3, 1, odd, 1);
  TEST_ASSERT_EQUAL_HEX32(emu::gui_level_colour(3), odd[0]);
  TEST_ASSERT_EQUAL_HEX32(emu::gui_level_colour(12), odd[1]);
  TEST_ASSERT_EQUAL_HEX32(emu::gui_level_colour(15), odd[2]);

  // **At half, every other pixel**: a page of four columns is two, and what is drawn is the left one of
  // each pair, which is what lets a page taller than the screen fit instead of being cut (docs/85).
  uint32_t half[2] = {0, 0};
  emu::gui_expand(packed, 4, 1, half, 2);
  TEST_ASSERT_EQUAL_HEX32(emu::gui_level_colour(3), half[0]);
  TEST_ASSERT_EQUAL_HEX32(emu::gui_level_colour(15), half[1]);
}


// **The glass moves ink and does not switch pixels** (docs/85): with the model on, a `du` keeps a part of
// the page before it, the trace adds up while nothing cleans, and a `gc16` takes the page back. `level_at`
// is what the paint asked for and `shown_at` is where the pigment ended up.
static void test_the_ink_of_a_du_keeps_a_trace_and_a_gc16_cleans_it(void) {
  fresh_view();
  TEST_ASSERT_TRUE(glass().set_ink(true));
  // A black square on a white page, painted with the quick quality.
  TEST_ASSERT_TRUE(ui::canvas_fill_rect(0, 10, 10, 40, 40, 0, "du"));
  TEST_ASSERT_TRUE(ui::present());
  // **A paint lands when the ink has arrived**: a `du` is 120 ms, and until then the glass is the page
  // before it and the dirt of the paint has not been added (docs/85).
  wait_ms(150);
  // The paint asked for black and the ink reached it; the dirt of that paint is on the glass now.
  TEST_ASSERT_EQUAL_UINT8(0, glass().level_at(20, 20));
  TEST_ASSERT_TRUE(glass().dirt_at(20, 20) > 0);

  // White over it, **with the same quick quality**: a part of the black is still there, which is exactly
  // what a person sees on a panel painted that way.
  TEST_ASSERT_TRUE(ui::canvas_fill_rect(0, 10, 10, 40, 40, 15, "du"));
  TEST_ASSERT_TRUE(ui::present());
  wait_ms(150);
  TEST_ASSERT_EQUAL_UINT8(15, glass().level_at(20, 20));
  const uint8_t trace = glass().shown_at(20, 20);
  TEST_ASSERT_TRUE_MESSAGE(trace < 15, "the du left no trace of the black it painted over");
  TEST_ASSERT_TRUE_MESSAGE(trace > 7, "the trace is too dark to be a du on a page");
  // And the ink of the page is not the ink of the paint: this is the whole point of the model.
  TEST_ASSERT_TRUE(glass().ink_errors() > 0);

  // **A paint that cleans takes it back**: white with `gc16` and the pixel is white again, without dirt.
  TEST_ASSERT_TRUE(ui::canvas_fill_rect(0, 10, 10, 40, 40, 15, "gc16"));
  TEST_ASSERT_TRUE(ui::present());
  // **A `gc16` blinks before the image arrives**: the glass is not the page it painted until the ink has
  // stopped, which is the whole of the 450 ms (docs/85).
  wait_ms(500);
  TEST_ASSERT_EQUAL_UINT8(15, glass().shown_at(20, 20));
  TEST_ASSERT_EQUAL_UINT8(0, glass().dirt_at(20, 20));
  // **A paint that cleans takes back the region it paints**: white with `gc16` and every pixel of it is
  // white again, without dirt. The speckle of a paint somewhere else on the glass is somebody else's
  // page and is not cleaned by this one (docs/85).
  TEST_ASSERT_TRUE(ui::canvas_fill_rect(0, 10, 10, 40, 40, 15, "gc16"));
  TEST_ASSERT_TRUE(ui::present());
  wait_ms(500);
  for (uint16_t y = 10; y < 50; ++y) {
    for (uint16_t x = 10; x < 50; ++x) {
      TEST_ASSERT_EQUAL_UINT8(15, glass().shown_at(x, y));
      TEST_ASSERT_EQUAL_UINT8(15, glass().level_at(x, y));
    }
  }
  TEST_ASSERT_EQUAL_UINT8(0, glass().dirt_at(20, 20));
  TEST_ASSERT_TRUE(glass().set_ink(false));
}

// **A `du` of the whole glass goes up as a wash** (0.151.2, docs/50): the two-level waveform of this panel is a
// *partial* one, and the controller of the Paper stops answering on the bus when the whole page is asked of it in it
// —`ffff` on every word from that moment and not one paint more, which is the frozen glass the reader and the splash
// both left on the board (measured 8/11, docs/92 §33). The kernel turns a `du` that big into a `gc16`, and the emulator
// can say it twice: in the quality the glass was told, and in the trace a `du` would have left behind.
static void test_a_du_of_the_whole_glass_is_painted_as_a_wash(void) {
  fresh_view();
  TEST_ASSERT_TRUE(glass().set_ink(true));
  // A black page, with the quality that cleans, so the glass and the sheet agree on what is there.
  TEST_ASSERT_TRUE(ui::fill_rect(0, 0, 960, 540, 0, "gc16"));
  TEST_ASSERT_TRUE(ui::present());
  wait_ms(500);
  TEST_ASSERT_EQUAL_UINT8(0, glass().shown_at(20, 20));

  // White over the whole glass, **with the quick quality**: seven eighths of the panel is not a partial paint.
  TEST_ASSERT_TRUE(ui::fill_rect(0, 0, 960, 540, 15, "du"));
  TEST_ASSERT_TRUE(ui::present());
  TEST_ASSERT_EQUAL_INT(static_cast<int>(hal::UpdateMode::kGc16), static_cast<int>(glass().last_mode()));
  wait_ms(500);
  // And it is the whole page that is clean: the level asked for, and no dirt of the black one under it.
  TEST_ASSERT_EQUAL_UINT8(15, glass().shown_at(20, 20));
  TEST_ASSERT_EQUAL_UINT8(0, glass().dirt_at(20, 20));

  // **A small one is still a `du`** (docs/50): the clock of the bar and the strip of a page pay the 120 ms of the
  // quick waveform and not the 450 of the wash.
  TEST_ASSERT_TRUE(ui::fill_rect(10, 10, 40, 40, 0, "du"));
  TEST_ASSERT_TRUE(ui::present());
  TEST_ASSERT_EQUAL_INT(static_cast<int>(hal::UpdateMode::kDu), static_cast<int>(glass().last_mode()));
  TEST_ASSERT_TRUE(glass().set_ink(false));
}

// **The quality is given by the ink, and the whole view is the only exception** (0.189.2, the owner: *«it is a fucking list of black and
// white text, the list will not decide at which quality to paint itself, the elements of the list will do it one by one»*). The rule of
// 0.179.64 —a page always at `gl16`— was a measure of the panel and not a policy of the page: what the panel did not
// accept was a pass of two levels **of the whole view** (`blit 0,48 540x912` and `LUTAFSR` unread in
// 3006 ms). Here both faces are seen: the box of a text control goes up with `a2` —290 ms, a blink— and the whole
// view of the same text goes up with `gl16` (docs/50).
static void test_the_ink_of_a_box_brings_two_levels_and_the_whole_view_does_not(void) {
  fresh_view();
  // **Half a page of letters**: level 0 and level 15 and nothing between them, which is what a list of text is.
  TEST_ASSERT_TRUE(ui::fill_rect(0, 10, 400, 400, 0, nullptr));
  TEST_ASSERT_TRUE(ui::present());
  TEST_ASSERT_EQUAL_INT(static_cast<int>(hal::UpdateMode::kA2), static_cast<int>(glass().last_mode()));
  TEST_ASSERT_TRUE(glass().set_ink(false));
  // **I la vista sencera, el mateix text**: the pass the panel did not take, and the one the guard keeps out.
  TEST_ASSERT_TRUE(ui::clear(0, nullptr));
  TEST_ASSERT_TRUE(ui::present());
  TEST_ASSERT_EQUAL_INT(static_cast<int>(hal::UpdateMode::kGl16), static_cast<int>(glass().last_mode()));
  TEST_ASSERT_TRUE(glass().set_ink(false));
}

// **A present the system makes cannot overrule the ink an app named** (0.179.41): the ring that moves, the control that
// let go and the value that was stepped are painted by `present_each` with a quality this layer chooses, because that ink
// is not the app's. A region the app painted with a quality of its own says what its ink is, and writing the choice over
// every region made the first touch of the editor's page paint its whole document box —most of the page— at `gl16`:
// four hundred and fifty milliseconds and a blink where the app had asked for the hundred and twenty of a `du`. The owner
// saw it on the board with these three lines of the log and asked *«Why does the editor do so many refreshes and at that
// quality???»* (docs/30, docs/50).
static void test_a_present_of_the_system_keeps_the_quality_the_app_named(void) {
  fresh_view();
  // A box that is most of the page —seven hundred of the nine hundred and sixty wide— with the quick quality by name.
  TEST_ASSERT_TRUE(ui::fill_rect(0, 10, 700, 400, 0, "du"));
  TEST_ASSERT_TRUE(ui::present_each(hal::UpdateMode::kGl16));
  TEST_ASSERT_EQUAL_INT(static_cast<int>(hal::UpdateMode::kDu), static_cast<int>(glass().last_mode()));
  // **And a box that named nothing is still the system's to paint**: a control that only invalidated itself has no wish,
  // and the pass of the present is the one its ink gets.
  TEST_ASSERT_TRUE(ui::fill_rect(0, 10, 700, 400, 0, nullptr));
  TEST_ASSERT_TRUE(ui::present_each(hal::UpdateMode::kGl16));
  TEST_ASSERT_EQUAL_INT(static_cast<int>(hal::UpdateMode::kGl16), static_cast<int>(glass().last_mode()));
  TEST_ASSERT_TRUE(glass().set_ink(false));
}

// **The level a band of the glass shows**, averaged over twenty pixels: one pixel can be a miss of the
// speckle, and what the test below is about is the shape of the trace and not the grain of it (docs/85).
static uint8_t band_of_the_glass(uint16_t y) {
  uint32_t sum = 0;
  uint16_t count = 0;
  for (uint16_t x = 30; x < 50; ++x) {
    sum += glass().shown_at(x, y);
    ++count;
  }
  return static_cast<uint8_t>((sum + count / 2) / count);
}

// **A rich page leaves a rich trace, and a flat one leaves almost nothing** (docs/85): a quick paint
// cannot take what it finds, so what is left of a ladder of sixteen levels is that ladder at lower
// contrast —its dark end still dark, its light end still light— and what is left of a page that was all
// one colour is a page that is all one grey. That difference is exactly what a person sees as ghosting,
// and it is the reason this model exists.
static void test_the_trace_of_a_rich_page_is_richer_than_a_flat_one(void) {
  fresh_view();
  TEST_ASSERT_TRUE(glass().set_ink(true));

  // A ladder of sixteen levels, a band each, painted with the quality that cleans.
  for (uint8_t level = 0; level < 16; ++level) {
    TEST_ASSERT_TRUE(ui::canvas_fill_rect(0, 20, static_cast<uint16_t>(10 + level * 8), 80, 8, level,
                                          "gc16"));
  }
  TEST_ASSERT_TRUE(ui::present());
  wait_ms(500);

  // White over it with the quick quality: what comes out is the ladder at lower contrast.
  TEST_ASSERT_TRUE(ui::canvas_fill_rect(0, 20, 10, 80, 128, 15, "du"));
  TEST_ASSERT_TRUE(ui::present());
  wait_ms(150);
  uint8_t rich_low = 15;
  uint8_t rich_high = 0;
  for (uint8_t level = 0; level < 16; ++level) {
    const uint8_t shown = band_of_the_glass(static_cast<uint16_t>(10 + level * 8 + 3));
    if (shown < rich_low) rich_low = shown;
    if (shown > rich_high) rich_high = shown;
  }
  const uint8_t rich_spread = static_cast<uint8_t>(rich_high - rich_low);

  // The same white with the same quick quality over a page that was all black: the result is one grey
  // with no shape in it, which is what a person sees when a page of text is repainted.
  TEST_ASSERT_TRUE(ui::canvas_fill_rect(0, 20, 10, 80, 128, 0, "gc16"));
  TEST_ASSERT_TRUE(ui::present());
  wait_ms(500);
  TEST_ASSERT_TRUE(ui::canvas_fill_rect(0, 20, 10, 80, 128, 15, "du"));
  TEST_ASSERT_TRUE(ui::present());
  wait_ms(150);
  uint8_t flat_low = 15;
  uint8_t flat_high = 0;
  for (uint8_t level = 0; level < 16; ++level) {
    const uint8_t shown = band_of_the_glass(static_cast<uint16_t>(10 + level * 8 + 3));
    if (shown < flat_low) flat_low = shown;
    if (shown > flat_high) flat_high = shown;
  }
  const uint8_t flat_spread = static_cast<uint8_t>(flat_high - flat_low);

  // **Two levels of travel**: the `du` keeps two sixteenths of what it finds since the review of 30/12, and across
  // sixteen bands that is two levels from the dark end to the light one (docs/85).
  TEST_ASSERT_TRUE_MESSAGE(rich_spread >= 2, "a page of sixteen levels left no shape in its trace");
  TEST_ASSERT_TRUE_MESSAGE(flat_spread <= 1, "a flat page left a shape in its trace");
  TEST_ASSERT_TRUE(glass().set_ink(false));
}

// **A paint takes as long as the quality takes**: a `du` is about a tenth of a second and a `gc16` about
// half of one, and `ui.idle()` is the question that says when the ink has stopped moving — which is what
// makes a measurement taken on the emulator mean something (docs/30, docs/85).
static void test_a_paint_takes_the_time_of_its_quality(void) {
  fresh_view();
  TEST_ASSERT_TRUE(glass().set_ink(true));
  TEST_ASSERT_TRUE(ui::canvas_fill_rect(0, 10, 10, 10, 10, 0, "du"));
  TEST_ASSERT_TRUE(ui::present());
  // Just asked: the ink has not moved yet.
  TEST_ASSERT_FALSE(ui::idle());
  wait_ms(200);
  TEST_ASSERT_TRUE_MESSAGE(ui::idle(), "a du of a few pixels is not two hundred milliseconds");

  TEST_ASSERT_TRUE(ui::canvas_fill_rect(0, 10, 10, 10, 10, 0, "gc16"));
  TEST_ASSERT_TRUE(ui::present());
  wait_ms(200);
  // **Half a second is still painting a `gc16`**, and this is the number the datasheet gives for it.
  TEST_ASSERT_FALSE_MESSAGE(ui::idle(), "a gc16 is not over in two hundred milliseconds");
  wait_ms(400);
  TEST_ASSERT_TRUE(ui::idle());
  TEST_ASSERT_TRUE(glass().set_ink(false));
}

// **The waits are one switch**: with them off —`--no-delay`, and every suite except this one— the model
// is the same and the clock is never asked, so a `du` still leaves its trace and `ui.idle()` is true the
// moment the paint is asked for. It is what makes a test that is not about time run in milliseconds
// (docs/85).
static void test_with_the_waits_off_a_paint_is_instant_and_still_leaves_ink() {
  fresh_view();
  TEST_ASSERT_TRUE(glass().set_ink(true));
  emu::Options opts = emu::options();
  opts.delays = false;
  emu::set_options(opts);
  // **Black on paper, which is a pass that moves the pixel** (0.200.60): a paint that writes the level the pixel
  // already has moves no pigment and leaves no dirt —a `du` of white over a white page is nothing—, so what is
  // painted here is what the model has to dirty (docs/85).
  TEST_ASSERT_TRUE(ui::canvas_fill_rect(0, 10, 10, 40, 40, 0, "du"));
  TEST_ASSERT_TRUE(ui::present());
  // Nothing of the clock: no bus, no ink, and the glass is over at once.
  TEST_ASSERT_TRUE_MESSAGE(ui::idle(), "a paint with the waits off is not over at once");
  // **And the ink is still the ink**: the dirt of the paint is on the pixel, which is the model and not
  // the clock.
  TEST_ASSERT_TRUE(glass().dirt_at(20, 20) > 0);
  TEST_ASSERT_TRUE(glass().set_ink(false));
  opts = emu::options();
  opts.delays = true;
  emu::set_options(opts);
}

// **The bus is part of the paint, and not a detail of the emulator**: the page of `run panel` is the whole
// view with `du` (540 x 932) and the ladder of sixteen levels with `gc16` (528 x 120). On 1/11 the model
// squared it with the board's **1 985 ms** by inferring a row of 1 100 µs; on 15/11 the driver counted the
// transactions themselves and a row is **a hundred microseconds**, ten times less (docs/95, E-11), so the page
// is **902 ms** —the ink of the two paints and the wire— and the table of rows is the one the board measured.
// If it moves, a constant in `emu_ink.cpp` moved and the documents have to move with it (docs/85).
static void test_a_page_costs_what_the_board_says_a_page_costs(void) {
  const uint32_t du_ms = emu::ink_mode(hal::UpdateMode::kDu).ms;
  const uint32_t gc16_ms = emu::ink_mode(hal::UpdateMode::kGc16).ms;
  const uint32_t bus = emu::ink_transfer_us(540, 932, hal::FlushStyle::kRows) + emu::ink_transfer_us(528, 120, hal::FlushStyle::kRows);
  const uint32_t page = bus + (du_ms + gc16_ms) * 1000u;
  TEST_ASSERT_UINT32_WITHIN_MESSAGE(20000, 902000, page, "the page of run panel is not the page the emulator painted");
  // **And the row is the one the driver counted** (0.189.69, docs/95 E-11): the same page of five hundred and forty rows
  // spent **282 ms** on the wire, and a transaction of a row is a hundred microseconds and not a millisecond.
  TEST_ASSERT_UINT32_WITHIN_MESSAGE(15000, 282000, emu::ink_transfer_us(540, 932, hal::FlushStyle::kRows),
                                    "a row does not cost what the driver counted");
  // A region of nothing costs nothing, and **a full page of the glass is the same page the driver counted** (0.189.69):
  // five hundred and forty rows of four hundred and eighty bytes, 261 ms of wire and rows against the 282 ms the board
  // spent — the eight per cent of difference is the gathering and the edge of the driver, which this arithmetic does not model.
  TEST_ASSERT_EQUAL_UINT32(0, emu::ink_transfer_us(0, 540, hal::FlushStyle::kRows));
  TEST_ASSERT_EQUAL_UINT32(0, emu::ink_transfer_us(540, 0, hal::FlushStyle::kRows));
  TEST_ASSERT_UINT32_WITHIN(30000, 282000, emu::ink_transfer_us(960, 540, hal::FlushStyle::kRows));
  // Twice the rows is twice the price.
  TEST_ASSERT_EQUAL_UINT32(2 * emu::ink_transfer_us(960, 270, hal::FlushStyle::kRows), emu::ink_transfer_us(960, 540, hal::FlushStyle::kRows));
}

// **An `a2` blinks**: the page goes white, then black, and only then the image, and what an app waits for
// with `ui.idle()` is all three. The two blinks are frames with no paint behind them, which is why the
// surface counts them and the window redraws on the count (docs/85).
static void test_an_a2_flashes_the_page_before_the_image_arrives(void) {
  fresh_view();
  TEST_ASSERT_TRUE(glass().set_ink(true));
  const uint32_t steps_before = glass().ink_steps();
  TEST_ASSERT_TRUE(ui::canvas_fill_rect(0, 10, 10, 40, 40, 5, "a2"));
  TEST_ASSERT_TRUE(ui::present());
  // The paint asked for the grey and the glass is white: the blink has begun and the ink has not moved.
  TEST_ASSERT_EQUAL_UINT8(5, glass().level_at(20, 20));
  TEST_ASSERT_EQUAL_UINT8(15, glass().shown_at(20, 20));
  TEST_ASSERT_FALSE(ui::idle());
  TEST_ASSERT_TRUE(glass().ink_steps() > steps_before);

  // A third of the wait in, the page is black.
  wait_ms(120);
  TEST_ASSERT_FALSE(ui::idle());
  TEST_ASSERT_EQUAL_UINT8_MESSAGE(0, glass().shown_at(20, 20), "an a2 does not blink black");

  // And the last third is the image arriving, with the ink of its quality over what was there.
  wait_ms(240);
  TEST_ASSERT_TRUE(ui::idle());
  TEST_ASSERT_UINT8_WITHIN(2, 5, glass().shown_at(20, 20));
  TEST_ASSERT_TRUE(glass().set_ink(false));
}

// **A `gc16` blinks before the image arrives**: the region goes black, white, black and white again over the
// first two thirds of its 450 ms, and the last third is the image landing in pieces. It is what a person sees
// on a panel that cleans, and the reason the window redraws every phase and not only at the end (docs/85).
static void test_a_gc16_blinks_before_the_image_arrives() {
  fresh_view();
  TEST_ASSERT_TRUE(glass().set_ink(true));
  const uint32_t steps_before = glass().ink_steps();
  TEST_ASSERT_TRUE(ui::canvas_fill_rect(0, 10, 10, 40, 40, 5, "gc16"));
  TEST_ASSERT_TRUE(ui::present());
  // The first blink is black and it is on the glass the moment the paint is asked for.
  TEST_ASSERT_EQUAL_UINT8(0, glass().shown_at(20, 20));
  TEST_ASSERT_FALSE(ui::idle());
  // A blink is a frame with no paint behind it.
  TEST_ASSERT_TRUE(glass().ink_steps() > steps_before);
  // A quarter of a second in, the region is white: the blink goes both ways and not once.
  wait_ms(100);
  TEST_ASSERT_EQUAL_UINT8_MESSAGE(15, glass().shown_at(20, 20), "a gc16 blinked only one way");
  wait_ms(80);
  TEST_ASSERT_EQUAL_UINT8_MESSAGE(0, glass().shown_at(20, 20), "the second black of a gc16 is not there");
  // And the last third is the image: when the ink stops the pixel is the grey the paint asked for.
  wait_ms(300);
  TEST_ASSERT_TRUE(ui::idle());
  TEST_ASSERT_UINT8_WITHIN(2, 5, glass().shown_at(20, 20));
  TEST_ASSERT_TRUE(glass().set_ink(false));
}

// **The panel keeps blinking while the driver waits** (docs/85). A paint holds its caller for the wire of
// the next one and for the ink, and that is where the blinks of a `gc16` were lost: the window was redrawn
// once per turn, a turn is one paint, and a person saw the page before and the page after with nothing in
// between (found on the window, 4/11). The emulator that has a window installs a pump —`pump_gui`— and the
// glass calls it from inside its own waits, so this is the same question a window asks: does the ink move
// while nobody's code is running?
static uint32_t g_pumps = 0;
static uint32_t g_blinks_the_pump_saw = 0;

static void pump_like_a_window(void*) {
  ++g_pumps;
  const uint32_t before = emu::memory_surface()->ink_steps();
  emu::memory_surface()->step_ink();
  if (emu::memory_surface()->ink_steps() != before) ++g_blinks_the_pump_saw;
}

static void test_the_glass_is_walked_while_the_paint_waits(void) {
  fresh_view();
  TEST_ASSERT_TRUE(glass().set_ink(true));
  g_pumps = 0;
  g_blinks_the_pump_saw = 0;
  glass().set_wait_pump(&pump_like_a_window, nullptr);

  // The page that starts the flash, and then **a second paint**, which is the one that waits for the ink
  // of the first: four hundred and fifty milliseconds in which none of the app's code runs.
  TEST_ASSERT_TRUE(ui::canvas_fill_rect(0, 10, 10, 200, 200, 0, "gc16"));
  TEST_ASSERT_TRUE(ui::present());
  TEST_ASSERT_TRUE(ui::canvas_fill_rect(0, 10, 10, 200, 200, 15, "gc16"));
  TEST_ASSERT_TRUE(ui::present());

  TEST_ASSERT_TRUE_MESSAGE(g_pumps > 0, "a paint waited without asking the window once");
  // **The blinks were frames and not a sleep**: three of them at least happened while the caller was
  // inside the wait, which is what the window draws and what the board shows.
  TEST_ASSERT_TRUE_MESSAGE(g_blinks_the_pump_saw >= 3,
                           "the blinks of a gc16 were lost inside the wait of the next paint");
  glass().set_wait_pump(nullptr, nullptr);
  TEST_ASSERT_TRUE(glass().set_ink(false));
}

// **Only the board that has a glass announces one**, and the same for the finger: the hardware is the
// model's (`Model::glass`, `Model::touch`) and an option cannot give a screen to a board that has none —
// an emulator that did is a board nobody can buy. It is the rule the binary obeys to turn both on by itself
// on a Paper, and the reason `run draw` works there without a flag (docs/50, docs/85).
static void test_only_the_board_that_has_a_glass_announces_one() {
  // The model is the one list of the hardware, and nothing else needs to be asked.
  TEST_ASSERT_TRUE_MESSAGE(emu::model_of("m5stack-paper").glass, "the Paper has no glass");
  TEST_ASSERT_TRUE_MESSAGE(emu::model_of("m5stack-paper").touch, "the Paper has no touch panel");
  TEST_ASSERT_FALSE_MESSAGE(emu::model_of("m5stack-atom").glass, "an ATOM has a glass");
  TEST_ASSERT_FALSE_MESSAGE(emu::model_of("m5stack-atom").touch, "an ATOM has a touch panel");
  TEST_ASSERT_FALSE_MESSAGE(emu::model_of("m5stack-atom-matrix").glass, "a Matrix has a glass");

  // **The options are not enough**: with the glass and the finger asked for, a Paper announces both and
  // an ATOM announces neither (docs/50).
  const emu::Options before = emu::options();
  emu::Options opts = before;
  opts.display = true;
  opts.touch = true;
  opts.board = "m5stack-paper";
  emu::set_options(opts);
  TEST_ASSERT_TRUE(hal::platform().caps().has(hal::kCapDisplay));
  TEST_ASSERT_TRUE(hal::platform().caps().has(hal::kCapTouch));

  opts.board = "m5stack-atom";
  emu::set_options(opts);
  TEST_ASSERT_FALSE(hal::platform().caps().has(hal::kCapDisplay));
  TEST_ASSERT_FALSE(hal::platform().caps().has(hal::kCapTouch));
  emu::set_options(before);
}

// **The T-Koala is one light, no key, a card slot and the mapped PSRAM**: the emulator asks its model list
// for the board by the name the firmware answers, and the board has no screen to fake (docs/50, docs/85).
static void test_the_t_koala_model_is_one_light_a_slot_and_four_megabytes_of_psram() {
  const emu::Model koala = emu::model_of("ttgo-t-koala");
  TEST_ASSERT_EQUAL_STRING("ttgo-t-koala", koala.name);
  TEST_ASSERT_EQUAL_UINT32(1, koala.lights);
  TEST_ASSERT_EQUAL_UINT32(0, koala.keys);
  TEST_ASSERT_FALSE_MESSAGE(koala.glass, "the T-Koala has a glass");
  TEST_ASSERT_FALSE_MESSAGE(koala.touch, "the T-Koala has a touch panel");
  TEST_ASSERT_FALSE_MESSAGE(koala.imu, "the T-Koala has an inertial sensor");
  TEST_ASSERT_FALSE_MESSAGE(koala.gauge, "the T-Koala has a battery gauge");
  TEST_ASSERT_TRUE_MESSAGE(koala.slot, "the T-Koala has no card slot");
  TEST_ASSERT_EQUAL_UINT32(8192, koala.psram_chip_kb);
  TEST_ASSERT_EQUAL_UINT32(4096, koala.psram_kb);
  TEST_ASSERT_EQUAL_UINT32(4096, koala.app_limit_kb);
  TEST_ASSERT_EQUAL_UINT32(0x160000, koala.disk_bytes);
}

// **A pixel of the window is a block of the page**, and the finger of the mouse lands in the middle of it:
// the window draws one pixel for every `scale` of the glass, and the way back is what makes a click a tap
// on the pixel a person is pointing at. A point outside the page is pinned to its edge instead of being a
// finger on no glass (docs/85).
static void test_a_pixel_of_the_window_lands_in_the_middle_of_its_block() {
  uint16_t x = 0;
  uint16_t y = 0;
  // The page as it is: the window pixel is the page pixel.
  emu::gui_page_point(10, 20, 1, 540, 960, x, y);
  TEST_ASSERT_EQUAL_UINT16(10, x);
  TEST_ASSERT_EQUAL_UINT16(20, y);
  // At half, one window pixel stands for four page pixels and the finger is on the middle one.
  emu::gui_page_point(10, 20, 2, 540, 960, x, y);
  TEST_ASSERT_EQUAL_UINT16(21, x);
  TEST_ASSERT_EQUAL_UINT16(41, y);
  // The two corners of the window are the two corners of the page, without one pixel left over.
  emu::gui_page_point(0, 0, 2, 540, 960, x, y);
  TEST_ASSERT_EQUAL_UINT16(1, x);
  TEST_ASSERT_EQUAL_UINT16(1, y);
  emu::gui_page_point(269, 479, 2, 540, 960, x, y);
  TEST_ASSERT_EQUAL_UINT16(539, x);
  TEST_ASSERT_EQUAL_UINT16(959, y);
  // And a pointer that is not on the page is the edge of it, not a finger off the glass.
  emu::gui_page_point(9999, -5, 2, 540, 960, x, y);
  TEST_ASSERT_EQUAL_UINT16(539, x);
  TEST_ASSERT_EQUAL_UINT16(0, y);
}

// **A page that is not the chip's frame** (0.190.283): the GT911 of the model counts in 540x960 and a turned glass draws in
// another rectangle, so the point of the mouse has to walk back the quarter turn the kernel applies to a finger. At the turn
// the chip's page is the page itself (`kChipPageDegrees`), the point does not move at all; at the glass's own frame the two
// corners of the page are the two corners of the chip, which is the whole of the mapping in one line (docs/50, docs/85).
static void test_a_page_that_is_not_the_frame_of_the_chip() {
  uint16_t x = 0;
  uint16_t y = 0;
  // The chip of the model is glued to the page at 270: there the turn is nothing and every other turn comes out of it.
  TEST_ASSERT_EQUAL_UINT16(0, emu::gui_page_turn(270));
  TEST_ASSERT_EQUAL_UINT16(270, emu::gui_page_turn(0));
  TEST_ASSERT_EQUAL_UINT16(180, emu::gui_page_turn(90));
  TEST_ASSERT_EQUAL_UINT16(90, emu::gui_page_turn(180));
  // The page of the model, which is the frame of the chip: the finger is the pixel.
  emu::gui_chip_point(10, 20, 540, 960, emu::gui_page_turn(270), x, y);
  TEST_ASSERT_EQUAL_UINT16(10, x);
  TEST_ASSERT_EQUAL_UINT16(20, y);
  // The page at the glass's own frame: 960x540, and the two corners of the page are the two of the chip.
  emu::gui_chip_point(0, 539, 960, 540, emu::gui_page_turn(0), x, y);
  TEST_ASSERT_EQUAL_UINT16(0, x);
  TEST_ASSERT_EQUAL_UINT16(0, y);
  emu::gui_chip_point(959, 0, 960, 540, emu::gui_page_turn(0), x, y);
  TEST_ASSERT_EQUAL_UINT16(539, x);
  TEST_ASSERT_EQUAL_UINT16(959, y);
}

// **The size of the page in the window is decided once** (docs/85): without asking, the window takes the
// smallest scale that fits the screen with the strip of the keys, and a run that asks for one gets it even
// when the screen would hold the page whole — which is how the page is watched at half on a big display.
// The page of the model is 540x960 and none of this changes it.
static void test_the_window_is_the_page_at_the_scale_that_fits_or_the_one_asked_for() {
  // A screen of 1920x1080 holds the page whole, with the Paper's column of three keys on the right.
  TEST_ASSERT_EQUAL_UINT8(1, emu::gui_fit_scale(540, 960, 3, emu::KeySide::kRight, 1920, 1080, 0));
  // One of 900 rows does not: 960 does not fit and 480 does, so the page is at half.
  TEST_ASSERT_EQUAL_UINT8(2, emu::gui_fit_scale(540, 960, 3, emu::KeySide::kRight, 1280, 900, 0));
  // Shorter than half the page, the window takes a quarter of it, and never goes past four.
  TEST_ASSERT_EQUAL_UINT8(4, emu::gui_fit_scale(540, 960, 3, emu::KeySide::kRight, 800, 300, 0));
  // **Asked for, the scale wins**: half on a screen that could show the page whole, and whole on one that
  // could not.
  TEST_ASSERT_EQUAL_UINT8(2, emu::gui_fit_scale(540, 960, 3, emu::KeySide::kRight, 1920, 1080, 2));
  TEST_ASSERT_EQUAL_UINT8(1, emu::gui_fit_scale(540, 960, 3, emu::KeySide::kRight, 800, 300, 1));
  // An ATOM has no page: its window is the row of its one key, and that has no scale to choose.
  TEST_ASSERT_EQUAL_UINT8(1, emu::gui_fit_scale(0, 0, 1, emu::KeySide::kBottom, 1280, 900, 0));
}

// **A label ends with three dots and not with a letter cut in half** (docs/30, docs/90): the system face is
// five pixels wide with one between glyphs, so "Hello, world" is 71 pixels; a narrower label keeps the
// longest prefix whose three dots still fit. When even the dots do not fit they are what is drawn, and the
// frame cuts them.
static void test_a_label_cuts_its_text_with_three_dots() {
  char shown[32];
  TEST_ASSERT_EQUAL_UINT16(71, ui::label_text(-1, "Hello, world", 100, 1, shown, sizeof(shown)));
  TEST_ASSERT_EQUAL_STRING("Hello, world", shown);
  TEST_ASSERT_EQUAL_UINT16(59, ui::label_text(-1, "Hello, world", 60, 1, shown, sizeof(shown)));
  TEST_ASSERT_EQUAL_STRING("Hello, ...", shown);
  TEST_ASSERT_EQUAL_UINT16(35, ui::label_text(-1, "Hello, world", 40, 1, shown, sizeof(shown)));
  TEST_ASSERT_EQUAL_STRING("Hel...", shown);
  TEST_ASSERT_EQUAL_UINT16(29, ui::label_text(-1, "Hello, world", 30, 1, shown, sizeof(shown)));
  TEST_ASSERT_EQUAL_STRING("He...", shown);
  TEST_ASSERT_EQUAL_UINT16(17, ui::label_text(-1, "Hello, world", 20, 1, shown, sizeof(shown)));
  TEST_ASSERT_EQUAL_STRING("...", shown);
  TEST_ASSERT_EQUAL_UINT16(17, ui::label_text(-1, "Hello, world", 10, 1, shown, sizeof(shown)));
  TEST_ASSERT_EQUAL_STRING("...", shown);
  // A label with no text is a white box and no line.
  TEST_ASSERT_EQUAL_UINT16(0, ui::label_text(-1, "", 100, 1, shown, sizeof(shown)));
  TEST_ASSERT_EQUAL_STRING("", shown);

  // **And a text that fits the box but not the block of the painter also ends in three dots** (0.189.164): the block a label
  // draws from is 256 B (it was 1 024 until the lock of the screen needed the bytes), and a text of three hundred characters
  // in a box of two thousand pixels used to be copied up to its last byte and shown as a sentence that ended in nothing. El
  // that is looked at is the signal: the line ends in the three dots, and what is in front is a prefix of the text (docs/30, docs/75).
  char wide[512];
  for (size_t i = 0; i < 300; ++i) wide[i] = 'a';
  wide[300] = '\0';
  char cut[256];
  const uint16_t shown_w = ui::label_text(-1, wide, 2000, 1, cut, sizeof(cut));
  TEST_ASSERT_TRUE_MESSAGE(shown_w > 0 && shown_w <= 2000, "the long line was not drawn at all");
  const size_t cut_len = strlen(cut);
  TEST_ASSERT_EQUAL_STRING("...", cut + cut_len - 3);
  TEST_ASSERT_TRUE_MESSAGE(cut_len < 256, "the block was written past its end");
  for (size_t i = 0; i + 3 < cut_len; ++i) TEST_ASSERT_EQUAL_CHAR('a', cut[i]);
}

// **The line sits where the two alignments say** (docs/30, docs/90): the label is a frame of 40 by 20, the
// H is five by seven, and the three positions are the left/top corner, the centre and the right/bottom one.
// What is outside the text is the background of the label, not the page.
static void test_a_label_places_its_line_by_alignment() {
  fresh_view();
  int16_t slot = -1;
  TEST_ASSERT_TRUE(ui::create(40, 20, 0, false, slot));
  TEST_ASSERT_TRUE(ui::place(slot, 10, 10));
  TEST_ASSERT_TRUE(ui::label_draw(slot, "H", 0, 15, 0, 0, 1));  // left, top
  TEST_ASSERT_EQUAL_UINT8(0, view_level(10, 10));
  TEST_ASSERT_EQUAL_UINT8(0, view_level(14, 10));  // the other leg of the H
  TEST_ASSERT_EQUAL_UINT8(15, view_level(15, 10));
  TEST_ASSERT_TRUE(ui::label_draw(slot, "H", 0, 15, 1, 1, 1));  // centre, middle
  TEST_ASSERT_EQUAL_UINT8(0, view_level(27, 16));
  TEST_ASSERT_EQUAL_UINT8(15, view_level(26, 16));
  TEST_ASSERT_TRUE(ui::label_draw(slot, "H", 0, 15, 2, 2, 1));  // right, bottom
  TEST_ASSERT_EQUAL_UINT8(0, view_level(45, 23));
  TEST_ASSERT_EQUAL_UINT8(15, view_level(44, 23));
  // The label's frame is 10,10 to 49,29: one pixel outside it is still the page, which the label has not
  // touched.
  TEST_ASSERT_EQUAL_UINT8(15, view_level(9, 9));
  TEST_ASSERT_EQUAL_UINT8(15, view_level(50, 30));
  ui::release(slot);
}

// **A button is a rounded frame with a border and a body**, and while it is held the bevel swaps: the child
// does not move and the frame does not grow. The fill and the border are two levels of the same canvas, and a
// level outside the sixteen is refused (docs/30, docs/90).
// **The drawing of a button is PaperOS's** (0.97.0): a box in the colour of the shadow, the face on top of it, and the
// four pixels of box left at the bottom are the shadow. Held, the face goes down those four pixels and the shadow goes
// away, which is a button pushed into the page (docs/92).
static void test_a_button_sits_on_its_shadow_and_sinks_when_it_is_pressed() {
  fresh_view();
  int16_t slot = -1;
  TEST_ASSERT_TRUE(ui::create(40, 20, 0, false, slot));
  TEST_ASSERT_TRUE(ui::place(slot, 10, 10));
  TEST_ASSERT_TRUE(ui::button_draw(slot, 15, 0, false));
  // Six pixels of corner on a button twenty tall: the corner of the box is the page, the middle of the top edge is the
  // ink of the frame, and the body is paper inside it.
  TEST_ASSERT_EQUAL_UINT8(15, view_level(10, 10));
  TEST_ASSERT_EQUAL_UINT8(0, view_level(16, 10));
  TEST_ASSERT_EQUAL_UINT8(0, view_level(29, 10));
  TEST_ASSERT_EQUAL_UINT8(0, view_level(10, 20));
  TEST_ASSERT_EQUAL_UINT8(15, view_level(15, 20));
  // **The shadow is four pixels of the box under the face**: the face is sixteen tall and its frame is one pixel.
  TEST_ASSERT_EQUAL_UINT8(15, view_level(29, 24));
  TEST_ASSERT_EQUAL_UINT8(0, view_level(29, 25));  // the frame of the face
  TEST_ASSERT_EQUAL_UINT8(0, view_level(29, 26));  // the shadow
  TEST_ASSERT_EQUAL_UINT8(0, view_level(29, 29));  // to the bottom edge of the box
  TEST_ASSERT_EQUAL_UINT8(15, view_level(9, 9));   // and nothing outside the box
  // **Held, the face is ink and it has gone down four pixels**: paper on top, ink to the bottom edge.
  TEST_ASSERT_TRUE(ui::button_draw(slot, 15, 0, true));
  TEST_ASSERT_EQUAL_UINT8(15, view_level(29, 11));
  TEST_ASSERT_EQUAL_UINT8(15, view_level(29, 13));
  TEST_ASSERT_EQUAL_UINT8(0, view_level(29, 14));
  TEST_ASSERT_EQUAL_UINT8(0, view_level(29, 29));
  TEST_ASSERT_FALSE(ui::button_draw(slot, 16, 0, false));
  ui::release(slot);
}

// **The frame of a button is opaque**: when the button paints it again, the child it covers has to paint
// again too. The button has no buffer to compose under the child, so it asks the child for a draw
// (docs/30, docs/90).
static void test_a_button_that_redraws_asks_its_child_to_draw_again() {
  fresh_view();
  int16_t button = -1;
  int16_t child = -1;
  TEST_ASSERT_TRUE(ui::create(40, 20, 0, false, button));
  TEST_ASSERT_TRUE(ui::create(10, 10, button, false, child));
  TEST_ASSERT_TRUE(ui::mark_drawn(child));
  TEST_ASSERT_FALSE(ui::needs_draw(child));
  TEST_ASSERT_TRUE(ui::button_draw(button, 15, 0, false));
  TEST_ASSERT_TRUE(ui::needs_draw(child));
  ui::release(button);
}

// **A label inside a button is a child, and the button's frame is its border too**: the label may be
// larger than the button, but what it paints stops at the frame the button gave it (docs/30, docs/90).
static void test_a_label_inside_a_button_is_clipped_to_the_button() {
  fresh_view();
  int16_t button = -1;
  int16_t label = -1;
  TEST_ASSERT_TRUE(ui::create(40, 30, 0, false, button));
  TEST_ASSERT_TRUE(ui::place(button, 10, 10));
  TEST_ASSERT_TRUE(ui::create(100, 100, button, false, label));
  TEST_ASSERT_TRUE(ui::place(label, 5, 5));
  TEST_ASSERT_TRUE(ui::button_draw(button, 15, 0, false));
  TEST_ASSERT_TRUE(ui::label_draw(label, "", 0, 0, 0, 0, 1));
  // The label's background starts at the button's 15,15 and stops at the button's 49,39.
  TEST_ASSERT_EQUAL_UINT8(0, view_level(15, 15));
  TEST_ASSERT_EQUAL_UINT8(0, view_level(48, 38));
  TEST_ASSERT_EQUAL_UINT8(15, view_level(50, 40));
  // **The corner of the button is round, so the pixel of its corner was never ink**: what is there is the page,
  // and the frame of three pixels does not reach two pixels in from the corner either.
  TEST_ASSERT_EQUAL_UINT8(15, view_level(10, 10));
  TEST_ASSERT_EQUAL_UINT8(15, view_level(12, 12));
  ui::release(button);
}

// **A turn of the glass does not owe the paint of the frame before it** (docs/85): the damage of the old
// rectangle is dropped with the buffer, so a flush after a turn has nothing to paint and cannot write a
// region of the old frame into the new one.
static void test_a_turn_does_not_keep_the_damage_of_the_old_frame() {
  boot_with_a_panel();
  const uint32_t painted = glass().paint_count();
  glass().clear(0);  // a write with no flush after it: the whole page is pending
  TEST_ASSERT_TRUE(glass().set_rotation(90));
  TEST_ASSERT_EQUAL_UINT16(540, glass().width());
  TEST_ASSERT_EQUAL_UINT16(960, glass().height());
  TEST_ASSERT_TRUE(glass().flush(hal::UpdateMode::kDu));
  TEST_ASSERT_EQUAL_UINT32_MESSAGE(painted, glass().paint_count(),
                                   "a turn kept the old frame's damage and flushed it");
  // And back, so the tests after this one see the page they know.
  TEST_ASSERT_TRUE(glass().set_rotation(0));
  TEST_ASSERT_EQUAL_UINT16(960, glass().width());
  TEST_ASSERT_EQUAL_UINT16(540, glass().height());
}

// **The turn is of the glass that was born and not of a number of the code** (docs/85): the glass of the
// phone is 1422x640 —the screen of the device measured with the 9.2 px/mm of the system— and `--glass` is
// what makes a surface of that size. A quarter turn of a glass of another size is its own page: before the
// panel's frame was kept, `set_rotation` turned the 960x540 of the T5S3 whatever the glass was.
static void test_a_glass_of_another_size_turns_in_its_own_frame() {
  emu::MemorySurface phone(200, 100);
  TEST_ASSERT_EQUAL_UINT16(200, phone.width());
  TEST_ASSERT_EQUAL_UINT16(100, phone.height());
  TEST_ASSERT_TRUE(phone.set_rotation(270));
  TEST_ASSERT_EQUAL_UINT16(100, phone.width());
  TEST_ASSERT_EQUAL_UINT16(200, phone.height());
  TEST_ASSERT_TRUE(phone.set_rotation(0));
  TEST_ASSERT_EQUAL_UINT16(200, phone.width());
  TEST_ASSERT_EQUAL_UINT16(100, phone.height());
}

// **The strip of the keys is the dial of the board**: a column of buttons whose middle is the middle key,
// up on top and down at the bottom, on the side the descriptor of the input says —the left face on the
// Paper— with the gaps between them pressing nothing. A button that presses the wrong key is a bug nobody
// sees —the light blinks and the number does not move— so the map is a function with proof of its own
// (docs/50, docs/85).
static void test_the_keys_of_the_window_are_the_dial_of_the_board() {
  // **The descriptor of the emulator says what the board says** (1/11): the dial is on the right of the page and
  // the two side keys are up and down, which is what the window reads to place the buttons (docs/50).
  TEST_ASSERT_NOT_NULL(hal::platform().input());
  TEST_ASSERT_TRUE_MESSAGE(hal::platform().input()->face(0) == hal::Face::kRight,
                           "the emulator's dial is not on the right of the page");
  TEST_ASSERT_TRUE(hal::platform().input()->spot(1) == hal::Spot::kUp);
  TEST_ASSERT_TRUE(hal::platform().input()->spot(2) == hal::Spot::kDown);
  TEST_ASSERT_TRUE(hal::platform().input()->spot(0) == hal::Spot::kCentre);

  // The order of the column, for the three keys of the Paper and for the one of an ATOM.
  TEST_ASSERT_EQUAL_INT_MESSAGE(1, emu::gui_key_of_slot(3, 0), "the top of the dial is not the up key");
  TEST_ASSERT_EQUAL_INT_MESSAGE(0, emu::gui_key_of_slot(3, 1), "the middle of the dial is not the middle key");
  TEST_ASSERT_EQUAL_INT_MESSAGE(2, emu::gui_key_of_slot(3, 2), "the bottom of the dial is not the down key");
  TEST_ASSERT_EQUAL_INT(0, emu::gui_key_of_slot(1, 0));
  TEST_ASSERT_EQUAL_INT(-1, emu::gui_key_of_slot(3, 3));

  // **A column takes 52 of window** (a button of 40 and two margins of 6), a row takes 52 of height, the buttons are
  // square with 6 between: a column of three is 132 and one button is 40 —small, because the pointer of an emulator is a
  // mouse and not a finger— (0.85.1, docs/85).
  TEST_ASSERT_EQUAL_UINT16(52, emu::gui_key_strip_width());
  TEST_ASSERT_EQUAL_UINT16(52, emu::gui_key_row_height());
  TEST_ASSERT_EQUAL_UINT16(40 * 3 + 6 * 2, emu::gui_keys_height(3));
  TEST_ASSERT_EQUAL_UINT16(40, emu::gui_keys_height(1));
  TEST_ASSERT_EQUAL_UINT16(0, emu::gui_keys_height(0));
  TEST_ASSERT_EQUAL_UINT16(40 * 3 + 6 * 2, emu::gui_keys_width(3));
  // And both are **centred**: the column of three in a window of 480 starts at 174 (132 + 174 + 174 = 480),
  // and the row of three in a page of 366 starts at 117 ((366 - 132) / 2).
  TEST_ASSERT_EQUAL_INT(174, emu::gui_keys_top(480, 3));
  TEST_ASSERT_EQUAL_INT(220, emu::gui_keys_top(480, 1));
  TEST_ASSERT_EQUAL_INT(117, emu::gui_keys_left(366, 3));
  TEST_ASSERT_EQUAL_INT(115, emu::gui_keys_left(270, 1));
  // A window smaller than the keys starts them at the edge instead of cutting the first button.
  TEST_ASSERT_EQUAL_INT(0, emu::gui_keys_top(100, 3));
  TEST_ASSERT_EQUAL_INT(0, emu::gui_keys_left(100, 3));

  // **A dial on the left face is a column down the left**: the strip is 0..52 and the buttons 6..46.
  const int top = emu::gui_keys_top(480, 3);
  TEST_ASSERT_EQUAL_INT(1, emu::gui_key_at(26, top + 20, 3, 366, 480, emu::KeySide::kLeft));
  TEST_ASSERT_EQUAL_INT(0, emu::gui_key_at(26, top + 40 + 6 + 20, 3, 366, 480, emu::KeySide::kLeft));
  TEST_ASSERT_EQUAL_INT(2, emu::gui_key_at(26, top + 2 * (40 + 6) + 20, 3, 366, 480, emu::KeySide::kLeft));
  // A click in a gap, on the margin, above the column, past the last button or on the page is no key at all.
  TEST_ASSERT_EQUAL_INT(-1, emu::gui_key_at(26, top + 40 + 2, 3, 366, 480, emu::KeySide::kLeft));
  TEST_ASSERT_EQUAL_INT(-1, emu::gui_key_at(3, top + 20, 3, 366, 480, emu::KeySide::kLeft));
  TEST_ASSERT_EQUAL_INT(-1, emu::gui_key_at(26, top - 1, 3, 366, 480, emu::KeySide::kLeft));
  TEST_ASSERT_EQUAL_INT(-1, emu::gui_key_at(26, top + 132, 3, 366, 480, emu::KeySide::kLeft));
  TEST_ASSERT_EQUAL_INT(-1, emu::gui_key_at(200, top + 20, 3, 366, 480, emu::KeySide::kLeft));
  // **The same dial on the right face is the same column on the other side**: the buttons are 320..360 and the left of
  // the window is the page.
  TEST_ASSERT_EQUAL_INT(1, emu::gui_key_at(340, top + 20, 3, 366, 480, emu::KeySide::kRight));
  TEST_ASSERT_EQUAL_INT(0, emu::gui_key_at(340, top + 40 + 6 + 20, 3, 366, 480, emu::KeySide::kRight));
  TEST_ASSERT_EQUAL_INT(-1, emu::gui_key_at(26, top + 20, 3, 366, 480, emu::KeySide::kRight));
  // **A key on the top face is a row under the page**: the row is the last 52 rows of the window, the buttons 40 wide
  // with 6 between, starting at 69 of a 270-wide window (132 in the middle).
  const int row_top = 550 - 52 + 6;
  TEST_ASSERT_EQUAL_INT(1, emu::gui_key_at(89, row_top + 20, 3, 270, 550, emu::KeySide::kBottom));
  TEST_ASSERT_EQUAL_INT(0, emu::gui_key_at(135, row_top + 20, 3, 270, 550, emu::KeySide::kBottom));
  TEST_ASSERT_EQUAL_INT(2, emu::gui_key_at(181, row_top + 20, 3, 270, 550, emu::KeySide::kBottom));
  TEST_ASSERT_EQUAL_INT(-1, emu::gui_key_at(111, row_top + 20, 3, 270, 550, emu::KeySide::kBottom));
  TEST_ASSERT_EQUAL_INT(-1, emu::gui_key_at(89, 545, 3, 270, 550, emu::KeySide::kBottom));
  TEST_ASSERT_EQUAL_INT(-1, emu::gui_key_at(0, row_top + 20, 3, 270, 550, emu::KeySide::kBottom));
  // A board of one key has its button in the middle of the window, and nothing under it.
  TEST_ASSERT_EQUAL_INT(0, emu::gui_key_at(26, 240, 1, 366, 480, emu::KeySide::kLeft));

  // **The sign of a key, as runs of one pixel** (0.85.1): the three of the dial are an up arrow, a full circle and a
  // down arrow, and a board of one button has no sign —its key is the whole board and it keeps its word—.
  emu::KeyRun runs[emu::kKeyIconRuns];
  TEST_ASSERT_EQUAL_UINT8(0, emu::gui_key_icon(1, 0, 40, 40, runs, emu::kKeyIconRuns));
  const uint8_t up = emu::gui_key_icon(3, 1, 40, 40, runs, emu::kKeyIconRuns);
  TEST_ASSERT_GREATER_THAN(0, up);
  // The head of an arrow is its narrowest row on top and the widest under it, and the stem is under the widest.
  TEST_ASSERT_EQUAL_UINT16(1, runs[0].w);
  TEST_ASSERT_GREATER_THAN(runs[0].w, runs[up - 2].w);
  // Centred in the key: the tip is one pixel on the middle column, which is twenty of forty.
  TEST_ASSERT_EQUAL_UINT16(20, runs[0].x);
  TEST_ASSERT_EQUAL_UINT16(5, runs[up - 1].w);  // the stem: forty over eight, made odd
  // The arrow pointing down is the same shape the other way up, and its stem is over its head.
  const uint8_t down = emu::gui_key_icon(3, 2, 40, 40, runs, emu::kKeyIconRuns);
  TEST_ASSERT_EQUAL_UINT8(up, down);
  const uint16_t stem_row = runs[down - 1].y;
  TEST_ASSERT_LESS_THAN(runs[down - 2].y, stem_row);
  // **The middle is a filled circle**: its rows grow from one pixel to the diameter and go back, and the row of the
  // middle is the widest of them.
  const uint8_t disc = emu::gui_key_icon(3, 0, 40, 40, runs, emu::kKeyIconRuns);
  TEST_ASSERT_GREATER_THAN(1, disc);
  TEST_ASSERT_EQUAL_UINT16(1, runs[0].w);
  TEST_ASSERT_EQUAL_UINT16(1, runs[disc - 1].w);
  TEST_ASSERT_EQUAL_UINT16(2 * (40 / 5) + 1, runs[disc / 2].w);
  TEST_ASSERT_EQUAL_UINT16(20, runs[disc / 2].y);
  TEST_ASSERT_EQUAL_INT(-1, emu::gui_key_at(48, 400, 1, 366, 480, emu::KeySide::kLeft));
}

// **The lights of the board have their face in the window** (0.179.17): the Matrix is a panel of five by five and the Lite
// one dot, and neither was in the window —the emulator showed the button of an ATOM and nothing of the light that is the
// rest of the board—. The band is **under the page and above the row of keys**, five lights to a row, and it is
// numbered row by row from the top left, which is the number `led.pixel` takes (docs/30, docs/50, docs/85).
static void test_the_lights_of_the_board_have_their_face_in_the_window() {
  // **A board with no light asks for no room at all**, which is the Paper: its window is the page and the keys.
  TEST_ASSERT_EQUAL_UINT16(0, emu::gui_lights_height(0));
  TEST_ASSERT_EQUAL_UINT16(0, emu::gui_lights_width(0));
  // **The Lite: one dot** in a box of its own margin, so the window of an ATOM has a light where the board has one.
  TEST_ASSERT_EQUAL_UINT16(emu::kLightDot + 2 * emu::kLightMargin, emu::gui_lights_height(1));
  TEST_ASSERT_EQUAL_UINT16(emu::kLightDot, emu::gui_lights_width(1));
  // **The Matrix: five by five**, four pixels of air between two lights and the margin of the band above and below.
  const uint16_t five = static_cast<uint16_t>(5 * emu::kLightDot + 4 * emu::kLightGap);
  TEST_ASSERT_EQUAL_UINT16(five + 2 * emu::kLightMargin, emu::gui_lights_height(25));
  TEST_ASSERT_EQUAL_UINT16(five, emu::gui_lights_width(25));

  // **Where a light lands**: the band is centred in the window, the page is above it, and the number of a light is its row
  // from the top and then its column — the first at the top left, the fifth at the end of the first row, the sixth at the
  // start of the second.
  const uint16_t stage = static_cast<uint16_t>(five + 24);
  uint16_t x = 0;
  uint16_t y = 0;
  TEST_ASSERT_TRUE(emu::gui_light_place(25, 0, 0, stage, 0, x, y));
  TEST_ASSERT_EQUAL_UINT16(12, x);  // twelve pixels of air: half of the twenty-four the band leaves
  TEST_ASSERT_EQUAL_UINT16(emu::kLightMargin, y);
  TEST_ASSERT_TRUE(emu::gui_light_place(25, 4, 0, stage, 0, x, y));
  TEST_ASSERT_EQUAL_UINT16(12 + 4 * (emu::kLightDot + emu::kLightGap), x);
  TEST_ASSERT_EQUAL_UINT16(emu::kLightMargin, y);
  TEST_ASSERT_TRUE(emu::gui_light_place(25, 5, 0, stage, 0, x, y));
  TEST_ASSERT_EQUAL_UINT16(12, x);
  TEST_ASSERT_EQUAL_UINT16(emu::kLightMargin + emu::kLightDot + emu::kLightGap, y);
  // **And under the page when there is one**: a board that had a glass and a light would put the panel below it.
  TEST_ASSERT_TRUE(emu::gui_light_place(25, 0, 0, stage, 960, x, y));
  TEST_ASSERT_EQUAL_UINT16(960 + emu::kLightMargin, y);
  // **The stage is not the window**: a column of keys on a side starts where the stage ends, and the band is centred in
  // what the page would have had —the fault the window of the Matrix showed at 76 by 88 with the key drawn over the
  // panel, found on the window the 12/11—.
  TEST_ASSERT_TRUE(emu::gui_light_place(25, 0, 52, stage, 0, x, y));
  TEST_ASSERT_EQUAL_UINT16(52 + 12, x);
  // A light the board has not got is not placed, and neither is one of a board with no light.
  TEST_ASSERT_FALSE(emu::gui_light_place(25, 25, 0, stage, 0, x, y));
  TEST_ASSERT_FALSE(emu::gui_light_place(0, 0, 0, stage, 0, x, y));

  // **The window of an ATOM is its panel with the button centred under it**: the band is wider than the one key of the
  // board and the key sits in the middle of that width, which is the face of the board (docs/85).
  TEST_ASSERT_GREATER_THAN(emu::gui_keys_width(1), emu::gui_lights_width(25));
  const int left = emu::gui_keys_left(emu::gui_lights_width(25), 1);
  TEST_ASSERT_EQUAL_INT((static_cast<int>(emu::gui_lights_width(25)) - static_cast<int>(emu::gui_keys_width(1))) / 2,
                        left);
  TEST_ASSERT_LESS_OR_EQUAL_UINT16(emu::gui_lights_width(25),
                                   static_cast<uint16_t>(left + static_cast<int>(emu::gui_keys_width(1))));
}

// **A click of the mouse lasts at least one turn** (0.179.21, the owner: *«is there some kind of delay in the turn? ... The
// system has to be more responsive. Everything takes too long to react»*). The kernel samples the keys once per turn and a click
// goes down and up inside the same pump of the window —a fast click, and a script's click is instantaneous—, so the window
// keeps the key down for `kClickHoldMs` and lets it go when a pump asks after that. It is the arithmetic of the three
// steps, tried without a window: a down, an up that comes too early, and the pump that owes the release (docs/85).
static void test_a_click_of_the_mouse_lasts_at_least_one_turn() {
  emu::KeyClick click;
  TEST_ASSERT_EQUAL_INT(-1, emu::gui_key_click_held(click));

  // **A click of nothing**: the up arrives in the same millisecond as the down, and the key is still down.
  emu::gui_key_click_down(click, 0, 1000);
  TEST_ASSERT_EQUAL_INT(0, emu::gui_key_click_held(click));
  emu::gui_key_click_up(click, 1000);
  TEST_ASSERT_FALSE_MESSAGE(emu::gui_key_click_due(click, 1000 + emu::kClickHoldMs - 1),
                            "the key came up before a turn could read it");
  TEST_ASSERT_EQUAL_INT(0, emu::gui_key_click_held(click));
  TEST_ASSERT_TRUE(emu::gui_key_click_due(click, 1000 + emu::kClickHoldMs));
  TEST_ASSERT_EQUAL_INT(-1, emu::gui_key_click_held(click));
  // And once released it is not owed again.
  TEST_ASSERT_FALSE(emu::gui_key_click_due(click, 2000));

  // **A click that a person holds** is let go as soon as the floor has passed, and the pump that asks later owes nothing.
  emu::gui_key_click_down(click, 2, 5000);
  emu::gui_key_click_up(click, 5000 + emu::kClickHoldMs + 30);
  TEST_ASSERT_TRUE(emu::gui_key_click_due(click, 5000 + emu::kClickHoldMs + 31));

  // **A key the window closes with** is a key nobody drops: the flush of `gui_close` lifts it.
  emu::gui_key_click_down(click, 1, 9000);
  TEST_ASSERT_EQUAL_INT(1, emu::gui_key_click_held(click));
}

// **The keyboard of the system is a QWERTY that the finger and the glass agree on** (0.83.0): the band is four
// rows of a key and never more than two fifths of the view, a letter is the tenth of the width a finger hits, the
// row of `a` is staggered half a key to the right of the row of `q`, the space is a bar of six tenths where a thumb
// looks for it, and the shift changes the case of the letters and lets go after one of them (docs/90).
static void test_the_keyboard_is_a_qwerty_the_finger_and_the_glass_agree_on() {
  fresh_view();
  TEST_ASSERT_TRUE(ui::keyboard_show(ui::kKeyboardAlpha));
  TEST_ASSERT_TRUE(ui::keyboard_visible());
  // **Four rows and the two fifths of the rule** (0.107.0): the key wants sixty-four pixels and four of them are two
  // hundred and fifty-six, which does not fit a view of five hundred and forty —the rule allows two hundred and
  // sixteen— so this view gets keys of fifty-four. The height that is asked for is the whole band either way.
  TEST_ASSERT_EQUAL_UINT16(216, ui::keyboard_height());
  TEST_ASSERT_LESS_OR_EQUAL_UINT16(static_cast<uint16_t>((ui::canvas().height * 2) / 5), ui::keyboard_height());
  // **The band is not part of the view an app has** (0.84.0): the canvas is still the five hundred and forty of the
  // glass under the bar, and `ui.height()` —what `ui.caps().height` says to an app— is what is left over the band.
  const uint16_t top = static_cast<uint16_t>(ui::canvas().height - ui::keyboard_height());
  // Where each row starts, which is what the fingers of this test use: a quarter of the band each, and the point a
  // little below it is inside the row.
  const uint16_t row = static_cast<uint16_t>(ui::keyboard_height() / 4);
  TEST_ASSERT_EQUAL_UINT16(324, top);
  TEST_ASSERT_EQUAL_UINT16(540, ui::canvas().height);
  TEST_ASSERT_EQUAL_UINT16(324, ui::height());
  TEST_ASSERT_TRUE(ui::present());
  // **The keys keep the margin of the glass** (0.97.0, docs/92): the twelve pixels at the left of the band are the
  // paper of the band and not a key, and the first key of the row starts there with its one pixel of line.
  TEST_ASSERT_EQUAL_UINT8(15, view_level(0, top + 10));   // the margin of the glass, at the left
  TEST_ASSERT_EQUAL_UINT8(15, view_level(11, top + 10));  // eleven pixels of it
  TEST_ASSERT_EQUAL_UINT8(0, view_level(12, top + 10));   // and the key of the row starts here, in ink

  // **The page above the band is the page's**: a finger there is not the keyboard's.
  TEST_ASSERT_FALSE(ui::keyboard_touch(48, top - 1, true));
  // **A present with nothing pressed does not paint the band** (0.83.1): it is painted on the canvas because it is the
  // top layer, and what reaches the glass is only what changed of it —a keyboard that marks its nine thousand pixels on
  // every present is a keyboard that flashes on every blink of the caret of the box it types into— (docs/50, docs/90).
  const uint32_t painted = glass().paint_count();
  TEST_ASSERT_TRUE(ui::present());
  TEST_ASSERT_EQUAL_UINT32_MESSAGE(painted, glass().paint_count(), "a present with nothing pressed painted the band");
  // **And the dial is not there** (0.179.46): the band is a picture a finger presses —*«I do not want a selector with physical buttons on the keyboard
  // for software, on the keyboard for software I only want finger touches»*—, so there is no chosen cell to walk and no key the centre
  // of the board presses: the keys of the board walk the controls of the page, and a box a person has entered takes them as
  // the caret (docs/30, docs/90).

  // **The row of `a` is staggered half a key**: the first twentieth of it is air, so a finger there is a touch of
  // the band that presses nothing and the dial stays where it was —on the second key of the first row—.
  TEST_ASSERT_TRUE(ui::keyboard_touch(20, static_cast<uint16_t>(top + row + 10), true));
  ui::keyboard_touch(0, 0, false);
  TEST_ASSERT_TRUE(ui::present());
  // **I la banda no canvia**: with no chosen cell, a finger that lands in the air of the stagger is a band that is exactly
  // as it was —paper and the line of the key beside it— (0.179.46).
  TEST_ASSERT_EQUAL_UINT8(15, view_level(20, static_cast<uint16_t>(top + row + 10)));
  // **And a finger on a letter types and does not touch the band** (0.179.36): the block of the dial is what the dial points
  // with and a finger is its own pointer, so a key a finger presses leaves the picture of the band as it was —not one
  // pixel of it, which is what the glass would otherwise paint for every letter written— (docs/50, docs/90). It is the
  // cell of the `a`, the first of the second row, which starts at the twelve pixels of margin of the glass.
  const auto ink_in = [&](uint16_t x0, uint16_t y0) {
    int ink = 0;
    for (uint16_t x = x0; x < x0 + 96; ++x) {
      for (uint16_t y = y0; y < y0 + 36; ++y) {
        if (view_level(x, y) == 0) ++ink;
      }
    }
    return ink;
  };
  const int letter_before = ink_in(37, top + row + 4);
  const uint32_t before_the_finger = glass().paint_count();
  TEST_ASSERT_TRUE(ui::keyboard_touch(100, static_cast<uint16_t>(top + row + 40), true));
  ui::keyboard_touch(0, 0, false);
  TEST_ASSERT_TRUE(ui::present());
  TEST_ASSERT_EQUAL_UINT32_MESSAGE(before_the_finger, glass().paint_count(), "a key of a finger painted the band");
  TEST_ASSERT_EQUAL_INT_MESSAGE(letter_before, ink_in(37, top + row + 4), "a key of a finger painted over the band");

  // **The capitals are a lock and not a shift**: what a capital costs is more ink in the cell of the letter and the
  // same cell, the key of the case is lit while it is on, and **a letter does not put it out** —the picture of the
  // band is the same after a letter, which is the other half of "the keyboard does not repaint on a key"- (docs/30,
  // docs/90).
  const int lower = ink_in(192, top + 4);
  TEST_ASSERT_GREATER_THAN(0, lower);
  // The case is the first key of the third row: three twentieths of width, a hundred and forty-four pixels.
  TEST_ASSERT_TRUE(ui::keyboard_touch(72, static_cast<uint16_t>(top + 2 * row + 20), true));
  ui::keyboard_touch(0, 0, false);
  TEST_ASSERT_TRUE(ui::present());
  const int capital = ink_in(192, top + 4);
  TEST_ASSERT_GREATER_THAN_MESSAGE(lower, capital, "the case did not change the letters");
  // The key is lit while it is on, and the band is painted once for it.
  TEST_ASSERT_EQUAL_UINT8(0, view_level(20, static_cast<uint16_t>(top + 2 * row + 10)));
  // **And the centre presses that letter**, which is a letter and not a move: the band's picture is the same one, so the
  // glass is not refreshed for it (0.84.4). **The dial is not walked here** (0.179.43): a letter of the row of `q` is what
  // the centre presses, and the dial is already on one —the press of the case by the finger did not move it, which is the
  // rule of 0.179.36—, so a walk before this would put the block of the dial inside the window this case measures and the
  // number would be the block of ink and not the letters.
  const uint32_t before_the_letter = glass().paint_count();
  TEST_ASSERT_TRUE(ui::keyboard_touch(30, static_cast<uint16_t>(top + 20), true));
  ui::keyboard_touch(0, 0, false);
  TEST_ASSERT_TRUE(ui::present());
  TEST_ASSERT_EQUAL_INT_MESSAGE(capital, ink_in(192, top + 4), "a letter put the capitals out");
  TEST_ASSERT_EQUAL_UINT8_MESSAGE(0, view_level(20, static_cast<uint16_t>(top + 2 * row + 10)),
                                  "the key of the case went out with a letter");
  TEST_ASSERT_EQUAL_UINT32_MESSAGE(before_the_letter, glass().paint_count(), "a letter painted the band");
  // And the key again takes the capitals back.
  TEST_ASSERT_TRUE(ui::keyboard_touch(72, static_cast<uint16_t>(top + 2 * row + 22), true));
  ui::keyboard_touch(0, 0, false);
  TEST_ASSERT_TRUE(ui::present());
  TEST_ASSERT_EQUAL_INT_MESSAGE(lower, ink_in(192, top + 4), "the lock did not turn the capitals off");

  // **The band is a picture drawn into the page, and a page that is wiped takes it with it** (0.84.4): `ui.clear` says
  // so and the next present draws it again —without that, a page that starts again would leave a hole where the
  // keyboard was, and the app would have to know that the band is not its own— (docs/50, docs/90).
  TEST_ASSERT_EQUAL_UINT8(0, view_level(0, top));
  TEST_ASSERT_TRUE(ui::clear(15, nullptr));
  TEST_ASSERT_EQUAL_UINT8(15, view_level(0, top));
  TEST_ASSERT_TRUE(ui::present());
  TEST_ASSERT_EQUAL_UINT8_MESSAGE(0, view_level(0, top), "the band did not come back after a clear");
  // The same with a rectangle the app paints over it, which is the other way a page wipes the band.
  TEST_ASSERT_TRUE(ui::fill_rect(0, static_cast<uint16_t>(top), 540, ui::keyboard_height(), 15, nullptr));
  TEST_ASSERT_TRUE(ui::present());
  TEST_ASSERT_EQUAL_UINT8_MESSAGE(0, view_level(0, top), "the band did not come back after a rectangle");

  // **The digits are the other alphabet and the same band**: four rows, because a page laid out around a band of
  // two hundred and sixteen does not move when the digits come (docs/90).
  TEST_ASSERT_TRUE(ui::keyboard_show(ui::kKeyboardNumeric));
  TEST_ASSERT_EQUAL_UINT16(216, ui::keyboard_height());
  TEST_ASSERT_TRUE(ui::present());
  // The `1` of the first row is ink and the band is still at the bottom of the canvas.
  const uint16_t foot = static_cast<uint16_t>(ui::canvas().height - ui::keyboard_height());
  TEST_ASSERT_EQUAL_UINT16(324, foot);
  TEST_ASSERT_EQUAL_UINT8(0, view_level(0, foot));
  // **The band of the digits is the same band and no key of it is lit** (0.179.46): the margin of the glass is paper and
  // the first key of the row begins where the twelve pixels end, exactly as in the alphabet (docs/90).
  TEST_ASSERT_EQUAL_UINT8(15, view_level(0, static_cast<uint16_t>(foot + 10)));
  TEST_ASSERT_EQUAL_UINT8(0, view_level(12, static_cast<uint16_t>(foot + 10)));
  TEST_ASSERT_TRUE(ui::keyboard_hide());
  TEST_ASSERT_EQUAL_UINT16(0, ui::keyboard_height());
  // **And the page is the whole glass again** when the band goes.
  TEST_ASSERT_EQUAL_UINT16(540, ui::height());
  TEST_ASSERT_FALSE(ui::keyboard_touch(48, static_cast<uint16_t>(ui::height() - 1), true));
}

// **The system chooses the wash between two apps, and it chooses it from what the page showed** (docs/50):
// black and white and nothing else is a page the two-level wash takes away in 290 ms, a few grays take the
// sixteen-level pass **that does not blink** (0.189.5), and a photograph —or a page that has taken many quick
// paints, because what is left is ghost— takes the full wash in 450. No app says which one: it cannot know what
// the one before it left.
static void test_the_cleaner_between_apps_follows_the_page() {
  const uint16_t text = static_cast<uint16_t>((1u << 0) | (1u << 15));
  TEST_ASSERT_TRUE_MESSAGE(hal::UpdateMode::kA2 == kernel::ui::cleaner_for(text, 3),
                           "a page of text does not take the two-level wash");
  // A mid grey is no longer a page of text, and a pair of them is still few grays: sixteen levels and no flash.
  TEST_ASSERT_TRUE_MESSAGE(hal::UpdateMode::kGld16 == kernel::ui::cleaner_for(text | (1u << 8) | (1u << 4), 3),
                           "a page with a few grays does not blink");
  TEST_ASSERT_TRUE_MESSAGE(hal::UpdateMode::kGc16 == kernel::ui::cleaner_for(0xFFFF, 3),
                           "a photograph does not take the full wash");
  // **Many quick paints leave ghost, and only a full wash takes ghost away.**
  TEST_ASSERT_TRUE(hal::UpdateMode::kA2 == kernel::ui::cleaner_for(text, 31));
  TEST_ASSERT_TRUE_MESSAGE(hal::UpdateMode::kGc16 == kernel::ui::cleaner_for(text, 32),
                           "a page of text that has taken many quick paints needs the full wash");
  // Nothing painted is nothing to clean.
  TEST_ASSERT_TRUE(hal::UpdateMode::kDu == kernel::ui::cleaner_for(0, 0));
}

void test_a_checkbox_is_the_switch_of_the_clipart() {
  fresh_view();
  int16_t box = -1;
  TEST_ASSERT_TRUE(ui::create(80, 48, 0, false, box));
  TEST_ASSERT_TRUE(ui::place(box, 10, 10));
  // **Sixty-four pixels of cell in a row of eighty**: the mark is the character `U+F204` of the clipart,
  // drawn by `tools/make_toggle_mark.py` at 60 by 40, and the four more are two pixels of air on each side for the ring
  // of the focus. The rest of the row is the room the child that names the setting needs, and the mark sits in the
  // middle of it: four rows of air above and four below.
  TEST_ASSERT_EQUAL_INT16(64, ui::checkbox_width(box));

  // **Off, the capsule is full of white with the button in ink on the left** (0.189.90, the owner: *«instead of a classic checkbox
  // I want one in the shape of a capsule, one side empty and the other black»*). The mark lives from (12, 14) to (71, 53) of
  // the view and its middle row is 34: the column of a pixel of the character is the one the table has, and the table is
  // the clipart's and not this file's.
  TEST_ASSERT_TRUE(ui::checkbox_draw(box, 12, 0, 0, false, false, false));
  TEST_ASSERT_EQUAL_UINT8(12, view_level(80, 34));  // the row, right of the mark: the room for the words
  TEST_ASSERT_EQUAL_UINT8(0, view_level(12, 34));   // the band of the capsule, at its left end
  TEST_ASSERT_EQUAL_UINT8(12, view_level(20, 34));  // the paper of the band, between the band and the knob
  TEST_ASSERT_EQUAL_UINT8(0, view_level(30, 34));   // the knob, which is at the left end when the switch is off
  TEST_ASSERT_EQUAL_UINT8(12, view_level(45, 34));  // and the rest of the band, still paper
  TEST_ASSERT_EQUAL_UINT8(0, view_level(68, 34));   // the band at the other end of the capsule
  TEST_ASSERT_EQUAL_UINT8(15, view_level(9, 9));    // the page outside the row

  // **On, the band is all ink and the button is a hole** —the picture is `U+F205`, and the white of the knob is a
  // zero of the table, so what shows through is the paper of the row—. The button has travelled to the other end, which is the
  // half of a switch that is read without looking at the tones.
  TEST_ASSERT_TRUE(ui::checkbox_draw(box, 12, 0, 0, true, false, false));
  TEST_ASSERT_EQUAL_UINT8(0, view_level(12, 34));   // the band, ink from end to end
  TEST_ASSERT_EQUAL_UINT8(12, view_level(45, 34));  // the knob, which is paper now and at the right
  TEST_ASSERT_EQUAL_UINT8(0, view_level(65, 34));   // and the band again, past the knob
  TEST_ASSERT_EQUAL_UINT8(12, view_level(80, 34));  // the row did not move

  // **The finger takes the mark down one pixel**: a key sinks under the finger, and a third picture of the switch for the
  // finger would say a state that is not the finger's. The top row of the character is ink when it is up and the paper
  // of the row when it is held.
  TEST_ASSERT_TRUE(ui::checkbox_draw(box, 12, 0, 0, false, false, false));
  TEST_ASSERT_EQUAL_UINT8(0, view_level(32, 14));
  TEST_ASSERT_TRUE(ui::checkbox_draw(box, 12, 0, 0, false, true, false));
  TEST_ASSERT_EQUAL_UINT8(12, view_level(32, 14));  // the whole character went down one row
  TEST_ASSERT_EQUAL_UINT8(0, view_level(32, 54));   // and its last row is here now

  // **The focus is the outer ring and not an inversion** (0.189.90): an inverted switch would say "on" while it is off —
  // the dial of the page would be standing on a capsule that lies—, so the state keeps its picture and the ring of the
  // system is drawn two pixels outside the mark, with a pixel of pause (docs/92).
  TEST_ASSERT_TRUE(ui::checkbox_draw(box, 12, 0, 0, false, false, false));
  TEST_ASSERT_EQUAL_UINT8(12, view_level(10, 34));  // nothing outside a capsule that is not chosen
  TEST_ASSERT_TRUE(ui::checkbox_draw(box, 12, 0, 0, false, false, true));
  TEST_ASSERT_EQUAL_UINT8(0, view_level(10, 34));   // the ring, two pixels to the left of the mark
  TEST_ASSERT_EQUAL_UINT8(12, view_level(11, 34));  // a pixel of pause between the ring and the mark
  TEST_ASSERT_EQUAL_UINT8(0, view_level(12, 34));   // and the switch is still off: its band of ink
  TEST_ASSERT_EQUAL_UINT8(12, view_level(45, 34));  // and its band of paper
  TEST_ASSERT_EQUAL_UINT8(0, view_level(73, 34));   // the other end of the ring

  // A level outside the sixteen is a colour this panel does not have, and the mark is asked for three of them.
  TEST_ASSERT_FALSE(ui::checkbox_draw(box, 16, 0, 0, false, false, false));
  TEST_ASSERT_FALSE(ui::checkbox_draw(box, 15, 16, 0, false, false, false));
  TEST_ASSERT_FALSE(ui::checkbox_draw(box, 15, 0, 16, false, false, false));
  ui::release(box);
}

// **A bar is a track and a prefix of it**: the fill does not reach the end until the value does, the frame is
// one pixel of the border colour, and a value of minus one is "nothing to say yet" —the track alone— because
// a page that shows a full bar before it knows anything is a page that lies (docs/30, docs/90).
void test_a_progress_bar_fills_a_prefix_of_its_track() {
  fresh_view();
  int16_t bar = -1;
  TEST_ASSERT_TRUE(ui::create(100, 16, 0, false, bar));
  TEST_ASSERT_TRUE(ui::place(bar, 10, 10));

  // Half: the left of the track is the fill and the right of it is still the track.
  TEST_ASSERT_TRUE(ui::progress_draw(bar, 15, 0, 12, 0, 50));
  TEST_ASSERT_EQUAL_UINT8(0, view_level(20, 18));    // the fill, on the left
  TEST_ASSERT_EQUAL_UINT8(12, view_level(100, 18));  // the track, on the right
  TEST_ASSERT_EQUAL_UINT8(0, view_level(10, 18));    // the frame, one pixel
  TEST_ASSERT_EQUAL_UINT8(15, view_level(9, 9));     // and the page outside it

  // **Nothing to say**: the track is drawn and nothing is filled.
  TEST_ASSERT_TRUE(ui::progress_draw(bar, 15, 0, 12, 0, -1));
  TEST_ASSERT_EQUAL_UINT8(12, view_level(20, 18));

  // **A bar that says something always shows something**: one per cent of a wide bar is still a rounded end
  // and not a pixel of nothing.
  TEST_ASSERT_TRUE(ui::progress_draw(bar, 15, 0, 12, 0, 1));
  TEST_ASSERT_EQUAL_UINT8(0, view_level(15, 18));

  // A level outside the sixteen is a colour this panel does not have, and the bar is asked for four of them.
  TEST_ASSERT_FALSE(ui::progress_draw(bar, 16, 0, 12, 0, 50));
  TEST_ASSERT_FALSE(ui::progress_draw(bar, 15, 16, 12, 0, 50));
  TEST_ASSERT_FALSE(ui::progress_draw(bar, 15, 0, 16, 0, 50));
  TEST_ASSERT_FALSE(ui::progress_draw(bar, 15, 0, 12, 16, 50));
  ui::release(bar);
}

// **The knob sits where the value says and the number is in the right column**: the track runs from the middle
// of where the knob goes at the minimum to the middle of where it goes at the maximum, so a knob at either end
// is inside the frame and not half outside it (docs/30, docs/90).
void test_a_slider_puts_the_knob_where_the_value_says() {
  fresh_view();
  int16_t slider = -1;
  TEST_ASSERT_TRUE(ui::create(200, 40, 0, false, slider));
  TEST_ASSERT_TRUE(ui::place(slider, 10, 10));

  // **At the minimum the knob is a circle at the left** —paper inside and one pixel of ink round it, which is the paper
  // project's `Slider`— and the tube of the track carries on to the right, empty.
  TEST_ASSERT_TRUE(ui::slider_draw(slider, 15, 0, 15, 0, 0, 0, 0, 100, "%", 2, false, false));
  TEST_ASSERT_EQUAL_UINT8(0, view_level(10, 30));    // the outline of the knob, on its left edge
  TEST_ASSERT_EQUAL_UINT8(15, view_level(20, 30));   // and the paper inside the knob
  TEST_ASSERT_EQUAL_UINT8(15, view_level(100, 26));  // the empty track is paper, with its outline above and below
  TEST_ASSERT_EQUAL_UINT8(15, view_level(100, 30));

  // At the maximum the knob has gone to the right and the track it left behind is filled: where the knob was, the paper of
  // the control is, because the track starts at the middle of the knob at the minimum.
  TEST_ASSERT_TRUE(ui::slider_draw(slider, 15, 0, 15, 0, 0, 100, 0, 100, "%", 2, false, false));
  TEST_ASSERT_EQUAL_UINT8(0, view_level(100, 30));   // what the value has taken is the ink of the outline
  TEST_ASSERT_EQUAL_UINT8(15, view_level(10, 30));   // and where the knob was, the paper of the control is

  // **The number is drawn by the control and not by the app**: there is ink in the right column, and the
  // column is walked instead of pointed at, because a letter of a face is not a pixel a test should know.
  int ink = 0;
  for (uint16_t y = 20; y < 42; ++y) {
    for (uint16_t x = 168; x < 208; ++x) {
      if (view_level(x, y) == 0) ++ink;
    }
  }
  TEST_ASSERT_GREATER_THAN(0, ink);

  // The unit travels with the number: without the `%` the same value is not the same page.
  TEST_ASSERT_TRUE(ui::slider_draw(slider, 15, 0, 12, 8, 0, 0, 0, 100, "", 2, false, false));
  int bare = 0;
  for (uint16_t y = 20; y < 42; ++y) {
    for (uint16_t x = 168; x < 208; ++x) {
      if (view_level(x, y) == 0) ++bare;
    }
  }
  TEST_ASSERT_LESS_THAN(ink, bare);

  // A level outside the sixteen and a scale of nothing are not a slider.
  TEST_ASSERT_FALSE(ui::slider_draw(slider, 16, 0, 12, 8, 0, 0, 0, 100, "%", 2, false, false));
  TEST_ASSERT_FALSE(ui::slider_draw(slider, 15, 0, 12, 8, 16, 0, 0, 100, "%", 2, false, false));
  ui::release(slider);
}

// **A row is one line and the two columns of it**: the title on the left, the detail on the right, the line of
// the separator under it, and a **marked** row is inverted —ink and paper swapped— because that is what "this
// is the one" says on a glass of sixteen levels (docs/30, docs/90).
void test_a_row_puts_its_detail_on_the_right_and_inverts_when_it_is_marked() {
  fresh_view();
  int16_t row = -1;
  TEST_ASSERT_TRUE(ui::create(240, 40, 0, false, row));
  TEST_ASSERT_TRUE(ui::place(row, 10, 10));

  TEST_ASSERT_TRUE(ui::row_draw(row, "Hola", "12 KB", "", 0, 8, 15, 2, false, true));
  // The row is paper, and the line under it is the dim colour and one pixel of it.
  TEST_ASSERT_EQUAL_UINT8(15, view_level(12, 12));
  TEST_ASSERT_EQUAL_UINT8(8, view_level(100, 49));
  TEST_ASSERT_EQUAL_UINT8(15, view_level(100, 45));

  // The title is on the left, the detail on the right, and the air between the two columns has no ink at all.
  int left = 0;
  for (uint16_t y = 10; y < 50; ++y) {
    for (uint16_t x = 18; x < 120; ++x) {
      if (view_level(x, y) == 0) ++left;
    }
  }
  TEST_ASSERT_GREATER_THAN(0, left);
  int middle = 0;
  for (uint16_t y = 20; y < 40; ++y) {
    for (uint16_t x = 120; x < 180; ++x) {
      if (view_level(x, y) == 0) ++middle;
    }
  }
  TEST_ASSERT_EQUAL_INT(0, middle);
  int right = 0;
  for (uint16_t y = 20; y < 40; ++y) {
    for (uint16_t x = 180; x < 248; ++x) {
      // **The detail is the dim tone**: it is the second voice of the row and the two are told apart by the tone.
      if (view_level(x, y) == 8) ++right;
    }
  }
  TEST_ASSERT_GREATER_THAN(0, right);

  // **Marked, the row is ink and the words are paper**, and the separator is not asked for this time.
  TEST_ASSERT_TRUE(ui::row_draw(row, "Hola", "12 KB", "", 0, 8, 15, 2, true, false));
  TEST_ASSERT_EQUAL_UINT8(0, view_level(12, 12));
  ui::release(row);
}

// **The row of a checkbox is opaque too**: the child that names the setting is drawn after the control, so a
// checkbox that paints its frame again has to ask it to draw again, exactly as a button does (docs/30,
// docs/90).
void test_a_checkbox_that_redraws_asks_its_child_to_draw_again() {
  fresh_view();
  int16_t box = -1;
  int16_t label = -1;
  TEST_ASSERT_TRUE(ui::create(200, 30, 0, false, box));
  TEST_ASSERT_TRUE(ui::create(150, 20, box, false, label));
  TEST_ASSERT_TRUE(ui::mark_drawn(label));
  TEST_ASSERT_FALSE(ui::needs_draw(label));
  TEST_ASSERT_TRUE(ui::checkbox_draw(box, 15, 0, 0, true, false, false));
  TEST_ASSERT_TRUE(ui::needs_draw(label));
  ui::release(box);
}

// **A cell can claim a percentage of the box** (0.103.0), which is the other way of dividing a panel: a `share` is of
// the **inside of the box** and not of what is left, so a cell that says 25 is a quarter of it whatever its brothers
// ask for. And **the list of a panel is as long as the panel is**: sixteen children used to be the whole of it because
// the list lived on the stack (docs/30, docs/90).
void test_a_cell_can_claim_a_percentage_of_the_box(void) {
  fresh_view();
  int16_t panel = -1;
  int16_t first = -1;
  int16_t second = -1;
  TEST_ASSERT_TRUE(ui::create(200, 100, 0, false, panel));
  TEST_ASSERT_TRUE(ui::place(panel, 0, 0));
  TEST_ASSERT_TRUE(ui::create(10, 10, panel, false, first));
  TEST_ASSERT_TRUE(ui::create(10, 10, panel, false, second));

  // **Half and half**, whatever the size they were made with: fifty per cent of a hundred is fifty.
  const ui::PanelChild halves[2] = {{first, 0, 50}, {second, 0, 50}};
  TEST_ASSERT_EQUAL_UINT16(2, ui::panel_layout(panel, ui::PanelFlow::kVertical, 0, 0, halves, 2));
  TEST_ASSERT_EQUAL_UINT16(50, ui::at(first)->height);
  TEST_ASSERT_EQUAL_UINT16(0, ui::at(first)->y);
  TEST_ASSERT_EQUAL_UINT16(50, ui::at(second)->height);
  TEST_ASSERT_EQUAL_UINT16(50, ui::at(second)->y);

  // **A share takes its part first and the weight splits what is left**: a quarter of the box, and the other three
  // quarters for the cell that asked for the room that is left.
  const ui::PanelChild mixed[2] = {{first, 0, 25}, {second, 1, 0}};
  TEST_ASSERT_EQUAL_UINT16(2, ui::panel_layout(panel, ui::PanelFlow::kVertical, 0, 0, mixed, 2));
  TEST_ASSERT_EQUAL_UINT16(25, ui::at(first)->height);
  TEST_ASSERT_EQUAL_UINT16(75, ui::at(second)->height);
  ui::release(first);
  ui::release(second);
  ui::release(panel);

  // **Twenty children in one panel**, all of them placed: a page of twenty rows is a page laid out and not a page laid
  // out in sixteen and four on top of each other.
  int16_t tall = -1;
  int16_t rows[20];
  TEST_ASSERT_TRUE(ui::create(100, 200, 0, false, tall));
  TEST_ASSERT_TRUE(ui::place(tall, 0, 0));
  ui::PanelChild many[20];
  for (int i = 0; i < 20; ++i) {
    TEST_ASSERT_TRUE(ui::create(10, 10, tall, false, rows[i]));
    many[i].slot = rows[i];
    many[i].weight = 1;
    many[i].share = 0;
  }
  TEST_ASSERT_EQUAL_UINT16(20, ui::panel_layout(tall, ui::PanelFlow::kVertical, 0, 0, many, 20));
  TEST_ASSERT_EQUAL_UINT16(0, ui::at(rows[0])->y);
  TEST_ASSERT_EQUAL_UINT16(190, ui::at(rows[19])->y);
  TEST_ASSERT_EQUAL_UINT16(10, ui::at(rows[19])->height);
  for (int i = 0; i < 20; ++i) ui::release(rows[i]);
  ui::release(tall);
}

// **A panel is a declaration and not a list of places**: a column stacks its children with the gap between them,
// stretches each one to the width of the panel, and the room that is left is split by weight with the last one
// taking the remainder (docs/30, docs/90).
void test_a_panel_stacks_its_children_in_a_column() {
  fresh_view();
  int16_t panel = -1;
  int16_t first = -1;
  int16_t second = -1;
  int16_t third = -1;
  TEST_ASSERT_TRUE(ui::create(200, 100, 0, false, panel));
  TEST_ASSERT_TRUE(ui::place(panel, 10, 10));
  TEST_ASSERT_TRUE(ui::create(40, 40, panel, false, first));
  TEST_ASSERT_TRUE(ui::create(40, 40, panel, false, second));
  TEST_ASSERT_TRUE(ui::create(40, 40, panel, false, third));

  const ui::PanelChild kids[3] = {{first, 0}, {second, 1}, {third, 2}};
  // 100 of height, twenty of padding and two gaps of four leave 72: the first child keeps its 40 and the other
  // 32 are split one to three —ten for the second and the rest for the last— and nothing is left over.
  TEST_ASSERT_EQUAL_UINT8(3, ui::panel_layout(panel, ui::PanelFlow::kVertical, 10, 4, kids, 3));
  const ui::Canvas* one = ui::at(first);
  const ui::Canvas* two = ui::at(second);
  const ui::Canvas* three = ui::at(third);
  TEST_ASSERT_NOT_NULL(one);
  TEST_ASSERT_NOT_NULL(two);
  TEST_ASSERT_NOT_NULL(three);
  TEST_ASSERT_EQUAL_UINT16(180, one->width);
  TEST_ASSERT_EQUAL_UINT16(40, one->height);
  TEST_ASSERT_EQUAL_UINT16(10, one->y);
  TEST_ASSERT_EQUAL_UINT16(54, two->y);
  TEST_ASSERT_EQUAL_UINT16(10, two->height);
  TEST_ASSERT_EQUAL_UINT16(68, three->y);
  TEST_ASSERT_EQUAL_UINT16(22, three->height);

  // **A child that is not this panel's is not arranged by it**: moving one to another room and laying the panel out again
  // leaves two children, and the room the third one had is taken by the second, which is the only one with a weight —so no
  // hole is left where nobody is, which is what the panel is for.
  TEST_ASSERT_TRUE(ui::reparent(third, 0));
  ui::panel_layout(panel, ui::PanelFlow::kVertical, 10, 4, kids, 3);
  TEST_ASSERT_EQUAL_UINT16(54, two->y);
  TEST_ASSERT_EQUAL_UINT16(36, two->height);

  ui::release(first);
  ui::release(second);
  ui::release(third);
  ui::release(panel);
}

// **A row panel splits the width and stretches the height**: the same arithmetic along the other axis, which is
// what a bar of buttons and a strip of tabs are (docs/30, docs/90).
void test_a_row_panel_splits_the_width_and_stretches_the_height() {
  fresh_view();
  int16_t panel = -1;
  int16_t one = -1;
  int16_t two = -1;
  TEST_ASSERT_TRUE(ui::create(200, 60, 0, false, panel));
  TEST_ASSERT_TRUE(ui::create(50, 20, panel, false, one));
  TEST_ASSERT_TRUE(ui::create(50, 20, panel, false, two));

  const ui::PanelChild kids[2] = {{one, 1}, {two, 1}};
  // 200 of width and one gap of ten leave 190, which is 95 each: the last takes the remainder and both are as
  // tall as the panel.
  TEST_ASSERT_EQUAL_UINT8(2, ui::panel_layout(panel, ui::PanelFlow::kHorizontal, 0, 10, kids, 2));
  const ui::Canvas* left = ui::at(one);
  const ui::Canvas* right = ui::at(two);
  TEST_ASSERT_NOT_NULL(left);
  TEST_ASSERT_NOT_NULL(right);
  TEST_ASSERT_EQUAL_UINT16(0, left->x);
  TEST_ASSERT_EQUAL_UINT16(95, left->width);
  TEST_ASSERT_EQUAL_UINT16(60, left->height);
  TEST_ASSERT_EQUAL_UINT16(105, right->x);
  TEST_ASSERT_EQUAL_UINT16(95, right->width);

  ui::release(one);
  ui::release(two);
  ui::release(panel);
}

// **How many controls a page may have is what the memory holds** (0.102.0): the table of canvases is taken from the
// extra memory at boot and `canvas_count()` says how many slots there are. It used to be thirty-two, written in the
// header, and both the number of controls a page could have and the number of children one control could hold were
// that same number (docs/75, docs/90).
void test_the_table_of_canvases_is_what_the_memory_holds(void) {
  fresh_view();
  TEST_ASSERT_GREATER_THAN_MESSAGE(32, kernel::ui::canvas_count(),
                                   "the table is the extra memory's and not 32");
  // **A hundred and fifty controls on one page**: two hundred slots asked for and every one of them made, which is
  // six times what the old table held.
  int16_t made[150];
  for (int i = 0; i < 150; ++i) {
    TEST_ASSERT_TRUE(ui::create(8, 8, 0, false, made[i]));
    TEST_ASSERT_TRUE(made[i] >= 0);
  }
  // And every one of them is a child of the view: the list of children has no length of its own any more.
  for (int i = 0; i < 150; ++i) {
    TEST_ASSERT_EQUAL_INT(0, ui::parent_of(made[i]));
    TEST_ASSERT_NOT_NULL(ui::at(made[i]));
  }
  for (int i = 0; i < 150; ++i) ui::release(made[i]);
}

// **And it grows when it fills, and goes down again when the page leaves** (0.193.0, the owner: *«ControlsUI? I do not want a limit, let everything be
// dynamic»*): the table is born with `kFirstSlots` slots and what a bigger page asks of it is paid by that page and not by all the others; when
// the app leaves, the table goes back to what it was born with. **What cannot happen is that growing loses a control**: the block moves, and the
// canvases of before have to keep being the same (docs/75, docs/90).
void test_the_table_of_canvases_grows_and_comes_back_down(void) {
  fresh_view();
  const uint16_t born = kernel::ui::canvas_count();
  TEST_ASSERT_EQUAL_UINT16_MESSAGE(256, born, "the table is born with the page of the home, not with half a megabyte");
  // A page with one control more than the table holds: the table has to grow under it.
  const uint16_t wanted = born + 1;
  int16_t made[257];
  TEST_ASSERT_TRUE(wanted <= 257);
  for (uint16_t i = 1; i < wanted; ++i) {
    TEST_ASSERT_TRUE(ui::create(4, 4, 0, false, made[i]));
    TEST_ASSERT_EQUAL_UINT16(i, made[i]);
  }
  TEST_ASSERT_GREATER_THAN_MESSAGE(born, kernel::ui::canvas_count(), "the table grew instead of refusing the last control");
  // **And what there was before the change of size keeps being what it was**: the table moved, the slots did not.
  for (uint16_t i = 1; i < wanted; ++i) {
    TEST_ASSERT_NOT_NULL(ui::at(made[i]));
    TEST_ASSERT_EQUAL_INT(0, ui::parent_of(made[i]));
  }
  // The page goes and the view is made again: the table is back to what it was born with.
  fresh_view();
  TEST_ASSERT_EQUAL_UINT16_MESSAGE(born, kernel::ui::canvas_count(), "a page that is gone does not keep the slots it asked for");
}

// **A strip of tabs says "you are here" by taking the line away**: on two tones there is no bold and no colour,
// so the chosen tab is the one with nothing under it (docs/30, docs/90).
void test_a_strip_of_tabs_has_no_line_under_the_chosen_one() {
  fresh_view();
  int16_t strip = -1;
  TEST_ASSERT_TRUE(ui::create(300, 40, 0, false, strip));
  TEST_ASSERT_TRUE(ui::place(strip, 0, 0));
  const char* labels[3] = {"One", "Two", "Three"};

  // The second is the chosen one: the line of two pixels is under the first and under the third and it is not
  // under the second. No tab has the ring yet, which is the `lit` that says which one would answer.
  TEST_ASSERT_TRUE(ui::tabs_draw(strip, labels, 3, 2, 0, 0, 15, 1));
  TEST_ASSERT_EQUAL_UINT8(0, view_level(50, 39));
  TEST_ASSERT_EQUAL_UINT8(15, view_level(150, 39));
  TEST_ASSERT_EQUAL_UINT8(0, view_level(250, 39));
  // And the words are above the line **in the ink of the page**: each column has the ink of its word, and a strip
  // whose words came out in the colour of the paper would be a strip of five empty boxes (found by looking at the
  // dump of the showcase, 8/11). The box counted is inside the second column and away from the bookmark lines.
  int ink = 0;
  for (uint16_t y = 4; y < 36; ++y) {
    for (uint16_t x = 106; x < 194; ++x) {
      if (view_level(x, y) == 0) ++ink;
    }
  }
  TEST_ASSERT_GREATER_THAN_MESSAGE(10, ink, "the word of a tab is in ink");

  // Index 0 is "none chosen" and leaves the line whole, which is what a strip that has not been used yet says.
  TEST_ASSERT_TRUE(ui::tabs_draw(strip, labels, 3, 0, 0, 0, 15, 1));
  TEST_ASSERT_EQUAL_UINT8(0, view_level(150, 39));

  // **The tab that will answer is inverted** (0.99.0): the face of the third takes the ink, its word takes the
  // paper, and the two next to it stay as they were. It is the paper project's `TabStrip::draw()`, where
  // `lit = focused() || isPressed()` and the face of the lit tab is the colour of the text (docs/92).
  TEST_ASSERT_TRUE(ui::tabs_draw(strip, labels, 3, 1, 3, 0, 15, 1));
  TEST_ASSERT_EQUAL_UINT8(0, view_level(250, 4));   // the face of the third tab, in ink
  TEST_ASSERT_EQUAL_UINT8(15, view_level(50, 4));   // the first one, in paper
  TEST_ASSERT_EQUAL_UINT8(0, view_level(150, 39));   // the second keeps its line
  TEST_ASSERT_EQUAL_UINT8(15, view_level(50, 39));   // and the first is the chosen one: no line under it
  TEST_ASSERT_FALSE(ui::tabs_draw(strip, nullptr, 3, 2, 0, 0, 15, 1));
  ui::release(strip);
}

// **A button is the drawing of the paper project, number by number** (0.97.0): a box in the colour of its shadow with
// the face lifted **four pixels** off the bottom —the strip of box in sight under it is what makes it a key and not a
// rectangle—, a corner of fourteen, and **the chosen one inverted**: ink face, because the focus and the finger are one
// signal. With the finger on it the face slides down those four pixels and the strip under it is gone, so what is in
// sight at the top is paper: that half of "pressed" is what a bevel cannot say. A primary button wears a frame of three
// pixels on the face, and the frame walks with the face and does not stay on the box (docs/30, docs/90, docs/92).
void test_a_button_is_the_drawing_of_the_paper_project(void) {
  fresh_view();
  int16_t box = -1;
  TEST_ASSERT_TRUE(ui::create(200, 64, 0, false, box));
  TEST_ASSERT_TRUE(ui::place(box, 0, 0));

  // Up and not chosen: the face is paper and the four pixels of box under it are the shadow, of ink.
  TEST_ASSERT_TRUE(ui::button_draw(box, 15, 0, false, false));
  TEST_ASSERT_EQUAL_UINT8(0, view_level(100, 0));    // the frame of one pixel, on the top edge of the face
  TEST_ASSERT_EQUAL_UINT8(15, view_level(100, 1));   // the face, paper
  TEST_ASSERT_EQUAL_UINT8(15, view_level(100, 30));  // and paper all the way down the face
  TEST_ASSERT_EQUAL_UINT8(0, view_level(100, 59));   // the frame of the bottom edge of the face
  TEST_ASSERT_EQUAL_UINT8(0, view_level(100, 61));   // the strip of the shadow, the box under the face
  TEST_ASSERT_EQUAL_UINT8(0, view_level(100, 63));   // to the bottom edge of the box

  // **With the finger on it the face has gone down four pixels and it is ink**: paper above it and ink below, which is
  // the button pushed into the page.
  TEST_ASSERT_TRUE(ui::button_draw(box, 15, 0, true, false));
  TEST_ASSERT_EQUAL_UINT8(15, view_level(100, 2));   // paper where the frame was
  TEST_ASSERT_EQUAL_UINT8(15, view_level(100, 3));
  TEST_ASSERT_EQUAL_UINT8(0, view_level(100, 4));    // the ink face, four pixels down
  TEST_ASSERT_EQUAL_UINT8(0, view_level(100, 63));   // and ink to the bottom edge: there is no shadow while it is down

  // **The chosen one is inverted and has no strip**: the box and the face are both ink, so the whole button is ink.
  TEST_ASSERT_TRUE(ui::button_draw(box, 15, 0, false, true));
  TEST_ASSERT_EQUAL_UINT8(0, view_level(100, 0));
  TEST_ASSERT_EQUAL_UINT8(0, view_level(100, 30));
  TEST_ASSERT_EQUAL_UINT8(0, view_level(100, 63));

  // **A primary button is the one with a frame of three pixels**, on the face and not on the box.
  TEST_ASSERT_TRUE(ui::button_draw(box, 15, 0, false, false, true));
  TEST_ASSERT_EQUAL_UINT8(0, view_level(100, 0));
  TEST_ASSERT_EQUAL_UINT8(0, view_level(100, 1));
  TEST_ASSERT_EQUAL_UINT8(0, view_level(100, 2));
  TEST_ASSERT_EQUAL_UINT8(15, view_level(100, 3));   // the face starts here

  ui::release(box);
}

// **The dots of a page are a strip with the one you are on bigger**, and **a page with one page draws none**:
// one dot says nothing and it would cost a paint of the panel to say it (docs/30, docs/90).
void test_the_dots_of_a_page_draw_nothing_when_there_is_one_page() {
  fresh_view();
  int16_t strip = -1;
  TEST_ASSERT_TRUE(ui::create(100, 20, 0, false, strip));
  TEST_ASSERT_TRUE(ui::place(strip, 0, 0));

  TEST_ASSERT_TRUE(ui::dots_draw(strip, 1, 1, 0, 15));
  int none = 0;
  for (uint16_t y = 0; y < 20; ++y) {
    for (uint16_t x = 0; x < 100; ++x) {
      if (view_level(x, y) == 0) ++none;
    }
  }
  TEST_ASSERT_EQUAL_INT(0, none);

  // Three pages and the second one: three dots, the middle one bigger, and all of them in the middle of the
  // strip.
  ui::clear(15, nullptr);
  TEST_ASSERT_TRUE(ui::dots_draw(strip, 3, 2, 0, 15));
  TEST_ASSERT_EQUAL_UINT8(0, view_level(50, 10));
  TEST_ASSERT_EQUAL_UINT8(0, view_level(50, 5));   // the big one reaches higher than the others
  TEST_ASSERT_EQUAL_UINT8(15, view_level(2, 10));  // and the strip is not painted from edge to edge
  ui::release(strip);
}

// **The strip is the one of the paper project, pixel for pixel** (0.112.0): a ball of **19** pixels for the pages
// that are not open, drawn as a ring of **two** pixels of ink with paper inside, a ball of **25** for the one being
// read —solid, and the room of every ball so the strip does not move—, an air of **7** between two of them, the **rod**
// of three pixels that threads them and is seen only in the air, and the air of **12** pixels the strip leaves under
// itself so it does not hug the edge. The box the design asks for is 25 + 12 = 37 pixels, and this is the copy of the
// numbers the owner settled on in the project of the paper (docs/30, docs/92 §27).
void test_the_dots_of_a_page_are_the_strip_of_the_paper_project(void) {
  fresh_view();
  int16_t strip = -1;
  TEST_ASSERT_TRUE(ui::create(200, 37, 0, false, strip));
  TEST_ASSERT_TRUE(ui::place(strip, 0, 0));

  // Three pages and the second one: slots of 25 and an air of 7 make a step of 32, the strip is 89 wide and it is
  // centred, so the centres of the balls are at 67, 99 and 131, and the row of the centres is 12 —the top of the box,
  // with the twelve pixels of air under it.
  TEST_ASSERT_TRUE(ui::dots_draw(strip, 3, 2, 0, 15));

  // The page that is read: a solid disc of 25 pixels, ink from its top row to its bottom one.
  TEST_ASSERT_EQUAL_UINT8(0, view_level(99, 12));
  TEST_ASSERT_EQUAL_UINT8(0, view_level(99, 0));    // its first row
  TEST_ASSERT_EQUAL_UINT8(0, view_level(99, 24));   // and its last one
  // The others: a ring of 19 pixels with two of ink and paper inside, which is the whole difference between a ring and
  // a ball.
  TEST_ASSERT_EQUAL_UINT8(0, view_level(67, 3));                     // the top of the ring
  TEST_ASSERT_EQUAL_UINT8(0, view_level(58, 12));                    // its left edge, at the row of the centres
  TEST_ASSERT_EQUAL_UINT8(0, view_level(59, 12));                    // the second pixel of ink
  TEST_ASSERT_EQUAL_UINT8(15, view_level(60, 12));                   // and the paper inside it
  TEST_ASSERT_EQUAL_UINT8(15, view_level(67, 12));                   // the middle of the ring
  // **The rod**, three pixels thick, in the air between two balls.
  TEST_ASSERT_EQUAL_UINT8(0, view_level(83, 11));
  TEST_ASSERT_EQUAL_UINT8(0, view_level(83, 12));
  TEST_ASSERT_EQUAL_UINT8(0, view_level(83, 13));
  TEST_ASSERT_EQUAL_UINT8(15, view_level(83, 10));
  TEST_ASSERT_EQUAL_UINT8(15, view_level(83, 14));
  // **And the air under the strip**: the box is thirty-seven pixels and the strip ends at twenty-four.
  TEST_ASSERT_EQUAL_UINT8(15, view_level(99, 25));
  TEST_ASSERT_EQUAL_UINT8(15, view_level(99, 36));
  // Nothing is painted outside the strip.
  TEST_ASSERT_EQUAL_UINT8(15, view_level(2, 12));
  TEST_ASSERT_EQUAL_UINT8(15, view_level(197, 12));
  ui::release(strip);
}

// **More pages than fit are a window and not a strip running off the edge** (0.94.1): forty pages in a strip used to be
// drawn from outside the box, so the counter left the glass on both sides. It shows the balls that fit and the window of
// them that holds the open page, and the open one is still the solid ball of the strip (docs/30, docs/90).
//
// **And a box too narrow for the level marks keeps this plain window** (0.139.0): the three balls of "there are more"
// take sixty-eight pixels at each end, and two hundred do not hold them, so the strip says "many" with the window and
// nothing else (docs/30).
void test_the_dots_of_a_page_keep_the_open_one_inside_a_narrow_strip(void) {
  fresh_view();
  int16_t strip = -1;
  TEST_ASSERT_TRUE(ui::create(200, 37, 0, false, strip));
  TEST_ASSERT_TRUE(ui::place(strip, 0, 0));
  // Six balls of a step of 32 fit in two hundred pixels: the window of the thirty-seventh page is 34..39 and the open
  // one is the fourth of them, at a hundred and fifteen.
  TEST_ASSERT_TRUE(ui::dots_draw(strip, 40, 37, 0, 15));
  TEST_ASSERT_EQUAL_UINT8(0, view_level(115, 12));   // the open page, solid
  TEST_ASSERT_EQUAL_UINT8(0, view_level(115, 0));    // from its first row to its last one
  TEST_ASSERT_EQUAL_UINT8(15, view_level(83, 12));   // its neighbour, a ring
  // The two ends of the window are inside the box.
  TEST_ASSERT_EQUAL_UINT8(15, view_level(0, 12));
  TEST_ASSERT_EQUAL_UINT8(0, view_level(19, 3));
  TEST_ASSERT_EQUAL_UINT8(0, view_level(179, 3));
  TEST_ASSERT_EQUAL_UINT8(15, view_level(199, 12));

  // **The first page is the first ball of the window and the last one the last**: the window moves to the ends instead
  // of hanging out of them.
  ui::clear(15, nullptr);
  TEST_ASSERT_TRUE(ui::dots_draw(strip, 40, 1, 0, 15));
  TEST_ASSERT_EQUAL_UINT8(0, view_level(19, 12));    // the first page, solid, in the first slot
  TEST_ASSERT_EQUAL_UINT8(15, view_level(51, 12));   // the second one, a ring
  ui::release(strip);
}

// **A strip that cannot show every page closes its window with three balls that get smaller** (0.139.0): it is the
// drawing of the paginator of the paper project —«a line with level marks»—, and it is what says that there are
// many more pages than balls. Beside the ball of 25 the marks are **16, 12 and 8** pixels (2/3, 1/2 and 1/3 of it),
// separated by **8** (a third) and **16** from the strip (two thirds), which is the foot of the paper (`FOOT_TRAIL`,
// 8, 6 and 4 beside a ball of 12) with the ball of this strip. Forty pages in five hundred and forty pixels: seventeen
// balls would fit, so the window takes twelve and the marks of both ends, and it is 377 wide, centred, with the first
// centre at 93 and the open page (the twentieth) at 285.
void test_the_dots_of_a_page_say_that_there_are_more_with_marks(void) {
  fresh_view();
  int16_t strip = -1;
  TEST_ASSERT_TRUE(ui::create(540, 37, 0, false, strip));
  TEST_ASSERT_TRUE(ui::place(strip, 0, 0));
  TEST_ASSERT_TRUE(ui::dots_draw(strip, 40, 20, 0, 15));

  // The page that is read: the twelfth ball of the window is the seventh, solid, from its first row to its last one.
  TEST_ASSERT_EQUAL_UINT8(0, view_level(285, 12));
  TEST_ASSERT_EQUAL_UINT8(0, view_level(285, 0));
  TEST_ASSERT_EQUAL_UINT8(0, view_level(285, 24));
  // And its neighbour is a ring of 19 with paper inside it.
  TEST_ASSERT_EQUAL_UINT8(0, view_level(253, 3));
  TEST_ASSERT_EQUAL_UINT8(15, view_level(253, 12));

  // **The marks of the left end**, big to small, each one a ball of the strip at 16, 12 and 8 pixels: the middle row of
  // each one is ink, and the eight pixels of air between two of them are paper.
  TEST_ASSERT_EQUAL_UINT8(0, view_level(57, 12));
  TEST_ASSERT_EQUAL_UINT8(0, view_level(35, 12));
  TEST_ASSERT_EQUAL_UINT8(0, view_level(17, 12));
  TEST_ASSERT_EQUAL_UINT8(15, view_level(45, 12));
  TEST_ASSERT_EQUAL_UINT8(15, view_level(25, 12));
  // **And the three of the right end**, where the window does not reach the fortieth page either.
  TEST_ASSERT_EQUAL_UINT8(0, view_level(481, 12));
  TEST_ASSERT_EQUAL_UINT8(0, view_level(503, 12));
  TEST_ASSERT_EQUAL_UINT8(0, view_level(521, 12));
  TEST_ASSERT_EQUAL_UINT8(15, view_level(493, 12));
  TEST_ASSERT_EQUAL_UINT8(15, view_level(513, 12));
  // The whole drawing is inside its box.
  TEST_ASSERT_EQUAL_UINT8(15, view_level(0, 12));
  TEST_ASSERT_EQUAL_UINT8(15, view_level(530, 12));
  TEST_ASSERT_EQUAL_UINT8(15, view_level(539, 12));

  // **On the first page there is nothing before the window**, so the left end has no marks and the right one does.
  ui::clear(15, nullptr);
  TEST_ASSERT_TRUE(ui::dots_draw(strip, 40, 1, 0, 15));
  TEST_ASSERT_EQUAL_UINT8(15, view_level(17, 12));
  TEST_ASSERT_EQUAL_UINT8(15, view_level(57, 12));
  TEST_ASSERT_EQUAL_UINT8(0, view_level(521, 12));

  // **And a strip that holds every page draws no marks at all**: seventeen balls of a step of 32 are 537 of the 540
  // pixels, so the strip starts at 1 and its last ball ends at 537 —nothing is painted after it, and there is no mark
  // before it either.
  ui::clear(15, nullptr);
  TEST_ASSERT_TRUE(ui::dots_draw(strip, 17, 17, 0, 15));
  TEST_ASSERT_EQUAL_UINT8(0, view_level(525, 12));
  TEST_ASSERT_EQUAL_UINT8(0, view_level(537, 12));
  TEST_ASSERT_EQUAL_UINT8(15, view_level(538, 12));
  TEST_ASSERT_EQUAL_UINT8(15, view_level(539, 12));
  TEST_ASSERT_EQUAL_UINT8(15, view_level(3, 12));
  ui::release(strip);
}

// **A chapter of a book has more than two hundred and fifty-five pages** (0.138.0, docs/46 C5): the strip counted them
// in a byte and it refused more than thirty-two, so a chapter of a book was a counter that either wrapped or did not
// take the number at all. It takes up to the five hundred and twelve of the paper project now, and the window is the same
// window.
void test_the_dots_of_a_page_count_the_pages_of_a_chapter() {
  fresh_view();
  int16_t strip = -1;
  TEST_ASSERT_TRUE(ui::create(200, 37, 0, false, strip));
  TEST_ASSERT_TRUE(ui::place(strip, 0, 0));
  // **Three hundred pages and the two hundred and fiftieth one**: six balls fit a step of 32 in two hundred pixels, the
  // window is 247..252 and the open one is the fourth of them, at a hundred and fifteen.
  TEST_ASSERT_TRUE(ui::dots_draw(strip, 300, 250, 0, 15));
  TEST_ASSERT_EQUAL_UINT8(0, view_level(115, 12));   // the open page, solid
  TEST_ASSERT_EQUAL_UINT8(0, view_level(115, 0));    // from its first row to its last one
  TEST_ASSERT_EQUAL_UINT8(15, view_level(147, 12));  // its neighbour, a ring with paper inside it
  // And the whole strip is inside its box, which is the thing a byte that wrapped would have broken.
  TEST_ASSERT_EQUAL_UINT8(15, view_level(0, 12));
  TEST_ASSERT_EQUAL_UINT8(15, view_level(199, 12));
  ui::release(strip);
}

// **A list measures its pages once and both the app and the drawing ask the same question**: a list that fits
// takes no footer and says nothing about pages, and one that does not takes the band and counts the rows again
// in what is left (docs/30, docs/90).
void test_a_list_measures_its_pages_with_one_arithmetic() {
  // Four rows of fifty in two hundred of height and four items: they fit, so there is one page and no footer.
  ui::ListPage fits = ui::list_page_of(200, 50, 4);
  TEST_ASSERT_EQUAL_UINT8(4, fits.rows);
  TEST_ASSERT_EQUAL_UINT8(1, fits.pages);

  // Twelve items: three pages of four are not enough once the footer of forty-one pixels is taken, so a page holds
  // three rows and the list has four pages.
  ui::ListPage long_list = ui::list_page_of(200, 50, 12);
  TEST_ASSERT_EQUAL_UINT8(3, long_list.rows);
  TEST_ASSERT_EQUAL_UINT8(4, long_list.pages);

  // Nothing to say is no page at all, and a row that does not fit in the frame is not a row.
  ui::ListPage empty = ui::list_page_of(200, 50, 0);
  TEST_ASSERT_EQUAL_UINT8(0, empty.pages);
  ui::ListPage tiny = ui::list_page_of(40, 50, 9);
  TEST_ASSERT_EQUAL_UINT8(0, tiny.pages);
}

// **A list draws the rows of one page, the chosen row inverted, and the band that says which page it is**: the
// band is the line of the footer and the paginator in it, and **no row is drawn under it** (docs/30, docs/90).
//
// **And the band sits under the last row and not at the bottom of the box** (0.174.2): a box with more room than the
// page uses left the air between the last row and its paginator, which is what the owner saw as a pager that takes a lot
// of space —*«in the lower part have you put a pager? why does it take so much space»*—. The row count of the page is what says
// where the last row ends, and the paper that is left is under the foot, where a page ends (docs/30).
void test_a_list_draws_one_page_and_says_which_one_it_is() {
  fresh_view();
  int16_t list = -1;
  TEST_ASSERT_TRUE(ui::create(300, 200, 0, false, list));
  TEST_ASSERT_TRUE(ui::place(list, 0, 0));
  const char* titles[3] = {"One", "Two", "Three"};
  const char* details[3] = {"1", "2", "3"};

  // **Three rows of fifty in a box of two hundred**: the box holds three rows and the band of the foot is the box the
  // paginator is designed in, plus the line and its air —forty-one— so the foot goes at 150 and the air under it is the
  // box's (0.176.0).
  TEST_ASSERT_TRUE(ui::list_draw(list, 3, 3, 1, 4, 2, titles, details, nullptr, 50, 0, 8, 15, 2, true, false));
  // The second row of the page is the chosen one and it is inverted: ink where the others are paper.
  TEST_ASSERT_EQUAL_UINT8(15, view_level(290, 25));
  TEST_ASSERT_EQUAL_UINT8(0, view_level(290, 75));
  // **The band of the footer is the bottom of the box and not under the last row** (0.183.2): forty-one pixels —the
  // thirty-seven of the strip and the four of the rule and its air— so the rule that closes the rows is at 159 and the
  // nine pixels between the third row and it are the paper the box has left (docs/30, docs/90).
  TEST_ASSERT_EQUAL_UINT8(8, view_level(150, 159));
  TEST_ASSERT_EQUAL_UINT8(15, view_level(4, 154));
  // The paginator is in the band and it is ink: the ball of the page that is read is a disc in the middle.
  int ink = 0;
  for (uint16_t y = 160; y < 200; ++y) {
    for (uint16_t x = 0; x < 300; ++x) {
      if (view_level(x, y) == 0) ++ink;
    }
  }
  TEST_ASSERT_GREATER_THAN(0, ink);

  // **One page is no band at all**: the list fills with rows and there is nothing under them.
  TEST_ASSERT_TRUE(ui::list_draw(list, 3, 3, 1, 1, 0, titles, details, nullptr, 50, 0, 8, 15, 2, false, false));
  TEST_ASSERT_EQUAL_UINT8(15, view_level(150, 180));
  ui::release(list);
}

// **The paginator of the foot is the one of `ui.dots`** (0.174.2): the same drawing in a smaller ball —the balls threaded
// on a rod, the page that is read solid and bigger, the others a ring— instead of four private dots that were a second
// copy of the same idea and the small one. The case measures the two shapes a person reads: a solid disc where the strip
// is and paper inside the ring of the other page (docs/30, docs/92).
void test_the_foot_of_a_list_is_the_paginator_of_the_system() {
  fresh_view();
  int16_t list = -1;
  TEST_ASSERT_TRUE(ui::create(300, 200, 0, false, list));
  TEST_ASSERT_TRUE(ui::place(list, 0, 0));
  const char* titles[2] = {"One", "Two"};
  const char* details[2] = {"1", "2"};
  // **The foot's band is the last rows of the box** (0.183.2): two rows of fifty leave a hundred of paper under them, and
  // the paginator sits at the bottom edge and not under the second row —the leftover above the dots is the room of the
  // page, and a paginator that walks up the control leaves the list looking shorter than it is (docs/30, docs/90)—.
  // The band is the design's —the line, three of air and the box of thirty-seven—, so it begins at `200 - 41` = 159.
  TEST_ASSERT_TRUE(ui::list_draw(list, 2, 2, 1, 3, 0, titles, details, nullptr, 50, 0, 8, 15, 2, false, false));
  const uint16_t band_y = static_cast<uint16_t>(200 - 41);
  // **And the paper the rows did not use is the list's and not a hole** (0.183.2): the row of the middle of the box, under
  // the second row and above the band, is background.
  TEST_ASSERT_EQUAL_UINT8(15, view_level(150, 130));
  // **The ball of the page that is read is a disc of ink** in the middle of the band: the row of its centre is solid
  // across the ball.
  const uint16_t middle = static_cast<uint16_t>(band_y + 4 + 10);
  int solid = 0;
  for (uint16_t x = 120; x < 180; ++x) {
    if (view_level(x, middle) == 0) ++solid;
  }
  TEST_ASSERT_GREATER_THAN_MESSAGE(10, solid, "there is no solid ball in the foot of the list");
  // **And the second page is a ring and not a disc**, which is the other number the design settles: a ball of fifteen
  // with a ring of one means its middle is paper and its edge is ink.
  bool ring_found = false;
  for (uint16_t x = 150; x < 250; ++x) {
    for (uint16_t y = band_y; y < 200; ++y) {
      if (view_level(x, y) != 0) continue;
      // An ink pixel with paper on both sides of the same row is the wall of a ring: a disc has ink after ink.
      if (x + 1 < 300 && view_level(static_cast<uint16_t>(x + 1), y) == 15 &&
          view_level(static_cast<uint16_t>(x + 2), y) == 0) {
        ring_found = true;
      }
    }
  }
  TEST_ASSERT_TRUE_MESSAGE(ring_found, "the page that is not open is a disc and not a ring");
  ui::release(list);
}

// **The quality the system lives on is not a free clean** (0.88.18): `glr16` and `gld16` are what an app presents with,
// what the bar repaints a box with and what the band of the keyboard is washed with, and they are chosen **because they
// do not blink** —the rule of this project is that nothing that flickers reaches the glass—. A waveform that does not
// blink does not take the page back either: it lands close to the level and not on it, so a share of the page before
// stays; it neither adds dirt nor takes away what a quick pass left. **The emulator said the opposite until now**, and
// with that the one choice this system takes everywhere was free here —a page that never gets dirty no matter how many
// times it is painted—, which is the one thing an emulator must not say (docs/85, docs/92).
void test_a_gld16_leaves_a_trace_and_a_gc16_takes_it_away(void) {
  fresh_view();
  TEST_ASSERT_TRUE(glass().set_ink(true));
  // A black square with the quick quality, and white over it with `gld16`, which does not blink.
  TEST_ASSERT_TRUE(ui::canvas_fill_rect(0, 10, 10, 40, 40, 0, "du"));
  TEST_ASSERT_TRUE(ui::present());
  wait_ms(150);
  TEST_ASSERT_TRUE(ui::canvas_fill_rect(0, 10, 10, 40, 40, 15, "gld16"));
  TEST_ASSERT_TRUE(ui::present());
  // **A reduced quality takes its 450 ms and does not put a frame in between**: no blink, so there is nothing to see
  // until it lands (docs/85).
  wait_ms(500);
  const uint8_t left = glass().shown_at(20, 20);
  TEST_ASSERT_LESS_THAN_MESSAGE(15, left, "a gld16 left the page before it exactly as it was");
  TEST_ASSERT_GREATER_THAN_MESSAGE(9, left, "the trace of a gld16 is as dark as the one of a du");
  // **And the dirt of the quick pass before is still there**: the everyday quality adds none and takes none away.
  TEST_ASSERT_TRUE_MESSAGE(glass().dirt_at(20, 20) > 0, "the dirt of the quick pass before was lost");

  // **A `gc16` takes the trace all the way to the page**, because that is the whole difference between the two.
  TEST_ASSERT_TRUE(ui::canvas_fill_rect(0, 10, 10, 40, 40, 15, "gc16"));
  TEST_ASSERT_TRUE(ui::present());
  wait_ms(500);
  TEST_ASSERT_EQUAL_UINT8(15, glass().shown_at(20, 20));
  TEST_ASSERT_EQUAL_UINT8(0, glass().dirt_at(20, 20));
}

// **The panel can be looked at without what it leaves behind** (`--ink-clean`): the ink keeps its times, its blinks and the
// bus, but every paint lands on the level asked for, with no trace of the page before, no dirt and no grain (docs/85).
static void test_ink_clean_lands_on_the_level_without_dirt_or_grain(void) {
  fresh_view();
  TEST_ASSERT_TRUE(glass().set_ink(true));
  const emu::Options before = emu::options();
  emu::Options opts = before;
  opts.ink_clean = true;
  emu::set_options(opts);
  // Black with `du`, then white with `gld16`: the two passes that normally leave dirt and a trace.
  TEST_ASSERT_TRUE(ui::canvas_fill_rect(0, 10, 10, 40, 40, 0, "du"));
  TEST_ASSERT_TRUE(ui::present());
  wait_ms(150);
  TEST_ASSERT_EQUAL_UINT8(0, glass().shown_at(20, 20));
  TEST_ASSERT_EQUAL_UINT8(0, glass().dirt_at(20, 20));
  TEST_ASSERT_EQUAL_UINT32(0, glass().ink_errors());
  TEST_ASSERT_TRUE(ui::canvas_fill_rect(0, 10, 10, 40, 40, 15, "gld16"));
  TEST_ASSERT_TRUE(ui::present());
  wait_ms(500);
  TEST_ASSERT_EQUAL_UINT8(15, glass().shown_at(20, 20));
  TEST_ASSERT_EQUAL_UINT8(0, glass().dirt_at(20, 20));
  TEST_ASSERT_EQUAL_UINT32(0, glass().ink_errors());
  // A quality that blinks goes through the settle path and lands clean too, and it still costs its time.
  TEST_ASSERT_TRUE(ui::canvas_fill_rect(0, 10, 10, 40, 40, 0, "gl16"));
  TEST_ASSERT_TRUE(ui::present());
  TEST_ASSERT_FALSE_MESSAGE(ui::idle(), "the clean ink still takes the time of its quality");
  wait_ms(500);
  TEST_ASSERT_EQUAL_UINT8(0, glass().shown_at(20, 20));
  TEST_ASSERT_EQUAL_UINT8(0, glass().dirt_at(20, 20));
  TEST_ASSERT_EQUAL_UINT32(0, glass().ink_errors());
  TEST_ASSERT_TRUE(glass().set_ink(false));
  emu::set_options(before);
}

// **The keyboards are children of one parent and are chosen by name** (0.93.0): the parent has the band, the finger, the
// dial and the face; each child says its id and its rows. The list is what `cfg keyboard` prints, and a name that is not
// one of the children is refused instead of silently selecting another (docs/30, docs/70, docs/90).
void test_the_keyboards_are_children_of_one_parent_and_are_chosen_by_name() {
  // **And the fourth is the letter written by hand** (0.192.71): the band that is not a grid of keys but two surfaces and a line.
  TEST_ASSERT_EQUAL_UINT8(4, ui::keyboard_count());
  TEST_ASSERT_EQUAL_STRING("qwerty", ui::keyboard_at(0));
  TEST_ASSERT_EQUAL_STRING("azerty", ui::keyboard_at(1));
  // **And the third is the cable** (0.189.21): a band that is not there and a port that is claimed.
  TEST_ASSERT_EQUAL_STRING("serial", ui::keyboard_at(2));
  TEST_ASSERT_EQUAL_STRING("handwrite", ui::keyboard_at(3));
  TEST_ASSERT_NULL(ui::keyboard_at(4));
  TEST_ASSERT_EQUAL_STRING("qwerty", ui::keyboard_current());
  TEST_ASSERT_TRUE(ui::keyboard_select("azerty"));
  TEST_ASSERT_EQUAL_STRING("azerty", ui::keyboard_current());
  TEST_ASSERT_FALSE(ui::keyboard_select("dvorak"));
  TEST_ASSERT_EQUAL_STRING("azerty", ui::keyboard_current());
  TEST_ASSERT_TRUE(ui::keyboard_select("qwerty"));
  TEST_ASSERT_EQUAL_STRING("qwerty", ui::keyboard_current());
  // **The one of the cable is chosen like the others and leaves nothing on the screen**: it is not a band, so it takes no row.
  TEST_ASSERT_TRUE(ui::keyboard_select("serial"));
  TEST_ASSERT_EQUAL_STRING("serial", ui::keyboard_current());
  TEST_ASSERT_FALSE(ui::keyboard_is_the_wire());
  TEST_ASSERT_EQUAL_UINT16(0, ui::keyboard_height());
  TEST_ASSERT_TRUE(ui::keyboard_select("qwerty"));
}

// **The caret is a block on the glass and never outside it**: an empty box has the bar at the left of the inside,
// without the caret the box is paper again, and a text longer than the frame is a **window** that keeps the caret
// where the next letter goes (docs/30, docs/90).
void test_a_textbox_keeps_the_caret_on_the_glass() {
  fresh_view();
  int16_t box = -1;
  TEST_ASSERT_TRUE(ui::create(200, 40, 0, false, box));
  TEST_ASSERT_TRUE(ui::place(box, 0, 0));
  // Two pixels of border and six of padding on each side: a hundred and eighty-four pixels of inside.
  TEST_ASSERT_EQUAL_UINT16(184, ui::textbox_inside(box, 2));

  // An empty box with the caret: a block of the width of a letter at the left of the inside, as tall as a line of the
  // face. **Since 0.92.0 it is a block and not the three-pixel hairline it was**: an empty box had a bar nobody saw.
  TEST_ASSERT_TRUE(ui::textbox_draw(box, "", 0, true, false, 0, 15, 0, 2));
  TEST_ASSERT_EQUAL_UINT8(0, view_level(9, 14));
  TEST_ASSERT_EQUAL_UINT8(0, view_level(9, 25));
  TEST_ASSERT_EQUAL_UINT8(15, view_level(9, 30));  // the inside, below the line
  TEST_ASSERT_EQUAL_UINT8(15, view_level(60, 20)); // and nothing else is drawn
  int caret_columns = 0;
  for (uint16_t x = 8; x < 60; ++x) {
    bool solid = true;
    for (uint16_t y = 14; y <= 25; ++y) {
      if (view_level(x, y) != 0) {
        solid = false;
        break;
      }
    }
    if (solid) ++caret_columns;
  }
  TEST_ASSERT_GREATER_THAN_MESSAGE(6, caret_columns, "the caret at the end of the text is still a hairline");

  // **Without the caret the box is paper**: the system blinks it, and this is the other half of the blink.
  TEST_ASSERT_TRUE(ui::textbox_draw(box, "", 0, false, false, 0, 15, 0, 2));
  TEST_ASSERT_EQUAL_UINT8(15, view_level(9, 14));

  // **And the cursor is the turned cell and not a painted blot** (0.179.37): the same box with the block and without it has
  // **exactly the opposite levels** in the cell of the caret, letter included, which is what `draw_invert` is —the
  // primitive the selected cells of this system already use— and what keeps the shape of the letter a person is about to
  // type over. A caret painted as a rectangle of ink with the letter in paper could not promise this, and its off phase
  // was a box with a hole where that letter goes.
  static uint8_t with_caret[64 * 64];
  uint16_t caret_x = 0;
  uint16_t caret_y = 0;
  uint16_t caret_w = 0;
  uint16_t caret_h = 0;
  // **Every drawing comes out of the paper** (0.179.43): a blink of this system invalidates the box of the caret and the control paints
  // its paper again —a box drawn twice on the canvas of before would keep the ink of the block under the second paint, which
  // is not what the glass ever sees— (docs/30, docs/90).
  TEST_ASSERT_TRUE(ui::invalidate(box));
  TEST_ASSERT_TRUE(ui::textbox_draw(box, "abc", 1, true, false, 0, 15, 0, 2));
  TEST_ASSERT_TRUE(ui::textbox_caret_box(box, caret_x, caret_y, caret_w, caret_h));
  TEST_ASSERT_GREATER_THAN_MESSAGE(0, caret_w, "the caret of a box of text has no box to repaint");
  TEST_ASSERT_LESS_OR_EQUAL_UINT16(40, caret_w);
  TEST_ASSERT_LESS_OR_EQUAL_UINT16(24, caret_h);
  for (uint16_t y = 0; y < caret_h; ++y) {
    for (uint16_t x = 0; x < caret_w; ++x) {
      with_caret[y * caret_w + x] = view_level(static_cast<uint16_t>(caret_x + x), static_cast<uint16_t>(caret_y + y));
    }
  }
  // **The block off is the same cell the other way up**, and the letter of the cursor is on the glass: the hole the
  // rectangle of ink left —the head stops at the cursor and the rest starts after it, so only the block ever drew that
  // letter— is what this half of the case measures.
  TEST_ASSERT_TRUE(ui::invalidate(box));
  TEST_ASSERT_TRUE(ui::textbox_draw(box, "abc", 1, false, false, 0, 15, 0, 2));
  int ink_of_the_letter = 0;
  int ink_of_the_block = 0;
  for (uint16_t y = 0; y < caret_h; ++y) {
    for (uint16_t x = 0; x < caret_w; ++x) {
      const uint8_t off = view_level(static_cast<uint16_t>(caret_x + x), static_cast<uint16_t>(caret_y + y));
      const uint8_t on = with_caret[y * caret_w + x];
      char why[160];
      snprintf(why, sizeof(why),
               "the cell of the caret is not the cell turned over: %u,%u of the box %u,%u %ux%u, off %u on %u",
               static_cast<unsigned>(caret_x + x), static_cast<unsigned>(caret_y + y), static_cast<unsigned>(caret_x),
               static_cast<unsigned>(caret_y), static_cast<unsigned>(caret_w), static_cast<unsigned>(caret_h),
               static_cast<unsigned>(off), static_cast<unsigned>(on));
      TEST_ASSERT_EQUAL_UINT8_MESSAGE(static_cast<uint8_t>(15 - off), on, why);
      if (off == 0) ++ink_of_the_letter;
      if (on == 0) ++ink_of_the_block;
    }
  }
  TEST_ASSERT_GREATER_THAN_MESSAGE(0, ink_of_the_letter, "the letter under the cursor is not on the glass with the block off");
  TEST_ASSERT_GREATER_THAN_MESSAGE(0, ink_of_the_block, "the cell of the caret came out with no ink in it");

  // **A text that fits is not a window that slides** (27/12/2026): the damage of a key is the cells around the caret
  // while the line has room, and the whole box from the letter that takes the front of the text away —a line that
  // slides under the cells of one letter leaves the letters it dropped on the glass, which is the owner's
  // *«no ho fa amb tota la caixa de text, només amb les últimes lletres i queda raro»* (docs/30, docs/90).
  TEST_ASSERT_TRUE(ui::textbox_draw(box, "abc", 3, true, false, 0, 15, 0, 2));
  TEST_ASSERT_FALSE_MESSAGE(ui::textbox_window_is_full(box), "a box with room for its text has no window to slide");
  // **A text longer than the frame with the caret at its end**: the caret ends up against the right side of the
  // inside and not past the border, which is the whole point of the window.
  TEST_ASSERT_TRUE(ui::textbox_draw(box, "ABCDEFGHIJKLMNOPQRSTUVWXYZ", 26, true, false, 0, 15, 0, 2));
  TEST_ASSERT_TRUE_MESSAGE(ui::textbox_window_is_full(box),
                           "a box whose text has lost its front must mark the whole box for a key");
  int32_t widest = -1;
  // **The frame of the box is a solid column of ink too**, so the scan stays inside it: what is looked for is the caret.
  for (uint16_t x = 12; x < 198; ++x) {
    bool solid = true;
    for (uint16_t y = 14; y <= 25; ++y) {
      if (view_level(x, y) != 0) {
        solid = false;
        break;
      }
    }
    if (solid) widest = x;
  }
  TEST_ASSERT_GREATER_THAN(100, widest);   // the window pushed it to the end
  // **The border of the box is not the text**: the last column the text may touch is the one before the frame.
  TEST_ASSERT_LESS_THAN(198, widest);

  // **The text that fits whole is drawn whole** (0.87.0): with the caret at the end and a text shorter than the window,
  // what is before the caret is the whole text and it has to be seen from the left edge. Up to 0.86.1 the box drew
  // "what is left after the caret" starting at the beginning of the window and the piece in front was never drawn, so a
  // path of twenty-two characters came out cut with the caret alone on the right (found in the graphical editor, 4/11,
  // docs/90).
  int16_t wide = -1;
  TEST_ASSERT_TRUE(ui::create(400, 40, 0, false, wide));
  TEST_ASSERT_TRUE(ui::place(wide, 0, 60));
  TEST_ASSERT_TRUE(ui::textbox_draw(wide, "/data/editor/note.txt", 22, true, false, 0, 15, 0, 2));
  // The first letter is an `l` of ink at the left of the inside, and the last `t` is before the caret, at six
  // pixels a letter of a face of bits.
  bool first_letter = false;
  for (uint16_t x = 8; x < 20 && !first_letter; ++x) {
    for (uint16_t y = 74; y < 86 && !first_letter; ++y) {
      if (view_level(x, y) == 0) first_letter = true;
    }
  }
  TEST_ASSERT_TRUE_MESSAGE(first_letter, "the head of the text was not drawn");
  bool last_letter = false;
  for (uint16_t x = 8 + 21 * 12; x < 8 + 22 * 12 && !last_letter; ++x) {
    for (uint16_t y = 74; y < 86 && !last_letter; ++y) {
      if (view_level(x, y) == 0) last_letter = true;
    }
  }
  TEST_ASSERT_TRUE_MESSAGE(last_letter, "the tail of a text that fits was cut");
  ui::release(wide);

  // A colour that is not a level of this panel and a scale of nothing are refused, and the mask is drawn in the
  // place of the letters.
  TEST_ASSERT_FALSE(ui::textbox_draw(box, "x", 1, true, false, 16, 15, 0, 2));
  TEST_ASSERT_FALSE(ui::textbox_draw(box, "x", 1, true, false, 0, 16, 0, 2));
  TEST_ASSERT_FALSE(ui::textbox_draw(box, "x", 1, true, false, 0, 15, 16, 2));
  TEST_ASSERT_TRUE(ui::textbox_draw(box, "secret", 6, false, true, 0, 15, 0, 2));
  ui::release(box);
}

// **A text box under a card comes back when the card goes** (1.2.3): the hole is painted paper and the box is asked
// for the part that was covered, so its own draw is clipped to the hole and the caret it had is still the one it
// remembers (docs/30, docs/90).
void test_a_textbox_under_a_card_comes_back_when_the_card_goes() {
  fresh_view();
  int16_t box = -1;
  int16_t card = -1;
  TEST_ASSERT_TRUE(ui::create(200, 48, 0, true, box));
  TEST_ASSERT_TRUE(ui::place(box, 20, 20));
  TEST_ASSERT_TRUE(ui::textbox_draw(box, "under the card", 14, true, false, 0, 15, 0, 2));
  TEST_ASSERT_TRUE(ui::present());
  uint16_t caret_x = 0;
  uint16_t caret_y = 0;
  uint16_t caret_w = 0;
  uint16_t caret_h = 0;
  TEST_ASSERT_TRUE(ui::textbox_caret_box(box, caret_x, caret_y, caret_w, caret_h));
  uint8_t before[200 * 48];
  for (uint16_t y = 0; y < 48; ++y) {
    for (uint16_t x = 0; x < 200; ++x) before[y * 200 + x] = view_level(static_cast<uint16_t>(20 + x), static_cast<uint16_t>(20 + y));
  }
  TEST_ASSERT_TRUE(ui::create(120, 48, 0, true, card));
  TEST_ASSERT_TRUE(ui::place(card, 60, 20));
  TEST_ASSERT_TRUE(ui::canvas_fill_rect(card, 0, 0, 120, 48, 0, "du"));
  TEST_ASSERT_TRUE(ui::present());
  TEST_ASSERT_EQUAL_UINT8(0, view_level(70, 30));
  TEST_ASSERT_TRUE(ui::release(card));
  TEST_ASSERT_TRUE(ui::needs_draw(box));
  TEST_ASSERT_TRUE(ui::begin_draw(box));
  TEST_ASSERT_TRUE(ui::textbox_draw(box, "under the card", 14, true, false, 0, 15, 0, 2));
  TEST_ASSERT_TRUE(ui::end_draw(box));
  TEST_ASSERT_TRUE(ui::present());
  uint16_t after_x = 0;
  uint16_t after_y = 0;
  uint16_t after_w = 0;
  uint16_t after_h = 0;
  TEST_ASSERT_TRUE(ui::textbox_caret_box(box, after_x, after_y, after_w, after_h));
  TEST_ASSERT_EQUAL_UINT16(caret_x, after_x);
  TEST_ASSERT_EQUAL_UINT16(caret_y, after_y);
  TEST_ASSERT_EQUAL_UINT16(caret_w, after_w);
  TEST_ASSERT_EQUAL_UINT16(caret_h, after_h);
  for (uint16_t y = 0; y < 48; ++y) {
    for (uint16_t x = 0; x < 200; ++x) {
      TEST_ASSERT_EQUAL_UINT8_MESSAGE(before[y * 200 + x],
                                      view_level(static_cast<uint16_t>(20 + x), static_cast<uint16_t>(20 + y)),
                                      "the box under the card did not come back");
    }
  }
  ui::release(box);
  ui::present();
}

// **The cross of a box goes away when the field is written into, and erasing it is the clean pass** (0.184.0, the owner:
// *«it is not possible to press it when it is in editing mode, so better to hide it in that mode»*). A box hides its button
// while it is being written into, and hiding ink on this panel is **erasing** it: `du` paints and does not clean —it leaves
// the cross as a ghost, a command a person sees and cannot press— so the frame where the cross goes away asks for
// `gc16` once and the box is quick again from the next frame. The flag lives on the canvas, because it is that box's ink
// (docs/30, docs/50).
void test_the_cross_of_a_text_box_goes_away_with_the_clean_pass(void) {
  fresh_view();
  int16_t box = -1;
  TEST_ASSERT_TRUE(ui::create(300, 40, 0, false, box));
  TEST_ASSERT_TRUE(ui::place(box, 0, 120));
  uint16_t cross_x = 0;
  uint16_t cross_y = 0;
  uint16_t cross_w = 0;
  uint16_t cross_h = 0;
  TEST_ASSERT_TRUE(ui::textbox_clear_box(box, 2, cross_x, cross_y, cross_w, cross_h));
  // **The box as an app that is not writing into it paints it**: the cross is there and the frame is quick.
  TEST_ASSERT_TRUE(ui::textbox_draw(box, "hola", 4, false, false, 0, 15, 0, 2, true, 0));
  const uint16_t middle_x = static_cast<uint16_t>(cross_x + cross_w / 2);
  const uint16_t middle_y = static_cast<uint16_t>(cross_y + cross_h / 2);
  TEST_ASSERT_EQUAL_UINT8_MESSAGE(0, placed_level(box, middle_x, middle_y), "there is no cross in the box");
  TEST_ASSERT_EQUAL(hal::UpdateMode::kDu, ui::damage(0).mode);
  ui::present();
  // **And the same box while it is being written into**: the cross is not drawn, what is in the square goes back to paper
  // and the frame asks for the pass that cleans it off the glass.
  TEST_ASSERT_TRUE(ui::textbox_draw(box, "hola", 4, false, false, 0, 15, 0, 2, false, 0));
  TEST_ASSERT_EQUAL_UINT8_MESSAGE(15, placed_level(box, middle_x, middle_y), "the cross is still in the box");
  TEST_ASSERT_EQUAL_MESSAGE(hal::UpdateMode::kGc16, ui::damage(0).mode,
                            "the frame that takes the cross away is not the clean one");
  ui::present();
  // **And the frame after it is quick again**: the flag is the canvas's and it has already said the cross is gone.
  TEST_ASSERT_TRUE(ui::textbox_draw(box, "hola", 4, false, false, 0, 15, 0, 2, false, 0));
  TEST_ASSERT_EQUAL(hal::UpdateMode::kDu, ui::damage(0).mode);
  // **A box drawn with the button again paints the cross and is quick**: the button coming back is white paper under black
  // ink, which is what a quick pass is for.
  ui::present();
  TEST_ASSERT_TRUE(ui::textbox_draw(box, "hola", 4, false, false, 0, 15, 0, 2, true, 0));
  TEST_ASSERT_EQUAL_UINT8(0, placed_level(box, middle_x, middle_y));
  TEST_ASSERT_EQUAL(hal::UpdateMode::kDu, ui::damage(0).mode);
  ui::release(box);
}

// **A button with no edges is its mark, and it sinks by turning** (0.185.0, the owner: *«I want them to be UIButton, but without
// edges … and with an image/icon as content»*): a `framed` false key has no frame ring and no shadow —the paper of its page is
// its face— and its ink is the mark the kernel draws, so the corners of the box are paper and the middle of it is not. With the
// finger on it the face turns over, which is the press this system already gives a selected button: the middle is paper and the
// corners are ink. The six names are the set the panel of the bar uses —**and the house** of the page of the start,
// 0.189.139—, and a name that is not one of them is no mark at all (docs/30, docs/92).
void test_a_button_without_a_frame_is_its_mark_and_turns_over(void) {
  // **Onze marques des de la 0.190.219**: the padlock of the screen lock joined the seven of the system —the arrow, the cross, the
  // wheel, the circle that starts again, the switch, the moon and the house— and the three of the radio are there since the card that switches them
  // on, and the count is the one of the set and not a number of this file (docs/30, docs/45). **Thirteen since 0.192.26** (the pause and the
  // play of the three games) **and fifteen since 0.192.47**: the bucket and the brush of the drawing app are marks of this set and not
  // numbers of this file —**and sixteen since 1.1.46**, the plus of the agenda— (docs/30, docs/45, docs/92).
  // **And nineteen with the two of the chat** (27/12/2026): the robot that answers and the blank sheet of a new
  // conversation. The number had stayed at sixteen with the book of the diary already in the table (found here, while
  // this pair was added) (docs/30, docs/45, docs/92). **And twenty with the square of the stop** (29/12/2026), the key
  // of the chat that stops the model.
  TEST_ASSERT_EQUAL_UINT8(20, ui::icon_count());
  TEST_ASSERT_TRUE(ui::an_icon_named("back"));
  TEST_ASSERT_TRUE(ui::an_icon_named("close"));
  TEST_ASSERT_TRUE(ui::an_icon_named("settings"));
  TEST_ASSERT_TRUE(ui::an_icon_named("reboot"));
  TEST_ASSERT_TRUE(ui::an_icon_named("poweroff"));
  TEST_ASSERT_TRUE(ui::an_icon_named("home"));
  TEST_ASSERT_TRUE(ui::an_icon_named("deepsleep"));
  TEST_ASSERT_TRUE(ui::an_icon_named("lock"));
  // **And the three of the radio** (0.190.219): the rune, the fan and the mesh.
  TEST_ASSERT_TRUE(ui::an_icon_named("bluetooth"));
  TEST_ASSERT_TRUE(ui::an_icon_named("wifi"));
  TEST_ASSERT_TRUE(ui::an_icon_named("gps"));
  // **And the pause and the play of the games** (0.192.26).
  TEST_ASSERT_TRUE(ui::an_icon_named("pause"));
  TEST_ASSERT_TRUE(ui::an_icon_named("play"));
  // **And the square of the stop** (29/12/2026), the key of the chat that stops the model.
  TEST_ASSERT_TRUE(ui::an_icon_named("stop"));
  // **And the plus of the New of the agenda** (1.1.46).
  TEST_ASSERT_TRUE(ui::an_icon_named("plus"));
  // **And the two of the chat** (27/12/2026): the robot of the answers and the blank sheet of a clean conversation.
  TEST_ASSERT_TRUE(ui::an_icon_named("robot"));
  TEST_ASSERT_TRUE(ui::an_icon_named("sheet"));
  TEST_ASSERT_FALSE(ui::an_icon_named("a-mark-that-is-not-one"));
  TEST_ASSERT_FALSE(ui::an_icon_named(nullptr));

  fresh_view();
  int16_t key = -1;
  TEST_ASSERT_TRUE(ui::create(64, 64, 0, false, key));
  TEST_ASSERT_TRUE(ui::place(key, 0, 120));
  // **A rest**: no frame, and the mark in the middle of the key.
  TEST_ASSERT_TRUE(ui::button_draw(key, 15, 0, /*pressed=*/false, false, false, nullptr, nullptr, 0, 1,
                                   /*framed=*/false, "poweroff"));
  TEST_ASSERT_EQUAL_UINT8_MESSAGE(15, placed_level(key, 2, 2), "the key without a frame has a frame");
  uint8_t ink = 0;
  for (uint16_t x = 8; x < 56; ++x) {
    for (uint16_t y = 8; y < 56; ++y) {
      if (placed_level(key, x, y) == 0) ++ink;
    }
  }
  TEST_ASSERT_GREATER_THAN_MESSAGE(40, ink, "the mark of the key is not there");
  // **And with the finger on it the face turns**: the press of a key of this system, which on a key of paper is the whole of what a
  // person sees move.
  TEST_ASSERT_TRUE(ui::button_draw(key, 15, 0, /*pressed=*/true, false, false, nullptr, nullptr, 0, 1,
                                   /*framed=*/false, "poweroff"));
  TEST_ASSERT_EQUAL_UINT8_MESSAGE(0, placed_level(key, 2, 2), "the pressed key is not turned over");
  // **And the mark is the paper of on top**: the face is ink and the mark is drawn in the paper of the page, so the middle
  // of the key has paper where the rest had the ink of the mark (docs/30, docs/92).
  uint8_t paper = 0;
  for (uint16_t x = 8; x < 56; ++x) {
    for (uint16_t y = 8; y < 56; ++y) {
      if (placed_level(key, x, y) == 15) ++paper;
    }
  }
  TEST_ASSERT_GREATER_THAN_MESSAGE(40, paper, "the mark of a pressed key is not paper");
  // **An icon that is not of the set draws nothing**: the key is its paper and nothing else, and not a picture of an accident.
  TEST_ASSERT_TRUE(ui::button_draw(key, 15, 0, false, false, false, nullptr, nullptr, 0, 1, /*framed=*/false,
                                   "a-mark-that-is-not-one"));
  uint8_t nothing = 0;
  for (uint16_t x = 8; x < 56; ++x) {
    for (uint16_t y = 8; y < 56; ++y) {
      if (placed_level(key, x, y) == 0) ++nothing;
    }
  }
  TEST_ASSERT_EQUAL_UINT8(0, nothing);

  // **And the plus is a cross and not a blot** (1.1.46): the mark of the New of the agenda has a middle with the two strokes of it
  // crossing, and the four corners of the key stay as paper —a mark that reaches there is a key with a frame of
  // ink—, so what is measured is the shape and not that there is ink (docs/30, docs/92).
  TEST_ASSERT_TRUE(ui::button_draw(key, 15, 0, false, false, false, nullptr, nullptr, 0, 1, /*framed=*/false, "plus"));
  uint8_t across = 0;
  uint8_t down = 0;
  for (uint16_t at = 4; at < 60; ++at) {
    if (placed_level(key, at, 32) == 0) ++across;
    if (placed_level(key, 32, at) == 0) ++down;
  }
  TEST_ASSERT_GREATER_THAN_MESSAGE(30, across, "the plus has no stroke across the key");
  TEST_ASSERT_GREATER_THAN_MESSAGE(30, down, "the plus has no stroke down the key");
  TEST_ASSERT_EQUAL_UINT8_MESSAGE(0, placed_level(key, 32, 32), "the two strokes of the plus do not cross");
  TEST_ASSERT_NOT_EQUAL_MESSAGE(0, placed_level(key, 5, 5), "the plus fills the corner of the key");
  TEST_ASSERT_NOT_EQUAL_MESSAGE(0, placed_level(key, 58, 58), "the plus fills the corner of the key");
  ui::release(key);
}

// **A key with a mark and a word shares them out** (0.185.3, the owner: *«add text for the buttons; "Back" and "Close" beside the
// icon … and to the buttons of Settings, Reboot and Powerdown put text under each icon»*): the mark keeps a square of the face's height
// and the word is centred in what is left, so a key that is wider than it is tall puts the two side by side and a key that is not
// puts the word under the mark. The three sides are the ones the panel of the bar asks for —the arrow of the left corner, the cross
// of the right one and the three of the middle— and a key with no word keeps the mark in the middle, which is what the case above
// measures (docs/30, docs/92).
void test_a_key_with_a_word_puts_the_mark_where_it_says(void) {
  fresh_view();
  // **Ampla, la marca al mig i la paraula a la dreta.**
  int16_t key = -1;
  TEST_ASSERT_TRUE(ui::create(190, 64, 0, false, key));
  TEST_ASSERT_TRUE(ui::place(key, 0, 40));
  TEST_ASSERT_TRUE(ui::button_draw(key, 15, 0, /*pressed=*/false, false, false, "Back", nullptr, 0, 3,
                                   /*framed=*/false, "back", ui::kMarkLeft));
  uint8_t left_ink = 0;
  uint8_t right_ink = 0;
  for (uint16_t x = 4; x < 80; ++x) {
    for (uint16_t y = 4; y < 60; ++y) {
      if (placed_level(key, x, y) < 8) ++left_ink;
    }
  }
  for (uint16_t x = 100; x < 186; ++x) {
    for (uint16_t y = 4; y < 60; ++y) {
      if (placed_level(key, x, y) < 8) ++right_ink;
    }
  }
  TEST_ASSERT_GREATER_THAN_MESSAGE(20, left_ink, "there is no mark at the left of the key");
  TEST_ASSERT_GREATER_THAN_MESSAGE(20, right_ink, "there is no word at the right of the key");
  // **And the cross of the other corner has it on the right**, with the word before it.
  TEST_ASSERT_TRUE(ui::button_draw(key, 15, 0, false, false, false, "Close", nullptr, 0, 3, /*framed=*/false,
                                   "close", ui::kMarkRight));
  uint8_t mark_right = 0;
  uint8_t word_left = 0;
  for (uint16_t x = 120; x < 186; ++x) {
    for (uint16_t y = 4; y < 60; ++y) {
      if (placed_level(key, x, y) < 8) ++mark_right;
    }
  }
  for (uint16_t x = 4; x < 70; ++x) {
    for (uint16_t y = 4; y < 60; ++y) {
      if (placed_level(key, x, y) < 8) ++word_left;
    }
  }
  TEST_ASSERT_GREATER_THAN_MESSAGE(20, mark_right, "the cross is not at the right of the key");
  TEST_ASSERT_GREATER_THAN_MESSAGE(20, word_left, "the word of the cross is not before it");
  ui::release(key);
  // **And high up, the word goes below.**
  int16_t tall = -1;
  TEST_ASSERT_TRUE(ui::create(150, 104, 0, false, tall));
  TEST_ASSERT_TRUE(ui::place(tall, 0, 120));
  TEST_ASSERT_TRUE(ui::button_draw(tall, 15, 0, false, false, false, "Settings", nullptr, 0, 3,
                                   /*framed=*/false, "settings", ui::kMarkAbove));
  uint8_t above = 0;
  uint8_t below = 0;
  for (uint16_t x = 8; x < 142; ++x) {
    for (uint16_t y = 4; y < 66; ++y) {
      if (placed_level(tall, x, y) < 8) ++above;
    }
    for (uint16_t y = 70; y < 100; ++y) {
      if (placed_level(tall, x, y) < 8) ++below;
    }
  }
  TEST_ASSERT_GREATER_THAN_MESSAGE(20, above, "there is no mark at the top of the tall key");
  TEST_ASSERT_GREATER_THAN_MESSAGE(20, below, "there is no word under the mark");
  ui::release(tall);
}

// **The cross that empties a box takes its room from the text** (0.184.0, the owner: *«add to the TextBox control a
// UIButton with no edges at the far right with a black X … respect the button if the text is very long»*): a long line is
// cut where the cross begins —a letter under a command is a letter nobody reads— and the same line in a box without the
// button reaches the end of the frame, which is what says the room it lost is the button's and not a wider margin. The
// square is the kernel's arithmetic and the finger asks it (`textbox_clear_box`), so the box the paint draws the cross in
// and the box a finger presses are one box (docs/30, docs/90).
void test_the_cross_of_a_text_box_takes_its_room_from_the_text(void) {
  fresh_view();
  int16_t with_cross = -1;
  TEST_ASSERT_TRUE(ui::create(300, 40, 0, false, with_cross));
  TEST_ASSERT_TRUE(ui::place(with_cross, 0, 120));
  uint16_t cross_x = 0;
  uint16_t cross_y = 0;
  uint16_t cross_w = 0;
  uint16_t cross_h = 0;
  TEST_ASSERT_TRUE(ui::textbox_clear_box(with_cross, 2, cross_x, cross_y, cross_w, cross_h));
  TEST_ASSERT_EQUAL_UINT16(cross_w, cross_h);
  // **The square is at the right end of the frame and inside it**, and it never covers the bottom of the box.
  TEST_ASSERT_GREATER_THAN(200, cross_x);
  TEST_ASSERT_LESS_OR_EQUAL(300 - 8, cross_x + cross_w);
  TEST_ASSERT_TRUE(cross_y + cross_h <= 40);
  // The line of this case is longer than the box, so the window has to cut it and the cut is where the cross is.
  const char* long_line = "AAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAA";
  TEST_ASSERT_TRUE(ui::textbox_draw(with_cross, long_line, 32, false, false, 0, 15, 0, 2, true, 0));
  // **Where the ink of the text ends** (0.184.0): the window stops where the square begins less the air of the paint, so the
  // last letter of the box with the button is left of the square; the same line without the button uses the room the
  // square had. The square's own ink is the command and not the text, so it is not counted here (docs/30, docs/90).
  int with_rightmost = -1;
  for (int x = static_cast<int>(cross_x) - 1; x >= 10 && with_rightmost < 0; --x) {
    for (int y = 122; y < 158; ++y) {
      if (view_level(static_cast<uint16_t>(x), static_cast<uint16_t>(y)) == 0) {
        with_rightmost = x;
        break;
      }
    }
  }
  TEST_ASSERT_GREATER_THAN_MESSAGE(10, with_rightmost, "there is no text in the box at all");
  TEST_ASSERT_TRUE_MESSAGE(with_rightmost < static_cast<int>(cross_x) - 4, "the text ran under the cross of the box");
  // **And the same line without the button gets there**: the room it lost is the button's and nothing else. The box is
  // made again because `fresh_view` gives every canvas of the case before back (docs/90).
  fresh_view();
  int16_t plain = -1;
  TEST_ASSERT_TRUE(ui::create(300, 40, 0, false, plain));
  TEST_ASSERT_TRUE(ui::place(plain, 0, 120));
  TEST_ASSERT_TRUE(ui::textbox_draw(plain, long_line, 32, false, false, 0, 15, 0, 2, false, 0));
  int without_rightmost = -1;
  for (int x = 292; x >= 10 && without_rightmost < 0; --x) {
    for (int y = 122; y < 158; ++y) {
      if (view_level(static_cast<uint16_t>(x), static_cast<uint16_t>(y)) == 0) {
        without_rightmost = x;
        break;
      }
    }
  }
  TEST_ASSERT_TRUE_MESSAGE(without_rightmost > static_cast<int>(cross_x),
                           "a box with no button keeps the room of one");
  ui::release(with_cross);
  // **A box with no room for it keeps no button**: twenty pixels by eight are a smudge and not a command, and the text
  // there keeps the whole inside (docs/30, docs/90).
  int16_t tiny = -1;
  TEST_ASSERT_TRUE(ui::create(20, 8, 0, false, tiny));
  TEST_ASSERT_TRUE(ui::place(tiny, 0, 180));
  TEST_ASSERT_FALSE(ui::textbox_clear_box(tiny, 2, cross_x, cross_y, cross_w, cross_h));
  ui::release(tiny);
}

// **The window of a text box carries the width of the tail and does not measure it again** (0.88.13): to know how much
// of the rest fits, the paint asked `font::width` for the whole accumulated tail after every letter it added, which is
// O(n²) in the letters the window shows, and `strlen` for the same buffer. The width is carried in a variable now, the
// way `advance_of` carries it for a row of a box of several lines, and what a paint costs on the emulator is the number
// this test prints —the emulator's numbers and not the board's, but the shape of the loop is the same— (docs/75, docs/90).
void test_the_window_of_a_textbox_carries_the_width_of_the_tail(void) {
  fresh_view();
  int16_t wide = -1;
  TEST_ASSERT_TRUE(ui::create(900, 40, 0, false, wide));
  TEST_ASSERT_TRUE(ui::place(wide, 0, 0));
  // **Three hundred letters with the caret at the front**: the window fills nine hundred pixels, which is about seventy
  // letters of the face at this scale, so the loop runs seventy times and not three hundred (docs/90).
  static char text[301];
  for (int i = 0; i < 300; ++i) text[i] = static_cast<char>('a' + (i % 26));
  text[300] = '\0';

  const uint32_t kPaints = 20;
  const uint32_t from = kernel::meter::now_us();
  for (uint32_t i = 0; i < kPaints; ++i) {
    TEST_ASSERT_TRUE(ui::textbox_draw(wide, text, 0, true, false, 0, 15, 0, 2));
  }
  const uint32_t us = (kernel::meter::now_us() - from) / kPaints;
  printf("textbox window: %u us a paint of a line of 300 letters\n", static_cast<unsigned>(us));

  // **And the tail stops at the inside of the box**: a width carried wrong draws more letters than fit and they land on
  // the paper between the inside and the frame —the box is nine hundred wide, the inside is eight hundred and eighty-four
  // from column eight, and the frame is the last two columns—, which is what a text running over its own border is. The
  // rows are the ones of the line and not the whole box: the corners of the frame are round and the last eight columns
  // of the last eight rows are the frame itself (docs/90).
  for (uint16_t x = 892; x < 898; ++x) {
    for (uint16_t y = 13; y < 27; ++y) {
      TEST_ASSERT_EQUAL_UINT8_MESSAGE(15, view_level(x, y), "a letter of the tail is drawn past the inside");
    }
  }
  // **And the tail reaches the right side of the inside**, which is the other half: a window that stops too soon is a
  // box that shows half a line and a person who cannot see what they typed (docs/90).
  bool near_end = false;
  for (uint16_t x = 860; x < 892 && !near_end; ++x) {
    for (uint16_t y = 6; y < 34 && !near_end; ++y) {
      if (view_level(x, y) == 0) near_end = true;
    }
  }
  TEST_ASSERT_TRUE_MESSAGE(near_end, "the tail of the window stops before the frame");
  ui::release(wide);
}

// **A dialog is a card with a message that wraps and two doors**: the card is opaque with the weight of a card, the
// emphasised door is inverted, and the finger and the paint ask the same geometry (docs/30, docs/90).
void test_a_dialog_wraps_its_message_and_has_two_doors() {
  fresh_view();
  int16_t card = -1;
  TEST_ASSERT_TRUE(ui::create(400, 300, 0, false, card));
  TEST_ASSERT_TRUE(ui::place(card, 0, 0));
  const char* message = "This card deletes every note you wrote and there is no way back at all";

  TEST_ASSERT_TRUE(ui::dialog_draw(card, "Delete?", message, "Only yours", "Delete", "Keep", 1, 1, 0, 8, 15, 2,
                                   false));
  // The card: three pixels of ink round it and paper inside.
  TEST_ASSERT_EQUAL_UINT8(0, view_level(1, 150));
  TEST_ASSERT_EQUAL_UINT8(15, view_level(12, 150));
  // **The message wrapped**: there is ink on the first line of it and on a second one under it, which is what a cut
  // message would not have.
  int first = 0;
  int second = 0;
  for (uint16_t x = 20; x < 380; ++x) {
    for (uint16_t y = 49; y < 62; ++y) {
      if (view_level(x, y) == 0) ++first;
    }
    for (uint16_t y = 64; y < 77; ++y) {
      if (view_level(x, y) == 0) ++second;
    }
  }
  TEST_ASSERT_GREATER_THAN(0, first);
  TEST_ASSERT_GREATER_THAN(0, second);

  // **The two doors**: the cancel is the emphasised one and it is ink inside, the accept is paper. **The row is
  // the one the finger asks for**, so a message that wraps to another number of lines —a lowercase face is
  // narrower than a face of capitals— moves the doors and not this test (docs/30, docs/90).
  uint16_t door_top = 0;
  uint16_t door_bottom = 0;
  for (uint16_t y = 200; y < 300; ++y) {
    if (ui::dialog_hit(card, 100, y) != 1) continue;
    if (door_top == 0) door_top = y;
    door_bottom = y;
  }
  TEST_ASSERT_GREATER_THAN_UINT16(200, door_top);
  // **And the door is as tall as a finger** (1.0.12, the owner: *«they are too thin and difficult to press»*): the doors of a card are its
  // fifth —sixty pixels on a card of three hundred, which is what the card of a question is— and the floor is a row of a
  // list, so no card of this system has a door of thirty-two pixels to hit with a fingertip (docs/90).
  TEST_ASSERT_GREATER_OR_EQUAL_UINT16(56, static_cast<uint16_t>(door_bottom - door_top + 1));
  // The middle of the door and not its first row, which is the frame of it.
  const uint16_t door_y = static_cast<uint16_t>((door_top + door_bottom) / 2);
  // **The two doors are buttons** (0.97.0, docs/92): paper inside both of them, and **the door the app emphasised wears
  // the frame of three of a primary button** —which is the paper project's `setPrimary(true)`— while the other wears one
  // pixel and the shadow under its face.
  TEST_ASSERT_EQUAL_UINT8(15, view_level(30, door_y));
  TEST_ASSERT_EQUAL_UINT8(0, view_level(100, door_top));
  TEST_ASSERT_EQUAL_UINT8(0, view_level(100, door_top + 1));
  TEST_ASSERT_EQUAL_UINT8(0, view_level(100, door_top + 2));
  TEST_ASSERT_EQUAL_UINT8(15, view_level(100, door_top + 3));
  TEST_ASSERT_EQUAL_UINT8(0, view_level(220, door_top));
  TEST_ASSERT_EQUAL_UINT8(15, view_level(220, door_top + 1));
  // And the geometry a finger asks is the one that was painted.
  TEST_ASSERT_EQUAL_UINT8(1, ui::dialog_hit(card, 100, door_y));
  TEST_ASSERT_EQUAL_UINT8(2, ui::dialog_hit(card, 300, door_y));
  TEST_ASSERT_EQUAL_UINT8(0, ui::dialog_hit(card, 200, 100));
  TEST_ASSERT_EQUAL_UINT8(0, ui::dialog_hit(card, 200, 20));

  // A colour that is not a level of this panel is refused.
  TEST_ASSERT_FALSE(ui::dialog_draw(card, "x", "y", "", "OK", "", 2, 2, 16, 8, 15, 2, false));
  ui::release(card);
}

// **A calendar is seven columns and six weeks, and the first day goes where the weekday says**: the chosen day is
// inverted, today wears a frame, and the finger asks the same cells the paint put down (docs/30, docs/90).
void test_a_calendar_puts_the_first_day_where_the_weekday_says() {
  fresh_view();
  int16_t grid = -1;
  TEST_ASSERT_TRUE(ui::create(280, 280, 0, false, grid));
  TEST_ASSERT_TRUE(ui::place(grid, 0, 0));
  const char* names[7] = {"M", "T", "W", "T", "F", "S", "S"};

  // November of 2026 starts on a Sunday, which is the last column of the first week, and the third is chosen. The grid is
  // 280 × 280 and its seven columns are seven equal cells: cell_w = row_h = 40, the header is the first row and the days
  // begin on the second (docs/30, docs/90).
  TEST_ASSERT_TRUE(ui::month_draw(grid, 2026, 11, 3, 5, names, 0, 0, 8, 15, 2, false));
  // **The chosen cell is not inverted when the dial is not there** (0.190.275, the owner: *«El recuadre negre usa'l per el focus de
  // teclat»*): with `focused = false` the black cell is nobody's cursor —the finger chooses and does not walk—, so the day 3
  // is paper like the day 2 and what it keeps is its number (docs/30, docs/90).
  TEST_ASSERT_EQUAL_UINT8(15, view_level(42, 82));
  // The day before it is not chosen and its cell is paper too.
  TEST_ASSERT_EQUAL_UINT8(15, view_level(2, 82));
  // **Today wears a ring four pixels in and two thick** (0.190.274): day 5 is the third column of the second week, so its
  // cell is 120..159 × 80..119 and the ring begins at 124,84; the middle of the ring's top edge is ink and its inside —the
  // middle of the cell— is paper (docs/30, docs/45, docs/90).
  TEST_ASSERT_EQUAL_UINT8(0, view_level(140, 84));
  TEST_ASSERT_EQUAL_UINT8(15, view_level(130, 90));
  // The names of the days are on the row of the header, in the dim tone.
  int header = 0;
  for (uint16_t x = 0; x < 280; ++x) {
    for (uint16_t y = 0; y < 40; ++y) {
      if (view_level(x, y) == 8) ++header;
    }
  }
  TEST_ASSERT_GREATER_THAN(0, header);

  // **The same cells for the finger**: the chosen cell is the third, the first column of the second week is the
  // second, and the header is no day at all.
  TEST_ASSERT_EQUAL_UINT8(3, ui::month_hit(grid, 2026, 11, 50, 90));
  TEST_ASSERT_EQUAL_UINT8(2, ui::month_hit(grid, 2026, 11, 20, 90));
  TEST_ASSERT_EQUAL_UINT8(0, ui::month_hit(grid, 2026, 11, 20, 10));
  // A month of thirty ends before a cell that would be day thirty-one, and a month that does not exist is a paper
  // frame with no days in it and no day under the finger.
  TEST_ASSERT_EQUAL_UINT8(0, ui::month_hit(grid, 2026, 11, 260, 250));
  TEST_ASSERT_TRUE(ui::month_draw(grid, 2026, 13, 3, 5, names, 0, 0, 8, 15, 2, false));
  TEST_ASSERT_EQUAL_UINT8(0, ui::month_hit(grid, 2026, 13, 50, 90));
  ui::release(grid);
}

// **The days that have something carry a dot** (0.189.171): a three-pixel mark at the foot of the cell, in the ink tone
// —and **in the colour of the paper when the cell is the chosen one**, because a mark of ink over ink is a mark that is not there—, and a
// day with nothing carries none (docs/30, docs/45).
void test_a_day_with_something_wears_a_dot_under_its_number(void) {
  fresh_view();
  int16_t grid = -1;
  TEST_ASSERT_TRUE(ui::create(280, 280, 0, false, grid));
  TEST_ASSERT_TRUE(ui::place(grid, 0, 0));
  const char* names[7] = {"M", "T", "W", "T", "F", "S", "S"};

  // November of 2026 starts on a Sunday: day 2 is the first cell of the second row and day 3 is the chosen one, and both of
  // them have something. The cell is forty pixels on each side and the number-and-mark block is centred in it (0.190.270):
  // with the five by seven of a fresh view the line is fourteen rows, six of air and a disc of radius four leave the mark at
  // the centre of the cell, 110 rows down —80 + (40 − 28) / 2 = 86 is the number, 86 + 14 + 6 + 4 = 110 the dot— (docs/30,
  // docs/45, docs/90).
  const uint32_t marks = (1u << 1) | (1u << 2);
  TEST_ASSERT_TRUE(ui::month_draw(grid, 2026, 11, 3, 0, names, marks, 0, 8, 15, 2, false));
  TEST_ASSERT_EQUAL_UINT8(0, view_level(20, 110));       // day 2, not chosen: its dot is ink
  TEST_ASSERT_EQUAL_UINT8(15, view_level(44, 84));       // the chosen cell is paper, because the dial is not on it
  TEST_ASSERT_EQUAL_UINT8(0, view_level(60, 110));       // and its dot is the ink of the page
  TEST_ASSERT_EQUAL_UINT8(15, view_level(100, 110));     // day 4 has nothing

  // Without marks the same place is paper, which is the whole of the difference.
  TEST_ASSERT_TRUE(ui::month_draw(grid, 2026, 11, 3, 0, names, 0, 0, 8, 15, 2, false));
  TEST_ASSERT_EQUAL_UINT8(15, view_level(20, 110));
  ui::release(grid);
}

// **A menu is a card of options and the system's**: an option the app cannot do is hidden and takes no room, the option
// of the moment is inverted, the ring is where the dial is, the options fill a column before the next one, and the
// finger asks the same boxes the paint put down (docs/30, docs/90).
void test_a_menu_hides_the_options_the_app_cannot_do() {
  fresh_view();
  int16_t card = -1;
  TEST_ASSERT_TRUE(ui::create(300, 200, 0, false, card));
  TEST_ASSERT_TRUE(ui::place(card, 0, 0));

  // Three options in a card of 300x200: three rows of fifty-four pixels, the third one inverted because it is the
  // option of the moment, and the ring on the second one.
  const ui::MenuOption three[3] = {
      {"Copy", "", false, false}, {"Rename", "", false, false}, {"Delete", "", false, true}};
  TEST_ASSERT_TRUE(ui::menu_draw(card, "", three, 3, 2, 0, 8, 15, 2, true));
  // The card: three pixels of ink round it and paper inside.
  TEST_ASSERT_EQUAL_UINT8(0, view_level(1, 100));
  TEST_ASSERT_EQUAL_UINT8(15, view_level(12, 100));
  // **A row of a menu is a line of words and not a key** (0.177.0, docs/92): paper with the word written on it, and
  // **the row the dial is on is a band of ink from edge to edge**. The samples are taken on the left margin of each row
  // and not on its middle, because the middle is where the word is —and on the row of the dial the word is the paper
  // turned over, which would be measured instead of the band—.
  TEST_ASSERT_EQUAL_UINT8(15, view_level(20, 30));   // the first row: paper, and no frame of its own
  TEST_ASSERT_EQUAL_UINT8(15, view_level(20, 70));   // and paper right up to where the band of the second one starts
  TEST_ASSERT_EQUAL_UINT8(0, view_level(20, 74));    // the band of the row of the dial, from its first row
  TEST_ASSERT_EQUAL_UINT8(0, view_level(20, 100));   // its middle, at the left margin
  TEST_ASSERT_EQUAL_UINT8(0, view_level(270, 100));  // and its middle at the right, past the word
  // **A primary option wears a hairline**, the only thing left of the frame of three a key had: the first row of the
  // third one is the tone of the dim ink, and the row under it is paper again.
  TEST_ASSERT_EQUAL_UINT8(8, view_level(20, 128));
  TEST_ASSERT_EQUAL_UINT8(15, view_level(20, 138));
  // **The boxes the finger asks**: one per row, the padding round the card is no option at all.
  TEST_ASSERT_EQUAL_UINT8(1, ui::menu_hit(card, "", three, 3, 2, 150, 47));
  TEST_ASSERT_EQUAL_UINT8(2, ui::menu_hit(card, "", three, 3, 2, 150, 101));
  TEST_ASSERT_EQUAL_UINT8(3, ui::menu_hit(card, "", three, 3, 2, 150, 155));
  TEST_ASSERT_EQUAL_UINT8(0, ui::menu_hit(card, "", three, 3, 2, 150, 10));
  TEST_ASSERT_EQUAL_UINT8(0, ui::menu_hit(card, "", three, 3, 2, 150, 190));

  // **The hidden option takes no room**: two rows of eighty-two pixels, so the third option is the second row and
  // there is nothing under it, and the number the finger gets is the option of the app and not its place on the card.
  const ui::MenuOption two[3] = {
      {"Copy", "", false, false}, {"Paste", "", true, false}, {"Delete", "", false, false}};
  TEST_ASSERT_TRUE(ui::menu_draw(card, "", two, 3, 3, 0, 8, 15, 2, true));
  TEST_ASSERT_EQUAL_UINT8(1, ui::menu_hit(card, "", two, 3, 2, 150, 60));
  TEST_ASSERT_EQUAL_UINT8(3, ui::menu_hit(card, "", two, 3, 2, 150, 155));
  TEST_ASSERT_EQUAL_UINT8(0, ui::menu_hit(card, "", two, 3, 2, 150, 190));
  // **The dial went with the third option, which is the second row**: that one is inverted —ink face— and the row of
  // the one above it is paper (0.97.0, docs/92).
  TEST_ASSERT_EQUAL_UINT8(0, view_level(22, 122));
  TEST_ASSERT_EQUAL_UINT8(15, view_level(22, 66));

  // **Four options fill a column before the next one**: two columns of two with a gap between them, and the gap is no
  // option.
  const ui::MenuOption four[4] = {
      {"One", "", false, false}, {"Two", "", false, false}, {"Three", "", false, false}, {"Four", "", false, false}};
  TEST_ASSERT_TRUE(ui::menu_draw(card, "", four, 4, 1, 0, 8, 15, 2, false));
  TEST_ASSERT_EQUAL_UINT8(1, ui::menu_hit(card, "", four, 4, 2, 40, 50));
  TEST_ASSERT_EQUAL_UINT8(2, ui::menu_hit(card, "", four, 4, 2, 40, 150));
  TEST_ASSERT_EQUAL_UINT8(3, ui::menu_hit(card, "", four, 4, 2, 200, 50));
  TEST_ASSERT_EQUAL_UINT8(4, ui::menu_hit(card, "", four, 4, 2, 200, 150));
  TEST_ASSERT_EQUAL_UINT8(0, ui::menu_hit(card, "", four, 4, 2, 150, 50));

  // A colour that is not a level of this panel is refused.
  TEST_ASSERT_FALSE(ui::menu_draw(card, "", three, 3, 1, 16, 8, 15, 2, false));
  ui::release(card);
}

// **A picker is the card of one choice, and the columns are the card's arithmetic** (0.189.102): sixty values of two digits
// sit four to a row, so a page holds a good many more than the ten of one column —sixty seconds are two pages and not six—
// and a long word gets the whole card to itself. **The value the finger asks for is the value the paint put under it**, a
// card of one page has no keys at all, and a page of 0 is the page the chosen value is on, which is what a card that opens
// on its own value needs (docs/30, docs/90).
// **A card of few choices puts them in one column** (1.1.50, the owner: *«the combobox are not like that the way you do them. Correct the
// control UI»*): the columns of a card were the width of the longest word and nothing else, so three short numbers
// («12», «24», «36» of a margin, of a body of a letter) came out in one row and a drop-down could not be a list. What rules
// now is the height: if all the choices fit one under the other, one column.
void test_a_card_of_three_short_values_is_one_column() {
  fresh_view();
  int16_t card = -1;
  TEST_ASSERT_TRUE(ui::create(400, 240, 0, false, card));
  TEST_ASSERT_TRUE(ui::place(card, 0, 0));

  const char* values[3] = {"12", "24", "36"};
  TEST_ASSERT_TRUE(ui::picker_draw(card, "Margin", values, 3, 2, 0, 0, 8, 15, 4, false));
  const ui::PickerPages pages = ui::picker_pages(card, "Margin", values, 3, 2, 0, 4);
  // **Three choices, three rows**: neither a column of three going up nor two of two, which is what it did before.
  TEST_ASSERT_EQUAL_UINT8(3, pages.rows);
  TEST_ASSERT_EQUAL_UINT8(1, pages.pages);

  // **And the finger reaches every row, which is what makes the drop-down work**: the middle one is the value of the field.
  const int32_t from = (240 - static_cast<int32_t>(pages.rows) * 52) / 2;
  (void)from;
  bool touched[3] = {false, false, false};
  for (int32_t y = 0; y < 240; ++y) {
    const uint8_t hit = ui::picker_hit(card, "Margin", values, 3, 1, 1, 40, y);
    if (hit >= 1 && hit <= 3) touched[hit - 1] = true;
  }
  TEST_ASSERT_TRUE(touched[0]);
  TEST_ASSERT_TRUE(touched[1]);
  TEST_ASSERT_TRUE(touched[2]);
}

// **A card cleans the paper it covers** (11/12, found on the screen): a card is drawn over what the page had —a line of help,
// the fields under it— and the pass it painted itself with was the quick one, so a share of what was there was
// left: the body of the card came out grey and the words underneath could be read through it (seen in the clock, in the agenda and in the
// board of life). The card says which ink it is, and its pass is one of those that leave every level where it belongs.
void test_a_card_wipes_the_paper_it_covers(void) {
  fresh_view();
  TEST_ASSERT_TRUE(glass().set_ink(true));
  // A black bar across where the card is going to land, painted clean so that the glass really shows it.
  TEST_ASSERT_TRUE(ui::canvas_fill_rect(0, 20, 20, 500, 400, 0, "gc16"));
  TEST_ASSERT_TRUE(ui::present());
  wait_ms(500);
  TEST_ASSERT_EQUAL_UINT8(0, glass().shown_at(250, 120));

  int16_t card = -1;
  TEST_ASSERT_TRUE(ui::create(300, 200, 0, false, card));
  TEST_ASSERT_TRUE(ui::place(card, 40, 40));
  const ui::MenuOption two[2] = {{"Hide", "", false, false}, {"Back", "", false, false}};
  TEST_ASSERT_TRUE(ui::menu_draw(card, "", two, 2, 1, 0, 8, 15, 2, false));
  TEST_ASSERT_TRUE(ui::present());
  wait_ms(500);
  // **The pass is one of those that clean**: a quick one would have kept the black bar at a third of its ink under the card.
  TEST_ASSERT_EQUAL_INT(static_cast<int>(hal::UpdateMode::kGl16), static_cast<int>(glass().last_mode()));
  TEST_ASSERT_EQUAL_UINT8(15, glass().level_at(250, 120));
  TEST_ASSERT_EQUAL_UINT8(15, glass().shown_at(250, 120));
  ui::release(card);
}

void test_a_picker_lays_its_values_in_columns() {
  fresh_view();
  int16_t card = -1;
  TEST_ASSERT_TRUE(ui::create(516, 400, 0, false, card));
  TEST_ASSERT_TRUE(ui::place(card, 0, 0));

  static char seconds[60][3];
  const char* values[60];
  for (int i = 0; i < 60; ++i) {
    snprintf(seconds[i], sizeof(seconds[i]), "%02d", i);
    values[i] = seconds[i];
  }
  TEST_ASSERT_TRUE(ui::picker_draw(card, "Seconds", values, 60, 54, 0, 0, 8, 15, 2, true));

  // **Two digits, four columns**: the values of a page are a multiple of four and more than the four of a single column, so
  // sixty of them are two pages and not six.
  const ui::PickerPages pages = ui::picker_pages(card, "Seconds", values, 60, 54, 0, 2);
  TEST_ASSERT_GREATER_THAN(4, pages.rows);
  TEST_ASSERT_EQUAL_UINT16(0, pages.rows % 4);
  TEST_ASSERT_GREATER_THAN(1, pages.pages);
  // **And the page that opens is the one of the chosen value**: 0 is "the page of the value that is on the card".
  const uint16_t wanted = static_cast<uint16_t>((54 - 1) / pages.rows + 1);
  TEST_ASSERT_EQUAL_UINT16(wanted, pages.page);
  TEST_ASSERT_GREATER_THAN(1, wanted);

  // **The title band is nobody's and the first row of values is the first value**: the card is asked from the top and the
  // first point that answers is the first value of the page it is showing.
  uint16_t first_y = 0;
  uint8_t first_hit = 0;
  for (uint16_t y = 0; y < 400 && first_hit == 0; ++y) {
    first_y = y;
    first_hit = ui::picker_hit(card, "Seconds", values, 60, 1, 2, 20, y);
  }
  TEST_ASSERT_GREATER_THAN(0, first_hit);
  TEST_ASSERT_EQUAL_UINT8(1, first_hit);
  // **The second column of the same row is the second value**: the cells are laid out across and then down.
  TEST_ASSERT_EQUAL_UINT8(2, ui::picker_hit(card, "Seconds", values, 60, 1, 2, 140, first_y));
  // **And the second page is another value of the list under the same cell**: what the finger answers is the value *of the
  // page* and the page is the other half of the number —`(page - 1) * rows + which` is the value of the list, and it is the
  // caller's sum and not the card's— (docs/90).
  const ui::PickerPages second = ui::picker_pages(card, "Seconds", values, 60, 0, 2, 2);
  TEST_ASSERT_EQUAL_UINT16(2, second.page);
  TEST_ASSERT_EQUAL_UINT8(1, ui::picker_hit(card, "Seconds", values, 60, 2, 2, 20, first_y));
  TEST_ASSERT_EQUAL_UINT16(static_cast<uint16_t>(pages.rows + 1),
                           static_cast<uint16_t>((second.page - 1) * second.rows + 1));

  // **The two keys of the foot, at the two corners**: the left key returns `kPickerBack` and the right one `kPickerForward`.
  bool back = false;
  bool forward = false;
  for (uint16_t y = 399; y > 150 && !(back && forward); --y) {
    if (ui::picker_hit(card, "Seconds", values, 60, 1, 2, 41, y) == ui::kPickerBack) back = true;
    if (ui::picker_hit(card, "Seconds", values, 60, 1, 2, 475, y) == ui::kPickerForward) forward = true;
  }
  TEST_ASSERT_TRUE(back);
  TEST_ASSERT_TRUE(forward);
  // A colour that is not a level of this panel is refused, the same rule a menu follows.
  TEST_ASSERT_FALSE(ui::picker_draw(card, "Seconds", values, 60, 1, 0, 16, 8, 15, 2, true));
  ui::release(card);

  // **A card of twelve words that are wider than the card is one column and one page**, and it has no keys: the widest word
  // decides the columns, so what does not fit beside anything gets the whole width to itself.
  TEST_ASSERT_TRUE(ui::create(516, 817, 0, false, card));
  TEST_ASSERT_TRUE(ui::place(card, 0, 0));
  const char* long_words[12] = {
      "The first one of a list of long words", "The second one of a list of long words",
      "The third one of a list of long words", "The fourth one of a list of long words",
      "The fifth one of a list of long words", "The sixth one of a list of long words",
      "The seventh one of a list of long words", "The eighth one of a list of long words",
      "The ninth one of a list of long words", "The tenth one of a list of long words",
      "The eleventh one of a list of long", "The twelfth one of a list of long"};
  TEST_ASSERT_TRUE(ui::picker_draw(card, "Long", long_words, 12, 3, 0, 0, 8, 15, 2, false));
  const ui::PickerPages one = ui::picker_pages(card, "Long", long_words, 12, 3, 0, 2);
  TEST_ASSERT_EQUAL_UINT16(1, one.pages);
  TEST_ASSERT_EQUAL_UINT16(1, one.page);
  bool keys = false;
  for (uint16_t y = 0; y < 817 && !keys; ++y) {
    for (uint16_t x = 0; x < 516 && !keys; x += 8) {
      const uint8_t hit = ui::picker_hit(card, "Long", long_words, 12, 1, 2, x, y);
      if (hit == ui::kPickerBack || hit == ui::kPickerForward) keys = true;
    }
  }
  TEST_ASSERT_FALSE(keys);
  // **One column is the whole card's width**: two points a column apart are the same value when there is one column, and the
  // far one is still a value of the card.
  uint16_t row_y = 0;
  while (row_y < 817 && ui::picker_hit(card, "Long", long_words, 12, 1, 2, 20, row_y) == 0) ++row_y;
  TEST_ASSERT_LESS_THAN(817, row_y);
  TEST_ASSERT_GREATER_THAN(0, ui::picker_hit(card, "Long", long_words, 12, 1, 2, 475, row_y));
  TEST_ASSERT_EQUAL_UINT8(ui::picker_hit(card, "Long", long_words, 12, 1, 2, 20, row_y),
                          ui::picker_hit(card, "Long", long_words, 12, 1, 2, 475, row_y));
  ui::release(card);
}

// **A bar of menus is a row of words with a line under it and one menu that hangs from the word that is down**: the word
// is inverted, the line under the row is ink, an entry that cannot be used is the dim tone, a dash is not a row a finger
// presses, and the finger asks the same boxes the paint put down (docs/30, docs/90).
void test_a_bar_of_menus_hangs_the_menu_under_its_word() {
  fresh_view();
  int16_t bar = -1;
  TEST_ASSERT_TRUE(ui::create(400, 400, 0, false, bar));
  TEST_ASSERT_TRUE(ui::place(bar, 0, 0));

  // label, separator, checked, checkable, enabled — "Save" is the setting that is off, so it carries an empty square.
  const ui::MenuBarEntry file[4] = {
      {"Open", false, true, true, true}, {"", true, false, false, true}, {"Quit", false, false, false, false},
      {"Save", false, false, true, true}};
  const ui::MenuBarTitle titles[2] = {{"File", file, 4}, {"Edit", nullptr, 0}};
  TEST_ASSERT_TRUE(ui::menu_bar_draw(bar, titles, 2, 1, 1, 52, 0, 8, 15, 2, true));
  // **The row**: paper, with the word whose menu is down inverted, and the line of ink under it.
  TEST_ASSERT_EQUAL_UINT8(0, view_level(10, 26));
  TEST_ASSERT_EQUAL_UINT8(15, view_level(80, 26));
  TEST_ASSERT_EQUAL_UINT8(15, view_level(200, 51));
  TEST_ASSERT_EQUAL_UINT8(0, view_level(200, 52));
  TEST_ASSERT_EQUAL_UINT8(0, view_level(200, 53));
  // **The menu is a card of the system** (0.97.0, docs/92): three rings of ink from 0 and 54, and paper inside them.
  TEST_ASSERT_EQUAL_UINT8(0, view_level(1, 80));
  // **And the rings are three and paper comes after them**: the left edge of a card in its straight part.
  TEST_ASSERT_EQUAL_UINT8(0, view_level(1, 80));
  TEST_ASSERT_EQUAL_UINT8(0, view_level(3, 80));
  // **The box of the tick of the first entry**, which is the row the dial is on: the row is ink and the box flips to
  // paper —its frame and its tick—, and between them the ink of the row (docs/92). The mark is the character `U+F14A` of
  // the clipart at 18 by 18 (`tools/make_toggle_mark.py`), so the box is eighteen columns from 12 —frame at 12 and 13,
  // tick at 22 to 24, frame again at 28 and 29— and the ink of the row runs between them.
  TEST_ASSERT_EQUAL_UINT8(15, view_level(12, 80));  // the frame of the box
  TEST_ASSERT_EQUAL_UINT8(0, view_level(18, 80));   // the ink of the row between the two
  TEST_ASSERT_EQUAL_UINT8(15, view_level(23, 80));  // the tick, which is paper on a row of ink
  // **An entry that cannot be used is the dim tone**: there is a level eight in the row of "Quit" and none in the row of
  // "Open", which is the row of a word that works.
  int dim_row = 0;
  int ink_row = 0;
  for (uint16_t x = 38; x < 180; ++x) {
    // **The third entry of the menu is the second row under the dash**, and it is the one that cannot be used.
    for (uint16_t y = 145; y < 159; ++y) {
      if (view_level(x, y) == 8) ++dim_row;
    }
    for (uint16_t y = 75; y < 89; ++y) {
      if (view_level(x, y) == 8) ++ink_row;
    }
  }
  TEST_ASSERT_GREATER_THAN(0, dim_row);
  TEST_ASSERT_EQUAL_INT(0, ink_row);
  // **An entry that is a setting keeps its box when it is off**: the square of "Save" is a frame of ink with paper in
  // its middle, which is what tells a switch from a command without a word (docs/90).
  // The square of "Save" is around y 204, which is a point of its row: a frame of ink at both sides and paper in the
  // middle, where the tick would be.
  TEST_ASSERT_EQUAL_UINT8(0, view_level(12, 204));
  TEST_ASSERT_EQUAL_UINT8(15, view_level(20, 204));
  TEST_ASSERT_EQUAL_UINT8(0, view_level(29, 204));
  // **The boxes the finger asks**: the titles of the row, the entries of the menu, and neither the line between two
  // entries nor the space past the menu's width.
  TEST_ASSERT_EQUAL_UINT8(1, ui::menu_bar_title_at(bar, titles, 2, 52, 2, 30, 20));
  TEST_ASSERT_EQUAL_UINT8(2, ui::menu_bar_title_at(bar, titles, 2, 52, 2, 100, 20));
  TEST_ASSERT_EQUAL_UINT8(0, ui::menu_bar_title_at(bar, titles, 2, 52, 2, 200, 20));
  TEST_ASSERT_EQUAL_UINT8(0, ui::menu_bar_title_at(bar, titles, 2, 52, 2, 30, 60));
  TEST_ASSERT_EQUAL_UINT8(1, ui::menu_bar_entry_at(bar, titles, 2, 1, 52, 2, 100, 80));
  // **The dash is the second entry of the menu**, so the third one starts right under it and the line itself is no entry.
  TEST_ASSERT_EQUAL_UINT8(0, ui::menu_bar_entry_at(bar, titles, 2, 1, 52, 2, 100, 116));
  TEST_ASSERT_EQUAL_UINT8(3, ui::menu_bar_entry_at(bar, titles, 2, 1, 52, 2, 100, 130));
  TEST_ASSERT_EQUAL_UINT8(3, ui::menu_bar_entry_at(bar, titles, 2, 1, 52, 2, 100, 170));
  TEST_ASSERT_EQUAL_UINT8(4, ui::menu_bar_entry_at(bar, titles, 2, 1, 52, 2, 100, 200));
  TEST_ASSERT_EQUAL_UINT8(0, ui::menu_bar_entry_at(bar, titles, 2, 1, 52, 2, 300, 80));
  TEST_ASSERT_EQUAL_UINT8(0, ui::menu_bar_entry_at(bar, titles, 2, 0, 52, 2, 100, 80));

  // A colour that is not a level of this panel is refused.
  TEST_ASSERT_FALSE(ui::menu_bar_draw(bar, titles, 2, 1, 1, 52, 16, 8, 15, 2, true));
  ui::release(bar);
}

// **The scroll bar of a box of lines** (0.88.0): when the text is taller than the box, the right side is a track with a
// thumb; the thumb is as long as the part of the text that is seen and it walks the rest of the track according to the
// first row shown. A box the text fits in has no bar, and the text loses no room to it (docs/90).
void test_a_box_of_lines_that_overflows_carries_a_bar_on_its_right(void) {
  fresh_view();
  int16_t box = -1;
  // A box of a hundred pixels is six rows of the fourteen of a letter: fifteen lines do not fit and five do.
  TEST_ASSERT_TRUE(ui::create(200, 100, 0, false, box));
  TEST_ASSERT_TRUE(ui::place(box, 0, 0));
  const char* text = "one\ntwo\nthree\nfour\nfive\nsix\nseven\neight\nnine\nten\neleven\ntwelve\nthirteen\n"
                     "fourteen\nfifteen";

  // **No bar when the text fits**: the five lines of the short text leave the right of the box in paper.
  TEST_ASSERT_TRUE(ui::textbox_multiline_draw(box, "one\ntwo", 0, false, false, 0, 15, 0, 2));
  TEST_ASSERT_EQUAL_UINT8(15, view_level(192, 40));
  TEST_ASSERT_EQUAL_UINT8(15, view_level(196, 40));

  // **With a bar**: the inner right of the box is the track —a frame of ink— and the thumb is a block of ink inside it.
  // The track goes from the air of the frame to the last row that fits, and it is the same for every row.
  TEST_ASSERT_TRUE(ui::textbox_multiline_draw(box, text, 0, false, false, 0, 15, 0, 2));
  int column = -1;
  for (uint16_t x = 170; x < 200 && column < 0; ++x) {
    int ink = 0;
    for (uint16_t y = 8; y < 92; ++y) {
      if (view_level(x, y) == 0) ++ink;
    }
    if (ink > 60) column = x;  // the left side of the track is a line of ink from the top to the bottom
  }
  TEST_ASSERT_GREATER_OR_EQUAL_INT_MESSAGE(0, column, "there is no bar on the right of the box");
  // The frame of the track is the whole height of the rows and the thumb is inside it, so the inside of the bar has
  // ink where the thumb is and paper where it is not: the frame is the longer one and the thumb is shorter than it.
  int frame = 0;
  int thumb = 0;
  for (uint16_t y = 8; y < 92; ++y) {
    if (view_level(column, y) == 0) ++frame;
    if (view_level(static_cast<uint16_t>(column + 2), y) == 0) ++thumb;
  }
  TEST_ASSERT_GREATER_THAN(0, frame);
  TEST_ASSERT_GREATER_THAN(0, thumb);
  TEST_ASSERT_LESS_THAN(frame, thumb);

  // **The thumb walks with the first row**: with `top` at zero it is at the very top and the middle of the bar is
  // paper; with the last window it is at the bottom and it is the top of the bar that is paper.
  const auto inside_ink = [column](uint16_t y0, uint16_t y1) {
    int ink = 0;
    for (uint16_t y = y0; y < y1; ++y) {
      if (view_level(static_cast<uint16_t>(column + 2), y) == 0) ++ink;
    }
    return ink;
  };
  // The two ends of the track are part of its frame, so the bands are measured inside it.
  TEST_ASSERT_TRUE(ui::textbox_multiline_draw(box, text, 0, false, false, 0, 15, 0, 2, 0));
  TEST_ASSERT_GREATER_THAN(0, inside_ink(10, 40));
  TEST_ASSERT_EQUAL_INT(0, inside_ink(60, 90));
  TEST_ASSERT_TRUE(ui::textbox_multiline_draw(box, text, 0, false, false, 0, 15, 0, 2, 9));
  TEST_ASSERT_EQUAL_INT(0, inside_ink(10, 40));
  TEST_ASSERT_GREATER_THAN(0, inside_ink(60, 90));

  ui::release(box);
}

// **The window of a box of lines is the one the app says** (0.88.0): `top` rules over the cursor —the finger that has
// moved the bar must not go back to the row of the caret on the next paint— and the box gives it up to the limits of the
// text, so an app does not have to know how many rows there are to move the window (docs/30, docs/90).
void test_the_window_of_a_box_of_lines_is_the_one_the_app_says(void) {
  fresh_view();
  int16_t box = -1;
  TEST_ASSERT_TRUE(ui::create(200, 100, 0, false, box));
  TEST_ASSERT_TRUE(ui::place(box, 0, 0));
  const char* text = "one\ntwo\nthree\nfour\nfive\nsix\nseven\neight\nnine\nten\neleven\ntwelve\nthirteen\n"
                     "fourteen\nfifteen";
  // The cursor is at the start and the window is the one the cursor asks for, which is the first row.
  TEST_ASSERT_EQUAL_UINT16(0, ui::textbox_multiline_scroll(box, text, 0, false, 2, -1, 0));
  // Three rows down from there, and the same three from a window that was already three down.
  TEST_ASSERT_EQUAL_UINT16(3, ui::textbox_multiline_scroll(box, text, 0, false, 2, -1, 3));
  TEST_ASSERT_EQUAL_UINT16(6, ui::textbox_multiline_scroll(box, text, 0, false, 2, 3, 3));
  // **A window does not come out of the text**: nine rows fit five, so the last window is the fourth row of the last
  // five.
  TEST_ASSERT_EQUAL_UINT16(9, ui::textbox_multiline_scroll(box, text, 0, false, 2, 3, 99));
  TEST_ASSERT_EQUAL_UINT16(0, ui::textbox_multiline_scroll(box, text, 0, false, 2, 3, -99));
  // **The caret rules when the app has not chosen a window**: with the cursor at the end the window is the last five
  // rows.
  const uint16_t end = static_cast<uint16_t>(strlen(text));
  TEST_ASSERT_EQUAL_UINT16(9, ui::textbox_multiline_scroll(box, text, end, false, 2, -1, 0));
  // **And how many pixels one row is is what the finger has to travel**: the same fourteen of the paint.
  TEST_ASSERT_EQUAL_UINT8(14, ui::textbox_multiline_line(box, 2));
  // **How many rows the whole text has**, which is what the app says in its status line.
  TEST_ASSERT_EQUAL_UINT16(15, ui::textbox_multiline_total(box, text, false, 2));

  // **The first row of the glass is `top`**: the row that starts at the top of the box is the fourth line, so the byte
  // the finger asks for one row below the top of the box is the one after "four", which is where "five" starts.
  TEST_ASSERT_TRUE(ui::textbox_multiline_draw(box, text, 0, false, false, 0, 15, 0, 2, 3));
  TEST_ASSERT_EQUAL_UINT16(19, ui::textbox_multiline_hit(box, text, 0, false, 2, 8, 23, 3));

  ui::release(box);
}

// **The bar and the window of a box of lines count the rows of the glass and not the breaks of the file** (0.113.0):
// with `wrap` a line that does not fit the box is two rows —or three—, so the text of such a box is taller than its
// number of lines: the thumb of the bar is shorter, because there is more to read, and the last window a finger can
// reach is further down, because the page it walks is the one that is drawn. Without it a wrapped box moved a window
// that nobody was looking at, which is the reason the owner's document did not answer the finger (docs/30, docs/92 §28).
void test_the_bar_and_the_window_of_a_box_of_lines_count_the_rows_of_the_glass(void) {
  fresh_view();
  int16_t box = -1;
  // A box of two hundred by a hundred pixels at scale 2: six rows of the fourteen of a letter.
  TEST_ASSERT_TRUE(ui::create(200, 100, 0, false, box));
  TEST_ASSERT_TRUE(ui::place(box, 0, 0));
  // **Ten lines of forty letters**, which are more rows than lines as soon as the box wraps them.
  const char* text =
      "The paper waits for the next word\n"
      "and the hand that writes it is slow\n"
      "a page that is never quite full\n"
      "a window that moves with a finger\n"
      "the bar on the right says how far\n"
      "the thumb says how much is left\n"
      "a break says where a person said so\n"
      "the glass says where the rows fall\n"
      "and the last one is empty on purpose\n"
      "because a file ends with a break\n";
  const uint16_t flat = ui::textbox_multiline_total(box, text, false, 2);
  const uint16_t wrapped = ui::textbox_multiline_total(box, text, true, 2);
  // **Ten lines and the empty row their last break makes** (0.108.0): the caret that ends a file is a row of its own.
  TEST_ASSERT_EQUAL_UINT16(11, flat);
  // **The same text wrapped is more rows than lines**: forty letters do not fit two hundred pixels at scale 2.
  TEST_ASSERT_GREATER_THAN(flat, wrapped);
  const uint16_t fit = ui::textbox_multiline_rows(box, 2);
  TEST_ASSERT_EQUAL_UINT16(6, fit);

  // **The thumb of the wrapped page is shorter**: the track is the same and there is more text behind it.
  const auto column_of = [&]() {
    int column = -1;
    for (uint16_t x = 170; x < 200 && column < 0; ++x) {
      int ink = 0;
      for (uint16_t y = 8; y < 92; ++y) {
        if (view_level(x, y) == 0) ++ink;
      }
      if (ink > 60) column = x;  // the left side of the track is a line of ink from the top to the bottom
    }
    return column;
  };
  const auto thumb_of = [](int column) {
    int thumb = 0;
    for (uint16_t y = 8; y < 92; ++y) {
      if (view_level(static_cast<uint16_t>(column + 2), y) == 0) ++thumb;
    }
    return thumb;
  };
  TEST_ASSERT_TRUE(ui::textbox_multiline_draw(box, text, 0, false, false, 0, 15, 0, 2, 0));
  const int flat_column = column_of();
  TEST_ASSERT_GREATER_OR_EQUAL_INT_MESSAGE(0, flat_column, "the box of ten lines has no bar");
  const int flat_thumb = thumb_of(flat_column);
  TEST_ASSERT_TRUE(ui::textbox_multiline_draw(box, text, 0, false, true, 0, 15, 0, 2, 0));
  const int wrap_column = column_of();
  TEST_ASSERT_GREATER_OR_EQUAL_INT_MESSAGE(0, wrap_column, "the box of the wrapped page has no bar");
  const int wrap_thumb = thumb_of(wrap_column);
  TEST_ASSERT_GREATER_THAN(0, flat_thumb);
  TEST_ASSERT_LESS_THAN(flat_thumb, wrap_thumb);

  // **And the last window is the last of the wrapped page**: the finger that walks to the end of it is on the last row
  // of the glass and not on the tenth line, which is where a box that forgot the wrapping stopped.
  TEST_ASSERT_EQUAL_UINT16(static_cast<uint16_t>(flat - fit),
                           ui::textbox_multiline_scroll(box, text, 0, false, 2, 0, 999));
  TEST_ASSERT_EQUAL_UINT16(static_cast<uint16_t>(wrapped - fit),
                           ui::textbox_multiline_scroll(box, text, 0, true, 2, 0, 999));
  // **A finger that goes up from a window already at the end is on the same row**, because the two arithmetic paths
  // agree on the total: the one of the gesture (`textbox_multiline_scroll`) and the one of the paint (`total`).
  TEST_ASSERT_EQUAL_UINT16(static_cast<uint16_t>(wrapped - fit),
                           ui::textbox_multiline_scroll(box, text, 0, true, 2,
                                                        static_cast<int16_t>(wrapped - fit), 99));

  ui::release(box);
}

// **The caret of a box of lines is where the cursor is, and the two ends of a row count** (0.84.1): the block of a
// cursor at zero is the first cell of the first row —it used to be drawn at the end of it, because the letters of a row
// are counted from one and the fallback that closes a row took every position that was not counted— and the block of a
// cursor at the end of a row is one cell after its last letter (docs/90).
static void test_the_caret_of_a_box_of_lines_is_at_the_cursor_and_not_at_the_end_of_the_row() {
  fresh_view();
  int16_t box = -1;
  TEST_ASSERT_TRUE(ui::create(300, 120, 0, false, box));
  TEST_ASSERT_TRUE(ui::place(box, 0, 0));
  // The ink of a cell of the first line: the letters of "Notes" at scale 2 are five cells of twelve pixels from eight.
  const auto ink_between = [](uint16_t x0, uint16_t x1) {
    int ink = 0;
    for (uint16_t x = x0; x < x1; ++x) {
      for (uint16_t y = 8; y < 22; ++y) {
        if (view_level(x, y) == 0) ++ink;
      }
    }
    return ink;
  };

  TEST_ASSERT_TRUE(ui::textbox_multiline_draw(box, "Notes\nthe rest", 0, false, false, 0, 15, 0, 2));
  const int start_without = ink_between(8, 18);
  const int end_without = ink_between(70, 80);
  // **The cursor at zero puts a block on the first cell** (0.84.1): the fallback that closes a row took every position
  // that the loop had not counted, and the first letter is counted from one, so the block of a cursor at the start of
  // the text was drawn at the end of its first line (docs/90).
  TEST_ASSERT_TRUE(ui::textbox_multiline_draw(box, "Notes\nthe rest", 0, true, false, 0, 15, 0, 2));
  TEST_ASSERT_GREATER_THAN_MESSAGE(start_without, ink_between(8, 18), "the caret at zero is not on the first cell");
  TEST_ASSERT_EQUAL_INT_MESSAGE(end_without, ink_between(70, 80), "the caret at zero is at the end of the row");

  // And the cursor at the end of the first line is a block after its last letter, which is where it was drawn before.
  TEST_ASSERT_TRUE(ui::textbox_multiline_draw(box, "Notes\nthe rest", 5, true, false, 0, 15, 0, 2));
  TEST_ASSERT_EQUAL_INT_MESSAGE(start_without, ink_between(8, 18), "the caret went back to the start of the row");
  TEST_ASSERT_GREATER_THAN_MESSAGE(end_without, ink_between(62, 74), "the caret at the end of the row is not there");

  ui::release(box);
}

// **A text that ends in a break has a row after it, and the caret of the end of the text is in that row** (0.108.0):
// a document whose last key was an enter ends in `\n` and its cursor sits at the start of the row the break opened —
// the cursor of a box of text may be after the last byte, which is the rule of both boxes—. That row was not counted,
// so the caret belonged to no row of the walk and was drawn in the **first** one, over the words of the document,
// while the text kept growing below it (found on the board, at the end of a page, docs/90, docs/92).
static void test_a_text_that_ends_in_a_break_has_a_row_for_the_caret() {
  fresh_view();
  int16_t box = -1;
  TEST_ASSERT_TRUE(ui::create(300, 160, 0, false, box));
  TEST_ASSERT_TRUE(ui::place(box, 0, 0));
  const char* text = "one\ntwo\n";
  const uint16_t end = static_cast<uint16_t>(strlen(text));
  // Three rows: the two lines and the one the last break opened, which is what the status line of an app says.
  TEST_ASSERT_EQUAL_UINT16(3, ui::textbox_multiline_total(box, text, false, 2));
  const auto ink_in = [](uint16_t y0) {
    int ink = 0;
    for (uint16_t x = 8; x < 40; ++x) {
      for (uint16_t y = y0; y < y0 + 14; ++y) {
        if (view_level(x, y) == 0) ++ink;
      }
    }
    return ink;
  };
  // A box of two steps has its first row at eight and a row of fourteen pixels.
  TEST_ASSERT_TRUE(ui::textbox_multiline_draw(box, text, end, false, false, 0, 15, 0, 2));
  const int first_without = ink_in(8);
  const int third_without = ink_in(8 + 2 * 14);
  TEST_ASSERT_TRUE(ui::textbox_multiline_draw(box, text, end, true, false, 0, 15, 0, 2));
  // **The block of the caret is on the third row** and the first one is as it was: the words of the document and the
  // caret of its end are two different rows.
  TEST_ASSERT_GREATER_THAN_MESSAGE(third_without, ink_in(8 + 2 * 14), "the caret of the end is not in the last row");
  TEST_ASSERT_EQUAL_INT_MESSAGE(first_without, ink_in(8), "the caret of the end went back to the first row");
  ui::release(box);
}

// **A box paints the text it was given and not the one before it** (0.84.1): the tail of the line is a buffer kept
// between paints and it was never emptied, so every paint appended its text to the last one —a box with "h", then "he",
// then "hel" showed "h", "hhe", "hhehel", which on the glass is a box full of ghosts of every word typed so far— (found
// on the emulator with `run typing`, 4/11, docs/90).
static void test_a_box_paints_its_text_and_not_the_one_before_it() {
  fresh_view();
  int16_t box = -1;
  TEST_ASSERT_TRUE(ui::create(480, 60, 0, false, box));
  TEST_ASSERT_TRUE(ui::place(box, 20, 20));
  // The ink of the line: the box centres a line of twenty-one pixels in sixty, and the text starts eight pixels in.
  const auto ink_between = [](uint16_t x0, uint16_t x1) {
    int ink = 0;
    for (uint16_t x = x0; x < x1; ++x) {
      for (uint16_t y = 40; y < 58; ++y) {
        if (view_level(x, y) == 0) ++ink;
      }
    }
    return ink;
  };
  TEST_ASSERT_TRUE(ui::textbox_draw(box, "h", 1, false, false, 0, 15, 0, 3));
  TEST_ASSERT_TRUE(ui::present());
  const int one = ink_between(26, 100);
  TEST_ASSERT_GREATER_THAN(0, one);
  // Two letters and no more: what the first paint left is not part of this one.
  TEST_ASSERT_TRUE(ui::textbox_draw(box, "he", 2, false, false, 0, 15, 0, 3));
  TEST_ASSERT_TRUE(ui::present());
  TEST_ASSERT_GREATER_THAN_MESSAGE(one, ink_between(26, 100), "the second paint did not add its letter");
  TEST_ASSERT_EQUAL_INT_MESSAGE(0, ink_between(80, 300), "the box kept the text of the paint before");
  // And the same with the caret, which is where the tail is built for a box the person is typing in.
  TEST_ASSERT_TRUE(ui::textbox_draw(box, "hel", 3, true, false, 0, 15, 0, 3));
  TEST_ASSERT_TRUE(ui::present());
  TEST_ASSERT_EQUAL_INT_MESSAGE(0, ink_between(100, 300), "the box kept the text of the paint before");
  ui::release(box);
}

// **The two symbols of the band that are drawn and not typed are one piece each** (0.109.0): the cross of the
// backspace sits in the middle of the body of its pentagon with paper between it and the side, and the bar of the enter
// reaches the stroke that comes down, so the key is one drawing and not two segments. The stroke of a diagonal was
// pinned at its corner —so both diagonals of the cross came out half a stroke to the right, which is what the owner saw
// on the glass— and the bar along the bottom of the enter was given `2 * arm - head` of width, which stopped it short
// of the stroke (docs/90, docs/92).
static void test_the_two_symbols_of_the_band_are_one_piece_each() {
  fresh_view();
  TEST_ASSERT_TRUE(ui::keyboard_show(ui::kKeyboardAlpha));
  TEST_ASSERT_TRUE(ui::present());
  const int32_t band = ui::keyboard_height();
  const int32_t top = static_cast<int32_t>(ui::canvas().height) - band;
  // The keys keep the twelve pixels of the glass on three sides, and the band is four rows of what is left.
  const int32_t area_w = static_cast<int32_t>(ui::canvas().width) - 2 * 12;
  const int32_t row_h = (band - 12) / 4;
  // The two keys are the last of their rows: three twentieths of the width, from the seventeenth.
  const int32_t key_x = 12 + (17 * area_w) / 20;
  const int32_t key_w = area_w - (17 * area_w) / 20;
  // **The symbol is a square of three fifths of the key**, centred in the cell, which is what the paint gives it.
  int32_t side = (row_h * 3) / 5;
  if (side > key_w - 8) side = key_w - 8;
  const int32_t icon_x = key_x + (key_w - side) / 2;
  const int32_t back_row = top + 2 * row_h;
  const int32_t enter_row = top + 3 * row_h;

  // **The backspace**: on the row of the middle of the body there is the crossing of the cross, and after it paper
  // until the side of the pentagon —a cross that reaches the side reads as a bar pushed to the right—.
  const uint16_t mid_row = static_cast<uint16_t>(back_row + row_h / 2);
  TEST_ASSERT_EQUAL_UINT8_MESSAGE(0, view_level(static_cast<uint16_t>(icon_x + (side * 3) / 5), mid_row),
                                  "the crossing of the cross of the backspace is not in the middle of the body");
  TEST_ASSERT_EQUAL_UINT8_MESSAGE(15, view_level(static_cast<uint16_t>(icon_x + (side * 3) / 4), mid_row),
                                  "the cross of the backspace reaches the side of the pentagon");

  // **The enter**: the longest run of ink of the key is most of the width of the symbol, which is the bar joined to the
  // stroke that comes down.
  // **The square the symbol is drawn in and nothing else**: the cell of a key has the line that separates it from the
  // row above at its top, and a run of ink measured over the whole cell is that line (found by the break of this test,
  // 8/11).
  const int32_t icon_y = enter_row + (row_h - side) / 2;
  int32_t longest = 0;
  int32_t longest_row = icon_y;
  for (int32_t y = icon_y; y < icon_y + side; ++y) {
    int32_t run = 0;
    for (int32_t x = icon_x; x < icon_x + side; ++x) {
      if (view_level(static_cast<uint16_t>(x), static_cast<uint16_t>(y)) == 0) {
        if (++run > longest) {
          longest = run;
          longest_row = y;
        }
      } else {
        run = 0;
      }
    }
  }
  TEST_ASSERT_GREATER_THAN_MESSAGE(side / 2, longest, "the bar of the enter is not a bar");
  // **And it reaches the stroke that comes down**: the column just inside the right side of the symbol is ink on the row
  // of the bar, which is what makes the two one drawing instead of two segments with a gap between them.
  TEST_ASSERT_EQUAL_UINT8_MESSAGE(0, view_level(static_cast<uint16_t>(icon_x + side - 5),
                                                static_cast<uint16_t>(longest_row)),
                                  "the bar of the enter does not reach its stroke");
  TEST_ASSERT_TRUE(ui::keyboard_hide());
}

// **A box of several lines keeps the caret on the glass**: eight lines in a box of six rows, so the window starts at the
// third one, the caret is at the end of the last row it shows, and the finger that lands on a row asks for the byte of the
// text that is there —which is the same arithmetic the paint used— (docs/30, docs/90).
void test_a_box_of_lines_keeps_the_caret_on_the_glass() {
  fresh_view();
  int16_t box = -1;
  TEST_ASSERT_TRUE(ui::create(200, 100, 0, false, box));
  TEST_ASSERT_TRUE(ui::place(box, 0, 0));
  const char* text = "one\ntwo\nthree\nfour\nfive\nsix\nseven\neight";
  const uint16_t end = static_cast<uint16_t>(strlen(text));

  TEST_ASSERT_TRUE(ui::textbox_multiline_draw(box, text, end, true, false, 0, 15, 0, 2));
  // Six rows of fourteen pixels in a box of a hundred with a frame and its air.
  TEST_ASSERT_EQUAL_UINT8(6, ui::textbox_multiline_rows(box, 2));
  // **The first row on the glass is the third line**, so there is ink at the top of the window.
  int first_row = 0;
  for (uint16_t x = 8; x < 60; ++x) {
    for (uint16_t y = 8; y < 22; ++y) {
      if (view_level(x, y) == 0) ++first_row;
    }
  }
  TEST_ASSERT_GREATER_THAN(0, first_row);
  // **The caret is a block after the word of the last row it shows**, and what follows it is paper.
  TEST_ASSERT_EQUAL_UINT8(0, view_level(68, 85));
  TEST_ASSERT_EQUAL_UINT8(15, view_level(80, 85));
  // **The finger asks the same window**: the first row of the glass is the byte where "three" starts, the second one is
  // after it, and a point past the end of a row asks for the end of that row.
  TEST_ASSERT_EQUAL_UINT16(8, ui::textbox_multiline_hit(box, text, end, false, 2, 8, 9));
  TEST_ASSERT_EQUAL_UINT16(14, ui::textbox_multiline_hit(box, text, end, false, 2, 8, 23));
  TEST_ASSERT_EQUAL_UINT16(18, ui::textbox_multiline_hit(box, text, end, false, 2, 300, 23));
  // **A finger below the last line is the end of the text** (0.85.2): the row it found has no letter, so there is no
  // letter to be beside and the caret goes after the last one, at whatever x the finger landed. It used to go to the
  // middle of the last line, which is not the height the person touched.
  TEST_ASSERT_EQUAL_UINT16(end, ui::textbox_multiline_hit(box, text, end, false, 2, 8, 200));
  TEST_ASSERT_EQUAL_UINT16(end, ui::textbox_multiline_hit(box, text, end, false, 2, 300, 200));
  // And a row that is there and has no letter in it is still a row: the caret goes to it, at the height of the finger.
  const char* gaps = "no\n\nsir";
  TEST_ASSERT_EQUAL_UINT16(3, ui::textbox_multiline_hit(box, gaps, 0, false, 2, 8, 23));
  TEST_ASSERT_EQUAL_UINT16(3, ui::textbox_multiline_hit(box, gaps, 0, false, 2, 300, 23));
  TEST_ASSERT_EQUAL_UINT16(4, ui::textbox_multiline_hit(box, gaps, 0, false, 2, 8, 37));
  TEST_ASSERT_EQUAL_UINT16(7, ui::textbox_multiline_hit(box, gaps, 0, false, 2, 300, 37));

  // **A wrapped row breaks at the last space that fits**: the room is eighty-four pixels and a letter is twelve, so
  // "aaaa" is the first row, the space is the break and the next row starts after it.
  int16_t narrow = -1;
  TEST_ASSERT_TRUE(ui::create(100, 60, 0, false, narrow));
  TEST_ASSERT_TRUE(ui::place(narrow, 0, 0));
  const char* words = "aaaa bbbb cccc";
  TEST_ASSERT_TRUE(ui::textbox_multiline_draw(narrow, words, 0, false, true, 0, 15, 0, 2));
  TEST_ASSERT_EQUAL_UINT16(0, ui::textbox_multiline_hit(narrow, words, 0, true, 2, 8, 9));
  TEST_ASSERT_EQUAL_UINT16(5, ui::textbox_multiline_hit(narrow, words, 0, true, 2, 8, 23));
  // Without the wrapping the same row is the whole line and the second row of the glass is not a row at all: a finger
  // there is below the last letter, and the end of the text is where it goes (0.85.2).
  TEST_ASSERT_EQUAL_UINT16(static_cast<uint16_t>(strlen(words)),
                           ui::textbox_multiline_hit(narrow, words, 0, false, 2, 8, 23));

  // A colour that is not a level of this panel is refused.
  TEST_ASSERT_FALSE(ui::textbox_multiline_draw(box, text, end, true, false, 16, 15, 0, 2));
  ui::release(narrow);
  ui::release(box);
}

// **A selector is a field with a question and an answer, and its door is the column of the triangle**: an open field keeps
// its paper and only that column goes to ink, and the frame gets the weight of the focus (docs/30, docs/90).
void test_a_selector_is_a_field_with_a_door_on_its_right() {
  fresh_view();
  int16_t field = -1;
  TEST_ASSERT_TRUE(ui::create(400, 60, 0, false, field));
  TEST_ASSERT_TRUE(ui::place(field, 0, 0));

  TEST_ASSERT_TRUE(ui::selector_draw(field, "Hora", "09:30", false, 0, 8, 15, 0, 3, false));
  // The field: a hairline of ink, paper inside, and the line of the column at 366.
  TEST_ASSERT_EQUAL_UINT8(0, view_level(0, 30));
  TEST_ASSERT_EQUAL_UINT8(15, view_level(2, 30));
  TEST_ASSERT_EQUAL_UINT8(0, view_level(366, 10));
  // **The column is paper while the list is not over the field**, and there is a triangle of ink in the middle.
  TEST_ASSERT_EQUAL_UINT8(15, view_level(370, 10));
  TEST_ASSERT_EQUAL_UINT8(0, view_level(383, 30));
  // **The question in the dim tone and the answer in the ink**: the label at the small size on the left, the value after it.
  int dim_text = 0;
  int ink_text = 0;
  for (uint16_t x = 13; x < 60; ++x) {
    for (uint16_t y = 20; y < 40; ++y) {
      if (view_level(x, y) == 8) ++dim_text;
    }
  }
  for (uint16_t x = 71; x < 200; ++x) {
    for (uint16_t y = 20; y < 40; ++y) {
      if (view_level(x, y) == 0) ++ink_text;
    }
  }
  TEST_ASSERT_GREATER_THAN(0, dim_text);
  TEST_ASSERT_GREATER_THAN(0, ink_text);

  // **An open field is paper and only its column goes to ink**: a field that goes dark from end to end reads as the page
  // going dark, which is what the owner said of the old one.
  TEST_ASSERT_TRUE(ui::selector_draw(field, "Hora", "09:30", true, 0, 8, 15, 0, 3, false));
  TEST_ASSERT_EQUAL_UINT8(0, view_level(370, 10));
  TEST_ASSERT_EQUAL_UINT8(15, view_level(383, 30));
  TEST_ASSERT_EQUAL_UINT8(15, view_level(2, 30));

  // **The frame of the focus is two pixels and it is the tone of the words**.
  TEST_ASSERT_TRUE(ui::selector_draw(field, "Hora", "09:30", false, 0, 8, 15, 0, 3, true));
  TEST_ASSERT_EQUAL_UINT8(0, view_level(1, 30));
  TEST_ASSERT_EQUAL_UINT8(15, view_level(3, 30));
  // **Nothing chosen is a value too**: the word the app says, drawn where a value would be.
  TEST_ASSERT_TRUE(ui::selector_draw(field, "Hora", "-", false, 0, 8, 15, 0, 3, false));
  int empty_text = 0;
  for (uint16_t x = 71; x < 200; ++x) {
    for (uint16_t y = 20; y < 40; ++y) {
      if (view_level(x, y) == 0) ++empty_text;
    }
  }
  TEST_ASSERT_GREATER_THAN(0, empty_text);
  // A colour that is not a level of this panel is refused.
  TEST_ASSERT_FALSE(ui::selector_draw(field, "Hora", "09:30", false, 16, 8, 15, 0, 3, false));
  ui::release(field);
}

// **A band of notifications stacks its cards from the bottom, the newest down**, says how many are waiting with a `+N`, and
// the cross of a card is the box a finger dismisses with (docs/30, docs/90).
void test_a_band_of_notifications_puts_the_newest_at_the_bottom() {
  fresh_view();
  int16_t band = -1;
  TEST_ASSERT_TRUE(ui::create(400, 200, 0, false, band));
  TEST_ASSERT_TRUE(ui::place(band, 0, 0));

  const ui::Notification cards[2] = {{"Saved", "your note"}, {"Wi-fi", "connected"}};
  TEST_ASSERT_TRUE(ui::notification_bar_draw(band, cards, 2, 2, 0, 8, 15, 0, 2, false));
  // Two cards of fifty-six pixels: the newest —"Wi-fi"— is the one at the bottom of the frame.
  TEST_ASSERT_EQUAL_UINT8(15, view_level(10, 150));
  TEST_ASSERT_EQUAL_UINT8(15, view_level(10, 100));
  // The line that separates the card from the cross, and the cross itself: there is ink in the box on the right.
  TEST_ASSERT_EQUAL_UINT8(0, view_level(356, 150));
  int cross = 0;
  for (uint16_t x = 369; x < 387; ++x) {
    for (uint16_t y = 163; y < 181; ++y) {
      if (view_level(x, y) == 0) ++cross;
    }
  }
  TEST_ASSERT_GREATER_THAN(4, cross);
  // **The cards the finger asks, counted from the bottom**: one is the newest and two is the one over it, and the column of
  // the cross is the one that dismisses.
  TEST_ASSERT_EQUAL_UINT8(1, ui::notification_bar_card_at(band, 2, 2, 2, 10, 150));
  TEST_ASSERT_EQUAL_UINT8(2, ui::notification_bar_card_at(band, 2, 2, 2, 10, 100));
  TEST_ASSERT_EQUAL_UINT8(0, ui::notification_bar_card_at(band, 2, 2, 2, 10, 20));
  TEST_ASSERT_TRUE(ui::notification_bar_close_at(band, 2, 2, 2, 380, 170));
  TEST_ASSERT_FALSE(ui::notification_bar_close_at(band, 2, 2, 2, 10, 150));

  // **What does not fit is not lost**: with five notices and two on the glass, three are waiting and the band says so.
  TEST_ASSERT_TRUE(ui::notification_bar_draw(band, cards, 2, 5, 0, 8, 15, 0, 2, false));
  int waiting = 0;
  for (uint16_t x = 12; x < 60; ++x) {
    for (uint16_t y = 64; y < 84; ++y) {
      if (view_level(x, y) == 8) ++waiting;
    }
  }
  TEST_ASSERT_GREATER_THAN(0, waiting);
  TEST_ASSERT_EQUAL_UINT8(1, ui::notification_bar_card_at(band, 2, 5, 2, 10, 150));

  // A colour that is not a level of this panel is refused.
  TEST_ASSERT_FALSE(ui::notification_bar_draw(band, cards, 2, 2, 16, 8, 15, 0, 2, false));
  ui::release(band);
}

// **A grid of more than forty-eight cells places its rows** (1.1.43): `icon_grid_cells` indexes a table of
// measures of `kMaxGridItems` and it was the only sister that did not cap the number of cells there, so a longer list
// than the table wrote over it and the counter of the page was left at zero: **no cell was placed** and the launcher
// of a board with more than forty-eight apps came out blank (the owner: *«the app hangs»*). What this case measures is the
// symptom: with the list of today's disk there has to be a page, a cell with a box and a foot that turns. **The number is
// kept by the case of `test_apps`** which compares the ceiling with the apps of the disk; this one measures that the page is made with a
// list as long as the real one (docs/30, docs/75, docs/90).
void test_a_grid_past_the_old_ceiling_still_places_its_cells() {
  fresh_view();
  int16_t grid = -1;
  TEST_ASSERT_TRUE(ui::create(300, 300, 0, false, grid));
  TEST_ASSERT_TRUE(ui::place(grid, 0, 0));

  // **Fifty-five, which is what the disk has today**: seven more than the ceiling of forty-eight that made the defect come out.
  static ui::GridItem cells[ui::kMaxGridItems];
  static char names[ui::kMaxGridItems][12];
  const uint8_t total = 55;
  for (uint8_t i = 0; i < total; ++i) {
    snprintf(names[i], sizeof(names[i]), "App%u", static_cast<unsigned>(i));
    cells[i].label = names[i];
    cells[i].mark = names[i];
  }
  TEST_ASSERT_TRUE(ui::icon_grid_draw(grid, cells, total, 1, 7, 3, 0, 8, 15, 2, true, true));

  // **The first cell of the page has a box**: with the counter at zero every cell was placed outside the frame and the
  // answer was false, which is the blank page (docs/90).
  uint16_t x = 0;
  uint16_t y = 0;
  uint16_t w = 0;
  uint16_t h = 0;
  TEST_ASSERT_TRUE_MESSAGE(ui::icon_grid_cell(grid, total, 1, 3, 2, 1, x, y, w, h), "the first cell has no box");
  TEST_ASSERT_GREATER_THAN(0, w);
  TEST_ASSERT_GREATER_THAN(0, h);
  // **And the page turns**: twelve cells of three columns with this box are one page of four rows, so the cell
  // thirteen is in the second one and the one that gives the turn is not zero (docs/30).
  TEST_ASSERT_GREATER_THAN_MESSAGE(0, ui::icon_grid_page_cell(grid, total, 1, 3, 2, 1), "there is no second page");
  // **And the cell the finger finds is the one the drawing put there**: the same arithmetic behind both (docs/30, docs/90).
  TEST_ASSERT_EQUAL_UINT8(1, ui::icon_grid_hit(grid, cells, total, 1, 3, 2, static_cast<uint16_t>(x + w / 2),
                                               static_cast<uint16_t>(y + h / 2)));

  ui::release(grid);
}

// **A grid is cells on pages and the page is where the cursor is**: the cell that is chosen is inverted, the cell the dial is
// on wears the ring, the name is ink even on a chosen cell, and the footer says which page it is —and a finger asks the same
// cells the paint put down, page included— (docs/30, docs/90).
void test_a_grid_puts_the_page_where_the_cursor_is() {
  fresh_view();
  int16_t grid = -1;
  TEST_ASSERT_TRUE(ui::create(300, 300, 0, false, grid));
  TEST_ASSERT_TRUE(ui::place(grid, 0, 0));

  const ui::GridItem cells[8] = {{"Notes", "N"}, {"Clock", "C"}, {"Files", "F"}, {"Paint", "P"},
                                 {"Music", "M"}, {"Radio", "R"}, {"Codes", "S"}, {"Maps", "G"}};
  // Three columns of a hundred pixels: the box of the mark is seventy-two, so a cell is a hundred and two pixels high and two
  // rows fit above the footer. The seventh cell is on the second page.
  TEST_ASSERT_TRUE(ui::icon_grid_draw(grid, cells, 8, 7, 7, 3, 0, 8, 15, 2, true, true));
  // **The cell that is chosen is inverted**: its box is ink from edge to edge and the mark is paper.
  TEST_ASSERT_EQUAL_UINT8(0, view_level(14, 40));
  TEST_ASSERT_EQUAL_UINT8(0, view_level(40, 40));
  int mark = 0;
  for (uint16_t x = 20; x < 80; ++x) {
    for (uint16_t y = 10; y < 70; ++y) {
      if (view_level(x, y) == 15) ++mark;
    }
  }
  TEST_ASSERT_GREATER_THAN(0, mark);
  // The cell next to it is not chosen: the frame is ink and the inside is paper.
  TEST_ASSERT_EQUAL_UINT8(0, view_level(114, 40));
  TEST_ASSERT_EQUAL_UINT8(15, view_level(140, 40));
  // **The ring of the dial is on the cell it is on**, inside the cell and away from its edge.
  TEST_ASSERT_EQUAL_UINT8(0, view_level(2, 2));
  TEST_ASSERT_EQUAL_UINT8(15, view_level(6, 6));
  // The name of a cell is ink, also when the cell is chosen.
  int names = 0;
  for (uint16_t x = 0; x < 100; ++x) {
    for (uint16_t y = 84; y < 100; ++y) {
      if (view_level(x, y) == 0) ++names;
    }
  }
  TEST_ASSERT_GREATER_THAN(0, names);

  // **The foot is the paginator of the system and its ink is the control's** (0.176.0, the owner: *«why is it so grey
  // el paginador?»*): it used to be the words `N / M` in the `dim` tone and now it is the strip of balls of `ui.dots`, in
  // black — the level of the words of the control (`color`) and not the one of a secondary word — in the band of the
  // design at the bottom of the grid. The page that is read is a solid ball and the other one is a ring.
  int solid = 0;
  int ring = 0;
  for (uint16_t x = 100; x < 200; ++x) {
    for (uint16_t y = 263; y < 300; ++y) {
      if (view_level(x, y) == 0) {
        ++solid;
        if (view_level(static_cast<uint16_t>(x + 1), y) == 15 &&
            view_level(static_cast<uint16_t>(x + 2), y) == 0) {
          ++ring;
        }
      }
    }
  }
  TEST_ASSERT_GREATER_THAN(0, solid);
  TEST_ASSERT_GREATER_THAN(0, ring);
  // And no grey of a secondary word is left in that band: the paginator is not a footnote.
  int grey = 0;
  for (uint16_t x = 0; x < 300; ++x) {
    for (uint16_t y = 263; y < 300; ++y) {
      if (view_level(x, y) == 8) ++grey;
    }
  }
  TEST_ASSERT_EQUAL_INT_MESSAGE(0, grey, "the foot of the grid is still drawn in the dim tone");

  // **The cells the finger asks, on the page that is on the glass**: the first of the two, the second, and nothing where the
  // page has no cell, on the footer or in the third column of the second row.
  TEST_ASSERT_EQUAL_UINT8(7, ui::icon_grid_hit(grid, cells, 8, 7, 3, 2, 50, 20));
  TEST_ASSERT_EQUAL_UINT8(8, ui::icon_grid_hit(grid, cells, 8, 7, 3, 2, 150, 20));
  TEST_ASSERT_EQUAL_UINT8(0, ui::icon_grid_hit(grid, cells, 8, 7, 3, 2, 250, 20));
  TEST_ASSERT_EQUAL_UINT8(0, ui::icon_grid_hit(grid, cells, 8, 7, 3, 2, 50, 150));
  TEST_ASSERT_EQUAL_UINT8(0, ui::icon_grid_hit(grid, cells, 8, 7, 3, 2, 50, 290));
  // With no cursor the grid is on the first page, and there the first cell is the first one.
  TEST_ASSERT_EQUAL_UINT8(1, ui::icon_grid_hit(grid, cells, 8, 0, 3, 2, 50, 20));

  // A colour that is not a level of this panel is refused.
  TEST_ASSERT_FALSE(ui::icon_grid_draw(grid, cells, 8, 7, 7, 3, 16, 8, 15, 2, true, true));

  // **Where a cell is, so an app can put a control of its own there** (0.105.0): the geometry of the paint and of the
  // finger, asked one cell at a time. Three columns of a hundred make a cell a hundred wide, and the two rows of the
  // page are a hundred and two high, so the seventh cell —the first of the second page— is the corner of the frame.
  uint16_t cx = 99;
  uint16_t cy = 99;
  uint16_t cw = 0;
  uint16_t ch = 0;
  TEST_ASSERT_TRUE(ui::icon_grid_cell(grid, 8, 7, 3, 2, 7, cx, cy, cw, ch));
  TEST_ASSERT_EQUAL_UINT16(0, cx);
  TEST_ASSERT_EQUAL_UINT16(0, cy);
  TEST_ASSERT_EQUAL_UINT16(100, cw);
  TEST_ASSERT_EQUAL_UINT16(102, ch);
  TEST_ASSERT_TRUE(ui::icon_grid_cell(grid, 8, 7, 3, 2, 8, cx, cy, cw, ch));
  TEST_ASSERT_EQUAL_UINT16(100, cx);
  TEST_ASSERT_EQUAL_UINT16(0, cy);
  // **A cell of a page the grid is not on has no place**: the app keeps its control out of the frame instead of
  // drawing it somewhere the frame says nothing about.
  TEST_ASSERT_FALSE(ui::icon_grid_cell(grid, 8, 7, 3, 2, 1, cx, cy, cw, ch));
  // And a place that is not a cell of the grid is not answered.
  TEST_ASSERT_FALSE(ui::icon_grid_cell(grid, 8, 7, 3, 2, 9, cx, cy, cw, ch));
  TEST_ASSERT_FALSE(ui::icon_grid_cell(grid, 8, 7, 3, 2, 0, cx, cy, cw, ch));
  ui::release(grid);
}

// **A move of the ring of a grid costs the cells it leaves and enters, and not the page** (0.177.3). The ring of a grid is
// the only thing that changes when the dial steps inside it —or when the walk gives it the focus, or takes it away—, and
// the paint of a grid covers the air between the cells, so what it owes is the rectangle the two cells span, **whole
// cells**: nine pictures painted again for one ring was what every step cost. A grid of entries owes nothing at all,
// because its cells are controls and each one paints its own ring; and a step that turns the page is the whole control,
// because the cells are laid out again and the footer says another number (docs/30, docs/90).
// **A cell is as tall as its own name** (0.200.67): a name that breaks into two rows makes its cell taller by one line and
// leaves the short name of the next row where it was —a row is as tall as its tallest cell and not one height for the whole
// control— (docs/30, docs/90).
static void test_a_name_that_breaks_makes_its_cell_taller() {
  fresh_view();
  int16_t grid = -1;
  TEST_ASSERT_TRUE(ui::create(300, 300, 0, false, grid));
  TEST_ASSERT_TRUE(ui::place(grid, 0, 0));
  // One column of three hundred: a name has two hundred and eighty pixels of room, so the long one is two rows at scale two.
  const ui::GridItem names[2] = {{"a name that is far too long to be one row of a cell", "N"}, {"B", "B"}};
  uint16_t x = 0;
  uint16_t y = 0;
  uint16_t w = 0;
  uint16_t h = 0;
  // The same cell with one line of name: the mark and a line, and the name is a prefix with three dots.
  TEST_ASSERT_TRUE(ui::icon_grid_cell(grid, 2, 1, 1, 2, 1, x, y, w, h, 1, names));
  const uint16_t one_line = h;
  TEST_ASSERT_TRUE(ui::icon_grid_cell(grid, 2, 1, 1, 2, 1, x, y, w, h, 2, names));
  TEST_ASSERT_EQUAL_UINT16(one_line + 14, h);  // one more row of the face at scale two
  // **And the short name keeps its own height**: it is a row of one cell, and nothing of the long one reaches it.
  TEST_ASSERT_TRUE(ui::icon_grid_cell(grid, 2, 1, 1, 2, 2, x, y, w, h, 2, names));
  TEST_ASSERT_EQUAL_UINT16(one_line, h);
  TEST_ASSERT_EQUAL_UINT16(one_line + 14, y);  // it starts under the tall one
  // **Zero lines is the whole name**: a cell can be taller than the page and then it is the page (a cell is never cut by
  // its own arithmetic).
  TEST_ASSERT_TRUE(ui::icon_grid_cell(grid, 2, 1, 1, 2, 1, x, y, w, h, 0, names));
  TEST_ASSERT_LESS_OR_EQUAL_UINT16(263, h);
  ui::release(grid);
}

// **A cell of an app is as tall as the app asked** (0.200.67): the height of a `ui.grid_entry` is what the grid measures
// with, so a cell with three rows of name under it is three rows tall while the one beside it is one —and the row the two
// make is the taller of them— (docs/30, docs/90).
static void test_a_cell_of_an_app_is_as_tall_as_it_asked() {
  fresh_view();
  int16_t grid = -1;
  TEST_ASSERT_TRUE(ui::create(300, 300, 0, false, grid));
  TEST_ASSERT_TRUE(ui::place(grid, 0, 0));
  int16_t short_cell = -1;
  int16_t tall_cell = -1;
  int16_t under = -1;
  TEST_ASSERT_TRUE(ui::create(100, 102, grid, false, short_cell));
  TEST_ASSERT_TRUE(ui::create(100, 130, grid, false, tall_cell));
  TEST_ASSERT_TRUE(ui::create(100, 102, grid, false, under));
  uint16_t x = 0;
  uint16_t y = 0;
  uint16_t w = 0;
  uint16_t h = 0;
  TEST_ASSERT_TRUE(ui::icon_grid_cell(grid, 3, 1, 2, 2, 1, x, y, w, h));
  TEST_ASSERT_EQUAL_UINT16(102, h);
  TEST_ASSERT_TRUE(ui::icon_grid_cell(grid, 3, 1, 2, 2, 2, x, y, w, h));
  TEST_ASSERT_EQUAL_UINT16(130, h);  // its own height and not the one of the row
  TEST_ASSERT_EQUAL_UINT16(150, x);  // beside the first one, in a column of a hundred and fifty
  TEST_ASSERT_EQUAL_UINT16(0, y);
  // The third one is under the tallest of the two: a row is the taller of its cells.
  TEST_ASSERT_TRUE(ui::icon_grid_cell(grid, 3, 1, 2, 2, 3, x, y, w, h));
  TEST_ASSERT_EQUAL_UINT16(0, x);
  TEST_ASSERT_EQUAL_UINT16(130, y);
  ui::release(short_cell);
  ui::release(tall_cell);
  ui::release(under);
  ui::release(grid);
}

// **The pages of a grid are walked, not multiplied** (0.200.67): with cells of different heights a page is not
// `columns * rows`, so the swipe asks which cell opens the next page and the finger asks the same walk where it landed.
static void test_the_pages_of_uneven_cells_are_walked() {
  fresh_view();
  int16_t grid = -1;
  TEST_ASSERT_TRUE(ui::create(300, 300, 0, false, grid));
  TEST_ASSERT_TRUE(ui::place(grid, 0, 0));
  // Two columns of cells of a hundred and thirty: a row is a hundred and thirty and two of them are two hundred and sixty of
  // the two hundred and sixty-three the grid has under its foot, so the third row opens a second page.
  int16_t kids[6] = {-1, -1, -1, -1, -1, -1};
  for (uint8_t i = 0; i < 6; ++i) TEST_ASSERT_TRUE(ui::create(100, 130, grid, false, kids[i]));
  // **The cell that opens the page after this one** is the fifth, which is what a swipe turns to.
  TEST_ASSERT_EQUAL_UINT8(5, ui::icon_grid_page_cell(grid, 6, 1, 2, 2, 1));
  // **The page after the last one is not one**, and neither is the one before the first.
  TEST_ASSERT_EQUAL_UINT8(0, ui::icon_grid_page_cell(grid, 6, 5, 2, 2, 1));
  TEST_ASSERT_EQUAL_UINT8(1, ui::icon_grid_page_cell(grid, 6, 5, 2, 2, -1));
  TEST_ASSERT_EQUAL_UINT8(0, ui::icon_grid_page_cell(grid, 6, 1, 2, 2, -1));
  // **El dit demana la fila i no l'alçada d'una cel·la**: the third cell is on the second row of the first page, and a
  // finger anywhere of that row —even under the short cell of it— is on a cell.
  TEST_ASSERT_EQUAL_UINT8(3, ui::icon_grid_hit(grid, nullptr, 6, 1, 2, 2, 10, 259));
  TEST_ASSERT_EQUAL_UINT8(0, ui::icon_grid_hit(grid, nullptr, 6, 1, 2, 2, 10, 265));  // the footer is not a cell
  // And the seventh cell of the second page is the corner of the page it is on.
  uint16_t x = 99;
  uint16_t y = 99;
  uint16_t w = 0;
  uint16_t h = 0;
  TEST_ASSERT_TRUE(ui::icon_grid_cell(grid, 6, 5, 2, 2, 5, x, y, w, h));
  TEST_ASSERT_EQUAL_UINT16(0, x);
  TEST_ASSERT_EQUAL_UINT16(0, y);
  ui::release(grid);
}

// **A label of many lines draws under itself** (0.200.67): the rows break at the last space that fits, a block of rows is
// placed by `valign`, and `ui.wrap_height` is the same break measured —which is what an app asks before it makes a control
// as tall as its own words— (docs/30, docs/90).
static void test_a_label_of_many_lines_draws_under_itself() {
  fresh_view();
  // **How tall a text is**: the test face is five by seven, so two rows at scale one are fourteen pixels.
  TEST_ASSERT_EQUAL_UINT16(7, ui::font_wrapped_height(-1, "B", 200, 1, 1));
  TEST_ASSERT_EQUAL_UINT16(0, ui::font_wrapped_height(-1, "", 200, 1, 1));
  TEST_ASSERT_GREATER_THAN(7, ui::font_wrapped_height(-1, "a b c d e f g h i j k l m n o p q r s t u v", 20, 1, 0));
  int16_t slot = -1;
  TEST_ASSERT_TRUE(ui::create(40, 40, 0, false, slot));
  TEST_ASSERT_TRUE(ui::place(slot, 10, 10));
  // **A text that does not fit one row is ink in the second one and not in the first alone**: the ink of a band of the
  // frame is counted and not a pixel of it, because what a glyph covers is the glyph's business.
  const auto ink_of = [](uint16_t top) {
    int ink = 0;
    for (uint16_t y = top; y < top + 7; ++y) {
      for (uint16_t x = 10; x < 50; ++x) {
        if (view_level(x, y) == 0) ++ink;
      }
    }
    return ink;
  };
  TEST_ASSERT_TRUE(ui::label_draw(slot, "a b c d e f g h i j k l", 0, 15, 0, 0, 1, 2));
  TEST_ASSERT_GREATER_THAN(0, ink_of(10));
  TEST_ASSERT_GREATER_THAN(0, ink_of(17));
  // One line and the same text is a prefix with three dots in the first row and paper under it.
  TEST_ASSERT_TRUE(ui::label_draw(slot, "a b c d e f g h i j k l", 0, 15, 0, 0, 1, 1));
  TEST_ASSERT_GREATER_THAN(0, ink_of(10));
  TEST_ASSERT_EQUAL_INT(0, ink_of(17));
  ui::release(slot);
}

void test_a_ring_of_a_grid_damages_the_cells_it_crosses() {
  fresh_view();
  int16_t grid = -1;
  // A grid without a view of its own: the paper of the page is this control's, painted into the view of the app.
  TEST_ASSERT_TRUE(ui::create(300, 300, 0, false, grid));
  TEST_ASSERT_TRUE(ui::place(grid, 0, 0));
  const ui::GridItem names[6] = {{"One", "1"}, {"Two", "2"}, {"Three", "3"},
                                 {"Four", "4"}, {"Five", "5"}, {"Six", "6"}};
  // Three columns of a hundred and a cell of a hundred and two: six cells are two rows, one page above the footer.
  // **What a step of the dial used to cost, measured**: the frame of the control, which is the whole page of pictures.
  TEST_ASSERT_TRUE(ui::icon_grid_draw(grid, names, 6, 1, 0, 3, 0, 8, 15, 2, true, true));
  ui::end_draw(grid);
  TEST_ASSERT_TRUE(ui::present());
  TEST_ASSERT_TRUE(ui::invalidate(grid));
  TEST_ASSERT_TRUE(ui::icon_grid_draw(grid, names, 6, 2, 0, 3, 0, 8, 15, 2, true, true));
  ui::end_draw(grid);
  TEST_ASSERT_EQUAL_UINT8(1, ui::damage_count());
  TEST_ASSERT_EQUAL_UINT16(300, ui::damage(0).w);
  TEST_ASSERT_EQUAL_UINT16(300, ui::damage(0).h);
  TEST_ASSERT_TRUE(ui::present());

  // **And what it costs now**: the ring is on the first cell, and the two cells it crosses are what is owed.
  TEST_ASSERT_TRUE(ui::icon_grid_draw(grid, names, 6, 1, 0, 3, 0, 8, 15, 2, true, true));
  ui::end_draw(grid);
  TEST_ASSERT_TRUE(ui::present());
  // **The witnesses**: one pixel of a tone the grid never paints, in the middle of the third cell and of the sixth. A paint
  // of those cells takes them away and a paint of the two cells that wear the ring leaves them alone.
  TEST_ASSERT_TRUE(ui::pixel(250, 40, 5, nullptr));
  TEST_ASSERT_TRUE(ui::pixel(250, 140, 5, nullptr));
  TEST_ASSERT_TRUE(ui::present());

  TEST_ASSERT_TRUE(ui::icon_grid_ring(grid, 6, 1, 2, true, 3, 2, true));
  TEST_ASSERT_TRUE(ui::icon_grid_draw(grid, names, 6, 2, 0, 3, 0, 8, 15, 2, true, true));
  ui::end_draw(grid);
  // **The damage is the two cells of the first row and nothing else**, one region and not two hundred by three hundred.
  TEST_ASSERT_EQUAL_UINT8(1, ui::damage_count());
  TEST_ASSERT_EQUAL_UINT16(0, ui::damage(0).x);
  TEST_ASSERT_EQUAL_UINT16(0, ui::damage(0).y);
  TEST_ASSERT_EQUAL_UINT16(200, ui::damage(0).w);
  TEST_ASSERT_EQUAL_UINT16(102, ui::damage(0).h);
  TEST_ASSERT_TRUE(ui::present());
  // The ring is on the second cell now and the first one is paper.
  TEST_ASSERT_EQUAL_UINT8(0, view_level(102, 2));
  TEST_ASSERT_EQUAL_UINT8(15, view_level(2, 2));
  // **And the cells the ring did not cross were not painted**: their witness is still there, which is the consequence of
  // the damage and not a number of it.
  TEST_ASSERT_EQUAL_UINT8(5, view_level(250, 40));
  TEST_ASSERT_EQUAL_UINT8(5, view_level(250, 140));

  // **A ring that goes does not turn the page either**: it is the cell it was on, and only that one. The cursor does not
  // move, so the cell is given twice and no page is compared.
  TEST_ASSERT_TRUE(ui::icon_grid_ring(grid, 6, 2, 2, false, 3, 2, true));
  TEST_ASSERT_TRUE(ui::icon_grid_draw(grid, names, 6, 2, 0, 3, 0, 8, 15, 2, false, true));
  ui::end_draw(grid);
  TEST_ASSERT_EQUAL_UINT8(1, ui::damage_count());
  TEST_ASSERT_EQUAL_UINT16(100, ui::damage(0).x);
  TEST_ASSERT_EQUAL_UINT16(100, ui::damage(0).w);

  // **A step that turns the page is the whole control**: the cells are laid out again and the footer says another page.
  TEST_ASSERT_TRUE(ui::present());
  TEST_ASSERT_FALSE(ui::icon_grid_ring(grid, 9, 6, 7, true, 3, 2, true));
  // **And a cursor that appears on another page turns it as well** (the case the suite found, `back 0 240`): the grid was
  // on the page of no cursor, which is the first one, and the cell the app put on it is on the second.
  TEST_ASSERT_FALSE(ui::icon_grid_ring(grid, 9, 0, 7, true, 3, 2, true));
  // And a grid of entries owes nothing: its cells are controls of the app and they paint their own ring.
  TEST_ASSERT_TRUE(ui::icon_grid_ring(grid, 6, 1, 2, true, 3, 2, false));
  TEST_ASSERT_EQUAL_UINT8(0, ui::damage_count());
  // A grid with no cells has nothing to measure, and a slot that is not there is not answered.
  TEST_ASSERT_FALSE(ui::icon_grid_ring(grid, 0, 1, 2, true, 3, 2, true));
  TEST_ASSERT_FALSE(ui::icon_grid_ring(-1, 6, 1, 2, true, 3, 2, true));
  ui::release(grid);
}

// **A sparkline is the shape of the window and not its numbers**: the bar of the biggest sample touches the top, the
// others are proportional to it, there is a gap between two bars, and **the second series is an outline** because the
// two are parts of one total and the ink is the only level a chart may use (docs/30, docs/90).
void test_a_sparkline_scales_to_the_peak_of_its_window() {
  fresh_view();
  int16_t chart = -1;
  TEST_ASSERT_TRUE(ui::create(120, 40, 0, false, chart));
  TEST_ASSERT_TRUE(ui::place(chart, 0, 0));

  const uint16_t samples[3] = {10, 20, 5};
  TEST_ASSERT_TRUE(ui::sparkline_draw(chart, samples, nullptr, 3, 0, 15));
  // Three bars of forty pixels: the first is half of the peak and the second is the peak.
  TEST_ASSERT_EQUAL_UINT8(0, view_level(10, 25));   // the first bar, at three quarters of the height
  TEST_ASSERT_EQUAL_UINT8(15, view_level(10, 15));  // above it
  TEST_ASSERT_EQUAL_UINT8(0, view_level(50, 2));    // the second is the peak and reaches the top
  TEST_ASSERT_EQUAL_UINT8(15, view_level(39, 30));  // the gap between the first and the second

  // **The peak of the window and not a fixed scale**: the same shape at another scale.
  const uint16_t other[3] = {100, 200, 50};
  TEST_ASSERT_TRUE(ui::sparkline_draw(chart, other, nullptr, 3, 0, 15));
  TEST_ASSERT_EQUAL_UINT8(0, view_level(10, 25));
  TEST_ASSERT_EQUAL_UINT8(15, view_level(10, 15));

  // **Two series**: the bottom one solid and the top one hollow, so the two parts of a total are told apart with
  // the ink of the frame and not with a colour.
  const uint16_t below[1] = {5};
  const uint16_t above[1] = {5};
  TEST_ASSERT_TRUE(ui::sparkline_draw(chart, below, above, 1, 0, 15));
  TEST_ASSERT_EQUAL_UINT8(0, view_level(20, 0));   // the line on top of the outline
  TEST_ASSERT_EQUAL_UINT8(15, view_level(20, 10)); // and the outline is empty inside
  TEST_ASSERT_EQUAL_UINT8(0, view_level(20, 30));  // the solid part, at the bottom

  TEST_ASSERT_FALSE(ui::sparkline_draw(chart, samples, nullptr, 3, 16, 15));
  ui::release(chart);
}

// **A chart says the numbers and the time, and not only the shape** (0.189.144): the sparkline is a strip of bars and says
// nothing about the values; the chart draws the frame, the three guides with their numbers in the band of the left, the line
// through the samples, the mark of the last one and the two hours of the window. The scale is the window's —not a fixed 0 to
// 100— and the air of one point never crosses the physical range of the series, which is the app's (docs/30, docs/90).
void test_a_chart_draws_the_scale_the_line_and_the_last_sample() {
  fresh_view();
  int16_t chart = -1;
  TEST_ASSERT_TRUE(ui::create(400, 260, 0, false, chart));
  TEST_ASSERT_TRUE(ui::place(chart, 0, 0));

  // The geometry is the control's, and the case asks it the way the paint does: the band of the numbers is the widest
  // label of the scale plus the reach of the guide, and the line of the face is what the top and the bottom keep.
  const int32_t band = ui::font_text_width(-1, "100%", 1) + 12;
  const int32_t line = ui::font_line_height(-1, 1);
  const int32_t x0 = band + 4;
  const int32_t x1 = 400 - 6;
  const int32_t y0 = line + 2;
  const int32_t y1 = 260 - line - 6;

  const int16_t values[3] = {90, 95, 100};
  const int32_t times[3] = {600, 630, 660};
  TEST_ASSERT_TRUE(ui::chart_draw(chart, values, times, 3, 0, 15, 1, "%", 0, 100, 0, "", "", 60, 0));

  // The frame, and the numbers of the band on its left.
  TEST_ASSERT_EQUAL_UINT8(0, view_level(x0 - 4, y0 - 2));
  int in_the_band = 0;
  for (int32_t y = 0; y < 260; ++y) {
    for (int32_t x = 0; x < x0 - 4; ++x) {
      if (view_level(static_cast<uint16_t>(x), static_cast<uint16_t>(y)) == 0) ++in_the_band;
    }
  }
  TEST_ASSERT_GREATER_THAN_INT_MESSAGE(20, in_the_band, "the scale has no numbers");

  // **The line goes through the three points**: 90 % is one of eleven rows above the bottom, 95 % is in the middle and 100 % is the
  // top of the plot, which is also where the guide of the highest value is.
  const int32_t row_90 = y1 - (1 * (y1 - y0)) / 11;
  const int32_t row_95 = y1 - (6 * (y1 - y0)) / 11;
  TEST_ASSERT_EQUAL_UINT8(0, view_level(static_cast<uint16_t>(x0), static_cast<uint16_t>(row_90)));
  TEST_ASSERT_EQUAL_UINT8(0, view_level(static_cast<uint16_t>((x0 + x1) / 2), static_cast<uint16_t>(row_95)));
  TEST_ASSERT_EQUAL_UINT8(15, view_level(static_cast<uint16_t>((x0 + x1) / 2), static_cast<uint16_t>(y0 + 10)));

  // **And the empty window has no line but it does have scale**: with no samples the same middle row is paper and the frame is still
  // drawn, which is what a page that has just been opened shows.
  TEST_ASSERT_TRUE(ui::chart_draw(chart, nullptr, nullptr, 0, 0, 15, 1, "%", 0, 100, 0, "", "", 60, 0));
  TEST_ASSERT_EQUAL_UINT8(15, view_level(static_cast<uint16_t>((x0 + x1) / 2), static_cast<uint16_t>(row_95)));
  TEST_ASSERT_EQUAL_UINT8(0, view_level(x0 - 4, y0 - 2));

  // **The physical range is not crossed by the air**: a series of 100 and 100 is drawn at the top of the plot and the number of the
  // guide is 100, not 101.
  const int16_t full[2] = {100, 100};
  const int32_t when[2] = {600, 660};
  TEST_ASSERT_TRUE(ui::chart_draw(chart, full, when, 2, 0, 15, 1, "%", 0, 100, 0, "", "", 60, 0));
  TEST_ASSERT_EQUAL_UINT8(0, view_level(static_cast<uint16_t>(x0), static_cast<uint16_t>(y0 + 1)));

  TEST_ASSERT_FALSE(ui::chart_draw(chart, values, times, 3, 16, 15, 1, "%", 0, 100, 0, "", "", 60, 0));
  ui::release(chart);
}

// **A pie is four slices at most and its tones are the control's**: two equal slices are the two halves of the disc,
// the first tone is the one the app chose and the second walks four steps from it, so a legend can say the same
// numbers (docs/30, docs/90).
void test_a_pie_is_two_halves_when_the_slices_are_equal() {
  fresh_view();
  int16_t pie = -1;
  TEST_ASSERT_TRUE(ui::create(120, 120, 0, false, pie));
  TEST_ASSERT_TRUE(ui::place(pie, 0, 0));

  const uint16_t slices[2] = {1, 1};
  TEST_ASSERT_TRUE(ui::pie_draw(pie, slices, 2, 0, 15));
  // The disc starts at twelve o'clock and turns clockwise: the right half is the first slice.
  TEST_ASSERT_EQUAL_UINT8(0, view_level(89, 60));
  TEST_ASSERT_EQUAL_UINT8(4, view_level(31, 60));
  TEST_ASSERT_EQUAL_UINT8(15, view_level(2, 2));  // the corner of the frame is not the pie

  // Four slices, the second one a quarter of the whole: the tone walks four steps per slice and the last one stops
  // at the white of the panel.
  const uint16_t four[4] = {2, 1, 1, 4};
  TEST_ASSERT_TRUE(ui::pie_draw(pie, four, 4, 0, 15));
  // The first slice is the quarter from twelve o'clock to three, and a point on the boundary at three belongs to the slice
  // that starts there: what is asked is a point inside the first quarter and not the one that ties.
  TEST_ASSERT_EQUAL_UINT8(0, view_level(80, 45));
  TEST_ASSERT_FALSE(ui::pie_draw(pie, slices, 2, 16, 15));
  ui::release(pie);
}

// **How tall a line is, asked and not guessed** (0.121.0): `font_text_width` was the half of the measurement
// an app had, and centring a glyph **vertically** needs the other one — `ui.text` puts the top of the line at
// `y`, so a key of the calculator centres its label with `y + (h - line_height) / 2`. The answer is the height
// of the face, and the two faces of this system do not agree: the five by seven of the flash is seven pixels
// of line per step and the bold face of outlines that the disk carries is eleven, which is why the number
// cannot be written in the app (docs/30, docs/92).
void test_the_line_height_of_a_face_is_what_centres_a_text() {
  boot_with_a_panel();
  // This emulator's disk carries no font, so the face is the table of the flash: seven pixels of line per step.
  const kernel::font::Face& face = kernel::font::system_face();
  TEST_ASSERT_EQUAL_UINT8(7, face.height);
  TEST_ASSERT_EQUAL_UINT16(7, ui::font_line_height(-1, 1));
  TEST_ASSERT_EQUAL_UINT16(21, ui::font_line_height(-1, 3));
  // A line of no steps is no line, and a scale of zero is the one the caller wrote by mistake.
  TEST_ASSERT_EQUAL_UINT16(0, ui::font_line_height(-1, 0));
  // **And it is the space a text puts down**: a text at a scale draws and leaves its box, which is what an
  // app centres against a key of the calculator (docs/30).
  fresh_view();
  TEST_ASSERT_TRUE(ui::canvas_text(0, 2, 3, "A", 3, 0, nullptr));
  TEST_ASSERT_EQUAL_UINT8(1, ui::damage_count());
}

// **A piece inside the box two others became leaves the map** (0.179.11): the map of what the glass owes holds no piece that
// another one covers, because a piece inside another is presented twice. It happens across qualities —two pieces of one
// quality are joined and the union swallows a third of another, which was not joined with them— and the joined box takes
// the strongest quality of what it holds, because a region is painted once.
void test_a_joined_box_swallows_the_pieces_it_covers(void) {
  fresh_view();
  TEST_ASSERT_TRUE(ui::clear(15, nullptr));
  TEST_ASSERT_TRUE(ui::present());
  // Two pieces of `du` with one pixel of air, which is a join; the third is of `gl16` and sits in that pixel.
  TEST_ASSERT_TRUE(ui::fill_rect(10, 10, 10, 10, 0, "du"));
  TEST_ASSERT_TRUE(ui::fill_rect(10, 20, 10, 1, 5, "gl16"));
  TEST_ASSERT_EQUAL_UINT8(2, ui::damage_count());
  TEST_ASSERT_TRUE(ui::fill_rect(10, 21, 10, 10, 0, "du"));
  // **One region and not two**: the two of `du` are one paint, and the piece of `gl16` inside it is that paint too.
  TEST_ASSERT_EQUAL_UINT8(1, ui::damage_count());
  TEST_ASSERT_EQUAL_UINT16(10, ui::damage(0).x);
  TEST_ASSERT_EQUAL_UINT16(10, ui::damage(0).y);
  TEST_ASSERT_EQUAL_UINT16(10, ui::damage(0).w);
  TEST_ASSERT_EQUAL_UINT16(21, ui::damage(0).h);
  // **And the box is painted with the strongest quality it holds**, which is the one that cannot look wrong of the two.
  TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(hal::UpdateMode::kGl16), static_cast<uint8_t>(ui::damage(0).mode));
  TEST_ASSERT_TRUE(ui::present());
  TEST_ASSERT_EQUAL_UINT8(0, ui::damage_count());
}

// **A box turned over: every level becomes its opposite** (0.178.0). It is the drawing that says "this is the one that will
// answer" on this glass —a selected cell is a black block and not a grey one— and what it turns over is **what is already
// there**: the paper of a picture, its greys, the letter between them. The old project turned its selected cell over with
// one call and that is why its icons had no white box on the block; here it is a primitive of the page and of a canvas of
// the app (docs/30, docs/92).
void test_an_invert_turns_the_inks_of_a_box(void) {
  fresh_view();
  TEST_ASSERT_TRUE(ui::clear(15, nullptr));
  // A box of ink and a box of a grey, with paper between them.
  TEST_ASSERT_TRUE(ui::fill_rect(10, 10, 20, 20, 0, nullptr));
  TEST_ASSERT_TRUE(ui::fill_rect(40, 10, 20, 20, 5, nullptr));
  TEST_ASSERT_TRUE(ui::present());
  TEST_ASSERT_EQUAL_UINT8(0, view_level(20, 20));
  TEST_ASSERT_EQUAL_UINT8(5, view_level(50, 20));
  TEST_ASSERT_EQUAL_UINT8(15, view_level(35, 20));

  // **The turn-over of the ink box**: it becomes paper and the grey one is not touched.
  TEST_ASSERT_TRUE(ui::invert(10, 10, 20, 20, nullptr));
  TEST_ASSERT_EQUAL_UINT8(15, view_level(20, 20));
  TEST_ASSERT_EQUAL_UINT8(5, view_level(50, 20));
  TEST_ASSERT_EQUAL_UINT8(1, ui::damage_count());
  TEST_ASSERT_EQUAL_UINT16(10, ui::damage(0).x);
  TEST_ASSERT_EQUAL_UINT16(20, ui::damage(0).w);
  TEST_ASSERT_TRUE(ui::present());

  // **A grey is its opposite and not a black**: five becomes ten, which is the difference between turning a box over and
  // painting it in ink.
  TEST_ASSERT_TRUE(ui::invert(40, 10, 20, 20, nullptr));
  TEST_ASSERT_EQUAL_UINT8(10, view_level(50, 20));
  TEST_ASSERT_TRUE(ui::present());
  // And twice is once: the same box turned over again is what it was.
  TEST_ASSERT_TRUE(ui::invert(10, 10, 20, 20, nullptr));
  TEST_ASSERT_EQUAL_UINT8(0, view_level(20, 20));
  TEST_ASSERT_TRUE(ui::present());

  // **The box is cut at what the control owes**, the same rule as every primitive: a canvas that owes a corner does not
  // turn over the rest of itself when the app asks for a bigger box.
  int16_t canvas = ui::kNoSlot;
  TEST_ASSERT_TRUE(ui::create(60, 60, 0, true, canvas));  // a canvas of the app, with a buffer of its own
  TEST_ASSERT_TRUE(ui::place(canvas, 100, 100));
  TEST_ASSERT_TRUE(ui::canvas_fill_rect(canvas, 0, 0, 60, 60, 15, nullptr));
  // **A canvas that was just made owes its whole box**, and the system paints it and closes the box: only then does the app
  // owe a corner, which is what this half is about.
  TEST_ASSERT_TRUE(ui::end_draw(canvas));
  TEST_ASSERT_TRUE(ui::present());
  TEST_ASSERT_TRUE(ui::invalidate_rect(canvas, 0, 0, 10, 10));
  TEST_ASSERT_TRUE(ui::begin_draw(canvas));
  TEST_ASSERT_TRUE(ui::canvas_invert(canvas, 0, 0, 60, 60, nullptr));
  TEST_ASSERT_TRUE(ui::end_draw(canvas));
  TEST_ASSERT_TRUE(ui::present());
  TEST_ASSERT_EQUAL_UINT8(0, view_level(102, 102));   // the corner it owed, turned over
  TEST_ASSERT_EQUAL_UINT8(15, view_level(150, 150));  // the rest of its paper, as it was
  // A name that is not a quality of this glass is refused, like every other primitive.
  TEST_ASSERT_FALSE(ui::canvas_invert(canvas, 0, 0, 60, 60, "not-a-mode"));
  TEST_ASSERT_FALSE(ui::invert(0, 0, 10, 10, "not-a-mode"));
  ui::release(canvas);
}

// **A picture on a dark page is inverted as it is copied** (0.137.0, docs/46 C9): what the book keeps is the picture as
// the file says it —paper white, ink black— and on a page whose paper is black a plate that kept its white paper would be
// a hole in the page. The invention costs the pass that copies the pixels and no second decode of the file.
void test_a_bitmap_on_a_dark_page_comes_inverted() {  boot_with_a_panel();
  ui::attach();
  TEST_ASSERT_TRUE(ui::clear(0, "gc16"));  // the paper of a dark page
  int16_t slot = ui::kNoSlot;
  TEST_ASSERT_TRUE(ui::create(8, 4, -1, true, slot));
  TEST_ASSERT_TRUE(ui::place(slot, 0, 0));
  // One row of four pixels, two in a byte: two of level 0 and two of level 15.
  const uint8_t bits[2] = {0x00, 0xFF};
  TEST_ASSERT_TRUE(ui::canvas_bitmap(slot, 0, 0, 4, 1, bits, 2, "gc16", true));
  TEST_ASSERT_TRUE(ui::present());
  // **The paper of the picture is the paper of the page**: what was black is white and the other way round.
  TEST_ASSERT_EQUAL_UINT8(15, view_level(0, 0));
  TEST_ASSERT_EQUAL_UINT8(15, view_level(1, 0));
  TEST_ASSERT_EQUAL_UINT8(0, view_level(2, 0));
  TEST_ASSERT_EQUAL_UINT8(0, view_level(3, 0));
  // And the same block on a page that is paper keeps the levels of the file, which is the page of every day.
  TEST_ASSERT_TRUE(ui::canvas_bitmap(slot, 0, 1, 4, 1, bits, 2, "gc16", false));
  TEST_ASSERT_TRUE(ui::present());
  TEST_ASSERT_EQUAL_UINT8(0, view_level(0, 1));
  TEST_ASSERT_EQUAL_UINT8(15, view_level(2, 1));
  ui::release(slot);
}

// **The page of a book paints with the ink it is given** (0.137.0, docs/46 C9): the level used to be a zero written in
// `book.cpp` and the dark page is the same page with that level white, so what this asks is that the level of the call
// reaches the glass and that nothing else of the page changed.
void test_a_page_of_a_book_paints_with_the_ink_it_is_given() {
  boot_with_a_panel();
  ui::attach();
  int16_t slot = ui::kNoSlot;
  TEST_ASSERT_TRUE(ui::create(120, 40, -1, true, slot));
  TEST_ASSERT_TRUE(ui::place(slot, 0, 0));

  epub::Item word = {};
  word.kind = epub::Item::kWord;
  word.text = 0;
  word.x = 4;
  word.y = 4;
  word.face = epub::kFaceBody;
  word.scale = 4;
  const char words[] = "A";

  // **The dark page**: the paper is black and the ink is white, and the paper of the canvas is the app's —it is the one
  // that clears it, because the page only puts the ink down (docs/46, A5).
  TEST_ASSERT_TRUE(ui::canvas_clear(slot, 0, "gc16"));
  const ui::PageFonts fonts;
  TEST_ASSERT_TRUE(ui::canvas_book_page(slot, &word, words, 1, fonts, 15, "gc16"));
  TEST_ASSERT_TRUE(ui::present());
  bool white_ink = false;
  for (uint16_t y = 0; y < 40 && !white_ink; ++y) {
    for (uint16_t x = 0; x < 120 && !white_ink; ++x) {
      if (view_level(x, y) == 15) white_ink = true;
    }
  }
  TEST_ASSERT_TRUE_MESSAGE(white_ink, "the page of a book did not paint with the ink it was given");
  TEST_ASSERT_EQUAL_UINT8(0, view_level(119, 39));  // and the paper of the page is the black it was cleared to

  // **And the page of every day** is the same call with the ink at zero: black words on the paper of the canvas.
  TEST_ASSERT_TRUE(ui::canvas_clear(slot, 15, "gc16"));
  TEST_ASSERT_TRUE(ui::canvas_book_page(slot, &word, words, 1, fonts, 0, "gc16"));
  TEST_ASSERT_TRUE(ui::present());
  bool black_ink = false;
  for (uint16_t y = 0; y < 40 && !black_ink; ++y) {
    for (uint16_t x = 0; x < 120 && !black_ink; ++x) {
      if (view_level(x, y) == 0) black_ink = true;
    }
  }
  TEST_ASSERT_TRUE_MESSAGE(black_ink, "the page of a book did not paint its ink");
  TEST_ASSERT_EQUAL_UINT8(15, view_level(119, 39));
  ui::release(slot);
}

// **`LUNOK_TEST=<name>` runs one case and `LUNOK_FROM=<name>` starts the run there** (0.189.139): Unity has no filter
// of its own, and the reds of this suite only appear *after* other cases have run, so finding which predecessor leaves
// the state behind means asking for a suffix of the run and not for a single case.
static const char* g_only = nullptr;
static const char* g_from = nullptr;
static bool g_started = false;

static bool runs_now(const char* name) {
  if (g_only != nullptr && g_only[0] != '\0') return strcmp(g_only, name) == 0;
  if (g_from != nullptr && g_from[0] != '\0') {
    if (!g_started && strcmp(g_from, name) == 0) g_started = true;
    return g_started;
  }
  return true;
}

#undef RUN_TEST
#define RUN_TEST(func)                            \
  do {                                            \
    if (runs_now(#func)) {                        \
      UnityDefaultTestRun(func, #func, __LINE__); \
    }                                             \
  } while (0)

// **The band grows and shrinks with a swipe of the finger** (27/12/2026, the owner: *«Fer que el teclat pugui créixer o
// encongir-se segons les necessitats del usuari. Només farem 1 pas més petit i un dit més llarg · Swipe amunt començant
// sobre el teclat => ampliar teclat · Swipe avall que acaba sobre el teclat => encongir teclat»*): a swipe down that ends on
// the keys makes them one step shorter —and gives rows back to the page—, a swipe up that begins on them makes them
// taller again, and a swipe that crosses a key types no letter at all: the key is pressed when the finger lifts and not
// when it lands (docs/30, docs/90).
static void test_the_band_grows_and_shrinks_with_a_swipe() {
  fresh_view();
  TEST_ASSERT_TRUE(ui::keyboard_show(ui::kKeyboardAlpha));
  TEST_ASSERT_TRUE(ui::present());
  const uint16_t normal = ui::keyboard_height();
  const uint16_t page_before = ui::height();
  const auto top_now = [&]() { return static_cast<uint16_t>(ui::canvas().height - ui::keyboard_height()); };
  const auto ink_in = [&](uint16_t x0, uint16_t y0) {
    int ink = 0;
    for (uint16_t x = x0; x < x0 + 96; ++x) {
      for (uint16_t y = y0; y < y0 + 36; ++y) {
        if (view_level(x, y) == 0) ++ink;
      }
    }
    return ink;
  };
  // **A swipe up that begins on a key of the band grows it and types nothing**: the finger comes down on the capitals key
  // of the third row and walks sixty pixels up before it lifts (docs/90). The band is at its two fifths on this glass, so
  // the size does not change here —what changes is the step it is at— and the letters are the ones of before.
  const int lower = ink_in(192, static_cast<uint16_t>(top_now() + 4));
  TEST_ASSERT_GREATER_THAN(0, lower);
  const uint16_t row = static_cast<uint16_t>(ui::keyboard_height() / 4);
  const uint16_t top = top_now();
  TEST_ASSERT_TRUE(ui::keyboard_touch(72, static_cast<uint16_t>(top + 2 * row + 20), true));
  TEST_ASSERT_TRUE(ui::keyboard_touch(72, static_cast<uint16_t>(top + 2 * row + 0), true));
  TEST_ASSERT_TRUE(ui::keyboard_touch(72, static_cast<uint16_t>(top + 2 * row - 60), true));
  ui::keyboard_touch(0, 0, false);
  TEST_ASSERT_TRUE(ui::present());
  TEST_ASSERT_EQUAL_INT_MESSAGE(lower, ink_in(192, static_cast<uint16_t>(top_now() + 4)),
                                "a swipe that began on a key typed its letter");
  // **The swipe down that ends over the band gives the page its rows back**: the finger came down on the page, walked
  // down and ended on the keys (docs/30, docs/90).
  TEST_ASSERT_TRUE_MESSAGE(ui::keyboard_took_the_swipe(static_cast<uint16_t>(top_now() + 20), 0, 60),
                           "a swipe down that ended over the band did not take it");
  TEST_ASSERT_EQUAL_UINT16_MESSAGE(normal, ui::keyboard_height(), "the first step down is the one the glass was holding");
  TEST_ASSERT_TRUE_MESSAGE(ui::keyboard_took_the_swipe(static_cast<uint16_t>(top_now() + 20), 0, 60),
                           "the band did not take the smallest step");
  const uint16_t shrunk = ui::keyboard_height();
  TEST_ASSERT_LESS_THAN_MESSAGE(normal, shrunk, "the band did not shrink");
  TEST_ASSERT_GREATER_THAN_MESSAGE(page_before, ui::height(), "the page did not get its rows back");
  // **At the smallest step there is nothing to take**: the swipe down is the page's again, so a page that is scrolled
  // down to the band keeps its drag (docs/30, docs/90).
  TEST_ASSERT_FALSE_MESSAGE(ui::keyboard_took_the_swipe(static_cast<uint16_t>(top_now() + 20), 0, 60),
                            "the band kept a swipe with nothing to shrink");
  TEST_ASSERT_EQUAL_UINT16_MESSAGE(shrunk, ui::keyboard_height(), "the band went below its smallest size");
  // **And a swipe up from the smallest step grows it back**, one step, to the size the glass allows (docs/90).
  TEST_ASSERT_TRUE(ui::keyboard_touch(72, static_cast<uint16_t>(top_now() + 2 * static_cast<uint16_t>(shrunk / 4) + 20),
                                      true));
  TEST_ASSERT_TRUE(ui::keyboard_touch(72, static_cast<uint16_t>(top_now() + 2 * static_cast<uint16_t>(shrunk / 4) - 60),
                                      true));
  ui::keyboard_touch(0, 0, false);
  TEST_ASSERT_TRUE(ui::present());
  TEST_ASSERT_GREATER_THAN_MESSAGE(shrunk, ui::keyboard_height(), "the swipe up did not grow the band");
  TEST_ASSERT_EQUAL_UINT16_MESSAGE(normal, ui::keyboard_height(), "the band did not come back to its own size");
  // **And a finger that only rests on the key presses it when it lifts** (27/12/2026): the capitals turn on, which is the
  // same key a swipe just crossed without typing anything (docs/30, docs/90).
  TEST_ASSERT_TRUE(ui::keyboard_took_the_swipe(static_cast<uint16_t>(top_now() + 20), 0, 60));
  const int small_lower = ink_in(192, static_cast<uint16_t>(top_now() + 4));
  TEST_ASSERT_TRUE(ui::keyboard_touch(72, static_cast<uint16_t>(top_now() + 2 * static_cast<uint16_t>(ui::keyboard_height() / 4) + 20),
                                      true));
  ui::keyboard_touch(0, 0, false);
  TEST_ASSERT_TRUE(ui::present());
  TEST_ASSERT_GREATER_THAN_MESSAGE(small_lower, ink_in(192, static_cast<uint16_t>(top_now() + 4)),
                                   "the finger that rested on the key pressed nothing");
  TEST_ASSERT_TRUE(ui::keyboard_hide());
}

// **The band of the letter written by hand** (0.192.71, the owner: *«You have to create a new keyboard for software: "Handwrite". The keyboard has two
// panels over its whole surface, one band for numbers and symbols, the other for letters … The user makes the stroke letter by letter»*):
// the band is not a grid of keys but two surfaces where a finger draws: what is looked at here is that the contact of the two
// surfaces belongs to the band and not to the page, and that the foot is of keys and not of drawing. The path of a stroke —the frames of the chip and the
// glyph that comes out of it, with the pause of 1.2 seconds that closes it— is tried in `test_touch`, which has the real panel (0.192.88, docs/30).
static void test_the_hand_band_keeps_the_finger_of_its_surfaces_and_the_foot_is_keys() {
  fresh_view();
  TEST_ASSERT_TRUE(ui::keyboard_select("handwrite"));
  TEST_ASSERT_TRUE(ui::keyboard_show(ui::kKeyboardAlpha));
  TEST_ASSERT_TRUE(ui::keyboard_visible());
  // **The band is tall and what is left belongs to the page**: three hundred and seventy-two pixels of two surfaces and a line.
  TEST_ASSERT_EQUAL_UINT16(372, ui::keyboard_height());
  const uint16_t top = static_cast<uint16_t>(ui::canvas().height - ui::keyboard_height());
  TEST_ASSERT_EQUAL_UINT16(top, ui::height());
  TEST_ASSERT_TRUE(ui::present());
  // **The two pixels of ink that say where the page ends** and the paper underneath.
  TEST_ASSERT_EQUAL_UINT8(0, view_level(4, top));
  TEST_ASSERT_EQUAL_UINT8(15, view_level(2, static_cast<uint16_t>(top + 60)));
  // **A finger on the page above does not belong to the band**.
  TEST_ASSERT_FALSE(ui::keyboard_touch(100, static_cast<uint16_t>(top - 2), true));

  // **A finger on the two surfaces belongs to the band and not to the page** (0.192.88): the surfaces are the capture's —the kernel keeps
  // the frames of the path and the band draws them in its turn—, and what this test looks at here is that the contact stays in the
  // band: the page underneath does not see it. The whole path, with the chip of the screen and the glyph that comes out of it, is tried in `test_touch`, which is
  // where there is a real panel (docs/30, docs/50, docs/90).
  TEST_ASSERT_TRUE(ui::keyboard_touch(100, static_cast<uint16_t>(top + 100), true));
  TEST_ASSERT_TRUE(ui::keyboard_touch(120, static_cast<uint16_t>(top + 120), true));
  TEST_ASSERT_TRUE(ui::keyboard_touch(140, static_cast<uint16_t>(top + 140), true));
  ui::keyboard_touch(0, 0, false);

  // **And the foot is of keys and not of drawing**: a finger on the space bar types and does not add a point of a letter.
  kernel::hand::glyph().clear();
  TEST_ASSERT_TRUE(ui::keyboard_touch(300, static_cast<uint16_t>(top + 340), true));
  TEST_ASSERT_EQUAL_UINT16(0, kernel::hand::glyph().count);
  ui::keyboard_touch(0, 0, false);

  // **And the keyboard goes back to being the one of the rest of the house** for the tests that come: the band goes down first, because a keyboard
  // that is changed without going down leaves the one after it with its height and the page of the tests that come would not fit.
  TEST_ASSERT_TRUE(ui::keyboard_hide());
  TEST_ASSERT_TRUE(ui::keyboard_select("qwerty"));
}

int main(int argc, char** argv) {
  (void)argc;
  (void)argv;
  g_only = getenv("LUNOK_TEST");
  g_from = getenv("LUNOK_FROM");
  UNITY_BEGIN();
  RUN_TEST(test_without_an_app_there_is_no_view);
  RUN_TEST(test_the_canvas_is_the_glass_and_starts_white);
  RUN_TEST(test_drawing_stays_on_the_canvas_and_leaves_damage);
  RUN_TEST(test_present_sends_the_damage_with_its_quality);
  RUN_TEST(test_two_qualities_are_one_paint_when_the_glass_says_so);
  RUN_TEST(test_the_boxes_of_a_start_go_up_over_the_picture_and_the_page_after);
  RUN_TEST(test_a_start_under_a_picture_does_not_clean_the_glass_first);
  RUN_TEST(test_damage_of_the_same_quality_merges);
  RUN_TEST(test_present_with_a_quality_overrides_the_damage);
  RUN_TEST(test_the_damage_is_translated_to_where_the_view_sits);
  RUN_TEST(test_the_damage_is_cut_at_the_edge_of_the_glass);
  RUN_TEST(test_a_clear_is_the_whole_view);
  RUN_TEST(test_a_pixel_is_one_nibble);
  RUN_TEST(test_a_region_at_an_odd_x_lands_where_it_says);
  RUN_TEST(test_drawing_outside_the_view_is_dropped);
  RUN_TEST(test_an_unknown_quality_is_refused);
  RUN_TEST(test_a_flood_of_regions_becomes_one_paint);
  RUN_TEST(test_a_resize_makes_a_white_canvas_of_another_size);
  RUN_TEST(test_a_view_of_nothing_is_refused);
  RUN_TEST(test_a_child_canvas_lands_where_it_is_placed);
  RUN_TEST(test_a_canvas_is_cut_at_its_border);
  RUN_TEST(test_a_page_that_clears_itself_asks_its_controls_to_draw_again);
  RUN_TEST(test_a_canvas_that_paints_nothing_composes_nothing);
  RUN_TEST(test_the_views_are_as_many_as_the_memory_gives_and_are_given_back);
  RUN_TEST(test_a_view_made_again_takes_the_canvases_with_it);
  RUN_TEST(test_a_line_is_a_line_and_costs_one_region);
  RUN_TEST(test_a_frame_an_empty_inside_and_a_disc_a_full_one);
  RUN_TEST(test_a_text_is_cut_at_the_canvas_border);
  RUN_TEST(test_the_primitives_are_on_the_view_too);
  RUN_TEST(test_a_canvas_can_hold_another_one_and_lands_inside_it);
  RUN_TEST(test_children_are_layers_in_the_order_they_were_added);
  RUN_TEST(test_a_canvas_has_one_father_and_cannot_hold_itself);
  RUN_TEST(test_a_canvas_is_only_drawn_when_something_changed);
  RUN_TEST(test_a_redraw_is_cut_to_the_box_the_control_owes);
  RUN_TEST(test_a_control_without_a_view_is_a_frame_in_the_tree);
  RUN_TEST(test_a_control_without_a_view_paints_on_the_one_that_holds_it);
  RUN_TEST(test_a_canvas_that_goes_away_is_clean_before_it_is_freed);
  RUN_TEST(test_a_canvas_takes_its_children_with_it_when_it_goes);
  RUN_TEST(test_a_father_that_goes_away_owes_one_rectangle_not_one_per_child);
  RUN_TEST(test_a_page_that_paints_itself_keeps_the_hole_for_the_app);
  RUN_TEST(test_the_window_shows_the_glass_in_the_colours_of_the_panel);
  RUN_TEST(test_a_du_of_the_whole_glass_is_painted_as_a_wash);
  RUN_TEST(test_a_present_of_the_system_keeps_the_quality_the_app_named);
  RUN_TEST(test_the_ink_of_a_box_brings_two_levels_and_the_whole_view_does_not);
  RUN_TEST(test_the_ink_of_a_du_keeps_a_trace_and_a_gc16_cleans_it);
  RUN_TEST(test_a_gld16_leaves_a_trace_and_a_gc16_takes_it_away);
  RUN_TEST(test_ink_clean_lands_on_the_level_without_dirt_or_grain);
  RUN_TEST(test_the_trace_of_a_rich_page_is_richer_than_a_flat_one);
  RUN_TEST(test_a_paint_takes_the_time_of_its_quality);
  RUN_TEST(test_with_the_waits_off_a_paint_is_instant_and_still_leaves_ink);
  RUN_TEST(test_a_page_costs_what_the_board_says_a_page_costs);
  RUN_TEST(test_an_a2_flashes_the_page_before_the_image_arrives);
  RUN_TEST(test_a_gc16_blinks_before_the_image_arrives);
  RUN_TEST(test_the_glass_is_walked_while_the_paint_waits);
  RUN_TEST(test_only_the_board_that_has_a_glass_announces_one);
  RUN_TEST(test_the_t_koala_model_is_one_light_a_slot_and_four_megabytes_of_psram);
  RUN_TEST(test_a_pixel_of_the_window_lands_in_the_middle_of_its_block);
  RUN_TEST(test_a_page_that_is_not_the_frame_of_the_chip);
  RUN_TEST(test_the_window_is_the_page_at_the_scale_that_fits_or_the_one_asked_for);
  RUN_TEST(test_a_label_cuts_its_text_with_three_dots);
  RUN_TEST(test_a_label_places_its_line_by_alignment);
  RUN_TEST(test_a_button_sits_on_its_shadow_and_sinks_when_it_is_pressed);
  RUN_TEST(test_a_checkbox_is_the_switch_of_the_clipart);
  RUN_TEST(test_a_checkbox_that_redraws_asks_its_child_to_draw_again);
  RUN_TEST(test_a_progress_bar_fills_a_prefix_of_its_track);
  RUN_TEST(test_a_slider_puts_the_knob_where_the_value_says);
  RUN_TEST(test_a_row_puts_its_detail_on_the_right_and_inverts_when_it_is_marked);
  RUN_TEST(test_a_cell_can_claim_a_percentage_of_the_box);
  RUN_TEST(test_a_panel_stacks_its_children_in_a_column);
  RUN_TEST(test_a_row_panel_splits_the_width_and_stretches_the_height);
  RUN_TEST(test_the_table_of_canvases_is_what_the_memory_holds);
  RUN_TEST(test_the_table_of_canvases_grows_and_comes_back_down);
  RUN_TEST(test_a_strip_of_tabs_has_no_line_under_the_chosen_one);
  RUN_TEST(test_a_button_is_the_drawing_of_the_paper_project);
  RUN_TEST(test_the_dots_of_a_page_draw_nothing_when_there_is_one_page);
  RUN_TEST(test_the_dots_of_a_page_are_the_strip_of_the_paper_project);
  RUN_TEST(test_the_dots_of_a_page_keep_the_open_one_inside_a_narrow_strip);
  RUN_TEST(test_the_dots_of_a_page_say_that_there_are_more_with_marks);
  RUN_TEST(test_the_dots_of_a_page_count_the_pages_of_a_chapter);
  RUN_TEST(test_a_list_measures_its_pages_with_one_arithmetic);
  RUN_TEST(test_a_list_draws_one_page_and_says_which_one_it_is);
  RUN_TEST(test_the_foot_of_a_list_is_the_paginator_of_the_system);
  RUN_TEST(test_the_keyboards_are_children_of_one_parent_and_are_chosen_by_name);
  RUN_TEST(test_a_textbox_keeps_the_caret_on_the_glass);
  RUN_TEST(test_a_textbox_under_a_card_comes_back_when_the_card_goes);
  RUN_TEST(test_the_window_of_a_textbox_carries_the_width_of_the_tail);
  RUN_TEST(test_the_cross_of_a_text_box_takes_its_room_from_the_text);
  RUN_TEST(test_the_cross_of_a_text_box_goes_away_with_the_clean_pass);
  RUN_TEST(test_a_button_without_a_frame_is_its_mark_and_turns_over);
  RUN_TEST(test_a_key_with_a_word_puts_the_mark_where_it_says);
  RUN_TEST(test_a_dialog_wraps_its_message_and_has_two_doors);
  RUN_TEST(test_a_sparkline_scales_to_the_peak_of_its_window);
  RUN_TEST(test_a_chart_draws_the_scale_the_line_and_the_last_sample);
  RUN_TEST(test_a_pie_is_two_halves_when_the_slices_are_equal);
  RUN_TEST(test_the_line_height_of_a_face_is_what_centres_a_text);
  RUN_TEST(test_a_calendar_puts_the_first_day_where_the_weekday_says);
  RUN_TEST(test_a_day_with_something_wears_a_dot_under_its_number);
  RUN_TEST(test_a_menu_hides_the_options_the_app_cannot_do);
  RUN_TEST(test_a_picker_lays_its_values_in_columns);
  RUN_TEST(test_a_card_of_three_short_values_is_one_column);
  RUN_TEST(test_a_card_wipes_the_paper_it_covers);
  RUN_TEST(test_a_bar_of_menus_hangs_the_menu_under_its_word);
  RUN_TEST(test_a_box_paints_its_text_and_not_the_one_before_it);
  RUN_TEST(test_the_caret_of_a_box_of_lines_is_at_the_cursor_and_not_at_the_end_of_the_row);
  RUN_TEST(test_a_text_that_ends_in_a_break_has_a_row_for_the_caret);
  RUN_TEST(test_a_box_of_lines_keeps_the_caret_on_the_glass);
  RUN_TEST(test_a_bitmap_on_a_dark_page_comes_inverted);
  RUN_TEST(test_an_invert_turns_the_inks_of_a_box);
  RUN_TEST(test_a_joined_box_swallows_the_pieces_it_covers);
  RUN_TEST(test_a_page_of_a_book_paints_with_the_ink_it_is_given);
  RUN_TEST(test_a_box_of_lines_that_overflows_carries_a_bar_on_its_right);
  RUN_TEST(test_the_window_of_a_box_of_lines_is_the_one_the_app_says);
  RUN_TEST(test_the_bar_and_the_window_of_a_box_of_lines_count_the_rows_of_the_glass);
  RUN_TEST(test_a_selector_is_a_field_with_a_door_on_its_right);
  RUN_TEST(test_a_band_of_notifications_puts_the_newest_at_the_bottom);
  RUN_TEST(test_a_grid_past_the_old_ceiling_still_places_its_cells);
  RUN_TEST(test_a_grid_puts_the_page_where_the_cursor_is);
  RUN_TEST(test_a_name_that_breaks_makes_its_cell_taller);
  RUN_TEST(test_a_cell_of_an_app_is_as_tall_as_it_asked);
  RUN_TEST(test_the_pages_of_uneven_cells_are_walked);
  RUN_TEST(test_a_label_of_many_lines_draws_under_itself);
  RUN_TEST(test_a_ring_of_a_grid_damages_the_cells_it_crosses);
  RUN_TEST(test_a_button_that_redraws_asks_its_child_to_draw_again);
  RUN_TEST(test_a_label_inside_a_button_is_clipped_to_the_button);
  RUN_TEST(test_a_turn_does_not_keep_the_damage_of_the_old_frame);
  RUN_TEST(test_a_glass_of_another_size_turns_in_its_own_frame);
  RUN_TEST(test_the_keys_of_the_window_are_the_dial_of_the_board);
  RUN_TEST(test_the_lights_of_the_board_have_their_face_in_the_window);
  RUN_TEST(test_a_click_of_the_mouse_lasts_at_least_one_turn);
  RUN_TEST(test_the_keyboard_is_a_qwerty_the_finger_and_the_glass_agree_on);
  RUN_TEST(test_the_band_grows_and_shrinks_with_a_swipe);
  RUN_TEST(test_the_hand_band_keeps_the_finger_of_its_surfaces_and_the_foot_is_keys);
  RUN_TEST(test_the_two_symbols_of_the_band_are_one_piece_each);
  RUN_TEST(test_the_cleaner_between_apps_follows_the_page);
  return UNITY_END();
}
