// **L'A2DP source d'aquest xip, amb Bluedroid** (0.200.75, l'amo: *«en aquest usarem bluedroid enlloc de nimble, usarem A2DP per
// enviar tons a un altaveu bluetooth»*).
//
// NimBLE no té Classic i, per tant, no té A2DP: el perfil viu damunt del **Classic Bluetooth**, i el host que el porta en aquesta
// IDF és Bluedroid (`esp_a2d_source_*`). O sigui que aquesta banda canvia de pila sencera, i per això és un entorn propi de
// l'ATOM Lite i no una opció del de sempre: el NimBLE del teclat i el Bluedroid de l'A2DP no caben al mateix build —i el
// controlador ni tan sols s'inicialitza igual— (docs/50, docs/80).
//
// **Què és la font i què és el receptor**: aquesta placa és el **source** (fa el so) i l'altaveu o els cascos són el **sink** (el
// reben). El driver no porta el costat sink i no ho amaga: `bt` diu `mode: source` i un `bt sink` és una negativa amb el motiu
// (docs/30, docs/50).
//
// **El to el genera aquest fitxer i no Lua**, i no és un caprici: la pila crida el callback d'ompliment des de la **seva** tasca,
// quan vol més mostres, i entrar a l'intèrpret des d'allà seria demanar-li al torn una cosa que la tasca de la ràdio no pot esperar.
// El que fa una app és dir «440 Hz durant dos segons» i marxar; el que sent l'altaveu és el que aquest fitxer compon (docs/30).
#include "sdkconfig.h"

#include "esp32/a2dp.h"

#if defined(CONFIG_BT_ENABLED) && CONFIG_BT_ENABLED && defined(CONFIG_BT_BLUEDROID_ENABLED) && \
    CONFIG_BT_BLUEDROID_ENABLED && defined(CONFIG_BT_A2DP_ENABLE) && CONFIG_BT_A2DP_ENABLE

#include <cstdarg>
#include <cstdio>
#include <cstring>

#include "esp_bt.h"
#include "esp_bt_main.h"
#include "esp_bt_device.h"
#include "esp_gap_bt_api.h"
#include "esp_a2dp_api.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"

#include "esp32/board_name.h"
#include "hal/log.h"
#include "pal/pal.h"

namespace hal {
namespace {

// **Quantes vegades per segon sona una mostra, i de quants bits és**: A2DP source en aquesta pila envia **16 bits, dos canals, a
// 44 100 Hz**, i el buffer que demana és el que es compon (docs/50).
constexpr uint32_t kRate = 44100;
constexpr uint32_t kChannels = 2;
constexpr uint32_t kBytesPerSample = 2;
// **El sostre de la llista d'aparells**, que és el que cap en una pantalla de text i el que una persona pot numerar.
constexpr uint8_t kPeersMost = 8;

A2dpState g_state = A2dpState::kOff;
bool g_started = false;
// **Dues tasques i cap pany, i això és una decisió**: el que hi ha aquí s'escriu des de la tasca de la pila (els callbacks) i es
// llegeix des del torn del nucli, i tot el que les dues toquen és un número d'una paraula (`g_state`, els comptadors del to) o
// una fila que només canvia mentre l'exploració és en marxa —i una persona llegeix la llista quan ja s'ha aturat—. Un pany aquí
// seria un pany que la tasca del so hauria d'agafar per cada mostra, o sigui un bloqueig al camí dels altaveus per protegir un nom
// (docs/30, docs/50).
A2dpPeer g_peers[kPeersMost] = {};
uint8_t g_peer_count = 0;
esp_bd_addr_t g_peer_bda = {};
char g_peer_name[32] = {};
// **El nom d'aquesta placa a l'aire**: el que el `bt` del prompt ensenya i el que veurà l'altaveu (docs/30).
char g_own_name[32] = {};
// **Cent vint-i-vuit i no noranta-sis**: el motiu es compon en una línia de 128 B i copiar-lo a un bloc més petit és un avís de
// truncament que el compilador té raó a donar (docs/50).
char g_what[128] = {};
// **Si el que va faltar va ser memòria** (0.200.75): `ESP_ERR_NO_MEM` del controlador o de Bluedroid és una placa que ha d'arrencar de nou
// amb el heap buit, i qualsevol altre codi és una pila amb una averia. El nucli pregunta això després d'un `start` que ha dit que no.
bool g_short_of_memory = false;

// **El to**: a square wave is a counter and a comparison, o sigui que no cal cap taula ni coma flotant per fer sonar un número exacte.
// `g_tone_step` és el que s'avança per mostra (freqüència / ritme) en aritmètica de coma fixa de 32 bits, i el que queda de to
// es compta en mostres: quan arriba a zero el to s'atura sol i el buffer es queda en silenci (docs/50).
bool g_tone_playing = false;
// **Si algú vol el corrent obert** (0.200.75, après a la placa): obrir-lo vol dir que la pila arrenqui el codificador SBC i els seus
// buffers, i el primer registre de debò va dir el que això costa —`btc_media_aa_prep_sbc_2_send no buffer TxCnt 2` i l'app que no
// podia ni arrencar amb `lua: not enough memory`—. O sigui que el corrent s'obre quan hi ha un to i es tanca quan s'ha acabat: un
// altaveu en silenci no ha de costar la memòria d'un que sona (docs/50, docs/75).
bool g_stream_wanted = false;
// **Si ja s'ha demanat de tancar el corrent**: the command is asynchronous, so the state is still `sending` while the stack works on it
// and asking again every turn is a queue full of `STOP` (docs/50, docs/95).
bool g_stop_asked = false;
// **Quants bytes de PCM ha xuclat l'encodificador** (0.200.75): the one number that tells «the headphones are silent» from «nothing was
// ever sent». A tone that plays and a stream that carries zero bytes look the same from outside —no sound— and they want opposite
// fixes, so the callback counts and the closing line says it (docs/50, docs/75, docs/95).
uint32_t g_fed_bytes = 0;
uint32_t g_fed_calls = 0;
// **El volum amb què sona tot** (0.200.80): the amplitude of a square wave in a percentage of the loudest this board sends, and the
// hundred stops a hair under the end of the scale —32 000 of 32 767— perquè un to a tot el recorregut retalla al conversor i sona a
// distorsió. El de sèrie és el vint-i-cinc per cent que hi havia escrit a mà (8 000) (docs/50, docs/75).
constexpr uint8_t kVolumeMost = 100;
constexpr int16_t kLevelAtMost = 32000;
uint8_t g_volume = 25;
uint32_t g_tone_step = 0;
uint32_t g_tone_phase = 0;
uint32_t g_tone_left = 0;
int16_t g_level = 0;

// **Una melodia, i el seu caminador** (0.200.77, l'amo: *«fes una app que toqui Para elisa amb tons»*): the list is copied once —no
// pointer to somebody else's memory survives a call— and the data callback walks it **frame by frame**, o sigui que el prompt no
// s'espera vuit segons i el que sona el decideix la tasca del so, com el to d'una sola nota (docs/50, docs/75).
constexpr uint8_t kTuneMost = 96;
hal::A2dpStep g_tune[kTuneMost] = {};
uint8_t g_tune_count = 0;
uint8_t g_tune_index = 0;
// **On som dins del pas**: `g_step_done` compta les mostres del pas i `g_step_tone` les que sonen; la resta és el forat entre dues
// notes, que és el que fa que una melodia s'entengui (docs/50).
uint32_t g_step_done = 0;
uint32_t g_step_all = 0;
uint32_t g_step_tone = 0;
bool g_tune_playing = false;

// **El motiu, dit al registre i guardat per a qui el demani**: una ràdio que no arrenca i diu «no» sense dir per què és el que aquesta
// casa va deixar de fer fa temps (docs/30, docs/50).
void say(const char* format, ...) __attribute__((format(printf, 1, 2)));
void say(const char* format, ...) {
  char line[128];
  va_list args;
  va_start(args, format);
  vsnprintf(line, sizeof(line), format, args);
  va_end(args);
  snprintf(g_what, sizeof(g_what), "%s", line);
  hal::logf(pal::kLogWarn, "A2DP", "%s", line);
}

A2dpState state() { return g_state; }
void set_state(A2dpState next) { g_state = next; }

// **El nivell d'una mostra per a aquest volum**, en la meitat del recorregut d'un `int16_t`: a 100 % són 32 000 i a 0 el silenci, o
// sigui que el que una persona tria és el que arriba a l'altaveu sense retallar (docs/50, docs/75).
int16_t the_level_of(uint8_t percent) {
  if (percent > kVolumeMost) percent = kVolumeMost;
  return static_cast<int16_t>((static_cast<int32_t>(kLevelAtMost) * percent) / kVolumeMost);
}

// **El que la pila demana quan vol més so**: `len` bytes de PCM de 16 bits amb signe, dos canals entrellaçats. El to s'hi posa i
// el que queda es queda en silenci —un altaveu que rep soroll entre dos tons és pitjor que un que rep zero— (docs/50).
int32_t the_buffer_is_wanted(uint8_t* buf, int32_t len) {
  if (buf == nullptr || len <= 0) return 0;
  const uint32_t frames = static_cast<uint32_t>(len) / (kChannels * kBytesPerSample);
  int16_t* out = reinterpret_cast<int16_t*>(buf);
  for (uint32_t i = 0; i < frames; ++i) {
    int16_t sample = 0;
    // **La melodia primer, que mana sobre el to solt**: si una persona escriu `bt tone` amb una melodia a mig fer, el to solt és el
    // que ha de sonar (docs/30, docs/50).
    if (g_tune_playing) {
      if (g_tune_index >= g_tune_count) {
        g_tune_playing = false;
        g_stream_wanted = false;
      } else {
        if (g_step_done >= g_step_all) {
          // **El pas següent, carregat aquí i no al tornar d'una crida**: el callback pot rebre qualsevol nombre de mostres i el
          // canvi de nota no ha de dependre d'on cau el tros (docs/50).
          const hal::A2dpStep& step = g_tune[g_tune_index++];
          g_step_all = (static_cast<uint32_t>(step.ms) * kRate) / 1000;
          if (g_step_all == 0) g_step_all = 1;
          // **El noranta per cent sona i el deu per cent calla**: una nota que omple tot el seu temps i la següent que hi entra a
          // sobre sonen com una de sola (docs/50).
          g_step_tone = (g_step_all * 9) / 10;
          g_step_done = 0;
          g_tone_step = (step.hz == 0) ? 0 : static_cast<uint32_t>((static_cast<uint64_t>(step.hz) << 32) / kRate);
          g_tone_phase = 0;
        }
        if (g_step_tone > 0 && g_step_done < g_step_tone) {
          sample = (g_tone_phase < 0x80000000u) ? g_level : static_cast<int16_t>(-g_level);
          g_tone_phase += g_tone_step;
        }
        ++g_step_done;
      }
    }
    if (!g_tune_playing && g_tone_playing && g_tone_left > 0) {
      // **La quadrada**: el signe de la fase. `g_level` és l'amplitud, i la meitat del recorregut és el que fa que un to no
      // retalli quan el conversor el llegeix (docs/50).
      sample = (g_tone_phase < 0x80000000u) ? g_level : static_cast<int16_t>(-g_level);
      g_tone_phase += g_tone_step;
      --g_tone_left;
      if (g_tone_left == 0) {
        g_tone_playing = false;
        // **I el corrent es pot tancar**: el torn del nucli és qui ho fa, perquè això corre dins la tasca de la pila (docs/50).
        g_stream_wanted = false;
      }
    }
    out[2 * i] = sample;
    out[2 * i + 1] = sample;
  }
  g_fed_bytes += frames * kChannels * kBytesPerSample;
  ++g_fed_calls;
  return static_cast<int32_t>(frames * kChannels * kBytesPerSample);
}

// **Una adreça escrita a mà**, `aa:bb:cc:dd:ee:ff`, amb els dos punts o sense: el que un guió repeteix sense comptar files d'una
// llista que canvia (docs/30).
bool address_from_text(const char* text, uint8_t out[6]) {
  if (text == nullptr) return false;
  int digits = 0;
  uint8_t value = 0;
  for (const char* c = text; *c != '\0' && digits < 12; ++c) {
    if (*c == ':' || *c == '-' || *c == '.') continue;
    int nibble = -1;
    if (*c >= '0' && *c <= '9') {
      nibble = *c - '0';
    } else if (*c >= 'a' && *c <= 'f') {
      nibble = *c - 'a' + 10;
    } else if (*c >= 'A' && *c <= 'F') {
      nibble = *c - 'A' + 10;
    }
    if (nibble < 0) return false;
    value = static_cast<uint8_t>((value << 4) | static_cast<uint8_t>(nibble));
    if ((digits & 1) != 0) out[digits / 2] = value;
    ++digits;
  }
  return digits == 12;
}

// **El nom d'un aparell, de l'EIR o de la propietat del nom**: el Classic no sempre el porta al mateix lloc, i una llista de
// sis adreces i cap nom no diu a una persona quin triar (docs/30).
void copy_the_name(char* to, size_t cap, const uint8_t* from, size_t len) {
  if (to == nullptr || cap == 0) return;
  to[0] = '\0';
  if (from == nullptr || len == 0) return;
  size_t at = 0;
  while (at < len && at + 1 < cap && from[at] != '\0') {
    to[at] = static_cast<char>(from[at]);
    ++at;
  }
  to[at] = '\0';
}

// **El nom, quan ve dins l'EIR**: l'EIR no és una cadena sinó una llista d'articles `[llarg][tipus][dades]`, i el nom és
// l'article de tipus 0x09 (sencer) o 0x08 (curt). Copiar el bloc sencer donaria un nom que comença per un byte de llargada —i això
// és el que es veuria a la llista—; o sigui que es camina l'article a article, com diu el «Supplement to the Bluetooth Core
// Specification» (docs/50).
const char* the_name_in_the_eir(const uint8_t* eir, size_t len, char* out, size_t cap) {
  if (eir == nullptr) return nullptr;
  size_t at = 0;
  while (at + 1 < len) {
    const size_t item = eir[at];
    if (item == 0) break;  // the end of the list, because the buffer is 240 bytes and zero padded
    if (at + 1 + (item - 1) > len) break;
    const uint8_t type = eir[at + 1];
    if ((type == ESP_BT_EIR_TYPE_CMPL_LOCAL_NAME || type == ESP_BT_EIR_TYPE_SHORT_LOCAL_NAME) && item >= 2) {
      copy_the_name(out, cap, &eir[at + 2], item - 1);
      if (out[0] != '\0') return out;
    }
    at += item + 1;
  }
  return nullptr;
}

void the_peer_is_remembered(const esp_bd_addr_t bda, const char* name, int rssi) {
  for (uint8_t i = 0; i < g_peer_count; ++i) {
    if (memcmp(g_peers[i].address, bda, 6) != 0) continue;
    if (name != nullptr && name[0] != '\0') snprintf(g_peers[i].name, sizeof(g_peers[i].name), "%s", name);
    if (rssi != 0) g_peers[i].rssi = static_cast<int8_t>(rssi);
    return;
  }
  if (g_peer_count >= kPeersMost) return;
  A2dpPeer& row = g_peers[g_peer_count++];
  memcpy(row.address, bda, 6);
  if (name != nullptr) snprintf(row.name, sizeof(row.name), "%s", name);
  row.rssi = static_cast<int8_t>(rssi);
}

void the_gap_says(esp_bt_gap_cb_event_t event, esp_bt_gap_cb_param_t* param) {
  switch (event) {
    case ESP_BT_GAP_DISC_RES_EVT: {
      const char* name = nullptr;
      int rssi = 0;
      // **El nom sempre arriba dins l'EIR i no com a propietat**: en aquesta pila el resultat d'una exploració porta tres
      // propietats —la classe, el senyal i l'EIR— i la del nom (`ESP_BT_GAP_DEV_PROP_BDNAME`) no la posa mai
      // (`btc_gap_bt.c`, `BTA_DM_INQ_RES_EVT`, comprovat a la font del fabricant). O sigui que mirar-la seria una branca que no
      // s'executa mai (docs/50).
      for (int i = 0; i < param->disc_res.num_prop; ++i) {
        const esp_bt_gap_dev_prop_t& prop = param->disc_res.prop[i];
        if (prop.type == ESP_BT_GAP_DEV_PROP_RSSI && prop.val != nullptr) {
          rssi = *static_cast<const int8_t*>(prop.val);
        } else if (prop.type == ESP_BT_GAP_DEV_PROP_EIR && prop.val != nullptr && name == nullptr) {
          static char eir_name[248];
          name = the_name_in_the_eir(static_cast<const uint8_t*>(prop.val), prop.len, eir_name, sizeof(eir_name));
        }
      }
      the_peer_is_remembered(param->disc_res.bda, name, rssi);
      break;
    }
    case ESP_BT_GAP_DISC_STATE_CHANGED_EVT:
      if (param->disc_st_chg.state == ESP_BT_GAP_DISCOVERY_STOPPED) {
        if (state() == A2dpState::kSearching) set_state(A2dpState::kIdle);
        hal::logf(pal::kLogInfo, "A2DP", "the inquiry is over: %u device(s)", static_cast<unsigned>(g_peer_count));
      }
      break;
    default:
      break;
  }
}

void the_a2d_says(esp_a2d_cb_event_t event, esp_a2d_cb_param_t* param) {
  switch (event) {
    case ESP_A2D_PROF_STATE_EVT:
      if (param->a2d_prof_stat.init_state == ESP_A2D_INIT_SUCCESS) {
        // **El callback de les dades es registra quan el perfil diu que és a punt**: la documentació el vol després d'aquest
        // esdeveniment, i registrar-lo abans és una font d'errors silenciosos (docs/50).
        esp_a2d_source_register_data_callback(&the_buffer_is_wanted);
        hal::logf(pal::kLogInfo, "A2DP", "the source is up");
      } else {
        say("the source went down");
      }
      break;
    case ESP_A2D_CONNECTION_STATE_EVT:
      switch (param->conn_stat.state) {
        case ESP_A2D_CONNECTION_STATE_CONNECTING:
          set_state(A2dpState::kConnecting);
          break;
        case ESP_A2D_CONNECTION_STATE_CONNECTED:
          memcpy(g_peer_bda, param->conn_stat.remote_bda, 6);
          set_state(A2dpState::kReady);
          hal::logf(pal::kLogInfo, "A2DP", "a sink is with us: %s", g_peer_name);
          // **I el corrent no s'obre aquí** (0.200.75): un enllaç que no ha de sonar no paga el codificador ni els seus buffers; el
          // que obre l'aixeta és el primer `tone`, i `poll_the_stream` la torna a tancar quan el to s'ha acabat (docs/50, docs/75).
          break;
        case ESP_A2D_CONNECTION_STATE_DISCONNECTING:
          break;
        case ESP_A2D_CONNECTION_STATE_DISCONNECTED:
          g_tone_playing = false;
          set_state(A2dpState::kIdle);
          g_peer_name[0] = '\0';
          hal::logf(pal::kLogInfo, "A2DP", "the sink is gone (reason %d)", static_cast<int>(param->conn_stat.disc_rsn));
          break;
        default:
          break;
      }
      break;
    case ESP_A2D_AUDIO_STATE_EVT:
      if (param->audio_stat.state == ESP_A2D_AUDIO_STATE_STARTED) {
        set_state(A2dpState::kSending);
      } else if (param->audio_stat.state == ESP_A2D_AUDIO_STATE_STOPPED) {
        if (state() == A2dpState::kSending) set_state(A2dpState::kReady);
      }
      break;
    case ESP_A2D_MEDIA_CTRL_ACK_EVT:
      if (param->media_ctrl_stat.cmd == ESP_A2D_MEDIA_CTRL_CHECK_SRC_RDY) {
        if (param->media_ctrl_stat.status == ESP_A2D_MEDIA_CTRL_ACK_SUCCESS) {
          // **Un to que s'ha acabat abans que la pila contestés no obre cap corrent**: sadollar un SBC per a ningú és exactament la
          // memòria que aquesta porta estalvia (docs/50, docs/75).
          if (!g_stream_wanted) {
            set_state(A2dpState::kReady);
            return;
          }
          // **I el que costa obrir-lo, dit**: el codificador SBC i els seus búfers de TX surten del heap, i a la placa aquest número és
          // el que decideix si l'app que demana el to encara pot viure (docs/50, docs/75).
          const pal::HeapInfo before = pal::system().heap();
          g_stop_asked = false;
          esp_a2d_media_ctrl(ESP_A2D_MEDIA_CTRL_START);
          hal::logf(pal::kLogInfo, "A2DP", "the stream opens: %u B free, %u in one piece",
                    static_cast<unsigned>(before.free_bytes), static_cast<unsigned>(before.largest_free_bytes));
        } else {
          set_state(A2dpState::kReady);
          say("the sink is not ready for a stream");
        }
      }
      break;
    default:
      break;
  }
}

}  // namespace

class Esp32A2dp : public IA2dp {
 public:
  bool available() const override { return true; }

  bool start(const char* name) override {
    if (g_started) return true;
    snprintf(g_what, sizeof(g_what), "%s", "");
    g_short_of_memory = false;

    // **Quanta memòria hi ha abans de demanar-ne** (0.200.75): the stack of the maker with the Classic half is the biggest thing this
    // board ever asks for, i una placa que diu «no» sense dir contra què no deixa cap manera de saber si el que falta és memòria o un
    // tros seguit. Les dues xifres són les mateixes que diu una descàrrega que no hi cap (docs/50, docs/75).
    const pal::HeapInfo before = pal::system().heap();
    hal::logf(pal::kLogInfo, "A2DP", "the source asks for the stack: %u B free, %u in one piece",
              static_cast<unsigned>(before.free_bytes), static_cast<unsigned>(before.largest_free_bytes));
    esp_bt_controller_config_t cfg = BT_CONTROLLER_INIT_CONFIG_DEFAULT();
    esp_err_t err = esp_bt_controller_init(&cfg);
    if (err != ESP_OK) {
      g_short_of_memory = (err == ESP_ERR_NO_MEM);
      say("the controller did not come up (%s)", esp_err_to_name(err));
      return false;
    }
    // **El mode del controlador és el de la configuració i no un altre**: el `sdkconfig` d'aquesta banda el deixa en **doble
    // (BTDM)** —l'A2DP és Classic, però el host porta la meitat BLE perquè el `wifi_provisioning` de la IDF la necessita—, i
    // demanar-li un mode que la configuració no té és un `ESP_ERR_INVALID_ARG` que deixa la pila a mig pujar (docs/50, docs/80).
    err = esp_bt_controller_enable(ESP_BT_MODE_BTDM);
    if (err != ESP_OK) {
      g_short_of_memory = (err == ESP_ERR_NO_MEM);
      say("the controller did not enable (%s)", esp_err_to_name(err));
      esp_bt_controller_deinit();
      return false;
    }
    err = esp_bluedroid_init();
    if (err != ESP_OK) {
      g_short_of_memory = (err == ESP_ERR_NO_MEM);
      say("Bluedroid did not init (%s)", esp_err_to_name(err));
      esp_bt_controller_disable();
      esp_bt_controller_deinit();
      return false;
    }
    err = esp_bluedroid_enable();
    if (err != ESP_OK) {
      g_short_of_memory = (err == ESP_ERR_NO_MEM);
      say("Bluedroid did not enable (%s)", esp_err_to_name(err));
      esp_bluedroid_deinit();
      esp_bt_controller_disable();
      esp_bt_controller_deinit();
      return false;
    }
    esp_bt_gap_register_callback(&the_gap_says);
    esp_a2d_register_callback(&the_a2d_says);
    // **L'aparellament sense xifres**: un altaveu no té teclat on posar un PIN i el que es fa servir és el *Just Works*, o sigui
    // capacitat d'entrada/sortida cap i un PIN variable —la recepta de l'exemple `a2dp_source` del fabricant—. Sense dir-ho, la
    // pila demana un aparellament que ningú pot respondre i l'enllaç es queda a mig fer (docs/50).
    esp_bt_io_cap_t iocap = ESP_BT_IO_CAP_NONE;
    esp_bt_gap_set_security_param(ESP_BT_SP_IOCAP_MODE, &iocap, sizeof(uint8_t));
    esp_bt_gap_set_pin(ESP_BT_PIN_TYPE_VARIABLE, 0, nullptr);
    // **El nom amb què aquesta placa surt a l'aire**: el de la casa, amb els dos últims bytes de l'adreça, com el teclat de l'altra
    // banda (docs/50).
    char own[32] = {};
    hal::the_board_name(own, sizeof(own));
    const char* wanted = (name != nullptr && name[0] != '\0') ? name : own;
    esp_bt_dev_set_device_name(wanted);
    // **I que l'altaveu també ens pugui trobar**: connectable i descobrible, que és el que fa que un menú de telèfon o
    // d'altaveu ens vegi i no només nosaltres a ell (docs/50).
    esp_bt_gap_set_scan_mode(ESP_BT_CONNECTABLE, ESP_BT_GENERAL_DISCOVERABLE);
    err = esp_a2d_source_init();
    if (err != ESP_OK) {
      g_short_of_memory = (err == ESP_ERR_NO_MEM);
      say("the source did not init (%s)", esp_err_to_name(err));
      return false;
    }
    g_started = true;
    set_state(A2dpState::kIdle);
    snprintf(g_own_name, sizeof(g_own_name), "%s", wanted);
    // **I el que s'ha quedat**: the difference between the two readings is what this stack costs on this board, which is the number the
    // next board asks itself before trying (docs/50, docs/75).
    const pal::HeapInfo after = pal::system().heap();
    hal::logf(pal::kLogInfo, "A2DP", "the source of this board is up as '%s': %u B of heap left (%u in one piece), %d B less",
              wanted, static_cast<unsigned>(after.free_bytes), static_cast<unsigned>(after.largest_free_bytes),
              static_cast<int>(before.free_bytes) - static_cast<int>(after.free_bytes));
    return true;
  }

  void stop() override {
    if (!g_started) return;
    g_tone_playing = false;
    g_tune_playing = false;
    g_stream_wanted = false;
    esp_a2d_source_disconnect(g_peer_bda);
    esp_a2d_source_deinit();
    esp_bluedroid_disable();
    esp_bluedroid_deinit();
    esp_bt_controller_disable();
    esp_bt_controller_deinit();
    g_started = false;
    g_peer_count = 0;
    g_peer_name[0] = '\0';
    g_own_name[0] = '\0';
    set_state(A2dpState::kOff);
  }

  bool is_on() const override { return g_started; }
  const char* local_name() const override { return g_own_name; }
  bool last_refusal_was_memory() const override { return g_short_of_memory; }

  bool discover(uint32_t ms) override {
    if (!g_started) {
      say("the source is off");
      return false;
    }
    // **La durada va en unitats d'1,28 segons** i el que arriba és el nombre enter cap amunt: una exploració de tres segons i mig
    // és una volta sencera de l'aire (docs/50). **I té sostre**, perquè el comptador d'aquesta crida és d'un byte i un número
    // gran que s'hi encabís a trossos seria una exploració d'un altre temps sense dir-ho: quaranta-vuit voltes són **61 segons**.
    uint32_t slots = (ms + 1279) / 1280;
    if (slots == 0) slots = 1;
    if (slots > 48) slots = 48;
    const esp_err_t err =
        esp_bt_gap_start_discovery(ESP_BT_INQ_MODE_GENERAL_INQUIRY, static_cast<uint8_t>(slots), 0);
    if (err != ESP_OK) {
      say("the inquiry did not start (%s)", esp_err_to_name(err));
      return false;
    }
    // **I la llista es buida quan l'exploració ha arrencat** (0.200.75): buidar-la abans deixaria una persona sense la llista de
    // l'última vegada per una crida que no s'ha fet, i el que troba una exploració que no arrenca no és res (docs/30).
    g_peer_count = 0;
    set_state(A2dpState::kSearching);
    hal::logf(pal::kLogInfo, "A2DP", "the inquiry is on for %u s", static_cast<unsigned>(slots) * 1280 / 1000);
    return true;
  }

  uint8_t peers(A2dpPeer* out, uint8_t cap) const override {
    if (out == nullptr || cap == 0) return g_peer_count;
    const uint8_t kept = (g_peer_count < cap) ? g_peer_count : cap;
    for (uint8_t i = 0; i < kept; ++i) out[i] = g_peers[i];
    return g_peer_count;
  }

  bool connect(uint8_t index) override {
    if (!g_started) {
      say("the source is off");
      return false;
    }
    if (index >= g_peer_count) {
      say("there is no device %u in the list", static_cast<unsigned>(index + 1));
      return false;
    }
    snprintf(g_peer_name, sizeof(g_peer_name), "%s", g_peers[index].name);
    memcpy(g_peer_bda, g_peers[index].address, 6);
    const esp_err_t err = esp_a2d_source_connect(g_peer_bda);
    if (err != ESP_OK) {
      say("the link did not start (%s)", esp_err_to_name(err));
      return false;
    }
    set_state(A2dpState::kConnecting);
    hal::logf(pal::kLogInfo, "A2DP", "connecting to %s",
              (g_peer_name[0] != '\0') ? g_peer_name : "a device that did not say its name");
    return true;
  }

  bool connect_to(const char* name_or_address) override {
    if (name_or_address == nullptr || name_or_address[0] == '\0') return false;
    for (uint8_t i = 0; i < g_peer_count; ++i) {
      if (strcmp(g_peers[i].name, name_or_address) == 0) return connect(i);
    }
    // **I per adreça**, que és el que un guió repeteix: `aa:bb:cc:dd:ee:ff`, amb o sense majúscules.
    uint8_t wanted[6] = {};
    if (address_from_text(name_or_address, wanted)) {
      memcpy(g_peer_bda, wanted, 6);
      // **I el nom, si l'exploració ja el tenia** (0.200.75, vist a la placa): lligar-se per adreça deixa el nom buit i el `bt` del
      // prompt deia `sink: (no name)` d'un altaveu que sí que en té —el que l'exploració havia trobat era el mateix aparell— (docs/30).
      g_peer_name[0] = '\0';
      for (uint8_t i = 0; i < g_peer_count; ++i) {
        if (memcmp(g_peers[i].address, wanted, 6) != 0) continue;
        snprintf(g_peer_name, sizeof(g_peer_name), "%s", g_peers[i].name);
        break;
      }
      const esp_err_t err = esp_a2d_source_connect(g_peer_bda);
      if (err != ESP_OK) {
        say("the link did not start (%s)", esp_err_to_name(err));
        return false;
      }
      set_state(A2dpState::kConnecting);
      return true;
    }
    say("no device called '%s' in the list", name_or_address);
    return false;
  }

  void disconnect() override {
    if (!g_started) return;
    g_tone_playing = false;
    g_tune_playing = false;
    g_stream_wanted = false;
    g_stop_asked = false;
    esp_a2d_media_ctrl(ESP_A2D_MEDIA_CTRL_STOP);
    esp_a2d_source_disconnect(g_peer_bda);
  }

  bool connected() const override { return state() == A2dpState::kReady || state() == A2dpState::kSending; }
  uint32_t fed_calls() const override { return g_fed_calls; }
  const char* peer_name() const override { return g_peer_name; }
  const char* peer_address() const override {
    static char text[18];
    snprintf(text, sizeof(text), "%02x:%02x:%02x:%02x:%02x:%02x", g_peer_bda[0], g_peer_bda[1], g_peer_bda[2],
             g_peer_bda[3], g_peer_bda[4], g_peer_bda[5]);
    return text;
  }
  A2dpState state() const override { return hal::state(); }

  const char* state_word() const override {
    switch (hal::state()) {
      case A2dpState::kIdle: return "idle";
      case A2dpState::kSearching: return "searching";
      case A2dpState::kConnecting: return "connecting";
      case A2dpState::kReady: return "ready";
      case A2dpState::kSending: return "sending";
      default: return "off";
    }
  }

  bool tone(uint32_t freq_hz, uint32_t ms) override {
    if (!g_started) {
      say("the source is off");
      return false;
    }
    if (!connected()) {
      say("no speaker is with us");
      return false;
    }
    if (freq_hz == 0 || freq_hz > kRate / 2) {
      say("%u Hz is not something this radio can send", static_cast<unsigned>(freq_hz));
      return false;
    }
    // **La fase avança `freq/rate` per mostra, en 32 bits**: `2^32 * f / rate` és el pas, i el desbordament és la volta de l'ona,
    // o sigui que no cal cap mòdul (docs/50).
    g_tone_step = static_cast<uint32_t>((static_cast<uint64_t>(freq_hz) << 32) / kRate);
    g_tone_phase = 0;
    g_tone_left = (ms == 0) ? 0xFFFFFFFFu : (ms * kRate) / 1000;
    g_level = the_level_of(g_volume);
    g_tone_playing = true;
    // **Un to solt para la melodia**: dues coses alhora en un sol canal no són cap de les dues (docs/30, docs/50).
    g_tune_playing = false;
    g_fed_bytes = 0;
    g_fed_calls = 0;
    // **I el corrent s'obre per aquest to**: si ja hi és no es toca, i si no, es pregunta a la pila si pot (docs/50).
    g_stream_wanted = true;
    // **I si s'estava tancant, es torna a obrir** (0.200.75): `STOP` is asynchronous and the state is still `sending` until the stack
    // answers, o sigui que un to que arriba just després d'un altre es quedaria sense cap corrent —el callback deixa de cridar-se quan el
    // `STOP` arriba— i el que se sentiria seria res. El `CHECK` es posa a la mateixa cua i arriba després del tancament, que és
    // exactament l'ordre que cal per tornar a obrir (docs/50, docs/95).
    if (state() != A2dpState::kSending || g_stop_asked) {
      g_stop_asked = false;
      esp_a2d_media_ctrl(ESP_A2D_MEDIA_CTRL_CHECK_SRC_RDY);
    }
    hal::logf(pal::kLogInfo, "A2DP", "%u Hz for %u ms", static_cast<unsigned>(freq_hz), static_cast<unsigned>(ms));
    return true;
  }

  void silence() override {
    g_tone_playing = false;
    g_tune_playing = false;
    g_stream_wanted = false;
  }

  // **Una melodia sencera, que sona la tasca del so** (0.200.77): the list is copied here and walked in the callback, o sigui que aquesta
  // crida torna de seguida i el prompt no s'espera vuit segons. Un to solt que hi hagués a mig fer es para, perquè dues coses alhora en
  // un sol canal no són cap de les dues (docs/30, docs/50).
  bool tune(const A2dpStep* steps, uint8_t count) override {
    if (!g_started) {
      say("the source is off");
      return false;
    }
    if (!connected()) {
      say("no speaker is with us");
      return false;
    }
    if (steps == nullptr || count == 0) {
      say("a tune is a list of notes");
      return false;
    }
    if (count > kTuneMost) {
      say("a tune is %u notes at most", static_cast<unsigned>(kTuneMost));
      return false;
    }
    g_tone_playing = false;
    for (uint8_t i = 0; i < count; ++i) g_tune[i] = steps[i];
    g_tune_count = count;
    g_tune_index = 0;
    g_step_done = 0;
    g_step_all = 0;
    g_step_tone = 0;
    g_level = the_level_of(g_volume);
    g_tune_playing = true;
    g_fed_bytes = 0;
    g_fed_calls = 0;
    g_stream_wanted = true;
    if (state() != A2dpState::kSending || g_stop_asked) {
      g_stop_asked = false;
      esp_a2d_media_ctrl(ESP_A2D_MEDIA_CTRL_CHECK_SRC_RDY);
    }
    hal::logf(pal::kLogInfo, "A2DP", "%u note(s) of a tune, and they sound on their own", static_cast<unsigned>(count));
    return true;
  }

  bool tune_playing() const override { return g_tune_playing; }

  // **I el volum, que es pot moure mentre sona**: el nivell es recalcula a l'instant perquè el callback el llegeix a cada mostra, o
  // sigui que un `bt volume 60` amb una melodia a mig fer es nota de seguida (docs/50).
  bool set_volume_percent(uint8_t percent) override {
    if (percent > kVolumeMost) return false;
    g_volume = percent;
    g_level = the_level_of(percent);
    hal::logf(pal::kLogInfo, "A2DP", "the volume is %u %% (%d of %d)", static_cast<unsigned>(percent),
              static_cast<int>(g_level), static_cast<int>(kLevelAtMost));
    return true;
  }
  uint8_t volume_percent() const override { return g_volume; }

  // **El corrent es tanca quan no hi ha res a dir** (0.200.75): it is the kernel's turn that does it, because `STOP` is a call to the
  // stack and the data callback may be in the middle of asking for samples in another task. One line the first time and nothing
  // after it, o sigui que un `tones` que s'ha acabat deixa el codificador lliure i el que queda és l'enllaç (docs/50, docs/75).
  void poll_the_stream() override {
    if (g_stream_wanted) {
      g_stop_asked = false;
      return;
    }
    // **Una vegada i prou** (0.200.75, vist a la placa): `esp_a2d_media_ctrl` is an asynchronous command and the state does not change
    // until the stack answers, o sigui que demanar-lo a cada torn omplia la cua de `STOP` i la pila contestava `un-acked a2dp cmd: 3`
    // i `bta_av_str_stopped: audio_open_cnt=1`. El que s'ha fet es recorda (docs/50, docs/95).
    if (g_stop_asked || state() != A2dpState::kSending) return;
    g_stop_asked = true;
    esp_a2d_media_ctrl(ESP_A2D_MEDIA_CTRL_STOP);
    const pal::HeapInfo after = pal::system().heap();
    hal::logf(pal::kLogInfo, "A2DP",
              "the tone is over: it carried %u B of PCM in %u call(s), and the stream is closed with %u B free (%u in one piece)",
              static_cast<unsigned>(g_fed_bytes), static_cast<unsigned>(g_fed_calls),
              static_cast<unsigned>(after.free_bytes), static_cast<unsigned>(after.largest_free_bytes));
  }

  bool tone_playing() const override { return g_tone_playing || g_tune_playing; }

  const char* last_error() const override { return g_what; }
};

}  // namespace hal

hal::IA2dp* hal::esp32_a2dp() {
  static hal::Esp32A2dp the_source;
  return &the_source;
}

#else  // no Bluedroid, no A2DP in this build

// **`nullptr`, i no un objecte que diu que no** (0.200.75): és la regla del LoRa i del GPS —una placa que no té un aparell torna
// `nullptr` a la seva porta i no rep cap crida—, i en aquest cas és a més el que fa que la taula `a2dp` de Lua **no existeixi** en
// lloc d'existir amb totes les crides dient que no: una app ho pregunta amb `a2dp == nil` i s'acaba, i no hi ha cap camí en què una
// pàgina ensenyi un botó que no pot funcionar (docs/30, docs/50).
hal::IA2dp* hal::esp32_a2dp() { return nullptr; }

#endif  // CONFIG_BT_A2DP_ENABLE
