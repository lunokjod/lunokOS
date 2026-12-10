// **The touch panel of the emulator**: a GT911 that scans by itself, hands a frame over once, and costs
// what the bus of the board costs (docs/50, docs/85).
//
// The chip is checked here and not on the board because what it has to say is arithmetic and timing: a
// frame that is taken cannot be taken twice, a finger that lands is not there until the chip scans, and
// a read is three transactions on a hundred-kilohertz bus. What the kernel makes of a frame —a tap, a
// long press, a pinch— is tried through the same panel, in the frame of the view.
#include <stddef.h>
#include <string.h>

#include <unity.h>

#include "emu/gt911.h"
#include "emu/options.h"
#include "emu/sleep.h"
#include "emu/surface.h"
#include "hal/hal.h"
#include "kernel/bar.h"
#include "kernel/hand.h"
#include "kernel/display.h"
#include "kernel/panel.h"
#include "kernel/panel_low.h"
#include "kernel/touch.h"
#include "kernel/ui.h"
#include "pal/pal.h"

namespace ui = kernel::ui;

void setUp(void) {}

void tearDown(void) {}

namespace {

bool g_booted = false;

// An emulator that is the Paper with its panel on and the factory page up: the chip counts in 540x960 and
// that is the page's own frame, so a finger lands where it looks like it lands (docs/50, docs/95 E-6).
void boot_with_a_touch_panel() {
  if (g_booted) {
    TEST_ASSERT_TRUE(kernel::touch::boot(hal::platform()));
    return;
  }
  emu::Options opts = emu::options();
  // **The board that has the panel**, and the frame it counts in: a GT911 is the Paper's and the
  // default model of the emulator is the ATOM, which has no glass to put a finger on (docs/50, docs/85).
  opts.board = "m5stack-paper";
  opts.display = true;
  opts.touch = true;
  emu::set_options(opts);
  kernel::display::boot(hal::platform());
  kernel::display::set_rotation(270);
  kernel::bar::boot(hal::platform());
  ui::boot(hal::platform(), kernel::bar::height());
  // **Where the app's view is**: the page under the bar of the system, which is where a finger of the
  // page has to land after the offset (docs/30, docs/50).
  ui::place(0, kernel::bar::height());
  ui::attach();
  // **The module of the fingers is booted by every case and not once for the file**: it keeps a queue of
  // gestures, the finger it is following and the count of the taps of a triple, and a case that inherits the
  // finger of the case before it is a case measuring that one —the lift of the long press arrived inside the
  // three taps and the triple was never counted (found red on the 8/11, docs/30).
  TEST_ASSERT_TRUE(kernel::touch::boot(hal::platform()));
  g_booted = true;
}

emu::Gt911Panel& chip() { return *emu::touch_panel(); }

// **A turn of the kernel as far as the glass is concerned**: the queue waits and the touch module reads
// a frame, which is what the kernel does once per turn (docs/30, docs/85).
void turn(uint32_t ms) {
  pal::Event event;
  pal::system().queue()->pop(event, static_cast<int32_t>(ms));
  kernel::touch::poll();
}

void wait_ms(int32_t ms) {
  pal::Event event;
  pal::system().queue()->pop(event, ms);
}

// **A turn of the kernel as the panel of the system sees it** (0.179.22): the hand is read and then the card of the
// system asks for the gestures, which is the order the kernel that does both has (docs/30).
void hand_turn(uint32_t ms) {
  turn(ms);
  kernel::panel::poll();
}

emu::MemorySurface& glass() { return *emu::memory_surface(); }

// **A drag of a finger that lands on the bar and comes down**: the way the card of the system is pulled out. It returns
// with the finger up and the turns after it done, which is when the drag reaches the queue (docs/30).
void pull_from_the_bar(uint16_t from_y, uint16_t to_y) {
  const uint16_t x = static_cast<uint16_t>(glass().width() / 2);
  TEST_ASSERT_TRUE(chip().finger_down(0, x, from_y));
  hand_turn(20);
  TEST_ASSERT_TRUE(chip().finger_move(0, x, static_cast<uint16_t>((from_y + to_y) / 2)));
  hand_turn(20);
  TEST_ASSERT_TRUE(chip().finger_move(0, x, to_y));
  hand_turn(20);
  TEST_ASSERT_TRUE(chip().finger_up(0));
  hand_turn(20);
  hand_turn(20);
}

// **A drag with one finger** from one row of the chip to another, wherever it lands, and the turns that make it a
// gesture of the queue.
void drag_on_the_glass(uint16_t from_y, uint16_t to_y) {
  const uint16_t x = static_cast<uint16_t>(glass().width() / 2);
  TEST_ASSERT_TRUE(chip().finger_down(0, x, from_y));
  hand_turn(20);
  TEST_ASSERT_TRUE(chip().finger_move(0, x, to_y));
  hand_turn(20);
  TEST_ASSERT_TRUE(chip().finger_up(0));
  hand_turn(20);
  hand_turn(20);
}

// **La mateixa tirada, amb la targeta de baix qui mira** (0.192.32): el gest es llegeix i és `panel_low` qui el demana, que és
// l'ordre que el torn del kernel té (docs/30).
void push_with_the_low_card(uint16_t from_y, uint16_t to_y) {
  const uint16_t x = static_cast<uint16_t>(glass().width() / 2);
  TEST_ASSERT_TRUE(chip().finger_down(0, x, from_y));
  turn(20);
  kernel::panel_low::poll();
  TEST_ASSERT_TRUE(chip().finger_move(0, x, static_cast<uint16_t>((from_y + to_y) / 2)));
  turn(20);
  kernel::panel_low::poll();
  TEST_ASSERT_TRUE(chip().finger_move(0, x, to_y));
  turn(20);
  kernel::panel_low::poll();
  TEST_ASSERT_TRUE(chip().finger_up(0));
  turn(20);
  kernel::panel_low::poll();
  turn(20);
  kernel::panel_low::poll();
}

// **El camí del dit no és cap gest d'aquests casos** (1.1.30): des de la 1.1.30 `touch.gesture()` diu un `move` a cada
// frame que el dit camina —la pàgina que mou el que hi ha sota el dit el llegeix— i el que aquests casos miren és el contacte:
// un lliscament és **un** gest i no un grapat de passos. O sigui que el camí es treu de la cua i el que es mira és el que ve
// darrere, que és el mateix que una pàgina que només vol el `drag` fa (docs/30, docs/90).
bool take_the_contact(kernel::touch::Gesture& out) {
  while (kernel::touch::take_gesture(out)) {
    if (out.kind == nullptr || strcmp(out.kind, "move") != 0) return true;
  }
  return false;
}

// What the app hears in its queue, in the words of the gestures it was handed (docs/30). A gesture is one word and the
// list is empty when the page heard nothing at all. **El camí del dit no hi és**: és el que fa que un lliscament es llegeixi
// com el `drag` que és i no com una corrua de `move` (1.1.30, docs/30).
void the_app_hears(char* out, size_t size) {
  out[0] = '\0';
  kernel::touch::Gesture gesture;
  while (kernel::touch::take_gesture(gesture)) {
    if (gesture.kind == nullptr || strcmp(gesture.kind, "move") == 0) continue;
    if (out[0] != '\0') strncat(out, " ", size - strlen(out) - 1);
    strncat(out, gesture.kind, size - strlen(out) - 1);
  }
}

}  // namespace

// **A read costs what it puts on the wire**: the status, the frame of the points and the zero that
// releases them, at the hundred kilohertz of this board and nine bits a byte (docs/50). Nobody on the
// glass is one transaction —the status, and no zero to write, since 0.174.4—; one finger is eight more
// bytes and two more transactions; two are sixteen.
static void test_a_read_costs_the_bus_it_uses() {
  TEST_ASSERT_EQUAL_UINT32(400, emu::Gt911Panel::read_us(0));
  TEST_ASSERT_EQUAL_UINT32(1830, emu::Gt911Panel::read_us(1));
  TEST_ASSERT_EQUAL_UINT32(2550, emu::Gt911Panel::read_us(2));
  // **Three hundred and sixty of those are the wire alone** at ninety microseconds a byte: four of them
  // for the status, and the four of the release are not paid when the chip has no frame to release.
  TEST_ASSERT_EQUAL_UINT32(360, 4 * 90);
  // The probe of the boot is the product id and the 186 bytes of configuration: seventeen milliseconds
  // on a bus this slow, which is why it happens once (docs/50).
  TEST_ASSERT_UINT32_WITHIN(200u, 17850u, emu::Gt911Panel::probe_us());
}

// **One frame per scan**: the chip hands over the frame of a scan once and the driver takes it away, so
// a second read inside the same window finds nothing while a finger is on the glass (docs/50). The
// window is made long here so that "straight away" is a fact and not a race with the clock.
static void test_the_panel_hands_over_one_frame_per_scan() {
  boot_with_a_touch_panel();
  emu::Options opts = emu::options();
  opts.touch_scan_ms = 200;
  // **The glass that has to be asked** (0.188.0): the miss and the read of a window already taken are the model's of the
  // glass with no interrupt line, because a glass that warns is not asked when it has nothing (docs/50, docs/85).
  opts.touch_interrupt = false;
  emu::set_options(opts);
  chip().reset();
  TEST_ASSERT_EQUAL_UINT32(200, chip().scan_ms());
  hal::TouchPoint frame[kernel::touch::kMaxPoints];
  TEST_ASSERT_TRUE(chip().finger_down(0, 100, 200));
  TEST_ASSERT_EQUAL_UINT8(1, chip().read(frame, kernel::touch::kMaxPoints));
  TEST_ASSERT_EQUAL_UINT16(100, frame[0].x);
  TEST_ASSERT_EQUAL_UINT16(200, frame[0].y);
  TEST_ASSERT_EQUAL_UINT32(1, chip().frames());

  // The same window again, twice: the frame was taken and the chip has not scanned since.
  TEST_ASSERT_EQUAL_UINT8(0, chip().read(frame, kernel::touch::kMaxPoints));
  TEST_ASSERT_EQUAL_UINT8(0, chip().read(frame, kernel::touch::kMaxPoints));
  TEST_ASSERT_EQUAL_UINT32(2, chip().missed());
  TEST_ASSERT_EQUAL_UINT32(1, chip().frames());

  // One scan later there is another one, and it is the same finger: this is what makes a press a press.
  wait_ms(220);
  TEST_ASSERT_EQUAL_UINT8(1, chip().read(frame, kernel::touch::kMaxPoints));
  TEST_ASSERT_EQUAL_UINT32(2, chip().frames());
  opts = emu::options();
  opts.touch_scan_ms = 0;
  opts.touch_interrupt = true;
  emu::set_options(opts);
}

// **The configuration of this unit**: two fingers and not the five the frame holds, and the contact the
// chip measured on the board, 28 and 30 (docs/95, E-6).
static void test_the_panel_reports_the_two_fingers_of_its_configuration() {
  boot_with_a_touch_panel();
  chip().reset();
  hal::TouchPoint frame[kernel::touch::kMaxPoints];
  TEST_ASSERT_EQUAL_UINT8(2, chip().max_points());
  TEST_ASSERT_EQUAL_UINT16(540, chip().width());
  TEST_ASSERT_EQUAL_UINT16(960, chip().height());

  TEST_ASSERT_TRUE(chip().finger_down(0, 10, 20));
  TEST_ASSERT_TRUE(chip().finger_down(1, 300, 400));
  TEST_ASSERT_FALSE_MESSAGE(chip().finger_down(2, 0, 0), "this panel was told to report two fingers");
  TEST_ASSERT_EQUAL_UINT8(2, chip().read(frame, kernel::touch::kMaxPoints));
  TEST_ASSERT_EQUAL_UINT16(10, frame[0].x);
  TEST_ASSERT_EQUAL_UINT16(20, frame[0].y);
  TEST_ASSERT_EQUAL_UINT16(300, frame[1].x);
  TEST_ASSERT_EQUAL_UINT16(28, frame[0].size);
  TEST_ASSERT_EQUAL_UINT16(30, frame[1].size);

  // A point that is not on the glass is not a finger, and a finger that is not down cannot move.
  TEST_ASSERT_FALSE(chip().finger_down(0, 540, 10));
  TEST_ASSERT_FALSE(chip().finger_move(1, 540, 10));
  TEST_ASSERT_TRUE(chip().finger_move(1, 320, 420));
  uint16_t x = 0;
  uint16_t y = 0;
  TEST_ASSERT_TRUE(chip().finger_at(1, x, y));
  TEST_ASSERT_EQUAL_UINT16(320, x);
  TEST_ASSERT_EQUAL_UINT16(420, y);
}

// **A finger that leaves is gone**: after a scan the chip has no frame to hand over, which is the
// "nobody is touching" a caller has to read as a finger that went up (docs/50).
static void test_a_finger_that_leaves_is_gone_after_a_scan() {
  boot_with_a_touch_panel();
  chip().reset();
  hal::TouchPoint frame[kernel::touch::kMaxPoints];
  TEST_ASSERT_TRUE(chip().finger_down(0, 50, 60));
  TEST_ASSERT_EQUAL_UINT8(1, chip().read(frame, kernel::touch::kMaxPoints));
  TEST_ASSERT_TRUE(chip().finger_up(0));
  TEST_ASSERT_FALSE_MESSAGE(chip().finger_up(0), "a finger that is not down is not lifted twice");
  wait_ms(15);
  TEST_ASSERT_EQUAL_UINT8(0, chip().read(frame, kernel::touch::kMaxPoints));
  TEST_ASSERT_EQUAL_UINT32(1, chip().frames());
  TEST_ASSERT_EQUAL_UINT8(0, chip().fingers_down());
}

// **A tap that begins and ends between two reads is still the frame of the last scan**: the chip scans the glass by
// itself and holds what it found until a read takes it, so a quick click of the window —which the emulator pours into
// the panel whole, a press and a release inside one turn of the kernel— is a press and not nothing at all (found on
// the emulator, 4/11, docs/50, docs/85).
static void test_a_tap_between_two_reads_is_still_a_frame() {
  boot_with_a_touch_panel();
  chip().reset();
  hal::TouchPoint frame[kernel::touch::kMaxPoints];
  TEST_ASSERT_TRUE(chip().finger_down(0, 30, 40));
  TEST_ASSERT_TRUE(chip().finger_up(0));
  TEST_ASSERT_EQUAL_UINT8(0, chip().fingers_down());
  TEST_ASSERT_EQUAL_UINT8(1, chip().read(frame, kernel::touch::kMaxPoints));
  TEST_ASSERT_EQUAL_UINT16(30, frame[0].x);
  TEST_ASSERT_EQUAL_UINT16(40, frame[0].y);
  TEST_ASSERT_EQUAL_UINT32(1, chip().frames());
  // **One frame and not two**: the tap was taken, and the scans that follow find nobody.
  wait_ms(15);
  TEST_ASSERT_EQUAL_UINT8(0, chip().read(frame, kernel::touch::kMaxPoints));
  wait_ms(15);
  TEST_ASSERT_EQUAL_UINT8(0, chip().read(frame, kernel::touch::kMaxPoints));
  TEST_ASSERT_EQUAL_UINT32(1, chip().frames());
}

// **A slow chip against a fast caller**: a panel that reports every forty milliseconds and a kernel
// that reads every twenty finds nothing on every other turn, which is the hardware problem this model
// exists to make visible (docs/85). The kernel must survive it, and the chip must count it.
static void test_a_panel_slower_than_the_turn_answers_nothing_half_the_time() {
  boot_with_a_touch_panel();
  emu::Options opts = emu::options();
  opts.touch_scan_ms = 40;
  // **A glass with no warning line** is the one that is asked every turn and the one that can answer nothing while a
  // finger is down (0.188.0, docs/50, docs/85).
  opts.touch_interrupt = false;
  emu::set_options(opts);
  chip().reset();
  TEST_ASSERT_EQUAL_UINT32(40, chip().scan_ms());
  hal::TouchPoint frame[kernel::touch::kMaxPoints];
  TEST_ASSERT_TRUE(chip().finger_down(0, 20, 30));
  uint8_t seen = 0;
  for (int i = 0; i < 8; ++i) {
    seen = static_cast<uint8_t>(seen + chip().read(frame, kernel::touch::kMaxPoints));
    wait_ms(20);
  }
  // Eight turns and fewer frames than that: the glass scans less often than the kernel reads, and the
  // turns that find nothing are the hardware saying nobody while the finger is there.
  TEST_ASSERT_TRUE_MESSAGE(seen < 8, "a panel that reports every forty milliseconds cannot give eight frames");
  TEST_ASSERT_TRUE(seen >= 2);
  TEST_ASSERT_TRUE(chip().missed() > 0);
  opts = emu::options();
  opts.touch_scan_ms = 0;
  opts.touch_interrupt = true;
  emu::set_options(opts);
}

// **The kernel asks the glass once per scan and not once per turn** (0.174.4): the chip scans by itself and keeps the
// frame, so a turn is not a reason to ask it —the emulator counts the reads of a window already taken as `missed`, and
// each of them is the status of the chip on the bus of the board. A finger that stays is worth a frame per scan, and the
// kernel hears it in the turn that finds it (docs/50, docs/95).
static void test_the_kernel_asks_the_glass_once_per_scan() {
  boot_with_a_touch_panel();
  emu::Options opts = emu::options();
  // **A window long enough that "straight away" is a fact** and not a race with the clock, and short enough to end
  // inside this case.
  opts.touch_scan_ms = 200;
  emu::set_options(opts);
  chip().reset();
  TEST_ASSERT_TRUE(chip().finger_down(0, 100, 200));
  // Ten turns back to back, which is what a page that draws or a loop that computes looks like to the glass.
  for (int i = 0; i < 10; ++i) kernel::touch::poll();
  TEST_ASSERT_EQUAL_UINT32(1, chip().frames());
  TEST_ASSERT_EQUAL_UINT32(0, chip().missed());
  // **And the frame is still there for the app**: the one the chip handed over is the one the kernel keeps, in the
  // view's coordinates, over the nine turns in which the chip was not asked.
  hal::TouchPoint point = {};
  TEST_ASSERT_EQUAL_UINT8(1, kernel::touch::points(&point, 1));
  // One scan later the same finger is another frame, and the kernel asks for it in the next turn.
  wait_ms(220);
  kernel::touch::poll();
  TEST_ASSERT_EQUAL_UINT32(2, chip().frames());
  TEST_ASSERT_EQUAL_UINT32(0, chip().missed());
  opts = emu::options();
  opts.touch_scan_ms = 0;
  opts.touch_interrupt = true;
  emu::set_options(opts);
}

// **Un vidre lent no parteix un swipe en contactes** (0.188.1): el ritme d'escombrat del xip és a la seva pròpia configuració
// (`0x8056`, `5 + (byte & 0x0F)` hertz) i el driver deia sempre deu mil·lisegons, un número de full d'especificacions. Aquesta
// unitat diu **vint hertz** —un escaneig cada cinquanta— i la finestra de silenci del nucli era de **tres escaneigs**, trenta
// mil·lisegons: entre dos frames del dit, el nucli el donava per anat i **un swipe es tornava un grapat de contactes d'un
// frame cada un**. Un fregat ràpid passava (un sol frame amb quaranta píxels) i un swipe de mà no: la pàgina es passava «quan
// volia». Aquí el vidre és el de la unitat i el gest ha de ser **un** `drag` amb el viatge sencer (docs/50, docs/95).
static void test_a_swipe_on_a_slow_glass_is_one_gesture() {
  boot_with_a_touch_panel();
  emu::Options opts = emu::options();
  opts.touch_scan_ms = 50;  // the configuration of the unit: 5 + (0x0F & 0x0F) = twenty hertz
  emu::set_options(opts);
  chip().reset();
  TEST_ASSERT_EQUAL_UINT32(50, chip().scan_ms());
  const uint16_t y = 400;
  // **Un dit que camina trenta píxels per escaneig**, que és una mà i no una màquina: quatre frames i l'aixecament, dos-cents
  // mil·lisegons de contacte.
  TEST_ASSERT_TRUE(chip().finger_down(0, 400, y));
  turn(0);
  for (int i = 0; i < 4; ++i) {
    wait_ms(50);
    TEST_ASSERT_TRUE(chip().finger_move(0, static_cast<uint16_t>(400 - 30 * (i + 1)), y));
    turn(0);
  }
  TEST_ASSERT_TRUE(chip().finger_up(0));
  // The lift of this model is the silence, which is three scans of this glass.
  wait_ms(200);
  turn(0);
  kernel::touch::Gesture gesture;
  TEST_ASSERT_TRUE(take_the_contact(gesture));
  TEST_ASSERT_NOT_NULL(gesture.kind);
  TEST_ASSERT_EQUAL_STRING("drag", gesture.kind);
  // **El viatge sencer i no el d'un frame**: cent vint píxels cap a l'esquerra, que és la pàgina següent.
  TEST_ASSERT_EQUAL_INT16(-120, gesture.dx);
  // **I no hi ha res més a la cua**: el contacte era un i no un grapat de tocs.
  kernel::touch::Gesture extra;
  TEST_ASSERT_FALSE(take_the_contact(extra));
  opts = emu::options();
  opts.touch_scan_ms = 0;
  opts.touch_interrupt = true;
  emu::set_options(opts);
}

// **La pàgina no sent res mentre el dit és a sobre** (0.189.0, l'amo: *«fes un mètode per retardar els events que s'envien
// als UIControl. Si es decideix que és un gest no s'envien mai els events i s'envia el gest»*). El que es mesura aquí és la
// decisió i no la tinta: un contacte que **es queda quiet** es diu a la pàgina com una premuda del punt on va caure, i un
// contacte que **camina** es diu una sola vegada, com un gest, amb el viatge del contacte sencer. Els marcs del camí són del
// nucli i de ningú més, que és el que fa que un swipe no pinti res (docs/30, docs/50, docs/90).
static void test_a_still_contact_is_told_as_a_press_and_a_walk_as_one_gesture() {
  boot_with_a_touch_panel();
  emu::Options opts = emu::options();
  opts.touch_scan_ms = 50;  // the configuration of the unit, twenty hertz
  emu::set_options(opts);
  chip().reset();

  // **Un toc**: the press of the point it landed on and no travel at all.
  TEST_ASSERT_TRUE(chip().finger_down(0, 400, 400));
  hand_turn(60);
  TEST_ASSERT_TRUE(chip().finger_up(0));
  hand_turn(60);
  hand_turn(60);
  const kernel::touch::LastContact tap = kernel::touch::last_contact();
  TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(kernel::touch::Told::kAPress), static_cast<uint8_t>(tap.told));
  // **The point the page was told about is in the view's frame**: the finger landed at row 400 of the glass and the view
  // starts forty-eight rows down, under the bar of the system (docs/30, docs/50).
  TEST_ASSERT_EQUAL_UINT16(400, tap.x);
  TEST_ASSERT_EQUAL_UINT16(352, tap.y);
  TEST_ASSERT_EQUAL_INT16(0, tap.dx);
  TEST_ASSERT_EQUAL_INT16(0, tap.dy);

  // **I un que camina**: the same finger of the test above, four scans of thirty pixels.
  TEST_ASSERT_TRUE(chip().finger_down(0, 400, 400));
  hand_turn(60);
  for (int i = 0; i < 4; ++i) {
    wait_ms(50);
    TEST_ASSERT_TRUE(chip().finger_move(0, static_cast<uint16_t>(400 - 30 * (i + 1)), 400));
    hand_turn(0);
  }
  TEST_ASSERT_TRUE(chip().finger_up(0));
  wait_ms(200);  // the lift of this glass is its silence, three scans
  hand_turn(0);
  const kernel::touch::LastContact walk = kernel::touch::last_contact();
  TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(kernel::touch::Told::kAGesture), static_cast<uint8_t>(walk.told));
  // **El punt on va caure i el viatge sencer**, which is what a page turn needs to know a side.
  TEST_ASSERT_EQUAL_UINT16(400, walk.x);
  TEST_ASSERT_EQUAL_INT16(-120, walk.dx);
  TEST_ASSERT_EQUAL_INT16(0, walk.dy);
  // **I el compte diu que el vidre va lliurar marcs**: a contact of a single frame would be a lost line and not a swipe.
  TEST_ASSERT_GREATER_OR_EQUAL_UINT8(4, walk.frames);

  opts = emu::options();
  opts.touch_scan_ms = 0;
  opts.touch_interrupt = true;
  emu::set_options(opts);
}

// **El vidre que avisa lliura el marc el torn que arriba** (0.188.0): el GT911 del Paper té `INT` a GPIO36 i la baixa quan
// un escombrat té un marc, el driver l'escolta i el nucli el pregunta a cada torn perquè un torn sense avís no toca el bus.
// El que es mesura aquí és la conseqüència i no la interrupció: **el marc és al nucli un mil·lisegon després que el dit
// caigui**, quan la porta de deu mil·lisegons de la 0.174.4 encara l'hauria deixat dins la finestra i no hauria preguntat
// ningú. La contraprova és el mateix torn amb la línia treta (`--no-touch-int`), que és el vidre de sempre (docs/50, docs/85).
static void test_a_glass_that_warns_hands_the_frame_on_the_turn_it_lands() {
  boot_with_a_touch_panel();
  chip().reset();
  TEST_ASSERT_TRUE(chip().warns());
  hal::TouchPoint point = {};
  // **Un torn amb ningú a la pantalla**: la línia no ha dit res, o sigui que el xip no s'ha preguntat ni una vegada.
  turn(0);
  TEST_ASSERT_EQUAL_UINT32(0, chip().frames());
  TEST_ASSERT_EQUAL_UINT8(0, kernel::touch::points(&point, 1));
  // **El dit cau i el torn següent ja el té**, un mil·lisegon després: el flamenc és el que fa que aquest torn no sigui dins
  // cap finestra.
  TEST_ASSERT_TRUE(chip().finger_down(0, 100, 200));
  turn(1);
  TEST_ASSERT_EQUAL_UINT32(1, chip().frames());
  TEST_ASSERT_EQUAL_UINT8(1, kernel::touch::points(&point, 1));
  // **The view's own rows**: the chip's row 200 is the view's 152, because the bar of the system takes the first
  // forty-eight (docs/30, docs/50).
  TEST_ASSERT_EQUAL_UINT16(100, point.x);
  TEST_ASSERT_EQUAL_UINT16(152, point.y);
  // **I la contraprova**: el mateix torn d'un mil·lisegon amb la línia treta és el vidre que s'ha de preguntar, que dins la
  // finestra dels deu mil·lisegons no contesta res i no ha lliurat cap marc.
  chip().reset();
  TEST_ASSERT_TRUE(kernel::touch::boot(hal::platform()));
  emu::Options opts = emu::options();
  opts.touch_interrupt = false;
  emu::set_options(opts);
  TEST_ASSERT_FALSE(chip().warns());
  turn(0);
  TEST_ASSERT_TRUE(chip().finger_down(0, 100, 200));
  turn(1);
  TEST_ASSERT_EQUAL_UINT32(0, chip().frames());
  TEST_ASSERT_EQUAL_UINT8(0, kernel::touch::points(&point, 1));
  // **La línia torna per als casos que vénen després d'aquest**.
  opts = emu::options();
  opts.touch_interrupt = true;
  emu::set_options(opts);
}

// **The whole path**: a finger on the panel, the kernel reading it in its turns, and the gesture coming
// out in the frame of the view —the page starts under the bar of the system— with the length of the
// press. The threshold is a second, so this is a second of the emulator's own time (docs/30, docs/50).
static void test_the_kernel_turns_a_finger_into_a_long_press() {
  boot_with_a_touch_panel();
  chip().reset();
  // The page starts under the bar of the system, which is forty-eight rows since 0.52.0 (docs/50).
  TEST_ASSERT_EQUAL_UINT16(48, ui::canvas().y);
  TEST_ASSERT_TRUE(chip().finger_down(0, 100, 200));
  kernel::touch::Gesture gesture;
  bool said_long = false;
  int32_t waited = 0;
  while (waited < 1500 && !said_long) {
    turn(20);
    waited += 20;
    kernel::touch::Gesture now;
    if (kernel::touch::take_gesture(now) && now.kind != nullptr) {
      if (strcmp(now.kind, "long") == 0) {
        gesture = now;
        said_long = true;
      }
    }
  }
  TEST_ASSERT_TRUE_MESSAGE(said_long, "a finger held for a second is not a long press");
  // **In the view's frame**: the finger went down at 100,200 of the page and the view starts at row 48, so
  // what the app is told is 152 and not 200.
  TEST_ASSERT_EQUAL_UINT16(100, gesture.x);
  TEST_ASSERT_EQUAL_UINT16(152, gesture.y);
  TEST_ASSERT_TRUE(gesture.held_ms >= 1000);
  TEST_ASSERT_EQUAL_UINT8(1, gesture.fingers);
  TEST_ASSERT_TRUE(chip().finger_up(0));
}

// **Un dit quiet que s'aixeca és un toc, duri el que duri** (0.179.29): the four hundred milliseconds that used to be the
// ceiling of a tap left a hole. A finger pressed for six hundred, still, and lifted was **neither a `tap` nor a `long`**,
// so an app that reads `touch.gesture()` heard nothing at all while the control under it clicked —the controls work on the
// frame and not on the name— and a person saw a button answer a press the page never knew about. `held_ms` is the number
// that says how long it was. **A `long` is said while the finger is still there** and it is not a tap when it goes
// (docs/30, docs/90).
static void test_a_slow_still_press_is_a_tap_and_a_long_is_not(void) {
  boot_with_a_touch_panel();
  chip().reset();
  kernel::touch::forget_gestures();
  // **Six hundred milliseconds of a still finger**: a press with the calm of somebody reading what they press. **The
  // first turn is the frame of the press** —the module follows a finger from the frame that has seen it, and it is
  // `held_ms` that measures the press— and the second one is the press itself (0.179.43: one turn for a press and a
  // press of six hundred milliseconds is a turn that measured a finger nobody had heard of yet).
  TEST_ASSERT_TRUE(chip().finger_down(0, 200, 400));
  turn(20);
  turn(600);
  TEST_ASSERT_TRUE(chip().finger_up(0));
  // **The lift needs a turn of quiet** —thirty milliseconds, three scans of this panel— and the tap is said by the
  // turn that closes the window of the multi-tap, which is another one (0.179.29, 0.179.43).
  turn(400);
  turn(400);
  kernel::touch::Gesture slow;
  TEST_ASSERT_TRUE_MESSAGE(kernel::touch::take_gesture(slow), "a still press of six hundred milliseconds said nothing");
  TEST_ASSERT_EQUAL_STRING("tap", slow.kind);
  TEST_ASSERT_EQUAL_UINT8(1, slow.fingers);
  TEST_ASSERT_TRUE_MESSAGE(slow.held_ms >= 550, "the tap does not say how long it was held");
  // **I un `long` no és un toc quan el dit marxa**: mil cent mil·lisegons de pressa quieta donen `long` i res més, o una
  // pàgina rebria dues coses per una premuda. **The frame of the press and the press are two turns here too**.
  TEST_ASSERT_TRUE(chip().finger_down(0, 200, 400));
  turn(20);
  turn(1100);
  kernel::touch::Gesture held;
  TEST_ASSERT_TRUE_MESSAGE(kernel::touch::take_gesture(held), "a press of a second did not say its `long`");
  TEST_ASSERT_EQUAL_STRING("long", held.kind);
  TEST_ASSERT_TRUE(chip().finger_up(0));
  turn(400);
  turn(400);
  kernel::touch::Gesture after;
  TEST_ASSERT_FALSE_MESSAGE(kernel::touch::take_gesture(after), "the lift of a `long` was said as a tap as well");
}

// **El camí del dit, frame a frame** (1.1.30, l'amo: *«l'usuari no te feedback fins que treu el dit»*): the machine said a
// `drag` only when the finger left, with the whole travel in it, o sigui que una pàgina que mou el que hi ha sota el dit no
// rebia res fins al final. **`move` és el camí i `drag` és el final**, i el que aquest cas subjecta és que el camí surt a cada
// frame amb el pas des de l'última lectura i que el `drag` que ve darrere porta el viatge sencer del contacte (docs/30, docs/50).
static void test_the_path_of_a_finger_is_a_move_a_frame_and_the_drag_is_all_of_it(void) {
  boot_with_a_touch_panel();
  chip().reset();
  kernel::touch::forget_gestures();
  TEST_ASSERT_TRUE(chip().finger_down(0, 300, 400));
  turn(20);
  // **Tres frames de quaranta píxels, un per torn**: el primer pas fa quaranta píxels i no cent vint, que és el que diria un
  // `drag` que només arriba al final.
  int16_t walked = 0;
  for (int i = 0; i < 3; ++i) {
    TEST_ASSERT_TRUE(chip().finger_move(0, static_cast<uint16_t>(300 - 40 * (i + 1)), 400));
    turn(20);
    kernel::touch::Gesture step;
    TEST_ASSERT_TRUE_MESSAGE(kernel::touch::take_gesture(step), "the path of the finger was not said");
    TEST_ASSERT_EQUAL_STRING("move", step.kind);
    TEST_ASSERT_EQUAL_INT16(-40, step.dx);
    TEST_ASSERT_EQUAL_INT16(0, step.dy);
    walked = static_cast<int16_t>(walked - 40);
  }
  TEST_ASSERT_TRUE(chip().finger_up(0));
  wait_ms(200);  // the lift of this model is the silence, which is three scans of the glass
  turn(0);
  // **I el final diu tot el camí i no l'últim pas**: la pàgina que no ha llegit cap `move` té el que tenia abans (docs/30).
  kernel::touch::Gesture drag;
  TEST_ASSERT_TRUE_MESSAGE(kernel::touch::take_gesture(drag), "the end of the contact was not said");
  TEST_ASSERT_EQUAL_STRING("drag", drag.kind);
  TEST_ASSERT_EQUAL_INT16(walked, drag.dx);
  // **I res més**: el camí no deixa un `move` darrere seu per cada frame que el nucli ha llegit.
  kernel::touch::Gesture extra;
  TEST_ASSERT_FALSE_MESSAGE(kernel::touch::take_gesture(extra), "the path came back after the drag");
}

// **Un gest entre dos tocs no els fa un doble** (0.179.29): the window of the multi-tap waited three hundred and fifty
// milliseconds without looking at what happened in between, so a tap, a short drag and another tap were said as a `drag`
// and a `double` —and the second tap was counted with the first, which the person had already spent on the drag—. A
// gesture closes the window: what was waiting is said **before** the gesture, in the order it happened (docs/30, docs/90).
static void test_a_gesture_between_two_taps_is_not_a_double(void) {
  boot_with_a_touch_panel();
  chip().reset();
  kernel::touch::forget_gestures();
  // **Every step is a turn of forty milliseconds and not twenty** (0.179.43): a finger that leaves is a finger that goes
  // when the glass has said nothing for a whole scan and a half —thirty milliseconds, `kQuietMs`—, so a lift read by a
  // turn of twenty is a finger that, as far as the module knows, is still on the glass and the two presses become one. The
  // window of the multi-tap is three hundred and fifty and these six steps are two hundred and forty, so both taps are
  // still inside it, which is what this case is about.
  // A tap, at once.
  TEST_ASSERT_TRUE(chip().finger_down(0, 200, 400));
  turn(40);
  TEST_ASSERT_TRUE(chip().finger_up(0));
  turn(40);
  // **Un drag curt, dins de la finestra del toc**: vuitanta píxels i a fora.
  TEST_ASSERT_TRUE(chip().finger_down(0, 200, 400));
  turn(40);
  TEST_ASSERT_TRUE(chip().finger_move(0, 200, 480));
  turn(40);
  TEST_ASSERT_TRUE(chip().finger_up(0));
  turn(40);
  // I un altre toc, també dins de la finestra del primer.
  TEST_ASSERT_TRUE(chip().finger_down(0, 200, 400));
  turn(40);
  TEST_ASSERT_TRUE(chip().finger_up(0));
  turn(40);   // the lift is seen here, and the tap is counted
  turn(400);  // i la finestra es tanca, que és quan es diu

  // **Tres gestos i no dos**: el toc, el drag i el toc altre cop.
  kernel::touch::Gesture first;
  TEST_ASSERT_TRUE_MESSAGE(take_the_contact(first), "the first tap was not said");
  TEST_ASSERT_EQUAL_STRING("tap", first.kind);
  kernel::touch::Gesture middle;
  TEST_ASSERT_TRUE_MESSAGE(take_the_contact(middle), "the drag between the two taps was not said");
  TEST_ASSERT_EQUAL_STRING("drag", middle.kind);
  kernel::touch::Gesture last;
  TEST_ASSERT_TRUE_MESSAGE(take_the_contact(last), "the second tap was not said");
  TEST_ASSERT_EQUAL_STRING_MESSAGE("tap", last.kind, "two taps with a drag between them came out as a double");
  kernel::touch::Gesture none;
  TEST_ASSERT_FALSE_MESSAGE(take_the_contact(none), "a fourth gesture came out of three");
}

// **Three taps are the system's, and on the whole glass they are the way back to the bar** (0.136.0, docs/46 D1). The
// gesture is taken out of the queue before the app reads it —the kernel asks it right after `touch::poll` and before the
// app's turn— so a page that covers everything cannot take away the way out, and what the app hears is not the three
// taps but `on_resize` with the view it has now (docs/30).
static void test_three_taps_take_the_app_out_of_the_whole_glass() {
  boot_with_a_touch_panel();
  chip().reset();
  TEST_ASSERT_TRUE(ui::full_screen(true));
  TEST_ASSERT_EQUAL_UINT16(0, ui::canvas().y);
  TEST_ASSERT_EQUAL_UINT16(960, ui::canvas().height);

  // **Three taps of a hand**, each one inside the window of the one before, with the turn of the kernel after each of
  // them. Twenty milliseconds a turn because the panel of the emulator scans every ten and a read inside a window whose
  // frame was taken finds nobody (docs/50, docs/85).
  for (int i = 0; i < 3; ++i) {
    TEST_ASSERT_TRUE(chip().finger_down(0, 200, 300));
    for (int t = 0; t < 4; ++t) {
      turn(20);
      kernel::ui::poll_full_screen();
    }
    TEST_ASSERT_TRUE(chip().finger_up(0));
    // **A lift is a glass that has been quiet for a whole scan**: the chip hands the frame of the finger over once more
    // and only the turns after it are nobody (docs/50).
    for (int t = 0; t < 4; ++t) {
      turn(20);
      kernel::ui::poll_full_screen();
    }
  }

  // The bar is back and the view is the one of every app: the page of this emulator is **960 high** because it
  // is turned a quarter (the panel is 540x960 and the test sets the rotation to 270), so the bar takes the
  // first forty-eight rows off the top and the view is the rest. The case said `540 - 48`, which was the
  // page of before the turn.
  TEST_ASSERT_FALSE(ui::is_full_screen());
  TEST_ASSERT_EQUAL_UINT16(48, ui::canvas().y);
  TEST_ASSERT_EQUAL_UINT16(960 - 48 - kernel::bar::bottom_height(), ui::canvas().height);
  // **And the app never heard them**: there is no gesture of three taps in the queue it reads (docs/30).
  kernel::touch::Gesture gesture;
  while (kernel::touch::take_gesture(gesture)) {
    TEST_ASSERT_TRUE_MESSAGE(gesture.kind == nullptr || strcmp(gesture.kind, "triple") != 0,
                             "the app heard the three taps of the system");
  }
}

// **Un dit que el vidre ha lliurat i un que ja no hi és** (docs/50): the frame of a finger is not there until the chip has
// scanned, so a case that says «the finger is on the glass» waits for the turn that reads it instead of counting turns.
void wait_for_the_finger() {
  hal::TouchPoint live[kernel::touch::kMaxPoints];
  for (int i = 0; i < 20; ++i) {
    hand_turn(20);
    if (kernel::touch::points(live, kernel::touch::kMaxPoints) > 0) return;
  }
  TEST_FAIL_MESSAGE("the glass never handed the finger over");
}

void wait_for_the_lift() {
  hal::TouchPoint live[kernel::touch::kMaxPoints];
  for (int i = 0; i < 20; ++i) {
    hand_turn(20);
    if (kernel::touch::points(live, kernel::touch::kMaxPoints) == 0) return;
  }
  TEST_FAIL_MESSAGE("the glass never said the finger was gone");
}

// **Una app a qui li han cedit els tres tocs els té també al vidre sencer** (0.189.101): the three taps of a page that covers
// everything are the system's way back to the bar, and a lock screen that asks for the taps to count them would get its lesson
// and its bar back on the third one. With `ui.set_three_taps_close(false)` the gesture is not taken out of the queue —the page
// reads it— and the glass stays the app's, which is the half of `admin.triple_tap_close(false)` that lives in the ui
// (docs/30, docs/46 D1).
static void test_a_page_that_asked_for_the_three_taps_keeps_them_in_the_whole_glass() {
  boot_with_a_touch_panel();
  chip().reset();
  TEST_ASSERT_TRUE(ui::full_screen(true));
  TEST_ASSERT_TRUE(ui::set_three_taps_close(false));

  // **Three taps of a hand**, each one inside the window of the one before, and the turn of the panel after each of them.
  for (int i = 0; i < 3; ++i) {
    TEST_ASSERT_TRUE(chip().finger_down(0, 200, 300));
    for (int t = 0; t < 4; ++t) {
      turn(20);
      kernel::ui::poll_full_screen();
    }
    TEST_ASSERT_TRUE(chip().finger_up(0));
    for (int t = 0; t < 4; ++t) {
      turn(20);
      kernel::ui::poll_full_screen();
    }
  }
  // **El vidre continua sent de l'app i el gest és a la cua**, which is the whole difference with the three taps of the system.
  TEST_ASSERT_TRUE(ui::is_full_screen());
  TEST_ASSERT_FALSE(kernel::bar::visible());
  int heard = 0;
  kernel::touch::Gesture gesture;
  while (kernel::touch::take_gesture(gesture)) {
    if (gesture.kind != nullptr && strcmp(gesture.kind, "triple") == 0) ++heard;
  }
  TEST_ASSERT_EQUAL_INT_MESSAGE(1, heard, "the page asked for the three taps and the queue did not keep them");

  // **I quan els torna, el sistema els torna a prendre**: asking for what one has is free both ways (docs/30).
  TEST_ASSERT_TRUE(ui::set_three_taps_close(true));
  for (int i = 0; i < 3; ++i) {
    TEST_ASSERT_TRUE(chip().finger_down(0, 200, 300));
    for (int t = 0; t < 4; ++t) {
      turn(20);
      kernel::ui::poll_full_screen();
    }
    TEST_ASSERT_TRUE(chip().finger_up(0));
    for (int t = 0; t < 4; ++t) {
      turn(20);
      kernel::ui::poll_full_screen();
    }
  }
  TEST_ASSERT_FALSE(ui::is_full_screen());
  TEST_ASSERT_TRUE(kernel::bar::visible());
}

// **El dit que hi havia al vidre quan la pàgina va canviar no és de la que ve** (0.189.100, l'amo: *«en tornar al Home se
// m'han obert apps totes soles … és simplement que un event de la vista anterior arriba a la vista nova?»* — i ho era): the
// click of a control is delivered when the finger leaves and **at the point it landed**, so a finger that was on the glass
// when the app changed clicked the control of the new page under that pixel —in a launcher, the cell under it, which starts
// an app nobody asked for—.
static void test_a_finger_of_the_page_before_does_not_click_the_next_one() {
  boot_with_a_touch_panel();
  emu::Options opts = emu::options();
  opts.touch_scan_ms = 50;  // twenty hertz, the glass of the Paper
  emu::set_options(opts);
  chip().reset();

  // The finger lands on the page, and the app changes under it: the shell says so, when one goes and when one comes.
  TEST_ASSERT_TRUE(chip().finger_down(0, 400, 400));
  wait_for_the_finger();
  kernel::touch::forget_the_page_before();
  // The lift arrives with the new page on the glass, and it is the moment the press of the landing point used to be told.
  TEST_ASSERT_TRUE(chip().finger_up(0));
  wait_for_the_lift();
  wait_ms(200);
  hand_turn(0);
  const kernel::touch::LastContact lift = kernel::touch::last_contact();
  TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(kernel::touch::Told::kNothing), static_cast<uint8_t>(lift.told));
  // **I són els números d'aquest contacte i no els del de la pàgina de abans**: the point it landed on, which is what the
  // report says even when it was delivered to nobody (docs/30).
  TEST_ASSERT_EQUAL_UINT16(400, lift.x);
  TEST_ASSERT_EQUAL_UINT16(352, lift.y);
  // **I la cua tampoc no en diu res**: the tap that waits its window was counted by the page before and goes with it.
  wait_ms(400);
  hand_turn(0);
  char heard[32];
  the_app_hears(heard, sizeof(heard));
  TEST_ASSERT_EQUAL_STRING("", heard);

  // **I el contacte següent torna a ser d'algú**: a finger that lands on the new page is its own, so the case cannot pass by
  // the glass having been shut for ever (docs/30).
  TEST_ASSERT_TRUE(chip().finger_down(0, 300, 300));
  wait_for_the_finger();
  TEST_ASSERT_TRUE(chip().finger_up(0));
  wait_for_the_lift();
  TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(kernel::touch::Told::kAPress),
                          static_cast<uint8_t>(kernel::touch::last_contact().told));
  TEST_ASSERT_EQUAL_UINT16(300, kernel::touch::last_contact().x);

  opts = emu::options();
  opts.touch_scan_ms = 0;
  emu::set_options(opts);
}

// **I el toc que va caure sobre un vidre buit, tampoc** (0.189.100): the chip keeps the frame of the last scan that found
// somebody until a read takes it, and the kernel does not turn while an app is read and compiled, so a tap of the empty
// glass —impatience, or the hand that was already there— is handed over **after** the new page is on it, and it used to
// click the cell of the launcher under the finger: an app that opens by itself.
static void test_a_tap_of_the_empty_glass_is_not_the_new_pages() {
  boot_with_a_touch_panel();
  emu::Options opts = emu::options();
  opts.touch_scan_ms = 50;
  emu::set_options(opts);
  chip().reset();

  // A tap with nobody to hear it: the chip keeps it, and the page changes before it is read.
  TEST_ASSERT_TRUE(chip().finger_down(0, 400, 400));
  TEST_ASSERT_TRUE(chip().finger_up(0));
  kernel::touch::forget_the_page_before();
  wait_for_the_lift();
  TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(kernel::touch::Told::kNothing),
                          static_cast<uint8_t>(kernel::touch::last_contact().told));
  wait_ms(400);
  hand_turn(0);
  char heard[32];
  the_app_hears(heard, sizeof(heard));
  TEST_ASSERT_EQUAL_STRING("", heard);

  // **I el primer toc que cau amb la pàgina a la pantalla sí que és seu**: an empty frame is what says the contact after it
  // began under this page (docs/30).
  TEST_ASSERT_TRUE(chip().finger_down(0, 420, 420));
  wait_for_the_finger();
  TEST_ASSERT_TRUE(chip().finger_up(0));
  wait_for_the_lift();
  TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(kernel::touch::Told::kAPress),
                          static_cast<uint8_t>(kernel::touch::last_contact().told));
  TEST_ASSERT_EQUAL_UINT16(420, kernel::touch::last_contact().x);

  opts = emu::options();
  opts.touch_scan_ms = 0;
  emu::set_options(opts);
}

// **I el toc que la cua encara devia, tampoc** (0.189.100): a tap is said **three hundred and fifty milliseconds after** the
// finger leaves —the window that tells a tap from a double—, so the tap of the page before arrived at the app that came in
// its place: a page that had not seen a finger of its own heard one.
static void test_the_tap_the_queue_owed_is_not_the_next_pages() {
  boot_with_a_touch_panel();
  emu::Options opts = emu::options();
  opts.touch_scan_ms = 50;
  emu::set_options(opts);
  chip().reset();

  // A tap of the page, and the app changes inside the window of a double.
  TEST_ASSERT_TRUE(chip().finger_down(0, 400, 400));
  wait_for_the_finger();
  TEST_ASSERT_TRUE(chip().finger_up(0));
  wait_for_the_lift();
  kernel::touch::forget_the_page_before();
  wait_ms(400);
  hand_turn(0);
  char heard[32];
  the_app_hears(heard, sizeof(heard));
  TEST_ASSERT_EQUAL_STRING("", heard);

  // **I un toc de la pàgina nova sí que hi és**: without this half the case would pass with the queue shut for ever.
  TEST_ASSERT_TRUE(chip().finger_down(0, 420, 420));
  wait_for_the_finger();
  TEST_ASSERT_TRUE(chip().finger_up(0));
  wait_for_the_lift();
  wait_ms(400);
  hand_turn(0);
  the_app_hears(heard, sizeof(heard));
  TEST_ASSERT_EQUAL_STRING("tap", heard);

  opts = emu::options();
  opts.touch_scan_ms = 0;
  emu::set_options(opts);
}

// **One switch for every wait of this emulator**: with the times on, a read of the panel sleeps the bus it
// uses; with them off —`--no-delay`, and every test— the same read is the model and asks the clock for
// nothing (docs/85).
static void test_the_waits_are_one_switch() {
  boot_with_a_touch_panel();
  chip().reset();
  hal::TouchPoint frame[kernel::touch::kMaxPoints];
  emu::Options opts = emu::options();
  opts.delays = false;
  // **I la línia treta** (0.188.0): a glass that warns is not asked when it has nothing and pays no bus at all; what this
  // case measures is the read that does ask, which is the glass of always (docs/50, docs/85).
  opts.touch_interrupt = false;
  emu::set_options(opts);
  int64_t started = pal::system().micros();
  (void)chip().read(frame, kernel::touch::kMaxPoints);
  const int64_t quick = pal::system().micros() - started;
  TEST_ASSERT_TRUE_MESSAGE(quick < 500, "a read with the waits off asked the clock for time");

  opts.delays = true;
  emu::set_options(opts);
  started = pal::system().micros();
  (void)chip().read(frame, kernel::touch::kMaxPoints);
  const int64_t paid = pal::system().micros() - started;
  TEST_ASSERT_TRUE_MESSAGE(paid >= 400, "a read with the waits on did not pay the bus");

  opts.delays = false;
  opts.touch_interrupt = true;
  emu::set_options(opts);
}

// **A drag that comes down from the titlebar is the system's** (0.179.22): it pulls out the card of the system, which is a
// third of the page under the bar and white with the line and the handle of its own, and the app below it hears nothing.
// The page keeps its own frames in its canvas while the card is out and comes back whole when the card goes, which is
// what the wash of the release is for (docs/30, docs/50).
static void test_a_drag_down_from_the_bar_pulls_out_the_card_of_the_system() {
  boot_with_a_touch_panel();
  kernel::panel::boot();
  chip().reset();
  // **The page of the app is a level of its own**, so that the card arriving is a change and the page coming back is
  // another one: a white page under a white card would say nothing about either (docs/30).
  ui::clear(3, nullptr);
  ui::present();
  TEST_ASSERT_EQUAL_UINT8_MESSAGE(3, glass().level_at(270, 200), "the page of the app is not on the glass");
  TEST_ASSERT_FALSE(kernel::panel::open());
  // **La targeta fa les files del seu contingut i no un terç del vidre** (0.192.25): la fila de dalt, l'aire, la fila de les
  // ràdios i el mànec amb la seva línia són dues-centes quaranta files, i el terç només hi torna en un vidre més baix que això.
  // **Dues-centes seixanta des que la fila de les ràdios en fa cent** (0.199.x, el terminal del cable: `kSwitchH` era vuitanta),
  // que és la mateixa regla de la 0.192.25 —la targeta fa les files del seu contingut— amb el contingut d'avui (docs/30, docs/50).
  TEST_ASSERT_EQUAL_UINT16(260, kernel::panel::height());

  // **Twenty rows of the chip are the bar's** —the view starts at forty-eight— **and the finger goes a hundred down**:
  // a pull and not a drawing, so the card comes out and the page never learns that a hand was on it (docs/30).
  pull_from_the_bar(20, 120);
  TEST_ASSERT_TRUE_MESSAGE(kernel::panel::open(), "a drag down from the bar did not pull the card out");
  TEST_ASSERT_TRUE_MESSAGE(ui::page_held(), "the card is out and the page it covers is not held");
  // The card is white over the dark page, and the line of its bottom and the handle of its top are the only ink on it.
  TEST_ASSERT_EQUAL_UINT8(15, glass().level_at(270, 200));
  TEST_ASSERT_EQUAL_UINT8(15, glass().level_at(270, 100));
  // **The handle of the card**, which is the black of the bar's line and the one thing that says the card is a card: it is
  // ninety-six wide and six rows tall, **fourteen rows above the line that closes the card** —the white rows a finger pushes up
  // are the ones that come last— and centred on a glass of five hundred and forty, so it is the rows of the bottom third and
  // the column of the middle (0.179.24, docs/30).
  const uint16_t handle_y = static_cast<uint16_t>(48 + kernel::panel::height() - 2 - 14 - 3);  // the middle of the six rows
  TEST_ASSERT_EQUAL_UINT8(0, glass().level_at(270, handle_y));
  TEST_ASSERT_EQUAL_UINT8(15, glass().level_at(270, static_cast<uint16_t>(handle_y - 12)));
  TEST_ASSERT_EQUAL_UINT8_MESSAGE(15, glass().level_at(270, 64), "the card has a handle at its top and it should not");
  TEST_ASSERT_EQUAL_UINT8(0, glass().level_at(270, static_cast<uint16_t>(48 + kernel::panel::height() - 2)));
  TEST_ASSERT_EQUAL_UINT8_MESSAGE(3, glass().level_at(270, static_cast<uint16_t>(48 + kernel::panel::height() + 1)),
                                  "the card is taller than a third of the page");
  char heard[64];
  the_app_hears(heard, sizeof(heard));
  TEST_ASSERT_EQUAL_STRING_MESSAGE("", heard, "the page under the card heard the pull of the system");

  // **A frame of the app under the card is composed and kept** (0.179.22): it does not reach the glass, because a page
  // that went up now would erase the card it is under (docs/30, docs/50).
  ui::clear(8, nullptr);
  ui::present();
  hand_turn(20);
  TEST_ASSERT_EQUAL_UINT8_MESSAGE(15, glass().level_at(270, 200), "a frame of the app went up over the card");
  TEST_ASSERT_TRUE(kernel::panel::open());
  TEST_ASSERT_TRUE_MESSAGE(ui::page_held(), "a frame of the app dropped the hold of the page");

  // **A gesture of the page does not fold the card** (0.179.42): a drag up is what the page under the card does with its
  // own scroll, and the owner took it away —*«Ningú ha de poder tancar el panell excepte l'usuari, picant fora de la zona
  // desplegada»*—. A hundred pixels up, the card is where it was and the page is still held (docs/30).
  drag_on_the_glass(220, 120);
  TEST_ASSERT_TRUE_MESSAGE(kernel::panel::open(), "a drag up put the card of the system away");
  TEST_ASSERT_TRUE_MESSAGE(ui::page_held(), "a drag up dropped the hold of the page");
  TEST_ASSERT_EQUAL_UINT8_MESSAGE(15, glass().level_at(270, 200), "a drag up painted the page over the card");

  // **And a tap outside the card is the way out**: the rows of the page below it, which is the person asking for it. The
  // card ends at forty-eight plus a third of the page —row three hundred and fifty-two of this glass— so four hundred is
  // the page and not the card. The page comes back whole —the whole view washed with `gc16`, which is the level the app
  // left in its canvas while the card was out— (0.179.42, docs/30, docs/50).
  TEST_ASSERT_TRUE(chip().finger_down(0, 270, 400));
  hand_turn(20);
  TEST_ASSERT_TRUE(chip().finger_up(0));
  for (int t = 0; t < 25 && kernel::panel::open(); ++t) hand_turn(20);
  TEST_ASSERT_FALSE_MESSAGE(kernel::panel::open(), "a tap below the card did not put it away");
  TEST_ASSERT_FALSE_MESSAGE(ui::page_held(), "the card is gone and the page is still held");
  TEST_ASSERT_EQUAL_UINT8_MESSAGE(8, glass().level_at(270, 200), "the page did not come back where the card was");
  TEST_ASSERT_EQUAL_UINT8(8, glass().level_at(270, 100));
  TEST_ASSERT_EQUAL_UINT8(8, glass().level_at(270, 352));
  // **And the handle and the line of the card are gone with it** (docs/30).
  TEST_ASSERT_EQUAL_UINT8(8, glass().level_at(270, handle_y));
  TEST_ASSERT_EQUAL_UINT8(8, glass().level_at(270, static_cast<uint16_t>(48 + kernel::panel::height() - 2)));
  // **Neither the drag nor the tap was the page's**: the card took them and the page heard nothing at all (docs/30).
  the_app_hears(heard, sizeof(heard));
  TEST_ASSERT_EQUAL_STRING_MESSAGE("", heard, "the page heard the gestures that put the card away");
}

// **A drag that begins on the page is the page's** (0.179.22): same length, same direction, one row below the bar, and
// the card stays where it was —the titlebar is the one row of the glass that is the system's and the rest is not—
// (docs/30).
static void test_a_drag_that_begins_on_the_page_is_the_pages() {
  boot_with_a_touch_panel();
  kernel::panel::boot();
  chip().reset();
  // **Below the bar and inside the page**: the finger lands on the first rows of the view and walks a hundred and forty
  // pixels down, which is a page gesture the app reads and nobody else (docs/30).
  drag_on_the_glass(60, 200);
  TEST_ASSERT_FALSE_MESSAGE(kernel::panel::open(), "a drag that began on the page pulled out the card of the system");
  // **And it is in the frame of the view**: the finger landed twelve rows into the page and walked a hundred and forty,
  // which is the length of the finger and not the length minus the bar (docs/30, docs/90).
  kernel::touch::Gesture gesture;
  TEST_ASSERT_TRUE_MESSAGE(take_the_contact(gesture), "the app did not hear the drag of its own page");
  TEST_ASSERT_EQUAL_STRING("drag", gesture.kind);
  TEST_ASSERT_EQUAL_UINT16(12, gesture.y);
  TEST_ASSERT_EQUAL_INT16(140, gesture.dy);
  TEST_ASSERT_FALSE(gesture.on_the_bar);
}

// **A tap on the card leaves it where it is and a tap below it puts it away** (0.179.42): the rows of the card are its own
// —the switches that come later will take their taps— and the only way out is a tap **outside** the dropped-down area, which
// is what the owner asked for: *«Ningú ha de poder tancar el panell excepte l'usuari, picant fora de la zona desplegada»*.
// The app hears neither (docs/30).
static void test_a_tap_on_the_card_leaves_it_and_a_tap_below_takes_it_away() {
  boot_with_a_touch_panel();
  kernel::panel::boot();
  chip().reset();
  pull_from_the_bar(20, 120);
  TEST_ASSERT_TRUE(kernel::panel::open());
  // **A tap of a hand on the card**: down and up in one place, and the window of the taps of this system is three
  // hundred and fifty milliseconds, so the turns after the lift are the ones that say it was a tap (docs/30). Two hundred
  // is a row of the card —it ends at forty-eight plus a third of the page, which is two hundred and twelve on this glass—.
  // **The paper of the card and not a key** (0.185.0): the middle row has four keys and the forty-eight pixels between
  // `Settings` and `Poweroff` are the card's own, which is the row a tap leaves open —the power key of the card would put
  // the board down (docs/30, docs/92).
  TEST_ASSERT_TRUE(chip().finger_down(0, 146, 200));
  hand_turn(20);
  TEST_ASSERT_TRUE(chip().finger_up(0));
  for (int t = 0; t < 25; ++t) hand_turn(20);
  TEST_ASSERT_TRUE_MESSAGE(kernel::panel::open(), "a tap on the card put it away");
  TEST_ASSERT_TRUE_MESSAGE(ui::page_held(), "a tap on the card dropped the hold of the page");
  // **And the same tap below the card is the way out** (0.179.42): the card ends at row three hundred and fifty-two of
  // this glass, so four hundred is the page and not the card.
  TEST_ASSERT_TRUE(chip().finger_down(0, 270, 400));
  hand_turn(20);
  TEST_ASSERT_TRUE(chip().finger_up(0));
  for (int t = 0; t < 25 && kernel::panel::open(); ++t) hand_turn(20);
  TEST_ASSERT_FALSE_MESSAGE(kernel::panel::open(), "a tap below the card did not put it away");
  char heard[64];
  the_app_hears(heard, sizeof(heard));
  TEST_ASSERT_EQUAL_STRING_MESSAGE("", heard, "the app heard a tap of the card of the system");
}

// **I un lliscament cap amunt des de fora la tanca** (0.179.49): the owner asked for it with the board in his hand —*«afegeix
// també el swipe up desde fora del panell, que fa que el tancament sigui molt més natural»*—. The rule is the same one the tap
// follows: the gesture belongs to whoever the finger landed on, so a swipe up **outside** the card puts it away and the same
// swipe **on** the card is the card's and does nothing —the rows are the card's, and the switches that come will take their
// fingers there— (docs/30).
static void test_a_swipe_up_from_outside_the_card_puts_it_away() {
  boot_with_a_touch_panel();
  kernel::panel::boot();
  chip().reset();
  pull_from_the_bar(20, 120);
  TEST_ASSERT_TRUE(kernel::panel::open());

  // **A hundred rows up with the finger on the card**: the card ends at row three hundred and fifty-two of this glass, so two
  // hundred of the finger is a row of the card and the drag that begins there is the card's. It does not close it.
  drag_on_the_glass(248, 148);
  TEST_ASSERT_TRUE_MESSAGE(kernel::panel::open(), "a swipe up that began on the card put it away");
  TEST_ASSERT_TRUE_MESSAGE(ui::page_held(), "a swipe up on the card dropped the hold of the page");

  // **And the same drag with the finger on the page below**: seven hundred is a row of the page, and a hundred rows up is the
  // gesture the page would scroll with —if it ran, which it does not while the card is out— (docs/30).
  drag_on_the_glass(700, 600);
  TEST_ASSERT_FALSE_MESSAGE(kernel::panel::open(), "a swipe up from outside the card did not put it away");
  TEST_ASSERT_FALSE_MESSAGE(ui::page_held(), "the card is gone and the page is still held");
  char heard[64];
  the_app_hears(heard, sizeof(heard));
  TEST_ASSERT_EQUAL_STRING_MESSAGE("", heard, "the page heard the swipe that put the card away");

  // **I un lliscament de quaranta no n'hi ha prou**: thirty rows up is a gesture that says nothing, and the card stays.
  pull_from_the_bar(20, 120);
  TEST_ASSERT_TRUE(kernel::panel::open());
  drag_on_the_glass(700, 670);
  TEST_ASSERT_TRUE_MESSAGE(kernel::panel::open(), "a swipe of thirty rows put the card away");
}

// **Una becaina entremig no tanca la porta de la barra** (0.192.28, l'amo: *«Els panells desplegables del sistema deixen de
// funcionar al tornar d'sleep? … si que em deixa fer swipe de costat i canviar la página del grid»*): the platform stops handing
// frames to the kernel for a while —which is what a light sleep is, from this module's side: the chip is not asked and the clock
// of the board keeps counting— and the first gesture after it is a short pull of the bar. The card has to come out, i el que
// mira el cas és el salt del rellotge: la finestra de silenci del contacte, la dels tocs que esperaven i la del gest que arriba
// no poden quedar-se amb el temps que el xip ha estat aturat (docs/30, docs/50, docs/95).
void test_a_pull_of_the_bar_after_a_sleep_still_pulls_the_card_out(void) {
  boot_with_a_touch_panel();
  kernel::panel::boot();
  chip().reset();
  ui::clear(3, nullptr);
  ui::present();
  // **El son, amb el rellotge del model**: the same wait the board spends asleep, with its doors, and the kernel does not turn
  // during it —no read of the glass, no turn of the panel— which is what a stopped chip means to the code above it (docs/50, docs/85).
  emu::wait_for_ms(400, /*the_glass_is_a_door=*/true);
  pull_from_the_bar(20, 120);
  TEST_ASSERT_TRUE_MESSAGE(kernel::panel::open(),
                           "a drag down from the bar after a sleep did not pull the card out");
  TEST_ASSERT_TRUE_MESSAGE(ui::page_held(), "the card is out and the page under it is not held");
  // **I la targeta es tanca amb el gest de sempre**: a swipe up from the page below it, que és el camí de tornada de tothom.
  drag_on_the_glass(700, 600);
  TEST_ASSERT_FALSE_MESSAGE(kernel::panel::open(), "the card did not go away after the sleep");
}

// **El camí de tornada al vidre** (0.190.4): the fingers and the gestures of this module are the **view's** —an app draws in the page
// left over the bar of the system and `turn_frame` takes that offset out— and a page of the system, the page of an app that has died,
// draws on the whole glass. The two frames are one offset apart and this is the way back, which is what makes the `Dismiss` of that
// page answer the finger that is on it instead of one forty-eight pixels below (docs/30, docs/50, docs/90).
void test_a_point_of_the_view_comes_back_to_the_glass(void) {
  boot_with_a_touch_panel();
  const uint16_t bar = kernel::bar::height();
  TEST_ASSERT_GREATER_THAN_UINT16(0, bar);
  uint16_t x = 270;
  uint16_t y = static_cast<uint16_t>(912 - bar);
  kernel::touch::on_the_glass(x, y);
  TEST_ASSERT_EQUAL_UINT16(270, x);
  TEST_ASSERT_EQUAL_UINT16_MESSAGE(912, y, "a point of the view did not come back to the glass");
  // **Un punt del mig de la vista també**, which is the one a finger of a button is: the bar's height and no more.
  x = 40;
  y = 300;
  kernel::touch::on_the_glass(x, y);
  TEST_ASSERT_EQUAL_UINT16(40, x);
  TEST_ASSERT_EQUAL_UINT16(static_cast<uint16_t>(300 + bar), y);
  // **I una vista que és el vidre sencer no mou res**: a full-screen page has nothing taken out, so the point is already the glass's.
  kernel::ui::place(0, 0);
  kernel::ui::attach();
  x = 270;
  y = 904;
  kernel::touch::on_the_glass(x, y);
  TEST_ASSERT_EQUAL_UINT16(270, x);
  TEST_ASSERT_EQUAL_UINT16(904, y);
  // The view of the cases that come after is the one they booted with, and this case puts it back.
  kernel::ui::place(0, bar);
  kernel::ui::attach();
}

// **Els dos cantons d'un vidre sencer** (0.192.32): an app that has the whole glass has the bar's rows as well, and a board that
// comes back from a sleep with an app's whole glass used to have no bar and no cards at all —every finger of the top rows was
// the page's, which is what the owner's log showed (docs/30, docs/46 D1, docs/50).
static void test_a_pull_from_the_top_of_a_whole_glass_gives_the_bar_back() {
  boot_with_a_touch_panel();
  kernel::panel::boot();
  chip().reset();
  TEST_ASSERT_TRUE(ui::full_screen(true));
  TEST_ASSERT_EQUAL_UINT16(0, ui::canvas().y);
  TEST_ASSERT_FALSE_MESSAGE(kernel::bar::visible(), "the bar is on the glass of a page that took the whole glass");
  ui::clear(3, nullptr);
  ui::present();

  // The finger lands on the first rows —the app's, while it has the whole glass— and walks a hundred down: the gesture of the
  // bar, and the system answers it with the bar itself and the card that hangs from it (docs/30).
  pull_from_the_bar(20, 140);
  TEST_ASSERT_FALSE_MESSAGE(ui::is_full_screen(), "a pull from the whole glass did not give the glass back");
  TEST_ASSERT_TRUE_MESSAGE(kernel::bar::visible(), "the bar did not come back with the glass");
  TEST_ASSERT_EQUAL_UINT16_MESSAGE(48, ui::canvas().y, "the view did not come back under the bar");
  TEST_ASSERT_TRUE_MESSAGE(kernel::panel::open(), "the card of the system did not come out");
  TEST_ASSERT_TRUE_MESSAGE(ui::page_held(), "the card is out and the page under it is not held");
  // And the way out is the person's, as it always was: a drag up that begins on the page below the card (docs/30).
  drag_on_the_glass(700, 600);
  TEST_ASSERT_FALSE_MESSAGE(kernel::panel::open(), "the card did not go away on the page it came out over");
}

// **I el mateix cantó de baix**: the last rows of a whole glass answering the card that hangs from the strip, que és la meitat que
// l'amo trobava a faltar (*«ni el superior ni l'inferior»*) (0.192.32, docs/30).
static void test_a_push_up_from_the_bottom_of_a_whole_glass_gives_the_bar_back() {
  boot_with_a_touch_panel();
  kernel::panel_low::boot();
  chip().reset();
  TEST_ASSERT_TRUE(ui::full_screen(true));
  TEST_ASSERT_FALSE(kernel::bar::visible());
  ui::clear(3, nullptr);
  ui::present();

  push_with_the_low_card(950, 830);
  TEST_ASSERT_FALSE_MESSAGE(ui::is_full_screen(), "a push from the whole glass did not give the glass back");
  TEST_ASSERT_TRUE_MESSAGE(kernel::bar::visible(), "the bar did not come back with the glass");
  TEST_ASSERT_TRUE_MESSAGE(kernel::panel_low::open(), "the card of the bottom did not come out");
  // A drag down that begins above the card puts it away: the same hand that closed the other one.
  push_with_the_low_card(400, 520);
  TEST_ASSERT_FALSE_MESSAGE(kernel::panel_low::open(), "the card of the bottom did not go away");
}

// **El tàctil de la placa que torna d'un son profund: dona marcs i diu que el seu vidre fa zero per zero** (0.192.33). The registry of the
// owner's board said `the frame at 258,6 is outside the glass of 0x0` and every finger of the first rows was the page's —the two cards of
// the system dead and the pages working, which is what he saw with *«PERQUE LES PUTES BARRES DE SISTEMA NO?»*—. The chip's frame was not
// read yet when the driver asked for it; the kernel must not depend on that number, and this is the case that says so.
static void test_a_glass_that_says_zero_by_zero_still_has_a_bar() {
  boot_with_a_touch_panel();
  kernel::panel::boot();
  chip().reset();
  emu::Options broken = emu::options();
  broken.touch_frame_zero = true;
  emu::set_options(broken);
  TEST_ASSERT_EQUAL_UINT16(0, chip().width());
  TEST_ASSERT_EQUAL_UINT16(0, chip().height());
  ui::clear(3, nullptr);
  ui::present();

  // The same pull from the first rows of the glass that opens the card every other day of the week (docs/30).
  pull_from_the_bar(20, 140);
  TEST_ASSERT_TRUE_MESSAGE(kernel::panel::open(),
                           "a glass that says 0x0 took the bar's rows away and the card never came out");
  TEST_ASSERT_TRUE_MESSAGE(ui::page_held(), "the card is out and the page under it is not held");

  // And the sheet of the suite goes back to a chip that knows its size: the cases after this one are not about a broken one.
  emu::Options back = emu::options();
  back.touch_frame_zero = false;
  emu::set_options(back);
  TEST_ASSERT_EQUAL_UINT16(540, chip().width());
  pull_from_the_bar(700, 600);
  TEST_ASSERT_FALSE_MESSAGE(kernel::panel::open(), "the card did not go away on the page below it");
}

// **LA CAPTURA: ELS GESTOS D'UN QUADRE, CONVERTITS EN LÍNIES** (0.192.88, l'amo: *«Captura tots els gestos al panell
// d'entrenament i converteix-lo en línia … per no perdre línies, per exemple, sense això els accents semblen un punt sobre el
// símbol»*). A page that draws a letter is given the path of the finger frame by frame, and the kernel says where a line starts
// and where it ends —el que una pàgina no pot saber, perquè el marc que llegeix és sempre l'últim— (docs/30, docs/50).
static void capture_the_whole_view() {
  kernel::touch::capture(kernel::touch::CaptureOwner::kThePage, 0, 0, ui::width(), ui::height());
}

static void test_a_finger_on_the_paper_becomes_one_line_of_its_frames() {
  boot_with_a_touch_panel();
  chip().reset();
  ui::clear(3, nullptr);
  ui::present();
  capture_the_whole_view();

  // A finger lands on the page and walks: every frame the kernel reads is a point of the same line (docs/50).
  TEST_ASSERT_TRUE(chip().finger_down(0, 200, 348));
  turn(20);
  TEST_ASSERT_TRUE(chip().finger_move(0, 220, 368));
  turn(20);
  TEST_ASSERT_TRUE(chip().finger_move(0, 240, 388));
  turn(20);
  TEST_ASSERT_TRUE(chip().finger_up(0));
  turn(20);
  turn(20);

  kernel::touch::CapturedPoint points[16] = {};
  uint16_t ended = 0;
  bool finger = true;
  uint32_t lost = 0;
  const uint16_t count = kernel::touch::take_captured(points, 16, ended, finger, lost);
  TEST_ASSERT_EQUAL_UINT16_MESSAGE(3, count, "the three frames of the gesture did not become three points");
  TEST_ASSERT_EQUAL_UINT16_MESSAGE(1, ended, "the lift of the finger did not close the line");
  TEST_ASSERT_FALSE_MESSAGE(finger, "the capture still has a finger after the lift");
  TEST_ASSERT_EQUAL_UINT32(0, lost);
  for (uint16_t i = 0; i < count; ++i) {
    TEST_ASSERT_EQUAL_UINT16_MESSAGE(1, points[i].line, "one contact was not one line");
  }
  // The points are the view's, which is the frame a page draws in: the chip's row 348 is the page's 300 (docs/30).
  TEST_ASSERT_EQUAL_UINT16(200, points[0].x);
  TEST_ASSERT_EQUAL_UINT16(300, points[0].y);
  TEST_ASSERT_EQUAL_UINT16(240, points[2].x);
  TEST_ASSERT_EQUAL_UINT16(340, points[2].y);

  // **El que ja s'ha pres no es torna a prendre**: a page that reads in every turn of a loop would draw the same point twice.
  TEST_ASSERT_EQUAL_UINT16(0, kernel::touch::take_captured(points, 16, ended, finger, lost));
}

static void test_two_contacts_of_the_paper_are_two_lines() {
  boot_with_a_touch_panel();
  chip().reset();
  ui::clear(3, nullptr);
  ui::present();
  capture_the_whole_view();

  // The mark over an `a` and then the `a`: two contacts, two lines, and the second is not the first one carried on (docs/30).
  TEST_ASSERT_TRUE(chip().finger_down(0, 200, 148));
  turn(20);
  TEST_ASSERT_TRUE(chip().finger_up(0));
  turn(20);
  turn(20);
  TEST_ASSERT_TRUE(chip().finger_down(0, 200, 248));
  turn(20);
  TEST_ASSERT_TRUE(chip().finger_move(0, 210, 268));
  turn(20);
  TEST_ASSERT_TRUE(chip().finger_up(0));
  turn(20);
  turn(20);

  kernel::touch::CapturedPoint points[16] = {};
  uint16_t ended = 0;
  bool finger = true;
  uint32_t lost = 0;
  const uint16_t count = kernel::touch::take_captured(points, 16, ended, finger, lost);
  TEST_ASSERT_EQUAL_UINT16_MESSAGE(3, count, "the two gestures did not leave three points");
  TEST_ASSERT_EQUAL_UINT16_MESSAGE(2, ended, "the two contacts were not two lines");
  TEST_ASSERT_EQUAL_UINT16_MESSAGE(1, points[0].line, "the first point is not of the first line");
  TEST_ASSERT_EQUAL_UINT16_MESSAGE(2, points[1].line, "the second contact carried on the first line");
  TEST_ASSERT_EQUAL_UINT16_MESSAGE(2, points[2].line, "the second contact carried on the first line");
  TEST_ASSERT_FALSE(finger);
}

static void test_a_finger_outside_the_box_writes_nothing() {
  boot_with_a_touch_panel();
  chip().reset();
  ui::clear(3, nullptr);
  ui::present();
  // The box of a letter, high on the page: a finger below it is the page's and not the drawing's (docs/30).
  kernel::touch::capture(kernel::touch::CaptureOwner::kThePage, 40, 40, 200, 200);

  TEST_ASSERT_TRUE(chip().finger_down(0, 100, 848));
  turn(20);
  TEST_ASSERT_TRUE(chip().finger_move(0, 120, 838));
  turn(20);
  TEST_ASSERT_TRUE(chip().finger_up(0));
  turn(20);
  turn(20);

  kernel::touch::CapturedPoint points[8] = {};
  uint16_t ended = 0;
  bool finger = true;
  uint32_t lost = 0;
  TEST_ASSERT_EQUAL_UINT16_MESSAGE(0, kernel::touch::take_captured(points, 8, ended, finger, lost),
                                   "a finger outside the box was captured");
  TEST_ASSERT_EQUAL_UINT16_MESSAGE(0, ended, "a line was opened out of the box");
}

static void test_the_capture_of_a_page_is_not_the_band_s_to_take_away() {
  boot_with_a_touch_panel();
  chip().reset();
  capture_the_whole_view();
  TEST_ASSERT_TRUE(kernel::touch::capturing(kernel::touch::CaptureOwner::kThePage));

  // The band stops its own capture when it goes, and the page's is not its to stop (docs/30, docs/90).
  kernel::touch::uncapture(kernel::touch::CaptureOwner::kTheKeyboard);
  TEST_ASSERT_TRUE_MESSAGE(kernel::touch::capturing(kernel::touch::CaptureOwner::kThePage),
                           "the band took the page's capture away");
  kernel::touch::uncapture(kernel::touch::CaptureOwner::kThePage);
  TEST_ASSERT_FALSE(kernel::touch::capturing(kernel::touch::CaptureOwner::kThePage));
}

// **LA BANDA DE LA LLETRA A MÀ, AMB EL XIP DEL VIDRE** (0.192.88, l'amo: *«El teclat també haurà de fer el mateix: convertir els
// gestos que li succeeixin a la seva àrea convertits en events de dits (per no perdre línies, per exemple, sense això els accents
// semblen un punt sobre el símbol)»*): the band draws from the capture of the glass and not from a read of its own turn, o sigui que
// aquest cas posa el dit al xip i mira el glif que en surt —els marcs del camí, el traç, i la pausa que tanca la lletra— (docs/30,
// docs/50, docs/90).
static void test_the_hand_band_draws_from_the_capture_of_the_glass() {
  boot_with_a_touch_panel();
  chip().reset();
  TEST_ASSERT_TRUE(ui::keyboard_select("handwrite"));
  TEST_ASSERT_TRUE(ui::keyboard_show(ui::kKeyboardAlpha));
  TEST_ASSERT_TRUE(ui::keyboard_visible());
  const uint16_t top = static_cast<uint16_t>(ui::canvas().height - ui::keyboard_height());
  // The chip's rows are the view's plus the bar's, which is what `turn_frame` takes out (docs/30, docs/50).
  const uint16_t bar = kernel::bar::height();
  kernel::hand::glyph().clear();

  // **Tres marcs del camí pel panell de les lletres**: the first frame opens the stroke and every frame after is a point of it.
  TEST_ASSERT_TRUE(chip().finger_down(0, 100, static_cast<uint16_t>(top + 100 + bar)));
  turn(20);
  ui::keyboard_owes_paint();
  TEST_ASSERT_TRUE(chip().finger_move(0, 120, static_cast<uint16_t>(top + 120 + bar)));
  turn(20);
  ui::keyboard_owes_paint();
  TEST_ASSERT_TRUE(chip().finger_move(0, 140, static_cast<uint16_t>(top + 140 + bar)));
  turn(20);
  ui::keyboard_owes_paint();
  TEST_ASSERT_EQUAL_UINT16_MESSAGE(3, kernel::hand::glyph().count, "the frames of the stroke did not become points");
  TEST_ASSERT_EQUAL_UINT8(1, kernel::hand::glyph().strokes);

  // **I la pausa de 1,2 segons tanca la lletra**: the glyph is given to the model and the band asks for its turn, o sigui que el que
  // hi havia dibuixat ja no hi és perquè s'ha llegit (docs/30, docs/90).
  TEST_ASSERT_TRUE(chip().finger_up(0));
  turn(20);
  ui::keyboard_owes_paint();
  wait_ms(1300);
  turn(20);
  TEST_ASSERT_TRUE_MESSAGE(ui::keyboard_owes_paint(), "the band did not ask for its turn after the rest");
  TEST_ASSERT_TRUE_MESSAGE(kernel::hand::glyph().empty(), "the letter was not closed after the rest");

  TEST_ASSERT_TRUE(ui::keyboard_hide());
  TEST_ASSERT_TRUE(ui::keyboard_select("qwerty"));
}

// **Un toc a un candidat del peu és una lletra** (0.192.89, l'amo: *«quan dubta posa les opcions sota del camp on puc dibuixar, però no
// semblen botons que es puguin polsar. Fes que siguin botons, i si pico un s'envii»*): the candidates used to be painted in the last rows
// of the glass, which are the strip of the system —`bar::strip_rows()`—, i un dit que hi cau és el gest de la targeta de baix i no
// arriba mai a la banda: el toc no feia res. El peu sencer queda ara per sobre d'aquestes files, i aquest cas ho mesura amb el xip del
// vidre i amb el model de debò (docs/30, docs/50, docs/90).
static void test_a_tap_on_a_candidate_of_the_foot_types_it() {
  boot_with_a_touch_panel();
  chip().reset();
  // **Dos caràcters amb el mateix dibuix**: the model cannot tell them apart, o sigui que la banda dubta i ensenya els candidats
  // —tres caixes que són botons de debò— (docs/30, docs/90).
  kernel::hand::forget(kernel::hand::kLetters);
  const int16_t the_shape[][2] = {{100, 600}, {140, 590}, {170, 610}, {140, 640}, {100, 600}};
  // **El dibuix es raja dins del camp on s'ha fet** (0.195.0): `hand::add` demana la zona de la banda on era la tinta, perquè un `-`
  // al mig del paper i una `_` al peu no són el mateix dibuix. Aquest cas dibuixa a 100..170 × 590..640, o sigui que el camp és una
  // caixa que els conté tots dos (docs/30, docs/90).
  ink::Field the_zone;
  the_zone.x = 0;
  the_zone.y = 560;
  the_zone.w = 540;
  the_zone.h = 160;
  for (uint8_t which = 0; which < 2; ++which) {
    kernel::hand::glyph().clear();
    for (const auto& point : the_shape) kernel::hand::glyph().add(point[0], point[1]);
    TEST_ASSERT_TRUE(kernel::hand::add(kernel::hand::kLetters, (which == 0) ? 'a' : 'b', the_zone));
  }
  TEST_ASSERT_EQUAL_UINT16(2, kernel::hand::examples(kernel::hand::kLetters));

  TEST_ASSERT_TRUE(ui::keyboard_select("handwrite"));
  TEST_ASSERT_TRUE(ui::keyboard_show(ui::kKeyboardAlpha));
  const uint16_t top = static_cast<uint16_t>(ui::canvas().height - ui::keyboard_height());
  const uint16_t bar = kernel::bar::height();

  // **El mateix dibuix, amb el dit**: the band reads it, is not sure, and keeps the glyph for the tap of the person
  // (docs/30). **El dibuix és el de les dues mostres i no una ratlla**: the model compares the shape, the place in its field
  // and the size (`ink::raster`, 0.195.0), o sigui que un traç de dos punts no s'assembla al pentàgon que el cas va
  // ensenyar i la banda deia que no havia llegit res; el dit recorre els cinc punts del mateix dibuix (docs/30, docs/90).
  TEST_ASSERT_TRUE(chip().finger_down(0, 100, static_cast<uint16_t>(600 + bar)));
  turn(20);
  ui::keyboard_owes_paint();
  const int16_t stroke[][2] = {{140, 590}, {170, 610}, {140, 640}, {100, 600}};
  for (const auto& point : stroke) {
    TEST_ASSERT_TRUE(chip().finger_move(0, point[0], static_cast<uint16_t>(point[1] + bar)));
    turn(20);
    ui::keyboard_owes_paint();
  }
  TEST_ASSERT_TRUE(chip().finger_up(0));
  turn(20);
  ui::keyboard_owes_paint();
  wait_ms(1300);
  turn(20);
  TEST_ASSERT_TRUE(ui::keyboard_owes_paint());

  // **El peu, per sobre de la franja**: the first candidate is the box of eight pixels from the left, and it must be a row a finger
  // can reach —the last rows of the glass are the system's— (docs/30, docs/50).
  const uint16_t foot_top = static_cast<uint16_t>(top + 372 - 64 - kernel::bar::strip_rows());
  // **I la caixa del candidat, per sobre de la franja del sistema**: the last `bar::strip_rows()` rows of the view are the strip,
  // o sigui que una caixa que hi cau no es pot polsar (taules: el peu acaba just on comença la franja i la caixa del candidat, que
  // és el que s'ha de poder tocar, queda sencera a dalt) (docs/30, docs/50).
  const uint16_t strip_row = static_cast<uint16_t>(ui::canvas().height - kernel::bar::strip_rows());
  TEST_ASSERT_LESS_THAN_MESSAGE(strip_row, static_cast<uint16_t>(foot_top + 4 + 56),
                                "the box of a candidate of the foot is inside the strip of the system");
  TEST_ASSERT_TRUE(ui::keyboard_touch(20, static_cast<uint16_t>(foot_top + 30), true));
  ui::keyboard_touch(0, 0, false);
  // **I la tria és una mostra nova i etiquetada**, que és el que diu que el toc ha arribat: the glyph goes to the model with the
  // letter of the person and the three boxes go away (docs/30, docs/90).
  TEST_ASSERT_EQUAL_UINT16_MESSAGE(3, kernel::hand::examples(kernel::hand::kLetters),
                                   "the tap on a candidate did not reach the band");
  TEST_ASSERT_TRUE_MESSAGE(kernel::hand::glyph().empty(), "the glyph of the choice was not given back");

  TEST_ASSERT_TRUE(ui::keyboard_hide());
  TEST_ASSERT_TRUE(ui::keyboard_select("qwerty"));
}

int main(int argc, char** argv) {
  (void)argc;
  (void)argv;
  UNITY_BEGIN();
  RUN_TEST(test_a_read_costs_the_bus_it_uses);
  RUN_TEST(test_the_panel_hands_over_one_frame_per_scan);
  RUN_TEST(test_the_panel_reports_the_two_fingers_of_its_configuration);
  RUN_TEST(test_a_finger_that_leaves_is_gone_after_a_scan);
  RUN_TEST(test_a_tap_between_two_reads_is_still_a_frame);
  RUN_TEST(test_a_panel_slower_than_the_turn_answers_nothing_half_the_time);
  RUN_TEST(test_the_kernel_asks_the_glass_once_per_scan);
  RUN_TEST(test_a_swipe_on_a_slow_glass_is_one_gesture);
  RUN_TEST(test_a_still_contact_is_told_as_a_press_and_a_walk_as_one_gesture);
  RUN_TEST(test_a_glass_that_warns_hands_the_frame_on_the_turn_it_lands);
  RUN_TEST(test_the_waits_are_one_switch);
  RUN_TEST(test_a_point_of_the_view_comes_back_to_the_glass);
  RUN_TEST(test_the_kernel_turns_a_finger_into_a_long_press);
  RUN_TEST(test_a_slow_still_press_is_a_tap_and_a_long_is_not);
  RUN_TEST(test_the_path_of_a_finger_is_a_move_a_frame_and_the_drag_is_all_of_it);
  RUN_TEST(test_a_gesture_between_two_taps_is_not_a_double);
  RUN_TEST(test_three_taps_take_the_app_out_of_the_whole_glass);
  RUN_TEST(test_a_page_that_asked_for_the_three_taps_keeps_them_in_the_whole_glass);
  RUN_TEST(test_a_finger_of_the_page_before_does_not_click_the_next_one);
  RUN_TEST(test_a_tap_of_the_empty_glass_is_not_the_new_pages);
  RUN_TEST(test_the_tap_the_queue_owed_is_not_the_next_pages);
  RUN_TEST(test_a_drag_down_from_the_bar_pulls_out_the_card_of_the_system);
  RUN_TEST(test_a_drag_that_begins_on_the_page_is_the_pages);
  RUN_TEST(test_a_tap_on_the_card_leaves_it_and_a_tap_below_takes_it_away);
  RUN_TEST(test_a_swipe_up_from_outside_the_card_puts_it_away);
  RUN_TEST(test_a_pull_of_the_bar_after_a_sleep_still_pulls_the_card_out);
  RUN_TEST(test_a_pull_from_the_top_of_a_whole_glass_gives_the_bar_back);
  RUN_TEST(test_a_glass_that_says_zero_by_zero_still_has_a_bar);
  RUN_TEST(test_a_finger_on_the_paper_becomes_one_line_of_its_frames);
  RUN_TEST(test_two_contacts_of_the_paper_are_two_lines);
  RUN_TEST(test_a_finger_outside_the_box_writes_nothing);
  RUN_TEST(test_the_capture_of_a_page_is_not_the_band_s_to_take_away);
  RUN_TEST(test_the_hand_band_draws_from_the_capture_of_the_glass);
  RUN_TEST(test_a_tap_on_a_candidate_of_the_foot_types_it);
  RUN_TEST(test_a_push_up_from_the_bottom_of_a_whole_glass_gives_the_bar_back);
  return UNITY_END();
}
