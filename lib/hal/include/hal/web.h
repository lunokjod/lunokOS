// **The web service of the board: someone calls and the system answers** (1.1.0).
//
// The HTTP client of the system (`http.get`, `http.post`, `http.download`) lives in `net.cpp` and has nothing to do with this: there
// the system asks, here **the system answers**. The difference is who commands and, above all, **where the code runs**: the answer is
// given by a task of the server and not by the turn of the app, that is, a photo of a hundred kilobytes never goes through a Lua
// string (docs/30, docs/47, docs/75).
//
// That is why there are two kinds of path:
//   - **the inside ones** (`web_route`), which are C++ and are answered in the task of the server without touching Lua;
//   - **the ones of the app**, which are **left parked** (`web_park`) and are answered by the turn of the app (`web_take`/`web_answer`).
//     If the app does not turn, the parking expires and the answer is 503: it is the price of not calling Lua from two tasks at once.
#ifndef LUNOK_HAL_WEB_H
#define LUNOK_HAL_WEB_H

#include <stddef.h>
#include <stdint.h>

namespace hal {

// **A request, already split**: the path without the query, the whole query and the client. Everything that points here is of the server and
// is only valid while the call lasts (docs/47).
struct WebRequest {
  const char* method = "GET";  // "GET" or "POST"
  const char* path = "/";      // "/take_picture/"
  const char* query = "";      // "key=abc&size=vga"
  const char* client = "";     // "192.168.4.7"
  const char* content_type = "";
  const char* body = nullptr;  // nullptr when there is none
  uint32_t body_len = 0;
};

// The value of a field of the query, copied to `out`. False when it is not there or does not fit.
bool web_query(const WebRequest& req, const char* name, char* out, size_t cap);
// The same, as a number. `found` says if it was there: a zero can be a value and not an absence.
int32_t web_query_int(const WebRequest& req, const char* name, int32_t fallback, bool& found);
// **All the fields, one by one**: what `/control/` uses, where the name of the field is the knob that is written and there is no
// list of names beforehand (docs/47). False when the index is no longer there.
bool web_field(const WebRequest& req, uint32_t index, char* name, size_t name_cap, char* value, size_t value_cap);

// **Whoever writes bit by bit**: the same path for the MJPEG and for a JPEG that does not want to be copied. Every `send` is a piece
// that has already gone out when it returns, and `false` means that the client has hung up (docs/47).
class WebStream {
 public:
  virtual ~WebStream() {}
  virtual bool send(const void* data, size_t len) = 0;
  // A part of a `multipart/x-mixed-replace`: the header of the part and what goes inside it.
  virtual bool send_part(const void* data, size_t len) = 0;
};

// The reply. `stream` commands over `body`: when it is there, the body is put by it and `len` is not used.
struct WebReply {
  int status = 200;
  const char* type = "text/plain";
  const char* body = nullptr;
  uint32_t len = 0;
  // For the files that a person saves: `Content-Disposition: inline; filename="…"` (docs/47).
  const char* filename = nullptr;
  // A header of its own, or nullptr (`X-Capture-Ms: 42`).
  const char* header_name = nullptr;
  const char* header_value = nullptr;
  bool (*stream)(WebStream& out, void* ctx) = nullptr;
  void* stream_ctx = nullptr;
};

// **A parked request**, with its memory inside: what the turn of the app reads and what the reply fills. The sizes
// are the ones of the IDF server (`CONFIG_HTTPD_MAX_URI_LEN` is 512 and here nothing more is needed) (docs/47).
struct WebPending {
  char method[8] = {0};
  char path[96] = {0};
  char query[320] = {0};
  char client[16] = {0};
};

// What an inside route answers: `true` means that the reply is already in `reply`.
using WebHandler = bool (*)(const WebRequest& req, WebReply& reply, void* ctx);

struct WebCounters {
  uint32_t requests = 0;
  uint32_t pictures = 0;
  uint32_t refused = 0;     // bad key or none
  uint32_t timeouts = 0;    // a route of the app that has not answered in time
  uint32_t bytes_out = 0;   // what has gone out, to know if water flows
};

class IWebServer {
 public:
  virtual ~IWebServer() {}
  // If this build and this board can serve pages (docs/50).
  virtual bool web_present() const = 0;
  // **Encrypted or not**: the certificate of the board is self-signed and she generates it on the first start (docs/47).
  virtual bool web_secure() const = 0;
  virtual bool web_start(uint16_t port) = 0;
  virtual bool web_stop() = 0;
  virtual bool web_is_on() const = 0;
  virtual uint16_t web_port() const = 0;
  // The SHA-256 fingerprint of the certificate, in text ("AB:CD:…"), or "" when the server does not encrypt. It is what a person checks
  // at the first contact (docs/47).
  virtual const char* web_fingerprint() const = 0;
  // **Whoever decides** what is answered: a single door for everything, and the kernel is who grids it (the key, the inside paths, the
  // parked ones). The server knows nothing of any of that.
  virtual void web_set_handler(WebHandler fn, void* ctx) = 0;
  // **Park**: the task of the server waits here for the turn of the app to answer (`web_take` + `web_answer`). False when the time
  // expires, and then the reply is the one the kernel puts (503).
  virtual bool web_park(const WebRequest& req, WebReply& reply, uint32_t timeout_ms) = 0;
  // From the turn of the app: the parked request there is, and the reply that lets it go. The body is copied in here and the
  // Lua string may die whenever it wants.
  virtual bool web_take(WebPending& out) = 0;
  virtual bool web_answer(const WebReply& reply) = 0;
  virtual WebCounters web_counters() const = 0;
  // The number of requests that are waiting for a turn (0 or 1 in this version).
  virtual uint32_t web_waiting() const = 0;
};

}  // namespace hal

#endif  // LUNOK_HAL_WEB_H
