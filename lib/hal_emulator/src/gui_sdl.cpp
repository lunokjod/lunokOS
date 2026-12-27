// The window of the emulator through SDL2, which is the portable one: X11 is a Linux/Unix detail and SDL
// talks to X11, Wayland, Quartz and the Windows desktop with the same calls (docs/85).
#if defined(LUNOK_GUI_SDL)

#include "emu/gui.h"
#include "emu/hostback.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <SDL.h>

#include "emu/gt911.h"
#include "emu/options.h"

namespace emu {
namespace {

SDL_Window* g_window = nullptr;
SDL_Renderer* g_renderer = nullptr;
SDL_Texture* g_texture = nullptr;
uint32_t* g_pixels = nullptr;
bool g_close_requested = false;
uint16_t g_width = 0;
uint16_t g_height = 0;
// **El gir del vidre** (0.190.283): what the last paint said the page is turned by, which is what a click on a turned page
// needs to land where it was aimed (docs/85).
uint16_t g_turn = kChipPageDegrees;
uint8_t g_scale = 1;
uint8_t g_requested_scale = 0;
bool g_button_down = false;
// **The buttons of the case, in a copy** (0.192.7): `emu::model()` returns the model by value, so a pointer to its keys
// would be left hanging; what is saved is the whole table, which is five buttons at most.
Button g_buttons[kMostButtons];
uint8_t g_button_count = 0;
uint16_t g_win_w = 0;
uint16_t g_win_h = 0;
uint16_t g_page_w = 0;
uint16_t g_page_h = 0;
uint16_t g_page_x = 0;
uint16_t g_page_y = 0;
uint16_t g_stage_w = 0;
uint16_t g_stage_h = 0;
// **The key under the mouse, and how long it stays down** (0.179.21): a click that is shorter than a turn of the
// kernel is a press nobody reads, so the window keeps it down for `kClickHoldMs` (docs/10, docs/85).
KeyClick g_click;

// **The lights of the board, which is the face of an ATOM** (0.179.17): the colours of the last frame the strip latched,
// kept so a redraw paints them again, and the colour of a light that is off (docs/85).
//
// **The off of the window has to be darker than the dimmest light of the board** (0.179.20): it was #242424 —thirty-six—
// while the ceiling of the Matrix's panel is *twenty*, so every colour that panel can show was darker than an unlit light
// and the five by five came out as a grid of holes (the owner: *«I do not see the rainbow app working»*) (docs/50, docs/85).
const uint8_t kMaxLights = 25;
uint8_t g_lights_count = 0;
LightColour g_lights[kMaxLights] = {};
// The ceiling of one channel on this board, which is the exposure the band is drawn with (0.179.20).
uint8_t g_light_max = 255;

#if defined(__ANDROID__)
// **The phone is not the box** (docs/85): a screen has its own size and its own density, and a
// finger finds nothing smaller than 9 mm (docs/93). The page keeps its physical size —540 x 960 at
// 9.2 px/mm is the 4.7 inches of the panel— when the screen holds it, the band of lights follows
// under it, and the buttons of the case go in a row at the bottom, 9 mm high.
const float kPagePxPerMm = 9.2f;
const float kTouchMm = 9.0f;
const float kGapMm = 1.0f;

struct AndroidLayout {
  int screen_w = 0;
  int screen_h = 0;
  float zoom = 1.0f;  // device pixels per page pixel
  int page_x = 0, page_y = 0, page_w = 0, page_h = 0;
  int bar_y = 0;
  int button_w = 0, button_h = 0, button_gap = 0;
};

AndroidLayout g_android;
uint16_t g_page_px_w = 0;
uint16_t g_page_px_h = 0;

void android_layout(uint16_t width, uint16_t height);
void android_draw_lights();
void android_draw_buttons();
int android_button_at(int x, int y);
bool android_page_point(int x, int y, int& px, int& py);
#endif
const uint8_t kLightOffR = 0x0A;
const uint8_t kLightOffG = 0x0A;
const uint8_t kLightOffB = 0x0A;

const uint8_t kCaseR = 0x1B;
const uint8_t kCaseG = 0x1B;
const uint8_t kCaseB = 0x1B;
const uint8_t kKeyFaceR = 0x2F;
const uint8_t kKeyFaceG = 0x2F;
const uint8_t kKeyFaceB = 0x2F;
const uint8_t kKeyEdgeR = 0x6E;
const uint8_t kKeyEdgeG = 0x6E;
const uint8_t kKeyEdgeB = 0x6E;
const uint8_t kKeyTextR = 0xE8;
const uint8_t kKeyTextG = 0xE8;
const uint8_t kKeyTextB = 0xE8;
const uint8_t kKeyPressedR = 0xEF;
const uint8_t kKeyPressedG = 0xEA;
const uint8_t kKeyPressedB = 0xDE;
const uint8_t kKeyPressedTextR = 0x1A;
const uint8_t kKeyPressedTextG = 0x1B;
const uint8_t kKeyPressedTextB = 0x18;

void set_colour(uint8_t r, uint8_t g, uint8_t b) { SDL_SetRenderDrawColor(g_renderer, r, g, b, 255); }

// **A five by seven face for the words on the keys**, so a portable window needs no font library: the
// labels are four short words and the buttons are the only text in the window (docs/85).
struct Glyph {
  char letter;
  uint8_t rows[7];
};

const Glyph kGlyphs[] = {
    {'B', {0x1E, 0x11, 0x11, 0x1E, 0x11, 0x11, 0x1E}},
    {'C', {0x0F, 0x10, 0x10, 0x10, 0x10, 0x10, 0x0F}},
    {'D', {0x1E, 0x11, 0x11, 0x11, 0x11, 0x11, 0x1E}},
    {'E', {0x1F, 0x10, 0x10, 0x1E, 0x10, 0x10, 0x1F}},
    {'I', {0x1F, 0x04, 0x04, 0x04, 0x04, 0x04, 0x1F}},
    {'N', {0x11, 0x19, 0x15, 0x13, 0x11, 0x11, 0x11}},
    {'O', {0x0E, 0x11, 0x11, 0x11, 0x11, 0x11, 0x0E}},
    {'P', {0x1E, 0x11, 0x11, 0x1E, 0x10, 0x10, 0x10}},
    {'R', {0x1E, 0x11, 0x11, 0x1E, 0x14, 0x12, 0x11}},
    {'S', {0x0F, 0x10, 0x10, 0x0E, 0x01, 0x01, 0x1E}},
    {'T', {0x1F, 0x04, 0x04, 0x04, 0x04, 0x04, 0x04}},
    {'U', {0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x0E}},
    {'W', {0x11, 0x11, 0x11, 0x15, 0x15, 0x1B, 0x11}},
    {'4', {0x02, 0x06, 0x0A, 0x12, 0x1F, 0x02, 0x02}},
    {'8', {0x0E, 0x11, 0x11, 0x0E, 0x11, 0x11, 0x0E}},
};

const Glyph* glyph_of(char letter) {
  for (size_t i = 0; i < sizeof(kGlyphs) / sizeof(kGlyphs[0]); ++i) {
    if (kGlyphs[i].letter == letter) return &kGlyphs[i];
  }
  return nullptr;
}

int text_width(const char* text, int scale) {
  const int length = static_cast<int>(strlen(text));
  if (length == 0) return 0;
  return (length * 5 + (length - 1)) * scale;
}

void draw_text(const char* text, int x, int y, int scale) {
  int at = x;
  for (const char* p = text; *p != '\0'; ++p) {
    const char letter = (*p >= 'a' && *p <= 'z') ? static_cast<char>(*p - 'a' + 'A') : *p;
    const Glyph* glyph = glyph_of(letter);
    if (glyph != nullptr) {
      for (int row = 0; row < 7; ++row) {
        for (int column = 0; column < 5; ++column) {
          if ((glyph->rows[row] & (1U << (4 - column))) == 0) continue;
          SDL_Rect pixel = {at + column * scale, y + row * scale, scale, scale};
          SDL_RenderFillRect(g_renderer, &pixel);
        }
      }
    }
    at += 6 * scale;
  }
}

// **The band of lights** (0.179.17), under the page and above the row of keys: one dot per light, in the colour the
// strip was given, and a dark dot for one that is off so the panel reads as a panel. A light is drawn two pixels inside
// its box, which is what makes two neighbours of the same colour two lights and not one long bar (docs/85).
void draw_lights() {
  if (g_renderer == nullptr || g_lights_count == 0) return;
  const int band_h = static_cast<int>(gui_lights_height(g_lights_count));
  if (band_h <= 0) return;
  set_colour(kCaseR, kCaseG, kCaseB);
  SDL_Rect band = {g_page_x, g_page_h, g_stage_w, band_h};
  SDL_RenderFillRect(g_renderer, &band);
  for (uint8_t light = 0; light < g_lights_count; ++light) {
    uint16_t x = 0;
    uint16_t y = 0;
    if (!gui_light_place(g_lights_count, light, g_page_x, g_stage_w, g_page_h, x, y)) continue;
    const LightColour colour = g_lights[light];
    if ((colour.red | colour.green | colour.blue) != 0) {
      // **The exposure is the ceiling of the board** (0.179.20): twenty out of twenty is a full colour, which is the light
      // a person sees in a dark room, and it is the only way the panel of the Matrix is not a grid of almost black dots.
      const unsigned red = static_cast<unsigned>(colour.red) * 255u / g_light_max;
      const unsigned green = static_cast<unsigned>(colour.green) * 255u / g_light_max;
      const unsigned blue = static_cast<unsigned>(colour.blue) * 255u / g_light_max;
      set_colour(static_cast<uint8_t>(red > 255u ? 255u : red), static_cast<uint8_t>(green > 255u ? 255u : green),
                 static_cast<uint8_t>(blue > 255u ? 255u : blue));
    } else {
      set_colour(kLightOffR, kLightOffG, kLightOffB);
    }
    SDL_Rect dot = {x + 2, y + 2, kLightDot - 4, kLightDot - 4};
    SDL_RenderFillRect(g_renderer, &dot);
  }
}

// **The release the pump owes** (0.179.21): a click is kept down for `kClickHoldMs` so that a turn of the kernel reads it,
// and this is the pump that puts it back up —the mouse has already been lifted and no more events are coming— (docs/85).
// **A button of the window, each one with its job** (0.192.7): only the one that is a key of the kernel goes through the path of the keys; the
// `RESET` restarts the board, the `BOOT` counts as a press (it wakes a sleeping chip) and what is nothing does nothing (docs/50, docs/85).
void press_button_of(uint8_t at) {
  if (at >= g_button_count) return;
  const Button& one = g_buttons[at];
  switch (one.role) {
    case ButtonRole::kKey:
      if (one.key == 0xFF) return;
      press_key(one.key, true);
      gui_key_click_down(g_click, one.key, gui_now_ms());
      return;
    case ButtonRole::kReset:
      press_reset();
      return;
    case ButtonRole::kBoot:
      press_boot();
      return;
    default:
      return;
  }
}

void draw_keys();
void release_the_click_if_due() {
  const int key = gui_key_click_held(g_click);
  if (key < 0) return;
  if (!gui_key_click_due(g_click, gui_now_ms())) return;
  press_key(key, false);
  draw_keys();
}

void draw_keys() {
  if (g_renderer == nullptr || g_button_count == 0) return;
  for (uint8_t i = 0; i < g_button_count; ++i) {
    int x = 0;
    int y = 0;
    int w = 0;
    int h = 0;
    if (!gui_button_rect(g_buttons, g_button_count, i, g_win_w, g_win_h, x, y, w, h)) continue;
    const Button& one = g_buttons[i];
    // **A button that is not a key of the system never goes off** (0.192.7): the RESET restarts and the IO48 does nothing, so there is no
    // state to show; what does light up is `POWER`, which is the key the kernel reads (docs/85).
    const bool down = (one.role == ButtonRole::kKey) && one.key != 0xFF && key_down(one.key);
    SDL_Rect face = {x, y, kKeyButtonWidth, kKeyButtonHeight};
    if (down) {
      set_colour(kKeyPressedR, kKeyPressedG, kKeyPressedB);
    } else {
      set_colour(kKeyFaceR, kKeyFaceG, kKeyFaceB);
    }
    SDL_RenderFillRect(g_renderer, &face);
    if (down) {
      set_colour(kKeyPressedTextR, kKeyPressedTextG, kKeyPressedTextB);
    } else {
      set_colour(kKeyEdgeR, kKeyEdgeG, kKeyEdgeB);
    }
    SDL_RenderDrawRect(g_renderer, &face);
    if (down) {
      set_colour(kKeyPressedTextR, kKeyPressedTextG, kKeyPressedTextB);
    } else {
      set_colour(kKeyTextR, kKeyTextG, kKeyTextB);
    }
    // **The name written on the case** (0.192.7): `RESET`, `POWER`, `BOOT`, `IO48`, `PWR`, `UP`, `DOWN`, `BUTTON` — the name of the button
    // and not a word the code invents, because a person looking at the window has to know what they are pressing (docs/85).
    const char* label = one.name;
    const int scale = 1;
    draw_text(label, x + (kKeyButtonWidth - text_width(label, scale)) / 2,
              y + (kKeyButtonHeight - 7 * scale) / 2, scale);
  }
}

// **The page the texture holds is uploaded again when the window comes back** (26/12/2026, the owner: *«Al tornar a lunokOS
// des d'una altra app... l'app lunokOS es queda en negre»*): the graphics context of Android is lost while the app is behind
// another one and the texture is left without its content, while the plane of the window (`g_pixels`) is kept here. Uploading
// it again is what makes the page that was there show at once, and not when the clock of the bar paints it again (docs/85).
void upload_the_page() {
  if (g_texture == nullptr || g_pixels == nullptr || g_page_w <= 0 || g_page_h <= 0) return;
  SDL_UpdateTexture(g_texture, nullptr, g_pixels, g_page_w * static_cast<int>(sizeof(uint32_t)));
}

void redraw() {
  if (g_renderer == nullptr) return;
  set_colour(kCaseR, kCaseG, kCaseB);
  SDL_RenderClear(g_renderer);
#if defined(__ANDROID__)
  if (g_texture != nullptr && g_android.page_w > 0 && g_android.page_h > 0) {
    SDL_Rect page = {g_android.page_x, g_android.page_y, g_android.page_w, g_android.page_h};
    SDL_RenderCopy(g_renderer, g_texture, nullptr, &page);
  }
  android_draw_lights();
  android_draw_buttons();
#else
  // A frame of the strip may have painted the band since the last redraw, so the page is copied over it and not the
  // other way round (docs/85).
  if (g_texture != nullptr) {
    SDL_Rect page = {g_page_x, g_page_y, g_page_w, g_page_h};
    SDL_RenderCopy(g_renderer, g_texture, nullptr, &page);
  }
  draw_lights();
  draw_keys();
#endif
  SDL_RenderPresent(g_renderer);
}

// **A mouse on the window is a finger on the glass**, the same way it is in the X11 backend: a press
// inside the page is a finger down, a move while held is a finger moving, and a release lifts it (docs/50,
// docs/85).
void put_the_finger(int window_x, int window_y, bool moving) {
  if (!options().touch) return;
  Gt911Panel* panel = touch_panel();
  if (panel == nullptr) return;
  uint16_t x = 0;
  uint16_t y = 0;
  gui_page_point(window_x, window_y, g_scale, g_width, g_height, x, y);
  // **A turned page is walked back to the frame of the chip** (0.190.283), the same way the X11 backend does it (docs/50).
  uint16_t chip_x = 0;
  uint16_t chip_y = 0;
  gui_chip_point(x, y, g_width, g_height, gui_page_turn(g_turn), chip_x, chip_y);
  if (moving) {
    panel->finger_move(0, chip_x, chip_y);
  } else {
    panel->finger_down(0, chip_x, chip_y);
  }
}

void lift_the_finger() {
  if (!options().touch) return;
  Gt911Panel* panel = touch_panel();
  if (panel != nullptr) panel->finger_up(0);
}

bool on_the_page(int x, int y) {
  return x >= g_page_x && x < g_page_x + g_page_w && y >= g_page_y && y < g_page_y + g_page_h;
}

#if defined(__ANDROID__)

// **The layout of the phone**, in device pixels: the page in the middle, the band of lights under it
// and the buttons of the case in a row at the bottom (docs/85, docs/93).
void android_layout(uint16_t width, uint16_t height) {
  g_page_px_w = width;
  g_page_px_h = height;
  AndroidLayout out;
  SDL_GetWindowSize(g_window, &out.screen_w, &out.screen_h);
  if (out.screen_w <= 0 || out.screen_h <= 0) {
    g_android = out;
    return;
  }
  float ddpi = 0.0f, hdpi = 0.0f, vdpi = 0.0f;
  float px_per_mm = kPagePxPerMm;
  if (SDL_GetDisplayDPI(0, &ddpi, &hdpi, &vdpi) == 0 && hdpi > 0.0f) px_per_mm = hdpi / 25.4f;
  out.button_h = static_cast<int>(kTouchMm * px_per_mm + 0.5f);
  out.button_gap = static_cast<int>(kGapMm * px_per_mm + 0.5f);
  const int bar_h = (g_button_count > 0) ? (out.button_h + 2 * out.button_gap) : 0;
  const float band_host = (g_lights_count > 0) ? static_cast<float>(gui_lights_height(g_lights_count)) : 0.0f;

  float zoom = px_per_mm / kPagePxPerMm;
  if (width > 0 && height > 0) {
    const float fit_w = static_cast<float>(out.screen_w) / static_cast<float>(width);
    if (zoom > fit_w) zoom = fit_w;
    const float room_h = static_cast<float>(out.screen_h - bar_h) - band_host * zoom;
    if (room_h < static_cast<float>(height) * zoom) zoom = room_h / static_cast<float>(height);
    if (zoom < 0.05f) zoom = 0.05f;
  }
  out.zoom = zoom;
  out.page_w = static_cast<int>(width * zoom + 0.5f);
  out.page_h = static_cast<int>(height * zoom + 0.5f);
  const int band_h = static_cast<int>(band_host * zoom + 0.5f);
  const int stack = out.page_h + band_h + bar_h;
  int top = (out.screen_h - stack) / 2;
  if (top < 0) top = 0;
  out.page_x = (out.screen_w - out.page_w) / 2;
  out.page_y = top;
  out.bar_y = top + out.page_h + band_h;
  if (g_button_count > 0) {
    const int n = g_button_count;
    int button_w = (out.screen_w - (n + 1) * out.button_gap) / n;
    if (button_w < out.button_h) button_w = out.button_h;
    out.button_w = button_w;
  }
  g_android = out;
}

bool android_button_rect(int index, int& x, int& y, int& w, int& h) {
  if (index < 0 || index >= g_button_count || g_android.button_w <= 0) return false;
  const int n = g_button_count;
  const int total = n * g_android.button_w + (n - 1) * g_android.button_gap;
  const int left = (g_android.screen_w - total) / 2;
  x = left + index * (g_android.button_w + g_android.button_gap);
  y = g_android.bar_y + g_android.button_gap;
  w = g_android.button_w;
  h = g_android.button_h;
  return true;
}

int android_button_at(int x, int y) {
  for (uint8_t i = 0; i < g_button_count; ++i) {
    int bx = 0, by = 0, bw = 0, bh = 0;
    if (!android_button_rect(i, bx, by, bw, bh)) continue;
    if (x >= bx && x < bx + bw && y >= by && y < by + bh) return i;
  }
  return -1;
}

// **A point of the screen to a pixel of the page**: the phone's surface can be any number of times
// the page, and the page keeps counting its own 540 by 960 (docs/85).
bool android_page_point(int x, int y, int& px, int& py) {
  if (g_android.page_w <= 0 || g_android.page_h <= 0) return false;
  if (x < g_android.page_x || x >= g_android.page_x + g_android.page_w) return false;
  if (y < g_android.page_y || y >= g_android.page_y + g_android.page_h) return false;
  px = (x - g_android.page_x) * static_cast<int>(g_page_px_w) / g_android.page_w;
  py = (y - g_android.page_y) * static_cast<int>(g_page_px_h) / g_android.page_h;
  return true;
}

void android_draw_lights() {
  if (g_renderer == nullptr || g_lights_count == 0) return;
  for (uint8_t light = 0; light < g_lights_count; ++light) {
    uint16_t hx = 0;
    uint16_t hy = 0;
    if (!gui_light_place(g_lights_count, light, 0, g_page_px_w, g_page_px_h, hx, hy)) continue;
    const int dot = static_cast<int>(kLightDot * g_android.zoom + 0.5f);
    if (dot <= 0) continue;
    const int x = g_android.page_x + static_cast<int>(hx * g_android.zoom);
    const int y = g_android.page_y + static_cast<int>(hy * g_android.zoom);
    const LightColour colour = g_lights[light];
    if ((colour.red | colour.green | colour.blue) != 0) {
      const unsigned red = static_cast<unsigned>(colour.red) * 255u / g_light_max;
      const unsigned green = static_cast<unsigned>(colour.green) * 255u / g_light_max;
      const unsigned blue = static_cast<unsigned>(colour.blue) * 255u / g_light_max;
      set_colour(static_cast<uint8_t>(red > 255u ? 255u : red), static_cast<uint8_t>(green > 255u ? 255u : green),
                 static_cast<uint8_t>(blue > 255u ? 255u : blue));
    } else {
      set_colour(kLightOffR, kLightOffG, kLightOffB);
    }
    const int inset = dot / 6;
    SDL_Rect r = {x + inset, y + inset, dot - 2 * inset, dot - 2 * inset};
    SDL_RenderFillRect(g_renderer, &r);
  }
}

void android_draw_buttons() {
  if (g_renderer == nullptr || g_button_count == 0) return;
  for (uint8_t i = 0; i < g_button_count; ++i) {
    int x = 0, y = 0, w = 0, h = 0;
    if (!android_button_rect(i, x, y, w, h)) continue;
    const Button& one = g_buttons[i];
    const bool down = (one.role == ButtonRole::kKey) && one.key != 0xFF && key_down(one.key);
    SDL_Rect face = {x, y, w, h};
    if (down) {
      set_colour(kKeyPressedR, kKeyPressedG, kKeyPressedB);
    } else {
      set_colour(kKeyFaceR, kKeyFaceG, kKeyFaceB);
    }
    SDL_RenderFillRect(g_renderer, &face);
    if (down) {
      set_colour(kKeyPressedTextR, kKeyPressedTextG, kKeyPressedTextB);
    } else {
      set_colour(kKeyEdgeR, kKeyEdgeG, kKeyEdgeB);
    }
    SDL_RenderDrawRect(g_renderer, &face);
    if (down) {
      set_colour(kKeyPressedTextR, kKeyPressedTextG, kKeyPressedTextB);
    } else {
      set_colour(kKeyTextR, kKeyTextG, kKeyTextB);
    }
    const char* label = one.name;
    const int pad = h / 8;
    int scale = 1;
    while (scale < 12 && text_width(label, scale + 1) <= w - 2 * pad && 7 * (scale + 1) <= h - 2 * pad) ++scale;
    draw_text(label, x + (w - text_width(label, scale)) / 2, y + (h - 7 * scale) / 2, scale);
  }
}

#endif  // __ANDROID__

}  // namespace

bool gui_available() { return true; }

bool gui_open(uint16_t width, uint16_t height, const Button* buttons, uint8_t count, uint8_t scale,
              uint8_t lights, uint8_t light_max) {
  if (g_window != nullptr) return true;
  if (width == 0 || height == 0) {
    width = 0;
    height = 0;
  }
  if (width == 0 && count == 0 && lights == 0) return false;
#if defined(__ANDROID__)
  // **The board goes on running when the phone puts the app behind** (27/12/2026): SDL2 blocks its event loop while the
  // activity is paused, and a board that stops is a board that cannot do anything for the phone —an app of this system
  // reads the tree of the window in front and sends it an event, and the window in front is another app only while this
  // one is behind (docs/30, docs/85, docs/86). The hint has to be set before SDL is initialized.
  SDL_SetHint(SDL_HINT_ANDROID_BLOCK_ON_PAUSE, "0");
#endif
  if (SDL_Init(SDL_INIT_VIDEO) != 0) return false;

#if !defined(__ANDROID__)
  SDL_DisplayMode mode;
  if (SDL_GetDesktopDisplayMode(0, &mode) != 0) {
    SDL_Quit();
    return false;
  }
#endif

  g_requested_scale = scale;
  g_width = width;
  g_height = height;
  // **The buttons of the case, and they can be on both faces** (0.192.7): the window takes a strip on the left, a strip on the right and a row
  // under the page, per the face each button is on, and the page keeps the room between them.
  g_button_count = (count > kMostButtons) ? kMostButtons : count;
  for (uint8_t i = 0; i < g_button_count; ++i) g_buttons[i] = buttons[i];
#if defined(__ANDROID__)
  // The texture is the page itself (one page pixel per pixel) and `android_layout` decides how big
  // it lands on the phone's surface.
  g_scale = 1;
  g_page_w = width;
  g_page_h = height;
  g_page_x = 0;
  g_page_y = 0;
  g_stage_w = width;
  g_stage_h = height;
  g_win_w = width;
  g_win_h = height;
  g_lights_count = (lights > kMaxLights) ? kMaxLights : lights;
  g_light_max = (light_max == 0) ? 255 : light_max;
  g_window = SDL_CreateWindow("lunokOS", 0, 0, width, height, SDL_WINDOW_SHOWN | SDL_WINDOW_FULLSCREEN);
#else
  const bool has_left = gui_buttons_on(g_buttons, g_button_count, KeySide::kLeft) > 0;
  const bool has_right = gui_buttons_on(g_buttons, g_button_count, KeySide::kRight) > 0;
  const bool has_row = gui_buttons_on(g_buttons, g_button_count, KeySide::kBottom) > 0;
  const int strip_w = (has_left ? static_cast<int>(gui_key_strip_width()) : 0) +
                      (has_right ? static_cast<int>(gui_key_strip_width()) : 0);
  const int strip_h = has_row ? static_cast<int>(gui_key_row_height()) : 0;
  g_scale = gui_fit_scale_for(width, height, g_buttons, g_button_count, mode.w, mode.h, scale);
  g_page_w = (width == 0) ? 0 : static_cast<uint16_t>((width + g_scale - 1) / g_scale);
  g_page_h = (height == 0) ? 0 : static_cast<uint16_t>((height + g_scale - 1) / g_scale);
  g_page_x = static_cast<uint16_t>(has_left ? gui_key_strip_width() : 0);
  g_page_y = 0;
  // **The band of lights is the third part of the window** (0.179.17): under the page and above the row of keys, so the
  // face of the board reads as the board —the panel of lights, then the button— and a model with no glass has it at the
  // top (docs/85). The page and the band share the **stage**, which is the window without the strip of the keys: a column
  // on a side makes the window wider and the lights stay in the part the page would have had, instead of being drawn over
  // the buttons.
  g_lights_count = (lights > kMaxLights) ? kMaxLights : lights;
  // **The exposure of the band** (0.179.20): the ceiling of one channel on this board, so a light at its own top is a
  // full colour in the window and not a byte of twenty out of two hundred and fifty-five. Zero is a board that says
  // nothing and is taken as a full range, which is what a light of 255 already is.
  g_light_max = (light_max == 0) ? 255 : light_max;
  const int lights_w = static_cast<int>(gui_lights_width(g_lights_count));
  const int lights_h = static_cast<int>(gui_lights_height(g_lights_count));
  const int row_w = has_row ? static_cast<int>(gui_keys_width(gui_buttons_on(g_buttons, g_button_count, KeySide::kBottom))) : 0;
  g_stage_w = static_cast<uint16_t>(g_page_w);
  if (lights_w > static_cast<int>(g_stage_w)) g_stage_w = static_cast<uint16_t>(lights_w);
  if (row_w > static_cast<int>(g_stage_w)) g_stage_w = static_cast<uint16_t>(row_w);
  // **And the stage is at least as tall as a column of keys**: a board of one light and one key on its side would
  // otherwise open a window of twenty-four pixels with a button of forty hanging out of it (found on the window, 12/11).
  const uint8_t most_in_a_column = (gui_buttons_on(g_buttons, g_button_count, KeySide::kLeft) >
                                    gui_buttons_on(g_buttons, g_button_count, KeySide::kRight))
                                       ? gui_buttons_on(g_buttons, g_button_count, KeySide::kLeft)
                                       : gui_buttons_on(g_buttons, g_button_count, KeySide::kRight);
  const int column_h = static_cast<int>(gui_keys_height(most_in_a_column));
  g_stage_h = static_cast<uint16_t>(g_page_h + lights_h);
  if (column_h > static_cast<int>(g_stage_h)) g_stage_h = static_cast<uint16_t>(column_h);
  g_win_w = static_cast<uint16_t>(strip_w + g_stage_w);
  g_win_h = static_cast<uint16_t>(strip_h + g_stage_h);
  // A row of keys under a stage of nothing is still a window, and so is a panel of lights with no key.
  if (g_win_w == 0) g_win_w = static_cast<uint16_t>(gui_keys_width(most_in_a_column) + 2 * kKeyMargin);
  if (g_win_h == 0) g_win_h = static_cast<uint16_t>(gui_keys_height(most_in_a_column) + 2 * kKeyMargin);

  g_window = SDL_CreateWindow("lunokOS", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, g_win_w,
                              g_win_h, SDL_WINDOW_SHOWN);
#endif
  if (g_window == nullptr) {
    SDL_Quit();
    return false;
  }
#if defined(__ANDROID__)
  android_layout(width, height);
#endif
  g_renderer = SDL_CreateRenderer(g_window, -1, SDL_RENDERER_ACCELERATED);
  if (g_renderer == nullptr) g_renderer = SDL_CreateRenderer(g_window, -1, SDL_RENDERER_SOFTWARE);
  if (g_renderer == nullptr) {
    gui_close();
    return false;
  }

  if (g_page_w > 0 && g_page_h > 0) {
    g_pixels = static_cast<uint32_t*>(calloc(static_cast<size_t>(g_page_w) * g_page_h, sizeof(uint32_t)));
    if (g_pixels == nullptr) {
      gui_close();
      return false;
    }
    for (size_t i = 0; i < static_cast<size_t>(g_page_w) * g_page_h; ++i) g_pixels[i] = gui_level_colour(15);
    g_texture = SDL_CreateTexture(g_renderer, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STREAMING,
                                  g_page_w, g_page_h);
    if (g_texture == nullptr) {
      gui_close();
      return false;
    }
    SDL_SetTextureBlendMode(g_texture, SDL_BLENDMODE_NONE);
    SDL_UpdateTexture(g_texture, nullptr, g_pixels, g_page_w * static_cast<int>(sizeof(uint32_t)));
  }
  redraw();
  return true;
}

void gui_show(const uint8_t* packed, uint16_t width, uint16_t height, uint16_t degrees) {
  g_turn = degrees;
  if (g_window == nullptr || packed == nullptr) return;
  if (width != g_width || height != g_height) {
    const uint8_t requested = g_requested_scale;
    // **The colours of the lights outlive the window**: the strip is still latched and a window made again for a turned
    // page shows the frame that is on the board (docs/85).
    const uint8_t lights = g_lights_count;
    gui_close();
    if (!gui_open(width, height, g_buttons, g_button_count, requested, lights, g_light_max)) return;
  }
  if (g_texture == nullptr) return;
  gui_expand(packed, width, height, g_pixels, g_scale);
  SDL_UpdateTexture(g_texture, nullptr, g_pixels, g_page_w * static_cast<int>(sizeof(uint32_t)));
  redraw();
}

void gui_show_lights(const LightColour* lights, uint8_t count) {
  if (g_renderer == nullptr || lights == nullptr) return;
  const uint8_t kept = (count > g_lights_count) ? g_lights_count : count;
  for (uint8_t light = 0; light < kept; ++light) g_lights[light] = lights[light];
#if defined(__ANDROID__)
  android_draw_lights();
#else
  draw_lights();
#endif
  SDL_RenderPresent(g_renderer);
}

void gui_pump() {
  if (g_window == nullptr) return;
  release_the_click_if_due();
  SDL_Event event;
  while (SDL_PollEvent(&event) != 0) {
    if (event.type == SDL_QUIT) {
      g_close_requested = true;
    } else if (event.type == SDL_WINDOWEVENT && event.window.event == SDL_WINDOWEVENT_CLOSE) {
      g_close_requested = true;
    } else if (event.type == SDL_WINDOWEVENT && event.window.event == SDL_WINDOWEVENT_EXPOSED) {
      // **The window that comes back asks for the page**: the texture has lost its content and the plane has it (docs/85).
      upload_the_page();
      redraw();
    } else if (event.type == SDL_APP_DIDENTERFOREGROUND) {
      // **And when the app comes back from behind another one** (Android): the same, which is what stops the black screen.
      upload_the_page();
      redraw();
#if defined(__ANDROID__)
    } else if (event.type == SDL_KEYDOWN && event.key.keysym.sym == SDLK_AC_BACK) {
      // **The back of the system, which is a key of the board that this model does not have**: Android
      // hands the back over as a key the window hears, and it is the host that asks the kernel for it
      // (`emu::ask_the_back`, docs/85). The home and the recent-apps of the phone are not the board's.
      emu::ask_the_back();
#endif
    } else if (event.type == SDL_MOUSEBUTTONDOWN && event.button.button == SDL_BUTTON_LEFT) {
      // **Every button does what it does on the board** (0.192.7): `POWER` is a key of the kernel, `RESET` restarts the board, `BOOT` is no
      // key while the board runs and `IO48` is nothing. What is not a key does not go through the path of the keys (docs/50, docs/85).
#if defined(__ANDROID__)
      // SDL turns the finger into the mouse of the window: the buttons are the row of the case under
      // the page and a point of the page is walked back to its own 540 by 960 (docs/85).
      const int at = android_button_at(event.button.x, event.button.y);
      if (at >= 0) {
        press_button_of(at);
        redraw();
      } else {
        int px = 0;
        int py = 0;
        if (android_page_point(event.button.x, event.button.y, px, py)) {
          put_the_finger(px, py, false);
          g_button_down = true;
        }
      }
#else
      const int at = gui_button_at(event.button.x, event.button.y, g_buttons, g_button_count, g_win_w, g_win_h);
      if (at >= 0) {
        press_button_of(at);
        redraw();
        if (options().verbose) {
          fprintf(stderr, "gui: button %d (%s) down\n", at, g_buttons[at].name);
        }
      } else if (on_the_page(event.button.x, event.button.y)) {
        put_the_finger(event.button.x - static_cast<int>(g_page_x),
                       event.button.y - static_cast<int>(g_page_y), false);
        g_button_down = true;
      }
#endif
    } else if (event.type == SDL_MOUSEMOTION && g_button_down) {
#if defined(__ANDROID__)
      int px = 0;
      int py = 0;
      if (android_page_point(event.motion.x, event.motion.y, px, py)) put_the_finger(px, py, true);
#else
      put_the_finger(event.motion.x - static_cast<int>(g_page_x),
                     event.motion.y - static_cast<int>(g_page_y), true);
#endif
    } else if (event.type == SDL_MOUSEBUTTONUP && event.button.button == SDL_BUTTON_LEFT) {
      if (gui_key_click_held(g_click) >= 0) {
        gui_key_click_up(g_click, gui_now_ms());
        if (options().verbose) {
          // **The same line as the X11 window** (0.200.15): `g_keys_count` disappeared with the buttons of the case (0.192.7) and
          // this `fprintf` stayed there; since `gui_sdl.cpp` is only compiled when there is SDL2, the CI —which does not have it— did not see it and
          // the emulator could not be compiled on a machine with SDL2 (docs/80, docs/85).
          fprintf(stderr, "gui: key %d up\n", gui_key_click_held(g_click));
        }
        release_the_click_if_due();
        redraw();
      } else if (g_button_down) {
        g_button_down = false;
        lift_the_finger();
      }
    }
  }
}

bool gui_close_requested() { return g_close_requested; }

bool gui_showing() { return g_window != nullptr; }

uint8_t gui_scale() { return (g_window != nullptr) ? g_scale : 0; }

void gui_close() {
  // A key the pointer was holding is let go: a window that goes away with a key down would leave the emulator with a key
  // nobody can lift, and the same goes for a finger the pointer was dragging (docs/85).
  if (gui_key_click_held(g_click) >= 0) press_key(gui_key_click_held(g_click), false);
  g_click = KeyClick();
  if (g_button_down) {
    lift_the_finger();
    g_button_down = false;
  }
  if (g_texture != nullptr) {
    SDL_DestroyTexture(g_texture);
    g_texture = nullptr;
  }
  free(g_pixels);
  g_pixels = nullptr;
  if (g_renderer != nullptr) {
    SDL_DestroyRenderer(g_renderer);
    g_renderer = nullptr;
  }
  if (g_window != nullptr) {
    SDL_DestroyWindow(g_window);
    g_window = nullptr;
  }
#if defined(__ANDROID__)
  g_android = AndroidLayout();
#endif
  SDL_Quit();
}

}  // namespace emu

#endif  // LUNOK_GUI_SDL
