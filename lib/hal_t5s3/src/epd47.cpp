// **The screen of this board is carried by epdiy** (0.190.59). This file used to be a driver written from scratch: the i80 bus, the
// row sequence, the waveform table, the gate window, the supply and the measurement of a paint. All of that is gone, because the
// board's own repository ships the driver that does it — `lib/epdiy`, version 2.0.0, LGPL-3, the same one its factory firmware
// runs (`epd_init(&epd_board_v7, &ED047TC1, EPD_LUT_64K)`, `epd_hl_init(EPD_BUILTIN_WAVEFORM)`, `epd_hl_update_screen(...,
// MODE_GC16, ...)`) — and the owner asked for it plainly: *«integra la llibreria i abandona el driver propi»*.
//
// **What is left here is the page**: the portrait page of 540 × 960 over a landscape glass, the level of a pixel, the rectangle
// that changed, and the translation from the kernel's four qualities to epdiy's draw modes. Nothing of the wire, and nothing of
// the ink (docs/50, docs/95).
#include "t5s3/epd47.h"

#include <esp_timer.h>
#include <string.h>

#include <cstring>

#include "epd_highlevel.h"
#include "epdiy.h"

// **The two clock functions of the library** (0.190.84): `lcd_driver.c` is C and its header has no `extern "C"`, so
// from here they have to be declared with C linkage or the name does not match and it does not link (docs/50, docs/95).
extern "C" {
int epd_lcd_pixel_clock_MHz();
void epd_lcd_set_pixel_clock_MHz(int frequency);
}
#include "hal/log.h"

namespace hal {
namespace {

// **The bridge between the kernel and epdiy** (0.190.59): epdiy keeps one state per panel and the whole framebuffer of the page lives in it,
// so this driver has no frame of its own and what the kernel draws is its (docs/50).
EpdiyHighlevelState g_state;
bool g_ready = false;

// **Quant de temps val un mesurament del xip** (1.0.12): ten seconds, which is the time the glass takes to cool down after a page
// and the time a room takes to change anyway. A paint of five milliseconds that paid a conversion of the ADC would be paying it to
// say a number that has not moved (docs/50, docs/75).
const uint32_t kMeasureEveryMs = 10000;

// **The four qualities of the kernel are its modes** (docs/50): the flashing one for a page that has to be clean, the
// non-flashing one for what is already on the glass, and the two-level one for the quick updates. `du4` and `a2` no existeixen a
// the waveform of this panel and fall to `du`, which is what epdiy has (docs/50, docs/95).
enum EpdDrawMode mode_of(UpdateMode mode) {
  switch (mode) {
    case UpdateMode::kDu:
    case UpdateMode::kDu4:
    case UpdateMode::kA2:
      return MODE_DU;
    case UpdateMode::kGl16:
    case UpdateMode::kGlr16:
    case UpdateMode::kGld16:
      return MODE_GL16;
    case UpdateMode::kInit:
    case UpdateMode::kGc16:
    default:
      return MODE_GC16;
  }
}

}  // namespace

Epd47::Epd47(Pca9535* expander, II2c* bus, T5Gauge* gauge)
    : expander_(expander), bus_(bus), gauge_(gauge) {}

// **The page follows the turn** (0.190.281): the screen is 960 × 540 and the page is the screen frame turned, so a quarter of a
// turn gives the 540 × 960 page that this house has always used and **no turn gives the screen itself**, 960 × 540. It is what
// the `btkbd` keyboard asks for to have keys twice as wide, and until today the driver refused it saying that «the page
// only fits at 90 or 270», which was true of the page that was there and not of the hardware (docs/50).
uint16_t Epd47::width() const { return (rotation_ == 90 || rotation_ == 270) ? kPageW : kGlassW; }
uint16_t Epd47::height() const { return (rotation_ == 90 || rotation_ == 270) ? kPageH : kGlassH; }

bool Epd47::begin() {
  if (begun_) return true;
  // **The start is the one of its factory firmware** (0.190.59): the board, the panel, the 64k lookup table, the VCOM of this
  // glass and the built-in waveform. Epdiy owns the I2C, the PCA9535 and the TPS65185 from here on (docs/50).
  // **The conversion table is one kilobyte and not sixty-four** (0.200.73): on this chip epdiy does not use the big table at all.
  // `epd_hl_update_area` paints a *difference* image (`MODE_PACKING_1PPB_DIFFERENCE`), and for that mode `calculate_lut` returns
  // `waveform_lut_S3_VE` —which writes **256 entries of four bytes, 1 024 B**— and `get_lut_function` returns
  // `calc_epd_input_1ppB_1k_S3_VE`, which reads those 1 024 B. The library even says so itself: *«Using optimized vector
  // implementation on the ESP32-S3, only 1k of %d LUT in use!»* (`render.c:162`). So the 64 KiB that were asked for were
  // **sixty-three kilobytes of internal RAM that nobody read**, and on this board internal RAM is exactly what is missing: with
  // the radio and a download under way the log said `no room for the download task (18247 B free)` and the 10 KB task did not
  // fit. Now there are 63 KB more, and the path of painting is the same code (docs/50, docs/75, docs/95).
  epd_init(&epd_board_v7, &ED047TC1, EPD_LUT_1K);
  epd_set_vcom(vcom_mv_);
  // **The waveform the build starts with is TC2** (0.190.286, the owner: *«leave C2 at the end»*, after 0.190.284 which
  // put C1 in to try it). The two this panel has compiled are not the same:
  //
  //   - `waveforms/epdiy_ED047TC1.h`, 37 KB: the generic one, **one** temperature range (20-30 °C) and **five** modes —the three of C2
  //     plus `WHITE_TO_GL16` and `BLACK_TO_GL16`. It is the one both examples of the manufacturer really use (`ED047TC1` with
  //     `EPD_BUILTIN_WAVEFORM`) and also the one `ED047TC1` chooses by default.
  //   - `waveforms/epdiy_ED047TC2.h`, 266 KB of text: **byte for byte** the file LilyGO carries in the old branch of this board
  //     as `lib/LilyGo-EPD47-esp32s3/Waveform_header/ED047TC2.h` (48 192 bytes of table, compared value by value), with **seven**
  //     rangs de 0 a 48 °C i tres modes. `builtin_waveforms.c` d'epdiy diu d'on surt: *«Alternative Waveform added by Lilygo on Oct
  //     2021»*.
  //
  // So **the table calibrated for this panel is C2** and it is the one that stays. C1 does not leave: it is a pointer of the state
  // of epdiy and `panel wave tc1` puts it in hot, without restarting (docs/50, docs/95).
  g_state = epd_hl_init(&epdiy_ED047TC2);
  frame_ = epd_hl_get_framebuffer(&g_state);
  if (frame_ == nullptr) {
    error_ = "epdiy has no framebuffer for this panel";
    return false;
  }
  g_ready = true;
  begun_ = true;
  // **I el corrent no es queda obert** (0.190.60): their own firmware powers the supply **around every update** —`epd_poweron()`
  // … `epd_hl_update_screen()` … `epd_poweroff()`— and the voltages on all day are an ink that moves when it should not
  // (docs/50, docs/95).
  // **And the clock of the bus, at twenty-four and not at twenty** (0.190.139, the owner: *«panel bench kills the machine...»* and, after measuring it
  // again, the numbers of 446 ms that were the ones of twenty megahertz). The panel holds up to twenty-six —the manufacturer goes at 26.6 in its example—
  // and the board has painted at twenty-four with no broken line: `panel bus 24` was a command that was not saved, so every flash went back
  // to twenty and nobody knew until the milliseconds did not add up. What is a person's choice stays in `panel bus`; what is a
  // parameter of the driver, here (docs/50, docs/95).
  const uint32_t kGlassMhz = 24;
  if (epd_lcd_pixel_clock_MHz() != static_cast<int>(kGlassMhz)) epd_lcd_set_pixel_clock_MHz(static_cast<int>(kGlassMhz));
  logf(pal::kLogInfo, "PANEL", "epdiy %s, %ux%u of glass at %u MHz, the waveform is the %s", "2.0.0",
       static_cast<unsigned>(epd_width()), static_cast<unsigned>(epd_height()),
       static_cast<unsigned>(epd_lcd_pixel_clock_MHz()), waveform_);
  return true;
}

// **The four turns, and each one is the map of the page to the frame of the chip** (0.190.281): with the 540 × 960 page the two cuts
// cross the axes; with the landscape page of 960 × 540 the zero turn is the identity and the one of a hundred and eighty is the whole turn —
// the two sides minus one— (docs/50).
void Epd47::to_glass(uint16_t px, uint16_t py, uint16_t& gx, uint16_t& gy) const {
  switch (rotation_) {
    case 90:
      gx = static_cast<uint16_t>(kPageH - 1 - py);
      gy = px;
      return;
    case 180:
      gx = static_cast<uint16_t>(kGlassW - 1 - px);
      gy = static_cast<uint16_t>(kGlassH - 1 - py);
      return;
    case 0:
      gx = px;
      gy = py;
      return;
    default:  // 270, the turn the system has always used
      gx = py;
      gy = static_cast<uint16_t>(kPageW - 1 - px);
      return;
  }
}

void Epd47::put(uint16_t gx, uint16_t gy, uint8_t level) {
  if (frame_ == nullptr || gx >= kGlassW || gy >= kGlassH) return;
  uint8_t* at = frame_ + static_cast<uint32_t>(gy) * kGlassStride + (gx >> 1);
  const uint8_t nibble = static_cast<uint8_t>(level & 0x0F);
  if ((gx & 1u) != 0) {
    *at = static_cast<uint8_t>((*at & 0xF0) | nibble);
  } else {
    *at = static_cast<uint8_t>((*at & 0x0F) | (nibble << 4));
  }
}

bool Epd47::read_row(uint16_t y, uint8_t* packed, uint16_t stride) const {
  if (packed == nullptr || frame_ == nullptr) return false;
  const uint16_t page_w = width();
  const uint16_t page_h = height();
  if (y >= page_h || page_w == 0) return false;
  const uint16_t line = static_cast<uint16_t>((page_w + 1) / 2);
  if (stride < line) return false;

  for (uint16_t x = 0; x < page_w; ++x) {
    uint16_t gx = 0;
    uint16_t gy = 0;
    to_glass(x, y, gx, gy);
    const uint8_t level = get(gx, gy);
    if ((x & 1u) == 0) {
      packed[x >> 1] = static_cast<uint8_t>(level << 4);
    } else {
      packed[x >> 1] = static_cast<uint8_t>(packed[x >> 1] | level);
    }
  }
  // **La mitja parella d'una amplada senar és paper**: the absent pixel behind the last column is not somebody else's nibble.
  if ((page_w & 1u) != 0) packed[line - 1] = static_cast<uint8_t>(packed[line - 1] | 0x0F);

  return true;
}

uint8_t Epd47::get(uint16_t gx, uint16_t gy) const {
  if (frame_ == nullptr || gx >= kGlassW || gy >= kGlassH) return 15;
  const uint8_t at = frame_[static_cast<uint32_t>(gy) * kGlassStride + (gx >> 1)];
  return ((gx & 1u) != 0) ? static_cast<uint8_t>(at & 0x0F) : static_cast<uint8_t>((at >> 4) & 0x0F);
}

void Epd47::mark(uint16_t x, uint16_t y, uint16_t w, uint16_t h) {
  const uint16_t page_w = width();
  const uint16_t page_h = height();
  if (w == 0 || h == 0 || x >= page_w || y >= page_h) return;
  const uint16_t x1 = static_cast<uint16_t>(x + w - 1 >= page_w ? page_w - 1 : x + w - 1);
  const uint16_t y1 = static_cast<uint16_t>(y + h - 1 >= page_h ? page_h - 1 : y + h - 1);
  if (x < dirty_x0_) dirty_x0_ = x;
  if (y < dirty_y0_) dirty_y0_ = y;
  if (x1 > dirty_x1_) dirty_x1_ = x1;
  if (y1 > dirty_y1_) dirty_y1_ = y1;
}

void Epd47::forget_the_dirty() {
  dirty_x0_ = 0xFFFF;
  dirty_y0_ = 0xFFFF;
  dirty_x1_ = 0;
  dirty_y1_ = 0;
}

void Epd47::dirty_glass(uint16_t& gx0, uint16_t& gy0, uint16_t& gx1, uint16_t& gy1) const {
  gx0 = 0;
  gy0 = 0;
  gx1 = kGlassW - 1;
  gy1 = kGlassH - 1;
  if (nothing_dirty()) return;
  // **The four corners**, because a ninety degree turn inverts one of the two axes and the minimum of the rows is not the
  // minimum of the columns (docs/50).
  gx0 = kGlassW - 1;
  gy0 = kGlassH - 1;
  gx1 = 0;
  gy1 = 0;
  const uint16_t xs[2] = {dirty_x0_, dirty_x1_};
  const uint16_t ys[2] = {dirty_y0_, dirty_y1_};
  for (int i = 0; i < 2; ++i) {
    for (int j = 0; j < 2; ++j) {
      uint16_t gx = 0;
      uint16_t gy = 0;
      to_glass(xs[i], ys[j], gx, gy);
      if (gx < gx0) gx0 = gx;
      if (gy < gy0) gy0 = gy;
      if (gx > gx1) gx1 = gx;
      if (gy > gy1) gy1 = gy;
    }
  }
}

void Epd47::clear(uint8_t level) {
  if (frame_ == nullptr) return;
  const uint8_t nibble = static_cast<uint8_t>(level & 0x0F);
  memset(frame_, static_cast<int>((nibble << 4) | nibble), static_cast<size_t>(kGlassW) * kGlassStride);
  mark(0, 0, width(), height());
}

void Epd47::fill_rect(uint16_t x, uint16_t y, uint16_t w, uint16_t h, uint8_t level) {
  mark(x, y, w, h);
  for (uint16_t j = 0; j < h; ++j) {
    const uint16_t py = static_cast<uint16_t>(y + j);
    if (py >= height()) return;
    for (uint16_t i = 0; i < w; ++i) {
      const uint16_t px = static_cast<uint16_t>(x + i);
      if (px >= width()) break;
      uint16_t gx = 0;
      uint16_t gy = 0;
      to_glass(px, py, gx, gy);
      put(gx, gy, level);
    }
  }
}

void Epd47::pixel(uint16_t x, uint16_t y, uint8_t level) {
  if (x >= width() || y >= height()) return;
  mark(x, y, 1, 1);
  uint16_t gx = 0;
  uint16_t gy = 0;
  to_glass(x, y, gx, gy);
  put(gx, gy, level);
}

void Epd47::blit(uint16_t x, uint16_t y, uint16_t w, uint16_t h, const uint8_t* packed, uint16_t stride) {
  if (packed == nullptr) return;
  mark(x, y, w, h);
  for (uint16_t j = 0; j < h; ++j) {
    const uint16_t py = static_cast<uint16_t>(y + j);
    if (py >= height()) return;
    const uint8_t* line = packed + static_cast<uint32_t>(j) * stride;
    for (uint16_t i = 0; i < w; ++i) {
      const uint16_t px = static_cast<uint16_t>(x + i);
      if (px >= width()) break;
      // The left pixel of a byte is the high nibble (docs/50): the source is indexed by its own column and not by the
      // column it lands on, which is what makes an odd `x` read the right pixel.
      const uint8_t pair = line[i >> 1];
      const uint8_t level = ((i & 1u) != 0) ? static_cast<uint8_t>(pair & 0x0F) : static_cast<uint8_t>((pair >> 4) & 0x0F);
      uint16_t gx = 0;
      uint16_t gy = 0;
      to_glass(px, py, gx, gy);
      put(gx, gy, level);
    }
  }
}

bool Epd47::set_rotation(uint16_t degrees) {
  // **The four, and what decides is the shape of the page** (0.190.281): a quarter turn gives the portrait page of 540 × 960
  // and no turn at all gives the screen frame, 960 × 540; what is not a turn is refused (docs/50).
  if (degrees != 0 && degrees != 90 && degrees != 180 && degrees != 270) {
    error_ = "a turn is 0, 90, 180 or 270";
    return false;
  }
  rotation_ = degrees;
  // **And the page is again what has to be painted**: what is in the framebuffer was drawn in the frame of the page before, so
  // the whole screen is sent again when somebody paints (docs/50, docs/95).
  mark(0, 0, width(), height());
  return true;
}

// **Two seconds of voltages on after the last paint** (0.190.140): the time a person takes to change line or to do a short
// scroll, which is when the TPS already warm saves the hundred milliseconds of `POWER_GOOD`.
const uint32_t kKeepWarmMs = 2000;

bool Epd47::wash_the_glass() {
  if (!begin()) return false;
  if (!powered_) {
    epd_poweron();
    powered_ = true;
  }
  // **The page and the idea of the screen, both of them on paper** (0.192.11): the caller's buffer is left white —that is what the screen is about to
  // be— and epdiy's own idea of the panel too, so the first page that comes does not carry a diff against a picture that is no longer there
  // (docs/50).
  memset(frame_, 0xFF, static_cast<size_t>(kGlassW) * kGlassStride);
  epd_hl_set_all_white(&g_state);
  const uint32_t started = static_cast<uint32_t>(esp_timer_get_time());
  // **And the screen, with the cycle of its waveform**: `epd_clear()` pushes the whole screen through three rounds of dark and white —the
  // panel's own timing, no LUT, no diff—, which is what leaves paper on a glass that was showing something this driver never sent
  // (docs/50, docs/95).
  epd_clear();
  const uint32_t took_ms = (static_cast<uint32_t>(esp_timer_get_time()) - started) / 1000u;
  // Nothing is owed to the page: the glass is paper and the buffer says paper (docs/30).
  forget_the_dirty();
  epd_poweroff();
  powered_ = false;
  logf(pal::kLogInfo, "PANEL", "%s: the whole glass cleared by its own cycle, %u ms, paper", "epdiy",
       static_cast<unsigned>(took_ms));
  return true;
}

bool Epd47::flush(UpdateMode mode) {
  if (!begin()) return false;
  // **The voltages, at every paint** (0.190.60), like its `screen_update()`: they come up, the page is written and they go down
  // again, so the screen does not stay with the rails open between two hours (docs/50).
  if (!powered_) {
    epd_poweron();
    powered_ = true;
  }
  const enum EpdDrawMode draw = mode_of(mode);
  // **And here there is NO previous wash** (0.190.82, and 0.190.60 put it in wrong). Their `grayscale_test` calls
  // `epd_clear()` before `MODE_GC16`, and what I did was copy it without looking at what it does: **`epd_clear()` cleans the WHOLE
  // SCREEN**, and then what was painted again was only the marked window — so every paint that cleans was paid
  // as a whole screen (twenty-five passes over the whole screen) and left white everything that was outside the window. It was
  // exactly what the owner saw: *«the redraw is a disaster, the whole screen, very slow»*.
  //
  // **And it is not needed**: the waveform of this panel for `MODE_GC16` is a transition matrix **16 × 16** —every level has a code
  // for every output level, checked in the 38 frames of `epd_wp_ED047TC2_2_9_data`—, so **it knows how to take a pixel from any
  // grey to any other** and it does not count from white paper. The wash is only needed with the modes that do count from
  // white (`MODE_EPDIY_WHITE_TO_GL16`), which this system does not ask for (docs/50, docs/95).
  // **The rectangle that has changed is what is painted** (0.190.40): epdiy can update an area, so an hour that changes does not have
  // to cost the page; and if nothing has changed nothing is painted (docs/50, docs/95).
  const bool nothing = (dirty_x0_ > dirty_x1_ || dirty_y0_ > dirty_y1_);
  const uint32_t started = static_cast<uint32_t>(esp_timer_get_time());
  if (nothing) {
    const uint32_t took = static_cast<uint32_t>(esp_timer_get_time()) - started;
    logf(pal::kLogDebug, "PANEL", "%s: nothing changed, no paint (%u ms)", "epdiy", static_cast<unsigned>(took / 1000u));
    epd_poweroff();
    powered_ = false;
    return true;
  }
  uint16_t gx0 = 0;
  uint16_t gy0 = 0;
  uint16_t gx1 = 0;
  uint16_t gy1 = 0;
  dirty_glass(gx0, gy0, gx1, gy1);
  EpdRect area = {};
  area.x = gx0;
  area.y = gy0;
  area.width = static_cast<int>(gx1 - gx0 + 1);
  area.height = static_cast<int>(gy1 - gy0 + 1);
  // **While this lasts, the voltages belong to this paint** (1.1.21): the waveform line of a whole page is seconds and
  // epdiy lets the turn run between frames, so `poll()` could find the clock of the rest overdue half way through the paint and cut
  // the current of the panel —the peripheral stopped and the two `epd_prep` threads turned for ever (`Task watchdog` on the board)—
  // (docs/50, docs/95).
  painting_ = true;
  const enum EpdDrawError err = epd_hl_update_area(&g_state, static_cast<enum EpdDrawMode>(draw), temperature(), area);
  painting_ = false;
  const uint32_t took_ms = (static_cast<uint32_t>(esp_timer_get_time()) - started) / 1000u;
  // **And what it has cost, which is now its number and not mine** (docs/95): the mode, the area and the milliseconds, which is what
  // the log has always said about a paint (docs/50).
  logf(pal::kLogDebug, "PANEL", "%s: %d,%d %dx%d of the glass, mode %d, %u ms, %s", "epdiy", static_cast<int>(area.x),
       static_cast<int>(area.y), area.width, area.height, static_cast<int>(draw), static_cast<unsigned>(took_ms),
       err == EPD_DRAW_SUCCESS ? "ok" : "with an error");
  forget_the_dirty();
  // **The voltages stay, and that is what saves a hundred milliseconds per paint** (0.190.140, the owner: *«yes, leave them on for 2 s after
  // the last paint»*). The manufacturer takes them up and down at every update, so every paint pays the `POWER_GOOD` and the VCOM whole; in a
  // UI that paints ten times in a row that was a second of voltages and not of ink. `poll` takes them down when the screen has been quiet for two seconds, and
  // `rest` before sleeping (docs/50, docs/95).
  last_paint_ms_ = static_cast<uint32_t>(esp_timer_get_time() / 1000);
  if (err != EPD_DRAW_SUCCESS) {
    error_ = "epdiy did not finish that paint";
    return false;
  }
  return true;
}

// **A turned area, right way round and back, which is its own undo** (0.190.124): the two nibbles of a byte are two pixels and flipping them both is
// the same as flipping the picture, so inverting it twice leaves the framebuffer exactly as it was. The area is rounded to bytes, which means
// that at most one extra pixel is inverted at each end —inside the screen and turned back straight after— (docs/50).
void Epd47::flip_the_area(uint16_t x, uint16_t y, uint16_t w, uint16_t h) {
  if (frame_ == nullptr || w == 0 || h == 0) return;
  uint32_t left = x & ~1u;
  uint32_t right = (static_cast<uint32_t>(x) + w + 1u) & ~1u;
  if (right > kGlassW) right = kGlassW;
  if (left >= right) return;
  for (uint32_t row = y; row < static_cast<uint32_t>(y) + h && row < kGlassH; ++row) {
    uint8_t* at = frame_ + row * kGlassStride + (left >> 1);
    const uint32_t bytes = (right - left) >> 1;
    for (uint32_t i = 0; i < bytes; ++i) at[i] = static_cast<uint8_t>(~at[i]);
  }
}

// **A paint that only counts** (0.190.123): the same path as `flush` —the voltages, the waveform of the temperature the panel says and the
// taking down of the voltages— but with the area that whoever measures asks for. **And there has to be a real change** (0.190.124): the first version of this asked
// the panel to paint an area that was already painted, epdiy compared the two framebuffers, found nothing to do and answered **1 ms** —the owner's
// `panel bench` said a thousand pictures a second for a strip of forty-eight rows—, and what that measured was no paint at all. Now the area is turned, is
// painted and is turned back at the next call: every call has its change and the image of the screen ends where it began. Zero is a panel that is not there
// or an area that does not fit (docs/50, docs/95).
uint32_t Epd47::paint_for_the_count(uint16_t x, uint16_t y, uint16_t w, uint16_t h, UpdateMode mode) {
  if (!begin()) return 0;
  if (w == 0 || h == 0) return 0;
  if (static_cast<uint32_t>(x) + w > kGlassW || static_cast<uint32_t>(y) + h > kGlassH) return 0;
  flip_the_area(x, y, w, h);
  if (!powered_) {
    epd_poweron();
    powered_ = true;
  }
  EpdRect area = {};
  area.x = static_cast<int>(x);
  area.y = static_cast<int>(y);
  area.width = static_cast<int>(w);
  area.height = static_cast<int>(h);
  const uint32_t started = static_cast<uint32_t>(esp_timer_get_time());
  (void)epd_hl_update_area(&g_state, static_cast<enum EpdDrawMode>(mode_of(mode)), temperature(), area);
  const uint32_t took = static_cast<uint32_t>(esp_timer_get_time()) - started;
  epd_poweroff();
  powered_ = false;
  return took / 1000u;
}

// **The eight tables of epdiy, all of them in the binary** (0.190.135, the owner: *«could you add all the waveforms? I want to try them»*). `builtin_waveforms.c`
// includes every table the library carries and here only the name is needed to choose one: what decides which one is used is a pointer of the state
// (`state->waveform`), so **they are changed in hot** —without restarting and without touching what is painted— and the next paint asks the
// new one. Only two are of this panel (the ED047 ones, of 4.7"); the other six are of screens of six, nine and thirteen inches and **are not for this
// ink**: they are tried because what is looked for is to understand the greys, and what they will do is paint with the waveform of another panel (docs/50, docs/95).
extern "C" {
extern const EpdWaveform epdiy_ED047TC1;
extern const EpdWaveform epdiy_ED047TC2;
extern const EpdWaveform epdiy_ED060SC4;
extern const EpdWaveform epdiy_ED060SCT;
extern const EpdWaveform epdiy_ED060XC3;
extern const EpdWaveform epdiy_ED097OC4;
extern const EpdWaveform epdiy_ED097TC2;
extern const EpdWaveform epdiy_ED133UT2;
}

namespace {

struct WaveformChoice {
  const char* name;
  const EpdWaveform* table;
};

// **The names of the prompt, and the first is the short alias of the two of this panel**: `panel wave tc1` and `panel wave ed047tc1` are the same.
const WaveformChoice kWaveforms[] = {
    {"tc1", &epdiy_ED047TC1},
    {"tc2", &epdiy_ED047TC2},
    {"ed047tc1", &epdiy_ED047TC1},
    {"ed047tc2", &epdiy_ED047TC2},
    {"ed060sc4", &epdiy_ED060SC4},
    {"ed060sct", &epdiy_ED060SCT},
    {"ed060xc3", &epdiy_ED060XC3},
    {"ed097oc4", &epdiy_ED097OC4},
    {"ed097tc2", &epdiy_ED097TC2},
    {"ed133ut2", &epdiy_ED133UT2},
};
const uint8_t kWaveformCount = static_cast<uint8_t>(sizeof(kWaveforms) / sizeof(kWaveforms[0]));
// **The names that can be asked for, without repeating the two aliases** (the listing of the prompt has to say them all once).
const char* const kListed[] = {"ed047tc1", "ed047tc2", "ed060sc4", "ed060sct", "ed060xc3", "ed097oc4", "ed097tc2", "ed133ut2"};
const uint8_t kListedCount = static_cast<uint8_t>(sizeof(kListed) / sizeof(kListed[0]));

}  // namespace

const char* Epd47::waveform_at(uint8_t index, uint8_t* modes, uint8_t* ranges) const {
  if (index >= kListedCount) return nullptr;
  const char* name = kListed[index];
  const EpdWaveform* table = nullptr;
  for (uint8_t i = 0; i < kWaveformCount; ++i) {
    if (strcmp(name, kWaveforms[i].name) == 0) {
      table = kWaveforms[i].table;
      break;
    }
  }
  if (table != nullptr) {
    if (modes != nullptr) *modes = static_cast<uint8_t>(table->num_modes);
    if (ranges != nullptr) *ranges = static_cast<uint8_t>(table->num_temp_ranges);
  }
  return name;
}

bool Epd47::set_waveform(const char* name) {
  if (name == nullptr) return false;
  for (uint8_t i = 0; i < kWaveformCount; ++i) {
    if (strcmp(name, kWaveforms[i].name) != 0) continue;
    g_state.waveform = kWaveforms[i].table;
    waveform_ = (strncmp(name, "tc", 2) == 0) ? ((name[2] == '1') ? "ed047tc1" : "ed047tc2") : name;
    logf(pal::kLogInfo, "PANEL", "the waveform is the %s (%d modes, %d temperature range(s))", waveform_,
         g_state.waveform->num_modes, g_state.waveform->num_temp_ranges);
    return true;
  }
  error_ = "this build carries the eight waveforms of epdiy and that is not one of them";
  return false;
}

// **The temperature of the range of the waveform** (1.0.12): three answers in order —the number a person has set by hand, the one the
// gauge says of the cell, or the one the epdiy board answers when there is nothing to measure—, and the second is remembered for ten seconds so that
// a paint of five milliseconds does not pay an I2C transaction to say the same thing, and because the cell does not change temperature in
// deu segons (docs/50, docs/95).
int Epd47::temperature() const {
  if (held_) return held_celsius_;
  const uint32_t now = static_cast<uint32_t>(esp_timer_get_time() / 1000);
  const bool stale = !measured_once_ || (now - measured_at_ms_) >= kMeasureEveryMs;
  if (stale) {
    int celsius = 0;
    measured_ok_ = (gauge_ != nullptr) && gauge_->cell_celsius(celsius);
    if (measured_ok_) measured_celsius_ = celsius;
    measured_at_ms_ = now;
    measured_once_ = true;
  }
  // **The epdiy board is the answer of always and there is no other**: `epd_board_v7` answers twenty degrees, which is what this
  // system has painted until today; if the gauge does not answer, nothing is invented (docs/50).
  if (!measured_ok_) return static_cast<int>(epd_ambient_temperature());
  return measured_celsius_;
}

bool Epd47::set_temperature(int celsius) {
  held_celsius_ = celsius;
  held_ = true;
  logf(pal::kLogInfo, "PANEL", "the waveform is chosen for the %d C a person held, and the %s of the table is the one that paints",
       celsius, waveform_);
  return true;
}

bool Epd47::clear_temperature() {
  held_ = false;
  measured_once_ = false;  // the next paint asks the cell again, which is what "auto" means
  const int now = temperature();
  logf(pal::kLogInfo, "PANEL", "the waveform follows the cell again: %d C%s", now,
       measured_ok_ ? "" : " (no thermometer, the board's own twenty)");
  return measured_ok_;
}

bool Epd47::set_vcom_mv(uint16_t mv) {
  // **The limits are the chip's and not this file's**: the TPS65185 gives from zero to five thousand one hundred millivolts in steps of ten, and
  // nothing outside that is a VCOM but an invented register (docs/50).
  if (mv == 0 || mv > 5100) {
    error_ = "that is not a VCOM this supply can make";
    return false;
  }
  vcom_mv_ = mv;
  if (!begun_) return true;
  // **And it has to be turned on again for it to take it**: the value is written to the supply when the rails come up, so what is
  // done is take them down, write it and bring them up again; the image does not move because it is ink (docs/50, docs/95).
  //
  // **And they are left as they were** (0.190.285): a screen that was asleep must not stay with the current open just for having been told a
  // new VCOM —what whispers to the ink all day is precisely what `begin()` promises not to do—, so what is remembered
  // is whether they were up and, if they were not, they are taken down again (docs/50, docs/95).
  const bool was_powered = powered_;
  if (powered_) {
    epd_poweroff();
    powered_ = false;
  }
  epd_set_vcom(mv);
  epd_poweron();
  powered_ = true;
  if (!was_powered) {
    epd_poweroff();
    powered_ = false;
  }
  logf(pal::kLogInfo, "PANEL", "the supply now holds VCOM at %u mV, and the rails are %s", static_cast<unsigned>(mv),
       powered_ ? "up" : "down");
  return true;
}

uint32_t Epd47::bus_mhz() const {
  // **The real number and not the one that was asked for**: epdiy takes the clock down on its own when the cache line does not please it, so
  // what counts is what the peripheral has set (docs/50, docs/95).
  return begun_ ? static_cast<uint32_t>(epd_lcd_pixel_clock_MHz()) : 0u;
}

bool Epd47::set_bus_mhz(uint32_t mhz) {
  // **The limits are the panel's**: twenty megahertz is what its table gives and what its firmware uses, and nothing below two
  // pays for the trip; in between, what the board holds is what is seen (docs/50).
  if (mhz < 2 || mhz > 26) {
    error_ = "the bus of this panel does not take that clock";
    return false;
  }
  if (!begun_) {
    error_ = "the glass is not up yet";
    return false;
  }
  epd_lcd_set_pixel_clock_MHz(static_cast<int>(mhz));
  logf(pal::kLogInfo, "PANEL", "the pixels travel at %u MHz (asked for %u)", static_cast<unsigned>(bus_mhz()),
       static_cast<unsigned>(mhz));
  return true;
}

// **The turn of the panel** (0.190.140): if the voltages are up and nobody has painted for two seconds, down. The number is the one of a person who
// reads a page and changes line: long enough that the paints of a scroll find the TPS already warm and short enough that the rest does not
// pay the current of a source that is on (docs/50, docs/60, docs/95).
void Epd47::poll() {
  if (!powered_ || last_paint_ms_ == 0) return;
  // **A paint under way has no rest** (1.1.21): cutting the current here kills the frame that is being written and the LCD peripheral
  // never comes back —what was seen was `epd_prep` on both cores and the `Task watchdog` every five seconds— (docs/50, docs/95).
  if (painting_) return;
  const uint32_t now = static_cast<uint32_t>(esp_timer_get_time() / 1000);
  if ((now - last_paint_ms_) < kKeepWarmMs) return;
  epd_poweroff();
  powered_ = false;
  last_paint_ms_ = 0;
  // **And it is said**, because this line is the one that separates a board at rest from one that spends a source that is on and nobody asked for (docs/60).
  logf(pal::kLogDebug, "PANEL", "the supply is down again: %u ms without a paint", static_cast<unsigned>(kKeepWarmMs));
}

bool Epd47::rest() {
  if (!begun_ || !powered_) return false;
  epd_poweroff();
  powered_ = false;
  return true;
}

ISurface* t5s3_epd47(Pca9535* expander, II2c* bus, T5Gauge* gauge) {
  static Epd47 glass(expander, bus, gauge);
  return &glass;
}

}  // namespace hal
