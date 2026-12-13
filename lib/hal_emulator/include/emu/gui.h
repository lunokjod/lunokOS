// **The glass of the emulator, in a window** (docs/85).
//
// The emulator's glass is a buffer of four bits per pixel that remembers the rectangle of every paint.
// Without this it is a buffer nobody can look at; with `--gui` the same buffer is copied into a window
// whenever the panel is painted, so what an app draws on the PC is seen instead of guessed.
//
// The backend is SDL2 when the build has it and X11 when it only has Xlib; the pure geometry and colour
// functions live in gui_common.cpp and are the part a test can prove without a screen (docs/85).
//
// It is a window and not a picture: no ink, no ghost, no flicker, and the quality of a paint is not
// drawn any differently because the emulator has no waveform. The window is a way to *look*, and every
// number of how it looks is still the board's (docs/50, docs/85).
#ifndef LUNOK_EMU_GUI_H
#define LUNOK_EMU_GUI_H

#include <stdint.h>

#include "emu/model.h"

namespace emu {

// True when this emulator was built with a window in it. A build without a window backend says so
// instead of failing at the first `--gui` (docs/85).
bool gui_available();

// Opens a window of that size. False when there is no display to open it on, which is not an error of
// the run: the emulator carries on without it.
// (The signature with the keys is at the end of this header, next to the geometry of the strip.)

// **The glass in the colours of the display, which is the part that can be proved.** The buffer is four
// bits per pixel with the left pixel in the high nibble, and the window wants one 32-bit pixel each:
// `gui_expand` is that translation and nothing else, so a test can check it without a screen (docs/50,
// docs/85).
uint32_t gui_level_colour(uint8_t level);
// **`scale` is how many glass pixels one pixel of the window stands for**: 1 is the page as it is, and 2
// is the page at half, which is what a screen smaller than the page gets so that the whole of it fits
// instead of a corner of it (docs/85).
void gui_expand(const uint8_t* packed, uint16_t width, uint16_t height, uint32_t* out, uint8_t scale);

// **Where a pixel of the window lands on the page**, which is the way back from `gui_expand` and the
// only part of the mouse that can be proved without a screen: a window pixel stands for a block of
// `scale` × `scale` page pixels and the finger lands in the middle of it, and a point outside the page is
// pinned to its edge instead of being a finger on no glass (docs/85).
void gui_page_point(int window_x, int window_y, uint8_t scale, uint16_t page_width, uint16_t page_height,
                    uint16_t& out_x, uint16_t& out_y);

// **The turn between the chip of the model and the page** (0.190.283): the GT911 of the emulator counts in the panel's own
// frame —a `Gt911Panel` is 540×960 whatever the page is— and a turned glass draws in another one, so a mouse that landed on
// `gui_page_point` still has to walk back the turn the kernel applies to a finger (`touch.cpp` asks the same pair of frames
// the other way round). `gui_page_turn` is that turn for a page at `degrees`, and it is 270 there because the chip of the
// model is glued to the page the way the one of the Paper is: at 270 the two frames are one and the turn is nothing (docs/50,
// docs/85).
// **The turn the chip of the model is glued to the page at**: at 270 the panel's page is 540×960 and the chip counts in the
// same frame, which is the board this model copies (`kChipPage` is the kernel's name for the same number) (docs/50, docs/85).
constexpr uint16_t kChipPageDegrees = 270;

uint16_t gui_page_turn(uint16_t degrees);
void gui_chip_point(uint16_t page_x, uint16_t page_y, uint16_t page_width, uint16_t page_height,
                    uint16_t page_turn, uint16_t& out_x, uint16_t& out_y);

// **The glass, as it is now.** The buffer is the packed four-bit image the surface keeps, so the window
// costs one conversion per paint and not one per turn (docs/85). `degrees` is the turn the glass is at, which is what lets a
// click on a landscape page land on the row it was aimed at (0.190.283).
void gui_show(const uint8_t* packed, uint16_t width, uint16_t height, uint16_t degrees);

// What the window has to say, without waiting for it: an expose means draw again, and the corner that
// closes it means the run is over.
void gui_pump();

// True once the person closed the window: the run ends as if three ESC had been typed.
bool gui_close_requested();

// **There is an open window and somebody who can click it** (0.190.66): it is the question a sleeping chip asks before it waits for
// a key —a run with no window has nobody to press anything, and waiting for ever is not a model of the hardware but a hung
// process— (docs/85).
bool gui_showing();

// **How many page pixels one pixel of the window stands for**: 1 when the page fitted the screen, 2 or
// more when it had to be cut down to fit, so the run can say what a person is looking at (docs/85).
uint8_t gui_scale();

// **Which side of the page the keys go on, and it is the descriptor of the input that says it**
// (`IInput::face`): a dial on the left or the right face is a column down that side, and a key on the top or
// the front is a row under the page. The emulator places the buttons where the board says they are and does not
// pick a side of its own (docs/50, docs/85).
enum class KeySide : uint8_t { kLeft = 0, kRight = 1, kBottom = 2 };

// **The scale of the window, chosen once**: the one the run asked for (`--gui-scale`, 1 to 4) or, when it
// asked for none —zero—, the smallest that fits a screen of that size with the strip of the keys. It is 1
// when the page fits, 2 when it has to be halved, and the window and the mouse both use this one number.
// The page of the model is 540x960 and does not change; this is only how big it is drawn (docs/85).
uint8_t gui_fit_scale(uint16_t page_width, uint16_t page_height, uint8_t keys, KeySide side,
                      int screen_width, int screen_height, uint8_t requested);

// **The buttons of the case, and not a counter** (0.192.7, the owner: *«the definitions of buttons are: Right part: RESET, POWER … left part:
// BOOT, IO48 … Always define the buttons and show them in the emulator»*): a board can have buttons on **both** faces and some of them are not
// keys of the system at all, so the window takes the model's table (`emu::Button`) and draws one box per button with its name. `keys` and
// `side` above stay as the shape of **one** strip, which is what a board with its keys on one face has.
uint8_t gui_buttons_on(const Button* buttons, uint8_t count, KeySide side);
// The index, inside the table, of the button number `slot` of the face `side`, counting from top to bottom (or from left to right): the place gives the order.
int gui_button_slot(const Button* buttons, uint8_t count, KeySide side, uint8_t slot);
// The rectangle of this button in the window, and `gui_button_at` for the way back: `-1` is no button.
bool gui_button_rect(const Button* buttons, uint8_t count, uint8_t index, uint16_t window_width,
                     uint16_t window_height, int& x, int& y, int& w, int& h);
int gui_button_at(int window_x, int window_y, const Button* buttons, uint8_t count, uint16_t window_width,
                  uint16_t window_height);
uint8_t gui_fit_scale_for(uint16_t page_width, uint16_t page_height, const Button* buttons, uint8_t count,
                          int screen_width, int screen_height, uint8_t requested);

// The buttons are measured in window pixels and not in page pixels: how big a page is scaled to is the
// page's business, and a button that shrinks with it is a button a person cannot hit. Both backends draw
// the same rectangle and the mouse reads the same one (docs/85).
//
// **Small and square** (0.85.1): the mouse of an emulator is a pointer of one pixel and a finger of eighty by fifty was a
// key for a hand that is not there. Forty is enough for the aim of a mouse and it leaves the page the room it had.
const uint16_t kKeyMargin = 6;
const uint16_t kKeyButtonWidth = 40;
const uint16_t kKeyButtonHeight = 40;
const uint16_t kKeyGap = 6;
const uint16_t kKeyStripWidth = static_cast<uint16_t>(kKeyButtonWidth + 2 * kKeyMargin);
const uint16_t kKeyRowHeight = static_cast<uint16_t>(kKeyButtonHeight + 2 * kKeyMargin);

// **The sign on a key** (0.85.1): the dial of the Paper is a wheel and its three spots are up, down and the middle, so
// the buttons draw an arrow, an arrow and a full circle instead of two words and a third. The shapes are here, as runs
// of one pixel, and not in a backend: the two windows draw the same and a test can say where the ink of a key is
// without a screen (docs/85).
const uint8_t kKeyIconRuns = 40;

struct KeyRun {
  uint16_t x;
  uint16_t y;
  uint16_t w;
  uint16_t h;
};

// How many runs the key has: zero for a board of one button, which keeps its word.
uint8_t gui_key_icon(uint8_t count, int key, uint16_t width, uint16_t height, KeyRun* out, uint8_t capacity);

// **The lights of the board, in the window** (0.179.17). The ATOM's one WS2812 and the Matrix's five by five are
// the whole face of those boards, and a window that shows their button and not their light is a window of half a
// board. The band sits **under the page and above the row of keys** —the order of the board's own face: the panel
// of lights on top, the button below— and a window with no page, which is every board of this family that has a
// light, has it at the top. A model with no light (the Paper) has no band at all (docs/50, docs/85).
//
// **The colours are the frame the strip was given at `show()`** and not what the kernel is animating: a WS2812
// latches a frame and what a person sees is that frame, which is the same rule the glass follows.
const uint16_t kLightDot = 12;   // one light, in window pixels
const uint16_t kLightGap = 4;    // the air between two of them
const uint16_t kLightMargin = 6; // the air the band leaves above and below itself

struct LightColour {
  uint8_t red;
  uint8_t green;
  uint8_t blue;
};

// How tall and how wide the band of `count` lights is: **five to a row and as many rows as it takes**, so
// twenty-five is the square of the Matrix's panel and one is a single dot, both in the same box. Zero for a board
// with no light.
uint16_t gui_lights_height(uint8_t count);
uint16_t gui_lights_width(uint8_t count);

// **Where light `index` lands**, in window pixels, inside the **stage**: the part of the window the page and the band
// share, which is the window without the strip of the keys —`stage_x` is where it starts and `stage_w` how wide it is—,
// with the page `page_height` tall above the band. The band is centred in the stage and not in the window, or a column of
// keys on a side would sit on top of the lights of a board with no page. The lights are numbered **row by row from the
// top left**, which is the number `led.pixel` takes (docs/30). False for a light the board has not got.
bool gui_light_place(uint8_t count, uint8_t index, uint16_t stage_x, uint16_t stage_w, uint16_t page_height,
                     uint16_t& x, uint16_t& y);

// **A frame of the strip, to the window.** Called when the strip latches it and not when a pixel is written, and a
// build with no window answers nothing: the colours are copied, the band is painted again and the page is not
// touched (docs/85).
//
// **The window shows a light as its fraction of the board's ceiling and not as the byte the strip was given** (0.179.20):
// the ceiling of the Matrix's panel is **twenty**, the maker's number for a closed case, so a pixel of (20, 20, 0) —the
// whole light of that board— is *darker* than the dark grey of an unlit one and the panel came out as a grid of holes.
// A photograph of a lit panel in a dark room is what the window is, and the ceiling is the exposure: `light_max` is the
// number `led.caps().max` answers on that board (docs/30, docs/85).
void gui_show_lights(const LightColour* lights, uint8_t count);

// **A click of the mouse is a press that lasts at least one turn** (0.179.21). The kernel samples the keys once per turn
// and a click goes down and up inside one single pump of the window —a person's fast click, and a script's click is
// instantaneous—, which is a press nobody sees: the key is back up before the turn that would have read it. The window
// keeps the key down for `kClickHoldMs` and lets it go when a pump asks after that, which is the window's business and
// not the band's: a test sets the level it wants and is not held to a floor (docs/10, docs/50, docs/85).
const uint16_t kClickHoldMs = 40;

struct KeyClick {
  int key = -1;             // the key the mouse is holding, or -1
  uint32_t release_at = 0;  // the millisecond the release may be applied at
  bool waiting = false;     // an up has arrived and is waiting for that millisecond
};

// The down of a key under the mouse, the up of the button, and the release the pump owes. Time is in milliseconds of
// `gui_now_ms` and is a parameter so the three steps can be tried without a window.
void gui_key_click_down(KeyClick& click, int key, uint32_t now_ms);
void gui_key_click_up(KeyClick& click, uint32_t now_ms);
// True once the release is due, and it clears the click: the caller puts the key up and paints it.
bool gui_key_click_due(KeyClick& click, uint32_t now_ms);
// The key the mouse is holding, or -1, which is the key a picture draws as down.
int gui_key_click_held(const KeyClick& click);
// A monotonic count of milliseconds for the window, with no board behind it.
uint32_t gui_now_ms();

// **One window with the glass, the lights and the keys in it** (0.34.0): the page is not covered by anything and
// the buttons are where the board has them. Two windows were two things to place and to look at, and the window
// manager put them where it liked.
//
// `keys` is how many buttons there are —zero is a board with no key— and a click on one is a press and a
// release of that key through the same `press_key` a test uses (docs/50, docs/85). `lights` is how many lights the
// model has, and zero is a board with none. `light_max` is the ceiling of one channel on that board —twenty on the
// Matrix, 255 on the ATOM Lite—, which is the exposure the band is drawn with (0.179.20, see `gui_show_lights`).
//
// `scale` is `--gui-scale`: 1 to 4 draws the page at that many page pixels per window pixel, 2 being the
// page at half, even when the screen would hold it whole; zero is the smallest that fits, which is what a
// window nobody sized wants (docs/85).
bool gui_open(uint16_t width, uint16_t height, const Button* buttons, uint8_t count, uint8_t scale,
              uint8_t lights, uint8_t light_max);

// **Which key a point of the window is on**, and which key a slot of the column or the row is: the dial goes
// up, centre and down from the top, a board of one key has the middle of it, and `-1` is no key at all —
// the gaps between the buttons, the margins of the strip and everything on the page. Both are pure and have
// proof in `test_ui`, because a button that presses the wrong key is a bug nobody sees (docs/85).
int gui_key_at(int window_x, int window_y, uint8_t count, uint16_t window_width, uint16_t window_height,
               KeySide side);
int gui_key_of_slot(uint8_t count, uint8_t slot);
// The word on a key: one button is the whole board, and a dial is up, centre and down from the top.
const char* gui_key_label(uint8_t count, int key);
// The geometry that the drawing and the test agree on: what a column and a row take, where they start in a
// window of that size (both are centred, which is where the keys of the board are on its face).
uint16_t gui_key_strip_width();
uint16_t gui_key_row_height();
uint16_t gui_keys_height(uint8_t count);
uint16_t gui_keys_width(uint8_t count);
int gui_keys_top(uint16_t window_height, uint8_t count);
int gui_keys_left(uint16_t window_width, uint8_t count);

void gui_close();

}  // namespace emu

#endif  // LUNOK_EMU_GUI_H
