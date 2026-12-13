// A strip of WS2812 chips that a board wired to one of its pins.
//
// **The ESP32 has no light.** What the chip has is RMT, and a WS2812 chip is written
// with it (100 ns tick, 0,8 us for a one and 0,4 us for a zero, three colours per light
// in GRB order). The board says the pin and how many lights there are; the writing is
// here, so the driver lives once and the hardware stays where it is (docs/50).
//
// The counts are template parameters and not run-time numbers on purpose: the two
// buffers below are the size of this board's strip and no bigger, and a buffer sized
// for the biggest board would be paid for by the smallest one (docs/75).
//
// How it goes on the wire is what the core already does for one light: a light is one
// WS2812 and the core's writer is 24 bits in 30 us. A strip is the same frame written
// in one go, because a light at a time is a frame of its own and the strip would latch
// every one of them (docs/50).
// **And the chip's DFS must not move the APB while a frame is going on the wire** (0.190.175): the RMT's divisor is the one of an APB at 80 MHz —eight,
// that is, a tick of a hundred nanoseconds— and with `esp_pm` on the APB can drop, so the frame would come out with times that are not
// the WS2812's and the strip would flicker. The APB lock is held for the seven hundred and fifty microseconds a frame lasts and no more
// (docs/50, docs/60).
#ifndef LUNOK_ESP32_WS2812_H
#define LUNOK_ESP32_WS2812_H

#include <cstdio>
#include <cstring>
#include <stdint.h>

#include <esp_heap_caps.h>
// **The IDF's RMT** (0.190.168, and the only one since 0.190.176): writing a frame is
// `rmt_write_items`; what does the same is the hundred-nanosecond tick and the frame's two numbers, so what changes is the door
// and not what is written through it (docs/50, docs/80).
#include <driver/rmt.h>

// **The APB lock, which is what holds the RMT's times with the chip's DFS** (0.190.175): it only exists in the builds that have
// power management on; in the rest the frame goes out as always (docs/50, docs/60).
#if defined(CONFIG_PM_ENABLE)
#include <esp_pm.h>
#endif

#include "hal/hal.h"

namespace hal {

// **The RMT item is the same in both boards** —level and duration of the first half tick and of the second— and what changes is the name of the type.
using Ws2812Item = rmt_item32_t;

constexpr float kWs2812TickNs = 100.0f;   // one RMT tick, the same the core sets
constexpr uint32_t kWs2812TicksOne = 8;   // a one: 0,8 us high...
constexpr uint32_t kWs2812TicksZero = 4;  // ...and 0,4 us low

// `kPin` is the board's, `kCount` is how many chips it put in a row, and `kMax` is the
// highest value a channel of those chips takes (docs/50).
template <uint8_t kPin, uint32_t kCount, uint32_t kMax>
class Ws2812Strip : public ILed {
 public:
  uint32_t count() override { return kCount; }
  uint32_t max_value() override { return kMax; }

  bool fill(uint8_t r, uint8_t g, uint8_t b) override {
    for (uint32_t light = 0; light < kCount; ++light) pixel(light, r, g, b);
    return true;
  }

  bool pixel(uint32_t index, uint8_t r, uint8_t g, uint8_t b) override {
    if (index >= kCount) return false;
    colours_[index * 3 + 0] = r;
    colours_[index * 3 + 1] = g;
    colours_[index * 3 + 2] = b;
    return true;
  }

  // One frame on the wire, and only when somebody asks for it: a lit light is current
  // this board spends, and the kernel is what decides when it changes (docs/75).
  void show() override {
    if (kCount == 0) return;
    // **The frame of a single light goes the same way as the one of twenty-five**: there is no shortcut through the core any more, so one
    // light and twenty-five are one loop (docs/50).
    if (!ensure_rmt()) return;
    if (!ensure_wire()) return;
    for (uint32_t light = 0; light < kCount; ++light) {
      // GRB is the order this family's chips take, and it is the order the core
      // writes in (docs/50).
      const uint8_t channel[3] = {colours_[light * 3 + 1], colours_[light * 3 + 0],
                                  colours_[light * 3 + 2]};
      for (uint32_t colour = 0; colour < 3; ++colour) {
        for (uint32_t bit = 0; bit < 8; ++bit) {
          Ws2812Item& item = wire_[(light * 24) + (colour * 8) + bit];
          const bool one = (channel[colour] & (0x80u >> bit)) != 0;
          item.level0 = 1;
          item.duration0 = one ? kWs2812TicksOne : kWs2812TicksZero;
          item.level1 = 0;
          item.duration1 = one ? kWs2812TicksZero : kWs2812TicksOne;
        }
      }
    }
    // Blocking: 750 us on the twenty-five lights, and it is one frame at a time on one
    // wire. The kernel paints at most once per turn and only when it changes
    // (docs/75).
#if defined(CONFIG_PM_ENABLE)
    if (apb_lock_ != nullptr) esp_pm_lock_acquire(static_cast<esp_pm_lock_handle_t>(apb_lock_));
#endif
    const bool written = rmt_write_items(channel_, wire_, kCount * 24, true) == ESP_OK;
#if defined(CONFIG_PM_ENABLE)
    if (apb_lock_ != nullptr) esp_pm_lock_release(static_cast<esp_pm_lock_handle_t>(apb_lock_));
#endif
    if (!written) {
      printf("led: the RMT channel refused the frame; the strip is not painted\n");
    }
  }

 private:
  // One channel of the RMT, taken the first time a frame has to go out. The core's
  // own writer does the same for the single light (docs/50).
  // **The frame on the wire is taken when a frame has to go out, and not when the board boots** (0.177.2):
  // twenty-four entries of four bytes per light are **2 400 bytes of `DRAM` held for ever** on the ATOM Matrix —a board
  // whose strip is asleep almost all day— and they were the last 584 bytes the linker of that environment did not have
  // (`region 'dram0_0_seg' overflowed by 584 bytes`, found repairing the workflow of CI). The header of this file already
  // says that the biggest board is not to be paid for by the smallest: a frame of the strip is the driver's runtime and
  // not the board's budget (docs/50, docs/75).
  bool ensure_wire() {
    if (wire_ != nullptr) return true;
    const size_t bytes = sizeof(Ws2812Item) * static_cast<size_t>(kCount) * 24u;
    wire_ = static_cast<Ws2812Item*>(heap_caps_malloc(bytes, MALLOC_CAP_DMA | MALLOC_CAP_8BIT));
    if (wire_ == nullptr) {
      printf("led: no memory for a frame of the strip; the panel stays dark\n");
      return false;
    }
    memset(wire_, 0, bytes);
    return true;
  }

  bool ensure_rmt() {
    // **The IDF's channel, with the same hundred-nanosecond tick** (0.190.168): the RMT's clock is the APB's at 80 MHz and the divisor
    // eight leaves it at ten, so a tick is what this file already counts (docs/50).
    if (ready_) return true;
    rmt_config_t config = RMT_DEFAULT_CONFIG_TX(static_cast<gpio_num_t>(kPin), channel_);
    config.clk_div = 8;
    config.mem_block_num = 1;
    if (rmt_config(&config) != ESP_OK) {
      printf("led: no RMT channel for the strip; the panel stays dark\n");
      return false;
    }
    if (rmt_driver_install(channel_, 0, 0) != ESP_OK) {
      printf("led: the RMT channel did not come up; the panel stays dark\n");
      return false;
    }
#if defined(CONFIG_PM_ENABLE)
    // **The same moment as the channel**: a lock that is not there is a frame at whatever the chip is running at, and what it
    // asks is that the APB does not move while the RMT counts (docs/50).
    esp_pm_lock_handle_t lock = nullptr;
    if (esp_pm_lock_create(ESP_PM_APB_FREQ_MAX, 0, "ws2812", &lock) == ESP_OK) apb_lock_ = lock;
#endif
    ready_ = true;
    return true;
  }

  // What the strip has to show, three bytes per light, and how it goes on the wire: 24 entries of four bytes per light,
  // which are the heap's when the first frame goes out.
  uint8_t colours_[kCount * 3] = {};
  Ws2812Item* wire_ = nullptr;
  static constexpr rmt_channel_t channel_ = RMT_CHANNEL_0;
  bool ready_ = false;
#if defined(CONFIG_PM_ENABLE)
  void* apb_lock_ = nullptr;
#endif
};

}  // namespace hal

#endif  // LUNOK_ESP32_WS2812_H
