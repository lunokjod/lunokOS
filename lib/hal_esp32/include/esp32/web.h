// **El servei web d'aquest xip** (1.1.0): `esp_https_server` amb un certificat que la placa es fa ella mateixa, i el mateix
// porter que l'emulador, perquè el nucli no hagi de saber on corre (docs/47, docs/50).
#ifndef LUNOK_ESP32_WEB_H
#define LUNOK_ESP32_WEB_H

#include "hal/hal.h"

namespace hal {

// nullptr quan aquest build no porta el servidor (`LUNOK_WEB`, que només és a la banda de la càmera).
IWebServer* esp32_web();

// **I l'anunci** (1.1.0): el component mDNS d'Espressif, amb la mateixa condició (docs/47, docs/50).
IMdns* esp32_mdns();

// **La cablada del sensor, que és de la placa i no del xip** (docs/50): els setze pins del DVP, el rellotge i el port del SCCB,
// tal com els dona el fabricant. Una placa que no en té no crida res d'això.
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
  // **El flaix**, que en aquesta placa és el LED d'estat: negatiu vol dir que la placa no en té cap (docs/50).
  int8_t pin_flash;
  uint32_t xclk_hz;
};

// El sensor d'una placa concreta, o nullptr si aquest build no el porta.
ICamera* esp32_camera_with(const CameraWiring& wiring);

}  // namespace hal

#endif  // LUNOK_ESP32_WEB_H
