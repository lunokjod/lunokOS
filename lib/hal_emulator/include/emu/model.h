// What the emulated model is made of, in **one** place (docs/50, docs/85).
//
// The emulator used to answer for whatever hardware the option said; now the model decides, and the
// model is the one `--board` names. The rest of the emulator asks here instead of testing board
// names again, because two lists of what a board has are two truths and one of them ages.
#ifndef LUNOK_EMU_MODEL_H
#define LUNOK_EMU_MODEL_H

#include <stdint.h>

#include "hal/hal.h"

namespace emu {

// **What a button of the box does** (0.192.7, the owner: *«the button definitions are: Right part: RESET, POWER, SD slot; left part: BOOT, IO48
// … Always define the buttons and show them in the emulator. Even though they are buttons that are not useful to program the ESP32, they are useful to emulate
// the operation.»*). The buttons of a board are not all system keys, and the difference is hardware:
//
//   - **`kKey`**: the firmware reads it as a key (`IInput`), with its number. It is the `POWER` of the T5S3 (the `IO1_2` of the expander, which
//     the HAL calls `S3`) and the Paper's dial.
//   - **`kReset`**: the `RESET` of the box is the chip's `EN` pin. Nobody reads it: **it restarts the board**, and in the emulator it is the same
//     as a `reboot` (docs/50).
//   - **`kBoot`**: the module's `BOOT` is **GPIO0**. It is no system key —the chip looks at it on start to enter download
//     mode— but **it is a door of the nap and of the deep sleep**: in the emulator, pressing it with the board asleep wakes it, and
//     with the board awake it does nothing (docs/50, docs/60).
//   - **`kNothing`**: it is on the box and it is nothing for the firmware. The real case is **`IO48`** of the T5S3: on the manufacturer's map
//     (`H752-01`) it is **`EP_CKV`**, the panel's row clock, so no button fits there (docs/50).
enum class ButtonRole : uint8_t { kKey = 0, kReset, kBoot, kNothing };

// **A button of the box, with the name written on it** (0.192.7): the name is the word on the board —`RESET`, `POWER`, `BOOT`, `IO48`— and it
// is what the window draws, because a row of squares without a name does not say which board is being emulated.
struct Button {
  const char* name = "";
  hal::Face face = hal::Face::kRight;
  hal::Spot spot = hal::Spot::kCentre;
  ButtonRole role = ButtonRole::kNothing;
  // The index of `IInput` that it presses, or `0xFF` when it is no key of the system.
  uint8_t key = 0xFF;
};

// The buttons that a model can have (the T5S3 is the one with most: four).
constexpr uint8_t kMostButtons = 5;

struct Model {
  const char* name;      // the name it answers to, the same one `sys.board` gives
  uint32_t lights;       // 0 is a board with no light at all
  // **Whether this light is the one of the glass or one that says things** (0.192.35, the owner: *«Why is the Settings -> Battery -> Breathe while
  // charging option disabled (grey) in the emulator of the T5S3pro board!??? it is the emulator of that board! it must support the same as the
  // real hardware!»*). The T5S3 has no RGB: its only light is **the panel's white backlight LED** (GPIO11), and the board's HAL
  // says it with `ILed::role() == kBacklight`. The emulator said `kLight` for everybody, so the breathe row came out
  // grey, the dim was not there and the start effect painted the board in a colour that box cannot do (docs/50, docs/85).
  bool backlight = false;
  // **The ceiling of this light's channel** (0.192.35): it is a hardware limit and not a taste —twenty on the Matrix's panel, 255 on a
  // strip and on the PWM of a backlight— and the emulator had **the Matrix's twenty for all models**, so the backlight
  // of the T5S3 stayed at eight per cent (docs/50, docs/85).
  uint32_t led_max = 255;
  uint32_t keys;         // one button, or the Paper's three
  bool imu;              // a sensor
  bool env;              // an ambient sensor: temperature and humidity (docs/50)
  // **The Bluetooth radio in this board's build** (0.190.200): the ATOM —and the Matrix, which is the same firmware— carries it, and the
  // Paper and the T-Koala do not. There is no `kCap` for it, because a board can be a keyboard and not a host: what is asked
  // is `IBluetooth::can_bluetooth`, and here it only says whether there is a radio (docs/50, docs/85).
  bool bt;
  // **The LoRa radio** (0.192.49): the T5S3 carries a SX1262 on the SPI bus of its card slot, and it is the only board of
  // this emulator that has one. **Fake and only to listen**: the emulator's model cannot speak any real LoRa —there
  // is no chip on the other side—, and what it gives is an air with carriers and packets so that a scan page has
  // something to show. What the HAL imitates is the contract and not the thread (docs/50, docs/85).
  bool lora = false;
  // **The sky's receiver** (0.192.63): the T5S3 carries a soldered one —a `MIA-M10Q` or a `L76K`, depending on the batch— and no other board
  // of this emulator has one. Fake: the model reads no NMEA and opens no UART, and what it gives is a receiver that takes a few
  // seconds to have a position and that then walks around a place that exists, with the satellites of its horizon (docs/50, docs/85).
  bool gps = false;
  // **The camera of the model** (1.1.0): the TimerCamera-F is the only board of this emulator with a sensor, and its camera is fake
  // in the pieces a PC cannot have (the DVP, the PSRAM, the wait) and real in the one that matters here: **a JPEG goes out**. A
  // model with no camera is not a `camera` table but a table that does not exist (docs/47, docs/85).
  bool camera = false;
  // **Whether this model's chip scales the clock on its own** (0.190.227): the two ATOM do not —the owner wants them always at 240— and the Paper and the T-Koala
  // do. It is what `IPower::scales_the_clock` answers when the emulator plays this board, so that the tests can see both bands
  // (docs/50, docs/85).
  bool dfs;
  // **The screen it draws on**: the IT8951 panel of the Paper, 960x540 and four bits per pixel. The
  // ATOMs of this family have no screen at all, and an emulator of one with a glass would be a board
  // nobody can buy (docs/50, docs/85).
  bool glass;
  // **A touch panel**: the glass that a finger goes through, which on this board is a GT911 that
  // counts in the page's own frame and reports two fingers (docs/50, docs/85).
  bool touch;
  bool gauge;            // a battery it can read
  // **A coulomb counter, which is not the same as a divider** (0.192.35): the T5S3 carries a **BQ27220** that answers the
  // current, the capacities, the health and the cycles; the Paper has four ADC conversions behind a divider and can only answer a
  // voltage —its HAL leaves `battery_detail` at the interface's «no»—. The emulator answered the counter's numbers to every board with
  // `gauge`, so the fake Paper said mAh and current that the real board cannot say (docs/50, docs/85).
  bool counts_the_charge = false;
  bool slot;             // a card slot
  bool fram;             // an FRAM chip, which is non-volatile memory
  bool keeps_the_hour;   // a clock chip with a coin cell behind it
  // **The model of that chip, when there is one** (0.190.153): the registers of a PCF8563 and of a BM8563 are the same and the model
  // is not, so the name is given by the board's model and not by the code that talks to them. Empty where there is no chip (docs/50, docs/85).
  const char* clock_chip = "";
  // **The cell that the model carries soldered, in mAh** (0.190.155): the capacity of the battery, which is what a gauge counts
  // against. Zero is a board whose cell nobody has written down, and the page then says nothing about mAh (docs/50, docs/85).
  int cell_mah = 0;
  // A board that can cut its own supply: the Paper holds its power on a pin and letting it go is
  // the board stopping. The ATOMs have no hold and no way to switch themselves off between the cell
  // and the chip, so they answer no (docs/50, docs/85).
  bool powers_off;
  // **A board whose keys can wake it from a sleep that keeps the supply** (0.189.25): the Paper has a key of the RTC domain
  // wired to the dial; the ATOMs do not, and say no (docs/50, docs/85).
  bool keys_wake;
  // The memory the board really has for the system, in KB. **320** on every ESP32 of this family:
  // the chip's 520 KB of SRAM are not all heap, and 320 is what a program can use (docs/75). The
  // emulator may be told a smaller ceiling, never a bigger one: an emulator that hands out a megabyte is
  // an emulator that lies about the glass (docs/85).
  uint32_t heap_kb;
  // The **extra** memory of the board: what the chip says it has (`psram_chip_kb`) and how much of it
  // the CPU can address (`psram_kb`, which is all the system can hand out). On this family the second
  // is 4 MB even when the chip carries 8, because that is the size of the ESP32's window for external
  // RAM (docs/50, docs/75).
  uint32_t psram_chip_kb;
  uint32_t psram_kb;
  // **What the board has free at the prompt, and what its extra memory can hand out when nothing of the
  // system is in it**, in bytes, measured on the glass (docs/75). The emulator counts everything the system
  // and the apps take through `pal::extra_memory()` against these two, so the ceiling of a page and of an
  // app is the board's and not the PC's (docs/85). Zero is a home the board does not have.
  uint32_t free_heap_bytes;
  uint32_t extra_free_bytes;
  // What the board answers as the ceiling of an app (`IPlatform::heap_limit_kb`): its PSRAM on the
  // Paper, and **0 on a board that does not say**, which is the kernel's own ceiling. The emulator
  // answers this and not a number of its own (docs/75, docs/85).
  uint32_t app_limit_kb;
  // The data partition of the board, in bytes, from its own partition table: 0x0E0000 on the 4 MB
  // boards and 0xBE0000 on the Paper. It is what `fs.space` has to answer, because a directory of the
  // PC is not an answer an app can use (docs/70, docs/85).
  uint32_t disk_bytes;
  // **What the bootloader reads out of the flash before the kernel exists**, in bytes: the image this
  // board boots, as the build of the 3/11 left it (`-t size`: 2 097 008 B on the ATOM and 2 182 672 B on
  // the Paper). It is a number of the build and not of the chip, and it is here because turning the board
  // on is not free: the ROM reads the image from the SPI nor and the PSRAM test of ESP-IDF writes and
  // reads every byte the chip maps (docs/75, docs/85).
  uint32_t boot_image_bytes;
  // **The deep sleep of this board, and what it is** (0.192.4, the owner: *«Add the T5S3 board of the fucking hell to the emulator and let us stop
  // playing the idiot»*). Three questions that the model must be able to answer so that the kernel does the same as on the board and not a
  // similar version:
  //
  //   - **whether the run is a real power-off** (`deep_powers_off`): the Paper cuts the current and the clock starts it again; the T5S3
  //     does the chip's own deep sleep with the cell feeding the board, and the answer is no (docs/50).
  //   - **whether the deep sleep is a way of saving when nobody is there** (`can_sleep_on_idle`): the T5S3 goes down there anyway because it has
  //     doors to come back from; the ATOMs and the T-Koala have none (docs/50, docs/60).
  //   - **whether the panel's rest is its supply or its sleep** (`rest_is_the_supply`): on the TPS65185 of the T5S3 `rest()` lowers the rails and
  //     the next paint raises them again (`epd_poweron`), while the Paper's controller falls asleep and refuses whatever comes after
  //     (docs/50, docs/85).
  bool deep_sleep_is_a_power_off = false;
  bool sleeps_on_idle = false;
  bool rest_is_the_supply = false;
  // **Whether this board sleeps, in some way** (0.200.75, the owner: *«the m5-atom models (all of them) have neither sleep nor light nor deep enabled …
  // The system and the settings of cfg have to agree with the lack of sleep of the esp32»*): the two ATOMs say no —neither light sleep,
  // nor deep, nor the nap— and the rest say yes, which is what the real board answers with `board::sleeps()`. It is the field that decides
  // whether the capabilities of the emulator carry the two depths and whether a `sleep` can be modelled (docs/50, docs/60, docs/85).
  bool sleeps = false;
  // **The nap and the console as a door** (0.192.4): the T5S3 does no naps and its cable wakes nothing, because the console is the USB
  // of the chip itself and a light sleep stops it. The Paper does listen to the console (docs/50, docs/85).
  bool naps = true;
  bool console_wakes = true;
  // **The circle under the screen** (0.192.4): the T5S3 has a real one and the model says so without needing `--swbutton` (docs/50, docs/85).
  bool sw_button = false;
  // **A charger that knows whether there is a cable** (0.192.4): the BQ25896 holds the board with VBUS, so plugged in it **cannot have the
  // current cut** and the key of switching off must not be painted. The Paper carries no charger (docs/50, docs/85).
  bool charger = false;
  // **Whether painting is computing** (0.192.4): on the T5S3 there is no panel controller —the rows have to be gathered in the processor— and the kernel
  // asks it (`IPlatform::a_paint_is_work`) so as not to take the clock down in the middle of a paint (docs/50, docs/95).
  bool paint_is_work = false;
  // **Whether the screen is washed whole at every start** (0.192.10, the owner: *«That this model ALWAYS cleans the screen at boot with splash
  // hide (which cleans to the maximum)»*): the panel of the T5S3 keeps the ghost of what was there and the drawing of a sleep is nobody's ink, so
  // the board says it with `kCapWashAtBoot` and the boot does a `gc16` of the whole screen whatever happens. The Paper and the ATOMs
  // say no and the boot does the usual one (docs/50, docs/60, docs/85).
  bool wash_at_boot = false;
  // **Where it comes back from, in the words of this bench** (0.192.4): the board's own sentence is long and lives in the board's HAL; here what
  // is said is what this emulator really imitates (docs/50, docs/85).
  const char* wakes = "timer";
  // **The keys, as the board declares them** (0.192.6, the owner: *«the T5S3 emulator shows the buttons badly, what definition of buttons
  // does it have?»*): `keys` was the counter and that is it, and the face, the place and the kind of every key were **a fixed table of the dial of the Paper** —three
  // composite keys on the right—, so any model with a key came out with the wrong shape. What the board says is what
  // there is here: the Paper has three composite keys on the right face (`Up`, `Centre`, `Down`), the ATOM one simple one at the top, the T5S3 one
  // simple one on the right and low (the `S3` of the expander) and the T-Koala none (docs/50, docs/85).
  //
  // **And `keys_for_the_page` is what the dial moves**: the T5S3 answers no (its only button does not serve to walk a ring), and the
  // rest of the models inherit the yes of the HAL as standard. A model of three keys uses `key_spot` only for the first one and the rest come out
  // com el dial (docs/30, docs/50).
  hal::Face key_face = hal::Face::kRight;
  hal::Spot key_spot = hal::Spot::kCentre;
  hal::KeyKind key_kind = hal::KeyKind::kCompound;
  bool keys_for_the_page = true;
  // **And the buttons of the case, all of them** (0.192.7): the keys above are what the *system* reads; this is what a person can press on the board,
  // including the ones the firmware cannot use. The window draws one box per button, with its name, on the face and the spot it is really
  // on (docs/50, docs/85).
  Button buttons[kMostButtons];
  uint8_t button_count = 0;
};

// The model this emulator is.
Model model();

// The hardware of a model, by name. It is what the command line asks before the options are
// installed, because `--mem-cap` has to be checked against the board that was asked for and not
// against the one in effect (docs/85).
Model model_of(const char* name);

// Whether this emulator is that model, by the name it is written with in `platformio.ini`.
bool model_is(const char* name);

}  // namespace emu

#endif  // LUNOK_EMU_MODEL_H
