// The panel, as the kernel hands it to an app (docs/30).
//
// **Nothing here draws on its own.** There is no splash, no status bar, no clearing the glass when an
// app closes: an app says what to draw and when, and what it leaves on the panel is what stays there.
// That is both the rule the system follows and the cheapest thing an e-ink glass can do —a picture
// that nobody asks to be repainted costs nothing (docs/50).
#ifndef LUNOK_KERNEL_DISPLAY_H
#define LUNOK_KERNEL_DISPLAY_H

#include <stdint.h>

#include "hal/hal.h"

namespace kernel {
namespace display {

// Reads the board's surface. False when this board has no screen (docs/50).
bool boot(hal::IPlatform& platform);
bool available();

uint16_t width();
uint16_t height();
// How many levels the glass has: sixteen on the Paper, black at 0 and white at 15 (docs/50).
uint8_t levels();

// **The one orientation of the system**: how far the content of the glass is turned from the frame the
// touch controller counts in. 0, 90, 180 or 270, and the bar, the view of an app and the fingers all
// read it from here instead of having an opinion of their own (docs/90). On this board it is **90**: the
// chip counts in 540×960 and the glass is 960×540.
uint16_t rotation();
bool set_rotation(uint16_t degrees);

// **Whether a partial paint may start where the change is** (0.179.12): the glass of this project was measured to
// want the left edge of its own image (0.118.7) on a night when a second fault was in the way (0.118.9), and until
// it is asked again every partial paint pays the pixels between the edge and the change —the whole height of the
// page for a cell at the bottom of a launcher—. The kernel does not have an opinion: it asks the glass, and the
// prompt asks with `panel` (docs/30, docs/50).
bool partial_from_the_box();
bool set_partial_from_the_box(bool on);

// **The panel waveform** (0.190.134): the name of the table the driver consults and the change, which is at runtime because the one that
// decides is a pointer. `panel wave tc1|tc2` at the prompt (docs/50, docs/95).
const char* waveform();
bool set_waveform(const char* name);
// **The name of the waveform at this index, or nothing when they are finished** (0.190.135): the prompt lists them with it.
const char* waveform_at(uint8_t index, uint8_t* modes = nullptr, uint8_t* ranges = nullptr);

// **The temperature of the waveform range** (1.0.12): the table of a panel is split by temperature and epdiy asks for one on
// every paint; `panel temp` says which one is in use, holds a number when a person wants to compare two ranges, and lets the glass
// take the measurement back (docs/30, docs/50).
int temperature();
bool temperature_is_measured();
bool temperature_is_held();
bool set_temperature(int celsius);
bool clear_temperature();

// **How the pixels are sent to the controller** (0.189.66): three ways —one transaction per row, bursts, or one bit per pixel— that
// the glass chooses and the prompt changes with `panel flush`. The one the glass does not know how to do is refused and said (docs/50).
hal::FlushStyle flush_style();
bool set_flush_style(hal::FlushStyle style);
// The word of a style and the style of a word, so the prompt and the log speak the same three names (docs/50).
const char* flush_style_name(hal::FlushStyle style);
bool flush_style_of(const char* name, hal::FlushStyle& out);

// **The board's buffer, and it belongs to the system.** An app never touches it: it draws on its own
// canvas and `ui::present` is what composes it here, which is the only way the glass changes
// (docs/30).
hal::ISurface* surface();
// **What it would cost to paint this rectangle, in milliseconds** (0.190.142): the question the UI asks before deciding whether the regions of a
// torn go up as one paint or as several, and the answer comes from the glass because only the glass knows whether the area or the paint is
// what costs (docs/50, docs/95). Zero is a glass that does not know.
uint32_t paint_cost(uint16_t w, uint16_t h, hal::UpdateMode mode);
// The one place a quality name becomes what the controller does: the eight names of the panel's own
// table, and nothing else. An unknown name is refused instead of rounded to a default that would look
// like it worked (docs/30, docs/50).
bool mode_from_name(const char* name, hal::UpdateMode& out);

// Sends what changed on the surface since the last call and asks for it to be painted **with that
// quality**. What changed is the damage the app left there, so a present that follows one region pays
// for one region (docs/30).
bool present(hal::UpdateMode mode);

// **The glass that must not be touched** (0.190.19, the owner: *«When waking up from DeepSleep, if it is an alarm you must not touch the screen at all …
// the process is carried out and we go back to deepsleep without disturbing or spending screen»*). While this switch is on, **every paint stays in memory
// and nothing goes to the panel**: the bar of the boot, the page of a window and anything else paint into the buffer they were given and
// the glass keeps exactly the image the sleep left on it.
//
// It is turned on at the boot of a wake for an alarm —before anything could paint— and off the moment an app claims the front, because a
// page that asks for the glass is a page a person has to see (docs/30, docs/50, docs/60).
void set_the_glass_asleep(bool on);
bool the_glass_is_asleep();

// **The experiment clock** (0.189.74): sending the pixels to the panel is a page of work done at the resting step of
// the processor —the board measures three hundred and twenty milliseconds of a page— and whether that time is the code or the
// memory of the chip is a question only one variable answers: the speed. This asks for the top step for a window that covers
// a paint of this panel and leaves it to the system's own clock to bring it down again (docs/50, docs/95). **It is an
// experiment and not a policy**: a step that stays up is a board burning its battery, and the window below is generous on
// purpose so that no paint is left half way.
// **And the clock of the bus** (0.189.77): `panel bus <mhz>`, so the three numbers of the wire are measured in one session of the
// board and not in three flashes. It is not remembered across a boot either (docs/50).
// **The row gate window** (0.190.57), in nanoseconds: the number that splits the path from white to black into steps, and
// therefore how many greys the glass separates. Zero is a glass that has none (docs/50, docs/95).
// **The VCOM of the glass** (0.190.60), in millivolts: the electrical number that decides how much voltage really reaches the ink.
// Zero is a glass that does not know how to say it (docs/50, docs/95).
uint16_t vcom_mv();
bool set_vcom_mv(uint16_t mv);

uint32_t gate_ns();
bool set_gate_ns(uint32_t ns);

uint32_t bus_mhz();
bool set_bus_mhz(uint32_t mhz);
// **Quatre-cents i no mil cinc-cents** (0.189.79): the window was sized by eye when a paint still cost six hundred and sixty
// milliseconds of preparation; with the bands, the pointers and the bus at twenty-four the worst page the board measures is
// **182 ms**, so four hundred is twice the work and not four times it. What is paid extra is the processor up during
// the ink, which is when it is not needed at all (docs/50, docs/95).
const int32_t kPaintWindowMs = 400;
void hold_for_a_paint();
bool idle();
// **The panel turn** (0.190.140): what a glass has to do when nobody is painting on it —the TPS voltages that are lowered when it has been
// quiet for a while—. The kernel calls it at every round, like the bar and the light (docs/50).
void poll();
// Why the last paint was refused, in the panel's own words (docs/50).
const char* last_error();

}  // namespace display
}  // namespace kernel

#endif  // LUNOK_KERNEL_DISPLAY_H
