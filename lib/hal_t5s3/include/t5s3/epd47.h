// **The glass of this board, driven by epdiy** (0.190.59, and it is the owner's decision: *«integra la llibreria i abandona el driver
// propi»*). This file used to declare a driver written from scratch in this project. It is now a thin adapter: the panel is an
// ED047TC1 of 4.7 inches, 960 × 540 and sixteen levels, with no controller between the chip and the glass, and the library that
// the board's own repository ships (`lib/epdiy`, version 2.0.0, LGPL-3) is the one that clocks it — rows, phases, waveform,
// temperature, supply and all.
//
// **What this file still owns** is the page: the mapping between the portrait page the kernel draws (540 × 960) and the
// landscape glass, the level of a pixel, and the rectangle that has changed. Nothing of the wire.
#ifndef LUNOK_T5S3_EPD47_H
#define LUNOK_T5S3_EPD47_H

#include <stdint.h>

#include "hal/hal.h"
#include "t5s3/expander.h"
#include "t5s3/gauge.h"

namespace hal {

// The glass of this board: a page of 540 × 960 that lives in epdiy's framebuffer, and a paint that is a call into epdiy
// (docs/50).
class Epd47 : public ISurface {
 public:
  // **The two chips the board has beside the panel** (the expander and the bus of the supply): epdiy opens the PCA9535 and the
  // TPS65185 itself, so these two are not used here and stay in the signature because the board has them (docs/50).
  // **And the board's thermometer, which is the gauge's** (1.0.12): the panel asks the cell how warm the board is before choosing a
  // range of its waveform, and the gauge is the only chip of this board that knows a real number of it; it can be null, and then the panel
  // stays with the twenty degrees that the epdiy board always answers (docs/50, docs/95).
  Epd47(Pca9535* expander, II2c* bus, T5Gauge* gauge);

  // **The panel, running**: epdiy takes care of the bus, the pins, the waveform and the voltages. False is a panel that is not
  // there, and `last_error()` says why (docs/50).
  bool begin();

  uint16_t width() const override;
  uint16_t height() const override;
  uint16_t glass_width() const override { return kGlassW; }
  uint16_t glass_height() const override { return kGlassH; }
  void clear(uint8_t level) override;
  void fill_rect(uint16_t x, uint16_t y, uint16_t w, uint16_t h, uint8_t level) override;
  void pixel(uint16_t x, uint16_t y, uint8_t level) override;
  void blit(uint16_t x, uint16_t y, uint16_t w, uint16_t h, const uint8_t* packed, uint16_t stride) override;

  // **The page, given back** (0.192.59): the framebuffer of epdiy is in the frame of the screen —960×540, and the page is one to be turned—,
  // so **the turn is undone by this file** (`to_glass`) and the kernel receives the image in the frame of the page, which is the one a
  // person looks at and the one a file has to carry (docs/50, docs/85). A row of five hundred and forty cells is five hundred and forty
  // reads of a nibble when a capture asks for it and not one pixel of anything.
  bool read_row(uint16_t y, uint8_t* packed, uint16_t stride) const override;

  // **One paint is one call to epdiy**: the quality the kernel asks for is the draw mode the library takes, and the library
  // decides how many phases that is, with its own transition matrix and its own temperature (docs/50, docs/95).
  bool flush(UpdateMode mode) override;
  // **The real wash of this panel** (0.192.11): epdiy is born believing that the screen is **white** —`epd_hl_init` sets the buffer that says «what
  // is on the screen» to `0xFF`—, so a `clear(15)` followed by a `gc16` is an empty diff: not one pixel is sent and the drawing of the sleep stays
  // where it was while the log says it has been washed (the owner, 25/11: *«I STILL SEE THE SLEEP IMAGE UNDER THE GRID OF THE HOME»*). What does
  // erase is the cycle of the panel itself —`epd_clear()`: three turns of black/white over the whole screen, with no buffer in between—, and that is the
  // most this board knows how to clean (docs/50, docs/95).
  bool wash_the_glass() override;
  bool idle() override { return true; }
  // **And the turn of the panel**: the voltages stay on for two seconds after the last paint and then go down (docs/50).
  void poll() override;
  // **And a paint for the measuring** (0.190.123): the same path as `flush` without the dirty rectangle of the page, so `panel bench` can say what a
  // mode costs on this panel —with the rails coming up and going down, which is what a real paint pays— without writing over the page
  // somebody is looking at (docs/50, docs/95).
  uint32_t paint_for_the_count(uint16_t x, uint16_t y, uint16_t w, uint16_t h, UpdateMode mode) override;
  // **Here the area is not part of the price**: epdiy sends the 540 rows always and the ones that have not changed go in white, so a strip of 48 rows
  // costs the same as the whole page (docs/95). The numbers are the ones measured on the board and not the ones of the datasheet (docs/95).
  uint32_t paint_cost_ms(uint16_t w, uint16_t h, UpdateMode mode) const override {
    (void)w;
    (void)h;
    switch (mode) {
      case UpdateMode::kDu:
      case UpdateMode::kDu4:
        return 128;
      case UpdateMode::kA2:
        return 290;
      case UpdateMode::kGl16:
      case UpdateMode::kGlr16:
        return 415;
      case UpdateMode::kGc16:
      case UpdateMode::kGld16:
        return 414;
      case UpdateMode::kInit:
        return 0;
    }
    return 0;
  }

  // **The screen rests** (0.183.0): epdiy takes the voltages of the TPS65185 down and the image stays because it is ink (docs/50).
  bool rest() override;

  // Which way the page lies on the screen: the screen is landscape and the page is a portrait page of 540 × 960, so the
  // turn is this file's and not the kernel's. 90 and 270 are the two that fit (docs/50).
  bool set_rotation(uint16_t degrees) override;
  uint16_t rotation() const override { return rotation_; }

  // **The VCOM of the screen** (0.190.60): the number the TPS65185 is told before a paint, in millivolts. It is the only electrical parameter
  // that a driver can move and the factory firmware lets it be calibrated per unit, so exposing it is no invention
  // (docs/50, docs/95).
  // **The waveform, chosen by name** (0.190.134): `tc2` is the one this build carries as standard —the one LilyGO calibrated for this
  // panel— and `tc1` the generic one of the examples, which is put in hot with `panel wave tc1`. Changing it is changing the pointer of the state
  // of epdiy, so the page that is on the screen is not touched (docs/50).
  const char* waveform() const override { return waveform_; }
  const char* waveform_at(uint8_t index, uint8_t* modes = nullptr, uint8_t* ranges = nullptr) const override;
  bool set_waveform(const char* name) override;

  uint16_t vcom_mv() const override { return vcom_mv_; }
  bool set_vcom_mv(uint16_t mv) override;

  // **The temperature the range of the waveform is chosen with** (1.0.12, the owner: *«is the temperature range manual?»*): the table
  // of this panel has **seven ranges of three degrees from 0 to 48** and epdiy asks for a temperature on **every paint**, but the
  // board it is given (`epd_board_v7`) answers a constant twenty —`epd_board_ambient_temperature()` is `return 20;`, in this tree
  // and in LilyGO's—, so the real range never changed. The chip of this board has a thermometer of its own that
  // nobody was asking (see `t5s3/chip_temp.h`), and that is what is given now; `panel temp <c>` has one set by hand to compare
  // and `panel temp auto` puts it back on the chip (docs/50, docs/95).
  int temperature() const override;
  bool temperature_is_measured() const override { return !held_ && measured_ok_; }
  bool temperature_is_held() const override { return held_; }
  bool set_temperature(int celsius) override;
  bool clear_temperature() override;

  // **The clock of the bus, which is a lever of this project** (0.190.84): epdiy reads the clock of the panel at initialisation
  // and takes it down if the cache line is 32 bytes (which is the case of this board's Arduino); what decides how long a row takes
  // is this number, and that is why it can be changed in hot with `panel bus <mhz>` and see whether the image holds (docs/50, docs/95).
  uint32_t bus_mhz() const override;
  bool set_bus_mhz(uint32_t mhz) override;

  // **The bus and the port are no longer this project's**: epdiy has them in its `epd_board_v7` (twenty megahertz, a port of six
  // microseconds on a line of twelve, CKV by RMT), so there is nothing to answer here and the prompt says so (docs/50).
  const char* last_error() const override { return error_; }

 private:
  // **Turning an area of the framebuffer is the undoing of a paint for the count** (0.190.124): `paint_for_the_count` turns it so that there is a change that
  // epdiy wants to paint, and the next call turns it again. It lives here and not in the kernel because the framebuffer is epdiy's (docs/50).
  void flip_the_area(uint16_t x, uint16_t y, uint16_t w, uint16_t h);

  // The glass's own frame: 960 × 540, four bits a pixel, and it is **epdiy's buffer**, not a copy (docs/50).
  // **The VCOM of this screen**, in millivolts: **1560**, which is the value both examples of the board set (`epd_set_vcom(1560)`)
  // and the one the board ships with (docs/50, docs/95). It lives here, next to the member that keeps it, because a number written
  // twice is a number that can drift: the driver reads `vcom_mv_` and this is what it starts as.
  static constexpr uint16_t kVcomMillivolts = 1560;
  static const uint16_t kGlassW = 960;
  static const uint16_t kGlassH = 540;
  static const uint16_t kGlassStride = kGlassW / 2;
  // **The whole frame is the rows times the stride** and not the width times the stride: epdiy's buffer is
  // `epd_width() / 2 * epd_height()`, 259 200 bytes, and the product of the width was 460 800 —201 600 bytes of
  // paper past the end, into the free PSRAM of the heap (1.2.18, the owner's board, docs/95).
  static const uint32_t kGlassBytes = static_cast<uint32_t>(kGlassH) * kGlassStride;
  static const uint16_t kPageW = 540;
  static const uint16_t kPageH = 960;

  void to_glass(uint16_t px, uint16_t py, uint16_t& gx, uint16_t& gy) const;
  void put(uint16_t gx, uint16_t gy, uint8_t level);
  uint8_t get(uint16_t gx, uint16_t gy) const;
  bool nothing_dirty() const { return dirty_x0_ > dirty_x1_ || dirty_y0_ > dirty_y1_; }
  void mark(uint16_t x, uint16_t y, uint16_t w, uint16_t h);
  void forget_the_dirty();
  // **The marked rectangle, carried to the screen** (0.190.40): the four corners, because the ninety degree turn inverts one of the
  // two axes and the minimum of the rows is not the minimum of the columns (docs/50).
  void dirty_glass(uint16_t& gx0, uint16_t& gy0, uint16_t& gx1, uint16_t& gy1) const;

  Pca9535* expander_;
  II2c* bus_;
  T5Gauge* gauge_;
  uint8_t* frame_ = nullptr;
  bool begun_ = false;
  bool powered_ = false;
  uint16_t rotation_ = 270;
  uint16_t vcom_mv_ = kVcomMillivolts;
  // **Which table is in the epdiy state right now** (0.190.134): the name, so that the prompt can say which one is there.
  const char* waveform_ = "tc2";
  // **The temperature that is given to the waveform** (1.0.12): the chip's own, cached for a while because a paint of five
  // milliseconds should not pay a conversion of the ADC, or the number a person held with `panel temp <c>`. **Zero graus vol dir un
  // real measurement**: the ranges of the table reach 0, so a flag and not a sentinel decides which one is in use.
  int held_celsius_ = 0;
  bool held_ = false;
  mutable int measured_celsius_ = 0;
  mutable uint32_t measured_at_ms_ = 0;
  mutable bool measured_once_ = false;
  mutable bool measured_ok_ = false;
  // **When it was painted for the last time** (0.190.140): it is what decides when the voltages can go down.
  uint32_t last_paint_ms_ = 0;
  // **Whether there is a paint under way** (1.1.21, and it is the WDT that came out on the board): `epd_hl_update_area` of a whole page in
  // `gl16` is seconds, and epdiy lets the turn run between frames (`vTaskDelay(0)`), so `poll()` found the clock
  // of the rest overdue **half way through the paint** and took the voltages down: the LCD peripheral stopped, the two `epd_prep` threads kept turning
  // waiting for a line that would never arrive and the board hung with the `Task watchdog` (docs/50, docs/95).
  bool painting_ = false;

  uint16_t dirty_x0_ = 0xFFFF;
  uint16_t dirty_y0_ = 0xFFFF;
  uint16_t dirty_x1_ = 0;
  uint16_t dirty_y1_ = 0;
  const char* error_ = "";
};

// The panel of this board, built once (docs/50).
ISurface* t5s3_epd47(Pca9535* expander, II2c* bus, T5Gauge* gauge);

}  // namespace hal

#endif  // LUNOK_T5S3_EPD47_H
