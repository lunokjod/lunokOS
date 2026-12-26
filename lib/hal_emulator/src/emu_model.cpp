// The hardware of each emulated model, and the only list of it (docs/50, docs/85).
#include <string.h>

#include "board/identity.h"
#include "emu/model.h"

namespace emu {

bool model_is(const char* name) { return strcmp(board::id(), name) == 0; }

Model model() { return model_of(board::id()); }

// **The buttons, set in one go** (0.192.7): a table per model, with the name on the case and what each one does. The face and the place are the
// real ones —the `RESET` and the `POWER` on the right, the `BOOT` and the `IO48` on the left— because the window puts them where they are and a person who
// presses them knows what they are pressing (docs/50, docs/85).
void put_a_button(Model& out, const char* name, hal::Face face, hal::Spot spot, ButtonRole role, uint8_t key) {
  if (out.button_count >= kMostButtons) return;
  Button& one = out.buttons[out.button_count++];
  one.name = name;
  one.face = face;
  one.spot = spot;
  one.role = role;
  one.key = key;
}

Model model_of(const char* name) {
  Model out = {};
  out.name = name;
  const bool paper = (name != nullptr) && strcmp(name, "m5stack-paper") == 0;
  const bool matrix = (name != nullptr) && strcmp(name, "m5stack-atom-matrix") == 0;
  const bool tkoala = (name != nullptr) && strcmp(name, "ttgo-t-koala") == 0;
  const bool timercam = (name != nullptr) && strcmp(name, "m5-timer-camera-f") == 0;
  if (timercam) {
    // **La TimerCamera-F** (1.0.20): a status LED, a cell it reads, the latch of its own supply and a clock chip with a
    // coin cell behind it. No glass, no finger, no key the firmware can read, no card slot — **and a camera since 1.1.0**:
    // the door exists now, and a model that did not have one would be a board nobody can buy (docs/47, docs/50, docs/85).
    out.lights = 1;
    out.camera = true;
    out.keys = 0;
    out.imu = false;
    out.env = false;
    // The chip's radio: this band carries NimBLE like the ATOM's, and the model says so because an app asks
    // `bt.available()` before offering a keyboard (docs/50, docs/85).
    out.bt = true;
    // It scales like every board that is not an ATOM, and it sleeps: **its deep sleep is a real shutdown**, with the clock on the
    // way back, like the Paper's and not like the T5S3's —the latch of GPIO33 is the current and the BM8563 is the door back—,
    // so the idle policy can count on it too (docs/50, docs/60, docs/85).
    out.dfs = true;
    out.deep_sleep_is_a_power_off = true;
    out.sleeps_on_idle = true;
    out.sleeps = true;
    out.wakes = "timer, clock";
    out.glass = false;
    out.touch = false;
    // **The cell behind the divider of the manufacturer, and not a coulomb counter**: the board answers a voltage and
    // nothing else, so `counts_the_charge` stays false like on the Paper (docs/50, docs/85).
    out.gauge = true;
    out.counts_the_charge = false;
    out.slot = false;
    out.fram = false;
    // **The BM8563 with the cell behind it, and the current in its hand**: the same clock chip as the Paper and the same power
    // circuit that its alarm turns back on, so `powers_off` is true: taking the latch down is switching itself off (docs/50, docs/60).
    out.keeps_the_hour = true;
    out.clock_chip = "BM8563";
    out.cell_mah = 270;
    out.powers_off = true;
    out.keys_wake = false;
    out.heap_kb = 320;
    out.psram_chip_kb = 8192;
    out.psram_kb = 4096;
    // **The heap of the ATOM and the PSRAM of the Paper**, which is the same chip and the same window: nobody has taken the numbers
    // of this board on a real board, and docs/95 has the command and this pair is changed the day they exist (docs/75, docs/85).
    out.free_heap_bytes = 338864;
    out.extra_free_bytes = 4095u * 1024u;
    out.app_limit_kb = 4096;
    out.disk_bytes = 0x160000;  // the littlefs partition of partitions.csv
    // **The image of this board, measured on 7/12**: the `firmware.bin` of the `m5-timer-camera-f-idf` environment (docs/85).
    out.boot_image_bytes = 1881840;
    return out;
  }
  if (paper) {
    // Three keys on the dial, no light, no sensor, and the extra memory the board really carries:
    // the gauge, the card slot, the FRAM and the clock chip with a coin cell behind it (docs/50).
    out.lights = 0;
    out.keys = 3;
    out.imu = false;
    // The SHT30 of this board, on the internal I2C next to the clock and the FRAM (docs/50).
    out.env = true;
    // The panel of this board, and the GT911 on top of it, on the same bus as the clock and the FRAM
    // (docs/50).
    out.glass = true;
    out.touch = true;
    // **The Paper's build carries the radio too** (0.190.201): its `sdkconfig.defaults` asks for NimBLE now, so this
    // emulator has to say the same as the board and not what it said yesterday (docs/50, docs/85).
    out.bt = true;
    // **The Paper scales the clock** (0.190.227): it is the S3 that has always scaled it, and what the owner has taken out is only from the two ATOMs.
    out.dfs = true;
    out.gauge = true;
    out.slot = true;
    out.fram = true;
    out.keeps_the_hour = true;
    out.clock_chip = "BM8563";
    // **The cell of the model**, which is what an M5Paper carries: 1150 mAh at 3,7 V, full at 4,2 V (docs/50, docs/85).
    out.cell_mah = 1150;
    out.powers_off = true;
    // **And its sleep is a real shutdown, with the clock on the way back** (0.192.4): the model says it here and does not deduce it from
    // `keeps_the_hour`, because the T5S3 also has a clock chip and its sleep is no shutdown. The rest of the panel is the sleep of its
    // controller and the cable is no door (docs/50, docs/85).
    out.deep_sleep_is_a_power_off = true;
    out.sleeps_on_idle = true;
    out.sleeps = true;
    out.wakes = "timer, clock";
    // **The dial of three keys, on the right face** (0.192.6): the same three the board declares, in the order that leaves key 0 in the
    // middle (`hal_paper`'s table, docs/50).
    out.key_face = hal::Face::kRight;
    out.key_spot = hal::Spot::kCentre;
    out.key_kind = hal::KeyKind::kCompound;
    out.keys_for_the_page = true;
    // **The dial, with the names the case carries** (0.192.7): `PWR` in the middle and the two arrows on the sides, which is the same table as
    // declara `hal_paper` (docs/50, docs/85).
    put_a_button(out, "UP", hal::Face::kRight, hal::Spot::kUp, ButtonRole::kKey, 1);
    put_a_button(out, "PWR", hal::Face::kRight, hal::Spot::kCentre, ButtonRole::kKey, 0);
    put_a_button(out, "DOWN", hal::Face::kRight, hal::Spot::kDown, ButtonRole::kKey, 2);
    // **The key of the dial wakes a sleep that holds the current** (0.189.25): GPIO38 is a pin of the RTC domain and the chip
    // can watch it while it sleeps (docs/50, docs/85).
    out.keys_wake = true;
    out.heap_kb = 320;
    // The chip has 8 MB of PSRAM and the ESP32 maps **4** of them: what the system counts is the
    // mapped region, because the other half needs the bank-switched `himem` nobody uses (docs/50,
    // docs/75).
    out.psram_chip_kb = 8192;
    out.psram_kb = 4096;
    // **The free heap the board reports at the prompt and the PSRAM it can hand out**, measured on the
    // glass on 31/10 (docs/75): the Paper pays the card, the I2C, the clock and its three keys, so it
    // has half the RAM an ATOM has, and its 8 MB of PSRAM are **4 095** usable and not 4 096 because
    // the allocator eats the region's own bookkeeping. An app that asks for the whole 4 MB dies at
    // 4 095, which is what happens on the board and not a rounded number (docs/75, docs/85).
    out.free_heap_bytes = 162728;
    out.extra_free_bytes = 4095u * 1024u;
    out.app_limit_kb = 4096;  // what the board answers as the ceiling of an app
    out.disk_bytes = 0xBE0000;  // the littlefs partition of partitions_16mb.csv
    out.boot_image_bytes = 2182672;  // the image of the paper environment, 3/11 (docs/85)
    return out;
  }
  // **The LilyGO T5 E-Paper S3 Pro** (0.192.4, the owner: *«Add the fucking T5S3 board to the emulator and let us stop acting the idiot»*): the board
  // this house has spent its nights on, and the one whose defects could not be tried anywhere but on it. What the emulator imitates is the
  // hardware the kernel talks to —a 960x540 glass of four bits with a GT911 on top, a BQ27220 that counts coulombs, a BQ25896 that knows
  // when there is a cable, a PCF8563 with a coin cell and a deep sleep with three doors— and **not its drivers**: `lib/hal_t5s3` does not run
  // here. What does run is everything on top of it, which is where the defects of the sleep and of the wash were (docs/50, docs/85).
  const bool t5s3 = (name != nullptr) && strcmp(name, "lilygo-t5s3-epaper-pro") == 0;
  if (t5s3) {
    // **One light and it is the screen's** (GPIO11 towards the `EN` of the booster): there is no RGB on this board (docs/50). **And the model says
    // it with the paper of the light and with its ceiling** (0.192.35): the HAL of the board declares it `kBacklight` and the PWM of the charger
    // goes up to 255, so the row «Breathe while charging» of Settings, the dim and the level a person chooses are there as on the
    // board. Without this the emulator of this board said its light was a strip that says things (docs/50, docs/85).
    out.lights = 1;
    out.backlight = true;
    out.led_max = 255;
    // **One key, and it is the expander's** (0.192.6): the BOOT of the module is not in the list of keys of the HAL —it is the start pin of the
    // chip— and the circle under the screen is no key, it is a feature of the case (`a_button_under_the_glass`) (docs/50).
    out.keys = 1;
    out.imu = false;
    out.env = false;
    out.bt = true;  // its `sdkconfig` carries NimBLE since 0.191.4, with the buffers of the controller reserved
    // **And the SX1262 of the rail of the LoRa** (0.192.49): the board carries it soldered and its HAL knows how to set it to listen, so
    // the emulator of this board has to announce it. What it gives is a fake air with carriers and packets (docs/50, docs/85).
    out.lora = true;
    // **And the GNSS receiver, on the same rail** (0.192.63): the `LORA_EN` of the expander switches the LoRa and the GPS on at once, and the board carries
    // one of the two modules (docs/pinmap.md of the board).
    out.gps = true;
    out.dfs = true;
    out.glass = true;  // ED047TC1, 960x540 and four bits, with no controller: the waveform is paid by the processor
    out.touch = true;  // the GT911 underneath, at 0x5D
    out.gauge = true;  // the BQ27220, which counts the coulombs and knows the mAh that are left
    out.counts_the_charge = true;  // and it is the only board of this emulator that can say it (the Paper has a divider)
    out.charger = true;  // the BQ25896: VBUS, the current that goes in and the bit that cuts the cell
    out.slot = true;
    out.fram = false;
    out.keeps_the_hour = true;
    out.clock_chip = "PCF8563";
    // **The cell of this board is three thousand mAh** (0.192.35): the number every BQ27220 counts against is the model written in its own
    // data memory, and the board arrived with **3000 mAh** in it —the vendor's model, quoted in docs/50—. The emulator said 1500, so
    // the bar and the mAh that are left were half of what the board says (docs/50, docs/85, docs/95).
    out.cell_mah = 3000;
    out.powers_off = true;
    out.keys_wake = true;
    out.heap_kb = 320;
    out.psram_chip_kb = 8192;
    // **The S3 maps all the PSRAM it carries**: eight megabytes and not the four of the Paper, which is what `heap_limit_kb` answers
    // (`heap_caps_get_total_size(MALLOC_CAP_SPIRAM)`, docs/50).
    out.psram_kb = 8192;
    // **The number measured on the board** (docs/75): the line of the owner's start, before the panel and with the radio off.
    out.free_heap_bytes = 162728;
    out.extra_free_bytes = 8191u * 1024u;  // the allocator eats its own accounting, as on the Paper
    out.app_limit_kb = 8192;
    out.disk_bytes = 0xBE0000;       // littlefs of partitions_16mb.csv, the same table as the Paper
    out.boot_image_bytes = 2510401;  // the image of this build, `-t size` (docs/85)
    // **And what this board does and the Paper does not** (0.192.4): its deep sleep is the chip's with the cell on, it takes it when there is
    // nobody, it does no naps, the cable wakes nothing, the circle of the front is there, the charger holds the board and the rest of the panel
    // is its supply (docs/50, docs/60, docs/85).
    out.deep_sleep_is_a_power_off = false;
    out.sleeps_on_idle = true;
    out.naps = false;
    out.sleeps = true;
    out.console_wakes = false;
    out.sw_button = true;
    out.rest_is_the_supply = true;
    out.paint_is_work = true;
    // **And the paper is washed whole at the start, when there is somebody** (0.192.10, refined in 0.192.37): the ED047TC1 of this board
    // keeps the ghost of its last picture —the one of a sleep included— and the boot of the board washes the whole glass with a
    // `gc16` **if the waking is a person's or a page asks for it**; a waking for an alarm does not touch the paper and the panel
    // keeps the image of the sleep (the owner: *«That this model ALWAYS cleans the screen at boot with splash hide (which cleans to the maximum)»*,
    // and then: *«Do it only in case of a waking by the user»*, docs/50, docs/85).
    out.wash_at_boot = true;
    out.wakes = "timer, clock, key and glass";
    // **The shape of that key, as the board declares it** (0.192.6, the owner: *«the T5S3 emulator shows the buttons badly»*): simple, on the
    // right face and low (the `S3` of the expander), and **it does not serve to walk a page** (docs/50).
    out.key_face = hal::Face::kRight;
    out.key_spot = hal::Spot::kDown;
    out.key_kind = hal::KeyKind::kSimple;
    out.keys_for_the_page = false;
    // **The four buttons of the case** (0.192.7, the owner: *«Right part: RESET, POWER, SD slot. Left part: BOOT, IO48»*): the SD slot is
    // not a button and has no box. Only `POWER` is a key of the system (the `IO1_2` of the expander): the `RESET` is the `EN` of the chip and
    // **restarts**, the `BOOT` is GPIO0 and nobody reads it while the board runs but **it wakes the sleep**, and the `IO48` is the `EP_CKV` of the
    // panel, so it does nothing (docs/50).
    put_a_button(out, "RESET", hal::Face::kRight, hal::Spot::kUp, ButtonRole::kReset, 0xFF);
    put_a_button(out, "POWER", hal::Face::kRight, hal::Spot::kDown, ButtonRole::kKey, 0);
    put_a_button(out, "BOOT", hal::Face::kLeft, hal::Spot::kUp, ButtonRole::kBoot, 0xFF);
    put_a_button(out, "IO48", hal::Face::kLeft, hal::Spot::kDown, ButtonRole::kNothing, 0xFF);
    return out;
  }
  // **The Android device** (26/12/2026): the fictitious board of the app that carries this emulator in
  // a phone. It is the T5S3's glass and finger —the page of 540x960 at the 4.7 inches of the system— and
  // **without a case**: no buttons and no light, so the window is the page alone. The cell is the one the
  // phone really has (docs/85), the chip is never unplugged (`--persist`) and its ink leaves nothing
  // behind (`--ink-clean`), both forced by the run when the model is this one.
  const bool android_device = (name != nullptr) && strcmp(name, "android-device") == 0;
  if (android_device) {
    out.lights = 0;
    out.keys = 0;
    out.imu = false;
    out.env = false;
    out.bt = true;
    out.lora = true;
    out.gps = true;
    out.dfs = true;
    out.glass = true;
    out.touch = true;
    out.gauge = true;
    out.counts_the_charge = true;
    out.charger = true;
    out.slot = true;
    out.fram = false;
    out.keeps_the_hour = true;
    out.clock_chip = "PCF8563";
    out.cell_mah = 3000;
    out.powers_off = true;
    out.keys_wake = false;
    out.heap_kb = 320;
    out.psram_chip_kb = 8192;
    out.psram_kb = 8192;
    out.free_heap_bytes = 162728;
    out.extra_free_bytes = 8191u * 1024u;
    out.app_limit_kb = 8192;
    // **The disk of the phone is not the twelve megabytes of a partition** (26/12/2026): the books, the apps with their pictures
    // —the tiles of the dungeon, the sprites of the tamagotchi— are more than the littlefs of the T5S3, and a model that said
    // `0xBE0000` answered **0 B free** to everything the kernel asked about the flash: the shelf of the reader could not write
    // the cache of a single cover and drew the letter of the book instead. What the phone has is its own card, so the model
    // says a disk of the size of a phone's and the free room is the phone's own, which `space()` takes from the system (docs/85).
    out.disk_bytes = 512u * 1024u * 1024u;
    out.boot_image_bytes = 2510401;
    out.deep_sleep_is_a_power_off = false;
    out.sleeps_on_idle = true;
    out.naps = false;
    out.sleeps = true;
    out.console_wakes = false;
    out.sw_button = false;
    out.rest_is_the_supply = true;
    out.paint_is_work = true;
    out.wash_at_boot = true;
    out.wakes = "timer, clock and glass";
    out.keys_for_the_page = false;
    return out;
  }
  if (tkoala) {
    // The LilyGO TTGO T-Koala: one plain green LED, a card slot and the WROVER-B's 8 MB of PSRAM of which
    // the ESP32 maps 4. No glass, no touch, no sensor, no gauge and no key: its only button is RST (docs/50).
    out.lights = 1;
    out.keys = 0;
    out.imu = false;
    out.env = false;
    out.glass = false;
    out.touch = false;
    out.bt = false;
    // The T-Koala is neither of the two ATOMs: it scales as always (0.190.227) **and it sleeps**, which is what the board answers with
    // `board::sleeps()` (0.200.75).
    out.dfs = true;
    out.sleeps = true;
    out.gauge = false;
    out.slot = true;
    out.fram = false;
    out.keeps_the_hour = false;
    out.powers_off = false;
    out.heap_kb = 320;
    out.psram_chip_kb = 8192;
    out.psram_kb = 4096;
    // **The ATOM's free heap and the Paper's mapped PSRAM**: the same chip and the same external window,
    // but nobody has taken the T-Koala's own numbers on the board yet. docs/95 has the command and this
    // pair is replaced the day they exist (docs/75, docs/85).
    out.free_heap_bytes = 338864;
    out.extra_free_bytes = 4095u * 1024u;
    out.app_limit_kb = 4096;  // what the board answers as the ceiling of an app
    out.disk_bytes = 0x160000;  // the littlefs partition of partitions.csv
    out.boot_image_bytes = 2286000;  // the image of the tkoala environment, 5/11 (docs/85)
    return out;
  }
  if (matrix) {
    // The panel of twenty-five and the sensor, one button, no cell and no slot (docs/50). **And the ceiling of its panel is twenty** (0.192.35):
    // the maker's number for a closed case, and the one the window's exposure is drawn with (docs/30, docs/85).
    out.lights = 25;
    out.led_max = 20;
    out.keys = 1;
    // **The key of the Matrix is the one of the ATOM** (0.192.6): the same simple button on the top face, because the panel of twenty-five is
    // the only thing that changes (docs/50, docs/85).
    out.key_face = hal::Face::kTop;
    out.key_spot = hal::Spot::kCentre;
    out.key_kind = hal::KeyKind::kSimple;
    out.imu = true;
    out.env = false;
    // **The Matrix is the ATOM's firmware with a panel on it**, so it carries the same radio (docs/50, docs/85).
    out.bt = true;
    // **The Matrix does not scale: always at 240** (0.190.227, the owner: *«May they always go at 240MHz»*).
    out.dfs = false;
    out.glass = false;
    out.touch = false;
    out.gauge = false;
    out.slot = false;
    out.fram = false;
    out.keeps_the_hour = false;
    out.powers_off = false;
    out.heap_kb = 320;
    out.psram_chip_kb = 0;
    out.psram_kb = 0;
    // The ATOM's free heap with the prompt and Lua in the binary (docs/75): the Matrix is the same chip
    // and the same firmware with a panel of twenty-five on it, and nobody has taken its number on its
    // own, so the ATOM's is used and docs/75 says that it is (docs/85).
    out.free_heap_bytes = 338864;
    out.extra_free_bytes = 0;  // no PSRAM on this board
    out.app_limit_kb = 0;  // the board does not say: the kernel's own ceiling, 64 KB
    out.disk_bytes = 0x0E0000;  // the littlefs partition of partitions.csv
    // The Matrix is the ATOM's chip and the ATOM's image with a panel of twenty-five in it: nobody has
    // taken its size on its own, so the ATOM's is used and docs/85 says that it is.
    out.boot_image_bytes = 2097008;  // the image of the atom environment, 3/11 (docs/85)
    return out;
  }
  // The ATOM: one light, one button, and nothing else of its own. A name that is not one of the
  // models is checked when `--board` is parsed, so this is the honest answer for an emulator built by
  // hand as well (docs/85).
  out.lights = 1;
  out.keys = 1;
  // **And its key, as the board declares it** (0.192.6): one simple key on the **top** face, which is the row under the page in the
  // window and not a dial on a side (docs/50, docs/85).
  out.key_face = hal::Face::kTop;
  out.key_spot = hal::Spot::kCentre;
  out.key_kind = hal::KeyKind::kSimple;
  out.keys_for_the_page = true;
  // **The key of the ATOM, and that is it** (0.192.7): the one button of the module, on the top face; its reset is a pin of the header and not a
  // button of the case (docs/50, docs/85).
  put_a_button(out, "BUTTON", hal::Face::kTop, hal::Spot::kCentre, ButtonRole::kKey, 0);
  out.imu = false;
  out.env = false;
  // **The ATOM's build carries the radio**: NimBLE and the HID device are in its `sdkconfig.defaults`, and this is the board the
  // keyboard and the host are written for (docs/50, docs/85).
  out.bt = true;
  // **And the ATOM Lite neither** (0.190.227): the two ATOMs always go at the top and the rest of the models scale as always.
  out.dfs = false;
  // **Ni dorm** (0.200.75): the model of this board is the one the prompt, `power.caps()` and the Battery tab of Settings read, and a
  // board that says it does not sleep must not be advertised with the two depths —the suite tries the mechanism of the sleep with the Paper and the
  // T-Koala, which is what the real boards do— (docs/50, docs/60, docs/85).
  out.glass = false;
  out.touch = false;
  out.gauge = false;
  out.slot = false;
  out.fram = false;
  out.keeps_the_hour = false;
  out.powers_off = false;
  out.heap_kb = 320;
  out.psram_chip_kb = 0;
  out.psram_kb = 0;
  out.free_heap_bytes = 338864;  // the ATOM's, measured the 30/10 (docs/75)
  out.extra_free_bytes = 0;
  out.app_limit_kb = 0;
  out.disk_bytes = 0x0E0000;
  out.boot_image_bytes = 2097008;  // the image of the atom environment, 3/11 (docs/85)
  return out;
}

}  // namespace emu
