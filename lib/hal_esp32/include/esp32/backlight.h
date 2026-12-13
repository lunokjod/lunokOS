// **The backlight of a glass, which is an LED and not a strip** (0.190.99, the owner: *«we have an interface for leds in lunokOS, you know
// how to do it»*). A board may carry one white LED behind its panel and drive it with a PWM: there is no colour and no address in it, that
// is, what `ILed` asks for —one colour per light— has to be translated to **one intensity**, which is what the LED understands.
//
// The map is luminance and not the average: `led.fill(255, 255, 255)` is the maximum, a `fill(0, 0, 0)` is off, and a tone that an app
// asks for is seen with the weight the eye gives it (0.299 of red, 0.587 of green and 0.114 of blue). That way an app that paints its light
// with the same colours as always gets a backlight that responds, without a second API that says the same thing another way
// (docs/30, docs/50).
//
// **The PWM goes at one kilohertz and that is it** (0.190.99): the maker's sheet of this board's PT4103 asks that the regulation signal
// not exceed 1 kHz, and below sight it is not seen flickering. Eight bits of resolution are 256 steps, which is much more than the eye
// distinguishes in a backlight (docs/50).
//
// **And the duty is a straight line, and it stays there** (0.190.102, the owner: *«the led thing has been a bad idea, leave it as before»*). Between them
// there was a perceptual curve over twelve bits with a hardware fade (0.190.100) and it was **not** better: it made the same steps and
// the light went out sooner, so what a person reads worse is a light that does not do what the number says. The straight line
// is what the hardware understands and what the prompt's number means, and the sizes are what they are (docs/30, docs/50).
#ifndef LUNOK_ESP32_BACKLIGHT_H
#define LUNOK_ESP32_BACKLIGHT_H

#include <stdint.h>

#include "hal/hal.h"

namespace hal {

class Backlight : public ILed {
 public:
  // `pin` is the board's, and the channel is this file's: a board has one backlight and it is the only thing it drives with a PWM
  // unless it says otherwise (docs/50).
  explicit Backlight(int pin, uint32_t hz = 1000);

  // **And it is not just any light: it is the glass's** (0.190.106, the owner: *«the led of this board is a backlight»*): the system asks this and
  // knows that this one is the panel's light —the level a person chooses— and not a light that says things (docs/30, docs/50).
  LedRole role() const override { return LedRole::kBacklight; }
  // **One light**, and the ceiling is the PWM's: an app that asks for 255 asks for the maximum this board can give, and one that asks for
  // more gets nothing new (docs/30).
  uint32_t count() override { return 1; }
  uint32_t max_value() override { return 255; }

  bool fill(uint8_t r, uint8_t g, uint8_t b) override;
  bool pixel(uint32_t index, uint8_t r, uint8_t g, uint8_t b) override;
  // **Nothing goes out to the hardware until it is asked for**: what is painted stays in the register and `show` is what moves the duty, which is
  // the same rule as the ATOM's strip (docs/75).
  void show() override;

  // What is set, from 0 to 255, for whoever wants to say it (`led` says what the board has, not what the app has asked for).
  uint8_t level() const { return level_; }

  bool ready() const { return ready_; }

 private:
  static uint8_t luminance_of(uint8_t r, uint8_t g, uint8_t b);
  void put(uint8_t level);

  int pin_;
  uint32_t hz_;
  uint8_t level_ = 0;
  uint8_t shown_ = 0;
  bool ready_ = false;
};

}  // namespace hal

#endif  // LUNOK_ESP32_BACKLIGHT_H
