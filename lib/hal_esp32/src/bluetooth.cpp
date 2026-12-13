// **The Bluetooth keyboard of this chip** (0.190.179). The stack is NimBLE and the HID profile is written here, because `esp_hid` in
// this IDF only has a Bluedroid transport and Bluedroid does not fit in a chip without PSRAM (684 KB of flash and 50-70 KB of heap,
// measured on 31/10, docs/75). What a keyboard needs is a handful of GATT characteristics, and they are all below (docs/50).
//
// **What this file does not do**: it connects nowhere, saves nothing of the person and has no page. It is a door to write characters
// en un altre aparell, i prou (docs/30, docs/50).
//
// **And the whole radio goes under the guard of the configuration** (0.190.179): the bands that do not carry the Bluetooth in their `sdkconfig` have
// neither the headers of NimBLE nor the component linked, and what they have to be able to do is compile and say they do not know how (docs/50).
//
// **And `sdkconfig.h` has to be asked for** (0.190.179): a library of this project does not get it included, and the guard of this file depends
// on it —without this line the file always compiles the «I do not know how» and the keyboard never exists, even if the radio is in the binary—
// (docs/50, docs/80).
#include "sdkconfig.h"

#include "esp32/board_name.h"

#include "esp32/bluetooth.h"
#include "esp32/nvs.h"

// **NimBLE and that is it** (0.200.75): with Bluedroid in the build this file is the one that has to say «no», because the headers of
// NimBLE do not even exist on a band that does not link them. The A2DP lives in `a2dp.cpp` and touches nothing of this one (docs/50, docs/80).
#if defined(CONFIG_BT_ENABLED) && CONFIG_BT_ENABLED && defined(CONFIG_BT_NIMBLE_ENABLED) && CONFIG_BT_NIMBLE_ENABLED

#include <cstdarg>
#include <cstdlib>
#include <cstring>

#include "esp_bt.h"
#include "esp_mac.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#include "host/ble_gap.h"
#include "host/ble_gatt.h"
#include "host/ble_hs.h"
#include "host/ble_ibeacon.h"  // the twenty-five manufacturer bytes of an iBeacon, as NimBLE makes them (0.194.0)
#include "host/ble_hs_adv.h"
#include "host/ble_hs_mbuf.h"
#include "host/ble_store.h"
#include "host/ble_uuid.h"
#include "host/util/util.h"
#include "nimble/nimble_port.h"
#include "nimble/nimble_port_freertos.h"
#include "services/gap/ble_svc_gap.h"
#include "services/gatt/ble_svc_gatt.h"

#include "hal/log.h"

// The bond store of the host, which is what makes a pairing survive a power cycle (declared by the host's own `ble_store_config.c`).
extern "C" void ble_store_config_init(void);

#endif  // CONFIG_BT_NIMBLE_ENABLED

namespace hal {

#if defined(CONFIG_BT_ENABLED) && CONFIG_BT_ENABLED && defined(CONFIG_BT_NIMBLE_ENABLED) && CONFIG_BT_NIMBLE_ENABLED

namespace {

// **The mark that says whether this board has ever paired anything** (0.190.203): a byte in the NVS that the system already has, and not a read of the
// store of the radio —which wants the stack up and which is exactly what the mark saves—. It is saved when a bond has really finished (the
// `ENC_CHANGE` with no error) and it is erased at `bt host forget`, because a mark that survives the link it described switches the
// radio on again for a keyboard that is no longer there (docs/50, docs/70).
const char kMarkNamespace[] = "bt";
const char kMarkKey[] = "paired";

bool this_board_has_paired() {
  hal::IKeyValue* store = esp32_nvs();
  if (store == nullptr) return true;  // with no store there is no mark and what is due is to try it, as before
  char one = 0;
  size_t len = 0;
  if (!store->get(kMarkNamespace, kMarkKey, &one, sizeof one, len)) return false;
  return len == 1 && one == '1';
}

void remember_that_it_paired() {
  hal::IKeyValue* store = esp32_nvs();
  if (store == nullptr) return;
  if (store->set(kMarkNamespace, kMarkKey, "1", 1)) store->commit();
}

void forget_that_it_paired() {
  hal::IKeyValue* store = esp32_nvs();
  if (store == nullptr) return;
  if (store->erase(kMarkNamespace, kMarkKey)) store->commit();
}


// **A single map, and it is the one of the two reports** (0.191.0, the owner: *«and can we not announce both devices always?»*): the keyboard's six-key
// report and the mouse's five bytes in one collection with report IDs 1 and 2, so what the host reads when it pairs is what
// this board is always and not what an app has chosen afterwards (docs/50). **The two maps of a single report are no longer there**: they were what
// was published when the board chose, and a choice that is paid with an erased link is not worth one collection less.
//
// **The price is the boot protocol**: a device with report IDs cannot serve it, and what wanted it was the keyboard of a PC before the system
// operatiu (docs/50).
// **The map of the two things at once** (0.190.204, the owner: *«an app... with a keyboard and a mouse»*): the same two collections in one
// map, and the only difference that matters is the two `Report ID` items —the keyboard is 1 and the mouse is 2—, because a map with
// two input collections **has** to carry IDs. It is the map that is read when the board is `kBoth`, and what is lost is the boot
// protocol: a device with IDs cannot serve it, and a phone or a computer does not ask for it (they read the map and that is it) (docs/50).
const uint8_t kBothReportMap[] = {
    0x05, 0x01,  // Usage Page (Generic Desktop)
    0x09, 0x06,  // Usage (Keyboard)
    0xA1, 0x01,  // Collection (Application)
    0x85, 0x01,  //   Report ID (1)
    0x05, 0x07,  //   Usage Page (Keyboard/Keypad)
    0x19, 0xE0,  //   Usage Minimum (Left Control)
    0x29, 0xE7,  //   Usage Maximum (Right GUI)
    0x15, 0x00,  //   Logical Minimum (0)
    0x25, 0x01,  //   Logical Maximum (1)
    0x75, 0x01,  //   Report Size (1)
    0x95, 0x08,  //   Report Count (8)
    0x81, 0x02,  //   Input (Data,Var,Abs) — the modifiers
    0x95, 0x01,  //   Report Count (1)
    0x75, 0x08,  //   Report Size (8)
    0x81, 0x01,  //   Input (Const) — reserved
    0x95, 0x05,  //   Report Count (5)
    0x75, 0x01,  //   Report Size (1)
    0x05, 0x08,  //   Usage Page (LEDs)
    0x19, 0x01,  //   Usage Minimum (Num Lock)
    0x29, 0x05,  //   Usage Maximum (Kana)
    0x91, 0x02,  //   Output (Data,Var,Abs) — the LEDs
    0x95, 0x01,  //   Report Count (1)
    0x75, 0x03,  //   Report Size (3)
    0x91, 0x01,  //   Output (Const) — padding
    0x95, 0x06,  //   Report Count (6)
    0x75, 0x08,  //   Report Size (8)
    0x15, 0x00,  //   Logical Minimum (0)
    0x25, 0x65,  //   Logical Maximum (101)
    0x05, 0x07,  //   Usage Page (Keyboard)
    0x19, 0x00,  //   Usage Minimum (0)
    0x29, 0x65,  //   Usage Maximum (101)
    0x81, 0x00,  //   Input (Data,Array) — the six keys
    0xC0,        // End Collection
    0x05, 0x01,  // Usage Page (Generic Desktop)
    0x09, 0x02,  // Usage (Mouse)
    0xA1, 0x01,  // Collection (Application)
    0x85, 0x02,  //   Report ID (2)
    0x09, 0x01,  //   Usage (Pointer)
    0xA1, 0x00,  //   Collection (Physical)
    0x05, 0x09,  //     Usage Page (Buttons)
    0x19, 0x01,  //     Usage Minimum (1)
    0x29, 0x03,  //     Usage Maximum (3)
    0x15, 0x00,  //     Logical Minimum (0)
    0x25, 0x01,  //     Logical Maximum (1)
    0x95, 0x03,  //     Report Count (3)
    0x75, 0x01,  //     Report Size (1)
    0x81, 0x02,  //     Input (Data,Var,Abs)
    0x95, 0x01,  //     Report Count (1)
    0x75, 0x05,  //     Report Size (5)
    0x81, 0x03,  //     Input (Cnst,Var,Abs)
    0x05, 0x01,  //     Usage Page (Generic Desktop)
    0x09, 0x30,  //     Usage (X)
    0x09, 0x31,  //     Usage (Y)
    0x09, 0x38,  //     Usage (Wheel)
    0x15, 0x81,  //     Logical Minimum (-127)
    0x25, 0x7F,  //     Logical Maximum (127)
    0x75, 0x08,  //     Report Size (8)
    0x95, 0x03,  //     Report Count (3)
    0x81, 0x06,  //     Input (Data,Var,Rel)
    0xC0,        //   End Collection
    0xC0,        // End Collection
};

// **This board is a keyboard and a mouse, always and at once** (0.191.0, the owner: *«and can we not announce both devices always? afterwards
// whether there is a keyboard or a mouse app is irrelevant»*): there had been a mode that was chosen and saved, and the mode was a problem
// of the host —a phone reads the map when it pairs and never reads it again, so changing it meant erasing the link
// and pairing again—. With a single map, what an app does with the board changes nothing of what has been published (docs/50).
//
// **The price is the boot protocol**: a map with report IDs cannot serve it, and what wanted it was the keyboard of a PC before the system
// operatiu (docs/50).
const uint8_t kKeyboardReportId = 0x01;
const uint8_t kMouseReportId = 0x02;

// HID Information: version 1.11, no country code, and the two flags a keyboard has —remote wake and normally connectable—.
const uint8_t kHidInformation[] = {0x11, 0x01, 0x00, 0x03};
// Report Reference of an input report: its ID and the type 1 (input). **The ID depends on the mode** —zero in the single report, 1 and 2 in the
// composite one—, so the descriptor is read by a function and not by a fixed table (0.190.204, docs/50).
//
// **Whether the other end has turned the reports on** (0.190.208): a host connects and right after writes the CCCD of every characteristic
// of input it wants to receive, and until it does the notifications arrive nowhere. Until now this was not looked at and the board could say
// «connected» while the other device was receiving nothing yet —which is exactly what a person sees as «it connects but it does not send»—.
bool g_report_subscribed = false;
bool g_mouse_subscribed = false;
// **What is said of the path of a report, so that it is not said on every frame** (0.190.259): a mouse sends a report per finger frame, so
// a line per sending would be an unreadable log and a console pass per frame. It is said once when the other
// end has not asked for anything yet, and once when the first report has gone out: they are the two sentences that say whether a mouse works, and
// l'única cosa que una persona pot llegir d'aquesta banda sense un analitzador (docs/50).
bool g_said_nowhere_to_go = false;
bool g_said_one_went_out = false;

uint16_t g_report_handle = 0;
// **The second report characteristic, the mouse's** (0.190.204): it always exists and the map of the mode says whether anybody has to make
// use of it; turning it on and off at every change of mode would mean registering the service again, and the service is the same (docs/50).
uint16_t g_mouse_report_handle = 0;
uint16_t g_boot_handle = 0;
uint16_t g_connection = BLE_HS_CONN_HANDLE_NONE;
// **The mouse buttons of this board** (0.190.193): what is pressed right now, which is what the report says at every movement.
uint8_t g_mouse_buttons = 0;
// **Whether the host side has been asked for** (0.190.194): the radio can be switched on by the device and that does not mean that anybody is listening.
bool g_host_wanted = false;
uint8_t g_own_addr_type = 0;
uint8_t g_protocol_mode = 1;  // 1 is Report protocol, 0 is Boot protocol
bool g_started = false;
// **The announcement of the beacon, and its content** (0.194.0): a legacy advertisement holds one payload, so these four numbers
// replace the keyboard's while it lasts. They are kept here and not in the kernel because this band is the one that announces itself again on its own —when
// a link falls, when the stack resynchronises— and whoever repeats it cannot depend on anybody (docs/50).
bool g_beacon_on = false;
uint8_t g_beacon_uuid[16] = {};
uint16_t g_beacon_major = 0;
uint16_t g_beacon_minor = 0;
int8_t g_beacon_power = -59;
// **The name of this board, with its address** (0.190.197, the owner: *«The name of the machine, use lunokOS-XXYY (the last two digits of the
// mac) if "lunokXXYY" does not fit»*): a name that is the same on every board is a list of keyboards nobody can tell apart, so the two
// last bytes of the radio's address go in. **And if the name does not fit** —the scan response is thirty-one bytes and the name goes there with
// two of header— the short one is used, which does (docs/50). Empty until somebody asks for it: the first one that switches the radio on builds it.
char g_name[32] = "";

void make_the_name(char* out, size_t cap) {
  // **The name is from a single place since 0.190.215**: the keyboard and the mDNS name say the same `lunokOS-XXYY` with the same
  // address, so what there is here is the name of the board and that is it (docs/50).
  the_board_name(out, cap);
}

// **The lights of the keyboard, which the other device says** (0.190.191): a HID host writes an output report with the five lights —num
// lock, caps lock, scroll lock, compose, kana— every time one of them changes, so what this house does with them is read them and
// say them in the log: the board has no physical keyboard, and knowing that Caps is on is the only thing it can do with them (docs/50).
uint8_t g_leds = 0;

// **What is sent**: eight bytes —modifiers, a reserved one and six keys—, which is the same report always (docs/50).
int write_to_client(const uint8_t* bytes, size_t len, struct ble_gatt_access_ctxt* ctxt) {
  return os_mbuf_append(ctxt->om, bytes, len) == 0 ? 0 : BLE_ATT_ERR_INSUFFICIENT_RES;
}

// **The five lights of a keyboard, in one byte** (0.190.191): bit 0 is num lock, 1 caps lock, 2 scroll lock, 3 compose, 4 kana. The host
// writes them; this board remembers them and says it, because a keyboard that a person cannot see cannot show them any other way.
int take_the_lights(struct ble_gatt_access_ctxt* ctxt) {
  if (ctxt->op != BLE_GATT_ACCESS_OP_WRITE_CHR && ctxt->op != BLE_GATT_ACCESS_OP_WRITE_DSC) {
    return write_to_client(&g_leds, 1, ctxt);
  }
  uint8_t leds = 0;
  if (OS_MBUF_PKTLEN(ctxt->om) < 1 || os_mbuf_copydata(ctxt->om, 0, 1, &leds) != 0) {
    return BLE_ATT_ERR_INVALID_ATTR_VALUE_LEN;
  }
  // **The output report does not carry the ID either** (0.191.3): the keyboard's output report is the five bits of the lights and nothing else, so
  // what counts is the first byte —the same as the boot characteristic— and not the second (docs/50).
  if (leds == g_leds) return 0;
  g_leds = leds;
  hal::logf(pal::kLogInfo, "BT", "the host set the lights of the keyboard: caps %s, num %s, scroll %s",
            (leds & 0x02) != 0 ? "on" : "off", (leds & 0x01) != 0 ? "on" : "off", (leds & 0x04) != 0 ? "on" : "off");
  return 0;
}

// **The UUIDs of the profile, as NimBLE wants them**: a descriptor and a characteristic point at a `ble_uuid_t`, so each one is a small
// struct of its own and the callback reads which one it is from the value it is handed (docs/50).
ble_uuid16_t g_hid_information_uuid = BLE_UUID16_INIT(0x2A4A);
ble_uuid16_t g_report_map_uuid = BLE_UUID16_INIT(0x2A4B);
ble_uuid16_t g_control_point_uuid = BLE_UUID16_INIT(0x2A4C);
ble_uuid16_t g_protocol_mode_uuid = BLE_UUID16_INIT(0x2A4E);
ble_uuid16_t g_report_uuid = BLE_UUID16_INIT(0x2A4D);
ble_uuid16_t g_boot_input_uuid = BLE_UUID16_INIT(0x2A22);
ble_uuid16_t g_boot_output_uuid = BLE_UUID16_INIT(0x2A32);
ble_uuid16_t g_report_reference_uuid = BLE_UUID16_INIT(0x2908);
// **The same values and different addresses** (0.190.204): the callbacks are handed the `arg` pointer and not the value, so the
// second report characteristic and its descriptor are told apart by the address and not by the UUID (docs/50).
ble_uuid16_t g_mouse_report_uuid = BLE_UUID16_INIT(0x2A4D);
ble_uuid16_t g_mouse_reference_uuid = BLE_UUID16_INIT(0x2908);
// **And the one of the output report** (0.191.3): the characteristic the host writes the five lights into is a Report like any other and the profile
// wants it to declare the reference —the ID and that it is an output—, so what there was (no descriptor) was a characteristic that the
// perfil no sap llegir (docs/50).
ble_uuid16_t g_output_reference_uuid = BLE_UUID16_INIT(0x2908);
ble_uuid16_t g_hid_service_uuid = BLE_UUID16_INIT(0x1812);
// **The two services that can be opened and closed** (0.196.0): the Battery Service of the Bluetooth spec (0x180F with the level at 0x2A19)
// and the Nordic UART Service, which is what the apps of BLE terminal that exist for a phone speak: a characteristic to write into
// (RX, de la banda cap a nosaltres) i una per rebre'n (TX, nostra cap a la banda) (docs/50).
ble_uuid16_t g_battery_service_uuid = BLE_UUID16_INIT(0x180F);
ble_uuid16_t g_battery_level_uuid = BLE_UUID16_INIT(0x2A19);
ble_uuid128_t g_console_service_uuid =
    BLE_UUID128_INIT(0x9e, 0xca, 0xdc, 0x24, 0x0e, 0xe5, 0xa9, 0xe0, 0x93, 0xf3, 0xa3, 0xb5, 0x01, 0x00, 0x40, 0x6e);
ble_uuid128_t g_console_rx_uuid =
    BLE_UUID128_INIT(0x9e, 0xca, 0xdc, 0x24, 0x0e, 0xe5, 0xa9, 0xe0, 0x93, 0xf3, 0xa3, 0xb5, 0x02, 0x00, 0x40, 0x6e);
ble_uuid128_t g_console_tx_uuid =
    BLE_UUID128_INIT(0x9e, 0xca, 0xdc, 0x24, 0x0e, 0xe5, 0xa9, 0xe0, 0x93, 0xf3, 0xa3, 0xb5, 0x03, 0x00, 0x40, 0x6e);
// **The switches, the level and what has to be done with what arrives** (0.196.0): the two switches are the whole difference between
// "the service is there" and "the service answers", and what arrives through the console port is not known by the radio: it gives it to the system.
bool g_battery_on = false;
uint8_t g_battery_level = 0;
bool g_console_on = false;
hal::IBluetooth::ConsoleSink g_console_sink = nullptr;
// **The two handles of notification**, found once: a notification goes to the value handle of the characteristic and only
// after the other side has written its CCCD, so they are kept here and compared at the subscription event (docs/50).
uint16_t g_battery_value_handle = 0;
uint16_t g_console_tx_handle = 0;
bool g_battery_subscribed = false;
bool g_console_subscribed = false;
// **And a notification cannot bring about another one**: the console of this system writes to its own log, and the mirror of the console is
// what sends the notifications, so a line written while sending would come back here (docs/50).
bool g_sending_the_console = false;

int hid_access(uint16_t conn_handle, uint16_t attr_handle, struct ble_gatt_access_ctxt* ctxt, void* arg) {
  (void)conn_handle;
  (void)attr_handle;
  const uint16_t uuid = reinterpret_cast<const ble_uuid16_t*>(arg)->value;
  // **Every question of the other end, said** (0.190.211): an interrupted pairing is a conversation that stops somewhere, and the log has to
  // say where. It is level `debug` because they are few lines and because what a person looks at is the reason of the disconnection (docs/50, docs/95).
  hal::logf(pal::kLogDebug, "BT", "the other side asks 0x%04X (%s)", static_cast<unsigned>(uuid),
            (ctxt->op == BLE_GATT_ACCESS_OP_WRITE_CHR) ? "write" : "read");
  switch (uuid) {
    case 0x2A4A:
      return write_to_client(kHidInformation, sizeof kHidInformation, ctxt);
    case 0x2A4B:
      // **The map of this board, which is always the same** (0.191.0): the keyboard and the mouse in one collection with report IDs, so
      // what the host reads when it pairs does not depend on which app is opened afterwards (docs/50).
      return write_to_client(kBothReportMap, sizeof kBothReportMap, ctxt);
    case 0x2A4E:
      if (ctxt->op == BLE_GATT_ACCESS_OP_WRITE_CHR) {
        if (OS_MBUF_PKTLEN(ctxt->om) < 1) return BLE_ATT_ERR_INVALID_ATTR_VALUE_LEN;
        uint8_t mode = 0;
        if (os_mbuf_copydata(ctxt->om, 0, 1, &mode) != 0) return BLE_ATT_ERR_UNLIKELY;
        g_protocol_mode = (mode == 0) ? 0 : 1;
        return 0;
      }
      return write_to_client(&g_protocol_mode, 1, ctxt);
    case 0x2A4C:  // HID Control Point: suspend and resume are both "nothing to do here"
      return 0;
    case 0x2A32:  // Boot Keyboard Output: the five lights, written by the host
    case 0x2A4D:  // and the same thing as a report, for a host that speaks the report protocol
      return take_the_lights(ctxt);
    case 0x2908: {
      // **The reference of each Report: its ID and whether it is input (1) or output (2)** (0.191.3): the three characteristics of the service
      // are three Reports and each one says its own; **the ID does not travel inside the value** and it is this descriptor that carries it (docs/50).
      uint8_t reference[2] = {kKeyboardReportId, 0x01};
      if (arg == &g_mouse_reference_uuid.u) {
        reference[0] = kMouseReportId;
      } else if (arg == &g_output_reference_uuid.u) {
        reference[1] = 0x02;
      }
      return write_to_client(reference, sizeof reference, ctxt);
    }
    default:
      return BLE_ATT_ERR_UNLIKELY;
  }
}

// The input report reads as zeroes: a host that asks before subscribing gets a well-formed empty report instead of an error.
int report_access(uint16_t conn_handle, uint16_t attr_handle, struct ble_gatt_access_ctxt* ctxt, void* arg) {
  (void)conn_handle;
  (void)attr_handle;
  // **The size is given by the map, and not by the characteristic** (0.190.211): a host reads the value of a report before subscribing to it and
  // compares it with the map; a size that is not the one of any report makes a serious one close the link. **And the size does not count the ID** (0.191.3):
  // the keyboard is eight bytes and the mouse four, which is what the map really declares (docs/50).
  static const uint8_t zeros[8] = {0};
  const bool mouse = (arg == &g_mouse_report_uuid.u);
  return write_to_client(zeros, mouse ? 4 : 8, ctxt);
}


struct ble_gatt_dsc_def kReportDescriptors[] = {
    {
        .uuid = &g_report_reference_uuid.u,
        .att_flags = BLE_ATT_F_READ,
        .min_key_size = 0,
        .access_cb = hid_access,
        .arg = &g_report_reference_uuid.u,
    },
    {},
};

// The descriptor of the mouse characteristic: the same 0x2908 and its own address, which is what tells `hid_access` whose it is.
struct ble_gatt_dsc_def kMouseReportDescriptors[] = {
    {
        .uuid = &g_mouse_reference_uuid.u,
        .att_flags = BLE_ATT_F_READ,
        .min_key_size = 0,
        .access_cb = hid_access,
        .arg = &g_mouse_reference_uuid.u,
    },
    {},
};

// The reference of the output report: the same 0x2908 and its own address, which is what tells `hid_access` whose it is.
struct ble_gatt_dsc_def kOutputReportDescriptors[] = {
    {
        .uuid = &g_output_reference_uuid.u,
        .att_flags = BLE_ATT_F_READ,
        .min_key_size = 0,
        .access_cb = hid_access,
        .arg = &g_output_reference_uuid.u,
    },
    {},
};

const struct ble_gatt_chr_def kHidCharacteristics[] = {
    {
        .uuid = &g_hid_information_uuid.u,
        .access_cb = hid_access,
        .arg = &g_hid_information_uuid.u,
        .descriptors = nullptr,
        .flags = BLE_GATT_CHR_F_READ,
        .min_key_size = 0,
        .val_handle = nullptr,
    },
    {
        .uuid = &g_report_map_uuid.u,
        .access_cb = hid_access,
        .arg = &g_report_map_uuid.u,
        .descriptors = nullptr,
        .flags = BLE_GATT_CHR_F_READ,
        .min_key_size = 0,
        .val_handle = nullptr,
    },
    {
        .uuid = &g_report_uuid.u,
        .access_cb = report_access,
        .arg = &g_report_uuid.u,
        .descriptors = kReportDescriptors,
        .flags = BLE_GATT_CHR_F_READ | BLE_GATT_CHR_F_NOTIFY,
        .min_key_size = 0,
        .val_handle = &g_report_handle,
    },
    {
        // **The mouse's** (0.190.204): the second input report, with its own handle and its own subscription. Its value is four
        // bytes in the composite map and three in the mouse-only map, and the map is what says which of the two is expected there.
        .uuid = &g_mouse_report_uuid.u,
        .access_cb = report_access,
        .arg = &g_mouse_report_uuid.u,
        .descriptors = kMouseReportDescriptors,
        .flags = BLE_GATT_CHR_F_READ | BLE_GATT_CHR_F_NOTIFY,
        .min_key_size = 0,
        .val_handle = &g_mouse_report_handle,
    },
    {
        .uuid = &g_boot_input_uuid.u,
        .access_cb = report_access,
        .arg = &g_boot_input_uuid.u,
        .descriptors = nullptr,
        .flags = BLE_GATT_CHR_F_READ | BLE_GATT_CHR_F_NOTIFY,
        .min_key_size = 0,
        .val_handle = &g_boot_handle,
    },
    {
        .uuid = &g_boot_output_uuid.u,
        .access_cb = hid_access,
        .arg = &g_boot_output_uuid.u,
        .descriptors = nullptr,
        .flags = BLE_GATT_CHR_F_READ | BLE_GATT_CHR_F_WRITE_NO_RSP,
        .min_key_size = 0,
        .val_handle = nullptr,
    },
    {
        // **The same UUID and another direction** (0.190.191): the report of a keyboard goes in (input) and the lights go out (output),
        // and a host that speaks the report protocol writes them here; the one there was was the boot one, and this is the real one (docs/50).
        .uuid = &g_report_uuid.u,
        .access_cb = hid_access,
        .arg = &g_report_uuid.u,
        .descriptors = kOutputReportDescriptors,
        .flags = BLE_GATT_CHR_F_READ | BLE_GATT_CHR_F_WRITE_NO_RSP,
        .min_key_size = 0,
        .val_handle = nullptr,
    },
    {
        .uuid = &g_control_point_uuid.u,
        .access_cb = hid_access,
        .arg = &g_control_point_uuid.u,
        .descriptors = nullptr,
        .flags = BLE_GATT_CHR_F_WRITE_NO_RSP,
        .min_key_size = 0,
        .val_handle = nullptr,
    },
    {
        .uuid = &g_protocol_mode_uuid.u,
        .access_cb = hid_access,
        .arg = &g_protocol_mode_uuid.u,
        .descriptors = nullptr,
        .flags = BLE_GATT_CHR_F_READ | BLE_GATT_CHR_F_WRITE_NO_RSP,
        .min_key_size = 0,
        .val_handle = nullptr,
    },
    {},
};

// **The battery level, which only answers if the switch is open**: a phone that reads it while it is off gets zero, which is what
// that switch means (docs/50).
int battery_access(uint16_t conn_handle, uint16_t attr_handle, struct ble_gatt_access_ctxt* ctxt, void* arg) {
  (void)conn_handle;
  (void)attr_handle;
  (void)arg;
  if (ctxt->op != BLE_GATT_ACCESS_OP_READ_CHR) return BLE_ATT_ERR_UNLIKELY;
  const uint8_t level = g_battery_on ? g_battery_level : 0;
  const int rc = os_mbuf_append(ctxt->om, &level, sizeof level);
  return (rc == 0) ? 0 : BLE_ATT_ERR_INSUFFICIENT_RES;
}

// **What the phone writes through the console port** (0.196.0): the radio does not know what a command is; it copies the bytes and gives
// them to the system, which is the one with the shell. With the switch closed nothing is accepted, and that is what keeps the shell from
// being left exposed when nobody has opened it (docs/30, docs/50).
int console_rx_access(uint16_t conn_handle, uint16_t attr_handle, struct ble_gatt_access_ctxt* ctxt, void* arg) {
  (void)conn_handle;
  (void)attr_handle;
  (void)arg;
  if (ctxt->op != BLE_GATT_ACCESS_OP_WRITE_CHR) return BLE_ATT_ERR_UNLIKELY;
  if (!g_console_on || g_console_sink == nullptr) {
    // **Una escriptura refusada es diu** (0.200.6): the terminal shows a write that failed and nobody knows whether the bytes
    // arrived at all; this line is the one that says the thread is there and that what is missing is `bt dev console on` (docs/50).
    hal::logf(pal::kLogWarn, "BT", "a write came for the console and it is off: `bt dev console on`");
    return BLE_ATT_ERR_WRITE_NOT_PERMITTED;
  }
  // **A write towards the console is short and has to be sayable whole**: the ATT MTU of a paired phone is a couple of hundred bytes,
  // and what would not fit is refused instead of being cut in half (docs/50).
  uint8_t bytes[256];
  const uint16_t len = OS_MBUF_PKTLEN(ctxt->om);
  if (len == 0) return 0;
  if (len > sizeof bytes) return BLE_ATT_ERR_INVALID_ATTR_VALUE_LEN;
  if (os_mbuf_copydata(ctxt->om, 0, len, bytes) != 0) return BLE_ATT_ERR_UNLIKELY;
  if (g_console_sink != nullptr) g_console_sink(bytes, len);
  return 0;
}

// **The characteristic the answers come out of is neither read nor written**: it is a notification and nothing else, but NimBLE **wants**
// an `access_cb` on every characteristic even if it never calls it —`ble_gatts_chr_is_sane` refuses the whole table with `EINVAL` (3) if
// one is missing, which is what the board said on the first start— (docs/50).
int console_tx_access(uint16_t conn_handle, uint16_t attr_handle, struct ble_gatt_access_ctxt* ctxt, void* arg) {
  (void)conn_handle;
  (void)attr_handle;
  (void)ctxt;
  (void)arg;
  return BLE_ATT_ERR_READ_NOT_PERMITTED;
}

const struct ble_gatt_chr_def kBatteryCharacteristics[] = {
    {
        .uuid = &g_battery_level_uuid.u,
        .access_cb = battery_access,
        .arg = &g_battery_level_uuid.u,
        .descriptors = nullptr,
        .flags = BLE_GATT_CHR_F_READ | BLE_GATT_CHR_F_NOTIFY,
        .min_key_size = 0,
        .val_handle = &g_battery_value_handle,
    },
    {},
};

const struct ble_gatt_chr_def kConsoleCharacteristics[] = {
    {
        .uuid = &g_console_rx_uuid.u,
        .access_cb = console_rx_access,
        .arg = &g_console_rx_uuid.u,
        .descriptors = nullptr,
        // **And only for whoever has paired with it** (0.200.10): this characteristic is the shell of the system, so writing to it is
        // writing commands. Until today it was opened with `bt dev console on` and it was within reach of anybody who connected; now that the console
        // lives on as standard, that would be a door open to the pavement. `WRITE_ENC` means an encrypted link, which is what there is when
        // the other side has paired, and `min_key_size` 16 asks for it with the longest key the Bluetooth has (docs/50).
        .flags = BLE_GATT_CHR_F_WRITE | BLE_GATT_CHR_F_WRITE_NO_RSP | BLE_GATT_CHR_F_WRITE_ENC,
        .min_key_size = 16,
        .val_handle = nullptr,
    },
    {
        .uuid = &g_console_tx_uuid.u,
        .access_cb = console_tx_access,
        .arg = &g_console_tx_uuid.u,
        .descriptors = nullptr,
        .flags = BLE_GATT_CHR_F_NOTIFY,
        .min_key_size = 0,
        .val_handle = &g_console_tx_handle,
    },
    {},
};

const struct ble_gatt_svc_def kGattServices[] = {
    {
        .type = BLE_GATT_SVC_TYPE_PRIMARY,
        .uuid = &g_hid_service_uuid.u,
        .includes = nullptr,
        .characteristics = kHidCharacteristics,
    },
    // **The two services are in the table always and the switch is what makes them answer** (0.196.0): a service added after the host has
    // started is refused by NimBLE (`ble_gatts_mutable` is false), so what can be chosen is not that they are there but what they do
    // (docs/50).
    {
        .type = BLE_GATT_SVC_TYPE_PRIMARY,
        .uuid = &g_battery_service_uuid.u,
        .includes = nullptr,
        .characteristics = kBatteryCharacteristics,
    },
    {
        .type = BLE_GATT_SVC_TYPE_PRIMARY,
        .uuid = &g_console_service_uuid.u,
        .includes = nullptr,
        .characteristics = kConsoleCharacteristics,
    },
    {},
};

void advertise();

int gap_event(struct ble_gap_event* event, void* arg) {
  (void)arg;
  switch (event->type) {
    case BLE_GAP_EVENT_CONNECT:
      if (event->connect.status == 0) {
        g_connection = event->connect.conn_handle;
        g_said_nowhere_to_go = false;
        g_said_one_went_out = false;
        // **With which parameters it has come** (0.190.211): the interval, the latency and the supervision timeout are the three numbers a
        // person never sees and that decide whether a link lives, so they are said when it arrives and not when it has already left (docs/50).
        struct ble_gap_conn_desc desc;
        if (ble_gap_conn_find(event->connect.conn_handle, &desc) == 0) {
          hal::logf(pal::kLogInfo, "BT", "a device is connected: every %u.%02u ms, latency %u, timeout %u ms",
                    static_cast<unsigned>(desc.conn_itvl * 125 / 100 / 10),
                    static_cast<unsigned>((desc.conn_itvl * 125 / 100) % 10), static_cast<unsigned>(desc.conn_latency),
                    static_cast<unsigned>(desc.supervision_timeout * 10));
        } else {
          hal::logf(pal::kLogInfo, "BT", "a device is connected: the keyboard has someone to write to");
        }
        // **And the memory the radio has left, at the moment it needs it** (0.191.4, the owner: `E BLE_INIT: Malloc failed` just
        // after reading the map): the controller asks for its ACL buffers **internally and with DMA** when it has to transmit, and if
        // there are none what is seen is a line that says neither the size nor the why. These four numbers are the ones that say it: what counts
        // is not the total but **the biggest block**, and even more the biggest one that is DMA (docs/50, docs/75).
        hal::logf(pal::kLogInfo, "BT",
                  "internal memory: %u B free (%u B in the biggest block), of the DMA ones %u B free (%u B in one block)",
                  static_cast<unsigned>(heap_caps_get_free_size(MALLOC_CAP_INTERNAL)),
                  static_cast<unsigned>(heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL)),
                  static_cast<unsigned>(heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_DMA)),
                  static_cast<unsigned>(heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL | MALLOC_CAP_DMA)));
      } else {
        hal::logf(pal::kLogWarn, "BT", "the connection did not happen (%d)", event->connect.status);
        advertise();
      }
      return 0;
    case BLE_GAP_EVENT_DISCONNECT:
      g_connection = BLE_HS_CONN_HANDLE_NONE;
      g_report_subscribed = false;
      g_mouse_subscribed = false;
      g_said_nowhere_to_go = false;
      g_said_one_went_out = false;
      // **Why it has gone away** (0.190.211): a link that falls on its own leaves a reason in the event and we were throwing it away, so
      // the log said «the device went away» and that is it. `0x08` is a timeout, `0x13` the other side ending it, `0x3D`/`0x3E` are MIC
      // failures (a bond that does not match) i `0x16`/`0x05` are the host refusing the parameters or the security (docs/50).
      hal::logf(pal::kLogWarn, "BT", "the device went away (%d): the keyboard is being offered again",
                static_cast<int>(event->disconnect.reason));
      advertise();
      return 0;
    // **The moment the other device starts listening** (0.190.208): the host writes the CCCD of each input report it wants,
    // and this is the only way to know which one it chose —which is what decides whether a mouse report has anywhere to go—. It is
    // said in the log because it is the line that tells a person «connected» from «connected and heard» (docs/50).
    case BLE_GAP_EVENT_SUBSCRIBE: {
      const bool on = event->subscribe.cur_notify != 0;
      // **And the two new notifications** (0.196.0): a level that nobody asked for is a packet nobody reads, so the CCCD is the
      // one that says whether the phone listens to the battery and the console (docs/50).
      if (event->subscribe.attr_handle == g_battery_value_handle && g_battery_value_handle != 0) {
        g_battery_subscribed = on;
        hal::logf(pal::kLogInfo, "BT", "the other side %s the battery level", on ? "asked for" : "left");
      } else if (event->subscribe.attr_handle == g_console_tx_handle && g_console_tx_handle != 0) {
        g_console_subscribed = on;
        hal::logf(pal::kLogInfo, "BT", "the other side %s the console", on ? "asked for" : "left");
      } else if (event->subscribe.attr_handle == g_report_handle) {
        g_report_subscribed = on;
        hal::logf(pal::kLogInfo, "BT", "the other side %s the keyboard report", on ? "asked for" : "left");
      } else if (event->subscribe.attr_handle == g_mouse_report_handle) {
        g_mouse_subscribed = on;
        hal::logf(pal::kLogInfo, "BT", "the other side %s the mouse report", on ? "asked for" : "left");
      }
      // **A new subscription starts the two sentences again**: the lines say what happened on *this* link, so what has
      // dit del vincle anterior no compta (docs/50).
      if (on) g_said_nowhere_to_go = false;
      return 0;
    }
    case BLE_GAP_EVENT_ADV_COMPLETE:
      advertise();
      return 0;
    case BLE_GAP_EVENT_REPEAT_PAIRING: {
      // **A device that comes back and wants to pair again**: the old bond is dropped and the new one is made, which is what a person
      // expects when the pairing went wrong on the other side (docs/50).
      struct ble_gap_conn_desc desc;
      if (ble_gap_conn_find(event->repeat_pairing.conn_handle, &desc) == 0) {
        ble_store_util_delete_peer(&desc.peer_id_addr);
      }
      return BLE_GAP_REPEAT_PAIRING_RETRY;
    }
    default:
      return 0;
  }
}

// **El paquet del teclat, muntat una vegada** (0.200.11): the payload of the advertisement and the one of its scan response, in two
// buffers that both radios below take —the one of the fifth with `ble_gap_ext_adv_set_data` and the one of the fourth with
// `ble_gap_adv_set_data`—, so the content of the announcement does not depend on how it is brought up (docs/50).
bool the_keyboard_payload(uint8_t* body, uint8_t* body_len, uint8_t* rsp, uint8_t* rsp_len) {
  struct ble_hs_adv_fields fields = {};
  fields.flags = BLE_HS_ADV_F_DISC_GEN | BLE_HS_ADV_F_BREDR_UNSUP;
  // **The appearance is what makes a phone show a keyboard and not an «unknown device»** (0x03C1): it is what says, before
  // connecting, what this is. **And it is the keyboard's even if this board is both things** (0.191.0), because the list of appearances
  // of the Bluetooth has no word for «both» and what it does above all is write (docs/50).
  fields.appearance = 0x03C1;
  fields.appearance_is_present = 1;
  // **And the HID service in the announcement**: a filtering host looks for it before it connects, and an advertisement without it is a device
  // that never shows up in the list of keyboards (docs/50).
  fields.uuids16 = &g_hid_service_uuid;
  fields.num_uuids16 = 1;
  fields.uuids16_is_complete = 1;
  // **And the service of the console, which is what the terminals look for** (0.200.6, the owner: *«I cannot manage to connect any
  // terminal»*): a phone terminal of BLE —Serial Bluetooth Terminal, nRF Connect, the ones of the Nordic UART family— **filters by
  // this UUID before connecting**, and an announcement that only carries the HID is a device its list never shows. The
  // eighteen bytes fit there with the four of the HID and the appearance (twenty-nine out of thirty-one) (docs/50).
  if (g_console_on) {
    fields.uuids128 = &g_console_service_uuid;
    fields.num_uuids128 = 1;
    fields.uuids128_is_complete = 1;
  }
  *body_len = 0;
  if (ble_hs_adv_set_fields(&fields, body, body_len, BLE_HS_ADV_MAX_SZ) != 0) return false;
  struct ble_hs_adv_fields response = {};
  response.name = reinterpret_cast<const uint8_t*>(g_name);
  response.name_len = static_cast<uint8_t>(strlen(g_name));
  response.name_is_complete = 1;
  *rsp_len = 0;
  if (ble_hs_adv_set_fields(&response, rsp, rsp_len, BLE_HS_ADV_MAX_SZ) != 0) return false;
  return true;
}

// **The twenty-five bytes of an iBeacon, made by hand** (0.200.11): `ble_ibeacon_set_adv_data` of the stack writes to the legacy announcement and here
// the packet is needed in a buffer, so what that helper does (`4C 00 02 15`, the UUID, major, minor and the power, with the flags of
// always) is done here and works for both radios (docs/50).
uint8_t the_beacon_payload(uint8_t* out) {
  uint8_t mfg[25] = {0x4C, 0x00, 0x02, 0x15};
  memcpy(mfg + 4, g_beacon_uuid, sizeof g_beacon_uuid);
  mfg[20] = static_cast<uint8_t>(g_beacon_major >> 8);
  mfg[21] = static_cast<uint8_t>(g_beacon_major & 0xFF);
  mfg[22] = static_cast<uint8_t>(g_beacon_minor >> 8);
  mfg[23] = static_cast<uint8_t>(g_beacon_minor & 0xFF);
  mfg[24] = static_cast<uint8_t>(g_beacon_power);
  struct ble_hs_adv_fields fields = {};
  fields.flags = BLE_HS_ADV_F_DISC_GEN | BLE_HS_ADV_F_BREDR_UNSUP;
  fields.mfg_data = mfg;
  fields.mfg_data_len = sizeof mfg;
  uint8_t len = 0;
  if (ble_hs_adv_set_fields(&fields, out, &len, BLE_HS_ADV_MAX_SZ) != 0) return 0;
  return len;
}

#if MYNEWT_VAL(BLE_EXT_ADV)
// ------------------------------------------------------------------------------------------------------------
// **THE RADIO OF THE FIFTH: TWO ANNOUNCEMENTS AT ONCE** (0.200.11, the owner: *«Why can bt dev beacon not live with the keyboard?»* and *«I want
// all the bt dev functions to be available by default»*)
//
// A legacy advertising (the ESP32, the fourth) there is one advertisement and the beacon takes the keyboard's turn. On a radio of the
// fifth —the ESP32-S3 of this board— the controller keeps **several advertising sets at once**, so instance 0 is the connectable
// keyboard and instance 1 the non-connectable beacon, and one asks nothing of the other. **A single instance can be legacy** (the
// legacy PDUs are the ones an old phone understands), and the keyboard's is the one that has to be: the beacon goes with an extended PDU, which is
// what most scanning apps show and what a real iBeacon detector does not look at (docs/50).
constexpr uint8_t kDeviceInstance = 0;
constexpr uint8_t kBeaconInstance = 1;

// **A content in the air, in one instance**: the payload is set first and the interval after, and a start that answers `EALREADY` is
// not an error —the same instance was already on the air with the payload that has just been replaced— (docs/50).
int put_the_payload(uint8_t instance, const uint8_t* body, uint8_t body_len, const uint8_t* rsp, uint8_t rsp_len,
                    bool connectable, bool scannable, bool legacy, uint16_t interval_ms) {
  // **The order is not free**: `ble_gap_ext_adv_set_data` refuses an instance that is not configured yet (`configured` is the first
  // thing it looks at), so first is the mode, then the address, then the two contents and at the end the air (docs/50).
  ble_gap_ext_adv_stop(instance);
  struct ble_gap_ext_adv_params params = {};
  params.connectable = connectable ? 1 : 0;
  params.scannable = scannable ? 1 : 0;
  params.legacy_pdu = legacy ? 1 : 0;
  // **Cada anunci al seu ritme**: a keyboard wants to be found in a moment —thirty milliseconds is the interval Apple asks of a HID— and
  // an iBeacon wants a hundred, which is what its specification says and what makes a detector see it (docs/50).
  params.itvl_min = BLE_GAP_ADV_ITVL_MS(interval_ms);
  params.itvl_max = BLE_GAP_ADV_ITVL_MS(interval_ms + 10);
  params.own_addr_type = g_own_addr_type;
  params.primary_phy = BLE_HCI_LE_PHY_1M;
  params.secondary_phy = BLE_HCI_LE_PHY_1M;
  params.tx_power = 127;  // the controller's own, which is what this board has always had
  const int configured = ble_gap_ext_adv_configure(instance, &params, nullptr, gap_event, nullptr);
  if (configured != 0) return configured;
  // **The address the board already uses**: a random own address the controller asks for it once per instance, and an instance without
  // an address announces nothing and says so with a code that is not the payload's (docs/50).
  ble_addr_t addr = {};
  if (g_own_addr_type != BLE_OWN_ADDR_PUBLIC && ble_hs_id_copy_addr(g_own_addr_type, addr.val, nullptr) == 0) {
    const int set = ble_gap_ext_adv_set_addr(instance, &addr);
    if (set != 0) return set;
  }
  if (body != nullptr && body_len > 0) {
    struct os_mbuf* om = ble_hs_mbuf_from_flat(body, body_len);
    if (om == nullptr) return BLE_HS_ENOMEM;
    const int rc = ble_gap_ext_adv_set_data(instance, om);
    if (rc != 0) return rc;
  }
  if (rsp != nullptr && rsp_len > 0) {
    struct os_mbuf* om = ble_hs_mbuf_from_flat(rsp, rsp_len);
    if (om == nullptr) return BLE_HS_ENOMEM;
    const int rc = ble_gap_ext_adv_rsp_set_data(instance, om);
    if (rc != 0) return rc;
  }
  return ble_gap_ext_adv_start(instance, 0, 0);
}

void advertise_the_beacon() {
  uint8_t payload[BLE_HS_ADV_MAX_SZ];
  const uint8_t len = the_beacon_payload(payload);
  if (len == 0) {
    hal::logf(pal::kLogWarn, "BT", "the beacon was not put in its advertisement");
    return;
  }
  const int rc = put_the_payload(kBeaconInstance, payload, len, nullptr, 0, false, false, false, 100);
  if (rc != 0 && rc != BLE_HS_EALREADY) {
    hal::logf(pal::kLogWarn, "BT", "the beacon is not in the air (%d)", rc);
  }
}

void advertise() {
  if (g_started) {
    uint8_t body[BLE_HS_ADV_MAX_SZ];
    uint8_t rsp[BLE_HS_ADV_MAX_SZ];
    uint8_t body_len = 0;
    uint8_t rsp_len = 0;
    if (!the_keyboard_payload(body, &body_len, rsp, &rsp_len)) {
      hal::logf(pal::kLogWarn, "BT", "the advertisement was not taken");
    } else {
      const int rc = put_the_payload(kDeviceInstance, body, body_len, rsp, rsp_len, true, true, true, 30);
      if (rc != 0 && rc != BLE_HS_EALREADY) {
        hal::logf(pal::kLogWarn, "BT", "the keyboard is not being offered (%d)", rc);
      }
    }
  }
  // **And the beacon, which no longer takes the turn from it**: it lives in its own instance and it goes up or down on its own (docs/50).
  if (g_beacon_on) advertise_the_beacon();
}

// **The two instances, out**: the keyboard's and the beacon's, which is what a keyboard that goes down means on this radio (docs/50).
void stop_the_advertisements() {
  ble_gap_ext_adv_stop(kDeviceInstance);
  ble_gap_ext_adv_stop(kBeaconInstance);
}

#else  // !MYNEWT_VAL(BLE_EXT_ADV)

// ------------------------------------------------------------------------------------------------------------
// **LA RÀDIA DEL QUART: UN SOL ANUNCI** (the ESP32 of the ATOM and the Paper). Here the beacon and the keyboard are the same payload
// and the beacon takes the turn, so what is said in `advertise()` is the usual one (docs/50).

void advertise_the_beacon() {
  uint8_t payload[BLE_HS_ADV_MAX_SZ];
  const uint8_t len = the_beacon_payload(payload);
  if (len == 0) {
    hal::logf(pal::kLogWarn, "BT", "the beacon was not put in its advertisement");
    return;
  }
  const int set = ble_gap_adv_set_data(payload, len);
  if (set != 0) {
    hal::logf(pal::kLogWarn, "BT", "the beacon was not put in the advertisement (%d)", set);
    return;
  }
  struct ble_gap_adv_params params = {};
  params.conn_mode = BLE_GAP_CONN_MODE_NON;  // a beacon is heard and never answered
  params.disc_mode = BLE_GAP_DISC_MODE_GEN;
  const int rc = ble_gap_adv_start(g_own_addr_type, nullptr, BLE_HS_FOREVER, &params, gap_event, nullptr);
  if (rc != 0 && rc != BLE_HS_EALREADY) {
    hal::logf(pal::kLogWarn, "BT", "the beacon is not in the air (%d)", rc);
  }
}

void advertise() {
  if (g_beacon_on) {
    advertise_the_beacon();
    return;
  }
  if (!g_started) return;
  uint8_t body[BLE_HS_ADV_MAX_SZ];
  uint8_t rsp[BLE_HS_ADV_MAX_SZ];
  uint8_t body_len = 0;
  uint8_t rsp_len = 0;
  if (!the_keyboard_payload(body, &body_len, rsp, &rsp_len)) {
    hal::logf(pal::kLogWarn, "BT", "the advertisement was not taken");
    return;
  }
  int rc = ble_gap_adv_set_data(body, body_len);
  if (rc != 0) {
    hal::logf(pal::kLogWarn, "BT", "the advertisement was not taken (%d)", rc);
    return;
  }
  ble_gap_adv_rsp_set_data(rsp, rsp_len);
  struct ble_gap_adv_params params = {};
  params.conn_mode = BLE_GAP_CONN_MODE_UND;
  params.disc_mode = BLE_GAP_DISC_MODE_GEN;
  rc = ble_gap_adv_start(g_own_addr_type, nullptr, BLE_HS_FOREVER, &params, gap_event, nullptr);
  if (rc != 0 && rc != BLE_HS_EALREADY) {
    hal::logf(pal::kLogWarn, "BT", "the keyboard is not being offered (%d)", rc);
  }
}

void stop_the_advertisements() { ble_gap_adv_stop(); }

#endif  // MYNEWT_VAL(BLE_EXT_ADV)

// **The announcement, when it can be made again** (0.200.8): a service that is switched on or off changes what the advertisement carries —the
// console's UUID is only in it while the console is on—, and an announcement that was put in the air with the table of before is what makes a
// phone not show the board. **But connected it is not announced**, and asking for it while it is leaves a line that says the keyboard is not
// offered when it really is: when the phone leaves, `gap_event` puts it back (docs/50).
void refresh_the_advertisement() {
  if (g_connection != BLE_HS_CONN_HANDLE_NONE) return;
  advertise();
}

// **The change of services, said to the other side** (0.200.7, the owner: *«when devs bluetooth are activated or deactivated is the update of changed
// of notice sent over bluetooth?»*, 0.200.8): the answer was no, and not because it was not needed but because it was not there. The GATT table of this board
// **never changes** —all the services are declared when the host starts and the switch only chooses what they answer—, so no
// client has to discover anything again; what does happen is that a phone that had already discovered does not look again, and the indication
// of Service Changed (0x2A05) is the only thing the Bluetooth has to tell it. NimBLE reserves it for whoever has written the CCCD of this
// characteristic; to whoever has not written it nothing arrives and they do not need it either (docs/50).
void services_changed() {
  if (g_connection == BLE_HS_CONN_HANDLE_NONE) return;
  ble_svc_gatt_changed(0x0001, 0xFFFF);
  hal::logf(pal::kLogInfo, "BT", "the change of services is told to the other side (Service Changed)");
}

void on_sync() {
  if (ble_hs_util_ensure_addr(0) != 0) return;
  if (ble_hs_id_infer_auto(0, &g_own_addr_type) != 0) return;
  advertise();
}

void on_reset(int reason) {
  (void)reason;
  g_connection = BLE_HS_CONN_HANDLE_NONE;
  g_started = g_started;  // the host will sync again and advertise from there
}

void host_task(void* param) {
  (void)param;
  nimble_port_run();
  nimble_port_freertos_deinit();
}

// **A report goes to a characteristic and not to «the one of the report»** (0.190.204): the keyboard's eight bytes and the mouse's three are two
// subscriptions on the host's side when the board is both, so whoever sends says through which door (docs/50).
bool send_report(uint16_t handle, const uint8_t* report, uint8_t len) {
  if (g_connection == BLE_HS_CONN_HANDLE_NONE || handle == 0 || report == nullptr || len == 0) return false;
  // **Nobody receives what they have not asked for** (0.190.211): a notification on a characteristic whose CCCD is off is a protocol violation and some
  // hosts answer it by closing the link. The subscription is said by the event of the CCCD, and the one of the boot report does not count because nothing
  // is ever sent through there (docs/50).
  if (handle == g_report_handle && !g_report_subscribed) {
    if (!g_said_nowhere_to_go) {
      g_said_nowhere_to_go = true;
      hal::logf(pal::kLogInfo, "BT", "this board has something to send and the other side has not asked for the reports yet");
    }
    return false;
  }
  if (handle == g_mouse_report_handle && !g_mouse_subscribed) {
    if (!g_said_nowhere_to_go) {
      g_said_nowhere_to_go = true;
      hal::logf(pal::kLogInfo, "BT", "this board has something to send and the other side has not asked for the reports yet");
    }
    return false;
  }
  struct os_mbuf* om = ble_hs_mbuf_from_flat(report, len);
  if (om == nullptr) return false;
  const int rc = ble_gatts_notify_custom(g_connection, handle, om);
  if (rc == 0 && !g_said_one_went_out) {
    g_said_one_went_out = true;
    hal::logf(pal::kLogInfo, "BT", "the first report went out: %u bytes on 0x%04X", static_cast<unsigned>(len),
              static_cast<unsigned>(handle));
  }
  return rc == 0;
}


// --------------------------------------------------------------- the host side (0.190.188)
//
// **The same radio, the other direction** (the owner: *«We already have bluetooth HID device, let us do the Bluetooth HID Host»*). Here the board is
// the **host** and the keyboard is somebody else's. `esp_hid` has a host, and it is the one of Bluedroid, which does not fit in this chip; so what
// there is is GATT by hand, like the device: explore, connect, discover the `0x1812` service, ask for the **boot protocol** —which is what the
// report de vuit bytes de tota la vida i estalvia el parser del report map— i subscriure-s'hi (docs/30, docs/50).
//
// **NimBLE is asynchronous and the prompt is not**: the callbacks run in the host task and the person waits at the prompt, so every
// operation has a state and a wait with a ceiling, and what the callback does is what the function reads when it comes back. It is the same pact
// that `wait_quiet` has with the console (docs/30, docs/85).

const uint16_t kHidServiceUuid = 0x1812;
const uint16_t kReportCharUuid = 0x2A4D;
const uint16_t kProtocolCharUuid = 0x2A4E;
const uint16_t kCccdUuid = 0x2902;
const uint8_t kHostPeers = 8;
const int64_t kHostWaitUs = 20000;  // the grain of the wait of the prompt: twenty milliseconds

struct HostState {
  uint16_t conn = BLE_HS_CONN_HANDLE_NONE;
  uint16_t svc_start = 0;
  uint16_t svc_end = 0;
  uint16_t report = 0;
  uint16_t protocol = 0;
  uint16_t cccd = 0;
  bool scanning = false;
  bool busy = false;
  bool asked_security = false;
  int status = 0;  // zero while everything goes well, the error of NimBLE when not
  uint8_t count = 0;
  IBluetooth::Peer peers[kHostPeers];
  IBluetooth::HostSink sink = nullptr;
};

HostState g_host;

bool host_lives() { return g_host.conn != BLE_HS_CONN_HANDLE_NONE || g_host.scanning; }

void host_end_the_wait(int status) {
  g_host.status = status;
  g_host.busy = false;
}

bool host_wait(uint32_t ms) {
  const int64_t end = esp_timer_get_time() + static_cast<int64_t>(ms) * 1000;
  while (esp_timer_get_time() < end) {
    if (!g_host.busy) return g_host.status == 0;
    vTaskDelay(pdMS_TO_TICKS(10));
  }
  return false;
}

void host_write_the_cccd(uint16_t conn);

// **A bond that asks for security** (0.190.188): a keyboard that wants a bond refuses the subscription until the pairing is
// done, and what has to be done is start it and wait for the event —not try it again in a loop, which is what a host that has not
// finished understanding what it is told does (docs/50).
void host_ask_for_security(uint16_t conn, int status) {
  if (g_host.asked_security || status != BLE_ATT_ERR_INSUFFICIENT_AUTHEN) {
    host_end_the_wait(status);
    hal::logf(pal::kLogWarn, "BT", "the keyboard refused the subscription (%d)", status);
    return;
  }
  g_host.asked_security = true;
  const int rc = ble_gap_security_initiate(conn);
  if (rc != 0) {
    host_end_the_wait(rc);
    hal::logf(pal::kLogWarn, "BT", "the pairing did not even start (%d)", rc);
    return;
  }
  hal::logf(pal::kLogInfo, "BT", "the keyboard asks for a bond: pairing, and the subscription after it");
}

int host_after_the_cccd(uint16_t conn_handle, const struct ble_gatt_error* error,
                        struct ble_gatt_attr* attr, void* arg) {
  (void)conn_handle;
  (void)attr;
  (void)arg;
  if (error->status != 0) {
    host_ask_for_security(conn_handle, error->status);
    return 0;
  }
  host_end_the_wait(0);
  hal::logf(pal::kLogInfo, "BT", "the keyboard is on: its keys come to the console");
  return 0;
}

void host_write_the_cccd(uint16_t conn) {
  if (g_host.cccd == 0) {
    host_end_the_wait(BLE_HS_ENOTSUP);
    hal::logf(pal::kLogWarn, "BT", "this keyboard has no report subscription to ask for");
    return;
  }
  // **Notifications and that is it**: a write through the report only makes sense towards a keyboard (the LEDs), and that is another job.
  const uint8_t notify[2] = {0x01, 0x00};
  const int rc = ble_gattc_write_flat(conn, g_host.cccd, notify, sizeof notify, host_after_the_cccd, nullptr);
  if (rc != 0) {
    host_end_the_wait(rc);
    hal::logf(pal::kLogWarn, "BT", "the subscription did not go out (%d)", rc);
  }
}

int host_after_the_protocol(uint16_t conn_handle, const struct ble_gatt_error* error,
                            struct ble_gatt_attr* attr, void* arg) {
  (void)attr;
  (void)arg;
  if (error->status != 0) {
    // **The boot protocol is a wish, not a duty**: a keyboard that does not take it still sends reports, so the
    // subscription is tried all the same and what arrives is translated as well as possible (docs/50).
    hal::logf(pal::kLogInfo, "BT", "this keyboard does not take the boot protocol (%d): its reports come as they are",
              error->status);
  }
  host_write_the_cccd(conn_handle);
  return 0;
}

void host_write_the_protocol(uint16_t conn) {
  if (g_host.protocol == 0) {
    host_write_the_cccd(conn);
    return;
  }
  const uint8_t boot = 0x00;
  const int rc = ble_gattc_write_flat(conn, g_host.protocol, &boot, 1, host_after_the_protocol, nullptr);
  if (rc != 0) {
    hal::logf(pal::kLogInfo, "BT", "the boot protocol did not go out (%d): its reports come as they are", rc);
    host_write_the_cccd(conn);
  }
}

int host_dsc_seen(uint16_t conn_handle, const struct ble_gatt_error* error, uint16_t chr_val_handle,
                  const struct ble_gatt_dsc* dsc, void* arg) {
  (void)chr_val_handle;
  (void)arg;
  if (error->status == BLE_HS_EDONE) {
    host_write_the_protocol(conn_handle);
    return 0;
  }
  if (error->status != 0 || dsc == nullptr) return 0;
  if (ble_uuid_u16(&dsc->uuid.u) == kCccdUuid) g_host.cccd = dsc->handle;
  return 0;
}

int host_chr_seen(uint16_t conn_handle, const struct ble_gatt_error* error, const struct ble_gatt_chr* chr, void* arg) {
  (void)arg;
  if (error->status == BLE_HS_EDONE) {
    if (g_host.report == 0) {
      host_end_the_wait(BLE_HS_ENOTSUP);
      hal::logf(pal::kLogWarn, "BT", "the HID service of this keyboard has no report");
      return 0;
    }
    // **The descriptor of the subscription**: it is what says to which handle the `01 00` of the notifications is written, and it is not always
    // the one after the value (docs/50).
    const int rc = ble_gattc_disc_all_dscs(conn_handle, g_host.report, g_host.svc_end, host_dsc_seen, nullptr);
    if (rc != 0) {
      host_end_the_wait(rc);
      hal::logf(pal::kLogWarn, "BT", "the descriptors of the report did not come (%d)", rc);
    }
    return 0;
  }
  if (error->status != 0 || chr == nullptr) return 0;
  const uint16_t which = ble_uuid_u16(&chr->uuid.u);
  if (which == kReportCharUuid && g_host.report == 0) g_host.report = chr->val_handle;
  if (which == kProtocolCharUuid && g_host.protocol == 0) g_host.protocol = chr->val_handle;
  return 0;
}

int host_service_seen(uint16_t conn_handle, const struct ble_gatt_error* error, const struct ble_gatt_svc* service,
                      void* arg) {
  (void)arg;
  if (error->status == BLE_HS_EDONE) {
    if (g_host.svc_end == 0) {
      host_end_the_wait(BLE_HS_ENOTSUP);
      hal::logf(pal::kLogWarn, "BT", "this device is not a keyboard: it has no HID service");
      return 0;
    }
    const int rc = ble_gattc_disc_all_chrs(conn_handle, g_host.svc_start, g_host.svc_end, host_chr_seen, nullptr);
    if (rc != 0) {
      host_end_the_wait(rc);
      hal::logf(pal::kLogWarn, "BT", "the characteristics of the keyboard did not come (%d)", rc);
    }
    return 0;
  }
  if (error->status != 0 || service == nullptr) return 0;
  if (ble_uuid_u16(&service->uuid.u) != kHidServiceUuid) return 0;
  g_host.svc_start = service->start_handle;
  g_host.svc_end = service->end_handle;
  return 0;
}

void host_begin_the_service(uint16_t conn) {
  g_host.svc_start = 0;
  g_host.svc_end = 0;
  g_host.report = 0;
  g_host.protocol = 0;
  g_host.cccd = 0;
  const int rc = ble_gattc_disc_all_svcs(conn, host_service_seen, nullptr);
  if (rc != 0) {
    host_end_the_wait(rc);
    hal::logf(pal::kLogWarn, "BT", "the services of the keyboard did not come (%d)", rc);
  }
}

// **What the announcement carries** (0.190.188): the name and the service are in the advertisement and not behind a connection, so
// the list of the prompt says who is who before tying itself to anybody; what does not carry a name stays with the address and that is it (docs/50).
// **The name arrives in a second event, and that is what this function has to know** (0.190.189): an advertisement carries what fits in
// thirty-one bytes and the name usually does not fit, so the scanner asks (`SCAN_REQ`) and the device answers in a **scan response**,
// which is another `BLE_GAP_EVENT_DISC` with the same address and other fields. What there was threw away every address already seen, so
// the list came out with no name at all. Now the row is **updated** and what arrives afterwards adds what was missing.
void host_keep_peer(const struct ble_gap_disc_desc* disc) {
  if (disc == nullptr) return;
  struct ble_hs_adv_fields fields = {};
  if (disc->data == nullptr || ble_hs_adv_parse_fields(&fields, disc->data, disc->length_data) != 0) return;
  IBluetooth::Peer* peer = nullptr;
  for (uint8_t i = 0; i < g_host.count; ++i) {
    if (memcmp(g_host.peers[i].addr, disc->addr.val, 6) == 0) {
      peer = &g_host.peers[i];
      break;
    }
  }
  if (peer == nullptr) {
    if (g_host.count >= kHostPeers) return;
    peer = &g_host.peers[g_host.count++];
    memset(peer, 0, sizeof *peer);
    memcpy(peer->addr, disc->addr.val, 6);
    peer->addr_type = disc->addr.type;
  }
  // **The signal and what the manufacturer declares** (0.190.196): the RSSI comes with every report and the appearance is what the maker says
  // this thing is —a keyboard, a phone, a television—, so they are the two data that answer «what is this» when it does not say what it is called.
  peer->rssi = static_cast<int8_t>(disc->rssi);
  if (fields.appearance_is_present) peer->appearance = fields.appearance;
  if (peer->service == 0 && fields.num_uuids16 > 0) peer->service = ble_uuid_u16(&fields.uuids16[0].u);
  if (fields.name != nullptr && fields.name_len > 0) {
    const uint8_t room = (fields.name_len < sizeof peer->name - 1) ? fields.name_len : sizeof peer->name - 1;
    memcpy(peer->name, fields.name, room);
    peer->name[room] = '\0';
  }
  for (uint8_t i = 0; i < fields.num_uuids16; ++i) {
    if (ble_uuid_u16(&fields.uuids16[i].u) == kHidServiceUuid) peer->hid = true;
  }
}

int host_gap_event(struct ble_gap_event* event, void* arg);

void host_connect(uint8_t index, uint32_t ms) {
  (void)ms;
  if (index >= g_host.count) {
    g_host.busy = false;
    g_host.status = BLE_HS_ENOENT;
    return;
  }
  ble_addr_t addr = {};
  memcpy(addr.val, g_host.peers[index].addr, 6);
  addr.type = g_host.peers[index].addr_type;
  struct ble_gap_conn_params params = {};
  params.scan_itvl = 16;
  params.scan_window = 16;
  params.itvl_min = BLE_GAP_INITIAL_CONN_ITVL_MIN;
  params.itvl_max = BLE_GAP_INITIAL_CONN_ITVL_MAX;
  params.latency = 0;
  params.supervision_timeout = 0x01F4;  // five seconds: what a keyboard takes to notice
  params.min_ce_len = 0;
  params.max_ce_len = 0;
  g_host.asked_security = false;
  g_host.status = 0;
  g_host.busy = true;
  const int rc = ble_gap_connect(BLE_OWN_ADDR_PUBLIC, &addr, 10000, &params, host_gap_event, nullptr);
  if (rc != 0) {
    host_end_the_wait(rc);
    hal::logf(pal::kLogWarn, "BT", "the connection did not go out (%d)", rc);
    return;
  }
}

int host_gap_event(struct ble_gap_event* event, void* arg) {
  (void)arg;
  switch (event->type) {
    case BLE_GAP_EVENT_DISC:
      host_keep_peer(&event->disc);
      return 0;
    case BLE_GAP_EVENT_DISC_COMPLETE:
      g_host.scanning = false;
      return 0;
    case BLE_GAP_EVENT_CONNECT:
      if (event->connect.status != 0) {
        host_end_the_wait(event->connect.status);
        hal::logf(pal::kLogWarn, "BT", "the keyboard did not answer (%d)", event->connect.status);
        return 0;
      }
      g_host.conn = event->connect.conn_handle;
      hal::logf(pal::kLogInfo, "BT", "a keyboard answered: looking for its HID service");
      host_begin_the_service(g_host.conn);
      return 0;
    case BLE_GAP_EVENT_DISCONNECT:
      g_host.conn = BLE_HS_CONN_HANDLE_NONE;
      g_host.report = 0;
      g_host.protocol = 0;
      g_host.cccd = 0;
      host_end_the_wait(BLE_HS_ECONTROLLER);
      hal::logf(pal::kLogInfo, "BT", "the keyboard went away");
      return 0;
    case BLE_GAP_EVENT_NOTIFY_RX: {
      if (event->notify_rx.conn_handle != g_host.conn) return 0;
      uint8_t report[8] = {};
      uint16_t len = 0;
      if (ble_hs_mbuf_to_flat(event->notify_rx.om, report, sizeof report, &len) != 0 || len == 0) return 0;
      // **The report arrives raw and with its size**: eight bytes of modifiers and keys for a keyboard, three or four for a mouse, and
      // what they mean is the kernel's business (docs/30, docs/50).
      if (g_host.sink != nullptr) g_host.sink(report, static_cast<uint8_t>(len));
      return 0;
    }
    case BLE_GAP_EVENT_ENC_CHANGE:
      // **The bond done**: the subscription that the keyboard refused before the pairing is asked for now, and no other way round.
      if (event->enc_change.status == 0 && event->enc_change.conn_handle == g_host.conn) {
        hal::logf(pal::kLogInfo, "BT", "the keyboard is bonded: asking for the reports again");
        remember_that_it_paired();
        host_write_the_cccd(g_host.conn);
      }
      return 0;
    default:
      return 0;
  }
}


// **The radio, switched on once and for both sides** (0.190.188): the device and the host live in the same stack, so what
// `keyboard_start` did has to be able to be asked for by either of the two; what belongs to the keyboard —announcing itself— stays there and what belongs
// to the phone —exploring, connecting— in every operation. **What the stack costs is said once and here**, which is where it is paid (docs/50, docs/75).
bool g_radio_up = false;
const size_t kBtWhyCap = 128;

// **Why the radio has not come up** (0.200.63): the page that asks for the battery or the console gets a `false` and, without
// this, not even the reason it already logs; the last refusal is kept here and `IBluetooth::last_error` hands it over
// (docs/30, docs/50).
char g_bt_why[kBtWhyCap] = {0};

// **Whether the last refusal was for lack of memory** (0.200.70): `nimble_port_init` answers `ESP_FAIL` for everything, so
// the only thing that tells apart a heap that does not fit from a host that does not start is the memory there was before asking for it —and
// **the cost of the radio is measured** (29 544 B of internal memory, docs/75)—. What arrives below that number is a board
// that has to start again with an empty heap, and it is what this mark says to the kernel (docs/50, docs/75).
bool g_bt_no_memory = false;
// What the radio really costs, measured on the T5S3 with the whole kernel on top (docs/75). **Since 0.200.72 this is the reserve**:
// what rules is what this board has learned, and this number only decides the first time in the life of a board (docs/50, docs/75).
const uint32_t kRadioNeedsBytes = 29544;
// **The cost learned** (0.200.72, the owner: *«look at them and fix the radio thing»*): `the_host_start` already measured the delta of internal
// memory around the start and said it in the log and that is it; now it is saved in the store (`bt/need`), and the question «was it the
// memory?» is answered with the number of this board and not with the one of another measured by hand —which is what made a radio with no
// room and a broken radio say the same sentence— (docs/50, docs/75).
const char kNeedKey[] = "need";
uint32_t g_the_radio_cost = 0;  // 0 means it is not known yet

uint32_t read_the_cost() {
  hal::IKeyValue* store = esp32_nvs();
  if (store == nullptr) return 0;
  char text[12] = {0};
  size_t len = 0;
  if (!store->get(kMarkNamespace, kNeedKey, text, sizeof(text) - 1, len) || len == 0) return 0;
  text[len] = '\0';
  return static_cast<uint32_t>(strtoul(text, nullptr, 10));
}

void remember_the_cost(uint32_t bytes) {
  if (bytes == 0 || bytes == g_the_radio_cost) return;
  g_the_radio_cost = bytes;
  hal::IKeyValue* store = esp32_nvs();
  if (store != nullptr) {
    char text[12];
    const int written = snprintf(text, sizeof(text), "%u", static_cast<unsigned>(bytes));
    if (written > 0 && store->set(kMarkNamespace, kNeedKey, text, static_cast<size_t>(written))) store->commit();
  }
  hal::logf(pal::kLogInfo, "BT", "this board's radio needs %u B, and that is the number a refusal is judged by from now on",
            static_cast<unsigned>(bytes));
}

uint32_t the_radio_needs() {
  if (g_the_radio_cost == 0) g_the_radio_cost = read_the_cost();
  return (g_the_radio_cost != 0) ? g_the_radio_cost : kRadioNeedsBytes;
}

// The reason of a radio that did not come up, said in the log and kept for whoever asked.
void refuse_the_radio(const char* format, ...) {
  va_list args;
  va_start(args, format);
  vsnprintf(g_bt_why, sizeof(g_bt_why), format, args);
  va_end(args);
  hal::logf(pal::kLogWarn, "BT", "%s", g_bt_why);
}

// **The start of the radio, in three steps and not in one** (0.190.217): the stack of NimBLE is one and the GATT server is one, and who
// registers its services first is who gets them served. If something else registers its services (and calls `ble_gatts_start()` half way
// through its initialisation) before us, what the phone looks for is not there: the app lets out *«Discover device services failed»*.
// With the three steps, every thing goes in at its moment.
bool g_the_stack_is_up = false;
// **How much memory there was before the stack**, so that the log says what it really costs even if the host starts later
// (0.190.217): the number that matters is the one from before anything is there (docs/75).
uint32_t g_heap_before_the_stack = 0;

// 1) the stack, with nothing inside: the services of the keyboard are not there and the task of the host does not run yet.
bool the_stack_up(const char* why) {
  if (g_the_stack_is_up) return true;
  g_bt_no_memory = false;
  // **A controller that is already there is not initialised twice** (0.190.263): `esp_bt_controller_init` answers
  // `ESP_ERR_INVALID_STATE` —259— and the line that reaches a person is *«the radio did not come up (259)»*, which says nothing of
  // anything. What leaves the controller on when our stack is not there is **a `nimble_port_deinit()` that failed half way**
  // —`esp_nimble_deinit()` comes back early when `esp_nimble_hci_deinit()` says no, and then `esp_bt_controller_disable`/
  // `deinit` are never reached—: a controller that belongs to nobody is undone here and the radio is tried again, because a radio
  // that no call can switch on is worse than one that takes a second more (docs/50).
  const esp_bt_controller_status_t status = esp_bt_controller_get_status();
  if (status != ESP_BT_CONTROLLER_STATUS_IDLE) {
    (void)esp_bt_controller_disable();
    const esp_err_t taken_down = esp_bt_controller_deinit();
    hal::logf(pal::kLogWarn, "BT",
              "the controller of the radio was still up (status %d) and no stack of ours was using it: taken down (%d)",
              static_cast<int>(status), static_cast<int>(taken_down));
    if (taken_down != ESP_OK) {
      refuse_the_radio("the radio did not come up (%d): %s has nothing to use", static_cast<int>(taken_down), why);
      return false;
    }
  }
  g_heap_before_the_stack = heap_caps_get_free_size(MALLOC_CAP_INTERNAL);
  const uint32_t largest_before = heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL);
  // **And what the radio asks for, counted at the very bottom of the heap** (0.200.72): `mem count` turns the counter on and this mark says what has
  // happened between opening and closing it —a phase measurement that is not taken in by what the rest of the system asks for at the same time—. With the
  // counter off no number is said, because a zero is not a measurement (docs/75).
  const pal::HeapMark asked_from_here;
  const esp_err_t err = nimble_port_init();
  const pal::HeapAsks asked = asked_from_here.since();
  if (asked.counted) {
    hal::logf(pal::kLogInfo, "BT", "the radio asked for %u B in %u block(s) while it came up",
              static_cast<unsigned>(asked.bytes), static_cast<unsigned>(asked.blocks));
  }
  if (err != ESP_OK) {
    // **`-1` is not an error code: it is what `nimble_port_init` answers whenever the host fails** (0.190.264). Inside it, the first
    // thing the host does is ask for its work blocks (`os_msys_buf_alloc`), and when a `calloc` does not fit it **returns `ESP_FAIL`** —the
    // same `-1`— so the only thing seen from outside is a number that says nothing. What does say something is the memory that
    // was there at the moment of asking for them, and that is why it goes here (docs/50, docs/75).
    // **The number that decides is this board's** (0.200.72): the cost measured the last time it did come up, and the T5S3's
    // hand measurement only when this board has never had it up. **I el registre diu d'on surt**, perquè un llindar que ve d'una
    // another board and one that comes from this one cannot say the same sentence (docs/50, docs/75).
    const uint32_t need = the_radio_needs();
    g_bt_no_memory = (largest_before < need);
    refuse_the_radio("the radio did not come up (%d): %s has nothing to use. Internal memory before the stack: %u B free, "
                     "largest block %u B, and this radio needs %u B (%s)",
                     static_cast<int>(err), why, static_cast<unsigned>(g_heap_before_the_stack),
                     static_cast<unsigned>(largest_before), static_cast<unsigned>(need),
                     (g_the_radio_cost != 0) ? "measured on this board" : "the T5S3's measurement, nothing learned yet");
    if (err == ESP_FAIL) {
      hal::logf(pal::kLogWarn, "BT",
                "the host of NimBLE could not take its pools, or its HCI callback was already taken: on a board with the extra "
                "memory, `CONFIG_BT_NIMBLE_MEM_ALLOC_MODE_EXTERNAL` is the setting that gives them a home");
    }
    return false;
  }
  ble_hs_cfg.reset_cb = on_reset;
  ble_hs_cfg.sync_cb = on_sync;
  // **Just Works**: a keyboard has no screen to show a number on, and a pairing that asks for one is a pairing nobody finishes (docs/50).
  ble_hs_cfg.sm_io_cap = BLE_HS_IO_NO_INPUT_OUTPUT;
  ble_hs_cfg.sm_bonding = 1;
  ble_hs_cfg.sm_sc = 1;
  // **Even if it resolves addresses**: a phone pairs with the identity key as well, and a bond that only has the encryption key is a bond a
  // phone may decide it cannot keep (0.190.211). It is what a real keyboard does (docs/50).
  ble_hs_cfg.sm_our_key_dist = BLE_SM_PAIR_KEY_DIST_ENC | BLE_SM_PAIR_KEY_DIST_ID;
  ble_hs_cfg.sm_their_key_dist = BLE_SM_PAIR_KEY_DIST_ENC | BLE_SM_PAIR_KEY_DIST_ID;
  ble_svc_gap_init();
  ble_svc_gatt_init();
  // **If nobody has given it a name, the board's**: the host side can bring the radio up before a keyboard is asked for, so
  // the name has to be built here and not only in `keyboard_start` (docs/50).
  if (g_name[0] == '\0') make_the_name(g_name, sizeof g_name);
  ble_svc_gap_device_name_set(g_name);
  ble_svc_gap_device_appearance_set(0x03C1);
  ble_store_config_init();
  g_the_stack_is_up = true;
  return true;
}

// 2) the service of the keyboard, which is what makes this board able to pair as a HID.
bool the_keyboard_services() {
  const int rc = ble_gatts_count_cfg(kGattServices);
  if (rc != 0) {
    refuse_the_radio("the HID service was not counted (%d)", rc);
    return false;
  }
  if (ble_gatts_add_svcs(kGattServices) != 0) {
    refuse_the_radio("the HID service was not added");
    return false;
  }
  return true;
}

// 3) the task of the host, and from there the radio really lives (the announcement, the connections, the sync).
void the_host_start(const char* why) {
  const uint32_t before = g_heap_before_the_stack;
  nimble_port_freertos_init(host_task);
  g_radio_up = true;
  const uint32_t after = heap_caps_get_free_size(MALLOC_CAP_INTERNAL);
  hal::logf(pal::kLogInfo, "BT", "the radio is up for %s: %u B of internal memory before, %u B after (%d B spent)", why,
            static_cast<unsigned>(before), static_cast<unsigned>(after), static_cast<int>(before) - static_cast<int>(after));
  // **And what it has cost stays written** (0.200.72): the number that has just said the truth about this board is the one the next refusal
  // is judged by, so a board that does not fit knows how much it is missing and a radio that fails for another reason is not mistaken for it
  // (docs/50, docs/75).
  if (before > after) remember_the_cost(before - after);
}

bool bring_up_the_radio(const char* why) {
  if (g_radio_up) return true;
  if (!the_stack_up(why)) return false;
  if (!the_keyboard_services()) {
    nimble_port_deinit();
    g_the_stack_is_up = false;
    return false;
  }
  the_host_start(why);
  return true;
}

}  // namespace

bool Esp32Bluetooth::can_bluetooth() const { return true; }

const char* Esp32Bluetooth::last_error() const { return g_bt_why; }

bool Esp32Bluetooth::last_refusal_was_memory() const { return g_bt_no_memory; }

// **The question of the start** (0.190.203): the mark, and not the store, because the store wants the stack up.
bool Esp32Bluetooth::host_remembers() const { return this_board_has_paired(); }

bool Esp32Bluetooth::keyboard_start(const char* name) {
  if (g_started) return true;
  if (name != nullptr && name[0] != '\0') {
    strncpy(g_name, name, sizeof g_name - 1);
    g_name[sizeof g_name - 1] = '\0';
  } else if (g_name[0] == '\0') {
    make_the_name(g_name, sizeof g_name);
  }
  // **The log says what this board is and not the name of this function** (0.190.264, the owner: *«"the keyboard" maybe we are
  // confusing ourselves?»*): the door is called `keyboard_start` since all this was a keyboard and the log said the same on a board that had
  // moved on to a mouse. Since 0.191.0 the answer is always the same and does not depend on any choice (docs/50).
  if (!bring_up_the_radio("the keyboard and the mouse")) return false;
  g_started = true;
  advertise();
  hal::logf(pal::kLogInfo, "BT", "the device is up as \"%s\" (a keyboard and a mouse)", g_name);
  return true;
}

void Esp32Bluetooth::keyboard_stop() {
  if (!g_started) return;
  g_started = false;
  stop_the_advertisements();
  g_connection = BLE_HS_CONN_HANDLE_NONE;
  // **And the stack goes down only if there is nobody at the other end** (0.190.188): the host and the device live in the same stack, so
  // switching it off because the virtual keyboard is switched off would be killing a connection the person has not asked to close (docs/50).
  if (host_lives() || g_host.busy) {
    hal::logf(pal::kLogInfo, "BT", "the device is down: the radio stays up for the host");
    return;
  }
  g_radio_up = false;
  // **And the mark of the stack goes down with it** (0.190.263): before it stayed true and the next `bt on` thought the stack was already
  // there, so it skipped `nimble_port_init` and went to register services on a dead host. What was seen on the board is
  // the face of the other side of the same hole: `controller init failed` (259) on the resumption (docs/50).
  g_the_stack_is_up = false;
  nimble_port_stop();
  nimble_port_deinit();
  hal::logf(pal::kLogInfo, "BT", "the radio is down: %u B of internal memory are back",
            static_cast<unsigned>(heap_caps_get_free_size(MALLOC_CAP_INTERNAL)));
}

bool Esp32Bluetooth::keyboard_connected() const { return g_connection != BLE_HS_CONN_HANDLE_NONE; }

// **The beacon, which needs neither the map of reports nor the service of the keyboard** (0.194.0): only the stack up and twenty-five bytes in
// the announcement. What it does do is **take the turn from the keyboard**: the device side is off while the beacon lasts, because a
// legacy advertise is a single content, and `g_started` is what makes `beacon_stop()` put it back without asking anything of anybody
// (docs/50).
// **The address of this board** (0.200.11): the same six bytes the name is made of, straight from the eFuse, so it can be
// asked for before the stack has been synchronised (docs/50).
bool Esp32Bluetooth::address(uint8_t out[6]) const {
  if (out == nullptr) return false;
  return esp_read_mac(out, ESP_MAC_BT) == ESP_OK;
}

// **Two announcements at once, if this controller knows how** (0.200.11): the answer is the build's and not the board's, because it is the
// controller that counts the instances (docs/50).
bool Esp32Bluetooth::beacon_can_live_with_the_keyboard() const { return MYNEWT_VAL(BLE_EXT_ADV) != 0; }

bool Esp32Bluetooth::beacon_start(const Beacon& beacon) {
  if (!bring_up_the_radio("the beacon")) return false;
  g_beacon_on = true;
  memcpy(g_beacon_uuid, beacon.uuid, sizeof g_beacon_uuid);
  g_beacon_major = beacon.major;
  g_beacon_minor = beacon.minor;
  g_beacon_power = beacon.power;
  // **What was in the air leaves before the new announcement goes in**: two `adv_start` in a row answer `EALREADY` and what is
  // left in the air is the old one, which is worse than an error because it looks as if it had worked (docs/50).
  stop_the_advertisements();
  advertise();
  hal::logf(pal::kLogInfo, "BT",
            "the beacon is in the air: major %u, minor %u, %d dBm at one metre (the keyboard and the mouse step aside while it lasts)",
            static_cast<unsigned>(g_beacon_major), static_cast<unsigned>(g_beacon_minor),
            static_cast<int>(g_beacon_power));
  return true;
}

void Esp32Bluetooth::beacon_stop() {
  if (!g_beacon_on) return;
  g_beacon_on = false;
  stop_the_advertisements();
  // **And the keyboard comes back if it was on**: the beacon has not switched it off, it has only taken its announcement (docs/50).
  if (g_started) advertise();
  hal::logf(pal::kLogInfo, "BT", "the beacon is gone from the air");
  if (!g_started && !host_lives() && !g_host.busy) {
    // Nobody is using the radio: it goes down whole, like `keyboard_stop` does (docs/50, docs/75).
    g_radio_up = false;
    g_the_stack_is_up = false;
    nimble_port_stop();
    nimble_port_deinit();
    hal::logf(pal::kLogInfo, "BT", "the radio is down: %u B of internal memory are back",
              static_cast<unsigned>(heap_caps_get_free_size(MALLOC_CAP_INTERNAL)));
  }
}

bool Esp32Bluetooth::beacon_on() const { return g_beacon_on; }

// **The battery service** (0.196.0): opening it means that the level read is the real one and that the notifications come out; closing it
// leaves it answering zero, which is the same as saying nothing (docs/50).
bool Esp32Bluetooth::battery_on() {
  if (!bring_up_the_radio("the battery service")) return false;
  g_battery_on = true;
  refresh_the_advertisement();
  services_changed();
  hal::logf(pal::kLogInfo, "BT", "the battery service is on: level %u%%", static_cast<unsigned>(g_battery_level));
  return true;
}

void Esp32Bluetooth::battery_off() {
  if (!g_battery_on) return;
  g_battery_on = false;
  refresh_the_advertisement();
  services_changed();
  hal::logf(pal::kLogInfo, "BT", "the battery service is off: the level reads zero");
}

bool Esp32Bluetooth::battery_is_on() const { return g_battery_on; }

// **A level that has changed, towards the other side**: only when the switch is on and the other side has written its CCCD, because a
// notification to whoever is not listening is an error the phone has not asked for (docs/50).
bool Esp32Bluetooth::battery_level(uint8_t percent) {
  g_battery_level = percent;
  if (!g_battery_on || !g_battery_subscribed || g_connection == BLE_HS_CONN_HANDLE_NONE || g_battery_value_handle == 0) return false;
  struct os_mbuf* om = ble_hs_mbuf_from_flat(&percent, sizeof percent);
  if (om == nullptr) return false;
  const int rc = ble_gatts_notify_custom(g_connection, g_battery_value_handle, om);
  return rc == 0;
}

// **The console over BLE** (0.196.0, the owner: *«the same as what is seen via serial, but over ble»*): what arrives through the port is given to the system and
// what the system writes to the console comes out through the other characteristic. The mirror is put there by the kernel, because a character is not a thing
// of this file (docs/30, docs/50).
void Esp32Bluetooth::console_sink(ConsoleSink sink) { g_console_sink = sink; }

bool Esp32Bluetooth::console_on() {
  if (!bring_up_the_radio("the console")) return false;
  g_console_on = true;
  // **The announcement is made again with the console inside** (0.200.6): the advertisement is made once when the radio comes up, so
  // a service that is switched on afterwards would not be there until somebody put it in the air again (docs/50).
  refresh_the_advertisement();
  services_changed();
  hal::logf(pal::kLogInfo, "BT", "the console is on the air: write into it and its answers come back here");
  return true;
}

void Esp32Bluetooth::console_off() {
  if (!g_console_on) return;
  g_console_on = false;
  // **And on closing it, the announcement is the one without it again**, so a phone that scans stops seeing a service that no longer answers.
  refresh_the_advertisement();
  services_changed();
  hal::logf(pal::kLogInfo, "BT", "the console is off the air");
}

bool Esp32Bluetooth::console_is_on() const { return g_console_on; }

bool Esp32Bluetooth::console_send(const uint8_t* data, uint16_t len) {
  if (data == nullptr || len == 0) return false;
  if (!g_console_on || !g_console_subscribed || g_connection == BLE_HS_CONN_HANDLE_NONE || g_console_tx_handle == 0) return false;
  // **What is sent cannot come back in through the mirror**: a log line written while this notification is being made would come back here,
  // and a console that feeds on itself is a loop (docs/50).
  if (g_sending_the_console) return false;
  g_sending_the_console = true;
  // **In pieces, because the packet has a maximum**: the ATT MTU of a phone is a couple of hundred bytes and a page of the shell is more, so
  // what fits is sent and the rest is left for the next call (docs/50).
  const uint16_t piece = (len > 180) ? 180 : len;
  struct os_mbuf* om = ble_hs_mbuf_from_flat(data, piece);
  int rc = BLE_HS_ENOMEM;
  if (om != nullptr) rc = ble_gatts_notify_custom(g_connection, g_console_tx_handle, om);
  g_sending_the_console = false;
  return rc == 0;
}

// **Listened to, which is not the same as connected** (0.190.208): a report only reaches the other side once it has written the CCCD of
// the characteristic it wants, and the two can be a second apart (docs/50). **And since 0.191.0 they are asked one by one**, because the
// board publishes two and the other end can turn one on and not the other: a finger that moves a pointer wants to know about the mouse (docs/50, docs/30).
bool Esp32Bluetooth::reports_enabled() const { return g_report_subscribed || g_mouse_subscribed; }

bool Esp32Bluetooth::report_enabled(hal::IBluetooth::Report which) const {
  return (which == hal::IBluetooth::Report::kMouse) ? g_mouse_subscribed : g_report_subscribed;
}

// The door that erases the links, defined further down with `host_forget` so that both sides share it.
int forget_the_bonds();

// **Forget the other end from the band of this board** (0.191.2, the owner: *«the Mouse does not work well... it only moves vertically and horizontally...
// it looked like it was in wheel mode... and it has hung my pc»*). What has been seen at the other end is exactly a report read **one byte
// out of place**: the buttons are the ID (2, the right button always pressed), the `x` are the buttons, the `y` is the `x` and the wheel is the `y` —so a
// pointer that only walks one axis and a wheel that moves with the finger—, which is what happens when the host parses the five bytes with the map
// of **four** that it read when this board was a mouse alone. The board cannot erase the map the other end has saved; what it can
// do is stop being its link and close the connection, and that is what this door does (docs/50).
void Esp32Bluetooth::device_forget() {
  if (!g_started) return;
  // It is closed first, because the bond being erased is the one of a connection that still exists and the other end has to see it leave.
  if (g_connection != BLE_HS_CONN_HANDLE_NONE) {
    ble_gap_terminate(g_connection, BLE_ERR_REM_USER_CONN_TERM);
    g_connection = BLE_HS_CONN_HANDLE_NONE;
  }
  g_report_subscribed = false;
  g_mouse_subscribed = false;
  g_said_nowhere_to_go = false;
  g_said_one_went_out = false;
  (void)forget_the_bonds();
  forget_that_it_paired();
  advertise();
  hal::logf(pal::kLogInfo, "BT", "this board forgot the other side: remove it there too, or it keeps the map it read");
}

bool Esp32Bluetooth::keyboard_tap(uint8_t mods, uint8_t usage) {
  if (!g_started) return false;
  // **THE REPORT DOES NOT CARRY THE ID** (0.191.3, the owner: *«as soon as I pair everything goes to shit, it leaves my pc half hung»*): eight bytes
  // —modifiers, a reserved one and six keys— and that is it. In HID-over-GATT **the Report ID travels in the *Report Reference* descriptor of the
  // characteristic and not inside the value**: it is said by the same example this house copied (Zephyr, `Report ID (1)` in the map and a
  // notification with the `sizeof` of its button structure), and it is what makes a host that reads eight bytes find eight. With the
  // extra byte, the host reads `[1, mods, 0, key…]` as `[mods=1, reserved=mods, keys=[0, key…]]`: **left Ctrl pressed for
  // ever** and one key more in the set of the six —so shortcuts all over the place, which is what left the PC half hung— (docs/50).
  uint8_t report[8] = {0};
  report[0] = mods;
  report[2] = usage;
  if (!send_report(g_report_handle, report, sizeof report)) return false;
  // **And the key is let go**, or the other device sees it pressed for ever: twenty milliseconds is what a real keyboard puts there
  // (docs/50).
  vTaskDelay(pdMS_TO_TICKS(12));
  const uint8_t released[8] = {0};
  send_report(g_report_handle, released, sizeof released);
  return true;
}

// ---- the host side (0.190.188) ----

bool Esp32Bluetooth::can_host() const { return true; }

// **The radio for the host and that is it** (0.190.192): the stack comes up without offering anything, so `bt host on` does not make the
// board a keyboard of nobody. **And switching it off takes the radio down only if the device is out too**: the two halves share
// the stack and killing it for one side would be closing the other (docs/50).
bool Esp32Bluetooth::host_on() {
  const bool up = bring_up_the_radio("the host");
  if (up) g_host_wanted = true;
  return up;
}

// **Whether anybody is listening on this side**: the radio on does not mean that —the device can switch it on too—, so what
// counts is that it has been asked for and has not been switched off (docs/30).
bool Esp32Bluetooth::host_is_up() const { return g_radio_up && g_host_wanted; }

void Esp32Bluetooth::host_off() {
  g_host_wanted = false;
  if (g_host.conn != BLE_HS_CONN_HANDLE_NONE) {
    ble_gap_terminate(g_host.conn, BLE_ERR_REM_USER_CONN_TERM);
    g_host.conn = BLE_HS_CONN_HANDLE_NONE;
  }
  if (g_host.scanning) {
    ble_gap_disc_cancel();
    g_host.scanning = false;
  }
  host_end_the_wait(BLE_HS_ECONTROLLER);
  if (g_started || !g_radio_up) return;
  g_radio_up = false;
  g_the_stack_is_up = false;  // the mark goes down with the stack (0.190.263): see `keyboard_stop`
  nimble_port_stop();
  nimble_port_deinit();
  hal::logf(pal::kLogInfo, "BT", "the host is down: %u B of internal memory are back",
            static_cast<unsigned>(heap_caps_get_free_size(MALLOC_CAP_INTERNAL)));
}

// **Exploring and waiting**: the scan is NimBLE's and the waiting is the caller's, so this function does not come back until the
// controller has finished (the time they have asked of it, plus half a second of margin) and what comes back is what it has heard (docs/50).
uint8_t Esp32Bluetooth::host_scan(uint32_t ms, Peer* out, uint8_t cap) {
  if (!bring_up_the_radio("the scan")) return 0;
  g_host_wanted = true;
  g_host.count = 0;
  g_host.scanning = true;
  struct ble_gap_disc_params params = {};
  // **Sense filtre de duplicats**: with it on, the controller answers the advertisement once and the scan response —the one that
  // carries the name— never reaches this side, so the list would come out with no names (docs/50).
  params.filter_duplicates = 0;
  // **And active, which is what asks**: a passive scanner only listens and the name never comes (docs/50).
  params.passive = 0;
  const int rc = ble_gap_disc(BLE_OWN_ADDR_PUBLIC, static_cast<int32_t>(ms), &params, host_gap_event, nullptr);
  if (rc != 0) {
    g_host.scanning = false;
    hal::logf(pal::kLogWarn, "BT", "the scan did not start (%d)", rc);
    return 0;
  }
  const int64_t end = esp_timer_get_time() + (static_cast<int64_t>(ms) + 500) * 1000;
  while (g_host.scanning && esp_timer_get_time() < end) vTaskDelay(pdMS_TO_TICKS(20));
  if (g_host.scanning) {
    ble_gap_disc_cancel();
    g_host.scanning = false;
  }
  const uint8_t count = (g_host.count < cap) ? g_host.count : cap;
  if (out != nullptr) {
    for (uint8_t i = 0; i < count; ++i) out[i] = g_host.peers[i];
  }
  hal::logf(pal::kLogInfo, "BT", "%u device(s) answered in %u ms", static_cast<unsigned>(g_host.count),
            static_cast<unsigned>(ms));
  return count;
}

// **Tying itself to one of the ones that have been heard**: connect, discover the HID service, ask for the boot protocol and subscribe, and all that
// with the prompt waiting here and a ceiling of twenty seconds. What is not done is trying it again in a loop: a device that does not answer
// is a device that does not answer (docs/30, docs/50).
bool Esp32Bluetooth::host_pair(uint8_t index) {
  if (!bring_up_the_radio("the pairing")) return false;
  g_host_wanted = true;
  if (g_host.conn != BLE_HS_CONN_HANDLE_NONE) {
    ble_gap_terminate(g_host.conn, BLE_ERR_REM_USER_CONN_TERM);
    g_host.conn = BLE_HS_CONN_HANDLE_NONE;
  }
  host_connect(index, 10000);
  if (!g_host.busy) return g_host.status == 0;
  return host_wait(20000);
}

// **Coming back on its own** (0.190.191): the bonds live in the store, so what has to be done is ask it which devices there are and
// connect to the first one. It launches the link and **does not wait**: this runs at the start, and half a second of prompt cannot be spent on it; if the keyboard
// is there, its report will arrive when it arrives (docs/50).
bool Esp32Bluetooth::host_reconnect() {
  if (!bring_up_the_radio("the keyboard that was here")) return false;
  if (g_host.conn != BLE_HS_CONN_HANDLE_NONE || g_host.busy) {
    g_host_wanted = true;
    return true;
  }
  ble_addr_t bonded[kHostPeers] = {};
  int count = 0;
  // **And if the store says no, this radio has not been asked for** (0.190.203): before, this path came out leaving `g_host_wanted` true,
  // so `bt` said `host: on` without anybody having asked for it. **What is not done is taking the stack down here**: there is a test on
  // the board that this crashes —`Guru Meditation` in `ble_hs_start` with `npl_freertos_callout_is_active` and `EXCVADDR 0x0`—, because a
  // `nimble_port_deinit()` right after `nimble_port_freertos_init()` leaves the host task running with its structures
  // already freed, and the log is the witness of it (`NimBLE: Host not enabled. Dropping the packet!` every two seconds). What is done
  // is not having brought it up: `host_remembers()` is the question that saves the switching on when this board has never paired anything, and here
  // the radio stays up and in silence, which the `bt off` of the prompt takes down when the stack has finished being born (docs/50, docs/60).
  if (ble_store_util_bonded_peers(bonded, &count, kHostPeers) != 0 || count <= 0) {
    // The mark said yes and the store no: the other end has forgotten us, and the mark has to say the truth once more.
    forget_that_it_paired();
    return false;
  }
  g_host_wanted = true;
  g_host.count = 0;
  for (int i = 0; i < count && g_host.count < kHostPeers; ++i) {
    IBluetooth::Peer& peer = g_host.peers[g_host.count++];
    memset(&peer, 0, sizeof peer);
    memcpy(peer.addr, bonded[i].val, sizeof peer.addr);
    peer.addr_type = bonded[i].type;
  }
  hal::logf(pal::kLogInfo, "BT", "going back to the keyboard that was paired here (%d in the store)",
            static_cast<int>(g_host.count));
  host_connect(0, 10000);
  return true;
}

bool Esp32Bluetooth::host_connected() const { return g_host.conn != BLE_HS_CONN_HANDLE_NONE; }

uint8_t Esp32Bluetooth::keyboard_leds() const { return g_leds; }

const char* Esp32Bluetooth::device_name() const {
  static char made[32];
  if (g_name[0] != '\0') return g_name;
  make_the_name(made, sizeof made);
  return made;
}

// **The bonds are erased through the door that erases them all** (0.190.296, the owner: *«bt dev mouse on → Guru Meditation Error … LoadProhibited»*):
// `ble_store_util_delete_all(<type>, nullptr)` **does not accept a null key** — NimBLE's `ble_store_config_delete` hands the key straight to
// `ble_store_config_find_sec`, which does `ble_addr_cmp(&key_sec->peer_addr, BLE_ADDR_ANY)` and reads address zero—, and the hole only
// opens when the store **has** an entry (the loop never runs on an empty store, which is why a board without links never showed it)
// —. `ble_store_clear()` is the documented door: it erases the four types with a key at zero and returns `0`. **And since the key at zero
// means «the first one there is», the record of CCCD goes too**, which is what makes the other end subscribe again.
int forget_the_bonds() {
  int bonds = 0;
  (void)ble_store_util_count(BLE_STORE_OBJ_TYPE_PEER_SEC, &bonds);
  const int rc = ble_store_clear();
  hal::logf(pal::kLogInfo, "BT", "the bonds are gone (%d entry/entries in the store, the clear says %d)", bonds, rc);
  return bonds;
}

// **Getting rid of it**: the link, the handles and the bonds —the two ends have to forget each other, or a keyboard that is no longer wanted is a
// keyboard that calls again on every start (docs/50).
void Esp32Bluetooth::host_forget() {
  if (g_host.conn != BLE_HS_CONN_HANDLE_NONE) {
    ble_gap_terminate(g_host.conn, BLE_ERR_REM_USER_CONN_TERM);
    g_host.conn = BLE_HS_CONN_HANDLE_NONE;
  }
  g_host.count = 0;
  g_host.report = 0;
  g_host.protocol = 0;
  g_host.cccd = 0;
  // **The two bands of the bond**: the keys the keyboard keeps for us and the record this board keeps of it, so what
  // has been forgotten is the link and not half a link (docs/50). One door and not three: `forget_the_bonds()`.
  (void)forget_the_bonds();
  forget_that_it_paired();
}

void Esp32Bluetooth::host_sink(HostSink sink) { g_host.sink = sink; }

// **And the radio rules over the sleep for both sides**: a link that sleeps is not a link, so the latch of the turn has to know that
// there is a keyboard tied even if the virtual keyboard of this board is switched off (docs/50, docs/60).
// ---- what this board is, which is not chosen (0.191.0) ----
//
// **There is no mode any more** (the owner: *«and can we not announce both devices always? afterwards whether there is a keyboard or a mouse app is
// irrelevant»*): the map is the one of the two reports with their IDs, the appearance is always the keyboard's and the service is the same, so
// there is nothing to change, nothing to announce again and —what matters most— **no link to erase**. What was a mode before was, in fact, a
// problem of the host: a phone reads the map when it pairs and never reads it again (docs/50).

// **The report of the mouse, and without the ID** (0.190.259, and without the extra byte since 0.191.3): **four bytes** —buttons, x, y and the
// wheel—, which is exactly what the `esp_hid_device` example of the IDF sends with `esp_hidd_dev_input_set(dev, 0, 0, buffer, 4)` and what the
// map declares. With the ID in front the host read `[2, buttons, x, y, wheel]` as `[buttons=2, x=buttons, y=x, wheel=y]`: the right button
// pressed for ever, a pointer that only walks one axis and a wheel that moves with the finger (docs/50).
static uint8_t a_mouse_report(const uint8_t* buttons_movement_wheel, uint8_t* out) {
  memcpy(out, buttons_movement_wheel, 4);
  return 4;
}

// **Where the report of a mouse goes**: to its characteristic and that is it, because `send_report` already leaves out the one the other end has not turned on
// (docs/50).
static bool send_a_mouse_report(const uint8_t* buttons_movement_wheel) {
  uint8_t report[4];
  const uint8_t len = a_mouse_report(buttons_movement_wheel, report);
  return send_report(g_mouse_report_handle, report, len);
}

bool Esp32Bluetooth::mouse_move(int8_t dx, int8_t dy) {
  const uint8_t body[4] = {g_mouse_buttons, static_cast<uint8_t>(dx), static_cast<uint8_t>(dy), 0};
  if (!send_a_mouse_report(body)) return false;
  // **And the rest behind the movement**: a relative report is applied once, so the zero one moves nothing and what it does is leave the
  // last report the other end has **still** —a cursor that stays with the last delta in its hand is what makes a finger that stops
  // segueixi caminant en alguns amfitrions— (docs/50).
  const uint8_t still[4] = {g_mouse_buttons, 0, 0, 0};
  (void)send_a_mouse_report(still);
  return true;
}

// **And a button**, which stays pressed until it is let go: it is what a real mouse does.
bool Esp32Bluetooth::mouse_press(uint8_t buttons) {
  g_mouse_buttons = static_cast<uint8_t>(buttons & 0x07);
  const uint8_t body[4] = {g_mouse_buttons, 0, 0, 0};
  return send_a_mouse_report(body);
}

// **A click**: it is pressed, what a finger puts there is waited for and it is let go, or the other end sees a button pressed for ever (docs/50).
bool Esp32Bluetooth::mouse_click(uint8_t buttons) {
  if (!mouse_press(buttons)) return false;
  vTaskDelay(pdMS_TO_TICKS(30));
  return mouse_press(0);
}

uint8_t Esp32Bluetooth::mouse_buttons() const { return g_mouse_buttons; }

bool Esp32Bluetooth::wants_the_chip_awake() const { return g_started || g_beacon_on || host_lives(); }

#else  // nothing of the radio is in this build: the platform still answers, and says it cannot

bool Esp32Bluetooth::can_bluetooth() const { return false; }
// **And the two sides of the radio say no** (0.190.190): this band has neither the device nor the host, and a band without the
// definition of an `override` does not compile —the vtable asks for it and does not find it—, so what a board without a radio has to do is
// answer no to everything and let the kernel say it (docs/50).
bool Esp32Bluetooth::can_host() const { return false; }
uint8_t Esp32Bluetooth::host_scan(uint32_t ms, Peer* out, uint8_t cap) {
  (void)ms;
  (void)out;
  (void)cap;
  return 0;
}
bool Esp32Bluetooth::host_pair(uint8_t index) {
  (void)index;
  return false;
}
bool Esp32Bluetooth::host_connected() const { return false; }
void Esp32Bluetooth::host_forget() {}
void Esp32Bluetooth::host_sink(HostSink sink) { (void)sink; }
// **And whether this board had ever paired** (0.190.206): the mark of `bt/paired` is written by the radio, so a band
// without a radio does not have one and answers no; the vtable asks for it and without this answer the link breaks (docs/50).
bool Esp32Bluetooth::host_remembers() const { return false; }
// **And the memory that was missing, on a band without a radio** (0.200.70): there has been no attempt, so the answer is no; and
// this definition is compulsory because the vtable asks for it (docs/50).
bool Esp32Bluetooth::last_refusal_was_memory() const { return false; }
bool Esp32Bluetooth::reports_enabled() const { return false; }
bool Esp32Bluetooth::host_reconnect() { return false; }
bool Esp32Bluetooth::host_on() { return false; }
void Esp32Bluetooth::host_off() {}
bool Esp32Bluetooth::host_is_up() const { return false; }
// **And the report of each thing, asked of a board without a radio**: neither of the two is there, and the answer is the same as the one of
// `reports_enabled()` (docs/50, docs/80).
bool Esp32Bluetooth::report_enabled(hal::IBluetooth::Report which) const {
  (void)which;
  return false;
}
void Esp32Bluetooth::device_forget() {}
bool Esp32Bluetooth::mouse_move(int8_t dx, int8_t dy) {
  (void)dx;
  (void)dy;
  return false;
}
bool Esp32Bluetooth::mouse_press(uint8_t buttons) {
  (void)buttons;
  return false;
}
bool Esp32Bluetooth::mouse_click(uint8_t buttons) {
  (void)buttons;
  return false;
}
uint8_t Esp32Bluetooth::mouse_buttons() const { return 0; }
uint8_t Esp32Bluetooth::keyboard_leds() const { return 0; }
const char* Esp32Bluetooth::device_name() const { return "lunokOS"; }
bool Esp32Bluetooth::keyboard_start(const char* name) {
  (void)name;
  return false;
}
void Esp32Bluetooth::keyboard_stop() {}
bool Esp32Bluetooth::keyboard_connected() const { return false; }
bool Esp32Bluetooth::beacon_start(const Beacon& beacon) {
  (void)beacon;
  return false;
}
void Esp32Bluetooth::beacon_stop() {}
bool Esp32Bluetooth::beacon_on() const { return false; }
// **The two that the vtable asks for since 0.200.11 and that this branch did not have** (0.200.37): the address of a radio that is not in
// this build is nowhere, and two announcements at once is a thing a controller that is not there cannot do. Without the two answers
// the link of a board without a radio **breaks** —`undefined reference to hal::Esp32Bluetooth::address`— and the Koala could not be
// compiled since 0.200.11: the branch below the `#else` is the one the vtable reads on a band where `CONFIG_BT_ENABLED` is not there
// (docs/50, docs/80).
bool Esp32Bluetooth::address(uint8_t out[6]) const {
  (void)out;
  return false;
}
bool Esp32Bluetooth::beacon_can_live_with_the_keyboard() const { return false; }
bool Esp32Bluetooth::battery_on() { return false; }
void Esp32Bluetooth::battery_off() {}
bool Esp32Bluetooth::battery_is_on() const { return false; }
// **And the reason, which on a band without a radio there is not one** (0.200.63): the vtable asks for it as it asks for `address` and
// `beacon_can_live_with_the_keyboard`, and without this answer the build of the band that does not carry `CONFIG_BT_ENABLED` breaks
// the link with `undefined reference to hal::Esp32Bluetooth::last_error()` (measured on the devkit, docs/50, docs/80).
const char* Esp32Bluetooth::last_error() const { return ""; }
bool Esp32Bluetooth::battery_level(uint8_t percent) {
  (void)percent;
  return false;
}
void Esp32Bluetooth::console_sink(ConsoleSink sink) { (void)sink; }
bool Esp32Bluetooth::console_on() { return false; }
void Esp32Bluetooth::console_off() {}
bool Esp32Bluetooth::console_is_on() const { return false; }
bool Esp32Bluetooth::console_send(const uint8_t* data, uint16_t len) {
  (void)data;
  (void)len;
  return false;
}
bool Esp32Bluetooth::keyboard_tap(uint8_t mods, uint8_t usage) {
  (void)mods;
  (void)usage;
  return false;
}
bool Esp32Bluetooth::wants_the_chip_awake() const { return false; }

#endif  // CONFIG_BT_ENABLED

// The one instance of this band, asked for by every board of it: a board that has no radio in its build gets the object that says so
// instead of a null that every caller would have to remember (docs/50).
IBluetooth* esp32_bluetooth() {
  static Esp32Bluetooth bt;
  return &bt;
}

}  // namespace hal
