// **El servei web de la placa: algú truca i el sistema contesta** (1.1.0).
//
// El client HTTP del sistema (`http.get`, `http.post`, `http.download`) viu a `net.cpp` i no té res a veure amb això: allà
// el sistema demana, aquí **el sistema respon**. La diferència és qui mana i, sobretot, **on corre el codi**: la resposta la
// dona una tasca del servidor i no el torn de l'app, o sigui que una foto de cent kilobytes no passa mai per una string de
// Lua (docs/30, docs/47, docs/75).
//
// Per això hi ha dues menes de camí:
//   - **els de dins** (`web_route`), que són C++ i es contesten a la tasca del servidor sense tocar Lua;
//   - **els de l'app**, que es **deixen aparcats** (`web_park`) i els contesta el torn de l'app (`web_take`/`web_answer`).
//     Si l'app no gira, l'aparcament venç i la resposta és 503: és el preu de no cridar Lua des de dues tasques alhora.
#ifndef LUNOK_HAL_WEB_H
#define LUNOK_HAL_WEB_H

#include <stddef.h>
#include <stdint.h>

namespace hal {

// **Una petició, ja partida**: el camí sense la query, la query sencera i el client. Tot el que apunta aquí és del servidor i
// només val mentre dura la crida (docs/47).
struct WebRequest {
  const char* method = "GET";  // "GET" o "POST"
  const char* path = "/";      // "/take_picture/"
  const char* query = "";      // "key=abc&size=vga"
  const char* client = "";     // "192.168.4.7"
  const char* content_type = "";
  const char* body = nullptr;  // nullptr quan no n'hi ha
  uint32_t body_len = 0;
};

// El valor d'un camp de la query, copiat a `out`. False quan no hi és o no hi cap.
bool web_query(const WebRequest& req, const char* name, char* out, size_t cap);
// El mateix, com a número. `found` diu si hi era: un zero pot ser un valor i no una absència.
int32_t web_query_int(const WebRequest& req, const char* name, int32_t fallback, bool& found);
// **Tots els camps, un per un**: el que fa servir `/control/`, on el nom del camp és el comandament que s'escriu i no hi ha cap
// llista de noms per endavant (docs/47). False quan l'índex ja no hi és.
bool web_field(const WebRequest& req, uint32_t index, char* name, size_t name_cap, char* value, size_t value_cap);

// **El qui escriu a poc a poc**: el mateix camí per a l'MJPEG i per a un JPEG que no es vol copiar. Cada `send` és un tros
// que ja ha sortit quan torna, i `false` vol dir que el client ha penjat (docs/47).
class WebStream {
 public:
  virtual ~WebStream() {}
  virtual bool send(const void* data, size_t len) = 0;
  // Una part d'un `multipart/x-mixed-replace`: la capçalera de la part i el que hi va a dins.
  virtual bool send_part(const void* data, size_t len) = 0;
};

// La resposta. `stream` mana sobre `body`: quan hi és, el cos el posa ell i `len` no es fa servir.
struct WebReply {
  int status = 200;
  const char* type = "text/plain";
  const char* body = nullptr;
  uint32_t len = 0;
  // Per als fitxers que una persona desa: `Content-Disposition: inline; filename="…"` (docs/47).
  const char* filename = nullptr;
  // Una capçalera pròpia, o nullptr (`X-Capture-Ms: 42`).
  const char* header_name = nullptr;
  const char* header_value = nullptr;
  bool (*stream)(WebStream& out, void* ctx) = nullptr;
  void* stream_ctx = nullptr;
};

// **Una petició aparcada**, amb la seva memòria a dins: el que el torn de l'app llegeix i el que la resposta omple. Les mides
// són les del servidor de la IDF (`CONFIG_HTTPD_MAX_URI_LEN` és 512 i aquí no cal més) (docs/47).
struct WebPending {
  char method[8] = {0};
  char path[96] = {0};
  char query[320] = {0};
  char client[16] = {0};
};

// El que contesta una ruta de dins: `true` vol dir que la resposta ja és a `reply`.
using WebHandler = bool (*)(const WebRequest& req, WebReply& reply, void* ctx);

struct WebCounters {
  uint32_t requests = 0;
  uint32_t pictures = 0;
  uint32_t refused = 0;     // clau dolenta o absent
  uint32_t timeouts = 0;    // una ruta de l'app que no ha contestat a temps
  uint32_t bytes_out = 0;   // el que ha sortit, per saber si l'aigua passa
};

class IWebServer {
 public:
  virtual ~IWebServer() {}
  // Si aquest build i aquesta placa poden servir pàgines (docs/50).
  virtual bool web_present() const = 0;
  // **Xifrat o no**: el certificat de la placa és autosignat i el genera ella al primer arrencada (docs/47).
  virtual bool web_secure() const = 0;
  virtual bool web_start(uint16_t port) = 0;
  virtual bool web_stop() = 0;
  virtual bool web_is_on() const = 0;
  virtual uint16_t web_port() const = 0;
  // La petjada SHA-256 del certificat, en text ("AB:CD:…"), o "" quan el servidor no xifra. És el que una persona comprova
  // al primer contacte (docs/47).
  virtual const char* web_fingerprint() const = 0;
  // **El qui decideix** què es contesta: una sola porta per a tot, i el nucli és qui enreixa (la clau, els camins de dins, els
  // aparcats). El servidor no en sap res, de res d'això.
  virtual void web_set_handler(WebHandler fn, void* ctx) = 0;
  // **Aparcar**: la tasca del servidor espera aquí que el torn de l'app contesti (`web_take` + `web_answer`). False quan venç el
  // temps, i aleshores la resposta és la que el nucli posi (503).
  virtual bool web_park(const WebRequest& req, WebReply& reply, uint32_t timeout_ms) = 0;
  // Des del torn de l'app: la petició aparcada que hi hagi, i la resposta que la deixa anar. El cos es copia aquí dins i la
  // string de Lua pot morir quan vulgui.
  virtual bool web_take(WebPending& out) = 0;
  virtual bool web_answer(const WebReply& reply) = 0;
  virtual WebCounters web_counters() const = 0;
  // El nombre de peticions que hi ha esperant torn (0 o 1 en aquesta versió).
  virtual uint32_t web_waiting() const = 0;
};

}  // namespace hal

#endif  // LUNOK_HAL_WEB_H
