#ifndef LUNOK_HAL_ESP32_BLUETOOTH_H
#define LUNOK_HAL_ESP32_BLUETOOTH_H

#include <cstdint>

#include "hal/hal.h"

namespace hal {

// **The Bluetooth keyboard of this board** (0.190.179, the owner: *«add bluetooth to the project, we are going to do an experiment»*): the
// radio of this chip can do one thing this system needs —**be a keyboard** for another device—, and it is a capability and not a
// network: there is nothing to connect to, there are characters to send (docs/50).
//
// **The stack is NimBLE and not the maker's** (the owner: *«are you sure it does not have nimble?»*). Bluedroid costs 684 KB of flash and some 50-70 KB of
// heap (measured on 31/10, docs/75) and in this chip without PSRAM they are not there; NimBLE is the small host, and the HID profile is written here because
// `esp_hid` of this IDF only has transport for Bluedroid (its `CMakeLists.txt` links `ble_hidd.c` under
// `CONFIG_BT_BLUEDROID_ENABLED`) (docs/50, docs/75).
//
// **And the radio wants the chip awake**: while this is on, a light sleep stops the clocks the link lives on, so `wants_the_chip_awake()`
// answers for the pany of the turn and the board spends the time awake —the price of being a keyboard (docs/50, docs/60).
class Esp32Bluetooth : public IBluetooth {
 public:
  bool can_bluetooth() const override;
  bool keyboard_start(const char* name) override;
  void keyboard_stop() override;
  // **And the advertisement that wants no link** (0.194.0): the beacon is the other payload this radio can put in the air (docs/50).
  // **The radio's address and what this controller can do with two advertisements** (0.200.11): the address is the one the name is made
  // of, and the answer of `beacon_can_live_with_the_keyboard` is the build's: the S3 keeps two advertising sets and the ESP32 does not
  // (docs/50).
  bool address(uint8_t out[6]) const override;
  bool beacon_can_live_with_the_keyboard() const override;
  bool beacon_start(const Beacon& beacon) override;
  void beacon_stop() override;
  bool beacon_on() const override;
  // **The battery and the console over BLE** (0.196.0): the two services that answer only while their switch is on (docs/50).
  bool battery_on() override;
  void battery_off() override;
  bool battery_is_on() const override;
  // **And the reason when they could not come up** (0.200.63): the sentence the log already says, so the page that asked can say it
  // too instead of only the name of the symptom (docs/30, docs/50).
  const char* last_error() const override;
  bool last_refusal_was_memory() const override;
  bool battery_level(uint8_t percent) override;
  void console_sink(ConsoleSink sink) override;
  bool console_on() override;
  void console_off() override;
  bool console_is_on() const override;
  bool console_send(const uint8_t* data, uint16_t len) override;
  bool keyboard_connected() const override;
  bool keyboard_tap(uint8_t mods, uint8_t usage) override;
  const char* device_name() const override;
  bool wants_the_chip_awake() const override;
  // **And the other direction** (0.190.188, the owner: *«we already have bluetooth HID device, let's do the Bluetooth HID Host»*): the same radio, the
  // board as the host and somebody else's keyboard. The NimBLE central role is already in the `sdkconfig`, so what there is is GATT by
  // hand: scan, connect, ask for the boot protocol and subscribe to the eight-byte report (docs/50).
  bool can_host() const override;
  // **Whether this board has ever paired anything** (0.190.203): a mark in the NVS, which does not want the stack up like the radio's store.
  bool reports_enabled() const override;
  bool host_remembers() const override;
  bool host_on() override;
  void host_off() override;
  bool host_is_up() const override;
  uint8_t host_scan(uint32_t ms, Peer* out, uint8_t cap) override;
  bool host_pair(uint8_t index) override;
  bool host_reconnect() override;
  bool host_connected() const override;
  void host_forget() override;
  void host_sink(HostSink sink) override;
  uint8_t keyboard_leds() const override;
  bool report_enabled(hal::IBluetooth::Report which) const override;
  void device_forget() override;
  bool mouse_move(int8_t dx, int8_t dy) override;
  bool mouse_press(uint8_t buttons) override;
  bool mouse_click(uint8_t buttons) override;
  uint8_t mouse_buttons() const override;
};

// **The instance of this board**, which every board returns from its `platform` (0.190.179): a board whose build has no radio gets the
// object that answers that it cannot, so the kernel does not have to remember a null pointer (docs/50).
IBluetooth* esp32_bluetooth();

}  // namespace hal

#endif  // LUNOK_HAL_ESP32_BLUETOOTH_H
