// **The image sensor of this board** (1.1.0): the OV3660 of the TimerCamera-F on the official driver (`esp32-camera`,
// the component of the registry), with the wiring of the DVP that the manufacturer gives (docs/47, docs/50).
//
// What this file adds on top of the driver is what the system needs and the driver does not give: **a single frame handed over at a time**
// (the `esp_camera_fb_get` that is not given back blocks the sensor), the `sleep` that leaves it shut when nobody wants it —the cell of the
// board is 270 mAh— and the controls by the name they have on the sheet, which is the single list that `/control/` and
// `camera.set` (docs/47, docs/75).
#if defined(__has_include)
#if __has_include(<esp_camera.h>)
#include <driver/gpio.h>
#include <driver/i2c.h>
#include <driver/ledc.h>
#include <esp_heap_caps.h>
#include <esp_camera.h>

#include "esp32/web.h"
#include "hal/log.h"

namespace hal {
namespace {

// **Asking the sensor bus who is there** (1.1.5, docs/47): when `esp_camera_init` fails, what has happened may be that there is nobody
// there (supply, cable, clock), that there is a sensor the driver does not know, or that the sensor is fine and what
// fails is a reservation of memory. The driver does not tell them apart; this does. It turns on the clock of the sensor and the reset line as
// the driver does —same pieces, LEDC timer 0 and channel 0—, opens the SCCB on the same port and walks every address.
bool read_a_register(uint8_t address, uint8_t reg, uint8_t* out) {
  i2c_cmd_handle_t cmd = i2c_cmd_link_create();
  i2c_master_start(cmd);
  i2c_master_write_byte(cmd, static_cast<uint8_t>((address << 1) | I2C_MASTER_WRITE), true);
  i2c_master_write_byte(cmd, reg, true);
  i2c_master_start(cmd);
  i2c_master_write_byte(cmd, static_cast<uint8_t>((address << 1) | I2C_MASTER_READ), true);
  i2c_master_read_byte(cmd, out, I2C_MASTER_NACK);
  i2c_master_stop(cmd);
  const bool ok = i2c_master_cmd_begin(I2C_NUM_1, cmd, pdMS_TO_TICKS(20)) == ESP_OK;
  i2c_cmd_link_delete(cmd);
  return ok;
}

void look_at_the_bus(const CameraWiring& wiring, char* out, size_t cap) {
  if (out == nullptr || cap == 0) return;
  out[0] = '\0';
  ledc_timer_config_t timer = {};
  timer.speed_mode = LEDC_LOW_SPEED_MODE;
  timer.duty_resolution = LEDC_TIMER_1_BIT;
  timer.timer_num = LEDC_TIMER_0;
  timer.freq_hz = wiring.xclk_hz;
  (void)ledc_timer_config(&timer);
  ledc_channel_config_t channel = {};
  channel.speed_mode = LEDC_LOW_SPEED_MODE;
  channel.channel = LEDC_CHANNEL_0;
  channel.timer_sel = LEDC_TIMER_0;
  channel.intr_type = LEDC_INTR_DISABLE;
  channel.gpio_num = wiring.pin_xclk;
  channel.duty = 1;
  (void)ledc_channel_config(&channel);
  // A sensor in reset keeps quiet: the line has to be put high before asking.
  if (wiring.pin_reset >= 0) {
    gpio_config_t reset = {};
    reset.pin_bit_mask = 1ULL << wiring.pin_reset;
    reset.mode = GPIO_MODE_OUTPUT;
    (void)gpio_config(&reset);
    (void)gpio_set_level(static_cast<gpio_num_t>(wiring.pin_reset), 1);
  }
  // Port 1 is the one of the SCCB in this build: if the driver has left it open, it is closed and opened again by our hand.
  (void)i2c_driver_delete(I2C_NUM_1);
  i2c_config_t bus = {};
  bus.mode = I2C_MODE_MASTER;
  bus.sda_io_num = wiring.pin_sccb_sda;
  bus.scl_io_num = wiring.pin_sccb_scl;
  bus.sda_pullup_en = GPIO_PULLUP_ENABLE;
  bus.scl_pullup_en = GPIO_PULLUP_ENABLE;
  bus.master.clk_speed = 100000;
  if (i2c_param_config(I2C_NUM_1, &bus) != ESP_OK ||
      i2c_driver_install(I2C_NUM_1, I2C_MODE_MASTER, 0, 0, 0) != ESP_OK) {
    snprintf(out, cap, "sccb: the bus could not be opened");
    return;
  }
  size_t at = 0;
  for (uint8_t address = 0x08; address < 0x78; ++address) {
    i2c_cmd_handle_t cmd = i2c_cmd_link_create();
    i2c_master_start(cmd);
    i2c_master_write_byte(cmd, static_cast<uint8_t>((address << 1) | I2C_MASTER_WRITE), true);
    i2c_master_stop(cmd);
    const bool there = i2c_master_cmd_begin(I2C_NUM_1, cmd, pdMS_TO_TICKS(20)) == ESP_OK;
    i2c_cmd_link_delete(cmd);
    if (!there) continue;
    // Register 0x0A/0x0B is the PID of the sensor in the whole OmniVision family: 0x36 0x60 is an OV3660, 0x26 0x42 an OV2640.
    uint8_t high = 0;
    uint8_t low = 0;
    const bool pid = read_a_register(address, 0x0A, &high) && read_a_register(address, 0x0B, &low);
    if (at + 24 >= cap) break;
    at += static_cast<size_t>(snprintf(out + at, cap - at, "%s0x%02x", (at > 0) ? " " : "", address));
    if (pid) at += static_cast<size_t>(snprintf(out + at, cap - at, " pid %02x%02x", high, low));
  }
  if (at == 0) {
    snprintf(out, cap, "sccb: nobody answers on sda %d / scl %d", wiring.pin_sccb_sda, wiring.pin_sccb_scl);
  }
  (void)i2c_driver_delete(I2C_NUM_1);
}

// **The size of the image, said with the names of the driver and not with a `cast`** (1.1.4): `CameraSize` and `framesize_t` are two
// different lists —the driver's begins at 96x96 and has fourteen values, and ours has six names— and turning one into the other with a `cast`
// gives what is not: `kSvga` (3) fell to `FRAMESIZE_HQVGA` (240x176) and `kUxga` (5) to `FRAMESIZE_QVGA` (320x240), so the
// photo came out at another size than the one `/status/` said. The map is this one and it is read in one go (docs/47).
framesize_t the_sensor_size(CameraSize size) {
  switch (size) {
  case CameraSize::kQQVGA:
    return FRAMESIZE_QQVGA;
  case CameraSize::kQVGA:
    return FRAMESIZE_QVGA;
  case CameraSize::kVGA:
    return FRAMESIZE_VGA;
  case CameraSize::kSVGA:
    return FRAMESIZE_SVGA;
  case CameraSize::kXGA:
    return FRAMESIZE_XGA;
  case CameraSize::kUXGA:
    return FRAMESIZE_UXGA;
  }
  return FRAMESIZE_SVGA;
}

// **The wiring, inside the function and not in a global**: two boards with a camera in the same build would be this object twice, and
// what decides which one is the one built is whoever calls (docs/50).
camera_config_t the_config(const CameraWiring& wiring, const CameraSetup& setup) {
  camera_config_t config = {};
  config.pin_pwdn = wiring.pin_pwdn;
  config.pin_reset = wiring.pin_reset;
  config.pin_xclk = wiring.pin_xclk;
  config.pin_sccb_sda = wiring.pin_sccb_sda;
  config.pin_sccb_scl = wiring.pin_sccb_scl;
  config.pin_d7 = wiring.pin_d7;
  config.pin_d6 = wiring.pin_d6;
  config.pin_d5 = wiring.pin_d5;
  config.pin_d4 = wiring.pin_d4;
  config.pin_d3 = wiring.pin_d3;
  config.pin_d2 = wiring.pin_d2;
  config.pin_d1 = wiring.pin_d1;
  config.pin_d0 = wiring.pin_d0;
  config.pin_vsync = wiring.pin_vsync;
  config.pin_href = wiring.pin_href;
  config.pin_pclk = wiring.pin_pclk;
  config.xclk_freq_hz = (wiring.xclk_hz != 0) ? wiring.xclk_hz : 20000000;
  config.ledc_timer = LEDC_TIMER_0;
  config.ledc_channel = LEDC_CHANNEL_0;
  config.pixel_format = PIXFORMAT_JPEG;
  config.frame_size = the_sensor_size(setup.size);
  config.jpeg_quality = setup.quality;
  config.fb_count = (setup.buffers == 0) ? 1 : setup.buffers;
  config.fb_location = CAMERA_FB_IN_PSRAM;
  config.grab_mode = setup.latest ? CAMERA_GRAB_LATEST : CAMERA_GRAB_WHEN_EMPTY;
  return config;
}

class TheCamera : public ICamera {
 public:
  explicit TheCamera(const CameraWiring& wiring) : wiring_(wiring) {}

  const char* camera_why() const override { return why_; }

  bool camera_present() const override { return true; }

  const char* camera_sensor() override {
    if (!open_) return "";
    sensor_t* sensor = esp_camera_sensor_get();
    if (sensor == nullptr) return "";
    return "OV3660";
  }

  bool camera_begin(const CameraSetup& setup) override {
    if (open_) return true;
    const camera_config_t config = the_config(wiring_, setup);
    // **What there is in memory before opening it** (1.1.4, docs/47): the driver puts the frames in the PSRAM and, if the PSRAM is not
    // there or has no room, what fails is a reservation and not the sensor. Without this line the message does not tell the two apart.
    logf(pal::kLogInfo, "CAM", "opening the sensor at %ux%u: %u kB of PSRAM free of %u, %u kB of RAM", camera_size_width(setup.size),
         camera_size_height(setup.size), static_cast<unsigned>(heap_caps_get_free_size(MALLOC_CAP_SPIRAM) / 1024),
         static_cast<unsigned>(heap_caps_get_total_size(MALLOC_CAP_SPIRAM) / 1024),
         static_cast<unsigned>(heap_caps_get_free_size(MALLOC_CAP_INTERNAL) / 1024));
    const esp_err_t opened = esp_camera_init(&config);
    if (opened != ESP_OK) {
      // **And the number of the driver, which is the one that says what has happened** (docs/47): `0x105` is that nobody has answered the SCCB
      // (pins, supply or clock of the sensor), `0x106` that there is a bus but no sensor the driver knows, `0x101` that there has not
      // been room for the buffers. A plain «it has not opened» is three different faults said the same way.
      char bus[96];
      look_at_the_bus(wiring_, bus, sizeof bus);
      snprintf(why_, sizeof why_, "0x%x %s, %s, %u kB of RAM free (%u kB together), %u kB of PSRAM free",
               static_cast<unsigned>(opened), esp_err_to_name(opened), bus,
               static_cast<unsigned>(heap_caps_get_free_size(MALLOC_CAP_INTERNAL) / 1024),
               static_cast<unsigned>(heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL) / 1024),
               static_cast<unsigned>(heap_caps_get_free_size(MALLOC_CAP_SPIRAM) / 1024));
      logf(pal::kLogWarn, "CAM", "the sensor did not open: %s", why_);
      return false;
    }
    open_ = true;
    why_[0] = '\0';
    settings_ = setup;
    logf(pal::kLogInfo, "CAM", "the sensor is open at %ux%u, quality %u", camera_size_width(setup.size),
         camera_size_height(setup.size), static_cast<unsigned>(setup.quality));
    return true;
  }

  bool camera_ready() const override { return open_; }

  bool camera_frame(CameraFrame& out, uint32_t timeout_ms) override {
    (void)timeout_ms;
    if (!open_ || held_) return false;
    camera_fb_t* picture = esp_camera_fb_get();
    if (picture == nullptr) return false;
    picture_ = picture;
    held_ = true;
    out.data = picture->buf;
    out.len = picture->len;
    out.width = static_cast<uint16_t>(picture->width);
    out.height = static_cast<uint16_t>(picture->height);
    return true;
  }

  void camera_release() override {
    if (!held_ || picture_ == nullptr) return;
    esp_camera_fb_return(picture_);
    picture_ = nullptr;
    held_ = false;
  }

  bool camera_set(CameraKnob knob, int32_t value) override {
    sensor_t* sensor = esp_camera_sensor_get();
    if (sensor == nullptr) return false;
    int result = -1;
    switch (knob) {
      case CameraKnob::kQuality:
        settings_.quality = static_cast<uint8_t>(value);
        result = sensor->set_quality(sensor, static_cast<int>(value));
        break;
      case CameraKnob::kBrightness: result = sensor->set_brightness(sensor, static_cast<int>(value)); break;
      case CameraKnob::kContrast: result = sensor->set_contrast(sensor, static_cast<int>(value)); break;
      case CameraKnob::kSaturation: result = sensor->set_saturation(sensor, static_cast<int>(value)); break;
      case CameraKnob::kSharpness: result = sensor->set_sharpness(sensor, static_cast<int>(value)); break;
      case CameraKnob::kDenoise: result = sensor->set_denoise(sensor, static_cast<int>(value)); break;
      case CameraKnob::kSpecialEffect: result = sensor->set_special_effect(sensor, static_cast<int>(value)); break;
      case CameraKnob::kWbMode: result = sensor->set_wb_mode(sensor, static_cast<int>(value)); break;
      case CameraKnob::kAwb: result = sensor->set_whitebal(sensor, static_cast<int>(value)); break;
      case CameraKnob::kAwbGain: result = sensor->set_awb_gain(sensor, static_cast<int>(value)); break;
      case CameraKnob::kAec: result = sensor->set_exposure_ctrl(sensor, static_cast<int>(value)); break;
      case CameraKnob::kAec2: result = sensor->set_aec2(sensor, static_cast<int>(value)); break;
      case CameraKnob::kAeLevel: result = sensor->set_ae_level(sensor, static_cast<int>(value)); break;
      case CameraKnob::kAecValue: result = sensor->set_aec_value(sensor, static_cast<int>(value)); break;
      case CameraKnob::kAgc: result = sensor->set_gain_ctrl(sensor, static_cast<int>(value)); break;
      case CameraKnob::kAgcGain: result = sensor->set_agc_gain(sensor, static_cast<int>(value)); break;
      case CameraKnob::kGainCeiling: result = sensor->set_gainceiling(sensor, static_cast<gainceiling_t>(value)); break;
      case CameraKnob::kBpc: result = sensor->set_bpc(sensor, static_cast<int>(value)); break;
      case CameraKnob::kWpc: result = sensor->set_wpc(sensor, static_cast<int>(value)); break;
      case CameraKnob::kRawGma: result = sensor->set_raw_gma(sensor, static_cast<int>(value)); break;
      case CameraKnob::kLenc: result = sensor->set_lenc(sensor, static_cast<int>(value)); break;
      case CameraKnob::kHmirror: result = sensor->set_hmirror(sensor, static_cast<int>(value)); break;
      case CameraKnob::kVflip: result = sensor->set_vflip(sensor, static_cast<int>(value)); break;
      case CameraKnob::kDcw: result = sensor->set_dcw(sensor, static_cast<int>(value)); break;
      case CameraKnob::kColorbar: result = sensor->set_colorbar(sensor, static_cast<int>(value)); break;
    }
    return result == 0;
  }

  bool camera_get(CameraKnob knob, int32_t& value) override {
    sensor_t* sensor = esp_camera_sensor_get();
    if (sensor == nullptr) return false;
    switch (knob) {
      case CameraKnob::kQuality: value = settings_.quality; return true;
      case CameraKnob::kBrightness: value = sensor->status.brightness; return true;
      case CameraKnob::kContrast: value = sensor->status.contrast; return true;
      case CameraKnob::kSaturation: value = sensor->status.saturation; return true;
      case CameraKnob::kSharpness: value = sensor->status.sharpness; return true;
      case CameraKnob::kDenoise: value = sensor->status.denoise; return true;
      case CameraKnob::kSpecialEffect: value = sensor->status.special_effect; return true;
      case CameraKnob::kWbMode: value = sensor->status.wb_mode; return true;
      case CameraKnob::kAwb: value = sensor->status.awb; return true;
      case CameraKnob::kAwbGain: value = sensor->status.awb_gain; return true;
      case CameraKnob::kAec: value = sensor->status.aec; return true;
      case CameraKnob::kAec2: value = sensor->status.aec2; return true;
      case CameraKnob::kAeLevel: value = sensor->status.ae_level; return true;
      case CameraKnob::kAecValue: value = sensor->status.aec_value; return true;
      case CameraKnob::kAgc: value = sensor->status.agc; return true;
      case CameraKnob::kAgcGain: value = sensor->status.agc_gain; return true;
      case CameraKnob::kGainCeiling: value = static_cast<int32_t>(sensor->status.gainceiling); return true;
      case CameraKnob::kBpc: value = sensor->status.bpc; return true;
      case CameraKnob::kWpc: value = sensor->status.wpc; return true;
      case CameraKnob::kRawGma: value = sensor->status.raw_gma; return true;
      case CameraKnob::kLenc: value = sensor->status.lenc; return true;
      case CameraKnob::kHmirror: value = sensor->status.hmirror; return true;
      case CameraKnob::kVflip: value = sensor->status.vflip; return true;
      case CameraKnob::kDcw: value = sensor->status.dcw; return true;
      case CameraKnob::kColorbar: value = sensor->status.colorbar; return true;
    }
    return false;
  }

  bool camera_reset() override {
    for (uint32_t i = 0; i < camera_knob_count(); ++i) {
      const CameraKnob knob = static_cast<CameraKnob>(i);
      int32_t low = 0;
      int32_t high = 0;
      camera_knob_range(knob, low, high);
      (void)camera_set(knob, low);
    }
    return true;
  }

  // **The light** (docs/47): on the TimerCamera-F the LED of the board is the flash of the sensor, and what this door does is turn it on
  // while the photo is taken —the pin is GPIO2 and the driver does not touch it— (docs/50).
  bool camera_flash(bool on) override {
    if (wiring_.pin_flash < 0) return false;
    // **The pin has to be made an output before it can be turned on** (1.1.0): `gpio_set_level` over a pin that is still an
    // input does nothing and says nothing, and the flash did not turn on with any error anywhere. It is configured once and that is it (docs/47).
    if (!flash_ready_) {
      gpio_config_t config = {};
      config.pin_bit_mask = 1ULL << static_cast<uint32_t>(wiring_.pin_flash);
      config.mode = GPIO_MODE_OUTPUT;
      config.pull_up_en = GPIO_PULLUP_DISABLE;
      config.pull_down_en = GPIO_PULLDOWN_DISABLE;
      config.intr_type = GPIO_INTR_DISABLE;
      if (gpio_config(&config) != ESP_OK) return false;
      flash_ready_ = true;
    }
    return gpio_set_level(static_cast<gpio_num_t>(wiring_.pin_flash), on ? 1 : 0) == ESP_OK;
  }

  void camera_sleep() override {
    if (!open_) return;
    if (held_) camera_release();
    esp_camera_deinit();
    open_ = false;
    logf(pal::kLogInfo, "CAM", "the sensor is asleep");
  }

 private:
  CameraWiring wiring_;
  char why_[192] = {0};
  CameraSetup settings_;
  camera_fb_t* picture_ = nullptr;
  bool open_ = false;
  bool held_ = false;
  bool flash_ready_ = false;
};

}  // namespace

ICamera* esp32_camera_with(const CameraWiring& wiring) {
  static ICamera* made = nullptr;
  if (made == nullptr) made = new TheCamera(wiring);
  return made;
}

}  // namespace hal

#else  // no camera driver in this build
#include "esp32/web.h"
namespace hal {
ICamera* esp32_camera_with(const CameraWiring&) { return nullptr; }
}  // namespace hal
#endif
#endif
