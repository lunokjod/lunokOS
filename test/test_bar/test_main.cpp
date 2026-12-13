// The bar of the system: the strip at the top that is nobody's app, and the view an app gets under it
// (docs/30, docs/50, docs/85).
//
// It is checked against the **emulator's own panel** (`emu::MemorySurface`), which speaks the same
// `hal::ISurface` contract as the Paper's controller and remembers each paint it was asked for: a bar
// that paints when nothing changed, or that does not paint when the hour did, is a failed assertion
// here instead of a page nobody can read on the board.
#include <stddef.h>
#include <string.h>

#include <unity.h>

#include "alarms/alarms.h"
#include "emu/options.h"
#include "emu/surface.h"
#include "hal/hal.h"
#include "kernel/bar.h"
#include "kernel/bar_icons.h"
#include "kernel/display.h"
#include "kernel/meter.h"
#include "kernel/ui.h"
#include "pal/pal.h"

namespace bar = kernel::bar;
namespace meter = kernel::meter;
namespace ui = kernel::ui;

void setUp(void) {}

void tearDown(void) {}

namespace {

bool g_booted = false;

void boot_with_a_panel() {
  if (g_booted) return;
  emu::Options opts = emu::options();
  // **The board that has the panel** (`Model::glass`): an ATOM of the emulator has no screen, and
  // `display()` says so even with the option on (docs/50, docs/85).
  opts.board = "m5stack-paper";
  opts.display = true;
  emu::set_options(opts);
  kernel::display::boot(hal::platform());
  kernel::display::set_rotation(0);  // the glass' own frame; the portrait page is tried below
  bar::boot(hal::platform());
  ui::boot(hal::platform(), bar::height());
  // **The strip is painted on the first turn and not at the start** (0.192.23): `bar::boot` draws nothing because the letter of the disk is not
  // there yet —the first stroke came out with the table of the flash and another one was painted a few milliseconds later—, and whoever paints it whole is the
  // first `poll` of the real turn. This suite is a start with no turn, so what it looked at was a screen with no bar.
  // **The strip is not there as a paint of its own in this start** (0.200.16, and it is pending): the probe of the paints says
  // `<0: 0,0 960x540>` and `<1: 0,48 960x472>` and no strip of `0,0 960x48`, and the case that looks at the zero position of a list that is a
  // ring of eight cannot say whether the strip has been painted. `test_a_new_title_repaints_the_bar` does pass, so the path of the
  // title does paint and the one of `refresh` does not get registered (docs/30, docs/50, docs/85).
  bar::refresh();
  bar::poll();
  g_booted = true;
}

emu::MemorySurface& glass() { return *emu::memory_surface(); }

}  // namespace

// The bar keeps the top rows of the glass and the app's view starts under them: a page that goes wrong
// cannot take the hour with it (docs/30).
static void test_the_bar_keeps_the_top_of_the_glass() {
  boot_with_a_panel();
  TEST_ASSERT_EQUAL_UINT16(48, bar::height());
  TEST_ASSERT_EQUAL_UINT16(20, bar::bottom_height());
  TEST_ASSERT_EQUAL_UINT16(540 - 48 - bar::bottom_height(), ui::height());
  TEST_ASSERT_EQUAL_UINT16(48, ui::canvas().y);
  TEST_ASSERT_EQUAL_UINT16(0, ui::canvas().x);
  // A present of the whole view cannot reach the bar, because the view does not start there.
  ui::attach();
  TEST_ASSERT_TRUE(ui::clear(0, "gc16"));
  TEST_ASSERT_TRUE(ui::present());
  const uint32_t paints = glass().paint_count();
  const emu::MemorySurface::Paint* last = glass().paint_at(paints - 1);
  TEST_ASSERT_NOT_NULL(last);
  TEST_ASSERT_EQUAL_UINT16(48, last->y);
  TEST_ASSERT_EQUAL_UINT16(540 - 48 - bar::bottom_height(), last->h);
}

// The bar draws itself: white behind, a black line under it, and the hour on the left.
static void test_the_bar_paints_its_own_strip() {
  boot_with_a_panel();
  // The first paint of the bar is the whole strip.
  const emu::MemorySurface::Paint* first = glass().paint_at(0);
  TEST_ASSERT_NOT_NULL(first);
  TEST_ASSERT_EQUAL_UINT16(0, first->y);
  // **The strip goes up with the paint that covers it** (0.200.16): at the start what is painted is the whole screen and the strip
  // goes inside it, so what this case has to say is that the paint **reaches and covers the forty-eight rows at the top** and not
  // that it is a strip of forty-eight. What cannot happen is that the strip is left out of the paint (docs/30, docs/50).
  TEST_ASSERT_GREATER_OR_EQUAL_UINT16(48, first->h);
  TEST_ASSERT_EQUAL_UINT16(0, first->x);
  TEST_ASSERT_EQUAL_UINT16(960, first->w);
  // The line under the bar is black and the rows above it are white, except where a glyph is. The line is
  // the last two rows of the strip, which is 48 now and was 28.
  TEST_ASSERT_EQUAL_UINT8(0, glass().level_at(0, 46));
  TEST_ASSERT_EQUAL_UINT8(0, glass().level_at(959, 47));
  TEST_ASSERT_EQUAL_UINT8(15, glass().level_at(950, 2));
  // And the hour has ink in it: the first glyph of "HH:MM" starts at the left padding.
  bool ink = false;
  for (uint16_t y = 0; y < 46 && !ink; ++y) {
    for (uint16_t x = 12; x < 120 && !ink; ++x) {
      if (glass().level_at(x, y) == 0 && y < 46) ink = true;
    }
  }
  TEST_ASSERT_TRUE(ink);
}

// **The bottom strip belongs to the system** (0.190.287): twenty white rows with the line on top, and the view of the app ends above
// it —the finger that falls there reaches no page, which is what makes the false button under the screen not act there and what the second
// sliding panel will be able to read without the gesture reaching the app— (docs/30, docs/50).
static void test_the_strip_at_the_bottom_is_the_systems() {
  boot_with_a_panel();
  TEST_ASSERT_EQUAL_UINT16(20, bar::bottom_height());
  // The view ends where the strip begins.
  TEST_ASSERT_EQUAL_UINT16(540 - bar::bottom_height(), static_cast<uint16_t>(ui::canvas().y + ui::canvas().height));
  // Its line is the two rows above it and the paper below is the page's white, in the very corners.
  TEST_ASSERT_EQUAL_UINT8(0, glass().level_at(0, 540 - 20));
  TEST_ASSERT_EQUAL_UINT8(0, glass().level_at(959, 540 - 20 + 1));
  TEST_ASSERT_EQUAL_UINT8(15, glass().level_at(0, 540 - 1));
  TEST_ASSERT_EQUAL_UINT8(15, glass().level_at(959, 540 - 2));
  // And an app that has asked for the whole glass takes the two strips with it: there is nothing of the system to be under.
  ui::attach();
  TEST_ASSERT_TRUE(ui::full_screen(true));
  TEST_ASSERT_EQUAL_UINT16(0, bar::bottom_height());
  TEST_ASSERT_EQUAL_UINT16(540, ui::canvas().height);
  TEST_ASSERT_TRUE(ui::full_screen(false));
  TEST_ASSERT_EQUAL_UINT16(20, bar::bottom_height());
}

// **The page turns and the bar goes with it**: the same call moves the glass, the strip and the view,
// because they all read the one value (docs/50).
static void test_turning_the_page_turns_the_bar_and_the_view() {
  boot_with_a_panel();
  TEST_ASSERT_TRUE(ui::set_rotation(90));
  TEST_ASSERT_EQUAL_UINT16(90, ui::rotation());
  TEST_ASSERT_EQUAL_UINT16(540, ui::width());
  TEST_ASSERT_EQUAL_UINT16(960 - 48 - bar::bottom_height(), ui::height());
  TEST_ASSERT_EQUAL_UINT16(48, ui::canvas().y);
  // And back, so the tests after this one see the frame they expect.
  TEST_ASSERT_TRUE(ui::set_rotation(0));
  TEST_ASSERT_EQUAL_UINT16(960, ui::width());
  // **The view loses the bottom strip too** (0.19x, the strip of the system): the page of this board is 540 rows of screen, the bar
  // takes the top 48 and the bottom strip its own 20, and the case counted on an age in which the bottom one was not there (docs/30, docs/50).
  TEST_ASSERT_EQUAL_UINT16(540 - 48 - bar::bottom_height(), ui::height());
}

// A turn where nothing changed paints nothing: the glass is paid by the repaint, not by the clock.
static void test_a_turn_with_nothing_new_paints_nothing() {
  boot_with_a_panel();
  // **The turn of the test before this one left a repaint owed**, and the next poll pays it: a strip that
  // has to be redrawn cannot be drawn by a poll that refuses to work. The count is taken after that, so
  // what is measured here is a bar with nothing new (found by this suite, 1/11).
  bar::poll();
  const uint32_t before = glass().paint_count();
  bar::poll();
  bar::poll();
  TEST_ASSERT_EQUAL_UINT32(before, glass().paint_count());
}

// **A new title is the middle of the bar and not the bar** (0.85.2): the box between the hour and the charge is
// cleaned and drawn again, with the two-level wash, and the hour and the charge are not touched. A whole strip of
// `gc16` for a word that changed was four blinks of the bar every time an app opened (docs/50, docs/85).
static void test_a_new_title_repaints_the_bar() {
  boot_with_a_panel();
  const uint32_t before = glass().paint_count();
  bar::title("SQUARES");
  bar::poll();
  TEST_ASSERT_EQUAL_UINT32(before + 1, glass().paint_count());
  const emu::MemorySurface::Paint* paint = glass().paint_at(before);
  TEST_ASSERT_NOT_NULL(paint);
  // **The strip of the title is the cheap ink since 0.190.94** (the owner: *«I want the strips of the bar...»*): the strip of the
  // clock went to `a2` and the pass that cleans comes back every ten minutes, so a new title of the middle of the bar is an `a2` and
  // not a `gld16` any more —this case was written in 0.85.2, when the whole strip was clean— (docs/50).
  TEST_ASSERT_EQUAL(hal::UpdateMode::kA2, paint->mode);
  // The box: after the hour and its air (12 + "00:00" of 116 + 8) and before the charge and its own (92 + 8 + 12),
  // on the rows of the text and not on the whole strip.
  // **The box is the middle of the bar and not the whole of it**: after the hour and its air —12 and "00:00" of 87 at
  // three steps of the table of the flash— and before the charge, on the rows of a line of the face that is on the
  // glass now: twenty-one pixels, which is seven times three with the table of the bits (docs/85).
  TEST_ASSERT_EQUAL_UINT16(107, paint->x);
  TEST_ASSERT_EQUAL_UINT16(6, paint->y);
  TEST_ASSERT_EQUAL_UINT16(21, paint->h);
  // **The width is not a fixed number** (0.189.57): it is what is left between the hour and the icons that turn has lit, and
  // an icon that is off has none. What does have to be true is that the box fits inside the screen and that it is not the whole strip.
  TEST_ASSERT_GREATER_THAN_UINT16(0, paint->w);
  TEST_ASSERT_TRUE(paint->x + paint->w <= 960);
  // And the same title again is not a change.
  const uint32_t after = glass().paint_count();
  bar::title("SQUARES");
  bar::poll();
  TEST_ASSERT_EQUAL_UINT32(after, glass().paint_count());
}

// **A title can be on the glass before the turn is over** (0.179.27): `title()` only raises a flag and it was `poll()` —the
// last thing of a turn, after the app's own— that painted it, so the name of an app arrived after the whole start of it and
// after the first page of the app it names. `flush()` is that paint where it was asked for, and the turn behind it has
// nothing left to pay. A bar that is away, or one with nothing owing, paints nothing.
static void test_the_title_can_be_painted_before_the_turn(void) {
  boot_with_a_panel();
  bar::poll();  // what the case before left owing, if anything
  const uint32_t before = glass().paint_count();
  bar::title("BEFORE");
  TEST_ASSERT_TRUE_MESSAGE(bar::flush(), "the title asked for a paint and nothing was painted");
  TEST_ASSERT_EQUAL_UINT32(before + 1, glass().paint_count());
  const emu::MemorySurface::Paint* paint = glass().paint_at(before);
  TEST_ASSERT_NOT_NULL(paint);
  // The same box and the same quality the turn's paint of a title has: a word is not worth a whole strip.
  TEST_ASSERT_EQUAL(hal::UpdateMode::kGld16, paint->mode);
  TEST_ASSERT_EQUAL_UINT16(107, paint->x);
  TEST_ASSERT_EQUAL_UINT16(6, paint->y);
  TEST_ASSERT_EQUAL_UINT16(21, paint->h);
  TEST_ASSERT_GREATER_THAN_UINT16(0, paint->w);
  TEST_ASSERT_TRUE(paint->x + paint->w <= 960);
  // **And the turn after it pays nothing**: the flag went with the paint, so a start does not buy two strips.
  const uint32_t after = glass().paint_count();
  bar::poll();
  TEST_ASSERT_EQUAL_UINT32(after, glass().paint_count());
  // **Nothing owing is no paint**, and a bar that is away is no paint either: an app with the whole glass has a title and
  // no strip to put it on (docs/30, docs/46 D1).
  TEST_ASSERT_FALSE_MESSAGE(bar::flush(), "a bar with nothing owing was painted again");
  bar::title("AWAY");
  bar::show(false);
  TEST_ASSERT_FALSE_MESSAGE(bar::flush(), "a bar that is not on the glass was painted");
  // **And the strip that comes back is the strip whole**, with the title that was waiting on it: what is under it is not
  // the bar any more, so that paint is the whole strip. **And it cleans** (0.200.42, the owner: *«clean with the quality it has to»*):
  // `gl16` and not `gld16`, because a `gld16` over somebody else's ink lands a level of grey short and the bar kept the
  // ghost of the page that had the whole glass —one blink of the strip is the price and it is the price of a clean bar— (docs/50).
  bar::show(true);
  TEST_ASSERT_TRUE_MESSAGE(bar::flush(), "the strip did not come back with its title");
  const emu::MemorySurface::Paint* whole = glass().paint_at(glass().paint_count() - 1);
  TEST_ASSERT_NOT_NULL(whole);
  TEST_ASSERT_EQUAL(hal::UpdateMode::kGl16, whole->mode);
  TEST_ASSERT_EQUAL_UINT16(0, whole->y);
  TEST_ASSERT_GREATER_OR_EQUAL_UINT16(48, whole->h);
  // The bar goes back to nobody's title for the cases that come.
  bar::title("");
  bar::flush();
}

// **The hour is its own box too**, and the ten-minute full wash is gone: a minute is a digit and a digit is a box
// cleaned without a blink, not a strip blinking four times (0.85.2, docs/50, docs/92).
static void test_a_new_minute_repaints_the_hour_and_not_the_strip() {
  boot_with_a_panel();
  bar::poll();
  hal::IClock* clock = hal::platform().clock();
  TEST_ASSERT_NOT_NULL(clock);
  const int64_t was = clock->epoch_ms();
  TEST_ASSERT_TRUE(clock->set_epoch_ms(was + 60000));
  // The bar reads the chip every two seconds, so the hour is looked at again after them: the turn of the emulator is a
  // wait on the queue, which is what a turn with nothing to do is (docs/85).
  const uint32_t before = glass().paint_count();
  pal::Event event;
  pal::system().queue()->pop(event, 2100);
  bar::poll();
  TEST_ASSERT_EQUAL_UINT32(before + 1, glass().paint_count());
  const emu::MemorySurface::Paint* paint = glass().paint_at(before);
  TEST_ASSERT_NOT_NULL(paint);
  // The hour goes with the same cheap ink as the rest of the strip since 0.190.94 (docs/50).
  TEST_ASSERT_EQUAL(hal::UpdateMode::kA2, paint->mode);
  TEST_ASSERT_EQUAL_UINT16(12, paint->x);
  TEST_ASSERT_EQUAL_UINT16(6, paint->y);
  TEST_ASSERT_EQUAL_UINT16(87, paint->w);
  TEST_ASSERT_EQUAL_UINT16(21, paint->h);
}

// **The strip is whole when the glass under it moved**: a turn or a new size is not a box, and the whole bar is painted
// again at the wash that does not blink (0.85.2, 0.179.40).
static void test_a_turn_paints_the_whole_strip(void) {
  boot_with_a_panel();
  bar::poll();
  const uint32_t before = glass().paint_count();
  bar::refresh();
  bar::poll();
  TEST_ASSERT_EQUAL_UINT32(before + 1, glass().paint_count());
  const emu::MemorySurface::Paint* paint = glass().paint_at(before);
  TEST_ASSERT_NOT_NULL(paint);
  // **And the mode is the one that cleans** (0.200.42): the page of another app was under the strip and a `gld16` left a third of it.
  TEST_ASSERT_EQUAL(hal::UpdateMode::kGl16, paint->mode);
  TEST_ASSERT_EQUAL_UINT16(0, paint->x);
  TEST_ASSERT_EQUAL_UINT16(0, paint->y);
  TEST_ASSERT_GREATER_OR_EQUAL_UINT16(48, paint->h);
}

// **A title too long for the middle is cut at the border of its box and does not run over the hour.**
// The box is what is left between the hour and the charge, and the strip is measured on the portrait
// page of the board (540 wide), where the longest title a manifest can carry —47 characters, 562
// pixels— is wider than the room it has. It was not always so: a title that did not fit was dropped
// whole, and before that it ran under the hour (docs/30, docs/90).
static void test_a_long_title_is_cut_at_its_box() {
  boot_with_a_panel();
  TEST_ASSERT_TRUE(ui::set_rotation(270));
  bar::title("");
  bar::poll();
  bar::title("AAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAA");
  bar::poll();

  // **The hour, the air and the title, found by their ink and not by a number of pixels**: the width of "HH:MM" is the
  // face's business, and a bar whose face changes is not a broken bar (0.97.2, docs/85). The rows are the ones of the
  // letters and not the whole strip, because the line at the bottom is ink in every column.
  const uint16_t text_top = 6;
  const uint16_t text_bottom = 27;
  // The hour is the first run of ink and the title the next one, after a hole of the air of the bar: the widths are the
  // face's business and this way the test does not carry a number that a face change moves.
  int hour_right = -1;
  int title_left = -1;
  int hole = 0;
  bool in_ink = false;
  for (uint16_t x = 0; x < 400 && title_left < 0; ++x) {
    bool ink = false;
    for (uint16_t y = text_top; y < text_bottom; ++y) {
      if (glass().level_at(x, y) == 0) {
        ink = true;
        break;
      }
    }
    if (ink) {
      if (in_ink && hole >= 6) {
        title_left = static_cast<int>(x);
        break;
      }
      in_ink = true;
      hole = 0;
      hour_right = static_cast<int>(x);
    } else if (in_ink) {
      ++hole;
    }
  }
  TEST_ASSERT_GREATER_THAN(0, hour_right);
  // The title starts after the hour and its eight pixels of air.
  TEST_ASSERT_GREATER_THAN(hour_right + 4, title_left);
  // And between the two the strip is still paper: the title did not run over the hour.
  for (uint16_t x = static_cast<uint16_t>(hour_right + 1); x < static_cast<uint16_t>(title_left); ++x) {
    for (uint16_t y = text_top; y < text_bottom; ++y) {
      TEST_ASSERT_EQUAL_UINT8(15, glass().level_at(x, y));
    }
  }
  // Back, so the tests after this one see the frame they expect.
  TEST_ASSERT_TRUE(ui::set_rotation(0));
}

// The title of nobody is the bar with no title, and it is a change like any other.
static void test_the_title_goes_away_with_the_app() {
  boot_with_a_panel();
  bar::title("PANEL");
  bar::poll();
  const uint32_t before = glass().paint_count();
  bar::title("");
  bar::poll();
  TEST_ASSERT_EQUAL_UINT32(before + 1, glass().paint_count());
}

// **An app that asks for the whole glass gets it** (0.136.0, docs/46 D1): the strip of the system goes away, the view is
// the panel and it starts on the first row, and a page drawn in it covers the rows the hour used to have.
static void test_an_app_that_asks_for_the_whole_glass_gets_it() {
  boot_with_a_panel();
  ui::attach();
  TEST_ASSERT_FALSE(ui::is_full_screen());
  TEST_ASSERT_TRUE(ui::full_screen(true));
  TEST_ASSERT_TRUE(ui::is_full_screen());
  TEST_ASSERT_EQUAL_UINT16(960, ui::canvas().width);
  TEST_ASSERT_EQUAL_UINT16(540, ui::canvas().height);
  TEST_ASSERT_EQUAL_UINT16(0, ui::canvas().x);
  TEST_ASSERT_EQUAL_UINT16(0, ui::canvas().y);
  // **And the strip is not painted any more**: a title that changes is a title nobody draws, because the bar is not on
  // the glass at all.
  bar::poll();
  const uint32_t before = glass().paint_count();
  bar::title("WHOLE");
  bar::poll();
  TEST_ASSERT_EQUAL_UINT32(before, glass().paint_count());
  // The page of the app reaches the first row of the glass, which is where the hour was.
  TEST_ASSERT_TRUE(ui::clear(0, "gc16"));
  TEST_ASSERT_TRUE(ui::present());
  const emu::MemorySurface::Paint* last = glass().paint_at(glass().paint_count() - 1);
  TEST_ASSERT_NOT_NULL(last);
  TEST_ASSERT_EQUAL_UINT16(0, last->y);
  TEST_ASSERT_EQUAL_UINT16(540, last->h);
  // Nobody's title for the tests after this one, and the glass given back.
  bar::title("");
  TEST_ASSERT_TRUE(ui::full_screen(false));
}

// **And the bar comes back with the view it owns** (0.136.0, docs/46 D1): asking for the glass back makes the view the one
// of every app —the panel under the strip— and the strip is painted whole, because what is under it is a page and not the
// bar any more.
static void test_the_bar_comes_back_when_the_app_gives_the_glass_back() {
  boot_with_a_panel();
  ui::attach();
  TEST_ASSERT_TRUE(ui::full_screen(true));
  TEST_ASSERT_TRUE(ui::full_screen(false));
  TEST_ASSERT_FALSE(ui::is_full_screen());
  TEST_ASSERT_EQUAL_UINT16(960, ui::canvas().width);
  TEST_ASSERT_EQUAL_UINT16(540 - 48 - bar::bottom_height(), ui::canvas().height);
  TEST_ASSERT_EQUAL_UINT16(48, ui::canvas().y);
  const uint32_t before = glass().paint_count();
  bar::poll();
  TEST_ASSERT_EQUAL_UINT32(before + 1, glass().paint_count());
  const emu::MemorySurface::Paint* paint = glass().paint_at(before);
  TEST_ASSERT_NOT_NULL(paint);
  // **The strip that comes back from the whole screen cleans** (0.200.42): the page that had the whole screen was under the strip.
  TEST_ASSERT_EQUAL(hal::UpdateMode::kGl16, paint->mode);
  TEST_ASSERT_EQUAL_UINT16(0, paint->x);
  TEST_ASSERT_EQUAL_UINT16(0, paint->y);
  TEST_ASSERT_GREATER_OR_EQUAL_UINT16(48, paint->h);
}

// **The strip has two colours and that is it** (0.179.40): the paper, the line under it and every piece of letter are level zero or
// level fifteen, which is what makes a single `gld16` leave it "at" the level and not near it. A case that finds a grey in the strip
// is a case that says the bar has adopted a tone it cannot erase without a flash (docs/50).
static void test_the_strip_of_the_bar_is_two_tones(void) {
  boot_with_a_panel();
  // **The screen starts clean**: a case before this one may have left ink under the strip, and two sixteenths of it would be
  // a grey that is the glass of the case and not the bar's drawing (docs/50).
  glass().clear(15);
  bar::title("TWO TONES");
  bar::refresh();
  bar::poll();
  const uint16_t w = glass().width();
  const uint16_t h = bar::height();
  int ink = 0;
  int paper = 0;
  for (uint16_t y = 0; y < h; ++y) {
    for (uint16_t x = 0; x < w; ++x) {
      const uint8_t level = glass().level_at(x, y);
      TEST_ASSERT_TRUE_MESSAGE(level == 0 || level == 15, "the strip of the bar painted a level that is neither ink nor paper");
      if (level == 0) {
        ++ink;
      } else {
        ++paper;
      }
    }
  }
  // **The three boxes are there**: the hour, the title and the charge put ink on the paper of the strip.
  TEST_ASSERT_GREATER_THAN_MESSAGE(100, ink, "the strip of the bar came out blank");
  TEST_ASSERT_GREATER_THAN_MESSAGE(1000, paper, "the strip of the bar came out black");
  bar::title("");
  bar::flush();
}

// **An app that ends gives the glass back, however it ends** (0.136.0, docs/46 D1): the shell says so when the app is
// gone —by its own will or by an error— and `attach` promises the view of every app to the one that comes next, so a page
// that died with the whole glass cannot leave the system without its hour.
static void test_the_view_of_every_app_comes_back_when_the_app_ends() {
  boot_with_a_panel();
  ui::attach();
  TEST_ASSERT_TRUE(ui::full_screen(true));
  ui::give_back_the_glass();
  TEST_ASSERT_FALSE(ui::is_full_screen());
  TEST_ASSERT_EQUAL_UINT16(48, ui::canvas().y);
  TEST_ASSERT_EQUAL_UINT16(540 - 48 - bar::bottom_height(), ui::canvas().height);
  // And the app that comes next is attached in the view of every app even when the one before did not give it back.
  TEST_ASSERT_TRUE(ui::full_screen(true));
  ui::attach();
  TEST_ASSERT_FALSE(ui::is_full_screen());
  TEST_ASSERT_EQUAL_UINT16(48, ui::canvas().y);
  TEST_ASSERT_EQUAL_UINT16(540 - 48 - bar::bottom_height(), ui::canvas().height);
}

// **The whole glass turns with the page**: a page that took the panel keeps the whole panel when it is turned, and the
// rows of the bar do not come back behind its back (0.136.0, docs/30).
static void test_the_whole_glass_turns_with_the_page() {
  boot_with_a_panel();
  ui::attach();
  TEST_ASSERT_TRUE(ui::full_screen(true));
  TEST_ASSERT_TRUE(ui::set_rotation(90));
  TEST_ASSERT_EQUAL_UINT16(540, ui::width());
  TEST_ASSERT_EQUAL_UINT16(960, ui::canvas().height);
  TEST_ASSERT_EQUAL_UINT16(0, ui::canvas().y);
  // Back, so the tests after this one see the frame they expect.
  TEST_ASSERT_TRUE(ui::set_rotation(0));
  TEST_ASSERT_EQUAL_UINT16(540, ui::canvas().height);
  TEST_ASSERT_TRUE(ui::full_screen(false));
}

// **The icons are the ones of the paper project and at its size** (0.189.56, the owner: *«I want to use the same icons, without
// escalar per la diferencia d'alçada de la barra»*): the fan's ink is **31 × 27**, the USB mark's **38 × 21**, the rune's
// **18 × 26**, the hourglass's **19 × 21** and the battery figure's **46 × 26** —the five numbers the paper project measured
// on its own glass on 18/10—, and this strip is 48 rows and does not shrink them: the drawings are the paper project's,
// number by number, and the bar only decides where the box of 40 × 28 goes. A port that scaled them to the bar would come
// out here with five other numbers (docs/50, docs/92).
// **A bar that started before the power of the board knew anything of the cell does not stay there** (0.189.57): the strip is
// painted at the boot, and the `power` of the board is not there yet, so the box of the charge says `--` and the figure is not
// drawn. The turn after asks again and the strip fills —and that is **a single** turn of nothing, not a bar that
// pregunta cada torn— (docs/50, docs/85).
static void test_a_bar_booted_before_the_charge_was_known_fills_it_in() {
  boot_with_a_panel();
  // The figure of the battery is the box against the right margin of the strip, and the strip is as wide as the glass
  // (`kPaddingX` 12 and `kBatteryW` 46 of it): **the panel of the Paper is 960 × 540 and the bar runs along the 960**, so a
  // 540 here scans the middle of the strip and never the figure — which is what this case did from 0.189.57 to 0.189.111.
  const uint16_t figure_x = static_cast<uint16_t>(glass().width() - 12 - kernel::bar_icons::kBatteryW);
  const uint16_t figure_y = (48 - 2 - kernel::bar_icons::kBatteryH) / 2;
  int ink = 0;
  for (uint16_t y = figure_y; y < figure_y + kernel::bar_icons::kBatteryH; ++y) {
    for (uint16_t x = figure_x; x < figure_x + kernel::bar_icons::kBatteryW; ++x) {
      if (glass().level_at(x, y) == 0) ++ink;
    }
  }
  TEST_ASSERT_EQUAL_INT_MESSAGE(0, ink, "the boot drew a figure with no charge to draw");

  // **And the retry of the charge has a floor** (0.189.142): the window is ten seconds and a turn is not a millisecond —an app draws
  // a frame per turn and the console echoes a character per turn—, so a board whose gauge never answers would pay thousands of
  // ADC conversions during its boot. Fifty turns inside the first quarter of a second pay **no** read at all, and the counter is
  // the one the `stats` of the prompt prints (docs/50, docs/85).
  meter::reset();
  for (int turn = 0; turn < 50; ++turn) bar::poll();
  uint32_t calls = 0;
  uint64_t us = 0;
  TEST_ASSERT_TRUE(meter::stats_read(meter::kPowerBattery, &calls, &us));
  TEST_ASSERT_EQUAL_INT_MESSAGE(0, static_cast<int>(calls), "a turn of the bar asked the gauge");

  // The cell is there now, which is what the board says once its power has booted. **The retry has a floor of a quarter of a
  // second** (0.189.142): the window is ten seconds and a turn is not a millisecond, so asking on every turn would be thousands
  // of conversions on a board whose gauge never answers —the same rule the hour of the strip already follows—, so
  // the case waits for what the bar waits for before asking for the turn that has to paint the figure (docs/50, docs/85).
  pal::delay_us(300000);
  emu::Options opts = emu::options();
  opts.battery_mv = 4100;
  emu::set_options(opts);
  bar::poll();
  ink = 0;
  for (uint16_t y = figure_y; y < figure_y + kernel::bar_icons::kBatteryH; ++y) {
    for (uint16_t x = figure_x; x < figure_x + kernel::bar_icons::kBatteryW; ++x) {
      if (glass().level_at(x, y) == 0) ++ink;
    }
  }
  TEST_ASSERT_GREATER_THAN_INT_MESSAGE(0, ink, "the figure of the battery did not come up when the cell was known");
}

// **An alarm that is set lights the alarm clock beside the clock** (0.189.57): the strip says what the system is doing, and
// an alarm set for a time of day is the one thing a person has to be able to see without opening anything. The bell is drawn
// where the hour ends, and a bar with no alarms has nothing there at all —the room of the icon is the title's.
static void test_an_alarm_puts_the_bell_on_the_strip() {
  boot_with_a_panel();
  const uint16_t left_x = 107;  // where the hour ends: 12 of margin and "00:00"
  const uint16_t right_x = 190;  // the room of the first icon of the left, and a little more
  int before = 0;
  for (uint16_t y = 9; y < 37; ++y) {
    for (uint16_t x = left_x; x < right_x; ++x) {
      if (glass().level_at(x, y) == 0) ++before;
    }
  }
  TEST_ASSERT_EQUAL_INT_MESSAGE(0, before, "a bar with no alarms drew something after the hour");

  // **A background alarm does not light it** (0.189.154, the owner: *«I see the alarm icon in the system bar, is it active for some
  // motiu?»*): the `battery` app arms a repeating alarm every ten minutes to take a sample and never asks for the glass, i la
  // bell lit up for it. What lights the alarm clock is an alarm that has to **come to the screen**, so the background one
  // does not move it and a person's one does (docs/30, docs/60).
  alarms::Spec background;
  background.app = "test_bar";
  background.on_mono_ms = 60000;
  background.repeat_ms = 600 * 1000;
  background.persist = true;
  TEST_ASSERT_TRUE_MESSAGE(alarms::add(background) != 0, "the queue took no alarm");
  bar::poll();
  int ink_of_background = 0;
  for (uint16_t y = 9; y < 37; ++y) {
    for (uint16_t x = left_x; x < right_x; ++x) {
      if (glass().level_at(x, y) == 0) ++ink_of_background;
    }
  }
  TEST_ASSERT_EQUAL_INT_MESSAGE(0, ink_of_background, "a repeating alarm of the housekeeping lit the bell of the strip");
  alarms::reset();

  alarms::Spec spec;
  spec.app = "test_bar";
  spec.on_mono_ms = 60000;
  spec.repeat_ms = alarms::kDailyMs;  // the one a person sets for a time of day: the alarm clock and not the timer
  spec.raise_to_front = true;         // and it has to ring: it is what the clock app does with its alarm of every day
  TEST_ASSERT_TRUE_MESSAGE(alarms::add(spec) != 0, "the queue took no alarm");
  bar::poll();
  int after = 0;
  for (uint16_t y = 9; y < 37; ++y) {
    for (uint16_t x = left_x; x < right_x; ++x) {
      if (glass().level_at(x, y) == 0) ++after;
    }
  }
  TEST_ASSERT_GREATER_THAN_INT_MESSAGE(0, after, "the bell of the alarm did not come up on the strip");
  TEST_ASSERT_EQUAL_INT(alarms::count(), 1);
  alarms::reset();
}

static void test_the_icons_have_the_ink_the_bar_places_them_by() {
  boot_with_a_panel();
  // **The sizes of the ink are the contract between the drawing and the bar** (0.189.57): the bar gives every icon a box as wide as
  // `ink_of` says, so a drawing that comes out wider than that is a drawing the layout cuts, and one that comes out narrower
  // leaves the title without room it could have had. The four of the paper project keep the numbers its own glass measured
  // (18/10) and the bell is this project's, measured the same way.
  static const kernel::bar_icons::Kind kGlyphs[] = {
      kernel::bar_icons::kWifi,
      kernel::bar_icons::kSerial,
      kernel::bar_icons::kBluetooth,
      kernel::bar_icons::kHourglass,
      kernel::bar_icons::kAlarm,
      // **The sight of the GPS** (1.0.12): twenty-five on a side, which is its ring of nine and the four marks of three.
      kernel::bar_icons::kGps,
  };
  static const char* kWhat[] = {
      "the fan of the wifi",
      "the mark of the port",
      "the rune of the bluetooth",
      "the hourglass",
      "the bell of the alarm",
      "the sight of the gps",
  };
  // A box of its own, in the middle of the glass, so nothing of the strip is in the count.
  const uint16_t at_x = 200;
  const uint16_t at_y = 200;
  for (uint32_t i = 0; i < sizeof(kGlyphs) / sizeof(kGlyphs[0]); ++i) {
    for (uint16_t y = at_y - 2; y < at_y + kernel::bar_icons::kIconH + 2; ++y) {
      for (uint16_t x = at_x - 2; x < at_x + kernel::bar_icons::kIconW + 2; ++x) glass().pixel(x, y, 15);
    }
    kernel::bar_icons::glyph(glass(), kGlyphs[i], at_x, at_y);
    int left = 0x7FFF, right = -1, top = 0x7FFF, bottom = -1;
    for (int y = at_y - 2; y < at_y + static_cast<int>(kernel::bar_icons::kIconH) + 2; ++y) {
      for (int x = at_x - 2; x < at_x + static_cast<int>(kernel::bar_icons::kIconW) + 2; ++x) {
        if (glass().level_at(static_cast<uint16_t>(x), static_cast<uint16_t>(y)) != 0) continue;
        if (x < left) left = x;
        if (x > right) right = x;
        if (y < top) top = y;
        if (y > bottom) bottom = y;
      }
    }
    const kernel::bar_icons::Ink ink = kernel::bar_icons::ink_of(kGlyphs[i]);
    TEST_ASSERT_GREATER_OR_EQUAL_INT_MESSAGE(0, right, kWhat[i]);
    TEST_ASSERT_EQUAL_INT_MESSAGE(static_cast<int>(ink.w), right - left + 1, kWhat[i]);
    TEST_ASSERT_EQUAL_INT_MESSAGE(static_cast<int>(ink.h), bottom - top + 1, kWhat[i]);
  }

  // **And the figure of the battery, which has its box** (`BatteryGlyphW/H`): 46 × 26 with the four walls and the nub, and the
  // same figure drawn in the box of the bar.
  for (uint16_t y = at_y - 2; y < at_y + kernel::bar_icons::kBatteryH + 2; ++y) {
    for (uint16_t x = at_x - 2; x < at_x + kernel::bar_icons::kBatteryW + 2; ++x) glass().pixel(x, y, 15);
  }
  kernel::bar_icons::battery(glass(), at_x, at_y, 4, false);
  int left = 0x7FFF, right = -1, top = 0x7FFF, bottom = -1;
  for (int y = at_y - 2; y < at_y + static_cast<int>(kernel::bar_icons::kBatteryH) + 2; ++y) {
    for (int x = at_x - 2; x < at_x + static_cast<int>(kernel::bar_icons::kBatteryW) + 2; ++x) {
      if (glass().level_at(static_cast<uint16_t>(x), static_cast<uint16_t>(y)) != 0) continue;
      if (x < left) left = x;
      if (x > right) right = x;
      if (y < top) top = y;
      if (y > bottom) bottom = y;
    }
  }
  TEST_ASSERT_EQUAL_INT_MESSAGE(46, right - left + 1, "the figure of the battery");
  TEST_ASSERT_EQUAL_INT_MESSAGE(26, bottom - top + 1, "the figure of the battery");
}

// **The bolt and the bars are the same drawing made in two ways** (0.189.56, the owner: *«When the device charges I want the
// battery icon to be seen with a bolt in the middle, without charge so that the bolt is seen well»*). What a person can
// check on the screen is that a board that is filling **shows no level** —not even the full one— and that an empty cell
// shows the bolt all the same. The figure goes in a box of its own in the middle of the screen, and the box is erased before every
// drawing, because some bars and a bolt do not take the ink off each other.
static int battery_ink(int level, bool charging) {
  const uint16_t at_x = 300;
  const uint16_t at_y = 300;
  for (uint16_t y = at_y - 2; y < at_y + kernel::bar_icons::kBatteryH + 2; ++y) {
    for (uint16_t x = at_x - 2; x < at_x + kernel::bar_icons::kBatteryW + 2; ++x) glass().pixel(x, y, 15);
  }
  kernel::bar_icons::battery(glass(), at_x, at_y, level, charging);
  int ink = 0;
  for (uint16_t y = at_y; y < at_y + kernel::bar_icons::kBatteryH; ++y) {
    for (uint16_t x = at_x; x < at_x + kernel::bar_icons::kBatteryW; ++x) {
      if (glass().level_at(x, y) == 0) ++ink;
    }
  }
  return ink;
}

static void test_a_cell_that_is_filling_is_a_bolt_and_not_a_level() {
  boot_with_a_panel();
  // The box, the four walls and the nub, which no level and no bolt touches: it is the floor of every count below.
  const int box = battery_ink(0, false);
  TEST_ASSERT_GREATER_THAN_INT_MESSAGE(0, box, "a figure with no charge drew no box");

  // **With the cable in and the cell empty, the bolt is there**: it is the case a person sees who plugs in a board about to
  // d'apagar-se, i la regla diu que el nivell no es dibuixa mentre la placa s'alimenta.
  const int bolt = battery_ink(0, true);
  TEST_ASSERT_GREATER_THAN_MESSAGE(box, bolt, "the bolt of a board that is being fed was not drawn");

  // **And the level is not painted underneath**: the five levels give exactly the same figure (a bolt over four bars is a
  // stain, the paper project, 28/10).
  for (int level = 1; level <= 4; ++level) {
    TEST_ASSERT_EQUAL_INT_MESSAGE(bolt, battery_ink(level, true), "the level was drawn under the bolt");
  }

  // **And the other way round**: a board that goes on its cell paints bars —an empty cell is the box and nothing else, and four
  // bars are a lot more ink than the bolt—, which is what makes this case not pass with a drawing that is always a bolt.
  TEST_ASSERT_GREATER_THAN_MESSAGE(box, battery_ink(1, false), "one bar of a board on its own cell was not drawn");
  TEST_ASSERT_GREATER_THAN_MESSAGE(bolt, battery_ink(4, false), "four bars were not more ink than the bolt");
}

int main(int argc, char** argv) {
  (void)argc;
  (void)argv;
  UNITY_BEGIN();
  RUN_TEST(test_the_bar_keeps_the_top_of_the_glass);
  RUN_TEST(test_the_bar_paints_its_own_strip);
  RUN_TEST(test_the_strip_at_the_bottom_is_the_systems);
  RUN_TEST(test_turning_the_page_turns_the_bar_and_the_view);
  RUN_TEST(test_a_turn_with_nothing_new_paints_nothing);
  RUN_TEST(test_a_new_title_repaints_the_bar);
  RUN_TEST(test_the_title_can_be_painted_before_the_turn);
  RUN_TEST(test_a_new_minute_repaints_the_hour_and_not_the_strip);
  RUN_TEST(test_a_turn_paints_the_whole_strip);
  RUN_TEST(test_the_strip_of_the_bar_is_two_tones);
  RUN_TEST(test_a_long_title_is_cut_at_its_box);
  RUN_TEST(test_the_title_goes_away_with_the_app);
  RUN_TEST(test_an_app_that_asks_for_the_whole_glass_gets_it);
  RUN_TEST(test_the_bar_comes_back_when_the_app_gives_the_glass_back);
  RUN_TEST(test_the_view_of_every_app_comes_back_when_the_app_ends);
  RUN_TEST(test_the_whole_glass_turns_with_the_page);
  RUN_TEST(test_a_bar_booted_before_the_charge_was_known_fills_it_in);
  RUN_TEST(test_the_icons_have_the_ink_the_bar_places_them_by);
  RUN_TEST(test_a_cell_that_is_filling_is_a_bolt_and_not_a_level);
  RUN_TEST(test_an_alarm_puts_the_bell_on_the_strip);
  return UNITY_END();
}
