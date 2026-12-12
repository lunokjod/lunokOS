// **El mapa, un control del sistema** (1.1.30, l'amo: *«Converteix el mapa en un control UI, i l'app Map l'utilitza. Així el
// redibuixat podrà fer-se en C++ més ràpidament»*). A page that draws tiles was drawing them from Lua: twelve tiles of
// thirty-two kilobytes, the overlays of the street, the drop, the person and the scale, and every one of those was a call
// through the bridge with a table walked before it —and a drag paid all of it for each frame of a finger—. Here the same
// drawing is one call of C++ and the pixels never leave the kernel (docs/30, docs/40, docs/90).
//
// **Els trossos es desen descodificats a la memòria que no és el heap** and the cache is **of the system and not of a page**:
// every map of every app reads the same thirty slots, so a map that was looked at once is a map that opens at once, and the
// card is read only for what is not there (l'amo: *«TOTS els controls MapUI comparteixen el caché de l'SD»*) (docs/70, docs/75).
//
// **La cua dels trossos és del control i no de la pàgina** (12/12, l'amo: *«això ho ha de fer el control, no lua, lua només mostra
// un mapa i la barra d'abaix. La resta es tot el controlUI map (les dades de la barra d'abaix s'obtenen del control)»*): the queue,
// the spiral priority, the ring of look-ahead, the disk and the network —with the policy of the service in one place: a name in the
// agent, one request at a time, the disk first and a «later» that is not a «no»— are all here, and a page says its view and reads
// the numbers it prints (docs/40, docs/70).
#ifndef LUNOK_KERNEL_MAPVIEW_H
#define LUNOK_KERNEL_MAPVIEW_H

#include <stdint.h>

// **Els tipus del mapa són els del pont** (1.1.30): the kernel is the one that implements the operations the interpreter asks
// for, so the view a page hands in is the one the drawing reads —one struct and no copy between the two layers— (docs/30).
#include "luabind/luabind.h"

namespace kernel {
namespace mapview {

// **El tros és el del servidor** (256 a 256, quatre bits a píxel) i el zoom és el del món dels mapes: vint-i-un nivells com a
// molt, i el d'aquesta pàgina en té setze entre el que es pot llegir i el que el servidor dona (docs/40).
const uint16_t kTileSide = 256;
const uint16_t kTileStride = 128;                        // mig byte a píxel, o sigui 128 bytes per fila
const uint32_t kTilePixels = kTileStride * kTileSide;    // 32 768
const uint32_t kTileBytes = kTilePixels;                 // el tros sencer, que és mig byte a píxel
const uint32_t kHeaderBytes = 8;                         // `ICS1` i les dues paraules de la mida
const uint8_t kMinZoom = 3;
const uint8_t kMaxZoom = 18;

// **Trenta forats**: els dotze del vidre i la tira que els envolta (docs/30).
const uint8_t kSlots = 30;
// **Els trossos que falten d'una vista**: dotze i la vora, i el número només és el sostre de la llista (docs/75).
const uint8_t kMostMissing = luabind::kMapMostMissing;
// **Els punts d'una línia d'un carrer**: un tros de carrer de debò en té dotze i una frontera molts més (docs/40).
const uint16_t kMostWay = 256;

// **El que una pàgina diu del seu mapa** i el que el dit hi troba són els tipus del pont (vegeu `luabind.h`).
using Point = luabind::UIMapPoint;
using View = luabind::UIMapView;
using Miss = luabind::UIMapMiss;

// ------------------------------------------------------------------ el món

void project(double lat, double lon, uint8_t zoom, double& x, double& y);
void unproject(double x, double y, uint8_t zoom, double& lat, double& lon);
double metres_per_pixel(double lat, uint8_t zoom);

// ------------------------------------------------------------------ el cau dels trossos

// **La memòria dels trossos, demanada una vegada i per a tots els mapes**: false vol dir que la placa no en té i que el mapa
// s'ha de llegir de la targeta a cada pintada, que és més lent i és igualment un mapa (docs/30, docs/75).
bool cache_ready();
// Els trossos que hi ha i els forats que queden, per a la línia del registre i per a les proves.
uint8_t cache_tiles();
// **El cau es llença sencer**: una app que ha canviat la capa o que ha esborrat la targeta el vol tornar a llegir (docs/30).
void cache_forget();

// ------------------------------------------------------------------ el dibuix i el dit

// **El mapa sencer en una crida.** Torna quants trossos de la vista s'han pogut pintar i quants en calien, i deixa la llista
// dels que falten per a `missing` (docs/30).
// **`one_tile` és el tros que ha canviat**: the canvas keeps what it had, only that tile and the layers over it are painted, and the
// damage that the page owes is that tile's box —o sigui que un tros que arriba no repinta els onze que ja hi eren (docs/30, docs/50).
bool draw(int16_t slot, const View& view, uint16_t& have, uint16_t& needed, bool one_tile, uint32_t one_x, uint32_t one_y);
// **El mapa sencer, que és el que demana una pàgina amb `map:draw()`**: la vista ha canviat o hi ha alguna cosa nova damunt dels
// trossos, i aleshores el que el vidre deu és el mapa i no un tros (docs/30).
bool draw_all(int16_t slot, const View& view, uint16_t& have, uint16_t& needed);
// Els trossos que el darrer dibuix d'aquest canvas ha trobat a faltar, el més a prop del mig primer (docs/30, docs/70).
uint16_t missing(int16_t slot, Miss* out, uint16_t capacity);

// **El dit**: el que ha tocat i, quan és el mapa, el lloc del món que hi ha sota seu (docs/30). El número és un
// `luabind::UIMapTap`.
uint8_t tap(int16_t slot, const View& view, int16_t x, int16_t y, double& lat, double& lon);
// **El mapa mogut pel dit**: el mig se'n va cap al cantó contrari, que és el que fa que el paper segueixi el dit (docs/30).
void pan(int16_t slot, const View& view, int16_t dx, int16_t dy, double& lat, double& lon);
// **El zoom sobre el que es mira**: el mig es queda al mig i el número puja o baixa (docs/30).
void zoom(int16_t slot, const View& view, int8_t steps, double& lat, double& lon, uint8_t& zoom_out);
// **Un tros de la tira que envolta la vista, a la memòria abans que el dit hi arribi** (1.1.30): the card is the slow thing, and
// reading one tile in a moment nobody is waiting for is what makes a drag a copy of the cache and not twelve reads of the disk.
// One tile a call, and true when it loaded one (docs/30, docs/70, docs/75).
bool warm(int16_t slot, const View& view);

// ------------------------------------------------------------------ la cua dels trossos

// **El que la cua ha fet en un torn**: els trossos que falten, si n'ha arribat un, i el que la franja ha de dir (docs/30, docs/40).
using Progress = luabind::UIMapProgress;
using Layer = luabind::UIMapLayer;

// **Un torn de la cua i la feina sencera del mapa** (12/12): el que la vista troba a faltar, la corona del look-ahead quan la vista
// ja està servida, **un tros de la xarxa com a molt** i, quan no hi ha res a baixar, una lectura de la targeta a la memòria. La
// pàgina la crida una vegada per torn i llig `out` per a la franja; la resta del camí —l'ordre, el sostre, l'expulsió del pitjor, el
// «més tard» que no és un «no», el back-off del servidor i el terra d'espai— és d'ací (docs/30, docs/40, docs/70).
bool pump(int16_t slot, const View& view, Progress& out);

// **Les capes del servidor**: quantes en sap el control i quina és la d'un nom. Una capa que el control no coneix és una carpeta que
// algú ha deixat a la targeta, i la pàgina la llig amb el to i el crèdit de la capa corrent (docs/30, docs/40).
uint8_t layers(Layer* out, uint8_t capacity);
bool layer(const char* name, Layer& out);

// **La cua es buida**: una pàgina que ha canviat de capa o de zoom no vol el que hi havia (docs/30).
void queue_forget();

}  // namespace mapview
}  // namespace kernel

#endif  // LUNOK_KERNEL_MAPVIEW_H
