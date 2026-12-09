// **La càmera del sistema** (1.1.0): una sola instància, oberta quan algú la vol i adormida quan no. El que hi ha aquí és la
// política —qui mana, quant triga a adormir-se, quants cops s'ha demanat— i el maquinari és del HAL (docs/47, docs/50).
#include "kernel/camera.h"

#include "kernel/cfg.h"

#include "kernel/log.h"
#include "luabind/luabind.h"
#include "pal/pal.h"

namespace kernel {
namespace camera {
namespace {

// **La placa es pregunta cada cop i la resposta no es desa** (1.1.23): el HAL ja té el seu driver en un `static`
// —`esp32_camera_with` el fa una vegada— i el que aquesta funció desava era una segona memòria cau que deia el mateix
// per sempre. A l'emulador el model mana i la suite en canvia un de cada cas: una resposta desada quan la placa era
// l'ATOM deixava la TimerCamera sense taula `camera` (mesurat, 9/12, i era el vermell de tres casos de docs/47).
hal::ICamera* the_camera() { return hal::platform().camera(); }

bool g_open = false;
hal::CameraSize g_size = hal::CameraSize::kSVGA;
uint8_t g_quality = 12;
uint32_t g_pictures = 0;
bool g_frame_out = false;
int64_t g_last_use_ms = 0;
uint32_t g_idle_ms = 60 * 1000;
bool g_asleep = false;

// ---- les portes, en el vocabulari del nucli i sense Lua pel mig (docs/20, docs/30) ----

bool op_available() { return available(); }

const char* op_sensor() { return sensor(); }

bool op_begin(const char* size, int32_t quality) {
  hal::CameraSize wanted = g_size;
  if (size != nullptr) {
    if (!hal::camera_size_from_name(size, wanted)) return false;
  }
  const int32_t asked = (quality >= 0 && quality <= 63) ? quality : static_cast<int32_t>(g_quality);
  return begin(wanted, static_cast<uint8_t>(asked));
}

bool op_ready() { return ready(); }
bool op_is_open() { return is_open(); }

bool op_set(const char* knob, int32_t value) {
  hal::CameraKnob named = hal::CameraKnob::kQuality;
  if (!hal::camera_knob_from_name(knob, named)) return false;
  int32_t low = 0;
  int32_t high = 0;
  hal::camera_knob_range(named, low, high);
  if (value < low || value > high) return false;
  return set(named, value);
}

bool op_get(const char* knob, int32_t& value) {
  hal::CameraKnob named = hal::CameraKnob::kQuality;
  if (!hal::camera_knob_from_name(knob, named)) return false;
  return get(named, value);
}

bool op_flash(bool on) { return flash(on); }
void op_sleep() { sleep_now(); }
uint32_t op_pictures() { return pictures(); }

bool op_status(luabind::CameraOps::Status& out) {
  out.camera = available();
  out.ready = ready();
  out.open = is_open();
  out.asleep = asleep();
  out.size = hal::camera_size_name(g_size);
  out.quality = g_quality;
  out.pictures = g_pictures;
  out.idle_ms = g_idle_ms;
  return out.camera;
}

}  // namespace

void boot() {
  // **El que la placa recorda** (1.1.1, docs/47): `cfg::boot` ja ha llegit l'NVS quan el nucli arriba aquí (kernel.cpp), o sigui
  // que la son del sensor neix amb el valor de la persona i no amb el de fàbrica.
  set_idle_ms(static_cast<uint32_t>(kernel::cfg::camera_idle_seconds()) * 1000);
  luabind::CameraOps ops = {};
  ops.available = &op_available;
  ops.sensor = &op_sensor;
  ops.begin = &op_begin;
  ops.ready = &op_ready;
  ops.is_open = &op_is_open;
  ops.set = &op_set;
  ops.get = &op_get;
  ops.flash = &op_flash;
  ops.sleep = &op_sleep;
  ops.status = &op_status;
  ops.pictures = &op_pictures;
  luabind::set_camera_ops(ops);
}

bool available() {
  hal::ICamera* cam = the_camera();
  return cam != nullptr && cam->camera_present();
}

const char* sensor() {
  hal::ICamera* cam = the_camera();
  return (cam != nullptr && cam->camera_present()) ? cam->camera_sensor() : "";
}

bool ready() {
  hal::ICamera* cam = the_camera();
  return cam != nullptr && cam->camera_ready();
}

bool is_open() { return g_open; }
hal::CameraSize size() { return g_size; }
uint8_t quality() { return g_quality; }

const char* why() {
  hal::ICamera* cam = the_camera();
  return (cam != nullptr) ? cam->camera_why() : "";
}

bool begin(hal::CameraSize size_wanted, uint8_t quality_wanted) {
  hal::ICamera* cam = the_camera();
  if (cam == nullptr || !cam->camera_present()) return false;
  if (g_open) {
    if (g_size == size_wanted && g_quality == quality_wanted) {
      g_last_use_ms = pal::system().millis();
      g_asleep = false;
      return true;
    }
    // **Un canvi de mida torna a obrir el sensor**: el driver no el canvia sol sense tornar-li els buffers, i la mida és el que
    // fa la foto gran o petita (docs/47).
    cam->camera_sleep();
    g_open = false;
  }
  hal::CameraSetup setup;
  setup.size = size_wanted;
  setup.quality = quality_wanted;
  // **Tres coixins i no dos** (1.1.10): mentres s'envia una foto per HTTPS el sensor segueix escrivint, i amb dos n'hi ha prou que
  // la tasca de la càmera s'encansi perquè la cua d'esdeveniments desbordi (`cam_hal: EV-EOF-OVF`). Un tercer coixí és un
  // fotograma més d'aire i, a 800x600 en JPEG, noranta-sis kilobytes de PSRAM (docs/47, docs/75).
  setup.buffers = 3;
  setup.latest = true;
  if (!cam->camera_begin(setup)) return false;
  g_open = true;
  g_size = size_wanted;
  g_quality = quality_wanted;
  g_asleep = false;
  g_last_use_ms = pal::system().millis();
  return true;
}

bool frame(hal::CameraFrame& out, uint32_t timeout_ms) {
  hal::ICamera* cam = the_camera();
  if (cam == nullptr || !cam->camera_present()) return false;
  if (g_frame_out) return false;
  g_last_use_ms = pal::system().millis();
  g_asleep = false;
  if (cam->camera_frame(out, timeout_ms)) {
    g_frame_out = true;
    ++g_pictures;
    return true;
  }
  // **El sensor s'ha encallat i es torna a obrir** (1.1.10, i ve del `cam_hal: EV-EOF-OVF` de la placa): quan la cua
  // d'esdeveniments del driver desborda, aquest atura el DMA i deixa el seu estat a `IDLE`; si els coixins es queden marcats com
  // a ocupats, cap fotograma més no arriba i `esp_camera_fb_get` espera quatre segons i torna NULL. Un fotograma llençat és
  // normal; un driver que no es recupera sol, no, i esperar que es desencalli tot sol és una càmera que deixa de fer fotos fins
  // al proper reinici. Tancar-lo i tornar-lo a obrir és el que fa el fabricant al seu propi codi quan la foto no arriba, i aquí
  // costa el mateix que despertar-lo (docs/47).
  log_printf(pal::kLogWarn, "CAM", "no picture came: the sensor is opened again");
  const hal::CameraSize keep_size = g_size;
  const uint8_t keep_quality = g_quality;
  sleep_now();
  if (!begin(keep_size, keep_quality)) {
    log_printf(pal::kLogWarn, "CAM", "the sensor did not come back: %s", why());
    return false;
  }
  if (!cam->camera_frame(out, timeout_ms)) return false;
  g_frame_out = true;
  ++g_pictures;
  return true;
}

void release() {
  hal::ICamera* cam = the_camera();
  g_frame_out = false;
  if (cam != nullptr && cam->camera_present()) cam->camera_release();
}

bool set(hal::CameraKnob knob, int32_t value) {
  hal::ICamera* cam = the_camera();
  if (cam == nullptr || !cam->camera_present()) return false;
  if (!is_open() && !begin(g_size, g_quality)) return false;
  if (knob == hal::CameraKnob::kQuality) g_quality = static_cast<uint8_t>(value);
  return cam->camera_set(knob, value);
}

bool get(hal::CameraKnob knob, int32_t& value) {
  hal::ICamera* cam = the_camera();
  if (cam == nullptr || !cam->camera_present()) return false;
  return cam->camera_get(knob, value);
}

bool flash(bool on) {
  hal::ICamera* cam = the_camera();
  if (cam == nullptr || !cam->camera_present()) return false;
  return cam->camera_flash(on);
}

void sleep_now() {
  hal::ICamera* cam = the_camera();
  if (cam == nullptr || !cam->camera_present()) return;
  if (!g_open) return;
  cam->camera_sleep();
  g_open = false;
  g_asleep = true;
}

void tick(int64_t now_ms) {
  if (!g_open || g_frame_out || g_idle_ms == 0) return;
  if (now_ms - g_last_use_ms < static_cast<int64_t>(g_idle_ms)) return;
  sleep_now();
}

void set_idle_ms(uint32_t ms) { g_idle_ms = ms; }
uint32_t idle_ms() { return g_idle_ms; }
bool asleep() { return g_asleep; }
uint32_t pictures() { return g_pictures; }

}  // namespace camera
}  // namespace kernel
