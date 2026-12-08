// **El nom de la placa a la xarxa local, sense servidor de noms** (1.1.0): mDNS, el mateix protocol que fa que un telèfon
// trobi `lunokOS-1A2B.local` sense que ningú li hagi dit quina adreça té. El sistema ja el feia servir per anunciar la
// provisió quan el build el portava (`net.cpp`, `LUNOK_HAS_MDNS`); això n'obre la porta perquè una app anunciï **un servei**
// —una càmera, i el dia de demà una altra cosa— i perquè una altra placa el pugui trobar (docs/30, docs/47, docs/50).
#ifndef LUNOK_HAL_MDNS_H
#define LUNOK_HAL_MDNS_H

#include <stddef.h>
#include <stdint.h>

namespace hal {

// **Un servei anunciat**, amb el que calgui dir-ne a part del nom. Quatre parells de TXT són de sobres per a una càmera i
// costen vuit punters: la clau **no s'anuncia mai** (docs/47).
// **Vuit parells, que és el que la càmera anuncia de debò** (1.1.7, docs/47): kind, name, board, ver, tls, path, shot i cert. Amb
// quatre, el que la placa deia de si mateixa es perdia pel camí i qui la trobava no sabia ni si parlava TLS ni per on es demana
// la foto. El que viatja en un TXT el llegeix tota la xarxa, i per això la clau no hi és mai (docs/30).
const uint32_t kMdnsTxtMax = 8;

// **El que s'ha trobat**: el nom de la instància (`lunokOS-1A2B`), el host i el port, i el TXT ja ajuntat amb `;` perquè una
// pàgina no hagi de recórrer una llista per ensenyar dues paraules (docs/47).
struct MdnsFound {
  char name[48] = {0};
  char host[64] = {0};
  // **L'adreça, que és el que una URL necessita quan el nom no es resol** (1.2.2): el resultat de la pregunta porta l'A al costat
  // del SRV, o sigui que qui ha trobat la càmera ja sap on és i no ha de preguntar-ho al DNS. Amb el certificat fixat, parlar-hi
  // per adreça és tan segur com pel nom (docs/30, docs/47).
  char address[16] = {0};
  uint16_t port = 0;
  // Vuit parells amb la petjada del certificat a dins no caben en cent vint-i-vuit bytes (docs/47).
  char txt[320] = {0};
};

// Quantes troballes es guarden alhora. Una casa, no un magatzem.
const uint32_t kMdnsFindMax = 8;

class IMdns {
 public:
  virtual ~IMdns() {}
  // Si aquest build porta el component i la placa té ràdio (docs/50).
  virtual bool mdns_present() const = 0;
  // **El nom d'aquesta placa**: el de sempre, el del teclat de Bluetooth, sense Bluetooth (`sys.name()`, docs/47).
  virtual bool mdns_start(const char* host) = 0;
  virtual bool mdns_stop() = 0;
  virtual bool mdns_is_on() const = 0;
  virtual const char* mdns_host() const = 0;
  // **Un servei**: `_lunokcam` i `_tcp`, un port i el que es vulgui dir. Es pot cridar més d'un cop.
  virtual bool mdns_add(const char* type, const char* proto, uint16_t port,
                        const char* const* keys, const char* const* values, uint32_t count) = 0;
  // **Preguntar qui hi ha**: comença a buscar i diu quantes n'ha trobat quan ha passat el temps. És el que farà servir
  // l'app que cataloga les càmeres (docs/47).
  virtual bool mdns_find(const char* type, const char* proto, uint32_t timeout_ms, int32_t& count) = 0;
  virtual bool mdns_found(uint32_t index, MdnsFound& out) const = 0;
};

}  // namespace hal

#endif  // LUNOK_HAL_MDNS_H
