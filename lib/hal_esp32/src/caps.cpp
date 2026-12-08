// The capabilities that belong to the ESP32 and not to a board.
#include "esp32/caps.h"

// **I la placa diu si en fa, del son** (0.200.75, l'amo: *«els models m5-atom (tots) no tenen sleep ni light ni deep habilitat … El
// sistema i els settings de cfg han d'anar acord amb la falta de sleep del esp32»*): les dues fondàries són del xip i no de la placa,
// però una placa que ha decidit no dormir no les pot anunciar —`sys.caps()`, la política d'oci, el `sleep` del prompt i el commutador
// dels ajustos llegeixen tots aquesta taula— (docs/50, docs/60).
#include "board/identity.h"
#include "esp32/board_name.h"

namespace hal {

Caps esp32_caps() {
  // **El nom de debò** (1.1.0): el del teclat de Bluetooth, sense Bluetooth. Totes les bandes del xip passen per aquí en arrencar
  // la plataforma, o sigui que és l'únic lloc on cal instal·lar-lo (docs/47).
  set_board_name(&the_board_name);
  Caps caps;
  // The console is the UART of the chip, and the PAL is what writes to it.
  caps.add(kCapConsole);
  // The epoch is the SoC's —the RTC domain of this chip, which is a timer and a piece
  // of memory and **not** a clock with a battery behind it— and it survives a deep
  // sleep; the RTC timer is what brings the board back (docs/60). A clock that survives
  // the cable being pulled is a chip of the board (the Paper's BM8563) and its
  // capability is the board's to add, not this one's.
  caps.add(kCapRtc);
  caps.add(kCapRtcWake);
  // The two depths of sleep are the chip's, and a board that does not sleep does not have them (docs/50, docs/60).
  if (board::sleeps()) {
    caps.add(kCapSleepLight);
    caps.add(kCapSleepDeep);
  }
  // The `nvs` partition of this chip's table holds the small things that survive a
  // reboot (docs/70).
  caps.add(kCapNvs);
  // The radio is in the chip: whether an access point answers is another question and
  // it is `net.connect`'s to answer. Provisioning is the Espressif component, and a
  // page is esp_http_client with the certificate bundle of this build (docs/50).
  caps.add(kCapWifi);
  caps.add(kCapProvisioning);
  caps.add(kCapHttp);
  return caps;
}

}  // namespace hal
