// **El servei d'A2DP del nucli** (0.200.75): the doors the interpreter calls and the one thing the kernel has to add —turning the
// sound off when the page that made it is gone—.
//
// **Per què això és al nucli i no a l'app**: la pila envia mostres des de la seva tasca i el que fa sonar un to és un estat del
// dispositiu; una app que mor sense parar-lo deixaria un xiu-xiu en un saló buit fins que algú desendollés la placa. `poll()` mira
// si hi ha una pàgina al davant i, si no n'hi ha, calla (docs/30, docs/50, docs/75).
#include "kernel/a2dp.h"

#include "hal/log.h"
#include "kernel/bluetooth.h"
#include "kernel/cfg.h"
#include "kernel/log.h"
#include "kernel/meter.h"
#include "kernel/power.h"
#include "kernel/shell.h"
#include "luabind/luabind.h"
#include "pal/pal.h"

namespace kernel {
namespace a2dp {
namespace {

hal::IA2dp* g_a2dp = nullptr;
// **Una sola vegada per silenci**: el torn passa deu vegades per segon i una línia per volta seria un registre que no es pot llegir
// (docs/30).
bool g_said_the_silence = false;
// **Qui ha demanat el to** (0.200.75, vist a la placa): `bt tone 1000 1000` surt del **prompt**, on no hi ha cap pàgina al davant, i
// la política de sota el va callar al primer torn —el to va durar zero—. El que la regla vol dir és «un to no ha de sobreviure a
// l'app que el va fer sonar», o sigui que el que es recorda és qui el va demanar (docs/30, docs/50).
bool g_asked_by_a_page = false;

// **Qui podia fer-lo sonar i ja no hi és**: `shell::app_running()` és la pregunta del nucli, i una app que hi és no es toca
// (docs/30, docs/50).
bool the_page_is_gone() { return !shell::app_running(); }

}  // namespace

bool start(const char* name) {
  if (g_a2dp == nullptr) return false;
  // **El que costa encendre-la, mesurat**: la pila sencera del fabricant amb el Classic i l'A2DP, que és la xifra que decideix si aquesta
  // placa pot enviar so (docs/30, docs/75).
  meter::Scope scope(meter::kRadioUp);
  const bool ok = g_a2dp->start(name);
  // **I si el que li va faltar era la memòria, es demana un reinici en silenci** (0.200.75, l'amo: *«Si al encendre bluetooth o wifi el
  // sistema es quede sense memoria, vull: Que es reinicii el sistema sense tocar la pantalla … Que es torni a intentar arrencar la radio
  // dessitjada. Si no es possible informar que no es pot aixecar. … s'aplica a totes les plaques.»*): aquesta font de so **és** el
  // Bluetooth d'aquesta banda, o sigui que passa per la mateixa porta que el teclat de l'ATOM —el reinici no es fa dins d'aquesta crida,
  // perquè hi pot haver un torn d'una app a mig fer, sinó al torn següent— (docs/30, docs/50, docs/75).
  if (!ok && g_a2dp->last_refusal_was_memory()) {
    power::ask_for_a_silent_restart(power::Radio::kBluetooth);
    log_printf(pal::kLogWarn, "A2DP", "what it was missing is memory: the board is asked to start again and try once more");
  }
  return ok;
}

// **Aquesta banda fa el Bluetooth amb la font de so i no amb el teclat** (0.200.75): the same chip is compiled with two radios, and this is
// the one question that decides which of the two answers the switch of Settings, the second chance of a silent restart and the `bt` of the
// prompt (docs/30, docs/50).
bool is_the_bluetooth_radio() { return (g_a2dp != nullptr) && !bt::available(); }

void stop() {
  if (g_a2dp != nullptr) g_a2dp->stop();
}

bool is_on() { return (g_a2dp != nullptr) && g_a2dp->is_on(); }

bool discover(uint32_t ms) { return (g_a2dp != nullptr) && g_a2dp->discover(ms); }

uint8_t peer_count() { return (g_a2dp != nullptr) ? g_a2dp->peers(nullptr, 0) : 0; }

bool peer(uint8_t index, hal::A2dpPeer& out) {
  if (g_a2dp == nullptr) return false;
  // **Una fila i prou**: el HAL dona la llista sencera, i demanar-la tota per una fila seria una còpia de vuit aparells per cada
  // línia d'una pàgina (docs/30).
  hal::A2dpPeer rows[16];
  const uint8_t total = g_a2dp->peers(rows, 16);
  if (index >= total) return false;
  out = rows[index];
  return true;
}

bool connect(uint8_t index) { return (g_a2dp != nullptr) && g_a2dp->connect(index); }

bool connect_to(const char* name_or_address) { return (g_a2dp != nullptr) && g_a2dp->connect_to(name_or_address); }

void disconnect() {
  if (g_a2dp != nullptr) g_a2dp->disconnect();
}

bool connected() { return (g_a2dp != nullptr) && g_a2dp->connected(); }

const char* local_name() { return (g_a2dp != nullptr) ? g_a2dp->local_name() : ""; }

const char* peer_name() { return (g_a2dp != nullptr) ? g_a2dp->peer_name() : ""; }

const char* peer_address() { return (g_a2dp != nullptr) ? g_a2dp->peer_address() : ""; }

const char* state() { return (g_a2dp != nullptr) ? g_a2dp->state_word() : "off"; }

bool tone(uint32_t hz, uint32_t ms) {
  if (g_a2dp == nullptr) return false;
  g_said_the_silence = false;
  // **I queda dit qui el demana**: una pàgina (una app de Lua) o el prompt, que no en té cap (docs/30, docs/50).
  g_asked_by_a_page = shell::app_running();
  return g_a2dp->tone(hz, ms);
}

void silence() {
  if (g_a2dp != nullptr) g_a2dp->silence();
}

bool tone_playing() { return (g_a2dp != nullptr) && g_a2dp->tone_playing(); }

bool tune(const hal::A2dpStep* steps, uint8_t count) {
  if (g_a2dp == nullptr) return false;
  g_said_the_silence = false;
  g_asked_by_a_page = shell::app_running();
  return g_a2dp->tune(steps, count);
}

bool tune_playing() { return (g_a2dp != nullptr) && g_a2dp->tune_playing(); }

uint8_t volume() { return cfg::bt_volume(); }

// **El volum es desa i s'aplica**: the driver says whether the number is one it can send, i el que es queda al magatzem és el que ha
// acceptat, o sigui que el que una persona tria aquí és el que sonarà a la propera arrencada (docs/30, docs/50, docs/70).
bool set_volume(uint8_t percent) {
  if ((g_a2dp != nullptr) && !g_a2dp->set_volume_percent(percent)) return false;
  return cfg::set_bt_volume(percent);
}

const char* last_error() { return (g_a2dp != nullptr) ? g_a2dp->last_error() : "this board cannot send sound"; }

void poll() {
  if (g_a2dp == nullptr) return;
  // **I el corrent del so, tancat quan ja no hi ha res a dir** (0.200.75): the stack's encoder holds the memory of the stream, and a
  // board that has stopped sending must give it back —a link that is up and silent costs the link and nothing else— (docs/50, docs/75).
  g_a2dp->poll_the_stream();
  // **Un to del prompt no té pàgina i no s'ha de callar sol**: el va demanar una persona que té `bt silence` al davant, i el que la
  // regla protegeix és el to d'una app que ja no hi és (docs/30, docs/50).
  if (!g_asked_by_a_page || !the_page_is_gone()) {
    g_said_the_silence = false;
    return;
  }
  if (!g_a2dp->tone_playing()) return;
  g_a2dp->silence();
  if (!g_said_the_silence) {
    g_said_the_silence = true;
    log_printf(pal::kLogInfo, "A2DP", "the page that asked for the tone is gone: the tone is off");
  }
}

bool boot(hal::IPlatform& platform) {
  g_a2dp = platform.a2dp();
  // **El que Lua pot veure**: un punter per porta i res més, i la taula sencera absent quan no hi ha font de so —una crida que no
  // hi és no és una crida que menteix (docs/30).
  luabind::A2dpOps ops = {};
  if (g_a2dp != nullptr) {
    ops.available = &available;
    ops.start = &start;
    ops.stop = &stop;
    ops.is_on = &is_on;
    ops.discover = &discover;
    ops.peer_count = &peer_count;
    ops.peer = &peer;
    ops.connect = &connect;
    ops.connect_to = &connect_to;
    ops.disconnect = &disconnect;
    ops.connected = &connected;
    ops.peer_name = &peer_name;
    ops.peer_address = &peer_address;
    ops.state = &state;
    ops.tone = &tone;
    ops.silence = &silence;
    ops.tone_playing = &tone_playing;
    ops.volume = &volume;
    ops.set_volume = &set_volume;
    ops.last_error = &last_error;
  }
  luabind::set_a2dp_ops(ops);
  // **I el volum que la persona va triar**, aplicat quan la font hi és: el driver comença al seu vint-i-cinc per cent i el que mana és
  // el magatzem (docs/30, docs/70).
  if (g_a2dp != nullptr) (void)g_a2dp->set_volume_percent(cfg::bt_volume());
  return g_a2dp != nullptr;
}

bool available() { return g_a2dp != nullptr && g_a2dp->available(); }

bool last_refusal_was_memory() { return (g_a2dp != nullptr) && g_a2dp->last_refusal_was_memory(); }

// **El so que surt, comptat pel driver** (1.0.2): the data callback of the source counts every buffer it fills, i el llum de la placa
// pregunta aquest número cada torn per saber si hi ha dades passant. **No és un comptador del nucli**: el que compta és qui omple el
// buffer, que és l'única cosa que sap si el so va de debò (docs/30, docs/50).
uint32_t fed_calls() { return (g_a2dp != nullptr) ? g_a2dp->fed_calls() : 0; }

}  // namespace a2dp
}  // namespace kernel
