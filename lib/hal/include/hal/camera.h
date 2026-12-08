// **La càmera de la placa: un sensor que fa fotos i els seus comandaments** (1.1.0).
//
// Un sensor DVP no és un sensor de dues xifres: és un aparell amb una **cua de fotogrames a la PSRAM**, una vintena de
// comandaments (`quality`, `hmirror`, `aec`…) i un sol camí de dades que no es pot compartir. Per això la interfície té tres
// coses i prou: **com s'obre** (`CameraSetup`), **com es demana un fotograma** (`camera_frame` + `camera_release`, amb el
// buffer vàlid entremig i sense cap còpia) i **quins comandaments té** (`CameraKnob`, una llista única que fan servir l'API de
// Lua i els endpoints del servei web, o sigui que no n'hi ha dues d'iguals).
//
// **No hi ha res de la política aquí**: qui encén la càmera, quan s'adorm per no buidar la cel·la i qui pot demanar una foto
// és del nucli i de l'app (docs/30, docs/47, docs/50).
#ifndef LUNOK_HAL_CAMERA_H
#define LUNOK_HAL_CAMERA_H

#include <stddef.h>
#include <stdint.h>

namespace hal {

// **La mida de la foto, pel seu nom**: les mateixes paraules al camí de la URL (`?size=vga`) i a `camera.begin`, i en l'ordre
// del driver perquè el número que viatja sigui el seu (`FRAMESIZE_*`).
enum class CameraSize : uint8_t { kQQVGA = 0, kQVGA, kVGA, kSVGA, kXGA, kUXGA };

const char* camera_size_name(CameraSize size);
bool camera_size_from_name(const char* name, CameraSize& out);
uint16_t camera_size_width(CameraSize size);
uint16_t camera_size_height(CameraSize size);

// **Els comandaments del sensor, amb el nom que tenen al full del fabricant** (OV3660/OV2640: `sensor_t` del driver). La
// llista és la de debò i no una tria: el que hi ha aquí és el que `/control/` escriu i `camera.set` toca (docs/47).
enum class CameraKnob : uint8_t {
  kQuality = 0,  // 0–63, més baix és més bo
  kBrightness,
  kContrast,
  kSaturation,
  kSharpness,
  kDenoise,
  kSpecialEffect,
  kWbMode,
  kAwb,
  kAwbGain,
  kAec,
  kAec2,
  kAeLevel,
  kAecValue,
  kAgc,
  kAgcGain,
  kGainCeiling,
  kBpc,
  kWpc,
  kRawGma,
  kLenc,
  kHmirror,
  kVflip,
  kDcw,
  kColorbar
};

const char* camera_knob_name(CameraKnob knob);
// Quants comandaments hi ha, que és el que recorre `/control/` per tornar-los tots (docs/47).
uint32_t camera_knob_count();
bool camera_knob_from_name(const char* name, CameraKnob& out);
// El rang que el driver accepta, dit pel driver i no endevinat per qui pregunta.
void camera_knob_range(CameraKnob knob, int32_t& low, int32_t& high);

struct CameraSetup {
  CameraSize size = CameraSize::kSVGA;
  uint8_t quality = 12;  // 0–63 del driver: més baix, més bo i més gran
  uint8_t buffers = 2;   // un o dos fotogrames a la PSRAM
  bool latest = true;    // agafa el fotograma més nou i no el primer de la cua
};

// **Un fotograma cedit i no copiat**: `data` és del driver i només val fins a `camera_release`, o sigui que qui l'envia el
// fa sortir a trossos i el torna de seguida (docs/47, docs/75).
struct CameraFrame {
  const uint8_t* data = nullptr;
  uint32_t len = 0;
  uint16_t width = 0;
  uint16_t height = 0;
};

class ICamera {
 public:
  virtual ~ICamera() {}
  // Si aquesta placa té el sensor i el driver. Una placa que diu que no no rep cap crida.
  virtual bool camera_present() const = 0;
  // El model del sensor en paraules ("OV3660"), o "" quan no n'hi ha.
  virtual const char* camera_sensor() = 0;
  // Encendre el sensor amb aquesta configuració. És idempotent: el que ja hi és no es torna a obrir.
  virtual bool camera_begin(const CameraSetup& setup) = 0;
  virtual bool camera_ready() const = 0;
  // **Per què no s'ha obert, en una línia i per llegir-la** (1.1.5, docs/47): el codi del driver i, si el bus s'ha pogut
  // preguntar, qui hi ha contestat. Una placa que diu «no s'ha obert» i no diu res més obliga a endevinar entre el sensor, el
  // cable, el rellotge i la memòria. Buit quan no hi ha hagut cap fallada.
  virtual const char* camera_why() const { return ""; }
  // Un fotograma en JPEG. False quan no n'hi ha (el sensor no respon, o n'hi ha un de cedit i no tornat).
  virtual bool camera_frame(CameraFrame& out, uint32_t timeout_ms) = 0;
  // Tornar el fotograma al driver. Qui demana ha de cridar-ho **sempre**, també quan l'enviament ha fallat.
  virtual void camera_release() = 0;
  virtual bool camera_set(CameraKnob knob, int32_t value) = 0;
  virtual bool camera_get(CameraKnob knob, int32_t& value) = 0;
  // Tots els comandaments al seu valor de sempre.
  virtual bool camera_reset() = 0;
  // El llum de la placa, que en aquesta banda és el flaix de la càmera (docs/50).
  virtual bool camera_flash(bool on) = 0;
  // **Adormir el sensor quan no el vol ningú**: la cel·la de la TimerCamera és de 270 mAh i la càmera és l'única cosa que la
  // fa baixar (docs/50, docs/75).
  virtual void camera_sleep() = 0;
};

}  // namespace hal

#endif  // LUNOK_HAL_CAMERA_H
