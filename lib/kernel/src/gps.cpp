// **El cel, llegit i cregut** (0.192.63): el perquè és a la capçalera; aquí hi ha el torn que llegeix el receptor, el comptador
// del que costa i les dues decisions que no són del driver —quan s'ha de llegir i si l'hora del cel mana— (docs/30, docs/50).
#include "kernel/gps.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "hal/civil.h"
#include "hal/log.h"
#include "kernel/cfg.h"
#include "kernel/vfs.h"
#include "kernel/meter.h"
#include "pal/pal.h"

#include "luabind/luabind.h"

namespace kernel {
namespace gps {
namespace {

// **El vigilant del cable** (0.192.90, l'amo: *«L'app de GPS fa alguna cosa quan no troba senyal? per exemple, reintentar-ho a cada
// pas amb una alarma o el torn? o el sistema ja s'en ocupa d'anar escoltant?»*). El que el sistema ja fa és **escoltar a cada torn**:
// `poll` llegeix el que la UART tingui i no espera ningú. El que no feia era **tornar a lligar el cable**: si el mòdul no va contestar
// quan es va encendre —el rail encara pujava, el ritme era l'altre, el cable s'havia mogut—, `g_on` es quedava fals per sempre i la
// pàgina deia «the receiver is off» fins a reiniciar; i si contestava i després callava (una baixada del rail, un reset del mòdul), la
// UART es quedava buida i ningú se n'adonava.
//
// Ara: si fa `kSilentMs` que no arriba cap frase i el mòdul és volgut, es tanca la UART i es torna a sondar; i si el mòdul no hi és,
// es reintenta amb una espera que dobla, per no pagar un sondeig de dos segons i mig cada deu segons en una placa sense receptor
// (docs/30, docs/50).
const int64_t kSilentMs = 8000;
const int64_t kRetryFirstMs = 30000;
const int64_t kRetryMaxMs = 480000;

hal::IGps* g_gps = nullptr;
// **El que s'ha llegit l'última vegada**, i si el mòdul és encès (0.192.63). El capejament es recorda aquí i no al driver perquè
// és una decisió del sistema: el mòdul es pot apagar quan la pàgina marxa i el driver no ha de saber qui el mira (docs/50).
hal::GpsFix g_fix;
bool g_on = false;
bool g_begun = false;
// **L'última hora que s'ha cregut i quant s'ha mogut el rellotge** (docs/30): `-1` vol dir mai.
int64_t g_sync_ms = -1;
// **Quan es va veure una posició per última vegada** (0.192.63): és el que fa que una pàgina pugui dir «fa vint segons que no en
// té» en comptes d'ensenyar l'última que va veure com si fos d'ara (docs/30).
int64_t g_last_fix_ms = -1;
int64_t g_shift_ms = 0;
// **Quan algú ha mirat el cel per última vegada** (1.0.15, l'amo: *«l'icona de GPS a la barra només quan el GPS està en us»*): the
// doors that hand a position or the sky out stamp this, i és el que fa que la icona de la franja digui **qui l'està fent servir** i no
// només que el mòdul tingui corrent. `-1` vol dir que ningú no l'ha mirat en aquesta encesa (docs/30, docs/50).
int64_t g_asked_ms = -1;
// **I quant de temps compta com a «en ús»**: una pàgina demana la posició cada segon i la del cel cada sis, o sigui que cinc segons
// cobreixen una pàgina que hi és i fan que la icona s'apagui sola mig segon després de tancar-la (docs/30, docs/50).
const int64_t kUseWindowMs = 5000;
// **I quant de temps compta com «el cel està parlant»**: el receptor parla un cop per segon quan està bé i el vigilant el dona per mort
// als vuit segons, o sigui que quatre segons són quatre frases seguides i cap ni una d'un mòdul que ha callat (docs/30, docs/50).
const int64_t kHeardWindowMs = 4000;
// **El vigilant** (0.192.90): quan es va sentir una frase per última vegada, quan toca tornar a provar i amb quina espera, i si algú
// vol el mòdul (una pàgina l'ha demanat o el rellotge se'l creu). `wanted` no el toca el vigilant: apagar-lo és una decisió d'una
// persona i tornar-lo a encendre sol seria desfer-la (docs/30, docs/50).
bool g_wanted = false;
int64_t g_heard_ms = -1;
uint32_t g_heard_sentences = 0;
int64_t g_next_try_ms = 0;
int64_t g_retry_ms = kRetryFirstMs;
// **Una sincronització per minut com a molt** (0.192.63): the sky says the time every second and the clock only needs to be told
// once; a `set_epoch` is a write to the chip's RTC and to the wall clock, i fer-ho seixanta vegades per minut seria gastar el
// rellotge per res (docs/50, docs/60).
const int64_t kSyncEveryMs = 60000;
// **I el que ha de córrer el rellotge per creure-la**: a fix that says the same second as the clock is not news. Two seconds is
// the resolution of the sentences (docs/50).
const int64_t kSyncThresholdMs = 2000;

int64_t mono_ms() { return static_cast<int64_t>(pal::system().millis()); }

// **El desfasament que el cel proposa**: la longitud és l'hora del sol, i quinze graus són una hora. Un receptor no diu la zona
// horària —NMEA no en porta—, o sigui que el que es pot fer és arrodonir la longitud a l'hora més propera, que és cert a gairebé
// tot el món i no ho és a les zones que un país s'inventa (l'Índia, la Xina, l'Argentina). **Per això es diu al registre**: la
// persona ha de saber que la zona que té és la del sol i no la del seu govern (docs/30, docs/60).
int32_t the_offset_of_the_sun(int32_t lon_e7) {
  const double degrees = static_cast<double>(lon_e7) / 10000000.0;
  int32_t hours = static_cast<int32_t>(lround(degrees / 15.0));
  if (hours > 14) hours = 14;
  if (hours < -14) hours = -14;
  return hours * 60;
}

// **Creure el cel** (0.192.63, l'amo: *«En cas d'activa el GPS, es sincronitzarà el rellotge, tant intern com l'RTC»*). El que
// s'escriu és l'època del rellotge, que és la mateixa que la de la RTC del xip —el HAL la hi desa—, i el desfasament de la zona
// quan la persona ha demanat que el cel també la digui. Les dues coses es diuen al registre amb el número que s'han mogut, perquè
// una placa que salta dos minuts cada minut és una cosa que s'ha de poder veure (docs/30, docs/60).
void believe_the_sky(const hal::GpsFix& fix) {
  if (!fix.time.valid || fix.time.year < 2024) return;
  hal::IClock* clock = hal::platform().clock();
  if (clock == nullptr) return;
  const int64_t mono = mono_ms();
  if (g_sync_ms >= 0 && mono - g_sync_ms < kSyncEveryMs) return;

  const int64_t epoch = hal::civil_to_epoch_ms(fix.time.year, fix.time.month, fix.time.day, fix.time.hour, fix.time.minute,
                                              fix.time.second);
  if (epoch <= 0) return;
  const int64_t now = clock->epoch_ms();
  const int64_t shift = now - epoch;
  // **Una diferència que no val la pena no es toca**: els centèsims i el segon de la frase fan que el rellotge i el cel mai no
  // siguin iguals al mil·lisegon, i escriure la RTC per mig segon és desgastar-la per res (docs/50, docs/60).
  if (now > 0 && shift < kSyncThresholdMs && shift > -kSyncThresholdMs) {
    g_sync_ms = mono;
    g_shift_ms = 0;
    return;
  }
  if (!clock->set_epoch_ms(epoch + static_cast<int64_t>(fix.time.hundredths) * 10)) {
    hal::logf(pal::kLogWarn, "GPS", "the sky says %04u-%02u-%02u %02u:%02u:%02u and the clock did not take it", fix.time.year,
         fix.time.month, fix.time.day, fix.time.hour, fix.time.minute, fix.time.second);
    return;
  }
  g_sync_ms = mono;
  g_shift_ms = (now > 0) ? shift : 0;
  hal::logf(pal::kLogInfo, "GPS", "the clock is the sky's: %04u-%02u-%02u %02u:%02u:%02u UTC (%+lld ms)", fix.time.year,
       fix.time.month, fix.time.day, fix.time.hour, fix.time.minute, fix.time.second,
       static_cast<long long>(g_shift_ms));

  // **I la zona, que el cel no diu**: NMEA no porta cap zona horària, o sigui que el que es fa és la del sol —la longitud
  // arrodonida a l'hora— i es diu que és això i no el que un govern ha decidit (docs/30, docs/60).
  if (!fix.valid) return;
  const int32_t minutes = the_offset_of_the_sun(fix.lon_e7);
  if (minutes == cfg::tz_minutes()) return;
  if (cfg::set_tz_minutes(minutes)) {
    hal::logf(pal::kLogInfo, "GPS", "and the hour of the person is the sun's: longitude %0.4f° is UTC%+d:%02d",
         static_cast<double>(fix.lon_e7) / 10000000.0, static_cast<int>(minutes / 60),
         static_cast<int>((minutes < 0) ? -minutes % 60 : minutes % 60));
  }
}

// **El vigilant, a cada torn** (0.192.90): el que el sistema ja fa és escoltar —aquest `poll` llegeix el que la UART tingui i no espera
// ningú—, i el que faltava era tornar a lligar el cable quan no hi ha res a escoltar. Dues maneres de no tenir-lo lligat: el mòdul no
// va contestar quan es va encendre, o va contestar i després ha callat (docs/30, docs/50).
void watch_the_wire() {
  const int64_t now = mono_ms();
  if (g_on) {
    if (g_heard_ms < 0) g_heard_ms = now;
    // **Un mòdul que parla cada segon i fa vuit que calla no parla**: es tanca la UART i es torna a sondar, i es diu una vegada perquè
    // una línia cada vuit segons en un receptor mort és el registre que l'amo no vol (docs/50).
    if (now - g_heard_ms >= kSilentMs) {
      hal::logf(pal::kLogWarn, "GPS", "the receiver has said nothing for %d ms: looking for it again",
                static_cast<int>(now - g_heard_ms));
      (void)the_wire_gone();
      g_next_try_ms = now;
    }
    return;
  }
  if (!g_wanted) return;
  if (now < g_next_try_ms) return;
  // **Tornar-lo a provar**: si no hi és, l'espera dobla fins a vuit minuts, perquè una placa sense receptor no ha de pagar un sondeig de
  // dos segons i mig cada mig minut (docs/50).
  if (turn_on()) return;
  g_next_try_ms = now + g_retry_ms;
  g_retry_ms = (g_retry_ms * 2 > kRetryMaxMs) ? kRetryMaxMs : g_retry_ms * 2;
}

}  // namespace

bool available() { return g_gps != nullptr; }

bool powered() { return g_on; }

// **«En ús» vol dir que el cel està parlant o que algú el mira** (1.0.15 i 1.0.16, l'amo: *«l'icona de GPS a la barra només quan el GPS
// està en us»* i *«Quan el sistema llegeix nemea per guardar historic SI es mostra (mentre es reben linies, es un ús actiu)»*):
// the icon of the strip is not a sign that the module has current —the clock of the sky turns it on at the boot and keeps it on—, it is
// a sign that the receiver is **working for someone**:
//
//   · **les frases que arriben**: mentre el cable sent NMEA el receptor està fent la seva feina, i això és el que l'amo vol veure a la
//     franja, tant si el que les llegeix és una pàgina com si és el registre de la targeta;
//   · **una pàgina que ha demanat la posició o el cel fa menys de cinc segons**: el servei s'està fent servir encara que el cel estigui
//     quiet, que és el que ha de veure una persona que acaba d'obrir la pàgina (docs/30, docs/50).
//
// **I la clau del panell mana sobre tot això** (1.0.16): amb el tallafoc tancat la marca és fosca encara que el mòdul tingui corrent pel
// rellotge del cel i les frases segueixin arribant —el rellotge és del sistema i no és el servei que la clau obre, i una icona encesa amb
// la clau apagada seria la mateixa mentida que l'amo va veure amb la runa del Bluetooth (docs/30, docs/50).
bool in_use() {
  if (!g_on || !cfg::gps_on()) return false;
  if (g_asked_ms >= 0 && (mono_ms() - g_asked_ms) <= kUseWindowMs) return true;
  return g_heard_ms >= 0 && (mono_ms() - g_heard_ms) <= kHeardWindowMs;
}

bool turn_on() {
  if (g_gps == nullptr) return false;
  g_wanted = true;
  if (!g_begun) {
    meter::Scope scope(meter::kGpsOn);
    g_begun = g_gps->on();
    if (!g_begun) {
      hal::logf(pal::kLogWarn, "GPS", "the receiver does not answer: %s", g_gps->last_error());
      return false;
    }
  }
  if (!g_on) {
    g_on = true;
    g_heard_ms = mono_ms();
    g_heard_sentences = 0;
    g_retry_ms = kRetryFirstMs;
    g_next_try_ms = 0;
    const hal::GpsCaps caps = g_gps->caps();
    hal::logf(pal::kLogInfo, "GPS", "the receiver is on: %s at %u bauds", caps.chip, static_cast<unsigned>(caps.baud));
  }
  return true;
}

// **Una persona l'ha apagat** (0.192.90): `turn_off` és la porta de Lua i del commutador, o sigui que el vigilant no el torna a
// encendre; el tancament que fa el vigilant és `the_wire_gone`, que deixa `wanted` com estava (docs/30, docs/50).
bool turn_off() {
  if (g_gps == nullptr) return false;
  g_wanted = false;
  return the_wire_gone();
}

// **Tancar el cable i tornar-lo a provar després**: el que fa el vigilant quan el mòdul calla, sense dir que la persona l'hagi apagat
// (docs/50).
bool the_wire_gone() {
  if (g_gps == nullptr) return false;
  const bool was = g_on;
  g_on = false;
  g_begun = false;
  (void)g_gps->off();
  if (was) hal::logf(pal::kLogInfo, "GPS", "the receiver is off: it draws nothing from the rail");
  return was;
}

// **El registre de la posició** (1.0.9): la línia que va a la targeta s'escriu abaix, i el torn també la fa quan el receptor és encès
// i no hi ha cap app preguntant (1.0.12, docs/30, docs/50).
void note_the_position(const hal::GpsFix& fix);

// **El torn**: llegir el que hi hagi i creure l'hora si la persona ho ha demanat. **No espera res del cel** —si no hi ha cap frase
// nova, el que es queda és el que ja se sabia— i no diu res al registre a cada volta, perquè un receptor que parla cada segon
// ompliria el registre de dues mil línies per hora (docs/30, docs/50).
void poll() {
  if (g_gps == nullptr) return;
  watch_the_wire();
  if (!g_on) return;
  meter::Scope scope(meter::kGpsPoll);
  hal::GpsFix fresh = g_fix;
  if (g_gps->poll(fresh)) {
    // **Les frases i els errors els compta el driver** (0.192.63): qui llegeix el cable és qui sap què ha arribat i què s'ha
    // perdut, i el nucli només hi afegeix el que sap ell —quant fa de l'última posició (docs/30, docs/50).
    g_fix = fresh;
    // **Una frase que ha arribat és el cable lligat**: el comptador el porten les frases i no les preguntes, o sigui que si creix és que
    // el mòdul parla (0.192.90, docs/50).
    if (fresh.sentences != g_heard_sentences) {
      g_heard_sentences = fresh.sentences;
      g_heard_ms = mono_ms();
    }
    if (cfg::gps_sync()) believe_the_sky(g_fix);
  }
  if (g_fix.valid) {
    g_fix.ms_since_a_fix = 0;
    g_last_fix_ms = mono_ms();
  } else if (g_last_fix_ms >= 0) {
    g_fix.ms_since_a_fix = static_cast<uint32_t>(mono_ms() - g_last_fix_ms);
  }
  // **I la targeta s'escriu aquí, amb el mòdul encès i ningú preguntant** (1.0.12, l'amo: *«Fer que el GPS pugui seguir funcionant en
  // segon pla (el sistema rebent linies nemea i guardant-lo a l'SD)»*): el registre era la porta d'una app i ara és el del sistema, o
  // sigui que una placa que va amb el mapa obert apunta el camí igual; el duplicat el treu la pròpia funció (docs/30, docs/50, docs/70).
  note_the_position(g_fix);
}

// **El registre de la posició, que és del sistema i no d'una app** (1.0.9, l'amo: *«Les coordenades obtingudes pel GPS s'han de
// guardar al SD amb l'hora. Això ho ha de fer el sistema no una app. Es passiu, no fa crides al GPS, quan qualsevol app demana el
// GPS el sistema aprofita per obtenir la posició i guardar-la junt amb l'hora en un log de text a l'SD, abans d'enviar-ho a l'app
// lua»*): the line is written here —in the one door every app asks through— and **before the answer leaves**, o sigui que el que
// una app llegeix i el que la targeta té no poden discrepar. **Una línia per posició i no una per pregunta**: the same place asked
// twice is the same place, and a log that grows with the clock instead of with the journey is a log nobody can read (docs/30,
// docs/50, docs/70).
const char kThePositionLog[] = "/sd/logs/gps.log";
// **Una posició que no s'ha mogut no és una posició nova** (1.0.17, l'amo: *«el log del gps no pot tenir entrades repetides, si no
// s'ha mogut la posició no es fa registre, només es grava quan la coordenada canvia»*). La igualtat exacta no n'hi havia prou: el
// receptor té soroll propi —centímetres a l'aire lliure, metres en un carrer, i la placa quieta igual— i cada arrodoniment dona un
// `*_e7` diferent, o sigui que una tarda quieta deixava set-centes línies del mateix lloc (mesurat a l'emulador: 739 línies per 207
// posicions). El que es compara és **la distància i no la igualtat**: mil·lèsimes de mil·lèsima de grau, que són uns onze metres de
// nord a sud i uns vuit d'est a oest per aquí, és el terra de soroll que no mereix una línia (docs/30, docs/50, docs/70).
const int32_t kMovedE7 = 1000;
// L'última que s'ha desat, en la memòria i no al disc: el fitxer només es llegeix quan la placa arrenca, i el que es compara és
// el que s'ha escrit en aquesta encesa (docs/75).
bool g_position_saved = false;
int32_t g_position_lat_e7 = 0;
int32_t g_position_lon_e7 = 0;

// **L'última línia del registre, llegida una vegada a l'arrencada** (1.0.9): after a restart the first fix of a place is the same place
// the card already ends with, i una línia que ja hi era no s'hi torna a posar. Es llegeixen els últims noranta-sis bytes i no el fitxer:
// un registre de mesos no s'ha de llegir sencer per una línia (docs/70, docs/75).
void read_the_last_position(hal::IStorage* storage, const char* rel) {
  hal::Stat info;
  if (!storage->stat(rel, info) || info.size == 0) return;
  const uint32_t want = 96;
  const uint32_t from = (info.size > want) ? (info.size - want) : 0;
  hal::FileSlot slot;
  if (!storage->open(rel, hal::OpenMode::kRead, slot)) return;
  char buf[96];
  int32_t got = 0;
  if (storage->seek(slot, from)) got = storage->read(slot, buf, sizeof(buf));
  (void)storage->close(slot);
  if (got <= 0) return;
  size_t end = static_cast<size_t>(got);
  while (end > 0 && (buf[end - 1] == '\n' || buf[end - 1] == '\r')) --end;
  size_t start = end;
  while (start > 0 && buf[start - 1] != '\n') --start;
  char text[96];
  const size_t n = end - start;
  if (n == 0 || n >= sizeof(text)) return;
  memcpy(text, buf + start, n);
  text[n] = '\0';
  // La línia es `<hora> <latitud> <longitud> <satellits>`: el que es compara son els dos numeros del mig.
  char* first = strchr(text, ' ');
  if (first == nullptr) return;
  char* after_lat = nullptr;
  char* after_lon = nullptr;
  const double lat = strtod(first + 1, &after_lat);
  if (after_lat == nullptr || after_lat == first + 1) return;
  const double lon = strtod(after_lat, &after_lon);
  if (after_lon == nullptr || after_lon == after_lat) return;
  g_position_lat_e7 = static_cast<int32_t>(llround(lat * 10000000.0));
  g_position_lon_e7 = static_cast<int32_t>(llround(lon * 10000000.0));
  g_position_saved = true;
}

void note_the_position(const hal::GpsFix& fix) {
  if (!fix.valid) return;
  if (g_position_saved && abs(fix.lat_e7 - g_position_lat_e7) < kMovedE7 &&
      abs(fix.lon_e7 - g_position_lon_e7) < kMovedE7)
    return;
  hal::IStorage* storage = nullptr;
  char dir[96];
  if (!vfs::resolve("/sd/logs", storage, dir, sizeof(dir)) || storage == nullptr) return;
  (void)storage->mkdir(dir);
  char rel[96];
  if (!vfs::resolve(kThePositionLog, storage, rel, sizeof(rel)) || storage == nullptr) return;
  hal::FileSlot slot;
  if (!storage->open(rel, hal::OpenMode::kAppend, slot)) return;
  // **L'hora és la de la placa**, que és la que el cel ha posat si la persona ho va demanar: una línia amb l'època en segons la
  // converteix `time.date` d'una app, i una placa sense hora diu un guió abans que un zero que sembla el 1970 (docs/30, docs/60).
  int64_t epoch_s = 0;
  if (hal::IClock* clock = hal::platform().clock()) epoch_s = clock->epoch_ms() / 1000;
  char when[24];
  if (epoch_s > 0) {
    snprintf(when, sizeof(when), "%lld", static_cast<long long>(epoch_s));
  } else {
    snprintf(when, sizeof(when), "-");
  }
  // **Els graus amb set decimals**, que és la precisió amb què el receptor els dona: `41.3874000 2.1700500`. **El signe va
  // amb els graus i el valor absolut es fa una vegada**: `int32_t` és un `long` en aquest xip, o sigui que el format es diu amb
  // el que és i no amb el que sembla (docs/50, docs/80).
  const int32_t lat = (fix.lat_e7 < 0) ? -fix.lat_e7 : fix.lat_e7;
  const int32_t lon = (fix.lon_e7 < 0) ? -fix.lon_e7 : fix.lon_e7;
  char line[96];
  const int made = snprintf(line, sizeof(line), "%s %s%ld.%07ld %s%ld.%07ld %u\n", when, (fix.lat_e7 < 0) ? "-" : "",
                            static_cast<long>(lat / 10000000), static_cast<long>(lat % 10000000),
                            (fix.lon_e7 < 0) ? "-" : "", static_cast<long>(lon / 10000000),
                            static_cast<long>(lon % 10000000), static_cast<unsigned>(fix.satellites_used));
  if (made > 0 && static_cast<size_t>(made) < sizeof(line)) {
    if (storage->write(slot, line, static_cast<uint32_t>(made)) > 0) {
      g_position_saved = true;
      g_position_lat_e7 = fix.lat_e7;
      g_position_lon_e7 = fix.lon_e7;
    }
  }
  (void)storage->close(slot);
}

bool fix(hal::GpsFix& out) {
  // **El tallafoc del panell** (1.0.16, l'amo: *«Aquests botons son tallafocs, si aquests no estàn ON, cap app pot usar els serveis»*):
  // with the receiver's key off, no page reads the sky —not even when the module is powered for the clock of the sky—, i la resposta és
  // «no hi ha res» i no una posició d'abans (docs/30, docs/50).
  if (!cfg::gps_on()) {
    out = hal::GpsFix{};
    return false;
  }
  // **Abans de la resposta i no després** (1.0.9): the card has the position the moment the app does, i una app que llegeix el
  // registre tot seguit el troba al dia (docs/30, docs/50). **I queda dit que algú mira el cel** (1.0.15): aquesta és la porta que
  // tota app fa servir, o sigui que és el moment de dir-ho (docs/30, docs/50).
  g_asked_ms = mono_ms();
  note_the_position(g_fix);
  out = g_fix;
  return g_fix.valid;
}

const hal::GpsSatellite* satellites(uint8_t& count) {
  count = 0;
  // **El tallafoc, igual que a `fix`** (1.0.16): el mapa del cel és una lectura del receptor i no una cosa que una pàgina pugui fer amb la
  // clau apagada (docs/30, docs/50).
  if (!cfg::gps_on()) return nullptr;
  // **El mapa del cel també és mirar-lo** (1.0.15): la pàgina del GPS demana els satèl·lits encara que la posició no canviï, o sigui que
  // aquesta porta compta igual que la de `fix` (docs/30, docs/50).
  g_asked_ms = mono_ms();
  if (g_gps == nullptr) return nullptr;
  return g_gps->satellites(count);
}

bool caps(hal::GpsCaps& out) {
  if (g_gps == nullptr) return false;
  out = g_gps->caps();
  // **El que una pàgina ha de saber és si el servei és obert a ella** (1.0.16): amb la clau del panell apagada, `powered` és fals encara que
  // el mòdul tingui corrent pel rellotge del cel, perquè el que la pàgina llegeix és el tallafoc i no el rail (docs/30, docs/50).
  out.powered = g_on && cfg::gps_on();
  return true;
}

const char* last_error() { return (g_gps != nullptr) ? g_gps->last_error() : "this board does not look at the sky"; }

// **Quan fa, i no quan**: el número que una pàgina ensenya és una edat —«fa vint segons»— i el que el sistema té a mà és una marca del
// rellotge de funcionament, o sigui que la resta es fa aquí i la pàgina no ha de saber quan va arrencar la placa (docs/30, docs/60).
int64_t last_sync_ms() { return (g_sync_ms < 0) ? -1 : (mono_ms() - g_sync_ms); }

int64_t last_shift_ms() { return g_shift_ms; }

// **Les dues portes de Lua que el tallafoc obre i tanca** (1.0.16): són `cfg::set_gps_on`, o sigui el mateix commutador desat que el
// botó de l'app, la clau del panell i `cfg gps on|off` —una sola porta per encendre el servei—, i contesten el que queda (docs/30, docs/50).
bool open_the_service() { return cfg::set_gps_on(true); }
bool close_the_service() { return cfg::set_gps_on(false); }

bool boot(hal::IPlatform& platform) {
  g_gps = platform.gps();
  // **El que Lua pot veure**: les portes i res més, i la taula absent quan la placa no té receptor —una crida que no hi és no és
  // una crida que menteix (docs/30).
  luabind::GpsOps ops = {};
  if (g_gps != nullptr) {
    ops.available = &available;
    // **`gps.on` i `gps.off` són el tallafoc i no el rail** (1.0.16): una pàgina no pot encendre el receptor per sota de la clau del
    // panell —això era el forat pel qual l'app del GPS s'encenia el mòdul tota sola—, o sigui que aquestes dues portes són `cfg::set_gps_on`
    // com el botó i com la comanda, i el que contesten és el que queda (docs/30, docs/50).
    ops.on = &open_the_service;
    ops.off = &close_the_service;
    ops.powered = &powered;
    ops.fix = &fix;
    ops.satellites = &satellites;
    ops.caps = &caps;
    ops.last_sync = &last_sync_ms;
    ops.last_shift = &last_shift_ms;
    ops.last_error = &last_error;
  }
  luabind::set_gps_ops(ops);
  if (g_gps == nullptr) return false;
  // **I el que la targeta ja te es llegeix ara i no a cada pregunta** (1.0.9, l'amo: *«No guardis informacio duplicada. Si la posicio
  // anterior es la mateix que ara, no la guardis»*): the last line of the log is the place the board left, o sigui que la primera
  // posicio d'aquesta encesa no la torna a escriure si es la mateixa (docs/50, docs/70).
  {
    hal::IStorage* storage = nullptr;
    char rel[96];
    if (vfs::resolve(kThePositionLog, storage, rel, sizeof(rel)) && storage != nullptr) {
      read_the_last_position(storage, rel);
    }
  }
  // **I si la persona va dir que el rellotge es creu el cel, el mòdul s'encén a l'arrencada** (0.192.63): una placa que ha de
  // preguntar l'hora no ha d'esperar que algú obri una pàgina (docs/30, docs/60). **I el mateix si el commutador del receptor és
  // encès** (1.0.12): el cel funciona en segon pla des del primer torn i no des que una app obre la pàgina (docs/30, docs/50).
  if (cfg::gps_sync() || cfg::gps_on()) (void)turn_on();
  return true;
}

}  // namespace gps
}  // namespace kernel
