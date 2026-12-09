// **El servei web del sistema** (1.1.0): la clau de la URL, els camins de dins i el pompat de les rutes de l'app.
//
// **La foto no passa per Lua mai**: `/take_picture/` la contesta aquest fitxer dins la tasca del servidor, amb el fotograma de
// la PSRAM enviat a trossos i tornat al driver de seguida. Una string de cent kilobytes al heap de l'app és el forat que va
// matar el Paint amb la captura d'un dibuix, i aquí es tanca abans que existeixi (docs/47, docs/75).
#include "kernel/web.h"

#include <stdlib.h>
#include <string.h>

#include "kernel/camera.h"
#include "kernel/log.h"
#include "kernel/version.h"
#include "kernel/vfs.h"
#include "pal/pal.h"

namespace kernel {
namespace web {
namespace {

// **La placa es pregunta cada cop**, pel mateix motiu que la càmera (camera.cpp, docs/47): el HAL ja desa el seu
// servidor i el que hi havia aquí era una segona resposta que deia el mateix per sempre, o sigui que un emulador que
// canvia de model es quedava amb el «no» del primer (mesurat, 9/12).
hal::IWebServer* the_server() { return hal::platform().web(); }

int64_t now_ms() { return pal::system().millis(); }

// **La clau**: quaranta-tres caràcters de base64url (trenta-dos bytes) i res més. Viu en memòria i el disc es toca només quan
// es canvia, que és el que fa que una placa sense disc també pugui tenir càmera (docs/47).
char g_key[96] = {0};
char g_key_path[96] = {0};
uint16_t g_port = 443;
bool g_on = false;
uint32_t g_requests = 0;
uint32_t g_pictures = 0;
uint32_t g_refused = 0;
uint32_t g_timeouts = 0;
uint32_t g_bytes_out = 0;

// Tres intents dolents del mateix client i el port es tanca deu segons per a ell. Dues entrades n'hi ha prou: una casa no és un
// servidor i el que això atura és una endevinalla, no un atac (docs/47).
const uint8_t kStrikesAllowed = 3;
const int64_t kStrikeLockMs = 10 * 1000;

struct Strike {
  char client[16] = {0};
  uint8_t count = 0;
  int64_t until_ms = 0;
};

Strike g_strikes[2] = {};

Strike* strike_for(const char* client) {
  if (client == nullptr) return nullptr;
  for (Strike& strike : g_strikes) {
    if (strike.client[0] != '\0' && strcmp(strike.client, client) == 0) return &strike;
  }
  for (Strike& strike : g_strikes) {
    if (strike.client[0] == '\0') {
      snprintf(strike.client, sizeof strike.client, "%s", client);
      strike.count = 0;
      strike.until_ms = 0;
      return &strike;
    }
  }
  return &g_strikes[0];
}

// **La comparació de la clau, en temps constant**: el que es mesura no és quant triga una clau dolenta sinó quant triga la que
// s'assembla a la bona, i una comparació que plega a la primera lletra ho diu (docs/47).
bool same_key(const char* given, const char* kept) {
  const size_t a = strlen(given);
  const size_t b = strlen(kept);
  uint8_t different = (a == b) ? 0 : 1;
  const size_t most = (a > b) ? a : b;
  for (size_t i = 0; i < most; ++i) {
    const char ca = (i < a) ? given[i] : 0;
    const char cb = (i < b) ? kept[i] : 0;
    different |= static_cast<uint8_t>(ca ^ cb);
  }
  return different == 0;
}

void json_escape(const char* in, char* out, size_t cap) {
  if (out == nullptr || cap == 0) return;
  size_t at = 0;
  for (size_t i = 0; in != nullptr && in[i] != '\0' && at + 2 < cap; ++i) {
    const char c = in[i];
    if (c == '"' || c == '\\') out[at++] = '\\';
    out[at++] = c;
  }
  out[at] = '\0';
}

void save_key_path();

char g_body[1024] = {0};

bool say(hal::WebReply& reply, int status, const char* type, const char* body, uint32_t len) {
  reply.status = status;
  reply.type = type;
  reply.body = body;
  reply.len = len;
  g_bytes_out += len;
  return true;
}

bool say_json(hal::WebReply& reply, int status, const char* json, uint32_t len) {
  return say(reply, status, "application/json", json, len);
}

bool say_error(hal::WebReply& reply, int status, const char* code, const char* message) {
  const int written = snprintf(g_body, sizeof g_body, "{\"error\":\"%s\",\"message\":\"%s\"}", code, message);
  return say_json(reply, status, g_body, static_cast<uint32_t>((written > 0) ? written : 0));
}

// ---- el poc que el nucli pregunta a la ràdio, i que la placa contesta (docs/47) ----

hal::INet* the_radio() { return hal::platform().net(); }

void net_ip(char* out, size_t cap) {
  out[0] = '\0';
  hal::INet* radio = the_radio();
  if (radio != nullptr) radio->wifi_ip(out, cap);
}

int32_t net_rssi() {
  hal::INet* radio = the_radio();
  return (radio != nullptr) ? radio->wifi_rssi() : 0;
}

void net_ssid(char* out, size_t cap) {
  out[0] = '\0';
  hal::INet* radio = the_radio();
  if (radio != nullptr) radio->wifi_stored_ssid(out, cap);
}

// ---- els camins de dins ----

// **La pàgina de debò, i capaç de ser-ho** (1.1.8): la primera era una línia d'estat, un botó i la foto, i cap d'elles no deia ni
// com es demana la foto en directe ni quins comandaments té el sensor. El cos **no passa per `g_body`** i és la cadena del build:
// el que es copia és un punter i una llargada, o sigui que una pàgina de quatre kilobytes no costa ni un byte de RAM (docs/47,
// docs/75). La clau viu al `localStorage` del navegador i no torna a la URL quan es recarrega.
const char kHomePage[] =
    "<!doctype html><meta charset=utf-8><meta name=viewport content=\"width=device-width,initial-scale=1\">"
    "<title>lunokOS camera</title>"
    "<style>"
    "body{font:16px/1.45 system-ui,sans-serif;margin:0;padding:1.2em;max-width:52em;color:#111;background:#fdfdfb}"
    "h1{font-size:1.3em;margin:0 0 .2em}#who{color:#555;margin:0 0 1em;font-size:.9em}"
    "#shot{display:block;max-width:100%;min-height:160px;border:1px solid #ccc;background:#fff}"
    ".bar{display:flex;flex-wrap:wrap;gap:.6em;align-items:center;margin:.8em 0}"
    "button{padding:.5em .9em;font:inherit;border:1px solid #333;background:#fff;border-radius:.3em;cursor:pointer}"
    "button:active{background:#eee}label{font-size:.9em;color:#333}"
    "#state{font:12px/1.3 ui-monospace,monospace;color:#444;white-space:pre-wrap;word-break:break-all}"
    ".k{font-family:ui-monospace,monospace;font-size:.85em;word-break:break-all}"
    "</style>"
    "<h1>lunokOS camera</h1><p id=who>&hellip;</p><img id=shot alt=\"the camera\" onerror=retry()>"
    "<div class=bar>"
    "<button onclick=snap()>Take a picture</button><button onclick=live()>Live view</button>"
    "<button onclick=stop()>Stop</button>"
    "<label>size <select id=size onchange=snap()>"
    "<option>qqvga<option>qvga<option selected>vga<option>svga<option>xga<option>uxga</select></label>"
    "<label>quality <input id=q type=range min=0 max=63 value=12 "
    "onchange=\"knob('quality',this.value)\"><span id=qv>12</span></label>"
    "<label><input id=flash type=checkbox onchange=snap()> flash</label>"
    "</div>"
    "<details><summary>More</summary><div class=bar>"
    "<label><input id=hm type=checkbox onchange=\"knob('hmirror',this.checked?1:0)\"> mirror</label>"
    "<label><input id=vf type=checkbox onchange=\"knob('vflip',this.checked?1:0)\"> flip</label>"
    "<label><input id=cb type=checkbox onchange=\"knob('colorbar',this.checked?1:0)\"> colour bars</label>"
    "<label>fps <input id=fps type=range min=1 max=10 value=5></label>"
    "<label>seconds <input id=secs type=range min=1 max=60 value=10></label>"
    "</div><p class=k id=key></p></details>"
    "<pre id=state></pre>"
    "<script>"
    "var $=function(i){return document.getElementById(i)};"
    "function theKey(){var p=new URLSearchParams(location.search);"
    "var v=p.get('key')||localStorage.getItem('lunokKey')||'';"
    "if(v)localStorage.setItem('lunokKey',v);return v}"
    "var K=theKey();"
    "$('key').textContent=K?'key kept in this browser: '+K.slice(0,8)+'…':'no key yet: open this page with ?key=…';"
    "function u(path,more){return path+'?key='+encodeURIComponent(K)+(more||'')}"
    "function show(j){$('state').textContent=JSON.stringify(j,null,1)}"
    "var tries=0;"
    "function retry(){if(tries++>=2)return stop();setTimeout(snap,800)}"
    "function snap(){if(!K)return stop();tries=0;"
    "$('shot').src=u('/take_picture/','&size='+$('size').value+($('flash').checked?'&flash=1':'')+'&t='+Date.now())}"
    "function live(){if(!K)return stop();"
    "$('shot').src=u('/stream/','&fps='+$('fps').value+'&seconds='+$('secs').value+'&size='+$('size').value)}"
    "function stop(){$('shot').src='data:,'}"
    "function knob(n,v){$('qv').textContent=n=='quality'?v:$('qv').textContent;"
    "fetch(u('/control/','&'+n+'='+v)).then(function(r){return r.json()})"
    ".then(show).catch(function(e){show({error:String(e)})})}"
    "fetch(u('/status/')).then(function(r){return r.json()}).then(function(j){"
    "$('who').textContent=[j.name,j.board,j.version,'IP '+j.wifi.ip,'sensor '+(j.camera.sensor||'asleep'),"
    "'shot '+j.camera.size].join(' · ');"
    "if(j.camera.quality!=null){$('q').value=j.camera.quality;$('qv').textContent=j.camera.quality}"
    "if(j.camera.size){$('size').value=j.camera.size}"
    "show(j);if(K)snap()}).catch(function(e){"
    "$('who').textContent='the board did not answer: '+e;show({error:String(e)})});"
    "</script>";

bool route_home(const hal::WebRequest&, hal::WebReply& reply, void*) {
  return say(reply, 200, "text/html; charset=utf-8", kHomePage, sizeof kHomePage - 1);
}

// `/status/`: **el que la placa sap de si mateixa**, que és el que una altra màquina llegeix abans de demanar res.
bool route_status(const hal::WebRequest&, hal::WebReply& reply, void*) {
  char name[32] = {0};
  hal::board_name(name, sizeof name);
  char name_json[72] = {0};
  json_escape(name, name_json, sizeof name_json);
  char ssid[40] = {0};
  net_ssid(ssid, sizeof ssid);
  char ssid_json[88] = {0};
  json_escape(ssid, ssid_json, sizeof ssid_json);
  char address[24] = {0};
  net_ip(address, sizeof address);
  const char* sensor = kernel::camera::sensor();
  char sensor_json[24] = {0};
  json_escape(sensor, sensor_json, sizeof sensor_json);
  const hal::CameraSize size = kernel::camera::size();
  const int written = snprintf(
      g_body, sizeof g_body,
      "{\"name\":\"%s\",\"board\":\"%s\",\"version\":\"%s\",\"uptime_ms\":%lld,"
      "\"wifi\":{\"ssid\":\"%s\",\"rssi\":%d,\"ip\":\"%s\"},"
      "\"camera\":{\"ready\":%s,\"sensor\":\"%s\",\"size\":\"%s\",\"quality\":%d,\"pictures\":%u,\"asleep\":%s,"
      "\"width\":%u,\"height\":%u},"
      "\"web\":{\"port\":%u,\"tls\":%s,\"requests\":%u,\"pictures\":%u,\"refused\":%u,\"timeouts\":%u,"
      "\"bytes_out\":%u,\"fingerprint\":\"%s\"}}",
      name_json, hal::platform().id(), kernel::kVersion, static_cast<long long>(now_ms()), ssid_json,
      static_cast<int>(net_rssi()), address, kernel::camera::ready() ? "true" : "false", sensor_json,
      hal::camera_size_name(size), static_cast<int>(kernel::camera::quality()),
      static_cast<unsigned>(kernel::camera::pictures()), kernel::camera::asleep() ? "true" : "false",
      static_cast<unsigned>(hal::camera_size_width(size)), static_cast<unsigned>(hal::camera_size_height(size)),
      static_cast<unsigned>(g_port), secure() ? "true" : "false", static_cast<unsigned>(g_requests),
      static_cast<unsigned>(g_pictures), static_cast<unsigned>(g_refused), static_cast<unsigned>(g_timeouts),
      static_cast<unsigned>(g_bytes_out),
      (the_server() != nullptr) ? the_server()->web_fingerprint() : "");
  return say_json(reply, 200, g_body, static_cast<uint32_t>((written > 0) ? written : 0));
}

// **L'MJPEG**: una connexió que no es tanca i un fotograma darrere l'altre, amb la seva capçalera de part. El sostre de segons
// és el que impedeix que un client que se'n va sense tancar deixi la càmera encesa per sempre (docs/47, docs/75).
struct StreamAsk {
  uint32_t frames = 0;
  uint32_t gap_ms = 200;
};

StreamAsk g_stream = {};

bool stream_frames(hal::WebStream& out, void* ctx) {
  StreamAsk* ask = static_cast<StreamAsk*>(ctx);
  for (uint32_t i = 0; i < ask->frames; ++i) {
    hal::CameraFrame picture = {};
    if (!kernel::camera::frame(picture, 3000)) return false;
    const bool sent = out.send_part(picture.data, picture.len);
    kernel::camera::release();
    ++g_pictures;
    g_bytes_out += picture.len;
    if (!sent) return false;
    if (ask->gap_ms != 0) pal::delay_ms(ask->gap_ms);
  }
  return true;
}

bool open_the_sensor_for(const char* wanted_size) {
  if (wanted_size != nullptr && wanted_size[0] != '\0') {
    hal::CameraSize wanted = hal::CameraSize::kSVGA;
    if (!hal::camera_size_from_name(wanted_size, wanted)) return false;
    if (wanted != kernel::camera::size()) return kernel::camera::begin(wanted, kernel::camera::quality());
  }
  if (kernel::camera::is_open()) return true;
  return kernel::camera::begin(kernel::camera::size(), kernel::camera::quality());
}

bool route_stream(const hal::WebRequest& req, hal::WebReply& reply, void*) {
  bool present = false;
  const int32_t seconds = hal::web_query_int(req, "seconds", 15, present);
  const int32_t fps = hal::web_query_int(req, "fps", 5, present);
  if (seconds < 1 || seconds > 300) return say_error(reply, 400, "E_PARAM", "seconds is 1 to 300");
  if (fps < 1 || fps > 10) return say_error(reply, 400, "E_PARAM", "fps is 1 to 10");
  char size[8] = {0};
  if (!hal::web_query(req, "size", size, sizeof size)) size[0] = '\0';
  if (!open_the_sensor_for(size[0] != '\0' ? size : nullptr)) {
    // **Amb el perquè a dins** (1.1.5, docs/47): «no s'ha obert» són quatre averies diferents, i qui ho llegeix des del navegador
    // no té el consola al costat. El que hi va és el que el HAL ha vist: el codi del driver i qui contesta al bus del sensor.
    char why[192];
    snprintf(why, sizeof why, "the sensor did not open: %s", kernel::camera::why());
    return say_error(reply, 500, "E_CAMERA", why);
  }
  g_stream.frames = static_cast<uint32_t>(seconds) * static_cast<uint32_t>(fps);
  g_stream.gap_ms = static_cast<uint32_t>(1000 / fps);
  reply.status = 200;
  reply.type = "multipart/x-mixed-replace; boundary=lunokframe";
  reply.stream = &stream_frames;
  reply.stream_ctx = &g_stream;
  return true;
}

hal::CameraFrame g_frame = {};
bool g_frame_held = false;
char g_capture_text[16] = {0};

bool send_the_frame(hal::WebStream& out, void*) {
  const bool sent = out.send(g_frame.data, g_frame.len);
  g_bytes_out += g_frame.len;
  kernel::camera::release();
  g_frame_held = false;
  return sent;
}

bool route_picture(const hal::WebRequest& req, hal::WebReply& reply, void*) {
  if (g_frame_held) return say_error(reply, 409, "E_BUSY", "the sensor is taking another picture");
  char size[8] = {0};
  if (!hal::web_query(req, "size", size, sizeof size)) size[0] = '\0';
  bool present = false;
  const int32_t quality = hal::web_query_int(req, "quality", -1, present);
  if (present && (quality < 0 || quality > 63)) return say_error(reply, 400, "E_PARAM", "quality is 0 to 63");
  if (present && !kernel::camera::set(hal::CameraKnob::kQuality, quality)) {
    return say_error(reply, 500, "E_CAMERA", "the sensor refused that quality");
  }
  const int32_t flash_on = hal::web_query_int(req, "flash", 0, present);
  const bool want_flash = present && flash_on != 0;
  if (want_flash) kernel::camera::flash(true);

  if (!open_the_sensor_for(size[0] != '\0' ? size : nullptr)) {
    if (want_flash) kernel::camera::flash(false);
    char why[192];
    snprintf(why, sizeof why, "the sensor did not open: %s", kernel::camera::why());
    return say_error(reply, 500, "E_CAMERA", why);
  }
  // **Un sol fotograma a la vegada**: el sensor té un camí DVP i una segona petició mentrestant no és una cua, és un error que
  // s'ha de dir (docs/47). **I el que ha passat s'ha de dir bé** (1.1.10): abans, un sensor que no donava cap fotograma sortia
  // amb el mateix «el sensor està fent una altra foto» que una segona petició, o sigui que la pàgina deia una cosa que no era i
  // el que hi havia darrere —el `cam_hal: EV-EOF-OVF` de la placa— no es podia ni endevinar (docs/47).
  const int64_t started = now_ms();
  if (!kernel::camera::frame(g_frame, 5000)) {
    if (want_flash) kernel::camera::flash(false);
    // El que el HAL hagi vist, si ha vist res: buit vol dir que el sensor és obert i simplement no ha donat cap fotograma.
    char why[192];
    const char* seen = kernel::camera::why();
    if (seen != nullptr && seen[0] != '\0') {
      snprintf(why, sizeof why, "the sensor gave no picture: %s", seen);
    } else {
      snprintf(why, sizeof why, "the sensor gave no picture in five seconds");
    }
    return say_error(reply, 503, "E_NOFRAME", why);
  }
  g_frame_held = true;
  snprintf(g_capture_text, sizeof g_capture_text, "%lld", static_cast<long long>(now_ms() - started));
  reply.status = 200;
  reply.type = "image/jpeg";
  reply.filename = "picture.jpg";
  reply.header_name = "X-Capture-Ms";
  reply.header_value = g_capture_text;
  reply.stream = &send_the_frame;
  reply.stream_ctx = nullptr;
  reply.len = g_frame.len;
  ++g_pictures;
  if (want_flash) kernel::camera::flash(false);
  return true;
}

// `/control/`: **els comandaments del sensor, pel seu nom**. Cada camp de la query que sigui un comandament s'escriu, i el que
// no ho sigui es refusa dient com es diu: una pàgina que escriu `brigtness` ha de saber que no existeix (docs/47).
bool route_control(const hal::WebRequest& req, hal::WebReply& reply, void*) {
  bool present = false;
  const int32_t reset = hal::web_query_int(req, "reset", 0, present);
  if (present && reset != 0) {
    (void)kernel::camera::begin(kernel::camera::size(), 12);
  } else {
    for (uint32_t i = 0;; ++i) {
      char name[24] = {0};
      // **La clau tamb�� hi passa**: el primer camp d'una URL és `key=` i quaranta-tres caràcters en un coixí de setze no
      // hi caben, o sigui que la lectura fallava i el bucle es trencava abans de tocar cap comandament (docs/47).
      char value[96] = {0};
      if (!hal::web_field(req, i, name, sizeof name, value, sizeof value)) break;
      if (strcmp(name, "key") == 0) continue;
      hal::CameraKnob knob = hal::CameraKnob::kQuality;
      if (!hal::camera_knob_from_name(name, knob)) {
        snprintf(g_body, sizeof g_body, "{\"error\":\"E_PARAM\",\"message\":\"%s is not a command of this sensor\"}", name);
        return say_json(reply, 400, g_body, static_cast<uint32_t>(strlen(g_body)));
      }
      char* stop = nullptr;
      const long asked = strtol(value, &stop, 10);
      if (stop == value) {
        snprintf(g_body, sizeof g_body, "{\"error\":\"E_PARAM\",\"message\":\"%s needs a number\"}", name);
        return say_json(reply, 400, g_body, static_cast<uint32_t>(strlen(g_body)));
      }
      if (!kernel::camera::set(knob, static_cast<int32_t>(asked))) {
        snprintf(g_body, sizeof g_body, "{\"error\":\"E_CAMERA\",\"message\":\"the sensor refused %s\"}", name);
        return say_json(reply, 400, g_body, static_cast<uint32_t>(strlen(g_body)));
      }
    }
  }
  int at = snprintf(g_body, sizeof g_body, "{");
  const uint32_t count = hal::camera_knob_count();
  for (uint32_t k = 0; k < count && at > 0 && static_cast<size_t>(at) < sizeof g_body; ++k) {
    const hal::CameraKnob knob = static_cast<hal::CameraKnob>(k);
    int32_t value = 0;
    if (!kernel::camera::get(knob, value)) continue;
    at += snprintf(g_body + at, sizeof g_body - static_cast<size_t>(at), "%s\"%s\":%d", (at > 1) ? "," : "",
                   hal::camera_knob_name(knob), static_cast<int>(value));
  }
  at += snprintf(g_body + at, sizeof g_body - static_cast<size_t>(at), "}");
  return say_json(reply, 200, g_body, static_cast<uint32_t>(at));
}

// **La clau nova**: trenta-dos bytes del generador del xip, en base64url. La vella deixa de servir a l'instant i la nova surt pel
// consola, que és l'única pantalla d'aquesta placa (docs/47).
bool rotate_key(char* out, size_t cap) {
  uint8_t fresh[32];
  if (!pal::system().random_bytes(fresh, sizeof fresh)) return false;
  static const char kUrl[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_";
  size_t at = 0;
  for (size_t i = 0; i < sizeof fresh && at + 5 < cap; i += 3) {
    const uint32_t b0 = fresh[i];
    const uint32_t b1 = (i + 1 < sizeof fresh) ? fresh[i + 1] : 0;
    const uint32_t b2 = (i + 2 < sizeof fresh) ? fresh[i + 2] : 0;
    const uint32_t triple = (b0 << 16) | (b1 << 8) | b2;
    out[at++] = kUrl[(triple >> 18) & 0x3F];
    out[at++] = kUrl[(triple >> 12) & 0x3F];
    if (i + 1 < sizeof fresh) out[at++] = kUrl[(triple >> 6) & 0x3F];
    if (i + 2 < sizeof fresh) out[at++] = kUrl[triple & 0x3F];
  }
  memset(fresh, 0, sizeof fresh);
  out[at] = '\0';
  snprintf(g_key, sizeof g_key, "%s", out);
  save_key_path();
  return true;
}

bool route_rotate(const hal::WebRequest&, hal::WebReply& reply, void*) {
  char fresh[64] = {0};
  if (!rotate_key(fresh, sizeof fresh)) return say_error(reply, 500, "E_WEB", "the key was not made");
  char name[32] = {0};
  hal::board_name(name, sizeof name);
  const int written = snprintf(g_body, sizeof g_body, "{\"key\":\"%s\",\"url\":\"https://%s.local/take_picture/?key=%s\"}",
                               fresh, name, fresh);
  log_printf(pal::kLogInfo, "WEB", "the key is now %s", fresh);
  return say_json(reply, 200, g_body, static_cast<uint32_t>((written > 0) ? written : 0));
}

bool route_reboot(const hal::WebRequest&, hal::WebReply& reply, void*) {
  // It answers first: a reboot that never answers is a client waiting for a page that will not come (docs/47).
  say_json(reply, 202, "{\"reboot\":true}", sizeof "{\"reboot\":true}" - 1);
  pal::system().reboot();
  return true;
}

bool route_favicon(const hal::WebRequest&, hal::WebReply& reply, void*) {
  reply.status = 204;
  reply.type = "image/x-icon";
  reply.body = "";
  reply.len = 0;
  return true;
}

// ---- les rutes de l'app i el porter ----

const uint32_t kAppRoutesMax = 4;

struct AppPath {
  char method[8] = {0};
  char path[96] = {0};
};

AppPath g_app_routes[kAppRoutesMax] = {};
uint32_t g_app_route_count = 0;

bool is_app_path(const char* method, const char* path) {
  for (uint32_t i = 0; i < g_app_route_count; ++i) {
    if (strcmp(g_app_routes[i].method, method) != 0) continue;
    if (strcmp(g_app_routes[i].path, path) != 0) continue;
    return true;
  }
  return false;
}

bool on_request(const hal::WebRequest& req, hal::WebReply& reply, void*) {
  hal::IWebServer* server = the_server();
  ++g_requests;
  Strike* strike = strike_for(req.client);
  if (strike != nullptr && strike->until_ms > now_ms()) {
    return say_error(reply, 429, "E_TOO_MANY", "three wrong keys from this client: wait ten seconds");
  }
  char given[64] = {0};
  const bool has_key = hal::web_query(req, "key", given, sizeof given);
  if (g_key[0] == '\0' || !has_key || !same_key(given, g_key)) {
    if (strike != nullptr) {
      ++strike->count;
      if (strike->count >= kStrikesAllowed) {
        strike->count = 0;
        strike->until_ms = now_ms() + kStrikeLockMs;
      }
    }
    ++g_refused;
    return say_error(reply, 401, "E_KEY", "the key of the URL is not this board's");
  }
  if (strike != nullptr) {
    strike->count = 0;
    strike->until_ms = 0;
  }

  const bool get = strcmp(req.method, "GET") == 0;
  const bool post = strcmp(req.method, "POST") == 0;
  if (strcmp(req.path, "/favicon.ico") == 0) return route_favicon(req, reply, nullptr);
  if (strcmp(req.path, "/") == 0) {
    if (!get) return say_error(reply, 405, "E_METHOD", "the home page is a GET");
    return route_home(req, reply, nullptr);
  }
  if (strcmp(req.path, "/status/") == 0) {
    if (!get) return say_error(reply, 405, "E_METHOD", "the status is a GET");
    return route_status(req, reply, nullptr);
  }
  if (strcmp(req.path, "/take_picture/") == 0) {
    if (!get) return say_error(reply, 405, "E_METHOD", "a picture is a GET");
    return route_picture(req, reply, nullptr);
  }
  if (strcmp(req.path, "/stream/") == 0) {
    if (!get) return say_error(reply, 405, "E_METHOD", "a stream is a GET");
    return route_stream(req, reply, nullptr);
  }
  if (strcmp(req.path, "/control/") == 0) {
    if (!get) return say_error(reply, 405, "E_METHOD", "the commands are a GET");
    return route_control(req, reply, nullptr);
  }
  if (strcmp(req.path, "/rotate_key/") == 0) {
    if (!post) return say_error(reply, 405, "E_METHOD", "a new key is a POST");
    return route_rotate(req, reply, nullptr);
  }
  if (strcmp(req.path, "/reboot/") == 0) {
    if (!post) return say_error(reply, 405, "E_METHOD", "a reboot is a POST");
    return route_reboot(req, reply, nullptr);
  }
  if (is_app_path(req.method, req.path)) {
    // **El pompat**: la tasca del servidor espera aquí el torn de l'app, que és qui té la pàgina (docs/30, docs/47).
    if (server != nullptr && server->web_park(req, reply, 2000)) return true;
    ++g_timeouts;
    return say_error(reply, 503, "E_APP", "the app did not answer in time");
  }
  return say_error(reply, 404, "E_PATH", "there is no page at that path");
}

// **La clau girada s'ha de desar on l'app va dir** (docs/47): el camí que arriba és el que una app veu (`/data/<id>/key`),
// o sigui que es resol pel VFS del sistema —muntatge i ruta dins el volum— i no es munta a mà, que és el que deixava la clau
// nova sense desar i la vella tornant al següent reinici.
void save_key_path() {
  if (g_key_path[0] == '\0') return;
  hal::IStorage* disk = nullptr;
  char rel[128] = {0};
  if (!vfs::resolve(g_key_path, disk, rel, sizeof rel) || disk == nullptr) {
    log_printf(pal::kLogWarn, "WEB", "%s is not a place of this system", g_key_path);
    return;
  }
  hal::FileSlot slot;
  if (!disk->open(rel, hal::OpenMode::kWrite, slot)) {
    log_printf(pal::kLogWarn, "WEB", "the new key was not opened at %s", g_key_path);
    return;
  }
  const int32_t wrote = disk->write(slot, g_key, strlen(g_key));
  disk->close(slot);
  if (wrote != static_cast<int32_t>(strlen(g_key))) {
    log_printf(pal::kLogWarn, "WEB", "the new key was not written to %s", g_key_path);
  } else {
    log_printf(pal::kLogInfo, "WEB", "the new key is kept at %s", g_key_path);
  }
}

// ---- les portes, en el vocabulari del nucli ----

bool op_available() { return the_server() != nullptr && the_server()->web_present(); }
bool op_secure() { return the_server() != nullptr && the_server()->web_secure(); }
bool op_start(uint16_t port, const char* key, const char* path) { return start(port, key, path); }
bool op_stop() { return stop(); }
bool op_key(char* out, size_t cap) {
  if (g_key[0] == '\0') return false;
  snprintf(out, cap, "%s", g_key);
  return true;
}
bool op_rotate(char* out, size_t cap) { return rotate_key(out, cap); }

bool op_route(const char* method, const char* path) {
  if (method == nullptr || path == nullptr) return false;
  for (uint32_t i = 0; i < g_app_route_count; ++i) {
    if (strcmp(g_app_routes[i].method, method) == 0 && strcmp(g_app_routes[i].path, path) == 0) return true;
  }
  if (g_app_route_count >= kAppRoutesMax) return false;
  if (strlen(path) >= sizeof(g_app_routes[0].path) || strlen(method) >= sizeof(g_app_routes[0].method)) return false;
  AppPath& slot = g_app_routes[g_app_route_count];
  snprintf(slot.method, sizeof slot.method, "%s", method);
  snprintf(slot.path, sizeof slot.path, "%s", path);
  ++g_app_route_count;
  return true;
}

bool op_take(luabind::WebAsk& ask) {
  hal::IWebServer* server = the_server();
  if (server == nullptr) return false;
  hal::WebPending pending;
  if (!server->web_take(pending)) return false;
  snprintf(ask.method, sizeof ask.method, "%s", pending.method);
  snprintf(ask.path, sizeof ask.path, "%s", pending.path);
  snprintf(ask.query, sizeof ask.query, "%s", pending.query);
  snprintf(ask.client, sizeof ask.client, "%s", pending.client);
  return true;
}

bool op_answer(const luabind::WebSay& say_in) {
  hal::IWebServer* server = the_server();
  if (server == nullptr) return false;
  hal::WebReply reply;
  reply.status = say_in.status;
  reply.type = say_in.type;
  reply.body = say_in.body;
  reply.len = static_cast<uint32_t>(say_in.len);
  g_bytes_out += reply.len;
  return server->web_answer(reply);
}

bool op_status(luabind::WebStatus& out) {
  hal::IWebServer* server = the_server();
  out.on = g_on;
  out.secure = op_secure();
  out.port = g_port;
  out.requests = g_requests;
  out.pictures = g_pictures;
  out.refused = g_refused;
  out.timeouts = g_timeouts;
  out.bytes_out = g_bytes_out;
  const char* print = (server != nullptr) ? server->web_fingerprint() : "";
  snprintf(out.fingerprint, sizeof out.fingerprint, "%s", (print != nullptr) ? print : "");
  return true;
}

}  // namespace

void boot() {
  luabind::WebOps ops = {};
  ops.available = &op_available;
  ops.secure = &op_secure;
  ops.start = &op_start;
  ops.stop = &op_stop;
  ops.status = &op_status;
  ops.key = &op_key;
  ops.rotate_key = &op_rotate;
  ops.route = &op_route;
  ops.take = &op_take;
  ops.answer = &op_answer;
  luabind::set_web_ops(ops);
}

bool available() { return op_available(); }
bool secure() { return op_secure(); }

bool start(uint16_t port, const char* key, const char* path) {
  hal::IWebServer* server = the_server();
  if (server == nullptr) return false;
  if (g_on) stop();
  // **La clau la dona l'app** (docs/47): el nucli no en genera cap de seu, perquè llavors la URL que una altra placa ha desat
  // deixaria de servir en arrencar la placa.
  snprintf(g_key, sizeof g_key, "%s", (key != nullptr) ? key : "");
  snprintf(g_key_path, sizeof g_key_path, "%s", (path != nullptr) ? path : "");
  g_app_route_count = 0;
  g_port = port;
  server->web_set_handler(&on_request, nullptr);
  if (!server->web_start(port)) {
    g_key[0] = '\0';
    return false;
  }
  // **El port que es diu és el que s'escolta** (1.1.25): a board binds the 443 its page asks for, and the emulator binds the port
  // of its own options —8080, or whatever the case gave it— because a privileged port of the host is not its to take. The number a
  // person reads in the announcement and the URL another board keeps has to be the one the socket answers on, o sigui que es
  // pregunta al HAL i no es repeteix el que l'app ha demanat (docs/47, docs/85).
  const uint16_t bound = server->web_port();
  if (bound != 0) g_port = bound;
  g_on = true;
  return true;
}

bool stop() {
  hal::IWebServer* server = the_server();
  if (server == nullptr) return false;
  const bool was = g_on;
  server->web_stop();
  g_on = false;
  g_app_route_count = 0;
  return was;
}

bool is_on() { return g_on; }

bool status(luabind::WebStatus& out) { return op_status(out); }

void tick(int64_t) {
  for (Strike& strike : g_strikes) {
    if (strike.until_ms != 0 && strike.until_ms <= now_ms()) strike.until_ms = 0;
  }
}

}  // namespace web
}  // namespace kernel
