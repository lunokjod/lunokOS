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

// **La forma d'ona del panell** (0.190.134): el nom de la taula que el driver consulta i el canvi, que és en calent perquè el que
// decideix és un punter. `panel wave tc1|tc2` al prompt (docs/50, docs/95).
const char* waveform();
bool set_waveform(const char* name);
// **El nom de la forma d'ona que hi ha en aquest índex, o res quan s'han acabat** (0.190.135): el prompt les llista amb això.
const char* waveform_at(uint8_t index, uint8_t* modes = nullptr, uint8_t* ranges = nullptr);

// **La temperatura del rang de la forma d'ona** (1.0.12): the table of a panel is split by temperature and epdiy asks for one on
// every paint; `panel temp` says which one is in use, holds a number when a person wants to compare two ranges, and lets the glass
// take the measurement back (docs/30, docs/50).
int temperature();
bool temperature_is_measured();
bool temperature_is_held();
bool set_temperature(int celsius);
bool clear_temperature();

// **Com s'envien els píxels al controlador** (0.189.66): tres maneres —una transacció per fila, bursts, o un bit per píxel— que
// el vidre tria i que el prompt canvia amb `panel flush`. La que el vidre no sàpiga fer es refusa i es diu (docs/50).
hal::FlushStyle flush_style();
bool set_flush_style(hal::FlushStyle style);
// The word of a style and the style of a word, so the prompt and the log speak the same three names (docs/50).
const char* flush_style_name(hal::FlushStyle style);
bool flush_style_of(const char* name, hal::FlushStyle& out);

// **The board's buffer, and it belongs to the system.** An app never touches it: it draws on its own
// canvas and `ui::present` is what composes it here, which is the only way the glass changes
// (docs/30).
hal::ISurface* surface();
// **Quant costaria pintar aquest rectangle, en mil·lisegons** (0.190.142): the question the UI asks before deciding whether the regions of a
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

// **El vidre que no s'ha de tocar** (0.190.19, l'amo: *«Al despertar de DeepSleep, si es una alarma no has de tocar la pantalla per res …
// el procés es realitza i tornem a deepsleep sense molestar ni gastar pantalla»*). While this switch is on, **every paint stays in memory
// and nothing goes to the panel**: the bar of the boot, the page of a window and anything else paint into the buffer they were given and
// the glass keeps exactly the image the sleep left on it.
//
// It is turned on at the boot of a wake for an alarm —before anything could paint— and off the moment an app claims the front, because a
// page that asks for the glass is a page a person has to see (docs/30, docs/50, docs/60).
void set_the_glass_asleep(bool on);
bool the_glass_is_asleep();

// **El rellotge de l'experiment** (0.189.74): sending the pixels to the panel is a page of work done at the resting step of
// the processor —the board measures three hundred and twenty milliseconds of a page— and whether that time is the code or the
// memory of the chip is a question only one variable answers: the speed. This asks for the top step for a window that covers
// a paint of this panel and leaves it to the system's own clock to bring it down again (docs/50, docs/95). **És un
// experiment i no una política**: a step that stays up is a board burning its battery, and the window below is generous on
// purpose so that no paint is left half way.
// **I el rellotge del bus** (0.189.77): `panel bus <mhz>`, so the three numbers of the wire are measured in one session of the
// board and not in three flashes. It is not remembered across a boot either (docs/50).
// **La finestra de la porta de la fila** (0.190.57), en nanosegons: el número que parteix el camí de blanc a negre en esglaons, i
// per tant quants grisos separa el vidre. Zero és un vidre que no en té (docs/50, docs/95).
// **La VCOM del vidre** (0.190.60), en milivolts: el número elèctric que decideix quanta tensió arriba de debò a la tinta.
// Zero és un vidre que no la sap dir (docs/50, docs/95).
uint16_t vcom_mv();
bool set_vcom_mv(uint16_t mv);

uint32_t gate_ns();
bool set_gate_ns(uint32_t ns);

uint32_t bus_mhz();
bool set_bus_mhz(uint32_t mhz);
// **Quatre-cents i no mil cinc-cents** (0.189.79): the window was sized by eye when a paint still cost six hundred and sixty
// milliseconds of preparation; with the bands, the pointers and the bus at twenty-four the worst page the board measures is
// **182 ms**, so four hundred is twice the work and not four times it. El que es paga de més és el processador a dalt durant
// la tinta, que és quan no fa cap falta (docs/50, docs/95).
const int32_t kPaintWindowMs = 400;
void hold_for_a_paint();
bool idle();
// **El torn del panell** (0.190.140): el que un vidre ha de fer quan ningú no hi pinta —les tensions del TPS que es baixen quan fa estona que
// calla—. El nucli la crida a cada volta, com la barra i el llum (docs/50).
void poll();
// Why the last paint was refused, in the panel's own words (docs/50).
const char* last_error();

}  // namespace display
}  // namespace kernel

#endif  // LUNOK_KERNEL_DISPLAY_H
