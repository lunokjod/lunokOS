#include "hal/hal.h"

#include <stdio.h>

namespace hal {
namespace {

struct CapEntry {
  const char* name;
  Capability bit;
};

// The order here is the order the shell prints and the order sys.caps() uses
// when it builds its table.
const CapEntry kCaps[] = {
    {"console", kCapConsole},
    {"display", kCapDisplay},
    {"input", kCapInput},
    {"led", kCapLed},
    {"littlefs", kCapLittlefs},
    {"sd", kCapSd},
    {"nvs", kCapNvs},
    {"rtc", kCapRtc},
    {"rtc_wake", kCapRtcWake},
    {"net_wifi", kCapWifi},
    {"net_http", kCapHttp},
    {"battery", kCapBattery},
    {"sleep_light", kCapSleepLight},
    {"sleep_deep", kCapSleepDeep},
    {"net_prov", kCapProvisioning},
    {"imu", kCapImu},
    {"env", kCapEnv},
    {"touch", kCapTouch},
    // **I les dues que hi faltaven** (0.192.63): la ràdio de LoRa i el receptor del cel. Eren capacitats de debò —el nucli les
    // encén i l'app del LoRa les pregunta— però no eren en aquesta taula, o sigui que `caps` no les deia i **`sys.caps().lora` era
    // fals en una placa que té el SX1262 soldat**. La taula d'aquí és la que `sys.caps()` recorre, i el que no hi és, no existeix
    // (docs/30, docs/50).
    {"lora", kCapLora},
    {"gps", kCapGps},
    // **I la càmera** (1.1.0, docs/47): una placa amb el sensor i el driver, que és el que `sys.caps().camera` diu i el que una
    // app ha de poder preguntar abans de muntar un servei que la demani.
    {"camera", kCapCamera},
};
const uint32_t kCapCount = static_cast<uint32_t>(sizeof(kCaps) / sizeof(kCaps[0]));

}  // namespace

const char* face_name(Face face) {
  switch (face) {
    case Face::kFront:
      return "front";
    case Face::kBack:
      return "back";
    case Face::kLeft:
      return "left";
    case Face::kRight:
      return "right";
    case Face::kTop:
      return "top";
    case Face::kBottom:
      return "bottom";
  }
  return "?";
}

const char* spot_name(Spot spot) {
  switch (spot) {
    case Spot::kCentre:
      return "centre";
    case Spot::kUp:
      return "up";
    case Spot::kDown:
      return "down";
    case Spot::kLeft:
      return "left";
    case Spot::kRight:
      return "right";
  }
  return "?";
}

const char* kind_name(KeyKind kind) {
  switch (kind) {
    case KeyKind::kSimple:
      return "simple";
    case KeyKind::kCompound:
      return "compound";
  }
  return "?";
}

// **El nom de la placa, instal·lat pel seu HAL** (1.1.0): si ningú no l'ha instal·lat, el que se sap del cert és el nom de la
// placa d'aquest build (docs/47, docs/50).
namespace {
BoardNameFn g_board_name = nullptr;
}  // namespace

void set_board_name(BoardNameFn fn) { g_board_name = fn; }

void board_name(char* out, size_t cap) {
  if (out == nullptr || cap == 0) return;
  out[0] = '\0';
  if (g_board_name != nullptr) {
    g_board_name(out, cap);
    if (out[0] != '\0') return;
  }
  const char* id = platform().id();
  snprintf(out, cap, "%s", (id != nullptr) ? id : "lunokOS");
}

uint32_t cap_count() { return kCapCount; }

const char* cap_name(uint32_t index) {
  if (index >= kCapCount) return "";
  return kCaps[index].name;
}

uint32_t cap_bit(uint32_t index) {
  if (index >= kCapCount) return 0;
  return static_cast<uint32_t>(kCaps[index].bit);
}

}  // namespace hal
