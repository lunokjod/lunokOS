// **The test bench of the screen, and it is not the system** (0.190.127, the owner: *«More things for the eink screen! I want you to make
// this thing of the 60hz possible»*). This file does not start lunokOS: it is a loose `app_main` that is compiled with its own environment
// (`pio run -e t5s3-epd-video`) and is flashed when somebody wants to look at the panel without the kernel on top. It serves to answer a
// question the system cannot answer on its own —what it really costs to send a whole frame over the bus of this panel, and how many
// times per second they can be sent— and to grow, if needed, towards the video engine of the manufacturer (I80 + DMA + counters per
// pixel), which is the only way that gives a continuous image on an electronic ink (docs/50, docs/95).
//
// What it does now: it starts the I²C of the board, looks at whether the expander (PCA9535) and the TPS65185 are there and what they say, opens the parallel
// bus with the pins of this board and measures the sending of whole frames with the DMA. None of this touches the flash of the
// system nor its configuration: the disk and the NVS of lunokOS are neither read nor written.
#include <stdio.h>
#include <string.h>

#include "driver/gpio.h"
#include "driver/i2c.h"
#include "esp_heap_caps.h"
#include "esp_lcd_panel_io.h"
#include "esp_log.h"
#include "esp_task_wdt.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

namespace {

const char kTag[] = "epd_probe";

// **The fourteen wires of the panel** (docs/pinmap.md of the board's repository, and the same ones the kernel uses): the eight
// data lines in the order in which the nibble travels, the clock, and the four that say where a row starts and where it ends.
const int kI2cSda = 39;
const int kI2cScl = 40;
const int kCkh = 4;                              // the clock of the data (EP_CKH; the i80 calls it WR)
const int kData[8] = {5, 6, 7, 15, 16, 17, 18, 8};
const int kStv = 45;                             // starts a frame
const int kCkv = 48;                             // the vertical clock
const int kSth = 41;                             // the horizontal start of a row (the i80's "chip select")
const int kLe = 42;                              // latches the row that has just been clocked
const int kDummyDc = 46;                         // a pin the peripheral demands and the panel does not have

// **The two chips that give life to the panel**: the expander that carries `OE`, `MODE` and the four controls of the supply, and the
// TPS65185 that gives the voltages (docs/50).
const uint8_t kExpander = 0x20;
const uint8_t kTps = 0x68;
const uint8_t kTpsEnable = 0x01;
const uint8_t kTpsVcomLow = 0x03;
const uint8_t kTpsVcomHigh = 0x04;
const uint8_t kTpsPowerGood = 0x0F;
const uint16_t kVcomMillivolts = 1560;           // the number the board carries from the factory

// **A row of the bus**: 960 pixels of two bits are 240 bytes, and the buffer of the DMA is one row (docs/50).
const size_t kRowBytes = 960 / 4;
const uint16_t kRows = 540;
const uint32_t kBusHz = 24000000;                // the panel holds up to twenty-six; twenty-four is what has been measured

i2c_port_t g_i2c = I2C_NUM_0;

bool i2c_up() {
  i2c_config_t config = {};
  config.mode = I2C_MODE_MASTER;
  config.sda_io_num = kI2cSda;
  config.sda_pullup_en = GPIO_PULLUP_ENABLE;
  config.scl_io_num = kI2cScl;
  config.scl_pullup_en = GPIO_PULLUP_ENABLE;
  config.master.clk_speed = 400000;
  if (i2c_param_config(g_i2c, &config) != ESP_OK) return false;
  return i2c_driver_install(g_i2c, I2C_MODE_MASTER, 0, 0, 0) == ESP_OK;
}

bool i2c_write(uint8_t address, const uint8_t* data, size_t size) {
  return i2c_master_write_to_device(g_i2c, address, data, size, pdMS_TO_TICKS(50)) == ESP_OK;
}

bool i2c_read(uint8_t address, uint8_t reg, uint8_t* out, size_t size) {
  return i2c_master_write_read_device(g_i2c, address, &reg, 1, out, size, pdMS_TO_TICKS(50)) == ESP_OK;
}

// **The expander, with the configuration register of the chip itself**: on a PCA9535 a `1` means input, so `0xC400`
// are the three inputs of the board and all the rest outputs —the same ones the kernel writes— (docs/50).
bool expander_up() {
  const uint8_t config[3] = {0x06, 0x00, 0xC4};
  return i2c_write(kExpander, config, sizeof(config));
}

bool expander_write(int pin, bool high) {
  uint8_t port = 0;
  const uint8_t reg = (pin < 8) ? 0x02 : 0x03;
  if (!i2c_read(kExpander, reg, &port, 1)) return false;
  const uint8_t bit = static_cast<uint8_t>(1u << (pin % 8));
  port = high ? static_cast<uint8_t>(port | bit) : static_cast<uint8_t>(port & ~bit);
  const uint8_t out[2] = {reg, port};
  return i2c_write(kExpander, out, sizeof(out));
}

bool expander_read_io1(uint8_t& value) { return i2c_read(kExpander, 0x01, &value, 1); }

bool tps_write(uint8_t reg, const uint8_t* data, size_t size) {
  uint8_t buffer[4] = {reg, 0, 0, 0};
  if (size > 3) return false;
  memcpy(buffer + 1, data, size);
  return i2c_write(kTps, buffer, size + 1);
}

// **The power-up sequence of the panel**, copied from the kernel, which is the one this board has tried: `MODE` high (without it the
// ink does not move at all), `OE`, the waking and the `POWER_UP` of the supply, the VCOM and, finally, the TPS saying that everything is there
// (docs/50, docs/95).
bool panel_power_on() {
  if (!expander_write(9, true)) return false;    // IO1_1: GMOD
  if (!expander_write(8, true)) return false;    // IO1_0: OE
  if (!expander_write(13, true)) return false;   // IO1_5: TPS wake
  if (!expander_write(11, true)) return false;   // IO1_3: TPS power up
  if (!expander_write(12, true)) return false;   // IO1_4: VCOM control
  gpio_set_level(static_cast<gpio_num_t>(kStv), 1);
  vTaskDelay(pdMS_TO_TICKS(2));
  // The `POWER_GOOD` of the supply chip is the first thing that has to say yes, and it is waited for with a cap (docs/50).
  for (int i = 0; i < 200; ++i) {
    uint8_t io = 0;
    if (expander_read_io1(io) && (io & 0x40) != 0) break;
    vTaskDelay(pdMS_TO_TICKS(2));
  }
  const uint8_t enable = 0x3F;
  if (!tps_write(kTpsEnable, &enable, 1)) return false;
  const uint16_t vcom = static_cast<uint16_t>(kVcomMillivolts / 10);
  const uint8_t high = static_cast<uint8_t>((vcom >> 8) & 0x01);
  const uint8_t low = static_cast<uint8_t>(vcom & 0xFF);
  (void)tps_write(kTpsVcomHigh, &high, 1);
  (void)tps_write(kTpsVcomLow, &low, 1);
  for (int i = 0; i < 250; ++i) {
    uint8_t status = 0;
    if (i2c_read(kTps, kTpsPowerGood, &status, 1) && (status & 0xFA) == 0xFA) {
      ESP_LOGI(kTag, "the supply is up (0x%02x), VCOM %u mV", status, static_cast<unsigned>(kVcomMillivolts));
      return true;
    }
    vTaskDelay(pdMS_TO_TICKS(2));
  }
  ESP_LOGE(kTag, "the supply never said the power was good");
  return false;
}

esp_lcd_i80_bus_handle_t g_bus = nullptr;
esp_lcd_panel_io_handle_t g_io = nullptr;

bool bus_up() {
  esp_lcd_i80_bus_config_t config = {};
  config.dc_gpio_num = kDummyDc;
  config.wr_gpio_num = kCkh;
  config.clk_src = LCD_CLK_SRC_PLL160M;
  config.bus_width = 8;
  config.max_transfer_bytes = 1024;
  for (size_t i = 0; i < 8; ++i) config.data_gpio_nums[i] = kData[i];
  if (esp_lcd_new_i80_bus(&config, &g_bus) != ESP_OK) return false;

  esp_lcd_panel_io_i80_config_t io = {};
  io.cs_gpio_num = kSth;                         // el STH del panell: polsat un cop per fila
  io.pclk_hz = kBusHz;
  io.trans_queue_depth = 2;
  io.lcd_cmd_bits = 0;                           // this panel has no command byte at all
  io.lcd_param_bits = 8;
  io.dc_levels.dc_idle_level = 1;
  io.dc_levels.dc_cmd_level = 1;
  io.dc_levels.dc_data_level = 1;
  io.dc_levels.dc_dummy_level = 1;
  return esp_lcd_new_panel_io_i80(g_bus, &io, &g_io) == ESP_OK;
}

void row_control(bool start) {
  const gpio_num_t ckv = static_cast<gpio_num_t>(kCkv);
  const gpio_num_t stv = static_cast<gpio_num_t>(kStv);
  const gpio_num_t le = static_cast<gpio_num_t>(kLe);
  if (start) {
    gpio_set_level(ckv, 1);
    esp_rom_delay_us(7);
    gpio_set_level(stv, 0);
    esp_rom_delay_us(10);
    gpio_set_level(ckv, 0);
    gpio_set_level(ckv, 1);
    esp_rom_delay_us(8);
    gpio_set_level(stv, 1);
    esp_rom_delay_us(10);
    gpio_set_level(ckv, 0);
    for (int i = 0; i < 3; ++i) {
      gpio_set_level(ckv, 1);
      esp_rom_delay_us(18);
      gpio_set_level(ckv, 0);
    }
    gpio_set_level(ckv, 1);
    return;
  }
  gpio_set_level(ckv, 0);
  gpio_set_level(le, 1);
  gpio_set_level(le, 0);
  // **And the gate, which is what lets the charge into the ink** (0.190.128): closing the row is not enough —the source driver
  // holds the codes, but the charge only reaches the ink while the gate of that line is open—, so after the latch the
  // vertical clock is opened again for the time this screen needs to give a step. The number is the one of our driver:
  // nine hundred nanoseconds per row, and fifteen rows make the thirteen and a half microseconds of the path from white to black.
  gpio_set_level(ckv, 1);
  // **Dos microsegons i no un** (0.190.130): fifteen of these are the road from white to black in this panel and the road is 13,5 µs, o
  // so a microsecond per frame just reaches it and the edge is left half way. With two, every cycle saturates and what is left at the edge is
  // ink that has really received it (docs/50, docs/95).
  esp_rom_delay_us(2);
  gpio_set_level(ckv, 0);
}

void control_pins_up() {
  gpio_config_t config = {};
  config.mode = GPIO_MODE_OUTPUT;
  config.pull_up_en = GPIO_PULLUP_DISABLE;
  config.pull_down_en = GPIO_PULLDOWN_DISABLE;
  config.intr_type = GPIO_INTR_DISABLE;
  config.pin_bit_mask = (1ULL << kStv) | (1ULL << kCkv) | (1ULL << kLe);
  gpio_config(&config);
  gpio_set_level(static_cast<gpio_num_t>(kLe), 0);
  gpio_set_level(static_cast<gpio_num_t>(kStv), 1);
  gpio_set_level(static_cast<gpio_num_t>(kCkv), 1);
}

// ---- the video engine --------------------------------------------------------------------------------------------------
// **What makes an ink move at a continuous image** (0.190.128): the panel takes two bits per pixel and applies one pulse per
// frame to whatever they say —`0` nothing, `1` towards black, `2` towards white— so a picture sent again and again moves the ink a
// little on every frame instead of waiting for a whole waveform.
//
// **The first version counted the pushes of every pixel and was ten times slower** (0.190.129, the owner's log: `10 frames
// a second with the bar on the glass` against the `85 a second at best` of the cable): a byte per pixel is five hundred and eighteen thousand
// accesses to the PSRAM per frame, so seventy-eight milliseconds working out by hand a count the panel already knows how to do. Now there is no
// state per pixel: every frame says **where every pixel has to go** and that is it, a table of 256 turns it from eight pixels to two bytes,
// and what is paid per frame are sixty-five thousand lookups instead of half a million accesses.
const uint8_t kCodeBlack = 1;
const uint8_t kCodeWhite = 2;
const uint16_t kWidth = 960;
const uint16_t kHeight = 540;
const size_t kWantBytes = static_cast<size_t>(kWidth / 8) * kHeight;

uint8_t* g_want = nullptr;      // what the page should show, one bit a pixel
uint8_t* g_shown = nullptr;     // what we believe the ink has, one bit a pixel
// **Dues taules i no una** (0.190.130): the codes of eight pixels are sixteen bits, and the two directions are two masks —one where
// the pixel has to go towards black and one where it has to go towards white— that are put together with an OR. Dos cops de taula
// per byte of eight pixels, which is what makes the engine not cost more than the cable (docs/50).
uint16_t g_to_black[256];
uint16_t g_to_white[256];

// **The frame, built once and sent again** (0.190.131, the owner: *«Do you want me to cut the 25.6 ms of CPU»*): the codes of the page are
// the same on every frame of a cycle —`want` and `shown` only change when the picture does—, so building them again fifteen
// times is paying fifteen times for the same work. They are built once, saved in the PSRAM and at every frame what the engine does is a
// copy of 240 bytes per row towards the memory of the DMA (which cannot read the PSRAM) and the sending.
const size_t kFrameBytes = static_cast<size_t>(kRowBytes) * kHeight;
uint8_t* g_frame = nullptr;      // the codes of the whole page, built once a cycle
// **The reset, for the pixels that change and for nobody else** (0.190.133, the owner: *«the black bar blinks»*): the first version reset the
// whole screen to white at the top of every cycle, so the image disappeared two frames every cycle —the blinking he saw—.
// The reset is per pixel: a pixel that has to move gets two pushes towards the opposite rail first, and what does not have to change receives nothing.
uint8_t* g_reset = nullptr;      // the two pushes towards the opposite rail, for the pixels that move

bool the_picture_is_up() {
  // **A bit on means black, and that is what the whole engine assumes** (0.190.132): the first version of the pattern had the bar at zero
  // and the page at one —the opposite of the engine's convention—, so with the page already white the engine pushed the bar towards
  // white and nothing was seen. `0` is white and `1` is black, from here on (docs/50).
  g_want = static_cast<uint8_t*>(heap_caps_malloc(kWantBytes, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
  g_shown = static_cast<uint8_t*>(heap_caps_malloc(kWantBytes, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
  g_reset = static_cast<uint8_t*>(heap_caps_malloc(kFrameBytes, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
  // **The frame that is sent fifteen times goes to the internal RAM and with the DMA on top** (0.190.133): this probe has no lunokOS in it, so the
  // internal RAM is more than enough for it; on PSRAM the DMA cannot read and every frame paid a hundred and twenty-nine kilobytes of copy (7.5 ms of the 20 it cost).
  g_frame = static_cast<uint8_t*>(heap_caps_malloc(kFrameBytes, MALLOC_CAP_INTERNAL | MALLOC_CAP_DMA));
  if (g_frame == nullptr) {
    ESP_LOGW(kTag, "no room for the frame in internal memory: falling back to the PSRAM");
    g_frame = static_cast<uint8_t*>(heap_caps_malloc(kFrameBytes, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
  }
  if (g_want == nullptr || g_shown == nullptr || g_reset == nullptr || g_frame == nullptr) return false;
  memset(g_want, 0x00, kWantBytes);
  memset(g_shown, 0x00, kWantBytes);
  memset(g_reset, 0x00, kFrameBytes);
  for (int v = 0; v < 256; ++v) {
    uint16_t black = 0;
    uint16_t white = 0;
    for (int bit = 0; bit < 8; ++bit) {
      const bool on = ((v >> (7 - bit)) & 1u) != 0;
      black = static_cast<uint16_t>((black << 2) | (on ? kCodeBlack : 0));
      white = static_cast<uint16_t>((white << 2) | (on ? kCodeWhite : 0));
    }
    g_to_black[v] = black;
    g_to_white[v] = white;
  }
  return true;
}

// **The pattern that moves**: a white page with a black bar that walks. It is what makes the ghosting visible and what says, by eye, whether the
// frames arriben o no (docs/95).
void the_bar_walks(int frame) {
  memset(g_want, 0x00, kWantBytes);   // the page, white
  const int bar = 120;
  const int walk = (frame * 6) % (kWidth + bar);
  const int left = walk - bar;
  for (int y = 0; y < static_cast<int>(kHeight); ++y) {
    for (int x = 0; x < bar; ++x) {
      const int at = left + x;
      if (at < 0 || at >= static_cast<int>(kWidth)) continue;
      const size_t pixel = static_cast<size_t>(y) * kWidth + static_cast<size_t>(at);
      g_want[pixel >> 3] = static_cast<uint8_t>(g_want[pixel >> 3] | (0x80u >> (pixel & 7)));
    }
  }
}

// **A row of codes, and only for the pixels that have to move** (0.190.130, the owner: *«The bar is seen with slightly blurred edges»*).
// The eight pixels of a byte are compared with what the ink is believed to have: a pixel that is already where it has to be gets the
// code that does nothing, and the page's white stops being pushed frame after frame —which is what left the background dirty and the edges
// toves— (docs/50, docs/95).
void build_the_row(uint16_t y, uint8_t* row) {
  const size_t at = static_cast<size_t>(y) * (kWidth / 8);
  const uint8_t* want = g_want + at;
  const uint8_t* shown = g_shown + at;
  uint8_t* out = row;
  for (uint16_t b = 0; b < kWidth / 8; ++b) {
    const uint8_t differs = static_cast<uint8_t>(want[b] ^ shown[b]);
    const uint16_t codes = static_cast<uint16_t>(g_to_black[static_cast<uint8_t>(differs & want[b])] |
                                                 g_to_white[static_cast<uint8_t>(differs & ~want[b])]);
    *out++ = static_cast<uint8_t>((codes >> 8) & 0xFF);
    *out++ = static_cast<uint8_t>(codes & 0xFF);
  }
}

// **The row of the reset**: the pixels that have to change receive, first, two pushes towards the rail they come from —the same as our
// `kFastToBlack = {2, 2, 1, 1, 1, 1}`— and the rest receive nothing. It is what takes the ghost away without erasing the page (docs/50, docs/95).
void build_the_reset_row(uint16_t y, uint8_t* row) {
  const size_t at = static_cast<size_t>(y) * (kWidth / 8);
  const uint8_t* want = g_want + at;
  const uint8_t* shown = g_shown + at;
  uint8_t* out = row;
  for (uint16_t b = 0; b < kWidth / 8; ++b) {
    const uint8_t differs = static_cast<uint8_t>(want[b] ^ shown[b]);
    // The opposite of the destination: what has to go to black is pushed towards white, and the other way round.
    const uint16_t codes = static_cast<uint16_t>(g_to_white[static_cast<uint8_t>(differs & want[b])] |
                                                 g_to_black[static_cast<uint8_t>(differs & ~want[b])]);
    *out++ = static_cast<uint8_t>((codes >> 8) & 0xFF);
    *out++ = static_cast<uint8_t>(codes & 0xFF);
  }
}

void build_the_frame() {
  for (uint16_t y = 0; y < kHeight; ++y) {
    build_the_row(y, g_frame + static_cast<size_t>(y) * kRowBytes);
    build_the_reset_row(y, g_reset + static_cast<size_t>(y) * kRowBytes);
  }
}

// **A frame built, over the bus**: one copy of 240 bytes a row from the PSRAM to the DMA's memory, and the choreography of the signals
// that a real paint does. It is the same path for the drawing and for the cleaning (docs/50).
bool send_the_frame(const uint8_t* frame, bool staged, uint8_t* row) {
  row_control(true);
  for (uint16_t y = 0; y < kHeight; ++y) {
    // **The DMA reads from wherever it is told, and the internal RAM needs no copy** (0.190.133): the frame that goes out fifteen times a cycle
    // lives in internal memory, so the row is passed as it is. The reset, which only comes out twice, lives in the PSRAM and is copied.
    const uint8_t* from = frame + static_cast<size_t>(y) * kRowBytes;
    if (staged) {
      memcpy(row, from, kRowBytes);
      from = row;
    }
    if (esp_lcd_panel_io_tx_color(g_io, -1, from, kRowBytes) != ESP_OK) return false;
    if (y + 1 < kHeight) row_control(false);
  }
  row_control(false);
  return true;
}

// **The frame of measuring**: 540 rows of zeros over the bus, with the same choreography of signals as a real paint. What it
// measures is the cable and the DMA, which is the part our system already pays and the one that says whether 60 images per second fit.
uint32_t send_a_frame(uint8_t* row) {
  const uint32_t started = static_cast<uint32_t>(esp_timer_get_time());
  row_control(true);
  for (uint16_t y = 0; y < kRows; ++y) {
    if (esp_lcd_panel_io_tx_color(g_io, -1, row, kRowBytes) != ESP_OK) return 0;
    if (y + 1 < kRows) row_control(false);
  }
  row_control(false);
  return static_cast<uint32_t>(esp_timer_get_time()) - started;
}

}  // namespace

extern "C" void app_main() {
  // **The monitor hooks on late** (0.190.128): the first version of this returned after a second and a half, and the owner saw a single line —
  // `I (885) main_task: Returned from app_main()`— because everything the probe had said went out before the port was being read. Un banc de
  // probes must not come back: wait, measure, say it, and start again (docs/80, docs/95).
  vTaskDelay(pdMS_TO_TICKS(2000));
  // **The watchdog, stopped**: the loop below never waits and the IDLE task must not run to paint an ink (docs/95).
  (void)esp_task_wdt_deinit();
  ESP_LOGI(kTag, "the glass probe, and lunokOS is not here: this build is its own");
  if (!i2c_up()) {
    ESP_LOGE(kTag, "the I2C did not come up");
    return;
  }
  if (!expander_up()) {
    ESP_LOGE(kTag, "the expander did not answer at 0x%02x", kExpander);
    return;
  }
  ESP_LOGI(kTag, "the expander answers at 0x%02x", kExpander);
  if (!panel_power_on()) return;
  control_pins_up();
  if (!bus_up()) {
    ESP_LOGE(kTag, "the parallel bus did not come up");
    return;
  }
  uint8_t* row = static_cast<uint8_t*>(heap_caps_malloc(kRowBytes, MALLOC_CAP_DMA));
  if (row == nullptr) {
    ESP_LOGE(kTag, "no memory for a row");
    return;
  }
  memset(row, 0, kRowBytes);
  // **Primer el cable, mesurat** (0.190.127): what a frame costs with nothing in it, which is the number that decides whether a
  // moving picture is possible at all.
  (void)send_a_frame(row);
  uint32_t total = 0;
  for (int i = 0; i < 10; ++i) total += send_a_frame(row);
  const uint32_t mean_us = total / 10;
  ESP_LOGI(kTag, "a frame of %u rows is %u us over the wire at %u MHz: %u a second at best",
           static_cast<unsigned>(kRows), static_cast<unsigned>(mean_us), static_cast<unsigned>(kBusHz / 1000000),
           static_cast<unsigned>(mean_us == 0 ? 0 : 1000000u / mean_us));

  if (!the_picture_is_up()) {
    ESP_LOGE(kTag, "no memory for the picture (the PSRAM is not there?)");
    return;
  }
  // **And the engine, which never comes back**: every frame the bar moves, the panel gets the codes of where every pixel has to go, and the
  // loop yields the processor so that the watchdog of this board does not eat the task (docs/95).
  ESP_LOGI(kTag, "the engine is on: a black bar walking on a white page, two pushes of reset a cycle");
  uint32_t frames = 0;
  uint32_t pictures = 0;
  uint32_t started = static_cast<uint32_t>(esp_timer_get_time());
  // **A cycle = two frames of cleaning and fifteen of pushing** (0.190.131): the fifteen are what the ink needs to cross, and the two of white
  // are what takes away the ghost the cycle before left —the same reset as the `du` of this project— (docs/50, docs/95).
  const uint32_t kCycle = 17;
  for (;;) {
    if ((frames % kCycle) == 0) {
      // **What the ink has is the drawing of before, and the new one is compared with that** (0.190.133): the reset and the drive of a cycle are both
      // built from the same difference, so the pixels that move are the ones that really change and the page does not blink.
      memcpy(g_shown, g_want, kWantBytes);
      the_bar_walks(static_cast<int>(pictures));
      ++pictures;
      build_the_frame();
      // The two frames of reset, for the pixels that have to move.
      (void)send_the_frame(g_reset, true, row);
      (void)send_the_frame(g_reset, true, row);
    }
    (void)send_the_frame(g_frame, false, row);
    ++frames;
    const uint32_t now = static_cast<uint32_t>(esp_timer_get_time());
    if ((now - started) >= 1000000u) {
      ESP_LOGI(kTag, "%u frames a second with the bar on the glass, %u pictures so far",
               static_cast<unsigned>((frames * 1000000u) / (now - started)), static_cast<unsigned>(pictures));
      frames = 0;
      started = now;
    }
    // **With no wait, and with the watchdog stopped on purpose** (0.190.129): `vTaskDelay(1)` is a tick of this system, so **ten
    // milliseconds**, and with the frame of the cable at twelve the loop would fall to forty-five images per second for a wait nobody
    // wants. A test bench that wants the maximum of the board stops the task watchdog and does not wait: it is what is done on the other side
    // of the video of an ink (docs/95).
  }
}
