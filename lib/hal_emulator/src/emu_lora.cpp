// **The fake air** (0.192.49): the why is in the header; here there are the spectrum and the packets, which are data of this
// file and of nobody else (docs/85).
#include "emu/lora.h"

#include <stdio.h>
#include <string.h>

#include "emu/model.h"
#include "emu/options.h"
#include "pal/pal.h"

namespace emu {
namespace {

// **An invented node of the air**: where it is, with which spreading factor it talks, how often it gives signal and what it says. The three are in the
// 868 band —the one the module of this board expects— and **each one with a different SF**, which is what makes a monitor have to
// look for them one by one and what gives meaning to the walk of the page (docs/50, docs/85).
struct Node {
  uint32_t hz;
  uint8_t sf;
  uint32_t period_ms;
  uint32_t offset_ms;
  int32_t power_dbm10;
  const char* words;
};

const Node kNodes[] = {
    // The top term, whose power arrives strong: it is what a sweep has to see first. **The periods are
    // short on purpose**: a monitor that tries every SF for two seconds only catches a packet if the node talks more often than the whole
    // turn of the walk, and an emulator that talked every twenty seconds would be a test of twenty minutes (docs/85).
    {868100000, 9, 2000, 1200, -670, "n1 temp 21.4 hum 48"},
    // The middle one, faint and with a low SF: without SF7 it is not heard.
    {868300000, 7, 2500, 5300, -1040, "n2 batt 87% rssi -104"},
    // The bottom one, with SF12, which is the slowest and the one that reaches further.
    {868500000, 12, 3000, 9100, -880, "n3 counter 4172"},
};

const size_t kNodeCount = sizeof(kNodes) / sizeof(kNodes[0]);

// **The garage button**: a carrier at 433.92 that says nothing —no preamble, no header, no CRC—, so a
// monitor has to see it as a bar and **not** as a packet. It is what tells an energy detector apart from a receiver, and what
// makes this page not a listing of pretty numbers (docs/50).
const uint32_t kBeaconHz = 433920000;
const int32_t kBeaconDbm10 = -720;

// **The noise floor**, in tenths of dB, and the one that moves: an empty channel is not a fixed number and a bar that does not tremble is
// a bar that has not been measured (docs/85).
const int32_t kNoiseDbm10 = -1210;
const int32_t kNoiseSwing = 30;

// **The bandwidth of the channel in hertz, for the codes of the chip** (7 is 125 kHz, 8 is 250 and 9 is 500): it is what decides whether
// a carrier falls inside what is listened to (docs/50).
int32_t bandwidth_hz(uint8_t code) {
  switch (code) {
    case 0: return 7800;
    case 1: return 10400;
    case 2: return 15600;
    case 3: return 20800;
    case 4: return 31250;
    case 5: return 41700;
    case 6: return 62500;
    case 8: return 250000;
    case 9: return 500000;
    case 7:
    default: return 125000;
  }
}

// **A number that trembles with no repetition**: a linear generator over the instant, which gives the same at the same time and keeps
// no state —the emulator must not have memory that the board does not have (docs/85).
uint32_t wobble(uint32_t seed_ms, uint32_t hz, uint32_t salt) {
  uint32_t x = seed_ms ^ (hz * 2654435761u) ^ (salt * 40503u);
  x ^= x << 13;
  x ^= x >> 17;
  x ^= x << 5;
  return x;
}

uint32_t now_ms() { return static_cast<uint32_t>(pal::system().millis()); }

}  // namespace

hal::LoraCaps FakeLora::caps() const {
  hal::LoraCaps out;
  out.present = true;
  out.min_hz = 150000000;
  out.max_hz = 960000000;
  out.min_sf = 5;
  out.max_sf = 12;
  out.chip = "SX1262 (emulated air)";
  return out;
}

bool FakeLora::begin() {
  if (emu::options().delays) pal::delay_us(1500);
  return true;
}

bool FakeLora::set_frequency(uint32_t hz) {
  if (hz < 150000000 || hz > 960000000) {
    error_ = "a frequency outside the range of the chip";
    return false;
  }
  config_.hz = hz;
  return true;
}

bool FakeLora::set_reception(const hal::LoraConfig& config) {
  config_ = config;
  return true;
}

bool FakeLora::listen(uint32_t timeout_ms) {
  (void)timeout_ms;
  listening_ = true;
  sniffing_ = false;
  return true;
}

bool FakeLora::sniff() {
  listening_ = true;
  sniffing_ = true;
  return true;
}

// **The level of the channel**: the noise floor, what falls near it and a little tremble. **The power of every carrier
// is the one of the node from the place where it is listened to**, and the one that falls outside the bandwidth of the receiver does not count —it is what
// makes a sweep with a BW of 125 kHz not see the three at once— (docs/50, docs/85).
int32_t FakeLora::rssi_dbm10() {
  const uint32_t at = now_ms();
  const int32_t half = bandwidth_hz(config_.bw) / 2;
  int32_t loudest = kNoiseDbm10 + static_cast<int32_t>(wobble(at, config_.hz, 1) % (2 * kNoiseSwing)) - kNoiseSwing;
  for (size_t i = 0; i < kNodeCount; ++i) {
    const int32_t distance = static_cast<int32_t>(kNodes[i].hz) - static_cast<int32_t>(config_.hz);
    if (distance < -half || distance > half) continue;
    if (kNodes[i].power_dbm10 > loudest) loudest = kNodes[i].power_dbm10;
  }
  // **The interferer of 433.92**, which is what a monitor has to tell apart from a signal: a carrier that is always there and says
  // nothing —no preamble, no header, no CRC—. Before, it was lit for a while out of every five and a sweep pass found it
  // once out of every five tries, which is a test that fails without saying why; a continuous carrier is what a
  // bad transformer or a router nearby does, and it is what this air has (docs/50, docs/85).
  const int32_t beacon = static_cast<int32_t>(kBeaconHz) - static_cast<int32_t>(config_.hz);
  if (beacon >= -half && beacon <= half && kBeaconDbm10 > loudest) loudest = kBeaconDbm10;
  return loudest;
}

bool FakeLora::poll(hal::LoraPacket& packet) {
  if (!listening_ || sniffing_) return false;
  const uint32_t at = now_ms();
  const int32_t half = bandwidth_hz(config_.bw) / 2;
  for (size_t i = 0; i < kNodeCount; ++i) {
    const Node& node = kNodes[i];
    const int32_t distance = static_cast<int32_t>(node.hz) - static_cast<int32_t>(config_.hz);
    if (distance < -half || distance > half) continue;
    // **The node talks with its SF and its word**: a receiver with another SF does not hear it, and that is LoRa and not an
    // energy detector (docs/50).
    if (node.sf != config_.sf) continue;
    if (config_.sync != 0x34) continue;
    // **The packet comes out on its turn**, and what arrives is what has come out in this window: the window is eight hundred
    // milliseconds because a monitor that gives two seconds to every SF has to be able to catch what is there, and every packet is delivered
    // **una vegada** (docs/85).
    const uint32_t phase = (at + 60000u - node.offset_ms) % node.period_ms;
    const bool fresh = phase < 800u;
    if (!fresh) continue;
    const uint32_t serial = (at + 60000u - node.offset_ms) / node.period_ms;
    if (serial == last_serial_[i]) continue;
    last_serial_[i] = serial;
    // **The CRC of one out of every eight arrives badly**: a real air has packets that are lost, and a page that does not show it
    // cannot be tried with a loss (docs/85).
    const bool crc_ok = (serial % 8) != 3;
    snprintf(reinterpret_cast<char*>(packet.data), sizeof(packet.data), "%s #%u", node.words, static_cast<unsigned>(serial));
    packet.length = static_cast<uint16_t>(strlen(reinterpret_cast<const char*>(packet.data)));
    packet.rssi_dbm10 = node.power_dbm10 + static_cast<int16_t>(wobble(at, node.hz, 3) % 21) - 10;
    packet.snr_db4 = static_cast<int16_t>(static_cast<int32_t>((node.power_dbm10 + 1210) / 12) +
                                          static_cast<int32_t>(wobble(at, node.hz, 5) % 17) - 8);
    packet.freq_offset_hz = static_cast<int32_t>(wobble(at, node.hz, 9) % 2401) - 1200;
    packet.hz = config_.hz;
    packet.ms = at;
    packet.crc_ok = crc_ok;
    return true;
  }
  return false;
}

bool FakeLora::idle() {
  listening_ = false;
  sniffing_ = false;
  return true;
}

bool FakeLora::sleep() {
  listening_ = false;
  sniffing_ = false;
  return true;
}

FakeLora* emu_lora() {
  if (!emu::model().lora) return nullptr;
  static FakeLora the_one;
  return &the_one;
}

}  // namespace emu
