// **The web service of this chip** (1.1.0): `esp_https_server` with a certificate the board makes for itself, and the same
// gatekeeper as the emulator, so the kernel does not have to know where it runs (docs/47, docs/50).
#ifndef LUNOK_ESP32_WEB_H
#define LUNOK_ESP32_WEB_H

#include "hal/hal.h"

namespace hal {

// nullptr when this build does not carry the server (`LUNOK_WEB`, which is only in the camera board).
IWebServer* esp32_web();

// **And the advertisement** (1.1.0): Espressif's mDNS component, with the same condition (docs/47, docs/50).
IMdns* esp32_mdns();

// **The sensor's wiring, which is the board's and not the chip's** (docs/50): the DVP's sixteen pins, the clock and the SCCB port,
// as the maker gives them. A board that does not have one calls none of this.
struct CameraWiring {
  int8_t pin_pwdn;
  int8_t pin_reset;
  int8_t pin_xclk;
  int8_t pin_sccb_sda;
  int8_t pin_sccb_scl;
  int8_t pin_d7;
  int8_t pin_d6;
  int8_t pin_d5;
  int8_t pin_d4;
  int8_t pin_d3;
  int8_t pin_d2;
  int8_t pin_d1;
  int8_t pin_d0;
  int8_t pin_vsync;
  int8_t pin_href;
  int8_t pin_pclk;
  // **The flash**, which on this board is the status LED: negative means that the board has none (docs/50).
  int8_t pin_flash;
  uint32_t xclk_hz;
};

// The sensor of a given board, or nullptr if this build does not carry it.
ICamera* esp32_camera_with(const CameraWiring& wiring);

}  // namespace hal

#endif  // LUNOK_ESP32_WEB_H
