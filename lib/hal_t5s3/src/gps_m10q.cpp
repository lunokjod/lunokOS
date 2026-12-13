// **The sky receiver of this board, through its cable** (0.192.63): the why and the pins are in the header; here there is **the
// cable** —the UART, the rail and the probing of the two bauds— and nothing else. The NMEA sentences and what they mean are in `hal::nmea`
// (`lib/hal/src/nmea.cpp`), which does not know what a UART is and is tried on the PC with real sentences (0.192.90, docs/50, docs/85).
#include "t5s3/gps_m10q.h"

#include <driver/gpio.h>
#include <driver/uart.h>
#include <esp_timer.h>
#include <stdlib.h>
#include <string.h>

#include <new>

#include "hal/log.h"
#include "pal/pal.h"

namespace hal {
namespace {

// **The UART this driver uses**: 1 and not 0, because 43 and 44 are the legs of UART0 and this board does not use
// it for anything (the console is the native USB: `CONFIG_ESP_CONSOLE_USB_SERIAL_JTAG`). Any UART can be brought to any
// leg with the matrix of the chip, so 1 with the legs of 0 is the path that touches nothing of what the system already has (docs/50).
const uart_port_t kPort = UART_NUM_1;
// The receive buffer: an M10Q at 38 400 bauds gives some ten characters every millisecond and the five sentences of a cycle are some four hundred
// characters, so two kilobytes are a whole second of margin for a turn that gets stuck (docs/50).
const int kRxBuffer = 2048;
// **The two rates of the board** (docs/pinmap.md): the u-blox at 38 400 and the Quectel at 9 600. The first one that talks is the one that is there.
const uint32_t kBaudM10Q = 38400;
const uint32_t kBaudL76K = 9600;
// **When a sentence is waited for before changing rate**: one thousand two hundred milliseconds are some twelve NMEA sentences at the slow rate, so
// a module that is there has spoken more than enough (docs/50).
const uint32_t kProbeMs = 1200;

uint32_t now_ms() { return static_cast<uint32_t>(esp_timer_get_time() / 1000); }

// **The bauds of the board and the margin to say no** (docs/pinmap.md of the board, docs/50): the manufacturer's own example
// (`examples/GPS/main/main.ino`) opens the L76K's 9 600 first and only then the u-blox 38 400, and what counts to say «this
// rate is the good one» is **a sentence with a good checksum**, not any byte: at a wrong rate the UART also gives bytes —what
// it gives is rubbish—, and before this it was believed that the module was talking and it stayed stuck on the bad rate for ever (0.192.90,
// docs/50).

}  // namespace

GpsM10Q::GpsM10Q(Pca9535* rail) : rail_(rail) {}

GpsM10Q::~GpsM10Q() { close_the_wire(); }

GpsCaps GpsM10Q::caps() const {
  GpsCaps out;
  // **The module is there** because the pinmap of the board says it is; **which of the two** only the cable says, so the name is
  // `unknown` until the probing has heard somebody talk (docs/pinmap.md, docs/50).
  out.present = true;
  out.chip = (baud_ == kBaudL76K) ? "L76K" : ((baud_ == kBaudM10Q) ? "MIA-M10Q" : "unknown");
  out.baud = baud_;
  out.powered = open_;
  return out;
}

bool GpsM10Q::open_the_wire(uint32_t baud) {
  close_the_wire();
  uart_config_t config = {};
  config.baud_rate = static_cast<int>(baud);
  config.data_bits = UART_DATA_8_BITS;
  config.parity = UART_PARITY_DISABLE;
  config.stop_bits = UART_STOP_BITS_1;
  config.flow_ctrl = UART_HW_FLOWCTRL_DISABLE;
  config.source_clk = UART_SCLK_DEFAULT;
  if (uart_driver_install(kPort, kRxBuffer, 0, 0, nullptr, 0) != ESP_OK) {
    error_ = "the UART of the receiver did not come up";
    return false;
  }
  if (uart_param_config(kPort, &config) != ESP_OK) {
    error_ = "the UART did not take 8N1";
    uart_driver_delete(kPort);
    return false;
  }
  // **The legs of the module**, with the comment of the pinmap: the TX of the chip goes to the RX of the receiver and the other way round (docs/pinmap.md).
  if (uart_set_pin(kPort, kGpsTxPin, kGpsRxPin, UART_PIN_NO_CHANGE, UART_PIN_NO_CHANGE) != ESP_OK) {
    error_ = "the pins of the receiver's UART are taken";
    uart_driver_delete(kPort);
    return false;
  }
  baud_ = baud;
  open_ = true;
  return true;
}

void GpsM10Q::close_the_wire() {
  if (!open_) return;
  uart_driver_delete(kPort);
  open_ = false;
  // **A cable that opens at another rate does not inherit half a sentence** (0.192.90): the state of `hal::nmea` goes with the wire
  // it was reading, so what has been read is thrown away whole (docs/50).
  nmea::reset(nmea_);
}

bool GpsM10Q::on() {
  if (open_) return true;
  if (rail_ == nullptr) {
    error_ = "there is no expander, so there is no rail for the receiver";
    return false;
  }
  // **The rail is shared with the LoRa** (docs/pinmap.md: `LORA_EN` turns both on): turning it on is what makes the module live, and
  // turning it off would also silence the radio, so this driver only turns it on (docs/50).
  (void)rail_->write(Expander::kLoraEnable, true);
  const uint32_t started = now_ms();
  // **One module, not two**: the rate of the Quectel is tried —the one the manufacturer opens— and, if in one thousand two hundred milliseconds it has not said
  // a whole sentence, the one of the u-blox. The first one that **talks** is the one burnt into the board (docs/pinmap.md, docs/50).
  const uint32_t rates[2] = {kBaudL76K, kBaudM10Q};
  for (uint32_t baud : rates) {
    if (!open_the_wire(baud)) return false;
    if (hear_a_sentence(kProbeMs)) {
      hal::logf(pal::kLogInfo, "GPS", "the receiver answers at %u bauds (%u baud test, %u ms)",
                static_cast<unsigned>(baud), static_cast<unsigned>(baud), static_cast<unsigned>(now_ms() - started));
      return true;
    }
    close_the_wire();
  }
  error_ = "the receiver says nothing at 9600 or at 38400 bauds (or it says it with the checksum broken)";
  return false;
}

// **Waiting for a real sentence**: the cable is listened to for `ms` and what counts is that `hal::nmea` has understood a sentence —good checksum and
// one of the five—, not that a byte has arrived. At a wrong rate the UART gives bytes of a broken frame, so a byte means
// nothing; a whole sentence does (0.192.90, docs/50).
bool GpsM10Q::hear_a_sentence(uint32_t ms) {
  nmea::reset(nmea_);
  const uint32_t from = now_ms();
  uint8_t chunk[64];
  while (now_ms() - from < ms) {
    const int got = uart_read_bytes(kPort, chunk, sizeof(chunk), 0);
    for (int i = 0; i < got; ++i) {
      (void)nmea::feed(nmea_, static_cast<char>(chunk[i]));
    }
    if (nmea::heard_a_sentence(nmea_)) return true;
  }
  return nmea::heard_a_sentence(nmea_);
}

bool GpsM10Q::off() {
  if (!open_) return false;
  close_the_wire();
  // **The rail stays as it is** and it is said: turning it off would turn the LoRa off, which shares it, and this driver is not the owner of the radio
  // (docs/pinmap.md, docs/50).
  return true;
}

bool GpsM10Q::poll(GpsFix& out) {
  if (!open_) {
    error_ = "the receiver is off";
    return false;
  }
  // **Whatever there is, and that is it** (0.192.63): this plate has no interrupt line of the module, so the read is a poll and the buffer of the
  // UART is what says how much has arrived. No `uart_read_bytes` with a timeout: waiting here would be waiting in the turn of the
  // whole board (docs/30, docs/50). **And what has been read does not stay here**: the sentences are understood by `hal::nmea`, which is what
  // knows what a `$GNRMC` means (0.192.90, docs/50).
  uint8_t chunk[128];
  for (int round = 0; round < 8; ++round) {
    const int got = uart_read_bytes(kPort, chunk, sizeof(chunk), 0);
    if (got <= 0) break;
    for (int i = 0; i < got; ++i) {
      (void)nmea::feed(nmea_, static_cast<char>(chunk[i]));
    }
  }
  out = nmea_.fix;
  return true;
}

const GpsSatellite* GpsM10Q::satellites(uint8_t& count) const {
  count = nmea_.sky_count;
  return (nmea_.sky_count > 0) ? nmea_.sky : nullptr;
}

// **The receiver of this board, once** (0.192.63): the rail is the same object that opens the panel, and if it is not there the receiver
// is not either. **The cable is not opened here**: asking the capabilities must not touch any leg, so the probing and the UART arrive with
// el primer `on()` (docs/50).
GpsM10Q* t5s3_gps(Pca9535* rail) {
  static GpsM10Q* the_one = nullptr;
  static bool tried = false;
  if (!tried) {
    tried = true;
    if (rail == nullptr) {
      logf(pal::kLogWarn, "GPS", "there is no expander, so there is no rail for the receiver");
      return nullptr;
    }
    the_one = new (std::nothrow) GpsM10Q(rail);
  }
  return the_one;
}

}  // namespace hal
