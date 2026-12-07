// **La ràdio que envia so: A2DP, i el costat que parla** (0.200.75).
//
// A2DP is not a keyboard and it is not a network: it is a **stream**. The board is the *source* —it makes the sound— and a
// speaker or a pair of headphones is the *sink*, o sigui que el que aquesta interfície sap fer és: buscar-los, lligar-s'hi, i
// omplir el buffer de PCM que la pila demana quan vol més. **No hi ha cap manera de rebre so** en aquesta banda (això seria el
// sink, i el driver no el porta) i no és una obvietat: el `bt` d'aquesta placa ho ha de dir, perquè una comanda que promet una
// cosa que no hi és és pitjor que una que calla (docs/30, docs/50).
//
// **El xip és del HAL i la política és de l'app**: quin to, quants hertzs i quants mil·lisegons és de qui ho demana; aquí només
// hi ha el generador de la forma d'ona —perquè l'ompliment del buffer passa dins la tasca de la pila i una crida a Lua des d'allà
// seria una bogeria— i quatre preguntes de quin aparell hi ha i com està (docs/30, docs/50).
//
// **I el que aquesta pila costa**: Bluedroid amb Classic i A2DP és una altra cosa que el NimBLE del teclat —més flash i més
// heap—, i per això aquesta banda és un entorn propi i no una opció de l'ATOM de sempre (docs/75, docs/80).
#ifndef LUNOK_HAL_A2DP_H
#define LUNOK_HAL_A2DP_H

#include <stdint.h>

namespace hal {

// **En quin punt és la cosa**, amb les paraules que una persona llegeix al prompt. `kSearching` is the inquiry, `kConnecting`
// is the A2DP link being made, and `kReady` is a link that has not started to send —the sink is there and the stream is
// stopped— (docs/30).
enum class A2dpState : uint8_t { kOff = 0, kIdle, kSearching, kConnecting, kReady, kSending };

// **Un aparell que ha contestat a l'exploració**: l'adreça de sis bytes, el nom que ha dit (buit si no n'ha dit cap), i el senyal.
// No hi ha tipus ni serveis perquè el Classic no els anuncia: el que fa que un aparell sigui un altaveu és que contesti a
// l'A2DP quan se li demana, i això només ho sap el resultat de la connexió (docs/50).
// **Un pas d'una melodia** (0.200.77): the frequency and how long the slot lasts, with the sound in the first ninety per cent of it and
// silence in the rest. **Ho camina la tasca del so i no el prompt** —a shell that waited eight seconds for a tune would freeze the
// screen and the keyboard—, o sigui que aquí no hi ha cap espera (docs/30, docs/50).
struct A2dpStep {
  uint16_t hz = 0;  // zero is a silence, which is how a rest is written
  uint16_t ms = 0;  // the slot; the note sounds for the ninety per cent of it
};

struct A2dpPeer {
  uint8_t address[6] = {};
  char name[32] = {};
  int8_t rssi = 0;
};

// **El costat source d'A2DP.** Una placa que no el porta torna `nullptr` a `IPlatform::a2dp()` i no rep cap crida, que és la
// mateixa regla que el LoRa i el GPS (docs/50).
class IA2dp {
 public:
  virtual ~IA2dp() {}

  // Si el build d'aquesta placa porta la pila. Una que diu que no no ha de rebre cap crida.
  virtual bool available() const { return false; }

  // **Encendre la ràdio i la pila**, amb el nom amb què aquesta placa es presenta al món. Encendre-ho dues vegades no és un error.
  // El que torna és si la pila s'ha aixecat, i el motiu d'un no és a `last_error()` (docs/30).
  virtual bool start(const char* name) {
    (void)name;
    return false;
  }
  virtual void stop() {}
  virtual bool is_on() const { return false; }
  // **El nom amb què aquesta placa surt a l'aire**, que és el que un menú de telèfon o d'altaveu veurà i el que una persona busca
  // quan no troba la placa. El posa `start` i és buit quan la font és apagada: un nom que sobreviu a la pila és un nom que diu que
  // hi ha una ràdio que no hi és (docs/30, docs/50).
  virtual const char* local_name() const { return ""; }

  // ---- buscar i lligar ----
  //
  // **L'exploració del Classic és una pregunta a l'aire que dura segons**: `discover` la llança i torna de seguida, i el que s'ha
  // trobat es llegeix a `peers()` quan l'estat ja no és `kSearching`. No bloqueja el torn, o sigui que una app pot ensenyar el que
  // va trobant (docs/30, docs/50).
  virtual bool discover(uint32_t ms) {
    (void)ms;
    return false;
  }
  virtual uint8_t peers(A2dpPeer* out, uint8_t cap) const {
    (void)out;
    (void)cap;
    return 0;
  }
  // **Lligar-se a un de la llista** pel seu índex, que és el que una persona ha triat en una pàgina.
  virtual bool connect(uint8_t index) {
    (void)index;
    return false;
  }
  // **I pel nom o l'adreça**, que és el que un guió escrit a mà vol repetir sense comptar files.
  virtual bool connect_to(const char* name_or_address) {
    (void)name_or_address;
    return false;
  }
  virtual void disconnect() {}
  virtual bool connected() const { return false; }
  // **Quants cops la pila ha demanat mostres** (1.0.2): the data callback of the source counts every buffer it fills, o sigui que aquest
  // número és **el so que s'està enviant** i no una estimació, i el llum de la placa el llegeix per saber si hi ha dades passant
  // (docs/30, docs/50).
  virtual uint32_t fed_calls() const { return 0; }
  virtual const char* peer_name() const { return ""; }
  virtual const char* peer_address() const { return ""; }
  virtual A2dpState state() const { return A2dpState::kOff; }
  // **La paraula de l'estat**, la que surt al `bt` d'aquesta banda: `off`, `idle`, `searching`, `connecting`, `ready` o `sending`.
  virtual const char* state_word() const { return "off"; }

  // ---- el so ----
  //
  // **Un to, i prou** (0.200.75): la pila demana PCM a la seva tasca i el que se li dona és una ona quadrada a l'amplitud que
  // toqui —un to és una ona quadrada i no una sinusoide perquè el que es vol sentir és la freqüència, i una quadrada es compon
  // sense taules ni coma flotant—. `tone` el comença i `ms` el para sol; `silence` el para ara. El buffer és el que la pila demani
  // i la freqüència es manté entre crides, o sigui que qui ho demana no ha de comptar mostres (docs/30, docs/50).
  virtual bool tone(uint32_t freq_hz, uint32_t ms) {
    (void)freq_hz;
    (void)ms;
    return false;
  }
  virtual void silence() {}
  virtual bool tone_playing() const { return false; }
  // **Una melodia, d'un sol cop i sense esperar** (0.200.77): the list is copied into the driver and walked by the data callback, so the
  // caller gets its prompt back at once. `count` notes at most; false when there is no link, no source, or the list does not fit
  // (docs/30, docs/50, docs/75).
  virtual bool tune(const A2dpStep* steps, uint8_t count) {
    (void)steps;
    (void)count;
    return false;
  }
  // **I si en queda una de sonant**, que és el que el `bt` del prompt ensenya.
  virtual bool tune_playing() const { return false; }

  // **El volum, en tants per cent** (0.200.80): the amplitude of the square wave, from 0 (silent) to 100. **It is not the speaker's
  // volume** —there is no AVRCP here, so this board cannot move the knob on the other side— sinó el nivell que hi ha dins les mostres,
  // i el 100 % es queda una mica per sota del fons perquè un to quadrat a tot el recorregut retalla (docs/50, docs/75).
  virtual bool set_volume_percent(uint8_t percent) {
    (void)percent;
    return false;
  }
  virtual uint8_t volume_percent() const { return 0; }
  // **El corrent es tanca sol quan no hi ha res a dir** (0.200.75): obrir-lo costa el codificador de la pila i els seus buffers —a la
  // placa, un enllaç sense cap to va deixar una app sense memòria per arrencar—, o sigui que qui obre el corrent és el primer `tone` i
  // el que el tanca és aquesta crida, que el nucli fa a cada torn (docs/50, docs/75).
  virtual void poll_the_stream() {}

  // **Què ha anat malament**, en les paraules del driver, o la cadena buida.
  virtual const char* last_error() const { return ""; }

  // **Si el que va refusar la font va ser la memòria i no el maquinari** (0.200.75): the same question the keyboard's radio answers, for
  // the same reason —a board without room for the stack and a board whose stack has a fault say the same sentence from outside, and they
  // want opposite things: the first one is a system that has to start again with its heap empty and try once more, the second one is a
  // board without a radio—. El driver és l'únic que ho sap, o sigui que ho diu aquí (docs/50, docs/75).
  virtual bool last_refusal_was_memory() const { return false; }
};

}  // namespace hal

#endif  // LUNOK_HAL_A2DP_H
