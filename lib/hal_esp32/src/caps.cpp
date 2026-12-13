// The capabilities that belong to the ESP32 and not to a board.
#include "esp32/caps.h"

// **And the board says whether it does sleep** (0.200.75, the owner: *«the m5-atom models (all of them) have neither sleep nor light nor deep enabled … The
// system and the settings of cfg have to agree with the lack of sleep of the esp32»*): the two depths are the chip's and not the board's,
// but a board that has decided not to sleep cannot announce them —`sys.caps()`, the idle policy, the `sleep` of the prompt and the switch
// of the settings all read this table— (docs/50, docs/60).
#include "board/identity.h"
#include "esp32/board_name.h"

namespace hal {

Caps esp32_caps() {
  // **The real name** (1.1.0): the one of the Bluetooth keyboard, without Bluetooth. All the bands of the chip go through here when the
  // platform starts, so it is the only place where it has to be installed (docs/47).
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
