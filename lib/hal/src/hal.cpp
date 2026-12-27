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
    // **And the two that were missing** (0.192.63): the LoRa radio and the receiver of the sky. They were real capabilities —the kernel turns
    // them on and the app of the LoRa asks about them— but they were not in this table, that is, `caps` did not say them and **`sys.caps().lora` was
    // false on a board that has the SX1262 soldered**. The table here is the one `sys.caps()` walks, and what is not there does not exist
    // (docs/30, docs/50).
    {"lora", kCapLora},
    {"gps", kCapGps},
    // **And the camera** (1.1.0, docs/47): a board with the sensor and the driver, which is what `sys.caps().camera` says and what an
    // app has to be able to ask before mounting a service that asks for it.
    {"camera", kCapCamera},
    // **And the notifications of the phone** (26/12/2026, docs/30, docs/50): the capability of the model that is a phone.
    {"notifications", kCapNotifications},
    // **And the launcher of the phone** (26/12/2026, docs/30, docs/50): the apps of the phone and its home screen.
    {"launcher", kCapLauncher},
    // **And the accessibility service of the phone** (26/12/2026, docs/30, docs/50): the picture of the screen of the
    // phone, which is the only thing Android gives through `takeScreenshot`.
    {"accessibility", kCapAccessibility},
    // **And the clipboard of the phone** (26/12/2026, docs/30, docs/50): the text the person copied there, which a long
    // press on a box pastes at the caret.
    {"clipboard", kCapClipboard},
    // **And the microphone of the phone** (27/12/2026, docs/30, docs/50): the sound a person speaks, recorded by Android.
    {"microphone", kCapMicrophone},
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

// **The name of the board, installed by its HAL** (1.1.0): if nobody has installed it, what is known for sure is the name of the
// board of this build (docs/47, docs/50).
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
